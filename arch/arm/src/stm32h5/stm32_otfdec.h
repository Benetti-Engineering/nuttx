/****************************************************************************
 * arch/arm/src/stm32h5/stm32_otfdec.h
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

#ifndef __ARCH_ARM_SRC_STM32H5_STM32_OTFDEC_H
#define __ARCH_ARM_SRC_STM32H5_STM32_OTFDEC_H

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "chip.h"
#include "hardware/stm32_otfdec.h"

#ifdef CONFIG_STM32_OTFDEC1

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/* Regions start and end on 4 KiB boundaries */

#define STM32_OTFDEC_GRANULE    4096

/* Lock options of stm32_otfdec_region_config(), kept until reset */

#define STM32_OTFDEC_LOCK_KEY    (1 << 0) /* Key registers */
#define STM32_OTFDEC_LOCK_CONFIG (1 << 1) /* Whole region configuration */

/****************************************************************************
 * Public Types
 ****************************************************************************/

#ifndef __ASSEMBLY__

/* Region operating mode */

enum stm32_otfdec_mode_e
{
  STM32_OTFDEC_MODE_ALL = 0,  /* Instruction and data reads, AES-CTR */
  STM32_OTFDEC_MODE_INSTR,    /* Instruction fetches only, enhanced cipher */
};

/* Region configuration.  The key and the nonce are given in the order of
 * the KEYR0..3 and NONCER0..1 registers (word 0 least significant); the
 * AES peripheral needs them word-reversed to give the same keystream.
 */

struct stm32_otfdec_region_s
{
  uint32_t start;                 /* First byte, in the OCTOSPI1 window */
  uint32_t end;                   /* Last byte, in the OCTOSPI1 window */
  uint32_t nonce[2];              /* NONCER0, NONCER1 */
  uint32_t key[4];                /* KEYR0..KEYR3 */
  uint16_t version;               /* Firmware version */
  enum stm32_otfdec_mode_e mode;  /* Operating mode */
};

/****************************************************************************
 * Public Function Prototypes
 ****************************************************************************/

#if defined(__cplusplus)
extern "C"
{
#endif

/****************************************************************************
 * Name: stm32_otfdec_initialize
 *
 * Description:
 *   Attach the OTFDEC1 interrupt and enable the security, execute-only and
 *   key error interrupts, which are reported with syslog.  Optional: the
 *   regions can be configured without it.
 *
 * Returned Value:
 *   OK or a negated errno value.
 *
 ****************************************************************************/

int stm32_otfdec_initialize(void);

/****************************************************************************
 * Name: stm32_otfdec_keycrc
 *
 * Description:
 *   Compute the 8-bit CRC of a key as OTFDEC1 does (KEYCRC field).
 *
 ****************************************************************************/

uint8_t stm32_otfdec_keycrc(const uint32_t key[4]);

/****************************************************************************
 * Name: stm32_otfdec_region_config
 *
 * Description:
 *   Configure and enable a region: mode, key (checked against the KEYCRC
 *   that the hardware computes), nonce, address range and version.  The
 *   addresses are AHB addresses in the OCTOSPI1 window; start must be on a
 *   4 KiB boundary and end + 1 too.  lock is a set of STM32_OTFDEC_LOCK_*
 *   bits applied after the region is enabled; locks stay until reset.
 *   With a locked key the key registers are not written: the key given
 *   must then match the KEYCRC of the locked one.
 *
 * Input Parameters:
 *   region - Region index, 0 to 3 (regions 1 to 4 of RM0481)
 *   cfg    - Region configuration
 *   lock   - STM32_OTFDEC_LOCK_* bits
 *
 * Returned Value:
 *   OK, -EINVAL for bad arguments, -EPERM if the region configuration (or
 *   the key, for a different key) is locked, -EIO if the key CRC does not
 *   match; the region is then left disabled.
 *
 ****************************************************************************/

int stm32_otfdec_region_config(int region,
                               const struct stm32_otfdec_region_s *cfg,
                               unsigned int lock);

/****************************************************************************
 * Name: stm32_otfdec_region_enable
 *
 * Description:
 *   Enable or disable the decryption of a configured region.
 *
 * Returned Value:
 *   OK, -EINVAL or -EPERM if the region configuration is locked.
 *
 ****************************************************************************/

int stm32_otfdec_region_enable(int region, bool enable);

/****************************************************************************
 * Name: stm32_otfdec_set_privileged
 *
 * Description:
 *   Restrict (true) or not the OTFDEC1 registers to privileged accesses.
 *
 ****************************************************************************/

void stm32_otfdec_set_privileged(bool priv);

/****************************************************************************
 * Name: stm32_otfdec_encrypt
 *
 * Description:
 *   Encrypt nwords 32-bit words with the key and nonce of an enabled
 *   region, for data that will be stored at the window address addr, so
 *   that reading them back through OTFDEC1 gives the plain text.  This
 *   uses the encryption mode of OTFDEC1: each word is written to addr in
 *   the window and the encrypted word is read back.  OCTOSPI1 must be in
 *   memory-mapped mode.  DCACHE1 is cleaned and disabled meanwhile, and
 *   the window cannot be used for anything else, code execution included.
 *   The output then has to be programmed to the flash at the same
 *   offset, through the MTD driver.
 *
 * Input Parameters:
 *   region - Region index, 0 to 3, in instruction and data mode
 *   in     - Plain text
 *   out    - Cipher text, may be in
 *   nwords - Number of words
 *   addr   - Window address of the first word, word aligned, inside the
 *            region
 *
 * Returned Value:
 *   OK, -EINVAL or -EPERM if the region is not enabled.
 *
 ****************************************************************************/

int stm32_otfdec_encrypt(int region, const uint32_t *in, uint32_t *out,
                         size_t nwords, uintptr_t addr);

#if defined(__cplusplus)
}
#endif

#endif /* __ASSEMBLY__ */
#endif /* CONFIG_STM32_OTFDEC1 */
#endif /* __ARCH_ARM_SRC_STM32H5_STM32_OTFDEC_H */
