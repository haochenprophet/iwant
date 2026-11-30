#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""tree_stats_check.py - validate code_tree_node.path column and tree_stats view (P71)."""
from __future__ import annotations

import re
import sys
from pathlib import Path

if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")

ROOT = Path(__file__).resolve().parents[3]
SQL = ROOT / "doc" / "code-database" / "code_v3_code_tree.sql"
IMPORT = ROOT / "ai" / "code-package" / "tools" / "tree_import.py"

PATH_DEF = re.compile(r"`path`\s+VARCHAR\(1024\)\s+NOT NULL\s+DEFAULT\s+''")
CLASS_KINDS = ("Class", "Struct", "Interface", "Enum", "Trait", "Impl", "Type", "Namespace")
STATS = ("nodes", "classes", "functions", "variables", "parameters")


def read_text(path: Path, errors: list[str], label: str) -> str:
    try:
        return path.read_text(encoding="utf-8-sig", errors="replace")
    except OSError as exc:
        errors.append(f"can not read {label} {path}: {exc}")
        return ""


def check_sql(text: str, errors: list[str]) -> None:
    table = re.search(r"CREATE TABLE IF NOT EXISTS `code_tree_node` \((.*?)\)\s*ENGINE",
                      text, re.S | re.I)
    body = table.group(1) if table else ""
    if not body:
        errors.append("sql: CREATE TABLE `code_tree_node` not found")
        return
    columns = re.findall(r"^\s*`([A-Za-z_][A-Za-z0-9_]*)`\s+[A-Z]", body, re.M)
    if "path" not in columns:
        errors.append("sql: code_tree_node has no path column")
    elif not PATH_DEF.search(body):
        errors.append("sql: path column is not VARCHAR(1024) NOT NULL DEFAULT ''")
    else:
        pos = columns.index("path")
        if pos == 0 or columns[pos - 1] != "type":
            errors.append(f"sql: path column not after type (order={'/'.join(columns)})")
    if not re.search(r"^\s*--\s*ALTER TABLE `code_tree_node` ADD COLUMN `path`\s+VARCHAR\(1024\)"
                     r"\s+NOT NULL\s+DEFAULT\s+''\s+AFTER `type`;", text, re.M):
        errors.append("sql: missing commented ALTER migration for path column")

    view = re.search(r"CREATE OR REPLACE VIEW `tree_stats` AS(.*?);", text, re.S | re.I)
    if not view:
        errors.append("sql: tree_stats view not found")
        return
    body = view.group(1)
    if "`code_tree_node`" not in body:
        errors.append("sql: tree_stats does not read code_tree_node")
    if not re.search(r"GROUP BY `file`", body, re.I):
        errors.append("sql: tree_stats is not grouped by file")
    for alias in STATS:
        if not re.search(r"AS `%s`" % re.escape(alias), body, re.I):
            errors.append(f"sql: tree_stats has no {alias} column")
    for kind in CLASS_KINDS:
        if "'%s'" % kind not in body:
            errors.append(f"sql: tree_stats classes misses kind {kind}")
    if "COUNT(*)" not in body.replace(" ", ""):
        errors.append("sql: tree_stats nodes is not COUNT(*)")


def check_import(text: str, errors: list[str]) -> None:
    if not text:
        return
    if '"code_tree/1"' not in text:
        errors.append("import: schema code_tree/1 check missing")
    insert = re.search(r"INSERT INTO `code_tree_node` \((.*?)\) VALUES", text, re.S)
    if not insert:
        errors.append("import: INSERT INTO code_tree_node not found")
    else:
        columns = [item.strip().strip("`") for item in insert.group(1).split(",")]
        if "path" not in columns:
            errors.append("import: INSERT column list has no path")
        elif "type" not in columns or columns.index("path") != columns.index("type") + 1:
            errors.append(f"import: path column not after type ({'/'.join(columns)})")
    if not re.search(r"\{type\}','\{path\}'\s*,", text):
        errors.append("import: row values do not write path after type")
    if not re.search(r'node\.get\("path"\s*,\s*""\)', text):
        errors.append('import: missing node.get("path", "")')
    if not re.search(r'path=sql_escape\(', text):
        errors.append("import: path value is not sql escaped")
    update = re.search(r"ON DUPLICATE KEY UPDATE(.*)", text, re.S)
    if not update:
        errors.append("import: ON DUPLICATE KEY UPDATE missing")
    elif not re.search(r"`path`\s*=\s*VALUES\(`path`\)", update.group(1)):
        errors.append("import: ON DUPLICATE KEY UPDATE misses path=VALUES(path)")


def main() -> int:
    errors: list[str] = []
    check_sql(read_text(SQL, errors, "sql"), errors)
    check_import(read_text(IMPORT, errors, "import"), errors)
    if errors:
        for err in errors:
            print(f"tree_stats_error: {err}")
        return 1
    print("tree_stats_check=ok view=tree_stats path_column=1 import_path=1")
    return 0


if __name__ == "__main__":
    sys.exit(main())
