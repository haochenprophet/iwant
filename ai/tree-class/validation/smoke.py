#!/usr/bin/env python3
"""Build + run the src/tree validation suite, then syntax-check real headers.

Usage: python3 ai/tree-class/validation/smoke.py
Stages:
  1. build.py (stub Object/time; all src/tree/*.cpp; -Werror)
  2. harness (476 assertions: generic/spec/4D/knowledge/domain/file/object/time/db/code)
  3. real-header compile (shadow include root excluding src/debug so system
     <debug/debug.h> is not shadowed; g++ -fsyntax-only on every src/tree/*.cpp)
"""
import os
import shutil
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
HERE = os.path.dirname(os.path.abspath(__file__))
OUT = "/tmp/iwant_tree_validation/tree_test"


def main():
    # Profile data gate (data-first language table).
    lang_check = os.path.join(ROOT, "ai", "tree-class", "tools", "tree_languages_check.py")
    if os.path.exists(lang_check):
        rc = subprocess.call([sys.executable, lang_check, "--check"])
        if rc != 0:
            print("tree validation: tree_languages_check FAILED")
            return rc
    rc = subprocess.call([sys.executable, os.path.join(HERE, "build.py"), "--out", OUT])
    if rc != 0:
        return rc
    samples = os.path.join(ROOT, "ai", "tree-class", "validation", "samples")
    cmd = [OUT, samples]
    print("running:", " ".join(cmd))
    proc = subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    out, _ = proc.communicate()
    lines = out.splitlines()
    for line in lines[-20:]:
        print(line)
    if proc.returncode != 0 or "TREE pass=" not in out or " fail=0" not in out:
        print("tree validation: harness FAILED rc=%d" % proc.returncode)
        return 1

    # Real-header syntax check (product headers, no stub).
    cxx = shutil.which(os.environ.get("CXX", "")) or shutil.which("g++") or shutil.which("clang++")
    if not cxx:
        print("tree validation: real-header stage skipped (no compiler)")
        return 0
    shadow = tempfile.mkdtemp(prefix="iwant_tree_incroot_")
    try:
        src = os.path.join(ROOT, "src")
        for name in os.listdir(src):
            if name == "debug":
                continue  # avoid shadowing system <debug/debug.h>
            p = os.path.join(src, name)
            if os.path.isdir(p):
                os.symlink(p, os.path.join(shadow, name))
        files = sorted(f for f in os.listdir(os.path.join(src, "tree")) if f.endswith(".cpp"))
        failed = []
        for f in files:
            path = os.path.join(src, "tree", f)
            c = [cxx, "-std=gnu++11", "-fsyntax-only", "-Wall", "-Wextra", "-Werror",
                 "-Wno-unused-parameter", "-Wno-overloaded-virtual", "-Wno-deprecated-copy",
                 "-DLINUX_OS=1", "-DWINDOWS_OS=0", "-D_CRT_SECURE_NO_WARNINGS",
                 "-I", shadow, path]
            r = subprocess.run(c, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
            if r.returncode != 0:
                failed.append((f, r.stdout[-800:]))
        if failed:
            for f, msg in failed[:5]:
                print("REAL_HEADER_FAIL", f, msg)
            print("tree validation: real-header check FAILED (%d/%d)" % (len(failed), len(files)))
            return 1
        print("real_headers=ok files=%d" % len(files))
    finally:
        shutil.rmtree(shadow, ignore_errors=True)
    print("tree validation: PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
