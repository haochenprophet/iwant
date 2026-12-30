#!/usr/bin/env python3
"""Build tree_cli and run black-box command-line checks (round 11).

Usage: python3 ai/tree-class/validation/cli_smoke.py
"""
import glob
import os
import shutil
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
HERE = os.path.dirname(os.path.abspath(__file__))
OUT_DIR = "/tmp/iwant_tree_validation"
CLI = os.path.join(OUT_DIR, "tree_cli")
STUB = os.path.join(ROOT, "ai", "iwant-class", "validation", "stub")
SHADOW = "/tmp/iwant_tree_incroot"
PASS = 0
FAIL = 0


def check(ok, name, detail=""):
    global PASS, FAIL
    if ok:
        PASS += 1
        return
    FAIL += 1
    print("FAIL:", name, detail)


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


def build_cli():
    make_shadow()
    os.makedirs(OUT_DIR, exist_ok=True)
    cxx = shutil.which(os.environ.get("CXX", "")) or shutil.which("g++") or shutil.which("clang++")
    if not cxx:
        print("tree cli: no C++ compiler")
        return 2
    srcs = [os.path.join(HERE, "cli_main.cpp"),
            os.path.join(ROOT, "ai", "iwant-class", "validation", "stub_impl.cpp")]
    srcs += sorted(glob.glob(os.path.join(ROOT, "src", "tree", "*.cpp")))
    cmd = [cxx, "-std=gnu++11", "-O1", "-g", "-Wall", "-Wextra", "-Werror",
           "-Wno-unused-parameter", "-DLINUX_OS=1", "-DWINDOWS_OS=0",
           "-DWHERE_I=((void)0)", "-I", STUB, "-I", SHADOW,
           "-I", os.path.join(ROOT, "src", "tree"), "-o", CLI] + srcs
    r = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    if r.returncode != 0:
        print(r.stdout[-3000:])
        print("tree cli: build failed rc=%d" % r.returncode)
        return 1
    print("tree cli: build ok (%d sources)" % len(srcs))
    return 0


def main():
    rc = build_cli()
    if rc != 0:
        return rc
    work = tempfile.mkdtemp(prefix="iwant_tree_cli_")
    os.chdir(work)

    def run(args):
        r = subprocess.run([CLI] + args, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        return r.returncode, r.stdout

    def ok_out(args, expected, name):
        rc, out = run(args)
        check(rc == 0 and out == expected, name, "rc=%d out=%r expected=%r" % (rc, out, expected))

    def ok_line(args, expected, name):
        ok_out(args, expected + "\n", name)

    def ok_contains(args, needle, name):
        rc, out = run(args)
        check(rc == 0 and needle in out, name, "rc=%d out=%r needle=%r" % (rc, out, needle))

    def fails(args, name):
        rc, out = run(args)
        check(rc != 0 and out.startswith("error:"), name, "rc=%d out=%r" % (rc, out))

    try:
        # ---- dispatch / help ----
        rc, out = run([])
        check(rc == 2 and "usage: tree_cli" in out, "no args usage", "rc=%d out=%r" % (rc, out))
        ok_contains(["help"], "add-root", "help lists add-root")
        ok_contains(["help"], "--file", "help lists --file")
        ok_contains(["help"], "path-stats", "help lists path-stats")
        ok_contains(["help"], "demo", "help lists demo")
        ok_contains(["-h"], "from-codec", "help -h lists from-codec")
        ok_contains(["--help"], "export", "help --help lists export")
        ok_out(["demo"],
               "demo: ordered trees ok (bst avl rb btree bplus treap splay)\n"
               "demo: containers ok (heap trie segment fenwick union-find leftist skew)\n"
               "demo: algorithms ok (lca=1 distance=4 hld_sum=21 lct_sum=21)\n"
               "demo: storage ok (db=2 codec=2)\n"
               "demo=ok checks=23\n",
               "demo showcase")
        fails(["bogus"], "unknown action")
        fails(["init", "--file"], "missing --file value")
        fails(["count", "--bogus", "--file", "x.db"], "unknown option")
        ok_contains(["init"], "ok", "init without file in memory")

        db = os.path.join(work, "main.db")
        ok_line(["init", "--file", db], "ok", "init file")
        check(os.path.exists(db), "init creates db file")
        with open(db, "r", encoding="utf-8") as f:
            check(f.read() == "tree-db/1\ncount 0\n", "init writes empty tree-db/1")
        ok_line(["count", "--file", db], "nodes=0 roots=0", "empty count")
        ok_out(["dump", "--file", db], "tree-db/1\ncount 0\n", "empty dump")
        ok_line(["validate", "--file", db], "ok", "empty validate")
        ok_line(["roots", "--file", db], "", "empty roots")
        ok_line(["find-label", "x", "--file", db], "", "empty find-label")
        ok_line(["find-value", "0", "--file", db], "", "empty find-value")
        fails(["get", "1", "--file", db], "get unknown empty")
        fails(["children", "1", "--file", db], "children unknown empty")
        fails(["parent", "1", "--file", db], "parent unknown empty")
        fails(["path", "1", "--file", db], "path unknown empty")
        fails(["depth", "1", "--file", db], "depth unknown empty")
        fails(["subtree", "1", "--file", db], "subtree unknown empty")
        fails(["remove", "1", "--file", db], "remove unknown empty")
        fails(["move", "1", "0", "--file", db], "move unknown empty")
        fails(["update", "1", "5", "--file", db], "update unknown empty")
        fails(["set-value", "1", "5", "--file", db], "set-value unknown empty")
        fails(["set-label", "1", "x", "--file", db], "set-label unknown empty")
        fails(["add-child", "1", "5", "--file", db], "add-child missing parent")

        # ---- build a forest ----
        ok_line(["add-root", "10", "root one", "--file", db], "1", "add root 1")
        ok_line(["add-root", "20", "root two", "--file", db], "2", "add root 2")
        ok_line(["add-root", "30", "", "3", "-4", "--file", db], "3", "add root 3 typed")
        ok_line(["add-child", "1", "40", "child A", "--file", db], "4", "add child 4")
        ok_line(["add-child", "1", "50", "child B", "--file", db], "5", "add child 5")
        ok_line(["add-child", "4", "60", "leaf", "--file", db], "6", "add child 6")
        ok_line(["add-child", "3", "70", "third child", "7", "8", "--file", db], "7", "add child 7 typed")
        ok_line(["get", "1", "--file", db],
                "id=1 parent=0 value=10 type=0 property=0 label=726f6f74206f6e65", "get root 1")
        ok_line(["get", "3", "--file", db],
                "id=3 parent=0 value=30 type=3 property=-4 label=-", "get typed root 3")
        ok_line(["get", "6", "--file", db],
                "id=6 parent=4 value=60 type=0 property=0 label=6c656166", "get leaf 6")
        ok_line(["get", "7", "--file", db],
                "id=7 parent=3 value=70 type=7 property=8 label=7468697264206368696c64", "get typed child 7")
        ok_line(["roots", "--file", db], "1 2 3", "roots order")
        ok_line(["children", "1", "--file", db], "4 5", "children 1 order")
        ok_line(["children", "3", "--file", db], "7", "children 3")
        ok_line(["children", "4", "--file", db], "6", "children 4")
        ok_line(["children", "6", "--file", db], "", "children leaf empty")
        ok_line(["parent", "6", "--file", db], "4", "parent of 6")
        ok_line(["parent", "1", "--file", db], "0", "parent of root")
        ok_line(["path", "6", "--file", db], "1 4 6", "path 6")
        ok_line(["depth", "6", "--file", db], "2", "depth 6")
        ok_line(["depth", "1", "--file", db], "0", "depth root")
        ok_line(["subtree", "1", "--file", db], "1 4 6 5", "subtree 1 preorder")
        ok_line(["subtree", "3", "--file", db], "3 7", "subtree 3")
        ok_line(["find-label", "child A", "--file", db], "4", "find-label child A")
        ok_line(["find-label", "leaf", "--file", db], "6", "find-label leaf")
        ok_line(["find-label", "", "--file", db], "3", "find-label empty")
        ok_line(["find-value", "60", "--file", db], "6", "find-value 60")
        ok_line(["find-value", "10", "--file", db], "1", "find-value 10")
        ok_line(["find-value", "-4", "--file", db], "", "find-value no match")
        ok_line(["count", "--file", db], "nodes=7 roots=3", "count built")
        ok_line(["validate", "--file", db], "ok", "validate built")
        ok_contains(["dump", "--file", db], "node 3 0 30 3 -4 -\n", "dump typed root line")
        ok_contains(["dump", "--file", db], "node 7 3 70 7 8 7468697264206368696c64\n", "dump child line")

        # ---- update / set / move / remove ----
        ok_line(["update", "4", "41", "renamed", "5", "-6", "--file", db], "ok", "update 4")
        ok_line(["get", "4", "--file", db],
                "id=4 parent=1 value=41 type=5 property=-6 label=72656e616d6564", "get updated 4")
        ok_line(["find-label", "child A", "--file", db], "", "old label index removed")
        ok_line(["find-label", "renamed", "--file", db], "4", "new label index")
        ok_line(["set-value", "5", "51", "--file", db], "ok", "set-value 5")
        ok_line(["get", "5", "--file", db],
                "id=5 parent=1 value=51 type=0 property=0 label=6368696c642042", "get set-value 5")
        ok_line(["set-label", "5", "label B", "--file", db], "ok", "set-label 5")
        ok_line(["get", "5", "--file", db],
                "id=5 parent=1 value=51 type=0 property=0 label=6c6162656c2042", "get set-label 5")
        ok_line(["set-label", "5", "", "--file", db], "ok", "set-label 5 empty")
        ok_line(["get", "5", "--file", db],
                "id=5 parent=1 value=51 type=0 property=0 label=-", "get empty label 5")
        ok_line(["move", "5", "4", "--file", db], "ok", "move 5 under 4")
        ok_line(["children", "1", "--file", db], "4", "children 1 after move")
        ok_line(["children", "4", "--file", db], "6 5", "children 4 after move")
        ok_line(["path", "5", "--file", db], "1 4 5", "path 5 after move")
        ok_line(["depth", "5", "--file", db], "2", "depth 5 after move")
        fails(["move", "4", "6", "--file", db], "move cycle rejected")
        fails(["move", "1", "6", "--file", db], "move root under descendant rejected")
        fails(["move", "4", "4", "--file", db], "move self rejected")
        fails(["move", "4", "999", "--file", db], "move unknown parent rejected")
        ok_line(["move", "6", "0", "--file", db], "ok", "move 6 to root")
        ok_line(["roots", "--file", db], "1 2 3 6", "roots after move to root")
        ok_line(["path", "6", "--file", db], "6", "path moved root")
        ok_line(["move", "6", "4", "--file", db], "ok", "move 6 back")
        ok_line(["roots", "--file", db], "1 2 3", "roots after move back")
        ok_line(["children", "4", "--file", db], "5 6", "children 4 after move back")
        fails(["remove", "4", "--file", db], "remove non-leaf rejected")
        ok_line(["remove", "4", "--recursive", "--file", db], "ok", "remove subtree")
        fails(["get", "4", "--file", db], "removed node 4 gone")
        fails(["get", "5", "--file", db], "removed node 5 gone")
        fails(["get", "6", "--file", db], "removed node 6 gone")
        ok_line(["count", "--file", db], "nodes=4 roots=3", "count after remove")
        ok_line(["roots", "--file", db], "1 2 3", "roots after remove")
        ok_line(["children", "3", "--file", db], "7", "children 3 after remove")
        ok_line(["find-value", "60", "--file", db], "", "index cleaned after remove")
        ok_line(["validate", "--file", db], "ok", "validate after remove")
        ok_line(["add-child", "3", "80", "after", "--file", db], "8", "id monotonic after remove")
        ok_line(["count", "--file", db], "nodes=5 roots=3", "count after re-add")
        ok_line(["remove", "7", "-r", "--file", db], "ok", "remove -r alias")
        ok_line(["count", "--file", db], "nodes=4 roots=3", "count after -r remove")
        ok_line(["children", "3", "--file", db], "8", "children 3 after -r remove")
        ok_line(["find-value", "70", "--file", db], "", "index cleaned after -r remove")

        # ---- algorithm actions over the database (lca / distance / path-stats) ----
        algo_db = os.path.join(work, "algo.db")
        ok_line(["add-root", "1", "r", "--file", algo_db], "1", "algo add root 1")
        ok_line(["add-child", "1", "2", "a", "--file", algo_db], "2", "algo add a")
        ok_line(["add-child", "1", "3", "b", "--file", algo_db], "3", "algo add b")
        ok_line(["add-child", "2", "4", "d", "--file", algo_db], "4", "algo add d")
        ok_line(["add-child", "2", "5", "e", "--file", algo_db], "5", "algo add e")
        ok_line(["add-child", "3", "6", "f", "--file", algo_db], "6", "algo add f")
        ok_line(["add-child", "5", "7", "g", "--file", algo_db], "7", "algo add g")
        ok_line(["add-root", "99", "other", "--file", algo_db], "8", "algo add other root")
        ok_line(["add-root", "-5", "neg", "--file", algo_db], "9", "algo add negative root")
        ok_line(["add-child", "9", "-10", "negc", "--file", algo_db], "10", "algo add negative child")
        rc_before, dump_before = run(["dump", "--file", algo_db])
        ok_line(["lca", "4", "6", "--file", algo_db], "1", "lca d/f -> root")
        ok_line(["lca", "5", "7", "--file", algo_db], "5", "lca e/g -> e")
        ok_line(["lca", "4", "4", "--file", algo_db], "4", "lca self")
        ok_line(["lca", "1", "2", "--file", algo_db], "1", "lca root/child")
        ok_line(["distance", "4", "6", "--file", algo_db], "4", "distance d/f")
        ok_line(["distance", "5", "7", "--file", algo_db], "1", "distance e/g")
        ok_line(["distance", "4", "4", "--file", algo_db], "0", "distance self")
        ok_line(["distance", "1", "2", "--file", algo_db], "1", "distance root/child")
        ok_line(["path-stats", "4", "7", "--file", algo_db], "sum=18 min=2 max=7", "path-stats d/g")
        ok_line(["path-stats", "7", "4", "--file", algo_db], "sum=18 min=2 max=7", "path-stats g/d same")
        ok_line(["path-stats", "2", "6", "--file", algo_db], "sum=12 min=1 max=6", "path-stats a/f")
        ok_line(["path-stats", "2", "2", "--file", algo_db], "sum=2 min=2 max=2", "path-stats single")
        ok_line(["path-stats", "10", "9", "--file", algo_db], "sum=-15 min=-10 max=-5", "path-stats negative")
        fails(["lca", "4", "8", "--file", algo_db], "lca across trees fails")
        fails(["distance", "4", "8", "--file", algo_db], "distance across trees fails")
        fails(["path-stats", "4", "8", "--file", algo_db], "path-stats across trees fails")
        fails(["lca", "4", "999", "--file", algo_db], "lca unknown id fails")
        fails(["lca", "4", "abc", "--file", algo_db], "lca bad id fails")
        fails(["lca", "4", "--file", algo_db], "lca missing arg fails")
        fails(["distance", "4", "--file", algo_db], "distance missing arg fails")
        fails(["path-stats", "4", "--file", algo_db], "path-stats missing arg fails")
        rc_after, dump_after = run(["dump", "--file", algo_db])
        check(rc_before == 0 and rc_after == 0 and dump_before == dump_after,
              "algorithm actions do not modify database")

        # ---- export / import ----
        exp = os.path.join(work, "exported.db")
        ok_line(["export", exp, "--file", db], "ok", "export")
        ok_line(["count", "--file", exp], "nodes=4 roots=3", "exported count")
        rc1, d1 = run(["dump", "--file", db])
        rc2, d2 = run(["dump", "--file", exp])
        check(rc1 == 0 and rc2 == 0 and d1 == d2, "export dump equal", "rc1=%d rc2=%d" % (rc1, rc2))
        spaced = os.path.join(work, "copy file.db")
        ok_line(["export", spaced, "--file", db], "ok", "export spaced path")
        ok_line(["count", "--file", spaced], "nodes=4 roots=3", "spaced count")
        imp = os.path.join(work, "imported.db")
        ok_line(["import", spaced, "--file", imp], "ok", "import")
        rc1, di = run(["dump", "--file", imp])
        check(rc1 == 0 and di == d1, "import dump equal")
        fails(["import", os.path.join(work, "missing.db"), "--file", imp], "import missing fails")
        corrupt = os.path.join(work, "corrupt.db")
        with open(corrupt, "w", encoding="utf-8") as f:
            f.write("not a tree db\n")
        fails(["import", corrupt, "--file", imp], "import corrupt fails")
        rc, di2 = run(["dump", "--file", imp])
        check(rc == 0 and di2 == d1, "failed import keeps target")
        fails(["export", os.path.join(work, "no_such_dir", "out.db"), "--file", db], "export bad path fails")
        fails(["export", "--file", db], "export missing arg fails")

        # ---- codec bridge ----
        tree_txt = os.path.join(work, "out.tree")
        ok_line(["to-codec", tree_txt, "--file", db], "ok", "to-codec")
        with open(tree_txt, "r", encoding="utf-8") as f:
            ttext = f.read()
        check(ttext.startswith("tree-codec/1\nroots 3\n"), "to-codec format", ttext[:80])
        cdb = os.path.join(work, "codec.db")
        ok_line(["from-codec", tree_txt, "--file", cdb], "ok", "from-codec")
        ok_line(["count", "--file", cdb], "nodes=4 roots=3", "from-codec count")
        ok_line(["roots", "--file", cdb], "1 2 3", "from-codec roots")
        ok_line(["children", "3", "--file", cdb], "4", "from-codec children 3")
        ok_line(["get", "4", "--file", cdb],
                "id=4 parent=3 value=80 type=0 property=0 label=6166746572", "from-codec child fields")
        ok_line(["get", "2", "--file", cdb],
                "id=2 parent=0 value=20 type=0 property=0 label=726f6f742074776f", "from-codec root 2")
        ok_line(["validate", "--file", cdb], "ok", "from-codec validate")
        fails(["to-codec", "--file", db], "to-codec missing arg fails")
        fails(["from-codec", os.path.join(work, "missing.tree"), "--file", cdb], "from-codec missing fails")
        bad_tree = os.path.join(work, "bad.tree")
        with open(bad_tree, "w", encoding="utf-8") as f:
            f.write("tree-codec/1\nroots 1\n")
        fails(["from-codec", bad_tree, "--file", cdb], "from-codec corrupt fails")
        fails(["to-codec", os.path.join(work, "no_such_dir", "x.tree"), "--file", db], "to-codec bad path fails")

        # ---- payload commands, auto v2 dump/export/codec (round G8) ----
        pay_db = os.path.join(work, "payload.db")
        ok_line(["add-root", "10", "proot", "1", "2", "--file", pay_db], "1", "payload add root")
        ok_line(["get-payload", "1", "--file", pay_db], "id=1 tag=none text=-", "payload none get")
        ok_line(["set-payload", "1", "i64", "42", "--file", pay_db], "ok", "payload set i64")
        ok_line(["get-payload", "1", "--file", pay_db], "id=1 tag=i64 text=42", "payload i64 get")
        ok_line(["get", "1", "--file", pay_db],
                "id=1 parent=0 value=10 type=1 property=2 label=70726f6f74",
                "payload set keeps legacy fields")
        ok_line(["add-child", "1", "20", "pchild", "--file", pay_db], "2", "payload add child")
        ok_line(["set-payload", "2", "string", "6162", "--file", pay_db], "ok", "payload set string")
        ok_line(["get-payload", "2", "--file", pay_db], "id=2 tag=string text=6162", "payload string get")
        ok_line(["add-child", "1", "30", "pchild2", "--file", pay_db], "3", "payload add child 2")
        ok_line(["set-payload", "3", "custom.point", "312c32", "--file", pay_db], "ok",
                "payload set custom point")
        ok_line(["get-payload", "3", "--file", pay_db], "id=3 tag=custom.point text=312c32",
                "payload custom point get")
        ok_line(["add-root", "40", "pint", "--file", pay_db], "4", "payload add root 2")
        ok_line(["set-payload", "4", "udata.int", "2:9", "--file", pay_db], "ok", "payload set udata int")
        ok_line(["get-payload", "4", "--file", pay_db], "id=4 tag=udata.int text=2:9",
                "payload udata int get")
        ok_line(["find-payload", "i64", "42", "--file", pay_db], "1", "payload find i64")
        ok_line(["find-payload", "string", "6162", "--file", pay_db], "2", "payload find string")
        ok_line(["find-payload", "custom.point", "312c32", "--file", pay_db], "3",
                "payload find custom point")
        ok_line(["find-payload", "udata.int", "2:9", "--file", pay_db], "4",
                "payload find udata int")
        ok_line(["find-payload", "i64", "99", "--file", pay_db], "", "payload find miss empty line")
        ok_line(["find-payload", "none", "-", "--file", pay_db], "", "payload find none")
        ok_line(["clear-payload", "2", "--file", pay_db], "ok", "payload clear")
        ok_line(["get-payload", "2", "--file", pay_db], "id=2 tag=none text=-", "payload cleared get")
        ok_line(["find-payload", "none", "-", "--file", pay_db], "2", "payload find none after clear")
        ok_line(["find-payload", "string", "6162", "--file", pay_db], "", "payload find cleared miss")
        ok_line(["set-payload", "1", "u64", "42", "--file", pay_db], "ok", "payload set u64")
        ok_line(["find-payload", "i64", "42", "--file", pay_db], "1", "payload find numeric equivalence")
        ok_line(["find-payload", "u64", "42", "--file", pay_db], "1", "payload find u64")
        ok_line(["set-payload", "2", "i64", "7", "--file", pay_db], "ok", "payload reset int")
        ok_line(["get-payload", "2", "--file", pay_db], "id=2 tag=i64 text=7", "payload reset get")
        fails(["get-payload", "99", "--file", pay_db], "payload get unknown id")
        fails(["get-payload", "0", "--file", pay_db], "payload get id 0 rejected")
        fails(["get-payload", "--file", pay_db], "payload get missing id")
        fails(["set-payload", "1", "bogus", "-", "--file", pay_db], "payload set bad tag")
        fails(["set-payload", "1", "i64", "x", "--file", pay_db], "payload set bad text")
        fails(["set-payload", "1", "i64", "1", "2", "--file", pay_db], "payload set extra arg")
        fails(["set-payload", "99", "i64", "1", "--file", pay_db], "payload set unknown id")
        fails(["set-payload", "0", "i64", "1", "--file", pay_db], "payload set id 0 rejected")
        fails(["set-payload", "1", "custom.unknown", "312c32", "--file", pay_db], "payload set unknown custom")
        fails(["set-payload", "1", "custom.point", "zz", "--file", pay_db], "payload set custom bad hex")
        fails(["clear-payload", "99", "--file", pay_db], "payload clear unknown id")
        fails(["clear-payload", "--file", pay_db], "payload clear missing id")
        fails(["find-payload", "i64", "--file", pay_db], "payload find missing text")
        fails(["find-payload", "i64", "x", "--file", pay_db], "payload find bad text")
        fails(["find-payload", "bogus", "-", "--file", pay_db], "payload find bad tag")
        # update/set-value/set-label keep payloads
        ok_line(["update", "1", "11", "proot2", "2", "3", "--file", pay_db], "ok", "payload legacy update")
        ok_line(["get-payload", "1", "--file", pay_db], "id=1 tag=u64 text=42",
                "payload survives legacy update")
        ok_line(["set-value", "1", "12", "--file", pay_db], "ok", "payload set-value")
        ok_line(["set-label", "1", "pron", "--file", pay_db], "ok", "payload set-label")
        ok_line(["get-payload", "1", "--file", pay_db], "id=1 tag=u64 text=42",
                "payload survives set value/label")
        # dump auto v2
        dump_out = os.path.join(work, "payload_dump.txt")
        rc, dtext = run(["dump", "--file", pay_db])
        check(rc == 0 and dtext.startswith("tree-db/2\ncount 4\n") and " i64 7\n" in dtext and
              " custom.point 312c32\n" in dtext and " u64 42\n" in dtext,
              "payload dump auto v2", dtext[:160])
        # export/import auto v2 with custom payloads
        pay_exp = os.path.join(work, "payload_export.db")
        ok_line(["export", pay_exp, "--file", pay_db], "ok", "payload export v2")
        with open(pay_exp, "r", encoding="utf-8") as f:
            pexp = f.read()
        check(pexp.startswith("tree-db/2\ncount 4\n"), "payload export header v2", pexp[:80])
        pay_imp = os.path.join(work, "payload_import.db")
        ok_line(["import", pay_exp, "--file", pay_imp], "ok", "payload import v2")
        ok_line(["get-payload", "3", "--file", pay_imp], "id=3 tag=custom.point text=312c32",
                "payload import custom kept")
        ok_line(["get-payload", "1", "--file", pay_imp], "id=1 tag=u64 text=42",
                "payload import u64 kept")
        ok_line(["get", "1", "--file", pay_imp],
                "id=1 parent=0 value=12 type=2 property=3 label=70726f6e",
                "payload import legacy fields kept")
        # to-codec/from-codec auto v2 preserving payloads and legacy fields
        pay_tree = os.path.join(work, "payload.tree")
        ok_line(["to-codec", pay_tree, "--file", pay_db], "ok", "payload to-codec v2")
        with open(pay_tree, "r", encoding="utf-8") as f:
            ptext = f.read()
        check(ptext.startswith("tree-codec/2\nroots 2\n") and " custom.point 312c32\n" in ptext and
              " udata.int 2:9\n" in ptext and " u64 42\n" in ptext,
              "payload to-codec writes v2", ptext[:160])
        pay_db2 = os.path.join(work, "payload2.db")
        ok_line(["from-codec", pay_tree, "--file", pay_db2], "ok", "payload from-codec v2")
        ok_line(["count", "--file", pay_db2], "nodes=4 roots=2", "payload from-codec count")
        ok_line(["get-payload", "4", "--file", pay_db2], "id=4 tag=custom.point text=312c32",
                "payload codec custom roundtrip")
        ok_line(["get-payload", "2", "--file", pay_db2], "id=2 tag=udata.int text=2:9",
                "payload codec udata roundtrip")
        ok_line(["get-payload", "3", "--file", pay_db2], "id=3 tag=i64 text=7",
                "payload codec int child roundtrip")
        ok_line(["get-payload", "1", "--file", pay_db2], "id=1 tag=u64 text=42",
                "payload codec u64 roundtrip")
        ok_line(["get", "1", "--file", pay_db2],
                "id=1 parent=0 value=12 type=2 property=3 label=70726f6e",
                "payload codec preserves legacy fields")
        ok_line(["get", "4", "--file", pay_db2],
                "id=4 parent=1 value=30 type=0 property=0 label=706368696c6432",
                "payload codec preserves child legacy fields")
        ok_line(["get", "2", "--file", pay_db2],
                "id=2 parent=0 value=40 type=0 property=0 label=70696e74",
                "payload codec preserves payload node legacy value")
        ok_line(["find-payload", "udata.int", "2:9", "--file", pay_db2], "2",
                "payload codec find after roundtrip")
        # unknown custom tag in codec/DB file fails cleanly with CLI registry
        bad_pay_tree = os.path.join(work, "bad_payload.tree")
        with open(bad_pay_tree, "w", encoding="utf-8") as f:
            f.write("tree-codec/2\nroots 1\nnode 1 0 0 0 - custom.unknown 31\n")
        fails(["from-codec", bad_pay_tree, "--file", pay_db2], "payload codec unknown custom fails")
        bad_pay_db = os.path.join(work, "bad_payload.db")
        with open(bad_pay_db, "w", encoding="utf-8") as f:
            f.write("tree-db/2\ncount 1\nnode 1 0 0 0 0 - custom.unknown 31\n")
        fails(["count", "--file", bad_pay_db], "payload db unknown custom fails")
        bad_pay_db2 = os.path.join(work, "bad_payload.db")
        ok_line(["get-payload", "1", "--file", pay_db2], "id=1 tag=u64 text=42",
                "payload codec failed unknown custom keeps target")
        # clearing every payload returns dump to v1
        clear_db = os.path.join(work, "payload_clear.db")
        ok_line(["add-root", "1", "r", "--file", clear_db], "1", "clear-all add root")
        ok_line(["set-payload", "1", "i64", "5", "--file", clear_db], "ok", "clear-all set payload")
        ok_line(["clear-payload", "1", "--file", clear_db], "ok", "clear-all clear payload")
        ok_out(["dump", "--file", clear_db], "tree-db/1\ncount 1\nnode 1 0 1 0 0 72\n",
               "clear-all dump back to v1")

        # ---- labels with spaces/newlines through codec ----
        sp_db = os.path.join(work, "sp.db")
        ok_line(["add-root", "-5", "line\nbreak", "2", "3", "--file", sp_db], "1", "add special label")
        ok_line(["get", "1", "--file", sp_db],
                "id=1 parent=0 value=-5 type=2 property=3 label=6c696e650a627265616b", "special label get")
        sp_tree = os.path.join(work, "sp.tree")
        ok_line(["to-codec", sp_tree, "--file", sp_db], "ok", "special to-codec")
        sp_db2 = os.path.join(work, "sp2.db")
        ok_line(["from-codec", sp_tree, "--file", sp_db2], "ok", "special from-codec")
        ok_line(["get", "1", "--file", sp_db2],
                "id=1 parent=0 value=-5 type=2 property=3 label=6c696e650a627265616b", "special label preserved")

        # ---- aliases / missing / corrupt DB / numeric edges ----
        alias_db = os.path.join(work, "alias.db")
        ok_line(["add-root", "1", "-f", alias_db], "1", "add -f alias")
        ok_line(["count", "--file", alias_db], "nodes=1 roots=1", "alias db count")
        missing_db = os.path.join(work, "does_not_exist.db")
        ok_line(["count", "--file", missing_db], "nodes=0 roots=0", "missing file starts empty")
        check(not os.path.exists(missing_db), "read on missing file does not create it")
        check((run(["add-root", "5"])[0] == 0), "in-memory add-root ok")
        ok_line(["count"], "nodes=0 roots=0", "no-file count is memory-only")
        bad_db = os.path.join(work, "ba.db")
        with open(bad_db, "w", encoding="utf-8") as f:
            f.write("garbage\n")
        fails(["count", "--file", bad_db], "corrupt db read fails")
        fails(["add-root", "1", "--file", bad_db], "corrupt db mutation fails")
        with open(bad_db, "r", encoding="utf-8") as f:
            check(f.read() == "garbage\n", "corrupt db not overwritten")
        num_db = os.path.join(work, "num.db")
        ok_line(["add-root", "-5", "neg", "--file", num_db], "1", "negative value")
        ok_line(["get", "1", "--file", num_db],
                "id=1 parent=0 value=-5 type=0 property=0 label=6e6567", "negative value get")
        ok_line(["add-root", "9223372036854775807", "max", "--file", num_db], "2", "LLONG_MAX value")
        ok_line(["get", "2", "--file", num_db],
                "id=2 parent=0 value=9223372036854775807 type=0 property=0 label=6d6178", "LLONG_MAX get")
        fails(["add-root", "9223372036854775808", "--file", num_db], "value overflow rejected")
        fails(["add-root", "1", "lab", "2147483648", "--file", num_db], "type overflow rejected")
        ok_line(["add-root", "1", "lab", "-2147483648", "2147483647", "--file", num_db], "3", "INT boundary")
        ok_line(["get", "3", "--file", num_db],
                "id=3 parent=0 value=1 type=-2147483648 property=2147483647 label=6c6162", "INT boundary get")
        fails(["add-root", "--file", num_db], "add-root missing value fails")
        fails(["add-child", "2", "--file", num_db], "add-child missing value fails")
        fails(["add-child", "abc", "5", "--file", num_db], "add-child bad parent fails")
        fails(["add-child", "0", "5", "--file", num_db], "add-child zero parent fails")
        fails(["get", "1", "2", "--file", num_db], "get extra arg fails")
        fails(["update", "1", "--file", num_db], "update missing value fails")
        fails(["set-value", "1", "abc", "--file", num_db], "set-value bad number fails")
        fails(["find-value", "abc", "--file", num_db], "find-value bad number fails")
        fails(["remove", "1", "2", "--file", num_db], "remove extra arg fails")
        # ---- audit edge cases (round 19) ----
        edge_db = os.path.join(work, "edge.db")
        ok_line(["add-root", "1", "r", "--file", edge_db], "1", "edge add root")
        ok_line(["add-child", "1", "2", "c", "--file", edge_db], "2", "edge add child")
        fails(["get", "0", "--file", edge_db], "edge get id 0 rejected")
        fails(["children", "0", "--file", edge_db], "edge children id 0 rejected")
        fails(["parent", "0", "--file", edge_db], "edge parent id 0 rejected")
        fails(["path", "0", "--file", edge_db], "edge path id 0 rejected")
        fails(["depth", "0", "--file", edge_db], "edge depth id 0 rejected")
        fails(["subtree", "0", "--file", edge_db], "edge subtree id 0 rejected")
        fails(["remove", "0", "--file", edge_db], "edge remove id 0 rejected")
        fails(["update", "0", "1", "--file", edge_db], "edge update id 0 rejected")
        fails(["set-value", "0", "1", "--file", edge_db], "edge set-value id 0 rejected")
        fails(["set-label", "0", "x", "--file", edge_db], "edge set-label id 0 rejected")
        fails(["move", "0", "1", "--file", edge_db], "edge move id 0 rejected")
        fails(["get", "9223372036854775807", "--file", edge_db], "edge huge id unknown")
        fails(["add-child", "9223372036854775807", "3", "--file", edge_db], "edge huge parent rejected")
        ok_line(["update", "2", "-7", "negchild", "0", "0", "--file", edge_db], "ok",
                "edge negative value update")
        ok_line(["get", "2", "--file", edge_db],
                "id=2 parent=1 value=-7 type=0 property=0 label=6e65676368696c64",
                "edge negative value get")
        ok_line(["find-value", "-7", "--file", edge_db], "2", "edge find negative value")
        ok_line(["add-child", "1", "--file", edge_db, "9", "flagpos"], "3",
                "edge --file between positionals")
        ok_line(["remove", "--recursive", "3", "--file", edge_db], "ok",
                "edge remove --recursive before id")
        ok_line(["count", "--file", edge_db], "nodes=2 roots=1", "edge count after flag-first remove")
        ok_line(["export", edge_db, "--file", edge_db], "ok", "edge export onto itself")
        ok_line(["validate", "--file", edge_db], "ok", "edge validate after self export")
        empty_db = os.path.join(work, "edge_empty.db")
        empty_tree = os.path.join(work, "edge_empty.tree")
        ok_line(["init", "--file", empty_db], "ok", "edge empty init")
        ok_line(["to-codec", empty_tree, "--file", empty_db], "ok", "edge empty to-codec")
        ok_line(["from-codec", empty_tree, "--file", empty_db], "ok", "edge empty from-codec")
        ok_line(["count", "--file", empty_db], "nodes=0 roots=0", "edge empty codec roundtrip")
        ok_out(["dump", "--file", empty_db], "tree-db/1\ncount 0\n", "edge empty dump after roundtrip")
        ok_line(["add-root", "5", "--file", empty_db], "1", "edge re-add")
        ok_line(["init", "--file", empty_db], "ok", "edge init clears")
        ok_line(["count", "--file", empty_db], "nodes=0 roots=0", "edge init cleared count")
        fails(["init", "--file", os.path.join(work, "no_dir", "x.db")], "edge init bad dir fails")
        ok_line(["path-stats", "2", "2", "--file", edge_db], "sum=-7 min=-7 max=-7",
                "edge path-stats single negative")
        # ---- O9: strict args, no-arg commands, --recursive scope ----
        fails(["count", "extra", "--file", edge_db], "o9 count rejects extra arg")
        fails(["roots", "extra", "--file", edge_db], "o9 roots rejects extra arg")
        fails(["validate", "extra", "--file", edge_db], "o9 validate rejects extra arg")
        fails(["dump", "extra", "--file", edge_db], "o9 dump rejects extra arg")
        fails(["demo", "extra"], "o9 demo rejects extra arg")
        fails(["count", "--recursive", "--file", edge_db], "o9 count rejects recursive")
        fails(["roots", "--recursive", "--file", edge_db], "o9 roots rejects recursive")
        fails(["remove", "1", "extra", "--recursive", "--file", edge_db],
              "o9 remove rejects extra arg with recursive")
        init_extra_db = os.path.join(work, "init_extra.db")
        ok_line(["add-root", "1", "keep", "--file", init_extra_db], "1", "o9 init-extra setup")
        fails(["init", "extra", "--file", init_extra_db], "o9 init rejects extra arg")
        ok_line(["count", "--file", init_extra_db], "nodes=1 roots=1",
                "o9 failed init-extra did not clear db")
        fails(["add-root", " 5", "--file", init_extra_db], "o9 leading space value rejected")
        fails(["add-root", "+5", "--file", init_extra_db], "o9 plus value rejected")
        fails(["add-root", "5 ", "--file", init_extra_db], "o9 trailing space value rejected")
        fails(["add-root", "0x10", "--file", init_extra_db], "o9 hex value rejected")
        fails(["add-root", "1_000", "--file", init_extra_db], "o9 underscore value rejected")
        fails(["get", "+1", "--file", init_extra_db], "o9 plus id rejected")
        fails(["get", " 1", "--file", init_extra_db], "o9 space id rejected")
        fails(["get", "1 ", "--file", init_extra_db], "o9 trailing space id rejected")
        fails(["find-value", "+1", "--file", init_extra_db], "o9 plus find-value rejected")
        fails(["add-child", "1", "+2", "--file", init_extra_db], "o9 plus child value rejected")
        ok_line(["count", "--file", init_extra_db], "nodes=1 roots=1",
                "o9 rejected numbers did not mutate store")
        ok_line(["add-root", "-0", "--file", init_extra_db], "2", "o9 negative zero value accepted")
        ok_line(["get", "2", "--file", init_extra_db],
                "id=2 parent=0 value=0 type=0 property=0 label=-", "o9 negative zero get")
        # ---- O9: strict custom.point text parser ----
        point_db = os.path.join(work, "point.db")
        ok_line(["add-root", "0", "--file", point_db], "1", "o9 point add root")
        ok_line(["set-payload", "1", "custom.point", "312c32", "--file", point_db], "ok",
                "o9 point set 1,2")
        ok_line(["set-payload", "1", "custom.point", "2d312c2d32", "--file", point_db], "ok",
                "o9 point set -1,-2")
        ok_line(["get-payload", "1", "--file", point_db], "id=1 tag=custom.point text=2d312c2d32",
                "o9 point negative get")
        ok_line(["set-payload", "1", "custom.point", "30312c3032", "--file", point_db], "ok",
                "o9 point set leading zeros")
        ok_line(["get-payload", "1", "--file", point_db], "id=1 tag=custom.point text=312c32",
                "o9 point canonicalized leading zeros")
        ok_line(["set-payload", "1", "custom.point", "323134373438333634372c2d32313437343833363438",
                 "--file", point_db], "ok", "o9 point INT extrema accepted")
        ok_line(["get-payload", "1", "--file", point_db],
                "id=1 tag=custom.point text=323134373438333634372c2d32313437343833363438",
                "o9 point INT extrema get")
        ok_line(["set-payload", "1", "custom.point", "312c32", "--file", point_db], "ok",
                "o9 point reset 1,2")
        bad_points = ["1", "1,", ",2", "1,2,3", "1,2x", " 1,2", "1, 2", "1,2 ", "1,2\n",
                      "+1,2", "1,+2", "2147483648,0", "-2147483649,0", "1,2\x00",
                      "0x1,2", "--1,2", "1.0,2", ",", "1,,2", "1,2-3", "\n1,2", "1,2\t"]
        for bad_raw in bad_points:
            bad_hex = bad_raw.encode("latin-1").hex()
            fails(["set-payload", "1", "custom.point", bad_hex, "--file", point_db],
                  "o9 point rejects " + repr(bad_raw))
            fails(["find-payload", "custom.point", bad_hex, "--file", point_db],
                  "o9 find-payload rejects " + repr(bad_raw))
        ok_line(["get-payload", "1", "--file", point_db], "id=1 tag=custom.point text=312c32",
                "o9 rejected point sets kept previous payload")
        ok_line(["find-payload", "custom.point", "312c32", "--file", point_db], "1",
                "o9 find-payload point still works")
        # ---- O9: atomic to-codec write (symlink replacement, no temp residue) ----
        atom_tree = os.path.join(work, "atomic.tree")
        with open(atom_tree, "w", encoding="utf-8") as f:
            f.write("old target\n")
        ok_line(["to-codec", atom_tree, "--file", pay_db], "ok", "o9 to-codec overwrites target")
        with open(atom_tree, "r", encoding="utf-8") as f:
            atext = f.read()
        check(atext.startswith("tree-codec/2\n"), "o9 to-codec atomic content", atext[:40])
        check(not glob.glob(atom_tree + ".tmp.*"), "o9 to-codec leaves no temp on success")
        if os.name != "nt" and hasattr(os, "symlink"):
            victim = os.path.join(work, "victim.txt")
            link = os.path.join(work, "link.tree")
            with open(victim, "w", encoding="utf-8") as f:
                f.write("victim\n")
            linked = False
            try:
                os.symlink(victim, link)
                linked = True
            except OSError:
                linked = False
            if linked:
                ok_line(["to-codec", link, "--file", pay_db], "ok", "o9 to-codec symlink target")
                with open(victim, "r", encoding="utf-8") as f:
                    vtext = f.read()
                check(vtext == "victim\n", "o9 to-codec did not follow symlink victim", vtext)
                check(not os.path.islink(link), "o9 to-codec replaced symlink itself")
                with open(link, "r", encoding="utf-8") as f:
                    ltext = f.read()
                check(ltext.startswith("tree-codec/2\n"), "o9 to-codec symlink output content")
                check(not glob.glob(link + ".tmp.*"), "o9 to-codec symlink leaves no temp")
        dir_target = os.path.join(work, "dir_target")
        os.mkdir(dir_target)
        fails(["to-codec", dir_target, "--file", pay_db], "o9 to-codec directory target fails")
        check(os.path.isdir(dir_target), "o9 failed to-codec kept directory target")
        check(not glob.glob(dir_target + ".tmp.*"), "o9 failed to-codec leaves no temp")
    finally:
        os.chdir("/")
        shutil.rmtree(work, ignore_errors=True)

    print("TREE_CLI pass=%d fail=%d" % (PASS, FAIL))
    if FAIL != 0:
        return 1
    print("tree cli validation: PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
