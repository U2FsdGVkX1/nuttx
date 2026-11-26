/****************************************************************************
 * boards/risc-v/ch59x/vsai-facemask/src/ch59x_boot.c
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

#include <errno.h>
#include <syslog.h>

#include <nuttx/board.h>
#include <nuttx/fs/fs.h>

#ifdef CONFIG_CH59X_BLE
#  include "ch59x_ble.h"
#endif

#ifdef CONFIG_VSAI_FACEMASK_PDMATRIX
#  include <arch/board/facemask.h>
#endif

#include "vsai-facemask.h"

/****************************************************************************
 * Public Functions
 ****************************************************************************/

/****************************************************************************
 * Name: board_late_initialize
 *
 * Description:
 *   Bind each lower half to its upper half: the drivers hand out lower
 *   halves, and only this decides what appears in /dev.  This runs in the
 *   AppBringUp thread before the application starts.
 *
 ****************************************************************************/

#ifdef CONFIG_BOARD_LATE_INITIALIZE
void board_late_initialize(void)
{
  int ret;

#ifdef CONFIG_FS_PROCFS
  ret = nx_mount(NULL, "/proc", "procfs", 0, NULL);
  if (ret < 0)
    {
      syslog(LOG_ERR, "ERROR: Failed to mount procfs: %d\n", ret);
    }
#endif

#ifdef CONFIG_VSAI_FACEMASK_PDMATRIX
  ret = ch59x_pdmatrix_initialize();
  if (ret < 0)
    {
      syslog(LOG_ERR, "ERROR: Failed to register %s: %d\n",
             PDMATRIX_DEVPATH, ret);
    }
#endif

#ifdef CONFIG_WS2812
  {
    struct ws2812_dev_s *leds = ch59x_sm16824e_initialize(
      GPIO_SM16824E_DIN, CONFIG_WS2812_LED_COUNT,
      CONFIG_VSAI_FACEMASK_LED_GAIN);

    ret = leds != NULL ? ws2812_register("/dev/leds0", leds) : -ENOMEM;
    if (ret < 0)
      {
        syslog(LOG_ERR, "ERROR: Failed to register /dev/leds0: %d\n", ret);
      }
  }
#endif

#ifdef CONFIG_CH59X_BLE
  ret = bt_driver_register(ch59x_ble_initialize());
  if (ret < 0)
    {
      syslog(LOG_ERR, "ERROR: Failed to register BLE: %d\n", ret);
    }
#endif

  UNUSED(ret);
}
#endif
