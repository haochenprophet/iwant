#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""opt_rule_proto.py - drive the code_cli optimizer from the opt_rule SQL seeds (P100).

P100 prototype of "opt_rule DB driven": doc/code-database/code_v3_opt_rules.sql
is the source of truth for the optimizer rule names.  This tool parses the
`INSERT INTO opt_rule ... VALUES` seed rows and, when --cli is given, executes
the real `code_cli.exe opt` action once per rule.  A rule that vanished from the
engine, a kdb that no longer loads or a seed list that shrank below the P61
count of 8 therefore fails the gate instead of a string comparison passing.

Data + command flow:

    code_v3_opt_rules.sql --parse--> [add_zero, const_fold, ...] (unique, sorted)
        |
        +--> code_cli opt <src> <kdb> "" --rules=<rule>    once per rule
        |       assert exit 0 and "opt_rules <rule>=<n>" in the output
        +--> code_cli opt <src> <kdb> "" --rules=bogus_rule
                assert exit != 0 (the engine rejects unknown rule names)

The third positional argument of `opt` is the code target (cpp|py), not a rule,
so the rule name is injected through the P85 `--rules=<rule>` CLI filter and the
target is left empty: the engine then prints opt_stats/opt_rules/opt_range and
exits 0 without generating source.  The child environment drops CODE_OPT_RULES,
CODE_OPT_RULE_FILE and CODE_OPT_RANGE, so an inherited filter or range can not
hide a rule that this tool is supposed to exercise.

Output (one line per parsed rule, then one summary line):

    opt_rule_proto_rule name=add_zero cli=ok
    ...
    opt_rule_proto=ok rules=8 cli_ok=8

Without --cli every rule prints cli=skip and the summary reports cli_ok=0; the
SQL side is still parsed and validated.  Errors print one
"opt_rule_proto_error: <detail>" line and exit 1: missing/unreadable/invalid SQL,
no opt_rule INSERT rows, fewer than 8 unique rule names (the P61 seed count), a
missing --cli/--kdb/--src path, a rule the engine rejects or whose opt_rules
line is absent, and a bogus_rule that the engine wrongly accepts.

Path defaults: --sql is doc/code-database/code_v3_opt_rules.sql, --kdb is
ai/code-package/validation/knowledge/cpp.kdb and --src is
ai/code-package/validation/samples/optimize.cpp (both relative to the repo
root).  A relative user path is looked up from the current directory first, then
from the repo root, ai/code-package and ai/code-package/validation, so
"--cli validation/code_cli.exe --kdb knowledge/cpp.kdb" works from the repo root
as well as from the package directory.

Examples:

    python ai/code-package/tools/opt_rule_proto.py
    python ai/code-package/tools/opt_rule_proto.py --cli validation/code_cli.exe --kdb knowledge/cpp.kdb

Only the standard library, Python 3.8+, UTF-8.  Read-only: the shared
code_cli.exe is only executed and no repository file is written.
"""
from __future__ import annotations

import argparse
import os
import re
import subprocess
import sys
from pathlib import Path

if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")

ROOT = Path(__file__).resolve().parents[3]
VALIDATION = ROOT / "ai" / "code-package" / "validation"
DEFAULT_SQL = ROOT / "doc" / "code-database" / "code_v3_opt_rules.sql"
DEFAULT_KDB = VALIDATION / "knowledge" / "cpp.kdb"
DEFAULT_SRC = VALIDATION / "samples" / "optimize.cpp"

# P61 seed count: the rule set this proto must be able to drive end to end.
MIN_RULES = 8
TABLE = "opt_rule"
BOGUS_RULE = "bogus_rule"
TIMEOUT_SECONDS = 120
DIGEST_LIMIT = 300
RULE_NAME_RE = re.compile(r"^[a-z_][a-z0-9_]*$")
INSERT_MODIFIERS = ("low_priority", "delayed", "high_priority", "ignore")
# MySQL backslash escapes accepted in a '...' literal ('' is handled first).
ESCAPES = {
    "0": "\0", "b": "\b", "n": "\n", "r": "\r", "t": "\t",
    "Z": "\x1a", "\\": "\\", "'": "'", '"': '"',
}


class ProtoError(Exception):
    """A failure printed as one opt_rule_proto_error line with exit code 1."""


class SqlError(Exception):
    """The SQL file does not look like a code_v3_opt_rules.sql seed file."""


def _error(message: str) -> int:
    print("opt_rule_proto_error: " + message)
    return 1


def _scan_string(text: str, start: int) -> tuple[str, int]:
    """Decode a '...' literal: '' -> ' and backslash escapes -> MySQL chars."""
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


def tokenize_sql(text: str) -> list[tuple[str, str]]:
    """Tokenize the SQL subset the seed file uses: comments, strings, words, punctuation."""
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
        if char.isalpha() or char == "_":
            begin = index
            while index < size and (text[index].isalnum() or text[index] == "_"):
                index += 1
            tokens.append(("ident", text[begin:index]))
            continue
        if char.isdigit() or (char in "+-" and index + 1 < size
                              and text[index + 1].isdigit()):
            begin = index
            index += 1
            while index < size and (text[index].isdigit() or text[index] == "."):
                index += 1
            tokens.append(("num", text[begin:index]))
            continue
        tokens.append(("punct", char))
        index += 1
    return tokens


def _is_word(token: tuple[str, str], word: str) -> bool:
    return token[0] == "ident" and token[1].lower() == word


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


def _read_paren_atoms(tokens: list[tuple[str, str]],
                      start: int) -> tuple[list[list[tuple[str, str]]], int]:
    """Read one parenthesised list as top-level comma separated token atoms."""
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


def _skip_statement(tokens: list[tuple[str, str]], start: int) -> int:
    """Return the index after the next ';' (or EOF): drops ON DUPLICATE ..."""
    total = len(tokens)
    index = start
    while index < total and tokens[index] != ("punct", ";"):
        index += 1
    return index + 1 if index < total else total


def _column_indexes(tokens: list[tuple[str, str]],
                    start: int) -> tuple[int, int]:
    """Read the optional INSERT column list; return (code index, next index)."""
    total = len(tokens)
    if start >= total or tokens[start] != ("punct", "("):
        return 0, start
    atoms, index = _read_paren_atoms(tokens, start)
    names = []
    for atom in atoms:
        if len(atom) != 1 or atom[0][0] != "ident":
            raise SqlError("opt_rule column list entry is not a plain name")
        names.append(atom[0][1].lower())
    if "code" not in names:
        raise SqlError("opt_rule column list has no `code` column")
    return names.index("code"), index


def _parse_insert(tokens: list[tuple[str, str]], start: int,
                  rules: list[str]) -> int:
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
    code_index, index = _column_indexes(tokens, index)
    if index >= total or not _is_word(tokens[index], "values"):
        raise SqlError("INSERT INTO opt_rule without VALUES")
    index += 1
    while True:
        if index >= total or tokens[index] != ("punct", "("):
            raise SqlError("VALUES tuple expected")
        atoms, index = _read_paren_atoms(tokens, index)
        if code_index >= len(atoms):
            raise SqlError("opt_rule VALUES row has no `code` value")
        atom = atoms[code_index]
        if len(atom) != 1 or atom[0][0] != "str":
            raise SqlError("opt_rule `code` value is not a single-quoted string")
        rules.append(atom[0][1])
        if index < total and tokens[index] == ("punct", ","):
            index += 1
            continue
        break
    return _skip_statement(tokens, index)


def parse_rule_names(text: str) -> list[str]:
    """Parse every INSERT INTO opt_rule row and return the unique sorted rule names."""
    tokens = tokenize_sql(text)
    rules: list[str] = []
    seen_insert = False
    index = 0
    total = len(tokens)
    while index < total:
        if _is_word(tokens[index], "insert"):
            seen_insert = True
            index = _parse_insert(tokens, index, rules)
            continue
        index += 1
    if not seen_insert:
        raise SqlError("no INSERT statement")
    if not rules:
        raise SqlError("no opt_rule INSERT rows")
    names = sorted(set(rules))
    for name in names:
        if not RULE_NAME_RE.match(name):
            raise SqlError("invalid opt_rule code %r" % name)
    return names


def _resolve_path(raw: str | None, default: Path | None, label: str) -> Path:
    """Resolve a user path against cwd, repo root, ai/code-package and validation."""
    if raw is None:
        if default is None:  # pragma: no cover - --cli is checked before this call
            raise ProtoError("%s not found: no path given" % label)
        return default
    candidate = Path(raw).expanduser()
    if candidate.is_absolute():
        return candidate
    bases = [Path.cwd(), ROOT, ROOT / "ai" / "code-package", VALIDATION]
    tried = []
    for base in bases:
        path = base / candidate
        tried.append(str(path))
        if path.is_file():
            return path.resolve()
    raise ProtoError("%s not found: %s (tried %s)" % (label, raw, ", ".join(tried)))


def _require_file(path: Path, label: str) -> None:
    if not path.is_file():
        raise ProtoError("%s not found: %s" % (label, path))


def _child_env() -> dict[str, str]:
    """Drop inherited opt filters/ranges so the per-rule run is what the seed says."""
    env = dict(os.environ)
    for name in ("CODE_OPT_RULES", "CODE_OPT_RULE_FILE", "CODE_OPT_RANGE"):
        env.pop(name, None)
    return env


def _digest(output: str, limit: int = DIGEST_LIMIT) -> str:
    """First error-looking line, else first non-empty line, for error messages."""
    lines = [line.strip() for line in output.splitlines() if line.strip()]
    for line in lines:
        if "error" in line.lower():
            return line[:limit]
    return lines[0][:limit] if lines else "<no output>"


def _run_opt(cli: Path, src: Path, kdb: Path, rule: str) -> subprocess.CompletedProcess:
    """Run one filtered opt pass; timeout/OS errors become ProtoError."""
    cmd = [str(cli), "opt", str(src), str(kdb), "", "--rules=" + rule]
    try:
        return subprocess.run(
            cmd,
            capture_output=True,
            text=True,
            encoding="utf-8",
            errors="replace",
            timeout=TIMEOUT_SECONDS,
            env=_child_env(),
        )
    except subprocess.TimeoutExpired:
        raise ProtoError("cli timeout after %ds: %s"
                         % (TIMEOUT_SECONDS, " ".join(cmd)))
    except OSError as exc:
        raise ProtoError("can not run cli %s: %s" % (cli, exc))


def _check_rule(cli: Path, src: Path, kdb: Path, rule: str) -> None:
    """Assert the engine accepts the rule and reports its opt_rules counter."""
    proc = _run_opt(cli, src, kdb, rule)
    output = (proc.stdout or "") + (proc.stderr or "")
    if proc.returncode != 0:
        raise ProtoError("rule=%s cli exit=%d: %s"
                         % (rule, proc.returncode, _digest(output)))
    marker = re.compile(r"\bopt_rules\b[^\n]*\b%s=(\d+)\b" % re.escape(rule))
    if marker.search(output) is None:
        raise ProtoError("rule=%s cli output lacks 'opt_rules %s=': %s"
                         % (rule, rule, _digest(output)))


def _check_bogus_rule(cli: Path, src: Path, kdb: Path) -> None:
    """Assert the engine rejects an unknown rule name (non-zero exit)."""
    proc = _run_opt(cli, src, kdb, BOGUS_RULE)
    if proc.returncode == 0:
        output = (proc.stdout or "") + (proc.stderr or "")
        raise ProtoError("engine accepted unknown rule %r: %s"
                         % (BOGUS_RULE, _digest(output)))


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        description="validate the opt_rule SQL seeds and drive code_cli opt from them",
        epilog="example: opt_rule_proto.py --cli validation/code_cli.exe "
               "--kdb knowledge/cpp.kdb")
    parser.add_argument(
        "--cli", default=None, metavar="PATH",
        help="code_cli executable; when given, every parsed rule is executed "
             "through the real optimizer (default: SQL-only check, cli=skip)")
    parser.add_argument(
        "--kdb", default=None, metavar="PATH",
        help="language knowledge base for opt (default: "
             "ai/code-package/validation/knowledge/cpp.kdb)")
    parser.add_argument(
        "--src", default=None, metavar="PATH",
        help="source file for opt (default: "
             "ai/code-package/validation/samples/optimize.cpp)")
    parser.add_argument(
        "--sql", default=None, metavar="PATH",
        help="opt_rule seed SQL (default: "
             "doc/code-database/code_v3_opt_rules.sql)")
    return parser


def _load_rules(sql_path: Path) -> list[str]:
    """Read and parse the seed SQL, mapping every failure to ProtoError."""
    _require_file(sql_path, "sql")
    try:
        text = sql_path.read_text(encoding="utf-8-sig")
    except UnicodeDecodeError as exc:
        raise ProtoError("sql is not valid UTF-8: %s (%s)" % (sql_path, exc))
    except OSError as exc:
        raise ProtoError("can not read sql %s: %s" % (sql_path, exc))
    try:
        rules = parse_rule_names(text)
    except SqlError as exc:
        raise ProtoError("sql parse failed: %s" % exc)
    if len(rules) < MIN_RULES:
        raise ProtoError("too few opt rules: %d < %d parsed from %s"
                         % (len(rules), MIN_RULES, sql_path.name))
    return rules


def _run(args: argparse.Namespace) -> int:
    rules = _load_rules(_resolve_path(args.sql, DEFAULT_SQL, "sql"))
    cli_ok = 0
    if args.cli is None:
        for rule in rules:
            print("opt_rule_proto_rule name=%s cli=skip" % rule)
    else:
        cli = _resolve_path(args.cli, None, "--cli")
        _require_file(cli, "cli")
        kdb = _resolve_path(args.kdb, DEFAULT_KDB, "--kdb")
        src = _resolve_path(args.src, DEFAULT_SRC, "--src")
        _require_file(kdb, "kdb")
        _require_file(src, "src")
        for rule in rules:
            _check_rule(cli, src, kdb, rule)
            cli_ok += 1
            print("opt_rule_proto_rule name=%s cli=ok" % rule)
        _check_bogus_rule(cli, src, kdb)
    print("opt_rule_proto=ok rules=%d cli_ok=%d" % (len(rules), cli_ok))
    return 0


def main(argv: list[str] | None = None) -> int:
    args = build_parser().parse_args(argv)
    try:
        return _run(args)
    except ProtoError as exc:
        return _error(str(exc))


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
