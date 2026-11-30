# 89 P92：SQL 列一致性校验 + SQLite 离线模拟导入

> 前置：P91 `sql_lint.py` 离线结构校验（[88-p91-batch-profile-sqllint.md](88-p91-batch-profile-sqllint.md)）、
> P72 `package_profile` tree 列与 `tree_profile_link.py`（[69-p72-tree-profile.md](69-p72-tree-profile.md)）、
> P70 `code_tree_node` 入库与 `tree_import.py`（[67-p70-tree-find.md](67-p70-tree-find.md)）、
> P82 `opt_run` 入库与 `opt_stats_import.py`（[79-p82-opt-run.md](79-p82-opt-run.md)）。
> 来源：P91 §6 第 1 条“SQL 模板列一致性”
> （[88-p91-batch-profile-sqllint.md:437-444](88-p91-batch-profile-sqllint.md)）与第 2 条“SQLite 内存模拟导入”
> （[88-p91-batch-profile-sqllint.md:442-444](88-p91-batch-profile-sqllint.md)）。
> 本轮新增两个 Python 工具：`ai/code-package/tools/sql_schema_check.py`（`CREATE TABLE` 列 ↔ 工具
> `INSERT`/`SELECT` 列一致性）与 `ai/code-package/tools/sqlite_sim.py`（MySQL 语法子集 → SQLite 内存库
> 执行）；不改 CLI/C++/parser/表结构/其他工具语义。实现：schema-worker（task-57）、sqlite-worker（task-58）；
> 文档与 capability：doc-worker18；smoke、构建、回归与提交由 Lead 集成（实测数字见 §4）。两个工具均已
> 落地并由 doc-worker18 本机实测（`sqlite_sim` 见 §3.2–§3.4、`sql_schema_check` 见 §3.1）；行号以落地
> 版本为准，smoke/构建的 Lead 实测用占位 `<!-- LEAD: ... -->`。

## 1. 背景：列一致性没校验、SQL 从没执行过

### 1.1 sql_lint 只查“语句形状”，不查列是否属于表

- P91 的 `sql_lint.py` 做注释剥离、语句切分、括号配对，并检查 `CREATE TABLE`/`INSERT` 的形状：
  有列清单时“每行值数 == 列数”、无列清单时“各行值数一致”、`ON DUPLICATE KEY UPDATE` 赋值形状
  （[88-p91-batch-profile-sqllint.md:181-198](88-p91-batch-profile-sqllint.md)）。
- 但它**不知道表有哪些列**：列名写错、`INSERT` 列清单漏了新列、`ON DUPLICATE` 更新了不存在的列，
  只要“值数凑巧对得上”就仍然 `sql_lint=ok`。P91 §5 已如实说明这一边界
  （[88-p91-batch-profile-sqllint.md:411-413](88-p91-batch-profile-sqllint.md)）。

### 1.2 列名硬编码在 Python 生成的 INSERT 字符串里，最容易漂移

当前有 4 个工具用字符串拼 `INSERT`，列清单与 DDL 是两份独立事实：

| 工具 | 目标表 | 列清单位置 | 列数 |
| --- | --- | --- | --- |
| `tree_import.py` | `code_tree_node` | `ai/code-package/tools/tree_import.py:59-67` | 10（`file/node_index/parent_index/kind/name/type/path/line/col/depth`） |
| `tree_profile_link.py` | `package_profile` | `ai/code-package/tools/tree_profile_link.py:62-72` | 5（`pkg/tree_files/tree_classes/tree_functions/tree_variables`） |
| `opt_stats_import.py` | `opt_run` | `ai/code-package/tools/opt_stats_import.py:15-21`（`IMPORT_COLUMNS`） | 13（`source/rule_set/folded/.../collected_at`） |
| `package_profile_import.py` | `package_profile` | `ai/code-package/tools/package_profile_import.py:45-46` | 9（`pkg/files_h/.../issues`） |

DDL 增列（如 P71 给 `code_tree_node` 加 `path`、P72 给 `package_profile` 加 4 个 `tree_*` 列）时，
若忘了同步某一处 Python 字符串，只有真正连 MySQL 执行才会报
`Unknown column`——而仓库里**没有 MySQL 实例**。

### 1.3 所有入库 SQL 都只“生成”，从未执行

- P82 `opt_run`、P70/P71 `code_tree_node`、P72 `package_profile` 的产物都是离线幂等 SQL
  （[79-p82-opt-run.md:21-22](79-p82-opt-run.md)、
  [67-p70-tree-find.md:57-60](67-p70-tree-find.md)），CI 里没有任何一步真正执行它们；
  `sql_lint` 也只做文本检查（[88-p91-batch-profile-sqllint.md:400-404](88-p91-batch-profile-sqllint.md)）。
- 因此“SQL 能不能执行、执行后有没有行”始终没有离线答案。P91 §6 第 2 条提出用 Python 标准库
  `sqlite3` 做内存模拟导入，补上“不装 MySQL 也执行一次”的缺口
  （[88-p91-batch-profile-sqllint.md:442-444](88-p91-batch-profile-sqllint.md)）。

### 1.4 目标

1. `sql_schema_check.py`：解析 `doc/code-database/*.sql` 的全部 `CREATE TABLE` 列集合，与 4 个导入工具
   （及 `tree_query_sql_check.py`/`code_v3_tree_query.sql` 的 SELECT 列）交叉比对，缺失列直接报
   `sql_schema_error: <table>.<col> referenced by <file>`；成功输出
   `sql_schema_check=ok tables=N refs=M skipped=K`。
2. `sqlite_sim.py`：把 MySQL 语法子集转换为 SQLite 可执行语句，在**内存库**里先建 `CREATE TABLE`
   再导入 `--sql` 里的 `INSERT`，输出 `sqlite_sim=ok files=N statements=M rows=R tables=T`；
   失败输出 `sqlite_sim_error: file=... stmt=<n>: <sqlite error>` 并退出 1。
3. smoke 新增 3 项断言（`sql schema check ok` / `sqlite sim tree import` / `sqlite sim opt run`，
   `ai/code-package/validation/smoke.ps1:1183-1194`），既有 P91 的 475 项零回归。

## 2. 设计

### 2.1 sql_schema_check.py 参数

`argparse`；两个目录参数都有默认值，无参数即检查当前仓库；相对路径按**仓库根**解析
（`resolve_dir()` `sql_schema_check.py:857-862`）：

| 参数 | 必填 | 作用 |
| --- | --- | --- |
| `--sql-dir DIR` | 否 | DDL/种子 SQL 目录，默认 `doc/code-database`，与 CWD 无关 |
| `--tools-dir DIR` | 否 | Python 工具目录，默认 `ai/code-package/tools`；用于提取工具源码里的 `INSERT` 列清单 |

只读文本，不连数据库、不执行 SQL、不写文件；`--tools-dir` 不存在时直接
`sql_schema_check_error: tools directory not found` 退出 1（`sql_schema_check.py:879-881`）。

### 2.2 表/视图列解析

1. 枚举 `--sql-dir` 下全部 `*.sql`，剥离注释后按 `;` 切分语句（`split_sql_statements()`
   `sql_schema_check.py:121-178`）。
2. `CREATE TABLE` 只接受内联列定义：表名去反引号；括号内按逗号切分，跳过
   `PRIMARY`/`UNIQUE`/`KEY`/`INDEX`/`CONSTRAINT`/`FOREIGN`/`CHECK`/`FULLTEXT`/`SPATIAL` 约束行，
   每项第一个标识符即列名；`CREATE TABLE ... LIKE`/`AS SELECT`（无内联列清单）忽略
   （`parse_create_table()` `:319-350`）。
3. 表名 → 列名集合聚合所有 SQL 文件；同一表在多个文件重复定义时取并集（`:693-700`）。
4. `CREATE VIEW` 单独收集为派生表：列名从 SELECT 列表的 `AS 别名`/裸列名推导，遇到
   `SELECT *` 或未别名表达式则记为“未知”，不猜（`parse_create_view()` `:381-396`、
   `derive_select_columns()` `:353-378`、`:702-706`）。
5. 目录不存在、无 `*.sql`、无任何 `CREATE TABLE` → 打印 `sql_schema_check_error: ...` 并退出 1
   （`:679-710`）。

### 2.3 工具 INSERT 列校验

对 `--tools-dir` 下的 4 个工具源码做静态提取（不 import、不执行；`check_python_tools()` `:753-783`）：

- 目标表：`tree_import.py` → `code_tree_node`、`tree_profile_link.py` → `package_profile`、
  `opt_stats_import.py` → `opt_run`、`package_profile_import.py` → `package_profile`
  （`TOOL_TARGETS` `:64-70`）。
- 先断言目标表存在；工具文件缺失或提取不到 `INSERT` → 计入 `skipped`，不误报（`:756-769`）。
- 支持的列清单形态：普通字面量（``INSERT INTO `t` (`a`,`b`) VALUES``）、隐式拼接的相邻字符串字面量
  （`tree_import.py` 风格）、`",".join(f"`{name}`" for name in COLUMNS)` 字面量元组
  （`opt_stats_import.py` 风格）（`find_insert_statements()` `:618-639`、`resolve_column_expression()`
  `:568-598`、`extract_named_string_tuple()` `:555-566`）。
- 逐列断言 `table.col` 存在于 §2.2 的列集合；缺失即
  `sql_schema_error: <table>.<col> referenced by <file>`（同一错误只报一次，`:661-665`）。
- 列清单 `columns is None`（无法可靠解析）→ 只校验表存在并计入 `skipped`；`INSERT ... SELECT`
  形式不匹配 `INSERT_RE`（该正则要求 `VALUES`），不会误报。

### 2.4 SELECT / 视图列校验

- **视图定义**：`tree_stats` 等视图 SELECT 里的反引号列引用，按单来源表归属后断言存在
  （`check_views()` `:746-751`）；多表/JOIN/派生表无法归属的直接跳过。
- **`code_v3_tree_query.sql`**：逐个 `SELECT` 模板校验反引号列引用，来源表必须在 schema 中
  （`check_query_templates()` `:785-800`）。
- **`tree_query_sql_check.py`**：解析其 `REQUIRED_TABLES`/`REQUIRED_COLUMNS` 常量，表对 schema、
  列对 `code_tree_node` 断言（`check_query_checker()` `:802-831`）。
- 只有单来源表能归属；别名与来源表名不当作列引用（`validate_tokens()` `:713-745`）。

### 2.5 sql_schema_check 输出与退出码

- 全部一致：`sql_schema_check=ok tables=N refs=M skipped=K`（`:848-849`）；
  `tables` = 解析到的表数、`refs` = 实际检查的列引用数、`skipped` = 无法解析而跳过的检查来源数
  （工具/模板/checker）。本机实测：`sql_schema_check=ok tables=68 refs=91 skipped=0`（§4）。
- 有缺失列：逐条 `sql_schema_error: <table>.<col> referenced by <file>`；目标表不存在：
  `sql_schema_error: table <table> not found (referenced by <file>)`；
  最后汇总 `sql_schema_check=fail tables=N refs=M skipped=K errors=E`，退出 1（`:842-847`）。
- 致命设置问题：`sql_schema_check_error: <reason>`（目录不存在/无 SQL/无 `CREATE TABLE`），退出 1。

| 退出码 | 含义 |
| --- | --- |
| `0` | 全部列引用存在；无法解析的来源只计入 `skipped`，不误报 |
| `1` | 任一缺失列/缺失表；`--sql-dir`/`--tools-dir` 不存在、无 `*.sql`、无 `CREATE TABLE` |
| `2` | 参数非法（argparse 行为） |

### 2.6 sqlite_sim.py 参数

| 参数 | 必填 | 作用 |
| --- | --- | --- |
| `--sql PATH[,PATH...]` | 是 | 待执行 SQL，逗号分隔多个文件；通常为 `tree_import.py`/`opt_stats_import.py` 等生成的入库 SQL。相对路径先按 CWD、再按**仓库根**解析（`sqlite_sim.py:471-481`） |
| `--schema-dir DIR` | 否 | 建库 DDL 目录，默认 `doc/code-database`，相对路径按**仓库根**解析（`sqlite_sim.py:484-489`）；传 `-` 跳过建表（`:65`、`:593-599`） |
| `--keep` | 否 | 失败时追加一行 `sqlite_sim_input: file=... stmt=N <语句摘要>`（仅诊断，不落盘；`:453-463`） |

只使用 Python 标准库 `sqlite3`，全程 `:memory:`，**不写仓库文件**、不连 MySQL
（`ai/code-package/tools/sqlite_sim.py:3-8`）。

### 2.7 MySQL → SQLite 方言转换规则

DDL（`--schema-dir` 内全部 `CREATE TABLE`，`convert_create_table()` `sqlite_sim.py:383-420`）：

| MySQL 写法 | SQLite 处理 | 说明 |
| --- | --- | --- |
| 反引号标识符 `` `col` `` | 改写为双引号标识符 `"col"` | 不裸去反引号，避免 `when`/`where`/`key` 等 SQLite 关键字列名冲突（`convert_identifiers()` `:248-283`） |
| `ENGINE=...`/`DEFAULT CHARSET=...`/`COLLATE=...`/`COMMENT=...` 表选项 | 删除 | SQLite 无存储引擎/字符集（`sqlite_sim.py:14-15`） |
| `CREATE TABLE IF NOT EXISTS` | 保留 | 幂等建表（`CREATE_TABLE_RE` `:68-69`） |
| `ENUM('a','b')` | → `TEXT` | `convert_enum()` `:312-323` |
| `UNSIGNED` | 去修饰 | `:349` |
| `AUTO_INCREMENT` | 去修饰，并去掉该列 `NOT NULL` | 让省略代理 id 的 INSERT 能插入；SQLite rowid 表允许表级主键为 NULL（`:350-360`） |
| `TIMESTAMP ... ON UPDATE CURRENT_TIMESTAMP` | 去掉 `ON UPDATE`；`DEFAULT CURRENT_TIMESTAMP` 保留 | `:352`、`:20` |
| 列级 `COMMENT '...'` | 删除 | `drop_comment_clause()` `:295-309` |
| `UNIQUE KEY name (col(191), ...)` | → `UNIQUE ("col", ...)`（去前缀长度） | `:22-23`、`:365-380` |
| 普通 `KEY`/`INDEX` | 丢弃 | 模拟不校验执行计划（`:374-377`） |
| `PRIMARY KEY`/`FOREIGN KEY`/`CONSTRAINT`/`CHECK` | 保留 | `:22-24` |
| schema 目录里的 `CREATE OR REPLACE VIEW`、`INSERT` 种子、`ALTER` | 不执行 | 只执行 `CREATE TABLE`（`:25-26`、`:509-511`） |

DML（`--sql` 输入，`convert_input_statement()` `:427-446`）：

| MySQL 写法 | SQLite 处理 |
| --- | --- |
| 反引号标识符 | 改写为双引号标识符（同 DDL） |
| `INSERT INTO ... VALUES (...) ON DUPLICATE KEY UPDATE ...` | 去掉 `ON DUPLICATE` 尾段（其中 `VALUES(col)` 是 MySQL 专有），改写成 `INSERT OR REPLACE`；stdout 在汇总行之前打印一行 `sqlite_sim_note:` 说明该策略（`:81-82`、`:607`） |
| MySQL INSERT 修饰 `LOW_PRIORITY`/`DELAYED`/`HIGH_PRIORITY`/`IGNORE`、`REPLACE INTO` | 映射为 `INSERT OR REPLACE` / `INSERT OR IGNORE`（`:34-35`、`:434-445`） |
| `CURRENT_TIMESTAMP` 默认值 | 保留 |
| 字符串转义（`\\`、`''`） | 原样交给 sqlite3，不重新转义（`:36`）；转义是否成立取决于生成工具的写法（§5） |

### 2.8 执行流程与统计

1. 建 `:memory:` 库，`PRAGMA foreign_keys = OFF`（模拟导入不校验外键，`:589-591`）。
2. 把 `--schema-dir` 内全部 `CREATE TABLE` 转换后依次执行；非 `CREATE TABLE` 语句跳过
   （`build_schema()` `:492-524`）。任一建表失败 → 整体失败，不上报输入 SQL。
3. 逐个 `--sql` 文件：转换方言 → 按 `;` 切语句 → 逐条 `cursor.execute()`
   （`run_sql_file()` `:527-555`）。
4. 统计：`files` = 输入 SQL 文件数、`statements` = 成功执行的输入语句数、`rows` = 输入
   `INSERT`/`REPLACE` 的 `rowcount` 之和（只统计正影响行，`:551-554`）、`tables` = 内存库实际建成的
   表数（`sqlite_master` 中排除 `sqlite_%`，`:558-562`）。schema 目录里的 `INSERT` 种子不计入
   `statements`/`rows`。
5. 语句失败即停止：`sqlite_sim_error: file=<解析后路径> stmt=<n>: <sqlite error>`，`--keep` 时再加一行
   `sqlite_sim_input: ...`（`:458-463`）。

### 2.9 sqlite_sim 输出与退出码

- 成功：先在 stdout 打印一行方言说明
  `sqlite_sim_note: mysql->sqlite: backticks->double quotes; ON DUPLICATE KEY UPDATE->INSERT OR REPLACE`，
  再打印汇总行 `sqlite_sim=ok files=N statements=M rows=R tables=T`（`sqlite_sim.py:607-609`）。
  smoke 只匹配 `sqlite_sim=ok .*rows=9` / `rows=1`（`smoke.ps1:1190`/`:1194`），说明行不影响断言。
- 失败：`sqlite_sim_error: file=... stmt=<n>: <sqlite error>`（`file` 为解析后的完整路径），退出 1；
  `--keep` 追加 `sqlite_sim_input:` 行。
- 当前 schema（11 个 `.sql`、68 个 `CREATE TABLE`）可全部建成，实测 `tables=68`（§3.2）。

| 退出码 | 含义 |
| --- | --- |
| `0` | 建表与全部输入语句执行成功 |
| `1` | `--sql` 为空/文件缺失、`--schema-dir` 不存在/无 `*.sql`、建表失败、输入 SQL 无可执行语句、任一方言转换或 sqlite 执行报错 |
| `2` | 参数非法（argparse 行为） |

## 3. 使用示例

以下命令在仓库根 `E:\github\iwant` 执行；`code_cli.exe`、`samples/`、`knowledge/` 位于
`ai\code-package\validation\` 下。示例与 smoke 用例一一对应（`smoke.ps1:1181-1194`）。

### 3.1 列一致性全量检查（smoke `sql schema check ok`）

```powershell
python ai\code-package\tools\sql_schema_check.py
# 等价于 --sql-dir doc/code-database --tools-dir ai\code-package\tools
```

期望：退出 0；汇总行 `sql_schema_check=ok tables=68 refs=91 skipped=0`。本机实测
（doc-worker18，2026-11-30）：

```text
sql_schema_check=ok tables=68 refs=91 skipped=0
```

`refs=91` 是实际检查的列引用总数（4 个工具 INSERT 列清单 + `tree_stats` 视图 +
`code_v3_tree_query.sql` 模板 + `tree_query_sql_check.py` 常量），`tables=68` 与 sqlite_sim 建表数一致。

列不自洽的失败样例（只把 `--tools-dir` 换到临时目录，`--sql-dir` 仍用真实 schema）：

```powershell
$toolsDir = Join-Path $env:TEMP 'p92_schema_tools'
New-Item -ItemType Directory -Path $toolsDir -Force | Out-Null
@'
"""tiny fake generator."""
SQL = "INSERT INTO `code_tree_node` (`file`,`not_a_column`) VALUES ('x',1);"
'@ | Set-Content -Encoding utf8 (Join-Path $toolsDir 'tree_import.py')
python ai\code-package\tools\sql_schema_check.py --tools-dir $toolsDir
```

期望：退出 1。注意临时目录只有 1 个工具可解析，其余 3 个工具与 `tree_query_sql_check.py` 缺失
→ `skipped=4`；本机实测：

```text
sql_schema_error: code_tree_node.not_a_column referenced by tree_import.py
sql_schema_check=fail tables=68 refs=53 skipped=4 errors=1
```

### 3.2 sqlite_sim 导入 code_tree_node（smoke `sqlite sim tree import`）

```powershell
$here = 'ai\code-package\validation'
$json = Join-Path $env:TEMP 'p92_tree.json'
$treeSql = Join-Path $env:TEMP 'p92_tree.sql'
& (Join-Path $here 'code_cli.exe') tree (Join-Path $here 'samples\tree_sample.cpp') `
  (Join-Path $here 'knowledge\cpp.kdb') cpp $json
python ai\code-package\tools\tree_import.py --json $json `
  --file 'samples/tree_sample.cpp' --sql $treeSql
python ai\code-package\tools\sqlite_sim.py --sql $treeSql
```

期望：退出 0；`tree_sample.cpp` 有 9 个节点 → `rows=9`（smoke 只匹配 `sqlite_sim=ok .*rows=9`）。
本机实测（doc-worker18，2026-11-30）：

```text
sqlite_sim_note: mysql->sqlite: backticks->double quotes; ON DUPLICATE KEY UPDATE->INSERT OR REPLACE
sqlite_sim=ok files=1 statements=1 rows=9 tables=68
```

### 3.3 sqlite_sim 导入 opt_run（smoke `sqlite sim opt run`）

```powershell
$optSql = Join-Path $env:TEMP 'p92_opt.sql'
python ai\code-package\tools\opt_stats_import.py `
  --cli (Join-Path $here 'code_cli.exe') `
  --src (Join-Path $here 'samples\optimize.cpp') `
  --kdb (Join-Path $here 'knowledge\cpp.kdb') `
  --source optimize.cpp --sql $optSql
python ai\code-package\tools\sqlite_sim.py --sql $optSql
```

期望：退出 0；1 行 `opt_run` → `rows=1`（smoke 只匹配 `sqlite_sim=ok .*rows=1`）。本机实测
（doc-worker18，2026-11-30）：

```text
sqlite_sim_note: mysql->sqlite: backticks->double quotes; ON DUPLICATE KEY UPDATE->INSERT OR REPLACE
sqlite_sim=ok files=1 statements=1 rows=1 tables=68
```

`--sql` 支持逗号分隔多个文件，可把 tree 与 opt 两份 SQL 一起导入同一内存库；实测
`--sql "$treeSql,$optSql"` → `sqlite_sim=ok files=2 statements=2 rows=10 tables=68`。

### 3.4 坏样例（自测用）

```powershell
$bad = Join-Path $env:TEMP 'p92_bad.sql'
@'
INSERT INTO `code_tree_node` (`file`,`not_a_column`) VALUES ('x',1);
'@ | Set-Content -Encoding utf8 $bad
python ai\code-package\tools\sqlite_sim.py --sql $bad
```

期望：退出 1，报不存在的列。本机实测（doc-worker18）：

```text
sqlite_sim_error: file=C:\Users\PC\AppData\Local\Temp\p92_bad.sql stmt=1: table code_tree_node has no column named not_a_column
```

加 `--keep` 会多打印一行语句摘要（实测）：

```text
sqlite_sim_input: file=C:\Users\PC\AppData\Local\Temp\p92_bad.sql stmt=1 INSERT INTO `code_tree_node` (`file`,`not_a_column`) VALUES ('x',1)
```

语法错误同理：`INSERT INTO ... VALUES;` 实测
`sqlite_sim_error: file=... stmt=1: incomplete input`，退出 1。注意 `file=` 给的是**解析后的完整路径**，
不是文件名；定位时按路径回看源文件。

注意：坏样例放 TEMP，避免污染 `doc/code-database/*.sql` 与 smoke；PowerShell 写含反引号的 SQL 要用
**单引号 here-string**（`@' ... '@`），双引号字符串会把 `` ` `` 当转义符吞掉列名。

## 4. 验证

```powershell
powershell -File ai/code-package/validation/build.ps1
powershell -File ai/code-package/validation/build_gen.ps1
powershell -File ai/code-package/validation/smoke.ps1
python ai/code-package/tools/capability_check.py
```

| 门禁/断言 | 期望 | 实测 |
| --- | --- | --- |
| `build.ps1` / `build_gen.ps1` | 0 error / 0 warning（本轮无 C++ 改动） | **0/0；build_gen 未涉及** |
| `smoke.ps1` 全量 | P91 475 + 新增 3 项 = 478，`fail=0` | **pass=478 fail=0** |
| smoke `sql schema check ok`（`smoke.ps1:1183-1184`） | 退出 0 | **PASS** |
| smoke `sqlite sim tree import`（`:1185-1190`） | 退出 0 且输出匹配 `sqlite_sim=ok .*rows=9` | **PASS** |
| smoke `sqlite sim opt run`（`:1191-1194`） | 退出 0 且输出匹配 `sqlite_sim=ok .*rows=1` | **PASS** |
| 本机等价命令（doc-worker18） | schema 68 表全部建成、tree/opt 导入行数 9/1 | 实测：`sqlite_sim=ok files=1 statements=1 rows=9 tables=68`、`... rows=1 tables=68`；两文件合并 `files=2 rows=10` |
| 本机等价命令（doc-worker18，schema check） | 退出 0、`tables=68 refs=91 skipped=0`；坏样例退出 1 | 实测：`sql_schema_check=ok tables=68 refs=91 skipped=0`；坏样例 `sql_schema_check=fail ... errors=1` |
| `capability_check.py` | `capability=ok total=29 supported=26 partial=0 planned=3` | 实测（doc-worker18 自测）：`capability=ok total=29 supported=26 partial=0 planned=3` |
| `json.load(capability.json)` | JSON 合法、items=29 | 实测（doc-worker18 自测）：`json=ok items=29` |

本次（doc-worker18）capability 自测输出：

```text
json=ok items=29
capability=ok total=29 supported=26 partial=0 planned=3
```

> 说明：`sql_schema_check` 与 `sqlite_sim` 是 code database 工具层能力，本轮**不新增 supported**：
> P91 已有的 `sql-lint` 条目继续保持 planned（note 追加 P92 的列一致性/执行模拟说明），新增
> `{"construct": "sql-sim", "status": "planned", ...}` 一条；条目数 28 → 29，`planned` 2 → 3。
> Lead 在 smoke/build 通过后可把 `sql-lint`/`sql-sim` 升级为 supported 并补 sample/smoke 标签
> （`sql schema check ok` / `sqlite sim tree import` 标签已在 `smoke.ps1:1183-1194` 存在）。

## 5. 限制（如实）

- **MySQL→SQLite 转换不是等价翻译**：只覆盖代码库现有 DDL/DML 用到的语法子集；`ENUM`→`TEXT`、
  去掉 `UNSIGNED`/`AUTO_INCREMENT`/`ON UPDATE`/`CHARSET`/`ENGINE` 后，列约束、默认值、
  主键自增行为都可能与 MySQL 不同。SQLite 通过不代表 MySQL 通过，只能当“至少能解析执行一次”的
  冒烟；反过来 SQLite 报错也可能只是方言差异，不一定是 SQL 真错。
- **无 MySQL 真实行为**：不验证 MySQL 语法/语义、字符集与排序规则（utf8mb4 大小写/重音比较）、
  存储引擎、事务与锁、`ON DUPLICATE KEY UPDATE` 的覆盖语义、`VALUES()` 函数、时间类型时区；
  `sql_lint` 已有的“无 MySQL 执行”限制继续成立
  （[88-p91-batch-profile-sqllint.md:402-404](88-p91-batch-profile-sqllint.md)）。
- **`ON DUPLICATE KEY UPDATE` 语义不等价**：实现统一转 `INSERT OR REPLACE`（先删后插，触发器、
  自增 id、级联、未列出列的默认值行为都与 MySQL 的“按唯一键更新指定列”不同），`VALUES(col)`
  写法被整段丢弃；stdout 的 `sqlite_sim_note:` 会明示该策略（§2.7）。
- **双引号标识符可能被当字符串**：反引号转双引号后，SQLite 默认的 DQS 兼容行为会把
  SELECT/表达式里不存在的 `"col"` 当字符串字面量而不是报错（本机 SQLite 3.45.3 实测
  `select "b" from t` 返回 `'b'`）；`INSERT` 列清单仍会正确报
  `table X has no column named Y`。因此模拟通过不代表 SELECT 里的列名拼写正确。
- **列提取是启发式的**：`sql_schema_check` 从 `CREATE TABLE` 括号内按逗号/标识符取列名，
  `CREATE TABLE ... LIKE`/`AS SELECT` 被忽略，生成列、函数索引、跨行内联注释可能漏检；
  多表/JOIN/派生表的 SELECT 无法归属来源表时直接跳过（不计入 `skipped`），`INSERT ... SELECT`
  不匹配 `INSERT_RE`。`skipped` 的计数单位是“检查来源”（工具/模板/checker），不是列引用数，
  `skipped>0` 只说明“少查了一部分”，不能当成通过依据。
- **工具源码静态提取的边界**：`INSERT` 列清单在运行时由变量拼接、循环生成、或从外部文件读取时，
  静态检查无法覆盖；只能保证当前 4 个工具“字面量 / 隐式拼接字符串 / 字面量元组 `join`”三种形态。
- **SQLite 的强弱类型差异**：SQLite 类型亲和性允许把字符串写进 `INT` 列（`'abc'` 不报错），
  `NOT NULL`/`UNIQUE` 之外的大部分 MySQL 约束不生效；`rows` 只累加输入 `INSERT`/`REPLACE` 的
  `rowcount`（正数），schema 种子语句、`UPDATE`/`DELETE`、被 `INSERT OR REPLACE` 覆盖的行都不区分。
- **只建 `CREATE TABLE`，不建视图/索引/存储过程**：`tree_stats` 视图、`FULLTEXT`/前缀索引、
  `DELIMITER` 存储过程体不在模拟范围；当前 11 个 `.sql` 的 68 个 `CREATE TABLE` 实测可全部建成，
  但若新增 SQLite 无法转换的 DDL，会整体建库失败（§3.2）。
- **内存库不落盘、不复查**：执行完即销毁，`--keep` 只打印失败语句摘要，无法把模拟结果交给下游查询；
  每次都是冷启动建库，规模大时耗时线性增长。
- **诊断只有文件 + 语句序号**：`sqlite_sim_error` 没有行列号；`sql_schema_check` 报“表.列 + 引用者文件”，
  不报具体行号，定位仍要回看源文件。
- **smoke 断言是行数硬编码**：`rows=9`/`rows=1` 依赖 `tree_sample.cpp` 的 9 个节点与
  `optimize.cpp` 的 1 条 `opt_run`；样例/统计口径变化需要同步 smoke。
- **仅本机 Windows + Python 3 验证**，跨平台未回归（脚本无平台分支，POSIX 理论一致；`sqlite3` 为标准库）。

## 6. 下一轮建议（P93）

1. **全量回归 + 门禁统一**：把 `sql_lint`/`sql_schema_check`/`sqlite_sim` 与 `kdb_sql_sync.py`、
   `tree_profile_check.py` 等静态 checker 收进一个 `tools_check` 门禁脚本，smoke 里逐条断言改为
   跑一次门禁；同时复核 P0–P92 的 478 项断言与两套 build 无回归。
2. **capability 审计**：`sql-lint`/`sql-sim` 满足 supported 条件（真实 sample + smoke 标签 +
   本机实际输出）后升级；并审计既有 supported 条目的 sample/smoke 是否仍与当前 smoke 文本匹配，
   避免标签改名后静默失效。
3. **SQL 模板一致性**：让 `sql_lint` 的 `INSERT` 检查复用 `sql_schema_check` 的列集合，把
   “列数一致”升级为“列名属于表”；对 `tree_import.py`/`opt_stats_import.py` 等生成的 SQL 做
   端到端校验（生成 → lint → schema → sqlite 执行）一条龙。
4. **可选小项**：`sqlite_sim` 增加 `--dump`/`--sqlite-out` 保存内存库文件、支持 `UPDATE/DELETE/SELECT`
   结果断言、`--json` 结构化统计；`sql_schema_check --json`；`sql_lint` 与 `sql_schema_check` 共享
   词法层（抽出公共模块）；把 P92 两个工具纳入 `help tools` 数据主题。

## 7. 版本（占位）

- 新增：`ai/code-package/tools/sql_schema_check.py`（887 行，schema-worker，task-57；本机实测
  `sql_schema_check=ok tables=68 refs=91 skipped=0`）
- 新增：`ai/code-package/tools/sqlite_sim.py`（616 行，sqlite-worker，task-58；本机实测
  `sqlite_sim=ok ... rows=9 tables=68` / `rows=1 tables=68`）
- 文档：`doc/code-database/89-p92-sql-schema-sqlite.md`（本文，doc-worker18）
- capability：`sql-lint` note 追加 P92 说明（仍 planned）；新增 `sql-sim` planned 条目
  （28 → 29 条；实测 `capability=ok total=29 supported=26 partial=0 planned=3`、`json=ok items=29`）
- smoke：P91 475 + 新增 3 项 → **实测 478/478 PASS**
- build：**0 error / 0 warning**
- commit：`Add SQL schema check and SQLite simulation`
- tag：`code-package-p92`

## 8. 并行执行（子智能体）

| 角色 | 任务 | 范围 |
| --- | --- | --- |
| schema-worker | `sql_schema_check.py`（CREATE TABLE 列解析、工具 INSERT/SELECT 列校验、`skipped`、输出与退出码） | `ai/code-package/tools/sql_schema_check.py` |
| sqlite-worker | `sqlite_sim.py`（MySQL→SQLite 方言转换、内存库建表、执行输入 SQL、rows/tables 统计） | `ai/code-package/tools/sqlite_sim.py` |
| doc-worker18 | 本文档 + capability `sql-lint` note/新增 `sql-sim` 条目 | `doc/code-database/89-p92-sql-schema-sqlite.md`、`ai/code-package/validation/capability.json` |
| Lead | smoke 3 项断言、构建、回归、capability 复核、commit/push | `smoke.ps1`、构建门禁、git |

两路代码写域不重叠（两个新工具互不引用对方内部符号，只在 smoke 里各自独立调用）；文档只读代码与
既有文档；Lead 统一构建与回归。
