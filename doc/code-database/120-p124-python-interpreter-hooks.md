# 120 P124：Python 解释器钩子（break/continue + 词形运算符）

> 背景：`src/interpret` 复用 `src/code` 的 C-like/Python 前端。C++ 子集已可运行，但 Python 子集缺两件事：
> `break/continue` 被当表达式解析；`and/or/not/in/is` 只是 keyword，不进表达式优先级表。
> 本阶段只补这两个钩子，不改既有 C-like 行为；code 包 584/584 回归通过。

## 1. 改动

| 文件 | 改动 | 原因 |
| --- | --- | --- |
| `src/code/code_parser.cpp` | `parse_python_statement` 新增 `break` / `continue` → `Break` / `Continue` 节点 | 原实现落入 `parse_python_simple`，产生 "expected expression" |
| `src/code/code_lexer.cpp` | `scan_python` 在 identifier 判定后，若词形文本在 `knowledge.op_prec` 中则改判 `code_operator` | Python 的 `and/or/not/in/is` 是词形运算符，不是关键字 |
| `src/code/code_parser.cpp` | `accept_python_word` 同时接受 `code_keyword` / `code_operator` | `for i in ...` 的 `in` 变为 operator 后仍需被语法接受；`as` 等词同样受益 |
| `src/code/code_parser.cpp` | `parse_primary` 特判 `not`：右结合解析 `parse_expression(6)` | Python `not x > 5` = `not (x > 5)`，不能按普通一元 `!` 只取 primary |
| `ai/code-package/validation/knowledge/py.kdb` | `and/or/not/in/is` 从 `keyword` 行改为 `operator` 行（优先级 3/4/6/7） | 与词法/语法/解释器保持一致 |

`interpret` 侧对应实现：

- `Cexec_context::apply_binary` 支持 `and/or/not/in/is`；
- `Ckeyword::execute` 的 `break_/continue_` 分支设置 `ControlFlow`；
- `for-in` 由 `Cfor` 关键字执行，`Ccontext::control` 由循环消费。

## 2. 兼容性

- 既有 C-like 路径不变（`scan_c_like` 未改）。
- 既有 Python 样例（`py_good.py`、`py_inline.py`、`py_multiline.py` 等）未使用 `and/or/not/in/is` 作为表达式运算符，token 统计不变。
- 回归命令与结果：

```powershell
powershell -File ai/code-package/validation/build.ps1   # ok
powershell -File ai/code-package/validation/smoke.ps1   # code-cli: pass=584 fail=0
powershell -File ai/interpret/validation/build.ps1      # ok
powershell -File ai/interpret/validation/smoke.ps1      # smoke: pass=33 fail=0
```

## 3. 边界

- Python `is not` / `not in` 复合运算符尚未合并为一个 AST 节点（当前会解析为 `is` + 一元 `not`，语义不完整）；列入 P125。
- `try/except/finally/with/yield/lambda/class/import` 仍不在 Python parser 中；解释器将其作为下一阶段缺口。
- 词形运算符只在 Python lexer 中生效；C-like 代码里的 `and` 仍是关键字/标识符。

## 4. 后续（P125 候选）

1. Python `is not` / `not in` 复合节点。
2. `try/except/finally`、`raise` 的 AST 与 `ControlFlow` 扩展。
3. `class`/`lambda`/`import` 语法；或改为 data-driven parser 规则入库。
4. 将 `src/keywords` 的 261 类元数据迁入 code 数据库（AGENTS §10），C++ 只保留执行器。
