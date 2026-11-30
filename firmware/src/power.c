#include <errno.h>
#include <bm/softdevice_handler/nrf_sdh.h>
#include <hal/nrf_gpio.h>
#include <zephyr/devicetree.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/reboot.h>
#include "runtime.h"
#include "mcumgr_reset.h"
#include "adc.h"
#include "button.h"
#if defined(CONFIG_RBOS_I2C)
#include "i2c.h"
#endif
#if defined(CONFIG_RBOS_NFC)
#include "nfc.h"
#endif
#include "power.h"
#include "pwm.h"
#include "storage.h"
#if defined(CONFIG_RBOS_SPI)
#include "spi.h"
#endif
#include "uart.h"

BUILD_ASSERT(IS_ENABLED(CONFIG_NRF_SDH_DISPATCH_MODEL_SCHED));
BUILD_ASSERT(!IS_ENABLED(CONFIG_MULTITHREADING) && !IS_ENABLED(CONFIG_SETTINGS) &&
             !IS_ENABLED(CONFIG_PEER_MANAGER));
BUILD_ASSERT(CONFIG_NRF_SDH_BLE_TOTAL_LINK_COUNT == 1);

enum rbos_status rbos_nrf_system_off(void *context)
{
	(void)context;
	if (IS_ENABLED(CONFIG_RBOS_RETENTION_FIXTURE) || rbos_mcumgr_busy() ||
	    rbos_nrf_adc_busy() || rbos_nrf_pwm_busy() || rbos_nrf_button_owns(RBOS_WAKE_PIN))
		return RBOS_BUSY;
#if defined(CONFIG_RBOS_I2C)
	if (rbos_nrf_i2c_busy()) return RBOS_BUSY;
#endif
#if defined(CONFIG_RBOS_SPI)
	if (rbos_nrf_spi_busy()) return RBOS_BUSY;
#endif
#if defined(CONFIG_RBOS_NFC)
	if (rbos_nrf_nfc_active()) return RBOS_BUSY;
#endif
#if defined(CONFIG_RBOS_UART)
	if (rbos_nrf_uart_busy()) return RBOS_BUSY;
#endif
#if defined(CONFIG_RBOS_STORAGE)
	if (rbos_nrf_storage_busy()) return RBOS_BUSY;
#endif
	uint32_t pin = RBOS_WAKE_PIN;
	NRF_GPIO_Type *port = nrf_gpio_pin_port_decode(&pin);
	uint32_t cfg = port->PIN_CNF[pin];
	nrf_gpio_cfg_input(RBOS_WAKE_PIN, NRF_GPIO_PIN_PULLUP);
	k_busy_wait(5);
	if (!nrf_gpio_pin_read(RBOS_WAKE_PIN) || rbos_ble_stop_advertising()) {
		port->PIN_CNF[pin] = cfg;
		return RBOS_BUSY;
	}

	int err = nrf_sdh_disable_request();
	if (err && err != -EALREADY) sys_reboot(SYS_REBOOT_COLD);
	rbos_nrf_power_enter();
	CODE_UNREACHABLE;
}
