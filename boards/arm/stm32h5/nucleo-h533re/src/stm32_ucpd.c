/****************************************************************************
 * boards/arm/stm32h5/nucleo-h533re/src/stm32_ucpd.c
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

#include <nuttx/usb/typec.h>

#include "stm32_ucpd.h"
#include "nucleo-h533re.h"

#ifdef HAVE_UCPD

/* UCPD1_CC1/CC2 (PB13/PB14) are also used by these peripherals */

#if defined(CONFIG_STM32_SPI2) || defined(CONFIG_STM32_I2S2) || \
    defined(CONFIG_STM32_USART1) || defined(CONFIG_STM32_FDCAN2)
#  error "UCPD1 uses PB13/PB14: disable SPI2, I2S2, USART1 and FDCAN2"
#endif

/****************************************************************************
 * Public Functions
 ****************************************************************************/

/****************************************************************************
 * Name: stm32_ucpd_setup
 *
 * Description:
 *   Initialize UCPD1 and register it as /dev/typec0.
 *
 ****************************************************************************/

int stm32_ucpd_setup(void)
{
  FAR struct typec_lowerhalf_s *lower;

  lower = stm32_ucpd_initialize();
  if (lower == NULL)
    {
      return -ENODEV;
    }

  return typec_register("/dev/typec0", lower);
}

#endif /* HAVE_UCPD */
