/****************************************************************************
 * arch/arm/src/stm32h5/stm32_aes.h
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

#ifndef __ARCH_ARM_SRC_STM32H5_STM32_AES_H
#define __ARCH_ARM_SRC_STM32H5_STM32_AES_H

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>

#include <stdbool.h>
#include <stddef.h>

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/* AES block size in bytes */

#define STM32_AES_BLOCK_SIZE  16

/* Engines of stm32_aes_cypher() */

#define STM32_AES_ENGINE_AES  0   /* AES coprocessor */
#define STM32_AES_ENGINE_SAES 1   /* Secure AES coprocessor */

/* Chaining modes of stm32_aes_cypher().  These do not depend on
 * CONFIG_CRYPTO_AES, which is what defines the AES_MODE_* values of
 * include/nuttx/crypto/crypto.h.
 */

#define STM32_AES_MODE_ECB    0
#define STM32_AES_MODE_CBC    1
#define STM32_AES_MODE_CTR    2

/* The engine that aes_cypher() and the cryptodev driver use by default:
 * the AES when it is enabled, else the SAES.
 */

#if defined(CONFIG_STM32_AES)
#  define STM32_AES_ENGINE_DEFAULT STM32_AES_ENGINE_AES
#elif defined(CONFIG_STM32_SAES)
#  define STM32_AES_ENGINE_DEFAULT STM32_AES_ENGINE_SAES
#endif

/****************************************************************************
 * Public Function Prototypes
 ****************************************************************************/

#ifndef __ASSEMBLY__

#if defined(__cplusplus)
extern "C"
{
#endif

/****************************************************************************
 * Name: stm32_aes_cypher
 *
 * Description:
 *   Encrypt or decrypt a buffer with the AES or the SAES in ECB, CBC or
 *   CTR mode, by polling (no DMA, no interrupt).  Each engine is shared:
 *   calls are serialized with a mutex, so this must be called from a task.
 *
 *   The hardware supports 128 and 256-bit keys.  192-bit keys are handled
 *   in software (crypto/aes.c) when CONFIG_CRYPTO_SW_AES is enabled, and
 *   rejected otherwise.
 *
 * Input Parameters:
 *   engine  - STM32_AES_ENGINE_AES or STM32_AES_ENGINE_SAES.
 *   out     - Output buffer, size bytes.  May be the same as in.
 *   in      - Input buffer, size bytes.  No alignment is required.
 *   size    - Number of bytes.  A multiple of 16 in ECB and CBC modes; any
 *             value in CTR mode (a short last block is padded with zeros
 *             and the padding is discarded).
 *   iv      - 16-byte IV (CBC) or initial counter block (CTR).  Not used
 *             in ECB mode.  Only the 32 least significant bits of the
 *             counter block are incremented, as the hardware does.
 *   key     - The key, keysize bytes.
 *   keysize - 16, 32, or 24 with CONFIG_CRYPTO_SW_AES.
 *   mode    - STM32_AES_MODE_ECB, STM32_AES_MODE_CBC or STM32_AES_MODE_CTR.
 *   encrypt - true to encrypt, false to decrypt.
 *
 * Returned Value:
 *   Zero on success; a negated errno value on failure.
 *
 ****************************************************************************/

int stm32_aes_cypher(int engine, void *out, const void *in, size_t size,
                     const void *iv, const void *key, size_t keysize,
                     int mode, bool encrypt);

#if defined(__cplusplus)
}
#endif

#endif /* __ASSEMBLY__ */
#endif /* __ARCH_ARM_SRC_STM32H5_STM32_AES_H */
