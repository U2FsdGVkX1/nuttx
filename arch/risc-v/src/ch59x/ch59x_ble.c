/****************************************************************************
 * arch/risc-v/src/ch59x/ch59x_ble.c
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
 * Minimal BLE controller: legacy advertising with scan responses and one
 * peripheral connection (1M PHY, channel selection #1, no encryption,
 * 27-byte PDUs, MD multi-packet chaining per connection event, periodic
 * RF recalibration).  HCI commands are answered synchronously in ble_send().
 *
 * A kernel thread at the highest priority runs every radio event.  In a
 * connection, long RX listen windows poll with interrupts enabled, and
 * interrupts are masked only from access-address sync through the T_IFS
 * reply of each packet.  Each advertising channel (TX, the reply window
 * and any SCAN_RSP, about 1 ms) runs with interrupts masked.
 ****************************************************************************/

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>

#include <endian.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <errno.h>
#include <sys/param.h>

#include <nuttx/arch.h>
#include <nuttx/compiler.h>
#include <nuttx/debug.h>
#include <nuttx/irq.h>
#include <nuttx/clock.h>
#include <nuttx/kthread.h>
#include <nuttx/semaphore.h>
#include <nuttx/wireless/bluetooth/bt_driver.h>
#include <nuttx/wireless/bluetooth/bt_hci.h>

#include "riscv_internal.h"
#include "chip.h"
#include "ch59x_ble.h"
#include "ch59x_radio.h"
#include "hardware/ch59x_pfic.h"

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

#define CYCLES_PER_US (CH59X_HCLK_FREQUENCY / USEC_PER_SEC)
#define US(us)        ((uint32_t)(us) * CYCLES_PER_US)
#define LEAD_US       200  /* Start listening this early: radio ramp-up */
#define CONN_HANDLE   0    /* The only connection */

/* The host splits its data into PDUs of ACL_MTU and has at most ACL_NPKTS
 * of them in the controller (LE Read Buffer Size).
 */

#define ACL_MTU            27
#define ACL_NPKTS          CONFIG_CH59X_BLE_ACL_NPKTS
#define MAX_PKTS_PER_EVENT CONFIG_CH59X_BLE_MAX_PKTS_PER_EVENT
#define RECAL_PERIOD_S     CONFIG_CH59X_BLE_RECAL_PERIOD_S

/* HCI error codes bt_hci.h lacks */

#define BT_HCI_ERR_UNKNOWN_CONN_ID          0x02
#define BT_HCI_ERR_UNSUPP_FEATURE_PARAM_VAL 0x11
#define BT_HCI_ERR_LOCALHOST_TERM_CONN      0x16
#define BT_HCI_ERR_CONN_FAIL_TO_ESTAB       0x3e

#define CTRL_SEND(...) \
  do \
    { \
      const uint8_t _p[] = \
      { \
        __VA_ARGS__ \
      }; \
      ctrl_send(_p, sizeof(_p)); \
    } \
  while (0)

/****************************************************************************
 * Private Types
 ****************************************************************************/

/* On-air Link Layer PDU payloads (little-endian) */

begin_packed_struct struct ll_connect_ind_s
{
  uint8_t inita[6];
  uint8_t adva[6];
  uint32_t aa;
  uint8_t crc_init[3];
  uint8_t win_size;
  uint16_t win_offset;
  uint16_t interval;
  uint16_t latency;
  uint16_t timeout;
  uint8_t chm[5];
  uint8_t hop_sca;
} end_packed_struct;

begin_packed_struct struct ll_conn_update_ind_s
{
  uint8_t win_size;
  uint16_t win_offset;
  uint16_t interval;
  uint16_t latency;
  uint16_t timeout;
  uint16_t instant;
} end_packed_struct;

begin_packed_struct struct ll_chan_map_ind_s
{
  uint8_t chm[5];
  uint16_t instant;
} end_packed_struct;

struct ble_adv_s
{
  /* Header, length, AdvA, data; the radio reads them by DMA */

  aligned_data(4) uint8_t pdu[2 + 6 + 31];
  aligned_data(4) uint8_t rsp[2 + 6 + 31];  /* SCAN_RSP */
  uint16_t interval;                        /* 0.625 ms */
  bool on;
};

struct ble_slot_s
{
  aligned_data(4) uint8_t pdu[2 + ACL_MTU];
  bool acl;        /* Host data: complete it when acknowledged */
  bool terminate;  /* LL_TERMINATE_IND: close once acknowledged */
};

struct ble_conn_s
{
  bool on;
  uint32_t aa;
  uint32_t crc_init;
  uint16_t interval;        /* 1.25 ms */
  uint16_t latency;         /* Events */
  uint16_t timeout;         /* 10 ms */
  uint8_t sca;
  bt_addr_le_t peer;
  uint8_t chm[5];
  uint8_t used[37];
  uint8_t n_used;
  uint8_t hop;
  uint8_t unmapped;
  uint16_t counter;
  uint32_t anchor;          /* Cycle count the central's packet is due */
  uint32_t win_us;          /* Transmit window, until the first packet */
  uint32_t last_anchor;     /* Last access address match */
  uint32_t last_ok;         /* Last packet with a good CRC */
  bool established;
  uint8_t sn;
  uint8_t nesn;

  /* Set by exchange(); t_sync != 0: the first packet's access address hit */

  bool rx_pending;
  bool term_acked;
  uint8_t acl_done;
  uint32_t t_sync;
  uint32_t event_end;

  /* Transmit: cur is on air until acknowledged; NULL sends an empty PDU */

  struct ble_slot_s slot[2];
  struct ble_slot_s *cur;
  struct ble_slot_s *next;
  uint8_t ctrl[2][2 + 9];   /* Queued LL control PDUs */
  uint8_t n_ctrl;

  /* Procedures waiting for their instant */

  bool upd_pending;
  bool map_pending;
  bool upd_report;
  struct ll_conn_update_ind_s upd;
  struct ll_chan_map_ind_s map;
  uint8_t term_req;
  uint8_t term_by_peer;
  uint32_t missed;
  uint32_t crc_errors;
};

/* Parameters of the HCI commands handled, and of their Command Complete */

union hci_cp_u
{
  struct bt_hci_cp_le_set_adv_parameters_s adv_params;
  struct bt_hci_cp_le_set_adv_data_s adv_data;
  struct bt_hci_cp_le_set_scan_rsp_data_s scan_rsp_data;
  struct bt_hci_cp_le_set_adv_enable_s adv_enable;
  struct bt_hci_cp_disconnect_s disconnect;
};

union hci_rp_u
{
  uint8_t status;
  struct bt_hci_rp_read_local_version_info_s version;
  struct bt_hci_rp_read_local_features_s features;
  struct bt_hci_rp_le_read_local_features_s le_features;
  struct bt_hci_rp_le_read_buffer_size_s le_buffer_size;
  struct bt_hci_rp_read_bd_addr_s bd_addr;
};

/****************************************************************************
 * Private Function Prototypes
 ****************************************************************************/

static int ble_open(struct bt_driver_s *dev);
static int ble_send(struct bt_driver_s *dev, enum bt_buf_type_e type,
                    void *data, size_t len);

/****************************************************************************
 * Private Data
 ****************************************************************************/

static struct bt_driver_s g_ble_dev =
{
  .open = ble_open,
  .send = ble_send,
};

static sem_t g_wake = SEM_INITIALIZER(0);

static struct ble_adv_s g_adv =
{
  .pdu      =
  {
    0x2, 6
  },
  .rsp      =
  {
    0x4, 6
  },
  .interval = 160,
};

/* Snapshot of g_adv used by the radio DMA in adv_event() */

static struct ble_adv_s g_adv_tx;

static aligned_data(4) uint8_t g_empty_pdu[2] =
{
  1, 0
};

static struct ble_conn_s g_conn;

/* Host packets waiting for a slot: ring buffer with explicit wraparound */

static uint8_t g_acl_tx[ACL_NPKTS][2 + ACL_MTU];
static uint8_t g_acl_head;
static uint8_t g_acl_tail;
static uint8_t g_acl_count;

/* Periodic RF recalibration timestamp */

#if RECAL_PERIOD_S > 0
static clock_t g_last_recal_tick;
#endif

/****************************************************************************
 * Private Functions
 ****************************************************************************/

static always_inline_function uint32_t cycles(void)
{
  return getreg32(CH59X_SYSTICK_CNTL);
}

static always_inline_function bool reached(uint32_t t)
{
  return (int32_t)(cycles() - t) >= 0;
}

/* Sleep until shortly before t, then spin: the sleep may end up to one
 * tick early or an interrupt latency late.
 */

static void sleep_until(uint32_t t)
{
  int32_t us = (int32_t)(t - cycles()) / CYCLES_PER_US;

  us -= 300 + CONFIG_USEC_PER_TICK;
  if (us > 0)
    {
      nxsched_usleep(us);
    }

  while (!reached(t))
    {
    }
}

/* HCI events to the host, which copies them */

static void hci_event(uint8_t evt, const void *params, uint8_t len)
{
  uint8_t buf[sizeof(struct bt_hci_evt_hdr_s) + 32];
  struct bt_hci_evt_hdr_s *hdr = (struct bt_hci_evt_hdr_s *)buf;

  DEBUGASSERT(len <= sizeof(buf) - sizeof(*hdr));
  hdr->evt = evt;
  hdr->len = len;
  memcpy(hdr + 1, params, len);
  g_ble_dev.receive(&g_ble_dev, BT_EVT, buf, sizeof(*hdr) + len);
}

static void le_meta(uint8_t subevent, const void *data, uint8_t len)
{
  uint8_t buf[1 + 31];

  buf[0] = subevent;
  memcpy(&buf[1], data, len);
  hci_event(BT_HCI_EVT_LE_META_EVENT, buf, 1 + len);
}

static void cmd_complete(uint16_t op, const union hci_rp_u *rp, uint8_t len)
{
  uint8_t buf[sizeof(struct hci_evt_cmd_complete_s) + sizeof(*rp)];
  struct hci_evt_cmd_complete_s *ev = (struct hci_evt_cmd_complete_s *)buf;

  ev->ncmd   = 1;
  ev->opcode = op;
  memcpy(ev + 1, rp, len);
  hci_event(BT_HCI_EVT_CMD_COMPLETE, buf, sizeof(*ev) + len);
}

/* Give the host its buffer credits back: for packets acknowledged, and for
 * the ones a disconnection dropped (the host does not count those).
 */

static void acl_completed(uint8_t n)
{
  uint8_t buf[sizeof(struct bt_hci_evt_num_completed_packets_s) +
              sizeof(struct bt_hci_handle_count_s)];
  struct bt_hci_evt_num_completed_packets_s *ev =
    (struct bt_hci_evt_num_completed_packets_s *)buf;

  ev->num_handles = 1;
  ev->h[0].handle = CONN_HANDLE;
  ev->h[0].count  = n;
  hci_event(BT_HCI_EVT_NUM_COMPLETED_PACKETS, buf, sizeof(buf));
}

/* Channel selection algorithm #1 */

static void set_chm(const uint8_t *chm)
{
  int i;

  memcpy(g_conn.chm, chm, 5);
  g_conn.n_used = 0;
  for (i = 0; i < 37; i++)
    {
      if (chm[i / 8] & (1 << (i % 8)))
        {
          g_conn.used[g_conn.n_used++] = i;
        }
    }
}

static uint8_t next_channel(void)
{
  g_conn.unmapped = (g_conn.unmapped + g_conn.hop) % 37;
  if ((g_conn.chm[g_conn.unmapped / 8] & (1 << (g_conn.unmapped % 8))) ||
      g_conn.n_used == 0)
    {
      return g_conn.unmapped;
    }

  return g_conn.used[g_conn.unmapped % g_conn.n_used];
}

/* Copy helper in RAM so exchange() never touches flash during T_IFS */

static void __ramfunc__ ram_copy(uint8_t *dst, const uint8_t *src, size_t n)
{
  size_t i;

  for (i = 0; i < n; i++)
    {
      dst[i] = src[i];
    }
}

/* Fill g_conn.next from RAM-resident queues (called with interrupts off) */

static void __ramfunc__ prepare_next_ram(void)
{
  struct ble_slot_s *s = g_conn.cur == &g_conn.slot[0] ?
                         &g_conn.slot[1] : &g_conn.slot[0];
  const uint8_t *p;

  if (g_conn.next != NULL)
    {
      return;
    }

  if (g_conn.n_ctrl != 0)
    {
      p = g_conn.ctrl[0];
      ram_copy(s->pdu, p, 2 + p[1]);
      s->acl = false;
      s->terminate = p[2] == 0x02;
      g_conn.n_ctrl--;
      ram_copy(g_conn.ctrl[0], g_conn.ctrl[1], sizeof(g_conn.ctrl[1]));
    }
  else
    {
      if (g_acl_count == 0)
        {
          return;
        }

      p = g_acl_tx[g_acl_tail];
      if (++g_acl_tail >= ACL_NPKTS)
        {
          g_acl_tail = 0;
        }

      g_acl_count--;
      ram_copy(s->pdu, p, 2 + p[1]);
      s->acl = true;
      s->terminate = false;
    }

  g_conn.next = s;
}

/* Poll the radio until the current step ends or, if until holds
 * RADIO_SYNC, until its access address matches.  Returns the RADIO_SYNC
 * and RADIO_DONE events seen then, or 0 if the window ran out or limit_us
 * passed (a stuck radio must not hang us with interrupts disabled).  With
 * capture_sync, the access address match time goes to t_sync.
 */

static uint32_t __ramfunc__ ll_wait(uint32_t limit_us, uint32_t until,
                                    bool capture_sync)
{
  uint32_t end = cycles() + US(limit_us);
  uint32_t ev;

  do
    {
      ev = ch59x_radio_events();
      if (capture_sync && (ev & RADIO_SYNC) && g_conn.t_sync == 0)
        {
          g_conn.t_sync = cycles();
        }

      if (ev & (until | RADIO_DONE))
        {
          return ev & (RADIO_SYNC | RADIO_DONE);
        }

      if (ev & RADIO_TIMEOUT)
        {
          return 0;
        }
    }
  while (!reached(end));

  return 0;
}

/* One channel of an advertising event; true when a CONNECT_IND arrived */

static bool __ramfunc__ adv_channel(uint8_t ch)
{
  const uint8_t *rx = g_radio_rxbuf;
  uint8_t type = g_adv_tx.pdu[0] & 0xf;
  int i;

  ch59x_radio_tx(ch, g_adv_tx.pdu);
  if (!ll_wait(2000, RADIO_DONE, false) ||
      type == 0x2)  /* ADV_NONCONN_IND: no answer */
    {
      goto stop;
    }

  g_conn.t_sync = 0;
  ch59x_radio_rx_after_tx();
  if (!ll_wait(1000, RADIO_DONE, true) || g_conn.t_sync == 0)
    {
      goto stop;
    }

  /* Only requests for us: AdvA and its type (RxAdd) must match */

  if (!ch59x_radio_crc_ok() ||
      (rx[0] >> 7) != ((g_adv_tx.pdu[0] >> 6) & 1))
    {
      goto stop;
    }

  for (i = 0; i < 6; i++)
    {
      if (rx[8 + i] != g_adv_tx.pdu[2 + i])
        {
          goto stop;
        }
    }

  if ((rx[0] & 0xf) == 0x3 && rx[1] == 12)  /* SCAN_REQ */
    {
      ch59x_radio_reply(g_adv_tx.rsp);
      ll_wait(1000, RADIO_DONE, false);
    }
  else if ((rx[0] & 0xf) == 0x5 &&
           rx[1] == sizeof(struct ll_connect_ind_s) && type == 0x0)
    {
      /* CONNECT_IND */

      ch59x_radio_stop();
      return true;
    }

stop:
  ch59x_radio_stop();
  return false;
}

static void report_connection(void)
{
  struct bt_hci_evt_le_conn_complete_s ev =
  {
    .handle         = CONN_HANDLE,
    .role           = BT_HCI_ROLE_SLAVE,
    .peer_addr      = g_conn.peer,
    .interval       = g_conn.interval,
    .latency        = g_conn.latency,
    .supv_timeout   = g_conn.timeout,
    .clock_accuracy = g_conn.sca,
  };

  le_meta(BT_HCI_EVT_LE_CONN_COMPLETE, &ev, sizeof(ev));
}

static void report_update(void)
{
  struct bt_hci_evt_le_conn_update_s ev =
  {
    .handle   = CONN_HANDLE,
    .interval = g_conn.interval,
    .latency  = g_conn.latency,
    .timeout  = g_conn.timeout,
  };

  le_meta(BT_HCI_EVT_LE_CONN_UPDATE_COMPLETE, &ev, sizeof(ev));
}

static void conn_start(void)
{
  const uint8_t *rx = g_radio_rxbuf;
  const struct ll_connect_ind_s *ind =
    (const struct ll_connect_ind_s *)&rx[2];
  irqstate_t flags;
  uint32_t t_sync = g_conn.t_sync;
  uint32_t end;

  flags = enter_critical_section();
  memset(&g_conn, 0, sizeof(g_conn));
  g_conn.peer.type = (rx[0] >> 6) & 1;
  memcpy(g_conn.peer.val, ind->inita, sizeof(ind->inita));
  g_conn.aa = le32toh(ind->aa);
  g_conn.crc_init = ind->crc_init[0] | ind->crc_init[1] << 8 |
                    ind->crc_init[2] << 16;
  g_conn.interval = le16toh(ind->interval);
  g_conn.latency = le16toh(ind->latency);
  g_conn.timeout = le16toh(ind->timeout);
  set_chm(ind->chm);
  g_conn.hop = ind->hop_sca & 0x1f;
  g_conn.sca = ind->hop_sca >> 5;

  /* t_sync is at the end of the access address.  The transmit window
   * opens 1.25 ms + WinOffset after the end of the CONNECT_IND.
   */

  end = t_sync + US(8 * (2 + sizeof(*ind) + 3));
  g_conn.anchor = end + US(1250 * (1 + le16toh(ind->win_offset)));
  g_conn.win_us = 1250 * ind->win_size;
  g_conn.last_anchor = end;
  g_conn.last_ok = end;
  g_conn.on = true;
  g_adv.on = false;
  leave_critical_section(flags);

  /* The connection is created; if it fails to be established, it is
   * closed with BT_HCI_ERR_CONN_FAIL_TO_ESTAB like any other.
   */

  report_connection();

  wlinfo("CONNECT_IND: interval %u latency %u timeout %u hop %u sca %u\n",
         g_conn.interval, g_conn.latency, g_conn.timeout, g_conn.hop,
         g_conn.sca);
}

/* Receive the central's packet(s) and answer them using MD chaining;
 * interrupts are only masked from access-address sync through each reply.
 */

static bool __ramfunc__ exchange(uint8_t ch, uint32_t window_us)
{
  bool any_ok = false;
  int pkt;

  g_conn.rx_pending = false;
  g_conn.term_acked = false;
  g_conn.acl_done = 0;

  for (pkt = 0; pkt < MAX_PKTS_PER_EVENT; pkt++)
    {
      irqstate_t flags;
      uint8_t *pdu;
      uint8_t h;
      uint8_t len;
      uint32_t ev;
      bool can_chain;
      bool we_have_more;
      bool peer_has_more;
      bool our_md;
      bool continue_evt;
      bool tx_ok;
      bool ok;

      /* Wait for the access address with interrupts enabled, so long RX
       * listen windows (up to 30 ms) never stall timers or ADC scans.
       */

      if (pkt == 0)
        {
          ch59x_radio_rx(ch, g_conn.aa, g_conn.crc_init, window_us);
          ev = ll_wait(window_us + 1000, RADIO_SYNC, true);
        }
      else
        {
          ev = ll_wait(450, RADIO_SYNC, false);
        }

      if (ev == 0)
        {
          ch59x_radio_stop();
          break;
        }

      flags = up_irq_save();
      if (!(ev & RADIO_DONE) && !ll_wait(1000, RADIO_DONE, pkt == 0))
        {
          ch59x_radio_stop();
          up_irq_restore(flags);
          break;
        }

      if (pkt == 0 && g_conn.t_sync == 0)
        {
          ch59x_radio_stop();
          up_irq_restore(flags);
          break;
        }

      /* Inter-frame space: acknowledgements, then arm the reply */

      h = g_radio_rxbuf[0];
      len = g_radio_rxbuf[1];
      ok = ch59x_radio_crc_ok();
      if (ok)
        {
          any_ok = true;

          /* SN: a new packet, taken if a control reply would fit */

          if (((h >> 3) & 1) == g_conn.nesn && g_conn.n_ctrl < 2)
            {
              g_conn.nesn ^= 1;
              if (len != 0)
                {
                  g_conn.rx_pending = true;
                }
            }

          /* NESN: ours was received */

          if (((h >> 2) & 1) != g_conn.sn)
            {
              g_conn.sn ^= 1;
              if (g_conn.cur != NULL)
                {
                  if (g_conn.cur->acl)
                    {
                      g_conn.acl_done++;
                    }

                  if (g_conn.cur->terminate)
                    {
                      g_conn.term_acked = true;
                    }
                }

              g_conn.cur = g_conn.next;
              g_conn.next = NULL;
              prepare_next_ram();
            }
        }
      else
        {
          g_conn.crc_errors++;
        }

      /* Chain another packet in this connection event when we have more TX
       * data (or the central has MD set), provided no non-empty RX PDU is
       * waiting in g_radio_rxbuf and we have margin before the next anchor.
       */

      can_chain = ok && !g_conn.rx_pending && !g_conn.term_acked &&
                  (pkt + 1 < MAX_PKTS_PER_EVENT) &&
                  !reached(g_conn.event_end);
      we_have_more = g_conn.next != NULL &&
                     (g_conn.cur == NULL || !g_conn.cur->terminate);
      peer_has_more = (h & (1 << 4)) != 0;
      our_md = can_chain && we_have_more;
      continue_evt = can_chain && (we_have_more || peer_has_more);

      pdu = g_conn.cur ? g_conn.cur->pdu : g_empty_pdu;
      pdu[0] = (pdu[0] & 3) | (g_conn.nesn << 2) | (g_conn.sn << 3) |
               (our_md ? (1 << 4) : 0);
      ch59x_radio_reply(pdu);
      tx_ok = ll_wait(1000, RADIO_DONE, false) != 0;

      if (continue_evt && tx_ok)
        {
          ch59x_radio_rx_after_tx();
          up_irq_restore(flags);
        }
      else
        {
          ch59x_radio_stop();
          up_irq_restore(flags);
          break;
        }
    }

  return any_ok;
}

static void ctrl_send(const uint8_t *pdu, uint8_t len)
{
  uint8_t *dst;

  if (g_conn.n_ctrl < 2)
    {
      dst = g_conn.ctrl[g_conn.n_ctrl++];
      dst[0] = 3;
      dst[1] = len;
      memcpy(&dst[2], pdu, len);
    }
}

static void ll_control(const uint8_t *p, uint8_t len)
{
  if (len < 1)
    {
      return;
    }

  switch (p[0])
    {
      case 0x00: /* LL_CONNECTION_UPDATE_IND */
        if (len >= 1 + sizeof(g_conn.upd))
          {
            memcpy(&g_conn.upd, &p[1], sizeof(g_conn.upd));
            g_conn.upd_pending = true;
          }
        break;

      case 0x01: /* LL_CHANNEL_MAP_IND */
        if (len >= 1 + sizeof(g_conn.map))
          {
            memcpy(&g_conn.map, &p[1], sizeof(g_conn.map));
            g_conn.map_pending = true;
          }
        break;

      case 0x02: /* LL_TERMINATE_IND */
        if (len >= 2)
          {
            g_conn.term_by_peer = p[1];
          }
        break;

      case 0x08: /* LL_FEATURE_REQ: no features */
        CTRL_SEND(0x09, 0, 0, 0, 0, 0, 0, 0, 0);
        break;

      case 0x0c: /* LL_VERSION_IND: Bluetooth 5.0, no company */
        CTRL_SEND(0x0c, 0x09, 0xff, 0xff, 0x00, 0x00);
        break;

      case 0x12: /* LL_PING_REQ */
        CTRL_SEND(0x13);
        break;

      case 0x07: /* LL_UNKNOWN_RSP */
      case 0x09: /* LL_FEATURE_RSP */
      case 0x0d: /* LL_REJECT_IND */
      case 0x11: /* LL_REJECT_EXT_IND */
      case 0x13: /* LL_PING_RSP */
      case 0x15: /* LL_LENGTH_RSP */
        break;

      default:
        CTRL_SEND(0x07, p[0]);
        break;
    }
}

static void acl_to_host(const uint8_t *pdu)
{
  uint8_t buf[sizeof(struct bt_hci_acl_hdr_s) + ACL_MTU];
  struct bt_hci_acl_hdr_s *hdr = (struct bt_hci_acl_hdr_s *)buf;
  uint16_t pb = (pdu[0] & 3) == 2 ? BT_HCI_ACL_NEW : BT_HCI_ACL_CONTINUATION;
  uint8_t *l2cap = (uint8_t *)(hdr + 1);

  hdr->handle = CONN_HANDLE | pb << 12;
  hdr->len    = MIN(pdu[1], ACL_MTU);
  memcpy(hdr + 1, &pdu[2], hdr->len);

  /* Windows centrals ask for an ATT MTU of 525 or 527.  The NuttX host
   * answers anything above 517 with Invalid PDU instead of its own MTU,
   * and Web Bluetooth then hangs in service discovery, so cap the request
   * at 517 on its way in.
   */

  if (pb == BT_HCI_ACL_NEW && hdr->len >= 7 &&
      l2cap[2] == 0x04 && l2cap[3] == 0 &&  /* ATT channel */
      l2cap[4] == 0x02 &&                   /* ATT_EXCHANGE_MTU_REQ */
      (l2cap[5] | l2cap[6] << 8) > 517)
    {
      l2cap[5] = 517 & 0xff;
      l2cap[6] = 517 >> 8;
    }

  g_ble_dev.receive(&g_ble_dev, BT_ACL_IN, buf, sizeof(*hdr) + hdr->len);
}

/* Fill the free slot with the next control PDU or host packet */

static void prepare_next(void)
{
  irqstate_t flags = enter_critical_section();

  prepare_next_ram();
  leave_critical_section(flags);
}

static void conn_close(uint8_t reason)
{
  struct bt_hci_evt_disconn_complete_s ev =
  {
    .handle = CONN_HANDLE,
    .reason = reason,
  };

  irqstate_t flags;
  uint8_t n;

  flags = enter_critical_section();
  n = g_acl_count;
  g_acl_head = 0;
  g_acl_tail = 0;
  g_acl_count = 0;
  g_conn.on = false;
  leave_critical_section(flags);

  n += g_conn.cur && g_conn.cur->acl;
  n += g_conn.next && g_conn.next->acl;
  if (n)
    {
      acl_completed(n);
    }

  wlinfo("disconnected 0x%02x after %u events (%lu missed, %lu CRC)\n",
         reason, g_conn.counter, (unsigned long)g_conn.missed,
         (unsigned long)g_conn.crc_errors);

  hci_event(BT_HCI_EVT_DISCONN_COMPLETE, &ev, sizeof(ev));
}

/* Parameters and channel map change at the event their instant names.
 * Returns false if a scheduled instant was already missed.
 */

static bool apply_instants(void)
{
  const struct ll_conn_update_ind_s *u = &g_conn.upd;

  if (g_conn.map_pending)
    {
      int16_t d = (int16_t)(g_conn.counter - le16toh(g_conn.map.instant));

      if (d > 0)
        {
          return false;
        }
      else if (d == 0)
        {
          set_chm(g_conn.map.chm);
          g_conn.map_pending = false;
        }
    }

  if (g_conn.upd_pending)
    {
      int16_t d = (int16_t)(g_conn.counter - le16toh(u->instant));

      if (d > 0)
        {
          return false;
        }
      else if (d == 0)
        {
          g_conn.anchor += US(1250 * le16toh(u->win_offset));
          g_conn.win_us = 1250 * u->win_size;
          g_conn.interval = le16toh(u->interval);
          g_conn.latency = le16toh(u->latency);
          g_conn.timeout = le16toh(u->timeout);
          g_conn.upd_pending = false;
          g_conn.upd_report = true;
        }
    }

  return true;
}

/* Re-run RF VCO/RX calibration periodically while the radio is idle */

static void maybe_recal_radio(void)
{
#if RECAL_PERIOD_S > 0
  clock_t now = clock_systime_ticks();

  if ((clock_t)(now - g_last_recal_tick) >= SEC2TICK(RECAL_PERIOD_S))
    {
      ch59x_radio_recal();
      g_last_recal_tick = clock_systime_ticks();
    }
#endif
}

static void conn_event(void)
{
  static const uint16_t sca_ppm[] =
  {
    500, 250, 150, 100, 75, 50, 30, 20
  };

  irqstate_t flags;
  uint32_t since_us;
  uint32_t window;
  uint32_t ww;
  uint32_t interval_us;
  uint8_t term_req;
  uint8_t ch;
  bool ok = false;

  if (!apply_instants())
    {
      conn_close(BT_HCI_ERR_INSTANT_PASSED);
      return;
    }

  /* Window widening: both clocks may drift; 50 ppm for our crystal */

  ch = next_channel();
  since_us = (g_conn.anchor - g_conn.last_anchor) / CYCLES_PER_US;
  ww = (uint64_t)since_us * (sca_ppm[g_conn.sca] + 50) / 1000000 + 16;
  window = MIN(LEAD_US + 2 * ww + g_conn.win_us + 100, 30000);
  interval_us = 1250u * g_conn.interval;

  /* Pull any host packet queued while sleeping so it can ship immediately */

  prepare_next();

  g_conn.t_sync = 0;
  g_conn.event_end = g_conn.anchor +
                     US(interval_us > 1500 ? interval_us - 1500 : 500);
  sleep_until(g_conn.anchor - US(ww + LEAD_US));
  if (!reached(g_conn.anchor + US(ww + g_conn.win_us)))
    {
      ok = exchange(ch, window);
    }

  if (g_conn.t_sync)
    {
      g_conn.anchor = g_conn.t_sync - US(40);  /* Preamble + address */
      g_conn.last_anchor = g_conn.t_sync;
      g_conn.win_us = 0;
    }
  else
    {
      g_conn.missed++;
    }

  if (ok)
    {
      g_conn.last_ok = g_conn.t_sync;
      g_conn.established = true;
    }

  if (g_conn.acl_done != 0)
    {
      acl_completed(g_conn.acl_done);
      g_conn.acl_done = 0;
    }

  if (g_conn.term_acked)
    {
      conn_close(BT_HCI_ERR_LOCALHOST_TERM_CONN);
      return;
    }

  if (g_conn.rx_pending && g_radio_rxbuf[1] != 0)
    {
      if ((g_radio_rxbuf[0] & 3) == 3)
        {
          ll_control(&g_radio_rxbuf[2], g_radio_rxbuf[1]);
        }
      else
        {
          acl_to_host(g_radio_rxbuf);
        }
    }

  if (g_conn.term_by_peer)
    {
      conn_close(g_conn.term_by_peer);
      return;
    }

  if (g_conn.upd_report)
    {
      report_update();
      g_conn.upd_report = false;
    }

  flags = enter_critical_section();
  term_req = g_conn.term_req;
  g_conn.term_req = 0;
  leave_critical_section(flags);

  if (term_req != 0)
    {
      CTRL_SEND(0x02, term_req);
    }

  prepare_next();

  g_conn.counter++;
  g_conn.anchor += US(1250 * g_conn.interval);
  if (!g_conn.established && g_conn.counter >= 6)
    {
      conn_close(BT_HCI_ERR_CONN_FAIL_TO_ESTAB);
    }
  else if (g_conn.established &&
           reached(g_conn.last_ok + US(10000 * g_conn.timeout)))
    {
      conn_close(BT_HCI_ERR_CONNECTION_TIMEOUT);
    }
  else if ((int32_t)(g_conn.anchor - cycles()) > (int32_t)US(12000))
    {
      maybe_recal_radio();
    }
}

/* One advertising event, on channels 37, 38 and 39 */

static void adv_event(void)
{
  irqstate_t flags;
  bool connect;
  uint8_t ch;

  maybe_recal_radio();

  /* Snapshot advertising PDUs atomically so HCI updates cannot tear DMA */

  flags = enter_critical_section();
  g_adv_tx = g_adv;
  leave_critical_section(flags);

  if (!g_adv_tx.on)
    {
      return;
    }

  for (ch = 37; ch <= 39; ch++)
    {
      flags = up_irq_save();
      connect = adv_channel(ch);
      up_irq_restore(flags);
      if (connect)
        {
          conn_start();
          return;
        }
    }

  nxsem_tickwait_uninterruptible(&g_wake,
                                 USEC2TICK(625 * g_adv_tx.interval));
}

static int ll_thread(int argc, char *argv[])
{
  for (; ; )
    {
      irqstate_t flags = enter_critical_section();
      bool conn_on = g_conn.on;
      bool adv_on = g_adv.on;

      leave_critical_section(flags);

      if (conn_on)
        {
          conn_event();
        }
      else if (adv_on)
        {
          adv_event();
        }
      else
        {
          nxsem_wait_uninterruptible(&g_wake);
        }
    }

  return 0;
}

/* HCI commands *************************************************************/

static uint8_t
adv_params(const struct bt_hci_cp_le_set_adv_parameters_s *cp)
{
  irqstate_t flags;
  uint8_t pdu_type;

  switch (cp->type)
    {
      case BT_LE_ADV_IND:
        pdu_type = 0x0;
        break;

      case BT_LE_ADV_SCAN_IND:
        pdu_type = 0x6;
        break;

      case BT_LE_ADV_NONCONN_IND:
        pdu_type = 0x2;
        break;

      default:
        return BT_HCI_ERR_UNSUPP_FEATURE_PARAM_VAL;
    }

  /* Only the public address: the NuttX host uses no other */

  if (cp->own_addr_type != BT_ADDR_LE_PUBLIC)
    {
      return BT_HCI_ERR_UNSUPP_FEATURE_PARAM_VAL;
    }

  flags = enter_critical_section();
  g_adv.pdu[0] = pdu_type;
  g_adv.interval = cp->min_interval;
  leave_critical_section(flags);
  return BT_HCI_SUCCESS;
}

static void adv_data(uint8_t *pdu, const uint8_t *data, uint8_t len)
{
  irqstate_t flags = enter_critical_section();

  pdu[1] = 6 + MIN(len, 31);
  memcpy(&pdu[8], data, pdu[1] - 6);
  leave_critical_section(flags);
}

static void adv_enable(bool enable)
{
  irqstate_t flags = enter_critical_section();

  g_adv.on = enable;
  leave_critical_section(flags);
  nxsem_post(&g_wake);
}

/* Disconnect is answered with Command Status */

static void hci_disconnect(const struct bt_hci_cp_disconnect_s *cp)
{
  struct bt_hci_evt_cmd_status_s ev =
  {
    .status = BT_HCI_ERR_UNKNOWN_CONN_ID,
    .ncmd   = 1,
    .opcode = BT_HCI_OP_DISCONNECT,
  };

  irqstate_t flags = enter_critical_section();

  if (g_conn.on && cp->handle == CONN_HANDLE)
    {
      g_conn.term_req = cp->reason;
      ev.status = BT_HCI_SUCCESS;
    }

  leave_critical_section(flags);
  hci_event(BT_HCI_EVT_CMD_STATUS, &ev, sizeof(ev));
}

static void hci_command(const struct bt_hci_cmd_hdr_s *cmd)
{
  const union hci_cp_u *cp = (const union hci_cp_u *)(cmd + 1);
  union hci_rp_u rp;
  uint8_t rp_len = sizeof(rp.status);

  memset(&rp, 0, sizeof(rp));
  switch (cmd->opcode)
    {
      case BT_HCI_OP_RESET:
        adv_enable(false);
        break;

      case BT_HCI_OP_SET_EVENT_MASK:
      case BT_HCI_OP_LE_SET_EVENT_MASK:
      case BT_HCI_OP_SET_CTL_TO_HOST_FLOW:
      case BT_HCI_OP_HOST_BUFFER_SIZE:
        break;

      case BT_HCI_OP_HOST_NUM_COMPLETED_PACKETS:
        return; /* No event for this one */

      case BT_HCI_OP_READ_LOCAL_VERSION_INFO:
        rp.version.hci_version  = 9;       /* 5.0 */
        rp.version.lmp_version  = 9;
        rp.version.manufacturer = 0xffff;  /* None */
        rp_len = sizeof(rp.version);
        break;

      case BT_HCI_OP_READ_LOCAL_FEATURES:
        rp.features.features[4] = BT_LMP_NO_BREDR | BT_LMP_LE;
        rp_len = sizeof(rp.features);
        break;

      case BT_HCI_OP_LE_READ_LOCAL_FEATURES:
        rp_len = sizeof(rp.le_features);   /* None */
        break;

      case BT_HCI_OP_LE_READ_BUFFER_SIZE:
        rp.le_buffer_size.le_max_len = ACL_MTU;
        rp.le_buffer_size.le_max_num = ACL_NPKTS;
        rp_len = sizeof(rp.le_buffer_size);
        break;

      case BT_HCI_OP_READ_BD_ADDR:
        memcpy(&rp.bd_addr.bdaddr, (const void *)CH59X_MAC_ADDR, 6);
        rp_len = sizeof(rp.bd_addr);
        break;

      case BT_HCI_OP_LE_SET_ADV_PARAMETERS:
        rp.status = adv_params(&cp->adv_params);
        break;

      case BT_HCI_OP_LE_SET_ADV_DATA:
        adv_data(g_adv.pdu, cp->adv_data.data, cp->adv_data.len);
        break;

      case BT_HCI_OP_LE_SET_SCAN_RSP_DATA:
        adv_data(g_adv.rsp, cp->scan_rsp_data.data,
                 cp->scan_rsp_data.len);
        break;

      case BT_HCI_OP_LE_SET_ADV_ENABLE:
        adv_enable(cp->adv_enable.enable);
        break;

      case BT_HCI_OP_DISCONNECT:
        hci_disconnect(&cp->disconnect);
        return;

      default:
        wlwarn("unsupported HCI command 0x%04x\n", cmd->opcode);
        rp.status = BT_HCI_ERR_UNKNOWN_COMMAND;
        break;
    }

  cmd_complete(cmd->opcode, &rp, rp_len);
}

/* Queue an ACL packet (header and one PDU of payload) for the link layer */

static void acl_send(const void *data, size_t len)
{
  const struct bt_hci_acl_hdr_s *hdr = data;
  irqstate_t flags = enter_critical_section();
  uint8_t *pdu;

  if (g_conn.on && len > sizeof(*hdr) &&
      len <= sizeof(*hdr) + ACL_MTU &&
      g_acl_count < ACL_NPKTS)
    {
      pdu = g_acl_tx[g_acl_head];
      if (++g_acl_head >= ACL_NPKTS)
        {
          g_acl_head = 0;
        }

      g_acl_count++;
      pdu[0] = ((hdr->handle >> 12) & 3) == BT_HCI_ACL_CONTINUATION ?
               1 : 2;
      pdu[1] = len - sizeof(*hdr);
      memcpy(&pdu[2], hdr + 1, pdu[1]);
      leave_critical_section(flags);
    }
  else
    {
      leave_critical_section(flags);
      acl_completed(1);
    }
}

static int ble_send(struct bt_driver_s *dev, enum bt_buf_type_e type,
                    void *data, size_t len)
{
  switch (type)
    {
      case BT_CMD:
        hci_command(data);
        return len;

      case BT_ACL_OUT:
        acl_send(data, len);
        return len;

      default:
        return -EINVAL;
    }
}

static int ble_open(struct bt_driver_s *dev)
{
  int pid;

  /* AdvA: the factory MAC address in the chip information area */

  memcpy(&g_adv.pdu[2], (const void *)CH59X_MAC_ADDR, 6);
  memcpy(&g_adv.rsp[2], (const void *)CH59X_MAC_ADDR, 6);
  ch59x_radio_init();
#if RECAL_PERIOD_S > 0
  g_last_recal_tick = clock_systime_ticks();
#endif

  pid = kthread_create("ble_ll", SCHED_PRIORITY_MAX,
                       CONFIG_CH59X_BLE_STACKSIZE, ll_thread, NULL);
  return pid < 0 ? pid : OK;
}

/****************************************************************************
 * Public Functions
 ****************************************************************************/

/****************************************************************************
 * Name: ch59x_ble_initialize
 ****************************************************************************/

struct bt_driver_s *ch59x_ble_initialize(void)
{
  return &g_ble_dev;
}
