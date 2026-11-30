# 80 P83：类成员声明 / 构造 / 析构（parser + tree）

> 前置：P79 C-like parser 类骨架（[76-p79-class-parser.md](76-p79-class-parser.md)）、
> P80 tree 语言增强（[77-p80-tree-lang-enhance.md](77-p80-tree-lang-enhance.md)）、
> P81 tree JSON 查询（[78-p81-tree-query.md](78-p81-tree-query.md)）、
> P82 opt_run 落库（[79-p82-opt-run.md](79-p82-opt-run.md)）。
> P79 限制与 P80/P81/P82 的“下一轮建议”里反复出现同一缺口：C++ 构造/析构/声明式成员
> （[76-p79-class-parser.md:156-176](76-p79-class-parser.md)、
> [77-p80-tree-lang-enhance.md:212-214](77-p80-tree-lang-enhance.md)、
> [78-p81-tree-query.md:208-210](78-p81-tree-query.md)、
> [79-p82-opt-run.md:217-220](79-p82-opt-run.md)）。
> 本轮 parser 与 tree 两侧同步补齐：parser 支持类内声明式成员、构造/析构、初始化列表跳过；
> tree 产出 `Constructor`/`Destructor` 节点，`tree_find --kind Constructor` 可选中。
> 实现：parser-worker3（`src/code/code_parser.h/.cpp`、新增 `samples/class_members.cpp`）、
> tree-worker4（`src/code/code_tree.h/.cpp`、新增 `samples/tree_ctor.cpp`）；
> 文档与能力矩阵：doc-worker9；构建、smoke、回归与提交由 Lead 集成（实测数字见 §5 占位）。
> 行号为 P83 改动后基线（`code_parser.cpp` 1,052 行、`code_tree.cpp` 1,254 行）；
> §1 引用的 P82 基线行号单独注明“改动前”。

## 1. 背景：P79 只到类骨架，声明式成员与构造/析构仍缺

- P79 的 `parse_class()`（现 `src/code/code_parser.cpp:309-395`，类体循环 `:345-384`）已能解析
  class/struct/union 与类体，类内成员复用 `parse_statement()`：带体方法走“类型词 + 名字 + `(`”分支
  （`:246-259`）→ `parse_function()`；字段走 VarDecl 分支。但 P82 基线的 `parse_function()`
  （改动前 `:457-488`）在 `)` 之后**无条件**调用 `parse_block()`（改动前 `:486`），因此声明式成员
  `int get();` 必然报 `error: expected '{'`，并且生成的 `FunctionDecl int get` 下会多一个 `Error`
  子节点；P83 在 `parse_function()` 中先判 `;`（现 `:582-588`）解决。
- 构造函数/析构函数没有返回类型，不满足“类型词 + 名字 + `(`”的条件：`Widget()` 落入普通表达式
  （`ExprStmt` → `Call Widget`），`~Widget()` 落入 `ExprStmt` → `Unary ~` → `Call Widget`；
  AST 里没有 Constructor/Destructor 节点，dump 看不出生命周期函数。
- tree 侧同理：`build_braces` 的类作用域方法规则（`src/code/code_tree.cpp:599-627`）只按
  “identifier + `(`”生成 `Function <name>`，所以 `Widget()` 与 `~Widget()` 都变成同名
  `Function Widget`，`tree_find <kind=Constructor>` 必然不命中。
- P82 基线实测（用与 P83 样例同构的临时文件跑改动前的 `code_cli.exe`）：
  - `parse` 类成员样例 → `ast_nodes=18 errors=1`，首条错误
    `error:6:11 expected '{' (near ';')`（第 6 行即 `int get();`），AST 中
    `FunctionDecl int get` 下挂 `Error`；`Widget()` / `~Widget()` 分别是
    `ExprStmt/Call Widget` 与 `ExprStmt/Unary ~/Call Widget`，退出 1；
  - `tree` 构造/析构样例 → `tree_items=7 tree_functions=3 tree_parameters=2`，
    两个 `Function Widget`（@3:2、@4:3）而不是 Constructor/Destructor；
    `tree_find ... Constructor` → `tree_find=none mode=exact kind=Constructor name=`，退出 1。
- 后果：类样例的 parse/opt 仍带错误（P79 只是让带体方法样例 `tree_sample.cpp` 通过，见
  [76-p79-class-parser.md:133](76-p79-class-parser.md)）；tree/`tree_query` 无法按
  Constructor/Destructor 选类生命周期函数；类内声明式接口（大量真实头文件写法）仍解析失败。
- 目标：parser 接受声明式成员/构造/析构（初始化列表只跳过），tree 产出
  `Constructor`/`Destructor` 节点；既有样例输出不变；新增 4 条 smoke 断言由 Lead 加入。

## 2. 设计

### 2.1 parser：类体成员三分类

在 `parse_class()` 类体循环（`src/code/code_parser.cpp:345-384`）内、调用 `parse_statement()`
之前，先用新增的 `is_ctor_or_dtor()`（`:416-437`）识别构造/析构，命中则走
`parse_ctor_dtor()`（`:442-461`）；未命中回落既有语句/声明逻辑。声明式成员不新增分支，
直接在 `parse_function()`（`:540-591`）末尾按下一个 token 分流：

| 形态 | 生成节点 | 处理 |
| --- | --- | --- |
| `~ <类名> (` | `Destructor` | `is_ctor_or_dtor()` 第 1 分支（`:423-430`）；`parse_ctor_dtor()` 消费 `~`、类名后调 `parse_function(n, 1)` |
| `<类名> (` | `Constructor` | `is_ctor_or_dtor()` 第 2 分支（`:431-435`）；名字文本必须等于当前类名 |
| `<type> <name> ( params ) ;` | `FunctionDecl` | `parse_function()` 在 `)` 后遇 `;` 直接成功返回（`:582-588`），不建 Block |
| `<type> <name> ( params ) { ... }` | `FunctionDecl` | 既有带体定义，`:589` 的 `parse_block()` 行为不变 |

- **类名上下文**：`parse_class()` 把类名写进新成员 `cur_class`（`:326`）；嵌套类进入前先保存
  外层类名、退出或出错时恢复（`:313`、`:341`、`:388-393`），因此嵌套类的构造/析构按各自
  类名识别（`src/code/code_parser.h` 的 `cur_class` 字段）；`my_init()` 与 `parse_tokens()`
  开头都会清空（`:20`、`:674`），多次解析不会串类名。匿名类无类名，不识别构造/析构。
- **lookahead 与消费都跳过注释**：新增 `peek_n(size_t n)`（`:399-411`）在预看 `~`/类名/`(`
  时跳过 `code_comment`，与 `peek()` 的注释跳过语义一致（`:26`）；`parse_ctor_dtor()` 消费
  类名前再调一次 `peek()`（`:458`），因此 `~` 与类名之间夹注释也能对齐。
- **声明式成员**：把 P82 基线 `parse_function()` 末尾的“必须解析 `{`”（改动前 `:486`）改为
  按下一个 token 决定：`;` → 消费并成功返回（无 Block kid）；`{` → 原 `parse_block()`。
  该分支对所有函数生效，因此顶层原型 `int f(int);` 也一并被接受（任务要求的“类体内或顶层”）。
- **构造/析构**：`parse_ctor_dtor()` 只负责 kind/value 与消费签名前缀（`~`、类名），参数表与
  可选函数体完全复用 `parse_function(n, 1)`；无参数时没有 Param 子节点；`)` 后是 `;` 即声明、
  是 `{` 则解析 Block 函数体；其他 token 走既有 `parse_block()` 的错误路径（复用 `error()`）。
- **初始化列表只跳过**：`is_ctor=1` 时，`)` 后若出现 `:`，逐 token 前进到 `{`/`;`/`}`
  （`:569-581`），不建节点、不解析表达式、不校验成员/参数；只对构造函数生效（析构没有
  初始化列表）。仅支持这一种“跳过”语义，见 §6。
- **析构匹配**：`~` 按 token 文本匹配、`code_operator` 或 `code_punct` 均可（`:423`、`:448`），
  不依赖具体枚举；随后要求 identifier/keyword 文本等于 `cur_class` 且再下一个是 `(`
  （`:427-429`），否则回落既有表达式分支，避免误吞普通取反表达式。
- **错误恢复**：沿用类体“每轮必须推进 pos”与 `errors > 20` 截断（`:378-383`），
  坏输入最多产生若干 Error 行，不会死循环。

### 2.2 节点契约

| kind | value | kids | line/col | 备注 |
| --- | --- | --- | --- | --- |
| `Constructor` | 类名，如 `Widget` | `Param`…，可选 `Block` | 类名 token | 新增 |
| `Destructor` | `~` + 类名，如 `~Widget` | `Param`…（通常为空），可选 `Block` | `~` token | 新增 |
| `FunctionDecl`（声明式） | `<type> <name>`，如 `int get` | `Param`…，**无 Block** | 类型 token | P83 新形态 |
| `FunctionDecl`（带体） | 同上 | `Param`… + `Block` | 类型 token | 既有，不变 |

- 位置沿用 P76 的 `mark()` 语义（节点起始 token 的 1-based line/col，`:76-84`），
  `ast_positioned` 自动计入新节点；`parse_ctor_dtor()` 在消费 token 前 `mark()`，
  所以 Destructor 的位置取 `~`、Constructor 取类名。
- `ast_stats` 的固定字段（Program/VarDecl/…/Empty，`:1026-1033`）**不新增**：Constructor/
  Destructor 只出现在 AST dump（`dump_node()` 按 kind/value 原样打印，`:1000-1008`）与
  `ast_nodes`/`ast_total` 计数里，避免破坏既有断言；需要计数时后续轮次再加字段。
- dump 预期形如：`Constructor Widget`、`Destructor ~Widget`、`FunctionDecl int get`（无 Block）。

### 2.3 tree：Constructor/Destructor 节点

在 `build_braces` 的“类作用域内 identifier `(` → Function”规则（`src/code/code_tree.cpp:599-627`）
内按**析构 → 构造 → 原方法**判定，互不影响：

- **析构**：当前 identifier 前一个 token（跳过注释后）文本是 `~`（operator/punct 均可）且当前
  scope 是 class-like（`Class/Struct/Interface/Trait/Impl/Type/Enum`）→ `Destructor` 节点，
  name=`~<name>`（`:612-618`）；参数复用 `parse_params()`（`:408-467`）；
  `pending` 与既有方法一致，`{` 函数体仍衔接作用域。
- **构造**：identifier + `(`，且 identifier 文本 **等于当前容器类名**
  （`items[scope.back()].name`）→ `Constructor` 节点，name=类名（`:619-620`）；参数同样复用
  `parse_params()`（`:622`）；函数体处理同 Function。
- **节点位置**：`add_item()` 用 identifier token 的 line/col（`:621`），因此 Destructor 位置是
  类名 token（`~` 只参与判定，不取位置）。
- **原方法**：其余 identifier + `(` 仍生成 `Function`，行为不变；JS 的 `constructor()` 名字不等于
  类名（如 `class Demo`），继续走 Function 分支，P80 的 `tree js constructor` 断言不回归。
- **help**：`help()` 的 `[node kinds]` 行补 `Constructor Destructor`（`:1198-1200`），
  让 `tree --help` 与 node kinds 说明一致。
- **stats 不新增字段**：`stats()` 只统计固定 kind（`:1054-1087`），Constructor/Destructor
  进入 `tree_items`，但不进 `tree_classes`/`tree_functions`/`tree_parameters`；
  与 P80 Decorator 的处理一致，避免改变 `tree_...=` 输出格式。
- **JSON/导入**：`tree` 的 `code_tree/1` 导出（`to_json()` `:1104-1141`、`export_json()`
  `:1167-1185`）不改结构，新增 kind 直接出现在 `nodes[].kind`；`tree_query.py --kind Constructor`
  按 kind 精确匹配即可筛到（P81 语义）。
  `code_tree_node.kind` 为 `VARCHAR(32)`（`doc/code-database/code_v3_code_tree.sql:8`），
  无需 DDL 迁移；但 `tree_stats` 视图的 `functions` 只统计 `kind='Function'`
  （同文件 `:24-26`），构造/析构不计入该视图。

### 2.4 与 opt / gen / 既有链路的关系

- **opt**：优化器用同一个 parser 重新解析（P79 §3，`src/code/code_optimize.cpp:354-363`），
  类样例 `parse_errors=0` 后 `opt` 退出 0；三个 Pass 都先递归 kids
  （`src/code/code_optimize.cpp:165`、`:253`），Constructor/Destructor 作为普通容器节点被递归，
  不影响既有规则。`class_members.cpp` 的 `add` 是变量相加、没有常量表达式，
  预期 `folded=0`（与 P79 的 `tree_sample.cpp` 同理）。
- **gen**：`gen`/`gen_ast` 顶层仍只识别 `FunctionDecl`（P79 §3），声明式成员/构造/析构
  不会生成代码；P83 不承诺类代码生成。
- **tree_opt / tree_query**：tree 节点 kind 扩展后，`tree_opt.py --kind Constructor` 与
  `tree_query.py --kind Constructor` 均可选中，链路脚本本身不改。
- **数据库**：`opt_run`（P82）不涉及；本轮无 SQL/DDL 变更，tree JSON 导入沿用 P71/P81 工具。

## 3. 样例与预期节点

新增两个样例（`ai/code-package/validation/samples/`），内容按任务固定，smoke 断言在
`ai/code-package/validation/smoke.ps1:1067-1072`（Lead 已加 4 条）。

### 3.1 `samples/class_members.cpp`（parser）

```cpp
class Widget {
public:
	Widget();
	~Widget();
	int value;
	int get();
	int add(int a, int b) { return a + b; }
};
```

预期 `parse` 输出（结构；数字见 §5）：`Program` → `ClassDecl class Widget`，kids 依次为：

```text
Program
  ClassDecl class Widget
    Constructor Widget
    Destructor ~Widget
    VarDecl int value
    FunctionDecl int get
    FunctionDecl int add
      Param int a
      Param int b
      Block
        Return
          Binary +
            Ident a
            Ident b
```

- `Constructor Widget`：来自第 3 行 `Widget();`，无 Param（空参数）；
- `Destructor ~Widget`：来自第 4 行 `~Widget();`，无 Param；
- `FunctionDecl int get`：来自第 6 行 `int get();`，**无 Block 子节点、无 Error**，且无 Param；
- `FunctionDecl int add`：带体定义，参数 2 个 + Block，行为与 P79 一致；
- `errors=0`、退出 0；预期 `ast_nodes=14`（Program 1 + ClassDecl 1 + Constructor 1 +
  Destructor 1 + VarDecl 1 + FunctionDecl 2 + Param 2 + Block 1 + Return 1 + Binary 1 + Ident 2）。

### 3.2 `samples/tree_ctor.cpp`（tree）

```cpp
class Widget {
public:
	Widget();
	~Widget();
	int add(int a, int b) {
		return a + b;
	}
};
```

预期 `tree` 节点（dump 去掉了 `@line:col`，位置以实测为准）：

| index | kind | name | 说明 |
| --- | --- | --- | --- |
| 0 | `Module` | `module` | 文件根 |
| 1 | `Class` | `Widget` | P69 画像既有 |
| 2 | `Constructor` | `Widget` | 第 3 行，新增 |
| 3 | `Destructor` | `~Widget` | 第 4 行，新增 |
| 4 | `Function` | `add` | 参数 2 个，不变 |
| 5 | `Parameter` | `a` | `Function add` 的 kid |
| 6 | `Parameter` | `b` | `Function add` 的 kid |

预期 dump 位置（沿用 P82 基线的方法位置）：`Constructor Widget @3:2`、`Destructor ~Widget @4:3`、
`Function add @5:6`、`Parameter a @5:14`、`Parameter b @5:21`；`Destructor` 的名字是拼接的，
位置取 identifier token（`~` 只参与判定）。
预期统计：`tree_items=7 tree_classes=1 tree_functions=1 tree_variables=0 tree_parameters=2`
（基线是 `tree_functions=3`，两个 `Function Widget` 变成 Constructor/Destructor 后不再计入）；
`tree_find ... Constructor` → `tree_match index=2 path=Module module/Class Widget/Constructor Widget
line=3 type=` + `tree_find=ok matches=1 mode=exact kind=Constructor name= total=1`；
`tree_find ... Destructor` → 同理 `matches=1`（index=3、path 以 `Destructor ~Widget` 结尾）。

### 3.3 使用命令

以下在仓库根 `E:\github\iwant` 执行；`code_cli.exe`、`samples/`、`knowledge/` 位于
`ai\code-package\validation\` 下。

```powershell
# 1) parser：声明式成员 + 构造 + 析构
ai\code-package\validation\code_cli.exe parse `
  ai\code-package\validation\samples\class_members.cpp `
  ai\code-package\validation\knowledge\cpp.kdb

# 2) tree：Constructor/Destructor 节点
ai\code-package\validation\code_cli.exe tree `
  ai\code-package\validation\samples\tree_ctor.cpp `
  ai\code-package\validation\knowledge\cpp.kdb

# 3) tree_find 按 kind 选中（P82 基线两者都是 none 退出 1）
ai\code-package\validation\code_cli.exe tree_find `
  ai\code-package\validation\samples\tree_ctor.cpp `
  ai\code-package\validation\knowledge\cpp.kdb Constructor
ai\code-package\validation\code_cli.exe tree_find `
  ai\code-package\validation\samples\tree_ctor.cpp `
  ai\code-package\validation\knowledge\cpp.kdb Destructor

# 4) 可选：opt 解析类样例（预期 parse_errors=0、退出 0；folded=0）
ai\code-package\validation\code_cli.exe opt `
  ai\code-package\validation\samples\class_members.cpp `
  ai\code-package\validation\knowledge\cpp.kdb
```

## 4. 兼容性（既有样例与输出格式不变）

| 范围 | P82 行为 | P83 后 |
| --- | --- | --- |
| 既有 parse 样例（`sample.cpp`/`functions.cpp`/`tree_sample.cpp` 等） | `ast_nodes=35`、`errors=0` 等 | 不变；`int get();` 这类新形态只在类成员/顶层原型出现 |
| 既有 tree 样例（`tree_sample.cpp/js/go/py/rs` 等） | P82 输出 | 不变；构造规则要求“名字 == 当前类名”，方法仍为 Function |
| JS `constructor()` | `Function constructor`（smoke `tree js constructor`） | 不变（名字 ≠ 类名，不误判） |
| Python class/def | P80 输出 | 不变（`build_indent` 未改） |
| AST 统计格式 `ast_stats` / `ast_total` / `ast_positioned` | 固定 22 个字段 | 字段不变；Constructor/Destructor 只进 dump 与总数 |
| tree 统计 `tree_language=... tree_items=...` | 固定字段 | 字段不变；构造/析构进 `tree_items`，不进 `tree_functions` |
| `tree` JSON `code_tree/1` | 固定 schema/字段 | schema 与字段不变，仅 `kind` 出现新值 |
| opt/gen | opt 语义不变；gen 不生成类代码 | opt 解析通过；gen 仍不生成类成员代码 |
| capability.json | 23 项 | 24 项（新增 `class-members` supported） |

既有样例的逐字节对比与数字由 Lead 在集成时复核（§5），doc 只列期望。

## 5. 验证（Lead 集成填写）

```powershell
powershell -File ai/code-package/validation/build.ps1
powershell -File ai/code-package/validation/build_gen.ps1
powershell -File ai/code-package/validation/smoke.ps1
python ai/code-package/tools/capability_check.py
```

| 门禁/断言 | 期望 | 实测 |
| --- | --- | --- |
| `build.ps1` / `build_gen.ps1` | 0 error / 0 warning | **0/0；build_gen ok** |
| `smoke.ps1` | P82 基线 441 + 新增 4 项（`parse class members`、`parse class members decl`、`tree constructor`、`tree destructor`）= 445，`fail=0` | **pass=445 fail=0** |
| `parse class members` | 退出 0、`errors=0`、输出含 `Constructor` 与 `Destructor` 各 ≥1 | **exit=0 errors=0** |
| `parse class members decl` | 输出含 `FunctionDecl int get`（无 Block/Error） | **PASS** |
| `tree constructor` | 退出 0、输出含 `Constructor Widget` | **PASS** |
| `tree destructor` | 输出含 `Destructor ~Widget` | **PASS** |
| `tree_find Constructor` / `Destructor` | `matches=1 mode=exact`，退出 0 | **实测 matches=1 mode=exact（Constructor Widget / Destructor ~Widget）** |
| 既有样例回归 | `sample.cpp`/`functions.cpp`/`tree_sample.cpp` 与 5 个 tree 样例输出不变 | **SAME×10（tree 样例）+ 15 样例 parse 逐字节一致** |
| `capability_check.py` | 新增 `class-members` supported：`total=24 supported=23 partial=0 planned=1` | 实测 `capability=ok total=24 supported=23 partial=0 planned=1`（doc-worker9 自测） |
| `json.load(capability.json)` | JSON 合法，items=24 | 实测 `json=ok items=24` |

本次（doc-worker9）执行 `capability_check.py`：

```text
capability=ok total=24 supported=23 partial=0 planned=1
```

## 6. 限制（如实）

- **模板不支持**：`template <...> class A` / 模板成员仍会在 `template` 处 parse error；
  模板类里的构造/析构自然也不识别（P79 §5 结论沿用）。
- **运算符重载不支持**：`operator+`/`operator=`/`operator int()` 等不是“类名 + `(`”或
  “`~` + 类名 + `(`”形式，仍报错；转换函数同理。
- **继承语义仍不建模**：类声明的 `: base` 只跳到 `{`；构造初始化列表里的基类初始化
  `: Base(x)` 只是被“跳过”，不建节点、不校验基类、不记录继承关系。
- **初始化列表仅跳过**：`: a(1), b(2)` 不解析成节点、不检查成员是否存在/参数个数/求值顺序；
  C++11 大括号成员初始化 `int x{1}`、`= default`/`= delete`、`= 0` 纯虚写法均不支持。
- **声明式成员只覆盖内建类型**：`<type>` 走 `is_type_word()`（8 个内建类型，`:53-58`），
  `MyType get();`（自定义返回类型）、指针/引用返回、`const`/`static`/`virtual`/`inline`/
  `explicit`/`friend` 等限定符、`const` 成员函数、尾置返回类型仍不识别/报错。
- **构造/析构识别面窄**：只认“类体内、名字等于当前类名、`~` 紧跟类名”的定义；类外定义
  `Widget::Widget()`、命名空间/嵌套类外定义、匿名类、函数指针成员等不支持；
  析构的 `~` 依赖词法把它归为可匹配 token（P82 基线为 operator），若不同 kdb 词法分类不同
  需实测确认（需实测确认）。
- **签名中夹注释已处理但未进 smoke**：`peek_n()` 与消费前的 `peek()` 都会跳过注释，
  `~ /*c*/ Widget()` 这类写法可识别；本轮样例不含注释，属未断言边界（需实测确认）。
- **访问标签仍只跳过**：`public:`/`private:`/`protected:` 不改变可见性、不参与语义/生成，
  构造/析构也不区分访问级别。
- **tree 仍是词法级启发式**：不建完整作用域/继承关系，嵌套类/异常写法可能误判；
  Constructor/Destructor 只是节点，不参与 check/verify/debug/gen/opt 语义。
- **不新增统计字段**：`ast_stats` 无 `Constructor=`/`Destructor=`；tree 的 `tree_functions`
  不含构造/析构（`tree_items` 含）；`tree_stats` SQL 视图的 `functions` 也不含，
  需要类生命周期计数时须后续轮次显式加字段。
- **smoke 覆盖有限**：新增 4 条断言只验证“节点出现/声明式成员不报错”，未覆盖初始化列表、
  `;` 声明与 `{}` 体两种形态的坏输入恢复、类外定义、模板等边界。
- **无数据库/DDL 变更**：`code_tree_node.kind` 已能存新 kind，但本轮未做 MySQL 实测，
  `tree_import.py` 导入 Constructor/Destructor 的行为未在本机接库验证（需实测确认）。

## 7. 下一轮建议（P84）

1. **`opt_run` 历史趋势对比**：把唯一键从 `source` 扩展为 `source + collected_at`（或加
   `run_id`）保留多次运行；提供趋势视图/工具，比较两次运行的折叠率（`folded/nodes_before`）、
   规则命中变化与 `skipped` 比例（[79-p82-opt-run.md:221-224](79-p82-opt-run.md)）。
2. **`code_tree_node` SQL 模板**：把 `tree_query.py` 的 `kind`/`name`/`path` 三个筛选条件映射成
   参数化 SELECT/视图（`kind=`、`name LIKE '%...%'`、`path LIKE '...%'`、`LIMIT n`），
   与 `tree_import.py` 幂等导入配套，形成“JSON 离线查询 / SQL 库内查询”双通道
   （[78-p81-tree-query.md:205-207](78-p81-tree-query.md)）。
3. **tree 语言增强第二波**：JS `async` 箭头函数、箭头默认/解构/剩余参数、Go 分组
   `var ( ... )`/多名字声明；`stats()` 增 `tree_decorators` 字段（P80 遗留，
   [77-p80-tree-lang-enhance.md:192-204](77-p80-tree-lang-enhance.md)）。
4. **可选小项**：类生命周期计数（`ast_stats`/`tree_stats` 增 Constructor/Destructor 字段，
   需同步 smoke/文档）；类外定义/初始化列表建模；`gen` 类代码生成；真实 MySQL 冒烟导入
   tree 节点（含新 kind）。

## 8. 版本（占位）

- 改动文件：`src/code/code_parser.h`、`src/code/code_parser.cpp`（声明式成员、Constructor/
  Destructor、初始化列表跳过）、`src/code/code_tree.h`、`src/code/code_tree.cpp`
  （Constructor/Destructor 节点、help node kinds）；
  新增样例 `ai/code-package/validation/samples/class_members.cpp`、`samples/tree_ctor.cpp`
- 文档：`doc/code-database/80-p83-class-members.md`（本文）
- capability：`ai/code-package/validation/capability.json` 新增 `class-members` supported 一条
  （doc-worker9 自测 `capability=ok total=24 supported=23 partial=0 planned=1`；Lead 集成时复核）
- smoke：P82 441 + 新增 4 项 → **实测 445/445 PASS**
- commit：`Add class members to code parser and tree`
- tag：`code-package-p83`

## 9. 并行执行（子智能体）

| 角色 | 任务 | 范围 |
| --- | --- | --- |
| parser-worker3 | parser 声明式成员/构造/析构 + `samples/class_members.cpp` | `src/code/code_parser.h`、`src/code/code_parser.cpp`、新样例 |
| tree-worker4 | tree Constructor/Destructor + `samples/tree_ctor.cpp` | `src/code/code_tree.h`、`src/code/code_tree.cpp`、新样例 |
| doc-worker9 | 本文档 + capability | `doc/code-database/80-p83-class-members.md`、`capability.json` |
| Lead | smoke 断言、构建、回归、capability 复核、commit/push | `smoke.ps1`、构建门禁、git |

三个代码写域不重叠（parser/tree/文档+矩阵）；Lead 统一构建与回归。
