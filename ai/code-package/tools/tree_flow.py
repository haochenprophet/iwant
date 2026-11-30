#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""tree_flow.py - one-shot tree -> JSON -> query -> import SQL -> checks (P88/P90).

The manual flow spans one CLI command and four tools:

    code_cli.exe tree <src> <kdb> [language] <json-out>
    python tree_query.py --json <json-out> [--kind K] [--name N]
    python tree_import.py --json <json-out> --file <src> --sql <sql>
    python tree_stats_check.py
    python tree_query_sql_check.py

This script chains them and prints one summary line:

    tree_flow=ok items=9 matches=1 sql_rows=9 sql=.../tree_sample.cpp.tree_node.sql json=.../tree_sample.cpp.tree.json

Step 1 runs "tree" and parses `tree_json=<path>` and the
`tree_language=<lang> tree_items=<N> ...` stats line. When --lang is omitted the
language slot is still passed as "" (the CLI auto-detects from the file name);
the slot must exist because json_out is the 5th CLI argument.
Step 2 queries the JSON offline (--kind/--name AND combined, both optional) and
parses `tree_query=ok matches=<M> total=<T>`; a no-match exit 1 fails the flow.
Step 3 imports the JSON into idempotent code_tree_node SQL and parses
`tree_import=ok ... nodes=<N>`; N must equal step 1's items.
Step 4 runs the two static checkers (`tree_stats_check.py`,
`tree_query_sql_check.py`) and parses their `...=ok` lines.

The JSON and SQL default to the system TEMP directory, so a plain run leaves the
repository untouched. Any failure prints one line

    tree_flow_error: step=<tree|tree_query|tree_import|tree_stats_check|tree_query_sql_check> exit=N: <digest>

and exits 1 (child timeout -> exit 124, child can not run -> exit 127). The
digest is the first Error line of the failed child, else its first non-empty
line (300 characters max). Only the standard library, Python 3.8+, no shell.

P90 batch mode: --batch-dir DIR (mutually exclusive with --src) runs the same
single-file pipeline once per file matching --glob (default *.cpp), sorted by
file name. Every file prints one line

    tree_flow_batch_file=<name> ok items=I matches=M
    tree_flow_batch_file=<name> fail: <digest>

and a surviving batch ends with

    tree_flow_batch=ok files=N ok=K fail=F items_total=.. matches_total=..

A failing file stops the batch by default (exit 1); with --continue-on-error
the batch keeps going, prints the summary, and exits 0 as long as at least one
file succeeded (all files failed still exits 1). An empty match set prints
`tree_flow_error: no files matched <glob> in <dir>` and exits 1. In batch mode
--kind/--name/--lang apply to every file, while --json-out/--sql stay
single-file only. Single-file mode keeps the P88 arguments, output and exit
codes unchanged.
"""
from __future__ import annotations

import argparse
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
STEP_TREE = "tree"
STEP_QUERY = "tree_query"
STEP_IMPORT = "tree_import"
STEP_STATS = "tree_stats_check"
STEP_QUERY_SQL = "tree_query_sql_check"
JSON_OK_PREFIX = "tree_json="
TREE_STATS_PREFIX = "tree_language="
QUERY_OK_PREFIX = "tree_query=ok "
IMPORT_OK_PREFIX = "tree_import=ok "
TOOL_DIR = Path(__file__).resolve().parent
PYTHON = sys.executable or "python"
ITEMS_RE = re.compile(r"\btree_items=(\d+)\b")
MATCHES_RE = re.compile(r"\bmatches=(\d+)\b")
NODES_RE = re.compile(r"\bnodes=(\d+)\b")


class StepError(Exception):
    """One failed pipeline step; main() prints it as tree_flow_error and exits 1."""

    def __init__(self, step: str, exit_code: int, digest: str) -> None:
        super().__init__(digest)
        self.step = step
        self.exit_code = exit_code
        self.digest = digest


class FlowResult(NamedTuple):
    """One successful single-file pipeline; batch mode aggregates these."""

    items: int
    matches: int
    rows: int
    json_path: Path
    sql_path: Path


def _fail(step: str, exit_code: int, digest: str) -> int:
    print("tree_flow_error: step=%s exit=%d: %s" % (step, exit_code, digest))
    return 1


def _batch_fail(digest: str) -> int:
    """Batch-mode error without a child step, e.g. no files matched."""
    print("tree_flow_error: " + digest)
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


def _first_line(text: str) -> str:
    for line in text.splitlines():
        if line.strip():
            return line.strip()[:DIGEST_LIMIT]
    return "<no output>"


def _child(step: str, cmd: list[str]) -> subprocess.CompletedProcess:
    """Run one pipeline child without a shell; convert OSError/timeout to StepError."""
    try:
        return subprocess.run(
            cmd,
            capture_output=True,
            text=True,
            encoding="utf-8",
            errors="replace",
            timeout=TIMEOUT_SECONDS,
        )
    except subprocess.TimeoutExpired:
        raise StepError(step, TIMEOUT_EXIT, "timeout after %ds" % TIMEOUT_SECONDS)
    except OSError as exc:
        raise StepError(step, OS_ERROR_EXIT, "can not run %s: %s" % (cmd[0], exc))


def _check(step: str, proc: subprocess.CompletedProcess) -> None:
    if proc.returncode != 0:
        raise StepError(step, proc.returncode, _digest(proc))


def _tool(step: str, name: str) -> Path:
    """Same-directory tool entry point, e.g. tree_query.py."""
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


def _required_int(step: str, text: str, line: str, regex: re.Pattern, key: str,
                  label: str) -> int:
    """Parse <key>=N from one contract line, failing the step when missing."""
    if not line:
        raise StepError(step, 1, "%s line missing: %s" % (label, _first_line(text)))
    match = regex.search(line)
    if not match:
        raise StepError(step, 1, "%s line incomplete: %s" % (label, line[:DIGEST_LIMIT]))
    return int(match.group(1))


def _output_path(given: str, default_name: str) -> Path:
    """Absolute output path: the user-provided one, else TEMP/<default_name>."""
    path = Path(given).expanduser() if given else Path(tempfile.gettempdir()) / default_name
    return path.resolve()


def _ensure_parent(step: str, path: Path) -> None:
    """Create the output parent directory so a child never fails on a missing dir."""
    parent = path.parent
    if parent.is_dir():
        return
    if parent.exists():
        raise StepError(step, 1, "output parent is not a directory: %s" % parent)
    try:
        parent.mkdir(parents=True, exist_ok=True)
    except OSError as exc:
        raise StepError(step, 1, "can not create output dir %s: %s" % (parent, exc))


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        description="one-shot tree -> JSON -> query -> import SQL -> checks pipeline",
        epilog="example: tree_flow.py --cli code_cli.exe --src samples/tree_sample.cpp "
               "--kdb knowledge/cpp.kdb --kind Function --name add; "
               "batch: tree_flow.py --cli code_cli.exe --kdb knowledge/cpp.kdb "
               "--batch-dir samples --glob *.cpp --continue-on-error")
    parser.add_argument("--cli", required=True, help="code_cli executable path")
    sources = parser.add_mutually_exclusive_group(required=True)
    sources.add_argument("--src", default=None, help="source file (single-file mode)")
    sources.add_argument("--batch-dir", default=None, metavar="DIR",
                         help="directory of sources; run one pipeline per --glob "
                              "match, sorted by name (P90)")
    parser.add_argument("--kdb", required=True, help="language knowledge base (.kdb)")
    parser.add_argument("--kind", default="",
                        help="tree_query node kind, exact match, e.g. Function|Class|Variable")
    parser.add_argument("--name", default="",
                        help="tree_query node name, case-sensitive substring")
    parser.add_argument("--lang", default="",
                        help="tree language override: cpp|java|python|php|javascript|go|rust "
                             "(default: auto detect via an empty language slot)")
    parser.add_argument("--json-out", default="",
                        help="code_tree/1 JSON path (default: TEMP/<src-basename>.tree.json; "
                             "single-file mode only)")
    parser.add_argument("--sql", default="",
                        help="code_tree_node SQL path (default: TEMP/<src-basename>.tree_node.sql; "
                             "single-file mode only)")
    parser.add_argument("--glob", default="*.cpp", metavar="PATTERN",
                        help="batch mode file pattern, default *.cpp")
    parser.add_argument("--continue-on-error", action="store_true",
                        help="batch mode: keep going after a failed file "
                             "(default: stop and exit 1)")
    return parser


def _run_pipeline(args: argparse.Namespace) -> FlowResult:
    """Run the P88 four-step pipeline for one --src and return its summary."""
    #P88 step 0: resolve the two outputs. Defaults live in the system TEMP
    #directory, so a plain run does not write anything into the repository.
    base = Path(args.src).name
    json_path = _output_path(args.json_out, base + ".tree.json")
    sql_path = _output_path(args.sql, base + ".tree_node.sql")
    _ensure_parent(STEP_TREE, json_path)
    _ensure_parent(STEP_IMPORT, sql_path)

    #P88 step 1: tree scan + code_tree/1 JSON export. The language slot always
    #carries a value ("" = auto detect when --lang is absent) because json_out
    #is the 5th positional argument of "code_cli.exe tree <src> <kdb> [lang] <json>".
    tree_cmd = [args.cli, "tree", args.src, args.kdb, args.lang or "", str(json_path)]
    tree_proc = _child(STEP_TREE, tree_cmd)
    _check(STEP_TREE, tree_proc)
    tree_text = _text(tree_proc)
    items = _required_int(STEP_TREE, tree_text, _find_line(tree_text, TREE_STATS_PREFIX),
                          ITEMS_RE, "tree_items", "tree stats")
    if not _find_line(tree_text, JSON_OK_PREFIX):
        raise StepError(STEP_TREE, 1, "missing tree_json line: %s" % _first_line(tree_text))
    if not json_path.is_file():
        raise StepError(STEP_TREE, 1, "tree json not created: %s" % json_path)

    #P88 step 2: offline query of the JSON by kind/name; both filters are
    #optional and AND combined. tree_query exits 1 when nothing matches, which
    #fails the flow with step=tree_query.
    query_tool = _tool(STEP_QUERY, "tree_query")
    query_cmd = [PYTHON, str(query_tool), "--json", str(json_path)]
    if args.kind:
        query_cmd.extend(["--kind", args.kind])
    if args.name:
        query_cmd.extend(["--name", args.name])
    query_proc = _child(STEP_QUERY, query_cmd)
    _check(STEP_QUERY, query_proc)
    query_text = _text(query_proc)
    matches = _required_int(STEP_QUERY, query_text, _find_line(query_text, QUERY_OK_PREFIX),
                            MATCHES_RE, "matches", "tree_query=ok")

    #P88 step 3: import the same JSON as idempotent code_tree_node INSERT rows.
    #The imported node count must reproduce step 1's tree_items; a mismatch is
    #a failed import even though both children exited 0.
    import_tool = _tool(STEP_IMPORT, "tree_import")
    import_cmd = [PYTHON, str(import_tool), "--json", str(json_path),
                  "--file", args.src, "--sql", str(sql_path)]
    import_proc = _child(STEP_IMPORT, import_cmd)
    _check(STEP_IMPORT, import_proc)
    import_text = _text(import_proc)
    rows = _required_int(STEP_IMPORT, import_text, _find_line(import_text, IMPORT_OK_PREFIX),
                         NODES_RE, "nodes", "tree_import=ok")
    if rows != items:
        raise StepError(STEP_IMPORT, 1,
                        "node count mismatch tree_items=%d tree_import_nodes=%d" % (items, rows))
    if not sql_path.is_file():
        raise StepError(STEP_IMPORT, 1, "tree import sql not created: %s" % sql_path)

    #P88 step 4: the two static checkers. tree_stats_check validates the
    #code_tree_node.path column + tree_stats view; tree_query_sql_check validates
    #the read-only query templates. Any non-zero exit fails the flow.
    for step, name, prefix in ((STEP_STATS, "tree_stats_check", "tree_stats_check=ok "),
                               (STEP_QUERY_SQL, "tree_query_sql_check", "tree_query_sql_check=ok ")):
        check_tool = _tool(step, name)
        check_proc = _child(step, [PYTHON, str(check_tool)])
        _check(step, check_proc)
        check_text = _text(check_proc)
        if not _find_line(check_text, prefix):
            raise StepError(step, 1, "%s line missing: %s"
                            % (prefix.rstrip("="), _first_line(check_text)))

    return FlowResult(items, matches, rows, json_path, sql_path)


def _pipeline(args: argparse.Namespace) -> int:
    """P88 single-file mode: run one pipeline and print its summary line."""
    result = _run_pipeline(args)
    print("tree_flow=ok items=%d matches=%d sql_rows=%d sql=%s json=%s"
          % (result.items, result.matches, result.rows, result.sql_path, result.json_path))
    return 0


def _batch_args(base: argparse.Namespace, src: Path) -> argparse.Namespace:
    """Copy the shared options and override the per-file source and outputs."""
    child = argparse.Namespace(**vars(base))
    child.src = str(src)
    child.json_out = ""
    child.sql = ""
    return child


def _run_batch(args: argparse.Namespace) -> int:
    """P90: run the single-file pipeline for every file matched by --glob."""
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
    items_total = 0
    matches_total = 0
    for path in files:
        label = path.name
        try:
            #P90: every file reuses the untouched P88 pipeline; the per-file
            #JSON/SQL defaults live in TEMP under the file's basename.
            result = _run_pipeline(_batch_args(args, path))
        except StepError as exc:
            fail += 1
            print("tree_flow_batch_file=%s fail: %s" % (label, exc.digest))
            if not args.continue_on_error:
                return _fail(exc.step, exc.exit_code, exc.digest)
            continue
        ok += 1
        items_total += result.items
        matches_total += result.matches
        print("tree_flow_batch_file=%s ok items=%d matches=%d"
              % (label, result.items, result.matches))

    if ok == 0:
        print("tree_flow_batch=fail files=%d ok=0 fail=%d items_total=0 matches_total=0"
              % (total, fail))
        return _batch_fail("all files failed files=%d" % total)
    print("tree_flow_batch=ok files=%d ok=%d fail=%d items_total=%d matches_total=%d"
          % (total, ok, fail, items_total, matches_total))
    return 0


def main(argv: list[str] | None = None) -> int:
    parser = build_parser()
    args = parser.parse_args(argv)
    if args.batch_dir is not None and (args.json_out or args.sql):
        parser.error("--json-out/--sql can not be used with --batch-dir")
    try:
        if args.batch_dir is not None:
            return _run_batch(args)
        return _pipeline(args)
    except StepError as exc:
        return _fail(exc.step, exc.exit_code, exc.digest)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
