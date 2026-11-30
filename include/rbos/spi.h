#ifndef RBOS_SPI_H
#define RBOS_SPI_H

#include "rbos/backend.h"

#define RBOS_SPI_CAPACITY 256

void rbos_spi_define(const struct rbos_backend *backend);
void rbos_spi_service(void);

#endif
