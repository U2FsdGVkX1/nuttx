/****************************************************************************
 * arch/risc-v/src/ch59x/ch59x_gpio.c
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

#include "riscv_internal.h"
#include "ch59x_gpio.h"

/****************************************************************************
 * Public Functions
 ****************************************************************************/

/****************************************************************************
 * Name: ch59x_gpio_config
 *
 * Description:
 *   Make the pin a push-pull output (5 mA or 20 mA), setting its level
 *   first so that it starts out driving that.
 *
 ****************************************************************************/

void ch59x_gpio_config(gpio_pinset_t cfg)
{
  uintptr_t base = GPIO_BASE(cfg);
  uint32_t mask = GPIO_MASK(cfg);

  ch59x_gpio_write(cfg, (cfg & GPIO_VALUE_ONE) != 0);
  modifyreg32(base + GPIO_PD_DRV_OFFSET, mask,
              (cfg & GPIO_DRV_20MA) ? mask : 0);
  modifyreg32(base + GPIO_DIR_OFFSET, 0, mask);
}

/****************************************************************************
 * Name: ch59x_gpio_write
 ****************************************************************************/

void ch59x_gpio_write(gpio_pinset_t cfg, bool value)
{
  uint32_t mask = GPIO_MASK(cfg);

  modifyreg32(GPIO_BASE(cfg) + GPIO_OUT_OFFSET, mask, value ? mask : 0);
}

/****************************************************************************
 * Name: ch59x_gpio_write_masked
 *
 * Description:
 *   Atomically update all bits selected by mask on the given port in a
 *   single output register write (avoids multi-bit mux glitches).
 *
 ****************************************************************************/

void ch59x_gpio_write_masked(gpio_pinset_t port, uint32_t mask,
                             uint32_t value)
{
  modifyreg32(GPIO_BASE(port) + GPIO_OUT_OFFSET, mask, value & mask);
}
