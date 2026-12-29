#!/usr/bin/env python3
"""Build and run the deterministic payload fuzz suite (round G13).

Usage: python3 ai/tree-class/validation/payload_fuzz_check.py
       [--asan] [--seeds N] [--steps N] [--asan-seeds N] [--asan-steps N]
       [--compiler CXX]

Normal mode runs seeds=6 steps=250, verifies determinism on a small run
(seeds=2 steps=30) and prints TREE_PAYLOAD_FUZZ pass/fail. --asan builds with
ASan+UBSan+LSan and runs seeds=3 steps=80.
"""
import argparse
import glob
import os
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
HERE = os.path.dirname(os.path.abspath(__file__))
OUT_DIR = "/tmp/iwant_tree_validation"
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


def build(cxx, out, asan):
    srcs = [os.path.join(HERE, "payload_fuzz_main.cpp"),
            os.path.join(ROOT, "ai", "iwant-class", "validation", "stub_impl.cpp")]
    srcs += sorted(glob.glob(os.path.join(ROOT, "src", "tree", "*.cpp")))
    cmd = [cxx, "-std=gnu++11", "-O1", "-g", "-Wall", "-Wextra", "-Werror",
           "-Wno-unused-parameter", "-DLINUX_OS=1", "-DWINDOWS_OS=0",
           "-DWHERE_I=((void)0)", "-I", STUB, "-I", SHADOW,
           "-I", os.path.join(ROOT, "src", "tree")]
    if asan:
        cmd += ["-fsanitize=address,undefined", "-fno-omit-frame-pointer"]
    cmd += ["-o", out] + srcs
    print("building:", out)
    r = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    if r.returncode != 0:
        print(r.stdout[-3000:])
        print("payload_fuzz: build failed")
        return False
    print("payload_fuzz: build ok (%d sources%s)" % (len(srcs), ", ASan/UBSan" if asan else ""))
    return True


def run(out, seeds, steps, asan=False):
    env = dict(os.environ)
    if asan:
        env["ASAN_OPTIONS"] = "detect_leaks=1:abort_on_error=1"
        env["UBSAN_OPTIONS"] = "halt_on_error=1:print_stacktrace=1"
    r = subprocess.run([out, "--seeds", str(seeds), "--steps", str(steps)],
                       stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, env=env)
    text = r.stdout
    last = text.splitlines()[-1] if text.splitlines() else ""
    ok = r.returncode == 0 and last.startswith("TREE_PAYLOAD_FUZZ pass=") and " fail=0 " in last + " "
    if not ok:
        print(text[-3000:])
    return ok, text, last


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--asan", action="store_true")
    ap.add_argument("--seeds", type=int, default=6)
    ap.add_argument("--steps", type=int, default=250)
    ap.add_argument("--asan-seeds", type=int, default=3)
    ap.add_argument("--asan-steps", type=int, default=80)
    ap.add_argument("--compiler", default="")
    args = ap.parse_args()
    cxx = compiler(args.compiler)
    if not cxx:
        print("payload_fuzz: no C++ compiler")
        return 2
    if args.seeds <= 0 or args.steps <= 0 or args.asan_seeds <= 0 or args.asan_steps <= 0:
        print("payload_fuzz: seeds/steps must be positive")
        return 2
    make_shadow()
    os.makedirs(OUT_DIR, exist_ok=True)
    if args.asan:
        out = os.path.join(OUT_DIR, "tree_payload_fuzz_asan")
        if not build(cxx, out, True):
            return 1
        ok, text, last = run(out, args.asan_seeds, args.asan_steps, True)
        print("TREE_PAYLOAD_FUZZ asan:", last if last else "<no output>")
        return 0 if ok else 1
    out = os.path.join(OUT_DIR, "tree_payload_fuzz")
    if not build(cxx, out, False):
        return 1
    ok1, text1, last1 = run(out, args.seeds, args.steps, False)
    print("TREE_PAYLOAD_FUZZ normal:", last1 if last1 else "<no output>")
    if not ok1:
        return 1
    a_ok, a_text, _ = run(out, 2, 30, False)
    b_ok, b_text, _ = run(out, 2, 30, False)
    if not a_ok or not b_ok or a_text != b_text:
        print("payload_fuzz: determinism check FAILED")
        return 1
    print("payload_fuzz: determinism ok (seeds=2 steps=30 identical output)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
