#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Linux validation gate for the iwant libc package.

Builds the focused libc harness against the minimal Object stub + real
wrapper sources, then runs it.  Grows with the campaign; supports ASan/UBSan
and _GLIBCXX_DEBUG builds.

Usage:
  python3 ai/libc-class/validation/libc_check.py
  python3 ai/libc-class/validation/libc_check.py --asan
  python3 ai/libc-class/validation/libc_check.py --debug
"""
import argparse
import os
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
SRC = os.path.join(ROOT, "src")
STUB = os.path.join(ROOT, "ai", "cstdio-class", "validation", "stub")
SHADOW = "/tmp/iwant_libc_incroot"


def make_shadow():
    if os.path.isdir(SHADOW):
        shutil.rmtree(SHADOW)
    os.makedirs(SHADOW)
    for name in os.listdir(SRC):
        if name == "debug":
            continue
        p = os.path.join(SRC, name)
        if os.path.isdir(p):
            os.symlink(p, os.path.join(SHADOW, name))


def compiler():
    for c in ("g++", "clang++"):
        p = shutil.which(c)
        if p:
            return p
    return None


def build(exe, cxx, asan=False, debug=False):
    os.makedirs(os.path.dirname(exe), exist_ok=True)
    make_shadow()
    sources = [
        "src/object/object_expr.cpp",
        "src/libc/libc.cpp",
        "src/libc/libc_registry.cpp",
        "src/libc/libc_handles.cpp",
        "src/libc/libc_native.cpp",
        "src/libc/libc_auto.cpp",
        "src/cstdio/fwrite.cpp",
        "src/string/strlen.cpp",
        "src/string/memcpy.cpp",
        "src/math/abs.cpp",
        "ai/cstdio-class/validation/stub_impl.cpp",
        "ai/libc-class/validation/libc_suite.cpp",
    ]
    cmd = [cxx, "-std=gnu++11", "-O1", "-g", "-Wall", "-Wextra",
           "-Wno-unused-parameter", "-Wno-overloaded-virtual",
           "-DLINUX_OS=1", "-DWINDOWS_OS=0", "-D_CRT_SECURE_NO_WARNINGS",
           "-include", "math.h",
           "-I", STUB, "-I", SHADOW, "-o", exe]
    if asan:
        cmd += ["-fsanitize=address,undefined", "-fno-omit-frame-pointer"]
    if debug:
        cmd += ["-D_GLIBCXX_DEBUG", "-D_GLIBCXX_DEBUG_PEDANTIC"]
    import glob
    skip_math = {"cmath.cpp", "crc.cpp", "md5.cpp", "rsa.cpp", "sha.cpp", "sum.cpp", "_math.cpp"}
    for p in sorted(glob.glob(os.path.join(SRC, "math", "*.cpp"))):
        if os.path.basename(p) in skip_math:
            continue
        rel = os.path.relpath(p, ROOT).replace(os.sep, "/")
        if rel not in sources:
            sources.append(rel)
    cmd += [os.path.join(ROOT, s) for s in sources]
    r = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    if r.returncode != 0:
        print(r.stdout[-4000:])
        return False
    print("build ok: %s" % exe)
    return True


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--exe", default="/tmp/iwant_libc_validation/libc_test")
    ap.add_argument("--skip-build", action="store_true")
    ap.add_argument("--asan", action="store_true")
    ap.add_argument("--debug", action="store_true")
    args = ap.parse_args()
    exe = os.path.abspath(args.exe)
    if not args.skip_build:
        cxx = os.environ.get("CXX") or compiler()
        if not cxx:
            print("libc_check: no compiler")
            return 2
        if not build(exe, cxx, args.asan, args.debug):
            return 2
    r = subprocess.run([exe], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    out = r.stdout
    if len(out) > 4000:
        out = out[-4000:]
    print(out, end="")
    ok = r.returncode == 0 and "fail=0" in out

    #Cmath loader probe (fake math_add_objects avoids crypto/file deps).
    loader_exe = os.path.join(os.path.dirname(exe), "cmath_loader_test")
    if not args.skip_build:
        loader_sources = [
            "src/math/_math.cpp",
            "src/object/object_expr.cpp",
            "ai/cstdio-class/validation/stub_impl.cpp",
            "ai/libc-class/validation/cmath_loader_test.cpp",
        ]
        cmd = [cxx, "-std=gnu++11", "-O1", "-g", "-Wall", "-Wextra", "-Wno-unused-parameter",
               "-DLINUX_OS=1", "-DWINDOWS_OS=0", "-include", "math.h",
               "-I", STUB, "-I", SHADOW, "-o", loader_exe] + [os.path.join(ROOT, x) for x in loader_sources]
        lr = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        if lr.returncode != 0:
            print(lr.stdout[-3000:])
            ok = False
        else:
            rr = subprocess.run([loader_exe], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
            print(rr.stdout, end="")
            ok = ok and rr.returncode == 0 and "fail=0" in rr.stdout
    print("libc validation: %s" % ("PASS" if ok else "FAIL"))
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
