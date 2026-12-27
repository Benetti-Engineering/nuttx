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
#include "stm32_otfdec.h"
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

#ifdef CONFIG_NUCLEO_H533RE_OTFDEC_DEMO
#  define OTFDEC_DEMO_REGION 0
#  define OTFDEC_DEMO_START  (STM32_OCTOSPI1_BANK + \
                              CONFIG_NUCLEO_H533RE_OTFDEC_OFFSET)
#endif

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

#ifdef CONFIG_NUCLEO_H533RE_OTFDEC_PATTERN
static const char g_pattern[] = "OTFDEC test pattern: plain text\n";
#endif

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

#ifdef CONFIG_NUCLEO_H533RE_OTFDEC_DEMO
/****************************************************************************
 * Name: qspixip_hex2words
 *
 * Description:
 *   Convert a string of 8 * nwords hex digits to words, 8 digits each,
 *   most significant digit first.
 *
 ****************************************************************************/

static int qspixip_hex2words(FAR const char *str, FAR uint32_t *words,
                             int nwords)
{
  int digit;
  int i;

  if (strlen(str) != 8 * nwords)
    {
      return -EINVAL;
    }

  for (i = 0; i < 8 * nwords; i++)
    {
      char c = str[i];

      if (c >= '0' && c <= '9')
        {
          digit = c - '0';
        }
      else if (c >= 'a' && c <= 'f')
        {
          digit = c - 'a' + 10;
        }
      else if (c >= 'A' && c <= 'F')
        {
          digit = c - 'A' + 10;
        }
      else
        {
          return -EINVAL;
        }

      words[i / 8] = (words[i / 8] << 4) | digit;
    }

  return OK;
}

/****************************************************************************
 * Name: qspixip_otfdec_setup
 *
 * Description:
 *   Configure the OTFDEC1 demo region with the test key from Kconfig.
 *
 ****************************************************************************/

static int qspixip_otfdec_setup(FAR struct qspixip_dev_s *priv)
{
  struct stm32_otfdec_region_s cfg;
  int ret;

  if (CONFIG_NUCLEO_H533RE_OTFDEC_SIZE == 0 ||
      CONFIG_NUCLEO_H533RE_OTFDEC_OFFSET +
      CONFIG_NUCLEO_H533RE_OTFDEC_SIZE > priv->size ||
      (CONFIG_NUCLEO_H533RE_OTFDEC_OFFSET % priv->erasesize) != 0 ||
      (CONFIG_NUCLEO_H533RE_OTFDEC_SIZE % priv->erasesize) != 0)
    {
      return -EINVAL;
    }

  memset(&cfg, 0, sizeof(cfg));
  ret = qspixip_hex2words(CONFIG_NUCLEO_H533RE_OTFDEC_KEY, cfg.key, 4);
  if (ret < 0)
    {
      return ret;
    }

  ret = qspixip_hex2words(CONFIG_NUCLEO_H533RE_OTFDEC_NONCE, cfg.nonce, 2);
  if (ret < 0)
    {
      return ret;
    }

  cfg.start   = OTFDEC_DEMO_START;
  cfg.end     = OTFDEC_DEMO_START + CONFIG_NUCLEO_H533RE_OTFDEC_SIZE - 1;
  cfg.version = CONFIG_NUCLEO_H533RE_OTFDEC_VERSION;
  cfg.mode    = STM32_OTFDEC_MODE_ALL;

  ret = stm32_otfdec_initialize();
  if (ret < 0)
    {
      return ret;
    }

  return stm32_otfdec_region_config(OTFDEC_DEMO_REGION, &cfg, 0);
}
#endif

#ifdef CONFIG_NUCLEO_H533RE_OTFDEC_PATTERN
/****************************************************************************
 * Name: qspixip_pattern
 *
 * Description:
 *   Fill a buffer with the test pattern as found at a flash offset.
 *
 ****************************************************************************/

static void qspixip_pattern(FAR uint8_t *buf, uint32_t offset, size_t len)
{
  size_t i;

  for (i = 0; i < len; i++)
    {
      buf[i] = g_pattern[(offset + i) % (sizeof(g_pattern) - 1)];
    }
}

/****************************************************************************
 * Name: qspixip_otfdec_pattern
 *
 * Description:
 *   Program the encrypted test pattern to the demo region unless the
 *   window already reads it back decrypted.
 *
 ****************************************************************************/

static int qspixip_otfdec_pattern(FAR struct qspixip_dev_s *priv)
{
  FAR const uint8_t *window = (FAR const uint8_t *)OTFDEC_DEMO_START;
  FAR uint8_t *buf;
  uint32_t offset;
  uint32_t size = priv->erasesize;
  bool match = true;
  ssize_t nblocks;
  int ret = OK;

  buf = kmm_malloc(size);
  if (buf == NULL)
    {
      return -ENOMEM;
    }

  for (offset = 0; offset < CONFIG_NUCLEO_H533RE_OTFDEC_SIZE && match;
       offset += size)
    {
      qspixip_pattern(buf, offset, size);
      match = memcmp(window + offset, buf, size) == 0;
    }

  if (match)
    {
      syslog(LOG_INFO, "OTFDEC: test pattern already in place\n");
      goto out;
    }

  nblocks = size / priv->blocksize;
  for (offset = 0; offset < CONFIG_NUCLEO_H533RE_OTFDEC_SIZE;
       offset += size)
    {
      uint32_t foff = CONFIG_NUCLEO_H533RE_OTFDEC_OFFSET + offset;

      qspixip_pattern(buf, offset, size);
      ret = stm32_otfdec_encrypt(OTFDEC_DEMO_REGION, (FAR uint32_t *)buf,
                                 (FAR uint32_t *)buf, size / 4,
                                 OTFDEC_DEMO_START + offset);
      if (ret < 0)
        {
          goto out;
        }

      ret = qspixip_erase(&priv->mtd, foff / size, 1);
      if (ret < 0)
        {
          goto out;
        }

      ret = qspixip_bwrite(&priv->mtd, foff / priv->blocksize, nblocks,
                           buf);
      if (ret != nblocks)
        {
          ret = ret < 0 ? ret : -EIO;
          goto out;
        }

      ret = OK;
    }

  for (offset = 0; offset < CONFIG_NUCLEO_H533RE_OTFDEC_SIZE;
       offset += size)
    {
      qspixip_pattern(buf, offset, size);
      if (memcmp(window + offset, buf, size) != 0)
        {
          ret = -EIO;
          break;
        }
    }

  syslog(ret < 0 ? LOG_ERR : LOG_INFO,
         "OTFDEC: test pattern programmed, read back %s\n",
         ret < 0 ? "wrong" : "decrypted");

out:
  kmm_free(buf);
  return ret;
}
#endif

/****************************************************************************
 * Public Functions
 ****************************************************************************/

/****************************************************************************
 * Name: stm32_qspixip_initialize
 *
 * Description:
 *   Put OCTOSPI1 in memory-mapped mode, with the OTFDEC1 demo region if
 *   enabled, and return an MTD device that wraps the W25QXXXJV one and
 *   leaves the memory-mapped mode around each of its operations.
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

#ifdef CONFIG_NUCLEO_H533RE_OTFDEC_DEMO
  /* Configure the region before the window is accessed */

  ret = qspixip_otfdec_setup(priv);
  if (ret < 0)
    {
      syslog(LOG_ERR, "ERROR: OTFDEC demo region failed: %d\n", ret);
    }
#endif

  qspixip_map(priv);
  syslog(LOG_INFO, "QSPI flash mapped at 0x%08x\n", STM32_OCTOSPI1_BANK);

#ifdef CONFIG_NUCLEO_H533RE_OTFDEC_PATTERN
  if (ret >= 0)
    {
      ret = qspixip_otfdec_pattern(priv);
      if (ret < 0)
        {
          syslog(LOG_ERR, "ERROR: OTFDEC test pattern failed: %d\n", ret);
        }
    }
#endif

  return &priv->mtd;
}

#endif /* CONFIG_NUCLEO_H533RE_QSPI_XIP */
