# 92 P95：help tools 主题 + tree_flow --query 库内查询联动

> 前置：P74/P75 数据驱动 help 与 `help --json`/`help all`（[71-p74-help-text.md](71-p74-help-text.md)、
> [72-p75-help-json.md](72-p75-help-json.md)）、P89 help 主题扩到 10 个与 C++ 白名单
> （[86-p89-batch-help.md](86-p89-batch-help.md)）、P88/P90 `tree_flow.py` 四步链路与批量模式
> （[85-p88-tree-flow.md](85-p88-tree-flow.md)、[87-p90-flow-batch.md](87-p90-flow-batch.md)）、
> P94 `tree_sql_query.py` 五类只读查询（[91-p94-tree-sql-query.md](91-p94-tree-sql-query.md)）、
> P93 第十二轮回归与下一阶段路线（[90-p93-regression-12.md](90-p93-regression-12.md)）。
> 来源：P94 §6 第 1 条“help tools 数据主题”与第 2 条“tree_flow 接查询”
> （[91-p94-tree-sql-query.md:370-376](91-p94-tree-sql-query.md)）、P93 §5 第 2 条 help 覆盖全工具
> （[90-p93-regression-12.md:133-135](90-p93-regression-12.md)）。
> 本轮新增 `help tools` 数据主题（priority 90，主题 10→11）与 `tree_flow --query/--value/--limit`
> （Step3 生成入库 SQL 后直接调用 `tree_sql_query.py`），不改 CLI 业务/parser/动作表/表结构/既有
> 工具语义。实现：helptools-worker（task-64，help 数据 + C++ 白名单 + checker）、queryflow-worker
> （task-65，`tree_flow.py`）；文档与 capability：doc-worker21（task-66）；smoke 2 项断言
> （`smoke.ps1:1208-1213`）、构建、回归与提交由 Lead 集成（实测数字见 §4）。
> §2 行号为 2026-11-30 落地版本基线（`tree_flow.py` 473 行、`code.cpp` 950 行、`help_text_check.py`
> 223 行）；§3 工具侧输出为 doc-worker21 本机实测，`help tools`（需 P95 重建的 `code_cli.exe`）、
> smoke/build 的集成数字保留 `<!-- LEAD: ... -->` 占位。

## 1. 背景：help 停在 10 主题，tree→SQL 查询仍要手工两步

### 1.1 help 已 10 主题，P91–P94 的新工具没有条目

- P74 建立数据驱动 help：`help_text.kdb` + `code_v3_help_text.sql` 种子 + `help_text_check.py`
  三方一致性校验；P75 增加 `help --json`/`help all`，两者都由数据文件动态枚举
  （[71-p74-help-text.md:6-12](71-p74-help-text.md)、[72-p75-help-json.md:6-13](72-p75-help-json.md)）。
- P89 把主题从 8 扩到 10：`general/tree/tree_find/opt/scan/gen/verify/debug/opt-flow/tree-flow`
  （priority 10–81），同时把 `opt-flow`/`tree-flow` 加进 C++ 侧白名单
  （[86-p89-batch-help.md:36-47](86-p89-batch-help.md)、
  [86-p89-batch-help.md:149-177](86-p89-batch-help.md)）。
- 但主题识别仍是**代码内白名单**：`code_is_data_help_topic()` 只认白名单里的 topic
  （P95 前 `src/code/code.cpp:255-259`），`help tools` 这类不在白名单的 topic 直接走
  `Error:unknown help topic` 退出 1。P91–P94 新增的 `tree_batch_profile`/`sql_lint`/
  `sql_schema_check`/`sqlite_sim`/`tree_sql_query`/`opt_trend`/`package_class_audit`
  都没有 help 条目，用户只能读源码或 `doc/code-database/` 文档。
- P93 §5 第 2 条把“help 覆盖全工具、补 `help tools` 数据主题”列为 P94+ 路线
  （[90-p93-regression-12.md:133-135](90-p93-regression-12.md)）。

### 1.2 P94 的 tree_sql_query 与 tree_flow 之间仍隔“手工两步”

- P88/P90 `tree_flow.py` 把“树 → JSON → 查询 → 入库 SQL → 校验”压成一条命令：Step1 `tree`
  导出 `code_tree/1` JSON、Step2 `tree_query.py` 查 JSON、Step3 `tree_import.py` 生成幂等
  `code_tree_node` INSERT SQL、Step4 两个静态 checker；单文件与批量模式都只到“生成 SQL”为止
  （[85-p88-tree-flow.md:31-54](85-p88-tree-flow.md)、
  [87-p90-flow-batch.md:92-119](87-p90-flow-batch.md)）。
- P94 `tree_sql_query.py` 能在 SQLite 内存库执行 5 类只读查询（kind/name/path/stats/top），
  输入是 `tree_import.py` 生成的入库 SQL 文件（[91-p94-tree-sql-query.md:17-59](91-p94-tree-sql-query.md)）。
- 但两者之间没有连线：用户得先从 `tree_flow=ok ... sql=<path>` 汇总行里**手抄** SQL 路径，
  再单独跑一条 `python tree_sql_query.py --sql <path> --query ...`——一条流水变成两条命令、
  两个进程，路径靠人工传递。P94 §6 第 2 条建议给 `tree_flow` 增加可选第 5 步直接调
  `tree_sql_query.py`（[91-p94-tree-sql-query.md:374-376](91-p94-tree-sql-query.md)）。

### 1.3 目标

1. help 数据（kdb + SQL 种子）新增 `tools` 主题（priority 90），C++ 白名单同步接受：
   主题数 10 → 11；`help tools` 退出 0 且输出含 `tree_flow`/`sql_lint`；`help --json` 11 个 topic；
   `help all` 11 行；`help_text_check.py` 输出 `topics=11`。
2. `tree_flow.py` 新增可选 `--query/--value/--limit`：Step3 生成 SQL 后立即调用同目录
   `tree_sql_query.py`；单文件模式在汇总行后追加 `tree_flow_query=ok query=<q> rows=<n>`；
   查询失败 `tree_flow_error: step=tree_sql_query ...` 退出 1；批量模式在每文件行与汇总行
   追加查询行数。
3. smoke 新增 2 项断言（`help tools topic`、`tree flow query`，`smoke.ps1:1208-1213`），
   P94 的 481 项零回归（总数 483）。

## 2. 设计

### 2.1 help tools 数据主题

**改动四处（数据两处、入口一处、checker 一处）**：

| 文件 | 改动 |
| --- | --- |
| `ai/code-package/validation/knowledge/help_text.kdb` | 末尾追加第 11 行 `help tools 90 tools: tree_flow/opt_flow/...; run --help or docs under doc/code-database`（10 → 11 条；文件头 topic 注释 `:3` 同步为 11 个） |
| `doc/code-database/code_v3_help_text.sql` | `INSERT ... VALUES` 幂等种子追加 `('tools','','tools: ...',90,1)`（10 → 11 行，`:31`；文件头“same 10 rows”改 11，`:3`） |
| `src/code/code.cpp` | `code_is_data_help_topic()` 白名单追加 `"tools"`（`src/code/code.cpp:256-260`），`help tools` 走 `intel_help()` 数据路径 |
| `ai/code-package/tools/help_text_check.py` | `TOPICS` 追加 `"tools"`（`:17-18`），期望条数 10 → 11，输出 `help_text_check=ok topics=11` |

数据行 body（kdb 与 SQL 逐字一致，checker 强校验）：

```text
tools: tree_flow/opt_flow/tree_batch_profile/tree_sql_query/sql_lint/sql_schema_check/sqlite_sim/opt_trend/package_class_audit; run --help or docs under doc/code-database
```

- `tools` 是**聚合入口**而不是某个 CLI 命令：`help_text` 的 `command` 列写 `''`（全局主题语义，
  与 `general` 相同），priority 90 排在 `tree-flow`（81）之后。
- 一行 body 只列工具名 + 一句“看 `--help` 或 `doc/code-database/` 文档”，保持 P74 的单行文本格式
  （不引入多行/子主题）。
- 数据文件与 C++ 白名单是**两处**：只加数据不改白名单，`help tools` 仍 `unknown topic`；只改白名单
  不加数据，`intel_help("tools")` 返回 0 后仍落到 `Error:unknown help topic` 分支（§5）。

**11 个主题与优先级**（`help --json`/`help all` 全部由数据文件枚举）：

| topic | priority | 说明 |
| --- | --- | --- |
| general | 10 | 全局用法 |
| tree | 20 | `tree` 命令 |
| tree_find | 21 | `tree_find` 命令 |
| opt | 30 | `opt` 规则流水 |
| scan | 40 | token 统计 |
| gen | 50 | 代码生成 |
| verify | 60 | 隔离校验 |
| debug | 70 | 语义/校验轨迹 |
| opt-flow | 80 | `opt_flow.py` 编排 |
| tree-flow | 81 | `tree_flow.py` 编排 |
| **tools** | **90** | **本轮新增：`ai/code-package/tools` 脚本清单** |

行为变化：

- `help tools`：白名单命中 → `intel_help("tools")` 打印数据行 → 退出 0（smoke `help tools topic`，
  断言输出含 `tree_flow` 与 `sql_lint`，`smoke.ps1:1210`）。
- `help --json`：`intel_help_json(nullptr)` 输出 11 条 `{"schema":"help_text/1","topics":[...]}`；
  `help all`：11 行 `topic: <topic>`（按 topic 名排序）。
- `help zzz` 仍退出 1；`help opt-flow`/`help tree-flow`/`help tree` 等既有主题行为不变
  （`src/code/code.cpp:866-928` 的 `help()` 分支未改逻辑，只多了白名单一个词）。
- smoke 通过 `$env:CODE_HELP_FILE` 指向 `knowledge/help_text.kdb`（`smoke.ps1:1208-1211`），
  不依赖仓库相对路径探测。

### 2.2 tree_flow --query 参数

`argparse` 新增三个可选参数（`ai/code-package/tools/tree_flow.py:269-281`），单文件与批量模式都可用：

| 参数 | 必填 | 作用 |
| --- | --- | --- |
| `--query Q` | 否 | 开启查询步骤；`Q` 取 `kind` / `name` / `path` / `stats` / `top`，与 `tree_sql_query.py` 完全一致；不给则整步跳过，输出与 P90 逐字相同 |
| `--value V` | 否 | `kind/name/path` 的过滤值，原样传给 `tree_sql_query.py`；`stats/top` 子工具会忽略；默认 `None`（不传 `--value`） |
| `--limit L` | 否 | 仅 `top` 使用的返回行数上限，原样传 `--limit`；不传时由 `tree_sql_query.py` 默认 20 |

要点：

- **合法性由子工具负责**：`--query` 非法值、`kind/name/path` 缺 `--value`、`--limit` 非负整数
  检查全部在 `tree_sql_query.py`（P94 §2.1）内完成，`tree_flow` 不做第二套校验，避免错误语义分叉；
  子工具退出 1 就转成 `step=tree_sql_query` 的 step 失败。
- **`--value/--limit` 单独出现会被忽略**：只有 `--query` 非空才进入查询步骤；没给 `--query` 时
  多传的 `--value/--limit` 不影响任何输出（实测 exit 0、输出与 P90 相同）。
- 不提供 `--query` 时，参数表其余部分、输出行与退出码均与 P90 完全一致（P88/P90 的 smoke 断言保持）。

### 2.3 单文件流程：Step3 之后插入“库内查询”步骤

`_run_pipeline()`（`tree_flow.py:285-374`）在 P88 四步之内插入一个可选步骤：

| 步骤 | 工具 | 契约行 |
| --- | --- | --- |
| Step0 | 解析 JSON/SQL 输出路径（默认 `%TEMP%` 下 `<basename>.tree.json` / `<basename>.tree_node.sql`） | — |
| Step1 | `code_cli.exe tree <src> <kdb> "" <json>` | `tree_language=... tree_items=N` + `tree_json=<path>` |
| Step2 | `tree_query.py --json <json> [--kind] [--name]` | `tree_query=ok matches=M ...` |
| Step3 | `tree_import.py --json <json> --file <src> --sql <sql>` | `tree_import=ok ... nodes=N`（N 必须 = items） |
| **Step3.5（可选）** | **`tree_sql_query.py --sql <上一步 SQL> --query Q [--value V] [--limit L]`** | **`tree_sql_query=ok ... rows=R`** |
| Step4 | `tree_stats_check.py`、`tree_query_sql_check.py` | `...=ok ...` |

查询步骤细节（`tree_flow.py:341-359`）：

1. 输入 SQL 是 **Step3 自己生成的 `sql_path`**（`--sql` 指定路径或 TEMP 默认名），不经过用户手抄，
   保证“生成”和“查询”用的是同一份文件；查询在 Step3 的 `sql_path.is_file()` 校验之后执行。
2. 命令为 `[PYTHON, tree_sql_query.py, --sql, sql_path, --query, args.query]`；`--value` 非 `None`
   时追加，`--limit` 非 `None` 时追加。子进程仍是 `_child()` 契约：捕获 stdout/stderr、无 shell、
   120s 超时（超时 → 退出码 124）、无法启动 → 127（`tree_flow.py:162-176`）。
3. 子进程非 0 → `StepError(STEP_SQL_QUERY, code, digest)`，`main()` 统一打印
   `tree_flow_error: step=tree_sql_query exit=<code>: <摘要>` 并退出 1；摘要沿用 `_digest()`
   （首条含 `error:` 的行，否则首条非空行，截 300 字符，`tree_flow.py:146-152`），所以能看到
   子工具的 `tree_sql_query_error: ...` 原因。
4. 退出 0 后解析汇总行 `tree_sql_query=ok query=<q> rows=<n> table_rows=<m>`，只取 `rows`
   （`SQL_QUERY_OK_PREFIX` `:99`、正则 `SQL_QUERY_ROWS_RE` `:105-107`；`\brows=` 不会误配
   `table_rows=`，因为 `table_` 后没有词边界）。行缺失/字段不全 → `step=tree_sql_query` 失败。
5. 查询行数存入 `FlowResult.query_rows`（新增字段，`:120-128`）；`_pipeline()` 先打印与 P90 相同的
   `tree_flow=ok items=... matches=... sql_rows=... sql=... json=...`，再在 `--query` 时追加一行
   `tree_flow_query=ok query=<q> rows=<n>`（`:377-386`）。
6. 只报行数：`tree_sql_row ...` 明细行与 `table_rows` 不回显（子工具输出被捕获丢弃），需要明细时
   单独跑 `tree_sql_query.py`（§5）。

单文件输出形态（smoke `tree flow query` 用的命令与断言）：

```text
tree_flow=ok items=9 matches=1 sql_rows=9 sql=...\tree_sample.cpp.tree_node.sql json=...\tree_sample.cpp.tree.json
tree_flow_query=ok query=kind rows=1
```

smoke 只断言 `tree_flow_query=ok query=kind rows=1`（`smoke.ps1:1212-1213`）；`tree_flow=ok ...`
行保持 P90 字段顺序，便于既有断言继续匹配。

### 2.4 批量模式：每文件查询 + 汇总行

- 批量参数由 `_batch_args()` 用 `argparse.Namespace(**vars(base))` 复制，`--query/--value/--limit`
  自动下传到每个文件（`tree_flow.py:389-395`）；`--json-out/--sql` 仍只属于单文件模式。
- 每文件成功行：给 `--query` 时追加 ` query_rows=<n>`，不给时保持 P90 行逐字不变
  （`tree_flow.py:433-439`）：
  `tree_flow_batch_file=<name> ok items=I matches=M query_rows=R`
- 汇总行：给 `--query` 时追加 ` query_rows_total=<Σ>`（`tree_flow.py:449-455`）：
  `tree_flow_batch=ok files=N ok=K fail=F items_total=X matches_total=Y query_rows_total=Z`
- `query_rows_total` 只累加**成功文件**的查询行数（`:429-432`）；某文件后续 checker 失败时它已有
  的 `query_rows` 不计入汇总（docstring `:62-63`），与“失败文件不贡献统计”的既有约定一致。
- 失败文件仍是 `tree_flow_batch_file=<name> fail: <摘要>`；默认首错即停（查询失败会直接打印
  `tree_flow_error: step=tree_sql_query ...`），`--continue-on-error` 下继续跑下一个文件，
  `ok>0` 仍退出 0（P90 语义，[87-p90-flow-batch.md:111-119](87-p90-flow-batch.md)）。
- 全失败汇总行在 `--query` 时也带 `query_rows_total=0`（`tree_flow.py:441-448`），字段形态与成功行一致。

批量输出形态（samples 两文件 + `--query stats`，实测见 §3.5）：

```text
tree_flow_batch_file=tree_ctor.cpp ok items=7 matches=7 query_rows=6
tree_flow_batch_file=tree_sample.cpp ok items=9 matches=9 query_rows=6
tree_flow_batch=ok files=2 ok=2 fail=0 items_total=16 matches_total=16 query_rows_total=12
```

### 2.5 与 tree_sql_query.py 的契约

| 输入/输出 | tree_flow 侧处理 |
| --- | --- |
| `--sql` | 只用 Step3 生成的 `sql_path`，不接受用户另行指定查询 SQL |
| `--query/--value/--limit` | 原样下传；取值合法性、缺值、零命中语义都由子工具决定（P94 §2.1/§2.5） |
| 汇总行 | 解析 `tree_sql_query=ok query=.. rows=.. table_rows=..`，只取 `rows`；不解析 per-row 明细 |
| 退出码 | 0 继续执行两个静态 checker；非 0 → `step=tree_sql_query`；超时 124 / 无法启动 127 |
| 内存库 | `tree_sql_query.py` 内部 `:memory:` 建表 → 导入 → 查询后销毁；`tree_flow` 不持有数据库、不写库文件 |
| 失败摘要 | 子工具 `tree_sql_query_error: ...` 被 `_digest()` 提取，打印在 `step=tree_sql_query` 行尾 |

### 2.6 内部结构

| 位置 | 内容 | 作用 |
| --- | --- | --- |
| `ai/code-package/tools/tree_flow.py:3-71` | 模块 docstring | 补 P95 查询步骤、`tree_flow_query` 行、批量追加字段与失败行 |
| `:92` | `STEP_SQL_QUERY = "tree_sql_query"` | 失败定位的 step 名 |
| `:99` | `SQL_QUERY_OK_PREFIX` | 解析子工具汇总行前缀 |
| `:105-107` | `SQL_QUERY_ROWS_RE` | 只匹配 `rows=`，不误配 `table_rows=` |
| `:120-128` | `FlowResult.query_rows` | 单文件流水结果新增查询行数 |
| `:269-281` | `--query/--value/--limit` | P95 新增参数（`--query` 开启步骤） |
| `:341-359` | 可选查询步骤 | 组命令、`_child()` 调用、退出码与 `rows=` 解析 |
| `:377-386` | `_pipeline()` | P90 汇总行后追加 `tree_flow_query=ok ...` |
| `:389-395` | `_batch_args()` | 批量下传 `--query/--value/--limit` |
| `:429-432`、`:433-439`、`:449-455` | `_run_batch()` | `query_rows` 累计、每文件行、汇总行 |
| `src/code/code.cpp:256-260` | `code_is_data_help_topic()` | 白名单接受 `"tools"` |
| `ai/code-package/validation/knowledge/help_text.kdb:14` | 第 11 条种子 | `help tools 90 ...` |
| `doc/code-database/code_v3_help_text.sql:31` | 第 11 条幂等种子 | 与 kdb 逐字一致 |
| `ai/code-package/tools/help_text_check.py:17-18` | `TOPICS` +1 | 期望 `topics=11` |
| `ai/code-package/validation/smoke.ps1:1208-1213` | 新增 2 项断言 | `help tools topic`、`tree flow query` |

## 3. 使用示例

以下命令在仓库根 `E:\github\iwant` 执行；`code_cli.exe`、`samples/`、`knowledge/` 位于
`ai\code-package\validation\` 下。§3.2–§3.6 已由 doc-worker21 用 P94 构建的 `code_cli.exe`
（tree/tree_query/tree_import/tree_sql_query 路径 P95 未改）在本机实测；§3.1 的 `help tools`
需要 P95 重建的 `code_cli.exe`（白名单改动），留待 Lead 复核。

### 3.1 help tools（smoke `help tools topic`）

```powershell
$here = 'ai\code-package\validation'
$env:CODE_HELP_FILE = (Join-Path $here 'knowledge\help_text.kdb')
& (Join-Path $here 'code_cli.exe') help tools
Remove-Item Env:CODE_HELP_FILE
```

期望：退出 0，输出一行

```text
tools: tree_flow/opt_flow/tree_batch_profile/tree_sql_query/sql_lint/sql_schema_check/sqlite_sim/opt_trend/package_class_audit; run --help or docs under doc/code-database
```

smoke 断言输出含 `tree_flow` 与 `sql_lint`（`smoke.ps1:1210`）。P95 构建后 Lead 实测：
实测：`tools: tree_flow/opt_flow/tree_batch_profile/tree_sql_query/sql_lint/sql_schema_check/sqlite_sim/opt_trend/package_class_audit; ...`，exit 0

### 3.2 11 主题的数据一致性与机器可读帮助

```powershell
# 两处种子（kdb / SQL）逐字一致 + 条数
python ai\code-package\tools\help_text_check.py

# 机器可读：11 条 topic（数据驱动，不需 P95 重建的 code_cli.exe）
$here = 'ai\code-package\validation'
$env:CODE_HELP_FILE = (Join-Path $here 'knowledge\help_text.kdb')
& (Join-Path $here 'code_cli.exe') help --json
& (Join-Path $here 'code_cli.exe') help all
Remove-Item Env:CODE_HELP_FILE
```

本机实测（doc-worker21，2026-11-30）：

```text
help_text_check=ok topics=11 sql=code_v3_help_text.sql kdb=help_text.kdb
help_json=ok topics=11
topic_list=debug,gen,general,opt,opt-flow,scan,tools,tree,tree-flow,tree_find,verify
help all → 11 行
```

`help zzz` 仍退出 1、`help tree-flow` 仍退出 0（实测，行为未变）。

### 3.3 单文件查询联动（smoke `tree flow query`）

```powershell
$here = 'ai\code-package\validation'
python ai\code-package\tools\tree_flow.py `
  --cli (Join-Path $here 'code_cli.exe') `
  --src (Join-Path $here 'samples\tree_sample.cpp') `
  --kdb (Join-Path $here 'knowledge\cpp.kdb') `
  --kind Function --name add `
  --query kind --value Function
```

期望退出 0，两行输出（本机实测，doc-worker21）：

```text
tree_flow=ok items=9 matches=1 sql_rows=9 sql=C:\Users\PC\AppData\Local\Temp\tree_sample.cpp.tree_node.sql json=C:\Users\PC\AppData\Local\Temp\tree_sample.cpp.tree.json
tree_flow_query=ok query=kind rows=1
```

### 3.4 其它查询类别与零命中

```powershell
# stats：按 kind 分组，rows=6
python ai\code-package\tools\tree_flow.py ... --query stats
# → tree_flow_query=ok query=stats rows=6

# path：节点路径前缀命中整棵子树
python ai\code-package\tools\tree_flow.py ... --query path --value 'Module module/Class Demo'
# → tree_flow_query=ok query=path rows=6

# top：最深节点，--limit 透传
python ai\code-package\tools\tree_flow.py ... --query top --limit 3
# → tree_flow_query=ok query=top rows=3

# 零命中不是错误：子工具 rows=0 仍退出 0 → tree_flow exit 0
python ai\code-package\tools\tree_flow.py ... --query name --value zzz
# → tree_flow_query=ok query=name rows=0
```

四条均为本机实测（doc-worker21，2026-11-30），`--kind/--name`（JSON 查询过滤）未给时
Step2 的 `matches` 等于全部节点数（实测 `matches=9`）。

### 3.5 批量 + 查询

```powershell
$here = 'ai\code-package\validation'
$dir = Join-Path $env:TEMP ('p95_tree_batch_' + [guid]::NewGuid().ToString('N').Substring(0,6))
New-Item -ItemType Directory -Path $dir -Force | Out-Null
Copy-Item (Join-Path $here 'samples\tree_sample.cpp') $dir
Copy-Item (Join-Path $here 'samples\tree_ctor.cpp') $dir

python ai\code-package\tools\tree_flow.py `
  --cli (Join-Path $here 'code_cli.exe') `
  --kdb (Join-Path $here 'knowledge\cpp.kdb') `
  --batch-dir $dir --query stats
```

本机实测（doc-worker21）：

```text
tree_flow_batch_file=tree_ctor.cpp ok items=7 matches=7 query_rows=6
tree_flow_batch_file=tree_sample.cpp ok items=9 matches=9 query_rows=6
tree_flow_batch=ok files=2 ok=2 fail=0 items_total=16 matches_total=16 query_rows_total=12
```

注意 `tree_ctor.cpp` 的 `stats` 也是 6 行（Module/Class/Constructor/Destructor/Function/Parameter
六种 kind 各一行，共 7 个节点）；不加 `--query` 时两文件行与汇总行与 P90 完全相同（无 `query_rows*`）。

### 3.6 失败定位与回归

```powershell
# kind 缺 --value：子工具报错，tree_flow 以 step=tree_sql_query 退出 1
python ai\code-package\tools\tree_flow.py ... --query kind
# → tree_flow_error: step=tree_sql_query exit=1: tree_sql_query_error: --value is required for --query kind

# 非法 --query：退出 1，摘要来自子工具
python ai\code-package\tools\tree_flow.py ... --query zzz
# → tree_flow_error: step=tree_sql_query exit=1: tree_sql_query_error: invalid --query 'zzz' (expected kind|name|path|stats|top)

# 非法 --limit：退出 1
python ai\code-package\tools\tree_flow.py ... --query top --limit abc
# → tree_flow_error: step=tree_sql_query exit=1: tree_sql_query_error: invalid --limit 'abc' (expected a non-negative integer)

# 多传 --value 但不给 --query：被忽略，输出与 P90 相同，exit 0
python ai\code-package\tools\tree_flow.py ... --value ignored
# → tree_flow=ok items=9 matches=9 sql_rows=9 sql=... json=...
```

以上四条本机实测（doc-worker21，2026-11-30）。既有 P88/P90 无查询路径回归实测输出与 P90 逐字一致
（`tree_flow=ok items=9 matches=9 sql_rows=9 ...`，exit 0）。

## 4. 验证

```powershell
powershell -File ai/code-package/validation/build.ps1
powershell -File ai/code-package/validation/build_gen.ps1
powershell -File ai/code-package/validation/smoke.ps1
python ai/code-package/tools/help_text_check.py
python ai/code-package/tools/capability_check.py
```

| 门禁/断言 | 期望 | 实测 |
| --- | --- | --- |
| `build.ps1` / `build_gen.ps1` | 0 error / 0 warning（`code.cpp` 白名单 + Python/数据改动，无表结构变化） | **0/0；build_gen ok** |
| `smoke.ps1` 全量 | P94 481 + 新增 2 项 = **483**，`fail=0` | **pass=483 fail=0** |
| smoke `help tools topic`（`smoke.ps1:1209-1210`） | 退出 0，输出含 `tree_flow` 与 `sql_lint` | **PASS** |
| smoke `tree flow query`（`smoke.ps1:1212-1213`） | 退出 0，输出含 `tree_flow_query=ok query=kind rows=1` | **PASS（doc-worker21 用 P94 构建 exe 等价命令实测，§3.3）** |
| `help_text_check.py` | `help_text_check=ok topics=11` | **实测（doc-worker21）：`help_text_check=ok topics=11 sql=code_v3_help_text.sql kdb=help_text.kdb`** |
| `help --json` / `help all` | 11 个 topic / 11 行 | **实测（doc-worker21，数据驱动）：topics=11、11 行（§3.2）** |
| `capability_check.py` | `capability=ok total=30 supported=29 partial=0 planned=1` | **实测（doc-worker21）：`capability=ok total=30 supported=29 partial=0 planned=1`** |
| `json.load(capability.json)` | JSON 合法、items=30 | **实测（doc-worker21）：`json=ok items=30`** |

本次（doc-worker21）capability 自测输出：

```text
json=ok items=30
capability=ok total=30 supported=29 partial=0 planned=1
```

> 说明：`help tools` 是数据/入口扩展，`tree_flow --query` 是编排层扩展，都不新增语言或优化能力，
> 因此 capability 不新增条目：只给 `tree-flow` 的 note 追加 `; tree_flow --query (P95)`
> （`ai/code-package/validation/capability.json:26`），条目数仍 30（supported 29 / planned 1），
> 与 P94 的 `capability=ok total=30 supported=29 partial=0 planned=1` 完全一致。
> `tree-flow` 的 smoke 标签仍是 `tree flow ok`，P95 的 `tree flow query` 只作为新增断言，不改条目。

## 5. 限制（如实）

- **`help tools` 是静态单行清单**：只列 9 个工具名 + “run --help or docs under doc/code-database”，
  没有每个工具的参数/示例；也不支持 `help tools tree_flow` 这样的子主题（多行/子主题仍是 P74 格式外），
  `help tree-flow` 与 `help tools` 是两条独立条目。
- **数据 + 白名单两处仍要同步**：只补 kdb/SQL 不改 `code_is_data_help_topic()`，`help tools` 仍报
  unknown topic；只改 C++ 白名单不加数据，`intel_help` 返回 0 后仍落 Error。`help_text_check.py`
  只校 kdb↔SQL 一致性，**不校 C++ 白名单**，白名单漏改只能在运行时以退出码 1 暴露。
- **`help tools` 的 smoke 依赖数据文件**：smoke 设置 `CODE_HELP_FILE` 指向 `knowledge/help_text.kdb`；
  数据文件缺失时 `help --json` 报错退出 1、`help all` 回退内建总帮助（P75 行为不变）；白名单里的
  topic 在数据文件缺失时也返回 Error + Hint。
- **查询仍是 SQLite 内存库**：`tree_flow --query` 只是把 P94 工具接成一步，P94 的全部 SQLite
  方言/语义差异原样继承（`ON DUPLICATE` 改写为 `INSERT OR REPLACE`、`LIKE` 大小写不敏感、
  反斜杠转义保留双反斜杠、无 `tree_stats` 视图、零命中不算错误等，
  [91-p94-tree-sql-query.md:329-366](91-p94-tree-sql-query.md)）。SQLite 通过 ≠ MySQL 通过。
- **只查本次生成的单文件入库 SQL**：批量下每个文件各自 `tree_import` 生成自己的 SQL、各自建内存库
  查询，文件之间不共享库；不查历史库/多文件合并库；源码改动要重跑 `tree_flow`，不自动刷新。
- **查询结果只剩行数**：`tree_sql_row` 明细与 `table_rows` 被捕获丢弃，只有 `rows=` 进入
  `tree_flow_query`；没有 `--json` 结果文件、没有 per-row 输出开关，需要明细时仍得单独跑
  `tree_sql_query.py`。
- **`rows=0` 不是失败**：子工具零命中退出 0，所以 `tree_flow --query name --value zzz` 会
  `tree_flow_query=ok ... rows=0` 并退出 0；“查询成功但没查到”与“查询失败”只能靠是否出现
  `step=tree_sql_query` 区分。
- **查询失败会跳过两个静态 checker**：查询在 Step3 后、Step4 前执行；查询失败整条 flow 已失败，
  `tree_stats_check`/`tree_query_sql_check` 不再运行（与 P94 之前“Step3 失败即停”一致）。
- **`--value/--limit` 依赖 `--query`**：不给 `--query` 时被静默忽略（不报错）；`--value` 含空格/
  通配符时由 PowerShell 引号与子工具参数绑定处理，`%` 经 `like_escape()` 按字面匹配。
- **批量子进程串行**：每个文件仍是 `tree` + `tree_query` + `tree_import` + 两个 checker，加
  `--query` 再多一个 `tree_sql_query` 子进程；N 文件耗时线性增长（P90 限制延续）。
- **临时产物不自动清理**：JSON/SQL 默认 `%TEMP%/<basename>.*`，批量内同名 basename 会互相覆盖
  （P90 限制）；`--query` 不额外写文件，查询结果只在内存库。
- **仅本机 Windows + Python 3.12 验证**，POSIX 未回归（脚本无平台分支，Python 标准库理论上一致）。

## 6. 下一轮建议（P96）

1. **capability 收口**：把 `capability_check.py` 纳入统一 `tools_check` 门禁，复核 30 条的
   sample/smoke 标签与计数（P93 §5 第 3/5 条）；剩余 `pointer-struct-class` planned 明确实施或搁置。
2. **MySQL 冒烟**：有 MySQL 8 时把 `tree_import.py` SQL、5 条只读模板与 `tree_flow --query` 真跑一次，
   对照 SQLite 的行数/排序/`LIKE` 大小写/`ON DUPLICATE` 幂等，把“SQLite 通过 ≠ MySQL 通过”的边界
   测清楚（P93 §5 第 6 条、P94 §6 第 3 条）。
3. **`tools_check` 统一门禁**：把 `help_text_check`/`capability_check`/`sql_lint`/`sql_schema_check`/
   `tree_query_sql_check`/`doc_links_check` 等只读 checker 收进一个脚本，smoke 只断言一次，
   失败直接定位到工具（P93 §5 第 5 条）。
4. **help 再进一步**：把 `help tools` 拆成每工具一条子主题（`tree_flow`/`opt_flow`/`sql_lint`…）
   或允许 body 多行 + 参数表；把 C++ 白名单改为“数据文件里存在即接受”，新增主题不再改 C++。
5. **`tree_flow --query` 结构化**：给 `tree_flow` 增加 `--json`（固定 schema `tree_flow/1`，含
   `query/rows/sql path/json path`，批量给 `files[]`），可选 `--detail` 输出 `tree_sql_row` 明细；
   与 `tree_sql_query --json` 的 schema 对齐。
6. **可选小项**：`--query stats` 同时报 `table_rows`；`--limit` 示例补进 `help tree-flow` body；
   查询结果落 JSON/CSV 文件；与 P91 `tree_batch_profile.py` 联动成“批量 tree → SQL → 查询 → 包画像”。

## 7. 版本（占位）

- 修改：`src/code/code.cpp`（`code_is_data_help_topic()` 白名单 + `"tools"`；949 → 950 行，
  helptools-worker）
- 修改：`ai/code-package/validation/knowledge/help_text.kdb`（10 → 11 条，`:14`）、
  `doc/code-database/code_v3_help_text.sql`（幂等种子 10 → 11 行，`:31`）
- 修改：`ai/code-package/tools/help_text_check.py`（`TOPICS` 10 → 11，`:17-18`；223 行不变）
- 修改：`ai/code-package/tools/tree_flow.py`（396 → 473 行；`--query/--value/--limit`、
  `FlowResult.query_rows`、单文件 `tree_flow_query` 行、批量 `query_rows/query_rows_total`，
  queryflow-worker）
- 文档：`doc/code-database/92-p95-help-tools-query.md`（本文，doc-worker21）
- capability：`ai/code-package/validation/capability.json` 仅更新 `tree-flow` note
  （追加 `; tree_flow --query (P95)`；条目数 30 不变；实测
  `capability=ok total=30 supported=29 partial=0 planned=1`、`json=ok items=30`）
- smoke：P94 481 + 新增 2 项 = **实测 483/483 PASS**
- build：**0 error / 0 warning**
- commit：`Add help tools topic and tree query flow`
- tag：`code-package-p95`

## 8. 并行执行（子智能体）

| 角色 | 任务 | 范围 |
| --- | --- | --- |
| helptools-worker | help tools 数据 + C++ 白名单 + checker（10 → 11 主题） | `src/code/code.cpp`、`knowledge/help_text.kdb`、`code_v3_help_text.sql`、`help_text_check.py` |
| queryflow-worker | `tree_flow.py --query` 查询联动（参数、Step3.5、单文件/批量输出与失败） | `ai/code-package/tools/tree_flow.py` |
| doc-worker21 | 本文档 + capability `tree-flow` note | `doc/code-database/92-p95-help-tools-query.md`、`capability.json` |
| Lead | smoke 2 项断言、构建、回归、capability 复核、commit/push | `smoke.ps1`、构建门禁、git |

两路代码写域不重叠（C++/help 数据/checker vs `tree_flow.py`）；文档只读既有代码/文档，不修改实现；
Lead 统一构建、回归与提交。
