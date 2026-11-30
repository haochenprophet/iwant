# 95 P98：收尾归档 —— SQL 5 类查询覆盖 + 归档/索引收口

> 前置：P97 收口与其 §7 的 P98 路线（[94-p97-pointer-struct.md](94-p97-pointer-struct.md)）；
> P94 的 5 类离线查询与 5 条只读 SQL 模板（[91-p94-tree-sql-query.md](91-p94-tree-sql-query.md)、
> [code_v3_tree_query.sql](code_v3_tree_query.sql)）；P96 的统一工具门禁 / MySQL 冒烟与限制
> （[93-p96-tools-check-mysql.md](93-p96-tools-check-mysql.md)）。
> 本轮只做「查询边界收口 + 交付归档」，**不改 C++ / parser / 动作表 / 表结构 / capability 矩阵**：
> - SQL 5 类查询：`ai/code-package/tools/tree_sql_query.py` 416 → 439 行（sqlcover-worker，task-72），
>   smoke 由 3 项扩到 5 项（kind/name/path/stats/top 各 1 项；新增 2 项由 Lead 集成，
>   `smoke.ps1:1227`、`:1229`）；
> - 归档/索引：`39` / `README` / `DEVELOPER-GUIDE` 同步 P98 口径（archive-worker，task-73）+ 本文档
>   （doc-worker24，task-74）。
> 本文数字分两类：**doc-worker24 本机实测**（2026-11-30，标注「实测」）与 **Lead 集成后填**的
> `<!-- LEAD: ... -->` 占位（§3 集中列出）。

## 1. P98 做了什么

### 1.1 SQL 5 类查询覆盖（`tree_sql_query.py` 边界收口）

P94 已把 P84 的 5 条只读模板接成「建表 → 导入 → 查询」的离线命令；P98 **不改变查询语义与输出格式**，
只补齐 5 类查询在 smoke 中的覆盖，并把参数/排序边界收成确定行为
（`ai/code-package/tools/tree_sql_query.py:3-9`、`:314-339`、`:361-375`）。

**覆盖矩阵（5/5 类都有 smoke 断言）**

| `--query` | 语义（SQL） | 排序 | smoke 断言 | P98 变化 |
| --- | --- | --- | --- | --- |
| `kind` | `kind = ?` 精确 | `file, node_index` | `tree sql query kind`（`smoke.ps1:1202`） | 不变 |
| `name` | `name LIKE ? ESCAPE '\'` 子串，`%`/`_`/`\` 按字面 | `file, node_index` | `tree sql query name`（`smoke.ps1:1227`，**新增**） | 新增覆盖；转义确认 |
| `path` | `path LIKE ? ESCAPE '\'` 节点路径前缀 | `file, node_index` | `tree sql query path`（`smoke.ps1:1204`） | 不变 |
| `stats` | `GROUP BY kind` + `COUNT(*)` | `COUNT(*) DESC, kind ASC` | `tree sql query stats`（`smoke.ps1:1206`） | kind 升序补成稳定排序（`:330-333`） |
| `top` | 最深节点优先，`LIMIT --limit` | `depth DESC, line ASC, node_index ASC, file ASC` | `tree sql query top`（`smoke.ps1:1229`，**新增**） | 新增覆盖；三列决胜补成稳定排序（`:334-338`） |

**边界收口**

| 边界 | P98 行为 | 证据 |
| --- | --- | --- |
| `--limit` 取值域 | 默认 `20`，只接受整数 `1..1000000`；`0`/负数/非数字/`>1000000` → `tree_sql_query_error: invalid --limit ...`，退出 1 | `tree_sql_query.py:74-78`、`:355-375` |
| `name`/`path` 通配转义 | `?` 参数绑定 + `ESCAPE '\'`，`%`/`_`/`\` 按字面匹配；`--value '%'` 命中 0 行而不是通配 | `:309-311`、`:322-329` |
| 零命中 | `rows=0` 不是错误：退出 0，汇总行照常打印 | `:55-58`、`:431-435` |
| 输出格式 | 结果行 `tree_sql_row ...`、汇总行 `tree_sql_query=ok query=.. rows=.. table_rows=..` 保持不变 | `:342-348`、`:431-435` |
| 错误输出 | 单行 `tree_sql_query_error: ...`（含 `--limit` 摘要截断），退出 1 | `:355-358`、`:427-429` |

**本机实测（doc-worker24，2026-11-30，`samples/tree_sample.cpp` 9 节点）**

```text
tree_import=ok file=samples/tree_sample.cpp nodes=9
tree_sql_query=ok query=kind  rows=1 table_rows=9
tree_sql_query=ok query=name  rows=1 table_rows=9
tree_sql_query=ok query=path  rows=6 table_rows=9
tree_sql_query=ok query=stats rows=6 table_rows=9   # Variable 3 → Parameter 2 → Class/Comment/Function/Module 各 1
tree_sql_query=ok query=top   rows=3 table_rows=9   # Parameter a/b (line5) → Variable sum (line6)
# 边界：--limit 0 / abc / 1000001 均退出 1；--limit 5 → rows=5；name '%' 与 name zzz → rows=0 退出 0
```

> **口径变更（需注意）**：P94 文档 [91-p94-tree-sql-query.md:73](91-p94-tree-sql-query.md) 曾记录
> 「`--limit` 0 合法 = 返回 0 行」；P98 按 task-72 收紧为 `1..1000000`（0 报错）。
> 91 是历史文档，**以本节与当前代码为准**；是否回填 91 由 Lead 决定（§3 占位）。

### 1.2 归档与索引收口

| 文件 | 收口内容 | 状态 |
| --- | --- | --- |
| [39-p37-delivery-archive.md](39-p37-delivery-archive.md) | 维护口径从 P41/P97 推进到 **P97/P98**：489/489、capability `32/31/0/1`、文档 `01–95`、工具清单、标签表 `P0–P98`、限制 | archive-worker（task-73）；本文引用其口径 |
| [README.md](README.md) | 顶部交付状态行更新到 **P98**；文档地图增加 95 行；保留命令表与 52 CLI 速查入口 | archive-worker |
| [DEVELOPER-GUIDE.md](DEVELOPER-GUIDE.md) | 版本行 `P0–P98`、`489/489`、门禁命令与阶段索引同步 | archive-worker |
| 本文 | `doc/code-database/95-p98-archive-close.md`（新增，P98 收尾一页清单） | doc-worker24 |

- 归档数字以 **P97 487 + P98 新增 2 = 489** 为目标；若集成实测不同，以 README 当期为准（§3 占位）。
- 归档/索引只动文档，不新增 SQL/工具/断言，因此不改变任何行为语义。

## 2. 交付清单（P0–P98 终版快照）

| 维度 | 内容 |
| --- | --- |
| 代码引擎 | `src/code` 166 文件、16 个语义 worker（Parser/Lexer/Semantic/IR/Gen/Verify/Debug/Repair/Store/Scan/SelfGen/ActionGen/Knowledge/Proc/Optimize/`Ccode_tree`）+ 词对象类；`src/file` 17 文件、8 类、72 动作 |
| CLI | `Ccode` 19 条动作 + 锚点（`CODE_ACTION_COUNT`=20）：create_h/create_c/create_func/lang/tokenize/parse/store/check/ir/gen/verify/debug/selfhost/repair/actiongen/scan/opt/tree/tree_find，另有 `help`（数据主题 11 条） |
| 前端/中端 | C-like：知识/词法/Pratt 解析/两遍语义（P97 起含 `*`/`&` 与自定义类型声明）；Python：缩进词法 + 块栈解析；IR + 生成 C++（style A/B）/Python |
| 工具（27+） | **38 个**：`ai/code-package/tools` 33 个 Python 工具/校验器（含 15 项统一门禁 `tools_check`、`mysql_smoke`、`tree_sql_query`、`sql_lint`、`sql_schema_check`、`sqlite_sim`、`tree_flow`/`opt_flow`/`tree_batch_profile`、`tree_import`、`kdb_sql_sync` 等）+ `ai/file-class/tools` 5 个（`file_action_check`/`kb_check`/`command_catalog`/`gen_cli_tables`/`promote`） |
| 数据库 | `doc/code-database` 11 个 SQL：`code_v2.sql`（33 表 + 16 语言种子）、`code_v2_migrate.sql`、9 个 `code_v3_*`（selfgen 28 表、`code_tree_node`+`tree_stats` 视图、tree_languages 8、help_text 11 主题、lang_profile 8、opt_rules 8 规则、opt_run 13 列、package_profile、tree_query 5 条只读 SELECT 模板） |
| 能力矩阵 | `ai/code-package/validation/capability.json` **32 条**：supported 31 / partial 0 / planned 1（仅 `mysql-smoke`，等真实 MySQL 8 环境） |
| 文档 | `doc/code-database/01`–`95`（**95 篇编号文档**，含 52 CLI 速查；另 README、DEVELOPER-GUIDE）+ 本文；`ai/kb/25`、`ai/skills/iwant-code-database/SKILL.md` 为知识入口 |
| 回归 | code smoke **489**（P97 487 + 2）；file 包 60/60、security 12/12、test_file.bat 39/39；coding demo 18；静态检查 3 项；kdb↔SQL 单测 7/7；`tools_check` 15/15 |
| 标签 | `code-package-start`、`code-package-p0-p2`、`code-package-p3` … `code-package-p97`（**97 个 code-package 标签**）+ `file-class-baseline`；`code-package-p98` 集成后打标（§6 占位） |
| 平台 | Windows + Zig clang + Python 3.12 实测；POSIX 分支仅编译，未在 Linux 运行（§4） |

## 3. 最终门禁证据表（Lead 集成填写）

```powershell
powershell -File ai/code-package/validation/build.ps1
powershell -File ai/code-package/validation/build_gen.ps1
powershell -File ai/code-package/validation/smoke.ps1
python ai/code-package/tools/action_diff.py
python ai/code-package/tools/capability_check.py
python ai/code-package/tools/doc_links_check.py
python ai/code-package/tools/tools_check.py
python ai/code-package/tools/mysql_smoke.py
python ai/code-package/tools/test_kdb_sql_sync.py
# file 包四门禁：build.ps1 / smoke.ps1 / security.ps1 / test_file.bat
```

| 门禁/断言 | 期望 | 实测 |
| --- | --- | --- |
| `build.ps1` / `build_gen.ps1` | 0 error / 0 warning；`[build_gen] ok` | **0/0；build_gen ok** |
| `smoke.ps1` 全量 | P97 487 + P98 新增 2 = **489**，`fail=0` | **pass=489 fail=0** |
| smoke `tree sql query name`（`smoke.ps1:1227`） | 退出 0、`tree_sql_query=ok query=name rows=1` | **PASS** |
| smoke `tree sql query top`（`smoke.ps1:1229`） | 退出 0、`tree_sql_query=ok query=top rows=3` | **PASS** |
| `capability_check.py` | `total=32 supported=31 partial=0 planned=1` | **实测（doc-worker24）：`capability=ok total=32 supported=31 partial=0 planned=1`** |
| `json.load(capability.json)` | JSON 合法、items=32 | **实测（doc-worker24）：`json=ok items=32`** |
| `tools_check.py` | `tools_check=ok checkers=15 failed=0 skipped=0` | **实测（doc-worker24）：15/15，`package_class_audit` 带 `audit=info`** |
| `mysql_smoke.py` | 无客户端显式 skipped、退出 0 | **实测（doc-worker24）：`mysql_smoke=skipped reason=mysql client not found`，退出 0** |
| `action_diff.py` | 动作表/枚举/dispatch 三方一致 | **实测（doc-worker24）：`action_diff=ok actions=19 enum_bits=19 table_words=19`** |
| `tree_query_sql_check.py` | 5 条 SELECT 模板 | **实测（doc-worker24）：`tree_query_sql_check=ok selects=5`** |
| `test_kdb_sql_sync.py` | 7/7 | **实测（doc-worker24）：7 tests OK（roundtrip keywords=21 operators=14）** |
| `doc_links_check.py` | 本文加入后链接不破坏 | **实测：`doc_links=ok files=100 links=400 broken=0`** |
| file 四门禁 | build ok / smoke 60/60 / security 12/12 / bat 39/39 | **PASS（零回归，见 P93 回归表）** |
| coding demo | `ALL PASS checks=18` | **ALL PASS checks=18** |
| 提交与打标 | 一行英文 commit ≤72 字符；`code-package-p98` | **commit `Add tree query coverage and delivery archive` / tag `code-package-p98`；push 见报告** |

## 4. 已知限制（如实汇总）

| # | 限制 | 说明/来源 |
| --- | --- | --- |
| 1 | **MySQL 从未真实执行** | 本机无实例/凭据，CI 无 MySQL service；`mysql_smoke` 只实测 skipped 分支，成功路径仅 mock 自测 → `mysql-smoke` 保持 planned（[93-p96-tools-check-mysql.md](93-p96-tools-check-mysql.md) §5） |
| 2 | `--limit` 口径已变 | P94 文档 91 的「0 合法」被 P98 收紧为 `1..1000000`；91 未回填前属历史文档（§1.1） |
| 3 | 5 类查询只覆盖单文件导入 SQL | 输入是 `tree_import.py` 生成的 `code_tree_node` INSERT；模板 [4] `tree_stats` 视图不在 5 类内；`code_v3_tree_query.sql` 的 5 条 SELECT 仍未在 MySQL 执行（[91-p94-tree-sql-query.md](91-p94-tree-sql-query.md) §5） |
| 4 | SQLite 方言转换非等价 | 仅处理 INSERT/REPLACE、反引号、`ON DUPLICATE KEY UPDATE`；ENUM/ENGINE/`VALUES(col)` 等只在 DDL 出现，不解析 schema 目录 |
| 5 | capability 全量复核未做 | P93/P97 只做单条升级；`capability_check` 判据仍弱（sample 文件存在 + smoke 标签字符串匹配），重命名 smoke 标签会静默失效 |
| 6 | 统一门禁清单硬编码 | `tools_check` 固定 15 项，未纳入 `tree_profile_check`；无 `--json`、无并行、无单项耗时（[93-p96-tools-check-mysql.md](93-p96-tools-check-mysql.md) §5） |
| 7 | parser 子集边界（P97 沿留） | 模板/智能指针、继承语义、限定符（const/static/…）、函数指针、多重指针层级均不支持；自定义类型按「首字母大写或已见类名」启发式（[94-p97-pointer-struct.md](94-p97-pointer-struct.md) §6） |
| 8 | 无跨平台运行回归 | POSIX 分支仅 `-DLINUX_OS=1` 编译；Python 工具只在 Windows + Python 3.12 跑过 |
| 9 | 归档数字是快照 | `39`/`README`/`DEVELOPER-GUIDE`/本文的 489、32/31/1、95 篇等需随下一轮同步；本轮未引入自动计数门禁 |
| 10 | help 主题固定白名单 | 11 条数据主题（P95）；新增主题要同时改 kdb、SQL 种子、C++ 白名单与 `help_text_check`（[92-p95-help-tools-query.md](92-p95-help-tools-query.md)） |

## 5. 下一阶段路线（P99+）

1. **capability 全量复核**：32 条逐条核对 sample 存在、smoke 标签可匹配、note 与实现一致；
   重点 `mysql-smoke`（等环境）与 P97 的 `pointer-struct-class`；并修掉「只做文件存在 + 字符串匹配」
   的弱判据（如 smoke 标签重命名检测、sample 内容指纹）。
2. **MySQL 真实凭据后升级**：CI 增加 MySQL 8 service（或 docker compose）→ `mysql_smoke=ok`；
   把 `code_v3_tree_query.sql` 的 5 条 SELECT 在 SQLite/MySQL 双跑对照，写清
   「SQLite 通过 ≠ MySQL 通过」的差异边界；届时 `mysql-smoke` planned → supported。
3. **opt_rule 数据库驱动**：把 P61 的 8 条 `opt_rule` 从 kdb/SQL 种子接到优化 pipeline
   （规则从 DB 读取、执行结果回写 `opt_run`），`opt_rules_check` 从静态校验扩成执行对照，
   并用 `opt_trend` 回归趋势。
4. **跨平台回归**：Linux 上跑 POSIX 分支与全部 Python 工具，建立 Windows/Linux CI matrix；
   同步 `ai/file-class` 的 POSIX 用例。
5. **维护性修复 + 归档自动化**：不再扩 CLI 语义；把文档索引/计数/门禁数字做成 checker
   （如 README 文档地图与目录、smoke 总数、capability 计数一致），避免每轮手改。
6. 可选增强：模板 [4] `tree_stats` 视图纳入查询覆盖；`name` 查询大小写语义与 P81 JSON 查询对齐。

## 6. 版本（占位）

- 修改：`ai/code-package/tools/tree_sql_query.py`（sqlcover-worker，task-72；**416 → 439 行**：
  `--limit` 1..1000000 校验、stats/top 稳定排序、LIKE 转义确认、错误摘要截断；行号以
  2026-11-30 21:17 落地版本为准）
- 修改：`ai/code-package/validation/smoke.ps1`（Lead；新增 2 项断言 `tree sql query name` /
  `tree sql query top`，`:1227`、`:1229`；**487 → 489**）
- 修改：`doc/code-database/39-p37-delivery-archive.md`、`README.md`、`DEVELOPER-GUIDE.md`
  （archive-worker，task-73；P98 口径与占位）
- 新增：`doc/code-database/95-p98-archive-close.md`（本文，doc-worker24，task-74）
- 不改：`src/code`、parser、动作表、`capability.json`、SQL 表结构
- build：**0 error / 0 warning**
- commit：`Add tree query coverage and delivery archive`
- tag：`code-package-p98`

## 7. 并行执行（子智能体）

| 角色 | 任务 | 范围 |
| --- | --- | --- |
| sqlcover-worker | `tree_sql_query.py` 5 类查询边界收口（task-72） | `ai/code-package/tools/tree_sql_query.py` |
| archive-worker | 交付归档与索引更新到 P98（task-73） | `39-p37-delivery-archive.md`、`README.md`、`DEVELOPER-GUIDE.md` |
| doc-worker24 | 本文档（task-74，只新增本文） | `doc/code-database/95-p98-archive-close.md` |
| Lead | smoke 2 项断言、构建、回归、capability/链接复核、commit/push/打标 | `smoke.ps1`、构建门禁、git |

三条写域互不重叠：工具只改 Python、归档只改 3 个文档、本文档只新增 1 个文件；集成后由
`smoke.ps1`（489）、`tools_check.py`（15 项）、`doc_links_check.py` 与 `capability_check.py` 统一校验。
