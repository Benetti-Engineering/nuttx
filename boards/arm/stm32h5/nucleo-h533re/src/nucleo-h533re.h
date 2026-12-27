/****************************************************************************
 * boards/arm/stm32h5/nucleo-h533re/src/nucleo-h533re.h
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

#ifndef __BOARDS_ARM_STM32H5_NUCLEO_H533RE_SRC_NUCLEO_H533RE_H
#define __BOARDS_ARM_STM32H5_NUCLEO_H533RE_SRC_NUCLEO_H533RE_H

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>
#include <nuttx/compiler.h>
#include <stdint.h>

#include "stm32_gpio.h"

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/* Configuration ************************************************************/

#define HAVE_RTC_DRIVER       1

/* Check if we can support the RTC driver */

#if !defined(CONFIG_RTC) || !defined(CONFIG_RTC_DRIVER)
#  undef HAVE_RTC_DRIVER
#endif

/* Check if we can support the SDMMC1 slot */

#define HAVE_SDMMC            1

#if !defined(CONFIG_STM32_SDMMC1) || !defined(CONFIG_MMCSD_SDIO)
#  undef HAVE_SDMMC
#endif

/* Check if we can register the internal flash MTD devices */

#define HAVE_PROGMEM_MTD      1

#if !defined(CONFIG_STM32_PROGMEM) || !defined(CONFIG_MTD_PROGMEM) || \
    !defined(CONFIG_MTD_PARTITION)
#  undef HAVE_PROGMEM_MTD
#endif

#if defined(HAVE_PROGMEM_MTD) || defined(CONFIG_STM32_EDATA)
#  define HAVE_FLASH_MTD      1
#endif

/* Check if we can register an external W25QxxxJV flash on OCTOSPI1 */

#define HAVE_W25QXXXJV        1

#if !defined(CONFIG_STM32_QSPI1) || !defined(CONFIG_MTD_W25QXXXJV)
#  undef HAVE_W25QXXXJV
#endif

/* Check if we can support the USB host */

#define HAVE_USBHOST          1

#if !defined(CONFIG_STM32_USBFS_HOST) || !defined(CONFIG_USBHOST)
#  undef HAVE_USBHOST
#endif

/* Check if we can register the backup SRAM files */

#define HAVE_BBSRAM           1

#if !defined(CONFIG_STM32_BBSRAM)
#  undef HAVE_BBSRAM
#endif

/* Check if we can support the capture drivers */

#define HAVE_CAPTURE          1

#if !defined(CONFIG_CAPTURE) || !defined(CONFIG_STM32_TIMX_CAP)
#  undef HAVE_CAPTURE
#endif

/* I3C controllers */

#if defined(CONFIG_STM32_I3C1) || defined(CONFIG_STM32_I3C2)
#  define HAVE_I3C            1
#endif

/* Check if we can register the I2S2 character device */

#define HAVE_I2SCHAR          1

#if !defined(CONFIG_STM32_I2S2) || !defined(CONFIG_AUDIO_I2SCHAR)
#  undef HAVE_I2SCHAR
#endif

/* Check if we can support the camera (DCMI and a sensor on I2C2) */

#define HAVE_CAMERA           1

#if !defined(CONFIG_STM32_DCMI) || !defined(CONFIG_VIDEO_STREAM) || \
    !defined(CONFIG_STM32_I2C2) || \
    (!defined(CONFIG_VIDEO_OV2640_SENSOR) && !defined(CONFIG_VIDEO_GC0308))
#  undef HAVE_CAMERA
#endif

/* Check if we can register the PSSI character device */

#define HAVE_PSSI             1

#if !defined(CONFIG_STM32_PSSI)
#  undef HAVE_PSSI
#endif

/* Check if we can register the HDMI-CEC driver */

#define HAVE_CEC              1

#if !defined(CONFIG_STM32_CEC) || !defined(CONFIG_CEC)
#  undef HAVE_CEC
#endif

/* Check if we can register the UCPD1 Type-C port */

#define HAVE_UCPD             1

#if !defined(CONFIG_STM32_UCPD1) || !defined(CONFIG_USBMISC_TYPEC)
#  undef HAVE_UCPD
#endif

/* NUCLEO-H533RE GPIOs ******************************************************/

/* LED  I/O  Color
 * LD2  PA5  Green
 * - When the I/O is HIGH, the LED is on.
 * - When the I/O is LOW, the LED is off
 */

#define GPIO_LD2        (GPIO_OUTPUT | GPIO_PUSHPULL | GPIO_SPEED_2MHZ | \
                         GPIO_OUTPUT_CLEAR | GPIO_PORTA | GPIO_PIN5)

/* Button definitions *******************************************************/

/* B1 USER: the user button is connected to the I/O PC13 of the STM32
 * microcontroller.
 */

#define MIN_IRQBUTTON   BUTTON_USER
#define MAX_IRQBUTTON   BUTTON_USER
#define NUM_IRQBUTTONS  1

#define GPIO_BTN_USER   (GPIO_INPUT | GPIO_FLOAT | GPIO_EXTI | \
                         GPIO_PORTC | GPIO_PIN13)

/****************************************************************************
 * Public Types
 ****************************************************************************/

/****************************************************************************
 * Public Data
 ****************************************************************************/

#ifndef __ASSEMBLY__

/****************************************************************************
 * Public Function Prototypes
 ****************************************************************************/

/****************************************************************************
 * Name: stm32_bringup
 *
 * Description:
 *   Perform architecture-specific initialization
 *
 *   CONFIG_BOARD_LATE_INITIALIZE=y :
 *     Called from board_late_initialize().
 *
 ****************************************************************************/

int stm32_bringup(void);

/****************************************************************************
 * Name: stm32_spiinitialize
 *
 * Description:
 *   Called to initialize the enabled SPI buses and to configure their chip
 *   select GPIO pins.
 *
 ****************************************************************************/

#ifdef CONFIG_STM32_SPI
void stm32_spiinitialize(void);

/****************************************************************************
 * Name: stm32_spiregister
 *
 * Description:
 *   Called to register the SPI character drivers (/dev/spiN) of the
 *   initialized SPI buses.
 *
 ****************************************************************************/

#ifdef CONFIG_SPI_DRIVER
void stm32_spiregister(void);
#endif
#endif /* CONFIG_STM32_SPI */

/****************************************************************************
 * Name: stm32_adc_setup
 *
 * Description:
 *   Initialize ADC and register the ADC driver.
 *
 ****************************************************************************/

#ifdef CONFIG_ADC
int stm32_adc_setup(void);
#endif

/****************************************************************************
 * Name: stm32_dac_setup
 *
 * Description:
 *   Initialize DAC and register the DAC driver.
 *
 ****************************************************************************/

#ifdef CONFIG_DAC
int stm32_dac_setup(void);
#endif

/****************************************************************************
 * Name: stm32_dts_setup
 *
 * Description:
 *   Initialize and register the digital temperature sensor driver.
 *
 ****************************************************************************/

#ifdef CONFIG_STM32_DTS
int stm32_dts_setup(int devno);
#endif

/****************************************************************************
 * Name: stm32_pwm_setup
 *
 * Description:
 *   Initialize PWM and register the PWM devices.
 *
 ****************************************************************************/

#ifdef CONFIG_PWM
int stm32_pwm_setup(void);
#endif

/****************************************************************************
 * Name: stm32_sdmmc_setup
 *
 * Description:
 *   Initialize the SDMMC1 slot and bind it to the MMC/SD driver.
 *
 ****************************************************************************/

#ifdef HAVE_SDMMC
int stm32_sdmmc_setup(void);
#endif

/****************************************************************************
 * Name: stm32_flash_setup
 *
 * Description:
 *   Register the internal flash MTD devices (/dev/progmem0, /dev/edata0).
 *
 ****************************************************************************/

#ifdef HAVE_FLASH_MTD
int stm32_flash_setup(void);
#endif

/****************************************************************************
 * Name: stm32_w25qxxxjv_setup
 *
 * Description:
 *   Register an external W25QxxxJV flash on OCTOSPI1 as /dev/qspiflash0.
 *
 ****************************************************************************/

#ifdef HAVE_W25QXXXJV
int stm32_w25qxxxjv_setup(void);
#endif

/****************************************************************************
 * Name: stm32_qspixip_initialize
 *
 * Description:
 *   Map the OCTOSPI1 flash at 0x90000000 and return the MTD device to
 *   register in place of the W25QXXXJV one.
 *
 ****************************************************************************/

#if defined(HAVE_W25QXXXJV) && defined(CONFIG_NUCLEO_H533RE_QSPI_XIP)
struct qspi_dev_s;
struct mtd_dev_s;
FAR struct mtd_dev_s *stm32_qspixip_initialize(FAR struct qspi_dev_s *qspi,
                                               FAR struct mtd_dev_s *lower);
#endif

/****************************************************************************
 * Name: stm32_usbhost_initialize
 *
 * Description:
 *   Initialize the USB host and start enumerating the connected devices.
 *
 ****************************************************************************/

#ifdef HAVE_USBHOST
int stm32_usbhost_initialize(void);
#endif

/****************************************************************************
 * Name: stm32_bbsram_setup
 *
 * Description:
 *   Register the backup SRAM files /dev/bbsram0 and /dev/bbsram1.
 *
 ****************************************************************************/

#ifdef HAVE_BBSRAM
int stm32_bbsram_setup(void);
#endif

/****************************************************************************
 * Name: stm32_i3c_setup
 *
 * Description:
 *   Initialize the I3C controllers and register their character drivers.
 *
 ****************************************************************************/

#ifdef HAVE_I3C
int stm32_i3c_setup(void);
#endif

/****************************************************************************
 * Name: stm32_i2schar_setup
 *
 * Description:
 *   Register I2S2 as the I2S character device /dev/i2schar<minor>.
 *
 ****************************************************************************/

#ifdef HAVE_I2SCHAR
int stm32_i2schar_setup(int minor);
#endif

/****************************************************************************
 * Name: stm32_camera_setup
 *
 * Description:
 *   Register the DCMI and the camera sensor with the V4L2 capture driver.
 *
 ****************************************************************************/

#ifdef HAVE_CAMERA
int stm32_camera_setup(void);
#endif

/****************************************************************************
 * Name: stm32_pssi_setup
 *
 * Description:
 *   Register the PSSI as the character device /dev/pssi0.
 *
 ****************************************************************************/

#ifdef HAVE_PSSI
int stm32_pssi_setup(void);
#endif

/****************************************************************************
 * Name: stm32_cec_setup
 *
 * Description:
 *   Register the HDMI-CEC driver as /dev/cec0.
 *
 ****************************************************************************/

#ifdef HAVE_CEC
int stm32_cec_setup(void);
#endif

/****************************************************************************
 * Name: stm32_ucpd_setup
 *
 * Description:
 *   Initialize UCPD1 and register it as /dev/typec0.
 *
 ****************************************************************************/

#ifdef HAVE_UCPD
int stm32_ucpd_setup(void);
#endif

#endif /* __ASSEMBLY__ */
#endif /* __BOARDS_ARM_STM32H5_NUCLEO_H533RE_SRC_NUCLEO_H533RE_H */
