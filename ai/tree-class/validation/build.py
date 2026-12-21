#!/usr/bin/env python3
"""Build the src/tree validation harness with stub Object/time headers.

Usage: python3 ai/tree-class/validation/build.py [--out PATH] [--compiler CXX]
Default output: /tmp/iwant_tree_validation/tree_test
"""
import argparse
import glob
import os
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
HERE = os.path.dirname(os.path.abspath(__file__))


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


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", default="/tmp/iwant_tree_validation/tree_test")
    ap.add_argument("--compiler", default="")
    args = ap.parse_args()
    cxx = compiler(args.compiler)
    if not cxx:
        print("tree validation: no C++ compiler (g++/clang++) found; Windows MSVC is not wired here")
        return 2
    out = os.path.abspath(args.out)
    os.makedirs(os.path.dirname(out), exist_ok=True)
    srcs = [os.path.join(HERE, "harness_main.cpp"), os.path.join(HERE, "stub_impl.cpp")]
    srcs += sorted(glob.glob(os.path.join(ROOT, "src", "tree", "*.cpp")))
    cmd = [cxx, "-std=gnu++11", "-O0", "-g", "-Wall", "-Wextra", "-Werror",
           "-Wno-unused-parameter", "-Wno-overloaded-virtual", "-Wno-deprecated-copy",
           "-DLINUX_OS=1", "-DWINDOWS_OS=0", "-D_CRT_SECURE_NO_WARNINGS",
           "-I", os.path.join(HERE, "stub"), "-I", os.path.join(ROOT, "src", "tree"),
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
