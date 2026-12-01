#!/usr/bin/env python3
"""capability_commands_check.py: cross-check the vcs dispatch table with capability data.

Parses `cmd == "<name>"` comparisons in src/code/code_vcs.cpp and compares the set
(help excluded) with items[construct == "vcs-object-store"].vcs_commands.
"""
import json
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[3]
SRC = ROOT / "src" / "code" / "code_vcs.cpp"
CAP = ROOT / "ai" / "code-package" / "validation" / "capability.json"


def dispatch_names(text):
    names = set(re.findall(r'cmd\s*==\s*"([a-z0-9-]+)"', text))
    names.discard("help")
    names = {n for n in names if not n.startswith("-") and n != "?"}
    return names


def capability_names():
    data = json.loads(CAP.read_text(encoding="utf-8"))
    for item in data.get("items", []):
        if item.get("construct") == "vcs-object-store":
            return set(item.get("vcs_commands", []))
    return set()


def main():
    if not SRC.exists() or not CAP.exists():
        print("capability_commands=fail reason=missing input")
        return 1
    dispatched = dispatch_names(SRC.read_text(encoding="utf-8", errors="replace"))
    listed = capability_names()
    missing = sorted(dispatched - listed)
    extra = sorted(listed - dispatched)
    if missing or extra:
        for name in missing:
            print(f"capability_commands_error: dispatch not listed: {name}")
        for name in extra:
            print(f"capability_commands_error: listed not dispatched: {name}")
        print(f"capability_commands=fail dispatched={len(dispatched)} listed={len(listed)}")
        return 1
    print(f"capability_commands=ok commands={len(dispatched)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
