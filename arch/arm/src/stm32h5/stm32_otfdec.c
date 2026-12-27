/****************************************************************************
 * arch/arm/src/stm32h5/stm32_otfdec.c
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
#include <nuttx/arch.h>
#include <nuttx/irq.h>
#include <nuttx/mutex.h>

#include <arch/barriers.h>

#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <syslog.h>

#include "arm_internal.h"
#include "hardware/stm32_memorymap.h"
#include "stm32_dcache.h"
#include "stm32_otfdec.h"

#ifdef CONFIG_STM32_OTFDEC1

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

#define OTFDEC_WINDOW_END (STM32_OCTOSPI1_BANK + STM32_OCTOSPI1_SIZE - 1)

/****************************************************************************
 * Private Data
 ****************************************************************************/

static mutex_t g_otfdec_lock = NXMUTEX_INITIALIZER;

/****************************************************************************
 * Private Functions
 ****************************************************************************/

/****************************************************************************
 * Name: stm32_otfdec_interrupt
 ****************************************************************************/

static int stm32_otfdec_interrupt(int irq, void *context, void *arg)
{
  uint32_t isr = getreg32(STM32_OTFDEC_ISR) & OTFDEC_INT_ALL;

  putreg32(isr, STM32_OTFDEC_ICR);

  if ((isr & OTFDEC_INT_SE) != 0)
    {
      syslog(LOG_ERR, "OTFDEC: security error\n");
    }

  if ((isr & OTFDEC_INT_XONE) != 0)
    {
      syslog(LOG_ERR, "OTFDEC: execute-only/never error\n");
    }

  if ((isr & OTFDEC_INT_KE) != 0)
    {
      syslog(LOG_ERR, "OTFDEC: key error\n");
    }

  return OK;
}

/****************************************************************************
 * Name: stm32_otfdec_writekey
 *
 * Description:
 *   Write the key registers.  Each write must complete before the next
 *   one, as the KEYCRC is computed on the fly.
 *
 ****************************************************************************/

static void stm32_otfdec_writekey(int region, const uint32_t key[4])
{
  int i;

  for (i = 0; i < 4; i++)
    {
      putreg32(key[i], STM32_OTFDEC_KEYR(region, i));
      UP_DSB();
      UP_ISB();
    }
}

/****************************************************************************
 * Public Functions
 ****************************************************************************/

int stm32_otfdec_initialize(void)
{
  int ret;

  ret = irq_attach(STM32_IRQ_OTFDEC1, stm32_otfdec_interrupt, NULL);
  if (ret < 0)
    {
      return ret;
    }

  putreg32(OTFDEC_INT_ALL, STM32_OTFDEC_ICR);
  putreg32(OTFDEC_INT_ALL, STM32_OTFDEC_IER);
  up_enable_irq(STM32_IRQ_OTFDEC1);
  return OK;
}

uint8_t stm32_otfdec_keycrc(const uint32_t key[4])
{
  static const uint8_t strobe[4] =
  {
    0x00, 0x03, 0x18, 0xc0
  };

  uint32_t keyval;
  uint8_t crc = 0;
  uint8_t bit;
  int i;
  int j;

  /* CRC-8 (polynomial 0x07) of the key words, each one mixed with a
   * strobe and the previous CRC (RM0481 OTFDEC, ST HAL key CRC).
   */

  for (j = 0; j < 4; j++)
    {
      keyval = key[j];
      if (j == 0)
        {
          keyval ^= 0xaa55aa55;
        }
      else
        {
          keyval ^= ((uint32_t)strobe[j] << 24) | ((uint32_t)crc << 16) |
                    ((uint32_t)strobe[j] << 8) | crc;
        }

      crc = 0;
      for (i = 31; i >= 0; i--)
        {
          bit = ((crc >> 7) ^ (keyval >> i)) & 1;
          crc <<= 1;
          if (bit != 0)
            {
              crc ^= 0x07;
            }
        }

      crc ^= 0x55;
    }

  return crc;
}

int stm32_otfdec_region_config(int region,
                               const struct stm32_otfdec_region_s *cfg,
                               unsigned int lock)
{
  uint32_t configr;
  uint32_t keycrc;
  int ret;

  if (region < 0 || region >= STM32_OTFDEC_NREGIONS || cfg == NULL ||
      cfg->start < STM32_OCTOSPI1_BANK || cfg->end > OTFDEC_WINDOW_END ||
      cfg->end <= cfg->start ||
      (cfg->start % STM32_OTFDEC_GRANULE) != 0 ||
      ((cfg->end + 1) % STM32_OTFDEC_GRANULE) != 0 ||
      (cfg->mode != STM32_OTFDEC_MODE_ALL &&
       cfg->mode != STM32_OTFDEC_MODE_INSTR) ||
      (lock & ~(STM32_OTFDEC_LOCK_KEY | STM32_OTFDEC_LOCK_CONFIG)) != 0)
    {
      return -EINVAL;
    }

  ret = nxmutex_lock(&g_otfdec_lock);
  if (ret < 0)
    {
      return ret;
    }

  configr = getreg32(STM32_OTFDEC_CONFIGR(region));
  if ((configr & OTFDEC_CONFIGR_CONFIGLOCK) != 0)
    {
      ret = -EPERM;
      goto out;
    }

  /* The region is reconfigured disabled */

  configr &= ~(OTFDEC_CONFIGR_REG_EN | OTFDEC_CONFIGR_MODE_MASK |
               OTFDEC_CONFIGR_VERSION_MASK);
  putreg32(configr, STM32_OTFDEC_CONFIGR(region));

  configr |= cfg->mode == STM32_OTFDEC_MODE_ALL ? OTFDEC_CONFIGR_MODE_ALL :
                                                  OTFDEC_CONFIGR_MODE_INSTR;
  putreg32(configr, STM32_OTFDEC_CONFIGR(region));

  /* Writes to locked key registers are ignored: then only check that the
   * locked key is the one given.
   */

  if ((configr & OTFDEC_CONFIGR_KEYLOCK) == 0)
    {
      stm32_otfdec_writekey(region, cfg->key);
    }

  keycrc = (getreg32(STM32_OTFDEC_CONFIGR(region)) &
            OTFDEC_CONFIGR_KEYCRC_MASK) >> OTFDEC_CONFIGR_KEYCRC_SHIFT;
  if (keycrc != stm32_otfdec_keycrc(cfg->key))
    {
      ret = (configr & OTFDEC_CONFIGR_KEYLOCK) != 0 ? -EPERM : -EIO;
      goto out;
    }

  putreg32(cfg->nonce[0], STM32_OTFDEC_NONCER0(region));
  putreg32(cfg->nonce[1], STM32_OTFDEC_NONCER1(region));
  putreg32(cfg->start, STM32_OTFDEC_STARTR(region));
  putreg32(cfg->end, STM32_OTFDEC_ENDR(region));

  configr |= (uint32_t)cfg->version << OTFDEC_CONFIGR_VERSION_SHIFT;
  putreg32(configr, STM32_OTFDEC_CONFIGR(region));

  configr |= OTFDEC_CONFIGR_REG_EN;
  putreg32(configr, STM32_OTFDEC_CONFIGR(region));

  if ((lock & STM32_OTFDEC_LOCK_KEY) != 0)
    {
      configr |= OTFDEC_CONFIGR_KEYLOCK;
      putreg32(configr, STM32_OTFDEC_CONFIGR(region));
    }

  if ((lock & STM32_OTFDEC_LOCK_CONFIG) != 0)
    {
      configr |= OTFDEC_CONFIGR_CONFIGLOCK;
      putreg32(configr, STM32_OTFDEC_CONFIGR(region));
    }

#ifdef CONFIG_STM32_DCACHE1
  /* Lines cached from the region before were not decrypted the same way */

  stm32_dcache_invalidate_range(cfg->start, cfg->end - cfg->start + 1);
#endif

out:
  nxmutex_unlock(&g_otfdec_lock);
  return ret;
}

int stm32_otfdec_region_enable(int region, bool enable)
{
  uint32_t configr;
  int ret;

  if (region < 0 || region >= STM32_OTFDEC_NREGIONS)
    {
      return -EINVAL;
    }

  ret = nxmutex_lock(&g_otfdec_lock);
  if (ret < 0)
    {
      return ret;
    }

  configr = getreg32(STM32_OTFDEC_CONFIGR(region));
  if ((configr & OTFDEC_CONFIGR_CONFIGLOCK) != 0)
    {
      ret = -EPERM;
    }
  else
    {
      if (enable)
        {
          configr |= OTFDEC_CONFIGR_REG_EN;
        }
      else
        {
          configr &= ~OTFDEC_CONFIGR_REG_EN;
        }

      putreg32(configr, STM32_OTFDEC_CONFIGR(region));

#ifdef CONFIG_STM32_DCACHE1
      stm32_dcache_invalidate_range(getreg32(STM32_OTFDEC_STARTR(region)),
                                    getreg32(STM32_OTFDEC_ENDR(region)) -
                                    getreg32(STM32_OTFDEC_STARTR(region)) +
                                    1);
#endif
    }

  nxmutex_unlock(&g_otfdec_lock);
  return ret;
}

void stm32_otfdec_set_privileged(bool priv)
{
  putreg32(priv ? OTFDEC_PRIVCFGR_PRIV : 0, STM32_OTFDEC_PRIVCFGR);
}

int stm32_otfdec_encrypt(int region, const uint32_t *in, uint32_t *out,
                         size_t nwords, uintptr_t addr)
{
  volatile uint32_t *ext = (volatile uint32_t *)addr;
  uint32_t configr;
#ifdef CONFIG_STM32_DCACHE1
  irqstate_t flags;
  bool dcache;
#endif
  size_t i;
  int ret;

  if (region < 0 || region >= STM32_OTFDEC_NREGIONS || in == NULL ||
      out == NULL || nwords == 0 || (addr & 3) != 0 ||
      nwords > (SIZE_MAX - addr) / 4)
    {
      return -EINVAL;
    }

  ret = nxmutex_lock(&g_otfdec_lock);
  if (ret < 0)
    {
      return ret;
    }

  configr = getreg32(STM32_OTFDEC_CONFIGR(region));
  if ((configr & OTFDEC_CONFIGR_REG_EN) == 0 ||
      (configr & OTFDEC_CONFIGR_MODE_MASK) != OTFDEC_CONFIGR_MODE_ALL)
    {
      ret = -EPERM;
      goto out;
    }

  if (addr < getreg32(STM32_OTFDEC_STARTR(region)) ||
      addr + nwords * 4 - 1 > getreg32(STM32_OTFDEC_ENDR(region)))
    {
      ret = -EINVAL;
      goto out;
    }

#ifdef CONFIG_STM32_DCACHE1
  /* The words written and read back must not go through DCACHE1.
   * Disabling it drops every line, so write back the dirty FMC lines
   * first, with interrupts off so that no line gets dirty meanwhile.
   */

  flags  = enter_critical_section();
  dcache = stm32_dcache_enabled();
  if (dcache)
    {
      stm32_dcache_clean_range(STM32_FMC_BANK1,
                               STM32_OCTOSPI1_BANK - STM32_FMC_BANK1);
      stm32_dcache_disable();
    }

  leave_critical_section(flags);
#endif

  modifyreg32(STM32_OTFDEC_CR, 0, OTFDEC_CR_ENC);

  for (i = 0; i < nwords; i++)
    {
      ext[i] = in[i];
      out[i] = ext[i];
    }

  modifyreg32(STM32_OTFDEC_CR, OTFDEC_CR_ENC, 0);

#ifdef CONFIG_STM32_DCACHE1
  if (dcache)
    {
      stm32_dcache_enable();
    }
#endif

out:
  nxmutex_unlock(&g_otfdec_lock);
  return ret;
}

#endif /* CONFIG_STM32_OTFDEC1 */
