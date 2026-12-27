=========================
USB Miscellaneous Drivers
=========================

USB Type-C port and Power Delivery PHY
======================================

``CONFIG_USBMISC_TYPEC`` provides a character driver, normally
``/dev/typec0``, for a USB Type-C port controller with a built-in USB
Power Delivery PHY, such as the STM32 UCPD.  The interface is in
``include/nuttx/usb/typec.h``.  It covers the Type-C layer and raw PD
messages only: there is no protocol layer or policy engine, so message
IDs, retries, timers and the negotiation itself are left to the
application.  The lower half answers each received SOP message with a
GoodCRC itself, because the reply must start within 195 us.

ioctl commands
--------------

``TYPECIOC_SETROLE`` (``struct typec_role_s *``)
  Set the CC terminations: ``TYPEC_ROLE_NONE`` (open),
  ``TYPEC_ROLE_SINK`` (Rd) or ``TYPEC_ROLE_SOURCE`` (Rp, with the current
  ``TYPEC_RP_DEFAULT``, ``TYPEC_RP_1A5`` or ``TYPEC_RP_3A0``).  The port
  starts again unattached in the new role.

``TYPECIOC_GETSTATUS`` (``struct typec_status_s *``)
  Return the role, the attach state, the orientation (the CC line used for
  PD), the level of each CC line (``TYPEC_CC_*``), the Rp current
  (advertised as a source, seen from the partner as a sink) and the
  number of received records dropped because the queue was full.  This
  also clears the ``POLLPRI`` condition.

``TYPECIOC_SENDMSG`` (``struct typec_pdmsg_s *``)
  Send a message (header and data objects as on the wire, without CRC) on
  SOP, SOP', SOP'' or their debug variants, or a Cable Reset, and wait
  until it has been sent.  It fails with ``-ENOTCONN`` when no partner is
  attached and ``-EAGAIN`` when the PHY discarded it because the line was
  busy.  The partner's GoodCRC is returned by ``read()``.

``TYPECIOC_HARDRESET``
  Send a Hard Reset and wait until it has been sent.

read() and poll()
-----------------

``read()`` returns whole ``struct typec_pdmsg_s`` records: the received
messages (the GoodCRCs included), and the Hard Reset and Cable Reset
ordered sets as records with ``len`` 0 and ``sop`` set to
``TYPEC_SOP_HARD_RESET`` or ``TYPEC_SOP_CABLE_RESET``.  ``poll()`` reports
``POLLIN`` when a record is queued and ``POLLPRI`` when the port state
(attach, detach, orientation, CC levels) changed since the last
``TYPECIOC_GETSTATUS``.

The FUSB301, FUSB302, FUSB303 and STUSB4500 drivers have their own
interfaces, made of chip register settings and status bytes, with no way
to exchange PD messages.

Lower half
----------

A lower half fills a ``struct typec_ops_s`` (``setrole``, ``getstatus``,
``send``, ``hardreset``, ``cancel``) and registers itself with
``typec_register()``.  It reports events with ``typec_rxmsg()``,
``typec_txdone()`` and ``typec_portchanged()``, which may be called from
interrupt handlers.  The STM32H5 UCPD lower half is
``arch/arm/src/stm32h5/stm32_ucpd.c``.

The ``examples/typec`` application prints the port state and the received
messages, and can request the first (5 V) PDO of a source.
