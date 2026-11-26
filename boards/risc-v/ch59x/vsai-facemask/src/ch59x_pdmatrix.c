/****************************************************************************
 * boards/risc-v/ch59x/vsai-facemask/src/ch59x_pdmatrix.c
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Licensed to the Apache Software Foundation (ASF) under one or more
 * contributor license agreements.  See the NOTICE file distributed with
 * this work for additional information regarding copyright ownership.  The
 * ASF licenses this file to you under the Apache License, Version 2.0 (the
 * "License"); you may not use this file except in compliance with the
 * License.  You may obtain a copy of the License at
 *
 *   http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS, WITHOUT
 * WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.  See the
 * License for the specific language governing permissions and limitations
 * under the License.
 *
 ****************************************************************************/

/****************************************************************************
 * Photodiode matrix scanner driven by TMR0.  Each interrupt samples the
 * pixel selected one settling time earlier and selects the next one; after
 * the last pixel it selects the first again and also waits out the rest of
 * the frame period.  Completed frames alternate between two buffers.
 ****************************************************************************/

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>

#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include <nuttx/arch.h>
#include <nuttx/clock.h>
#include <nuttx/irq.h>
#include <nuttx/mutex.h>
#include <nuttx/semaphore.h>
#include <nuttx/fs/fs.h>

#include <arch/board/facemask.h>
#include <arch/chip/irq.h>

#include "riscv_internal.h"
#include "chip.h"
#include "ch59x_adc.h"
#include "hardware/ch59x_pfic.h"
#include "hardware/ch59x_timer.h"
#include "vsai-facemask.h"

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

#define PD_ROWS         CONFIG_VSAI_FACEMASK_PD_ROWS
#define PD_COLS         CONFIG_VSAI_FACEMASK_PD_COLS
#define PD_COUNT        (PD_ROWS * PD_COLS)
#define PD_AVG          CONFIG_VSAI_FACEMASK_PD_AVG

#define TMR0_REG(off)   (CH59X_TMR0_BASE + (off))
#define US_TO_TICKS(us) ((uint32_t)(us) * \
                         (CH59X_HCLK_FREQUENCY / USEC_PER_SEC))
#define PERIOD_TICKS    (CH59X_HCLK_FREQUENCY / \
                         CONFIG_VSAI_FACEMASK_PD_RATE_HZ)
#define SETTLE_TICKS    US_TO_TICKS(CONFIG_VSAI_FACEMASK_PD_SETTLE_US)

/****************************************************************************
 * Private Types
 ****************************************************************************/

struct pdmatrix_dev_s
{
  mutex_t  lock;
  sem_t    ready_sem;
  uint8_t  opencount;
  uint8_t  row;               /* Pixel selected and settling */
  uint8_t  col;
  uint8_t  wr_idx;            /* Buffer being filled */
  bool     ready;             /* buf[wr_idx ^ 1] holds an unread frame */
  uint32_t frame_start;       /* SysTick count the frame started at */
  uint16_t buf[2][PD_COUNT];
};

/****************************************************************************
 * Private Function Prototypes
 ****************************************************************************/

static int     pdmatrix_open(struct file *filep);
static int     pdmatrix_close(struct file *filep);
static ssize_t pdmatrix_read(struct file *filep, char *buffer,
                             size_t buflen);
static int     pdmatrix_ioctl(struct file *filep, int cmd,
                              unsigned long arg);

/****************************************************************************
 * Private Data
 ****************************************************************************/

static const struct file_operations g_pdmatrix_fops =
{
  .open  = pdmatrix_open,
  .close = pdmatrix_close,
  .read  = pdmatrix_read,
  .ioctl = pdmatrix_ioctl,
};

static struct pdmatrix_dev_s g_pdmatrix;

/****************************************************************************
 * Private Functions
 ****************************************************************************/

static void tmr0_arm_ticks(uint32_t ticks)
{
  if (ticks < 60u)
    {
      ticks = 60u;
    }
  else if (ticks > TMR_CNT_END_MAX)
    {
      ticks = TMR_CNT_END_MAX;
    }

  putreg32(ticks, TMR0_REG(TMR_CNT_END_OFFSET));
  putreg8(TMR_CTRL_ALL_CLEAR, TMR0_REG(TMR_CTRL_MOD_OFFSET));
  putreg8(TMR_IF_CYC_END, TMR0_REG(TMR_INT_FLAG_OFFSET));
  putreg8(TMR_IE_CYC_END, TMR0_REG(TMR_INTER_EN_OFFSET));
  putreg8(TMR_CTRL_COUNT_EN, TMR0_REG(TMR_CTRL_MOD_OFFSET));
}

/* Route photodiode (row, col) to the amplifier through the two muxes */

static void pd_select(unsigned int row, unsigned int col)
{
  ch59x_gpio_write_masked(PD_ROW_PORT, 0xf << PD_ROW_SHIFT,
                          row << PD_ROW_SHIFT);
  ch59x_gpio_write_masked(PD_COL_PORT, 0xf << PD_COL_SHIFT,
                          col << PD_COL_SHIFT);
}

static int pdmatrix_tmr0_isr(int irq, void *context, void *arg)
{
  struct pdmatrix_dev_s *priv = arg;
  uint32_t ticks = SETTLE_TICKS;
  uint32_t sum = 0;
  int k;

  if ((getreg8(TMR0_REG(TMR_INT_FLAG_OFFSET)) & TMR_IF_CYC_END) == 0)
    {
      return OK;
    }

  for (k = 0; k < PD_AVG; k++)
    {
      sum += ch59x_adc_sample_single(PD_ADC_CHANNEL);
    }

  priv->buf[priv->wr_idx][priv->row * PD_COLS + priv->col] = sum / PD_AVG;

  if (++priv->col == PD_COLS)
    {
      priv->col = 0;
      if (++priv->row == PD_ROWS)
        {
          uint32_t now = getreg32(CH59X_SYSTICK_CNTL);
          uint32_t elapsed = now - priv->frame_start;
          uint32_t gap = elapsed < PERIOD_TICKS ? PERIOD_TICKS - elapsed : 0;
          int sval;

          /* The frame is complete: publish it, and start the next one
           * after the rest of the period.
           */

          priv->row = 0;
          priv->wr_idx ^= 1;
          priv->ready = true;
          priv->frame_start = now + gap;
          ticks += gap;

          if (nxsem_get_value(&priv->ready_sem, &sval) == OK && sval <= 0)
            {
              nxsem_post(&priv->ready_sem);
            }
        }
    }

  pd_select(priv->row, priv->col);
  tmr0_arm_ticks(ticks);
  return OK;
}

static void pd_hw_start(struct pdmatrix_dev_s *priv)
{
  ch59x_gpio_write(GPIO_PD_ENABLE, true);
  ch59x_adc_acquire();

  priv->row = 0;
  priv->col = 0;
  priv->wr_idx = 0;
  priv->ready = false;
  nxsem_reset(&priv->ready_sem, 0);

  pd_select(0, 0);
  priv->frame_start = getreg32(CH59X_SYSTICK_CNTL);

  irq_attach(CH59X_IRQ_TMR0, pdmatrix_tmr0_isr, priv);
  up_enable_irq(CH59X_IRQ_TMR0);
  tmr0_arm_ticks(US_TO_TICKS(500));
}

static void pd_hw_stop(void)
{
  putreg8(0, TMR0_REG(TMR_INTER_EN_OFFSET));
  putreg8(TMR_CTRL_ALL_CLEAR, TMR0_REG(TMR_CTRL_MOD_OFFSET));
  putreg8(TMR_IF_CYC_END, TMR0_REG(TMR_INT_FLAG_OFFSET));
  up_disable_irq(CH59X_IRQ_TMR0);
  irq_detach(CH59X_IRQ_TMR0);

  ch59x_gpio_write(GPIO_PD_ENABLE, false);
  ch59x_adc_release();
}

static int pdmatrix_open(struct file *filep)
{
  struct pdmatrix_dev_s *priv = filep->f_inode->i_private;
  int ret = nxmutex_lock(&priv->lock);

  if (ret < 0)
    {
      return ret;
    }

  if (priv->opencount++ == 0)
    {
      pd_hw_start(priv);
    }

  nxmutex_unlock(&priv->lock);
  return OK;
}

static int pdmatrix_close(struct file *filep)
{
  struct pdmatrix_dev_s *priv = filep->f_inode->i_private;
  int ret = nxmutex_lock(&priv->lock);

  if (ret < 0)
    {
      return ret;
    }

  if (priv->opencount > 0 && --priv->opencount == 0)
    {
      pd_hw_stop();
    }

  nxmutex_unlock(&priv->lock);
  return OK;
}

static ssize_t pdmatrix_read(struct file *filep, char *buffer, size_t buflen)
{
  struct pdmatrix_dev_s *priv = filep->f_inode->i_private;
  irqstate_t flags;
  int ret;

  if (buffer == NULL || buflen < sizeof(priv->buf[0]))
    {
      return -EINVAL;
    }

  flags = enter_critical_section();
  while (!priv->ready)
    {
      if ((filep->f_oflags & O_NONBLOCK) != 0)
        {
          leave_critical_section(flags);
          return -EAGAIN;
        }

      leave_critical_section(flags);
      ret = nxsem_wait(&priv->ready_sem);
      if (ret < 0)
        {
          return ret;
        }

      flags = enter_critical_section();
    }

  memcpy(buffer, priv->buf[priv->wr_idx ^ 1], sizeof(priv->buf[0]));
  priv->ready = false;
  leave_critical_section(flags);

  return sizeof(priv->buf[0]);
}

static int pdmatrix_ioctl(struct file *filep, int cmd, unsigned long arg)
{
  struct pdmatrix_geometry_s *geo = (struct pdmatrix_geometry_s *)arg;

  if (cmd != PDMATIOC_GETGEOMETRY)
    {
      return -ENOTTY;
    }

  if (geo == NULL)
    {
      return -EINVAL;
    }

  geo->rows          = PD_ROWS;
  geo->cols          = PD_COLS;
  geo->count         = PD_COUNT;
  geo->rate_hz       = CONFIG_VSAI_FACEMASK_PD_RATE_HZ;
  geo->full_scale_mv = CH59X_ADC_FULL_SCALE_MV;
  return OK;
}

/****************************************************************************
 * Public Functions
 ****************************************************************************/

/****************************************************************************
 * Name: ch59x_pdmatrix_initialize
 *
 * Description:
 *   Configure the mux address pins and SW_1 (photodiodes grounded until
 *   the device is opened) and register PDMATRIX_DEVPATH.
 *
 ****************************************************************************/

int ch59x_pdmatrix_initialize(void)
{
  int i;

  nxmutex_init(&g_pdmatrix.lock);
  nxsem_init(&g_pdmatrix.ready_sem, 0, 0);

  ch59x_gpio_config(GPIO_PD_ENABLE);
  for (i = 0; i < 4; i++)
    {
      ch59x_gpio_config(PD_ROW_PORT | GPIO_PIN(PD_ROW_SHIFT + i));
      ch59x_gpio_config(PD_COL_PORT | GPIO_PIN(PD_COL_SHIFT + i));
    }

  return register_driver(PDMATRIX_DEVPATH, &g_pdmatrix_fops, 0444,
                         &g_pdmatrix);
}
