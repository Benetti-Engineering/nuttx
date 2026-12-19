/****************************************************************************
 * boards/arm/stm32h5/nucleo-h533re/src/stm32_pwm.c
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

#include <stdio.h>
#include <stdbool.h>
#include <errno.h>
#include <nuttx/debug.h>

#include <nuttx/timers/pwm.h>
#include <arch/board/board.h>

#include "stm32_pwm.h"
#include "nucleo-h533re.h"

#ifdef CONFIG_PWM

/****************************************************************************
 * Private Data
 ****************************************************************************/

/* The timers that are configured for PWM, in the order of registration */

static const uint8_t g_pwmtimers[] =
{
#ifdef CONFIG_STM32_TIM1_PWM
  1,
#endif
#ifdef CONFIG_STM32_TIM2_PWM
  2,
#endif
#ifdef CONFIG_STM32_TIM3_PWM
  3,
#endif
#ifdef CONFIG_STM32_TIM4_PWM
  4,
#endif
#ifdef CONFIG_STM32_TIM5_PWM
  5,
#endif
#ifdef CONFIG_STM32_TIM8_PWM
  8,
#endif
#ifdef CONFIG_STM32_TIM12_PWM
  12,
#endif
#ifdef CONFIG_STM32_TIM15_PWM
  15,
#endif
};

#define NPWMTIMERS (sizeof(g_pwmtimers) / sizeof(g_pwmtimers[0]))

/****************************************************************************
 * Public Functions
 ****************************************************************************/

/****************************************************************************
 * Name: stm32_pwm_setup
 *
 * Description:
 *   Initialize PWM and register the PWM devices.  The timers configured
 *   for PWM are registered as /dev/pwm0, /dev/pwm1, etc. in the order of
 *   the timer numbers.
 *
 ****************************************************************************/

int stm32_pwm_setup(void)
{
  static bool initialized = false;
  struct pwm_lowerhalf_s *pwm;
  char devpath[12];
  int ret;
  int i;

  /* Have we already initialized? */

  if (!initialized)
    {
      for (i = 0; i < NPWMTIMERS; i++)
        {
          /* Get an instance of the PWM interface */

          pwm = stm32_pwminitialize(g_pwmtimers[i]);
          if (pwm == NULL)
            {
              tmrerr("ERROR: Failed to get the PWM lower half of TIM%d\n",
                     g_pwmtimers[i]);
              return -ENODEV;
            }

          /* Register the PWM driver at "/dev/pwm<i>" */

          snprintf(devpath, sizeof(devpath), "/dev/pwm%d", i);
          ret = pwm_register(devpath, pwm);
          if (ret < 0)
            {
              tmrerr("ERROR: pwm_register %s failed: %d\n", devpath, ret);
              return ret;
            }
        }

      /* Now we are initialized */

      initialized = true;
    }

  return OK;
}

#endif /* CONFIG_PWM */
