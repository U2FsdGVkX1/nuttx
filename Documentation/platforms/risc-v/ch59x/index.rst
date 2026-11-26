=========
WCH CH59x
=========

The CH592 is a Bluetooth LE MCU built around WCH's QingKe V4C core
(RV32IMAC) with the PFIC interrupt controller, 26 KB SRAM and 448 KB flash.
NuttX runs it at 60 MHz from the PLL.

Peripheral Support
==================

========== ======= =====================================================
Peripheral Support Notes
========== ======= =====================================================
PFIC       Yes     Direct mode: every trap enters ``__trap_vec``; IRQ =
                   ``RISCV_IRQ_ASYNC`` + PFIC vector number
SysTick    Yes     64-bit counter at HCLK, the oneshot timer behind the
                   alarm (tick or tickless)
UART1      Yes     Default pins, RXD1 = PA8, TXD1 = PA9; 8N1
GPIO       Yes     Push-pull output (5/20 mA), masked port writes
ADC        Yes     12-bit, 3.2 MHz, 0 dB gain (2.1 V full scale), rough
                   offset calibration; polled from kernel code
BLE        Yes     Experimental controller, see below
Others     No
========== ======= =====================================================

BLE Controller
==============

``CONFIG_CH59X_BLE`` adds a controller for the NuttX Bluetooth host:
``ch59x_ble_initialize()`` returns it, and the board passes it to
``bt_driver_register()``.  It supports legacy advertising with scan
responses and one peripheral connection on the 1M PHY, without encryption,
with 27-byte PDUs and MD-bit multi-packet chaining per connection event.
WCH does not document the radio; ``ch59x_radio.c`` follows the register
sequences of WCH's ``libCH59xBLE.a``, including periodic RF recalibration.

The link layer runs in a kernel thread at the highest priority.  In a
connection it waits for packet sync with interrupts enabled and only masks
interrupts during each short RX-to-TX T_IFS turnaround; each advertising
channel (about 1 ms) runs with interrupts masked.  It sleeps until shortly
before each
connection event, so the system tick must be fine: use
``CONFIG_SCHED_TICKLESS`` (100 us ticks) as the board configurations do.

Code that must not wait on flash (the radio timing) is placed in
``.ramfunc`` (``CONFIG_ARCH_RAMFUNCS``), which the linker script keeps in
``.data``.

Toolchain
=========

Any RISC-V GCC with an ``rv32imac`` / ``ilp32`` multilib, for example the
xPack ``riscv-none-elf-gcc`` or the Zephyr SDK's (pass
``CROSSDEV=riscv64-zephyr-elf-`` to make).

Supported Boards
================

.. toctree::
   :glob:
   :maxdepth: 1

   boards/*/*
