#ifndef RBOS_PWM_H
#define RBOS_PWM_H

#include "rbos/backend.h"

#define RBOS_PWM_PERIOD_MIN 2u
#define RBOS_PWM_PERIOD_MAX 32767u

void rbos_pwm_define(const struct rbos_backend *backend);
void rbos_pwm_service(void);

#endif
