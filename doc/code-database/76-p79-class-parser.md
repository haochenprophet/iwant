# 76 P79：C-like parser 支持 class/struct/union 声明

> 前置：P78 `tree_opt.py`（[75-p78-tree-opt.md](75-p78-tree-opt.md)）、P77 行范围过滤
> （[74-p77-opt-range.md](74-p77-opt-range.md)）、P76 CodeNode 位置（[73-p76-code-node-position.md](73-p76-code-node-position.md)）。
> P78 暴露的缺口：`tree` 能选中 `tree_sample.cpp` 里的 `Function add`，但 `opt` 阶段 parser 解析不了
> `class Demo`，一键链以 `tree_opt_error: opt failed exit=22` 失败。P79 只补 parser 的类声明语法，
> 不改 tree/opt/gen 规则与 CLI 语法。
> 实现：parser-worker2（`src/code/code_parser.h`、`src/code/code_parser.cpp`，只改这两个文件）；
> 文档：doc-worker5；构建、smoke、回归由 Lead 集成（实测数字见 §4 占位）。

## 1. 背景：tree_opt 在 tree_sample.cpp 失败

- P78 的一键链是 `tree_find` → 解析 `line=` → 设 `CODE_OPT_RANGE` → `opt`。其中 `opt` 内部用
  `CcodeLexer` + `CcodeParser` 重新解析源码（`src/code/code_optimize.cpp:354-363`）；解析失败时
  `run()` 把解析错误数直接当退出码返回（`src/code/code_optimize.cpp:371-374`）。
- `samples/tree_sample.cpp`（`ai/code-package/validation/samples/tree_sample.cpp:1-10`）是
  `class Demo { public: ... };` 形式；P78 时 `parse_statement()`（改动前 `src/code/code_parser.cpp:84-297`，
  现为 `:84-301`）只覆盖
  `{`/`;`/if/while/for/do/switch/return/break/continue/类型声明/赋值/表达式，没有 class/struct/union
  分支；P79 在 `src/code/code_parser.cpp:92-95` 补入口、`:308-378` 实现 `parse_class()`。
- 后果（P78 基线：75 §3.1 已记录，P79 改动前本机 `code_cli` 复核）：
  - `parse tree_sample.cpp` 首条错误为 `error:2:7 expected ';' after expression (near 'Demo')`，
    输出 `ast_nodes=26 errors=22`，退出 1（错误数经 `parse_cmd` 映射为退出码，`src/code/code.cpp:380-387`）；
  - `opt tree_sample.cpp` 输出 `opt_stats ... parse_errors=22`，退出 22；
  - `tree_opt.py` 因此打印 `tree_opt_error: opt failed exit=22 range=5:7`（75 §3.1）。
- **tree 与 parser 是两套解析**：`Ccode_tree` 独立扫描、支持 8 种语言、类/结构体等词表齐全
  （`src/code/code_tree.cpp:203-211`），所以 `tree_find` 能命中 `Function add line=5`；parser 只是
  C-like 子集。P78 失败根因是 parser 语法面缺口，不是 tree 扫描或 `CODE_OPT_RANGE` 的问题。
- P79 目标：让 parser 接受 class/struct/union 声明，使 `tree_sample.cpp` 的 `parse`/`opt`/`tree_opt`
  链路跑通；不承诺类代码生成，也不改优化规则。

## 2. 设计

### 2.1 识别入口

- `parse_statement()` 开头在既有 `{` → `parse_block()`、`;` → `Empty` 之后，新增 class/struct/union
  判定（`src/code/code_parser.cpp:92-95`）→ 调用新增私有方法 `CodeNode parse_class();`
  （声明加在 `src/code/code_parser.h:52`，实现加在 `src/code/code_parser.cpp:303-378`）。
- 匹配按 token **文本**，不要求 `code_keyword`：`cpp.kdb` 只登记 20 个关键字
  `int/char/if/else/while/for/break/continue/return/true/false/void/long/short/float/double/bool/do/switch/case/default`
  （`ai/code-package/validation/knowledge/cpp.kdb:3-37`），没有 class/struct/union/public/private/protected，
  lexer 因此把它们归为 `code_identifier`（`src/code/code_lexer.cpp:151`）。只认 keyword 会识别不到 C++ 样例，
  所以“keyword 或 identifier 文本均可”是必要设计。
- 其他语句分支、Python 分支（`parse_python*`）与解析入口 `parse_tokens()` 不改。

### 2.2 parse_class 语法

```text
ClassDecl    := ('class' | 'struct' | 'union') [identifier] [':' base-list] '{' class-body '}' [';']
class-body   := { access-label | ';' | ClassDecl | statement }
access-label := ('public' | 'private' | 'protected') ':'
```

- 消费 class/struct/union 关键字；`n.kind = "ClassDecl"`、`n.value = 关键字`，`this->mark(n)` 记关键字
  位置（沿用 P76 语义：节点起始 token 的 1-based line/col；`:313-317`）。EOF 入口返回 `Empty`。
- 可选类名：下一个 token 是 `code_identifier` 时消费并追加到 `n.value`（保留关键字，如 `class Demo`；
  匿名类只留关键字），类名不进入独立节点（`:318-324`）。
- 可选基类：紧邻 `:` 时逐 token 跳到 `{`，不建节点、不记录继承关系（`:325-333`，见 §5）。
- 要求 `{`；缺失 → `error("expected '{' after class declaration")` + `n.kind = "Error"`
  （`:334-339`），避免把源码剩余部分误当类体吞掉。
- 类体循环到 `}`（`:340-374`）：
  - 嵌套 class/struct/union：递归 `parse_class()` 作为 kid（支持嵌套类型，`:346-350`）；
  - 访问标签 `public:`/`private:`/`protected:`：消费标签后必须跟 `:`（缺 `:` →
    `error("expected ':' after access label")`），只跳过不建节点（`:351-359`）；
  - 孤立 `;`：跳过（`:360-363`）；
  - 其他：调用既有 `parse_statement()` 作为 kid —— 成员函数复用 FunctionDecl 分支
    （`int add(int a, int b) { ... }`，`src/code/code_parser.cpp:245-259`），字段复用 VarDecl 分支
    （`int count;`，`src/code/code_parser.cpp:260-282`）；
  - 死循环防护：每轮必须推进 `pos`；未推进则 `error("unexpected token in class body")` + `pos++`，
    保证坏输入也能结束（`:368-372`）；沿用 `errors > 20` 截断（`:373`）。
- 类体读到 `}` 后消费；缺失则 `error("expected '}' after class body")` + `n.kind = "Error"`；紧邻的
  `;`（`class A { ... };`）可选消费（`:375-376`）。EOF 先到不会无限循环，与既有
  `parse_block`/`parse_tokens` 的 `errors > 20` 截断一致（`:389`、`:579`）。

### 2.3 ClassDecl 节点

| CodeNode 字段 | 值 |
| --- | --- |
| `kind` | `ClassDecl` |
| `value` | 关键字 + 可选类名，如 `class Demo`（匿名类为 `class`） |
| `kids` | 成员节点：FunctionDecl/VarDecl/嵌套 ClassDecl 等 |
| `line/col` | class/struct/union 关键字 token 的位置 |

- 节点经 `dump_node()` 以 `ClassDecl class Demo` 形式出现在 AST 打印中，smoke 新断言
  `parse class source ok` 匹配 `ClassDecl`（`ai/code-package/validation/smoke.ps1:1038-1039`）。
- 本轮不要求 `ast_stats` 新增 `ClassDecl=` 字段，固定字段保持兼容；`ast_nodes/ast_total/ast_positioned`
  自动把新节点计入。类内成员行号由各自的语句/声明节点标记，沿用既有 `mark()` 逻辑。

## 3. 与 opt/gen 的关系

- **opt**：`CcodeOptimize::optimize_file()` 用同一个 parser 解析（`src/code/code_optimize.cpp:354-363`），
  class 样例解析成功后 `parse_errors=0`、退出码 0，P78 的失败路径消失。优化仍只对既有规则作用的节点生效
  （常量折叠/恒等/控制流/死代码，`src/code/code_optimize.cpp:161-246`、`:248-299`）；规则按节点 kind 递归，
  类只是新增的容器节点，类内语句与普通语句同样处理，P79 不改规则。
  `tree_sample.cpp` 的 `add` 函数体是 `a + b` 变量运算，不是常量表达式，所以 `opt_stats folded=0` 属正常；
  `tree_opt.py` 只要求 `opt` 退出 0 并打印 `tree_opt=ok`，不要求 `folded>0`（`ai/code-package/tools/tree_opt.py:150-162`）。
- **tree_opt**：P78 的一键链本身不改；`--src tree_sample.cpp --kind Function --name add --span 3`
  现在预期 `tree_opt=ok line=5..7 kind=Function name=add`、退出 0（smoke 新断言
  `tree opt class source ok`，`smoke.ps1:1040-1041`）。
- **gen**：`gen_ast()`/`gen_file()` 顶层只识别 `FunctionDecl`，其他节点交给 `emit_stmt()`
  （`src/code/code_gen.cpp:393-399`、`:447-453`），`emit_stmt` 没有 `ClassDecl` 分支 → 类成员不会被生成。
  因此 P79 **不承诺类代码生成**：`opt --target cpp tree_sample.cpp` 只会把顶层 `VarDecl main_value`
  搬进 main、类及其成员被静默丢弃（输出仅 main 骨架），这不是本轮目标；`gen` 行为不改。

## 4. 使用与验证（Lead 集成填写）

### 4.1 命令

以下 `code_cli.exe` 指 `ai\code-package\validation\code_cli.exe`（在仓库根执行时写全相对路径，或先进入
该目录）；`tree_opt.py` 的 `--cli` 指向同一个可执行文件。

```powershell
# 1) 直接解析类样例（P78 基线 errors=22、退出 1）
code_cli.exe parse ai\code-package\validation\samples\tree_sample.cpp ai\code-package\validation\knowledge\cpp.kdb

# 2) 优化器解析同一文件（P78 基线 parse_errors=22、退出 22）
code_cli.exe opt ai\code-package\validation\samples\tree_sample.cpp ai\code-package\validation\knowledge\cpp.kdb

# 3) P78 一键链（P78 基线 tree_opt_error: opt failed exit=22）
python ai\code-package\tools\tree_opt.py --cli ai\code-package\validation\code_cli.exe `
  --src ai\code-package\validation\samples\tree_sample.cpp `
  --kdb ai\code-package\validation\knowledge\cpp.kdb --kind Function --name add --span 3
```

期望（结构如下，数字待 Lead 实测）：

1. `parse`：退出 0、无 `error:` 行、`errors=0`；AST 出现 `ClassDecl class Demo`，其 kids 含
   `VarDecl int count`、`FunctionDecl int add`（再含 `Param int a`/`Param int b` 与 Block→VarDecl/Return），
   类后顶层 `VarDecl int main_value`；
2. `opt`：退出 0、`opt_stats ... parse_errors=0`，`folded` 仍为 0（函数体不是常量表达式）；
3. `tree_opt`：`tree_match ... Function add line=5` → `tree_opt=ok line=5..7 kind=Function name=add`、退出 0。

实测：1) `parse tree_sample.cpp` → `ast_nodes=15 errors=0`、`ast_total=15 ast_positioned=15`、输出含 `ClassDecl class Demo`；2) `opt tree_sample.cpp` → `parse_errors=0`（`folded=0`，类内无常量折叠）；3) `tree_opt ... Function add --span 3` → exit 0、`tree_opt=ok line=5..7`。

### 4.2 门禁

```powershell
powershell -File ai/code-package/validation/build.ps1
powershell -File ai/code-package/validation/build_gen.ps1
powershell -File ai/code-package/validation/smoke.ps1
python ai/code-package/tools/capability_check.py
```

| 门禁 | 期望 | 实测 |
| --- | --- | --- |
| `build.ps1` / `build_gen.ps1` | 0 error / 0 warning | **0/0；build_gen ok** |
| `smoke.ps1` | P78 基线 430 项零回归 + 新增 2 项（`parse class source ok`、`tree opt class source ok`）= 432，`fail=0` | **pass=432 fail=0** |
| 既有样例 | `sample.cpp`（ast_nodes=35）、`functions.cpp`、bad 样例 errors=2 等断言不回归 | **15 个样例逐字节对比：仅 tree_sample 变化，其余一致** |
| `capability_check.py` | 不变（P79 不改 capability.json）`total=21 supported=20 planned=1` | **实测一致** |

注：P79 无新增 capability 项；`capability.json` 本轮不改。P78 §6 原建议的 P79 内容
（`code_tree_node` 查询 CLI、Pass 统计趋势、tree 语言增强）顺延到 P80（见 §6）。

## 5. 限制（如实）

- **只支持类声明骨架**：class/struct/union 可解析，但成员函数必须写成
  “内建返回类型 + 名字 + (参数表) + `{ }` 函数体”的定义形式；类内原型 `int add(int, int);`、
  `static`/`virtual`/`inline`/`explicit`/`friend` 等限定符、`const` 成员函数都不在覆盖范围，仍会 parse error。
- **不支持构造函数/析构函数**：函数识别要求“类型词 + 名字 + `(`”（`src/code/code_parser.cpp:245-259`），
  `is_type_word()` 只认 8 个内建类型（`:52-57`）；`Demo(...)`、`~Demo()` 没有返回类型，不识别。
- **不支持模板**：`template <...> class A` 的 `template` 未处理，会先撞表达式/错误分支；模板类、
  模板成员不保证可解析。
- **不支持运算符重载**：`operator+`/`operator()` 等不是“类型 + 名字”形式，也不在类型词表，会失败。
- **不支持初始化列表/构造语义**：构造函数不支持，`: a(1), b(2)` 初始化列表自然不支持。
- **继承只跳过**：`: base` 一律跳到 `{`，不解析基类名、不建继承关系、不区分继承访问级别；类 AST 中
  没有基类信息，`check`/`gen`/数据库也不因此获得继承信息（tree 侧继承信息仍由 `Ccode_tree` 独立扫描负责）。
- **访问标签只跳过**：`public:`/`private:`/`protected:` 只消费不建节点，不改变后续成员的可见性、
  语义或生成结果；类内成员全部按普通语句/声明解析。
- **不做语义检查**：`ClassDecl` 不参与 `check`/`verify`/`debug` 的语义规则（它们按既有 kind 处理），
  本轮只保证“能解析、opt 能过”。
- **类代码生成缺失**：`gen` 顶层只处理 FunctionDecl，ClassDecl 及成员被静默跳过（见 §3），
  `opt --target` 生成类样例只会得到 main 骨架；需要类生成须后续轮次扩展 `CcodeGen`。
- **本轮不含 enum/namespace/typedef/using**：这些声明仍未支持，含它们的源码仍可能 parse error；
  `class` 内嵌 `enum` 同理（会走普通语句分支报错）。
- **错误恢复有限**：类体依赖“每轮必须推进 pos”防死循环，坏输入可能产生多个 Error 节点/错误行；
  与既有 `errors>20` 截断一致。

## 6. 下一轮建议（P80）

1. **`code_tree_node` 查询 CLI**：补 `tree_query`/`tree stat --db`（或 `tree_find --db`），从库直接给节点与
   行区间，减少 tree→opt 对重新扫描源码和“两套行号”的依赖（P78 §6 未完成项）。
2. **Pass 统计趋势**：把 `opt_stats`/`opt_range`/`skipped`/`rule_counts` 落库（`package_profile` 或新表），
   按轮次比较折叠率/跳过率/规则命中；`tree_opt.py` 可加 `--json` 输出便于入库。
3. **tree 语言增强**：JS 箭头函数、Go `var`/`const` 行、Python 装饰器/`async`（P71/P72 遗留清单），
   让 `tree_find` 能选中更多可优化单元；`span` 自动推导仍依赖 P76 §6 的 `end_line/end_col`。
4. **类能力延伸（可选）**：类内原型/限定符/构造析构、继承关系建模、`gen` 类代码生成；先把限制写进
   capability 矩阵再实现。

## 7. 版本（占位）

- 改动文件：`src/code/code_parser.h`、`src/code/code_parser.cpp`（新增 `parse_class` / `ClassDecl`）
- 文档：`doc/code-database/76-p79-class-parser.md`（本文）
- smoke：P78 430 + 新增 2 项 → **实测 432/432 PASS**
- capability：不变（实测 `total=21 supported=20 planned=1`）
- commit：`Add class parser support`（占位）
- tag：`code-package-p79`（占位）
