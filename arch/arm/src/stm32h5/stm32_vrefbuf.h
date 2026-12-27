/****************************************************************************
 * arch/arm/src/stm32h5/stm32_vrefbuf.h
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

#ifndef __ARCH_ARM_SRC_STM32H5_STM32_VREFBUF_H
#define __ARCH_ARM_SRC_STM32H5_STM32_VREFBUF_H

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>

#ifndef __ASSEMBLY__

/****************************************************************************
 * Public Function Prototypes
 ****************************************************************************/

#ifdef __cplusplus
extern "C"
{
#endif

/****************************************************************************
 * Name: stm32_vrefbuf_initialize
 *
 * Description:
 *   Configure the voltage reference buffer as selected in Kconfig: either
 *   the internal reference driven on VREF+ at the selected voltage, or the
 *   buffer off with VREF+ an input for an external reference.  Called from
 *   stm32_clockconfig(), before the ADC and DAC are set up.
 *
 * Returned Value:
 *   Zero (OK) on success; -ETIMEDOUT if the buffer did not become ready.
 *
 ****************************************************************************/

#ifdef CONFIG_STM32_VREFBUF
int stm32_vrefbuf_initialize(void);
#endif

#ifdef __cplusplus
}
#endif

#endif /* __ASSEMBLY__ */
#endif /* __ARCH_ARM_SRC_STM32H5_STM32_VREFBUF_H */
