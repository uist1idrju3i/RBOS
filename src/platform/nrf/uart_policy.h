#ifndef RBOS_NRF_UART_POLICY_H
#define RBOS_NRF_UART_POLICY_H

#include <board-config.h>
#include <zephyr/devicetree.h>
#include <zephyr/sys/util.h>
#include "adc_pins.h"
#include "pwm_policy.h"

#define RBOS_UART_NODE DT_NODELABEL(rbos_uart_port)
#define RBOS_UART_TX DT_PROP(RBOS_UART_NODE, tx_pin)
#define RBOS_UART_RX DT_PROP(RBOS_UART_NODE, rx_pin)
#define RBOS_UART_USES(pin) ((pin) == RBOS_UART_TX || (pin) == RBOS_UART_RX)

BUILD_ASSERT(!IS_ENABLED(CONFIG_SHELL) &&
             !IS_ENABLED(CONFIG_SERIAL) &&
             !IS_ENABLED(CONFIG_NRFX_SPIM30) && !IS_ENABLED(CONFIG_NRFX_SPIS30) &&
             !IS_ENABLED(CONFIG_NRFX_TWIM30) && !IS_ENABLED(CONFIG_NRFX_TWIS30) &&
             !DT_NODE_HAS_STATUS_OKAY(DT_NODELABEL(uart30)) &&
             !DT_NODE_HAS_STATUS_OKAY(DT_NODELABEL(spi30)) &&
             !DT_NODE_HAS_STATUS_OKAY(DT_NODELABEL(i2c30)),
             "SERIAL30 may only be owned by RBOS UART");
BUILD_ASSERT(!RBOS_UART_USES(RBOS_ADC_PIN) && !RBOS_UART_USES(RBOS_PWM_PIN) &&
             !RBOS_UART_USES(BOARD_CONSOLE_UARTE_PIN_TX) &&
             !RBOS_UART_USES(BOARD_CONSOLE_UARTE_PIN_CTS),
             "UART pin conflicts with another board function");
#define UART_EXCLUDE_GPIO(node) \
  BUILD_ASSERT(!RBOS_UART_USES(DT_PROP(node, pin)), "UART pin conflicts with GPIO/Button");
DT_FOREACH_CHILD_STATUS_OKAY(DT_NODELABEL(rbos_gpio_pins), UART_EXCLUDE_GPIO)
#undef UART_EXCLUDE_GPIO
BUILD_ASSERT(DT_NODE_HAS_STATUS_OKAY(RBOS_UART_NODE) && RBOS_UART_TX == 0 && RBOS_UART_RX == 1,
             "RBOS UART requires UARTE30 TX P0.00 / RX P0.01");

#endif
