#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""capability_check.py - validate capability.json against samples and smoke labels."""
from __future__ import annotations

import json
import sys
from pathlib import Path

if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")

ROOT = Path(__file__).resolve().parents[3]
VALIDATION = ROOT / "ai" / "code-package" / "validation"
CAP = VALIDATION / "capability.json"
SMOKE = VALIDATION / "smoke.ps1"

STATUSES = {"supported", "partial", "planned"}


def main() -> int:
    try:
        data = json.loads(CAP.read_text(encoding="utf-8-sig"))
    except json.JSONDecodeError as exc:
        print(f"capability_error: invalid json: {exc}")
        return 1
    smoke_text = SMOKE.read_text(encoding="utf-8-sig", errors="replace")
    items = data.get("items", [])
    errors: list[str] = []
    counts = {"supported": 0, "partial": 0, "planned": 0}

    for item in items:
        name = item.get("construct", "<unnamed>")
        status = item.get("status", "")
        sample = item.get("sample", "")
        smoke_label = item.get("smoke", "")
        note = item.get("note", "")
        if status not in STATUSES:
            errors.append(f"{name}: unknown status '{status}'")
            continue
        counts[status] += 1
        if status == "supported":
            if not sample:
                errors.append(f"{name}: supported without sample")
            elif not (VALIDATION / sample).is_file():
                errors.append(f"{name}: sample missing: {sample}")
            if not smoke_label:
                errors.append(f"{name}: supported without smoke label")
            elif smoke_label not in smoke_text:
                errors.append(f"{name}: smoke label not found: {smoke_label}")
        else:
            if not note:
                errors.append(f"{name}: {status} requires a note")
    if errors:
        for err in errors:
            print(f"capability_error: {err}")
        print(f"capability=fail total={len(items)}")
        return 1
    print(f"capability=ok total={len(items)} supported={counts['supported']} "
          f"partial={counts['partial']} planned={counts['planned']}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
