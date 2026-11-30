# 14 P9：CcodeRepair 修复环（风格重试）

> 前置：P8 自举（`13-p8-selfhost.md`）。本轮完成 P9：verify 失败不是终点，而是"换生成策略→重试≤2轮"。
> 验证：编译 0 warning；`smoke.ps1` **112/112 PASS**（新增 9 项 repair 断言）。

## 1. 本轮实现

| 组件 | 说明 | 文件 |
| --- | --- | --- |
| `CcodeGen.style` | 0=全括号（A）；1=按优先级最小括号（B，利用 `knowledge.precedence`） | `src/code/code_gen.{h,cpp}` |
| `CcodeRepair` | 语义门禁 → style A 生成+编译 → 失败则 style B → 重试上限 2；记录 `attempts/style` | `src/code/code_repair.{h,cpp}` |
| 动作 | `repair=BIT14`：`code repair <source> <kdb> <cpp\|py> [out]` | `code_action.h/.i` |
| 测试钩子 | `CODE_REPAIR_FORCE_FAIL_FIRST=1`：第 1 轮强制失败，验证第 2 轮成功 | 同上 |

## 2. 流程

```
semantic gate（有错 → fail reason=semantic，不生成）
  ↓
attempt1: style A（全括号）→ gen → compile
  ├─ pass → repair_result=pass attempts=1 style=A
  └─ fail
attempt2: style B（最小括号）→ gen → compile
  ├─ pass → repair_result=pass attempts=2 style=B
  └─ fail → repair_result=fail attempts=2
```

## 3. 实测

```powershell
code_cli.exe repair samples\sample.cpp knowledge\cpp.kdb cpp out.cpp
repair_result=pass attempts=1 style=A artifact=out.cpp

$env:CODE_REPAIR_FORCE_FAIL_FIRST='1'
code_cli.exe repair samples\sample.cpp knowledge\cpp.kdb cpp out.cpp
repair_attempt=1 style=A result=forced_fail
repair_result=pass attempts=2 style=B artifact=out.cpp

code_cli.exe repair samples\sem_bad.cpp knowledge\cpp.kdb cpp
... sem-error:...
repair_result=fail reason=semantic attempts=1    (exit=1)
```

## 4. 设计决定

1. **先语义后生成**：语义错误重试无意义，直接 fail（避免"假修复"）。
2. **两种生成风格是真实差异**：style A/B 输出不同（A 全括号、B 最小括号），不是空转重试。
3. **失败可审计**：`repair_attempt=<n> style=<A|B> result=...`、`repair_compile_fail/log` 保留；成功清理临时 `.o/.log`。
4. **测试钩子**：`CODE_REPAIR_FORCE_FAIL_FIRST` 仅用于验证重试路径；正常构建不设置。
5. **不破坏旧命令**：repair 只在 `argv[1]=="repair"` 时进入新路径。

## 5. 限制 / 下一步（P10）

- style B 的优先级表来自 `.kdb` 的 `operator` 行；缺优先级时回退 10。
- 当前只有 2 种风格；后续可加"类型显式化/括号最小化/语句展平"等策略。
- P10：**动作表自举（B3）**：
  - 从 `actions.kdb`（`action <word> BITn "<help>"`）生成 `code_action_gen.h/.i`；
  - 编译一个包含生成表的 dispatcher，断言行数/字段/锚点；
  - 与现有 `code_action.i` 的 15 个动作做结构比对（词/位/顺序）。
