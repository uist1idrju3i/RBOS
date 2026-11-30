#include <stddef.h>
#include <string.h>
#include <emscripten.h>

#include "backend.h"
#include "rbos/ble.h"
#include "rbos/gpio.h"
#include "rbos/uart.h"
#include "rbos/i2c.h"
#include "rbos/spi.h"
#include "rbos/storage.h"

static const uint32_t board_pins[] = { 73, 42, 71, 46, 45, 41, 40, 4 };
static struct { uint32_t mode, level; } gpio[96];
static enum rbos_status gpio_status;
static unsigned int gpio_calls;
static unsigned int backend_calls;
static bool system_off_busy;
static unsigned int system_off_requests;
static const uint8_t *nfc_ndef;
static uint16_t nfc_ndef_size;
static bool nfc_failure;
static uint32_t watched[96];
static struct { uint32_t edges, debounce; uint64_t last; bool sampled; } edge_watch;
static struct rbos_event_queue events;

static enum rbos_status pin_lookup(void *context, const char *label, uint32_t *pin)
{
  ++backend_calls;
  (void)context;
  if (!strcmp(label, "gpio_irq0")) { *pin = 43; return RBOS_OK; }
  const char *names[] = { "led0", "led1", "led2", "led3", "sw0", "sw1", "sw2", "sw3" };
  for (unsigned int i = 0; i < 8; ++i)
    if (!strcmp(label, names[i])) { *pin = board_pins[i]; return RBOS_OK; }
  if (!strncmp(label, "button", 6) && strlen(label) == 7 && label[6] >= '0' && label[6] <= '3') {
    *pin = board_pins[4 + label[6] - '0'];
    return RBOS_OK;
  }
  return RBOS_INVALID_PIN;
}

static bool pin_in_range(uint32_t pin)
{
  const uint8_t count[] = { 7, 16, 11 };
  return pin / 32 < 3 && pin % 32 < count[pin / 32];
}

static enum rbos_status pin_validate(void *context, uint32_t pin)
{
  ++backend_calls;
  (void)context;
  if (!pin_in_range(pin)) return RBOS_INVALID_PIN;
  if (pin == board_pins[0]) return RBOS_RESERVED_PIN;
  if (pin == 43) return RBOS_OK;
  for (unsigned int i = 0; i < 8; ++i) if (pin == board_pins[i]) return RBOS_OK;
  return RBOS_RESERVED_PIN;
}

static enum rbos_status gpio_configure(void *context, uint32_t pin, uint32_t mode)
{
  ++backend_calls;
  enum rbos_status status = pin_validate(context, pin);
  if (status != RBOS_OK) return status;
  if (watched[pin]) return RBOS_BUSY;
  ++gpio_calls;
  if (gpio_status != RBOS_OK) return gpio_status;
  gpio[pin].mode = mode;
  if (mode & RBOS_GPIO_OUT) gpio[pin].level = 0;
  else gpio[pin].level = (mode & RBOS_GPIO_PULL_UP) ? 1 : 0;
  return RBOS_OK;
}

static enum rbos_status gpio_read(void *context, uint32_t pin, uint32_t *level)
{
  ++backend_calls;
  enum rbos_status status = pin_validate(context, pin);
  if (status != RBOS_OK) return status;
  ++gpio_calls;
  if (gpio_status == RBOS_OK) *level = gpio[pin].level;
  return gpio_status;
}

static enum rbos_status gpio_write(void *context, uint32_t pin, uint32_t level)
{
  ++backend_calls;
  enum rbos_status status = pin_validate(context, pin);
  if (status != RBOS_OK) return status;
  if (watched[pin]) return RBOS_BUSY;
  ++gpio_calls;
  if (gpio_status == RBOS_OK) gpio[pin].level = level;
  return gpio_status;
}

void rbos_wasm_gpio_status(enum rbos_status status) { gpio_status = status; }
unsigned int rbos_wasm_gpio_calls(void) { return gpio_calls; }
void rbos_wasm_gpio_level(uint32_t pin, uint32_t level) { if (pin < 96) gpio[pin].level = level; }
uint32_t rbos_wasm_gpio_mode(uint32_t pin) { return pin < 96 ? gpio[pin].mode : 0; }

static enum rbos_status button_watch(void *context, uint32_t pin, uint32_t generation)
{
  ++backend_calls;
  enum rbos_status status = pin_validate(context, pin);
  if (status != RBOS_OK) return status;
  bool button = false;
  for (unsigned int i = 4; i < 8; ++i) if (pin == board_pins[i]) button = true;
  if (!button) return RBOS_UNSUPPORTED;
  if (watched[pin]) return RBOS_BUSY;
  if (gpio_status != RBOS_OK) return gpio_status;
  gpio[pin].mode = RBOS_GPIO_IN | RBOS_GPIO_PULL_UP;
  gpio[pin].level = 1;
  watched[pin] = generation;
  return RBOS_OK;
}

static enum rbos_status button_unwatch(void *context, uint32_t pin, uint32_t generation)
{
  ++backend_calls;
  (void)context;
  if (pin >= 96 || watched[pin] != generation) return RBOS_IO_ERROR;
  if (gpio_status != RBOS_OK) return gpio_status;
  watched[pin] = 0;
  if (pin == 43) edge_watch.edges = 0;
  else gpio[pin].mode = RBOS_GPIO_HIGH_Z;
  return RBOS_OK;
}

static enum rbos_status gpio_edge_watch(void *context, uint32_t pin, uint32_t generation,
                                       uint32_t edges, uint32_t debounce_ms)
{
  ++backend_calls;
  enum rbos_status status = pin_validate(context, pin);
  if (status != RBOS_OK) return status;
  if (pin != 43) return RBOS_UNSUPPORTED;
  if (watched[pin]) return RBOS_BUSY;
  if (gpio_status != RBOS_OK) return gpio_status;
  watched[pin] = generation;
  edge_watch.edges = edges;
  edge_watch.debounce = debounce_ms;
  edge_watch.sampled = false;
  return RBOS_OK;
}

static bool event_take(void *context, struct rbos_event *event)
{
  ++backend_calls;
  (void)context;
  return rbos_event_queue_pop(&events, event);
}

static void event_stats(void *context, struct rbos_event_stats *stats)
{
  ++backend_calls;
  (void)context;
  *stats = (struct rbos_event_stats){ events.size, events.overflow, events.coalesced };
}

uint32_t rbos_wasm_button_generation(uint32_t pin) { return pin < 96 ? watched[pin] : 0; }
void rbos_wasm_button_edge(uint32_t pin, uint32_t level, uint32_t generation)
{
  if (pin >= 96) return;
  gpio[pin].level = level;
  struct rbos_event event = { .type = RBOS_EVENT_BUTTON, .source = pin,
    .value = level, .generation = generation ? generation : watched[pin] };
  rbos_event_queue_push(&events, &event);
}

void rbos_wasm_event_fill(void)
{
  for (unsigned int i = 0; i < RBOS_EVENT_QUEUE_CAPACITY; ++i) {
    struct rbos_event event = { .type = RBOS_EVENT_COMPLETION, .source = i };
    rbos_event_queue_push(&events, &event);
  }
}

static struct {
  int32_t quarter_celsius;
  enum rbos_status status;
  unsigned int calls;
} temperature = { .quarter_celsius = 100 };

static enum rbos_status temperature_read(void *context, int32_t *quarter_celsius)
{
  ++backend_calls;
  (void)context;
  ++temperature.calls;
  if (temperature.status == RBOS_OK) *quarter_celsius = temperature.quarter_celsius;
  return temperature.status;
}

static struct {
  int32_t raw;
  enum rbos_status status;
  uint32_t delay_ms, stop_ms, started, stopped, token;
  unsigned int calls;
  struct rbos_adc_input input;
  int active, cancelling;
} adc = { .raw = 1024 };

static int32_t uart_fixture_clock = -1;
static uint64_t fixture_us;
static bool fixture_clock_set;

void rbos_wasm_clock_set_us(uint64_t us)
{
  fixture_us = us;
  fixture_clock_set = true;
}

void rbos_wasm_gpio_edge(uint32_t level, uint32_t ms)
{
  const uint32_t pin = 43;
  uint32_t previous = gpio[pin].level;
  gpio[pin].level = level;
  if (level == previous || !(edge_watch.edges & (level ? RBOS_GPIO_RISING : RBOS_GPIO_FALLING)))
    return;
  if (edge_watch.sampled && ms - edge_watch.last < edge_watch.debounce) return;
  edge_watch.last = ms;
  edge_watch.sampled = true;
  rbos_wasm_button_edge(pin, level, watched[pin]);
}

static uint64_t monotonic_us(void *context)
{
  (void)context;
  ++backend_calls;
  return fixture_clock_set ? fixture_us : (uint64_t)(emscripten_get_now() * 1000);
}

void rbos_wasm_uart_clock(int32_t ms) { uart_fixture_clock = ms; }

static uint32_t uptime_ms(void *context)
{
  ++backend_calls;
  (void)context;
  return uart_fixture_clock < 0 ? (uint32_t)emscripten_get_now() : (uint32_t)uart_fixture_clock;
}

static enum rbos_status adc_pin_validate(void *context, uint32_t pin)
{
  ++backend_calls;
  (void)context;
  if (!pin_in_range(pin)) return RBOS_INVALID_PIN;
  return pin == 44 ? RBOS_OK : RBOS_RESERVED_PIN;
}

static enum rbos_status adc_pin_lookup(void *context, const char *label, uint32_t *pin)
{
  ++backend_calls;
  (void)context;
  if (!label || !pin) return RBOS_IO_ERROR;
  if (strcmp(label, "adc_ext0") != 0) return RBOS_INVALID_PIN;
  *pin = 44;
  return RBOS_OK;
}

static enum rbos_status adc_start(void *context, struct rbos_adc_input input, uint32_t token)
{
  ++backend_calls;
  if (adc.active) return RBOS_BUSY;
  adc.active = 1;
  adc.cancelling = 0;
  adc.started = uptime_ms(context);
  adc.token = token;
  adc.input = input;
  ++adc.calls;
  return RBOS_OK;
}

static enum rbos_status adc_poll(void *context, uint32_t token, struct rbos_adc_sample *sample)
{
  ++backend_calls;
  if (!adc.active || adc.token != token) return RBOS_IO_ERROR;
  if (adc.cancelling) {
    if ((uint32_t)(uptime_ms(context) - adc.stopped) < adc.stop_ms) return RBOS_PENDING;
    adc.active = 0;
    return RBOS_TIMEOUT;
  }
  if ((uint32_t)(uptime_ms(context) - adc.started) < adc.delay_ms) return RBOS_PENDING;
  adc.active = 0;
  if (adc.status == RBOS_OK)
    *sample = (struct rbos_adc_sample){ adc.raw, 3600000, 12 };
  return adc.status;
}

static void adc_cancel(void *context, uint32_t token)
{
  ++backend_calls;
  if (adc.active && adc.token == token && !adc.cancelling) {
    adc.cancelling = 1;
    adc.stopped = uptime_ms(context);
  }
}

void rbos_wasm_adc_configure(int32_t raw, enum rbos_status status, uint32_t delay_ms, uint32_t stop_ms)
{
  adc.raw = raw;
  adc.status = status;
  adc.delay_ms = delay_ms;
  adc.stop_ms = stop_ms;
}

unsigned int rbos_wasm_adc_calls(void) { return adc.calls; }
int rbos_wasm_adc_input(void) { return adc.input.kind; }
uint32_t rbos_wasm_adc_pin(void) { return adc.input.pin; }
int rbos_wasm_adc_active(void) { return adc.active; }

static struct {
  bool open, hold_stop, stopping;
  enum rbos_status status;
  uint16_t period, pulse, pending_period, pending_pulse;
} pwm;

static enum rbos_status pwm_validate(void *context, uint32_t pin)
{
  (void)context;
  ++backend_calls;
  return pin == board_pins[3] ? RBOS_OK : RBOS_RESERVED_PIN;
}

static enum rbos_status pwm_open(void *context, uint32_t pin)
{
  if (pwm_validate(context, pin) != RBOS_OK) return RBOS_RESERVED_PIN;
  if (pwm.open) return RBOS_BUSY;
  pwm.open = true;
  return RBOS_OK;
}

static enum rbos_status pwm_set(void *context, uint16_t period, uint16_t pulse)
{
  (void)context;
  ++backend_calls;
  if (!pwm.open || pulse > period) return RBOS_IO_ERROR;
  if (pwm.status != RBOS_OK) return pwm.status;
  if (period == pwm.pending_period && pulse == pwm.pending_pulse) return RBOS_OK;
  pwm.pending_period = period;
  pwm.pending_pulse = pulse;
  if (pwm.stopping || (pwm.pulse && pwm.pulse < pwm.period)) {
    pwm.stopping = true;
  } else {
    pwm.period = period;
    pwm.pulse = pulse;
  }
  return RBOS_OK;
}

static bool pwm_service(void *context, bool closing)
{
  (void)context;
  if (closing && pwm.pulse && pwm.pulse < pwm.period) pwm.stopping = true;
  if (pwm.stopping && pwm.hold_stop) return false;
  pwm.stopping = false;
  if (closing) {
    pwm.open = false;
    pwm.pending_period = pwm.pending_pulse = 0;
  }
  pwm.period = pwm.pending_period;
  pwm.pulse = pwm.pending_pulse;
  return closing;
}

uint16_t rbos_wasm_pwm_period(void) { return pwm.period; }
uint16_t rbos_wasm_pwm_pulse(void) { return pwm.pulse; }
void rbos_wasm_pwm_control(bool hold_stop, enum rbos_status status)
{
  pwm.hold_stop = hold_stop;
  pwm.status = status;
}

static struct {
  bool open, hold_tx, hold_close, cancelled, rx_error;
  uint32_t baud;
  uint16_t rx_count, tx_count;
  uint8_t rx[RBOS_UART_CAPACITY], tx[RBOS_UART_CAPACITY];
} uart;

static enum rbos_status uart_open(void *context, uint32_t baud)
{
  (void)context;
  ++backend_calls;
  if (uart.open) return RBOS_BUSY;
  uart.open = true;
  uart.baud = baud;
  return RBOS_OK;
}

static enum rbos_status uart_rx_available(void *context, uint16_t *count)
{
  (void)context;
  ++backend_calls;
  if (!uart.open) return RBOS_IO_ERROR;
  if (uart.rx_error) {
    uart.rx_error = false;
    return RBOS_IO_ERROR;
  }
  *count = uart.rx_count;
  return RBOS_OK;
}

static void uart_rx_take(void *context, uint8_t *data, uint16_t count)
{
  (void)context;
  memcpy(data, uart.rx, count);
  uart.rx_count -= count;
  memmove(uart.rx, uart.rx + count, uart.rx_count);
}

static void uart_complete_tx(void)
{
  if (!uart.open || uart.hold_tx || !uart.tx_count) return;
  if (!uart.cancelled) {
    uint16_t count = uart.tx_count;
    if (count > sizeof(uart.rx) - uart.rx_count) {
      count = sizeof(uart.rx) - uart.rx_count;
      uart.rx_error = true;
    }
    memcpy(uart.rx + uart.rx_count, uart.tx, count);
    uart.rx_count += count;
  }
  uart.tx_count = 0;
}

static enum rbos_status uart_tx(void *context, const uint8_t *data, uint16_t count)
{
  (void)context;
  ++backend_calls;
  if (!uart.open || count > sizeof(uart.tx)) return RBOS_IO_ERROR;
  if (uart.tx_count) return RBOS_PENDING;
  memcpy(uart.tx, data, count);
  uart.tx_count = count;
  uart.cancelled = false;
  uart_complete_tx();
  return RBOS_OK;
}

static enum rbos_status uart_tx_status(void *context)
{
  (void)context;
  ++backend_calls;
  if (!uart.open) return RBOS_IO_ERROR;
  return uart.tx_count ? RBOS_PENDING : RBOS_OK;
}

static void uart_tx_cancel(void *context)
{
  (void)context;
  uart.cancelled = true;
}

static bool uart_close(void *context)
{
  (void)context;
  if (uart.hold_close) return false;
  uart.open = uart.cancelled = uart.rx_error = false;
  uart.rx_count = uart.tx_count = 0;
  return true;
}

void rbos_wasm_uart_control(bool hold_tx, bool hold_close)
{
  uart.hold_tx = hold_tx;
  uart.hold_close = hold_close;
  uart_complete_tx();
}

uint32_t rbos_wasm_uart_baud(void) { return uart.baud; }

static struct {
  bool open, transfer_active;
  uint8_t flags, address;
  uint16_t tx_count, rx_count;
  uint32_t speed, started;
  uint8_t tx[RBOS_I2C_CAPACITY];
} i2c;

static enum rbos_status i2c_open(uint32_t frequency)
{
  ++backend_calls;
  i2c.speed = frequency;
  i2c.open = true;
  return RBOS_OK;
}

static enum rbos_status i2c_start(uint8_t address, const uint8_t *tx, uint16_t tx_count,
                                  uint16_t rx_count)
{
  ++backend_calls;
  if (!i2c.open) return RBOS_IO_ERROR;
  memcpy(i2c.tx, tx, tx_count);
  i2c.address = address;
  i2c.tx_count = tx_count;
  i2c.rx_count = rx_count;
  i2c.started = uptime_ms(NULL);
  i2c.transfer_active = true;
  return RBOS_OK;
}

static enum rbos_status i2c_poll(uint8_t *rx, uint16_t *count)
{
  ++backend_calls;
  if (i2c.flags & 1 || uptime_ms(NULL) - i2c.started < 4) return RBOS_PENDING;
  i2c.transfer_active = false;
  if (i2c.flags & 2) return RBOS_IO_ERROR;
  *count = rx ? i2c.rx_count : i2c.tx_count;
  if (*count && i2c.flags & 4) --*count;
  if (rx)
    for (uint16_t i = 0; i < *count; ++i) rx[i] = (uint8_t)(i2c.address + i);
  return RBOS_OK;
}

static void i2c_close(void)
{
  ++backend_calls;
  i2c.open = false;
  i2c.transfer_active = false;
}

static struct {
  bool open, transfer_active;
  uint8_t mode, flags;
  bool lsb_first;
  uint16_t tx_count, rx_count;
  uint32_t frequency, started;
  uint8_t tx[RBOS_SPI_CAPACITY];
} spi;

static enum rbos_status spi_configure(uint32_t frequency, uint8_t mode, bool lsb_first)
{
  ++backend_calls;
  spi.open = true;
  spi.frequency = frequency;
  spi.mode = mode;
  spi.lsb_first = lsb_first;
  return RBOS_OK;
}

static enum rbos_status spi_start(const uint8_t *tx, uint16_t tx_count, uint16_t rx_count)
{
  ++backend_calls;
  if (!spi.open || tx_count > sizeof(spi.tx) || rx_count > sizeof(spi.tx)) return RBOS_IO_ERROR;
  memcpy(spi.tx, tx, tx_count);
  spi.tx_count = tx_count;
  spi.rx_count = rx_count;
  spi.started = uptime_ms(NULL);
  spi.transfer_active = true;
  return RBOS_OK;
}

static enum rbos_status spi_poll(uint8_t *rx, uint16_t rx_count)
{
  ++backend_calls;
  if (spi.flags & 1 || uptime_ms(NULL) - spi.started < 4) return RBOS_PENDING;
  spi.transfer_active = false;
  if (spi.flags & 6 || rx_count != spi.rx_count) return RBOS_IO_ERROR;
  for (uint16_t i = 0; i < rx_count; ++i) rx[i] = (i < spi.tx_count ? spi.tx[i] : 0) ^ 0x80;
  return RBOS_OK;
}

static void spi_close(void)
{
  ++backend_calls;
  spi.open = false;
  spi.transfer_active = false;
}

void rbos_wasm_spi_control(uint8_t flags) { spi.flags = flags; }
bool rbos_wasm_spi_open(void) { return spi.open; }
bool rbos_wasm_spi_transfer_active(void) { return spi.transfer_active; }

uint32_t rbos_wasm_spi_setup(uint8_t *mode, bool *lsb_first)
{
  *mode = spi.mode;
  *lsb_first = spi.lsb_first;
  return spi.frequency;
}

const uint8_t *rbos_wasm_spi_tx(uint16_t *size)
{
  *size = spi.tx_count;
  return spi.tx;
}

void rbos_wasm_i2c_control(uint8_t flags) { i2c.flags = flags; }
bool rbos_wasm_i2c_open(void) { return i2c.open; }
bool rbos_wasm_i2c_transfer_active(void) { return i2c.transfer_active; }

uint32_t rbos_wasm_i2c_speed(void) { return i2c.speed; }

const uint8_t *rbos_wasm_i2c_tx(uint16_t *size)
{
  *size = i2c.tx_count;
  return i2c.tx;
}

struct storage_record {
  uint8_t data[RBOS_STORAGE_RECORD_MAX], size;
};
static struct storage_record storage_records[RBOS_STORAGE_KEYS], pending_storage;
static uint8_t storage_key;
static enum rbos_status storage_state;

static enum rbos_status storage_status(void *context)
{
  ++backend_calls;
  return storage_state;
}

static enum rbos_status storage_read(void *context, uint8_t key, uint8_t *record, uint8_t *size)
{
  ++backend_calls;
  *size = storage_records[key].size;
  memcpy(record, storage_records[key].data, *size);
  return RBOS_OK;
}

static enum rbos_status storage_write(void *context, uint8_t key, const uint8_t *record, uint8_t size)
{
  ++backend_calls;
  storage_key = key;
  pending_storage.size = size;
  if (size) memcpy(pending_storage.data, record, size);
  storage_state = RBOS_PENDING;
  return RBOS_OK;
}

void rbos_wasm_storage_control(int action)
{
  if (action == 0 && storage_state == RBOS_PENDING) storage_records[storage_key] = pending_storage;
  if (action == 3 && storage_records[storage_key].size) storage_records[storage_key].data[0] = 0;
  storage_state = action == 2 ? RBOS_IO_ERROR : RBOS_OK;
}

static bool rng_failed;

void rbos_wasm_rng_fail(bool fail) { rng_failed = fail; }

static enum rbos_status rng_bytes(void *context, uint8_t *data, uint16_t size)
{
  (void)context;
  ++backend_calls;
  if (rng_failed) return RBOS_IO_ERROR;
  for (uint16_t i = 0; i < size; ++i) data[i] = i;
  return RBOS_OK;
}

static enum rbos_status system_off(void *context)
{
  (void)context;
  ++backend_calls;
  if (system_off_busy) return RBOS_BUSY;
  ++system_off_requests;
  return RBOS_OK;
}

void rbos_wasm_system_off_busy(bool busy) { system_off_busy = busy; }
unsigned int rbos_wasm_system_off_requests(void) { return system_off_requests; }

static enum rbos_status nfc_start(void *context, const uint8_t *ndef, uint16_t size)
{
  (void)context;
  ++backend_calls;
  if (nfc_failure) return RBOS_IO_ERROR;
  if (nfc_ndef) return RBOS_BUSY;
  nfc_ndef = ndef;
  nfc_ndef_size = size;
  return RBOS_OK;
}

static enum rbos_status nfc_stop(void *context)
{
  (void)context;
  ++backend_calls;
  if (nfc_failure) return RBOS_IO_ERROR;
  nfc_ndef = NULL;
  nfc_ndef_size = 0;
  return RBOS_OK;
}

const uint8_t *rbos_wasm_nfc_ndef(uint16_t *size)
{
  *size = nfc_ndef_size;
  return nfc_ndef;
}

void rbos_wasm_nfc_fail(bool failure) { nfc_failure = failure; }

static struct {
  uint8_t name[RBOS_BLE_NAME_MAX], manufacturer[RBOS_BLE_NAME_WITH_MANUFACTURER_BUDGET];
  uint8_t value[RBOS_BLE_VALUE_MAX], sent[RBOS_BLE_VALUE_MAX];
  uint8_t name_size, manufacturer_size, value_size, sent_size;
  unsigned flags;
  bool queued;
} ble;

void rbos_wasm_ble_control(unsigned flags)
{
  ble.flags = flags;
  if (!(flags & 1) || (flags & 8)) ble.queued = false;
}

const uint8_t *rbos_wasm_ble_data(unsigned field, uint8_t *size)
{
  switch (field) {
  case 0: *size = ble.name_size; return ble.name;
  case 1: *size = ble.manufacturer_size; return ble.manufacturer;
  case 2: *size = ble.value_size; return ble.value;
  default: *size = ble.sent_size; return ble.sent;
  }
}

static enum rbos_status ble_advertise(const uint8_t *name, uint8_t name_size,
                                      const uint8_t *manufacturer, uint8_t manufacturer_size)
{
  ++backend_calls;
  if (ble.flags & 4) return RBOS_IO_ERROR;
  memcpy(ble.name, name, name_size);
  if (manufacturer_size) memcpy(ble.manufacturer, manufacturer, manufacturer_size);
  ble.name_size = name_size;
  ble.manufacturer_size = manufacturer_size;
  return RBOS_OK;
}

static enum rbos_status ble_close(void)
{
  ++backend_calls;
  if (ble.flags & 4) return RBOS_IO_ERROR;
  ble.name_size = ble.manufacturer_size = ble.value_size = 0;
  return RBOS_OK;
}

static enum rbos_status ble_set_value(const uint8_t *value, uint8_t size)
{
  ++backend_calls;
  if (ble.flags & 4) return RBOS_IO_ERROR;
  memcpy(ble.value, value, size);
  ble.value_size = size;
  return RBOS_OK;
}

static bool ble_connected(void) { ++backend_calls; return (ble.flags & 1) != 0; }
static bool ble_subscribed(void) { ++backend_calls; return (ble.flags & 3) == 3; }

static enum rbos_status ble_notify(void)
{
  ++backend_calls;
  if (ble.flags & 4) return RBOS_IO_ERROR;
  if ((ble.flags & 3) != 3 || ble.queued || (ble.flags & 16)) return RBOS_BUSY;
  memcpy(ble.sent, ble.value, ble.value_size);
  ble.sent_size = ble.value_size;
  ble.queued = true;
  return RBOS_OK;
}

static struct rbos_backend backend = {
  .rng_bytes = rng_bytes,
  .monotonic_us = monotonic_us,
  .pin_lookup = pin_lookup, .pin_validate = pin_validate,
  .gpio_configure = gpio_configure, .gpio_read = gpio_read, .gpio_write = gpio_write,
  .button_watch = button_watch, .button_unwatch = button_unwatch,
  .gpio_edge_watch = gpio_edge_watch,
  .event_take = event_take, .event_stats = event_stats,
  .temperature_read = temperature_read, .uptime_ms = uptime_ms,
  .adc_pin_lookup = adc_pin_lookup, .adc_pin_validate = adc_pin_validate,
  .adc_start = adc_start, .adc_poll = adc_poll, .adc_cancel = adc_cancel,
  .pwm_validate = pwm_validate, .pwm_open = pwm_open, .pwm_set = pwm_set, .pwm_service = pwm_service,
  .uart_open = uart_open, .uart_rx_available = uart_rx_available, .uart_rx_take = uart_rx_take,
  .uart_tx = uart_tx, .uart_tx_status = uart_tx_status, .uart_tx_cancel = uart_tx_cancel,
  .uart_close = uart_close,
  .i2c_open = i2c_open, .i2c_start = i2c_start, .i2c_poll = i2c_poll, .i2c_close = i2c_close,
  .spi_configure = spi_configure, .spi_start = spi_start, .spi_poll = spi_poll, .spi_close = spi_close,
  .storage_status = storage_status, .storage_read = storage_read, .storage_write = storage_write,
  .system_off = system_off,
  .nfc_start = nfc_start, .nfc_stop = nfc_stop,
  .ble_advertise = ble_advertise, .ble_close = ble_close,
  .ble_set_value = ble_set_value, .ble_notify = ble_notify,
  .ble_connected = ble_connected, .ble_subscribed = ble_subscribed,
};

const struct rbos_backend *rbos_wasm_backend(void)
{
  return &backend;
}

void rbos_wasm_temperature_configure(int32_t quarter_celsius, enum rbos_status status)
{
  temperature.quarter_celsius = quarter_celsius;
  temperature.status = status;
}

void rbos_wasm_temperature_available(int available)
{
  backend.temperature_read = available ? temperature_read : NULL;
}

unsigned int rbos_wasm_temperature_calls(void)
{
  return temperature.calls;
}

unsigned int rbos_wasm_backend_calls(void) { return backend_calls; }
