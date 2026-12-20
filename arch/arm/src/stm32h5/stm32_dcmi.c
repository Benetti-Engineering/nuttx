/****************************************************************************
 * arch/arm/src/stm32h5/stm32_dcmi.c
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

/* Digital camera interface (DCMI) of the STM32H5 as an image data driver
 * of the V4L2 capture driver, with an 8-bit parallel bus and hardware
 * synchronization (HSYNC and VSYNC).
 *
 * Each frame is captured in the snapshot mode of the DCMI.  The interrupt
 * at the end of the frame gives the buffer to the capture driver, which
 * sets the next buffer from its callback, and starts the capture of the
 * next frame at once, in the vertical blanking.  Continuous streaming is
 * thus a series of snapshots.
 *
 * Buffer size limits:
 *
 *   A GPDMA block is at most 65535 bytes (BNDT of GPDMA_CxBR1), 65532 in
 *   words.  The GPDMA could chain blocks with linked list items, but the
 *   common GPDMA driver only offers single blocks (and a circular mode of
 *   two identical items).  A raw frame of more than 65532 bytes is thus
 *   moved in blocks of whole lines: the transfer complete interrupt starts
 *   the next block, which must happen in the horizontal blanking, before
 *   the 8-word FIFO of the DCMI overruns.  A JPEG frame has no lines, so
 *   it must fit one block: 65532 bytes.
 *
 * Memory:
 *
 *   The STM32H533 has 272 KB of SRAM.  QVGA (320x240) in RGB565 or YUV
 *   4:2:2 takes 153600 bytes: one buffer fits, two do not.  QQVGA (160x120,
 *   38400 bytes) allows a few buffers.  JPEG frames (up to 65532 bytes) are
 *   the practical way to capture larger images, e.g. QVGA or VGA.
 *
 * The Cortex-M33 of the STM32H5 has no data cache, so no cache maintenance
 * is needed on the buffers in SRAM.
 */

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>

#include <sys/param.h>
#include <sys/time.h>
#include <errno.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>

#include <nuttx/arch.h>
#include <nuttx/clock.h>
#include <nuttx/debug.h>
#include <nuttx/irq.h>
#include <nuttx/video/imgdata.h>
#include <arch/board/board.h>

#include "arm_internal.h"
#include "chip.h"
#include "stm32_dcmi.h"
#include "stm32_dma.h"
#include "stm32_gpio.h"
#include "hardware/stm32_dmasigmap.h"
#include "hardware/stm32_rcc.h"

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

#ifndef BOARD_DCMI_POLARITY
#  error "board.h must define BOARD_DCMI_POLARITY"
#endif

#define DCMI_BPP           2      /* Bytes per pixel, except JPEG */

/* Bytes of one GPDMA block, a whole number of words */

#define DCMI_MAXBLOCK      (GPDMA_CXBR1_BNDT_MASK & ~3)

/* Bad frames in a row that are captured again before an error */

#define DCMI_MAX_RETRIES   10

/* Polls of the FIFO of the DCMI at the end of a frame, while the DMA
 * reads its last words, and then while it writes the last one.
 */

#define DCMI_DRAIN_POLLS   100
#define DCMI_IDLE_POLLS    8

/* Word reads from DCMI_DR to SRAM, one word per request */

#define DCMI_DMA_TR1       (GPDMA_CXTR1_SDW_LOG2_WORD | \
                            GPDMA_CXTR1_DDW_LOG2_WORD | GPDMA_CXTR1_DINC)

/****************************************************************************
 * Private Types
 ****************************************************************************/

struct stm32_dcmi_s
{
  struct imgdata_s  data;       /* Must be the first member */
  DMA_HANDLE        dma;
  imgdata_capture_t callback;   /* Called at the end of each frame */
  void             *arg;        /* Argument of the callback */
  uint8_t          *buf;        /* Buffer of the next frame, or NULL */
  uint32_t          bufsize;    /* Size of the buffer, in whole words */
  uint32_t          size;       /* Bytes of one frame */
  uint32_t          chunk;      /* Bytes of one DMA block */
  uint32_t          offset;     /* Bytes of the frame given to the DMA */
  bool              streaming;  /* Between start_capture and stop_capture */
  bool              dropping;   /* The current frame has no buffer */
  bool              complete;   /* The DMA wrote the whole frame */
  bool              failed;     /* The current frame is lost */
  bool              synced;     /* One frame was complete */
  bool              jpeg;       /* JPEG frames, of any size */
  uint8_t           retries;    /* Bad frames in a row */
  uint32_t          overruns;   /* Number of frames lost by an overrun */
  uint32_t          badframes;  /* Number of frames of another size */
};

/****************************************************************************
 * Private Function Prototypes
 ****************************************************************************/

static void stm32_dcmi_dma_callback(DMA_HANDLE handle, uint8_t status,
                                    void *arg);
static int stm32_dcmi_init(struct imgdata_s *data);
static int stm32_dcmi_uninit(struct imgdata_s *data);
static int stm32_dcmi_set_buf(struct imgdata_s *data, uint8_t nr_datafmts,
                              imgdata_format_t *datafmts, uint8_t *addr,
                              uint32_t size);
static int stm32_dcmi_validate_frame_setting(struct imgdata_s *data,
                                             uint8_t nr_datafmts,
                                             imgdata_format_t *datafmts,
                                             imgdata_interval_t *interval);
static int stm32_dcmi_start_capture(struct imgdata_s *data,
                                    uint8_t nr_datafmts,
                                    imgdata_format_t *datafmts,
                                    imgdata_interval_t *interval,
                                    imgdata_capture_t callback, void *arg);
static int stm32_dcmi_stop_capture(struct imgdata_s *data);

/****************************************************************************
 * Private Data
 ****************************************************************************/

static const uint32_t g_dcmi_gpios[] =
{
  GPIO_DCMI_PIXCLK, GPIO_DCMI_HSYNC, GPIO_DCMI_VSYNC,
  GPIO_DCMI_D0, GPIO_DCMI_D1, GPIO_DCMI_D2, GPIO_DCMI_D3,
  GPIO_DCMI_D4, GPIO_DCMI_D5, GPIO_DCMI_D6, GPIO_DCMI_D7
};

static const struct imgdata_ops_s g_dcmi_ops =
{
  .init                   = stm32_dcmi_init,
  .uninit                 = stm32_dcmi_uninit,
  .set_buf                = stm32_dcmi_set_buf,
  .validate_frame_setting = stm32_dcmi_validate_frame_setting,
  .start_capture          = stm32_dcmi_start_capture,
  .stop_capture           = stm32_dcmi_stop_capture,
};

static struct stm32_dcmi_s g_dcmi =
{
  .data =
  {
    .ops  = &g_dcmi_ops,
    .caps = IMGDATA_CAP_DROP_FRAME,
  },
};

/****************************************************************************
 * Private Functions
 ****************************************************************************/

/****************************************************************************
 * Name: stm32_dcmi_halt
 *
 * Description:
 *   Stop the DCMI, which also empties its FIFO, and the DMA channel.
 *
 ****************************************************************************/

static void stm32_dcmi_halt(struct stm32_dcmi_s *priv)
{
  putreg32(0, STM32_DCMI_IER);
  putreg32(0, STM32_DCMI_CR);
  stm32_dmastop(priv->dma);
  putreg32(DCMI_INT_ALL, STM32_DCMI_ICR);
}

/****************************************************************************
 * Name: stm32_dcmi_dma_next
 *
 * Description:
 *   Start the DMA transfer of the next block of the frame.
 *
 ****************************************************************************/

static void stm32_dcmi_dma_next(struct stm32_dcmi_s *priv)
{
  struct stm32_gpdma_cfg_s cfg;

  cfg.src_addr   = STM32_DCMI_DR;
  cfg.dest_addr  = (uintptr_t)priv->buf + priv->offset;
  cfg.tr1        = DCMI_DMA_TR1;
  cfg.request    = GPDMA_CXTR2_REQSEL(GPDMA_REQ_DCMI_PSSI);
  cfg.ntransfers = MIN(priv->chunk, priv->size - priv->offset);
  cfg.priority   = GPDMACFG_PRIO_H;
  cfg.mode       = 0;

  stm32_dmasetup(priv->dma, &cfg);

  priv->offset += cfg.ntransfers;
  stm32_dmastart(priv->dma, stm32_dcmi_dma_callback, priv, false);
}

/****************************************************************************
 * Name: stm32_dcmi_arm
 *
 * Description:
 *   Capture the next frame.  Without a buffer the DCMI captures nothing and
 *   only reports the vertical synchronization.
 *
 ****************************************************************************/

static void stm32_dcmi_arm(struct stm32_dcmi_s *priv)
{
  uint32_t cr = BOARD_DCMI_POLARITY | DCMI_CR_EDM_8BIT |
                DCMI_CR_FCRC_ALL | DCMI_CR_CM | DCMI_CR_ENABLE;

  stm32_dcmi_halt(priv);

  priv->offset   = 0;
  priv->complete = false;
  priv->failed   = false;
  priv->dropping = priv->buf == NULL;

  if (priv->dropping)
    {
      putreg32(cr & ~DCMI_CR_CM, STM32_DCMI_CR);
      putreg32(DCMI_INT_VSYNC, STM32_DCMI_IER);
      return;
    }

  if (priv->jpeg)
    {
      /* The frame ends with VSYNC, at any size that fits the buffer */

      cr         |= DCMI_CR_JPEG;
      priv->size  = MIN(priv->bufsize, DCMI_MAXBLOCK);
      priv->chunk = priv->size;
    }

  stm32_dcmi_dma_next(priv);

  putreg32(cr, STM32_DCMI_CR);
  putreg32(DCMI_INT_FRAME | DCMI_INT_OVR, STM32_DCMI_IER);
  modifyreg32(STM32_DCMI_CR, 0, DCMI_CR_CAPTURE);
}

/****************************************************************************
 * Name: stm32_dcmi_jpeg_size
 *
 * Description:
 *   Size of the JPEG image in the buffer, from its start marker to its end
 *   marker, or zero if it is not complete.  Padding bytes come after it.
 *
 ****************************************************************************/

static uint32_t stm32_dcmi_jpeg_size(struct stm32_dcmi_s *priv,
                                     uint32_t size)
{
  const uint8_t *buf = priv->buf;

  if (size < 4 || buf[0] != 0xff || buf[1] != 0xd8)
    {
      return 0;
    }

  for (; size >= 4; size--)
    {
      if (buf[size - 1] == 0xd9 && buf[size - 2] == 0xff)
        {
          return size;
        }
    }

  return 0;
}

/****************************************************************************
 * Name: stm32_dcmi_frame_end
 *
 * Description:
 *   Give the frame to the capture driver and capture the next one.  The
 *   callback sets the next buffer or stops the capture.
 *
 *   The first frames may be partial or in the previous format, because the
 *   sensor starts after the DCMI: they are captured again, until one is
 *   complete.  A bad JPEG frame is always captured again, and so is the
 *   first good one: the sensor can change its format in the middle of it,
 *   which gives a whole JPEG file with a wrong image.
 *
 ****************************************************************************/

static void stm32_dcmi_frame_end(struct stm32_dcmi_s *priv)
{
  uint32_t size = priv->size;
  uint32_t residual;
  struct timespec ts;
  struct timeval tv;
  uint8_t result = 0;
  int i;

  if (priv->dropping)
    {
      size = 0;
    }
  else
    {
      /* Let the DMA read the last words from the FIFO of the DCMI, and
       * write the last one to memory before it is stopped.
       */

      for (i = 0; i < DCMI_DRAIN_POLLS &&
                  (getreg32(STM32_DCMI_SR) & DCMI_SR_FNE) != 0; i++)
        {
        }

      for (i = 0; i < DCMI_IDLE_POLLS; i++)
        {
          getreg32(STM32_DCMI_SR);
        }

      /* The interrupt of the last DMA block may still be pending */

      residual = stm32_dmaresidual(priv->dma);
      if (priv->offset >= priv->size && residual == 0)
        {
          priv->complete = true;
        }

      stm32_dmastop(priv->dma);

      if (priv->jpeg && !priv->failed)
        {
          size           = stm32_dcmi_jpeg_size(priv,
                                                priv->offset - residual);
          priv->complete = size > 0;
        }

      if (!priv->complete || priv->failed)
        {
          if (!priv->failed)
            {
              priv->badframes++;
            }

          if ((!priv->synced || priv->jpeg) &&
              priv->retries < DCMI_MAX_RETRIES)
            {
              priv->retries++;
              stm32_dcmi_arm(priv);
              return;
            }

          result = EIO;
        }
      else if (priv->jpeg && !priv->synced)
        {
          priv->synced = true;
          stm32_dcmi_arm(priv);
          return;
        }

      priv->synced  = true;
      priv->retries = 0;
    }

  clock_systime_timespec(&ts);
  TIMESPEC_TO_TIMEVAL(&tv, &ts);

  priv->callback(result, size, &tv, priv->arg);

  if (priv->streaming)
    {
      stm32_dcmi_arm(priv);
    }
}

/****************************************************************************
 * Name: stm32_dcmi_dma_callback
 *
 * Description:
 *   End of a DMA block.  A raw frame of more than DCMI_MAXBLOCK bytes takes
 *   several blocks of whole lines, so that the next one starts in the
 *   horizontal blanking.
 *
 ****************************************************************************/

static void stm32_dcmi_dma_callback(DMA_HANDLE handle, uint8_t status,
                                    void *arg)
{
  struct stm32_dcmi_s *priv = arg;

  if (!priv->streaming || priv->dropping)
    {
      return;
    }

  if ((status & DMA_STATUS_FATAL) != 0)
    {
      priv->failed = true;
    }
  else if ((status & DMA_STATUS_TCF) != 0)
    {
      if (priv->offset >= priv->size)
        {
          priv->complete = true;
        }
      else
        {
          stm32_dcmi_dma_next(priv);
        }
    }
}

/****************************************************************************
 * Name: stm32_dcmi_interrupt
 *
 * Description:
 *   End of a frame, vertical synchronization without a buffer, and FIFO
 *   overrun.
 *
 ****************************************************************************/

static int stm32_dcmi_interrupt(int irq, void *context, void *arg)
{
  struct stm32_dcmi_s *priv = arg;
  uint32_t flags = getreg32(STM32_DCMI_MIS);

  putreg32(flags, STM32_DCMI_ICR);

  if (!priv->streaming)
    {
      return OK;
    }

  if ((flags & DCMI_INT_OVR) != 0)
    {
      /* The frame is lost: capture the next one */

      priv->failed = true;
      priv->overruns++;
    }

  if ((flags & (DCMI_INT_FRAME | DCMI_INT_VSYNC | DCMI_INT_OVR)) != 0)
    {
      stm32_dcmi_frame_end(priv);
    }

  return OK;
}

/****************************************************************************
 * Name: stm32_dcmi_init
 ****************************************************************************/

static int stm32_dcmi_init(struct imgdata_s *data)
{
  struct stm32_dcmi_s *priv = (struct stm32_dcmi_s *)data;
  int ret;
  int i;

  priv->dma = stm32_dmachannel(GPDMA_TTYPE_P2M);
  if (priv->dma == NULL)
    {
      return -EBUSY;
    }

  ret = irq_attach(STM32_IRQ_DCMI_PSSI, stm32_dcmi_interrupt, priv);
  if (ret < 0)
    {
      stm32_dmafree(priv->dma);
      priv->dma = NULL;
      return ret;
    }

  for (i = 0; i < nitems(g_dcmi_gpios); i++)
    {
      stm32_configgpio(g_dcmi_gpios[i]);
    }

  /* The clock is enabled at boot (CONFIG_STM32_DCMI) */

  modifyreg32(STM32_RCC_AHB2RSTR, 0, RCC_AHB2RSTR_DCMI_PSSIRST);
  modifyreg32(STM32_RCC_AHB2RSTR, RCC_AHB2RSTR_DCMI_PSSIRST, 0);

  priv->buf       = NULL;
  priv->streaming = false;

  up_enable_irq(STM32_IRQ_DCMI_PSSI);
  return OK;
}

/****************************************************************************
 * Name: stm32_dcmi_uninit
 ****************************************************************************/

static int stm32_dcmi_uninit(struct imgdata_s *data)
{
  struct stm32_dcmi_s *priv = (struct stm32_dcmi_s *)data;

  up_disable_irq(STM32_IRQ_DCMI_PSSI);
  stm32_dcmi_stop_capture(data);
  irq_detach(STM32_IRQ_DCMI_PSSI);

  stm32_dmafree(priv->dma);
  priv->dma = NULL;

  vinfo("overruns %" PRIu32 " bad frames %" PRIu32 "\n",
        priv->overruns, priv->badframes);
  return OK;
}

/****************************************************************************
 * Name: stm32_dcmi_set_buf
 *
 * Description:
 *   Set the buffer of the next frame.  It comes before start_capture() and
 *   from the callback at the end of each frame, with NULL to drop a frame.
 *
 ****************************************************************************/

static int stm32_dcmi_set_buf(struct imgdata_s *data, uint8_t nr_datafmts,
                              imgdata_format_t *datafmts, uint8_t *addr,
                              uint32_t size)
{
  struct stm32_dcmi_s *priv = (struct stm32_dcmi_s *)data;
  const imgdata_format_t *fmt = &datafmts[IMGDATA_FMT_MAIN];
  uint32_t minsize = sizeof(uint32_t);

  if (fmt->pixelformat != IMGDATA_PIX_FMT_JPEG)
    {
      minsize = (uint32_t)fmt->width * fmt->height * DCMI_BPP;
    }

  if (addr != NULL &&
      (((uintptr_t)addr & (sizeof(uint32_t) - 1)) != 0 || size < minsize))
    {
      priv->buf = NULL;
      return -EINVAL;
    }

  priv->buf     = addr;
  priv->bufsize = size & ~(sizeof(uint32_t) - 1);
  return OK;
}

/****************************************************************************
 * Name: stm32_dcmi_validate_frame_setting
 *
 * Description:
 *   Any size, in JPEG or in one of the formats of two bytes per pixel.  A
 *   line of these must be a whole number of words.
 *
 ****************************************************************************/

static int stm32_dcmi_validate_frame_setting(struct imgdata_s *data,
                                             uint8_t nr_datafmts,
                                             imgdata_format_t *datafmts,
                                             imgdata_interval_t *interval)
{
  const imgdata_format_t *fmt = &datafmts[IMGDATA_FMT_MAIN];

  if (nr_datafmts != 1)
    {
      return -ENOTSUP;
    }

  if (fmt->width == 0 || fmt->height == 0)
    {
      return -EINVAL;
    }

  switch (fmt->pixelformat)
    {
      case IMGDATA_PIX_FMT_RGB565:
      case IMGDATA_PIX_FMT_RGB565X:
      case IMGDATA_PIX_FMT_YUYV:
      case IMGDATA_PIX_FMT_UYVY:
        break;

      case IMGDATA_PIX_FMT_JPEG:
        return OK;

      default:
        return -EINVAL;
    }

  if (fmt->width % 2 != 0 || fmt->width * DCMI_BPP > DCMI_MAXBLOCK)
    {
      return -EINVAL;
    }

  return OK;
}

/****************************************************************************
 * Name: stm32_dcmi_start_capture
 ****************************************************************************/

static int stm32_dcmi_start_capture(struct imgdata_s *data,
                                    uint8_t nr_datafmts,
                                    imgdata_format_t *datafmts,
                                    imgdata_interval_t *interval,
                                    imgdata_capture_t callback, void *arg)
{
  struct stm32_dcmi_s *priv = (struct stm32_dcmi_s *)data;
  uint32_t linesize = datafmts[IMGDATA_FMT_MAIN].width * DCMI_BPP;
  irqstate_t flags;
  int ret;

  if (priv->buf == NULL)
    {
      return -EINVAL;
    }

  ret = stm32_dcmi_validate_frame_setting(data, nr_datafmts, datafmts,
                                          interval);
  if (ret < 0)
    {
      return ret;
    }

  flags = enter_critical_section();

  /* One block for the frame, or blocks of whole lines */

  priv->size  = linesize * datafmts[IMGDATA_FMT_MAIN].height;
  priv->chunk = priv->size;
  if (priv->size > DCMI_MAXBLOCK)
    {
      priv->chunk = DCMI_MAXBLOCK / linesize * linesize;
    }

  priv->jpeg      = datafmts[IMGDATA_FMT_MAIN].pixelformat ==
                    IMGDATA_PIX_FMT_JPEG;
  priv->callback  = callback;
  priv->arg       = arg;
  priv->retries   = 0;
  priv->synced    = false;
  priv->streaming = true;

  stm32_dcmi_arm(priv);

  leave_critical_section(flags);
  return OK;
}

/****************************************************************************
 * Name: stm32_dcmi_stop_capture
 *
 * Description:
 *   Stop at once.  It may come from the callback.
 *
 ****************************************************************************/

static int stm32_dcmi_stop_capture(struct imgdata_s *data)
{
  struct stm32_dcmi_s *priv = (struct stm32_dcmi_s *)data;
  irqstate_t flags;

  flags = enter_critical_section();
  priv->streaming = false;
  priv->buf       = NULL;
  stm32_dcmi_halt(priv);
  leave_critical_section(flags);
  return OK;
}

/****************************************************************************
 * Public Functions
 ****************************************************************************/

/****************************************************************************
 * Name: stm32_dcmi_initialize
 ****************************************************************************/

struct imgdata_s *stm32_dcmi_initialize(void)
{
  return &g_dcmi.data;
}
