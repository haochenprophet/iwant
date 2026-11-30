# 73 P76：CodeNode 源码位置（line/col）— 行范围优化前置

> 前置：P75 机器可读 help + tree 语言矩阵（`72-p75-help-json.md`）。
> 实现由 parser-worker 子智能体完成，Lead 集成验证（数字见 §4）。
> 本轮不新增 CLI 语义，只为 P77 的 `CODE_OPT_RANGE=first:last` 行范围局部优化补上“节点在哪一行”。

## 1. 背景：tree → opt 行范围缺少 AST 位置

- `tree_find` 已能按 kind/name 查到节点并打印行号：`tree_match index=.. path=.. line=.. type=..`
  （`src/code/code.cpp:608-613`）。行号来自 `CcodeTree` 的独立扫描（`CodeTreeItem.line`），
  与优化器使用的 AST **不是同一棵树**。
- 优化器 `CcodeOptimize` 直接解析出 `CcodeParser::root`（`src/code/code_optimize.cpp:284-300`），
  而节点 `CodeNode` 在 P75 基线只有 `kind/value/kids`（`src/code/code_parser.h:11-16`），没有 line/col，
  因此无法把 tree_find 的行号映射到优化节点，无法“只优化某个函数/行区间”。
- 词法 token 本身已有位置（`CodeToken.line/col`，`src/code/code_lexer.h:25-31`），位置在 parser 中被丢弃。
  P76 只做前置：**存下来 + 统计可定位节点**，不改优化行为。

## 2. 设计与改动（建议实现）

### 2.1 CodeNode 增加 line/col

- `CodeNode` 增加 `int line = 0; int col = 0;`（`src/code/code_parser.h:11-18`；默认 0 = 无位置），
  `kind/value/kids` 不变。
- 只有 parser 明确标记的节点 `line > 0`；P77 可据此对无位置节点采取保守策略。
- AST 结构、解析分支、序列化输出不变（`CodeNode` 不进 JSON/IR 文本，`gen`/`IR` 只读 kind/value/kids）；
  代价是 `sizeof(CodeNode)` 增大（每节点 +8 字节）。

### 2.2 parser mark()

- 新增私有 helper（`code_parser.h` 声明、`code_parser.cpp` 实现）：`void mark(CodeNode &n);`
  - 取 `peek()` 当前 token 的 line/col；token 为空（EOF/空节点）时不写，保持 0；
  - 只写 `n.line/n.col`（1-based），不推进 `pos`、不产生错误，因此 AST 结构不变。
- 在既有节点创建点调用，不新增解析分支（函数行号随手写微调，以函数名为准）：

| 节点 | 标记 token | 创建处 |
| --- | --- | --- |
| Program / root | 首 token | `parse_tokens` |
| Block | `{` | `parse_block` |
| If/While/For/DoWhile/Switch | 关键字 token | `parse_statement` |
| Return/Break/Continue | 关键字 token | `parse_statement` |
| VarDecl/FunctionDecl | 类型 token | `parse_statement` |
| Assign / ExprStmt | 语句首 token | `parse_statement` |
| Binary | 运算符 token | `parse_expression` |
| Unary | 运算符 token | `parse_primary` |
| Call / Index | 被调/被索引名字 token | `parse_postfix` |
| Param | 类型 token | `parse_function` |
| Number/String/Ident/Bool | 字面量 token | `parse_primary` |
| 空占位节点（`CodeNode()`） | 无 | 保持 0 |

- 表外补充：`ArraySize`/`Case`/`Default`/`For` 的 init/step 子语句等合成节点也在原创建点 `mark()`。
- Python 分支在 `parse_python_*` 的 def/if/while/for/return/赋值/表达式节点上同样调用 `mark()`。
- 语义约定：**位置 = 节点起始 token 的 (line, col)**，不是完整源码区间（见 §5）。

### 2.3 count_positioned

- 新增 `int CcodeParser::count_positioned(CodeNode &n);`（`code_parser.h` 声明），与 `count_nodes`
  相同的递归：统计 `line > 0` 的节点数。`count_nodes` 语义不变（`ast_nodes` 仍是节点总数）。

### 2.4 ast_positioned 统计

- `CcodeParser::dump()` / `parse_file()` 输出新增 `ast_positioned=N`（附加字段，紧邻既有
  `ast_nodes=.. errors=..` / `ast_stats` 输出；不改变既有字段与格式）。
- 用途：验证可定位覆盖率。`ast_positioned` 应接近 `ast_nodes`，差额来自空占位节点（`Empty`/缺省 kid）。
  样例实测：`parse samples\sample.cpp` → `ast_total=35 ast_positioned=35`；functions.cpp 22/22、
  py_good.py 50/50、空文件 0/1（空占位节点不计）。

### 2.5 capability 矩阵

`ai/code-package/validation/capability.json` 在 `tree-languages` 之后新增 planned 项：

```json
{"construct": "optimize-range", "status": "planned", "sample": "samples/optimize.cpp", "smoke": "", "note": "CODE_OPT_RANGE=first:last filtering; planned P77"}
```

位置能力并入既有 `code-tree`/`optimize` 项，本轮不新增 supported 项；P77 完成范围过滤后再评估升级。

## 3. 兼容性

| 项 | 结论 |
| --- | --- |
| AST 结构 | `kind/value/kids` 与解析分支不变；错误信息、退出码不变 |
| `parse` 输出 | 仅新增 `ast_positioned=N` 附加字段，既有 `ast_stats`/`ast_nodes`/`ast_total` 不变 |
| `gen` 输出 | 不变（不读 line/col） |
| `opt` 输出 | 不变（`opt_stats`/`opt_rules`/`opt_target` 不加字段；P76 不做范围过滤） |
| 既有断言 | P75 基线 424 项零回归；本轮新增 1 项（`parse ast positioned`），总计 **425/425** |
| 内存 | 每节点 +8 字节，样例/扫描规模下可忽略 |

## 4. 验证（Lead 实测填写）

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
| `smoke.ps1` | `fail=0`；P75 旧 424 项零回归 | **pass=425 fail=0** |
| `parse` 位置统计 | `ast_positioned` ≥ 1 且接近 `ast_nodes` | **35 / 35**（sample.cpp） |
| `parse ast positioned` 断言 | 通过（`smoke.ps1` 末段） | **PASS** |
| `gen`/`opt` 输出 | 与 P75 基线一致（无新增字段） | **一致**（仅 ast 行追加 ast_positioned；gen/opt 输出不变） |
| `capability_check.py` | ok，planned +1 | 见下方本次执行结果 |

本次（子智能体）执行 capability_check：

```text
capability=ok total=21 supported=19 partial=0 planned=2
```

## 5. 限制（如实）

- **位置是 token 近似**：只记录节点起始 token 的 line/col（1-based），不记录结束位置、长度或字节偏移；
  P77 的行范围判断只能按“起始行”做。
- **多行表达式简化**：`Binary` 取运算符所在行（如 `a +` 换行 `b` 时记在 `+` 行），`Assign`/`Call` 取语句/名字
  首 token；括号换行时父节点行号不等于表达式首字符行。跨行节点的区间语义留给 P77 明确
  （建议：节点 line 落在区间即处理，不强制子树同区间）。
- **宏/预处理不展开**：lexer/parser 无预处理阶段，C-like 的 `#` 行会变成 `code_error` token
  （`src/code/code_lexer.cpp:189-199`），含宏的源码本身可能解析失败，因此不存在“宏展开后的节点位置”。
- **空/合成节点**（`CodeNode()` 占位、`Empty`）line=0，不计入 `ast_positioned`；P77 对 line=0 节点需保守处理
  （建议：不优化并计入 skipped）。
- **两套行号来源不同**：`CcodeTree` 与 `CcodeParser` 各自扫描；打通 tree→opt 时须以 AST 行号为准做过滤，
  tree_find 行号只作为“函数起始行”参考。

## 6. 下一轮建议（P77 / P78）

### P77：`CODE_OPT_RANGE` 范围过滤（capability `optimize-range` 转 supported 候选）

1. `CcodeOptimize` 读 `CODE_OPT_RANGE=first:last`：`strtol/strtoull` + `endptr` + 显式范围校验
   （`1 ≤ first ≤ last`，拒绝负数/溢出/格式错误），非法时 `Error:invalid CODE_OPT_RANGE=...` 退出 1。
2. 规则入口统一做范围 guard：仅对 `line` 落在 `[first,last]` 的节点应用规则，范围外节点原样保留；
   `line=0` 节点保守处理（不优化、计入 skipped）。
3. `dump_stats` 增加 `opt_range first=.. last=.. skipped=..` 一行（与 `opt_stats`/`opt_rules` 同风格）；
   未设置范围时行为与 P76/P75 完全一致（零回归）。
4. tree→opt 一行式脚本（P77 需补 `samples/opt_range.cpp` 双函数样例）：

   ```powershell
   $lines = & $cli tree_find samples\opt_range.cpp knowledge\cpp.kdb Function |
            Select-String 'line=(\d+)' | ForEach-Object { [int]$_.Matches[0].Groups[1].Value }
   $env:CODE_OPT_RANGE = "$($lines[0]):$($lines[1] - 1)"
   & $cli opt samples\opt_range.cpp knowledge\cpp.kdb
   ```

5. 新增 smoke 断言：`opt range ok`（范围内规则生效、范围外不变）、`opt range invalid`（非法范围退出 1）。
6. `capability.json` 的 `optimize-range` 升级为 supported（sample=新样例、smoke=新标签）。

### P78（可选）

- 位置升级为 `line/col + end_line/end_col`（节点区间），支持真正的行区间过滤与 tree→opt 精确映射；
- `opt_range`/位置覆盖率统计写入 `package_profile`（复用 tree 统计列）或新增视图；
- Python 分支补范围过滤回归与位置完整性断言。

## 7. 版本

- commit：`Add line and column to CodeNode`
- tag：`code-package-p76`
