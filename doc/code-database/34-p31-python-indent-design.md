# 34 P31：Python 缩进语法预研（设计，不改默认行为）

> 前置：P30 能力矩阵（`33-p30-capability-matrix.md`）。本轮只产出设计，验证方式=既有门禁零回归。
> 结论：**设计可行；建议 P32 在 `CODE_PY_PARSE` 开关后实现 lexer/parser，P33 扩展语义/生成。**
> 验证：`smoke.ps1` 254/254、`capability=ok`、`doc_links=ok`（本轮无 C++ 改动）。

## 1. 目标与非目标

| 目标 | 非目标（本轮） |
| --- | --- |
| indent/dedent/newline 虚 token 设计 | 不修改 lexer 代码 |
| Python 子集语法映射（def/if/while/for/return/赋值） | 不实现 parser |
| 语义/生成/测试/回滚方案 | 不改默认行为、不切换知识语言路由 |

## 2. 词法设计

新增 token 类型（`code_token.h`）：

```cpp
enum CodeTokenKind {
	code_keyword, code_identifier, code_number, code_string,
	code_operator, code_punct, code_comment, code_error,
	code_indent, code_dedent, code_newline
};
```

扫描算法（仅当 `knowledge.language == "py"` 时启用）：

1. 行首统计缩进：空格=1，Tab=4；混用制表/空格记 `error: mixed indentation`。
2. 空行或仅注释行：不产生 indent/dedent/newline，注释 token 保留。
3. 缩进 > 栈顶：push，发 `code_indent`；< 栈顶：循环 pop 发 `code_dedent`，直到相等；
   不相等 → `error: inconsistent dedent`。
4. 每个非空行结束发 `code_newline`（行号/列号取自行首）。
5. 行内 token 复用现有扫描逻辑（字符串/数字/运算符/注释 `#`）。
6. 文件结束：为剩余缩进层级补 `code_dedent`。

## 3. 语法设计（子集）

```text
program      := { stmt NEWLINE }
stmt         := def | if | while | for | return | simple
def          := 'def' IDENT '(' [param {',' param}] ')' ':' block
param        := IDENT [ '=' expr ]                  # 默认值先解析，语义后续支持
if           := 'if' expr ':' block { 'elif' expr ':' block } [ 'else' ':' block ]
while        := 'while' expr ':' block
for          := 'for' IDENT 'in' expr ':' block      # 先映射为 For(range)
return       := 'return' [expr]
simple       := lvalue '=' expr | expr
block        := NEWLINE INDENT { stmt NEWLINE } DEDENT
```

- 表达式解析复用现有 Pratt（优先级来自 `py.kdb` 运算符表；`:`/NEWLINE 不是运算符，自然终止）。
- AST 复用：`FunctionDecl/If/While/For/Return/Assign/Call/Index/...`；Python 函数 value 用 `def name` 形式，
  `Param` 只存名字；`For in` 生成 `ForRange` 新节点（或复用 For 的 init/step 空 + 新 cond 形式）。
- 语句结束：由 `NEWLINE` 而非 `;` 判定。

## 4. 语义设计

| 规则 | 说明 |
| --- | --- |
| def 注册 | `def` + IDENT → 符号表函数（无返回类型）；参数名入符号表 |
| arity | 调用实参个数 ≠ 形参数 → `arity`（Python 默认参数/可变参数先不做） |
| 未声明 | 赋值目标若是函数名 → `assign_function`；调用未声明函数 → `undeclared` |
| 类型检查 | Python 模式跳过 C 的数值/字符串类型检查；保留重复声明检查 |
| 作用域 | 先全局；局部作用域/闭包留到后续 |

## 5. 生成与验证

- `parse py` → AST；`gen py` 由 AST 反向生成 Python（缩进 = 4 空格/层），`py_compile` 验证。
- C++ 目标对 Python AST 不适用：`gen cpp` 遇到 Python 模式直接报错退出 1（明确边界）。
- `verify` 的 Python 路径：生成 → 写临时文件 → `CODE_PY -m py_compile`。
- 测试计划（+~10 断言）：`def/if/elif/else/while/for/return/赋值/调用` 正例；缩进错误、缺冒号、def 嵌套负例。

## 6. 改造清单与工作量

| 文件 | 改动 | 预估 |
| --- | --- | --- |
| `code_token.h` | 新增 3 个 token 类型 | 小 |
| `code_lexer.cpp` | `scan_python` 分支 + 缩进栈 + 新 token | 中 |
| `code_parser.cpp` | `parse_python_*` 方法 + 块栈；`parse()` 按语言路由 | 中 |
| `code_semantic.cpp` | def 注册/参数、跳过类型检查 | 小 |
| `code_gen.cpp` | `gen py` 支持 Python AST；`gen cpp` 报错 | 中 |
| `code_ir.cpp` | `def`/`for-in`/`elif` 行 | 小 |
| 测试/样例 | `py_good.py`、`py_bad_indent.py` 等 + smoke | 中 |

## 7. 风险与回滚

| 风险 | 缓解 |
| --- | --- |
| 与 C-like 词法/解析互相污染 | 严格按 `knowledge.language` 路由；C-like 代码路径零改动 |
| 缩进混用/不一致导致崩溃 | 显式错误 token + 错误计数，parser 遇到即报错返回 |
| 多行表达式（括号内换行） | 规则：括号深度 > 0 时不发 NEWLINE；实现时跟踪 bracket depth |
| 默认行为回归 | 开关 `CODE_PY_PARSE=1`（env 或编译宏）；默认关闭时走现状 |
| 范围膨胀 | 只做设计中的子集；f-string/装饰器/类/异常留白并写入 capacity 矩阵 planned |

## 8. 里程碑

| 轮次 | 内容 | 门禁增量 |
| --- | --- | --- |
| P32 | lexer：indent/dedent/newline + 单测（token 序列） | +6 |
| P33 | parser + AST 路由 + 负例 | +8 |
| P34 | 语义/生成/verify 闭环 + 能力矩阵更新 | +6 |

## 9. 验证（本轮）

- 无 C++ 改动：`smoke.ps1` 254/254、`capability=ok`、`doc_links=ok`。
- `capability.json` 中 `python-parse` 保持 **partial**，note 指向本设计。
