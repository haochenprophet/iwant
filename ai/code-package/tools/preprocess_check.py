#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""preprocess_check.py - verify object.cpp platform guards via preprocessor output.

Uses `python -m ziglang c++ -E` with include guards pre-defined to keep output small.
With WINDOWS_OS=0, the Windows-only signal branches (SIGBREAK=21, SIGABRT_COMPAT=6 on MinGW)
must not appear; with WINDOWS_OS=1 they must appear.
"""
from __future__ import annotations

import os
import subprocess
import sys
from pathlib import Path

if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")

ROOT = Path(__file__).resolve().parents[3]
OBJ_CPP = ROOT / "src" / "object" / "object.cpp"
WINDOWS_ONLY = ("register_signal(21)", "register_signal(6)")


def preprocess(windows_os: int) -> str:
    cmd = [
        sys.executable, "-m", "ziglang", "c++", "-E",
        f"-DWINDOWS_OS={windows_os}", "-DLINUX_OS=0" if windows_os else "-DLINUX_OS=1",
        "-DALL_H_INCLUDE", "-DG_CODE_I",
        "-I", str(ROOT / "src"), "-I", str(ROOT / "src" / "object"),
        str(OBJ_CPP),
    ]
    env = dict(os.environ)
    env.setdefault("PYTHONPATH", str(ROOT / "ai" / "file-class" / "tools" / "deps"))
    proc = subprocess.run(cmd, capture_output=True, text=True, errors="replace", env=env, timeout=300)
    if proc.returncode != 0:
        raise RuntimeError(proc.stderr[:2000])
    return proc.stdout


def main() -> int:
    errors: list[str] = []
    text = OBJ_CPP.read_text(encoding="utf-8-sig", errors="replace")
    if "#ifdef WINDOWS_OS" in text:
        errors.append("object.cpp still uses #ifdef WINDOWS_OS")
    try:
        linux = preprocess(0)
        windows = preprocess(1)
    except Exception as exc:  # noqa: BLE001 - report preprocessing failure
        print(f"preprocess_error: {exc}")
        return 1
    for token in WINDOWS_ONLY:
        if token in linux:
            errors.append(f"WINDOWS_OS=0 still contains '{token}'")
        if token not in windows:
            errors.append(f"WINDOWS_OS=1 missing '{token}'")
    if errors:
        for err in errors:
            print(f"preprocess_check_error: {err}")
        return 1
    print(f"preprocess_check=ok windows_only={len(WINDOWS_ONLY)} linux_excluded=1 windows_included=1")
    return 0


if __name__ == "__main__":
    sys.exit(main())
