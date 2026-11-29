#ifndef RBOS_BLE_H
#define RBOS_BLE_H

#include "rbos/backend.h"

#define RBOS_BLE_NAME_MAX 26
#define RBOS_BLE_NAME_WITH_MANUFACTURER_BUDGET 24
#define RBOS_BLE_VALUE_MAX 20

void rbos_ble_define(const struct rbos_backend *backend);
void rbos_ble_service(void);

#endif
