========
HDMI-CEC
========

HDMI Consumer Electronics Control (CEC) is the one-wire bus of the HDMI
connector (pin 13) that TVs, players and audio systems use to control each
other: power on and standby, input switching, remote control keys.  It is
slow (about 400 bit/s) and carries short frames of up to 16 bytes.

The NuttX CEC driver is split in two parts:

#. a generic upper half, ``drivers/cec/cec_upper.c``, that registers the
   character device, queues the received frames, serializes the
   transmissions and implements ``poll()``, and
#. a lower half, e.g. ``arch/arm/src/stm32h5/stm32_cec.c``, that drives the
   hardware.

Files:

- ``include/nuttx/cec/cec.h``: user interface and lower half interface
- ``drivers/cec/cec_upper.c``: upper half
- ``apps/system/cec``: the ``cec`` command

Configuration
=============

- ``CONFIG_CEC``: enable the upper half.
- ``CONFIG_CEC_RXQUEUE_SIZE``: received frames buffered (default 8).
  Frames that arrive while the queue is full are dropped.
- ``CONFIG_CEC_TXTIMEOUT``: longest wait for the end of a transmission
  in ms (default 1000).
- ``CONFIG_CEC_NPOLLWAITERS``: number of ``poll()`` waiters (default 2).

Frames
======

The device exchanges whole frames as ``struct cec_msg_s``:

.. code-block:: c

   struct cec_msg_s
   {
     uint8_t len;                    /* Bytes in msg[], header included */
     uint8_t msg[CEC_MAX_MSG_SIZE];  /* Header, opcode, operands */
   };

``msg[0]`` is the header block, ``initiator << 4 | destination``
(``CEC_MSG_HEADER()``), ``msg[1]`` the opcode and ``msg[2]`` to
``msg[15]`` the operands.  A frame of length 1 is a polling message.
Destination 15 is the broadcast address; initiator 15 is the unregistered
device.

- ``read()`` returns as many queued frames as fit in the buffer, at least
  one.  It blocks while the queue is empty, or fails with ``EAGAIN`` if
  the device was opened with ``O_NONBLOCK``.  Frames with a bus error are
  not reported.
- ``write()`` takes exactly one frame, transmits it and waits for the end
  of the transmission.  It returns ``sizeof(struct cec_msg_s)`` when the
  frame was acknowledged, or fails with ``ENXIO`` when a directed frame
  was not acknowledged (or a broadcast frame was rejected), ``EIO`` on a
  bus error and ``ETIMEDOUT`` if the frame could not be sent within
  ``CONFIG_CEC_TXTIMEOUT``.  With ``O_NONBLOCK``, ``write()`` fails with
  ``EAGAIN`` instead of waiting for another transmission to finish.
  Retries after a lost arbitration are done by the lower half.
- ``poll()`` reports ``POLLIN`` when a frame is queued and ``POLLOUT``
  when the transmitter is idle.

ioctl() commands
================

- ``CEC_G_CAPS`` (``struct cec_caps_s *``): ``max_logaddrs``, the number
  of logical addresses that can be set at once, and ``flags``
  (``CEC_CAP_MONITOR``).
- ``CEC_S_LOGADDRS`` (mask by value): the logical addresses the device
  acknowledges, bit *n* for address *n* (0 to 14).  0 releases them all;
  broadcast frames are always received.
- ``CEC_G_LOGADDRS`` (``uint16_t *``): the current mask.
- ``CEC_S_MONITOR`` (0 or 1 by value): also receive the frames addressed
  to other devices, without acknowledging them.

The settings are kept by the upper half while the device is closed and
applied again when it is opened; the hardware only runs while the device
is open.

The driver does not allocate logical addresses and does not know the
physical address (which comes from the EDID of the sink): applications do
it, as the ``cec claim`` command does.  To claim an address, send a
polling message with that address as initiator and destination; ``ENXIO``
means that no device uses it, so it can be set with ``CEC_S_LOGADDRS``.

Example
=======

.. code-block:: c

   struct cec_msg_s msg;
   int fd = open("/dev/cec0", O_RDWR);

   /* Playback device 1: turn the TV on */

   ioctl(fd, CEC_S_LOGADDRS, 1 << 4);
   msg.len    = 2;
   msg.msg[0] = CEC_MSG_HEADER(4, CEC_LOG_ADDR_TV);
   msg.msg[1] = 0x04;                  /* <Image View On> */
   if (write(fd, &msg, sizeof(msg)) < 0 && errno == ENXIO)
     {
       printf("No TV\n");
     }

Lower half
==========

A lower half fills a ``struct cec_lowerhalf_s`` with its ``ops`` and
``caps`` and registers it with ``cec_register("/dev/cec0", lower)``.  The
operations are:

- ``setup()`` / ``shutdown()``: enable the hardware on the first open,
  disable it on the last close.
- ``setlogaddrs()``: set the logical address mask.
- ``setmonitor()``: receive all frames (optional, may be ``NULL``).
- ``transmit()``: start sending one frame; the lower half copies it.

From its interrupt handler the lower half calls ``cec_receive()`` with
each frame received without error, and ``cec_txdone()`` at the end of each
transmission with ``OK``, ``-ENXIO`` (not acknowledged) or another negated
errno value.
