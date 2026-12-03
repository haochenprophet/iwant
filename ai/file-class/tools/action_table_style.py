#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""action_table_style.py - check the C/C++ writing rules of src/**/*_action.i.

The `.i` files are ordinary C++ translation-unit fragments: they are included by
exactly one `.cpp`. Two rules keep them readable and reusable:

  * the table is a plain aggregate initializer, so no preprocessor line may live
    inside the braces and no `#define` may live in the `.i` at all;
  * the `<PKG>_*_HELP` strings belong to `<pkg>_action.h`, so every translation
    unit that includes that header can reuse one copy instead of each `.cpp`
    inventing its own usage text.

Rules (errors):
  AT-01  exactly one `Action <name>[] = { ... };` table per file
  AT-02  no preprocessor directive between the table braces
  AT-03  the last row is the all-zero anchor `{ 0,0,EatcionRelation::none, ...`
  AT-04  a `<NAME>_ACTION_COUNT` macro follows the table and names that table
  AT-05  every row line starts with a TAB and ends with `},`
  AT-06  every row has the 6 Action fields (anchor may stop after 4)
  AT-07  no trailing whitespace, no space indentation
  AT-12  no two rows share the same CLI word (the second row is unreachable)
  AT-14  no `_HELP` macro in the `.i` - it belongs to `<pkg>_action.h`

Warnings (style, not build breaking):
  AT-08  a row uses ` ,` instead of `, `
  AT-09  the anchor is not preceded by the `//end:0 is the table end anchor` note

Usage (repository root):
    python ai/file-class/tools/action_table_style.py           # all tables
    python ai/file-class/tools/action_table_style.py --fix-align src/code/code_action.i
Exit code: 0 clean, 1 errors, 2 usage.
"""
from __future__ import annotations

import re
import sys
from pathlib import Path

if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")

ROOT = Path(__file__).resolve().parents[3]
SRC = ROOT / "src"

TABLE_RE = re.compile(r"(?m)^[ \t]*(?:static[ \t]+)?Action[ \t]+(\w+)\[\]\s*=\s*\{")


def split_fields(row: str) -> list:
    """Split one `{ a, b, ... },` initializer row into its top-level fields."""
    row = row.strip()
    if row.startswith("{"):
        row = row[1:]
    if row.endswith(","):
        row = row[:-1]
    if row.endswith("}"):
        row = row[:-1]
    row = row.strip()
    if not row:
        return []
    out = []
    cur = []
    depth = 0
    quote = None
    escape = False
    for ch in row:
        if escape:
            cur.append(ch)
            escape = False
            continue
        if quote:
            cur.append(ch)
            if ch == "\\":
                escape = True
            elif ch == quote:
                quote = None
            continue
        if ch in "\"'":
            quote = ch
            cur.append(ch)
        elif ch in "([{":
            depth += 1
            cur.append(ch)
        elif ch in ")]}":
            depth -= 1
            cur.append(ch)
        elif ch == "," and depth == 0:
            out.append("".join(cur).strip())
            cur = []
        else:
            cur.append(ch)
    tail = "".join(cur).strip()
    if tail:
        out.append(tail)
    return out


def table_body(lines: list, start: int) -> tuple:
    """Return (body_line_indexes, closing_line_index) for the table at `start`."""
    body = []
    for i in range(start + 1, len(lines)):
        text = lines[i].strip()
        if text.startswith("};"):
            return body, i
        body.append(i)
    return body, -1


def check_file(path: Path) -> tuple:
    errors = []
    warnings = []
    raw = path.read_text(encoding="utf-8", errors="replace")
    lines = raw.splitlines()
    try:
        rel = path.resolve().relative_to(ROOT).as_posix()
    except ValueError:
        rel = path.name

    tables = list(TABLE_RE.finditer(raw))
    if len(tables) != 1:
        errors.append(f"AT-01 {rel}: found {len(tables)} Action tables, expected 1")
        return errors, warnings

    table = TABLE_RE.search(raw)
    table_name = table.group(1)
    start_line = raw[: table.start()].count("\n")
    body, close = table_body(lines, start_line)
    if close < 0:
        errors.append(f"AT-01 {rel}: table `{table_name}` has no closing `}};`")
        return errors, warnings

    # AT-05 / AT-06 / AT-07 / AT-08 over the rows, ignoring blank lines and comments
    rows = []
    for i in body:
        text = lines[i]
        if not text.strip() or text.strip().startswith("//") or text.lstrip().startswith("#"):
            continue
        rows.append(i)
        if not text.startswith("\t"):
            errors.append(f"AT-05 {rel}:{i + 1}: row is not TAB indented")
        if text != text.rstrip():
            errors.append(f"AT-07 {rel}:{i + 1}: trailing whitespace")
        fields = split_fields(text)
        is_anchor = text.strip().startswith("{ 0") or text.strip().startswith("{0")
        if is_anchor:
            if len(fields) < 4:
                errors.append(f"AT-06 {rel}:{i + 1}: anchor has {len(fields)} fields, expected >=4")
        elif len(fields) != 6:
            errors.append(f"AT-06 {rel}:{i + 1}: {len(fields)} fields, expected 6")
        if " ," in text:
            warnings.append(f"AT-08 {rel}:{i + 1}: ` ,` should be `, `")

    # AT-02: no preprocessor directive inside the braces
    for i in body:
        if lines[i].lstrip().startswith("#"):
            errors.append(f"AT-02 {rel}:{i + 1}: preprocessor line inside the table: {lines[i].strip()}")

    # AT-03: anchor row last, zero class/action, EatcionRelation::none
    if not rows:
        errors.append(f"AT-03 {rel}: table has no rows")
    else:
        anchor = rows[-1]
        text = lines[anchor].strip()
        if not re.match(r"^\{\s*0\s*,\s*0\s*,\s*EatcionRelation::none\s*,", text):
            errors.append(
                f"AT-03 {rel}:{anchor + 1}: last row is not the all-zero anchor: {text}")
        prev = anchor - 1
        while prev > start_line and not lines[prev].strip():
            prev -= 1
        if "table end anchor" not in lines[prev]:
            warnings.append(f"AT-09 {rel}:{anchor + 1}: anchor has no `//end:0 is the table end anchor` note")

    # AT-12: two rows with the same CLI word - the second one is unreachable,
    # get_action() returns the first match (cmos rw/and used to duplicate write/dump).
    seen = {}
    for i in rows:
        fields = split_fields(lines[i])
        if len(fields) < 5:
            continue
        name = re.match(r'\(char\s*\*\)\s*"([^"]*)"', fields[4])
        if not name:
            continue
        word = name.group(1)
        if word in seen:
            errors.append(
                f"AT-12 {rel}:{i + 1}: CLI word `{word}` already used on line {seen[word]}")
        else:
            seen[word] = i + 1

    # AT-14: help text belongs to the package header, not to the single-TU .i
    # (a #define in the table used to split the array in two, and other .cpp
    # files could not reuse the strings).
    for i, text in enumerate(lines):
        if re.match(r"\s*#define\s+\w+_HELP\b", text):
            errors.append(
                f"AT-14 {rel}:{i + 1}: `_HELP` macro must live in {table_name}.h, not in the .i")

    # AT-04: count macro present after the table, named after the table
    tail = "\n".join(lines[close + 1:])
    count = re.search(r"#define\s+(\w+)_ACTION_COUNT\s+\(sizeof\((\w+)\)\s*/\s*sizeof\(Action\)\)", tail)
    if not count:
        errors.append(f"AT-04 {rel}: `{table_name.upper()}_ACTION_COUNT` macro missing after the table")
    elif count.group(2) != table_name:
        errors.append(
            f"AT-04 {rel}: COUNT macro uses `{count.group(2)}`, table is `{table_name}`")

    # AT-10 is retired: help macros must not be in the .i at all (AT-14).

    return errors, warnings


def align_file(path: Path) -> int:
    """Rewrite the rows of one table with the canonical 6-column layout."""
    lines = path.read_text(encoding="utf-8", errors="replace").splitlines()
    raw = "\n".join(lines)
    table = TABLE_RE.search(raw)
    if not table:
        print(f"align: no Action table in {path}")
        return 1
    start = raw[: table.start()].count("\n")
    body, _close = table_body(lines, start)
    row_indexes = [
        i for i in body
        if lines[i].strip() and not lines[i].strip().startswith("//")
        and not re.match(r"^\{\s*0\s*,", lines[i].strip())
    ]
    parsed = []
    for i in row_indexes:
        fields = split_fields(lines[i].strip().rstrip(","))
        parsed.append(fields)
    width = [0] * 6
    for fields in parsed:
        for k, value in enumerate(fields[:6]):
            width[k] = max(width[k], len(value))
    for pos, i in enumerate(row_indexes):
        fields = parsed[pos]
        cells = []
        for k, value in enumerate(fields[:6]):
            cells.append(value + ("," if k < len(fields) - 1 else ""))
        out = "\t{ "
        for k, cell in enumerate(cells):
            if k < len(cells) - 1:
                out += cell.ljust(width[k] + 1) + " "
            else:
                out += cell
        out += " },"
        lines[i] = out
    path.write_text("\n".join(lines) + ("\n" if raw.endswith("\n") else ""), encoding="utf-8")
    try:
        rel = path.resolve().relative_to(ROOT).as_posix()
    except ValueError:
        rel = path.name
    print(f"aligned: {rel} rows={len(row_indexes)}")
    return 0


def main(argv: list) -> int:
    if argv and argv[0] == "--fix-align":
        if len(argv) < 2:
            print("usage: action_table_style.py --fix-align <file> [...]")
            return 2
        rc = 0
        for name in argv[1:]:
            rc |= align_file(Path(name))
        return rc
    files = [Path(a) for a in argv] if argv else sorted(SRC.rglob("*_action.i"))
    if not files:
        print("no *_action.i under src/")
        return 1
    total_errors = 0
    total_warnings = 0
    for path in files:
        errors, warnings = check_file(path)
        for line in errors + warnings:
            print(line)
        total_errors += len(errors)
        total_warnings += len(warnings)
    print(f"tables={len(files)} errors={total_errors} warnings={total_warnings}")
    return 1 if total_errors else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
