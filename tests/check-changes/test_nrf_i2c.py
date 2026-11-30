import shutil
import unittest

import test_temperature


HEADERS = {
    "board-config.h": "",
    "hal/nrf_gpio.h": "",
    "hal/nrf_pwm.h": "",
    "zephyr/devicetree.h": """
#define DT_NODELABEL(node) node
#define DT_NODE_HAS_STATUS_OKAY(node) 1
#define DT_FOREACH_CHILD_STATUS_OKAY(node, fn)
#define DT_PROP(node, prop) 1
""",
    "zephyr/sys/util.h": "#define BUILD_ASSERT(...)\n",
    "zephyr/kernel.h": "#include <stdint.h>\nvoid k_busy_wait(uint32_t us);\n",
    "zephyr/irq.h": """
#define ISR_DIRECT_DECLARE(name) int name(void)
typedef int IRQn_Type;
unsigned int irq_lock(void);
void irq_unlock(unsigned int key);
void NVIC_ClearPendingIRQ(IRQn_Type irq);
""",
    "bm/bm_irq.h": "#define BM_IRQ_DIRECT_CONNECT(...)\n",
    "nrfx_twim.h": """
#pragma once
#include <stdbool.h>
#include <stdint.h>
#define __aligned(n) __attribute__((aligned(n)))
#define NRF_TWIM21 0
#define NRFX_IRQ_NUMBER_GET(reg) 199
#define NRF_TWIM_FREQ_400K 400000
#define NRFX_TWIM_INSTANCE(reg) {reg}
#define NRFX_TWIM_DEFAULT_CONFIG(scl, sda) {0, 0}
#define NRFX_TWIM_XFER_DESC_TXRX(addr, tx, nt, rx, nr) {rx}
#define NRFX_TWIM_XFER_DESC_TX(addr, tx, nt) {0}
#define NRFX_TWIM_XFER_DESC_RX(addr, rx, nr) {rx}
enum { NRFX_TWIM_EVT_ADDRESS_NACK, NRFX_TWIM_EVT_DONE, NRFX_TWIM_EVT_DATA_NACK };
enum { NRF_TWIM_TASK_RESUME, NRF_TWIM_TASK_STOP, NRF_TWIM_EVENT_STOPPED,
       NRF_TWIM_EVENT_ERROR, NRF_TWIM_EVENT_SUSPENDED, NRF_TWIM_EVENT_RXSTARTED,
       NRF_TWIM_EVENT_TXSTARTED, NRF_TWIM_EVENT_LASTRX, NRF_TWIM_EVENT_LASTTX };
#define NRF_TWIM_ALL_INTS_MASK 1
typedef struct { int unused; } NRF_TWIM_Type;
typedef struct { NRF_TWIM_Type *p_twim; } nrfx_twim_t;
typedef struct { unsigned frequency, interrupt_priority; } nrfx_twim_config_t;
typedef struct { uint8_t *rx; } nrfx_twim_xfer_desc_t;
typedef struct { int type; } nrfx_twim_event_t;
typedef void (*twim_handler)(const nrfx_twim_event_t *, void *);
int nrfx_twim_init(nrfx_twim_t *, nrfx_twim_config_t *, twim_handler, void *);
void nrfx_twim_enable(nrfx_twim_t *);
void nrfx_twim_uninit(nrfx_twim_t *);
int nrfx_twim_xfer(nrfx_twim_t *, nrfx_twim_xfer_desc_t *, int);
void nrfx_twim_irq_handler(nrfx_twim_t *);
bool nrf_gpio_pin_present_check(unsigned int);
uint16_t nrf_twim_rxd_amount_get(NRF_TWIM_Type *);
uint16_t nrf_twim_txd_amount_get(NRF_TWIM_Type *);
bool nrf_twim_event_check(NRF_TWIM_Type *, int);
void nrf_twim_event_clear(NRF_TWIM_Type *, int);
uint32_t nrf_twim_errorsrc_get_and_clear(NRF_TWIM_Type *);
void nrf_twim_task_trigger(NRF_TWIM_Type *, int);
void nrf_twim_shorts_set(NRF_TWIM_Type *, uint32_t);
void nrf_twim_int_disable(NRF_TWIM_Type *, uint32_t);
""",
}

HARNESS = """
#include <assert.h>
#include "nrfx_twim.h"
#include "i2c.h"
static twim_handler on_complete;
static uint8_t *dma_rx;
static uint16_t rx_amount;
static unsigned int stop_tasks, wait_us, stop_after, uninit_calls, resume_tasks, uninit_at_stop;
static bool stopped, stopped_at_uninit, interrupts_disabled;
static uint32_t events, errorsrc;
static unsigned int pending_clear_calls;
static uint32_t events_at_pending_clear, errorsrc_at_pending_clear;
static bool stopped_at_pending_clear;
int rbos_i2c_irq(void);
unsigned int irq_lock(void) { return 0; }
void irq_unlock(unsigned int key) {}
void NVIC_ClearPendingIRQ(int irq)
{
  ++pending_clear_calls;
  events_at_pending_clear = events;
  errorsrc_at_pending_clear = errorsrc;
  stopped_at_pending_clear = stopped;
}
int nrfx_twim_init(nrfx_twim_t *dev, nrfx_twim_config_t *cfg, twim_handler fn, void *ctx)
{ on_complete = fn; return 0; }
void nrfx_twim_enable(nrfx_twim_t *dev) {}
void nrfx_twim_uninit(nrfx_twim_t *dev) { ++uninit_calls; stopped_at_uninit = stopped; }
int nrfx_twim_xfer(nrfx_twim_t *dev, nrfx_twim_xfer_desc_t *desc, int flags)
{
  stopped = false;
  nrf_twim_event_clear(dev->p_twim, NRF_TWIM_EVENT_ERROR);
  dma_rx = desc->rx;
  return 0;
}
void nrfx_twim_irq_handler(nrfx_twim_t *dev)
{
  int type = nrf_twim_errorsrc_get_and_clear(dev->p_twim) ?
      NRFX_TWIM_EVT_DATA_NACK : NRFX_TWIM_EVT_DONE;
  on_complete(&(nrfx_twim_event_t){type}, 0);
}
bool nrf_gpio_pin_present_check(unsigned int pin) { return true; }
uint16_t nrf_twim_rxd_amount_get(NRF_TWIM_Type *reg) { return rx_amount; }
uint16_t nrf_twim_txd_amount_get(NRF_TWIM_Type *reg) { return 2; }
bool nrf_twim_event_check(NRF_TWIM_Type *reg, int event) { return stopped; }
void nrf_twim_event_clear(NRF_TWIM_Type *reg, int event)
{
  events &= ~(1u << event);
  if (event == NRF_TWIM_EVENT_STOPPED) stopped = false;
}
uint32_t nrf_twim_errorsrc_get_and_clear(NRF_TWIM_Type *reg)
{
  uint32_t error = errorsrc;
  errorsrc = 0;
  return error;
}
void nrf_twim_shorts_set(NRF_TWIM_Type *reg, uint32_t mask) { assert(mask == 0); }
void nrf_twim_int_disable(NRF_TWIM_Type *reg, uint32_t mask) { interrupts_disabled = true; }
void nrf_twim_task_trigger(NRF_TWIM_Type *reg, int task) {
  if (task == NRF_TWIM_TASK_RESUME) ++resume_tasks;
  if (task == NRF_TWIM_TASK_STOP) {
    assert(resume_tasks == stop_tasks + 1);
    uninit_at_stop = uninit_calls;
    ++stop_tasks;
  }
}
void k_busy_wait(uint32_t us) {
  if (us != 1) return;
  assert(stop_tasks && uninit_calls == uninit_at_stop);
  wait_us += us;
  if (stop_after && wait_us >= stop_after) stopped = true;
}
"""


@unittest.skipUnless(shutil.which("cc"), "Host C compiler required")
class NrfI2cTests(unittest.TestCase):
    def run_driver(self, scenario, sources=(), headers=None, defines=()):
        test_temperature.TemperatureTests.compile_and_run(
            self, HEADERS | (headers or {}), HARNESS + scenario,
            ["src/platform/nrf/i2c.c", *sources],
            ["-I" + str(test_temperature.ROOT / "src/platform/nrf"), *defines])

    def test_tx_data_nack_does_not_copy_previous_rx(self):
        self.run_driver("""
int main(void) {
  uint8_t tx[] = {1, 2}, rx = 0;
  uint16_t count;
  assert(rbos_nrf_i2c_open(100000) == RBOS_OK);
  assert(rbos_nrf_i2c_start(0x50, tx, 2, 1) == RBOS_OK);
  *dma_rx = 0xab;
  rx_amount = 1;
  on_complete(&(nrfx_twim_event_t){NRFX_TWIM_EVT_DONE}, 0);
  assert(rbos_nrf_i2c_poll(&rx, &count) == RBOS_OK && count == 1 && rx == 0xab);

  assert(rbos_nrf_i2c_start(0x50, tx, 2, 1) == RBOS_OK);
  rx = 0;
  on_complete(&(nrfx_twim_event_t){NRFX_TWIM_EVT_DATA_NACK}, 0);
  assert(rbos_nrf_i2c_poll(&rx, &count) == RBOS_OK && count == 0 && rx == 0);

  assert(rbos_nrf_i2c_start(0x50, tx, 2, 0) == RBOS_OK);
  on_complete(&(nrfx_twim_event_t){NRFX_TWIM_EVT_DATA_NACK}, 0);
  assert(rbos_nrf_i2c_poll(0, &count) == RBOS_OK && count == 1);
}
""")

    def test_close_stops_active_transfer_before_uninit(self):
        self.run_driver("""
int main(void) {
  const uint8_t tx = 1;
  assert(rbos_nrf_i2c_open(100000) == RBOS_OK);
  rbos_nrf_i2c_close();
  assert(stop_tasks == 0 && uninit_calls == 1);

  assert(rbos_nrf_i2c_open(100000) == RBOS_OK);
  assert(rbos_nrf_i2c_start(0x50, &tx, 1, 0) == RBOS_OK);
  stopped = true;
  rbos_nrf_i2c_close();
  assert(stop_tasks == 0 && uninit_calls == 2 && wait_us == 0);

  assert(rbos_nrf_i2c_open(100000) == RBOS_OK);
  assert(rbos_nrf_i2c_start(0x50, &tx, 1, 0) == RBOS_OK);
  stop_after = 3;
  rbos_nrf_i2c_close();
  assert(stop_tasks == 1 && uninit_calls == 3 && wait_us == 3 && stopped_at_uninit && !stopped);

  assert(rbos_nrf_i2c_open(100000) == RBOS_OK);
  assert(rbos_nrf_i2c_start(0x50, &tx, 1, 0) == RBOS_OK);
  stop_after = 0;
  rbos_nrf_i2c_close();
  assert(stop_tasks == 2 && uninit_calls == 3 && wait_us == 1003 && !stopped);
  assert(interrupts_disabled && rbos_nrf_i2c_busy());
  assert(rbos_nrf_i2c_open(100000) == RBOS_IO_ERROR);
  assert(uninit_calls == 3);
  stopped = true;
  assert(!rbos_nrf_i2c_busy());
  assert(rbos_nrf_i2c_open(100000) == RBOS_OK);
  assert(uninit_calls == 4 && stop_tasks == 2);
}
""")

    def test_stop_does_not_leave_nack_for_next_read(self):
        self.run_driver("""
static void test_reopen(unsigned int stop_delay, unsigned int expected_uninit_calls) {
  uint8_t rx = 0;
  uint16_t count;
  assert(rbos_nrf_i2c_open(100000) == RBOS_OK);
  assert(rbos_nrf_i2c_start(0x50, 0, 0, 1) == RBOS_OK);
  stop_after = stop_delay;
  wait_us = 0;
  if (!stop_delay) rbos_nrf_i2c_close();
  unsigned int before_clear = pending_clear_calls;
  errorsrc = 1;
  for (int event = NRF_TWIM_EVENT_STOPPED; event <= NRF_TWIM_EVENT_LASTTX; ++event)
    events |= 1u << event;
  if (stop_delay) rbos_nrf_i2c_close();
  else stopped = true;
  assert(rbos_nrf_i2c_open(100000) == RBOS_OK && uninit_calls == expected_uninit_calls);
  assert(pending_clear_calls == before_clear + 1);
  assert(events_at_pending_clear == 0 && errorsrc_at_pending_clear == 0 && !stopped_at_pending_clear);
  assert(rbos_nrf_i2c_start(0x50, 0, 0, 1) == RBOS_OK);
  *dma_rx = 0xab;
  rx_amount = 1;
  rbos_i2c_irq();
  assert(rbos_nrf_i2c_poll(&rx, &count) == RBOS_OK && count == 1 && rx == 0xab);
  assert(events == 0);
  rbos_nrf_i2c_close();
}
int main(void) {
  test_reopen(0, 1);
  test_reopen(3, 3);
}
""")

    def test_service_uninitializes_delayed_stop_without_another_open(self):
        self.run_driver("""
int main(void) {
  const uint8_t tx = 1;
  assert(rbos_nrf_i2c_open(100000) == RBOS_OK);
  assert(rbos_nrf_i2c_start(0x50, &tx, 1, 0) == RBOS_OK);
  rbos_nrf_i2c_close();
  rbos_nrf_i2c_service();
  assert(uninit_calls == 0 && rbos_nrf_i2c_busy());
  stopped = true;
  rbos_nrf_i2c_service();
  assert(uninit_calls == 1 && !rbos_nrf_i2c_busy());
  rbos_nrf_i2c_service();
  assert(uninit_calls == 1);
  assert(rbos_nrf_i2c_open(100000) == RBOS_OK && uninit_calls == 1);
}
""")

    def test_system_off_rejects_active_transfer_before_touching_hardware(self):
        self.run_driver("""
#include "power.h"
#include <hal/nrf_gpio.h>
static unsigned int wake_checks;
static NRF_GPIO_Type gpio;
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
  const uint8_t tx = 1;
  assert(rbos_nrf_i2c_open(100000) == RBOS_OK);
  assert(rbos_nrf_system_off(0) == RBOS_BUSY && wake_checks == 1);
  assert(rbos_nrf_i2c_start(0x50, &tx, 1, 0) == RBOS_OK);
  assert(rbos_nrf_system_off(0) == RBOS_BUSY && wake_checks == 1);
  on_complete(&(nrfx_twim_event_t){NRFX_TWIM_EVT_DONE}, 0);
  assert(rbos_nrf_system_off(0) == RBOS_BUSY && wake_checks == 2);

  assert(rbos_nrf_i2c_start(0x50, &tx, 1, 0) == RBOS_OK);
  rbos_nrf_i2c_close();
  assert(wait_us == 1000 && !stopped && uninit_calls == 0);
  assert(rbos_nrf_system_off(0) == RBOS_BUSY && wake_checks == 2);
  stopped = true;
  rbos_nrf_i2c_service();
  assert(uninit_calls == 1);
  assert(rbos_nrf_system_off(0) == RBOS_BUSY && wake_checks == 3);
}
""", ["firmware/src/power.c"], {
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
            "zephyr/kernel.h": HEADERS["zephyr/kernel.h"] + """
#define BUILD_ASSERT(...)
#define IS_ENABLED(x) 0
#define CODE_UNREACHABLE __builtin_unreachable()
""",
            "zephyr/sys/reboot.h": "#define SYS_REBOOT_COLD 1\nvoid sys_reboot(int);\n",
        }, ["-DCONFIG_RBOS_I2C=1"])
