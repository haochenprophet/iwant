#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Look up the Chinese x86 assembly book index.

Usage:
  python asm_lookup.py 11.2          # section number/title
  python asm_lookup.py --chapter 11  # chapter start/end + sections
  python asm_lookup.py --code c11    # sample code files for a chapter prefix
  python asm_lookup.py --file c13_core.asm

Data: doc/intel/x86-kb/data/asm_sections.csv, asm_chapters.csv, asm_code_files.csv
"""
import argparse
import csv
import os
import sys

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ROOT = os.path.dirname(os.path.dirname(HERE))
DATA = os.path.join(ROOT, "doc", "intel", "x86-kb", "data")


def read(name):
    with open(os.path.join(DATA, name), encoding="utf-8") as f:
        return list(csv.DictReader(f))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("query", nargs="?")
    ap.add_argument("--chapter", type=int)
    ap.add_argument("--code")
    ap.add_argument("--file")
    args = ap.parse_args()
    out = []
    if args.chapter is not None:
        for c in read("asm_chapters.csv"):
            if int(c["chapter"]) == args.chapter:
                out.append("chapter %s: %s  pdf %s-%s  (%s pages)" % (
                    c["chapter"], c["title"], c["pdf_start"] or "-", c["pdf_end"] or "-", c["pages"]))
        for s in read("asm_sections.csv"):
            if int(s["chapter"]) == args.chapter:
                out.append("  %-8s p.%-4s %s" % (s["no"], s["pdf_page"], s["title"]))
    elif args.code:
        for c in read("asm_code_files.csv"):
            if str(c["chapter"]) == str(args.code) or args.code in c["file"]:
                out.append("%-55s ch=%-3s lines=%-4s bits16=%s bits32=%s" % (
                    c["file"], c["chapter"], c["lines"], c["has_bits16"], c["has_bits32"]))
    elif args.file:
        for c in read("asm_code_files.csv"):
            if args.file in c["file"]:
                out.append("%s  ch=%s lines=%s size=%s" % (c["file"], c["chapter"], c["lines"], c["size"]))
    elif args.query:
        q = args.query.upper()
        for s in read("asm_sections.csv"):
            if q == s["no"].upper() or q in s["title"].upper():
                out.append("%-8s p.%-4s %s" % (s["no"], s["pdf_page"], s["title"]))
    else:
        for c in read("asm_chapters.csv"):
            out.append("%2s  %-28s pdf %s-%s" % (c["chapter"], c["title"], c["pdf_start"] or "-", c["pdf_end"] or "-"))
    if not out:
        sys.stdout.buffer.write(b"not found\n")
        return 1
    sys.stdout.buffer.write(("\n".join(out) + "\n").encode("utf-8", "replace"))
    return 0


if __name__ == "__main__":
    sys.exit(main())
