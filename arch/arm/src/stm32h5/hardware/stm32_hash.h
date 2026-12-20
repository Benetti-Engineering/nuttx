/****************************************************************************
 * arch/arm/src/stm32h5/hardware/stm32_hash.h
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

#ifndef __ARCH_ARM_SRC_STM32H5_HARDWARE_STM32_HASH_H
#define __ARCH_ARM_SRC_STM32H5_HARDWARE_STM32_HASH_H

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>
#include "chip.h"

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/* Number of context swap registers (SHA-512 HMAC needs all of them) */

#define STM32_HASH_NCSR            103

/* Register Offsets *********************************************************/

#define STM32_HASH_CR_OFFSET       0x0000  /* Control register */
#define STM32_HASH_DIN_OFFSET      0x0004  /* Data input register */
#define STM32_HASH_STR_OFFSET      0x0008  /* Start register */
#define STM32_HASH_HRA_OFFSET(n)   (0x000c + 4 * (n))
#define STM32_HASH_IMR_OFFSET      0x0020  /* Interrupt enable register */
#define STM32_HASH_SR_OFFSET       0x0024  /* Status register */
#define STM32_HASH_CSR_OFFSET(n)   (0x00f8 + 4 * (n))
#define STM32_HASH_HR_OFFSET(n)    (0x0310 + 4 * (n))

/* HRA0-4 alias HR0-4; CSR0-102 are the context swap registers */

/* Register Addresses *******************************************************/

#define STM32_HASH_CR              (STM32_HASH_BASE + STM32_HASH_CR_OFFSET)
#define STM32_HASH_DIN             (STM32_HASH_BASE + STM32_HASH_DIN_OFFSET)
#define STM32_HASH_STR             (STM32_HASH_BASE + STM32_HASH_STR_OFFSET)
#define STM32_HASH_HRA(n)          (STM32_HASH_BASE + STM32_HASH_HRA_OFFSET(n))
#define STM32_HASH_IMR             (STM32_HASH_BASE + STM32_HASH_IMR_OFFSET)
#define STM32_HASH_SR              (STM32_HASH_BASE + STM32_HASH_SR_OFFSET)
#define STM32_HASH_CSR(n)          (STM32_HASH_BASE + STM32_HASH_CSR_OFFSET(n))
#define STM32_HASH_HR(n)           (STM32_HASH_BASE + STM32_HASH_HR_OFFSET(n))

/* Register Bitfield Definitions ********************************************/

/* Control register */

#define HASH_CR_INIT               (1 << 2)  /* Bit 2: Initialize message digest calculation */
#define HASH_CR_DMAE               (1 << 3)  /* Bit 3: DMA enable */
#define HASH_CR_DATATYPE_SHIFT     (4)       /* Bits 4-5: Data type selection */
#define HASH_CR_DATATYPE_MASK      (3 << HASH_CR_DATATYPE_SHIFT)
#  define HASH_CR_DATATYPE_32      (0 << HASH_CR_DATATYPE_SHIFT) /* No swap */
#  define HASH_CR_DATATYPE_16      (1 << HASH_CR_DATATYPE_SHIFT) /* Half-word swap */
#  define HASH_CR_DATATYPE_8       (2 << HASH_CR_DATATYPE_SHIFT) /* Byte swap */
#  define HASH_CR_DATATYPE_1       (3 << HASH_CR_DATATYPE_SHIFT) /* Bit swap */

#define HASH_CR_MODE               (1 << 6)  /* Bit 6: HMAC mode */
#define HASH_CR_NBW_SHIFT          (8)       /* Bits 8-11: Number of words already pushed */
#define HASH_CR_NBW_MASK           (15 << HASH_CR_NBW_SHIFT)
#define HASH_CR_DINNE              (1 << 12) /* Bit 12: DIN not empty */
#define HASH_CR_MDMAT              (1 << 13) /* Bit 13: Multiple DMA transfers */

#define HASH_CR_LKEY               (1 << 16) /* Bit 16: Long key (longer than the block) */
#define HASH_CR_ALGO_SHIFT         (17)      /* Bits 17-20: Algorithm selection */
#define HASH_CR_ALGO_MASK          (15 << HASH_CR_ALGO_SHIFT)
#  define HASH_CR_ALGO_SHA1        (0 << HASH_CR_ALGO_SHIFT)
#  define HASH_CR_ALGO_SHA224      (2 << HASH_CR_ALGO_SHIFT)
#  define HASH_CR_ALGO_SHA256      (3 << HASH_CR_ALGO_SHIFT)
#  define HASH_CR_ALGO_SHA384      (12 << HASH_CR_ALGO_SHIFT)
#  define HASH_CR_ALGO_SHA512_224  (13 << HASH_CR_ALGO_SHIFT)
#  define HASH_CR_ALGO_SHA512_256  (14 << HASH_CR_ALGO_SHIFT)
#  define HASH_CR_ALGO_SHA512      (15 << HASH_CR_ALGO_SHIFT)

/* Start register */

#define HASH_STR_NBLW_SHIFT        (0)       /* Bits 0-4: Number of valid bits in the last word */
#define HASH_STR_NBLW_MASK         (31 << HASH_STR_NBLW_SHIFT)
#  define HASH_STR_NBLW(n)         ((uint32_t)(n) << HASH_STR_NBLW_SHIFT)

#define HASH_STR_DCAL              (1 << 8)  /* Bit 8: Digest calculation */

/* Interrupt enable register */

#define HASH_IMR_DINIE             (1 << 0)  /* Bit 0: Data input interrupt enable */
#define HASH_IMR_DCIE              (1 << 1)  /* Bit 1: Digest calculation completion interrupt enable */

/* Status register */

#define HASH_SR_DINIS              (1 << 0)  /* Bit 0: Data input interrupt status */
#define HASH_SR_DCIS               (1 << 1)  /* Bit 1: Digest calculation completion interrupt status */
#define HASH_SR_DMAS               (1 << 2)  /* Bit 2: DMA status */
#define HASH_SR_BUSY               (1 << 3)  /* Bit 3: Busy */

#define HASH_SR_NBWP_SHIFT         (9)       /* Bits 9-13: Number of words already pushed */
#define HASH_SR_NBWP_MASK          (31 << HASH_SR_NBWP_SHIFT)

#define HASH_SR_DINNE              (1 << 15) /* Bit 15: DIN not empty */
#define HASH_SR_NBWE_SHIFT         (16)      /* Bits 16-20: Number of words expected */
#define HASH_SR_NBWE_MASK          (31 << HASH_SR_NBWE_SHIFT)

#endif /* __ARCH_ARM_SRC_STM32H5_HARDWARE_STM32_HASH_H */
