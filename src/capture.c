/* Capture: UART ISR sirf ring me byte dalta hai. Koi printf/flash/TCP ISR me nahi.
   Capture task (prio 12, sabse high) ring drain karta hai, framing karta hai,
   RAM queue me push karta hai. Queue full ho to drop + count, kabhi block nahi. */
#include "capture.h"
#include "framing.h"
#include "hal.h"
#include "counters.h"
#include "board.h"
#include "bflb_gpio.h"
#include "bflb_irq.h"
#include "bflb_mtimer.h"
#include "bflb_uart.h"
#include <string.h>
#include <stdio.h>
#define UART_PORT_COUNT 2u
typedef struct {
  struct bflb_device_s *uart;
  uint8_t ring[GPMON_RING_SIZE];
  volatile uint32_t head, tail;
  volatile uint32_t rx_bytes, ring_overflows, uart_errors;
  uint8_t source_id, rx_pin, tx_pin, rx_func, tx_func;
  gpmon_framer_t *framer;
} uart_port_t;
static gpmon_queue_t *s_queue;
static gpmon_framer_t s_framer_main, s_framer_daughter;
static uart_port_t s_ports[UART_PORT_COUNT] = {
  { .source_id = 1u, .rx_pin = GPMON_UART1_RX_PIN, .tx_pin = GPMON_UART1_TX_PIN,
    .rx_func = GPIO_UART_FUNC_UART1_RX, .tx_func = GPIO_UART_FUNC_UART1_TX },
  { .source_id = 0u, .rx_pin = GPMON_UART0_RX_PIN, .tx_pin = GPMON_UART0_TX_PIN,
    .rx_func = GPIO_UART_FUNC_UART0_RX, .tx_func = GPIO_UART_FUNC_UART0_TX },
};
static volatile uint64_t s_last_poll_us;
static void ring_push(uart_port_t *p, uint8_t b) {
  uint32_t next = (p->head + 1u) % GPMON_RING_SIZE;
  if (next == p->tail) { p->ring_overflows++; g_counters.ring_overflows++; return; }
  p->ring[p->head] = b; p->head = next; p->rx_bytes++; g_counters.rx_bytes++;
}
static void uart_isr(int irq, void *arg) {
  uintptr_t idx = (uintptr_t)arg;
  uart_port_t *p; uint32_t st;
  (void)irq;
  if (idx >= UART_PORT_COUNT) return;
  p = &s_ports[idx];
  if (!p->uart) return;
  st = bflb_uart_get_intstatus(p->uart);
  if (st & (UART_INTSTS_RX_FIFO | UART_INTSTS_RTO)) {
    while (bflb_uart_rxavailable(p->uart)) ring_push(p, (uint8_t)bflb_uart_getchar(p->uart));
  }
  if (st & UART_INTSTS_RTO) bflb_uart_int_clear(p->uart, UART_INTCLR_RTO);
  if (st & (UART_INTSTS_PCE | UART_INTSTS_RX_FER)) {
    /* Corrupt byte already ring me ja chuka ho sakta hai — framer ko error batao,
       framer us burst ko flag karega. Agle byte se pehle ring drain me error note hota hai. */
    p->uart_errors++; g_counters.uart_errors++;
    if (st & UART_INTSTS_PCE) bflb_uart_int_clear(p->uart, UART_INTCLR_PCE);
  }
}
static int init_port(struct bflb_device_s *gpio, uart_port_t *p, uint32_t idx) {
  struct bflb_uart_config_s cfg;
  p->uart = bflb_device_get_by_name(idx == 0u ? "uart1" : "uart0");
  if (!p->uart) return -1;
  bflb_gpio_uart_init(gpio, p->rx_pin, p->rx_func);
  bflb_gpio_uart_init(gpio, p->tx_pin, p->tx_func);
  memset(&cfg, 0, sizeof(cfg));
  cfg.baudrate = GPMON_UART_BAUD; cfg.direction = UART_DIRECTION_TXRX;
  cfg.data_bits = UART_DATA_BITS_8; cfg.stop_bits = UART_STOP_BITS_1;
  cfg.parity = UART_PARITY_NONE; cfg.flow_ctrl = UART_FLOWCTRL_NONE;
  cfg.tx_fifo_threshold = 7; cfg.rx_fifo_threshold = 1; cfg.bit_order = UART_LSB_FIRST;
  bflb_uart_init(p->uart, &cfg);
  bflb_uart_rxint_mask(p->uart, true);
  bflb_irq_attach(p->uart->irq_num, uart_isr, (void *)(uintptr_t)idx);
  bflb_irq_enable(p->uart->irq_num);
  bflb_uart_rxint_mask(p->uart, false);
  return 0;
}
bool gpmon_capture_init(gpmon_queue_t *q) {
  struct bflb_device_s *gpio;
  if (!q) return false;
  s_queue = q;
  gpmon_framer_init(&s_framer_main, 1u);
  gpmon_framer_init(&s_framer_daughter, 0u);
  s_ports[0].framer = &s_framer_main; s_ports[1].framer = &s_framer_daughter;
  gpio = bflb_device_get_by_name("gpio");
  if (!gpio) return false;
  if (init_port(gpio, &s_ports[0], 0u) != 0) return false; /* UART1 critical */
  if (init_port(gpio, &s_ports[1], 1u) != 0) s_ports[1].uart = NULL; /* daughter optional */
  return true;
}
static void poll_port(uart_port_t *p, uint64_t now_us) {
  uint8_t buf[64];
  uint32_t n = 0;
  uint32_t seen_err = p->uart_errors;
  /* Ring ko poora drain karo, 64-byte chunks me framer ko do. */
  while (p->tail != p->head) {
    n = 0;
    while (p->tail != p->head && n < sizeof(buf)) { buf[n++] = p->ring[p->tail]; p->tail = (p->tail + 1u) % GPMON_RING_SIZE; }
    if (n) gpmon_framer_feed(p->framer, s_queue, buf, n, now_us);
  }
  if (seen_err) gpmon_framer_note_uart_error(p->framer);
  gpmon_framer_tick(p->framer, s_queue, now_us);
}
void gpmon_capture_poll(void) {
  uint64_t now = bflb_mtimer_get_time_us();
  if (!s_queue) return;
  poll_port(&s_ports[0], now); /* UART1 pehle */
  poll_port(&s_ports[1], now);
  s_last_poll_us = now;
  hal_watchdog_feed();
}
void gpmon_capture_heartbeat(void) { s_last_poll_us = bflb_mtimer_get_time_us(); }
uint64_t gpmon_capture_last_poll_us(void) { return s_last_poll_us; }
void gpmon_capture_stats(gpmon_capture_stats_t *out) {
  if (!out) return;
  out->rx_bytes = s_ports[0].rx_bytes + s_ports[1].rx_bytes;
  out->ring_overflows = s_ports[0].ring_overflows + s_ports[1].ring_overflows;
  out->uart_error_events = s_ports[0].uart_errors + s_ports[1].uart_errors;
}
