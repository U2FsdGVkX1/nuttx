/****************************************************************************
 * arch/risc-v/src/ch59x/hardware/ch59x_sys.h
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

#ifndef __ARCH_RISCV_SRC_CH59X_HARDWARE_CH59X_SYS_H
#define __ARCH_RISCV_SRC_CH59X_HARDWARE_CH59X_SYS_H

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include "hardware/ch59x_memorymap.h"

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/* Register addresses *******************************************************/

#define CH59X_CLK_SYS_CFG     (CH59X_SYS_BASE + 0x0008)      /* 32-bit, safe */
#define CH59X_SAFE_ACCESS_SIG (CH59X_SYS_BASE + 0x0040)      /* 8-bit */
#define CH59X_PLL_CONFIG      (CH59X_SYS_BASE + 0x004b)      /* 8-bit, safe */
#define CH59X_FLASH_CFG       (CH59X_FLASHCTL_BASE + 0x0007) /* 8-bit, safe */

/* Register bit definitions *************************************************/

/* CLK_SYS_CFG: PLL source, 480 MHz / 8 = 60 MHz */

#define CLK_SYS_CFG_PLL_60MHZ 0x48
#define CLK_SYS_CFG_HSE_PWR   (1 << 18)  /* 32 MHz crystal powered */
#define CLK_SYS_CFG_PLL_PWR   (1 << 20)  /* PLL powered */

/* PLL_CONFIG and FLASH_CFG (WCH SetSysClock sequence) */

#define PLL_CONFIG_FLASH_LOW  (1 << 5)   /* Clear before PLL switch */
#define PLL_CONFIG_LOCK_EN    (1 << 7)   /* Set after flash timing update */
#define FLASH_CFG_60MHZ_SAFE  0x53       /* Safe wait-state timing at 60 MHz */

/* SAFE_ACCESS_SIG: these two writes open the safe registers for a few
 * times 16 clocks, after which they lock again by themselves.
 */

#define SAFE_ACCESS_SIG0      0x00
#define SAFE_ACCESS_SIG1      0x57
#define SAFE_ACCESS_SIG2      0xa8

#endif /* __ARCH_RISCV_SRC_CH59X_HARDWARE_CH59X_SYS_H */
