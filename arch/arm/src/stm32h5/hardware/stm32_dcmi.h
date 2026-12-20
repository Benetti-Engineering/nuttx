/****************************************************************************
 * arch/arm/src/stm32h5/hardware/stm32_dcmi.h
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

#ifndef __ARCH_ARM_SRC_STM32H5_HARDWARE_STM32_DCMI_H
#define __ARCH_ARM_SRC_STM32H5_HARDWARE_STM32_DCMI_H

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

#define STM32_DCMI_CR_OFFSET       0x0000  /* Control register */
#define STM32_DCMI_SR_OFFSET       0x0004  /* Status register */
#define STM32_DCMI_RIS_OFFSET      0x0008  /* Raw interrupt status register */
#define STM32_DCMI_IER_OFFSET      0x000c  /* Interrupt enable register */
#define STM32_DCMI_MIS_OFFSET      0x0010  /* Masked interrupt status register */
#define STM32_DCMI_ICR_OFFSET      0x0014  /* Interrupt clear register */
#define STM32_DCMI_ESCR_OFFSET     0x0018  /* Embedded synchronization code */
#define STM32_DCMI_ESUR_OFFSET     0x001c  /* Embedded synchronization unmask */
#define STM32_DCMI_CWSTRT_OFFSET   0x0020  /* Crop window start */
#define STM32_DCMI_CWSIZE_OFFSET   0x0024  /* Crop window size */
#define STM32_DCMI_DR_OFFSET       0x0028  /* Data register */

/* Register Addresses *******************************************************/

#define STM32_DCMI_CR              (STM32_DCMI_BASE + STM32_DCMI_CR_OFFSET)
#define STM32_DCMI_SR              (STM32_DCMI_BASE + STM32_DCMI_SR_OFFSET)
#define STM32_DCMI_RIS             (STM32_DCMI_BASE + STM32_DCMI_RIS_OFFSET)
#define STM32_DCMI_IER             (STM32_DCMI_BASE + STM32_DCMI_IER_OFFSET)
#define STM32_DCMI_MIS             (STM32_DCMI_BASE + STM32_DCMI_MIS_OFFSET)
#define STM32_DCMI_ICR             (STM32_DCMI_BASE + STM32_DCMI_ICR_OFFSET)
#define STM32_DCMI_ESCR            (STM32_DCMI_BASE + STM32_DCMI_ESCR_OFFSET)
#define STM32_DCMI_ESUR            (STM32_DCMI_BASE + STM32_DCMI_ESUR_OFFSET)
#define STM32_DCMI_CWSTRT          (STM32_DCMI_BASE + STM32_DCMI_CWSTRT_OFFSET)
#define STM32_DCMI_CWSIZE          (STM32_DCMI_BASE + STM32_DCMI_CWSIZE_OFFSET)
#define STM32_DCMI_DR              (STM32_DCMI_BASE + STM32_DCMI_DR_OFFSET)

/* Register Bitfield Definitions ********************************************/

/* Control register */

#define DCMI_CR_CAPTURE            (1 << 0)  /* Bit 0: Capture enable */
#define DCMI_CR_CM                 (1 << 1)  /* Bit 1: Snapshot mode */
#define DCMI_CR_CROP               (1 << 2)  /* Bit 2: Crop feature */
#define DCMI_CR_JPEG               (1 << 3)  /* Bit 3: JPEG format */
#define DCMI_CR_ESS                (1 << 4)  /* Bit 4: Embedded sync select */
#define DCMI_CR_PCKPOL             (1 << 5)  /* Bit 5: Capture on PIXCLK rising edge */
#define DCMI_CR_HSPOL              (1 << 6)  /* Bit 6: HSYNC high in blanking */
#define DCMI_CR_VSPOL              (1 << 7)  /* Bit 7: VSYNC high in blanking */
#define DCMI_CR_FCRC_SHIFT         (8)       /* Bits 8-9: Frames captured */
#define DCMI_CR_FCRC_MASK          (3 << DCMI_CR_FCRC_SHIFT)
#  define DCMI_CR_FCRC_ALL         (0 << DCMI_CR_FCRC_SHIFT)
#  define DCMI_CR_FCRC_HALF        (1 << DCMI_CR_FCRC_SHIFT)
#  define DCMI_CR_FCRC_QUARTER     (2 << DCMI_CR_FCRC_SHIFT)
#define DCMI_CR_EDM_SHIFT          (10)      /* Bits 10-11: Data width */
#define DCMI_CR_EDM_MASK           (3 << DCMI_CR_EDM_SHIFT)
#  define DCMI_CR_EDM_8BIT         (0 << DCMI_CR_EDM_SHIFT)
#  define DCMI_CR_EDM_10BIT        (1 << DCMI_CR_EDM_SHIFT)
#  define DCMI_CR_EDM_12BIT        (2 << DCMI_CR_EDM_SHIFT)
#  define DCMI_CR_EDM_14BIT        (3 << DCMI_CR_EDM_SHIFT)
#define DCMI_CR_ENABLE             (1 << 14) /* Bit 14: DCMI enable */
#define DCMI_CR_BSM_SHIFT          (16)      /* Bits 16-17: Byte select mode */
#define DCMI_CR_BSM_MASK           (3 << DCMI_CR_BSM_SHIFT)
#  define DCMI_CR_BSM_ALL          (0 << DCMI_CR_BSM_SHIFT)
#  define DCMI_CR_BSM_HALF         (1 << DCMI_CR_BSM_SHIFT)
#  define DCMI_CR_BSM_QUARTER      (2 << DCMI_CR_BSM_SHIFT)
#  define DCMI_CR_BSM_TWOOFFOUR    (3 << DCMI_CR_BSM_SHIFT)
#define DCMI_CR_OEBS               (1 << 18) /* Bit 18: Odd/even byte */
#define DCMI_CR_LSM                (1 << 19) /* Bit 19: 1 line in 2 */
#define DCMI_CR_OELS               (1 << 20) /* Bit 20: Odd/even line */

/* Status register */

#define DCMI_SR_HSYNC              (1 << 0)  /* Bit 0: HSYNC in blanking */
#define DCMI_SR_VSYNC              (1 << 1)  /* Bit 1: VSYNC in blanking */
#define DCMI_SR_FNE                (1 << 2)  /* Bit 2: FIFO not empty */

/* Raw, enable, masked and clear interrupt registers */

#define DCMI_INT_FRAME             (1 << 0)  /* Bit 0: Capture complete */
#define DCMI_INT_OVR               (1 << 1)  /* Bit 1: Overrun */
#define DCMI_INT_ERR               (1 << 2)  /* Bit 2: Embedded sync error */
#define DCMI_INT_VSYNC             (1 << 3)  /* Bit 3: VSYNC enters blanking */
#define DCMI_INT_LINE              (1 << 4)  /* Bit 4: End of line */
#define DCMI_INT_ALL               (0x1f)

/* Embedded synchronization code and unmask registers */

#define DCMI_ESCR_FSC_SHIFT        (0)       /* Bits 0-7: Frame start code */
#define DCMI_ESCR_FSC_MASK         (0xff << DCMI_ESCR_FSC_SHIFT)
#define DCMI_ESCR_LSC_SHIFT        (8)       /* Bits 8-15: Line start code */
#define DCMI_ESCR_LSC_MASK         (0xff << DCMI_ESCR_LSC_SHIFT)
#define DCMI_ESCR_LEC_SHIFT        (16)      /* Bits 16-23: Line end code */
#define DCMI_ESCR_LEC_MASK         (0xff << DCMI_ESCR_LEC_SHIFT)
#define DCMI_ESCR_FEC_SHIFT        (24)      /* Bits 24-31: Frame end code */
#define DCMI_ESCR_FEC_MASK         (0xff << DCMI_ESCR_FEC_SHIFT)

#define DCMI_ESUR_FSU_SHIFT        (0)       /* Bits 0-7: Frame start unmask */
#define DCMI_ESUR_FSU_MASK         (0xff << DCMI_ESUR_FSU_SHIFT)
#define DCMI_ESUR_LSU_SHIFT        (8)       /* Bits 8-15: Line start unmask */
#define DCMI_ESUR_LSU_MASK         (0xff << DCMI_ESUR_LSU_SHIFT)
#define DCMI_ESUR_LEU_SHIFT        (16)      /* Bits 16-23: Line end unmask */
#define DCMI_ESUR_LEU_MASK         (0xff << DCMI_ESUR_LEU_SHIFT)
#define DCMI_ESUR_FEU_SHIFT        (24)      /* Bits 24-31: Frame end unmask */
#define DCMI_ESUR_FEU_MASK         (0xff << DCMI_ESUR_FEU_SHIFT)

/* Crop window start and size registers */

#define DCMI_CWSTRT_HOFFCNT_SHIFT  (0)       /* Bits 0-13: Pixel clocks to skip */
#define DCMI_CWSTRT_HOFFCNT_MASK   (0x3fff << DCMI_CWSTRT_HOFFCNT_SHIFT)
#define DCMI_CWSTRT_VST_SHIFT      (16)      /* Bits 16-28: Lines to skip */
#define DCMI_CWSTRT_VST_MASK       (0x1fff << DCMI_CWSTRT_VST_SHIFT)

#define DCMI_CWSIZE_CAPCNT_SHIFT   (0)       /* Bits 0-13: Pixel clocks - 1 */
#define DCMI_CWSIZE_CAPCNT_MASK    (0x3fff << DCMI_CWSIZE_CAPCNT_SHIFT)
#define DCMI_CWSIZE_VLINE_SHIFT    (16)      /* Bits 16-29: Lines - 1 */
#define DCMI_CWSIZE_VLINE_MASK     (0x3fff << DCMI_CWSIZE_VLINE_SHIFT)

#endif /* __ARCH_ARM_SRC_STM32H5_HARDWARE_STM32_DCMI_H */
