#!/usr/bin/env python3
"""Summarize declared DK trials using existing console checkers."""

import argparse
import hashlib
import importlib.util
import json
from pathlib import Path
import re
import sys


def load_checker(name):
    spec = importlib.util.spec_from_file_location(name, Path(__file__).with_name(name + ".py"))
    checker = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(checker)
    return checker


dk = load_checker("check-dk-log")
p2 = load_checker("check-p2-log")
a7 = load_checker("check-a7-log")
PROFILES = {"selftest", "stress", "oom"}
KINDS = PROFILES | {"p2", "saturation", "retention", "wdt"}
REVISION = re.compile(r"[0-9a-f]{40}")
SHA256 = re.compile(r"[0-9a-f]{64}")
RESET_REASON = re.compile(r"\breset reason=0x([0-9a-fA-F]{8})\s*$")
WATCHDOG_MASK = 0x6


def read_input(directory, value):
    if not isinstance(value, str) or not value:
        raise ValueError("Expected file path")
    return (directory / value).read_bytes()


def capture(directory, entry):
    if not isinstance(entry, dict) or set(entry) != {"revision", "image", "image_sha256", "log"}:
        raise ValueError("Expected revision, image, image_sha256 and log")
    revision, expected = entry["revision"], entry["image_sha256"]
    if not isinstance(revision, str) or not REVISION.fullmatch(revision):
        raise ValueError("Expected full source revision")
    if not isinstance(expected, str) or not SHA256.fullmatch(expected):
        raise ValueError("Expected lowercase image SHA-256")
    image = read_input(directory, entry["image"])
    if not image or hashlib.sha256(image).hexdigest() != expected:
        raise ValueError("Empty image or image SHA-256 mismatch")
    log = read_input(directory, entry["log"])
    return log, {"revision": revision, "image_sha256": expected, "log_sha256": hashlib.sha256(log).hexdigest()}


def watchdog(log):
    text = dk.ANSI.sub("", log.decode("utf-8", errors="replace"))
    boots = re.split(r"\*\*\* Booting My Application\b", text)[1:]
    reasons = [
        [match[1] for line in boot.splitlines() if (match := RESET_REASON.search(line))]
        for boot in boots
    ]
    if len(reasons) < 2 or any(len(records) != 1 for records in reasons):
        return {"status": "FAIL", "errors": ["Expected reset reason in each of at least two application boots"]}
    masks = [int(records[0], 16) for records in reasons]
    detected = any(mask & WATCHDOG_MASK for mask in masks[1:])
    return {"status": "PASS" if detected else "FAIL",
            "errors": [] if detected else ["No watchdog reset reason after first application boot"],
            "reset_reasons": [f"0x{mask:08x}" for mask in masks],
            "scope": "Watchdog indication only; not timeout accuracy, reason clearing or debugger behavior"}


def check_trial(directory, trial):
    if not isinstance(trial, dict) or not {"id", "kind", "inputs"} <= set(trial):
        raise ValueError("Expected trial id, kind and inputs")
    name, kind, entries = (trial[key] for key in ("id", "kind", "inputs"))
    if not isinstance(name, str) or re.fullmatch(r"[a-z][a-z0-9_-]{0,39}", name) is None:
        raise ValueError("Expected non-identifying trial id")
    if not isinstance(kind, str) or kind not in KINDS:
        raise ValueError("Unknown trial kind")
    p2_keys = {"limits", "p1_12"} if kind == "p2" else set()
    if set(trial) - {"id", "kind", "inputs"} - p2_keys:
        raise ValueError("Unknown trial option")
    if not isinstance(entries, list) or len(entries) not in (0, 2 if kind == "retention" else 1):
        raise ValueError("Expected no captures, one capture, or seed/verify captures for retention")
    limits = p2.validate_limits(trial["limits"]) if "limits" in trial else None
    external = p2.validate_p1_12(trial["p1_12"]) if "p1_12" in trial else None

    logs, captures = [], []
    for entry in entries:
        log, metadata = capture(directory, entry)
        logs.append(log)
        captures.append(metadata)
    if not logs:
        result = {"status": "NOT_RUN"}
    elif kind in PROFILES:
        result = dk.analyze(logs[0], profile=kind)
    elif kind == "p2":
        result = p2.analyze(logs[0], limits, p1_12=external)
    elif kind == "wdt":
        result = watchdog(logs[0])
    else:
        try:
            result = a7.retention(*logs) if kind == "retention" else a7.saturation(*logs)
        except ValueError as error:
            result = {"status": "FAIL", "errors": [str(error)]}
    return {"id": name, "kind": kind, "captures": captures, "result": result}


def analyze(manifest, directory):
    if (not isinstance(manifest, dict) or set(manifest) != {"schema", "trials"} or
            type(manifest["schema"]) is not int or manifest["schema"] != 1 or
            not isinstance(manifest["trials"], list) or not manifest["trials"]):
        raise ValueError("Expected schema 1 and nonempty trial list")
    trials = [check_trial(directory, trial) for trial in manifest["trials"]]
    if len({trial["id"] for trial in trials}) != len(trials):
        raise ValueError("Duplicate trial id")
    statuses = {trial["result"]["status"] for trial in trials}
    status = "FAIL" if "FAIL" in statuses else "PASS" if statuses == {"PASS"} else "INCOMPLETE"
    return {"status": status, "trials": trials,
            "scope": "Declared log checks only; image hash does not attest which image ran",
            "completion": {"implementation": "NOT_EVALUATED", "host_wasm": "NOT_EVALUATED",
                           "bm_build": "NOT_EVALUATED", "real_hardware": "INCOMPLETE"}}


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("manifest", type=Path)
    args = parser.parse_args(argv)
    try:
        manifest = json.loads(args.manifest.read_text(encoding="utf-8"))
        report = analyze(manifest, args.manifest.parent)
        output = json.dumps(report, ensure_ascii=True, allow_nan=False, indent=2)
    except (OSError, UnicodeError, json.JSONDecodeError):
        parser.exit(2, "Cannot read manifest, log or image\n")
    except (ValueError, OverflowError) as error:
        parser.exit(2, f"Invalid evidence: {error}\n")
    print(output)
    return 0 if report["status"] == "PASS" else 1


if __name__ == "__main__":
    sys.exit(main())
