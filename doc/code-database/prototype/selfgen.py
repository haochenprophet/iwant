#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""selfgen.py — G1 自生成原型（知识库 JSON -> iwant 风格命令代码 -> 校验 -> 编译）

定位：证明"code 知识库 + code 包"自生成闭环在数据/模板层可行。
不做：完整语法解析、语义理解、多语言代码生成（这些是 G2/G4 的目标，见 05/06 文档）。
"""
from __future__ import annotations

import argparse
import hashlib
import json
import re
import subprocess
import sys
from pathlib import Path

if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")


def load(path: Path) -> dict:
    return json.loads(path.read_text(encoding="utf-8"))


def camel(text: str) -> str:
    return "".join(part.capitalize() for part in re.split(r"[^A-Za-z0-9]+", text) if part)


def upper(name: str) -> str:
    return re.sub(r"[^A-Za-z0-9]", "_", name).upper()


def gen_worker_h(spec: dict, pkg: dict) -> str:
    guard = spec["worker_header"].replace(".", "_").upper()
    cls = spec["class"]
    ns = pkg["namespace"] + "_" + spec["command"]
    arg = spec["arg"]
    return f"""#ifndef {guard}
#define {guard}

#include "object/object.h"

namespace {ns} {{

	class {cls} : public Object
	{{
	public:
		{cls}();
		~{cls}();
		int my_init(void *p = nullptr);
		int {spec['method']}({arg['type']} {arg['name']});
	}};
}}

using namespace {ns};

#endif
"""


def gen_worker_cpp(spec: dict, pkg: dict) -> str:
    cls = spec["class"]
    arg = spec["arg"]
    return f"""#include "{spec['worker_header']}"

int {cls}::my_init(void *p)
{{
	this->name = "{cls}";
	this->alias = "{pkg['command_class'].lower()}_{spec['command']}";
	return 0;
}}

{cls}::{cls}()
{{
	this->my_init();
}}

{cls}::~{cls}()
{{
}}

int {cls}::{spec['method']}({arg['type']} {arg['name']})
{{
	if (nullptr == {arg['name']}) return -1;
	//TODO(gen): generated from knowledge; implement semantics before using.
	return 0;
}}
"""


def gen_patches(spec: dict, pkg: dict, action_value: int) -> dict:
    macro = f"FILE_{upper(spec['command'])}_HELP"
    enum_line = f"\t{spec['command']},//{action_value} auto: appended before '}};'"
    table_line = (
        f"\t{{ (int){pkg['action_class']}::none, (ACTION_T){pkg['action_enum']}::{spec['command']}, "
        f"EatcionRelation::equal, nullptr, (char *)\"{spec['command']}\", (char *){macro} }},"
    )
    help_line = f'#define {macro} "{spec["help"]}"'
    dispatch_line = (
        f"\tif (this->action == (ACTION_T){pkg['action_enum']}::{spec['command']}) "
        f"{{ {spec['class']} w; this->set_main_ret(w.{spec['method']}((char*)this->f_name.c_str())); }}"
    )
    params = "\t//no extra numeric parameters: main argument is argv[2] (f_name)"
    return {
        "enum": enum_line,
        "table": table_line,
        "help": help_line,
        "dispatch": dispatch_line,
        "params": params,
    }


def structural_checks(spec: dict, pkg: dict, action_value: int, patches: dict) -> list[str]:
    errors = []
    if action_value <= pkg["action_count"]:
        errors.append(f"action_value {action_value} <= action_count {pkg['action_count']}")
    if not re.fullmatch(r"[A-Z][A-Za-z0-9]+", spec["class"]):
        errors.append("class name must be CamelCase starting with C")
    if not spec["worker_header"].endswith(".h"):
        errors.append("worker_header must end with .h")
    if f"(char *)\"{spec['command']}\"" not in patches["table"]:
        errors.append("action table row misses command word")
    if f"FILE_{upper(spec['command'])}_HELP" not in patches["help"]:
        errors.append("help macro name mismatch")
    if f"(ACTION_T){pkg['action_enum']}::{spec['command']}" not in patches["dispatch"]:
        errors.append("dispatch branch misses action enum")
    if "this->f_name.c_str()" not in patches["dispatch"]:
        errors.append("dispatch branch misses parameter binding")
    if spec["method"] not in patches["dispatch"]:
        errors.append("dispatch branch misses worker method")
    return errors


def compile_worker(out: Path, deps: Path, stub: Path, src: Path) -> tuple[int, str]:
    cmd = [
        sys.executable, "-m", "ziglang", "c++", "-std=c++11", "-c",
        "-DWINDOWS_OS=1", "-DLINUX_OS=0",
        f"-I{stub}", f"-I{src}", "-o", str(out / "worker.o"), str(out / "worker.cpp"),
    ]
    env = dict(**__import__("os").environ)
    env["PYTHONPATH"] = str(deps)
    proc = subprocess.run(cmd, capture_output=True, text=True, env=env)
    return proc.returncode, (proc.stdout + proc.stderr).strip()


def run(args: argparse.Namespace) -> int:
    knowledge = load(Path(args.knowledge))
    spec = load(Path(args.spec))
    pkg = knowledge["packages"].get(spec["package"])
    if not pkg:
        print(f"FAIL unknown package: {spec['package']}")
        return 1

    action_value = pkg["action_count"] + 1
    patches = gen_patches(spec, pkg, action_value)
    out = Path(args.out)
    out.mkdir(parents=True, exist_ok=True)

    files = {}
    files["worker.h"] = gen_worker_h(spec, pkg)
    files["worker.cpp"] = gen_worker_cpp(spec, pkg)
    files["patch_enum.txt"] = patches["enum"] + "\n"
    files["patch_table.txt"] = patches["table"] + "\n"
    files["patch_help.txt"] = patches["help"] + "\n"
    files["patch_dispatch.txt"] = patches["dispatch"] + "\n"
    files["patch_params.txt"] = patches["params"] + "\n"
    # 生成到 spec 指定的工作头文件位置，文件名必须与 spec.worker_header 一致
    files[spec["worker_header"]] = files["worker.h"]
    for name, body in files.items():
        (out / name).write_text(body, encoding="utf-8", newline="\n")

    errors = structural_checks(spec, pkg, action_value, patches)
    manifest = {
        "generator": "selfgen.py G1",
        "knowledge_version": knowledge.get("version"),
        "package": spec["package"],
        "command": spec["command"],
        "action_enum": pkg["action_enum"],
        "action_value": action_value,
        "class": spec["class"],
        "files": {name: hashlib.sha256(body.encode()).hexdigest()[:16] for name, body in files.items()},
        "checks": {"errors": errors, "ok": not errors},
    }
    (out / "manifest.json").write_text(json.dumps(manifest, ensure_ascii=False, indent=2), encoding="utf-8")

    if errors:
        print("STRUCT FAIL")
        for err in errors:
            print("  - " + err)
        return 1
    print(f"STRUCT PASS package={spec['package']} command={spec['command']} action={action_value} class={spec['class']}")

    if args.compile:
        deps = Path(args.deps)
        stub = Path(args.stub)
        src = Path(args.src)
        code, output = compile_worker(out, deps, stub, src)
        if code != 0:
            print("COMPILE FAIL")
            print(output)
            return 1
        print(f"COMPILE PASS {spec['worker_header']} (stub Object, C++11)")
    print(f"OUTPUT {out}")
    return 0


def main() -> int:
    here = Path(__file__).resolve().parent
    parser = argparse.ArgumentParser(description="iwant G1 self-generation prototype")
    parser.add_argument("--knowledge", default=str(here / "knowledge.json"))
    parser.add_argument("--spec", required=True)
    parser.add_argument("--out", required=True)
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--compile", action="store_true")
    parser.add_argument("--deps", default=str(here.parents[2] / "ai" / "file-class" / "tools" / "deps"))
    parser.add_argument("--stub", default=str(here.parents[2] / "ai" / "file-class" / "validation" / "stub"))
    parser.add_argument("--src", default=str(here.parents[2] / "src"))
    args = parser.parse_args()
    return run(args)


if __name__ == "__main__":
    sys.exit(main())
