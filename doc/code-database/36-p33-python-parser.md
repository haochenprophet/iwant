# 36 P33：Python 缩进语法解析器

> 前置：P32 缩进词法（`35-p32-python-indent-lexer.md`）。本轮实现 Python 解析，AST 复用现有节点。
> 验证：编译 0 warning；`smoke.ps1` **271/271 PASS**（新增 12 项 Python parse/IR 断言）。

## 1. 本轮实现

| 内容 | 说明 | 文件 |
| --- | --- | --- |
| 路由 | `parse_tokens` 按 `knowledge.language`（py/python）调用 `parse_python` | `src/code/code_parser.cpp` |
| 语法 | `def name(params): suite`、`if/elif/else`、`while`、`for x in expr`、`return`、赋值、表达式、`pass` | 同上 |
| 块 | `:` → `NEWLINE INDENT stmt+ DEDENT`；块栈由缩进 token 驱动 | 同上 |
| AST | `FunctionDecl`（value=`def name`）+ `Param`（名字）、`If`（cond/then/else 链）、`While`、`ForIn`（value=循环变量）、`Return`、`Assign`、`Call` | 同上 |
| IR | `func def name`、`forin i`、`pass` 行 | `code_ir.cpp` |

## 2. 实测

```powershell
code_cli.exe parse samples\py_good.py knowledge\py.kdb
Program
  FunctionDecl def add
    Param a
    Param b
    Block
      Return
        Binary +
...
  If
    Binary >
    Block
      While ...
  ForIn i
    Ident items
    Block
      Assign ...
ast_nodes=... errors=0
```

```powershell
code_cli.exe ir samples\py_good.py knowledge\py.kdb
ir:func def add
ir:param a
...
ir:forin i
ir:while
```

负例 `py_bad.py`（`if x` 缺 `:`）→ `parse` 退出 1，`error:` 可读。

## 3. 本轮修复的真实缺陷

1. **newline 被跳过头**：`expect_python_newline` 原用 `skip_python_noise` 把 NEWLINE 也跳过，
   导致 `def` 后误报 `expected NEWLINE`；改为只跳注释（`skip_python_comments`）。
2. **IR/gen 未同步 parser 知识**：`CcodeIR::build_file` / `CcodeGen::gen_file` 只设置自身 knowledge，
   parser 仍按 C-like 解析 Python token → "expected expression (near 'def')"；
   两处补 `parser.knowledge = lex.knowledge`。

## 4. 限制 / 下一步（P34）

- 行内 suite（`if x: pass`）未支持；多行括号表达式未支持；`try/class/lambda` 未支持。
- Python 语义/生成尚未接入：`check` 仍按 C-like 语义（会误报），`gen py` 对 Python AST 未适配。
- `capability.json` 中 `python-parse` 仍为 partial（note 已更新为"解析可用，语义/生成待接入"）。
- P34：**Python 语义 + 生成 + verify 闭环**：
  - 语义：def/参数/赋值/for 变量入符号表；内置函数白名单；调用 arity；跳过 C 类型检查
  - 生成：`gen py` 支持 `ForIn`/`Pass`；`verify py` 走 `CODE_PY -m py_compile`
  - 测试：`check py_good sem_errors=0`、`gen py` 可编译、`verify py pass`；负例未声明变量
  - 完成后能力矩阵 `python-parse` 升级 supported，总断言 ~281
