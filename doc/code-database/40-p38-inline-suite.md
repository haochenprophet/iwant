# 40 P38：Python 行内 suite 支持

> 前置：P37 交付归档（`39-p37-delivery-archive.md`）。维护轮小步增强：支持 `if x: stmt` 行内块。
> 验证：编译 0 warning；`smoke.ps1` **284/284 PASS**。

## 1. 本轮实现

| 内容 | 说明 | 文件 |
| --- | --- | --- |
| 行内 suite | `parse_python_suite` 在 `:` 后若下一 token 不是 NEWLINE/INDENT，则把单条语句作为块内容 | `src/code/code_parser.cpp` |
| 覆盖 | `if a > 0: return 1`、`else: x = 0`、`while x: x = x - 1` 等单语句块（含其中的简单语句/return/pass） | 同上 |
| 样例 | `samples/py_inline.py`：函数内行内 return + 顶层 if/else 行内赋值 | `validation/samples/` |

## 2. 实测

```powershell
code_cli.exe parse samples\py_inline.py knowledge\py.kdb
Program
  FunctionDecl def sign
    Param a
    Block
      If
        Binary >
        Block
          Return
            Number 1
      If
        Binary <
        Block
          Return
            Unary -
              Number 1
        Block
          Return
            Number 0
  Assign ...
  If ...
ast_nodes=... errors=0
```

- 行内块被解析为 `Block`（含单条语句），与多行块 AST 形态一致；
- 284 项既有断言全绿，C-like 路径无影响。

## 3. 限制（更新）

- 仍不支持：多行括号表达式（括号内换行）、类/异常/lambda/装饰器/f-string。
- 行内 suite 只接受单条语句（Python 语法本身允许多条用 `;` 分隔，暂不支持）。
- `gen py` 对 Python AST 的行内块会展开为多行（语义等价、风格不同）。

## 4. 下一步（P39）

- 维护轮：`switch`（C-like）解析/生成，或 Python 多行括号表达式；
- 门禁复核：file 四件套 + code 284 + doc links + capability；commit/push/tag；
- 保持每轮"实现 + 0 warning + 测试 + 文档 + 提交"闭环。
