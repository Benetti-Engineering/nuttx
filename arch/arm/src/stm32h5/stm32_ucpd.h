/****************************************************************************
 * arch/arm/src/stm32h5/stm32_ucpd.h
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

#ifndef __ARCH_ARM_SRC_STM32H5_STM32_UCPD_H
#define __ARCH_ARM_SRC_STM32H5_STM32_UCPD_H

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>

#include <nuttx/usb/typec.h>

#include "hardware/stm32_ucpd.h"

#ifndef __ASSEMBLY__

/****************************************************************************
 * Public Function Prototypes
 ****************************************************************************/

#ifdef __cplusplus
extern "C"
{
#endif

/****************************************************************************
 * Name: stm32_ucpd_initialize
 *
 * Description:
 *   Initialize UCPD1 as a sink (Rd on CC1 and CC2), then release the dead
 *   battery pull-downs, so that a source sees Rd without interruption.
 *   The CC pins are GPIO_UCPD1_CC1 and GPIO_UCPD1_CC2 if board.h defines
 *   them, else the only pins of the pin map.
 *
 * Returned Value:
 *   The Type-C lower half to pass to typec_register(), or NULL on failure.
 *
 ****************************************************************************/

#ifdef CONFIG_STM32_UCPD1
FAR struct typec_lowerhalf_s *stm32_ucpd_initialize(void);
#endif

#ifdef __cplusplus
}
#endif

#endif /* __ASSEMBLY__ */
#endif /* __ARCH_ARM_SRC_STM32H5_STM32_UCPD_H */
