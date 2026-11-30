# 91 P94：code_tree_node SQL 查询执行 tree_sql_query.py

> 前置：P70/P71 `code_tree_node` 入库与 `tree_stats`（[67-p70-tree-find.md](67-p70-tree-find.md)、
> [68-p71-tree-stats.md](68-p71-tree-stats.md)）、P81 JSON 离线查询 `tree_query.py`
> （[78-p81-tree-query.md](78-p81-tree-query.md)）、P84 5 条只读 SQL 模板
> （[81-p84-opt-trend.md](81-p84-opt-trend.md)）、P92 SQLite 离线模拟导入
> （[89-p92-sql-schema-sqlite.md](89-p92-sql-schema-sqlite.md)）、P93 第十二轮回归
> （[90-p93-regression-12.md](90-p93-regression-12.md)）。
> 来源：P93 §5 第 1 条“tree→SQL 查询端到端”（[90-p93-regression-12.md:131-132](90-p93-regression-12.md)）。
> 本轮新增 Python 工具 `ai/code-package/tools/tree_sql_query.py`（416 行）：把 P84 的 5 类只读查询
> 从“模板”变成**可执行、可断言**的离线命令（SQLite 内存库执行 `tree_import.py` 生成的
> `code_tree_node` 入库 SQL），不改 CLI/C++/parser/表结构/既有工具语义。实现：sqlquery-worker
> （task-62）；文档与 capability：doc-worker20（task-63）；smoke 3 项断言（`smoke.ps1:1196-1207`）、
> 构建、回归与提交由 Lead 集成（实测数字见 §4）。§2/§3 的实现行号以 2026-11-30 落地版本为准，
> §3 的工具输出为 doc-worker20 本机实测；仅 smoke/build 的集成数字保留 `<!-- LEAD: ... -->` 占位。

## 1. 背景：模板能“校验”，却仍不能“查询”

### 1.1 P70/P71/P84：节点已入库、视图已建、模板已备

- P70 `tree_import.py` 把 `tree` 导出的 `code_tree/1` JSON 逐节点转成幂等
  `INSERT INTO code_tree_node ... ON DUPLICATE KEY UPDATE`，10 个业务列
  `file/node_index/parent_index/kind/name/type/path/line/col/depth`
  （`ai/code-package/tools/tree_import.py:47-67`、[67-p70-tree-find.md:34-41](67-p70-tree-find.md)）。
- P71 给 `code_tree_node` 加 `path` 列并建 `tree_stats` 视图（每文件
  `nodes/classes/functions/variables/parameters`）：
  DDL 见 [code_v3_code_tree.sql:3-19](code_v3_code_tree.sql)、视图见同文件
  [:22-28](code_v3_code_tree.sql)。
- P84 提供 5 条**只读**查询模板 [code_v3_tree_query.sql:14-47](code_v3_tree_query.sql)：
  by kind（[:14-19](code_v3_tree_query.sql)）、by name（[:21-26](code_v3_tree_query.sql)）、
  by path 前缀（[:28-33](code_v3_tree_query.sql)）、per-file 统计 `tree_stats`
  （[:35-39](code_v3_tree_query.sql)）、top-N 深度（[:41-47](code_v3_tree_query.sql)）；
  配套 `tree_query_sql_check.py` 只做静态校验（`tree_query_sql_check=ok selects=5`），不执行
  （[81-p84-opt-trend.md:91-120](81-p84-opt-trend.md)）。
- P81 的 `tree_query.py` 查的是 **JSON** 而不是 SQL：`--kind` 精确、`--name` 大小写敏感子串、
  `--path` 大小写敏感前缀，零命中退出 1（`ai/code-package/tools/tree_query.py:133-141`、
  `:162-180`；[78-p81-tree-query.md:33-90](78-p81-tree-query.md)），明确“不接 SQL/数据库”
  （[78-p81-tree-query.md:183-185](78-p81-tree-query.md)）。**拿 SQL 数据库查树没有工具入口。**

### 1.2 P92 能“执行导入”，但不返回查询结果

- P92 `sqlite_sim.py` 已把 MySQL 语法子集转成 SQLite 可执行语句，在 `:memory:` 库里先建
  `CREATE TABLE` 再执行输入 SQL，输出 `sqlite_sim=ok files=N statements=M rows=R tables=T`
  （[89-p92-sql-schema-sqlite.md:138-206](89-p92-sql-schema-sqlite.md)）。它证明“入库 SQL 能执行”。
- 但 `sqlite_sim.py` 的产物只有计数：内存库执行完即销毁，不落盘、不复查，“无法把模拟结果
  交给下游查询”（[89-p92-sql-schema-sqlite.md:387-388](89-p92-sql-schema-sqlite.md)）；不会执行
  `code_v3_tree_query.sql` 的 SELECT，也不输出任何命中的节点。
- 因此 P84 的 5 条模板与 `tree_import.py` 的 SQL 之间仍缺一步：**无 MySQL 实例时，谁把模板跑出
  结果行**。P93 路线第 1 条正是“把 5 条模板接成可执行查询（离线 SQLite / 真实 MySQL）”
  （[90-p93-regression-12.md:131-132](90-p93-regression-12.md)）；P94 先做离线 SQLite 这一级。

### 1.3 目标

1. 新增 `tree_sql_query.py`：`--sql`（`tree_import.py` 生成的入库 SQL）+ `--query`（5 类）+
   可选 `--value`/`--limit`，一条命令完成“建表 → 导入 → 查询 → 打印”；
2. 输出每条命中行 `tree_sql_row ...` 与汇总行
   `tree_sql_query=ok query=<q> rows=<返回行数> table_rows=<表行数>`；**0 行不算错误**（exit 0）；
3. smoke 新增 3 项断言（`tree sql query kind` / `tree sql query path` / `tree sql query stats`，
   `smoke.ps1:1196-1207`），P93 的 478 项零回归。

## 2. 设计

### 2.1 参数

`argparse`；`--sql`/`--query` 必填（参数器 `ai/code-package/tools/tree_sql_query.py:368-384`，
校验 `:356-365`，`--limit` 解析 `:343-353`）：

| 参数 | 必填 | 作用 |
| --- | --- | --- |
| `--sql` | 是 | `tree_import.py --sql` 生成的 `code_tree_node` 入库 SQL 文件（含 `INSERT ... ON DUPLICATE KEY UPDATE`）；相对路径先按 CWD、再按**仓库根**解析（`resolve_input_path()` `:255-265`） |
| `--query` | 是 | 查询类别：`kind` / `name` / `path` / `stats` / `top`；非法值不是 argparse 报错，而是 `tree_sql_query_error: invalid --query ...` 退出 1 |
| `--value` | 条件 | `kind`/`name`/`path` 的过滤值；`stats`/`top` 忽略；缺 `--value` 时 `tree_sql_query_error: --value is required ...` 退出 1 |
| `--limit` | 否 | 仅 `top` 使用：返回行数上限，默认 `20`；须为 1..1000000 的整数（P98 起收紧；`0`/负数/`abc`/超大值 → 错误退出 1），默认 20；其余查询也会解析该参数，非法值同样报错 |

只使用 Python 标准库 `sqlite3`，全程 `:memory:`，**不写仓库文件**、不连 MySQL
（与 P92 `sqlite_sim.py` 同一离线思路；文件头注释 `:1-54`）。

### 2.2 五类查询语义

| `--query` | 过滤/聚合（SQL） | 输出列 | 排序 | 说明 |
| --- | --- | --- | --- | --- |
| `kind` | `kind = ?`（精确） | `kind/name/path/line` | `file, node_index` | 如 `Function` |
| `name` | `name LIKE '%<value>%' ESCAPE '\'`（子串，`%`/`_` 已转义按字面匹配） | `kind/name/path/line` | `file, node_index` | 与 P81 JSON 子串的大小写语义不同（§5） |
| `path` | `path LIKE '<value>%' ESCAPE '\'`（**节点路径**前缀，不是文件路径） | `kind/name/path/line` | `file, node_index` | 如 `Module module/Class Demo` 取整棵子树 |
| `stats` | `GROUP BY kind` + `COUNT(*)` | `kind/count` | `COUNT(*) DESC, kind` | 每 kind 一行；kind 种类数即行数 |
| `top` | `ORDER BY depth DESC, line ASC LIMIT ?` | `kind/name/path/line` | `depth DESC, line ASC` | 最深节点优先；`--limit` 默认 20 |

实现见 `fetch_rows()`（`tree_sql_query.py:303-327`）：`kind` `:307-310`、`name` `:311-314`、
`path` `:315-318`、`stats` `:319-322`、`top` `:323-326`；`--value` 经 `like_escape()` 转义
`%`/`_`/`\`（`:298-300`），并用 `?` 参数绑定（不拼字符串），所以 `--value '%'` 按字面匹配
0 行而不是通配（实测 `rows=0`）。
`kind`/`name`/`path` 与 P84 模板 [1] 的单 kind 过滤 / [2] / [3] 对应，`top` 对应模板 [5] 的
`ORDER BY depth DESC LIMIT 20`（[code_v3_tree_query.sql:14-19](code_v3_tree_query.sql)、
[:21-26](code_v3_tree_query.sql)、[:28-33](code_v3_tree_query.sql)、[:41-47](code_v3_tree_query.sql)）；
`stats` 用 `GROUP BY kind` 代替模板 [1] 的 `COUNT(DISTINCT file)`/`MAX(depth)` 汇总。
与 P81 `tree_query.py` 的差异是**按库内 SQL 语义**（`LIKE`、`GROUP BY`、`ORDER BY ... LIMIT`）
而不是 JSON 内存筛选；模板 [4] 的 per-file `tree_stats` 视图不在本轮 5 类查询内（见 §5、§6）。

### 2.3 code_tree_node 内存建表

在 `:memory:` 库中建与 [code_v3_code_tree.sql:3-19](code_v3_code_tree.sql) 数据列一致的
`code_tree_node`（`CREATE_TABLE_SQL` `ai/code-package/tools/tree_sql_query.py:73-85`）：
**10 个业务列**（忽略 MySQL 自增 `id` 与 `imported_at`，SQLite 隐式 rowid 代替），
并加 `UNIQUE (file, node_index)`（`:84`）复现 P71 的幂等键：

```sql
CREATE TABLE code_tree_node (
  file TEXT NOT NULL, node_index INTEGER NOT NULL, parent_index INTEGER NOT NULL DEFAULT -1,
  kind TEXT NOT NULL DEFAULT '', name TEXT NOT NULL DEFAULT '', type TEXT NOT NULL DEFAULT '',
  path TEXT NOT NULL DEFAULT '', line INTEGER NOT NULL DEFAULT 0,
  col INTEGER NOT NULL DEFAULT 0, depth INTEGER NOT NULL DEFAULT 0,
  UNIQUE (file, node_index)
);
```

- 表结构只服务“导入 + 查询”，不建 `tree_stats` 视图（`stats` 直接 `GROUP BY`）；
  `ON DUPLICATE KEY UPDATE` 被转成 `INSERT OR REPLACE` 后，同一份 SQL 重复执行仍只保留
  `file+node_index` 一行（本机实测：把同一份 9 节点 SQL 拼两遍执行，`table_rows=9`，见 §3.5）。
- 输入 SQL 来自 `tree_import.py`，其列清单固定为
  `file,node_index,parent_index,kind,name,type,path,line,col,depth`
  （`ai/code-package/tools/tree_import.py:59-67`）；列名/列序变化需要同步建表。

### 2.4 MySQL → SQLite 方言转换

`tree_import.py` 的产物是 MySQL 写法，直接给 SQLite 无法执行，需最小转换
（与 P92 `sqlite_sim.py` 的 DDL/DML 转换同源，[89-p92-sql-schema-sqlite.md:149-176](89-p92-sql-schema-sqlite.md)）：

| MySQL 写法（输入 SQL） | SQLite 处理 |
| --- | --- |
| 语句切分 / 注释 | `split_statements()`（`:123-163`）按 `;` 切分，忽略字符串内的 `;`，丢弃 `--`、`#`、`/* */` 注释；只有注释的文件 → `no executable statements` 错误 |
| 反引号标识符 `` `col` `` | 去反引号（`convert_identifiers()` `:188-220`，引号感知：字符串字面量里的反引号/分号不受影响） |
| `INSERT INTO ... VALUES (...), (...), ...` | 多行 `VALUES` 作为一条语句执行 |
| `INSERT ... ON DUPLICATE KEY UPDATE ...` | 先按 `mask_literals()` 定位（不误伤字符串里的同名词），截掉尾段（其中 `VALUES(col)` 是 MySQL 专有），改写成 `INSERT OR REPLACE`（`convert_statement()` `:223-242`） |
| `LOW_PRIORITY`/`DELAYED`/`HIGH_PRIORITY`/`IGNORE` 修饰、`REPLACE INTO` | 映射为 `INSERT OR REPLACE` / `INSERT OR IGNORE`（`:230-241`） |
| 非 `INSERT`/`REPLACE` 语句（如 `CREATE TABLE`、`SELECT`） | 直接报错（`import_sql()` `:272-290`，`:283-285`），不会静默跳过 |
| 字符串转义 `''` / `\\` | 切分/掩盖时按 MySQL 规则识别（`skip_quoted()` `:101-120`）；真正写入 SQLite 时 SQLite 不把 `\` 当转义符（§5） |

转换的目标是“**让 `tree_import.py` 生成的当前 SQL 能执行**”，不是通用 MySQL 兼容层：
`ENUM`/`ENGINE`/`AUTO_INCREMENT` 等只在 DDL 出现，而本工具的建表由自己完成，不解析 schema 目录。

### 2.5 输出格式与退出码

每条结果行（`kind`/`name`/`path`/`top`，`print_row()` `:330-336`）：

```text
tree_sql_row kind=<kind> name=<name> path=<path> line=<line>
```

`stats` 的结果行：

```text
tree_sql_row kind=<kind> count=<n>
```

汇总行（`main()` `:408-411`；`rows` = 本次打印的结果行数，`table_rows` = 导入后
`code_tree_node` 总行数）：

```text
tree_sql_query=ok query=<kind|name|path|stats|top> rows=<n> table_rows=<m>
```

失败统一 `tree_sql_query_error: ...`（stdout 一行，便于脚本判定）：

| 退出码 | 含义 |
| --- | --- |
| `0` | SQL 导入与查询都成功，已打印汇总行；**`rows=0` 也退出 0**（零命中不是错误） |
| `1` | `--sql` 缺失/文件不存在/读不了/无有效语句/语句非 INSERT-REPLACE/执行报错；`--query` 缺失或非法；`kind`/`name`/`path` 缺 `--value`；`--limit` 非法（全部走 `tree_sql_query_error`） |
| `2` | argparse 自身用法错误（如未知选项、选项缺值） |

## 3. 使用示例

以下命令在仓库根 `E:\github\iwant` 执行；`code_cli.exe`、`samples/`、`knowledge/` 位于
`ai\code-package\validation\` 下。前置步骤与 smoke 用例一致（`smoke.ps1:1196-1199`）：

```powershell
$here = 'ai\code-package\validation'
$json = Join-Path $env:TEMP 'p94_tree.json'
$sql  = Join-Path $env:TEMP 'p94_tree.sql'
& (Join-Path $here 'code_cli.exe') tree (Join-Path $here 'samples\tree_sample.cpp') `
  (Join-Path $here 'knowledge\cpp.kdb') cpp $json
python ai\code-package\tools\tree_import.py --json $json --file 'samples/tree_sample.cpp' --sql $sql
# → tree_language=cpp tree_items=9 ...；tree_import=ok file=samples/tree_sample.cpp nodes=9
```

`tree_sample.cpp` 共 10 行、9 个节点（`samples/tree_sample.cpp:1-10`）：
`Module module` / `Comment` / `Class Demo` / `Variable count` / `Function add` /
`Parameter a` / `Parameter b` / `Variable sum` / `Variable main_value`。

### 3.1 kind（smoke `tree sql query kind`）

```powershell
python ai\code-package\tools\tree_sql_query.py --sql $sql --query kind --value Function
```

期望：只命中 `Function add` 1 行，`rows=1`、`table_rows=9`（smoke 断言
`tree_sql_query=ok query=kind rows=1`，`smoke.ps1:1201-1202`）。本机实测（doc-worker20，
2026-11-30，`tree_sql_query.py` 416 行）：

```text
tree_sql_row kind=Function name=add path=Module module/Class Demo/Function add line=5
tree_sql_query=ok query=kind rows=1 table_rows=9
```

### 3.2 path（smoke `tree sql query path`）

```powershell
python ai\code-package\tools\tree_sql_query.py --sql $sql --query path --value 'Module module/Class Demo'
```

期望：`Class Demo` 整棵子树 6 个节点（Class + Variable count + Function add + 2 Parameter +
Variable sum），`rows=6`、`table_rows=9`（smoke 断言
`tree_sql_query=ok query=path rows=6`，`smoke.ps1:1203-1204`）。本机实测（doc-worker20）：

```text
tree_sql_row kind=Class name=Demo path=Module module/Class Demo line=2
tree_sql_row kind=Variable name=count path=Module module/Class Demo/Variable count line=4
tree_sql_row kind=Function name=add path=Module module/Class Demo/Function add line=5
tree_sql_row kind=Parameter name=a path=Module module/Class Demo/Function add/Parameter a line=5
tree_sql_row kind=Parameter name=b path=Module module/Class Demo/Function add/Parameter b line=5
tree_sql_row kind=Variable name=sum path=Module module/Class Demo/Function add/Variable sum line=6
tree_sql_query=ok query=path rows=6 table_rows=9
```

`path` 是 `Ccode_tree::path_of()` 生成的**节点路径**（`/` 分层，根为 `Module module`），
不是文件系统路径；前缀 `Module module/Class Demo` 命中整棵子树，与 P81 `tree_query.py --path`
的前缀语义一致（大小写处理差异见 §5）。结果按 `file, node_index` 排序，与模板 [3] 一致。

### 3.3 stats（smoke `tree sql query stats`）

```powershell
python ai\code-package\tools\tree_sql_query.py --sql $sql --query stats
```

期望：按 `kind` 分组 6 行（`Variable`=3、`Parameter`=2、`Class`/`Comment`/`Function`/`Module`
各 1），按 `COUNT(*) DESC, kind` 排序；`rows=6`、`table_rows=9`（smoke 只断言
`tree_sql_query=ok query=stats rows=` 前缀，`smoke.ps1:1205-1206`）。本机实测（doc-worker20）：

```text
tree_sql_row kind=Variable count=3
tree_sql_row kind=Parameter count=2
tree_sql_row kind=Class count=1
tree_sql_row kind=Comment count=1
tree_sql_row kind=Function count=1
tree_sql_row kind=Module count=1
tree_sql_query=ok query=stats rows=6 table_rows=9
```

### 3.4 top（最深节点，`--limit` 默认为 20）

```powershell
python ai\code-package\tools\tree_sql_query.py --sql $sql --query top --limit 3
```

期望：按 `depth DESC, line ASC` 取最深 3 行（两个 `Parameter` depth=3、`Variable sum` depth=3），
`rows=3`。本机实测（doc-worker20）：

```text
tree_sql_row kind=Parameter name=a path=Module module/Class Demo/Function add/Parameter a line=5
tree_sql_row kind=Parameter name=b path=Module module/Class Demo/Function add/Parameter b line=5
tree_sql_row kind=Variable name=sum path=Module module/Class Demo/Function add/Variable sum line=6
tree_sql_query=ok query=top rows=3 table_rows=9
```

不带 `--limit` 时默认 20，本样例只有 9 行 → `query=top rows=9`（实测：9 个节点按
`depth DESC, line ASC` 全列出，`table_rows=9`）。同 `depth`/`line` 的行没有额外排序键，
结果顺序不保证稳定（§5）。

### 3.5 零命中、失败与幂等（自测用）

```powershell
# 零命中：rows=0，仍退出 0（不是错误）
python ai\code-package\tools\tree_sql_query.py --sql $sql --query name --value zzz
# 实测 → tree_sql_query=ok query=name rows=0 table_rows=9   (exit 0)

# 输入 SQL 缺失：退出 1
python ai\code-package\tools\tree_sql_query.py --sql "$env:TEMP\no_such_p94.sql" --query stats
# 实测 → tree_sql_query_error: missing sql file: C:\...\Temp\no_such_p94.sql   (exit 1)

# kind/name/path 缺 --value：退出 1
python ai\code-package\tools\tree_sql_query.py --sql $sql --query kind
# 实测 → tree_sql_query_error: --value is required for --query kind   (exit 1)

# --query 非法 / --limit 非法：退出 1（不是 argparse 的 2）
python ai\code-package\tools\tree_sql_query.py --sql $sql --query zzz
# 实测 → tree_sql_query_error: invalid --query 'zzz' (expected kind|name|path|stats|top)   (exit 1)
python ai\code-package\tools\tree_sql_query.py --sql $sql --query top --limit abc
# 实测 → tree_sql_query_error: invalid --limit 'abc' (expected an integer in 1..1000000)   (exit 1)

# 输入不是 INSERT（例如误传建表 SQL）：退出 1
python ai\code-package\tools\tree_sql_query.py --sql "$env:TEMP\p94_bad.sql" --query stats
# 实测 → tree_sql_query_error: stmt 1 is not an INSERT/REPLACE statement: CREATE TABLE t (a INT)   (exit 1)
```

幂等性实测（doc-worker20）：把同一份 9 节点 `INSERT`（含 `ON DUPLICATE KEY UPDATE`）拼成
两份语句的脚本执行 `--query stats` → `tree_sql_query=ok query=stats rows=6 table_rows=9`，
`UNIQUE(file,node_index)` + `INSERT OR REPLACE` 未产生重复行。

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
| `smoke.ps1` 全量 | P93 478 + 新增 3 项 = **481**，`fail=0` | **pass=481 fail=0** |
| smoke `tree sql query kind`（`smoke.ps1:1201-1202`） | 退出 0 且输出匹配 `tree_sql_query=ok query=kind rows=1` | **PASS** |
| smoke `tree sql query path`（`smoke.ps1:1203-1204`） | 退出 0 且输出匹配 `tree_sql_query=ok query=path rows=6` | **PASS** |
| smoke `tree sql query stats`（`smoke.ps1:1205-1206`） | 退出 0 且输出匹配 `tree_sql_query=ok query=stats rows=` | **PASS** |
| 本机工具自测（doc-worker20） | 三条 smoke 等价命令 `kind`/`path`/`stats` 均退出 0 且行数 1/6/6；`top --limit 3` 行数 3 | 实测：`rows=1` / `rows=6` / `rows=6` / `rows=3`，`table_rows=9`；错误路径 5 例均 exit 1（§3.5） |
| `capability_check.py` | `capability=ok total=30 supported=29 partial=0 planned=1` | 实测（doc-worker20 自测）：`capability=ok total=30 supported=29 partial=0 planned=1` |
| `json.load(capability.json)` | JSON 合法、items=30 | 实测（doc-worker20 自测）：`json=ok items=30` |

本次（doc-worker20）capability 自测输出：

```text
json=ok items=30
capability=ok total=30 supported=29 partial=0 planned=1
```

> 说明：`tree_sql_query.py` 是“查询执行层”工具，不扩展语言/优化能力，因此 capability 只新增
> `tree-sql-query` 一条 supported（`sample=samples/tree_sample.cpp`、`smoke="tree sql query kind"`，
> 放在 `sql-sim` 之后），其余 29 条不变：supported 28 → 29、planned 仍 1（`pointer-struct-class`）。

## 5. 限制（如实）

- **只查单文件导入 SQL**：`--sql` 是 `tree_import.py` 对**一个源文件**生成的插入 SQL；多文件
  入库需先把多份 SQL 合并成一个脚本（工具本身没有多文件/目录模式，但脚本里可以放多条
  `INSERT/REPLACE`，按 `;` 切分执行）；`table_rows`/`stats` 都只是这一份 SQL 的行。
  重复导入同一 `file` 靠 `UNIQUE(file,node_index)` + `INSERT OR REPLACE` 去重（实测拼两遍
  仍 9 行），与 MySQL `ON DUPLICATE KEY UPDATE` 的“更新指定列”不完全等价（见下）。
  也不自动刷新：源码改动后要重跑 `tree` → `tree_import.py`。
- **SQLite 方言，不等价 MySQL**：只做 §2.4 的最小转换；`ON DUPLICATE KEY UPDATE` 被截断并改为
  `INSERT OR REPLACE`（先删后插，触发器/自增 id/未列出列的默认值行为与 MySQL 不同，`VALUES(col)`
  整段丢弃）；`utf8mb4` 排序规则、字符串/时间类型行为均未验证。SQLite 通过不代表
  MySQL 通过（P92 同类限制，[89-p92-sql-schema-sqlite.md:359-373](89-p92-sql-schema-sqlite.md)）。
- **无 MySQL 执行**：仓库没有 MySQL 实例，本工具填补的是“离线把查询跑出结果”；模板在 MySQL 8
  上的真实行为（`GROUP BY`/`LIMIT`/`LIKE`、`ON DUPLICATE`、字符集）仍需真实库冒烟
  （[81-p84-opt-trend.md:246-250](81-p84-opt-trend.md)）。
- **`LIKE` 与 `tree_query.py` 语义不完全一致**：过滤值里的 `%`/`_`/`\` 已被 `like_escape()`
  转义并按字面匹配（实测 `--value '%'` → `rows=0`），但 SQLite 的 `LIKE` 默认对 ASCII
  **大小写不敏感**（MySQL `utf8mb4` 默认排序规则同样不敏感，而 P81 `tree_query.py --name/--path`
  是大小写敏感子串/前缀）；`path` 用 `LIKE 'value%'` 与 `startswith` 在通配符/大小写边界上仍可能
  分叉。需要精确匹配时用 `kind`。
- **反斜杠转义差异**：`tree_import.py` 把 `\` 写成 `\\` 以喂 MySQL；SQLite 默认不认 `\` 转义，
  因此含反斜杠的 `file`/`path`（如 Windows 绝对路径）在 SQLite 里会保留双反斜杠——本机实测：
  输入 `path` 写作 `Module module\\sub`（MySQL 表示 1 个反斜杠）导入后查询输出
  `path=Module module\\sub`（2 个反斜杠）。smoke 用 `samples/tree_sample.cpp` 正斜杠路径规避。
- **不是完整 SQL 客户端**：支持多条 `INSERT`/`REPLACE` 语句与多行 `VALUES`，但不支持 JOIN/
  子查询/`CREATE VIEW`/`tree_stats` 视图；5 类查询固定，`stats` 是 `GROUP BY kind` 而不是模板 [4]
  的 per-file 统计；`--limit` 只作用于 `top`；结果只有文本行，没有 `--json`、`--offset`、
  字段投影、排序开关。
- **`top` 同深度/同行的排序不稳定**：SQL 只 `ORDER BY depth DESC, line ASC`，没有
  `file,node_index` 兜底键，同 `depth` 且同 `line` 的行（如两个参数）相对顺序不保证可复现；
  需要稳定顺序时后续给 `top` 补排序键（§6）。
- **内存库不落盘**：每次运行冷启动建表 + 重新导入，规模大时耗时线性增长；查询完即销毁，
  无法把“导入后的库”交给下一步（P92 `sqlite_sim` 同样的内存限制，
  [89-p92-sql-schema-sqlite.md:387-388](89-p92-sql-schema-sqlite.md)）。
- **过滤值是参数绑定但只支持单值**：`--value` 经 `?` 绑定，不做字符串拼接（无注入风险）；
  但每种查询只接受一个过滤值，没有 OR/多值/正则/大小写开关 `--ignore-case`，`--value` 对
  `stats`/`top` 被静默忽略。
- **仅本机 Windows + Python 3 验证**，跨平台未回归（标准库 `sqlite3`，POSIX 理论一致）。

## 6. 下一轮建议（P95）

1. **`help tools` 数据主题**：`help_text.kdb`/`code_v3_help_text.sql` 目前 10 个主题
   （general/tree/tree_find/opt/scan/gen/verify/debug/opt-flow/tree-flow），P92/P94 新增的
   `sql_lint`/`sql_schema_check`/`sqlite_sim`/`tree_sql_query` 都没有 help 条目；补数据行并去掉
   C++ 侧主题白名单（P93 §5 第 2 条，[90-p93-regression-12.md:133-135](90-p93-regression-12.md)）。
2. **`tree_flow` 接查询**：给 `ai/code-package/tools/tree_flow.py` 增加可选第 5 步
   （如 `--sql-query kind --value Function`），在 Step3 生成入库 SQL 后直接调用 `tree_sql_query.py`，
   把“树 → JSON → 查询 → 入库 SQL → 校验”扩成“→ 库内查询 → 结果”，形成真正的端到端闭环。
3. **MySQL 冒烟**：有 MySQL 8 时把 `tree_import.py` SQL 与 5 条模板真跑一次，对照 SQLite 结果
   （行数、`depth` 排序、`LIKE` 大小写、`ON DUPLICATE` 幂等），把“SQLite 通过 ≠ MySQL 通过”
   的边界测清楚。
4. **可选小项**：`tree_sql_query --json`（固定 schema 的结果集）；`--limit/--offset` 推广到
   kind/name/path；`--sql a.sql,b.sql` 或多文件目录；`stats` 增加 per-file 视图/`tree_stats`；
   `top` 补 `file,node_index` 兜底排序键；`--value` 支持 `--ignore-case`/`--exact`；
   与 `sqlite_sim.py` 抽取共享的 MySQL→SQLite 方言转换函数，避免两处维护。
5. **capability 收口**：把 `capability_check.py` 纳入统一 `tools_check` 门禁（P93 §5 第 5 条），
   并复核 30 条的 sample/smoke 标签仍与 smoke 文本一致。

## 7. 版本（占位）

- 新增：`ai/code-package/tools/tree_sql_query.py`（sqlquery-worker，task-62；416 行，5 类查询 +
  SQLite 内存建表/方言转换；本机实测 `kind rows=1` / `path rows=6` / `stats rows=6` /
  `top --limit 3 rows=3`、`table_rows=9`，错误路径 5 例 exit 1）
- 文档：`doc/code-database/91-p94-tree-sql-query.md`（本文，doc-worker20）
- capability：`ai/code-package/validation/capability.json` 新增 `tree-sql-query` supported 一条
  （`sql-sim` 之后；29 → 30 条；实测 `capability=ok total=30 supported=29 partial=0 planned=1`、
  `json=ok items=30`）
- smoke：P93 478 + 新增 3 项 = **实测 481/481 PASS**
- build：**0 error / 0 warning**
- commit：`Add tree SQL query runner`
- tag：`code-package-p94`

## 8. 并行执行（子智能体）

| 角色 | 任务 | 范围 |
| --- | --- | --- |
| sqlquery-worker | `tree_sql_query.py`（5 类查询、SQLite 内存建表、MySQL→SQLite 方言转换、输出/退出码） | `ai/code-package/tools/tree_sql_query.py` |
| doc-worker20 | 本文档 + capability `tree-sql-query` | `doc/code-database/91-p94-tree-sql-query.md`、`ai/code-package/validation/capability.json` |
| Lead | smoke 3 项断言、构建、回归、capability 复核、commit/push | `smoke.ps1`、构建门禁、git |

两路写域不重叠（工具新增 vs 文档/capability）；文档只读既有代码/文档，不修改实现；Lead 统一构建与回归。

