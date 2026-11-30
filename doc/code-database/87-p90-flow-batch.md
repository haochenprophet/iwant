# 87 P90：tree_flow 批量 + opt_flow --json

> 前置：P87 `opt_flow.py` 三步链路（[84-p87-opt-flow-e2e.md](84-p87-opt-flow-e2e.md)）、
> P88 `tree_flow.py` 四步链路（[85-p88-tree-flow.md](85-p88-tree-flow.md)）、
> P89 `opt_flow` 批量模式与 help 主题（[86-p89-batch-help.md](86-p89-batch-help.md)）。
> 来源：P89 §6 第 1 条“`tree_flow` 批量 + `tree_profile_link` 联动”
> （[86-p89-batch-help.md:384-386](86-p89-batch-help.md)）与第 2 条“`opt_flow --json` 批量结果”
> （[86-p89-batch-help.md:387-389](86-p89-batch-help.md)）。
> 本轮给 `tree_flow.py` 增加 `--batch-dir/--glob/--continue-on-error` 批量模式，给 `opt_flow.py`
> 增加固定 schema 的 `--json` 结果（`opt_flow/1`，单文件与批量通用）；不改 CLI/C++/parser/表结构/
> 其他工具语义。实现：treeflow-worker2（`ai/code-package/tools/tree_flow.py`）、flowjson-worker
> （`ai/code-package/tools/opt_flow.py`）；文档与 capability：doc-worker16；smoke、构建、回归与提交
> 由 Lead 集成（实测数字见 §4）。行号为 P90 改动后基线（`tree_flow.py` 396 行、`opt_flow.py` 490 行）。

## 1. 背景：两条链路都缺“批量 + 可机器消费”

### 1.1 P89 已给 opt_flow 加批量，但结果仍是纯文本

- P89 给 `opt_flow.py` 增加 `--batch-dir/--glob/--continue-on-error`，对目录内文件排序逐个跑
  P87 三步（`tree_opt` → `opt_stats_import` → `opt_trend`），每文件一行
  `opt_flow_batch_file=<name> ok folded=F line=A..B kind=K`，末行汇总
  `opt_flow_batch=ok files=N ok=K fail=F folded_total=X nodes_reduced_total=Y`
  （[86-p89-batch-help.md:96-128](86-p89-batch-help.md)）。
- 但批量结果**只有文本行**：CI/脚本想按文件取 `folded`/`line` 必须解析
  `opt_flow_batch_file=`；汇总行没有每文件明细，也没有 SQL 路径映射
  （[86-p89-batch-help.md:116-119](86-p89-batch-help.md)）。P89 §6 第 2 条因此提出
  `opt_flow --json` 批量结果（[86-p89-batch-help.md:387-389](86-p89-batch-help.md)）。

### 1.2 P88 tree_flow 仍是单文件

- P88 的 `tree_flow.py` 把“树 → JSON → 查询 → 入库 SQL → 校验”四步压成一条命令，但 `--src`
  是单个源文件、没有批量参数（[85-p88-tree-flow.md:312-314](85-p88-tree-flow.md)）；
  多文件只能外部循环，每换一个文件重跑一条命令，JSON/SQL 路径仍靠默认 TEMP 命名。
- P89 §6 第 1 条把“`tree_flow` 批量 + `tree_profile_link` 联动”列为 P90 第一建议
  （[86-p89-batch-help.md:384-386](86-p89-batch-help.md)）。

### 1.3 脚本结果不可机器消费

- P87/P88 已承认“文本契约脆弱”：`opt_flow` 与 `tree_flow` 都靠解析子工具 stdout 的关键行
  （[84-p87-opt-flow-e2e.md:278-281](84-p87-opt-flow-e2e.md)、
  [85-p88-tree-flow.md:325-327](85-p88-tree-flow.md)）；`tree_opt --json` 只覆盖单节点优化结果
  （[85-p88-tree-flow.md:141-171](85-p88-tree-flow.md)），编排层（`opt_flow`/`tree_flow`）
  自身没有结构化输出。
- 下游需要一个**稳定 schema** 的对象来聚合多文件结果（例如“本轮共优化多少行、哪些文件失败”），
  而不是再对 stdout 做正则。

### 1.4 目标

1. `tree_flow.py` 增加目录批量：`--batch-dir DIR`（与 `--src` 二选一）、`--glob`（默认 `*.cpp`）、
   `--continue-on-error`；每文件一行结果、末行批量汇总；单文件模式行为与 P88 完全一致。
2. `opt_flow.py` 增加 `--json PATH`（单文件/批量通用），固定 schema `opt_flow/1`：
   `files[]`（每文件 `file/line/folded/nodes_before/nodes_after/rules`，失败项为 `error`）+
   `totals`；成功追加 `opt_flow_json=<path>`，失败不写文件。
3. smoke 新增 5 项断言（`tree flow batch` / `tree flow batch empty` / `opt flow json ok` /
   `opt flow json valid` / `opt flow batch json`，`ai/code-package/validation/smoke.ps1:1138-1164`），
   既有项零回归。

## 2. 设计

### 2.1 tree_flow.py 批量参数

`argparse`；P88 的 `--src` 从 `required=True` 改为与 `--batch-dir` 同组互斥且必选其一
（`tree_flow.py:221-225`；同给或都不给 → argparse 报错退出 2），其余参数复用 P88 语义、
在批量模式套用到每个文件：

| 参数 | 必填 | 作用 |
| --- | --- | --- |
| `--cli` | 是 | `code_cli` 可执行文件路径（Windows 为 `code_cli.exe`），四个子进程共用 |
| `--src` | 单文件模式必填 | 源码文件；与 `--batch-dir` 二选一 |
| `--kdb` | 是 | 知识库 `.kdb`（`cpp.kdb`/`py.kdb` 等） |
| `--kind` | 否 | Step2 `tree_query.py --kind` 的节点 kind 精确过滤（如 `Function`） |
| `--name` | 否 | Step2 `tree_query.py --name` 的节点 name 子串过滤（如 `add`） |
| `--lang` | 否 | 传给 `tree` 的 language 参数（如 `cpp`）；未给时空语言槽自动探测 |
| `--json-out` | 否 | Step1 导出的 `code_tree/1` JSON 路径；默认 TEMP `<basename>.tree.json`，**仅单文件模式** |
| `--sql` | 否 | Step3 生成的 `code_tree_node` SQL 路径；默认 TEMP `<basename>.tree_node.sql`，**仅单文件模式** |
| `--batch-dir DIR` | 批量模式必填 | 批量目录；对其中匹配 `--glob` 的文件按文件名排序后逐个跑单文件四步 |
| `--glob PATTERN` | 否 | 批量文件名通配，默认 `*.cpp`；直接交给 `Path.glob`（不递归，除非模式自带 `**/`） |
| `--continue-on-error` | 否 | 批量时单个文件失败后继续；默认首个失败即停止并以 1 结束 |

要点（`tree_flow.py:213-245`、`:382-392`）：

- **单文件模式零变化**：参数、四步流程、成功行 `tree_flow=ok items=I matches=M sql_rows=N ...`
  与退出码均与 P88 相同（[85-p88-tree-flow.md:115-139](85-p88-tree-flow.md)）。
- **`--json-out/--sql` 只属于单文件模式**：与 `--batch-dir` 同给时 `main()` 直接
  `parser.error("--json-out/--sql can not be used with --batch-dir")`，退出 2
  （`tree_flow.py:385-386`）；批量每个文件的 JSON/SQL 固定在 TEMP 用 basename 默认命名
  （`_batch_args()` 把这两个参数清空，`:328-334`）。
- **批量时 `--kind/--name` 是目录级统一过滤**：与 P88 一样只影响 Step2 查询（`matches`），
  **Step3 仍导入全部节点**（`items == sql_rows` 硬校验不变）；不给过滤时
  `matches = items`（[85-p88-tree-flow.md:103-111](85-p88-tree-flow.md)）。

### 2.2 批量流程

`tree_flow.py` 复用 P88 的四步实现 `_run_pipeline()`（`tree_flow.py:248-317`：`tree` 导出 JSON →
`tree_query.py` 查询 → `tree_import.py` 生成 SQL → `tree_stats_check`/`tree_query_sql_check`），
外层增加批量入口 `_run_batch()`（`:337-379`）：

1. **目录与文件枚举**：`--batch-dir` 不存在/不是目录 →
   `tree_flow_error: batch dir not found: <dir>`，退出 1（`:339-341`、`_batch_fail()` `:114-117`）；
   `sorted(path for path in dir.glob(glob) if path.is_file(), key=name)`，只取普通文件、按**文件名**
   排序保证输出稳定；无匹配 → `tree_flow_error: no files matched <glob> in <dir>`，退出 1
   （`:342-348`）。
2. **逐文件跑四步**：每个文件用 basename 生成自己的默认 JSON/SQL 路径，调用同一个
   `_run_pipeline()` 逻辑（`_batch_args()` `:328-334`）；任一子步骤失败即该文件失败。
3. **逐文件结果行**：成功 `tree_flow_batch_file=<name> ok items=I matches=M`（`:370-371`）；
   失败 `tree_flow_batch_file=<name> fail: <摘要>`（`:363`）。摘要沿用 P88 `_digest()`：首条含
   `error:` 的行，否则首条非空行，截 300 字符（`tree_flow.py:124-131`）。
4. **批量汇总行**：`tree_flow_batch=ok files=N ok=K fail=F items_total=X matches_total=Y`
   （`:377-378`），其中 `items_total = Σ items`、`matches_total = Σ matches`。

失败语义（`tree_flow.py:361-376`）：

- **默认（不给 `--continue-on-error`）**：首个文件失败先打印 fail 行，随即停止批量并返回
  `tree_flow_error: step=<失败步骤> exit=<子进程退出码>: <摘要>`，退出 1（`:364-365`），
  后续文件不再跑。
- **`--continue-on-error`**：失败文件只打印 fail 行并继续；末尾照常打印汇总行，只要 `ok > 0`
  就退出 0（`fail` 可为正，CI 需解析 `fail=`）；**全部失败**（`ok=0`）先打印
  `tree_flow_batch=fail files=N ok=0 fail=F items_total=0 matches_total=0`，再打印
  `tree_flow_error: all files failed files=N`，退出 1（`:373-376`）。

### 2.3 批量输出与退出码

成功时按“结果行 × N + 汇总行 1 行”输出（实测见 §3.1）：

```text
tree_flow_batch_file=tree_ctor.cpp ok items=7 matches=7
tree_flow_batch_file=tree_sample.cpp ok items=9 matches=9
tree_flow_batch=ok files=2 ok=2 fail=0 items_total=16 matches_total=16
```

smoke 契约是汇总行 `tree_flow_batch=ok files=2 ok=2 fail=0`
（`smoke.ps1:1143`，样例 `samples/tree_sample.cpp` + `samples/tree_ctor.cpp`）；空目录契约是输出含
`no files matched` 且退出非 0（`smoke.ps1:1146-1147`）。

| 退出码 | 含义 |
| --- | --- |
| `0` | 批量全部成功；或 `--continue-on-error` 下 `ok>0`（`fail` 可为正，末行仍是 `tree_flow_batch=ok`） |
| `1` | 目录不存在/无匹配文件 / 默认模式下某文件失败 / 全部失败；已打印 `tree_flow_error` 或 fail 行 |
| `2` | 参数缺失或非法（`--src` 与 `--batch-dir` 同给或都不给、批量模式给 `--json-out/--sql` 等 argparse 行为） |

### 2.4 opt_flow --json schema（`opt_flow/1`）

`opt_flow.py` 增加可选参数 `--json PATH`（`:287-289`），**单文件与批量模式都可用**。成功时在
原有文本输出之后写入一行紧凑 UTF-8 JSON（`ensure_ascii=False`、分隔符 `,`/`:`，末尾换行；
`_write_json()` `:240-254`），并追加打印 `opt_flow_json=<path>`（`:253`）；不设 `--json` 时
输出与退出码与 P89 完全一致（[86-p89-batch-help.md:112-128](86-p89-batch-help.md)）。
P89 §6 曾建议单独的 `opt_flow_batch/1` schema，本轮统一成一个 `opt_flow/1`（单文件/批量同 schema，
只在 `files[]` 长度与 `totals` 上区分），消费方少一套解析。

单文件成功（`files` 恒为 1 项，`totals` 由该文件汇总；`file` 为 `--src` 原样字符串）：

```json
{"schema":"opt_flow/1","files":[{"file":"<src>","line":[4,6],"folded":1,"nodes_before":13,"nodes_after":11,"rules":"all"}],"totals":{"files":1,"ok":1,"fail":0,"folded":1,"nodes_reduced":2}}
```

批量成功（每文件一项、按文件名排序，失败项只有 `error`、没有成功字段；`totals` 汇总全部文件）：

```json
{"schema":"opt_flow/1","files":[{"file":"<dir>\\opt_range.cpp","line":[4,4],"folded":0,"nodes_before":13,"nodes_after":13,"rules":"all"},{"file":"<dir>\\optimize.cpp","error":"tree_opt_error: no match kind=Function name="}],"totals":{"files":2,"ok":1,"fail":1,"folded":0,"nodes_reduced":0}}
```

字段约定：

| 字段 | 类型 | 说明 |
| --- | --- | --- |
| `schema` | string | 固定 `"opt_flow/1"`（常量 `JSON_SCHEMA`，`opt_flow.py:88`） |
| `files[]` | array | 单文件模式 1 项；批量模式每文件 1 项（按文件名排序，含失败项） |
| `files[].file` | string | 单文件为 `--src` 原样；批量为枚举到的文件路径字符串 |
| `files[].line` | `[A,B]` | 本次优化的行范围（来自 `tree_opt=ok line=A..B`） |
| `files[].folded` | int | 常量折叠数（来自 `opt_stats_import=ok ... folded=F`） |
| `files[].nodes_before` / `nodes_after` | int | 优化前后 AST 节点数 |
| `files[].rules` | string | 规则标签；未给 `--rules` 为 `all` |
| `files[].error` | string | **仅失败项**：首条 Error/摘要；失败项没有 `folded` 等成功字段 |
| `totals.files` | int | 文件总数（= `files` 数组长度） |
| `totals.ok` / `totals.fail` | int | 成功/失败文件数（单文件模式 `1/0`） |
| `totals.folded` | int | `Σ folded`（失败项按 0 计） |
| `totals.nodes_reduced` | int | `Σ(nodes_before - nodes_after)`（失败项按 0 计） |

写文件语义（`_pipeline()` `:377-390`、`_run_batch()` `:468-472`）：

- **成功才写**：单文件模式流水失败（如无命中）与批量“默认遇错停止/全部失败”都退出 1 且
  **不写**目标 JSON——写文件放在最后一步，失败路径根本走不到（`:382-389`、`:446-465`）；
  写文件失败 → `opt_flow_error: can not write json:<path>`（编码失败为 `can not encode json:`），
  退出 1（`:244-252`）。
- **单文件与批量由 `files` 数组长度区分**：单文件模式 `files` 长度 1、`totals.files=1`；批量
  `files` 长度 = 匹配文件数。
- **`--continue-on-error` 部分失败**：批量退出 0（`ok>0`）并写出完整 JSON，失败项以
  `"error"` 呈现、计入 `totals.fail`，所以 JSON 是“本轮全部文件”的可靠快照（§3.5 实测）。
- **文本行不变**：`opt_flow=ok ...`、`opt_flow_batch_file=...`、`opt_flow_batch=...` 仍是主输出，
  JSON 只是附加产物；smoke 同时检查文本行与 JSON 合法性（`smoke.ps1:1149-1162`）。

### 2.5 内部结构

| 位置 | 内容 | 作用 |
| --- | --- | --- |
| `tree_flow.py:37-54` | 模块 docstring | P90 批量语义说明 |
| `tree_flow.py:99-106` | `FlowResult` | 单文件四步结果（`items/matches/rows/json_path/sql_path`），批量汇总复用 |
| `tree_flow.py:114-117` | `_batch_fail()` | 无 `step=` 的批量级错误（目录不存在/无匹配/全部失败） |
| `tree_flow.py:213-245` | `build_parser()` | `--src/--batch-dir` 互斥组（`:221-225`）、`--glob`（`:240-241`）、`--continue-on-error`（`:242-244`） |
| `tree_flow.py:248-317` | `_run_pipeline()` | P88 四步（批量逐文件复用，逻辑不变） |
| `tree_flow.py:320-325` | `_pipeline()` | 单文件模式：跑一次并打印 `tree_flow=ok ...` |
| `tree_flow.py:328-334` | `_batch_args()` | 复制共享参数、覆盖 `src`、清空 `--json-out/--sql` |
| `tree_flow.py:337-379` | `_run_batch()` | 枚举/排序、逐文件跑、fail 行、汇总与退出码 |
| `tree_flow.py:382-392` | `main()` | 批量禁用 `--json-out/--sql`；分派单文件/批量 |
| `opt_flow.py:88` | `JSON_SCHEMA = "opt_flow/1"` | schema 常量 |
| `opt_flow.py:112-122` | `FlowResult` | 单文件三步结果（JSON 字段来源） |
| `opt_flow.py:212-221` | `_json_entry()` | 成功文件 → `files[]` 条目 |
| `opt_flow.py:224-237` | `_json_payload()` | 单文件/批量共用的 `opt_flow/1` 对象 |
| `opt_flow.py:240-254` | `_write_json()` | 紧凑 UTF-8 一行、写失败打印 `opt_flow_error`、成功打印 `opt_flow_json=` |
| `opt_flow.py:257-295` | `build_parser()` | 追加 `--json PATH`（`:287-289`） |
| `opt_flow.py:377-390` | `_pipeline()` | 单文件：文本行之后写 JSON（失败不写） |
| `opt_flow.py:413-473` | `_run_batch()` | P89 批量 + 失败项入 `files[]`（`:446-454`）、汇总后写 JSON（`:468-472`） |
| `opt_flow.py:476-486` | `main()` | 参数校验与模式分派 |
| `ai/code-package/validation/smoke.ps1:1138-1164` | 新增 5 项断言 | tree 批量 2 文件 / 空目录 / opt 单文件 JSON / JSON 合法 / 批量 JSON |

## 3. 使用示例

以下命令在仓库根 `E:\github\iwant` 执行；`code_cli.exe`、`samples/`、`knowledge/` 位于
`ai\code-package\validation\` 下。示例与 smoke 用例一一对应（`smoke.ps1:1138-1164`）。
§3.1–§3.6 已由 doc-worker16 用 P89 构建的 `code_cli.exe`（本轮无 C++ 改动）在本机实测；
正式构建后的全量 smoke/build 数字由 Lead 回填 §4。

### 3.1 tree_flow 批量 2 文件（smoke `tree flow batch`）

```powershell
$here = 'ai\code-package\validation'
$dir = Join-Path $env:TEMP 'p90_tree_batch'
New-Item -ItemType Directory -Path $dir -Force | Out-Null
Copy-Item (Join-Path $here 'samples\tree_sample.cpp') $dir
Copy-Item (Join-Path $here 'samples\tree_ctor.cpp') $dir

python ai\code-package\tools\tree_flow.py `
  --cli (Join-Path $here 'code_cli.exe') `
  --kdb (Join-Path $here 'knowledge\cpp.kdb') `
  --batch-dir $dir
```

期望：退出 0；按文件名排序先 `tree_ctor.cpp`、后 `tree_sample.cpp`，末行汇总；smoke 只断言
`tree_flow_batch=ok files=2 ok=2 fail=0`（`smoke.ps1:1143`）。本机实测（doc-worker16）：

```text
tree_flow_batch_file=tree_ctor.cpp ok items=7 matches=7
tree_flow_batch_file=tree_sample.cpp ok items=9 matches=9
tree_flow_batch=ok files=2 ok=2 fail=0 items_total=16 matches_total=16
```

说明：不给 `--kind/--name` 时 `matches = items`；`tree_sample.cpp` 为 P88 已知的 9 个节点。

### 3.2 空目录（smoke `tree flow batch empty`）

```powershell
$empty = Join-Path $env:TEMP 'p90_tree_empty'
New-Item -ItemType Directory -Path $empty -Force | Out-Null
python ai\code-package\tools\tree_flow.py `
  --cli (Join-Path $here 'code_cli.exe') `
  --kdb (Join-Path $here 'knowledge\cpp.kdb') `
  --batch-dir $empty
```

期望：退出 1，输出一行 `tree_flow_error: no files matched *.cpp in <empty>`
（smoke 只断言 `no files matched`，`smoke.ps1:1146-1147`）。本机实测（doc-worker16）：

```text
tree_flow_error: no files matched *.cpp in C:\Users\PC\AppData\Local\Temp\p90_docw16_tree_empty
```

### 3.3 失败处理与批量参数约束

```powershell
# 默认：首个文件失败即停（--kind Function --name zzz，两个样例都查询零命中）
python ai\code-package\tools\tree_flow.py ... --batch-dir $dir --kind Function --name zzz
# → 实测：tree_flow_batch_file=tree_ctor.cpp fail: tree_query=none kind=Function name=zzz path=
#         tree_flow_error: step=tree_query exit=1: tree_query=none kind=Function name=zzz path=
#         退出 1

# 继续跑完并汇总（ok=0 → 汇总行是 tree_flow_batch=fail，随后 tree_flow_error，退出 1）
python ai\code-package\tools\tree_flow.py ... --batch-dir $dir --kind Function --name zzz --continue-on-error
# → 实测：
#   tree_flow_batch_file=tree_ctor.cpp fail: tree_query=none ...
#   tree_flow_batch_file=tree_sample.cpp fail: tree_query=none ...
#   tree_flow_batch=fail files=2 ok=0 fail=2 items_total=0 matches_total=0
#   tree_flow_error: all files failed files=2
#   退出 1

# 目录不存在（退出 1）：
#   tree_flow_error: batch dir not found: <dir>

# 批量模式给 --json-out/--sql：argparse 报错，退出 2
python ai\code-package\tools\tree_flow.py ... --batch-dir $dir --sql x.sql
# → tree_flow.py: error: --json-out/--sql can not be used with --batch-dir
```

### 3.4 单文件 --json（smoke `opt flow json ok` / `opt flow json valid`）

```powershell
$j = Join-Path $env:TEMP 'p90_opt_flow.json'
python ai\code-package\tools\opt_flow.py `
  --cli (Join-Path $here 'code_cli.exe') `
  --src (Join-Path $here 'samples\opt_range.cpp') `
  --kdb (Join-Path $here 'knowledge\cpp.kdb') `
  --kind Function --name inside --span 3 --json $j
python -c "import json,sys; d=json.load(open(sys.argv[1],encoding='utf-8')); assert d['schema']=='opt_flow/1'; assert d['totals']['files']==1; assert d['files'][0]['line'][0]==4"
```

期望：退出 0；照常打印 `opt_flow=ok line=4..6 ...`，末尾追加 `opt_flow_json=<path>`；
JSON 可被 `json.load`。本机实测（doc-worker16）：

```text
opt_flow=ok line=4..6 folded=1 nodes=13..11 rules=all sql=C:\Users\PC\AppData\Local\Temp\opt_range.cpp.opt_run.sql trend_runs=1
opt_flow_json=C:\Users\PC\AppData\Local\Temp\p90_docw16_opt.json
```

```json
{"schema":"opt_flow/1","files":[{"file":"ai\\code-package\\validation\\samples\\opt_range.cpp","line":[4,6],"folded":1,"nodes_before":13,"nodes_after":11,"rules":"all"}],"totals":{"files":1,"ok":1,"fail":0,"folded":1,"nodes_reduced":2}}
```

### 3.5 批量 --json（smoke `opt flow batch json`）

```powershell
$bdir = Join-Path $env:TEMP 'p90_opt_batch'
New-Item -ItemType Directory -Path $bdir -Force | Out-Null
Copy-Item (Join-Path $here 'samples\optimize.cpp') $bdir
Copy-Item (Join-Path $here 'samples\opt_range.cpp') $bdir
$j2 = Join-Path $env:TEMP 'p90_opt_batch.json'
python ai\code-package\tools\opt_flow.py `
  --cli (Join-Path $here 'code_cli.exe') `
  --kdb (Join-Path $here 'knowledge\cpp.kdb') `
  --batch-dir $bdir --json $j2 --continue-on-error
python -c "import json,sys; d=json.load(open(sys.argv[1],encoding='utf-8')); assert d['schema']=='opt_flow/1'; assert len(d['files'])==2; assert d['totals']['files']==2 and d['totals']['ok']==2"
```

期望：退出 0；`files` 数组长度 2、`totals.files=2`、`totals.ok=2`（`smoke.ps1:1155-1162`）。
本机实测（doc-worker16）：两文件都成功（自动 kind：`opt_range.cpp`→Function、`optimize.cpp`→Variable），
`folded_total=1 nodes_reduced_total=2`，JSON 为：

```json
{"schema":"opt_flow/1","files":[{"file":"<dir>\\opt_range.cpp","line":[4,4],"folded":0,"nodes_before":13,"nodes_after":13,"rules":"all"},{"file":"<dir>\\optimize.cpp","line":[2,2],"folded":1,"nodes_before":23,"nodes_after":21,"rules":"all"}],"totals":{"files":2,"ok":2,"fail":0,"folded":1,"nodes_reduced":2}}
```

**部分失败（`--continue-on-error`）**：同一目录改用 `--kind Function`（`optimize.cpp` 无 Function
节点），实测退出 0，JSON 仍覆盖两个文件，失败项用 `error`：

```json
{"schema":"opt_flow/1","files":[{"file":"<dir>\\opt_range.cpp","line":[4,4],"folded":0,"nodes_before":13,"nodes_after":13,"rules":"all"},{"file":"<dir>\\optimize.cpp","error":"tree_opt_error: no match kind=Function name="}],"totals":{"files":2,"ok":1,"fail":1,"folded":0,"nodes_reduced":0}}
```

### 3.6 失败不写 JSON 与写失败

- 单文件无命中：`--kind Function --name zzz --json $bad` → 实测
  `opt_flow_error: step=tree_opt exit=1: tree_opt_error: no match kind=Function name=zzz`，退出 1，
  `$bad` 不存在。
- 批量默认遇错停止（`--json` 同样不写文件）与全部失败（`ok=0`）都退出 1、不写 JSON：
  实测先打印 `opt_flow_batch=fail ...` 再 `opt_flow_error: all files failed files=N`。
- 目标父目录不存在：流水成功后 `opt_flow_error: can not write json:<path>`，退出 1（JSON 写入
  不自动建目录，见 §5）。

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
| `smoke.ps1` 全量 | P89 466 + 新增 5 项 = 471，`fail=0` | **pass=471 fail=0** |
| smoke `tree flow batch`（`smoke.ps1:1143`） | 退出 0，输出含 `tree_flow_batch=ok files=2 ok=2 fail=0` | **PASS** |
| smoke `tree flow batch empty`（`:1146-1147`） | 退出非 0，输出含 `no files matched` | **PASS** |
| smoke `opt flow json ok`（`:1149-1151`） | 退出 0，JSON 文件已创建，输出含 `opt_flow_json=` | **PASS** |
| smoke `opt flow json valid`（`:1152-1153`） | `json.load` 断言 `schema/opt_flow/1`、`totals.files==1`、`files[0].line[0]==4` 全通过 | **PASS** |
| smoke `opt flow batch json`（`:1155-1162`） | `schema/opt_flow/1`、`len(files)==2`、`totals.files==2`、`totals.ok==2` | **PASS** |
| `capability_check.py` | `capability=ok total=27 supported=26 partial=0 planned=1` | 实测（doc-worker16 自测）：`capability=ok total=27 supported=26 partial=0 planned=1` |
| `json.load(capability.json)` | JSON 合法、items=27 | 实测（doc-worker16 自测）：`json=ok items=27` |

本次（doc-worker16）capability 自测输出：

```text
json=ok items=27
capability=ok total=27 supported=26 partial=0 planned=1
```

> 说明：`tree_flow` 批量与 `opt_flow --json` 都是编排/输出层扩展，不新增语言或优化能力，因此
> capability **不新增条目**，只给 `tree-flow` 的 note 追加 `; tree_flow batch (P90)`、给
> `optimize` 的 note 追加 `; opt_flow JSON (P90)`；条目数仍为 27、`total=27 supported=26 planned=1`
> 不变（实际输出见上）。

## 5. 限制（如实）

- **批量串行**：两个脚本都按文件顺序逐个处理，没有并发/线程池。`tree_flow` 每文件约 5 个子进程
  （1 次 `tree` + `tree_query`/`tree_import` + 2 个 checker），`opt_flow` 每文件 3 个
  （未给 `--kind` 时再加自动探测），大目录耗时线性增长。
- **临时文件**：批量产物默认落系统 `%TEMP%`，文件名只取 `<basename>.tree.json` /
  `<basename>.tree_node.sql` / `<basename>.opt_run.sql`；不同目录的同名源文件会互撞覆盖，工具
  不清理、不归档，需要留存时要显式指定路径（仅 `opt_flow` 的 `--json`/`--sql-dir` 可指定；
  `tree_flow` 批量固定走 TEMP basename）。
- **`tree_flow` 批量没有 JSON 输出**：只有文本结果行与汇总行（`tree_flow_batch_file=`/
  `tree_flow_batch=`），`opt_flow/1` 只覆盖优化链路；树的批量结果要结构化需等 P91。
- **批量 JSON 不含 SQL 内容**：`opt_flow/1` 的每文件项只有
  `file/line/folded/nodes_before/nodes_after/rules`（失败项为 `error`），**没有** `sql` 路径、
  SQL 文本、`trend_runs` 或逐规则明细；SQL 快照仍落在 `--sql-dir`/TEMP 的
  `<basename>.opt_run.sql`，需要细节时得用文本行或单独调工具。
- **`tree_flow` 批量禁用 `--json-out/--sql`**：批量给这两个参数直接 argparse 退出 2；每个文件
  的 JSON/SQL 固定按 basename 落 TEMP，无法在单次批量里指定输出目录。
- **`opt_flow --json` 不自动建父目录**：目标父目录不存在时流水可能已经跑完，最后写文件失败
  → `opt_flow_error: can not write json:<path>`，退出 1（本次是否已产生 SQL 副作用不回收）；
  失败路径也**不删除**目标路径上已存在的旧 JSON（旧结果可能被误读为本次结果）。
- **`--continue-on-error` 部分失败仍退出 0**：CI 只判退出码会漏报失败，必须解析
  `opt_flow_batch=...` 的 `fail=` 或 JSON 的 `totals.fail`；`tree_flow` 同理读
  `tree_flow_batch=... fail=`。
- **JSON 是编排结果的快照**：`opt_flow/1` 只汇总脚本解析到的摘要；Step2 若 `folded` 与 Step1
  不一致会按 P87 失败（[84-p87-opt-flow-e2e.md:270-273](84-p87-opt-flow-e2e.md)），不会写出
  半成功 JSON。
- **文本契约仍在**：smoke 与人类可读输出仍以文本行为主，`opt_flow/1` 是附加产物；子工具输出
  格式变化仍需要同步脚本（P87/P88 限制延续）。
- **无 MySQL 执行**：两条链路仍只生成离线幂等 INSERT 文本、只做静态校验；不连数据库、不建表、
  不执行 UPSERT，也没有在 MySQL 8 上验证实际行为（P70/P82/P87/P88 限制延续）。
- **`--kind/--name` 批量时目录级统一**：`tree_flow --kind/--name` 与 `opt_flow --kind` 都套到
  每个文件，混合语言/混合结构的目录容易有文件失败；`tree_flow` 没有 P89 `opt_flow` 那种
  “自动探测 kind”逻辑，批量查询要么给过滤、要么查全部。
- **`--glob` 交给 `Path.glob`**：默认 `*.cpp` 只匹配 `--batch-dir` 的直接子项（不递归，除非模式
  带 `**/`）；只取普通文件；通配语义/大小写随平台。
- **单文件模式零新增能力**：本轮只加批量与 JSON 输出；`--span` 仍需人工给、树 JSON 是导出时刻
  快照等 P76/P87/P88 限制不变。
- **仅本机 Windows + Python 3 验证**，跨平台未回归（脚本无平台分支，POSIX 理论一致）。

## 6. 下一轮建议（P91）

1. **tree 批量 → `tree_profile_link` 联动**：`tree_flow --batch-dir` 汇总各文件 JSON 后调用 P72 的
   `tree_profile_link.py`，按包输出 `package_profile` 的 `tree_files/tree_classes/tree_functions/
   tree_variables` 列，形成“树 → 入库 → 查询 → 包画像”的闭环（P88 §6 第 2 条、P89 §6 第 1 条）。
2. **离线 MySQL 校验**：给 `code_v3_*.sql`/本轮生成的 INSERT 文本加无服务器的语法/列一致性校验
   （列清单、幂等键、字符集等），让 CI 在没有 MySQL 实例时也能发现 SQL 模板与表结构漂移
   （P70/P82/P84 离线限制的补强）。
3. **help 覆盖全部工具**：补 `tree_opt`/`tree_query`/`tree_import`/`opt_trend`/`tree_flow` 条目，
   `opt-flow`/`tree-flow` body 增补 P89/P90 的批量参数与 `opt_flow/1` schema 摘要；把
   `code_is_data_help_topic` 白名单改为“数据文件里存在即接受”，新增主题不再改 C++。
4. **可选小项**：`tree_flow --json`（结构化批量结果，与 `opt_flow/1` 对齐）；批量并发
   （`ThreadPoolExecutor` + 有界并发）；`--glob` 递归/排除模式；`tree_flow` 批量支持
   `--sql-dir`/`--json-dir` 按文件分目录；批量结果清单落盘 + `--keep/--cleanup` 管理临时产物；
   有 MySQL 时把批量 SQL 真正执行一次。

## 7. 版本（占位）

- 修改：`ai/code-package/tools/tree_flow.py`（新增批量模式，281 → 396 行，treeflow-worker2）
- 修改：`ai/code-package/tools/opt_flow.py`（新增 `--json` 与 `opt_flow/1`，405 → 490 行，
  flowjson-worker）
- 文档：`doc/code-database/87-p90-flow-batch.md`（本文，doc-worker16）
- capability：`ai/code-package/validation/capability.json` 仅更新 `tree-flow` 与 `optimize` 的 note
  （条目数 27 不变；实测 `capability=ok total=27 supported=26 partial=0 planned=1`、
  `json=ok items=27`）
- smoke：P89 466 + 新增 5 项 → **实测 471/471 PASS**
- build：**build.ps1 0/0；build_gen 未涉及**
- commit：`Add batch tree flow and opt flow JSON`
- tag：`code-package-p90`

## 8. 并行执行（子智能体）

| 角色 | 任务 | 范围 |
| --- | --- | --- |
| treeflow-worker2 | `tree_flow.py` 批量模式（`--batch-dir/--glob/--continue-on-error`、逐文件结果行、汇总与退出码、单文件零变化） | `ai/code-package/tools/tree_flow.py` |
| flowjson-worker | `opt_flow.py --json`（`opt_flow/1` schema、单文件/批量语义、`opt_flow_json=` 行、失败不写文件） | `ai/code-package/tools/opt_flow.py` |
| doc-worker16 | 本文档 + capability `tree-flow`/`optimize` note | `doc/code-database/87-p90-flow-batch.md`、`ai/code-package/validation/capability.json` |
| Lead | smoke 5 项断言、构建、回归、capability 复核、commit/push | `smoke.ps1`、构建门禁、git |

两路代码写域不重叠（`tree_flow.py` vs `opt_flow.py`）；文档只读代码；Lead 统一构建与回归。
