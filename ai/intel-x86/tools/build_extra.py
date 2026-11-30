#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Build derived data files for the Intel x86 KB.

Inputs:  ai/intel-x86/work/pages.jsonl + doc/intel/x86-kb/data/{chapters,sections,tables,instructions,msrs}.csv
Outputs: doc/intel/x86-kb/data/{chapter_stats.csv,cpuid_leaves.csv,exceptions.csv,eflags.csv,paging_bits.csv}
"""
import csv
import json
import os
import re

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ROOT = os.path.dirname(os.path.dirname(HERE))
DATA = os.path.join(ROOT, "doc", "intel", "x86-kb", "data")
PAGES = os.path.join(HERE, "work", "pages.jsonl")


def read_csv(name):
    with open(os.path.join(DATA, name), encoding="utf-8") as f:
        return list(csv.DictReader(f))


def main():
    pages = [json.loads(line) for line in open(PAGES, encoding="utf-8")]
    chapters = read_csv("chapters.csv")
    sections = json.load(open(os.path.join(DATA, "sections.json"), encoding="utf-8"))
    tables = read_csv("tables.csv")
    instrs = read_csv("instructions.csv")
    msrs = read_csv("msrs.csv")

    # ---- chapter statistics ----
    rows = []
    for c in chapters:
        a, b = int(c["pdf_start"]), int(c["pdf_end"])
        rows.append({
            "volume": c["volume"], "chapter": c["label"], "title": c["title"],
            "pdf_start": a, "pdf_end": b, "pages": b - a + 1,
            "sections": sum(1 for s in sections if a <= int(s["pdf_page"]) <= b),
            "tables": sum(1 for t in tables if a <= int(t["pdf_page"]) <= b),
            "instructions": sum(1 for i in instrs if a <= int(i["pdf_start"]) <= b),
            "msrs": sum(1 for m in msrs if a <= int(m["pdf_page"]) <= b),
        })
    with open(os.path.join(DATA, "chapter_stats.csv"), "w", newline="", encoding="utf-8") as f:
        w = csv.DictWriter(f, fieldnames=list(rows[0].keys()))
        w.writeheader()
        w.writerows(rows)

    # ---- CPUID leaves (Vol.2A CPUID instruction, pages 813..833) ----
    leaves = []
    seen = set()
    rx = re.compile(r"^([0-9A-F]{1,8})H\s+((?:EAX|EBX|ECX|EDX|For details)\b.+)$")
    rx_head = re.compile(r"^(.*?)\s*\(Initial EAX Value = ([0-9A-F]{1,8}H)(?:,\s*ECX\s*=\s*[^)]*)?\)")
    for pg in range(813, 837):
        for ln in pages[pg - 1]["text"].splitlines():
            s = ln.strip()
            m = rx.match(s)
            if m:
                leaf = m.group(1).upper() + "H" if not m.group(1).upper().endswith("H") else m.group(1).upper()
                desc = re.sub(r"\s+", " ", m.group(2)).strip()
                if leaf not in seen and len(desc) >= 8:
                    seen.add(leaf)
                    leaves.append({"leaf": leaf, "title": "", "description": desc[:200],
                                   "pdf_page": pg, "printed": pages[pg - 1]["printed"]})
                continue
            m = rx_head.search(s)
            if m:
                leaf = m.group(2).upper()
                title = re.sub(r"\s+", " ", m.group(1)).strip()
                if leaf not in seen and title:
                    seen.add(leaf)
                    leaves.append({"leaf": leaf, "title": title[:160], "description": "",
                                   "pdf_page": pg, "printed": pages[pg - 1]["printed"]})
    # order leaves numerically where possible (hex prefix), keep extended leaves after
    def leaf_key(r):
        v = r["leaf"]
        try:
            return (0, int(v[:-1], 16))
        except ValueError:
            return (1, 0)
    leaves.sort(key=leaf_key)
    with open(os.path.join(DATA, "cpuid_leaves.csv"), "w", newline="", encoding="utf-8") as f:
        w = csv.DictWriter(f, fieldnames=["leaf", "title", "description", "pdf_page", "printed"])
        w.writeheader()
        w.writerows(leaves)

    # ---- exception vectors (Vol.3A Table 6-1, pages 3192-3193) ----
    exceptions = [
        (0, "#DE", "Divide Error", "Fault", "No", "DIV/IDIV"),
        (1, "#DB", "Debug Exception", "Fault/Trap", "No", "instruction/data/I-O breakpoints, single-step"),
        (2, "NMI", "Nonmaskable Interrupt", "Interrupt", "No", "external NMI pin / APIC NMI message"),
        (3, "#BP", "Breakpoint", "Trap", "No", "INT3"),
        (4, "#OF", "Overflow", "Trap", "No", "INTO"),
        (5, "#BR", "BOUND Range Exceeded", "Fault", "No", "BOUND"),
        (6, "#UD", "Invalid Opcode", "Fault", "No", "UD / reserved opcode"),
        (7, "#NM", "Device Not Available", "Fault", "No", "x87 or WAIT/FWAIT with CR0.TS/EM"),
        (8, "#DF", "Double Fault", "Abort", "Yes (0)", "exception while delivering an exception"),
        (9, "—", "Coprocessor Segment Overrun (reserved)", "Fault", "No", "not generated after Intel386"),
        (10, "#TS", "Invalid TSS", "Fault", "Yes", "task switch or TSS access"),
        (11, "#NP", "Segment Not Present", "Fault", "Yes", "segment register load / system segment"),
        (12, "#SS", "Stack-Segment Fault", "Fault", "Yes", "stack operations / SS load"),
        (13, "#GP", "General Protection", "Fault", "Yes", "protection checks"),
        (14, "#PF", "Page Fault", "Fault", "Yes", "any memory reference"),
        (15, "—", "Intel reserved", "—", "No", "do not use"),
        (16, "#MF", "x87 FPU Floating-Point Error", "Fault", "No", "x87 / WAIT/FWAIT"),
        (17, "#AC", "Alignment Check", "Fault", "Yes (0)", "unaligned data reference at CPL3 with AM/AC"),
        (18, "#MC", "Machine Check", "Abort", "No", "model-dependent machine-check"),
        (19, "#XM", "SIMD Floating-Point Exception", "Fault", "No", "SSE/SSE2/SSE3 FP instruction"),
        (20, "#VE", "Virtualization Exception", "Fault", "No", "EPT violation with EPT-violation #VE control"),
        (21, "#CP", "Control Protection Exception", "Fault", "Yes", "CET RET/IRET/RSTORSSP/SETSSBSY/ENDBR"),
    ]
    with open(os.path.join(DATA, "exceptions.csv"), "w", newline="", encoding="utf-8") as f:
        w = csv.writer(f)
        w.writerow(["vector", "mnemonic", "description", "class", "error_code", "source", "pdf_page"])
        for vec, mn, desc, cls, ec, src in exceptions:
            w.writerow([vec, mn, desc, cls, ec, src, 3192 if vec <= 14 else 3193])

    # ---- EFLAGS bits (Vol.1 3.4.3, pages 80-81; Vol.3A 2.3, pages 3065-3067) ----
    eflags = [
        (0, "CF", "Status", "Carry: unsigned carry/borrow out of MSB; also bit-test result"),
        (1, "1", "Reserved", "always 1"),
        (2, "PF", "Status", "Parity: even parity in least-significant byte"),
        (3, "0", "Reserved", "always 0"),
        (4, "AF", "Status", "Auxiliary Carry out of bit 3 (BCD)"),
        (5, "0", "Reserved", "always 0"),
        (6, "ZF", "Status", "Zero result"),
        (7, "SF", "Status", "Sign (copy of result MSB)"),
        (8, "TF", "System", "Trap: single-step"),
        (9, "IF", "System", "Interrupt enable for maskable interrupts"),
        (10, "DF", "Control", "Direction for string instructions"),
        (11, "OF", "Status", "Signed overflow"),
        (12, "IOPL", "System", "I/O privilege level (bits 13:12)"),
        (14, "NT", "System", "Nested task"),
        (15, "0", "Reserved", "always 0"),
        (16, "RF", "System", "Resume flag (debug restart)"),
        (17, "VM", "System", "Virtual-8086 mode"),
        (18, "AC", "System", "Alignment check / SMAP access control"),
        (19, "VIF", "System", "Virtual interrupt flag"),
        (20, "VIP", "System", "Virtual interrupt pending"),
        (21, "ID", "System", "CPUID identification support"),
    ]
    with open(os.path.join(DATA, "eflags.csv"), "w", newline="", encoding="utf-8") as f:
        w = csv.writer(f)
        w.writerow(["bit", "name", "class", "meaning"])
        w.writerows(eflags)

    # ---- paging-structure entry bits (Vol.3A 4.5, pages 3126-3131) ----
    paging_bits = [
        (0, "P", "Present: entry is usable; if 0 the walk stops with a page fault"),
        (1, "R/W", "0 = read-only for supervisor (writes from CPL3 are always denied when 0)"),
        (2, "U/S", "0 = supervisor-mode page; 1 = user-mode permitted"),
        (3, "PWT", "Page-level write-through (memory type / PAT interaction)"),
        (4, "PCD", "Page-level cache disable; PCD=1 forces UC"),
        (5, "A", "Accessed; set by hardware when the entry is used"),
        (6, "D", "Dirty; set by hardware on write (page-table entries and large-page entries)"),
        (7, "PS/PAT", "PS in PDE/PDPTE: 0=next level, 1=large page; PAT in PTE / large-page entries"),
        (8, "G", "Global translation (CR4.PGE=1); not flushed by MOV CR3 without PCID flush"),
        (11, "R", "HLAT restart bit (ordinary paging: ignored)"),
        (12, "PAT", "PAT selector in large-page entries"),
        (52, "Ignored", "bits 62:52 ignored in 4/5-level entries except protection key bits 62:59"),
        (59, "PK", "Protection key (bits 62:59) used when CR4.PKE or CR4.PKS = 1"),
        (63, "XD", "Execute-disable (needs IA32_EFER.NXE=1)"),
    ]
    with open(os.path.join(DATA, "paging_bits.csv"), "w", newline="", encoding="utf-8") as f:
        w = csv.writer(f)
        w.writerow(["bit", "name", "meaning"])
        w.writerows(paging_bits)

    print("chapter_stats=%d cpuid_leaves=%d exceptions=%d eflags=%d paging_bits=%d" % (
        len(rows), len(leaves), len(exceptions), len(eflags), len(paging_bits)))


if __name__ == "__main__":
    main()
