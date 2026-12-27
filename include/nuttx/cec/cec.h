/****************************************************************************
 * include/nuttx/cec/cec.h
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

#ifndef __INCLUDE_NUTTX_CEC_CEC_H
#define __INCLUDE_NUTTX_CEC_CEC_H

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>
#include <nuttx/fs/ioctl.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/* HDMI-CEC character driver.
 *
 * A CEC device is a character driver (e.g. /dev/cec0) that exchanges
 * whole frames as struct cec_msg_s:
 *
 *   read()   Returns one or more received frames (whole structures only).
 *            Blocks until a frame is received unless O_NONBLOCK is set.
 *   write()  Transmits one frame and waits for the end of the
 *            transmission.  Returns sizeof(struct cec_msg_s) when the
 *            frame was acknowledged, or fails with:
 *              ENXIO      Directed frame not acknowledged (no follower at
 *                         that address) or broadcast frame rejected.
 *              EIO        Bus error or transmit underrun.
 *              ETIMEDOUT  The frame could not be sent in time (e.g. bus
 *                         stuck, endless arbitration loss).
 *              EAGAIN     O_NONBLOCK set and another frame is being sent.
 *   poll()   POLLIN when a received frame is queued, POLLOUT when the
 *            transmitter is idle.
 *
 * The logical addresses are not allocated by the driver: the application
 * polls the candidate address (a header-only frame with initiator ==
 * destination; ENXIO means that the address is free) and then claims it
 * with CEC_S_LOGADDRS.  The physical address and all the CEC messages are
 * the application's business.
 */

/* Frame layout */

#define CEC_MAX_MSG_SIZE          16    /* Header + opcode + 14 operands */

#define CEC_LOG_ADDR_TV           0
#define CEC_LOG_ADDR_UNREGISTERED 15    /* As initiator */
#define CEC_LOG_ADDR_BROADCAST    15    /* As destination */

#define CEC_MSG_HEADER(i, d)      ((uint8_t)((((i) & 0x0f) << 4) | \
                                             ((d) & 0x0f)))
#define CEC_MSG_INITIATOR(m)      ((m)->msg[0] >> 4)
#define CEC_MSG_DESTINATION(m)    ((m)->msg[0] & 0x0f)
#define CEC_MSG_IS_BROADCAST(m)   (CEC_MSG_DESTINATION(m) == \
                                   CEC_LOG_ADDR_BROADCAST)

/* Capability flags (struct cec_caps_s, flags) */

#define CEC_CAP_MONITOR           (1 << 0) /* CEC_S_MONITOR is supported */

/* IOCTL commands
 *
 * CEC_G_CAPS
 *   Argument: FAR struct cec_caps_s *, filled by the driver.
 *
 * CEC_S_LOGADDRS
 *   Set the logical addresses the device acknowledges and receives.
 *   Argument: bit mask passed by value, bit n for logical address n
 *   (0..14).  0 releases all the addresses (the device then only receives
 *   broadcast frames).  Fails with EINVAL if bit 15 is set or more
 *   addresses than max_logaddrs are given.
 *
 * CEC_G_LOGADDRS
 *   Argument: FAR uint16_t *, the current mask.
 *
 * CEC_S_MONITOR
 *   Argument: 0 or 1 passed by value.  When 1, frames addressed to other
 *   devices are received too (they are not acknowledged).
 */

#define CEC_G_CAPS                _CECIOCR(1, struct cec_caps_s)
#define CEC_S_LOGADDRS            _CECIOC(2)
#define CEC_G_LOGADDRS            _CECIOCR(3, uint16_t)
#define CEC_S_MONITOR             _CECIOC(4)

/****************************************************************************
 * Public Types
 ****************************************************************************/

/* One CEC frame: msg[0] is the header block (initiator << 4 | destination),
 * msg[1] the opcode and msg[2..15] the operands.  len counts all the bytes
 * of msg[], header included: 1 is a polling message.
 */

struct cec_msg_s
{
  uint8_t len;
  uint8_t msg[CEC_MAX_MSG_SIZE];
};

struct cec_caps_s
{
  uint8_t max_logaddrs;           /* Logical addresses usable at once */
  uint8_t flags;                  /* CEC_CAP_* */
};

/* Lower half interface */

struct cec_lowerhalf_s;
struct cec_ops_s
{
  /* Enable the hardware (first open) and disable it (last close) */

  CODE int (*setup)(FAR struct cec_lowerhalf_s *lower);
  CODE int (*shutdown)(FAR struct cec_lowerhalf_s *lower);

  /* Set the logical addresses (bit mask, bit n = address n) */

  CODE int (*setlogaddrs)(FAR struct cec_lowerhalf_s *lower,
                          uint16_t logaddrs);

  /* Enable or disable the reception of all frames.  May be NULL. */

  CODE int (*setmonitor)(FAR struct cec_lowerhalf_s *lower, bool enable);

  /* Start the transmission of one frame (len 1..CEC_MAX_MSG_SIZE).  The
   * lower half copies the frame and reports the end of the transmission
   * with cec_txdone().
   */

  CODE int (*transmit)(FAR struct cec_lowerhalf_s *lower,
                       FAR const uint8_t *msg, size_t len);
};

struct cec_lowerhalf_s
{
  FAR const struct cec_ops_s *ops;
  struct cec_caps_s caps;         /* Set by the lower half */
  FAR void *priv;                 /* Upper half data, set by cec_register */
};

/****************************************************************************
 * Public Function Prototypes
 ****************************************************************************/

#ifdef __cplusplus
extern "C"
{
#endif

/****************************************************************************
 * Name: cec_register
 *
 * Description:
 *   Register a CEC lower half as a character driver, e.g. /dev/cec0.
 *
 ****************************************************************************/

int cec_register(FAR const char *path, FAR struct cec_lowerhalf_s *lower);

/****************************************************************************
 * Name: cec_receive
 *
 * Description:
 *   Called by the lower half, usually from its interrupt handler, when a
 *   complete frame of len bytes (header included) was received.
 *
 ****************************************************************************/

void cec_receive(FAR struct cec_lowerhalf_s *lower,
                 FAR const uint8_t *msg, size_t len);

/****************************************************************************
 * Name: cec_txdone
 *
 * Description:
 *   Called by the lower half, usually from its interrupt handler, at the
 *   end of a transmission started with transmit(): status is OK when the
 *   frame was acknowledged, -ENXIO when it was not, or another negated
 *   errno value on a bus error.
 *
 ****************************************************************************/

void cec_txdone(FAR struct cec_lowerhalf_s *lower, int status);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_CEC_CEC_H */
