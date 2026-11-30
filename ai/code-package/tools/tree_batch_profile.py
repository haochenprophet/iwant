#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""tree_batch_profile.py - batch tree JSON -> package_profile tree_* SQL (P91).

One package's tree statistics normally need three manual steps:

    code_cli.exe tree <src> <kdb> "" <json>       (once per source file)
    python tree_profile_link.py --json <json,...> --package code --sql out.sql
    (inspect the SQL / run tree_profile_check.py)

This script chains them for a whole directory and prints one summary line:

    tree_batch_profile_file=tree_ctor.cpp ok json=...\\tree_batch_profile_tree_ctor.cpp.tree.json
    tree_batch_profile_file=tree_sample.cpp ok json=...\\tree_batch_profile_tree_sample.cpp.tree.json
    tree_batch_profile=ok files=2 classes=2 functions=2 variables=3 sql=...\\x.sql

Every file matched by --glob (default *.cpp) under --batch-dir is sorted by
file name and scanned once. The per-file code_tree/1 JSON is written under
--json-out-dir (default: the system TEMP directory) as
tree_batch_profile_<basename>.tree.json; the prefix keeps these files apart
from tree_flow.py's <basename>.tree.json in the same TEMP directory. A file
with the target name is removed before the scan, so the post-run "JSON exists"
check proves this run wrote it. The language slot is always passed as "" (the
4th positional argument after "tree"), which the CLI turns into auto detect
from the file name. The empty argument relies on Python's list-form
subprocess, which keeps it: a PowerShell 5.1 command line drops empty string
arguments, which would shift the JSON path into the language slot.

After all files are scanned, tree_profile_link.py from this tool directory is
called once with the comma separated JSON list; it aggregates the files into a
single idempotent package_profile tree_* INSERT. Its
`tree_profile_link=ok ... files=N classes=C functions=F variables=V` counters
are parsed (files must equal the scanned file count) and the SQL file must
exist and be non-empty.

Any failure - no matched file, a failing tree run, a missing JSON, a failing
tree_profile_link, an empty SQL - prints one line

    tree_batch_profile_error: <digest>

and exits 1 (child timeout -> exit=124, child can not run -> exit=127 are
reported inside the digest; the tool itself always exits 1). The digest is
the first Error line of the failed child, else its first non-empty line (300
characters max). Only the standard library, Python 3.8+, no shell.
"""
from __future__ import annotations

import argparse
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
STEP_TREE = "tree"
STEP_LINK = "tree_profile_link"
TOOL_DIR = Path(__file__).resolve().parent
PYTHON = sys.executable or "python"
LINK_TOOL = "tree_profile_link"
LINK_OK_PREFIX = "tree_profile_link=ok "
FILES_RE = re.compile(r"\bfiles=(\d+)\b")
CLASSES_RE = re.compile(r"\bclasses=(\d+)\b")
FUNCTIONS_RE = re.compile(r"\bfunctions=(\d+)\b")
VARIABLES_RE = re.compile(r"\bvariables=(\d+)\b")


class StepError(Exception):
    """One failed pipeline step; main() prints it as tree_batch_profile_error."""

    def __init__(self, step: str, exit_code: int, digest: str) -> None:
        super().__init__(digest)
        self.step = step
        self.exit_code = exit_code
        self.digest = digest


def _text(proc: subprocess.CompletedProcess) -> str:
    return (proc.stdout or "") + (proc.stderr or "")


def _first_line(text: str) -> str:
    for line in text.splitlines():
        if line.strip():
            return line.strip()[:DIGEST_LIMIT]
    return "<no output>"


def _digest(proc: subprocess.CompletedProcess) -> str:
    """First Error line of a failed child, else its first non-empty line."""
    lines = [line.strip() for line in _text(proc).splitlines() if line.strip()]
    for line in lines:
        if "error:" in line.lower():
            return line[:DIGEST_LIMIT]
    return lines[0][:DIGEST_LIMIT] if lines else "<no output>"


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


def _find_line(text: str, prefix: str) -> str:
    for line in text.splitlines():
        stripped = line.strip()
        if stripped.startswith(prefix):
            return stripped
    return ""


def _int_value(line: str, regex: re.Pattern, key: str) -> int:
    match = regex.search(line)
    if not match:
        raise ValueError(key)
    return int(match.group(1))


def _ensure_dir(step: str, path: Path) -> None:
    if path.is_dir():
        return
    if path.exists():
        raise StepError(step, 1, "output path is not a directory: %s" % path)
    try:
        path.mkdir(parents=True, exist_ok=True)
    except OSError as exc:
        raise StepError(step, 1, "can not create dir %s: %s" % (path, exc))


def _ensure_parent(step: str, path: Path) -> None:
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
        description="batch tree -> JSON -> package_profile tree_* SQL",
        epilog="example: tree_batch_profile.py --cli code_cli.exe "
               "--kdb knowledge/cpp.kdb --batch-dir samples --package code "
               "--sql %TEMP%\\code.profile.sql")
    parser.add_argument("--cli", required=True, help="code_cli executable path")
    parser.add_argument("--kdb", required=True, help="language knowledge base (.kdb)")
    parser.add_argument("--batch-dir", required=True, metavar="DIR",
                        help="directory of source files, scanned once per --glob match")
    parser.add_argument("--package", required=True,
                        help="package name written into package_profile.pkg, e.g. code")
    parser.add_argument("--sql", required=True,
                        help="output package_profile tree_* SQL path")
    parser.add_argument("--glob", default="*.cpp", metavar="PATTERN",
                        help="batch file pattern, default *.cpp")
    parser.add_argument("--json-out-dir", default="", metavar="DIR",
                        help="per-file code_tree/1 JSON dir, default: system TEMP")
    return parser


def _matched_files(batch_dir: Path, pattern: str) -> list[Path]:
    """Sorted (by file name) regular files matching --glob under --batch-dir."""
    try:
        return sorted((path for path in batch_dir.glob(pattern) if path.is_file()),
                      key=lambda path: path.name)
    except (OSError, ValueError) as exc:
        raise StepError("", 1, "can not list %s: %s" % (batch_dir, exc))


def _prepare_json_path(path: Path) -> Path:
    """Remove a stale JSON from an earlier run so the existence check is meaningful."""
    if not path.exists():
        return path
    try:
        path.unlink()
    except OSError as exc:
        raise StepError(STEP_TREE, 1, "can not replace %s: %s" % (path, exc))
    return path


def _scan_file(args: argparse.Namespace, source: Path, json_path: Path) -> Path:
    """One `tree <src> <kdb> "" <json>` run; returns the JSON path on success."""
    _prepare_json_path(json_path)
    tree_cmd = [args.cli, "tree", str(source), args.kdb, "", str(json_path)]
    try:
        proc = _child(STEP_TREE, tree_cmd)
        _check(STEP_TREE, proc)
    except StepError as exc:
        raise StepError(STEP_TREE, exc.exit_code,
                        "file=%s: %s" % (source.name, exc.digest))
    if not json_path.is_file():
        raise StepError(STEP_TREE, 1,
                        "file=%s: tree json not created: %s" % (source.name, json_path))
    print("tree_batch_profile_file=%s ok json=%s" % (source.name, json_path))
    return json_path


def _link_profile(json_paths: list[Path], package: str, sql_path: Path) -> tuple[int, int, int, int]:
    """Run tree_profile_link.py over every JSON and return (files, classes, functions, variables)."""
    link_path = TOOL_DIR / (LINK_TOOL + ".py")
    if not link_path.is_file():
        raise StepError(STEP_LINK, OS_ERROR_EXIT, "tool not found: %s" % link_path)
    link_cmd = [PYTHON, str(link_path),
                "--json", ",".join(str(path) for path in json_paths),
                "--package", package, "--sql", str(sql_path)]
    proc = _child(STEP_LINK, link_cmd)
    _check(STEP_LINK, proc)
    text = _text(proc)
    line = _find_line(text, LINK_OK_PREFIX)
    if not line:
        raise StepError(STEP_LINK, 1,
                        "tree_profile_link=ok line missing: %s" % _first_line(text))
    try:
        files = _int_value(line, FILES_RE, "files")
        classes = _int_value(line, CLASSES_RE, "classes")
        functions = _int_value(line, FUNCTIONS_RE, "functions")
        variables = _int_value(line, VARIABLES_RE, "variables")
    except ValueError:
        raise StepError(STEP_LINK, 1,
                        "tree_profile_link=ok line incomplete: %s" % line[:DIGEST_LIMIT])
    if files != len(json_paths):
        raise StepError(STEP_LINK, 1,
                        "file count mismatch scanned=%d link=%d" % (len(json_paths), files))
    if not sql_path.is_file():
        raise StepError(STEP_LINK, 1, "tree profile sql not created: %s" % sql_path)
    try:
        size = sql_path.stat().st_size
    except OSError as exc:
        raise StepError(STEP_LINK, 1, "can not stat %s: %s" % (sql_path, exc))
    if size == 0:
        raise StepError(STEP_LINK, 1, "tree profile sql is empty: %s" % sql_path)
    return files, classes, functions, variables


def _run(args: argparse.Namespace) -> int:
    package = args.package.strip()
    if not package:
        raise StepError("", 1, "package is empty")
    sql_given = args.sql.strip()
    if not sql_given:
        raise StepError("", 1, "sql path is empty")
    sql_path = Path(sql_given).expanduser().resolve()
    _ensure_parent(STEP_LINK, sql_path)
    if args.json_out_dir.strip():
        json_dir = Path(args.json_out_dir).expanduser().resolve()
    else:
        json_dir = Path(tempfile.gettempdir()).resolve()
    _ensure_dir(STEP_TREE, json_dir)

    batch_dir = Path(args.batch_dir).expanduser()
    if not batch_dir.is_dir():
        raise StepError("", 1, "batch dir not found: %s" % batch_dir)
    files = _matched_files(batch_dir, args.glob)
    if not files:
        raise StepError("", 1, "no files matched %s in %s" % (args.glob, batch_dir))

    json_paths: list[Path] = []
    for source in files:
        json_paths.append(_scan_file(
            args, source, json_dir / ("tree_batch_profile_" + source.name + ".tree.json")))

    files_n, classes, functions, variables = _link_profile(json_paths, package, sql_path)
    print("tree_batch_profile=ok files=%d classes=%d functions=%d variables=%d sql=%s"
          % (files_n, classes, functions, variables, sql_path))
    return 0


def main(argv: list[str] | None = None) -> int:
    parser = build_parser()
    args = parser.parse_args(argv)
    try:
        return _run(args)
    except StepError as exc:
        if exc.step:
            print("tree_batch_profile_error: step=%s exit=%d: %s"
                  % (exc.step, exc.exit_code, exc.digest))
        else:
            print("tree_batch_profile_error: %s" % exc.digest)
        return 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
