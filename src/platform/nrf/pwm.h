#ifndef RBOS_NRF_PWM_H
#define RBOS_NRF_PWM_H

#include "rbos/backend.h"

enum rbos_status rbos_nrf_pwm_validate(void *context, uint32_t pin);
enum rbos_status rbos_nrf_pwm_open(void *context, uint32_t pin);
enum rbos_status rbos_nrf_pwm_set(void *context, uint16_t period, uint16_t pulse);
bool rbos_nrf_pwm_service(void *context, bool closing);

bool rbos_nrf_pwm_busy(void);
#endif
