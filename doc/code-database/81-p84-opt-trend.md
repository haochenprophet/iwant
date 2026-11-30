# 81 P84：优化趋势报告 opt_trend + tree 查询 SQL 模板

> 前置：P82 `opt_run` 落库（[79-p82-opt-run.md](79-p82-opt-run.md)）、P81 `tree_query.py` 离线查询
> （[78-p81-tree-query.md](78-p81-tree-query.md)）、P71 `code_tree_node` / `tree_stats`
> （[68-p71-tree-stats.md](68-p71-tree-stats.md)）、P77 `CODE_OPT_RANGE`（[74-p77-opt-range.md](74-p77-opt-range.md)）。
> P82 §6 遗留第 2 项是“`opt_run` 历史趋势对比”（[79-p82-opt-run.md:221-223](79-p82-opt-run.md)）；
> “`code_tree_node` 查询模板”连续出现在 P81/P82/P83 的下一轮建议里
> （[78-p81-tree-query.md:205-207](78-p81-tree-query.md)、[79-p82-opt-run.md:224-227](79-p82-opt-run.md)、
> [80-p83-class-members.md:332-335](80-p83-class-members.md)）。
> 本轮补齐两块**只读**数据层：`opt_trend.py` 汇总多份 `opt_run` SQL 快照成趋势报告；
> `code_v3_tree_query.sql` 提供 5 条 `code_tree_node` / `tree_stats` 查询模板 + 静态 checker。
> 实现：opttrend-worker（`ai/code-package/tools/opt_trend.py`）、doc-worker10（`code_v3_tree_query.sql`、
> `tree_query_sql_check.py`、本文档、capability）；smoke 断言、构建、回归与提交由 Lead 集成（数字见 §5 实测）。
> 本轮**无 C++ 改动**，只有 Python 工具 + SQL 模板 + 数据/文档。

## 1. 背景：统计已落库、树已入库，但缺“多快照对比”和“库内查询模板”

### 1.1 opt 统计只在单次快照里，无法做趋势

- P82 把 `opt` 运行时打印的三行统计解析成 `opt_run` 的一行 13 列
  （`src/code/code_optimize.cpp:394-406` 的 `opt_stats`/`opt_rules`/`opt_range`；
  DDL 见 [code_v3_opt_run.sql](code_v3_opt_run.sql)，列顺序见
  `ai/code-package/tools/opt_stats_import.py:15-21`，幂等 INSERT 见同文件 `:168-181`）。
- 但 `opt_run.source` 是**唯一键**，同一 source 再次导入是 UPSERT，**只保留最新一次**
  （[79-p82-opt-run.md:86-88](79-p82-opt-run.md)、[79-p82-opt-run.md:199-201](79-p82-opt-run.md)）。
  想看两次运行的折叠率/规则命中/跳过率变化，只能每次换一个 source 标签
  （如 `optimize.cpp@2026-11-30`），而目前**没有工具消费这些离线 SQL**：导入工具只写 INSERT 文本，
  对比时要人工打开多个 SQL 文件逐列对数。
- P84 补 `opt_trend.py`：把**多份** `opt_stats_import.py` 生成的 `opt_run` SQL 快照汇总成一份报告
  （每个 run 一行 + 总计），不接 MySQL、不改 C++，让“多快照对比”先可用、可断言。

### 1.2 tree 只有 JSON 查询通道，没有随仓库维护的 SQL 模板

- P81 的 `tree_query.py` 只查 `tree` 导出的 `code_tree/1` JSON，明确“不接 SQL/数据库”
  （[78-p81-tree-query.md:183-185](78-p81-tree-query.md)），也无 MySQL 依赖。
- 数据层 P71 早已有 `code_tree_node` 表（`doc/code-database/code_v3_code_tree.sql:3-19`，
  列 `file/node_index/parent_index/kind/name/type/path/line/col/depth`）与 `tree_stats` 视图
  （同文件 `:22-28`）；但“库里怎么查”只有零散示例
  （[68-p71-tree-stats.md:36-41](68-p71-tree-stats.md)），没有随仓库维护、可被门禁校验的模板文件。
- P84 补 `code_v3_tree_query.sql`：5 条**只读**查询模板（kind / name / path / per-file / top-N），
  配套静态 checker `tree_query_sql_check.py`，作为 `tree_import.py` 导入后的“库内查询”入口；
  仍不接 MySQL 实例，只保证模板语法/列名/门禁一致。

## 2. 设计

### 2.1 `opt_trend.py`（新增 `ai/code-package/tools/opt_trend.py`）

| 参数 | 必填 | 作用 |
| --- | --- | --- |
| `--sql` | 是 | 逗号分隔的 `opt_run` SQL 文件列表，每个由 `opt_stats_import.py --sql` 生成；按给定顺序处理 |
| `--json` | 否 | **布尔开关**（不带值）；打开后 stdout 只输出一行 JSON，不打印文本报告 |

流程（`opt_trend.py` 的 `main()`；该文件由 opttrend-worker 并行维护，本文按函数名引用）：

1. 按逗号拆 `--sql`，逐个校验文件存在/可读（`load_file()`）；缺失、非 UTF-8、读失败、文件里没有
   `opt_run` INSERT 行 → `opt_trend_error: ...`，退出 1。
2. 用一个小型 SQL tokenizer 只解析 `opt_run` 的 `INSERT ... VALUES (...)`（`_parse_insert()`）：
   - 按 P82 固定 13 列顺序（`RUN_COLUMNS`：`source,rule_set,folded,if_removed,identities,dead_removed,
     nodes_before,nodes_after,parse_errors,range_first,range_last,skipped,collected_at`）校验每行
     **必须恰好 13 个值**；列名列表可省略，写了就必须与 P82 一致（`_parse_insert()` 中的列名校验）。
   - 字符串字面量按 MySQL 规则反转义（`_scan_string()`：`''`→`'`、`\\`→`\`、`\n`/`\t` 等）；
     整数字段校验 `INT` 范围（`_atom_int()`）。
   - `ON DUPLICATE KEY UPDATE` 段被跳过（`,` `;` 处截断，`_skip_statement()`），不参与统计。
3. 汇总 `totals`（`collect_totals()`）：`runs`、`folded_total`、`nodes_before_total`、`nodes_after_total`、
   `nodes_reduced`（before−after）、`errors_total`（`parse_errors` 之和）。
4. 输出文本报告或 JSON（见 2.2）；多个文件时按**文件顺序**输出，**同一 source 在多文件里各保留一行、不合并**
   （这是 `opt_run` 唯一键“只留最新”的反向补偿：对比靠不同标签/不同文件）。

### 2.2 输出格式（文本 / JSON）

文本模式（默认）每个 run 一行，`removed = if_removed + dead_removed`（`report_text()`）：

```text
opt_trend_run source=<label> folded=<n> identities=<n> removed=<n> nodes=<before>..<after> range=<first>:<last> skipped=<n> errors=<n>
...
opt_trend=ok runs=<N> folded_total=<n> nodes_before_total=<n> nodes_after_total=<n> nodes_reduced=<n> errors_total=<n>
```

`--json` 模式 stdout 只打印一行 JSON（`report_json()`），字段固定：

```json
{"schema":"opt_trend/1","sql":["<path>", "..."],"runs":[{"source":"...","rule_set":"...","folded":0,"if_removed":0,"identities":0,"dead_removed":0,"nodes_before":0,"nodes_after":0,"parse_errors":0,"range_first":0,"range_last":0,"skipped":0,"collected_at":"CURRENT_TIMESTAMP"}],"totals":{"runs":0,"folded_total":0,"nodes_before_total":0,"nodes_after_total":0,"nodes_reduced":0,"errors_total":0}}
```

| 退出码 | 含义 |
| --- | --- |
| `0` | 至少一个 run，已输出文本报告/JSON |
| `1` | 文件缺失/不可读/非法、无 `opt_run` INSERT 行、VALUES 字段数或类型不符（`opt_trend_error: ...`） |
| `2` | 参数缺失或非法（argparse 默认行为，如缺 `--sql`） |

### 2.3 `code_v3_tree_query.sql`：5 条只读模板

文件只含注释 + 5 条 `SELECT`（`doc/code-database/code_v3_tree_query.sql:14-47`），不建表、不写数据；
列名取自 P71 DDL，`path` 是 `Ccode_tree::path_of()` 生成的节点路径（`/` 分层），不是文件系统路径。

| # | 类别 | 关键子句 | 作用 |
| --- | --- | --- | --- |
| [1] | by kind | `GROUP BY kind`、`COUNT(*)`、`COUNT(DISTINCT file)`、`MAX(depth)` | 每种 kind 的节点数/文件数/最大深度；把 `GROUP BY` 前加 `WHERE kind='Function'` 即单 kind 过滤（`:14-19`） |
| [2] | by name | `WHERE name LIKE '%add%'`、`LIMIT 100` | 名字子串；`name='add'` 为精确匹配（`:21-26`） |
| [3] | by path | `WHERE path LIKE 'Module module/Class Demo%'` | 按节点路径前缀取整棵子树（`:28-33`） |
| [4] | per-file | `FROM tree_stats` | 每个导入文件的 `nodes/classes/functions/variables/parameters`（`:35-39`） |
| [5] | top-N | `WHERE kind IN ('Function','Constructor','Destructor') ORDER BY depth DESC LIMIT 20` | 最深的函数/构造/析构节点列表（`:41-47`；P83 的 Constructor/Destructor 已能入表） |

`[1]` 的 `WHERE` 过滤、`[2]` 的精确匹配、`[3]` 的其它前缀都只需替换模板里的样例字面量；
模板面向人工 `mysql` 执行与复制改写，不做参数绑定（见 §6）。

### 2.4 静态校验 `tree_query_sql_check.py`

新增 `ai/code-package/tools/tree_query_sql_check.py`，只读 SQL 文本、不执行 MySQL：

- 先去掉 `--` 行注释与 `/* */` 块注释（`:29-32`），再做断言，避免注释里的词误命中；
- 表/视图：必须含 `code_tree_node`、`tree_stats`（`:16-17`、`:46-48`）；
- 列：必须含 `path`、`kind`、`name`（`:18`、`:49-51`）；
- 语句：按 `;` 切分后**全部必须是 SELECT**，且 **≥5 条**（`:53-59`）；
- 结构：模板标题 `-- [n]` 必须与 SELECT 一一对应且从 1 连续（`:61-64`）；
  并含 `LIKE` / `GROUP BY` / `ORDER BY` / `LIMIT` 四类子句（`:22-25`、`:66-68`）；
- 只读性：出现 `CREATE/ALTER/DROP/TRUNCATE/INSERT/UPDATE/DELETE/REPLACE/GRANT/REVOKE`
  任一写/DDL 关键字即报错（`:19-21`、`:69-71`）；
- 成功输出 `tree_query_sql_check=ok selects=5`、退出 0；失败打印 `tree_query_error: ...`、退出 1
  （`:75-88`）。

## 3. 使用示例

以下命令在仓库根 `E:\github\iwant` 执行；`code_cli.exe`、`samples/`、`knowledge/` 位于
`ai\code-package\validation\` 下。

### 3.1 生成两份 `opt_run` SQL 快照（P82 工具）

```powershell
$here = 'ai\code-package\validation'
python ai\code-package\tools\opt_stats_import.py `
  --cli (Join-Path $here 'code_cli.exe') `
  --src (Join-Path $here 'samples\optimize.cpp') `
  --kdb (Join-Path $here 'knowledge\cpp.kdb') `
  --source optimize.cpp `
  --sql "$env:TEMP\opt_run_optimize.sql"
# → opt_stats_import=ok source=optimize.cpp folded=... rules=8 sql=...

# 第二个快照：带 P77 行范围（进程级环境变量，跑完清理）
$env:CODE_OPT_RANGE = '4:6'
python ai\code-package\tools\opt_stats_import.py `
  --cli (Join-Path $here 'code_cli.exe') `
  --src (Join-Path $here 'samples\opt_range.cpp') `
  --kdb (Join-Path $here 'knowledge\cpp.kdb') `
  --source opt_range.cpp `
  --sql "$env:TEMP\opt_run_range.sql"
Remove-Item Env:CODE_OPT_RANGE
# → opt_stats_import=ok source=opt_range.cpp folded=... rules=8 sql=...
```

### 3.2 汇总趋势

```powershell
python ai\code-package\tools\opt_trend.py `
  --sql "$env:TEMP\opt_run_optimize.sql,$env:TEMP\opt_run_range.sql"
```

输出形如（实测数字见 §5；P82 文档对同二样例的参考值见
[79-p82-opt-run.md:122-125](79-p82-opt-run.md) 与 [79-p82-opt-run.md:150-155](79-p82-opt-run.md)）：

```text
opt_trend_run source=optimize.cpp folded=<n> identities=<n> removed=<n> nodes=<before>..<after> range=0:0 skipped=0 errors=0
opt_trend_run source=opt_range.cpp folded=<n> identities=<n> removed=<n> nodes=<before>..<after> range=4:6 skipped=0 errors=0
opt_trend=ok runs=2 folded_total=<n> nodes_before_total=<n> nodes_after_total=<n> nodes_reduced=<n> errors_total=<n>
```

机器可读输出：

```powershell
python ai\code-package\tools\opt_trend.py --sql "$env:TEMP\opt_run_optimize.sql,$env:TEMP\opt_run_range.sql" --json
# → 单行 JSON：{"schema":"opt_trend/1","sql":[...],"runs":[...],"totals":{...}}
```

失败路径（smoke 的 `opt trend no data` 断言，`ai/code-package/validation/smoke.ps1:1082-1085`）：

```text
opt_trend_error: no opt_run INSERT rows in ...
```

### 3.3 tree JSON → SQL → 5 条模板

```powershell
# 1) 导出 tree JSON（P81 同一份 code_tree/1）
ai\code-package\validation\code_cli.exe tree `
  ai\code-package\validation\samples\tree_sample.cpp `
  ai\code-package\validation\knowledge\cpp.kdb cpp %TEMP%\tree_sample.json

# 2) JSON → code_tree_node 幂等 INSERT（P71 工具）
python ai\code-package\tools\tree_import.py `
  --json %TEMP%\tree_sample.json --file tree_sample.cpp --sql %TEMP%\tree_sample.sql

# 3) 有 MySQL 时：先导入行，再执行 5 条模板（只读，不改数据）
mysql -uroot -p code < %TEMP%\tree_sample.sql
mysql -uroot -p code < doc\code-database\code_v3_tree_query.sql

# 4) 无 MySQL 时：只跑静态门禁
python ai\code-package\tools\tree_query_sql_check.py
# → tree_query_sql_check=ok selects=5
```

模板 [4] 的返回列固定为 `file | nodes | classes | functions | variables | parameters`
（行数 = 已导入的 `file` 数，数值随导入样例变化）；模板 [1] 的列固定为
`kind | nodes | files | max_depth`。结果集按模板里的 `ORDER BY` / `LIMIT` 截断，直接改字面量即可换过滤条件。

## 4. 兼容性

| 范围 | 影响 |
| --- | --- |
| C++ / CLI | 无改动：`opt`、`tree`、`tree_find` 的输出与退出码不变 |
| SQL schema | `opt_run`（P82）与 `code_tree_node` / `tree_stats`（P71）DDL 不变；新增文件只读 |
| `tree_query.py`（P81） | 不变；P84 只补 SQL 通道，JSON 通道继续可用 |
| `smoke.ps1` | P83 基线 445 + 新增 3 项（`opt trend ok` / `tree query sql check ok` / `opt trend no data`，`smoke.ps1:1073-1086`）= 448 |
| `capability.json` | 24 → 25 项：新增 `opt-trend` supported（`capability_check.py` 应输出 `total=25 supported=24 partial=0 planned=1`） |

## 5. 验证（实测）

```powershell
powershell -File ai/code-package/validation/build.ps1
powershell -File ai/code-package/validation/build_gen.ps1
powershell -File ai/code-package/validation/smoke.ps1
python ai/code-package/tools/capability_check.py
python ai/code-package/tools/tree_query_sql_check.py
```

| 门禁/断言 | 期望 | 实测 |
| --- | --- | --- |
| `build.ps1` / `build_gen.ps1` | 0 error / 0 warning（本轮无 C++ 改动） | **0/0；build_gen 未涉及** |
| `tree_query_sql_check.py` | `tree_query_sql_check=ok selects=5`，退出 0 | **PASS（doc-worker10 自测：`tree_query_sql_check=ok selects=5`，exit 0）** |
| smoke `tree query sql check ok`（`smoke.ps1:1080-1081`） | 退出 0 | **PASS（selects=5）** |
| smoke `opt trend ok`（`smoke.ps1:1077-1079`） | 退出 0、`opt_trend=ok runs=2` 且含 `optimize.cpp`/`opt_range.cpp` | **PASS（runs=2；nodes_reduced=14）** |
| smoke `opt trend no data`（`smoke.ps1:1082-1085`） | 退出非 0、`opt_trend_error` | **PASS** |
| `smoke.ps1` 全量 | P83 445 + 新增 3 = 448，`fail=0` | **pass=448 fail=0** |
| `capability_check.py` | `capability=ok total=25 supported=24 partial=0 planned=1` | **PASS（doc-worker10 自测，见下）** |
| `json.load(capability.json)` | JSON 合法，items=25 | **PASS（doc-worker10 自测：`json=ok items=25`）** |

本次（doc-worker10）自测输出：

```text
tree_query_sql_check=ok selects=5
capability=ok total=25 supported=24 partial=0 planned=1
json=ok items=25
```

## 6. 限制（如实）

- **无 MySQL 实例**：`code_v3_tree_query.sql` 只做静态校验，未在真实 MySQL 8 上执行；`GROUP BY` /
  `LIMIT` / `LIKE` 的实际行为、`utf8mb4` 排序规则、`tree_stats` 视图 `SUM(...)` 的返回类型
  需实测确认（需实测确认）。P71 起同样限制。
- **SQL 只是模板**：没有参数绑定、没有 CLI 查询入口，换过滤条件要手工改字面量；`LIKE '%...%'`
  未对输入做转义（面向人工/可信输入，不接外部数据）。也不做“模板 ↔ `tree_query.py` 语义 ”的自动一致性校验。
- **趋势是“单次快照集合”，不是时间序列**：`opt_run.source` 唯一键在 P82 决定了重复导入覆盖旧行；
  `opt_trend.py` 只是把**多份不同 source/不同标签的 SQL 快照**按文件顺序并排汇总，
  不做按时间排序、不做同 source 多轮差分；`--json` 的 `sql`/`runs` 保留输入顺序，不代表运行先后。
- **解析格式固定**：`opt_trend.py` 依赖 `opt_stats_import.py` 写出的固定 13 列单行 VALUES
  （`opt_stats_import.py:168-181`）；手工改列序/多行 VALUES/其它表名会被判 `opt_trend_error`。
  `rule_set` 仍是整行字符串，趋势报告**不拆 8 条规则计数**（只汇总 `folded/identities/removed/
  nodes/range/errors`）。
- **tree 查询双通道未合一**：JSON 通道（`tree_query.py`，P81）与库内通道（本 SQL 模板）各自维护，
  `kind` 精确 / `name` 子串 / `path` 前缀的对应关系只写在注释里；`tree_import.py` 重复导入同一
  `file` 是 UPSERT（P71），模板查询结果反映**最近一次导入**的树。
- **`--json` 不进 smoke**：`opt_trend/1` 只是本工具的自定 schema，smoke 只断言文本模式；
  JSON 字段/转义未做门禁（需实测确认）。工具只在仓库样例 + 本机 Windows + Python 3 上验证，跨平台未回归。
- **不涉及 C++**：`opt --rules` CLI、Constructor/Destructor 行范围优化等仍是下一轮建议，本轮未实现；
  也没有在真实库上执行过 5 条模板（同上）。

## 7. 下一轮建议（P85）

1. **`opt --rules` CLI**：现在优化规则集在代码里固定（P61 只把规则定义入 `opt_rule` 表，
   [58-p61-opt-rules.md](58-p61-opt-rules.md)），`opt` 无参数选择规则；加 `--rules const_fold,if_const`
   （或环境变量）后，才能做“同文件、不同规则集”的对比，`opt_trend` 也才能按规则维度看趋势。
2. **Constructor/Destructor 行范围 opt**：P83 已让 parser/tree 产出构造函数与析构函数节点
   （[80-p83-class-members.md](80-p83-class-members.md)），`tree_find --kind Constructor` 已可命中；
   把类生命周期函数接入 `tree_opt.py` 的行范围流程（`--kind Constructor --span N`）并补样例，
   验证“类内成员局部优化”。
3. **tree + opt 联合报告**：把 `code_tree_node`/`tree_stats` 的文件级 classes/functions/variables
   与 `opt_run` 的 folded/nodes 汇总成一个报告（例如一份文件同时给出“树规模 + 优化收益”），
   可选把模板 [4] 的结果导出 JSON 供工具链消费。
4. 可选小项：`opt_run` 唯一键扩展为 `source + collected_at`（或加 `run_id`）以保留历史
   （P82 §6 第 2 项，[79-p82-opt-run.md:221-223](79-p82-opt-run.md)）；`opt_trend --json` 固定 schema
   并加 smoke；找真实 MySQL 对 5 条模板做一次冒烟执行。

## 8. 版本（占位）

- 新增文件：`ai/code-package/tools/opt_trend.py`（opttrend-worker）、
  `doc/code-database/code_v3_tree_query.sql`、`ai/code-package/tools/tree_query_sql_check.py`（doc-worker10）
- 文档：`doc/code-database/81-p84-opt-trend.md`（本文）
- capability：`ai/code-package/validation/capability.json` 新增 `opt-trend` supported 一条
  （Lead 复核：`opt_trend=ok runs=2 folded_total=2 nodes_reduced=14 errors_total=0`、`tree_query_sql_check=ok selects=5`、capability=25/24/1）
- smoke：P83 445 + 新增 3 项 → **实测 448/448 PASS**
- commit：`Add optimizer trend report and tree query SQL`
- tag：`code-package-p84`（占位）

## 9. 并行执行（子智能体）

| 角色 | 任务 | 范围 |
| --- | --- | --- |
| opttrend-worker | `opt_trend.py` 趋势报告工具 | `ai/code-package/tools/opt_trend.py` |
| doc-worker10 | tree 查询 SQL 模板 + checker + 本文档 + capability | `code_v3_tree_query.sql`、`tree_query_sql_check.py`、`81-p84-opt-trend.md`、`capability.json` |
| Lead | smoke 断言、构建、回归、capability 复核、commit/push | `smoke.ps1`、构建门禁、git |

两路写域不重叠（工具与 SQL/文档各自独立）；Lead 统一构建与回归。
