/****************************************************************************
 * boards/arm/stm32h5/nucleo-h533re/src/stm32_qspixip.c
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
#include <inttypes.h>
#include <string.h>
#include <syslog.h>

#include <nuttx/kmalloc.h>
#include <nuttx/mtd/mtd.h>
#include <nuttx/mutex.h>
#include <nuttx/spi/qspi.h>

#include "hardware/stm32_memorymap.h"
#include "stm32_qspi.h"
#include "nucleo-h533re.h"

#ifdef CONFIG_NUCLEO_H533RE_QSPI_XIP

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/* Same read command as the W25QXXXJV driver */

#ifndef CONFIG_W25QXXXJV_DUMMIES
#  define CONFIG_W25QXXXJV_DUMMIES 6
#endif

#define W25Q_FAST_READ_QUADIO     0xeb
#define W25Q_FAST_READ_QUADIO_4BT 0xec

/****************************************************************************
 * Private Types
 ****************************************************************************/

/* An MTD device that leaves the memory-mapped mode around each operation
 * of the W25QXXXJV driver below it.
 */

struct qspixip_dev_s
{
  struct mtd_dev_s mtd;           /* This MTD device */
  FAR struct mtd_dev_s *lower;    /* W25QXXXJV MTD device */
  FAR struct qspi_dev_s *qspi;    /* OCTOSPI1 */
  struct qspi_meminfo_s meminfo;  /* Memory-mapped read command */
  mutex_t lock;                   /* Serializes the operations */
  uint32_t size;                  /* Flash size */
  uint32_t erasesize;             /* Erase block size */
  uint32_t blocksize;             /* Read/write block size */
};

/****************************************************************************
 * Private Data
 ****************************************************************************/

static struct qspixip_dev_s g_qspixip =
{
  .lock = NXMUTEX_INITIALIZER,
};

/****************************************************************************
 * Private Functions
 ****************************************************************************/

static void qspixip_map(FAR struct qspixip_dev_s *priv)
{
  stm32_qspi_enter_memorymapped(priv->qspi, &priv->meminfo,
                                CONFIG_NUCLEO_H533RE_QSPI_XIP_TIMEOUT);
}

static int qspixip_unmap(FAR struct qspixip_dev_s *priv)
{
  int ret;

  ret = nxmutex_lock(&priv->lock);
  if (ret >= 0)
    {
      stm32_qspi_exit_memorymapped(priv->qspi);
    }

  return ret;
}

static void qspixip_remap(FAR struct qspixip_dev_s *priv)
{
  qspixip_map(priv);
  nxmutex_unlock(&priv->lock);
}

static int qspixip_erase(FAR struct mtd_dev_s *dev, off_t startblock,
                         size_t nblocks)
{
  FAR struct qspixip_dev_s *priv = (FAR struct qspixip_dev_s *)dev;
  int ret;

  ret = qspixip_unmap(priv);
  if (ret >= 0)
    {
      ret = MTD_ERASE(priv->lower, startblock, nblocks);
      qspixip_remap(priv);
    }

  return ret;
}

static ssize_t qspixip_bread(FAR struct mtd_dev_s *dev, off_t startblock,
                             size_t nblocks, FAR uint8_t *buffer)
{
  FAR struct qspixip_dev_s *priv = (FAR struct qspixip_dev_s *)dev;
  ssize_t ret;

  ret = qspixip_unmap(priv);
  if (ret >= 0)
    {
      ret = MTD_BREAD(priv->lower, startblock, nblocks, buffer);
      qspixip_remap(priv);
    }

  return ret;
}

static ssize_t qspixip_bwrite(FAR struct mtd_dev_s *dev, off_t startblock,
                              size_t nblocks, FAR const uint8_t *buffer)
{
  FAR struct qspixip_dev_s *priv = (FAR struct qspixip_dev_s *)dev;
  ssize_t ret;

  ret = qspixip_unmap(priv);
  if (ret >= 0)
    {
      ret = MTD_BWRITE(priv->lower, startblock, nblocks, buffer);
      qspixip_remap(priv);
    }

  return ret;
}

static ssize_t qspixip_read(FAR struct mtd_dev_s *dev, off_t offset,
                            size_t nbytes, FAR uint8_t *buffer)
{
  FAR struct qspixip_dev_s *priv = (FAR struct qspixip_dev_s *)dev;
  ssize_t ret;

  ret = qspixip_unmap(priv);
  if (ret >= 0)
    {
      ret = MTD_READ(priv->lower, offset, nbytes, buffer);
      qspixip_remap(priv);
    }

  return ret;
}

#ifdef CONFIG_MTD_BYTE_WRITE
static ssize_t qspixip_write(FAR struct mtd_dev_s *dev, off_t offset,
                             size_t nbytes, FAR const uint8_t *buffer)
{
  FAR struct qspixip_dev_s *priv = (FAR struct qspixip_dev_s *)dev;
  ssize_t ret;

  ret = qspixip_unmap(priv);
  if (ret >= 0)
    {
      ret = MTD_WRITE(priv->lower, offset, nbytes, buffer);
      qspixip_remap(priv);
    }

  return ret;
}
#endif

static int qspixip_ioctl(FAR struct mtd_dev_s *dev, int cmd,
                         unsigned long arg)
{
  FAR struct qspixip_dev_s *priv = (FAR struct qspixip_dev_s *)dev;
  int ret;

  ret = qspixip_unmap(priv);
  if (ret >= 0)
    {
      ret = MTD_IOCTL(priv->lower, cmd, arg);
      qspixip_remap(priv);
    }

  return ret;
}

/****************************************************************************
 * Public Functions
 ****************************************************************************/

/****************************************************************************
 * Name: stm32_qspixip_initialize
 *
 * Description:
 *   Put OCTOSPI1 in memory-mapped mode and return an MTD device that
 *   wraps the W25QXXXJV one and leaves the memory-mapped mode around each
 *   of its operations.
 *
 ****************************************************************************/

FAR struct mtd_dev_s *stm32_qspixip_initialize(FAR struct qspi_dev_s *qspi,
                                               FAR struct mtd_dev_s *lower)
{
  FAR struct qspixip_dev_s *priv = &g_qspixip;
  struct mtd_geometry_s geo;
  int ret;

  ret = MTD_IOCTL(lower, MTDIOC_GEOMETRY, (unsigned long)&geo);
  if (ret < 0)
    {
      syslog(LOG_ERR, "ERROR: MTDIOC_GEOMETRY failed: %d\n", ret);
      return NULL;
    }

  priv->lower     = lower;
  priv->qspi      = qspi;
  priv->erasesize = geo.erasesize;
  priv->blocksize = geo.blocksize;
  priv->size      = geo.erasesize * geo.neraseblocks;

  if (priv->size > CONFIG_STM32_QSPI_FLASH_SIZE)
    {
      /* OCTOSPI1 only maps CONFIG_STM32_QSPI_FLASH_SIZE bytes */

      syslog(LOG_WARNING, "QSPI flash: only %d of %" PRIu32
             " bytes mapped\n", CONFIG_STM32_QSPI_FLASH_SIZE, priv->size);
      priv->size = CONFIG_STM32_QSPI_FLASH_SIZE;
    }

  /* The read command of the W25QXXXJV driver: quad I/O fast read, which
   * needs the QE bit that the driver set at initialization.
   */

  priv->meminfo.flags   = QSPIMEM_READ | QSPIMEM_QUADIO;
  priv->meminfo.addrlen = geo.erasesize * geo.neraseblocks > 0x1000000 ?
                          4 : 3;
  priv->meminfo.dummies = CONFIG_W25QXXXJV_DUMMIES;
  priv->meminfo.cmd     = priv->meminfo.addrlen == 4 ?
                          W25Q_FAST_READ_QUADIO_4BT : W25Q_FAST_READ_QUADIO;

  priv->mtd.erase  = qspixip_erase;
  priv->mtd.bread  = qspixip_bread;
  priv->mtd.bwrite = qspixip_bwrite;
  priv->mtd.read   = lower->read != NULL ? qspixip_read : NULL;
#ifdef CONFIG_MTD_BYTE_WRITE
  priv->mtd.write  = lower->write != NULL ? qspixip_write : NULL;
#endif
  priv->mtd.ioctl  = qspixip_ioctl;
  priv->mtd.name   = "qspixip";

  qspixip_map(priv);
  syslog(LOG_INFO, "QSPI flash mapped at 0x%08x\n", STM32_OCTOSPI1_BANK);

  return &priv->mtd;
}

#endif /* CONFIG_NUCLEO_H533RE_QSPI_XIP */
