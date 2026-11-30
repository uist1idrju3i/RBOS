#include <stddef.h>
#include <cmsis_core.h>
#include <nrf_error.h>
#include <nrf_sdm.h>
#include <nrf_soc.h>
#include <psa/crypto.h>
#include <zephyr/sys/util.h>
#include "backend.h"
#include "clock.h"
#if defined(CONFIG_RBOS_BLE)
#include "ble_peripheral.h"
#endif
#if defined(CONFIG_RBOS_NFC)
#include "nfc.h"
#endif
#if defined(CONFIG_RBOS_SYSTEM_OFF)
#include "power.h"
#endif
#if defined(CONFIG_RBOS_STORAGE)
#include "storage.h"
#endif
#if defined(CONFIG_RBOS_UART)
#include "uart.h"
#endif
#if defined(CONFIG_RBOS_I2C)
#include "i2c.h"
#endif
#if defined(CONFIG_RBOS_SPI)
#include "spi.h"
#endif
#if defined(CONFIG_RBOS_GPIO)
#include "gpio.h"
#include "button.h"
#include "pwm.h"
#endif
#if defined(CONFIG_NRFX_SAADC)
#include "adc.h"
#endif

#if !defined(CONFIG_SOFTDEVICE_S115) || !CONFIG_SOFTDEVICE_S115
#error "The temperature backend requires S115"
#endif

static enum rbos_status temperature_read(void *context, int32_t *quarter_celsius)
{
  (void)context;
  if (!quarter_celsius || __get_IPSR() || __get_PRIMASK() ||
      __get_BASEPRI() || __get_FAULTMASK()) return RBOS_IO_ERROR;
  uint8_t enabled = 0;
  if (sd_softdevice_is_enabled(&enabled) != NRF_SUCCESS || !enabled) return RBOS_IO_ERROR;
  int32_t measured;
  if (sd_temp_get(&measured) != NRF_SUCCESS) return RBOS_IO_ERROR;
  *quarter_celsius = measured;
  return RBOS_OK;
}

BUILD_ASSERT(IS_ENABLED(CONFIG_PSA_CRYPTO_SYS_INIT) &&
             IS_ENABLED(CONFIG_PSA_ACCEL_GENERATE_RANDOM) &&
             IS_ENABLED(CONFIG_PSA_USE_CRACEN_CTR_DRBG_DRIVER));

static enum rbos_status rng_bytes(void *context, uint8_t *data, uint16_t size)
{
  (void)context;
  return psa_generate_random(data, size) == PSA_SUCCESS ? RBOS_OK : RBOS_IO_ERROR;
}

const struct rbos_backend *rbos_nrf_backend(void)
{
  static const struct rbos_backend backend = {
#if defined(CONFIG_RBOS_GPIO)
    .pin_lookup = rbos_nrf_pin_lookup, .pin_validate = rbos_nrf_pin_validate,
    .gpio_configure = rbos_nrf_gpio_configure, .gpio_read = rbos_nrf_gpio_read,
    .gpio_write = rbos_nrf_gpio_write,
    .button_watch = rbos_nrf_button_watch, .button_unwatch = rbos_nrf_button_unwatch,
    .gpio_edge_watch = rbos_nrf_gpio_edge_watch,
    .event_take = rbos_nrf_event_take, .event_stats = rbos_nrf_event_stats,
    .pwm_validate = rbos_nrf_pwm_validate, .pwm_open = rbos_nrf_pwm_open,
    .pwm_set = rbos_nrf_pwm_set, .pwm_service = rbos_nrf_pwm_service,
#endif
    .temperature_read = temperature_read,
    .rng_bytes = rng_bytes,
    .monotonic_us = rbos_nrf_monotonic_us,
#if defined(CONFIG_RBOS_BLE)
    .ble_advertise = rbos_nrf_ble_advertise, .ble_close = rbos_nrf_ble_close,
    .ble_set_value = rbos_nrf_ble_set_value, .ble_notify = rbos_nrf_ble_notify,
    .ble_connected = rbos_nrf_ble_connected, .ble_subscribed = rbos_nrf_ble_subscribed,
#endif
#if defined(CONFIG_RBOS_NFC)
    .nfc_start = rbos_nrf_nfc_start, .nfc_stop = rbos_nrf_nfc_stop,
#endif
#if defined(CONFIG_RBOS_SYSTEM_OFF)
    .system_off = rbos_nrf_system_off,
#endif
#if defined(CONFIG_RBOS_STORAGE)
    .storage_status = rbos_nrf_storage_status, .storage_read = rbos_nrf_storage_read,
    .storage_write = rbos_nrf_storage_write,
#endif
#if defined(CONFIG_RBOS_UART)
    .uart_open = rbos_nrf_uart_open, .uart_rx_available = rbos_nrf_uart_rx_available,
    .uart_rx_take = rbos_nrf_uart_rx_take, .uart_tx = rbos_nrf_uart_tx,
    .uart_tx_status = rbos_nrf_uart_tx_status, .uart_tx_cancel = rbos_nrf_uart_tx_cancel,
    .uart_close = rbos_nrf_uart_close,
#endif
#if defined(CONFIG_RBOS_I2C)
    .i2c_open = rbos_nrf_i2c_open, .i2c_start = rbos_nrf_i2c_start,
    .i2c_poll = rbos_nrf_i2c_poll, .i2c_close = rbos_nrf_i2c_close,
#endif
#if defined(CONFIG_RBOS_SPI)
    .spi_configure = rbos_nrf_spi_configure, .spi_start = rbos_nrf_spi_start,
    .spi_poll = rbos_nrf_spi_poll, .spi_close = rbos_nrf_spi_close,
#endif
#if defined(CONFIG_NRFX_SAADC)
    .uptime_ms = rbos_nrf_uptime_ms, .adc_start = rbos_nrf_adc_start,
    .adc_pin_lookup = rbos_nrf_adc_pin_lookup,
    .adc_pin_validate = rbos_nrf_adc_pin_validate,
    .adc_poll = rbos_nrf_adc_poll, .adc_cancel = rbos_nrf_adc_cancel,
#endif
  };
  return &backend;
}
