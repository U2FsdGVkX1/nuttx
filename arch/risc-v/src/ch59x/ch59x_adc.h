/****************************************************************************
 * arch/risc-v/src/ch59x/ch59x_adc.h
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

#ifndef __ARCH_RISCV_SRC_CH59X_CH59X_ADC_H
#define __ARCH_RISCV_SRC_CH59X_CH59X_ADC_H

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>

#include <stdint.h>

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/* External single-ended range at the driver's fixed 0 dB PGA setting */

#define CH59X_ADC_FULL_SCALE_MV 2100

/****************************************************************************
 * Public Function Prototypes
 ****************************************************************************/

/****************************************************************************
 * Name: ch59x_adc_acquire / ch59x_adc_release
 *
 * Description:
 *   Reference-counted power-on and rough offset calibration for kernel
 *   consumers that sample directly via ch59x_adc_sample_single().  The
 *   sampled pins must still be the floating inputs they are after reset.
 *
 ****************************************************************************/

void ch59x_adc_acquire(void);
void ch59x_adc_release(void);

/****************************************************************************
 * Name: ch59x_adc_sample_single
 *
 * Description:
 *   Perform one calibrated single-ended 12-bit conversion on the given
 *   external channel (0..13).  Safe to call from thread or ISR context
 *   while the ADC is acquired.
 *
 ****************************************************************************/

uint16_t ch59x_adc_sample_single(uint8_t channel);

#endif /* __ARCH_RISCV_SRC_CH59X_CH59X_ADC_H */
