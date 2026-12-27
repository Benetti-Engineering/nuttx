/****************************************************************************
 * arch/arm/src/stm32h5/hardware/stm32_otfdec.h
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

#ifndef __ARCH_ARM_SRC_STM32H5_HARDWARE_STM32_OTFDEC_H
#define __ARCH_ARM_SRC_STM32H5_HARDWARE_STM32_OTFDEC_H

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>
#include "chip.h"

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

#define STM32_OTFDEC_NREGIONS            4

/* Register Offsets *********************************************************/

#define STM32_OTFDEC_CR_OFFSET           0x0000 /* Control register */
#define STM32_OTFDEC_PRIVCFGR_OFFSET     0x0010 /* Privileged access control */

/* Region x = 0..3 (region 1..4 in RM0481) */

#define STM32_OTFDEC_REG_OFFSET(x)       (0x0020 + 0x30 * (x))
#define STM32_OTFDEC_CONFIGR_OFFSET(x)   (STM32_OTFDEC_REG_OFFSET(x) + 0x00)
#define STM32_OTFDEC_STARTR_OFFSET(x)    (STM32_OTFDEC_REG_OFFSET(x) + 0x04)
#define STM32_OTFDEC_ENDR_OFFSET(x)      (STM32_OTFDEC_REG_OFFSET(x) + 0x08)
#define STM32_OTFDEC_NONCER0_OFFSET(x)   (STM32_OTFDEC_REG_OFFSET(x) + 0x0c)
#define STM32_OTFDEC_NONCER1_OFFSET(x)   (STM32_OTFDEC_REG_OFFSET(x) + 0x10)
#define STM32_OTFDEC_KEYR_OFFSET(x, n)   (STM32_OTFDEC_REG_OFFSET(x) + 0x14 + 4 * (n))

#define STM32_OTFDEC_ISR_OFFSET          0x0300 /* Interrupt status register */
#define STM32_OTFDEC_ICR_OFFSET          0x0304 /* Interrupt clear register */
#define STM32_OTFDEC_IER_OFFSET          0x0308 /* Interrupt enable register */

/* Register Addresses *******************************************************/

#define STM32_OTFDEC_CR          (STM32_OTFDEC1_BASE + STM32_OTFDEC_CR_OFFSET)
#define STM32_OTFDEC_PRIVCFGR    (STM32_OTFDEC1_BASE + STM32_OTFDEC_PRIVCFGR_OFFSET)
#define STM32_OTFDEC_CONFIGR(x)  (STM32_OTFDEC1_BASE + STM32_OTFDEC_CONFIGR_OFFSET(x))
#define STM32_OTFDEC_STARTR(x)   (STM32_OTFDEC1_BASE + STM32_OTFDEC_STARTR_OFFSET(x))
#define STM32_OTFDEC_ENDR(x)     (STM32_OTFDEC1_BASE + STM32_OTFDEC_ENDR_OFFSET(x))
#define STM32_OTFDEC_NONCER0(x)  (STM32_OTFDEC1_BASE + STM32_OTFDEC_NONCER0_OFFSET(x))
#define STM32_OTFDEC_NONCER1(x)  (STM32_OTFDEC1_BASE + STM32_OTFDEC_NONCER1_OFFSET(x))
#define STM32_OTFDEC_KEYR(x, n)  (STM32_OTFDEC1_BASE + STM32_OTFDEC_KEYR_OFFSET(x, n))
#define STM32_OTFDEC_ISR         (STM32_OTFDEC1_BASE + STM32_OTFDEC_ISR_OFFSET)
#define STM32_OTFDEC_ICR         (STM32_OTFDEC1_BASE + STM32_OTFDEC_ICR_OFFSET)
#define STM32_OTFDEC_IER         (STM32_OTFDEC1_BASE + STM32_OTFDEC_IER_OFFSET)

/* Register Bitfield Definitions ********************************************/

/* Control register */

#define OTFDEC_CR_ENC                (1 << 0)  /* Encryption mode */

/* Privileged access control configuration register */

#define OTFDEC_PRIVCFGR_PRIV         (1 << 0)  /* Privileged access only */

/* Region configuration register */

#define OTFDEC_CONFIGR_REG_EN        (1 << 0)  /* Region enable */
#define OTFDEC_CONFIGR_CONFIGLOCK    (1 << 1)  /* Configuration lock */
#define OTFDEC_CONFIGR_KEYLOCK       (1 << 2)  /* Key lock */
#define OTFDEC_CONFIGR_MODE_SHIFT    (4)       /* Bits 4-5: Operating mode */
#define OTFDEC_CONFIGR_MODE_MASK     (0x3 << OTFDEC_CONFIGR_MODE_SHIFT)
#  define OTFDEC_CONFIGR_MODE_ALL    (0x2 << OTFDEC_CONFIGR_MODE_SHIFT)
#  define OTFDEC_CONFIGR_MODE_INSTR  (0x3 << OTFDEC_CONFIGR_MODE_SHIFT)
#define OTFDEC_CONFIGR_KEYCRC_SHIFT  (8)       /* Bits 8-15: Key CRC */
#define OTFDEC_CONFIGR_KEYCRC_MASK   (0xff << OTFDEC_CONFIGR_KEYCRC_SHIFT)
#define OTFDEC_CONFIGR_VERSION_SHIFT (16)      /* Bits 16-31: Version */
#define OTFDEC_CONFIGR_VERSION_MASK  (0xffffu << OTFDEC_CONFIGR_VERSION_SHIFT)

/* Interrupt status, clear and enable registers */

#define OTFDEC_INT_SE                (1 << 0)  /* Security error */
#define OTFDEC_INT_XONE              (1 << 1)  /* Execute-only/never error */
#define OTFDEC_INT_KE                (1 << 2)  /* Key error */
#define OTFDEC_INT_ALL               (OTFDEC_INT_SE | OTFDEC_INT_XONE | \
                                      OTFDEC_INT_KE)

#endif /* __ARCH_ARM_SRC_STM32H5_HARDWARE_STM32_OTFDEC_H */
