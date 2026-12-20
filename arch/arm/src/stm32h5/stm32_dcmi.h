/****************************************************************************
 * arch/arm/src/stm32h5/stm32_dcmi.h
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

#ifndef __ARCH_ARM_SRC_STM32H5_STM32_DCMI_H
#define __ARCH_ARM_SRC_STM32H5_STM32_DCMI_H

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>
#include <nuttx/video/imgdata.h>

#include "hardware/stm32_dcmi.h"

/****************************************************************************
 * Public Function Prototypes
 ****************************************************************************/

#ifndef __ASSEMBLY__

#if defined(__cplusplus)
extern "C"
{
#endif

/****************************************************************************
 * Name: stm32_dcmi_initialize
 *
 * Description:
 *   Return the DCMI as an image data driver, to be registered with
 *   imgdata_register().  The board.h file provides the GPIO_DCMI_* pins
 *   (D0 to D7, PIXCLK, HSYNC and VSYNC) and BOARD_DCMI_POLARITY, the
 *   DCMI_CR_PCKPOL, DCMI_CR_HSPOL and DCMI_CR_VSPOL bits of the sensor.
 *
 * Returned Value:
 *   The image data driver.
 *
 ****************************************************************************/

struct imgdata_s *stm32_dcmi_initialize(void);

#if defined(__cplusplus)
}
#endif

#endif /* __ASSEMBLY__ */
#endif /* __ARCH_ARM_SRC_STM32H5_STM32_DCMI_H */
