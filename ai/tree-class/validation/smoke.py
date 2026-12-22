#!/usr/bin/env python3
"""Build + run the src/tree algorithm validation, then syntax-check real headers.

Usage: python3 ai/tree-class/validation/smoke.py
"""
import glob
import os
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
HERE = os.path.dirname(os.path.abspath(__file__))
OUT = "/tmp/iwant_tree_validation/tree_algo_test"


def real_header_check():
    cxx = shutil.which(os.environ.get("CXX", "")) or shutil.which("g++") or shutil.which("clang++")
    if not cxx:
        print("tree validation: real-header stage skipped (no compiler)")
        return 0
    shadow = "/tmp/iwant_tree_incroot"
    if not os.path.isdir(shadow):
        os.makedirs(shadow)
        for name in os.listdir(os.path.join(ROOT, "src")):
            if name == "debug":
                continue
            p = os.path.join(ROOT, "src", name)
            if os.path.isdir(p):
                os.symlink(p, os.path.join(shadow, name))
    files = sorted(glob.glob(os.path.join(ROOT, "src", "tree", "*.cpp")))
    failed = []
    for path in files:
        c = [cxx, "-std=gnu++11", "-fsyntax-only", "-Wall", "-Wextra", "-Werror",
             "-Wno-unused-parameter", "-Wno-overloaded-virtual", "-DLINUX_OS=1", "-DWINDOWS_OS=0",
             "-I", shadow, path]
        r = subprocess.run(c, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        if r.returncode != 0:
            failed.append((os.path.basename(path), r.stdout[-1200:]))
    if failed:
        for name, msg in failed[:5]:
            print("REAL_HEADER_FAIL", name, msg)
        print("tree validation: real-header check FAILED (%d/%d)" % (len(failed), len(files)))
        return 1
    print("real_headers=ok files=%d" % len(files))
    return 0


def main():
    rc = subprocess.call([sys.executable, os.path.join(HERE, "build.py"), "--out", OUT])
    if rc != 0:
        return rc
    print("running:", OUT)
    proc = subprocess.Popen([OUT], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    out, _ = proc.communicate()
    lines = out.splitlines()
    for line in lines[-20:]:
        print(line)
    if proc.returncode != 0 or "TREE_ALGO pass=" not in out or " fail=0" not in out:
        print("tree validation: harness FAILED rc=%d" % proc.returncode)
        return 1
    rc = real_header_check()
    if rc != 0:
        return rc
    print("tree validation: PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
