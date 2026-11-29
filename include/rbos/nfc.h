#ifndef RBOS_NFC_H
#define RBOS_NFC_H

#include "rbos/backend.h"

#define RBOS_NFC_NDEF_MAX 988

void rbos_nfc_define(const struct rbos_backend *backend);
void rbos_nfc_service(void);

#endif
