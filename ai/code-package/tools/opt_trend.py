#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""opt_trend.py - aggregate P82 opt_run SQL snapshots into a trend report (P84).

Consumes the idempotent SQL files written by opt_stats_import.py:

    INSERT INTO `opt_run` (`source`,...,`collected_at`) VALUES
      ('optimize.cpp','const_fold=1 ...',1,1,2,0,23,11,0,0,0,0,CURRENT_TIMESTAMP)
    ON DUPLICATE KEY UPDATE ...;

Every VALUES tuple is one optimizer run. The report keeps the file order and
does not merge duplicate `source` labels (one line per run):

    opt_trend_run source=optimize.cpp folded=1 identities=2 removed=1 nodes=23..11 range=0:0 skipped=0 errors=0
    opt_trend=ok runs=1 folded_total=1 nodes_before_total=23 nodes_after_total=11 nodes_reduced=12 errors_total=0

`--json` prints one machine readable object instead of the text report.

Errors print one "opt_trend_error: ..." line and exit 1: a missing file, an
unreadable/invalid file, a VALUES row that does not have the 13 P82 fields,
or a file without any opt_run INSERT row.
Only the standard library, Python 3.8+, UTF-8.
"""
from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path

if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")

TABLE = "opt_run"
# P82 fixed VALUES order (13 data columns, the surrogate `id` is never imported).
RUN_COLUMNS = (
    "source", "rule_set",
    "folded", "if_removed", "identities", "dead_removed",
    "nodes_before", "nodes_after", "parse_errors",
    "range_first", "range_last", "skipped",
    "collected_at",
)
TEXT_COLUMNS = ("source", "rule_set")
JSON_SCHEMA = "opt_trend/1"
INSERT_MODIFIERS = ("low_priority", "delayed", "high_priority", "ignore")
INT32_MIN = -(2 ** 31)
INT32_MAX = 2 ** 31 - 1
# MySQL backslash escapes used by the importer ('' is handled before this map).
ESCAPES = {
    "0": "\0", "b": "\b", "n": "\n", "r": "\r", "t": "\t",
    "Z": "\x1a", "\\": "\\", "'": "'", '"': '"',
}


class SqlError(Exception):
    """A file that does not look like a P82 opt_run SQL snapshot."""


def _error(message: str) -> int:
    print("opt_trend_error: " + message)
    return 1


def _scan_string(text: str, start: int) -> tuple[str, int]:
    """Decode a '...' literal: '' -> ', backslash escapes -> MySQL chars."""
    index = start + 1
    size = len(text)
    parts = []
    while index < size:
        char = text[index]
        if char == "'":
            if index + 1 < size and text[index + 1] == "'":
                parts.append("'")
                index += 2
                continue
            return "".join(parts), index + 1
        if char == "\\" and index + 1 < size:
            following = text[index + 1]
            parts.append(ESCAPES.get(following, following))
            index += 2
            continue
        parts.append(char)
        index += 1
    raise SqlError("unterminated string literal")


def _scan_quoted_ident(text: str, start: int) -> tuple[str, int]:
    """Decode a `...` identifier: `` -> `."""
    index = start + 1
    size = len(text)
    parts = []
    while index < size:
        char = text[index]
        if char == "`":
            if index + 1 < size and text[index + 1] == "`":
                parts.append("`")
                index += 2
                continue
            return "".join(parts), index + 1
        parts.append(char)
        index += 1
    raise SqlError("unterminated `quoted` identifier")


def _scan_number(text: str, start: int) -> tuple[str, int]:
    size = len(text)
    index = start
    if text[index] in "+-":
        index += 1
    while index < size and text[index].isdigit():
        index += 1
    if index < size and text[index] == ".":
        index += 1
        while index < size and text[index].isdigit():
            index += 1
    return text[start:index], index


def tokenize_sql(text: str) -> list[tuple[str, str]]:
    """Tokenize the tiny SQL subset P82 emits: comments, strings, numbers, words, () ,;.`"""
    tokens = []
    index = 0
    size = len(text)
    while index < size:
        char = text[index]
        if char in " \t\r\n\f\v":
            index += 1
            continue
        if char == "-" and index + 1 < size and text[index + 1] == "-":
            end = text.find("\n", index + 2)
            index = size if end < 0 else end + 1
            continue
        if char == "/" and index + 1 < size and text[index + 1] == "*":
            end = text.find("*/", index + 2)
            if end < 0:
                raise SqlError("unterminated /* comment")
            index = end + 2
            continue
        if char == "'":
            value, index = _scan_string(text, index)
            tokens.append(("str", value))
            continue
        if char == "`":
            value, index = _scan_quoted_ident(text, index)
            tokens.append(("ident", value))
            continue
        if char.isdigit() or (char in "+-" and index + 1 < size and text[index + 1].isdigit()):
            value, index = _scan_number(text, index)
            tokens.append(("num", value))
            continue
        if char.isalpha() or char == "_":
            begin = index
            while index < size and (text[index].isalnum() or text[index] == "_"):
                index += 1
            tokens.append(("ident", text[begin:index]))
            continue
        # Any other character (e.g. '=' in the ignored ON DUPLICATE segment)
        # is a punctuation token: the INSERT parser decides whether it is legal.
        tokens.append(("punct", char))
        index += 1
    return tokens


def _is_word(token: tuple[str, str], word: str) -> bool:
    return token[0] == "ident" and token[1].lower() == word


def _skip_statement(tokens: list[tuple[str, str]], start: int) -> int:
    """Return the index after the next ';' (or EOF): drops ON DUPLICATE ..."""
    total = len(tokens)
    index = start
    while index < total and tokens[index] != ("punct", ";"):
        index += 1
    return index + 1 if index < total else total


def _read_qualified_name(tokens: list[tuple[str, str]], start: int) -> tuple[str, int]:
    """Read [db.]table and return (last name component, next index)."""
    total = len(tokens)
    index = start
    if index >= total or tokens[index][0] != "ident":
        raise SqlError("table name expected")
    name = tokens[index][1]
    index += 1
    while (index + 1 < total and tokens[index] == ("punct", ".")
           and tokens[index + 1][0] == "ident"):
        name = tokens[index + 1][1]
        index += 2
    return name, index


def _read_paren(tokens: list[tuple[str, str]], start: int) -> tuple[list[list[tuple[str, str]]], int]:
    """Read a parenthesised list as top-level comma separated token atoms."""
    total = len(tokens)
    index = start + 1
    depth = 0
    atoms: list[list[tuple[str, str]]] = []
    current: list[tuple[str, str]] = []
    while index < total:
        token = tokens[index]
        if token[0] == "punct":
            if token[1] == "(":
                depth += 1
                current.append(token)
                index += 1
                continue
            if token[1] == ")":
                if depth == 0:
                    atoms.append(current)
                    return atoms, index + 1
                depth -= 1
                current.append(token)
                index += 1
                continue
            if token[1] == "," and depth == 0:
                atoms.append(current)
                current = []
                index += 1
                continue
        current.append(token)
        index += 1
    raise SqlError("unterminated parenthesised list")


def _atom_text(atom: list[tuple[str, str]], name: str) -> str:
    """Render one VALUES atom for messages and for collected_at."""
    if not atom:
        raise SqlError("%s: empty value" % name)
    if len(atom) == 1:
        return atom[0][1]
    return " ".join(token[1] for token in atom)


def _atom_string(atom: list[tuple[str, str]], name: str) -> str:
    if len(atom) == 1 and atom[0][0] == "str":
        return atom[0][1]
    raise SqlError("%s: expected a single-quoted string, got %r" % (name, _atom_text(atom, name)[:60]))


def _atom_int(atom: list[tuple[str, str]], name: str) -> int:
    if len(atom) != 1 or atom[0][0] not in ("num", "str"):
        raise SqlError("%s: expected an integer, got %r" % (name, _atom_text(atom, name)[:60]))
    raw = atom[0][1]
    try:
        value = int(raw, 10)
    except ValueError:
        raise SqlError("%s: not an integer: %r" % (name, raw[:60]))
    if value < INT32_MIN or value > INT32_MAX:
        raise SqlError("%s: integer out of INT range: %s" % (name, raw[:60]))
    return value


def _make_run(atoms: list[list[tuple[str, str]]]) -> dict:
    """Build one run dict from the 13 VALUES atoms."""
    if len(atoms) != len(RUN_COLUMNS):
        raise SqlError("VALUES row has %d fields, expected %d" % (len(atoms), len(RUN_COLUMNS)))
    run = {}
    for name, atom in zip(RUN_COLUMNS, atoms):
        if name in TEXT_COLUMNS:
            run[name] = _atom_string(atom, name)
        elif name == "collected_at":
            run[name] = _atom_text(atom, name)
        else:
            run[name] = _atom_int(atom, name)
    return run


def _parse_insert(tokens: list[tuple[str, str]], start: int,
                  rows: list[dict]) -> int:
    """Parse one INSERT; returns the index after its terminating ';'."""
    total = len(tokens)
    index = start + 1
    while index < total and tokens[index][0] == "ident" and tokens[index][1].lower() in INSERT_MODIFIERS:
        index += 1
    if index >= total or not _is_word(tokens[index], "into"):
        raise SqlError("INSERT without INTO keyword")
    index += 1
    table, index = _read_qualified_name(tokens, index)
    if table.lower() != TABLE:
        return _skip_statement(tokens, index)
    if index < total and tokens[index] == ("punct", "("):
        atoms, index = _read_paren(tokens, index)
        if len(atoms) != len(RUN_COLUMNS):
            raise SqlError("opt_run column list has %d fields, expected %d"
                           % (len(atoms), len(RUN_COLUMNS)))
        for atom, expected in zip(atoms, RUN_COLUMNS):
            if len(atom) != 1 or atom[0][0] != "ident" or atom[0][1].lower() != expected:
                raise SqlError("opt_run column list mismatch at %s" % expected)
    if index >= total or not _is_word(tokens[index], "values"):
        raise SqlError("INSERT without VALUES")
    index += 1
    while True:
        if index >= total or tokens[index] != ("punct", "("):
            raise SqlError("VALUES tuple expected")
        atoms, index = _read_paren(tokens, index)
        rows.append(_make_run(atoms))
        if index < total and tokens[index] == ("punct", ","):
            index += 1
            continue
        break
    return _skip_statement(tokens, index)


def parse_sql_rows(text: str) -> list[dict]:
    """Parse every opt_run INSERT row of one SQL snapshot (file order)."""
    tokens = tokenize_sql(text)
    rows: list[dict] = []
    index = 0
    total = len(tokens)
    while index < total:
        token = tokens[index]
        if token[0] == "ident" and token[1].lower() == "insert":
            index = _parse_insert(tokens, index, rows)
            continue
        index += 1
    return rows


def load_file(path: Path) -> tuple[list[dict] | None, str | None]:
    """Return (runs, None) on success or (None, message) for opt_trend_error."""
    if not path.is_file():
        return None, "missing sql file %s" % path
    try:
        text = path.read_text(encoding="utf-8-sig")
    except UnicodeDecodeError as exc:
        return None, "%s: not valid UTF-8 (%s)" % (path, exc)
    except OSError as exc:
        return None, "can not read %s: %s" % (path, exc)
    try:
        rows = parse_sql_rows(text)
    except SqlError as exc:
        return None, "%s: %s" % (path, exc)
    if not rows:
        return None, "no opt_run INSERT rows in %s" % path
    return rows, None


def collect_totals(runs: list[dict]) -> dict:
    before = sum(run["nodes_before"] for run in runs)
    after = sum(run["nodes_after"] for run in runs)
    return {
        "runs": len(runs),
        "folded_total": sum(run["folded"] for run in runs),
        "nodes_before_total": before,
        "nodes_after_total": after,
        "nodes_reduced": before - after,
        "errors_total": sum(run["parse_errors"] for run in runs),
    }


def report_text(runs: list[dict], totals: dict) -> None:
    for run in runs:
        removed = run["if_removed"] + run["dead_removed"]
        print("opt_trend_run source=%s folded=%d identities=%d removed=%d "
              "nodes=%d..%d range=%d:%d skipped=%d errors=%d"
              % (run["source"], run["folded"], run["identities"], removed,
                 run["nodes_before"], run["nodes_after"],
                 run["range_first"], run["range_last"], run["skipped"],
                 run["parse_errors"]))
    print("opt_trend=ok runs=%d folded_total=%d nodes_before_total=%d "
          "nodes_after_total=%d nodes_reduced=%d errors_total=%d"
          % (totals["runs"], totals["folded_total"], totals["nodes_before_total"],
             totals["nodes_after_total"], totals["nodes_reduced"],
             totals["errors_total"]))


def report_json(paths: list[Path], runs: list[dict], totals: dict) -> int:
    payload = {
        "schema": JSON_SCHEMA,
        "sql": [str(path) for path in paths],
        "runs": runs,
        "totals": totals,
    }
    try:
        text = json.dumps(payload, ensure_ascii=False)
    except (TypeError, ValueError) as exc:
        return _error("can not encode JSON: %s" % exc)
    print(text)
    return 0


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        description="summarize P82 opt_run SQL snapshots into a trend report",
        epilog="example: opt_trend.py --sql \"a.sql,b.sql\" [--json]")
    parser.add_argument("--sql", required=True,
                        help="comma separated opt_run SQL files written by opt_stats_import.py")
    parser.add_argument("--json", action="store_true",
                        help="print one machine readable JSON object instead of text lines")
    return parser


def main(argv: list[str] | None = None) -> int:
    args = build_parser().parse_args(argv)
    items = [part.strip() for part in args.sql.split(",")]
    paths = [Path(item) for item in items if item]
    if not paths:
        return _error("empty --sql")
    if len(paths) != len(items):
        return _error("empty path in --sql: %r" % args.sql)

    runs: list[dict] = []
    for path in paths:
        rows, message = load_file(path)
        if message is not None:
            return _error(message)
        runs.extend(rows)
    totals = collect_totals(runs)
    if args.json:
        return report_json(paths, runs, totals)
    report_text(runs, totals)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
