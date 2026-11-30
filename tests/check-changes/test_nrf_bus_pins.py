import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

from test_nrf_spi import HEADERS
from test_temperature import ROOT


DT = """
#define DT_NODELABEL(node) node
#define DT_NODE_HAS_STATUS_OKAY(node) DT_OK(node)
#define DT_OK(node) DT_OK_##node
#define DT_OK_rbos_i2c_port 1
#define DT_OK_rbos_spi_port 1
#define DT_OK_rbos_uart_port 1
#define DT_OK_led3 1
#define DT_OK_uart21 0
#define DT_OK_uart22 0
#define DT_OK_uart30 0
#define DT_OK_spi21 0
#define DT_OK_spi22 0
#define DT_OK_spi30 0
#define DT_OK_i2c21 0
#define DT_OK_i2c22 0
#define DT_OK_i2c30 0
#define DT_OK_pwm20 0
#define DT_CHILD(node, child) child
#define DT_PHANDLE(node, property) led3
#define DT_SAME_NODE(node, other) 1
#define DT_FOREACH_CHILD_STATUS_OKAY(node, fn) fn(led3)
#define DT_ALIAS(node) node
#define DT_PROP(node, property) DT_VALUE(node, property)
#define DT_VALUE(node, property) DT_##node##_##property
#define DT_rbos_i2c_port_scl_pin TEST_PIN
#define DT_rbos_i2c_port_sda_pin 37
#define DT_rbos_spi_port_sck_pin TEST_PIN
#define DT_rbos_spi_port_mosi_pin 32
#define DT_rbos_spi_port_miso_pin 47
#define DT_rbos_uart_port_tx_pin 0
#define DT_rbos_uart_port_rx_pin 1
#define DT_adc_ext0_pin 44
#define DT_led0_pin 73
#define DT_led1_pin 42
#define DT_led2_pin 71
#define DT_led3_pin 46
#define DT_led3_active_low 0
#define DT_sw0_pin 45
#define DT_sw1_pin 41
#define DT_sw2_pin 40
#define DT_sw3_pin 4
"""


@unittest.skipUnless(shutil.which("cc"), "Host C compiler required")
class NrfBusPinsTests(unittest.TestCase):
    def compile(self, bus, pin, *config):
        irq = 199 if bus == "i2c" else 200
        header = "nrfx_twim.h" if bus == "i2c" else "nrfx_spim.h"
        util = """
#define BUILD_ASSERT(condition, message) _Static_assert(condition, message)
#define ENABLED_1 0,
#define IS_ENABLED(config) ENABLED_EXPAND(config)
#define ENABLED_EXPAND(value) ENABLED_TEST(ENABLED_##value)
#define ENABLED_TEST(value) ENABLED_PICK(value 1, 0)
#define ENABLED_PICK(ignore, yes, ...) yes
"""
        headers = HEADERS | {
            "board-config.h": """
#define BOARD_PIN_LED_0 73
#define BOARD_CONSOLE_UARTE_INST 20
#define BOARD_CONSOLE_UARTE_PIN_TX 69
#define BOARD_CONSOLE_UARTE_PIN_CTS 70
""",
            "hal/nrf_gpio.h": "#define NRF_PIN_PORT_TO_PIN_NUMBER(pin, port) ((port)*32 + (pin))\n",
            "zephyr/devicetree.h": DT,
            "zephyr/sys/util.h": util,
            "zephyr/kernel.h": "#include <zephyr/sys/util.h>\nvoid k_busy_wait(unsigned);\n",
            header: HEADERS[header].replace(f"NRFX_IRQ_NUMBER_GET(reg) {irq}",
                                            f"NRFX_IRQ_NUMBER_GET(reg) ((reg) ? 198 : {irq})"),
        }
        with tempfile.TemporaryDirectory() as directory:
            base = Path(directory)
            for name, content in headers.items():
                path = base / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text(content)
            return subprocess.run([
                "cc", "-std=c11", "-fsyntax-only", "-I", directory,
                "-I", str(ROOT / "include"), f"-DTEST_PIN={pin}",
                *(f"-D{option}=1" for option in config),
                str(ROOT / f"src/platform/nrf/{bus}.c"),
            ], capture_output=True, text=True)

    def test_rejects_gpio_alias_outside_enabled_gpio_children(self):
        for bus in ("i2c", "spi"):
            with self.subTest(bus=bus):
                clean = self.compile(bus, 36)
                self.assertEqual(clean.returncode, 0, clean.stderr)
                for pin in (45, 41, 40, 4):
                    with self.subTest(pin=pin):
                        result = self.compile(bus, pin)
                        self.assertNotEqual(result.returncode, 0, result.stderr)
                        self.assertIn(f"{bus.upper()} pin conflicts with GPIO/Button", result.stderr)

    def test_only_enabled_uart_and_nfc_reserve_pins(self):
        for bus in ("i2c", "spi"):
            for feature, pins in (("UART", (0, 1)), ("NFC", (34, 35))):
                for pin in pins:
                    with self.subTest(bus=bus, feature=feature, pin=pin):
                        disabled = self.compile(bus, pin)
                        self.assertEqual(disabled.returncode, 0, disabled.stderr)
                        enabled = self.compile(bus, pin, f"CONFIG_RBOS_{feature}")
                        self.assertNotEqual(enabled.returncode, 0, enabled.stderr)
                        self.assertIn(f"{bus.upper()} pin conflicts with {feature}", enabled.stderr)
