/****************************************************************************
 * arch/arm/src/stm32h5/hardware/stm32_i3c.h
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

#ifndef __ARCH_ARM_SRC_STM32H5_HARDWARE_STM32_I3C_H
#define __ARCH_ARM_SRC_STM32H5_HARDWARE_STM32_I3C_H

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>
#include "chip.h"

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/* Register Offsets *********************************************************/

#define STM32_I3C_CR_OFFSET        0x0000  /* Control register */
#define STM32_I3C_CFGR_OFFSET      0x0004  /* Configuration register */
#define STM32_I3C_RDR_OFFSET       0x0010  /* Receive data byte register */
#define STM32_I3C_RDWR_OFFSET      0x0014  /* Receive data word register */
#define STM32_I3C_TDR_OFFSET       0x0018  /* Transmit data byte register */
#define STM32_I3C_TDWR_OFFSET      0x001c  /* Transmit data word register */
#define STM32_I3C_IBIDR_OFFSET     0x0020  /* IBI payload data register */
#define STM32_I3C_TGTTDR_OFFSET    0x0024  /* Target transmit register */
#define STM32_I3C_SR_OFFSET        0x0030  /* Status register */
#define STM32_I3C_SER_OFFSET       0x0034  /* Status error register */
#define STM32_I3C_RMR_OFFSET       0x0040  /* Received message register */
#define STM32_I3C_EVR_OFFSET       0x0050  /* Event register */
#define STM32_I3C_IER_OFFSET       0x0054  /* Interrupt enable register */
#define STM32_I3C_CEVR_OFFSET      0x0058  /* Clear event register */
#define STM32_I3C_DEVR0_OFFSET     0x0060  /* Own device characteristics */
#define STM32_I3C_MAXRLR_OFFSET    0x0090  /* Maximum read length */
#define STM32_I3C_MAXWLR_OFFSET    0x0094  /* Maximum write length */
#define STM32_I3C_TIMINGR0_OFFSET  0x00a0  /* Timing register 0 */
#define STM32_I3C_TIMINGR1_OFFSET  0x00a4  /* Timing register 1 */
#define STM32_I3C_TIMINGR2_OFFSET  0x00a8  /* Timing register 2 */
#define STM32_I3C_BCR_OFFSET       0x00c0  /* Bus characteristics */
#define STM32_I3C_DCR_OFFSET       0x00c4  /* Device characteristics */
#define STM32_I3C_GETCAPR_OFFSET   0x00c8  /* GETCAPS capabilities */
#define STM32_I3C_CRCAPR_OFFSET    0x00cc  /* Controller capabilities */
#define STM32_I3C_GETMXDSR_OFFSET  0x00d0  /* GETMXDS max data speed */
#define STM32_I3C_EPIDR_OFFSET     0x00d4  /* Extended provisioned ID */

/* Target n characteristics, n = 1..4 */

#define STM32_I3C_DEVR_OFFSET(n)   (0x0060 + ((n) << 2))

/* Register Addresses *******************************************************/

#define STM32_I3C1_CR              (STM32_I3C1_BASE + STM32_I3C_CR_OFFSET)
#define STM32_I3C1_CFGR            (STM32_I3C1_BASE + STM32_I3C_CFGR_OFFSET)
#define STM32_I3C1_RDR             (STM32_I3C1_BASE + STM32_I3C_RDR_OFFSET)
#define STM32_I3C1_TDR             (STM32_I3C1_BASE + STM32_I3C_TDR_OFFSET)
#define STM32_I3C1_SR              (STM32_I3C1_BASE + STM32_I3C_SR_OFFSET)
#define STM32_I3C1_SER             (STM32_I3C1_BASE + STM32_I3C_SER_OFFSET)
#define STM32_I3C1_EVR             (STM32_I3C1_BASE + STM32_I3C_EVR_OFFSET)
#define STM32_I3C1_IER             (STM32_I3C1_BASE + STM32_I3C_IER_OFFSET)
#define STM32_I3C1_CEVR            (STM32_I3C1_BASE + STM32_I3C_CEVR_OFFSET)
#define STM32_I3C1_DEVR0           (STM32_I3C1_BASE + STM32_I3C_DEVR0_OFFSET)
#define STM32_I3C1_TIMINGR0        (STM32_I3C1_BASE + STM32_I3C_TIMINGR0_OFFSET)
#define STM32_I3C1_TIMINGR1        (STM32_I3C1_BASE + STM32_I3C_TIMINGR1_OFFSET)
#define STM32_I3C1_TIMINGR2        (STM32_I3C1_BASE + STM32_I3C_TIMINGR2_OFFSET)

#define STM32_I3C2_CR              (STM32_I3C2_BASE + STM32_I3C_CR_OFFSET)
#define STM32_I3C2_CFGR            (STM32_I3C2_BASE + STM32_I3C_CFGR_OFFSET)
#define STM32_I3C2_RDR             (STM32_I3C2_BASE + STM32_I3C_RDR_OFFSET)
#define STM32_I3C2_TDR             (STM32_I3C2_BASE + STM32_I3C_TDR_OFFSET)
#define STM32_I3C2_SR              (STM32_I3C2_BASE + STM32_I3C_SR_OFFSET)
#define STM32_I3C2_SER             (STM32_I3C2_BASE + STM32_I3C_SER_OFFSET)
#define STM32_I3C2_EVR             (STM32_I3C2_BASE + STM32_I3C_EVR_OFFSET)
#define STM32_I3C2_IER             (STM32_I3C2_BASE + STM32_I3C_IER_OFFSET)
#define STM32_I3C2_CEVR            (STM32_I3C2_BASE + STM32_I3C_CEVR_OFFSET)
#define STM32_I3C2_DEVR0           (STM32_I3C2_BASE + STM32_I3C_DEVR0_OFFSET)
#define STM32_I3C2_TIMINGR0        (STM32_I3C2_BASE + STM32_I3C_TIMINGR0_OFFSET)
#define STM32_I3C2_TIMINGR1        (STM32_I3C2_BASE + STM32_I3C_TIMINGR1_OFFSET)
#define STM32_I3C2_TIMINGR2        (STM32_I3C2_BASE + STM32_I3C_TIMINGR2_OFFSET)

/* Register Bitfield Definitions ********************************************/

/* Control register (controller mode) */

#define I3C_CR_DCNT_SHIFT          (0)       /* Bits 0-15: Data byte count */
#define I3C_CR_DCNT_MASK           (0xffff << I3C_CR_DCNT_SHIFT)
#  define I3C_CR_DCNT(n)           ((uint32_t)(n) << I3C_CR_DCNT_SHIFT)
#define I3C_CR_RNW                 (1 << 16) /* Bit 16: Read / not write */
#define I3C_CR_CCC_SHIFT           (16)      /* Bits 16-23: CCC code */
#define I3C_CR_CCC_MASK            (0xff << I3C_CR_CCC_SHIFT)
#  define I3C_CR_CCC(n)            ((uint32_t)(n) << I3C_CR_CCC_SHIFT)
#define I3C_CR_ADD_SHIFT           (17)      /* Bits 17-23: Target address */
#define I3C_CR_ADD_MASK            (0x7f << I3C_CR_ADD_SHIFT)
#  define I3C_CR_ADD(n)            ((uint32_t)(n) << I3C_CR_ADD_SHIFT)
#define I3C_CR_MTYPE_SHIFT         (27)      /* Bits 27-30: Message type */
#define I3C_CR_MTYPE_MASK          (0xf << I3C_CR_MTYPE_SHIFT)
#  define I3C_CR_MTYPE_RELEASE     (0 << I3C_CR_MTYPE_SHIFT) /* SCL stop */
#  define I3C_CR_MTYPE_HEADER      (1 << I3C_CR_MTYPE_SHIFT) /* Header only */
#  define I3C_CR_MTYPE_PRIVATE     (2 << I3C_CR_MTYPE_SHIFT) /* I3C private */
#  define I3C_CR_MTYPE_DIRECT      (3 << I3C_CR_MTYPE_SHIFT) /* Direct CCC */
#  define I3C_CR_MTYPE_LEGACY_I2C  (4 << I3C_CR_MTYPE_SHIFT) /* Legacy I2C */
#  define I3C_CR_MTYPE_CCC         (6 << I3C_CR_MTYPE_SHIFT) /* CCC command */

#define I3C_CR_MEND                (1 << 31) /* Bit 31: Last message (stop) */

/* Configuration register */

#define I3C_CFGR_EN                (1 << 0)  /* Bit 0: Peripheral enable */
#define I3C_CFGR_CRINIT            (1 << 1)  /* Bit 1: Controller mode */
#define I3C_CFGR_NOARBH            (1 << 2)  /* Bit 2: No arbitrable header */
#define I3C_CFGR_RSTPTRN           (1 << 3)  /* Bit 3: HDR reset pattern */
#define I3C_CFGR_EXITPTRN          (1 << 4)  /* Bit 4: HDR exit pattern */
#define I3C_CFGR_HKSDAEN           (1 << 5)  /* Bit 5: SDA high keeper */
#define I3C_CFGR_HJACK             (1 << 7)  /* Bit 7: Hot-join ACK */
#define I3C_CFGR_RXDMAEN           (1 << 8)  /* Bit 8: RX-FIFO DMA */
#define I3C_CFGR_RXFLUSH           (1 << 9)  /* Bit 9: RX-FIFO flush */
#define I3C_CFGR_RXTHRES           (1 << 10) /* Bit 10: RX-FIFO word threshold */
#define I3C_CFGR_TXDMAEN           (1 << 12) /* Bit 12: TX-FIFO DMA */
#define I3C_CFGR_TXFLUSH           (1 << 13) /* Bit 13: TX-FIFO flush */
#define I3C_CFGR_TXTHRES           (1 << 14) /* Bit 14: TX-FIFO word threshold */
#define I3C_CFGR_SDMAEN            (1 << 16) /* Bit 16: S-FIFO DMA */
#define I3C_CFGR_SFLUSH            (1 << 17) /* Bit 17: S-FIFO flush */
#define I3C_CFGR_SMODE             (1 << 18) /* Bit 18: S-FIFO enable */
#define I3C_CFGR_TMODE             (1 << 19) /* Bit 19: Control FIFO enable */
#define I3C_CFGR_CDMAEN            (1 << 20) /* Bit 20: C-FIFO DMA */
#define I3C_CFGR_CFLUSH            (1 << 21) /* Bit 21: C-FIFO flush */
#define I3C_CFGR_TSFSET            (1 << 30) /* Bit 30: Frame start */

/* Status register */

#define I3C_SR_XDCNT_SHIFT         (0)       /* Bits 0-15: Transferred count */
#define I3C_SR_XDCNT_MASK          (0xffff << I3C_SR_XDCNT_SHIFT)
#define I3C_SR_ABT                 (1 << 17) /* Bit 17: Read aborted by target */
#define I3C_SR_DIR                 (1 << 18) /* Bit 18: Message direction */
#define I3C_SR_MID_SHIFT           (24)      /* Bits 24-31: Message ID */
#define I3C_SR_MID_MASK            (0xff << I3C_SR_MID_SHIFT)

/* Status error register */

#define I3C_SER_CODERR_SHIFT       (0)       /* Bits 0-3: Protocol error code */
#define I3C_SER_CODERR_MASK        (0xf << I3C_SER_CODERR_SHIFT)
#  define I3C_SER_CODERR_CE0       (0 << I3C_SER_CODERR_SHIFT)
#  define I3C_SER_CODERR_CE1       (1 << I3C_SER_CODERR_SHIFT)
#  define I3C_SER_CODERR_CE2       (2 << I3C_SER_CODERR_SHIFT)
#  define I3C_SER_CODERR_CE3       (3 << I3C_SER_CODERR_SHIFT)
#define I3C_SER_PERR               (1 << 4)  /* Bit 4: Protocol error */
#define I3C_SER_STALL              (1 << 5)  /* Bit 5: SCL stall error */
#define I3C_SER_DOVR               (1 << 6)  /* Bit 6: RX/TX-FIFO over/underrun */
#define I3C_SER_COVR               (1 << 7)  /* Bit 7: C-FIFO under/S-FIFO overrun */
#define I3C_SER_ANACK              (1 << 8)  /* Bit 8: Address NACK */
#define I3C_SER_DNACK              (1 << 9)  /* Bit 9: Data NACK */
#define I3C_SER_DERR               (1 << 10) /* Bit 10: Data error (hand-off) */

/* Received message register */

#define I3C_RMR_IBIRDCNT_SHIFT     (0)       /* Bits 0-2: IBI data count */
#define I3C_RMR_IBIRDCNT_MASK      (7 << I3C_RMR_IBIRDCNT_SHIFT)
#define I3C_RMR_RCODE_SHIFT        (8)       /* Bits 8-15: Received CCC code */
#define I3C_RMR_RCODE_MASK         (0xff << I3C_RMR_RCODE_SHIFT)
#define I3C_RMR_RADD_SHIFT         (17)      /* Bits 17-23: Received address */
#define I3C_RMR_RADD_MASK          (0x7f << I3C_RMR_RADD_SHIFT)

/* Event register, interrupt enable register and clear event register */

#define I3C_EVR_CFEF               (1 << 0)  /* Bit 0: C-FIFO empty */
#define I3C_EVR_TXFEF              (1 << 1)  /* Bit 1: TX-FIFO empty */
#define I3C_EVR_CFNFF              (1 << 2)  /* Bit 2: C-FIFO not full */
#define I3C_EVR_SFNEF              (1 << 3)  /* Bit 3: S-FIFO not empty */
#define I3C_EVR_TXFNFF             (1 << 4)  /* Bit 4: TX-FIFO not full */
#define I3C_EVR_RXFNEF             (1 << 5)  /* Bit 5: RX-FIFO not empty */
#define I3C_EVR_TXLASTF            (1 << 6)  /* Bit 6: Last TX byte */
#define I3C_EVR_RXLASTF            (1 << 7)  /* Bit 7: Last RX byte */
#define I3C_EVR_FCF                (1 << 9)  /* Bit 9: Frame complete */
#define I3C_EVR_RXTGTENDF          (1 << 10) /* Bit 10: Target ended read */
#define I3C_EVR_ERRF               (1 << 11) /* Bit 11: Error */
#define I3C_EVR_IBIF               (1 << 15) /* Bit 15: IBI received */
#define I3C_EVR_IBIENDF            (1 << 16) /* Bit 16: IBI end */
#define I3C_EVR_CRF                (1 << 17) /* Bit 17: Controller-role request */
#define I3C_EVR_CRUPDF             (1 << 18) /* Bit 18: Controller-role update */
#define I3C_EVR_HJF                (1 << 19) /* Bit 19: Hot-join request */
#define I3C_EVR_WKPF               (1 << 21) /* Bit 21: Wakeup */
#define I3C_EVR_GETF               (1 << 22) /* Bit 22: GETxxx CCC */
#define I3C_EVR_STAF               (1 << 23) /* Bit 23: GETSTATUS CCC */
#define I3C_EVR_DAUPDF             (1 << 24) /* Bit 24: Dynamic address update */
#define I3C_EVR_MWLUPDF            (1 << 25) /* Bit 25: Max write length update */
#define I3C_EVR_MRLUPDF            (1 << 26) /* Bit 26: Max read length update */
#define I3C_EVR_RSTF               (1 << 27) /* Bit 27: Reset pattern */
#define I3C_EVR_ASUPDF             (1 << 28) /* Bit 28: Activity state update */
#define I3C_EVR_INTUPDF            (1 << 29) /* Bit 29: Interrupt update */
#define I3C_EVR_DEFF               (1 << 30) /* Bit 30: DEFTGTS CCC */
#define I3C_EVR_GRPF               (1 << 31) /* Bit 31: DEFGRPA CCC */

#define I3C_IER_CFNFIE             I3C_EVR_CFNFF
#define I3C_IER_SFNEIE             I3C_EVR_SFNEF
#define I3C_IER_TXFNFIE            I3C_EVR_TXFNFF
#define I3C_IER_RXFNEIE            I3C_EVR_RXFNEF
#define I3C_IER_FCIE               I3C_EVR_FCF
#define I3C_IER_RXTGTENDIE         I3C_EVR_RXTGTENDF
#define I3C_IER_ERRIE              I3C_EVR_ERRF
#define I3C_IER_IBIIE              I3C_EVR_IBIF
#define I3C_IER_IBIENDIE           I3C_EVR_IBIENDF
#define I3C_IER_CRIE               I3C_EVR_CRF
#define I3C_IER_HJIE               I3C_EVR_HJF

#define I3C_CEVR_CFCF              I3C_EVR_FCF
#define I3C_CEVR_CRXTGTENDF        I3C_EVR_RXTGTENDF
#define I3C_CEVR_CERRF             I3C_EVR_ERRF
#define I3C_CEVR_CIBIF             I3C_EVR_IBIF
#define I3C_CEVR_CIBIENDF          I3C_EVR_IBIENDF
#define I3C_CEVR_CCRF              I3C_EVR_CRF
#define I3C_CEVR_CHJF              I3C_EVR_HJF
#define I3C_CEVR_ALL               (0xffef8e00) /* All clearable flags */

/* Own device characteristics register 0 */

#define I3C_DEVR0_DAVAL            (1 << 0)  /* Bit 0: Dynamic address valid */
#define I3C_DEVR0_DA_SHIFT         (1)       /* Bits 1-7: Own dynamic address */
#define I3C_DEVR0_DA_MASK          (0x7f << I3C_DEVR0_DA_SHIFT)
#  define I3C_DEVR0_DA(n)          ((uint32_t)(n) << I3C_DEVR0_DA_SHIFT)
#define I3C_DEVR0_IBIEN            (1 << 16) /* Bit 16: IBI request enable */
#define I3C_DEVR0_CREN             (1 << 17) /* Bit 17: Controller-role enable */
#define I3C_DEVR0_HJEN             (1 << 19) /* Bit 19: Hot-join enable */

/* Target n characteristics registers (n = 1..4) */

#define I3C_DEVR_DA_SHIFT          (1)       /* Bits 1-7: Target address */
#define I3C_DEVR_DA_MASK           (0x7f << I3C_DEVR_DA_SHIFT)
#define I3C_DEVR_IBIACK            (1 << 16) /* Bit 16: ACK IBI */
#define I3C_DEVR_CRACK             (1 << 17) /* Bit 17: ACK controller role */
#define I3C_DEVR_IBIDEN            (1 << 18) /* Bit 18: IBI data enable */
#define I3C_DEVR_SUSP              (1 << 19) /* Bit 19: Suspended */
#define I3C_DEVR_DIS               (1 << 31) /* Bit 31: Write disable */

/* Timing register 0 */

#define I3C_TIMINGR0_SCLL_PP_SHIFT  (0)      /* Bits 0-7: SCL low, push-pull */
#define I3C_TIMINGR0_SCLL_PP_MASK   (0xff << I3C_TIMINGR0_SCLL_PP_SHIFT)
#  define I3C_TIMINGR0_SCLL_PP(n)   ((uint32_t)(n) << I3C_TIMINGR0_SCLL_PP_SHIFT)
#define I3C_TIMINGR0_SCLH_I3C_SHIFT (8)      /* Bits 8-15: SCL high, I3C */
#define I3C_TIMINGR0_SCLH_I3C_MASK  (0xff << I3C_TIMINGR0_SCLH_I3C_SHIFT)
#  define I3C_TIMINGR0_SCLH_I3C(n)  ((uint32_t)(n) << I3C_TIMINGR0_SCLH_I3C_SHIFT)
#define I3C_TIMINGR0_SCLL_OD_SHIFT  (16)     /* Bits 16-23: SCL low, open-drain */
#define I3C_TIMINGR0_SCLL_OD_MASK   (0xff << I3C_TIMINGR0_SCLL_OD_SHIFT)
#  define I3C_TIMINGR0_SCLL_OD(n)   ((uint32_t)(n) << I3C_TIMINGR0_SCLL_OD_SHIFT)
#define I3C_TIMINGR0_SCLH_I2C_SHIFT (24)     /* Bits 24-31: SCL high, I2C */
#define I3C_TIMINGR0_SCLH_I2C_MASK  (0xff << I3C_TIMINGR0_SCLH_I2C_SHIFT)
#  define I3C_TIMINGR0_SCLH_I2C(n)  ((uint32_t)(n) << I3C_TIMINGR0_SCLH_I2C_SHIFT)

/* Timing register 1 */

#define I3C_TIMINGR1_AVAL_SHIFT     (0)      /* Bits 0-7: 1 us reference */
#define I3C_TIMINGR1_AVAL_MASK      (0xff << I3C_TIMINGR1_AVAL_SHIFT)
#  define I3C_TIMINGR1_AVAL(n)      ((uint32_t)(n) << I3C_TIMINGR1_AVAL_SHIFT)
#define I3C_TIMINGR1_ASNCR_SHIFT    (8)      /* Bits 8-9: Activity state */
#define I3C_TIMINGR1_ASNCR_MASK     (3 << I3C_TIMINGR1_ASNCR_SHIFT)
#define I3C_TIMINGR1_FREE_SHIFT     (16)     /* Bits 16-22: Bus free time */
#define I3C_TIMINGR1_FREE_MASK      (0x7f << I3C_TIMINGR1_FREE_SHIFT)
#  define I3C_TIMINGR1_FREE(n)      ((uint32_t)(n) << I3C_TIMINGR1_FREE_SHIFT)
#define I3C_TIMINGR1_SDA_HD         (1 << 28) /* Bit 28: SDA hold 1.5 cycles */

/* Timing register 2 */

#define I3C_TIMINGR2_STALLT         (1 << 0) /* Bit 0: Stall on T bit */
#define I3C_TIMINGR2_STALLD         (1 << 1) /* Bit 1: Stall on PAR bit */
#define I3C_TIMINGR2_STALLC         (1 << 2) /* Bit 2: Stall on CCC PAR bit */
#define I3C_TIMINGR2_STALLA         (1 << 3) /* Bit 3: Stall on ACK bit */
#define I3C_TIMINGR2_STALL_SHIFT    (8)      /* Bits 8-15: Stall duration */
#define I3C_TIMINGR2_STALL_MASK     (0xff << I3C_TIMINGR2_STALL_SHIFT)

/* Bus and device characteristics registers */

#define I3C_BCR_MASK                (0x7f)   /* Bits 0-6: BCR0..BCR6 */
#define I3C_DCR_MASK                (0xff)   /* Bits 0-7: DCR */

#endif /* __ARCH_ARM_SRC_STM32H5_HARDWARE_STM32_I3C_H */
