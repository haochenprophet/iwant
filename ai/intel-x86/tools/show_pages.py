#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Print extracted SDM pages by PDF page number.

Usage:
  python show_pages.py 620 625
  python show_pages.py 3101 3156 --max-chars 6000
  python show_pages.py 525 596 --filter "REX|VEX|EVEX"

Pages are 1-based PDF page numbers (same as the viewer page box).
"""
import argparse
import json
import re
import sys

PAGES = r"E:\github\iwant\ai\intel-x86\work\pages.jsonl"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("start", type=int)
    ap.add_argument("end", nargs="?", type=int)
    ap.add_argument("--filter", default="")
    ap.add_argument("--max-chars", type=int, default=12000)
    ap.add_argument("--pages-file", default=PAGES)
    args = ap.parse_args()
    end = args.end or args.start
    rx = re.compile(args.filter, re.I) if args.filter else None
    out = []
    with open(args.pages_file, encoding="utf-8") as f:
        for line in f:
            r = json.loads(line)
            if r["pdf_page"] < args.start or r["pdf_page"] > end:
                continue
            head = "===== pdf_page %d  vol=%s  printed=%s" % (r["pdf_page"], r["vol"], r["printed"])
            lines = r["text"].splitlines()
            if rx:
                lines = [ln for ln in lines if rx.search(ln)]
            body = "\n".join(lines)
            if len(body) > args.max_chars:
                body = body[:args.max_chars] + "\n...[truncated]"
            out.append(head + "\n" + body)
    text = "\n".join(out)
    sys.stdout.buffer.write(text.encode("utf-8", "replace"))
    sys.stdout.buffer.write(b"\n")


if __name__ == "__main__":
    main()
