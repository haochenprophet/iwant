#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""tree_profile_check.py - static check of package_profile tree_* columns and tree_profile_link.py (P72)."""
from __future__ import annotations

import re
import sys
from pathlib import Path

if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")

ROOT = Path(__file__).resolve().parents[3]
SQL = ROOT / "doc" / "code-database" / "code_v3_package_profile.sql"
LINK = ROOT / "ai" / "code-package" / "tools" / "tree_profile_link.py"

TREE_COLUMNS = ("tree_files", "tree_classes", "tree_functions", "tree_variables")


def read_text(path: Path, errors: list[str], label: str) -> str:
    try:
        return path.read_text(encoding="utf-8-sig", errors="replace")
    except OSError as exc:
        errors.append(f"can not read {label} {path}: {exc}")
        return ""


def column_def(name: str) -> re.Pattern[str]:
    return re.compile(r"`%s`\s+INT\s+UNSIGNED\s+NOT\s+NULL\s+DEFAULT\s+0" % re.escape(name))


def check_sql(text: str, errors: list[str]) -> int:
    table = re.search(r"CREATE TABLE IF NOT EXISTS `package_profile` \((.*?)\)\s*ENGINE",
                      text, re.S | re.I)
    body = table.group(1) if table else ""
    if not body:
        errors.append("sql: CREATE TABLE `package_profile` not found")
        return 0
    columns = re.findall(r"^\s*`([A-Za-z_][A-Za-z0-9_]*)`\s+[A-Z]", body, re.M)
    found = 0
    if "issues" not in columns:
        errors.append("sql: package_profile has no issues column")
    else:
        pos = columns.index("issues")
        for offset, name in enumerate(TREE_COLUMNS, start=1):
            index = pos + offset
            if index >= len(columns) or columns[index] != name:
                errors.append(f"sql: {name} column not after issues (order={'/'.join(columns)})")
            if not column_def(name).search(body):
                errors.append(f"sql: {name} is not INT UNSIGNED NOT NULL DEFAULT 0")
            found += 1
    alter = re.search(r"^\s*--\s*ALTER TABLE `package_profile`\s*$", text, re.M)
    if not alter:
        errors.append("sql: missing commented ALTER TABLE `package_profile` migration")
    elif body and text.find("ENGINE=InnoDB") > alter.start():
        errors.append("sql: commented ALTER migration must be at the end of the file")
    previous = "issues"
    for name in TREE_COLUMNS:
        pattern = re.compile(
            r"^\s*--\s*ADD COLUMN `%s` INT UNSIGNED NOT NULL DEFAULT 0 "
            r"AFTER `%s`[,;]?\s*$" % (re.escape(name), re.escape(previous)), re.M)
        if not pattern.search(text):
            errors.append(f"sql: missing commented ALTER ADD COLUMN {name} AFTER {previous}")
        previous = name
    return found


def check_link(text: str, errors: list[str]) -> bool:
    if not text:
        return False
    if '"code_tree/1"' not in text:
        errors.append("link: schema code_tree/1 check missing")
    insert = re.search(r"INSERT INTO `package_profile` \((.*?)\) VALUES", text, re.S)
    if not insert:
        errors.append("link: INSERT INTO `package_profile` not found")
    else:
        names = re.findall(r"`([A-Za-z_][A-Za-z0-9_]*)`", insert.group(1))
        if "pkg" not in names:
            errors.append("link: INSERT column list has no pkg")
        for name in TREE_COLUMNS:
            if name not in names:
                errors.append(f"link: INSERT column list has no {name}")
        ordered = [name for name in names if name in TREE_COLUMNS]
        if ordered and ordered != list(TREE_COLUMNS):
            errors.append(f"link: INSERT tree_* column order is {'/'.join(ordered)}")
    for name in TREE_COLUMNS:
        if name not in text:
            errors.append(f"link: source misses {name}")
    if "ON DUPLICATE KEY UPDATE" not in text:
        errors.append("link: ON DUPLICATE KEY UPDATE missing")
    else:
        update = text.split("ON DUPLICATE KEY UPDATE", 1)[1]
        for name in TREE_COLUMNS:
            if not re.search(r"VALUES\(`%s`\)" % re.escape(name), update):
                errors.append(f"link: ON DUPLICATE KEY UPDATE misses {name}=VALUES({name})")
    return True


def main() -> int:
    errors: list[str] = []
    columns = check_sql(read_text(SQL, errors, "sql"), errors)
    linked = check_link(read_text(LINK, errors, "link"), errors)
    if errors:
        for err in errors:
            print(f"tree_profile_error: {err}")
        return 1
    print(f"tree_profile_check=ok columns={columns} link={1 if linked else 0}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
