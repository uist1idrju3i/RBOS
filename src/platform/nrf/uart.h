#ifndef RBOS_NRF_UART_H
#define RBOS_NRF_UART_H

#include "rbos/uart.h"

enum rbos_status rbos_nrf_uart_open(void *context, uint32_t baud);
enum rbos_status rbos_nrf_uart_rx_available(void *context, uint16_t *count);
void rbos_nrf_uart_rx_take(void *context, uint8_t *data, uint16_t count);
enum rbos_status rbos_nrf_uart_tx(void *context, const uint8_t *data, uint16_t count);
enum rbos_status rbos_nrf_uart_tx_status(void *context);
void rbos_nrf_uart_tx_cancel(void *context);
bool rbos_nrf_uart_close(void *context);

bool rbos_nrf_uart_busy(void);
#endif
