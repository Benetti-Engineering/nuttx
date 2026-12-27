/****************************************************************************
 * arch/arm/src/stm32h5/hardware/stm32_pssi.h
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

#ifndef __ARCH_ARM_SRC_STM32H5_HARDWARE_STM32_PSSI_H
#define __ARCH_ARM_SRC_STM32H5_HARDWARE_STM32_PSSI_H

/* The PSSI shares its pins, clock, reset and interrupt with the DCMI (see
 * stm32_dcmi.h), but it has its own registers at STM32_PSSI_BASE.
 */

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>

#include "chip.h"
#include "hardware/stm32_memorymap.h"

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/* Register Offsets *********************************************************/

#define STM32_PSSI_CR_OFFSET       0x0000  /* Control register */
#define STM32_PSSI_SR_OFFSET       0x0004  /* Status register */
#define STM32_PSSI_RIS_OFFSET      0x0008  /* Raw interrupt status register */
#define STM32_PSSI_IER_OFFSET      0x000c  /* Interrupt enable register */
#define STM32_PSSI_MIS_OFFSET      0x0010  /* Masked interrupt status register */
#define STM32_PSSI_ICR_OFFSET      0x0014  /* Interrupt clear register */
#define STM32_PSSI_DR_OFFSET       0x0028  /* Data register */

/* Register Addresses *******************************************************/

#define STM32_PSSI_CR              (STM32_PSSI_BASE + STM32_PSSI_CR_OFFSET)
#define STM32_PSSI_SR              (STM32_PSSI_BASE + STM32_PSSI_SR_OFFSET)
#define STM32_PSSI_RIS             (STM32_PSSI_BASE + STM32_PSSI_RIS_OFFSET)
#define STM32_PSSI_IER             (STM32_PSSI_BASE + STM32_PSSI_IER_OFFSET)
#define STM32_PSSI_MIS             (STM32_PSSI_BASE + STM32_PSSI_MIS_OFFSET)
#define STM32_PSSI_ICR             (STM32_PSSI_BASE + STM32_PSSI_ICR_OFFSET)
#define STM32_PSSI_DR              (STM32_PSSI_BASE + STM32_PSSI_DR_OFFSET)

/* Register Bitfield Definitions ********************************************/

/* Control register */

#define PSSI_CR_CKPOL              (1 << 5)  /* Bit 5: Rising edge in, falling out */
#define PSSI_CR_DEPOL              (1 << 6)  /* Bit 6: DE active high */
#define PSSI_CR_RDYPOL             (1 << 8)  /* Bit 8: RDY active high */
#define PSSI_CR_EDM_SHIFT          (10)      /* Bits 10-11: Data lines */
#define PSSI_CR_EDM_MASK           (3 << PSSI_CR_EDM_SHIFT)
#  define PSSI_CR_EDM_8LINES       (0 << PSSI_CR_EDM_SHIFT)
#  define PSSI_CR_EDM_16LINES      (3 << PSSI_CR_EDM_SHIFT)
#define PSSI_CR_ENABLE             (1 << 14) /* Bit 14: PSSI enable */
#define PSSI_CR_DERDYCFG_SHIFT     (18)      /* Bits 18-20: DE and RDY */
#define PSSI_CR_DERDYCFG_MASK      (7 << PSSI_CR_DERDYCFG_SHIFT)
#  define PSSI_CR_DERDYCFG_NONE    (0 << PSSI_CR_DERDYCFG_SHIFT) /* No DE, no RDY */
#  define PSSI_CR_DERDYCFG_RDY     (1 << PSSI_CR_DERDYCFG_SHIFT) /* RDY only */
#  define PSSI_CR_DERDYCFG_DE      (2 << PSSI_CR_DERDYCFG_SHIFT) /* DE only */
#  define PSSI_CR_DERDYCFG_DERDY   (3 << PSSI_CR_DERDYCFG_SHIFT) /* DE and RDY */
#  define PSSI_CR_DERDYCFG_RDYBIDI (4 << PSSI_CR_DERDYCFG_SHIFT) /* Both on RDY pin */
#  define PSSI_CR_DERDYCFG_RDYONDE (5 << PSSI_CR_DERDYCFG_SHIFT) /* RDY on DE pin */
#  define PSSI_CR_DERDYCFG_DEONRDY (6 << PSSI_CR_DERDYCFG_SHIFT) /* DE on RDY pin */
#  define PSSI_CR_DERDYCFG_DEBIDI  (7 << PSSI_CR_DERDYCFG_SHIFT) /* Both on DE pin */

#define PSSI_CR_DMAEN              (1 << 30) /* Bit 30: DMA enable */
#define PSSI_CR_OUTEN              (1 << 31) /* Bit 31: Data output (transmit) */

/* Status register */

#define PSSI_SR_RTT4B              (1 << 2)  /* Bit 2: Ready to transfer four bytes */
#define PSSI_SR_RTT1B              (1 << 3)  /* Bit 3: Ready to transfer one byte */

/* Raw, enable, masked and clear interrupt registers */

#define PSSI_INT_OVR               (1 << 1)  /* Bit 1: Overrun or underrun */

#endif /* __ARCH_ARM_SRC_STM32H5_HARDWARE_STM32_PSSI_H */
