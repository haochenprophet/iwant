# 35 P32：Python 缩进词法（indent / dedent / newline）

> 前置：P31 设计（`34-p31-python-indent-design.md`）。本轮实现 Python 专用词法分支。
> 验证：编译 0 warning；`smoke.ps1` **259/259 PASS**（新增 5 项缩进词法断言）。

## 1. 本轮实现

| 内容 | 说明 | 文件 |
| --- | --- | --- |
| token 类型 | `code_indent=8`、`code_dedent=9`、`code_newline=10`，`kind_name` 同步 | `src/code/code_lexer.h/.cpp` |
| 路由 | `scan()` 按 `knowledge.language`（py/python）选择 `scan_python`，C-like 走 `scan_c_like`（零改动） | `code_lexer.cpp` |
| 缩进算法 | 行首空格=1/Tab=4；> 栈顶发 indent；< 栈顶循环 dedent；不相等发 `inconsistent dedent`；混用发 `mixed indentation` | 同上 |
| 行 token | 非空行结束发 `newline`；空行/纯注释行不产生 newline；EOF 补齐剩余 dedent | 同上 |
| 词法元素 | 复用 py 知识：关键字/标识符/数字/字符串/运算符（按 `op_prec` 最长匹配）/`()[]{}:,.@` | 同上 |

## 2. 实测

```powershell
code_cli.exe tokenize samples\sample.py knowledge\py.kdb
1:1 comment # sample.py ...
2:1 keyword def
2:5 identifier add
...
3:1 indent
3:5 keyword return
...
tokens=...
```

缩进 token（节选）：

```
2:1 keyword def
3:1 indent
3:5 keyword return
5:1 dedent
...
```

负例：

```
def f():
  \treturn 1        → error mixed indentation（行首空格+Tab 混用）
if x:
    pass
  pass              → error inconsistent dedent（4→2 不匹配栈层级）
```

## 3. 兼容性

- C-like 路径完全未改（`scan_c_like` 是原实现改名），254 项既有断言保持通过并新增 5 项。
- `parse/check/gen` 对 Python 源仍不适用（parser 未支持），`capability.json` 中 `python-parse` 保持 partial。
- `scan` 对 Python 文件会统计到新 token（parse_errors 可能增加，属预期；扫描用例只断言文件/语言）。

## 4. 限制 / 下一步（P33）

- 三引号字符串按单行字符串处理（不跨行）；f-string 仅普通字符串。
- 行内块（`if x: pass`）未特殊处理；括号内换行暂未抑制 newline。
- 缩进错误只报 token，不阻止后续扫描（parser 实现时会转成错误）。
- P33：**Python parser**：`parse_python_*` 与块栈，支持
  `def/if/elif/else/while/for-in/return/赋值/表达式`；AST 复用现有节点；
  测试 `py_good.py`（正例 AST）与 `py_bad_missing_colon.py`（负例），IR 输出 `def/forin` 行。
