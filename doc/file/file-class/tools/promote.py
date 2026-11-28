#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""把 ai/file-class/drafts 的定稿内容提升到 doc/file/file-class（最终交付区）。

规则
----
* 只做"复制 + 加抬头"，不修改草稿本身；草稿保留在 ai/ 作为过程产物。
* 抬头统一声明来源、定稿日期、配套数据与机器可读版本位置。
* 已存在的目标文件会被覆盖（可重复执行）。
"""
from __future__ import annotations

import sys
from pathlib import Path

if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")

ROOT = Path(__file__).resolve().parents[3]  # ai/file-class/tools -> 仓库根
DRAFTS = ROOT / "ai" / "file-class" / "drafts"
DOCS = ROOT / "doc" / "file" / "file-class"

MAPPING = {
    "01-five-layer-framework.md": "01-five-layer-framework.md",
    "02-cfile-api-reference.md": "02-cfile-api-reference.md",
    "03-cli-mechanics.md": "03-cli-mechanics.md",
    "04-code-style.md": "04-code-style.md",
    "05-walkthrough-and-defects.md": "05-walkthrough-and-defects.md",
    "06-filesystem-literature.md": "06-filesystem-literature.md",
    "opt-01-io-core.md": "07-optimizations/01-io-core.md",
    "opt-02-metadata-path.md": "07-optimizations/02-metadata-path.md",
    "opt-03-reliability-safety.md": "07-optimizations/03-reliability-safety.md",
    "opt-04-performance-algo.md": "07-optimizations/04-performance-algo.md",
    "opt-05-architecture-cli.md": "07-optimizations/05-architecture-cli.md",
}

HEADER = (
    "\n<!-- 定稿文件。过程稿与自检记录见 ai/file-class/；机器可读版见 ../data/。 -->\n"
    "> **定稿说明**：本文由 `ai/file-class/drafts/{source}` 定稿提升，"
    "原始草稿、子任务自检记录与写作契约保留在 `ai/file-class/`（AI 工作区）。"
    "同目录 `data/optimizations.csv` / `data/optimizations.json` 是 300 条优化的机器可读版本。\n"
)


def insert_header(body: str, source: str) -> str:
    """把定稿说明插到第一个一级标题之后（保持 H1 在最前）。"""
    lines = body.splitlines(keepends=True)
    for index, line in enumerate(lines):
        if line.startswith("# "):
            head = "".join(lines[: index + 1])
            tail = "".join(lines[index + 1 :])
            return head + HEADER.format(source=source) + tail
    return HEADER.format(source=source) + body


def promote() -> int:
    copied = 0
    for source, target in MAPPING.items():
        source_path = DRAFTS / source
        if not source_path.exists():
            print(f"skip (missing): {source}")
            continue
        target_path = DOCS / target
        target_path.parent.mkdir(parents=True, exist_ok=True)
        body = source_path.read_text(encoding="utf-8")
        target_path.write_text(insert_header(body, source), encoding="utf-8")
        print(f"promote: {source} -> {target} ({len(body.splitlines())} lines)")
        copied += 1
    return copied


if __name__ == "__main__":
    count = promote()
    print(f"done: {count} files")
