#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""opt_rules_check.py - optimizer rules must exist in SQL seeds, smoke output and capability note."""
from __future__ import annotations

import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
SQL = ROOT / "doc" / "code-database" / "code_v3_opt_rules.sql"
SMOKE = ROOT / "ai" / "code-package" / "validation" / "smoke.ps1"
CAP = ROOT / "ai" / "code-package" / "validation" / "capability.json"

RULES = [
    "const_fold", "unary_fold", "mul_one", "add_zero", "mul_zero",
    "if_const", "while_zero", "dead_after_term",
]


def main() -> int:
    errors: list[str] = []
    sql = SQL.read_text(encoding="utf-8-sig", errors="replace") if SQL.is_file() else ""
    if not sql:
        errors.append(f"missing sql: {SQL.relative_to(ROOT)}")
    for rule in RULES:
        if sql and f"'{rule}'" not in sql:
            errors.append(f"sql seed missing: {rule}")
    smoke = SMOKE.read_text(encoding="utf-8-sig", errors="replace")
    if "opt_rules" not in smoke:
        errors.append("smoke missing opt_rules assertion")
    try:
        cap = json.loads(CAP.read_text(encoding="utf-8-sig"))
    except json.JSONDecodeError as exc:
        errors.append(f"capability.json invalid: {exc}")
        cap = {"items": []}
    opt = [item for item in cap.get("items", []) if item.get("construct") == "optimize"]
    if not opt:
        errors.append("capability.json missing optimize item")
    elif "rules" not in (opt[0].get("note") or ""):
        errors.append("capability optimize note missing rules reference")
    if errors:
        for err in errors:
            print(f"opt_rules_error: {err}")
        return 1
    print(f"opt_rules_check=ok rules={len(RULES)} sql={SQL.name}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
