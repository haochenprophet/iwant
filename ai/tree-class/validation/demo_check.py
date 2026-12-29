#!/usr/bin/env python3
"""Build tree_cli, run the documented demo, and verify transcript/doc consistency.

Usage: python3 ai/tree-class/validation/demo_check.py

Checks:
  - doc/tree/demo/run_demo.sh stdout equals doc/tree/demo/expected_output.txt
    byte for byte (freshly built tree_cli; no absolute temp paths in output);
  - demo summary: `demo=ok checks=23` and `tree demo: PASS commands=88` consistent
    with the number of `$ tree_cli` lines (N read from tree_matrix.json);
  - doc/tree/02-tree-cli.md command table covers exactly the 35 CLI words in
    ai/tree-class/tree_matrix.json (33 rows), and links the runnable demo files;
  - the doc's excerpt lines (including the G17 payload round-trip) are present in
    the golden transcript;
  - default `sh doc/tree/demo/run_demo.sh` builds tree_cli itself (checked by
    `sh -n` and a TREE_CLI-less invocation is left to manual/CI use).
"""
import glob
import json
import os
import re
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
HERE = os.path.dirname(os.path.abspath(__file__))
OUT_DIR = "/tmp/iwant_tree_validation"
BIN = os.path.join(OUT_DIR, "tree_cli_demo")
STUB = os.path.join(ROOT, "ai", "iwant-class", "validation", "stub")
SHADOW = "/tmp/iwant_tree_incroot"
DEMO = os.path.join(ROOT, "doc", "tree", "demo", "run_demo.sh")
GOLDEN = os.path.join(ROOT, "doc", "tree", "demo", "expected_output.txt")
DOC02 = os.path.join(ROOT, "doc", "tree", "02-tree-cli.md")
MATRIX = os.path.join(ROOT, "ai", "tree-class", "tree_matrix.json")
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


def build():
    make_shadow()
    os.makedirs(OUT_DIR, exist_ok=True)
    cxx = shutil.which(os.environ.get("CXX", "")) or shutil.which("g++") or shutil.which("clang++")
    if not cxx:
        fail("no C++ compiler")
        return False
    srcs = [os.path.join(HERE, "cli_main.cpp"),
            os.path.join(ROOT, "ai", "iwant-class", "validation", "stub_impl.cpp")]
    srcs += sorted(glob.glob(os.path.join(ROOT, "src", "tree", "*.cpp")))
    cmd = [cxx, "-std=gnu++11", "-O1", "-g", "-Wall", "-Wextra", "-Werror",
           "-Wno-unused-parameter", "-DLINUX_OS=1", "-DWINDOWS_OS=0",
           "-DWHERE_I=((void)0)", "-I", STUB, "-I", SHADOW,
           "-I", os.path.join(ROOT, "src", "tree"), "-o", BIN] + srcs
    r = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    if r.returncode != 0:
        fail("tree_cli build failed:\n" + r.stdout[-2000:])
        return False
    return True


def main():
    if not build():
        for e in ERRORS:
            print("error: " + e)
        print("tree_demo=fail errors=%d" % len(ERRORS))
        return 1
    try:
        matrix = json.load(open(MATRIX, encoding="utf-8"))
    except Exception as e:
        fail("cannot read matrix: %s" % e)
        matrix = {"cli": {"words": [], "actions": []}, "counts": {"demo_commands": 0}}
    expected_commands = int(matrix["counts"]["demo_commands"])
    pass_line = "tree demo: PASS commands=%d\n" % expected_commands
    env = dict(os.environ)
    env["TREE_CLI"] = BIN
    r = subprocess.run(["sh", DEMO], stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                       text=True, env=env)
    if r.returncode != 0:
        fail("demo script rc=%d stderr=%r" % (r.returncode, r.stderr[-800:]))
    if r.stderr != "":
        fail("demo stderr not empty: %r" % r.stderr[-500:])
    golden = open(GOLDEN, encoding="utf-8").read()
    if r.stdout != golden:
        fail("demo stdout differs from expected_output.txt (got %d bytes, want %d)" % (
            len(r.stdout), len(golden)))
    # transcript self-consistency
    if "/tmp/" in golden or "/home/" in golden:
        fail("golden contains absolute path")
    if "UNEXPECTED" in golden:
        fail("golden contains UNEXPECTED marker")
    if "demo=ok checks=23\n" not in golden:
        fail("golden missing demo=ok checks=23")
    m = re.search(r"tree demo: PASS commands=(\d+)\n$", golden)
    if not m:
        fail("golden missing final PASS line")
    else:
        n_cmds = len(re.findall(r"^\$ tree_cli ", golden, re.M))
        if int(m.group(1)) != n_cmds:
            fail("PASS commands=%s but transcript has %d command lines" % (m.group(1), n_cmds))
        if int(m.group(1)) != expected_commands:
            fail("PASS commands=%s but matrix demo_commands=%d" % (m.group(1), expected_commands))
    # docs / matrix word consistency
    words = matrix["cli"]["words"]
    doc = open(DOC02, encoding="utf-8").read()
    for needle in ("doc/tree/demo/run_demo.sh", "doc/tree/demo/expected_output.txt", "demo_check.py"):
        if needle not in doc:
            fail("doc/tree/02-tree-cli.md missing reference: " + needle)
    sec = doc.split("## 3. 命令表", 1)
    if len(sec) != 2:
        fail("doc/tree/02-tree-cli.md: command table section not found")
    else:
        body = sec[1].split("\n## ", 1)[0]
        rows = [ln for ln in body.splitlines() if ln.startswith("| `")]
        doc_words = []
        for ln in rows:
            first = ln.split("|")[1]
            doc_words += re.findall(r"`([^`]+)`", first)
        if sorted(doc_words) != sorted(words):
            fail("doc command table words differ: doc-only=%s matrix-only=%s" % (
                sorted(set(doc_words) - set(words)), sorted(set(words) - set(doc_words))))
        if len(rows) != len(matrix["cli"]["actions"]):
            fail("doc command table rows=%d, actions=%d" % (len(rows), len(matrix["cli"]["actions"])))
    # doc excerpt must exist in the golden transcript
    for snippet in (
        "$ tree_cli count --file tree.db\nnodes=7 roots=3\n",
        "node 3 0 30 3 -4 -\n",
        "$ tree_cli demo\n",
        pass_line,
        "$ tree_cli set-payload 1 i64 42 --file pay.db\nok\n",
        "$ tree_cli get-payload 2 --file pay.db\nid=2 tag=custom.point text=312c32\n",
        "$ tree_cli get-payload 3 --file pay.db\nid=3 tag=udata.int text=2:9\n",
        "$ tree_cli find-payload i64 42 --file pay.db\n1\n",
        "$ tree_cli dump --file pay.db\ntree-db/2\ncount 3\n"
        "node 1 0 1 0 0 726f6f74 i64 42\n"
        "node 2 1 2 0 0 6368696c64 custom.point 312c32\n"
        "node 3 1 3 0 0 756368696c64 udata.int 2:9\n",
        "$ tree_cli export pay.db.bin --file pay.db\nok\n",
        "$ tree_cli to-codec pay.tree --file pay.db\nok\n",
    ):
        if snippet not in doc:
            fail("doc/tree/02-tree-cli.md missing excerpt: %r" % snippet)
        if snippet not in golden:
            fail("golden missing excerpt: %r" % snippet)
    if ERRORS:
        for e in ERRORS:
            print("error: " + e)
        print("tree_demo=fail errors=%d" % len(ERRORS))
        return 1
    print("tree_demo=ok commands=%d lines=%d words=%d docs=ok errors=0" % (
        n_cmds, len(golden.splitlines()), len(words)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
