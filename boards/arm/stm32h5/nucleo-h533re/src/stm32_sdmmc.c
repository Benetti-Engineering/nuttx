/****************************************************************************
 * boards/arm/stm32h5/nucleo-h533re/src/stm32_sdmmc.c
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

#include <nuttx/sdio.h>
#include <nuttx/mmcsd.h>

#include "stm32_sdmmc.h"
#include "nucleo-h533re.h"

#ifdef HAVE_SDMMC

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

#define SDMMC_SLOTNO  0  /* SDMMC1 */
#define SDMMC_MINOR   0  /* /dev/mmcsd0 */

/****************************************************************************
 * Public Functions
 ****************************************************************************/

/****************************************************************************
 * Name: stm32_sdmmc_setup
 *
 * Description:
 *   Initialize the SDMMC1 slot and bind it to the MMC/SD driver.  There is
 *   no card slot on the board and hence no card detect signal: the card is
 *   assumed to be always present.
 *
 ****************************************************************************/

int stm32_sdmmc_setup(void)
{
  struct sdio_dev_s *sdio;
  int ret;

  /* Mount the SDIO-based MMC/SD block driver.  First, get an instance of
   * the SDIO interface.
   */

  sdio = sdio_initialize(SDMMC_SLOTNO);
  if (sdio == NULL)
    {
      ferr("ERROR: Failed to initialize SDIO slot %d\n", SDMMC_SLOTNO);
      return -ENODEV;
    }

  /* Now bind the SDIO interface to the MMC/SD driver */

  ret = mmcsd_slotinitialize(SDMMC_MINOR, sdio);
  if (ret != OK)
    {
      ferr("ERROR: Failed to bind SDIO to the MMC/SD driver: %d\n", ret);
      return ret;
    }

  /* Assume that the SD card is inserted */

  sdio_mediachange(sdio, true);
  return OK;
}

#endif /* HAVE_SDMMC */
