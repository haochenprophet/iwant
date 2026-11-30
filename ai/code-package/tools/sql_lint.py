#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""sql_lint.py - P91 offline structural linter for the MySQL schema scripts.

No MySQL server is contacted: every file matched by --glob under --dir is
scanned and checked for structural problems:

  * comments stripped (-- and # line comments, /* */ block comments) and
    statements split on ';' (or on the mysql-client DELIMITER command, which is
    honored for CREATE PROCEDURE bodies) while separators inside single/double
    quoted strings or backticked identifiers never split a statement;
  * balanced parentheses per statement;
  * CREATE TABLE [IF NOT EXISTS] <name> (<definition>) ENGINE=<engine>;
  * INSERT INTO <table> [(columns)] VALUES (...),(...): every row must carry
    exactly one value per listed column, and ON DUPLICATE KEY UPDATE must have
    at least one well-shaped "column = value" assignment;
  * dangerous statements: DROP DATABASE and TRUNCATE are errors,
    DELETE FROM without WHERE, GRANT and REVOKE are warnings.

Read-only statements are accepted as-is: CREATE OR REPLACE VIEW, ALTER, USE,
SET, SELECT, CALL, DROP PROCEDURE and comment-only statements are not flagged.

Usage:
  python ai/code-package/tools/sql_lint.py [--dir DIR] [--glob PATTERN] [--strict]

Output (one line per problem, then one summary line):
  sql_lint_issue file=<name> stmt=<n> warn|error: <message>
  sql_lint=ok files=N statements=M warnings=W
  sql_lint=fail files=N statements=M warnings=W errors=E

Exit code: 0 when no error (and no warning with --strict), else 1.
"""
from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")

ROOT = Path(__file__).resolve().parents[3]
DEFAULT_DIR = "doc/code-database"
DEFAULT_GLOB = "*.sql"
QUOTES = ("'", '"', "`")

# ---------------------------------------------------------------------------
# statement splitting: comments, strings, DELIMITER
# ---------------------------------------------------------------------------

CREATE_TABLE_RE = re.compile(
    r"^\s*CREATE\s+(?:TEMPORARY\s+)?TABLE\s+(?P<ine>IF\s+NOT\s+EXISTS\s+)?", re.I)
TABLE_NAME_RE = re.compile(
    r"^\s*(?P<name>(?:`[^`]+`|[\w$]+)(?:\s*\.\s*(?:`[^`]+`|[\w$]+))?)")
DERIVED_TABLE_RE = re.compile(r"^(?:LIKE\b|AS\s+SELECT\b|SELECT\b)", re.I)
INSERT_RE = re.compile(
    r"^\s*INSERT\s+(?:(?:LOW_PRIORITY|DELAYED|HIGH_PRIORITY|IGNORE)\s+)*INTO\s+", re.I)
TABLE_REF_RE = re.compile(r"(?:`[^`]+`|[\w$]+)(?:\s*\.\s*(?:`[^`]+`|[\w$]+))?")
COLUMN_RE = re.compile(r"^(?:`[^`]+`|[\w$]+)$")
ASSIGN_LHS_RE = re.compile(
    r"^(?:`[^`]+`|[\w$]+)(?:\s*\.\s*(?:`[^`]+`|[\w$]+))?\s*=")
VALUES_CALL_RE = re.compile(r"\bVALUES\s*\(\s*([^()]*?)\s*\)", re.I)
ENGINE_RE = re.compile(r"\bENGINE\s*=\s*([A-Za-z0-9_]+)?", re.I)
ON_DUP_PREFIX_RE = re.compile(r"\s*ON\s+DUPLICATE\s+KEY\s+UPDATE\b", re.I)
ON_DUP_KEY_RE = re.compile(r"\s*ON\s+DUPLICATE\s+KEY\b", re.I)
ON_DUP_RE = re.compile(r"\s*ON\s+DUPLICATE\b", re.I)
ON_DUP_SEARCH_RE = re.compile(r"\bON\s+DUPLICATE\b", re.I)
DELETE_FROM_RE = re.compile(
    r"\bDELETE\s+(?:(?:LOW_PRIORITY|QUICK|IGNORE)\s+)*FROM\b", re.I)
DROP_DATABASE_RE = re.compile(r"\bDROP\s+DATABASE\b", re.I)
TRUNCATE_RE = re.compile(r"\bTRUNCATE\b", re.I)
GRANT_RE = re.compile(r"\bGRANT\b", re.I)
REVOKE_RE = re.compile(r"\bREVOKE\b", re.I)
WHERE_RE = re.compile(r"\bWHERE\b", re.I)


def skip_quoted(text: str, start: int) -> tuple[int, bool]:
    """Return (index past the quote, closed) for the quote starting at start."""
    quote = text[start]
    i = start + 1
    n = len(text)
    while i < n:
        ch = text[i]
        if ch == "\\":
            i += 2
            continue
        if ch == quote:
            if i + 1 < n and text[i + 1] == quote:  # doubled quote = literal
                i += 2
                continue
            return i + 1, True
        i += 1
    return n, False


def split_statements(text: str) -> tuple[list[str], list[tuple[int, str, str]]]:
    """Split SQL text into statements, dropping comments; return (statements, issues).

    A statement's text keeps its strings/identifiers verbatim so later checks can
    read identifiers, but comment text is replaced by a single space.  The
    mysql-client DELIMITER command is consumed and never counted as a statement.
    """
    statements: list[str] = []
    issues: list[tuple[int, str, str]] = []
    buf: list[str] = []
    has_code = False
    delimiter = ";"
    i = 0
    n = len(text)

    while i < n:
        ch = text[i]
        stmt_no = len(statements) + 1

        # -- line comment (MySQL also accepts #).  Strings are handled further
        # down, so a comment marker inside a literal is never seen here.
        if text.startswith("--", i) or ch == "#":
            newline = text.find("\n", i)
            i = n if newline < 0 else newline
            buf.append(" ")
            continue

        # /* ... */ block comment (including /*! ... */ and /*+ ... */ hints)
        if text.startswith("/*", i):
            close = text.find("*/", i + 2)
            if close < 0:
                issues.append((stmt_no, "error", "unterminated /* block comment"))
                i = n
            else:
                i = close + 2
            buf.append(" ")
            continue

        # quoted string or backticked identifier: keep it verbatim
        if ch in QUOTES:
            end, closed = skip_quoted(text, i)
            if not closed:
                issues.append((stmt_no, "error", "unterminated %s quote" % ch))
            buf.append(text[i:end])
            has_code = True
            i = end
            continue

        # mysql-client DELIMITER command: only at the start of a line and of a
        # statement (e.g. "DELIMITER $$" before CREATE PROCEDURE ... END$$).
        if (not has_code and text[i:i + 9].upper() == "DELIMITER"
                and (i + 9 >= n or text[i + 9] in " \t\r\n")):
            line_start = text.rfind("\n", 0, i) + 1
            if not text[line_start:i].strip():
                line_end = text.find("\n", i)
                if line_end < 0:
                    line_end = n
                value = text[i + 9:line_end].strip()
                if value:
                    delimiter = value
                else:
                    issues.append((stmt_no, "error", "DELIMITER without a delimiter token"))
                i = line_end
                continue

        if text.startswith(delimiter, i):
            statement = "".join(buf).strip()
            if statement:
                statements.append(statement)
            buf = []
            has_code = False
            i += len(delimiter)
            continue

        buf.append(ch)
        if not ch.isspace():
            has_code = True
        i += 1

    # A trailing statement without the final delimiter is accepted (the mysql
    # client executes the remaining buffer at EOF).
    statement = "".join(buf).strip()
    if statement:
        statements.append(statement)
    return statements, issues


# ---------------------------------------------------------------------------
# small scan helpers
# ---------------------------------------------------------------------------

def mask_literals(stmt: str) -> str:
    """Blank out string/identifier contents while keeping the exact length.

    Keywords such as DROP, DELETE or ENGINE that only occur inside a literal or
    a backticked identifier therefore cannot trigger a false finding, and the
    offsets stay aligned with the original statement.
    """
    out: list[str] = []
    i = 0
    n = len(stmt)
    while i < n:
        ch = stmt[i]
        if ch in QUOTES:
            end, _closed = skip_quoted(stmt, i)
            out.append(ch)
            out.append(" " * (end - i - 1))
            i = end
        else:
            out.append(ch)
            i += 1
    return "".join(out)


def find_matching_paren(text: str, start: int) -> int:
    """Return the index of the ')' matching the '(' at start, or -1."""
    depth = 0
    i = start
    n = len(text)
    while i < n:
        ch = text[i]
        if ch in QUOTES:
            i, _closed = skip_quoted(text, i)
            continue
        if ch == "(":
            depth += 1
        elif ch == ")":
            depth -= 1
            if depth == 0:
                return i
        i += 1
    return -1


def split_top_level(text: str, separator: str) -> list[str]:
    """Split on separator outside strings and nested parentheses."""
    parts: list[str] = []
    start = 0
    depth = 0
    i = 0
    n = len(text)
    while i < n:
        ch = text[i]
        if ch in QUOTES:
            i, _closed = skip_quoted(text, i)
            continue
        if ch == "(":
            depth += 1
        elif ch == ")":
            if depth > 0:
                depth -= 1
        elif ch == separator and depth == 0:
            parts.append(text[start:i])
            start = i + 1
        i += 1
    parts.append(text[start:])
    return parts


def count_values(body: str) -> int:
    """Count the comma-separated values of one VALUES (...) tuple."""
    if not body.strip():
        return 0
    return len(split_top_level(body, ","))


def shorten(text: str, limit: int = 48) -> str:
    compact = " ".join(text.split())
    return compact if len(compact) <= limit else compact[:limit] + "..."


# ---------------------------------------------------------------------------
# per-statement checks
# ---------------------------------------------------------------------------

def check_parens(masked: str, stmt_no: int, issues: list[tuple[int, str, str]]) -> None:
    depth = 0
    for ch in masked:
        if ch == "(":
            depth += 1
        elif ch == ")":
            depth -= 1
            if depth < 0:
                issues.append((stmt_no, "error",
                               "unbalanced parentheses: unexpected ')' without '('"))
                return
    if depth > 0:
        issues.append((stmt_no, "error",
                       "unbalanced parentheses: %d unclosed '('" % depth))


def check_danger(masked: str, stmt_no: int, issues: list[tuple[int, str, str]]) -> None:
    if DROP_DATABASE_RE.search(masked):
        issues.append((stmt_no, "error", "DROP DATABASE is destructive"))
    if TRUNCATE_RE.search(masked):
        issues.append((stmt_no, "error", "TRUNCATE is destructive"))
    if DELETE_FROM_RE.search(masked) and not WHERE_RE.search(masked):
        issues.append((stmt_no, "warn", "DELETE FROM without WHERE clause"))
    if GRANT_RE.search(masked):
        issues.append((stmt_no, "warn", "GRANT changes privileges"))
    if REVOKE_RE.search(masked):
        issues.append((stmt_no, "warn", "REVOKE changes privileges"))


def check_create_table(stmt: str, masked: str, stmt_no: int,
                       issues: list[tuple[int, str, str]]) -> None:
    match = CREATE_TABLE_RE.match(stmt)
    if not match:
        return
    if not match.group("ine"):
        issues.append((stmt_no, "warn",
                       "CREATE TABLE without IF NOT EXISTS (script is not rerunnable)"))
    rest = stmt[match.end():]
    name_match = TABLE_NAME_RE.match(rest)
    if not name_match:
        issues.append((stmt_no, "error", "CREATE TABLE without a table name"))
        return
    table = name_match.group("name")
    after_name = rest[name_match.end():]
    after_stripped = after_name.lstrip()
    derived = DERIVED_TABLE_RE.match(after_stripped)

    if not after_stripped.startswith("("):
        if derived:
            issues.append((stmt_no, "warn",
                           "CREATE TABLE %s: LIKE/AS SELECT form has no ENGINE= clause"
                           % shorten(table)))
            return
        issues.append((stmt_no, "error",
                       "CREATE TABLE %s: missing column definition list" % shorten(table)))
        return

    engine = ENGINE_RE.search(masked)
    if not engine:
        issues.append((stmt_no, "error",
                       "CREATE TABLE %s: missing ENGINE= clause" % shorten(table)))
    elif not engine.group(1):
        issues.append((stmt_no, "error",
                       "CREATE TABLE %s: ENGINE= without an engine name" % shorten(table)))


def check_on_duplicate(stmt: str, masked: str, start: int, stmt_no: int,
                       issues: list[tuple[int, str, str]]) -> None:
    """Validate the ON DUPLICATE KEY UPDATE clause that starts at offset start."""
    full = ON_DUP_PREFIX_RE.match(masked[start:])
    if not full:
        if ON_DUP_KEY_RE.match(masked[start:]):
            issues.append((stmt_no, "error", "ON DUPLICATE KEY without UPDATE"))
        elif ON_DUP_RE.match(masked[start:]):
            issues.append((stmt_no, "error", "ON DUPLICATE without KEY UPDATE"))
        else:
            issues.append((stmt_no, "error",
                           "unexpected ON clause (expected ON DUPLICATE KEY UPDATE)"))
        return
    body = stmt[start + full.end():].strip()
    if not body:
        issues.append((stmt_no, "error", "ON DUPLICATE KEY UPDATE without assignments"))
        return
    for part in split_top_level(body, ","):
        part = part.strip()
        if not part:
            issues.append((stmt_no, "error", "ON DUPLICATE KEY UPDATE: empty assignment"))
            continue
        lhs = ASSIGN_LHS_RE.match(part)
        if not lhs:
            issues.append((stmt_no, "error",
                           "ON DUPLICATE KEY UPDATE: malformed assignment %r"
                           % shorten(part)))
            continue
        rhs = part[lhs.end():].strip()
        if not rhs:
            issues.append((stmt_no, "error",
                           "ON DUPLICATE KEY UPDATE: assignment %r has no value"
                           % shorten(part)))
            continue
        for inner in VALUES_CALL_RE.findall(rhs):
            if not COLUMN_RE.match(inner.strip()):
                issues.append((stmt_no, "error",
                               "ON DUPLICATE KEY UPDATE: VALUES(...) needs a column "
                               "name, got %r" % shorten(inner.strip())))


def check_insert(stmt: str, masked: str, stmt_no: int,
                 issues: list[tuple[int, str, str]]) -> None:
    match = INSERT_RE.match(stmt)
    if not match:
        return
    pos = match.end()
    table_match = TABLE_REF_RE.match(stmt[pos:])
    if not table_match:
        issues.append((stmt_no, "error", "INSERT without a table name"))
        return
    table = table_match.group(0).strip()
    pos += table_match.end()
    while pos < len(stmt) and stmt[pos].isspace():
        pos += 1

    columns: list[str] | None = None
    if pos < len(stmt) and stmt[pos] == "(":
        remainder = masked[pos + 1:].lstrip()
        # A leading SELECT/WITH/TABLE means the parenthesis wraps a query, not a
        # column list: INSERT INTO t (SELECT ...) is accepted.
        if re.match(r"(?:SELECT|WITH|TABLE)\b", remainder, re.I):
            return
        close = find_matching_paren(stmt, pos)
        if close < 0:
            return  # unbalanced parentheses are already reported
        body = stmt[pos + 1:close]
        columns = [column.strip() for column in split_top_level(body, ",")]
        for column in columns:
            if not COLUMN_RE.match(column):
                issues.append((stmt_no, "error",
                               "INSERT INTO %s: invalid column list entry %r"
                               % (shorten(table), shorten(column))))
        pos = close + 1

    keyword_match = re.match(r"\s*([A-Za-z_]+)", masked[pos:])
    if not keyword_match:
        issues.append((stmt_no, "error",
                       "INSERT INTO %s: missing VALUES or SELECT" % shorten(table)))
        return
    keyword = keyword_match.group(1).upper()
    if keyword in ("SELECT", "WITH", "TABLE", "SET"):
        # INSERT ... SELECT / INSERT ... SET: no fixed VALUES tuple to count.
        dup = ON_DUP_SEARCH_RE.search(masked[pos:])
        if dup:
            check_on_duplicate(stmt, masked, pos + dup.start(), stmt_no, issues)
        return
    if keyword != "VALUES":
        issues.append((stmt_no, "error",
                       "INSERT INTO %s: expected VALUES or SELECT, got %r"
                       % (shorten(table), keyword)))
        return

    pos += keyword_match.end()
    rows: list[int] = []
    while True:
        while pos < len(stmt) and stmt[pos].isspace():
            pos += 1
        if pos >= len(stmt) or stmt[pos] != "(":
            break
        close = find_matching_paren(stmt, pos)
        if close < 0:
            return  # unbalanced parentheses are already reported
        rows.append(count_values(stmt[pos + 1:close]))
        pos = close + 1
        while pos < len(stmt) and stmt[pos].isspace():
            pos += 1
        if pos < len(stmt) and stmt[pos] == ",":
            pos += 1
            continue
        break

    if not rows:
        issues.append((stmt_no, "error",
                       "INSERT INTO %s: VALUES without a row tuple" % shorten(table)))
        return
    if columns is not None:
        for row_no, values in enumerate(rows, 1):
            if values != len(columns):
                issues.append((stmt_no, "error",
                               "INSERT INTO %s: row %d has %d values, %d columns"
                               % (shorten(table), row_no, values, len(columns))))
    elif len(set(rows)) > 1:
        issues.append((stmt_no, "error",
                       "INSERT INTO %s: rows have inconsistent value counts %s"
                       % (shorten(table), sorted(set(rows)))))

    masked_tail = masked[pos:].strip()
    if masked_tail:
        if re.match(r"ON\b", masked_tail, re.I):
            check_on_duplicate(stmt, masked, pos, stmt_no, issues)
        elif not masked_tail.startswith(")"):
            # A leading ')' is a stray closing parenthesis: check_parens already
            # reported it, so do not warn about the fragment again.
            issues.append((stmt_no, "warn",
                           "INSERT INTO %s: unexpected trailing clause %r"
                           % (shorten(table), shorten(stmt[pos:].strip()))))


def check_statement(stmt: str, stmt_no: int,
                    issues: list[tuple[int, str, str]]) -> None:
    masked = mask_literals(stmt)
    check_parens(masked, stmt_no, issues)
    check_danger(masked, stmt_no, issues)
    check_create_table(stmt, masked, stmt_no, issues)
    check_insert(stmt, masked, stmt_no, issues)


# ---------------------------------------------------------------------------
# driver
# ---------------------------------------------------------------------------

def read_sql(path: Path, issues: list[tuple[int, str, str]]) -> str:
    try:
        raw = path.read_bytes()
    except OSError as exc:
        issues.append((0, "error", "cannot read file: %s" % exc))
        return ""
    try:
        return raw.decode("utf-8-sig")
    except UnicodeDecodeError as exc:
        issues.append((0, "error", "not valid UTF-8: %s" % exc))
        return raw.decode("utf-8-sig", errors="replace")


def collect_files(target: Path, pattern: str) -> list[Path]:
    try:
        return sorted(path for path in target.glob(pattern) if path.is_file())
    except OSError:
        return []


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="Offline structural linter for the iwant MySQL schema scripts (P91).")
    parser.add_argument("--dir", default=DEFAULT_DIR,
                        help="directory to scan, relative to the repository root "
                             "(default: %s)" % DEFAULT_DIR)
    parser.add_argument("--glob", default=DEFAULT_GLOB,
                        help="file pattern inside --dir (default: %s)" % DEFAULT_GLOB)
    parser.add_argument("--strict", action="store_true",
                        help="treat warnings as failures too")
    args = parser.parse_args(argv)

    target = Path(args.dir)
    if not target.is_absolute():
        target = ROOT / target
    if not target.is_dir():
        print("sql_lint_error: directory not found: %s" % target)
        return 1

    files = collect_files(target, args.glob)
    if not files:
        print("sql_lint_error: no %r file found under %s" % (args.glob, target))
        return 1

    total_statements = 0
    warnings = 0
    errors = 0
    for path in files:
        issues: list[tuple[int, str, str]] = []
        text = read_sql(path, issues)
        statements, lex_issues = split_statements(text)
        issues.extend(lex_issues)
        for stmt_no, statement in enumerate(statements, 1):
            check_statement(statement, stmt_no, issues)
        total_statements += len(statements)

        for stmt_no, level, message in issues:
            print("sql_lint_issue file=%s stmt=%d %s: %s"
                  % (path.name, stmt_no, level, message))
        warnings += sum(1 for issue in issues if issue[1] == "warn")
        errors += sum(1 for issue in issues if issue[1] == "error")

    failed = errors > 0 or (args.strict and warnings > 0)
    summary = "sql_lint=%s files=%d statements=%d warnings=%d" % (
        "fail" if failed else "ok", len(files), total_statements, warnings)
    if failed:
        summary += " errors=%d" % errors
    print(summary)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
