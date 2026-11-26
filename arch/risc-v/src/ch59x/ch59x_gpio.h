/****************************************************************************
 * arch/risc-v/src/ch59x/ch59x_gpio.h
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

#ifndef __ARCH_RISCV_SRC_CH59X_CH59X_GPIO_H
#define __ARCH_RISCV_SRC_CH59X_CH59X_GPIO_H

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>

#include <stdbool.h>
#include <stdint.h>

#include "hardware/ch59x_gpio.h"

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/* Pin configuration: bits 0-4 pin, bit 5 port, bit 6 the initial level,
 * bit 7 the 20 mA output drive (5 mA without).  Every pin configured is a
 * push-pull output; pins reset to floating inputs without pulls, which is
 * also what an ADC input needs.
 */

#define GPIO_PIN_SHIFT   0
#define GPIO_PIN_MASK    (0x1f << GPIO_PIN_SHIFT)
#define GPIO_PIN(n)      ((n) << GPIO_PIN_SHIFT)

#define GPIO_PORT_SHIFT  5
#define GPIO_PORT_MASK   (1 << GPIO_PORT_SHIFT)
#define GPIO_PORTA       (0 << GPIO_PORT_SHIFT)
#define GPIO_PORTB       (1 << GPIO_PORT_SHIFT)

#define GPIO_VALUE_ONE   (1 << 6)
#define GPIO_DRV_20MA    (1 << 7)

/* Port registers and pin mask of a pin configuration */

#define GPIO_BASE(cfg)   (((cfg) & GPIO_PORT_MASK) ? CH59X_GPIOB_BASE : \
                          CH59X_GPIOA_BASE)
#define GPIO_MASK(cfg)   (1u << ((cfg) & GPIO_PIN_MASK))

/****************************************************************************
 * Public Types
 ****************************************************************************/

typedef uint8_t gpio_pinset_t;

/****************************************************************************
 * Public Function Prototypes
 ****************************************************************************/

void ch59x_gpio_config(gpio_pinset_t cfg);
void ch59x_gpio_write(gpio_pinset_t cfg, bool value);
void ch59x_gpio_write_masked(gpio_pinset_t port, uint32_t mask,
                             uint32_t value);

#endif /* __ARCH_RISCV_SRC_CH59X_CH59X_GPIO_H */
