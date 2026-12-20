# interpret 包设计：用关键字对象解释代码树

> 版本：2026-12-20　状态：C/C++/Java/PHP/Python/SQL 子集可运行，190/190 冒烟通过；code 包 635/635 回归通过；关键字包扩展为 22 语言 662 类。
> 目标：让 `src/keywords` 的 662 个词条类不再是空壳，而是**解释器可调用的执行节点**；扫描器把源码变成代码树，解释器递归传递作用域/上下文，每个关键字/函数保存自己的结果。**主要功能全部位于 `src/keywords`**（不再有独立 `src/interpret` 包）。

---

## 1. 机制（六步）

```
source
  → CcodeLexer（复用 src/code 词法器：token 流，C-like / Python 缩进）
  → CcodeParser（复用 src/code 递归下降 + Pratt：CodeNode AST）
  → Ckeyword_tree（src/keywords：CodeNode → Ckeyword_node 对象树，并给节点绑定关键字对象）
  → Ckeyword_exec（作用域链 + 控制流 + 预算 + 结果）
  → Ckeyword::execute / Cxxx::execute(ctx)（关键字读取当前节点、递归 eval/exec 子节点、写 this->result）
  → output / stats（keywords_result、steps、gaps）
```

一次 `if` 的执行：

1. `Ckeyword_exec::exec(Ckeyword_node If)` 把 `ctx->current` 指向 If 节点；
2. `n->keyword`（`Cif`）调用 `execute(ctx)`，`Cif::execute` 直接读 `ctx` 求条件/执行分支；
3. 通过 `ctx->eval(child(0))` 求条件，通过 `ctx->exec(child(1/2))` 执行分支；
4. 子节点执行时 `ctx->current` 被保存/恢复，作用域由 `exec(Block)` 压栈/出栈；
5. 每个关键字把结果写入自己的 `result`（`n_keyword::Cvalue`），节点再把它复制到 `Ckeyword_node::result`；`Cfunction::result/call_count` 保存每个函数的独立返回结果；
6. `ctx->control` 表达 `break/continue/return/error`，由循环/函数调用者消费。

递归调用函数时创建子 `Ckeyword_exec`，参数绑定到子作用域；函数表在根上下文共享，支持直接/间接递归。

## 2. 类与文件（全部位于 `src/keywords`）

| 文件 | 类 | 作用 |
| --- | --- | --- |
| `src/keywords/keyword_value.h/.cpp` | `Cvalue` | 运行时值：none/bool/int/real/string/array/object，深拷贝 |
| `src/keywords/keyword_scope.h/.cpp` | `Cscope`、`Cfunction` | 词法作用域链、函数描述；`Cfunction::result/call_count` 保存函数独立结果 |
| `src/keywords/keyword_context.h/.cpp` | `Ccontext` | 抽象执行上下文：作用域、控制流、结果、预算、AST 回调 |
| `src/keywords/keyword.h/.cpp` | `Ckeyword`、`KeywordKind` | 662 个词条类的公共基类；分类、结果、类别 helper |
| `src/keywords/keywords.h/.cpp` | `Ckeywords` | 命令对象：run/eval/trace/status |
| `src/keywords/keyword_node.h/.cpp` | `Ckeyword_node` | 代码树节点：kind/value/children/result/keyword |
| `src/keywords/keyword_tree.h/.cpp` | `Ckeyword_tree` | 扫描结果 → 对象树；关键字工厂 |
| `src/keywords/keyword_exec.h/.cpp` | `Ckeyword_exec` | AST 回调、表达式求值、函数调用、内建函数 |
| `src/keywords/keyword_sql.h/.cpp` | `Ckeyword_sql` | SQL profile：内存表 + CREATE/INSERT/SELECT |
| `src/keywords/keywords_factory.inc` | 生成物 | 662 个关键字类 → 工厂表 + 词表（工具生成） |

`src/keywords` 的 662 个头文件已统一改为 `:public n_keyword::Ckeyword`，每个类都有自己的 `execute(n_keyword::Ccontext *ctx)` 入口；`if/while/do/for/switch/return/break/continue/pass` 在各自 `.cpp` 内直接操作 `Ccontext`，其余类别调用 `keyword.cpp` 的类别 helper。所有语义与运行时都在 `src/keywords`。

## 3. 关键字覆盖（`keywords status` 实测）

| 指标 | 数量 | 说明 |
| --- | ---: | --- |
| 关键字类 | 662 | `src/keywords/*.h`（不含基类） |
| 已识别 | 662 | 能解析到 `KeywordKind` 并执行/接受 |
| 可执行语义 | 132 | type 55 + control 16 + literal 30 + function 15 + class 16 等真实分支 |
| 说明符/修饰符 | 503 | `const/static/public/__declspec/...`、多语言 contextual keyword、PHP `end*`、`#if/#ifndef/#endif` 标记 |
| 其他 | 27 | `namespace/except/...` 已识别；`try/catch/finally/throw/goto/instanceof` 已执行 |
| 显式缺口 | 0 | `keywords status` = `ready` |

无显式缺口。C/C++/Java 条件编译已支持：

- `#define` / `#undef`
- `#if` / `#ifdef` / `#ifndef` / `#elif` / `#else` / `#endif`
- `#include` 暂不加载文件（只跳过该行）

PHP 替代语法已支持：`if/endif`、`foreach/endforeach`、`for/endfor`、`while/endwhile`、`switch/endswitch`、`declare/enddeclare`。

## 4. 已支持的语法子集

| 语言 | 支持 | 边界 |
| --- | --- | --- |
| C（C-like） | 变量、算术/比较/逻辑、if/while/for、函数、数组、`&`/`*` 简单指针、条件编译 `#if/#define`、`print` | 与 C++ 共用 C-like 子集；无 `#include` 加载/完整指针所有权 |
| C++（C-like） | 变量声明/初始化、算术/比较/逻辑/位运算、赋值、if/else、while、for、do-while、switch/case/default、break/continue、return、try/catch/finally/throw、goto/label、函数定义/递归调用、数组声明/下标读写、struct/class 字段声明与 `.` 字段读写、对象方法定义/调用、单继承/多继承字段与方法继承、virtual 方法覆盖、`new`/`delete` 值语义、`&`/`*` 简单指针、`int&` 引用别名、条件编译 `#if/#define`、块作用域、enum、内建 `print/len/str/int/float/bool/type/abs/min/max/range/assert/sizeof` | 无模板、纯虚/多态指针、完整指针所有权/引用参数与返回值 |
| Java（C-like） | `java.kdb` 语句/表达式子集；class 字段、`new` 对象、`instanceof` 类型判断 | 无接口/注解/泛型/多线程 |
| PHP（C-like） | `$` 变量、`echo`、`function`、class/`$this`/`__construct`、`array(...)`、`foreach`、替代语法 `if: endif;` 等 | 无 interface/trait/命名空间 |
| Python（缩进） | 赋值、if/elif/else、while、for-in、break/continue、def/return、pass、class/`__init__`/self 方法、lambda、try/except/else/finally/raise/assert、with/as、算术/比较/逻辑（and/or/not/in/is）、函数递归、内建同上 | 无 import/yield、无列表/字典字面量、无切片 |
| SQL（profile） | `CREATE TABLE`、`INSERT`、`SELECT`（`*`/列、`WHERE`、`ORDER BY`、`LIMIT`、`JOIN/LEFT JOIN ... ON`）、`UPDATE ... SET ... WHERE`、`DELETE ... WHERE`、`BEGIN/COMMIT/ROLLBACK`，内存表 | 无索引/子查询；SQL 词条库 `src/sql` 暂作元数据 |

## 5. 验证

```powershell
# 编译（0 warning）
powershell -File ai/interpret/validation/build.ps1

# 144 项行为断言
powershell -File ai/interpret/validation/smoke.ps1
# smoke: pass=190 fail=0

# code 包回归（Python 钩子与 try/throw parser 改动均已回归）
powershell -File ai/code-package/validation/build.ps1
powershell -File ai/code-package/validation/smoke.ps1
# code-cli: pass=635 fail=0
```

样例：

```powershell
keywords_cli.exe run ai/interpret/validation/samples/cpp/fib.cpp --lang cpp
# 55
# keywords_source=... parse_errors=0 nodes=28 keyword_nodes=6 steps=2311 gaps=0 result=pass

keywords_cli.exe run ai/interpret/validation/samples/py/fib.py --lang py
# 55

keywords_cli.exe eval "print(1+2*3)" --lang py
# 7

keywords_cli.exe run ai/interpret/validation/samples/sql/demo.sql --lang sql
# sql_columns=id|name / sql_row=3|c / sql_row=2|b / sql_rows=2 / result=pass

keywords_cli.exe status
# keywords version=0.2 keywords=662 recognized=662 executable=132 specifier=503 other=27 gap=0 status=ready
keywords keyword_categories type=55 control=16 literal=30 modifier=503 function=15 class=16 other=27
keywords languages=c,cpp,java,php,py,js,ts,cs,go,rs,objc,swift,kotlin,ruby,perl,lua,sh,scala,dart,r,matlab,groovy,sql (profile-driven)
```

## 6. 对 `src/code` 的两处钩子

解释器复用 `src/code` 的词法/语法，但 Python/PHP 子集需要若干小修正；已回归 code 包 635/635（详见 [02-python-parser-hooks.md](02-python-parser-hooks.md)）：

1. `code_parser.cpp::parse_python_statement`：识别 `break` / `continue` 为 `Break` / `Continue` 节点（原实现会当表达式解析）。
2. `code_lexer.cpp::scan_python`：词形运算符（`and/or/not/in/is`）在 identifier 后按 `knowledge.op_prec` 提升为 operator；`code_parser.cpp::accept_python_word` 同时接受 keyword/operator。
   `accept_python_word` 的放宽也保证 `for i in ...` 在 `in` 变为 operator 后仍可解析。

`py.kdb` 同步把 `and/or/not/in/is` 从 keyword 移到 operator（优先级 3/4/6/7）。

## 7. 已知缺口与下一阶段

| 优先级 | 事项 | 说明 |
| --- | --- | --- |
| P0 | SQL 扩展 | 已支持 `CREATE/INSERT/SELECT/JOIN/LEFT JOIN/UPDATE/DELETE/BEGIN/COMMIT/ROLLBACK`；补索引/子查询与 `src/sql` 词条元数据 |
| P1 | PHP 语言 profile | `$` 变量/`echo`/`function`/class/foreach/替代语法已支持；补 interface/trait |
| P1 | Python import | 需要 parser/模块系统扩展 |
| P2 | Python yield/宏展开 | Python 生成器、`#include` 文件加载与完整宏替换；C-like/Python try/except/finally 与 C-like goto 已支持 |
| P2 | 关键字元数据入库 | 按 AGENTS §10：词表/模板进 code 数据库，C++ 只执行；当前 662 类工厂是过渡形态 |
| P3 | 性能 | 目前 Cvalue 深拷贝 + 递归；大脚本需对象池/标记清除或引用计数 |

## 8. 设计约束说明

- `Cvalue/Cscope/Ccontext` 是运行时辅助类（与 `CodeToken/CodeNode` 同类），不继承 `Object`，避免每个值复制整个 `Object` 字段；领域对象（`Ckeywords/Ckeyword_tree/Ckeyword_node/Ckeyword`）仍继承 `Object`，且全部位于 `src/keywords`。
- 每个新 `.cpp` 末尾都有 `//#define <TAG>_TEST 0//1` + 受保护 `main`。
- 所有新类使用 Tab、Allman、`this->`、`#if WINDOWS_OS/LINUX_OS`（当前运行时代码无平台分支）。
- 未实现的语义一律 `[gap]` 输出并计入 `gaps`，不伪装成功。


---

## 8. 多语言关键字包（2026-12-20）

- 规范数据：`ai/interpret/keyword_languages.json`（22 语言 1,412 条/564 唯一；原 10 语言 + Objective-C/Swift/Kotlin/Ruby/Perl/Lua/Shell/Scala/Dart/R/MATLAB/Groovy）。
- 词条类：`src/keywords` 共 662 个 word class（本轮新增 263 个；冲突名按既有约定走 `k_` 前缀，例如 `k_class.h`/`CKclass`、`k_Protocol_2.h`/`CKProtocol`、`_`→`k_underscore`、`non-sealed`→`k_non_sealed`）。
- 分类：`keyword.cpp` 的 type/modifier/literal 数组与 function/class 特例已补齐；`keywords_cli status` = `keywords=662 ... gap=0 status=ready`。
- 知识文件：`ai/interpret/knowledge/<lang>.kdb`（22 份，由生成器从 JSON 生成；Python 的 `and/or/not/in/is` 保持 operator 行）。
- 映射：`keywords.cpp::detect_lang` 支持 `.js/.mjs/.cjs/.ts/.tsx/.cs/.go/.rs/.m/.mm/.swift/.kt/.kts/.rb/.pl/.pm/.lua/.sh/.bash/.scala/.sc/.dart/.r/.groovy/.gvy` 等扩展名；`default_kdb` 按 22 语言选择完整知识文件。
- 验证：`python ai/interpret/tools/keyword_matrix.py --check`；`keywords_cli status`；现有 C/C++/Java/PHP/Python/SQL 样例回归保持通过。
- 边界：JS/TS/C#/Go/Rust 目前是**关键字词汇 + 词法画像**覆盖（共享 C-like parser/executor），不是这些语言的完整解释器；SQL 由 `src/sql` + `Ckeyword_sql` 单独承担，不重复放进 `src/keywords`。
