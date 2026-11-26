=============
VSAI facemask
=============

.. tags:: chip:ch59x, arch:riscv, vendor:vsai, experimental

A light-therapy mask board with a WCH CH592F.  Nine LED packages
(QZ-W2RGBF5050T-BYRI-FIR) each hold yellow, violet, red and IR dies and a
940 nm photodiode.

Pins
====

===== ============== ===================================================
Pin   Signal         Use
===== ============== ===================================================
PA8   RXD1           Console, P1 header pin 1
PA9   TXD1           Console, P1 header pin 2 (pin 3 is GND)
PA15  SM16824_IO     SM16824E DIN (20 mA push-pull); its R, G, B, W
                     outputs drive the yellow, violet, red and IR dies
PA5   ADC_IN (AIN1)  Photodiode amplifier output; brighter reads lower
PB7   SW_1           Analog switch: photodiode matrix to the amplifier
PA10  ROW_A0..A3     Row 74HC4067 address S0..S3 (PA10..PA13)
PB12  COL_A0..A3     Column 74HC4067 address S0..S3 (PB12..PB15)
PB22  BOOT           P6: short to GND while plugging in USB for the ISP
PB23  SYS_RUN        LED; a GPIO only with RESET_EN off, not used
===== ============== ===================================================

Devices
=======

The console is ``/dev/ttyS0`` (UART1, 115200 8N1).  ``board_late_initialize()``
registers:

- ``/dev/pdmatrix0``: hardware-timer (TMR0) driven asynchronous photodiode
  matrix scanner (``CONFIG_VSAI_FACEMASK_PDMATRIX``, default 3x3 at 100 Hz;
  scalable up to 16x16, e.g. 10x10 for the 100-LED production mask)
- ``/dev/leds0``: SM16824E chain as an RGBW ws2812 device
  (``CONFIG_WS2812_LED_COUNT``, 1 chip on the test board, 2 for Left/Right
  banks; each 32-bit pixel ``0xWWRRGGBB`` sets IR, yellow, violet and red)
- the BLE controller, with ``CONFIG_CH59X_BLE``

For the 100-LED mask (a 10x10 photodiode matrix and two SM16824E) set
``CONFIG_VSAI_FACEMASK_PD_ROWS`` and ``CONFIG_VSAI_FACEMASK_PD_COLS`` to 10
and ``CONFIG_WS2812_LED_COUNT`` to 2; ``mask_test`` and its web page follow
the geometry and chain length reported by the drivers.  Other mux wiring
only changes ``PD_ROW_*`` / ``PD_COL_*`` in ``src/vsai-facemask.h``.

Configurations
==============

nsh
---

NSH on the console.

mask_test
---------

The board test from ``apps/examples/mask_test``, started directly (no NSH).
A BLE peripheral named ``CH592 NuttX``:

- characteristic 0xFFF1 (service 0xFFF0) takes two bytes, colour and level:
  colour 1..4 lights the mask yellow, violet, red or IR at level 0..255,
  anything else turns it off;
- characteristic 0xFFF2 notifies all photodiodes as raw 12-bit ADC codes,
  chunked into ``<= 20``-byte packets ``{seq, offset, code[1..12]}``; the
  codes are a little-endian bit stream, code i in bits 12i..12i+11 (paced
  up to 50 packets/s: 50 Hz for 3x3, ~5.6 Hz for 10x10);
- characteristic 0xFFF3 (read) reports the 6-byte matrix descriptor
  ``{rows, cols, rate_dhz LE, full_scale_mv LE}``; a code reads
  ``code * full_scale_mv / 4096`` mV.

``apps/examples/mask_test/web/index.html`` drives it from Chrome or Edge over
Web Bluetooth (serve it from localhost or https) and plots every photodiode
channel simultaneously.

Building
========

.. code:: console

   $ ./tools/configure.sh vsai-facemask:mask_test
   $ make CROSSDEV=riscv64-zephyr-elf-

Flashing
========

Flash ``nuttx.hex`` with WCHISPTool: short P6 (PB22) to GND while plugging
in USB to enter the bootloader.
