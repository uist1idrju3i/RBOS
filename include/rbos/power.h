#ifndef RBOS_POWER_H
#define RBOS_POWER_H

#include "rbos/native.h"

void rbos_power_define(const struct rbos_backend *backend);
void rbos_power_set_system_vm(mrbc_vm *vm);

#endif
