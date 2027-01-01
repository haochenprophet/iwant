#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Generate doc/libc-class/04-coverage-matrix.md from libc_matrix.json."""
from __future__ import annotations

import argparse
import json
import sys
from collections import Counter
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
MATRIX = ROOT / "ai" / "libc-class" / "libc_matrix.json"
OUT = ROOT / "doc" / "libc-class" / "04-coverage-matrix.md"
PKG_ORDER = ("cstdio", "cstdlib", "ctime", "ctype", "string", "wchar", "math")


def render(data):
    c = data["counts"]
    lines = []
    lines.append("# 04 超级 libc 覆盖矩阵（WIP，R3 生成）")
    lines.append("")
    lines.append("> 生成器：`ai/libc-class/tools/gen_libc_registry.py` + `gen_libc_report.py`；数据：[`data/libc_matrix.json`](data/libc_matrix.json) 与 [`ai/libc-class/libc_matrix.json`](../../ai/libc-class/libc_matrix.json)。")
    lines.append("> 口径：7 个 wrapper 包的全部 `static *_c` 方法逐方法统计；一个方法可对应一个 C 名/别名（math 的 f/l 方法名单独成别名）。")
    lines.append("")
    lines.append("## 1. 总计")
    lines.append("")
    lines.append("| 指标 | 数值 |")
    lines.append("| --- | ---: |")
    lines.append("| wrapper 方法数 | %d |" % c["methods"])
    lines.append("| 可链接（有 `C<Class>::<name>_c` 定义） | %d |" % c["linkable"])
    lines.append("| 自动绑定 thunk（生成） | %d |" % c["auto"])
    lines.append("| 手写 native 方法登记 | %d（native 签名 %d；strtol 族/abs 含重载） |" % (c["manual"], c["native_signatures"]))
    lines.append("| 仅描述（descriptor, thunk=nullptr） | %d |" % c["descriptor"])
    lines.append("| 可调用签名（auto + native） | **%d**（%d auto + %d native） |" % (c["bound_signatures"], c["auto"], c["native_signatures"]))
    lines.append("| 唯一重名 | `abs`（cstdlib int + math real；native 处理） |")
    lines.append("")
    lines.append("目标（R3–R8）：≥200 可调用签名、348/348 方法可 `describe`、全部 f/l 方法名可按别名解析（已实现：auto 中包含 math f/l 变体）。R4 新增 `printf` 引擎与 `sprintf/snprintf/asprintf/format` 适配绑定；R7 补全 math f/l 并加 CLI；R8 加 fuzz/bench。")
    lines.append("")
    lines.append("## 2. 按包")
    lines.append("")
    lines.append("| 包 | 方法 | 自动 | 手写 | 仅描述 | 说明 |")
    lines.append("| --- | ---: | ---: | ---: | ---: | --- |")
    notes = {
        "cstdio": "stdio 流/格式化/句柄；R5 接入核心子集，其余描述待 native",
        "cstdlib": "malloc/calloc/realloc/free、strtol 族 native；qsort/bsearch/div/exit 等留描述/策略",
        "ctime": "clock/difftime auto；time/strftime/gmtime 等指针/结构体留 native R5",
        "ctype": "窄/宽分类与转换全 auto（含 wctype/wctrans/tow*）",
        "string": "纯比较/长度 auto；拷贝与查找 native；strtok/strxfrm 等留描述",
        "wchar": "宽字符串/IO 暂为描述；R5+ 评估 UTF-8/wide 适配",
        "math": "全部标量方法 auto（含 fpclassify/signbit 取宽重载、f/l 别名）；out-param 与 abs 手写/描述",
    }
    for pkg in PKG_ORDER:
        v = c["by_package"].get(pkg, {})
        lines.append("| %s | %d | %d | %d | %d | %s |" % (
            pkg, v.get("total", 0), v.get("auto", 0), v.get("manual", 0), v.get("descriptor", 0), notes[pkg]))
    lines.append("")
    lines.append("## 3. 自动绑定规则")
    lines.append("")
    lines.append("- 参数仅允许标量（int/uint/long/long long/size_t/double/float/long double/wint_t/wctype_t/wctrans_t/time_t/clock_t）与 `const char*`；返回值仅允许标量或 `void`；排除变参、指针出参、结构体、回调、FILE*。")
    lines.append("- 同类型空间重载去重：`float/double/long double` 都映射 `libc_real`，`fpclassify/signbit` 仅保留 `long double` 重载（宽化安全），窄重载降为描述；`abs` 由 native 处理。")
    lines.append("- `NO_AUTO`（进程/退出/环境/危险 I/O/不安全函数）永不自动绑定；必须 native + 策略或保持描述。")
    lines.append("- 链接性检查允许 `C:: method` 空白；R3 修复 6 个缺 `C::` 的 math 文件后 linkable=348/348。")
    lines.append("")
    lines.append("## 4. 仅描述（descriptor）原因分布")
    lines.append("")
    reasons = Counter(x["reason"] for x in data["items"] if x["binding"] == "descriptor")
    lines.append("| 原因 | 数量 |")
    lines.append("| --- | ---: |")
    for k, v in reasons.most_common():
        lines.append("| %s | %d |" % (k, v))
    lines.append("")
    lines.append("## 5. 主要手写签名（R3）")
    lines.append("")
    lines.append("- 字符串/内存：`strlen`、`memcpy`、`memmove`、`memset`、`memcmp`、`memchr`、`strcpy`、`strncpy`、`strcat`、`strncat`、`strchr`、`strrchr`、`strstr`、`strpbrk`、`strerror`。")
    lines.append("- 转换：`strtol/strtoul/strtoll/strtoull/strtod/strtof/strtold`（endptr→`outputs[0]`；strtol 族带 base 重载）。")
    lines.append("- 资源：`malloc/calloc/realloc/free`（内存句柄）、`fopen/fclose`（FILE 句柄）；`ClibcHandles` 防复用/析构清理。")
    lines.append("- 样例保留：`printf`（R4 已替换为 `ClibcFormat` 引擎）、`sprintf/snprintf/asprintf/format`（适配返回字符串）、`abs` int/real。")
    lines.append("")
    lines.append("## 6. 未覆盖/后续")
    lines.append("")
    lines.append("- R4：`ClibcFormat` 完整 printf（`*`/位置/长度/`%a`/`%n` 策略/预算/截断）与 `ClibcScan`（sscanf 核心 + 差分）已实现；`printf/sprintf/snprintf/asprintf/format` 已接引擎。")
    lines.append("- R5：FILE 读取/写入/定位/行 I/O、内存句柄 `memcpy` 重载、`remove/rename`、`getenv`、time 格式化。")
    lines.append("- R5+：wchar 宽字符适配、qsort/bsearch 回调、div/struct 返回、locale/环境/进程策略。")
    lines.append("- 全部 descriptor 保持 `describe/list` 可自省；`find` 不会解析到未绑定签名。")
    lines.append("")
    return "\n".join(lines)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--check", action="store_true")
    args = ap.parse_args()
    data = json.loads(MATRIX.read_text(encoding="utf-8"))
    text = render(data)
    if args.check:
        cur = OUT.read_text(encoding="utf-8") if OUT.is_file() else ""
        if cur != text:
            print("STALE: %s" % OUT, file=sys.stderr)
            return 1
        print("libc_report check: ok")
        return 0
    OUT.write_text(text, encoding="utf-8", newline="\n")
    print("wrote %s" % OUT.relative_to(ROOT))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
