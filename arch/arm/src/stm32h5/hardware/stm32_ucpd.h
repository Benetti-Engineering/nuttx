/****************************************************************************
 * arch/arm/src/stm32h5/hardware/stm32_ucpd.h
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

#ifndef __ARCH_ARM_SRC_STM32H5_HARDWARE_STM32_UCPD_H
#define __ARCH_ARM_SRC_STM32H5_HARDWARE_STM32_UCPD_H

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>
#include "chip.h"

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/* Register Offsets *********************************************************/

#define STM32_UCPD_CFG1_OFFSET      0x0000  /* Configuration register 1 */
#define STM32_UCPD_CFG2_OFFSET      0x0004  /* Configuration register 2 */
#define STM32_UCPD_CFG3_OFFSET      0x0008  /* Configuration register 3 */
#define STM32_UCPD_CR_OFFSET        0x000c  /* Control register */
#define STM32_UCPD_IMR_OFFSET       0x0010  /* Interrupt mask register */
#define STM32_UCPD_SR_OFFSET        0x0014  /* Status register */
#define STM32_UCPD_ICR_OFFSET       0x0018  /* Interrupt clear register */
#define STM32_UCPD_TXORDSET_OFFSET  0x001c  /* Tx ordered set type register */
#define STM32_UCPD_TXPAYSZ_OFFSET   0x0020  /* Tx payload size register */
#define STM32_UCPD_TXDR_OFFSET      0x0024  /* Tx data register */
#define STM32_UCPD_RXORDSET_OFFSET  0x0028  /* Rx ordered set register */
#define STM32_UCPD_RXPAYSZ_OFFSET   0x002c  /* Rx payload size register */
#define STM32_UCPD_RXDR_OFFSET      0x0030  /* Rx data register */
#define STM32_UCPD_RXORDEXT1_OFFSET 0x0034  /* Rx ordered set extension 1 */
#define STM32_UCPD_RXORDEXT2_OFFSET 0x0038  /* Rx ordered set extension 2 */

/* Register Addresses *******************************************************/

#define STM32_UCPD1_CFG1            (STM32_UCPD1_BASE + STM32_UCPD_CFG1_OFFSET)
#define STM32_UCPD1_CFG2            (STM32_UCPD1_BASE + STM32_UCPD_CFG2_OFFSET)
#define STM32_UCPD1_CFG3            (STM32_UCPD1_BASE + STM32_UCPD_CFG3_OFFSET)
#define STM32_UCPD1_CR              (STM32_UCPD1_BASE + STM32_UCPD_CR_OFFSET)
#define STM32_UCPD1_IMR             (STM32_UCPD1_BASE + STM32_UCPD_IMR_OFFSET)
#define STM32_UCPD1_SR              (STM32_UCPD1_BASE + STM32_UCPD_SR_OFFSET)
#define STM32_UCPD1_ICR             (STM32_UCPD1_BASE + STM32_UCPD_ICR_OFFSET)
#define STM32_UCPD1_TXORDSET        (STM32_UCPD1_BASE + STM32_UCPD_TXORDSET_OFFSET)
#define STM32_UCPD1_TXPAYSZ         (STM32_UCPD1_BASE + STM32_UCPD_TXPAYSZ_OFFSET)
#define STM32_UCPD1_TXDR            (STM32_UCPD1_BASE + STM32_UCPD_TXDR_OFFSET)
#define STM32_UCPD1_RXORDSET        (STM32_UCPD1_BASE + STM32_UCPD_RXORDSET_OFFSET)
#define STM32_UCPD1_RXPAYSZ         (STM32_UCPD1_BASE + STM32_UCPD_RXPAYSZ_OFFSET)
#define STM32_UCPD1_RXDR            (STM32_UCPD1_BASE + STM32_UCPD_RXDR_OFFSET)
#define STM32_UCPD1_RXORDEXT1       (STM32_UCPD1_BASE + STM32_UCPD_RXORDEXT1_OFFSET)
#define STM32_UCPD1_RXORDEXT2       (STM32_UCPD1_BASE + STM32_UCPD_RXORDEXT2_OFFSET)

/* Register Bitfield Definitions ********************************************/

/* Configuration register 1 (writable only with UCPDEN = 0) */

#define UCPD_CFG1_HBITCLKDIV_SHIFT  (0)       /* Bits 0-5: Half-bit clock divider - 1 */
#define UCPD_CFG1_HBITCLKDIV_MASK   (0x3f << UCPD_CFG1_HBITCLKDIV_SHIFT)
#  define UCPD_CFG1_HBITCLKDIV(n)   (((n) << UCPD_CFG1_HBITCLKDIV_SHIFT) & UCPD_CFG1_HBITCLKDIV_MASK)
#define UCPD_CFG1_IFRGAP_SHIFT      (6)       /* Bits 6-10: Inter-frame gap divider - 1 */
#define UCPD_CFG1_IFRGAP_MASK       (0x1f << UCPD_CFG1_IFRGAP_SHIFT)
#  define UCPD_CFG1_IFRGAP(n)       (((n) << UCPD_CFG1_IFRGAP_SHIFT) & UCPD_CFG1_IFRGAP_MASK)
#define UCPD_CFG1_TRANSWIN_SHIFT    (11)      /* Bits 11-15: Transition window - 1 */
#define UCPD_CFG1_TRANSWIN_MASK     (0x1f << UCPD_CFG1_TRANSWIN_SHIFT)
#  define UCPD_CFG1_TRANSWIN(n)     (((n) << UCPD_CFG1_TRANSWIN_SHIFT) & UCPD_CFG1_TRANSWIN_MASK)
#define UCPD_CFG1_PSCUCPDCLK_SHIFT  (17)      /* Bits 17-19: ucpd_clk prescaler */
#define UCPD_CFG1_PSCUCPDCLK_MASK   (0x7 << UCPD_CFG1_PSCUCPDCLK_SHIFT)
#  define UCPD_CFG1_PSCUCPDCLK_DIV1  (0x0 << UCPD_CFG1_PSCUCPDCLK_SHIFT)
#  define UCPD_CFG1_PSCUCPDCLK_DIV2  (0x1 << UCPD_CFG1_PSCUCPDCLK_SHIFT)
#  define UCPD_CFG1_PSCUCPDCLK_DIV4  (0x2 << UCPD_CFG1_PSCUCPDCLK_SHIFT)
#  define UCPD_CFG1_PSCUCPDCLK_DIV8  (0x3 << UCPD_CFG1_PSCUCPDCLK_SHIFT)
#  define UCPD_CFG1_PSCUCPDCLK_DIV16 (0x4 << UCPD_CFG1_PSCUCPDCLK_SHIFT)
#define UCPD_CFG1_RXORDSETEN_SHIFT  (20)      /* Bits 20-28: Rx ordered sets enabled */
#define UCPD_CFG1_RXORDSETEN_MASK   (0x1ff << UCPD_CFG1_RXORDSETEN_SHIFT)
#  define UCPD_CFG1_RXORDSETEN_SOP      (1 << 20) /* SOP */
#  define UCPD_CFG1_RXORDSETEN_SOP1     (1 << 21) /* SOP' */
#  define UCPD_CFG1_RXORDSETEN_SOP2     (1 << 22) /* SOP'' */
#  define UCPD_CFG1_RXORDSETEN_HRST     (1 << 23) /* Hard Reset */
#  define UCPD_CFG1_RXORDSETEN_CRST     (1 << 24) /* Cable Reset */
#  define UCPD_CFG1_RXORDSETEN_SOP1DBG  (1 << 25) /* SOP'_Debug */
#  define UCPD_CFG1_RXORDSETEN_SOP2DBG  (1 << 26) /* SOP''_Debug */
#  define UCPD_CFG1_RXORDSETEN_EXT1     (1 << 27) /* SOP extension 1 */
#  define UCPD_CFG1_RXORDSETEN_EXT2     (1 << 28) /* SOP extension 2 */
#define UCPD_CFG1_TXDMAEN               (1 << 29) /* Bit 29: Tx DMA enable */
#define UCPD_CFG1_RXDMAEN               (1 << 30) /* Bit 30: Rx DMA enable */
#define UCPD_CFG1_UCPDEN                (1 << 31) /* Bit 31: UCPD enable */

/* Configuration register 2 (writable only with UCPDEN = 0) */

#define UCPD_CFG2_RXFILTDIS         (1 << 0)  /* Bit 0: BMC Rx pre-filter disable */
#define UCPD_CFG2_RXFILT2N3         (1 << 1)  /* Bit 1: Pre-filter on 2 samples */
#define UCPD_CFG2_FORCECLK          (1 << 2)  /* Bit 2: Force clock request */
#define UCPD_CFG2_WUPEN             (1 << 3)  /* Bit 3: Wake-up from Stop enable */
#define UCPD_CFG2_RXAFILTEN         (1 << 8)  /* Bit 8: Rx analog filter enable */

/* Configuration register 3 (software trimming) */

#define UCPD_CFG3_TRIMCC1RD_SHIFT   (0)       /* Bits 0-3: Rd trim, CC1 */
#define UCPD_CFG3_TRIMCC1RD_MASK    (0xf << UCPD_CFG3_TRIMCC1RD_SHIFT)
#define UCPD_CFG3_TRIMCC1RP_SHIFT   (9)       /* Bits 9-12: Rp trim, CC1 */
#define UCPD_CFG3_TRIMCC1RP_MASK    (0xf << UCPD_CFG3_TRIMCC1RP_SHIFT)
#define UCPD_CFG3_TRIMCC2RD_SHIFT   (16)      /* Bits 16-19: Rd trim, CC2 */
#define UCPD_CFG3_TRIMCC2RD_MASK    (0xf << UCPD_CFG3_TRIMCC2RD_SHIFT)
#define UCPD_CFG3_TRIMCC2RP_SHIFT   (25)      /* Bits 25-28: Rp trim, CC2 */
#define UCPD_CFG3_TRIMCC2RP_MASK    (0xf << UCPD_CFG3_TRIMCC2RP_SHIFT)

/* Control register (writable only with UCPDEN = 1) */

#define UCPD_CR_TXMODE_SHIFT        (0)       /* Bits 0-1: Type of Tx packet */
#define UCPD_CR_TXMODE_MASK         (0x3 << UCPD_CR_TXMODE_SHIFT)
#  define UCPD_CR_TXMODE_NORMAL     (0x0 << UCPD_CR_TXMODE_SHIFT)
#  define UCPD_CR_TXMODE_CABLERST   (0x1 << UCPD_CR_TXMODE_SHIFT)
#  define UCPD_CR_TXMODE_BIST2      (0x2 << UCPD_CR_TXMODE_SHIFT)
#define UCPD_CR_TXSEND              (1 << 2)  /* Bit 2: Send a message */
#define UCPD_CR_TXHRST              (1 << 3)  /* Bit 3: Send a Hard Reset */
#define UCPD_CR_RXMODE              (1 << 4)  /* Bit 4: BIST test data receive */
#define UCPD_CR_PHYRXEN             (1 << 5)  /* Bit 5: PD receiver enable */
#define UCPD_CR_PHYCCSEL            (1 << 6)  /* Bit 6: PD on CC2 (0: CC1) */
#define UCPD_CR_ANASUBMODE_SHIFT    (7)       /* Bits 7-8: Rp current (source) */
#define UCPD_CR_ANASUBMODE_MASK     (0x3 << UCPD_CR_ANASUBMODE_SHIFT)
#  define UCPD_CR_ANASUBMODE_NONE   (0x0 << UCPD_CR_ANASUBMODE_SHIFT)
#  define UCPD_CR_ANASUBMODE_DEF    (0x1 << UCPD_CR_ANASUBMODE_SHIFT)
#  define UCPD_CR_ANASUBMODE_1A5    (0x2 << UCPD_CR_ANASUBMODE_SHIFT)
#  define UCPD_CR_ANASUBMODE_3A0    (0x3 << UCPD_CR_ANASUBMODE_SHIFT)
#define UCPD_CR_ANAMODE             (1 << 9)  /* Bit 9: Sink (Rd); 0: source (Rp) */
#define UCPD_CR_CCENABLE_SHIFT      (10)      /* Bits 10-11: CC PHYs enabled */
#define UCPD_CR_CCENABLE_MASK       (0x3 << UCPD_CR_CCENABLE_SHIFT)
#  define UCPD_CR_CCENABLE_NONE     (0x0 << UCPD_CR_CCENABLE_SHIFT)
#  define UCPD_CR_CCENABLE_CC1      (0x1 << UCPD_CR_CCENABLE_SHIFT)
#  define UCPD_CR_CCENABLE_CC2      (0x2 << UCPD_CR_CCENABLE_SHIFT)
#  define UCPD_CR_CCENABLE_BOTH     (0x3 << UCPD_CR_CCENABLE_SHIFT)
#define UCPD_CR_FRSRXEN             (1 << 16) /* Bit 16: FRS Rx detection enable */
#define UCPD_CR_FRSTX               (1 << 17) /* Bit 17: FRS Tx signaling */
#define UCPD_CR_RDCH                (1 << 18) /* Bit 18: Rdch condition drive */
#define UCPD_CR_CC1TCDIS            (1 << 20) /* Bit 20: CC1 Type-C detector disable */
#define UCPD_CR_CC2TCDIS            (1 << 21) /* Bit 21: CC2 Type-C detector disable */

/* Interrupt mask register, status register and interrupt clear register */

#define UCPD_INT_TXIS               (1 << 0)  /* Bit 0: Tx data register empty */
#define UCPD_INT_TXMSGDISC          (1 << 1)  /* Bit 1: Tx message discarded */
#define UCPD_INT_TXMSGSENT          (1 << 2)  /* Bit 2: Tx message sent */
#define UCPD_INT_TXMSGABT           (1 << 3)  /* Bit 3: Tx message aborted */
#define UCPD_INT_HRSTDISC           (1 << 4)  /* Bit 4: Hard Reset discarded */
#define UCPD_INT_HRSTSENT           (1 << 5)  /* Bit 5: Hard Reset sent */
#define UCPD_INT_TXUND              (1 << 6)  /* Bit 6: Tx underrun */
#define UCPD_INT_RXNE               (1 << 8)  /* Bit 8: Rx data register not empty */
#define UCPD_INT_RXORDDET           (1 << 9)  /* Bit 9: Rx ordered set detected */
#define UCPD_INT_RXHRSTDET          (1 << 10) /* Bit 10: Rx Hard Reset detected */
#define UCPD_INT_RXOVR              (1 << 11) /* Bit 11: Rx overrun */
#define UCPD_INT_RXMSGEND           (1 << 12) /* Bit 12: Rx message received */
#define UCPD_SR_RXERR               (1 << 13) /* Bit 13: Rx error (SR only) */
#define UCPD_INT_TYPECEVT1          (1 << 14) /* Bit 14: Type-C event on CC1 */
#define UCPD_INT_TYPECEVT2          (1 << 15) /* Bit 15: Type-C event on CC2 */
#define UCPD_SR_VSTATECC1_SHIFT     (16)      /* Bits 16-17: CC1 voltage level */
#define UCPD_SR_VSTATECC1_MASK      (0x3 << UCPD_SR_VSTATECC1_SHIFT)
#define UCPD_SR_VSTATECC2_SHIFT     (18)      /* Bits 18-19: CC2 voltage level */
#define UCPD_SR_VSTATECC2_MASK      (0x3 << UCPD_SR_VSTATECC2_SHIFT)
#define UCPD_INT_FRSEVT             (1 << 20) /* Bit 20: FRS event */

/* TYPEC_VSTATE_CCx values (RM0481 Table 708) */

#define UCPD_VSTATE_SNK_VRA         0         /* Sink: below vRa (open) */
#define UCPD_VSTATE_SNK_VRDUSB      1         /* Sink: vRd-USB */
#define UCPD_VSTATE_SNK_VRD1A5      2         /* Sink: vRd-1.5 */
#define UCPD_VSTATE_SNK_VRD3A0      3         /* Sink: vRd-3.0 */
#define UCPD_VSTATE_SRC_VRA         0         /* Source: Ra */
#define UCPD_VSTATE_SRC_VRD         1         /* Source: Rd */
#define UCPD_VSTATE_SRC_VOPEN       2         /* Source: open */

/* Tx ordered set register: 4 K-codes, 5 bits each, first K-code in the
 * least significant bits.
 */

#define UCPD_KCODE_SYNC1            0x18
#define UCPD_KCODE_SYNC2            0x11
#define UCPD_KCODE_SYNC3            0x06
#define UCPD_KCODE_RST1             0x07
#define UCPD_KCODE_RST2             0x19

#define UCPD_ORDSET(k1, k2, k3, k4) \
  ((k1) | ((k2) << 5) | ((k3) << 10) | ((k4) << 15))

#define UCPD_ORDSET_SOP     UCPD_ORDSET(UCPD_KCODE_SYNC1, UCPD_KCODE_SYNC1, \
                                        UCPD_KCODE_SYNC1, UCPD_KCODE_SYNC2)
#define UCPD_ORDSET_SOP1    UCPD_ORDSET(UCPD_KCODE_SYNC1, UCPD_KCODE_SYNC1, \
                                        UCPD_KCODE_SYNC3, UCPD_KCODE_SYNC3)
#define UCPD_ORDSET_SOP2    UCPD_ORDSET(UCPD_KCODE_SYNC1, UCPD_KCODE_SYNC3, \
                                        UCPD_KCODE_SYNC1, UCPD_KCODE_SYNC3)
#define UCPD_ORDSET_SOP1DBG UCPD_ORDSET(UCPD_KCODE_SYNC1, UCPD_KCODE_RST2, \
                                        UCPD_KCODE_RST2, UCPD_KCODE_SYNC3)
#define UCPD_ORDSET_SOP2DBG UCPD_ORDSET(UCPD_KCODE_SYNC1, UCPD_KCODE_RST2, \
                                        UCPD_KCODE_SYNC3, UCPD_KCODE_SYNC2)

/* Rx ordered set register */

#define UCPD_RXORDSET_SHIFT         (0)       /* Bits 0-2: Ordered set detected */
#define UCPD_RXORDSET_MASK          (0x7 << UCPD_RXORDSET_SHIFT)
#  define UCPD_RXORDSET_SOP         (0x0 << UCPD_RXORDSET_SHIFT)
#  define UCPD_RXORDSET_SOP1        (0x1 << UCPD_RXORDSET_SHIFT)
#  define UCPD_RXORDSET_SOP2        (0x2 << UCPD_RXORDSET_SHIFT)
#  define UCPD_RXORDSET_SOP1DBG     (0x3 << UCPD_RXORDSET_SHIFT)
#  define UCPD_RXORDSET_SOP2DBG     (0x4 << UCPD_RXORDSET_SHIFT)
#  define UCPD_RXORDSET_CABLERST    (0x5 << UCPD_RXORDSET_SHIFT)
#  define UCPD_RXORDSET_EXT1        (0x6 << UCPD_RXORDSET_SHIFT)
#  define UCPD_RXORDSET_EXT2        (0x7 << UCPD_RXORDSET_SHIFT)
#define UCPD_RXORDSET_RXSOP3OF4     (1 << 3)  /* Bit 3: 3 of 4 K-codes valid */
#define UCPD_RXORDSET_KINVALID_SHIFT (4)      /* Bits 4-6: Invalid K-code */
#define UCPD_RXORDSET_KINVALID_MASK (0x7 << UCPD_RXORDSET_KINVALID_SHIFT)

/* Tx/Rx payload size registers */

#define UCPD_PAYSZ_MASK             (0x3ff)   /* Bits 0-9: Payload size in bytes */

/* Software trim data in nonvolatile memory (RM0481 Table 701) */

#define STM32_UCPD_TRIM_3A0RD       0x4002242c /* Rd CC1 3:0, 3A0 CC1 7:4,
                                                * Rd CC2 11:8, 3A0 CC2 15:12 */
#define STM32_UCPD_TRIM_1A5         0x08fff844 /* 1A5 CC1 3:0, 1A5 CC2 19:16 */

#endif /* __ARCH_ARM_SRC_STM32H5_HARDWARE_STM32_UCPD_H */
