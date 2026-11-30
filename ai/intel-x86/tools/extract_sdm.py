#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Extract the Intel SDM combined PDF (325462-080US, June 2023) to JSONL.

Output schema (one JSON object per line):
  {"pdf_page": 123, "vol": "2B", "printed": "4-280", "text": "..."}

Usage:
  python extract_sdm.py [--pdf PATH] [--out PATH] [--start N] [--end N]

The extraction is page-by-page and flushed every 200 pages so a long run can be
monitored. `vol`/`printed` are recovered from the running header/footer, e.g.
  "2-4 Vol. 1"            -> vol=1,  printed=2-4
  "4-280 Vol. 2B"         -> vol=2B, printed=4-280
  "Vol. 3A 4-12"          -> vol=3A, printed=4-12
"""
import argparse
import json
import os
import re
import sys
import time

from pypdf import PdfReader

DEFAULT_PDF = r"E:\github\iwant\doc\intel\intel-x86-software-manual-325462-sdm-vol-1-2abcd-3abcd-4.pdf"
DEFAULT_OUT = r"E:\github\iwant\ai\intel-x86\work\pages.jsonl"

RE_A = re.compile(r"(?P<chap>\d+)-(?P<num>\d+)\s+Vol\.\s+(?P<vol>\d+[A-D]?)")
RE_B = re.compile(r"Vol\.\s+(?P<vol>\d+[A-D]?)\s+(?P<chap>\d+)-(?P<num>\d+)")


def detect_page_label(text):
    head = "\n".join(text.splitlines()[:6])
    tail = "\n".join(text.splitlines()[-2:])
    for blob in (head, tail):
        m = RE_A.search(blob) or RE_B.search(blob)
        if m:
            return m.group("vol"), "%s-%s" % (m.group("chap"), m.group("num"))
    return "", ""


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--pdf", default=DEFAULT_PDF)
    ap.add_argument("--out", default=DEFAULT_OUT)
    ap.add_argument("--start", type=int, default=1)
    ap.add_argument("--end", type=int, default=0)
    args = ap.parse_args()

    reader = PdfReader(args.pdf)
    total = len(reader.pages)
    end = args.end or total
    if not (1 <= args.start <= end <= total):
        raise SystemExit("bad page range")
    os.makedirs(os.path.dirname(os.path.abspath(args.out)), exist_ok=True)

    t0 = time.time()
    with open(args.out, "w", encoding="utf-8") as fo:
        for i in range(args.start - 1, end):
            page = reader.pages[i]
            try:
                text = page.extract_text() or ""
            except Exception as exc:  # keep going; record the failure
                text = ""
                sys.stderr.write("page %d extract failed: %r\n" % (i + 1, exc))
            vol, printed = detect_page_label(text)
            rec = {"pdf_page": i + 1, "vol": vol, "printed": printed, "text": text}
            fo.write(json.dumps(rec, ensure_ascii=False) + "\n")
            if (i + 1) % 200 == 0:
                fo.flush()
                sys.stdout.write("done %d/%d  %.1fs\n" % (i + 1, total, time.time() - t0))
                sys.stdout.flush()
    sys.stdout.write("ALL DONE pages=%d out=%s %.1fs\n" % (end - args.start + 1, args.out, time.time() - t0))


if __name__ == "__main__":
    main()
