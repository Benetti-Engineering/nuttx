/****************************************************************************
 * arch/arm/src/stm32h5/hardware/stm32_vrefbuf.h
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

#ifndef __ARCH_ARM_SRC_STM32H5_HARDWARE_STM32_VREFBUF_H
#define __ARCH_ARM_SRC_STM32H5_HARDWARE_STM32_VREFBUF_H

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>
#include "chip.h"

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/* Register Offsets *********************************************************/

#define STM32_VREFBUF_CSR_OFFSET  0x0000  /* Control and status register */
#define STM32_VREFBUF_CCR_OFFSET  0x0004  /* Calibration control register */

/* Register Addresses *******************************************************/

#define STM32_VREFBUF_CSR         (STM32_VREFBUF_BASE + STM32_VREFBUF_CSR_OFFSET)
#define STM32_VREFBUF_CCR         (STM32_VREFBUF_BASE + STM32_VREFBUF_CCR_OFFSET)

/* Register Bitfield Definitions ********************************************/

/* VREFBUF control and status register */

#define VREFBUF_CSR_ENVR          (1 << 0)  /* Bit 0: Buffer enable */
#define VREFBUF_CSR_HIZ           (1 << 1)  /* Bit 1: VREF+ high impedance */
#define VREFBUF_CSR_VRR           (1 << 3)  /* Bit 3: Buffer ready */
#define VREFBUF_CSR_VRS_SHIFT     (4)       /* Bits 4-6: Voltage scale */
#define VREFBUF_CSR_VRS_MASK      (7 << VREFBUF_CSR_VRS_SHIFT)
#  define VREFBUF_CSR_VRS_2V5     (0 << VREFBUF_CSR_VRS_SHIFT) /* 2.5 V */
#  define VREFBUF_CSR_VRS_2V048   (1 << VREFBUF_CSR_VRS_SHIFT) /* 2.048 V */
#  define VREFBUF_CSR_VRS_1V8     (2 << VREFBUF_CSR_VRS_SHIFT) /* 1.8 V */

/* VREFBUF calibration control register */

#define VREFBUF_CCR_TRIM_SHIFT    (0)       /* Bits 0-5: Trimming code */
#define VREFBUF_CCR_TRIM_MASK     (0x3f << VREFBUF_CCR_TRIM_SHIFT)

#endif /* __ARCH_ARM_SRC_STM32H5_HARDWARE_STM32_VREFBUF_H */
