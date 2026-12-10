#!/usr/bin/env python3
"""Inventory iwant C-library wrapper classes and their aliases.

Scans src/<pkg>/*.cpp for my_init() assignments, reads the matching header
for static *_c methods, and writes ai/cstdio-class/libc_aliases.json.

Usage:
    python ai/cstdio-class/tools/alias_inventory.py
    python ai/cstdio-class/tools/alias_inventory.py --check
"""
from __future__ import annotations

import argparse
import json
import re
import sys
from pathlib import Path

PACKAGES = ("cstdio", "cstdlib", "ctime", "ctype", "string", "wchar", "math")
DEFAULT_ROOT = Path(__file__).resolve().parents[3]
DEFAULT_OUT = DEFAULT_ROOT / "ai" / "cstdio-class" / "libc_aliases.json"

NAME_RE = re.compile(r'this->name\s*=\s*"([^"]+)"')
ALIAS_RE = re.compile(r'this->alias\s*=\s*"([^"]+)"')
CLASS_RE = re.compile(r"int\s+(C\w+)::my_init")
STATIC_RE = re.compile(r"static\s+[^;]+?(\w+_c)\s*\([^;]*?\)\s*;")


def scan(root: Path) -> dict:
    entries: list[dict] = []
    missing: list[str] = []
    aliases: dict[str, list[str]] = {}

    for pkg in PACKAGES:
        base = root / "src" / pkg
        if not base.is_dir():
            continue
        for cpp in sorted(base.glob("*.cpp")):
            text = cpp.read_text(encoding="utf-8", errors="ignore")
            name = NAME_RE.search(text)
            alias = ALIAS_RE.search(text)
            klass = CLASS_RE.search(text)
            if not (name and alias and klass):
                continue

            header = cpp.with_suffix(".h")
            methods: list[str] = []
            if header.is_file():
                methods = STATIC_RE.findall(
                    header.read_text(encoding="utf-8", errors="ignore")
                )

            entries.append(
                {
                    "package": pkg,
                    "file": cpp.name,
                    "class": klass.group(1),
                    "name": name.group(1),
                    "alias": alias.group(1),
                    "callable": bool(methods),
                    "methods": methods,
                }
            )
            if not methods:
                missing.append(f"{pkg}/{klass.group(1)}")
            aliases.setdefault(alias.group(1), []).append(f"{pkg}/{klass.group(1)}")

    return {
        "version": 1,
        "scope": "static alias inventory from my_init",
        "entries": entries,
        "missing_callable": missing,
        "duplicate_aliases": {k: v for k, v in aliases.items() if len(v) > 1},
    }


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--root", type=Path, default=DEFAULT_ROOT)
    parser.add_argument("--out", type=Path, default=DEFAULT_OUT)
    parser.add_argument("--check", action="store_true", help="fail if output is stale")
    args = parser.parse_args()

    data = scan(args.root)
    rendered = json.dumps(data, ensure_ascii=False, indent=2) + "\n"

    if args.check:
        current = args.out.read_text(encoding="utf-8") if args.out.is_file() else ""
        if current != rendered:
            print(f"STALE: {args.out}", file=sys.stderr)
            return 1
        print(f"ok: aliases={len(data['entries'])} missing={len(data['missing_callable'])}")
        return 0

    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_text(rendered, encoding="utf-8", newline="\n")
    print(
        f"wrote {args.out}: aliases={len(data['entries'])} "
        f"missing={len(data['missing_callable'])} "
        f"duplicates={len(data['duplicate_aliases'])}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
