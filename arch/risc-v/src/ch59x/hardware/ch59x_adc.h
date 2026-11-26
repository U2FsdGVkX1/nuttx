/****************************************************************************
 * arch/risc-v/src/ch59x/hardware/ch59x_adc.h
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

#ifndef __ARCH_RISCV_SRC_CH59X_HARDWARE_CH59X_ADC_H
#define __ARCH_RISCV_SRC_CH59X_HARDWARE_CH59X_ADC_H

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include "hardware/ch59x_memorymap.h"

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/* Register addresses *******************************************************/

#define CH59X_ADC_CHANNEL    (CH59X_ADC_BASE + 0x0000)  /* 8-bit */
#define CH59X_ADC_CFG        (CH59X_ADC_BASE + 0x0001)  /* 8-bit */
#define CH59X_ADC_CONVERT    (CH59X_ADC_BASE + 0x0002)  /* 8-bit */
#define CH59X_ADC_DATA       (CH59X_ADC_BASE + 0x0004)  /* 16-bit */

/* Register bit definitions *************************************************/

#define ADC_CFG_POWER_ON     (1 << 0)
#define ADC_CFG_BUF_EN       (1 << 1)  /* Input buffer */
#define ADC_CFG_OFS_TEST     (1 << 3)  /* Short input for offset calib */
#define ADC_CFG_PGA_0DB      (2 << 4)  /* 0 dB (2.1 V full scale) */
#define ADC_CFG_CLK_3_2MHZ   (0 << 6)  /* 3.2 MHz sampling clock */

#define ADC_CONVERT_START    (1 << 0)  /* Clears itself when done */

#define ADC_DATA_MASK        0x0fff

#endif /* __ARCH_RISCV_SRC_CH59X_HARDWARE_CH59X_ADC_H */
