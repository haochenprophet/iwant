#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""file-class 知识库校验 / 导出工具。

用途
----
1. 校验 300 条优化草稿（编号连续性、8 字段、优先级配额、文献引用、标题唯一性、近似重复）。
2. 导出机器可读数据（CSV / JSON / 索引 Markdown）。
3. 解析 src/file/file_action.i（行）+ src/file/file_action.h（HELP 宏），导出全部动作的机器可读表。

用法（在仓库根目录执行）
------------------------
    python ai/file-class/tools/kb_check.py check
    python ai/file-class/tools/kb_check.py check --drafts ai/file-class/drafts
    python ai/file-class/tools/kb_check.py export --out doc/file/file-class/data
    python ai/file-class/tools/kb_check.py actions --out doc/file/file-class/data/actions.json   # 73 rows (file_action.h HELP + file_action.i rows)
    python ai/file-class/tools/kb_check.py index --out doc/file/file-class/07-optimizations/README.md

退出码：0 = 全部通过（允许 warning）；1 = 存在 error。
"""
from __future__ import annotations

import argparse
import csv
import difflib
import json
import re
import sys
import unicodedata
from dataclasses import dataclass, field
from pathlib import Path

# Windows 控制台默认 cp936，统一按 UTF-8 输出，避免中文报告乱码。
if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    sys.stderr.reconfigure(encoding="utf-8", errors="replace")

PART_RANGES = {
    "opt-01-io-core.md": (1, 60),
    "opt-02-metadata-path.md": (61, 120),
    "opt-03-reliability-safety.md": (121, 180),
    "opt-04-performance-algo.md": (181, 240),
    "opt-05-architecture-cli.md": (241, 300),
}
FIELD_ORDER = ["目标", "层次", "现状", "建议", "方案", "收益", "风险", "参考"]
FIELD_LIMITS = {"现状": 200, "建议": 200, "收益": 160}
TITLE_LIMIT = 40
P0_LIMIT, P1_LIMIT = 10, 22
ITEM_RE = re.compile(r"^###\s+O-(\d{3})\s+(.+?)\s*$")
FIELD_RE = re.compile(r"^-\s*(" + "|".join(FIELD_ORDER) + r")\s*[:：]\s*(.*)$")
REF_RE = re.compile(r"\[S(\d{2})\]")
PRIORITY_RE = re.compile(r"P([012])")


@dataclass
class Item:
    oid: str
    number: int
    part: str
    source: str
    title: str = ""
    fields: dict = field(default_factory=dict)
    line: int = 0

    @property
    def priority(self) -> str:
        match = PRIORITY_RE.search(self.fields.get("风险", ""))
        return f"P{match.group(1)}" if match else "P?"

    @property
    def refs(self) -> list:
        return sorted(set("S" + n for n in REF_RE.findall(self.fields.get("参考", ""))))


def parse_items(path: Path, part: str) -> list:
    text = path.read_text(encoding="utf-8")
    items: list = []
    current = None
    current_field = None
    for lineno, line in enumerate(text.splitlines(), 1):
        match = ITEM_RE.match(line)
        if match:
            current = Item(oid=f"O-{match.group(1)}", number=int(match.group(1)),
                           part=part, source=path.name, title=match.group(2).strip(), line=lineno)
            items.append(current)
            current_field = None
            continue
        if current is None:
            continue
        field_match = FIELD_RE.match(line)
        if field_match:
            current_field = field_match.group(1)
            current.fields[current_field] = field_match.group(2).strip()
            continue
        if line.startswith("### ") or line.startswith("## "):
            current = None
            current_field = None
            continue
        if current_field and line.strip():
            current.fields[current_field] += "\n" + line
    return items


def known_refs(literature: Path) -> set:
    if not literature.exists():
        return set()
    text = literature.read_text(encoding="utf-8", errors="replace")
    return set("S" + n for n in re.findall(r"\bS(\d{2})\b", text))


def normalize_title(title: str) -> str:
    text = unicodedata.normalize("NFKC", title).lower()
    return re.sub(r"[\s`'\"（）()【】\[\]，,。.:：、/·—-]+", "", text)


def check(drafts: Path, literature: Path) -> tuple:
    errors: list = []
    warnings: list = []
    all_items: list = []
    refs_known = known_refs(literature)

    for filename, (first, last) in PART_RANGES.items():
        path = drafts / filename
        if not path.exists():
            errors.append(f"[缺失] {filename} 不存在")
            continue
        items = parse_items(path, filename)
        all_items.extend(items)
        expected = last - first + 1
        if len(items) != expected:
            errors.append(f"[条数] {filename}: {len(items)} 条，应为 {expected}")

        numbers = [item.number for item in items]
        if numbers != list(range(first, last + 1)):
            missing = sorted(set(range(first, last + 1)) - set(numbers))
            extra = sorted(set(numbers) - set(range(first, last + 1)))
            errors.append(f"[编号] {filename}: 不连续/越界；缺 {missing[:8]}；多 {extra[:8]}")

        priorities = {"P0": 0, "P1": 0, "P2": 0, "P?": 0}
        for item in items:
            missing_fields = [name for name in FIELD_ORDER if not item.fields.get(name, "").strip()]
            if missing_fields:
                errors.append(f"[字段] {item.oid} 缺 {missing_fields}")
            for name in FIELD_ORDER:
                value = item.fields.get(name, "")
                limit = FIELD_LIMITS.get(name)
                if limit and len(value) > limit:
                    warnings.append(f"[长度] {item.oid} {name}={len(value)} 字 > {limit}")
            if len(item.title) > TITLE_LIMIT:
                warnings.append(f"[标题] {item.oid} 标题 {len(item.title)} 字 > {TITLE_LIMIT}")
            priorities[item.priority] = priorities.get(item.priority, 0) + 1
            if not item.refs:
                errors.append(f"[引用] {item.oid} 缺 [Sxx] 参考文献")
            elif refs_known:
                unknown = [ref for ref in item.refs if ref not in refs_known]
                if unknown:
                    errors.append(f"[引用] {item.oid} 未在文献表中定义：{unknown}")
            if "`src/" not in item.fields.get("目标", "") and "src/" not in item.fields.get("目标", ""):
                warnings.append(f"[目标] {item.oid} 目标字段没有源码位置")

        if priorities["P0"] > P0_LIMIT:
            errors.append(f"[优先级] {filename}: P0={priorities['P0']} 超过 {P0_LIMIT}")
        if priorities["P1"] > P1_LIMIT:
            errors.append(f"[优先级] {filename}: P1={priorities['P1']} 超过 {P1_LIMIT}")
        if priorities["P?"]:
            errors.append(f"[优先级] {filename}: {priorities['P?']} 条无法解析优先级")
        distinct = {ref for item in items for ref in item.refs if not refs_known or ref in refs_known}
        if len(distinct) < 8:
            warnings.append(f"[引用] {filename}: 只用到 {len(distinct)} 个不同文献 ID（建议 ≥8）")

    # 全局：编号唯一、标题唯一、近似重复
    seen: dict = {}
    for item in all_items:
        seen.setdefault(item.number, []).append(item.oid)
    duplicates = {number: oids for number, oids in seen.items() if len(oids) > 1}
    if duplicates:
        errors.append(f"[编号] 全局重复：{list(duplicates.items())[:5]}")

    title_map: dict = {}
    for item in all_items:
        key = normalize_title(item.title)
        if key in title_map:
            errors.append(f"[标题] 重复：{title_map[key]} 与 {item.oid} ->「{item.title}」")
        else:
            title_map[key] = item.oid

    normalized = [(normalize_title(item.title), item) for item in all_items]
    for index, (key_a, item_a) in enumerate(normalized):
        for key_b, item_b in normalized[index + 1:]:
            if abs(len(key_a) - len(key_b)) > 6:
                continue
            ratio = difflib.SequenceMatcher(None, key_a, key_b).ratio()
            if ratio >= 0.88:
                warnings.append(f"[近似] {item_a.oid}「{item_a.title}」≈ {item_b.oid}「{item_b.title}」({ratio:.2f})")

    return errors, warnings, all_items


def export(items: list, out_dir: Path) -> None:
    out_dir.mkdir(parents=True, exist_ok=True)
    columns = ["id", "part", "number", "title", "priority", "target", "layer", "problem",
               "suggestion", "benefit", "risk", "refs", "source", "line"]
    with (out_dir / "optimizations.csv").open("w", encoding="utf-8-sig", newline="") as handle:
        writer = csv.DictWriter(handle, fieldnames=columns)
        writer.writeheader()
        for item in items:
            writer.writerow({
                "id": item.oid,
                "part": item.part,
                "number": item.number,
                "title": item.title,
                "priority": item.priority,
                "target": item.fields.get("目标", "").replace("\n", " "),
                "layer": item.fields.get("层次", "").replace("\n", " "),
                "problem": item.fields.get("现状", "").replace("\n", " "),
                "suggestion": item.fields.get("建议", "").replace("\n", " "),
                "benefit": item.fields.get("收益", "").replace("\n", " "),
                "risk": item.fields.get("风险", "").replace("\n", " "),
                "refs": " ".join(item.refs),
                "source": item.source,
                "line": item.line,
            })

    payload = {
        "generated_by": "ai/file-class/tools/kb_check.py",
        "total": len(items),
        "by_priority": {
            level: sum(1 for item in items if item.priority == level) for level in ("P0", "P1", "P2")
        },
        "items": [{
            "id": item.oid,
            "number": item.number,
            "part": item.part,
            "title": item.title,
            "priority": item.priority,
            "target": item.fields.get("目标", ""),
            "layer": item.fields.get("层次", ""),
            "problem": item.fields.get("现状", ""),
            "suggestion": item.fields.get("建议", ""),
            "plan": item.fields.get("方案", ""),
            "benefit": item.fields.get("收益", ""),
            "risk": item.fields.get("风险", ""),
            "refs": item.refs,
            "source": item.source,
            "line": item.line,
        } for item in items],
    }
    (out_dir / "optimizations.json").write_text(
        json.dumps(payload, ensure_ascii=False, indent=2), encoding="utf-8")
    print(f"export: {out_dir / 'optimizations.csv'} ({len(items)} rows)")
    print(f"export: {out_dir / 'optimizations.json'} ({len(items)} items)")


CROSS_PART_NOTES = [
    ("O-030 ↔ O-195", "`strstr` 处理二进制：P1 讲调用契约，P4 讲匹配算法", "先按 O-030 改接口，再用 O-195 换实现"),
    ("O-024 ↔ O-229", "hex 输出 O(n²)：P1 讲缓冲，P4 讲算法", "O-229 一次修完"),
    ("O-029 ↔ O-220/O-221", "零拷贝复制：P1 讲平台通路，P4 讲性能", "O-220 实现，O-029 只保留回退路径"),
    ("O-042 ↔ O-223", "`writev` 拼接：P1 讲接口，P4 讲内核拷贝", "O-223 实施"),
    ("O-053 ↔ O-228", "`posix_fadvise` 预取：P1 讲调用契约，P4 讲命中率", "O-228 实施"),
    ("O-025/O-041 ↔ O-134/O-176", "`cut`/`swap` 边界与符号：P1 讲语义，P3 讲溢出", "O-041+O-134 一起改"),
    ("O-003 ↔ O-225", "`allot` 重分配：P1 讲所有权，P4 讲分配策略", "O-225 实施，O-003 只留接口"),
    ("O-012/O-016 ↔ O-152/O-153", "`ap_fs` 流状态：P1 讲状态检查，P3 讲并发与恢复", "O-012 先修，O-152 再谈线程安全"),
]


def export_index(items: list, out_path: Path) -> None:
    parts = {
        "opt-01-io-core.md": ("P1 数据通路与 I/O 核心", "01-io-core.md", "O-001–O-060"),
        "opt-02-metadata-path.md": ("P2 元数据 / 目录 / 路径", "02-metadata-path.md", "O-061–O-120"),
        "opt-03-reliability-safety.md": ("P3 可靠性 / 一致性 / 安全", "03-reliability-safety.md", "O-121–O-180"),
        "opt-04-performance-algo.md": ("P4 性能 / 算法 / 内存 / 测试", "04-performance-algo.md", "O-181–O-240"),
        "opt-05-architecture-cli.md": ("P5 架构 / CLI / API / 工程化", "05-architecture-cli.md", "O-241–O-300"),
    }
    lines = ["# 300 条优化总索引", "",
             "由 `ai/file-class/tools/kb_check.py index` 生成。编号即契约：`O-001`–`O-300` 全局唯一、不可重排。", "",
             "| 分区 | 编号 | 条目 | 文件 |", "| --- | --- | --- | --- |"]
    for filename, (title, target, span) in parts.items():
        count = sum(1 for item in items if item.source == filename)
        lines.append(f"| {title} | {span} | {count} | [{target}]({target}) |")
    lines.extend(["", "## P0 清单（先做这些）", ""])
    for item in items:
        if item.priority == "P0":
            target = item.fields.get("目标", "").splitlines()[0]
            lines.append(f"- **{item.oid}** {item.title} — {target}")
    lines.extend(["", "## 跨区关联（同一根因的两种视角，实施时只做一次）", "",
                  "| 关联条目 | 关系 | 建议实施归属 |", "| --- | --- | --- |"])
    for relation, description, owner in CROSS_PART_NOTES:
        lines.append(f"| {relation} | {description} | {owner} |")
    lines.extend(["", "## 全部条目", ""])
    for filename, (title, target, span) in parts.items():
        lines.extend([f"### {title}（{span}）", "", f"> 文件：[{target}]({target})", ""])
        for item in items:
            if item.source == filename:
                lines.append(f"- **{item.oid}** {item.title} · {item.priority}")
        lines.append("")
    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"index: {out_path} ({len(items)} items)")


ACTION_ROW_RE = re.compile(
    r"FileAtcionClass::(?P<class>\w+)\s*,\s*\(ACTION_T\)FileAtcion::(?P<action>\w+)\s*,\s*"
    r"EatcionRelation::(?P<relation>\w+)\s*,\s*nullptr\s*,\s*\(char\s*\*\)\s*\"(?P<name>[^\"]+)\""
)
HELP_DEF_RE = re.compile(r"#define\s+(?P<macro>\w+)\s+\"(?P<text>[^\"]*)\"")
HELP_USE_RE = re.compile(r"\(char\s*\*\)\s*(?P<macro>FILE_\w+_HELP)")


def export_actions(source: Path, out_path: Path) -> None:
    text = source.read_text(encoding="utf-8")
    # HELP_* macros live in the sibling header (AT-14 forbids them inside .i);
    # fall back to the table itself for older layouts.
    header = source.with_suffix(".h")
    help_text = header.read_text(encoding="utf-8") if header.exists() else text
    helps = {match.group("macro"): match.group("text") for match in HELP_DEF_RE.finditer(help_text)}
    entries = []
    for line in text.splitlines():
        row = ACTION_ROW_RE.search(line)
        if not row:
            continue
        help_macro = None
        use = HELP_USE_RE.search(line)
        if use:
            help_macro = use.group("macro")
        entries.append({
            "name": row.group("name"),
            "action": row.group("action"),
            "action_class": row.group("class"),
            "relation": row.group("relation"),
            "help_macro": help_macro,
            "help": helps.get(help_macro) if help_macro else None,
            "line": None,
        })
    # 补行号
    lines = text.splitlines()
    for entry in entries:
        needle = f'"{entry["name"]}"'
        for index, line in enumerate(lines, 1):
            if needle in line and "FileAtcionClass::" in line:
                entry["line"] = index
                break
    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_text(json.dumps({
        "source": source.as_posix(),
        "count": len(entries),
        "actions": entries,
    }, ensure_ascii=False, indent=2) + "\n", encoding="utf-8", newline="\r\n")
    print(f"actions: {out_path} ({len(entries)} rows)")


def parse_literature(path: Path) -> list:
    if not path.exists():
        return []
    text = path.read_text(encoding="utf-8", errors="replace")
    pattern = re.compile(r"^#+\s*(S\d{2})\b.*$", re.MULTILINE)
    entries = []
    for match in pattern.finditer(text):
        title = match.group(0).lstrip("# ").strip()
        entries.append({"id": match.group(1), "title": title})
    return entries


def main(argv: list) -> int:
    parser = argparse.ArgumentParser(description="file-class 知识库校验/导出工具")
    parser.add_argument("command", choices=["check", "export", "index", "actions", "all"])
    parser.add_argument("--drafts", default="ai/file-class/drafts")
    parser.add_argument("--literature", default="ai/file-class/drafts/06-filesystem-literature.md")
    parser.add_argument("--actions-source", default="src/file/file_action.i")
    parser.add_argument("--out", default="doc/file/file-class/data")
    args = parser.parse_args(argv)

    drafts = Path(args.drafts)
    literature = Path(args.literature)
    out_dir = Path(args.out)
    errors, warnings, items = check(drafts, literature)

    print(f"parsed: {len(items)} items from {drafts}")
    if args.command in ("check", "all"):
        for warning in warnings:
            print(f"WARN  {warning}")
        for error in errors:
            print(f"ERROR {error}")
        print(f"summary: errors={len(errors)} warnings={len(warnings)}")
        if args.command == "check":
            return 1 if errors else 0
    if args.command in ("export", "all"):
        export(items, out_dir)
    if args.command in ("index", "all"):
        export_index(items, Path("doc/file/file-class/07-optimizations/README.md"))
    if args.command in ("actions", "all"):
        export_actions(Path(args.actions_source), out_dir / "actions.json")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
