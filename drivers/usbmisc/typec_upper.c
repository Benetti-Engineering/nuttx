/****************************************************************************
 * drivers/usbmisc/typec_upper.c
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
#include <debug.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdbool.h>
#include <string.h>
#include <sys/param.h>

#include <nuttx/clock.h>
#include <nuttx/fs/fs.h>
#include <nuttx/kmalloc.h>
#include <nuttx/mutex.h>
#include <nuttx/semaphore.h>
#include <nuttx/spinlock.h>
#include <nuttx/usb/typec.h>

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/* A PD message takes about 1.5 ms on the wire; allow for a retry by the
 * PHY and for a slow tick.
 */

#define TYPEC_TX_TIMEOUT    MAX(MSEC2TICK(20), 2)

/****************************************************************************
 * Private Types
 ****************************************************************************/

struct typec_upper_s
{
  FAR struct typec_lowerhalf_s *lower;
  mutex_t lock;                 /* Serializes setrole/send */
  spinlock_t spinlock;          /* Protects the fields below */
  sem_t rxsem;                  /* Wakes up blocked readers */
  sem_t txsem;                  /* Signals the end of a transmission */
  uint8_t nrxwait;              /* Readers waiting on rxsem */
  bool txbusy;                  /* A transmission is pending */
  bool changed;                 /* Port state changed (POLLPRI) */
  int txresult;                 /* Result of the last transmission */
  uint16_t rxdropped;           /* Records lost on a full queue */
  uint8_t head;                 /* Next record to read */
  uint8_t count;                /* Records in the queue */
  struct typec_pdmsg_s rxq[CONFIG_USBMISC_TYPEC_RXQUEUE];
  FAR struct pollfd_s *fds[CONFIG_USBMISC_TYPEC_NPOLLWAITERS];
};

/****************************************************************************
 * Private Function Prototypes
 ****************************************************************************/

static ssize_t typec_read(FAR struct file *filep, FAR char *buffer,
                          size_t buflen);
static int typec_ioctl(FAR struct file *filep, int cmd, unsigned long arg);
static int typec_poll(FAR struct file *filep, FAR struct pollfd_s *fds,
                      bool setup);

/****************************************************************************
 * Private Data
 ****************************************************************************/

static const struct file_operations g_typec_fops =
{
  NULL,          /* open */
  NULL,          /* close */
  typec_read,    /* read */
  NULL,          /* write */
  NULL,          /* seek */
  typec_ioctl,   /* ioctl */
  NULL,          /* truncate */
  typec_poll,    /* poll */
};

/****************************************************************************
 * Private Functions
 ****************************************************************************/

/****************************************************************************
 * Name: typec_transmit
 *
 * Description:
 *   Start a transmission (msg, or a Hard Reset if msg is NULL) and wait for
 *   its end.
 *
 ****************************************************************************/

static int typec_transmit(FAR struct typec_upper_s *priv,
                          FAR const struct typec_pdmsg_s *msg)
{
  FAR struct typec_lowerhalf_s *lower = priv->lower;
  irqstate_t flags;
  bool busy;
  int ret;

  flags = spin_lock_irqsave(&priv->spinlock);
  priv->txbusy   = true;
  priv->txresult = -ETIMEDOUT;
  spin_unlock_irqrestore(&priv->spinlock, flags);

  if (msg != NULL)
    {
      ret = lower->ops->send(lower, msg);
    }
  else
    {
      ret = lower->ops->hardreset(lower);
    }

  if (ret >= 0)
    {
      ret = nxsem_tickwait_uninterruptible(&priv->txsem, TYPEC_TX_TIMEOUT);
    }

  flags = spin_lock_irqsave(&priv->spinlock);
  busy = priv->txbusy;
  priv->txbusy = false;
  spin_unlock_irqrestore(&priv->spinlock, flags);

  if (ret == -ETIMEDOUT)
    {
      if (busy)
        {
          /* No completion: make the lower half forget it */

          lower->ops->cancel(lower);
          return -ETIMEDOUT;
        }

      /* The completion came after the timeout: take its post */

      nxsem_trywait(&priv->txsem);
      ret = OK;
    }

  return ret < 0 ? ret : priv->txresult;
}

/****************************************************************************
 * Name: typec_read
 ****************************************************************************/

static ssize_t typec_read(FAR struct file *filep, FAR char *buffer,
                          size_t buflen)
{
  FAR struct typec_upper_s *priv = filep->f_inode->i_private;
  FAR struct typec_pdmsg_s *dest = (FAR struct typec_pdmsg_s *)buffer;
  irqstate_t flags;
  ssize_t nread = 0;
  int ret;

  if (buflen < sizeof(struct typec_pdmsg_s))
    {
      return -EINVAL;
    }

  flags = spin_lock_irqsave(&priv->spinlock);
  while (priv->count == 0)
    {
      if ((filep->f_oflags & O_NONBLOCK) != 0)
        {
          spin_unlock_irqrestore(&priv->spinlock, flags);
          return -EAGAIN;
        }

      priv->nrxwait++;
      spin_unlock_irqrestore(&priv->spinlock, flags);

      ret = nxsem_wait(&priv->rxsem);

      flags = spin_lock_irqsave(&priv->spinlock);
      if (ret < 0)
        {
          if (priv->nrxwait > 0)
            {
              priv->nrxwait--;
            }

          spin_unlock_irqrestore(&priv->spinlock, flags);
          return ret;
        }
    }

  while (priv->count > 0 && buflen >= sizeof(struct typec_pdmsg_s))
    {
      memcpy(dest++, &priv->rxq[priv->head], sizeof(struct typec_pdmsg_s));
      priv->head = (priv->head + 1) % CONFIG_USBMISC_TYPEC_RXQUEUE;
      priv->count--;
      buflen -= sizeof(struct typec_pdmsg_s);
      nread  += sizeof(struct typec_pdmsg_s);
    }

  spin_unlock_irqrestore(&priv->spinlock, flags);
  return nread;
}

/****************************************************************************
 * Name: typec_ioctl
 ****************************************************************************/

static int typec_ioctl(FAR struct file *filep, int cmd, unsigned long arg)
{
  FAR struct typec_upper_s *priv = filep->f_inode->i_private;
  FAR struct typec_lowerhalf_s *lower = priv->lower;
  irqstate_t flags;
  int ret;

  ret = nxmutex_lock(&priv->lock);
  if (ret < 0)
    {
      return ret;
    }

  switch (cmd)
    {
      case TYPECIOC_SETROLE:
        {
          FAR const struct typec_role_s *role =
            (FAR const struct typec_role_s *)((uintptr_t)arg);

          if (role == NULL || role->role > TYPEC_ROLE_SOURCE ||
              role->rp > TYPEC_RP_3A0)
            {
              ret = -EINVAL;
              break;
            }

          ret = lower->ops->setrole(lower, role);
        }
        break;

      case TYPECIOC_GETSTATUS:
        {
          FAR struct typec_status_s *status =
            (FAR struct typec_status_s *)((uintptr_t)arg);

          if (status == NULL)
            {
              ret = -EINVAL;
              break;
            }

          flags = spin_lock_irqsave(&priv->spinlock);
          priv->changed = false;
          spin_unlock_irqrestore(&priv->spinlock, flags);

          memset(status, 0, sizeof(*status));
          ret = lower->ops->getstatus(lower, status);
          status->rxdropped = priv->rxdropped;
        }
        break;

      case TYPECIOC_SENDMSG:
        {
          FAR const struct typec_pdmsg_s *msg =
            (FAR const struct typec_pdmsg_s *)((uintptr_t)arg);

          if (msg == NULL || msg->len > TYPEC_PD_MAXLEN ||
              (msg->sop != TYPEC_SOP_CABLE_RESET &&
               (msg->sop > TYPEC_SOP2_DEBUG || msg->len < 2)))
            {
              ret = -EINVAL;
              break;
            }

          ret = typec_transmit(priv, msg);
        }
        break;

      case TYPECIOC_HARDRESET:
        ret = typec_transmit(priv, NULL);
        break;

      default:
        ret = -ENOTTY;
        break;
    }

  nxmutex_unlock(&priv->lock);
  return ret;
}

/****************************************************************************
 * Name: typec_poll
 ****************************************************************************/

static int typec_poll(FAR struct file *filep, FAR struct pollfd_s *fds,
                      bool setup)
{
  FAR struct typec_upper_s *priv = filep->f_inode->i_private;
  pollevent_t eventset = 0;
  irqstate_t flags;
  int ret = OK;
  int i;

  flags = spin_lock_irqsave(&priv->spinlock);

  if (setup)
    {
      for (i = 0; i < CONFIG_USBMISC_TYPEC_NPOLLWAITERS; i++)
        {
          if (priv->fds[i] == NULL)
            {
              priv->fds[i] = fds;
              fds->priv    = &priv->fds[i];
              break;
            }
        }

      if (i >= CONFIG_USBMISC_TYPEC_NPOLLWAITERS)
        {
          fds->priv = NULL;
          ret = -EBUSY;
        }
      else
        {
          if (priv->count > 0)
            {
              eventset |= POLLIN;
            }

          if (priv->changed)
            {
              eventset |= POLLPRI;
            }
        }
    }
  else if (fds->priv != NULL)
    {
      FAR struct pollfd_s **slot = (FAR struct pollfd_s **)fds->priv;

      *slot     = NULL;
      fds->priv = NULL;
    }

  spin_unlock_irqrestore(&priv->spinlock, flags);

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
 * Name: typec_rxmsg
 ****************************************************************************/

void typec_rxmsg(FAR struct typec_lowerhalf_s *lower,
                 FAR const struct typec_pdmsg_s *msg)
{
  FAR struct typec_upper_s *priv = lower->upper;
  irqstate_t flags;
  uint8_t nwake;
  int tail;

  if (priv == NULL)
    {
      return;
    }

  flags = spin_lock_irqsave(&priv->spinlock);

  if (priv->count >= CONFIG_USBMISC_TYPEC_RXQUEUE)
    {
      priv->rxdropped++;
      spin_unlock_irqrestore(&priv->spinlock, flags);
      return;
    }

  tail = (priv->head + priv->count) % CONFIG_USBMISC_TYPEC_RXQUEUE;
  memcpy(&priv->rxq[tail], msg, sizeof(struct typec_pdmsg_s));
  priv->count++;

  nwake = priv->nrxwait;
  priv->nrxwait = 0;
  spin_unlock_irqrestore(&priv->spinlock, flags);

  while (nwake-- > 0)
    {
      nxsem_post(&priv->rxsem);
    }

  poll_notify(priv->fds, CONFIG_USBMISC_TYPEC_NPOLLWAITERS, POLLIN);
}

/****************************************************************************
 * Name: typec_txdone
 ****************************************************************************/

void typec_txdone(FAR struct typec_lowerhalf_s *lower, int result)
{
  FAR struct typec_upper_s *priv = lower->upper;
  irqstate_t flags;
  bool busy;

  if (priv == NULL)
    {
      return;
    }

  flags = spin_lock_irqsave(&priv->spinlock);
  busy = priv->txbusy;
  if (busy)
    {
      priv->txbusy   = false;
      priv->txresult = result;
    }

  spin_unlock_irqrestore(&priv->spinlock, flags);

  if (busy)
    {
      nxsem_post(&priv->txsem);
    }
}

/****************************************************************************
 * Name: typec_portchanged
 ****************************************************************************/

void typec_portchanged(FAR struct typec_lowerhalf_s *lower)
{
  FAR struct typec_upper_s *priv = lower->upper;
  irqstate_t flags;

  if (priv == NULL)
    {
      return;
    }

  flags = spin_lock_irqsave(&priv->spinlock);
  priv->changed = true;
  spin_unlock_irqrestore(&priv->spinlock, flags);

  poll_notify(priv->fds, CONFIG_USBMISC_TYPEC_NPOLLWAITERS, POLLPRI);
}

/****************************************************************************
 * Name: typec_register
 ****************************************************************************/

int typec_register(FAR const char *path,
                   FAR struct typec_lowerhalf_s *lower)
{
  FAR struct typec_upper_s *priv;
  int ret;

  DEBUGASSERT(path != NULL && lower != NULL && lower->ops != NULL);

  priv = kmm_zalloc(sizeof(struct typec_upper_s));
  if (priv == NULL)
    {
      return -ENOMEM;
    }

  priv->lower = lower;
  nxmutex_init(&priv->lock);
  spin_lock_init(&priv->spinlock);
  nxsem_init(&priv->rxsem, 0, 0);
  nxsem_init(&priv->txsem, 0, 0);

  ret = register_driver(path, &g_typec_fops, 0666, priv);
  if (ret < 0)
    {
      uerr("ERROR: register_driver(%s) failed: %d\n", path, ret);
      nxsem_destroy(&priv->txsem);
      nxsem_destroy(&priv->rxsem);
      nxmutex_destroy(&priv->lock);
      kmm_free(priv);
      return ret;
    }

  /* Enable the callbacks only now that the device exists */

  lower->upper = priv;
  return OK;
}
