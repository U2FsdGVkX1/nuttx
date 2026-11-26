/****************************************************************************
 * arch/risc-v/src/ch59x/ch59x_serial.c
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
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>

#include <stdint.h>
#include <stdbool.h>

#include <nuttx/arch.h>
#include <nuttx/irq.h>
#include <nuttx/serial/serial.h>

#include "riscv_internal.h"
#include "chip.h"
#include "ch59x_gpio.h"
#include "hardware/ch59x_uart.h"

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

#if defined(CONFIG_CH59X_UART1) && defined(CONFIG_UART1_SERIAL_CONSOLE)
#  define HAVE_SERIAL_CONSOLE 1
#endif

#define UART1_REG(off) (CH59X_UART1_BASE + (off))

/* Baud rate = 2 * HCLK / DIV / 16 / DL, with the prescaler DIV at 1 */

#define UART1_DL       ((CH59X_HCLK_FREQUENCY / 8 + \
                         CONFIG_UART1_BAUD / 2) / CONFIG_UART1_BAUD)

#if defined(USE_SERIALDRIVER) && defined(CONFIG_CH59X_UART1)

/****************************************************************************
 * Private Function Prototypes
 ****************************************************************************/

static int  uart1_setup(struct uart_dev_s *dev);
static void uart1_shutdown(struct uart_dev_s *dev);
static int  uart1_attach(struct uart_dev_s *dev);
static void uart1_detach(struct uart_dev_s *dev);
static int  uart1_interrupt(int irq, void *context, void *arg);
static int  uart1_receive(struct uart_dev_s *dev, unsigned int *status);
static void uart1_rxint(struct uart_dev_s *dev, bool enable);
static bool uart1_rxavailable(struct uart_dev_s *dev);
static void uart1_send(struct uart_dev_s *dev, int ch);
static void uart1_txint(struct uart_dev_s *dev, bool enable);
static bool uart1_txready(struct uart_dev_s *dev);
static bool uart1_txempty(struct uart_dev_s *dev);

/****************************************************************************
 * Private Data
 ****************************************************************************/

static const struct uart_ops_s g_uart_ops =
{
  .setup       = uart1_setup,
  .shutdown    = uart1_shutdown,
  .attach      = uart1_attach,
  .detach      = uart1_detach,
  .receive     = uart1_receive,
  .rxint       = uart1_rxint,
  .rxavailable = uart1_rxavailable,
  .send        = uart1_send,
  .txint       = uart1_txint,
  .txready     = uart1_txready,
  .txempty     = uart1_txempty,
};

static char g_uart1rxbuffer[CONFIG_UART1_RXBUFSIZE];
static char g_uart1txbuffer[CONFIG_UART1_TXBUFSIZE];

static uart_dev_t g_uart1port =
{
#ifdef HAVE_SERIAL_CONSOLE
  .isconsole = true,
#endif
  .recv      =
  {
    .size    = CONFIG_UART1_RXBUFSIZE,
    .buffer  = g_uart1rxbuffer,
  },
  .xmit      =
  {
    .size    = CONFIG_UART1_TXBUFSIZE,
    .buffer  = g_uart1txbuffer,
  },
  .ops       = &g_uart_ops,
};

/****************************************************************************
 * Private Functions
 ****************************************************************************/

/* IER also holds the TXD pin enable */

static void uart1_setier(uint8_t clear, uint8_t set)
{
  irqstate_t flags = enter_critical_section();

  modreg8(set, clear | set, UART1_REG(UART_IER_OFFSET));
  leave_critical_section(flags);
}

static int uart1_setup(struct uart_dev_s *dev)
{
  /* Default pin mapping: TXD1 on PA9 must be a push-pull output, RXD1 on
   * PA8 works as the floating input it resets to.
   */

  ch59x_gpio_config(GPIO_VALUE_ONE | GPIO_PORTA | GPIO_PIN(9));

  putreg8(UART_LCR_8N1, UART1_REG(UART_LCR_OFFSET));
  putreg16(UART1_DL, UART1_REG(UART_DL_OFFSET));
  putreg8(1, UART1_REG(UART_DIV_OFFSET));
  putreg8(UART_FCR_FIFO_EN | UART_FCR_TRIG_4, UART1_REG(UART_FCR_OFFSET));
  putreg8(UART_IER_TXD_EN, UART1_REG(UART_IER_OFFSET));
  return OK;
}

static void uart1_shutdown(struct uart_dev_s *dev)
{
  uart1_setier(UART_IER_RECV_RDY | UART_IER_THR_EMPTY, 0);
}

static int uart1_attach(struct uart_dev_s *dev)
{
  int ret;

  putreg8(UART_MCR_INT_OE, UART1_REG(UART_MCR_OFFSET));

  ret = irq_attach(CH59X_IRQ_UART1, uart1_interrupt, dev);
  if (ret == OK)
    {
      up_enable_irq(CH59X_IRQ_UART1);
    }

  return ret;
}

static void uart1_detach(struct uart_dev_s *dev)
{
  up_disable_irq(CH59X_IRQ_UART1);
  irq_detach(CH59X_IRQ_UART1);
}

static int uart1_interrupt(int irq, void *context, void *arg)
{
  struct uart_dev_s *dev = arg;
  uint8_t iir;

  /* Only THR empty and received data (ready or FIFO timeout) are enabled:
   * no line status to clear.
   */

  while (((iir = getreg8(UART1_REG(UART_IIR_OFFSET))) &
          UART_IIR_NO_INT) == 0)
    {
      if ((iir & UART_IIR_MASK) == UART_IIR_THR_EMPTY)
        {
          uart_xmitchars(dev);
        }
      else
        {
          uart_recvchars(dev);
        }
    }

  return OK;
}

static int uart1_receive(struct uart_dev_s *dev, unsigned int *status)
{
  *status = 0;
  return getreg8(UART1_REG(UART_RBR_OFFSET));
}

static void uart1_rxint(struct uart_dev_s *dev, bool enable)
{
  uart1_setier(UART_IER_RECV_RDY, enable ? UART_IER_RECV_RDY : 0);
}

static bool uart1_rxavailable(struct uart_dev_s *dev)
{
  return (getreg8(UART1_REG(UART_LSR_OFFSET)) & UART_LSR_DATA_RDY) != 0;
}

static void uart1_send(struct uart_dev_s *dev, int ch)
{
  putreg8(ch, UART1_REG(UART_THR_OFFSET));
}

static void uart1_txint(struct uart_dev_s *dev, bool enable)
{
  irqstate_t flags = enter_critical_section();

  uart1_setier(UART_IER_THR_EMPTY, enable ? UART_IER_THR_EMPTY : 0);
  if (enable)
    {
      /* The FIFO may be empty already: fill it now */

      uart_xmitchars(dev);
    }

  leave_critical_section(flags);
}

static bool uart1_txready(struct uart_dev_s *dev)
{
  return getreg8(UART1_REG(UART_TFC_OFFSET)) < UART_FIFO_SIZE;
}

static bool uart1_txempty(struct uart_dev_s *dev)
{
  return (getreg8(UART1_REG(UART_LSR_OFFSET)) & UART_LSR_TX_ALLEMP) != 0;
}

/****************************************************************************
 * Public Functions
 ****************************************************************************/

#ifdef USE_EARLYSERIALINIT
void riscv_earlyserialinit(void)
{
#  ifdef HAVE_SERIAL_CONSOLE
  uart1_setup(&g_uart1port);
#  endif
}
#endif

/****************************************************************************
 * Name: riscv_serialinit
 ****************************************************************************/

void riscv_serialinit(void)
{
#ifdef HAVE_SERIAL_CONSOLE
  uart_register("/dev/console", &g_uart1port);
#endif
  uart_register("/dev/ttyS0", &g_uart1port);
}

#endif /* USE_SERIALDRIVER && CONFIG_CH59X_UART1 */

/****************************************************************************
 * Name: riscv_lowputc
 ****************************************************************************/

void riscv_lowputc(char ch)
{
#ifdef HAVE_SERIAL_CONSOLE
  while (getreg8(UART1_REG(UART_TFC_OFFSET)) == UART_FIFO_SIZE)
    {
    }

  putreg8(ch, UART1_REG(UART_THR_OFFSET));
#endif
}

/****************************************************************************
 * Name: up_putc
 ****************************************************************************/

void up_putc(int ch)
{
  riscv_lowputc(ch);
}
