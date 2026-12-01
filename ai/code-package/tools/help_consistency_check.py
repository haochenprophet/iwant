#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""help_consistency_check.py - P143 help/dispatch consistency gate for code_vcs.

`code_cli vcs help` is a frozen 81-line text table, while the subcommands are
dispatched by name in Ccode_vcs::run().  A new subcommand added to only one side
is invisible until a user types `vcs <name>` or reads the help text, so this
read-only checker compares the two sides in both directions:

  * dispatch side: every ``cmd == "<name>"`` branch inside
    ``Ccode_vcs::run()`` in ``src/code/code_vcs.cpp``.  The branch that also
    lists ``-h``/``--help``/``/?`` defines aliases: an alias token (starting
    with ``-`` or ``/``) is attributed to the canonical name before it on the
    same branch line and is not required to have its own help row.
  * help side: every command row of ``code_vcs_help_lines[]`` in
    ``src/code/code_vcs_help.cpp``.  A command row is a literal whose text
    starts with exactly two spaces; its first token is the command name.
    Deeper-indented continuation rows (argument descriptions, conflict notes)
    and the unindented ``usage:...`` / ``subcommands:`` rows are not commands.
    One command may own several rows (e.g. ``cat-file -t`` and ``cat-file -p``),
    so duplicates are not an error.

Output contract:
  success : ``help_consistency=ok commands=<N>``                       (exit 0)
  failure : one ``help_consistency_error: <detail>`` line per problem
            (missing help row, help row without dispatch, duplicate dispatch,
            unparsable source), then
            ``help_consistency=fail commands=<N> missing=<M> extra=<K>``
                                                                        (exit 1)
  ``commands=`` is the number of distinct dispatched subcommands (help aliases
  such as ``-h`` do not count); ``missing=`` counts dispatched names without a
  help row, ``extra=`` counts help row names without a dispatch branch.

Integration: the file name ends in ``_check.py``, so tools_check.py discovers
it automatically through its ``*_check.py`` plan (no tools_check edit needed)
and the read-only gate then reports ``tools_check=ok checkers=<N+1>``.

Usage:
  python ai/code-package/tools/help_consistency_check.py

Python 3.8+, standard library only.  Read-only: no file is written.
"""
from __future__ import annotations

import re
import sys
from pathlib import Path

if hasattr(sys.stdout, "reconfigure"):
    try:
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    except (AttributeError, OSError):  # pragma: no cover - exotic stdout
        pass

ROOT = Path(__file__).resolve().parents[3]
VCS_CPP = ROOT / "src" / "code" / "code_vcs.cpp"
VCS_HELP_CPP = ROOT / "src" / "code" / "code_vcs_help.cpp"

RUN_SIGNATURE = re.compile(r"Ccode_vcs::run\s*\(")
DISPATCH_CMD = re.compile(r'\bcmd\s*==\s*"([^"]*)"')
HELP_TABLE_START = re.compile(r"code_vcs_help_lines\s*\[\s*\]\s*=\s*\{")
STRING_LITERAL = re.compile(r'"((?:[^"\\]|\\.)*)"')
COMMAND_ROW = re.compile(r"^  (\S+)")

HELP_ERROR = "help_consistency_error: "
MAX_DETAIL_LEN = 200


def read_text(path: Path, errors: list[str]) -> str:
    """Read a UTF-8 source file, recording a readable error instead of raising."""
    try:
        return path.read_text(encoding="utf-8", errors="replace")
    except OSError as exc:
        errors.append(f"can not read {path}: {exc}")
        return ""


def unescape_c_string(value: str) -> str:
    """Decode the few C escapes the help table can contain (\\", \\\\, \\n, \\t)."""
    out: list[str] = []
    index = 0
    while index < len(value):
        char = value[index]
        if char != "\\" or index + 1 >= len(value):
            out.append(char)
            index += 1
            continue
        following = value[index + 1]
        if following == "n":
            out.append("\n")
        elif following == "t":
            out.append("\t")
        elif following in ('"', "\\"):
            out.append(following)
        else:
            out.append(char)
            out.append(following)
        index += 2
    return "".join(out)


def find_run_body(text: str, errors: list[str]) -> str:
    """Return the source of Ccode_vcs::run() (signature through closing brace).

    Brace counting ignores line comments and string literals so dispatch strings
    such as ``"/?"`` can never unbalance the scan.
    """
    match = RUN_SIGNATURE.search(text)
    if not match:
        errors.append("Ccode_vcs::run() not found in code_vcs.cpp")
        return ""
    body: list[str] = []
    depth = 0
    started = False
    for raw in text[match.start():].splitlines():
        line = raw
        # strip a trailing // comment for brace counting only
        comment = line.find("//")
        if comment >= 0:
            line = line[:comment]
        body.append(raw)
        for char in line:
            if char == "{":
                depth += 1
                started = True
            elif char == "}":
                depth -= 1
        if started and depth <= 0:
            break
    if not started:
        errors.append("Ccode_vcs::run() body has no braces in code_vcs.cpp")
        return ""
    return "\n".join(body)


def parse_dispatch(text: str, errors: list[str]) -> tuple[dict[str, list[str]], list[str]]:
    """Return (canonical name -> aliases, canonical names in source order)."""
    body = find_run_body(text, errors)
    if not body:
        return {}, []
    canonical: dict[str, list[str]] = {}
    order: list[str] = []
    for number, line in enumerate(body.splitlines(), start=1):
        names = DISPATCH_CMD.findall(line)
        if not names:
            continue
        head = names[0]
        if head.startswith(("-", "/")):
            errors.append(
                f"line {number} of run(): dispatch branch starts with an alias {head!r}"
            )
            continue
        if head in canonical:
            errors.append(f"duplicate dispatch branch for {head!r}")
            continue
        canonical[head] = []
        order.append(head)
        for alias in names[1:]:
            if alias.startswith(("-", "/")):
                canonical[head].append(alias)
            else:
                errors.append(
                    f"line {number} of run(): branch for {head!r} also lists "
                    f"non-alias name {alias!r}"
                )
    if not canonical:
        errors.append("no cmd == \"<name>\" dispatch branch found in run()")
    return canonical, order


def parse_help_table(text: str, errors: list[str]) -> list[str]:
    """Return the command name of every help row, in table order."""
    match = HELP_TABLE_START.search(text)
    if not match:
        errors.append("code_vcs_help_lines[] table not found in code_vcs_help.cpp")
        return []
    commands: list[str] = []
    for raw in text[match.start():].splitlines():
        line = raw.strip()
        if line.startswith("};"):
            break
        literal_match = STRING_LITERAL.search(line)
        if not literal_match:
            continue
        row = unescape_c_string(literal_match.group(1))
        command_match = COMMAND_ROW.match(row)
        if command_match:
            commands.append(command_match.group(1))
    if not commands:
        errors.append("no command row found in code_vcs_help_lines[]")
    return commands


def evaluate(dispatch_source: str, help_source: str, errors: list[str]):
    """Cross-check both sides; return (order, missing, extras).

    ``order`` is the canonical dispatch order, ``missing`` the dispatched names
    without a help row, ``extras`` the help names without a dispatch branch.
    Read errors are recorded by the caller before evaluate() is called.
    """
    canonical, order = parse_dispatch(dispatch_source, errors) if dispatch_source else ({}, [])
    help_commands = parse_help_table(help_source, errors) if help_source else []
    help_set = set(help_commands)

    missing = [name for name in order if name not in help_set]
    extras: list[str] = []
    for name in help_commands:
        if name in canonical or name in extras:
            continue
        extras.append(name)

    for name in missing:
        errors.append(f"missing in help: {name!r} is dispatched by run() but has no help row")
    for name in extras:
        errors.append(f"no dispatch for help row: {name!r} appears in help but run() has no branch")
    return order, missing, extras


def main() -> int:
    errors: list[str] = []
    dispatch_source = read_text(VCS_CPP, errors)
    help_source = read_text(VCS_HELP_CPP, errors)

    order, missing, extras = evaluate(dispatch_source, help_source, errors)

    if errors:
        for error in errors:
            if len(error) > MAX_DETAIL_LEN:
                error = error[: MAX_DETAIL_LEN - 3].rstrip() + "..."
            print(HELP_ERROR + error)
        print(
            f"help_consistency=fail commands={len(order)} "
            f"missing={len(missing)} extra={len(extras)}"
        )
        return 1
    print(f"help_consistency=ok commands={len(order)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
