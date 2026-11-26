/****************************************************************************
 * boards/risc-v/ch59x/vsai-facemask/include/facemask.h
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

#ifndef __BOARDS_RISCV_CH59X_VSAI_FACEMASK_INCLUDE_FACEMASK_H
#define __BOARDS_RISCV_CH59X_VSAI_FACEMASK_INCLUDE_FACEMASK_H

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>

#include <stdint.h>

#include <nuttx/fs/ioctl.h>

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/* SM16824E pixel word 0xWWRRGGBB channel shifts (OUTR=Y, OUTG=UV,
 * OUTB=R, OUTW=IR).
 */

#define FACEMASK_LED_YELLOW_SHIFT 16
#define FACEMASK_LED_VIOLET_SHIFT 8
#define FACEMASK_LED_RED_SHIFT    0
#define FACEMASK_LED_IR_SHIFT     24

/* Photodiode matrix character device.  read() returns the latest complete
 * frame, one uint16_t ADC code per photodiode in row-major order, and
 * waits for the next frame if that one was already read.
 */

#define PDMATRIX_DEVPATH          "/dev/pdmatrix0"

/* Photodiode matrix IOCTL commands */

#define PDMATIOC_GETGEOMETRY      _IOC(_BOARDBASE, 0x0001)

/****************************************************************************
 * Public Types
 ****************************************************************************/

struct pdmatrix_geometry_s
{
  uint8_t  rows;
  uint8_t  cols;
  uint16_t count;
  uint16_t rate_hz;
  uint16_t full_scale_mv;
};

#endif /* __BOARDS_RISCV_CH59X_VSAI_FACEMASK_INCLUDE_FACEMASK_H */
