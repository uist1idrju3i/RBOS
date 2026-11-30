import shutil
import unittest

import test_nrf_i2c
import test_temperature


HEADERS = test_nrf_i2c.HEADERS | {
    "nrfx_spim.h": """
#pragma once
#include <stdbool.h>
#include <stdint.h>
#define __aligned(n) __attribute__((aligned(n)))
#define NRF_SPIM22 0
#define NRFX_IRQ_NUMBER_GET(reg) 200
#define NRF_SPIM_PIN_NOT_CONNECTED UINT32_MAX
#define NRF_SPIM_ALL_INTS_MASK 1u
#define NRFX_SPIM_INSTANCE(reg) {reg}
#define NRFX_SPIM_DEFAULT_CONFIG(sck, mosi, miso, ss) {.ss_pin = ss}
#define NRFX_SPIM_XFER_TRX(tx, nt, rx, nr) {tx, rx, nt, nr}
typedef enum { NRF_SPIM_MODE_0, NRF_SPIM_MODE_1, NRF_SPIM_MODE_2, NRF_SPIM_MODE_3 } nrf_spim_mode_t;
enum { NRF_SPIM_BIT_ORDER_MSB_FIRST, NRF_SPIM_BIT_ORDER_LSB_FIRST };
enum { NRF_SPIM_EVENT_END, NRF_SPIM_EVENT_STARTED, NRF_SPIM_EVENT_STOPPED, NRF_SPIM_TASK_STOP };
typedef struct { int unused; } NRF_SPIM_Type;
typedef struct { NRF_SPIM_Type *p_reg; } nrfx_spim_t;
typedef struct { unsigned frequency, mode, bit_order, orc, irq_priority, ss_pin; } nrfx_spim_config_t;
typedef struct {
  const uint8_t *p_tx_buffer;
  uint8_t *p_rx_buffer;
  uint16_t tx_length, rx_length;
} nrfx_spim_xfer_desc_t;
typedef struct { nrfx_spim_xfer_desc_t xfer_desc; } nrfx_spim_event_t;
typedef void (*spim_handler)(const nrfx_spim_event_t *, void *);
int nrfx_spim_init(nrfx_spim_t *, const nrfx_spim_config_t *, spim_handler, void *);
int nrfx_spim_reconfigure(nrfx_spim_t *, const nrfx_spim_config_t *);
void nrfx_spim_uninit(nrfx_spim_t *);
int nrfx_spim_xfer(nrfx_spim_t *, const nrfx_spim_xfer_desc_t *, unsigned);
void nrfx_spim_irq_handler(nrfx_spim_t *);
bool nrf_gpio_pin_present_check(unsigned);
bool nrf_spim_event_check(const NRF_SPIM_Type *, int);
void nrf_spim_event_clear(NRF_SPIM_Type *, int);
void nrf_spim_task_trigger(NRF_SPIM_Type *, int);
void nrf_spim_int_disable(NRF_SPIM_Type *, unsigned);
unsigned nrf_spim_tx_amount_get(const NRF_SPIM_Type *);
unsigned nrf_spim_rx_amount_get(const NRF_SPIM_Type *);
""",
    "bm/softdevice_handler/nrf_sdh.h": "int nrf_sdh_disable_request(void);\n",
    "mrubyc.h": "",
    "hal/nrf_gpio.h": """
#include <stdbool.h>
#include <stdint.h>
#define NRF_GPIO_PIN_PULLUP 1
typedef struct { uint32_t PIN_CNF[32]; } NRF_GPIO_Type;
NRF_GPIO_Type *nrf_gpio_pin_port_decode(uint32_t *);
void nrf_gpio_cfg_input(uint32_t, int);
bool nrf_gpio_pin_read(uint32_t);
""",
    "zephyr/kernel.h": test_nrf_i2c.HEADERS["zephyr/kernel.h"] + """
#define BUILD_ASSERT(...)
#define IS_ENABLED(x) 0
#define CODE_UNREACHABLE __builtin_unreachable()
""",
    "zephyr/sys/reboot.h": "#define SYS_REBOOT_COLD 1\nvoid sys_reboot(int);\n",
}

HARNESS = """
#include <assert.h>
#include <hal/nrf_gpio.h>
#include "nrfx_spim.h"
#include "power.h"
#include "spi.h"
static unsigned events, events_at_clear, waits, stop_at, stop_calls, uninit_calls, wake_checks;
static unsigned tx_amount, rx_amount;
static bool masked, running;
static spim_handler complete;
static nrfx_spim_event_t transfer;
static NRF_GPIO_Type gpio;
int rbos_spi_irq(void);
unsigned irq_lock(void) { return 0; }
void irq_unlock(unsigned key) {}
void NVIC_ClearPendingIRQ(int irq) { assert(irq == 200); events_at_clear = events; }
void k_busy_wait(uint32_t us) {
  if (us != 1) return;
  assert(stop_calls);
  if (++waits == stop_at) events |= 1u << NRF_SPIM_EVENT_STOPPED;
}
int nrfx_spim_init(nrfx_spim_t *dev, const nrfx_spim_config_t *cfg, spim_handler fn, void *ctx) {
  assert(cfg->ss_pin == NRF_SPIM_PIN_NOT_CONNECTED && cfg->orc == 0);
  assert(events == 0 && !running);
  complete = fn;
  masked = false;
  return 0;
}
int nrfx_spim_reconfigure(nrfx_spim_t *dev, const nrfx_spim_config_t *cfg) { return 0; }
void nrfx_spim_uninit(nrfx_spim_t *dev) {
  assert(!running || nrf_spim_event_check(dev->p_reg, NRF_SPIM_EVENT_STOPPED));
  running = false;
  ++uninit_calls;
}
int nrfx_spim_xfer(nrfx_spim_t *dev, const nrfx_spim_xfer_desc_t *xfer, unsigned flags) {
  assert(!running);
  transfer.xfer_desc = *xfer;
  running = true;
  events |= 1u << NRF_SPIM_EVENT_STARTED;
  return 0;
}
void nrfx_spim_irq_handler(nrfx_spim_t *dev) {
  assert(!masked);
  running = false;
  nrf_spim_event_clear(dev->p_reg, NRF_SPIM_EVENT_END);
  complete(&transfer, 0);
}
bool nrf_gpio_pin_present_check(unsigned pin) { return true; }
bool nrf_spim_event_check(const NRF_SPIM_Type *reg, int event) { return events & (1u << event); }
void nrf_spim_event_clear(NRF_SPIM_Type *reg, int event) { events &= ~(1u << event); }
void nrf_spim_task_trigger(NRF_SPIM_Type *reg, int task) { assert(task == NRF_SPIM_TASK_STOP); ++stop_calls; }
void nrf_spim_int_disable(NRF_SPIM_Type *reg, unsigned mask) { masked = true; }
unsigned nrf_spim_tx_amount_get(const NRF_SPIM_Type *reg) { return tx_amount; }
unsigned nrf_spim_rx_amount_get(const NRF_SPIM_Type *reg) { return rx_amount; }
bool rbos_mcumgr_busy(void) { return false; }
bool rbos_nrf_adc_busy(void) { return false; }
bool rbos_nrf_pwm_busy(void) { return false; }
bool rbos_nrf_button_owns(uint32_t pin) { return false; }
NRF_GPIO_Type *nrf_gpio_pin_port_decode(uint32_t *pin) { return &gpio; }
void nrf_gpio_cfg_input(uint32_t pin, int pull) { ++wake_checks; }
bool nrf_gpio_pin_read(uint32_t pin) { return false; }
uint32_t rbos_ble_stop_advertising(void) { assert(false); return 1; }
int nrf_sdh_disable_request(void) { assert(false); return 1; }
void sys_reboot(int mode) { assert(false); }
void rbos_nrf_power_enter(void) { assert(false); }

int main(void) {
  uint8_t tx = 1, rx = 0;
  assert(rbos_nrf_spi_configure(1000000, 0, false) == RBOS_OK);
  assert(!rbos_nrf_spi_busy());
  assert(rbos_nrf_spi_start(&tx, 1, 1) == RBOS_OK);
  assert(rbos_nrf_system_off(0) == RBOS_BUSY && wake_checks == 0);
  rbos_nrf_spi_close();
  assert(waits == 1000 && stop_calls == 1 && masked && uninit_calls == 0);
  assert(rbos_nrf_system_off(0) == RBOS_BUSY && wake_checks == 0);
  rbos_nrf_spi_service();
  assert(rbos_nrf_spi_configure(1000000, 0, false) == RBOS_IO_ERROR && uninit_calls == 0);
  events |= (1u << NRF_SPIM_EVENT_STOPPED) | (1u << NRF_SPIM_EVENT_END);
  rbos_spi_irq();
  rbos_nrf_spi_service();
  assert(uninit_calls == 1 && events_at_clear == 0 && events == 0);
  assert(rbos_nrf_system_off(0) == RBOS_BUSY && wake_checks == 1);
  assert(rbos_nrf_spi_configure(1000000, 0, false) == RBOS_OK && uninit_calls == 1);
  assert(rbos_nrf_spi_start(&tx, 1, 1) == RBOS_OK);
  tx_amount = 1;
  rx_amount = 0;
  rbos_spi_irq();
  assert(rbos_nrf_spi_poll(&rx, 1) == RBOS_IO_ERROR);
  assert(rbos_nrf_spi_start(&tx, 1, 1) == RBOS_OK);
  transfer.xfer_desc.p_rx_buffer[0] = 0xab;
  rx_amount = 1;
  rbos_spi_irq();
  assert(rbos_nrf_spi_poll(&rx, 1) == RBOS_OK && rx == 0xab);
  assert(rbos_nrf_spi_start(&tx, 1, 1) == RBOS_OK);
  stop_at = waits + 3;
  rbos_nrf_spi_close();
  assert(stop_calls == 2 && waits == stop_at && uninit_calls == 2 && events_at_clear == 0);
}
"""


@unittest.skipUnless(shutil.which("cc"), "Host C compiler required")
class NrfSpiTests(unittest.TestCase):
    def test_transfer_and_stop_cleanup_before_system_off_and_reopen(self):
        test_temperature.TemperatureTests.compile_and_run(
            self, HEADERS, HARNESS, ["src/platform/nrf/spi.c", "firmware/src/power.c"],
            ["-I" + str(test_temperature.ROOT / "src/platform/nrf"), "-DCONFIG_RBOS_SPI=1"])
