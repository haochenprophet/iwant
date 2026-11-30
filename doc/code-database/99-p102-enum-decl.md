# 99 P102：parser / tree 支持 enum / enum class 声明

> 前置：P79 C-like parser 类骨架（[76-p79-class-parser.md](76-p79-class-parser.md)）、
> P83 类成员 / 构造 / 析构（[80-p83-class-members.md](80-p83-class-members.md)）、
> P97 指针 / 引用与自定义类类型（[94-p97-pointer-struct.md](94-p97-pointer-struct.md)）、
> P100 里程碑（[97-p100-milestone.md](97-p100-milestone.md)）§5 债务 4“parser 子集”、
> P101 维护轮（[98-p101-maintenance.md](98-p101-maintenance.md)）§5 P102+ 路线。
> 缺口：tree 侧**早就有** `Enum` kind（`lang_profile.kdb:3` 的 `class_words` 含 `enum`），但
> (a) `enum class Color` 的树节点名字取到 scoped marker `class`；(b) 枚举量没有节点；
> (c) parser 只认 class/struct/union（P79），`enum` 也不是关键字（`cpp.kdb`）：
> `enum class Color` 被 class 分支误当 `ClassDecl class Color`、`enum Mode` 落入表达式分支，
> 含 enum 的源码 parse `errors=22`、退出 1，`opt` 重解析 `parse_errors=22`。
> 本轮只补 C-like parser 的 enum 声明语法与 tree 映射，不改 gen/opt 规则、CLI、动作表与数据库。
> 实现：enum-worker（`src/code/code_parser.h/.cpp`、`src/code/code_tree.cpp`，新增
> `samples/enum_decl.cpp`，task-82）；文档与 capability：doc-worker28（本文，task-83）；
> smoke 3 项断言、构建、全量回归与归档由 Lead 集成（门禁实测数字见 §5 占位）。
> 行号为 P102 落地版本基线：`code_parser.cpp` 1,242 行、`code_tree.cpp` 1,326 行；
> §1 的“P101 基线”数字为 doc-worker28 用 P101 的 `code_cli.exe` 本机实测（2026-11-30）。

## 1. 背景：tree 有 Enum kind，parser 不产 EnumDecl

### 1.1 tree 侧：Enum kind 已有，但名字与枚举量都不对

- tree 与 parser 是**两套解析**（P79 §1）：`Ccode_tree` 不消费 parser 的 AST，而是独立扫描 token，
  语言词表由数据驱动。cpp profile 的 `class_words` 含 `enum`（`ai/code-package/validation/knowledge/lang_profile.kdb:3`），
  `build_braces()` 的类词分支把 `enum` 映射成 `kind=Enum`（`src/code/code_tree.cpp:574`），
  `tree help` 的 node kinds 也早已列出 `Enum`（`code_tree.cpp:1271`）。
- P101 基线实测（doc-worker28，用 P101 的 `code_cli.exe` 跑 P102 样例 `enum_decl.cpp`）：
  tree 退出 0、`tree_items=9 tree_classes=3 tree_functions=1 tree_variables=3 tree_comments=1`；
  但
  - `enum class Color` 的节点是 `Enum class`——name 取了 scoped marker `class`，期望是 `Color`；
  - `enum Mode`、`enum Flags` 名字正确，但 body 里的枚举量 `Red/Green/Blue/Fast/Slow/None/All`
    **完全没有节点**（tree_variables 只有 main 里的 `c/m/f` 三个）。
- 只修 tree 名字不够：parser 不产 `EnumDecl`，`opt`/`tree_opt` 链路仍会失败（§1.2）。

### 1.2 parser 侧：enum 不是声明

- P79 的声明入口只识别 class/struct/union（`src/code/code_parser.cpp:228-231`）；P97 之后“是否声明”
  由 `is_decl_start()` 做 lookahead（`code_parser.cpp:102-122`），它只接受 8 个内建类型词
  （`int/char/float/double/long/short/bool/void`）或“首字母大写 / 当前类名 / 已见类名”的自定义类型
  标识符。`enum` 全小写、也不是已见类名 → 判定失败，落入表达式分支。
- `cpp.kdb` 只有 21 个关键字（`ai/code-package/validation/knowledge/cpp.kdb:3-37`），没有
  enum/class/struct/union，lexer 把 `enum` 归为 `code_identifier`（P79 §2.1 同理）。
- P101 基线实测 parse `enum_decl.cpp`：`ast_nodes=29 errors=22`、退出 1；AST 里
  `enum` 是 `Error/Ident enum`，`enum class Color` 被 class 分支吞成 `ClassDecl class Color`
  （名字仍是 marker），body 是成串 `Error`；`enum Mode`、`enum Flags` 也全是 `Error`。
- `opt` 用同一个 parser 重解析（`src/code/code_optimize.cpp:423-429`）：P101 基线输出
  `opt_stats ... nodes_before=29 nodes_after=29 parse_errors=22`、退出 22。
  因此含 enum 的真实源码进不了 `parse`→`opt`→`tree_opt`/`tree_flow` 链路。
- P79 §5、P97 §6 都已把 enum 列为已知不支持项（[76:173-174](76-p79-class-parser.md)、
  [94:270-271](94-p97-pointer-struct.md)），capability 矩阵里也没有 enum 条目。P102 补的就是
  这块最小语法与树映射，不建枚举值 / 底层类型 / 作用域语义（§6）。

## 2. 设计

### 2.1 parser 入口与语法

- 在 `parse_statement()` 的 class/struct/union 分支之后、`if` 之前新增 enum 分支
  （`src/code/code_parser.cpp:232-234`）：按 token **文本** `enum` 匹配（keyword/identifier 均可；
  cpp.kdb 里实际是 identifier，P79 §2.1 同理）。
- 新增私有方法 `CodeNode parse_enum();`（声明 `src/code/code_parser.h:63`，实现
  `code_parser.cpp:502-592`）。文法：

  ```text
  enum-decl := 'enum' ['class'|'struct'] [identifier] [':' type-token...]
               ( '{' [ item { ',' item } [','] ] '}' [';'] | ';' )
  item      := identifier [ '=' expression-token... ]
  ```

- 消费 `enum` 后先吃掉可选的 `class`/`struct` scoped marker（`code_parser.cpp:518`，`accept_word`
  同时接受 keyword/identifier）；再取枚举名（`:520-525`），名字写入 P97 的 `seen_classes`（`:523`），
  让 `Color c;` 这类“枚举名当类型”的声明能走 P97 自定义类型路径（小写枚举名也成立）。
- 允许匿名 enum：名字位置直接是 `{` 时不报错（`:526`）。
- 可选底层类型：遇到 `:` 后逐 token 跳到 `{` 或 `;`（`:532-542`），只跳过、不建模。
- 支持 opaque / 前向声明：`enum E;`、`enum class E;`、`enum E : int;` 只产不带 body 的
  `EnumDecl`（`:543-544`，本机实测 errors=0）。
- body 循环（`:551-583`）：
  - `,` / `;` 分隔符跳过（`:557-561`）；尾逗号合法；
  - identifier 产 `EnumItem`（`:567-578`）；`= initializer` 逐 token 跳到下一个 `,`/`}`，不建节点
    （`:571-577`）；
  - class/struct/union/package/enum/namespace 保留词**不作枚举量**：报
    `unexpected token in enum body` 并跳过一个 token（`:562-565`、`:581-582`）；
  - 缺 `{` / 缺 `}` 报错（`:545-550`、`:584-589`）；`}` 后可选消费 `;`（`:590`）。
- 位置沿用 P76 `mark()`：`EnumDecl` 取 `enum` token 的 line/col（`:515`），`EnumItem` 取枚举量
  token（`:569`），`ast_positioned` 自动计入。

### 2.2 EnumDecl / EnumItem 节点

| 节点 | kind | value | kids | line / col |
| --- | --- | --- | --- | --- |
| 枚举声明 | `EnumDecl` | 枚举名（匿名 enum 为空） | `EnumItem` 列表，按源码顺序 | `enum` token |
| 枚举量 | `EnumItem` | 枚举量名（不含 `= value`） | 无 | 枚举量 token |

- dump 输出形如 `EnumDecl Color` / `EnumItem Red`（`dump_node()` 打 kind + value，
  `code_parser.cpp:1190-1198`）；smoke 断言匹配的正是 `EnumDecl Color` 与 `EnumDecl Mode`。
- `dump()` 的 `ast_stats` 22 个固定字段（`code_parser.cpp:1216-1223`）**不变**，
  EnumDecl/EnumItem 只经 `ast_total` / `ast_nodes` 计数，不新增字段；既有 smoke 断言的
  `ast_stats` 前缀因此不受影响。

### 2.3 tree 映射

tree 不消费 parser AST，仍按 token 独立扫描（P79 §1）；本轮在
`Ccode_tree::build_braces()` 改两处，`code_tree.h` 未改：

1. **scoped enum 名字修正**（`src/code/code_tree.cpp:561-568`）：类词分支拿到 `enum` 后，若下一个
   非注释 token 是 `class`/`struct`，先跨过 marker 再取后面的 identifier 作名字 →
   `enum class Color` 的节点是 `Enum Color`（不再是 `Enum class`）。
2. **枚举量成节点**（`code_tree.cpp:586-601`）：当前 scope 是 `Enum`，且 identifier 的“前一个非注释
   token”是 `{` 或 `,` 时，`add_item` 成 `Variable`，`type` 记为枚举名
   （`Color`/`Mode`/`Flags`），value 为空；`= 1` 初始化值不产生节点；`class_words` 与
   `package` 排除在外。

- 既有 kind 映射不变：`class/struct/interface/enum/namespace/trait/impl/type` → 各自容器 kind
  （`code_tree.cpp:571-579`），函数 / 变量 / 参数规则不动。
- 计数口径：`Enum` 仍计入 `tree_classes`（class kind 集合，`code_tree.cpp:1144-1146`）；
  枚举量新增计入 `tree_variables`（`:1148`）；`code_tree/1` JSON 结构与 schema 不变
  （`to_json()` `:1176-1212`）。

### 2.4 与 opt / gen / tree_find 的关系

- **opt**：同一个 parser 重解析（`code_optimize.cpp:423-429`），enum 样例
  `parse_errors=0`、`nodes_before=20`、退出 0（本机实测，§3.3）。枚举声明没有可折叠的常量表达式，
  `folded=0`；`opt --target cpp` 的生成输出仍按 gen 规则把 3 个 `EnumDecl` 打印成
  `// unsupported node EnumDecl`。
- **gen**：顶层只处理 `FunctionDecl`（`src/code/code_gen.cpp:393-399`、`:449-452`），
  `EnumDecl` 走 `emit_stmt` 兜底 `// unsupported node <kind>`（`code_gen.cpp:376`）；
  `EnumItem` 是 `EnumDecl` 的 kid，不会单独输出。P102 不承诺枚举代码生成。
- **tree / tree_find**：`tree` 输出 `Enum` 节点与枚举量 `Variable`；`tree_find ... Enum` 命中
  3 个、`tree_find ... Variable` 命中 10 个（7 个枚举量 + 3 个 main 局部变量，本机实测）。
- **check / verify / debug**：语义层不感知枚举，不做类型检查（与 P97 §2.4 一致）。

## 3. 样例与预期输出

新增 `ai/code-package/validation/samples/enum_decl.cpp`（230 字节、10 行，enum-worker，task-82）：

```cpp
// enum_decl.cpp - P102: enum declarations for parser/tree coverage
enum class Color { Red, Green, Blue };
enum Mode { Fast, Slow };
enum Flags : int { None, All };
int main() {
	Color c;
	int m = Fast;
	int f = All;
	return 0;
}
```

样例刻意覆盖 scoped enum（`enum class`）、普通 enum、带底层类型的 enum（`enum Flags : int`），
main 里用 `Color c; int m = Fast;` 避开仍不支持的 `Color::Red` 作用域访问（§6）。

### 3.1 parse 预期输出

```text
Program
  EnumDecl Color
    EnumItem Red
    EnumItem Green
    EnumItem Blue
  EnumDecl Mode
    EnumItem Fast
    EnumItem Slow
  EnumDecl Flags
    EnumItem None
    EnumItem All
  FunctionDecl int main
    Block
      VarDecl Color c
      VarDecl int m
        Ident Fast
      VarDecl int f
        Ident All
      Return
        Number 0
ast_stats Program=1 VarDecl=3 Binary=0 Unary=0 If=0 While=0 For=0 DoWhile=0 Switch=0 FunctionDecl=1 Call=0 Return=1 Assign=0 Index=0 ArraySize=0 Break=0 Continue=0 ForIn=0 Param=0 Block=1 ExprStmt=0 Empty=0
ast_total=20 ast_positioned=20
ast_nodes=20 errors=0
```

- 退出 0；`ast_nodes=ast_total=ast_positioned=20`（Program 1 + EnumDecl 3 + EnumItem 7 +
  FunctionDecl 1 + Block 1 + VarDecl 3 + 初值 Ident 2 + Return 1 + Number 1），每个枚举量都是
  EnumDecl 的直接 kid。
- `ast_stats` 固定字段只有既有类型非零（`Program=1 VarDecl=3 FunctionDecl=1 Return=1 Block=1`），
  EnumDecl/EnumItem 不进固定字段（§2.2）。
- `Color c;` 是 VarDecl；`int m = Fast;` 的初值 `Fast` 只是 `Ident` 表达式，不做枚举类型检查。

### 3.2 tree 预期输出

```text
0Module module : cpp @0:0
1  Comment = // enum_decl.cpp - P102: enum declarations for parser/tree coverage @1:1
2  Enum Color : enum @2:1
3    Variable Red : Color @2:20
4    Variable Green : Color @2:25
5    Variable Blue : Color @2:32
6  Enum Mode : enum @3:1
7    Variable Fast : Mode @3:13
8    Variable Slow : Mode @3:19
9  Enum Flags : enum @4:1
10    Variable None : Flags @4:20
11    Variable All : Flags @4:26
12  Function main : int @5:5
13    Variable c : Color @6:8
14    Variable m : int @7:6
15    Variable f : int @8:6
tree_language=cpp tree_items=16 tree_classes=3 tree_functions=1 tree_variables=10 tree_parameters=0 tree_controls=0 tree_comments=1 tree_imports=0 tree_max_depth=2
```

- 3 个 `Enum` 节点（`Color`/`Mode`/`Flags`）名字正确；7 个枚举量作为 Enum 的 kid `Variable`，
  `type` 分别是 `Color`/`Mode`/`Flags`；main 里 3 个局部变量。
- 合计 `tree_items=16`（Module 1 + Comment 1 + Enum 3 + Variable 10 + Function 1）；
  `tree_classes=3`、`tree_variables=10`、`tree_comments=1`、`tree_max_depth=2`。
- 带 `json_out` 时 `code_tree/1` JSON：`nodes=16`，其中 `kind=Enum` 的节点 3 个
  （这与 smoke 的 python 断言一致，§4）。

### 3.3 opt / tree_find 预期

```text
opt_stats folded=0 if_removed=0 identities=0 dead_removed=0 nodes_before=20 nodes_after=20 parse_errors=0
opt_range first=0 last=0 skipped=0
（退出 0；opt --target cpp 的生成代码里含 3 行 // unsupported node EnumDecl）

tree_find ... Enum     → tree_find=ok matches=3 mode=exact kind=Enum
tree_find ... Variable → tree_find=ok matches=10 mode=exact kind=Variable
```

> 以上 §3 输出由 doc-worker28 用**独立编译**的临时 `code_cli.exe`（与
> `ai/code-package/validation/build.ps1` 同一源列表与参数，输出到 `%TEMP%`，2026-11-30）实测；
> 正式共享 `code_cli.exe` 的构建 / smoke 数字由 Lead 填 §5。

## 4. 兼容性（既有样例与输出格式不变）

| 范围 | P101 基线 | P102 后 |
| --- | --- | --- |
| 既有 `samples/*.cpp` 的 parse（18 个样例行，新增 enum_decl 后共 19 个） | 各有 `ast_nodes`/`errors` 断言 | 逐字节一致：本机用 P101 `code_cli.exe` 与新临时 exe 逐个对比 19 个，**仅 `enum_decl.cpp` 不同** |
| 7 语言 tree 样例（`tree_sample.cpp/.java/.py/.php/.js/.go/.rs`） | P101 输出 | 逐字节一致（6 个非 enum 语言 + cpp 对照） |
| `ast_stats` / `ast_total` / `ast_positioned` 格式 | 固定字段 | 字段与顺序不变；新节点只进总数 |
| tree 统计行 / kind 映射 / `code_tree/1` JSON schema | P101 | 字段与 schema 不变；Enum 名字修正、枚举量新增 `Variable` |
| opt / gen 规则与输出格式 | P101 | 规则不变；enum 样例从 `parse_errors=22` 变为 0，gen 仍报 unsupported node |
| Python parser 分支（P31–P39） | 独立分支 | 不变（不经过 C-like 声明分支） |
| capability.json | 32 项（supported 31 / planned 1） | 33 项（supported 32 / planned 1，新增 `enum-decl`） |
| smoke 断言 | 492 | 495（+3：`parse enum decl`、`tree enum decl`、`tree enum kind`） |

## 5. 验证（Lead 集成填写）

```powershell
powershell -File ai/code-package/validation/build.ps1
powershell -File ai/code-package/validation/build_gen.ps1
powershell -File ai/code-package/validation/smoke.ps1
python ai/code-package/tools/capability_check.py
python ai/code-package/tools/doc_links_check.py
python ai/code-package/tools/tools_check.py
```

| 门禁 / 断言 | 期望 | 实测（Lead 填） |
| --- | --- | --- |
| `build.ps1` / `build_gen.ps1` | 0 error / 0 warning；`[build_gen] ok` | **0/0；build_gen ok** |
| `smoke.ps1` 全量 | P101 492 + 新增 3 = **495**，`fail=0` | **pass=495 fail=0** |
| smoke `parse enum decl`（`smoke.ps1:1237-1239`） | 退出 0、`errors=0`，含 `EnumDecl Color`、`EnumDecl Mode` | **PASS** |
| smoke `tree enum decl`（`smoke.ps1:1240-1242`） | 退出 0 且输出含 `tree_items=` | **PASS** |
| smoke `tree enum kind`（`smoke.ps1:1243-1244`） | `code_tree/1` JSON 中至少 1 个 `kind=Enum` | **PASS** |
| `capability_check.py` | `total=33 supported=32 partial=0 planned=1` | **33/32/0/1** |
| `doc_links_check.py` | 本文加入后链接不破坏 | **files=104 links=497 broken=0** |
| `tools_check.py` | 16 项 checker failed=0 | **16/0/0** |
| P102 集成门禁（file 四门禁 / demo / POSIX 编译抽查） | file 60/12/39、demo `ALL PASS checks=18`、POSIX 编译 exit=0 | **PASS（60/12/39、18、exit0）** |

## 6. 限制（如实）

- **枚举量初始值不建模**：`A = 1` 的初始化表达式在 parser 里被跳过（`code_parser.cpp:571-577`），
  不建表达式 / Number 节点，也不检查常量性、重复值、自增规则；tree 同样不输出值。
- **底层类型不建模**：`: int` 被逐 token 跳过（`code_parser.cpp:532-542`），不记录类型；
  opaque `enum E : int;` 只产一个不带 body 的 `EnumDecl`，类型信息丢失。
- **`Color::Red` 作用域访问不支持**：`::` 既不在 lexer 词表也不在表达式文法里，本机实测
  `errors=22`、退出 1（`ast_nodes=28`）；scoped enum “必须限定访问”的语义也不建模，
  `Color c; int m = Fast;` 这种不限定写法反而可以解析。
- **匿名 enum**：parser 可解析（`EnumDecl` 空 value + `EnumItem`，本机实测 `ast_nodes=4 errors=0`），
  但 **tree 不识别**（实测 `tree_items=1`、无 Enum 节点）——匿名枚举的常量直接进外层作用域的
  C 写法没有树映射。
- **C 风格变量声明与 typedef 不支持**：`enum Mode m;` 实测
  `error: expected '{' after enum declaration`、`errors=1`、退出 1；
  `typedef enum { A, B } E;` 实测 `errors=1`、退出 1。枚举类型变量目前只能写成
  `Mode m;`（依赖 enum 名进入 `seen_classes` / 首字母大写启发式）。
- **不做枚举语义 / 类型检查**：`int m = Fast;` 的 `Fast` 只是 `Ident`，`Color c = Fast;` 也不会报错；
  不查枚举量归属、隐式转换、取值范围、重载。
- **tree 侧映射简化**：枚举量统一映射成 `Variable`（type = 枚举名），没有独立 EnumItem kind；
  `enum class` 的访问控制、初始化值、底层类型、作用域都不体现在树 / JSON / 后续 tree 工具中。
- **tree 只覆盖 brace 语言**：Python 无 enum 声明语法；Java/PHP 等带方法 / 构造器的 enum body
  不在覆盖范围（其 body 里的 `name(` 形状仍可能被误判成函数）；Rust 的 `enum` 变体带 payload 同理。
- **只改 C-like parser**：Python parser 分支不含 enum；`check`/`verify`/`debug`/`opt` 规则不感知枚举。
- **错误恢复有限**：body 内非 identifier 报 `unexpected token in enum body` 并逐 token 跳过
  （`code_parser.cpp:581-582`），保留字作枚举量同样按错误处理；坏输入可能是多错误行
  （沿用既有 `errors > 20` 截断）。
- **无数据库 / DDL 变更**：本轮不涉及 SQL 表结构、导入工具与 capability 之外的元数据；
  `code_tree_node` 不记录枚举值 / 底层类型，只有 kind=Enum / Variable 节点。

## 7. 下一轮建议（P103：冻结前最终回归 / 跨平台）

1. **P103 最终回归**：收口第十五轮门禁——code `build`/`build_gen`/`smoke`（495）+ `tools_check`
   （16 项）+ capability（33 条）+ `doc_links_check`；file 四门禁 60/12/39、coding demo 18、
   POSIX 分支编译；结果回填本文 §5 与归档文档（P101 §5 第 1 条“每日回归脚本化”）。
2. **跨平台**：Linux CI matrix 跑 POSIX 分支编译 + 全部 Python 工具（3.12），Windows/Linux 数字
   分开记录；parser/tree 目前只在 Windows + Zig clang 上编译验证过（P100 §5 债务 6）。
3. **冻结审计**：沿用 P54/P56/P58 的冻结做法，P103 后只做缺陷修复、文档同步与门禁复跑；
   本文 §5 的 Lead 占位在冻结前全部回填。
4. **计数自动化**：smoke 495、capability 33 仍是手写快照（P101 §4 新增债务“断言写死”）；
   建议让 checker 从源码 / smoke / capability 自动取数校验，避免下轮再漂移。
5. **可选增强（冻结后）**：`::` 作用域访问 + 枚举量值/底层类型建模、tree 匿名 enum、
   Java/PHP/Rust enum body 识别、capability 判据加强（sample 指纹 / smoke 标签重命名检测）。

## 8. 版本（占位）

- 修改：`src/code/code_parser.h` 93 → 94 行（新增 `parse_enum()` 声明，enum-worker task-82）
- 修改：`src/code/code_parser.cpp` 1,147 → 1,242 行（+95：`parse_statement()` 入口 3 行 +
  `parse_enum()` 91 行 + 空行）
- 修改：`src/code/code_tree.cpp` 1,302 → 1,326 行（+24：scoped enum 名字 8 行 + 枚举量 Variable 16 行）
- 新增：`ai/code-package/validation/samples/enum_decl.cpp`（230 字节、10 行）
- smoke：`ai/code-package/validation/smoke.ps1:1237-1245` 新增 3 项断言，492 → 495（Lead）
- capability：新增 `enum-decl` supported（sample `samples/enum_decl.cpp`、smoke `parse enum decl`），
  32 → 33 条（doc-worker28，task-83）
- 文档：`doc/code-database/99-p102-enum-decl.md`（本文，doc-worker28，task-83）
- 不改：`src/code/code_tree.h`、gen/opt 规则、CLI 语法、动作表、SQL 表结构、既有 checker 语义
- build：**0 error / 0 warning**
- commit：`Add enum declaration parsing`
- tag：`code-package-p102`

## 9. 并行执行（子智能体）

| 角色 | 任务 | 范围 |
| --- | --- | --- |
| enum-worker | parser/tree enum 支持 + 新样例（task-82） | `src/code/code_parser.h`、`src/code/code_parser.cpp`、`src/code/code_tree.cpp`、`samples/enum_decl.cpp` |
| doc-worker28 | 本文 + capability `enum-decl`（task-83） | `doc/code-database/99-p102-enum-decl.md`、`ai/code-package/validation/capability.json` |
| Lead | smoke 3 项断言、构建、第十五轮回归、归档、commit/push | `smoke.ps1`、构建门禁、git |

代码写域（parser/tree/样例）与文档/矩阵写域不重叠；capability 的 sample 指向新样例、smoke 标签
指向 Lead 新增的 smoke 断言，两者分别由 `capability_check.py` 与 `smoke.ps1` 校验。
