import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from test_a7_log import fixture as saturation_log, retention as retention_log
from test_dk_log import synthetic
import test_p2_log


SCRIPT = Path(__file__).resolve().parents[2] / "tools/bm-build/check-dk-evidence.py"
WATCHDOG_BOOT = b"*** Booting My Application v0.2.0-abcdef123456 ***\nreset reason=0x00000000\n"


class DKEvidenceTests(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.directory = Path(temporary.name)

    def capture(self, name, log):
        image = f":{name}\n".encode()
        (self.directory / f"{name}.hex").write_bytes(image)
        (self.directory / f"{name}.log").write_bytes(log)
        return {"revision": "a" * 40, "image_sha256": hashlib.sha256(image).hexdigest(),
                "image": f"{name}.hex", "log": f"{name}.log"}

    def run_checker(self, *trials):
        manifest = self.directory / "trials.json"
        manifest.write_text(json.dumps({"schema": 1, "trials": trials}))
        return subprocess.run([sys.executable, str(SCRIPT), str(manifest)], capture_output=True, text=True)

    def test_uses_existing_checkers_and_records_hashes_without_raw_logs(self):
        profiles = [
            ("selftest", "selftest", synthetic()),
            ("stress", "stress", synthetic(profile="stress", end=330, connected=True)),
            ("oom", "oom", synthetic(profile="oom")),
            ("saturation", "saturation", saturation_log()),
            ("wdt", "wdt", WATCHDOG_BOOT + WATCHDOG_BOOT.replace(b"00000000", b"00000002")),
            ("external", "p2", test_p2_log.fixture() + test_p2_log.P2LogTests.external * 3),
        ]
        trials = [{"id": name, "kind": kind, "inputs": [self.capture(name, log)]} for name, kind, log in profiles]
        trials[-1].update(limits=test_p2_log.P2LogTests.limits, p1_12=test_p2_log.P2LogTests.p1_12)
        trials.append({"id": "retention", "kind": "retention", "inputs": [
            self.capture("seed", retention_log("seed")), self.capture("verify", retention_log("verify")),
        ]})
        result = self.run_checker(*trials)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        report = json.loads(result.stdout)
        self.assertEqual(report["completion"]["real_hardware"], "INCOMPLETE")
        self.assertTrue(all(trial["result"]["status"] == "PASS" for trial in report["trials"]))
        self.assertEqual(report["trials"][0]["captures"], [{
            "revision": "a" * 40,
            "image_sha256": trials[0]["inputs"][0]["image_sha256"],
            "log_sha256": hashlib.sha256(profiles[0][2]).hexdigest(),
        }])
        self.assertEqual(len(report["trials"][-1]["captures"]), 2)
        self.assertNotIn("selftest.log", result.stdout)
        self.assertNotIn("PASS: P1 selftest", result.stdout)

    def test_incomplete_trials_and_missing_watchdog_reset(self):
        not_run = {"id": "stress", "kind": "stress", "inputs": []}
        p2 = {"id": "p2", "kind": "p2", "inputs": [self.capture("p2", test_p2_log.fixture())]}
        result = self.run_checker(not_run, p2)
        self.assertEqual(result.returncode, 1)
        report = json.loads(result.stdout)
        self.assertEqual(report["status"], "INCOMPLETE")
        self.assertEqual([trial["result"]["status"] for trial in report["trials"]], ["NOT_RUN", "INCOMPLETE"])

        for log in (b"", WATCHDOG_BOOT, WATCHDOG_BOOT * 2,
                    WATCHDOG_BOOT.replace(b"00000000", b"00000002") + WATCHDOG_BOOT):
            with self.subTest(log=log):
                wdt = {"id": "wdt", "kind": "wdt", "inputs": [self.capture("wdt", log)]}
                result = self.run_checker(not_run, wdt)
                self.assertEqual(result.returncode, 1)
                self.assertEqual(json.loads(result.stdout)["status"], "FAIL")

    def test_rejects_wrong_image_hash_missing_log_and_bad_manifest(self):
        capture = self.capture("run", synthetic())
        trial = {"id": "run", "kind": "selftest", "inputs": [capture]}
        for bad in ({**capture, "image_sha256": "b" * 64},
                    {**capture, "log": "absent.log"}, {**capture, "revision": "abc"}):
            with self.subTest(bad=bad):
                self.assertEqual(self.run_checker({**trial, "inputs": [bad]}).returncode, 2)
        self.assertEqual(self.run_checker(trial, trial).returncode, 2)
        self.assertEqual(self.run_checker({**trial, "kind": "retention"}).returncode, 2)
