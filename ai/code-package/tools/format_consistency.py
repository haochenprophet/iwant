#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""format_consistency.py - compare two .kdb knowledge files (used for kdb<->json<->sql chains)."""
from __future__ import annotations

import importlib.util
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
SPEC = importlib.util.spec_from_file_location("kdb_sql_sync", HERE / "kdb_sql_sync.py")
MOD = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(MOD)

if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")


def main(argv: list[str]) -> int:
    if len(argv) < 2:
        print("usage: format_consistency.py <a.kdb> <b.kdb>")
        return 2
    a = MOD.parse_kdb(Path(argv[0]))
    b = MOD.parse_kdb(Path(argv[1]))
    same = (a.language == b.language and a.version == b.version
            and a.keywords == b.keywords and a.operators == b.operators)
    if same:
        print(f"format_consistency=ok language={a.language} version={a.version} "
              f"keywords={len(a.keywords)} operators={len(a.operators)}")
        return 0
    print("format_consistency=mismatch")
    print(f"  a: {a.language} {a.version} keywords={len(a.keywords)} operators={len(a.operators)}")
    print(f"  b: {b.language} {b.version} keywords={len(b.keywords)} operators={len(b.operators)}")
    only_a = a.keywords - b.keywords
    only_b = b.keywords - a.keywords
    if only_a:
        print("  keywords only in a:", " ".join(sorted(only_a)))
    if only_b:
        print("  keywords only in b:", " ".join(sorted(only_b)))
    for sym in sorted(set(a.operators) | set(b.operators)):
        if a.operators.get(sym) != b.operators.get(sym):
            print(f"  operator differs: {sym} a={a.operators.get(sym)} b={b.operators.get(sym)}")
    return 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
