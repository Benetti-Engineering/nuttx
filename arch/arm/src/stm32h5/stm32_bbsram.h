/****************************************************************************
 * arch/arm/src/stm32h5/stm32_bbsram.h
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

#ifndef __ARCH_ARM_SRC_STM32H5_STM32_BBSRAM_H
#define __ARCH_ARM_SRC_STM32H5_STM32_BBSRAM_H

/* This driver exposes the backup SRAM as up to CONFIG_STM32_BBSRAM_FILES
 * fixed size files, each one protected by a CRC.  With
 * CONFIG_STM32_SAVE_CRASHDUMP, one of the files can hold a crash dump
 * written by board_crashdump().
 */

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>
#include <nuttx/fs/ioctl.h>

#include <stdint.h>
#include <time.h>

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

#if defined(CONFIG_STM32_STM32H53XXX)
#  define STM32_BBSRAM_SIZE 2048
#else
#  error "No backup SRAM size for this STM32H5 device"
#endif

#if !defined(CONFIG_STM32_BBSRAM_FILES)
#  define CONFIG_STM32_BBSRAM_FILES 4
#endif

/* Same value as on the other STM32 families */

#define STM32_BBSRAM_GETDESC_IOCTL _DIOC(0x0010) /* Returns a bbsramd_s */

/****************************************************************************
 * Public Types
 ****************************************************************************/

#ifndef __ASSEMBLY__

enum bbsramdf_e
{
  BBSRAM_CRC_VALID = 1,        /* The crc is valid */
  BBSRAM_DIRTY     = 2,        /* The file was written and not closed */
};

struct bbsramd_s
{
  uint8_t flags;               /* See enum bbsramdf_e */
  uint8_t fileno;              /* The minor number */
  uint16_t len;                /* Total bytes in this file */
  struct timespec lastwrite;   /* Last write time */
};

#if defined(__cplusplus)
extern "C"
{
#endif

/****************************************************************************
 * Public Function Prototypes
 ****************************************************************************/

/****************************************************************************
 * Name: stm32_bbsraminitialize
 *
 * Description:
 *   Initialize the backup SRAM driver and register the files
 *   <devpath>0, <devpath>1, ...
 *
 * Input Parameters:
 *   devpath - The path prefix of the files (e.g. "/dev/bbsram").
 *   sizes   - Array of file sizes, terminated by 0.  A size of -1 uses
 *             all the remaining space.  At most CONFIG_STM32_BBSRAM_FILES
 *             entries are used.
 *
 * Returned Value:
 *   Number of files created on success; a negated errno on failure.
 *
 ****************************************************************************/

int stm32_bbsraminitialize(char *devpath, int *sizes);

/****************************************************************************
 * Name: stm32_bbsram_savepanic
 *
 * Description:
 *   Save the panic context in a previously allocated file.  Only the first
 *   call does anything, and only if the file was unlinked (armed) since the
 *   last dump.
 *
 * Input Parameters:
 *   fileno  - The file number
 *   context - The data to save
 *   length  - The length of the data
 *
 * Returned Value:
 *   Length saved or a negated errno.
 *
 ****************************************************************************/

#if defined(CONFIG_STM32_SAVE_CRASHDUMP)
int stm32_bbsram_savepanic(int fileno, uint8_t *context, int length);
#endif

#ifdef __cplusplus
}
#endif
#endif /* __ASSEMBLY__ */
#endif /* __ARCH_ARM_SRC_STM32H5_STM32_BBSRAM_H */
