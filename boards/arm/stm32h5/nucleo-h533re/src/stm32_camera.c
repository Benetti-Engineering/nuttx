/****************************************************************************
 * boards/arm/stm32h5/nucleo-h533re/src/stm32_camera.c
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

#include <nuttx/arch.h>
#include <nuttx/i2c/i2c_master.h>
#include <nuttx/video/imgdata.h>
#include <nuttx/video/imgsensor.h>
#include <nuttx/video/v4l2_cap.h>
#include <arch/board/board.h>

#ifdef CONFIG_VIDEO_OV2640_SENSOR
#  include <nuttx/video/ov2640.h>
#else
#  include <nuttx/video/gc0308.h>
#endif

#include "arm_internal.h"
#include "stm32_dcmi.h"
#include "stm32_gpio.h"
#include "stm32_i2c.h"
#include "hardware/stm32_rcc.h"
#include "nucleo-h533re.h"

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/* Time with the clock on before the first access to the sensor */

#define CAMERA_CLOCK_DELAY_MS  10

/* Frame size of the GC0308, which its driver sets once */

#define CAMERA_GC0308_WIDTH    320
#define CAMERA_GC0308_HEIGHT   240

/****************************************************************************
 * Public Functions
 ****************************************************************************/

/****************************************************************************
 * Name: stm32_camera_setup
 *
 * Description:
 *   Start the input clock of the camera module and register the DCMI and
 *   the sensor on I2C2 with the V4L2 capture driver, and create
 *   /dev/video unless the camera example, which creates it, is built.
 *
 * Returned Value:
 *   Zero (OK) on success; a negated errno value on failure.
 *
 ****************************************************************************/

int stm32_camera_setup(void)
{
  struct i2c_master_s *i2c;
  struct imgsensor_s *sensor;
  int ret;

  /* Input clock of the sensor, which its control bus needs too */

  stm32_configgpio(GPIO_CAMERA_XCLK);
  modifyreg32(STM32_RCC_CFGR1,
              RCC_CFGR1_MCO1SEL_MASK | RCC_CFGR1_MCO1PRE_MASK,
              BOARD_CAMERA_MCO1);
  up_mdelay(CAMERA_CLOCK_DELAY_MS);

  i2c = stm32_i2cbus_initialize(2);
  if (i2c == NULL)
    {
      return -ENODEV;
    }

#ifdef CONFIG_VIDEO_OV2640_SENSOR
  sensor = ov2640_sensor_initialize(i2c);
#else
  sensor = gc0308_initialize(i2c, CAMERA_GC0308_WIDTH,
                             CAMERA_GC0308_HEIGHT);
#endif

  if (sensor == NULL)
    {
      stm32_i2cbus_uninitialize(i2c);
      return -ENOMEM;
    }

  imgdata_register(stm32_dcmi_initialize());
  ret = imgsensor_register(sensor);
  if (ret < 0)
    {
      return ret;
    }

#ifndef CONFIG_EXAMPLES_CAMERA
  /* The camera example creates /dev/video itself */

  ret = capture_initialize("/dev/video");
#endif

  return ret;
}
