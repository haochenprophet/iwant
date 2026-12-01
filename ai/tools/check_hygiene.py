#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""check_hygiene.py - repository hygiene gate used by agents and CI.

The rules come from ai/kb/34-repo-maintenance.md.  The checker is deliberately
read-only: it never deletes, stages or rewrites anything, it only reports.

Checks (H01..H08):
  H01  no file mixes CRLF and LF line endings (src/, ai/, docs)
  H02  no trailing whitespace in files that are new or modified in the worktree
  H03  no untracked file under src/ (source must be tracked or removed)
  H04  no editor/test leftovers (*.TMP, *~, *.orig, *.rej, root *_g_code.*, .code/)
  H05  .gitattributes exists and pins EOL handling (`* -text`)
  H06  repository sets core.whitespace=cr-at-eol (so CRLF is not "trailing space")
  H07  no untracked file over 5 MiB outside the ignored artifact directories
  H08  no staged file when the working tree is expected clean (informational)

Usage (repository root):
    python ai/tools/check_hygiene.py            # all checks
    python ai/tools/check_hygiene.py --strict   # warnings become errors
Exit code: 0 clean, 1 errors (or warnings with --strict), 2 usage.
"""
from __future__ import annotations

import re
import subprocess
import sys
from pathlib import Path

if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")

ROOT = Path(__file__).resolve().parents[2]

TEXT_EXT = {
    ".cpp", ".h", ".i", ".inc", ".ps1", ".py", ".md", ".txt", ".csv", ".json",
    ".yml", ".yaml", ".bat", ".sh", ".sql", ".c", ".cc", ".hpp",
}
SKIP_PARTS = {
    ".git", "deps", "artifacts", "node_modules", "__pycache__", "gen_table",
    "obj", "linux-obj", "real-obj", "baseline", "x64", "Debug", "Release",
}
JUNK_NAMES = re.compile(r"(\.TMP$|~$|\.orig$|\.rej$|\.bak$)")
ROOT_JUNK_EXTRA = re.compile(r"(^b\.txt$|^diff\.ps1$|^p140_.*\.ps1$)")
ROOT_JUNK = re.compile(r"g_code\.")
MAX_SCAN_BYTES = 4 * 1024 * 1024
MAX_UNTRACKED_BYTES = 5 * 1024 * 1024


def git(*args: str) -> str:
    return subprocess.run(
        ["git", *args], cwd=ROOT, capture_output=True, text=True,
        encoding="utf-8", errors="replace").stdout


def iter_text_files() -> list:
    files = []
    for base in ("src", "ai", "doc"):
        root = ROOT / base
        if not root.exists():
            continue
        for p in root.rglob("*"):
            if not p.is_file() or p.suffix.lower() not in TEXT_EXT:
                continue
            parts = {x.lower() for x in p.relative_to(ROOT).parts}
            if parts & SKIP_PARTS:
                continue
            try:
                if p.stat().st_size > MAX_SCAN_BYTES:
                    continue
            except OSError:
                continue
            files.append(p)
    return files


def changed_files() -> set:
    """Files that are new or modified in the worktree (index + working tree)."""
    out = set()
    for line in git("status", "--porcelain=v1", "-uall").splitlines():
        if len(line) < 4:
            continue
        code, path = line[:2], line[3:]
        if "D" in code:
            continue
        out.add(path)
    return out


def check_eol(files: list, errors: list) -> None:
    for p in files:
        try:
            b = p.read_bytes()
        except OSError:
            continue
        crlf = b.count(b"\r\n")
        lf = b.count(b"\n") - crlf
        if crlf and lf:
            errors.append(f"H01 {p.relative_to(ROOT).as_posix()}: mixed EOL ({crlf} CRLF / {lf} LF)")


def check_trailing_ws(files: list, errors: list) -> None:
    """Only lines added by this worktree, plus every line of an untracked file."""
    pattern = re.compile(r"^(.+?):(\d+): (trailing whitespace|space before tab)\.$")
    for args in (("diff", "--check"), ("diff", "--cached", "--check")):
        for line in git(*args).splitlines():
            m = pattern.match(line)
            if not m:
                continue
            rel, ln = m.group(1), int(m.group(2))
            p = ROOT / rel
            try:
                content = p.read_bytes().split(b"\n")[ln - 1]
            except (OSError, IndexError):
                continue
            if content.rstrip(b"\r").endswith((b" ", b"\t")):
                errors.append(f"H02 {rel}:{ln}: trailing whitespace")
    for line in git("status", "--porcelain=v1", "-uall").splitlines():
        if not line.startswith("??"):
            continue
        rel = line[3:]
        p = ROOT / rel
        if p.suffix.lower() not in TEXT_EXT or not p.is_file():
            continue
        try:
            for i, raw in enumerate(p.read_bytes().split(b"\n"), 1):
                core = raw.rstrip(b"\r")
                if core.endswith((b" ", b"\t")):
                    errors.append(f"H02 {rel}:{i}: trailing whitespace")
        except OSError:
            continue


def check_untracked_src(errors: list) -> None:
    for line in git("status", "--porcelain=v1", "-uall", "--", "src").splitlines():
        if line.startswith("??"):
            errors.append(f"H03 {line[3:]}: untracked source file")


def check_junk(errors: list) -> None:
    for p in ROOT.iterdir():
        if p.name == ".code" and p.is_dir():
            errors.append("H04 .code/: test VCS repository left in the repository root")
        if p.is_file() and (JUNK_NAMES.search(p.name) or ROOT_JUNK.search(p.name) or ROOT_JUNK_EXTRA.search(p.name)):
            errors.append(f"H04 {p.name}: leftover file in the repository root")
    for base in ("ai", "doc"):
        root = ROOT / base
        if not root.exists():
            continue
        for p in root.rglob("*"):
            if p.is_file() and JUNK_NAMES.search(p.name):
                errors.append(f"H04 {p.relative_to(ROOT).as_posix()}: leftover file")


def check_gitattributes(warnings: list) -> None:
    p = ROOT / ".gitattributes"
    if not p.is_file():
        warnings.append("H05 .gitattributes is missing (`* -text` pins line endings)")
        return
    text = p.read_text(encoding="utf-8", errors="replace")
    if not re.search(r"(?m)^\*\s+-text\s*$", text):
        warnings.append("H05 .gitattributes does not contain `* -text`")


def check_whitespace_config(warnings: list) -> None:
    value = git("config", "--get", "core.whitespace").strip()
    if "cr-at-eol" not in value:
        warnings.append("H06 core.whitespace is not cr-at-eol (CRLF shows up as trailing space)")


def check_big_untracked(warnings: list) -> None:
    for line in git("status", "--porcelain=v1", "-uall").splitlines():
        if not line.startswith("??"):
            continue
        rel = line[3:]
        p = ROOT / rel
        try:
            size = p.stat().st_size
        except OSError:
            continue
        if size > MAX_UNTRACKED_BYTES and not any(
                part in {"artifacts", "deps", "obj", "linux-obj", "real-obj", "gen_table"}
                for part in p.parts):
            warnings.append(f"H07 {rel}: untracked {size // (1024 * 1024)} MiB file (LFS or ignore?)")


def check_staged(warnings: list) -> None:
    staged = [l for l in git("diff", "--cached", "--name-only").splitlines() if l.strip()]
    if staged:
        warnings.append(f"H08 {len(staged)} file(s) staged: {', '.join(staged[:3])}")


def main(argv: list) -> int:
    strict = "--strict" in argv
    errors: list = []
    warnings: list = []
    files = iter_text_files()

    check_eol(files, errors)
    check_trailing_ws(files, errors)
    check_untracked_src(errors)
    check_junk(errors)
    check_gitattributes(warnings)
    check_whitespace_config(warnings)
    check_big_untracked(warnings)
    check_staged(warnings)

    for line in errors:
        print(f"ERROR {line}")
    for line in warnings:
        print(f"WARN  {line}")
    print(f"hygiene: scanned={len(files)} errors={len(errors)} warnings={len(warnings)}")
    if errors or (strict and warnings):
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
