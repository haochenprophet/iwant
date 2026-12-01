---
name: iwant-code-database
description: 处理 iwant 的 code 数据库（database/code.sql）或 src/code 包、或要做"多语言语法/语义识别、转换、代码生成、验证、调试"时加载。给出 v2/v3 表设计、可执行 DDL、code 包引擎化方案、16 语言流水线，以及 P0–P157 已落地实现（19 动作/17 命令、双语言 C-like+Python、497/497 断言、capability 34 条；维护冻结）。
---

# iwant code-database：`code` 库 + `src/code` 包的事实卡与行动规程

> 状态：**P0–P106 已完成并冻结（维护期）**（2026-11-30）；code 包 **632/632** 断言、编译 0 warning；
> capability **35 条（35 supported / 0 partial / 0 planned）**；工具 **34 个 code 工具 + 5 个 file 工具**；
> 文档 **`01`–`101`**（P104 后）；file 包 60/12/39 无回归；双语言：C-like（cpp）+ Python 缩进语法闭环。
> 一页入门见 `doc/code-database/DEVELOPER-GUIDE.md`，冻结归档见 `doc/code-database/100-p103-freeze.md`。


## 何时用我

- 要改 `database/code.sql` / `code_d.sql`，或建 `code` 库新表
- 要改 `src/code/`（`Ccode` 命令对象、16 个 worker、19 行动作表）或 `ai/code-package/`（验证壳 + 34 个 Python 工具）
- 要做：词法/语法/语义识别、跨语言转换、代码生成、编译验证、调试、代码树、优化
- 要判断"某语言/构造现在支持到哪一步"（`ai/code-package/validation/capability.json`，34 条）或"某构造能不能转"（DB 侧 `transform_rule`/`construct_map`）

## 三分钟事实基线

| 事实 | 值 | 位置 |
| --- | --- | --- |
| 旧库 | 7 表：`type`(24)、`lang`(2)、`string`(565)、`token_type`(5)；`token/class/temp` 全空 | `database/code.sql` |
| 旧库定位 | 语言/文件类型 + 词法类别 + i18n 的雏形；语法/语义/模板未落地 | `01-audit-and-vision.md` |
| `src/code` | **166 文件**；`Ccode` 命令对象 + **16 个 worker**；动作表 **19 行**（3 legacy 生成 + 16 intel，末行全 0 锚点，`CODE_ACTION_COUNT`=20） | `src/code/`、`code_action.i` |
| 当前命令 | **18 条**（16 条 intel 动作 + `help`）；旧 `code <src_path> <pack> <action>` 生成行为保持兼容 | `code.cpp`、`DEVELOPER-GUIDE.md` §3 |
| 双语言能力 | C-like：声明/表达式/if/while/for/do-while/break-continue/函数/调用/数组/下标/左值/return/switch/class 成员/指针/struct/enum/typedef；Python：def/if/elif/else/while/for-in/return/赋值/pass + 行内 suite + 多行括号，`parse/check/gen py/verify py` 闭环 | `capability.json` |
| 能力矩阵 | `capability.json` **34 条**：33 supported / 0 partial / **1 planned**（`mysql-smoke`，本机无 MySQL） | `capability_check.py` |
| v2 设计 | 33 表 / 16 语言 / 10 词法类 / 24 IR op / 15 动作 | `02-database-design.md` |
| DDL / 迁移 | MySQL 8.0 可直接执行 + 种子；旧表改名 `legacy_*` + 视图，幂等 | `code_v2.sql`、`code_v2_migrate.sql` |
| 数据层 | **11 个 SQL**（v2 33 表 + 迁移 + 9 个 `code_v3_*`），共 **68 表 / 145 语句**；`.kdb` 知识 6 个 + `actions.kdb`/`selfhost_words.kdb` | `sql_lint.py`、`sql_schema_check.py` |
| 知识格式 | `.kdb` 文本 ↔ JSON ↔ SQL（离线互转 + 往返校验 7/7） | `code_store.*`、`tools/kdb_sql_sync.py` |
| 工具 | **34 个 code 工具 + 5 个 file 工具**（`tools_check` 动态发现 16 项 checker） | `ai/code-package/tools/`、`ai/file-class/tools/` |
| 文档 | 编号文档 **`01`–`101`**（`101` = P104 交付收尾） | `doc/code-database/` |
| 验证壳 | `build.ps1` / `smoke.ps1`（**497** 断言）/ `build_gen.ps1` / stub | `ai/code-package/validation/` |

## 已落地能力（P103 一句话版）

- **tree**：8 语言（cpp/java/python/php/javascript/go/rust/csharp）AST 树 → JSON（`code_tree/1`）/ `code_tree_node` SQL / `tree_find`（exact→contains，`CODE_TREE_FIND_MAX`/`CODE_TREE_FIND_JSON`）/ 5 类 SQL 查询。
- **opt**：8 条规则（const_fold/unary_fold/mul_one/add_zero/mul_zero/if_const/while_zero/dead_after_term）+ `CODE_OPT_RANGE` 范围过滤 + `opt_run` 入库 + `opt_trend` 趋势 + `opt_flow` 一键流水线。
- **help**：数据驱动（`help_text.kdb` + `help_text` 表）**11 主题**；`help` / `help <topic>` / `help all` / `help --json` / `help tools`。
- **SQL**：11 SQL / 68 表 / 145 语句；`sql_lint`、`sql_schema_check`、`sqlite_sim` 离线执行；真实 MySQL 未连（`mysql_smoke=skipped`）。
- **批量**：`opt_flow`/`tree_flow`/`tree_batch_profile`（串行子进程）；`tree_flow --query` 联动查询。
- **门禁**：`build/build_gen` + smoke **505/505** + `tools_check` 动态 **16 项** + `capability_check`/`action_diff`/`doc_links_check`；file 60/12/39。

## 怎么用（标准流程）

1. **读**：`doc/code-database/README.md` → `DEVELOPER-GUIDE.md` → `52-cli-cheatsheet.md`；设计见 `01`–`06`；KB 条目 `ai/kb/25-code-database-kb.md`、`ai/kb/26-selfgen-knowledge-base.md`。
2. **建库**：`mysql -uroot -p < doc/code-database/code_v2.sql`（33 表）；有旧库再跑 `code_v2_migrate.sql`；按需执行 9 个 `code_v3_*.sql`（全库 68 表）。
   本机无 MySQL 时用 `sqlite_sim.py` / `sql_lint.py` / `sql_schema_check.py` 离线校验，`mysql_smoke.py` 会 `skipped`（exit 0）。
3. **改数据**：语言/词法/语法/模板/验证命令一律 `INSERT/UPDATE`，不写死在 C++。
4. **改 C++**：按 `03-code-package-optimization.md` 的类图与动作表；worker 单类单文件、Tab、`this->`、`#if WINDOWS_OS`。
5. **连接（当前离线）**：`CcodeStore` 支持 `.kdb` / JSON / SQL 文本三种来源；真实 MySQL 未连接（无客户端），
   SQL 由 `kdb_sql_sync.py` 生成/解析并在任意 MySQL 8 执行。
6. **跑流水线**：`code <command> ...`；旧 `code <src_path> <pack> <action>` 生成行为保持兼容。
   Python 源支持 `parse/check/gen py/verify py`；`gen cpp` 对 Python 源明确报错（不做伪跨语言翻译）。
   `gen` 支持可选 `[style 0|1]`；`tokenize` 附 `token_stats`；`scan` 附分类汇总；`check` 附 `sem_stats`；
   `tree` 可输出 JSON；`opt` 读 `CODE_OPT_RANGE`；`help` 走 `help_text.kdb`（`CODE_HELP_FILE` 可覆盖）。
7. **验收**：编译 0 warning；`smoke.ps1` **505/505**；`build_gen.ps1` 生成表变体；`tools_check.py` 16 项全绿；旧生成行为不回归。

常用环境变量：`CODE_KDB`、`CODE_CC`、`CODE_PY`、`CODE_INC`、`CODE_HELP_FILE`、`CODE_LANG_PROFILE`、
`CODE_OPT_RANGE`、`CODE_OPT_RULES`、`CODE_TREE_FIND_MAX`、`CODE_TREE_FIND_JSON`。

## 硬规则（源自 AGENTS.md 与历次审计）

- 动作位**纯 `BITn`**，禁止把自然序号写进 `ACTION_T`（stock 包教训：`add_avg=3` 会与 `BIT0|BIT1` 冲突）。
- 表名/列名/语言关键字**不硬编码**在 C++；语言词表来自 `token`，模板来自 `code_template`。
- 旧表只改名不删；迁移脚本必须幂等；迁移前 `mysqldump` 备份。
- 解析/AST/符号写入用**单事务**，失败回滚，不留半棵树（DB 侧设计约束；当前离线执行）。
- 转换不支持必须显式报错 + TODO，不允许静默丢语义。
- 验证/调试调用外部工具必须**超时 + 输出上限 + 隔离工作目录**，禁止 `system()` 拼命令。
- 能力矩阵不做假承诺：`capability.json` 的 `status` 是唯一口径，新增构造必须补 sample + smoke 标签，
  否则 `capability_check.py` 失败；DB 侧 `lang_capability.level` 只作设计口径。

## 验收门禁（当前可执行）

```powershell
# C++ 侧（无需 MSVC，Zig clang；0 warning）
powershell -File ai/code-package/validation/build.ps1
powershell -File ai/code-package/validation/build_gen.ps1   # 生成动作表变体
powershell -File ai/code-package/validation/smoke.ps1       # code-cli: pass=497 fail=0

# 知识/工具/质量门禁
python ai/code-package/tools/test_kdb_sql_sync.py           # 7/7 OK
python ai/code-package/tools/action_diff.py                 # actions=19/19/19
python ai/code-package/tools/capability_check.py            # total=34 supported=33 planned=1
python ai/code-package/tools/tools_check.py                 # tools_check=ok checkers=16 failed=0
python ai/code-package/tools/doc_links_check.py             # doc_links=ok
python ai/code-package/tools/sql_lint.py                    # files=11 statements=145 warnings=0
python ai/code-package/tools/sql_schema_check.py            # tables=68 refs=91
python ai/code-package/tools/mysql_smoke.py                 # skipped（无实例时 exit 0）
python ai/file-class/tools/file_action_check.py             # errors=0
python ai/file-class/tools/kb_check.py check                # errors=0
python ai/file-class/tools/command_catalog.py check         # errors=0

# file 包回归（P12 起未变）
powershell -File ai/file-class/validation/smoke.ps1         # 60/60
powershell -File ai/file-class/validation/security.ps1      # 12/12
cmd /c "doc\file\file-class\demo\test_file.bat nopause"     # 39/39

# MySQL（可选，本机无实例时跳过）
mysql -uroot -p < doc/code-database/code_v2.sql
```

## 当前命令（18 条，P0–P106）

`lang` `tokenize` `parse` `store` `check` `ir` `gen` `verify` `debug` `selfhost` `repair`
`actiongen` `scan` `opt` `tree` `tree_find` + `help`（`help <topic>` / `help all` / `help --json` / `help tools`）。
动作表另含 3 个 legacy 生成动作（`create_h/create_c/create_func`），旧 `code <src_path> <pack> <action>` 行为保持兼容。

- C-like（cpp）：声明/表达式/if/while/for/do-while/break-continue/函数/调用/数组/下标/左值赋值/return/switch/
  class 成员/指针/struct/enum/typedef。
- Python（py）：缩进语法 `def/if/elif/else/while/for-in/return/赋值/pass` + 行内 suite + 多行括号；
  `parse/check/gen py/verify py` 闭环，`gen cpp` 明确拒绝。

## 常见坑

| 坑 | 说明 |
| --- | --- |
| 旧库字段拼写错 | `type.imort`（import 少 p）、`class` 表列名带前导空格 ` member_list` —— 迁移时按实际列名读 |
| 字符集不一 | 旧表 latin1/utf8 混用；新表统一 utf8mb4，迁移要 `CONVERT TO` |
| `code_d.sql` 与 `code.sql` 不同 | 以 `code.sql` 为准，`code_d` 仅参考 |
| 词表巨大 | C/C++/Python 全词表数千条，从标准/权威实现导入，禁止手抄 |
| UTF-8 BOM | PowerShell `Set-Content -Encoding utf8` 写 BOM；kdb/JSON/actiongen 加载器已跳过 `EF BB BF` |
| 新语言/关键字 | 加关键字必须同步 `cpp.kdb` 与 smoke/单测的关键字计数断言 |
| for 的 step | `i = i + 1` 必须按 lvalue 解析（prec 3 + 识别 `=`），否则被当成二元 `=` |
| Python 生成 | 内联语句（for init）要去掉 C 类型；缩进语法已支持，`gen cpp` 仍拒绝 Python 源 |
| Python 缩进解析 | NEWLINE 不能被"跳过噪声"吞掉；`parser.knowledge` 必须与 lexer 同步，否则按 C-like 解析 |
| Python 能力边界 | 行内 suite、多行括号已支持；类/异常/lambda/f-string 未支持；`gen cpp` 明确拒绝 |
| 能力矩阵 | 新增构造必须同步 `capability.json` 的 sample+smoke 标签，否则 `capability_check.py` 失败（当前 34 条） |
| help 主题 | 11 主题已数据驱动，但 C++ 侧仍有主题白名单；新增主题需同步 C++/kdb/SQL/checker 四处 |
| 生成表切换 | `-DCODE_ACTION_USE_GEN=1` + `gen_table/` 仅在 `build_gen.ps1` 使用，默认仍手写表（B4 未切默认） |
| 共享 `code_cli.exe` | 改 `src/code` 后必须重建 `ai/code-package/validation/code_cli.exe` 再跑 smoke，避免旧 exe 假绿 |
| SQLite ≠ MySQL | `sql_lint`/`sql_schema_check`/`sqlite_sim` 是离线校验；真实 MySQL 未连，`mysql_smoke=skipped` |
| 归档数字 | README/39/DEVELOPER-GUIDE/AGENTS/SKILL 是手工快照；以 `smoke.ps1` 的 `Check` 数、`capability.json`、`tools_check --list` 为准 |

## 文件坐标

| 内容 | 路径 |
| --- | --- |
| 总览 | `doc/code-database/README.md` |
| 开发者手册 | `doc/code-database/DEVELOPER-GUIDE.md` |
| CLI 速查 | `doc/code-database/52-cli-cheatsheet.md` |
| 实现日志/阶段文档 | `doc/code-database/07`–`103`（P0–P106 按阶段查阅） |
| 交付归档 / 冻结 | `39-p37-delivery-archive.md`、`95-p98-archive-close.md`、`97-p100-milestone.md`、`100-p103-freeze.md`、`101-p104-delivery-close.md` |
| 现状审计 | `doc/code-database/01-audit-and-vision.md` |
| DB 设计 | `02-database-design.md`、`code_v2.sql`、`code_v2_migrate.sql` |
| code 包优化 | `03-code-package-optimization.md` |
| 多语言流水线 | `04-multilang-pipeline.md` |
| SQL 数据层 | `doc/code-database/` 11 个 SQL（`code_v2.sql` + 9 个 `code_v3_*.sql` + 迁移） |
| 验证壳 | `ai/code-package/validation/`（build/smoke/build_gen/stub + `knowledge/` 6 个 .kdb + `samples/`） |
| 工具 | `ai/code-package/tools/`（34 个：kdb_sql_sync、action_diff、format_consistency、capability_check、tools_check、tree_*、opt_*、sql_*、help_text_check 等） |
| KB 条目 | `ai/kb/25-code-database-kb.md`、`ai/kb/26-selfgen-knowledge-base.md` |
| 思维体系（为什么这样设计） | `ai/kb/22-iwant-thought-system.md` |
| 项目永久约束 | `AGENTS.md` |

## 自代码生成（G1 已跑通）

目标：数据库存语言/范式/模式/API/需求/配方 → code 包读库生成代码 → 验证 → 回流知识 → 自举。
完整设计见 `doc/code-database/05-selfgen-closed-loop.md`，10 小时计划见 `06-selfgen-landing-plan.md`。

```powershell
# 知识 JSON -> iwant 命令代码 -> 结构校验 -> C++11 编译
python doc\code-database\prototype\selfgen.py `
  --spec doc\code-database\prototype\specs\file_upper_demo.json `
  --out $env:TEMP\selfgen\upper --check --compile
# 期望：STRUCT PASS ... / COMPILE PASS ...
```

- 知识文件：`prototype/knowledge.json`（包的 namespace/command class/动作枚举/动作数/动作表）。
- 需求文件：`prototype/specs/*.json`（command/class/method/arg/help/worker_header）。
- 产物：`worker.h/.cpp` + `patch_enum/table/help/dispatch/params.txt` + `manifest.json`（sha256/校验结果）。
- 合入规则：先写临时目录；结构校验 + 编译通过后，人工把 `patch_*.txt` 合入真实包。
- 边界：G1 只生成骨架与接线，方法体是 `TODO(gen)`；G2（语义/多语言）需 IR、模板、API 知识。
- 学习回路：`recipe_stat` 记成功/失败；`knowledge_delta` 默认 `candidate`，审批后才进检索。

## 文件坐标（补充）

| 内容 | 路径 |
| --- | --- |
| 自生成闭环设计 | `doc/code-database/05-selfgen-closed-loop.md` |
| 10 小时落地方案 | `doc/code-database/06-selfgen-landing-plan.md` |
| v3 DDL（28 表；全库 11 SQL / 68 表 / 145 语句） | `doc/code-database/code_v3_selfgen.sql` |
| G1 原型 | `doc/code-database/prototype/selfgen.py`、`knowledge.json`、`specs/` |
| KB 条目 | `ai/kb/26-selfgen-knowledge-base.md` |
