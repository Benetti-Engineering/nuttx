/****************************************************************************
 * arch/arm/src/stm32h5/stm32_pssi.c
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

/* Parallel synchronous slave interface (PSSI) of the STM32H5 as a
 * character driver: read() receives and write() transmits a buffer on the
 * clock (PDCK) of an external master, with 8 or 16 data lines and the
 * optional data enable (DE) and ready (RDY) signals.  The ioctl commands
 * are in <arch/chip/pssi.h>.
 *
 * The data move between the 8-word FIFO of the PSSI and memory with a
 * GPDMA channel, in words.  A GPDMA block is at most 65535 bytes (BNDT of
 * GPDMA_CxBR1), 65532 in words, and the common GPDMA driver has no linked
 * lists, so a larger buffer takes several blocks: the transfer complete
 * interrupt starts the next one.  Without RDY, the master must not fill
 * (or empty) the FIFO in that time.
 *
 * After a write() the last words are still in the FIFO: the PSSI stays
 * enabled, in transmit mode, so that the master can clock them out, until
 * the next read(), a configuration change or the last close().
 *
 * The Cortex-M33 of the STM32H5 has no data cache, so no cache maintenance
 * is needed on the buffers in SRAM.
 */

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>

#include <sys/param.h>
#include <sys/types.h>
#include <errno.h>
#include <stdbool.h>
#include <stdint.h>

#include <nuttx/arch.h>
#include <nuttx/clock.h>
#include <nuttx/debug.h>
#include <nuttx/fs/fs.h>
#include <nuttx/irq.h>
#include <nuttx/mutex.h>
#include <nuttx/semaphore.h>
#include <arch/board/board.h>
#include <arch/chip/pssi.h>

#include "arm_internal.h"
#include "chip.h"
#include "stm32_dma.h"
#include "stm32_gpio.h"
#include "stm32_pssi.h"
#include "hardware/stm32_dmasigmap.h"
#include "hardware/stm32_rcc.h"

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/* 16 data lines need the eight upper data pins from board.h */

#if defined(GPIO_PSSI_D8) && defined(GPIO_PSSI_D9) && \
    defined(GPIO_PSSI_D10) && defined(GPIO_PSSI_D11) && \
    defined(GPIO_PSSI_D12) && defined(GPIO_PSSI_D13) && \
    defined(GPIO_PSSI_D14) && defined(GPIO_PSSI_D15)
#  define PSSI_HAVE_16LINES 1
#endif

/* Bytes of one GPDMA block, a whole number of words */

#define PSSI_MAXBLOCK      (GPDMA_CXBR1_BNDT_MASK & ~3)

/* Word moves between PSSI_DR and SRAM, one word per request */

#define PSSI_DMA_RX_TR1    (GPDMA_CXTR1_SDW_LOG2_WORD | \
                            GPDMA_CXTR1_DDW_LOG2_WORD | GPDMA_CXTR1_DINC)
#define PSSI_DMA_TX_TR1    (GPDMA_CXTR1_SDW_LOG2_WORD | \
                            GPDMA_CXTR1_DDW_LOG2_WORD | GPDMA_CXTR1_SINC)

/****************************************************************************
 * Private Types
 ****************************************************************************/

struct stm32_pssi_s
{
  mutex_t     lock;       /* Serializes the transfers and the ioctls */
  sem_t       done;       /* Posted at the end of a transfer */
  DMA_HANDLE  dma;        /* GPDMA channel, both directions */
  uint8_t    *buf;        /* Buffer of the current transfer */
  size_t      size;       /* Bytes of the current transfer */
  size_t      offset;     /* Bytes given to the DMA */
  int         result;     /* Result of the transfer, while busy */
  bool        busy;       /* A transfer is in progress */
  bool        tx;         /* The transfer is a write() */
  bool        txactive;   /* Enabled in transmit mode after a write() */
  uint8_t     crefs;      /* Number of opens */
  uint8_t     lines;      /* 8 or 16 data lines */
  uint8_t     de;         /* PSSI_SIGNAL_* of DE */
  uint8_t     rdy;        /* PSSI_SIGNAL_* of RDY */
  uint8_t     edge;       /* PSSI_EDGE_* of PDCK */
  uint32_t    timeout;    /* Timeout of a transfer (ms), 0 for none */
};

/****************************************************************************
 * Private Function Prototypes
 ****************************************************************************/

static void stm32_pssi_dma_callback(DMA_HANDLE handle, uint8_t status,
                                    void *arg);
static int stm32_pssi_open(struct file *filep);
static int stm32_pssi_close(struct file *filep);
static ssize_t stm32_pssi_read(struct file *filep, char *buffer,
                               size_t buflen);
static ssize_t stm32_pssi_write(struct file *filep, const char *buffer,
                                size_t buflen);
static int stm32_pssi_ioctl(struct file *filep, int cmd,
                            unsigned long arg);

/****************************************************************************
 * Private Data
 ****************************************************************************/

/* Pins used in every configuration */

static const uint32_t g_pssi_gpios[] =
{
  GPIO_PSSI_PDCK,
  GPIO_PSSI_D0, GPIO_PSSI_D1, GPIO_PSSI_D2, GPIO_PSSI_D3,
  GPIO_PSSI_D4, GPIO_PSSI_D5, GPIO_PSSI_D6, GPIO_PSSI_D7
};

#ifdef PSSI_HAVE_16LINES
static const uint32_t g_pssi_gpios16[] =
{
  GPIO_PSSI_D8, GPIO_PSSI_D9, GPIO_PSSI_D10, GPIO_PSSI_D11,
  GPIO_PSSI_D12, GPIO_PSSI_D13, GPIO_PSSI_D14, GPIO_PSSI_D15
};
#endif

static const struct file_operations g_pssi_fops =
{
  .open  = stm32_pssi_open,
  .close = stm32_pssi_close,
  .read  = stm32_pssi_read,
  .write = stm32_pssi_write,
  .ioctl = stm32_pssi_ioctl,
};

static struct stm32_pssi_s g_pssi =
{
  .lock = NXMUTEX_INITIALIZER,
  .done = SEM_INITIALIZER(0),
};

/****************************************************************************
 * Private Functions
 ****************************************************************************/

/****************************************************************************
 * Name: stm32_pssi_cr
 *
 * Description:
 *   Value of PSSI_CR for the configuration and direction, PSSI disabled.
 *
 *   CKPOL selects the rising edge to sample the inputs, and the falling
 *   edge to change the outputs: in both directions the data are valid on
 *   the rising edge with CKPOL set.
 *
 ****************************************************************************/

static uint32_t stm32_pssi_cr(struct stm32_pssi_s *priv, bool tx)
{
  uint32_t cr = PSSI_CR_DMAEN;

  if (tx)
    {
      cr |= PSSI_CR_OUTEN;
    }

  if (priv->edge == PSSI_EDGE_RISING)
    {
      cr |= PSSI_CR_CKPOL;
    }

  if (priv->lines == 16)
    {
      cr |= PSSI_CR_EDM_16LINES;
    }

  if (priv->de != PSSI_SIGNAL_DISABLED &&
      priv->rdy != PSSI_SIGNAL_DISABLED)
    {
      cr |= PSSI_CR_DERDYCFG_DERDY;
    }
  else if (priv->de != PSSI_SIGNAL_DISABLED)
    {
      cr |= PSSI_CR_DERDYCFG_DE;
    }
  else if (priv->rdy != PSSI_SIGNAL_DISABLED)
    {
      cr |= PSSI_CR_DERDYCFG_RDY;
    }

  if (priv->de == PSSI_SIGNAL_ACTIVE_HIGH)
    {
      cr |= PSSI_CR_DEPOL;
    }

  if (priv->rdy == PSSI_SIGNAL_ACTIVE_HIGH)
    {
      cr |= PSSI_CR_RDYPOL;
    }

  return cr;
}

/****************************************************************************
 * Name: stm32_pssi_disable
 *
 * Description:
 *   Stop the DMA and disable the PSSI, which empties its FIFO.
 *
 ****************************************************************************/

static void stm32_pssi_disable(struct stm32_pssi_s *priv)
{
  putreg32(0, STM32_PSSI_IER);
  modifyreg32(STM32_PSSI_CR, PSSI_CR_ENABLE | PSSI_CR_DMAEN, 0);
  stm32_dmastop(priv->dma);
  putreg32(PSSI_INT_OVR, STM32_PSSI_ICR);
  priv->txactive = false;
}

/****************************************************************************
 * Name: stm32_pssi_finish
 *
 * Description:
 *   End the transfer with the given result.  Called with interrupts
 *   disabled, from the DMA callback or the PSSI interrupt.
 *
 ****************************************************************************/

static void stm32_pssi_finish(struct stm32_pssi_s *priv, int result)
{
  if (priv->busy)
    {
      priv->busy   = false;
      priv->result = result;
      putreg32(0, STM32_PSSI_IER);
      nxsem_post(&priv->done);
    }
}

/****************************************************************************
 * Name: stm32_pssi_dma_next
 *
 * Description:
 *   Start the DMA transfer of the next block of the buffer.
 *
 ****************************************************************************/

static void stm32_pssi_dma_next(struct stm32_pssi_s *priv)
{
  struct stm32_gpdma_cfg_s cfg;
  uintptr_t mem = (uintptr_t)priv->buf + priv->offset;

  if (priv->tx)
    {
      cfg.src_addr  = mem;
      cfg.dest_addr = STM32_PSSI_DR;
      cfg.tr1       = PSSI_DMA_TX_TR1;
      cfg.request   = GPDMA_CXTR2_REQSEL(GPDMA_REQ_DCMI_PSSI) |
                      GPDMA_CXTR2_DREQ;
    }
  else
    {
      cfg.src_addr  = STM32_PSSI_DR;
      cfg.dest_addr = mem;
      cfg.tr1       = PSSI_DMA_RX_TR1;
      cfg.request   = GPDMA_CXTR2_REQSEL(GPDMA_REQ_DCMI_PSSI);
    }

  cfg.ntransfers = MIN(PSSI_MAXBLOCK, priv->size - priv->offset);
  cfg.priority   = GPDMACFG_PRIO_H;
  cfg.mode       = 0;

  stm32_dmasetup(priv->dma, &cfg);

  priv->offset += cfg.ntransfers;
  stm32_dmastart(priv->dma, stm32_pssi_dma_callback, priv, false);
}

/****************************************************************************
 * Name: stm32_pssi_dma_callback
 *
 * Description:
 *   End of a DMA block: start the next one, or end the transfer.
 *
 ****************************************************************************/

static void stm32_pssi_dma_callback(DMA_HANDLE handle, uint8_t status,
                                    void *arg)
{
  struct stm32_pssi_s *priv = arg;

  if (!priv->busy)
    {
      return;
    }

  if ((status & DMA_STATUS_FATAL) != 0)
    {
      stm32_pssi_finish(priv, -EIO);
    }
  else if ((status & DMA_STATUS_TCF) != 0)
    {
      if (priv->offset < priv->size)
        {
          stm32_pssi_dma_next(priv);
        }
      else
        {
          stm32_pssi_finish(priv, OK);
        }
    }
}

/****************************************************************************
 * Name: stm32_pssi_interrupt
 *
 * Description:
 *   FIFO overrun (receive) or underrun (transmit): the data are lost.
 *
 ****************************************************************************/

static int stm32_pssi_interrupt(int irq, void *context, void *arg)
{
  struct stm32_pssi_s *priv = arg;
  uint32_t flags = getreg32(STM32_PSSI_MIS);

  putreg32(flags, STM32_PSSI_ICR);

  if ((flags & PSSI_INT_OVR) != 0)
    {
      stm32_pssi_finish(priv, -EIO);
    }

  return OK;
}

/****************************************************************************
 * Name: stm32_pssi_transfer
 *
 * Description:
 *   Receive or transmit a buffer and wait for the end, the timeout or a
 *   signal.  A receive that times out returns the bytes already in memory,
 *   if any.
 *
 ****************************************************************************/

static ssize_t stm32_pssi_transfer(struct stm32_pssi_s *priv,
                                   uint8_t *buf, size_t len, bool tx)
{
  irqstate_t flags;
  uint32_t cr;
  ssize_t ret;
  size_t moved = 0;

  if (len == 0)
    {
      return 0;
    }

  if (((uintptr_t)buf & 3) != 0 || (len & 3) != 0)
    {
      return -EINVAL;
    }

  ret = nxmutex_lock(&priv->lock);
  if (ret < 0)
    {
      return ret;
    }

  cr = stm32_pssi_cr(priv, tx);

  /* A write() that follows a write() with the same configuration keeps
   * the PSSI enabled: the end of the previous data is still in its FIFO.
   */

  flags = enter_critical_section();

  if (!priv->txactive ||
      (getreg32(STM32_PSSI_CR) & ~PSSI_CR_ENABLE) != cr)
    {
      stm32_pssi_disable(priv);
      putreg32(cr, STM32_PSSI_CR);
    }

  nxsem_reset(&priv->done, 0);
  putreg32(PSSI_INT_OVR, STM32_PSSI_ICR);

  priv->buf    = buf;
  priv->size   = len;
  priv->offset = 0;
  priv->result = -EIO;
  priv->tx     = tx;
  priv->busy   = true;

  stm32_pssi_dma_next(priv);

  putreg32(PSSI_INT_OVR, STM32_PSSI_IER);
  modifyreg32(STM32_PSSI_CR, 0, PSSI_CR_ENABLE);

  leave_critical_section(flags);

  if (priv->timeout > 0)
    {
      ret = nxsem_tickwait(&priv->done, MSEC2TICK(priv->timeout));
    }
  else
    {
      ret = nxsem_wait(&priv->done);
    }

  flags = enter_critical_section();

  if (priv->busy)
    {
      /* Timeout or signal: the bytes already moved by the DMA */

      priv->busy = false;
      moved = priv->offset - stm32_dmaresidual(priv->dma);
    }
  else
    {
      ret = priv->result;
    }

  if (ret == OK)
    {
      ret = len;
    }
  else if (ret == -ETIMEDOUT && !tx && moved > 0)
    {
      ret = moved;
    }

  /* The last words of a write() go out on the next clocks of the master;
   * after a read() the PSSI is disabled, so that it does not overrun.
   */

  if (tx && ret == (ssize_t)len)
    {
      putreg32(0, STM32_PSSI_IER);
      stm32_dmastop(priv->dma);
      priv->txactive = true;
    }
  else
    {
      stm32_pssi_disable(priv);
    }

  leave_critical_section(flags);
  nxmutex_unlock(&priv->lock);
  return ret;
}

/****************************************************************************
 * Name: stm32_pssi_setpin
 *
 * Description:
 *   Give an optional pin to the PSSI, or release it.
 *
 ****************************************************************************/

static void stm32_pssi_setpin(uint32_t pinset, bool enable)
{
  if (enable)
    {
      stm32_configgpio(pinset);
    }
  else
    {
      stm32_unconfiggpio(pinset);
    }
}

/****************************************************************************
 * Name: stm32_pssi_setlines
 ****************************************************************************/

static int stm32_pssi_setlines(struct stm32_pssi_s *priv,
                               unsigned long lines)
{
#ifdef PSSI_HAVE_16LINES
  int i;

  if (lines != 8 && lines != 16)
    {
      return -EINVAL;
    }

  if (lines != priv->lines)
    {
      for (i = 0; i < nitems(g_pssi_gpios16); i++)
        {
          stm32_pssi_setpin(g_pssi_gpios16[i], lines == 16);
        }
    }

  priv->lines = lines;
  return OK;
#else
  if (lines == 16)
    {
      return -ENOTSUP;
    }

  return lines == 8 ? OK : -EINVAL;
#endif
}

/****************************************************************************
 * Name: stm32_pssi_setde
 ****************************************************************************/

static int stm32_pssi_setde(struct stm32_pssi_s *priv, unsigned long mode)
{
  if (mode > PSSI_SIGNAL_ACTIVE_HIGH)
    {
      return -EINVAL;
    }

#ifdef GPIO_PSSI_DE
  if ((mode == PSSI_SIGNAL_DISABLED) !=
      (priv->de == PSSI_SIGNAL_DISABLED))
    {
      stm32_pssi_setpin(GPIO_PSSI_DE, mode != PSSI_SIGNAL_DISABLED);
    }
#else
  if (mode != PSSI_SIGNAL_DISABLED)
    {
      return -ENOTSUP;
    }
#endif

  priv->de = mode;
  return OK;
}

/****************************************************************************
 * Name: stm32_pssi_setrdy
 ****************************************************************************/

static int stm32_pssi_setrdy(struct stm32_pssi_s *priv, unsigned long mode)
{
  if (mode > PSSI_SIGNAL_ACTIVE_HIGH)
    {
      return -EINVAL;
    }

#ifdef GPIO_PSSI_RDY
  if ((mode == PSSI_SIGNAL_DISABLED) !=
      (priv->rdy == PSSI_SIGNAL_DISABLED))
    {
      stm32_pssi_setpin(GPIO_PSSI_RDY, mode != PSSI_SIGNAL_DISABLED);
    }
#else
  if (mode != PSSI_SIGNAL_DISABLED)
    {
      return -ENOTSUP;
    }
#endif

  priv->rdy = mode;
  return OK;
}

/****************************************************************************
 * Name: stm32_pssi_open
 *
 * Description:
 *   The first open takes a DMA channel and the pins, resets the PSSI and
 *   sets the default configuration.
 *
 ****************************************************************************/

static int stm32_pssi_open(struct file *filep)
{
  struct stm32_pssi_s *priv = filep->f_inode->i_private;
  int ret;
  int i;

  ret = nxmutex_lock(&priv->lock);
  if (ret < 0)
    {
      return ret;
    }

  if (priv->crefs == UINT8_MAX)
    {
      ret = -EMFILE;
      goto out;
    }

  if (priv->crefs == 0)
    {
      /* The channel serves both directions, chosen by GPDMA_CXTR2_DREQ */

      priv->dma = stm32_dmachannel(GPDMA_TTYPE_P2M);
      if (priv->dma == NULL)
        {
          ret = -EBUSY;
          goto out;
        }

      ret = irq_attach(STM32_IRQ_DCMI_PSSI, stm32_pssi_interrupt, priv);
      if (ret < 0)
        {
          stm32_dmafree(priv->dma);
          priv->dma = NULL;
          goto out;
        }

      /* The clock is enabled at boot (CONFIG_STM32_PSSI) */

      modifyreg32(STM32_RCC_AHB2RSTR, 0, RCC_AHB2RSTR_DCMI_PSSIRST);
      modifyreg32(STM32_RCC_AHB2RSTR, RCC_AHB2RSTR_DCMI_PSSIRST, 0);

      for (i = 0; i < nitems(g_pssi_gpios); i++)
        {
          stm32_configgpio(g_pssi_gpios[i]);
        }

      priv->lines    = 8;
      priv->de       = PSSI_SIGNAL_DISABLED;
      priv->rdy      = PSSI_SIGNAL_DISABLED;
      priv->edge     = PSSI_EDGE_RISING;
      priv->timeout  = CONFIG_STM32_PSSI_TIMEOUT;
      priv->txactive = false;

      up_enable_irq(STM32_IRQ_DCMI_PSSI);
    }

  priv->crefs++;

out:
  nxmutex_unlock(&priv->lock);
  return ret;
}

/****************************************************************************
 * Name: stm32_pssi_close
 *
 * Description:
 *   The last close disables the PSSI and releases the DMA channel and the
 *   optional pins.
 *
 ****************************************************************************/

static int stm32_pssi_close(struct file *filep)
{
  struct stm32_pssi_s *priv = filep->f_inode->i_private;
  int ret;

  ret = nxmutex_lock(&priv->lock);
  if (ret < 0)
    {
      return ret;
    }

  if (--priv->crefs == 0)
    {
      up_disable_irq(STM32_IRQ_DCMI_PSSI);
      stm32_pssi_disable(priv);
      irq_detach(STM32_IRQ_DCMI_PSSI);

      stm32_dmafree(priv->dma);
      priv->dma = NULL;

      stm32_pssi_setlines(priv, 8);
      stm32_pssi_setde(priv, PSSI_SIGNAL_DISABLED);
      stm32_pssi_setrdy(priv, PSSI_SIGNAL_DISABLED);
    }

  nxmutex_unlock(&priv->lock);
  return OK;
}

/****************************************************************************
 * Name: stm32_pssi_read
 ****************************************************************************/

static ssize_t stm32_pssi_read(struct file *filep, char *buffer,
                               size_t buflen)
{
  return stm32_pssi_transfer(filep->f_inode->i_private,
                             (uint8_t *)buffer, buflen, false);
}

/****************************************************************************
 * Name: stm32_pssi_write
 ****************************************************************************/

static ssize_t stm32_pssi_write(struct file *filep, const char *buffer,
                                size_t buflen)
{
  return stm32_pssi_transfer(filep->f_inode->i_private,
                             (uint8_t *)buffer, buflen, true);
}

/****************************************************************************
 * Name: stm32_pssi_ioctl
 ****************************************************************************/

static int stm32_pssi_ioctl(struct file *filep, int cmd, unsigned long arg)
{
  struct stm32_pssi_s *priv = filep->f_inode->i_private;
  int ret;

  ret = nxmutex_lock(&priv->lock);
  if (ret < 0)
    {
      return ret;
    }

  switch (cmd)
    {
      case PSSIIOC_SETWIDTH:
        ret = stm32_pssi_setlines(priv, arg);
        break;

      case PSSIIOC_SETDE:
        ret = stm32_pssi_setde(priv, arg);
        break;

      case PSSIIOC_SETRDY:
        ret = stm32_pssi_setrdy(priv, arg);
        break;

      case PSSIIOC_SETEDGE:
        if (arg == PSSI_EDGE_FALLING || arg == PSSI_EDGE_RISING)
          {
            priv->edge = arg;
          }
        else
          {
            ret = -EINVAL;
          }
        break;

      case PSSIIOC_SETTIMEOUT:
        priv->timeout = arg;
        break;

      default:
        ret = -ENOTTY;
        break;
    }

  nxmutex_unlock(&priv->lock);
  return ret;
}

/****************************************************************************
 * Public Functions
 ****************************************************************************/

/****************************************************************************
 * Name: stm32_pssi_register
 ****************************************************************************/

int stm32_pssi_register(const char *devpath)
{
  return register_driver(devpath, &g_pssi_fops, 0666, &g_pssi);
}
