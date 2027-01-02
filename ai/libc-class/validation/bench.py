#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Run the libc CLI micro-benchmarks and validate reported operations/sec."""
import argparse
import json
import subprocess
import sys


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--exe", required=True)
    ap.add_argument("--iters", default="5000")
    a = ap.parse_args()
    r = subprocess.run([a.exe, "bench", "--iters", a.iters, "--json"],
                       stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    if r.returncode != 0:
        print("bench failed rc=%s stderr=%s stdout=%s" % (r.returncode, r.stderr[:200], r.stdout[:200]))
        return 1
    try:
        j = json.loads(r.stdout)
    except Exception as e:
        print("bench json error:", e, r.stdout[:200])
        return 1
    keys = ["registry_find_ops_per_sec", "registry_invoke_ops_per_sec", "format_ops_per_sec",
            "scan_ops_per_sec", "interp_ops_per_sec", "handle_lookup_ops_per_sec"]
    ok = True
    for k in keys:
        v = j.get(k)
        good = isinstance(v, (int, float)) and v > 0
        ok = ok and good
        print("  %-32s %s" % (k, v))
    print("  %-32s %s" % ("iterations", j.get("iters")))
    print("  %-32s %s" % ("checksum", j.get("checksum")))
    if j.get("checksum") != int(a.iters) * 2997:
        print("  checksum mismatch: expected", int(a.iters) * 2997)
        ok = False
    print("LIBC_BENCH %s" % ("PASS" if ok else "FAIL"))
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
