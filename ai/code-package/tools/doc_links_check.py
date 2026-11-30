#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""doc_links_check.py - verify relative markdown links in code-package docs."""
from __future__ import annotations

import re
import sys
from pathlib import Path

if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")

ROOT = Path(__file__).resolve().parents[3]
FILES: list[Path] = []

DOC_DIR = ROOT / "doc" / "code-database"
if DOC_DIR.is_dir():
    FILES.extend(sorted(DOC_DIR.glob("*.md")))
for extra in (
    ROOT / "ai" / "kb" / "25-code-database-kb.md",
    ROOT / "ai" / "skills" / "iwant-code-database" / "SKILL.md",
    ROOT / "AGENTS.md",
):
    if extra.is_file():
        FILES.append(extra)

LINK_RE = re.compile(r"\[([^\]]*)\]\(([^)]+)\)")
SKIP_PREFIX = ("http://", "https://", "mailto:", "#")


def check_file(path: Path) -> list[str]:
    broken: list[str] = []
    text = path.read_text(encoding="utf-8-sig", errors="replace")
    for match in LINK_RE.finditer(text):
        target = match.group(2).strip()
        if not target or target.startswith(SKIP_PREFIX):
            continue
        target = target.split("#", 1)[0].strip()
        if not target or target.startswith("{"):
            continue
        resolved = (path.parent / target).resolve()
        if not resolved.exists():
            broken.append(f"{path.relative_to(ROOT)} -> {target}")
    return broken


def main() -> int:
    total_links = 0
    broken: list[str] = []
    for path in FILES:
        text = path.read_text(encoding="utf-8-sig", errors="replace")
        total_links += len(LINK_RE.findall(text))
        broken.extend(check_file(path))
    if broken:
        for item in broken:
            print(f"doc_link_broken: {item}")
        print(f"doc_links=fail files={len(FILES)} links={total_links} broken={len(broken)}")
        return 1
    print(f"doc_links=ok files={len(FILES)} links={total_links}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
