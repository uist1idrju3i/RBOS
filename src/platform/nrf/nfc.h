#ifndef RBOS_NRF_NFC_H
#define RBOS_NRF_NFC_H

#include "rbos/backend.h"

#define RBOS_NFC_PIN_1 34u
#define RBOS_NFC_PIN_2 35u

enum rbos_status rbos_nrf_nfc_start(void *context, const uint8_t *ndef, uint16_t size);
enum rbos_status rbos_nrf_nfc_stop(void *context);
bool rbos_nrf_nfc_active(void);

#endif
