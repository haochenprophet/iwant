"""Derive every src/keywords class from Ckeyword (one-time structural refactor).

Before: class Cif :public Object  +  #include "object/object.h"
After:  class Cif :public n_keyword::Ckeyword  +  #include "keyword.h"

Idempotent: verifies each file has the expected shape and reports anomalies.
"""
import os
import re
import sys

ROOT = r"E:\github\iwant\src\keywords"
BASE = "keyword.h"

INC_OLD = '#include "object/object.h"'
INC_NEW = '#include "keyword.h"'

CLASS_RE = re.compile(r"class\s+(C\w+)\s*:\s*public\s+Object\b")


def main() -> int:
    changed = 0
    already = 0
    bad = []
    for name in sorted(os.listdir(ROOT)):
        if not name.endswith(".h") or name == BASE:
            continue
        path = os.path.join(ROOT, name)
        with open(path, "r", encoding="utf-8", errors="strict", newline="") as f:
            text = f.read()
        if "n_keyword::Ckeyword" in text:
            already += 1
            continue
        if INC_OLD not in text:
            bad.append((name, "missing include"))
            continue
        if not CLASS_RE.search(text):
            bad.append((name, "missing ':public Object' class"))
            continue
        new_text = text.replace(INC_OLD, INC_NEW, 1)
        new_text = CLASS_RE.sub(r"class \1 :public n_keyword::Ckeyword", new_text, count=1)
        with open(path, "w", encoding="utf-8", newline="") as f:
            f.write(new_text)
        changed += 1
    print(f"changed={changed} already={already} bad={len(bad)}")
    for name, why in bad:
        print(f"  BAD {name}: {why}")
    return 0 if not bad else 1


if __name__ == "__main__":
    sys.exit(main())
