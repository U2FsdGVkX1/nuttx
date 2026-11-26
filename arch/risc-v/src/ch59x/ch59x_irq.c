/****************************************************************************
 * arch/risc-v/src/ch59x/ch59x_irq.c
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

#include <stdint.h>
#include <assert.h>

#include <nuttx/arch.h>
#include <nuttx/irq.h>

#include "riscv_internal.h"
#include "chip.h"
#include "hardware/ch59x_pfic.h"

/****************************************************************************
 * Public Functions
 ****************************************************************************/

/****************************************************************************
 * Name: up_irqinitialize
 ****************************************************************************/

void up_irqinitialize(void)
{
  /* Interrupts are still off since reset, which enables no PFIC vector */

  riscv_exception_attach();

#ifndef CONFIG_SUPPRESS_INTERRUPTS
  riscv_color_intstack();
  up_irq_enable();
#endif
}

/****************************************************************************
 * Name: up_disable_irq
 ****************************************************************************/

void up_disable_irq(int irq)
{
  int vector = irq - RISCV_IRQ_ASYNC;

  DEBUGASSERT(vector >= 0 && vector < CH59X_NVECTORS);
  putreg32(1 << (vector & 31), CH59X_PFIC_IRER(vector >> 5));
}

/****************************************************************************
 * Name: up_enable_irq
 ****************************************************************************/

void up_enable_irq(int irq)
{
  int vector = irq - RISCV_IRQ_ASYNC;

  DEBUGASSERT(vector >= 0 && vector < CH59X_NVECTORS);
  putreg32(1 << (vector & 31), CH59X_PFIC_IENR(vector >> 5));
}

/****************************************************************************
 * Name: up_irq_enable
 *
 * Description:
 *   Return the current interrupt state and enable interrupts.  The PFIC
 *   gates each source; mstatus.MIE is the only global switch.
 *
 ****************************************************************************/

irqstate_t up_irq_enable(void)
{
  return READ_AND_SET_CSR(CSR_MSTATUS, MSTATUS_MIE);
}

/****************************************************************************
 * Name: riscv_dispatch_irq
 *
 * Description:
 *   mcause holds the exception code, or the interrupt flag and the PFIC
 *   vector number.
 *
 ****************************************************************************/

void *riscv_dispatch_irq(uintptr_t vector, uintreg_t *regs)
{
  int irq = vector & ~RISCV_IRQ_BIT;

  if ((vector & RISCV_IRQ_BIT) != 0)
    {
      irq += RISCV_IRQ_ASYNC;
      if (irq == CH59X_IRQ_SYSTICK)
        {
          /* CNTIF stays latched until cleared.  Park CMPH first in case a
           * compare behind the count re-asserts it, and clear before the
           * timer callback programs the next deadline.
           */

          putreg32(UINT32_MAX, CH59X_SYSTICK_CMPH);
          putreg32(0, CH59X_SYSTICK_SR);
        }
    }

  return riscv_doirq(irq, regs);
}
