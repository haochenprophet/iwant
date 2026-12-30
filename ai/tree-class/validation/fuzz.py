#!/usr/bin/env python3
"""Build and run the deterministic randomized differential + mutation fuzz suite.

Usage: python3 ai/tree-class/validation/fuzz.py [--seeds N] [--steps N]
       [--seed-base N] [--asan-seeds N] [--asan-steps N] [--no-asan]

Runs fuzz_main.cpp twice (normal and ASan/UBSan+LSan builds), checks the
TREE_FUZZ pass/fail summary, and verifies that small runs are deterministic
(identical stdout on two runs with the same seeds/steps).
"""
import glob
import os
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
HERE = os.path.dirname(os.path.abspath(__file__))
OUT_DIR = "/tmp/iwant_tree_validation"
BIN = os.path.join(OUT_DIR, "tree_fuzz")
BIN_ASAN = os.path.join(OUT_DIR, "tree_fuzz_asan")
STUB = os.path.join(ROOT, "ai", "iwant-class", "validation", "stub")
SHADOW = "/tmp/iwant_tree_incroot"


def arg(name, default, argv):
    if name in argv:
        i = argv.index(name)
        if i + 1 >= len(argv):
            print("fuzz: missing value after %s" % name)
            sys.exit(2)
        try:
            v = int(argv[i + 1])
        except ValueError:
            print("fuzz: invalid value for %s: %s" % (name, argv[i + 1]))
            sys.exit(2)
        if v <= 0:
            print("fuzz: %s must be positive" % name)
            sys.exit(2)
        return v
    return default


def arg_nonneg(name, default, argv):
    if name in argv:
        i = argv.index(name)
        if i + 1 >= len(argv):
            print("fuzz: missing value after %s" % name)
            sys.exit(2)
        try:
            v = int(argv[i + 1])
        except ValueError:
            print("fuzz: invalid value for %s: %s" % (name, argv[i + 1]))
            sys.exit(2)
        if v < 0:
            print("fuzz: %s must be non-negative" % name)
            sys.exit(2)
        return v
    return default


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


def build(out, asan):
    os.makedirs(OUT_DIR, exist_ok=True)
    cxx = shutil.which(os.environ.get("CXX", "")) or shutil.which("g++") or shutil.which("clang++")
    if not cxx:
        print("fuzz: no C++ compiler")
        return False
    srcs = [os.path.join(HERE, "fuzz_main.cpp"),
            os.path.join(ROOT, "ai", "iwant-class", "validation", "stub_impl.cpp")]
    srcs += sorted(glob.glob(os.path.join(ROOT, "src", "tree", "*.cpp")))
    cmd = [cxx, "-std=gnu++11", "-O1", "-g", "-Wall", "-Wextra", "-Werror"]
    if asan:
        cmd += ["-fsanitize=address,undefined", "-fno-omit-frame-pointer"]
    cmd += ["-Wno-unused-parameter", "-DLINUX_OS=1", "-DWINDOWS_OS=0",
            "-DWHERE_I=((void)0)", "-I", STUB, "-I", SHADOW,
            "-I", os.path.join(ROOT, "src", "tree"), "-o", out] + srcs
    r = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    if r.returncode != 0:
        print(r.stdout[-3000:])
        print("fuzz: build failed (%s)" % os.path.basename(out))
        return False
    print("fuzz: build ok (%s, %d sources)" % (os.path.basename(out), len(srcs)))
    return True


def run(out, seeds, steps, asan=False, label=None, seed_base=0):
    env = dict(os.environ)
    if asan:
        env["ASAN_OPTIONS"] = "detect_leaks=1"
        env["UBSAN_OPTIONS"] = "halt_on_error=1:print_stacktrace=1"
    cmd = [out, "--seeds", str(seeds), "--steps", str(steps), "--seed-base", str(seed_base)]
    r = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, env=env)
    out_text = r.stdout
    lines = out_text.splitlines()
    last = lines[-1] if lines else ""
    ok = r.returncode == 0 and last.startswith("TREE_FUZZ pass=") and " fail=0 " in last + " "
    if label:
        print("%s: %s" % (label, last if last else "<no output>"))
    if not ok:
        print(out_text[-3000:])
        print("fuzz: run failed rc=%d (%s)" % (r.returncode, label or os.path.basename(out)))
    return ok, out_text


def main():
    make_shadow()
    seeds = arg("--seeds", 10, sys.argv[1:])
    steps = arg("--steps", 120, sys.argv[1:])
    seed_base = arg_nonneg("--seed-base", 0, sys.argv[1:])
    asan_seeds = arg("--asan-seeds", 4, sys.argv[1:])
    asan_steps = arg("--asan-steps", 80, sys.argv[1:])
    no_asan = "--no-asan" in sys.argv[1:]

    if not build(BIN, False):
        return 1
    ok1, text1 = run(BIN, seeds, steps, False, "TREE_FUZZ normal", seed_base)
    if not ok1:
        return 1
    # determinism: two small identical runs must produce identical stdout
    a_ok, a_text = run(BIN, 2, 30, False, None, seed_base)
    b_ok, b_text = run(BIN, 2, 30, False, None, seed_base)
    if not a_ok or not b_ok:
        return 1
    if a_text != b_text:
        print("fuzz: determinism check FAILED (same seeds/steps differ)")
        return 1
    print("fuzz: determinism ok (seeds=2 steps=30 base=%d identical output)" % seed_base)
    if no_asan:
        print("tree fuzz validation: PASS (asan skipped)")
        return 0
    if not build(BIN_ASAN, True):
        return 1
    ok2, _ = run(BIN_ASAN, asan_seeds, asan_steps, True, "TREE_FUZZ asan", seed_base)
    if not ok2:
        return 1
    print("tree fuzz validation: PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
