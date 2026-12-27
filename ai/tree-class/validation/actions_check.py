#!/usr/bin/env python3
"""Static checks for the Ctree action table (round 11).

Checks BITn enum values, unique command words, HELP macros, table/enum
consistency, anchor row, COUNT macro, and that do_action references every
table action.  No C++ toolchain needed.
"""
import pathlib
import re
import sys

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parent.parent.parent
SRC = ROOT / "src" / "tree"
ERRORS = []


def fail(msg):
    ERRORS.append(msg)


def main():
    header = (SRC / "tree_action.h").read_text(encoding="utf-8")
    table = (SRC / "tree_action.i").read_text(encoding="utf-8")
    impl = (SRC / "tree.cpp").read_text(encoding="utf-8")

    # ---- enum bits ----
    bits = {}
    for name, bit in re.findall(r"^\s*(\w+)\s*=\s*1ull\s*<<\s*(\d+),", header, re.M):
        bit = int(bit)
        if not (0 <= bit < 64):
            fail("bit out of range: %s=%d" % (name, bit))
        if bit in bits.values():
            fail("duplicate bit %d" % bit)
        bits[name] = bit
    if "none = 0" not in header:
        fail("enum has no 'none = 0'")
    if not bits:
        fail("no BITn enum values found")

    # ---- help macros ----
    helps = set(re.findall(r"#define\s+(TREE_\w+_HELP)\s+", header))
    if not helps:
        fail("no TREE_*_HELP macros")

    # ---- table rows ----
    row_re = re.compile(
        r'\{\s*\(int\)TreeAtcionClass::(\w+)\s*,\s*\(ACTION_T\)TreeAtcion::(\w+)\s*,'
        r'\s*EatcionRelation::(\w+)\s*,\s*nullptr\s*,\s*\(char \*\)"([^"]+)"\s*,'
        r'\s*\(char \*\)(\w+)\s*\}')
    rows = row_re.findall(table)
    if not rows:
        fail("no action rows parsed")
    words = []
    used_actions = set()
    for cls, action, relation, word, help_name in rows:
        words.append(word)
        used_actions.add(action)
        if action not in bits:
            fail("row action not in enum: %s" % action)
        if help_name not in helps:
            fail("row help macro missing: %s (%s)" % (help_name, word))
        if relation != "equal":
            fail("row relation is not equal: %s" % word)
        if not re.fullmatch(r"-{0,2}[a-z0-9][a-z0-9-]*", word):
            fail("bad command word: %r" % word)
    if len(words) != len(set(words)):
        dup = sorted({w for w in words if words.count(w) > 1})
        fail("duplicate command words: %s" % dup)
    for action in bits:
        if action == "none":
            continue
        if action not in used_actions:
            fail("enum action has no table row: %s" % action)
        if ("TreeAtcion::" + action) not in impl:
            fail("do_action does not reference: %s" % action)

    # ---- anchor + COUNT ----
    anchor_re = re.compile(r"\{\s*0\s*,\s*0\s*,\s*EatcionRelation::none\s*,\s*nullptr\s*,\s*nullptr\s*,\s*nullptr\s*\}")
    anchors = [m.start() for m in anchor_re.finditer(table)]
    if len(anchors) != 1:
        fail("expected exactly one anchor row, found %d" % len(anchors))
    elif table.find("};\n", anchors[0]) == -1:
        fail("anchor is not the last row before the array end")
    if "TREE_ACTION_COUNT" not in table:
        fail("TREE_ACTION_COUNT macro missing")

    if ERRORS:
        for e in ERRORS:
            print("error: " + e)
        print("actions_check=fail errors=%d actions=%d words=%d" % (len(ERRORS), len(bits), len(words)))
        return 1
    print("actions_check=ok actions=%d words=%d errors=0" % (len(bits), len(words)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
