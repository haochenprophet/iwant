#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Build indexes over the extracted Intel SDM text.

Inputs:
  ai/intel-x86/work/pages.jsonl   (from extract_sdm.py)
  ai/intel-x86/work/outline.json  (PDF outline: depth/title/page)
Outputs (under doc/intel/x86-kb/data/ by default):
  manifest.json      volume + chapter ranges, counts
  page_labels.csv    pdf_page, vol, printed, first_line
  sections.json      all outline entries (section number, title, page, vol, printed)
  chapters.csv       volume, chapter label, title, pdf_start, pdf_end
  instructions.csv   one row per instruction definition block
  mnemonics.csv      mnemonic -> instruction entry
  tables.csv         Table N-M captions
  figures.csv        Figure N-M captions
  msrs.csv           Vol.4 MSR table rows
  stats.json         coverage statistics

Usage: python build_index.py [--pages ...] [--outline ...] [--out DIR]
"""
import argparse
import csv
import json
import os
import re

RE_LABEL_A = re.compile(r"(?P<chap>\d{1,2})-(?P<num>\d+)\s+Vol\.\s+(?P<vol>\d+[A-D]?)")
RE_LABEL_B = re.compile(r"Vol\.\s+(?P<vol>\d+[A-D]?)\s+(?P<chap>\d{1,2}|[A-E])-(?P<num>\d+)")
RE_LABEL_C = re.compile(r"(?P<chap>[A-E])-(?P<num>\d+)\s+Vol\.\s+(?P<vol>\d+[A-D]?)")
RE_SECTION = re.compile(r"^(\d+(?:\.\d+)*|[A-E]\.\d+(?:\.\d+)*|Appendix [A-E])")
RE_INSTR = re.compile(r"^([A-Z][A-Z0-9]*(?:\[[A-Z]+\])?(?:/[A-Z0-9\[\]]+)*)\s*[\u2014\u2013]\s*(\S.*)$")
RE_INSTR_DASH = re.compile(r"^([A-Z][A-Z0-9]*(?:\[[A-Z]+\])?(?:/[A-Z0-9\[\]]+)*)\s+-\s+(\S.*)$")
RE_TABLE = re.compile(r"^(Table|Figure)\s+(\d+-\d+)[.:]?\s*(.*)$")
RE_MSR = re.compile(r"^([0-9A-F]{2,10})H\s+(\d{1,10})\s+([A-Z][A-Z0-9_]+)\s*(.*)$")
RE_CHAPTER = re.compile(r"^(Chapter|Appendix)\s+([0-9A-E]+)\b[.:]?\s*(.*)$", re.I)


def detect_label(text, fallback_vol=""):
    lines = text.splitlines()
    cands = "\n".join([ln for ln in lines[:8] if ln.strip()] + [ln for ln in lines[-3:] if ln.strip()])
    for rx in (RE_LABEL_A, RE_LABEL_B, RE_LABEL_C):
        m = rx.search(cands)
        if m:
            return m.group("vol"), "%s-%s" % (m.group("chap"), m.group("num"))
    if re.search(r"Vol\.\s+\d+[A-D]?$", cands.strip()):
        m = re.search(r"Vol\.\s+(\d+[A-D]?)", cands)
        return (m.group(1) if m else fallback_vol), ""
    return fallback_vol, ""


def first_line(text):
    for ln in text.splitlines():
        if ln.strip():
            return ln.strip()
    return ""


def load_pages(path):
    rows = []
    with open(path, encoding="utf-8") as f:
        for line in f:
            rows.append(json.loads(line))
    return rows


def main():
    here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))  # ai/intel-x86
    root = os.path.dirname(os.path.dirname(here))  # repo root
    ap = argparse.ArgumentParser()
    ap.add_argument("--pages", default=os.path.join(here, "work", "pages.jsonl"))
    ap.add_argument("--outline", default=os.path.join(here, "work", "outline.json"))
    ap.add_argument("--out", default=os.path.join(root, "doc", "intel", "x86-kb", "data"))
    args = ap.parse_args()
    os.makedirs(args.out, exist_ok=True)

    pages = load_pages(args.pages)
    outline = json.load(open(args.outline, encoding="utf-8"))
    n_pages = len(pages)

    # volume ranges follow the PDF outline top-level volume entries
    vol_starts = []
    for e in outline:
        if e["depth"] == 1 and e["title"].startswith("Volume "):
            m = re.match(r"Volume (\d)", e["title"])
            vol_starts.append((m.group(1), e["page"]))
    vol_ranges = {}
    for idx, (v, st) in enumerate(vol_starts):
        en = vol_starts[idx + 1][1] - 1 if idx + 1 < len(vol_starts) else n_pages
        vol_ranges[v] = (st, en)

    def vol_of(page):
        for v, (a, b) in vol_ranges.items():
            if a <= page <= b:
                return v
        return ""

    # ---- page labels ----
    page_rows = []
    fixed = 0
    for r in pages:
        v, p = detect_label(r["text"], r["vol"] or vol_of(r["pdf_page"]))
        if (v, p) != (r["vol"], r["printed"]):
            fixed += 1
        page_rows.append({"pdf_page": r["pdf_page"], "vol": v, "printed": p, "first_line": first_line(r["text"])[:200]})
    with open(os.path.join(args.out, "page_labels.csv"), "w", newline="", encoding="utf-8") as f:
        w = csv.DictWriter(f, fieldnames=["pdf_page", "vol", "printed", "first_line"])
        w.writeheader()
        w.writerows(page_rows)
    by_page = {x["pdf_page"]: x for x in page_rows}

    # ---- chapters from outline depth 2 ----
    chapters = []
    cur_vol = ""
    for e in outline:
        if e["depth"] == 1:
            cur_vol = re.match(r"Volume (\d)", e["title"]).group(1) if e["title"].startswith("Volume ") else ""
            continue
        if e["depth"] == 2 and e["page"]:
            m = RE_CHAPTER.match(e["title"])
            label = ""
            title = e["title"]
            if m:
                label = (m.group(1) + " " + m.group(2)).replace("chapter", "Chapter").replace("appendix", "Appendix")
                title = m.group(3) or e["title"]
            chapters.append({"volume": cur_vol, "label": label or e["title"][:12], "title": title.strip(),
                             "pdf_start": e["page"], "pdf_end": None})
    for i, c in enumerate(chapters):
        c["pdf_end"] = (chapters[i + 1]["pdf_start"] - 1) if i + 1 < len(chapters) else n_pages
    # clamp to volume end
    for c in chapters:
        a, b = vol_ranges[c["volume"]]
        c["pdf_start"] = max(c["pdf_start"], a)
        c["pdf_end"] = min(c["pdf_end"], b)
    with open(os.path.join(args.out, "chapters.csv"), "w", newline="", encoding="utf-8") as f:
        w = csv.DictWriter(f, fieldnames=["volume", "label", "title", "pdf_start", "pdf_end"])
        w.writeheader()
        w.writerows(chapters)

    # ---- sections ----
    sections = []
    for e in outline:
        if e["depth"] < 2 or not e["page"]:
            continue
        title = e["title"].strip()
        m = RE_SECTION.match(title)
        no = m.group(1) if m else ""
        v = vol_of(e["page"])
        sections.append({"no": no, "title": title, "pdf_page": e["page"], "vol": v,
                         "printed": by_page.get(e["page"], {}).get("printed", ""), "depth": e["depth"]})
    json.dump(sections, open(os.path.join(args.out, "sections.json"), "w", encoding="utf-8"),
              ensure_ascii=False, indent=0)

    # ---- instruction index ----
    # Vol.2 A-Z chapters plus VMX instruction reference (3C ch31) and SGX refs (3D ch38)
    instr_chaps = [c for c in chapters
                   if (c["volume"] == "2" and c["label"].startswith("Chapter"))
                   or c["label"] in ("Chapter 31", "Chapter 38")]
    instr_pages = []
    for c in instr_chaps:
        instr_pages.extend(range(c["pdf_start"], c["pdf_end"] + 1))
    instr_pages = sorted(set(instr_pages))
    skip_heads = ("INSTRUCTION SET REFERENCE", "SAFER MODE", "VMX INSTRUCTION REFERENCE",
                  "INTEL® SGX", "CHAPTER", "APPENDIX", "CONTENTS", "VOL.")
    groups = []
    chap_of = {}
    for c in instr_chaps:
        for pg in range(c["pdf_start"], c["pdf_end"] + 1):
            chap_of[pg] = c

    def chap_end(pg):
        c = chap_of.get(pg)
        return c["pdf_end"] if c else pg

    def find_heading(text):
        cand = [ln.strip() for ln in text.splitlines() if ln.strip()][:8]
        for fl in cand:
            if not fl or fl.upper().startswith(skip_heads) or fl.startswith("Vol."):
                continue
            if re.match(r"^[0-9A-E][.-][0-9]", fl):
                continue
            m = RE_INSTR.match(fl) or RE_INSTR_DASH.match(fl)
            if m:
                return m.group(1), m.group(2).strip()
        return None

    for pg in instr_pages:
        text = pages[pg - 1]["text"]
        hit = find_heading(text)
        if not hit:
            continue
        mn, desc = hit
        # discard headings that are actually one-line section titles with no mnemonic shape
        if len(mn) < 2 or mn in ("NOTE", "NOTES"):
            continue
        if groups and groups[-1]["mnemonics"] == mn and groups[-1]["pdf_end"] >= pg - 2:
            groups[-1]["pdf_end"] = pg
            continue
        # a new heading closes the previous instruction block at the previous page,
        # but never past the end of the previous block's own chapter
        if groups:
            prev_end = min(pg - 1, chap_end(groups[-1]["pdf_start"]))
            groups[-1]["pdf_end"] = max(groups[-1]["pdf_end"], prev_end)
        groups.append({"mnemonics": mn, "description": desc, "pdf_start": pg, "pdf_end": pg})
    # close each chapter's last instruction block at the chapter end
    for c in instr_chaps:
        for g in groups:
            if c["pdf_start"] <= g["pdf_start"] <= c["pdf_end"]:
                if g is groups[-1] or groups[groups.index(g) + 1]["pdf_start"] > c["pdf_end"]:
                    g["pdf_end"] = max(g["pdf_end"], c["pdf_end"])
    for g in groups:
        if g["pdf_end"] < g["pdf_start"]:
            g["pdf_end"] = g["pdf_start"]
    for g in groups:
        g["primary"] = g["mnemonics"].split("/")[0]
        p = by_page.get(g["pdf_start"], {})
        g["vol"] = p.get("vol", "2")
        g["printed_start"] = p.get("printed", "")
    with open(os.path.join(args.out, "instructions.csv"), "w", newline="", encoding="utf-8") as f:
        w = csv.DictWriter(f, fieldnames=["mnemonics", "primary", "description", "vol", "printed_start", "pdf_start", "pdf_end"])
        w.writeheader()
        for g in groups:
            w.writerow({k: g[k] for k in w.fieldnames})
    with open(os.path.join(args.out, "mnemonics.csv"), "w", newline="", encoding="utf-8") as f:
        w = csv.writer(f)
        w.writerow(["mnemonic", "primary", "pdf_start", "pdf_end", "printed_start"])
        for g in groups:
            for mn in g["mnemonics"].split("/"):
                w.writerow([mn, g["primary"], g["pdf_start"], g["pdf_end"], g["printed_start"]])

    # ---- tables / figures ----
    tf = []
    for r in pages:
        head = "\n".join(r["text"].splitlines()[:3])
        if "CONTENTS" in head.upper():
            continue  # skip the table-of-contents pages (dot leaders)
        for ln in r["text"].splitlines():
            m = RE_TABLE.match(ln.strip())
            if not m:
                continue
            kind, num, cap = m.group(1), m.group(2), m.group(3).strip()
            if not cap:
                continue
            if re.search(r"\.\s*\.\s*\.", cap) or re.search(r"\.{3,}", cap) or "…" in cap:
                continue
            cap = re.sub(r"\s+", " ", cap)
            if re.search(r"\d+-\d+\s*$", cap):
                continue
            tf.append({"kind": kind, "number": num, "caption": cap[:240],
                       "pdf_page": r["pdf_page"], "vol": by_page[r["pdf_page"]]["vol"],
                       "printed": by_page[r["pdf_page"]]["printed"]})
    seen = set()
    tables, figures = [], []
    for x in tf:
        key = (x["kind"], x["number"], x["pdf_page"])
        if key in seen:
            continue
        seen.add(key)
        (tables if x["kind"] == "Table" else figures).append(x)
    for name, rows in (("tables.csv", tables), ("figures.csv", figures)):
        with open(os.path.join(args.out, name), "w", newline="", encoding="utf-8") as f:
            w = csv.DictWriter(f, fieldnames=["kind", "number", "caption", "pdf_page", "vol", "printed"])
            w.writeheader()
            w.writerows(rows)

    # ---- MSRs (Vol.4 chapter 2) ----
    msrs = []
    v4 = vol_ranges.get("4", (4523, n_pages))
    seen = set()
    for pg in range(v4[0], v4[1] + 1):
        for ln in pages[pg - 1]["text"].splitlines():
            m = RE_MSR.match(ln.strip())
            if not m:
                continue
            addr, dec, name, tail = m.group(1), m.group(2), m.group(3), m.group(4)
            try:
                if int(addr, 16) != int(dec):
                    continue
            except ValueError:
                continue
            key = (addr, name, pg)
            if key in seen:
                continue
            seen.add(key)
            msrs.append({"address_hex": addr + "H", "address_dec": int(dec), "name": name,
                         "tail": tail[:160], "pdf_page": pg,
                         "vol": by_page[pg]["vol"], "printed": by_page[pg]["printed"]})
    with open(os.path.join(args.out, "msrs.csv"), "w", newline="", encoding="utf-8") as f:
        w = csv.DictWriter(f, fieldnames=["address_hex", "address_dec", "name", "tail", "pdf_page", "vol", "printed"])
        w.writeheader()
        w.writerows(msrs)

    # ---- manifest / stats ----
    last_heading = {}
    for r in pages:
        fl = first_line(r["text"])
        last_heading[r["pdf_page"]] = fl
    manifest = {
        "source_pdf": "doc/intel/intel-x86-software-manual-325462-sdm-vol-1-2abcd-3abcd-4.pdf",
        "order_number": "325462-080US",
        "date": "June 2023",
        "pdf_pages": n_pages,
        "volumes": {v: {"pdf_start": a, "pdf_end": b} for v, (a, b) in vol_ranges.items()},
        "chapters": chapters,
        "counts": {
            "sections": len(sections),
            "instructions": len(groups),
            "mnemonics": sum(len(g["mnemonics"].split("/")) for g in groups),
            "tables": len(tables),
            "figures": len(figures),
            "msrs": len(msrs),
            "pages_with_label": sum(1 for x in page_rows if x["printed"]),
        },
    }
    json.dump(manifest, open(os.path.join(args.out, "manifest.json"), "w", encoding="utf-8"),
              ensure_ascii=False, indent=1)

    # sanity: verify instruction page assignment
    stats = {
        "label_fixed_vs_extract": fixed,
        "instruction_chapters": instr_chaps,
        "instruction_pages": len(instr_pages),
        "groups": len(groups),
        "first_groups": [{"m": g["mnemonics"], "p": g["pdf_start"], "e": g["pdf_end"]} for g in groups[:10]],
        "last_groups": [{"m": g["mnemonics"], "p": g["pdf_start"], "e": g["pdf_end"]} for g in groups[-10:]],
    }
    json.dump(stats, open(os.path.join(args.out, "stats.json"), "w", encoding="utf-8"),
              ensure_ascii=False, indent=1)
    print(json.dumps(manifest["counts"], ensure_ascii=False))
    print("out:", args.out)


if __name__ == "__main__":
    main()
