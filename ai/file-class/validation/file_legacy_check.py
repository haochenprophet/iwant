#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Linux regression for the pre-existing file CLI (smoke.ps1/security.ps1 port).

The Windows PowerShell suites remain the primary Windows gates; this script
drives the same real Cfile::deal_cmd binary on POSIX so the file-tree changes
cannot silently regress the legacy commands. Requires tree_main built (or
--exe); run from repo root.
"""
import argparse
import os
import shutil
import stat
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
sys.path.insert(0, HERE)
import file_tree_check as gate  # noqa: E402

PASS = 0
FAIL = 0


def check(ok, name, detail=""):
    global PASS, FAIL
    if ok:
        PASS += 1
    else:
        FAIL += 1
        print("FAIL  %s  %s" % (name, detail))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--exe", default="/tmp/iwant_file_tree_validation/file_tree_test")
    ap.add_argument("--skip-build", action="store_true")
    args = ap.parse_args()
    exe = os.path.abspath(args.exe)
    if not args.skip_build and not os.path.isfile(exe):
        cxx = os.environ.get("CXX") or gate.compiler()
        if not cxx or not gate.build(exe, cxx):
            print("legacy check: build failed")
            return 2
    if not os.path.isfile(exe):
        print("legacy check: missing exe")
        return 2

    def run(*a):
        r = subprocess.run([exe] + list(a), stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        return r.returncode, r.stdout.decode("utf-8", "replace"), r.stderr.decode("utf-8", "replace")

    def write(name, text):
        with open(name, "wb") as f:
            f.write(text.encode() if isinstance(text, str) else text)

    def read(name):
        with open(name, "rb") as f:
            return f.read().decode("utf-8", "replace")

    with tempfile.TemporaryDirectory(prefix="iwant_file_legacy_") as root:
        cwd = os.getcwd()
        os.chdir(root)
        try:
            rc, out, err = run("write", "a.txt", "abc")
            check(rc == 0 and read("a.txt") == "abc", "write", (rc, out))
            rc, out, err = run("append", "a.txt", "def")
            check(read("a.txt") == "abcdef", "append", out)
            rc, out, err = run("read", "a.txt")
            check(out.strip() == "abcdef", "read", out)
            rc, out, err = run("cat", "a.txt", "2", "3")
            check(out.strip() == "cde", "cat range", out)
            write("lines.txt", "l1\nl2\nl3\nl4\nl5")
            rc, out, err = run("head", "lines.txt", "2")
            check(out.strip() == "l1\nl2", "head 2", out)
            rc, out, err = run("tail", "lines.txt", "2")
            check(out.strip() == "l4\nl5", "tail 2", out)
            rc, out, err = run("wc", "lines.txt")
            check(out.strip().startswith("4 5 14 lines.txt"), "wc", out)
            rc, out, err = run("od", "a.txt", "0", "4")
            check("61 62 63 64" in out, "od", out)
            rc, out, err = run("grep", "lines.txt", "l3")
            check(rc == 0 and out.startswith("3:l3"), "grep hit", (rc, out))
            rc, out, err = run("grep", "lines.txt", "zzz")
            check(rc == 1, "grep miss", rc)
            rc, out, err = run("stat", "a.txt")
            check("size=6" in out and "type=regular" in out, "stat", out)
            rc, out, err = run("type", "a.txt")
            check(out.strip() == "regular", "type", out)
            rc, out, err = run("times", "a.txt")
            check("mtime=" in out, "times", out)
            rc, out, err = run("truncate", "a.txt", "3")
            check(read("a.txt") == "abc", "truncate", out)
            rc, out, err = run("touch", "new.txt")
            check(os.path.exists("new.txt"), "touch", out)
            rc, out, err = run("du", ".")
            check(rc == 0 and "du=" in out, "du", out)
            write("abc.txt", "abc")
            rc, out, err = run("sha256", "abc.txt")
            check(out.split()[0] == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", "sha256", out)
            rc, out, err = run("verify", "abc.txt", "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad")
            check(rc == 0 and "verify=OK" in out, "verify ok", out)
            rc, out, err = run("verify", "abc.txt", "0" * 64)
            check(rc == 1, "verify fail", rc)
            rc, out, err = run("verify", "abc.txt", "0")
            check(rc == 1 and "expect 1 hex" in out, "verify short", out)
            write("c1.txt", "hello")
            write("c2.txt", "hello")
            rc, out, err = run("cmp", "c1.txt", "c2.txt")
            check(rc == 0, "cmp equal", rc)
            rc, out, err = run("compare", "c1.txt", "c2.txt")
            check(rc == 0, "compare equal", rc)
            rc, out, err = run("compare", "m1.txt", "m2.txt")
            check(rc != 0 and "==" not in out, "compare missing error", (rc, out))
            rc, out, err = run("different", "m1.txt", "m2.txt")
            check(rc != 0, "different missing error", (rc, out))
            rc, out, err = run("create", "newfile.txt")
            check(rc == 0 and os.path.exists("newfile.txt"), "create", rc)
            rc, out, err = run("copy", "c1.txt", "copy.txt")
            check(read("copy.txt") == "hello", "copy", out)
            rc, out, err = run("rename", "copy.txt", "renamed.txt")
            check(os.path.exists("renamed.txt"), "rename", out)
            rc, out, err = run("remove", "renamed.txt")
            check(not os.path.exists("renamed.txt"), "remove", out)

            rc, out, err = run("mkdir", "d1/d2", "-p")
            check(rc == 0 and os.path.isdir("d1/d2"), "mkdir -p", (rc, out))
            write("d1/x.txt", "x")
            write("d1/y.log", "y")
            rc, out, err = run("walk", "d1")
            check("x.txt" in out and "d2" in out, "walk", out)
            rc, out, err = run("tree", "d1")
            check(any(line.strip() == "x.txt" for line in out.splitlines()), "tree indent", out)
            rc, out, err = run("glob", "d1", "*.txt")
            check("x.txt" in out and "y.log" not in out, "glob", out)
            rc, out, err = run("glob", "d1")
            check("x.txt" in out and "y.log" in out, "glob default", out)
            rc, out, err = run("rmdir", "d1/d2")
            check(not os.path.exists("d1/d2"), "rmdir", out)

            rc, out, err = run("basename", "/x/y.txt")
            check(out.strip() == "y.txt", "basename", out)
            rc, out, err = run("dirname", "/x/y.txt")
            check(out.strip() == "/x", "dirname", out)
            rc, out, err = run("ext", "/x/y.txt")
            check(out.strip() == "txt", "ext", out)
            rc, out, err = run("join", "/x", "y.txt")
            check(out.strip() == "/x/y.txt", "join", out)
            rc, out, err = run("normalize", "a/b/../c/./d")
            check(out.strip() == "a/c/d", "normalize", out)
            rc, out, err = run("realpath", "a.txt")
            check(os.path.abspath("a.txt") in out, "realpath", out)
            rc, out, err = run("temp", "a.txt")
            check("a.txt.tmp." in out, "temp", out)

            write("target.txt", "0123456789")
            write("src.txt", "AB")
            rc, out, err = run("swap", "src.txt", "target.txt", "3", "-1", "swapped.txt")
            check(read("swapped.txt") == "012AB56789", "swap", out)
            write("in one.txt", "A")
            write("in two.txt", "B")
            rc, out, err = run("merge", "in one.txt", "in two.txt", "merged.txt")
            check(read("merged.txt") == "AB", "merge spaces", out)
            write("a&b.txt", "X")
            rc, out, err = run("merge", "a&b.txt", "merge2.txt")
            check(read("merge2.txt") == "X", "merge no shell", out)
            rc, out, err = run("checksum", "abc.txt")
            check(rc == 0 and "0x0000000000000126" in out, "checksum", out)
            rc, out, err = run("append", "newapp.txt", "x")
            check(read("newapp.txt") == "x", "append creates", out)
            write("mk.txt", "KEEP")
            rc, out, err = run("merge", "mk.txt", "mk.txt")
            check(read("mk.txt") == "KEEP", "merge output==input", out)
            rc, out, err = run("chmod", "mk.txt", "abc")
            check(rc != 0, "chmod invalid", rc)
            rc, out, err = run("truncate", "mk.txt", "-1")
            check(rc != 0 and read("mk.txt") == "KEEP", "truncate negative", rc)
            rc, out, err = run("od", "mk.txt", "-5")
            check(rc != 0, "od negative", rc)
            rc, out, err = run("head", "lines.txt", "0")
            check(out.strip() == "", "head 0", out)
            rc, out, err = run("tail", "lines.txt", "0")
            check(out.strip() == "", "tail 0", out)
            rc, out, err = run("times", "abc.txt", "0")
            rc, out, err = run("stat", "abc.txt")
            check("mtime=0 (1970" in out, "times epoch0", out)
            rc, out, err = run("cut", "abc.txt", "9223372036854775800", "10", "huge.bin")
            check(rc != 0 and not os.path.exists("huge.bin"), "cut huge start", rc)
            rc, out, err = run("swap", "abc.txt", "abc.txt", "9223372036854775800", "-1", "huge2.bin")
            check(rc != 0 and "out of target" in out, "swap huge start", out)
            rc, out, err = run("cat", "abc.txt", "9223372036854775800", "2")
            check(rc != 0 and "out of file" in out, "cat huge start", out)
            rc, out, err = run("times", "abc.txt", "9223372036854775807")
            check(rc != 0 and "out of range" in out, "times huge", out)
            # > LLONG_MAX is rejected by the parser on every platform. (LLONG_MAX itself
            # is rejected by Windows NTFS but can create a huge sparse file on Linux; the
            # Windows security.ps1 check keeps covering that platform boundary.)
            rc, out, err = run("truncate", "abc.txt", "9223372036854775808")
            check(rc != 0 and os.path.getsize("abc.txt") == 3, "truncate huge", rc)
            rc, out, err = run("normalize", "/".join(["d"] * 300))
            check(rc != 0 and "too many path components" in out, "normalize cap", out)
            rc, out, err = run("write", "w.txt", "hello")
            leftovers = [f for f in os.listdir(".") if f.startswith("w.txt.tmp.")]
            check(rc == 0 and not leftovers, "atomic write temp cleanup", leftovers)
            rc, out, err = run("size", "abc.txt")
            check("size=3" in out, "size legacy", out)
            rc, out, err = run("exist", "abc.txt")
            check(rc == 1, "exist legacy", rc)
            rc, out, err = run("list", ".")
            check(rc == 0 and "stub:Cpath" in out, "list legacy", out)
        finally:
            os.chdir(cwd)
    print("FILE_LEGACY pass=%d fail=%d" % (PASS, FAIL))
    return 0 if FAIL == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
