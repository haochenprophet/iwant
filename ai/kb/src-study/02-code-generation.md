# 02 代码生成 / 模板 / 语言工具链（src/code · src/class · src/main · src/template · src/syntax）

> 对象：`src/code`（Ccode）、`src/class`（Cclass）、`src/main`（Cmain）、`src/template/temp_def.h`、`src/syntax/syntax_def.h`、
> `batch/*.bat`、`ai/tools/*.py`（展开器/自迭代）、`ai/class-class/validation`（真引擎验证）。证据：源码 `path:line` 已核实，
> 运行产物为本机实测（2026-12-10），无法确认者标 **未确认**；未改 `src/`。

## 0. 一句话结论

iwant 的代码生成 = **三层公式 + 统一分派器 + 两套落地栈**：
① 单类骨架 `CLASS_H_TEMP/CLASS_CPP_TEMP`、测试 `MAIN_TEMP`、注册 `GLOBAL_CLASS_TEMP/ADD_ME_TEMP`（`src/template/temp_def.h:6-16`），包胶水 `G_CODE_*`（`src/code/code.h:32-44`）；
② 所有 CLI 命令对象由 `Object::dispatch_cmd` 按 `argv[1]` 在全局对象族中命中（`src/object/object.cpp:1551-1582`），一个 exe 同时提供 `class/main/code`；
③ 落地栈 A = C++ 引擎（Cclass/Cmain/Ccode 写文件），落地栈 B = Python（`code_macro_gen.py` 展开 `code_generate.h`、`iwant_selfgen.py` 拼 iwant 包）；
④ **`Cclass` 的 spec 模式已实现且可用**：`create_spec`（`src/class/class.cpp:191-314`）解析 `class Name : base { … }`，填 `CLASS_H_TEMP_SPEC/CLASS_CPP_TEMP_SPEC`（`temp_def.h:9,11`）；旧 `member_list/func_list/base_list` 仍是未填充的 name-first 占位。

## 1. 生成链路时序（batch → 统一 dispatch → Cclass/Cmain/Ccode）

### 1.1 清单层：batch/*.bat 是生成清单

`batch/tree.bat:1-7` 代表形态：`code class tree` / `code class tree_node` / `code main create_main tree` …
本次统计：`batch/` 共 **76 个 .bat**，67 个含 `code class`，合计 **1,559 条 class 行 / 1,565 条 main 行**；基本一一对应，
例外 `batch/sensor.bat`（87 类/93 main，多出的 main 无同名类）。代表：`security.bat`(181)、`satellite.bat`(169)、
`car.bat`(164)、`code.bat:2,69`(66)、`cstdio.bat`(50/50)。聚合头另由 `all_h_include.bat:4-18`、`build-all_h_include.bat:4-31` 目录扫描生成。
带"生成后验证"的批处理是 `batch/iwant.bat` 与 `batch/iwant_loop.bat`：前者 `:16-19` 对 12 轴类调 `code.exe class/main` → `:24` `iwant_selfgen.py --extend`
→ `:27` `build.ps1 -Stage 3` → `:30` `iwant_test.exe`；后者把验证放进 `iwant_selfgen.py --loop`。

### 1.2 分派层：一个 exe 承载多个命令对象

```text
batch/*.bat 的 `code ...`
  → src/code/code.cpp CODE_TEST main（:965-980）
       Ccode c; c.add_global_objects(); c.dispatch_cmd(argc, argv);   // :971-973
       add_global_objects → add_objects(Object*)（src/object/object.cpp:286-294）
         ← src/global/g_code_func.i:3-5  p->addMe(g_class.where()) …
         ← 全局对象定义 src/global/g_code.i:17-18(Cclass/Ccode)、:41(Cmain)
  → Object::dispatch_cmd（object.cpp:1551-1582）
       isMe(argv[1]) → deal_cmd(argc-1, &argv[1])      // :1557-1563
       否则遍历 family 递归 dispatch_cmd               // :1566-1579
       isMe = name 或 alias 精确相等（object.cpp:329-348）
```

于是 `code class X`→`Cclass`（alias "class"：`class.cpp:138-139`）、`code main create_main X`→`Cmain`（"main"：`main.cpp:13-14`）、
`code Ccode …`/`code code …`→`Ccode`（"code"：`code.cpp:18-19`）。`argv[1]` 是**命令对象名**、`argv[2..]` 才是对象参数——与 `deal_cmd(argc,argv)` 错位一层，是读清单最易误判处。

### 1.3 命令对象层（产物）

| argv[1] | 对象 | 入口 | 产物 |
| --- | --- | --- | --- |
| `class` | Cclass | `deal_cmd`（`class.cpp:332-364`）→`create`（:173-182）→`replace_temp(1)` | `<tag>.h`(CLASS_H_TEMP)、`<tag>.cpp`(CLASS_CPP_TEMP)，已存在不写（:350-360） |
| `class`+spec | Cclass | `is_spec`（:184-189）→`create_spec`（:191-314）→`write_spec_files`（:316-330） | 含基类/字段/方法/内联体的 `<Name>.h/.cpp`（CLASS_*_TEMP_SPEC） |
| `main` | Cmain | `deal_cmd`（`main.cpp:68-90`）→`create_main_cmd`（:30-59） | 向 `<tag>.cpp` 追加 MAIN_TEMP；`is_exist_func(f,"main")` 去重（:25-28、`file.cpp:451`） |
| `code` | Ccode | `deal_cmd`（`code.cpp:691-816`） | 语言工具链各 action；legacy create 位写 `g_code.h/i/func.i` |

Ccode 的 legacy create 位（`create_h/c/func`，`code.cpp:792-813`）依次走 `init_file`(:45-62)/`set_package_action`(:64-73)/
`create_head`(:128-186)/`create_action`(:75-107)/`create_tail`(:188-229)，由 `create_cmd`(:231-245) 用 `Cpath::list_s`
（`path.cpp:795-798`）列目录、`Cpath::execute(Object*)`（`path.cpp:843-852`）回调 `Ccode::func`（`code.cpp:109-117`）
逐文件写 `C[tag] g_[tag];` 与 `p->addMe(g_[tag].where());`。

### 1.4 实测证据与"旧二进制 ≠ 当前源码"

- `batch/code.exe class demo` 生成 `demo.h/demo.cpp`，与 `CLASS_H_TEMP` 逐字一致；随后 `code main create_main demo` 在 `.cpp` 尾部
  追加 `MAIN_TEMP`（含 `#include INCLUDE_ALL_H`、`WHERE_I;`），二次执行不重复（`is_exist_main` 生效）。
- 该二进制启动打印 `File:D:\github\iwant\src\code\code.cpp Function:main line=262`：由 `src/code/code.cpp` 构建，但行号与当前
  `code.cpp:965-980` 不符 → **旧修订构建**（具体提交 **未确认**）。
- 同一旧二进制跑 spec 模式（`code class "class zz : public Object { int x; }"`）：退出码 0、**不生成任何文件**——旧 Cclass 无 spec
  分支，`create()` 被 `is_definable` 拒绝后静默跳过（`class.cpp:177`）；当前源码构建的 `class_gen.exe` 正常生成（§4.1）。
  所有清单只用 `class/main` 两个命令对象（唯一例外是 legacy 的 `batch/code_message.bat:1`，见下条），**没有任何清单调用 spec 模式**。
- 旧二进制跑 legacy 胶水（`code Ccode . demo`）写出 `demo_g_code.h/i/func.i`（package 变体，含 `void demo_add_objects(Object *p)`），
  随后 `exit=11` 崩溃（打印 `object.cpp:1283 rejoin_signal`）；该路径在现行清单中仅 `batch/code_message.bat:1` 使用 → **未确认**当前构建是否仍崩溃。

## 2. 模板公式表（宏 → 占位符 → 消费者 → 产物）

### 2.1 类 / 测试 / 全局公式（`src/template/temp_def.h`）

| 宏（行） | 占位符 | 消费者（源码） | 产物 |
| --- | --- | --- | --- |
| `INCLUDE_ALL_H`(:4) | — | MAIN_TEMP 内联、Ccode 同类宏 | `all/all_h_include.h` |
| `MAIN_TEMP`(:6) | `[TAG] [tag]` | `Cmain::my_init`(`main.cpp:15`)→`tag_temp`(:50)→`f_append`(:55) | `#if <TAG>_TEST` 保护的 main |
| `CLASS_H_TEMP`(:7) | `[TAG] [tag]` | `Cclass::my_init`(`class.cpp:141`)→`create`(:179) | `<tag>.h` 空类 |
| `CLASS_H_TEMP_SPEC`(:9) | `[TAG][tag][base_spec][members][funcs]` | `create_spec`(`class.cpp:294-304`) | spec 头：基类+字段+方法声明 |
| `CLASS_CPP_TEMP_SPEC`(:11) | `[tag][TAG][ctor_inits][method_defs]` | `create_spec`(:295,305-312) | spec 源：构造初始化+方法定义 |
| `CLASS_CPP_TEMP`(:14) | `[tag]` | `Cclass::my_init`(:142)→`create`(:180) | `<tag>.cpp` 空实现 |
| `GLOBAL_CLASS_TEMP`(:15) | `[tag]` | `Ccode::create_action`(`code.cpp:78,86`) | `g_code.i` 的 `C[tag] g_[tag];` |
| `ADD_ME_TEMP`(:16) | `[tag]` | `Ccode::create_action`(:99-104) | `g_code_func.i` 的 addMe 行 |
| `DEFINE_NAMESPACE_TRMP`/`USING_NAMESPACE_TRMP`/`DEFINE_CLASS_TRMP`(:17-19) | `[tag]` | 仓库内无引用 | 遗留片段 |

替换机制（`src/object/object.cpp`）：`s_replace` 前向全量替换、空参数 -1（:734-754）；`toupper_replace` 把 tag/rep 都转大写后替换（:767-777）；
`replace_temp(1)` 先 `[TAG]→TAG` 再 `[tag]→tag`（:795-799）；`tag_temp` = `my_init` 复位 + `s_rep=tag` + `replace_temp(upper_s)`（:801-808）。
`Cclass::create` 对 `.h` 用 `replace_temp(1)`、对 `.cpp` 只做小写替换（`class.cpp:179-180`）。

### 2.2 包胶水公式（`src/code/code.h`）

| 宏（行） | 槽位 | 消费者 | 产物 |
| --- | --- | --- | --- |
| `GLOBAL_CODE_H/I/FUNC_I`(:26-28) | — | `init_file`(`code.cpp:52-60`) | `g_code.h/i/func.i` |
| `GLOBAL_CODE_FUNC_I_PACKAGE`(:29) | `%s`×1 | `create_tail`(:214) | `<pkg>_g_code_func.i` |
| `EXTERN_KEYWOED`(:30) | — | `my_init`(:26)、注释块(:92) | `\textern\t`（已注释、残留） |
| `G_CODE_H/I/FUNC_I_DEFINE`(:32-34) | — | `create_head`(:143,162,181) | guard |
| `G_CODE_H/I/FUNC_I_DEFINE_PACKAGE`(:39-41) | `%s`×2 | `create_head`(:136,155,174) | `<PKG>_G_CODE_*` guard |
| `G_CODE_ALL_H`/`_PACKAGE`(:35,42) | `%s`×1 | `create_head`(:144,157,138) | 聚合头 include |
| `G_CODE_ADD_OBJECT`/`_PACKAGE`(:36,43) | `%s`×1 | `create_head`(:182,176) | `void [pkg_]add_objects(Object *p)` 开头 |
| `G_CODE_ADD_OBJECT_H`/`_PACKAGE`(:37,44) | `%s`×1 | `create_tail`(:202,197) | 头内函数声明 |

`GLOBAL_CLASS`/`GLOBAL_CODE`（:24-25）**定义但无引用**；真正消费的是文件名宏 `GLOBAL_CODE_H` 等。仓库现有 **11 个 `*_g_code.i` 家族**
（cstdio/cstdlib/ctime/ctype/iwant/libc/math/message/operator/string/wchar），形态见 `src/ctype/ctype_g_code.h:1-5`。

### 2.3 语法宏（`src/syntax/syntax_def.h`）

| 宏（行） | 消费者 | 说明 |
| --- | --- | --- |
| `CLASS_SYNTAX`(:4) | `Cclass::my_init`(`class.cpp:140`)、`func` 打印(:167-171) | 声明文法：`[template_spec] class [decl_spec] tag[:base_list]{[member_list][func_list]}` |
| `MAKE_SYNTAX`(:5) | `src/make/make.cpp:7` | makefile 目标语法 |
| `TAG_SYNTAX`(:6) | `src/tag/tag.cpp:7` | tag 形态 |
| `BRACKET_SYNTAX`(:7) | `src/symbol/brackets.cpp:7` | 括号对 |
| `ENUM_SYNTAX`(:15) | `src/keywords/enum.cpp:6` | enum 语法 |
| `C_CPP_SYNTAX`/`URI_*`(:8-13) | — | 未逐一核实（**未确认**） |

`CLASS_SYNTAX` 里的 `template_spec/decl_spec/member_list/func_list/base_list` **没有任何代码填充**，只是语法说明。

### 2.4 扩展宏族（`src/code/code_generate.h`，新增）

| 宏（行） | 占位符 | 产物 |
| --- | --- | --- |
| `CG_CLASS_H_TEMP`(:28) / `CG_CLASS_CPP_TEMP`(:31) | `[TAG][tag][base][members][funcs]` / `[TAG][tag][ctor_body][method_defs]` | 带字段/方法的类头与源 |
| `CG_MAIN_TEMP`(:34) | `[TAG][pkg][main]` | 包级测试 main |
| `CG_ALL_H_PACKAGE`(:38) / `CG_G_CODE_{H,I,FUNC_I}_PACKAGE`(:41,44,47) | `[PKG][includes][globals][add_me]` + `%s` | 聚合头 + 注册三件套 |
| `CG_MAKEFILE_PACKAGE`(:51) | `[pkg]` | 包 Makefile |
| `CG_ACTION_{H,I}_PACKAGE`(:54,57) | `[PKG][pkg][action_bits][action_rows]` | 动作枚举/Action 表 |

**唯一消费者是 Python**：`ai/tools/code_macro_gen.py:34-54` 解析多行 `#define`，`:107-190` 生成 13 文件；`src/` 内**没有任何 C/C++ 引用 `CG_*`**（grep 核实）。
公式总账由 `ai/tools/template_formula_catalog.py:23-28` 扫描 4 个头生成 `ai/template-library/template_formulas.json`（**47 条**：class 2/spec-class 2/global 5/package-glue 12/extended 10/syntax 9/other 7，生成的 JSON 勿手改）。

## 3. Cclass spec 语法、解析细节与能力边界

### 3.1 双模式入口

- tag 模式：`is_spec` 为假（无 `{}`，`class.cpp:184-189`）→`create()`→空骨架；spec 模式：参数含 `{` 和 `}`（**仅此判据**，不校验是否真是类）
  →`create_spec`→`write_spec_files`（`deal_cmd:340-344`）。
- 幂等：`write_spec_files` 只在 `is_exist()==0` 时 `f_append`（:320-328），已存在文件**静默不覆盖**；`is_exist` 打印 `is_exist=N`（`file.cpp:110-121`），
  即 `selfgen_history.json` 里 `generate_log:"is_exist=0…"` 的来源。

### 3.2 支持的 spec 文法与真实产物

```text
class <Name> [: <base>[, <base>...]] {          // struct 前缀也接受（class.cpp:210-211）
    <type> <field> [= <default>];               // 字段
    <ret> <method>(<params>);                   // 方法声明
    <ret> <method>(<params>) { <inline body> }  // 内联方法体
}
```

输入 `ai/template-library/specs/selfgen_stage2.spec`（单行）：`class selfgen_time : public Object { long long tick; long long advance(long long delta) { this->tick += delta; return this->tick; } }`。
`class_gen.exe` 实测生成的 `selfgen_time.h/.cpp` 节选：

```cpp
namespace n_selfgen_time {
	class Cselfgen_time :public Object
	{
	public:
		Cselfgen_time(); ~Cselfgen_time(); int my_init(void *p=nullptr);
		size_t my_size() {return sizeof(Cselfgen_time); }
		long long tick;
		long long advance(long long delta);
	};
}
Cselfgen_time::Cselfgen_time() { this->my_init(); this->tick = 0; }
long long Cselfgen_time::advance(long long delta)
{
	this->tick += delta; return this->tick;
}
```

要点：类名统一加 `C` 前缀（`class.cpp:132`）、namespace `n_<原tag>`；字段 `= expr` 原样进构造（:106-109），无默认时 `string→""`、其余 `0`（:79-83）；
方法无内联体时非 `void` 补 `return 0;`（:127-130）；基类默认 `public Object`，未带访问符的多基类逐个补 `public `（:229-245）。

### 3.3 解析算法（`create_spec`，class.cpp:191-314）

① 取第一个 `{` 与最后一个 `}` 切 head/body（:194-209）；② head 去 `class `/`struct `、按首个 `:` 拆 name/base（:209-225）；
③ `class_name=class_last_identifier(name)`，同时设 `tag`（:226-227）；④ base 归一化（:229-245）；
⑤ body 扫描：`(`/`)` 计层级，遇 `{` 抓配对花括号作 `inline_body`（可吞其后 `;`），顶层 `;` 结束一条声明（:248-284）；
⑥ `class_emit_member`（:86-134）区分字段（写 `member`+`ctor_inits`）与方法（`funcs`+`method_defs`）；⑦ 填两份 SPEC 模板（:294-312）→`write_spec_files` 落盘。

### 3.4 能力边界（`class_gen.exe` 探针 + zig clang 编译实测）

| 输入 | 生成结果 | 编译结果 |
| --- | --- | --- |
| `int f(int a = 3);` | 声明与定义都带 `= 3` | error: redefinition of default argument |
| `int a[2] = {1, 2};` | 头 `int a[2] =;`、构造 `this->2] = 0;` | error: expected expression / unqualified-id |
| `probe3(); ~probe3();` | `int Cprobe3::probe3()` / `~ Cprobe3::probe3()` | error: type specifier required |
| `template<typename T> class X { T item; }` | 模板参数丢失 → `T item;` | error: unknown type name 'T' |
| `class X : public Object, Other {…}` | `:public Object, Other` | error: expected class name |
| `std::vector<int> v;` | `this->v = 0;`（`class_field_default` 只认 string） | error: no viable overloaded '=' |
| 已存在同名 `.h/.cpp` | 不覆盖、无提示 | 幂等=不能重新生成 |
| 嵌套类/多类 spec | 花括号被当方法体 | 不支持 |

另外：`create_spec` 的空指针检查在解引用之后（:193 用 `spec`、:208 才判 `spec==nullptr`），空指针路径不可达（UB 风险）；
`template_spec`（模板头）在 spec 模式完全不支持，只能 tag 模式+手写。

### 3.5 旧占位字段 vs 新解析

`class.h:20-27` 仍声明 `template_spec/decl_spec/tag/declarators/base_list/member_list/func_list`，但仓库内只有构造/`clear()` 使用
（`class.cpp:161-163,290-292`），**没有任何解析/填充**；`class.h:5-15` 的注释文法与 `CLASS_SYNTAX` 同样只是设计意图。新解析器改用字符串文本
（`base_spec/member_text/func_text/ctor_inits/method_defs`，`class.h:31-35`）绕过旧容器——旧字段是纯兼容残留，不是可用扩展点。

## 4. 自迭代闭环（生成 → 编译 → 断言 → history）

### 4.1 真实 Cclass 引擎闭环

`spec → class_gen.exe（class_gen.cpp:21-54 调 create_spec + write_spec_files）→ <Name>.h/.cpp → zig clang + 最小 Object/Cfile 桩
（selfgen_engine_loop.py:75-96）→ selfgen_test.exe 断言 → ai/class-class/selfgen_history.json（三阶段 2/2/3、iterations=3）`。
验证工程 `ai/class-class/validation/build.ps1:13-30` 先编 `class_test.exe`（13 条断言，覆盖 tag、spec 基类/字段/方法、内联体、多基类、幂等：
`harness_main.cpp:52-113`）与 `class_gen.exe`；本次实测 `CLASSGEN pass=13 fail=0`。三阶段升阶见 `selfgen_engine_loop.py:32-67`（fields→methods→inline-bodies），
失败即 break。边界：桩 `Object` 重新实现了 `s_replace/replace_temp/tag_temp/is_definable`（`stub_impl.cpp:224-322`），**不链接** `src/object/object.cpp`，
故验证的是 Cclass 解析/拼装逻辑；history 只记录，不驱动回滚或修正。

### 4.2 iwant 类库闭环

`batch/iwant.bat` 先用旧二进制生成 12 轴骨架 → `iwant_selfgen.py --extend`（:385-406）补 Ciwant 核心/`iwant_g_code.*`/聚合头/Makefile → `build.ps1 -Stage 3` → `iwant_test.exe`；
`--loop`（:409-431）三阶段"骨架→时空积分 API→注册"重新生成+编译+跑，`ai/iwant-class/selfgen_history.json` 记录 **16/32/33**（iterations=3）。
注意：模板是 Python 字符串常量（`AXIS_H/AXIS_CPP` :37-76、`CORE_*` :78-267、`g_code()` :309-323 直接拼 `iwant_g_code.i/func.i`），**不经过** `temp_def.h` 或 Ccode。

### 4.3 宏展开器闭环

`ai/tools/code_macro_gen.py:94-201` 读 JSON spec（`ai/code-package/tools/macro_spec.json`：2 类/3 字段/2 方法/2 动作），展开 `CG_*` 生成 13 文件；
`--build`（:219-239）用 zig 编译+运行断言；`ai/code-package/macro_gen_report.json` 记录 `MACROGEN pass=8 fail=0` 与 13 个文件 sha256 前 12 位（可复现钩子）。

### 4.4 三条闭环对比

| 闭环 | 引擎 | 输入 | 验证 | 记录 |
| --- | --- | --- | --- | --- |
| 真实模板引擎 | Cclass(C++) | `.spec` 文本 | zig 编译+13 断言（历史 2/2/3） | `ai/class-class/selfgen_history.json` |
| iwant 类库 | Python 字符串 | 固定 12 轴 | 编译+33 断言 | `ai/iwant-class/selfgen_history.json` |
| 宏公式展开 | Python 展开 `CG_*` | JSON spec | 编译+8 断言 | `ai/code-package/macro_gen_report.json` |

## 5. 扩展点与缺口

1. **`member_list` 原占位 vs 新解析**：`CLASS_SYNTAX`/`class.h:20-27` 的 `[member_list]` 等仍是 name-first 设计；新能力在 `create_spec` 字符串管线（`class.cpp:286-312`），旧容器无解析器填充——扩展时勿混用。
2. **`template_spec` 未实现**：`CLASS_SYNTAX:4` 模板头、`class.h:20` 字段均无代码支持；spec 模式遇 `template<...>` 静默丢参数（§3.4）。
3. **`CG_*` 未接入 C++**：`code_generate.h` 只有 Python 消费（src 无引用），`code_cli`/`Cclass` 行为不受其影响；`build_gen.ps1` 走的是另一条 actiongen 路线。
4. **actiongen 已接 CLI、未接模板**：`code_action.i:28` → `actiongen_cmd`(`code.cpp:525-532`) → `CcodeActionGen`（`code_actiongen.cpp:66-259`，从 `actions.kdb` 生成
   `code_action_gen.h/i` + check，经 `CcodeProc` 编译校验）；`code.cpp:2-6` 的 `CODE_ACTION_USE_GEN` + `build_gen.ps1:16-24` 可现场生成 compat 表再编 `code_cli_gen.exe`，smoke 覆盖（`smoke.ps1:262-290`）。
   **缺口**：内部是硬编码 `out <<` 字符串（`code_actiongen.cpp:143-181`），不复用 `temp_def.h`/`CG_*`，也不生成类体。
5. **selfhost 同样"已接 CLI、未接模板"**：`code.cpp:508-514`→`CcodeSelfGen`（`code_selfgen.cpp:58-196`）按 `word` 列表生成 `code_<word>.h/.cpp` 并逐个编译；头/源硬编码拼串（:110-121），
   smoke 覆盖 10 词（`smoke.ps1:205-235`），但不经过 `CLASS_*` 公式。
6. **batch 清单仍是 tag 模式**：67 份清单无 spec 调用；spec 能力只由 `class_gen.exe` 独立验证，未回到 `code.exe`（旧二进制不支持，§1.4）。
7. **两套胶水并存**：Ccode 的 `G_CODE_*`（`code.cpp:128-229`）与 `iwant_selfgen.py:309-323` 的 Python 拼串职责重叠，`CG_G_CODE_*_PACKAGE` 是第三份；统一方向=让 Cmain/Cclass/Ccode 都消费同一宏层，Python 只做变量绑定。
8. **错误反馈弱**：`Cclass::deal_cmd` 无论成败都 `return -1`（`class.cpp:363`）；`Cmain::create_main_cmd` 也恒 `-1`（`main.cpp:58`，`do_action` 忽略）；未知 action 才显式报错（`code.cpp:799-801`）。批处理无法据退出码判断 spec 失败（实测旧二进制 spec 静默无操作）。
9. **Cmain 路径隐患**：`main.cpp:42-47` 对 Windows 风格路径先 `strrchr(s,'/')` 得空再 `strrchr(空指针,'\\')`（`#if WINDOWS_OS` 分支）——`WINDOWS_OS=1` 构建下可能崩溃；仓库内无 `WINDOWS_OS` 的 `#define`（只在构建脚本 `-DWINDOWS_OS=1`），真实触发条件 **未确认**。
10. **生成不可再生 / 无编译反馈**：`write_spec_files` 与 tag 模式都"已存在则不覆盖"且无 `--force`，改 spec 后须手工删文件；模板引擎自身不调编译器（编译在 `selfgen_engine_loop.py`/`build.ps1` 侧），"生成器内建 verify"仍是缺口。
11. **数据驱动 vs 硬编码**：lexer/parser/tree 已知识库驱动（`code_knowledge.cpp:23`、`code_tree.cpp:1089`），但生成公式分散在 3 个 `#define` 头与 Python 常量，与 AGENTS §10"能进库的不硬编码"存在张力。

## 6. src/code 语言工具链速查（action 表 → 实现）

`code_action.i:10-39`：每行 `{action_class, t=BITn, relation, action, name, help}`，末尾全 0 锚点（:36），`CODE_ACTION_COUNT` 含锚点（:39）；
`get_action` 只按 name 线性匹配（`object.cpp:1048-1056`），`bit_and/equal` 等由 `is_action`（:980-998）解释；`code.cpp:2-6` 允许 `CODE_ACTION_USE_GEN=1` 换成生成表，所有子命令经 `do_action`（`code.cpp:668-689`）分发。

| CLI 词 | 实现（入口） | 说明 |
| --- | --- | --- |
| `create_h/c/func` | `create_cmd`(`code.cpp:231-245`) | legacy 胶水（BIT0-2） |
| `lang` `tokenize` `parse` | `knowledge_cmd`:376 / `CcodeLexer::scan`(`code_lexer.cpp:43`) / `CcodeParser::parse_file`(`code_parser.cpp:1781`) | kdb 知识库、词法、C 子集 AST |
| `store` `check` `ir` | `CcodeStore::load`(`code_store.cpp:27`) / `CcodeSemantic::check_file`(`code_semantic.cpp:280`) / `CcodeIR::build_file`(`code_ir.cpp:70`) | 校验/导出、两遍语义、AST→IR |
| `gen` `verify` `debug` `repair` | `CcodeGen::gen_file`(`code_gen.cpp:412`) / `CcodeVerify::verify_file`(`code_verify.cpp:74`) / `CcodeDebug::debug_file`(`code_debug.cpp:68`) / `CcodeRepair::repair_file`(`code_repair.cpp:102`) | IR→cpp/py、生成+语义+外部编译器、分阶段 trace、A/B 风格重试 |
| `selfhost` `actiongen` | `CcodeSelfGen`(`code_selfgen.cpp:172`) / `CcodeActionGen`(`code_actiongen.cpp:234`) | 词表→类+编译；actions.kdb→动作表+编译 |
| `scan` `opt` `tree`/`tree_find` `vcs` | `CcodeScan::scan_dir`(`code_scan.cpp:194`) / `CcodeOptimize::run`(`code_optimize.cpp:435`) / `Ccode_tree::build_file`(`code_tree.cpp:1089`) / `Ccode_vcs::run`(`code_vcs.cpp:65`) | 目录统计、规则门控优化、统一代码树/查询、内置 git 子集 |
| `class` `main` | `Cclass` / `Cmain`（非 Ccode 表） | 经 dispatch_cmd 分派 |

外部进程统一走 `CcodeProc::run`（`code_proc.cpp:33`），不 `system()/popen()`；selfhost/actiongen 的编译校验默认 `zig c++`（可由 `CODE_CC/CODE_INC` 覆盖，`code_selfgen.cpp:150-158`）。

## 7. 验证命令与本次实测

```powershell
powershell -File ai/class-class/validation/build.ps1 ; & ai/class-class/validation/class_test.exe   # CLASSGEN pass=13 fail=0（本次）
batch\code.exe class demo ; batch\code.exe main create_main demo                                     # tag/main 正常；旧二进制 spec 静默无操作
python ai/tools/selfgen_engine_loop.py        # 真实引擎三阶段；history 已存在 2/2/3
cmd /c batch\iwant.bat ; cmd /c batch\iwant_loop.bat        # iwant 类库；history 16/32/33
python ai/tools/code_macro_gen.py --out %TEMP%\macro_demo --build                                   # 13 文件 / MACROGEN pass=8
python ai/tools/template_formula_catalog.py   # 公式总账 47 条
```

本次未重跑 `ai/code-package/validation/*.ps1` 全套（属 src/code 包门禁，另有专门研究）；action/selfhost 的 smoke 覆盖来自 `ai/code-package/validation/smoke.ps1:205-290` 的脚本事实。
