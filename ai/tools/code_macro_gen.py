#!/usr/bin/env python3
"""code_macro_gen.py -- expand the extended Ccode formula macros into a package.

The formulas live in src/code/code_generate.h (same shape as the GLOBAL_* macros
in src/code/code.h).  This tool expands them with a small JSON spec:

  package, classes[{name, base, fields[{type,name}], methods[{ret,name,params,body}]}],
  actions[{word, help}]

Generated output: <pkg>.h/.cpp per class, <pkg>_all_h_include.h, <pkg>_g_code.*,
<pkg>_action.h/.i/.cpp, Makefile, <pkg>_test.cpp.

Usage:
    python ai/tools/code_macro_gen.py --out ai/code-package/artifacts/macro_demo
    python ai/tools/code_macro_gen.py --spec ai/code-package/tools/macro_spec.json \
        --out E:\\github\\iwant_tmp\\macro_demo --build
"""
import argparse
import json
import pathlib
import re
import subprocess
import sys
import hashlib

ROOT = pathlib.Path(__file__).resolve().parent.parent.parent
HEADER = ROOT / "src" / "code" / "code_generate.h"
DEFAULT_SPEC = ROOT / "ai" / "code-package" / "tools" / "macro_spec.json"
DEPS = ROOT / "ai" / "file-class" / "tools" / "deps"
STUB = ROOT / "ai" / "iwant-class" / "validation" / "stub"
STUB_IMPL = ROOT / "ai" / "iwant-class" / "validation" / "stub_impl.cpp"


def load_macros():
    text = HEADER.read_text(encoding="utf-8")
    logical = []
    acc = ""
    for line in text.splitlines():
        if line.rstrip().endswith("\\"):
            acc += line.rstrip()[:-1]
            continue
        logical.append(acc + line)
        acc = ""
    if acc:
        logical.append(acc)
    macros = {}
    for line in logical:
        m = re.match(r'#define\s+(\w+)\s+"((?:[^"\\]|\\.)*)"\s*$', line)
        if not m:
            continue
        raw = m.group(2)
        value = raw.encode("utf-8").decode("unicode_escape")
        macros[m.group(1)] = value
    return macros


def expand(macros, name, **kw):
    text = macros[name]
    for key, value in kw.items():
        text = text.replace("[%s]" % key, value)
    return text


def c_fields(fields):
    if not fields:
        return ""
    return "".join("\t\t%s %s;\n" % (f["type"], f["name"]) for f in fields)


def c_field_inits(fields):
    if not fields:
        return ""
    return "".join("\tthis->%s = %s;\n" % (f["name"], f.get("default", default_for(f["type"])))
                   for f in fields)


def default_for(ctype):
    if ctype in ("int", "long", "long long", "short", "char", "bool"):
        return "0"
    if ctype in ("double", "float"):
        return "0.0"
    if ctype == "std::string":
        return '""'
    return ""


def member_lines(classes):
    lines = []
    for c in classes:
        lines.append("\tclass C%s :public %s;\n" % (c["name"], c.get("base", "Object")))
    return "".join(lines)


def generate(spec, out):
    macros = load_macros()
    pkg = spec["package"]
    classes = spec["classes"]
    actions = spec.get("actions", [])
    out.mkdir(parents=True, exist_ok=True)
    written = []

    def write(name, text):
        path = out / name
        path.write_text(text, encoding="utf-8")
        written.append(name)

    # ---- per class .h/.cpp (CG_CLASS_H_TEMP / CG_CLASS_CPP_TEMP) ----
    for c in classes:
        tag = c["name"]
        fields = c.get("fields", [])
        methods = c.get("methods", [])
        extra_inc = ""
        if any("std::string" in f["type"] for f in fields):
            extra_inc = "#include <string>\n"
        base = c.get("base", "Object")
        members = c_fields(fields)
        funcs = "".join("\t\t%s %s(%s);\n" % (m["ret"], m["name"], m.get("params", ""))
                        for m in methods)
        h = expand(macros, "CG_CLASS_H_TEMP", tag=tag, TAG=tag.upper(),
                   base=base, members=members, funcs=funcs)
        h = h.replace('#include "object/object.h"\n',
                      '#include "object/object.h"\n' + extra_inc)
        write("%s.h" % tag, h)
        defs = []
        for m in methods:
            body = m.get("body", "return 0;")
            defs.append("%s C%s::%s(%s)\n{\n\t%s\n}\n" %
                        (m["ret"], tag, m["name"], m.get("params", ""), body))
        cpp = expand(macros, "CG_CLASS_CPP_TEMP", tag=tag, TAG=tag.upper(),
                     ctor_body=c_field_inits(fields), method_defs="\n" + "\n".join(defs))
        write("%s.cpp" % tag, cpp)

    # ---- all_h_include (CG_ALL_H_PACKAGE) ----
    includes = "".join('#include "%s.h"\n' % c["name"] for c in classes)
    includes += '#include "%s_g_code.h"\n' % pkg
    write("%s_all_h_include.h" % pkg,
          expand(macros, "CG_ALL_H_PACKAGE", PKG=pkg.upper(), includes=includes))

    # ---- g_code.h / g_code.i / g_code_func.i (CG_G_CODE_*_PACKAGE) ----
    decl = member_lines(classes)
    write("%s_g_code.h" % pkg,
          macros["CG_G_CODE_H_PACKAGE"] % (pkg.upper(), pkg.upper(), pkg, pkg))
    globals_text = "\n".join("\tC%s g_%s;" % (c["name"], c["name"]) for c in classes)
    write("%s_g_code.i" % pkg,
          macros["CG_G_CODE_I_PACKAGE"].replace("[globals]", globals_text)
          % (pkg.upper(), pkg.upper(), pkg, pkg))
    add_me = "\n".join("\tp->addMe(::g_%s.where());" % c["name"] for c in classes)
    write("%s_g_code_func.i" % pkg,
          macros["CG_G_CODE_FUNC_I_PACKAGE"].replace("[add_me]", add_me)
          % (pkg.upper(), pkg.upper(), pkg, pkg))

    # ---- action table (CG_ACTION_*_PACKAGE) ----
    if actions:
        bits = "\n".join("\t\t%s = BIT%d," % (a["word"].upper().replace("-", "_").replace(" ", "_"), i)
                         for i, a in enumerate(actions))
        write("%s_action.h" % pkg,
              expand(macros, "CG_ACTION_H_PACKAGE", pkg=pkg, PKG=pkg.upper(), action_bits=bits))
        rows = "\n".join('\t{ 0, (ACTION_T)n_%s::%s_action::%s, EatcionRelation::equal, nullptr, (char *)"%s", (char *)"%s" },'
                         % (pkg, pkg, a["word"].upper().replace("-", "_").replace(" ", "_"),
                            a["word"], a.get("help", ""))
                         for a in actions)
        write("%s_action.i" % pkg,
              expand(macros, "CG_ACTION_I_PACKAGE", pkg=pkg, PKG=pkg.upper(), action_rows=rows))
        write("%s_action.cpp" % pkg, '#include "%s_action.i"\n' % pkg)

    # ---- Makefile ----
    write("Makefile", expand(macros, "CG_MAKEFILE_PACKAGE", pkg=pkg))

    # ---- test main -------------------------------------------------------
    lines = ['#include "%s_all_h_include.h"' % pkg, "#include <cstdio>", "", "static int pass=0, fail=0;",
             "static void check(const char* n, bool ok) { if (ok) { ++pass; printf(\"PASS  %s\\n\", n); } else { ++fail; printf(\"FAIL  %s\\n\", n); } }",
             "", "int main()", "{"]
    if actions:
        lines.insert(0, '#include "%s_action.h"' % pkg)
    for c in classes:
        tag = c["name"]
        lines.append("\tC%s %s;" % (tag, tag))
        lines.append('\tcheck("%s size", %s.my_size() > 0);' % (tag, tag))
        lines.append('\tcheck("%s alias", %s.alias == "%s");' % (tag, tag, tag))
        for m in c.get("methods", []):
            args = ", ".join(m.get("test_args", [])) if m.get("test_args") else "0"
            lines.append("\t{ %s r = %s.%s(%s); check(\"%s.%s\", r == %s); }" %
                         (m["ret"], tag, m["name"], args, tag, m["name"],
                          m.get("expect", demo_expect(m))))
    for i, a in enumerate(actions):
        name = a["word"].upper().replace("-", "_").replace(" ", "_")
        lines.append('\tcheck("action %s", (int)n_%s::%s_action::%s == (1 << %d));' % (a["word"], pkg, pkg, name, i))
    lines += ['\tprintf("MACROGEN pass=%d fail=%d\\n", pass, fail);',
              "\treturn fail == 0 ? 0 : 1;", "}", ""]
    write("%s_test.cpp" % pkg, "\n".join(lines))

    # ---- report ----------------------------------------------------------
    report = {"generator": "ai/tools/code_macro_gen.py",
              "formulas": "src/code/code_generate.h",
              "package": pkg,
              "classes": [c["name"] for c in classes],
              "fields": sum(len(c.get("fields", [])) for c in classes),
              "methods": sum(len(c.get("methods", [])) for c in classes),
              "actions": len(actions),
              "files": sorted(written)}
    return report


def split_params(params):
    if not params.strip():
        return []
    return [p.strip() for p in params.split(",")]


def demo_arg(param):
    ctype = param.split()[0]
    return default_for(ctype) or "0"


def demo_expect(method):
    return "0" if method["ret"] == "int" else ("1" if method["ret"] in ("long long", "long") else "0")


def build(out):
    tests = sorted(out.glob("*_test.cpp"))
    if not tests:
        return {"build": "fail", "log": "no *_test.cpp generated"}
    test = tests[0]
    exe = out / (test.stem + ".exe")
    sources = sorted(out.glob("*.cpp"))
    cmd = [sys.executable, "-m", "ziglang", "c++", "-std=c++11", "-O1", "-g0",
           "-Wall", "-Wextra", "-Wno-unused-parameter", "-D_CRT_SECURE_NO_WARNINGS",
           "-DWINDOWS_OS=1", "-DLINUX_OS=0", "-DUNICODE", "-D_UNICODE",
           "-I", str(STUB), "-I", str(ROOT / "src"),
           "-o", str(exe), str(test),
           str(STUB_IMPL)] + [str(s) for s in sources if s.name != test.name]
    env = dict(**__import__("os").environ)
    if DEPS.exists():
        env["PYTHONPATH"] = str(DEPS)
    proc = subprocess.run(cmd, cwd=str(ROOT), env=env, capture_output=True, text=True, timeout=300)
    if proc.returncode != 0:
        return {"build": "fail", "log": (proc.stdout or "") + (proc.stderr or "")}
    run = subprocess.run([str(exe)], capture_output=True, text=True, timeout=120)
    return {"build": "ok", "run": run.stdout + run.stderr, "run_rc": run.returncode}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--spec", default=str(DEFAULT_SPEC))
    ap.add_argument("--out", default=str(ROOT / "ai" / "code-package" / "artifacts" / "macro_demo"))
    ap.add_argument("--build", action="store_true")
    ap.add_argument("--report", default=str(ROOT / "ai" / "code-package" / "macro_gen_report.json"))
    args = ap.parse_args()
    spec = json.loads(pathlib.Path(args.spec).read_text(encoding="utf-8"))
    out = pathlib.Path(args.out)
    report = generate(spec, out)
    print("generated %d files in %s" % (len(report["files"]), out))
    if args.build:
        result = build(out)
        report["validation"] = result
        print("build=%s" % result.get("build"))
        print(result.get("run", result.get("log", ""))[-500:])
    report["hashes"] = {n: hashlib.sha256((out / n).read_bytes()).hexdigest()[:12]
                        for n in report["files"]}
    pathlib.Path(args.report).write_text(json.dumps(report, ensure_ascii=False, indent=2) + "\n",
                                         encoding="utf-8")
    print("report:", args.report)
    return 0 if not args.build or report["validation"].get("run_rc") == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
