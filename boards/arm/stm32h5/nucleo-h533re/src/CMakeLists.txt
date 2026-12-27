# ##############################################################################
# boards/arm/stm32h5/nucleo-h533re/src/CMakeLists.txt
#
# SPDX-License-Identifier: Apache-2.0
#
# Licensed to the Apache Software Foundation (ASF) under one or more contributor
# license agreements.  See the NOTICE file distributed with this work for
# additional information regarding copyright ownership.  The ASF licenses this
# file to you under the Apache License, Version 2.0 (the "License"); you may not
# use this file except in compliance with the License.  You may obtain a copy of
# the License at
#
# http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS, WITHOUT
# WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.  See the
# License for the specific language governing permissions and limitations under
# the License.
#
# ##############################################################################

set(SRCS stm32_boot.c stm32_bringup.c)

if(CONFIG_ARCH_LEDS)
  list(APPEND SRCS stm32_autoleds.c)
else()
  list(APPEND SRCS stm32_userleds.c)
endif()

if(CONFIG_ARCH_BUTTONS)
  list(APPEND SRCS stm32_buttons.c)
endif()

if(CONFIG_STM32_SPI)
  list(APPEND SRCS stm32_spi.c)
endif()

if(CONFIG_ADC)
  list(APPEND SRCS stm32_adc.c)
endif()

if(CONFIG_DAC)
  list(APPEND SRCS stm32_dac.c)
endif()

if(CONFIG_STM32_DTS)
  list(APPEND SRCS stm32_dts.c)
endif()

if(CONFIG_PWM)
  list(APPEND SRCS stm32_pwm.c)
endif()

if(CONFIG_STM32_SDMMC1 AND CONFIG_MMCSD_SDIO)
  list(APPEND SRCS stm32_sdmmc.c)
endif()

if(CONFIG_STM32_PROGMEM OR CONFIG_STM32_EDATA)
  list(APPEND SRCS stm32_flash.c)
endif()

if(CONFIG_STM32_QSPI1 AND CONFIG_MTD_W25QXXXJV)
  list(APPEND SRCS stm32_w25q.c)
endif()

if(CONFIG_NUCLEO_H533RE_QSPI_XIP)
  list(APPEND SRCS stm32_qspixip.c)
endif()

if(CONFIG_STM32_USBFS_HOST AND CONFIG_USBHOST)
  list(APPEND SRCS stm32_usbhost.c)
endif()

if(CONFIG_STM32_BBSRAM)
  list(APPEND SRCS stm32_bbsram.c)
endif()

if(CONFIG_STM32_I3C)
  list(APPEND SRCS stm32_i3c.c)
endif()

if(CONFIG_STM32_I2S2 AND CONFIG_AUDIO_I2SCHAR)
  list(APPEND SRCS stm32_i2schar.c)
endif()

if(CONFIG_STM32_DCMI
   AND CONFIG_VIDEO_STREAM
   AND CONFIG_STM32_I2C2
   AND (CONFIG_VIDEO_OV2640_SENSOR OR CONFIG_VIDEO_GC0308))
  list(APPEND SRCS stm32_camera.c)
endif()

if(CONFIG_STM32_PSSI)
  list(APPEND SRCS stm32_pssi.c)
endif()

if(CONFIG_STM32_CEC AND CONFIG_CEC)
  list(APPEND SRCS stm32_cec.c)
endif()

if(CONFIG_STM32_UCPD1 AND CONFIG_USBMISC_TYPEC)
  list(APPEND SRCS stm32_ucpd.c)
endif()

target_sources(board PRIVATE ${SRCS})

set_property(GLOBAL PROPERTY LD_SCRIPT "${NUTTX_BOARD_DIR}/scripts/flash.ld")
