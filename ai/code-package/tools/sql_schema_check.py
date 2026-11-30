#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""sql_schema_check.py - P92 offline column-consistency check for the code database.

The MySQL schema under doc/code-database/*.sql is the single source of truth for
table columns, but the Python tools that generate INSERT statements and the
read-only SQL query templates hard-code column names.  A renamed column
therefore used to surface only at MySQL runtime.  This tool closes that gap
offline (no MySQL server is contacted):

  * every CREATE TABLE in --sql-dir is parsed (backticks stripped) into a
    table -> column-set map; comments, ALTER statements and INSERT data are
    ignored, and CREATE VIEW definitions are collected separately as derived
    tables so the tree_stats query template can be checked too;
  * the Python tools under --tools-dir are scanned for INSERT column lists:
    plain literal lists, implicitly concatenated string literals (tree_import
    style) and column lists built from a literal tuple via
    `",".join(f"`{name}`" for name in COLUMNS)` (opt_stats_import style); every
    listed column is asserted to exist in its target table;
  * the SELECT column references in code_v3_tree_query.sql, the quoted columns
    of the tree_stats view definition, and the REQUIRED_COLUMNS /
    REQUIRED_TABLES constants of tree_query_sql_check.py are asserted against
    code_tree_node / tree_stats;
  * a source whose column list cannot be reliably extracted is only checked for
    table existence and counted in `skipped` - the tool never guesses, so an
    unparseable tool is not reported as an error.

Output:
  sql_schema_check=ok tables=N refs=M skipped=K
  sql_schema_error: <table>.<col> referenced by <file>   (one per missing column)
  sql_schema_error: table <table> not found (referenced by <file>)
  sql_schema_check=fail tables=N refs=M skipped=K errors=E
  sql_schema_check_error: <reason>                        (fatal setup problem)

`refs` counts the column references that were examined, `skipped` counts check
sources (tools / templates / checker) whose references could not be extracted.

Exit code: 0 when all references are consistent, 1 on any mismatch or fatal
error (SQL directory missing, no *.sql file, no CREATE TABLE, unreadable file).

Usage:
  python ai/code-package/tools/sql_schema_check.py
  python ai/code-package/tools/sql_schema_check.py --sql-dir TEMP/sql --tools-dir TEMP/tools

Python 3.8+ standard library only; UTF-8 source.
"""
from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")

ROOT = Path(__file__).resolve().parents[3]
DEFAULT_SQL_DIR = "doc/code-database"
DEFAULT_TOOLS_DIR = "ai/code-package/tools"
QUERY_SQL_NAME = "code_v3_tree_query.sql"
QUERY_CHECKER_NAME = "tree_query_sql_check.py"
QUERY_COLUMN_TABLE = "code_tree_node"

# The tools named by P92 and the table each one is expected to write.
TOOL_TARGETS = (
    ("tree_import.py", "code_tree_node"),
    ("tree_profile_link.py", "package_profile"),
    ("opt_stats_import.py", "opt_run"),
    ("package_profile_import.py", "package_profile"),
)

SQL_QUOTES = ("'", '"', "`")
PY_QUOTES = ("'", '"')
PY_PREFIXES = frozenset(("r", "u", "b", "f", "br", "rb", "fr", "rf"))
PY_PREFIX_CHARS = frozenset("rRbBuUfF")
SQL_IDENT = r"`[^`]+`|[A-Za-z_][A-Za-z0-9_$]*"

CREATE_TABLE_RE = re.compile(
    r"^\s*CREATE\s+(?:TEMPORARY\s+)?TABLE\s+(?:IF\s+NOT\s+EXISTS\s+)?", re.I)
CREATE_VIEW_RE = re.compile(r"^\s*CREATE\s+(?:OR\s+REPLACE\s+)?VIEW\s+", re.I)
# MySQL also accepts a db-qualified name; the unqualified name is what the map uses.
TABLE_NAME_RE = re.compile(r"^\s*(?P<name>" + SQL_IDENT + r")")
COLUMN_DEF_RE = re.compile(r"^\s*(?P<name>" + SQL_IDENT + r")")
IDENT_FULL_RE = re.compile(r"^(?:" + SQL_IDENT + r")$")
CONSTRAINT_RE = re.compile(
    r"^(?:PRIMARY|UNIQUE|KEY|INDEX|CONSTRAINT|FOREIGN|CHECK|FULLTEXT|SPATIAL)\b", re.I)
SELECT_HEAD_RE = re.compile(r"^\s*SELECT\b", re.I)
AS_ALIAS_RE = re.compile(
    r"(?s)^(?P<expr>.+?)\s+AS\s+(?:`(?P<qalias>[^`]+)`|(?P<alias>[A-Za-z_][A-Za-z0-9_$]*))$",
    re.I)
INSERT_RE = re.compile(
    r"\bINSERT\s+INTO\s+(?P<table>" + SQL_IDENT + r")\s*"
    r"(?P<cols>\([^)]*\))?\s*VALUES\b", re.I)
IDENT_SCAN_RE = re.compile(SQL_IDENT)
PY_IDENT_FULL_RE = re.compile(r"[A-Za-z_][A-Za-z0-9_]*")


# ---------------------------------------------------------------------------
# SQL lexing helpers (offline, MySQL flavour: quotes and backticked identifiers)
# ---------------------------------------------------------------------------

def skip_sql_quoted(text: str, start: int) -> tuple[int, bool]:
    """Return (index past the quote, closed) for the quoted block starting at start."""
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


def split_sql_statements(text: str) -> list[str]:
    """Split SQL text into statements, dropping comments; DELIMITER is honoured."""
    statements: list[str] = []
    buf: list[str] = []
    has_code = False
    delimiter = ";"
    i = 0
    n = len(text)
    while i < n:
        ch = text[i]
        # -- line comment (MySQL also accepts #); inside a literal it was already
        # consumed by the quoted-literal branch below.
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
        if ch in SQL_QUOTES:
            end, _closed = skip_sql_quoted(text, i)
            buf.append(text[i:end])
            has_code = True
            i = end
            continue
        # mysql-client DELIMITER command (only at a line/statement start).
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
    statement = "".join(buf).strip()
    if statement:
        statements.append(statement)
    return statements


def find_matching_paren(text: str, start: int) -> int:
    """Return the index of the ')' matching the '(' at start, or -1."""
    depth = 0
    i = start
    n = len(text)
    while i < n:
        ch = text[i]
        if ch in SQL_QUOTES:
            i, _closed = skip_sql_quoted(text, i)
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
    """Split on separator outside SQL strings/identifiers and nested parentheses."""
    parts: list[str] = []
    start = 0
    depth = 0
    i = 0
    n = len(text)
    while i < n:
        ch = text[i]
        if ch in SQL_QUOTES:
            i, _closed = skip_sql_quoted(text, i)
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


def unquote(name: str) -> str:
    """Strip one pair of backticks from an SQL identifier."""
    name = name.strip()
    if len(name) >= 2 and name.startswith("`") and name.endswith("`"):
        return name[1:-1].strip()
    return name


# SQL token kinds: string, quoted (backticked identifier), word, number, punct.
def tokenize_sql(text: str) -> list[tuple[str, str, int, int]]:
    """Tokenize SQL text into (kind, value, start, end) tuples."""
    tokens: list[tuple[str, str, int, int]] = []
    i = 0
    n = len(text)
    while i < n:
        ch = text[i]
        if ch.isspace():
            i += 1
        elif ch in ("'", '"'):
            end, _closed = skip_sql_quoted(text, i)
            tokens.append(("string", text[i:end], i, end))
            i = end
        elif ch == "`":
            end, _closed = skip_sql_quoted(text, i)
            if end - i >= 2 and text[end - 1] == "`":
                value = text[i + 1:end - 1]
            else:
                value = text[i + 1:end]
            tokens.append(("quoted", value, i, end))
            i = end
        elif ch.isalpha() or ch == "_":
            j = i + 1
            while j < n and (text[j].isalnum() or text[j] in "_$"):
                j += 1
            tokens.append(("word", text[i:j], i, j))
            i = j
        elif ch.isdigit():
            j = i + 1
            while j < n and (text[j].isalnum() or text[j] == "."):
                j += 1
            tokens.append(("number", text[i:j], i, j))
            i = j
        else:
            tokens.append(("punct", ch, i, i + 1))
            i += 1
    return tokens


def find_sources(tokens: list[tuple[str, str, int, int]]) -> list[str]:
    """Return the table names that follow the top-level FROM / JOIN keywords."""
    sources: list[str] = []
    for index, token in enumerate(tokens):
        if token[0] != "word" or token[1].upper() not in ("FROM", "JOIN"):
            continue
        if index + 1 >= len(tokens):
            continue
        nxt = tokens[index + 1]
        if nxt[0] in ("quoted", "word"):
            sources.append(nxt[1])
    return sources


def alias_names(tokens: list[tuple[str, str, int, int]]) -> set[str]:
    """Return every name introduced by an AS clause (SELECT expressions / tables)."""
    aliases: set[str] = set()
    for index, token in enumerate(tokens):
        if token[0] != "word" or token[1].upper() != "AS":
            continue
        if index + 1 >= len(tokens):
            continue
        nxt = tokens[index + 1]
        if nxt[0] in ("quoted", "word"):
            aliases.add(nxt[1])
    return aliases


def top_level_from_start(tokens: list[tuple[str, str, int, int]]) -> int:
    """Character offset of the first FROM keyword at parenthesis depth 0, or -1."""
    depth = 0
    for kind, value, start, _end in tokens:
        if kind == "punct":
            if value == "(":
                depth += 1
            elif value == ")" and depth > 0:
                depth -= 1
        elif kind == "word" and depth == 0 and value.upper() == "FROM":
            return start
    return -1


# ---------------------------------------------------------------------------
# CREATE TABLE / CREATE VIEW parsing
# ---------------------------------------------------------------------------

def parse_create_table(stmt: str):
    """Return (table, columns) for a CREATE TABLE statement, or None."""
    match = CREATE_TABLE_RE.match(stmt)
    if not match:
        return None
    rest = stmt[match.end():]
    name_match = TABLE_NAME_RE.match(rest)
    if not name_match:
        return None
    table = unquote(name_match.group("name"))
    pos = name_match.end()
    while pos < len(rest) and rest[pos].isspace():
        pos += 1
    if not rest.startswith("(", pos):
        # CREATE TABLE ... LIKE / AS SELECT has no inline column list.
        return None
    open_index = match.end() + pos
    close_index = find_matching_paren(stmt, open_index)
    if close_index < 0:
        return None
    columns: list[str] = []
    for part in split_top_level(stmt[open_index + 1:close_index], ","):
        part = part.strip()
        if not part or CONSTRAINT_RE.match(part):
            continue
        column_match = COLUMN_DEF_RE.match(part)
        if not column_match:
            continue
        columns.append(unquote(column_match.group("name")))
    if not columns:
        return None
    return table, columns


def derive_select_columns(select_body: str) -> list[str] | None:
    """Derive a view's column names from its SELECT list, or None if unsure."""
    head = SELECT_HEAD_RE.match(select_body)
    if not head:
        return None
    body = select_body[head.end():]
    from_start = top_level_from_start(tokenize_sql(body))
    if from_start < 0:
        return None
    select_list = body[:from_start]
    columns: list[str] = []
    for item in split_top_level(select_list, ","):
        item = item.strip()
        if not item:
            return None
        alias = AS_ALIAS_RE.match(item)
        if alias:
            name = alias.group("qalias") or alias.group("alias")
            columns.append(name)
            continue
        if IDENT_FULL_RE.match(item):
            columns.append(unquote(item))
            continue
        # An unaliased expression has no reliable output name: do not guess.
        return None
    return columns or None


def parse_create_view(stmt: str):
    """Return (view, columns-or-None, select_body) for a CREATE VIEW, or None."""
    match = CREATE_VIEW_RE.match(stmt)
    if not match:
        return None
    rest = stmt[match.end():]
    name_match = TABLE_NAME_RE.match(rest)
    if not name_match:
        return None
    view = unquote(name_match.group("name"))
    after = rest[name_match.end():]
    as_match = re.match(r"^\s*AS\s+", after, re.I)
    if not as_match:
        return None
    select_body = after[as_match.end():]
    return view, derive_select_columns(select_body), select_body


# ---------------------------------------------------------------------------
# Python source lexing: logical (implicitly concatenated) string literals
# ---------------------------------------------------------------------------

def scan_python_string(text: str, quote_pos: int) -> int:
    """Return the index just past the Python string literal whose quote is at quote_pos."""
    quote = text[quote_pos]
    triple = text.startswith(quote * 3, quote_pos)
    i = quote_pos + (3 if triple else 1)
    n = len(text)
    while i < n:
        ch = text[i]
        if ch == "\\":
            i += 2
            continue
        if triple:
            if text.startswith(quote * 3, i):
                return i + 3
        elif ch == quote:
            return i + 1
        i += 1
    return n


def string_literal_at(source: str, pos: int) -> int | None:
    """Return the quote position of a Python string literal starting at pos, or None."""
    if source[pos] in PY_QUOTES:
        return pos
    end = pos
    while end < len(source) and end - pos < 2 and source[end] in PY_PREFIX_CHARS:
        end += 1
    if end == pos or end >= len(source) or source[end] not in PY_QUOTES:
        return None
    if source[pos:end].lower() not in PY_PREFIXES:
        return None
    if pos > 0 and (source[pos - 1].isalnum() or source[pos - 1] == "_"):
        return None
    return end


def python_logical_strings(source: str) -> list[str]:
    """Return Python string literals with adjacent literals implicitly concatenated.

    Comments and whitespace between two literals do not break concatenation, so a
    column list split over several source lines (tree_import.py style) comes back
    as one logical string.  Any other token flushes the current logical string.
    """
    result: list[str] = []
    parts: list[str] | None = None
    i = 0
    n = len(source)
    while i < n:
        ch = source[i]
        if ch in " \t\r\n\f\v":
            i += 1
            continue
        if ch == "#":
            newline = source.find("\n", i)
            i = n if newline < 0 else newline
            continue
        quote_pos = string_literal_at(source, i)
        if quote_pos is not None:
            end = scan_python_string(source, quote_pos)
            triple = source.startswith(source[quote_pos] * 3, quote_pos)
            content_start = quote_pos + (3 if triple else 1)
            content_end = end - (3 if triple else 1)
            if content_end < content_start:
                content_end = content_start
            value = source[content_start:content_end]
            if parts is None:
                parts = [value]
            else:
                parts.append(value)
            i = end
            continue
        if parts is not None:
            result.append("".join(parts))
            parts = None
        i += 1
    if parts is not None:
        result.append("".join(parts))
    return result


def find_matching_bracket(text: str, start: int) -> int:
    """Return the index of the bracket matching text[start] ('(' or '['), or -1."""
    opener = text[start]
    closer = ")" if opener == "(" else "]"
    depth = 0
    i = start
    n = len(text)
    while i < n:
        ch = text[i]
        if ch == "#":
            newline = text.find("\n", i)
            i = n if newline < 0 else newline
            continue
        if ch in PY_QUOTES:
            i = scan_python_string(text, i)
            continue
        if ch == opener:
            depth += 1
        elif ch == closer:
            depth -= 1
            if depth == 0:
                return i
        i += 1
    return -1


def split_python_top_level(text: str, separator: str) -> list[str]:
    """Split on separator outside Python strings, comments and brackets."""
    parts: list[str] = []
    start = 0
    depth = 0
    i = 0
    n = len(text)
    while i < n:
        ch = text[i]
        if ch == "#":
            newline = text.find("\n", i)
            i = n if newline < 0 else newline
            continue
        if ch in PY_QUOTES:
            i = scan_python_string(text, i)
            continue
        if ch in "([{":
            depth += 1
        elif ch in ")]}":
            if depth > 0:
                depth -= 1
        elif ch == separator and depth == 0:
            parts.append(text[start:i])
            start = i + 1
        i += 1
    parts.append(text[start:])
    return parts


def parse_string_list_items(body: str) -> list[str] | None:
    """Parse comma-separated Python string literals; None if any item is not one."""
    values: list[str] = []
    for item in split_python_top_level(body, ","):
        item = item.strip()
        if not item:
            continue
        strings = python_logical_strings(item)
        if len(strings) != 1:
            return None
        value = strings[0].strip()
        if not PY_IDENT_FULL_RE.fullmatch(value):
            return None
        values.append(value)
    return values or None


def extract_named_string_tuple(source: str, name: str) -> list[str] | None:
    """Return NAME = ("a","b",...) as a list of strings, or None."""
    pattern = re.compile(r"(?m)^[ \t]*" + re.escape(name) + r"\s*=\s*[\(\[]")
    match = pattern.search(source)
    if not match:
        return None
    open_index = match.end() - 1
    close_index = find_matching_bracket(source, open_index)
    if close_index < 0:
        return None
    return parse_string_list_items(source[open_index + 1:close_index])


def resolve_column_expression(source: str, name: str, depth: int = 0) -> list[str] | None:
    """Resolve a column-list expression to its literal column names, or None.

    Handles the forms used by the P92 tools:
      COLUMNS = ("a", "b", ...)                       (literal tuple/list)
      columns = ",".join(f"`{name}`" for name in COLUMNS)   (opt_stats_import)
      columns = ",".join(["a", "b"])                  (literal join)
    """
    values = extract_named_string_tuple(source, name)
    if values is not None:
        return values
    if depth >= 3:
        return None
    assignment = re.search(r"(?m)^[ \t]*" + re.escape(name) + r"\s*=\s*([^\n#]+)", source)
    if not assignment:
        return None
    rhs = assignment.group(1)
    generator = re.search(
        r"\.join\s*\(.*?\bfor\s+[A-Za-z_][A-Za-z0-9_]*\s+in\s+([A-Za-z_][A-Za-z0-9_]*)",
        rhs)
    if generator:
        return resolve_column_expression(source, generator.group(1), depth + 1)
    join_open = re.search(r"\.join\s*\(", rhs)
    if join_open:
        open_index = assignment.start(1) + join_open.end() - 1
        close_index = find_matching_bracket(source, open_index)
        if close_index > 0:
            return parse_string_list_items(source[open_index + 1:close_index])
    return None


def parse_column_list(inner: str) -> list[str] | None:
    """Parse an INSERT column list literal (`a`,`b` or a,b) into names."""
    columns: list[str] = []
    for part in inner.split(","):
        part = part.strip()
        if not part:
            return None
        if part.startswith("`") and part.endswith("`") and len(part) >= 2:
            column = part[1:-1].strip()
        elif PY_IDENT_FULL_RE.fullmatch(part):
            column = part
        else:
            return None
        if not column:
            return None
        columns.append(column)
    return columns or None


def find_insert_statements(source: str) -> list[tuple[str, list[str] | None]]:
    """Return (table, columns-or-None) for every INSERT ... VALUES in a Python tool.

    A None column list means the list exists in source but could not be reduced
    to literal names reliably; callers then only check table existence.
    """
    found: list[tuple[str, list[str] | None]] = []
    for logical in python_logical_strings(source):
        for match in INSERT_RE.finditer(logical):
            table = unquote(match.group("table"))
            columns: list[str] | None = None
            raw_columns = match.group("cols")
            if raw_columns is not None:
                inner = raw_columns[1:-1].strip()
                variable = re.fullmatch(r"\{([A-Za-z_][A-Za-z0-9_]*)\}", inner)
                if variable:
                    columns = resolve_column_expression(source, variable.group(1))
                else:
                    columns = parse_column_list(inner)
            found.append((table, columns))
    return found


# ---------------------------------------------------------------------------
# checker
# ---------------------------------------------------------------------------

class SchemaChecker:
    """Collect the schema, then assert every extracted column reference."""

    def __init__(self, sql_dir: Path, tools_dir: Path) -> None:
        self.sql_dir = sql_dir
        self.tools_dir = tools_dir
        self.tables: dict[str, set[str]] = {}
        self.views: dict[str, set[str] | None] = {}
        self.view_defs: list[tuple[str, str]] = []
        self.errors: list[str] = []
        self._error_seen: set[str] = set()
        self.refs = 0
        self.skipped = 0
        self.fatal = False

    # -- reporting ----------------------------------------------------------
    def add_error(self, message: str) -> None:
        if message in self._error_seen:
            return
        self._error_seen.add(message)
        self.errors.append(message)

    def fatal_error(self, message: str) -> None:
        print("sql_schema_check_error: " + message)
        self.fatal = True

    def require_table(self, table: str, origin: str) -> bool:
        if table in self.tables or table in self.views:
            return True
        self.add_error("sql_schema_error: table %s not found (referenced by %s)"
                       % (table, origin))
        return False

    # -- schema loading -----------------------------------------------------
    def load_schema(self) -> bool:
        if not self.sql_dir.is_dir():
            self.fatal_error("sql directory not found: %s" % self.sql_dir)
            return False
        files = sorted(path for path in self.sql_dir.glob("*.sql") if path.is_file())
        if not files:
            self.fatal_error("no *.sql file found under %s" % self.sql_dir)
            return False
        for path in files:
            try:
                text = path.read_text(encoding="utf-8-sig", errors="replace")
            except OSError as exc:
                self.fatal_error("can not read %s: %s" % (path, exc))
                return False
            for stmt in split_sql_statements(text):
                table = parse_create_table(stmt)
                if table is not None:
                    name, columns = table
                    if name in self.tables:
                        self.tables[name].update(columns)
                    else:
                        self.tables[name] = set(columns)
                    continue
                view = parse_create_view(stmt)
                if view is not None:
                    name, columns, select_body = view
                    self.views[name] = columns
                    self.view_defs.append((path.name, select_body))
        if not self.tables:
            self.fatal_error("no CREATE TABLE found under %s" % self.sql_dir)
            return False
        return True

    # -- reference checks ---------------------------------------------------
    def validate_tokens(self, tokens: list[tuple[str, str, int, int]],
                        origin: str, strict_source: bool) -> None:
        """Assert every backticked column reference in one SELECT-ish statement."""
        sources = find_sources(tokens)
        if len(sources) != 1:
            # Multi-table / derived-table queries cannot be attributed reliably.
            return
        source = sources[0]
        if source in self.tables:
            columns: set[str] | None = self.tables[source]
        elif source in self.views:
            columns = self.views[source]
        elif strict_source:
            self.require_table(source, origin)
            return
        else:
            return
        if not columns:
            # An unparseable view: do not guess, and do not report a false error.
            return
        aliases = alias_names(tokens)
        source_names = set(sources)
        for kind, value, _start, _end in tokens:
            if kind != "quoted":
                continue
            if value in aliases or value in source_names:
                continue
            self.refs += 1
            if value in columns:
                continue
            self.add_error("sql_schema_error: %s.%s referenced by %s"
                           % (source, value, origin))

    def check_views(self) -> None:
        """Check quoted column references inside every parsed view definition."""
        for origin, select_body in self.view_defs:
            if derive_select_columns(select_body) is None:
                continue  # SELECT * / unaliased expressions: nothing reliable
            self.validate_tokens(tokenize_sql(select_body), origin, strict_source=False)

    def check_python_tools(self) -> None:
        """Check INSERT column lists in the P92 Python tools."""
        for filename, expected_table in TOOL_TARGETS:
            self.require_table(expected_table, filename)
            path = self.tools_dir / filename
            if not path.is_file():
                self.skipped += 1
                continue
            try:
                source = path.read_text(encoding="utf-8-sig", errors="replace")
            except OSError:
                self.skipped += 1
                continue
            inserts = find_insert_statements(source)
            if not inserts:
                self.skipped += 1
                continue
            for table, columns in inserts:
                if not self.require_table(table, filename):
                    continue
                if columns is None:
                    self.skipped += 1
                    continue
                known = self.tables.get(table)
                if known is None:
                    known = self.views.get(table) or set()
                for column in columns:
                    self.refs += 1
                    if column not in known:
                        self.add_error("sql_schema_error: %s.%s referenced by %s"
                                       % (table, column, filename))

    def check_query_templates(self) -> bool:
        """Check the SELECT column references of code_v3_tree_query.sql."""
        path = self.sql_dir / QUERY_SQL_NAME
        if not path.is_file():
            self.skipped += 1
            return True
        try:
            text = path.read_text(encoding="utf-8-sig", errors="replace")
        except OSError as exc:
            self.fatal_error("can not read %s: %s" % (path, exc))
            return False
        for stmt in split_sql_statements(text):
            if not SELECT_HEAD_RE.match(stmt):
                continue
            self.validate_tokens(tokenize_sql(stmt), QUERY_SQL_NAME, strict_source=True)
        return True

    def check_query_checker(self) -> None:
        """Check the REQUIRED_COLUMNS / REQUIRED_TABLES constants of the P84 checker."""
        path = self.tools_dir / QUERY_CHECKER_NAME
        if not path.is_file():
            self.skipped += 1
            return
        try:
            source = path.read_text(encoding="utf-8-sig", errors="replace")
        except OSError:
            self.skipped += 1
            return
        required_tables = extract_named_string_tuple(source, "REQUIRED_TABLES")
        required_columns = extract_named_string_tuple(source, "REQUIRED_COLUMNS")
        if required_tables is None and required_columns is None:
            self.skipped += 1
            return
        for table in required_tables or ():
            self.require_table(table, QUERY_CHECKER_NAME)
        if required_columns is None:
            self.skipped += 1
            return
        self.require_table(QUERY_COLUMN_TABLE, QUERY_CHECKER_NAME)
        known = self.tables.get(QUERY_COLUMN_TABLE)
        if known is None:
            return
        for column in required_columns:
            self.refs += 1
            if column not in known:
                self.add_error("sql_schema_error: %s.%s referenced by %s"
                               % (QUERY_COLUMN_TABLE, column, QUERY_CHECKER_NAME))

    # -- driver -------------------------------------------------------------
    def run(self) -> int:
        if not self.load_schema():
            return 1
        self.check_views()
        self.check_python_tools()
        if not self.check_query_templates():
            return 1
        self.check_query_checker()
        if self.errors:
            for message in self.errors:
                print(message)
            print("sql_schema_check=fail tables=%d refs=%d skipped=%d errors=%d"
                  % (len(self.tables), self.refs, self.skipped, len(self.errors)))
            return 1
        print("sql_schema_check=ok tables=%d refs=%d skipped=%d"
              % (len(self.tables), self.refs, self.skipped))
        return 0


# ---------------------------------------------------------------------------
# command line
# ---------------------------------------------------------------------------

def resolve_dir(value: str) -> Path:
    """Resolve a --dir argument against the repository root (like sql_lint.py)."""
    path = Path(value)
    if path.is_absolute():
        return path
    return ROOT / path


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="Offline column-consistency check between doc/code-database/*.sql "
                    "and the Python tools / SQL templates that reference it (P92).")
    parser.add_argument("--sql-dir", default=DEFAULT_SQL_DIR,
                        help="directory with the MySQL schema *.sql files, relative to "
                             "the repository root (default: %s)" % DEFAULT_SQL_DIR)
    parser.add_argument("--tools-dir", default=DEFAULT_TOOLS_DIR,
                        help="directory with the Python tools to scan, relative to the "
                             "repository root (default: %s)" % DEFAULT_TOOLS_DIR)
    args = parser.parse_args(argv)

    sql_dir = resolve_dir(args.sql_dir)
    tools_dir = resolve_dir(args.tools_dir)
    if not tools_dir.is_dir():
        print("sql_schema_check_error: tools directory not found: %s" % tools_dir)
        return 1
    checker = SchemaChecker(sql_dir, tools_dir)
    return checker.run()


if __name__ == "__main__":
    sys.exit(main())
