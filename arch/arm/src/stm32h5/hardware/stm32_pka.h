/****************************************************************************
 * arch/arm/src/stm32h5/hardware/stm32_pka.h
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

#ifndef __ARCH_ARM_SRC_STM32H5_HARDWARE_STM32_PKA_H
#define __ARCH_ARM_SRC_STM32H5_HARDWARE_STM32_PKA_H

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>
#include "chip.h"

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/* Register Offsets *********************************************************/

#define STM32_PKA_CR_OFFSET        0x0000  /* Control register */
#define STM32_PKA_SR_OFFSET        0x0004  /* Status register */
#define STM32_PKA_CLRFR_OFFSET     0x0008  /* Clear flag register */
#define STM32_PKA_RAM_OFFSET       0x0400  /* PKA RAM, 32-bit access only */

#define STM32_PKA_RAM_WORDS        1334    /* PKA RAM size in words */

/* Register Addresses *******************************************************/

#define STM32_PKA_CR               (STM32_PKA_BASE + STM32_PKA_CR_OFFSET)
#define STM32_PKA_SR               (STM32_PKA_BASE + STM32_PKA_SR_OFFSET)
#define STM32_PKA_CLRFR            (STM32_PKA_BASE + STM32_PKA_CLRFR_OFFSET)
#define STM32_PKA_RAM              (STM32_PKA_BASE + STM32_PKA_RAM_OFFSET)

/* Register Bitfield Definitions ********************************************/

/* Control register */

#define PKA_CR_EN                  (1 << 0)  /* Bit 0: PKA enable */
#define PKA_CR_START               (1 << 1)  /* Bit 1: Start operation */
#define PKA_CR_MODE_SHIFT          (8)       /* Bits 8-13: Operation mode */
#define PKA_CR_MODE_MASK           (0x3f << PKA_CR_MODE_SHIFT)
#  define PKA_CR_MODE(n)           ((uint32_t)(n) << PKA_CR_MODE_SHIFT)
#define PKA_CR_PROCENDIE           (1 << 17) /* Bit 17: End of operation IE */
#define PKA_CR_RAMERRIE            (1 << 19) /* Bit 19: RAM error IE */
#define PKA_CR_ADDRERRIE           (1 << 20) /* Bit 20: Address error IE */
#define PKA_CR_OPERRIE             (1 << 21) /* Bit 21: Operation error IE */

#define PKA_CR_ALLIE               (PKA_CR_PROCENDIE | PKA_CR_RAMERRIE | \
                                    PKA_CR_ADDRERRIE | PKA_CR_OPERRIE)

/* Status register */

#define PKA_SR_INITOK              (1 << 0)  /* Bit 0: Initialization done */
#define PKA_SR_BUSY                (1 << 16) /* Bit 16: Operation in progress */
#define PKA_SR_PROCENDF            (1 << 17) /* Bit 17: End of operation */
#define PKA_SR_RAMERRF             (1 << 19) /* Bit 19: RAM error */
#define PKA_SR_ADDRERRF            (1 << 20) /* Bit 20: Address error */
#define PKA_SR_OPERRF              (1 << 21) /* Bit 21: Operation error */

#define PKA_SR_ERRORS              (PKA_SR_RAMERRF | PKA_SR_ADDRERRF | \
                                    PKA_SR_OPERRF)

/* Clear flag register */

#define PKA_CLRFR_PROCENDFC        (1 << 17) /* Bit 17: Clear PROCENDF */
#define PKA_CLRFR_RAMERRFC         (1 << 19) /* Bit 19: Clear RAMERRF */
#define PKA_CLRFR_ADDRERRFC        (1 << 20) /* Bit 20: Clear ADDRERRF */
#define PKA_CLRFR_OPERRFC          (1 << 21) /* Bit 21: Clear OPERRF */

#define PKA_CLRFR_ALL              (PKA_CLRFR_PROCENDFC | PKA_CLRFR_RAMERRFC | \
                                    PKA_CLRFR_ADDRERRFC | PKA_CLRFR_OPERRFC)

/* Operation modes (PKA_CR MODE field) */

#define PKA_MODE_MODULAR_EXP       0x00 /* Montgomery param + mod. exp. */
#define PKA_MODE_MONTGOMERY_PARAM  0x01
#define PKA_MODE_MODULAR_EXP_FAST  0x02
#define PKA_MODE_MODULAR_EXP_PROT  0x03
#define PKA_MODE_RSA_CRT_EXP       0x07
#define PKA_MODE_MODULAR_INV       0x08
#define PKA_MODE_ARITHMETIC_ADD    0x09
#define PKA_MODE_ARITHMETIC_SUB    0x0a
#define PKA_MODE_ARITHMETIC_MUL    0x0b
#define PKA_MODE_COMPARISON        0x0c
#define PKA_MODE_MODULAR_RED       0x0d
#define PKA_MODE_MODULAR_ADD       0x0e
#define PKA_MODE_MODULAR_SUB       0x0f
#define PKA_MODE_MONTGOMERY_MUL    0x10
#define PKA_MODE_ECC_MUL           0x20
#define PKA_MODE_ECC_COMPLETE_ADD  0x23
#define PKA_MODE_ECDSA_SIGN        0x24
#define PKA_MODE_ECDSA_VERIFY      0x26
#define PKA_MODE_DOUBLE_BASE_LADDER 0x27
#define PKA_MODE_POINT_CHECK       0x28
#define PKA_MODE_ECC_PROJ_AFFINE   0x2f

/* Value written by the PKA in its error/result words on success */

#define PKA_NO_ERROR               0xd60d

/* PKA RAM parameter offsets, from the PKA base address.  Operands are
 * stored as 32-bit words, least significant word first, and must be
 * followed by two zero words.
 */

/* Modular exponentiation (normal mode) */

#define PKA_MODEXP_IN_EXP_NBITS    0x0400 /* Exponent number of bits */
#define PKA_MODEXP_IN_OP_NBITS     0x0408 /* Operand (modulus) bits */
#define PKA_MODEXP_IN_BASE         0x0c68 /* Base of the exponentiation */
#define PKA_MODEXP_IN_EXPONENT     0x0e78 /* Exponent */
#define PKA_MODEXP_IN_MODULUS      0x1088 /* Modulus */
#define PKA_MODEXP_OUT_RESULT      0x0838 /* Result */

/* RSA CRT exponentiation */

#define PKA_RSACRT_IN_MOD_NBITS    0x0408 /* Modulus number of bits */
#define PKA_RSACRT_IN_DP           0x0730 /* dP */
#define PKA_RSACRT_IN_DQ           0x0e78 /* dQ */
#define PKA_RSACRT_IN_QINV         0x0948 /* qInv = q^-1 mod p */
#define PKA_RSACRT_IN_P            0x0b60 /* Prime p */
#define PKA_RSACRT_IN_Q            0x1088 /* Prime q */
#define PKA_RSACRT_IN_BASE         0x12a0 /* Base of the exponentiation */
#define PKA_RSACRT_OUT_RESULT      0x0838 /* Result */

/* ECC scalar multiplication */

#define PKA_ECCMUL_IN_ORDER_NBITS  0x0400 /* Curve order n number of bits */
#define PKA_ECCMUL_IN_MOD_NBITS    0x0408 /* Modulus p number of bits */
#define PKA_ECCMUL_IN_A_SIGN       0x0410 /* Sign of coefficient a */
#define PKA_ECCMUL_IN_A            0x0418 /* |a| */
#define PKA_ECCMUL_IN_B            0x0520 /* b */
#define PKA_ECCMUL_IN_MOD_P        0x1088 /* Modulus p */
#define PKA_ECCMUL_IN_K            0x12a0 /* Scalar k */
#define PKA_ECCMUL_IN_X            0x0578 /* Point x */
#define PKA_ECCMUL_IN_Y            0x0470 /* Point y */
#define PKA_ECCMUL_IN_ORDER_N      0x0f88 /* Curve order n */
#define PKA_ECCMUL_OUT_X           0x0578 /* Result x */
#define PKA_ECCMUL_OUT_Y           0x05d0 /* Result y */
#define PKA_ECCMUL_OUT_ERROR       0x0680 /* Error word */

/* ECDSA signature */

#define PKA_ECDSASIGN_IN_ORDER_NBITS  0x0400     /* Curve order n bits */
#define PKA_ECDSASIGN_IN_MOD_NBITS    0x0408     /* Modulus p number of bits */
#define PKA_ECDSASIGN_IN_A_SIGN       0x0410     /* Sign of coefficient a */
#define PKA_ECDSASIGN_IN_A            0x0418     /* |a| */
#define PKA_ECDSASIGN_IN_B            0x0520     /* b */
#define PKA_ECDSASIGN_IN_MOD_P        0x1088     /* Modulus p */
#define PKA_ECDSASIGN_IN_K            0x12a0     /* Random k */
#define PKA_ECDSASIGN_IN_GX           0x0578     /* Base point x */
#define PKA_ECDSASIGN_IN_GY           0x0470     /* Base point y */
#define PKA_ECDSASIGN_IN_HASH         0x0fe8     /* Hash e */
#define PKA_ECDSASIGN_IN_D            0x0f28     /* Private key d */
#define PKA_ECDSASIGN_IN_ORDER_N      0x0f88     /* Curve order n */
#define PKA_ECDSASIGN_OUT_ERROR       0x0fe0     /* Error word */
#define PKA_ECDSASIGN_OUT_R           0x0730     /* Signature r */
#define PKA_ECDSASIGN_OUT_S           0x0788     /* Signature s */

/* ECDSA verification */

#define PKA_ECDSAVERIF_IN_ORDER_NBITS 0x0408     /* Curve order n bits */
#define PKA_ECDSAVERIF_IN_MOD_NBITS   0x04c8     /* Modulus p number of bits */
#define PKA_ECDSAVERIF_IN_A_SIGN      0x0468     /* Sign of coefficient a */
#define PKA_ECDSAVERIF_IN_A           0x0470     /* |a| */
#define PKA_ECDSAVERIF_IN_MOD_P       0x04d0     /* Modulus p */
#define PKA_ECDSAVERIF_IN_GX          0x0678     /* Base point x */
#define PKA_ECDSAVERIF_IN_GY          0x06d0     /* Base point y */
#define PKA_ECDSAVERIF_IN_QX          0x12f8     /* Public key x */
#define PKA_ECDSAVERIF_IN_QY          0x1350     /* Public key y */
#define PKA_ECDSAVERIF_IN_R           0x10e0     /* Signature r */
#define PKA_ECDSAVERIF_IN_S           0x0c68     /* Signature s */
#define PKA_ECDSAVERIF_IN_HASH        0x13a8     /* Hash e */
#define PKA_ECDSAVERIF_IN_ORDER_N     0x1088     /* Curve order n */
#define PKA_ECDSAVERIF_OUT_RESULT     0x05d0     /* PKA_NO_ERROR if valid */

#endif /* __ARCH_ARM_SRC_STM32H5_HARDWARE_STM32_PKA_H */
