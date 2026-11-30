#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""tree_opt.py - one-shot code tree -> opt pipeline for code_cli (P78/P86).

The manual flow needs two commands and environment variables:

    code_cli.exe tree_find <src> <kdb> <kind> [name]   # read line=N
    set CODE_OPT_RANGE=<N>:<N+span-1>
    set CODE_OPT_RULES=<rule>[,<rule>...]              # optional, default all
    code_cli.exe opt <src> <kdb>

This script runs both steps: it resolves the tree node with tree_find, parses
the first line=N, sets CODE_OPT_RANGE="N:N+span-1" and (when --rules is given)
CODE_OPT_RULES="<rules>" in a copy of the current environment and runs opt, then
prints the tree_match line, a tree_opt=ok summary and the opt_stats/opt_rules/
opt_range lines produced by the optimizer.

Example:
    python ai/code-package/tools/tree_opt.py
        --cli ai/code-package/validation/code_cli.exe
        --src ai/code-package/validation/samples/opt_range.cpp
        --kdb ai/code-package/validation/knowledge/cpp.kdb
        --kind Function --name inside --span 3 --rules const_fold

Output:
    tree_match index=3 path=Module module/Function inside line=4 type=int
    tree_opt=ok line=4..6 kind=Function name=inside rules=const_fold
    opt_stats folded=1 ...
    opt_rules const_fold=1 mul_one=0 ...
    opt_range first=4 last=6 skipped=0
    tree_opt_json=%TEMP%\\x.json                       # only with --json

--json PATH writes one line of machine readable JSON (schema=tree_opt/1) with
the resolved line range, the opt_stats counters and the rules label; the same
values are echoed in the text lines above. A failed run (no match / opt error)
writes no file and keeps its usual exit code 1; a write error prints one
"tree_opt_error: can not write json:<path>" line and exits 1.

Without --rules the inherited CODE_OPT_RULES/CODE_OPT_RULE_FILE are removed from
the child environment, so the summary ("rules=all") states what opt really does.
An unknown rule name is rejected by opt itself ("Error:unknown opt rule:<name>").

Errors print one "tree_opt_error: ..." line plus a CLI digest and exit 1.
Only the standard library, Python 3.8+, no shell.
"""
from __future__ import annotations

import argparse
import json
import os
import re
import subprocess
import sys

if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")

TIMEOUT_SECONDS = 120
INT_MAX = 2147483647
JSON_SCHEMA = "tree_opt/1"
LINE_RE = re.compile(r"\bline=(\d+)")
KEEP_OPT_PREFIXES = ("opt_stats", "opt_range", "opt_rules")


def _error(message: str) -> int:
    print("tree_opt_error: " + message)
    return 1


def _text(proc: subprocess.CompletedProcess) -> str:
    return (proc.stdout or "") + (proc.stderr or "")


def _summarize(proc: subprocess.CompletedProcess, limit: int = 400) -> str:
    """One-line digest of a CLI run: first error line (if any) + opt stats lines."""
    lines = [line.strip() for line in _text(proc).splitlines() if line.strip()]
    picked = []
    if lines and lines[0].startswith("error:"):
        picked.append(lines[0])
    stats = [line for line in lines if line.startswith(KEEP_OPT_PREFIXES)]
    if not stats:
        stats = lines[-2:]
    for line in stats:
        if line not in picked:
            picked.append(line)
    summary = " | ".join(picked) if picked else "<no output>"
    if len(summary) > limit:
        summary = summary[:limit - 3] + "..."
    return summary


def _first_error(proc: subprocess.CompletedProcess) -> str:
    """First CLI error line, e.g. "Error:unknown opt rule:bogus"."""
    for line in _text(proc).splitlines():
        stripped = line.strip()
        if stripped.lower().startswith("error:"):
            return stripped
    return ""


def _run(cli: str, args: list[str], env: dict | None = None) -> subprocess.CompletedProcess | None:
    """Run code_cli without a shell; on timeout/OS error print tree_opt_error."""
    try:
        return subprocess.run(
            [cli] + args,
            capture_output=True,
            text=True,
            errors="replace",
            timeout=TIMEOUT_SECONDS,
            env=env,
        )
    except subprocess.TimeoutExpired:
        _error("cli timeout after %ds: %s" % (TIMEOUT_SECONDS, " ".join([cli] + args)))
    except OSError as exc:
        _error("cannot run cli %s: %s" % (cli, exc))
    return None


def _positive_int(text: str) -> int:
    try:
        value = int(text, 10)
    except ValueError:
        raise argparse.ArgumentTypeError("not an integer: %r" % text)
    if value < 1:
        raise argparse.ArgumentTypeError("must be >= 1: %r" % text)
    return value


def _rules_text(text: str) -> str:
    """Normalize --rules into a comma separated list without blanks."""
    names = [part.strip() for part in text.split(",")]
    names = [part for part in names if part]
    if not names:
        raise argparse.ArgumentTypeError("empty rule list: %r" % text)
    return ",".join(names)


def _stat_int(text: str, key: str) -> int:
    """Read one opt_stats counter (folded/nodes_before/nodes_after); 0 if absent."""
    match = re.search(r"\b%s=(-?\d+)" % re.escape(key), text)
    return int(match.group(1)) if match else 0


def _json_payload(first: int, last: int, kind: str, name: str, rules: str,
                  optimized: subprocess.CompletedProcess, source: str) -> dict:
    """Build the tree_opt/1 object; unparsed counters stay 0 so JSON is always valid."""
    text = optimized.stdout or ""
    return {
        "schema": JSON_SCHEMA,
        "line": [first, last],
        "kind": kind,
        "name": name,
        "rules": rules,
        "folded": _stat_int(text, "folded"),
        "nodes_before": _stat_int(text, "nodes_before"),
        "nodes_after": _stat_int(text, "nodes_after"),
        "range_first": first,
        "range_last": last,
        "file": source,
    }


def _write_json(path: str, payload: dict) -> bool:
    """Write one UTF-8 JSON line; on failure print tree_opt_error and return False."""
    try:
        text = json.dumps(payload, ensure_ascii=False, separators=(",", ":"))
    except (TypeError, ValueError):
        _error("can not encode json:%s" % path)
        return False
    try:
        with open(path, "w", encoding="utf-8", newline="\n") as handle:
            handle.write(text + "\n")
    except (OSError, UnicodeError):
        _error("can not write json:%s" % path)
        return False
    print("tree_opt_json=%s" % path)
    return True


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        description="find a code tree node with tree_find, then run opt on its line range",
        epilog="example: tree_opt.py --cli code_cli.exe --src a.cpp --kdb cpp.kdb "
               "--kind Function --name add --span 3 --rules const_fold")
    parser.add_argument("--cli", required=True, help="code_cli executable path")
    parser.add_argument("--src", required=True, help="source file")
    parser.add_argument("--kdb", required=True, help="language knowledge base (.kdb)")
    parser.add_argument("--kind", required=True,
                        help="tree node kind, e.g. Function|Variable|Class|Constructor")
    parser.add_argument("--name", default=None,
                        help="optional node name (tree_find: exact then contains)")
    parser.add_argument("--span", type=_positive_int, default=1,
                        help="line span from the matched line, default 1")
    parser.add_argument("--rules", type=_rules_text, default=None, metavar="R1,R2,...",
                        help="optional comma separated opt rule names passed as "
                             "CODE_OPT_RULES; default all rules")
    parser.add_argument("--json", default=None, metavar="PATH",
                        help="optional path for a one-line tree_opt/1 JSON result")
    return parser


def main(argv: list[str] | None = None) -> int:
    args = build_parser().parse_args(argv)
    for label, path in (("cli", args.cli), ("src", args.src), ("kdb", args.kdb)):
        if not os.path.isfile(path):
            return _error("%s not found: %s" % (label, path))

    name = args.name or ""
    find_args = ["tree_find", args.src, args.kdb, args.kind]
    if name:
        find_args.append(name)
    found = _run(args.cli, find_args)
    if found is None:
        return 1
    match = LINE_RE.search(_text(found)) if found.returncode == 0 else None
    line = int(match.group(1)) if match else 0
    if line < 1:
        code = _error("no match kind=%s name=%s" % (args.kind, name))
        print("tree_find_cli exit=%d output=%s" % (found.returncode, _summarize(found)))
        return code

    first = line
    last = line + args.span - 1
    if last > INT_MAX:
        return _error("range overflow line=%d span=%d" % (line, args.span))
    env = dict(os.environ)
    env["CODE_OPT_RANGE"] = "%d:%d" % (first, last)
    #P86: --rules exports CODE_OPT_RULES; without it drop inherited rule env so
    #the printed rules=all is what opt really applies. CODE_OPT_RULE_FILE is
    #also dropped: it would filter rules behind the summary's back.
    if args.rules:
        env["CODE_OPT_RULES"] = args.rules
        rules_label = args.rules
    else:
        env.pop("CODE_OPT_RULES", None)
        env.pop("CODE_OPT_RULE_FILE", None)
        rules_label = "all"
    optimized = _run(args.cli, ["opt", args.src, args.kdb], env)
    if optimized is None:
        return 1
    if optimized.returncode != 0:
        message = "opt failed exit=%d range=%d:%d" % (optimized.returncode, first, last)
        detail = _first_error(optimized)
        if detail:
            message += ": " + detail
        code = _error(message)
        print("tree_opt_cli exit=%d output=%s" % (optimized.returncode, _summarize(optimized)))
        return code

    for out_line in (found.stdout or "").splitlines():
        if out_line.startswith("tree_match"):
            print(out_line.rstrip())
    print("tree_opt=ok line=%d..%d kind=%s name=%s rules=%s"
          % (first, last, args.kind, name, rules_label))
    for out_line in (optimized.stdout or "").splitlines():
        if out_line.startswith(KEEP_OPT_PREFIXES):
            print(out_line.rstrip())
    #P88: --json keeps the text report untouched; the JSON file is written last,
    #after every failure path has already returned without creating it.
    if args.json:
        payload = _json_payload(first, last, args.kind, name, rules_label,
                                optimized, args.src)
        if not _write_json(args.json, payload):
            return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
