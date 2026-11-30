#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""opt_stats_import.py - run code_cli opt and emit idempotent opt_run SQL (P82)."""
from __future__ import annotations

import argparse
import subprocess
import sys
from pathlib import Path

if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")

# one row per source: `source` is the unique key, the other 12 columns are the snapshot
IMPORT_COLUMNS = (
    "source", "rule_set",
    "folded", "if_removed", "identities", "dead_removed",
    "nodes_before", "nodes_after", "parse_errors",
    "range_first", "range_last", "skipped",
    "collected_at",
)
# `source` never changes on upsert; every other snapshot column is refreshed.
UPDATE_COLUMNS = tuple(name for name in IMPORT_COLUMNS if name != "source")

STAT_KEYS = ("folded", "if_removed", "identities", "dead_removed",
             "nodes_before", "nodes_after", "parse_errors")
RANGE_KEYS = ("first", "last", "skipped")
RULE_LINE = "opt_rules"
STATS_LINE = "opt_stats"
RANGE_LINE = "opt_range"


def sql_text(text: str) -> str:
    """Quote text for a single-quoted MySQL literal (backslash and quote)."""
    return text.replace("\\", "\\\\").replace("'", "''").replace("\r", "\\r").replace("\n", "\\n")


def find_payload(lines: list[str], key: str) -> str | None:
    """Return the text after `key ` on the first matching CLI line, or None."""
    for line in lines:
        text = line.strip()
        if text == key:
            return ""
        if text.startswith(key + " "):
            return text[len(key) + 1:].strip()
    return None


def parse_int_pairs(payload: str, label: str, keys: tuple[str, ...]) -> dict[str, int] | None:
    values: dict[str, int] = {}
    for token in payload.split():
        if "=" not in token:
            print(f"opt_run_error: bad {label} token: {token[:80]}")
            return None
        name, raw = token.split("=", 1)
        if name in values:
            print(f"opt_run_error: duplicate {label} key: {name}")
            return None
        try:
            values[name] = int(raw, 10)
        except ValueError:
            print(f"opt_run_error: bad {label} value: {name}={raw[:40]}")
            return None
    for name in keys:
        if name not in values:
            print(f"opt_run_error: missing {label} key: {name}")
            return None
    return values


def first_summary(text: str) -> str:
    for line in text.splitlines():
        line = line.strip()
        if line:
            return line[:200]
    return ""


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description="run code_cli opt and import stats into opt_run SQL")
    parser.add_argument("--cli", required=True, help="path to code_cli.exe")
    parser.add_argument("--src", required=True, help="source file passed to the CLI")
    parser.add_argument("--kdb", required=True, help="knowledge base passed to the CLI")
    parser.add_argument("--source", default=None, help="unique label (default: src basename)")
    parser.add_argument("--sql", required=True, help="output SQL path")
    parser.add_argument("--unit", default="opt", help="CLI subcommand (default: opt)")
    args = parser.parse_args(argv)

    cli = Path(args.cli)
    src = Path(args.src)
    kdb = Path(args.kdb)
    for label, path in (("cli", cli), ("src", src), ("kdb", kdb)):
        if not path.is_file():
            print(f"opt_run_error: missing {label} {path}")
            return 1

    cli = cli.resolve()
    src = src.resolve()
    kdb = kdb.resolve()
    source = args.source if args.source is not None else src.name
    if not source.strip():
        print("opt_run_error: empty --source")
        return 1

    cmd = [str(cli), args.unit, str(src), str(kdb)]
    try:
        proc = subprocess.run(
            cmd, capture_output=True, text=True, encoding="utf-8",
            errors="replace", timeout=120,
        )
    except subprocess.TimeoutExpired:
        print(f"opt_run_error: {args.unit} timed out after 120s")
        return 1
    except OSError as exc:
        print(f"opt_run_error: can not run {cli}: {exc}")
        return 1

    output = (proc.stdout or "") + "\n" + (proc.stderr or "")
    if proc.returncode != 0:
        print(f"opt_run_error: opt failed exit={proc.returncode}")
        summary = first_summary(output)
        if summary:
            print(f"opt_run_error_detail: {summary}")
        return 1

    lines = output.splitlines()
    stats_payload = find_payload(lines, STATS_LINE)
    rules_payload = find_payload(lines, RULE_LINE)
    range_payload = find_payload(lines, RANGE_LINE)

    missing = [name for name, payload in
               ((STATS_LINE, stats_payload), (RULE_LINE, rules_payload), (RANGE_LINE, range_payload))
               if payload is None]
    if missing:
        print(f"opt_run_error: missing CLI line(s): {','.join(missing)}")
        return 1

    stats = parse_int_pairs(stats_payload, STATS_LINE, STAT_KEYS)
    if stats is None:
        return 1
    ranges = parse_int_pairs(range_payload, RANGE_LINE, RANGE_KEYS)
    if ranges is None:
        return 1

    rule_tokens: list[str] = []
    seen_rules: set[str] = set()
    for token in rules_payload.split():
        if "=" not in token:
            print(f"opt_run_error: bad {RULE_LINE} token: {token[:80]}")
            return 1
        name = token.split("=", 1)[0]
        if name in seen_rules:
            print(f"opt_run_error: duplicate {RULE_LINE} key: {name}")
            return 1
        seen_rules.add(name)
        rule_tokens.append(token)
    if not rule_tokens:
        print(f"opt_run_error: empty {RULE_LINE} line")
        return 1
    rule_set = " ".join(rule_tokens)
    if len(source) > 512:
        print(f"opt_run_error: source label too long ({len(source)} > 512)")
        return 1
    if len(rule_set) > 1024:
        print(f"opt_run_error: rule_set too long ({len(rule_set)} > 1024)")
        return 1

    values = [f"'{sql_text(source)}'", f"'{sql_text(rule_set)}'"]
    values += [str(stats[name]) for name in STAT_KEYS]
    values += [str(ranges[name]) for name in RANGE_KEYS]
    values.append("CURRENT_TIMESTAMP")

    insert_columns = ",".join(f"`{name}`" for name in IMPORT_COLUMNS)
    updates = ", ".join(f"`{name}`=VALUES(`{name}`)" for name in UPDATE_COLUMNS)
    sql_lines = [
        "-- generated by opt_stats_import.py (idempotent, unique key `source`)",
        f"-- unit={args.unit}",
        f"INSERT INTO `opt_run` ({insert_columns}) VALUES",
        "  (" + ",".join(values) + ")",
        f"ON DUPLICATE KEY UPDATE {updates};",
    ]
    out_path = Path(args.sql)
    try:
        with open(out_path, "w", encoding="utf-8", newline="\n") as fp:
            fp.write("\n".join(sql_lines) + "\n")
    except OSError as exc:
        print(f"opt_run_error: can not write {out_path}: {exc}")
        return 1

    print(f"opt_stats_import=ok source={source} folded={stats['folded']} "
          f"rules={len(rule_tokens)} sql={args.sql}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
