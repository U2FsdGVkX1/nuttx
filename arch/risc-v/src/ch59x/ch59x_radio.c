/****************************************************************************
 * arch/risc-v/src/ch59x/ch59x_radio.c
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

/****************************************************************************
 * CH59x radio, 1M PHY, polled.
 *
 * WCH does not document these registers.  The sequences follow WCH's own
 * libCH59xBLE.a (BLE_RegInit, LLE/RFEND/BB_DevInit, RFEND_TXCtune,
 * ll_advertise_tx, BLE_SetPHYTxMode, ll_tx_wait_finish,
 * ble_ll_hw_api_shut), read from its disassembly; most magic numbers are
 * unexplained.  ch32fun's iSLER.h and ch32-rs/wchble helped name the
 * registers.
 ****************************************************************************/

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>

#include <stdbool.h>
#include <stdint.h>

#include "chip.h"
#include "ch59x_radio.h"

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/* Baseband, link layer engine and RF front end; byte offsets as in the
 * WCH library.
 */

#define BB(off)     (*(volatile uint32_t *)(CH59X_BB_BASE + (off)))
#define LLE(off)    (*(volatile uint32_t *)(CH59X_LLE_BASE + (off)))
#define RF(off)     (*(volatile uint32_t *)(CH59X_RF_BASE + (off)))

#define BB_CTRL     BB(0x00)  /* 0..6 channel, 7 2M PHY, 8..9 direction,
                               * 23 TX enable (init) */
#define BB_CRC_INIT BB(0x04)
#define BB_AA       BB(0x08)
#define BB_ARM      BB(0x2c)  /* 0..1 arm, 25..30 TX power */
#define BB_STATUS   BB(0x38)  /* 5 CRC error, 6 access address matched */
#define LLE_CMD     LLE(0x00) /* 2 = TX, bit 3 = stop */
#define LLE_IRQ     LLE(0x08) /* Status, write 1 to clear */
#define LLE_MODE    LLE(0x50)

/* Counts down at 2 MHz.  WCH reloads it with its interrupt (LLE_IRQ bit 17)
 * masked and cleared; we poll the counter, so plain writes do.
 */

#define LLE_WINDOW  LLE(0x64)
#define LLE_TX_BUF  LLE(0x78)
#define RF_TUNE     RF(0x04)
#define RF_FE       RF(0x08)

/* Maximum on-air payload accepted by ch59x_radio_events() on sync */

#define RADIO_MAX_RX_LEN 37

/****************************************************************************
 * Public Data
 ****************************************************************************/

/* RX DMA target: header, up to 255 bytes payload, status trailer */

aligned_data(4) uint8_t g_radio_rxbuf[264];

/****************************************************************************
 * Private Data
 ****************************************************************************/

/* The window is reloaded once per reception, at the address match */

static bool g_synced;

/****************************************************************************
 * Private Functions
 ****************************************************************************/

static int tune_div(int n, int d)
{
  return d ? n / d : -1; /* What the RISC-V div in the library gives for 0 */
}

/* Write 4-bit entry i of the VCO table at RF offset base */

static void tab_set(uint32_t base, int i, int v)
{
  uint32_t shift = (i % 8) * 4;
  uint32_t off = base + (i / 8) * 4;

  RF(off) = (RF(off) & ~(0xfu << shift)) | ((v & 0xf) << shift);
}

static void wait_tune(void)
{
  LLE_WINDOW = 8000;
  while ((~RF(0x90) & ((1 << 25) | (1 << 26))) && LLE_WINDOW)
    {
    }
}

/* RFEND_TXCtune: measure the VCO at 2401/2480/2440 MHz, interpolate the
 * rest.
 */

static void tx_ctune(void)
{
  static const uint8_t band[3] =
  {
    0xbf, 0xe7, 0xd3
  };

  int co[3];
  int ga[3];
  int co_lo;
  int co_hi;
  int ga_lo;
  int ga_hi;
  int i;

  RF_TUNE |= 1 << 4;

  for (i = 0; i < 3; i++)
    {
      RF_TUNE &= ~(1 << 0);
      RF(0x38) = (RF(0x38) & 0xfffe00ff) | (band[i] << 8);
      RF_TUNE |= 1 << 0;
      wait_tune();
      co[i] = RF(0x90) & 0x3f;
      ga[i] = (RF(0x94) >> 10) & 0x7f;
    }

  co_lo = co[0] - co[2];
  co_hi = co[2] - co[1];
  ga_lo = ga[0] - ga[2];
  ga_hi = ga[2] - ga[1];

  for (i = 0; i < 82; i++)
    {
      tab_set(0xa0, i, i < 40 ? co_lo * (39 - i) / 39 :
                                co_hi * (i - 39) / 40);
    }

  for (i = 0; i < 10; i++)
    {
      tab_set(0xc8, 2 + i, tune_div(ga_hi * (10 - i), co_hi) | 8);
    }

  tab_set(0xc8, 12, 0);
  for (i = 1; i <= 10; i++)
    {
      tab_set(0xc8, 12 + i, tune_div(ga_lo * i, co_lo));
    }

  RF_TUNE &= ~((1 << 4) | (1 << 0));
  RF(0x28) |= 1 << 12;
  RF(0x2c) |= 1 << 4;
  RF(0x38) = (RF(0x38) & 0x80ffffc0) | (ga[2] << 24) | co[2];
}

/* RFEND_RXFilter + RFEND_RXAdc */

static void rx_tune(void)
{
  RF(0x50) &= ~(1 << 16);
  RF(0x0c) &= ~(1 << 4);
  RF(0x0c) |= 1 << 4;
  RF_TUNE |= 1 << 12;
  LLE_WINDOW = 100;
  while (LLE_WINDOW && !(RF(0x9c) & (1 << 8)))
    {
    }

  RF(0x50) = (RF(0x50) & ~0x1f) | (1 << 16) | (RF(0x9c) & 0x1f);
  RF_FE &= ~(1 << 21);

  RF(0x0c) &= ~(1 << 8);
  RF_TUNE &= ~(1 << 16);
  RF(0x0c) |= 1 << 8;
  RF_TUNE |= 1 << 16;
}

/* Select the channel, 1M PHY (BB_CTRL bit 7 off; the rest of the 1M setup,
 * BB 0x18 and 0x13, is the reset value) and the LLE mode, then restart
 * the synthesizer.
 */

static always_inline_function void tune(uint8_t chan, uint32_t mode)
{
  BB_CTRL = (BB_CTRL & ~0x3ff) | 0x200 | chan;
  RF_FE |= 0x330000;
  LLE_MODE = mode;
  RF_TUNE &= ~(1 << 8);
  __asm__ __volatile__("nop\n nop");
  RF_TUNE |= 1 << 8;
}

/****************************************************************************
 * Public Functions
 ****************************************************************************/

/****************************************************************************
 * Name: ch59x_radio_init
 *
 * Description:
 *   Checked against the reset values read on a CH592F: every write here
 *   changes bits.  The LLE timing pairs at 0x14..0x4c power up random.
 *
 ****************************************************************************/

void ch59x_radio_init(void)
{
  /* LLE_DevInit (non-negative TX power) */

  LLE(0x14) = 0x8c;
  LLE(0x44) = 0x8c;
  LLE(0x1c) = 0x76;
  LLE(0x4c) = 0x76;
  LLE(0x24) = 0x8c;
  LLE(0x2c) = 0x6e;
  LLE(0x34) = 0x8c;
  LLE(0x3c) = 0x6e;
  *(volatile uint16_t *)(CH59X_LLE_BASE + 0x06) = 0x78;
  LLE(0x54) = 0x14;
  LLE(0x7c) = (uint32_t)g_radio_rxbuf;  /* RX DMA */
  LLE(0x04) |= 1 << 0;                  /* RX right after TX, and back */

  /* RFEND_DevInit, fields of one register merged into one write */

  RF(0x28) = 0x480;
  RF(0x3c) = (RF(0x3c) & 0x18ff0fff) | 0x42005000;
  RF(0x54) = (RF(0x54) & ~0xf) | 9;
  RF(0x30) = (RF(0x30) & 0x8fffffff) | 0x10077700;
  RF(0x4c) &= ~7;

  /* BB_DevInit (TX power <= 26) */

  BB(0x34) = 0x50;
  BB_ARM |= 0x15 << 25;                 /* LL_TX_POWEER_0_DBM */
  RF(0x5c) = (RF(0x5c) & 0xf888ffff) | 0x01000000;
  BB(0x3c) = 0x2020c;
  BB(0x10) = (BB(0x10) & ~0x3f) | 0xe;

  /* BLE_RegInit calibration */

  ch59x_radio_recal();
}

/****************************************************************************
 * Name: ch59x_radio_recal
 *
 * Description:
 *   Re-run the VCO and RX filter calibration (WCH BLE_RegInit).  Must be
 *   called while the radio is idle to track temperature drift.
 *
 ****************************************************************************/

void ch59x_radio_recal(void)
{
  BB_CTRL = (BB_CTRL & ~0x300) | (1 << 23) | (1 << 7) | 0x200;
  RF_FE |= 0x330000;
  LLE_MODE = 0x30558;
  tx_ctune();
  RF_TUNE |= 1 << 8;                    /* RFEND_TXFtune */
  rx_tune();

  ch59x_radio_stop();
}

/* Everything below can run between a received packet and the reply, so it
 * lives in RAM: flash wait states would eat into the 150 us.
 */

/****************************************************************************
 * Name: ch59x_radio_stop
 *
 * Description:
 *   ble_ll_hw_api_shut; the link layer stops the radio after every packet.
 *
 ****************************************************************************/

void __ramfunc__ ch59x_radio_stop(void)
{
  LLE_CMD |= 1 << 3;
  BB_CTRL = (BB_CTRL & ~0x300) | 0x100;
  RF_FE &= 0xffcdffff;
  LLE_MODE = 0x30000;
}

/****************************************************************************
 * Name: ch59x_radio_tx
 *
 * Description:
 *   ll_advertise_tx + ll_tx_wait_finish
 *
 ****************************************************************************/

void __ramfunc__ ch59x_radio_tx(uint8_t chan, const uint8_t *pdu)
{
  tune(chan, 0x30258);
  BB_AA = 0x8e89bed6;
  BB_CRC_INIT = 0x555555;
  ch59x_radio_reply(pdu);
  LLE_IRQ = 0xf;  /* Stale completions */
  LLE_CMD = 2;
}

/****************************************************************************
 * Name: ch59x_radio_rx_after_tx
 *
 * Description:
 *   lleIrqHandler on TX done, then ll_tx_wait_finish(1); WCH waits 223 us.
 *
 ****************************************************************************/

void __ramfunc__ ch59x_radio_rx_after_tx(void)
{
  g_synced = false;
  BB_ARM = (BB_ARM & ~3) | 1;
  LLE_WINDOW = 2 * 300;
}

/****************************************************************************
 * Name: ch59x_radio_rx
 *
 * Description:
 *   The receive part of ll_slave_process
 *
 ****************************************************************************/

void __ramfunc__ ch59x_radio_rx(uint8_t chan, uint32_t aa,
                                uint32_t crc_init, uint32_t window_us)
{
  g_synced = false;
  BB_ARM = (BB_ARM & ~3) | 1;
  BB_AA = aa;
  BB_CRC_INIT = crc_init;
  LLE_WINDOW = 2 * window_us;
  LLE_IRQ = 0xf;
  LLE_CMD = 1;
  tune(chan, 0x30158);
}

/****************************************************************************
 * Name: ch59x_radio_reply
 *
 * Description:
 *   As in ll_slave_process after the reply is built: the hardware sends it
 *   at T_IFS.
 *
 ****************************************************************************/

void __ramfunc__ ch59x_radio_reply(const uint8_t *pdu)
{
  LLE_TX_BUF = (uint32_t)pdu;
  LLE_WINDOW = 16 * (pdu[1] + 10) + 316;
  BB_ARM &= ~3;
}

/****************************************************************************
 * Name: ch59x_radio_events
 ****************************************************************************/

uint32_t __ramfunc__ ch59x_radio_events(void)
{
  uint32_t status = LLE_IRQ;
  uint32_t ev = 0;

  /* BB_IRQLibHandler: on address match give the window the whole packet */

  if ((BB_STATUS & (1 << 6)) && !g_synced)
    {
      BB_STATUS = 0x60;
      LLE_WINDOW = 16 * (RADIO_MAX_RX_LEN + 5) + 60;
      g_synced = true;
      ev |= RADIO_SYNC;
    }

  /* Bits 0..3 mark the end of a step, and which bit depends on the step's
   * place in the automatic TX/RX sequence (TX then RX ends the RX with bit
   * 3).  They are cleared before every step, so any of them means the
   * current one ended.
   */

  if (status & 0xf)
    {
      LLE_IRQ = status & 0xf;
      ev |= RADIO_DONE;
    }
  else if (LLE_WINDOW == 0)
    {
      ev |= RADIO_TIMEOUT;
    }

  return ev;
}

/****************************************************************************
 * Name: ch59x_radio_crc_ok
 ****************************************************************************/

bool __ramfunc__ ch59x_radio_crc_ok(void)
{
  return !(BB_STATUS & (1 << 5));
}
