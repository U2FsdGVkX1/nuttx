/****************************************************************************
 * arch/risc-v/src/ch59x/ch59x_head.S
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

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>

#include "chip.h"
#include "riscv_internal.h"

/****************************************************************************
 * Public Symbols
 ****************************************************************************/

  .extern __trap_vec

  /* The CPU starts executing at address 0, where the linker script places
   * this section.
   */

  .section .start, "ax"
  .global __start
  .type   __start, function

__start:

  /* Reset leaves interrupts off, and the QingKe hardware stacking and
   * interrupt nesting too, as NuttX wants them.  Set the stack pointer to
   * the idle thread stack.
   */

  .option push
  .option norelax
  la    gp, __global_pointer$
  .option pop
  la    sp, _ebss + SMP_STACK_SIZE

  /* Direct mode: every trap enters __trap_vec, mcause gives the PFIC
   * vector number.
   */

  la    t0, __trap_vec
  csrw  CSR_MTVEC, t0

  jal   x1, __ch59x_start

  /* We shouldn't return from __ch59x_start */

1:
  j     1b
