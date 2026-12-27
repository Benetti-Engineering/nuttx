/****************************************************************************
 * include/nuttx/usb/typec.h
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

#ifndef __INCLUDE_NUTTX_USB_TYPEC_H
#define __INCLUDE_NUTTX_USB_TYPEC_H

/* USB Type-C port and USB Power Delivery PHY character driver.
 *
 * The driver exposes the Type-C CC terminations and line states of one
 * port and sends and receives raw PD messages.  The PHY answers each
 * received SOP message with a GoodCRC; everything else (protocol layer,
 * policy engine, message IDs, retries) is left to the application.
 *
 *   read()  returns whole struct typec_pdmsg_s records: received messages,
 *           Hard Reset and Cable Reset (with len 0).
 *   poll()  POLLIN when a record is queued, POLLPRI when the port state
 *           changed since the last TYPECIOC_GETSTATUS.
 */

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>

#include <stdint.h>
#include <nuttx/fs/ioctl.h>

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/* IOCTL Commands ***********************************************************/

/* TYPECIOC_SETROLE
 *   Set the CC terminations: none, sink (Rd) or source (Rp).
 *   Arg: Pointer to a struct typec_role_s
 *
 * TYPECIOC_GETSTATUS
 *   Read the port state and clear the POLLPRI condition.
 *   Arg: Pointer to a struct typec_status_s
 *
 * TYPECIOC_SENDMSG
 *   Send a raw PD message on the attached CC line and wait until it is on
 *   the wire.  A sop of TYPEC_SOP_CABLE_RESET sends a Cable Reset.
 *   Returns -EAGAIN if the PHY discarded it (line busy), -EIO if aborted,
 *   -ENOTCONN if no partner is attached.  The partner's GoodCRC comes back
 *   through read().
 *   Arg: Pointer to a struct typec_pdmsg_s
 *
 * TYPECIOC_HARDRESET
 *   Send a Hard Reset and wait until it is sent.
 *   Arg: None
 */

#define TYPECIOC_SETROLE        _TYPECIOCW(0x0001, struct typec_role_s)
#define TYPECIOC_GETSTATUS      _TYPECIOCR(0x0002, struct typec_status_s)
#define TYPECIOC_SENDMSG        _TYPECIOCW(0x0003, struct typec_pdmsg_s)
#define TYPECIOC_HARDRESET      _TYPECIOC(0x0004)

/* Largest PD message: 2-byte header and 7 data objects, or a chunked
 * extended message.  The CRC is not included.
 */

#define TYPEC_PD_MAXLEN         30

/* Port roles */

#define TYPEC_ROLE_NONE         0  /* CC terminations off */
#define TYPEC_ROLE_SINK         1  /* Rd on CC1 and CC2 */
#define TYPEC_ROLE_SOURCE       2  /* Rp on CC1 and CC2 */

/* Rp current: advertised by us (source) or seen from the partner (sink) */

#define TYPEC_RP_NONE           0
#define TYPEC_RP_DEFAULT        1  /* Default USB power */
#define TYPEC_RP_1A5            2  /* 1.5 A */
#define TYPEC_RP_3A0            3  /* 3.0 A */

/* State of one CC line */

#define TYPEC_CC_OPEN           0  /* Nothing (or below vRa as a sink) */
#define TYPEC_CC_RA             1  /* Ra seen (source role) */
#define TYPEC_CC_RD             2  /* Rd seen (source role) */
#define TYPEC_CC_RP_DEFAULT     3  /* vRd-USB seen (sink role) */
#define TYPEC_CC_RP_1A5         4  /* vRd-1.5 seen (sink role) */
#define TYPEC_CC_RP_3A0         5  /* vRd-3.0 seen (sink role) */

/* Plug orientation: the CC line used for PD */

#define TYPEC_POLARITY_NONE     0
#define TYPEC_POLARITY_CC1      1
#define TYPEC_POLARITY_CC2      2

/* Ordered sets */

#define TYPEC_SOP               0  /* SOP: port partner */
#define TYPEC_SOP1              1  /* SOP': cable plug */
#define TYPEC_SOP2              2  /* SOP'': cable plug */
#define TYPEC_SOP1_DEBUG        3
#define TYPEC_SOP2_DEBUG        4
#define TYPEC_SOP_HARD_RESET    5
#define TYPEC_SOP_CABLE_RESET   6

/****************************************************************************
 * Public Types
 ****************************************************************************/

/* Argument of TYPECIOC_SETROLE */

struct typec_role_s
{
  uint8_t role;                       /* TYPEC_ROLE_* */
  uint8_t rp;                         /* TYPEC_RP_* advertised as a source */
};

/* Argument of TYPECIOC_GETSTATUS */

struct typec_status_s
{
  uint8_t role;                       /* TYPEC_ROLE_* */
  uint8_t attached;                   /* Non-zero: partner attached */
  uint8_t polarity;                   /* TYPEC_POLARITY_* */
  uint8_t cc1;                        /* TYPEC_CC_* */
  uint8_t cc2;                        /* TYPEC_CC_* */
  uint8_t rp;                         /* TYPEC_RP_* */
  uint16_t rxdropped;                 /* Records lost: read queue full */
};

/* A PD message, as read() returns it and TYPECIOC_SENDMSG takes it */

struct typec_pdmsg_s
{
  uint8_t sop;                        /* TYPEC_SOP* */
  uint8_t len;                        /* Bytes in data[], header included */
  uint8_t data[TYPEC_PD_MAXLEN];      /* Header and data objects, as sent
                                       * on the wire (little-endian) */
};

/* Lower half interface *****************************************************/

struct typec_lowerhalf_s;

struct typec_ops_s
{
  /* Set the CC terminations */

  CODE int (*setrole)(FAR struct typec_lowerhalf_s *lower,
                      FAR const struct typec_role_s *role);

  /* Return the port state */

  CODE int (*getstatus)(FAR struct typec_lowerhalf_s *lower,
                        FAR struct typec_status_s *status);

  /* Start sending a message (or a Cable Reset); completion is reported
   * with typec_txdone().
   */

  CODE int (*send)(FAR struct typec_lowerhalf_s *lower,
                   FAR const struct typec_pdmsg_s *msg);

  /* Start sending a Hard Reset; completion is reported with
   * typec_txdone().
   */

  CODE int (*hardreset)(FAR struct typec_lowerhalf_s *lower);

  /* Forget a transmission that did not complete in time */

  CODE void (*cancel)(FAR struct typec_lowerhalf_s *lower);
};

struct typec_lowerhalf_s
{
  FAR const struct typec_ops_s *ops;  /* Set by the lower half */
  FAR void *upper;                    /* Set by typec_register() */
};

/****************************************************************************
 * Public Function Prototypes
 ****************************************************************************/

#ifdef __cplusplus
extern "C"
{
#endif

/****************************************************************************
 * Name: typec_register
 *
 * Description:
 *   Register a Type-C port lower half as a character device, e.g.
 *   "/dev/typec0".
 *
 * Returned Value:
 *   Zero (OK) on success; a negated errno value on failure.
 *
 ****************************************************************************/

int typec_register(FAR const char *path,
                   FAR struct typec_lowerhalf_s *lower);

/* Callbacks of the lower half; all may be called from interrupt context */

/****************************************************************************
 * Name: typec_rxmsg
 *
 * Description:
 *   Queue a received message, Hard Reset or Cable Reset for read().
 *
 ****************************************************************************/

void typec_rxmsg(FAR struct typec_lowerhalf_s *lower,
                 FAR const struct typec_pdmsg_s *msg);

/****************************************************************************
 * Name: typec_txdone
 *
 * Description:
 *   Report the end of a send() or hardreset(): OK or a negated errno.
 *
 ****************************************************************************/

void typec_txdone(FAR struct typec_lowerhalf_s *lower, int result);

/****************************************************************************
 * Name: typec_portchanged
 *
 * Description:
 *   Report a change of the port state (attach, detach, Rp current).
 *
 ****************************************************************************/

void typec_portchanged(FAR struct typec_lowerhalf_s *lower);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_USB_TYPEC_H */
