#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""help_text_check.py - validate help_text.kdb against code_v3_help_text.sql seeds (P74)."""
from __future__ import annotations

import re
import sys
from pathlib import Path

if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")

ROOT = Path(__file__).resolve().parents[3]
KDB = ROOT / "ai" / "code-package" / "validation" / "knowledge" / "help_text.kdb"
SQL = ROOT / "doc" / "code-database" / "code_v3_help_text.sql"

TOPICS = ("general", "tree", "tree_find", "opt", "scan", "gen", "verify", "debug",
          "opt-flow", "tree-flow", "tools")

# Column order and the definitions the data-driven help loader expects.
COLUMNS = ("id", "topic", "command", "body", "priority", "enabled")
COLUMN_PATTERNS = {
    "id": r"\bINT\b\s+UNSIGNED\b.*\bAUTO_INCREMENT\b",
    "topic": r"VARCHAR\(32\)",
    "command": r"VARCHAR\(64\).*DEFAULT\s+''",
    "body": r"VARCHAR\(1024\).*DEFAULT\s+''",
    "priority": r"\bINT\b.*\bDEFAULT\s+100\b",
    "enabled": r"\bTINYINT\b.*\bDEFAULT\s+1\b",
}

KDB_ROW = re.compile(r"^help\s+(\S+)\s+(-?\d+)\s+(.*)$")
CREATE_TABLE = re.compile(r"CREATE TABLE IF NOT EXISTS `help_text`\s*\((.*?)\)\s*ENGINE",
                          re.S | re.I)
UNIQUE_KEY = re.compile(r"UNIQUE KEY[^(]*\(\s*`?topic`?\s*\)", re.I)
INSERT = re.compile(r"INSERT INTO `help_text`\s*\(([^)]*)\)\s*VALUES(.*?)"
                    r"ON DUPLICATE KEY UPDATE", re.S | re.I)
ON_DUPLICATE = re.compile(r"ON DUPLICATE KEY UPDATE(.*)$", re.S | re.I)


def read_text(path: Path, errors: list[str], label: str) -> str:
    try:
        return path.read_text(encoding="utf-8-sig", errors="replace")
    except OSError as exc:
        errors.append(f"can not read {label} {path}: {exc}")
        return ""


def parse_kdb(errors: list[str]) -> dict[str, dict]:
    rows: dict[str, dict] = {}
    text = read_text(KDB, errors, "kdb")
    for number, raw in enumerate(text.splitlines(), start=1):
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        match = KDB_ROW.match(line)
        if not match:
            errors.append(f"kdb:{number}: want 'help <topic> <priority> <body>': {line}")
            continue
        topic, priority, body = match.group(1), int(match.group(2)), match.group(3).strip()
        if topic not in TOPICS:
            errors.append(f"kdb:{number}: unknown topic {topic!r}")
        if not body:
            errors.append(f"kdb:{number}: empty body")
        if topic in rows:
            errors.append(f"kdb:{number}: duplicate topic {topic!r}")
        rows[topic] = {"priority": priority, "body": body}
    if not rows:
        errors.append("kdb: no 'help' rows")
    return rows


def split_sql_tuples(text: str) -> list[list[str]]:
    """Return the values of every (...) tuple, honoring '' escapes in quoted strings."""
    tuples: list[list[str]] = []
    index, length = 0, len(text)
    while index < length:
        if text[index] != "(":
            index += 1
            continue
        index += 1
        values: list[str] = []
        while index < length:
            char = text[index]
            if char == "'":
                index += 1
                buffer: list[str] = []
                while index < length:
                    if text[index] == "'":
                        if index + 1 < length and text[index + 1] == "'":
                            buffer.append("'")
                            index += 2
                            continue
                        index += 1
                        break
                    buffer.append(text[index])
                    index += 1
                values.append("".join(buffer))
            elif char in " \t\r\n,":
                index += 1
            elif char == ")":
                index += 1
                break
            else:
                start = index
                while index < length and text[index] not in ",)":
                    index += 1
                values.append(text[start:index].strip())
        tuples.append(values)
    return tuples


def parse_sql(errors: list[str]) -> dict[str, dict]:
    rows: dict[str, dict] = {}
    text = read_text(SQL, errors, "sql")
    if not text:
        return rows

    table = CREATE_TABLE.search(text)
    if not table:
        errors.append("sql: CREATE TABLE IF NOT EXISTS `help_text` not found")
        return rows
    columns: list[tuple[str, str]] = []
    for raw in table.group(1).splitlines():
        line = raw.strip().rstrip(",").strip()
        if not line:
            continue
        if line.upper().startswith(("PRIMARY KEY", "UNIQUE KEY", "KEY ", "CONSTRAINT")):
            continue
        match = re.match(r"`([A-Za-z_][A-Za-z0-9_]*)`\s+(.*)$", line)
        if not match:
            errors.append(f"sql: unrecognized table line: {line}")
            continue
        columns.append((match.group(1), match.group(2).strip()))
    names = [name for name, _ in columns]
    if tuple(names) != COLUMNS:
        errors.append(f"sql: help_text columns are {'/'.join(names)} "
                      f"(want {'/'.join(COLUMNS)})")
    for name, definition in columns:
        pattern = COLUMN_PATTERNS.get(name)
        if pattern and not re.search(pattern, definition, re.I):
            errors.append(f"sql: column {name} definition is {definition!r} (want {pattern})")
    if not UNIQUE_KEY.search(table.group(1)):
        errors.append("sql: UNIQUE KEY (`topic`) missing")

    update = ON_DUPLICATE.search(text)
    if not update:
        errors.append("sql: ON DUPLICATE KEY UPDATE missing (seeds must be idempotent)")
    else:
        for name in ("body", "priority"):
            if not re.search(r"VALUES\(\s*`%s`\s*\)" % re.escape(name), update.group(1), re.I):
                errors.append(f"sql: ON DUPLICATE KEY UPDATE misses "
                              f"{name}=VALUES({name})")

    insert = INSERT.search(text)
    if not insert:
        errors.append("sql: INSERT INTO `help_text` ... ON DUPLICATE KEY UPDATE not found")
        return rows
    insert_columns = [name.strip().strip("`") for name in insert.group(1).split(",")]
    for required in ("topic", "body", "priority"):
        if required not in insert_columns:
            errors.append(f"sql: INSERT column list has no {required} "
                          f"({'/'.join(insert_columns)})")
    if any(required not in insert_columns for required in ("topic", "body", "priority")):
        return rows

    for values in split_sql_tuples(insert.group(2)):
        if len(values) != len(insert_columns):
            errors.append(f"sql: seed row has {len(values)} values "
                          f"(want {len(insert_columns)}): {values}")
            continue
        row = dict(zip(insert_columns, values))
        topic = row["topic"]
        body = row["body"].strip()
        try:
            priority = int(row["priority"])
            enabled = int(row.get("enabled", "1"))
        except ValueError as exc:
            errors.append(f"sql: {topic}: bad numeric value: {exc}")
            continue
        if enabled != 1:
            errors.append(f"sql: {topic}: enabled={enabled} (want 1)")
        if topic not in TOPICS:
            errors.append(f"sql: unknown topic {topic!r}")
        if topic in rows:
            errors.append(f"sql: duplicate topic {topic!r}")
        rows[topic] = {"priority": priority, "body": body}
    if not rows:
        errors.append("sql: no help_text seed rows")
    return rows


def main() -> int:
    errors: list[str] = []
    kdb = parse_kdb(errors)
    sql = parse_sql(errors)
    if len(kdb) != len(TOPICS):
        errors.append(f"kdb: expected {len(TOPICS)} topics, parsed {len(kdb)}")
    if len(sql) != len(TOPICS):
        errors.append(f"sql: expected {len(TOPICS)} topics, parsed {len(sql)}")
    for topic in TOPICS:
        if topic not in kdb and topic not in sql:
            continue
        if topic not in kdb:
            errors.append(f"{topic}: missing in kdb")
        elif topic not in sql:
            errors.append(f"{topic}: missing in sql")
        else:
            if kdb[topic]["body"] != sql[topic]["body"]:
                errors.append(f"{topic}: body mismatch kdb={kdb[topic]['body']!r} "
                              f"sql={sql[topic]['body']!r}")
            if kdb[topic]["priority"] != sql[topic]["priority"]:
                errors.append(f"{topic}: priority mismatch "
                              f"kdb={kdb[topic]['priority']} sql={sql[topic]['priority']}")
    if errors:
        for err in errors:
            print(f"help_text_error: {err}")
        return 1
    print(f"help_text_check=ok topics={len(kdb)} sql={SQL.name} kdb={KDB.name}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
