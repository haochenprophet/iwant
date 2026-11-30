#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""opt_rules_export.py - export opt_rule seeds (SQL) to JSON and kdb rule files."""
from __future__ import annotations

import argparse
import json
import re
import sys
from pathlib import Path

if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")

ROOT = Path(__file__).resolve().parents[3]
SQL = ROOT / "doc" / "code-database" / "code_v3_opt_rules.sql"

RE_SEED = re.compile(
    r"\(\s*'([a-z_]+)'\s*,\s*'([a-z]+)'\s*,\s*'([^']*)'\s*,\s*'?(\d+)'?\s*,\s*(\d+)\s*,\s*'([^']*)'\s*\)",
    re.M,
)


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description="export opt_rule seeds")
    parser.add_argument("--json", required=True)
    parser.add_argument("--kdb", required=True)
    args = parser.parse_args(argv)

    if not SQL.is_file():
        print(f"opt_rules_export_error: missing sql {SQL.relative_to(ROOT)}")
        return 1
    text = SQL.read_text(encoding="utf-8-sig", errors="replace")
    rules = []
    for m in RE_SEED.finditer(text):
        rules.append({
            "code": m.group(1),
            "kind": m.group(2),
            "pattern": m.group(3),
            "priority": int(m.group(4)),
            "enabled": int(m.group(5)),
            "note": m.group(6),
        })
    if not rules:
        print("opt_rules_export_error: no seed rules parsed")
        return 1
    payload = {"source": "code_v3_opt_rules.sql", "rules": [{"code": r["code"], "enabled": r["enabled"]} for r in rules]}
    data = json.dumps(payload, ensure_ascii=False, indent=2) + "\n"
    Path(args.json).write_text(data, encoding="utf-8", newline="\n")
    kdb_lines = ["# opt_rule <code> <enabled>", "version opt_rules_v1"]
    for r in rules:
        kdb_lines.append(f"opt_rule {r['code']} {r['enabled']}")
    Path(args.kdb).write_text("\n".join(kdb_lines) + "\n", encoding="utf-8", newline="\n")
    print(f"opt_rules_export=ok rules={len(rules)} json={args.json} kdb={args.kdb}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
