/****************************************************************************
 * arch/risc-v/src/ch59x/hardware/ch59x_pfic.h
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

#ifndef __ARCH_RISCV_SRC_CH59X_HARDWARE_CH59X_PFIC_H
#define __ARCH_RISCV_SRC_CH59X_HARDWARE_CH59X_PFIC_H

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include "hardware/ch59x_memorymap.h"

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/* PFIC: one bit per vector, write 1 to act */

#define CH59X_PFIC_IENR(n)    (CH59X_PFIC_BASE + 0x0100 + 4 * (n))
#define CH59X_PFIC_IRER(n)    (CH59X_PFIC_BASE + 0x0180 + 4 * (n))

/* SysTick: a 64-bit up counter at HCLK; CNT and CMP give low words */

#define CH59X_SYSTICK_CTLR    (CH59X_SYSTICK_BASE + 0x0000)
#define CH59X_SYSTICK_SR      (CH59X_SYSTICK_BASE + 0x0004)
#define CH59X_SYSTICK_CNTL    (CH59X_SYSTICK_BASE + 0x0008)
#define CH59X_SYSTICK_CMPL    (CH59X_SYSTICK_BASE + 0x0010)
#define CH59X_SYSTICK_CMPH    (CH59X_SYSTICK_BASE + 0x0014)

#define SYSTICK_CTLR_STE      (1 << 0)  /* Counter enable */
#define SYSTICK_CTLR_STIE     (1 << 1)  /* Interrupt enable */
#define SYSTICK_CTLR_STCLK    (1 << 2)  /* Count HCLK, not HCLK / 8 */

#endif /* __ARCH_RISCV_SRC_CH59X_HARDWARE_CH59X_PFIC_H */
