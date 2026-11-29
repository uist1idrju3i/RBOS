#ifndef RBOS_STORAGE_H
#define RBOS_STORAGE_H

#include "rbos/backend.h"

#define RBOS_STORAGE_KEYS 8
#define RBOS_STORAGE_VALUE_MAX 24
#define RBOS_STORAGE_RECORD_MAX (1 + RBOS_STORAGE_VALUE_MAX)

void rbos_storage_define(const struct rbos_backend *backend);

#endif
