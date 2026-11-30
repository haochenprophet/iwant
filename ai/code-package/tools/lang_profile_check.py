#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""lang_profile_check.py - validate lang_profile.kdb against code_v3_lang_profile.sql seeds."""
from __future__ import annotations

import re
import sys
from pathlib import Path

if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")

ROOT = Path(__file__).resolve().parents[3]
KDB = ROOT / "ai" / "code-package" / "validation" / "knowledge" / "lang_profile.kdb"
SQL = ROOT / "doc" / "code-database" / "code_v3_lang_profile.sql"

KEYS = ("class", "type", "control", "modifier")


def parse_kdb() -> dict[str, dict]:
    out: dict[str, dict] = {}
    for line in KDB.read_text(encoding="utf-8-sig", errors="replace").splitlines():
        line = line.strip()
        if not line or line.startswith("#") or not line.startswith("profile "):
            continue
        parts = line.split()
        lang = parts[1]
        item = {"family": int(parts[2]) if len(parts) > 2 else 0, "name_first": 0,
                "class": "", "type": "", "control": "", "modifier": ""}
        for part in parts[3:]:
            if "=" not in part:
                continue
            key, value = part.split("=", 1)
            if key == "name_first":
                item["name_first"] = int(value)
            elif key in KEYS:
                item[key] = value
        out[lang] = item
    return out


def parse_sql() -> dict[str, dict]:
    text = SQL.read_text(encoding="utf-8-sig", errors="replace")
    out: dict[str, dict] = {}
    pattern = re.compile(
        r"\('([a-z]+)','(brace|indent)',(\d),'([^']*)','([^']*)','([^']*)','([^']*)'\)")
    for m in pattern.finditer(text):
        out[m.group(1)] = {
            "family": 1 if m.group(2) == "indent" else 0,
            "name_first": int(m.group(3)),
            "class": m.group(4), "type": m.group(5),
            "control": m.group(6), "modifier": m.group(7),
        }
    return out


def main() -> int:
    kdb = parse_kdb()
    sql = parse_sql()
    errors: list[str] = []
    if not kdb:
        errors.append("kdb profiles empty")
    if not sql:
        errors.append("sql seeds empty")
    for lang in sorted(set(kdb) | set(sql)):
        if lang not in kdb:
            errors.append(f"{lang}: missing in kdb")
        if lang not in sql:
            errors.append(f"{lang}: missing in sql")
            continue
        if lang in kdb:
            for key in ("family", "name_first", "class", "type", "control", "modifier"):
                if kdb[lang][key] != sql[lang][key]:
                    errors.append(f"{lang}: {key} mismatch kdb={kdb[lang][key]!r} sql={sql[lang][key]!r}")
    if errors:
        for err in errors:
            print(f"lang_profile_error: {err}")
        return 1
    print(f"lang_profile_check=ok langs={len(kdb)} sql={SQL.name} kdb={KDB.name}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
