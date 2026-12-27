/****************************************************************************
 * drivers/cec/cec_upper.c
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

#include <assert.h>
#include <nuttx/debug.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <string.h>
#include <strings.h>

#include <nuttx/cec/cec.h>
#include <nuttx/clock.h>
#include <nuttx/fs/fs.h>
#include <nuttx/kmalloc.h>
#include <nuttx/mutex.h>
#include <nuttx/semaphore.h>
#include <nuttx/spinlock.h>

/****************************************************************************
 * Private Types
 ****************************************************************************/

struct cec_upperhalf_s
{
  FAR struct cec_lowerhalf_s *lower;
  mutex_t lock;                   /* Open count and configuration */
  mutex_t txlock;                 /* One transmission at a time */
  sem_t rxsem;                    /* Wakes up the readers */
  sem_t txsem;                    /* Signals the end of a transmission */
  spinlock_t spinlock;            /* RX queue and TX state */
  uint8_t crefs;                  /* Number of opens */
  uint8_t rxhead;                 /* Next frame to read */
  uint8_t rxcount;                /* Frames in the RX queue */
  uint8_t nrxwaiters;             /* Readers waiting on rxsem */
  bool txbusy;                    /* Waiting for cec_txdone() */
  bool monitor;                   /* Receive all frames */
  int txstatus;                   /* Result of the last transmission */
  uint16_t logaddrs;              /* Logical address mask */
  FAR struct pollfd_s *fds[CONFIG_CEC_NPOLLWAITERS];
  struct cec_msg_s rxq[CONFIG_CEC_RXQUEUE_SIZE];
};

/****************************************************************************
 * Private Function Prototypes
 ****************************************************************************/

static int     cec_open(FAR struct file *filep);
static int     cec_close(FAR struct file *filep);
static ssize_t cec_read(FAR struct file *filep, FAR char *buffer,
                        size_t buflen);
static ssize_t cec_write(FAR struct file *filep, FAR const char *buffer,
                         size_t buflen);
static int     cec_ioctl(FAR struct file *filep, int cmd,
                         unsigned long arg);
static int     cec_poll(FAR struct file *filep, FAR struct pollfd_s *fds,
                        bool setup);

/****************************************************************************
 * Private Data
 ****************************************************************************/

static const struct file_operations g_cec_fops =
{
  cec_open,    /* open */
  cec_close,   /* close */
  cec_read,    /* read */
  cec_write,   /* write */
  NULL,        /* seek */
  cec_ioctl,   /* ioctl */
  NULL,        /* truncate */
  cec_poll     /* poll */
};

/****************************************************************************
 * Private Functions
 ****************************************************************************/

/****************************************************************************
 * Name: cec_configure
 *
 * Description:
 *   Enable the lower half and apply the current configuration.
 *
 ****************************************************************************/

static int cec_configure(FAR struct cec_upperhalf_s *upper)
{
  FAR struct cec_lowerhalf_s *lower = upper->lower;
  int ret;

  ret = lower->ops->setup(lower);
  if (ret >= 0)
    {
      ret = lower->ops->setlogaddrs(lower, upper->logaddrs);
    }

  if (ret >= 0 && lower->ops->setmonitor != NULL)
    {
      ret = lower->ops->setmonitor(lower, upper->monitor);
    }

  return ret;
}

static int cec_open(FAR struct file *filep)
{
  FAR struct cec_upperhalf_s *upper = filep->f_inode->i_private;
  int ret;

  ret = nxmutex_lock(&upper->lock);
  if (ret < 0)
    {
      return ret;
    }

  if (upper->crefs == UINT8_MAX)
    {
      ret = -EMFILE;
    }
  else if (upper->crefs == 0)
    {
      upper->rxcount = 0;
      ret = cec_configure(upper);
    }

  if (ret >= 0)
    {
      upper->crefs++;
      ret = OK;
    }

  nxmutex_unlock(&upper->lock);
  return ret;
}

static int cec_close(FAR struct file *filep)
{
  FAR struct cec_upperhalf_s *upper = filep->f_inode->i_private;
  FAR struct cec_lowerhalf_s *lower = upper->lower;

  nxmutex_lock(&upper->lock);
  if (--upper->crefs == 0)
    {
      lower->ops->shutdown(lower);
    }

  nxmutex_unlock(&upper->lock);
  return OK;
}

static ssize_t cec_read(FAR struct file *filep, FAR char *buffer,
                        size_t buflen)
{
  FAR struct cec_upperhalf_s *upper = filep->f_inode->i_private;
  FAR struct cec_msg_s *msg = (FAR struct cec_msg_s *)buffer;
  size_t nmsgs = buflen / sizeof(struct cec_msg_s);
  size_t nread = 0;
  irqstate_t flags;
  int ret;

  if (nmsgs == 0)
    {
      return -EINVAL;
    }

  flags = spin_lock_irqsave(&upper->spinlock);
  while (upper->rxcount == 0)
    {
      if ((filep->f_oflags & O_NONBLOCK) != 0)
        {
          spin_unlock_irqrestore(&upper->spinlock, flags);
          return -EAGAIN;
        }

      upper->nrxwaiters++;
      spin_unlock_irqrestore(&upper->spinlock, flags);
      ret = nxsem_wait(&upper->rxsem);
      flags = spin_lock_irqsave(&upper->spinlock);
      upper->nrxwaiters--;

      if (ret < 0)
        {
          spin_unlock_irqrestore(&upper->spinlock, flags);
          return ret;
        }
    }

  while (upper->rxcount > 0 && nread < nmsgs)
    {
      msg[nread++] = upper->rxq[upper->rxhead];
      upper->rxhead = (upper->rxhead + 1) % CONFIG_CEC_RXQUEUE_SIZE;
      upper->rxcount--;
    }

  spin_unlock_irqrestore(&upper->spinlock, flags);
  return nread * sizeof(struct cec_msg_s);
}

static ssize_t cec_write(FAR struct file *filep, FAR const char *buffer,
                         size_t buflen)
{
  FAR struct cec_upperhalf_s *upper = filep->f_inode->i_private;
  FAR struct cec_lowerhalf_s *lower = upper->lower;
  FAR const struct cec_msg_s *msg = (FAR const struct cec_msg_s *)buffer;
  irqstate_t flags;
  int ret;

  if (buflen != sizeof(struct cec_msg_s) || msg->len == 0 ||
      msg->len > CEC_MAX_MSG_SIZE)
    {
      return -EINVAL;
    }

  if ((filep->f_oflags & O_NONBLOCK) != 0)
    {
      ret = nxmutex_trylock(&upper->txlock);
      if (ret < 0)
        {
          return -EAGAIN;
        }
    }
  else
    {
      ret = nxmutex_lock(&upper->txlock);
      if (ret < 0)
        {
          return ret;
        }
    }

  nxsem_reset(&upper->txsem, 0);

  flags = spin_lock_irqsave(&upper->spinlock);
  upper->txbusy = true;
  spin_unlock_irqrestore(&upper->spinlock, flags);

  ret = lower->ops->transmit(lower, msg->msg, msg->len);
  if (ret >= 0)
    {
      nxsem_tickwait_uninterruptible(&upper->txsem,
                                     MSEC2TICK(CONFIG_CEC_TXTIMEOUT));
    }

  flags = spin_lock_irqsave(&upper->spinlock);
  if (ret >= 0)
    {
      ret = upper->txbusy ? -ETIMEDOUT : upper->txstatus;
    }

  upper->txbusy = false;
  spin_unlock_irqrestore(&upper->spinlock, flags);

  if (ret == -ETIMEDOUT)
    {
      /* Stop the transmission: restart the hardware */

      nxmutex_lock(&upper->lock);
      lower->ops->shutdown(lower);
      cec_configure(upper);
      nxmutex_unlock(&upper->lock);
    }

  poll_notify(upper->fds, CONFIG_CEC_NPOLLWAITERS, POLLOUT);
  nxmutex_unlock(&upper->txlock);
  return ret < 0 ? ret : (ssize_t)sizeof(struct cec_msg_s);
}

static int cec_ioctl(FAR struct file *filep, int cmd, unsigned long arg)
{
  FAR struct cec_upperhalf_s *upper = filep->f_inode->i_private;
  FAR struct cec_lowerhalf_s *lower = upper->lower;
  int ret;

  /* Wait for the end of an ongoing transmission: changing the
   * configuration may reset the hardware.
   */

  ret = nxmutex_lock(&upper->txlock);
  if (ret < 0)
    {
      return ret;
    }

  ret = nxmutex_lock(&upper->lock);
  if (ret < 0)
    {
      nxmutex_unlock(&upper->txlock);
      return ret;
    }

  switch (cmd)
    {
      case CEC_G_CAPS:
        {
          FAR struct cec_caps_s *caps =
            (FAR struct cec_caps_s *)(uintptr_t)arg;

          if (caps == NULL)
            {
              ret = -EINVAL;
              break;
            }

          *caps = lower->caps;
        }
        break;

      case CEC_S_LOGADDRS:
        {
          uint16_t logaddrs = (uint16_t)arg;

          if (arg > 0x7fff ||
              popcount(logaddrs) > lower->caps.max_logaddrs)
            {
              ret = -EINVAL;
              break;
            }

          ret = lower->ops->setlogaddrs(lower, logaddrs);
          if (ret >= 0)
            {
              upper->logaddrs = logaddrs;
            }
        }
        break;

      case CEC_G_LOGADDRS:
        {
          FAR uint16_t *logaddrs = (FAR uint16_t *)(uintptr_t)arg;

          if (logaddrs == NULL)
            {
              ret = -EINVAL;
              break;
            }

          *logaddrs = upper->logaddrs;
        }
        break;

      case CEC_S_MONITOR:
        if (lower->ops->setmonitor == NULL)
          {
            ret = -ENOTTY;
            break;
          }

        ret = lower->ops->setmonitor(lower, arg != 0);
        if (ret >= 0)
          {
            upper->monitor = arg != 0;
          }
        break;

      default:
        ret = -ENOTTY;
        break;
    }

  nxmutex_unlock(&upper->lock);
  nxmutex_unlock(&upper->txlock);
  return ret;
}

static int cec_poll(FAR struct file *filep, FAR struct pollfd_s *fds,
                    bool setup)
{
  FAR struct cec_upperhalf_s *upper = filep->f_inode->i_private;
  pollevent_t eventset = 0;
  irqstate_t flags;
  int ret = OK;
  int i;

  flags = spin_lock_irqsave(&upper->spinlock);
  if (setup)
    {
      for (i = 0; i < CONFIG_CEC_NPOLLWAITERS; i++)
        {
          if (upper->fds[i] == NULL)
            {
              upper->fds[i] = fds;
              fds->priv = &upper->fds[i];
              break;
            }
        }

      if (i >= CONFIG_CEC_NPOLLWAITERS)
        {
          ret = -EBUSY;
        }
      else
        {
          if (upper->rxcount > 0)
            {
              eventset |= POLLIN;
            }

          if (!upper->txbusy)
            {
              eventset |= POLLOUT;
            }
        }
    }
  else if (fds->priv != NULL)
    {
      *(FAR struct pollfd_s **)fds->priv = NULL;
      fds->priv = NULL;
    }

  spin_unlock_irqrestore(&upper->spinlock, flags);

  if (eventset != 0)
    {
      poll_notify(&fds, 1, eventset);
    }

  return ret;
}

/****************************************************************************
 * Public Functions
 ****************************************************************************/

/****************************************************************************
 * Name: cec_receive
 ****************************************************************************/

void cec_receive(FAR struct cec_lowerhalf_s *lower,
                 FAR const uint8_t *msg, size_t len)
{
  FAR struct cec_upperhalf_s *upper = lower->priv;
  FAR struct cec_msg_s *rxmsg;
  irqstate_t flags;
  bool wake;

  if (len == 0 || len > CEC_MAX_MSG_SIZE)
    {
      return;
    }

  flags = spin_lock_irqsave(&upper->spinlock);
  if (upper->rxcount >= CONFIG_CEC_RXQUEUE_SIZE)
    {
      /* Queue full: drop the new frame */

      spin_unlock_irqrestore(&upper->spinlock, flags);
      return;
    }

  rxmsg = &upper->rxq[(upper->rxhead + upper->rxcount) %
                      CONFIG_CEC_RXQUEUE_SIZE];
  rxmsg->len = len;
  memcpy(rxmsg->msg, msg, len);
  upper->rxcount++;
  wake = upper->nrxwaiters > 0;
  spin_unlock_irqrestore(&upper->spinlock, flags);

  if (wake)
    {
      nxsem_post(&upper->rxsem);
    }

  poll_notify(upper->fds, CONFIG_CEC_NPOLLWAITERS, POLLIN);
}

/****************************************************************************
 * Name: cec_txdone
 ****************************************************************************/

void cec_txdone(FAR struct cec_lowerhalf_s *lower, int status)
{
  FAR struct cec_upperhalf_s *upper = lower->priv;
  irqstate_t flags;
  bool wake;

  flags = spin_lock_irqsave(&upper->spinlock);
  wake = upper->txbusy;
  if (wake)
    {
      upper->txbusy = false;
      upper->txstatus = status;
    }

  spin_unlock_irqrestore(&upper->spinlock, flags);

  if (wake)
    {
      nxsem_post(&upper->txsem);
    }
}

/****************************************************************************
 * Name: cec_register
 ****************************************************************************/

int cec_register(FAR const char *path, FAR struct cec_lowerhalf_s *lower)
{
  FAR struct cec_upperhalf_s *upper;
  int ret;

  DEBUGASSERT(path != NULL && lower != NULL && lower->ops != NULL);
  DEBUGASSERT(lower->ops->setup != NULL && lower->ops->shutdown != NULL &&
              lower->ops->setlogaddrs != NULL &&
              lower->ops->transmit != NULL);

  upper = kmm_zalloc(sizeof(struct cec_upperhalf_s));
  if (upper == NULL)
    {
      return -ENOMEM;
    }

  upper->lower = lower;
  nxmutex_init(&upper->lock);
  nxmutex_init(&upper->txlock);
  nxsem_init(&upper->rxsem, 0, 0);
  nxsem_init(&upper->txsem, 0, 0);
  spin_lock_init(&upper->spinlock);
  lower->priv = upper;

  ret = register_driver(path, &g_cec_fops, 0666, upper);
  if (ret < 0)
    {
      _err("ERROR: register_driver(%s) failed: %d\n", path, ret);
      nxsem_destroy(&upper->txsem);
      nxsem_destroy(&upper->rxsem);
      nxmutex_destroy(&upper->txlock);
      nxmutex_destroy(&upper->lock);
      lower->priv = NULL;
      kmm_free(upper);
    }

  return ret;
}
