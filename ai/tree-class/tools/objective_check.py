#!/usr/bin/env python3
"""Objective audit for the tree 20-round campaign (round 19).

Verifies that every requested deliverable exists, is wired into the package and
validation/docs/gates, and that PROGRESS tracks all 20 rounds.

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
        "doc/tree/demo/expected_output.txt",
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

    # 6) Matrix + demo/golden consistency.
    matrix = read("ai/tree-class/tree_matrix.json")
    for needle in ('"cli_actions": 33', '"cli_words": 35', '"harness_assertions": 68077',
                   '"cli_checks": 303', '"fuzz_normal": 21810', '"fuzz_asan": 5876',
                   '"bench_checks": 219', '"hardening_files": 10', '"demo_commands": 52'):
        check(needle in matrix, "matrix missing count %r" % needle)
    golden = read("doc/tree/demo/expected_output.txt")
    check("tree demo: PASS commands=52" in golden and "demo=ok checks=23" in golden,
          "golden transcript summary missing")
    check("demo_check.py" in read("doc/tree/02-tree-cli.md") and
          "run_demo.sh" in read("doc/tree/02-tree-cli.md"), "doc 02 missing demo references")

    # 7) Campaign objective phrases present in audit doc.
    audit = read("doc/tree/06-audit-report.md") if exists("doc/tree/06-audit-report.md") else ""
    for phrase in ("Red-Black", "B-tree", "B+", "Treap", "Splay", "LCA", "HLD", "Link-Cut",
                   "序列化", "Ctree_db", "CLI", "fuzz", "ASan", "PROGRESS"):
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
