#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""File-tree subsystem validation gate (Linux/POSIX primary; Windows layout remains).

Builds a real Cfile::deal_cmd + CfileTree harness (src/file + src/tree with the
shared validation stub) and runs:
  - CfileTree API self-tests (build/attrs/traversal/query/lca/hash/copy/check/ops)
  - CLI tests for `file tree [options]` and `file ftree <command> ...`
  - differential checks against Python os.lstat/os.scandir on generated trees
  - safety/error/edge cases (symlinks, traversal, limits, unreadable dirs, JSON)
Modes: --asan, --debug (_GLIBCXX_DEBUG), --skip-build --exe PATH, --quick.

Usage: python3 ai/file-class/validation/file_tree_check.py
"""
import argparse
import fnmatch
import json
import os
import random
import shutil
import stat as statmod
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
SRC = os.path.join(ROOT, "src")
STUB = os.path.join(HERE, "stub")

PASS = 0
FAIL = 0
FAILURES = []


def check(ok, name, detail=""):
    global PASS, FAIL
    if ok:
        PASS += 1
    else:
        FAIL += 1
        FAILURES.append("%s%s" % (name, (" :: " + str(detail)) if detail else ""))
        print("FAIL  %s  %s" % (name, detail))


def make_shadow():
    shadow = "/tmp/iwant_file_tree_incroot"
    if os.path.isdir(shadow):
        shutil.rmtree(shadow)
    os.makedirs(shadow)
    for name in os.listdir(SRC):
        if name == "debug":
            continue
        p = os.path.join(SRC, name)
        if os.path.isdir(p):
            os.symlink(p, os.path.join(shadow, name))
    return shadow


def compiler():
    env = os.environ.get("CXX")
    if env:
        return env
    for c in ("g++", "clang++"):
        p = shutil.which(c)
        if p:
            return p
    return None


def build(exe, cxx, asan=False, debug=False, opt_level="-O1"):
    shadow = make_shadow()
    sources = [os.path.join(HERE, "tree_main.cpp"),
               os.path.join(HERE, "stub_impl.cpp"),
               os.path.join(ROOT, "src", "memory", "myMemory.cpp")]
    sources += sorted(os.path.join(SRC, "file", f) for f in os.listdir(os.path.join(SRC, "file")) if f.endswith(".cpp"))
    sources += sorted(os.path.join(SRC, "tree", f) for f in os.listdir(os.path.join(SRC, "tree")) if f.endswith(".cpp"))
    cmd = [cxx, "-std=gnu++11", opt_level, "-g", "-Wall", "-Wextra", "-Wno-unused-parameter",
           "-Wno-overloaded-virtual", "-DWHERE_I=((void)0)", "-DLINUX_OS=1", "-DWINDOWS_OS=0",
           "-DFILE_TEST=0", "-I", STUB, "-I", shadow, "-I", os.path.join(SRC, "file")]
    if asan:
        cmd += ["-fsanitize=address,undefined", "-fno-omit-frame-pointer"]
    if debug:
        cmd += ["-D_GLIBCXX_DEBUG", "-D_GLIBCXX_DEBUG_PEDANTIC"]
    cmd += ["-o", exe] + sources
    r = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    if r.returncode != 0:
        print(r.stdout[-4000:])
        print("tree build failed rc=%d" % r.returncode)
        return False
    print("build ok: %s" % exe)
    return True


def run(exe, args, cwd=None, timeout=60):
    r = subprocess.run([exe] + list(args), cwd=cwd, stdout=subprocess.PIPE,
                       stderr=subprocess.PIPE, timeout=timeout)
    return r.returncode, r.stdout, r.stderr


def text(b):
    return b.decode("utf-8", errors="replace")


def write_file(path, data):
    with open(path, "wb") as f:
        f.write(data)


def rel_posix(path, root):
    return os.path.relpath(path, root).replace(os.sep, "/")


def ref_scan(root, include_hidden=True):
    """Reference lstat snapshot matching CfileTree defaults (sort=name, no follow)."""
    out = {}
    root = os.path.abspath(root)

    def walk(path, rel, depth):
        st = os.lstat(path)
        kind = ("dir" if statmod.S_ISDIR(st.st_mode) else
                "link" if statmod.S_ISLNK(st.st_mode) else
                "file" if statmod.S_ISREG(st.st_mode) else
                "fifo" if statmod.S_ISFIFO(st.st_mode) else
                "socket" if statmod.S_ISSOCK(st.st_mode) else
                "block" if statmod.S_ISBLK(st.st_mode) else
                "char" if statmod.S_ISCHR(st.st_mode) else "other")
        info = {
            "rel": rel,
            "name": os.path.basename(path) if rel != "." else os.path.basename(root.rstrip("/")) or "/",
            "kind": kind,
            "size": st.st_size if st.st_size >= 0 else 0,
            "mode": statmod.S_IMODE(st.st_mode),
            "mtime": int(st.st_mtime_ns // 1000000000),
            "mtime_nsec": int(st.st_mtime_ns % 1000000000),
            "inode": st.st_ino,
            "nlink": st.st_nlink,
            "target": os.readlink(path) if kind == "link" else "",
            "hidden": os.path.basename(path).startswith(".") if rel != "." else os.path.basename(root.rstrip("/")).startswith("."),
            "children": [],
        }
        out[rel] = info
        if kind == "dir":
            names = sorted(os.listdir(path))
            for name in names:
                if not include_hidden and name.startswith("."):
                    continue
                child_path = os.path.join(path, name)
                child_rel = name if rel == "." else rel + "/" + name
                info["children"].append(child_rel)
                walk(child_path, child_rel, depth + 1)

    walk(root, ".", 0)
    return out


def json_nodes(root_obj):
    nodes = {}

    def walk(node):
        nodes[node["relative_path"]] = node
        for ch in node["children"]:
            walk(ch)

    walk(root_obj["tree"])
    return nodes


def make_rich_fixture(base):
    root = os.path.join(base, "root")
    os.makedirs(root)
    os.makedirs(os.path.join(root, "empty"))
    os.makedirs(os.path.join(root, "dir1", "sub"))
    os.makedirs(os.path.join(root, ".hiddendir"))
    write_file(os.path.join(root, "a.txt"), b"alpha\n")
    write_file(os.path.join(root, "b.log"), b"log\n")
    write_file(os.path.join(root, ".hidden"), b"h\n")
    write_file(os.path.join(root, "space name.txt"), b"sp\n")
    write_file(os.path.join(root, "dir1", "f1.bin"), b"x" * 100)
    write_file(os.path.join(root, "dir1", ".secret"), b"s\n")
    write_file(os.path.join(root, "dir1", "sub", "deep.txt"), b"deep\n")
    write_file(os.path.join(root, ".hiddendir", "inner"), b"in\n")
    os.symlink("a.txt", os.path.join(root, "link_file"))
    os.symlink("dir1", os.path.join(root, "link_dir"))
    os.symlink("nowhere", os.path.join(root, "dangling"))
    os.symlink(".", os.path.join(root, "loop"))
    ext = os.path.join(base, "ext")
    os.makedirs(ext)
    write_file(os.path.join(ext, "extfile.txt"), b"ext\n")
    os.symlink("../ext", os.path.join(root, "extlink"))
    return root


def test_api(exe, base):
    api_base = os.path.join(base, "api")
    os.makedirs(api_base, exist_ok=True)
    for args in (["--api-selftest", api_base],):
        rc, out, err = run(exe, args)
        t = text(out)
        check(rc == 0 and "TREE_FILE_API" in t and "fail=0" in t, "api selftest", t[-400:] + text(err)[-300:])
        print(t.strip().splitlines()[-1] if t.strip() else "api selftest no output")


def test_cli_basic(exe, root):
    rc, out, err = run(exe, ["tree", root])
    check(rc == 18 - 1, "cli: tree exit=count", rc)  # rich fixture has 18 entries
    lines = text(out).splitlines()
    check(lines and lines[0] == root, "cli: tree root line", lines[:2])
    check(any(l == "  a.txt" for l in lines), "cli: tree child indent", lines[:6])
    check(any(l == "  dir1/" for l in lines), "cli: tree dir marker")
    check(any(l == "  link_file@" for l in lines), "cli: tree link marker")
    check(any(l == "    f1.bin" for l in lines), "cli: tree nested indent")

    rc, out, err = run(exe, ["tree", root, "--attrs"])
    t = text(out)
    check(rc == 17, "cli: tree attrs exit", rc)
    check("kind=file" in t and "size=6" in t and "mode=" in t, "cli: attrs fields", t[:200])
    check("target=a.txt" in t, "cli: attrs symlink target", t[:300])

    rc, out, err = run(exe, ["tree", root, "--json"])
    check(rc == 17, "cli: tree json exit", rc)
    try:
        j = json.loads(text(out))
        check(j["root"] == root, "cli: json root")
        nodes = json_nodes(j)
        ref = ref_scan(root)
        check(len(nodes) == len(ref), "cli: json node count", (len(nodes), len(ref)))
        for rel, ri in ref.items():
            nj = nodes.get(rel)
            ok = nj is not None and (nj["kind"], nj["size"], nj["mode"], nj["mtime"], nj["mtime_nsec"], nj["link_target"]) == (
                ri["kind"], ri["size"], ri["mode"], ri["mtime"], ri["mtime_nsec"], ri["target"])
            check(ok, "cli: json node %s" % rel, (nj and (nj["kind"], nj["size"], nj["mode"], nj["mtime"], nj["link_target"]), ri))
        st = j["stats"]
        check(st["entries"] == 18 and st["files"] == 8 and st["directories"] == 5 and st["symlinks"] == 5,
              "cli: json stats counts", st)
        check(st["bytes"] == 6 + 4 + 2 + 3 + 100 + 2 + 5 + 3, "cli: json stats bytes", st["bytes"])
        check(j["hash"] and len(j["hash"]) == 16, "cli: json hash")
    except Exception as e:
        check(False, "cli: tree json parse", repr(e) + text(out)[:200])

    # options
    rc, out, err = run(exe, ["tree", root, "--depth", "1"])
    check(rc == 12, "cli: depth 1 count=12", rc)
    check("  dir1/" in text(out) and "    f1.bin" not in text(out), "cli: depth 1 output")
    rc, out, err = run(exe, ["tree", root, "--depth", "0"])
    check(rc == 0 and text(out).strip() == root, "cli: depth 0 root only", text(out))
    rc, out, err = run(exe, ["tree", root, "--no-hidden"])
    check(rc == 13, "cli: no-hidden count=13", rc)
    check(".hidden" not in text(out) and "a.txt" in text(out), "cli: no-hidden output")
    rc, out, err = run(exe, ["tree", root, "--sort", "size"])
    check(rc == 17, "cli: sort size exit", rc)
    check(text(out).splitlines()[0] == root, "cli: sort root")
    rc, out, err = run(exe, ["tree", root, "--limit", "5"])
    check(rc <= 4, "cli: limit count<=4", rc)
    check("truncated" not in text(out), "cli: limit no tree corruption")
    rc, out, err = run(exe, ["tree", root, "--bad"])
    check(rc != 0 and "unknown option" in text(err), "cli: unknown option", (rc, text(err)))
    rc, out, err = run(exe, ["tree", root, "--depth", "5000"])
    check(rc != 0 and "invalid --depth" in text(err), "cli: bad depth", (rc, text(err)))
    rc, out, err = run(exe, ["tree", root, "--limit", "0"])
    check(rc != 0 and "invalid --limit" in text(err), "cli: bad limit", (rc, text(err)))
    rc, out, err = run(exe, ["tree", root, "--sort", "bogus"])
    check(rc != 0 and "invalid --sort" in text(err), "cli: bad sort", (rc, text(err)))


def test_cli_follow(exe, base, root):
    rc, out, err = run(exe, ["tree", root, "--follow", "--json"])
    check(rc == 18, "cli: follow exit", rc)
    try:
        j = json.loads(text(out))
        nodes = json_nodes(j)
        check(nodes["loop"].get("cycle") is True, "cli: follow loop cycle flag", nodes.get("loop"))
        check(nodes["link_dir"].get("cycle") is True, "cli: follow link_dir cycle flag", nodes.get("link_dir"))
        check(nodes["extlink"].get("followed") is True and "ext/extfile.txt" in nodes or
              any(k.endswith("extfile.txt") for k in nodes), "cli: follow external expansion", list(nodes)[:20])
        check(nodes["dangling"].get("error") is True, "cli: follow dangling error flag")
        check(nodes["link_file"].get("kind") == "file", "cli: follow file link kind")
        check(len(j["errors"]) == 1 and "dangling" in j["errors"][0]["path"], "cli: follow error list", j["errors"])
    except Exception as e:
        check(False, "cli: follow json parse", repr(e) + text(out)[:200])


def test_cli_queries(exe, root):
    rc, out, err = run(exe, ["ftree", "stat", root])
    t = text(out)
    check(rc == 0, "ftree: stat rc", rc)
    kv = dict(line.split("=", 1) for line in t.splitlines() if "=" in line)
    check(kv.get("entries") == "18" and kv.get("files") == "8" and kv.get("directories") == "5" and
          kv.get("symlinks") == "5", "ftree: stat counts", kv)
    check(kv.get("bytes") == "125" and kv.get("max_depth") == "3" and kv.get("errors") == "0",
          "ftree: stat bytes/depth/errors", kv)
    rc, out, err = run(exe, ["ftree", "stat", root, "--json"])
    try:
        j = json.loads(text(out))
        check(rc == 0 and j["entries"] == 18 and j["errors"] == 0 and len(j["hash"]) == 16,
              "ftree: stat json", j)
    except Exception as e:
        check(False, "ftree: stat json parse", repr(e))

    rc, out, err = run(exe, ["ftree", "find", root, "*.txt"])
    got = text(out).strip().splitlines()
    expected = sorted(os.path.join(root, rel) for rel in ref_scan(root) if fnmatch.fnmatchcase(os.path.basename(rel), "*.txt"))
    check(rc == 0 and got == expected, "ftree: find *.txt", (got, expected))
    rc, out, err = run(exe, ["ftree", "find", root, "*.TXT", "--ignore-case"])
    check(text(out).strip().splitlines() == expected, "ftree: find ignore-case", text(out))
    rc, out, err = run(exe, ["ftree", "find", root, "*", "--type", "l"])
    got = text(out).strip().splitlines()
    check(len(got) == 5, "ftree: find type link count=5", got)
    rc, out, err = run(exe, ["ftree", "find", root, "*", "--type", "f", "--min-size", "100"])
    check(text(out).strip().splitlines() == [os.path.join(root, "dir1", "f1.bin")], "ftree: find min-size", text(out))
    rc, out, err = run(exe, ["ftree", "find", root, "*.txt", "--json"])
    try:
        j = json.loads(text(out))
        check(rc == 0 and j["count"] == 3 and len(j["matches"]) == 3, "ftree: find json", j)
    except Exception as e:
        check(False, "ftree: find json parse", repr(e))
    rc, out, err = run(exe, ["ftree", "find", root, "*", "--type", "bogus"])
    check(rc != 0, "ftree: find bad type", rc)

    rc, out, err = run(exe, ["ftree", "lca", root, "dir1/sub/deep.txt", "dir1/f1.bin"])
    kv = dict(line.split("=", 1) for line in text(out).splitlines() if "=" in line)
    check(rc == 0 and kv.get("lca") == "dir1" and kv.get("distance") == "3" and kv.get("depth_a") == "3" and
          kv.get("depth_b") == "2", "ftree: lca", kv)
    rc, out, err = run(exe, ["ftree", "lca", root, "dir1/sub/deep.txt", "dir1/f1.bin", "--json"])
    try:
        j = json.loads(text(out))
        check(rc == 0 and j["lca"] == "dir1" and j["distance"] == 3, "ftree: lca json", j)
    except Exception as e:
        check(False, "ftree: lca json parse", repr(e))
    rc, out, err = run(exe, ["ftree", "lca", root, "missing", "a.txt"])
    check(rc != 0 and "path not found" in text(err), "ftree: lca missing", (rc, text(err)))

    rc, out, err = run(exe, ["ftree", "hash", root])
    h1 = text(out).strip()
    check(rc == 0 and h1.startswith("hash=") and len(h1) == 21, "ftree: hash format", h1)
    rc, out, err = run(exe, ["ftree", "hash", root, "--json"])
    try:
        j = json.loads(text(out))
        check(rc == 0 and j["hash"] == h1[5:], "ftree: hash json", j)
    except Exception as e:
        check(False, "ftree: hash json parse", repr(e))
    # hash changes when content size/mtime changes
    write_file(os.path.join(root, "a.txt"), b"alpha\nchanged\n")
    rc, out, err = run(exe, ["ftree", "hash", root])
    check(rc == 0 and text(out).strip() != h1, "ftree: hash sensitive", text(out))
    write_file(os.path.join(root, "a.txt"), b"alpha\n")

    rc, out, err = run(exe, ["ftree", "check", root])
    check(rc == 0 and "tree_check=ok" in text(out), "ftree: check ok", text(out) + text(err))
    rc, out, err = run(exe, ["ftree", "check", root, "--live"])
    check(rc == 0 and "tree_check=ok" in text(out), "ftree: check live ok", text(out) + text(err))
    rc, out, err = run(exe, ["ftree", "check", root, "--json"])
    try:
        j = json.loads(text(out))
        check(rc == 0 and j["ok"] is True and j["issues"] == [], "ftree: check json", j)
    except Exception as e:
        check(False, "ftree: check json parse", repr(e))


def test_cli_errors(exe, base):
    rc, out, err = run(exe, ["tree", os.path.join(base, "missing")])
    check(rc != 0 and "Error:" in text(err), "err: missing root", (rc, text(err)))
    emptycwd = os.path.join(base, "emptycwd")
    os.makedirs(emptycwd, exist_ok=True)
    rc, out, err = run(exe, ["tree"], cwd=emptycwd)
    check(rc == 0 and text(out).strip() == ".", "err: tree default .", (rc, text(out)))
    rc, out, err = run(exe, ["ftree"])
    check(rc != 0, "err: ftree no command", rc)
    rc, out, err = run(exe, ["ftree", "bogus", base])
    check(rc != 0 and "unknown ftree command" in text(err), "err: ftree bad command", (rc, text(err)))
    rc, out, err = run(exe, ["ftree", "stat"])
    check(rc != 0, "err: ftree stat no dir", rc)
    rc, out, err = run(exe, ["ftree", "stat", base, "--depth", "x"])
    check(rc != 0 and "invalid --depth" in text(err), "err: ftree bad depth", (rc, text(err)))
    rc, out, err = run(exe, ["ftree", "stat", base, "--attrs"])
    check(rc != 0 and "not supported" in text(err), "err: stat rejects attrs", (rc, text(err)))

    # file root
    f = os.path.join(base, "single.txt")
    write_file(f, b"only")
    rc, out, err = run(exe, ["tree", f])
    check(rc == 0 and text(out).strip() == f, "err: file root tree", text(out))
    rc, out, err = run(exe, ["ftree", "stat", f])
    check(rc == 0 and "files=1" in text(out) and "entries=1" in text(out), "err: file root stat", text(out))
    rc, out, err = run(exe, ["ftree", "remove", f, "x"])
    check(rc != 0, "err: op on file root", rc)

    # empty dir
    e = os.path.join(base, "emptyroot")
    os.makedirs(e, exist_ok=True)
    rc, out, err = run(exe, ["ftree", "stat", e])
    check(rc == 0 and "entries=1" in text(out), "err: empty root stat", text(out))

    # unreadable root dir (non-root only)
    if os.geteuid() != 0:
        deny = os.path.join(base, "denyroot")
        os.makedirs(deny, exist_ok=True)
        os.chmod(deny, 0)
        try:
            rc, out, err = run(exe, ["tree", deny])
            check(rc != 0 and "Error:" in text(err), "err: unreadable root tree fails", (rc, text(out), text(err)[:120]))
            rc, out, err = run(exe, ["ftree", "stat", deny])
            check(rc != 0, "err: unreadable root stat fails", (rc, text(out), text(err)[:120]))
        finally:
            os.chmod(deny, 0o755)
            os.rmdir(deny)

    # unreadable directory (non-root only)
    if os.geteuid() != 0:
        ro = os.path.join(base, "ro")
        inner = os.path.join(ro, "inner")
        os.makedirs(os.path.join(inner, "sub"), exist_ok=True)
        write_file(os.path.join(inner, "x"), b"x")
        os.chmod(inner, 0)
        try:
            rc, out, err = run(exe, ["ftree", "stat", ro])
            check(rc == 0 and "errors=1" in text(out), "err: unreadable dir stat error count", text(out))
            rc, out, err = run(exe, ["ftree", "check", ro])
            check(rc != 0 and "tree_check=fail" in text(out), "err: check fails on build error", text(out))
            rc, out, err = run(exe, ["tree", ro, "--json"])
            j = json.loads(text(out))
            check(len(j["errors"]) == 1 and "inner" in j["errors"][0]["path"], "err: unreadable json error", j["errors"])
        finally:
            os.chmod(inner, 0o755)


def test_cli_operations(exe, base):
    d = os.path.join(base, "ops")
    os.makedirs(d)
    write_file(os.path.join(d, "a.txt"), b"a")
    outside = os.path.join(base, "outside")
    os.makedirs(outside, exist_ok=True)
    write_file(os.path.join(outside, "keep.txt"), b"keep")
    os.symlink(outside, os.path.join(d, "escape"))

    rc, out, err = run(exe, ["ftree", "mkdir", d, "new1"])
    check(rc == 0 and os.path.isdir(os.path.join(d, "new1")), "op: mkdir", (rc, text(err)))
    rc, out, err = run(exe, ["ftree", "mkdir", d, "new1"])
    check(rc != 0, "op: mkdir existing fails", rc)
    rc, out, err = run(exe, ["ftree", "mkdir", d, "new1/deep/er", "--parents"])
    check(rc == 0 and os.path.isdir(os.path.join(d, "new1", "deep", "er")), "op: mkdir -p", (rc, text(err)))
    rc, out, err = run(exe, ["ftree", "mkdir", d, "../escape2"])
    check(rc != 0 and not os.path.exists(os.path.join(base, "escape2")), "op: mkdir traversal rejected", (rc, text(err)))
    rc, out, err = run(exe, ["ftree", "mkdir", d, "escape/x"])
    check(rc != 0 and not os.path.exists(os.path.join(outside, "x")), "op: mkdir via symlink rejected", (rc, text(err)))

    rc, out, err = run(exe, ["ftree", "touch", d, "new1/f.txt"])
    check(rc == 0 and os.path.isfile(os.path.join(d, "new1", "f.txt")), "op: touch", (rc, text(err)))
    rc, out, err = run(exe, ["ftree", "touch", d, "escape"])
    check(rc != 0 and not os.path.exists(os.path.join(outside, "x")), "op: touch symlink rejected", (rc, text(err)))
    rc, out, err = run(exe, ["ftree", "chmod", d, "new1/f.txt", "0600"])
    check(rc == 0 and statmod.S_IMODE(os.lstat(os.path.join(d, "new1", "f.txt")).st_mode) == 0o600,
          "op: chmod", (rc, text(err)))
    rc, out, err = run(exe, ["ftree", "chmod", d, "new1/f.txt", "010000"])
    check(rc != 0, "op: chmod bad mode", rc)
    rc, out, err = run(exe, ["ftree", "times", d, "new1/f.txt", "1000000000"])
    check(rc == 0 and int(os.lstat(os.path.join(d, "new1", "f.txt")).st_mtime) == 1000000000,
          "op: times", (rc, text(err)))
    rc, out, err = run(exe, ["ftree", "times", d, "new1/f.txt", "253402300800"])
    check(rc != 0, "op: times out of range", rc)
    rc, out, err = run(exe, ["ftree", "rename", d, "new1/f.txt", "new1/g.txt"])
    check(rc == 0 and os.path.isfile(os.path.join(d, "new1", "g.txt")) and
          not os.path.exists(os.path.join(d, "new1", "f.txt")), "op: rename", (rc, text(err)))
    rc, out, err = run(exe, ["ftree", "rename", d, "new1/g.txt", "a.txt"])
    check(rc != 0 and os.path.isfile(os.path.join(d, "a.txt")), "op: rename onto existing rejected", (rc, text(err)))
    rc, out, err = run(exe, ["ftree", "remove", d, "new1", "--recursive"])
    check(rc == 0 and not os.path.exists(os.path.join(d, "new1")), "op: remove recursive", (rc, text(err)))
    rc, out, err = run(exe, ["ftree", "remove", d, "escape"])
    check(rc == 0 and not os.path.lexists(os.path.join(d, "escape")) and
          os.path.isfile(os.path.join(outside, "keep.txt")), "op: remove symlink preserves target", (rc, text(err)))
    rc, out, err = run(exe, ["ftree", "remove", d, "."])
    check(rc != 0 and os.path.isdir(d), "op: remove root rejected", (rc, text(err)))
    rc, out, err = run(exe, ["ftree", "remove", d, "a.txt"])
    check(rc == 0 and not os.path.exists(os.path.join(d, "a.txt")), "op: remove file", (rc, text(err)))
    rc, out, err = run(exe, ["ftree", "remove", d, "missing"])
    check(rc != 0, "op: remove missing", rc)

    # recursive removal of a directory containing a symlink to outside must not follow it
    os.makedirs(os.path.join(d, "container"))
    os.symlink(outside, os.path.join(d, "container", "escape"))
    rc, out, err = run(exe, ["ftree", "remove", d, "container", "--recursive"])
    check(rc == 0 and not os.path.exists(os.path.join(d, "container")) and
          os.path.isfile(os.path.join(outside, "keep.txt")), "op: recursive remove symlink safe", (rc, text(err)))


def test_cli_round2(exe, base, root):
    # snapshot hash is independent of how the same directory path is spelled
    rc1, o1, _ = run(exe, ["ftree", "hash", root])
    rc2, o2, _ = run(exe, ["ftree", "hash", root + "/"])
    rc3, o3, _ = run(exe, ["ftree", "hash", root + "/."])
    rc4, o4, _ = run(exe, ["ftree", "hash", "."], cwd=root)
    check(rc1 == rc2 == rc3 == rc4 == 0 and o1 == o2 == o3 == o4, "r2: hash path independent",
          (o1, o2, o3, o4))

    # -- option terminator: names starting with '-'
    dashdir = os.path.join(base, "-dashdir")
    os.makedirs(dashdir, exist_ok=True)
    write_file(os.path.join(dashdir, "-file"), b"d")
    rc, out, err = run(exe, ["tree", "--", "-dashdir"], cwd=base)
    check(rc == 1 and text(out).splitlines() == ["-dashdir", "  -file"], "r2: -- dir tree", (rc, text(out), text(err)))
    rc, out, err = run(exe, ["ftree", "find", ".", "--", "-file"], cwd=dashdir)
    check(rc == 0 and text(out).strip() == "./-file", "r2: -- find pattern", (rc, text(out), text(err)))

    # --limit boundary values
    for lim, expect_entries, trunc in ((1, 1, True), (2, 2, True), (18, 18, False), (17, 17, True)):
        rc, out, err = run(exe, ["tree", root, "--limit", str(lim), "--json"])
        try:
            j = json.loads(text(out))
            check(rc == expect_entries - 1 and j["stats"]["entries"] == expect_entries and
                  j["stats"]["truncated"] is trunc, "r2: limit %d" % lim,
                  (rc, j["stats"]["entries"], j["stats"]["truncated"]))
        except Exception as e:
            check(False, "r2: limit %d json" % lim, repr(e) + text(out)[:200])
    rc, out, err = run(exe, ["ftree", "check", root, "--limit", "5"])
    check(rc != 0 and "tree_check=fail" in text(out), "r2: check truncated fails", (rc, text(out), text(err)))

    # --sort mtime: newest first
    mdir = os.path.join(base, "mtimes")
    os.makedirs(mdir, exist_ok=True)
    for name, t in (("old", 1000000000), ("mid", 1000000100), ("new", 1000000200)):
        p = os.path.join(mdir, name)
        write_file(p, name.encode())
        os.utime(p, (t, t))
    rc, out, err = run(exe, ["tree", mdir, "--sort", "mtime", "--json"])
    j = json.loads(text(out))
    names = [c["name"] for c in j["tree"]["children"]]
    check(rc == 3 and names == ["new", "mid", "old"], "r2: sort mtime desc", (rc, names))

    # symlink roots (relative to base)
    os.symlink("root", os.path.join(base, "linkroot"))
    os.symlink("nowhere", os.path.join(base, "dangroot"))
    rc, out, err = run(exe, ["tree", os.path.join(base, "linkroot")])
    check(rc == 0 and text(out).strip() == os.path.join(base, "linkroot"), "r2: link root no-follow", (rc, text(out), text(err)))
    rc, out, err = run(exe, ["tree", os.path.join(base, "linkroot"), "--follow"])
    check(rc == 18 and "  a.txt" in text(out), "r2: link root follow", (rc, len(text(out).splitlines())))
    rc, out, err = run(exe, ["tree", os.path.join(base, "dangroot"), "--follow"])
    check(rc != 0 and "Error:" in text(err), "r2: dangling link root follow fails", (rc, text(out), text(err)))
    rc, out, err = run(exe, ["tree", os.path.join(base, "dangroot")])
    check(rc == 0 and text(out).strip() == os.path.join(base, "dangroot"), "r2: dangling link root no-follow", (rc, text(out)))
    clean = os.path.join(base, "cleanroot")
    os.makedirs(clean, exist_ok=True)
    write_file(os.path.join(clean, "clean.txt"), b"c")
    os.symlink("cleanroot", os.path.join(base, "linkroot2"))
    rc, out, err = run(exe, ["ftree", "check", os.path.join(base, "linkroot2"), "--follow"])
    check(rc == 0 and "tree_check=ok" in text(out), "r2: check follow link root", (rc, text(out), text(err)))
    rc, out, err = run(exe, ["ftree", "stat", root, "--follow"])
    kv = dict(line.split("=", 1) for line in text(out).splitlines() if "=" in line)
    check(rc == 0 and kv.get("errors") == "1", "r2: stat follow dangling error count", kv)

    # absolute path lookup in lca
    rc, out, err = run(exe, ["ftree", "lca", root, os.path.join(root, "dir1", "sub", "deep.txt"),
                             os.path.join(root, "dir1", "f1.bin")])
    kv = dict(line.split("=", 1) for line in text(out).splitlines() if "=" in line)
    check(rc == 0 and kv.get("lca") == "dir1" and kv.get("distance") == "3", "r2: lca absolute paths", kv)

    # help output
    rc, out, err = run(exe, ["ftree", "--help"])
    check(rc == 0 and "file ftree" in text(out) and "mkdir" in text(out), "r2: ftree help", (rc, text(out)[:80]))
    rc, out, err = run(exe, ["tree", "--help"])
    check(rc == 0 and "tree <DirName>" in text(out), "r2: tree help", (rc, text(out)[:80]))

    # read-only file touch/chmod fallback and read-only dir failure (non-root)
    if os.geteuid() != 0:
        rof = os.path.join(root, "ro.txt")
        write_file(rof, b"r")
        os.chmod(rof, 0)
        rc, out, err = run(exe, ["ftree", "touch", root, "ro.txt"])
        check(rc == 0, "r2: touch read-only file", (rc, text(err)))
        rc, out, err = run(exe, ["ftree", "chmod", root, "ro.txt", "0644"])
        check(rc == 0 and statmod.S_IMODE(os.lstat(rof).st_mode) == 0o644, "r2: chmod from 0000", (rc, text(err)))
        os.unlink(rof)
        ro_dir = os.path.join(root, "rodir")
        os.makedirs(ro_dir)
        os.chmod(ro_dir, 0o555)
        rc, out, err = run(exe, ["ftree", "mkdir", root, "rodir/x"])
        check(rc != 0 and not os.path.exists(os.path.join(ro_dir, "x")), "r2: mkdir in read-only dir", (rc, text(err)))
        os.chmod(ro_dir, 0o755)
        os.rmdir(ro_dir)

    # sparse >4GiB file: 64-bit size in stat/JSON
    sdir = os.path.join(base, "sparse")
    os.makedirs(sdir)
    sp = os.path.join(sdir, "big.bin")
    write_file(sp, b"data")
    try:
        with open(sp, "r+b") as f:
            f.truncate((5 * 1024 * 1024 * 1024) + 7)
        rc, out, err = run(exe, ["tree", sdir, "--json"])
        j = json.loads(text(out))
        node = json_nodes(j)["big.bin"]
        check(rc == 1 and node["size"] == (5 * 1024 * 1024 * 1024) + 7 and
              j["stats"]["bytes"] == node["size"], "r2: sparse 64-bit size", (rc, node["size"], j["stats"]["bytes"]))
    except OSError as e:
        print("skip sparse 64-bit test: %s" % e)
    finally:
        try:
            os.unlink(sp)
        except OSError:
            pass


def test_cli_round3(exe, base, root):
    # options before root; default root with --json in an empty cwd
    rc, out, err = run(exe, ["tree", "--depth", "1", root])
    check(rc == 12 and "  dir1/" in text(out) and "    f1.bin" not in text(out), "r3: options before root", (rc, text(out)[:80]))
    empty = os.path.join(base, "jsonempty")
    os.makedirs(empty, exist_ok=True)
    rc, out, err = run(exe, ["tree", "--json"], cwd=empty)
    try:
        j = json.loads(text(out))
        check(rc == 0 and j["root"] == "." and j["stats"]["entries"] == 1 and j["tree"]["name"] == ".",
              "r3: tree --json default root", (rc, j.get("root"), j["tree"].get("name")))
    except Exception as e:
        check(False, "r3: tree --json default root parse", repr(e) + text(out)[:200])

    # silent suppresses build diagnostics for tree with a limit
    rc, out, err = run(exe, ["tree", root, "silent", "--limit", "1"])
    check(rc == 0 and text(out).strip() == root and text(err) == "", "r3: tree silent limit", (rc, text(out), text(err)))
    rc, out, err = run(exe, ["ftree", "stat", os.path.join(base, "missing"), "silent"])
    check(rc != 0 and text(err) == "", "r3: ftree silent error", (rc, text(out), text(err)))

    # find type aliases and empty pattern
    for typ, count in (("file", 8), ("f", 8), ("directory", 4), ("d", 4), ("symlink", 5), ("l", 5)):
        rc, out, err = run(exe, ["ftree", "find", root, "*", "--type", typ])
        check(rc == 0 and len(text(out).strip().splitlines()) == count,
              "r3: find --type %s count=%d" % (typ, count), (rc, len(text(out).strip().splitlines())))
    rc, out, err = run(exe, ["ftree", "find", root, ""])
    check(rc == 0 and len(text(out).strip().splitlines()) == 17, "r3: find empty pattern all",
          (rc, len(text(out).strip().splitlines())))
    rc, out, err = run(exe, ["ftree", "find", root, "*", "--min-size", "-1"])
    check(rc != 0 and "invalid --min-size" in text(err), "r3: find negative size rejected", (rc, text(err)))
    rc, out, err = run(exe, ["ftree", "find", root, "*", "--max-size", "-1"])
    check(rc != 0 and "invalid --max-size" in text(err), "r3: find negative max size rejected", (rc, text(err)))

    # lca of a node with itself
    rc, out, err = run(exe, ["ftree", "lca", root, "dir1", "dir1"])
    kv = dict(line.split("=", 1) for line in text(out).splitlines() if "=" in line)
    check(rc == 0 and kv.get("lca") == "dir1" and kv.get("distance") == "0" and kv.get("depth_a") == "1",
          "r3: lca self", kv)
    rc, out, err = run(exe, ["ftree", "lca", root, "a.txt", "link_file"])
    kv = dict(line.split("=", 1) for line in text(out).splitlines() if "=" in line)
    check(rc == 0 and kv.get("lca") == "." and kv.get("distance") == "2", "r3: lca root distance", kv)

    # option validation / argument counts / unsupported combos
    cases = [
        (["ftree", "mkdir", root, "x", "--recursive"], "not supported"),
        (["ftree", "remove", root, "x", "--parents"], "not supported"),
        (["ftree", "chmod", root, "a.txt", " 0644"], "octal"),
        (["ftree", "chmod", root, "a.txt", "0899"], "octal"),
        (["ftree", "times", root, "a.txt", "+1"], "out of range"),
        (["ftree", "stat", root, "extra"], "exactly one"),
        (["ftree", "lca", root, "a.txt"], "requires"),
        (["tree", root, "extra"], "at most one"),
    ]
    for args, needle in cases:
        rc, out, err = run(exe, args)
        check(rc != 0 and needle in text(err), "r3: reject %s" % " ".join(args[1:3]), (rc, text(err)[:160]))

    # recursive removal of a symlink to a directory through the CLI
    tdir = os.path.join(base, "symtarget")
    os.makedirs(tdir, exist_ok=True)
    write_file(os.path.join(tdir, "keep.txt"), b"k")
    cdir = os.path.join(base, "symcli")
    os.makedirs(cdir, exist_ok=True)
    os.symlink(tdir, os.path.join(cdir, "linkdir"))
    write_file(os.path.join(cdir, "f.txt"), b"f")
    rc, out, err = run(exe, ["ftree", "remove", cdir, "linkdir", "--recursive"])
    check(rc == 0 and not os.path.lexists(os.path.join(cdir, "linkdir")) and
          os.path.isfile(os.path.join(tdir, "keep.txt")), "r3: cli recursive symlink dir", (rc, text(err)))

    # read-only directory recursive removal failure keeps tree consistent (non-root)
    if os.geteuid() != 0:
        lod = os.path.join(cdir, "locked")
        os.makedirs(lod)
        write_file(os.path.join(lod, "child"), b"c")
        os.chmod(lod, 0o555)
        try:
            rc, out, err = run(exe, ["ftree", "remove", cdir, "locked", "--recursive"])
            check(rc != 0 and "Error:" in text(err) and os.path.exists(os.path.join(lod, "child")),
                  "r3: cli remove locked fails", (rc, text(out)[:80], text(err)[:120]))
            rc, out, err = run(exe, ["ftree", "check", cdir])
            check(rc == 0 and "tree_check=ok" in text(out), "r3: cli tree consistent after failed remove", (rc, text(out)))
        finally:
            os.chmod(lod, 0o755)
        rc, out, err = run(exe, ["ftree", "remove", cdir, "locked", "--recursive"])
        check(rc == 0 and not os.path.exists(lod), "r3: cli remove locked retry", (rc, text(err)))


def test_differential(exe, base, seed=12345, count=6):
    rng = random.Random(seed)
    for idx in range(count):
        troot = os.path.join(base, "rand%d" % idx)
        os.makedirs(troot)
        names_pool = ["a", "b", "c.txt", "d.log", "e f", ".dot", "Z", "x-y", "n.txt", "sub dir"]
        # create random tree
        dirs = [troot]
        for _ in range(rng.randint(4, 10)):
            parent = rng.choice(dirs)
            name = "d%d" % rng.randint(0, 5) + rng.choice(["", "_x", " 1"])
            p = os.path.join(parent, name)
            if not os.path.exists(p):
                os.makedirs(p)
                dirs.append(p)
        for _ in range(rng.randint(6, 14)):
            parent = rng.choice(dirs)
            name = "%s%d%s" % (rng.choice(names_pool), rng.randint(0, 4), rng.choice(["", ".dat", ""]))
            p = os.path.join(parent, name)
            if os.path.exists(p):
                continue
            write_file(p, bytes([rng.randint(0, 255) for _ in range(rng.randint(0, 40))]))
            if rng.random() < 0.25:
                try:
                    os.symlink(rng.choice(["a", "missing", "../x"]), os.path.join(parent, "l%d_%d" % (idx, rng.randint(0, 3))))
                except FileExistsError:
                    pass
        # occasional symlink cycle dirs
        if rng.random() < 0.5:
            try:
                os.symlink(".", os.path.join(troot, "self_link"))
            except FileExistsError:
                pass
        ref = ref_scan(troot)
        rc, out, err = run(exe, ["tree", troot, "--json"])
        try:
            j = json.loads(text(out))
        except Exception as e:
            check(False, "diff: json parse %d" % idx, repr(e) + text(out)[:200])
            continue
        nodes = json_nodes(j)
        ok = (rc == len(ref) - 1 and len(nodes) == len(ref) and
              [c["relative_path"] for c in nodes["."]["children"]] ==
              sorted(c["relative_path"] for c in nodes["."]["children"]))
        check(ok, "diff: random tree %d shape" % idx, (rc, len(nodes), len(ref)))
        bad = []
        for rel, ri in ref.items():
            nj = nodes.get(rel)
            if nj is None:
                bad.append((rel, "missing"))
                continue
            got = (nj["kind"], nj["size"], nj["mode"], nj["mtime"], nj["mtime_nsec"], nj["link_target"])
            exp = (ri["kind"], ri["size"], ri["mode"], ri["mtime"], ri["mtime_nsec"], ri["target"])
            if got != exp:
                bad.append((rel, got, exp))
            if rel != "." and nj["name"] != ri["name"]:
                bad.append((rel, "name", nj["name"], ri["name"]))
        check(not bad, "diff: random tree %d attrs" % idx, bad[:4])
        # find pattern against reference
        pats = ["*.txt", "d*", "*_x", "?a"]
        for pat in pats:
            rc, out, err = run(exe, ["ftree", "find", troot, pat])
            got = sorted(text(out).strip().splitlines()) if rc == 0 else []
            exp = sorted(os.path.join(troot, rel) for rel in ref if rel != "." and
                         fnmatch.fnmatchcase(os.path.basename(rel), pat))
            check(got == exp, "diff: find %s %d" % (pat, idx), (len(got), len(exp)))
        # stat bytes/max depth against reference
        total = sum(v["size"] for v in ref.values() if v["kind"] == "file")
        maxd = max((0 if rel == "." else rel.count("/") + 1) for rel in ref)
        rc, out, err = run(exe, ["ftree", "stat", troot])
        kv = dict(line.split("=", 1) for line in text(out).splitlines() if "=" in line)
        check(kv.get("entries") == str(len(ref)) and kv.get("bytes") == str(total) and
              kv.get("max_depth") == str(maxd), "diff: stat %d" % idx, (kv, len(ref), total, maxd))
        # determinism
        rc2, out2, _ = run(exe, ["ftree", "hash", troot])
        rc3, out3, _ = run(exe, ["ftree", "hash", troot])
        check(out2 == out3 and rc2 == 0, "diff: hash deterministic %d" % idx)


def test_names_and_json(exe, base):
    root = os.path.join(base, "names")
    os.makedirs(root)
    special = ["quote\"file", "back\\slash", "tab\tname", "newline\nname", "unicode-\u4e2d\u6587.txt", "dot.dot"]
    for n in special:
        write_file(os.path.join(root, n), n.encode("utf-8"))
    if os.name == "posix":
        bad = os.path.join(root.encode(), b"bad\xffname")
        with open(bad, "wb") as f:
            f.write(b"x")
        os.symlink("quote\"file", os.path.join(root, "link q"))
    rc, out, err = run(exe, ["tree", root, "--json"])
    try:
        j = json.loads(text(out))
        nodes = json_nodes(j)
        check("." in nodes and len(nodes) == 9, "names: json exact parse", (rc, len(nodes)))
        for n in special:
            rel = n
            check(rel in nodes and nodes[rel]["size"] == len(n.encode("utf-8")), "names: node %r" % n, list(nodes))
        if os.name == "posix":
            joined = "".join(sorted(nodes.keys()))
            check("bad" in joined and "name" in joined, "names: non-utf8 escaped in json", list(nodes)[-3:])
    except Exception as e:
        check(False, "names: json parse", repr(e) + text(out)[:300])
    rc, out, err = run(exe, ["tree", root, "--attrs"])
    check(rc >= 0 and "quote" in text(out).replace("\\", ""), "names: attrs output raw", rc)


def test_deep(exe, base):
    # wide directory: limit boundary must never exceed max_entries
    wide = os.path.join(base, "wide")
    os.makedirs(wide)
    for i in range(300):
        write_file(os.path.join(wide, "w%03d" % i), b"w")
    rc, out, err = run(exe, ["tree", wide, "--limit", "50", "--json"])
    try:
        j = json.loads(text(out))
        check(rc == 49 and j["stats"]["entries"] == 50 and j["stats"]["truncated"] is True,
              "wide: limit 50 entries=50 truncated", (rc, j["stats"]["entries"], j["stats"]["truncated"]))
    except Exception as e:
        check(False, "wide: limit json parse", repr(e))
    rc, out, err = run(exe, ["ftree", "check", wide, "--limit", "50"])
    check(rc != 0 and "tree_check=fail" in text(out), "wide: check truncated fails", (rc, text(out)[:80]))

    root = os.path.join(base, "deep")
    os.makedirs(root)
    p = root
    # 250 levels keeps path length manageable and tests iterative traversal
    for i in range(250):
        p = os.path.join(p, "d")
        os.makedirs(p)
    write_file(os.path.join(p, "leaf"), b"leaf")
    rc, out, err = run(exe, ["ftree", "stat", root])
    kv = dict(line.split("=", 1) for line in text(out).splitlines() if "=" in line)
    check(rc == 0 and kv.get("max_depth") == "251" and kv.get("entries") == "252", "deep: stat", kv)
    rc, out, err = run(exe, ["ftree", "check", root])
    check(rc == 0 and "tree_check=ok" in text(out), "deep: check", (rc, text(out)[:200], text(err)[:200]))
    rc, out, err = run(exe, ["tree", root, "--depth", "10", "--json"])
    try:
        j = json.loads(text(out))
        check(rc == 10 and j["stats"]["entries"] == 11 and j["stats"]["max_depth"] == 10 and
              j["stats"]["truncated"] is False, "deep: depth 10 limit",
              (rc, j["stats"]["entries"], j["stats"]["max_depth"], j["stats"]["truncated"]))
    except Exception as e:
        check(False, "deep: depth json parse", repr(e))
    rc, out, err = run(exe, ["ftree", "check", root, "--depth", "10"])
    check(rc == 0 and "tree_check=ok" in text(out), "deep: check limited depth", (rc, text(out)[:100]))
    rc, out, err = run(exe, ["tree", root])
    check(rc == 251 and text(out).count("\n") == 252, "deep: tree", (rc, len(text(out).splitlines())))
    rc, out, err = run(exe, ["ftree", "remove", root, "d", "--recursive"])
    check(rc == 0 and not os.path.exists(os.path.join(root, "d")), "deep: recursive remove 250 levels", (rc, text(err)[:200]))
    rc, out, err = run(exe, ["ftree", "stat", root])
    check(rc == 0 and "entries=1" in text(out), "deep: root empty after remove", text(out))

    # descriptor exhaustion during fd-safe recursive removal is reported, not fatal
    if os.name == "posix":
        import resource
        fdroot = os.path.join(base, "fddeep")
        os.makedirs(fdroot)
        p = fdroot
        for _ in range(80):
            p = os.path.join(p, "d")
            os.makedirs(p)
        write_file(os.path.join(p, "leaf"), b"l")

        def _limit():
            resource.setrlimit(resource.RLIMIT_NOFILE, (48, 48))
        try:
            r = subprocess.run([exe, "ftree", "remove", fdroot, "d", "--recursive"],
                               stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=30, preexec_fn=_limit)
            check(r.returncode != 0 and b"Error:" in r.stderr and
                  b"AddressSanitizer" not in r.stderr and b"Segmentation" not in r.stderr,
                  "deep: fd exhaustion reported", (r.returncode, r.stderr[:160]))
            check(os.path.isdir(os.path.join(fdroot, "d")), "deep: fd exhaustion leaves partial tree safely")
        finally:
            shutil.rmtree(fdroot, ignore_errors=True)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--exe", default="/tmp/iwant_file_tree_validation/file_tree_test")
    ap.add_argument("--skip-build", action="store_true")
    ap.add_argument("--asan", action="store_true")
    ap.add_argument("--debug", action="store_true")
    ap.add_argument("--quick", action="store_true")
    ap.add_argument("--compiler", default="")
    args = ap.parse_args()
    exe = os.path.abspath(args.exe)
    os.makedirs(os.path.dirname(exe), exist_ok=True)
    if not args.skip_build:
        cxx = args.compiler or compiler()
        if not cxx:
            print("file tree validation: no C++ compiler")
            return 2
        if not build(exe, cxx, args.asan, args.debug):
            return 2
    if not os.path.isfile(exe):
        print("missing exe: " + exe)
        return 2
    with tempfile.TemporaryDirectory(prefix="iwant_file_tree_") as base:
        test_api(exe, base)
        root = make_rich_fixture(base)
        test_cli_basic(exe, root)
        test_cli_follow(exe, base, root)
        test_cli_queries(exe, root)
        test_cli_errors(exe, base)
        test_cli_operations(exe, base)
        test_cli_round2(exe, base, root)
        test_cli_round3(exe, base, root)
        test_names_and_json(exe, base)
        test_deep(exe, base)
        if not args.quick:
            test_differential(exe, base, seed=20261230, count=6)
    print("TREE_FILE_CHECK pass=%d fail=%d" % (PASS, FAIL))
    if FAIL:
        for f in FAILURES[:20]:
            print("  - " + f)
        return 1
    print("file tree validation: PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
