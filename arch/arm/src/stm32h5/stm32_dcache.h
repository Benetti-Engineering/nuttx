/****************************************************************************
 * arch/arm/src/stm32h5/stm32_dcache.h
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

#ifndef __ARCH_ARM_SRC_STM32H5_STM32_DCACHE_H
#define __ARCH_ARM_SRC_STM32H5_STM32_DCACHE_H

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "chip.h"
#include "hardware/stm32_dcache.h"

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

#define STM32_DCACHE_LINESIZE 16

/****************************************************************************
 * Public Types
 ****************************************************************************/

#ifndef __ASSEMBLY__

/* DCACHE1 hit and miss monitors */

struct stm32_dcache_monitors_s
{
  uint32_t rhit;   /* Read hits */
  uint32_t rmiss;  /* Read misses (16 bits) */
  uint32_t whit;   /* Write hits */
  uint32_t wmiss;  /* Write misses (16 bits) */
};

/****************************************************************************
 * Public Function Prototypes
 ****************************************************************************/

#if defined(__cplusplus)
extern "C"
{
#endif

#ifdef CONFIG_STM32_DCACHE1

/****************************************************************************
 * Name: stm32_dcache_enable
 *
 * Description:
 *   Enable DCACHE1, which caches the data accesses of the Cortex-M33 S-AHB
 *   bus to the external memories (FMC and OCTOSPI1).  It waits for a
 *   running invalidate to end first.  Which addresses are actually cached
 *   depends on the MPU or default memory attributes.
 *
 * Returned Value:
 *   OK, or -ETIMEDOUT if the cache stayed busy; it is then left disabled.
 *
 ****************************************************************************/

int stm32_dcache_enable(void);

/****************************************************************************
 * Name: stm32_dcache_disable
 *
 * Description:
 *   Disable DCACHE1.  This invalidates the whole cache, dirty lines
 *   included: clean the write-back ranges first.
 *
 ****************************************************************************/

void stm32_dcache_disable(void);

/****************************************************************************
 * Name: stm32_dcache_enabled
 *
 * Description:
 *   Return true if DCACHE1 is enabled.
 *
 ****************************************************************************/

bool stm32_dcache_enabled(void);

/****************************************************************************
 * Name: stm32_dcache_invalidate
 *
 * Description:
 *   Invalidate the whole DCACHE1 and wait for the end.  Dirty lines are
 *   lost.
 *
 * Returned Value:
 *   OK or -ETIMEDOUT.
 *
 ****************************************************************************/

int stm32_dcache_invalidate(void);

/****************************************************************************
 * Name: stm32_dcache_invalidate_range, stm32_dcache_clean_range,
 *       stm32_dcache_clean_invalidate_range
 *
 * Description:
 *   Invalidate, clean, or clean and invalidate the DCACHE1 lines of the
 *   address range [start, start + size) and wait for the end.  The range
 *   is extended to whole 16-byte cache lines.  Nothing is done if DCACHE1
 *   is disabled.
 *
 * Returned Value:
 *   OK, -EINVAL for an empty or wrapping range, or -ETIMEDOUT.
 *
 ****************************************************************************/

int stm32_dcache_invalidate_range(uintptr_t start, size_t size);
int stm32_dcache_clean_range(uintptr_t start, size_t size);
int stm32_dcache_clean_invalidate_range(uintptr_t start, size_t size);

/****************************************************************************
 * Name: stm32_dcache_monitors_enable
 *
 * Description:
 *   Start (enable true) or stop the hit and miss monitors.
 *
 ****************************************************************************/

void stm32_dcache_monitors_enable(bool enable);

/****************************************************************************
 * Name: stm32_dcache_monitors_reset
 *
 * Description:
 *   Reset the hit and miss monitors to zero.
 *
 ****************************************************************************/

void stm32_dcache_monitors_reset(void);

/****************************************************************************
 * Name: stm32_dcache_monitors_get
 *
 * Description:
 *   Read the hit and miss monitors.
 *
 ****************************************************************************/

void stm32_dcache_monitors_get(struct stm32_dcache_monitors_s *mon);

#endif /* CONFIG_STM32_DCACHE1 */

#if defined(__cplusplus)
}
#endif

#endif /* __ASSEMBLY__ */
#endif /* __ARCH_ARM_SRC_STM32H5_STM32_DCACHE_H */
