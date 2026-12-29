#!/usr/bin/env python3
"""Build and run the G16 runnable generic-payload example.

Usage: python3 ai/tree-class/validation/examples_check.py [--compiler CXX]

Compiles ai/tree-class/examples/generic_payload_demo.cpp against the Object stub
and all src/tree sources, runs it twice (determinism), and verifies the
TREE_EXAMPLE summary plus required "example: ok" steps.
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

REQUIRED_STEPS = [
    "native/int + Udata numeric equivalence",
    "Udata 32-type helpers",
    "Udata typed array content equality",
    "runtime-only typed array rejected by codec",
    "Udata string codec roundtrip",
    "owned custom clone/compare/hash",
    "custom payload text codec + registry",
    "owned Object payload attached",
    "walk_objects dispatch owned/borrowed/null",
    "Ctree copy shares owned object",
    "copy clear keeps shared object alive",
    "tree clear deletes owned, borrowed stack object intact",
    "Object shared ownership balanced",
    "equal(all)/compare(0)",
    "canonical hash / rooted iso hash / isomorphic",
    "map_values/filter_clone/prune_clone/zip_values",
    "walk preorder count",
    "find_value + sum_weights fallback",
    "Ctree_map iterators/lower_bound/range",
    "Ctree_payload_map insert_or_assign/lower_bound/range/erase",
    "payload map inorder keys/values",
    "codec v2 encode/decode_v2/decode_auto roundtrip",
    "codec v2 canonical re-encode",
    "db payload overloads",
    "db v2 serialize_v2/deserialize_auto payload equality",
    "db v2 canonical re-encode",
    "custom payload alloc/free balanced",
]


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


def build(cxx, out):
    srcs = [os.path.join(ROOT, "ai", "tree-class", "examples", "generic_payload_demo.cpp"),
            os.path.join(ROOT, "ai", "iwant-class", "validation", "stub_impl.cpp")]
    srcs += sorted(glob.glob(os.path.join(ROOT, "src", "tree", "*.cpp")))
    cmd = [cxx, "-std=gnu++11", "-O1", "-g", "-Wall", "-Wextra", "-Werror",
           "-Wno-unused-parameter", "-DLINUX_OS=1", "-DWINDOWS_OS=0",
           "-DWHERE_I=((void)0)", "-I", STUB, "-I", SHADOW,
           "-I", os.path.join(ROOT, "src", "tree"), "-o", out] + srcs
    print("building:", out)
    r = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    if r.returncode != 0:
        print(r.stdout[-3000:])
        print("examples: build failed")
        return False
    print("examples: build ok (%d sources)" % len(srcs))
    return True


def run(out):
    r = subprocess.run([out], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    return r.returncode, r.stdout


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--compiler", default="")
    args = ap.parse_args()
    cxx = compiler(args.compiler)
    if not cxx:
        print("examples: no C++ compiler")
        return 2
    make_shadow()
    os.makedirs(OUT_DIR, exist_ok=True)
    out = os.path.join(OUT_DIR, "tree_generic_example")
    if not build(cxx, out):
        return 1
    rc1, text1 = run(out)
    rc2, text2 = run(out)
    lines = text1.splitlines()
    last = lines[-1] if lines else ""
    errors = []
    if rc1 != 0 or rc2 != 0:
        errors.append("nonzero exit rc1=%d rc2=%d" % (rc1, rc2))
    if text1 != text2:
        errors.append("non-deterministic output")
    if not last.startswith("TREE_EXAMPLE pass=") or " fail=0" not in last:
        errors.append("bad summary: %r" % last)
    for step in REQUIRED_STEPS:
        if ("example: ok " + step) not in lines:
            errors.append("missing step: " + step)
    for line in lines:
        if line.startswith("example: FAIL"):
            errors.append(line)
    if errors:
        for e in errors:
            print("examples: ERROR " + e)
        print(text1[-3000:])
        return 1
    print("examples: %d required steps ok" % len(REQUIRED_STEPS))
    print("examples: determinism ok (two runs identical)")
    print(last)
    print("tree example validation: PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
