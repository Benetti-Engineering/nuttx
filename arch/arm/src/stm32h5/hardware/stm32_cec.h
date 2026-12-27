/****************************************************************************
 * arch/arm/src/stm32h5/hardware/stm32_cec.h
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

#ifndef __ARCH_ARM_SRC_STM32H5_HARDWARE_STM32_CEC_H
#define __ARCH_ARM_SRC_STM32H5_HARDWARE_STM32_CEC_H

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>
#include "chip.h"

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/* Register Offsets *********************************************************/

#define STM32_CEC_CR_OFFSET      0x0000  /* Control register */
#define STM32_CEC_CFGR_OFFSET    0x0004  /* Configuration register */
#define STM32_CEC_TXDR_OFFSET    0x0008  /* Tx data register */
#define STM32_CEC_RXDR_OFFSET    0x000c  /* Rx data register */
#define STM32_CEC_ISR_OFFSET     0x0010  /* Interrupt and status register */
#define STM32_CEC_IER_OFFSET     0x0014  /* Interrupt enable register */

/* Register Addresses *******************************************************/

#define STM32_CEC_CR             (STM32_HDMICEC_BASE + STM32_CEC_CR_OFFSET)
#define STM32_CEC_CFGR           (STM32_HDMICEC_BASE + STM32_CEC_CFGR_OFFSET)
#define STM32_CEC_TXDR           (STM32_HDMICEC_BASE + STM32_CEC_TXDR_OFFSET)
#define STM32_CEC_RXDR           (STM32_HDMICEC_BASE + STM32_CEC_RXDR_OFFSET)
#define STM32_CEC_ISR            (STM32_HDMICEC_BASE + STM32_CEC_ISR_OFFSET)
#define STM32_CEC_IER            (STM32_HDMICEC_BASE + STM32_CEC_IER_OFFSET)

/* Register Bitfield Definitions ********************************************/

/* Control register */

#define CEC_CR_CECEN             (1 << 0)  /* Bit 0: CEC enable */
#define CEC_CR_TXSOM             (1 << 1)  /* Bit 1: Tx start of message */
#define CEC_CR_TXEOM             (1 << 2)  /* Bit 2: Tx end of message */

/* Configuration register (writable only when CECEN = 0) */

#define CEC_CFGR_SFT_SHIFT       (0)       /* Bits 0-2: Signal free time */
#define CEC_CFGR_SFT_MASK        (7 << CEC_CFGR_SFT_SHIFT)
#  define CEC_CFGR_SFT(n)        ((uint32_t)(n) << CEC_CFGR_SFT_SHIFT)
#define CEC_CFGR_RXTOL           (1 << 3)  /* Bit 3: Rx tolerance */
#define CEC_CFGR_BRESTP          (1 << 4)  /* Bit 4: Stop Rx on BRE */
#define CEC_CFGR_BREGEN          (1 << 5)  /* Bit 5: Error bit on BRE */
#define CEC_CFGR_LBPEGEN         (1 << 6)  /* Bit 6: Error bit on LBPE */
#define CEC_CFGR_BRDNOGEN        (1 << 7)  /* Bit 7: No broadcast error bit */
#define CEC_CFGR_SFTOPT          (1 << 8)  /* Bit 8: SFT start option */
#define CEC_CFGR_OAR_SHIFT       (16)      /* Bits 16-30: Own address mask */
#define CEC_CFGR_OAR_MASK        (0x7fff << CEC_CFGR_OAR_SHIFT)
#  define CEC_CFGR_OAR(m)        ((uint32_t)(m) << CEC_CFGR_OAR_SHIFT)
#define CEC_CFGR_LSTN            (1 << 31) /* Bit 31: Listen mode */

/* Tx and Rx data registers */

#define CEC_TXDR_MASK            0xff
#define CEC_RXDR_MASK            0xff

/* Interrupt and status register (write 1 to clear) */

#define CEC_ISR_RXBR             (1 << 0)  /* Bit 0: Rx byte received */
#define CEC_ISR_RXEND            (1 << 1)  /* Bit 1: End of reception */
#define CEC_ISR_RXOVR            (1 << 2)  /* Bit 2: Rx overrun */
#define CEC_ISR_BRE              (1 << 3)  /* Bit 3: Rx bit rising error */
#define CEC_ISR_SBPE             (1 << 4)  /* Bit 4: Rx short bit period */
#define CEC_ISR_LBPE             (1 << 5)  /* Bit 5: Rx long bit period */
#define CEC_ISR_RXACKE           (1 << 6)  /* Bit 6: Rx missing ack */
#define CEC_ISR_ARBLST           (1 << 7)  /* Bit 7: Arbitration lost */
#define CEC_ISR_TXBR             (1 << 8)  /* Bit 8: Tx byte request */
#define CEC_ISR_TXEND            (1 << 9)  /* Bit 9: End of transmission */
#define CEC_ISR_TXUDR            (1 << 10) /* Bit 10: Tx buffer underrun */
#define CEC_ISR_TXERR            (1 << 11) /* Bit 11: Tx error */
#define CEC_ISR_TXACKE           (1 << 12) /* Bit 12: Tx missing ack */

#define CEC_ISR_RXERRORS         (CEC_ISR_RXOVR | CEC_ISR_BRE | \
                                  CEC_ISR_SBPE | CEC_ISR_LBPE | \
                                  CEC_ISR_RXACKE)
#define CEC_ISR_TXERRORS         (CEC_ISR_TXUDR | CEC_ISR_TXERR | \
                                  CEC_ISR_TXACKE)
#define CEC_ISR_ALL              (0x1fff)

/* Interrupt enable register */

#define CEC_IER_RXBRIE           (1 << 0)  /* Bit 0: Rx byte received IE */
#define CEC_IER_RXENDIE          (1 << 1)  /* Bit 1: End of reception IE */
#define CEC_IER_RXOVRIE          (1 << 2)  /* Bit 2: Rx overrun IE */
#define CEC_IER_BREIE            (1 << 3)  /* Bit 3: Rx bit rising error IE */
#define CEC_IER_SBPEIE           (1 << 4)  /* Bit 4: Rx short bit period IE */
#define CEC_IER_LBPEIE           (1 << 5)  /* Bit 5: Rx long bit period IE */
#define CEC_IER_RXACKEIE         (1 << 6)  /* Bit 6: Rx missing ack IE */
#define CEC_IER_ARBLSTIE         (1 << 7)  /* Bit 7: Arbitration lost IE */
#define CEC_IER_TXBRIE           (1 << 8)  /* Bit 8: Tx byte request IE */
#define CEC_IER_TXENDIE          (1 << 9)  /* Bit 9: End of transmission IE */
#define CEC_IER_TXUDRIE          (1 << 10) /* Bit 10: Tx buffer underrun IE */
#define CEC_IER_TXERRIE          (1 << 11) /* Bit 11: Tx error IE */
#define CEC_IER_TXACKEIE         (1 << 12) /* Bit 12: Tx missing ack IE */

#define CEC_IER_ALL              (0x1fff)

#endif /* __ARCH_ARM_SRC_STM32H5_HARDWARE_STM32_CEC_H */
