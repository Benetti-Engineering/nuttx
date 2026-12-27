/****************************************************************************
 * arch/arm/src/stm32h5/stm32_vrefbuf.c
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
#include <stdint.h>

#include "arm_internal.h"
#include "chip.h"
#include "hardware/stm32_vrefbuf.h"
#include "stm32_vrefbuf.h"

#ifdef CONFIG_STM32_VREFBUF

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/* The ST HAL waits up to 10 ms for VRR; the start-up time is below 1 ms
 * with the recommended capacitor on VREF+.
 */

#define VREFBUF_TIMEOUT_US  10000
#define VREFBUF_POLL_US     10

#if defined(CONFIG_STM32_VREFBUF_SCALE_2V048)
#  define VREFBUF_VRS       VREFBUF_CSR_VRS_2V048
#elif defined(CONFIG_STM32_VREFBUF_SCALE_1V8)
#  define VREFBUF_VRS       VREFBUF_CSR_VRS_1V8
#else
#  define VREFBUF_VRS       VREFBUF_CSR_VRS_2V5
#endif

/****************************************************************************
 * Public Functions
 ****************************************************************************/

/****************************************************************************
 * Name: stm32_vrefbuf_initialize
 *
 * Description:
 *   Configure the voltage reference buffer as selected in Kconfig.
 *
 ****************************************************************************/

int stm32_vrefbuf_initialize(void)
{
  uint32_t regval;
#ifdef CONFIG_STM32_VREFBUF_INTERNAL
  int timeout;
#endif

  regval = getreg32(STM32_VREFBUF_CSR);

#ifdef CONFIG_STM32_VREFBUF_INTERNAL
  /* Select the voltage, then enable the buffer and connect its output to
   * VREF+ in one write (ENVR = 0 with HIZ = 0 would pull VREF+ down), and
   * wait until the output is stable.  The factory trimming code is kept.
   */

  regval &= ~VREFBUF_CSR_VRS_MASK;
  regval |= VREFBUF_VRS;
  putreg32(regval, STM32_VREFBUF_CSR);

  regval &= ~VREFBUF_CSR_HIZ;
  regval |= VREFBUF_CSR_ENVR;
  putreg32(regval, STM32_VREFBUF_CSR);

  for (timeout = VREFBUF_TIMEOUT_US; timeout > 0;
       timeout -= VREFBUF_POLL_US)
    {
      if ((getreg32(STM32_VREFBUF_CSR) & VREFBUF_CSR_VRR) != 0)
        {
          return OK;
        }

      up_udelay(VREFBUF_POLL_US);
    }

  return -ETIMEDOUT;
#else
  /* Buffer off, VREF+ high impedance: VREF+ is an input for an external
   * reference.  This is the reset state.
   */

  regval &= ~VREFBUF_CSR_ENVR;
  regval |= VREFBUF_CSR_HIZ;
  putreg32(regval, STM32_VREFBUF_CSR);
  return OK;
#endif
}

#endif /* CONFIG_STM32_VREFBUF */
