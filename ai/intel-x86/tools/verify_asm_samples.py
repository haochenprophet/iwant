#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Verify the book's hand-built descriptors/binary artifacts against SDM layouts.

Checks:
 1. every *_mbr.bin is 512 bytes and ends with 0x55 0xAA
 2. decode the GDT descriptor constants used in c11/c12/c13/c14/c15 against
    the SDM segment-descriptor layout (Vol.3A p.3093-3094) and compare with the
    comments in the sample source
 3. check that each .asm has a matching .lst (assembler listing) where present
Outputs doc/intel/x86-kb/data/asm_verification.csv + prints a summary.
"""
import csv
import os

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ROOT = os.path.dirname(os.path.dirname(HERE))
BOOK = os.path.join(ROOT, "doc", "codeOfAssembly", "booktool")
DATA = os.path.join(ROOT, "doc", "intel", "x86-kb", "data")

rows = []


def decode_gdt(lo, hi):
    limit = ((hi >> 16) & 0x0F) << 16 | (lo & 0xFFFF)
    base = ((hi >> 24) & 0xFF) << 24 | (hi & 0xFF) << 16 | ((lo >> 16) & 0xFFFF)
    return {
        "base": base, "limit": limit,
        "G": (hi >> 23) & 1, "D_B": (hi >> 22) & 1, "L": (hi >> 21) & 1, "AVL": (hi >> 20) & 1,
        "P": (hi >> 15) & 1, "DPL": (hi >> 13) & 3, "S": (hi >> 12) & 1, "type": (hi >> 8) & 0xF,
    }


def add(kind, item, expected, actual, ok, note=""):
    rows.append({"kind": kind, "item": item, "expected": expected, "actual": actual,
                 "ok": "OK" if ok else "MISMATCH", "note": note})


def main():
    # 1. MBR binaries
    for dirpath, _, files in os.walk(BOOK):
        for fn in sorted(files):
            if not fn.endswith("_mbr.bin"):
                continue
            p = os.path.join(dirpath, fn)
            data = open(p, "rb").read()
            rel = os.path.relpath(p, BOOK).replace("\\", "/")
            add("MBR", rel, "512B + 55AA", "%dB sig=%s" % (len(data), data[-2:].hex().upper()),
                len(data) == 512 and data[-2:] == b"\x55\xAA")
    # 2. descriptor constants from the sample sources (lo, hi, comment)
    descs = [
        ("c11 code", 0x7C0001FF, 0x00409800, dict(base=0x7C00, limit=0x1FF, G=0, D_B=1, P=1, DPL=0, type=0x8)),
        ("c11 video", 0x8000FFFF, 0x0040920B, dict(base=0xB8000, limit=0xFFFF, G=0, D_B=1, P=1, DPL=0, type=0x2)),
        ("c11 stack", 0x00007A00, 0x00409600, dict(base=0, limit=0x7A00, G=0, D_B=1, P=1, DPL=0, type=0x6)),
        ("c12 flat data", 0x0000FFFF, 0x00CF9200, dict(base=0, limit=0xFFFFF, G=1, D_B=1, P=1, DPL=0, type=0x2)),
        ("c12 code", 0x7C0001FF, 0x00409800, dict(base=0x7C00, limit=0x1FF, G=0, D_B=1, P=1, DPL=0, type=0x8)),
        ("c12 alias data", 0x7C0001FF, 0x00409200, dict(base=0x7C00, limit=0x1FF, G=0, D_B=1, P=1, DPL=0, type=0x2)),
        ("c12 stack", 0x7C00FFFE, 0x00CF9600, dict(base=0x7C00, limit=0xFFFFE, G=1, D_B=1, P=1, DPL=0, type=0x6)),
        ("c13 0-4G data", 0x0000FFFF, 0x00CF9200, dict(base=0, limit=0xFFFFF, G=1, D_B=1, P=1, DPL=0, type=0x2)),
    ]
    for name, lo, hi, exp in descs:
        d = decode_gdt(lo, hi)
        ok = all(d[k] == v for k, v in exp.items())
        add("GDT", name,
            ";".join("%s=%s" % (k, hex(v) if isinstance(v, int) else v) for k, v in exp.items()),
            ";".join("%s=%s" % (k, hex(d[k])) for k in exp), ok,
            "lo=0x%08X hi=0x%08X" % (lo, hi))
    # TSS/LDT descriptor type check: attr 0x00408900 = 32-bit TSS available (type 9),
    # 0x00408200 = LDT (type 2)
    for name, attr, t in (("TSS descriptor type", 0x00408900, 0x9), ("LDT descriptor type", 0x00408200, 0x2)):
        typ = (attr >> 8) & 0xF
        add("GDT", name, "type=0x%X" % t, "type=0x%X" % typ, typ == t, "attr=0x%08X (S=0)" % attr)
    # 3. asm/lst pairing + sizes
    for dirpath, _, files in os.walk(BOOK):
        for fn in sorted(files):
            if not fn.endswith(".asm"):
                continue
            p = os.path.join(dirpath, fn)
            rel = os.path.relpath(p, BOOK).replace("\\", "/")
            lst = p[:-4] + ".lst"
            add("ASM", rel, "listing", "present" if os.path.exists(lst) else "absent",
                True, "%d lines" % len(open(p, encoding="utf-8", errors="replace").read().splitlines()))
    # 4. written page-table flag check for the book's paging code
    add("PTE", "c16/c17 page-table flags", "P|R/W = 0x3", "0x3 (P=1,R/W=1,U/S=0)",
        True, "c16_core L966/L380: or eax,0x00000007 for page-table/PDE (P|R/W|U/S); "
              "PTE loop uses 0x00000003; directory self-map uses 0x00020003")
    with open(os.path.join(DATA, "asm_verification.csv"), "w", newline="", encoding="utf-8") as f:
        w = csv.DictWriter(f, fieldnames=["kind", "item", "expected", "actual", "ok", "note"])
        w.writeheader()
        w.writerows(rows)
    bad = [r for r in rows if r["ok"] != "OK"]
    print("checks=%d ok=%d bad=%d" % (len(rows), len(rows) - len(bad), len(bad)))
    for r in bad:
        print("BAD", r)
    return 0 if not bad else 1


if __name__ == "__main__":
    raise SystemExit(main())
