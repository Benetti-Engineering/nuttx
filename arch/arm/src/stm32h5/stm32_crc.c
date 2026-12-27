/****************************************************************************
 * arch/arm/src/stm32h5/stm32_crc.c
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
#include <strings.h>

#include <crypto/cryptodev.h>
#include <nuttx/kmalloc.h>
#include <nuttx/mutex.h>

#include "arm_internal.h"
#include "chip.h"
#include "hardware/stm32_crc.h"
#include "stm32_crc.h"

#if defined(CONFIG_STM32_CRC) && defined(CONFIG_CRYPTO_CRYPTODEV_HARDWARE)

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/* The cryptodev driver of the CRC unit.  It gives the same results as the
 * software CRC8, CRC16 and CRC32 of crypto/xform.c, with the same session
 * keys:
 *
 *   CRC8:  {uint8_t polynomial, initial, xorout; bool reflect_in,
 *          reflect_out}, any length up to the whole block
 *   CRC16: the same with uint16_t values
 *   CRC32: {uint32_t polynomial, initial, xorout; bool reflect_in,
 *          reflect_out}, or {polynomial, initial, xorout} (no reflection),
 *          or a 32-bit seed (or nothing): the standard reflected CRC-32
 *          with initial = seed ^ 0xffffffff and xorout = 0xffffffff.
 *          A zero polynomial always selects the reflected CRC-32.
 *
 * The CRC unit computes MSB first with an odd polynomial, reverses the
 * bits of each input byte (CR.REV_IN = byte) for reflect_in, and starts
 * from CRC_INIT.  The register value of a session is kept here and loaded
 * into CRC_INIT for each request, so sessions can be interleaved.  The
 * output reflection and the final XOR are done in software.  The reflected
 * CRC-32 runs on the unit as the polynomial 0x04c11db7 with reflected
 * input, from the bit-reversed register value.  The unit does not support
 * even polynomials: those are computed bit by bit in software, as
 * xform.c does.
 */

#define CRC32_XOR_VALUE     0xffffffff
#define CRC32_POLYNOMIAL    0x04c11db7

/****************************************************************************
 * Private Types
 ****************************************************************************/

/* Session keys, laid out as the contexts of crypto/xform.c */

struct crc8_key_s
{
  uint8_t polynomial;
  uint8_t initial;
  uint8_t xorout;
  bool reflect_in;
  bool reflect_out;
};

struct crc16_key_s
{
  uint16_t polynomial;
  uint16_t initial;
  uint16_t xorout;
  bool reflect_in;
  bool reflect_out;
};

struct crc32_key_s
{
  uint32_t polynomial;
  uint32_t initial;
  uint32_t xorout;
  bool reflect_in;
  bool reflect_out;
};

struct stm32_crc_s
{
  int alg;                      /* CRYPTO_CRC8/16/32 */
  uint8_t width;                /* CRC width in bits */
  bool reflect_in;              /* Reflect each input byte */
  bool reflect_out;             /* Reflect the final value */
  uint32_t polynomial;          /* 0: reflected CRC-32 */
  uint32_t value;               /* CRC register */
  uint32_t xorout;              /* Final XOR */
  FAR struct stm32_crc_s *next; /* Next algorithm of the session */
};

/****************************************************************************
 * Private Data
 ****************************************************************************/

static mutex_t g_crc_lock = NXMUTEX_INITIALIZER;
static FAR struct stm32_crc_s **g_crc_sessions;
static uint32_t g_crc_sesnum;

/****************************************************************************
 * Private Functions
 ****************************************************************************/

/****************************************************************************
 * Name: crc_reflect32
 ****************************************************************************/

static uint32_t crc_reflect32(uint32_t value)
{
  value = ((value & 0x55555555) << 1) | ((value & 0xaaaaaaaa) >> 1);
  value = ((value & 0x33333333) << 2) | ((value & 0xcccccccc) >> 2);
  value = ((value & 0x0f0f0f0f) << 4) | ((value & 0xf0f0f0f0) >> 4);
  value = ((value & 0x00ff00ff) << 8) | ((value & 0xff00ff00) >> 8);
  return (value << 16) | (value >> 16);
}

/****************************************************************************
 * Name: crc_mask
 ****************************************************************************/

static uint32_t crc_mask(FAR const struct stm32_crc_s *crc)
{
  return crc->width == 32 ? 0xffffffff : (1u << crc->width) - 1;
}

/****************************************************************************
 * Name: crc_setkey
 *
 * Description:
 *   Set up an algorithm from its session key, as the setkey functions of
 *   crypto/xform.c do.
 *
 ****************************************************************************/

static int crc_setkey(FAR struct stm32_crc_s *crc, int alg,
                      FAR const uint8_t *key, uint32_t len)
{
  struct crc8_key_s k8;
  struct crc16_key_s k16;
  struct crc32_key_s k32;
  uint32_t seed = 0;

  static const uint8_t nokey[1];

  if (key == NULL)
    {
      key = nokey;
      len = 0;
    }

  crc->alg = alg;

  switch (alg)
    {
      case CRYPTO_CRC8:
        memset(&k8, 0, sizeof(k8));
        memcpy(&k8, key, MIN(len, sizeof(k8)));
        crc->width       = 8;
        crc->polynomial  = k8.polynomial;
        crc->value       = k8.initial;
        crc->xorout      = k8.xorout;
        crc->reflect_in  = k8.reflect_in;
        crc->reflect_out = k8.reflect_out;
        return OK;

      case CRYPTO_CRC16:
        memset(&k16, 0, sizeof(k16));
        memcpy(&k16, key, MIN(len, sizeof(k16)));
        crc->width       = 16;
        crc->polynomial  = k16.polynomial;
        crc->value       = k16.initial;
        crc->xorout      = k16.xorout;
        crc->reflect_in  = k16.reflect_in;
        crc->reflect_out = k16.reflect_out;
        return OK;

      case CRYPTO_CRC32:
        crc->width = 32;
        memset(&k32, 0, sizeof(k32));
        if (len >= 3 * sizeof(uint32_t))
          {
            /* Whole block, or {polynomial, initial, xorout} */

            memcpy(&k32, key, MIN(len, sizeof(k32)));
          }
        else
          {
            /* Seed of the standard reflected CRC-32 */

            if (len >= sizeof(uint32_t))
              {
                memcpy(&seed, key, sizeof(seed));
              }

            k32.initial = seed ^ CRC32_XOR_VALUE;
            k32.xorout  = CRC32_XOR_VALUE;
          }

        crc->polynomial  = k32.polynomial;
        crc->value       = k32.initial;
        crc->xorout      = k32.xorout;
        crc->reflect_in  = k32.reflect_in;
        crc->reflect_out = k32.reflect_out;
        return OK;

      default:
        return -EINVAL;
    }
}

/****************************************************************************
 * Name: crc_update_sw
 *
 * Description:
 *   Bit by bit computation for the even polynomials, as crypto/xform.c.
 *
 ****************************************************************************/

static void crc_update_sw(FAR struct stm32_crc_s *crc,
                          FAR const uint8_t *buf, size_t len)
{
  uint32_t top = 1u << (crc->width - 1);
  uint32_t mask = crc_mask(crc);
  uint32_t value = crc->value;
  uint32_t byte;
  int i;

  while (len-- > 0)
    {
      byte = *buf++;
      if (crc->reflect_in)
        {
          byte = crc_reflect32(byte) >> 24;
        }

      value ^= byte << (crc->width - 8);
      for (i = 0; i < 8; i++)
        {
          value = (value & top) ? (value << 1) ^ crc->polynomial :
                                  value << 1;
        }

      value &= mask;
    }

  crc->value = value;
}

/****************************************************************************
 * Name: crc_update_hw
 *
 * Description:
 *   Compute on the CRC unit.  Four bytes are written as one big-endian
 *   word: the unit takes the bits of a word from the MSB, and with REV_IN
 *   by byte reverses each byte in place, so this is the same as writing
 *   the four bytes in order.
 *
 ****************************************************************************/

static void crc_update_hw(FAR struct stm32_crc_s *crc,
                          FAR const uint8_t *buf, size_t len)
{
  uint32_t polynomial = crc->polynomial;
  uint32_t init = crc->value;
  uint32_t regval;
  bool reflect_in = crc->reflect_in;

  if (polynomial == 0)
    {
      /* Reflected CRC-32 */

      polynomial = CRC32_POLYNOMIAL;
      init       = crc_reflect32(init);
      reflect_in = true;
    }

  switch (crc->width)
    {
      case 8:
        regval = CRC_CR_POLYSIZE_8;
        break;

      case 16:
        regval = CRC_CR_POLYSIZE_16;
        break;

      default:
        regval = CRC_CR_POLYSIZE_32;
        break;
    }

  if (reflect_in)
    {
      regval |= CRC_CR_REVIN_BYTE;
    }

  putreg32(polynomial, STM32_CRC_POL);
  putreg32(regval, STM32_CRC_CR);
  putreg32(init, STM32_CRC_INIT);
  putreg32(regval | CRC_CR_RESET, STM32_CRC_CR);

  for (; len >= 4; len -= 4, buf += 4)
    {
      putreg32(((uint32_t)buf[0] << 24) | ((uint32_t)buf[1] << 16) |
               ((uint32_t)buf[2] << 8) | buf[3], STM32_CRC_DR);
    }

  for (; len > 0; len--)
    {
      putreg8(*buf++, STM32_CRC_DR);
    }

  regval = getreg32(STM32_CRC_DR) & crc_mask(crc);
  crc->value = crc->polynomial == 0 ? crc_reflect32(regval) : regval;
}

/****************************************************************************
 * Name: crc_update
 ****************************************************************************/

static void crc_update(FAR struct stm32_crc_s *crc,
                       FAR const uint8_t *buf, size_t len)
{
  if (len == 0)
    {
      return;
    }

  /* The unit needs an odd polynomial; zero is the reflected CRC-32 */

  if ((crc->polynomial & 1) != 0 ||
      (crc->polynomial == 0 && crc->width == 32))
    {
      crc_update_hw(crc, buf, len);
    }
  else
    {
      crc_update_sw(crc, buf, len);
    }
}

/****************************************************************************
 * Name: crc_final
 *
 * Description:
 *   Write the digest, in host byte order and crc->width bits wide.  As in
 *   crypto/xform.c the session value is kept.
 *
 ****************************************************************************/

static void crc_final(FAR const struct stm32_crc_s *crc,
                      FAR uint8_t *digest)
{
  uint32_t result = crc->value;
  uint8_t r8;
  uint16_t r16;

  if (crc->reflect_out)
    {
      result = crc_reflect32(result) >> (32 - crc->width);
    }

  result = (result ^ crc->xorout) & crc_mask(crc);

  switch (crc->width)
    {
      case 8:
        r8 = result;
        memcpy(digest, &r8, sizeof(r8));
        break;

      case 16:
        r16 = result;
        memcpy(digest, &r16, sizeof(r16));
        break;

      default:
        memcpy(digest, &result, sizeof(result));
        break;
    }
}

/****************************************************************************
 * Name: crc_freesession_locked
 ****************************************************************************/

static int crc_freesession_locked(uint32_t sid)
{
  FAR struct stm32_crc_s *crc;

  if (sid == 0 || sid >= g_crc_sesnum || g_crc_sessions[sid] == NULL)
    {
      return -EINVAL;
    }

  while ((crc = g_crc_sessions[sid]) != NULL)
    {
      g_crc_sessions[sid] = crc->next;
      explicit_bzero(crc, sizeof(*crc));
      kmm_free(crc);
    }

  return OK;
}

/****************************************************************************
 * Name: crc_allocsession_locked
 *
 * Description:
 *   Find a free session number, growing the table when needed.  Session 0
 *   is never used.
 *
 ****************************************************************************/

static int crc_allocsession_locked(FAR uint32_t *sid)
{
  FAR struct stm32_crc_s **table;
  uint32_t sesnum;
  uint32_t i;

  for (i = 1; i < g_crc_sesnum; i++)
    {
      if (g_crc_sessions[i] == NULL)
        {
          *sid = i;
          return OK;
        }
    }

  sesnum = g_crc_sessions == NULL ? CRYPTO_SW_SESSIONS : g_crc_sesnum * 2;
  table  = kmm_zalloc(sesnum * sizeof(*table));
  if (table == NULL)
    {
      return -ENOBUFS;
    }

  if (g_crc_sessions != NULL)
    {
      memcpy(table, g_crc_sessions, g_crc_sesnum * sizeof(*table));
      kmm_free(g_crc_sessions);
    }

  *sid           = g_crc_sesnum > 1 ? g_crc_sesnum : 1;
  g_crc_sessions = table;
  g_crc_sesnum   = sesnum;
  return OK;
}

/****************************************************************************
 * Name: crc_newsession
 ****************************************************************************/

static int crc_newsession(FAR uint32_t *sid, FAR struct cryptoini *cri)
{
  FAR struct stm32_crc_s **next;
  FAR struct stm32_crc_s *crc;
  uint32_t i;
  int ret;

  if (sid == NULL || cri == NULL)
    {
      return -EINVAL;
    }

  ret = nxmutex_lock(&g_crc_lock);
  if (ret < 0)
    {
      return ret;
    }

  ret = crc_allocsession_locked(&i);
  if (ret < 0)
    {
      goto out;
    }

  next = &g_crc_sessions[i];
  for (; cri != NULL; cri = cri->cri_next)
    {
      /* Keys held by a key manager are not supported */

      if ((cri->cri_flags & CRD_F_KEYID) != 0)
        {
          ret = -EINVAL;
          break;
        }

      crc = kmm_zalloc(sizeof(*crc));
      if (crc == NULL)
        {
          ret = -ENOBUFS;
          break;
        }

      *next = crc;
      next  = &crc->next;

      ret = crc_setkey(crc, cri->cri_alg, (FAR const uint8_t *)cri->cri_key,
                       cri->cri_klen / 8);
      if (ret < 0)
        {
          break;
        }
    }

  if (ret < 0)
    {
      if (g_crc_sessions[i] != NULL)
        {
          crc_freesession_locked(i);
        }
    }
  else
    {
      *sid = i;
    }

out:
  nxmutex_unlock(&g_crc_lock);
  return ret;
}

/****************************************************************************
 * Name: crc_clone
 *
 * Description:
 *   Copy a session, intermediate value included.
 *
 ****************************************************************************/

static int crc_clone(uint64_t src, FAR uint32_t *sid)
{
  FAR struct stm32_crc_s **next;
  FAR struct stm32_crc_s *from;
  FAR struct stm32_crc_s *crc;
  uint32_t lid = src & 0xffffffff;
  uint32_t i;
  int ret;

  if (sid == NULL)
    {
      return -EINVAL;
    }

  ret = nxmutex_lock(&g_crc_lock);
  if (ret < 0)
    {
      return ret;
    }

  if (lid == 0 || lid >= g_crc_sesnum || g_crc_sessions[lid] == NULL)
    {
      ret = -ENOENT;
      goto out;
    }

  ret = crc_allocsession_locked(&i);
  if (ret < 0)
    {
      goto out;
    }

  next = &g_crc_sessions[i];
  for (from = g_crc_sessions[lid]; from != NULL; from = from->next)
    {
      crc = kmm_malloc(sizeof(*crc));
      if (crc == NULL)
        {
          ret = -ENOBUFS;
          break;
        }

      memcpy(crc, from, sizeof(*crc));
      crc->next = NULL;
      *next     = crc;
      next      = &crc->next;
    }

  if (ret < 0)
    {
      if (g_crc_sessions[i] != NULL)
        {
          crc_freesession_locked(i);
        }
    }
  else
    {
      *sid = i;
    }

out:
  nxmutex_unlock(&g_crc_lock);
  return ret;
}

/****************************************************************************
 * Name: crc_freesession
 ****************************************************************************/

static int crc_freesession(uint64_t tid)
{
  int ret;

  ret = nxmutex_lock(&g_crc_lock);
  if (ret < 0)
    {
      return ret;
    }

  ret = crc_freesession_locked((uint32_t)(tid & 0xffffffff));
  nxmutex_unlock(&g_crc_lock);
  return ret;
}

/****************************************************************************
 * Name: crc_process
 *
 * Description:
 *   Process a request.  As in the software driver, a descriptor flagged
 *   CRD_F_UPDATE adds data and one without it reads the digest, the
 *   result is reported in crp_etype and an asynchronous request is
 *   completed through its callback before returning.
 *
 ****************************************************************************/

static int crc_process(FAR struct cryptop *crp)
{
  FAR struct stm32_crc_s *crc;
  FAR struct cryptodesc *crd;
  uint32_t lid;
  int ret;

  if (crp == NULL)
    {
      return -EINVAL;
    }

  ret = nxmutex_lock(&g_crc_lock);
  if (ret < 0)
    {
      return ret;
    }

  lid = crp->crp_sid & 0xffffffff;
  if (crp->crp_desc == NULL)
    {
      ret = -EINVAL;
    }
  else if (lid == 0 || lid >= g_crc_sesnum || g_crc_sessions[lid] == NULL)
    {
      ret = -ENOENT;
    }

  for (crd = crp->crp_desc; ret == OK && crd != NULL; crd = crd->crd_next)
    {
      for (crc = g_crc_sessions[lid];
           crc != NULL && crc->alg != crd->crd_alg;
           crc = crc->next);

      if (crc == NULL)
        {
          ret = -EINVAL;
          break;
        }

      if ((crd->crd_flags & CRD_F_UPDATE) != 0)
        {
          crc_update(crc, (FAR const uint8_t *)crp->crp_buf +
                          crd->crd_skip, crd->crd_len);
        }
      else if (crp->crp_mac != NULL)
        {
          crc_final(crc, (FAR uint8_t *)crp->crp_mac);
        }
      else
        {
          ret = -EINVAL;
        }
    }

  nxmutex_unlock(&g_crc_lock);

  crp->crp_etype = ret;
  if ((crp->crp_flags & CRYPTO_F_CBIMM) && crp->crp_callback != NULL)
    {
      crp->crp_callback(crp);
    }

  return OK;
}

/****************************************************************************
 * Public Functions
 ****************************************************************************/

/****************************************************************************
 * Name: stm32_crc_register
 *
 * Description:
 *   Register the CRC unit (CRYPTO_CRC8, CRYPTO_CRC16 and CRYPTO_CRC32)
 *   with the crypto framework.  Called from hwcr_init().
 *
 ****************************************************************************/

int stm32_crc_register(void)
{
  int algs[CRYPTO_ALGORITHM_MAX + 1];
  int id;

  id = crypto_get_driverid(0);
  if (id < 0)
    {
      return -ENOMEM;
    }

  memset(algs, 0, sizeof(algs));
  algs[CRYPTO_CRC8]  = CRYPTO_ALG_FLAG_SUPPORTED;
  algs[CRYPTO_CRC16] = CRYPTO_ALG_FLAG_SUPPORTED;
  algs[CRYPTO_CRC32] = CRYPTO_ALG_FLAG_SUPPORTED;

  return crypto_register2(id, algs, crc_newsession, crc_freesession,
                          crc_process, crc_clone);
}

#endif /* CONFIG_STM32_CRC && CONFIG_CRYPTO_CRYPTODEV_HARDWARE */
