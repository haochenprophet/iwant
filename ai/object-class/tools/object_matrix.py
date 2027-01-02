#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Validate ai/object-class/object_matrix.json against the Object sources/tests.

Checks: every capability's test names exist in object_core_test.cpp, every
fixed defect has a passing test or note, source paths exist, counts match.
"""
import argparse
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
MATRIX = ROOT / "ai" / "object-class" / "object_matrix.json"
TEST = ROOT / "ai" / "object-class" / "validation" / "object_core_test.cpp"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--check", action="store_true")
    args = ap.parse_args()
    data = json.loads(MATRIX.read_text(encoding="utf-8"))
    text = TEST.read_text(encoding="utf-8")
    errors = []
    caps = data.get("capabilities", [])
    tests = 0
    for cap in caps:
        if cap.get("status") not in ("done", "partial", "open"):
            errors.append("bad status %s" % cap.get("id"))
        for t in cap.get("tests", []):
            tests += 1
            if ('"%s"' % t) not in text:
                errors.append("%s: missing test %r" % (cap.get("id"), t))
        src = cap.get("source", "")
        if src:
            path = src.split(":")[0]
            if not (ROOT / path).is_file():
                errors.append("%s: missing source %s" % (cap.get("id"), path))
    for f in data.get("fixed_defects", []):
        if f.get("status") != "fixed":
            errors.append("defect %s not fixed" % f.get("id"))
        if "test" in f and ('"%s"' % f["test"]) not in text:
            errors.append("defect %s: missing test %r" % (f.get("id"), f["test"]))
        if "test" not in f and not f.get("note"):
            errors.append("defect %s: no test/note" % f.get("id"))
    c = data.get("counts", {})
    if c.get("capabilities") != len(caps):
        errors.append("capability count mismatch")
    if c.get("fixed") != len(data.get("fixed_defects", [])):
        errors.append("fixed count mismatch")
    if c.get("limits") != len(data.get("limitations", [])):
        errors.append("limit count mismatch")
    if c.get("tests") != tests:
        errors.append("test refs %d != declared %s" % (tests, c.get("tests")))
    print("object_matrix=%s capabilities=%d test_refs=%d assertions=%s fixed=%d limits=%d errors=%d" %
          ("ok" if not errors else "fail", len(caps), tests, c.get("assertions"),
           len(data.get("fixed_defects", [])), len(data.get("limitations", [])), len(errors)))
    for e in errors:
        print("ERROR", e)
    return 0 if not errors else 1


if __name__ == "__main__":
    sys.exit(main())
