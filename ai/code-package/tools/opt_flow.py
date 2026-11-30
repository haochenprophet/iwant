#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""opt_flow.py - one-shot tree -> opt -> opt_run import -> trend pipeline (P87).

The manual flow spans three tools and three environment values:

    tree_opt.py --cli code_cli.exe --src a.cpp --kdb cpp.kdb --kind Function --name add --span 3
    set CODE_OPT_RANGE=4:6
    opt_stats_import.py --cli code_cli.exe --src a.cpp --kdb cpp.kdb --source a.cpp --sql out.sql
    opt_trend.py --sql out.sql

This script chains them and prints one summary line:

    opt_flow=ok line=4..6 folded=1 nodes=13..11 rules=all sql=...\\a.cpp.opt_run.sql trend_runs=1

Step 1 runs tree_opt.py and parses `tree_opt=ok line=A..B`, the `opt_stats`
counters (folded/nodes_before/nodes_after) and the `rules=` label.
Step 2 runs opt_stats_import.py with CODE_OPT_RANGE=A:B (and CODE_OPT_RULES
when --rules is given) to snapshot opt into <sql-dir>/<src-basename>.opt_run.sql,
then parses `opt_stats_import=ok ... folded=F`; F must equal step 1's folded.
Step 3 runs opt_trend.py on that SQL snapshot and parses `opt_trend=ok runs=N`.

The SQL snapshot defaults to the system TEMP directory, so a plain run leaves
the repository untouched. Any failure prints one line

    opt_flow_error: step=<tree_opt|opt_stats_import|opt_trend> exit=N: <digest>

and exits 1 (child timeout -> exit 124, child can not run -> exit 127). The
digest is the first Error line of the failed child, else its first non-empty
line. Only the standard library, Python 3.8+, no shell.
"""
from __future__ import annotations

import argparse
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")

TIMEOUT_SECONDS = 120
TIMEOUT_EXIT = 124
OS_ERROR_EXIT = 127
DIGEST_LIMIT = 300
STEP_TREE = "tree_opt"
STEP_IMPORT = "opt_stats_import"
STEP_TREND = "opt_trend"
TOOL_DIR = Path(__file__).resolve().parent
PYTHON = sys.executable or "python"
RANGE_RE = re.compile(r"\bline=(\d+)\.\.(\d+)\b")
RULES_RE = re.compile(r"\brules=(\S+)")


class StepError(Exception):
    """One failed pipeline step; main() prints it as opt_flow_error and exits 1."""

    def __init__(self, step: str, exit_code: int, digest: str) -> None:
        super().__init__(digest)
        self.step = step
        self.exit_code = exit_code
        self.digest = digest


def _fail(step: str, exit_code: int, digest: str) -> int:
    print("opt_flow_error: step=%s exit=%d: %s" % (step, exit_code, digest))
    return 1


def _text(proc: subprocess.CompletedProcess) -> str:
    return (proc.stdout or "") + (proc.stderr or "")


def _digest(proc: subprocess.CompletedProcess) -> str:
    """First Error line of a failed child, else its first non-empty line."""
    lines = [line.strip() for line in _text(proc).splitlines() if line.strip()]
    for line in lines:
        if "error:" in line.lower():
            return line[:DIGEST_LIMIT]
    return lines[0][:DIGEST_LIMIT] if lines else "<no output>"


def _child(step: str, cmd: list[str],
           env: dict[str, str] | None = None) -> subprocess.CompletedProcess:
    """Run one pipeline tool without a shell; convert OSError/timeout to StepError."""
    try:
        return subprocess.run(
            cmd,
            capture_output=True,
            text=True,
            encoding="utf-8",
            errors="replace",
            timeout=TIMEOUT_SECONDS,
            env=env,
        )
    except subprocess.TimeoutExpired:
        raise StepError(step, TIMEOUT_EXIT, "timeout after %ds" % TIMEOUT_SECONDS)
    except OSError as exc:
        raise StepError(step, OS_ERROR_EXIT, "can not run %s: %s" % (cmd[0], exc))


def _check(step: str, proc: subprocess.CompletedProcess) -> None:
    if proc.returncode != 0:
        raise StepError(step, proc.returncode, _digest(proc))


def _tool(step: str, name: str) -> Path:
    """Same-directory tool entry point, e.g. tree_opt.py."""
    path = TOOL_DIR / (name + ".py")
    if not path.is_file():
        raise StepError(step, OS_ERROR_EXIT, "tool not found: %s" % path)
    return path


def _find_line(text: str, prefix: str) -> str:
    for line in text.splitlines():
        stripped = line.strip()
        if stripped.startswith(prefix):
            return stripped
    return ""


def _int_value(line: str, key: str) -> int | None:
    match = re.search(r"\b%s=(-?\d+)\b" % re.escape(key), line)
    return int(match.group(1)) if match else None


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
    names = [part.strip() for part in text.split(",") if part.strip()]
    if not names:
        raise argparse.ArgumentTypeError("empty rule list: %r" % text)
    return ",".join(names)


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        description="one-shot tree -> opt -> opt_run import -> trend pipeline",
        epilog="example: opt_flow.py --cli code_cli.exe --src a.cpp --kdb cpp.kdb "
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
    parser.add_argument("--sql-dir", default=None,
                        help="directory for the opt_run SQL snapshot (default: system TEMP)")
    return parser


def _pipeline(args: argparse.Namespace) -> int:
    #P87 step 1: tree_find + opt through tree_opt.py; it prints the range,
    #the opt counters and the rule label this pipeline has to reproduce.
    tree_tool = _tool(STEP_TREE, "tree_opt")
    tree_cmd = [PYTHON, str(tree_tool), "--cli", args.cli, "--src", args.src,
                "--kdb", args.kdb, "--kind", args.kind, "--span", str(args.span)]
    if args.name:
        tree_cmd.extend(["--name", args.name])
    if args.rules:
        tree_cmd.extend(["--rules", args.rules])
    tree_proc = _child(STEP_TREE, tree_cmd)
    _check(STEP_TREE, tree_proc)
    tree_text = _text(tree_proc)

    ok_line = _find_line(tree_text, "tree_opt=ok ")
    range_match = RANGE_RE.search(ok_line)
    if not range_match:
        raise StepError(STEP_TREE, 1, "tree_opt=ok line incomplete: %s"
                        % (ok_line or "<missing>")[:DIGEST_LIMIT])
    first = int(range_match.group(1))
    last = int(range_match.group(2))
    rules_match = RULES_RE.search(ok_line)
    rules_label = rules_match.group(1) if rules_match else (args.rules or "all")

    stats_line = _find_line(tree_text, "opt_stats ")
    folded_tree = _int_value(stats_line, "folded")
    nodes_before = _int_value(stats_line, "nodes_before")
    nodes_after = _int_value(stats_line, "nodes_after")
    if folded_tree is None or nodes_before is None or nodes_after is None:
        raise StepError(STEP_TREE, 1, "opt_stats line incomplete: %s"
                        % (stats_line or "<missing>")[:DIGEST_LIMIT])

    #P87 step 2: re-run opt through opt_stats_import.py on the same range and
    #snapshot it as idempotent opt_run SQL. The child environment mirrors
    #tree_opt.py: CODE_OPT_RANGE always, CODE_OPT_RULES only with --rules, and
    #inherited rule env dropped when no rules were requested.
    import_tool = _tool(STEP_IMPORT, "opt_stats_import")
    sql_dir = Path(args.sql_dir).expanduser() if args.sql_dir else Path(tempfile.gettempdir())
    try:
        sql_dir.mkdir(parents=True, exist_ok=True)
    except OSError as exc:
        raise StepError(STEP_IMPORT, 1, "can not create sql dir %s: %s" % (sql_dir, exc))
    source = Path(args.src).name
    sql_path = sql_dir / (source + ".opt_run.sql")
    env = dict(os.environ)
    env["CODE_OPT_RANGE"] = "%d:%d" % (first, last)
    if args.rules:
        env["CODE_OPT_RULES"] = args.rules
    else:
        env.pop("CODE_OPT_RULES", None)
        env.pop("CODE_OPT_RULE_FILE", None)
    import_cmd = [PYTHON, str(import_tool), "--cli", args.cli, "--src", args.src,
                  "--kdb", args.kdb, "--source", source, "--sql", str(sql_path)]
    import_proc = _child(STEP_IMPORT, import_cmd, env)
    _check(STEP_IMPORT, import_proc)
    import_line = _find_line(_text(import_proc), "opt_stats_import=ok ")
    folded = _int_value(import_line, "folded")
    if folded is None:
        raise StepError(STEP_IMPORT, 1, "opt_stats_import=ok line incomplete: %s"
                        % (import_line or "<missing>")[:DIGEST_LIMIT])
    if folded != folded_tree:
        raise StepError(STEP_IMPORT, 1, "folded mismatch tree_opt=%d opt_stats_import=%d"
                        % (folded_tree, folded))

    #P87 step 3: aggregate the fresh SQL snapshot into a one-run trend report.
    trend_tool = _tool(STEP_TREND, "opt_trend")
    trend_cmd = [PYTHON, str(trend_tool), "--sql", str(sql_path)]
    trend_proc = _child(STEP_TREND, trend_cmd)
    _check(STEP_TREND, trend_proc)
    trend_line = _find_line(_text(trend_proc), "opt_trend=ok ")
    runs = _int_value(trend_line, "runs")
    if runs is None:
        raise StepError(STEP_TREND, 1, "opt_trend=ok line incomplete: %s"
                        % (trend_line or "<missing>")[:DIGEST_LIMIT])

    print("opt_flow=ok line=%d..%d folded=%d nodes=%d..%d rules=%s sql=%s trend_runs=%d"
          % (first, last, folded, nodes_before, nodes_after, rules_label, sql_path, runs))
    return 0


def main(argv: list[str] | None = None) -> int:
    args = build_parser().parse_args(argv)
    try:
        return _pipeline(args)
    except StepError as exc:
        return _fail(exc.step, exc.exit_code, exc.digest)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
