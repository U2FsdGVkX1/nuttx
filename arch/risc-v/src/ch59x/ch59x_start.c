/****************************************************************************
 * arch/risc-v/src/ch59x/ch59x_start.c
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

#include <nuttx/init.h>

#include "riscv_internal.h"
#include "chip.h"
#include "hardware/ch59x_sys.h"

/****************************************************************************
 * Private Functions
 ****************************************************************************/

static inline void safe_unlock(void)
{
  putreg8(SAFE_ACCESS_SIG1, CH59X_SAFE_ACCESS_SIG);
  putreg8(SAFE_ACCESS_SIG2, CH59X_SAFE_ACCESS_SIG);
}

/****************************************************************************
 * Name: ch59x_clockconfig
 *
 * Description:
 *   60 MHz from the PLL, as WCH's SetSysClock(CLK_SOURCE_PLL_60MHz).  The
 *   crystal and the PLL are powered at reset; this whole-register write
 *   keeps them so.  FLASH_CFG_60MHZ_SAFE (0x53) is the slower timing WCH
 *   uses on CH592A or below 2.3 V.
 *
 ****************************************************************************/

static void __ramfunc__ ch59x_clockconfig(void)
{
  safe_unlock();
  modreg8(0, PLL_CONFIG_FLASH_LOW, CH59X_PLL_CONFIG);

  safe_unlock();
  putreg32(CLK_SYS_CFG_PLL_60MHZ | CLK_SYS_CFG_HSE_PWR | CLK_SYS_CFG_PLL_PWR,
           CH59X_CLK_SYS_CFG);
  __asm__ __volatile__("nop\n nop\n nop\n nop");

  safe_unlock();
  putreg8(FLASH_CFG_60MHZ_SAFE, CH59X_FLASH_CFG);

  safe_unlock();
  modreg8(PLL_CONFIG_LOCK_EN, PLL_CONFIG_LOCK_EN, CH59X_PLL_CONFIG);
  putreg8(SAFE_ACCESS_SIG0, CH59X_SAFE_ACCESS_SIG);
}

/****************************************************************************
 * Public Functions
 ****************************************************************************/

/****************************************************************************
 * Name: __ch59x_start
 ****************************************************************************/

void __ch59x_start(void)
{
  const uint32_t *src;
  uint32_t *dest;

  /* Clear .bss */

  dest = (uint32_t *)_sbss;
  while (dest < (uint32_t *)_ebss)
    {
      *dest++ = 0;
    }

  /* Copy .data, which holds the RAM functions too, from FLASH */

  src  = (const uint32_t *)_eronly;
  dest = (uint32_t *)_sdata;
  while (dest < (uint32_t *)_edata)
    {
      *dest++ = *src++;
    }

  __asm__ __volatile__("fence.i" ::: "memory");

  ch59x_clockconfig();

#ifdef USE_EARLYSERIALINIT
  riscv_earlyserialinit();
#endif

  nx_start();

  for (; ; );
}
