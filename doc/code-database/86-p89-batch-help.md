# 86 P89：opt_flow 批量模式 + help 主题 opt-flow/tree-flow

> 前置：P87 `opt_flow.py` 单文件全链路（[84-p87-opt-flow-e2e.md](84-p87-opt-flow-e2e.md)）、
> P88 `tree_flow.py` 与 `tree_opt --json`（[85-p88-tree-flow.md](85-p88-tree-flow.md)）、
> P74/P75 数据驱动 help（[71-p74-help-text.md](71-p74-help-text.md)、[72-p75-help-json.md](72-p75-help-json.md)）。
> 来源：P88 §6 第 1 条“`opt_flow` 批量/目录模式”
> （[85-p88-tree-flow.md:347-348](85-p88-tree-flow.md)）与第 3 条“help 数据补 `opt-flow`/`tree-flow`”
> （[85-p88-tree-flow.md:352-355](85-p88-tree-flow.md)）。
> 本轮给编排层 `opt_flow.py` 增加 `--batch-dir/--glob/--continue-on-error` 批量模式，并给 help
> 数据与 CLI 主题白名单补 `opt-flow`/`tree-flow` 两个条目；不改优化器/parser/gen/动作表/表结构。
> 实现：flow-worker2（`ai/code-package/tools/opt_flow.py`）、help-cpp2（`src/code/code.cpp`、
> `knowledge/help_text.kdb`、`code_v3_help_text.sql`、`help_text_check.py`）；
> 文档与 capability：doc-worker15；smoke、构建、回归与提交由 Lead 集成（实测数字见 §4）。
> 行号为 P89 改动后基线（`opt_flow.py` 405 行、`src/code/code.cpp` 949 行）。

## 1. 背景：单文件链路与 8 主题 help 都赶不上新工具

### 1.1 P87 opt_flow 只支持“单文件 + 单节点”

- P87 把 `tree_opt` → `opt_stats_import` → `opt_trend` 三步固化成一条命令，成功只打印一行
  `opt_flow=ok line=A..B folded=F nodes=M..N rules=<列表|all> sql=<path> trend_runs=N`
  （[84-p87-opt-flow-e2e.md:104-115](84-p87-opt-flow-e2e.md)）。
- 但它的入参是**单个源文件 + 单个节点**：`--src` 是文件、`--kind/--name` 选 tree 节点，
  `tree_opt` 只取首个命中（[84-p87-opt-flow-e2e.md:259-263](84-p87-opt-flow-e2e.md)）。
  多文件/多函数要人工循环调用，每个目标重跑一条命令——这正是 P87/P88 反复列出的限制与下一轮项
  （[84-p87-opt-flow-e2e.md:293-295](84-p87-opt-flow-e2e.md)、
  [85-p88-tree-flow.md:345-348](85-p88-tree-flow.md)）。

### 1.2 P88 tree_flow 同样是单文件

- P88 新增的 `tree_flow.py` 把“树 → JSON → 查询 → 入库 SQL → 校验”压成一条命令，但 `--src`
  仍是单个源文件，没有 `--dir`/批量（[85-p88-tree-flow.md:312-314](85-p88-tree-flow.md)）。
- P88 §6 第 1 条把“`opt_flow` 批量/目录模式”列为 P89 第一建议：支持多文件循环，按文件批量生成
  `opt_run` SQL，再一次性汇总趋势（[85-p88-tree-flow.md:347-348](85-p88-tree-flow.md)）。

### 1.3 P74 help 只有 8 个主题，P78–P88 的工具没有条目

- P74 建立数据驱动 help：`help_text.kdb` + `code_v3_help_text.sql` 各 8 条种子，topic 为
  `general|tree|tree_find|opt|scan|gen|verify|debug`（[71-p74-help-text.md:6-12](71-p74-help-text.md)）；
  P75 又加了 `help --json`/`help all`（[72-p75-help-json.md:6-13](72-p75-help-json.md)）。
- 主题识别仍是**代码内白名单**：`code_is_data_help_topic()` 只认
  `general/opt/scan/gen/verify/debug`（P89 前 `src/code/code.cpp:254-258`），`tree/tree_find` 走
  `tree_help()`；`help()` 先判白名单再查数据文件（`code.cpp:902-911`）。
  因此 P78–P88 新增的 `tree_opt`/`opt_flow`/`tree_query`/`tree_import`/`tree_flow` 即使补了数据行，
  只要白名单没有该 topic，`help opt-flow` 仍是 `Error:unknown help topic` 退出 1。
- P88 §6 第 3 条已把“help 数据补 `opt-flow`/`tree-flow`”列为 P89 建议
  （[85-p88-tree-flow.md:352-355](85-p88-tree-flow.md)）。

### 1.4 目标

1. `opt_flow.py` 增加目录批量模式：`--batch-dir DIR`（与 `--src` 二选一）、`--glob PATTERN`
   （默认 `*.cpp`）、`--continue-on-error`；每个文件输出一行结果，末尾一行批量汇总；
   单文件模式行为与 P87 完全一致。
2. help 数据（kdb + SQL 种子）新增 `opt-flow`/`tree-flow` 两条（priority 80/81），C++ 主题白名单
   同步接受两个 topic；`help opt-flow`/`help tree-flow` 退出 0，`help --json`/`help all` 变为
   10 个 topic；`help_text_check.py` 期望 topic 数同步为 10。
3. smoke 新增 4 项断言（`opt flow batch`/`opt flow batch empty`/`help opt-flow`/`help tree-flow`，
   `smoke.ps1:1121-1136`），既有 462 项零回归。

## 2. 设计

### 2.1 opt_flow.py 的批量参数

`argparse`；单文件模式沿用 P87 的 `--cli/--src/--kdb/--kind` 必填契约，批量模式用
`--batch-dir` 取代 `--src`（二者在同一个 `required=True` 互斥组里）：

| 参数 | 必填 | 作用 |
| --- | --- | --- |
| `--cli` | 是 | `code_cli` 可执行文件路径（Windows 为 `code_cli.exe`），每个文件的三步子进程共用 |
| `--src` | 单文件模式必填 | 源码文件；与 `--batch-dir` 二选一 |
| `--kdb` | 是 | 知识库 `.kdb`（`cpp.kdb`/`py.kdb` 等） |
| `--kind` | 单文件模式必填 | 节点 kind，如 `Function`/`Constructor`；批量模式可省略（见下） |
| `--name` | 否 | 节点名（`tree_find`：exact 优先，未命中回退 contains）；批量模式下套用到每个文件 |
| `--span` | 否 | 从命中行起的行数，默认 `1`，须为 ≥1 的整数 |
| `--rules` | 否 | 逗号分隔规则名，同时作用于两步 `opt`（`CODE_OPT_RULES`） |
| `--sql-dir` | 否 | 生成的 `opt_run` SQL 目录，默认系统临时目录（`%TEMP%`）；批量时每个文件一份 |
| `--batch-dir DIR` | 批量模式必填 | 批量目录；对其中匹配 `--glob` 的文件按文件名排序后逐个跑单文件流程 |
| `--glob PATTERN` | 否 | 批量文件名通配，默认 `*.cpp`；直接交给 `Path.glob` |
| `--continue-on-error` | 否 | 批量时单个文件失败后继续跑下一个；默认首个失败即停止 |

要点：

- **互斥与校验**：`--src`/`--batch-dir` 同一互斥组且必选其一，同给或都不给 → argparse 报错退出 2
  （`opt_flow.py:202-207`）；`--kind` 只在单文件模式必填，`main()` 里 `if args.src and not
  args.kind: parser.error(...)`（`opt_flow.py:394-395`），同样退出 2。
- **批量自动选 kind**：批量模式未给 `--kind` 时，对每个文件依次用
  `tree_find <src> <kdb> <kind>` 探测 `BATCH_KINDS = Function,Constructor,Destructor,Class,
  Struct,Interface,Variable`（`opt_flow.py:79-81`），取**第一个有命中的 kind**，再以该 kind +
  空 name 跑三步（`opt_flow.py:318-325`、`:358-369`）。都无命中 → 该文件
  `fail: no match kind=auto tried=...`。给 `--kind` 时整个目录用同一 kind（`--name` 也一并套用）。
- **默认值不变**：`--span` 默认 1、`--rules` 默认全部规则、`--sql-dir` 默认 `%TEMP%`，与 P87 一致；
  批量模式把同一组 `--rules`/`--sql-dir` 套用到每个文件。
- **单文件模式零变化**：参数、三步流程、输出行 `opt_flow=ok ...` 与退出码均与 P87 相同
  （P87 的 3 项 smoke 断言保持，本机回归实测见 §3.3）。

### 2.2 批量流程

`_run_batch()`（`opt_flow.py:338-388`）把单文件 `_run_pipeline()`（`:231-307`）按文件循环调用：

1. **目录与文件枚举**：`batch_dir` 必须是目录，否则
   `opt_flow_error: batch dir not found: <dir>` 退出 1（`:340-344`）；
   `sorted((path for path in directory.glob(glob) if path.is_file()), key=lambda path: path.name)`
   ——只取普通文件、按**文件名**排序，保证输出顺序稳定（`:345-349`）；无匹配 →
   `opt_flow_error: no files matched <glob> in <dir>` 退出 1（`:350-351`）。
2. **每个文件定目标节点**：显式 `--kind` 直接用它；未给则 `_auto_kind()` 先探测（`:318-325`）。
   `--span`/`--name` 与单文件模式同义。
3. **三步流水**：与单文件完全同一个 `_run_pipeline()`——Step1 `tree_opt.py`（首命中行 → 范围
   `A..B`、`folded`、`nodes_before/after`）、Step2 `opt_stats_import.py`（同范围再跑一次 `opt`，
   生成 `<sql-dir>/<basename>.opt_run.sql`，并校验两次 `folded` 相等）、Step3 `opt_trend.py`
   （解析 `opt_trend=ok runs=N`）；子进程仍是 `capture_output=True`、无 shell、120s 超时
   （P87 契约，`:131-160`）。
4. **逐文件结果行**：成功
   `opt_flow_batch_file=<name> ok folded=F line=A..B kind=<kind>`（`:379-380`）；
   失败 `opt_flow_batch_file=<name> fail: <摘要>`（`:370-372`）。摘要取首条含 `error:` 的行，
   否则首条非空行，截 300 字符（与 P87 `_digest()` 相同，`:122-128`）。
5. **批量汇总行**：`opt_flow_batch=ok files=N ok=K fail=F folded_total=X nodes_reduced_total=Y`
   （`:386-387`），其中 `folded_total = Σ folded`、
   `nodes_reduced_total = Σ(nodes_before - nodes_after)`（`:376-378`）。

失败语义（`opt_flow.py:368-388`）：

- **默认（不给 `--continue-on-error`）**：首个文件失败先打印 `opt_flow_batch_file=... fail: ...`，
  紧接着 `opt_flow_error: step=<tree_opt|opt_stats_import|opt_trend> exit=<子进程退出码>: <摘要>`，
  退出 1，后续文件不再跑（`:373-374`）。批量目录不存在/无匹配文件也走 `opt_flow_error`。
- **`--continue-on-error`**：失败文件只打印 fail 行，继续下一个；末尾仍打印汇总行。
  只要 `ok > 0` 就退出 0（`fail` 可为正，CI 需解析 `fail=`）；**全部失败**（`ok=0`）→ 先打印
  `opt_flow_batch=fail files=N ok=0 fail=F folded_total=0 nodes_reduced_total=0`，再打印
  `opt_flow_error: all files failed files=N`，退出 1（`:382-385`）。

### 2.3 批量输出与退出码

成功时按“结果行 × N + 汇总行 1 行”输出（示例为实测，见 §3.1）：

```text
opt_flow_batch_file=opt_range.cpp ok folded=0 line=4..4 kind=Function
opt_flow_batch_file=optimize.cpp ok folded=1 line=2..2 kind=Variable
opt_flow_batch=ok files=2 ok=2 fail=0 folded_total=1 nodes_reduced_total=2
```

smoke 契约是汇总行 `opt_flow_batch=ok files=2 ok=2 fail=0`（`smoke.ps1:1126`）；
空目录契约是输出含 `no files matched` 且退出非 0（`:1129-1130`）。

| 退出码 | 含义 |
| --- | --- |
| `0` | 批量全部成功；或 `--continue-on-error` 下 `ok>0`（`fail` 可为正，末行仍是 `opt_flow_batch=ok`） |
| `1` | 目录不存在 / 无匹配文件 / 全部失败 / 默认模式下某个文件失败；已打印 `opt_flow_error` |
| `2` | 参数缺失或非法（`--src` 与 `--batch-dir` 同给或都不给、单文件模式缺 `--kind`、`--span` 非 ≥1 整数等 argparse 行为） |

### 2.4 help 数据与主题白名单

**数据种子**（kdb 与 SQL 各新增 2 行，priority 80/81，body 完全一致）：

```text
help opt-flow 80 opt-flow: opt_flow.py --cli <cli> --src <src> --kdb <kdb> --kind <kind> [--name] [--span]
help tree-flow 81 tree-flow: tree_flow.py --cli <cli> --src <src> --kdb <kdb> [--kind] [--name]
```

- `ai/code-package/validation/knowledge/help_text.kdb`：追加这两行（现 10 条，文件头 topic 注释
  同步为 10 个，`help_text.kdb:12-13`）。
- `doc/code-database/code_v3_help_text.sql`：`INSERT ... VALUES` 追加两条幂等种子
  （`command` 分别为 `opt-flow`/`tree-flow`，`enabled=1`，`code_v3_help_text.sql:29-30`）；
  文件头“same 8 rows”注释同步为 10。
- `ai/code-package/tools/help_text_check.py`：`TOPICS` 元组增加两个 topic（`:17-18`），期望数
  从 8 变 10，成功输出 `help_text_check=ok topics=10 ...`；kdb 与 SQL 的 topic 集合/body/priority
  仍严格比对，新增条目的 body 必须两边逐字一致。

**CLI 主题识别**：

- `code_is_data_help_topic()`（`src/code/code.cpp:255-259`）的白名单增加 `"opt-flow"`、`"tree-flow"`，
  使 `help opt-flow`/`help tree-flow` 走 `intel_help()` 数据路径而不是 “unknown topic”；
  help 词分支（`help` 词出现在命令参数中）仍按 `argv[1]` 直接查数据，不受白名单影响
  （`code.cpp:747-763`）。
- `help --json`/`help all` 由数据文件动态枚举，改数据即从 8 个 topic 变为 10 个
  （`code.cpp:882-901`、`:819-854`）。
- 未知 topic 仍退出 1（`help zzz` 行为不变，`code.cpp:913-918`）。
- 注意：白名单与数据是**两处**，只加 kdb/SQL 条目而不改 C++ 白名单，`help opt-flow` 仍失败——
  这是本轮限制之一（§5）。

### 2.5 内部结构

| 位置 | 内容 | 作用 |
| --- | --- | --- |
| `ai/code-package/tools/opt_flow.py:79-81` | `TREE_MATCH_RE` + `BATCH_KINDS` | 批量自动探测 kind 的候选顺序 |
| `:94-104` | `FlowResult` | 单文件三步结果（批量汇总复用） |
| `:202-228` | `--src/--batch-dir` 互斥组、`--kind` 可空、`--glob`、`--continue-on-error` | 批量参数 |
| `:231-307` | `_run_pipeline()` | P87 三步流水（批量逐文件复用） |
| `:318-325` | `_auto_kind()` | 依次 `tree_find` 探测首个命中 kind |
| `:338-388` | `_run_batch()` | 枚举/排序、逐文件跑、失败与汇总、退出码 |
| `:391-401` | `main()` | `--src` 时补 `--kind` 必填校验；分派单文件/批量 |
| `src/code/code.cpp:255-259` | `code_is_data_help_topic()` 白名单 | 接受 `opt-flow`/`tree-flow` 两个新 topic |
| `ai/code-package/validation/knowledge/help_text.kdb:12-13` | 末尾 +2 行 | priority 80/81 数据种子 |
| `doc/code-database/code_v3_help_text.sql:29-30` | 种子 INSERT +2 行 | 与 kdb 保持逐字一致 |
| `ai/code-package/tools/help_text_check.py:17-18` | `TOPICS` +2 | 期望 10 个 topic，输出 `topics=10` |
| `ai/code-package/validation/smoke.ps1:1121-1136` | 新增 4 项断言 | 批量 2 文件成功 / 空目录失败 / 两个 help topic |

## 3. 使用示例

以下命令在仓库根 `E:\github\iwant` 执行；`code_cli.exe`、`samples/`、`knowledge/` 位于
`ai\code-package\validation\` 下。§3.1–§3.3 已由 doc-worker15 用 P88 构建的 `code_cli.exe`
（P89 未改 opt/tree 路径）在本机实测；§3.4 需要 P89 重建的 `code_cli.exe`（help 白名单改动），
留待 Lead 复核。

### 3.1 批量 2 文件（smoke `opt flow batch`）

```powershell
$here = 'ai\code-package\validation'
$dir = Join-Path $env:TEMP 'p89_opt_batch'
New-Item -ItemType Directory -Path $dir -Force | Out-Null
Copy-Item (Join-Path $here 'samples\optimize.cpp') $dir
Copy-Item (Join-Path $here 'samples\opt_range.cpp') $dir

python ai\code-package\tools\opt_flow.py `
  --cli (Join-Path $here 'code_cli.exe') `
  --kdb (Join-Path $here 'knowledge\cpp.kdb') `
  --batch-dir $dir
```

期望：退出 0；先打印两个 `opt_flow_batch_file=... ok ...` 结果行（按文件名排序：
`opt_range.cpp` 在前、`optimize.cpp` 在后），再打印汇总行；smoke 只断言
`opt_flow_batch=ok files=2 ok=2 fail=0`（`smoke.ps1:1126`）。本机实测（doc-worker15）：

```text
opt_flow_batch_file=opt_range.cpp ok folded=0 line=4..4 kind=Function
opt_flow_batch_file=optimize.cpp ok folded=1 line=2..2 kind=Variable
opt_flow_batch=ok files=2 ok=2 fail=0 folded_total=1 nodes_reduced_total=2
```

注意：未给 `--kind` 时自动探测取“首个命中 kind + 首个命中行”，所以 `opt_range.cpp` 选到
`Function inside` 第 4 行、默认 `--span 1` 只覆盖一行 → `folded=0`；`optimize.cpp` 没有
Function 节点，选到第 2 行 `Variable y` → `folded=1`。想要真实收益需要显式给 `--kind/--name/--span`
（§5 限制）。

### 3.2 空目录（smoke `opt flow batch empty`）

```powershell
$empty = Join-Path $env:TEMP 'p89_opt_empty'
New-Item -ItemType Directory -Path $empty -Force | Out-Null
python ai\code-package\tools\opt_flow.py `
  --cli (Join-Path $here 'code_cli.exe') `
  --kdb (Join-Path $here 'knowledge\cpp.kdb') `
  --batch-dir $empty
```

期望：退出 1，输出一行 `opt_flow_error: no files matched *.cpp in <empty>`
（smoke 只断言 `no files matched`，`smoke.ps1:1130`）。本机实测（doc-worker15）：

```text
opt_flow_error: no files matched *.cpp in C:\Users\PC\AppData\Local\Temp\p89_doc_empty_269c78
```

### 3.3 失败处理、glob 与单文件回归

```powershell
# 默认：首个失败即停（混合目录里给统一 --kind，optimize.cpp 没有 Function 节点）
python ai\code-package\tools\opt_flow.py ... --batch-dir $dir --kind Function
# → opt_range.cpp ok；optimize.cpp fail: tree_opt_error: no match kind=Function name=
# → opt_flow_error: step=tree_opt exit=1: ...；退出 1

# 继续跑完并汇总：ok>0 时退出 0，fail 计数留在汇总行
python ai\code-package\tools\opt_flow.py ... --batch-dir $dir --kind Function --continue-on-error
# → 实测（doc-worker15）：
#   opt_flow_batch_file=opt_range.cpp ok folded=0 line=4..4 kind=Function
#   opt_flow_batch_file=optimize.cpp fail: tree_opt_error: no match kind=Function name=
#   opt_flow_batch=ok files=2 ok=1 fail=1 folded_total=0 nodes_reduced_total=0
#   退出 0

# 只跑 .c 文件（无匹配时同 §3.2）
python ai\code-package\tools\opt_flow.py ... --batch-dir $dir --glob *.c

# 全部失败（continue-on-error 且 ok=0）：先打印 fail 汇总行，再 opt_flow_error，退出 1
# → opt_flow_batch=fail files=1 ok=0 fail=1 folded_total=0 nodes_reduced_total=0
# → opt_flow_error: all files failed files=1
# 目录不存在：opt_flow_error: batch dir not found: <dir>，退出 1

# 单文件模式与 P87 完全一致（回归实测，doc-worker15）
python ai\code-package\tools\opt_flow.py `
  --cli (Join-Path $here 'code_cli.exe') `
  --src (Join-Path $here 'samples\opt_range.cpp') `
  --kdb (Join-Path $here 'knowledge\cpp.kdb') `
  --kind Function --name inside --span 3
# → opt_flow=ok line=4..6 folded=1 nodes=13..11 rules=all sql=...\opt_range.cpp.opt_run.sql trend_runs=1
```

### 3.4 help 查询（smoke `help opt-flow` / `help tree-flow`）

```powershell
$here = 'ai\code-package\validation'
$env:CODE_HELP_FILE = (Join-Path $here 'knowledge\help_text.kdb')
& (Join-Path $here 'code_cli.exe') help opt-flow
& (Join-Path $here 'code_cli.exe') help tree-flow
& (Join-Path $here 'code_cli.exe') help --json   # 10 个 topic
& (Join-Path $here 'code_cli.exe') help all      # 10 行 topic:
Remove-Item Env:CODE_HELP_FILE
```

期望：两个 `help <topic>` 均退出 0，分别输出
`opt-flow: opt_flow.py --cli ...` 与 `tree-flow: tree_flow.py --cli ...`；
`help --json` 的 `help_text/1` 数组含 10 个 topic；`help all` 打印 10 行。本机实测：

```text
Lead 复核（P89 构建后）：help opt-flow / help tree-flow 均 exit 0 且输出对应数据行；help --json n_topics=10；help all 10 行。
```

### 3.5 数据一致性校验

```powershell
python ai\code-package\tools\help_text_check.py
```

期望：退出 0，输出 `help_text_check=ok topics=10 sql=code_v3_help_text.sql kdb=help_text.kdb`。
本机实测（doc-worker15）：

```text
help_text_check=ok topics=10 sql=code_v3_help_text.sql kdb=help_text.kdb
```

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
| `build.ps1` / `build_gen.ps1` | 0 error / 0 warning（仅 help 白名单 + 数据/脚本改动） | **0/0；build_gen ok** |
| `smoke.ps1` 全量 | P88 462 + 新增 4 项 = 466，`fail=0` | **pass=466 fail=0** |
| smoke `opt flow batch`（`smoke.ps1:1125-1126`） | 退出 0，输出含 `opt_flow_batch=ok files=2 ok=2 fail=0` | **PASS** |
| smoke `opt flow batch empty`（`:1129-1130`） | 退出非 0，输出含 `no files matched` | **PASS** |
| smoke `help opt-flow`（`:1133-1134`） | 退出 0，输出含 `opt-flow` | **PASS** |
| smoke `help tree-flow`（`:1135-1136`） | 退出 0，输出含 `tree-flow` | **PASS** |
| `help_text_check.py` | `help_text_check=ok topics=10` | 实测（doc-worker15）：`help_text_check=ok topics=10 sql=code_v3_help_text.sql kdb=help_text.kdb` |
| `capability_check.py` | `capability=ok total=27 supported=26 partial=0 planned=1` | 实测（doc-worker15 自测）：`capability=ok total=27 supported=26 partial=0 planned=1` |
| `json.load(capability.json)` | JSON 合法、items=27 | 实测（doc-worker15 自测）：`json=ok items=27` |

本次（doc-worker15）capability 自测输出：

```text
json=ok items=27
capability=ok total=27 supported=26 partial=0 planned=1
```

> 说明：批量模式是编排层扩展、help 是数据/入口扩展，都不新增语言或优化能力，因此 capability
> 不新增条目，只给 `optimize` 的 note 追加 `; opt_flow batch (P89)`；条目数仍为 27
> （`opt-flow`/`tree-flow` 两条能力项已在 P87/P88 存在，本轮不重复添加）。

## 5. 限制（如实）

- **批量串行**：`--batch-dir` 下文件按序逐个处理，没有并发/线程池；N 个文件约 N × 3 次工具
  子进程（`tree_opt`/`opt_stats_import`/`opt_trend`，且未给 `--kind` 时每文件再加 1 次自动探测），
  大目录耗时线性增长。
- **每个文件仍执行两次 opt**：Step1 `tree_opt` 与 Step2 `opt_stats_import` 各跑一次 `opt`
  （P87 §5 限制延续）；源码在两次之间被修改仍可能造成统计不一致，本轮未加锁/快照。
- **批量粒度是“文件 + 一个节点”**：不给 `--kind` 时自动探测只按固定顺序取首个命中 kind 的
  **首个命中行**，默认 `--span 1`，实测会选到 `Variable` 或只覆盖一行的 `Function`（§3.1：
  `folded=0`），不保证是“最值得优化”的节点；精确批量需要显式 `--kind/--name/--span`
  （对整个目录同一套条件），或者外部循环单文件模式。
- **`--kind/--name` 批量时目录级统一**：同一 `--kind` 套到每个文件，混合语言/混合结构的目录
  容易有文件无命中而失败（见 §3.3）；默认不 continue 时首个失败即停。
- **`--glob` 交给 `Path.glob`**：默认 `*.cpp` 只匹配 `--batch-dir` 的**直接子项**，不递归
  （除非模式本身带 `**/`）；通配语义/大小写随平台（Windows 不敏感、POSIX 敏感）；只取普通文件。
- **同名文件 SQL 互撞**：默认 SQL 路径为 `<sql-dir>/<basename>.opt_run.sql`，批量内
  `a/x.cpp` 与 `b/x.cpp` 这类同名文件会互相覆盖（默认非递归 glob 时不易遇到，但 `**/` 或
  多次批量运行共用一个 `--sql-dir` 时会出现）；需要留存时用 `--sql-dir` 分目录。
- **`--continue-on-error` 只影响批量**：单文件模式没有“继续”语义；批量下“部分失败但 ok>0”仍
  退出 0，CI 需要解析汇总行的 `fail=` 才能判失败；全部失败时先打印 `opt_flow_batch=fail ...`
  再输出 `opt_flow_error: all files failed`。
- **无 MySQL 执行**：批量仍只生成离线幂等 `opt_run` INSERT 文本，趋势只解析文本；不连库、
  不建表、不执行 UPSERT（P82/P87 离线限制延续）。
- **help 主题仍白名单**：`help opt-flow`/`help tree-flow` 能工作依赖“数据行 + C++
  `code_is_data_help_topic` 白名单”两处同时存在；只补 kdb/SQL 不改 C++ 仍会报 unknown topic；
  其他新工具（`tree_opt`/`tree_query`/`tree_import`/`opt_trend` 等）仍没有 help 条目，
  `tree-flow` 条目本身也只是单行摘要。
- **help body 仍是 P87 语法摘要**：`opt-flow` 条目只写单文件参数，未包含 P89 的
  `--batch-dir/--glob/--continue-on-error`；`tree-flow` 条目同样没有批量/`--json` 细节。
- **help 数据为单行英文文本**：多行/示例/参数表未支持；`help --json` 只是把同样单行 body 结构化。
- **仅本机 Windows + Python 3 验证**，跨平台未回归（脚本无平台分支，POSIX 理论一致）。

## 6. 下一轮建议（P90）

1. **`tree_flow` 批量 + `tree_profile_link` 联动**：给 `tree_flow.py` 加
   `--batch-dir/--glob`，并可选 `--profile <pkg>` 调用 P72 的 `tree_profile_link.py`，
   形成“树 → 入库 → 查询 → 包画像”的闭环（P88 §6 第 1–2 条）。
2. **`opt_flow --json` 批量结果**：给批量模式加固定 schema（如 `opt_flow_batch/1`）：
   `{schema,files,ok,fail,folded_total,nodes_reduced_total,items:[{name,ok,kind,folded,line,sql,error}]}`，
   替代按文本行解析 `opt_flow_batch_file=`/`opt_flow_batch=`（P87 §6 第 2 条、P88 §6 第 4 条思路）。
3. **help 覆盖全部工具**：补 `tree_opt`/`tree_query`/`tree_import`/`opt_trend`/`tree_flow` 条目；
   `opt-flow`/`tree-flow` body 增加 P89 批量参数与示例；把 `code_is_data_help_topic` 白名单
   改为“数据文件里存在即接受”（topic 由数据驱动，新增条目不再需要改 C++）。
4. **可选小项**：批量并发（`ThreadPoolExecutor` + 有界并发）；`--glob` 递归开关与排除模式；
   `--sql-dir` 按文件自动分子目录避免同名互撞；批量结果落 JSON 清单；有 MySQL 时把批量 SQL
   真正执行一次冒烟。

## 7. 版本（占位）

- 修改：`ai/code-package/tools/opt_flow.py`（新增批量模式，260 → 405 行，flow-worker2）
- 修改：`src/code/code.cpp`（help 主题白名单 +2，948 → 949 行，help-cpp2）
- 修改：`ai/code-package/validation/knowledge/help_text.kdb`（8 → 10 条种子）、
  `doc/code-database/code_v3_help_text.sql`（INSERT 8 → 10 条）
- 修改：`ai/code-package/tools/help_text_check.py`（`TOPICS` 8 → 10，222 → 223 行）
- 文档：`doc/code-database/86-p89-batch-help.md`（本文，doc-worker15）
- capability：`ai/code-package/validation/capability.json` 仅更新 `optimize` note
  （追加 `; opt_flow batch (P89)`；条目数 27 不变；实测
  `capability=ok total=27 supported=26 partial=0 planned=1`、`json=ok items=27`）
- smoke：P88 462 + 新增 4 项 → **实测 466/466 PASS**
- build：**build.ps1 0/0；build_gen ok**
- commit：`Add batch optimizer flow and help topics`
- tag：`code-package-p89`

## 8. 并行执行（子智能体）

| 角色 | 任务 | 范围 |
| --- | --- | --- |
| flow-worker2 | `opt_flow.py` 批量模式（`--batch-dir/--glob/--continue-on-error`、自动 kind 探测、逐文件结果行、汇总与退出码） | `ai/code-package/tools/opt_flow.py` |
| help-cpp2 | help 数据 + C++ 主题白名单（2 条种子、`help opt-flow/tree-flow`、checker topics=10） | `src/code/code.cpp`、`knowledge/help_text.kdb`、`code_v3_help_text.sql`、`help_text_check.py` |
| doc-worker15 | 本文档 + capability `optimize` note | `doc/code-database/86-p89-batch-help.md`、`capability.json` |
| Lead | smoke 4 项断言、构建、回归、capability 复核、commit/push | `smoke.ps1`、构建门禁、git |

两路代码写域不重叠（`opt_flow.py` vs help 数据/`code.cpp`）；文档只读代码；Lead 统一构建与回归。
