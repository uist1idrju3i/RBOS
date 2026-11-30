#ifndef RBOS_NRF_I2C_H
#define RBOS_NRF_I2C_H

#include "rbos/i2c.h"

enum rbos_status rbos_nrf_i2c_open(uint32_t frequency);
enum rbos_status rbos_nrf_i2c_start(uint8_t address, const uint8_t *tx, uint16_t tx_count,
                                   uint16_t rx_count);
enum rbos_status rbos_nrf_i2c_poll(uint8_t *rx, uint16_t *count);
void rbos_nrf_i2c_close(void);
void rbos_nrf_i2c_service(void);
bool rbos_nrf_i2c_busy(void);

#endif
