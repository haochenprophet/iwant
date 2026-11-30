# 09 P4：CcodeSemantic 语义检查（作用域/符号/类型）

> 前置：P3 `CcodeStore`（`08-p3-code-store.md`）。本轮完成 P4：在词法流上做两遍语义检查，形成 `check` 命令。
> 验证：编译 0 warning；`smoke.ps1` **45/45 PASS**（新增 10 项语义断言）。

## 1. 本轮实现

| 内容 | 说明 | 文件 |
| --- | --- | --- |
| `CcodeSemantic` | 两遍检查：声明收集 → 使用解析 → 重复/未声明/简单类型不匹配 | `src/code/code_semantic.{h,cpp}` |
| 动作 | `check=BIT8`：`code check <source_file> [knowledge.kdb]` | `code_action.h/.i` |
| 命令 | `Ccode::check_cmd()`，退出码：0 无错、1 有错 | `src/code/code.cpp` |
| 诊断 | `sem-error:<line>:<col> <code> <message>`（code=undeclared/duplicate/type_mismatch/decl） | 同上 |
| 测试 | 正例/负例/缺失文件/缺失知识库 | `ai/code-package/validation/` |

## 2. 规则（当前实现）

| 规则 | 触发 | 诊断码 |
| --- | --- | --- |
| 重复声明 | `int x; int x;` | `duplicate` |
| 未声明使用 | `y = x + 1;`（y 从未声明） | `undeclared` |
| 类型不匹配（简单） | `int z = "s";`（数值类型 ← 字符串字面量） | `type_mismatch` |
| 声明缺名 | `int = 1;` | `decl` |

实现方式：Pass1 扫描 `类型词 + identifier` 建 `symbols[name]=type`；Pass2 扫描所有 identifier，
未在符号表即 `undeclared`；对 `name = "string"` 且 name 为数值类型报 `type_mismatch`。

## 3. 实测

```powershell
code_cli.exe check samples\sample.cpp knowledge\cpp.kdb
symbols=1 sem_errors=0        (exit=0)

code_cli.exe check samples\sem_bad.cpp knowledge\cpp.kdb
sem-error:2:1 undeclared y
sem-error:3:5 duplicate x
sem-error:4:9 type_mismatch string assigned to numeric type
symbols=2 sem_errors=3        (exit=1)
```

## 4. 设计决定与限制

1. **两遍而非一遍**：先建符号表，避免"先用后声明"误报（当前语言子集允许顺序声明；先用后声明会报 undeclared，属已知限制）。
2. **token 级检查**：暂不依赖 AST 节点（P2 AST 已可复用，但语义规则用 token 更快落地）；P5 做 IR 时可切到 AST 驱动。
3. **类型模型极简**：仅内置数值类型 + 字符串字面量；无隐式转换、无作用域嵌套、无函数/数组/指针。
4. **诊断带行列**：与词法/语法错误格式统一，便于修复环（P6）映射。

## 5. 下一步（P5）

- `CcodeIR`：AST → 归一化 IR（`ir:kind args` 行），动作 `ir=BIT9`。
- `CcodeGen`：AST/IR → 目标语言源码（先 C++ 与 Python），动作 `gen=BIT10`，写文件并打印统计。
- 测试：IR 节点数；生成 C++ 可被 `zig c++` 编译；生成 Python 可 `py_compile`。
