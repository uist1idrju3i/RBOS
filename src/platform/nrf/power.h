#ifndef RBOS_NRF_POWER_H
#define RBOS_NRF_POWER_H

#include <stdint.h>
#include "rbos/backend.h"

#define RBOS_WAKE_BUTTON DT_ALIAS(sw1)
#define RBOS_WAKE_PIN DT_PROP(RBOS_WAKE_BUTTON, pin)

enum rbos_status rbos_nrf_system_off(void *context);
void rbos_nrf_power_enter(void);

#endif
