#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""opt_flow.py - one-shot tree -> opt -> opt_run import -> trend pipeline (P87/P89/P90).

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

P89 batch mode: --batch-dir DIR (mutually exclusive with --src) runs the same
single-file pipeline once per file matching --glob (default *.cpp), sorted by
file name. Every file prints one line

    opt_flow_batch_file=<name> ok folded=F line=A..B kind=<kind>
    opt_flow_batch_file=<name> fail: <digest>

and a surviving batch ends with

    opt_flow_batch=ok files=N ok=K fail=F folded_total=.. nodes_reduced_total=..

--kind is still required with --src; in batch mode it is optional: without it
each file tries Function,Constructor,Destructor,Class,Struct,Interface,Variable
and keeps the first kind whose tree_find hits (no --name, first match line), so
mixed directories such as samples/optimize.cpp + samples/opt_range.cpp need no
extra flag. A failing file stops the batch by default (exit 1); with
--continue-on-error the batch keeps going, prints the summary, and exits 0 as
long as at least one file succeeded (all files failed still exits 1). An empty
match set prints `opt_flow_error: no files matched <glob> in <dir>` and exits 1.
Single-file mode keeps the P87 arguments, output and exit codes unchanged.

P90 JSON output: --json PATH (single-file or batch) writes one machine readable
object after the text report:

    {"schema":"opt_flow/1",
     "files":[{"file":"<src>","line":[A,B],"folded":F,"nodes_before":B,
               "nodes_after":A,"rules":"..."}],
     "totals":{"files":N,"ok":K,"fail":F,"folded":..,"nodes_reduced":..}}

Single-file mode writes one files[] entry. Batch mode writes one entry per
matched file; an item for a failed file carries "error":"<digest>" and no
folded, and totals counts every matched file. A successful run appends
`opt_flow_json=<path>`; a write error prints
`opt_flow_error: can not write json:<path>` and exits 1. Every failure path
returns before the write, so a failed run never creates the file. Without
--json the output and exit codes are exactly P89's.
"""
from __future__ import annotations

import argparse
import json
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path
from typing import NamedTuple

if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")

TIMEOUT_SECONDS = 120
TIMEOUT_EXIT = 124
OS_ERROR_EXIT = 127
DIGEST_LIMIT = 300
JSON_SCHEMA = "opt_flow/1"
STEP_TREE = "tree_opt"
STEP_IMPORT = "opt_stats_import"
STEP_TREND = "opt_trend"
TOOL_DIR = Path(__file__).resolve().parent
PYTHON = sys.executable or "python"
RANGE_RE = re.compile(r"\bline=(\d+)\.\.(\d+)\b")
RULES_RE = re.compile(r"\brules=(\S+)")
TREE_MATCH_RE = re.compile(r"^tree_match\b.*\bline=(\d+)", re.MULTILINE)
#P89: --kind may be omitted in batch mode; the first kind with a hit wins.
BATCH_KINDS = ("Function", "Constructor", "Destructor", "Class", "Struct",
               "Interface", "Variable")


class StepError(Exception):
    """One failed pipeline step; main() prints it as opt_flow_error and exits 1."""

    def __init__(self, step: str, exit_code: int, digest: str) -> None:
        super().__init__(digest)
        self.step = step
        self.exit_code = exit_code
        self.digest = digest


class FlowResult(NamedTuple):
    """One successful single-file pipeline; batch mode aggregates these."""

    first: int
    last: int
    folded: int
    nodes_before: int
    nodes_after: int
    rules_label: str
    sql_path: Path
    runs: int


def _fail(step: str, exit_code: int, digest: str) -> int:
    print("opt_flow_error: step=%s exit=%d: %s" % (step, exit_code, digest))
    return 1


def _batch_fail(digest: str) -> int:
    """Batch-mode error without a child step, e.g. no files matched."""
    print("opt_flow_error: " + digest)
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


def _json_entry(result: FlowResult, source: str) -> dict:
    """One files[] entry for a successful file (P90)."""
    return {
        "file": source,
        "line": [result.first, result.last],
        "folded": result.folded,
        "nodes_before": result.nodes_before,
        "nodes_after": result.nodes_after,
        "rules": result.rules_label,
    }


def _json_payload(items: list, total: int, ok: int, fail: int,
                  folded_total: int, nodes_reduced_total: int) -> dict:
    """opt_flow/1 object shared by single-file and batch mode (P90)."""
    return {
        "schema": JSON_SCHEMA,
        "files": items,
        "totals": {
            "files": total,
            "ok": ok,
            "fail": fail,
            "folded": folded_total,
            "nodes_reduced": nodes_reduced_total,
        },
    }


def _write_json(path: str, payload: dict) -> bool:
    """Write one UTF-8 JSON line; on failure print opt_flow_error and return False."""
    try:
        text = json.dumps(payload, ensure_ascii=False, separators=(",", ":"))
    except (TypeError, ValueError):
        print("opt_flow_error: can not encode json:%s" % path)
        return False
    try:
        with open(path, "w", encoding="utf-8", newline="\n") as handle:
            handle.write(text + "\n")
    except (OSError, UnicodeError):
        print("opt_flow_error: can not write json:%s" % path)
        return False
    print("opt_flow_json=%s" % path)
    return True


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        description="one-shot tree -> opt -> opt_run import -> trend pipeline",
        epilog="example: opt_flow.py --cli code_cli.exe --src a.cpp --kdb cpp.kdb "
               "--kind Function --name add --span 3 --rules const_fold; "
               "batch: opt_flow.py --cli code_cli.exe --kdb cpp.kdb --batch-dir samples "
               "--glob *.cpp --continue-on-error; "
               "JSON: append --json %TEMP%\\opt_flow.json")
    parser.add_argument("--cli", required=True, help="code_cli executable path")
    sources = parser.add_mutually_exclusive_group(required=True)
    sources.add_argument("--src", default=None,
                         help="source file (single-file mode)")
    sources.add_argument("--batch-dir", default=None, metavar="DIR",
                         help="directory of sources; run one pipeline per --glob "
                              "match, sorted by name (P89)")
    parser.add_argument("--kdb", required=True, help="language knowledge base (.kdb)")
    parser.add_argument("--kind", default=None,
                        help="tree node kind, e.g. Function|Variable|Class|Constructor"
                             " (required with --src; with --batch-dir it is optional and "
                             "defaults to the first hit among %s)"
                             % ",".join(BATCH_KINDS))
    parser.add_argument("--name", default=None,
                        help="optional node name (tree_find: exact then contains)")
    parser.add_argument("--span", type=_positive_int, default=1,
                        help="line span from the matched line, default 1")
    parser.add_argument("--rules", type=_rules_text, default=None, metavar="R1,R2,...",
                        help="optional comma separated opt rule names passed as "
                             "CODE_OPT_RULES; default all rules")
    parser.add_argument("--sql-dir", default=None,
                        help="directory for the opt_run SQL snapshot (default: system TEMP)")
    parser.add_argument("--json", default=None, metavar="PATH",
                        help="optional path for an opt_flow/1 JSON result (P90; "
                             "single-file and batch mode)")
    parser.add_argument("--glob", default="*.cpp", metavar="PATTERN",
                        help="batch mode file pattern, default *.cpp")
    parser.add_argument("--continue-on-error", action="store_true",
                        help="batch mode: keep going after a failed file "
                             "(default: stop and exit 1)")
    return parser


def _run_pipeline(args: argparse.Namespace) -> FlowResult:
    """Run the P87 three-step pipeline for one --src and return its summary."""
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
    return FlowResult(first, last, folded, nodes_before, nodes_after,
                      rules_label, sql_path, runs)


def _pipeline(args: argparse.Namespace) -> int:
    result = _run_pipeline(args)
    print("opt_flow=ok line=%d..%d folded=%d nodes=%d..%d rules=%s sql=%s trend_runs=%d"
          % (result.first, result.last, result.folded, result.nodes_before,
             result.nodes_after, result.rules_label, result.sql_path, result.runs))
    #P90: --json is written last, after the text report and every failure path,
    #so a failed run leaves no file behind.
    if args.json:
        payload = _json_payload([_json_entry(result, args.src)], 1, 1, 0,
                                result.folded,
                                result.nodes_before - result.nodes_after)
        if not _write_json(args.json, payload):
            return 1
    return 0


def _auto_kind(cli: str, src: str, kdb: str) -> str:
    """First BATCH_KINDS entry whose tree_find hits on this source, else ''."""
    for kind in BATCH_KINDS:
        #P89: a cheap tree_find probe; the real tree_opt run follows with the hit kind.
        proc = _child(STEP_TREE, [cli, "tree_find", src, kdb, kind])
        if proc.returncode == 0 and TREE_MATCH_RE.search(_text(proc)) is not None:
            return kind
    return ""


def _batch_args(base: argparse.Namespace, src: Path, kind: str,
                name: str | None) -> argparse.Namespace:
    """Copy the shared options and override the per-file ones."""
    child = argparse.Namespace(**vars(base))
    child.src = str(src)
    child.kind = kind
    child.name = name
    return child


def _run_batch(args: argparse.Namespace) -> int:
    """P89: run the single-file pipeline for every file matched by --glob."""
    if not args.batch_dir:
        return _batch_fail("batch dir not found: %s" % args.batch_dir)
    directory = Path(args.batch_dir).expanduser()
    if not directory.is_dir():
        return _batch_fail("batch dir not found: %s" % directory)
    try:
        files = sorted((path for path in directory.glob(args.glob) if path.is_file()),
                       key=lambda path: path.name)
    except (OSError, ValueError) as exc:
        return _batch_fail("can not list %s: %s" % (directory, exc))
    if not files:
        return _batch_fail("no files matched %s in %s" % (args.glob, directory))

    total = len(files)
    ok = 0
    fail = 0
    folded_total = 0
    nodes_reduced_total = 0
    items: list = []
    for path in files:
        label = path.name
        try:
            kind = args.kind
            if not kind:
                #P89: batch with no --kind -> first hitting kind, first match line,
                #no --name (Lead decision B; mixed sample dirs work flag-free).
                kind = _auto_kind(args.cli, str(path), args.kdb)
                if not kind:
                    raise StepError(STEP_TREE, 1, "no match kind=auto tried=%s"
                                    % ",".join(BATCH_KINDS))
            result = _run_pipeline(_batch_args(args, path, kind, args.name if args.kind else None))
        except StepError as exc:
            fail += 1
            #P90: a failed file stays in files[] as {"file":..,"error":..} so the
            #batch JSON covers every matched file; stop-on-error writes no file.
            items.append({"file": str(path), "error": exc.digest})
            print("opt_flow_batch_file=%s fail: %s" % (label, exc.digest))
            if not args.continue_on_error:
                return _fail(exc.step, exc.exit_code, exc.digest)
            continue
        ok += 1
        folded_total += result.folded
        nodes_reduced_total += result.nodes_before - result.nodes_after
        items.append(_json_entry(result, str(path)))
        print("opt_flow_batch_file=%s ok folded=%d line=%d..%d kind=%s"
              % (label, result.folded, result.first, result.last, kind))

    if ok == 0:
        print("opt_flow_batch=fail files=%d ok=0 fail=%d folded_total=0 "
              "nodes_reduced_total=0" % (total, fail))
        return _batch_fail("all files failed files=%d" % total)
    print("opt_flow_batch=ok files=%d ok=%d fail=%d folded_total=%d nodes_reduced_total=%d"
          % (total, ok, fail, folded_total, nodes_reduced_total))
    if args.json:
        payload = _json_payload(items, total, ok, fail, folded_total,
                                nodes_reduced_total)
        if not _write_json(args.json, payload):
            return 1
    return 0


def main(argv: list[str] | None = None) -> int:
    parser = build_parser()
    args = parser.parse_args(argv)
    if args.src and not args.kind:
        parser.error("the following arguments are required: --kind")
    try:
        if args.batch_dir is not None:
            return _run_batch(args)
        return _pipeline(args)
    except StepError as exc:
        return _fail(exc.step, exc.exit_code, exc.digest)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
