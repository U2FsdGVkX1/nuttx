/****************************************************************************
 * arch/risc-v/src/ch59x/ch59x_timerisr.c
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

#include <nuttx/arch.h>
#include <nuttx/irq.h>
#include <nuttx/timers/arch_alarm.h>

#include "riscv_internal.h"
#include "riscv_mtimer.h"
#include "chip.h"
#include "hardware/ch59x_pfic.h"

/****************************************************************************
 * Public Functions
 ****************************************************************************/

/****************************************************************************
 * Name: up_timer_initialize
 ****************************************************************************/

void up_timer_initialize(void)
{
  struct oneshot_lowerhalf_s *lower =
    riscv_mtimer_initialize(CH59X_SYSTICK_CNTL, CH59X_SYSTICK_CMPL,
                            CH59X_IRQ_SYSTICK, CH59X_HCLK_FREQUENCY);

  /* The SysTick is stopped at reset; riscv_mtimer_initialize() parked its
   * compare at UINT64_MAX before enabling the IRQ.
   */

  putreg32(0, CH59X_SYSTICK_SR);
  putreg32(SYSTICK_CTLR_STCLK | SYSTICK_CTLR_STIE | SYSTICK_CTLR_STE,
           CH59X_SYSTICK_CTLR);

  up_alarm_set_lowerhalf(lower);
}
