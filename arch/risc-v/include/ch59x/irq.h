/****************************************************************************
 * arch/risc-v/include/ch59x/irq.h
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

#ifndef __ARCH_RISCV_INCLUDE_CH59X_IRQ_H
#define __ARCH_RISCV_INCLUDE_CH59X_IRQ_H

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <arch/irq.h>

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/* An interrupt sets mcause to its PFIC vector number, which maps to
 * IRQ = RISCV_IRQ_ASYNC + vector.
 */

#define CH59X_IRQ_SYSTICK  (RISCV_IRQ_ASYNC + 12)
#define CH59X_IRQ_SWI      (RISCV_IRQ_ASYNC + 14)
#define CH59X_IRQ_TMR0     (RISCV_IRQ_ASYNC + 16)
#define CH59X_IRQ_GPIOA    (RISCV_IRQ_ASYNC + 17)
#define CH59X_IRQ_GPIOB    (RISCV_IRQ_ASYNC + 18)
#define CH59X_IRQ_SPI0     (RISCV_IRQ_ASYNC + 19)
#define CH59X_IRQ_BB       (RISCV_IRQ_ASYNC + 20)
#define CH59X_IRQ_LLE      (RISCV_IRQ_ASYNC + 21)
#define CH59X_IRQ_USB      (RISCV_IRQ_ASYNC + 22)
#define CH59X_IRQ_TMR1     (RISCV_IRQ_ASYNC + 24)
#define CH59X_IRQ_TMR2     (RISCV_IRQ_ASYNC + 25)
#define CH59X_IRQ_UART0    (RISCV_IRQ_ASYNC + 26)
#define CH59X_IRQ_UART1    (RISCV_IRQ_ASYNC + 27)
#define CH59X_IRQ_RTC      (RISCV_IRQ_ASYNC + 28)
#define CH59X_IRQ_ADC      (RISCV_IRQ_ASYNC + 29)
#define CH59X_IRQ_I2C      (RISCV_IRQ_ASYNC + 30)
#define CH59X_IRQ_PWMX     (RISCV_IRQ_ASYNC + 31)
#define CH59X_IRQ_TMR3     (RISCV_IRQ_ASYNC + 32)
#define CH59X_IRQ_UART2    (RISCV_IRQ_ASYNC + 33)
#define CH59X_IRQ_UART3    (RISCV_IRQ_ASYNC + 34)
#define CH59X_IRQ_WDOG_BAT (RISCV_IRQ_ASYNC + 35)

#define CH59X_NVECTORS     36
#define NR_IRQS            (RISCV_IRQ_ASYNC + CH59X_NVECTORS)

#endif /* __ARCH_RISCV_INCLUDE_CH59X_IRQ_H */
