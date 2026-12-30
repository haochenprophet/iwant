#!/usr/bin/env python3
"""Build and run the O-campaign robustness/regression suite.

Usage: python3 ai/tree-class/validation/robustness_check.py [--asan] [--debug]
"""
import argparse
import glob
import os
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
HERE = os.path.dirname(os.path.abspath(__file__))
STUB = os.path.join(ROOT, "ai", "iwant-class", "validation", "stub")
SHADOW = "/tmp/iwant_tree_incroot"


def compiler(requested):
    if requested:
        return requested
    env = os.environ.get("CXX")
    if env:
        return env
    for c in ("g++", "clang++"):
        if shutil.which(c):
            return c
    return None


def make_shadow():
    if os.path.isdir(SHADOW):
        return
    os.makedirs(SHADOW)
    for name in os.listdir(os.path.join(ROOT, "src")):
        if name == "debug":
            continue
        p = os.path.join(ROOT, "src", name)
        if os.path.isdir(p):
            os.symlink(p, os.path.join(SHADOW, name))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--debug", action="store_true", help="build with -D_GLIBCXX_DEBUG -D_GLIBCXX_DEBUG_PEDANTIC")
    ap.add_argument("--asan", action="store_true")
    ap.add_argument("--compiler", default="")
    args = ap.parse_args()
    cxx = compiler(args.compiler)
    if not cxx:
        print("robustness: no C++ compiler")
        return 2
    make_shadow()
    out_dir = "/tmp/iwant_tree_validation"
    os.makedirs(out_dir, exist_ok=True)
    tags = []
    if args.asan:
        tags.append("asan")
    if args.debug:
        tags.append("debug")
    out = os.path.join(out_dir, "tree_robustness" + ("_" + "_".join(tags) if tags else ""))
    srcs = [os.path.join(HERE, "robustness_main.cpp"),
            os.path.join(ROOT, "ai", "iwant-class", "validation", "stub_impl.cpp")]
    srcs += sorted(glob.glob(os.path.join(ROOT, "src", "tree", "*.cpp")))
    cmd = [cxx, "-std=gnu++11", "-O1", "-g", "-Wall", "-Wextra", "-Werror",
           "-Wno-unused-parameter", "-DLINUX_OS=1", "-DWINDOWS_OS=0",
           "-DWHERE_I=((void)0)", "-I", STUB, "-I", SHADOW,
           "-I", os.path.join(ROOT, "src", "tree")]
    if args.debug:
        cmd += ["-D_GLIBCXX_DEBUG", "-D_GLIBCXX_DEBUG_PEDANTIC"]
    if args.asan:
        cmd += ["-fsanitize=address,undefined", "-fno-omit-frame-pointer"]
    cmd += ["-o", out] + srcs
    print("building:", out)
    r = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    if r.returncode != 0:
        print(r.stdout[-3000:])
        print("robustness: build failed")
        return r.returncode
    modes = []
    if args.asan:
        modes.append("ASan/UBSan")
    if args.debug:
        modes.append("_GLIBCXX_DEBUG")
    print("robustness: build ok (%d sources%s)" % (len(srcs), (", " + ", ".join(modes)) if modes else ""))
    env = dict(os.environ)
    if args.asan:
        env["ASAN_OPTIONS"] = "detect_leaks=1:abort_on_error=1"
        env["UBSAN_OPTIONS"] = "halt_on_error=1:print_stacktrace=1"
    p = subprocess.run([out], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, env=env)
    lines = p.stdout.splitlines()
    for line in lines[-30:]:
        print(line)
    ok = p.returncode == 0 and "TREE_ROBUSTNESS pass=" in p.stdout and " fail=0" in p.stdout
    if not ok:
        print("robustness: FAILED rc=%d" % p.returncode)
        return 1
    print("tree robustness validation: PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
