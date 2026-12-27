/****************************************************************************
 * arch/arm/src/stm32h5/stm32_dcache.c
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
#include <nuttx/spinlock.h>

#include <errno.h>
#include <stdbool.h>
#include <stdint.h>

#include "arm_internal.h"
#include "stm32_dcache.h"

#ifdef CONFIG_STM32_DCACHE1

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/* Polling loops for the full invalidate and the range commands */

#define STM32_DCACHE_BUSY_TIMEOUT 100000

/****************************************************************************
 * Private Data
 ****************************************************************************/

static spinlock_t g_dcache_lock = SP_UNLOCKED;

/****************************************************************************
 * Private Functions
 ****************************************************************************/

/****************************************************************************
 * Name: stm32_dcache_wait
 *
 * Description:
 *   Wait for the status bits in mask to be cleared (set is false) or for
 *   one of them to be set (set is true).
 *
 ****************************************************************************/

static int stm32_dcache_wait(uint32_t mask, bool set)
{
  uint32_t timeout = STM32_DCACHE_BUSY_TIMEOUT;

  while (((getreg32(STM32_DCACHE_SR) & mask) != 0) != set)
    {
      if (--timeout == 0)
        {
          return -ETIMEDOUT;
        }
    }

  return OK;
}

/****************************************************************************
 * Name: stm32_dcache_range
 *
 * Description:
 *   Run a range command (RM0481 DCACHE "range cache commands") and wait for
 *   its end.
 *
 ****************************************************************************/

static int stm32_dcache_range(uint32_t cmd, uintptr_t start, size_t size)
{
  irqstate_t flags;
  uint32_t regval;
  uintptr_t end;
  int ret;

  if (size == 0 || start + size - 1 < start)
    {
      return -EINVAL;
    }

  end = start + size - 1;

  flags = spin_lock_irqsave(&g_dcache_lock);

  if ((getreg32(STM32_DCACHE_CR) & DCACHE_CR_EN) == 0)
    {
      /* Nothing is cached: disabling the cache invalidated it */

      spin_unlock_irqrestore(&g_dcache_lock, flags);
      return OK;
    }

  ret = stm32_dcache_wait(DCACHE_SR_BUSYF | DCACHE_SR_BUSYCMDF, false);
  if (ret < 0)
    {
      goto out;
    }

  putreg32(DCACHE_FCR_CBSYENDF | DCACHE_FCR_CCMDENDF, STM32_DCACHE_FCR);
  putreg32(start & DCACHE_CMDADDR_MASK, STM32_DCACHE_CMDRSADDRR);
  putreg32(end & DCACHE_CMDADDR_MASK, STM32_DCACHE_CMDREADDRR);

  regval  = getreg32(STM32_DCACHE_CR);
  regval &= ~DCACHE_CR_CACHECMD_MASK;
  regval |= cmd;
  putreg32(regval, STM32_DCACHE_CR);
  putreg32(regval | DCACHE_CR_STARTCMD, STM32_DCACHE_CR);

  ret = stm32_dcache_wait(DCACHE_SR_CMDENDF, true);
  putreg32(DCACHE_FCR_CCMDENDF, STM32_DCACHE_FCR);

out:
  spin_unlock_irqrestore(&g_dcache_lock, flags);
  return ret;
}

/****************************************************************************
 * Public Functions
 ****************************************************************************/

int stm32_dcache_enable(void)
{
  irqstate_t flags;
  int ret;

  flags = spin_lock_irqsave(&g_dcache_lock);

  /* An invalidate runs after reset and after EN is cleared; the cache
   * must not be enabled before it ends.
   */

  ret = stm32_dcache_wait(DCACHE_SR_BUSYF | DCACHE_SR_BUSYCMDF, false);
  if (ret == OK)
    {
      putreg32(DCACHE_FCR_CBSYENDF | DCACHE_FCR_CCMDENDF |
               DCACHE_FCR_CERRF, STM32_DCACHE_FCR);
      modifyreg32(STM32_DCACHE_CR, 0, DCACHE_CR_EN);
    }

  spin_unlock_irqrestore(&g_dcache_lock, flags);
  return ret;
}

void stm32_dcache_disable(void)
{
  irqstate_t flags;

  flags = spin_lock_irqsave(&g_dcache_lock);

  if ((getreg32(STM32_DCACHE_CR) & DCACHE_CR_EN) != 0)
    {
      modifyreg32(STM32_DCACHE_CR, DCACHE_CR_EN, 0);

      /* The cache is disabled anyway: stm32_dcache_enable() waits again */

      stm32_dcache_wait(DCACHE_SR_BUSYF | DCACHE_SR_BUSYCMDF, false);
      putreg32(DCACHE_FCR_CBSYENDF, STM32_DCACHE_FCR);
    }

  spin_unlock_irqrestore(&g_dcache_lock, flags);
}

bool stm32_dcache_enabled(void)
{
  return (getreg32(STM32_DCACHE_CR) & DCACHE_CR_EN) != 0;
}

int stm32_dcache_invalidate(void)
{
  irqstate_t flags;
  int ret;

  flags = spin_lock_irqsave(&g_dcache_lock);

  ret = stm32_dcache_wait(DCACHE_SR_BUSYF | DCACHE_SR_BUSYCMDF, false);
  if (ret == OK)
    {
      putreg32(DCACHE_FCR_CBSYENDF | DCACHE_FCR_CCMDENDF, STM32_DCACHE_FCR);
      modifyreg32(STM32_DCACHE_CR, DCACHE_CR_CACHECMD_MASK,
                  DCACHE_CR_CACHEINV);
      ret = stm32_dcache_wait(DCACHE_SR_BUSYF, false);
      putreg32(DCACHE_FCR_CBSYENDF, STM32_DCACHE_FCR);
    }

  spin_unlock_irqrestore(&g_dcache_lock, flags);
  return ret;
}

int stm32_dcache_invalidate_range(uintptr_t start, size_t size)
{
  return stm32_dcache_range(DCACHE_CR_CACHECMD_INV, start, size);
}

int stm32_dcache_clean_range(uintptr_t start, size_t size)
{
  return stm32_dcache_range(DCACHE_CR_CACHECMD_CLEAN, start, size);
}

int stm32_dcache_clean_invalidate_range(uintptr_t start, size_t size)
{
  return stm32_dcache_range(DCACHE_CR_CACHECMD_CINV, start, size);
}

void stm32_dcache_monitors_enable(bool enable)
{
  modifyreg32(STM32_DCACHE_CR, enable ? 0 : DCACHE_CR_MONEN_ALL,
              enable ? DCACHE_CR_MONEN_ALL : 0);
}

void stm32_dcache_monitors_reset(void)
{
  modifyreg32(STM32_DCACHE_CR, 0, DCACHE_CR_MONRST_ALL);
  modifyreg32(STM32_DCACHE_CR, DCACHE_CR_MONRST_ALL, 0);
}

void stm32_dcache_monitors_get(struct stm32_dcache_monitors_s *mon)
{
  mon->rhit  = getreg32(STM32_DCACHE_RHMONR);
  mon->rmiss = getreg32(STM32_DCACHE_RMMONR) & DCACHE_RMMONR_MASK;
  mon->whit  = getreg32(STM32_DCACHE_WHMONR);
  mon->wmiss = getreg32(STM32_DCACHE_WMMONR) & DCACHE_WMMONR_MASK;
}

#endif /* CONFIG_STM32_DCACHE1 */
