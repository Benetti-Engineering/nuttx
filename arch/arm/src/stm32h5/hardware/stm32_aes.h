/****************************************************************************
 * arch/arm/src/stm32h5/hardware/stm32_aes.h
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

#ifndef __ARCH_ARM_SRC_STM32H5_HARDWARE_STM32_AES_H
#define __ARCH_ARM_SRC_STM32H5_HARDWARE_STM32_AES_H

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>
#include "chip.h"

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/* The AES and the SAES have the same register layout.  The bits only
 * present in the SAES (KEYPROT, KSHAREID, KEYSEL, RNGEIF) read as zero on
 * the AES.
 */

/* Register Offsets *********************************************************/

#define STM32_AES_CR_OFFSET       0x0000  /* Control register */
#define STM32_AES_SR_OFFSET       0x0004  /* Status register */
#define STM32_AES_DINR_OFFSET     0x0008  /* Data input register */
#define STM32_AES_DOUTR_OFFSET    0x000c  /* Data output register */
#define STM32_AES_KEYR0_OFFSET    0x0010  /* Key register 0 (key bits 31:0) */
#define STM32_AES_KEYR1_OFFSET    0x0014  /* Key register 1 */
#define STM32_AES_KEYR2_OFFSET    0x0018  /* Key register 2 */
#define STM32_AES_KEYR3_OFFSET    0x001c  /* Key register 3 */
#define STM32_AES_IVR0_OFFSET     0x0020  /* IV register 0 (IV bits 31:0) */
#define STM32_AES_IVR1_OFFSET     0x0024  /* IV register 1 */
#define STM32_AES_IVR2_OFFSET     0x0028  /* IV register 2 */
#define STM32_AES_IVR3_OFFSET     0x002c  /* IV register 3 */
#define STM32_AES_KEYR4_OFFSET    0x0030  /* Key register 4 */
#define STM32_AES_KEYR5_OFFSET    0x0034  /* Key register 5 */
#define STM32_AES_KEYR6_OFFSET    0x0038  /* Key register 6 */
#define STM32_AES_KEYR7_OFFSET    0x003c  /* Key register 7 (key bits 255:224) */

/* Suspend registers 0-7 */

#define STM32_AES_SUSPR_OFFSET(n) (0x0040 + 4 * (n))

#define STM32_AES_IER_OFFSET      0x0300  /* Interrupt enable register */
#define STM32_AES_ISR_OFFSET      0x0304  /* Interrupt status register */
#define STM32_AES_ICR_OFFSET      0x0308  /* Interrupt clear register */

/* Key register n, n = 0..7 */

#define STM32_AES_KEYR_OFFSET(n)  ((n) < 4 ? 0x0010 + 4 * (n) : \
                                             0x0030 + 4 * ((n) - 4))

/* IV register n, n = 0..3 */

#define STM32_AES_IVR_OFFSET(n)   (0x0020 + 4 * (n))

/* Register Addresses *******************************************************/

#define STM32_AES_CR              (STM32_AES_BASE + STM32_AES_CR_OFFSET)
#define STM32_AES_SR              (STM32_AES_BASE + STM32_AES_SR_OFFSET)
#define STM32_AES_DINR            (STM32_AES_BASE + STM32_AES_DINR_OFFSET)
#define STM32_AES_DOUTR           (STM32_AES_BASE + STM32_AES_DOUTR_OFFSET)
#define STM32_AES_IER             (STM32_AES_BASE + STM32_AES_IER_OFFSET)
#define STM32_AES_ISR             (STM32_AES_BASE + STM32_AES_ISR_OFFSET)
#define STM32_AES_ICR             (STM32_AES_BASE + STM32_AES_ICR_OFFSET)

#define STM32_SAES_CR             (STM32_SAES_BASE + STM32_AES_CR_OFFSET)
#define STM32_SAES_SR             (STM32_SAES_BASE + STM32_AES_SR_OFFSET)
#define STM32_SAES_DINR           (STM32_SAES_BASE + STM32_AES_DINR_OFFSET)
#define STM32_SAES_DOUTR          (STM32_SAES_BASE + STM32_AES_DOUTR_OFFSET)
#define STM32_SAES_IER            (STM32_SAES_BASE + STM32_AES_IER_OFFSET)
#define STM32_SAES_ISR            (STM32_SAES_BASE + STM32_AES_ISR_OFFSET)
#define STM32_SAES_ICR            (STM32_SAES_BASE + STM32_AES_ICR_OFFSET)

/* Register Bitfield Definitions ********************************************/

/* Control register */

#define AES_CR_EN                 (1 << 0)  /* Bit 0: Enable */
#define AES_CR_DATATYPE_SHIFT     (1)       /* Bits 1-2: Data type */
#define AES_CR_DATATYPE_MASK      (3 << AES_CR_DATATYPE_SHIFT)
#  define AES_CR_DATATYPE_32      (0 << AES_CR_DATATYPE_SHIFT) /* No swap */
#  define AES_CR_DATATYPE_16      (1 << AES_CR_DATATYPE_SHIFT) /* Half-word swap */
#  define AES_CR_DATATYPE_8       (2 << AES_CR_DATATYPE_SHIFT) /* Byte swap */
#  define AES_CR_DATATYPE_1       (3 << AES_CR_DATATYPE_SHIFT) /* Bit swap */

#define AES_CR_MODE_SHIFT         (3)       /* Bits 3-4: Operating mode */
#define AES_CR_MODE_MASK          (3 << AES_CR_MODE_SHIFT)
#  define AES_CR_MODE_ENCRYPT     (0 << AES_CR_MODE_SHIFT) /* Mode 1: encryption */
#  define AES_CR_MODE_KEYDERIV    (1 << AES_CR_MODE_SHIFT) /* Mode 2: key derivation */
#  define AES_CR_MODE_DECRYPT     (2 << AES_CR_MODE_SHIFT) /* Mode 3: decryption */

/* Bits 5-6, 16: Chaining mode */

#define AES_CR_CHMOD_MASK         ((3 << 5) | (1 << 16))
#  define AES_CR_CHMOD_ECB        (0)
#  define AES_CR_CHMOD_CBC        (1 << 5)
#  define AES_CR_CHMOD_CTR        (2 << 5)
#  define AES_CR_CHMOD_GCM        (3 << 5)
#  define AES_CR_CHMOD_CCM        (1 << 16)

#define AES_CR_DMAINEN            (1 << 11) /* Bit 11: DMA input enable */
#define AES_CR_DMAOUTEN           (1 << 12) /* Bit 12: DMA output enable */
#define AES_CR_GCMPH_SHIFT        (13)      /* Bits 13-14: GCM or CCM phase */
#define AES_CR_GCMPH_MASK         (3 << AES_CR_GCMPH_SHIFT)
#define AES_CR_KEYSIZE            (1 << 18) /* Bit 18: Key size (0: 128, 1: 256 bits) */
#define AES_CR_KEYPROT            (1 << 19) /* Bit 19: Key protection (SAES) */
#define AES_CR_NPBLB_SHIFT        (20)      /* Bits 20-23: Number of padding bytes in last block */
#define AES_CR_NPBLB_MASK         (15 << AES_CR_NPBLB_SHIFT)

#define AES_CR_KMOD_SHIFT         (24)      /* Bits 24-25: Key mode selection */
#define AES_CR_KMOD_MASK          (3 << AES_CR_KMOD_SHIFT)
#  define AES_CR_KMOD_NORMAL      (0 << AES_CR_KMOD_SHIFT)
#  define AES_CR_KMOD_WRAPPED     (1 << AES_CR_KMOD_SHIFT)
#  define AES_CR_KMOD_SHARED      (2 << AES_CR_KMOD_SHIFT)

#define AES_CR_KSHAREID_SHIFT     (26)      /* Bits 26-27: Key share ID (SAES) */
#define AES_CR_KSHAREID_MASK      (3 << AES_CR_KSHAREID_SHIFT)

#define AES_CR_KEYSEL_SHIFT       (28)      /* Bits 28-30: Key selection (SAES) */
#define AES_CR_KEYSEL_MASK        (7 << AES_CR_KEYSEL_SHIFT)
#  define AES_CR_KEYSEL_SOFTWARE  (0 << AES_CR_KEYSEL_SHIFT) /* Key from KEYRx */

#define AES_CR_IPRST              (1 << 31) /* Bit 31: Peripheral software reset */

/* Status register */

#define AES_SR_RDERR              (1 << 1)  /* Bit 1: Read error */
#define AES_SR_WRERR              (1 << 2)  /* Bit 2: Write error */
#define AES_SR_BUSY               (1 << 3)  /* Bit 3: Busy */
#define AES_SR_KEYVALID           (1 << 7)  /* Bit 7: Key valid */

/* Interrupt enable, status and clear registers */

#define AES_INT_CCF               (1 << 0)  /* Bit 0: Computation complete */
#define AES_INT_RWEIF             (1 << 1)  /* Bit 1: Read or write error */
#define AES_INT_KEIF              (1 << 2)  /* Bit 2: Key error */
#define AES_INT_RNGEIF            (1 << 3)  /* Bit 3: RNG error (SAES) */

#endif /* __ARCH_ARM_SRC_STM32H5_HARDWARE_STM32_AES_H */
