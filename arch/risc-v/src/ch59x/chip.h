/****************************************************************************
 * arch/risc-v/src/ch59x/chip.h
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

#ifndef __ARCH_RISCV_SRC_CH59X_CHIP_H
#define __ARCH_RISCV_SRC_CH59X_CHIP_H

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>
#include <nuttx/compiler.h>

#include <arch/chip/chip.h>

#include "riscv_common_memorymap.h"
#include "hardware/ch59x_memorymap.h"

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/* HCLK, which also clocks the SysTick: the PLL setting of __ch59x_start */

#define CH59X_HCLK_FREQUENCY 60000000

/* Code that must not stall on flash wait states (radio timing, LED bit
 * timing).  The linker script keeps .ramfunc in .data, so it is copied to
 * SRAM along with the initialized data.
 */

#ifdef CONFIG_ARCH_RAMFUNCS
#  define __ramfunc__ locate_code(".ramfunc") noinline_function
#else
#  define __ramfunc__
#endif

#endif /* __ARCH_RISCV_SRC_CH59X_CHIP_H */
