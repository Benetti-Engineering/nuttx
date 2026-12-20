/****************************************************************************
 * boards/arm/stm32h5/nucleo-h533re/src/stm32_i2schar.c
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
#include <nuttx/debug.h>

#include <nuttx/audio/i2s.h>

#include "stm32_i2s.h"
#include "nucleo-h533re.h"

#ifdef HAVE_I2SCHAR

/****************************************************************************
 * Public Functions
 ****************************************************************************/

/****************************************************************************
 * Name: stm32_i2schar_setup
 *
 * Description:
 *   Initialize I2S2 and register it as the I2S character device
 *   /dev/i2schar<minor>.
 *
 ****************************************************************************/

int stm32_i2schar_setup(int minor)
{
  struct i2s_dev_s *i2s;
  int ret;

  i2s = stm32_i2sbus_initialize(2);
  if (i2s == NULL)
    {
      i2serr("ERROR: stm32_i2sbus_initialize(2) failed\n");
      return -ENODEV;
    }

  ret = i2schar_register(i2s, minor);
  if (ret < 0)
    {
      i2serr("ERROR: i2schar_register failed: %d\n", ret);
    }

  return ret;
}

#endif /* HAVE_I2SCHAR */
