/****************************************************************************
 * arch/arm/src/stm32h5/stm32_i3c.h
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

#ifndef __ARCH_ARM_SRC_STM32H5_STM32_I3C_H
#define __ARCH_ARM_SRC_STM32H5_STM32_I3C_H

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>
#include <nuttx/i3c/master.h>

#include "chip.h"
#include "hardware/stm32_i3c.h"

#ifndef __ASSEMBLY__

#if defined(__cplusplus)
extern "C"
{
#endif

/****************************************************************************
 * Public Function Prototypes
 ****************************************************************************/

/****************************************************************************
 * Name: stm32_i3cbus_initialize
 *
 * Description:
 *   Initialize the selected I3C port as bus controller and register it with
 *   the I3C framework.  This runs the bus initialization (RSTDAA, DISEC,
 *   ENTDAA) and registers /dev/i3c<i3cbus> and, for legacy I2C targets on
 *   the same bus, /dev/i2c<i2cbus>.
 *
 * Input Parameters:
 *   port   - I3C peripheral number (1 or 2)
 *   i3cbus - Minor number of the /dev/i3cN character driver
 *   i2cbus - Minor number of the /dev/i2cN character driver
 *
 * Returned Value:
 *   The I3C master controller on success; NULL on failure.
 *
 ****************************************************************************/

FAR struct i3c_master_controller *stm32_i3cbus_initialize(int port,
                                                          int i3cbus,
                                                          int i2cbus);

/****************************************************************************
 * Name: stm32_i3cbus_uninitialize
 *
 * Description:
 *   Unregister the controller from the I3C framework and disable it.
 *
 * Input Parameters:
 *   master - Value returned by stm32_i3cbus_initialize()
 *
 * Returned Value:
 *   OK on success; a negated errno value on failure.
 *
 ****************************************************************************/

int stm32_i3cbus_uninitialize(FAR struct i3c_master_controller *master);

#if defined(__cplusplus)
}
#endif

#endif /* __ASSEMBLY__ */
#endif /* __ARCH_ARM_SRC_STM32H5_STM32_I3C_H */
