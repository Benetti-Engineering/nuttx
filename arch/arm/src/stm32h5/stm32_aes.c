/****************************************************************************
 * arch/arm/src/stm32h5/stm32_aes.c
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

#include <sys/param.h>
#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include <nuttx/crypto/crypto.h>
#include <nuttx/kmalloc.h>
#include <nuttx/mutex.h>

#ifdef CONFIG_CRYPTO_SW_AES
#  include <crypto/aes.h>
#endif

#include "arm_internal.h"
#include "chip.h"
#include "hardware/stm32_aes.h"
#include "hardware/stm32_rcc.h"
#include "stm32_aes.h"

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/* Number of polls before giving up.  A block takes about 50 clock cycles
 * on the AES and a few hundred on the SAES; this is only a safety net.
 */

#define AES_TIMEOUT_COUNT  1000000

/* Errors reported in AES_ISR */

#define AES_INT_ERRORS     (AES_INT_RWEIF | AES_INT_KEIF | AES_INT_RNGEIF)

/****************************************************************************
 * Private Types
 ****************************************************************************/

struct stm32_aes_engine_s
{
  uintptr_t base;    /* Register base address */
  uint32_t  rstbit;  /* Reset bit in RCC_AHB2RSTR */
  bool      saes;    /* The engine is the SAES */
  bool      ready;   /* Reset and initialized */
  mutex_t   lock;    /* Serializes the users of the engine */
};

/****************************************************************************
 * Private Data
 ****************************************************************************/

static struct stm32_aes_engine_s g_stm32_aes[2] =
{
  {
    STM32_AES_BASE, RCC_AHB2RSTR_AESRST, false, false, NXMUTEX_INITIALIZER
  },
  {
    STM32_SAES_BASE, RCC_AHB2RSTR_SAESRST, true, false, NXMUTEX_INITIALIZER
  },
};

/****************************************************************************
 * Private Functions
 ****************************************************************************/

/****************************************************************************
 * Name: stm32_aes_be32
 ****************************************************************************/

static uint32_t stm32_aes_be32(FAR const uint8_t *p)
{
  return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
         ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

/****************************************************************************
 * Name: stm32_aes_wait
 *
 * Description:
 *   Wait until (reg & mask) == value.
 *
 ****************************************************************************/

static int stm32_aes_wait(uintptr_t reg, uint32_t mask, uint32_t value)
{
  int i;

  for (i = 0; i < AES_TIMEOUT_COUNT; i++)
    {
      if ((getreg32(reg) & mask) == value)
        {
          return OK;
        }
    }

  return -ETIMEDOUT;
}

/****************************************************************************
 * Name: stm32_aes_reset
 *
 * Description:
 *   Reset the engine.  The SAES then fetches random numbers from the RNG
 *   (SR.BUSY set) before it can be used: wait for that and check that it
 *   reported no RNG error.
 *
 ****************************************************************************/

static int stm32_aes_reset(FAR struct stm32_aes_engine_s *eng)
{
  int ret;

  modifyreg32(STM32_RCC_AHB2RSTR, 0, eng->rstbit);
  modifyreg32(STM32_RCC_AHB2RSTR, eng->rstbit, 0);

  if (eng->saes)
    {
      ret = stm32_aes_wait(eng->base + STM32_AES_SR_OFFSET, AES_SR_BUSY, 0);
      if (ret < 0)
        {
          return ret;
        }

      if ((getreg32(eng->base + STM32_AES_ISR_OFFSET) &
           AES_INT_RNGEIF) != 0)
        {
          return -EIO;
        }
    }

  eng->ready = true;
  return OK;
}

/****************************************************************************
 * Name: stm32_aes_setkey
 *
 * Description:
 *   Load the key: its first word goes to the highest key register
 *   (KEYR3 for 128 bits, KEYR7 for 256 bits), each word big-endian.
 *   KEYR0 is written last, as the ST HAL does.  The SAES sets KEYVALID
 *   once the whole key is loaded.
 *
 ****************************************************************************/

static int stm32_aes_setkey(FAR struct stm32_aes_engine_s *eng,
                            FAR const uint8_t *key, size_t keysize)
{
  int nwords = keysize / 4;
  int i;

  for (i = 0; i < nwords; i++)
    {
      putreg32(stm32_aes_be32(key + 4 * i),
               eng->base + STM32_AES_KEYR_OFFSET(nwords - 1 - i));
    }

  if (eng->saes)
    {
      return stm32_aes_wait(eng->base + STM32_AES_SR_OFFSET,
                            AES_SR_KEYVALID, AES_SR_KEYVALID);
    }

  return OK;
}

/****************************************************************************
 * Name: stm32_aes_ccf
 *
 * Description:
 *   Wait for the end of a computation, check for errors and clear CCF.
 *
 ****************************************************************************/

static int stm32_aes_ccf(FAR struct stm32_aes_engine_s *eng)
{
  uint32_t isr = 0;
  int ret = -ETIMEDOUT;
  int i;

  for (i = 0; i < AES_TIMEOUT_COUNT; i++)
    {
      isr = getreg32(eng->base + STM32_AES_ISR_OFFSET);
      if ((isr & (AES_INT_CCF | AES_INT_ERRORS)) != 0)
        {
          ret = (isr & AES_INT_ERRORS) != 0 ? -EIO : OK;
          break;
        }
    }

  putreg32(AES_INT_CCF | AES_INT_ERRORS, eng->base + STM32_AES_ICR_OFFSET);
  return ret;
}

/****************************************************************************
 * Name: stm32_aes_hw
 *
 * Description:
 *   Process a buffer with the hardware.  The data are written and read in
 *   memory byte order with DATATYPE = 8-bit (byte swap), so that the
 *   engine sees the 128-bit blocks in the big-endian order of the AES
 *   specification.
 *
 ****************************************************************************/

static int stm32_aes_hw(FAR struct stm32_aes_engine_s *eng,
                        FAR uint8_t *out, FAR const uint8_t *in,
                        size_t size, FAR const uint8_t *iv,
                        FAR const uint8_t *key, size_t keysize, int mode,
                        bool encrypt)
{
  uintptr_t base = eng->base;
  uint8_t tmp[STM32_AES_BLOCK_SIZE];
  uint32_t word;
  uint32_t cr;
  size_t nbytes;
  int ret;
  int i;

  if (!eng->ready)
    {
      ret = stm32_aes_reset(eng);
      if (ret < 0)
        {
          goto errout;
        }
    }

  cr = AES_CR_DATATYPE_8 | AES_CR_KMOD_NORMAL | AES_CR_KEYSEL_SOFTWARE;
  cr |= keysize == 32 ? AES_CR_KEYSIZE : 0;
  cr |= mode == STM32_AES_MODE_CBC ? AES_CR_CHMOD_CBC :
        mode == STM32_AES_MODE_CTR ? AES_CR_CHMOD_CTR : AES_CR_CHMOD_ECB;

  /* The configuration is only changed while the engine is not busy and
   * not enabled.
   */

  ret = stm32_aes_wait(base + STM32_AES_SR_OFFSET, AES_SR_BUSY, 0);
  if (ret < 0)
    {
      goto errout;
    }

  putreg32(0, base + STM32_AES_CR_OFFSET);
  putreg32(AES_INT_CCF | AES_INT_ERRORS, base + STM32_AES_ICR_OFFSET);

  if (!encrypt && mode != STM32_AES_MODE_CTR)
    {
      /* ECB and CBC decryption: derive the decryption key (mode 2), then
       * select mode 3.  The derived key stays in the key registers.
       */

      putreg32(cr | AES_CR_MODE_KEYDERIV, base + STM32_AES_CR_OFFSET);
      ret = stm32_aes_setkey(eng, key, keysize);
      if (ret < 0)
        {
          goto errout;
        }

      putreg32(cr | AES_CR_MODE_KEYDERIV | AES_CR_EN,
               base + STM32_AES_CR_OFFSET);
      ret = stm32_aes_ccf(eng);
      if (ret < 0)
        {
          goto errout;
        }

      putreg32(cr | AES_CR_MODE_DECRYPT, base + STM32_AES_CR_OFFSET);
    }
  else
    {
      /* Encryption, and CTR in both directions (the keystream is always
       * produced by encrypting the counter block).
       */

      putreg32(cr | AES_CR_MODE_ENCRYPT, base + STM32_AES_CR_OFFSET);
      ret = stm32_aes_setkey(eng, key, keysize);
      if (ret < 0)
        {
          goto errout;
        }
    }

  /* IVR3 holds the first (most significant) word of the IV.  In CTR mode
   * the engine increments the 32 bits of IVR0.
   */

  if (mode != STM32_AES_MODE_ECB)
    {
      for (i = 0; i < 4; i++)
        {
          putreg32(stm32_aes_be32(iv + 4 * i),
                   base + STM32_AES_IVR_OFFSET(3 - i));
        }
    }

  modifyreg32(base + STM32_AES_CR_OFFSET, 0, AES_CR_EN);

  while (size > 0)
    {
      nbytes = MIN(size, STM32_AES_BLOCK_SIZE);

      /* A short last block (CTR only) is padded with zeros */

      memset(tmp, 0, sizeof(tmp));
      memcpy(tmp, in, nbytes);

      for (i = 0; i < 4; i++)
        {
          memcpy(&word, tmp + 4 * i, 4);
          putreg32(word, base + STM32_AES_DINR_OFFSET);
        }

      ret = stm32_aes_ccf(eng);
      if (ret < 0)
        {
          goto errout;
        }

      for (i = 0; i < 4; i++)
        {
          word = getreg32(base + STM32_AES_DOUTR_OFFSET);
          memcpy(tmp + 4 * i, &word, 4);
        }

      memcpy(out, tmp, nbytes);
      in   += nbytes;
      out  += nbytes;
      size -= nbytes;
    }

  putreg32(0, base + STM32_AES_CR_OFFSET);
  explicit_bzero(tmp, sizeof(tmp));
  return OK;

errout:

  /* Reset the engine before its next use */

  putreg32(0, base + STM32_AES_CR_OFFSET);
  explicit_bzero(tmp, sizeof(tmp));
  eng->ready = false;
  return ret;
}

#ifdef CONFIG_CRYPTO_SW_AES

/****************************************************************************
 * Name: stm32_aes_sw
 *
 * Description:
 *   Software version of stm32_aes_hw() for the 192-bit keys that the
 *   hardware does not support.
 *
 ****************************************************************************/

static int stm32_aes_sw(FAR uint8_t *out, FAR const uint8_t *in,
                        size_t size, FAR const uint8_t *iv,
                        FAR const uint8_t *key, size_t keysize, int mode,
                        bool encrypt)
{
  FAR AES_CTX *ctx;
  uint8_t chain[STM32_AES_BLOCK_SIZE];
  uint8_t blk[STM32_AES_BLOCK_SIZE];
  uint8_t save[STM32_AES_BLOCK_SIZE];
  size_t nbytes;
  uint32_t ctr;
  int i;

  ctx = kmm_malloc(sizeof(*ctx));
  if (ctx == NULL)
    {
      return -ENOMEM;
    }

  if (aes_setkey(ctx, key, keysize) < 0)
    {
      kmm_free(ctx);
      return -EINVAL;
    }

  if (mode != STM32_AES_MODE_ECB)
    {
      memcpy(chain, iv, sizeof(chain));
    }

  while (size > 0)
    {
      nbytes = MIN(size, STM32_AES_BLOCK_SIZE);
      memset(blk, 0, sizeof(blk));
      memcpy(blk, in, nbytes);

      switch (mode)
        {
          case STM32_AES_MODE_CBC:
            if (encrypt)
              {
                for (i = 0; i < STM32_AES_BLOCK_SIZE; i++)
                  {
                    blk[i] ^= chain[i];
                  }

                aes_encrypt(ctx, blk, chain);
                memcpy(blk, chain, sizeof(blk));
              }
            else
              {
                memcpy(save, blk, sizeof(save));
                aes_decrypt(ctx, save, blk);
                for (i = 0; i < STM32_AES_BLOCK_SIZE; i++)
                  {
                    blk[i] ^= chain[i];
                  }

                memcpy(chain, save, sizeof(chain));
              }
            break;

          case STM32_AES_MODE_CTR:
            aes_encrypt(ctx, chain, save);
            for (i = 0; i < STM32_AES_BLOCK_SIZE; i++)
              {
                blk[i] ^= save[i];
              }

            ctr = stm32_aes_be32(chain + 12) + 1;
            chain[12] = (uint8_t)(ctr >> 24);
            chain[13] = (uint8_t)(ctr >> 16);
            chain[14] = (uint8_t)(ctr >> 8);
            chain[15] = (uint8_t)ctr;
            break;

          default:
            memcpy(save, blk, sizeof(save));
            if (encrypt)
              {
                aes_encrypt(ctx, save, blk);
              }
            else
              {
                aes_decrypt(ctx, save, blk);
              }
            break;
        }

      memcpy(out, blk, nbytes);
      in   += nbytes;
      out  += nbytes;
      size -= nbytes;
    }

  explicit_bzero(ctx, sizeof(*ctx));
  explicit_bzero(blk, sizeof(blk));
  explicit_bzero(save, sizeof(save));
  kmm_free(ctx);
  return OK;
}

#endif /* CONFIG_CRYPTO_SW_AES */

/****************************************************************************
 * Public Functions
 ****************************************************************************/

/****************************************************************************
 * Name: stm32_aes_cypher
 *
 * Description:
 *   See stm32_aes.h.
 *
 ****************************************************************************/

int stm32_aes_cypher(int engine, void *out, const void *in, size_t size,
                     const void *iv, const void *key, size_t keysize,
                     int mode, bool encrypt)
{
  FAR struct stm32_aes_engine_s *eng;
  int ret;

  switch (engine)
    {
#ifdef CONFIG_STM32_AES
      case STM32_AES_ENGINE_AES:
#endif
#ifdef CONFIG_STM32_SAES
      case STM32_AES_ENGINE_SAES:
#endif
        eng = &g_stm32_aes[engine];
        break;

      default:
        return -ENODEV;
    }

  if (out == NULL || in == NULL || key == NULL ||
      (mode != STM32_AES_MODE_ECB && iv == NULL))
    {
      return -EINVAL;
    }

  if (mode != STM32_AES_MODE_ECB && mode != STM32_AES_MODE_CBC &&
      mode != STM32_AES_MODE_CTR)
    {
      return -EINVAL;
    }

  if (mode != STM32_AES_MODE_CTR && (size % STM32_AES_BLOCK_SIZE) != 0)
    {
      return -EINVAL;
    }

  if (keysize != 16 && keysize != 24 && keysize != 32)
    {
      return -EINVAL;
    }

  if (size == 0)
    {
      return OK;
    }

  if (keysize == 24)
    {
#ifdef CONFIG_CRYPTO_SW_AES
      return stm32_aes_sw(out, in, size, iv, key, keysize, mode, encrypt);
#else
      return -EINVAL;
#endif
    }

  ret = nxmutex_lock(&eng->lock);
  if (ret < 0)
    {
      return ret;
    }

  ret = stm32_aes_hw(eng, out, in, size, iv, key, keysize, mode, encrypt);
  nxmutex_unlock(&eng->lock);
  return ret;
}

#ifdef CONFIG_CRYPTO_AES

/****************************************************************************
 * Name: aes_cypher
 *
 * Description:
 *   AES-ECB, AES-CBC and AES-CTR for the crypto API
 *   (include/nuttx/crypto/crypto.h), on the AES, or on the SAES when the
 *   AES is not enabled.
 *
 ****************************************************************************/

int aes_cypher(void *out, const void *in, size_t size,
               const void *iv, const void *key, size_t keysize,
               int mode, int encrypt)
{
  int stmode;

  switch (mode)
    {
      case AES_MODE_ECB:
        stmode = STM32_AES_MODE_ECB;
        break;

      case AES_MODE_CBC:
        stmode = STM32_AES_MODE_CBC;
        break;

      case AES_MODE_CTR:
        stmode = STM32_AES_MODE_CTR;
        break;

      default:
        return -EINVAL;
    }

  return stm32_aes_cypher(STM32_AES_ENGINE_DEFAULT, out, in, size, iv, key,
                          keysize, stmode, encrypt != CYPHER_DECRYPT);
}

#endif /* CONFIG_CRYPTO_AES */
