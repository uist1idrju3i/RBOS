#ifndef RBOS_NRF_SPI_H
#define RBOS_NRF_SPI_H

#include "rbos/spi.h"

enum rbos_status rbos_nrf_spi_configure(uint32_t frequency, uint8_t mode, bool lsb_first);
enum rbos_status rbos_nrf_spi_start(const uint8_t *tx, uint16_t tx_count, uint16_t rx_count);
enum rbos_status rbos_nrf_spi_poll(uint8_t *rx, uint16_t rx_count);
void rbos_nrf_spi_close(void);
void rbos_nrf_spi_service(void);
bool rbos_nrf_spi_busy(void);

#endif
