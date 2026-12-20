#!/usr/bin/env python3
"""64-bit / 32-bit portability audit for the full iwant source tree.

Checks the hard, machine-verifiable rules adopted after the 64-bit audit:

  * current file-offset / file-size hot paths use 64-bit seek APIs;
  * BIT31..BIT63 are unsigned 64-bit macro constants;
  * pointer-difference narrowing casts are gone;
  * every Linux Makefile enables LFS/time64 on 32-bit glibc;
  * the aggregate header is POSIX-includable (no backslash includes/self-include);
  * Windows x64 + Win32 project configurations carry the required macros,
    includes and platform-conditioned third-party libraries;
  * JSON payload/ACTION_T and SQL LIMIT paths preserve 64-bit integers;
  * known legacy-width call sites are reported as warnings with their scope.

Usage:
  python ai/tools/portability64_audit.py           # audit + summary
  python ai/tools/portability64_audit.py --check   # exit 1 on any hard error
"""
import argparse
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
SRC = ROOT / "src"
WIN_PROJECTS = [
    "winIwant/winIwant/winIwant.vcxproj",
    "winIwant/winIwant/winIwant-vs2022.vcxproj",
]
FILE_PROJECT = "winIwant/file/file/file.vcxproj"
CSTDIO_FSEEK = {"cstdio/fseek.cpp", "cstdio/ftell.cpp"}
SKIP_DIRS = {"debug"}


def text(rel):
    return (ROOT / rel).read_text(encoding="utf-8", errors="replace")


def walk_src():
    for path in sorted(SRC.rglob("*")):
        if not path.is_file() or path.suffix not in (".cpp", ".h", ".i", ".inc"):
            continue
        rel = path.relative_to(ROOT).as_posix()
        if any(part in SKIP_DIRS for part in path.relative_to(SRC).parts[:-1]):
            continue
        yield rel, path


def audit():
    errors = []
    warnings = []
    checks = []

    # 1. 64-bit seek in source (public C wrappers in cstdio are the only exception).
    hits = []
    for rel, path in walk_src():
        if rel in {"src/" + x for x in CSTDIO_FSEEK}:
            continue
        body = re.sub(r"//[^\n]*|/\*.*?\*/", "", path.read_text(encoding="utf-8", errors="replace"), flags=re.S)
        for m in re.finditer(r"\b(fseek|ftell)\s*\(", body):
            line = body.count("\n", 0, m.start()) + 1
            hits.append(f"{rel}:{line}: {m.group(1)}()")
    checks.append(("64-bit seek", len(hits)))
    for hit in hits:
        errors.append("legacy 32-bit seek API (use _fseeki64/fseeko): " + hit)

    # 2. BIT31..BIT63 must be unsigned 64-bit constants.
    bits = text("src/bit/bits_def.h")
    bad_bits = re.findall(r"#define\s+BIT(3[1-9]|[4-6][0-9])\s+\(1\s*<<\s*\1\)", bits)
    checks.append(("64-bit BIT macros", len(bad_bits)))
    for n in bad_bits:
        errors.append(f"src/bit/bits_def.h: BIT{n} still uses signed 1<<{n}")
    if "(1ULL<<63)" not in bits:
        errors.append("src/bit/bits_def.h: BIT63 is not defined as 1ULL<<63")

    # 3. pointer-difference narrowing cast.
    bad_diffs = []
    for rel, path in walk_src():
        body = path.read_text(encoding="utf-8", errors="replace")
        for m in re.finditer(r"\((?:int|unsigned int|short|unsigned short)\)\s*\(\s*(end|start)\s*-\s*(start|end)\s*\)", body):
            line = body.count("\n", 0, m.start()) + 1
            bad_diffs.append(f"{rel}:{line}")
    checks.append(("pointer diff casts", len(bad_diffs)))
    for hit in bad_diffs:
        errors.append("ptrdiff_t narrowed to int (use size_t/ptrdiff_t): " + hit)

    # 4. LFS/time64 in all Linux Makefiles.
    makefiles = sorted(SRC.rglob("Makefile"))
    missing_lfs = [p.relative_to(ROOT).as_posix() for p in makefiles
                   if "-D_FILE_OFFSET_BITS=64" not in p.read_text(encoding="utf-8", errors="replace")
                   or "-D_TIME_BITS=64" not in p.read_text(encoding="utf-8", errors="replace")]
    checks.append(("Linux LFS Makefiles", len(makefiles) - len(missing_lfs)))
    for f in missing_lfs:
        errors.append("32-bit Linux LFS/time64 flags missing: " + f + " (-D_FILE_OFFSET_BITS=64 -D_TIME_BITS=64)")

    # 5. Aggregate header must be POSIX includable.
    agg = text("src/all/all_h_include.h")
    backslash = [ln for ln in agg.splitlines() if re.match(r'\s*#\s*include\s+"[^"]*\\', ln)]
    self_inc = [ln for ln in agg.splitlines() if re.match(r'\s*#\s*include\s+"(?:all/)?all_h_include\.h"', ln)]
    checks.append(("aggregate header", 0 if (backslash or self_inc) else 1))
    if backslash:
        errors.append(f"src/all/all_h_include.h: {len(backslash)} backslash include path(s) break POSIX compilers")
    if self_inc:
        errors.append(f"src/all/all_h_include.h: {len(self_inc)} self-include(s)")

    # 6. Windows project configuration coverage.
    for proj in WIN_PROJECTS + [FILE_PROJECT]:
        body = text(proj)
        main = proj in WIN_PROJECTS
        for cfg in ("Debug|Win32", "Release|Win32"):
            m = re.search(r"<ItemDefinitionGroup Condition=\"'\$\(Configuration\)\|\$\(Platform\)'=='" +
                          re.escape(cfg) + r"'\">(.*?)</ItemDefinitionGroup>", body, re.S)
            block = m.group(1) if m else ""
            if not m:
                errors.append(f"{proj}: missing {cfg} configuration")
                continue
            if "_WIN32_WINNT=0x0601" not in block or "NOMINMAX" not in block:
                errors.append(f"{proj}: {cfg} missing _WIN32_WINNT/NOMINMAX")
            if "..\\..\\src" not in block and "..\\..\\..\\src" not in block:
                errors.append(f"{proj}: {cfg} missing repository-relative src include path")
            if main and "MYSQL_LIB_SUPPORT=0" not in block:
                errors.append(f"{proj}: {cfg} must set MYSQL_LIB_SUPPORT=0 (x86 MySQL client library is not shipped)")
            if main and "Ole32.lib" not in block:
                errors.append(f"{proj}: {cfg} missing Ole32.lib")
            if not main and "FILE_TEST=1" not in block:
                errors.append(f"{proj}: {cfg} missing FILE_TEST=1")
    main_body = text(WIN_PROJECTS[0])
    for lib in ("mysqlcppconn2-static.lib", "libmysql.lib", "libcrypto.lib", "libssl.lib"):
        for m in re.finditer(r'<Library Include="[^"]*' + re.escape(lib) + r'"[^>]*>', main_body):
            if 'Condition="\'$(Platform)\'==\'x64\'"' not in m.group(0):
                errors.append(f"{WIN_PROJECTS[0]}: x64-only library is not platform-conditioned: {m.group(0)}")
    checks.append(("Win32/x64 project config", 0 if not any("project" in e or "Win32" in e or "x64-only" in e for e in errors) else 1))

    # 7. 64-bit integer preservation in payload JSON / SQL LIMIT.
    json_h = text("src/object/object_json.h")
    if "is_uint" not in json_h or "strtoull" not in json_h:
        errors.append("src/object/object_json.h: unsigned 64-bit JSON integer path missing")
    if "act->is_uint" not in text("src/object/object_payload.h"):
        errors.append("src/object/object_payload.h: action not using exact integer token")
    if "long long limit" not in text("src/keywords/keyword_sql.cpp") or "strtoll" not in text("src/keywords/keyword_sql.cpp"):
        errors.append("src/keywords/keyword_sql.cpp: LIMIT must parse with strtoll/long long")
    checks.append(("payload/SQL 64-bit ints", 0 if not any("JSON" in e or "LIMIT" in e for e in errors) else 1))

    # 8. Real Object::set_main_ret ABI (path CLI returns it; stubs return int).
    if "int set_main_ret(int ret)" not in text("src/object/object.h"):
        errors.append("src/object/object.h: set_main_ret must return int (path.cpp returns it; stubs return int)")
    checks.append(("set_main_ret ABI", 0 if any("set_main_ret" in e for e in errors) else 1))

    # 9. Known legacy-width call sites: report for visibility, not hard failures.
    legacy_patterns = [
        (r"\b(long|unsigned long)\s+[A-Za-z_]\w*\s*=\s*(?:strtol|atol)\s*\(", "host-width long from strtol/atol"),
        (r"\batoi\s*\(\s*(?:this->)?row\[", "atoi on database id/length"),
        (r"\(unsigned long\)\s*[^;]*(?:\.size\(\)|offset|bytes)", "size_t/offset cast to unsigned long for %lu"),
        (r"\((int|unsigned int)\)\s*(?:this->)?(?:integral_path|values)\.size\(\)", "size() narrowed to int"),
    ]
    seen = set()
    legacy_allow = {
        "src/socket/socket_tls.cpp",  # Schannel/OpenSSL require unsigned long cbBuffer / int ssl fd
        "src/ftp/ftp_client.cpp",     # PASV octet / FTP reply codes are bounded 0..255
    }
    for rel, path in walk_src():
        if not rel.startswith("src/") or rel.startswith("src/cstdio/") or rel in legacy_allow:
            continue
        body = re.sub(r"//[^\n]*|/\*.*?\*/", "", path.read_text(encoding="utf-8", errors="replace"), flags=re.S)
        for pat, why in legacy_patterns:
            for m in re.finditer(pat, body):
                line = body.count("\n", 0, m.start()) + 1
                key = (rel, line, why)
                if key in seen:
                    continue
                seen.add(key)
                warnings.append(f"{rel}:{line}: {why}")
    checks.append(("legacy-width notes", len(seen)))

    return errors, warnings, checks


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--check", action="store_true")
    args = ap.parse_args()
    errors, warnings, checks = audit()
    for name, value in checks:
        print(f"check {name}: {value}")
    for w in warnings:
        print("WARN " + w)
    for e in errors:
        print("ERROR " + e)
    print(f"portability64: errors={len(errors)} warnings={len(warnings)} "
          f"status={'pass' if not errors else 'fail'}")
    return 0 if (not args.check or not errors) else 1


if __name__ == "__main__":
    sys.exit(main())
