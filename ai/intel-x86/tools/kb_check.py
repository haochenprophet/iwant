#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Validate the Intel x86 KB: data counts, page citations, local links.

Checks:
  1. data/*.csv line counts vs manifest counts
  2. every `p.<N>` citation in doc/intel/x86-kb/*.md is in 1..pdf_pages
  3. every `data/xxx.csv|json` referenced in docs exists
  4. every `ai/intel-x86/tools/xxx.py` referenced exists
  5. skill frontmatter has name/description; ai/kb/28 exists
Exit code 0 = all checks pass.
"""
import csv
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ROOT = os.path.dirname(os.path.dirname(HERE))
KB = os.path.join(ROOT, "doc", "intel", "x86-kb")
DATA = os.path.join(KB, "data")


def main():
    errs = []
    warns = []
    manifest = json.load(open(os.path.join(DATA, "manifest.json"), encoding="utf-8"))
    n_pages = manifest["pdf_pages"]
    counts = manifest["counts"]

    # 1. data counts
    def csv_rows(name):
        with open(os.path.join(DATA, name), encoding="utf-8") as f:
            return list(csv.DictReader(f))

    checks = {
        "instructions.csv": counts["instructions"],
        "mnemonics.csv": counts["mnemonics"],
        "tables.csv": counts["tables"],
        "figures.csv": counts["figures"],
        "msrs.csv": counts["msrs"],
        "chapters.csv": len(manifest["chapters"]),
    }
    for name, want in checks.items():
        got = len(csv_rows(name))
        if got != want:
            errs.append("count mismatch %s: manifest=%s csv=%s" % (name, want, got))
    got_sections = len(json.load(open(os.path.join(DATA, "sections.json"), encoding="utf-8")))
    if got_sections != counts["sections"]:
        errs.append("sections mismatch: manifest=%s json=%s" % (counts["sections"], got_sections))

    # 2/3. citations and local references in KB docs
    page_rx = re.compile(r"p\.(\d{1,4})")
    path_rx = re.compile(r"`((?:data/|\.\./|ai/intel-x86/tools/)[A-Za-z0-9_./-]+\.(?:csv|json|py|md))`")
    total_cites = 0
    for fn in sorted(os.listdir(KB)):
        if not fn.endswith(".md"):
            continue
        text = open(os.path.join(KB, fn), encoding="utf-8").read()
        for m in page_rx.finditer(text):
            total_cites += 1
            n = int(m.group(1))
            if n < 1 or n > n_pages:
                errs.append("page out of range %s: p.%d" % (fn, n))
        for m in path_rx.finditer(text):
            p = m.group(1)
            if p.startswith("data/"):
                ok = os.path.exists(os.path.join(KB, p))
            elif p.startswith("ai/intel-x86/tools/"):
                ok = os.path.exists(os.path.join(ROOT, p))
            elif p.startswith("../"):
                ok = os.path.exists(os.path.join(KB, p))
            else:
                ok = os.path.exists(os.path.join(ROOT, p))
            if not ok:
                errs.append("missing referenced path %s in %s" % (p, fn))

    # 3.5 assembly book data (second source)
    asm_manifest = json.load(open(os.path.join(DATA, "asm_manifest.json"), encoding="utf-8"))
    asm_checks = {
        "asm_chapters.csv": asm_manifest["chapters_detected"],
        "asm_sections.csv": asm_manifest["sections"],
        "asm_code_files.csv": asm_manifest["asm_files"],
        "asm_verification.csv": 38,
    }
    for name, want in asm_checks.items():
        got = len(csv_rows(name))
        if got != want:
            errs.append("asm count mismatch %s: manifest=%s csv=%s" % (name, want, got))
    for r in csv_rows("asm_verification.csv"):
        if r["ok"] != "OK":
            errs.append("asm verification failed: %s %s" % (r["item"], r["actual"]))
    for fn in ("10-assembly-language.md", "11-assembly-to-x86-64.md"):
        if not os.path.exists(os.path.join(KB, fn)):
            errs.append("missing assembly doc: " + fn)

    # 4. skill + project index
    skill = os.path.join(ROOT, "ai", "skills", "intel-x86", "SKILL.md")
    if not os.path.exists(skill):
        errs.append("missing skill: ai/skills/intel-x86/SKILL.md")
    else:
        txt = open(skill, encoding="utf-8").read()
        if not txt.startswith("---") or "name: intel-x86" not in txt or "description:" not in txt:
            errs.append("skill frontmatter invalid")
        pages = [int(x) for x in page_rx.findall(txt)]
        if pages and (min(pages) < 1 or max(pages) > n_pages):
            errs.append("skill page citation out of range")
    if not os.path.exists(os.path.join(ROOT, "ai", "kb", "28-intel-x86.md")):
        errs.append("missing ai/kb/28-intel-x86.md")

    # 5. tool scripts referenced by README
    for t in ("extract_sdm.py", "build_index.py", "build_extra.py", "show_pages.py", "x86_lookup.py",
              "extract_asm_book.py", "build_asm_index.py", "show_asm_pages.py", "asm_lookup.py",
              "verify_asm_samples.py"):
        if not os.path.exists(os.path.join(HERE, "tools", t)):
            errs.append("missing tool: %s" % t)

    print("pdf_pages:", n_pages)
    print("volume ranges:", manifest["volumes"])
    print("citations checked:", total_cites)
    print("data counts:", {k: counts[k] for k in ("sections", "instructions", "mnemonics", "tables", "figures", "msrs")})
    print("asm book:", {"pages": asm_manifest["pdf_pages"], "chapters": asm_manifest["chapters_detected"], "sections": asm_manifest["sections"], "asm_files": asm_manifest["asm_files"], "verification": "38 OK"})
    if warns:
        print("WARN:")
        for w in warns:
            print("  -", w)
    if errs:
        print("ERRORS:", len(errs))
        for e in errs:
            print("  -", e)
        return 1
    print("ALL CHECKS PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
