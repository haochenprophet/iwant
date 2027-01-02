#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Linux validation gate for the object class library (core engine).

Compiles the real src/object/object.cpp + object_expr.cpp + data.cpp with a
minimal global/g_code.i and deterministic uuid shim, then runs object_core_test.

Usage:
  python3 ai/object-class/validation/check.py
  python3 ai/object-class/validation/check.py --asan
  python3 ai/object-class/validation/check.py --debug
  python3 ai/object-class/validation/check.py --exe /tmp/object_core_test
"""
import argparse
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
SRC = os.path.join(ROOT, "src")
STUB = os.path.join(HERE, "stub")
SHADOW = "/tmp/iwant_object_incroot"


def make_shadow():
    if os.path.isdir(SHADOW):
        shutil.rmtree(SHADOW)
    os.makedirs(SHADOW)
    for name in os.listdir(SRC):
        if name in ("debug", "uuid"):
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


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--exe", default="/tmp/iwant_object_validation/object_core_test")
    ap.add_argument("--skip-build", action="store_true")
    ap.add_argument("--asan", action="store_true")
    ap.add_argument("--debug", action="store_true")
    args = ap.parse_args()
    exe = os.path.abspath(args.exe)
    ok = True

    if not args.skip_build:
        os.makedirs(os.path.dirname(exe), exist_ok=True)
        cxx = os.environ.get("CXX") or compiler()
        if not cxx:
            print("object check: no compiler")
            return 2
        make_shadow()
        sources = [
            "ai/object-class/validation/object_core_test.cpp",
            "src/object/object.cpp",
            "src/object/object_expr.cpp",
            "src/data/data.cpp",
        ]
        cmd = [cxx, "-std=gnu++11", "-O1", "-g", "-Wall", "-Wextra", "-Wno-unused-parameter",
               "-Wno-write-strings", "-Wno-type-limits", "-Wno-misleading-indentation",
               "-DLINUX_OS=1", "-DWINDOWS_OS=0", "-I", STUB, "-I", SHADOW, "-o", exe]
        if args.asan:
            cmd += ["-fsanitize=address,undefined", "-fno-omit-frame-pointer"]
        if args.debug:
            cmd += ["-D_GLIBCXX_DEBUG", "-D_GLIBCXX_DEBUG_PEDANTIC"]
        cmd += [os.path.join(ROOT, s) for s in sources]
        r = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        if r.returncode != 0:
            print(r.stdout[-4000:])
            return 2
        print("build ok: %s" % exe)

        # Strict syntax check of the object TU alone (no data.cpp baseline warnings).
        strict = [cxx, "-std=gnu++11", "-fsyntax-only", "-Wall", "-Wextra", "-Werror",
                  "-Wno-unused-parameter", "-DLINUX_OS=1", "-DWINDOWS_OS=0",
                  "-I", STUB, "-I", SHADOW, os.path.join(ROOT, "src/object/object.cpp")]
        sr = subprocess.run(strict, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        if sr.returncode != 0:
            print(sr.stdout[-2000:])
            ok = False
        else:
            print("object.cpp strict warnings: ok")

    r = subprocess.run([exe], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, timeout=120)
    out = r.stdout
    lines = [ln for ln in out.splitlines() if ln.startswith("FAIL") or ln.startswith("OBJECT_CORE")]
    print("\n".join(lines[-80:]))
    ok = ok and r.returncode == 0 and "fail=0" in out
    print("object validation: %s" % ("PASS" if ok else "FAIL"))
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
