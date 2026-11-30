#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""action_diff.py - compare actions.kdb spec vs real code_action.h/.i."""
from __future__ import annotations

import re
import sys
from pathlib import Path

if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")

ROOT = Path(__file__).resolve().parents[3]
SPEC = ROOT / "ai" / "code-package" / "validation" / "actions.kdb"
HEADER = ROOT / "src" / "code" / "code_action.h"
TABLE = ROOT / "src" / "code" / "code_action.i"


def parse_spec() -> dict[str, int]:
    out: dict[str, int] = {}
    for line in SPEC.read_text(encoding="utf-8-sig", errors="replace").splitlines():
        m = re.match(r"\s*action\s+(\S+)\s+BIT(\d+)\s", line)
        if m:
            out[m.group(1)] = int(m.group(2))
    return out


def parse_enum() -> dict[str, int]:
    text = HEADER.read_text(encoding="utf-8", errors="replace")
    body = re.search(r"enum class CodeAtcion\s*\{(.*?)\};", text, re.S)
    out: dict[str, int] = {}
    for m in re.finditer(r"(\w+)\s*=\s*BIT(\d+)", body.group(1)):
        out[m.group(1)] = int(m.group(2))
    return out


def parse_table_words() -> list[str]:
    text = TABLE.read_text(encoding="utf-8", errors="replace")
    words: list[str] = []
    for line in text.splitlines():
        m = re.search(r"\(char \*\)\"(\w+)\"", line)
        if m:
            words.append(m.group(1))
    return words


def main() -> int:
    spec = parse_spec()
    enum = parse_enum()
    table = parse_table_words()
    errors = []
    if not spec:
        errors.append("spec is empty")
    for word, bit in spec.items():
        if word not in enum:
            errors.append(f"word not in enum: {word}")
        elif enum[word] != bit:
            errors.append(f"bit mismatch: {word} spec=BIT{bit} enum=BIT{enum[word]}")
        if word not in table:
            errors.append(f"word not in action table: {word}")
    if len(table) != len(spec):
        errors.append(f"table rows {len(table)} != spec actions {len(spec)}")
    if errors:
        for e in errors:
            print(f"action_diff_error: {e}")
        return 1
    print(f"action_diff=ok actions={len(spec)} enum_bits={len(spec)} table_words={len(table)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
