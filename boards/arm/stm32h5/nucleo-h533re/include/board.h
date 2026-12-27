/****************************************************************************
 * boards/arm/stm32h5/nucleo-h533re/include/board.h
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

#ifndef __BOARDS_ARM_STM32H5_NUCLEO_H533RE_INCLUDE_BOARD_H
#define __BOARDS_ARM_STM32H5_NUCLEO_H533RE_INCLUDE_BOARD_H

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>
#ifndef __ASSEMBLY__
#  include <stdint.h>
#endif

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/* Clocking *****************************************************************/

/* The Nucleo-H533RE supports using a HSE crystal (X3), but it is not
 * populated by default, so this configuration runs off the 32 MHz HSI
 * clock.
 *
 *    System Clock Source : PLL1
 *    SYSCLK Freq (MHz)   : 250
 *    HCLK Freq   (MHz)   : 250
 *    PLL1 Freq   (MHz)   : 250
 *    Flash Latency (WS)  : 5
 *
 * NOTE : The STM32H5 requires PLL1P to be configured, as this is used as the
 * system clock source. A custom clock config function must be supplied to
 * use a different system clock source.
 */

#define STM32_SYSCLK_FREQUENCY   250000000ul
#define STM32_LSI_FREQUENCY      32000
#define STM32_LSE_FREQUENCY      32768

#define STM32_BOARD_USEHSI       1
#define STM32_BOARD_HSIDIV       RCC_CR_HSIDIV(1)
#define STM32_HSI_FREQUENCY      32000000ul

/* PLL1 config: Used to generate system clock
 *  PLL1DIVR expects N, P, Q, and R should be defined.
 *  With HSI Freq = 32 MHz, this gives 250 MHz pll1_y_ck output
 */

#define STM32_PLLCFG_PLL1CFG      (RCC_PLL1CFGR_PLL1SRC_HSI  | \
                                   RCC_PLL1CFGR_PLL1RGE_4_8M | \
                                   RCC_PLL1CFGR_PLL1M(8) | \
                                   RCC_PLL1CFGR_PLL1PEN | \
                                   RCC_PLL1CFGR_PLL1QEN | \
                                   RCC_PLL1CFGR_PLL1REN)
#define STM32_PLLCFG_PLL1N         RCC_PLL1DIVR_PLL1N(125)
#define STM32_PLLCFG_PLL1P         RCC_PLL1DIVR_PLL1P(2)
#define STM32_PLLCFG_PLL1Q         RCC_PLL1DIVR_PLL1Q(4)
#define STM32_PLLCFG_PLL1R         RCC_PLL1DIVR_PLL1R(2)
#define STM32_PLLCFG_PLL1DIVR     (STM32_PLLCFG_PLL1N | \
                                   STM32_PLLCFG_PLL1P | \
                                   STM32_PLLCFG_PLL1Q | \
                                   STM32_PLLCFG_PLL1R)

#define STM32_VCO1_FRQ            ((STM32_HSI_FREQUENCY / 8) * 125)
#define STM32_PLL1P_FREQUENCY     (STM32_VCO1_FRQ / 2)
#define STM32_PLL1Q_FREQUENCY     (STM32_VCO1_FRQ / 4)
#define STM32_PLL1R_FREQUENCY     (STM32_VCO1_FRQ / 2)

/* PLL2 config: Needed to use 2 ADC at max speed. */

#define STM32_PLLCFG_PLL2CFG      (RCC_PLL2CFGR_PLL2SRC_HSI | \
                                   RCC_PLL2CFGR_PLL2RGE_4_8M | \
                                   RCC_PLL2CFGR_PLL2M(8) | \
                                   RCC_PLL2CFGR_PLL2REN)
#define STM32_PLLCFG_PLL2N         RCC_PLL2DIVR_PLL2N(75)
#define STM32_PLLCFG_PLL2R         RCC_PLL2DIVR_PLL2R(4)
#define STM32_PLLCFG_PLL2DIVR     (STM32_PLLCFG_PLL2N | \
                                   STM32_PLLCFG_PLL2R)

#define STM32_VCO2_FRQ            ((STM32_HSI_FREQUENCY / 8) * 75)
#define STM32_PLL2R_FREQUENCY     (STM32_VCO2_FRQ / 4)

/* PLL3 config: I2S2 kernel clock, only with I2S2.
 *   HSI 32 MHz / 25 = 1.28 MHz, VCO (medium range) x192 = 245.76 MHz,
 *   PLL3P = VCO / 2 = 122.88 MHz = 2560 x 48 kHz
 * gives exact 8, 16, 32, 48 and 96 kHz sample rates; 44.1 kHz is 1.05 %
 * low (43.64 kHz).
 */

#ifdef CONFIG_STM32_I2S2
#  define STM32_PLLCFG_PLL3CFG    (RCC_PLL3CFGR_PLL3SRC_HSI | \
                                   RCC_PLL3CFGR_PLL3RGE_1_2M | \
                                   RCC_PLL3CFGR_PLL3VCOSEL | \
                                   RCC_PLL3CFGR_PLL3M(25) | \
                                   RCC_PLL3CFGR_PLL3PEN)
#  define STM32_PLLCFG_PLL3N       RCC_PLL3DIVR_PLL3N(192)
#  define STM32_PLLCFG_PLL3P       RCC_PLL3DIVR_PLL3P(2)
#  define STM32_PLLCFG_PLL3DIVR   (STM32_PLLCFG_PLL3N | \
                                   STM32_PLLCFG_PLL3P)

#  define STM32_VCO3_FRQ          ((STM32_HSI_FREQUENCY / 25) * 192)
#  define STM32_PLL3P_FREQUENCY   (STM32_VCO3_FRQ / 2)
#endif

/* Enable CLK48; get it from HSI48.  The SAES needs the RNG kernel clock */

#if defined(CONFIG_STM32_USBFS) || defined(CONFIG_STM32_RNG) || \
    defined(CONFIG_STM32_SAES)
#  define STM32_USE_CLK48       1
#endif

#if defined(CONFIG_STM32_USBFS)
#  define STM32_CLKUSB_SEL      RCC_CCIPR4_USBSEL_HSI48KERCK
#  define STM32_HSI48_SYNCSRC   SYNCSRC_USB
#else
#  define STM32_HSI48_SYNCSRC   SYNCSRC_NONE
#endif

#if defined(CONFIG_STM32_RNG) || defined(CONFIG_STM32_SAES)
#  define STM32_CLKRNG_SEL      RCC_CCIPR5_RNGSEL_HSI48KERCK
#endif

/* Enable LSE (for the RTC) */

#define STM32_USE_LSE           1

/* Configure the HCLK divisor (for the AHB bus, core, memory, and DMA */

#define STM32_RCC_CFGR2_HPRE    RCC_CFGR2_HPRE_SYSCLK      /* HCLK  = SYSCLK / 1 */
#define STM32_HCLK_FREQUENCY    STM32_SYSCLK_FREQUENCY

/* Configure the APB1 prescaler */

#define STM32_RCC_CFGR2_PPRE1     RCC_CFGR2_PPRE1_HCLK1d2      /* PCLK1 = HCLK / 2 */
#define STM32_PCLK1_FREQUENCY    (STM32_HCLK_FREQUENCY / 2)

#define STM32_TIM2_CLKIN    (2 * STM32_PCLK1_FREQUENCY)
#define STM32_TIM3_CLKIN    (2 * STM32_PCLK1_FREQUENCY)
#define STM32_TIM4_CLKIN    (2 * STM32_PCLK1_FREQUENCY)
#define STM32_TIM5_CLKIN    (2 * STM32_PCLK1_FREQUENCY)
#define STM32_TIM6_CLKIN    (2 * STM32_PCLK1_FREQUENCY)
#define STM32_TIM7_CLKIN    (2 * STM32_PCLK1_FREQUENCY)
#define STM32_TIM12_CLKIN   (2 * STM32_PCLK1_FREQUENCY)
#define STM32_LPTIM2_CLKIN  (STM32_PCLK1_FREQUENCY)

/* Configure the APB2 prescaler */

#define STM32_RCC_CFGR2_PPRE2    RCC_CFGR2_PPRE2_HCLK1       /* PCLK2 = HCLK / 1 */
#define STM32_PCLK2_FREQUENCY   (STM32_HCLK_FREQUENCY / 1)

#define STM32_TIM1_CLKIN   (STM32_PCLK2_FREQUENCY)
#define STM32_TIM8_CLKIN   (STM32_PCLK2_FREQUENCY)
#define STM32_TIM15_CLKIN  (STM32_PCLK2_FREQUENCY)

/* Configure the APB3 prescaler */

#define STM32_RCC_CFGR2_PPRE3     RCC_CFGR2_PPRE3_HCLK1      /* PCLK3 = HCLK / 1 */
#define STM32_PCLK3_FREQUENCY    (STM32_HCLK_FREQUENCY / 1)

#define STM32_LPTIM1_CLKIN  (STM32_PCLK3_FREQUENCY)

/* I2C kernel clocks: the reset default PCLK1 (I2C1, I2C2) and PCLK3
 * (I2C3, I2C4).  Select another with STM32_RCC_CCIPR4_I2CnSEL.
 */

#define STM32_I2C1_FREQUENCY  STM32_PCLK1_FREQUENCY
#define STM32_I2C2_FREQUENCY  STM32_PCLK1_FREQUENCY
#define STM32_I2C3_FREQUENCY  STM32_PCLK3_FREQUENCY
#define STM32_I2C4_FREQUENCY  STM32_PCLK3_FREQUENCY

/* I3C kernel clocks: PCLK1 (125 MHz) for I3C1 and PCLK3 (250 MHz) for
 * I3C2.  At 250 MHz the 8-bit timing fields limit legacy I2C on a mixed
 * bus to about 1 MHz (FM+); at 125 MHz down to about 400 kHz (FM).
 */

#define STM32_RCC_CCIPR4_I3C1SEL  RCC_CCIPR4_I3C1SEL_RCCPCLK1
#define STM32_I3C1_FREQUENCY      STM32_PCLK1_FREQUENCY
#define STM32_RCC_CCIPR4_I3C2SEL  RCC_CCIPR4_I3C2SEL_RCCPCLK3
#define STM32_I3C2_FREQUENCY      STM32_PCLK3_FREQUENCY

/* LED definitions **********************************************************/

/* The Nucleo-H533RE has one user controllable LED, LD2 a Green LED
 * connected to PA5.
 *
 * If CONFIG_ARCH_LEDS is not defined, then the user can control the LED
 * in any way.
 * The following definition is used to access the LED.
 */

/* LED index values for use with board_userled() */

#define BOARD_LED1        0
#define BOARD_NLEDS       1

#define BOARD_LED_GREEN   BOARD_LED1

/* LED bits for use with board_userled_all() */

#define BOARD_LED1_BIT    (1 << BOARD_LED1)

/* If CONFIG_ARCH_LEDS is defined, the usage by the board port is defined in
 * include/board.h and src/stm32_autoleds.c. The LED is used to encode OS-
 * related events as follows:
 *
 *   SYMBOL                Meaning                   LED state
 *                                                   Green
 *   -------------------  -----------------------  -----------
 */

#define LED_STARTED        0 /* NuttX has been started   OFF      */
#define LED_HEAPALLOCATE   0 /* Heap has been allocated  OFF      */
#define LED_IRQSENABLED    0 /* Interrupts enabled       OFF      */
#define LED_STACKCREATED   1 /* Idle stack created       ON       */
#define LED_INIRQ          2 /* In an interrupt          N/C      */
#define LED_SIGNAL         2 /* In a signal handler      N/C      */
#define LED_ASSERTION      2 /* An assertion failed      N/C      */
#define LED_PANIC          3 /* The system has crashed   Blinking */

/* Thus if the Green LED is statically on, NuttX has successfully booted and
 * is, apparently, running normally.  If the Green LED is flashing at
 * approximately 2Hz, then a fatal error has been detected and the system
 * has halted.
 */

/* Button definitions *******************************************************/

/* The Nucleo-H533RE supports one button:  Pushbutton B1, labeled "User", is
 * connected to GPIO PC13.
 * A high value will be sensed when the button is pressed.
 */

#define BUTTON_USER        0
#define NUM_BUTTONS        1
#define BUTTON_USER_BIT    (1 << BUTTON_USER)

/* Alternate function pin selections ****************************************/

/* The pin assignments below follow the default solder bridge configuration
 * of the MB1814 board.  Signals are named after the ARDUINO(R) Uno V3 (Dx,
 * Ax) and ST morpho (CN7, CN10) connectors that expose them.  Several
 * functions share a pin, so not all of them can be enabled at the same time:
 *
 *   PA5         LD2, SPI1_SCK, DAC1_OUT2
 *   PB6, PB7    I2C1, I3C1, LPUART1, TIM4 capture, FDCAN1_TX (PB7)
 *   PB3         TIM2_CH2, I2C2_SDA
 *   PB10        I2C2_SCL, OCTOSPI1_NCS
 *   PB13        SPI2, I2S2, USART3_CTS, FDCAN2_TX, UCPD1_CC1
 *   PB14, PB15  USART1, SPI2, I2S2, TIM12_CH1 (PB14), UCPD1_CC2 (PB14)
 *   PA0, PA1    ADC1, SPI4, OCTOSPI1_IO3 (PA1)
 *   PB0, PB1    ADC1, OCTOSPI1_IO1/IO0
 *   PC0, PC1    ADC1, SPI4
 *   PC6         USART6_TX, TIM8_CH1, I2S2_MCK
 *   PC9         SPI1 CS, I2C3_SDA, SDMMC1_D1
 *   PC10..PC12  USART3, UART4, UART5_TX, SPI3, SDMMC1, I3C2 (PC10, PC11),
 *               TIM15_CH1 (PC12)
 *   PD2         UART5_RX, SPI3 CS, SDMMC1_CMD
 *   PA15        UART4_RTS, CEC
 */

/* USART2 (Nucleo Virtual Console): connected to the on-board ST-LINK */

#define GPIO_USART2_RX   GPIO_USART2_RX_1    /* PA3 */
#define GPIO_USART2_TX   GPIO_USART2_TX_1    /* PA2 */

/* USART1: Arduino D0 (RX) and D1 (TX).  The RS-485 driver enable output
 * is on Arduino D2, as on RS-485 shields.
 */

#define GPIO_USART1_RX   GPIO_USART1_RX_3    /* PB15 */
#define GPIO_USART1_TX   GPIO_USART1_TX_4    /* PB14 */
#define GPIO_USART1_RS485_DIR (GPIO_OUTPUT | GPIO_PUSHPULL | \
                               GPIO_SPEED_50MHZ | GPIO_OUTPUT_CLEAR | \
                               GPIO_PORTC | GPIO_PIN8)

/* USART3: ST morpho CN7-1 (TX), CN7-2 (RX), CN10-30 (CTS) and CN10-28
 * (RTS).  In RS-485 mode the RTS pin is the driver enable output instead.
 */

#define GPIO_USART3_TX   GPIO_USART3_TX_2      /* PC10 */
#define GPIO_USART3_RX   GPIO_USART3_RX_3      /* PC11 */
#define GPIO_USART3_CTS  GPIO_USART3_CTS_1     /* PB13 */
#define GPIO_USART3_RTS  GPIO_USART3_RTS_DE_1  /* PB14 */
#define GPIO_USART3_RS485_DIR (GPIO_OUTPUT | GPIO_PUSHPULL | \
                               GPIO_SPEED_50MHZ | GPIO_OUTPUT_CLEAR | \
                               GPIO_PORTB | GPIO_PIN14)

/* UART4: ST morpho CN7-1 (TX), CN7-2 (RX), CN7-34 (CTS) and CN7-17
 * (RTS)
 */

#define GPIO_UART4_TX    GPIO_UART4_TX_4      /* PC10 */
#define GPIO_UART4_RX    GPIO_UART4_RX_4      /* PC11 */
#define GPIO_UART4_CTS   GPIO_UART4_CTS_1     /* PB0 */
#define GPIO_UART4_RTS   GPIO_UART4_RTS_DE_1  /* PA15 */

/* UART5: ST morpho CN7-3 (TX), CN7-4 (RX), CN10-17 (CTS) and CN10-33
 * (RTS)
 */

#define GPIO_UART5_TX    GPIO_UART5_TX_4      /* PC12 */
#define GPIO_UART5_RX    GPIO_UART5_RX_4      /* PD2 */
#define GPIO_UART5_CTS   GPIO_UART5_CTS_1     /* PC9 */
#define GPIO_UART5_RTS   GPIO_UART5_RTS_DE_1  /* PC8 */

/* USART6: Arduino D9 (TX) and D8 (RX) */

#define GPIO_USART6_TX   GPIO_USART6_TX_2    /* PC6 */
#define GPIO_USART6_RX   GPIO_USART6_RX_2    /* PC7 */

/* LPUART1: Arduino D15 (TX) and D14 (RX) */

#define GPIO_LPUART1_TX  GPIO_LPUART1_TX_4   /* PB6 */
#define GPIO_LPUART1_RX  GPIO_LPUART1_RX_2   /* PB7 */

/* I2C1: Arduino D15 (SCL) and D14 (SDA) */

#define GPIO_I2C1_SCL    GPIO_I2C1_SCL_1     /* PB6 */
#define GPIO_I2C1_SDA    GPIO_I2C1_SDA_1     /* PB7 */

/* I2C2: Arduino D6 (SCL) and D3 (SDA) */

#define GPIO_I2C2_SCL    GPIO_I2C2_SCL_1     /* PB10 */
#define GPIO_I2C2_SDA    GPIO_I2C2_SDA_1     /* PB3 */

/* I2C3: Arduino D7 (SCL) and D10 (SDA) */

#define GPIO_I2C3_SCL    GPIO_I2C3_SCL_1     /* PA8 */
#define GPIO_I2C3_SDA    GPIO_I2C3_SDA_2     /* PC9 */

/* I3C1: Arduino D15 (SCL) and D14 (SDA), the I2C1 pins.  I3C2: ST morpho
 * CN7-1 (SCL) and CN7-2 (SDA), shared with USART3, UART4, SPI3 and SDMMC1.
 * The controller drives push-pull and open-drain phases itself: AF
 * push-pull, no internal pull, very high speed, as in the ST examples.
 * The open-drain phases need an external pull-up on SDA.
 */

#define GPIO_I3C1_SCL    (GPIO_I3C1_SCL_1 | GPIO_SPEED_100MHZ)  /* PB6 */
#define GPIO_I3C1_SDA    (GPIO_I3C1_SDA_1 | GPIO_SPEED_100MHZ)  /* PB7 */
#define GPIO_I3C2_SCL    (GPIO_I3C2_SCL_5 | GPIO_SPEED_100MHZ)  /* PC10 */
#define GPIO_I3C2_SDA    (GPIO_I3C2_SDA_3 | GPIO_SPEED_100MHZ)  /* PC11 */

/* SPI1: Arduino D13 (SCK), D12 (MISO), D11 (MOSI) and D10 (CS).  SCK shares
 * PA5 with LD2, so the LED must not be used (CONFIG_ARCH_LEDS and
 * CONFIG_USERLED disabled) when SPI1 is enabled.
 */

#define GPIO_SPI1_SCK    (GPIO_SPI1_SCK_1 | GPIO_SPEED_50MHZ)   /* PA5 */
#define GPIO_SPI1_MISO   (GPIO_SPI1_MISO_1)                     /* PA6 */
#define GPIO_SPI1_MOSI   (GPIO_SPI1_MOSI_1 | GPIO_SPEED_50MHZ)  /* PA7 */
#define GPIO_SPI1_NSS    (GPIO_OUTPUT | GPIO_PUSHPULL | GPIO_SPEED_2MHZ | \
                          GPIO_OUTPUT_SET | GPIO_PORTC | GPIO_PIN9)

/* SPI2: ST morpho CN10-30 (SCK), CN10-28 (MISO), CN10-26 (MOSI) and
 * CN10-16 (CS).  MISO and MOSI are also Arduino D1 and D0.
 */

#define GPIO_SPI2_SCK    (GPIO_SPI2_SCK_5 | GPIO_SPEED_50MHZ)   /* PB13 */
#define GPIO_SPI2_MISO   (GPIO_SPI2_MISO_1)                     /* PB14 */
#define GPIO_SPI2_MOSI   (GPIO_SPI2_MOSI_1 | GPIO_SPEED_50MHZ)  /* PB15 */
#define GPIO_SPI2_NSS    (GPIO_OUTPUT | GPIO_PUSHPULL | GPIO_SPEED_2MHZ | \
                          GPIO_OUTPUT_SET | GPIO_PORTB | GPIO_PIN12)

/* SPI3: ST morpho CN7-1 (SCK), CN7-2 (MISO), CN7-3 (MOSI) and CN7-4 (CS) */

#define GPIO_SPI3_SCK    (GPIO_SPI3_SCK_4 | GPIO_SPEED_50MHZ)   /* PC10 */
#define GPIO_SPI3_MISO   (GPIO_SPI3_MISO_3)                     /* PC11 */
#define GPIO_SPI3_MOSI   (GPIO_SPI3_MOSI_5 | GPIO_SPEED_50MHZ)  /* PC12 */
#define GPIO_SPI3_NSS    (GPIO_OUTPUT | GPIO_PUSHPULL | GPIO_SPEED_2MHZ | \
                          GPIO_OUTPUT_SET | GPIO_PORTD | GPIO_PIN2)

/* SPI4: Arduino A0 (SCK), A5 (MISO), A4 (MOSI) and A1 (CS) */

#define GPIO_SPI4_SCK    (GPIO_SPI4_SCK_1 | GPIO_SPEED_50MHZ)   /* PA0 */
#define GPIO_SPI4_MISO   (GPIO_SPI4_MISO_2)                     /* PC0 */
#define GPIO_SPI4_MOSI   (GPIO_SPI4_MOSI_2 | GPIO_SPEED_50MHZ)  /* PC1 */
#define GPIO_SPI4_NSS    (GPIO_OUTPUT | GPIO_PUSHPULL | GPIO_SPEED_2MHZ | \
                          GPIO_OUTPUT_SET | GPIO_PORTA | GPIO_PIN1)

/* SPI kernel clocks: PLL1Q (125 MHz) for SPI1, SPI2 and SPI3.  PCLK2
 * (250 MHz) is too fast for SPI4, which runs from the HSI kernel clock
 * (32 MHz) instead.  I2S2 uses the audio clock of PLL3P (122.88 MHz).
 */

#define STM32_RCC_CCIPR3_SPI1SEL  RCC_CCIPR3_SPI1SEL_PLL1QCK
#ifdef CONFIG_STM32_I2S2
#  define STM32_RCC_CCIPR3_SPI2SEL RCC_CCIPR3_SPI2SEL_PLL3PCK
#else
#  define STM32_RCC_CCIPR3_SPI2SEL RCC_CCIPR3_SPI2SEL_PLL1QCK
#endif
#define STM32_RCC_CCIPR3_SPI3SEL  RCC_CCIPR3_SPI3SEL_PLL1QCK
#define STM32_RCC_CCIPR3_SPI4SEL  RCC_CCIPR3_SPI4SEL_HSIKERCK

#define STM32_SPI1_FREQUENCY      STM32_PLL1Q_FREQUENCY
#ifdef CONFIG_STM32_I2S2
#  define STM32_SPI2_FREQUENCY    STM32_PLL3P_FREQUENCY
#else
#  define STM32_SPI2_FREQUENCY    STM32_PLL1Q_FREQUENCY
#endif
#define STM32_SPI3_FREQUENCY      STM32_PLL1Q_FREQUENCY
#define STM32_SPI4_FREQUENCY      STM32_HSI_FREQUENCY

/* I2S2 (SPI2 in I2S mode, so SPI2 must be disabled): the SPI2 pins plus
 * MCK on Arduino D9.
 *
 *   CK   PB13  ST morpho CN10-30
 *   WS   PB12  ST morpho CN10-16
 *   SDO  PB15  ST morpho CN10-26, Arduino D0
 *   SDI  PB14  ST morpho CN10-28, Arduino D1
 *   MCK  PC6   Arduino D9
 */

#define GPIO_I2S2_CK     (GPIO_I2S2_CK_5 | GPIO_SPEED_50MHZ)    /* PB13 */
#define GPIO_I2S2_WS     (GPIO_I2S2_WS_6 | GPIO_SPEED_50MHZ)    /* PB12 */
#define GPIO_I2S2_SDO    (GPIO_I2S2_SDO_1 | GPIO_SPEED_50MHZ)   /* PB15 */
#define GPIO_I2S2_SDI    (GPIO_I2S2_SDI_1)                      /* PB14 */
#define GPIO_I2S2_MCK    (GPIO_I2S2_MCK_1 | GPIO_SPEED_50MHZ)   /* PC6 */

/* ADC1: Arduino A0..A5 */

#define GPIO_ADC1_INP0   GPIO_ADC1_INP0_0    /* PA0, A0 */
#define GPIO_ADC1_INP1   GPIO_ADC1_INP1_0    /* PA1, A1 */
#define GPIO_ADC1_INP5   GPIO_ADC1_INP5_0    /* PB1, A2 */
#define GPIO_ADC1_INP9   GPIO_ADC1_INP9_0    /* PB0, A3 */
#define GPIO_ADC1_INP11  GPIO_ADC1_INP11_0   /* PC1, A4 */
#define GPIO_ADC1_INP10  GPIO_ADC1_INP10_0   /* PC0, A5 */

/* ADC2: ST morpho CN10-34 (PC4) and CN10-6 (PC5) */

#define GPIO_ADC2_INP4   GPIO_ADC2_INP4_0    /* PC4 */
#define GPIO_ADC2_INP8   GPIO_ADC2_INP8_0    /* PC5 */

/* ADC and DAC kernel clock.  The DAC needs HCLK; otherwise PLL2R (75 MHz)
 * allows both ADCs to run at their maximum speed.
 */

#ifdef CONFIG_STM32_DAC1
#  define STM32_RCC_CCIPR5_ADCDACSEL RCC_CCIPR5_ADCDACSEL_RCCHCLK
#  define STM32_ADC_CLK_FREQUENCY    STM32_HCLK_FREQUENCY
#else
#  define STM32_RCC_CCIPR5_ADCDACSEL RCC_CCIPR5_ADCDACSEL_PLL2RCK
#  define STM32_ADC_CLK_FREQUENCY    STM32_PLL2R_FREQUENCY
#endif

/* DAC1: DAC1_OUT2 on Arduino D13.  It shares PA5 with LD2 and SPI1_SCK.
 * DAC1_OUT1 (PA4) is not used: PA4 is not routed to the Arduino headers.
 */

#define GPIO_DAC1_OUT2   GPIO_DAC1_OUT2_0    /* PA5 */

/* Timers.  The timers that are configured for PWM are registered as
 * /dev/pwm0, /dev/pwm1, etc. and the timers configured for capture as
 * /dev/cap0, /dev/cap1, etc., in the order of the timer numbers.  The
 * channels whose pin is on a connector are listed below; channels that
 * would use the console (PA2, PA3) or USB (PA11, PA12) pins are left out.
 *
 *   Timer  CH1         CH2         CH3         CH4         CHxN
 *   TIM1   PA8 (D7)    PA9 (CN10)  PA10 (CN10) -           PA7 PB0 PB1
 *   TIM2   PA0 (A0)    PB3 (D3)    PB10 (D6)   PC4 (CN10)  -
 *   TIM3   PB4 (D5)    PB5 (D4)    PB0 (A3)    PB1 (A2)    -
 *   TIM4   PB6 (D15)   PB7 (D14)   PB8 (CN10)  PC2 (CN7)   -
 *   TIM5   PA0 (A0)    PA1 (A1)    -           -           -
 *   TIM8   PC6 (D9)    PC7 (D8)    PC8 (CN10)  PC9 (D10)   PA7 PB14 PB15
 *   TIM12  PB14 (D1)   PB15 (D0)   -           -           -
 *   TIM15  PC12 (CN7)  -           -           -           PA1
 */

#define GPIO_TIM1_CH1OUT    GPIO_TIM1_CH1OUT_1    /* PA8 */
#define GPIO_TIM1_CH2OUT    GPIO_TIM1_CH2OUT_1    /* PA9 */
#define GPIO_TIM1_CH3OUT    GPIO_TIM1_CH3OUT_1    /* PA10 */
#define GPIO_TIM1_CH1NOUT   GPIO_TIM1_CH1NOUT_1   /* PA7 */
#define GPIO_TIM1_CH2NOUT   GPIO_TIM1_CH2NOUT_1   /* PB0 */
#define GPIO_TIM1_CH3NOUT   GPIO_TIM1_CH3NOUT_1   /* PB1 */
#define GPIO_TIM1_CH1IN     GPIO_TIM1_CH1IN_1     /* PA8 */
#define GPIO_TIM1_CH2IN     GPIO_TIM1_CH2IN_1     /* PA9 */

#define GPIO_TIM2_CH1OUT    GPIO_TIM2_CH1OUT_1    /* PA0 */
#define GPIO_TIM2_CH2OUT    GPIO_TIM2_CH2OUT_2    /* PB3 */
#define GPIO_TIM2_CH3OUT    GPIO_TIM2_CH3OUT_2    /* PB10 */
#define GPIO_TIM2_CH4OUT    GPIO_TIM2_CH4OUT_2    /* PC4 */
#define GPIO_TIM2_CH1IN     GPIO_TIM2_CH1IN_1     /* PA0 */
#define GPIO_TIM2_CH2IN     GPIO_TIM2_CH2IN_2     /* PB3 */

#define GPIO_TIM3_CH1OUT    GPIO_TIM3_CH1OUT_2    /* PB4 */
#define GPIO_TIM3_CH2OUT    GPIO_TIM3_CH2OUT_2    /* PB5 */
#define GPIO_TIM3_CH3OUT    GPIO_TIM3_CH3OUT_1    /* PB0 */
#define GPIO_TIM3_CH4OUT    GPIO_TIM3_CH4OUT_1    /* PB1 */
#define GPIO_TIM3_CH1IN     GPIO_TIM3_CH1IN_2     /* PB4 */
#define GPIO_TIM3_CH2IN     GPIO_TIM3_CH2IN_2     /* PB5 */

#define GPIO_TIM4_CH1OUT    GPIO_TIM4_CH1OUT_1    /* PB6 */
#define GPIO_TIM4_CH2OUT    GPIO_TIM4_CH2OUT_1    /* PB7 */
#define GPIO_TIM4_CH3OUT    GPIO_TIM4_CH3OUT_1    /* PB8 */
#define GPIO_TIM4_CH4OUT    GPIO_TIM4_CH4OUT_2    /* PC2 */
#define GPIO_TIM4_CH1IN     GPIO_TIM4_CH1IN_1     /* PB6 */
#define GPIO_TIM4_CH2IN     GPIO_TIM4_CH2IN_1     /* PB7 */

#define GPIO_TIM5_CH1OUT    GPIO_TIM5_CH1OUT_1    /* PA0 */
#define GPIO_TIM5_CH2OUT    GPIO_TIM5_CH2OUT_1    /* PA1 */
#define GPIO_TIM5_CH1IN     GPIO_TIM5_CH1IN_1     /* PA0 */
#define GPIO_TIM5_CH2IN     GPIO_TIM5_CH2IN_1     /* PA1 */

#define GPIO_TIM8_CH1OUT    GPIO_TIM8_CH1OUT_2    /* PC6 */
#define GPIO_TIM8_CH2OUT    GPIO_TIM8_CH2OUT_2    /* PC7 */
#define GPIO_TIM8_CH3OUT    GPIO_TIM8_CH3OUT_2    /* PC8 */
#define GPIO_TIM8_CH4OUT    GPIO_TIM8_CH4OUT_1    /* PC9 */
#define GPIO_TIM8_CH1NOUT   GPIO_TIM8_CH1NOUT_2   /* PA7 */
#define GPIO_TIM8_CH2NOUT   GPIO_TIM8_CH2NOUT_2   /* PB14 */
#define GPIO_TIM8_CH3NOUT   GPIO_TIM8_CH3NOUT_2   /* PB15 */
#define GPIO_TIM8_CH1IN     GPIO_TIM8_CH1IN_2     /* PC6 */
#define GPIO_TIM8_CH2IN     GPIO_TIM8_CH2IN_2     /* PC7 */

#define GPIO_TIM12_CH1OUT   GPIO_TIM12_CH1OUT_1   /* PB14 */
#define GPIO_TIM12_CH2OUT   GPIO_TIM12_CH2OUT_1   /* PB15 */
#define GPIO_TIM12_CH1IN    GPIO_TIM12_CH1IN_1    /* PB14 */
#define GPIO_TIM12_CH2IN    GPIO_TIM12_CH2IN_1    /* PB15 */

#define GPIO_TIM15_CH1OUT   GPIO_TIM15_CH1OUT_2   /* PC12 */
#define GPIO_TIM15_CH1NOUT  GPIO_TIM15_CH1NOUT_1  /* PA1 */
#define GPIO_TIM15_CH1IN    GPIO_TIM15_CH1IN_2    /* PC12 */

/* FDCAN.  There is no CAN transceiver on the board; an external one must
 * be connected.
 *
 *   FDCAN1_RX  PB8   ST morpho CN10-36
 *   FDCAN1_TX  PB7   Arduino D14
 *   FDCAN2_RX  PB12  ST morpho CN10-16
 *   FDCAN2_TX  PB13  ST morpho CN10-30
 */

#define STM32_FDCAN_FREQUENCY      STM32_PLL1Q_FREQUENCY
#define STM32_RCC_CCIPR5_FDCANSEL  RCC_CCIPR5_FDCANSEL_PLL1QCK

#define GPIO_FDCAN1_RX   GPIO_FDCAN1_RX_2    /* PB8 */
#define GPIO_FDCAN1_TX   GPIO_FDCAN1_TX_2    /* PB7 */
#define GPIO_FDCAN2_RX   GPIO_FDCAN2_RX_3    /* PB12 */
#define GPIO_FDCAN2_TX   GPIO_FDCAN2_TX_4    /* PB13 */

/* UCPD1 (USB Type-C and Power Delivery).  The CC pins are fixed:
 *
 *   UCPD1_CC1  PB13  ST morpho CN10-30
 *   UCPD1_CC2  PB14  ST morpho CN10-28, Arduino D1
 *
 * They are not wired to the USB Type-C connector CN3, whose CC lines have
 * 5.1 kOhm pull-downs (UM3121): an external Type-C receptacle must be
 * connected to them.  UCPD1 excludes SPI2, I2S2, USART1, FDCAN2, the
 * USART3 flow control and the TIM8/TIM12 channels on PB14.
 */

#define GPIO_UCPD1_CC1   GPIO_UCPD1_CC1_0    /* PB13 */
#define GPIO_UCPD1_CC2   GPIO_UCPD1_CC2_0    /* PB14 */

/* OCTOSPI1 used in Quad-SPI mode.  There is no flash on the board; an
 * external one must be connected.
 *
 *   CLK  PB2   ST morpho CN10-22
 *   NCS  PB10  Arduino D6
 *   IO0  PB1   Arduino A2
 *   IO1  PB0   Arduino A3
 *   IO2  PC2   ST morpho CN7-35
 *   IO3  PA1   Arduino A1
 */

#define GPIO_QSPI_SCK    (GPIO_OCTOSPI1_CLK_2 | GPIO_SPEED_50MHZ)
#define GPIO_QSPI_CS     (GPIO_OCTOSPI1_NCS_3 | GPIO_SPEED_50MHZ)
#define GPIO_QSPI_IO0    (GPIO_OCTOSPI1_IO0_1 | GPIO_SPEED_50MHZ)
#define GPIO_QSPI_IO1    (GPIO_OCTOSPI1_IO1_1 | GPIO_SPEED_50MHZ)
#define GPIO_QSPI_IO2    (GPIO_OCTOSPI1_IO2_2 | GPIO_SPEED_50MHZ)
#define GPIO_QSPI_IO3    (GPIO_OCTOSPI1_IO3_1 | GPIO_SPEED_50MHZ)

/* OCTOSPI1 kernel clock: HCLK */

#define STM32_RCC_CCIPR4_OCTOSPI1SEL  RCC_CCIPR4_OCTOSPI1SEL_RCCHCLK4
#define STM32_QSPI_FREQUENCY          STM32_HCLK_FREQUENCY

/* SDMMC1 (4-bit).  There is no card slot on the board; an external one must
 * be connected to the ST morpho connectors.
 *
 *   D0   PC8   CN10-33     D3   PC11  CN7-2
 *   D1   PC9   CN10-17     CK   PC12  CN7-3
 *   D2   PC10  CN7-1       CMD  PD2   CN7-4
 */

#define GPIO_SDMMC1_D0   (GPIO_SDMMC1_D0_3 | GPIO_SPEED_50MHZ | GPIO_PULLUP)
#define GPIO_SDMMC1_D1   (GPIO_SDMMC1_D1_1 | GPIO_SPEED_50MHZ | GPIO_PULLUP)
#define GPIO_SDMMC1_D2   (GPIO_SDMMC1_D2_1 | GPIO_SPEED_50MHZ | GPIO_PULLUP)
#define GPIO_SDMMC1_D3   (GPIO_SDMMC1_D3_1 | GPIO_SPEED_50MHZ | GPIO_PULLUP)
#define GPIO_SDMMC1_CK   (GPIO_SDMMC1_CK_1 | GPIO_SPEED_50MHZ)
#define GPIO_SDMMC1_CMD  (GPIO_SDMMC1_CMD_2 | GPIO_SPEED_50MHZ | GPIO_PULLUP)

/* SDMMC1 kernel clock: PLL1Q (125 MHz), the reset default.
 *
 *   SDMMC_CK = PLL1Q / (2 * CLKDIV)
 *
 * Initialization (400 kHz max): 125 MHz / (2 * 157) = 398 kHz
 * Data transfer (25 MHz max):   125 MHz / (2 * 3)   = 20.8 MHz
 */

#define STM32_SDMMC_INIT_CLKDIV    (157 << STM32_SDMMC_CLKCR_CLKDIV_SHIFT)
#define STM32_SDMMC_MMCXFR_CLKDIV  (3 << STM32_SDMMC_CLKCR_CLKDIV_SHIFT)
#define STM32_SDMMC_SDXFR_CLKDIV   (3 << STM32_SDMMC_CLKCR_CLKDIV_SHIFT)

/* DCMI: camera module with an 8-bit parallel bus.  The LQFP64 package has
 * one or two choices per signal; these are the ones on the connectors that
 * keep MCO1 (PA8) free for the input clock of the sensor:
 *
 *   Signal  Pin   Connector     Also used by
 *   D0      PC6   Arduino D9    USART6_TX, TIM8_CH1
 *   D1      PC7   Arduino D8    USART6_RX, TIM8_CH2
 *   D2      PC8   Arduino D2    USART1 RS-485 DE, UART5_RTS, SDMMC1_D0
 *   D3      PC9   Arduino D10   SPI1 CS, I2C3_SDA, UART5_CTS, SDMMC1_D1
 *   D4      PC11  CN7-2         USART3_RX, UART4_RX, SPI3_MISO, SDMMC1_D3
 *   D5      PB6   Arduino D15   I2C1_SCL, LPUART1_TX, TIM4_CH1
 *   D6      PB8   CN10          FDCAN1_RX, TIM4_CH3
 *   D7      PB4   Arduino D5    TIM3_CH1
 *   PIXCLK  PA6   Arduino D12   SPI1_MISO
 *   VSYNC   PB7   Arduino D14   I2C1_SDA, LPUART1_RX, FDCAN1_TX
 *   HSYNC   PA4   -             Not on a connector, see below
 *   XCLK    PA8   Arduino D7    MCO1, I2C3_SCL, TIM1_CH1
 *
 * PA4 is the only HSYNC pin of the package and it is not on the ARDUINO or
 * ST morpho connectors: it must be wired by hand to the MCU pin.  D5,
 * VSYNC and D6 take all the I2C1 pins on the connectors, so the control
 * bus of the sensor (SCCB) is on I2C2: PB10 (SCL, Arduino D6) and PB3
 * (SDA, Arduino D3).  The other choices are D0 PA9, D1 PA10, D2 PB15 and
 * D3 PA8 (then without MCO1).
 */

#define GPIO_DCMI_D0      GPIO_DCMI_D0_2      /* PC6 */
#define GPIO_DCMI_D1      GPIO_DCMI_D1_2      /* PC7 */
#define GPIO_DCMI_D2      GPIO_DCMI_D2_2      /* PC8 */
#define GPIO_DCMI_D3      GPIO_DCMI_D3_2      /* PC9 */
#define GPIO_DCMI_D4      GPIO_DCMI_D4_1      /* PC11 */
#define GPIO_DCMI_D5      GPIO_DCMI_D5_1      /* PB6 */
#define GPIO_DCMI_D6      GPIO_DCMI_D6_1      /* PB8 */
#define GPIO_DCMI_D7      GPIO_DCMI_D7_1      /* PB4 */
#define GPIO_DCMI_PIXCLK  GPIO_DCMI_PIXCLK_1  /* PA6 */
#define GPIO_DCMI_HSYNC   GPIO_DCMI_HSYNC_1   /* PA4 */
#define GPIO_DCMI_VSYNC   GPIO_DCMI_VSYNC_1   /* PB7 */

/* Data on the rising edge of PIXCLK, HSYNC and VSYNC low in the blanking
 * (OV2640 with drivers/video/ov2640_sensor.c).
 */

#define BOARD_DCMI_POLARITY  DCMI_CR_PCKPOL

/* Input clock of the camera module on MCO1 (PA8): HSI / 2 = 16 MHz */

#define GPIO_CAMERA_XCLK     (GPIO_MCO1_0 | GPIO_SPEED_50MHZ)
#define BOARD_CAMERA_MCO1    (RCC_CFGR1_MCO1SEL_HSI | RCC_CFGR1_MCO1PRE(2))

/* PSSI: the pins of the DCMI, with the same alternate function (AF13):
 * D0-D7 as above, PDCK on PA6 (Arduino D12, DCMI PIXCLK), RDY on PB7
 * (Arduino D14, DCMI VSYNC) and DE on PA4 (DCMI HSYNC), which is not on a
 * connector and must be wired by hand to the MCU pin.  D12 and D13 have no
 * pin on the LQFP64 package, so only 8 data lines are possible.
 */

#define GPIO_PSSI_D0      GPIO_PSSI_D0_2      /* PC6 */
#define GPIO_PSSI_D1      GPIO_PSSI_D1_2      /* PC7 */
#define GPIO_PSSI_D2      GPIO_PSSI_D2_2      /* PC8 */
#define GPIO_PSSI_D3      GPIO_PSSI_D3_2      /* PC9 */
#define GPIO_PSSI_D4      GPIO_PSSI_D4_1      /* PC11 */
#define GPIO_PSSI_D5      GPIO_PSSI_D5_1      /* PB6 */
#define GPIO_PSSI_D6      GPIO_PSSI_D6_1      /* PB8 */
#define GPIO_PSSI_D7      GPIO_PSSI_D7_1      /* PB4 */
#define GPIO_PSSI_PDCK    GPIO_PSSI_PDCK_1    /* PA6 */
#define GPIO_PSSI_DE      GPIO_PSSI_DE_1      /* PA4 */
#define GPIO_PSSI_RDY     GPIO_PSSI_RDY_1     /* PB7 */

/* HDMI-CEC: ST morpho CN7-17 (PA15), to pin 13 of an HDMI connector and
 * its ground to pin 17 (DDC/CEC ground).  The pin is open-drain without an
 * internal pull-up: the line needs the 27 kOhm pull-up to 3.3 V of the
 * HDMI specification, fitted on the board side.  The kernel clock is the
 * 32.768 kHz LSE crystal.
 */

#define GPIO_CEC                GPIO_CEC_1     /* PA15 */
#define STM32_RCC_CCIPR5_CECSEL RCC_CCIPR5_CECSEL_LSECK

/****************************************************************************
 * Public Data
 ****************************************************************************/

#ifndef __ASSEMBLY__

#if defined(__cplusplus)
extern "C"
{
#endif

/****************************************************************************
 * Public Function Prototypes
 ****************************************************************************/

/****************************************************************************
 * Name: stm32_board_initialize
 *
 * Description:
 *   All STM32H5 architectures must provide the following entry point.
 *   This entry point is called early in the initialization -- after all
 *   memory has been configured and mapped but before any devices
 *   have been initialized.
 *
 ****************************************************************************/

void stm32_board_initialize(void);

#if defined(__cplusplus)
}
#endif

#endif /* __ASSEMBLY__ */
#endif  /* __BOARDS_ARM_STM32H5_NUCLEO_H533RE_INCLUDE_BOARD_H */
