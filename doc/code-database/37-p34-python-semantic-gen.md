# 37 P34：Python 语义 + 生成 + 验证闭环

> 前置：P33 Python 解析（`36-p33-python-parser.md`）。本轮打通 Python 的
> `check → gen py → verify py`，能力矩阵升级。
> 验证：编译 0 warning；`smoke.ps1` **280/280 PASS**；`capability=ok total=17 supported=15 partial=0 planned=2`。

## 1. 本轮实现

| 内容 | 说明 | 文件 |
| --- | --- | --- |
| Python 语义 | pass1 收集 def/参数/赋值左值/for 变量；pass2 未声明检查 + 内置函数白名单 + 调用 arity；跳过 C 类型检查 | `src/code/code_semantic.cpp` |
| 内置白名单 | print/range/len/int/str/float/bool/list/dict/tuple/set/abs/min/max/sum/open/input/type/…（35 个） | 同上 |
| Python 生成 | `ForIn` → `for i in expr:`；`Pass` → `pass`；Python 源只允许 py 目标（`gen cpp` 明确报错） | `src/code/code_gen.cpp` |
| verify | `verify py py_good.py` → 生成 → `CODE_PY -m py_compile` → pass | 复用 P6 |
| 能力矩阵 | `python-parse` 升级 **supported**（15 supported / 0 partial / 2 planned） | `capability.json` |

## 2. 实测

```powershell
code_cli.exe check samples\py_good.py knowledge\py.kdb
symbols=... sem_errors=0

code_cli.exe check samples\py_undeclared.py knowledge\py.kdb
sem-error:1:5 undeclared y
symbols=... sem_errors=1        (exit 1)

code_cli.exe gen samples\py_good.py knowledge\py.kdb py out.py
# def add(a, b): / for i in items: / ...；py_compile 通过

code_cli.exe verify samples\py_good.py knowledge\py.kdb py
verify_result=pass

code_cli.exe gen samples\py_good.py knowledge\py.kdb cpp
Error:python source requires py target   (exit 1)
```

## 3. 本轮修复

1. **语义未加载知识**：`CcodeSemantic::check_file` 只给 lexer 加载 kdb，未设置 `this->knowledge`，
   Python 模式永远走 C-like 语义；已补 `knowledge = lex.knowledge`。
2. **能力矩阵未升级**：`python-parse` 原为 partial；已改为 supported，sample 指向 `py_good.py`、
   smoke 标签 `python parse errors=0` 可校验。

## 4. 限制 / 下一步（P35）

- 行内 suite（`if x: pass`）、多行括号表达式、`try/class/lambda/装饰器/f-string` 未支持。
- Python 无类型检查/作用域（动态赋值即符号）；`append` 等对象方法不区分。
- `gen cpp` 对 Python 源已明确拒绝，不做跨语言翻译（避免伪能力）。
- P35：**第五轮全量回归 + 多语言阶段总结**：
  - 全部门禁（file 60/12/39、code 280/280、build_gen、demo 18、静态检查、单测、doc links、capability）
  - 写 `38-p35-regression-5.md`（多语言阶段总结：C-like + Python 双形态）
  - 更新 README/kb25/guide/AGENTS；tag `code-package-p35`；推送 ≤3 次
