#!/usr/bin/env python3
"""Keep the Visual Studio projects under winIwant in sync with the source tree.

The two full-codebase projects (winIwant.vcxproj and winIwant-vs2022.vcxproj)
must list every file under src/, with matching entries in their .filters files.
The standalone file project (winIwant/file/file/file.vcxproj) only needs the
src/file package; its filters must still match its project items.
The check also guards duplicate include guards / namespace::class declarations
and duplicate ClCompile object file names (case-insensitive on Windows).

Filters mirror repository folders one-to-one (for example src/keywords becomes
filter "src\\keywords", winIwant/openssl-3.2.1/... becomes "winIwant\\openssl-3.2.1\\...",
and root-level files use filter "root"). Every project item lives in the filter
of its own folder; the filters file is rebuilt deterministically from the project.

Usage:
  python ai/tools/vs_project_sync.py          # add missing entries, rebuild filters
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
ROOT_FILTER = "root"
GROUP_TAG_ORDER = ("ClCompile", "ClInclude", "None", "Text", "ResourceCompile", "CustomBuild", "Library")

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
FILTER_DEF_FULL_RE = re.compile(
    r'<Filter Include="([^"]+)">\s*<UniqueIdentifier>([^<]+)</UniqueIdentifier>')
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
        # Always return POSIX separators: check_root compares these with
        # "src/" prefixes and with disk_src_files(); on Windows str(Path)
        # would use backslashes and make every file look missing.
        return candidate.relative_to(root.resolve()).as_posix()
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
    return sorted(p.relative_to(root).as_posix() for p in (root / "src").rglob("*") if p.is_file())


def filter_for(root, project_path, raw):
    """Return the folder filter for an item: its directory, or 'root'."""
    rel = repo_rel(root, project_path, raw)
    if rel is None:
        return None
    folder = os.path.dirname(rel).replace("/", "\\")
    return folder if folder else ROOT_FILTER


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
        for rel in sorted(p.relative_to(root).as_posix() for p in (root / "src" / "file").rglob("*") if p.is_file()):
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
    """Return [(tag, raw, filter_or_None)]."""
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


def build_filters_text(root, project_path, project_text, old_filters_text):
    """Build the full .filters text: folders as filters, one item per folder."""
    items = parse_items(project_text)
    triples = []
    used = set()
    for tag, raw in items:
        flt = filter_for(root, project_path, raw)
        if not flt:
            raise RuntimeError("cannot map filter for %s %s" % (tag, raw))
        triples.append((tag, raw, flt))
        used.add(flt)

    old_guids = {}
    for m in FILTER_DEF_FULL_RE.finditer(old_filters_text or ""):
        old_guids[m.group(1)] = m.group(2)
    lines = ['<?xml version="1.0" encoding="utf-8"?>',
             '<Project ToolsVersion="4.0" xmlns="http://schemas.microsoft.com/developer/msbuild/2003">',
             '  <ItemGroup>']
    for name in sorted(used):
        guid = old_guids.get(name)
        if not guid:
            guid = "{%s}" % uuid.uuid5(uuid.NAMESPACE_URL, "iwant-vs-filter/" + name)
        lines.append('    <Filter Include="%s">' % name)
        lines.append('      <UniqueIdentifier>%s</UniqueIdentifier>' % guid)
        lines.append('    </Filter>')
    lines.append('  </ItemGroup>')

    for tag in GROUP_TAG_ORDER:
        entries = [(raw, flt) for t, raw, flt in triples if t == tag]
        if not entries:
            continue
        lines.append('  <ItemGroup>')
        for raw, flt in entries:
            lines.append('    <%s Include="%s">' % (tag, raw))
            lines.append('      <Filter>%s</Filter>' % flt)
            lines.append('    </%s>' % tag)
        lines.append('  </ItemGroup>')
    lines.append('</Project>')
    return "\n".join(lines), len(used)


def apply_filters(root, project_path, filters_path):
    project_text = read_doc(project_path)["text"]
    old_doc = read_doc(filters_path) if filters_path.exists() else None
    old_text = old_doc["text"] if old_doc else ""
    new_text, filter_count = build_filters_text(root, project_path, project_text, old_text)
    changed = 0
    if old_doc is None or old_doc["text"] != new_text:
        write_doc(filters_path, {"bom": True, "eol": "\r\n", "trailing": False, "text": new_text})
        changed = 1
    return changed, filter_count


def validate_xml(path):
    raw = path.read_bytes()
    data = raw[len(BOM):] if raw.startswith(BOM) else raw
    ET.fromstring(data.decode("utf-8"))
    return True


def cl_object_file_names(text):
    """Return {raw: ObjectFileName or None} for block-style ClCompile items."""
    result = {}
    for m in re.finditer(r'<ClCompile\s+Include="([^"]+)"\s*>(.*?)</ClCompile>', text, re.S):
        om = re.search(r"<ObjectFileName>([^<]+)</ObjectFileName>", m.group(2))
        result[m.group(1)] = om.group(1).strip() if om else None
    return result


def effective_object_name(raw, meta):
    base = pathlib.PurePosixPath(raw_posix(raw)).stem + ".obj"
    if meta:
        value = meta
        for token in ("$(IntDir)", "%(RelativeDir)", "%(Filename)", "%(Extension)"):
            value = value.replace(token, "")
        value = value.strip("\\/").replace("\\", "/")
        if value:
            return value.lower()
    return base.lower()


def check_source_collisions(root):
    """Check duplicate include guards and same namespace::class declarations."""
    errors = []
    guards = {}
    class_map = {}
    token_re = re.compile(r"namespace\s+(\w+)\s*\{|[Cc]lass\s+(C\w+)\s*(?::[^{]*)?\{|[{}]")
    for header in sorted((root / "src").rglob("*.h")):
        rel = str(header.relative_to(root))
        text = header.read_text(encoding="utf-8", errors="replace")
        m = re.search(r"#\s*ifndef\s+(\w+)", text)
        if m:
            guards.setdefault(m.group(1), []).append(rel)
        clean = re.sub(r"//[^\n]*", "", text)
        clean = re.sub(r"/\*.*?\*/", "", clean, flags=re.S)
        clean = re.sub(r'"(?:\\.|[^"\\])*"', '""', clean)
        stack = []
        for tm in token_re.finditer(clean):
            tok = tm.group(0)
            if tm.group(1) is not None:
                stack.append(("ns", tm.group(1)))
            elif tm.group(2) is not None:
                ns = "::".join(name for kind, name in stack if kind == "ns")
                class_map.setdefault((ns, tm.group(2)), []).append(rel)
                stack.append(("class", None))
            elif tok == "{":
                stack.append(("other", None))
            elif tok == "}" and stack:
                stack.pop()
    for guard, files in sorted(guards.items()):
        if len(files) > 1:
            errors.append("duplicate include guard %s: %s" % (guard, ", ".join(files)))
    for (ns, cls), files in sorted(class_map.items()):
        if len(files) > 1:
            errors.append("duplicate class %s::%s: %s" % (ns, cls, ", ".join(files)))
    return errors


def check_root(root):
    errors = []
    stats = {}
    errors.extend(check_source_collisions(root))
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
        fdefs = FILTER_DEF_RE.findall(ftext)
        fguids = [m.group(2) for m in FILTER_DEF_FULL_RE.finditer(ftext)]
        pset = {(tag, raw) for tag, raw in pitems}
        fset = {(tag, raw) for tag, raw, _ in fitems}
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
            file_disk = sorted(p.relative_to(root).as_posix() for p in (root / "src" / "file").rglob("*") if p.is_file())
            pset_rel = {(repo_rel(root, project_path, raw), tag) for tag, raw in pitems if repo_rel(root, project_path, raw)}
            for rel in file_disk:
                if (rel, expected_src_tag(rel)) not in pset_rel:
                    errors.append("%s: src/file file not in project: %s" % (proj_rel, rel))
            stats[proj_rel] = {"items": len(pitems), "src_file": len(file_disk)}

        expected_filters = {}
        for tag, raw in pitems:
            flt = filter_for(root, project_path, raw)
            if not flt:
                errors.append("%s: no folder filter for %s %s" % (proj_rel, tag, raw))
            else:
                expected_filters[(tag, raw)] = flt
        actual_filters = {(tag, raw): flt for tag, raw, flt in fitems}
        for key, flt in expected_filters.items():
            if key not in actual_filters:
                errors.append("%s.filters: missing entry for %s %s" % (filt_rel, key[0], key[1]))
            elif actual_filters[key] != flt:
                errors.append("%s.filters: wrong filter for %s %s: %r (expected %r)" % (
                    filt_rel, key[0], key[1], actual_filters[key], flt))
        for key in actual_filters:
            if key not in expected_filters:
                errors.append("%s.filters: entry not in project: %s %s" % (filt_rel, key[0], key[1]))
        used_filters = set(expected_filters.values())
        if len(fdefs) != len(set(fdefs)):
            errors.append("%s.filters: duplicate filter definitions" % filt_rel)
        if len(fguids) != len(set(fguids)):
            errors.append("%s.filters: duplicate filter GUIDs" % filt_rel)
        if set(fdefs) != used_filters:
            missing_defs = sorted(used_filters - set(fdefs))
            extra_defs = sorted(set(fdefs) - used_filters)
            if missing_defs:
                errors.append("%s.filters: missing filter definitions: %s" % (filt_rel, ", ".join(missing_defs)))
            if extra_defs:
                errors.append("%s.filters: unused filter definitions: %s" % (filt_rel, ", ".join(extra_defs)))
        if len(pset) != len(pitems):
            errors.append("%s: duplicate project items" % proj_rel)
        if len(fset) != len(fitems):
            errors.append("%s: duplicate filter items" % filt_rel)
        meta_map = cl_object_file_names(ptext)
        obj_map = {}
        for tag, raw in pitems:
            if tag != "ClCompile":
                continue
            obj = effective_object_name(raw, meta_map.get(raw))
            if obj in obj_map:
                errors.append("%s: duplicate object file name %r for %s and %s (set ObjectFileName)" % (
                    proj_rel, obj, obj_map[obj], raw))
            else:
                obj_map[obj] = raw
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
        rebuilt, fcount = apply_filters(root, root / proj_rel, root / filt_rel)
        report[proj_rel] = {"added": added, "filters_rebuilt": rebuilt, "filters": fcount}
    for proj_rel, filt_rel in FILE_PROJECTS:
        added = apply_project(root, root / proj_rel, full_src=False)
        rebuilt, fcount = apply_filters(root, root / proj_rel, root / filt_rel)
        report[proj_rel] = {"added": added, "filters_rebuilt": rebuilt, "filters": fcount}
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
        print("vs_project_sync=ok projects=%d" % len(stats))
        return 0
    report = sync_root(root)
    for proj_rel, st in report.items():
        print("vs_project %s: added=%d filters_rebuilt=%d filters=%d" % (
            proj_rel, st["added"], st["filters_rebuilt"], st["filters"]))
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
