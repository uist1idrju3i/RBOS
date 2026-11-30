#ifndef RBOS_BACKEND_H
#define RBOS_BACKEND_H

#include <stdint.h>
#include "rbos/event_queue.h"

enum rbos_status {
  RBOS_OK,
  RBOS_IO_ERROR,
  RBOS_BUSY,
  RBOS_TIMEOUT,
  RBOS_PENDING,
  RBOS_INVALID_PIN,
  RBOS_RESERVED_PIN,
  RBOS_UNSUPPORTED,
};

enum rbos_adc_kind { RBOS_ADC_DVDD, RBOS_ADC_AVDD, RBOS_ADC_VDD, RBOS_ADC_EXTERNAL };
enum rbos_gpio_edge { RBOS_GPIO_RISING = 1, RBOS_GPIO_FALLING = 2 };

struct rbos_adc_input {
  enum rbos_adc_kind kind;
  uint32_t pin;
};

struct rbos_adc_sample {
  int32_t raw;
  int32_t full_scale_uv;
  uint8_t bits;
};

struct rbos_backend {
  void *context;
  /* Lookup and validation do not configure or access GPIO registers. */
  enum rbos_status (*pin_lookup)(void *context, const char *label, uint32_t *pin);
  enum rbos_status (*pin_validate)(void *context, uint32_t pin);
  enum rbos_status (*gpio_configure)(void *context, uint32_t pin, uint32_t mode);
  enum rbos_status (*gpio_read)(void *context, uint32_t pin, uint32_t *level);
  enum rbos_status (*gpio_write)(void *context, uint32_t pin, uint32_t level);
  /* Watch/unwatch are synchronous and IRQ-serialized. Failed watch owns nothing;
     successful unwatch guarantees no further producer for this generation. */
  enum rbos_status (*button_watch)(void *context, uint32_t pin, uint32_t generation);
  enum rbos_status (*gpio_edge_watch)(void *context, uint32_t pin, uint32_t generation,
                                     uint32_t edges, uint32_t debounce_ms);
  enum rbos_status (*button_unwatch)(void *context, uint32_t pin, uint32_t generation);
  bool (*event_take)(void *context, struct rbos_event *event);
  void (*event_stats)(void *context, struct rbos_event_stats *stats);
  /* Borrow the output until return, and write it only on RBOS_OK. */
  enum rbos_status (*temperature_read)(void *context, int32_t *quarter_celsius);
  uint32_t (*uptime_ms)(void *context);
  enum rbos_status (*adc_pin_lookup)(void *context, const char *label, uint32_t *pin);
  enum rbos_status (*adc_pin_validate)(void *context, uint32_t pin);
  /* A failed start owns no resources. Never retain caller output pointers. */
  enum rbos_status (*adc_start)(void *context, struct rbos_adc_input input, uint32_t token);
  /* PENDING retains DMA ownership; any terminal status guarantees quiescence.
     Only OK writes the output. Calls and cancellation run in foreground. */
  enum rbos_status (*adc_poll)(void *context, uint32_t token, struct rbos_adc_sample *sample);
  /* Nonblocking. Keep polling until STOP is acknowledged; never reuse early. */
  void (*adc_cancel)(void *context, uint32_t token);
  enum rbos_status (*pwm_validate)(void *context, uint32_t pin);
  enum rbos_status (*pwm_open)(void *context, uint32_t pin);
  enum rbos_status (*pwm_set)(void *context, uint16_t period, uint16_t pulse);
  bool (*pwm_service)(void *context, bool closing);
  enum rbos_status (*uart_open)(void *context, uint32_t baud);
  enum rbos_status (*uart_rx_available)(void *context, uint16_t *count);
  void (*uart_rx_take)(void *context, uint8_t *data, uint16_t count);
  /* TX copies caller bytes before returning; PENDING accepts no bytes. */
  enum rbos_status (*uart_tx)(void *context, const uint8_t *data, uint16_t count);
  enum rbos_status (*uart_tx_status)(void *context);
  void (*uart_tx_cancel)(void *context);
  bool (*uart_close)(void *context);
  enum rbos_status (*i2c_open)(uint32_t frequency);
  enum rbos_status (*i2c_start)(uint8_t address, const uint8_t *tx, uint16_t tx_count,
                               uint16_t rx_count);
  enum rbos_status (*i2c_poll)(uint8_t *rx, uint16_t *count);
  void (*i2c_close)(void);
  enum rbos_status (*spi_configure)(uint32_t frequency, uint8_t mode, bool lsb_first);
  enum rbos_status (*spi_start)(const uint8_t *tx, uint16_t tx_count, uint16_t rx_count);
  enum rbos_status (*spi_poll)(uint8_t *rx, uint16_t rx_count);
  void (*spi_close)(void);
  enum rbos_status (*storage_status)(void *context);
  enum rbos_status (*storage_read)(void *context, uint8_t key, uint8_t *record, uint8_t *size);
  enum rbos_status (*storage_write)(void *context, uint8_t key, const uint8_t *record, uint8_t size);
  enum rbos_status (*rng_bytes)(void *context, uint8_t *data, uint16_t size);
  uint64_t (*monotonic_us)(void *context);
  enum rbos_status (*system_off)(void *context);
  /* Borrow NDEF until successful stop. Failed start retains no payload. */
  enum rbos_status (*nfc_start)(void *context, const uint8_t *ndef, uint16_t size);
  enum rbos_status (*nfc_stop)(void *context);
  enum rbos_status (*ble_advertise)(const uint8_t *name, uint8_t name_size,
                                   const uint8_t *manufacturer, uint8_t manufacturer_size);
  enum rbos_status (*ble_close)(void);
  enum rbos_status (*ble_set_value)(const uint8_t *data, uint8_t size);
  enum rbos_status (*ble_notify)(void);
  bool (*ble_connected)(void);
  bool (*ble_subscribed)(void);
};

#endif
