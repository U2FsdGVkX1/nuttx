/****************************************************************************
 * boards/risc-v/ch59x/vsai-facemask/src/ch59x_sm16824e.c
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
 * SM16824E four-channel (R, G, B, W) LED driver chain on a one-wire
 * return-to-zero (SID) GPIO pin.  Each bit starts high: 0.3 us for 0,
 * 0.9 us for 1, 1.2 us per bit (+/- 0.05 us).  For N cascaded chips, a
 * frame is N * 32 bits of grey levels (R, G, B, W, MSB first) followed by
 * one 16-bit current gain word (R4, G4, B4, W4), framed by >= 200 us low.
 ****************************************************************************/

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include <nuttx/arch.h>
#include <nuttx/clock.h>
#include <nuttx/compiler.h>
#include <nuttx/irq.h>
#include <nuttx/kmalloc.h>
#include <nuttx/mutex.h>
#include <nuttx/fs/fs.h>
#include <nuttx/leds/ws2812.h>

#include "riscv_internal.h"
#include "chip.h"
#include "hardware/ch59x_pfic.h"
#include "vsai-facemask.h"

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

#define NS(ns) ((uint32_t)((ns) * (CH59X_HCLK_FREQUENCY / USEC_PER_SEC) / \
                           MSEC_PER_SEC))

/****************************************************************************
 * Private Types
 ****************************************************************************/

struct sm16824e_dev_s
{
  struct ws2812_dev_s ws;       /* Must be first */
  gpio_pinset_t       din;
  uint8_t             frame[];  /* 4 * ws.nleds grey bytes + 2 gain bytes */
};

/****************************************************************************
 * Private Function Prototypes
 ****************************************************************************/

static int sm16824e_open(struct file *filep);
static ssize_t sm16824e_write(struct file *filep, const char *data,
                              size_t len);

/****************************************************************************
 * Private Functions
 ****************************************************************************/

/* Bit-bang in RAM, scheduling next-bit/next-byte advancement inside the
 * 900 ns (54-cycle) phase of each symbol (T1H for '1', T0L for '0') so
 * neither 300 ns (18-cycle) phase (T0H or T1L) is ever stretched, even
 * across byte boundaries.
 */

static void __ramfunc__ send_frame_bitbang(gpio_pinset_t din,
                                           const uint8_t *frame,
                                           size_t len)
{
  uintptr_t out = GPIO_BASE(din) + GPIO_OUT_OFFSET;
  uintptr_t clr = GPIO_BASE(din) + GPIO_CLR_OFFSET;
  uint32_t mask = GPIO_MASK(din);
  uint32_t hi = getreg32(out) | mask;
  const uint8_t *p = frame;
  const uint8_t *end = frame + len;
  uint32_t byte = *p++;
  uint32_t rem = 8;
  uint32_t next = getreg32(CH59X_SYSTICK_CNTL) + NS(1000);

  for (; ; )
    {
      uint32_t t0;
      uint32_t high;
      uint32_t is_one = byte & 0x80u;

      while ((int32_t)((t0 = getreg32(CH59X_SYSTICK_CNTL)) - next) < 0)
        {
        }

      putreg32(hi, out);
      next = t0 + NS(1200);

      if (is_one)
        {
          high = t0 + NS(900);
          byte <<= 1;
          if (--rem == 0)
            {
              if (p == end)
                {
                  while ((int32_t)(getreg32(CH59X_SYSTICK_CNTL) - high) < 0)
                    {
                    }

                  putreg32(mask, clr);
                  break;
                }

              byte = *p++;
              rem = 8;
            }

          while ((int32_t)(getreg32(CH59X_SYSTICK_CNTL) - high) < 0)
            {
            }

          putreg32(mask, clr);
        }
      else
        {
          high = t0 + NS(300);

          while ((int32_t)(getreg32(CH59X_SYSTICK_CNTL) - high) < 0)
            {
            }

          putreg32(mask, clr);
          byte <<= 1;
          if (--rem == 0)
            {
              if (p == end)
                {
                  break;
                }

              byte = *p++;
              rem = 8;
            }
        }
    }
}

static void sm16824e_transmit(struct sm16824e_dev_s *priv)
{
  irqstate_t flags;

  /* >= 200 us low reset before the frame; the line idles low afterwards */

  up_udelay(220);
  flags = up_irq_save();
  send_frame_bitbang(priv->din, priv->frame, 4 * priv->ws.nleds + 2);
  up_irq_restore(flags);
}

static int sm16824e_open(struct file *filep)
{
  return OK;
}

/* Write one or more 32-bit pixels (0xWWRRGGBB) starting at filep->f_pos.
 * A zero-length write resends the buffered frame without changing pixels.
 */

static ssize_t sm16824e_write(struct file *filep, const char *data,
                              size_t len)
{
  struct sm16824e_dev_s *priv = filep->f_inode->i_private;
  size_t nleds = priv->ws.nleds;
  size_t start;
  size_t npix;
  size_t i;

  nxmutex_lock(&priv->ws.lock);

  if (len == 0)
    {
      sm16824e_transmit(priv);
      nxmutex_unlock(&priv->ws.lock);
      return 0;
    }

  start = (size_t)filep->f_pos / WS2812_RW_PIXEL_SIZE;
  if (start >= nleds)
    {
      nxmutex_unlock(&priv->ws.lock);
      return 0;
    }

  npix = len / WS2812_RW_PIXEL_SIZE;
  if (start + npix > nleds)
    {
      npix = nleds - start;
    }

  for (i = 0; i < npix; i++)
    {
      uint32_t pixel;
      size_t off = (start + i) * 4;

      memcpy(&pixel, data + i * 4, 4);
      priv->frame[off + 0] = (uint8_t)(pixel >> 16);
      priv->frame[off + 1] = (uint8_t)(pixel >> 8);
      priv->frame[off + 2] = (uint8_t)pixel;
      priv->frame[off + 3] = (uint8_t)(pixel >> 24);
    }

  sm16824e_transmit(priv);

  filep->f_pos += (off_t)(npix * WS2812_RW_PIXEL_SIZE);
  if (filep->f_pos >= (off_t)(nleds * WS2812_RW_PIXEL_SIZE))
    {
      filep->f_pos = (off_t)((nleds - 1) * WS2812_RW_PIXEL_SIZE);
    }

  nxmutex_unlock(&priv->ws.lock);
  return (ssize_t)(npix * WS2812_RW_PIXEL_SIZE);
}

/****************************************************************************
 * Public Functions
 ****************************************************************************/

/****************************************************************************
 * Name: ch59x_sm16824e_initialize
 *
 * Description:
 *   Configure din, blank any output latched across a soft reset, and return
 *   an initialized ws2812 lower half for ws2812_register().
 *
 ****************************************************************************/

struct ws2812_dev_s *ch59x_sm16824e_initialize(gpio_pinset_t din,
                                               uint16_t nchips,
                                               uint16_t gain)
{
  struct sm16824e_dev_s *priv;

  if (nchips == 0)
    {
      return NULL;
    }

  priv = kmm_zalloc(sizeof(*priv) + 4 * nchips + 2);
  if (priv == NULL)
    {
      return NULL;
    }

  priv->ws.open      = sm16824e_open;
  priv->ws.write     = sm16824e_write;
  priv->ws.nleds     = nchips;
  priv->ws.has_white = true;
  nxmutex_init(&priv->ws.lock);

  priv->din                   = din;
  priv->frame[4 * nchips + 0] = (uint8_t)(gain >> 8);
  priv->frame[4 * nchips + 1] = (uint8_t)gain;

  ch59x_gpio_config(din);
  sm16824e_transmit(priv);
  return &priv->ws;
}
