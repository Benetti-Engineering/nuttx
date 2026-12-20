/****************************************************************************
 * arch/arm/src/stm32h5/stm32_pka.c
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

/* Public key accelerator, exposed as cryptodev asymmetric operations:
 *
 *   CRK_MOD_EXP                 params: base, n, e, result
 *   CRK_MOD_EXP_CRT             params: base, n, e, d, p, q, dp, dq, qp,
 *                               result (dp empty: plain d exponentiation)
 *   CRK_ECDSA_SECP256R1_GENKEY  params: d, x, y, z (z unused)
 *   CRK_ECDSA_SECP256R1_SIGN    params: d, hash, r, s
 *   CRK_ECDSA_SECP256R1_VERIFY  params: x, y, z (unused), r, s, hash
 *
 * As in the software driver, integers are little-endian byte strings
 * unless the request has CRYPTO_F_STD_ENCODING (big-endian).  The PKA RAM
 * holds them as 32-bit words, least significant word first, each operand
 * followed by two zero words.
 */

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>

#include <assert.h>
#include <debug.h>
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <strings.h>
#include <sys/param.h>

#include <crypto/cryptodev.h>
#include <nuttx/arch.h>
#include <nuttx/clock.h>
#include <nuttx/fs/fs.h>
#include <nuttx/irq.h>
#include <nuttx/mutex.h>
#include <nuttx/semaphore.h>
#include <arch/board/board.h>

#include "arm_internal.h"
#include "chip.h"
#include "hardware/stm32_pka.h"
#include "hardware/stm32_rng.h"
#include "stm32_pka.h"

#ifdef CONFIG_STM32_PKA

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

#define PKA_OP_TIMEOUT_MS   10000   /* A 4096-bit exponentiation takes s */
#define PKA_INIT_TIMEOUT_US 100000  /* RAM erase and INITOK */
#define PKA_RSA_MAX_BYTES   520     /* 4160-bit operands */
#define PKA_SIGN_RETRIES    8       /* New k when r or s comes out zero */
#define PKA_RANDOM_RETRIES  16      /* Draws for a scalar in [1, n - 1] */

#define P256_BYTES          32
#define P256_WORDS          8
#define P256_BITS           256

#define PKA_REG(off)        (STM32_PKA_BASE + (off))

/****************************************************************************
 * Private Types
 ****************************************************************************/

struct stm32_pka_s
{
  mutex_t lock;           /* One operation at a time */
  sem_t done;             /* Posted by the interrupt handler */
  volatile uint32_t sr;   /* PKA_SR captured at end of operation */
  bool ready;             /* PKA enabled and INITOK seen */
};

/****************************************************************************
 * Private Data
 ****************************************************************************/

static struct stm32_pka_s g_pka =
{
  .lock = NXMUTEX_INITIALIZER,
  .done = SEM_INITIALIZER(0),
};

/* NIST P-256 domain parameters, least significant word first.  a = -3 is
 * given to the PKA as its absolute value and a sign of 1.
 */

static const uint32_t g_p256_p[P256_WORDS] =
{
  0xffffffff, 0xffffffff, 0xffffffff, 0x00000000,
  0x00000000, 0x00000000, 0x00000001, 0xffffffff
};

static const uint32_t g_p256_n[P256_WORDS] =
{
  0xfc632551, 0xf3b9cac2, 0xa7179e84, 0xbce6faad,
  0xffffffff, 0xffffffff, 0x00000000, 0xffffffff
};

static const uint32_t g_p256_a[P256_WORDS] =
{
  0x00000003, 0, 0, 0, 0, 0, 0, 0
};

static const uint32_t g_p256_b[P256_WORDS] =
{
  0x27d2604b, 0x3bce3c3e, 0xcc53b0f6, 0x651d06b0,
  0x769886bc, 0xb3ebbd55, 0xaa3a93e7, 0x5ac635d8
};

static const uint32_t g_p256_gx[P256_WORDS] =
{
  0xd898c296, 0xf4a13945, 0x2deb33a0, 0x77037d81,
  0x63a440f2, 0xf8bce6e5, 0xe12c4247, 0x6b17d1f2
};

static const uint32_t g_p256_gy[P256_WORDS] =
{
  0x37bf51f5, 0xcbb64068, 0x6b315ece, 0x2bce3357,
  0x7c0f9e16, 0x8ee7eb4a, 0xfe1a7f9b, 0x4fe342e2
};

#define P256_A_SIGN 1

/****************************************************************************
 * Private Functions
 ****************************************************************************/

/****************************************************************************
 * Operand helpers
 ****************************************************************************/

static size_t pka_len(FAR const struct crparam *param)
{
  return (param->crp_nbits + 7) / 8;
}

/* Byte k (0 = least significant) of the integer in src[len] */

static uint8_t pka_getbyte(FAR const uint8_t *src, size_t len, size_t k,
                           bool be)
{
  if (k >= len)
    {
      return 0;
    }

  return be ? src[len - 1 - k] : src[k];
}

/* Length of the integer in src[len] without its zero high bytes */

static size_t pka_sigbytes(FAR const uint8_t *src, size_t len, bool be)
{
  while (len > 0 && pka_getbyte(src, len, len - 1, be) == 0)
    {
      len--;
    }

  return len;
}

static size_t pka_param_sig(FAR const struct cryptkop *krp, int idx)
{
  FAR const struct crparam *param = &krp->krp_param[idx];

  if (param->crp_p == NULL)
    {
      return 0;
    }

  return pka_sigbytes((FAR const uint8_t *)param->crp_p, pka_len(param),
                      (krp->krp_flags & CRYPTO_F_STD_ENCODING) != 0);
}

static void pka_putword(uint32_t off, uint32_t value)
{
  putreg32(value, PKA_REG(off));
}

/* Write nwords words then the two zero words the PKA expects */

static void pka_write_words(uint32_t off, FAR const uint32_t *w,
                            size_t nwords)
{
  size_t i;

  for (i = 0; i < nwords; i++)
    {
      putreg32(w != NULL ? w[i] : 0, PKA_REG(off + 4 * i));
    }

  putreg32(0, PKA_REG(off + 4 * nwords));
  putreg32(0, PKA_REG(off + 4 * nwords + 4));
}

/* Write the integer of krp_param[idx] as nwords words (zero-extended;
 * the caller checked that it fits).
 */

static void pka_write_param(FAR const struct cryptkop *krp, int idx,
                            uint32_t off, size_t nwords)
{
  FAR const struct crparam *param = &krp->krp_param[idx];
  FAR const uint8_t *src = (FAR const uint8_t *)param->crp_p;
  bool be = (krp->krp_flags & CRYPTO_F_STD_ENCODING) != 0;
  size_t len = pka_len(param);
  uint32_t w;
  size_t i;
  int j;

  for (i = 0; i < nwords; i++)
    {
      w = 0;
      for (j = 0; j < 4; j++)
        {
          w |= (uint32_t)pka_getbyte(src, len, 4 * i + j, be) << (8 * j);
        }

      putreg32(w, PKA_REG(off + 4 * i));
    }

  putreg32(0, PKA_REG(off + 4 * nwords));
  putreg32(0, PKA_REG(off + 4 * nwords + 4));
}

/* Store the nbytes-long integer read from PKA RAM (or w[] when not NULL)
 * into krp_param[idx]: the low bytes, zero-extended to the param length.
 */

static void pka_store(FAR struct cryptkop *krp, int idx, uint32_t off,
                      FAR const uint32_t *w, size_t nbytes)
{
  FAR struct crparam *param = &krp->krp_param[idx];
  FAR uint8_t *dst = (FAR uint8_t *)param->crp_p;
  bool be = (krp->krp_flags & CRYPTO_F_STD_ENCODING) != 0;
  size_t len = pka_len(param);
  uint32_t word = 0;
  uint8_t b;
  size_t k;

  for (k = 0; k < len; k++)
    {
      b = 0;
      if (k < nbytes)
        {
          if ((k & 3) == 0)
            {
              word = w != NULL ? w[k / 4] : getreg32(PKA_REG(off + k));
            }

          b = (uint8_t)(word >> (8 * (k & 3)));
        }

      if (be)
        {
          dst[len - 1 - k] = b;
        }
      else
        {
          dst[k] = b;
        }
    }
}

/* Check that krp_param[idx] is present and its integer fits maxbytes */

static int pka_check_in(FAR const struct cryptkop *krp, int idx,
                        size_t maxbytes, bool nonzero)
{
  size_t sig;

  if (krp->krp_param[idx].crp_p == NULL ||
      krp->krp_param[idx].crp_nbits == 0)
    {
      return -EINVAL;
    }

  sig = pka_param_sig(krp, idx);
  if (sig > maxbytes || (nonzero && sig == 0))
    {
      return -EINVAL;
    }

  return OK;
}

static int pka_check_out(FAR const struct cryptkop *krp, int idx,
                         size_t minbytes)
{
  if (krp->krp_param[idx].crp_p == NULL ||
      pka_len(&krp->krp_param[idx]) < minbytes)
    {
      return -EINVAL;
    }

  return OK;
}

/****************************************************************************
 * Hardware control
 ****************************************************************************/

static int pka_interrupt(int irq, FAR void *context, FAR void *arg)
{
  uint32_t sr = getreg32(STM32_PKA_SR);

  modifyreg32(STM32_PKA_CR, PKA_CR_ALLIE, 0);
  putreg32(PKA_CLRFR_ALL, STM32_PKA_CLRFR);

  g_pka.sr = sr;
  nxsem_post(&g_pka.done);
  return OK;
}

/* Enable the PKA and wait for the end of its RAM initialization.  The PKA
 * sets INITOK only when the RNG delivers random numbers, so the RNG is
 * turned on first.  Its interrupt is masked meanwhile so that the RNG
 * driver does not turn it off; the driver's RNGEN state is restored.
 */

static int pka_hw_init(void)
{
  uint32_t rngcr;
  bool rngirq;
  int ret = OK;
  int t;

  g_pka.ready = false;

  sched_lock();

  rngcr = getreg32(STM32_RNG_CR);
  rngirq = (rngcr & RNG_CR_IE) != 0;
  if (rngirq)
    {
      up_disable_irq(STM32_IRQ_RNG);
    }

  if ((getreg32(STM32_RNG_SR) & RNG_SR_SECS) != 0)
    {
      /* Seed error: restart the generator */

      modifyreg32(STM32_RNG_CR, RNG_CR_RNGEN, 0);
    }

  modifyreg32(STM32_RNG_CR, 0, RNG_CR_RNGEN);

  /* EN does not stick while the PKA RAM erase is in progress */

  putreg32(0, STM32_PKA_CR);
  for (t = 0; (getreg32(STM32_PKA_CR) & PKA_CR_EN) == 0; t++)
    {
      if (t >= PKA_INIT_TIMEOUT_US)
        {
          ret = -ETIMEDOUT;
          goto out;
        }

      putreg32(PKA_CR_EN, STM32_PKA_CR);
      up_udelay(1);
    }

  for (t = 0; (getreg32(STM32_PKA_SR) & PKA_SR_INITOK) == 0; t++)
    {
      if (t >= PKA_INIT_TIMEOUT_US)
        {
          ret = -ETIMEDOUT;
          goto out;
        }

      up_udelay(1);
    }

  putreg32(PKA_CLRFR_ALL, STM32_PKA_CLRFR);
  g_pka.ready = true;

out:
  if (rngirq)
    {
      if ((rngcr & RNG_CR_RNGEN) == 0)
        {
          modifyreg32(STM32_RNG_CR, RNG_CR_RNGEN, 0);
        }

      up_enable_irq(STM32_IRQ_RNG);
    }

  sched_unlock();

  if (ret < 0)
    {
      cryptinfo("PKA init failed: CR %08" PRIx32 " SR %08" PRIx32
                " RNG_SR %08" PRIx32 "\n", getreg32(STM32_PKA_CR),
                getreg32(STM32_PKA_SR), getreg32(STM32_RNG_SR));
    }

  return ret;
}

/* Re-run the initialization if the PKA lost it (aborted operation, or the
 * PKA disabled behind our back).
 */

static int pka_ready(void)
{
  if (g_pka.ready &&
      (getreg32(STM32_PKA_CR) & PKA_CR_EN) != 0 &&
      (getreg32(STM32_PKA_SR) & PKA_SR_INITOK) != 0)
    {
      return OK;
    }

  return pka_hw_init();
}

/* Start an operation whose operands are in PKA RAM and wait for it */

static int pka_run(uint32_t mode)
{
  uint32_t regval;
  int ret;

  nxsem_reset(&g_pka.done, 0);
  g_pka.sr = 0;
  putreg32(PKA_CLRFR_ALL, STM32_PKA_CLRFR);

  regval  = getreg32(STM32_PKA_CR);
  regval &= ~(PKA_CR_MODE_MASK | PKA_CR_ALLIE | PKA_CR_START);
  regval |= PKA_CR_MODE(mode) | PKA_CR_ALLIE;
  putreg32(regval, STM32_PKA_CR);
  putreg32(regval | PKA_CR_START, STM32_PKA_CR);

  ret = nxsem_tickwait_uninterruptible(&g_pka.done,
                                       MSEC2TICK(PKA_OP_TIMEOUT_MS));
  if (ret < 0)
    {
      /* Abort: clearing EN stops the operation, the RAM is erased */

      modifyreg32(STM32_PKA_CR, PKA_CR_EN | PKA_CR_ALLIE, 0);
      putreg32(PKA_CLRFR_ALL, STM32_PKA_CLRFR);
      g_pka.ready = false;
      cryptinfo("PKA mode %02" PRIx32 " timed out\n", mode);
      return ret;
    }

  if ((g_pka.sr & PKA_SR_ERRORS) != 0)
    {
      cryptinfo("PKA mode %02" PRIx32 " error, SR %08" PRIx32 "\n",
                mode, g_pka.sr);
      return -EIO;
    }

  return OK;
}

/****************************************************************************
 * Random numbers
 ****************************************************************************/

#ifdef CONFIG_DEV_RANDOM
static int pka_random(FAR void *buf, size_t len)
{
  FAR uint8_t *p = buf;
  struct file file;
  ssize_t nread;
  int ret;

  ret = file_open(&file, "/dev/random", O_RDONLY | O_CLOEXEC);
  if (ret < 0)
    {
      return ret;
    }

  while (len > 0)
    {
      nread = file_read(&file, p, len);
      if (nread == -EINTR)
        {
          continue;
        }

      if (nread <= 0)
        {
          ret = nread < 0 ? (int)nread : -EIO;
          break;
        }

      p   += nread;
      len -= nread;
    }

  file_close(&file);
  return ret;
}

/* True if 0 < k < n of P-256 */

static bool pka_p256_inrange(FAR const uint32_t *k)
{
  bool nonzero = false;
  int j;

  for (j = 0; j < P256_WORDS; j++)
    {
      nonzero |= k[j] != 0;
    }

  if (!nonzero)
    {
      return false;
    }

  for (j = P256_WORDS - 1; j >= 0; j--)
    {
      if (k[j] != g_p256_n[j])
        {
          return k[j] < g_p256_n[j];
        }
    }

  return false;
}

/* Draw a uniformly random scalar in [1, n - 1] of P-256 */

static int pka_p256_scalar(FAR uint32_t *k)
{
  int ret;
  int i;

  for (i = 0; i < PKA_RANDOM_RETRIES; i++)
    {
      ret = pka_random(k, P256_BYTES);
      if (ret < 0)
        {
          return ret;
        }

      if (pka_p256_inrange(k))
        {
          return OK;
        }
    }

  return -EIO;
}
#endif

/****************************************************************************
 * RSA
 ****************************************************************************/

/* result = base ^ exp mod n */

static int pka_modexp(FAR struct cryptkop *krp, int base, int mod,
                      int exp, int res)
{
  size_t nlen;
  size_t elen;
  int ret;

  ret = pka_check_in(krp, mod, PKA_RSA_MAX_BYTES, true);
  if (ret < 0)
    {
      return ret;
    }

  nlen = pka_param_sig(krp, mod);

  ret = pka_check_in(krp, exp, PKA_RSA_MAX_BYTES, true);
  if (ret == OK)
    {
      ret = pka_check_in(krp, base, nlen, false);
    }

  if (ret == OK)
    {
      ret = pka_check_out(krp, res, 1);
    }

  if (ret < 0)
    {
      return ret;
    }

  /* The modulus must be odd */

  if ((pka_getbyte((FAR const uint8_t *)krp->krp_param[mod].crp_p,
                   pka_len(&krp->krp_param[mod]), 0,
                   (krp->krp_flags & CRYPTO_F_STD_ENCODING) != 0) & 1) == 0)
    {
      return -EINVAL;
    }

  elen = pka_param_sig(krp, exp);

  pka_putword(PKA_MODEXP_IN_OP_NBITS, nlen * 8);
  pka_putword(PKA_MODEXP_IN_EXP_NBITS, elen * 8);
  pka_write_param(krp, base, PKA_MODEXP_IN_BASE, (nlen + 3) / 4);
  pka_write_param(krp, exp, PKA_MODEXP_IN_EXPONENT, (elen + 3) / 4);
  pka_write_param(krp, mod, PKA_MODEXP_IN_MODULUS, (nlen + 3) / 4);

  ret = pka_run(PKA_MODE_MODULAR_EXP);
  if (ret == OK)
    {
      pka_store(krp, res, PKA_MODEXP_OUT_RESULT, NULL, nlen);
    }

  /* The exponent may be private */

  pka_write_words(PKA_MODEXP_IN_EXPONENT, NULL, (elen + 3) / 4);
  return ret;
}

static int pka_mod_exp(FAR struct cryptkop *krp)
{
  /* 0 = base, 1 = n, 2 = e (or d), 3 = result */

  return pka_modexp(krp, 0, 1, 2, 3);
}

static int pka_mod_exp_crt(FAR struct cryptkop *krp)
{
  static const int crtparams[] =
  {
    4, 5, 6, 7, 8   /* p, q, dp, dq, qp */
  };

  static const uint32_t crtoffs[] =
  {
    PKA_RSACRT_IN_P, PKA_RSACRT_IN_Q, PKA_RSACRT_IN_DP,
    PKA_RSACRT_IN_DQ, PKA_RSACRT_IN_QINV
  };

  size_t nlen;
  size_t i;
  int ret;

  /* 0 = base, 1 = n, 2 = e, 3 = d, 4 = p, 5 = q, 6 = dp, 7 = dq,
   * 8 = qp, 9 = result.  Without dp, use d like the software driver.
   */

  if (krp->krp_param[6].crp_nbits == 0)
    {
      return pka_modexp(krp, 0, 1, 3, 9);
    }

  ret = pka_check_in(krp, 1, PKA_RSA_MAX_BYTES, true);
  if (ret < 0)
    {
      return ret;
    }

  /* p and q are half the modulus length, a whole number of words */

  nlen = pka_param_sig(krp, 1);
  if ((nlen % 8) != 0)
    {
      return -EINVAL;
    }

  ret = pka_check_in(krp, 0, nlen, false);
  for (i = 0; ret == OK && i < nitems(crtparams); i++)
    {
      ret = pka_check_in(krp, crtparams[i], nlen / 2, true);
    }

  if (ret == OK)
    {
      ret = pka_check_out(krp, 9, 1);
    }

  if (ret < 0)
    {
      return ret;
    }

  pka_putword(PKA_RSACRT_IN_MOD_NBITS, nlen * 8);
  for (i = 0; i < nitems(crtparams); i++)
    {
      pka_write_param(krp, crtparams[i], crtoffs[i], nlen / 8);
    }

  pka_write_param(krp, 0, PKA_RSACRT_IN_BASE, nlen / 4);

  ret = pka_run(PKA_MODE_RSA_CRT_EXP);
  if (ret == OK)
    {
      pka_store(krp, 9, PKA_RSACRT_OUT_RESULT, NULL, nlen);
    }

  for (i = 0; i < nitems(crtparams); i++)
    {
      pka_write_words(crtoffs[i], NULL, nlen / 8);
    }

  return ret;
}

/****************************************************************************
 * ECDSA on SECP256R1
 ****************************************************************************/

#ifdef CONFIG_DEV_RANDOM
static int pka_ecc256_genkey(FAR struct cryptkop *krp)
{
  uint32_t d[P256_WORDS];
  int ret;
  int i;

  for (i = 0; i < 3; i++)
    {
      ret = pka_check_out(krp, i, P256_BYTES);
      if (ret < 0)
        {
          return ret;
        }
    }

  ret = pka_p256_scalar(d);
  if (ret < 0)
    {
      return ret;
    }

  /* Q = d * G */

  pka_putword(PKA_ECCMUL_IN_ORDER_NBITS, P256_BITS);
  pka_putword(PKA_ECCMUL_IN_MOD_NBITS, P256_BITS);
  pka_putword(PKA_ECCMUL_IN_A_SIGN, P256_A_SIGN);
  pka_write_words(PKA_ECCMUL_IN_A, g_p256_a, P256_WORDS);
  pka_write_words(PKA_ECCMUL_IN_B, g_p256_b, P256_WORDS);
  pka_write_words(PKA_ECCMUL_IN_MOD_P, g_p256_p, P256_WORDS);
  pka_write_words(PKA_ECCMUL_IN_K, d, P256_WORDS);
  pka_write_words(PKA_ECCMUL_IN_X, g_p256_gx, P256_WORDS);
  pka_write_words(PKA_ECCMUL_IN_Y, g_p256_gy, P256_WORDS);
  pka_write_words(PKA_ECCMUL_IN_ORDER_N, g_p256_n, P256_WORDS);

  ret = pka_run(PKA_MODE_ECC_MUL);
  if (ret == OK &&
      getreg32(PKA_REG(PKA_ECCMUL_OUT_ERROR)) != PKA_NO_ERROR)
    {
      ret = -EIO;
    }

  if (ret == OK)
    {
      pka_store(krp, 0, 0, d, P256_BYTES);
      pka_store(krp, 1, PKA_ECCMUL_OUT_X, NULL, P256_BYTES);
      pka_store(krp, 2, PKA_ECCMUL_OUT_Y, NULL, P256_BYTES);
    }

  pka_write_words(PKA_ECCMUL_IN_K, NULL, P256_WORDS);
  explicit_bzero(d, sizeof(d));
  return ret;
}

static int pka_ecc256_sign(FAR struct cryptkop *krp)
{
  uint32_t k[P256_WORDS];
  int ret;
  int i;

  /* 0 = d, 1 = hash, 2 = r, 3 = s */

  ret = pka_check_in(krp, 0, P256_BYTES, true);
  if (ret == OK)
    {
      ret = pka_check_in(krp, 1, P256_BYTES, false);
    }

  if (ret == OK && pka_len(&krp->krp_param[1]) > P256_BYTES)
    {
      ret = -EINVAL;
    }

  if (ret == OK)
    {
      ret = pka_check_out(krp, 2, P256_BYTES);
    }

  if (ret == OK)
    {
      ret = pka_check_out(krp, 3, P256_BYTES);
    }

  if (ret < 0)
    {
      return ret;
    }

  for (i = 0; i < PKA_SIGN_RETRIES; i++)
    {
      ret = pka_p256_scalar(k);
      if (ret < 0)
        {
          break;
        }

      pka_putword(PKA_ECDSASIGN_IN_ORDER_NBITS, P256_BITS);
      pka_putword(PKA_ECDSASIGN_IN_MOD_NBITS, P256_BITS);
      pka_putword(PKA_ECDSASIGN_IN_A_SIGN, P256_A_SIGN);
      pka_write_words(PKA_ECDSASIGN_IN_A, g_p256_a, P256_WORDS);
      pka_write_words(PKA_ECDSASIGN_IN_B, g_p256_b, P256_WORDS);
      pka_write_words(PKA_ECDSASIGN_IN_MOD_P, g_p256_p, P256_WORDS);
      pka_write_words(PKA_ECDSASIGN_IN_K, k, P256_WORDS);
      pka_write_words(PKA_ECDSASIGN_IN_GX, g_p256_gx, P256_WORDS);
      pka_write_words(PKA_ECDSASIGN_IN_GY, g_p256_gy, P256_WORDS);
      pka_write_param(krp, 1, PKA_ECDSASIGN_IN_HASH, P256_WORDS);
      pka_write_param(krp, 0, PKA_ECDSASIGN_IN_D, P256_WORDS);
      pka_write_words(PKA_ECDSASIGN_IN_ORDER_N, g_p256_n, P256_WORDS);

      ret = pka_run(PKA_MODE_ECDSA_SIGN);
      if (ret < 0)
        {
          break;
        }

      /* An error word other than PKA_NO_ERROR asks for a new k */

      if (getreg32(PKA_REG(PKA_ECDSASIGN_OUT_ERROR)) == PKA_NO_ERROR)
        {
          pka_store(krp, 2, PKA_ECDSASIGN_OUT_R, NULL, P256_BYTES);
          pka_store(krp, 3, PKA_ECDSASIGN_OUT_S, NULL, P256_BYTES);
          break;
        }

      ret = -EIO;
    }

  pka_write_words(PKA_ECDSASIGN_IN_K, NULL, P256_WORDS);
  pka_write_words(PKA_ECDSASIGN_IN_D, NULL, P256_WORDS);
  explicit_bzero(k, sizeof(k));
  return ret;
}
#endif /* CONFIG_DEV_RANDOM */

static int pka_ecc256_verify(FAR struct cryptkop *krp)
{
  static const int inparams[] =
  {
    0, 1, 3, 4, 5   /* x, y, r, s, hash; 2 (z) is not used */
  };

  size_t i;
  int ret;

  for (i = 0; i < nitems(inparams); i++)
    {
      ret = pka_check_in(krp, inparams[i], P256_BYTES, false);
      if (ret < 0)
        {
          return ret;
        }
    }

  if (pka_len(&krp->krp_param[5]) > P256_BYTES)
    {
      return -EINVAL;
    }

  pka_putword(PKA_ECDSAVERIF_IN_ORDER_NBITS, P256_BITS);
  pka_putword(PKA_ECDSAVERIF_IN_MOD_NBITS, P256_BITS);
  pka_putword(PKA_ECDSAVERIF_IN_A_SIGN, P256_A_SIGN);
  pka_write_words(PKA_ECDSAVERIF_IN_A, g_p256_a, P256_WORDS);
  pka_write_words(PKA_ECDSAVERIF_IN_MOD_P, g_p256_p, P256_WORDS);
  pka_write_words(PKA_ECDSAVERIF_IN_GX, g_p256_gx, P256_WORDS);
  pka_write_words(PKA_ECDSAVERIF_IN_GY, g_p256_gy, P256_WORDS);
  pka_write_param(krp, 0, PKA_ECDSAVERIF_IN_QX, P256_WORDS);
  pka_write_param(krp, 1, PKA_ECDSAVERIF_IN_QY, P256_WORDS);
  pka_write_param(krp, 3, PKA_ECDSAVERIF_IN_R, P256_WORDS);
  pka_write_param(krp, 4, PKA_ECDSAVERIF_IN_S, P256_WORDS);
  pka_write_param(krp, 5, PKA_ECDSAVERIF_IN_HASH, P256_WORDS);
  pka_write_words(PKA_ECDSAVERIF_IN_ORDER_N, g_p256_n, P256_WORDS);

  ret = pka_run(PKA_MODE_ECDSA_VERIFY);
  if (ret < 0)
    {
      return ret;
    }

  if (getreg32(PKA_REG(PKA_ECDSAVERIF_OUT_RESULT)) != PKA_NO_ERROR)
    {
      return -EBADMSG;
    }

  return OK;
}

/****************************************************************************
 * Name: stm32_pka_kprocess
 ****************************************************************************/

static int stm32_pka_kprocess(FAR struct cryptkop *krp)
{
  int ret;

  if (krp == NULL)
    {
      return -EINVAL;
    }

  if ((krp->krp_flags & CRD_F_KEYID) != 0)
    {
      /* Key ids belong to the software key store */

      ret = -ENOTSUP;
      goto done;
    }

  ret = nxmutex_lock(&g_pka.lock);
  if (ret < 0)
    {
      goto done;
    }

  ret = pka_ready();
  if (ret == OK)
    {
      switch (krp->krp_op)
        {
          case CRK_MOD_EXP:
            ret = pka_mod_exp(krp);
            break;

          case CRK_MOD_EXP_CRT:
            ret = pka_mod_exp_crt(krp);
            break;

#ifdef CONFIG_DEV_RANDOM
          case CRK_ECDSA_SECP256R1_GENKEY:
            ret = pka_ecc256_genkey(krp);
            break;

          case CRK_ECDSA_SECP256R1_SIGN:
            ret = pka_ecc256_sign(krp);
            break;
#endif

          case CRK_ECDSA_SECP256R1_VERIFY:
            ret = pka_ecc256_verify(krp);
            break;

          default:
            ret = -EINVAL;
            break;
        }
    }

  nxmutex_unlock(&g_pka.lock);

done:
  krp->krp_status = ret;

  /* The work is done: complete an asynchronous request right away */

  if ((krp->krp_flags & CRYPTO_F_CBIMM) != 0 && krp->krp_callback != NULL)
    {
      krp->krp_callback(krp);
    }

  return OK;
}

/****************************************************************************
 * Public Functions
 ****************************************************************************/

/****************************************************************************
 * Name: stm32_pka_register
 *
 * Description:
 *   Initialize the PKA and register its asymmetric (CRK_*) operations with
 *   the crypto framework.  Called from hwcr_init().
 *
 ****************************************************************************/

int stm32_pka_register(void)
{
  int kalgs[CRK_ALGORITHM_MAX + 1];
  int id;
  int ret;

  ret = irq_attach(STM32_IRQ_PKA, pka_interrupt, NULL);
  if (ret < 0)
    {
      return ret;
    }

  up_enable_irq(STM32_IRQ_PKA);

  /* A failure here is retried at the first operation */

  ret = pka_hw_init();
  if (ret < 0)
    {
      crypterr("ERROR: PKA initialization failed: %d\n", ret);
    }

  id = crypto_get_driverid(0);
  if (id < 0)
    {
      return -ENOMEM;
    }

  memset(kalgs, 0, sizeof(kalgs));
  kalgs[CRK_MOD_EXP] = CRYPTO_ALG_FLAG_SUPPORTED;
  kalgs[CRK_MOD_EXP_CRT] = CRYPTO_ALG_FLAG_SUPPORTED;
  kalgs[CRK_ECDSA_SECP256R1_VERIFY] = CRYPTO_ALG_FLAG_SUPPORTED;
#ifdef CONFIG_DEV_RANDOM
  kalgs[CRK_ECDSA_SECP256R1_GENKEY] = CRYPTO_ALG_FLAG_SUPPORTED;
  kalgs[CRK_ECDSA_SECP256R1_SIGN] = CRYPTO_ALG_FLAG_SUPPORTED;
#endif

  return crypto_kregister(id, kalgs, stm32_pka_kprocess);
}

#endif /* CONFIG_STM32_PKA */
