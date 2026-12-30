#!/usr/bin/env python3
"""Coverage matrix checker / doc generator for the tree package (round 17).

Data source: ai/tree-class/tree_matrix.json
Generated doc: doc/tree/05-coverage-matrix.md
Checks: source files/classes/methods, CLI action table, VS project counts,
codebase-map fields, validation numbers across docs/AGENTS/README, and that
the generated coverage doc is up to date.

Usage:
  python3 ai/tree-class/tools/tree_matrix.py --check
  python3 ai/tree-class/tools/tree_matrix.py --write-doc
"""
import glob
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
SRC = os.path.join(ROOT, "src", "tree")
MATRIX = os.path.join(ROOT, "ai", "tree-class", "tree_matrix.json")
DOC05 = os.path.join(ROOT, "doc", "tree", "05-coverage-matrix.md")
ERRORS = []


def fail(msg):
    ERRORS.append(msg)


def read(rel):
    with open(os.path.join(ROOT, rel), encoding="utf-8", errors="replace") as f:
        return f.read()


def extract_algo_methods():
    text = read("src/tree/tree_algo.h")
    return re.findall(r"static\s+[^;{}()\n]+?\b(\w+)\s*\([^;{]*\)\s*;", text)


def extract_generic_methods():
    text = read("src/tree/tree_generic.h")
    names = re.findall(r"static\s+[^;{}()\n]+?\b(\w+)\s*\([^;{]*\)\s*;", text)
    seen = set()
    out = []
    for name in names:
        if name not in seen:
            seen.add(name)
            out.append(name)
    return out


def parse_cli():
    header = read("src/tree/tree_action.h")
    table = read("src/tree/tree_action.i")
    actions = [name for name, _ in re.findall(r"^\s*(\w+)\s*=\s*1ull\s*<<\s*(\d+),", header, re.M)]
    helps = re.findall(r"#define\s+(TREE_\w+_HELP)\s+", header)
    words = re.findall(r'\(char \*\)"([^"]+)"\s*,\s*\(char \*\)TREE_\w+_HELP', table)
    return actions, helps, words, table


def generate_doc(m):
    c = m["counts"]
    lines = []
    a = lines.append
    a("# 05 Tree 能力覆盖矩阵")
    a("")
    a("> 自动生成：`python3 ai/tree-class/tools/tree_matrix.py --write-doc`（数据源 `ai/tree-class/tree_matrix.json`，快照 %s）。" % m["snapshot"])
    a("> 手工修改请改 JSON；`--check` 会校验本文件与源码、文档、VS 工程、codebase-map 计数一致。总览见 01–07，KB 47。")
    a("")
    a("## 1. 规模与计数")
    a("")
    a("| 项 | 值 |")
    a("| --- | ---: |")
    rows = [
        ("`src/tree` 文件", "%d `.cpp` + %d `.h` + %d `.i`" % (c["cpp"], c["h"], c["i"])),
        ("`src/tree` 行数", "{:,}".format(c["lines"])),
        ("组件数", c["components"]),
        ("`Ctree_algo` 方法", c["algo_methods"]),
        ("`Ctree_generic` 方法（唯一名）", c["generic_methods"]),
        ("CLI actions / words / HELP", "%d / %d / %d" % (c["cli_actions"], c["cli_words"], c["cli_help_macros"])),
        ("团队 harness 断言", "{:,}".format(c["harness_assertions"])),
        ("真实头检查", "%d 个 cpp（build %d sources）" % (c["real_headers"], c["build_sources"])),
        ("CLI 黑盒检查", c["cli_checks"]),
        ("Fuzz（普通 / ASan）", "%d / %d" % (c["fuzz_normal"], c["fuzz_asan"])),
        ("Bench（检查 / n / 总耗时）", "%d / %d / %s ms" % (c["bench_checks"], c["bench_n"], c["bench_total_ms"])),
        ("严格告警加固文件", c["hardening_files"]),
        ("VS 主工程 items / src", "%d / %d（ClCompile %d / ClInclude %d / None %d）" % (c["vs_items"], c["vs_src"], c["vs_clcompile"], c["vs_clinclude"], c["vs_none"])),
        ("codebase-map", "%d packages / %d files / %d lines / %d class_decls / %d action_rows / %d docs" % (c["codebase_packages"], c["codebase_files"], c["codebase_lines"], c["codebase_class_decls"], c["codebase_action_rows"], c["codebase_docs"])),
    ]
    for k, v in rows:
        a("| %s | %s |" % (k, v))
    a("")
    a("## 2. 组件覆盖（%d 个组件，覆盖全部 `src/tree` 文件）" % len(m["components"]))
    a("")
    a("| 组件 | 类别 | 文件 | 类 | 说明 | 文档 |")
    a("| --- | --- | --- | --- | --- | --- |")
    for comp in m["components"]:
        a("| `%s` | %s | %s | %s | %s | %s |" % (
            comp["name"], comp["kind"],
            ", ".join("`%s`" % f for f in comp["files"]),
            ", ".join("`%s`" % x for x in comp.get("classes", [])) or "—",
            comp["summary"],
            ", ".join(comp.get("docs", [])) or "—"))
    a("")
    a("## 3. `Ctree_algo` 方法（%d 个）" % len(m["algo_methods"]))
    a("")
    a(", ".join("`%s`" % x for x in m["algo_methods"]))
    a("")
    a("## 3.1 `Ctree_generic` 方法（%d 个唯一名，含重载）" % len(m["generic_methods"]))
    a("")
    a(", ".join("`%s`" % x for x in m["generic_methods"]))
    a("")
    a("## 4. CLI 动作表（%d actions / %d words）" % (len(m["cli"]["actions"]), len(m["cli"]["words"])))
    a("")
    a("- actions（`TreeAtcion`）：" + ", ".join("`%s`" % x for x in m["cli"]["actions"]))
    a("- words（`tree_action[]`）：" + ", ".join("`%s`" % x for x in m["cli"]["words"]))
    a("- 表：`%s`（全零锚点行，`TREE_ACTION_COUNT`）；`demo` 自检 checks=%d。" % (m["cli"]["table"], m["cli"]["demo_checks"]))
    a("- 说明：%s" % m["cli"]["notes"])
    a("")
    a("## 5. 验证门禁与结果")
    a("")
    a("| 门禁 | 命令 | 结果 |")
    a("| --- | --- | --- |")
    for v in m["validation"]:
        a("| %s | `%s` | %s |" % (v["gate"], v["cmd"], v["result"]))
    a("")
    a("## 6. 独立压力测试（agent，/tmp，未入库）")
    a("")
    a("| 结构/类 | 独立检查量 |")
    a("| --- | --- |")
    for k in sorted(m["standalone"].keys()):
        a("| %s | %s |" % (k, m["standalone"][k]))
    a("")
    a("## 7. 已知边界与限制")
    a("")
    for lim in m["limits"]:
        a("- " + lim)
    a("")
    a("## 8. 一致性门禁")
    a("")
    for k, v in sorted(m["gates"].items()):
        if isinstance(v, list):
            for x in v:
                a("- `%s`" % x)
        else:
            a("- `%s`（%s）" % (v, k))
    a("")
    return "\n".join(lines)


def check_source(m):
    c = m["counts"]
    all_files = sorted(os.path.basename(p) for p in glob.glob(os.path.join(SRC, "*")) if os.path.isfile(p))
    cpp_files = sorted(f for f in all_files if f.endswith(".cpp"))
    h_files = sorted(f for f in all_files if f.endswith(".h"))
    i_files = sorted(f for f in all_files if f.endswith(".i"))
    if len(cpp_files) != c["cpp"]:
        fail("cpp count: matrix %d actual %d" % (c["cpp"], len(cpp_files)))
    if len(h_files) != c["h"]:
        fail("h count: matrix %d actual %d" % (c["h"], len(h_files)))
    if len(i_files) != c["i"]:
        fail("i count: matrix %d actual %d" % (c["i"], len(i_files)))
    actual_lines = 0
    for f in all_files:
        with open(os.path.join(SRC, f), encoding="utf-8", errors="replace") as fh:
            actual_lines += len(fh.read().splitlines())
    if actual_lines != c["lines"]:
        fail("lines: matrix %d actual %d" % (c["lines"], actual_lines))
    listed = []
    for comp in m["components"]:
        for f in comp["files"]:
            listed.append(f)
            if not os.path.exists(os.path.join(SRC, f)):
                fail("component %s: missing file %s" % (comp["name"], f))
            text = ""
            for ff in comp["files"]:
                p = os.path.join(SRC, ff)
                if os.path.exists(p):
                    text += read("src/tree/" + ff)
            for cls in comp.get("classes", []):
                if not re.search(r"\bclass\s+" + re.escape(cls) + r"\b", text):
                    fail("component %s: class %s not found in its files" % (comp["name"], cls))
    if len(listed) != len(set(listed)):
        dups = sorted({x for x in listed if listed.count(x) > 1})
        fail("duplicate component files: %s" % dups)
    if sorted(listed) != all_files:
        fail("component file coverage mismatch: missing=%s extra=%s" % (
            sorted(set(all_files) - set(listed)), sorted(set(listed) - set(all_files))))
    if len(m["components"]) != c["components"]:
        fail("components count mismatch")
    if len(m.get("limits", [])) < 24:
        fail("limits review incomplete: %d < 24" % len(m.get("limits", [])))
    methods = extract_algo_methods()
    if methods != m["algo_methods"]:
        fail("algo methods mismatch: matrix=%d actual=%d" % (len(m["algo_methods"]), len(methods)))
    if len(methods) != c["algo_methods"]:
        fail("algo method count mismatch")
    gmethods = extract_generic_methods()
    if gmethods != m["generic_methods"]:
        fail("generic methods mismatch: matrix=%s actual=%s" % (m.get("generic_methods"), gmethods))
    if len(gmethods) != c["generic_methods"]:
        fail("generic method count mismatch")
    actions, helps, words, table = parse_cli()
    if actions != m["cli"]["actions"]:
        fail("CLI actions mismatch")
    if words != m["cli"]["words"]:
        fail("CLI words mismatch")
    if helps != m["cli"]["help_macros"]:
        fail("CLI help macros mismatch")
    if len(actions) != c["cli_actions"] or len(words) != c["cli_words"] or len(helps) != c["cli_help_macros"]:
        fail("CLI count mismatch")
    if len(words) != len(set(words)):
        fail("duplicate CLI words")
    if "TREE_ACTION_COUNT" not in table:
        fail("TREE_ACTION_COUNT missing")
    if not re.search(r"\{\s*0\s*,\s*0\s*,\s*EatcionRelation::none\s*,\s*nullptr\s*,\s*nullptr\s*,\s*nullptr\s*\}", table):
        fail("action table anchor missing")
    impl = read("src/tree/tree.cpp")
    for act in actions:
        if ("TreeAtcion::" + act) not in impl:
            fail("do_action missing reference: %s" % act)
    if ("checks == %d" % m["cli"]["demo_checks"]) not in impl:
        fail("demo checks count mismatch (expected checks == %d)" % m["cli"]["demo_checks"])
    # VS project counts (parsed directly from the main project)
    vcx = read("winIwant/winIwant/winIwant.vcxproj")
    inv = re.findall(r'<(?:ClCompile|ClInclude|None|Text|ResourceCompile|CustomBuild|Library)\s+Include="([^"]+)"', vcx)
    vs_items = len(inv)
    vs_src = sum(1 for x in inv if x.startswith("..\\..\\src\\"))
    if vs_items != c["vs_items"] or vs_src != c["vs_src"]:
        fail("VS counts: matrix %d/%d actual %d/%d" % (c["vs_items"], c["vs_src"], vs_items, vs_src))
    tags = {}
    for tag in ("ClCompile", "ClInclude", "None"):
        tags[tag] = len(re.findall(r"<" + tag + r"\s+Include=\"", vcx))
    if tags["ClCompile"] != c["vs_clcompile"] or tags["ClInclude"] != c["vs_clinclude"] or tags["None"] != c["vs_none"]:
        fail("VS tag counts: matrix %s actual %s" % (
            (c["vs_clcompile"], c["vs_clinclude"], c["vs_none"]), (tags["ClCompile"], tags["ClInclude"], tags["None"])))


def check_docs(m):
    c = m["counts"]
    def must(rel, needles):
        text = read(rel)
        for n in needles:
            if n not in text:
                fail("%s: missing %r" % (rel, n))
    must("doc/tree/01-tree-algorithm-library.md", [
        "TREE_ALGO pass=68077 fail=0", "real_headers=ok files=29", "68,077", "27,030",
        "actions=33 words=35", "TREE_CLI pass=393", "TREE_BENCH pass=219", "n=50000",
        "hardening_check=ok files=29", "05-coverage-matrix.md", "07-generic-payload.md",
        "TREE_PAYLOAD pass=710", "TREE_GENERIC pass=925", "TREE_PAYLOAD_FUZZ pass=95520", "TREE_EXAMPLE pass=28", "generic_check.py", "examples_check.py", "tree_generic", "generic_payload_demo.cpp",
    ])
    must("doc/tree/02-tree-cli.md", [
        "demo=ok checks=23", "TREE_CLI pass=393", "TREE_ALGO pass=68077", "real_headers=ok files=29",
        "commands=88", "tree-db/2", "custom.point", "udata.int",
    ])
    must("doc/tree/04-validation-and-fuzz.md", [
        "TREE_FUZZ normal pass=28260 fail=0", "TREE_FUZZ asan pass=7644 fail=0",
        "TREE_BENCH pass=219", "n=50000", "payload_family", "payload_map", "template_map", "generic_payload_ops", "payload_codec_db", "hardening_check=ok files=29",
        "TREE_ALGO pass=68077", "TREE_CLI pass=393", "68,077",
        "TREE_PAYLOAD pass=710", "TREE_GENERIC pass=925", "TREE_PAYLOAD_FUZZ pass=95520", "TREE_EXAMPLE pass=28", "TREE_ROBUSTNESS pass=692", "robustness_check.py", "08-error-audit-and-optimization.md", "payload_fuzz_check.py", "examples_check.py", "generic_payload_demo.cpp", "generic_check.py", "tree_generic",
    ])
    must("ai/kb/47-tree-algorithm-library.md", [
        "TREE_ALGO pass=68077", "real_headers=ok files=29", "TREE_BENCH pass=219",
        "hardening_check=ok files=29", "27,030", "07-generic-payload.md",
    ])
    must("AGENTS.md", [
        "68,077", "TREE_ALGO pass=68077", "real_headers=ok files=29", "TREE_CLI pass=393",
        "28,260/7,644", "bench 219 checks at n=50k", "strict-hardening 29 files", "7643 items / 7486",
        "actions=33 words=35", "tree_matrix.py --check", "objective_check.py", "checks=704", "payload_fuzz_check.py", "TREE_PAYLOAD_FUZZ pass=95520", "examples_check.py", "TREE_EXAMPLE pass=28", "robustness_check.py", "TREE_ROBUSTNESS pass=692",
        "doc/tree/06-audit-report.md", "doc/tree/07-generic-payload.md", "payload_check.py", "generic_check.py", "tree_payload payload", "tree_generic",
    ])
    must("ai/tree-class/README.md", [
        "68,077", "TREE_ALGO pass=68077", "real_headers=ok files=29", "TREE_CLI pass=393",
        "TREE_BENCH pass=219", "hardening_check=ok files=29", "actions=33 words=35",
        "TREE_PAYLOAD pass=710", "TREE_GENERIC pass=925", "TREE_PAYLOAD_FUZZ pass=95520", "TREE_EXAMPLE pass=28", "TREE_ROBUSTNESS pass=692", "examples_check.py", "07-generic-payload.md", "08-error-audit-and-optimization.md", "generic_check.py", "robustness_check.py",
    ])
    must("ai/kb/README.md", ["68,077", "7,486", "7,643", "doc/tree/05-coverage-matrix.md", "doc/tree/07-generic-payload.md"])
    must("ai/README.md", ["68,077", "28,260", "7,644"])
    must("doc/winIwant/01-vs-project-sync.md", ["7,643", "7,486", "3,671", "3,872", "**95**"])
    must("ai/kb/45-vs-project-sync.md", ["7,643", "7,486", "3,671", "3,872", "95"])
    must("doc/tree/08-error-audit-and-optimization.md", [
        "O18", "O19", "O20", "24 条", "TREE_ROBUSTNESS pass=692",
        "TREE_FUZZ normal pass=28260", "TREE_FUZZ asan pass=7644", "win_branch=ok",
        "checks=704", "A/B",
    ])
    must("doc/tree/07-generic-payload.md", ["tree_payload", "TREE_PAYLOAD pass=710", "TreePayloadKind", "Ctree_generic", "TREE_GENERIC pass=925", "TreeMatchFlags", "rooted_isomorphic", "content_hash", "max_path_sum", "fold_path", "tree-codec/2", "decode_v2", "tree-db/2", "deserialize_auto", "get-payload", "set-payload", "find-payload", "custom.point", "Ctree_map", "Ctree_payload_map", "begin", "lower_bound", "range_count", "map_values", "prune_clone", "zip_values", "canonical_hash", "walk_objects", "udata_type_count", "make_owned_object", "TREE_PAYLOAD_FUZZ", "TREE_EXAMPLE pass=28", "generic_payload_demo.cpp"])
    # codebase-map cross-check
    try:
        cm = json.loads(read("ai/kb/codebase-map.json"))
    except Exception as e:
        fail("codebase-map.json unreadable: %s" % e)
        return
    space = cm.get("space", {})
    expected = {
        "action_rows": c["codebase_action_rows"],
        "cpp_h_files": c["codebase_files"],
        "cpp_h_lines": c["codebase_lines"],
        "object_class_declarations": c["codebase_class_decls"],
    }
    for k, v in expected.items():
        if space.get(k) != v:
            fail("codebase-map %s: matrix %s actual %s" % (k, v, space.get(k)))
    pkgs = space.get("package_names", [])
    if len(pkgs) != c["codebase_packages"]:
        fail("codebase-map packages: matrix %d actual %d" % (c["codebase_packages"], len(pkgs)))
    docs = cm.get("knowledge", {}).get("doc_markdown", 0)
    doc_count = docs if isinstance(docs, int) else len(docs)
    if doc_count != c["codebase_docs"]:
        fail("codebase-map doc_markdown: matrix %d actual %d" % (c["codebase_docs"], doc_count))
    # doc 05 freshness
    generated = generate_doc(m)
    if not os.path.exists(DOC05):
        fail("missing doc/tree/05-coverage-matrix.md (run --write-doc)")
    else:
        with open(DOC05, encoding="utf-8") as f:
            if f.read() != generated:
                fail("doc/tree/05-coverage-matrix.md is stale (run --write-doc)")
    for d in m["docs"]:
        if not os.path.exists(os.path.join(ROOT, d)):
            fail("listed doc missing: %s" % d)


def main():
    argv = sys.argv[1:]
    try:
        with open(MATRIX, encoding="utf-8") as f:
            m = json.load(f)
    except Exception as e:
        print("error: cannot read matrix: %s" % e)
        return 2
    if "--write-doc" in argv:
        with open(DOC05, "w", encoding="utf-8", newline="\n") as f:
            f.write(generate_doc(m))
        print("coverage doc written:", DOC05)
        return 0
    check_source(m)
    check_docs(m)
    if ERRORS:
        for e in ERRORS:
            print("error: " + e)
        print("tree_matrix=fail errors=%d" % len(ERRORS))
        return 1
    c = m["counts"]
    print("tree_matrix=ok files=%d components=%d algo=%d cli=%d/%d docs=ok vs=%d/%d errors=0" % (
        c["cpp"], c["components"], c["algo_methods"], c["cli_actions"], c["cli_words"],
        c["vs_items"], c["vs_src"]))
    return 0


if __name__ == "__main__":
    sys.exit(main())
