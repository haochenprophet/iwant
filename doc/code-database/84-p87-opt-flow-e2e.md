# 84 P87：优化全链路一体化 opt_flow.py（tree→opt→入库→趋势）

> 前置：P78 `tree_opt.py`（[75-p78-tree-opt.md](75-p78-tree-opt.md)）、P82 `opt_run` 导入
> （[79-p82-opt-run.md](79-p82-opt-run.md)）、P84 `opt_trend.py`（[81-p84-opt-trend.md](81-p84-opt-trend.md)）、
> P86 `tree_opt --rules`（[83-p86-opt-flow.md](83-p86-opt-flow.md)）。
> 来源：P86 §6 第 1 条“`tree_opt` → `opt_stats_import` → `opt_trend` 一体化脚本”
> （[83-p86-opt-flow.md:285-287](83-p86-opt-flow.md)）、P86 §5“不产生优化产物、不落库……
> 仍只是‘tree_find → opt → 透传统计’的单次编排（P87 建议一体化）”
> （[83-p86-opt-flow.md:279-281](83-p86-opt-flow.md)）、P84 §7 第 3 条“tree + opt 联合报告”
> （[81-p84-opt-trend.md:275-277](81-p84-opt-trend.md)）。
> 本轮只新增编排层脚本 `opt_flow.py`：一条命令完成“选节点定范围 → 跑 opt 落 `opt_run` SQL →
> 汇总趋势”；不改 C++/CLI/优化器语义。实现：flow-worker（`ai/code-package/tools/opt_flow.py`）；
> 文档与 capability：doc-worker13；smoke、构建、回归与提交由 Lead 集成（实测数字见 §4）。

## 1. 背景：一条链路被拆成三段脚本

### 1.1 P78：`tree_opt` 只到“跑 opt + 打印统计”

- P78 把“`tree_find` 取行号 → 设 `CODE_OPT_RANGE` → `opt`”固化成一条命令
  （[75-p78-tree-opt.md:23-24](75-p78-tree-opt.md)）：脚本内部解析首个 `line=N`、算出
  `first..last`、只在子进程环境里设范围，成功打印 `tree_opt=ok line=A..B`
  并透传 `opt_stats`/`opt_range`（[75-p78-tree-opt.md:54-55](75-p78-tree-opt.md)、
  `ai/code-package/tools/tree_opt.py:197-205`）。
- P86 又给 `tree_opt.py` 加了 `--rules`：规则集经 `CODE_OPT_RULES` 传给子进程，成功行追加
  `rules=<列表|all>` 并透传 `opt_rules`（[83-p86-opt-flow.md:58-80](83-p86-opt-flow.md)、
  `tree_opt.py:173-185`、`:200-204`）。
- 但它的产物只在 **stdout**：没有 SQL 文件、没有趋势；P86 §5 已明确“不产生优化产物、不落库”
  （[83-p86-opt-flow.md:279-281](83-p86-opt-flow.md)）。

### 1.2 P82/P84：入库与趋势各自是独立的第二、三步

- P82 的 `opt_stats_import.py` **自己再跑一次 `opt`**，把三行统计解析成 `opt_run` 的 13 列幂等 SQL
  （[79-p82-opt-run.md:60-72](79-p82-opt-run.md)、`opt_stats_import.py:168-181`）；范围仍靠进程级
  `CODE_OPT_RANGE`，需要“设 env → 跑 → 清 env”（[79-p82-opt-run.md:134-148](79-p82-opt-run.md)）。
- P84 的 `opt_trend.py` 只消费**已有的** `opt_run` SQL 文件（一个或多个），输出趋势报告
  （[81-p84-opt-trend.md:46-67](81-p84-opt-trend.md)、`:71-77`；`opt_trend.py:393-412`）。
- 于是“只优化某个 tree 节点、并把这次运行入库、再看趋势”要三段手工命令：

  ```text
  python tree_opt.py ...                 # 1) 选节点、看 tree_opt=ok line=A..B
  set CODE_OPT_RANGE=A:B                 # 2) 手工设范围（易忘清理）
  python opt_stats_import.py ...         #    生成 opt_run SQL
  python opt_trend.py --sql <生成的SQL>  # 3) 汇总趋势
  ```

  两处 subprocess/env 边界、SQL 路径靠人工从上一步输出里抠，换一个函数/节点就要重来一遍。

### 1.3 目标

不改 `tree_opt.py`/`opt_stats_import.py`/`opt_trend.py` 与 C++/CLI/表结构；新增一个**只做编排**的
`opt_flow.py`，把 §1.2 的三步合并成一条命令，输出一行机器可读摘要；smoke 新增 3 项断言
（`opt flow ok` / `opt flow constructor` / `opt flow no match`，`smoke.ps1:1103-1109`）。

## 2. 设计

### 2.1 参数

`argparse`；`--cli/--src/--kdb/--kind` 必填，缺参/非法值走 argparse 默认退出码 2。

| 参数 | 必填 | 作用 |
| --- | --- | --- |
| `--cli` | 是 | `code_cli` 可执行文件路径（Windows 为 `code_cli.exe`），两步子进程共用 |
| `--src` | 是 | 源码文件；tree 扫描与 `opt` 解析用同一个文件 |
| `--kdb` | 是 | 知识库 `.kdb`（`cpp.kdb`/`py.kdb` 等） |
| `--kind` | 是 | 节点 kind，如 `Function`/`Constructor`（`tree_find` 的 kind） |
| `--name` | 否 | 节点名；`tree_find` 精确未命中时自动回退 contains（P71） |
| `--span` | 否 | 从命中行起的行数，默认 `1`，须为 ≥1 的整数；`span=N` → 范围 `line..(line+N-1)` |
| `--rules` | 否 | 逗号分隔的优化规则名；同时影响 Step1（`tree_opt --rules`）与 Step2（`CODE_OPT_RULES`） |
| `--sql-dir` | 否 | Step2 生成的 `opt_run` SQL 落盘目录，默认系统临时目录（`tempfile.gettempdir()`，即 `%TEMP%`）；目录不存在会自动递归创建，创建失败在 Step2 报错 |

### 2.2 三步流程（`opt_flow.py`）

全部通过 `subprocess.run(..., capture_output=True, text=True, errors='replace', timeout=120)`
调同目录工具 + 真实 CLI，**不经 shell**（`shell=False`）；父进程环境不被修改。

1. **Step1 `tree_opt.py`**（选节点 + 定范围 + 首次 opt）：
   `python tree_opt.py --cli <cli> --src <src> --kdb <kdb> --kind <kind> [--name <name>] --span <span> [--rules <rules>]`。
   解析输出：`tree_opt=ok line=A..B`（范围）、`opt_stats ... folded=F ... nodes_before=M
   nodes_after=N ...`、`rules=<列表|all>`。失败 → `opt_flow_error: step=tree_opt exit=N ...`，退出 1。
2. **Step2 `opt_stats_import.py`**（再跑 opt 并落 SQL）：先按 `--sql-dir` 建目录（默认
   `tempfile.gettempdir()`，`mkdir(parents=True, exist_ok=True)`）；子进程环境设 `CODE_OPT_RANGE="A:B"`，
   给了 `--rules` 时设 `CODE_OPT_RULES="<rules>"`，否则**删除**继承的 `CODE_OPT_RULES`/
   `CODE_OPT_RULE_FILE`（与 `tree_opt.py` 的 P86 语义一致），调用
   `python opt_stats_import.py --cli <cli> --src <src> --kdb <kdb> --source <src basename>
   --sql <sql-dir>/<basename>.opt_run.sql`；解析 `opt_stats_import=ok source=.. folded=F ...`，
   并校验 `F` 与 Step1 的 `folded` 一致（不一致 → `step=opt_stats_import` 失败）。
   失败 → `opt_flow_error: step=opt_stats_import exit=N ...`，退出 1。
3. **Step3 `opt_trend.py`**（读刚生成的这份 SQL）：`python opt_trend.py --sql <上一步 SQL>`；
   解析 `opt_trend=ok runs=N`。失败 → `opt_flow_error: step=opt_trend exit=N ...`，退出 1。

要点：

- **opt 实际执行两次**：Step1 的 `tree_opt.py` 内部已经跑过一次 `opt`（用于回显 `opt_stats`），
  Step2 的 `opt_stats_import.py` 为了解析统计/生成 SQL 又跑一次。两次必须是同一 `src`、同一范围
  （`A:B`）、同一规则集（`--rules` 同时传给两步），Step1 兼作“范围/规则可执行性”的前置校验，
  Step2 的 `opt_stats` 才是入库来源；Step2 还会校验两次 `folded` 相等，提前暴露两次运行不一致。
- **范围不再落到父 shell 环境**：`CODE_OPT_RANGE` 只存在于 Step2 子进程（与 P78 的 tree_opt 同理），
  跑完无需 `Remove-Item Env:`。
- **SQL 路径由工具决定**：`<sql-dir>/<basename>.opt_run.sql`，不再需要人工从输出里抠路径，
  同一次运行三步之间靠该路径传递；默认落在系统临时目录，不污染仓库。

### 2.3 输出格式与退出码

成功只追加**一行**机器可读摘要（前置的三步子工具输出按需透传，最终契约是这一行）：

```text
opt_flow=ok line=A..B folded=F nodes=M..N rules=<列表|all> sql=<路径> trend_runs=N
```

- `line=A..B`：Step1 选中的行范围；`folded`：Step2 `opt_stats_import=ok` 的折叠数（已校验与 Step1
  一致）；`nodes=M..N`：Step1 `opt_stats` 的 `nodes_before`/`nodes_after`；`rules`：规则集
  （未给 `--rules` 时为 `all`）；`sql`：Step2 生成的 SQL 路径；`trend_runs`：Step3
  `opt_trend=ok runs=` 的值（单文件恒为 1）。
- smoke 契约是 `opt_flow=ok line=4\.\.6`（`smoke.ps1:1105`）、`opt_flow=ok line=3\.\.5`
  （`:1107`）与失败前缀 `opt_flow_error`（`:1109`）。

失败（统一前缀 `opt_flow_error`，带**失败步骤**、子进程退出码与摘要，便于 CI/脚本定位断点）：

```text
opt_flow_error: step=<tree_opt|opt_stats_import|opt_trend> exit=<子进程退出码>: <摘要>
```

摘要取失败子进程输出中**第一条含 `error:` 的行**（如 `tree_opt_error: ...`、`opt_run_error: ...`），
没有则取第一条非空行，截断到 300 字符；超时记为 `exit=124`，子进程无法启动/工具缺失记为 `exit=127`。

| 退出码 | 含义 |
| --- | --- |
| `0` | 三步全部成功，已打印 `opt_flow=ok` |
| `1` | 任一步失败（无命中 / opt 失败 / SQL 写失败 / 趋势解析失败等）；已打印 `opt_flow_error` |
| `2` | 参数缺失或非法（argparse 默认行为，含 `--span < 1` 或非整数） |

### 2.4 内部结构（`ai/code-package/tools/opt_flow.py`，260 行）

| 位置 | 内容 | 作用 |
| --- | --- | --- |
| `opt_flow.py:45-55` | 超时 120s、超时/OS 错误退出码 124/127、`STEP_*` 常量、同目录工具路径、`line=A..B`/`rules=` 正则 | 子进程与输出契约 |
| `:58-70`、`:86-107` | `StepError`、`_child()`、`_check()` | 无 shell 调子进程；失败转成“步骤 + 退出码 + 摘要” |
| `:149-168` | `build_parser()` | §2.1 的参数表（`--span` ≥1、`--rules` 规范化、`--sql-dir` 可空） |
| `:171-201` | Step1：拼 `tree_opt.py` 命令并解析 `tree_opt=ok`/`opt_stats` | 取范围 `A..B`、`folded`、`nodes_before/after`、`rules` |
| `:203-233` | Step2：建 SQL 目录、`CODE_OPT_RANGE`/`CODE_OPT_RULES` 环境、调 `opt_stats_import.py`、`folded` 一致性校验 | 生成 `<basename>.opt_run.sql` 并解析 folded |
| `:235-247` | Step3：调 `opt_trend.py`、打印 `opt_flow=ok` 单行摘要 | 趋势 `runs=N` 与最终契约 |
| `:251-256` | `main()`：捕获 `StepError` → `opt_flow_error`，退出 1 | 统一失败出口 |

## 3. 使用示例

以下命令在仓库根 `E:\github\iwant` 执行；`code_cli.exe`、`samples/`、`knowledge/` 位于
`ai\code-package\validation\` 下。三步与 smoke 用例一一对应（`smoke.ps1:1103-1109`）。

### 3.1 `opt_range.cpp` / `Function inside`（smoke `opt flow ok`）

```powershell
$here = 'ai\code-package\validation'
python ai\code-package\tools\opt_flow.py `
  --cli (Join-Path $here 'code_cli.exe') `
  --src (Join-Path $here 'samples\opt_range.cpp') `
  --kdb (Join-Path $here 'knowledge\cpp.kdb') `
  --kind Function --name inside --span 3
```

期望：`tree_find` 命中 `Function inside line=4` → 范围 `4..6`；`opt` 只折叠范围内的 `4+5`
（范围外 `2+3` 保留）→ SQL 的 `range_first=4 range_last=6`、`folded=1`；趋势 `runs=1`。
本机实测输出（doc-worker13，`opt_flow.py` + P86 构建的 `code_cli.exe`）：

```text
opt_flow=ok line=4..6 folded=1 nodes=13..11 rules=all sql=C:\Users\PC\AppData\Local\Temp\opt_range.cpp.opt_run.sql trend_runs=1
```

（SQL 路径随 `%TEMP%` 变化；`folded=1`、`nodes=13..11`、`range=4:6` 与 P82 §3.2 对该样例的实测一致，
[79-p82-opt-run.md:150-157](79-p82-opt-run.md)；P87 正式构建后实测一致（Lead 复核）。）

### 3.2 `tree_ctor.cpp` / `Constructor Widget`（smoke `opt flow constructor`）

```powershell
python ai\code-package\tools\opt_flow.py `
  --cli (Join-Path $here 'code_cli.exe') `
  --src (Join-Path $here 'samples\tree_ctor.cpp') `
  --kdb (Join-Path $here 'knowledge\cpp.kdb') `
  --kind Constructor --name Widget --span 3
```

期望：P83/P86 的 `Constructor Widget` 节点位于第 3 行，范围 `3..5`；构造/析构/成员函数样例可被
parser 解析，`opt` 成功但无可折叠表达式 → `folded=0`，三步仍完成并生成 SQL。本机实测：

```text
opt_flow=ok line=3..5 folded=0 nodes=12..12 rules=all sql=C:\Users\PC\AppData\Local\Temp\tree_ctor.cpp.opt_run.sql trend_runs=1
```

P87 正式构建后实测一致（Lead 复核）。

### 3.3 失败：无命中（smoke `opt flow no match`）

```powershell
python ai\code-package\tools\opt_flow.py `
  --cli (Join-Path $here 'code_cli.exe') `
  --src (Join-Path $here 'samples\opt_range.cpp') `
  --kdb (Join-Path $here 'knowledge\cpp.kdb') `
  --kind Function --name zzz
```

期望：Step1 `tree_find` 无命中，工具输出（本机实测）并退出 1，不进入 Step2/Step3：

```text
opt_flow_error: step=tree_opt exit=1: tree_opt_error: no match kind=Function name=zzz
```

Lead 复核：PASS

### 3.4 规则集与 SQL 目录

```powershell
# 只开 const_fold，两步使用同一规则集
python ai\code-package\tools\opt_flow.py ... --rules const_fold
# → ... rules=const_fold ...

# SQL 落到指定目录（不存在会自动创建）
python ai\code-package\tools\opt_flow.py ... --sql-dir "$env:TEMP\optflow"
# → ... sql=C:\...\optflow\opt_range.cpp.opt_run.sql ...
```

本机实测：`--rules const_fold` → `opt_flow=ok line=4..6 folded=1 nodes=13..11 rules=const_fold ...`；
`--sql-dir "$env:TEMP\optflow_p87"` → `sql=C:\Users\PC\AppData\Local\Temp\optflow_p87\opt_range.cpp.opt_run.sql`。

`--rules` 非法/未知规则名时由 `opt` 自己拒绝（`Error:unknown opt rule:<name>`），按失败步骤
（Step1）输出 `opt_flow_error: step=tree_opt ...`。

## 4. 验证（实测）

```powershell
powershell -File ai/code-package/validation/build.ps1
powershell -File ai/code-package/validation/build_gen.ps1
powershell -File ai/code-package/validation/smoke.ps1
python ai/code-package/tools/capability_check.py
```

| 门禁/断言 | 期望 | 实测 |
| --- | --- | --- |
| `build.ps1` / `build_gen.ps1` | 0 error / 0 warning（本轮无 C++ 改动） | **0/0；build_gen 未涉及** |
| `smoke.ps1` 全量 | P86 455 + 新增 3 项 = 458，`fail=0` | **pass=458 fail=0** |
| smoke `opt flow ok`（`smoke.ps1:1104-1105`） | 退出 0，输出含 `opt_flow=ok line=4..6`、`folded=1`、`trend_runs=1` | **PASS** |
| smoke `opt flow constructor`（`:1106-1107`） | 退出 0，输出含 `opt_flow=ok line=3..5` | **PASS** |
| smoke `opt flow no match`（`:1108-1109`） | 退出非 0，输出含 `opt_flow_error` | **PASS** |
| `capability_check.py` | `capability=ok total=26 supported=25 partial=0 planned=1` | **实测（doc-worker13 自测）**：`capability=ok total=26 supported=25 partial=0 planned=1` |
| `json.load(capability.json)` | JSON 合法、items=26 | **实测（doc-worker13 自测）**：`json=ok items=26` |

本次（doc-worker13）capability 自测输出：

```text
json=ok items=26
capability=ok total=26 supported=25 partial=0 planned=1
```

> 说明：`opt_flow.py` 为编排层脚本，不扩展语言/优化能力，因此 capability 只新增
> `opt-flow` supported 一条（`sample=samples/opt_range.cpp`、`smoke="opt flow ok"`），
> 其余条目不变。doc-worker13 已用 P86 构建的 `code_cli.exe` 预跑 §3 三例（输出见 §3.1–§3.3），
> 结果与 smoke 断言一致；正式构建后全量 smoke pass=458 fail=0。

## 5. 限制（如实）

- **单文件、单 function**：`--src` 是单个文件，Step1 只取 `tree_find` 的**首个**命中
  （`tree_opt.py` 的既有语义，[75-p78-tree-opt.md:162-165](75-p78-tree-opt.md)）；
  多命中/多函数/多文件批量、目录模式均不支持，每换一个目标要重跑一条命令。
- **`--span` 仍需人工给**：P76 只记录节点起始 `(line, col)`，没有 `end_line/end_col`，
  函数体长度无法自动推导；`span` 过小漏优化函数体后部，过大把后续代码纳入范围。
  `tree` 扫描与 `opt` 的 AST 行号是两套，脚本不自动校正（P78 限制延续）。
- **SQL 落临时目录**：默认输出到系统 `%TEMP%`，目录不存在会递归创建；文件名只取
  `<src basename>.opt_run.sql`，每次运行覆盖同名文件，不同目录下的同名源文件会互撞；
  工具不清理旧 SQL、不做归档，需要留存时用 `--sql-dir` 指定目录并自行管理。
- **无 MySQL 执行**：Step2 只生成离线幂等 INSERT 文本，Step3 只解析该文本；不连数据库、
  不建表、不执行 UPSERT，也不校验 MySQL 8 上的实际行为（与 P82/P84 同样的离线限制）。
- **opt 执行两次、非原子**：Step1/Step2 各跑一次 `opt`，耗时约为单次的两倍；两次之间若源码被修改，
  可能出现 Step1 的 `line=A..B` 与 Step2 统计不一致（无文件锁/快照）。规则集由 `--rules` 同时传两步，
  Step2 还会校验 `folded` 与 Step1 相等（不等 → `step=opt_stats_import` 失败），能挡住一部分不一致，
  但**不是**原子快照。
- **依赖同目录工具与 Python**：`opt_flow.py` 按脚本同目录路径调用 `tree_opt.py`/`opt_stats_import.py`/
  `opt_trend.py`，子进程用 `sys.executable` 启动；单独拷贝 `opt_flow.py`、改变目录布局或工具缺失会失败
  （工具缺失/无法启动记为 `exit=127`）。每次子进程超时 120s（超时记为 `exit=124`），
  输出按 `encoding='utf-8', errors='replace'` 解码，非 UTF-8 字节可能显示为替换字符。
- **文本契约脆弱**：三步都靠解析子工具 stdout 的关键行（`tree_opt=ok`/`opt_stats`/
  `opt_stats_import=ok`/`opt_trend=ok`）；任一子工具输出格式变化需同步 `opt_flow.py`。
  失败摘要只取**首条含 `error:` 的行**（否则第一条非空行、截 300 字符），后续细节不展开；
  `opt_flow` 自身没有 `--json` 输出。
- **仅本机 Windows + Python 3 验证**，跨平台未回归（脚本无平台分支，POSIX 理论一致）。

## 6. 下一轮建议（P88）

1. **`code_tree_node` 入库→查询端到端 demo**：`tree` JSON → `tree_import.py` → `code_tree_node`/
   `tree_stats`，再走 P84 的 `code_v3_tree_query.sql` 5 条模板，形成“树入库 → 查询 → 优化候选”
   的闭环示例；无 MySQL 的 CI 用 `tree_query_sql_check.py` 做离线校验
   （P86 §6 第 3 条、P84 §7 第 3 条）。
2. **`tree_opt` 输出 JSON**：给 `tree_opt.py`（以及 `opt_flow.py`）加 `--json`，把
   `line`/`range`/`folded`/`nodes`/`rules`/`sql` 变成固定 schema 的对象，替代当前按文本行解析的
   脆弱契约（P78 §6 第 4 条、P84 §7 第 4 条的 `--json` 思路延续）。
3. **`opt_flow` 批量/目录模式**：支持 `--src` 多值或 `--dir` 递归，按节点批量生成多份 `opt_run` SQL，
   再一次性交给 `opt_trend.py`（`runs=N`）；顺带比较“同一源码、不同 `--rules`/`--span`”的收益
   （P86 §6 第 1 条“批量对比”）。
4. **可选小项**：`--source` 标签透传（避免同 basename 撞唯一键）；`--keep`/`--cleanup` 管理临时 SQL；
   有 MySQL 时把 Step2 的 SQL 真正执行一次做冒烟；`--name` 为空时用 `CODE_TREE_FIND_MAX` 取多命中。

## 7. 版本（占位）

- 新增文件：`ai/code-package/tools/opt_flow.py`（flow-worker，260 行；无 C++/CLI 改动）
- 文档：`doc/code-database/84-p87-opt-flow-e2e.md`（本文，doc-worker13）
- capability：`ai/code-package/validation/capability.json` 新增 `opt-flow` supported 一条
  （放在 `opt-trend` 之后；实测 `capability=ok total=26 supported=25 partial=0 planned=1`、
  `json=ok items=26`）
- smoke：P86 455 + 新增 3 项 → **实测 458/458 PASS**
- build：**build.ps1 0/0、build_gen 未涉及**
- commit：`Add end-to-end optimizer flow tool`
- tag：`code-package-p87`

## 8. 并行执行（子智能体）

| 角色 | 任务 | 范围 |
| --- | --- | --- |
| flow-worker | `opt_flow.py` 全链路一体化（三步 subprocess 编排、失败步骤前缀、单行摘要） | `ai/code-package/tools/opt_flow.py` |
| doc-worker13 | 本文档 + capability `opt-flow` | `doc/code-database/84-p87-opt-flow-e2e.md`、`capability.json` |
| Lead | smoke 3 项断言、构建、回归、capability 复核、commit/push | `smoke.ps1`、构建门禁、git |

两路写域不重叠（工具与文档各自独立）；Lead 统一构建与回归。
