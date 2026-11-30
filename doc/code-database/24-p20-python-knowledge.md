# 24 P20：Python 知识样例与注释词法

> 前置：P19 开发者手册。本轮把语言覆盖面从 C++ 扩到 Python（知识库 + 词法 + 扫描），
> 为后续"缩进语法解析"打基础。验证：编译 0 warning；`smoke.ps1` **194/194 PASS**。

## 1. 本轮实现

| 内容 | 说明 | 文件 |
| --- | --- | --- |
| Python 知识库 | 37 关键字（含 3.10 `match/case`）+ 20 运算符（含 `**` 右结合、`//`、位运算、比较） | `validation/knowledge/py.kdb` |
| 注释词法 | 当 knowledge 语言为 `py/python` 时，`#` 到行尾识别为 comment（不再报 error） | `src/code/code_lexer.cpp` |
| 样例 | `samples/sample.py`、`samples/sample2.py`（函数/调用/if/字符串/注释） | `validation/samples/` |
| 覆盖命令 | `lang` / `tokenize` / `scan` 三个命令对 Python 可用 | 同上 |

## 2. 实测

```powershell
code_cli.exe lang knowledge\py.kdb
knowledge lang=py version=py3.11 keywords=37 operators=20

code_cli.exe tokenize samples\sample.py knowledge\py.kdb
1:1 comment # sample.py - Python tokenizer/scan demo ...
2:1 keyword def
2:5 identifier add
...
tokens=...

code_cli.exe scan <dir-with-2-py-files> py
scan_language=py scan_files=2 scan_tokens=... scan_lines=... scan_errors=0
```

## 3. 设计决定与限制

1. **词法先于语法**：Python 缩进语法尚未解析；本轮只保证"知识/词法/扫描"可用，
   `parse/check/gen` 对 Python 源仍不适用（会按 C-like 语法报错）。后续 P21 加 indent token + 块栈。
2. **`#` 注释按语言开关**：只在 knowledge.language 为 py/python 时启用，避免影响 C++ 的 `#` 预处理语义。
3. **运算符表完整度**：覆盖常用算术/位/比较/赋值；`:=`、`@`、`->` 等未收录，可按需扩展。
4. **三引号字符串**：当前按普通 `"` 字符串逐段处理，跨行三引号会拆分；属已知限制。

## 4. 测试（194 项中 Python 相关 13 项）

- `lang py.kdb`：`lang=py`、`version=py3.11`、`keywords>=30`
- `tokenize sample.py`：`keyword def/return`、`#` comment、identifier add
- `scan` 两文件目录：`scan_files=2`、`scan_language=py`

## 5. 下一步（P21）

- Python 缩进语法：lexer 产出 `indent/dedent` 虚 token；parser 用块栈支持 `def/if/for/while`。
- 或（二选一）C-like lvalue 赋值：`arr[i] = expr;`、`x = y = z;`，扩展生成/语义。
- 目标：让 `parse/check/gen/verify` 至少再覆盖一种语言形态，并向"多语言流水线"靠近。
