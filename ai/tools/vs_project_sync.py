#!/usr/bin/env python3
"""Keep the Visual Studio projects under winIwant in sync with the source tree.

The two full-codebase projects (winIwant.vcxproj and winIwant-vs2022.vcxproj)
must list every file under src/, with matching entries in their .filters files.
The standalone file project (winIwant/file/file/file.vcxproj) only needs the
src/file package; its filters must still match its project items.

Usage:
  python ai/tools/vs_project_sync.py          # add missing entries, fix filters
  python ai/tools/vs_project_sync.py --check  # verify everything is in sync
"""
import argparse
import os
import pathlib
import re
import sys
import uuid
import xml.etree.ElementTree as ET

ROOT_DEFAULT = pathlib.Path(__file__).resolve().parents[2]
BOM = b"\xef\xbb\xbf"

MAIN_PROJECTS = [
    ("winIwant/winIwant/winIwant.vcxproj", "winIwant/winIwant/winIwant.vcxproj.filters"),
    ("winIwant/winIwant/winIwant-vs2022.vcxproj", "winIwant/winIwant/winIwant-vs2022.vcxproj.filters"),
]
FILE_PROJECTS = [
    ("winIwant/file/file/file.vcxproj", "winIwant/file/file/file.vcxproj.filters"),
]

ITEM_TAGS = ("ClCompile", "ClInclude", "None", "Text", "ResourceCompile", "CustomBuild", "Library")
ITEM_RE = re.compile(r'<(' + "|".join(ITEM_TAGS) + r')\s+Include="([^"]+)"')
GROUP_RE = re.compile(r"<ItemGroup>(.*?)</ItemGroup>", re.S)
FILTER_DEF_RE = re.compile(r'<Filter Include="([^"]+)">')
TAG_RE = re.compile(r"<(" + "|".join(ITEM_TAGS) + r')\s+Include="')


def read_doc(path):
    raw = path.read_bytes()
    bom = raw.startswith(BOM)
    text = raw.decode("utf-8-sig" if bom else "utf-8")
    eol = "\r\n" if "\r\n" in text else "\n"
    text = text.replace("\r\n", "\n")
    trailing = text.endswith("\n")
    if trailing:
        text = text[:-1]
    return {"bom": bom, "eol": eol, "trailing": trailing, "text": text}


def write_doc(path, doc):
    text = doc["text"]
    if doc["trailing"]:
        text += "\n"
    if doc["eol"] != "\n":
        text = text.replace("\n", doc["eol"])
    data = (BOM if doc["bom"] else b"") + text.encode("utf-8")
    path.write_bytes(data)


def parse_items(text):
    return [(m.group(1), m.group(2)) for m in ITEM_RE.finditer(text)]


def raw_posix(raw):
    return raw.replace("\\", "/")


def repo_rel(root, project_path, raw):
    candidate = (project_path.parent / raw_posix(raw)).resolve()
    try:
        return str(candidate.relative_to(root.resolve()))
    except ValueError:
        return None


def raw_from_repo(root, project_path, rel):
    rel_path = os.path.relpath(str(root / rel), str(project_path.parent))
    return rel_path.replace("/", "\\")


def expected_src_tag(rel):
    suffix = pathlib.PurePosixPath(rel).suffix
    name = pathlib.PurePosixPath(rel).name
    if suffix == ".cpp":
        return "ClCompile"
    if suffix in (".h", ".hpp", ".hh", ".inc"):
        return "ClInclude"
    if suffix == ".i" or name == "Makefile" or suffix == ".php":
        return "None"
    return "None"


def disk_src_files(root):
    return sorted(str(p.relative_to(root)) for p in (root / "src").rglob("*") if p.is_file())


def filter_for(root, project_path, raw, tag):
    rel = repo_rel(root, project_path, raw)
    if rel is None:
        return None
    if rel.startswith("src/"):
        parts = rel.split("/")
        if len(parts) == 2:
            return "src"
        return parts[1]
    if rel.startswith("winIwant/openssl-3.2.1/"):
        return "openssl\\include"
    if rel.startswith("winIwant/mysql-connector-c++/"):
        return "include\\mysql"
    if tag == "Library":
        return "lib"
    return None


def insert_into_group(text, tag, new_lines):
    """Append lines to the first ItemGroup that contains <tag Include=...>."""
    if not new_lines:
        return text
    for match in GROUP_RE.finditer(text):
        body = match.group(1)
        if not re.search(r"<" + tag + r'\s+Include="', body):
            continue
        last_nl = body.rfind("\n")
        if last_nl < 0:
            raise RuntimeError("unexpected ItemGroup layout for " + tag)
        prefix = body[:last_nl]
        suffix = body[last_nl:]
        joined = prefix + "\n" + "\n".join(new_lines) + suffix
        start = match.start(1)
        end = match.end(1)
        return text[:start] + joined + text[end:]
    # No group of that tag yet: create one before the first Import/Project end.
    block = "  <ItemGroup>\n" + "\n".join(new_lines) + "\n  </ItemGroup>\n"
    marker = "  <Import Project="
    pos = text.find(marker)
    if pos < 0:
        pos = text.rfind("</Project>")
    return text[:pos] + block + text[pos:]


def insert_filter_defs(text, filters):
    if not filters:
        return text
    lines = []
    for name in filters:
        guid = uuid.uuid5(uuid.NAMESPACE_URL, "iwant-vs-filter/" + name)
        lines.append('    <Filter Include="%s">' % name)
        lines.append("      <UniqueIdentifier>{%s}</UniqueIdentifier>" % guid)
        lines.append("    </Filter>")
    for match in GROUP_RE.finditer(text):
        body = match.group(1)
        if "<Filter Include=" not in body:
            continue
        last_nl = body.rfind("\n")
        joined = body[:last_nl] + "\n" + "\n".join(lines) + body[last_nl:]
        return text[:match.start(1)] + joined + text[match.end(1):]
    raise RuntimeError("filter definitions ItemGroup not found")


def insert_filter_items(text, new_items):
    """new_items: list of (tag, raw, filter_name)."""
    by_tag = {}
    for tag, raw, flt in new_items:
        by_tag.setdefault(tag, []).append((raw, flt))
    for tag, entries in by_tag.items():
        entries = sorted(entries, key=lambda x: x[0].lower())
        lines = []
        for raw, flt in entries:
            lines.append('    <%s Include="%s">' % (tag, raw))
            lines.append("      <Filter>%s</Filter>" % flt)
            lines.append("    </%s>" % tag)
        text = insert_into_group(text, tag, lines)
    return text


def plan_project(root, project_path, full_src):
    doc = read_doc(project_path)
    items = parse_items(doc["text"])
    existing = set()
    for tag, raw in items:
        rel = repo_rel(root, project_path, raw)
        if rel:
            existing.add(rel)
    desired = {}
    if full_src:
        for rel in disk_src_files(root):
            desired[rel] = expected_src_tag(rel)
    else:
        for rel in sorted(str(p.relative_to(root)) for p in (root / "src" / "file").rglob("*") if p.is_file()):
            desired[rel] = expected_src_tag(rel)
    missing = sorted(rel for rel in desired if rel not in existing)
    add_by_tag = {}
    for rel in missing:
        tag = desired[rel]
        raw = raw_from_repo(root, project_path, rel)
        add_by_tag.setdefault(tag, []).append((rel, raw))
    return doc, add_by_tag


def apply_project(root, project_path, full_src):
    doc, add_by_tag = plan_project(root, project_path, full_src)
    text = doc["text"]
    for tag, entries in add_by_tag.items():
        entries = sorted(entries)
        lines = ["    <%s Include=\"%s\" />" % (tag, raw) for _, raw in entries]
        text = insert_into_group(text, tag, lines)
    doc["text"] = text
    write_doc(project_path, doc)
    return sum(len(v) for v in add_by_tag.values())


def parse_filter_entries(text):
    """Return [(tag, raw, filter_or_None)] and list of (tag, raw) missing Filter."""
    entries = []
    for m in re.finditer(r"<(" + "|".join(ITEM_TAGS) + r')\s+Include="([^"]+)"\s*(/>|>(.*?)</\1>)', text, re.S):
        tag, raw, tail, body = m.group(1), m.group(2), m.group(3), m.group(4)
        flt = None
        if body is not None:
            fm = re.search(r"<Filter>([^<]*)</Filter>", body)
            if fm:
                flt = fm.group(1)
        entries.append((tag, raw, flt))
    return entries


def apply_filters(root, project_path, filters_path):
    project_text = read_doc(project_path)["text"]
    project_items = parse_items(project_text)
    project_keys = [(tag, raw) for tag, raw in project_items]
    doc = read_doc(filters_path)
    text = doc["text"]
    entries = parse_filter_entries(text)
    present = {(tag, raw) for tag, raw, _ in entries}
    defs = set(FILTER_DEF_RE.findall(text))
    missing = [(tag, raw) for tag, raw in project_keys if (tag, raw) not in present]
    new_items = []
    need_defs = set()
    for tag, raw in missing:
        flt = filter_for(root, project_path, raw, tag)
        if not flt:
            raise RuntimeError("cannot map filter for %s %s" % (tag, raw))
        new_items.append((tag, raw, flt))
        if flt not in defs:
            need_defs.add(flt)
    if new_items:
        text = insert_filter_items(text, new_items)
    if need_defs:
        text = insert_filter_defs(text, sorted(need_defs))
    doc["text"] = text
    write_doc(filters_path, doc)
    return len(new_items), sorted(need_defs)


def validate_xml(path):
    raw = path.read_bytes()
    data = raw[len(BOM):] if raw.startswith(BOM) else raw
    ET.fromstring(data.decode("utf-8"))
    return True


def check_root(root):
    errors = []
    stats = {}
    for proj_rel, filt_rel in MAIN_PROJECTS + FILE_PROJECTS:
        project_path = root / proj_rel
        filters_path = root / filt_rel
        full_src = (proj_rel, filt_rel) in MAIN_PROJECTS
        try:
            validate_xml(project_path)
            validate_xml(filters_path)
        except Exception as exc:
            errors.append("%s: invalid XML: %s" % (proj_rel, exc))
            continue
        ptext = read_doc(project_path)["text"]
        ftext = read_doc(filters_path)["text"]
        pitems = parse_items(ptext)
        fitems = parse_filter_entries(ftext)
        fdefs = set(FILTER_DEF_RE.findall(ftext))
        pset = {(tag, raw) for tag, raw in pitems}
        fset = {(tag, raw) for tag, raw, _ in fitems}
        pcounts = {}
        for tag, raw in pitems:
            pcounts[tag] = pcounts.get(tag, 0) + 1
        for tag, raw in pitems:
            rel = repo_rel(root, project_path, raw)
            if rel is None or not (root / rel).exists():
                errors.append("%s: missing file on disk: %s" % (proj_rel, raw))
        if full_src:
            disk = disk_src_files(root)
            project_rel = {}
            for tag, raw in pitems:
                rel = repo_rel(root, project_path, raw)
                if rel and rel.startswith("src/"):
                    project_rel.setdefault(rel, []).append(tag)
            for rel in disk:
                tags = project_rel.get(rel)
                if not tags:
                    errors.append("%s: src file not in project: %s" % (proj_rel, rel))
                elif len(tags) > 1:
                    errors.append("%s: duplicate project entries: %s" % (proj_rel, rel))
                elif tags[0] != expected_src_tag(rel):
                    errors.append("%s: wrong item tag for %s: %s (expected %s)" % (proj_rel, rel, tags[0], expected_src_tag(rel)))
            for rel in project_rel:
                if rel not in set(disk):
                    errors.append("%s: project src entry missing on disk: %s" % (proj_rel, rel))
            stats[proj_rel] = {"items": len(pitems), "src": len(project_rel)}
        else:
            file_disk = sorted(str(p.relative_to(root)) for p in (root / "src" / "file").rglob("*") if p.is_file())
            pset_rel = {(repo_rel(root, project_path, raw), tag) for tag, raw in pitems if repo_rel(root, project_path, raw)}
            for rel in file_disk:
                if (rel, expected_src_tag(rel)) not in pset_rel:
                    errors.append("%s: src/file file not in project: %s" % (proj_rel, rel))
            stats[proj_rel] = {"items": len(pitems), "src_file": len(file_disk)}
        for tag, raw in pitems:
            if (tag, raw) not in fset:
                errors.append("%s.filters: missing entry for %s %s" % (proj_rel, tag, raw))
        for tag, raw in fset - pset:
            errors.append("%s.filters: entry not in project: %s %s" % (filt_rel, tag, raw))
        for tag, raw, flt in fitems:
            rel = repo_rel(root, project_path, raw)
            if rel and rel.startswith("src/"):
                if not flt:
                    errors.append("%s.filters: src item has no filter: %s" % (filt_rel, raw))
                elif flt not in fdefs:
                    errors.append("%s.filters: undefined filter %s" % (filt_rel, flt))
        # duplicate project / filter entries
        if len(pset) != len(pitems):
            errors.append("%s: duplicate project items" % proj_rel)
        if len(fset) != len(fitems):
            errors.append("%s: duplicate filter items" % filt_rel)
    # keep the two full projects byte-identical
    p1 = MAIN_PROJECTS[0]
    p2 = MAIN_PROJECTS[1]
    if (root / p1[0]).exists() and (root / p2[0]).exists():
        if (root / p1[0]).read_bytes() != (root / p2[0]).read_bytes():
            errors.append("main vcxproj variants differ: %s vs %s" % (p1[0], p2[0]))
        if (root / p1[1]).read_bytes() != (root / p2[1]).read_bytes():
            errors.append("main filters variants differ: %s vs %s" % (p1[1], p2[1]))
    return errors, stats


def sync_root(root):
    report = {}
    for proj_rel, filt_rel in MAIN_PROJECTS:
        added = apply_project(root, root / proj_rel, full_src=True)
        f_added, f_defs = apply_filters(root, root / proj_rel, root / filt_rel)
        report[proj_rel] = {"added": added, "filters_added": f_added, "filters_defined": f_defs}
    for proj_rel, filt_rel in FILE_PROJECTS:
        added = apply_project(root, root / proj_rel, full_src=False)
        f_added, f_defs = apply_filters(root, root / proj_rel, root / filt_rel)
        report[proj_rel] = {"added": added, "filters_added": f_added, "filters_defined": f_defs}
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="verify without writing")
    parser.add_argument("--root", default=str(ROOT_DEFAULT), help="repository root")
    args = parser.parse_args()
    root = pathlib.Path(args.root).resolve()
    if args.check:
        errors, stats = check_root(root)
        for proj_rel, st in stats.items():
            print("vs_project %s: %s" % (proj_rel, " ".join("%s=%s" % kv for kv in st.items())))
        if errors:
            for err in errors[:50]:
                print("ERROR:", err)
            if len(errors) > 50:
                print("... %d more errors" % (len(errors) - 50))
            print("vs_project_sync=fail errors=%d" % len(errors))
            return 1
        print("vs_project_sync=ok projects=%d" % (len(stats)))
        return 0
    report = sync_root(root)
    for proj_rel, st in report.items():
        print("vs_project %s: added=%d filters_added=%d filters_defined=%s" % (
            proj_rel, st["added"], st["filters_added"], ",".join(st["filters_defined"]) or "-"))
    errors, stats = check_root(root)
    if errors:
        for err in errors[:50]:
            print("ERROR:", err)
        print("vs_project_sync=fail errors=%d" % len(errors))
        return 1
    print("vs_project_sync=ok projects=%d" % len(stats))
    return 0


if __name__ == "__main__":
    sys.exit(main())
