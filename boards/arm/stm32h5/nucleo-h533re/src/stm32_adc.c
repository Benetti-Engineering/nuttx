/****************************************************************************
 * boards/arm/stm32h5/nucleo-h533re/src/stm32_adc.c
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

#include <stdbool.h>
#include <errno.h>
#include <nuttx/debug.h>

#include <nuttx/board.h>
#include <nuttx/analog/adc.h>
#include <arch/board/board.h>

#include "chip.h"
#include "stm32_gpio.h"
#include "stm32_adc.h"
#include "nucleo-h533re.h"

#if defined(CONFIG_ADC) && \
    (defined(CONFIG_STM32_ADC1) || defined(CONFIG_STM32_ADC2))

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/* The number of ADC channels in the conversion list */

#define ADC1_NCHANNELS 6
#define ADC2_NCHANNELS 2

/****************************************************************************
 * Private Data
 ****************************************************************************/

#ifdef CONFIG_STM32_ADC1
/* ADC1: Arduino A0..A5 */

static const uint8_t g_chanlist1[ADC1_NCHANNELS] =
{
  0,
  1,
  5,
  9,
  11,
  10
};

static const uint32_t g_pinlist1[ADC1_NCHANNELS] =
{
  GPIO_ADC1_INP0,  /* A0, PA0 */
  GPIO_ADC1_INP1,  /* A1, PA1 */
  GPIO_ADC1_INP5,  /* A2, PB1 */
  GPIO_ADC1_INP9,  /* A3, PB0 */
  GPIO_ADC1_INP11, /* A4, PC1 */
  GPIO_ADC1_INP10  /* A5, PC0 */
};
#endif

#ifdef CONFIG_STM32_ADC2
/* ADC2: ST morpho CN10-34 and CN10-6 */

static const uint8_t g_chanlist2[ADC2_NCHANNELS] =
{
  4,
  8
};

static const uint32_t g_pinlist2[ADC2_NCHANNELS] =
{
  GPIO_ADC2_INP4,  /* CN10-34, PC4 */
  GPIO_ADC2_INP8   /* CN10-6,  PC5 */
};
#endif

/****************************************************************************
 * Private Functions
 ****************************************************************************/

/****************************************************************************
 * Name: stm32_adc_register
 *
 * Description:
 *   Configure the pins of one ADC, initialize it and register it.
 *
 ****************************************************************************/

static int stm32_adc_register(int intf, const char *devpath,
                              const uint8_t *chanlist,
                              const uint32_t *pinlist, int nchannels)
{
  struct adc_dev_s *adc;
  int ret;
  int i;

  /* Configure the pins as analog inputs for the selected channels */

  for (i = 0; i < nchannels; i++)
    {
      stm32_configgpio(pinlist[i]);
    }

  adc = stm32_adc_initialize(intf, chanlist, nchannels);
  if (adc == NULL)
    {
      aerr("ERROR: Failed to get ADC interface %d\n", intf);
      return -ENODEV;
    }

  ret = adc_register(devpath, adc);
  if (ret < 0)
    {
      aerr("ERROR: adc_register %s failed: %d\n", devpath, ret);
    }

  return ret;
}

/****************************************************************************
 * Public Functions
 ****************************************************************************/

/****************************************************************************
 * Name: stm32_adc_setup
 *
 * Description:
 *   Initialize ADC and register the ADC driver.  ADC1 is registered as
 *   /dev/adc0 and ADC2 as /dev/adc1.
 *
 ****************************************************************************/

int stm32_adc_setup(void)
{
  static bool initialized = false;
  int ret = OK;

  /* Check if we have already initialized */

  if (!initialized)
    {
#ifdef CONFIG_STM32_ADC1
      ret = stm32_adc_register(1, "/dev/adc0", g_chanlist1, g_pinlist1,
                               ADC1_NCHANNELS);
      if (ret < 0)
        {
          return ret;
        }
#endif

#ifdef CONFIG_STM32_ADC2
      ret = stm32_adc_register(2, "/dev/adc1", g_chanlist2, g_pinlist2,
                               ADC2_NCHANNELS);
      if (ret < 0)
        {
          return ret;
        }
#endif

      initialized = true;
    }

  return ret;
}

#endif /* CONFIG_ADC && (CONFIG_STM32_ADC1 || CONFIG_STM32_ADC2) */
