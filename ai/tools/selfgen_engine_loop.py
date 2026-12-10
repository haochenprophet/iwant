#!/usr/bin/env python3
"""selfgen_engine_loop.py -- self-generation loop on the REAL Cclass engine.

Pipeline per stage:
  1. generate  : ai/class-class/validation/class_gen.exe reads template_spec files
                 and writes <class>.h/.cpp (Cclass::create_spec, real C++ engine);
  2. compile   : Zig clang + minimal Object stub compiles generated sources + test;
  3. run       : generated-class assertions run;
  4. record    : ai/class-class/selfgen_history.json.

Stages increase capability (fields -> methods -> inline bodies), matching the
"generation -> verification -> next increment" integral loop from KB35.

Usage: python ai/tools/selfgen_engine_loop.py
"""
import json
import os
import pathlib
import re
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent.parent
GEN = ROOT / "ai" / "class-class" / "validation" / "class_gen.exe"
SPECS = ROOT / "ai" / "template-library" / "specs"
DEPS = ROOT / "ai" / "file-class" / "tools" / "deps"
STUB = ROOT / "ai" / "iwant-class" / "validation" / "stub"
STUB_IMPL = ROOT / "ai" / "iwant-class" / "validation" / "stub_impl.cpp"
HISTORY = ROOT / "ai" / "class-class" / "selfgen_history.json"

STAGES = [
    {
        "name": "fields",
        "specs": ["selfgen_stage1.spec"],
        "classes": ["selfgen_box"],
        "body": [
            '\tCselfgen_box box;',
            '\tcheck("box size", box.my_size() > 0);',
            '\tcheck("box alias", box.alias == "selfgen_box");',
        ],
    },
    {
        "name": "methods",
        "specs": ["selfgen_stage1.spec", "selfgen_stage2.spec"],
        "classes": ["selfgen_box", "selfgen_time"],
        "body": [
            '\tCselfgen_box box;',
            '\tcheck("box size", box.my_size() > 0);',
            '\tCselfgen_time tm;',
            '\tcheck("time advance", tm.advance(5) == 5 && tm.tick == 5);',
        ],
    },
    {
        "name": "inline-bodies",
        "specs": ["selfgen_stage1.spec", "selfgen_stage2.spec", "selfgen_stage3.spec"],
        "classes": ["selfgen_box", "selfgen_time", "selfgen_task"],
        "body": [
            '\tCselfgen_box box;',
            '\tcheck("box size", box.my_size() > 0);',
            '\tCselfgen_time tm;',
            '\tcheck("time advance", tm.advance(5) == 5);',
            '\tCselfgen_task task;',
            '\tcheck("task score", task.score(2) == 2);',
        ],
    },
    {
        "name": "edge-cases",
        "specs": ["selfgen_stage4.spec"],
        "classes": ["selfgen_edge"],
        "body": [
            '\tCselfgen_edge edge;',
            '\tcheck("edge size", edge.my_size() > 0);',
            '\tcheck("edge alias", edge.alias == "selfgen_edge");',
            '\tcheck("edge default arg", edge.add(1) == 0);',
        ],
    },
]


def run(cmd, cwd, env=None):
    return subprocess.run(cmd, cwd=str(cwd), env=env, capture_output=True,
                          text=True, timeout=300)


def compile_generated(stage_dir, classes, body):
    test = stage_dir / "selfgen_test.cpp"
    lines = ["#include <cstdio>", ""]
    lines += ['#include "%s.h"' % c for c in classes]
    lines += ["", "static int pass=0, fail=0;",
              'static void check(const char* n, bool ok) { if (ok) { ++pass; printf("PASS  %s\\n", n); } else { ++fail; printf("FAIL  %s\\n", n); } }',
              "", "int main()", "{"] + body + [
              '\tprintf("SELFGEN pass=%d fail=%d\\n", pass, fail);',
              "\treturn fail == 0 ? 0 : 1;", "}", ""]
    test.write_text("\n".join(lines), encoding="utf-8")
    exe = stage_dir / "selfgen_test.exe"
    sources = sorted(stage_dir.glob("*.cpp"))
    cmd = [sys.executable, "-m", "ziglang", "c++", "-std=c++11", "-O1", "-g0",
           "-Wall", "-Wextra", "-Wno-unused-parameter", "-D_CRT_SECURE_NO_WARNINGS",
           "-DWINDOWS_OS=1", "-DLINUX_OS=0", "-DUNICODE", "-D_UNICODE",
           "-I", str(STUB), "-I", str(ROOT / "src"),
           "-o", str(exe), str(test), str(STUB_IMPL)]
    cmd += [str(p) for p in sources if p.name != test.name]
    env = dict(os.environ)
    if DEPS.exists():
        env["PYTHONPATH"] = str(DEPS)
    return run(cmd, stage_dir, env)


def main():
    if not GEN.exists():
        print("missing class_gen.exe; run ai/class-class/validation/build.ps1 first")
        return 2
    base = pathlib.Path(tempfile.mkdtemp(prefix="selfgen_engine_"))
    history = {"generator": "ai/tools/selfgen_engine_loop.py",
               "engine": "src/class/Cclass::create_spec (real C++)",
               "stages": []}
    ok = True
    for i, stage in enumerate(STAGES, start=1):
        stage_dir = base / ("stage%d_%s" % (i, stage["name"]))
        stage_dir.mkdir(parents=True, exist_ok=True)
        specs = [str(SPECS / s) for s in stage["specs"]]
        gen = run([str(GEN)] + specs, stage_dir)
        record = {"stage": i, "name": stage["name"], "specs": stage["specs"],
                  "generate_rc": gen.returncode,
                  "generate_log": (gen.stdout + gen.stderr)[-1200:]}
        if gen.returncode != 0:
            record.update({"build": "skip", "run": "skip", "pass": 0, "fail": -1})
            history["stages"].append(record)
            ok = False
            break
        build = compile_generated(stage_dir, stage["classes"], stage["body"])
        record["build"] = "ok" if build.returncode == 0 else "fail"
        if build.returncode != 0:
            record["build_log"] = (build.stdout + build.stderr)[-1500:]
            record.update({"run": "skip", "pass": 0, "fail": -1})
            history["stages"].append(record)
            ok = False
            break
        exe = stage_dir / "selfgen_test.exe"
        runr = run([str(exe)], stage_dir)
        m = re.search(r"SELFGEN pass=(\d+) fail=(\d+)", runr.stdout)
        record.update({"run": "ok" if runr.returncode == 0 and m else "fail",
                       "pass": int(m.group(1)) if m else 0,
                       "fail": int(m.group(2)) if m else -1,
                       "run_log": runr.stdout[-1200:]})
        history["stages"].append(record)
        print("stage %d/%s: generate=ok build=%s run=%s pass=%d fail=%d" % (
            i, stage["name"], record["build"], record["run"], record["pass"], record["fail"]))
        if record["run"] != "ok" or record["fail"] != 0:
            ok = False
            break
    history["iterations"] = len(history["stages"])
    HISTORY.parent.mkdir(parents=True, exist_ok=True)
    HISTORY.write_text(json.dumps(history, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    print("history:", HISTORY)
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
