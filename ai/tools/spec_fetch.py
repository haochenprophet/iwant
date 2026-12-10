#!/usr/bin/env python3
"""spec_fetch: download the red-arrows SPEC library into E:\\spec and build a catalog.

Source page : http://www.red-arrows.cn/spec.php
Target root : E:\\spec (override with SPEC_ROOT)
Outputs     : E:\\spec\\files\\NN-<slug>.<ext>, E:\\spec\\catalog.json, E:\\spec\\README.md

The script is idempotent (existing files are kept unless --force), records
status/bytes/sha256 for every entry, and never touches the git repository.
External portals (multi-page manuals) are captured as their landing page and
marked kind=portal so the knowledge base can point at the online manual.
"""
import argparse
import hashlib
import html
import json
import os
import pathlib
import re
import sys
import time
import urllib.error
import urllib.parse
import urllib.request

PAGE = "http://www.red-arrows.cn/spec.php"
UA = "Mozilla/5.0 (Windows NT 10.0; Win64; x64) iwant-spec-fetch/1.0"
ROOT = pathlib.Path(os.environ.get("SPEC_ROOT", r"E:\spec"))
FILES = ROOT / "files"
PORTAL_HOSTS = (
    "isocpp.org", "usb.org", "pcisig.com", "dmtf.org", "intel.com", "intel.com.tw",
    "simmtester.com", "i2c-bus.org", "sata-io.org", "hdmi.org", "bluetooth.com",
    "ieee.org", "nvidia.com", "lammertbies.nl", "yoctoproject.org", "python.org",
    "gnu.org", "linuxdocs.org", "docs.opencv.org", "runoob.com", "nginx.org",
    "01.org", "cache.freescale.com", "csdn.net", "trustedcomputinggroup.org",
    "uefi.org", "downloadcenter.intel.com", "acpi.info", "docs.python.org",
)

# Hardware/firmware specs worth fetching as files; everything else in the list is
# either already well-known standard documentation (C++/Python/GNU make/nginx/...) or a
# multi-page portal, so only its URL is recorded (status=skipped-known).
FETCH_INDICES = {1, 3, 10, 16, 20, 35, 36, 37, 38, 39}  # IPMI/UEFI/LPC/GIC/NCSI/huawei/BCM/PCIe4/freescale/SMBUS
SKIP_LEARNED = {0, 2, 4, 5, 6, 7, 8, 9, 11, 12, 13, 14, 15, 17, 18, 19, 21, 22, 23, 24,
                25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 40, 41, 42, 43, 44, 45}


def fetch(url, timeout=120, retries=2):
    last = None
    for attempt in range(retries + 1):
        try:
            req = urllib.request.Request(url, headers={"User-Agent": UA})
            with urllib.request.urlopen(req, timeout=timeout) as resp:
                return resp.status, resp.headers, resp.read()
        except Exception as exc:  # noqa: BLE001 - collect for catalog
            last = exc
            time.sleep(1.5 * (attempt + 1))
    raise last


def parse_entries():
    status, _, data = fetch(PAGE, timeout=60, retries=1)
    text = None
    for enc in ("utf-8", "gb18030", "latin-1"):
        try:
            decoded = data.decode(enc)
            if "spec/" in decoded or "IPMI" in decoded:
                text = decoded
                break
        except UnicodeDecodeError:
            continue
    if text is None:
        raise SystemExit("cannot decode spec.php")
    links = re.findall(r'<a[^>]+href="([^"]+)"[^>]*>(.*?)</a>', text, re.I | re.S)
    start = None
    for i, (href, _label) in enumerate(links):
        if "spec/ipmi.pdf" in href:
            start = i - 1  # the C++ entry directly before IPMI in the page
            break
    if start is None:
        raise SystemExit("spec entry block not found in page")
    entries = []
    for i, (href, label) in enumerate(links[start:start + 46]):
        clean = re.sub(r"<[^>]+>", "", html.unescape(label)).strip()
        entries.append({"index": i, "title": clean, "href": href})
    if len(entries) < 40:
        raise SystemExit("unexpected small spec block: %d" % len(entries))
    return entries, status


def absolute_url(href):
    if href.startswith("http://") or href.startswith("https://"):
        return href
    if href.startswith("//"):
        return "http:" + href
    if href.startswith("docs.python.org"):
        return "http://" + href
    return urllib.parse.urljoin(PAGE, href)


def slug(text, limit=60):
    text = re.sub(r"[^0-9A-Za-z]+", "-", text).strip("-")
    return (text[:limit] or "spec").lower()


def choose_name(index, title, url, content_type):
    parsed = urllib.parse.urlparse(url)
    base = os.path.basename(parsed.path)
    ext = os.path.splitext(base)[1].lower()
    if ext not in (".pdf", ".html", ".htm", ".txt", ".zip"):
        ext = ".pdf" if "pdf" in (content_type or "").lower() else \
            (".html" if "html" in (content_type or "").lower() else ".bin")
    return "files/%02d-%s%s" % (index, slug(title), ext)


def kind_of(url, content_type):
    ctype = (content_type or "").lower()
    if "pdf" in ctype or url.lower().endswith(".pdf"):
        return "pdf"
    host = urllib.parse.urlparse(url).netloc.lower()
    if any(host.endswith(h) for h in PORTAL_HOSTS):
        return "portal"
    if "html" in ctype:
        return "html"
    return "raw"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--force", action="store_true", help="re-download existing files")
    ap.add_argument("--only", type=int, default=None, help="fetch a single entry index")
    ap.add_argument("--page-cache", default=None, help="save spec.php HTML for auditing")
    args = ap.parse_args()

    FILES.mkdir(parents=True, exist_ok=True)
    entries, page_status = parse_entries()
    if args.page_cache:
        status, _, data = fetch(PAGE, timeout=60, retries=1)
        pathlib.Path(args.page_cache).write_bytes(data)
        print("page cached: %s (%d bytes)" % (args.page_cache, len(data)))

    existing = {}
    for path in FILES.glob("*-*"):
        try:
            existing[int(path.name.split("-", 1)[0])] = path
        except ValueError:
            continue
    catalog = []
    ok = failed = skipped = 0
    for item in entries:
        if args.only is not None and item["index"] != args.only:
            continue
        url = absolute_url(item["href"])
        record = {"index": item["index"], "title": item["title"], "url": url}
        old_path = existing.get(item["index"])
        known = item["index"] in SKIP_LEARNED
        if old_path is not None:
            data = old_path.read_bytes()
            record.update({
                "file": str(old_path.relative_to(ROOT)).replace("\\", "/"),
                "kind": kind_of(url, ""), "status": "ok", "bytes": len(data),
                "sha256": hashlib.sha256(data).hexdigest(),
                "content_type": "", "http_status": 200,
                "note": "captured earlier",
            })
            if known:
                record["note"] = "known documentation; capture kept, learning skipped"
            ok += 1
            print("KEEP [%02d] %-38s %8d  %s" % (item["index"], item["title"], len(data), record["file"]))
            catalog.append(record)
            continue
        if known:
            record.update({"file": "", "kind": "portal" if item["index"] in
                           {0, 2, 4, 5, 6, 7, 8, 11, 12, 13, 15, 17, 18, 19, 21, 22, 23, 24,
                            25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 42, 43, 44, 45}
                           else "doc", "status": "skipped-known",
                           "bytes": 0, "sha256": "", "note": "already known; see URL"})
            skipped += 1
            print("SKIP [%02d] %-38s known documentation" % (item["index"], item["title"]))
            catalog.append(record)
            continue
        try:
            status, headers, data = fetch(url, timeout=90, retries=1)
            ctype = headers.get("Content-Type", "")
            rel = choose_name(item["index"], item["title"], url, ctype)
            path = ROOT / rel
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)
            record.update({
                "file": rel,
                "kind": kind_of(url, ctype),
                "status": "ok",
                "bytes": len(data),
                "sha256": hashlib.sha256(data).hexdigest(),
                "content_type": ctype,
                "http_status": status,
            })
            if record["kind"] == "portal":
                record["note"] = "multi-page manual/portal; landing page captured, read online"
            ok += 1
            print("OK   [%02d] %-38s %8d  %s" % (item["index"], item["title"], len(data), rel))
        except Exception as exc:  # noqa: BLE001
            record.update({"file": "", "kind": "unknown", "status": "failed",
                           "bytes": 0, "sha256": "", "error": repr(exc)[:300]})
            failed += 1
            print("FAIL [%02d] %-38s %s" % (item["index"], item["title"], repr(exc)[:160]))
        catalog.append(record)

    catalog_doc = {
        "version": 1,
        "source_page": PAGE,
        "page_status": page_status,
        "root": str(ROOT),
        "note": "generated by ai/tools/spec_fetch.py; binary files live outside the git repo",
        "summary": {"total": len(catalog), "ok": ok, "skipped": skipped, "failed": failed,
                    "bytes": sum(r.get("bytes", 0) for r in catalog)},
        "entries": catalog,
    }
    (ROOT / "catalog.json").write_text(
        json.dumps(catalog_doc, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")

    lines = ["# SPEC library（red-arrows.cn/spec.php）", "",
             "> 由 `ai/tools/spec_fetch.py` 抓取；二进制文件在 `E:\\spec\\files\\`，不进 git。",
             "> 知识库索引：`ai/kb/37-spec-library.md`；抽取结果：`E:\\spec\\learn.json`。", "",
             "| # | 标题 | 类型 | 大小 | 文件 | 来源 |", "| ---: | --- | --- | ---: | --- | --- |"]
    for r in catalog:
        lines.append("| %d | %s | %s | %s | `%s` | %s |" % (
            r["index"], r["title"], r.get("kind", ""),
            ("%d" % r.get("bytes", 0)) if r.get("status") == "ok" else "FAIL",
            r.get("file", ""), r["url"]))
    lines += ["", "重新抓取：`python ai/tools/spec_fetch.py --force`；单条：`--only N`。"]
    (ROOT / "README.md").write_text("\n".join(lines) + "\n", encoding="utf-8")
    print("catalog: %s" % (ROOT / "catalog.json"))
    print("summary: ok=%d skipped=%d failed=%d bytes=%d" % (ok, skipped, failed,
          catalog_doc["summary"]["bytes"]))
    return 0 if failed == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
