#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""File-tree benchmark gate (Linux/POSIX).

Builds an -O2 harness (tree_main.cpp + src/file + src/tree) and measures:
  * CfileTree API: build / snapshot_hash / find / copy / check / render_tree / to_json / render_stats
  * CLI wall time: tree --json, tree --attrs, ftree stat, ftree hash, ftree check, ftree find
on a synthetic directory tree (default 20,000 files in 200 directories, plus a 500-level chain).

Usage:
  python3 ai/file-class/validation/file_tree_bench.py [--files 20000] [--dirs 200] \
      [--exe PATH] [--skip-build] [--quick] [--json-out FILE]
"""
import argparse
import json
import os
import shutil
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
sys.path.insert(0, HERE)
import file_tree_check as gate  # noqa: E402


def make_tree(base, files, dirs):
    root = os.path.join(base, "benchroot")
    os.makedirs(root)
    payload = b"x" * 128
    per_dir = max(1, (files + dirs - 1) // dirs)
    made = 0
    for d in range(dirs):
        dp = os.path.join(root, "d%04d" % d)
        os.makedirs(dp)
        for i in range(per_dir):
            if made >= files:
                break
            with open(os.path.join(dp, "f%05d.dat" % made), "wb") as f:
                f.write(payload)
            made += 1
        if made >= files:
            break
    return root, made


def make_deep(base, levels):
    root = os.path.join(base, "deeproot")
    os.makedirs(root)
    p = root
    for _ in range(levels):
        p = os.path.join(p, "d")
        os.makedirs(p)
    with open(os.path.join(p, "leaf.txt"), "wb") as f:
        f.write(b"leaf")
    return root


def run_timed(exe, args, cwd=None, reps=3, check_rc=True):
    best = None
    out_len = 0
    last_rc = 0
    for _ in range(reps):
        t0 = time.perf_counter()
        r = subprocess.run([exe] + args, cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        dt = (time.perf_counter() - t0) * 1000.0
        if check_rc and r.returncode != 0:
            raise RuntimeError("command failed: %s rc=%d err=%s" % (args, r.returncode, r.stderr[:200]))
        if best is None or dt < best:
            best = dt
        out_len = len(r.stdout)
        last_rc = r.returncode
    return best, out_len, last_rc


def parse_bench(line):
    out = {}
    for tok in line.split()[2:]:
        if "=" in tok:
            k, v = tok.split("=", 1)
            try:
                out[k] = float(v) if "." in v else int(v)
            except ValueError:
                out[k] = v
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--exe", default="/tmp/iwant_file_tree_validation/file_tree_bench")
    ap.add_argument("--skip-build", action="store_true")
    ap.add_argument("--files", type=int, default=20000)
    ap.add_argument("--dirs", type=int, default=200)
    ap.add_argument("--deep", type=int, default=500)
    ap.add_argument("--reps", type=int, default=3)
    ap.add_argument("--quick", action="store_true")
    ap.add_argument("--json-out", default="")
    args = ap.parse_args()
    if args.quick:
        args.files = 2000
        args.dirs = 20
        args.deep = 120
        args.reps = 2
    exe = os.path.abspath(args.exe)
    os.makedirs(os.path.dirname(exe), exist_ok=True)
    cxx = os.environ.get("CXX") or gate.compiler()
    if not args.skip_build:
        if not cxx:
            print("file tree bench: no compiler")
            return 2
        if not gate.build(exe, cxx, opt_level="-O2"):
            return 2
    if not os.path.isfile(exe):
        print("missing exe: " + exe)
        return 2
    result = {}
    with tempfile.TemporaryDirectory(prefix="iwant_file_tree_bench_") as base:
        root, made = make_tree(base, args.files, args.dirs)
        r = subprocess.run([exe, "--api-bench", root, str(args.reps)], stdout=subprocess.PIPE,
                           stderr=subprocess.PIPE, text=True)
        if r.returncode != 0 or "BENCH api" not in r.stdout:
            print(r.stdout[-2000:] + r.stderr[-2000:])
            print("file tree bench: API bench failed")
            return 1
        api = parse_bench(r.stdout.strip().splitlines()[-1])
        result["api"] = api
        print("API  entries=%d build=%.1fms hash=%.1fms find=%.1fms copy=%.1fms check=%.1fms render=%.1fms json=%.1fms stats=%.1fms" % (
            api["entries"], api["build_ms"], api["hash_ms"], api["find_ms"], api["copy_ms"],
            api["check_ms"], api["render_ms"], api["json_ms"], api["stats_ms"]))

        cli = {}
        for name, argv in (
            ("tree_json", ["tree", root, "--json"]),
            ("tree_attrs", ["tree", root, "--attrs"]),
            ("ftree_stat", ["ftree", "stat", root]),
            ("ftree_hash", ["ftree", "hash", root]),
            ("ftree_check", ["ftree", "check", root]),
            ("ftree_find", ["ftree", "find", root, "*.dat"]),
            ("ftree_stat_json", ["ftree", "stat", root, "--json"]),
        ):
            allow_count = name.startswith("tree_")
            ms, out_len, rc = run_timed(exe, argv, reps=args.reps, check_rc=not allow_count)
            if allow_count and rc != ((made + args.dirs) % 256):
                # legacy tree exit = descendant count (8-bit wrapped)
                raise RuntimeError("tree exit count mismatch: %s rc=%d expected=%d" % (
                    name, rc, (made + args.dirs) % 256))
            cli[name] = {"ms": round(ms, 3), "bytes": out_len}
        result["cli"] = cli
        print("CLI  " + " ".join("%s=%.1fms" % (k, v["ms"]) for k, v in cli.items()))

        if args.deep > 0:
            droot = make_deep(base, args.deep)
            r = subprocess.run([exe, "--api-bench", droot, str(args.reps)], stdout=subprocess.PIPE,
                               stderr=subprocess.PIPE, text=True)
            if r.returncode != 0 or "BENCH api" not in r.stdout:
                print(r.stdout[-1000:] + r.stderr[-1000:])
                print("file tree bench: deep API bench failed")
                return 1
            deep = parse_bench(r.stdout.strip().splitlines()[-1])
            result["deep"] = deep
            print("DEEP levels=%d entries=%d build=%.1fms check=%.1fms hash=%.1fms render=%.1fms json=%.1fms" % (
                args.deep, deep["entries"], deep["build_ms"], deep["check_ms"], deep["hash_ms"],
                deep["render_ms"], deep["json_ms"]))
        result["files"] = made
        result["dirs"] = args.dirs
    if args.json_out:
        with open(args.json_out, "w", encoding="utf-8") as f:
            json.dump(result, f, indent=2)
    print("TREE_FILE_BENCH files=%d dirs=%d api_entries=%d deep=%d" % (
        made, args.dirs, result["api"]["entries"], args.deep))
    return 0


if __name__ == "__main__":
    sys.exit(main())
