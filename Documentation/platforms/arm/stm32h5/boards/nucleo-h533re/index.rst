================
ST Nucleo-H533RE
================

.. tags:: arch:arm, chip:stm32h5, part:stm32h533, vendor:st

Board Information
=================

This page discusses issues unique to NuttX configurations for the
STMicro NUCLEO-H533RE development board featuring the STM32H533RE
MCU. The STM32H533RE is a 250MHz Cortex-M33 operation with 512KBytes Flash
memory and 272KByte SRAM.

Refer to the http://www.st.com website for further information about this
board (search keyword: NUCLEO-H533RE)

Peripheral Support
==================

The following peripherals of the STM32H533RE are supported by this board
port.  The pin assignments are defined in ``include/board.h`` and follow
the default solder bridge configuration of the board.

==========  ==========================================  =====================
Peripheral  Pins                                        Notes
==========  ==========================================  =====================
USART2      PA2 (TX), PA3 (RX)                          ST-LINK virtual COM
USART1      PB14 (TX, D1), PB15 (RX, D0),               RS-485 DE optional
            PC8 (DE, D2)
USART3      PC10 (TX), PC11 (RX), PB13 (CTS),           ST morpho CN7/CN10
            PB14 (RTS/DE)
UART4       PC10 (TX), PC11 (RX), PB0 (CTS),            ST morpho CN7
            PA15 (RTS)
UART5       PC12 (TX), PD2 (RX), PC9 (CTS),             ST morpho CN7/CN10
            PC8 (RTS)
USART6      PC6 (TX, D9), PC7 (RX, D8)
LPUART1     PB6 (TX, D15), PB7 (RX, D14)
I2C1        PB6 (SCL, D15), PB7 (SDA, D14)
I2C2        PB10 (SCL, D6), PB3 (SDA, D3)
I2C3        PA8 (SCL, D7), PC9 (SDA, D10)
I3C1        PB6 (SCL, D15), PB7 (SDA, D14)              ``/dev/i3c0``
I3C2        PC10 (SCL), PC11 (SDA)                      ST morpho CN7,
                                                        ``/dev/i3c1``
SPI1        PA5 (SCK, D13), PA6 (MISO, D12),            SCK shared with LD2
            PA7 (MOSI, D11), PC9 (CS, D10)
SPI2        PB13 (SCK), PB14 (MISO), PB15 (MOSI),       ST morpho CN10
            PB12 (CS)
SPI3        PC10 (SCK), PC11 (MISO), PC12 (MOSI),       ST morpho CN7
            PD2 (CS)
SPI4        PA0 (SCK, A0), PC0 (MISO, A5),
            PC1 (MOSI, A4), PA1 (CS, A1)
I2S2        PB13 (CK), PB12 (WS), PB15 (SDO, D0),       ``/dev/i2schar0``,
            PB14 (SDI, D1), PC6 (MCK, D9)               instead of SPI2
ADC1        PA0, PA1, PB1, PB0, PC1, PC0 (A0..A5)       ``/dev/adc0``
ADC2        PC4, PC5                                    ``/dev/adc1``
DAC1        PA5 (OUT2, D13)                             Shared with LD2
DTS         Internal                                    Die temperature
TIM1..5     See the table in ``include/board.h``        ``/dev/pwmN``,
TIM8                                                    ``/dev/capN``
TIM12
TIM15
TIM6        Internal                                    ``/dev/timer6``
LPTIM1      Internal                                    ``/dev/lptimer1``
FDCAN1      PB8 (RX), PB7 (TX, D14)                     External transceiver
FDCAN2      PB12 (RX), PB13 (TX)                        External transceiver
USB FS      PA11 (DM), PA12 (DP)                        Device or host
UCPD1       PB13 (CC1), PB14 (CC2, D1)                  ``/dev/typec0``,
                                                        external receptacle
OCTOSPI1    PB2 (CLK), PB10 (NCS), PB1 (IO0),           External flash,
            PB0 (IO1), PC2 (IO2), PA1 (IO3)             Quad-SPI mode,
                                                        mapped at 0x90000000
DCACHE1     Internal                                    External memories
OTFDEC1     Internal                                    OCTOSPI1 window
SDMMC1      PC8..PC11 (D0..D3), PC12 (CK), PD2 (CMD)    External card slot
FLASH       Internal                                    ``/dev/progmem0``
EDATA       Internal                                    ``/dev/edata0``
DCMI        PC6, PC7, PC8, PC9, PC11, PB6, PB8, PB4     Camera module, see
            (D0..D7), PA6 (PIXCLK), PA4 (HSYNC),        ``camera``
            PB7 (VSYNC), PA8 (MCO1, XCLK)
PSSI        DCMI D0..D7 pins, PA6 (PDCK), PA4 (DE),     ``/dev/pssi0``, see
            PB7 (RDY)                                   ``pssi``
RTC         LSE                                         ``/dev/rtc0``
CEC         PA15 (CN7-17)                               ``/dev/cec0``,
                                                        external pull-up
BKPSRAM     Internal (2 KB backup SRAM)                 ``/dev/bbsram0..1``
RNG         Internal                                    ``/dev/random``
AES         Internal                                    ``/dev/crypto``
SAES        Internal                                    ``/dev/crypto``
HASH        Internal                                    ``/dev/crypto``
PKA         Internal                                    ``/dev/crypto``
CRC         Internal                                    ``/dev/crypto``
VREFBUF     Not usable, see below                       VREF+ is VDDA
IWDG        Internal                                    ``/dev/watchdog0``
WWDG        Internal                                    ``/dev/watchdog1``
==========  ==========================================  =====================

The timers configured for PWM are registered as ``/dev/pwm0``,
``/dev/pwm1``, etc. and the capture timers as ``/dev/cap0``, ``/dev/cap1``,
etc., in the order of the timer numbers.  All the timer channels and
complementary outputs that reach a connector have a pin in
``include/board.h``, except those on the console (PA2, PA3) and USB (PA11,
PA12) pins.

Several functions share a pin, so not all of them can be enabled at the
same time.  In particular, LD2 shares PA5 with SPI1_SCK and DAC1_OUT2:
``CONFIG_ARCH_LEDS`` and ``CONFIG_USERLED`` must be disabled when SPI1 or
the DAC are used.

There is no CAN transceiver, external flash or SD card slot on the board.
FDCAN, OCTOSPI1 and SDMMC1 require external hardware connected to the pins
listed above.  The board cannot supply VBUS in USB host mode: the USB
device must be powered externally.

The voltage reference buffer (``CONFIG_STM32_VREFBUF``) must not be
enabled on this board.  In the LQFP64 package of the STM32H533RE, VREF+
has no pin of its own: it is bonded to VDDA inside the package (pin 13,
VDDA/VREF+), and the STM32H533 datasheet (DS14539) requires the buffer to
be kept disabled in such packages.  The ADC and DAC reference is VDDA,
3.3 V from VDD_MCU through R33 (UM3121).  No board change frees VREF+:
removing R33 only lets the whole analog supply (AVDD, CN10 pin 7) be fed
externally.  With ``CONFIG_STM32_VREFBUF_INTERNAL`` the buffer would drive
against VDDA.  No configuration of this board enables it.

Configurations
==============

nsh
---

Configures the NuttShell (nsh) located at apps/examples/nsh. This
configuration enables a serial console on USART2 (Nucleo Virtual Console).

adc
---

NSH with ADC1 sampling the six Arduino analog inputs A0..A5.  The samples
can be read with the ``adc`` example.

buttons
-------

NSH with the user button B1 registered as ``/dev/buttons``.  It can be
tested with the ``buttons`` example.

camera
------

NSH with the DCMI and an OV2640 camera module
(``CONFIG_VIDEO_OV2640_SENSOR``) registered with the V4L2 capture driver
as ``/dev/video``.  The control bus
of the sensor is I2C2: the I2C1 pins on the connectors are DCMI pins.  The
input clock of the module is MCO1 on PA8 (HSI / 2 = 16 MHz).  A GC0308
module (``CONFIG_VIDEO_GC0308``, QVGA) can be used instead of the OV2640.

=============  ======  =====================
Module signal  Pin     Connector
=============  ======  =====================
D0             PC6     Arduino D9
D1             PC7     Arduino D8
D2             PC8     Arduino D2
D3             PC9     Arduino D10
D4             PC11    ST morpho CN7-2
D5             PB6     Arduino D15
D6             PB8     ST morpho CN10
D7             PB4     Arduino D5
PCLK           PA6     Arduino D12
VSYNC          PB7     Arduino D14
HREF (HSYNC)   PA4     None, see below
XCLK           PA8     Arduino D7
SIOC (SCL)     PB10    Arduino D6
SIOD (SDA)     PB3     Arduino D3
RESET          -       3V3 (inactive)
PWDN           -       GND (powered up)
3V3, GND       -       3V3, GND
=============  ======  =====================

PA4 is the only HSYNC pin of the LQFP64 package and it is not on the
ARDUINO or ST morpho connectors: it must be wired by hand to the MCU pin.
The DCMI pins are also used by USART6, SPI1, I2C1, I2C3, LPUART1, SDMMC1,
FDCAN1 and some timer channels (see ``include/board.h``), which cannot be
used at the same time.

Each frame goes to SRAM by GPDMA.  A raw frame of more than 65532 bytes
is moved in several DMA blocks of whole lines, and a JPEG frame must fit
one block of 65532 bytes.  With 272 KB of SRAM, one QVGA (320x240) buffer
in RGB565 or YUV 4:2:2 (150 KB) fits, or a few QQVGA (160x120) buffers;
JPEG is the way to capture larger images.  The ``camera`` example is not
included: it asks for three QVGA RGB565 buffers and a 512 KB JPEG buffer,
which do not fit.  An application for this board must use fewer or smaller
buffers.  When ``CONFIG_EXAMPLES_CAMERA`` is enabled, the board does not
create ``/dev/video``, as the example creates it.

This configuration was only built, not tested on hardware.

capture
-------

NSH with TIM4 configured as a capture (PWM input) timer on Arduino D15
(PB6).  The frequency and duty cycle of the input signal can be read with
the ``cap`` example.

cec
---

NSH with the HDMI-CEC peripheral registered as ``/dev/cec0`` (see
:doc:`/os/drivers/character/cec`) and the ``cec`` tool.  The CEC line is
PA15 on ST morpho CN7-17.  Wire it to an HDMI connector (or an HDMI
breakout) plugged into the TV:

=================  ==========================================
NUCLEO-H533RE      HDMI connector
=================  ==========================================
CN7-17 (PA15)      Pin 13, CEC
GND (e.g. CN7-19)  Pin 17, DDC/CEC ground
=================  ==========================================

The pin is open-drain and the driver does not enable the internal pull-up:
add a 27 kOhm resistor from the line to 3.3 V (e.g. CN7-16), as the HDMI
specification asks of every CEC device.  The CEC kernel clock is the
32.768 kHz LSE crystal of the board.

Commands to try with a TV (logical address 0): claim the first free
playback device address, turn the TV on, make the board the active source,
put the TV in standby and print the next five frames received::

    nsh> cec claim 4 8 11
    nsh> cec send 0 04
    nsh> cec send 15 82 10 00
    nsh> cec send 0 36
    nsh> cec monitor 5

``04`` is <Image View On>, ``82 10 00`` <Active Source> with the physical
address 1.0.0.0 (HDMI input 1) and ``36`` <Standby>.  ``cec monitor -a``
also shows the frames between other devices.  The logical addresses stay
set when the tool exits, but the device only acknowledges frames while
``/dev/cec0`` is open.

crypto
------

NSH with the HASH, AES, SAES and CRC registered with the cryptodev
framework (``/dev/crypto``) and the crypto tests of
``apps/testing/drivers/crypto``.
The hardware handles SHA-1, SHA-224, SHA-256, SHA-384, SHA-512, their
HMAC, and AES-CBC and AES-CTR with 128 and 256-bit keys; 192-bit AES keys
are handled in software (``CONFIG_CRYPTO_SW_AES``).  The HASH has no MD5.
The AES and the SAES are registered as two drivers: a new AES session goes
to the one with fewer sessions, the AES when they have as many, so the
tests (one session at a time) run on the AES.  Disable
``CONFIG_STM32_AES`` to run them on the SAES.
The AES-ECB, AES-CBC and AES-CTR test of the crypto API also runs at boot
(``CONFIG_CRYPTO_ALGTEST``).  Run:

- ``aescbc``: AES-CBC, 128, 192 and 256-bit keys, one request and one
  request per block.
- ``aesctr``: AES-CTR (RFC 3686 vectors), 128, 192 and 256-bit keys, one
  request and requests of 8 bytes.
- ``hash``: SHA-1, SHA-224, SHA-256, SHA-384 and SHA-512, including a
  message split in requests of 0 to 255 bytes and a large message.
- ``hmac``: HMAC with SHA-1, SHA-224, SHA-256, SHA-384 and SHA-512.  The
  MD5 and RIPEMD-160 cases of this test report a failure: there is no
  software driver in this configuration and the HASH does not support
  them.
- ``crc8``, ``crc16``, ``crc32``: CRC-8, CRC-16 and CRC-32 with several
  polynomials, initial values, final XOR values and reflections, in one
  request and in several requests.

The CRC unit (``CONFIG_STM32_CRC``) gives the same results as the
software ``CRYPTO_CRC8``, ``CRYPTO_CRC16`` and ``CRYPTO_CRC32`` and takes
the same session keys.  It has no final XOR and no even polynomials: the
final XOR and the output reflection are done in software, and even
polynomials (for example the 0xa6 case of ``crc8``) are computed in
software by the driver.

The crypto framework uses the first registered driver that supports an
algorithm, and the software driver registers first: the hardware drivers
are only used when ``CONFIG_CRYPTO_CRYPTODEV_SOFTWARE_CRYPTO`` is
disabled, as in this configuration.

dac
---

NSH with DAC1 channel 2 on Arduino D13 (PA5).  The output can be set with
the ``dac`` example.  LD2 is not used in this configuration.

dts
---

NSH with the internal digital temperature sensor registered as a uORB
topic.  It can be read with ``sensortest temp0``.

flash
-----

NSH with the end of the internal flash registered as ``/dev/progmem0``
(``CONFIG_NUCLEO_H533RE_PROGMEM_SIZE``, 64 KiB by default) and the EDATA
area as ``/dev/edata0``.  Both can be mounted with LittleFS::

    nsh> mount -t littlefs -o autoformat /dev/progmem0 /mnt

fdcan1
------

NSH with FDCAN1 in internal loopback mode, which does not need a CAN
transceiver.  It can be tested with the ``can`` example.

qspiflash
---------

NSH with a W25QxxxJV quad-SPI NOR flash on OCTOSPI1, registered as
``/dev/qspiflash0``.  The flash is not on the board and must be wired to the
OCTOSPI1 pins.  It can be formatted and mounted with LittleFS::

    nsh> mount -t littlefs -o autoformat /dev/qspiflash0 /mnt

qspixip
-------

The ``qspiflash`` configuration, wired the same way, with the flash also
mapped at 0x90000000 (``CONFIG_NUCLEO_H533RE_QSPI_XIP``) and DCACHE1
enabled.  Once ``/dev/qspiflash0`` is registered, OCTOSPI1 is put in
memory-mapped mode with the quad I/O fast read command (0xeb, 0xec for
4-byte addresses) and the dummy cycles that the W25QxxxJV driver uses.

Erasing and programming need the indirect mode of OCTOSPI1, so
``/dev/qspiflash0`` leaves the memory-mapped mode for each of its
operations, reads included, and enters it again afterwards; the cached
copy of the window in DCACHE1 is invalidated each time.  The window must
not be accessed while an operation runs: code cannot be executed from the
flash while ``/dev/qspiflash0`` is in use.

To check it, compare the window with the flash read through the MTD
driver, for example after mounting LittleFS and writing a file::

    nsh> mount -t littlefs -o autoformat /dev/qspiflash0 /mnt
    nsh> echo "Hello from the QSPI flash" > /mnt/hello.txt
    nsh> umount /mnt
    nsh> hexdump /dev/qspiflash0 count=64
    nsh> xd 90000000 64

The two dumps must show the same bytes.

qspiotfdec
----------

The ``qspixip`` configuration plus OTFDEC1
(``CONFIG_NUCLEO_H533RE_OTFDEC_DEMO``).  Region 1 of OTFDEC1 covers
``CONFIG_NUCLEO_H533RE_OTFDEC_SIZE`` bytes (4 KiB by default) from
``CONFIG_NUCLEO_H533RE_OTFDEC_OFFSET`` (0 by default) in the flash, in
AES-CTR mode with the key ``CONFIG_NUCLEO_H533RE_OTFDEC_KEY`` and the
nonce ``CONFIG_NUCLEO_H533RE_OTFDEC_NONCE``.

.. warning::

   The key is a test key, stored in clear in the configuration and in the
   firmware image.  Never use this to protect real data or code.

With ``CONFIG_NUCLEO_H533RE_OTFDEC_PATTERN``, enabled here, the board
programs the region at boot unless it already reads back decrypted: it
encrypts a text pattern with the encryption mode of OTFDEC1
(``stm32_otfdec_encrypt()``), erases the region and programs the cipher
text through ``/dev/qspiflash0``.  This overwrites the start of the flash:
do not use LittleFS on ``/dev/qspiflash0`` with this configuration.  The
flash then holds the cipher text and the window shows the plain text::

    nsh> hexdump /dev/qspiflash0 count=64
    nsh> xd 90000000 64

The first dump shows random-looking bytes, the second the pattern
"OTFDEC test pattern: plain text".  Board code can encrypt other data the
same way, for the address it will be stored at, and program it to the
flash; with another key or nonce the window shows other bytes.

i3c
---

NSH with I3C1 on the Arduino connector (D15/D14) and I3C2 on the ST morpho
connector (PC10/PC11) as I3C bus controllers.  At boot each bus is reset
(RSTDAA) and the targets get a dynamic address with ENTDAA.  The targets
found are reachable through the I3C character drivers ``/dev/i3c0`` (I3C1)
and ``/dev/i3c1`` (I3C2) with the ``I3CIOC_PRIV_XFERS`` and
``I3CIOC_GET_DEVINFO`` ioctls, which select the target by its manufacturer
and part ID.

The buses are pure I3C buses at 12.5 MHz.  With
``CONFIG_STM32_I3C_MIXED_BUS`` the open-drain timing is set for legacy I2C
targets (``CONFIG_STM32_I3C_I2C_FREQUENCY``) and they can be reached through
``/dev/i2c11`` (I3C1) and ``/dev/i2c12`` (I3C2), for example with the
``i2c`` tool.  The I3C kernel clocks are PCLK1 (125 MHz, I3C1) and PCLK3
(250 MHz, I3C2): with the 8-bit timing fields this limits legacy I2C to
400 kHz or faster on I3C1 and to 1 MHz on I3C2.

The controller drives SDA push-pull and open-drain itself; an external
pull-up on SDA is needed for the open-drain phases.  I3C1 shares its pins
with I2C1, LPUART1 and TIM4 capture, I3C2 with USART3, UART4, SPI3 and
SDMMC1.  In-band interrupts, hot-join, HDR modes and DMA are not supported.

i2s
---

NSH with I2S2 (SPI2 in I2S mode) registered as ``/dev/i2schar0`` and the
``i2schar`` example.  I2S2 is the master in full-duplex mode, Philips
standard, 16-bit data, 48 kHz by default, with the master clock (256 x
48 kHz = 12.288 MHz) on Arduino D9 (PC6).  Each audio buffer is moved by a
GPDMA transfer.

The I2S2 kernel clock is PLL3P, configured only when I2S2 is enabled:
HSI (32 MHz) / 25 x 192 / 2 = 122.88 MHz.  8, 16, 32, 48 and 96 kHz are
generated exactly (relative to the HSI); 44.1 kHz comes out at 43.64 kHz
(-1.05 %).  The absolute accuracy is that of the HSI, as there is no HSE
crystal on the board by default.

For a loopback test, connect SDO to SDI with a wire: PB15 (Arduino D0,
CN10-26) to PB14 (Arduino D1, CN10-28).  USART1 must not be used.  Then
run::

    nsh> i2schar -l 1

The transmitter sends one buffer and the receiver checks that it gets the
same data back.  Without the ``-l`` option, ``i2schar`` sends and receives
four buffers.  In full-duplex mode an RX and a TX buffer of the same size
are started together, so the same number of buffers must be sent and
received.

pka
---

NSH with the public key accelerator registered with the cryptodev
framework (``/dev/crypto``, ``CIOCKEY``).  The PKA performs
``CRK_MOD_EXP``, ``CRK_MOD_EXP_CRT`` (RSA CRT exponentiation) and, on the
NIST P-256 curve, ``CRK_ECDSA_SECP256R1_GENKEY``, ``_SIGN`` and
``_VERIFY``.  The random private keys and ECDSA nonces come from
``/dev/random``; the RNG is enabled with the PKA.  The software crypto
driver is not enabled, so every key operation runs on the PKA.

The ``ecdsa`` test generates a key, signs and verifies a hash.  The
``rsa`` test starts with encryption and decryption (``CRK_MOD_EXP`` and
``CRK_MOD_EXP_CRT``); its PKCS#1 v1.5 and PSS signature operations are
not provided by the PKA driver, so the test stops at the first of them.

pssi
----

NSH with the parallel synchronous slave interface registered as
``/dev/pssi0``.  ``read()`` receives and ``write()`` transmits a buffer on
the clock (PDCK) of an external master; the buffer must be word aligned
and a multiple of four bytes long.  The ioctl commands in
``<arch/chip/pssi.h>`` set the data width, the DE and RDY signals and
their polarity, the PDCK edge on which the data are valid (rising by
default) and the timeout (``CONFIG_STM32_PSSI_TIMEOUT``, 1 s by default).
The PSSI and the DCMI share their pins, clock and interrupt:
``CONFIG_STM32_PSSI`` cannot be enabled with ``CONFIG_STM32_DCMI``.

=======  ======  =====================
Signal   Pin     Connector
=======  ======  =====================
D0       PC6     Arduino D9
D1       PC7     Arduino D8
D2       PC8     Arduino D2
D3       PC9     Arduino D10
D4       PC11    ST morpho CN7-2
D5       PB6     Arduino D15
D6       PB8     ST morpho CN10
D7       PB4     Arduino D5
PDCK     PA6     Arduino D12
RDY      PB7     Arduino D14
DE       PA4     None, see below
=======  ======  =====================

PA4 (DE) is not on the ARDUINO or ST morpho connectors: to use DE it must
be wired by hand to the MCU pin.  DE and RDY are optional; their pins are
only taken when they are enabled.  The LQFP64 package has no pin for D12
and D13, so only 8 data lines are possible on this board.  These pins are
also used by USART6, SPI1, I2C1, I2C3, LPUART1, SDMMC1, FDCAN1 and some
timer channels (see ``include/board.h``).

The data move by GPDMA in blocks of at most 65532 bytes; without RDY the
master must not overrun the 32-byte FIFO between two blocks.  An overrun
or underrun makes the transfer fail with ``EIO``; a timeout gives
``ETIMEDOUT``, or the number of bytes already received for a ``read()``.
After a ``write()`` the last words are still in the FIFO: the PSSI stays
enabled, so that the master can clock them out, until the next ``read()``,
a configuration change or the last ``close()``.

There is no loopback: the PSSI only runs on an external clock.  To test
transmission, drive PDCK from a signal generator or from a timer output
of a second board (e.g. 1 MHz) and record D0..D7 and PDCK with a logic
analyzer: ``pssi tx 64 4`` must show the bytes 0, 1, 2, ... 255 in
order, one per clock, the data changing on the falling edge.  To test
reception, connect a second NUCLEO-H533RE running ``pssi tx``, with the
master clock on both PDCK pins and the data pins connected one to one,
and run ``pssi rx 64`` on this board first: it dumps the bytes received.
With RDY connected between the boards and enabled on both (``-r h``),
the transmitter only sends when the receiver is ready.  The
``pssi`` test application is not in the apps repository yet.

This configuration was only built, not tested on hardware.

pwm
---

NSH with TIM3 channel 1 generating a PWM signal on Arduino D5 (PB4).  It
can be tested with the ``pwm`` example.

rng
---

NSH with the hardware random number generator registered as
``/dev/random``.  It can be tested with the ``rand`` example.

rtc
---

NSH with the RTC clocked by the LSE crystal.  The time can be read and set
with the ``date`` command.

bbsram
------

NSH with the 2 KB backup SRAM split into two files: ``/dev/bbsram0``
(256 bytes of user data) and ``/dev/bbsram1`` (the rest, used for the
crash dump).  Each file has a header with a CRC and the time of the last
write; a file whose header is not valid at boot is cleared.  The RTC is
enabled for the time stamps.

The content survives a reset.  It survives the loss of VDD only if VBAT is
supplied by a battery, which on the Nucleo-64 boards normally means
changing the VBAT link to VDD (see the board user manual).  The TAMP
backup registers are not exposed as files; the RTC driver uses register
``CONFIG_STM32_RTC_MAGIC_REG`` (0 by default).

To test the user file, write it, reset the board, and read it back::

    nsh> echo "hello" > /dev/bbsram0
    (press the reset button)
    nsh> dd if=/dev/bbsram0 of=/dev/console bs=16 count=1

With ``CONFIG_STM32_SAVE_CRASHDUMP`` and ``CONFIG_BOARD_CRASHDUMP_CUSTOM``
(both enabled here), an assertion or a fault saves the assertion location, the PID, the
register context and the task stack (from sp upwards) in ``/dev/bbsram1``
(the layout is ``struct crashdump_s`` in ``src/stm32_bbsram.c``).  The
``mw`` command can be used to provoke a bus fault, for example by reading
an address with no memory behind it, then the board must be reset::

    nsh> mw 0x60000000

At the next boot a saved dump is reported on the console.  It is kept, and
no new dump is saved, until the file is removed (it is registered again at
the next boot)::

    nsh> hexdump /dev/bbsram1
    nsh> rm /dev/bbsram1

spi
---

NSH with SPI1 on the Arduino connector registered as ``/dev/spi1``.  It can
be tested with the ``spi`` tool.  LD2 is not used in this configuration.

timer
-----

NSH with TIM6 registered as ``/dev/timer6`` and LPTIM1 as
``/dev/lptimer1``.  They can be tested with the ``timer`` example, for
example ``timer -d /dev/lptimer1``.

ucpd
----

NSH with UCPD1 registered as a USB Type-C port and PD PHY
(``/dev/typec0``, see :doc:`/os/drivers/special/usbmisc`) and the ``typec``
example.  UCPD1 starts as a sink, with Rd on both CC lines.

The UCPD1 CC pins, PB13 and PB14, are not connected to the USB Type-C
connector CN3: its CC lines have fixed 5.1 kOhm pull-downs, which is what
makes the board a USB device.  UCPD1 therefore needs an external USB
Type-C receptacle (a breakout board) wired as follows; VBUS of the
receptacle is left unconnected, the board is powered from the ST-LINK:

==========  ======  =============================
Receptacle  Pin     Connector
==========  ======  =============================
CC1         PB13    ST morpho CN10-30
CC2         PB14    ST morpho CN10-28, Arduino D1
GND         GND     ST morpho CN10-20
==========  ======  =============================

PB13 and PB14 are not available for SPI2, I2S2, USART1, FDCAN2 or the
USART3 flow control in this configuration.  At reset the dead battery
pull-downs of the STM32H5 present Rd on PB13/PB14; the driver programs Rd
in UCPD1 first and only then disables them, so a source sees Rd all the
time.  Without ``CONFIG_STM32_UCPD1`` the pins are not touched.

Plug a USB PD charger into the receptacle and run ``typec``.  It prints
the attach state, the orientation and the Rp current of the charger, then
the messages received, for example the Source_Capabilities that the
charger sends after the attach, with its power data objects.  The output
should look like this::

  nsh> typec -t 10
  detached: CC1 open, CC2 open
  attached: CC1 Rp-3.0A, CC2 open, orientation CC1, Rp 3.0A
  SOP Source_Capabilities (type 1) id 0 rev 3.0: ...
    PDO1 fixed 5000 mV, 3000 mA
    ...

The driver acknowledges each message with a GoodCRC; without a Request
the charger sends a Hard Reset after tSenderResponse (about 30 ms) and
starts again.  ``typec -r`` answers the first Source_Capabilities with a Request
for PDO1 (5 V, at most 500 mA), after which the charger should send
Accept and PS_RDY.

usbhost
-------

NSH with the USB host and the mass storage class.  A USB flash drive is
registered as ``/dev/sda`` and can be mounted with
``mount -t vfat /dev/sda /mnt``.  The drive must be powered externally, as
the board does not drive VBUS.

usbnsh
------

NSH with the console on a USB CDC/ACM device instead of USART2.

watchdog
--------

NSH with the independent watchdog registered as ``/dev/watchdog0``.  It can
be tested with the ``wdog`` example.

iks01a2
-------

NSH with an X-NUCLEO-IKS01A2 sensor shield on the Arduino connector
(I2C1).  The sensors are registered as uORB topics and can be read with
``sensortest``, the bus can be scanned with ``i2c dev``.
