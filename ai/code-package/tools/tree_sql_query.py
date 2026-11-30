#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""tree_sql_query.py - P94 execute the tree_import code_tree_node SQL offline.

Reads the MySQL INSERT script written by tree_import.py, loads its rows into an
in-memory SQLite copy of `code_tree_node`, and runs one of the five P84 tree
queries against them (no MySQL server, nothing is written to disk). P98 hardens
the boundaries: --limit is range checked before SQLite sees it (1..MAX_LIMIT,
default 20) and the stats/top row order is fully deterministic.

    code_cli.exe tree samples/tree_sample.cpp knowledge/cpp.kdb cpp tree.json
    python tree_import.py --json tree.json --file samples/tree_sample.cpp --sql tree_node.sql
    python tree_sql_query.py --sql tree_node.sql --query kind --value Function

The in-memory table keeps the ten data columns of
doc/code-database/code_v3_code_tree.sql (file,node_index,parent_index,kind,name,
type,path,line,col,depth; the MySQL surrogate id/imported_at are omitted) plus
UNIQUE(file,node_index), the P71 idempotency key. Re-importing the same SQL
therefore behaves like the MySQL `INSERT ... ON DUPLICATE KEY UPDATE`.

MySQL 8.0 -> SQLite conversion of the input script:
  * backtick identifier quoting is removed (quote-aware: a backtick inside a
    string literal stays part of the data);
  * `INSERT ... ON DUPLICATE KEY UPDATE ...` becomes `INSERT OR REPLACE ...`:
    the tail uses MySQL-only VALUES(col), so it is truncated;
  * MySQL INSERT modifiers (LOW_PRIORITY/DELAYED/HIGH_PRIORITY/IGNORE) and
    `REPLACE INTO` map onto INSERT OR REPLACE / INSERT OR IGNORE;
  * ';' inside a string literal never splits a statement, MySQL `--`, `#` and
    `/* */` comments are dropped, and a multi-row VALUES list runs as one
    INSERT. Only INSERT/REPLACE statements are accepted: anything else (e.g. a
    scan of the wrong .sql file) is reported as an error.

--query (--value filters kind/name/path; stats and top ignore it):
  kind   kind = '<value>'                 exact match
  name   name LIKE '%<value>%'            substring match
  path   path LIKE '<value>%'             subtree prefix match
  stats  kind, COUNT(*) GROUP BY kind     ordered by count DESC, kind ASC
  top    ORDER BY depth DESC, line ASC, node_index ASC, file ASC
         LIMIT --limit (default 20, accepted range 1..1000000)

The two LIKE filters escape %, _ and backslash in --value (ESCAPE '\\'), so the
value is always matched literally, and they use SQLite's default LIKE, i.e. the
same ASCII case handling as the MySQL utf8mb4 default collation in the P84
templates. name/path rows are ordered by file,node_index like those templates.
The extra `file` key after depth/line/node_index in `top` only breaks ties
between rows of different files, keeping the order stable for a multi-file
script as well.

Output: one line per result row, then one machine-readable summary line:

    tree_sql_row kind=Function name=add path=Module module/Class Demo/Function add line=5
    tree_sql_row kind=Module count=1                (stats variant)
    tree_sql_query=ok query=kind rows=1 table_rows=9

rows = result rows printed (0 is a valid answer: exit 0, rows=0); table_rows =
rows in code_tree_node after the import. Errors (missing --sql/--query, unknown
--query, missing --value for kind/name/path, a --limit that is not an integer
in 1..1000000, unreadable/empty/unparsable SQL, failed statement) print one
`tree_sql_query_error: ...` line and exit 1. Only the standard library,
Python 3.8+, UTF-8.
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
DEFAULT_LIMIT = 20
# Upper bound for --limit: above this an answer is certainly a typo, and letting
# the value through would either print an unbounded result set or overflow
# SQLite's 64-bit LIMIT binding (OverflowError, not a tree_sql_query_error line).
MAX_LIMIT = 1000000
QUERIES = ("kind", "name", "path", "stats", "top")
FILTER_QUERIES = ("kind", "name", "path")
QUOTES = ("'", '"', "`")
# The MySQL AUTO_INCREMENT id and the imported_at timestamp are not needed by
# any of the five queries, so SQLite's implicit rowid stands in for the id.
CREATE_TABLE_SQL = """CREATE TABLE code_tree_node (
  file TEXT NOT NULL,
  node_index INTEGER NOT NULL,
  parent_index INTEGER NOT NULL DEFAULT -1,
  kind TEXT NOT NULL DEFAULT '',
  name TEXT NOT NULL DEFAULT '',
  type TEXT NOT NULL DEFAULT '',
  path TEXT NOT NULL DEFAULT '',
  line INTEGER NOT NULL DEFAULT 0,
  col INTEGER NOT NULL DEFAULT 0,
  depth INTEGER NOT NULL DEFAULT 0,
  UNIQUE (file, node_index)
)"""
INSERT_MODE_RE = re.compile(
    r"(?is)^(\s*)INSERT\s+(?P<mods>(?:(?:LOW_PRIORITY|DELAYED|HIGH_PRIORITY|IGNORE)\s+)*)")
REPLACE_INTO_RE = re.compile(r"(?is)^(\s*)REPLACE\s+INTO\b")
ON_DUPLICATE_RE = re.compile(r"\bON\s+DUPLICATE\s+KEY\s+UPDATE\b", re.I)
INSERT_RE = re.compile(r"(?is)^\s*INSERT\b")


class QueryError(Exception):
    """Fatal input problem reported as one tree_sql_query_error line."""


# ---------------------------------------------------------------------------
# lexer helpers: quoted strings/identifiers and comments
# ---------------------------------------------------------------------------

def skip_quoted(text: str, start: int, quote: str) -> int:
    """Return the index just past the quote that starts at ``start``.

    MySQL-style backslash escapes and doubled quote characters are honored, so
    a literal such as '\\'' or '' never ends a statement early.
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
    ignored. Comment text is replaced by a space and statements are stripped,
    so a comment-only file yields no statements.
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


# ---------------------------------------------------------------------------
# MySQL input SQL -> SQLite (backticks removed, upsert rewritten)
# ---------------------------------------------------------------------------

def convert_identifiers(text: str) -> str:
    """Remove MySQL backtick quoting; string literals are copied verbatim.

    A doubled backtick inside a name is kept as one literal backtick (the
    generated tree_import names are plain identifiers, so this never appears in
    practice; the branch exists so a weird literal is never split).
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
            i += 1
            while i < n:
                if text[i] == "`":
                    if i + 1 < n and text[i + 1] == "`":
                        out.append("`")
                        i += 2
                        continue
                    i += 1
                    break
                out.append(text[i])
                i += 1
            continue
        out.append(ch)
        i += 1
    return "".join(out)


def convert_statement(statement: str) -> str:
    """Apply the MySQL -> SQLite input conversion to one statement."""
    masked = mask_literals(statement)
    on_duplicate = ON_DUPLICATE_RE.search(masked)
    sql = statement
    if on_duplicate:
        sql = statement[:on_duplicate.start()].rstrip().rstrip(";").rstrip()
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
# import + queries
# ---------------------------------------------------------------------------

def shorten(text: str, limit: int = 160) -> str:
    """One-line, length-bounded statement digest for error messages."""
    compact = " ".join(text.split())
    return compact if len(compact) <= limit else compact[:limit] + "..."


def resolve_input_path(raw: str) -> Path:
    """Resolve --sql: absolute as given, else cwd, then repository root."""
    path = Path(raw)
    if path.is_absolute():
        return path
    if path.is_file():
        return path
    candidate = ROOT / path
    if candidate.is_file():
        return candidate
    return path


def read_sql(path: Path) -> str:
    return path.read_bytes().decode("utf-8-sig", errors="replace")


def import_sql(conn: sqlite3.Connection, path: Path) -> int:
    """Execute every INSERT/REPLACE of the script; return the statement count."""
    try:
        text = read_sql(path)
    except OSError as exc:
        raise QueryError("can not read sql %s: %s" % (path, exc))
    statements = split_statements(text)
    if not statements:
        raise QueryError("no executable statements in %s" % path)
    for stmt_no, statement in enumerate(statements, 1):
        converted = convert_statement(statement)
        if not INSERT_RE.match(converted):
            raise QueryError("stmt %d is not an INSERT/REPLACE statement: %s"
                             % (stmt_no, shorten(statement)))
        try:
            conn.execute(converted)
        except sqlite3.Error as exc:
            raise QueryError("stmt %d: %s" % (stmt_no, exc))
    return len(statements)


def count_table_rows(conn: sqlite3.Connection) -> int:
    row = conn.execute("SELECT COUNT(*) FROM code_tree_node").fetchone()
    return int(row[0]) if row else 0


def like_escape(value: str) -> str:
    """Escape LIKE wildcards so --value is matched literally (ESCAPE '\\')."""
    return value.replace("\\", "\\\\").replace("%", "\\%").replace("_", "\\_")


def fetch_rows(conn: sqlite3.Connection, query: str, value: str,
               limit: int) -> list[tuple]:
    """Run one of the five queries and return its rows."""
    columns = "kind, name, path, line"
    if query == "kind":
        sql = ("SELECT %s FROM code_tree_node "
               "WHERE kind = ? ORDER BY file, node_index" % columns)
        params: tuple = (value,)
    elif query == "name":
        sql = ("SELECT %s FROM code_tree_node "
               "WHERE name LIKE ? ESCAPE '\\' ORDER BY file, node_index" % columns)
        params = ("%" + like_escape(value) + "%",)
    elif query == "path":
        sql = ("SELECT %s FROM code_tree_node "
               "WHERE path LIKE ? ESCAPE '\\' ORDER BY file, node_index" % columns)
        params = (like_escape(value) + "%",)
    elif query == "stats":
        sql = ("SELECT kind, COUNT(*) FROM code_tree_node "
               "GROUP BY kind ORDER BY COUNT(*) DESC, kind ASC")
        params = ()
    else:  # top, the only query whose result size --limit bounds
        sql = ("SELECT %s FROM code_tree_node "
               "ORDER BY depth DESC, line ASC, node_index ASC, file ASC "
               "LIMIT ?" % columns)
        params = (limit,)
    return conn.execute(sql, params).fetchall()


def print_row(query: str, row: tuple) -> None:
    if query == "stats":
        kind, count = row
        print("tree_sql_row kind=%s count=%d" % (kind, count))
        return
    kind, name, path, line = row
    print("tree_sql_row kind=%s name=%s path=%s line=%d" % (kind, name, path, line))


# ---------------------------------------------------------------------------
# argument validation
# ---------------------------------------------------------------------------

def limit_text(raw: str) -> str:
    """Bound the --limit value shown in an error message (absurd input stays short)."""
    compact = " ".join(raw.split())
    return compact if len(compact) <= 32 else compact[:32] + "..."


def parse_limit(raw: str | None) -> int:
    """--limit: default 20; an integer in 1..MAX_LIMIT (0 is not "all rows")."""
    if raw is None:
        return DEFAULT_LIMIT
    try:
        value = int(raw, 10)
    except ValueError:
        raise QueryError("invalid --limit %r (expected an integer in 1..%d)"
                         % (limit_text(raw), MAX_LIMIT))
    if value < 1:
        raise QueryError("invalid --limit %r (must be >= 1)" % limit_text(raw))
    if value > MAX_LIMIT:
        raise QueryError("invalid --limit %r (must be <= %d)"
                         % (limit_text(raw), MAX_LIMIT))
    return value


def validate_args(args: argparse.Namespace) -> None:
    if not args.sql:
        raise QueryError("missing --sql")
    if not args.query:
        raise QueryError("missing --query (expected %s)" % "|".join(QUERIES))
    if args.query not in QUERIES:
        raise QueryError("invalid --query %r (expected %s)"
                         % (args.query, "|".join(QUERIES)))
    if args.query in FILTER_QUERIES and not args.value:
        raise QueryError("--value is required for --query %s" % args.query)


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        description="execute the tree_import code_tree_node INSERT SQL against an "
                    "in-memory SQLite database and run one tree query",
        epilog="example: tree_sql_query.py --sql tree_node.sql --query path "
               "--value 'Module module/Class Demo'")
    parser.add_argument("--sql", default="",
                        help="MySQL INSERT SQL produced by tree_import.py "
                             "(relative paths also resolve from the repository root)")
    parser.add_argument("--query", default="",
                        help="kind|name|path|stats|top")
    parser.add_argument("--value", default=None,
                        help="filter value for kind (exact), name (substring) and "
                             "path (prefix); ignored by stats/top")
    parser.add_argument("--limit", default=None,
                        help="top row count, %d..%d, default %d"
                             % (1, MAX_LIMIT, DEFAULT_LIMIT))
    return parser


def main(argv: list[str]) -> int:
    args = build_parser().parse_args(argv)
    try:
        validate_args(args)
        limit = parse_limit(args.limit)
        path = resolve_input_path(args.sql)
        if not path.is_file():
            raise QueryError("missing sql file: %s" % args.sql)
        conn = sqlite3.connect(":memory:")
        try:
            conn.execute(CREATE_TABLE_SQL)
            import_sql(conn, path)
            table_rows = count_table_rows(conn)
            value = args.value if args.query in FILTER_QUERIES else ""
            rows = fetch_rows(conn, args.query, value, limit)
        finally:
            conn.close()
    except (QueryError, sqlite3.Error) as exc:
        print("tree_sql_query_error: " + str(exc))
        return 1

    for row in rows:
        print_row(args.query, row)
    print("tree_sql_query=ok query=%s rows=%d table_rows=%d"
          % (args.query, len(rows), table_rows))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
