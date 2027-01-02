#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Generate the super-libc wrapper bindings and catalog.

Inputs : src/{cstdio,cstdlib,ctime,ctype,string,wchar,math}/*.cpp|*.h
Outputs: src/libc/libc_auto.cpp            (generated auto thunks + catalog)
         ai/libc-class/libc_matrix.json    (machine catalog)
         doc/libc-class/data/libc_matrix.json

Auto-bound: linkable C<Class>::<name>_c methods whose parameters/return are
scalar or const char* (no pointers out, callbacks, FILE*, varargs, structs).
Manual native bindings are listed in MANUAL_BOUND and skipped here.
Everything else is emitted as a descriptor-only signature (thunk == nullptr)
so describe/list cover the complete wrapper surface.

Usage:
  python3 ai/libc-class/tools/gen_libc_registry.py [--check]
"""
from __future__ import annotations

import argparse
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
SRC = ROOT / "src"
PACKAGES = ("cstdio", "cstdlib", "ctime", "ctype", "string", "wchar", "math")
AUTO_OUT = ROOT / "src" / "libc" / "libc_auto.cpp"
MATRIX_AI = ROOT / "ai" / "libc-class" / "libc_matrix.json"
MATRIX_DOC = ROOT / "doc" / "libc-class" / "data" / "libc_matrix.json"

# Native signature count in src/libc/libc_native.cpp (strtol family has two
# overloads each; abs has int/real).  Keep in sync with libc_suite's expected
# registry total (auto + descriptors + native).
NATIVE_SIGNATURES = 75

# Aliases bound by hand in src/libc/libc_native.cpp (checked by --check as a
# sanity signal; the generator never auto-binds them).
MANUAL_BOUND = {
    "strlen", "memcpy", "printf", "abs",
    "memset", "memmove", "memcmp",
    "strcpy", "strncpy", "strcat", "strncat",
    "strchr", "strrchr", "strstr", "strpbrk", "memchr", "strerror",
    "strtol", "strtoul", "strtoll", "strtoull", "strtod", "strtof", "strtold",
    "malloc", "calloc", "realloc", "free",
    "fopen", "fclose",
    "sprintf", "snprintf", "asprintf",
    "fread", "fwrite", "fgets", "fputs", "fgetc", "fputc", "ungetc",
    "fflush", "fseek", "ftell", "rewind", "feof", "ferror", "clearerr",
    "fileno", "fprintf", "tmpfile", "remove", "rename",
    "getenv", "time", "ctime", "strftime",
}

# Never auto-bind: side effects/process/unsafe/stdio stream operations that
# need explicit policy or a native adapter (R4/R5+).
NO_AUTO = {
    "gets", "tmpnam", "system", "exit", "_Exit", "quick_exit", "abort",
    "atexit", "at_quick_exit", "remove", "rename", "perror", "puts",
    "fopen", "fdopen", "freopen", "fclose", "tmpfile", "fgetc", "fputc",
    "fgets", "fputs", "fread", "fwrite", "fflush", "fseek", "ftell",
    "rewind", "feof", "ferror", "clearerr", "fileno", "fgetpos", "fsetpos",
    "fseeko", "ftello", "ungetc", "getc", "getchar", "putc", "putchar",
    "getdelim", "getline", "getw", "putw", "getwchar", "putwchar",
}

# C type normalization (param types, names stripped).
SCALAR_PARAM = {
    "int": ("libc_int", "int", "int"),
    "unsigned int": ("libc_uint", "uint", "unsigned int"),
    "long": ("libc_int", "int", "long"),
    "long int": ("libc_int", "int", "long"),
    "unsigned long": ("libc_uint", "uint", "unsigned long"),
    "unsigned long int": ("libc_uint", "uint", "unsigned long"),
    "long long": ("libc_int", "int", "long long"),
    "long long int": ("libc_int", "int", "long long int"),
    "unsigned long long": ("libc_uint", "uint", "unsigned long long"),
    "unsigned long long int": ("libc_uint", "uint", "unsigned long long"),
    "size_t": ("libc_uint", "uint", "size_t"),
    "double": ("libc_real", "real", "double"),
    "float": ("libc_real", "real", "float"),
    "long double": ("libc_real", "real", "long double"),
    "wint_t": ("libc_int", "int", "wint_t"),
    "wctype_t": ("libc_uint", "uint", "wctype_t"),
    "wctrans_t": ("libc_uint", "uint", "wctrans_t"),
    "time_t": ("libc_int", "int", "time_t"),
    "clock_t": ("libc_int", "int", "clock_t"),
    "const char*": ("libc_string", "string", "const char *"),
    "const char *": ("libc_string", "string", "const char *"),
}
#Pointers are valid parameters (const char* accepted from string/bytes) but not
#scalar return values: pointer-returning functions are native/descriptor only.
SCALAR_RET = {k: v for k, v in SCALAR_PARAM.items() if not k.startswith("const char")}

PACKAGE_HEADER = {
    "cstdio": "stdio.h", "cstdlib": "stdlib.h", "ctime": "time.h",
    "ctype": "ctype.h", "string": "string.h", "wchar": "wchar.h",
    "math": "math.h",
}
PACKAGE_CATEGORY = {
    "cstdio": "stdio", "cstdlib": "stdlib", "ctime": "time",
    "ctype": "ctype", "string": "string", "wchar": "wchar", "math": "math",
}
WIDE_CTYPE_PREFIXES = ("isw", "tow", "wctype", "wctrans", "iswctype")
WIDE_STDIO_PREFIXES = ("fgetw", "fputw", "fw", "getw", "putw", "ungetw",
                       "sw", "vfw", "vw", "wprintf", "wscanf")

CLASS_RE = re.compile(r"int\s+(C\w+)::my_init")
ALIAS_RE = re.compile(r'this->alias\s*=\s*"([^"]+)"')
NAME_RE = re.compile(r'this->name\s*=\s*"([^"]+)"')
STATIC_RE = re.compile(r"static\s+([^;]+?)\s+(\w+_c)\s*\(([^;]*?)\)\s*;")


def norm_type(text: str) -> str:
    """Strip a trailing parameter name and normalize whitespace.

    Returns '' for (void), and the original marker for pointers/callbacks so
    callers can classify them as non-scalar.
    """
    t = " ".join(text.strip().split())
    if not t or t == "void":
        return ""
    if "(*" in t or "[" in t:
        return "callback:" + t
    # drop trailing parameter name (identifier, not a type keyword, not '*')
    toks = t.split(" ")
    KEYWORDS = {"int", "unsigned", "long", "short", "char", "double", "float",
                "void", "const", "signed", "struct", "union", "enum", "volatile"}
    if len(toks) >= 2 and re.fullmatch(r"[A-Za-z_]\w*", toks[-1]) and toks[-1] not in KEYWORDS:
        # "struct tm* name" -> last token after '*' is name; handled below
        if toks[-1] not in ("size_t", "wchar_t", "wint_t", "wctype_t", "wctrans_t",
                            "time_t", "clock_t", "FILE", "fpos_t", "va_list",
                            "div_t", "ldiv_t", "lldiv_t", "timespec", "tm"):
            toks = toks[:-1]
            t = " ".join(toks)
    # normalize pointer spacing
    t = t.replace(" *", "*")
    return t


def parse_package(pkg: str):
    entries = []
    for cpp in sorted((SRC / pkg).glob("*.cpp")):
        text = cpp.read_text(encoding="utf-8", errors="ignore")
        cm = CLASS_RE.search(text)
        am = ALIAS_RE.search(text)
        nm = NAME_RE.search(text)
        hdr = cpp.with_suffix(".h")
        if not (cm and am and hdr.is_file()):
            continue
        cls, alias = cm.group(1), am.group(1)
        htext = hdr.read_text(encoding="utf-8", errors="ignore")
        for mm in STATIC_RE.finditer(htext):
            ret_c = " ".join(mm.group(1).strip().split())
            method = mm.group(2)
            base = method[:-2]
            cname = base
            params_raw = mm.group(3).strip()
            params = [] if params_raw in ("", "void") else [p.strip() for p in params_raw.split(",")]
            entries.append({
                "package": pkg,
                "class": cls,
                "class_alias": alias,
                "file": cpp.name,
                "method": method,
                "c_name": cname,
                "alias": base if base in (alias, alias + "f", alias + "l") else base,
                "ret_c": ret_c,
                "params_raw": params_raw,
                "params_c": params,
                "variadic": "..." in params_raw,
                "linkable": False,
            })
    return entries


def mark_linkable(entries):
    for pkg in PACKAGES:
        texts = {}
        for p in (SRC / pkg).glob("*.cpp"):
            texts[p.name] = p.read_text(encoding="utf-8", errors="ignore")
        for e in entries:
            if e["package"] != pkg:
                continue
            pat = re.compile(r"\b" + re.escape(e["class"]) + r"::\s*" + re.escape(e["method"]) + r"\s*\(")
            e["linkable"] = any(pat.search(t) for t in texts.values())


def flags_for(e):
    pkg = e["package"]
    name = e["c_name"]
    f = set()
    if pkg == "math":
        f.add("pure")
    elif pkg == "ctype":
        f.update(["pure", "locale"])
        if name.startswith(WIDE_CTYPE_PREFIXES):
            f.add("wide")
    elif pkg == "string":
        if name.startswith("mem"):
            f.update(["memory", "pure"] if name in ("memcmp", "memchr") else ["memory"])
        elif name in ("strcmp", "strncmp", "strcoll", "strcspn", "strspn", "strlen",
                      "strchr", "strrchr", "strstr", "strpbrk", "strerror"):
            f.add("pure")
            if name in ("strcoll", "strxfrm", "strerror"):
                f.add("locale")
            if name == "strerror":
                f.add("stateful")
            if name == "strtok":
                f.add("stateful")
        else:
            f.update(["memory", "unsafe"])
    elif pkg == "cstdlib":
        if name in ("malloc", "calloc", "realloc", "free", "aligned_alloc"):
            f.add("memory")
        elif name in ("exit", "_Exit", "quick_exit", "abort", "atexit", "at_quick_exit", "system"):
            f.add("process")
            if name == "system":
                f.update(["env", "unsafe"])
        elif name in ("rand", "srand", "random", "srandom"):
            f.update(["stateful", "nondeterministic"])
        elif name == "getenv":
            f.add("env")
        elif name in ("mblen", "mbtowc", "wctomb", "mbstowcs", "wcstombs"):
            f.update(["stateful", "locale"])
        elif name in ("qsort", "bsearch"):
            f.add("memory")
        else:
            f.add("pure")
    elif pkg == "ctime":
        f.add("time")
        if name in ("gmtime", "localtime", "asctime", "ctime"):
            f.add("stateful")
        if name in ("strftime", "mktime"):
            f.add("locale")
        if name == "difftime":
            f.add("pure")
    elif pkg == "cstdio":
        f.add("stdio")
        if name in ("printf", "fprintf", "sprintf", "snprintf", "vprintf", "vfprintf",
                    "vsprintf", "vsnprintf", "dprintf", "vdprintf", "asprintf", "vasprintf",
                    "puts", "putchar", "putc", "fputc", "fputs", "perror"):
            f.add("io")
        if name in ("remove", "rename", "tmpfile", "tmpnam"):
            f.add("fs_write")
        if name in ("fopen", "fdopen", "freopen", "tmpfile"):
            f.add("resource")
        if name in ("gets", "tmpnam", "sprintf", "vsprintf", "scanf", "fscanf", "sscanf",
                    "vscanf", "vfscanf", "vsscanf"):
            f.add("unsafe")
        if name in ("fopen", "fdopen", "freopen", "fgetc", "fputc", "fgets", "fputs",
                    "fread", "fwrite", "fflush", "fseek", "ftell", "rewind", "feof",
                    "ferror", "clearerr", "fileno", "fgetpos", "fsetpos", "fseeko",
                    "ftello", "ungetc", "getc", "getchar", "putc", "putchar",
                    "getdelim", "getline", "getw", "putw"):
            f.update(["stateful", "io"])
        if name in ("tmpnam", "ctermid"):
            f.add("unsafe")
    elif pkg == "wchar":
        f.add("wide")
        if name.startswith("wcs") or name.startswith("wmem"):
            f.add("memory")
        if name in ("wcscoll", "wcsxfrm"):
            f.add("locale")
    # pointer out params imply out flag
    if any(p.strip() and not p.strip().startswith("const ") and "*" in p and "(*" not in p
           for p in e["params_c"]):
        f.add("out")
    if e["variadic"]:
        f.add("variadic")
    for k in ("unsafe", "deprecated"):
        if name in ("gets", "tmpnam"):
            f.add(k)
    return f


def header_for(e):
    pkg, name = e["package"], e["c_name"]
    if pkg == "ctype" and name.startswith(WIDE_CTYPE_PREFIXES):
        return "wctype.h"
    if pkg == "string" and name.startswith("mem"):
        return "string.h"
    if pkg == "cstdio" and name.startswith(WIDE_STDIO_PREFIXES):
        return "wchar.h"
    return PACKAGE_HEADER[pkg]


def category_for(e):
    pkg, name = e["package"], e["c_name"]
    if pkg == "string":
        return "memory" if name.startswith("mem") else "string"
    if pkg == "ctype":
        return "wide_ctype" if name.startswith(WIDE_CTYPE_PREFIXES) else "ctype"
    if pkg == "cstdio" and name.startswith(WIDE_STDIO_PREFIXES):
        return "wide_stdio"
    return PACKAGE_CATEGORY[pkg]


TYPE_TOKENS = {
    "int": "int", "unsigned": "unsigned int", "long": "long", "long long": "long long int",
    "unsigned long": "unsigned long", "unsigned long long": "unsigned long long",
    "size_t": "size_t", "double": "double", "float": "float", "long double": "long double",
    "wint_t": "wint_t", "wctype_t": "wctype_t", "wctrans_t": "wctrans_t",
    "time_t": "time_t", "clock_t": "clock_t", "const char*": "const char*",
}


def classify_param(raw: str):
    """Return (kind, ctype) where kind in scalar/string/unsupported."""
    t = norm_type(raw)
    if t == "":
        return ("void", "void")
    if t in ("const char*", "const char *"):
        return ("string", "const char*")
    if t in SCALAR_PARAM:
        return ("scalar", t)
    if "(*" in t or t.startswith("callback:") or "va_list" in t or "..." in t:
        return ("unsupported", t)
    return ("unsupported", t)


def classify_ret(raw: str):
    t = norm_type(raw)
    if t == "" or t == "void":
        return ("void", "void")
    if t in SCALAR_RET:
        return ("scalar", t)
    return ("unsupported", t)


def descriptor_type(ctype: str):
    t = ctype
    if t in SCALAR_PARAM:
        return SCALAR_PARAM[t][0]
    if "FILE*" in t:
        return "libc_handle"
    if "const char*" in t or "char*" in t:
        return "libc_string"
    if "*" in t:
        return "libc_bytes"
    return "libc_void"


def build_entries():
    entries = []
    for pkg in PACKAGES:
        entries.extend(parse_package(pkg))
    mark_linkable(entries)
    # dedupe identical (alias + normalized param C types + ret C) keeping first
    out = []
    seen = {}
    for e in entries:
        e["flags"] = flags_for(e)
        e["header"] = header_for(e)
        e["category"] = category_for(e)
        e["auto"] = False
        e["reason"] = ""
        if not e["linkable"]:
            e["reason"] = "unlinkable"
        elif e["c_name"] in MANUAL_BOUND:
            e["reason"] = "manual"
        elif e["c_name"] in NO_AUTO:
            e["reason"] = "no-auto"
        elif e["variadic"]:
            e["reason"] = "variadic"
        else:
            p_classes = [classify_param(p) for p in e["params_c"]]
            r_cls = classify_ret(e["ret_c"])
            if any(c[0] == "unsupported" for c in p_classes):
                e["reason"] = "pointer/struct/callback parameter"
            elif r_cls[0] == "unsupported":
                e["reason"] = "pointer/struct return"
            else:
                e["auto"] = True
                e["reason"] = "auto"
                e["p_kinds"] = p_classes
                e["r_kind"] = r_cls
        if e["auto"]:
            # Normalise to the typed libc parameter space: float/double/long
            # double all map to libc_real, so fpclassify/signbit overloads would
            # otherwise be indistinguishable.  Keep the widest C type; distinct
            # C names (acosf/acosl) remain separate aliases.
            ptypes = tuple(SCALAR_PARAM[c[1]][0] if c[0] in ("scalar", "string") else "libc_void"
                           for c in e["p_kinds"])
            rtype = SCALAR_PARAM[e["r_kind"][1]][0] if e["r_kind"][0] == "scalar" else "libc_void"
            key = (e["alias"], ptypes, rtype, e["variadic"])
            width = {"float": 1, "double": 2, "long double": 3}
            score = sum(width.get(c[1], 0) for c in e["p_kinds"]) + width.get(e["r_kind"][1], 0)
            if key in seen:
                prev = seen[key]
                prev_score = sum(width.get(c[1], 0) for c in prev["p_kinds"]) + width.get(prev["r_kind"][1], 0)
                if score > prev_score:
                    prev["auto"] = False
                    prev["reason"] = "duplicate (narrower width)"
                    seen[key] = e
                    e["_dedupe_score"] = score
                else:
                    e["auto"] = False
                    e["reason"] = "duplicate (narrower width)"
            else:
                seen[key] = e
        out.append(e)
    return out


def arg_expr(kind: str, ctype: str, idx: int) -> str:
    if kind == "string":
        return "s%d.c_str()" % idx
    _, _, cast = SCALAR_PARAM[ctype]
    if cast in ("double", "float", "long double"):
        return "( %s )args[%d].asReal()" % (cast, idx)
    if cast in ("unsigned int", "unsigned long", "size_t", "wctype_t", "wctrans_t"):
        return "( %s )args[%d].asUInt()" % (cast, idx)
    return "( %s )args[%d].asInt()" % (cast, idx)


def ret_expr(kind: str, ctype: str, var: str) -> str:
    if kind == "void":
        return "result.value = LibcValue();"
    _, rt, cast = SCALAR_PARAM[ctype]
    if rt == "real":
        return "result.value = LibcValue::makeReal((long double)(%s));" % var
    if rt == "uint":
        return "result.value = LibcValue::makeUInt((unsigned long long)(%s));" % var
    return "result.value = LibcValue::makeInt((long long)(%s));" % var


def c_escape(s: str) -> str:
    return s.replace("\\", "\\\\").replace('"', '\\"')


def emit_cpp(entries):
    lines = []
    lines.append("//GENERATED FILE: do not edit by hand.")
    lines.append("//Generated by ai/libc-class/tools/gen_libc_registry.py from the")
    lines.append("//wrapper catalog (343+ static _c methods).  Re-run the generator after")
    lines.append("//changing wrapper signatures or manual bindings.")
    lines.append('#include "libc.h"')
    lines.append('#include "libc_bindings.h"')
    lines.append("")
    lines.append('#include <cerrno>')
    lines.append("")
    lines.append('#include "cstdio/cstdio_all_h_include.h"')
    lines.append('#include "cstdlib/cstdlib_all_h_include.h"')
    lines.append('#include "ctime/ctime_all_h_include.h"')
    lines.append('#include "ctype/ctype_all_h_include.h"')
    lines.append('#include "string/string_all_h_include.h"')
    lines.append('#include "wchar/wchar_all_h_include.h"')
    lines.append('#include "math/math_all_h_include.h"')
    lines.append("")
    lines.append("namespace n_libc {")
    lines.append("")
    lines.append("namespace {")
    lines.append("")
    auto_entries = [e for e in entries if e["auto"]]
    desc_entries = [e for e in entries if not e["auto"] and e["reason"] != "manual"]
    for i, e in enumerate(auto_entries):
        kinds = e["p_kinds"]
        lines.append("static int thunk_auto_%d(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)" % i)
        lines.append("{")
        lines.append("\t(void)ctx;")
        if e["params_c"]:
            lines.append("\tif (args.size() != %d) return -1;" % len(e["params_c"]))
        for j, (kind, ctype) in enumerate(kinds):
            if kind == "string":
                lines.append("\tconst std::string s%d = args[%d].asString();" % (j, j))
        call_args = ", ".join(arg_expr(kind, ctype, j) for j, (kind, ctype) in enumerate(kinds))
        ret_kind, ret_c = e["r_kind"]
        if ret_kind == "void":
            lines.append("\t%s::%s(%s);" % (e["class"], e["method"], call_args))
            lines.append("\tresult.err = errno;")
            lines.append("\tresult.err_captured = true;")
            lines.append("\tresult.value = LibcValue();")
        else:
            lines.append("\t%s r = %s::%s(%s);" % (SCALAR_PARAM[ret_c][2], e["class"], e["method"], call_args))
            lines.append("\tresult.err = errno;")
            lines.append("\tresult.err_captured = true;")
            lines.append("\t" + ret_expr(ret_kind, ret_c, "r"))
        lines.append("\tresult.status = 0;")
        lines.append("\treturn 0;")
        lines.append("}")
        lines.append("")
    lines.append("} // namespace")
    lines.append("")
    # param arrays and registrations
    for i, e in enumerate(auto_entries):
        params = e["p_kinds"]
        lines.append("static const LibcParam auto_params_%d[] = {" % i)
        for j, (kind, ctype) in enumerate(params):
            ty = SCALAR_PARAM[ctype][0] if kind in ("scalar", "string") else "libc_void"
            lines.append('\t{ %s, libc_arg_in, "p%d" },' % (ty, j))
        lines.append("};")
        ret_ty = SCALAR_PARAM[e["r_kind"][1]][0] if e["r_kind"][0] == "scalar" else "libc_void"
        flags = " | ".join("libc_flag_" + f for f in sorted(e["flags"])) or "libc_flag_none"
        sm = c_escape("auto wrapper binding")
        lines.append('static const LibcSignature auto_sig_%d = { "%s", "%s", "%s", "%s", "%s", %s, %s, %d, false, %s, thunk_auto_%d, nullptr };' % (
            i, e["alias"], e["header"], e["package"], e["category"], sm, flags, ret_ty,
            len(params), ("auto_params_%d" % i) if params else "nullptr", i))
        lines.append("")
    for i, e in enumerate(desc_entries):
        params = [classify_param(p) for p in e["params_c"]]
        lines.append("static const LibcParam desc_params_%d[] = {" % i)
        for j, (kind, ctype) in enumerate(params):
            if kind == "void":
                ty = "libc_void"
            elif kind == "scalar":
                ty = SCALAR_PARAM[ctype][0]
            elif kind == "string":
                ty = "libc_string"
            else:
                ty = descriptor_type(ctype)
            lines.append('\t{ %s, libc_arg_in, "p%d" },' % (ty, j))
        lines.append("};")
        rk, rc = classify_ret(e["ret_c"])
        if rk == "scalar":
            ret_ty = SCALAR_PARAM[rc][0]
        elif rk == "void":
            ret_ty = "libc_void"
        else:
            ret_ty = descriptor_type(rc)
        flags = " | ".join("libc_flag_" + f for f in sorted(e["flags"])) or "libc_flag_none"
        sm = c_escape("descriptor: " + e["reason"])
        lines.append('static const LibcSignature desc_sig_%d = { "%s", "%s", "%s", "%s", "%s", %s, %s, %d, false, %s, nullptr };' % (
            i, e["alias"], e["header"], e["package"], e["category"], sm, flags, ret_ty,
            len(params), ("desc_params_%d" % i) if params else "nullptr"))
        lines.append("")
    lines.append("void libc_register_auto(ClibcRegistry &reg)")
    lines.append("{")
    for i, e in enumerate(auto_entries):
        lines.append("\treg.add(auto_sig_%d);" % i)
    for i, e in enumerate(desc_entries):
        lines.append("\treg.add(desc_sig_%d);" % i)
    lines.append("}")
    lines.append("")
    lines.append("} // namespace n_libc")
    lines.append("")
    return "\n".join(lines)


def build_matrix(entries):
    items = []
    for idx, e in enumerate(entries, 1):
        items.append({
            "id": "%03d" % idx,
            "package": e["package"],
            "class": e["class"],
            "method": e["method"],
            "c_name": e["c_name"],
            "alias": e["alias"],
            "header": e["header"],
            "category": e["category"],
            "ret_c": e["ret_c"],
            "params_c": e["params_c"],
            "variadic": e["variadic"],
            "linkable": e["linkable"],
            "binding": "auto" if e["auto"] else ("manual" if e["reason"] == "manual" else "descriptor"),
            "reason": e["reason"],
            "flags": sorted(e["flags"]),
        })
    by_pkg = {}
    for it in items:
        p = by_pkg.setdefault(it["package"], {"total": 0, "auto": 0, "manual": 0, "descriptor": 0})
        p["total"] += 1
        p[it["binding"]] += 1
    return {
        "version": 1,
        "generated_by": "ai/libc-class/tools/gen_libc_registry.py",
        "scope": "all static _c wrapper methods in cstdio/cstdlib/ctime/ctype/string/wchar/math",
        "counts": {
            "methods": len(items),
            "auto": sum(1 for x in items if x["binding"] == "auto"),
            "manual": sum(1 for x in items if x["binding"] == "manual"),
            "descriptor": sum(1 for x in items if x["binding"] == "descriptor"),
            "linkable": sum(1 for x in items if x["linkable"]),
            "native_signatures": NATIVE_SIGNATURES,
            "bound_signatures": sum(1 for x in items if x["binding"] == "auto") + NATIVE_SIGNATURES,
            "by_package": by_pkg,
        },
        "items": items,
    }


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--check", action="store_true")
    args = ap.parse_args()
    entries = build_entries()
    cpp = emit_cpp(entries)
    matrix = build_matrix(entries)
    rendered_matrix = json.dumps(matrix, ensure_ascii=False, indent=2) + "\n"
    if args.check:
        ok = True
        for path, content in ((AUTO_OUT, cpp), (MATRIX_AI, rendered_matrix),
                              (MATRIX_DOC, rendered_matrix)):
            cur = path.read_text(encoding="utf-8") if path.is_file() else ""
            if cur != content:
                print("STALE: %s" % path, file=sys.stderr)
                ok = False
        c = matrix["counts"]
        print("libc_registry check: methods=%d auto=%d manual=%d descriptor=%d linkable=%d" % (
            c["methods"], c["auto"], c["manual"], c["descriptor"], c["linkable"]))
        return 0 if ok else 1
    AUTO_OUT.parent.mkdir(parents=True, exist_ok=True)
    AUTO_OUT.write_text(cpp, encoding="utf-8", newline="\n")
    for path in (MATRIX_AI, MATRIX_DOC):
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(rendered_matrix, encoding="utf-8", newline="\n")
    c = matrix["counts"]
    print("wrote %s: methods=%d auto=%d manual=%d descriptor=%d linkable=%d" % (
        AUTO_OUT.relative_to(ROOT), c["methods"], c["auto"], c["manual"], c["descriptor"], c["linkable"]))
    for p, v in c["by_package"].items():
        print("  %-8s total=%d auto=%d manual=%d desc=%d" % (p, v["total"], v["auto"], v["manual"], v["descriptor"]))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
