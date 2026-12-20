/****************************************************************************
 * boards/arm/stm32h5/nucleo-h533re/src/stm32_i3c.c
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

#include "stm32_i3c.h"
#include "nucleo-h533re.h"

#ifdef HAVE_I3C

/****************************************************************************
 * Public Functions
 ****************************************************************************/

/****************************************************************************
 * Name: stm32_i3c_setup
 *
 * Description:
 *   Initialize the I3C controllers.  I3C1 is /dev/i3c0 and I3C2 is
 *   /dev/i3c1; the legacy I2C targets on them are reached through
 *   /dev/i2c11 and /dev/i2c12, away from the I2Cn buses (/dev/i2cn).
 *
 ****************************************************************************/

int stm32_i3c_setup(void)
{
  int ret = OK;

#ifdef CONFIG_STM32_I3C1
  if (stm32_i3cbus_initialize(1, 0, 11) == NULL)
    {
      syslog(LOG_ERR, "ERROR: I3C1 initialization failed\n");
      ret = -ENODEV;
    }
#endif

#ifdef CONFIG_STM32_I3C2
  if (stm32_i3cbus_initialize(2, 1, 12) == NULL)
    {
      syslog(LOG_ERR, "ERROR: I3C2 initialization failed\n");
      ret = -ENODEV;
    }
#endif

  return ret;
}

#endif /* HAVE_I3C */
