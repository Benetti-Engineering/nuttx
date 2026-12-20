/****************************************************************************
 * arch/arm/src/stm32h5/stm32_bbsram.c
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

/* Files in the STM32H5 backup SRAM.  The content is kept across resets
 * and, with a supply on VBAT, across the loss of VDD.
 */

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>

#include <sys/types.h>

#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <poll.h>
#include <assert.h>
#include <errno.h>
#include <time.h>

#include <nuttx/debug.h>
#include <nuttx/mutex.h>
#include <nuttx/fs/fs.h>
#include <nuttx/crc32.h>

#include "chip.h"
#include "stm32_bbsram.h"
#include "stm32_pwr.h"

#ifdef CONFIG_STM32_BBSRAM

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

#ifndef CONFIG_STM32_BKPSRAM
#  error "CONFIG_STM32_BBSRAM requires CONFIG_STM32_BKPSRAM"
#endif

#define MAX_OPENCNT           (255) /* Limit of uint8_t */

#define BBSRAM_HEADER_SIZE    (sizeof(struct bbsramfh_s))
#define BBSRAM_CRCED_OFFSET   (sizeof(((struct bbsramfh_s *)0)->crc))
#define BBSRAM_CRCED_SIZE(l)  (BBSRAM_HEADER_SIZE - BBSRAM_CRCED_OFFSET + (l))

/* Keep every file header aligned on 8 bytes (struct timespec may hold
 * 64-bit fields).
 */

#define BBSRAM_ALIGNMENT      (8)
#define BBSRAM_ALIGNMENT_MASK (BBSRAM_ALIGNMENT - 1)

/****************************************************************************
 * Private Types
 ****************************************************************************/

/* File header in the backup SRAM */

struct bbsramfh_s
{
  uint32_t crc;                /* CRC over the header from fileno and the
                                * data */
  uint8_t fileno;              /* The minor number */
  uint8_t dirty;               /* Data has been written to the file */
  uint16_t len;                /* Total bytes in this file */
  struct timespec lastwrite;   /* Last write time */
  uint8_t data[];              /* Data in the file */
};

struct stm32_bbsram_s
{
  mutex_t lock;                /* For atomic accesses to this structure */
  uint8_t refs;                /* Number of references */
  struct bbsramfh_s *bbf;      /* File in the backup SRAM */
};

/****************************************************************************
 * Private Function Prototypes
 ****************************************************************************/

static int     stm32_bbsram_open(struct file *filep);
static int     stm32_bbsram_close(struct file *filep);
static off_t   stm32_bbsram_seek(struct file *filep, off_t offset,
                                 int whence);
static ssize_t stm32_bbsram_read(struct file *filep, char *buffer,
                                 size_t len);
static ssize_t stm32_bbsram_write(struct file *filep,
                                  const char *buffer, size_t len);
static int     stm32_bbsram_ioctl(struct file *filep, int cmd,
                                  unsigned long arg);
static int     stm32_bbsram_poll(struct file *filep,
                                 struct pollfd_s *fds, bool setup);
#ifndef CONFIG_DISABLE_PSEUDOFS_OPERATIONS
static int     stm32_bbsram_unlink(struct inode *inode);
#endif

/****************************************************************************
 * Private Data
 ****************************************************************************/

static const struct file_operations g_stm32_bbsram_fops =
{
  .open   = stm32_bbsram_open,
  .close  = stm32_bbsram_close,
  .read   = stm32_bbsram_read,
  .write  = stm32_bbsram_write,
  .seek   = stm32_bbsram_seek,
  .ioctl  = stm32_bbsram_ioctl,
  .poll   = stm32_bbsram_poll,
#ifndef CONFIG_DISABLE_PSEUDOFS_OPERATIONS
  .unlink = stm32_bbsram_unlink
#endif
};

static struct stm32_bbsram_s g_bbsram[CONFIG_STM32_BBSRAM_FILES];

/****************************************************************************
 * Private Functions
 ****************************************************************************/

/****************************************************************************
 * Name: stm32_bbsram_unlock
 *
 * Description:
 *   Allow writes to the backup domain (PWR_DBPCR DBP).
 *
 * Returned Value:
 *   The previous state, to be passed to stm32_bbsram_lock().
 *
 ****************************************************************************/

static inline bool stm32_bbsram_unlock(void)
{
  return stm32_pwr_enablebkp(true);
}

/****************************************************************************
 * Name: stm32_bbsram_lock
 *
 * Description:
 *   Restore the backup domain write protection.  It is left open if it was
 *   open before (the RTC driver keeps it open).
 *
 ****************************************************************************/

static inline void stm32_bbsram_lock(bool waswritable)
{
  if (!waswritable)
    {
      stm32_pwr_enablebkp(false);
    }
}

/****************************************************************************
 * Name: stm32_bbsram_crc
 ****************************************************************************/

static uint32_t stm32_bbsram_crc(struct bbsramfh_s *pf)
{
  return crc32((uint8_t *)pf + BBSRAM_CRCED_OFFSET,
               BBSRAM_CRCED_SIZE(pf->len));
}

/****************************************************************************
 * Name: stm32_bbsram_open
 ****************************************************************************/

static int stm32_bbsram_open(struct file *filep)
{
  struct inode *inode = filep->f_inode;
  struct stm32_bbsram_s *bbr;
  int ret;

  DEBUGASSERT(inode->i_private);
  bbr = inode->i_private;

  ret = nxmutex_lock(&bbr->lock);
  if (ret < 0)
    {
      return ret;
    }

  if (bbr->refs == MAX_OPENCNT)
    {
      ret = -EMFILE;
    }
  else
    {
      bbr->refs++;
    }

  nxmutex_unlock(&bbr->lock);
  return ret;
}

/****************************************************************************
 * Name: stm32_bbsram_internal_close
 *
 * Description:
 *   Seal a file: update the time stamp and the CRC.  The backup domain
 *   must be writable.
 *
 ****************************************************************************/

static int stm32_bbsram_internal_close(struct bbsramfh_s *bbf)
{
  bbf->dirty = 0;
  clock_gettime(CLOCK_REALTIME, &bbf->lastwrite);
  bbf->crc = stm32_bbsram_crc(bbf);
  return bbf->len;
}

/****************************************************************************
 * Name: stm32_bbsram_close
 ****************************************************************************/

static int stm32_bbsram_close(struct file *filep)
{
  struct inode *inode = filep->f_inode;
  struct stm32_bbsram_s *bbr;
  bool waswritable;
  int ret;

  DEBUGASSERT(inode->i_private);
  bbr = inode->i_private;

  ret = nxmutex_lock(&bbr->lock);
  if (ret < 0)
    {
      return ret;
    }

  if (bbr->refs == 0)
    {
      ret = -EIO;
    }
  else
    {
      bbr->refs--;

      if (bbr->refs == 0 && bbr->bbf->dirty)
        {
          waswritable = stm32_bbsram_unlock();
          stm32_bbsram_internal_close(bbr->bbf);
          stm32_bbsram_lock(waswritable);
        }
    }

  nxmutex_unlock(&bbr->lock);
  return ret;
}

/****************************************************************************
 * Name: stm32_bbsram_seek
 ****************************************************************************/

static off_t stm32_bbsram_seek(struct file *filep, off_t offset,
                               int whence)
{
  struct inode *inode = filep->f_inode;
  struct stm32_bbsram_s *bbr;
  off_t newpos;
  int ret;

  DEBUGASSERT(inode->i_private);
  bbr = inode->i_private;

  ret = nxmutex_lock(&bbr->lock);
  if (ret < 0)
    {
      return (off_t)ret;
    }

  switch (whence)
    {
      case SEEK_CUR:
        newpos = filep->f_pos + offset;
        break;

      case SEEK_SET:
        newpos = offset;
        break;

      case SEEK_END:
        newpos = bbr->bbf->len + offset;
        break;

      default:
        nxmutex_unlock(&bbr->lock);
        return -EINVAL;
    }

  /* Positions beyond the end are allowed (reads return 0 bytes and writes
   * fail with EFBIG), negative positions are not.
   */

  if (newpos >= 0)
    {
      filep->f_pos = newpos;
      ret = newpos;
    }
  else
    {
      ret = -EINVAL;
    }

  nxmutex_unlock(&bbr->lock);
  return ret;
}

/****************************************************************************
 * Name: stm32_bbsram_read
 ****************************************************************************/

static ssize_t stm32_bbsram_read(struct file *filep, char *buffer,
                                 size_t len)
{
  struct inode *inode = filep->f_inode;
  struct stm32_bbsram_s *bbr;
  int ret;

  DEBUGASSERT(inode->i_private);
  bbr = inode->i_private;

  ret = nxmutex_lock(&bbr->lock);
  if (ret < 0)
    {
      return (ssize_t)ret;
    }

  if (filep->f_pos >= bbr->bbf->len)
    {
      len = 0;
    }
  else if (filep->f_pos + len > bbr->bbf->len)
    {
      len = bbr->bbf->len - filep->f_pos;
    }

  memcpy(buffer, &bbr->bbf->data[filep->f_pos], len);
  filep->f_pos += len;
  nxmutex_unlock(&bbr->lock);
  return len;
}

/****************************************************************************
 * Name: stm32_bbsram_internal_write
 ****************************************************************************/

static ssize_t stm32_bbsram_internal_write(struct bbsramfh_s *bbf,
                                           const char *buffer,
                                           off_t offset, size_t len)
{
  bbf->dirty = 1;
  memcpy(&bbf->data[offset], buffer, len);
  return len;
}

/****************************************************************************
 * Name: stm32_bbsram_write
 ****************************************************************************/

static ssize_t stm32_bbsram_write(struct file *filep,
                                  const char *buffer, size_t len)
{
  struct inode *inode = filep->f_inode;
  struct stm32_bbsram_s *bbr;
  bool waswritable;
  int ret;

  DEBUGASSERT(inode->i_private);
  bbr = inode->i_private;

  ret = nxmutex_lock(&bbr->lock);
  if (ret < 0)
    {
      return (ssize_t)ret;
    }

  /* Forbid writes past the end of the file */

  if (filep->f_pos >= bbr->bbf->len)
    {
      ret = -EFBIG;
    }
  else
    {
      if (filep->f_pos + len > bbr->bbf->len)
        {
          len = bbr->bbf->len - filep->f_pos;
        }

      waswritable = stm32_bbsram_unlock();
      stm32_bbsram_internal_write(bbr->bbf, buffer, filep->f_pos, len);
      stm32_bbsram_lock(waswritable);
      filep->f_pos += len;
      ret = len;
    }

  nxmutex_unlock(&bbr->lock);
  return ret;
}

/****************************************************************************
 * Name: stm32_bbsram_poll
 ****************************************************************************/

static int stm32_bbsram_poll(struct file *filep, struct pollfd_s *fds,
                             bool setup)
{
  if (setup)
    {
      poll_notify(&fds, 1, POLLIN | POLLOUT);
    }

  return OK;
}

/****************************************************************************
 * Name: stm32_bbsram_ioctl
 *
 * Description:
 *   STM32_BBSRAM_GETDESC_IOCTL returns the file descriptor (struct
 *   bbsramd_s).
 *
 ****************************************************************************/

static int stm32_bbsram_ioctl(struct file *filep, int cmd,
                              unsigned long arg)
{
  struct inode *inode = filep->f_inode;
  struct stm32_bbsram_s *bbr;
  struct bbsramd_s *bbrr;
  int ret;

  DEBUGASSERT(inode->i_private);
  bbr = inode->i_private;

  if (cmd != STM32_BBSRAM_GETDESC_IOCTL)
    {
      return -ENOTTY;
    }

  bbrr = (struct bbsramd_s *)((uintptr_t)arg);
  if (bbrr == NULL)
    {
      return -EINVAL;
    }

  ret = nxmutex_lock(&bbr->lock);
  if (ret < 0)
    {
      return ret;
    }

  bbrr->fileno    = bbr->bbf->fileno;
  bbrr->lastwrite = bbr->bbf->lastwrite;
  bbrr->len       = bbr->bbf->len;
  bbrr->flags     = (bbr->bbf->crc == stm32_bbsram_crc(bbr->bbf)) ?
                    BBSRAM_CRC_VALID : 0;
  bbrr->flags    |= bbr->bbf->dirty ? BBSRAM_DIRTY : 0;

  nxmutex_unlock(&bbr->lock);
  return OK;
}

/****************************************************************************
 * Name: stm32_bbsram_unlink
 *
 * Description:
 *   Remove the file from the file system and clear its data and time
 *   stamp.  The file number and the location in the backup SRAM are kept.
 *   Unlinking the crash dump file arms it for the next crash.
 *
 ****************************************************************************/

#ifndef CONFIG_DISABLE_PSEUDOFS_OPERATIONS
static int stm32_bbsram_unlink(struct inode *inode)
{
  struct stm32_bbsram_s *bbr;
  bool waswritable;
  int ret;

  DEBUGASSERT(inode->i_private);
  bbr = inode->i_private;

  ret = nxmutex_lock(&bbr->lock);
  if (ret < 0)
    {
      return ret;
    }

  waswritable = stm32_bbsram_unlock();
  memset(bbr->bbf->data, 0, bbr->bbf->len);
  bbr->bbf->dirty = 0;
  bbr->bbf->lastwrite.tv_nsec = 0;
  bbr->bbf->lastwrite.tv_sec = 0;
  bbr->bbf->crc = stm32_bbsram_crc(bbr->bbf);
  stm32_bbsram_lock(waswritable);

  bbr->refs = 0;
  nxmutex_unlock(&bbr->lock);
  nxmutex_destroy(&bbr->lock);
  return OK;
}
#endif

/****************************************************************************
 * Name: stm32_bbsram_probe
 *
 * Description:
 *   Lay out the files in the backup SRAM.  A file whose header does not
 *   match the expected number and size, or whose CRC is wrong, is wiped.
 *   The backup domain must be writable.
 *
 * Returned Value:
 *   The number of files, or -EFBIG if not even the first one fits.
 *
 ****************************************************************************/

static int stm32_bbsram_probe(int *ent, struct stm32_bbsram_s pdev[])
{
  struct bbsramfh_s *pf = (struct bbsramfh_s *)STM32_BKPSRAM_BASE;
  int avail = STM32_BBSRAM_SIZE;
  int alloc;
  int size;
  int ret = -EFBIG;
  int i;

  for (i = 0; i < CONFIG_STM32_BBSRAM_FILES && ent[i] != 0 && avail > 0;
       i++)
    {
      size = ent[i];

      /* -1: use all that is left */

      if (size == -1)
        {
          size = (avail - BBSRAM_HEADER_SIZE) & ~BBSRAM_ALIGNMENT_MASK;
        }

      /* Add the header size and keep the next header aligned */

      alloc = size + BBSRAM_HEADER_SIZE + BBSRAM_ALIGNMENT_MASK;
      alloc &= ~BBSRAM_ALIGNMENT_MASK;

      if (size <= 0 || size > UINT16_MAX || alloc > avail)
        {
          break;
        }

      ret = i + 1;

      if (pf->len != size || pf->fileno != i ||
          pf->crc != stm32_bbsram_crc(pf))
        {
          /* Not valid: wipe the file */

          memset(pf, 0, alloc);
          pf->fileno = i;
          pf->len    = size;
          pf->crc    = stm32_bbsram_crc(pf);
        }

      pdev[i].bbf = pf;
      nxmutex_init(&pdev[i].lock);

      pf     = (struct bbsramfh_s *)((uint8_t *)pf + alloc);
      avail -= alloc;
    }

  return ret;
}

/****************************************************************************
 * Public Functions
 ****************************************************************************/

/****************************************************************************
 * Name: stm32_bbsraminitialize
 *
 * Description:
 *   Initialize the backup SRAM driver and register the files
 *   <devpath>0, <devpath>1, ...
 *
 * Input Parameters:
 *   devpath - The path prefix of the files (e.g. "/dev/bbsram").
 *   sizes   - Array of file sizes, terminated by 0.  A size of -1 uses
 *             all the remaining space.  At most CONFIG_STM32_BBSRAM_FILES
 *             entries are used.
 *
 * Returned Value:
 *   Number of files created on success; a negated errno on failure.
 *
 ****************************************************************************/

int stm32_bbsraminitialize(char *devpath, int *sizes)
{
  char devname[32];
  bool waswritable;
  int fcnt;
  int ret = OK;
  int i;

  if (devpath == NULL || sizes == NULL)
    {
      return -EINVAL;
    }

  i = strlen(devpath);
  if (i == 0 || i > sizeof(devname) - 3)
    {
      return -EINVAL;
    }

  memset(g_bbsram, 0, sizeof(g_bbsram));

  /* The BKPSRAM clock is enabled in stm32h5xx_rcc.c with
   * CONFIG_STM32_BKPSRAM.  Open the backup domain and turn on the backup
   * regulator so that the content survives Standby and VBAT modes.
   */

  waswritable = stm32_bbsram_unlock();

  ret = stm32_pwr_enablebreg(true);
  if (ret < 0)
    {
      /* Usable, but the content will not survive the loss of VDD */

      _warn("WARNING: backup regulator not ready\n");
    }

  fcnt = stm32_bbsram_probe(sizes, g_bbsram);

  for (i = 0, ret = OK; i < fcnt && ret >= OK; i++)
    {
      snprintf(devname, sizeof(devname), "%s%d", devpath, i);
      ret = register_driver(devname, &g_stm32_bbsram_fops,
                            0600, &g_bbsram[i]);
    }

  stm32_bbsram_lock(waswritable);

  if (fcnt < 0)
    {
      return fcnt;
    }

  return ret < OK ? ret : fcnt;
}

/****************************************************************************
 * Name: stm32_bbsram_savepanic
 *
 * Description:
 *   Save the panic context in a previously allocated file.  Only the first
 *   call does anything, and only if the file was unlinked (armed) since the
 *   last dump, so that a reboot loop does not overwrite the first dump.
 *
 * Input Parameters:
 *   fileno  - The file number
 *   context - The data to save
 *   length  - The length of the data
 *
 * Returned Value:
 *   Length saved or a negated errno.
 *
 ****************************************************************************/

#if defined(CONFIG_STM32_SAVE_CRASHDUMP)
int stm32_bbsram_savepanic(int fileno, uint8_t *context, int length)
{
  static bool once = false;
  struct bbsramfh_s *bbf;
  int fill;

  /* Keep only the first panic if we panic while panicking */

  if (once)
    {
      return -ENOSPC;
    }

  once = true;

  if (fileno < 0 || fileno >= CONFIG_STM32_BBSRAM_FILES)
    {
      return -EINVAL;
    }

  bbf = g_bbsram[fileno].bbf;
  if (bbf == NULL)
    {
      return -ENXIO;
    }

  /* A non-zero time stamp means that the previous dump was not read and
   * unlinked yet: keep it.
   */

  if (bbf->lastwrite.tv_sec != 0 || bbf->lastwrite.tv_nsec != 0)
    {
      return -EBUSY;
    }

  if (length > bbf->len)
    {
      length = bbf->len;
    }

  stm32_bbsram_unlock();

  stm32_bbsram_internal_write(bbf, (char *)context, 0, length);

  fill = (int)bbf->len - length;
  if (fill > 0)
    {
      memset(&bbf->data[length], 0, fill);
    }

  stm32_bbsram_internal_close(bbf);

  /* Leave the backup domain writable: the system is going down */

  return length;
}
#endif

#endif /* CONFIG_STM32_BBSRAM */
