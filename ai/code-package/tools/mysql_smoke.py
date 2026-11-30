#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""mysql_smoke.py - P96 real MySQL 8 smoke test for the code database scripts.

The MySQL schema under doc/code-database/*.sql is only exercised offline today
(sql_lint / sql_schema_check / sqlite_sim), so "SQLite passes != MySQL passes"
stays an open boundary.  This tool closes that loop when a mysql client exists:

  1. detect the `mysql` client with shutil.which();
     no client -> `mysql_smoke=skipped reason=mysql client not found`, exit 0;
  2. probe the server with `SELECT 1` (TCP, 5 s connect timeout);
     any connect error -> `mysql_smoke=skipped reason=connect failed: <digest>`,
     exit 0, because a missing or unprivileged MySQL must not block CI;
  3. `CREATE DATABASE IF NOT EXISTS <database>` (default `code`);
  4. execute the SQL files in order, each piped on the client's stdin, as
     `mysql ... --database <database>` (the password never appears on argv);
     with `--isolate-database` the hardcoded `USE code` / `CREATE DATABASE code`
     statements inside the files are rewritten to <database> first, so a
     throw-away run never writes into the canonical `code` database;
     the first failing file stops the smoke:
     `mysql_smoke_error: file=<name> exit=<n>: <digest>`, exit 1;
  5. assert the loaded schema: every CREATE TABLE name found in the executed
     files exists, the created views exist, code_tree_node has path/line/col/depth,
     help_text has the 11 canonical topics, opt_run has its 13 imported columns,
     and the language / token_type / tree_languages seeds are present;
  6. print `mysql_smoke=ok database=<db> files=N tables=T` (T = base tables), exit 0.

Default SQL sequence (`--files a.sql,b.sql` overrides it and runs in the given
order; every name must be a plain file name under --sql-dir):

  code_v2.sql                    base schema v2 + 16-language seeds; must be
                                 first because code_v3_selfgen.sql has foreign
                                 keys to `language`
  code_v3_selfgen.sql            v3 self-generation schema (28 tables)
  code_v3_*.sql (sorted, rest)   P66..P84 package tables/seeds; read-only query
                                 templates such as code_v3_tree_query.sql are
                                 executed too, which validates them on a server

code_v2_migrate.sql is NOT run: it migrates legacy databases and its legacy_*
views need tables that this bootstrap never creates.

Connection defaults: --host/--user/--database fall back to
MYSQL_HOST/MYSQL_USER/MYSQL_DATABASE, then localhost/root/code.  The password
default is MYSQL_PASSWORD (then MYSQL_PWD); it is handed to the mysql client only
through the child's MYSQL_PWD environment variable, never argv, and nothing is
written to disk (an explicit --password is the operator's own choice and is still
not echoed).  For a real end-to-end run use a throw-away database, retarget the
files' hardcoded `USE code` and drop it afterwards:
`--database code_smoke_p105 --isolate-database --drop-database` (the drop flag is
refused for names that do not start with `code_smoke`, so the canonical `code`
database can never be dropped by accident).

NOTE (P96 -> P105): the P96 round had no MySQL credentials, so the success path
was covered by a mock client only.  P105 connected to the local MySQL 8.0.28
(account details in E:/github/patent-sys/material/class/mysql.php, not copied
here) and ran the full pipeline against a throw-away `code_smoke_p105` database:
`mysql_smoke=ok database=code_smoke_p105 files=10 tables=68`, with the real
`code` database unchanged.  The CI gate still asserts only the missing-client
skip path (exit 0); the offline unit test `test_mysql_smoke.py` covers the
`--isolate-database` rewrite without a server.

Output:
  stdout: mysql_smoke=ok database=<db> files=N tables=T      (success)
          mysql_smoke=skipped reason=...                    (missing client or
                                                             unreachable server)
          mysql_smoke_error: ...                            (any smoke failure)
Exit code: 0 on success or skip, 1 on any smoke failure.

Usage:
  python ai/code-package/tools/mysql_smoke.py
  python ai/code-package/tools/mysql_smoke.py --database code_smoke_p96
  python ai/code-package/tools/mysql_smoke.py --host 127.0.0.1 --user root
  python ai/code-package/tools/mysql_smoke.py --files code_v2.sql,code_v3_selfgen.sql

Python 3.8+ standard library only; UTF-8 source.
"""
from __future__ import annotations

import argparse
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")

ROOT = Path(__file__).resolve().parents[3]
DEFAULT_SQL_DIR = "doc/code-database"

# Default bootstrap sequence: code_v2.sql -> code_v3_selfgen.sql -> rest of v3.
BASE_SQL = "code_v2.sql"
CORE_SQL = "code_v3_selfgen.sql"
V3_GLOB = "code_v3_*.sql"
CLIENT_NAME = "mysql"

DEFAULT_HOST = "localhost"
DEFAULT_USER = "root"
DEFAULT_DATABASE = "code"
ENV_HOST = "MYSQL_HOST"
ENV_USER = "MYSQL_USER"
ENV_PASSWORD = "MYSQL_PASSWORD"
ENV_DATABASE = "MYSQL_DATABASE"
ENV_PWD = "MYSQL_PWD"

CONNECT_TIMEOUT_SECONDS = 5
CONNECT_TIMEOUT_LIMIT = 20
SQL_TIMEOUT_SECONDS = 300
QUERY_TIMEOUT_SECONDS = 60
DIGEST_LIMIT = 300
MAX_DATABASE_LENGTH = 64
DATABASE_RE = re.compile(r"^[A-Za-z0-9_$]{1,%d}$" % MAX_DATABASE_LENGTH)
# --drop-database only accepts throw-away names, never the canonical `code` database.
DROP_DB_PREFIX = "code_smoke"

# Schema assertions; they only run when the matching CREATE TABLE was executed.
TREE_NODE_COLUMNS = ("path", "line", "col", "depth")
# The 11 help topics of P74/P95, see ai/code-package/tools/help_text_check.py:17.
HELP_TEXT_TOPICS = ("general", "tree", "tree_find", "opt", "scan", "gen", "verify",
                    "debug", "opt-flow", "tree-flow", "tools")
HELP_TEXT_ROWS = len(HELP_TEXT_TOPICS)
# The 13 imported opt_run columns of P82, see ai/code-package/tools/opt_run_check.py:18.
OPT_RUN_COLUMNS = ("source", "rule_set", "folded", "if_removed", "identities",
                   "dead_removed", "nodes_before", "nodes_after", "parse_errors",
                   "range_first", "range_last", "skipped", "collected_at")
MIN_LANGUAGE_ROWS = 16
MIN_TOKEN_TYPE_ROWS = 10
MIN_TREE_LANGUAGE_ROWS = 8

CREATE_TABLE_RE = re.compile(
    r"CREATE\s+TABLE\s+(?:IF\s+NOT\s+EXISTS\s+)?`?([A-Za-z_][A-Za-z0-9_]*)`?\s*\(",
    re.I)
CREATE_VIEW_RE = re.compile(
    r"CREATE\s+(?:OR\s+REPLACE\s+)?VIEW\s+`?([A-Za-z_][A-Za-z0-9_]*)`?", re.I)


class SmokeError(Exception):
    """Fatal smoke failure: main() prints it as `mysql_smoke_error: <message>`."""


def _env(name: str) -> str:
    return os.environ.get(name, "").strip()


def _env_password() -> str:
    """Password default: MYSQL_PASSWORD, then the client's own MYSQL_PWD."""
    for name in (ENV_PASSWORD, ENV_PWD):
        value = os.environ.get(name)
        if value:
            return value
    return ""


def _join(names) -> str:
    return ",".join(names) if names else "-"


def resolve_sql_dir(value: str) -> Path:
    """Resolve --sql-dir; relative paths are relative to the repository root."""
    path = Path(value)
    if not path.is_absolute():
        path = ROOT / path
    if not path.is_dir():
        raise SmokeError("sql dir not found: %s" % path)
    return path.resolve()


def select_sql_files(files_arg, sql_dir: Path) -> list:
    """Return the SQL files to execute, in execution order."""
    if files_arg is not None:
        names = [item.strip() for item in files_arg.split(",") if item.strip()]
        if not names:
            raise SmokeError("empty --files")
        paths = []
        for name in names:
            if Path(name).name != name:
                raise SmokeError("--files entry must be a plain file name: %s" % name)
            path = sql_dir / name
            if not path.is_file():
                raise SmokeError("sql file not found: %s (in %s)" % (name, sql_dir))
            paths.append(path)
        return paths

    missing = [name for name in (BASE_SQL, CORE_SQL) if not (sql_dir / name).is_file()]
    if missing:
        raise SmokeError("sql file not found: %s (in %s)" % (_join(missing), sql_dir))
    ordered = [sql_dir / BASE_SQL, sql_dir / CORE_SQL]
    for path in sorted(sql_dir.glob(V3_GLOB)):
        if path.name != CORE_SQL and path.is_file():
            ordered.append(path)
    return ordered


def _created_names(text: str, pattern) -> list:
    names = []
    for match in pattern.finditer(text):
        name = match.group(1)
        if name not in names:
            names.append(name)
    return names


def load_sql_files(paths) -> tuple:
    """Read files once; return ([(path, bytes)], created tables, created views)."""
    loaded = []
    tables: list = []
    views: list = []
    for path in paths:
        try:
            data = path.read_bytes()
        except OSError as exc:
            raise SmokeError("can not read sql file %s: %s" % (path, exc))
        # Skip whole-line comments so a commented-out DDL never becomes expected.
        stripped = "\n".join(line for line in data.decode("utf-8-sig", "replace").splitlines()
                             if not line.lstrip().startswith("--"))
        for name in _created_names(stripped, CREATE_TABLE_RE):
            if name not in tables:
                tables.append(name)
        for name in _created_names(stripped, CREATE_VIEW_RE):
            if name not in views:
                views.append(name)
        loaded.append((path, data))
    return loaded, tables, views


def find_client():
    """Return the mysql client path, or None when it is not installed."""
    return shutil.which(CLIENT_NAME)


def child_env(password: str) -> dict:
    """Child environment: MYSQL_PWD is the only place the password is delegated."""
    env = os.environ.copy()
    if password:
        env[ENV_PWD] = password
    else:
        env.pop(ENV_PWD, None)
    return env


def base_command(client: str, host: str, user: str) -> list:
    return [client, "--protocol=TCP",
            "--connect-timeout=%d" % CONNECT_TIMEOUT_SECONDS,
            "--default-character-set=utf8mb4",
            "-h", host, "-u", user]


def execute(cmd, env, data=None, timeout=SQL_TIMEOUT_SECONDS):
    """Run one mysql client process without a shell; data is the stdin payload."""
    kwargs = {"capture_output": True, "timeout": timeout, "env": env}
    if data is None:
        kwargs["stdin"] = subprocess.DEVNULL
    else:
        kwargs["input"] = data
    try:
        return subprocess.run(cmd, **kwargs)
    except subprocess.TimeoutExpired:
        raise TimeoutError("timed out after %ds" % timeout)
    except OSError as exc:
        raise SmokeError("can not run mysql client %s: %s" % (cmd[0], exc))


def _text(raw) -> str:
    return (raw or b"").decode("utf-8", "replace")


def _digest(proc, limit: int = DIGEST_LIMIT) -> str:
    """First ERROR line of a failed client, else its first non-empty line."""
    lines = []
    for raw in (proc.stderr, proc.stdout):
        for line in _text(raw).splitlines():
            line = line.strip()
            if line:
                lines.append(line)
    for line in lines:
        if "ERROR" in line:
            return line[:limit]
    return lines[0][:limit] if lines else "<no output>"


def connect_check(env, client: str, host: str, user: str):
    """Return None when SELECT 1 works, else the one-line skip reason."""
    cmd = base_command(client, host, user) + ["-N", "-B", "-e", "SELECT 1"]
    try:
        proc = execute(cmd, env, timeout=CONNECT_TIMEOUT_LIMIT)
    except (SmokeError, TimeoutError) as exc:
        return str(exc)
    if proc.returncode != 0:
        return "exit=%d: %s" % (proc.returncode, _digest(proc))
    value = _text(proc.stdout).strip()
    if value != "1":
        return "unexpected SELECT 1 output: %s" % (value[:DIGEST_LIMIT] or "<empty>")
    return None


def create_database(env, cmd, database: str) -> None:
    sql = "CREATE DATABASE IF NOT EXISTS `%s` DEFAULT CHARACTER SET utf8mb4" % database
    try:
        proc = execute(cmd + ["-N", "-B", "-e", sql], env, timeout=CONNECT_TIMEOUT_LIMIT)
    except TimeoutError as exc:
        raise SmokeError("create database=%s %s" % (database, exc))
    if proc.returncode != 0:
        raise SmokeError("create database=%s exit=%d: %s"
                         % (database, proc.returncode, _digest(proc)))


def drop_database(env, cmd, database: str) -> None:
    sql = "DROP DATABASE IF EXISTS `%s`" % database
    try:
        proc = execute(cmd + ["-N", "-B", "-e", sql], env, timeout=SQL_TIMEOUT_SECONDS)
    except TimeoutError as exc:
        raise SmokeError("drop database=%s %s" % (database, exc))
    if proc.returncode != 0:
        raise SmokeError("drop database=%s exit=%d: %s"
                         % (database, proc.returncode, _digest(proc)))


def drop_database_quietly(env, cmd, database: str) -> None:
    """Best-effort drop on a failing run; the original smoke error must win."""
    try:
        drop_database(env, cmd, database)
    except SmokeError:
        pass


def rewrite_canonical_database(loaded, database: str):
    """Return loaded SQL with `USE code` / `CREATE DATABASE code` retargeted.

    The canonical schema files hardcode ``USE `code``` (and code_v2.sql also
    creates that database), which would leak a throw-away smoke run into the
    real database.  With ``--isolate-database`` those two statement forms are
    rewritten to ``--database`` so the whole run stays self-contained.
    """
    use_re = re.compile(r"(?i)\bUSE\s+`code`\s*;")
    create_re = re.compile(r"(?i)\bCREATE\s+DATABASE\s+IF\s+NOT\s+EXISTS\s+`code`")
    rewritten = []
    for path, data in loaded:
        text = data.decode("utf-8", "replace")
        text = use_re.sub("USE `%s`;" % database, text)
        text = create_re.sub("CREATE DATABASE IF NOT EXISTS `%s`" % database, text)
        rewritten.append((path, text.encode("utf-8")))
    return rewritten


def run_sql_files(env, cmd, database: str, loaded) -> None:
    db_cmd = cmd + ["--database", database]
    for path, data in loaded:
        try:
            proc = execute(db_cmd, env, data=data, timeout=SQL_TIMEOUT_SECONDS)
        except TimeoutError as exc:
            raise SmokeError("file=%s %s" % (path.name, exc))
        if proc.returncode != 0:
            raise SmokeError("file=%s exit=%d: %s"
                             % (path.name, proc.returncode, _digest(proc)))


def query_lines(env, cmd, sql: str) -> list:
    try:
        proc = execute(cmd + ["-N", "-B", "-e", sql], env, timeout=QUERY_TIMEOUT_SECONDS)
    except TimeoutError as exc:
        raise SmokeError("query %s: %s" % (exc, sql[:100]))
    if proc.returncode != 0:
        raise SmokeError("query failed exit=%d: %s" % (proc.returncode, _digest(proc)))
    return [line.strip() for line in _text(proc.stdout).splitlines() if line.strip()]


def query_int(env, cmd, sql: str) -> int:
    lines = query_lines(env, cmd, sql)
    if len(lines) != 1:
        raise SmokeError("query returned %d rows: %s" % (len(lines), sql[:120]))
    try:
        return int(lines[0])
    except ValueError:
        raise SmokeError("query returned non-integer %r: %s" % (lines[0][:80], sql[:120]))


def _columns(env, cmd, table: str) -> set:
    rows = query_lines(
        env, cmd,
        "SELECT column_name FROM information_schema.columns "
        "WHERE table_schema = DATABASE() AND table_name = '%s'" % table)
    return {row.lower() for row in rows}


def verify_schema(env, cmd, tables, views) -> int:
    """Assert the loaded schema; return the base-table count."""
    actual = {row.lower() for row in query_lines(
        env, cmd,
        "SELECT table_name FROM information_schema.tables "
        "WHERE table_schema = DATABASE() AND table_type = 'BASE TABLE'")}
    expected = {name.lower() for name in tables}
    missing = [name for name in tables if name.lower() not in actual]
    if missing:
        raise SmokeError("assert tables: missing=%s loaded=%d expected=%d"
                         % (_join(missing), len(actual), len(tables)))

    if views:
        found_views = {row.lower() for row in query_lines(
            env, cmd,
            "SELECT table_name FROM information_schema.views "
            "WHERE table_schema = DATABASE()")}
        missing_views = [name for name in views if name.lower() not in found_views]
        if missing_views:
            raise SmokeError("assert views: missing=%s" % _join(missing_views))

    if "code_tree_node" in expected:
        missing_columns = [name for name in TREE_NODE_COLUMNS
                           if name not in _columns(env, cmd, "code_tree_node")]
        if missing_columns:
            raise SmokeError("assert code_tree_node: missing columns=%s"
                             % _join(missing_columns))

    if "help_text" in expected:
        rows = query_int(env, cmd, "SELECT COUNT(*) FROM help_text")
        topics = set(query_lines(env, cmd, "SELECT topic FROM help_text"))
        missing_topics = [name for name in HELP_TEXT_TOPICS if name not in topics]
        unexpected_topics = sorted(topics.difference(HELP_TEXT_TOPICS))
        if rows != HELP_TEXT_ROWS or missing_topics or unexpected_topics:
            raise SmokeError(
                "assert help_text: rows=%d topics=%d expected=%d missing=%s unexpected=%s"
                % (rows, len(topics), HELP_TEXT_ROWS,
                   _join(missing_topics), _join(unexpected_topics)))

    if "opt_run" in expected:
        missing_columns = [name for name in OPT_RUN_COLUMNS
                           if name not in _columns(env, cmd, "opt_run")]
        if missing_columns:
            raise SmokeError("assert opt_run: missing columns=%s" % _join(missing_columns))

    for table, minimum in (("language", MIN_LANGUAGE_ROWS),
                           ("token_type", MIN_TOKEN_TYPE_ROWS),
                           ("tree_languages", MIN_TREE_LANGUAGE_ROWS)):
        if table in expected:
            rows = query_int(env, cmd, "SELECT COUNT(*) FROM %s" % table)
            if rows < minimum:
                raise SmokeError("assert %s: rows=%d expected>=%d"
                                 % (table, rows, minimum))
    return len(actual)


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        description="P96 real MySQL 8 smoke test for the doc/code-database SQL scripts")
    parser.add_argument("--sql-dir", default=DEFAULT_SQL_DIR,
                        help="directory holding the SQL files (default: %(default)s; "
                             "relative paths resolve against the repository root)")
    parser.add_argument("--files", default=None,
                        help="comma separated SQL file names under --sql-dir, run in the "
                             "given order (default: code_v2.sql, code_v3_selfgen.sql, "
                             "then the remaining code_v3_*.sql sorted)")
    parser.add_argument("--host", default=_env(ENV_HOST) or DEFAULT_HOST,
                        help="MySQL host (default: env %s or %%(default)s)" % ENV_HOST)
    parser.add_argument("--user", default=_env(ENV_USER) or DEFAULT_USER,
                        help="MySQL user (default: env %s or %%(default)s)" % ENV_USER)
    parser.add_argument("--password", default=None,
                        help="MySQL password (default: env %s, then %s; delegated to "
                             "the client only through MYSQL_PWD, never argv)"
                             % (ENV_PASSWORD, ENV_PWD))
    parser.add_argument("--database", default=_env(ENV_DATABASE) or DEFAULT_DATABASE,
                        help="database to create/load (default: env %s or %%(default)s)"
                             % ENV_DATABASE)
    parser.add_argument("--drop-database", action="store_true",
                        help="drop the database after the run (throw-away smoke DBs "
                             "only: --database must start with 'code_smoke')")
    parser.add_argument("--isolate-database", action="store_true",
                        help="rewrite the hardcoded `USE code` / `CREATE DATABASE code` "
                             "statements in the loaded SQL to --database; use with a "
                             "throw-away --database and --drop-database so a smoke run "
                             "never touches the canonical code database")
    return parser


def main(argv=None) -> int:
    args = build_parser().parse_args(argv)
    try:
        sql_dir = resolve_sql_dir(args.sql_dir)
        files = select_sql_files(args.files, sql_dir)
        loaded, expected_tables, expected_views = load_sql_files(files)

        database = (args.database or "").strip() or DEFAULT_DATABASE
        if not DATABASE_RE.match(database):
            raise SmokeError("invalid database name: %r (want [A-Za-z0-9_$]{1,%d})"
                             % (database, MAX_DATABASE_LENGTH))
        if args.drop_database and not database.lower().startswith(DROP_DB_PREFIX):
            raise SmokeError("--drop-database requires a throw-away database starting "
                             "with %r, got %r (the canonical database is never dropped)"
                             % (DROP_DB_PREFIX, database))
        if args.isolate_database:
            loaded = rewrite_canonical_database(loaded, database)
        host = (args.host or "").strip() or DEFAULT_HOST
        user = (args.user or "").strip() or DEFAULT_USER
        password = args.password if args.password is not None else _env_password()

        client = find_client()
        if not client:
            print("mysql_smoke=skipped reason=mysql client not found")
            return 0

        env = child_env(password)
        cmd = base_command(client, host, user)
        reason = connect_check(env, client, host, user)
        if reason is not None:
            print("mysql_smoke=skipped reason=connect failed: %s" % reason)
            return 0

        create_database(env, cmd, database)
        db_cmd = cmd + ["--database", database]
        try:
            run_sql_files(env, cmd, database, loaded)
            table_count = verify_schema(env, db_cmd, expected_tables, expected_views)
        except SmokeError:
            if args.drop_database:
                drop_database_quietly(env, cmd, database)
            raise
        if args.drop_database:
            drop_database(env, cmd, database)
    except SmokeError as exc:
        print("mysql_smoke_error: %s" % exc)
        return 1
    print("mysql_smoke=ok database=%s files=%d tables=%d"
          % (database, len(loaded), table_count))
    return 0


if __name__ == "__main__":
    sys.exit(main())
