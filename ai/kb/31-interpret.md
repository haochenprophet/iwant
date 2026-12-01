# 31 interpret —— src/keywords 多语言解释器

> 2026-12-01　状态：C/C++/Java/PHP/Python/SQL 子集可运行；102/102 冒烟；code 包 587/587 无回归。
> 设计细节见 [doc/interpret/01-design.md](../../doc/interpret/01-design.md)，验证资产在 [ai/interpret](../../ai/interpret/)。

## 1. 一句话

`src/keywords` 不再只是词表：它包含 `Cvalue/Cscope/Ccontext` 运行时、`Ckeyword_tree` 扫描树、`Ckeyword_exec` 递归执行器、`Ckeywords` 命令对象，以及 261 个带 `execute(n_keyword::Ccontext*)` 的词条类。**解释器主功能全部在本包**，没有独立 `src/interpret` 包。

## 2. 关键类

| 类 | 文件 | 职责 |
| --- | --- | --- |
| `Cvalue` | `keyword_value.h/.cpp` | 运行时值：none/bool/int/real/string/array/object |
| `Cscope` / `Cfunction` | `keyword_scope.h/.cpp` | 作用域链；`Cfunction::result/call_count` 保存函数独立结果 |
| `Ccontext` | `keyword_context.h/.cpp` | 抽象上下文：作用域、控制流、结果、预算、AST 回调 |
| `Ckeyword` / `KeywordKind` | `keyword.h/.cpp` | 261 类基类；分类、结果、类别 helper、类别入口 |
| `Ckeyword_node` | `keyword_node.h/.cpp` | 代码树节点：kind/value/children/result/keyword |
| `Ckeyword_tree` | `keyword_tree.h/.cpp` | `CodeNode` → 对象树，绑定关键字对象 |
| `Ckeyword_exec` | `keyword_exec.h/.cpp` | 表达式求值、函数调用、内建函数、控制流 |
| `Ckeywords` | `keywords.h/.cpp` | 命令对象：run/eval/trace/status |
| `Ckeyword_sql` | `keyword_sql.h/.cpp` | SQL profile：内存表 + CREATE/INSERT/SELECT/UPDATE/DELETE |

## 3. 关键字覆盖

`keywords_cli.exe status` 实测：

```
keywords=261 recognized=250 executable=61 specifier=163 other=26 gap=11 status=partial
```

- 261 个类全部有 `execute()` 入口；`if/while/do/for/switch/return/break/continue/pass` 在各自 `.cpp` 直接操作 `Ccontext`。
- 163 个说明符（`const/static/public/__declspec/...`）被接受为无运行时效果的修饰符。
- 11 个显式缺口：`#if/#ifndef/#endif`、PHP `end*`、`instanceof`；输出 `[gap]`，不伪装成功。

## 4. 语言 profile

| 语言 | 命令 | 状态 |
| --- | --- | --- |
| C | `--lang c` | C-like 子集 |
| C++ | `--lang cpp` | C-like 子集 |
| Java | `--lang java` | `java.kdb` 语句/表达式子集 |
| PHP | `--lang php` | `$` 变量、`echo`、`function`、算术/赋值/循环 |
| Python | `--lang py` | 缩进子集（break/continue、try/except/finally、with、class/__init__、raise/assert、word operators） |
| SQL | `--lang sql` | CREATE/INSERT/SELECT/UPDATE/DELETE/JOIN/LEFT JOIN（WHERE/ORDER BY/LIMIT） |

## 5. 验证

```powershell
powershell -File ai/interpret/validation/build.ps1   # 0 warning
powershell -File ai/interpret/validation/smoke.ps1   # pass=102 fail=0
powershell -File ai/code-package/validation/smoke.ps1 # code-cli: pass=587 fail=0
```

## 6. 下一阶段

1. SQL 索引/事务/子查询，并把 `src/sql` 词条接入语句元数据。
2. PHP class/foreach/替代语法；C# 等 C-like profile。
3. Python `lambda/import/yield`；C++ 多继承/虚函数/完整指针语义。
4. 把 261 类元数据迁移到 code 数据库（AGENTS §10），C++ 只保留执行器。
