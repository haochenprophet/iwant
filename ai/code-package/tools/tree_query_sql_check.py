#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""tree_query_sql_check.py - static check of the P84 tree query SQL templates."""
from __future__ import annotations

import re
import sys
from pathlib import Path

if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")

ROOT = Path(__file__).resolve().parents[3]
SQL = ROOT / "doc" / "code-database" / "code_v3_tree_query.sql"

# The templates must query the P71 table/view and expose the three lookup columns.
REQUIRED_TABLES = ("code_tree_node", "tree_stats")
REQUIRED_COLUMNS = ("path", "kind", "name")
# Templates are read-only: any of these keywords would mean a write/DDL statement slipped in.
FORBIDDEN = ("CREATE", "ALTER", "DROP", "TRUNCATE", "INSERT", "UPDATE", "DELETE",
             "REPLACE", "GRANT", "REVOKE")
# Structure expected from the five template kinds: name/path LIKE, kind/per-file GROUP BY,
# sorted and bounded top-N result sets.
STRUCTURE = (("LIKE", r"\bLIKE\b"), ("GROUP BY", r"\bGROUP\s+BY\b"),
             ("ORDER BY", r"\bORDER\s+BY\b"), ("LIMIT", r"\bLIMIT\b"))
MIN_SELECTS = 5


def strip_comments(text: str) -> str:
    """Drop -- line comments and /* */ block comments (templates use no comment markers in literals)."""
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.S)
    return re.sub(r"--[^\n]*", "", text)


def split_statements(sql: str) -> list[str]:
    return [part.strip() for part in sql.split(";") if part.strip()]


def check(text: str, errors: list[str]) -> int:
    """Validate the SQL text; append human-readable errors and return the SELECT count."""
    body = strip_comments(text)
    if not body.strip():
        errors.append("sql: no statements found (file is empty or comments only)")
        return 0

    for table in REQUIRED_TABLES:
        if not re.search(r"\b%s\b" % table, body):
            errors.append(f"sql: table/view {table} not found")
    for column in REQUIRED_COLUMNS:
        if not re.search(r"\b%s\b" % column, body):
            errors.append(f"sql: column {column} not found")

    statements = split_statements(body)
    selects = [stmt for stmt in statements if re.match(r"SELECT\b", stmt, re.I)]
    if len(selects) != len(statements):
        bad = ", ".join(stmt.split()[0] for stmt in statements if stmt not in selects)
        errors.append(f"sql: only SELECT statements allowed, found: {bad}")
    if len(selects) < MIN_SELECTS:
        errors.append(f"sql: expected at least {MIN_SELECTS} SELECT templates, got {len(selects)}")

    headings = [int(num) for num in re.findall(r"^--\s*\[(\d+)\]", text, re.M)]
    if headings != list(range(1, len(selects) + 1)):
        errors.append("sql: template headings [n] mismatch "
                      f"headings={headings} selects={len(selects)}")

    for label, pattern in STRUCTURE:
        if not re.search(pattern, body, re.I):
            errors.append(f"sql: {label} not found (query-template structure incomplete)")
    for word in FORBIDDEN:
        if re.search(r"\b%s\b" % word, body, re.I):
            errors.append(f"sql: write/DDL keyword {word} is not allowed in read-only templates")
    return len(selects)


def main() -> int:
    errors: list[str] = []
    try:
        text = SQL.read_text(encoding="utf-8-sig", errors="replace")
    except OSError as exc:
        errors.append(f"can not read sql {SQL}: {exc}")
        text = ""
    selects = check(text, errors)
    if errors:
        for err in errors:
            print(f"tree_query_error: {err}")
        return 1
    print(f"tree_query_sql_check=ok selects={selects}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
