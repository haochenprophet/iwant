# 75 P78：tree→opt 一键脚本 tree_opt.py

> 前置：P76 CodeNode 源码位置（[73-p76-code-node-position.md](73-p76-code-node-position.md)）、
> P77 `CODE_OPT_RANGE` 行范围过滤（[74-p77-opt-range.md](74-p77-opt-range.md)）。
> P77 之后“只优化某个函数”需要人工 `tree_find` 取行号 → 设环境变量 → `opt` 三步；P78 把它固化成一条命令。
> 实现：treeopt-worker（`ai/code-package/tools/tree_opt.py`，只新增该脚本）；文档：doc-worker4；
> 构建、smoke、回归与提交由 Lead 集成（实测数字见 §4）。

## 1. 背景：两步手动链路不便

- P76 给 `CodeNode` 加了起始 `line/col`（`src/code/code_parser.h:11-18`），P77 用它在三个 Pass 上做
  `CODE_OPT_RANGE=first:last` 节点级过滤（`src/code/code_optimize.cpp:154-159`、`:169-173`、`:254`、`:282`）。
- 但命令行侧仍是两套独立命令：`tree_find` 打印 `tree_match ... line=N`（`src/code/code.cpp:611`），
  行号来自 `CcodeTree` 的独立扫描；`opt` 通过进程级环境变量读范围
  （`src/code/code_optimize.cpp:342-352`），实际范围只在 `opt_range first=.. last=.. skipped=..`
  （`:404`）中回显。
- P77 §3.1 的手工流程（`tree_find` → 解析 `line=` → `CODE_OPT_RANGE=first:last` → `opt` → 清理
  `Remove-Item Env:`）存在四个痛点：
  1. 要从多行文本输出里抠 `line=`，漏解析/取错行不报错；
  2. 区间上界 `last` 要人工数函数体行数；
  3. 环境变量是进程级的，忘清理会污染同进程后续 `opt`（smoke 断言尤其敏感）；
  4. 每换一个函数/节点都要重来一遍。
- P78 目标是“一条命令、可审计”：脚本内部完成同样的两步 CLI 调用，父进程环境不被修改，成功时
  回显选中行与实际范围；不改 C++、CLI 语法、优化器语义与数据库。

## 2. 设计

### 2.1 参数

`argparse`，除 `--name/--span` 外全部必填（缺参走 argparse 默认退出码 2）：

| 参数 | 必填 | 作用 |
| --- | --- | --- |
| `--cli` | 是 | `code_cli` 可执行文件路径（Windows 为 `code_cli.exe`） |
| `--src` | 是 | 源码文件路径（tree 扫描与 opt 解析共用同一个文件） |
| `--kdb` | 是 | 知识库 `.kdb`（`cpp.kdb`/`py.kdb` 等，同时用于 `tree_find` 与 `opt`） |
| `--kind` | 是 | 节点 kind，如 `Function`/`Variable`/`Class` |
| `--name` | 否 | 节点名；精确未命中时由 `tree_find` 自动回退 contains（P71） |
| `--span` | 否 | 区间行数，默认 `1`，须为 ≥1 的整数（否则 argparse 退出 2）；`span=N` → 范围 `line..(line+N-1)`（含起始行） |

### 2.2 流程

0. 先校验 `--cli/--src/--kdb` 文件存在，缺失 → `tree_opt_error: cli|src|kdb not found: <路径>`，退出 1。
1. 调 `[cli, 'tree_find', src, kdb, kind]`，有 `--name` 时追加 `name`；`subprocess.run(..., capture_output=True,
   text=True, errors='replace', timeout=120)`，不经 shell。
2. `tree_find` 退出码非 0，或输出中没有 `line=(\d+)` → 输出 `tree_opt_error: no match kind=... name=...`
   与 `tree_find_cli exit=N output=<单行摘要>` 两行，退出 1。
3. 取**首个** `line=(\d+)` 作为 `first`，`last = first + span - 1`；`span` 由 argparse 校验 ≥1，
   `last` 超过 `INT_MAX` 时输出 `tree_opt_error: range overflow ...`，退出 1。
4. 复制当前环境（`dict(os.environ)`）并只为子进程设置 `CODE_OPT_RANGE="first:last"`，调 `[cli, 'opt', src, kdb]`。
5. `opt` 退出码非 0 → 输出 `tree_opt_error: opt failed exit=N range=A:B` 与
   `tree_opt_cli exit=N output=<单行摘要>` 两行（N 为 CLI 原始退出码，解析错误时即错误条数，见
   `src/code/code_optimize.cpp:371-374`），退出 1。
6. 成功 → 透传**所有** `tree_match` 行、打印 `tree_opt=ok line=A..B kind=... name=...`，再透传 `opt` 输出中
   以 `opt_stats`/`opt_range` 开头的行（`opt_rules` 不打印），退出 0。

要点：环境变量只存在于子进程，父 shell 不受影响，无需手工 `Remove-Item Env:`。`tree_opt_error` 行之后的
`tree_find_cli`/`tree_opt_cli` 行给出原始退出码与单行摘要（首条 `error:` 行 + `opt_stats`/`opt_range`，
超 400 字符截断），便于定位是“没找到节点”还是“解析失败”。

### 2.3 输出格式与退出码

成功（格式示意，数字见 §4）：

```text
tree_match index=3 path=Module module/Function inside line=4 type=int
tree_opt=ok line=4..6 kind=Function name=inside
opt_stats folded=... if_removed=... identities=... dead_removed=... nodes_before=... nodes_after=... parse_errors=...
opt_range first=4 last=6 skipped=...
```

失败（前缀统一为 `tree_opt_error`，便于脚本/CI grep；第二行是 CLI 摘要）：

```text
tree_opt_error: no match kind=Function name=zzz
tree_find_cli exit=1 output=tree_find=none mode=contains kind=Function name=zzz | Hint:check <kind>|<name>, see:code_cli.exe help tree
```

```text
tree_opt_error: opt failed exit=22 range=5:7
tree_opt_cli exit=22 output=error:2:7 expected ';' after expression (near 'Demo') | opt_stats folded=0 ... | opt_range first=5 last=7 skipped=9
```

其他运行时错误同样以 `tree_opt_error:` 开头：`cli timeout after 120s: ...`、`cannot run cli ...`、
`cli/src/kdb not found: ...`、`range overflow ...`。以上错误路径已由 Lead 复核（argparse 参数/路径检查失败均按文档输出，退出码 1/2）。

| 退出码 | 含义 |
| --- | --- |
| `0` | `tree_find` 命中且 `opt` 成功；已打印 `tree_opt=ok line=A..B` |
| `1` | 无命中 / `opt` 失败 / CLI 缺失、超时、无法执行等运行时失败；已打印 `tree_opt_error` |
| `2` | 参数缺失或非法（argparse 默认行为，含 `--span < 1` 或非整数） |

`tree_opt=ok line=A..B` 是本轮的机器可读契约：smoke 断言以 `tree_opt=ok line=A\.\.B` 为匹配式
（当前写 `line=5\.\.7`；若集成时换样例需同步改标签值）；`tree_match` 透传用于审计“到底选中了哪一行”。

## 3. 使用示例

以下 `--cli/--src/--kdb` 为示意相对路径（`code_cli.exe`、`samples\`、`knowledge\` 都在
`ai\code-package\validation` 下），也可写绝对/相对仓库根的全路径。

### 3.1 任务书示例（`tree_sample.cpp`）

```powershell
python ai\code-package\tools\tree_opt.py --cli code_cli.exe --src samples\tree_sample.cpp --kdb knowledge\cpp.kdb --kind Function --name add --span 3
```

期望（tree 侧）：`tree_find` 命中 `Function add line=5`，范围 `5..7`。`<!-- LEAD: 集成后实测 -->`

> 注意（tree 与 parser 的语法面不同）：`opt` 阶段要求源码能被 parser 解析，而 tree 扫描比 parser
> 宽松（tree 支持 class/多语言，parser 只覆盖其语言子集）。`tree_sample.cpp` 含 `class Demo`/`public:`，
> 当前 parser 不解析类：`opt` 会输出 parse error 并以 22 退出，工具实际输出
> `tree_opt_error: opt failed exit=22 range=5:7` + `tree_opt_cli exit=22 output=...`，退出 1
> （子智能体用本地 CLI 实测，`<!-- LEAD: 复核 -->`）。因此该命令目前只能验证 tree 侧命中与失败路径；
> 若要稳定拿到 `tree_opt=ok`/`folded=1`，建议改用 §3.2 的 parser 可解析样例，或由 Lead 决定是否把
> `tree_sample.cpp` 的函数体改成可折叠常量表达式（现有 tree 断言只依赖类/函数/变量计数，不依赖该行内容）。

### 3.2 可跑通样例（`opt_range.cpp`，P77 样例）

```powershell
python ai\code-package\tools\tree_opt.py --cli ai\code-package\validation\code_cli.exe --src ai\code-package\validation\samples\opt_range.cpp --kdb ai\code-package\validation\knowledge\cpp.kdb --kind Function --name inside --span 3
```

期望：`tree_find` 命中 `Function inside line=4` → 范围 `4..6` → `tree_opt=ok line=4..6`、
`opt_stats folded=1`、`opt_range first=4 last=6`、退出 0。本次子智能体已用该命令实测通过
（输出与 §2.3 成功格式一致）；实测输出：`tree_match index=3 path=Module module/Function inside line=4 type=int` + `tree_opt=ok line=4..6 kind=Function name=inside` + `opt_stats folded=1 ...` + `opt_range first=4 last=6 skipped=0`

### 3.3 无命中

```powershell
python ai\code-package\tools\tree_opt.py --cli ai\code-package\validation\code_cli.exe --src ai\code-package\validation\samples\opt_range.cpp --kdb ai\code-package\validation\knowledge\cpp.kdb --kind Function --name zzz
```

期望：`tree_find` 输出 `tree_find=none` 且退出 1 → 工具输出 `tree_opt_error: no match kind=Function name=zzz`
与 `tree_find_cli exit=1 output=...` 两行，退出 1。`<!-- LEAD: 实测输出 -->`

## 4. 验证（Lead 集成填写）

```powershell
powershell -File ai/code-package/validation/build.ps1
powershell -File ai/code-package/validation/build_gen.ps1
powershell -File ai/code-package/validation/smoke.ps1
python ai/code-package/tools/capability_check.py
```

| 门禁 | 期望 | 实测 |
| --- | --- | --- |
| `build.ps1` / `build_gen.ps1` | 0 error / 0 warning（P78 无 C++ 改动） | **0 / 0；build_gen ok** |
| `smoke.ps1` | P77 基线 428 项零回归 + 新增 2 项（`tree opt tool ok`、`tree opt tool no match`）= 430，`fail=0` | **pass=430 fail=0** |
| 成功示例（§3.2） | 退出 0，输出含 `tree_opt=ok line=4..6` 与 `folded=1` | **PASS（opt_range.cpp/inside/span 3）** |
| 无命中示例（§3.3） | 退出 1，输出含 `tree_opt_error` | **PASS（zzz）** |
| `capability_check.py` | 不变：`capability=ok total=21 supported=20 partial=0 planned=1` | **实测一致** |

注：P78 无新增 capability 项（脚本是编排层，不扩展语言/优化能力）；`capability.json` 本轮不改。

注（集成风险）：`smoke.ps1` 现有两条 P78 断言用 `samples\tree_sample.cpp` + `--span 3`，按 §3.1，
该样例 `opt` 阶段会 parse error，拿不到 `tree_opt=ok`/`folded=1`。集成时需二选一：
改用 parser 可解析样例（如 `opt_range.cpp` 的 `Function inside` + `--span 3` → `line=4..6`、`folded=1`），
或把 `tree_sample.cpp` 函数体改成可折叠常量表达式并确认 tree 计数断言不回归（Lead 决策：采用选项 ①，smoke 成功用例已改用 `opt_range.cpp` 并实测通过）。

## 5. 限制（如实）

- **一键链只取匹配行起始**：`first` 固定为 `tree_find` 的第一条命中行；多命中（`--name` 为空、或
  contains 命中多个）时只处理第一个，不传 `CODE_TREE_FIND_MAX`，也不支持多函数批量/排除区间。
- **`span` 需手动给函数体长度**：P76 只记录节点起始 `(line, col)`，没有 `end_line/end_col`（P76 §5），
  无法自动推导函数体长度。`span` 过小会漏优化函数体后部，过大则会把紧随其后的代码也纳入区间（范围只按
  起始行过滤，见 P77 §6）。`span < 1`/非整数由 argparse 拒绝（退出码 2，不进入 CLI）；
  `first + span - 1` 溢出 `INT_MAX` 时输出 `tree_opt_error: range overflow ...`（退出 1）。
- **两套行号**：`tree_find` 的 `line` 来自 `CcodeTree` 扫描，`opt` 过滤的是 AST 节点 `line`；P77 已用
  `CODE_OPT_RANGE` + `opt_range` 回显验证“以 AST 为准”的过滤（P77 §5/§6），但脚本不做自动校正/映射。
  成功输出透传 `opt_range first=A last=B`（及 `skipped`）供人工核对；若两套行号偏差较大，可能出现
  “命中但 `folded=0`”的情况，需实测确认。
- **仅本地 CLI**：脚本用 `subprocess` 直接调本地可执行文件，不经过 shell、不查数据库
  （`code_tree_node`/`tree_stats`）、不生成 SQL；跨机器/远程序列化与 CI 容器需自行保证 `--cli`
  路径与执行权限。
- **`opt` 需源码可解析**：tree 扫描较宽松，`opt` 需要 parser 支持该语法；`tree_sample.cpp` 的
  class 语法即可让 `opt` 非 0 退出（见 §3.1 注意）。一键链是否成功取决于目标源码是否在 parser 子集内。
- **不产生优化产物**：工具不暴露 `opt` 的 `target/out` 参数，只透传 `opt_stats`/`opt_range`
  （`opt_rules` 不打印）；需要生成/落盘优化后代码时仍直接调 `opt`。
- **进程/编码**：单次 CLI 调用超时 120s，超时按失败处理；输出以 `text=True, errors='replace'`
  解码，非 UTF-8 字节可能显示为替换字符；仅使用 Python 3.8+ 标准库。

## 6. 下一轮建议（P79）

1. **`code_tree_node` 查询 CLI**：补 `tree_query`/`tree stat --db`（或 `tree_find --db`），让 tree→opt
   不依赖重新扫描源码，并可从库中直接给出行区间，减少两套行号误差。
2. **Pass 统计趋势**：把 `opt_stats`/`opt_range`/`skipped`/`rule_counts` 落库（`package_profile`
   追加列或新表），按轮次比较折叠率、跳过率与规则命中；`tree_opt.py` 可加 `--json` 输出便于入库。
3. **tree 语言增强**：JS 箭头函数、Go `var/const` 行、Python 装饰器/`async` 等（P71/P72 遗留清单），
   让 `tree_find` 能选中更多可优化单元；`span` 自动推导仍依赖 P76 §6 的 `end_line/end_col`。
4. **工具增强**：`--range`/`--target`/`--out`/`--json` 参数、多命中批量优化、`--span` 建议值。
5. **CLI 显式范围参数**：给 `opt` 增加 `--range first:last`（优先级高于环境变量，便于脚本/CI），
   消除进程级 `CODE_OPT_RANGE` 的清理负担（P77 §7 同建议）。

## 7. 版本（占位）

- 新增文件：`ai/code-package/tools/tree_opt.py`（本轮唯一代码产物；无 C++/CLI 改动）
- 文档：`doc/code-database/75-p78-tree-opt.md`（本文）
- smoke：P77 428 + 新增 2 项 → **实测 430/430 PASS**
- capability：不变（实测 `total=21 supported=20 planned=1`）
- commit：`Add tree to opt one-click script`
- tag：`code-package-p78`（占位）
