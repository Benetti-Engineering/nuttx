/****************************************************************************
 * arch/arm/src/stm32h5/stm32_crypto.c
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
#include <assert.h>
#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <strings.h>

#include <crypto/cryptodev.h>
#include <crypto/xform.h>
#include <nuttx/kmalloc.h>
#include <nuttx/mutex.h>

#include "arm_internal.h"
#include "chip.h"
#include "hardware/stm32_hash.h"
#include "hardware/stm32_rcc.h"
#include "stm32_aes.h"

#ifdef CONFIG_STM32_PKA
#  include "stm32_pka.h"
#endif

#ifdef CONFIG_STM32_CRC
#  include "stm32_crc.h"
#endif

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/* The cryptodev driver of the HASH (SHA-1, SHA-224, SHA-256, SHA-384,
 * SHA-512 and their HMAC) and of the AES and SAES (AES-CBC, AES-CTR).
 * All the units are used by polling.
 *
 * AES: each request is handed to stm32_aes_cypher().  The chaining state
 * of a session (next CBC IV, CTR counter block and unused keystream bytes)
 * is kept here, so that requests flagged CRD_F_UPDATE continue the
 * previous one as the software driver does.  The AES-CTR counter block
 * follows RFC 3686: 4-byte nonce (the last 4 bytes of the key), 8-byte IV,
 * 32-bit big-endian block counter starting at 1.  When both the AES and
 * the SAES are enabled, they are registered as two drivers and the crypto
 * framework spreads the sessions over them.
 *
 * HASH: a message may be spread over many requests (CRD_F_UPDATE) and
 * several sessions may have a message in progress, so the HASH state of a
 * session is swapped in and out with the context swap registers (CSR).
 * The ST HAL saves the context only when the HASH waits for a new block
 * (SR.DINIS = 1, after writing SR.NBWE words), not in the middle of a
 * block.  So the data of a session are buffered here and given to the
 * HASH NBWE words at a time, each time waiting for DINIS: at the end of
 * every request the HASH is at such a point, and the context of the
 * session can be saved when another session needs the HASH.  The last
 * buffered bytes are written when the digest is read.  The HMAC key phase
 * runs when the session first needs the HASH, just before its first data,
 * so a context is never saved right after the key phase.
 */

#if defined(CONFIG_STM32_AES) || defined(CONFIG_STM32_SAES)
#  define HAVE_AES 1
#endif

#if defined(HAVE_AES) || defined(CONFIG_STM32_HASH)
#  define HAVE_ALGS 1
#endif

/* Number of polls of HASH_SR before giving up.  A block takes well under
 * a hundred HASH clock cycles; this is only a safety net.
 */

#define HASH_TIMEOUT_COUNT  1000000

/* Bytes buffered per hash session: more than the largest NBWE (31 words,
 * the width of the field).
 */

#define HASH_BUFSIZE        136

/* Words of a saved HASH context: IMR, STR, CR and the CSR registers */

#define HASH_CTXWORDS       (3 + STM32_HASH_NCSR)

/****************************************************************************
 * Private Types
 ****************************************************************************/

#ifdef CONFIG_STM32_HASH
struct stm32_hashctx_s
{
  uint32_t cr;                         /* HASH_CR configuration */
  uint32_t dsize;                      /* Digest size in bytes */
  FAR uint8_t *key;                    /* HMAC key */
  uint32_t klen;                       /* HMAC key length in bytes */
  bool hmac;                           /* HMAC mode */
  bool saved;                          /* Message in progress, in ctx[] */
  bool failed;                         /* Message dropped after an error */
  uint32_t blen;                       /* Bytes in buf */
  uint8_t buf[HASH_BUFSIZE];           /* Data not given to the HASH yet */
  uint32_t ctx[HASH_CTXWORDS];         /* Saved HASH context */
};
#endif

struct stm32_crypto_data
{
  int alg;                             /* CRYPTO_* algorithm */
#ifdef HAVE_AES
  int engine;                          /* STM32_AES_ENGINE_* */
#endif
  union
    {
#ifdef HAVE_AES
      struct
        {
          uint8_t iv[STM32_AES_BLOCK_SIZE];  /* CBC IV / CTR counter */
          uint8_t ks[STM32_AES_BLOCK_SIZE];  /* CTR keystream block */
          uint8_t ksoff;                     /* First unused byte of ks */
        } aes;
#endif
#ifdef CONFIG_STM32_HASH
      FAR struct stm32_hashctx_s *hash;
#endif
      int dummy;
    } u;
  FAR struct stm32_crypto_data *next;
};

/****************************************************************************
 * Private Data
 ****************************************************************************/

#ifdef HAVE_ALGS
static mutex_t g_stm32_crypto_lock = NXMUTEX_INITIALIZER;
static FAR struct stm32_crypto_data **g_stm32_sessions;
static uint32_t g_stm32_sesnum;
#endif

#ifdef CONFIG_STM32_HASH
static FAR struct stm32_hashctx_s *g_hash_cur;  /* State in the HASH */
static bool g_hash_ready;
#endif

/****************************************************************************
 * Private Functions
 ****************************************************************************/

#ifdef HAVE_AES

/****************************************************************************
 * Name: stm32_aes_ctr_add
 *
 * Description:
 *   Add n to the 32-bit big-endian block counter of a CTR counter block,
 *   modulo 2^32, as the AES does.
 *
 ****************************************************************************/

static void stm32_aes_ctr_add(FAR uint8_t *block, uint32_t n)
{
  uint32_t ctr;

  ctr = ((uint32_t)block[12] << 24) | ((uint32_t)block[13] << 16) |
        ((uint32_t)block[14] << 8) | (uint32_t)block[15];
  ctr += n;
  block[12] = (uint8_t)(ctr >> 24);
  block[13] = (uint8_t)(ctr >> 16);
  block[14] = (uint8_t)(ctr >> 8);
  block[15] = (uint8_t)ctr;
}

/****************************************************************************
 * Name: stm32_aes_klen_ok
 ****************************************************************************/

static bool stm32_aes_klen_ok(uint32_t klen)
{
#ifdef CONFIG_CRYPTO_SW_AES
  if (klen == 24)
    {
      return true;
    }
#endif

  return klen == 16 || klen == 32;
}

/****************************************************************************
 * Name: stm32_crypto_cbc
 *
 * Description:
 *   AES-CBC request.  The IV of the request is used unless CRD_F_UPDATE is
 *   set, in which case the chain of the previous request is continued.
 *
 ****************************************************************************/

static int stm32_crypto_cbc(FAR struct stm32_crypto_data *sw,
                            FAR struct cryptop *crp,
                            FAR struct cryptodesc *crd)
{
  FAR const uint8_t *src = (FAR const uint8_t *)crp->crp_buf +
                           crd->crd_skip;
  FAR uint8_t *dst = (FAR uint8_t *)crp->crp_dst;
  uint8_t next[STM32_AES_BLOCK_SIZE];
  bool encrypt = (crd->crd_flags & CRD_F_ENCRYPT) != 0;
  size_t len = crd->crd_len;
  int ret;

  if (dst == NULL || (len % STM32_AES_BLOCK_SIZE) != 0)
    {
      return -EINVAL;
    }

  if ((crd->crd_flags & CRD_F_UPDATE) == 0)
    {
      if (crp->crp_iv == NULL)
        {
          return -EINVAL;
        }

      memcpy(sw->u.aes.iv, crp->crp_iv, STM32_AES_BLOCK_SIZE);
    }

  if (len == 0)
    {
      return OK;
    }

  /* The next IV is the last ciphertext block: the input when decrypting
   * (save it now, the output may overwrite it), the output when
   * encrypting.
   */

  if (!encrypt)
    {
      memcpy(next, src + len - STM32_AES_BLOCK_SIZE, STM32_AES_BLOCK_SIZE);
    }

  ret = stm32_aes_cypher(sw->engine, dst, src, len, sw->u.aes.iv,
                         crd->crd_key, crd->crd_klen / 8,
                         STM32_AES_MODE_CBC, encrypt);
  if (ret < 0)
    {
      return ret;
    }

  if (encrypt)
    {
      memcpy(sw->u.aes.iv, dst + len - STM32_AES_BLOCK_SIZE,
             STM32_AES_BLOCK_SIZE);
    }
  else
    {
      memcpy(sw->u.aes.iv, next, STM32_AES_BLOCK_SIZE);
    }

  return OK;
}

/****************************************************************************
 * Name: stm32_crypto_ctr
 *
 * Description:
 *   AES-CTR request (RFC 3686).  A request may end in the middle of a
 *   block: the rest of the keystream block is kept for the next request
 *   flagged CRD_F_UPDATE.
 *
 ****************************************************************************/

static int stm32_crypto_ctr(FAR struct stm32_crypto_data *sw,
                            FAR struct cryptop *crp,
                            FAR struct cryptodesc *crd)
{
  FAR const uint8_t *src = (FAR const uint8_t *)crp->crp_buf +
                           crd->crd_skip;
  FAR uint8_t *dst = (FAR uint8_t *)crp->crp_dst;
  FAR const uint8_t *key = (FAR const uint8_t *)crd->crd_key;
  size_t keysize = crd->crd_klen / 8 - AESCTR_NONCESIZE;
  size_t len = crd->crd_len;
  size_t nbytes;
  int ret;

  if (dst == NULL)
    {
      return -EINVAL;
    }

  if ((crd->crd_flags & CRD_F_UPDATE) == 0)
    {
      if (crp->crp_iv == NULL)
        {
          return -EINVAL;
        }

      memcpy(sw->u.aes.iv, key + keysize, AESCTR_NONCESIZE);
      memcpy(sw->u.aes.iv + AESCTR_NONCESIZE, crp->crp_iv, AESCTR_IVSIZE);
      memset(sw->u.aes.iv + AESCTR_NONCESIZE + AESCTR_IVSIZE, 0, 4);
      stm32_aes_ctr_add(sw->u.aes.iv, 1);
      sw->u.aes.ksoff = STM32_AES_BLOCK_SIZE;
    }

  /* Use what is left of the keystream block of the previous request */

  while (len > 0 && sw->u.aes.ksoff < STM32_AES_BLOCK_SIZE)
    {
      *dst++ = *src++ ^ sw->u.aes.ks[sw->u.aes.ksoff++];
      len--;
    }

  /* Whole blocks */

  nbytes = len & ~(size_t)(STM32_AES_BLOCK_SIZE - 1);
  if (nbytes > 0)
    {
      ret = stm32_aes_cypher(sw->engine, dst, src, nbytes, sw->u.aes.iv,
                             key, keysize, STM32_AES_MODE_CTR, true);
      if (ret < 0)
        {
          return ret;
        }

      stm32_aes_ctr_add(sw->u.aes.iv, nbytes / STM32_AES_BLOCK_SIZE);
      src += nbytes;
      dst += nbytes;
      len -= nbytes;
    }

  /* Partial last block: encrypt it padded with zeros, so that the bytes
   * after the message are the keystream bytes kept for the next request.
   */

  if (len > 0)
    {
      memset(sw->u.aes.ks, 0, STM32_AES_BLOCK_SIZE);
      memcpy(sw->u.aes.ks, src, len);
      ret = stm32_aes_cypher(sw->engine, sw->u.aes.ks, sw->u.aes.ks,
                             STM32_AES_BLOCK_SIZE, sw->u.aes.iv, key,
                             keysize, STM32_AES_MODE_CTR, true);
      if (ret < 0)
        {
          return ret;
        }

      memcpy(dst, sw->u.aes.ks, len);
      stm32_aes_ctr_add(sw->u.aes.iv, 1);
      sw->u.aes.ksoff = len;
    }

  return OK;
}

#endif /* HAVE_AES */

#ifdef CONFIG_STM32_HASH

/****************************************************************************
 * Name: stm32_hash_wait
 *
 * Description:
 *   Wait until (HASH_SR & mask) == value.
 *
 ****************************************************************************/

static int stm32_hash_wait(uint32_t mask, uint32_t value)
{
  int i;

  for (i = 0; i < HASH_TIMEOUT_COUNT; i++)
    {
      if ((getreg32(STM32_HASH_SR) & mask) == value)
        {
          return OK;
        }
    }

  return -ETIMEDOUT;
}

/****************************************************************************
 * Name: stm32_hash_din
 *
 * Description:
 *   Write bytes to HASH_DIN.  With DATATYPE = 8-bit (byte swap) the words
 *   are written in memory order; the bytes of a short last word are in its
 *   least significant bytes, as the ST HAL does.  A write is stalled by
 *   the HASH while it processes a block.
 *
 ****************************************************************************/

static void stm32_hash_din(FAR const uint8_t *buf, size_t len)
{
  uint32_t word;

  while (len >= 4)
    {
      memcpy(&word, buf, 4);
      putreg32(word, STM32_HASH_DIN);
      buf += 4;
      len -= 4;
    }

  if (len > 0)
    {
      word = 0;
      memcpy(&word, buf, len);
      putreg32(word, STM32_HASH_DIN);
    }
}

/****************************************************************************
 * Name: stm32_hash_dcal
 *
 * Description:
 *   Write the last bytes of a phase, set the number of valid bits of the
 *   last word (NBLW, 0 = all 32) and start the calculation (DCAL).  NBLW
 *   is written before DCAL, not in the same write.
 *
 ****************************************************************************/

static void stm32_hash_dcal(FAR const uint8_t *buf, size_t len)
{
  uint32_t str = HASH_STR_NBLW(8 * (len % 4));

  putreg32(str, STM32_HASH_STR);
  stm32_hash_din(buf, len);
  putreg32(str | HASH_STR_DCAL, STM32_HASH_STR);
}

/****************************************************************************
 * Name: stm32_hash_abort
 *
 * Description:
 *   Drop the message of a session after an error and reset the HASH.  The
 *   contexts saved by the other sessions stay valid.  The next requests of
 *   the message fail, up to the one that reads the digest.
 *
 ****************************************************************************/

static void stm32_hash_abort(FAR struct stm32_hashctx_s *hc)
{
  modifyreg32(STM32_RCC_AHB2RSTR, 0, RCC_AHB2RSTR_HASHRST);
  modifyreg32(STM32_RCC_AHB2RSTR, RCC_AHB2RSTR_HASHRST, 0);

  g_hash_cur = NULL;
  hc->saved  = false;
  hc->failed = true;
  hc->blen   = 0;
}

/****************************************************************************
 * Name: stm32_hash_load
 *
 * Description:
 *   Put the state of a session in the HASH: save the context of the
 *   session using the HASH, then restore the context of this session or
 *   start a new message (with the HMAC key phase in HMAC mode).
 *
 ****************************************************************************/

static int stm32_hash_load(FAR struct stm32_hashctx_s *hc)
{
  FAR struct stm32_hashctx_s *cur = g_hash_cur;
  int ret;
  int i;

  if (cur == hc)
    {
      return OK;
    }

  if (!g_hash_ready)
    {
      modifyreg32(STM32_RCC_AHB2RSTR, 0, RCC_AHB2RSTR_HASHRST);
      modifyreg32(STM32_RCC_AHB2RSTR, RCC_AHB2RSTR_HASHRST, 0);
      g_hash_ready = true;
    }

  if (cur != NULL)
    {
      /* Save the context (IMR, STR, CR, then the CSR registers) */

      ret = stm32_hash_wait(HASH_SR_BUSY, 0);
      if (ret < 0)
        {
          stm32_hash_abort(cur);
          return ret;
        }

      cur->ctx[0] = getreg32(STM32_HASH_IMR) &
                    (HASH_IMR_DINIE | HASH_IMR_DCIE);
      cur->ctx[1] = getreg32(STM32_HASH_STR) & HASH_STR_NBLW_MASK;
      cur->ctx[2] = getreg32(STM32_HASH_CR) &
                    (HASH_CR_DMAE | HASH_CR_DATATYPE_MASK | HASH_CR_MODE |
                     HASH_CR_ALGO_MASK | HASH_CR_LKEY | HASH_CR_MDMAT);
      for (i = 0; i < STM32_HASH_NCSR; i++)
        {
          cur->ctx[3 + i] = getreg32(STM32_HASH_CSR(i));
        }

      cur->saved = true;
    }

  g_hash_cur = hc;

  if (hc->saved)
    {
      /* Restore IMR, STR and CR, set INIT, then restore the CSR */

      putreg32(hc->ctx[0], STM32_HASH_IMR);
      putreg32(hc->ctx[1], STM32_HASH_STR);
      putreg32(hc->ctx[2], STM32_HASH_CR);
      putreg32(hc->ctx[2] | HASH_CR_INIT, STM32_HASH_CR);
      for (i = 0; i < STM32_HASH_NCSR; i++)
        {
          putreg32(hc->ctx[3 + i], STM32_HASH_CSR(i));
        }

      hc->saved = false;
      return OK;
    }

  /* New message */

  putreg32(0, STM32_HASH_IMR);
  putreg32(hc->cr | HASH_CR_INIT, STM32_HASH_CR);

  if (hc->hmac)
    {
      /* Inner key phase.  A key longer than the block (CR.LKEY) is hashed
       * by the HASH itself.
       */

      stm32_hash_dcal(hc->key, hc->klen);
      ret = stm32_hash_wait(HASH_SR_BUSY, 0);
      if (ret < 0)
        {
          stm32_hash_abort(hc);
          return ret;
        }
    }

  return OK;
}

/****************************************************************************
 * Name: stm32_hash_update
 *
 * Description:
 *   Add message bytes.  They are buffered; whenever the buffer is full,
 *   SR.NBWE words are given to the HASH and DINIS is waited for.
 *
 ****************************************************************************/

static int stm32_hash_update(FAR struct stm32_hashctx_s *hc,
                             FAR const uint8_t *buf, size_t len)
{
  uint32_t nbytes;
  int ret;

  if (hc->failed)
    {
      return -EIO;
    }

  while (len > 0)
    {
      nbytes = MIN(len, HASH_BUFSIZE - hc->blen);
      memcpy(hc->buf + hc->blen, buf, nbytes);
      hc->blen += nbytes;
      buf      += nbytes;
      len      -= nbytes;

      if (hc->blen < HASH_BUFSIZE)
        {
          break;
        }

      ret = stm32_hash_load(hc);
      if (ret < 0)
        {
          return ret;
        }

      nbytes = 4 * ((getreg32(STM32_HASH_SR) & HASH_SR_NBWE_MASK) >>
                    HASH_SR_NBWE_SHIFT);
      if (nbytes == 0 || nbytes >= hc->blen)
        {
          stm32_hash_abort(hc);
          return -EIO;
        }

      stm32_hash_din(hc->buf, nbytes);
      hc->blen -= nbytes;
      memmove(hc->buf, hc->buf + nbytes, hc->blen);

      ret = stm32_hash_wait(HASH_SR_DINIS, HASH_SR_DINIS);
      if (ret < 0)
        {
          stm32_hash_abort(hc);
          return ret;
        }
    }

  return OK;
}

/****************************************************************************
 * Name: stm32_hash_final
 *
 * Description:
 *   End the message and read the digest into mac.  In HMAC mode the inner
 *   hash is calculated first, then the key is given again for the outer
 *   hash.  The HASH pads the message itself.
 *
 ****************************************************************************/

static int stm32_hash_final(FAR struct stm32_hashctx_s *hc,
                            FAR uint8_t *mac)
{
  uint32_t word;
  uint32_t i;
  int ret;

  if (hc->failed)
    {
      hc->failed = false;
      return -EIO;
    }

  ret = stm32_hash_load(hc);
  if (ret < 0)
    {
      hc->failed = false;
      return ret;
    }

  /* DCIS is cleared by writing 0 */

  putreg32(0, STM32_HASH_SR);
  stm32_hash_dcal(hc->buf, hc->blen);

  if (hc->hmac)
    {
      ret = stm32_hash_wait(HASH_SR_BUSY, 0);
      if (ret < 0)
        {
          goto errout;
        }

      stm32_hash_dcal(hc->key, hc->klen);
    }

  ret = stm32_hash_wait(HASH_SR_DCIS, HASH_SR_DCIS);
  if (ret < 0)
    {
      goto errout;
    }

  for (i = 0; mac != NULL && i < hc->dsize / 4; i++)
    {
      word = __builtin_bswap32(getreg32(STM32_HASH_HR(i)));
      memcpy(mac + 4 * i, &word, 4);
    }

  g_hash_cur = NULL;
  explicit_bzero(hc->buf, sizeof(hc->buf));
  hc->blen = 0;
  return OK;

errout:
  stm32_hash_abort(hc);
  hc->failed = false;
  return ret;
}

/****************************************************************************
 * Name: stm32_hash_newalg
 ****************************************************************************/

static int stm32_hash_newalg(FAR struct stm32_crypto_data *sw,
                             FAR struct cryptoini *cri)
{
  FAR struct stm32_hashctx_s *hc;
  uint32_t blocksize = 64;
  uint32_t algo;
  uint32_t dsize;

  switch (cri->cri_alg)
    {
      case CRYPTO_SHA1:
      case CRYPTO_SHA1_HMAC:
        algo  = HASH_CR_ALGO_SHA1;
        dsize = 20;
        break;

      case CRYPTO_SHA2_224:
      case CRYPTO_SHA2_224_HMAC:
        algo  = HASH_CR_ALGO_SHA224;
        dsize = 28;
        break;

      case CRYPTO_SHA2_256:
      case CRYPTO_SHA2_256_HMAC:
        algo  = HASH_CR_ALGO_SHA256;
        dsize = 32;
        break;

      case CRYPTO_SHA2_384:
      case CRYPTO_SHA2_384_HMAC:
        algo      = HASH_CR_ALGO_SHA384;
        dsize     = 48;
        blocksize = 128;
        break;

      case CRYPTO_SHA2_512:
      case CRYPTO_SHA2_512_HMAC:
        algo      = HASH_CR_ALGO_SHA512;
        dsize     = 64;
        blocksize = 128;
        break;

      default:
        return -EINVAL;
    }

  hc = kmm_zalloc(sizeof(*hc));
  if (hc == NULL)
    {
      return -ENOBUFS;
    }

  sw->u.hash = hc;
  hc->cr     = algo | HASH_CR_DATATYPE_8;
  hc->dsize  = dsize;

  switch (cri->cri_alg)
    {
      case CRYPTO_SHA1_HMAC:
      case CRYPTO_SHA2_224_HMAC:
      case CRYPTO_SHA2_256_HMAC:
      case CRYPTO_SHA2_384_HMAC:
      case CRYPTO_SHA2_512_HMAC:
        hc->hmac = true;
        hc->klen = cri->cri_klen / 8;
        hc->cr  |= HASH_CR_MODE;
        if (hc->klen > blocksize)
          {
            hc->cr |= HASH_CR_LKEY;
          }

        if (hc->klen > 0)
          {
            hc->key = kmm_malloc(hc->klen);
            if (hc->key == NULL)
              {
                return -ENOBUFS;
              }

            memcpy(hc->key, cri->cri_key, hc->klen);
          }
        break;

      default:
        break;
    }

  return OK;
}

#endif /* CONFIG_STM32_HASH */

#ifdef HAVE_ALGS

/****************************************************************************
 * Name: stm32_freesession_locked
 *
 * Description:
 *   Free all the algorithms of a session.  The lock must be held.
 *
 ****************************************************************************/

static int stm32_freesession_locked(uint32_t sid)
{
  FAR struct stm32_crypto_data *sw;
#ifdef CONFIG_STM32_HASH
  FAR struct stm32_hashctx_s *hc;
#endif

  if (sid == 0 || sid >= g_stm32_sesnum || g_stm32_sessions == NULL ||
      g_stm32_sessions[sid] == NULL)
    {
      return -EINVAL;
    }

  while ((sw = g_stm32_sessions[sid]) != NULL)
    {
      g_stm32_sessions[sid] = sw->next;

      switch (sw->alg)
        {
#ifdef CONFIG_STM32_HASH
          case CRYPTO_SHA1:
          case CRYPTO_SHA2_224:
          case CRYPTO_SHA2_256:
          case CRYPTO_SHA2_384:
          case CRYPTO_SHA2_512:
          case CRYPTO_SHA1_HMAC:
          case CRYPTO_SHA2_224_HMAC:
          case CRYPTO_SHA2_256_HMAC:
          case CRYPTO_SHA2_384_HMAC:
          case CRYPTO_SHA2_512_HMAC:
            hc = sw->u.hash;
            if (hc == NULL)
              {
                break;
              }

            if (g_hash_cur == hc)
              {
                g_hash_cur = NULL;
              }

            if (hc->key != NULL)
              {
                explicit_bzero(hc->key, hc->klen);
                kmm_free(hc->key);
              }

            explicit_bzero(hc, sizeof(*hc));
            kmm_free(hc);
            break;
#endif

          default:
            break;
        }

      explicit_bzero(sw, sizeof(*sw));
      kmm_free(sw);
    }

  return OK;
}

/****************************************************************************
 * Name: stm32_newalg
 *
 * Description:
 *   Check and set up one algorithm of a new session.
 *
 ****************************************************************************/

static int stm32_newalg(FAR struct stm32_crypto_data *sw,
                        FAR struct cryptoini *cri, int engine)
{
  sw->alg = cri->cri_alg;

  switch (cri->cri_alg)
    {
#ifdef HAVE_AES
      case CRYPTO_AES_CBC:
      case CRYPTO_AES_192_CBC:
      case CRYPTO_AES_256_CBC:
        sw->engine = engine;
        return stm32_aes_klen_ok(cri->cri_klen / 8) ? OK : -EINVAL;

      case CRYPTO_AES_CTR:

        /* The key is followed by the 4-byte nonce */

        sw->engine = engine;
        sw->u.aes.ksoff = STM32_AES_BLOCK_SIZE;
        return cri->cri_klen / 8 > AESCTR_NONCESIZE &&
               stm32_aes_klen_ok(cri->cri_klen / 8 - AESCTR_NONCESIZE) ?
               OK : -EINVAL;
#endif

#ifdef CONFIG_STM32_HASH
      case CRYPTO_SHA1:
      case CRYPTO_SHA2_224:
      case CRYPTO_SHA2_256:
      case CRYPTO_SHA2_384:
      case CRYPTO_SHA2_512:
      case CRYPTO_SHA1_HMAC:
      case CRYPTO_SHA2_224_HMAC:
      case CRYPTO_SHA2_256_HMAC:
      case CRYPTO_SHA2_384_HMAC:
      case CRYPTO_SHA2_512_HMAC:
        return stm32_hash_newalg(sw, cri);
#endif

      default:
        UNUSED(engine);
        return -EINVAL;
    }
}

/****************************************************************************
 * Name: stm32_newsession
 *
 * Description:
 *   Create a new session whose AES algorithms use the given engine.
 *
 ****************************************************************************/

static int stm32_newsession(FAR uint32_t *sid, FAR struct cryptoini *cri,
                            int engine)
{
  FAR struct stm32_crypto_data **swd;
  FAR struct stm32_crypto_data *sw;
  uint32_t sesnum;
  uint32_t i;
  int ret;

  if (sid == NULL || cri == NULL)
    {
      return -EINVAL;
    }

  ret = nxmutex_lock(&g_stm32_crypto_lock);
  if (ret < 0)
    {
      return ret;
    }

  /* Find a free session; session 0 is never used */

  for (i = 1; i < g_stm32_sesnum; i++)
    {
      if (g_stm32_sessions[i] == NULL)
        {
          break;
        }
    }

  if (g_stm32_sessions == NULL || i >= g_stm32_sesnum)
    {
      sesnum = g_stm32_sessions == NULL ? CRYPTO_SW_SESSIONS :
                                          g_stm32_sesnum * 2;
      swd = kmm_zalloc(sesnum * sizeof(*swd));
      if (swd == NULL)
        {
          ret = -ENOBUFS;
          goto out;
        }

      if (g_stm32_sessions != NULL)
        {
          memcpy(swd, g_stm32_sessions, g_stm32_sesnum * sizeof(*swd));
          kmm_free(g_stm32_sessions);
        }
      else
        {
          i = 1;
        }

      g_stm32_sessions = swd;
      g_stm32_sesnum   = sesnum;
    }

  swd = &g_stm32_sessions[i];

  for (; cri != NULL; cri = cri->cri_next)
    {
      sw = kmm_zalloc(sizeof(*sw));
      if (sw == NULL)
        {
          ret = -ENOBUFS;
          break;
        }

      *swd = sw;
      swd  = &sw->next;

      ret = stm32_newalg(sw, cri, engine);
      if (ret < 0)
        {
          break;
        }
    }

  if (ret < 0)
    {
      if (g_stm32_sessions[i] != NULL)
        {
          stm32_freesession_locked(i);
        }
    }
  else
    {
      *sid = i;
    }

out:
  nxmutex_unlock(&g_stm32_crypto_lock);
  return ret;
}

/****************************************************************************
 * Name: stm32_newsession_main
 ****************************************************************************/

static int stm32_newsession_main(FAR uint32_t *sid,
                                 FAR struct cryptoini *cri)
{
#ifdef HAVE_AES
  return stm32_newsession(sid, cri, STM32_AES_ENGINE_DEFAULT);
#else
  return stm32_newsession(sid, cri, 0);
#endif
}

#if defined(CONFIG_STM32_AES) && defined(CONFIG_STM32_SAES)

/****************************************************************************
 * Name: stm32_newsession_saes
 ****************************************************************************/

static int stm32_newsession_saes(FAR uint32_t *sid,
                                 FAR struct cryptoini *cri)
{
  return stm32_newsession(sid, cri, STM32_AES_ENGINE_SAES);
}

#endif

/****************************************************************************
 * Name: stm32_freesession
 *
 * Description:
 *   Free a session.
 *
 ****************************************************************************/

static int stm32_freesession(uint64_t tid)
{
  int ret;

  ret = nxmutex_lock(&g_stm32_crypto_lock);
  if (ret < 0)
    {
      return ret;
    }

  ret = stm32_freesession_locked((uint32_t)(tid & 0xffffffff));
  nxmutex_unlock(&g_stm32_crypto_lock);
  return ret;
}

/****************************************************************************
 * Name: stm32_process
 *
 * Description:
 *   Process a request.  As in the software driver, the result is reported
 *   in crp_etype and an asynchronous request is completed through its
 *   callback before returning.
 *
 ****************************************************************************/

static int stm32_process(FAR struct cryptop *crp)
{
  FAR struct stm32_crypto_data *sw;
  FAR struct cryptodesc *crd;
#ifdef CONFIG_STM32_HASH
  FAR const uint8_t *buf;
#endif
  uint32_t lid;
  int ret;

  if (crp == NULL)
    {
      return -EINVAL;
    }

  ret = nxmutex_lock(&g_stm32_crypto_lock);
  if (ret < 0)
    {
      return ret;
    }

  lid = crp->crp_sid & 0xffffffff;
  if (crp->crp_desc == NULL)
    {
      ret = -EINVAL;
    }
  else if (lid == 0 || lid >= g_stm32_sesnum ||
           g_stm32_sessions[lid] == NULL)
    {
      ret = -ENOENT;
    }

  for (crd = crp->crp_desc; ret == OK && crd != NULL; crd = crd->crd_next)
    {
      /* Find the algorithm of the descriptor in the session */

      for (sw = g_stm32_sessions[lid];
           sw != NULL && sw->alg != crd->crd_alg;
           sw = sw->next);

      if (sw == NULL)
        {
          ret = -EINVAL;
          break;
        }

#ifdef CONFIG_STM32_HASH
      buf = (FAR const uint8_t *)crp->crp_buf + crd->crd_skip;
#endif

      switch (crd->crd_alg)
        {
#ifdef HAVE_AES
          case CRYPTO_AES_CBC:
          case CRYPTO_AES_192_CBC:
          case CRYPTO_AES_256_CBC:
            ret = stm32_crypto_cbc(sw, crp, crd);
            break;

          case CRYPTO_AES_CTR:
            ret = stm32_crypto_ctr(sw, crp, crd);
            break;
#endif

#ifdef CONFIG_STM32_HASH
          case CRYPTO_SHA1:
          case CRYPTO_SHA2_224:
          case CRYPTO_SHA2_256:
          case CRYPTO_SHA2_384:
          case CRYPTO_SHA2_512:

            /* As in the software driver, the request that reads the
             * digest does not add data.
             */

            if ((crd->crd_flags & CRD_F_UPDATE) != 0)
              {
                ret = stm32_hash_update(sw->u.hash, buf, crd->crd_len);
              }
            else
              {
                ret = stm32_hash_final(sw->u.hash,
                                       (FAR uint8_t *)crp->crp_mac);
              }
            break;

          case CRYPTO_SHA1_HMAC:
          case CRYPTO_SHA2_224_HMAC:
          case CRYPTO_SHA2_256_HMAC:
          case CRYPTO_SHA2_384_HMAC:
          case CRYPTO_SHA2_512_HMAC:
            /* A failed update marks the message as failed: the final
             * step then reports it and starts a new message.
             */

            ret = stm32_hash_update(sw->u.hash, buf, crd->crd_len);
            if ((crd->crd_flags & CRD_F_UPDATE) == 0)
              {
                int ret2;

                ret2 = stm32_hash_final(sw->u.hash,
                                        (FAR uint8_t *)crp->crp_mac);
                ret = ret < 0 ? ret : ret2;
              }
            break;
#endif

          default:
            ret = -EINVAL;
            break;
        }
    }

  nxmutex_unlock(&g_stm32_crypto_lock);

  crp->crp_etype = ret;
  if ((crp->crp_flags & CRYPTO_F_CBIMM) && crp->crp_callback != NULL)
    {
      crp->crp_callback(crp);
    }

  return OK;
}

#endif /* HAVE_ALGS */

#ifdef HAVE_AES

/****************************************************************************
 * Name: stm32_aes_algs
 *
 * Description:
 *   Mark the AES algorithms as supported.
 *
 ****************************************************************************/

static void stm32_aes_algs(FAR int *algs)
{
  algs[CRYPTO_AES_CBC]       = CRYPTO_ALG_FLAG_SUPPORTED;
  algs[CRYPTO_AES_256_CBC]   = CRYPTO_ALG_FLAG_SUPPORTED;
  algs[CRYPTO_AES_CTR]       = CRYPTO_ALG_FLAG_SUPPORTED;
#ifdef CONFIG_CRYPTO_SW_AES
  algs[CRYPTO_AES_192_CBC]   = CRYPTO_ALG_FLAG_SUPPORTED;
#endif
}

#endif

/****************************************************************************
 * Public Functions
 ****************************************************************************/

/****************************************************************************
 * Name: hwcr_init
 *
 * Description:
 *   Register the HASH, AES and SAES algorithms (and the PKA and the CRC
 *   when they are enabled) with the crypto framework.  Called by
 *   crypto_backends_init() when CONFIG_CRYPTO_CRYPTODEV_HARDWARE is
 *   enabled.
 *
 ****************************************************************************/

void hwcr_init(void)
{
  int algs[CRYPTO_ALGORITHM_MAX + 1];
  int hwcr_id;

#ifdef CONFIG_STM32_PKA
  stm32_pka_register();
#endif

#ifdef CONFIG_STM32_CRC
  stm32_crc_register();
#endif

#if defined(CONFIG_STM32_AES) && defined(CONFIG_STM32_SAES)
  /* The SAES is registered first: the crypto framework then prefers the
   * AES (the driver registered last) when both have as many sessions.
   */

  hwcr_id = crypto_get_driverid(0);
  DEBUGASSERT(hwcr_id >= 0);

  memset(algs, 0, sizeof(algs));
  stm32_aes_algs(algs);
  crypto_register(hwcr_id, algs, stm32_newsession_saes, stm32_freesession,
                  stm32_process);
#endif

#ifdef HAVE_ALGS
  hwcr_id = crypto_get_driverid(0);
  DEBUGASSERT(hwcr_id >= 0);

  memset(algs, 0, sizeof(algs));

#ifdef HAVE_AES
  stm32_aes_algs(algs);
#endif

#ifdef CONFIG_STM32_HASH
  algs[CRYPTO_SHA1]          = CRYPTO_ALG_FLAG_SUPPORTED;
  algs[CRYPTO_SHA2_224]      = CRYPTO_ALG_FLAG_SUPPORTED;
  algs[CRYPTO_SHA2_256]      = CRYPTO_ALG_FLAG_SUPPORTED;
  algs[CRYPTO_SHA2_384]      = CRYPTO_ALG_FLAG_SUPPORTED;
  algs[CRYPTO_SHA2_512]      = CRYPTO_ALG_FLAG_SUPPORTED;
  algs[CRYPTO_SHA1_HMAC]     = CRYPTO_ALG_FLAG_SUPPORTED;
  algs[CRYPTO_SHA2_224_HMAC] = CRYPTO_ALG_FLAG_SUPPORTED;
  algs[CRYPTO_SHA2_256_HMAC] = CRYPTO_ALG_FLAG_SUPPORTED;
  algs[CRYPTO_SHA2_384_HMAC] = CRYPTO_ALG_FLAG_SUPPORTED;
  algs[CRYPTO_SHA2_512_HMAC] = CRYPTO_ALG_FLAG_SUPPORTED;
#endif

  crypto_register(hwcr_id, algs, stm32_newsession_main, stm32_freesession,
                  stm32_process);
#endif

  UNUSED(algs);
  UNUSED(hwcr_id);
}
