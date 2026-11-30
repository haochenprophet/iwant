# 42 P40：C-like switch / case / default

> 前置：P39 多行括号（`41-p39-multiline-parens.md`）。维护轮补齐分支语句。
> 验证：编译 0 warning；`smoke.ps1` **303/303 PASS**。

## 1. 本轮实现

| 内容 | 说明 | 文件 |
| --- | --- | --- |
| 语法 | `switch (expr) { case <expr>: stmt* (default: stmt*)? }` → `Switch` + `Case` + `Default` | `src/code/code_parser.cpp` |
| 知识 | `cpp.kdb` 增加 `switch/case/default`（关键字 18→21） | `knowledge/cpp.kdb` |
| IR | `ir:switch` / `ir:case` / `ir:default` | `code_ir.cpp` |
| 生成 C++ | 原生 `switch (x) { case 1: ... break; default: ... }`（编译通过） | `code_gen.cpp` |
| Python 边界 | `gen py` 遇到 Switch → **明确报错** `switch is not supported for py target`，退出 1 | 同上 |
| 样例 | `switch.cpp`（case 1/2/default + break + return） | `validation/samples/` |

## 2. 实测

```powershell
code_cli.exe parse samples\switch.cpp knowledge\cpp.kdb
Program
  VarDecl int y
  VarDecl int x
  Switch
    Ident x
    Case
      Number 1
      Assign ... / Break
    Case
      Number 2
      ...
    Default
      Assign ...
  Return
ast_nodes=... errors=0

code_cli.exe check samples\switch.cpp knowledge\cpp.kdb   # sem_errors=0
code_cli.exe gen ... cpp out.cpp                          # switch (x) { case 1: ... } 编译通过
code_cli.exe verify ... cpp                               # verify_result=pass
code_cli.exe gen ... py                                   # exit 1: switch is not supported for py target
```

## 3. 设计决定

- **不静默翻译**：Python 无 switch 等价物；生成 if/elif 链会改变 fallthrough 语义，因此明确拒绝。
- case 表达式复用 Pratt 解析（支持常量/枚举式表达式）；`default` 用 `Default` 节点区分。
- 语义仍走 token 级检查（关键字跳过；数字/变量正常解析）；无 break 上下文检查（与 break/continue 一致）。

## 4. 限制 / 下一步（P41）

- 无 fallthrough 分析、无重复 case 检查、无 case 类型约束。
- `switch` 仅 C++ 生成；Python 目标明确报错（写入能力矩阵 note）。
- P41：**第六轮全量回归 + 维护期总结**：
  - 全部门禁（file 60/12/39、code 303/303、build_gen、demo、静态、单测、doc links、capability、action_diff）
  - 更新能力矩阵（switch supported）、交付归档数字
  - tag `code-package-p41`；推送 ≤3 次
