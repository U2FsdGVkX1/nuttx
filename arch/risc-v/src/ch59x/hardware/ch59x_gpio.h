/****************************************************************************
 * arch/risc-v/src/ch59x/hardware/ch59x_gpio.h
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

#ifndef __ARCH_RISCV_SRC_CH59X_HARDWARE_CH59X_GPIO_H
#define __ARCH_RISCV_SRC_CH59X_HARDWARE_CH59X_GPIO_H

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include "hardware/ch59x_memorymap.h"

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/* Register offsets, the same for port A and B; one bit per pin */

#define GPIO_DIR_OFFSET     0x0000  /* 1 = output */
#define GPIO_OUT_OFFSET     0x0008  /* Output level */
#define GPIO_CLR_OFFSET     0x000c  /* Write 1 to clear output */
#define GPIO_PD_DRV_OFFSET  0x0014  /* Input pull-down / output 20 mA drive */

#endif /* __ARCH_RISCV_SRC_CH59X_HARDWARE_CH59X_GPIO_H */
