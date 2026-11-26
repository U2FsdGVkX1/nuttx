/****************************************************************************
 * arch/risc-v/src/ch59x/hardware/ch59x_uart.h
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

#ifndef __ARCH_RISCV_SRC_CH59X_HARDWARE_CH59X_UART_H
#define __ARCH_RISCV_SRC_CH59X_HARDWARE_CH59X_UART_H

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include "hardware/ch59x_memorymap.h"

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/* Register offsets (8-bit registers unless noted) **************************/

#define UART_MCR_OFFSET    0x0000
#define UART_IER_OFFSET    0x0001
#define UART_FCR_OFFSET    0x0002
#define UART_LCR_OFFSET    0x0003
#define UART_IIR_OFFSET    0x0004
#define UART_LSR_OFFSET    0x0005
#define UART_RBR_OFFSET    0x0008  /* Read */
#define UART_THR_OFFSET    0x0008  /* Write */
#define UART_TFC_OFFSET    0x000b  /* TX FIFO count */
#define UART_DL_OFFSET     0x000c  /* 16-bit divisor latch */
#define UART_DIV_OFFSET    0x000e  /* Prescaler */

/* Register bit definitions *************************************************/

#define UART_MCR_INT_OE    (1 << 3)  /* Interrupt output enable */

#define UART_IER_RECV_RDY  (1 << 0)  /* RX data ready interrupt */
#define UART_IER_THR_EMPTY (1 << 1)  /* THR empty interrupt */
#define UART_IER_TXD_EN    (1 << 6)  /* TXD pin output enable */

#define UART_FCR_FIFO_EN   (1 << 0)
#define UART_FCR_TRIG_4    (2 << 6)  /* RX interrupt at 4 bytes */

#define UART_LCR_8N1       0x03

#define UART_IIR_NO_INT    (1 << 0)
#define UART_IIR_MASK      0x0f
#define UART_IIR_THR_EMPTY 0x02

#define UART_LSR_DATA_RDY  (1 << 0)
#define UART_LSR_TX_ALLEMP (1 << 6)  /* TX FIFO and shifter empty */

#define UART_FIFO_SIZE     8

#endif /* __ARCH_RISCV_SRC_CH59X_HARDWARE_CH59X_UART_H */
