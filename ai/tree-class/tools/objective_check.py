#!/usr/bin/env python3
"""Objective audit for the tree 20-round campaign (round 19) and the G1-G18
generic-payload extension.

Verifies that every requested deliverable exists, is wired into the package and
validation/docs/gates, that PROGRESS tracks all 20 legacy rounds plus G1-G18,
and that the G13/G16/G17 gates, boundaries and audit report are present.

Usage: python3 ai/tree-class/tools/objective_check.py
"""
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
ERRORS = []
CHECKS = 0


def check(ok, msg):
    global CHECKS
    CHECKS += 1
    if not ok:
        ERRORS.append(msg)


def read(rel):
    with open(os.path.join(ROOT, rel), encoding="utf-8", errors="replace") as f:
        return f.read()


def exists(rel):
    return os.path.exists(os.path.join(ROOT, rel))


def main():
    # 1) Required structures/classes and their files.
    classes = [
        ("Ctree_rb", "tree_rb"), ("Ctree_btree", "tree_btree"), ("Ctree_bplus", "tree_bplus"),
        ("Ctree_treap", "tree_treap"), ("Ctree_splay", "tree_splay"), ("Ctree_lca", "tree_lca"),
        ("Ctree_hld", "tree_hld"), ("Ctree_lct", "tree_lct"), ("Ctree_codec", "tree_codec"),
        ("Ctree_db", "tree_db"), ("Ctree_rmq", "tree_rmq"), ("Ctree_iso", "tree_iso"),
        ("Ctree_centroid", "tree_centroid"), ("Ctree_leftist", "tree_leftist"), ("Ctree_skew", "tree_skew"),
        ("Ctree_heap", "tree_heap"), ("Ctree_trie", "tree_trie"), ("Ctree_segment", "tree_segment"),
        ("Ctree_fenwick", "tree_fenwick"), ("Ctree_union_find", "tree_union_find"),
        ("Ctree_bst", "tree_bst"), ("Ctree_avl", "tree_avl"), ("Ctree_algo", "tree_algo"),
        ("Ctree_func", "tree_func"), ("Ctree", "tree"), ("tree_node", "tree_node"),
    ]
    for name, stem in classes:
        h = "src/tree/%s.h" % stem
        c = "src/tree/%s.cpp" % stem
        check(exists(h) and exists(c), "%s: missing %s / %s" % (name, h, c))
        text = (read(h) if exists(h) else "") + (read(c) if exists(c) else "")
        check(re.search(r"\bclass\s+" + re.escape(name) + r"\b", text) is not None,
              "%s: class declaration not found" % name)
        if stem != "tree":
            check(('"%s"' % name) in read("ai/tree-class/tree_matrix.json"),
                  "%s: not listed in coverage matrix" % name)

    # 1b) G1-G18 generic payload / generic algorithm / map classes and API.
    g_classes = [
        ("tree_payload", "tree_payload"), ("tree_payload_registry", "tree_payload"),
        ("tree_payload_codec", "tree_payload"), ("Ctree_generic", "tree_generic"),
        ("Ctree_visitor", "tree_generic"), ("Ctree_map", "tree_map"),
        ("Ctree_payload_map", "tree_map"),
    ]
    for name, stem in g_classes:
        h = "src/tree/%s.h" % stem
        c = "src/tree/%s.cpp" % stem
        check(exists(h), "%s: missing header %s" % (name, h))
        text = (read(h) if exists(h) else "") + (read(c) if exists(c) else "")
        check(re.search(r"\b(?:class|struct)\s+" + re.escape(name) + r"\b", text) is not None,
              "%s: declaration not found" % name)
    for needle in ("udata_type_count", "udata_type_is_codec_serializable", "make_owned_object",
                   "is_owned", "make_udata", "get_udata", "make_custom", "tree_payload_codec"):
        check(needle in read("src/tree/tree_payload.h"), "tree_payload.h missing " + needle)
    for needle in ("walk_objects", "visit_object", "tree_object_visit_fn", "map_values",
                   "prune_clone", "zip_values", "canonical_hash", "rooted_isomorphic", "max_path_sum"):
        check(needle in read("src/tree/tree_generic.h"), "tree_generic.h missing " + needle)
    for needle in ("Ctree_map", "Ctree_payload_map", "lower_bound", "range_count"):
        check(needle in read("src/tree/tree_map.h"), "tree_map.h missing " + needle)
    check("void" not in read("src/tree/tree_payload.cpp") or "Object" in read("src/tree/tree_payload.cpp"),
          "tree_payload.cpp Object ownership integration missing")

    # 2) CLI/action table.
    for rel in ("src/tree/tree_action.h", "src/tree/tree_action.i"):
        check(exists(rel), "missing %s" % rel)
    impl = read("src/tree/tree.cpp")
    check("int Ctree::deal_cmd(" in impl and "int Ctree::do_action(" in impl,
          "Ctree dispatch methods missing")
    table = read("src/tree/tree_action.i")
    check("TREE_ACTION_COUNT" in table and
          re.search(r"\{\s*0\s*,\s*0\s*,\s*EatcionRelation::none\s*,\s*nullptr\s*,\s*nullptr\s*,\s*nullptr\s*\}", table) is not None,
          "action table anchor/COUNT missing")
    words = re.findall(r'\(char \*\)"([^"]+)"\s*,\s*\(char \*\)TREE_\w+_HELP', table)
    required_words = ["init", "add-root", "add-child", "get", "get-payload", "update", "set-value",
                      "set-label", "set-payload", "clear-payload", "move", "remove", "roots", "children",
                      "parent", "path", "depth", "subtree", "find-label", "find-value", "find-payload",
                      "count", "validate", "dump", "export", "import", "to-codec", "from-codec", "lca",
                      "distance", "path-stats", "demo", "help"]
    for w in required_words:
        check(w in words, "CLI word missing: " + w)
    check(len(words) == 35, "CLI word count %d != 35" % len(words))
    check("checks == 23" in impl, "demo checks count missing/changed in tree.cpp")

    # 3) Validation/audit scripts.
    scripts = [
        "ai/tree-class/validation/build.py", "ai/tree-class/validation/smoke.py",
        "ai/tree-class/validation/harness_main.cpp", "ai/tree-class/validation/actions_check.py",
        "ai/tree-class/validation/cli_main.cpp", "ai/tree-class/validation/cli_smoke.py",
        "ai/tree-class/validation/fuzz_main.cpp", "ai/tree-class/validation/fuzz.py",
        "ai/tree-class/validation/bench_main.cpp", "ai/tree-class/validation/bench.py",
        "ai/tree-class/validation/hardening_check.py", "ai/tree-class/validation/demo_check.py",
        "ai/tree-class/validation/payload_main.cpp", "ai/tree-class/validation/payload_check.py",
        "ai/tree-class/validation/generic_main.cpp", "ai/tree-class/validation/generic_check.py",
        "ai/tree-class/validation/payload_fuzz_main.cpp",
        "ai/tree-class/validation/payload_fuzz_check.py",
        "ai/tree-class/validation/examples_check.py",
        "ai/tree-class/validation/robustness_main.cpp",
        "ai/tree-class/validation/robustness_check.py",
        "ai/tree-class/examples/generic_payload_demo.cpp",
        "ai/tree-class/tools/tree_matrix.py", "ai/tree-class/tools/objective_check.py",
        "ai/tree-class/tree_matrix.json",
    ]
    for rel in scripts:
        check(exists(rel), "missing validation/tool: " + rel)

    # 4) Docs / KB / demo / progress.
    docs = [
        "doc/tree/01-tree-algorithm-library.md", "doc/tree/02-tree-cli.md",
        "doc/tree/03-tree-advanced-algorithms.md", "doc/tree/04-validation-and-fuzz.md",
        "doc/tree/05-coverage-matrix.md", "doc/tree/06-audit-report.md",
        "ai/kb/47-tree-algorithm-library.md", "ai/tree-class/README.md",
        "ai/tree-class/PROGRESS.md", "doc/tree/demo/run_demo.sh",
        "doc/tree/demo/expected_output.txt", "doc/tree/07-generic-payload.md",
        "ai/tree-class/examples/generic_payload_demo.cpp",
    ]
    for rel in docs:
        check(exists(rel), "missing doc: " + rel)
    check("doc/tree/06-audit-report.md" in read("AGENTS.md") and
          "objective_check.py" in read("AGENTS.md"), "AGENTS missing audit report/objective gate")

    # 5) PROGRESS: 20 round rows, keywords, and round log headings.
    progress = read("ai/tree-class/PROGRESS.md")
    rows = re.findall(r"^\|\s*(\d+)\s*\|\s*(.*?)\s*\|\s*(done|in progress|pending)\s*\|\s*$", progress, re.M)
    by_round = {int(n): (target, status) for n, target, status in rows}
    check(len(by_round) == 20, "PROGRESS round plan rows: %d != 20" % len(by_round))
    keywords = {
        1: "Red-Black", 2: "B-tree", 3: "B+", 4: "Treap", 5: "Splay", 6: "LCA", 7: "Heavy-Light",
        8: "Link-Cut", 9: "serialization", 10: "Ctree_db", 11: "CLI", 12: "demo", 13: "RMQ",
        14: "leftist", 15: "fuzz", 16: "hardening", 17: "coverage matrix", 18: "demo",
        19: "audit", 20: "Final",
    }
    for r in range(1, 21):
        target, status = by_round.get(r, ("", ""))
        check(target != "", "PROGRESS row %d missing" % r)
        kw = keywords[r]
        check(kw.lower() in target.lower(), "PROGRESS row %d lacks keyword %r" % (r, kw))
        if r <= 19:
            check(status == "done", "PROGRESS round %d status=%r (expected done)" % (r, status))
        else:
            check(status in ("pending", "done"), "PROGRESS round 20 status=%r" % status)
    for r in range(1, 20):
        check(re.search(r"^### Round %d\b" % r, progress, re.M) is not None,
              "PROGRESS round %d log heading missing" % r)
    for needle in ("Round 15", "Round 16", "Round 17", "Round 18", "Round 19"):
        check(needle in progress, "PROGRESS missing " + needle)
    grows = re.findall(r"^\|\s*G(\d+)\s*\|\s*(.*?)\s*\|\s*(done|in progress|pending)\s*\|\s*$", progress, re.M)
    gby = {int(n): (target, status) for n, target, status in grows}
    check(len(gby) == 20, "PROGRESS G rows: %d != 20" % len(gby))
    for r in range(1, 21):
        target, status = gby.get(r, ("", ""))
        check(target != "" and status == "done", "PROGRESS G%d target/status=%r" % (r, status))
    for r in range(1, 21):
        check(re.search(r"^### Round G%d\b" % r, progress, re.M) is not None,
              "PROGRESS G%d log heading missing" % r)

    # 6) Matrix + demo/golden consistency.
    matrix = read("ai/tree-class/tree_matrix.json")
    for needle in ('"cli_actions": 33', '"cli_words": 35', '"harness_assertions": 68077',
                   '"cli_checks": 393', '"fuzz_normal": 21810', '"fuzz_asan": 5876',
                   '"bench_checks": 219', '"hardening_files": 11', '"demo_commands": 88'):
        check(needle in matrix, "matrix missing count %r" % needle)
    import json as _json
    try:
        mjson = _json.loads(matrix)
    except Exception as e:
        mjson = {}
        check(False, "matrix JSON unreadable: %s" % e)
    mc = mjson.get("counts", {})
    for key, val in (("lines", 26885), ("components", 29), ("algo_methods", 36),
                     ("generic_methods", 40), ("payload_checks", 710),
                     ("generic_checks", 925), ("payload_fuzz_checks", 95520),
                     ("payload_fuzz_asan_checks", 15234), ("example_checks", 28),
                     ("example_steps", 27), ("hardening_files", 11), ("demo_lines", 189)):
        check(mc.get(key) == val, "matrix count %s=%r != %r" % (key, mc.get(key), val))
    comps = mjson.get("components", [])
    check(len(comps) == 29, "matrix components=%d != 29" % len(comps))
    cnames = set(c.get("name", "") for c in comps)
    for name in ("tree_payload", "Ctree_generic", "Ctree_map"):
        check(name in cnames, "matrix missing component " + name)
    for comp in comps:
        for rel in comp.get("files", []):
            check(exists("src/tree/" + rel), "matrix component %s missing file %s" % (comp.get("name"), rel))
    vgates = set(v.get("gate", "") for v in mjson.get("validation", []))
    for gate in ("smoke.py", "actions_check.py", "cli_smoke.py", "fuzz.py", "bench.py",
                 "hardening_check.py", "demo_check.py", "payload_check.py",
                 "generic_check.py", "payload_fuzz_check.py", "examples_check.py",
                 "robustness_check.py", "objective_check.py"):
        check(gate in vgates, "matrix validation missing gate " + gate)
    gates = mjson.get("gates", {})
    for key in ("matrix", "audit", "payload", "generic", "payload_fuzz", "examples"):
        check(key in gates, "matrix gates missing " + key)
    check(len(mjson.get("limits", [])) >= 16, "matrix limits review incomplete")
    golden = read("doc/tree/demo/expected_output.txt")
    check("tree demo: PASS commands=88" in golden and "demo=ok checks=23" in golden,
          "golden transcript summary missing")
    check("demo_check.py" in read("doc/tree/02-tree-cli.md") and
          "run_demo.sh" in read("doc/tree/02-tree-cli.md"), "doc 02 missing demo references")

    # 6b) G13-G18 gates/docs/KB/README consistency.
    needles_all = ("TREE_PAYLOAD pass=710", "TREE_GENERIC pass=925",
                   "TREE_PAYLOAD_FUZZ pass=95520", "TREE_EXAMPLE pass=28",
                   "TREE_BENCH pass=219", "hardening_check=ok files=11")
    for rel in ("doc/tree/01-tree-algorithm-library.md", "doc/tree/04-validation-and-fuzz.md",
                "doc/tree/06-audit-report.md", "doc/tree/07-generic-payload.md",
                "ai/kb/47-tree-algorithm-library.md", "ai/tree-class/README.md",
                "AGENTS.md"):
        text = read(rel)
        for needle in needles_all:
            check(needle in text, "%s missing %r" % (rel, needle))
        check("payload_fuzz_check.py" in text, "%s missing payload_fuzz gate" % rel)
        check("examples_check.py" in text, "%s missing examples gate" % rel)
        check("robustness_check.py" in text, "%s missing robustness gate" % rel)
    for rel in ("doc/tree/02-tree-cli.md", "doc/tree/04-validation-and-fuzz.md",
                "doc/tree/06-audit-report.md", "doc/tree/07-generic-payload.md",
                "ai/kb/47-tree-algorithm-library.md", "ai/tree-class/README.md",
                "AGENTS.md"):
        text = read(rel)
        check("88" in text and "189" in text and "payload" in text.lower(),
              "%s missing G17 demo payload round-trip counts" % rel)
    check("commands=88" in read("doc/tree/02-tree-cli.md") and
          "commands=88" in read("doc/tree/06-audit-report.md"),
          "doc02/doc06 missing commands=88")
    doc07 = read("doc/tree/07-generic-payload.md")
    for needle in ("generic_payload_demo.cpp", "TREE_EXAMPLE pass=28", "walk_objects",
                   "make_owned_object", "udata_type_count", "Ctree_payload_map",
                   "tree-codec/2", "tree-db/2", "G18", "边界复核"):
        check(needle in doc07, "doc07 missing G-level phrase %r" % needle)
    for rel in ("doc/tree/04-validation-and-fuzz.md", "AGENTS.md"):
        check("generic_payload_demo.cpp" in read(rel), "%s missing example path" % rel)
    # Edge/limits review markers (G18).
    for needle in ("已知边界", "insert_or_assign", "walk_enter_leave", "线程安全",
                   "严格弱序", "Udata", "异常", "walk_objects", "tree_payload_codec",
                   "运行时负载"):
        check(needle in doc07, "doc07 boundaries review missing %r" % needle)
    check("边界复核" in read("ai/tree-class/tree_matrix.json"),
          "matrix limits not refreshed for G18")
    check("G18" in read("doc/tree/06-audit-report.md"), "audit report not refreshed for G18")
    audit_tail = read("doc/tree/06-audit-report.md")
    check("G19" in audit_tail and "G20" in audit_tail,
          "audit report missing G19/G20 closeout")
    check("收尾" in audit_tail and "最终" in audit_tail,
          "audit report missing final closeout wording")

    # 7) Campaign objective phrases present in audit doc.
    audit = read("doc/tree/06-audit-report.md") if exists("doc/tree/06-audit-report.md") else ""
    for phrase in ("Red-Black", "B-tree", "B+", "Treap", "Splay", "LCA", "HLD", "Link-Cut",
                   "序列化", "Ctree_db", "CLI", "fuzz", "ASan", "PROGRESS",
                   "G1", "G16", "G17", "G18", "G19", "G20", "TREE_PAYLOAD_FUZZ", "TREE_EXAMPLE",
                   "payload_fuzz", "examples_check", "walk_objects", "Udata",
                   "Ctree_generic", "Ctree_map", "26,885", "commands=88", "219", "11 文件"):
        check(phrase in audit, "audit report missing %r" % phrase)
    check("tree_objective" in audit or "objective_check" in audit, "audit report missing gate result")

    if ERRORS:
        for e in ERRORS:
            print("error: " + e)
        print("tree_objective=fail errors=%d checks=%d" % (len(ERRORS), CHECKS))
        return 1
    print("tree_objective=ok checks=%d rounds=20 errors=0" % CHECKS)
    return 0


if __name__ == "__main__":
    sys.exit(main())
