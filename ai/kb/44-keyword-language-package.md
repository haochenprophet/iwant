# 44 多语言关键字包（src/keywords，22 语言 / 662 词条类）

> 文档：[doc/interpret/03-keyword-language-package.md](../doc/interpret/03-keyword-language-package.md)
> 矩阵：`ai/interpret/keyword_matrix.json`（22 语言 / 1,412 条规范关键字 / 564 唯一 / 662 词条类 / missing=0）
> 规范数据：`ai/interpret/keyword_languages.json`；知识文件：`ai/interpret/knowledge/*.kdb`
> 验证：`ai/interpret/validation`（build.ps1 + smoke.ps1，190 断言）+ `python ai/interpret/tools/keyword_matrix.py --check`

## 1. 当前覆盖

在既有 10 语言 / 399 类（C、C++、Java、PHP、Python、JavaScript、TypeScript、C#、Go、Rust）基础上，
本轮新增 12 语言 / 263 类：Objective-C、Swift、Kotlin、Ruby、Perl、Lua、Shell（Bash/POSIX）、Scala、
Dart、R、MATLAB、Groovy。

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
| Objective-C 2.0 | 124 | `objc.kdb` |
| Swift 5.9 | 101 | `swift.kdb` |
| Kotlin 1.9 | 79 | `kotlin.kdb` |
| Ruby 3.2 | 45 | `ruby.kdb` |
| Perl 5.38 | 58 | `perl.kdb` |
| Lua 5.4 | 23 | `lua.kdb` |
| Shell (Bash/POSIX) | 74 | `shell.kdb` |
| Scala 3 | 53 | `scala.kdb` |
| Dart 3 | 66 | `dart.kdb` |
| R 4.4 | 22 | `r.kdb` |
| MATLAB R2023b | 24 | `matlab.kdb` |
| Groovy 4 | 58 | `groovy.kdb` |

SQL 继续由 `src/sql`（185 词条）+ `Ckeyword_sql` 承担，不重复放入 `src/keywords`。

## 2. 本轮改动点

| 位置 | 内容 |
| --- | --- |
| `ai/interpret/keyword_languages.json` | 追加 12 语言规范集合（共 1,412 条 / 564 唯一，新增 727 条） |
| `src/keywords/*.h/.cpp` | 新增 263 个词条类：type 13、literal 12、function 2、modifier 236；含 ObjC `@...`、Swift `#...`、Kotlin `!in`、Ruby `defined?` 等安全命名 |
| `ai/interpret/tools/gen_keyword_languages.py` | 预留全库文件基名/类名/guard（大小写不敏感、Windows 保留名、`@/#/!/?` 安全名、二次后缀）；新增 12 语言版本/类型/字面量/函数分类 |
| `src/keywords/keyword.cpp` | `type_words` +13、`literal_words` +12、`modifier_words` +236；function 特例加 `printf`/`say` |
| `src/keywords/keywords.cpp` | `detect_lang` 增 `.m/.mm/.swift/.kt/.kts/.rb/.pl/.pm/.lua/.sh/.bash/.scala/.sc/.dart/.r/.groovy/.gvy`；`default_kdb` 映射 22 语言；status/help languages 更新 |
| `src/keywords/keywords_factory.inc` | `gen_keyword_factory.py` 重新生成：662 条别名工厂 + `keyword_words[]` |
| `ai/interpret/knowledge/*.kdb` | 新增 12 份知识文件，共 22 份 |
| `ai/interpret/tools/keyword_matrix.py` | `keyword_matrix=pass languages=22 keywords=1412 unique=564 classes=662 missing=0 knowledge_missing=0 factory_missing=0 stale=0` |
| `ai/interpret/validation/smoke.ps1` | status 断言更新为 662 / 22 语言（含 sql）；22 语言 `eval '1+2'` 断言，共 190 项 |
| `winIwant` 工程 | `vs_project_sync.py` 同步 526 个新文件；6 组 keyword 大小写冲突中 3 组已改名为 `_2` 文件消除（2026-12-31），其余 `.obj` 重名加 `<ObjectFileName>`；`vs_project_sync.py` 改为 POSIX 相对路径，Windows `--check` 通过 |

## 3. 证据

```
keywords version=0.2 keywords=662 recognized=662 executable=132 specifier=503 other=27 gap=0 status=ready
keywords keyword_categories type=55 control=16 literal=30 modifier=503 function=15 class=16 other=27
keywords languages=c,cpp,java,php,py,js,ts,cs,go,rs,objc,swift,kotlin,ruby,perl,lua,sh,scala,dart,r,matlab,groovy,sql (profile-driven)
keyword_matrix=pass languages=22 keywords=1412 unique=564 classes=662 missing=0 knowledge_missing=0 factory_missing=0 stale=0
```

- 全部 662 个 `src/keywords/*.cpp` 在真实 `object.h` 下编译通过；Linux g++ + stub 编译 `keywords_cli`
  后运行既有样例与 22 语言 `eval "1+2"` 验证（Windows PowerShell 脚本未在本机复跑）。
- 生成器幂等：再次运行 `classes_created=0 knowledge_written=0`；`vs_project_sync --check` 通过。

## 4. 边界

- 新增 12 语言只覆盖**关键字词汇 + 词法知识画像**，共享 C-like parser/executor；未实现各自完整语法
  （ObjC 消息发送、Swift 可选绑定、Kotlin 协程、Ruby 块、Shell 管道、MATLAB 矩阵语法等）。
- `@interface`/`#available` 等带符号词已入库与矩阵，但当前 CcodeLexer 按普通标识符切词，完整 ObjC/Swift
  语法需后续 lexer/parser 扩展；R `<-`、Scala `=>`、Shell `[[` 等符号未作为词条类。
- `.m` 扩展名自动识别为 Objective-C；MATLAB 请显式 `--lang matlab`。
- 关键字规范仍以 JSON + 生成器承载，后续按 AGENTS §10 可迁到 code 数据库 language/token 表。

## 5. 相关

- `doc/interpret/03-keyword-language-package.md`、`ai/interpret/README.md`、`ai/kb/31-interpret.md`
- `ai/interpret/keyword_matrix.json`、`ai/interpret/keyword_languages.json`
