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
        "src/libc/libc_value.cpp",
        "src/libc/libc_registry.cpp",
        "src/libc/libc_handles.cpp",
        "src/libc/libc_native.cpp",
        "src/libc/libc_auto.cpp",
        "src/libc/libc_format.cpp",
        "src/libc/libc_scan.cpp",
        "src/libc/libc_policy.cpp",
        "src/libc/libc_scanner.cpp",
        "src/libc/libc_interp.cpp", "src/libc/libc_function.cpp", "src/libc/libc_runtime.cpp",
        "src/libc/libc_cli.cpp",

        "src/string/strlen.cpp",
        "src/string/memcpy.cpp",
        "src/math/abs.cpp",
        "src/math/_math.cpp",
        "src/math/cmath.cpp",
        "ai/cstdio-class/validation/stub_impl.cpp",
        "ai/libc-class/validation/libc_suite.cpp",
    ]
    cmd = [cxx, "-std=gnu++11", "-O1", "-g", "-Wall", "-Wextra",
           "-Wno-unused-parameter", "-Wno-overloaded-virtual",
           "-DLINUX_OS=1", "-DWINDOWS_OS=0", "-D_CRT_SECURE_NO_WARNINGS",
           "-I", STUB, "-I", SHADOW, "-o", exe]
    if asan:
        cmd += ["-fsanitize=address,undefined", "-fno-omit-frame-pointer"]
    if debug:
        cmd += ["-D_GLIBCXX_DEBUG", "-D_GLIBCXX_DEBUG_PEDANTIC"]
    import glob
    for pkg in ("cstdio", "cstdlib", "ctime", "ctype", "string", "wchar", "math"):
        for p in sorted(glob.glob(os.path.join(SRC, pkg, "*.cpp"))):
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


def build_cli(exe, cxx):
    os.makedirs(os.path.dirname(exe), exist_ok=True)
    make_shadow()
    sources = [
        "src/object/object_expr.cpp",
        "src/libc/libc.cpp",
        "src/libc/libc_value.cpp",
        "src/libc/libc_registry.cpp",
        "src/libc/libc_handles.cpp",
        "src/libc/libc_native.cpp",
        "src/libc/libc_auto.cpp",
        "src/libc/libc_format.cpp",
        "src/libc/libc_scan.cpp",
        "src/libc/libc_policy.cpp",
        "src/libc/libc_scanner.cpp",
        "src/libc/libc_interp.cpp",
        "src/libc/libc_function.cpp",
        "src/libc/libc_runtime.cpp",
        "src/libc/libc_cli.cpp",
        "ai/cstdio-class/validation/stub_impl.cpp",
    ]
    import glob
    for pkg in ("cstdio", "cstdlib", "ctime", "ctype", "string", "wchar", "math"):
        for p in sorted(glob.glob(os.path.join(SRC, pkg, "*.cpp"))):
            rel = os.path.relpath(p, ROOT).replace(os.sep, "/")
            if rel not in sources:
                sources.append(rel)
    cmd = [cxx, "-std=gnu++11", "-O1", "-g", "-Wall", "-Wextra",
           "-Wno-unused-parameter", "-Wno-overloaded-virtual",
           "-DLINUX_OS=1", "-DWINDOWS_OS=0", "-D_CRT_SECURE_NO_WARNINGS",
           "-DLIBC_CLI_TEST=1", "-I", STUB, "-I", SHADOW, "-o", exe]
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
    ap.add_argument("--no-cli", action="store_true")
    args = ap.parse_args()
    exe = os.path.abspath(args.exe)
    for tool in ("gen_libc_registry.py", "gen_libc_report.py"):
        r = subprocess.run([sys.executable, os.path.join(ROOT, "ai", "libc-class", "tools", tool), "--check"],
                           stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        print(r.stdout, end="")
        if r.returncode != 0:
            print("libc_check: generated artifact is stale (%s)" % tool)
            return 2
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

    #Fast standalone printf/scanf engine differential suite (no wrappers).
    fmt_exe = os.path.join(os.path.dirname(exe), "libc_format_test")
    if not args.skip_build:
        fmt_sources = [
            "ai/libc-class/validation/libc_format_test.cpp",
            "src/libc/libc_value.cpp", "src/libc/libc_format.cpp", "src/libc/libc_scan.cpp",
        ]
        cmd = [cxx, "-std=gnu++11", "-O1", "-g", "-Wall", "-Wextra", "-Wno-unused-parameter",
               "-DLINUX_OS=1", "-DWINDOWS_OS=0", "-I", os.path.join(SRC, "libc"), "-o", fmt_exe] + \
              [os.path.join(ROOT, x) for x in fmt_sources]
        fr = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        if fr.returncode != 0:
            print(fr.stdout[-3000:])
            ok = False
        else:
            rr = subprocess.run([fmt_exe], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
            print(rr.stdout, end="")
            ok = ok and rr.returncode == 0 and "fail=0" in rr.stdout
    #Fast deterministic format/scan differential fuzz (same sanitizer mode).
    fuzz_exe = os.path.join(os.path.dirname(exe), "libc_fuzz_test")
    if not args.skip_build:
        fuzz_sources = [
            "ai/libc-class/validation/libc_fuzz_test.cpp",
            "src/libc/libc_value.cpp", "src/libc/libc_format.cpp", "src/libc/libc_scan.cpp",
        ]
        cmd = [cxx, "-std=gnu++11", "-O1", "-g", "-Wall", "-Wextra", "-Wno-unused-parameter",
               "-DLINUX_OS=1", "-DWINDOWS_OS=0", "-I", os.path.join(SRC, "libc"), "-o", fuzz_exe]
        if args.asan:
            cmd += ["-fsanitize=address,undefined", "-fno-omit-frame-pointer"]
        if args.debug:
            cmd += ["-D_GLIBCXX_DEBUG", "-D_GLIBCXX_DEBUG_PEDANTIC"]
        cmd += [os.path.join(ROOT, x) for x in fuzz_sources]
        fr = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        if fr.returncode != 0:
            print(fr.stdout[-3000:])
            ok = False
        else:
            rr = subprocess.run([fuzz_exe], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
            print(rr.stdout[-2000:], end="")
            ok = ok and rr.returncode == 0 and "fail=0" in rr.stdout

    cli_exe = os.path.join(os.path.dirname(exe), "libc_cli")
    if not args.skip_build and not args.asan and not args.debug and not args.no_cli:
        if build_cli(cli_exe, cxx):
            for script_name in ("cli_smoke.py", "fuzz_check.py", "bench.py"):
                cr = subprocess.run([sys.executable, os.path.join(HERE, script_name), "--exe", cli_exe],
                                    stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
                print(cr.stdout, end="")
                ok = ok and cr.returncode == 0 and ("fail=0" in cr.stdout or "LIBC_BENCH PASS" in cr.stdout)
        else:
            ok = False
    print("libc validation: %s" % ("PASS" if ok else "FAIL"))
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
