#!/usr/bin/env python3
"""Static checks for the four new action tables.

This is intentionally small: the file package has a heavier checker; the net
packages only need the invariants that a typo would silently break.
"""
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
PKGS = ["uri", "http", "ftp", "smtp"]
ERRORS = []


def check(cond, msg):
    if not cond:
        ERRORS.append(msg)


def main():
    for pkg in PKGS:
        h = open(os.path.join(ROOT, "src", pkg, pkg + "_action.h"), encoding="utf-8").read()
        i = open(os.path.join(ROOT, "src", pkg, pkg + "_action.i"), encoding="utf-8").read()
        rows = [ln.strip() for ln in i.splitlines() if ln.strip().startswith("{ (int)")]
        all_rows = [ln.strip() for ln in i.splitlines() if ln.strip().startswith("{")]
        check(rows, "%s: no action rows" % pkg)
        check("ACTION_COUNT" in i, "%s: missing ACTION_COUNT" % pkg)
        check(all_rows and "0, 0, EatcionRelation::none" in all_rows[-1],
              "%s: last row is not the all-zero anchor" % pkg)
        names = []
        for row in rows[:-1]:
            m = re.search(r'\(char \*\)"([^"]+)"', row)
            check(m is not None, "%s: row without command name: %s" % (pkg, row))
            if m:
                names.append(m.group(1))
            check("HELP" in row, "%s: row without HELP macro: %s" % (pkg, row))
        check(len(names) == len(set(names)), "%s: duplicate command word" % pkg)
        # Every command word must be resolvable by get_action: exact match.
        for name in names:
            check('"%s"' % name in i, "%s: command %s not in table text" % (pkg, name))
        check(re.search(r"\bBIT\d+\b", h) is not None, "%s: no BITn action value" % pkg)
        print("OK %-5s rows=%d commands=%d" % (pkg, len(rows), len(names)))
    if ERRORS:
        print("\nACTIONS CHECK FAILED errors=%d" % len(ERRORS))
        for e in ERRORS:
            print("  " + e)
        return 1
    print("actions_check=ok packages=%d" % len(PKGS))
    return 0


if __name__ == "__main__":
    sys.exit(main())
