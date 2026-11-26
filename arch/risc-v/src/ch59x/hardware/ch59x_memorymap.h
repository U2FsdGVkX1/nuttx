/****************************************************************************
 * arch/risc-v/src/ch59x/hardware/ch59x_memorymap.h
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

#ifndef __ARCH_RISCV_SRC_CH59X_HARDWARE_CH59X_MEMORYMAP_H
#define __ARCH_RISCV_SRC_CH59X_HARDWARE_CH59X_MEMORYMAP_H

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

#define CH59X_SYS_BASE      0x40001000  /* Clock, safe access, pin mux */
#define CH59X_ADC_BASE      0x40001058
#define CH59X_GPIOA_BASE    0x400010a0
#define CH59X_GPIOB_BASE    0x400010c0
#define CH59X_FLASHCTL_BASE 0x40001800
#define CH59X_TMR0_BASE     0x40002000
#define CH59X_UART1_BASE    0x40003400

/* BLE radio: baseband, link layer engine and RF front end */

#define CH59X_BB_BASE       0x4000c100
#define CH59X_LLE_BASE      0x4000c200
#define CH59X_RF_BASE       0x4000d000

/* QingKe V4C core peripherals */

#define CH59X_PFIC_BASE     0xe000e000
#define CH59X_SYSTICK_BASE  0xe000f000

/* Factory MAC address in the chip information area */

#define CH59X_MAC_ADDR      0x0007f018

#endif /* __ARCH_RISCV_SRC_CH59X_HARDWARE_CH59X_MEMORYMAP_H */
