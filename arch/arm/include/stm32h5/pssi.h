/****************************************************************************
 * arch/arm/include/stm32h5/pssi.h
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

/* ioctl commands of the PSSI character driver (/dev/pssiN), included by
 * applications as <arch/chip/pssi.h>.
 *
 * read() receives and write() transmits the given number of bytes on the
 * clock (PDCK) of the external master.  The buffer must be word aligned
 * and its size a multiple of four bytes.  write() returns when the last
 * word is in the FIFO of the PSSI; the master clocks it out after that.
 *
 * The commands take their argument by value and apply to the next
 * transfer.
 */

#ifndef __ARCH_ARM_INCLUDE_STM32H5_PSSI_H
#define __ARCH_ARM_INCLUDE_STM32H5_PSSI_H

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/fs/ioctl.h>

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/* Character driver commands, above the generic DIOC_* ones */

#define _PSSIIOC(nr)         _DIOC(0x0080 + (nr))

/* Number of data lines: 8 (the default) or 16 */

#define PSSIIOC_SETWIDTH     _PSSIIOC(0)

/* Data enable (DE) and ready (RDY) signals: PSSI_SIGNAL_* (default
 * PSSI_SIGNAL_DISABLED).  DE is an input when receiving and an output when
 * transmitting; RDY is the other way round.
 */

#define PSSIIOC_SETDE        _PSSIIOC(1)
#define PSSIIOC_SETRDY       _PSSIIOC(2)

/* Edge of PDCK on which the data are sampled: PSSI_EDGE_* (default
 * PSSI_EDGE_RISING).  When transmitting, the PSSI changes the data on the
 * other edge.
 */

#define PSSIIOC_SETEDGE      _PSSIIOC(3)

/* Timeout of each read() or write(), in milliseconds; zero waits forever */

#define PSSIIOC_SETTIMEOUT   _PSSIIOC(4)

/* Arguments of PSSIIOC_SETDE and PSSIIOC_SETRDY */

#define PSSI_SIGNAL_DISABLED    0
#define PSSI_SIGNAL_ACTIVE_LOW  1
#define PSSI_SIGNAL_ACTIVE_HIGH 2

/* Arguments of PSSIIOC_SETEDGE */

#define PSSI_EDGE_FALLING       0
#define PSSI_EDGE_RISING        1

#endif /* __ARCH_ARM_INCLUDE_STM32H5_PSSI_H */
