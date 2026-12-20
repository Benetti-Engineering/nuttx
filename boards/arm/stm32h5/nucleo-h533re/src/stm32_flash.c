/****************************************************************************
 * boards/arm/stm32h5/nucleo-h533re/src/stm32_flash.c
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
#include <nuttx/debug.h>

#include <nuttx/fs/fs.h>
#include <nuttx/mtd/mtd.h>
#include <nuttx/progmem.h>

#ifdef CONFIG_STM32_EDATA
#  include "stm32_edata.h"
#endif

#include "nucleo-h533re.h"

#ifdef HAVE_FLASH_MTD

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

#define FLASH_SECTOR_SIZE  (8 * 1024)
#define FLASH_TOTAL_SIZE   (512 * 1024)

/* EDATA sectors are the last sectors of bank 2: each one takes an 8 KiB
 * program flash sector.
 */

#ifdef CONFIG_STM32_EDATA
#  define EDATA_FLASH_SIZE \
     (CONFIG_NUCLEO_H533RE_EDATA_NSECTORS * FLASH_SECTOR_SIZE)
#else
#  define EDATA_FLASH_SIZE 0
#endif

#ifdef HAVE_PROGMEM_MTD
#  define PROGMEM_SIZE    (CONFIG_NUCLEO_H533RE_PROGMEM_SIZE * 1024)
#  define PROGMEM_OFFSET  (FLASH_TOTAL_SIZE - EDATA_FLASH_SIZE - PROGMEM_SIZE)

#  if (PROGMEM_SIZE % FLASH_SECTOR_SIZE) != 0
#    error "CONFIG_NUCLEO_H533RE_PROGMEM_SIZE must be a multiple of 8"
#  endif
#  if PROGMEM_OFFSET < 0
#    error "The progmem partition and the EDATA sectors do not fit"
#  endif
#endif

/****************************************************************************
 * Public Functions
 ****************************************************************************/

/****************************************************************************
 * Name: stm32_flash_setup
 *
 * Description:
 *   Register the internal flash MTD devices: a partition at the end of the
 *   program flash as /dev/progmem0 and the EDATA sectors as /dev/edata0.
 *
 ****************************************************************************/

int stm32_flash_setup(void)
{
  FAR struct mtd_dev_s *mtd;
  int ret = OK;

#ifdef HAVE_PROGMEM_MTD
  FAR struct mtd_dev_s *part;
  size_t blocksize;

  mtd = progmem_initialize();
  if (mtd == NULL)
    {
      ferr("ERROR: progmem_initialize() failed\n");
      return -ENODEV;
    }

  /* mtd_partition() counts in read/write blocks (flash pages) */

  blocksize = up_progmem_pagesize(0);
  part = mtd_partition(mtd, PROGMEM_OFFSET / blocksize,
                       PROGMEM_SIZE / blocksize);
  if (part == NULL)
    {
      ferr("ERROR: mtd_partition() failed\n");
      return -ENODEV;
    }

  ret = register_mtddriver("/dev/progmem0", part, 0755, NULL);
  if (ret < 0)
    {
      ferr("ERROR: register_mtddriver(/dev/progmem0) failed: %d\n", ret);
      return ret;
    }
#endif

#ifdef CONFIG_STM32_EDATA
  mtd = stm32_edata_initialize(2, CONFIG_NUCLEO_H533RE_EDATA_NSECTORS);
  if (mtd == NULL)
    {
      ferr("ERROR: stm32_edata_initialize() failed\n");
      return -ENODEV;
    }

  ret = register_mtddriver("/dev/edata0", mtd, 0755, NULL);
  if (ret < 0)
    {
      ferr("ERROR: register_mtddriver(/dev/edata0) failed: %d\n", ret);
    }
#endif

  return ret;
}

#endif /* HAVE_FLASH_MTD */
