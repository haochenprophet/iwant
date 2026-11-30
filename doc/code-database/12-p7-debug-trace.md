# 12 P7：CcodeDebug 管线 trace

> 前置：P6 verify（`11-p6-verify.md`）。本轮完成 P7：让 `lex → parse → semantic → ir → gen → verify`
> 六阶段可观测、可回放；失败即停止并标记失败阶段。
> 验证：编译 0 warning；`smoke.ps1` **90/90 PASS**（新增 15 项 debug/trace 断言）。

## 1. 本轮实现

| 组件 | 说明 | 文件 |
| --- | --- | --- |
| `CcodeDebug` | 顺序执行六阶段，记录 `stage/status/ms/detail`；可选写 trace 文件 | `src/code/code_debug.{h,cpp}` |
| 动作 | `debug=BIT12`：`code debug <source> <knowledge.kdb> <cpp\|py> [trace_file]` | `code_action.h/.i` |
| 失败语义 | 任一阶段失败立即停止，打印 `trace_result=fail stages=N`，退出 1 | 同上 |
| trace 文件 | 每行 `trace:stage=... status=... ms=... detail=...`；打印 `trace=<path>` | 同上 |

## 2. 实测

```powershell
code_cli.exe debug samples\sample.cpp knowledge\cpp.kdb cpp trace.jsonl
trace:stage=lex status=ok ms=2 tokens=50
trace:stage=parse status=ok ms=0 ast_nodes=32 parse_errors=0
trace:stage=semantic status=ok ms=1 symbols=1 sem_errors=0
trace:stage=ir status=ok ms=0 ir_nodes=31
trace:stage=gen status=ok ms=0 gen_lines=29 out=...\code_verify_....cpp
trace:stage=verify status=ok ms=... verify_exit=0
trace=...\trace.jsonl
trace_result=ok stages=6
```

失败用例：

```powershell
code_cli.exe debug samples\sem_bad.cpp knowledge\cpp.kdb cpp
trace:stage=lex status=ok ...
trace:stage=parse status=ok ...
trace:stage=semantic status=fail ... symbols=2 sem_errors=3
trace_result=fail stages=3        (exit=1)

# CODE_CC=no_such_compiler_xyz
trace:stage=verify status=fail ... verify_exit=2
trace_result=fail stages=6
```

## 3. 设计决定

1. **阶段隔离**：每阶段独立计时；`lex/parse` 复用 P2、`semantic` 复用 P4、`ir/gen` 复用 P5、`verify` 复用 P6，不重复实现。
2. **fail-fast**：任何阶段失败即停，避免在错误输入上做无意义后续阶段。
3. **trace 双通道**：stdout 即时可见；`trace_file` 可选落盘，供后续修复环/报表读取。
4. **detail 字段**：阶段关键计数（tokens/ast_nodes/symbols/sem_errors/ir_nodes/gen_lines/verify_exit），便于回归比对。
5. **退出码**：成功 0，任一阶段失败 1；与 verify/P6 保持一致。

## 4. 限制 / 下一步

- trace 是文本行格式（非严格 JSONL）；后续可加 `--json` 输出。
- 未记录每阶段 artifact 路径（gen 输出了 out，verify 输出 artifact，已在 detail/stdout）。
- **P8（自举 B1）**：
  - 新增 `CcodeSelfGen`：从词表（`.kdb`）生成 iwant 风格 `Ccode<Word>` 类（`.h/.cpp`，含 guard/namespace/my_init/TEST main）；
  - `code selfhost <words.kdb> <out_dir>`：生成 N 个类并逐个用 `CcodeProc` 调 `zig c++ -c` 编译；
  - 测试：生成 10 个类、编译 10/10 通过、结构断言（guard/namespace/my_init）；
  - 文档 `13-p8-selfhost.md`；commit/push；之后进入 P9（修复环）或 MySQL 同步（视网络/环境）。
