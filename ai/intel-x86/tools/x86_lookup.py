#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Look up an Intel SDM item in the generated indexes.

Usage:
  python x86_lookup.py MOV              # mnemonic -> instruction page block
  python x86_lookup.py 4.5              # section -> page
  python x86_lookup.py --table 4-1      # table -> page
  python x86_lookup.py --msr IA32_EFER  # MSR -> page
  python x86_lookup.py MOV --text       # also dump the instruction pages

Data files live in doc/intel/x86-kb/data/.
"""
import argparse
import csv
import json
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ROOT = os.path.dirname(os.path.dirname(HERE))
DATA = os.path.join(ROOT, "doc", "intel", "x86-kb", "data")
SHOW = os.path.join(HERE, "tools", "show_pages.py")


def read_csv(name):
    with open(os.path.join(DATA, name), encoding="utf-8") as f:
        return list(csv.DictReader(f))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("query")
    ap.add_argument("--table", action="store_true", help="query tables by number")
    ap.add_argument("--figure", action="store_true", help="query figures by number")
    ap.add_argument("--msr", action="store_true", help="query MSR by name prefix")
    ap.add_argument("--section", action="store_true", help="query sections by number/title")
    ap.add_argument("--text", action="store_true", help="dump the matched pages")
    ap.add_argument("--limit", type=int, default=20)
    args = ap.parse_args()
    q = args.query.upper()
    hits = []

    if args.msr:
        for r in read_csv("msrs.csv"):
            if q in r["name"].upper() or q == r["address_hex"].upper():
                hits.append(r)
    elif args.table or args.figure:
        for r in read_csv("tables.csv" if args.table else "figures.csv"):
            if q == r["number"].upper():
                hits.append(r)
    elif args.section:
        secs = json.load(open(os.path.join(DATA, "sections.json"), encoding="utf-8"))
        hits = [r for r in secs if q == r["no"].upper()]
        if not hits:
            hits = [r for r in secs if q in r["title"].upper()]
    else:
        for r in read_csv("mnemonics.csv"):
            if r["mnemonic"].upper() == q:
                hits.append(r)
        if not hits:
            for r in read_csv("mnemonics.csv"):
                if q in r["mnemonic"].upper():
                    hits.append(r)
        if hits:
            instr = read_csv("instructions.csv")
            for r in hits:
                for i in instr:
                    if i["primary"] == r["primary"] and i["pdf_start"] == r["pdf_start"]:
                        r["description"] = i["description"]
                        r["vol"] = i["vol"]
                        break

    if not hits:
        sys.stdout.buffer.write(("not found: %s\n" % args.query).encode("utf-8"))
        return 1
    page = None
    lines = []
    for r in hits[: args.limit]:
        if "pdf_start" in r:
            page = int(r["pdf_start"])
            lines.append("%-28s pages %s-%s  vol %s printed %s  %s" % (
                r.get("mnemonic") or r.get("primary") or r.get("name") or r.get("number") or r.get("no"),
                r["pdf_start"], r.get("pdf_end", r["pdf_start"]), r.get("vol", ""),
                r.get("printed_start", ""), r.get("description", "")))
        elif "pdf_page" in r:
            page = int(r["pdf_page"])
            lines.append("%-28s page %s  vol %s printed %s  %s" % (
                r.get("number") or r.get("name") or r.get("no"), r["pdf_page"],
                r.get("vol", ""), r.get("printed", ""),
                (r.get("caption") or r.get("title") or "")[:120]))
    sys.stdout.buffer.write(("\n".join(lines) + "\n").encode("utf-8", "replace"))
    if args.text and page:
        subprocess.call([sys.executable, SHOW, str(page), str(page + 3)])
    return 0


if __name__ == "__main__":
    sys.exit(main())
