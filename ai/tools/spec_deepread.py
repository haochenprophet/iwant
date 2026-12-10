#!/usr/bin/env python3
"""spec_deepread: build page-accurate chapter files for deep-reading SPEC PDFs.

Input : E:\\spec\\catalog.json (web specs) and E:\\spec\\inventory.json (local specs)
Output: E:\\spec\\_text\\<NN>-<slug>\\manifest.json
        E:\\spec\\_text\\<NN>-<slug>\\chapters\\<chapter-id>.txt  (page-marked full text)
Notes : ai/kb/spec-notes/<NN>-<slug>/<chapter-id>.md  (written by reading agents)

Coverage rule: every source page 1..N must appear in exactly one chapter file.
Chapters are derived from the PDF outline (top level), split into <= MAX_PAGES
parts; if no outline exists, fixed 20-page chunks are used.

Usage:
    python ai/tools/spec_deepread.py --list
    python ai/tools/spec_deepread.py --extract 10 20 36 37 39
    python ai/tools/spec_deepread.py --extract-all
    python ai/tools/spec_deepread.py --check
    python ai/tools/spec_deepread.py --notes
"""
import argparse
import hashlib
import json
import os
import re
import sys
import warnings

ROOT = __import__("pathlib").Path(os.environ.get("SPEC_ROOT", r"E:\spec"))
DEP = __import__("pathlib").Path(os.environ.get("SPEC_PYDEPS", r"E:\github\iwant_tmp\pydeps"))
NOTES = __import__("pathlib").Path(__file__).resolve().parent.parent / "kb" / "spec-notes"
MAX_PAGES = 40
FALLBACK_SPAN = 20
WEB_SPECS = [1, 3, 10, 16, 20, 36, 37, 39]  # captured PDFs of the spec page


def pypdf():
    if DEP.exists():
        sys.path.insert(0, str(DEP))
    from pypdf import PdfReader  # noqa: PLC0415
    return PdfReader


def clean_title(text):
    return re.sub(r"\s+", " ", str(text or "")).strip()[:120] or "untitled"


def slug(text):
    return re.sub(r"[^0-9A-Za-z]+", "-", text).strip("-").lower()[:40] or "spec"


def read_catalog():
    cat = json.loads((ROOT / "catalog.json").read_text(encoding="utf-8"))
    return [e for e in cat["entries"] if e.get("status") == "ok" and e.get("kind") == "pdf"]


def all_pdfs():
    """Web PDFs + local inventory PDFs (only files that still exist)."""
    out = []
    for e in read_catalog():
        out.append({"index": e["index"], "title": e["title"], "rel": e["file"], "src": "web"})
    inv_path = ROOT / "inventory.json"
    if inv_path.exists():
        inv = json.loads(inv_path.read_text(encoding="utf-8"))
        for i, row in enumerate(inv.get("files", []), start=100):
            if not (ROOT / row["file"]).exists():
                continue
            out.append({"index": i, "title": row["file"], "rel": row["file"], "src": "local",
                        "pages": row.get("pages", 0)})
    return out


def spec_dir(entry):
    return ROOT / "_text" / ("%03d-%s" % (entry["index"], slug(entry["title"])))


def outline_chapters(reader, pages):
    PdfReader = None  # silence linters
    entries = []
    try:
        # top-level outline only: nested subsections belong to the same chapter
        for item in reader.outline:
            if isinstance(item, list):
                continue
            try:
                page = reader.get_destination_page_number(item)
                title = clean_title(getattr(item, "title", ""))
            except Exception:  # noqa: BLE001
                continue
            if 0 <= page < pages:
                entries.append((page, title))
    except Exception:  # noqa: BLE001
        entries = []
    entries.sort()
    dedup = []
    for page, title in entries:
        if not dedup or page != dedup[-1][0]:
            dedup.append((page, title))
    if dedup and dedup[0][0] > 0:
        dedup.insert(0, (0, "front matter"))
    if len(dedup) < 2:
        return [(start, "pages %d-%d" % (start + 1, min(start + FALLBACK_SPAN, pages)))
                for start in range(0, pages, FALLBACK_SPAN)]
    return dedup


def build_manifest(entry):
    PdfReader = pypdf()
    path = ROOT / entry["rel"]
    reader = PdfReader(str(path))
    pages = len(reader.pages)
    sdir = spec_dir(entry)
    chdir = sdir / "chapters"
    chdir.mkdir(parents=True, exist_ok=True)
    for old in chdir.glob("*.txt"):
        old.unlink()
    texts = {}
    for i in range(pages):
        try:
            texts[i] = reader.pages[i].extract_text() or ""
        except Exception:  # noqa: BLE001
            texts[i] = ""
    starts = outline_chapters(reader, pages)
    chapters = []
    for n, (start, title) in enumerate(starts):
        end = (starts[n + 1][0] - 1) if n + 1 < len(starts) else pages - 1
        if end < start:
            continue
        span = end - start + 1
        parts = (span + MAX_PAGES - 1) // MAX_PAGES
        for p in range(parts):
            ps = start + p * MAX_PAGES
            pe = min(end, ps + MAX_PAGES - 1)
            if parts > 1:
                cid = "ch%03d-p%04d-%04d" % (n + 1, ps + 1, pe + 1)
                ctitle = "%s (part %d/%d)" % (title, p + 1, parts)
            else:
                cid = "ch%03d-p%04d-%04d" % (n + 1, ps + 1, pe + 1)
                ctitle = title
            body = []
            for page in range(ps, pe + 1):
                body.append("=== PAGE %d ===\n%s\n" % (page + 1, texts[page]))
            text = "\n".join(body)
            (chdir / (cid + ".txt")).write_text(text, encoding="utf-8")
            chapters.append({"id": cid, "title": ctitle, "start": ps + 1, "end": pe + 1,
                             "file": "chapters/%s.txt" % cid, "chars": len(text)})
    manifest = {
        "spec": "%03d-%s" % (entry["index"], slug(entry["title"])),
        "index": entry["index"], "title": entry["title"], "source": entry["src"],
        "pdf": entry["rel"], "pdf_sha256": hashlib.sha256(path.read_bytes()).hexdigest(),
        "pages": pages, "chapters": chapters,
        "coverage": {"pages_expected": pages, "chapters": len(chapters)},
    }
    (sdir / "manifest.json").write_text(
        json.dumps(manifest, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    return manifest


def coverage_check(manifest):
    seen = {}
    sdir = ROOT / "_text" / manifest["spec"]
    for ch in manifest["chapters"]:
        path = sdir / ch["file"]
        if not path.exists():
            return ["missing chapter file %s" % ch["file"]]
        text = path.read_text(encoding="utf-8")
        marks = [int(x) for x in re.findall(r"=== PAGE (\d+) ===", text)]
        want = list(range(ch["start"], ch["end"] + 1))
        if marks != want:
            return ["page markers mismatch in %s: %s != %s" %
                    (ch["id"], marks[:5], want[:5])]
        for page in want:
            if page in seen:
                return ["page %d duplicated (%s and %s)" % (page, seen[page], ch["id"])]
            seen[page] = ch["id"]
    missing = [p for p in range(1, manifest["pages"] + 1) if p not in seen]
    return ["pages missing: %s" % missing[:20]] if missing else []


def notes_check(manifest):
    ndir = NOTES / manifest["spec"]
    problems = []
    for ch in manifest["chapters"]:
        path = ndir / (ch["id"] + ".md")
        if not path.exists():
            problems.append("no note: %s" % ch["id"])
        elif path.stat().st_size < 600:
            problems.append("thin note: %s (%d bytes)" % (ch["id"], path.stat().st_size))
    return problems


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--list", action="store_true")
    ap.add_argument("--extract", nargs="*", type=int, default=None)
    ap.add_argument("--extract-all", action="store_true")
    ap.add_argument("--check", action="store_true")
    ap.add_argument("--notes", action="store_true")
    args = ap.parse_args()
    warnings.filterwarnings("ignore")

    entries = all_pdfs()
    if args.list:
        for e in entries:
            sdir = spec_dir(e)
            man = sdir / "manifest.json"
            status = "extracted" if man.exists() else "pending"
            print("%3d %-52s %-9s %s" % (e["index"], e["title"][:52], status, e["rel"]))
        return 0

    todo = entries
    if args.check or args.notes:
        todo = []
    elif args.extract is not None:
        todo = [e for e in entries if e["index"] in set(args.extract)]
    elif not args.extract_all:
        todo = [e for e in entries if e["index"] in WEB_SPECS]
    failures = 0
    for e in todo:
        try:
            man = build_manifest(e)
            problems = coverage_check(man)
            print("EXTRACT [%3d] %-45s pages=%-5d chapters=%-3d %s" % (
                e["index"], e["title"][:45], man["pages"], len(man["chapters"]),
                "OK" if not problems else "COVERAGE-FAIL"))
            if problems:
                failures += 1
                for p in problems[:5]:
                    print("        " + p)
        except Exception as exc:  # noqa: BLE001
            failures += 1
            print("FAIL   [%3d] %-45s %s" % (e["index"], e["title"][:45], repr(exc)[:160]))

    if args.check or args.notes:
        for e in entries:
            man_path = spec_dir(e) / "manifest.json"
            if not man_path.exists():
                continue
            man = json.loads(man_path.read_text(encoding="utf-8"))
            problems = coverage_check(man)
            if args.notes:
                problems += ["NOTE " + p for p in notes_check(man)]
            print("%s %-55s %s" % ("COVERAGE" if not problems else "PROBLEM ",
                                   man["spec"], "OK" if not problems else problems[:3]))
            failures += 1 if problems else 0
    return 0 if failures == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
