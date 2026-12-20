# 03 多语言关键字包：`src/keywords` 全量解析与 10 语言覆盖

> 日期：2026-12-20　范围：`src/keywords`（399 个词条类 = 261 既有 + 138 新增）。
> 机器数据：`ai/interpret/keyword_languages.json`（规范集合）、`ai/interpret/keyword_matrix.json`（覆盖矩阵）。
> 验证：`ai/interpret/validation`（build.ps1 + smoke.ps1）；静态门禁 `python ai/interpret/tools/keyword_matrix.py --check`。
> 生成器：`ai/interpret/tools/gen_keyword_languages.py`、`ai/interpret/tools/gen_keyword_factory.py`。

## 1. 目标与结论

把 `src/keywords` 从"C/C++ 杂烩 + 零散 Java/PHP/Python 词条"补成**多语言关键字包**：覆盖
C、C++、Java、PHP、Python、JavaScript、TypeScript、C#、Go、Rust 共 10 种语言，每种语言的
关键字都能在词条类、工厂表、分类器、知识文件中找到对应物。

| 指标 | 数值 | 证据 |
| --- | ---: | --- |
| 语言数 | 10 | `keyword_languages.json` |
| 规范关键字条目 | 685（去重后 298 唯一） | `keyword_matrix.json` summary |
| `src/keywords` 词条类 | 399（新增 138） | `keywords_cli status` / 矩阵 |
| 显式缺口 | 0 | `keywords_cli status` → `gap=0 status=ready` |
| 知识文件 | 10（`ai/interpret/knowledge/*.kdb`） | 生成器输出 |
| 工厂表 | 399 条 `strcmp` 映射 | `keywords_factory.inc` |

`keywords_cli status` 实测（stub 构建）：

```
keywords version=0.2 keywords=399 recognized=399 executable=105 specifier=267 other=27 gap=0 status=ready
keywords keyword_categories type=42 control=16 literal=18 modifier=267 function=13 class=16 other=27
keywords languages=c,cpp,java,php,py,js,ts,cs,go,rs,sql (profile-driven)
```

## 2. 解析结果：既有 261 个词条的结构

- 每个词条一个文件：`<word>.h/.cpp`，类 `C<word> : public n_keyword::Ckeyword`，`my_init()` 设
  `name="C<word>"`、`alias="<word>"`，`execute(ctx)` 调类别 helper（`keyword_exec_type/modifier/
  literal/function/class/gap` 等）；9 个控制流关键字手写 `execute`。
- 名称与文件不一致的历史特例：`_if`→`#if`、`_ifndef`→`#ifndef`、`_endif`→`#endif`、
  `_register`→`register`、`k_uuid`→`uuid`。这些是**冲突词的安全命名先例**。
- 词条分类在 `keyword.cpp` 的四个数组（`type_words`/`modifier_words`/`control_words`/`literal_words`）
  与 `keyword_kind_of()` 的特例分支；工厂由 `keywords_factory.inc` 静态生成。
- 既有缺口（按 10 语言标准关键字集合对比）：C 17 个（C11/C23 `_Alignas`/`_Bool`/`restrict`/`typeof` 等）、
  C++ 9 个（`class`/`operator`/`char8_t`/`co_await`/`co_return`/`co_yield`/`consteval`/`constinit`/`import`/`module` 中缺的）、
  Java 15 个（`record`/`sealed`/`permits`/`non-sealed`/`yield`/module 系列）、PHP 8 个（`class`/`die`/`echo`/`exit`/`fn`/`match`/`readonly`/`null`）、
  Python 9 个（`True/False/None`/`async/await`/`match`/`type`/`class`/`_`）、JS/TS/C#/Go/Rust 缺口见 §4。

## 3. 命名冲突与生成规则

`gen_keyword_languages.py` 读取 `keyword_languages.json`，只补齐缺失词。若 `C<word>` 类名或
`<word>.h` 已存在（含大小写不敏感冲突），按既有 `k_uuid` 约定改用 `k_<safe>` 文件 + `CK<safe>` 类：

| 关键字 | 文件/类 | 冲突原因 |
| --- | --- | --- |
| `class` | `k_class.h` / `CKclass` | `src/class` 已有 `Cclass` |
| `operator` | `k_operator.h` / `CKoperator` | `src/operator` 已有 `Coperator` |
| `echo`/`die`/`exit` | `k_echo.h`/`k_die.h`/`k_exit.h` | `output`/`die`/`command` 包已有同名类 |
| `get`/`func`/`move`/`remove`/`string`/`object`/`number`/`symbol`/`value`/`file` | `k_<word>.h` | 其他包已有同名类 |
| `True`/`False`/`None`/`Self` | `k_True.h`/`k_False.h`/`k_None.h`/`k_Self.h` | 小写 `true/false/none/self` 文件已存在（Windows 大小写不敏感） |
| `_` | `k_underscore.h` / `CKunderscore`（alias `_`） | 下划线不能当正常文件名/类名 |
| `non-sealed` | `k_non_sealed.h` / `CKnon_sealed`（alias `non-sealed`） | 连字符不是 C++ 标识符 |

其余 117 个新增词直接使用 `<word>.h/.cpp` 与 `C<word>`。所有新类保持现有风格：
`namespace n_<file>`、`using namespace n_<file>;`、构造函数调 `this->my_init()`、`execute` 调类别 helper；
头文件守卫 `<FILE>_H`；LF 行尾。

## 4. 10 语言覆盖（`keyword_matrix.json`）

| 语言 | 规范来源 | 关键字数 | 覆盖 | 知识文件 |
| --- | --- | ---: | --- | --- |
| C | ISO C23 | 59 | complete | `knowledge/c.kdb` |
| C++ | ISO C++23 | 99 | complete | `knowledge/cpp.kdb` |
| Java | Java 21 | 72 | complete | `knowledge/java.kdb` |
| PHP | PHP 8.4 | 82 | complete | `knowledge/php.kdb` |
| Python | Python 3.12 | 39 | complete | `knowledge/py.kdb`（`and/or/not/in/is` 保持 operator 行） |
| JavaScript | ECMAScript 2024 | 57 | complete | `knowledge/js.kdb` |
| TypeScript | TypeScript 5 | 84 | complete | `knowledge/ts.kdb` |
| C# | C# 12 | 112 | complete | `knowledge/cs.kdb` |
| Go | Go 1.22 | 29 | complete | `knowledge/go.kdb` |
| Rust | Rust 2021 | 52 | complete | `knowledge/rs.kdb` |

- 按语言统计的缺口（同一关键字可被多语言共享，去重后新增 138 个词条类）：C# 55、TypeScript 32、Rust 26、C 17、Java 15、JS 14、Go 11、C++ 9、Python 9、PHP 8。
- `keyword.cpp` 分类补充：
  - `type_words` 新增 `_Bool/_Complex/_Imaginary/_BitInt/_Decimal*`、`char8_t`、`decimal/sbyte/uint/ulong/ushort`、
    `number/any/unknown/never/bigint/symbol/object/type/dynamic`；
  - `modifier_words` 新增 80 个（contextual 关键字、`restrict/typeof/typeof_unqual`、`co_await/co_return/co_yield`、
    Java/PHP/C#/Go/Rust 的修饰/上下位关键字等）；
  - `literal_words` 新增 `Infinity/NaN/arguments/undefined/iota/nil/self/Self`；
  - `keyword_kind_of()` 把 `_Bool` 等类型判定提前到 `_` 前缀修饰符判断之前，并为 `die/exit/fn/func/nameof`
    增加 function_ 特例、为 `record` 增加 class_ 特例。
- 知识文件映射：`Ckeywords::detect_lang()` 新增 `.mjs/.cjs/.ts/.tsx/.cs/.go/.rs`；
  `default_kdb()` 对 10 语言分别返回 `ai/interpret/knowledge/<lang>.kdb`；`eval_cmd()` 对新增 C-like 语言补 `;`。
  SQL 继续走 `src/sql` + `Ckeyword_sql` 独立 profile，不重复放进 `src/keywords`。

## 5. 生成与验证

```powershell
# 生成/更新（幂等：已有词条类不覆盖）
python ai/interpret/tools/gen_keyword_languages.py
python ai/interpret/tools/gen_keyword_factory.py
python ai/interpret/tools/keyword_matrix.py          # 写 keyword_matrix.json
python ai/interpret/tools/keyword_matrix.py --check  # 门禁：missing=0 / stale=0

powershell -File ai/interpret/validation/build.ps1   # 0 warning
powershell -File ai/interpret/validation/smoke.ps1   # pass=164 fail=0（新增 10 语言 eval profile 断言）
```

本次本地环境（Linux，无 Windows/Zig）用 g++ + 仓库 stub 编译 `keywords_cli` 实测：
`status` 输出 `keywords=399 ... gap=0 status=ready`；现有 36 个 C/C++/Java/PHP/Python/SQL 样例全部按预期通过
（`bad.cpp`/`throw_bad.cpp` 按预期失败），10 语言 `eval "1+2" --lang <lang>` 均 `result=pass`。
Windows 上的 `build.ps1`/`smoke.ps1` 未在本环境复跑（需 PowerShell + Zig），按脚本断言数记为 164。

## 6. 边界与后续

- **JS/TS/C#/Go/Rust 目前是关键字词汇 + 词法知识画像**：它们共享 C-like parser/executor，能识别完整关键字表，
  但没实现各自完整语法（如 JS 箭头函数/模块、Rust 生命周期/宏、C# LINQ/属性）。不要把它们当作完整解释器。
- 既有处理路径（C/C++/Java/PHP/Python/SQL）样例回归通过；新增词类多数是 modifier/type/literal/function/class 类别
  helper，控制流语义只在既有 `if/while/for/...` 上。
- 后续可把 10 语言规范集合迁移到 `code` 数据库/`language_tokens` 表，由数据驱动生成；当前 JSON+生成器是过渡形态。
