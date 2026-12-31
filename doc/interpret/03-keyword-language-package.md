# 03 多语言关键字包：`src/keywords` 全量解析与 22 语言覆盖

> 日期：2026-12-21　范围：`src/keywords`（662 个词条类 = 399 既有 + 263 新增）。
> 机器数据：`ai/interpret/keyword_languages.json`（规范集合）、`ai/interpret/keyword_matrix.json`（覆盖矩阵）。
> 验证：`ai/interpret/validation`（build.ps1 + smoke.ps1）；静态门禁 `python ai/interpret/tools/keyword_matrix.py --check`。
> 生成器：`ai/interpret/tools/gen_keyword_languages.py`、`ai/interpret/tools/gen_keyword_factory.py`。

## 1. 目标与结论

把 `src/keywords` 补成**常用语言关键字包**：在原有 C、C++、Java、PHP、Python、JavaScript、TypeScript、
C#、Go、Rust 10 语言基础上，新增 Objective-C、Swift、Kotlin、Ruby、Perl、Lua、Shell（Bash/POSIX）、
Scala、Dart、R、MATLAB、Groovy 12 种语言，共 **22 种**。每种语言的规范关键字都能在词条类、工厂表、
分类器、知识文件中找到对应物；SQL 继续由 `src/sql` + `Ckeyword_sql` 独立承担，不重复放入本包。

| 指标 | 数值 | 证据 |
| --- | ---: | --- |
| 语言数 | 22 | `keyword_languages.json` |
| 规范关键字条目 | 1,412（去重后 564 唯一） | `keyword_matrix.json` summary |
| `src/keywords` 词条类 | 662（本轮新增 263） | `keywords_cli status` / 矩阵 |
| 显式缺口 | 0 | `keyword_matrix.json` missing/knowledge/factory=0 |
| 知识文件 | 22（`ai/interpret/knowledge/*.kdb`） | 生成器输出 |
| 工厂表 | 662 条 `strcmp` 映射 | `keywords_factory.inc` |

`keywords_cli status` 实测（stub 构建）：

```
keywords version=0.2 keywords=662 recognized=662 executable=132 specifier=503 other=27 gap=0 status=ready
keywords keyword_categories type=55 control=16 literal=30 modifier=503 function=15 class=16 other=27
keywords languages=c,cpp,java,php,py,js,ts,cs,go,rs,objc,swift,kotlin,ruby,perl,lua,sh,scala,dart,r,matlab,groovy,sql (profile-driven)
```

## 2. 词条结构与生成规则

- 每个词条一个文件：`<word>.h/.cpp`（冲突时 `k_<safe>.h/.cpp`），类 `C<word> : public n_keyword::Ckeyword`，
  `my_init()` 设 `name`/`alias`，`execute(ctx)` 调类别 helper；9 个控制流关键字手写 `execute`。
- 词条分类在 `keyword.cpp` 的数组（`type_words`/`modifier_words`/`control_words`/`literal_words`）
  与 `keyword_kind_of()` 特例分支；工厂由 `keywords_factory.inc` 静态生成。
- 本轮新增 727 个规范关键字条目：其中 461 个已存在于原 10 语言，266 个为新词；新词中 3 个由既有别名
  覆盖（`k_*` 等），263 个新建类。263 个新类按 helper 分类为 type 13、literal 12、function 2
  （`printf`/`say`）、modifier 236。
- 命名规则（`gen_keyword_languages.py`）：
  - 全程预留 `src/**` 已有文件基名（大小写不敏感）和全库 `class C*` 名称，避免 Windows 大小写冲突 /
    目标文件重名 / 同名类；
  - 冲突时使用 `k_<safe>` 文件 + `CK<safe>` 类，或 `k_<safe>_2` 二次后缀；`@interface`、`#available`、
    `!in`、`defined?` 等非标识符词也走安全命名；
  - Windows 保留设备名（`NULL` 等）同样走 `k_` 前缀；`@available` 与 `#available`、`protocol` 与
    `Protocol`、`begin` 与 `BEGIN` 均得到不同文件/类/guard；
  - 头文件 guard 由 `UPPER(file_base)_H` 生成，并从全库既有 guard 去重（`K_CLASS_H_2`、`K_FALSE_H_2`、
    `K_TRUE_H_2`）；
  - 6 组大小写冲突已消除（2026-12-31）：大写变体改用 `k_Class_2`/`k_FALSE_2`/`k_TRUE_2`
    （保留 `CKClass`/`CKFALSE`/`CKTRUE` 与 `Class`/`FALSE`/`TRUE` 别名），小写 `k_class`/`k_False`/`k_True`
    不变；Windows 检出不再互相覆盖。`gen_keyword_languages.py` 的 `OVERRIDES` 固定这 3 个安全文件名。

## 3. 22 语言覆盖（`keyword_matrix.json`）

| 语言 | 规范 | 关键字数 | 知识文件 |
| --- | --- | ---: | --- |
| C | ISO C23 | 59 | `knowledge/c.kdb` |
| C++ | ISO C++23 | 99 | `knowledge/cpp.kdb` |
| Java | Java 21 | 72 | `knowledge/java.kdb` |
| PHP | PHP 8.4 | 82 | `knowledge/php.kdb` |
| Python | Python 3.12 | 39 | `knowledge/py.kdb`（`and/or/not/in/is` 保持 operator 行） |
| JavaScript | ECMAScript 2024 | 57 | `knowledge/js.kdb` |
| TypeScript | TypeScript 5 | 84 | `knowledge/ts.kdb` |
| C# | C# 12 | 112 | `knowledge/cs.kdb` |
| Go | Go 1.22 | 29 | `knowledge/go.kdb` |
| Rust | Rust 2021 | 52 | `knowledge/rs.kdb` |
| Objective-C | Objective-C 2.0 (clang) | 124 | `knowledge/objc.kdb` |
| Swift | Swift 5.9 | 101 | `knowledge/swift.kdb` |
| Kotlin | Kotlin 1.9 | 79 | `knowledge/kotlin.kdb` |
| Ruby | Ruby 3.2 | 45 | `knowledge/ruby.kdb` |
| Perl | Perl 5.38 | 58 | `knowledge/perl.kdb` |
| Lua | Lua 5.4 | 23 | `knowledge/lua.kdb` |
| Shell (Bash/POSIX) | POSIX sh / Bash 5 | 74 | `knowledge/shell.kdb` |
| Scala | Scala 3 | 53 | `knowledge/scala.kdb` |
| Dart | Dart 3 | 66 | `knowledge/dart.kdb` |
| R | R 4.4 | 22 | `knowledge/r.kdb` |
| MATLAB | MATLAB R2023b | 24 | `knowledge/matlab.kdb` |
| Groovy | Groovy 4 | 58 | `knowledge/groovy.kdb` |

- `keyword.cpp` 分类补充：新增 `type_words` 13 个（`id/Class/SEL/IMP/BOOL/instancetype/Any/AnyObject/
  Never/Void/Type/Protocol/Function`）、`literal_words` 12 个（`YES/NO/Nil/NULL/TRUE/FALSE/Inf/NA*`）、
  `modifier_words` 236 个（ObjC/Swift/Kotlin/Ruby/Perl/Lua/Shell/Scala/Dart/R/MATLAB/Groovy 的声明、
  修饰、上下文与内建词）、function 特例 `printf`/`say`。
- 知识文件映射：`Ckeywords::detect_lang()` 新增 `.m/.mm→objc`、`.swift`、`.kt/.kts`、`.rb`、`.pl/.pm`、
  `.lua`、`.sh/.bash`、`.scala/.sc`、`.dart`、`.r`、`.groovy/.gvy`；`.m` 按 Objective-C 处理，
  MATLAB 源文件请显式 `--lang matlab`。`default_kdb()` 对 22 语言返回对应 `knowledge/<lang>.kdb`。
- 新增 `--lang` 别名：`objective-c/objectivec`、`kt`、`rb`、`pl`、`shell/bash`。

## 4. 生成与验证

```powershell
# 生成/更新（幂等：已有词条类不覆盖）
python ai/interpret/tools/gen_keyword_languages.py
python ai/interpret/tools/gen_keyword_factory.py
python ai/interpret/tools/keyword_matrix.py          # 写 keyword_matrix.json
python ai/interpret/tools/keyword_matrix.py --check  # 门禁：missing=0 / stale=0

powershell -File ai/interpret/validation/build.ps1   # 0 warning
powershell -File ai/interpret/validation/smoke.ps1   # 190 项断言（新增 12 语言 eval profile）
```

- Linux 侧用 g++ + 仓库 stub 构建 `keywords_cli` 验证：`status` 输出 `keywords=662 ... gap=0 status=ready`；
  全部既有 C/C++/Java/PHP/Python/SQL 样例按预期通过（`bad.cpp`/`throw_bad.cpp` 按预期失败），
  22 语言 `eval "1+2" --lang <lang>` 全部 `result=pass`。
- 全部 662 个 `src/keywords/*.cpp` 在真实 `object.h` 头下逐个 `-fsyntax-only` 通过；`keyword_matrix --check`
  返回 `languages=22 keywords=1412 unique=564 classes=662 missing=0 knowledge_missing=0 factory_missing=0 stale=0`。
- Windows `build.ps1`/`smoke.ps1`（PowerShell + Zig）未在本机复跑；按脚本断言数记为 190。

## 5. 边界

- 新增 12 语言与 JS/TS/C#/Go/Rust 一样是**关键字词汇 + 词法知识画像**，共享 C-like parser/executor；
  没有实现各自完整语法/语义（如 ObjC 消息发送、Swift 可选绑定、Kotlin 协程、Ruby 块、Shell 管道、
  MATLAB 矩阵语法）。不要把它们当作完整解释器。
- Objective-C 的 `@try`/`@interface`/`#available` 等非普通标识符词已进入词条类/知识文件/矩阵；
  现有 CcodeLexer 以普通标识符切词，不保证在源码解析中识别带 `@`/`#` 的整词，完整 ObjC 语法仍需后续
  lexer/parser 扩展。
- `R` 的 `<-`、Scala `=>`/`<-`、Shell `[[`/`]]`/`!` 等符号关键字未作为词条类；它们是运算符/语法符号层，
  后续可在 knowledge operator 行中扩展。
- SQL 继续由 `src/sql`（185 词条）+ `Ckeyword_sql` 独立覆盖，不重复进入 `keyword_languages.json`。
- 关键字规范集合与知识文件仍是 JSON + 生成器的过渡形态；后续可迁到 `code` 数据库的 language/token 表。
