#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""sqlite_sim.py - P92 offline SQLite simulation of the MySQL schema + generated SQL.

Builds an in-memory SQLite database from the CREATE TABLE statements found under
--schema-dir (doc/code-database by default), then executes every statement of every
--sql file against it.  Nothing is written to disk: the database lives and dies in
process memory.

Dialect conversion, schema side (MySQL 8.0 -> SQLite):
  * MySQL backtick identifiers are rewritten as SQLite double-quoted identifiers.
    "Removing backticks" must not unquote names such as `when`/`where`/`key`,
    which are SQLite keywords;
  * table options after the column list (ENGINE=..., DEFAULT CHARSET=...,
    COLLATE=..., COMMENT=...) are dropped;
  * ENUM(...) -> TEXT;
  * UNSIGNED is dropped and AUTO_INCREMENT columns also lose NOT NULL, so an
    INSERT that omits the surrogate id works (a SQLite rowid table allows NULL in
    a table-level PRIMARY KEY);
  * "ON UPDATE CURRENT_TIMESTAMP" is dropped, "DEFAULT CURRENT_TIMESTAMP" kept;
  * column COMMENT '...' clauses are dropped;
  * UNIQUE KEY name (col(191), ...) -> UNIQUE ("col", ...): the MySQL index prefix
    length is removed; plain KEY/INDEX definitions are dropped (no query planner
    here), PRIMARY KEY / FOREIGN KEY / CONSTRAINT / CHECK are kept;
  * CREATE OR REPLACE VIEW, INSERT seeds and ALTER statements in the schema scripts
    are not executed (only CREATE TABLE is needed to reach every simulated table).

Dialect conversion, input SQL side:
  * backticks -> double-quoted identifiers;
  * INSERT ... ON DUPLICATE KEY UPDATE ... is converted to
    INSERT OR REPLACE ... : the ON DUPLICATE tail (which uses MySQL-only
    VALUES(col)) is dropped and the insert mode is rewritten.  This choice is
    named on stderr (sqlite_sim_note) so stdout keeps one summary line;
  * MySQL INSERT modifiers (LOW_PRIORITY / DELAYED / HIGH_PRIORITY / IGNORE) and
    "REPLACE INTO" are mapped onto INSERT OR REPLACE / INSERT OR IGNORE;
  * string escaping is kept exactly as written by the generating tool.

Usage:
  python ai/code-package/tools/sqlite_sim.py --sql TREE.sql,OPT.sql
  python ai/code-package/tools/sqlite_sim.py --sql BAD.sql --keep
  python ai/code-package/tools/sqlite_sim.py --sql X.sql --schema-dir -

Output:
  stdout: sqlite_sim=ok files=N statements=M rows=R tables=T   (success)
          sqlite_sim_error: file=... stmt=<n>: <sqlite error>   (failure)
  stderr: sqlite_sim_note: mysql->sqlite: backticks->double quotes;
          ON DUPLICATE KEY UPDATE->INSERT OR REPLACE   (success, documents the
          dialect choices above)

--keep prints the offending input statement summary on failure (still no file is
written).  Exit code: 0 on success, 1 on any failure.
"""
from __future__ import annotations

import argparse
import re
import sqlite3
import sys
from pathlib import Path

if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")

ROOT = Path(__file__).resolve().parents[3]
DEFAULT_SCHEMA_DIR = "doc/code-database"
SCHEMA_GLOB = "*.sql"
NO_SCHEMA = "-"
QUOTES = ("'", '"', "`")

CREATE_TABLE_RE = re.compile(
    r"^\s*CREATE\s+(?:TEMPORARY\s+)?TABLE\s+(?:IF\s+NOT\s+EXISTS\s+)?", re.I)
INSERT_MODE_RE = re.compile(
    r"(?is)^(\s*)INSERT\s+(?P<mods>(?:(?:LOW_PRIORITY|DELAYED|HIGH_PRIORITY|IGNORE|QUICK)\s+)*)")
REPLACE_INTO_RE = re.compile(r"(?is)^(\s*)REPLACE\s+INTO\b")
ON_DUP_RE = re.compile(r"\bON\s+DUPLICATE\s+KEY\s+UPDATE\b", re.I)
UNIQUE_KEY_RE = re.compile(
    r"(?is)^\s*UNIQUE\s+(?:KEY|INDEX)\s*(?:`[^`]+`|[\w$]+)?\s*")
PLAIN_KEY_RE = re.compile(r"(?is)^\s*(?:KEY|INDEX)\b")
CONSTRAINT_RE = re.compile(
    r"(?is)^\s*(?:PRIMARY\s+KEY\b|CONSTRAINT\b|FOREIGN\s+KEY\b|CHECK\b|UNIQUE\b)")
PREFIX_LEN_RE = re.compile(r"(?<=[`\w$\"'])\s*\(\s*\d+\s*\)")
NOTE_LINE = ("sqlite_sim_note: mysql->sqlite: backticks->double quotes; "
             "ON DUPLICATE KEY UPDATE->INSERT OR REPLACE")


# ---------------------------------------------------------------------------
# lexer helpers: quoted strings/identifiers and comments
# ---------------------------------------------------------------------------

def skip_quoted(text: str, start: int, quote: str) -> int:
    """Return the index just past the quote that starts at ``start``.

    MySQL-style backslash escapes and doubled quote characters are honored, so a
    generator that escaped a literal as '\\'' or '' never ends a statement early.
    """
    i = start + 1
    n = len(text)
    while i < n:
        ch = text[i]
        if ch == "\\":
            i += 2
            continue
        if ch == quote:
            if i + 1 < n and text[i + 1] == quote:
                i += 2
                continue
            return i + 1
        i += 1
    return n


def split_statements(text: str) -> list[str]:
    """Split a SQL script on ';', dropping --, # and /* */ comments.

    Separators inside single/double quoted strings or backticked identifiers are
    ignored.  Comment text is replaced by a space and statements are stripped, so
    comment-only fragments disappear.
    """
    statements: list[str] = []
    buf: list[str] = []
    i = 0
    n = len(text)
    while i < n:
        ch = text[i]
        if text.startswith("--", i) or ch == "#":
            newline = text.find("\n", i)
            i = n if newline < 0 else newline
            buf.append(" ")
            continue
        if text.startswith("/*", i):
            close = text.find("*/", i + 2)
            i = n if close < 0 else close + 2
            buf.append(" ")
            continue
        if ch in QUOTES:
            end = skip_quoted(text, i, ch)
            buf.append(text[i:end])
            i = end
            continue
        if ch == ";":
            statement = "".join(buf).strip()
            if statement:
                statements.append(statement)
            buf = []
            i += 1
            continue
        buf.append(ch)
        i += 1
    statement = "".join(buf).strip()
    if statement:
        statements.append(statement)
    return statements


def mask_literals(stmt: str) -> str:
    """Blank out string/identifier contents, keeping the exact length and quotes."""
    out: list[str] = []
    i = 0
    n = len(stmt)
    while i < n:
        ch = stmt[i]
        if ch in QUOTES:
            end = skip_quoted(stmt, i, ch)
            out.append(ch)
            out.append(" " * (end - i - 1))
            i = end
        else:
            out.append(ch)
            i += 1
    return "".join(out)


def find_matching_paren(text: str, start: int) -> int:
    """Return the index of the ')' matching the '(' at ``start``, or -1."""
    depth = 0
    i = start
    n = len(text)
    while i < n:
        ch = text[i]
        if ch in QUOTES:
            i = skip_quoted(text, i, ch)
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
    """Split on ``separator`` outside strings and nested parentheses."""
    parts: list[str] = []
    start = 0
    depth = 0
    i = 0
    n = len(text)
    while i < n:
        ch = text[i]
        if ch in QUOTES:
            i = skip_quoted(text, i, ch)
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


def collapse_spaces(text: str) -> str:
    """Collapse whitespace runs outside quoted segments."""
    out: list[str] = []
    i = 0
    n = len(text)
    while i < n:
        ch = text[i]
        if ch in QUOTES:
            end = skip_quoted(text, i, ch)
            out.append(text[i:end])
            i = end
            continue
        if ch.isspace():
            if out and not out[-1].endswith(" "):
                out.append(" ")
            i += 1
            continue
        out.append(ch)
        i += 1
    return "".join(out).strip()


# ---------------------------------------------------------------------------
# identifier conversion (MySQL backticks -> SQLite double quotes)
# ---------------------------------------------------------------------------

def convert_identifiers(text: str) -> str:
    """Rewrite backticked identifiers as double-quoted SQLite identifiers.

    Single/double quoted strings are copied verbatim, so a backtick inside a
    literal (e.g. a default value) is never touched.  A doubled backtick inside an
    identifier becomes one literal backtick, then is escaped for the double-quote
    form.
    """
    out: list[str] = []
    i = 0
    n = len(text)
    while i < n:
        ch = text[i]
        if ch in ("'", '"'):
            end = skip_quoted(text, i, ch)
            out.append(text[i:end])
            i = end
            continue
        if ch == "`":
            buf: list[str] = []
            i += 1
            while i < n:
                if text[i] == "`":
                    if i + 1 < n and text[i + 1] == "`":
                        buf.append("`")
                        i += 2
                        continue
                    i += 1
                    break
                buf.append(text[i])
                i += 1
            out.append('"' + "".join(buf).replace('"', '""') + '"')
            continue
        out.append(ch)
        i += 1
    return "".join(out)


# ---------------------------------------------------------------------------
# MySQL schema -> SQLite CREATE TABLE
# ---------------------------------------------------------------------------

def strip_prefix_lengths(text: str) -> str:
    """Drop MySQL index prefix lengths: (col(191)) -> (col)."""
    return PREFIX_LEN_RE.sub("", text)


def drop_comment_clause(text: str) -> str:
    """Remove every MySQL ``COMMENT '...'`` column clause from ``text``."""
    while True:
        masked = mask_literals(text)
        match = re.search(r"\bCOMMENT\b", masked, re.I)
        if not match:
            return text
        j = match.end()
        while j < len(text) and text[j].isspace():
            j += 1
        if j < len(text) and text[j] in ("'", '"'):
            end = skip_quoted(text, j, text[j])
            text = text[:match.start()] + " " + text[end:]
        else:
            text = text[:match.start()] + " " + text[match.end():]


def convert_enum(text: str) -> str:
    """Rewrite every MySQL ENUM(...) declaration to TEXT (keeps a NOT NULL/DEFAULT)."""
    while True:
        masked = mask_literals(text)
        match = re.search(r"\bENUM\s*\(", masked, re.I)
        if not match:
            return text
        open_idx = masked.find("(", match.start())
        close_idx = find_matching_paren(text, open_idx)
        if close_idx < 0:
            raise ValueError("unterminated ENUM(...) declaration")
        text = text[:match.start()] + "TEXT" + text[close_idx + 1:]


def split_column_name(text: str) -> tuple[str, str]:
    """Split a column definition into (raw name token, rest of the definition)."""
    i = 0
    n = len(text)
    while i < n and text[i].isspace():
        i += 1
    if i >= n:
        raise ValueError("empty column definition")
    ch = text[i]
    if ch in ("`", '"'):
        end = skip_quoted(text, i, ch)
        return text[i:end], text[end:]
    match = re.match(r"[\w$]+", text[i:])
    if not match:
        raise ValueError("column definition without a name: %r" % text[:40])
    name = match.group(0)
    return name, text[i + len(name):]


def convert_column(text: str) -> str:
    """Convert one column definition to the SQLite dialect, keeping its name."""
    name, rest = split_column_name(text)
    rest = convert_enum(rest)
    rest = re.sub(r"\bUNSIGNED\b", " ", rest, flags=re.I)
    auto_increment = re.search(r"\bAUTO_INCREMENT\b", mask_literals(rest), re.I) is not None
    rest = re.sub(r"\bAUTO_INCREMENT\b", " ", rest, flags=re.I)
    rest = re.sub(r"\bON\s+UPDATE\s+CURRENT_TIMESTAMP\b", " ", rest, flags=re.I)
    rest = re.sub(r"\bCHARACTER\s+SET\s+[\w]+", " ", rest, flags=re.I)
    rest = re.sub(r"\bCOLLATE\s+[\w]+", " ", rest, flags=re.I)
    rest = drop_comment_clause(rest)
    if auto_increment:
        # The INSERTs never provide the surrogate id; without AUTO_INCREMENT a
        # leftover NOT NULL would reject the omitted column.  A rowid table allows
        # NULL in a table-level PRIMARY KEY, so the row still inserts.
        rest = re.sub(r"\bNOT\s+NULL\b", " ", rest, flags=re.I)
    rest = collapse_spaces(rest)
    return (name + " " + rest) if rest else name


def convert_table_item(item: str) -> str | None:
    """Convert one comma-separated CREATE TABLE body item; None means "drop"."""
    text = item.strip()
    if not text:
        return None
    unique_key = UNIQUE_KEY_RE.match(text)
    if unique_key:
        rest = text[unique_key.end():].strip()
        return "UNIQUE " + strip_prefix_lengths(rest)
    if PLAIN_KEY_RE.match(text):
        # A non-unique MySQL index has no effect on statement success; dropping it
        # keeps the SQLite DDL small.  A UNIQUE KEY was handled above.
        return None
    if CONSTRAINT_RE.match(text):
        return strip_prefix_lengths(text)
    return convert_column(text)


def convert_create_table(stmt: str) -> str:
    """Convert one MySQL CREATE TABLE statement into executable SQLite DDL.

    Raises ValueError when the statement cannot be read structurally (the caller
    turns that into a sqlite_sim_error line).
    """
    match = CREATE_TABLE_RE.match(stmt)
    if not match:
        raise ValueError("not a CREATE TABLE statement")
    rest = stmt[match.end():]
    stripped = rest.lstrip()
    if not stripped:
        raise ValueError("CREATE TABLE without a name")
    if stripped[0] in ("`", '"'):
        end = skip_quoted(stripped, 0, stripped[0])
        rest = stripped[end:]
    else:
        name_match = re.match(r"[\w$.]+", stripped)
        if not name_match:
            raise ValueError("CREATE TABLE without a readable table name")
        rest = stripped[name_match.end():]
    stripped = rest.lstrip()
    if not stripped.startswith("("):
        raise ValueError("CREATE TABLE without a column list")
    open_idx = len(stmt) - len(stripped)
    close_idx = find_matching_paren(stmt, open_idx)
    if close_idx < 0:
        raise ValueError("unbalanced parentheses in CREATE TABLE")
    body = stmt[open_idx + 1:close_idx]
    items: list[str] = []
    for raw_item in split_top_level(body, ","):
        converted = convert_table_item(raw_item)
        if converted is not None:
            items.append(converted)
    if not items:
        raise ValueError("CREATE TABLE with an empty column list")
    ddl = stmt[:open_idx + 1] + " " + ", ".join(items) + " " + stmt[close_idx]
    return convert_identifiers(ddl)


# ---------------------------------------------------------------------------
# MySQL INSERT -> SQLite INSERT (ON DUPLICATE KEY UPDATE handled)
# ---------------------------------------------------------------------------

def convert_input_statement(stmt: str) -> str:
    """Apply the input-side dialect conversion to one statement."""
    masked = mask_literals(stmt)
    on_duplicate = ON_DUP_RE.search(masked)
    sql = stmt
    if on_duplicate:
        sql = stmt[:on_duplicate.start()].rstrip().rstrip(";").rstrip()
    insert = INSERT_MODE_RE.match(sql)
    if insert:
        modifiers = insert.group("mods").strip().upper()
        mode = ""
        if on_duplicate:
            mode = " OR REPLACE"
        elif "IGNORE" in modifiers:
            mode = " OR IGNORE"
        sql = insert.group(1) + "INSERT" + mode + " " + sql[insert.end():]
    replace = REPLACE_INTO_RE.match(sql)
    if replace:
        sql = replace.group(1) + "INSERT OR REPLACE INTO " + sql[replace.end():]
    return convert_identifiers(sql)


# ---------------------------------------------------------------------------
# execution / reporting
# ---------------------------------------------------------------------------

def shorten(text: str, limit: int = 240) -> str:
    compact = " ".join(text.split())
    return compact if len(compact) <= limit else compact[:limit] + "..."


def report_error(file_label: str, stmt_no: int, message: str,
                 original: str | None, keep: bool) -> None:
    print("sqlite_sim_error: file=%s stmt=%d: %s" % (file_label, stmt_no, message))
    if keep and original:
        print("sqlite_sim_input: file=%s stmt=%d %s"
              % (file_label, stmt_no, shorten(original)))


def read_sql(path: Path) -> str:
    raw = path.read_bytes()
    return raw.decode("utf-8-sig", errors="replace")


def resolve_input_path(raw: str) -> Path:
    """Resolve a --sql entry; relative paths are tried from cwd, then repo root."""
    path = Path(raw)
    if path.is_absolute():
        return path
    if path.is_file():
        return path
    candidate = ROOT / path
    if candidate.is_file():
        return candidate
    return path


def resolve_schema_dir(raw: str) -> Path:
    """Resolve --schema-dir the way sql_lint.py resolves --dir."""
    path = Path(raw)
    if not path.is_absolute():
        path = ROOT / path
    return path


def build_schema(conn: sqlite3.Connection, schema_dir: Path, keep: bool) -> int:
    """Create every table declared in the schema dir; return the executed count."""
    try:
        files = sorted(path for path in schema_dir.glob(SCHEMA_GLOB) if path.is_file())
    except OSError as exc:
        report_error(str(schema_dir), 0, "cannot list schema directory: %s" % exc, None, False)
        return -1
    if not files:
        report_error(str(schema_dir), 0, "no %r file found" % SCHEMA_GLOB, None, False)
        return -1
    executed = 0
    for path in files:
        try:
            statements = split_statements(read_sql(path))
        except OSError as exc:
            report_error(path.name, 0, "cannot read schema file: %s" % exc, None, False)
            return -1
        for stmt_no, statement in enumerate(statements, 1):
            if not CREATE_TABLE_RE.match(statement):
                continue
            try:
                ddl = convert_create_table(statement)
            except ValueError as exc:
                report_error(path.name, stmt_no, "dialect conversion failed: %s" % exc,
                             statement, keep)
                return -1
            try:
                conn.execute(ddl)
            except sqlite3.Error as exc:
                report_error(path.name, stmt_no, str(exc), statement, keep)
                return -1
            executed += 1
    return executed


def run_sql_file(conn: sqlite3.Connection, path: Path, label: str, keep: bool,
                 totals: dict) -> bool:
    """Execute one input SQL file; returns False (and reports) on the first error."""
    try:
        statements = split_statements(read_sql(path))
    except OSError as exc:
        report_error(label, 0, "cannot read sql file: %s" % exc, None, False)
        return False
    if not statements:
        report_error(label, 0, "no executable statements", None, False)
        return False
    for stmt_no, statement in enumerate(statements, 1):
        try:
            converted = convert_input_statement(statement)
        except ValueError as exc:
            report_error(label, stmt_no, "dialect conversion failed: %s" % exc,
                         statement, keep)
            return False
        try:
            cursor = conn.execute(converted)
        except sqlite3.Error as exc:
            report_error(label, stmt_no, str(exc), statement, keep)
            return False
        totals["statements"] += 1
        if re.match(r"(?is)^\s*(?:INSERT|REPLACE)\b", mask_literals(converted)):
            changed = cursor.rowcount
            if isinstance(changed, int) and changed > 0:
                totals["rows"] += changed
    return True


def count_tables(conn: sqlite3.Connection) -> int:
    row = conn.execute(
        "SELECT COUNT(*) FROM sqlite_master "
        "WHERE type = 'table' AND name NOT LIKE 'sqlite_%'").fetchone()
    return int(row[0]) if row else 0


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(
        description="P92: run generated MySQL->SQLite SQL against an in-memory "
                    "SQLite database built from the code schema (no server, no files).")
    parser.add_argument("--sql", required=True,
                        help="comma-separated list of SQL files to execute")
    parser.add_argument("--schema-dir", default=DEFAULT_SCHEMA_DIR,
                        help="directory whose *.sql CREATE TABLE statements build the "
                             "simulated database, relative to the repository root "
                             "(default: %s; '-' skips the schema)" % DEFAULT_SCHEMA_DIR)
    parser.add_argument("--keep", action="store_true",
                        help="on failure, also print the offending input statement summary")
    args = parser.parse_args(argv)

    raw_paths = [part.strip() for part in args.sql.split(",") if part.strip()]
    if not raw_paths:
        print("sqlite_sim_error: --sql is empty")
        return 1
    sql_paths = [resolve_input_path(raw) for raw in raw_paths]
    for raw, path in zip(raw_paths, sql_paths):
        if not path.is_file():
            print("sqlite_sim_error: missing sql file: %s" % raw)
            return 1

    conn = sqlite3.connect(":memory:")
    conn.isolation_level = None
    conn.execute("PRAGMA foreign_keys = OFF")
    try:
        if args.schema_dir != NO_SCHEMA:
            schema_dir = resolve_schema_dir(args.schema_dir)
            if not schema_dir.is_dir():
                print("sqlite_sim_error: schema directory not found: %s" % schema_dir)
                return 1
            if build_schema(conn, schema_dir, args.keep) < 0:
                return 1

        totals = {"statements": 0, "rows": 0}
        for path in sql_paths:
            if not run_sql_file(conn, path, str(path), args.keep, totals):
                return 1

        tables = count_tables(conn)
        # The dialect choice is named on stderr so that stdout stays exactly the
        # one machine-readable summary line.
        print(NOTE_LINE, file=sys.stderr)
        print("sqlite_sim=ok files=%d statements=%d rows=%d tables=%d"
              % (len(sql_paths), totals["statements"], totals["rows"], tables))
        return 0
    finally:
        conn.close()


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
