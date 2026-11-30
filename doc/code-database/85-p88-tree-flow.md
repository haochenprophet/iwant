# 85 P88：代码树全链路一体化 tree_flow.py + tree_opt --json

> 前置：P70 `tree` JSON/`code_tree_node` 入库（[67-p70-tree-find.md](67-p70-tree-find.md)）、
> P71 `path` 列/`tree_stats` 视图（[68-p71-tree-stats.md](68-p71-tree-stats.md)）、
> P81 离线查询 `tree_query.py`（[78-p81-tree-query.md](78-p81-tree-query.md)）、
> P78/P86 `tree_opt.py` 与 P87 `opt_flow.py`（[75-p78-tree-opt.md](75-p78-tree-opt.md)、
> [83-p86-opt-flow.md](83-p86-opt-flow.md)、[84-p87-opt-flow-e2e.md](84-p87-opt-flow-e2e.md)）。
> 来源：P87 §6 第 1 条“`code_tree_node` 入库→查询端到端 demo”
> （[84-p87-opt-flow-e2e.md:284-289](84-p87-opt-flow-e2e.md)）与第 2 条“`tree_opt` 输出 JSON”
> （[84-p87-opt-flow-e2e.md:290-292](84-p87-opt-flow-e2e.md)）。
> 本轮新增编排层脚本 `tree_flow.py`（一条命令串“树 → JSON → 查询 → 入库 SQL → 校验”），并给
> `tree_opt.py` 增加 `--json`；不改 C++/CLI/表结构/其他工具语义。实现：treeflow-worker、
> treeopt-worker3；文档与 capability：doc-worker14；smoke、构建、回归与提交由 Lead 集成（实测数字见 §4）。

## 1. 背景：树能力已齐备，但一条链路被拆成四段手工

### 1.1 P70/P71：tree JSON 导出、入库与统计

- `tree` 命令签名为 `tree <source_file> <knowledge.kdb> [language] [json_out]`
  （参数路由见 `src/code/code.cpp:716-721`，`Ccode::tree_cmd()` 见 `src/code/code.cpp:541-562`）。
  统计行 `tree_language=... tree_items=N ...` 由 `src/code/code_tree.cpp:1130-1134` 打印，
  JSON 导出成功打印 `tree_json=<path> bytes=N`（`src/code/code_tree.cpp:1230`）。
- JSON 顶层 `"schema":"code_tree/1"`，节点含 `index/kind/name/type/value/path/line/col/depth/parent/kids`，
  `path` 由 `path_of()` 沿 parent 链拼出（[67-p70-tree-find.md:28-32](67-p70-tree-find.md)）。
- `tree_import.py` 把 JSON 转成幂等 `INSERT INTO code_tree_node ... ON DUPLICATE KEY UPDATE`，
  只接受 `code_tree/1`（`ai/code-package/tools/tree_import.py:41-43`、`:59-69`），
  成功打印 `tree_import=ok file=... nodes=N sql=...`（`tree_import.py:69`）。
- P71 给 `code_tree_node` 加 `path` 列与 `tree_stats` 视图（每文件
  `nodes/classes/functions/variables/parameters`），并用 `tree_stats_check.py` 做静态校验
  （[68-p71-tree-stats.md:27-41](68-p71-tree-stats.md)、`tree_stats_check.py:96-105`）。

### 1.2 P81/P84：离线查询与查询 SQL 模板

- `tree_query.py` 消费**已导出的** `code_tree/1` JSON，按 kind/name/path 的 AND 组合筛选，输出
  `tree_query_match ...` + `tree_query=ok matches=M total=T`；无匹配 `tree_query=none` 退出 1
  （`tree_query.py:162-180`，[78-p81-tree-query.md:33-90](78-p81-tree-query.md)）。
- P84 用 `tree_query_sql_check.py` 校验 `doc/code-database/code_v3_tree_query.sql` 的 5 条**只读**
  查询模板（`tree_query_sql_check.py:75-88`，[81-p84-opt-trend.md](81-p84-opt-trend.md)）。

### 1.3 P88 要解决的问题

能力都在，但“把一棵树入库并查询”仍要四段手工命令：

```text
code_cli.exe tree src kdb cpp %TEMP%\t.json   # 1) 导出 JSON，从 tree_json= 里抠路径
python tree_query.py --json %TEMP%\t.json --kind Function --name add   # 2) 确认命中
python tree_import.py --json %TEMP%\t.json --file src --sql %TEMP%\t.sql  # 3) 生成入库 SQL
python tree_stats_check.py; python tree_query_sql_check.py              # 4) 静态校验
```

问题：JSON/SQL 路径两次人工传递、检查项容易漏跑、输出全是文本（脚本无法稳定判空）；
`tree_opt.py` 的 P78/P86 产物同样只有 stdout，按文本行解析的契约脆弱（P87 §6 第 2 条）。

目标：

1. `tree_flow.py` 一条命令完成上述 1–4 步，输出**一行机器可读摘要**；
2. `tree_opt.py --json` 提供固定 schema（`tree_opt/1`）的结构化结果，作为后续脚本消费的稳定契约；
3. smoke 新增 4 项断言（`tree flow ok` / `tree flow no match` / `tree opt json ok` /
   `tree opt json valid`，`smoke.ps1:1110-1119`）。

两件事相互独立：`tree_flow.py` 不调用 `tree_opt.py`；`tree_opt --json` 的消费者是后续脚本
（例如未来让 `opt_flow.py` 用 JSON 取代文本行解析，见 §6 第 4 条）。

## 2. 设计

### 2.1 tree_flow.py 参数

`argparse`；`--cli/--src/--kdb` 必填，缺参/非法值走 argparse 默认退出码 2：

| 参数 | 必填 | 作用 |
| --- | --- | --- |
| `--cli` | 是 | `code_cli` 可执行文件路径（Windows 为 `code_cli.exe`），Step1 与后续子进程共用 |
| `--src` | 是 | 源码文件；Step1 的 `tree` 扫描与 Step3 的 `--file` 标签都用它 |
| `--kdb` | 是 | 知识库 `.kdb`（`cpp.kdb`/`py.kdb` 等） |
| `--kind` | 否 | Step2 `tree_query.py --kind` 的节点 kind 精确过滤（如 `Function`） |
| `--name` | 否 | Step2 `tree_query.py --name` 的节点 name 子串过滤（如 `add`） |
| `--lang` | 否 | 传给 `tree` 的 language 参数（如 `cpp`）；未给时沿用 `tree` 自身的默认语言判定 |
| `--json-out` | 否 | Step1 导出的 `code_tree/1` JSON 路径，默认系统临时目录 `<basename>.tree.json` |
| `--sql` | 否 | Step3 生成的 `code_tree_node` 插入 SQL 路径，默认系统临时目录 `<basename>.tree_node.sql` |

### 2.2 四步流程

全部通过 `subprocess.run(..., capture_output=True, text=True, errors='replace', timeout=120)`
调同目录工具 + 真实 CLI，**不经 shell**（`shell=False`）；工具路径取脚本自身所在目录，
不依赖调用者的当前工作目录。

1. **Step1 `tree`（树 → JSON）**：`<cli> tree <src> <kdb> [lang] <json-out>`。
   解析 `tree_json=<path> bytes=N` 与 `tree_language=<lang> tree_items=I ...`，取 `I` 作为 `items`。
   `--lang` 未给时语言槽仍传空串（`args.lang or ""`，`tree_flow.py:211`）：该位置必须存在，
   因为 `json_out` 是 `tree` 的第 5 个位置参数；空串由 CLI 按文件名自动探测语言。
   CLI 失败或输出里没有 `tree_items`/`tree_json`、JSON 文件未创建 → `tree_flow_error: step=tree ...`，退出 1。
2. **Step2 `tree_query.py`（离线查询）**：`--json <json-out> [--kind K] [--name N]`。
   解析 `tree_query=ok matches=M total=T`；子进程退出 1（`tree_query=none`，零命中）→
   `step=tree_query`，流程终止（不会生成 SQL）。
3. **Step3 `tree_import.py`（JSON → 入库 SQL）**：`--json <json-out> --file <src> --sql <sql>`。
   解析 `tree_import=ok ... nodes=N`，`N` 即 `sql_rows`；`N` 必须等于 Step1 的 `items`，不等按
   `step=tree_import` 失败（`tree_flow.py:248-250`）；SQL 文件未创建同样失败。
4. **Step4 静态校验**：依次运行 `tree_stats_check.py` 与 `tree_query_sql_check.py`；
   任一非 0 → `step=tree_stats_check` / `step=tree_query_sql_check`。

要点：

- **Step2 兼作“命中校验”**：没命中就整条失败（smoke `tree flow no match` 即此路径）；只想导出并
  入库全部节点时**不要**给 `--kind/--name`（无过滤 = 查询全部节点，`matches=items`）。
- **路径由工具决定**：JSON/SQL 默认落系统临时目录，可用 `--json-out/--sql` 覆盖（相对路径按当前
  工作目录解析，最终 `resolve()` 成绝对路径，`tree_flow.py:158-161`）；输出**父目录不存在会自动
  递归创建**（`:164-174`），四步之间靠同一路径传递，不需要人工从输出里抠路径。
- **`items` 必须等于 `sql_rows`**：`tree_import.py` 对 JSON 的 nodes 全量逐行生成 SQL，脚本做硬
  校验，不等即失败（`tree_flow.py:248-250`）；成功行同时打印 `items=I` 与 `sql_rows=N` 便于核对。
- **`matches` 不参与入库**：它只是 Step2 的查询命中数（受 `--kind/--name` 过滤），Step3 仍然导入
  全部节点，所以 `matches ≤ items = sql_rows`。
- **超时与启动失败**：每个子进程 120s，超时记为 `exit=124`；子进程无法启动/工具缺失记为
  `exit=127`（`tree_flow.py:49-52`、`:104-130`）；输出按 UTF-8 + 替换字符解码。

### 2.3 输出格式与退出码

成功只追加**一行**机器可读摘要：

```text
tree_flow=ok items=I matches=M sql_rows=N sql=<path> json=<path>
```

smoke 契约是 `tree_flow=ok items=9 matches=1 sql_rows=9`（`smoke.ps1:1112`）。
`sql`/`json` 分别为 Step3 生成的 SQL 与 Step1 导出的 JSON 的绝对路径（默认在 `%TEMP%`）。

失败（统一前缀 `tree_flow_error`，带**失败步骤**、子进程退出码与摘要，便于定位断点）：

```text
tree_flow_error: step=<tree|tree_query|tree_import|tree_stats_check|tree_query_sql_check> exit=<子进程退出码>: <摘要>
```

摘要取失败子进程输出中**第一条含 `error:` 的行**（大小写不敏感，如 `tree_flow_error`/`tree_import_error`），
没有则取第一条非空行，截断到 300 字符（`tree_flow.py:88-94`、`:121-123`）。

| 退出码 | 含义 |
| --- | --- |
| `0` | 四步全部成功，已打印 `tree_flow=ok ...` |
| `1` | 任一步失败（tree 失败 / 零命中 / SQL 写失败 / 静态校验失败等）；已打印 `tree_flow_error` |
| `2` | 参数缺失或非法（argparse 默认行为） |

### 2.4 tree_opt --json schema

`tree_opt.py` 新增可选参数 `--json PATH`（`ai/code-package/tools/tree_opt.py:197-198`）。
成功时在原有文本输出之后写入**一行** UTF-8 JSON，并追加打印 `tree_opt_json=<path>`
（`tree_opt.py:163-177`、`:258-264`）。schema 固定为 `tree_opt/1`：

| 字段 | 类型 | 来源 |
| --- | --- | --- |
| `schema` | string | 常量 `"tree_opt/1"`（`tree_opt.py:60`） |
| `line` | `[A,B]` | `tree_find` 首个命中行 `A` 与 `A+span-1`（`tree_opt.py:215-223`） |
| `kind` | string | `--kind` 原值 |
| `name` | string | `--name` 原值，未给为 `""` |
| `rules` | string | `--rules` 规范化列表；未给为 `"all"`（`tree_opt.py:231-237`） |
| `folded` | int | `opt_stats folded=`；解析不到为 `0` |
| `nodes_before` | int | `opt_stats nodes_before=`；解析不到为 `0` |
| `nodes_after` | int | `opt_stats nodes_after=`；解析不到为 `0` |
| `range_first` | int | 同 `line[0]` |
| `range_last` | int | 同 `line[1]` |
| `file` | string | `--src` 原样字符串（不解析成绝对路径） |

要点：

- **不设 `--json` 时行为与 P86 完全一致**：文本行（`tree_match`/`tree_opt=ok`/`opt_*`）与退出码不变，
  JSON 只是**附加**产物；`tree_opt_json=` 行只在给了 `--json` 时出现。
- **失败不写文件**：no match / opt 失败在写文件之前就已 return（`tree_opt.py:217-220`、`:241-248`）；
  写文件是最后一步（`:258-264`）。写文件失败 → `tree_opt_error: can not encode json:<path>` 或
  `tree_opt_error: can not write json:<path>`，退出 1（`tree_opt.py:163-175`）。
- **字段永远合法**：计数字段用 `opt_stats` 行正则解析（`tree_opt.py:138-141`），解析不到保持 `0`，
  所以只要成功写出就一定是一行可 `json.load` 的对象（`ensure_ascii=False`，UTF-8）。
- `range_first/range_last` 与 `line` 相同：`tree_opt` 的范围就是 `A..A+span-1`，`span` 仍由人工给
  （P76 未记录节点结束位置，见 §5）。

### 2.5 内部结构（`ai/code-package/tools/tree_flow.py`，281 行）

| 位置 | 内容 | 作用 |
| --- | --- | --- |
| `tree_flow.py:49-66` | 120s 超时、`124`/`127` 退出码、300 字符摘要上限、五个步骤名、输出前缀、`TOOL_DIR`/`PYTHON`、解析正则 | 子进程与输出契约 |
| `:69-124` | `StepError`、`_fail()`、`_digest()`、`_child()`、`_check()` | 无 shell 调子进程；失败转成“步骤 + 退出码 + 摘要” |
| `:126-156` | `_tool()`、`_find_line()`、`_int_value()`、`_required_int()` | 同目录工具定位；契约行/计数解析（缺失即步骤失败） |
| `:158-175` | `_output_path()`、`_ensure_parent()` | 默认 TEMP 路径、相对路径 `resolve()`、输出父目录自动创建 |
| `:177-196` | `build_parser()` | §2.1 的参数表 |
| `:199-269` | `_pipeline()` | 四步主流程 + 成功单行摘要（`:267-268`） |
| `:208-220` | Step1：`tree` 扫描 + JSON 导出 | 语言槽空串自动探测、`tree_items`/`tree_json`/JSON 文件校验 |
| `:222-235` | Step2：`tree_query.py` | `--kind/--name` 可选 AND；`matches` 解析；零命中失败 |
| `:237-252` | Step3：`tree_import.py` | `nodes` 解析、`nodes == tree_items` 校验、SQL 文件存在校验 |
| `:254-265` | Step4：两个静态 checker | 依次校验 `tree_stats_check=ok`/`tree_query_sql_check=ok` 行 |
| `:272-277` | `main()` | 捕获 `StepError` → `tree_flow_error`，退出 1 |

## 3. 使用示例

以下命令在仓库根 `E:\github\iwant` 执行；`code_cli.exe`、`samples/`、`knowledge/` 位于
`ai\code-package\validation\` 下。四步与 smoke 用例一一对应（`smoke.ps1:1110-1119`）。

### 3.1 命中（smoke `tree flow ok`）

```powershell
$here = 'ai\code-package\validation'
python ai\code-package\tools\tree_flow.py `
  --cli (Join-Path $here 'code_cli.exe') `
  --src (Join-Path $here 'samples\tree_sample.cpp') `
  --kdb (Join-Path $here 'knowledge\cpp.kdb') `
  --kind Function --name add
```

`tree_sample.cpp` 共 10 行、9 个节点（Module / Comment / Class Demo / Variable count / Function add /
Parameter a / Parameter b / Variable sum / Variable main_value）；`Function add` 为 `index=4`、`line=5`。
期望：Step1 `tree_items=9`；Step2 命中 1 条（`matches=1`）；Step3 生成 9 行 SQL（`sql_rows=9`）；
Step4 两项校验通过。本机实测（doc-worker14，P87 构建的 `code_cli.exe`）：

```text
tree_flow=ok items=9 matches=1 sql_rows=9 sql=C:\Users\PC\AppData\Local\Temp\tree_sample.cpp.tree_node.sql json=C:\Users\PC\AppData\Local\Temp\tree_sample.cpp.tree.json
```

（路径随 `%TEMP%` 变化；`items=9 matches=1 sql_rows=9` 与 smoke 断言一致。）

Lead 复核：PASS（tree_flow=ok items=9 matches=1 sql_rows=9）

### 3.2 无匹配（smoke `tree flow no match`）

```powershell
python ai\code-package\tools\tree_flow.py `
  --cli (Join-Path $here 'code_cli.exe') `
  --src (Join-Path $here 'samples\tree_sample.cpp') `
  --kdb (Join-Path $here 'knowledge\cpp.kdb') `
  --name zzz
```

期望：Step1 仍正常导出 JSON（`tree_items=9`），Step2 `tree_query` 零命中（`tree_query=none`）退出 1，
流程在 Step3 之前终止，不生成 SQL；本机实测（doc-worker14）：

```text
tree_flow_error: step=tree_query exit=1: tree_query=none kind= name=zzz path=
```

`exit=1` 来自 `tree_query` 子进程的退出码（零命中），摘要取其第一条非空行（该行不含 `error:`）。

Lead 复核：PASS（tree_flow_error: step=tree_query exit=1）

### 3.3 tree_opt --json 校验（smoke `tree opt json ok` / `tree opt json valid`）

```powershell
$j = Join-Path $env:TEMP 'tree_opt_p88.json'
python ai\code-package\tools\tree_opt.py `
  --cli (Join-Path $here 'code_cli.exe') `
  --src (Join-Path $here 'samples\opt_range.cpp') `
  --kdb (Join-Path $here 'knowledge\cpp.kdb') `
  --kind Function --name inside --span 3 --json $j
python -c "import json,sys; d=json.load(open(sys.argv[1],encoding='utf-8')); assert d['schema']=='tree_opt/1'; assert d['line']==[4,6]; assert d['folded']==1; assert d['kind']=='Function' and d['name']=='inside'"
```

期望：退出 0，文本正常打印 `tree_opt=ok line=4..6 ...`，末尾追加 `tree_opt_json=<path>`；JSON 内容如下
（本机实测，doc-worker14，P87 构建的 `code_cli.exe`）：

```json
{"schema":"tree_opt/1","line":[4,6],"kind":"Function","name":"inside","rules":"all","folded":1,"nodes_before":13,"nodes_after":11,"range_first":4,"range_last":6,"file":"ai\\code-package\\validation\\samples\\opt_range.cpp"}
```

无命中时 `--json` 仍退出 1 且**不写文件**（本机实测：输出 `tree_opt_error: no match kind=Function name=zzz`，
目标 JSON 不存在）。

### 3.4 指定 JSON/SQL 输出路径（可选）

```powershell
python ai\code-package\tools\tree_flow.py `
  --cli (Join-Path $here 'code_cli.exe') `
  --src (Join-Path $here 'samples\tree_sample.cpp') `
  --kdb (Join-Path $here 'knowledge\cpp.kdb') `
  --json-out "$env:TEMP\tree\a.json" `
  --sql "$env:TEMP\tree\b.sql"
# 输出父目录不存在会自动递归创建；未给 --kind/--name 时 matches=items=9
```

本机实测（doc-worker14，目标目录事先不存在）：目录被自动创建，输出

```text
tree_flow=ok items=9 matches=9 sql_rows=9 sql=C:\...\Temp\tree\b.sql json=C:\...\Temp\tree\a.json
```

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
| `smoke.ps1` 全量 | P87 458 + 新增 4 项 = 462，`fail=0` | **pass=462 fail=0** |
| smoke `tree flow ok`（`smoke.ps1:1111-1112`） | 退出 0，输出含 `tree_flow=ok items=9 matches=1 sql_rows=9` | **PASS** |
| smoke `tree flow no match`（`:1113-1114`） | 退出非 0，输出含 `tree_flow_error` | **PASS** |
| smoke `tree opt json ok`（`:1116-1117`） | 退出 0，`--json` 文件已创建 | **PASS** |
| smoke `tree opt json valid`（`:1118-1119`） | `json.load` 断言 `schema/line/folded/kind/name` 全通过 | **PASS** |
| `capability_check.py` | `capability=ok total=27 supported=26 partial=0 planned=1` | 实测（doc-worker14 自测）：`capability=ok total=27 supported=26 partial=0 planned=1` |
| `json.load(capability.json)` | JSON 合法、items=27 | 实测（doc-worker14 自测）：`json=ok items=27` |

本次（doc-worker14）capability 自测输出：

```text
json=ok items=27
capability=ok total=27 supported=26 partial=0 planned=1
```

> 说明：`tree_flow.py` 是编排层、`tree_opt --json` 是输出层改动，都不扩展语言/优化能力，因此
> capability 只新增 `tree-flow` 一条 supported（`sample=samples/tree_sample.cpp`、
> `smoke="tree flow ok"`，放在 `opt-flow` 之后），其余条目不变。

## 5. 限制（如实）

- **单文件**：`--src` 是单个源文件，没有 `--dir`/多文件/批量模式；多文件要循环调用，每换一个
  文件重跑一条命令（树的扫描与导入都是单文件维度）。
- **JSON/SQL 落临时目录**：默认写系统 `%TEMP%`，同名文件覆盖；不同目录下的同名源文件会互撞；
  工具不清理旧文件、不做归档，需要留存时用 `--json-out/--sql` 指定路径自行管理。
- **无 MySQL 执行**：Step3 只生成离线幂等 `INSERT ... ON DUPLICATE KEY UPDATE` 文本，Step4 只做
  静态校验；不连数据库、不建表、不执行 UPSERT，也不验证 MySQL 8 上的实际行为（与 P70/P71/P82
  同样的离线限制）。
- **Step4 校验的是“数据层契约”而非本次 SQL 内容**：`tree_stats_check.py` 读
  `code_v3_code_tree.sql` 与 `tree_import.py`（path 列、`tree_stats` 视图、写入列），
  `tree_query_sql_check.py` 读 `code_v3_tree_query.sql`（5 条只读模板、无 DDL/DML）；它们**不逐行
  校验本轮生成的 INSERT 值**，本次 SQL 的行数只由摘要里的 `sql_rows` 汇总核对。
- **Step2 零命中即失败**：`--kind/--name` 过滤不到节点时整条流程终止（不生成 SQL）；只导出 JSON
  而想跳过查询时不要给过滤条件。`--name` 是大小写敏感子串（P71 语义）、`--kind` 是精确匹配。
- **文本契约脆弱**：四步都靠解析子工具 stdout 的关键行（`tree_json=`/`tree_items=`/
  `tree_query=ok`/`tree_import=ok`/两项检查的 `=ok`）；任一子工具输出格式变化需要同步
  `tree_flow.py`。失败摘要取首条含 `error:` 的行、否则首条非空行，最多 300 字符。
- **`items == sql_rows` 是硬校验**：Step3 的 `tree_import ... nodes=N` 必须复现 Step1 的
  `tree_items`，不等即失败；若 `tree_import.py` 将来做去重/过滤（不再逐节点一行），此校验需要同步。
- **依赖同目录工具与 Python**：`tree_flow.py` 按脚本同目录调用 `tree_query.py`/`tree_import.py`/
  `tree_stats_check.py`/`tree_query_sql_check.py`，子进程用 `sys.executable` 启动；单独拷贝
  `tree_flow.py`、改变目录布局或工具缺失都会失败（工具缺失记 `exit=127`）。每步子进程超时 120s
  （超时记 `exit=124`）。
- **`--lang` 空串约定**：未给 `--lang` 时脚本仍向 CLI 传一个空的语言槽，由 `tree` 按文件名自动探测；
  这是“第 5 个位置参数是 json_out”的调用约定，`tree` 的参数顺序变化时脚本需同步。
- **树 JSON 是导出时刻的快照**：源码/JSON 不同步时查询与 SQL 都是旧的；实现上每次运行都会重新
  `tree` 导出（默认路径同名覆盖），但不做源码与 JSON 的一致性校验。
- **`--span` 仍需人工给（tree_opt）**：P76 只记录节点起始 `(line, col)`，没有结束位置，函数体长度
  无法自动推导；`span` 过小漏优化、过大纳入后续代码（P78 限制延续，P88 未改）。
- **`tree_opt --json` 的附加约束**：不带 `--json` 没有结构化结果；失败“不写文件”也**不删除**目标
  路径上已存在的旧文件（旧结果可能被误读为本次结果）；`file` 为 `--src` 原样字符串；`rules` 未给
  时为 `all`（不展开成规则名列表）。
- **仅本机 Windows + Python 3 验证**，跨平台未回归（脚本无平台分支，POSIX 理论一致）。

## 6. 下一轮建议（P89）

1. **`opt_flow` 批量/目录模式**：支持 `--src` 多值或 `--dir` 递归，按节点批量生成多份 `opt_run` SQL，
   再一次性交给 `opt_trend.py`（`runs=N`）（P87 §6 第 3 条建议的延续）。
2. **`tree_flow` → `tree_profile_link` 联动**：P72 的 `tree_profile_link.py` 已能把 tree JSON 统计写入
   `package_profile` 的 `tree_files/tree_classes/tree_functions/tree_variables`；可作为 tree_flow 的
   可选第 5 步（如 `--profile <pkg>`），形成“树 → 入库 → 包画像”闭环。
3. **help 数据补 `opt-flow`/`tree-flow`**：`ai/code-package/validation/knowledge/help_text.kdb` 与
   `code_v3_help_text.sql` 目前只有 8 个 topic（general/tree/tree_find/opt/scan/gen/verify/debug，
   [72-p75-help-json.md](72-p75-help-json.md)）；P78–P88 新增的 `tree_opt`/`opt_flow`/`tree_query`/
   `tree_import`/`tree_flow` 没有 help 条目，需要补数据行与 `intel_help`/`--help` 入口。
4. **可选小项**：`tree_flow --json`（固定 schema 的编排结果）；`tree_flow` 批量（多 src → 多 SQL）；
   把 `opt_flow.py` 的文本行解析改为消费 `tree_opt --json`（替代脆弱文本契约）；有 MySQL 时把
   Step3 的 SQL 真正执行一次做冒烟。

## 7. 版本（占位）

- 新增文件：`ai/code-package/tools/tree_flow.py`（treeflow-worker，四步编排，281 行）
- 修改：`ai/code-package/tools/tree_opt.py`（新增 `--json`，treeopt-worker3；现 269 行）
- 文档：`doc/code-database/85-p88-tree-flow.md`（本文，doc-worker14）
- capability：`ai/code-package/validation/capability.json` 新增 `tree-flow` supported 一条（`opt-flow`
  之后；实测 `capability=ok total=27 supported=26 partial=0 planned=1`、`json=ok items=27`）
- smoke：P87 458 + 新增 4 项 = **实测 462/462 PASS**
- build：**build.ps1 0/0；build_gen 未涉及**
- commit：`Add tree flow and tree opt JSON output`
- tag：`code-package-p88`

## 8. 并行执行（子智能体）

| 角色 | 任务 | 范围 |
| --- | --- | --- |
| treeflow-worker | `tree_flow.py` 四步编排（tree → query → import SQL → check） | `ai/code-package/tools/tree_flow.py`（新增） |
| treeopt-worker3 | `tree_opt.py --json`（`tree_opt/1` schema、`tree_opt_json=` 行、失败不写文件） | `ai/code-package/tools/tree_opt.py` |
| doc-worker14 | 本文档 + capability `tree-flow` | `doc/code-database/85-p88-tree-flow.md`、`capability.json` |
| Lead | smoke 4 项断言、构建、回归、capability 复核、commit/push | `smoke.ps1`、构建门禁、git |

两路代码写域不重叠（`tree_flow.py` 新增 vs `tree_opt.py` 修改）；文档只读代码；Lead 统一构建与回归。
