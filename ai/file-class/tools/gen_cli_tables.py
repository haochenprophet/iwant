#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""从 src/file 生成 CLI 帮助文档用的动作表（单一事实源：file_action.h/.i）。

输出：ai/file-class/notes/cli-action-table.md
"""
from __future__ import annotations

import re
import sys
from pathlib import Path

if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")

ROOT = Path(__file__).resolve().parents[3]
HEADER = ROOT / "src" / "file" / "file_action.h"
TABLE = ROOT / "src" / "file" / "file_action.i"
OUT = ROOT / "ai" / "file-class" / "notes" / "cli-action-table.md"

LEGACY = {
    "read", "cat", "cut", "copy", "cp", "create", "add", "remove", "rm", "delete", "del",
    "rename", "rn", "move", "mv", "exist", "ex", "size", "sz", "merge", "+", "replace", "rp",
    "compare", "fc", "insert", "ins", "checksum", "chksum", "crc", "md5", "find", "fd",
    "find_relpace", "fr", "list", "ls", "dir", "ll", "different", "diff", "swap", "sw",
}


def parse_enum_order(text: str) -> list:
    match = re.search(r"enum class FileAtcion\s*\{(.*?)\};", text, re.S)
    body = re.sub(r"//[^\n]*", "", match.group(1))
    names = []
    for token in re.split(r"[,\s]+", body):
        token = token.strip()
        if token and re.fullmatch(r"[A-Za-z_]\w*", token):
            names.append(token)
    return names


def main() -> int:
    order = parse_enum_order(HEADER.read_text(encoding="utf-8", errors="replace"))
    value = {name: index for index, name in enumerate(order)}

    rows = []
    for line in TABLE.read_text(encoding="utf-8", errors="replace").splitlines():
        if "FileAtcion::" not in line or "EatcionRelation" not in line:
            continue
        action = re.search(r"FileAtcion::(\w+)", line)
        help_text = re.search(r'\(char\s*\*\)\s*FILE_\w+_HELP', line)
        name = re.search(r'\(char\s*\*\)\s*"([^"]+)"', line)
        if not action or not name:
            continue
        rows.append((value.get(action.group(1), -1), name.group(1), action.group(1)))

    lines = ["| # | 命令 | 参数（帮助表原文） | 类型 |", "| ---: | --- | --- | --- |"]
    help_map = {}
    # HELP macros live in file_action.h (AT-14: no _HELP macro inside .i).
    for match in re.finditer(r'#define\s+(FILE_\w+_HELP)\s+"([^"]*)"',
                             HEADER.read_text(encoding="utf-8", errors="replace")):
        help_map[match.group(1)] = match.group(2)
    if not help_map:
        for match in re.finditer(r'#define\s+(FILE_\w+_HELP)\s+"([^"]*)"',
                                 TABLE.read_text(encoding="utf-8", errors="replace")):
            help_map[match.group(1)] = match.group(2)
    # 重新按行取 help 宏名
    detail = []
    for line in TABLE.read_text(encoding="utf-8", errors="replace").splitlines():
        if "FileAtcion::" not in line or "EatcionRelation" not in line:
            continue
        action = re.search(r"FileAtcion::(\w+)", line)
        macro = re.search(r"FILE_(\w+)_HELP", line)
        name = re.search(r'\(char\s*\*\)\s*"([^"]+)"', line)
        if not (action and macro and name):
            continue
        detail.append((value.get(action.group(1), -1), name.group(1),
                       help_map.get("FILE_" + macro.group(1) + "_HELP", "").strip()))
    detail.sort()
    for number, word, help_text in detail:
        kind = "旧" if word in LEGACY else "新"
        lines.append(f"| {number} | `{word}` | `{help_text}` | {kind} |")

    OUT.parent.mkdir(parents=True, exist_ok=True)
    OUT.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"wrote {OUT} rows={len(detail)} legacy={sum(1 for _, w, _ in detail if w in LEGACY)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
