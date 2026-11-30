#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""package_class_audit.py - scan src/*/ for class source conventions (C++ object thinking)."""
from __future__ import annotations

import argparse
import json
import re
import sys
from pathlib import Path

if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")

ROOT = Path(__file__).resolve().parents[3]
SRC = ROOT / "src"

RE_CLASS = re.compile(r"^\s*class\s+(C[A-Za-z0-9_]+)", re.M)
RE_GUARD = re.compile(r"^\s*#\s*ifndef\s+([A-Za-z0-9_]+)", re.M)
RE_TEST = re.compile(r"#define\s+[A-Z0-9_]+_TEST")
RE_IFDEF = re.compile(r"#ifdef\s+")
RE_SPACE_INDENT = re.compile(r"^    +\S")


def scan_package(pkg_dir: Path) -> dict:
    info = {
        "pkg": pkg_dir.name,
        "h": 0,
        "cpp": 0,
        "classes": 0,
        "guard_missing": 0,
        "test_missing": 0,
        "ifdef": 0,
        "space_indent": 0,
    }
    for path in sorted(pkg_dir.rglob("*")):
        if not path.is_file():
            continue
        suffix = path.suffix.lower()
        if suffix not in (".h", ".hpp", ".cpp"):
            continue
        try:
            text = path.read_text(encoding="utf-8-sig", errors="replace")
        except OSError:
            continue
        if suffix in (".h", ".hpp"):
            info["h"] += 1
            first = "\n".join(text.splitlines()[:5])
            if not RE_GUARD.search(first):
                info["guard_missing"] += 1
        else:
            info["cpp"] += 1
            if not RE_TEST.search(text):
                info["test_missing"] += 1
        info["classes"] += len(RE_CLASS.findall(text))
        info["ifdef"] += len(RE_IFDEF.findall(text))
        for line in text.splitlines():
            if RE_SPACE_INDENT.match(line):
                info["space_indent"] += 1
    info["issues"] = (info["guard_missing"] + info["test_missing"] +
                      info["ifdef"] + info["space_indent"])
    return info


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description="audit package class sources")
    parser.add_argument("--top", type=int, default=10)
    parser.add_argument("--json")
    args = parser.parse_args(argv)

    packages = []
    if SRC.is_dir():
        packages = [scan_package(p) for p in sorted(SRC.iterdir()) if p.is_dir()]
    if not packages:
        print("package_class_audit_error: no packages under src/")
        return 1
    totals = {k: sum(p[k] for p in packages) for k in
              ("h", "cpp", "classes", "guard_missing", "test_missing", "ifdef", "space_indent", "issues")}
    files = totals["h"] + totals["cpp"]
    print(f"package_class_audit=ok packages={len(packages)} files={files} classes={totals['classes']} issues={totals['issues']}")
    print(f"package_class_issues guard_missing={totals['guard_missing']} test_missing={totals['test_missing']} "
          f"ifdef={totals['ifdef']} space_indent={totals['space_indent']}")
    ranked = sorted(packages, key=lambda p: p["issues"], reverse=True)[:max(1, args.top)]
    print("package_class_top " + " ".join(f"{p['pkg']}={p['issues']}" for p in ranked))
    if args.json:
        Path(args.json).write_text(json.dumps({"totals": totals, "packages": packages}, ensure_ascii=False, indent=2),
                                   encoding="utf-8")
        print(f"package_class_json={args.json}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
