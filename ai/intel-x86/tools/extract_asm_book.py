#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Extract the Chinese x86 assembly book (doc/codeOfAssembly) to JSONL.

Book: 《x86汇编语言：从实模式到保护模式》李忠/王晓波/余洁，2012。
PDF: doc/codeOfAssembly/x86汇编语言-从实模式到保护模式.pdf (257 pages).

Output schema per page:
  {"pdf_page": 12, "printed": 8, "chapter": "第 1 章", "text": "..."}
Run:
  python extract_asm_book.py
"""
import json
import os
import re
import sys

from pypdf import PdfReader

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ROOT = os.path.dirname(os.path.dirname(HERE))
PDF = os.path.join(ROOT, "doc", "codeOfAssembly", "x86汇编语言-从实模式到保护模式.pdf")
OUT = os.path.join(HERE, "work", "asm-book", "pages.jsonl")

RE_PRINT = re.compile(r"(?:^|\s)(\d{1,4})\s*$")
RE_CHAPTER = re.compile(r"第\s*([0-9]{1,2})\s*章")
RE_CHAPTER_EN = re.compile(r"第\s*([0-9]{1,2})\s*部分")


def main():
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    reader = PdfReader(PDF)
    total = len(reader.pages)
    chapter = ""
    with open(OUT, "w", encoding="utf-8") as fo:
        for i in range(total):
            try:
                text = reader.pages[i].extract_text() or ""
            except Exception as exc:
                text = ""
                sys.stderr.write("page %d failed: %r\n" % (i + 1, exc))
            lines = [ln.strip() for ln in text.splitlines() if ln.strip()]
            printed = None
            if lines:
                m = RE_PRINT.search(lines[0])
                if m:
                    printed = int(m.group(1))
            # chapter tracking: first line may be "第 N 章 ..."
            for ln in lines[:3]:
                m = RE_CHAPTER.search(ln)
                if m:
                    chapter = "第 %s 章" % m.group(1)
                    break
            fo.write(json.dumps({"pdf_page": i + 1, "printed": printed, "chapter": chapter,
                                 "text": text}, ensure_ascii=False) + "\n")
            if (i + 1) % 50 == 0:
                print("done", i + 1, "/", total, flush=True)
    print("ALL DONE", total, OUT)


if __name__ == "__main__":
    main()
