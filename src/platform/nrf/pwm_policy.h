#ifndef RBOS_NRF_PWM_POLICY_H
#define RBOS_NRF_PWM_POLICY_H

#include <board-config.h>
#include <hal/nrf_gpio.h>
#include <hal/nrf_pwm.h>
#include <zephyr/devicetree.h>
#include <zephyr/sys/util.h>
#include "adc_pins.h"

#define RBOS_PWM_OUTPUT DT_PHANDLE(DT_NODELABEL(rbos_pwm_output), output)
#define RBOS_PWM_PIN DT_PROP(RBOS_PWM_OUTPUT, pin)
#define RBOS_PWM_INSTANCE NRF_PWM20

BUILD_ASSERT(DT_SAME_NODE(RBOS_PWM_OUTPUT, DT_NODELABEL(led3)) &&
             DT_NODE_HAS_STATUS_OKAY(RBOS_PWM_OUTPUT) &&
             !DT_PROP(RBOS_PWM_OUTPUT, active_low) &&
             RBOS_PWM_PIN == NRF_PIN_PORT_TO_PIN_NUMBER(14, 1),
             "PWM output must be active-high DK LED3 (P1.14)");
BUILD_ASSERT(RBOS_PWM_PIN != RBOS_ADC_PIN && RBOS_PWM_PIN != BOARD_CONSOLE_UARTE_PIN_TX &&
             RBOS_PWM_PIN != BOARD_CONSOLE_UARTE_PIN_CTS &&
             RBOS_PWM_PIN != DT_PROP(DT_NODELABEL(led0), pin) &&
             RBOS_PWM_PIN != DT_PROP(DT_NODELABEL(led1), pin) &&
             RBOS_PWM_PIN != DT_PROP(DT_NODELABEL(led2), pin) &&
             RBOS_PWM_PIN != DT_PROP(DT_ALIAS(sw0), pin) &&
             RBOS_PWM_PIN != DT_PROP(DT_ALIAS(sw1), pin) &&
             RBOS_PWM_PIN != DT_PROP(DT_ALIAS(sw2), pin) &&
             RBOS_PWM_PIN != DT_PROP(DT_ALIAS(sw3), pin),
             "PWM output conflicts with another board function");
BUILD_ASSERT(!DT_NODE_HAS_STATUS_OKAY(DT_NODELABEL(pwm20)) && !IS_ENABLED(CONFIG_PWM) &&
             !IS_ENABLED(CONFIG_NRFX_PWM20),
             "PWM20 may only be owned by RBOS");
#define PWM_CHECK_OTHER_PIN(node) \
  BUILD_ASSERT(DT_SAME_NODE(node, RBOS_PWM_OUTPUT) || DT_PROP(node, pin) != RBOS_PWM_PIN, \
               "PWM output duplicates another GPIO entry");
DT_FOREACH_CHILD_STATUS_OKAY(DT_NODELABEL(rbos_gpio_pins), PWM_CHECK_OTHER_PIN)
#undef PWM_CHECK_OTHER_PIN

#endif
