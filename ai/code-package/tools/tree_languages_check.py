#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""tree_languages_check.py - validate the tree_languages support matrix (P75).

The matrix lives in doc/code-database/code_v3_tree_languages.sql; the per-language
family/name_first truth comes from ai/code-package/validation/knowledge/lang_profile.kdb.
"""
from __future__ import annotations

import re
import sys
from pathlib import Path

if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")

ROOT = Path(__file__).resolve().parents[3]
KDB = ROOT / "ai" / "code-package" / "validation" / "knowledge" / "lang_profile.kdb"
SQL = ROOT / "doc" / "code-database" / "code_v3_tree_languages.sql"
SAMPLE_ROOT = ROOT / "ai" / "code-package" / "validation"

LANGS = ("cpp", "java", "python", "php", "javascript", "go", "rust", "csharp")
COLUMNS = ("id", "lang", "family", "name_first", "parser", "tested", "sample", "note")
COLUMN_PATTERNS = {
    "id": r"\bINT\b\s+UNSIGNED\b.*\bAUTO_INCREMENT\b",
    "lang": r"VARCHAR\(32\).*\bNOT NULL\b",
    "family": r"\bENUM\('brace','indent'\)\s+NOT NULL\b",
    "name_first": r"\bTINYINT\b.*\bDEFAULT\s+0\b",
    "parser": r"VARCHAR\(64\).*\bDEFAULT\s+''",
    "tested": r"\bTINYINT\b.*\bDEFAULT\s+1\b",
    "sample": r"VARCHAR\(255\).*\bDEFAULT\s+''",
    "note": r"VARCHAR\(255\).*\bDEFAULT\s+''",
}
FAMILY_NAME = {0: "brace", 1: "indent"}
PARSERS = ("brace", "indent")
REQUIRED_INSERT = ("lang", "family", "name_first", "parser", "tested", "sample", "note")
UPDATE_COLUMNS = ("family", "name_first", "parser", "tested", "sample", "note")
# tested=1 rows must point at the matching validation sample; csharp has no sample yet.
SAMPLE_EXT = {"cpp": "cpp", "java": "java", "python": "py", "php": "php",
              "javascript": "js", "go": "go", "rust": "rs"}

CREATE_TABLE = re.compile(r"CREATE TABLE IF NOT EXISTS `tree_languages`\s*\((.*?)\)\s*ENGINE",
                          re.S | re.I)
UNIQUE_KEY = re.compile(r"UNIQUE KEY[^(]*\(\s*`?lang`?\s*\)", re.I)
INSERT = re.compile(r"INSERT INTO `tree_languages`\s*\(([^)]*)\)\s*VALUES(.*?)"
                    r"ON DUPLICATE KEY UPDATE", re.S | re.I)
ON_DUPLICATE = re.compile(r"ON DUPLICATE KEY UPDATE(.*)$", re.S | re.I)


def read_text(path: Path, errors: list[str], label: str) -> str:
    try:
        return path.read_text(encoding="utf-8-sig", errors="replace")
    except OSError as exc:
        errors.append(f"can not read {label} {path}: {exc}")
        return ""


def parse_kdb(errors: list[str]) -> dict[str, dict]:
    """Read profile lines: 'profile <lang> <family 0|1> [name_first=1] class=.. ...'."""
    rows: dict[str, dict] = {}
    text = read_text(KDB, errors, "kdb")
    for number, raw in enumerate(text.splitlines(), start=1):
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        parts = line.split()
        if not parts or parts[0] != "profile" or len(parts) < 3:
            errors.append(f"kdb:{number}: want 'profile <lang> <family 0|1> ...': {line}")
            continue
        lang = parts[1]
        try:
            family = int(parts[2])
        except ValueError:
            errors.append(f"kdb:{number}: family is not an integer: {parts[2]!r}")
            continue
        if family not in FAMILY_NAME:
            errors.append(f"kdb:{number}: family={family} (want 0=brace or 1=indent)")
        name_first = 0
        for part in parts[3:]:
            if "=" not in part:
                continue
            key, value = part.split("=", 1)
            if key != "name_first":
                continue
            try:
                name_first = int(value)
            except ValueError:
                errors.append(f"kdb:{number}: name_first is not an integer: {value!r}")
        if name_first not in (0, 1):
            errors.append(f"kdb:{number}: name_first={name_first} (want 0 or 1)")
        if lang not in LANGS:
            errors.append(f"kdb:{number}: unknown language {lang!r}")
        if lang in rows:
            errors.append(f"kdb:{number}: duplicate language {lang!r}")
        rows[lang] = {"family": family, "name_first": name_first}
    if not rows:
        errors.append("kdb: no 'profile' rows")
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
        errors.append("sql: CREATE TABLE IF NOT EXISTS `tree_languages` not found")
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
        errors.append(f"sql: tree_languages columns are {'/'.join(names)} "
                      f"(want {'/'.join(COLUMNS)})")
    for name, definition in columns:
        pattern = COLUMN_PATTERNS.get(name)
        if pattern and not re.search(pattern, definition, re.I):
            errors.append(f"sql: column {name} definition is {definition!r} (want {pattern})")
    if not UNIQUE_KEY.search(table.group(1)):
        errors.append("sql: UNIQUE KEY (`lang`) missing")

    update = ON_DUPLICATE.search(text)
    if not update:
        errors.append("sql: ON DUPLICATE KEY UPDATE missing (seeds must be idempotent)")
    else:
        for name in UPDATE_COLUMNS:
            if not re.search(r"VALUES\(\s*`%s`\s*\)" % re.escape(name), update.group(1), re.I):
                errors.append(f"sql: ON DUPLICATE KEY UPDATE misses {name}=VALUES({name})")

    insert = INSERT.search(text)
    if not insert:
        errors.append("sql: INSERT INTO `tree_languages` ... ON DUPLICATE KEY UPDATE not found")
        return rows
    insert_columns = [name.strip().strip("`") for name in insert.group(1).split(",")]
    for name in REQUIRED_INSERT:
        if name not in insert_columns:
            errors.append(f"sql: INSERT column list has no {name} "
                          f"({'/'.join(insert_columns)})")
    if any(name not in insert_columns for name in REQUIRED_INSERT):
        return rows

    for values in split_sql_tuples(insert.group(2)):
        if len(values) != len(insert_columns):
            errors.append(f"sql: seed row has {len(values)} values "
                          f"(want {len(insert_columns)}): {values}")
            continue
        row = dict(zip(insert_columns, values))
        lang = row["lang"].strip()
        family = row["family"].strip()
        parser = row["parser"].strip()
        sample = row["sample"].strip()
        note = row["note"].strip()
        try:
            name_first = int(row["name_first"])
            tested = int(row["tested"])
        except ValueError as exc:
            errors.append(f"sql: {lang}: bad numeric value: {exc}")
            continue
        if family not in PARSERS:
            errors.append(f"sql: {lang}: family={family!r} (want 'brace' or 'indent')")
        if parser not in PARSERS:
            errors.append(f"sql: {lang}: parser={parser!r} (want 'brace' or 'indent')")
        elif family in PARSERS and parser != family:
            errors.append(f"sql: {lang}: parser={parser!r} does not match family={family!r}")
        if name_first not in (0, 1):
            errors.append(f"sql: {lang}: name_first={name_first} (want 0 or 1)")
        if tested not in (0, 1):
            errors.append(f"sql: {lang}: tested={tested} (want 0 or 1)")
        expected_sample = ""
        if lang in SAMPLE_EXT:
            expected_sample = f"samples/tree_sample.{SAMPLE_EXT[lang]}"
        if tested == 1:
            if not parser:
                errors.append(f"sql: {lang}: tested=1 needs a non-empty parser")
            if not sample:
                errors.append(f"sql: {lang}: tested=1 needs a non-empty sample")
            elif sample != expected_sample:
                errors.append(f"sql: {lang}: sample={sample!r} (want {expected_sample!r})")
            elif not (SAMPLE_ROOT / sample).is_file():
                errors.append(f"sql: {lang}: sample file not found: {SAMPLE_ROOT / sample}")
        else:
            if not note:
                errors.append(f"sql: {lang}: tested=0 needs a non-empty note")
            if sample and sample != expected_sample:
                errors.append(f"sql: {lang}: sample={sample!r} "
                              f"(want {expected_sample!r} or '')")
        if not parser:
            errors.append(f"sql: {lang}: parser is empty")
        if lang not in LANGS:
            errors.append(f"sql: unknown language {lang!r}")
        if lang in rows:
            errors.append(f"sql: duplicate language {lang!r}")
        rows[lang] = {"family": family, "name_first": name_first, "parser": parser,
                      "tested": tested, "sample": sample, "note": note}
    if not rows:
        errors.append("sql: no tree_languages seed rows")
    return rows


def compare(kdb: dict[str, dict], sql: dict[str, dict], errors: list[str]) -> None:
    if len(kdb) != len(LANGS):
        errors.append(f"kdb: expected {len(LANGS)} languages, parsed {len(kdb)}")
    if len(sql) != len(LANGS):
        errors.append(f"sql: expected {len(LANGS)} seeds, parsed {len(sql)}")
    for lang in LANGS:
        if lang not in kdb:
            errors.append(f"{lang}: missing in kdb")
        if lang not in sql:
            errors.append(f"{lang}: missing in sql")
    for lang in sorted(set(kdb) | set(sql)):
        if lang not in kdb or lang not in sql:
            continue
        expected_family = FAMILY_NAME.get(kdb[lang]["family"], str(kdb[lang]["family"]))
        if expected_family != sql[lang]["family"]:
            errors.append(f"{lang}: family mismatch kdb={expected_family} "
                          f"sql={sql[lang]['family']}")
        if kdb[lang]["name_first"] != sql[lang]["name_first"]:
            errors.append(f"{lang}: name_first mismatch kdb={kdb[lang]['name_first']} "
                          f"sql={sql[lang]['name_first']}")


def main() -> int:
    errors: list[str] = []
    kdb = parse_kdb(errors)
    sql = parse_sql(errors)
    compare(kdb, sql, errors)
    if errors:
        for err in errors:
            print(f"tree_languages_error: {err}")
        return 1
    print(f"tree_languages_check=ok languages={len(kdb)} sql={SQL.name} kdb={KDB.name}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
