# 94 P97：指针 / 引用与自定义类类型声明（parser）

> 前置：P79 C-like parser 类骨架（[76-p79-class-parser.md](76-p79-class-parser.md)）、
> P83 类成员声明 / 构造 / 析构（[80-p83-class-members.md](80-p83-class-members.md)）、
> P96 §6 第 1 条“`pointer-struct-class` 最小支持”路线
> （[93-p96-tools-check-mysql.md:466-471](93-p96-tools-check-mysql.md)）。
> P79 只到 class/struct/union 骨架、P83 补了类内声明式成员与构造/析构，但**指针/引用类型**与
> **自定义类类型变量**仍不识别：`int* data;` 在 `int` 之后撞上 `*` 报 `expected variable name`，
> `Widget* next;` 被当成乘法表达式 `Widget * next`，函数参数 `int* a` 直接报错。
> 本轮只改 C-like parser：类型后缀 `*`/`&` 进入 type 字符串；自定义类型按“首字母大写或已见类名”
> 启发式识别；覆盖变量声明、函数参数、类内成员。tree/gen/opt 语义与既有样例输出不变。
> 实现：ptr-worker（`src/code/code_parser.h/.cpp`、新增 `samples/ptr_struct.cpp`）；文档与能力矩阵：
> doc-worker23；smoke 2 项断言、构建、回归与提交由 Lead 集成（实测数字见 §5 占位）。
> 行号为 P97 落地版本基线（`code_parser.cpp` 1,147 行）；§1 引用的 P96 基线行号单独注明
> “改动前”，P96 基线数字为 doc-worker23 用改动前 `code_cli.exe` 实测。

## 1. 背景：类骨架与成员有了，指针与自定义类型仍缺

- P79 让 `parse_statement()` 识别 `class`/`struct`/`union`（改动前 `src/code/code_parser.cpp:93-96`）
  并进入 `parse_class()`（改动前 `:309-395`）；P83 又补了类内声明式成员、构造/析构与初始化列表
  跳过（[80-p83-class-members.md:48-84](80-p83-class-members.md)）。但**声明分支只认 8 个内建类型**：
  `is_type_word()`（改动前 `:53-58`，P97 后 `:54-59`）只接受
  `int/char/float/double/long/short/bool/void`。
- P96 基线（改动前）声明路径的三处硬约束：
  1. `parse_statement()` 的“类型词 + 名字”分支（改动前 `:246-259`）先看类型词，再看下一个 token
     是否 identifier；变量声明直接拼 `type.text + " " + name`（改动前 `:261-282`），中间没有位置
     放 `*`/`&`；
  2. `parse_function()` 的参数循环同样要求“内建类型词 + identifier”
     （改动前 `:547-557`），没有指针/引用位置；
  3. 自定义类型名（如 `Widget`）不是类型词，`parse_statement()` 会落到表达式分支
     （改动前 `:284-301`）。
- 因此三类真实写法失败或走错分支：
  - **内建类型 + 指针**：`int* data;` → `int` 被当类型词，下一个 token 是 `*`
    （`code_operator`），报 `error:5:5 expected variable name (near '*')`；
  - **指针参数**：`int add(int* a, Widget* b);` → 参数循环看到 `int` 类型词成立，但 pos+1 是 `*`
    而不是 identifier，报 `error:6:10 expected parameter type/name (near 'int')`，类体后续连续报错；
  - **自定义类型（含指针）**：`Widget* next;` / `Widget* global_widget;` 无声落入表达式分支，
    被解析成 `Binary * (Ident Widget, Ident next)`——**没有 error 行但 AST 是错的**；
    `Widget other;`（任务要求的非指针形态）同样落入表达式并在 `;` 处报错。
- P96 基线实测（2026-11-30，用与样例同构的临时文件跑 P96 的 `code_cli.exe`）：
  `ast_nodes=35 errors=15`、退出 1；错误行含 `error:5:5 expected variable name (near '*')`、
  `error:6:10 expected parameter type/name (near 'int')`、`error:6:13 ... (near '*')`、
  `error:8:4 ... (near '*')` 等；AST 里 `Widget* next` 与 `Widget* global_widget` 是
  `ExprStmt/Binary *`，函数声明是 `Error int add`，顶层 `int* global_ptr` 是
  `ExprStmt/Binary *`（左操作数 `Error`）；`Widget other;` 单独实测 `errors=1`、退出 1。
- 后果：真实头文件/样例里大量 `Type* p;`、`Type* f(Type* a, Type* b);` 写法解析失败；`opt` 用同一个
  parser 重解析（`src/code/code_optimize.cpp:428`），`parse_errors>0` 后退出 1，指针样例无法进入
  tree→opt→入库链路；capability 里的 `pointer-struct-class` 从早期版本起一直是 planned。
- 目标：只做**最小语法识别**（type 字符串保留 `*`/`&`），不建指针/引用/类型语义；既有 C++ 样例
  parse 输出不变；新增 2 条 smoke 断言（`parse pointer struct`、`opt pointer struct`）。

## 2. 设计

### 2.1 类型读取：`parse_decl_type()`（内建类型 + `*`/`&` 后缀）

- 新增 `parse_decl_type(std::string &type)`（`src/code/code_parser.cpp:76-95`）：先看当前 token 是
  内建类型词（`is_type_word()`，`:54-59`）还是自定义类型 identifier（`is_custom_type_name()`，
  `:64-70`）；是则 `++pos`（`:85`），再循环消费紧随的 `*`/`&`（`code_punct`/`code_operator` 按
  文本匹配，`:86-93`），把后缀直接拼进类型文本：`int` + `*` → `int*`、`Widget` + `*` → `Widget*`、
  `int` + `&` → `int&`、`Widget*&` 同理。当前 token 不能开始类型时返回 0 且 **pos 不变**
  （`:81-84`），因此可被 lookahead 与参数解析复用。
- 声明统一走新增 `parse_declaration()`（`:151-193`）：读类型后要求 identifier 名字（`:160-166`）；
  名字之后 `peek_n(1)` 是 `(` → `FunctionDecl`（value `type + " " + name`，`:167-175`）；否则
  `VarDecl`（value 同样拼接，`:176-178`），名字后数组走 `ArraySize`（`:179-189`）、`=` 初值
  （`:190`）、`;`（`:191`）。P97 前散在 `parse_statement()` 里的内建类型声明逻辑
  （改动前 `:246-282`）收进这一个函数，错误文案沿用 `expected variable name`（`:163`）。
- 函数参数改由新增 `parse_param()`（`:124-146`）：同样“类型 + 任意 `*`/`&` + 名字”，
  value = `type + " " + name`（`:143`）；`parse_function()` 的参数循环改为调用它
  （`:642-661`，调用点 `:652`），失败仍报 `expected parameter type/name`（`:654`）。
- 入口：`parse_statement()` 在 break/continue 之后、表达式分支之前用 `is_decl_start()`
  （`:381-384`）统一判定是否声明；类体循环（`parse_class()` `:447-486`）与顶层
  `parse_tokens()`（`:775-779`）都经 `parse_statement()`，因此类内成员与顶层声明同一路径。
- 指针/引用不产生额外节点；`ast_stats` 的 22 个固定字段不变（只改 VarDecl/Param 的 value 文本）。

### 2.2 自定义类型启发式与已见类名集合

- `is_custom_type_name()`（`:64-70`）判定一个 identifier 能否当类型名，三选一：
  1. 首字母大写 `A`–`Z`（`:67`）——覆盖“先使用后定义”的 `Widget other;`；
  2. 等于当前类名 `cur_class`（`:68`，P83 的类体上下文）；
  3. 在已见类名集合 `seen_classes` 里（`:69`）。
- `seen_classes` 是 `CcodeParser` 新成员（`src/code/code_parser.h:32`；头文件新增
  `#include <set>`，`:6`）：`parse_class()` 读到类名时插入（`:428`，与 P83 的 `cur_class` 同一处）；
  `my_init()`（`:21`）与 `parse_tokens()`（`:769`）清空，跨文件/多次解析不串类名；
  只增不删，嵌套类退出后类名仍保留。
- `is_decl_start()`（`:97-122`）做整条 lookahead：内建类型词直接返回真（`:110`，既有内建类型的
  报错行为不变）；自定义类型则临时调用 `parse_decl_type()` 读类型与 `*`/`&`、要求后随 identifier，
  再看名字的下一个 token 是否声明形状 `;` / `=` / `(` / `,` / `)` / `[`（`:118-121`），命中才
  交 `parse_declaration()`；否则 `pos` 还原（`:112-117`）走表达式分支——因此 `a * b;` 仍是乘法。
- 判定只看名字、不看真实类型表：首字母大写是主启发式，已见类名集合补小写类名 / `struct` 标签
  等场景；假阳性与假阴性见 §6。

### 2.3 覆盖位置

| 位置 | 形态 | 生成节点 | 落点 |
| --- | --- | --- | --- |
| 顶层 / 类体变量声明 | `int* p;`、`Widget* pw;`、`Widget w;`、`Widget w = ...;` | `VarDecl`（type 保留后缀） | `parse_statement()` → `parse_declaration()` `:381-384`、`:151-193` |
| 函数声明 / 定义 | `int add(int* a, Widget* b);`、`Widget* make(...)` | `FunctionDecl`（声明式无 Block，P83） | `parse_declaration()` `:167-175` + `parse_function()` |
| 函数参数 | `int* a`、`Widget* b`、`Widget& r` | `Param`（type 保留后缀） | `parse_param()` `:124-146` |
| 类内数据成员 | `int* data;`、`Widget* next;` | `VarDecl`（P83 类体循环不变） | `parse_class()` 类体 `:476-479` 回落 `parse_statement()` |

- 类体内的构造/析构识别优先于声明分支（P83 `is_ctor_or_dtor()` 在 `parse_class()` 内先判，
  `:471-475`），指针成员不会被误认成构造/析构。
- 数组：`int* p[3];`、`Widget* a[N];` 走既有 `ArraySize` 分支（`parse_declaration()` `:179-189`），
  后缀 `*` 在类型侧——本轮未写 smoke，属未断言边界。
- 位置沿用 P76 `mark()` 语义（`parse_declaration()` 在消费类型前 `mark()`，`:158`），
  `ast_positioned` 自动计入新节点。

### 2.4 与 gen / opt / tree 的关系

- **opt**：优化器用同一个 parser 重解析（`src/code/code_optimize.cpp:423-428`），
  指针样例 `parse_errors=0` 后正常进入折叠与 `opt_stats`（`:463-466`）；指针声明不产生常量表达式，
  `folded=0`。
- **gen**：`gen_ast()`/`gen_file()` 顶层把 `FunctionDecl` 生成函数、其余节点（含顶层 VarDecl）
  经 `emit_stmt()` 放进 main 骨架（`src/code/code_gen.cpp:393-399`、`:447-453`）。
  实测 `opt samples/ptr_struct.cpp cpp` 生成：

  ```cpp
  int main()
  {
  	// unsupported node ClassDecl
  	int* global_ptr;
  	Widget* global_widget;
  }
  ```

  顶层指针声明被原样带出，类内指针成员不生成（`ClassDecl` 仍是 unsupported node）。
  P97 不承诺类/指针代码生成语义。
- **tree**：P97 不改 `code_tree.cpp`；tree 侧对指针声明的识别维持既有行为，本轮无 tree 断言；
  `tree_opt` / `tree_flow` 链路不受影响。
- **check / verify / debug**：语义层（`code_semantic.cpp` 等）不感知指针类型，本轮不做类型检查。

### 2.5 内部结构

| 位置 | 内容 | 作用 |
| --- | --- | --- |
| `src/code/code_parser.h:6`、`:32` | `#include <set>`、`seen_classes` 成员 | 已见类名集合 |
| `src/code/code_parser.h:52-55`、`:60` | `is_custom_type_name` / `parse_decl_type` / `is_decl_start` / `parse_param` / `parse_declaration` 声明 | P97 新增 helper |
| `src/code/code_parser.cpp:61-70` | `is_custom_type_name()` | 首字母大写 / `cur_class` / `seen_classes` |
| `src/code/code_parser.cpp:72-95` | `parse_decl_type()` | 内建或自定义类型 + `*`/`&` 后缀 |
| `src/code/code_parser.cpp:97-122` | `is_decl_start()` | 自定义类型声明 lookahead（pos 还原） |
| `src/code/code_parser.cpp:124-146` | `parse_param()` | 参数类型保留 `*`/`&` |
| `src/code/code_parser.cpp:148-193` | `parse_declaration()` | VarDecl / FunctionDecl 统一入口 |
| `src/code/code_parser.cpp:381-384` | `parse_statement()` 声明分支 | 顶层/类体共用 |
| `src/code/code_parser.cpp:642-661` | `parse_function()` 参数循环 | 调 `parse_param()`（`:652`） |
| `src/code/code_parser.cpp:21`、`:428`、`:769` | `my_init()` / `parse_class()` / `parse_tokens()` | `seen_classes` 清空 / 记录 / 清空 |
| `ai/code-package/validation/samples/ptr_struct.cpp` | 新样例（§3） | smoke `parse pointer struct` |
| `ai/code-package/validation/smoke.ps1:1218-1221` | 新增 2 项断言 | `parse pointer struct` / `opt pointer struct` |

## 3. 样例与预期 AST

新增 `ai/code-package/validation/samples/ptr_struct.cpp`（内容按任务固定）：

```cpp
class Widget {
public:
	int value;
	Widget* next;
	int* data;
	int add(int* a, Widget* b);
};
int* global_ptr;
Widget* global_widget;
```

实测 `parse` 输出（AST 结构；数字见本节末实测注与 §5）：

```text
Program
  ClassDecl class Widget
    VarDecl int value
    VarDecl Widget* next
    VarDecl int* data
    FunctionDecl int add
      Param int* a
      Param Widget* b
  VarDecl int* global_ptr
  VarDecl Widget* global_widget
```

- `VarDecl Widget* next` / `VarDecl int* data`：类内指针字段，类型字符串保留 `*`；
- `FunctionDecl int add`：声明式成员，**无 Block 子节点、无 Error**，参数 2 个（P83 行为）；
- `Param int* a` / `Param Widget* b`：参数类型保留 `*`；
- 顶层 `VarDecl int* global_ptr` / `VarDecl Widget* global_widget`：内建指针与自定义类型指针；
- `errors=0`、退出 0；实测 `ast_nodes=10 ast_total=10 ast_positioned=10`
  （Program 1 + ClassDecl 1 + VarDecl 5 + FunctionDecl 1 + Param 2）；
  对应 `ast_stats` 中 `VarDecl=5 FunctionDecl=1 Param=2`，其余类型为 0。

`opt` 实测：`opt pointer struct` → 退出 0、`parse_errors=0`、`folded=0`。

> 以上数字由 doc-worker23 用独立编译的临时 `code_cli.exe`（与 `build.ps1` 同一源列表，输出到
> `%TEMP%`，2026-11-30）实测：`parse` → `ast_nodes=10 errors=0`、退出 0，AST 与上表一致；
> `opt` → `opt_stats folded=0 if_removed=0 identities=0 dead_removed=0 nodes_before=10
> nodes_after=10 parse_errors=0`、退出 0。正式 `build.ps1` / `smoke.ps1` 集成数字由 Lead 填 §5。

### 3.1 使用命令

以下在仓库根 `E:\github\iwant` 执行；`code_cli.exe`、`samples/`、`knowledge/` 位于
`ai\code-package\validation\` 下。

```powershell
# 1) parser：指针 / 引用 + 自定义类类型
ai\code-package\validation\code_cli.exe parse `
  ai\code-package\validation\samples\ptr_struct.cpp `
  ai\code-package\validation\knowledge\cpp.kdb

# 2) opt 重解析同一样例（预期 parse_errors=0、退出 0）
ai\code-package\validation\code_cli.exe opt `
  ai\code-package\validation\samples\ptr_struct.cpp `
  ai\code-package\validation\knowledge\cpp.kdb cpp
```

## 4. 兼容性（既有样例与输出格式不变）

| 范围 | P96 基线 | P97 后 |
| --- | --- | --- |
| 既有 C++ parse 样例（`bad.cpp`/`class_members.cpp`/`deadcode.cpp`/`dowhile.cpp`/`forloop.cpp`/`functions.cpp`/`functions_bad.cpp`/`loop_break.cpp`/`lvalue.cpp`/`lvalue_bad.cpp`/`opt_range.cpp`/`optimize.cpp`/`sample.cpp`/`sem_bad.cpp`/`switch.cpp`/`tree_ctor.cpp`/`tree_sample.cpp`，共 17 个） | 各自的 `ast_nodes`/`errors` 断言 | 逐字节一致（doc-worker23 用 P96 `code_cli.exe` 与新临时 exe 逐个对比：17/17 相同，仅新增 `ptr_struct.cpp` 不同；Lead 正式构建再复核 `<!-- LEAD: ... -->`） |
| `class_members.cpp`（P83 构造/析构/声明式成员） | 见 [80-p83-class-members.md](80-p83-class-members.md) | 不变；构造/析构识别仍在声明分支之前（doc-worker23 对比相同） |
| 表达式乘法 `a * b`、`i * 2` | `Binary *` | 不变（小写变量不进自定义类型判定；临时实测 `a * b;` 仍为 `Binary *`） |
| 负样例 `bad.cpp`/`functions_bad.cpp`/`lvalue_bad.cpp`/`sem_bad.cpp` | 各自 `errors`/退出码断言 | 不变（含在 17 个逐字节一致样例内） |
| Python 样例（P34–P39） | Python parser 独立分支 | 不变（不经过 C-like 声明分支） |
| AST 统计格式 `ast_stats` / `ast_total` / `ast_positioned` | 固定字段 | 字段不变；指针/自定义类型只改 value 文本 |
| tree / `code_tree/1` JSON / tree 统计 | P96 输出 | 不改 `code_tree.cpp`；样例不在 tree smoke 中 |
| gen / opt | opt 语义不变；gen 只生成顶层 FunctionDecl 与顶层 VarDecl | opt 解析通过；gen 不生成类内指针成员 |
| capability.json | 32 项（supported 30 / planned 2） | 32 项（supported 31 / planned 1） |

既有样例的逐字节对比由 doc-worker23 临时验证（17/17），正式 `build.ps1`/`smoke.ps1` 数字由
Lead 在集成时复核（§5）。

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
| `smoke.ps1` 全量 | P96 基线 485 + 新增 2 项（`parse pointer struct`、`opt pointer struct`）= 487，`fail=0` | **pass=487 fail=0** |
| smoke `parse pointer struct`（`smoke.ps1:1218-1219`） | 退出 0、`errors=0`，输出含 `VarDecl Widget* next`、`VarDecl int* data`、`VarDecl Widget* global_widget` | **PASS** |
| smoke `opt pointer struct`（`smoke.ps1:1220-1221`） | 退出 0、`parse_errors=0` | **PASS** |
| `parse ptr_struct.cpp` | `ast_nodes=10 errors=0`、退出 0、AST 结构见 §3 | **实测 `ast_nodes=10 errors=0`、退出 0** |
| 既有样例回归 | 17 个既有 `samples/*.cpp` parse 输出逐字节一致 | **PASS（17/17 一致）** |
| `opt` 指针样例 | `parse_errors=0`、退出 0、`folded=0` | **PASS（parse_errors=0、folded=0）** |
| `capability_check.py` | `pointer-struct-class` 升 supported：`total=32 supported=31 partial=0 planned=1` | **实测（doc-worker23）：`capability=ok total=32 supported=31 partial=0 planned=1`** |
| `json.load(capability.json)` | JSON 合法，items=32 | **实测（doc-worker23）：`json=ok items=32`** |

> 说明：P97 只改 parser 类型识别与 1 个新样例，不改 `src/code/code_tree.cpp`、动作表、表结构；
> smoke 新增 2 项断言由 Lead 添加；既有工具语义不变。因此 P96 的 485 项应零回归；
> 构建/smoke 的集成数字由 Lead 填实测。

## 6. 限制（如实）

- **模板 / 智能指针不支持**：`template <...> class A` 仍不解析（P79 §5 沿用）；
  `std::unique_ptr<Widget>`/`std::shared_ptr<Widget>` 含模板实参与 `<>`，本轮不识别；
  预处理未建模，`#include`/宏也不在覆盖范围（会报错）。
- **多重指针 / 引用只拼文本**：`parse_decl_type()` 的后缀循环按 token 逐个拼接，`int**` /
  `Widget*&` 都能解析成 VarDecl/Param（doc-worker23 临时实测 `int** pp;` → `VarDecl int** pp`、
  `int& r;` → `VarDecl int& r`、参数 `int& a` / `int** b` 均生成 Param），但没有指针层级、
  指向关系、可空性、别名/生命周期语义；smoke 只断言单层 `*`，`&` 与多重指针属未断言边界。
- **继承语义不建模**：`class Derived : public Base` 的基类列表仍只跳到 `{`（P79/P83 限制）；
  指针的派生/基类转换、虚函数、多态调用一律不校验；`Widget*` 与 `Base*` 在 AST 里只是不同文本。
- **`Widget other;` 只是声明**：不会构造/析构、不检查拷贝/移动构造、不检查是否可默认构造；
  `Widget other = f();` 的 `f()` 按表达式解析、不做类型检查；`Widget* p = new Widget();` 的
  `new` 不在词法关键字表，doc-worker23 临时实测 `errors=1`、退出 1，不在覆盖范围。
- **自定义类型启发式是名字判定**：只看“首字母大写 / 已见类名”，不看真实类型表；
  - 假阴性：小写类名“先使用后定义”失败（doc-worker23 临时实测：`widget w;` 在 `class widget`
    之前 → `ExprStmt Ident w`、`errors=1`、退出 1）；`typedef`/`using` 别名、`enum`、
    `namespace` 成员类型不识别；
  - 假阳性：大写变量乘法会被按声明解析（临时实测 `Counter * k;` → `VarDecl Counter* k`、
    `errors=0` 但 AST 语义错）；`Widget * next` 这类歧义按声明处理；
  - 已见类名集合只在单次 `parse_tokens()` 内有效，跨文件不共享。
- **限定符 / 复杂声明不支持**：`const`/`static`/`virtual`/`inline`/`unsigned`/`long long`、
  `const Widget*`/`Widget* const`、函数指针、成员指针、指向数组的指针、`auto`、
  `[[attr]]` 等仍报错或走错分支（P83 限制沿用）；doc-worker23 临时实测 `const Widget* p;`、
  `unsigned int n;` 均 `errors=1`（限定符 token 落 Error/Ident，后面的声明仍被解析），
  `int (*fp)(int);`、`std::unique_ptr<Widget> p;` 大量报错、`auto x = 1;` 走 `Assign` + 错误。
- **tree 侧不改**：P97 只覆盖 parser AST；tree 对指针声明与自定义类型的识别维持既有启发式，
  本轮没有 tree smoke 断言，`tree_query`/`tree_stats` 数据不反映指针类型。
- **gen 不生成类/指针语义**：`gen` / `gen_ast` 顶层把 `FunctionDecl` 生成函数，其余节点（含顶层
  指针 VarDecl）经 `emit_stmt()` 放进 main 骨架；`ClassDecl` 输出
  `// unsupported node ClassDecl`，类内指针成员不生成（`src/code/code_gen.cpp:393-399`、
  `:447-453`）；P97 不承诺代码生成。
- **smoke 覆盖窄**：新增 2 项只验证样例成功解析 + opt 可重解析；`Widget other;`、引用、多重指针、
  数组指针、`function pointer` 等边界没有断言（为未断言边界，需实测确认）。
- **无数据库 / DDL 变更**：本轮不涉及 SQL 表结构与导入工具，`code_tree_node` 不记录指针类型。

## 7. 下一轮建议（P98）

1. **SQL 模板执行覆盖**：把 `code_v3_tree_query.sql` 的 5 条只读模板接成可执行（参数化查询 +
   SQLite/MySQL 双跑对照），对照 `tree_sql_query` 的 5 类查询结果，把“SQLite 通过 ≠ MySQL 通过”
   的边界写实（P96 §6 第 3 条）。`mysql-smoke` 仍因本机无实例保持 planned。
2. **最终归档**：P97 收口文档（如 `95-p98-final-archive.md`）、`README`/`DEVELOPER-GUIDE`/
   `AGENTS.md`/`ai/kb/25-code-database-kb.md` 同步工具清单、capability 终版计数与历史 tag 表；
   此后只做维护性修复，不再扩 CLI 语义（P96 §6 第 5 条）。
3. **capability 全量复核**：32 条逐条核对 sample 存在、smoke 标签可匹配、note 与实现一致；
   重点复核 `mysql-smoke`（planned，等 MySQL 8 环境）与 P97 新升 supported 的
   `pointer-struct-class`；修掉 P93 起记录过的“capability_check 只做文件存在 + 字符串匹配”弱点。

## 8. 版本（占位）

- 修改：`src/code/code_parser.h`、`src/code/code_parser.cpp`（ptr-worker，task-70；`*`/`&` 类型后缀、
  自定义类型启发式、参数与类内成员声明；`code_parser.cpp` 1,052 → 1,147 行、`code_parser.h`
  86 → 93 行）
- 新增：`ai/code-package/validation/samples/ptr_struct.cpp`（ptr_struct 样例，§3）
- 修改：`ai/code-package/validation/smoke.ps1`（Lead；新增 2 项断言
  `parse pointer struct` / `opt pointer struct`，`:1218-1221`；485 → 487）
- 文档：`doc/code-database/94-p97-pointer-struct.md`（本文，doc-worker23）
- capability：`ai/code-package/validation/capability.json` 的 `pointer-struct-class` 由 planned 升
  supported（sample `samples/ptr_struct.cpp`、smoke `parse pointer struct`；32 条：
  supported 30 → 31、planned 2 → 1；doc-worker23 自测
  `capability=ok total=32 supported=31 partial=0 planned=1`、`json=ok items=32`）
- build：**0 error / 0 warning**
- commit：`Add pointer and struct type parsing`
- tag：`code-package-p97`

## 9. 并行执行（子智能体）

| 角色 | 任务 | 范围 |
| --- | --- | --- |
| ptr-worker | parser 指针/引用 + 自定义类型 + 新样例 | `src/code/code_parser.h`、`src/code/code_parser.cpp`、`samples/ptr_struct.cpp` |
| doc-worker23 | 本文档 + capability `pointer-struct-class` | `doc/code-database/94-p97-pointer-struct.md`、`capability.json` |
| Lead | smoke 2 项断言、构建、回归、capability 复核、commit/push | `smoke.ps1`、构建门禁、git |

代码写域（parser+样例）与文档/矩阵写域不重叠；capability 的 sample 指向新样例、smoke 标签指向
Lead 新增的 smoke 断言，两者分别由 `capability_check.py` 与 `smoke.ps1` 校验。
