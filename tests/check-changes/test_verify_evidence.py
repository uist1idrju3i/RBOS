import contextlib
import hashlib
import importlib.util
import io
import json
from pathlib import Path
import struct
import tempfile
import unittest

from bytecode_fixture import make_bytecode_bundle, make_layout_fixture
from notice_fixture import bundle

ROOT = Path(__file__).resolve().parents[2]
spec = importlib.util.spec_from_file_location("verify_evidence", ROOT / "tools/bm-build/verify-evidence.py")
verifier = importlib.util.module_from_spec(spec)
spec.loader.exec_module(verifier)
REVISION = "a" * 40
MODULES = {"nrf-bm": ("nrf-bm", "b" * 40)}
MAP = """Memory Configuration
FLASH 0xa000 0x149000 xr
RAM 0x20004400 0x3b400 xw
Linker script and memory map
 0xa240 _irq_vector_table
text 0xa800 0x300
rodata 0xab00 0x100
datas 0x20004400 0x100 load address 0xac00
bss 0x20004500 0x500
noinit 0x20004a00 0x200
 0x1000 _flash_used = expression
 0xad00 saadc_irq
 0xad20 button_irq20
 0xad40 button_irq30
"""
CONFIG = """CONFIG_SOFTDEVICE_S115=y
CONFIG_NRFX_SAADC=y
CONFIG_PICOLIBC_IO_FLOAT=y
CONFIG_NRFX_GPIOTE20=y
CONFIG_NRFX_GPIOTE30=y
CONFIG_NRFX_GPIOTE_NUM_OF_EVT_HANDLERS=4
CONFIG_LOG_BACKEND_BM_UARTE=y
# CONFIG_GPIO is not set
# CONFIG_SHELL is not set
# CONFIG_BM_ZMS is not set
CONFIG_NRF_SDH_DISPATCH_MODEL_SCHED=y
CONFIG_NRFX_RESERVED_RESOURCES_HEADER="rbos_reserved_resources.h"
CONFIG_RBOS_PERIPHERAL_EXERCISE=y
CONFIG_DEBUG_OPTIMIZATIONS=y
"""
LOG = """[1/20] Performing build step for 'firmware'
Memory region Used Size Region Size %age Used
FLASH: 4096 B 1316 KB 1%
RAM: 2048 B 237 KB 1%
[2/20] Performing build step for 'installer'
FLASH: 100 B 100 KB 1%
RAM: 200 B 100 KB 1%
"""
BLE_CONFIG = "CONFIG_RBOS_BLE=y\nCONFIG_NRF_SDH_BLE_VS_UUID_COUNT=3\n"
BLE_SYMBOLS = ("rbos_nrf_ble_add", "rbos_nrf_ble_notify", "ble_adv_data_update")


def rehash(root):
    rows = [hashlib.sha256(path.read_bytes()).hexdigest() + "  ./" + path.relative_to(root).as_posix()
            for path in sorted(root.rglob("*")) if path.is_file() and path.name != "SHA256SUMS"]
    (root / "SHA256SUMS").write_text("\n".join(rows) + "\n")


def fixture(root, profile="debug"):
    app = root / "firmware/zephyr"
    app.mkdir(parents=True)
    mapping = MAP
    config = CONFIG
    if profile == "ble":
        config += BLE_CONFIG
        mapping += "".join(f" {address:#x} {name}\n" for address, name in
                           zip((0xad60, 0xad80, 0xada0), BLE_SYMBOLS))
    (app / "zephyr.map").write_text(mapping)
    if profile == "release":
        config = config.replace("CONFIG_DEBUG_OPTIMIZATIONS=y", "CONFIG_SIZE_OPTIMIZATIONS=y\nCONFIG_RBOS_VM_NDEBUG=y")
    if profile in ("stress", "oom"):
        config += "CONFIG_RBOS_TEST_PROFILE_" + profile.upper() + "=y\n"
    if profile == "oom":
        config = config.replace("CONFIG_RBOS_PERIPHERAL_EXERCISE=y\n", "")
    (app / ".config").write_text(config)
    image = bytearray(4096)
    struct.pack_into("<IIHHII", image, 0, 0x96F3B83D, 0, 512, 0, 3584, 0)
    struct.pack_into("<BBHI", image, 20, 0, 1, 4, 0)
    for irq, pointer in ((213, 0xad01), (219, 0xad21), (269, 0xad41)):
        struct.pack_into("<I", image, 0x240 + irq * 4, pointer)
    (app / "zephyr.signed.bin").write_bytes(image)
    (root / "rbos-git.txt").write_text(REVISION + "\n")
    (root / "west-list.txt").write_text("manifest nrf-bm N/A\n")
    (root / "manifest-head.txt").write_text("b" * 40 + "\n")
    (root / "build.log").write_text(LOG)
    make_bytecode_bundle(root / 'firmware/bytecode', REVISION, profile)
    make_layout_fixture(root / 'firmware/bytecode', app)
    bundle(root)
    rehash(root)


class VerifyEvidenceTests(unittest.TestCase):
    def test_missing_notice_is_rejected_after_rehash(self):
        (self.root / "THIRD_PARTY_NOTICES").unlink()
        rehash(self.root)
        with self.assertRaises(FileNotFoundError):
            self.verify()

    def test_watchdog_configuration_must_match_elf_evidence(self):
        path = self.root / 'firmware/zephyr/.config'
        path.write_text(path.read_text().replace('CONFIG_RBOS_WDT_TIMEOUT_MS=2000', 'CONFIG_RBOS_WDT_TIMEOUT_MS=2100'))
        rehash(self.root)
        with self.assertRaisesRegex(ValueError, 'watchdog configuration'):
            self.verify()

    def test_watchdog_gate_is_required(self):
        (self.root / 'firmware/watchdog.json').unlink()
        rehash(self.root)
        with self.assertRaises(FileNotFoundError):
            self.verify()

    def test_supervisor_gate_is_required(self):
        (self.root / 'firmware/supervisor-link.json').unlink()
        rehash(self.root)
        with self.assertRaises(FileNotFoundError):
            self.verify()

    def setUp(self):
        self.directory = tempfile.TemporaryDirectory()
        self.addCleanup(self.directory.cleanup)
        self.root = Path(self.directory.name) / "evidence"
        fixture(self.root)

    def verify(self, **options):
        return verifier.verify(self.root, REVISION, (0, 1, 4, 0), "debug", MODULES, **options)

    def test_valid_and_ram_region_is_not_used_memory(self):
        report = self.verify()
        self.assertEqual(report["map"], dict(flash=4096, ram=2048, text=768, rodata=256,
                                            data=256, bss=1280, noinit=512))
        self.assertNotEqual(report["map"]["ram"], 0x3b400)
        self.assertEqual(report["build_log"], dict(flash=4096, ram=2048))

    def test_bytecode_manifest_missing_and_tampered_after_rehash(self):
        path = self.root / 'firmware/bytecode/manifest.json'
        original = path.read_bytes()
        path.unlink()
        rehash(self.root)
        with self.assertRaises(OSError):
            self.verify()
        changed = json.loads(original)
        changed['blobs'][0]['bytecode']['length'] += 1
        path.write_text(json.dumps(changed))
        rehash(self.root)
        with self.assertRaisesRegex(ValueError, 'hash/length mismatch'):
            self.verify()

    def test_wrapped_output_section(self):
        sizes = verifier.map_sizes(MAP.replace("noinit 0x20004a00", "noinit\n  0x20004a00"))
        self.assertEqual(sizes["ram"], 2048)

    def test_storage_configuration(self):
        enabled = CONFIG.replace("# CONFIG_BM_ZMS is not set", "CONFIG_BM_ZMS=y")
        enabled += "CONFIG_RBOS_STORAGE=y\nCONFIG_BM_ZMS_DATA_CRC=y\nCONFIG_BM_STORAGE_BACKEND_SD=y\n"
        verifier.configuration(enabled, "debug", expect_storage=True)
        for setting in ("CONFIG_RBOS_STORAGE", "CONFIG_BM_ZMS", "CONFIG_BM_ZMS_DATA_CRC",
                        "CONFIG_BM_STORAGE_BACKEND_SD"):
            with self.subTest(setting=setting), self.assertRaisesRegex(ValueError, "Unexpected configuration"):
                verifier.configuration(enabled.replace(setting + "=y\n", ""), "debug", expect_storage=True)
        with self.assertRaisesRegex(ValueError, "CONFIG_RBOS_RETENTION_FIXTURE"):
            verifier.configuration(enabled + "CONFIG_RBOS_RETENTION_FIXTURE=y\n", "debug", expect_storage=True)
        with self.assertRaisesRegex(ValueError, "CONFIG_RBOS_STORAGE"):
            verifier.configuration(enabled, "debug")

    def test_debug_evidence_rejects_storage_disabled_when_expected(self):
        with self.assertRaisesRegex(ValueError, "CONFIG_RBOS_STORAGE"):
            self.verify(expect_storage=True)

    def test_i2c_configuration(self):
        enabled = CONFIG + "CONFIG_RBOS_I2C=y\nCONFIG_NRFX_TWIM=y\n"
        verifier.configuration(enabled, "debug", expect_i2c="debug")
        for setting in ("CONFIG_RBOS_I2C", "CONFIG_NRFX_TWIM"):
            with self.subTest(setting=setting), self.assertRaisesRegex(ValueError, setting):
                verifier.configuration(enabled.replace(setting + "=y\n", ""), "debug", expect_i2c="debug")
        with self.assertRaisesRegex(ValueError, "CONFIG_RBOS_I2C"):
            verifier.configuration(enabled, "debug", expect_i2c="release")
        disabled = enabled.replace("CONFIG_RBOS_I2C=y\n", "# CONFIG_RBOS_I2C is not set\n")
        verifier.configuration(disabled, "debug", expect_i2c="release")

    def test_spi_matches_expected_profile(self):
        enabled = CONFIG + "CONFIG_RBOS_SPI=y\nCONFIG_NRFX_SPIM=y\n"
        verifier.configuration(enabled, "debug", expect_spi="debug")
        for setting in ("CONFIG_RBOS_SPI", "CONFIG_NRFX_SPIM"):
            with self.subTest(setting=setting), self.assertRaisesRegex(ValueError, setting):
                verifier.configuration(enabled.replace(setting + "=y\n", ""), "debug", expect_spi="debug")
        with self.assertRaisesRegex(ValueError, "CONFIG_RBOS_SPI"):
            verifier.configuration(enabled, "debug", expect_spi="release")
        disabled = enabled.replace("CONFIG_RBOS_SPI=y\n", "# CONFIG_RBOS_SPI is not set\n")
        verifier.configuration(disabled, "debug", expect_spi="release")

    def test_system_off_matches_expected_profile(self):
        setting = "CONFIG_RBOS_SYSTEM_OFF"
        config = self.root / "firmware/zephyr/.config"
        with self.assertRaisesRegex(ValueError, setting):
            self.verify(expect_system_off="debug")
        config.write_text(config.read_text() + setting + "=y\n")
        rehash(self.root)
        self.verify(expect_system_off="debug")
        with self.assertRaisesRegex(ValueError, setting):
            self.verify(expect_system_off="release")

    def test_nfc_matches_expected_profile(self):
        settings = ("CONFIG_RBOS_NFC", "CONFIG_NFC_T2T_NRFXLIB", "CONFIG_BM_NFC_PLATFORM")
        config = self.root / "firmware/zephyr/.config"
        disabled = config.read_text()
        self.verify(expect_nfc="release")
        enabled = disabled + "".join(setting + "=y\n" for setting in settings)
        for setting in settings:
            with self.subTest(setting=setting), self.assertRaisesRegex(ValueError, setting):
                config.write_text(enabled.replace(setting + "=y\n", ""))
                rehash(self.root)
                self.verify(expect_nfc="debug")
        config.write_text(enabled)
        rehash(self.root)
        self.verify(expect_nfc="debug")
        with self.assertRaisesRegex(ValueError, "CONFIG_RBOS_NFC"):
            self.verify(expect_nfc="release")

    def test_disabled_booleans_may_be_omitted_but_required_values_may_not(self):
        exercise = "CONFIG_RBOS_PERIPHERAL_EXERCISE"
        base = CONFIG.replace(exercise + "=y\n", "")
        for key in ("CONFIG_GPIO", "CONFIG_SHELL", "CONFIG_BM_ZMS"):
            base = base.replace("# " + key + " is not set\n", "")
        base += "CONFIG_RBOS_TEST_PROFILE_OOM=y\n"
        for disabled in ("", "# " + exercise + " is not set\n", exercise + "=n\n"):
            with self.subTest(disabled=disabled):
                verifier.configuration(base + disabled, "oom")
        for wrong in (base + exercise + "=y\n", base + "CONFIG_GPIO=y\n",
                      base.replace("CONFIG_NRFX_SAADC=y\n", ""),
                      base.replace("CONFIG_PICOLIBC_IO_FLOAT=y\n", ""),
                      base.replace("CONFIG_NRFX_GPIOTE_NUM_OF_EVT_HANDLERS=4\n", "")):
            with self.subTest(wrong=wrong), self.assertRaisesRegex(ValueError, "configuration"):
                verifier.configuration(wrong, "oom")
        with self.assertRaisesRegex(ValueError, "configuration"):
            verifier.configuration(CONFIG.replace(exercise + "=y\n", ""), "debug")

    def test_version_magic_and_lengths(self):
        image = bytearray((self.root / "firmware/zephyr/zephyr.signed.bin").read_bytes())
        self.assertEqual(verifier.image_header(image), (0, 1, 4, 0))
        for offset, data in ((0, b"NOPE"), (8, b"\xff\xff"), (12, b"\xff" * 4)):
            bad = image.copy()
            bad[offset:offset + len(data)] = data
            with self.assertRaises(ValueError):
                verifier.image_header(bad)

    def test_corruption_and_missing_checksum_coverage(self):
        (self.root / "build.log").write_text("corrupted")
        with self.assertRaisesRegex(ValueError, "Checksum mismatch"):
            self.verify()
        rehash(self.root)
        (self.root / "extra").write_text("unhashed")
        with self.assertRaisesRegex(ValueError, "Unchecksummed"):
            self.verify()

    def test_private_keys_symlinks_and_unsafe_paths(self):
        for name, content in (("keyfile.json", "public but excluded"), ("key.pem", "fixture"),
                              ("innocent.txt", "-----BEGIN RSA PRIVATE KEY-----")):
            path = self.root / name
            path.write_text(content)
            with self.assertRaisesRegex(ValueError, "key"):
                self.verify()
            path.unlink()
        (self.root / "link").symlink_to(self.root / "build.log")
        with self.assertRaisesRegex(ValueError, "Symlink"):
            self.verify()
        (self.root / "link").unlink()
        (self.root / "SHA256SUMS").write_text("0" * 64 + "  ../escape\n")
        with self.assertRaisesRegex(ValueError, "Unsafe"):
            self.verify()

    def test_wrong_revision_dirty_tree_modules_version_irq_profile_and_log(self):
        cases = (("rbos-git.txt", "c" * 40 + "\n", "revision"),
                 ("rbos-git.txt", REVISION + "\n M source\n", "dirty"),
                 ("manifest-head.txt", "c" * 40, "module"),
                 ("firmware/zephyr/.config", CONFIG.replace("EXERCISE=y", "EXERCISE=n"), "configuration"),
                 ("firmware/zephyr/zephyr.map", MAP.replace("0xad00 saadc_irq", "0xad80 saadc_irq"), "IRQ"),
                 ("build.log", LOG.replace("2048 B", "3000 B"), "memory"))
        for relative, content, message in cases:
            path = self.root / relative
            original = path.read_bytes()
            path.write_text(content)
            rehash(self.root)
            with self.subTest(relative=relative), self.assertRaisesRegex(ValueError, message):
                self.verify()
            path.write_bytes(original)
        rehash(self.root)
        with self.assertRaisesRegex(ValueError, "version"):
            verifier.verify(self.root, REVISION, (0, 1, 5, 0), "debug", MODULES)

    def test_baseline_delta_and_explicit_expected_sizes(self):
        baseline = Path(self.directory.name) / "baseline"
        fixture(baseline)
        report = self.verify(baseline=baseline, expected_sizes={"flash": 4096, "ram": 2048})
        self.assertEqual(set(report["map_delta"].values()), {0})
        with self.assertRaisesRegex(ValueError, "Expected memory"):
            self.verify(expected_sizes={"ram": 1000})

    def test_ble_requires_configuration_and_all_linked_symbols(self):
        root = Path(self.directory.name) / "ble"
        fixture(root, "ble")
        app = root / "firmware/zephyr"

        def verify_ble():
            return verifier.verify(root, REVISION, (0, 1, 4, 0), "ble", MODULES)

        self.assertEqual(verify_ble()["profile"], "ble")
        configuration = app / ".config"
        original = configuration.read_text()
        for setting, wrong in (("CONFIG_RBOS_BLE", "n"), ("CONFIG_NRF_SDH_BLE_VS_UUID_COUNT", "2")):
            correct = next(line for line in BLE_CONFIG.splitlines() if line.startswith(setting + "="))
            for replacement in ("", f"{setting}={wrong}\n"):
                with self.subTest(setting=setting, replacement=replacement):
                    configuration.write_text(original.replace(correct + "\n", replacement))
                    rehash(root)
                    with self.assertRaisesRegex(ValueError, setting):
                        verify_ble()
        configuration.write_text(original)
        mapping = app / "zephyr.map"
        original = mapping.read_text()
        for name in BLE_SYMBOLS:
            with self.subTest(symbol=name):
                mapping.write_text("".join(line for line in original.splitlines(keepends=True)
                                           if not line.rstrip().endswith(" " + name)))
                rehash(root)
                with self.assertRaisesRegex(ValueError, "Missing or ambiguous map symbol: " + name):
                    verify_ble()

    def test_all_profiles_and_missing_profile_fail_closed(self):
        base = Path(self.directory.name) / "profiles"
        modules = Path(self.directory.name) / "modules.txt"
        modules.write_text("nrf-bm nrf-bm " + "b" * 40 + "\n")
        profiles = ("debug", "release", "stress", "oom", "ble")
        for profile in profiles:
            fixture(base / ("firmware-evidence-" + profile + "-" + REVISION), profile)
        args = [str(base), "--revision", REVISION, "--version", "0.1.4+0", "--modules", str(modules)]
        output = io.StringIO()
        with contextlib.redirect_stdout(output):
            self.assertEqual(verifier.main(args), 0)
        self.assertEqual(json.loads(output.getvalue())["completion"]["real_hardware"], "NOT_RUN")
        self.assertEqual(set(json.loads(output.getvalue())["profiles"]), set(profiles))

        debug = base / ("firmware-evidence-debug-" + REVISION)
        config = debug / "firmware/zephyr/.config"
        original = config.read_text()
        enabled = original.replace("# CONFIG_BM_ZMS is not set", "CONFIG_BM_ZMS=y")
        enabled += ("CONFIG_RBOS_STORAGE=y\nCONFIG_BM_ZMS_DATA_CRC=y\n"
                    "CONFIG_BM_STORAGE_BACKEND_SD=y\nCONFIG_RBOS_SYSTEM_OFF=y\n")
        expectations = args + ["--expect-storage", "debug", "--expect-system-off", "debug"]
        config.write_text(enabled)
        rehash(debug)
        with contextlib.redirect_stdout(io.StringIO()):
            self.assertEqual(verifier.main(expectations), 0)
        for setting in ("CONFIG_RBOS_STORAGE", "CONFIG_RBOS_SYSTEM_OFF"):
            with self.subTest(disabled=setting):
                config.write_text(enabled.replace(setting + "=y\n", "# " + setting + " is not set\n"))
                rehash(debug)
                output = io.StringIO()
                with contextlib.redirect_stdout(output):
                    self.assertEqual(verifier.main(expectations), 1)
                self.assertIn(setting, json.loads(output.getvalue())["error"])
        config.write_text(original)
        rehash(debug)

        oom = base / ("firmware-evidence-oom-" + REVISION)
        missing_log = oom / "build.log"
        missing_log.unlink()
        rehash(oom)
        output = io.StringIO()
        with contextlib.redirect_stdout(output):
            self.assertEqual(verifier.main(args), 1)
        self.assertIn(f"No such file or directory: '{missing_log}'", json.loads(output.getvalue())["error"])
        missing_log.write_text(LOG)
        rehash(oom)

        ble = base / ("firmware-evidence-ble-" + REVISION)
        ble.rename(ble.with_name("missing-ble"))
        output = io.StringIO()
        with contextlib.redirect_stdout(output):
            self.assertEqual(verifier.main(args), 1)
        self.assertEqual(json.loads(output.getvalue())["error"], "Evidence must be a real directory")
