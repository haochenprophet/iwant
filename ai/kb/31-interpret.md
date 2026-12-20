# 31 interpret —— src/keywords 多语言解释器

> 2026-12-01　状态：C/C++/Java/PHP/Python/SQL 子集可运行；190/190 冒烟；code 包 635/635 无回归；关键字 status=ready。
> 设计细节见 [doc/interpret/01-design.md](../../doc/interpret/01-design.md)，验证资产在 [ai/interpret](../../ai/interpret/)。

## 1. 一句话

`src/keywords` 不再只是词表：它包含 `Cvalue/Cscope/Ccontext` 运行时、`Ckeyword_tree` 扫描树、`Ckeyword_exec` 递归执行器、`Ckeywords` 命令对象，以及 662 个带 `execute(n_keyword::Ccontext*)` 的词条类。**解释器主功能全部在本包**，没有独立 `src/interpret` 包。

## 2. 关键类

| 类 | 文件 | 职责 |
| --- | --- | --- |
| `Cvalue` | `keyword_value.h/.cpp` | 运行时值：none/bool/int/real/string/array/object |
| `Cscope` / `Cfunction` | `keyword_scope.h/.cpp` | 作用域链；`Cfunction::result/call_count` 保存函数独立结果 |
| `Ccontext` | `keyword_context.h/.cpp` | 抽象上下文：作用域、控制流、结果、预算、AST 回调 |
| `Ckeyword` / `KeywordKind` | `keyword.h/.cpp` | 662 类基类；分类、结果、类别 helper、类别入口 |
| `Ckeyword_node` | `keyword_node.h/.cpp` | 代码树节点：kind/value/children/result/keyword |
| `Ckeyword_tree` | `keyword_tree.h/.cpp` | `CodeNode` → 对象树，绑定关键字对象 |
| `Ckeyword_exec` | `keyword_exec.h/.cpp` | 表达式求值、函数调用、内建函数、控制流 |
| `Ckeywords` | `keywords.h/.cpp` | 命令对象：run/eval/trace/status |
| `Ckeyword_sql` | `keyword_sql.h/.cpp` | SQL profile：内存表 + CREATE/INSERT/SELECT/UPDATE/DELETE |

## 3. 关键字覆盖

`keywords_cli.exe status` 实测：

```
keywords version=0.2 keywords=662 recognized=662 executable=132 specifier=503 other=27 gap=0 status=ready
keywords keyword_categories type=55 control=16 literal=30 modifier=503 function=15 class=16 other=27
keywords languages=c,cpp,java,php,py,js,ts,cs,go,rs,objc,swift,kotlin,ruby,perl,lua,sh,scala,dart,r,matlab,groovy,sql (profile-driven)
```

- 662 个类全部有 `execute()` 入口；`if/while/do/for/switch/return/break/continue/pass` 在各自 `.cpp` 直接操作 `Ccontext`。
- 503 个说明符（`const/static/public/__declspec/...` 以及多语言 contextual keyword）被接受为无运行时效果的修饰符。
- 0 个显式缺口：C/C++/Java 条件编译 `#define/#if/#ifdef/#ifndef/#elif/#else/#endif` 已支持；`#include` 只跳过不加载。

## 4. 语言 profile

| 语言 | 命令 | 状态 |
| --- | --- | --- |
| C | `--lang c` | C-like 子集 |
| C++ | `--lang cpp` | C-like 子集 |
| Java | `--lang java` | class 字段/new 对象/instanceof；语句/表达式子集 |
| PHP | `--lang php` | `$` 变量、`echo`、`function`、算术/赋值/循环 |
| Python | `--lang py` | 缩进子集（break/continue、try/except/finally、with、class/__init__、raise/assert、word operators） |
| SQL | `--lang sql` | CREATE/INSERT/SELECT/UPDATE/DELETE/JOIN/LEFT JOIN/BEGIN/COMMIT/ROLLBACK |
| JavaScript / TypeScript / C# / Go / Rust | `--lang js/ts/cs/go/rs` | 关键词语法画像（共享 C-like 前端；完整语言语法未实现，不声称可执行完整语言） |

## 5. 验证

```powershell
powershell -File ai/interpret/validation/build.ps1   # 0 warning
powershell -File ai/interpret/validation/smoke.ps1   # pass=190 fail=0
powershell -File ai/code-package/validation/smoke.ps1 # code-cli: pass=635 fail=0
```

## 6. 下一阶段

1. SQL 索引/子查询，并把 `src/sql` 词条接入语句元数据。
2. PHP interface/trait/命名空间；C#/JS/TS/Go/Rust 的完整语法 profile。
3. Python `import/yield`；C++ 完整指针所有权/引用参数与返回值、纯虚多态。
4. 把 662 类元数据迁移到 code 数据库（AGENTS §10），C++ 只保留执行器。
