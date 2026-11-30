# 82 P85：opt CLI 参数 --rules/--range（优先于环境变量）

> 前置：P77 行范围 `CODE_OPT_RANGE`（[74-p77-opt-range.md](74-p77-opt-range.md)）、P61 规则入库与
> `opt_rules` 计数（[58-p61-opt-rules.md](58-p61-opt-rules.md)）、P78 `tree_opt.py`
> （[75-p78-tree-opt.md](75-p78-tree-opt.md)）、P84 趋势报告（[81-p84-opt-trend.md](81-p84-opt-trend.md)）。
> P77 §7 第 1 条（[74-p77-opt-range.md:187-188](74-p77-opt-range.md)）、P78 §6 第 5 条
> （[75-p78-tree-opt.md:190-192](75-p78-tree-opt.md)）、P84 §7 第 1 条
> （[81-p84-opt-trend.md:268-271](81-p84-opt-trend.md)）都把“给 `opt` 增加显式参数（优先级高于环境变量）”
> 列为下一轮建议。本轮补齐：`opt` 的第 6/7 个命令行参数接受 `--rules=a,b` / `--range=F:L`，
> 优先级 CLI > 环境变量，非法值报错。
> 实现：optcli-worker（`src/code/code_optimize.h/.cpp`、`src/code/code.h/.cpp`）；文档与 capability：
> doc-worker11；smoke、构建、回归与提交由 Lead 集成（实测数字见 §5）。

## 1. 背景：规则与范围只能靠环境变量，脚本/CI 组合不便

- `opt` 目前用法是 `opt <source> <kdb> [target] [out]`（`src/code/code.cpp:528-539` 的 `opt_cmd()`），
  两个“选择项”都从**进程环境**读取：
  - 规则集：`CODE_OPT_RULES`（逗号列表）/ `CODE_OPT_RULE_FILE`（JSON 规则文件），由
    `CcodeOptimize::load_rules()` 解析（`src/code/code_optimize.cpp:91-103`），规则名表
    `g_opt_rule_names` 在 `:42-45`（8 条）；
  - 行范围：`CODE_OPT_RANGE=first:last`，由 `optimize_file()` 开头读取（`code_optimize.cpp:407-420`），
    解析 helper `parse_opt_range()` 在 `:328-347`。
- 环境变量是**进程级**的：设置后影响同进程后续命令，脚本必须“设 → 跑 → 清”成对操作
  （P77 文档 §3.1/§6：[74-p77-opt-range.md:108-116](74-p77-opt-range.md)、
  [74-p77-opt-range.md:182](74-p77-opt-range.md)）；P78 的 `tree_opt.py` 为此专门复制环境、
  只给子进程设 `CODE_OPT_RANGE` 后再调 CLI（[75-p78-tree-opt.md:50](75-p78-tree-opt.md)）。
- 组合不便：同一脚本要对同一文件跑“默认 / 只 `const_fold` / 只 4:6 行”三组对比，现在要三设三清；
  CI 并行任务、同一 shell 里连续跑多组配置也容易串味。
- 规则集本身已有数据（`opt_rule` 表 + `opt_rules` 行，[58-p61-opt-rules.md:11-13](58-p61-opt-rules.md)），
  但 CLI 没有入口传参；P84 想做“同文件、不同规则集”的趋势对比
  （[81-p84-opt-trend.md:268-270](81-p84-opt-trend.md)）也卡在这里。
- 本轮**不改**规则/范围语义，只把“选择”从环境变量提升为显式参数，便于脚本/CI 组合。

## 2. 设计

### 2.1 命令行位置：固定第 6/7 个参数

选项放在 target/out 之后，即 `opt` 命令的 argv[6]/argv[7]：

| argv | 内容 | 必填 | 说明 |
| --- | --- | --- | --- |
| `[0]` | `code_cli.exe` | — | 可执行文件 |
| `[1]` | `opt` | 是 | 动作词 |
| `[2]` | `<source>` | 是 | 待优化源文件 |
| `[3]` | `<kdb>` | 是 | 语言知识库（未给时缺省 `code.kdb`，`src/code/code.cpp:764`） |
| `[4]` | `[target]` | 否 | 目标语言，如 `cpp`；空串 = 不生成代码 |
| `[5]` | `[out]` | 否 | target 的输出文件；若以 `--` 开头则按选项处理（`s_out` 清空，见下） |
| `[6]` | `[选项 1]` | 否 | `--rules=a,b` 或 `--range=F:L` |
| `[7]` | `[选项 2]` | 否 | 另一个选项 |

- 两个位置**各最多一个**选项，顺序可对调（两个都会依次解析）。
- 只接受 `=` 形式；`--rules a,b`（空格分隔）不识别。
- 兼容短写法：`opt <src> <kdb> cpp '--range=4:6'`——argv[5]（out 槽）以 `--` 开头时按第 1 个选项处理、
  清空 out（不写文件）；这样省掉空串占位，Windows PowerShell 5.1 下也有效
  （`code.cpp:731-736`；原因是 PS 5.1 调原生命令会丢掉空串参数，见 §6）。
- 严格位置写法（smoke 采用）：`opt <src> <kdb> cpp <out> '--rules=...' ['--range=...']`，
  选项落在 argv[6]/argv[7]。

### 2.2 `--rules=a,b`

- 逗号分隔的规则名列表，按内置 8 条规则校验（`g_opt_rule_names`）：`const_fold`、`unary_fold`、
  `mul_one`、`add_zero`、`mul_zero`、`if_const`、`while_zero`、`dead_after_term`。
- 成功：`enabled_rules` 被**整体替换**为列表内规则（`rules_explicit=1`、`cli_rules=1`），
  未列出的规则关闭；规则名精确匹配（大小写敏感），空规则名忽略（`parse_opt_rule_list()`，
  `code_optimize.cpp:60-89`）。
- 空列表 `--rules=` → `enabled_rules` 为空且“显式设置”，即**关闭全部规则**（可用作“只看解析/统计”）。
- 未知规则 → `Error:unknown opt rule:<name>`（沿用 P61 环境变量路径同一文本，`code_optimize.cpp:80`），
  `apply_cli_options()` 返回 -1，`opt` 退出非 0，不打印 `opt_stats`。
- 生效方式：`cli_rules=1` 时 `optimize_file()` 不再调用 `load_rules()`
  （`code_optimize.cpp:421-422`），`CODE_OPT_RULES` / `CODE_OPT_RULE_FILE` 都被忽略。

### 2.3 `--range=F:L`

- 复用 P77 的 `parse_opt_range()` 规则（`code_optimize.cpp:328-347`，`strtol`+`endptr`）：
  恰好一个 `:`；`1 ≤ F ≤ L`；拒绝 0、负数、溢出、非数字与多余字符
  （P77 规则见 [74-p77-opt-range.md:29-32](74-p77-opt-range.md)）。
- 成功：写入 `cli_range_first/cli_range_last`；`optimize_file()` 优先用它，**不再读** `CODE_OPT_RANGE`
  （`code_optimize.cpp:401-406`）；统计行仍是 `opt_range first=F last=L skipped=N`
  （`dump_stats()`，`:463-475`）。
- 非法（含空值 `--range=`）→ `Error:invalid CODE_OPT_RANGE:<值>`（沿用 P77 文本，smoke 断言
  `invalid CODE_OPT_RANGE`），返回 -1/退出非 0。
- 语义与 P77 完全一致（节点级过滤，`line<=0` 保守跳过并计入 `skipped`，`in_range()`，
  `code_optimize.cpp:172-177`），本轮不改。

### 2.4 内部结构

| 位置 | 改动 | 作用 |
| --- | --- | --- |
| `CcodeOptimize`（`src/code/code_optimize.h:30-33`） | 新增 `int cli_rules`、`int cli_range_first`、`int cli_range_last`、`std::string cli_rules_text`；`my_init()` 复位（`code_optimize.cpp:32-35`） | 标记 CLI 是否给了选项 + 原始 rules 文本 |
| `CcodeOptimize::apply_cli_options(const char *option)`（声明 `code_optimize.h:43`，实现 `code_optimize.cpp:349-388`） | 识别 `--rules=`/`--range=`；空串直接返回 0；未知选项打印 `Error:unknown opt option:<opt>` 返回 -1 | 单个选项的解析/校验/落字段 |
| `CcodeOptimize::optimize_file()`（`code_optimize.cpp:390-433`） | CLI 范围优先、不读 env（`:401-420`）；`cli_rules==0` 时才 `load_rules()`（`:421-422`） | 优先级落点 |
| `Ccode`（`src/code/code.h:69`） | 新增 `std::string s_extra`（`my_init()` 置空，`code.cpp:26`） | 存 argv[7]（argv[6] 复用 `s_style`） |
| `Ccode::opt_cmd()`（`code.cpp:528-539`） | 依次 `apply_cli_options(s_style)`、`apply_cli_options(s_extra)`，失败返回 -1 | 把 CLI 参数交给优化器 |
| `Ccode::deal_cmd()`（`code.cpp:723-739`） | `opt` 分支：取 `first_opt=argv[6]`、`second_opt=argv[7]`；若 argv[5] 以 `--` 开头，则把它当第 1 个选项、原 argv[6] 顺延为第 2 个，并清空 `s_out`；结果写入 `s_style`/`s_extra`（`gen` 的 style 分支不变，`code.cpp:722`） | 参数路由 + PS 5.1 空串兼容 |

说明：`s_style` 原本只给 `gen` 存 style（`code.cpp:456-474`）；对 `opt` 复用它存第 1 个选项，
`gen`/`verify`/`debug` 等命令不读 `s_extra`，行为不变。`cli_rules_text` 当前只记录原始 `--rules=`
文本（`:367`），供后续诊断/回显，暂未消费。

### 2.5 优先级与默认值

| 场景 | 规则集 | 行范围 |
| --- | --- | --- |
| 给了 CLI 选项 | `--rules` 生效；`CODE_OPT_RULES`/`CODE_OPT_RULE_FILE` 不读 | `--range` 生效；`CODE_OPT_RANGE` 不读 |
| 只有环境变量 | `CODE_OPT_RULES`；未设时 `CODE_OPT_RULE_FILE` | `CODE_OPT_RANGE` |
| 都没有 | 8 条规则全开（`rules_explicit=0` → `rule_on()` 恒真，`code_optimize.cpp:164-168`） | 全树（`range_first=0` → `in_range()` 恒真，`:172-177`） |

- 规则与范围**互相独立**：可以只给 `--rules`、只给 `--range`，或两个都给（各占一个参数位置）。
- CLI 覆盖的是“整组”：`--rules=const_fold` 表示**只开** `const_fold`，不是在环境变量基础上追加。

## 3. 使用示例

以下命令在仓库根 `E:\github\iwant` 执行；`code_cli.exe`、`samples/`、`knowledge/` 位于
`ai\code-package\validation\` 下。

```powershell
$here = 'ai\code-package\validation'
$cli  = Join-Path $here 'code_cli.exe'
$kdb  = Join-Path $here 'knowledge\cpp.kdb'
$out  = Join-Path $env:TEMP 'opt_p85_out.cpp'
```

### 3.1 行范围：`--range=4:6`

```powershell
# 严格位置：选项在 out 之后（argv[6]）
& $cli opt (Join-Path $here 'samples\opt_range.cpp') $kdb cpp $out '--range=4:6'
# 省 out 的短写法：argv[5] 以 -- 开头被当作选项，不写输出文件
& $cli opt (Join-Path $here 'samples\opt_range.cpp') $kdb cpp '--range=4:6'
# 两条都是：opt_stats folded=1 ... ; opt_range first=4 last=6 skipped=0
```

只优化 4..6 行（`inside` 函数内的 `4+5`）；第 1 行的 `2+3` 在范围外保持 `Binary`。
等价环境变量写法（P77）是 `$env:CODE_OPT_RANGE='4:6'`，但 CLI 参数不需要清理。

### 3.2 规则集：`--rules=const_fold`

```powershell
& $cli opt (Join-Path $here 'samples\optimize.cpp') $kdb cpp $out '--rules=const_fold'
& $cli opt (Join-Path $here 'samples\optimize.cpp') $kdb cpp '--rules=const_fold'
# 两条都是：opt_rules const_fold=1 ... mul_one=0 add_zero=0 if_const=0 ... ; opt_range first=0 last=0
```

只应用常量折叠，恒等运算/if 化简等全部关闭（`mul_one=0` 可用于断言“确实只开了 const_fold”）。
`--rules=const_fold,if_const` 为多规则；`--rules=` 为全关规则。

### 3.3 组合：两个选项各占一个位置

```powershell
# 严格位置（两个选项分别在 argv[6]/argv[7]）
& $cli opt (Join-Path $here 'samples\opt_range.cpp') $kdb cpp $out `
  '--rules=const_fold' '--range=4:6'
# 省 out 的短写法（argv[5]/argv[6]）
& $cli opt (Join-Path $here 'samples\opt_range.cpp') $kdb cpp `
  '--rules=const_fold' '--range=4:6'
# 都是：folded=1（范围内 4+5 折叠），opt_range first=4 last=6，其余规则计数为 0
```

两个位置对调同样有效。脚本里做“同文件多配置”对比时，不再需要反复设/清环境变量：

```powershell
foreach ($o in @('--rules=', '--rules=const_fold', '--rules=const_fold,mul_one')) {
  & $cli opt (Join-Path $here 'samples\optimize.cpp') $kdb cpp $out $o | Select-String 'opt_rules'
}
```

### 3.4 失败路径

```powershell
& $cli opt (Join-Path $here 'samples\opt_range.cpp') $kdb cpp $out '--range=abc'
# Error:invalid CODE_OPT_RANGE:abc ；退出码非 0（opt 在配置阶段失败，不打印 opt_stats）

& $cli opt (Join-Path $here 'samples\optimize.cpp') $kdb cpp $out '--rules=no_such_rule'
# Error:unknown opt rule:no_such_rule ；退出码非 0

& $cli opt (Join-Path $here 'samples\optimize.cpp') $kdb cpp $out '--bad-option'
# Error:unknown opt option:--bad-option ；退出码非 0
```

## 4. 兼容性

| 范围 | 影响 |
| --- | --- |
| 无参数 `opt`（默认） | 无变化：输出、统计行、退出码与 P84 相同；规则/范围仍按环境变量 |
| 环境变量 `CODE_OPT_RULES`/`CODE_OPT_RULE_FILE`/`CODE_OPT_RANGE` | 仍可用，优先级降为第二层；P61/P77 的断言不变 |
| `opt` 的第 6/7 个位置参数 | **行为变化**：以前被忽略（只有 `gen` 用 argv[6] 作 style），现在必须是 `--rules=`/`--range=`，否则 `Error:unknown opt option` + 退出非 0 |
| out 槽（argv[5]）以 `--` 开头 | 视为第 1 个选项并清空 `s_out`（不写文件）；代价是无法用 `opt` 生成以 `--` 开头的输出文件名 |
| `gen` | 不变：argv[6] 仍是 style（`0` / `1`，`code.cpp:456-474`） |
| `verify`/`debug`/`repair`/`tree`/`tree_find`/`scan` | 不变（路由不读新选项，`s_extra` 只为 opt 赋值） |
| 退出码 | 配置错误（未知选项/未知规则/非法范围）→ 非 0（`opt_cmd()` 返回 -1）；parse errors 语义不变（`run()`，`code_optimize.cpp:435-461`） |
| 统计行 | `opt_stats`/`opt_rules`/`opt_range`/`opt_target` 格式与字段顺序不变，无新增行 |
| help 文本 | `help opt` 仍是 `opt <source> <kdb> [target] [out]; rule pipeline`（`knowledge/help_text.kdb` 不在本轮范围，P86 建议补） |
| smoke | P84 基线 448 + 新增 3 项（`opt cli range`/`opt cli rules`/`opt cli invalid range`，`smoke.ps1:1087-1094`）= 451（实测见 §5） |
| capability | 仍 25 条、24 supported / 1 planned；`optimize` 条目的 note 追加 `; CLI --rules/--range (P85)` |

## 5. 验证（实测，Lead 填写）

```powershell
powershell -File ai/code-package/validation/build.ps1
powershell -File ai/code-package/validation/build_gen.ps1
powershell -File ai/code-package/validation/smoke.ps1
python ai/code-package/tools/capability_check.py
```

| 门禁/断言 | 期望 | 实测 |
| --- | --- | --- |
| `build.ps1` / `build_gen.ps1` | 0 error / 0 warning（本轮改 4 个 C++ 文件） | **0/0；build_gen ok** |
| `smoke.ps1` 全量 | P84 448 + 新增 3 = 451，`fail=0` | **pass=451 fail=0** |
| smoke `opt cli range`（`smoke.ps1:1088-1089`） | 退出 0、`opt_stats folded=1`、`opt_range first=4 last=6` | **PASS** |
| smoke `opt cli rules`（`smoke.ps1:1090-1091`） | 退出 0、`opt_rules const_fold=[1-9]` 且 `mul_one=0` | **PASS** |
| smoke `opt cli invalid range`（`smoke.ps1:1092-1094`） | 退出非 0、输出含 `invalid CODE_OPT_RANGE` | **PASS** |
| 无参数/环境变量回归 | P77 `opt range default/filter/invalid`、P84 统计类断言零回归 | **PASS（全量 451/451）** |
| `capability_check.py` | `capability=ok total=25 supported=24 partial=0 planned=1` | **实测（doc-worker11）**：`capability=ok total=25 supported=24 partial=0 planned=1` |
| `json.load(capability.json)` | JSON 合法、items=25 | **实测（doc-worker11）**：`json=ok items=25` |

本次（doc-worker11）自测输出：

```text
json=ok items=25
capability=ok total=25 supported=24 partial=0 planned=1
```

> smoke 三条断言用真实临时 `out` 路径（`smoke.ps1:1087-1094`），选项落在 argv[6]/argv[7]，
> 不依赖空串占位；Windows PowerShell 5.1 的空串问题由“argv[5] 以 `--` 开头按选项处理”的兼容路径
> （§2.1/§2.4）覆盖。

## 6. 限制（如实）

- **位置固定**：选项只能是 argv[6]/argv[7]（target/out 之后）；不支持
  `opt --range=4:6 <src> <kdb>` 这种前置式/getopt 风格，也不支持短选项与 `--rules a,b` 空格形式。
- **每个选项最多一次**：两个位置各一个选项；同一选项给两次时后一次覆盖前一次（不报错，未做重复检测），
  也没有 `--rules-file`、`--no-rule`、多段范围等扩展。
- **shell 空串差异**：本机只有 Windows PowerShell 5.1（`$PSVersionTable.PSVersion = 5.1.19041`），
  实测 `& exe ... ''` 会丢掉空串参数（`Run @('opt','src','kdb','cpp','','--range=4:6')` 实际只传
  6 个参数，`--range` 落到 argv[5]）。实现为此把“argv[5] 以 `--` 开头”也按选项处理（§2.1/§2.4），
  所以 `opt <src> <kdb> cpp '--range=4:6'` 在 PS 5.1 下可用；但 argv[4]（target）仍需真实值，
  不能同时省 target 与 out（cmd.exe 下可用 `""` 占位），输出文件名也不能以 `--` 开头。
- **只影响 `opt`**：`gen`/`verify`/`debug`/`repair` 没有规则/范围参数，行为不变；`tree_opt.py` 仍通过
  环境变量传范围（P86 建议透传 CLI 参数）。
- **范围语义仍是 P77 的近似**：按节点起始行判断，单区间；多区间、按函数名/符号选择、排除区间均未实现；
  范围上界不校验文件总行数。
- **规则集仍是代码内置 8 条**（P61）：`--rules` 只选择子集，不新增规则，也不读取 `opt_rule` 表；
  `CODE_OPT_RULE_FILE` 的 JSON 规则文件与 `--rules` 不能同时用（CLI 优先、文件被忽略）。
- **help 未更新**：`help opt` 数据行与 `knowledge/help_text.kdb` 不含新选项，用户需查本文档。
- **未做 sanitizer/跨平台回归**：只在 Windows + 本机 CLI 验证；无平台分支，POSIX 编译理论一致但未跑。

## 7. 下一轮建议（P86）

1. **`tree_opt.py` 透传 `--rules`/`--range`**：当前脚本复制环境、只设 `CODE_OPT_RANGE` 后调
   `[cli,'opt',src,kdb]`（[75-p78-tree-opt.md:50](75-p78-tree-opt.md)）；改为
   `[cli,'opt',src,kdb,target,out,'--rules=...','--range=...']`，就能去掉 env 清理，并可做
   “同一 tree 命中 + 不同规则集”的组合。
2. **Constructor/Destructor 行范围 opt**：P83 已让 parser/tree 产出构造/析构节点
   （[80-p83-class-members.md](80-p83-class-members.md) §2.1/§2.3），`tree_find --kind Constructor`
   已可命中；把类生命周期函数接入 `tree_opt.py` 的行范围流程（`--kind Constructor --span N`），
   验证“类内成员局部优化”（P84 §7 第 2 条同建议，[81-p84-opt-trend.md:271-274](81-p84-opt-trend.md)）。
3. **tree 语言增强第二波**：JS `async` 箭头函数、箭头默认/解构/剩余参数、Go 分组 `var ( ... )`
   与多名字声明（[80-p83-class-members.md:336-338](80-p83-class-members.md)、
   [77-p80-tree-lang-enhance.md:192-204](77-p80-tree-lang-enhance.md)、同文 `:215`），
   让 `tree_find` 能选中更多可优化单元。
4. **可选小项**：`help opt` 补 `--rules/--range` 并用 `opt_rule.enabled` 作为默认规则集（数据驱动）；
   smoke 增加“两个选项组合”一条；`opt_run` 增加 `rule_set_source` 列（env/cli）便于趋势对比；
   POSIX 编译回归。

## 8. 版本（占位）

- 改动文件：`src/code/code_optimize.h`、`src/code/code_optimize.cpp`、`src/code/code.h`、
  `src/code/code.cpp`（optcli-worker）
- 文档：`doc/code-database/82-p85-opt-cli.md`（本文，doc-worker11）
- capability：`ai/code-package/validation/capability.json` 的 `optimize` note 追加
  `; CLI --rules/--range (P85)`（不变更条目数，实测 `capability=ok total=25 supported=24 partial=0 planned=1`）
- smoke：P84 448 + 新增 3 项 → **实测 451/451 PASS**
- commit：`Add opt CLI rules and range options`
- tag：`code-package-p85`

## 9. 并行执行（子智能体）

| 角色 | 任务 | 范围 |
| --- | --- | --- |
| optcli-worker | `--rules`/`--range` 解析、优先级、CLI 路由 | `src/code/code_optimize.h/.cpp`、`src/code/code.h/.cpp` |
| doc-worker11 | 本文档 + capability optimize note | `doc/code-database/82-p85-opt-cli.md`、`capability.json` |
| Lead | smoke 断言、构建、回归、capability 复核、commit/push | `smoke.ps1`、构建门禁、git |

两路写域不重叠（src 与 doc/capability 分离）；Lead 统一构建与回归。
