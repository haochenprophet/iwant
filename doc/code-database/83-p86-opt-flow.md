# 83 P86：tree_opt --rules 透传 + JS async 箭头 / Go 分组 var

> 前置：P78 `tree_opt.py`（[75-p78-tree-opt.md](75-p78-tree-opt.md)）、P80 tree 语言增强第一波
> （[77-p80-tree-lang-enhance.md](77-p80-tree-lang-enhance.md)）、P85 `opt` CLI `--rules/--range`
> （[82-p85-opt-cli.md](82-p85-opt-cli.md)）、P83 Constructor/Destructor
> （[80-p83-class-members.md](80-p83-class-members.md)）。
> 来源：P85 §7 第 1 条与第 3 条（[82-p85-opt-cli.md:249-260](82-p85-opt-cli.md)）、
> P80 §6 第 4 条（[77-p80-tree-lang-enhance.md:215-216](77-p80-tree-lang-enhance.md)）。
> 本轮补两段：`tree_opt.py` 增加 `--rules`（透传 `CODE_OPT_RULES`，输出 rules 摘要）；
> `code_tree` 识别 JS `async` 箭头、显式建模 Go `var/const ( ... )` 分组。
> 实现：treeopt-worker2（`ai/code-package/tools/tree_opt.py`）、tree-worker5
> （`src/code/code_tree.cpp/.h` + 两个新样例）；文档与 capability：doc-worker12；
> smoke、构建、回归与提交由 Lead 集成（实测数字见 §4）。
> 行号为 P86 改动后基线（`src/code/code_tree.cpp` 1,302 行、`tree_opt.py` 209 行）。

## 1. 背景：规则选择与两类语法仍未打通

### 1.1 tree_opt 仍只能选“行”，不能选“规则”

- P85 已把 `opt` 的规则/范围选择提升为 CLI 参数 `--rules=a,b` / `--range=F:L`，优先级 CLI > 环境变量，
  脚本/CI 不再需要“设 env → 跑 → 清 env”（[82-p85-opt-cli.md:9-10](82-p85-opt-cli.md)、
  [82-p85-opt-cli.md:59-70](82-p85-opt-cli.md)）。
- 但 P78 的 `tree_opt.py` 仍是旧形态：参数只有 `--cli/--src/--kdb/--kind/--name/--span`
  （[75-p78-tree-opt.md:32-39](75-p78-tree-opt.md)）；调 `opt` 时只设置 `CODE_OPT_RANGE`
  （[75-p78-tree-opt.md:50](75-p78-tree-opt.md)），没有规则入口；成功输出只透传
  `opt_stats`/`opt_range` 两个前缀，`opt_rules` 被过滤（[75-p78-tree-opt.md:54-55](75-p78-tree-opt.md)）。
- 于是“只优化某个 tree 节点 + 只开某规则集”仍要人工 `export CODE_OPT_RULES`，跑完再清理——
  正是 P85 在 CLI 层消除、但在编排层又出现的环境变量负担。P85 §7 第 1 条已把
  “`tree_opt.py` 透传 `--rules`”列为下一轮（[82-p85-opt-cli.md:249-252](82-p85-opt-cli.md)）。

### 1.2 JS async 箭头未建模

- P80 的 `is_js_arrow()` 只接受 `const|let|var <name> = ( params ) =>` 或 `= param =>`
  （P80 基线见 [77-p80-tree-lang-enhance.md:49-54](77-p80-tree-lang-enhance.md)）；
  JS 画像把 `async` 列在 `modifier_words`（`src/code/code_tree.cpp:286`）。
- `const fetchData = async (url) => {...}` 在 `=` 后先遇到 `async`，`is_js_arrow()` 返回 false，
  回落到“类型词 + 名字”的旧变量分支，产出 `Variable fetchData : const`，没有 Function 节点。
- 基线实测（P85 构建的 `code_cli.exe`，样例内容同 `tree_async.js`）：
  `tree_items=3 tree_functions=0 tree_variables=2`；`tree_find ... Function fetchData` 选不中，
  `tree_opt.py` 也无法把 async 箭头当作行范围目标。

### 1.3 Go 分组 var/const 未建模

- P80 的 Go 分支只支持单名 `var|const name [type] [= value]`
  （[77-p80-tree-lang-enhance.md:64-82](77-p80-tree-lang-enhance.md)）；`var (` 的 `(` 不是 identifier，
  该分支空转，没有分组上下文。
- 分组内的 `count int`/`name string` 只是被后面的 “name type” 回退规则**偶然**接住；`)` 与后续
  `func` 全靠宽松启发式。带显式类型 + `=` 值的行（如 `const ( name string = "x" )`）会得到错节点
  `Variable string : name`（基线实测），分组语义不可依赖，也无法区分“分组结束”与普通括号。

### 1.4 目标

不改 parser/opt/gen 语义；`tree_opt.py` 增加 `--rules` 并回显规则摘要；`code_tree` 增加 JS `async`
箭头与 Go 分组建模；P85 的 451 项 smoke 零回归 + 4 项新增（见 §4）。

## 2. 设计

### 2.1 tree_opt.py 的 `--rules`（treeopt-worker2）

| 参数 | 必填 | 作用 |
| --- | --- | --- |
| `--rules R1,R2,...` | 否 | 逗号分隔的规则名列表，经 `CODE_OPT_RULES` 传给子进程 `opt`；默认不给 = 全部规则（`rules=all`） |

- **规范化**：`_rules_text()`（`ai/code-package/tools/tree_opt.py:120-127`）按逗号切分、去首尾空白、
  丢弃空段，拼回连续列表；`--rules ""` / `--rules ","` 为空列表 → argparse 报错退出 2。
- **传递方式**：只改子进程环境——`env["CODE_OPT_RULES"] = args.rules`
  （`tree_opt.py:173-185`）；调用形状仍是 `[cli,'opt',src,kdb]`（`:185`），不占 `opt` 的
  argv[6]/argv[7]，也不依赖 P85 的 `--rules=` 位置，兼容面最大。
- **默认（不给 `--rules`）**：同时**删除**继承的 `CODE_OPT_RULES` / `CODE_OPT_RULE_FILE`
  （`tree_opt.py:181-184`），保证摘要里的 `rules=all` 与 `opt` 实际行为一致；P78 是原样继承父进程
  环境（行为变化见 §4.4）。
- **输出**：成功行 `tree_opt=ok line=A..B kind=.. name=.. rules=<列表|all>`
  （`tree_opt.py:200-201`）；`KEEP_OPT_PREFIXES` 增加 `opt_rules`（`:53`），成功时把 `opt_rules`
  行一并透传（`:202-204`），可直接看到每条规则命中的计数。
- **失败**：`opt` 退出非 0 时，`tree_opt_error` 行追加首条 CLI 错误文本
  （`_first_error()`，`:83-89`；拼装 `:188-195`），例如
  `tree_opt_error: opt failed exit=1 range=4:6: Error:unknown opt rule:bogus`；
  未知规则名由 `opt` 自己校验（不在脚本里维护规则表）。
- **不变**：`tree_find` 命中解析、`span` 行范围、`INT_MAX` 溢出保护、超时/找不到 CLI/无命中的
  错误前缀与退出码，全部沿用 P78（[75-p78-tree-opt.md:41-59](75-p78-tree-opt.md)）。

### 2.2 JS async 箭头（tree-worker5）

- `is_js_arrow()` 增加 `CodeLangProfile &p` 形参（`src/code/code_tree.h:73-74`；
  `src/code/code_tree.cpp:86-147`），在 `=` 之后、参数之前跳过 `modifier_words` 中的词
  （JS 画像的 `async` 在列，`code_tree.cpp:286`）：
  - 仅当 modifier 的下一 token 是 `(` 或 identifier 时才跳过（`code_tree.cpp:104-119`），
    因此 `= async (url) =>`、`= async x =>` 都能命中；`= async` 后没有参数/箭头则返回 false，
    整体回落旧变量分支，不把普通赋值误判成函数。
  - 参数与节点沿用 P80：括号参数复用 `parse_params()`，单参建一个 `Parameter`；
    节点仍是 `Function`、`type="arrow"`、line/col 取 `const/let/var`；body 首 token 为 `{`
    时才以 pending 挂函数体 scope，表达式 body 只跳过 token（`code_tree.cpp:609-621`）。
- **兼容**：非 async 箭头、`const x = 1`、class 方法、`function plain()` 输出不变；
  `async function f()` 仍走既有 function 分支（modifier 在 `code_tree.cpp:553-554` 统一跳过），
  记为 `Function`（type=`function`，本轮不额外标记 async）。

### 2.3 Go 分组 var/const（tree-worker5）

- `build_braces()` 增加局部 `go_group` 深度（`src/code/code_tree.cpp:494`）；`var`/`const` 分支检查
  下一个非注释 token：若是 `(` → `go_group=1`、循环下标停在 `(`、不建函数也不推 scope
  （`code_tree.cpp:660-669`）。
- 分组括号：循环顶部在 `go_group>0` 时把 `(`/`)` 当声明括号跳过并维护深度
  （`code_tree.cpp:504-510`），初始化器里的嵌套括号不会破坏配对；`go_group` 归零后恢复正常扫描，
  后续 `func`/class 节点照常识别。
- 分组内每行仍用已有 name_first 规则建节点：`count int` / `name string` →
  `Variable <name> : <type>`（“name type”分支，`code_tree.cpp:704-717`）；`f func(int) int`
  这类字段在分组内保持 `Variable`、不会被默认分支当成函数（`:752-762`、`:772-782`）。
- 非分组单名声明 `var count int = 3` 的构建路径不变（`code_tree.cpp:653-702`）。

### 2.4 内部结构

| 位置 | 改动 | 作用 |
| --- | --- | --- |
| `ai/code-package/tools/tree_opt.py:53` | `KEEP_OPT_PREFIXES` 增加 `opt_rules` | 成功时透传规则计数 |
| `tree_opt.py:83-89` | 新增 `_first_error()` | 失败信息带出 `Error:unknown opt rule:...` |
| `tree_opt.py:120-127` | 新增 `_rules_text()` | `--rules` 规范化（去空白、拒空列表） |
| `tree_opt.py:143-145` | 新增 `--rules` 参数 | 仅脚本层，不改 CLI 动作表 |
| `tree_opt.py:173-185` | 子进程 env 处理 | 设置/清理 `CODE_OPT_RULES`、`CODE_OPT_RULE_FILE` |
| `tree_opt.py:188-204` | 错误与成功输出 | 错误附首条 CLI error；摘要加 `rules=`，透传 `opt_rules` |
| `src/code/code_tree.h:73-74` | `is_js_arrow()` 加 profile 形参 | 能按画像跳过 `async` 等 modifier |
| `src/code/code_tree.cpp:84-147` | `is_js_arrow()` 跳过 `=` 后的 modifier | JS async 箭头识别 |
| `code_tree.cpp:494`、`:504-510`、`:660-669` | `go_group` 深度与分组进入/括号跳过 | Go `var/const ( ... )` 上下文 |
| `code_tree.cpp:752-782` | 分组内字段不再被当函数 | `f func(...)` 等保持 Variable |

## 3. 样例与预期节点

新增两个样例（`ai/code-package/validation/samples/`，tree-worker5）。

`tree_async.js`（4 行）：

```javascript
const fetchData = async (url) => {
	return url;
};
const inc = async x => x + 1;
```

`tree_go_group.go`（10 行）：

```go
package main

var (
	count int
	name string
)

func total(a int, b int) int {
	return a + b
}
```

| 样例 | P85 基线（旧 exe 实测） | P86 期望 |
| --- | --- | --- |
| `tree_async.js` | `tree_items=3 tree_functions=0 tree_variables=2`；`fetchData`/`inc` 都是 `Variable : const`，`tree_find Function` 选不中 | `Function fetchData : arrow`（Parameter url）、`Function inc : arrow`（Parameter x）；`tree_items=5 tree_functions=2 tree_variables=0 tree_parameters=2` <!-- LEAD: 实测 --> |
| `tree_go_group.go` | `tree_items=6 tree_variables=2 tree_functions=1 tree_parameters=2`（靠 name-type 回退偶然命中，无分组上下文） | 节点集合不变：`Variable count : int`、`Variable name : string`、`Function total : func`（Parameter a/b）；由 `go_group` 上下文显式产出 <!-- LEAD: 实测 --> |

命令（在仓库根执行；`code_cli.exe`、`samples/`、`knowledge/` 位于
`ai\code-package\validation\`）：

```powershell
$here = 'ai\code-package\validation'
$cli  = Join-Path $here 'code_cli.exe'
$kdb  = Join-Path $here 'knowledge\cpp.kdb'
& $cli tree (Join-Path $here 'samples\tree_async.js') $kdb
& $cli tree (Join-Path $here 'samples\tree_go_group.go') $kdb
& $cli tree_find (Join-Path $here 'samples\tree_async.js') $kdb Function fetchData
```

smoke 断言（`ai/code-package/validation/smoke.ps1`，P86 新增 4 项，当前位于 `:1095-1102`）：
`tree opt rules`、`tree opt constructor`、`tree js async arrow`（要求 `tree_functions=2`）、
`tree go grouped var`（要求 `Variable count : int`、`Variable name : string`、`Function total`）。

## 4. 使用与验证（Lead 集成填写）

### 4.1 命令

```powershell
$here = 'ai\code-package\validation'
$cli  = Join-Path $here 'code_cli.exe'
$kdb  = Join-Path $here 'knowledge\cpp.kdb'
$tool = 'ai\code-package\tools\tree_opt.py'

# 规则集 + 行范围：只开 const_fold，只优化 inside 函数
python $tool --cli $cli --src (Join-Path $here 'samples\opt_range.cpp') --kdb $kdb `
  --kind Function --name inside --span 3 --rules const_fold

# Constructor 目标（P83/P86 节点 + P86 的 tree opt constructor 断言）
python $tool --cli $cli --src (Join-Path $here 'samples\tree_ctor.cpp') --kdb $kdb `
  --kind Constructor --name Widget --span 3

# 非法规则名：由 opt 报错并透传
python $tool --cli $cli --src (Join-Path $here 'samples\opt_range.cpp') --kdb $kdb `
  --kind Function --name inside --span 3 --rules bogus
```

### 4.2 期望输出（格式；P86 实测数字由 Lead 填）

```text
tree_match index=3 path=Module module/Function inside line=4 type=int
tree_opt=ok line=4..6 kind=Function name=inside rules=const_fold
opt_stats folded=1 if_removed=0 identities=0 dead_removed=0 nodes_before=13 nodes_after=11 parse_errors=0
opt_rules const_fold=1 unary_fold=0 mul_one=0 add_zero=0 mul_zero=0 if_const=0 while_zero=0 dead_after_term=0
opt_range first=4 last=6 skipped=0
```

```text
tree_opt_error: opt failed exit=1 range=4:6: Error:unknown opt rule:bogus
tree_opt_cli exit=1 output=Error:unknown opt rule:bogus
```

> 上述两段是 doc-worker12 用 P86 版 `tree_opt.py` + **P85 构建的** `code_cli.exe` 自测的结果；
> P86 重新构建后应一致（`rules=`/`opt_rules`/首条 error 文本为脚本层行为，不依赖 C++ 改动）。
> Lead 复核（P86 构建后）：`tree_opt` 输出与上述一致（`rules=const_fold`、`opt_rules const_fold=1 mul_one=0`、bogus → exit 1 + `unknown opt rule`）。

### 4.3 门禁

```powershell
powershell -File ai/code-package/validation/build.ps1
powershell -File ai/code-package/validation/build_gen.ps1
powershell -File ai/code-package/validation/smoke.ps1
python ai/code-package/tools/capability_check.py
```

| 门禁/断言 | 期望 | 实测 |
| --- | --- | --- |
| `build.ps1` / `build_gen.ps1` | 0 error / 0 warning（本轮改 `code_tree.h/.cpp`） | **0/0；build_gen ok** |
| `smoke.ps1` 全量 | P85 451 + 新增 4 = 455，`fail=0` | **pass=455 fail=0** |
| smoke `tree opt rules` | 退出 0，输出含 `tree_opt=ok line=4..6` 与 `rules=const_fold` | **PASS** |
| smoke `tree opt constructor` | `tree_ctor.cpp` + `Constructor Widget --span 3`，退出 0 且含 `tree_opt=ok` | **PASS** |
| smoke `tree js async arrow` | 退出 0，含 `Function fetchData`、`Function inc`、`tree_functions=2` | **PASS** |
| smoke `tree go grouped var` | 退出 0，含 `Variable count : int`、`Variable name : string`、`Function total` | **PASS** |
| 既有 tree 样例回归 | `tree_sample.js/go/rs/py/cpp`、`tree_arrow.js`、`tree_go_var.go` 统计零回归 | **PASS（SAME×11 逐字节）** |
| `capability_check.py` | `capability=ok total=25 supported=24 partial=0 planned=1` | **实测（doc-worker12）**：`capability=ok total=25 supported=24 partial=0 planned=1` |
| `json.load(capability.json)` | JSON 合法、items=25 | **实测（doc-worker12）**：`json=ok items=25` |
| `tree_languages_check.py` | 不变，`languages=8` | **实测（doc-worker12）**：`tree_languages_check=ok languages=8` |

本次（doc-worker12）capability 自测输出：

```text
json=ok items=25
capability=ok total=25 supported=24 partial=0 planned=1
```

### 4.4 兼容性

| 范围 | 影响 |
| --- | --- |
| `opt` 命令本身 | 不变：P85 的 `--rules/--range` 语义与位置未被本轮修改 |
| `tree_opt.py` 不给 `--rules` | 成功行新增 `rules=all`；且不再继承父进程 `CODE_OPT_RULES`/`CODE_OPT_RULE_FILE`（P78 会静默继承，属有意收紧，见 §2.1） |
| `tree_opt.py --rules` | 新增参数，只影响子进程环境；其余参数/输出前缀/退出码不变 |
| `tree`/`tree_find` 输出 | 结构、JSON `code_tree/1`、stats 字段顺序不变；async 箭头由 `Variable` 变 `Function`，Go 分组节点集合基本不变 |
| parser/opt/gen/scan | 本轮只改 `src/code/code_tree.h/.cpp`（独立扫描层），parser/opt/gen/scan 行为不变 |
| smoke | P85 451 + 新增 4 项 = 455（新增失败/回归风险主要在既有 tree 样例统计） |
| capability | 仍 25 条、24 supported / 1 planned；仅 `tree-languages` note 追加 `; JS async arrows, Go grouped var (P86)` |
| help 文本 | 不变：`help tree` 的 node kinds 已含 Function/Variable；本节不新增 kind |

## 5. 限制（如实）

- **`--rules` 只做透传，不做校验**：规则名合法性完全由 `opt` 的 `g_opt_rule_names` 判断
  （未知规则 → `Error:unknown opt rule:<name>`，退出非 0）；脚本不读取规则表/不提供 `--rule-file`，
  也不支持重复给 `--rules`（后者以最后一次为准，未做检测）。
- **规则选择与 P85 层的关系**：`tree_opt.py` 走环境变量（`CODE_OPT_RULES`），不是 P85 的
  `--rules=` argv 形式；两者效果相同，但脚本内固定 env 路径，无法在同一命令里再传 `--rules=` 给 `opt`。
  只给 `--range` 语义仍在脚本内部（`CODE_OPT_RANGE`），P85 CLI `--range` 未被使用。
- **未给 `--rules` 时规则环境被清空**：继承的 `CODE_OPT_RULES`/`CODE_OPT_RULE_FILE` 不再生效
  （P78 行为差异，见 §4.4）；需要“沿用环境”时请显式给 `--rules`。
- **JS async 仅识别“赋值前缀”形态**：只覆盖 `const|let|var <name> = async (params) =>` /
  `= async param =>`；`async function` / 对象方法 `async foo() {}` / class 方法 / 默认参数、解构、
  剩余参数、嵌套箭头、`=> ({...})` 对象体不保证建模；`await` 不做语义分析。
- **Go 分组仅 `var/const` 单名逐行**：无多名字 `var a, b int`、无类型推断（无显式类型时 type 记
  `var`/`const`）、不建模 `iota` 递推；分组内带 `=` 值的行仍受旧“类型词+名字/name type”回退影响，
  不保证 name/type/value 全部正确（基线 `const ( name string = "x" )` 实测会得到 `Variable string : name`，
  本轮不承诺修复）；嵌套分组只做括号配对，不建 `Group` 包装节点。
- **两套行号未校正**：`tree_find` 的 line 来自 tree 扫描，`opt` 过滤的是 AST 节点 line；
  `span` 仍由人工给（P76 无 end_line），tree_opt 不自动映射/校正（P78 限制延续）。
  `tree_async.js` 这类 JS 源码可被 tree 扫描，但 `opt` 的 parser 只覆盖其 C++/Python 子集，
  不能用 opt 优化 JS/Go 源码——本轮只扩展 tree 侧选择能力。
- **不产生优化产物、不落库**：tree_opt 仍不暴露 `target/out`，不调用 `opt_stats_import.py`/
  `opt_trend.py`，仍只是“tree_find → opt → 透传统计”的单次编排（P87 建议一体化）。
- **未做 sanitizer/跨平台回归**：只在 Windows + 本机 CLI 验证；无平台分支，POSIX 编译理论一致但未跑。

## 6. 下一轮建议（P87）

1. **`tree_opt` → `opt_stats_import` → `opt_trend` 一体化脚本**：一条命令完成“选节点 + 定规则 +
   跑 opt + 生成 `opt_run` SQL + 汇总趋势”，提供 `--sql`/`--json`/`--source` 参数；同时支持
   “同一源码、不同规则集/行范围”的批量对比，消除 P82/P84 的三步手工链路。
2. **Constructor/Destructor 行范围示例**：P83 节点与 P86 smoke 的 `tree opt constructor` 已打通
   Constructor 目标；下一轮补 `Destructor` 与类内成员函数的范围样例，评估“类生命周期函数局部优化”
   的折叠/恒等消除效果（P84 §7 第 2 条、P85 同建议）。
3. **`code_tree_node` 端到端 demo**：`tree` JSON → `tree_import.py` → `code_tree_node`/`tree_stats`
   SQL 查询模板 → 报告；在无 MySQL 实例的 CI 里用离线 SQL 文本校验（配合 P84 的
   `tree_query_sql_check.py`），形成“树入库 → 查询 → 优化候选”的闭环示例。
4. **可选小项**：`tree_opt --json` 输出；Go 分组多名字/`= value` 行补全与类型推断；
   JS async 方法/`async function` 类型标注；`stats()` 增加 `tree_async`/`tree_grouped` 计数
   （需同步 smoke/文档）；`help opt` 补 P85 的 `--rules/--range`（P85 遗留）。

## 7. 版本（占位）

- 改动文件：`src/code/code_tree.h`、`src/code/code_tree.cpp`（tree-worker5）；
  `ai/code-package/tools/tree_opt.py`（treeopt-worker2）；
  新增 `ai/code-package/validation/samples/tree_async.js`、`tree_go_group.go`
- 文档：`doc/code-database/83-p86-opt-flow.md`（本文，doc-worker12）
- capability：`ai/code-package/validation/capability.json` 的 `tree-languages` note 追加
  `; JS async arrows, Go grouped var (P86)`（不变更条目数，实测
  `capability=ok total=25 supported=24 partial=0 planned=1`）
- smoke：P85 451 + 新增 4 项 → **实测 455/455 PASS**
- build：**build.ps1 0/0；build_gen ok**
- commit：`Extend tree opt flow and code tree declarations`

- tag：`code-package-p86`

## 8. 并行执行（子智能体）

| 角色 | 任务 | 范围 |
| --- | --- | --- |
| treeopt-worker2 | `tree_opt.py --rules`、env 透传、rules 摘要、`opt_rules` 透传 | `ai/code-package/tools/tree_opt.py` |
| tree-worker5 | JS async 箭头、Go 分组 var/const、两个样例 | `src/code/code_tree.h/.cpp`、`samples/tree_async.js`、`samples/tree_go_group.go` |
| doc-worker12 | 本文档 + capability tree-languages note | `doc/code-database/83-p86-opt-flow.md`、`capability.json` |
| Lead | smoke 4 项、构建、回归、capability 复核、commit/push | `smoke.ps1`、构建门禁、git |

两路写域不重叠（`src/code` / `samples` 与 `tree_opt.py` 分离）；Lead 统一构建与回归。
