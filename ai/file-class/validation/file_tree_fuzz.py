#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Model-based fuzz for the file-tree subsystem (Linux/POSIX).

1) Random directory fixtures + random management operations (mkdir/touch/chmod/
   times/rename/remove, symlink-escape attempts). After each operation the CLI
   must succeed/fail exactly as the model expects and `ftree check --live` must
   pass; every few steps `tree --json` is compared with Python os.lstat.
2) Random CLI option/argument combinations: the binary must never crash or hang;
   successful `--json` runs must emit parseable JSON.
3) Randomized API drift/corruption is covered by tree_main --api-selftest.

Usage: python3 ai/file-class/validation/file_tree_fuzz.py [--seed N] [--ops N]
       [--args N] [--quick] [--exe PATH] [--skip-build]
"""
import argparse
import json
import os
import random
import shutil
import stat as statmod
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
sys.path.insert(0, HERE)
import file_tree_check as gate  # noqa: E402

PASS = 0
FAIL = 0
FAILURES = []


def check(ok, name, detail=""):
    global PASS, FAIL
    if ok:
        PASS += 1
    else:
        FAIL += 1
        FAILURES.append("%s :: %s" % (name, detail))
        print("FAIL  %s  %s" % (name, detail))


def text(b):
    return b.decode("utf-8", errors="replace")


def run(exe, args, timeout=30):
    try:
        r = subprocess.run([exe] + list(args), stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=timeout)
        return r.returncode, r.stdout, r.stderr, False
    except subprocess.TimeoutExpired:
        return -1, b"", b"timeout", True


def write(p, data=b"x"):
    with open(p, "wb") as f:
        f.write(data)


def make_fixture(root, rng):
    os.makedirs(root)
    dirs = [root]
    for i in range(6):
        d = os.path.join(rng.choice(dirs), "d%d" % i)
        if not os.path.exists(d):
            os.makedirs(d)
            dirs.append(d)
    names = ["a.txt", "b.log", "c d", ".hidden", "e", "f.bin", "g.txt"]
    for i in range(12):
        d = rng.choice(dirs)
        p = os.path.join(d, rng.choice(names) + str(i))
        if os.path.exists(p):
            continue
        write(p, bytes([rng.randint(0, 255) for _ in range(rng.randint(0, 16))]))
    os.symlink("a.txt0" if os.path.exists(os.path.join(root, "a.txt0")) else "missing", os.path.join(root, "lnk"))
    return root


def snap(root):
    out = {}
    for dp, dns, fns in os.walk(root, followlinks=False):
        rel_dir = os.path.relpath(dp, root).replace(os.sep, "/")
        if rel_dir != ".":
            out[rel_dir] = ("dir",)
        for d in list(dns):
            p = os.path.join(dp, d)
            if os.path.islink(p):
                out[os.path.relpath(p, root).replace(os.sep, "/")] = ("link", os.readlink(p))
                dns.remove(d)
        for f in fns:
            p = os.path.join(dp, f)
            rel = os.path.relpath(p, root).replace(os.sep, "/")
            if os.path.islink(p):
                out[rel] = ("link", os.readlink(p))
            else:
                st = os.lstat(p)
                out[rel] = ("file", st.st_size)
    return out


def children_dirs(root, s):
    return [root] + [os.path.join(root, r) for r, v in s.items() if v[0] == "dir"]


def existing_nonroot(root, s):
    return [os.path.join(root, r) for r in s if r != "."]


def random_rel(rng, names):
    n = rng.choice(names) + str(rng.randint(0, 999))
    return n


def op_loop(exe, base, rng, ops):
    root = os.path.join(base, "fuzzroot")
    make_fixture(root, rng)
    names = ["n", "m", "p q", "r.txt", ".h", "s.dat", "t"]
    for step in range(ops):
        s = snap(root)
        dirs = children_dirs(root, s)
        nonroot = existing_nonroot(root, s)
        regs = [os.path.join(root, r) for r, v in s.items() if v[0] == "file"]
        links = [os.path.join(root, r) for r, v in s.items() if v[0] == "link"]
        choice = rng.choice(["mkdir", "mkdir_p", "touch", "chmod", "times", "rename", "remove", "remove_r", "escape"])
        rel_for = lambda p: os.path.relpath(p, root).replace(os.sep, "/")
        if choice in ("mkdir", "mkdir_p"):
            parent = rng.choice(dirs)
            name = random_rel(rng, names)
            rel = rel_for(parent)
            target = os.path.join(parent, name)
            relarg = name if rel == "." else rel + "/" + name
            args = ["ftree", "mkdir", root, relarg]
            expected_ok = not os.path.lexists(target)
            if choice == "mkdir_p":
                depth = rng.randint(1, 3)
                chain = [random_rel(rng, names) for _ in range(depth)]
                relarg = ("." if rel == "." else rel) + "/" + "/".join(chain)
                target = os.path.join(parent, *chain)
                args = ["ftree", "mkdir", root, relarg, "--parents"]
                expected_ok = not (os.path.lexists(target) and not os.path.isdir(target))
            rc, out, err, to = run(exe, args)
            if not (expected_ok == (rc == 0) and os.path.isdir(target) == expected_ok):
                check(False, "op %d mkdir" % step, (args, rc, text(err)[:100], os.path.exists(target)))
                break
            check(not to, "op %d mkdir no timeout" % step)
        elif choice == "touch":
            parent = rng.choice(dirs)
            name = random_rel(rng, names)
            p = os.path.join(parent, name)
            relarg = name if parent == root else rel_for(parent) + "/" + name
            expect = (not os.path.exists(p)) or (os.path.isfile(p) and not os.path.islink(p))
            rc, out, err, to = run(exe, ["ftree", "touch", root, relarg])
            check((rc == 0) == expect and os.path.isfile(p) == expect, "op %d touch" % step, (relarg, rc, text(err)[:80]))
        elif choice == "chmod":
            cands = regs + [d for d in dirs if d != root]
            if not cands:
                continue
            p = rng.choice(cands)
            relarg = rel_for(p)
            mode = 0o600 | rng.randint(0, 0o177)
            if os.path.isdir(p):
                mode |= 0o700
            rc, out, err, to = run(exe, ["ftree", "chmod", root, relarg, "%04o" % mode])
            got = statmod.S_IMODE(os.lstat(p).st_mode)
            check(rc == 0 and got == mode, "op %d chmod" % step, (relarg, rc, oct(got), oct(mode), text(err)[:80]))
        elif choice == "times":
            cands = regs + [d for d in dirs if d != root]
            if not cands:
                continue
            p = rng.choice(cands)
            t = rng.randint(0, 2000000000)
            rc, out, err, to = run(exe, ["ftree", "times", root, rel_for(p), str(t)])
            got = int(os.lstat(p).st_mtime)
            check(rc == 0 and got == t, "op %d times" % step, (rel_for(p), rc, got, t))
        elif choice == "rename":
            if not nonroot:
                continue
            src = rng.choice(nonroot)
            dst_parent = rng.choice(dirs)
            name = random_rel(rng, names)
            dst = os.path.join(dst_parent, name)
            rel_dst = name if dst_parent == root else rel_for(dst_parent) + "/" + name
            expect = not os.path.lexists(dst) and os.path.normpath(src) != os.path.normpath(dst)
            if os.path.isdir(src) and not os.path.islink(src):
                if os.path.normpath(dst).startswith(os.path.normpath(src) + os.sep):
                    expect = False
            rc, out, err, to = run(exe, ["ftree", "rename", root, rel_for(src), rel_dst])
            moved = (rc == 0)
            check((rc == 0) == expect and os.path.lexists(dst) == moved and os.path.lexists(src) != moved,
                  "op %d rename" % step, (rel_for(src), rel_dst, rc, expect, text(err)[:80]))
        elif choice in ("remove", "remove_r"):
            if not nonroot:
                continue
            if choice == "remove":
                cands = regs + links + [os.path.join(root, r) for r, v in s.items()
                                        if v[0] == "dir" and not os.listdir(os.path.join(root, r))]
                if not cands:
                    continue
                p = rng.choice(cands)
                rc, out, err, to = run(exe, ["ftree", "remove", root, rel_for(p)])
                check(rc == 0 and not os.path.lexists(p), "op %d remove" % step, (rel_for(p), rc, text(err)[:80]))
            else:
                dirs_nr = [os.path.join(root, r) for r, v in s.items() if v[0] == "dir"]
                if not dirs_nr:
                    continue
                p = rng.choice(dirs_nr)
                rc, out, err, to = run(exe, ["ftree", "remove", root, rel_for(p), "--recursive"])
                check(rc == 0 and not os.path.lexists(p), "op %d remove_r" % step, (rel_for(p), rc, text(err)[:80]))
        else:
            # symlink escape attempts: create outside dir + symlink, try mutators through it
            outside = os.path.join(base, "outside")
            os.makedirs(outside, exist_ok=True)
            write(os.path.join(outside, "keep"), b"k")
            link = os.path.join(root, "sneak")
            if not os.path.lexists(link):
                os.symlink(outside, link)
            before = sorted(os.listdir(outside))
            attempts = [
                ["ftree", "touch", root, "sneak/new"],
                ["ftree", "mkdir", root, "sneak/newdir"],
                ["ftree", "chmod", root, "sneak", "0777"],
                ["ftree", "times", root, "sneak", "1000"],
                ["ftree", "remove", root, "sneak/keep"],
                ["ftree", "touch", root, "sneak"],
            ]
            if regs:
                attempts.append(["ftree", "rename", root, rel_for(rng.choice(regs)), "sneak/moved"])
            for a in attempts:
                rc, out, err, to = run(exe, a)
                check(rc != 0, "op %d escape %s" % (step, a[1]), (a, rc, text(err)[:80]))
            check(sorted(os.listdir(outside)) == before, "op %d escape outside unchanged" % step,
                  sorted(os.listdir(outside)))
            if os.path.lexists(link):
                run(exe, ["ftree", "remove", root, "sneak"])
        # invariant after each operation
        rc, out, err, to = run(exe, ["ftree", "check", root, "--live"])
        if rc != 0 or "tree_check=ok" not in text(out):
            check(False, "op %d check --live" % step, (rc, text(out)[:160], text(err)[:160]))
            break
        if step % 5 == 0:
            rc, out, err, to = run(exe, ["tree", root, "--json"])
            try:
                j = json.loads(text(out))
                nodes = gate.json_nodes(j)
                ref = gate.ref_scan(root)
                ok = len(nodes) == len(ref)
                bad = []
                for rel, ri in ref.items():
                    nj = nodes.get(rel)
                    if nj is None:
                        bad.append((rel, "missing"))
                        continue
                    got = (nj["kind"], nj["size"], nj["mode"], nj["mtime"], nj["link_target"])
                    exp = (ri["kind"], ri["size"], ri["mode"], ri["mtime"], ri["target"])
                    if got != exp:
                        bad.append((rel, got, exp))
                check(ok and not bad, "op %d json vs ref" % step, bad[:3])
            except Exception as e:
                check(False, "op %d json parse" % step, repr(e) + text(out)[:120])
                break
    # cleanup: make dirs writable before TemporaryDirectory cleanup
    for dp, dns, fns in os.walk(root):
        try:
            os.chmod(dp, 0o755)
        except OSError:
            pass


def arg_loop(exe, root, rng, count):
    flags = ["--depth", "--limit", "--follow", "--no-hidden", "--attrs", "--json", "--sort",
             "--type", "--min-size", "--max-size", "--ignore-case", "--live", "--parents",
             "--recursive", "--help", "--bogus", "silent", "--"]
    values = ["0", "1", "5", "18", "-1", "abc", "name", "size", "mtime", "none", "f", "d", "l",
              "200", "999999999999999999999999", "", "--json", "x"]
    cmds = ["tree", "ftree"]
    subs = ["", "tree", "stat", "find", "lca", "hash", "check", "mkdir", "touch", "remove",
            "rename", "chmod", "times", "bogus"]
    for i in range(count):
        args = [rng.choice(cmds)]
        if args[0] == "ftree":
            sub = rng.choice(subs)
            if sub:
                args.append(sub)
        if rng.random() < 0.9:
            args.append(root)
        for _ in range(rng.randint(0, 4)):
            f = rng.choice(flags)
            args.append(f)
            if f in ("--depth", "--limit", "--sort", "--type", "--min-size", "--max-size", "--parents", "--recursive"):
                if rng.random() < 0.8:
                    args.append(rng.choice(values))
        for _ in range(rng.randint(0, 2)):
            args.append(rng.choice(["a.txt", "missing", "dir1", "x", "0644", "1000", "*"]))
        rc, out, err, to = run(exe, args, timeout=10)
        crash = (to or rc < 0 or rc > 255 or
                 b"AddressSanitizer" in err or b"Segmentation" in err or b"Assertion" in err)
        check(not crash, "args %d no crash" % i, (args, rc, text(err)[:100]))
        if rc == 0 and "--json" in args and "--help" not in args:
            try:
                json.loads(text(out))
            except Exception:
                # commands other than tree/stat/find/check/lca/hash may legitimately not emit JSON
                if args[0] == "tree" or (args[0] == "ftree" and len(args) > 1 and args[1] in ("tree", "stat", "find", "lca", "hash", "check")):
                    check(False, "args %d json valid" % i, (args, text(out)[:100]))
                    break


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--exe", default="/tmp/iwant_file_tree_validation/file_tree_fuzz")
    ap.add_argument("--skip-build", action="store_true")
    ap.add_argument("--asan", action="store_true")
    ap.add_argument("--debug", action="store_true")
    ap.add_argument("--quick", action="store_true")
    ap.add_argument("--seed", type=int, default=20261230)
    ap.add_argument("--ops", type=int, default=40)
    ap.add_argument("--args", type=int, default=80)
    ap.add_argument("--compiler", default="")
    args = ap.parse_args()
    if args.quick:
        args.ops = 18
        args.args = 40
    exe = os.path.abspath(args.exe)
    os.makedirs(os.path.dirname(exe), exist_ok=True)
    if not args.skip_build:
        cxx = args.compiler or gate.compiler()
        if not cxx or not gate.build(exe, cxx, args.asan, args.debug):
            print("file tree fuzz: build failed")
            return 2
    if not os.path.isfile(exe):
        print("missing exe: " + exe)
        return 2
    rng = random.Random(args.seed)
    with tempfile.TemporaryDirectory(prefix="iwant_file_tree_fuzz_") as base:
        op_loop(exe, base, rng, args.ops)
        root = os.path.join(base, "argroot")
        make_fixture(root, rng)
        arg_loop(exe, root, rng, args.args)
    print("TREE_FILE_FUZZ pass=%d fail=%d seed=%d ops=%d args=%d%s%s" % (
        PASS, FAIL, args.seed, args.ops, args.args,
        " asan" if args.asan else "", " debug" if args.debug else ""))
    if FAIL:
        for f in FAILURES[:10]:
            print("  - " + f)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
