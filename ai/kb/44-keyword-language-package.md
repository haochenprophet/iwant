# 44 多语言关键字包（src/keywords，10 语言 / 399 词条类）

> 文档：[doc/interpret/03-keyword-language-package.md](../doc/interpret/03-keyword-language-package.md)
> 矩阵：`ai/interpret/keyword_matrix.json`（10 语言 / 685 条规范关键字 / 298 唯一 / 399 词条类 / missing=0）
> 规范数据：`ai/interpret/keyword_languages.json`；知识文件：`ai/interpret/knowledge/*.kdb`
> 验证：`ai/interpret/validation`（build.ps1 + smoke.ps1，164 断言）+ `python ai/interpret/tools/keyword_matrix.py --check`

## 1. 本次做了什么

在既有 `src/keywords` 的 261 个词条类基础上，全面解析 `src/keywords/*.cpp` 的 `class/name/alias/execute`
与 `keyword.cpp` 的分类数组，补齐 138 个缺失关键字类，形成覆盖以下 10 种语言的"关键字包"：

| 语言 | 关键字数 | 知识文件 |
| --- | ---: | --- |
| C (C23) | 59 | `c.kdb` |
| C++ (C++23) | 99 | `cpp.kdb` |
| Java 21 | 72 | `java.kdb` |
| PHP 8.4 | 82 | `php.kdb` |
| Python 3.12 | 39 | `py.kdb`（`and/or/not/in/is` 为 operator 行） |
| JavaScript (ES2024) | 57 | `js.kdb` |
| TypeScript 5 | 84 | `ts.kdb` |
| C# 12 | 112 | `cs.kdb` |
| Go 1.22 | 29 | `go.kdb` |
| Rust 2021 | 52 | `rs.kdb` |

SQL 继续由 `src/sql`（185 词条）+ `Ckeyword_sql` 承担，不重复放入 `src/keywords`。

## 2. 改动点

| 位置 | 内容 |
| --- | --- |
| `src/keywords/*.h/.cpp` | 新增 138 个词条类；冲突词按既有 `k_uuid` 先例使用 `k_<safe>` 文件 + `CK<safe>` 类（`class/operator/echo/die/exit/get/func/move/remove/string/object/number/symbol/value/file/True/False/None/Self/_/non-sealed`）；其余用 `<word>.h` + `C<word>` |
| `src/keywords/keyword.cpp` | `type_words`/`modifier_words`/`literal_words` 补全；`keyword_kind_of` 中类型判断先于 `_` 前缀修饰符；新增 function_ 特例 `die/exit/fn/func/nameof`、class_ 特例 `record` |
| `src/keywords/keywords.cpp` | `status` 动态统计 `keywords=399`、languages 列表扩展；`detect_lang` 增 `.mjs/.cjs/.ts/.tsx/.cs/.go/.rs`；`default_kdb` 映射 10 语言知识文件；`eval_cmd` 为新 C-like 语言补 `;` |
| `src/keywords/keywords_factory.inc` | 由 `gen_keyword_factory.py` 重新生成：399 条别名工厂 + `keyword_words[]` |
| `ai/interpret/keyword_languages.json` | 10 语言规范关键字集合（机器可读单一来源） |
| `ai/interpret/knowledge/*.kdb` | 10 份完整关键字/运算符知识文件（生成物，勿手改） |
| `ai/interpret/tools/gen_keyword_languages.py` | 生成缺失类与知识文件（幂等；已有类不覆盖） |
| `ai/interpret/tools/keyword_matrix.py` | 扫描 `src/keywords/*.cpp` + 工厂 + 知识文件，产出/校验 `keyword_matrix.json` |
| `ai/interpret/validation/smoke.ps1` | status 断言更新为 399/新 languages；新增 10 语言 `eval '1+2'` 断言（144→164） |

## 3. 证据

```
keywords version=0.2 keywords=399 recognized=399 executable=105 specifier=267 other=27 gap=0 status=ready
keywords keyword_categories type=42 control=16 literal=18 modifier=267 function=13 class=16 other=27
keywords languages=c,cpp,java,php,py,js,ts,cs,go,rs,sql (profile-driven)
keyword_matrix=pass languages=10 keywords=685 unique=298 classes=399 missing=0 knowledge_missing=0 factory_missing=0 stale=0
```

本机（Linux，无 Windows/Zig）用 g++ + 仓库 stub 编译 `keywords_cli` 验证：36 个既有样例全部按预期通过
（`bad.cpp`/`throw_bad.cpp` 按预期 fail），10 语言 `eval "1+2" --lang <lang>` 全部 `result=pass`。
Windows PowerShell `build.ps1`/`smoke.ps1` 未在本环境复跑。

## 4. 边界

- JS/TS/C#/Go/Rust 只覆盖**关键字词汇 + 词法知识画像**，共享 C-like parser/executor；各自完整语法（JS 箭头/模块、
  Rust 生命周期/宏、C# LINQ/属性等）未实现，不得声称这些语言可完整执行。
- 10 语言关键字仍以 C++ 词条类 + JSON 数据承载；后续按 AGENTS §10 可迁移到 `code` 数据库的 language/token 表，
  C++ 只保留 `Ckeyword` 执行器。

## 5. 相关

- `ai/kb/31-interpret.md`（解释器总览，已同步 399 类数字）
- `doc/interpret/01-design.md` §8、`doc/interpret/03-keyword-language-package.md`
- `ai/interpret/keyword_matrix.json`、`ai/interpret/keyword_languages.json`
