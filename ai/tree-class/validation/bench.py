#!/usr/bin/env python3
"""Build and run the src/tree performance + correctness benchmark (round 16).

Usage: python3 ai/tree-class/validation/bench.py [--n N] [--quick]
Default n=50000 (--quick => n=10000). Prints BENCH lines and checks the final
TREE_BENCH summary; exit 0 only when fail=0.
"""
import glob
import os
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
HERE = os.path.dirname(os.path.abspath(__file__))
OUT_DIR = "/tmp/iwant_tree_validation"
BIN = os.path.join(OUT_DIR, "tree_bench")
STUB = os.path.join(ROOT, "ai", "iwant-class", "validation", "stub")
SHADOW = "/tmp/iwant_tree_incroot"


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


def build():
    make_shadow()
    os.makedirs(OUT_DIR, exist_ok=True)
    cxx = shutil.which(os.environ.get("CXX", "")) or shutil.which("g++") or shutil.which("clang++")
    if not cxx:
        print("bench: no C++ compiler")
        return False
    srcs = [os.path.join(HERE, "bench_main.cpp"),
            os.path.join(ROOT, "ai", "iwant-class", "validation", "stub_impl.cpp")]
    srcs += sorted(glob.glob(os.path.join(ROOT, "src", "tree", "*.cpp")))
    cmd = [cxx, "-std=gnu++11", "-O2", "-g", "-Wall", "-Wextra", "-Werror",
           "-Wno-unused-parameter", "-DLINUX_OS=1", "-DWINDOWS_OS=0",
           "-DWHERE_I=((void)0)", "-I", STUB, "-I", SHADOW,
           "-I", os.path.join(ROOT, "src", "tree"), "-o", BIN] + srcs
    r = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    if r.returncode != 0:
        print(r.stdout[-3000:])
        print("bench: build failed")
        return False
    print("bench: build ok (%d sources, -O2)" % len(srcs))
    return True


def main():
    argv = sys.argv[1:]
    n = 50000
    if "--quick" in argv:
        n = 10000
    if "--n" in argv:
        i = argv.index("--n")
        if i + 1 >= len(argv):
            print("bench: missing value after --n")
            return 2
        try:
            n = int(argv[i + 1])
        except ValueError:
            print("bench: invalid --n value")
            return 2
        if n <= 0:
            print("bench: --n must be positive")
            return 2
    if not build():
        return 1
    r = subprocess.run([BIN, "--n", str(n)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    out = r.stdout
    lines = out.splitlines()
    for line in lines[-40:]:
        print(line)
    last = lines[-1] if lines else ""
    ok = r.returncode == 0 and last.startswith("TREE_BENCH pass=") and " fail=0 " in last + " "
    if not ok:
        print("bench: FAILED rc=%d" % r.returncode)
        return 1
    print("tree bench validation: PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
