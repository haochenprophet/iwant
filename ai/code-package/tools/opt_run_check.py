#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""opt_run_check.py - static check of opt_run DDL and opt_stats_import.py (P82)."""
from __future__ import annotations

import re
import sys
from pathlib import Path

if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")

ROOT = Path(__file__).resolve().parents[3]
SQL = ROOT / "doc" / "code-database" / "code_v3_opt_run.sql"
IMPORT = ROOT / "ai" / "code-package" / "tools" / "opt_stats_import.py"

# `id` is a surrogate key; these 13 columns are the imported snapshot the checker counts.
IMPORT_COLUMNS = (
    "source", "rule_set",
    "folded", "if_removed", "identities", "dead_removed",
    "nodes_before", "nodes_after", "parse_errors",
    "range_first", "range_last", "skipped",
    "collected_at",
)
STAT_KEYS = ("folded", "if_removed", "identities", "dead_removed",
             "nodes_before", "nodes_after", "parse_errors")
RANGE_KEYS = ("first", "last", "skipped")

COLUMN_TYPES = {
    "id": r"BIGINT\s+UNSIGNED\s+NOT\s+NULL\s+AUTO_INCREMENT",
    "source": r"VARCHAR\(512\)\s+NOT\s+NULL",
    "rule_set": r"VARCHAR\(1024\)\s+NOT\s+NULL\s+DEFAULT\s+''",
    "folded": r"INT\s+NOT\s+NULL\s+DEFAULT\s+0",
    "if_removed": r"INT\s+NOT\s+NULL\s+DEFAULT\s+0",
    "identities": r"INT\s+NOT\s+NULL\s+DEFAULT\s+0",
    "dead_removed": r"INT\s+NOT\s+NULL\s+DEFAULT\s+0",
    "nodes_before": r"INT\s+NOT\s+NULL\s+DEFAULT\s+0",
    "nodes_after": r"INT\s+NOT\s+NULL\s+DEFAULT\s+0",
    "parse_errors": r"INT\s+NOT\s+NULL\s+DEFAULT\s+0",
    "range_first": r"INT\s+NOT\s+NULL\s+DEFAULT\s+0",
    "range_last": r"INT\s+NOT\s+NULL\s+DEFAULT\s+0",
    "skipped": r"INT\s+NOT\s+NULL\s+DEFAULT\s+0",
    "collected_at": r"TIMESTAMP\s+NOT\s+NULL\s+DEFAULT\s+CURRENT_TIMESTAMP",
}


def read_text(path: Path, errors: list[str], label: str) -> str:
    try:
        return path.read_text(encoding="utf-8-sig", errors="replace")
    except OSError as exc:
        errors.append(f"can not read {label} {path}: {exc}")
        return ""


def check_sql(text: str, errors: list[str]) -> int:
    table = re.search(r"CREATE TABLE IF NOT EXISTS `opt_run` \((.*?)\)\s*ENGINE",
                      text, re.S | re.I)
    body = table.group(1) if table else ""
    if not body:
        errors.append("sql: CREATE TABLE `opt_run` not found")
        return 0
    columns = re.findall(r"^\s*`([A-Za-z_][A-Za-z0-9_]*)`\s+[A-Za-z]", body, re.M)
    expected = ["id"] + list(IMPORT_COLUMNS)
    if columns != expected:
        errors.append("sql: opt_run columns mismatch "
                      f"expected={len(expected)} got={len(columns)} names={'/'.join(columns)}")
    for name in expected:
        if name not in columns:
            errors.append(f"sql: opt_run missing column {name}")
            continue
        if not re.search(r"^\s*`%s`\s+%s\s*,\s*$" % (re.escape(name), COLUMN_TYPES[name]),
                         body, re.M):
            errors.append(f"sql: {name} definition mismatch")
    if not re.search(r"PRIMARY\s+KEY\s*\(\s*`id`\s*\)", body, re.I):
        errors.append("sql: PRIMARY KEY (`id`) missing")
    if not re.search(r"UNIQUE\s+KEY\s+`uk_opt_run_source`\s*\(\s*`source`\s*\)", body, re.I):
        errors.append("sql: UNIQUE KEY `uk_opt_run_source` (`source`) missing")
    if "ON DUPLICATE KEY UPDATE" not in text:
        errors.append("sql: ON DUPLICATE KEY UPDATE example missing")
    return sum(1 for name in columns if name != "id")


def check_import(text: str, errors: list[str]) -> bool:
    if not text:
        return False
    for const, value in (("STATS_LINE", "opt_stats"), ("RULE_LINE", "opt_rules"),
                         ("RANGE_LINE", "opt_range")):
        if not re.search(r'^%s\s*=\s*"%s"' % (const, re.escape(value)), text, re.M):
            errors.append(f"import: {const} must be \"{value}\"")
        if value not in text:
            errors.append(f"import: parse key {value} missing")
    if "ON DUPLICATE KEY UPDATE" not in text:
        errors.append("import: ON DUPLICATE KEY UPDATE missing")
    if "INSERT INTO `opt_run`" not in text:
        errors.append("import: INSERT INTO `opt_run` missing")
    if "opt_stats_import=ok" not in text:
        errors.append("import: success line opt_stats_import=ok missing")
    match = re.search(r"IMPORT_COLUMNS\s*=\s*\((.*?)\)", text, re.S)
    if not match:
        errors.append("import: IMPORT_COLUMNS tuple not found")
        return False
    names = re.findall(r'"([A-Za-z_][A-Za-z0-9_]*)"', match.group(1))
    if names != list(IMPORT_COLUMNS):
        errors.append("import: IMPORT_COLUMNS mismatch "
                      f"expected={len(IMPORT_COLUMNS)} got={len(names)} names={'/'.join(names)}")
    for name in STAT_KEYS + RANGE_KEYS:
        if name not in text:
            errors.append(f"import: stat key {name} missing")
    for name, keys in (("STAT_KEYS", STAT_KEYS), ("RANGE_KEYS", RANGE_KEYS)):
        match = re.search(r"^%s\s*=\s*\((.*?)\)" % name, text, re.M | re.S)
        if not match:
            errors.append(f"import: {name} tuple not found")
            continue
        names = re.findall(r'"([A-Za-z_][A-Za-z0-9_]*)"', match.group(1))
        if tuple(names) != keys:
            errors.append(f"import: {name} mismatch names={'/'.join(names)}")
    return True


def main() -> int:
    errors: list[str] = []
    columns = check_sql(read_text(SQL, errors, "sql"), errors)
    imported = check_import(read_text(IMPORT, errors, "import"), errors)
    if errors:
        for err in errors:
            print(f"opt_run_error: {err}")
        return 1
    print(f"opt_run_check=ok columns={columns} import={1 if imported else 0}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
