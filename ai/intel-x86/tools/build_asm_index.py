#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Build indexes for the Chinese x86 assembly book (doc/codeOfAssembly).

Outputs (doc/intel/x86-kb/data/):
  asm_chapters.csv   chapter no, title, pdf start, pdf end, printed pages seen
  asm_sections.csv   section no, title, pdf page, chapter
  asm_code_files.csv sample source files under booktool/, chapter, size, lines
  asm_manifest.json  counts
Work file input: ai/intel-x86/work/asm-book/pages.jsonl
"""
import csv
import json
import os
import re

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ROOT = os.path.dirname(os.path.dirname(HERE))
BOOK = os.path.join(ROOT, "doc", "codeOfAssembly")
DATA = os.path.join(ROOT, "doc", "intel", "x86-kb", "data")
PAGES = os.path.join(HERE, "work", "asm-book", "pages.jsonl")

TOC = [
    (1, "十六进制计数法", "3"), (2, "处理器、内存和指令", "8"), (3, "汇编语言和汇编软件", "22"),
    (4, "虚拟机的安装和使用", "31"), (5, "编写主引导扇区代码", "49"), (6, "相同的功能，不同的代码", "72"),
    (7, "比高斯更快的计算", "89"), (8, "硬盘和显卡的访问与控制", "102"), (9, "中断和动态时钟显示", "137"),
    (10, "32 位 Intel 微处理器编程架构", "159"), (11, "进入保护模式", "175"), (12, "存储器的保护", "193"),
    (13, "程序的动态加载和执行", "205"), (14, "任务和特权级保护", "229"), (15, "任务切换", "?"),
    (16, "分页机制", "?"), (17, "用户程序与操作系统", "?"),
]
RE_SEC = re.compile(r"^(\d{1,2}\.\d{1,2}(?:\.\d{1,2})?)\s+(.+)$")
RE_CH = re.compile(r"^第\s*(\d{1,2})\s*章\s*(.+)?$")


def main():
    os.makedirs(DATA, exist_ok=True)
    rows = [json.loads(line) for line in open(PAGES, encoding="utf-8")]
    # TOC pages contain dot leaders; skip them for section detection
    toc_pages = set()
    for r in rows:
        if r["text"].count("····") >= 2 or "目    录" in r["text"]:
            toc_pages.add(r["pdf_page"])
    sections = []
    for r in rows:
        if r["pdf_page"] in toc_pages:
            continue
        lines = [ln.strip() for ln in r["text"].splitlines() if ln.strip()]
        for ln in lines:
            m = RE_SEC.match(ln)
            if not m or "·" in ln:
                continue
            no, title = m.group(1), m.group(2)
            if int(no.split(".")[0]) > 17:
                continue
            title = re.sub(r"[\s·]+$", "", title)[:120]
            sections.append({"chapter": int(no.split(".")[0]), "no": no, "title": title,
                             "pdf_page": r["pdf_page"]})
    # dedupe sections by (chapter,no), keep first page
    seen = set()
    secs = []
    for s in sections:
        key = (s["chapter"], s["no"])
        if key in seen:
            continue
        seen.add(key)
        secs.append(s)
    secs.sort(key=lambda x: (x["chapter"], [int(p) for p in x["no"].split(".")]))
    chapters = []
    for ch, title, printed in TOC:
        chs = [s for s in secs if s["chapter"] == ch]
        chapters.append({"chapter": ch, "title": title,
                         "pdf_start": chs[0]["pdf_page"] if chs else "",
                         "pdf_end": chs[-1]["pdf_page"] if chs else "",
                         "pages": len(set(s["pdf_page"] for s in chs)),
                         "printed_first": "", "printed_last": ""})
    with open(os.path.join(DATA, "asm_chapters.csv"), "w", newline="", encoding="utf-8") as f:
        w = csv.DictWriter(f, fieldnames=["chapter", "title", "pdf_start", "pdf_end", "pages",
                                          "printed_first", "printed_last"])
        w.writeheader()
        w.writerows(chapters)
    with open(os.path.join(DATA, "asm_sections.csv"), "w", newline="", encoding="utf-8") as f:
        w = csv.DictWriter(f, fieldnames=["chapter", "no", "title", "pdf_page"])
        w.writeheader()
        w.writerows(secs)
    # sample code inventory
    codes = []
    for dirpath, dirnames, filenames in os.walk(os.path.join(BOOK, "booktool")):
        rel = os.path.relpath(dirpath, os.path.join(BOOK, "booktool"))
        m = re.match(r"c(\d{2})", rel)
        chapter = int(m.group(1)) if m else ""
        for fn in filenames:
            if fn.endswith((".asm",)):
                p = os.path.join(dirpath, fn)
                try:
                    text = open(p, encoding="utf-8", errors="replace").read()
                except Exception:
                    text = ""
                codes.append({"file": os.path.relpath(p, BOOK).replace("\\", "/"),
                              "chapter": chapter, "size": os.path.getsize(p),
                              "lines": len(text.splitlines()),
                              "has_bits16": "bits 16" in text.lower(),
                              "has_bits32": "bits 32" in text.lower(),
                              "has_org": "org " in text.lower(),
                              "has_include": "%include" in text.lower() or "include" in text.lower().split("\n")[0] if text else False})
    codes.sort(key=lambda x: (str(x["chapter"]), x["file"]))
    with open(os.path.join(DATA, "asm_code_files.csv"), "w", newline="", encoding="utf-8") as f:
        w = csv.DictWriter(f, fieldnames=["file", "chapter", "size", "lines", "has_bits16", "has_bits32", "has_org", "has_include"])
        w.writeheader()
        w.writerows(codes)
    manifest = {"book": "x86汇编语言：从实模式到保护模式（李忠/王晓波/余洁，2012）",
                "pdf_pages": len(rows), "chapters_detected": len(chapters),
                "sections": len(secs), "asm_files": len(codes),
                "note": "本 PDF 为选摘/节略版：ch1-13 正文，第 14-17 章标注'内容从略'；书后源码 c05-c17 仍在 booktool 下。"}
    json.dump(manifest, open(os.path.join(DATA, "asm_manifest.json"), "w", encoding="utf-8"),
              ensure_ascii=False, indent=1)
    print(json.dumps(manifest, ensure_ascii=False))


if __name__ == "__main__":
    main()
