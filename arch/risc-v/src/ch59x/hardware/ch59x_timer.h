/****************************************************************************
 * arch/risc-v/src/ch59x/hardware/ch59x_timer.h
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

#ifndef __ARCH_RISCV_SRC_CH59X_HARDWARE_CH59X_TIMER_H
#define __ARCH_RISCV_SRC_CH59X_HARDWARE_CH59X_TIMER_H

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include "hardware/ch59x_memorymap.h"

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/* Register offsets (TMR0..TMR3) */

#define TMR_CTRL_MOD_OFFSET  0x0000  /* 8-bit: mode control */
#define TMR_INTER_EN_OFFSET  0x0002  /* 8-bit: interrupt enable */
#define TMR_INT_FLAG_OFFSET  0x0006  /* 8-bit: interrupt flags (W1C) */
#define TMR_CNT_END_OFFSET   0x000c  /* 32-bit: period (low 26 bits) */

/* Register bit definitions *************************************************/

#define TMR_CTRL_ALL_CLEAR   (1 << 1)
#define TMR_CTRL_COUNT_EN    (1 << 2)

#define TMR_IE_CYC_END       (1 << 0)
#define TMR_IF_CYC_END       (1 << 0)

#define TMR_CNT_END_MAX      ((1u << 26) - 1)

#endif /* __ARCH_RISCV_SRC_CH59X_HARDWARE_CH59X_TIMER_H */
