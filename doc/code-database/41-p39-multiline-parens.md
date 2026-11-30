# 41 P39：Python 多行括号表达式

> 前置：P38 行内 suite（`40-p38-inline-suite.md`）。维护轮继续补齐 Python 常见写法。
> 验证：编译 0 warning；`smoke.ps1` **289/289 PASS**。

## 1. 本轮实现

| 内容 | 说明 | 文件 |
| --- | --- | --- |
| 括号深度跟踪 | `scan_python` 维护 `bracket_depth`；`(`/`[`/`{` 递增，`)`/`]`/`}` 递减 | `src/code/code_lexer.cpp` |
| 括号内行 | 不做缩进栈调整、不发 NEWLINE、不报混合缩进；表达式自然跨行 | 同上 |
| 未闭合括号 | 文件尾仍有深度 → `error unclosed bracket` | 同上 |
| 尾逗号 | 调用参数允许 `f(1, 2,)`（`parse_postfix` 在 `,` 后允许直接 `)`） | `src/code/code_parser.cpp` |
| 样例 | `py_multiline.py`（正例）、`py_unclosed.py`（负例） | `validation/samples/` |

## 2. 实测

```python
# py_multiline.py
def add(a, b):
    return a + b

x = add(
    1,
    2,
)
```

```powershell
code_cli.exe parse samples\py_multiline.py knowledge\py.kdb
# ast_nodes=... errors=0；Call add 含两个实参
code_cli.exe tokenize samples\py_unclosed.py knowledge\py.kdb
# ... error unclosed bracket
```

## 3. 本轮修复

- 首次实现后 `parse` 在尾逗号处报 `expected expression (near ')')`；在调用参数解析中允许
  "逗号后直接 `)`"（尾逗号），复跑通过。

## 4. 限制 / 下一步（P40）

- 括号内换行已支持；装饰器、类/异常、lambda、f-string 仍未支持。
- 缩进混用检查在括号续行内跳过（续行缩进不影响块结构，符合 Python 行为）。
- P40：C-like `switch/case/default` 解析 + 生成（或按剩余时间做最终维护回归）。
