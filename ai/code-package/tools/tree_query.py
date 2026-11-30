#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""tree_query.py - offline query of code_tree/1 JSON by kind/name/path (P81).

Reads the JSON exported by "code_cli.exe tree" and prints matching nodes, so a
tree can be inspected without re-scanning the source file:

    code_cli.exe tree samples/tree_sample.cpp knowledge/cpp.kdb cpp tree.json
    python ai/code-package/tools/tree_query.py --json tree.json --kind Function
    python ai/code-package/tools/tree_query.py --json tree.json --path "Module module/Class Demo"

Filters are AND combined (all omitted -> every node):
    --kind   node kind, exact match (Module|Class|Function|Variable|Parameter|...)
    --name   node name, case-sensitive substring
    --path   node path, case-sensitive prefix
    --limit  print at most N rows, 0 = unlimited (default)
    --strict reject malformed nodes (missing/bad field, duplicate index) instead
             of tolerating them; the schema is always checked, --strict only
             hardens the per-node validation

Nodes are sorted by index. Output, one line per printed node:

    tree_query_match index=4 kind=Function name=add path=Module module/Class Demo/Function add line=5
    tree_query=ok matches=1 total=1

matches = rows printed (respects --limit); total = rows that passed the filters.

No match prints one "tree_query=none kind=... name=... path=..." line and exits 1.
A missing/invalid/wrong-schema JSON prints one "tree_query_error: ..." line and
exits 1. Only the standard library, Python 3.8+, UTF-8.
"""
from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path

if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")

SCHEMA = "code_tree/1"
FIELDS = ("index", "kind", "name", "path", "line")
TYPES = {"index": int, "kind": str, "name": str, "path": str, "line": int}
DEFAULTS = {"index": 0, "kind": "", "name": "", "path": "", "line": 0}


class QueryError(Exception):
    """Fatal input problem reported as one tree_query_error line."""


def _non_negative_int(text: str) -> int:
    try:
        value = int(text, 10)
    except ValueError:
        raise argparse.ArgumentTypeError("not an integer: %r" % text)
    if value < 0:
        raise argparse.ArgumentTypeError("must be >= 0: %r" % text)
    return value


def _lenient_int(value: object) -> int:
    if isinstance(value, bool):
        return 0
    if isinstance(value, int):
        return value
    if isinstance(value, str):
        try:
            return int(value, 10)
        except ValueError:
            return 0
    return 0


def _normalize(node: object, position: int, strict: bool) -> dict | None:
    """Return a node with normalized index/kind/name/path/line fields."""
    if not isinstance(node, dict):
        if strict:
            raise QueryError("nodes[%d] is not an object" % position)
        return None
    if strict:
        missing = [key for key in FIELDS if key not in node]
        if missing:
            raise QueryError("nodes[%d] misses %s" % (position, ",".join(missing)))
    result = {}
    for key in FIELDS:
        value = node.get(key, DEFAULTS[key])
        expected = TYPES[key]
        if isinstance(value, bool) or not isinstance(value, expected):
            if strict:
                raise QueryError("nodes[%d] has bad %s: %r" % (position, key, value))
            if expected is int:
                value = _lenient_int(value)
            else:
                value = "" if value is None else str(value)
        result[key] = value
    return result


def load_nodes(path: Path, strict: bool) -> list[dict]:
    """Read a code_tree/1 JSON file and return its nodes sorted by index."""
    try:
        raw = path.read_text(encoding="utf-8-sig", errors="replace")
    except OSError as exc:
        raise QueryError("can not read json %s: %s" % (path, exc))
    try:
        data = json.loads(raw)
    except json.JSONDecodeError as exc:
        raise QueryError("invalid json %s: %s" % (path, exc))
    if not isinstance(data, dict):
        raise QueryError("json root is not an object: %s" % path)
    schema = data.get("schema")
    if schema != SCHEMA:
        raise QueryError("unsupported schema %r (expected %r)" % (schema, SCHEMA))
    raw_nodes = data.get("nodes")
    if not isinstance(raw_nodes, list):
        raise QueryError("json has no nodes array: %s" % path)
    nodes = []
    for position, node in enumerate(raw_nodes):
        normalized = _normalize(node, position, strict)
        if normalized is not None:
            nodes.append(normalized)
    if strict:
        seen = set()
        for node in nodes:
            if node["index"] in seen:
                raise QueryError("duplicate node index %d" % node["index"])
            seen.add(node["index"])
    nodes.sort(key=lambda node: node["index"])
    return nodes


def match_node(node: dict, kind: str, name: str, path: str) -> bool:
    """AND of the three optional filters; empty values are disabled."""
    if kind and node["kind"] != kind:
        return False
    if name and name not in node["name"]:
        return False
    if path and not node["path"].startswith(path):
        return False
    return True


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        description="query a code_tree/1 JSON file by kind/name/path",
        epilog="example: tree_query.py --json tree.json --kind Function --name add")
    parser.add_argument("--json", required=True, help="code_tree/1 JSON file")
    parser.add_argument("--kind", default="",
                        help="node kind, exact match, e.g. Function|Class|Variable")
    parser.add_argument("--name", default="",
                        help="node name, case-sensitive substring")
    parser.add_argument("--path", default="",
                        help="node path, case-sensitive prefix, e.g. 'Module module/Class Demo'")
    parser.add_argument("--limit", type=_non_negative_int, default=0,
                        help="print at most N rows, 0 = unlimited (default)")
    parser.add_argument("--strict", action="store_true",
                        help="reject malformed nodes instead of tolerating defaults")
    return parser


def main(argv: list[str] | None = None) -> int:
    args = build_parser().parse_args(argv)
    try:
        nodes = load_nodes(Path(args.json), args.strict)
    except QueryError as exc:
        print("tree_query_error: " + str(exc))
        return 1

    hits = [node for node in nodes if match_node(node, args.kind, args.name, args.path)]
    if not hits:
        print("tree_query=none kind=%s name=%s path=%s" % (args.kind, args.name, args.path))
        return 1

    printed = hits[: args.limit] if args.limit > 0 else hits
    for node in printed:
        print("tree_query_match index=%d kind=%s name=%s path=%s line=%d" % (
            node["index"], node["kind"], node["name"], node["path"], node["line"]))
    print("tree_query=ok matches=%d total=%d" % (len(printed), len(hits)))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
