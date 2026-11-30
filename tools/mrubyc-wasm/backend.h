#ifndef RBOS_WASM_BACKEND_H
#define RBOS_WASM_BACKEND_H

#include "rbos/backend.h"

void rbos_wasm_i2c_control(uint8_t flags);
bool rbos_wasm_i2c_open(void);
bool rbos_wasm_i2c_transfer_active(void);
void rbos_wasm_spi_control(uint8_t flags);
bool rbos_wasm_spi_open(void);
bool rbos_wasm_spi_transfer_active(void);
uint32_t rbos_wasm_spi_setup(uint8_t *mode, bool *lsb_first);
const uint8_t *rbos_wasm_spi_tx(uint16_t *size);
uint32_t rbos_wasm_i2c_speed(void);
const uint8_t *rbos_wasm_i2c_tx(uint16_t *size);

void rbos_wasm_uart_control(bool hold_tx, bool hold_close);
void rbos_wasm_storage_control(int action);
void rbos_wasm_rng_fail(bool fail);
void rbos_wasm_clock_set_us(uint64_t us);
void rbos_wasm_system_off_busy(bool busy);
unsigned int rbos_wasm_system_off_requests(void);
const uint8_t *rbos_wasm_nfc_ndef(uint16_t *size);
void rbos_wasm_nfc_fail(bool failure);
void rbos_wasm_ble_control(unsigned flags);
const uint8_t *rbos_wasm_ble_data(unsigned field, uint8_t *size);
uint32_t rbos_wasm_uart_baud(void);
void rbos_wasm_uart_clock(int32_t ms);

uint16_t rbos_wasm_pwm_period(void);
uint16_t rbos_wasm_pwm_pulse(void);
void rbos_wasm_pwm_control(bool hold_stop, enum rbos_status status);

const struct rbos_backend *rbos_wasm_backend(void);
unsigned int rbos_wasm_backend_calls(void);
void rbos_wasm_gpio_status(enum rbos_status status);
unsigned int rbos_wasm_gpio_calls(void);
void rbos_wasm_gpio_level(uint32_t pin, uint32_t level);
void rbos_wasm_gpio_edge(uint32_t level, uint32_t ms);
uint32_t rbos_wasm_gpio_mode(uint32_t pin);
uint32_t rbos_wasm_button_generation(uint32_t pin);
void rbos_wasm_button_edge(uint32_t pin, uint32_t level, uint32_t generation);
void rbos_wasm_event_fill(void);
void rbos_wasm_temperature_configure(int32_t quarter_celsius, enum rbos_status status);
void rbos_wasm_temperature_available(int available);
unsigned int rbos_wasm_temperature_calls(void);
void rbos_wasm_adc_configure(int32_t raw, enum rbos_status status, uint32_t delay_ms,
                              uint32_t stop_ms);
unsigned int rbos_wasm_adc_calls(void);
int rbos_wasm_adc_input(void);
uint32_t rbos_wasm_adc_pin(void);
int rbos_wasm_adc_active(void);

#endif
