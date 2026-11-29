#include <string.h>
#include <bm/bm_irq.h>
#include <nrfx_uarte.h>
#include <zephyr/irq.h>
#include "uart.h"
#include "uart_policy.h"

#define UART_IRQ NRFX_IRQ_NUMBER_GET(NRF_UARTE30)
#define UART_PRIO 7

static nrfx_uarte_t instance = NRFX_UARTE_INSTANCE(NRF_UARTE30);
static uint8_t tx_dma[RBOS_UART_CAPACITY] __aligned(4);
static uint8_t rx_dma[2][4] __aligned(4);
static struct {
  bool open, closing, rx_running, rx_error, tx_active, tx_error, tx_cancel;
  uint8_t rx[RBOS_UART_CAPACITY];
  uint16_t head, count, tx_size;
  unsigned int slot;
  uint32_t tx_cnf, rx_cnf;
  bool tx_out, rx_out;
} uart;

BUILD_ASSERT(UART_IRQ == 260 && IS_ENABLED(CONFIG_NRFX_UARTE));
BUILD_ASSERT(UART_IRQ != NRFX_IRQ_NUMBER_GET(BOARD_CONSOLE_UARTE_INST));

static void event_handler(const nrfx_uarte_event_t *event, void *context)
{
  (void)context;
  switch (event->type) {
  case NRFX_UARTE_EVT_RX_BUF_REQUEST:
    if (uart.closing) break;
    if (nrfx_uarte_rx_buffer_set(&instance, rx_dma[uart.slot], 1) == 0) uart.slot ^= 1;
    else uart.rx_error = true;
    break;
  case NRFX_UARTE_EVT_RX_DONE:
    if (uart.closing || !event->data.rx.length) break;
    if (uart.count == RBOS_UART_CAPACITY) uart.rx_error = true;
    else {
      uart.rx[(uart.head + uart.count) % RBOS_UART_CAPACITY] = event->data.rx.p_buffer[0];
      ++uart.count;
    }
    break;
  case NRFX_UARTE_EVT_RX_DISABLED:
    uart.rx_running = false;
    if (!uart.closing) uart.rx_error = true;
    break;
  case NRFX_UARTE_EVT_RX_BUF_TOO_LATE:
  case NRFX_UARTE_EVT_ERROR:
    uart.rx_error = true;
    break;
  case NRFX_UARTE_EVT_TX_DONE:
    uart.tx_error = !uart.tx_cancel &&
      (event->data.tx.length != uart.tx_size || event->data.tx.flags & NRFX_UARTE_TX_DONE_ABORTED);
    uart.tx_active = false;
    break;
  default:
    break;
  }
}

ISR_DIRECT_DECLARE(rbos_uart_irq)
{
  nrfx_uarte_irq_handler(&instance);
  return 0;
}

static void restore_pins(void)
{
  nrf_gpio_pin_write(RBOS_UART_TX, uart.tx_out);
  nrf_gpio_pin_write(RBOS_UART_RX, uart.rx_out);
  NRF_P0->PIN_CNF[RBOS_UART_TX] = uart.tx_cnf;
  NRF_P0->PIN_CNF[RBOS_UART_RX] = uart.rx_cnf;
}

enum rbos_status rbos_nrf_uart_open(void *context, uint32_t baud)
{
  (void)context;
  nrfx_uarte_config_t config = NRFX_UARTE_DEFAULT_CONFIG(RBOS_UART_TX, RBOS_UART_RX);
  switch (baud) {
  case 9600: config.baudrate = NRF_UARTE_BAUDRATE_9600; break;
  case 19200: config.baudrate = NRF_UARTE_BAUDRATE_19200; break;
  case 38400: config.baudrate = NRF_UARTE_BAUDRATE_38400; break;
  case 57600: config.baudrate = NRF_UARTE_BAUDRATE_57600; break;
  case 115200: config.baudrate = NRF_UARTE_BAUDRATE_115200; break;
  default: return RBOS_UNSUPPORTED;
  }
  config.interrupt_priority = UART_PRIO;
  config.tx_stop_on_end = true;
#if NRF_UARTE_HAS_FRAME_SIZE
  config.config.frame_size = NRF_UARTE_FRAME_SIZE_8_BIT;
#endif
  BM_IRQ_DIRECT_CONNECT(UART_IRQ, UART_PRIO, rbos_uart_irq, 0);
  unsigned int key = irq_lock();
  if (uart.open) { irq_unlock(key); return RBOS_BUSY; }
  memset(&uart, 0, sizeof(uart));
  uart.tx_cnf = NRF_P0->PIN_CNF[RBOS_UART_TX];
  uart.rx_cnf = NRF_P0->PIN_CNF[RBOS_UART_RX];
  uart.tx_out = nrf_gpio_pin_out_read(RBOS_UART_TX);
  uart.rx_out = nrf_gpio_pin_out_read(RBOS_UART_RX);
  if (nrfx_uarte_init(&instance, &config, event_handler)) {
    restore_pins();
    irq_unlock(key);
    return RBOS_IO_ERROR;
  }
  uart.rx_running = nrfx_uarte_rx_enable(&instance, 0) == 0;
  if (!uart.rx_running) {
    nrfx_uarte_uninit(&instance);
    restore_pins();
    irq_unlock(key);
    return RBOS_IO_ERROR;
  }
  uart.open = true;
  irq_enable(UART_IRQ);
  irq_unlock(key);
  return RBOS_OK;
}

enum rbos_status rbos_nrf_uart_rx_available(void *context, uint16_t *count)
{
  (void)context;
  unsigned int key = irq_lock();
  enum rbos_status status = RBOS_OK;
  if (!uart.open || uart.closing || uart.rx_error || !uart.rx_running) status = RBOS_IO_ERROR;
  uart.rx_error = false;
  if (status == RBOS_OK) *count = uart.count;
  irq_unlock(key);
  return status;
}

void rbos_nrf_uart_rx_take(void *context, uint8_t *data, uint16_t count)
{
  (void)context;
  unsigned int key = irq_lock();
  for (uint16_t i = 0; i < count; ++i) {
    data[i] = uart.rx[uart.head];
    uart.head = (uart.head + 1) % RBOS_UART_CAPACITY;
  }
  uart.count -= count;
  irq_unlock(key);
}

enum rbos_status rbos_nrf_uart_tx(void *context, const uint8_t *data, uint16_t count)
{
  (void)context;
  unsigned int key = irq_lock();
  enum rbos_status status = RBOS_IO_ERROR;
  if (uart.open && !uart.closing && count && count <= sizeof(tx_dma)) {
    if (uart.tx_active) status = RBOS_PENDING;
    else if (uart.tx_error) uart.tx_error = false;
    else {
      memcpy(tx_dma, data, count);
      uart.tx_size = count;
      uart.tx_cancel = false;
      if (nrfx_uarte_tx(&instance, tx_dma, count, 0) == 0) {
        uart.tx_active = true;
        status = RBOS_OK;
      }
    }
  }
  irq_unlock(key);
  return status;
}

enum rbos_status rbos_nrf_uart_tx_status(void *context)
{
  (void)context;
  unsigned int key = irq_lock();
  enum rbos_status status = !uart.open || uart.closing || uart.tx_error ? RBOS_IO_ERROR :
                            uart.tx_active ? RBOS_PENDING : RBOS_OK;
  uart.tx_error = false;
  irq_unlock(key);
  return status;
}

static void cancel_tx(void)
{
  if (uart.tx_active && !uart.tx_cancel) {
    uart.tx_cancel = true;
    (void)nrfx_uarte_tx_abort(&instance, false);
  }
}

void rbos_nrf_uart_tx_cancel(void *context)
{
  (void)context;
  unsigned int key = irq_lock();
  cancel_tx();
  irq_unlock(key);
}

bool rbos_nrf_uart_busy(void)
{
  return uart.open;
}

bool rbos_nrf_uart_close(void *context)
{
  (void)context;
  unsigned int key = irq_lock();
  if (uart.open) {
    if (!uart.closing) {
      uart.closing = true;
      cancel_tx();
      if (uart.rx_running) (void)nrfx_uarte_rx_abort(&instance, true, false);
    }
    if (!uart.rx_running && !uart.tx_active) {
      irq_disable(UART_IRQ);
      nrfx_uarte_uninit(&instance);
      restore_pins();
      uart.open = false;
    }
  }
  bool closed = !uart.open;
  irq_unlock(key);
  return closed;
}
