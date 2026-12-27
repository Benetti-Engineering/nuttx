/****************************************************************************
 * boards/arm/stm32h5/nucleo-h533re/src/stm32_cec.c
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
#include <nuttx/cec/cec.h>

#include "stm32_cec.h"
#include "nucleo-h533re.h"

#ifdef HAVE_CEC

/****************************************************************************
 * Public Functions
 ****************************************************************************/

/****************************************************************************
 * Name: stm32_cec_setup
 *
 * Description:
 *   Register the HDMI-CEC driver as /dev/cec0.
 *
 ****************************************************************************/

int stm32_cec_setup(void)
{
  FAR struct cec_lowerhalf_s *lower;
  int ret;

  lower = stm32_cec_initialize();
  if (lower == NULL)
    {
      return -ENODEV;
    }

  ret = cec_register("/dev/cec0", lower);
  if (ret < 0)
    {
      _err("ERROR: cec_register() failed: %d\n", ret);
    }

  return ret;
}

#endif /* HAVE_CEC */
