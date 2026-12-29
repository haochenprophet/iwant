#!/usr/bin/env python3
"""Static hardening gate for src/tree (round 16).

1) Compile the hardening file set with strict warnings as errors:
   -Wpedantic -Wconversion -Wsign-conversion -Wshadow (plus -Wall -Wextra -Werror).
2) Source audit: no #ifdef, no atoi/atol/system/popen, no bare 32-bit `long`
   for data (the only allowed `unsigned long` is the Win32 DWORD branch in
   tree_db.cpp, where DWORD is 32-bit on LLP64; tree_payload.cpp may name the
   exact Udata `long`/`unsigned long` tags/array element types, widening to
   long long / unsigned long long for all numeric work).
3) 32-bit probe: when g++ -m32 has 32-bit libstdc++ headers available, compile
   the same file set in 32-bit mode; otherwise report m32=skipped (source-level
   portability is covered by ai/tools/portability64_audit.py).
"""
import glob
import os
import re
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
SRC = os.path.join(ROOT, "src", "tree")
STUB = os.path.join(ROOT, "ai", "iwant-class", "validation", "stub")
SHADOW = "/tmp/iwant_tree_incroot"
HARDEN_FILES = [
    "tree.cpp",
    "tree_rmq.cpp",
    "tree_iso.cpp",
    "tree_centroid.cpp",
    "tree_leftist.cpp",
    "tree_skew.cpp",
    "tree_db.cpp",
    "tree_codec.cpp",
    "tree_payload.cpp",
    "tree_generic.cpp",
    "tree_map.cpp",
]
ERRORS = []


def fail(msg):
    ERRORS.append(msg)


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


def compiler():
    return shutil.which(os.environ.get("CXX", "")) or shutil.which("g++") or shutil.which("clang++")


def strict_compile(cxx, path, extra=None):
    cmd = [cxx, "-std=gnu++11", "-fsyntax-only", "-Wall", "-Wextra", "-Werror",
           "-Wpedantic", "-Wconversion", "-Wsign-conversion", "-Wshadow",
           "-Wno-unused-parameter", "-Wno-overloaded-virtual",
           "-DLINUX_OS=1", "-DWINDOWS_OS=0", "-DWHERE_I=((void)0)",
           "-I", STUB, "-I", SHADOW, "-I", SRC]
    if extra:
        cmd += extra
    cmd.append(path)
    r = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    return r.returncode, r.stdout


def m32_available(cxx):
    with tempfile.TemporaryDirectory(prefix="iwant_tree_m32_") as d:
        src = os.path.join(d, "probe.cpp")
        with open(src, "w", encoding="utf-8") as f:
            f.write("#include <vector>\n#include <string>\nint main(){std::vector<long long> v; v.push_back(1); return (int)v.size()-1;}\n")
        r = subprocess.run([cxx, "-m32", "-fsyntax-only", src],
                           stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        return r.returncode == 0


def main():
    make_shadow()
    cxx = compiler()
    if not cxx:
        print("hardening_check: no C++ compiler")
        return 2
    # 1) strict warnings on the hardening set
    for name in HARDEN_FILES:
        rc, out = strict_compile(cxx, os.path.join(SRC, name))
        if rc != 0:
            fail("strict warnings in %s:\n%s" % (name, out[-1200:]))
    # 2) source audit
    all_src = sorted(glob.glob(os.path.join(SRC, "*.cpp")) + glob.glob(os.path.join(SRC, "*.h")))
    for path in all_src:
        text = open(path, encoding="utf-8", errors="replace").read()
        base = os.path.basename(path)
        if "#ifdef" in text:
            fail("#ifdef found in %s" % base)
        if re.search(r"\b(?:atoi|atol|system|popen)\s*\(", text):
            fail("forbidden legacy call (atoi/atol/system/popen) in %s" % base)
        for i, line in enumerate(text.splitlines(), 1):
            code = line.split("//", 1)[0]
            if re.search(r"(?<!long )\blong\b", code) and "long long" not in code:
                if "unsigned long" in code and base == "tree_db.cpp" and ("win_code" in code or "code)" in code or "DWORD" in code):
                    continue
                # tree_payload.cpp must handle the exact Udata long/unsigned-long
                # tags (UdataType::long_l / unsigned_long_ul) and the "long" type-name
                # table; values are always widened to long long / unsigned long long.
                # These are the only allowed bare-long mentions outside tree_db.
                if base == "tree_payload.cpp" and (
                    '"long", "ulong"' in code or
                    "UdataType::long_l" in code or "UdataType::unsigned_long_ul" in code or
                    "cmp_elem_array<long>" in code or "cmp_elem_array<unsigned long>" in code or
                    "hash_elem_array<long>" in code or "hash_elem_array<unsigned long>" in code or
                    "cmp_elem_array<long long>" in code or "hash_elem_array<long long>" in code or
                    "cmp_elem_array<unsigned long long>" in code or "hash_elem_array<unsigned long long>" in code
                ):
                    continue
                fail("bare long at %s:%d: %s" % (base, i, line.strip()))
    # 3) 32-bit compile probe
    m32 = "skipped"
    if m32_available(cxx):
        m32 = "ok"
        for name in HARDEN_FILES:
            rc, out = strict_compile(cxx, os.path.join(SRC, name), extra=["-m32"])
            if rc != 0:
                m32 = "fail"
                fail("32-bit compile failed for %s:\n%s" % (name, out[-800:]))
    if ERRORS:
        for e in ERRORS:
            print("error: " + e)
        print("hardening_check=fail errors=%d files=%d m32=%s" % (len(ERRORS), len(HARDEN_FILES), m32))
        return 1
    print("hardening_check=ok files=%d warnings=0 m32=%s source_audit=ok" % (len(HARDEN_FILES), m32))
    return 0


if __name__ == "__main__":
    sys.exit(main())
