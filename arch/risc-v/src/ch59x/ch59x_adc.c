/****************************************************************************
 * arch/risc-v/src/ch59x/ch59x_adc.c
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
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>

#include <stdbool.h>
#include <stdint.h>

#include <nuttx/arch.h>
#include <nuttx/irq.h>

#include "riscv_internal.h"
#include "ch59x_adc.h"
#include "hardware/ch59x_adc.h"

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/* External single-ended configuration: 0 dB gain (2.1 V full scale) with
 * input buffer enabled and 3.2 MHz ADC clock (~5 us per conversion,
 * matching WCH HAL_ADC).
 */

#define ADC_EXT_CFG (ADC_CFG_POWER_ON | ADC_CFG_BUF_EN | \
                     ADC_CFG_PGA_0DB | ADC_CFG_CLK_3_2MHZ)

/****************************************************************************
 * Private Data
 ****************************************************************************/

static int16_t g_adc_offset;
static uint8_t g_adc_users;
static bool g_adc_calibrated;

/****************************************************************************
 * Private Functions
 ****************************************************************************/

static uint16_t adc_convert_raw(void)
{
  putreg8(ADC_CONVERT_START, CH59X_ADC_CONVERT);
  while (getreg8(CH59X_ADC_CONVERT) & ADC_CONVERT_START)
    {
    }

  return getreg16(CH59X_ADC_DATA) & ADC_DATA_MASK;
}

/* Measure internal DC offset using WCH's rough calibration sequence */

static int16_t adc_calib_rough(void)
{
  uint32_t sum = 0;
  int i;

  putreg8(ADC_EXT_CFG | ADC_CFG_OFS_TEST, CH59X_ADC_CFG);
  adc_convert_raw();

  for (i = 0; i < 16; i++)
    {
      sum += (~adc_convert_raw()) & ADC_DATA_MASK;
    }

  putreg8(ADC_EXT_CFG, CH59X_ADC_CFG);
  return (int16_t)(2048 - ((sum + 8) >> 4));
}

/****************************************************************************
 * Public Functions
 ****************************************************************************/

/****************************************************************************
 * Name: ch59x_adc_acquire
 ****************************************************************************/

void ch59x_adc_acquire(void)
{
  irqstate_t flags = enter_critical_section();

  if (g_adc_users++ == 0)
    {
      putreg8(ADC_EXT_CFG, CH59X_ADC_CFG);
      up_udelay(10);

      if (!g_adc_calibrated)
        {
          g_adc_offset = adc_calib_rough();
          g_adc_calibrated = true;
        }
    }

  leave_critical_section(flags);
}

/****************************************************************************
 * Name: ch59x_adc_release
 ****************************************************************************/

void ch59x_adc_release(void)
{
  irqstate_t flags = enter_critical_section();

  if (g_adc_users > 0 && --g_adc_users == 0)
    {
      putreg8(0, CH59X_ADC_CFG);
    }

  leave_critical_section(flags);
}

/****************************************************************************
 * Name: ch59x_adc_sample_single
 ****************************************************************************/

uint16_t ch59x_adc_sample_single(uint8_t channel)
{
  irqstate_t flags = enter_critical_section();
  int32_t val;

  putreg8(channel & 0x0f, CH59X_ADC_CHANNEL);
  val = (int32_t)adc_convert_raw() + g_adc_offset;
  leave_critical_section(flags);

  if (val < 0)
    {
      return 0;
    }

  return val > ADC_DATA_MASK ? ADC_DATA_MASK : (uint16_t)val;
}
