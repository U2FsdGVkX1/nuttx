/****************************************************************************
 * boards/risc-v/ch59x/vsai-facemask/src/vsai-facemask.h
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

#ifndef __BOARDS_RISCV_CH59X_VSAI_FACEMASK_SRC_VSAI_FACEMASK_H
#define __BOARDS_RISCV_CH59X_VSAI_FACEMASK_SRC_VSAI_FACEMASK_H

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>

#include <stdint.h>

#ifdef CONFIG_WS2812
#  include <nuttx/leds/ws2812.h>
#endif

#include "ch59x_gpio.h"

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/* P1 header: 1 = PA8 RXD1, 2 = PA9 TXD1, 3 = GND (UART1, the console) */

/* Mask LEDs (QZ-W2RGBF5050T-BYRI-FIR): SM16824E channels R, G, B, W
 * (OUTR..OUTW) drive the yellow (590 nm), violet (420 nm), red (630 nm)
 * and IR (840 nm) dies.
 */

#define GPIO_SM16824E_DIN      (GPIO_PORTA | GPIO_PIN(15) | GPIO_DRV_20MA)

/* 74HC4067 photodiode matrix (up to 16x16): S0..S3 on PA10..PA13 (row) and
 * PB12..PB15 (column), SN74LVC1G3157 analog switch SW_1 on PB7, amplifier
 * output on AIN1 (PA5, left the floating input it is after reset).
 * Brighter light reads lower.  Each mux address is four consecutive pins
 * of one port, so a board with other wiring changes only PD_ROW_* and
 * PD_COL_*.
 */

#define GPIO_PD_ENABLE         (GPIO_PORTB | GPIO_PIN(7))

#define PD_ROW_PORT            GPIO_PORTA
#define PD_ROW_SHIFT           10
#define PD_COL_PORT            GPIO_PORTB
#define PD_COL_SHIFT           12

#define PD_ADC_CHANNEL         1

/****************************************************************************
 * Public Function Prototypes
 ****************************************************************************/

#ifdef CONFIG_WS2812
struct ws2812_dev_s *ch59x_sm16824e_initialize(gpio_pinset_t din,
                                               uint16_t nchips,
                                               uint16_t gain);
#endif

#ifdef CONFIG_VSAI_FACEMASK_PDMATRIX
int ch59x_pdmatrix_initialize(void);
#endif

#endif /* __BOARDS_RISCV_CH59X_VSAI_FACEMASK_SRC_VSAI_FACEMASK_H */
