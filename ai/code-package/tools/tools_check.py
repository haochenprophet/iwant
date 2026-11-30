#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""tools_check.py - P96/P99 unified read-only gate for the code-package checkers.

Runs the static checkers under ai/code-package/tools/ one at a time in isolated
child Python processes (same interpreter, stdout/stderr captured) and reports:

  tools_check_item name=<name> ok|fail|skip exit=<n> [audit=info|reason=...|error=...]
  tools_check=ok checkers=<N> failed=0 skipped=<K>              # exit 0
  tools_check=fail checkers=<N> failed=<F> [skipped=<K>]        # exit 1

Discovery (P99):
  * the gate plan is built dynamically from the tools directory: every
    ``*_check.py`` file is included automatically in file-name order, so a new
    read-only checker joins the gate without editing this script;
  * ``action_diff.py``, ``sql_lint.py``, ``package_class_audit.py`` and
    ``test_kdb_sql_sync.py`` are read-only checkers whose file names do not end
    in ``_check.py``; they are registered explicitly in EXTRA_CHECKERS and are
    still required members of the plan;
  * EXCLUDED_SCRIPTS is the guard list of pipeline/import/query tools that need
    generated input or write the shared code database (tree_flow, sqlite_sim,
    kdb_sql_sync, ...).  The ``*_check.py`` pattern already keeps them out; the
    explicit list keeps that true if one of them is ever renamed.  The gate
    itself is excluded by name and by real path, so it never schedules itself;
  * per-checker behaviour is keyed by file name in CHECKER_OPTIONS: the reported
    name defaults to the file stem, preprocess_check keeps its ziglang
    prerequisite and package_class_audit keeps audit=info;
  * ``--list`` prints the discovered plan and exits 0 without running anything:
    one ``tools_check_list_item name=<name> script=<file>`` line per checker
    (plus audit=info / requires=... / missing=1 markers) and a final
    ``tools_check_list=ok checkers=<N>`` line.

Contract:
  * read-only: no repository file is written and the shared code_cli.exe is
    neither required nor touched (sqlite_sim / tree_flow / opt_flow and the
    other orchestration tools that need generated input stay out of this gate;
    smoke.ps1 covers them);
  * order: sorted ``*_check.py`` files first, then the explicit extras in
    file-name order; tree_profile_check is discovered rather than hardcoded;
  * checkers= counts the items that were actually attempted (ok + fail);
    skipped items are counted separately in skipped=;
  * fail = non-zero exit, per-item timeout, missing checker script, or a
    checker that cannot be started; the first error line is quoted as
    error=... so the failing tool can be identified from the summary alone;
  * skip = removed by --skip, or a declared prerequisite is unavailable:
    preprocess_check needs the bundled ziglang (ai/file-class/tools/deps,
    not committed to git), so without it the item is reported as skipped with
    its reason instead of turning a compiler-less machine into a false fail;
  * package_class_audit is a read-only audit, not a hard gate: it is reported
    as ok with audit=info (its issue counters are informational) but it is
    still counted in checkers= and a crash/non-zero exit is still a failure.

Usage:
  python ai/code-package/tools/tools_check.py
  python ai/code-package/tools/tools_check.py --list
  python ai/code-package/tools/tools_check.py --skip sql_lint,preprocess_check
  python ai/code-package/tools/tools_check.py --timeout 120 --verbose

Python 3.8+, standard library only. Default --tools-dir is the directory that
contains this script, so the gate works from any current directory.
"""
from __future__ import annotations

import argparse
import os
import re
import subprocess
import sys
from pathlib import Path

if hasattr(sys.stdout, "reconfigure"):
    try:
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    except (AttributeError, OSError):  # pragma: no cover - exotic stdout
        pass

# Explicit gate members whose file name does not match *_check.py, in file-name
# order.  Every entry is a read-only checker; a missing one fails the gate.
EXTRA_CHECKERS = (
    "action_diff.py",
    "package_class_audit.py",
    "sql_lint.py",
    "test_kdb_sql_sync.py",
)

# Tools that share the directory but are not part of the read-only gate: they
# consume generated input (JSON/SQL exports), need a live MySQL server, or
# write the shared code database.  The *_check.py pattern already excludes
# them today; listing them keeps that boundary explicit and survives renames.
EXCLUDED_SCRIPTS = frozenset({
    "format_consistency.py",      # CLI arguments: two knowledge files to compare
    "kdb_sql_sync.py",            # kdb <-> SQL conversion, writes generated SQL
    "mysql_smoke.py",             # needs a real MySQL 8 server
    "opt_flow.py",                # pipeline: generated input -> opt -> import
    "opt_rules_export.py",        # exports seeds to JSON/kdb files
    "opt_stats_import.py",        # runs code_cli and writes opt_run SQL
    "opt_trend.py",               # consumes generated opt_run SQL snapshots
    "package_profile_import.py",  # writes package_profile SQL
    "sqlite_sim.py",              # executes generated SQL in a SQLite copy
    "tree_batch_profile.py",      # writes package_profile tree_* SQL
    "tree_flow.py",               # pipeline: code_cli -> tree -> import -> checks
    "tree_import.py",             # writes code_tree_node SQL
    "tree_opt.py",                # runs the code_cli tree/opt pipeline
    "tree_profile_link.py",       # writes package_profile tree_* SQL
    "tools_check.py",             # the gate itself: never run recursively
    "tree_query.py",              # reads a code_tree JSON file argument
    "tree_sql_query.py",          # executes generated tree SQL in SQLite
})

# Per-checker options keyed by script file name.  Defaults: name = file stem,
# audit = False, requires = ().  Only preprocess_check needs an external module
# and only package_class_audit is an informational audit.
CHECKER_OPTIONS = {
    "package_class_audit.py": {"audit": True},
    "preprocess_check.py": {"requires": ("ziglang",)},
}

TIMEOUT_EXIT = 124  # conventional exit code for a timed-out child
MAX_REASON_LEN = 180

_ERROR_PREFIX_RE = re.compile(r"(?i)_error\b")
_ERROR_WORD_RE = re.compile(r"(?i)\berror\b")
_ERROR_STRONG_RE = re.compile(
    r"(?:FAIL:|ERROR:|ModuleNotFoundError|ImportError|AssertionError|Exception)"
)
_EXCEPTION_LINE_RE = re.compile(r"^[A-Za-z_][A-Za-z0-9_.]*(?:Error|Exception)\b")
_TRACEBACK_RE = re.compile(r"Traceback")
_ERRORS_ZERO_RE = re.compile(r"(?i)\berrors=0\b")
_WS_RE = re.compile(r"\s+")


def _decode(data) -> str:
    if not data:
        return ""
    if isinstance(data, str):
        return data
    return data.decode("utf-8", errors="replace")


def _shorten(text: str, limit: int = MAX_REASON_LEN) -> str:
    text = _WS_RE.sub(" ", str(text)).strip()
    if len(text) > limit:
        text = text[: limit - 3].rstrip() + "..."
    return text


def _first_error(output: str) -> str:
    """Pick the first line of output that looks like an error summary."""
    lines = [line.strip() for line in output.splitlines() if line.strip()]
    for pattern in (_ERROR_PREFIX_RE, _ERROR_STRONG_RE):
        for line in lines:
            if not pattern.search(line):
                continue
            if _ERRORS_ZERO_RE.search(line):
                continue
            return _shorten(line)
    for line in reversed(lines):
        if _EXCEPTION_LINE_RE.match(line):
            return _shorten(line)
    for line in lines:
        if _TRACEBACK_RE.search(line) or (
            _ERROR_WORD_RE.search(line) and not _ERRORS_ZERO_RE.search(line)
        ):
            return _shorten(line)
    return _shorten(lines[0]) if lines else "no output"


def _parse_skip(values) -> set:
    names = set()
    for value in values or ():
        for part in str(value).split(","):
            part = part.strip()
            if part.endswith(".py"):
                part = part[:-3]
            if part:
                names.add(part)
    return names


def _repo_root() -> Path:
    here = Path(__file__).resolve()
    if len(here.parents) > 3:
        root = here.parents[3]
        if (root / "ai").is_dir():
            return root
    return Path.cwd()


def _child_env() -> dict:
    env = dict(os.environ)
    env.setdefault("PYTHONIOENCODING", "utf-8")
    return env


def discover_checkers(tools_dir: Path):
    """Build the gate plan from the tools directory.

    Returns a list of (name, file name, is_audit, requires) tuples.  Discovery
    order is deterministic: sorted ``*_check.py`` files, then the explicit
    EXTRA_CHECKERS in file-name order.  EXCLUDED_SCRIPTS never enter the plan.
    """
    filenames = []
    seen = set()
    # The gate must never schedule itself: EXCLUDED_SCRIPTS catches the usual
    # name, the name/realpath comparisons also catch a renamed, copied or
    # symlinked gate.  A self-subprocess would recurse forever.
    gate_names = {Path(__file__).name, "tools_check.py"}
    gate_real = Path(__file__).resolve(strict=False)

    def _add(filename: str) -> None:
        if filename in seen:
            return
        seen.add(filename)
        filenames.append(filename)

    for script in sorted(tools_dir.glob("*_check.py"), key=lambda path: path.name):
        if not script.is_file():
            continue
        if script.name in EXCLUDED_SCRIPTS or script.name in gate_names:
            continue
        try:
            if script.resolve(strict=False) == gate_real:
                continue
        except OSError:  # pragma: no cover - broken reparse point
            continue
        _add(script.name)
    for filename in sorted(EXTRA_CHECKERS):
        _add(filename)

    plan = []
    for filename in filenames:
        options = CHECKER_OPTIONS.get(filename, {})
        name = Path(filename).stem
        requires = tuple(options.get("requires", ()))
        plan.append((name, filename, bool(options.get("audit")), requires))
    return plan


def _print_checker_list(checkers, tools_dir: Path) -> None:
    """Print the discovered plan for --list (no checker is executed)."""
    for name, filename, is_audit, requires in checkers:
        parts = [f"tools_check_list_item name={name}", f"script={filename}"]
        if is_audit:
            parts.append("audit=info")
        if requires:
            parts.append("requires=" + ",".join(requires))
        if not (tools_dir / filename).is_file():
            parts.append("missing=1")
        print(" ".join(parts))
    print(f"tools_check_list=ok checkers={len(checkers)}")


def _prerequisite_problem(module: str, root: Path, timeout: float) -> str:
    """Return a skip reason when a checker's external prerequisite is missing."""
    env = _child_env()
    deps = root / "ai" / "file-class" / "tools" / "deps"
    if "PYTHONPATH" not in env and deps.is_dir():
        # preprocess_check.py sets the same PYTHONPATH fallback internally.
        env["PYTHONPATH"] = str(deps)
    try:
        proc = subprocess.run(
            [sys.executable, "-c", f"import {module}"],
            cwd=str(root),
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            timeout=min(timeout, 60.0),
            env=env,
        )
    except (OSError, subprocess.TimeoutExpired) as exc:
        return f"cannot probe prerequisite {module}: {_shorten(exc)}"
    if proc.returncode != 0:
        detail = _first_error(_decode(proc.stdout))
        return f"prerequisite {module} unavailable ({detail})"
    return ""


def _run_checker(script: Path, cwd: Path, timeout: float):
    """Run one checker; return (status, exit_code, output, error_summary)."""
    try:
        proc = subprocess.run(
            [sys.executable, str(script)],
            cwd=str(cwd),
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            timeout=timeout,
            env=_child_env(),
        )
    except subprocess.TimeoutExpired as exc:
        output = _decode(exc.stdout) + _decode(exc.stderr)
        return "fail", TIMEOUT_EXIT, output, f"timeout after {timeout:g}s"
    except OSError as exc:
        return "fail", -1, "", f"cannot start checker: {_shorten(exc)}"
    output = _decode(proc.stdout)
    if proc.returncode != 0:
        return "fail", proc.returncode, output, _first_error(output)
    return "ok", 0, output, ""


def _print_captured(output: str) -> None:
    for line in output.splitlines():
        print(f"    | {line}")


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        description="Run the discovered code-package read-only checker set as one gate.",
        formatter_class=argparse.ArgumentDefaultsHelpFormatter,
    )
    parser.add_argument(
        "--tools-dir",
        default=None,
        metavar="DIR",
        help="directory holding the checker scripts (default: this script's directory)",
    )
    parser.add_argument(
        "--skip",
        action="append",
        default=[],
        metavar="NAMES",
        help="comma-separated checker names to skip; may be repeated",
    )
    parser.add_argument(
        "--timeout",
        type=float,
        default=300.0,
        metavar="SECONDS",
        help="timeout for a single checker",
    )
    parser.add_argument(
        "--verbose",
        action="store_true",
        help="echo each checker's captured output below its tools_check_item line",
    )
    parser.add_argument(
        "--list",
        action="store_true",
        help="print the discovered checker plan and exit 0 without running anything",
    )
    return parser


def main(argv=None) -> int:
    parser = build_parser()
    args = parser.parse_args(argv)
    if args.timeout <= 0:
        parser.error("--timeout must be greater than 0")

    default_dir = Path(__file__).resolve().parent
    tools_dir = (Path(args.tools_dir) if args.tools_dir else default_dir).resolve()
    if not tools_dir.is_dir():
        print(f"tools_check_error: tools dir not found: {tools_dir}")
        return 1

    checkers = discover_checkers(tools_dir)
    if args.list:
        _print_checker_list(checkers, tools_dir)
        return 0

    root = _repo_root()
    skip_names = _parse_skip(args.skip)
    registered = {name for name, _, _, _ in checkers}
    for name in sorted(skip_names - registered):
        print(f"tools_check_warn: unknown --skip name: {name}", file=sys.stderr)

    attempted = 0
    failed = 0
    skipped = 0
    for name, filename, is_audit, requires in checkers:
        if name in skip_names:
            print(f"tools_check_item name={name} skip exit=-1 reason=skipped by --skip")
            skipped += 1
            continue

        reason = ""
        for module in requires:
            reason = _prerequisite_problem(module, root, args.timeout)
            if reason:
                break
        if reason:
            print(f"tools_check_item name={name} skip exit=-1 reason={_shorten(reason)}")
            skipped += 1
            continue

        script = tools_dir / filename
        if not script.is_file():
            attempted += 1
            failed += 1
            missing = _shorten(f"missing checker script: {script}")
            print(f"tools_check_item name={name} fail exit=-1 error={missing}")
            continue

        status, code, output, error = _run_checker(script, root, args.timeout)
        attempted += 1
        if status == "fail":
            failed += 1
            line = f"tools_check_item name={name} fail exit={code}"
            if error:
                line += f" error={error}"
            print(line)
        elif is_audit:
            print(f"tools_check_item name={name} ok exit=0 audit=info")
        else:
            print(f"tools_check_item name={name} ok exit=0")
        if args.verbose and output.strip():
            _print_captured(output)

    if failed == 0:
        print(f"tools_check=ok checkers={attempted} failed=0 skipped={skipped}")
        return 0
    summary = f"tools_check=fail checkers={attempted} failed={failed}"
    if skipped:
        summary += f" skipped={skipped}"
    print(summary)
    return 1


if __name__ == "__main__":
    sys.exit(main())
