/****************************************************************************
 * arch/arm/src/stm32h5/stm32_i2s.c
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
 * I2S lower half for the I2S mode of SPI1, SPI2 and SPI3 of the STM32H5.
 *
 * The interface is always the master (it drives CK and WS, and MCK when
 * enabled) and uses the Philips I2S standard with two channels.  The data
 * width is 16 bits (16-bit channels), 24 or 32 bits (32-bit channels, 24-bit
 * samples right aligned in 32-bit words).  Each audio buffer is moved by one
 * GPDMA transfer; the next queued buffer is started from the DMA completion
 * interrupt, so a stream that keeps at least two buffers queued is sent
 * without gaps.  The interface is stopped when no transfer is active.
 *
 * With both the receiver and the transmitter enabled, the peripheral runs in
 * full-duplex mode and RX and TX buffers are started in pairs, in the same
 * frame, so that RX buffer n holds the frames sent from TX buffer n.  RX and
 * TX buffers must then have the same size.
 ****************************************************************************/

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>

#include <sys/types.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <assert.h>
#include <errno.h>
#include <nuttx/debug.h>

#include <nuttx/irq.h>
#include <nuttx/arch.h>
#include <nuttx/mutex.h>
#include <nuttx/semaphore.h>
#include <nuttx/wdog.h>
#include <nuttx/wqueue.h>
#include <nuttx/queue.h>
#include <nuttx/audio/audio.h>
#include <nuttx/audio/i2s.h>

#include <arch/board/board.h>

#include "arm_internal.h"
#include "chip.h"
#include "stm32_dma.h"
#include "stm32_gpio.h"
#include "stm32_i2s.h"
#include "hardware/stm32_spi.h"
#include "hardware/stm32_dmasigmap.h"

#if defined(CONFIG_STM32_I2S1) || defined(CONFIG_STM32_I2S2) || \
    defined(CONFIG_STM32_I2S3)

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/* Configuration ************************************************************/

#ifndef CONFIG_SCHED_WORKQUEUE
#  error Work queue support is required (CONFIG_SCHED_WORKQUEUE)
#endif

#ifdef CONFIG_SCHED_HPWORK
#  define I2S_WORK HPWORK
#else
#  define I2S_WORK LPWORK
#endif

#ifndef CONFIG_STM32_I2S_MAXINFLIGHT
#  define CONFIG_STM32_I2S_MAXINFLIGHT 16
#endif

#ifndef CONFIG_STM32_I2S1_DATALEN
#  define CONFIG_STM32_I2S1_DATALEN 16
#endif

#ifndef CONFIG_STM32_I2S2_DATALEN
#  define CONFIG_STM32_I2S2_DATALEN 16
#endif

#ifndef CONFIG_STM32_I2S3_DATALEN
#  define CONFIG_STM32_I2S3_DATALEN 16
#endif

/* Receiver and transmitter of each instance */

#if defined(CONFIG_STM32_I2S1) && defined(CONFIG_STM32_I2S1_RX)
#  define I2S1_HAVE_RX 1
#endif
#if defined(CONFIG_STM32_I2S1) && defined(CONFIG_STM32_I2S1_TX)
#  define I2S1_HAVE_TX 1
#endif
#if defined(CONFIG_STM32_I2S2) && defined(CONFIG_STM32_I2S2_RX)
#  define I2S2_HAVE_RX 1
#endif
#if defined(CONFIG_STM32_I2S2) && defined(CONFIG_STM32_I2S2_TX)
#  define I2S2_HAVE_TX 1
#endif
#if defined(CONFIG_STM32_I2S3) && defined(CONFIG_STM32_I2S3_RX)
#  define I2S3_HAVE_RX 1
#endif
#if defined(CONFIG_STM32_I2S3) && defined(CONFIG_STM32_I2S3_TX)
#  define I2S3_HAVE_TX 1
#endif

#if defined(I2S1_HAVE_RX) || defined(I2S2_HAVE_RX) || defined(I2S3_HAVE_RX)
#  define I2S_HAVE_RX 1
#endif
#if defined(I2S1_HAVE_TX) || defined(I2S2_HAVE_TX) || defined(I2S3_HAVE_TX)
#  define I2S_HAVE_TX 1
#endif

#if !defined(I2S_HAVE_RX) && !defined(I2S_HAVE_TX)
#  error Enable the receiver or the transmitter (CONFIG_STM32_I2Sn_RX/TX)
#endif

/* Kernel clock of each instance, selected in board.h by the SPI kernel
 * clock mux (RCC_CCIPR3 SPInSEL).
 */

#if defined(CONFIG_STM32_I2S1) && !defined(STM32_SPI1_FREQUENCY)
#  error STM32_SPI1_FREQUENCY must be defined in board.h
#endif
#if defined(CONFIG_STM32_I2S2) && !defined(STM32_SPI2_FREQUENCY)
#  error STM32_SPI2_FREQUENCY must be defined in board.h
#endif
#if defined(CONFIG_STM32_I2S3) && !defined(STM32_SPI3_FREQUENCY)
#  error STM32_SPI3_FREQUENCY must be defined in board.h
#endif

/* FIFO size of SPI1..3 in bytes */

#define I2S_FIFOSIZE         16

/* Sample rate set at initialization */

#define I2S_DEFAULT_RATE     48000

/* Largest GPDMA block, in bytes (BNDT is 16 bits) */

#define I2S_DMA_MAXBYTES     0xfffc

/* All the flags cleared through SPI_IFCR */

#define I2S_IFCR_ALL         0x0ff8

/* I2SCFG modes */

#define I2S_MODE_MTX         SPI_I2SCFGR_I2SCFG_MTX
#define I2S_MODE_MRX         SPI_I2SCFGR_I2SCFG_MRX
#define I2S_MODE_MFD         SPI_I2SCFGR_I2SCFG_MFD

/****************************************************************************
 * Private Types
 ****************************************************************************/

/* I2S buffer container */

struct stm32_buffer_s
{
  struct stm32_buffer_s *flink;  /* Supports a singly linked list */
  i2s_callback_t callback;       /* Transfer complete callback */
  uint32_t timeout;              /* Transfer timeout in ticks */
  void *arg;                     /* Callback argument */
  struct ap_buffer_s *apb;       /* The audio buffer */
  int result;                    /* Result of the transfer */
};

/* State of the receiver or of the transmitter */

struct stm32_transport_s
{
  DMA_HANDLE dma;                /* GPDMA channel */
  struct wdog_s dog;             /* Transfer timeout */
  sq_queue_t pend;               /* Queued transfers */
  sq_queue_t act;                /* Active transfer */
  sq_queue_t done;               /* Completed transfers */
};

/* Constant configuration of one instance */

struct stm32_i2s_config_s
{
  uintptr_t base;                /* SPI register base address */
  uint32_t  clkfreq;             /* Kernel clock frequency */
  uint32_t  ckpin;               /* CK pin */
  uint32_t  wspin;               /* WS pin */
  uint32_t  mckpin;              /* MCK pin, 0 if MCK is not output */
  uint32_t  sdipin;              /* SDI pin, 0 if no receiver */
  uint32_t  sdopin;              /* SDO pin, 0 if no transmitter */
  uint8_t   rxreq;               /* GPDMA request of the receiver */
  uint8_t   txreq;               /* GPDMA request of the transmitter */
  uint8_t   datalen;             /* Initial data width */
  uint8_t   port;                /* I2S number (1..3) */
};

/* State of one instance */

struct stm32_i2s_s
{
  struct i2s_dev_s dev;          /* Externally visible I2S interface */
  const struct stm32_i2s_config_s *config;
  mutex_t           lock;        /* Serializes the upper-half calls */
  struct work_s     work;        /* Completion worker */
  bool              initialized; /* Instance initialized */
  bool              running;     /* SPE set: CK and WS are running */
  bool              rxchain;     /* Full duplex: start next RX in its ISR */
  uint8_t           datalen;     /* Data width (16, 24 or 32) */
  uint32_t          mode;        /* I2SCFG field: MTX, MRX or MFD */
  uint32_t          samplerate;  /* Actual sample rate */
  uint32_t          i2scfgr;     /* I2SCFGR value */
#ifdef I2S_HAVE_RX
  struct stm32_transport_s rx;   /* Receiver */
#endif
#ifdef I2S_HAVE_TX
  struct stm32_transport_s tx;   /* Transmitter */
#endif

  /* Pre-allocated pool of buffer containers */

  sem_t bufsem;
  struct stm32_buffer_s *freelist;
  struct stm32_buffer_s containers[CONFIG_STM32_I2S_MAXINFLIGHT];
};

/****************************************************************************
 * Private Function Prototypes
 ****************************************************************************/

/* Helpers */

static inline uint32_t i2s_getreg(struct stm32_i2s_s *priv,
                                  uint32_t offset);
static inline void i2s_putreg(struct stm32_i2s_s *priv, uint32_t offset,
                              uint32_t value);
static inline bool i2s_rxenabled(struct stm32_i2s_s *priv);
static inline bool i2s_txenabled(struct stm32_i2s_s *priv);
static inline unsigned int i2s_samplebytes(struct stm32_i2s_s *priv);

static struct stm32_buffer_s *i2s_buf_allocate(struct stm32_i2s_s *priv);
static void i2s_buf_free(struct stm32_i2s_s *priv,
                         struct stm32_buffer_s *bfcontainer);
static void i2s_buf_initialize(struct stm32_i2s_s *priv);

static int  i2s_clkconfig(struct stm32_i2s_s *priv, uint32_t rate,
                          uint8_t datalen);
static void i2s_dma_start(struct stm32_i2s_s *priv, bool rx);
static void i2s_hw_start(struct stm32_i2s_s *priv);
static void i2s_hw_stop(struct stm32_i2s_s *priv);
static void i2s_try_start(struct stm32_i2s_s *priv);
static void i2s_complete(struct stm32_i2s_s *priv, bool rx, int result);
static void i2s_schedule(struct stm32_i2s_s *priv);
static void i2s_worker(void *arg);

#ifdef I2S_HAVE_RX
static void i2s_rxdma_callback(DMA_HANDLE handle, uint8_t status,
                               void *arg);
static void i2s_rxdma_timeout(wdparm_t arg);
#endif
#ifdef I2S_HAVE_TX
static void i2s_txdma_callback(DMA_HANDLE handle, uint8_t status,
                               void *arg);
static void i2s_txdma_timeout(wdparm_t arg);
#endif

/* I2S methods */

static int     stm32_i2s_channels(struct i2s_dev_s *dev, uint8_t channels);
static int32_t stm32_i2s_samplerate(struct i2s_dev_s *dev, uint32_t rate);
static int32_t stm32_i2s_datawidth(struct i2s_dev_s *dev, int bits);
static int     stm32_i2s_receive(struct i2s_dev_s *dev,
                                 struct ap_buffer_s *apb,
                                 i2s_callback_t callback, void *arg,
                                 uint32_t timeout);
static int     stm32_i2s_send(struct i2s_dev_s *dev,
                              struct ap_buffer_s *apb,
                              i2s_callback_t callback, void *arg,
                              uint32_t timeout);
static int32_t stm32_i2s_getmclkfrequency(struct i2s_dev_s *dev);

/****************************************************************************
 * Private Data
 ****************************************************************************/

static const struct i2s_ops_s g_i2sops =
{
  .i2s_rxchannels       = stm32_i2s_channels,
  .i2s_rxsamplerate     = stm32_i2s_samplerate,
  .i2s_rxdatawidth      = stm32_i2s_datawidth,
  .i2s_receive          = stm32_i2s_receive,
  .i2s_txchannels       = stm32_i2s_channels,
  .i2s_txsamplerate     = stm32_i2s_samplerate,
  .i2s_txdatawidth      = stm32_i2s_datawidth,
  .i2s_send             = stm32_i2s_send,
  .i2s_getmclkfrequency = stm32_i2s_getmclkfrequency,
};

#ifdef CONFIG_STM32_I2S1
static const struct stm32_i2s_config_s g_i2s1config =
{
  .base     = STM32_SPI1_BASE,
  .clkfreq  = STM32_SPI1_FREQUENCY,
  .ckpin    = GPIO_I2S1_CK,
  .wspin    = GPIO_I2S1_WS,
#ifdef CONFIG_STM32_I2S1_MCK
  .mckpin   = GPIO_I2S1_MCK,
#endif
#ifdef I2S1_HAVE_RX
  .sdipin   = GPIO_I2S1_SDI,
#endif
#ifdef I2S1_HAVE_TX
  .sdopin   = GPIO_I2S1_SDO,
#endif
  .rxreq    = GPDMA_REQ_SPI1_RX,
  .txreq    = GPDMA_REQ_SPI1_TX,
  .datalen  = CONFIG_STM32_I2S1_DATALEN,
  .port     = 1,
};

static struct stm32_i2s_s g_i2s1;
#endif

#ifdef CONFIG_STM32_I2S2
static const struct stm32_i2s_config_s g_i2s2config =
{
  .base     = STM32_SPI2_BASE,
  .clkfreq  = STM32_SPI2_FREQUENCY,
  .ckpin    = GPIO_I2S2_CK,
  .wspin    = GPIO_I2S2_WS,
#ifdef CONFIG_STM32_I2S2_MCK
  .mckpin   = GPIO_I2S2_MCK,
#endif
#ifdef I2S2_HAVE_RX
  .sdipin   = GPIO_I2S2_SDI,
#endif
#ifdef I2S2_HAVE_TX
  .sdopin   = GPIO_I2S2_SDO,
#endif
  .rxreq    = GPDMA_REQ_SPI2_RX,
  .txreq    = GPDMA_REQ_SPI2_TX,
  .datalen  = CONFIG_STM32_I2S2_DATALEN,
  .port     = 2,
};

static struct stm32_i2s_s g_i2s2;
#endif

#ifdef CONFIG_STM32_I2S3
static const struct stm32_i2s_config_s g_i2s3config =
{
  .base     = STM32_SPI3_BASE,
  .clkfreq  = STM32_SPI3_FREQUENCY,
  .ckpin    = GPIO_I2S3_CK,
  .wspin    = GPIO_I2S3_WS,
#ifdef CONFIG_STM32_I2S3_MCK
  .mckpin   = GPIO_I2S3_MCK,
#endif
#ifdef I2S3_HAVE_RX
  .sdipin   = GPIO_I2S3_SDI,
#endif
#ifdef I2S3_HAVE_TX
  .sdopin   = GPIO_I2S3_SDO,
#endif
  .rxreq    = GPDMA_REQ_SPI3_RX,
  .txreq    = GPDMA_REQ_SPI3_TX,
  .datalen  = CONFIG_STM32_I2S3_DATALEN,
  .port     = 3,
};

static struct stm32_i2s_s g_i2s3;
#endif

/****************************************************************************
 * Private Functions
 ****************************************************************************/

/****************************************************************************
 * Name: i2s_getreg / i2s_putreg
 ****************************************************************************/

static inline uint32_t i2s_getreg(struct stm32_i2s_s *priv,
                                  uint32_t offset)
{
  return getreg32(priv->config->base + offset);
}

static inline void i2s_putreg(struct stm32_i2s_s *priv, uint32_t offset,
                              uint32_t value)
{
  putreg32(value, priv->config->base + offset);
}

/****************************************************************************
 * Name: i2s_rxenabled / i2s_txenabled
 ****************************************************************************/

static inline bool i2s_rxenabled(struct stm32_i2s_s *priv)
{
  return priv->config->sdipin != 0;
}

static inline bool i2s_txenabled(struct stm32_i2s_s *priv)
{
  return priv->config->sdopin != 0;
}

/****************************************************************************
 * Name: i2s_samplebytes
 *
 * Description:
 *   Size in memory of one sample (one channel): 2 bytes for 16-bit data,
 *   4 bytes for 24 and 32-bit data.
 *
 ****************************************************************************/

static inline unsigned int i2s_samplebytes(struct stm32_i2s_s *priv)
{
  return priv->datalen > 16 ? 4 : 2;
}

/****************************************************************************
 * Name: i2s_buf_allocate
 *
 * Description:
 *   Get a buffer container, waiting until one is free.
 *
 ****************************************************************************/

static struct stm32_buffer_s *i2s_buf_allocate(struct stm32_i2s_s *priv)
{
  struct stm32_buffer_s *bfcontainer;
  irqstate_t flags;
  int ret;

  ret = nxsem_wait_uninterruptible(&priv->bufsem);
  if (ret < 0)
    {
      return NULL;
    }

  flags = enter_critical_section();
  bfcontainer = priv->freelist;
  DEBUGASSERT(bfcontainer != NULL);
  priv->freelist = bfcontainer->flink;
  leave_critical_section(flags);

  return bfcontainer;
}

/****************************************************************************
 * Name: i2s_buf_free
 ****************************************************************************/

static void i2s_buf_free(struct stm32_i2s_s *priv,
                         struct stm32_buffer_s *bfcontainer)
{
  irqstate_t flags;

  flags = enter_critical_section();
  bfcontainer->flink = priv->freelist;
  priv->freelist     = bfcontainer;
  leave_critical_section(flags);

  nxsem_post(&priv->bufsem);
}

/****************************************************************************
 * Name: i2s_buf_initialize
 ****************************************************************************/

static void i2s_buf_initialize(struct stm32_i2s_s *priv)
{
  int i;

  priv->freelist = NULL;
  nxsem_init(&priv->bufsem, 0, CONFIG_STM32_I2S_MAXINFLIGHT);

  for (i = 0; i < CONFIG_STM32_I2S_MAXINFLIGHT; i++)
    {
      priv->containers[i].flink = priv->freelist;
      priv->freelist = &priv->containers[i];
    }
}

/****************************************************************************
 * Name: i2s_clkconfig
 *
 * Description:
 *   Compute the I2SCFGR value for a sample rate and a data width.  The
 *   prescaler divides the kernel clock by D = 2 * I2SDIV + ODD (1 when
 *   I2SDIV is 0, 3 is not allowed):
 *
 *     MCK output:    Fs = Fclk / (256 * D)
 *     no MCK output: Fs = Fclk / (2 * CHLEN * D), CHLEN 16 or 32 bits
 *
 * Returned Value:
 *   OK, or -EINVAL if the rate cannot be generated.
 *
 ****************************************************************************/

static int i2s_clkconfig(struct stm32_i2s_s *priv, uint32_t rate,
                         uint8_t datalen)
{
  uint32_t regval;
  uint32_t fsdiv;
  uint32_t div;
  uint32_t odd;
  uint32_t d;

  if (rate == 0)
    {
      return -EINVAL;
    }

  regval = SPI_I2SCFGR_I2SMOD | priv->mode;

  switch (datalen)
    {
      case 16:
        regval |= SPI_I2SCFGR_DATLEN_16;
        fsdiv   = 32;
        break;

      case 24:
        regval |= SPI_I2SCFGR_DATLEN_24 | SPI_I2SCFGR_CHLEN;
        fsdiv   = 64;
        break;

      case 32:
        regval |= SPI_I2SCFGR_DATLEN_32 | SPI_I2SCFGR_CHLEN;
        fsdiv   = 64;
        break;

      default:
        return -EINVAL;
    }

  if (priv->config->mckpin != 0)
    {
      regval |= SPI_I2SCFGR_MCKOE;
      fsdiv   = 256;
    }

  /* Nearest divider */

  d = (uint32_t)(((uint64_t)priv->config->clkfreq + (fsdiv * rate) / 2) /
                 ((uint64_t)fsdiv * rate));

  if (d == 3)
    {
      /* Not allowed: use 2 or 4, whichever is nearer */

      d = ((uint64_t)priv->config->clkfreq >= 3ull * fsdiv * rate) ? 4 : 2;
    }

  if (d < 1 || d > 511)
    {
      i2serr("ERROR: rate %" PRIu32 " not possible\n", rate);
      return -EINVAL;
    }

  if (d == 1)
    {
      div = 0;
      odd = 1;
    }
  else
    {
      div = d / 2;
      odd = d & 1;
    }

  regval |= (div << SPI_I2SCFGR_I2SDIV_SHIFT);
  if (odd)
    {
      regval |= SPI_I2SCFGR_ODD;
    }

  priv->i2scfgr    = regval;
  priv->datalen    = datalen;
  priv->samplerate = priv->config->clkfreq / (fsdiv * d);

  i2sinfo("I2S%d: rate %" PRIu32 " -> %" PRIu32 " D=%" PRIu32 "\n",
          priv->config->port, rate, priv->samplerate, d);
  return OK;
}

/****************************************************************************
 * Name: i2s_dma_start
 *
 * Description:
 *   Move the first pending transfer of the receiver (rx true) or of the
 *   transmitter to the active queue and start its DMA.
 *
 * Assumptions:
 *   Interrupts are disabled and the pending queue is not empty.
 *
 ****************************************************************************/

static void i2s_dma_start(struct stm32_i2s_s *priv, bool rx)
{
  struct stm32_transport_s *xpt;
  struct stm32_buffer_s *bfcontainer;
  struct ap_buffer_s *apb;
  struct stm32_gpdma_cfg_s cfg;
  dma_callback_t callback = NULL;
  wdentry_t timeout = NULL;
  uint32_t width;

#if defined(I2S_HAVE_RX) && defined(I2S_HAVE_TX)
  xpt = rx ? &priv->rx : &priv->tx;
#elif defined(I2S_HAVE_RX)
  xpt = &priv->rx;
#else
  xpt = &priv->tx;
#endif

  bfcontainer = (struct stm32_buffer_s *)sq_remfirst(&xpt->pend);
  DEBUGASSERT(bfcontainer != NULL && bfcontainer->apb != NULL);
  apb = bfcontainer->apb;

  width = i2s_samplebytes(priv) == 4 ?
          (GPDMA_CXTR1_SDW_LOG2_WORD | GPDMA_CXTR1_DDW_LOG2_WORD) :
          (GPDMA_CXTR1_SDW_LOG2_HW | GPDMA_CXTR1_DDW_LOG2_HW);

  memset(&cfg, 0, sizeof(cfg));
  cfg.priority = GPDMACFG_PRIO_H;

#ifdef I2S_HAVE_RX
  if (rx)
    {
      apb->nbytes   = 0;
      apb->curbyte  = 0;
      cfg.src_addr  = priv->config->base + STM32_SPI_RXDR_OFFSET;
      cfg.dest_addr = (uint32_t)(uintptr_t)apb->samp;
      cfg.tr1       = width | GPDMA_CXTR1_DINC;
      cfg.request   = GPDMA_CXTR2_REQSEL(priv->config->rxreq);
      cfg.ntransfers = apb->nmaxbytes & ~(i2s_samplebytes(priv) - 1);
      callback      = i2s_rxdma_callback;
      timeout       = i2s_rxdma_timeout;
    }
#endif

#ifdef I2S_HAVE_TX
  if (!rx)
    {
      cfg.src_addr  = (uint32_t)(uintptr_t)&apb->samp[apb->curbyte];
      cfg.dest_addr = priv->config->base + STM32_SPI_TXDR_OFFSET;
      cfg.tr1       = width | GPDMA_CXTR1_SINC;
      cfg.request   = GPDMA_CXTR2_REQSEL(priv->config->txreq) |
                      GPDMA_CXTR2_DREQ;
      cfg.ntransfers = apb->nbytes - apb->curbyte;
      callback      = i2s_txdma_callback;
      timeout       = i2s_txdma_timeout;
    }
#endif

  sq_addlast((sq_entry_t *)bfcontainer, &xpt->act);

  stm32_dmasetup(xpt->dma, &cfg);
  stm32_dmastart(xpt->dma, callback, priv, false);

  if (bfcontainer->timeout > 0)
    {
      wd_start(&xpt->dog, bfcontainer->timeout, timeout, (wdparm_t)priv);
    }
}

/****************************************************************************
 * Name: i2s_hw_start
 *
 * Description:
 *   Configure the peripheral, start the DMA of the first pending transfer
 *   of each enabled direction, then start CK and WS.
 *
 * Assumptions:
 *   Interrupts are disabled, the peripheral is stopped and the pending
 *   queues of the enabled directions are not empty.
 *
 ****************************************************************************/

static void i2s_hw_start(struct stm32_i2s_s *priv)
{
  uint32_t cfg1;

  /* The configuration registers can only be written with SPE cleared */

  i2s_putreg(priv, STM32_SPI_I2SCFGR_OFFSET, priv->i2scfgr);
  i2s_putreg(priv, STM32_SPI_IFCR_OFFSET, I2S_IFCR_ALL);

  /* RXDMAEN, then the DMA channels, then TXDMAEN, then SPE */

  cfg1 = i2s_getreg(priv, STM32_SPI_CFG1_OFFSET) &
         ~(SPI_CFG1_RXDMAEN | SPI_CFG1_TXDMAEN);

#ifdef I2S_HAVE_RX
  if (i2s_rxenabled(priv))
    {
      cfg1 |= SPI_CFG1_RXDMAEN;
      i2s_putreg(priv, STM32_SPI_CFG1_OFFSET, cfg1);
      i2s_dma_start(priv, true);
    }
#endif

#ifdef I2S_HAVE_TX
  if (i2s_txenabled(priv))
    {
      i2s_dma_start(priv, false);
      cfg1 |= SPI_CFG1_TXDMAEN;
      i2s_putreg(priv, STM32_SPI_CFG1_OFFSET, cfg1);
    }
#endif

  priv->rxchain = false;
  priv->running = true;

  i2s_putreg(priv, STM32_SPI_CR1_OFFSET, SPI_CR1_SPE);

#ifdef I2S_HAVE_TX
  /* Give the DMA a moment to fill the TX FIFO before the first frame */

  if (i2s_txenabled(priv))
    {
      int i;

      for (i = 0;
           i < 256 && (i2s_getreg(priv, STM32_SPI_SR_OFFSET) & SPI_SR_TXP);
           i++)
        {
        }
    }
#endif

  i2s_putreg(priv, STM32_SPI_CR1_OFFSET, SPI_CR1_SPE | SPI_CR1_CSTART);
}

/****************************************************************************
 * Name: i2s_hw_stop
 *
 * Description:
 *   Stop CK and WS and discard what is left in the RX FIFO.
 *
 * Assumptions:
 *   Interrupts are disabled and no transfer is active.
 *
 ****************************************************************************/

static void i2s_hw_stop(struct stm32_i2s_s *priv)
{
  int i;

  i2s_putreg(priv, STM32_SPI_CR1_OFFSET, 0);

  for (i = 0;
       i < I2S_FIFOSIZE &&
       (i2s_getreg(priv, STM32_SPI_SR_OFFSET) & SPI_SR_RXP) != 0;
       i++)
    {
      i2s_getreg(priv, STM32_SPI_RXDR_OFFSET);
    }

  i2s_putreg(priv, STM32_SPI_IFCR_OFFSET, I2S_IFCR_ALL);

  priv->rxchain = false;
  priv->running = false;
}

/****************************************************************************
 * Name: i2s_try_start
 *
 * Description:
 *   Start the peripheral if it is stopped and there is something to do: a
 *   pending transfer in simplex mode, a pending RX and a pending TX
 *   transfer in full-duplex mode.
 *
 * Assumptions:
 *   Interrupts are disabled.
 *
 ****************************************************************************/

static void i2s_try_start(struct stm32_i2s_s *priv)
{
  bool start = true;

  if (priv->running)
    {
      return;
    }

#ifdef I2S_HAVE_RX
  if (i2s_rxenabled(priv) && sq_empty(&priv->rx.pend))
    {
      start = false;
    }
#endif

#ifdef I2S_HAVE_TX
  if (i2s_txenabled(priv) && sq_empty(&priv->tx.pend))
    {
      start = false;
    }
#endif

  if (start)
    {
      i2s_hw_start(priv);
    }
}

/****************************************************************************
 * Name: i2s_complete
 *
 * Description:
 *   End the active transfer of the receiver (rx true) or the transmitter
 *   with the given result, start the next one if possible and schedule the
 *   worker.
 *
 * Assumptions:
 *   Interrupts are disabled.
 *
 ****************************************************************************/

static void i2s_complete(struct stm32_i2s_s *priv, bool rx, int result)
{
  struct stm32_transport_s *xpt;
  struct stm32_buffer_s *bfcontainer;
  bool duplex = priv->mode == I2S_MODE_MFD;

#if defined(I2S_HAVE_RX) && defined(I2S_HAVE_TX)
  xpt = rx ? &priv->rx : &priv->tx;
#elif defined(I2S_HAVE_RX)
  xpt = &priv->rx;
#else
  xpt = &priv->tx;
#endif

  wd_cancel(&xpt->dog);

  bfcontainer = (struct stm32_buffer_s *)sq_remfirst(&xpt->act);
  if (bfcontainer == NULL)
    {
      return;
    }

  bfcontainer->result = result;
  sq_addlast((sq_entry_t *)bfcontainer, &xpt->done);

  /* Chain the next transfer while the interface is still running.  In
   * full-duplex mode, TX finishes a few frames before RX: the next TX is
   * started only when the next RX is queued too, and that RX is started
   * when the current RX ends, so the pair stays aligned.
   */

  if (result == OK && priv->running && !sq_empty(&xpt->pend))
    {
#if defined(I2S_HAVE_RX) && defined(I2S_HAVE_TX)
      if (duplex && !rx)
        {
          if (!sq_empty(&priv->rx.pend) && !sq_empty(&priv->rx.act))
            {
              i2s_dma_start(priv, false);
              priv->rxchain = true;
            }
        }
      else if (duplex)
        {
          if (priv->rxchain)
            {
              priv->rxchain = false;
              i2s_dma_start(priv, true);
            }
        }
      else
#endif
        {
          UNUSED(duplex);
          i2s_dma_start(priv, rx);
        }
    }

  i2s_schedule(priv);
}

/****************************************************************************
 * Name: i2s_schedule
 *
 * Assumptions:
 *   Interrupts are disabled.
 *
 ****************************************************************************/

static void i2s_schedule(struct stm32_i2s_s *priv)
{
  int ret;

  if (work_available(&priv->work))
    {
      ret = work_queue(I2S_WORK, &priv->work, i2s_worker, priv, 0);
      if (ret < 0)
        {
          i2serr("ERROR: Failed to queue work: %d\n", ret);
        }
    }
}

/****************************************************************************
 * Name: i2s_return
 *
 * Description:
 *   Report the completed transfers of one direction to the upper half.
 *
 ****************************************************************************/

static void i2s_return(struct stm32_i2s_s *priv,
                       struct stm32_transport_s *xpt, bool rx)
{
  struct stm32_buffer_s *bfcontainer;
  struct ap_buffer_s *apb;
  irqstate_t flags;

  for (; ; )
    {
      flags = enter_critical_section();
      bfcontainer = (struct stm32_buffer_s *)sq_remfirst(&xpt->done);
      leave_critical_section(flags);

      if (bfcontainer == NULL)
        {
          break;
        }

      apb = bfcontainer->apb;

      if (rx && bfcontainer->result == OK)
        {
          apb->nbytes = apb->nmaxbytes & ~(i2s_samplebytes(priv) - 1);
        }

      bfcontainer->callback(&priv->dev, apb, bfcontainer->arg,
                            bfcontainer->result);

      apb_free(apb);
      i2s_buf_free(priv, bfcontainer);
    }
}

/****************************************************************************
 * Name: i2s_worker
 *
 * Description:
 *   Report the completed transfers, stop the interface when no transfer is
 *   active and start it again for the pending ones.
 *
 ****************************************************************************/

static void i2s_worker(void *arg)
{
  struct stm32_i2s_s *priv = arg;
  irqstate_t flags;
  bool idle;

#ifdef I2S_HAVE_RX
  i2s_return(priv, &priv->rx, true);
#endif
#ifdef I2S_HAVE_TX
  i2s_return(priv, &priv->tx, false);
#endif

  flags = enter_critical_section();

  idle = priv->running;
#ifdef I2S_HAVE_RX
  idle = idle && sq_empty(&priv->rx.act);
#endif
#ifdef I2S_HAVE_TX
  idle = idle && sq_empty(&priv->tx.act);
#endif

  if (idle)
    {
#ifdef I2S_HAVE_TX
      if (i2s_txenabled(priv))
        {
          unsigned int nbytes = i2s_samplebytes(priv);

          /* Let the TX FIFO and the shift register empty: FIFO size plus
           * one frame.
           */

          leave_critical_section(flags);
          up_udelay(((I2S_FIFOSIZE + 2 * nbytes) * 1000000ul) /
                    (2 * nbytes * priv->samplerate) + 1);
          flags = enter_critical_section();
        }
#endif

      /* No transfer can have been started meanwhile: only the ISRs of the
       * active transfers and i2s_try_start() start transfers.
       */

      i2s_hw_stop(priv);
    }

  i2s_try_start(priv);
  leave_critical_section(flags);
}

/****************************************************************************
 * Name: i2s_rxdma_callback / i2s_rxdma_timeout
 ****************************************************************************/

#ifdef I2S_HAVE_RX
static void i2s_rxdma_callback(DMA_HANDLE handle, uint8_t status,
                               void *arg)
{
  struct stm32_i2s_s *priv = arg;

  if ((status & DMA_STATUS_FATAL) != 0)
    {
      i2serr("ERROR: RX DMA status %02x\n", status);
      i2s_complete(priv, true, -EIO);
    }
  else if ((status & DMA_STATUS_TCF) != 0)
    {
      i2s_complete(priv, true, OK);
    }
}

static void i2s_rxdma_timeout(wdparm_t arg)
{
  struct stm32_i2s_s *priv = (struct stm32_i2s_s *)arg;

  stm32_dmastop(priv->rx.dma);
  i2s_complete(priv, true, -ETIMEDOUT);
}
#endif

/****************************************************************************
 * Name: i2s_txdma_callback / i2s_txdma_timeout
 ****************************************************************************/

#ifdef I2S_HAVE_TX
static void i2s_txdma_callback(DMA_HANDLE handle, uint8_t status,
                               void *arg)
{
  struct stm32_i2s_s *priv = arg;

  if ((status & DMA_STATUS_FATAL) != 0)
    {
      i2serr("ERROR: TX DMA status %02x\n", status);
      i2s_complete(priv, false, -EIO);
    }
  else if ((status & DMA_STATUS_TCF) != 0)
    {
      i2s_complete(priv, false, OK);
    }
}

static void i2s_txdma_timeout(wdparm_t arg)
{
  struct stm32_i2s_s *priv = (struct stm32_i2s_s *)arg;

  stm32_dmastop(priv->tx.dma);
  i2s_complete(priv, false, -ETIMEDOUT);
}
#endif

/****************************************************************************
 * Name: i2s_queue
 *
 * Description:
 *   Queue a transfer of the receiver (rx true) or of the transmitter.
 *
 ****************************************************************************/

static int i2s_queue(struct stm32_i2s_s *priv, bool rx,
                     struct ap_buffer_s *apb, i2s_callback_t callback,
                     void *arg, uint32_t timeout)
{
  struct stm32_transport_s *xpt;
  struct stm32_buffer_s *bfcontainer;
  irqstate_t flags;
  unsigned int nbytes;
  size_t size;
  int ret;

#if defined(I2S_HAVE_RX) && defined(I2S_HAVE_TX)
  xpt = rx ? &priv->rx : &priv->tx;
#elif defined(I2S_HAVE_RX)
  xpt = &priv->rx;
#else
  xpt = &priv->tx;
#endif

  bfcontainer = i2s_buf_allocate(priv);
  if (bfcontainer == NULL)
    {
      return -EINTR;
    }

  ret = nxmutex_lock(&priv->lock);
  if (ret < 0)
    {
      i2s_buf_free(priv, bfcontainer);
      return ret;
    }

  /* One GPDMA block of whole samples, from an aligned address */

  nbytes = i2s_samplebytes(priv);
  size   = rx ? apb->nmaxbytes : apb->nbytes - apb->curbyte;

  if (size < nbytes || size > I2S_DMA_MAXBYTES ||
      (!rx && (size & (nbytes - 1)) != 0) ||
      (((uintptr_t)apb->samp + (rx ? 0 : apb->curbyte)) &
       (nbytes - 1)) != 0)
    {
      i2serr("ERROR: bad buffer: %zu bytes\n", size);
      nxmutex_unlock(&priv->lock);
      i2s_buf_free(priv, bfcontainer);
      return -EINVAL;
    }

  apb_reference(apb);

  bfcontainer->callback = callback;
  bfcontainer->timeout  = timeout;
  bfcontainer->arg      = arg;
  bfcontainer->apb      = apb;
  bfcontainer->result   = -EBUSY;

  flags = enter_critical_section();
  sq_addlast((sq_entry_t *)bfcontainer, &xpt->pend);
  i2s_try_start(priv);
  leave_critical_section(flags);

  nxmutex_unlock(&priv->lock);
  return OK;
}

/****************************************************************************
 * Name: stm32_i2s_channels
 *
 * Description:
 *   Only two channels (Philips I2S) are supported.
 *
 ****************************************************************************/

static int stm32_i2s_channels(struct i2s_dev_s *dev, uint8_t channels)
{
  return (channels == 0 || channels == 2) ? 2 : -EINVAL;
}

/****************************************************************************
 * Name: stm32_i2s_samplerate
 *
 * Description:
 *   Set the sample rate, shared by the receiver and the transmitter.  A
 *   rate of 0 returns the current rate.
 *
 * Returned Value:
 *   The resulting bit rate, the current rate when rate is 0, or a negated
 *   errno value.
 *
 ****************************************************************************/

static int32_t stm32_i2s_samplerate(struct i2s_dev_s *dev, uint32_t rate)
{
  struct stm32_i2s_s *priv = (struct stm32_i2s_s *)dev;
  int ret;

  if (rate == 0)
    {
      return priv->samplerate;
    }

  ret = nxmutex_lock(&priv->lock);
  if (ret < 0)
    {
      return ret;
    }

  if (priv->running)
    {
      ret = -EBUSY;
    }
  else
    {
      ret = i2s_clkconfig(priv, rate, priv->datalen);
    }

  nxmutex_unlock(&priv->lock);
  return ret < 0 ? ret : (int32_t)(priv->samplerate * priv->datalen);
}

/****************************************************************************
 * Name: stm32_i2s_datawidth
 *
 * Description:
 *   Set the data width (16, 24 or 32), shared by the receiver and the
 *   transmitter.  A width of 0 returns the current width.
 *
 ****************************************************************************/

static int32_t stm32_i2s_datawidth(struct i2s_dev_s *dev, int bits)
{
  struct stm32_i2s_s *priv = (struct stm32_i2s_s *)dev;
  uint32_t rate;
  int ret;

  if (bits == 0)
    {
      return priv->datalen;
    }

  ret = nxmutex_lock(&priv->lock);
  if (ret < 0)
    {
      return ret;
    }

  if (priv->running)
    {
      ret = -EBUSY;
    }
  else
    {
      /* Keep the rate if possible: the frame length may change */

      rate = priv->samplerate;
      ret  = i2s_clkconfig(priv, rate, bits);
    }

  nxmutex_unlock(&priv->lock);
  return ret < 0 ? ret : (int32_t)(priv->samplerate * priv->datalen);
}

/****************************************************************************
 * Name: stm32_i2s_receive
 ****************************************************************************/

static int stm32_i2s_receive(struct i2s_dev_s *dev, struct ap_buffer_s *apb,
                             i2s_callback_t callback, void *arg,
                             uint32_t timeout)
{
#ifdef I2S_HAVE_RX
  struct stm32_i2s_s *priv = (struct stm32_i2s_s *)dev;

  DEBUGASSERT(priv != NULL && apb != NULL && callback != NULL);

  if (i2s_rxenabled(priv))
    {
      return i2s_queue(priv, true, apb, callback, arg, timeout);
    }
#endif

  return -ENOSYS;
}

/****************************************************************************
 * Name: stm32_i2s_send
 ****************************************************************************/

static int stm32_i2s_send(struct i2s_dev_s *dev, struct ap_buffer_s *apb,
                          i2s_callback_t callback, void *arg,
                          uint32_t timeout)
{
#ifdef I2S_HAVE_TX
  struct stm32_i2s_s *priv = (struct stm32_i2s_s *)dev;

  DEBUGASSERT(priv != NULL && apb != NULL && callback != NULL);

  if (i2s_txenabled(priv))
    {
      return i2s_queue(priv, false, apb, callback, arg, timeout);
    }
#endif

  return -ENOSYS;
}

/****************************************************************************
 * Name: stm32_i2s_getmclkfrequency
 *
 * Description:
 *   Return the MCK frequency (256 x Fs), or 0 if MCK is not output.
 *
 ****************************************************************************/

static int32_t stm32_i2s_getmclkfrequency(struct i2s_dev_s *dev)
{
  struct stm32_i2s_s *priv = (struct stm32_i2s_s *)dev;

  return priv->config->mckpin != 0 ? (int32_t)(256 * priv->samplerate) : 0;
}

/****************************************************************************
 * Public Functions
 ****************************************************************************/

/****************************************************************************
 * Name: stm32_i2sbus_initialize
 *
 * Description:
 *   Initialize the selected I2S port (1..3).
 *
 * Input Parameters:
 *   port - The I2S number: 1, 2 or 3
 *
 * Returned Value:
 *   Valid I2S device structure reference on success; a NULL on failure
 *
 ****************************************************************************/

struct i2s_dev_s *stm32_i2sbus_initialize(int port)
{
  const struct stm32_i2s_config_s *config;
  struct stm32_i2s_s *priv;
  int ret;

  switch (port)
    {
#ifdef CONFIG_STM32_I2S1
      case 1:
        priv   = &g_i2s1;
        config = &g_i2s1config;
        break;
#endif
#ifdef CONFIG_STM32_I2S2
      case 2:
        priv   = &g_i2s2;
        config = &g_i2s2config;
        break;
#endif
#ifdef CONFIG_STM32_I2S3
      case 3:
        priv   = &g_i2s3;
        config = &g_i2s3config;
        break;
#endif
      default:
        i2serr("ERROR: Unsupported I2S port: %d\n", port);
        return NULL;
    }

  if (priv->initialized)
    {
      return &priv->dev;
    }

  priv->dev.ops = &g_i2sops;
  priv->config  = config;
  nxmutex_init(&priv->lock);
  i2s_buf_initialize(priv);

  if (config->sdipin != 0 && config->sdopin != 0)
    {
      priv->mode = I2S_MODE_MFD;
    }
  else if (config->sdipin != 0)
    {
      priv->mode = I2S_MODE_MRX;
    }
  else
    {
      priv->mode = I2S_MODE_MTX;
    }

  ret = i2s_clkconfig(priv, I2S_DEFAULT_RATE, config->datalen);
  if (ret < 0)
    {
      ret = i2s_clkconfig(priv, I2S_DEFAULT_RATE, 16);
      if (ret < 0)
        {
          goto errout;
        }
    }

#ifdef I2S_HAVE_RX
  if (config->sdipin != 0)
    {
      priv->rx.dma = stm32_dmachannel(GPDMA_TTYPE_P2M);
      if (priv->rx.dma == NULL)
        {
          i2serr("ERROR: No RX DMA channel\n");
          goto errout;
        }
    }
#endif

#ifdef I2S_HAVE_TX
  if (config->sdopin != 0)
    {
      priv->tx.dma = stm32_dmachannel(GPDMA_TTYPE_M2P);
      if (priv->tx.dma == NULL)
        {
          i2serr("ERROR: No TX DMA channel\n");
          goto errout_with_rxdma;
        }
    }
#endif

  /* Put the SPI in I2S mode: master, MSB first, the pins driven while the
   * interface is stopped (AFCNTR), zeros sent on TX underrun.
   */

  i2s_putreg(priv, STM32_SPI_CR1_OFFSET, 0);
  i2s_putreg(priv, STM32_SPI_I2SCFGR_OFFSET, priv->i2scfgr);
  i2s_putreg(priv, STM32_SPI_CFG2_OFFSET, SPI_CFG2_AFCNTR);
  i2s_putreg(priv, STM32_SPI_UDRDR_OFFSET, 0);
  i2s_putreg(priv, STM32_SPI_IFCR_OFFSET, I2S_IFCR_ALL);

  stm32_configgpio(config->ckpin);
  stm32_configgpio(config->wspin);

  if (config->mckpin != 0)
    {
      stm32_configgpio(config->mckpin);
    }

  if (config->sdipin != 0)
    {
      stm32_configgpio(config->sdipin);
    }

  if (config->sdopin != 0)
    {
      stm32_configgpio(config->sdopin);
    }

  priv->initialized = true;
  return &priv->dev;

#ifdef I2S_HAVE_TX
errout_with_rxdma:
#  ifdef I2S_HAVE_RX
  if (priv->rx.dma != NULL)
    {
      stm32_dmafree(priv->rx.dma);
      priv->rx.dma = NULL;
    }
#  endif
#endif

errout:
  nxsem_destroy(&priv->bufsem);
  nxmutex_destroy(&priv->lock);
  return NULL;
}

#endif /* CONFIG_STM32_I2S1 || CONFIG_STM32_I2S2 || CONFIG_STM32_I2S3 */
