/****************************************************************************
 * boards/arm/stm32h5/nucleo-h533re/src/stm32_w25q.c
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
#include <nuttx/spi/qspi.h>

#include "stm32_qspi.h"
#include "nucleo-h533re.h"

#ifdef HAVE_W25QXXXJV

/****************************************************************************
 * Public Functions
 ****************************************************************************/

/****************************************************************************
 * Name: stm32_w25qxxxjv_setup
 *
 * Description:
 *   Initialize a W25QxxxJV quad-SPI NOR flash connected to OCTOSPI1 and
 *   register it as /dev/qspiflash0.  There is no flash on the board: it
 *   must be connected to the pins listed in board.h.
 *
 ****************************************************************************/

int stm32_w25qxxxjv_setup(void)
{
  FAR struct qspi_dev_s *qspi;
  FAR struct mtd_dev_s *mtd;
  int ret;

  qspi = stm32_qspi_initialize(0);
  if (qspi == NULL)
    {
      ferr("ERROR: stm32_qspi_initialize() failed\n");
      return -ENODEV;
    }

  /* Clear the block protection bits so that the whole flash is writable */

  mtd = w25qxxxjv_initialize(qspi, true);
  if (mtd == NULL)
    {
      ferr("ERROR: w25qxxxjv_initialize() failed\n");
      return -ENODEV;
    }

#ifdef CONFIG_NUCLEO_H533RE_QSPI_XIP
  /* Map the flash at 0x90000000; the MTD device then leaves the
   * memory-mapped mode around each of its operations.
   */

  mtd = stm32_qspixip_initialize(qspi, mtd);
  if (mtd == NULL)
    {
      return -ENODEV;
    }
#endif

  ret = register_mtddriver("/dev/qspiflash0", mtd, 0755, NULL);
  if (ret < 0)
    {
      ferr("ERROR: register_mtddriver(/dev/qspiflash0) failed: %d\n", ret);
    }

  return ret;
}

#endif /* HAVE_W25QXXXJV */
