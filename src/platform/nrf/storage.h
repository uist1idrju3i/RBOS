#ifndef RBOS_NRF_STORAGE_H
#define RBOS_NRF_STORAGE_H

#include "rbos/storage.h"

void rbos_nrf_storage_start(void);
enum rbos_status rbos_nrf_storage_status(void *context);
enum rbos_status rbos_nrf_storage_read(void *context, uint8_t key, uint8_t *record, uint8_t *size);
enum rbos_status rbos_nrf_storage_write(void *context, uint8_t key, const uint8_t *record, uint8_t size);

bool rbos_nrf_storage_busy(void);
#endif
