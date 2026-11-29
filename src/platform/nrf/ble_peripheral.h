#ifndef RBOS_NRF_BLE_PERIPHERAL_H
#define RBOS_NRF_BLE_PERIPHERAL_H

#include <ble.h>
#include "rbos/ble.h"

uint32_t rbos_nrf_ble_configure(void);
uint32_t rbos_nrf_ble_add(void);
bool rbos_nrf_ble_event(const ble_evt_t *event);
enum rbos_status rbos_nrf_ble_advertise(const uint8_t *name, uint8_t size,
                                      const uint8_t *manufacturer, uint8_t manufacturer_size);
enum rbos_status rbos_nrf_ble_close(void);
enum rbos_status rbos_nrf_ble_set_value(const uint8_t *data, uint8_t size);
enum rbos_status rbos_nrf_ble_notify(void);
bool rbos_nrf_ble_connected(void);
bool rbos_nrf_ble_subscribed(void);

#endif
