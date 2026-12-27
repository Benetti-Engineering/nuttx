/****************************************************************************
 * arch/arm/src/stm32h5/stm32_cec.c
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
#include <stdint.h>
#include <string.h>
#include <errno.h>
#include <assert.h>

#include <nuttx/arch.h>
#include <nuttx/irq.h>
#include <nuttx/spinlock.h>
#include <nuttx/cec/cec.h>

#include <arch/board/board.h>

#include "arm_internal.h"
#include "stm32_gpio.h"
#include "stm32_rcc.h"
#include "stm32_cec.h"
#include "hardware/stm32_cec.h"

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

#ifndef GPIO_CEC
#  error "GPIO_CEC must be defined in board.h"
#endif

/* The CEC kernel clock is the LSE unless the board selects another one */

#if !defined(STM32_RCC_CCIPR5_CECSEL) || \
    STM32_RCC_CCIPR5_CECSEL == RCC_CCIPR5_CECSEL_LSECK
#  ifndef STM32_USE_LSE
#    error "The CEC kernel clock is the LSE: define STM32_USE_LSE"
#  endif
#endif

/* Signal free time chosen by the hardware as the CEC specification asks
 * (SFT = 0), standard Rx tolerance, reception stopped on a bit rising
 * error and no error bit generation: the peripheral only reports errors.
 */

#define CEC_CFGR_DEFAULT  (CEC_CFGR_SFT(0) | CEC_CFGR_BRESTP)

#define CEC_IER_DEFAULT   (CEC_IER_ALL)

/****************************************************************************
 * Private Types
 ****************************************************************************/

struct stm32_cec_s
{
  struct cec_lowerhalf_s lower;   /* Must be first */
  spinlock_t lock;
  uint32_t cfgr;                  /* CFGR value: addresses and listen mode */
  uint8_t txbuf[CEC_MAX_MSG_SIZE];
  uint8_t txlen;                  /* Bytes in txbuf, 0 when idle */
  uint8_t txpos;                  /* Next byte to write to TXDR */
  uint8_t rxbuf[CEC_MAX_MSG_SIZE];
  uint8_t rxlen;
  bool rxoverflow;                /* Frame longer than CEC_MAX_MSG_SIZE */
};

/****************************************************************************
 * Private Function Prototypes
 ****************************************************************************/

static int stm32_cec_setup(FAR struct cec_lowerhalf_s *lower);
static int stm32_cec_shutdown(FAR struct cec_lowerhalf_s *lower);
static int stm32_cec_setlogaddrs(FAR struct cec_lowerhalf_s *lower,
                                 uint16_t logaddrs);
static int stm32_cec_setmonitor(FAR struct cec_lowerhalf_s *lower,
                                bool enable);
static int stm32_cec_transmit(FAR struct cec_lowerhalf_s *lower,
                              FAR const uint8_t *msg, size_t len);

/****************************************************************************
 * Private Data
 ****************************************************************************/

static const struct cec_ops_s g_stm32_cec_ops =
{
  .setup       = stm32_cec_setup,
  .shutdown    = stm32_cec_shutdown,
  .setlogaddrs = stm32_cec_setlogaddrs,
  .setmonitor  = stm32_cec_setmonitor,
  .transmit    = stm32_cec_transmit,
};

static struct stm32_cec_s g_stm32_cec =
{
  .lower =
    {
      .ops  = &g_stm32_cec_ops,
      .caps =
        {
          .max_logaddrs = 15,
          .flags        = CEC_CAP_MONITOR,
        },
    },
  .lock = SP_UNLOCKED,
  .cfgr = CEC_CFGR_DEFAULT,
};

/****************************************************************************
 * Private Functions
 ****************************************************************************/

/****************************************************************************
 * Name: stm32_cec_writecfgr
 *
 * Description:
 *   CFGR can only be written while the peripheral is disabled.  Disabling
 *   it aborts an ongoing reception or transmission.
 *
 ****************************************************************************/

static void stm32_cec_writecfgr(FAR struct stm32_cec_s *priv)
{
  putreg32(0, STM32_CEC_CR);
  putreg32(priv->cfgr, STM32_CEC_CFGR);
  putreg32(CEC_ISR_ALL, STM32_CEC_ISR);
  priv->rxlen = 0;
  priv->rxoverflow = false;
  priv->txlen = 0;
  putreg32(CEC_CR_CECEN, STM32_CEC_CR);
}

/****************************************************************************
 * Name: stm32_cec_interrupt
 ****************************************************************************/

static int stm32_cec_interrupt(int irq, FAR void *context, FAR void *arg)
{
  FAR struct stm32_cec_s *priv = arg;
  uint32_t isr;
  int txstatus = 1;

  spin_lock(&priv->lock);
  isr = getreg32(STM32_CEC_ISR);

  /* Reception: read the byte before RXEND delivers the frame */

  if ((isr & CEC_ISR_RXBR) != 0)
    {
      uint8_t data = getreg32(STM32_CEC_RXDR) & CEC_RXDR_MASK;

      if (priv->rxlen < CEC_MAX_MSG_SIZE)
        {
          priv->rxbuf[priv->rxlen++] = data;
        }
      else
        {
          priv->rxoverflow = true;
        }
    }

  if ((isr & CEC_ISR_RXERRORS) != 0)
    {
      /* The reception is aborted: drop the frame */

      priv->rxlen = 0;
      priv->rxoverflow = false;
    }
  else if ((isr & CEC_ISR_RXEND) != 0)
    {
      if (priv->rxlen > 0 && !priv->rxoverflow)
        {
          cec_receive(&priv->lower, priv->rxbuf, priv->rxlen);
        }

      priv->rxlen = 0;
      priv->rxoverflow = false;
    }

  /* Transmission.  On arbitration loss TXSOM stays set and the hardware
   * retries the frame by itself, so ARBLST is only cleared.
   */

  if ((isr & CEC_ISR_TXBR) != 0 && priv->txlen > 0 &&
      priv->txpos < priv->txlen)
    {
      if (priv->txpos == priv->txlen - 1)
        {
          modifyreg32(STM32_CEC_CR, 0, CEC_CR_TXEOM);
        }

      putreg32(priv->txbuf[priv->txpos++], STM32_CEC_TXDR);
    }

  if (priv->txlen > 0)
    {
      if ((isr & CEC_ISR_TXACKE) != 0)
        {
          txstatus = -ENXIO;
        }
      else if ((isr & (CEC_ISR_TXERR | CEC_ISR_TXUDR)) != 0)
        {
          txstatus = -EIO;
        }
      else if ((isr & CEC_ISR_TXEND) != 0)
        {
          txstatus = OK;
        }

      if (txstatus <= 0)
        {
          priv->txlen = 0;
        }
    }

  putreg32(isr, STM32_CEC_ISR);
  spin_unlock(&priv->lock);

  if (txstatus <= 0)
    {
      cec_txdone(&priv->lower, txstatus);
    }

  return OK;
}

/****************************************************************************
 * Name: stm32_cec_setup
 ****************************************************************************/

static int stm32_cec_setup(FAR struct cec_lowerhalf_s *lower)
{
  FAR struct stm32_cec_s *priv = (FAR struct stm32_cec_s *)lower;
  irqstate_t flags;

  /* The bus clock is enabled at boot by stm32h5xx_rcc.c and the kernel
   * clock (LSE by default) is selected there.
   */

  stm32_configgpio(GPIO_CEC);

  flags = spin_lock_irqsave(&priv->lock);
  stm32_cec_writecfgr(priv);
  putreg32(CEC_IER_DEFAULT, STM32_CEC_IER);
  spin_unlock_irqrestore(&priv->lock, flags);

  up_enable_irq(STM32_IRQ_CEC);
  return OK;
}

/****************************************************************************
 * Name: stm32_cec_shutdown
 ****************************************************************************/

static int stm32_cec_shutdown(FAR struct cec_lowerhalf_s *lower)
{
  FAR struct stm32_cec_s *priv = (FAR struct stm32_cec_s *)lower;
  irqstate_t flags;

  up_disable_irq(STM32_IRQ_CEC);

  flags = spin_lock_irqsave(&priv->lock);
  putreg32(0, STM32_CEC_CR);
  putreg32(0, STM32_CEC_IER);
  putreg32(CEC_ISR_ALL, STM32_CEC_ISR);
  priv->txlen = 0;
  priv->rxlen = 0;
  spin_unlock_irqrestore(&priv->lock, flags);

  /* Release the line: back to a floating input */

  stm32_unconfiggpio(GPIO_CEC);
  return OK;
}

/****************************************************************************
 * Name: stm32_cec_setlogaddrs
 ****************************************************************************/

static int stm32_cec_setlogaddrs(FAR struct cec_lowerhalf_s *lower,
                                 uint16_t logaddrs)
{
  FAR struct stm32_cec_s *priv = (FAR struct stm32_cec_s *)lower;
  irqstate_t flags;

  if ((logaddrs & ~0x7fff) != 0)
    {
      return -EINVAL;
    }

  flags = spin_lock_irqsave(&priv->lock);
  priv->cfgr = (priv->cfgr & ~CEC_CFGR_OAR_MASK) | CEC_CFGR_OAR(logaddrs);
  stm32_cec_writecfgr(priv);
  spin_unlock_irqrestore(&priv->lock, flags);
  return OK;
}

/****************************************************************************
 * Name: stm32_cec_setmonitor
 ****************************************************************************/

static int stm32_cec_setmonitor(FAR struct cec_lowerhalf_s *lower,
                                bool enable)
{
  FAR struct stm32_cec_s *priv = (FAR struct stm32_cec_s *)lower;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->lock);
  if (enable)
    {
      priv->cfgr |= CEC_CFGR_LSTN;
    }
  else
    {
      priv->cfgr &= ~CEC_CFGR_LSTN;
    }

  stm32_cec_writecfgr(priv);
  spin_unlock_irqrestore(&priv->lock, flags);
  return OK;
}

/****************************************************************************
 * Name: stm32_cec_transmit
 ****************************************************************************/

static int stm32_cec_transmit(FAR struct cec_lowerhalf_s *lower,
                              FAR const uint8_t *msg, size_t len)
{
  FAR struct stm32_cec_s *priv = (FAR struct stm32_cec_s *)lower;
  irqstate_t flags;
  int ret = OK;

  if (len == 0 || len > CEC_MAX_MSG_SIZE)
    {
      return -EINVAL;
    }

  flags = spin_lock_irqsave(&priv->lock);
  if (priv->txlen > 0 || (getreg32(STM32_CEC_CR) & CEC_CR_TXSOM) != 0)
    {
      ret = -EBUSY;
    }
  else
    {
      memcpy(priv->txbuf, msg, len);
      priv->txlen = len;
      priv->txpos = 1;

      /* A header-only (polling) frame needs TXEOM before TXSOM */

      if (len == 1)
        {
          modifyreg32(STM32_CEC_CR, 0, CEC_CR_TXEOM);
        }

      putreg32(msg[0], STM32_CEC_TXDR);
      modifyreg32(STM32_CEC_CR, 0, CEC_CR_TXSOM);
    }

  spin_unlock_irqrestore(&priv->lock, flags);
  return ret;
}

/****************************************************************************
 * Public Functions
 ****************************************************************************/

/****************************************************************************
 * Name: stm32_cec_initialize
 ****************************************************************************/

FAR struct cec_lowerhalf_s *stm32_cec_initialize(void)
{
  FAR struct stm32_cec_s *priv = &g_stm32_cec;
  int ret;

  /* Keep the peripheral disabled until the device is opened */

  putreg32(0, STM32_CEC_CR);
  putreg32(0, STM32_CEC_IER);

  ret = irq_attach(STM32_IRQ_CEC, stm32_cec_interrupt, priv);
  if (ret < 0)
    {
      return NULL;
    }

  return &priv->lower;
}
