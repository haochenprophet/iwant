#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""文件操作命令目录：校验 + 导出。

事实源是 `doc/file/file-class/10-command-catalog.md` 的 14 张命令表；
本工具负责：
  1. 校验编号连续、命令词/别名全局唯一、旧 43 条动作词全覆盖、状态/优先级合法、族标题条数一致；
  2. 导出 `data/commands.json` 与 `data/commands.csv`；
  3. 生成按族分组的 `--help` 草稿 `data/commands-help.txt`。

用法（仓库根目录）：
    python ai/file-class/tools/command_catalog.py check
    python ai/file-class/tools/command_catalog.py export
    python ai/file-class/tools/command_catalog.py all
    python ai/file-class/tools/command_catalog.py all --catalog doc/file/file-class/10-command-catalog.md
"""
from __future__ import annotations

import argparse
import csv
import json
import re
import sys
from dataclasses import dataclass, field
from pathlib import Path

if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")

# 现有 src/file/file_action.i 的 43 个动作词（必须全部保留）
LEGACY = [
    "read", "cat", "cut", "copy", "cp", "create", "add", "remove", "rm", "delete", "del",
    "rename", "rn", "move", "mv", "exist", "ex", "size", "sz", "merge", "+", "replace", "rp",
    "compare", "fc", "insert", "ins", "checksum", "chksum", "crc", "md5", "find", "fd",
    "find_relpace", "fr", "list", "ls", "dir", "ll", "different", "diff", "swap", "sw",
]

STATUS = {"现有", "现有·扩展", "新增", "别名", "重命名", "现有·弃用", "现有·扩展·弃用"}
ROW_RE = re.compile(
    r"^\|\s*(C-\d{3})\s*\|\s*(.+?)\s*\|\s*(.+?)\s*\|\s*(.+?)\s*\|\s*(.+?)\s*\|\s*(P[0-3])\s*\|\s*$"
)
CATEGORY_RE = re.compile(r"^###\s*4\.(\d+)\s+(.+?)（(\d+)\s*条）\s*$")
NAME_RE = re.compile(r"`([^`]+)`")


@dataclass
class Command:
    id: str
    number: int
    category: str
    names: list = field(default_factory=list)
    syntax: str = ""
    summary: str = ""
    status: str = ""
    priority: str = ""

    @property
    def name(self) -> str:
        return self.names[0]

    @property
    def aliases(self) -> list:
        return self.names[1:]


def parse(catalog: Path) -> tuple:
    lines = catalog.read_text(encoding="utf-8").splitlines()
    commands: list = []
    errors: list = []
    category = ""
    declared: dict = {}
    counts: dict = {}
    for line in lines:
        head = CATEGORY_RE.match(line)
        if head:
            category = f"{head.group(1)} {head.group(2).strip()}"
            declared[category] = int(head.group(3))
            counts[category] = 0
            continue
        row = ROW_RE.match(line.replace("\\|", "\x01"))
        if not row:
            continue
        cid, names_cell, syntax, summary, status, priority = (part.replace("\x01", "|") for part in row.groups())
        names = NAME_RE.findall(names_cell)
        if not names:
            errors.append(f"{cid}: 命令列没有反引号包裹的命令词 -> {names_cell}")
            continue
        if status not in STATUS:
            errors.append(f"{cid}: 非法状态「{status}」")
        commands.append(Command(
            id=cid, number=int(cid.split("-")[1]), category=category, names=names,
            syntax=syntax.strip().strip("`"), summary=summary.strip(), status=status, priority=priority))
        if category:
            counts[category] = counts.get(category, 0) + 1

    for category, count in counts.items():
        if category in declared and declared[category] != count:
            errors.append(f"族「{category}」标题声明 {declared[category]} 条，实际 {count} 条")
    return commands, errors, counts


def validate(commands: list) -> list:
    errors: list = []
    numbers = [c.number for c in commands]
    if numbers != list(range(1, len(commands) + 1)):
        missing = sorted(set(range(1, len(commands) + 1)) - set(numbers))
        errors.append(f"编号不连续：缺 {missing[:10]}，共 {len(commands)} 条")

    seen: dict = {}
    for command in commands:
        for name in command.names:
            key = name.lower()
            if key in seen:
                errors.append(f"命令词重复：「{name}」出现在 {seen[key]} 与 {command.id}")
            else:
                seen[key] = command.id

    all_words = {name.lower() for command in commands for name in command.names}
    missing_legacy = [word for word in LEGACY if word.lower() not in all_words]
    if missing_legacy:
        errors.append(f"旧动作词丢失：{missing_legacy}")

    known_categories = {command.category for command in commands}
    for command in commands:
        if command.category not in known_categories:
            errors.append(f"{command.id}: 未归入任何族（不在 4.x 表内）")
    return errors


def export(commands: list, out_dir: Path) -> None:
    out_dir.mkdir(parents=True, exist_ok=True)
    payload = {
        "generated_by": "ai/file-class/tools/command_catalog.py",
        "source": "doc/file/file-class/10-command-catalog.md",
        "total": len(commands),
        "by_priority": {level: sum(1 for c in commands if c.priority == level) for level in ("P0", "P1", "P2", "P3")},
        "by_status": {status: sum(1 for c in commands if c.status == status)
                      for status in sorted({c.status for c in commands})},
        "commands": [{
            "id": c.id,
            "number": c.number,
            "category": c.category,
            "name": c.name,
            "aliases": c.aliases,
            "syntax": c.syntax,
            "summary": c.summary,
            "status": c.status,
            "priority": c.priority,
        } for c in commands],
    }
    (out_dir / "commands.json").write_text(json.dumps(payload, ensure_ascii=False, indent=2) + "\n", encoding="utf-8", newline="\r\n")
    with (out_dir / "commands.csv").open("w", encoding="utf-8-sig", newline="") as handle:
        writer = csv.writer(handle)
        writer.writerow(["id", "category", "name", "aliases", "syntax", "summary", "status", "priority"])
        for c in commands:
            writer.writerow([c.id, c.category, c.name, " ".join(c.aliases), c.syntax, c.summary, c.status, c.priority])
    print(f"export: {out_dir / 'commands.json'} ({len(commands)} commands)")
    print(f"export: {out_dir / 'commands.csv'} ({len(commands)} rows)")


def export_help(commands: list, out_path: Path) -> None:
    lines = ["usage: file <command> [options] [args]", "", "commands:"]
    current = None
    for command in commands:
        if command.category != current:
            current = command.category
            lines.append(f"\n  # {current}")
        alias = f" ({', '.join(command.aliases)})" if command.aliases else ""
        lines.append(f"  {command.syntax}")
        lines.append(f"      {alias.lstrip()}{'' if not alias else ' '}{command.summary}")
    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\r\n")
    print(f"help: {out_path}")


def main(argv: list) -> int:
    parser = argparse.ArgumentParser(description="文件操作命令目录校验/导出")
    parser.add_argument("command", choices=["check", "export", "all"])
    parser.add_argument("--catalog", default="doc/file/file-class/10-command-catalog.md")
    parser.add_argument("--out", default="doc/file/file-class/data")
    args = parser.parse_args(argv)

    catalog = Path(args.catalog)
    if not catalog.exists():
        print(f"error: catalog not found: {catalog}")
        return 1
    commands, parse_errors, counts = parse(catalog)
    errors = parse_errors + validate(commands)

    print(f"parsed: {len(commands)} commands, {len(counts)} categories")
    for category, count in counts.items():
        print(f"  {category}: {count}")
    priorities = {level: sum(1 for c in commands if c.priority == level) for level in ("P0", "P1", "P2", "P3")}
    print(f"priorities: {priorities}")
    print(f"new commands: {sum(1 for c in commands if c.status.startswith('新增'))}, "
          f"legacy entries: {len(LEGACY)}")

    if args.command in ("check", "all"):
        for error in errors:
            print(f"ERROR {error}")
        print(f"summary: errors={len(errors)}")
        if args.command == "check":
            return 1 if errors else 0
    if args.command in ("export", "all"):
        out_dir = Path(args.out)
        export(commands, out_dir)
        export_help(commands, out_dir / "commands-help.txt")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
