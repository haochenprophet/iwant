#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Linux gate for the shared Object call-expression layer (R2/R3)."""
import glob
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
SRC = os.path.join(ROOT, "src")
STUB = os.path.join(ROOT, "ai", "cstdio-class", "validation", "stub")
SHADOW = "/tmp/iwant_expr_incroot"


def main():
    if os.path.isdir(SHADOW):
        shutil.rmtree(SHADOW)
    os.makedirs(SHADOW)
    for name in os.listdir(SRC):
        if name == "debug":
            continue
        p = os.path.join(SRC, name)
        if os.path.isdir(p):
            os.symlink(p, os.path.join(SHADOW, name))
    sources = [
        "src/object/object_expr.cpp",
        "src/libc/libc.cpp", "src/libc/libc_value.cpp", "src/libc/libc_registry.cpp", "src/libc/libc_handles.cpp",
        "src/libc/libc_native.cpp", "src/libc/libc_auto.cpp", "src/libc/libc_format.cpp", "src/libc/libc_scan.cpp",
        "src/libc/libc_policy.cpp", "src/libc/libc_scanner.cpp", "src/libc/libc_interp.cpp", "src/libc/libc_function.cpp", "src/libc/libc_runtime.cpp", "src/libc/libc_cli.cpp",
        "ai/cstdio-class/validation/stub_impl.cpp",
        "ai/object-expression/validation/harness.cpp",
    ]
    for pkg in ("cstdio", "cstdlib", "ctime", "ctype", "string", "wchar", "math"):
        for p in sorted(glob.glob(os.path.join(SRC, pkg, "*.cpp"))):
            sources.append(os.path.relpath(p, ROOT).replace(os.sep, "/"))
    exe = "/tmp/iwant_expr_validation/object_expr_test"
    os.makedirs(os.path.dirname(exe), exist_ok=True)
    cmd = ["g++", "-std=gnu++11", "-O1", "-g", "-Wall", "-Wextra", "-Wno-unused-parameter",
           "-Wno-unused-variable", "-DLINUX_OS=1", "-DWINDOWS_OS=0",
           "-I", STUB, "-I", SHADOW, "-o", exe] + [os.path.join(ROOT, s) for s in sources]
    r = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    if r.returncode != 0:
        print(r.stdout[-4000:])
        return 2
    print("build ok: %s" % exe)
    r = subprocess.run([exe], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    out = r.stdout
    print(out[-2000:], end="")
    ok = r.returncode == 0 and "fail=0" in out
    print("object-expression validation: %s" % ("PASS" if ok else "FAIL"))
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
