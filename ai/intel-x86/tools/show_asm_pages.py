#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Print pages of the Chinese x86 assembly book (extracted JSONL).

Usage:
  python show_asm_pages.py 62 70
  python show_asm_pages.py 199 205 --filter "GDT|CR0|PE"
Pages are PDF pages of doc/codeOfAssembly/x86汇编语言-从实模式到保护模式.pdf.
"""
import argparse
import json
import re
import sys

PAGES = None


def default_pages():
    import os
    here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    return os.path.join(here, "work", "asm-book", "pages.jsonl")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("start", type=int)
    ap.add_argument("end", nargs="?", type=int)
    ap.add_argument("--filter", default="")
    ap.add_argument("--max-chars", type=int, default=14000)
    ap.add_argument("--pages-file", default=None)
    args = ap.parse_args()
    end = args.end or args.start
    rx = re.compile(args.filter, re.I) if args.filter else None
    out = []
    with open(args.pages_file or default_pages(), encoding="utf-8") as f:
        for line in f:
            r = json.loads(line)
            if r["pdf_page"] < args.start or r["pdf_page"] > end:
                continue
            lines = r["text"].splitlines()
            if rx:
                lines = [ln for ln in lines if rx.search(ln)]
            body = "\n".join(lines)
            if len(body) > args.max_chars:
                body = body[: args.max_chars] + "\n...[truncated]"
            out.append("===== asm-book pdf_page %d (printed=%s, %s)" % (
                r["pdf_page"], r["printed"], r["chapter"]))
            out.append(body)
    sys.stdout.buffer.write("\n".join(out).encode("utf-8", "replace") + b"\n")


if __name__ == "__main__":
    main()
