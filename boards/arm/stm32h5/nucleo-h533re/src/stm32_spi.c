/****************************************************************************
 * boards/arm/stm32h5/nucleo-h533re/src/stm32_spi.c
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

#include <stdint.h>
#include <inttypes.h>
#include <stdbool.h>
#include <nuttx/debug.h>
#include <errno.h>

#include <nuttx/spi/spi.h>
#include <nuttx/spi/spi_transfer.h>
#include <arch/board/board.h>

#include "chip.h"
#include "stm32.h"
#include "nucleo-h533re.h"

#ifdef CONFIG_STM32_SPI

/****************************************************************************
 * Private Types
 ****************************************************************************/

struct stm32_spibus_s
{
  int      bus;  /* SPI bus number */
  uint32_t nss;  /* Chip select GPIO */
};

/****************************************************************************
 * Private Data
 ****************************************************************************/

static const struct stm32_spibus_s g_spibuses[] =
{
#ifdef CONFIG_STM32_SPI1
  { 1, GPIO_SPI1_NSS },
#endif
#ifdef CONFIG_STM32_SPI2
  { 2, GPIO_SPI2_NSS },
#endif
#ifdef CONFIG_STM32_SPI3
  { 3, GPIO_SPI3_NSS },
#endif
#ifdef CONFIG_STM32_SPI4
  { 4, GPIO_SPI4_NSS },
#endif
};

#define NSPIBUSES (sizeof(g_spibuses) / sizeof(g_spibuses[0]))

static struct spi_dev_s *g_spidevs[NSPIBUSES];

/****************************************************************************
 * Public Functions
 ****************************************************************************/

/****************************************************************************
 * Name: stm32_spiregister
 *
 * Description:
 *   Called to register the SPI character drivers (/dev/spiN) of the
 *   initialized SPI buses.
 *
 ****************************************************************************/

#ifdef CONFIG_SPI_DRIVER
void stm32_spiregister(void)
{
  int ret;
  int i;

  for (i = 0; i < NSPIBUSES; i++)
    {
      if (g_spidevs[i] != NULL)
        {
          ret = spi_register(g_spidevs[i], g_spibuses[i].bus);
          if (ret < 0)
            {
              spierr("ERROR: Failed to register driver of SPI port %d\n",
                     g_spibuses[i].bus);
            }
        }
    }
}
#endif

/****************************************************************************
 * Name: stm32_spiinitialize
 *
 * Description:
 *   Called to initialize the enabled SPI buses and to configure their chip
 *   select GPIO pins.
 *
 ****************************************************************************/

void stm32_spiinitialize(void)
{
  int i;

  /* NOTE: Clocking of the SPI buses was already provided in stm32_rcc.c
   *       and the SCK, MISO and MOSI pins are configured by the SPI
   *       driver.  Here, we only initialize the chip select pins unique to
   *       the board architecture.
   */

  for (i = 0; i < NSPIBUSES; i++)
    {
      stm32_configgpio(g_spibuses[i].nss);

      g_spidevs[i] = stm32_spibus_initialize(g_spibuses[i].bus);
      if (g_spidevs[i] == NULL)
        {
          spierr("ERROR: Failed to initialize SPI port %d\n",
                 g_spibuses[i].bus);
        }
    }
}

/****************************************************************************
 * Name:  stm32_spi1/2/3/4select and stm32_spi1/2/3/4status
 *
 * Description:
 *   The external functions, stm32_spi1/2/3/4select and
 *   stm32_spi1/2/3/4status must be provided by board-specific logic.  They
 *   are implementations of the select and status methods of the SPI
 *   interface defined by struct spi_ops_s (see include/nuttx/spi/spi.h).
 *   All other methods (including stm32_spibus_initialize()) are provided by
 *   common STM32 logic.
 *
 ****************************************************************************/

#ifdef CONFIG_STM32_SPI1
void stm32_spi1select(struct spi_dev_s *dev, uint32_t devid, bool selected)
{
  spiinfo("devid: %08" PRIx32 " CS: %s\n", devid,
          selected ? "assert" : "de-assert");

  stm32_gpiowrite(GPIO_SPI1_NSS, !selected);
}

uint8_t stm32_spi1status(struct spi_dev_s *dev, uint32_t devid)
{
  return 0;
}
#endif

#ifdef CONFIG_STM32_SPI2
void stm32_spi2select(struct spi_dev_s *dev, uint32_t devid, bool selected)
{
  spiinfo("devid: %08" PRIx32 " CS: %s\n", devid,
          selected ? "assert" : "de-assert");

  stm32_gpiowrite(GPIO_SPI2_NSS, !selected);
}

uint8_t stm32_spi2status(struct spi_dev_s *dev, uint32_t devid)
{
  return 0;
}
#endif

#ifdef CONFIG_STM32_SPI3
void stm32_spi3select(struct spi_dev_s *dev, uint32_t devid, bool selected)
{
  spiinfo("devid: %08" PRIx32 " CS: %s\n", devid,
          selected ? "assert" : "de-assert");

  stm32_gpiowrite(GPIO_SPI3_NSS, !selected);
}

uint8_t stm32_spi3status(struct spi_dev_s *dev, uint32_t devid)
{
  return 0;
}
#endif

#ifdef CONFIG_STM32_SPI4
void stm32_spi4select(struct spi_dev_s *dev, uint32_t devid, bool selected)
{
  spiinfo("devid: %08" PRIx32 " CS: %s\n", devid,
          selected ? "assert" : "de-assert");

  stm32_gpiowrite(GPIO_SPI4_NSS, !selected);
}

uint8_t stm32_spi4status(struct spi_dev_s *dev, uint32_t devid)
{
  return 0;
}
#endif

/****************************************************************************
 * Name: stm32_spi1/2/3/4cmddata
 *
 * Description:
 *   Set or clear the SH1101A A0 or SD1306 D/C n bit to select data (true)
 *   or command (false).  No such device is wired on this board.
 *
 ****************************************************************************/

#ifdef CONFIG_SPI_CMDDATA
#ifdef CONFIG_STM32_SPI1
int stm32_spi1cmddata(struct spi_dev_s *dev, uint32_t devid, bool cmd)
{
  return -ENODEV;
}
#endif

#ifdef CONFIG_STM32_SPI2
int stm32_spi2cmddata(struct spi_dev_s *dev, uint32_t devid, bool cmd)
{
  return -ENODEV;
}
#endif

#ifdef CONFIG_STM32_SPI3
int stm32_spi3cmddata(struct spi_dev_s *dev, uint32_t devid, bool cmd)
{
  return -ENODEV;
}
#endif

#ifdef CONFIG_STM32_SPI4
int stm32_spi4cmddata(struct spi_dev_s *dev, uint32_t devid, bool cmd)
{
  return -ENODEV;
}
#endif
#endif /* CONFIG_SPI_CMDDATA */

/****************************************************************************
 * Name: stm32_spi1/2/3/4register
 *
 * Description:
 *   Register a media change callback.  There is no SPI card slot, and hence
 *   no card detect signal, on this board.
 *
 ****************************************************************************/

#ifdef CONFIG_SPI_CALLBACK
#ifdef CONFIG_STM32_SPI1
int stm32_spi1register(struct spi_dev_s *dev, spi_mediachange_t callback,
                       void *arg)
{
  return -ENOSYS;
}
#endif

#ifdef CONFIG_STM32_SPI2
int stm32_spi2register(struct spi_dev_s *dev, spi_mediachange_t callback,
                       void *arg)
{
  return -ENOSYS;
}
#endif

#ifdef CONFIG_STM32_SPI3
int stm32_spi3register(struct spi_dev_s *dev, spi_mediachange_t callback,
                       void *arg)
{
  return -ENOSYS;
}
#endif

#ifdef CONFIG_STM32_SPI4
int stm32_spi4register(struct spi_dev_s *dev, spi_mediachange_t callback,
                       void *arg)
{
  return -ENOSYS;
}
#endif
#endif /* CONFIG_SPI_CALLBACK */

#endif /* CONFIG_STM32_SPI */
