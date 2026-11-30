# 74 P77：CODE_OPT_RANGE 行范围局部优化

> 前置：P76 CodeNode 源码位置（`73-p76-code-node-position.md`）。
> P76 只解决“节点在哪一行”，本轮把它接进优化器：`CODE_OPT_RANGE=first:last` 只对行区间内的节点应用规则，
> 区间外原样保留，用于“只优化某个函数/片段”。
> 实现：opt-worker2（`src/code/code_optimize.h/.cpp`、`samples/opt_range.cpp`）；文档与能力矩阵：doc-worker3；
> 构建、smoke、回归与提交由 Lead 集成（实测数字见 §5）。

## 1. 背景：有位置，但没有范围

- P76 已给 `CodeNode` 增加 `line/col`（`src/code/code_parser.h:11-18`，默认 0 = 无位置），parser 在节点创建点
  用当前 token 调用 `mark()`（`src/code/code_parser.cpp:75`），`parse` 输出 `ast_positioned`
  （`src/code/code_parser.cpp:850`）。位置语义是“节点起始 token 的 (line, col)（1-based）”，不是完整区间。
- 优化器仍对整棵 AST 跑三遍：`pass_algebraic` → `pass_control` → `pass_dead`
  （`src/code/code_optimize.cpp:161`、`:248`、`:276`），没有“只优化一段代码”的入口；
  `optimize_file` 解析后直接全树优化（`src/code/code_optimize.cpp:331-364`）。
- `tree_find` 能打印函数起始行：`tree_match index=.. path=.. line=.. type=..`（`src/code/code.cpp:611`），
  但该行号来自 `CcodeTree` 的独立扫描，与优化器 AST 不是同一棵树（P76 §5）。
  P77 用 AST 自身的 `line` 过滤，`tree_find` 行号只作为“范围从哪开始”的参考。

## 2. 设计与改动

### 2.1 环境变量 `CODE_OPT_RANGE=first:last`

- 在 `CcodeOptimize::optimize_file()` 开头解析（`src/code/code_optimize.cpp:331-352`，
  静态 helper `parse_opt_range`，`:310-329`）：在 `load_rules()`/lex/parse 之前，
  非法配置立即失败，不浪费后续工作。
- 未设置或为空串 → 范围禁用（`range_first=range_last=0`），行为与 P76 完全一致。
- 用 `strtol` + `endptr` 解析两段（不用 `atoi`），显式校验：
  - 必须恰好一个 `:`，两段非空、无多余字符；
  - `1 ≤ first ≤ last`，拒绝负数、0、越界/溢出；
  - 非法时打印 `Error:invalid CODE_OPT_RANGE:<值>` 并 `return -1`（CLI 退出码非 0）。
- 合法时记录 `range_first/range_last`，后续 Pass 依此过滤。

### 2.2 字段与 `in_range`

`CcodeOptimize`（`src/code/code_optimize.h`）新增：

| 字段/方法 | 作用 |
| --- | --- |
| `int range_first; int range_last;` | 当前行范围；0/0 = 禁用 |
| `int range_skipped;` | 范围启用时因无法定位（line≤0）而保守跳过的节点数 |
| `bool in_range(const CodeNode &n);` | 范围判断（`src/code/code_optimize.cpp:154-159`）：禁用 → true；启用 → `n.line > 0 && first ≤ n.line ≤ last` |

`my_init()`（`src/code/code_optimize.cpp:19-36`）将三个计数清零（每个 `CcodeOptimize` 实例独立）；
`optimize_file()` 每次开始也重置，进程内多次调用不串值（`:339-341`）。

### 2.3 三个 Pass 的范围 guard

- 三个 Pass 在递归之后对“当前节点应用规则”加 guard
  （`pass_algebraic :169-173`、`pass_control :254`、`pass_dead :282`）：
  `in_range(n)` 为假时原样返回（不折叠、不删 if/while、不删死代码）。
- guard 是**节点级**而非子树级：范围外容器内的范围内节点仍会被优化；反之亦然。
- 范围启用且 `n.line <= 0`（P76 的空/合成节点，如 `Empty`）：保守不优化；`range_skipped`
  只在首遍 `pass_algebraic` 计数（每节点一次，后两遍不重复计）。
- 规则开关（`CODE_OPT_RULES` / `CODE_OPT_RULE_FILE`）不变；范围是额外的第二道过滤，
  两者同时成立才会应用规则。

### 2.4 `opt_range` 统计行

`dump_stats()`（`src/code/code_optimize.cpp:394-406`，`opt_range` 行在 `:404`）在既有
`opt_stats` / `opt_rules` 之后**始终**多打印一行：

```text
opt_range first=0 last=0 skipped=0      # 未设范围（skipped 必为 0）
opt_range first=4 last=6 skipped=N      # CODE_OPT_RANGE=4:6（N 为未定位节点数，见 §5 实测）
```

既有统计行的格式、字段顺序与含义不变。

### 2.5 样例与期望输出

新增 `ai/code-package/validation/samples/opt_range.cpp`（行号从 1 起，实际文件用 Tab 缩进）：

```cpp
int outside = 2 + 3;        // line 1，范围外

// P77: only lines 4-6 may be optimized when CODE_OPT_RANGE=4:6
int inside(void)            // line 4，函数起始行
{                           // line 5
	int x = 4 + 5;          // line 6，范围内
	return x;               // line 7
}                           // line 8
```

| 场景 | 期望 |
| --- | --- |
| 未设 `CODE_OPT_RANGE` | `folded=2`（`2+3` 与 `4+5` 都折叠），`opt_range first=0 last=0` |
| `CODE_OPT_RANGE=4:6` | `folded=1`（只折叠范围内 `4+5`），`opt_range first=4 last=6`，范围外 `2+3` 保持为 `Binary`（`skipped` 见 §5 实测） |
| `CODE_OPT_RANGE=abc` | 退出码非 0，输出 `Error:invalid CODE_OPT_RANGE:abc` |

对应 smoke 断言（`ai/code-package/validation/smoke.ps1:1023-1032`）：
`opt range default`、`opt range filter`、`opt range invalid`。

## 3. 与 tree_find 联用：tree → range → opt

### 3.1 步骤（单函数样例，在仓库根 `E:\github\iwant` 执行）

```powershell
$here = 'ai\code-package\validation'
$cli  = Join-Path $here 'code_cli.exe'
$kdb  = Join-Path $here 'knowledge\cpp.kdb'
$src  = Join-Path $here 'samples\opt_range.cpp'

# 1) 找函数起始行：tree_match ... line=4 ...
& $cli tree_find $src $kdb Function inside

# 2) 范围下界取函数起始行（4），上界取到要优化的表达式所在行（6）：
#    行 1 的 2+3（范围外）保持 Binary，行 6 的 4+5（范围内）折叠
$env:CODE_OPT_RANGE = '4:6'
& $cli opt $src $kdb
# opt_stats folded=1 ... ; opt_range first=4 last=6

# 3) 清理（环境变量是进程级，不清理会污染后续命令/断言）
Remove-Item Env:CODE_OPT_RANGE
```

### 3.2 多函数：相邻命中行号算区间

```powershell
$lines = & $cli tree_find $src $kdb Function |
         Select-String 'line=(\d+)' |
         ForEach-Object { [int]$_.Matches[0].Groups[1].Value }
$env:CODE_OPT_RANGE = "$($lines[0]):$($lines[1] - 1)"   # 第一个函数，到第二个函数起始行前一行
& $cli opt $src $kdb
Remove-Item Env:CODE_OPT_RANGE
```

> 行号来自 `CcodeTree` 扫描，和 AST 行号可能不完全一致（P76 §5）；范围只用于筛选 AST 节点，
> 建议 `first` 不早于函数起始行、`last` 不晚于目标表达式所在行（上例 4:6），
> 并以输出中的 `opt_range` 行核对实际范围。

## 4. 兼容性

| 项 | 结论 |
| --- | --- |
| 未设 `CODE_OPT_RANGE`（默认） | `opt` 输出仅多一行 `opt_range first=0 last=0 skipped=0`；`opt_stats`/`opt_rules`/`opt_target` 与生成结果不变；规则计数不变 |
| 既有 `CODE_OPT_RULES` / `CODE_OPT_RULE_FILE` | 语义不变；范围是额外过滤，不替代规则开关 |
| `parse` / `tokenize` / `ast_*` | 不变（P77 不动 lexer/parser，`ast_nodes`/`ast_positioned`/`errors` 均不变） |
| `gen` / `verify` / `debug` | 不变（读优化后 AST；未设范围时 AST 与 P76 相同） |
| 退出码 | 正常 0；parse errors 语义不变；非法 `CODE_OPT_RANGE` → 非 0 且打印 `Error:invalid CODE_OPT_RANGE` |
| 既有断言 | P76 基线 425 项零回归；本轮新增 3 项（default/filter/invalid）→ 期望 428/428（实测见 §5） |
| 性能 | 每节点一次 O(1) 行号比较；Pass 遍历次数不变 |

## 5. 验证（build/smoke 实测由 Lead 填写）

```powershell
powershell -File ai/code-package/validation/build.ps1
powershell -File ai/code-package/validation/build_gen.ps1
powershell -File ai/code-package/validation/smoke.ps1
python ai/code-package/tools/capability_check.py
```

| 门禁 | 期望 | 实测 |
| --- | --- | --- |
| `build.ps1` | 0 error / 0 warning | **0 / 0** |
| `build_gen.ps1` | 生成动作表变体可编译 | **ok** |
| `smoke.ps1` | `fail=0`；P76 旧 425 项零回归 + 新增 3 项 | **pass=428 fail=0** |
| `opt_range.cpp` 默认 | `folded=2`、`opt_range first=0 last=0`（`skipped=0`，见实测） | **实测 folded=2、first=0 last=0、skipped=0** |
| `CODE_OPT_RANGE=4:6` | `folded=1`、`opt_range first=4 last=6`、范围外不变 | **实测 folded=1、first=4 last=6（范围外 2+3 保留）** |
| `CODE_OPT_RANGE=abc` | 退出非 0、`Error:invalid CODE_OPT_RANGE:abc` | **实测 exit 1、Error:invalid CODE_OPT_RANGE:abc** |
| `capability_check.py` | `capability=ok total=21 supported=20 partial=0 planned=1` | `capability=ok total=21 supported=20 partial=0 planned=1`（doc-worker3 自测） |

本次（doc-worker3）执行 `capability_check.py`：

```text
capability=ok total=21 supported=20 partial=0 planned=1
```

## 6. 限制（如实）

- **起始行近似**：只按节点起始 token 的行判断（P76 §5）；跨行表达式、参数列表可能被整体判在范围外或内，
  不做“子树必须同区间”的约束。
- **line=0 保守跳过**：空/合成节点在范围启用时不优化并计入 `skipped`；范围内若有此类节点，
  会少折叠/少删死代码。
- **只影响规则应用，不影响解析**：范围不改变 token/AST/`errors`，也不改变 `gen`/`verify`/`debug` 的输入结构；
  范围外代码原样保留。
- **行号来源不同**：`tree_find` 的 `line` 来自 `CcodeTree`，可能与源码行有偏差；实际命中以 `opt_range`
  与生成结果为准。
- **单一区间**：一次只支持一个 `[first,last]`；多区间、按函数名/符号选择、排除区间均未实现。
- **范围上界不校验文件总行数**：越界范围不报错，效果是范围内没有节点。
- **环境变量进程级**：设置后影响同一进程内后续命令；脚本必须清理（smoke 在断言间 `Remove-Item`）。
- **Python 分支未加回归**：Python AST 节点也有位置，但本轮样例与断言只覆盖 C++。

## 7. 下一轮建议（P78）

1. **tree→opt 一行式脚本固化**：`ai/code-package/tools/tree_opt.ps1`（函数名 → `tree_find` → 范围 → `opt`），
   或给 `opt` 增加 `--range first:last` 显式参数（优先级高于环境变量，便于脚本/CI）。
2. **`code_tree_node` 查询 CLI**：tree 数据已入库（`tree_stats` 视图、`package_profile.tree_*` 列），
   补 `tree_query`/`tree stat --db`，让 tree→opt 不依赖重新扫描源码。
3. **Pass 统计趋势**：`opt_range`/`skipped`/`rule_counts` 落库（`package_profile` 或新表），
   比较各轮折叠率、规则命中与跳过趋势。
4. **位置升级**：`end_line/end_col`（P76 §6），支持精确行区间与 tree→opt 自动映射。
5. **Python 范围过滤**：补 Python 分支的范围回归与位置完整性断言。

## 8. 版本（占位）

- commit：`Add optimizer line range filtering`
- tag：`code-package-p77`
- 能力矩阵：`optimize-range` → supported（sample=`samples/opt_range.cpp`，smoke=`opt range filter`）

## 9. 并行执行（子智能体）

| 角色 | 任务 | 范围 |
| --- | --- | --- |
| opt-worker2 | 范围解析 + `in_range` guard + `opt_range` 统计 + 样例 | `src/code/code_optimize.h/.cpp`、`samples/opt_range.cpp` |
| doc-worker3 | 本文档 + capability 升级 | `doc/code-database/74-p77-opt-range.md`、`capability.json` |
| Lead | smoke 断言、构建、回归、capability 复核、commit/push | `smoke.ps1`、构建门禁、git |
