/****************************************************************************
 * arch/risc-v/src/ch59x/ch59x_radio.h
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

#ifndef __ARCH_RISCV_SRC_CH59X_CH59X_RADIO_H
#define __ARCH_RISCV_SRC_CH59X_CH59X_RADIO_H

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>

#include <stdbool.h>
#include <stdint.h>

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/* Bits of ch59x_radio_events() */

#define RADIO_DONE    (1 << 0)  /* The current RX or TX step ended */
#define RADIO_SYNC    (1 << 1)  /* Access address matched: a packet comes */
#define RADIO_TIMEOUT (1 << 2)  /* The window ran out */

/****************************************************************************
 * Public Data
 ****************************************************************************/

/* Received PDU: header, length, payload */

extern uint8_t g_radio_rxbuf[];

/****************************************************************************
 * Public Function Prototypes
 ****************************************************************************/

/* The radio of the BLE driver: 1M PHY, polled, one packet at a time plus
 * the automatic reply or listen that follows it.  PDUs are header, length
 * and payload, read by DMA, so they must stay in RAM.
 */

void ch59x_radio_init(void);
void ch59x_radio_recal(void);

/* Send an advertising PDU */

void ch59x_radio_tx(uint8_t chan, const uint8_t *pdu);

/* After TX done: listen for a reply that starts T_IFS later */

void ch59x_radio_rx_after_tx(void);

/* Listen on a data channel for up to window_us */

void ch59x_radio_rx(uint8_t chan, uint32_t aa, uint32_t crc_init,
                    uint32_t window_us);

/* After RX done: send pdu T_IFS after the received packet */

void ch59x_radio_reply(const uint8_t *pdu);

/* Events since the last call */

uint32_t ch59x_radio_events(void);
bool ch59x_radio_crc_ok(void);
void ch59x_radio_stop(void);

#endif /* __ARCH_RISCV_SRC_CH59X_CH59X_RADIO_H */
