#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""动作表一致性检查：enum / 动作表 / 参数解析 / 派发 四处必须对齐。

用法（仓库根目录）：
    python ai/file-class/tools/file_action_check.py
退出码：0 全部通过；1 有问题。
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
IMPL = ROOT / "src" / "file" / "file.cpp"


def read(path: Path) -> str:
    return path.read_text(encoding="utf-8", errors="replace")


def parse_enum(text: str) -> list:
    match = re.search(r"enum class FileAtcion\s*\{(.*?)\};", text, re.S)
    if not match:
        return []
    body = re.sub(r"//[^\n]*", "", match.group(1))
    names = []
    for token in re.split(r"[,\s]+", body):
        token = token.strip()
        if token and re.fullmatch(r"[A-Za-z_]\w*", token):
            names.append(token)
    return names


def parse_table(text: str) -> list:
    rows = []
    for line in text.splitlines():
        if "FileAtcion::" not in line or "EatcionRelation" not in line:
            continue
        action = re.search(r"FileAtcion::(\w+)", line)
        name = re.search(r'\(char\s*\*\)\s*"([^"]+)"', line)
        if action and name:
            rows.append((name.group(1), action.group(1), line.strip()))
    return rows


def main() -> int:
    enum_names = parse_enum(read(HEADER))
    rows = parse_table(read(TABLE))
    impl = read(IMPL)

    errors = []
    if not enum_names:
        errors.append("无法解析 FileAtcion 枚举")
    if not rows:
        errors.append("无法解析动作表")

    enum_set = set(enum_names)
    table_actions = [action for _, action, _ in rows]
    table_names = [name for name, _, _ in rows]

    missing_enum = [a for a in table_actions if a not in enum_set]
    if missing_enum:
        errors.append(f"动作表引用了不存在的枚举值：{missing_enum}")

    unused_enum = [n for n in enum_names if n != "none" and n not in set(table_actions)]
    if unused_enum:
        errors.append(f"枚举值未进动作表：{unused_enum}")

    duplicated_names = sorted({n for n in table_names if table_names.count(n) > 1})
    if duplicated_names:
        errors.append(f"动作词重复：{duplicated_names}")

    duplicated_actions = sorted({a for a in table_actions if table_actions.count(a) > 1})
    if duplicated_actions:
        errors.append(f"同一动作值对应多行（别名行应同值，仅提示）：{duplicated_actions}")

    dispatch = set(re.findall(r"FileAtcion::(\w+)", impl))
    missing_dispatch = sorted(set(table_actions) - dispatch)
    if missing_dispatch:
        errors.append(f"动作表有、do_action/set_action_parameter 未处理：{missing_dispatch}")

    count_macro = re.search(r"#define\s+FILE_ACTION_COUNT\s+\(sizeof\(file_action\)\s*/\s*sizeof\(Action\)\)", read(TABLE))
    if not count_macro:
        errors.append("FILE_ACTION_COUNT 宏缺失或被改写")

    print(f"enum values      : {len(enum_names)} (none + {len(enum_names)-1})")
    print(f"table rows       : {len(rows)}")
    print(f"table actions    : {len(set(table_actions))}")
    print(f"impl references  : {len(dispatch)}")
    if duplicated_actions:
        print(f"alias rows       : {len(duplicated_actions)} actions share rows (expected for alias)")
    for error in errors:
        print(f"ERROR {error}")
    print(f"summary: errors={len(errors)}")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
