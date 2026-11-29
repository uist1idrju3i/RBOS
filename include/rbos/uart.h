#ifndef RBOS_UART_H
#define RBOS_UART_H

#include "rbos/backend.h"

#define RBOS_UART_CAPACITY 256

static inline bool rbos_uart_supported_baud(uint32_t baud)
{
  return baud == 9600 || baud == 19200 || baud == 38400 || baud == 57600 || baud == 115200;
}

void rbos_uart_define(const struct rbos_backend *backend);
void rbos_uart_service(void);

#endif
