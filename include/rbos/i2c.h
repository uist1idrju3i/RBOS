#ifndef RBOS_I2C_H
#define RBOS_I2C_H

#include "rbos/backend.h"

#define RBOS_I2C_CAPACITY 256

void rbos_i2c_define(const struct rbos_backend *backend);
void rbos_i2c_service(void);

#endif
