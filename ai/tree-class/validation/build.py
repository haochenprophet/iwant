#!/usr/bin/env python3
"""Build the src/tree algorithm validation harness against the minimal Object stub.

Usage: python3 ai/tree-class/validation/build.py [--out PATH] [--compiler CXX]
Default output: /tmp/iwant_tree_validation/tree_algo_test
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


def make_shadow_include_root():
    """Symlink src/* except debug/ so system <debug/debug.h> is not shadowed."""
    shadow = "/tmp/iwant_tree_incroot"
    if os.path.isdir(shadow):
        shutil.rmtree(shadow)
    os.makedirs(shadow)
    src = os.path.join(ROOT, "src")
    for name in os.listdir(src):
        if name == "debug":
            continue
        p = os.path.join(src, name)
        if os.path.isdir(p):
            os.symlink(p, os.path.join(shadow, name))
    return shadow


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", default="/tmp/iwant_tree_validation/tree_algo_test")
    ap.add_argument("--compiler", default="")
    args = ap.parse_args()
    cxx = compiler(args.compiler)
    if not cxx:
        print("tree validation: no C++ compiler (g++/clang++) found")
        return 2
    out = os.path.abspath(args.out)
    os.makedirs(os.path.dirname(out), exist_ok=True)
    os.makedirs(os.path.join(ROOT, "ai", "tree-class", "validation"), exist_ok=True)
    shadow = make_shadow_include_root()
    srcs = [os.path.join(HERE, "harness_main.cpp"),
            os.path.join(ROOT, "ai", "iwant-class", "validation", "stub_impl.cpp")]
    srcs += sorted(glob.glob(os.path.join(ROOT, "src", "tree", "*.cpp")))
    cmd = [cxx, "-std=gnu++11", "-O1", "-g", "-Wall", "-Wextra", "-Werror",
           "-Wno-unused-parameter", "-DLINUX_OS=1", "-DWINDOWS_OS=0",
           "-DWHERE_I=((void)0)",
           "-I", STUB, "-I", shadow, "-I", os.path.join(ROOT, "src", "tree"),
           "-o", out] + srcs
    print("building:", out)
    rc = subprocess.call(cmd)
    if rc != 0:
        print("tree validation: build failed rc=%d" % rc)
        return rc
    print("tree validation: build ok (%d sources)" % len(srcs))
    return 0


if __name__ == "__main__":
    sys.exit(main())
