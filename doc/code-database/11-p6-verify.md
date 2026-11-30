# 11 P6：CcodeVerify 外部验证器（真实编译器闭环）

> 前置：P5 IR/生成（`10-p5-ir-and-codegen.md`）。本轮完成 P6：**不靠"看起来对"，用真实编译器/解释器验证**。
> 验证：编译 0 warning；`smoke.ps1` **75/75 PASS**（新增 9 项 verify 断言）。

## 1. 本轮实现

| 组件 | 说明 | 文件 |
| --- | --- | --- |
| `CcodeProc` | 无 shell 进程执行：`CreateProcessA`（Windows）/`fork+exec`（POSIX），stdout+stderr 重定向到临时文件，超时强杀 | `src/code/code_proc.{h,cpp}` |
| `CcodeVerify` | 生成临时产物 → **语义门禁** → 调编译器/解释器 → 结构化结果；超时 30s，日志截断 1 MB | `src/code/code_verify.{h,cpp}` |
| 动作 | `verify=BIT11`：`code verify <source> <knowledge.kdb> <cpp\|py>` | `code_action.h/.i` |
| 环境 | `CODE_CC`（默认 `zig c++`）、`CODE_PY`（默认 `python`）；命令按空格拆分，**不经 shell** | 同上 |

## 2. verify 流程

```
gen(source,target) → temp artifact
  ↓
semantic gate（CcodeSemantic）：有错 → fail reason=semantic（不浪费编译）
  ↓
CcodeProc::run(CODE_CC/CODE_PY, timeout=30s)
  ↓
exit=0 且未超时 → verify_result=pass
否则 → verify_result=fail + verify_log（前 1200 字符）
```

实测（`CODE_CC='python -m ziglang c++'`）：

```
$ code_cli verify samples\sample.cpp knowledge\cpp.kdb cpp
gen_target=cpp gen_lines=29 parse_errors=0 out=...\code_verify_...cpp
symbols=1 sem_errors=0
verify_result=pass exit=0 duration_ms=... artifact=...\code_verify_....cpp

$ code_cli verify samples\sample.cpp knowledge\cpp.kdb py
... verify_result=pass exit=0

$ code_cli verify samples\sem_bad.cpp knowledge\cpp.kdb cpp
... verify_result=fail reason=semantic sem_errors=3 artifact=...

$ CODE_CC=no_such_compiler_xyz code_cli verify ...
verify_result=fail reason=exec        (exit=2)
```

## 3. 设计决定

1. **禁止 `system()/popen()`**：直接 `CreateProcessA`/`execvp`，避免 shell 注入与引号问题。
2. **输出重定向到文件**而非管道：避免子进程写满管道导致死锁；读文件再截断。
3. **语义门禁前置**：语义错误直接 fail，不进入编译（省时且诊断更准确）。
4. **可配置编译器**：`CODE_CC`/`CODE_PY` 让不同机器/CI 用 g++/clang++/python3，无需改代码。
5. **失败保留产物**：`artifact` 路径打印，便于人工检查；成功时清理 `.o/.log`。
6. **退出码**：0 pass、1 fail、2 执行器启动失败（harness 原样透传）。

## 4. 测试（75 项中 verify 相关 9 项）

- cpp 正例：exit 0 + `verify_result=pass` + artifact 路径
- py 正例：exit 0 + pass
- 语义错误源：exit 1 + `reason=semantic`（编译器未启动）
- 未知目标：exit 1 + `unsupported target`
- 坏编译器：`CODE_CC` 指向不存在命令 → exit 2 + `reason=exec`

## 5. 限制 / 下一步

- 超时路径未纳入自动测试（需要可控慢命令）；POSIX 分支只保证编译，未在 Linux 运行。
- 命令按空格拆分，不支持带空格/引号的路径（后续可加引号解析）。
- P7：**修复环 + 管线调试**：
  - `CcodeRepair`：verify 失败 → 结构化诊断 → 换生成策略（≤2 轮）→ 记录 attempts；
  - `CcodeDebug`：把 lex/parse/check/ir/gen/verify 各阶段状态与耗时写成 trace，`code debug` 输出。
