/****************************************************************************
 * arch/arm/src/stm32h5/stm32_ucpd.c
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

/* UCPD1 as a Type-C port and USB PD PHY (lower half of
 * drivers/usbmisc/typec_upper.c).
 *
 * The CC terminations follow the role set by the application (sink by
 * default).  Attach, detach and orientation come from the debounced
 * TYPEC_VSTATE levels; on attach the PD receiver is enabled on the active
 * CC line.  Messages are moved byte by byte on TXIS/RXNE.  The UCPD checks
 * and appends the CRC but does not answer messages: this driver sends the
 * GoodCRC of every received SOP message from the interrupt handler.
 */

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>

#include <assert.h>
#include <debug.h>
#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include <nuttx/arch.h>
#include <nuttx/irq.h>
#include <nuttx/spinlock.h>
#include <nuttx/usb/typec.h>
#include <arch/board/board.h>

#include "arm_internal.h"
#include "chip.h"
#include "stm32_gpio.h"
#include "stm32_ucpd.h"
#include "hardware/stm32_pwr.h"
#include "hardware/stm32_rcc.h"

#ifdef CONFIG_STM32_UCPD1

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/* The UCPD kernel clock is hsi_ck / 4 (RM0481, RCC clock tree).  The ST
 * HAL settings below are for an 8 MHz ucpd_clk (6 to 12 MHz recommended):
 * half-bit clock 8 MHz / 14 = 571 kHz (286 kbit/s; PD: 270 to 330),
 * transition window 8 half-bits (14 us; 12 to 20) and inter-frame gap
 * divider 17 (more than 25 us).
 */

#ifdef STM32_HSI_FREQUENCY
#  define UCPD_HSI_FREQUENCY  STM32_HSI_FREQUENCY
#else
#  define UCPD_HSI_FREQUENCY  32000000   /* Reset value of HSIDIV */
#endif

#define UCPD_KER_FREQUENCY    (UCPD_HSI_FREQUENCY / 4)

/* The CC pins are fixed (PB13 and PB14 on the STM32H53x) */

#ifndef GPIO_UCPD1_CC1
#  define GPIO_UCPD1_CC1      GPIO_UCPD1_CC1_0
#endif

#ifndef GPIO_UCPD1_CC2
#  define GPIO_UCPD1_CC2      GPIO_UCPD1_CC2_0
#endif

#if UCPD_KER_FREQUENCY == 16000000
#  define UCPD_PSC            UCPD_CFG1_PSCUCPDCLK_DIV2
#elif UCPD_KER_FREQUENCY == 8000000
#  define UCPD_PSC            UCPD_CFG1_PSCUCPDCLK_DIV1
#else
#  error "UCPD1 needs hsi_ck at 64 or 32 MHz"
#endif

#define UCPD_CFG1_VALUE       (UCPD_PSC | UCPD_CFG1_HBITCLKDIV(14 - 1) | \
                               UCPD_CFG1_TRANSWIN(8 - 1) | \
                               UCPD_CFG1_IFRGAP(17 - 1) | \
                               UCPD_CFG1_RXORDSETEN_SOP | \
                               UCPD_CFG1_RXORDSETEN_SOP1 | \
                               UCPD_CFG1_RXORDSETEN_SOP2 | \
                               UCPD_CFG1_RXORDSETEN_HRST | \
                               UCPD_CFG1_RXORDSETEN_CRST)

#define UCPD_INT_TXEND        (UCPD_INT_TXMSGSENT | UCPD_INT_TXMSGDISC | \
                               UCPD_INT_TXMSGABT)
#define UCPD_INT_HRSTEND      (UCPD_INT_HRSTSENT | UCPD_INT_HRSTDISC)
#define UCPD_INT_TYPECEVT     (UCPD_INT_TYPECEVT1 | UCPD_INT_TYPECEVT2)

/* Enabled interrupts; TXIS only while a message is sent */

#define UCPD_IMR_DEFAULT      (UCPD_INT_TXEND | UCPD_INT_HRSTEND | \
                               UCPD_INT_TXUND | UCPD_INT_RXNE | \
                               UCPD_INT_RXORDDET | UCPD_INT_RXHRSTDET | \
                               UCPD_INT_RXOVR | UCPD_INT_RXMSGEND | \
                               UCPD_INT_TYPECEVT)

/* All the flags of ICR */

#define UCPD_ICR_ALL          (UCPD_INT_TXEND | UCPD_INT_HRSTEND | \
                               UCPD_INT_TXUND | UCPD_INT_RXORDDET | \
                               UCPD_INT_RXHRSTDET | UCPD_INT_RXOVR | \
                               UCPD_INT_RXMSGEND | UCPD_INT_TYPECEVT | \
                               UCPD_INT_FRSEVT)

/* Bits of CR that the driver owns in a role */

#define UCPD_CR_ROLEMASK      (UCPD_CR_ANAMODE | UCPD_CR_ANASUBMODE_MASK | \
                               UCPD_CR_CCENABLE_MASK | UCPD_CR_PHYRXEN | \
                               UCPD_CR_PHYCCSEL | UCPD_CR_CC1TCDIS | \
                               UCPD_CR_CC2TCDIS)

/* PD message header */

#define PD_HDR_TYPE_MASK      0x001f        /* Message type */
#define PD_HDR_DATAROLE       (1 << 5)      /* DFP (SOP only) */
#define PD_HDR_REV_MASK       (3 << 6)      /* Specification revision */
#define PD_HDR_POWERROLE      (1 << 8)      /* Source (SOP only) */
#define PD_HDR_ID_MASK        (7 << 9)      /* MessageID */
#define PD_HDR_NDO_MASK       (7 << 12)     /* Number of data objects */
#define PD_HDR_EXTENDED       (1 << 15)     /* Extended message */

#define PD_CTRL_GOODCRC       0x01

/* No transmission result to report */

#define UCPD_TX_NONE          1

/****************************************************************************
 * Private Types
 ****************************************************************************/

struct stm32_ucpd_s
{
  struct typec_lowerhalf_s lower;     /* Must be first */
  spinlock_t lock;                    /* Protects registers and state */

  /* Port */

  uint8_t role;                       /* TYPEC_ROLE_* */
  uint8_t rp;                         /* TYPEC_RP_* advertised (source) */
  uint8_t cc1;                        /* TYPEC_CC_* */
  uint8_t cc2;                        /* TYPEC_CC_* */
  uint8_t partnerrp;                  /* TYPEC_RP_* seen (sink) */
  uint8_t polarity;                   /* TYPEC_POLARITY_* */
  bool attached;

  /* Reception */

  bool rxerr;                         /* Current message is bad */
  uint8_t rxsop;                      /* TYPEC_SOP* of the message */
  uint8_t rxlen;                      /* Bytes received */
  uint8_t rxbuf[TYPEC_PD_MAXLEN];

  /* Transmission */

  bool txbusy;                        /* A message is being sent */
  bool txuser;                        /* ... for the upper half */
  bool txpend;                        /* User message waits for a GoodCRC */
  bool txhrst;                        /* A Hard Reset is being sent */
  uint8_t txuserlen;                  /* Pending user message */
  uint32_t txordset;
  uint32_t txmode;
  uint8_t txlen;                      /* Bytes to send */
  uint8_t txpos;                      /* Bytes written to TXDR */
  FAR const uint8_t *txptr;           /* txbuf or goodcrc */
  uint8_t txbuf[TYPEC_PD_MAXLEN];
  uint8_t goodcrc[2];
};

/****************************************************************************
 * Private Function Prototypes
 ****************************************************************************/

static int ucpd_setrole(FAR struct typec_lowerhalf_s *lower,
                        FAR const struct typec_role_s *role);
static int ucpd_getstatus(FAR struct typec_lowerhalf_s *lower,
                          FAR struct typec_status_s *status);
static int ucpd_send(FAR struct typec_lowerhalf_s *lower,
                     FAR const struct typec_pdmsg_s *msg);
static int ucpd_hardreset(FAR struct typec_lowerhalf_s *lower);
static void ucpd_cancel(FAR struct typec_lowerhalf_s *lower);

/****************************************************************************
 * Private Data
 ****************************************************************************/

static const struct typec_ops_s g_ucpd_ops =
{
  ucpd_setrole,     /* setrole */
  ucpd_getstatus,   /* getstatus */
  ucpd_send,        /* send */
  ucpd_hardreset,   /* hardreset */
  ucpd_cancel,      /* cancel */
};

static struct stm32_ucpd_s g_ucpd1 =
{
  .lower =
    {
      .ops = &g_ucpd_ops,
    },
  .lock = SP_UNLOCKED,
};

/****************************************************************************
 * Private Functions
 ****************************************************************************/

/****************************************************************************
 * Name: ucpd_modifycr
 *
 * Description:
 *   Read-modify-write CR without writing back TXSEND or TXHRST, which
 *   would start a new transmission.
 *
 ****************************************************************************/

static void ucpd_modifycr(uint32_t clearbits, uint32_t setbits)
{
  uint32_t regval;

  regval  = getreg32(STM32_UCPD1_CR);
  regval &= ~(clearbits | UCPD_CR_TXSEND | UCPD_CR_TXHRST);
  regval |= setbits;
  putreg32(regval, STM32_UCPD1_CR);
}

/****************************************************************************
 * Name: ucpd_trim
 *
 * Description:
 *   Software trimming of the Rd and Rp devices (RM0481 62.5.5): the Rd and
 *   3.0 A values at initialization, the 1.5 A or 3.0 A values each time
 *   that Rp is selected.
 *
 ****************************************************************************/

static void ucpd_trim(bool init, uint8_t rp)
{
  uint32_t trim = getreg32(STM32_UCPD_TRIM_3A0RD);
  uint32_t regval;
  uint32_t rp1;
  uint32_t rp2;

  if (rp == TYPEC_RP_1A5)
    {
      uint32_t trim1a5 = getreg32(STM32_UCPD_TRIM_1A5);

      rp1 = trim1a5 & 0xf;
      rp2 = (trim1a5 >> 16) & 0xf;
    }
  else
    {
      rp1 = (trim >> 4) & 0xf;
      rp2 = (trim >> 12) & 0xf;
    }

  regval = init ? 0 : getreg32(STM32_UCPD1_CFG3);
  regval &= ~(UCPD_CFG3_TRIMCC1RP_MASK | UCPD_CFG3_TRIMCC2RP_MASK);
  regval |= (rp1 << UCPD_CFG3_TRIMCC1RP_SHIFT) |
            (rp2 << UCPD_CFG3_TRIMCC2RP_SHIFT);

  if (init)
    {
      regval |= ((trim & 0xf) << UCPD_CFG3_TRIMCC1RD_SHIFT) |
                (((trim >> 8) & 0xf) << UCPD_CFG3_TRIMCC2RD_SHIFT);
    }

  putreg32(regval, STM32_UCPD1_CFG3);
}

/****************************************************************************
 * Name: ucpd_txabort
 *
 * Description:
 *   Forget the transmission in progress.  Returns the result to report to
 *   the upper half, or UCPD_TX_NONE.  Called with the lock held.
 *
 ****************************************************************************/

static int ucpd_txabort(FAR struct stm32_ucpd_s *priv, int result)
{
  bool report = priv->txuser || priv->txpend || priv->txhrst;

  modifyreg32(STM32_UCPD1_IMR, UCPD_INT_TXIS, 0);
  priv->txbusy = false;
  priv->txuser = false;
  priv->txpend = false;
  priv->txhrst = false;

  return report ? result : UCPD_TX_NONE;
}

/****************************************************************************
 * Name: ucpd_starttx
 *
 * Description:
 *   Start sending a message.  Called with the lock held.
 *
 ****************************************************************************/

static void ucpd_starttx(FAR struct stm32_ucpd_s *priv, uint32_t ordset,
                         uint32_t txmode, FAR const uint8_t *buf,
                         uint8_t len)
{
  priv->txptr  = buf;
  priv->txlen  = len;
  priv->txpos  = 0;
  priv->txbusy = true;

  putreg32(ordset, STM32_UCPD1_TXORDSET);
  putreg32(len, STM32_UCPD1_TXPAYSZ);

  if (len > 0)
    {
      modifyreg32(STM32_UCPD1_IMR, 0, UCPD_INT_TXIS);
    }

  ucpd_modifycr(UCPD_CR_TXMODE_MASK, txmode | UCPD_CR_TXSEND);
}

/****************************************************************************
 * Name: ucpd_goodcrc
 *
 * Description:
 *   Answer a received SOP message with a GoodCRC.  Called from the
 *   interrupt handler with the lock held.
 *
 ****************************************************************************/

static void ucpd_goodcrc(FAR struct stm32_ucpd_s *priv)
{
  uint16_t rxhdr = priv->rxbuf[0] | (priv->rxbuf[1] << 8);
  uint16_t hdr;

  if (priv->rxsop != TYPEC_SOP)
    {
      return;
    }

  /* A GoodCRC is not answered */

  if ((rxhdr & (PD_HDR_EXTENDED | PD_HDR_NDO_MASK)) == 0 &&
      (rxhdr & PD_HDR_TYPE_MASK) == PD_CTRL_GOODCRC)
    {
      return;
    }

  /* The line is half duplex: nothing can be in flight here, except a
   * message that the PHY is about to discard.  The partner retries.
   */

  if (priv->txbusy)
    {
      return;
    }

  hdr = PD_CTRL_GOODCRC | (rxhdr & (PD_HDR_REV_MASK | PD_HDR_ID_MASK));
  if (priv->role == TYPEC_ROLE_SOURCE)
    {
      hdr |= PD_HDR_DATAROLE | PD_HDR_POWERROLE;
    }

  priv->goodcrc[0] = hdr & 0xff;
  priv->goodcrc[1] = hdr >> 8;
  ucpd_starttx(priv, UCPD_ORDSET_SOP, UCPD_CR_TXMODE_NORMAL,
               priv->goodcrc, 2);
}

/****************************************************************************
 * Name: ucpd_update
 *
 * Description:
 *   Read the CC line levels and update the attach state.  On attach the PD
 *   receiver is enabled on the active line, on detach it is disabled.
 *   Returns true if the port state changed.  Called with the lock held.
 *
 ****************************************************************************/

static bool ucpd_update(FAR struct stm32_ucpd_s *priv, FAR int *txres)
{
  uint32_t sr = getreg32(STM32_UCPD1_SR);
  uint8_t v1 = (sr & UCPD_SR_VSTATECC1_MASK) >> UCPD_SR_VSTATECC1_SHIFT;
  uint8_t v2 = (sr & UCPD_SR_VSTATECC2_MASK) >> UCPD_SR_VSTATECC2_SHIFT;
  uint8_t cc1 = TYPEC_CC_OPEN;
  uint8_t cc2 = TYPEC_CC_OPEN;
  uint8_t polarity = TYPEC_POLARITY_NONE;
  uint8_t partnerrp = TYPEC_RP_NONE;
  bool attached = false;
  bool changed;

  if (priv->role == TYPEC_ROLE_SINK)
    {
      /* vRd-USB, vRd-1.5 and vRd-3.0 map to TYPEC_RP_* 1 to 3 */

      if (v1 != UCPD_VSTATE_SNK_VRA)
        {
          cc1 = TYPEC_CC_RP_DEFAULT + v1 - UCPD_VSTATE_SNK_VRDUSB;
        }

      if (v2 != UCPD_VSTATE_SNK_VRA)
        {
          cc2 = TYPEC_CC_RP_DEFAULT + v2 - UCPD_VSTATE_SNK_VRDUSB;
        }

      if (v1 != 0 || v2 != 0)
        {
          attached  = true;
          polarity  = v1 >= v2 ? TYPEC_POLARITY_CC1 : TYPEC_POLARITY_CC2;
          partnerrp = v1 >= v2 ? v1 : v2;
        }
    }
  else if (priv->role == TYPEC_ROLE_SOURCE)
    {
      cc1 = v1 == UCPD_VSTATE_SRC_VRA ? TYPEC_CC_RA :
            v1 == UCPD_VSTATE_SRC_VRD ? TYPEC_CC_RD : TYPEC_CC_OPEN;
      cc2 = v2 == UCPD_VSTATE_SRC_VRA ? TYPEC_CC_RA :
            v2 == UCPD_VSTATE_SRC_VRD ? TYPEC_CC_RD : TYPEC_CC_OPEN;

      if (cc1 == TYPEC_CC_RD || cc2 == TYPEC_CC_RD)
        {
          attached = true;
          polarity = cc1 == TYPEC_CC_RD ? TYPEC_POLARITY_CC1 :
                                          TYPEC_POLARITY_CC2;
        }
    }

  changed = cc1 != priv->cc1 || cc2 != priv->cc2 ||
            partnerrp != priv->partnerrp;

  if (attached != priv->attached || polarity != priv->polarity)
    {
      if (attached)
        {
          ucpd_modifycr(UCPD_CR_PHYCCSEL,
                        UCPD_CR_PHYRXEN |
                        (polarity == TYPEC_POLARITY_CC2 ?
                         UCPD_CR_PHYCCSEL : 0));
        }
      else
        {
          ucpd_modifycr(UCPD_CR_PHYRXEN | UCPD_CR_PHYCCSEL, 0);
          *txres = ucpd_txabort(priv, -ENOTCONN);
        }

      priv->rxlen = 0;
      changed = true;
    }

  priv->cc1       = cc1;
  priv->cc2       = cc2;
  priv->partnerrp = partnerrp;
  priv->polarity  = polarity;
  priv->attached  = attached;
  return changed;
}

/****************************************************************************
 * Name: ucpd_interrupt
 ****************************************************************************/

static int ucpd_interrupt(int irq, FAR void *context, FAR void *arg)
{
  FAR struct stm32_ucpd_s *priv = arg;
  struct typec_pdmsg_s msg[2];
  irqstate_t flags;
  bool changed = false;
  int txres = UCPD_TX_NONE;
  int nmsg = 0;
  uint32_t sr;
  uint32_t pending;
  int i;

  flags = spin_lock_irqsave(&priv->lock);

  sr      = getreg32(STM32_UCPD1_SR);
  pending = sr & getreg32(STM32_UCPD1_IMR);

  /* End of a transmission, first: it frees the PHY for a GoodCRC */

  if ((pending & UCPD_INT_TXEND) != 0)
    {
      putreg32(pending & UCPD_INT_TXEND, STM32_UCPD1_ICR);

      if (priv->txuser)
        {
          txres = (pending & UCPD_INT_TXMSGSENT) != 0 ? OK :
                  (pending & UCPD_INT_TXMSGDISC) != 0 ? -EAGAIN : -EIO;
        }

      modifyreg32(STM32_UCPD1_IMR, UCPD_INT_TXIS, 0);
      priv->txbusy = false;
      priv->txuser = false;

      /* A user message that came during a GoodCRC goes now */

      if (priv->txpend)
        {
          priv->txpend = false;
          priv->txuser = true;
          ucpd_starttx(priv, priv->txordset, priv->txmode, priv->txbuf,
                       priv->txuserlen);
        }
    }

  if ((pending & UCPD_INT_HRSTEND) != 0)
    {
      putreg32(pending & UCPD_INT_HRSTEND, STM32_UCPD1_ICR);

      if (priv->txhrst)
        {
          txres = (pending & UCPD_INT_HRSTSENT) != 0 ? OK : -EAGAIN;
          priv->txhrst = false;
        }
    }

  if ((pending & UCPD_INT_TXUND) != 0)
    {
      putreg32(UCPD_INT_TXUND, STM32_UCPD1_ICR);
    }

  /* Reception: ordered set, data bytes, end of message */

  if ((pending & UCPD_INT_RXORDDET) != 0)
    {
      uint32_t ordset = getreg32(STM32_UCPD1_RXORDSET) & UCPD_RXORDSET_MASK;

      putreg32(UCPD_INT_RXORDDET, STM32_UCPD1_ICR);

      priv->rxlen = 0;
      priv->rxerr = false;

      switch (ordset)
        {
          case UCPD_RXORDSET_SOP:
            priv->rxsop = TYPEC_SOP;
            break;

          case UCPD_RXORDSET_SOP1:
            priv->rxsop = TYPEC_SOP1;
            break;

          case UCPD_RXORDSET_SOP2:
            priv->rxsop = TYPEC_SOP2;
            break;

          case UCPD_RXORDSET_SOP1DBG:
            priv->rxsop = TYPEC_SOP1_DEBUG;
            break;

          case UCPD_RXORDSET_SOP2DBG:
            priv->rxsop = TYPEC_SOP2_DEBUG;
            break;

          case UCPD_RXORDSET_CABLERST:
            msg[nmsg].sop = TYPEC_SOP_CABLE_RESET;
            msg[nmsg].len = 0;
            nmsg++;

            /* Fall through */

          default:
            priv->rxerr = true;
            break;
        }
    }

  while ((getreg32(STM32_UCPD1_SR) & UCPD_INT_RXNE) != 0)
    {
      uint8_t data = getreg32(STM32_UCPD1_RXDR) & 0xff;

      if (priv->rxlen < TYPEC_PD_MAXLEN)
        {
          priv->rxbuf[priv->rxlen++] = data;
        }
      else
        {
          priv->rxerr = true;
        }
    }

  if ((pending & UCPD_INT_RXOVR) != 0)
    {
      putreg32(UCPD_INT_RXOVR, STM32_UCPD1_ICR);
      priv->rxerr = true;
    }

  if ((pending & UCPD_INT_RXMSGEND) != 0)
    {
      putreg32(UCPD_INT_RXMSGEND, STM32_UCPD1_ICR);

      if ((sr & UCPD_SR_RXERR) == 0 && !priv->rxerr && priv->rxlen >= 2)
        {
          ucpd_goodcrc(priv);

          msg[nmsg].sop = priv->rxsop;
          msg[nmsg].len = priv->rxlen;
          memcpy(msg[nmsg].data, priv->rxbuf, priv->rxlen);
          nmsg++;
        }

      priv->rxlen = 0;
      priv->rxerr = true;
    }

  if ((pending & UCPD_INT_RXHRSTDET) != 0)
    {
      putreg32(UCPD_INT_RXHRSTDET, STM32_UCPD1_ICR);

      txres = ucpd_txabort(priv, -ECONNRESET);

      if (nmsg < 2)
        {
          msg[nmsg].sop = TYPEC_SOP_HARD_RESET;
          msg[nmsg].len = 0;
          nmsg++;
        }
    }

  /* Next byte of the message being sent */

  if ((pending & UCPD_INT_TXIS) != 0)
    {
      if (priv->txpos < priv->txlen)
        {
          putreg32(priv->txptr[priv->txpos++], STM32_UCPD1_TXDR);
        }

      if (priv->txpos >= priv->txlen)
        {
          modifyreg32(STM32_UCPD1_IMR, UCPD_INT_TXIS, 0);
        }
    }

  /* CC line level change */

  if ((pending & UCPD_INT_TYPECEVT) != 0)
    {
      putreg32(pending & UCPD_INT_TYPECEVT, STM32_UCPD1_ICR);
      changed = ucpd_update(priv, &txres);
    }

  spin_unlock_irqrestore(&priv->lock, flags);

  for (i = 0; i < nmsg; i++)
    {
      typec_rxmsg(&priv->lower, &msg[i]);
    }

  if (txres != UCPD_TX_NONE)
    {
      typec_txdone(&priv->lower, txres);
    }

  if (changed)
    {
      typec_portchanged(&priv->lower);
    }

  return OK;
}

/****************************************************************************
 * Name: ucpd_setrole
 ****************************************************************************/

static int ucpd_setrole(FAR struct typec_lowerhalf_s *lower,
                        FAR const struct typec_role_s *role)
{
  FAR struct stm32_ucpd_s *priv = (FAR struct stm32_ucpd_s *)lower;
  irqstate_t flags;
  uint32_t setbits;
  int txres = UCPD_TX_NONE;
  uint8_t rp = TYPEC_RP_NONE;

  switch (role->role)
    {
      case TYPEC_ROLE_NONE:
        setbits = UCPD_CR_CCENABLE_NONE | UCPD_CR_CC1TCDIS |
                  UCPD_CR_CC2TCDIS;
        break;

      case TYPEC_ROLE_SINK:
        setbits = UCPD_CR_ANAMODE | UCPD_CR_CCENABLE_BOTH;
        break;

      case TYPEC_ROLE_SOURCE:
        rp = role->rp == TYPEC_RP_NONE ? TYPEC_RP_DEFAULT : role->rp;
        setbits = (rp << UCPD_CR_ANASUBMODE_SHIFT) | UCPD_CR_CCENABLE_BOTH;
        break;

      default:
        return -EINVAL;
    }

  flags = spin_lock_irqsave(&priv->lock);

  if (rp != TYPEC_RP_NONE)
    {
      ucpd_trim(false, rp);
    }

  /* Start again unattached in the new role */

  ucpd_modifycr(UCPD_CR_ROLEMASK, setbits);
  txres = ucpd_txabort(priv, -ENOTCONN);

  priv->role     = role->role;
  priv->rp       = rp;
  priv->attached = false;
  priv->polarity = TYPEC_POLARITY_NONE;
  priv->rxlen    = 0;
  ucpd_update(priv, &txres);

  spin_unlock_irqrestore(&priv->lock, flags);

  if (txres != UCPD_TX_NONE)
    {
      typec_txdone(lower, txres);
    }

  typec_portchanged(lower);
  return OK;
}

/****************************************************************************
 * Name: ucpd_getstatus
 ****************************************************************************/

static int ucpd_getstatus(FAR struct typec_lowerhalf_s *lower,
                          FAR struct typec_status_s *status)
{
  FAR struct stm32_ucpd_s *priv = (FAR struct stm32_ucpd_s *)lower;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->lock);
  status->role     = priv->role;
  status->attached = priv->attached;
  status->polarity = priv->polarity;
  status->cc1      = priv->cc1;
  status->cc2      = priv->cc2;
  status->rp       = priv->role == TYPEC_ROLE_SOURCE ? priv->rp :
                                                       priv->partnerrp;
  spin_unlock_irqrestore(&priv->lock, flags);

  return OK;
}

/****************************************************************************
 * Name: ucpd_send
 ****************************************************************************/

static int ucpd_send(FAR struct typec_lowerhalf_s *lower,
                     FAR const struct typec_pdmsg_s *msg)
{
  FAR struct stm32_ucpd_s *priv = (FAR struct stm32_ucpd_s *)lower;
  uint32_t txmode = UCPD_CR_TXMODE_NORMAL;
  uint32_t ordset;
  irqstate_t flags;
  int ret = OK;

  switch (msg->sop)
    {
      case TYPEC_SOP:
        ordset = UCPD_ORDSET_SOP;
        break;

      case TYPEC_SOP1:
        ordset = UCPD_ORDSET_SOP1;
        break;

      case TYPEC_SOP2:
        ordset = UCPD_ORDSET_SOP2;
        break;

      case TYPEC_SOP1_DEBUG:
        ordset = UCPD_ORDSET_SOP1DBG;
        break;

      case TYPEC_SOP2_DEBUG:
        ordset = UCPD_ORDSET_SOP2DBG;
        break;

      case TYPEC_SOP_CABLE_RESET:
        ordset = 0;
        txmode = UCPD_CR_TXMODE_CABLERST;
        break;

      default:
        return -EINVAL;
    }

  flags = spin_lock_irqsave(&priv->lock);

  if (!priv->attached)
    {
      ret = -ENOTCONN;
    }
  else if (priv->txuser || priv->txpend || priv->txhrst)
    {
      ret = -EBUSY;
    }
  else
    {
      uint8_t len = txmode == UCPD_CR_TXMODE_NORMAL ? msg->len : 0;

      memcpy(priv->txbuf, msg->data, len);

      if (priv->txbusy)
        {
          /* A GoodCRC is being sent: start when it ends */

          priv->txordset  = ordset;
          priv->txmode    = txmode;
          priv->txuserlen = len;
          priv->txpend    = true;
        }
      else
        {
          priv->txuser = true;
          ucpd_starttx(priv, ordset, txmode, priv->txbuf, len);
        }
    }

  spin_unlock_irqrestore(&priv->lock, flags);
  return ret;
}

/****************************************************************************
 * Name: ucpd_hardreset
 ****************************************************************************/

static int ucpd_hardreset(FAR struct typec_lowerhalf_s *lower)
{
  FAR struct stm32_ucpd_s *priv = (FAR struct stm32_ucpd_s *)lower;
  irqstate_t flags;
  int ret = OK;

  flags = spin_lock_irqsave(&priv->lock);

  if (!priv->attached)
    {
      ret = -ENOTCONN;
    }
  else if (priv->txhrst)
    {
      ret = -EBUSY;
    }
  else
    {
      /* The Hard Reset truncates a message being sent, which then gets no
       * completion flag.
       */

      ucpd_txabort(priv, OK);
      priv->txhrst = true;
      ucpd_modifycr(0, UCPD_CR_TXHRST);
    }

  spin_unlock_irqrestore(&priv->lock, flags);
  return ret;
}

/****************************************************************************
 * Name: ucpd_cancel
 ****************************************************************************/

static void ucpd_cancel(FAR struct typec_lowerhalf_s *lower)
{
  FAR struct stm32_ucpd_s *priv = (FAR struct stm32_ucpd_s *)lower;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->lock);
  ucpd_txabort(priv, OK);
  spin_unlock_irqrestore(&priv->lock, flags);
}

/****************************************************************************
 * Public Functions
 ****************************************************************************/

/****************************************************************************
 * Name: stm32_ucpd_initialize
 ****************************************************************************/

FAR struct typec_lowerhalf_s *stm32_ucpd_initialize(void)
{
  FAR struct stm32_ucpd_s *priv = &g_ucpd1;
  irqstate_t flags;
  int txres = UCPD_TX_NONE;
  int timeout;
  int ret;

  /* The UCPD clock was enabled by stm32_rcc.c.  ucpd_ker_ck comes from
   * the HSI: make sure that it runs.
   */

  if ((getreg32(STM32_RCC_CR) & RCC_CR_HSIRDY) == 0)
    {
      modifyreg32(STM32_RCC_CR, 0, RCC_CR_HSION);
      for (timeout = 100000; timeout > 0; timeout--)
        {
          if ((getreg32(STM32_RCC_CR) & RCC_CR_HSIRDY) != 0)
            {
              break;
            }
        }

      if (timeout == 0)
        {
          uerr("ERROR: HSI not ready\n");
          return NULL;
        }
    }

  stm32_configgpio(GPIO_UCPD1_CC1);
  stm32_configgpio(GPIO_UCPD1_CC2);

  ret = irq_attach(STM32_IRQ_UCPD1, ucpd_interrupt, priv);
  if (ret < 0)
    {
      return NULL;
    }

  flags = spin_lock_irqsave(&priv->lock);

  /* CFG1 and CFG2 are written with UCPDEN = 0, CR and CFG3 with
   * UCPDEN = 1.
   */

  putreg32(0, STM32_UCPD1_CFG1);
  putreg32(UCPD_CFG2_RXAFILTEN, STM32_UCPD1_CFG2);
  putreg32(UCPD_CFG1_VALUE, STM32_UCPD1_CFG1);
  putreg32(UCPD_CFG1_VALUE | UCPD_CFG1_UCPDEN, STM32_UCPD1_CFG1);

  ucpd_trim(true, TYPEC_RP_3A0);

  /* Program Rd on both CC lines.  While UCPD_DBDIS = 0 the dead battery
   * Rd stays on the pins; setting UCPD_DBDIS hands them over to the
   * values just programmed (RM0481 62.4.6), so a source keeps seeing Rd.
   */

  putreg32(UCPD_CR_ANAMODE | UCPD_CR_CCENABLE_BOTH, STM32_UCPD1_CR);
  putreg32(UCPD_ICR_ALL, STM32_UCPD1_ICR);
  putreg32(UCPD_IMR_DEFAULT, STM32_UCPD1_IMR);

  modifyreg32(STM32_PWR_UCPDR, 0, PWR_UCPDR_UCPD_DBDIS);

  priv->role = TYPEC_ROLE_SINK;
  priv->rp   = TYPEC_RP_NONE;
  ucpd_update(priv, &txres);

  spin_unlock_irqrestore(&priv->lock, flags);

  up_enable_irq(STM32_IRQ_UCPD1);
  return &priv->lower;
}

#endif /* CONFIG_STM32_UCPD1 */
