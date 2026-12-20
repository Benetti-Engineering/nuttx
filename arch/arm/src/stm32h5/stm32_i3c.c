/****************************************************************************
 * arch/arm/src/stm32h5/stm32_i3c.c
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

/* I3C controller lower half for the STM32H5 I3C peripheral.
 *
 * Each framework request (CCC, private transfer, legacy I2C transfer, DAA)
 * becomes one frame: a list of control words fed to the C-FIFO, with the
 * data of the write messages fed to the TX-FIFO and the data of the read
 * messages taken from the RX-FIFO, byte by byte, from the interrupt
 * handler.  The task waits for the frame complete or error event.
 */

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>

#include <sys/types.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <errno.h>
#include <assert.h>

#include <nuttx/arch.h>
#include <nuttx/irq.h>
#include <nuttx/clock.h>
#include <nuttx/debug.h>
#include <nuttx/kmalloc.h>
#include <nuttx/mutex.h>
#include <nuttx/semaphore.h>
#include <nuttx/i2c/i2c_master.h>
#include <nuttx/i3c/master.h>

#include <arch/board/board.h>

#include "arm_internal.h"
#include "stm32_gpio.h"
#include "stm32_rcc.h"
#include "stm32_i3c.h"

#if defined(CONFIG_STM32_I3C1) || defined(CONFIG_STM32_I3C2)

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

#if defined(CONFIG_STM32_I3C1) && !defined(STM32_I3C1_FREQUENCY)
#  error STM32_I3C1_FREQUENCY (I3C1 kernel clock) must be defined in board.h
#endif

#if defined(CONFIG_STM32_I3C2) && !defined(STM32_I3C2_FREQUENCY)
#  error STM32_I3C2_FREQUENCY (I3C2 kernel clock) must be defined in board.h
#endif

#define I3C_TIMEOUT       MSEC2TICK(CONFIG_STM32_I3C_TIMEOUT)

/* I3C/I2C timing constants in units of 10 ps (MIPI I3C and I2C specs) */

#define I3C_T_UNIT        100000000000ull /* 1 s in 10 ps units */
#define I3C_TH_MIN        3200            /* SCL high min, 32 ns */
#define I3C_TH_OD_MAX     4100            /* SCL high max on mixed bus, 41 ns */
#define I3C_TL_OD_MIN     20000           /* Open-drain SCL low min, 200 ns */
#define I2C_TL_FMP_MIN    50000           /* I2C FM+ SCL low min, 500 ns */
#define I2C_TL_FM_MIN     130000          /* I2C FM SCL low min, 1300 ns */
#define I2C_FMP_PERIOD    250000          /* Below 400 kHz period: FM+ */
#define I3C_TCAS_MIN      3840            /* Clock after start min, 38.4 ns */
#define I3C_TRISE_OD      35000           /* Open-drain SDA rise, 350 ns */
#define I3C_T_1US         100000          /* 1 us */
#define I3C_SDA_HD_CLK    600             /* Add hold time below 6 ns clk */

#define DIV_ROUND(n, d)   (((n) + ((d) / 2)) / (d))

/* ENTDAA payload from each target: 48-bit PID, BCR and DCR */

#define I3C_DAA_PAYLOAD   8

/* Interrupt sources used by a frame */

#define I3C_IER_FRAME     (I3C_IER_FCIE | I3C_IER_ERRIE | I3C_IER_CFNFIE)

/****************************************************************************
 * Private Types
 ****************************************************************************/

/* One hardware message of a frame */

struct stm32_i3c_msg_s
{
  uint32_t cr;           /* Control word */
  FAR uint8_t *buf;      /* Data to send or receive */
  uint16_t len;          /* Requested data bytes */
  uint16_t xfer;         /* Data bytes moved */
};

/* Static configuration of one I3C peripheral */

struct stm32_i3c_config_s
{
  uint32_t base;         /* Peripheral base address */
  uint32_t clock;        /* Kernel clock (Hz) */
  uint32_t scl_pin;      /* SCL pin configuration */
  uint32_t sda_pin;      /* SDA pin configuration */
  uint32_t rst_reg;      /* RCC reset register */
  uint32_t rst_bit;      /* RCC reset bit */
  int ev_irq;            /* Event IRQ */
  int er_irq;            /* Error IRQ */
};

/* Driver state of one I3C peripheral */

struct stm32_i3c_priv_s
{
  struct i3c_master_controller ctrl;           /* Must be first */
  FAR const struct stm32_i3c_config_s *config;
  mutex_t lock;          /* Serializes frames */
  sem_t sem;             /* Frame end notification */
  bool initialized;      /* Registered with the framework */

  /* Frame state, shared with the interrupt handler */

  FAR struct stm32_i3c_msg_s *msgs;
  int nmsgs;             /* Number of messages */
  int cidx;              /* Next control word to write */
  int tidx;              /* Current write message */
  int ridx;              /* Current read message */
  bool daa;              /* Frame is an ENTDAA */

  /* Addresses to assign during ENTDAA */

  uint8_t daa_addr[I3C_BUS_MAX_DEVS];
  uint8_t daa_nfree;     /* Addresses available */
  uint8_t daa_count;     /* Addresses assigned */
  uint32_t ser;          /* SER on error */
  int result;            /* Frame result */
};

/****************************************************************************
 * Private Function Prototypes
 ****************************************************************************/

static int stm32_i3c_bus_init(FAR struct i3c_master_controller *master);
static void stm32_i3c_bus_cleanup(FAR struct i3c_master_controller *master);
static int stm32_i3c_do_daa(FAR struct i3c_master_controller *master);
static bool
stm32_i3c_supports_ccc_cmd(FAR struct i3c_master_controller *master,
                           FAR const struct i3c_ccc_cmd *cmd);
static int stm32_i3c_send_ccc_cmd(FAR struct i3c_master_controller *master,
                                  FAR struct i3c_ccc_cmd *cmd);
static int stm32_i3c_priv_xfers(FAR struct i3c_dev_desc *dev,
                                FAR struct i3c_priv_xfer *xfers,
                                int nxfers);
static int stm32_i3c_i2c_xfers(FAR struct i3c_master_controller *master,
                               FAR const struct i2c_msg_s *xfers,
                               int nxfers);

/****************************************************************************
 * Private Data
 ****************************************************************************/

static const struct i3c_master_controller_ops g_stm32_i3c_ops =
{
  .bus_init         = stm32_i3c_bus_init,
  .bus_cleanup      = stm32_i3c_bus_cleanup,
  .do_daa           = stm32_i3c_do_daa,
  .supports_ccc_cmd = stm32_i3c_supports_ccc_cmd,
  .send_ccc_cmd     = stm32_i3c_send_ccc_cmd,
  .priv_xfers       = stm32_i3c_priv_xfers,
  .i2c_xfers        = stm32_i3c_i2c_xfers,
};

#ifdef CONFIG_STM32_I3C1
static const struct stm32_i3c_config_s g_i3c1_config =
{
  .base    = STM32_I3C1_BASE,
  .clock   = STM32_I3C1_FREQUENCY,
  .scl_pin = GPIO_I3C1_SCL,
  .sda_pin = GPIO_I3C1_SDA,
  .rst_reg = STM32_RCC_APB1LRSTR,
  .rst_bit = RCC_APB1LRSTR_I3C1RST,
  .ev_irq  = STM32_IRQ_I3C1_EV,
  .er_irq  = STM32_IRQ_I3C1_ER,
};

static struct stm32_i3c_priv_s g_i3c1_priv =
{
  .config = &g_i3c1_config,
  .lock   = NXMUTEX_INITIALIZER,
  .sem    = SEM_INITIALIZER(0),
};
#endif

#ifdef CONFIG_STM32_I3C2
static const struct stm32_i3c_config_s g_i3c2_config =
{
  .base    = STM32_I3C2_BASE,
  .clock   = STM32_I3C2_FREQUENCY,
  .scl_pin = GPIO_I3C2_SCL,
  .sda_pin = GPIO_I3C2_SDA,
  .rst_reg = STM32_RCC_APB3RSTR,
  .rst_bit = RCC_APB3RSTR_I3C2RST,
  .ev_irq  = STM32_IRQ_I3C2_EV,
  .er_irq  = STM32_IRQ_I3C2_ER,
};

static struct stm32_i3c_priv_s g_i3c2_priv =
{
  .config = &g_i3c2_config,
  .lock   = NXMUTEX_INITIALIZER,
  .sem    = SEM_INITIALIZER(0),
};
#endif

/****************************************************************************
 * Private Functions
 ****************************************************************************/

static inline uint32_t stm32_i3c_getreg(FAR struct stm32_i3c_priv_s *priv,
                                        uint32_t offset)
{
  return getreg32(priv->config->base + offset);
}

static inline void stm32_i3c_putreg(FAR struct stm32_i3c_priv_s *priv,
                                    uint32_t offset, uint32_t value)
{
  putreg32(value, priv->config->base + offset);
}

static inline void stm32_i3c_modifyreg(FAR struct stm32_i3c_priv_s *priv,
                                       uint32_t offset, uint32_t clearbits,
                                       uint32_t setbits)
{
  modifyreg32(priv->config->base + offset, clearbits, setbits);
}

static inline FAR struct stm32_i3c_priv_s *
stm32_i3c_priv(FAR struct i3c_master_controller *master)
{
  return (FAR struct stm32_i3c_priv_s *)master;
}

/****************************************************************************
 * Name: stm32_i3c_timing
 *
 * Description:
 *   Compute TIMINGR0 and TIMINGR1 for the kernel clock, the push-pull SCL
 *   rate and, on a mixed bus, the legacy I2C SCL rate (i2c_rate != 0).
 *   Same rules as the ST I3C timing utility, all times in 10 ps units.
 *
 ****************************************************************************/

static int stm32_i3c_timing(uint32_t clock, uint32_t i3c_rate,
                            uint32_t i2c_rate, FAR uint32_t *timingr0,
                            FAR uint32_t *timingr1)
{
  uint32_t tclk;
  uint32_t tpp;
  uint32_t ti2c;
  uint32_t tmin;
  uint32_t sclh_i3c;
  uint32_t scll_pp;
  uint32_t scll_od;
  uint32_t sclh_i2c;
  uint32_t free;
  uint32_t aval;

  if (clock == 0 || i3c_rate == 0)
    {
      return -EINVAL;
    }

  tclk = (uint32_t)DIV_ROUND(I3C_T_UNIT, clock);
  tpp  = (uint32_t)DIV_ROUND(I3C_T_UNIT, i3c_rate);

  if (i2c_rate == 0)
    {
      /* Pure bus: 50 % duty cycle, SCL high at least 32 ns */

      sclh_i3c = DIV_ROUND(tpp / 2, tclk);
      if (sclh_i3c * tclk < I3C_TH_MIN)
        {
          sclh_i3c = (I3C_TH_MIN + tclk - 1) / tclk;
        }

      sclh_i3c--;

      /* Open-drain low: at least 200 ns and the SDA rise time */

      tmin = I3C_TL_OD_MIN > I3C_TRISE_OD ? I3C_TL_OD_MIN : I3C_TRISE_OD;
      scll_od = (tmin + tclk - 1) / tclk;
      sclh_i2c = 0;
      free = DIV_ROUND(I3C_TCAS_MIN + I3C_TRISE_OD, 2 * tclk) + 1;
    }
  else
    {
      /* Mixed bus: SCL high below 41 ns so that I2C spike filters ignore
       * the I3C clock.
       */

      sclh_i3c = I3C_TH_OD_MAX / tclk;
      if (sclh_i3c * tclk < I3C_TH_MIN)
        {
          return -EINVAL;
        }

      sclh_i3c--;

      /* Open-drain low and I2C high from the I2C period, 50 % duty
       * cycle, low at least the FM or FM+ minimum.
       */

      ti2c = (uint32_t)DIV_ROUND(I3C_T_UNIT, i2c_rate);
      tmin = ti2c < I2C_FMP_PERIOD ? I2C_TL_FMP_MIN : I2C_TL_FM_MIN;

      scll_od = DIV_ROUND(ti2c / 2, tclk);
      if (scll_od * tclk < tmin)
        {
          scll_od = (tmin + tclk - 1) / tclk;
        }

      if (scll_od * tclk >= ti2c)
        {
          return -EINVAL;
        }

      sclh_i2c = DIV_ROUND(ti2c - scll_od * tclk, tclk) - 1;
      free = DIV_ROUND(scll_od * tclk + I3C_TRISE_OD, 2 * tclk);
      scll_od--;
    }

  /* Push-pull low: rest of the I3C period */

  if ((sclh_i3c + 1) * tclk >= tpp)
    {
      return -EINVAL;
    }

  scll_pp = DIV_ROUND(tpp - (sclh_i3c + 1) * tclk, tclk);
  scll_pp = scll_pp > 0 ? scll_pp - 1 : 0;

  /* 1 us reference for the bus available and idle conditions */

  aval = DIV_ROUND(I3C_T_UNIT / 1000000, tclk) - 2;

  if (scll_pp > 0xff || sclh_i3c > 0xff || scll_od > 0xff ||
      sclh_i2c > 0xff || free > 0x7f || aval > 0xff)
    {
      return -ERANGE;
    }

  *timingr0 = I3C_TIMINGR0_SCLL_PP(scll_pp) |
              I3C_TIMINGR0_SCLH_I3C(sclh_i3c) |
              I3C_TIMINGR0_SCLL_OD(scll_od) |
              I3C_TIMINGR0_SCLH_I2C(sclh_i2c);

  *timingr1 = I3C_TIMINGR1_AVAL(aval) | I3C_TIMINGR1_FREE(free);
  if (tclk <= I3C_SDA_HD_CLK)
    {
      *timingr1 |= I3C_TIMINGR1_SDA_HD;
    }

  return OK;
}

/****************************************************************************
 * Name: stm32_i3c_flush
 *
 * Description:
 *   Flush all FIFOs.
 *
 ****************************************************************************/

static void stm32_i3c_flush(FAR struct stm32_i3c_priv_s *priv)
{
  stm32_i3c_modifyreg(priv, STM32_I3C_CFGR_OFFSET, 0,
                      I3C_CFGR_TXFLUSH | I3C_CFGR_RXFLUSH |
                      I3C_CFGR_CFLUSH | I3C_CFGR_SFLUSH);
}

/****************************************************************************
 * Name: stm32_i3c_next_msg
 *
 * Description:
 *   Return the index of the next write (read = false) or read message with
 *   data, starting at index start, or nmsgs if there is none.
 *
 ****************************************************************************/

static int stm32_i3c_next_msg(FAR struct stm32_i3c_priv_s *priv, int start,
                              bool read)
{
  FAR struct stm32_i3c_msg_s *msg;

  for (; start < priv->nmsgs; start++)
    {
      msg = &priv->msgs[start];
      if (msg->len > 0 && ((msg->cr & I3C_CR_RNW) != 0) == read)
        {
          break;
        }
    }

  return start;
}

/****************************************************************************
 * Name: stm32_i3c_frame_done
 *
 * Description:
 *   End of frame from the interrupt handler: mask the interrupts and wake
 *   up the waiting task.
 *
 ****************************************************************************/

static void stm32_i3c_frame_done(FAR struct stm32_i3c_priv_s *priv,
                                 int result)
{
  stm32_i3c_putreg(priv, STM32_I3C_IER_OFFSET, 0);
  priv->result = result;
  nxsem_post(&priv->sem);
}

/****************************************************************************
 * Name: stm32_i3c_daa_isr
 *
 * Description:
 *   A target sent its ENTDAA payload: give it the next free address.
 *
 ****************************************************************************/

static void stm32_i3c_daa_isr(FAR struct stm32_i3c_priv_s *priv)
{
  int i;

  /* Discard the PID, BCR and DCR: the framework reads them with CCCs */

  for (i = 0; i < I3C_DAA_PAYLOAD; i++)
    {
      stm32_i3c_getreg(priv, STM32_I3C_RDR_OFFSET);
    }

  if (priv->daa_count < priv->daa_nfree)
    {
      stm32_i3c_putreg(priv, STM32_I3C_TDR_OFFSET,
                       priv->daa_addr[priv->daa_count++]);
    }
  else
    {
      /* No address left: stop feeding, the frame ends in error */

      stm32_i3c_modifyreg(priv, STM32_I3C_IER_OFFSET, I3C_IER_TXFNFIE, 0);
      priv->result = -ENOSPC;
    }
}

/****************************************************************************
 * Name: stm32_i3c_tx_isr
 ****************************************************************************/

static void stm32_i3c_tx_isr(FAR struct stm32_i3c_priv_s *priv)
{
  FAR struct stm32_i3c_msg_s *msg;

  while (priv->tidx < priv->nmsgs &&
         (stm32_i3c_getreg(priv, STM32_I3C_EVR_OFFSET) &
          I3C_EVR_TXFNFF) != 0)
    {
      msg = &priv->msgs[priv->tidx];
      stm32_i3c_putreg(priv, STM32_I3C_TDR_OFFSET, msg->buf[msg->xfer++]);
      if (msg->xfer >= msg->len)
        {
          priv->tidx = stm32_i3c_next_msg(priv, priv->tidx + 1, false);
        }
    }

  if (priv->tidx >= priv->nmsgs)
    {
      stm32_i3c_modifyreg(priv, STM32_I3C_IER_OFFSET, I3C_IER_TXFNFIE, 0);
    }
}

/****************************************************************************
 * Name: stm32_i3c_rx_isr
 ****************************************************************************/

static void stm32_i3c_rx_isr(FAR struct stm32_i3c_priv_s *priv)
{
  FAR struct stm32_i3c_msg_s *msg;
  uint32_t evr;
  uint8_t data;

  while (((evr = stm32_i3c_getreg(priv, STM32_I3C_EVR_OFFSET)) &
          I3C_EVR_RXFNEF) != 0)
    {
      data = (uint8_t)stm32_i3c_getreg(priv, STM32_I3C_RDR_OFFSET);
      if (priv->ridx >= priv->nmsgs)
        {
          continue;
        }

      msg = &priv->msgs[priv->ridx];
      msg->buf[msg->xfer++] = data;

      /* RXLASTF marks the last byte of a read message, also when the
       * target ended the read early.
       */

      if (msg->xfer >= msg->len || (evr & I3C_EVR_RXLASTF) != 0)
        {
          priv->ridx = stm32_i3c_next_msg(priv, priv->ridx + 1, true);
        }
    }
}

/****************************************************************************
 * Name: stm32_i3c_isr
 ****************************************************************************/

static int stm32_i3c_isr(int irq, FAR void *context, FAR void *arg)
{
  FAR struct stm32_i3c_priv_s *priv = arg;
  uint32_t status;

  status = stm32_i3c_getreg(priv, STM32_I3C_EVR_OFFSET) &
           stm32_i3c_getreg(priv, STM32_I3C_IER_OFFSET);

  if ((status & I3C_EVR_ERRF) != 0)
    {
      priv->ser = stm32_i3c_getreg(priv, STM32_I3C_SER_OFFSET);
      stm32_i3c_putreg(priv, STM32_I3C_CEVR_OFFSET,
                       I3C_CEVR_CERRF | I3C_CEVR_CFCF);
      stm32_i3c_flush(priv);
      stm32_i3c_frame_done(priv, -EIO);
      return OK;
    }

  if ((status & I3C_EVR_CFNFF) != 0 && priv->cidx < priv->nmsgs)
    {
      stm32_i3c_putreg(priv, STM32_I3C_CR_OFFSET,
                       priv->msgs[priv->cidx++].cr);
      if (priv->cidx >= priv->nmsgs)
        {
          stm32_i3c_modifyreg(priv, STM32_I3C_IER_OFFSET,
                              I3C_IER_CFNFIE, 0);
        }
    }

  if ((status & I3C_EVR_TXFNFF) != 0)
    {
      if (priv->daa)
        {
          stm32_i3c_daa_isr(priv);
        }
      else
        {
          stm32_i3c_tx_isr(priv);
        }
    }

  if ((status & I3C_EVR_RXFNEF) != 0)
    {
      stm32_i3c_rx_isr(priv);
    }

  if ((status & I3C_EVR_FCF) != 0)
    {
      stm32_i3c_putreg(priv, STM32_I3C_CEVR_OFFSET, I3C_CEVR_CFCF);

      /* Drain the bytes that arrived with the end of the frame */

      stm32_i3c_rx_isr(priv);
      stm32_i3c_frame_done(priv, priv->result);
    }

  return OK;
}

/****************************************************************************
 * Name: stm32_i3c_xfer
 *
 * Description:
 *   Run one frame and wait for its end.
 *
 * Returned Value:
 *   OK on success; -EIO on a bus error (priv->ser holds SER), -ETIMEDOUT
 *   if the frame did not end, or another negated errno value.
 *
 ****************************************************************************/

static int stm32_i3c_xfer(FAR struct stm32_i3c_priv_s *priv,
                          FAR struct stm32_i3c_msg_s *msgs, int nmsgs,
                          bool daa)
{
  irqstate_t flags;
  uint32_t ier;
  int ret;

  if (nmsgs <= 0)
    {
      return -EINVAL;
    }

  priv->msgs      = msgs;
  priv->nmsgs     = nmsgs;
  priv->cidx      = 0;
  priv->tidx      = stm32_i3c_next_msg(priv, 0, false);
  priv->ridx      = stm32_i3c_next_msg(priv, 0, true);
  priv->daa       = daa;
  priv->daa_count = 0;
  priv->ser       = 0;
  priv->result    = OK;

  ier = I3C_IER_FRAME;
  if (daa || priv->tidx < nmsgs)
    {
      ier |= I3C_IER_TXFNFIE;
    }

  if (!daa && priv->ridx < nmsgs)
    {
      ier |= I3C_IER_RXFNEIE;
    }

  stm32_i3c_putreg(priv, STM32_I3C_CEVR_OFFSET, I3C_CEVR_ALL);
  stm32_i3c_putreg(priv, STM32_I3C_IER_OFFSET, ier);

  /* Start the frame: the C-FIFO not full event asks for the messages */

  stm32_i3c_modifyreg(priv, STM32_I3C_CFGR_OFFSET, 0, I3C_CFGR_TSFSET);

  ret = nxsem_tickwait_uninterruptible(&priv->sem, I3C_TIMEOUT);
  if (ret < 0)
    {
      /* Stop the frame and reset the controller state machine */

      flags = enter_critical_section();
      stm32_i3c_putreg(priv, STM32_I3C_IER_OFFSET, 0);
      stm32_i3c_flush(priv);
      stm32_i3c_modifyreg(priv, STM32_I3C_CFGR_OFFSET, I3C_CFGR_EN, 0);
      stm32_i3c_modifyreg(priv, STM32_I3C_CFGR_OFFSET, 0, I3C_CFGR_EN);
      stm32_i3c_putreg(priv, STM32_I3C_CEVR_OFFSET, I3C_CEVR_ALL);
      nxsem_reset(&priv->sem, 0);
      leave_critical_section(flags);

      i3cerr("ERROR: frame timeout\n");
      return -ETIMEDOUT;
    }

  if (priv->result == -EIO)
    {
      i3cinfo("frame error, SER %08" PRIx32 "\n", priv->ser);
    }

  return priv->result;
}

/****************************************************************************
 * Name: stm32_i3c_error
 *
 * Description:
 *   Translate a frame error to the I3C error code: an address NACK
 *   (nobody answered the header) is M2.
 *
 ****************************************************************************/

static enum i3c_error_code stm32_i3c_error(FAR struct stm32_i3c_priv_s *priv)
{
  return (priv->ser & I3C_SER_ANACK) != 0 ? I3C_ERROR_M2 :
                                            I3C_ERROR_UNKNOWN;
}

/****************************************************************************
 * Name: stm32_i3c_bus_init
 ****************************************************************************/

static int stm32_i3c_bus_init(FAR struct i3c_master_controller *master)
{
  FAR struct stm32_i3c_priv_s *priv = stm32_i3c_priv(master);
  FAR const struct stm32_i3c_config_s *config = priv->config;
  FAR struct i3c_bus *bus = i3c_master_get_bus(master);
  struct i3c_device_info info;
  uint32_t timingr0;
  uint32_t timingr1;
  uint32_t i2c_rate = 0;
  int ret;

  if (bus->mode != I3C_BUS_MODE_PURE)
    {
      i2c_rate = bus->scl_rate.i2c;
    }

  ret = stm32_i3c_timing(config->clock, bus->scl_rate.i3c, i2c_rate,
                         &timingr0, &timingr1);
  if (ret < 0)
    {
      i3cerr("ERROR: no timing for %" PRIu32 " Hz kernel clock\n",
             config->clock);
      return ret;
    }

  ret = i3c_master_get_free_addr(master, 0);
  if (ret < 0)
    {
      return ret;
    }

  memset(&info, 0, sizeof(info));
  info.dyn_addr = (uint8_t)ret;
  info.bcr = I3C_BCR_I3C_MASTER;

  /* Reset the peripheral */

  modifyreg32(config->rst_reg, 0, config->rst_bit);
  modifyreg32(config->rst_reg, config->rst_bit, 0);

  stm32_configgpio(config->scl_pin);
  stm32_configgpio(config->sda_pin);

  /* Controller mode, byte FIFO thresholds, arbitrable header, no hot-join
   * acknowledge, no status FIFO.
   */

  stm32_i3c_putreg(priv, STM32_I3C_CFGR_OFFSET, I3C_CFGR_CRINIT);
  stm32_i3c_putreg(priv, STM32_I3C_TIMINGR0_OFFSET, timingr0);
  stm32_i3c_putreg(priv, STM32_I3C_TIMINGR1_OFFSET, timingr1);
  stm32_i3c_putreg(priv, STM32_I3C_TIMINGR2_OFFSET, 0);
  stm32_i3c_putreg(priv, STM32_I3C_DEVR0_OFFSET,
                   I3C_DEVR0_DA(info.dyn_addr) | I3C_DEVR0_DAVAL);
  stm32_i3c_putreg(priv, STM32_I3C_IER_OFFSET, 0);
  stm32_i3c_putreg(priv, STM32_I3C_CEVR_OFFSET, I3C_CEVR_ALL);

  i3cinfo("I3C at %08" PRIx32 ": TIMINGR0 %08" PRIx32
          " TIMINGR1 %08" PRIx32 " DA %02x\n",
          config->base, timingr0, timingr1, info.dyn_addr);

  irq_attach(config->ev_irq, stm32_i3c_isr, priv);
  irq_attach(config->er_irq, stm32_i3c_isr, priv);
  up_enable_irq(config->ev_irq);
  up_enable_irq(config->er_irq);

  stm32_i3c_modifyreg(priv, STM32_I3C_CFGR_OFFSET, 0, I3C_CFGR_EN);

  ret = i3c_master_set_info(master, &info);
  if (ret < 0)
    {
      stm32_i3c_bus_cleanup(master);
    }

  return ret;
}

/****************************************************************************
 * Name: stm32_i3c_bus_cleanup
 ****************************************************************************/

static void stm32_i3c_bus_cleanup(FAR struct i3c_master_controller *master)
{
  FAR struct stm32_i3c_priv_s *priv = stm32_i3c_priv(master);
  FAR const struct stm32_i3c_config_s *config = priv->config;

  up_disable_irq(config->ev_irq);
  up_disable_irq(config->er_irq);
  irq_detach(config->ev_irq);
  irq_detach(config->er_irq);

  stm32_i3c_putreg(priv, STM32_I3C_IER_OFFSET, 0);
  stm32_i3c_modifyreg(priv, STM32_I3C_CFGR_OFFSET, I3C_CFGR_EN, 0);

  stm32_unconfiggpio(config->scl_pin);
  stm32_unconfiggpio(config->sda_pin);
}

/****************************************************************************
 * Name: stm32_i3c_do_daa
 *
 * Description:
 *   Run ENTDAA, give each target that answers the next free address, then
 *   add the targets to the bus.
 *
 ****************************************************************************/

static int stm32_i3c_do_daa(FAR struct i3c_master_controller *master)
{
  FAR struct stm32_i3c_priv_s *priv = stm32_i3c_priv(master);
  struct stm32_i3c_msg_s msg;
  int last = 0;
  int err;
  int ret;
  int i;

  nxmutex_lock(&priv->lock);

  for (priv->daa_nfree = 0; priv->daa_nfree < I3C_BUS_MAX_DEVS;
       priv->daa_nfree++)
    {
      ret = i3c_master_get_free_addr(master, last + 1);
      if (ret < 0)
        {
          break;
        }

      priv->daa_addr[priv->daa_nfree] = (uint8_t)ret;
      last = ret;
    }

  memset(&msg, 0, sizeof(msg));
  msg.cr = I3C_CR_MTYPE_CCC | I3C_CR_CCC(I3C_CCC_ENTDAA) | I3C_CR_MEND;

  ret = stm32_i3c_xfer(priv, &msg, 1, true);

  /* An address NACK ends the procedure when no target is left */

  if (ret == -EIO && stm32_i3c_error(priv) == I3C_ERROR_M2)
    {
      ret = OK;
    }

  nxmutex_unlock(&priv->lock);

  for (i = 0; i < priv->daa_count; i++)
    {
      err = i3c_master_add_i3c_dev_locked(master, priv->daa_addr[i]);
      if (err < 0)
        {
          i3cerr("ERROR: add device %02x failed: %d\n",
                 priv->daa_addr[i], err);
        }
    }

  return ret;
}

/****************************************************************************
 * Name: stm32_i3c_supports_ccc_cmd
 ****************************************************************************/

static bool
stm32_i3c_supports_ccc_cmd(FAR struct i3c_master_controller *master,
                           FAR const struct i3c_ccc_cmd *cmd)
{
  /* ENTDAA only runs through do_daa(); broadcast CCCs only write */

  if (cmd->id == I3C_CCC_ENTDAA || cmd->ndests == 0)
    {
      return false;
    }

  if ((cmd->id & I3C_CCC_DIRECT) == 0 && (cmd->rnw || cmd->ndests != 1))
    {
      return false;
    }

  return true;
}

/****************************************************************************
 * Name: stm32_i3c_send_ccc_cmd
 ****************************************************************************/

static int stm32_i3c_send_ccc_cmd(FAR struct i3c_master_controller *master,
                                  FAR struct i3c_ccc_cmd *cmd)
{
  FAR struct stm32_i3c_priv_s *priv = stm32_i3c_priv(master);
  FAR struct stm32_i3c_msg_s *msgs;
  FAR struct i3c_ccc_cmd_dest *dest;
  unsigned int nmsgs;
  unsigned int i;
  int ret;

  if (!stm32_i3c_supports_ccc_cmd(master, cmd))
    {
      return -ENOTSUP;
    }

  /* Broadcast: one CCC message with its data.  Direct: a CCC message,
   * then one direct message per target, as the ST HAL does.
   */

  nmsgs = (cmd->id & I3C_CCC_DIRECT) ? 2 * cmd->ndests : 1;
  msgs = kmm_zalloc(nmsgs * sizeof(*msgs));
  if (msgs == NULL)
    {
      return -ENOMEM;
    }

  if ((cmd->id & I3C_CCC_DIRECT) == 0)
    {
      dest = &cmd->dests[0];
      msgs[0].cr  = I3C_CR_MTYPE_CCC | I3C_CR_CCC(cmd->id) |
                    I3C_CR_DCNT(dest->payload.len) | I3C_CR_MEND;
      msgs[0].buf = dest->payload.data;
      msgs[0].len = dest->payload.len;
    }
  else
    {
      for (i = 0; i < cmd->ndests; i++)
        {
          dest = &cmd->dests[i];
          msgs[2 * i].cr = I3C_CR_MTYPE_CCC | I3C_CR_CCC(cmd->id);
          msgs[2 * i + 1].cr  = I3C_CR_MTYPE_DIRECT |
                                I3C_CR_ADD(dest->addr) |
                                I3C_CR_DCNT(dest->payload.len) |
                                (cmd->rnw ? I3C_CR_RNW : 0);
          msgs[2 * i + 1].buf = dest->payload.data;
          msgs[2 * i + 1].len = dest->payload.len;
        }

      msgs[nmsgs - 1].cr |= I3C_CR_MEND;
    }

  nxmutex_lock(&priv->lock);
  ret = stm32_i3c_xfer(priv, msgs, nmsgs, false);
  cmd->err = ret == -EIO ? stm32_i3c_error(priv) : I3C_ERROR_UNKNOWN;
  nxmutex_unlock(&priv->lock);

  /* Report how many bytes each target returned */

  if (ret == OK && cmd->rnw)
    {
      for (i = 0; i < cmd->ndests; i++)
        {
          cmd->dests[i].payload.len = msgs[2 * i + 1].xfer;
        }
    }

  kmm_free(msgs);
  return ret;
}

/****************************************************************************
 * Name: stm32_i3c_priv_xfers
 ****************************************************************************/

static int stm32_i3c_priv_xfers(FAR struct i3c_dev_desc *dev,
                                FAR struct i3c_priv_xfer *xfers,
                                int nxfers)
{
  FAR struct i3c_master_controller *master = i3c_dev_get_master(dev);
  FAR struct stm32_i3c_priv_s *priv = stm32_i3c_priv(master);
  FAR struct stm32_i3c_msg_s *msgs;
  enum i3c_error_code err;
  int ret;
  int i;

  if (nxfers <= 0)
    {
      return nxfers == 0 ? OK : -EINVAL;
    }

  msgs = kmm_zalloc(nxfers * sizeof(*msgs));
  if (msgs == NULL)
    {
      return -ENOMEM;
    }

  for (i = 0; i < nxfers; i++)
    {
      bool read = (xfers[i].flags & I3C_MASTER_READ) != 0;

      msgs[i].cr  = I3C_CR_MTYPE_PRIVATE | I3C_CR_ADD(dev->info.dyn_addr) |
                    I3C_CR_DCNT(xfers[i].len) | (read ? I3C_CR_RNW : 0);
      msgs[i].buf = read ? xfers[i].data.in : (FAR void *)xfers[i].data.out;
      msgs[i].len = xfers[i].len;
    }

  msgs[nxfers - 1].cr |= I3C_CR_MEND;

  nxmutex_lock(&priv->lock);
  ret = stm32_i3c_xfer(priv, msgs, nxfers, false);
  err = ret == -EIO ? stm32_i3c_error(priv) : I3C_ERROR_UNKNOWN;
  nxmutex_unlock(&priv->lock);

  for (i = 0; i < nxfers; i++)
    {
      xfers[i].err = err;
    }

  kmm_free(msgs);
  return ret;
}

/****************************************************************************
 * Name: stm32_i3c_i2c_xfers
 ****************************************************************************/

static int stm32_i3c_i2c_xfers(FAR struct i3c_master_controller *master,
                               FAR const struct i2c_msg_s *xfers,
                               int nxfers)
{
#ifndef CONFIG_STM32_I3C_MIXED_BUS
  /* No I2C timing on a pure I3C bus */

  return -ENOTSUP;
#else
  FAR struct stm32_i3c_priv_s *priv = stm32_i3c_priv(master);
  FAR struct stm32_i3c_msg_s *msgs;
  int ret;
  int i;

  if (nxfers <= 0)
    {
      return -EINVAL;
    }

  msgs = kmm_zalloc(nxfers * sizeof(*msgs));
  if (msgs == NULL)
    {
      return -ENOMEM;
    }

  for (i = 0; i < nxfers; i++)
    {
      if ((xfers[i].flags & I2C_M_TEN) != 0 || xfers[i].length > 0xffff)
        {
          kmm_free(msgs);
          return -ENOTSUP;
        }

      msgs[i].cr  = I3C_CR_MTYPE_LEGACY_I2C | I3C_CR_ADD(xfers[i].addr) |
                    I3C_CR_DCNT(xfers[i].length) |
                    ((xfers[i].flags & I2C_M_READ) ? I3C_CR_RNW : 0);
      msgs[i].buf = xfers[i].buffer;
      msgs[i].len = xfers[i].length;
    }

  msgs[nxfers - 1].cr |= I3C_CR_MEND;

  nxmutex_lock(&priv->lock);
  ret = stm32_i3c_xfer(priv, msgs, nxfers, false);
  nxmutex_unlock(&priv->lock);

  kmm_free(msgs);
  return ret;
#endif
}

/****************************************************************************
 * Public Functions
 ****************************************************************************/

/****************************************************************************
 * Name: stm32_i3cbus_initialize
 *
 * Description:
 *   Initialize the selected I3C port and register it with the framework.
 *
 ****************************************************************************/

FAR struct i3c_master_controller *stm32_i3cbus_initialize(int port,
                                                          int i3cbus,
                                                          int i2cbus)
{
  FAR struct stm32_i3c_priv_s *priv;
  int ret;

  switch (port)
    {
#ifdef CONFIG_STM32_I3C1
      case 1:
        priv = &g_i3c1_priv;
        break;
#endif
#ifdef CONFIG_STM32_I3C2
      case 2:
        priv = &g_i3c2_priv;
        break;
#endif
      default:
        i3cerr("ERROR: I3C%d not available\n", port);
        return NULL;
    }

  if (priv->initialized)
    {
      return &priv->ctrl;
    }

  priv->ctrl.i3c_bus_id = i3cbus;
  priv->ctrl.i2c_bus_id = i2cbus;
  priv->ctrl.bus.scl_rate.i3c = CONFIG_STM32_I3C_SCL_FREQUENCY;
#ifdef CONFIG_STM32_I3C_MIXED_BUS
  priv->ctrl.mode = I3C_BUS_MODE_MIXED_FAST;
  priv->ctrl.max_i2c_scl_rate = CONFIG_STM32_I3C_I2C_FREQUENCY;
  priv->ctrl.bus.scl_rate.i2c = CONFIG_STM32_I3C_I2C_FREQUENCY;
#endif

  ret = i3c_master_register(&priv->ctrl, &g_stm32_i3c_ops, false);
  if (ret < 0)
    {
      i3cerr("ERROR: I3C%d register failed: %d\n", port, ret);
      return NULL;
    }

  priv->initialized = true;
  return &priv->ctrl;
}

/****************************************************************************
 * Name: stm32_i3cbus_uninitialize
 ****************************************************************************/

int stm32_i3cbus_uninitialize(FAR struct i3c_master_controller *master)
{
  FAR struct stm32_i3c_priv_s *priv = stm32_i3c_priv(master);

  if (master == NULL || !priv->initialized)
    {
      return -EINVAL;
    }

  i3c_master_unregister(master);
  priv->initialized = false;
  return OK;
}

#endif /* CONFIG_STM32_I3C1 || CONFIG_STM32_I3C2 */
