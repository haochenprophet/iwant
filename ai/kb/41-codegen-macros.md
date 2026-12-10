# 41 batch × code class × GLOBAL_* 宏：代码生成机制彻底整理

> 对象：`E:\github\iwant\batch`（67 份 legacy `code.exe` 生成清单）、`src/code`（Ccode 代码工具链）、
> `src/template/temp_def.h`（类/测试模板）、`src/code/code.h`（`GLOBAL_*` / `G_CODE_*` 包胶水宏）。
> 关联：`ai/kb/40-iwant-selfgen.md`（L0–L4 能力与自迭代路线）、`doc/iwant-class/01-iwant-class-library.md`。
> 新增实验：`src/code/code_generate.h`（扩展宏族）+ `ai/tools/code_macro_gen.py`（宏展开器）。

## 0. 一句话结论

iwant 的代码生成是**三层公式叠加**：

```text
类模板公式 (temp_def.h: CLASS_H_TEMP / CLASS_CPP_TEMP / MAIN_TEMP)
   + 包胶水公式 (code.h: GLOBAL_CLASS_TEMP / G_CODE_* / *_PACKAGE)
   + 清单驱动 (batch/*.bat 逐行 code class X / code main create_main X)
= 一个包的全部 .h/.cpp + all_h_include + g_code.h/i/func.i (+ Makefile)
```

本次把它整理成可查的清单/宏表，并新增 `code_generate.h` 宏族与 `code_macro_gen.py` 展开器，
用**扩展 #define 公式**而不是硬编码字符串来生成带字段、方法、动作表的类（演示 13 文件 / 8 断言全绿）。
**引擎归属已核实**：`batch/code.exe` 由 `src/code/code.cpp` 的 `CODE_TEST` 入口构建，
`dispatch_cmd` 按 argv[1] 把 `class` 分派给 `src/class/Cclass`、`main` 分派给 `src/main/Cmain`、
`code` 分派给 `src/code/Ccode`；模板公式在 `src/template/temp_def.h`，语法模板在
`src/syntax/syntax_def.h`（详见 §5）。
## 1. batch 清单盘点（67 份，1559 个类）

机器目录：`ai/code-package/batch_catalog.json`（由 batch 文件正则解析，字段 classes/mains/class_names）。

| 清单 | 类数 | 清单 | 类数 | 清单 | 类数 |
| --- | ---: | --- | ---: | --- | ---: |
| `security.bat` | 181 | `satellite.bat` | 169 | `car.bat` | 164 |
| `ocean.bat` | 96 | `sensor.bat` | 87 | `operator.bat` | 77 |
| `code.bat` | 66 | `message.bat` | 59 | `radar.bat` | 58 |
| `spaceport.bat` | 57 | `home.bat` | 53 | `earth.bat` | 50 |
| `cstdio.bat` | 50 | `deploy.bat` | 40 | `materiel.bat` | 38 |
| `cstdlib.bat` | 36 | `ctype.bat` | 33 | …（其余 47 份各 1–27 类） | — |

合计 **67 份清单 / 1,559 个 `code class` 行**，每行后基本都跟一条
`code main create_main <同名>`（`sensor.bat` 例外：87 类 vs 93 main）。

清单语法（legacy `code.exe`）：

```bat
code class <tag>              :: 生成 <tag>.h / <tag>.cpp 骨架
code main create_main <tag>   :: 在 <tag>.cpp 追加受 #if <TAG>_TEST 保护的测试 main
```

`iwant.bat` 沿用同一语法（12 轴类），由后续工具补核心/注册（见 kb40）。

## 2. 类模板公式（src/template/temp_def.h）

| 宏 | 生成内容 | 变量 |
| --- | --- | --- |
| `INCLUDE_ALL_H` | `"all/all_h_include.h"` | — |
| `CLASS_H_TEMP` | 头文件：`#ifndef [TAG]_H` + `namespace n_[tag]` + `class C[tag] :public Object` + 构造/析构/`my_init`/`my_size` + `using namespace` | `[TAG]`、`[tag]` |
| `CLASS_CPP_TEMP` | cpp：`#include "[tag].h"` + `my_init`（设 `name="C[tag]"`、`alias="[tag]"`）+ 构造/析构 | 同上 |
| `MAIN_TEMP` | `#ifndef [TAG]_TEST` / `#define [TAG]_TEST 0//1` + `#if [TAG]_TEST` + `#include INCLUDE_ALL_H` + `main` | `[TAG]` |
| `GLOBAL_CLASS_TEMP` | `\tC[tag] g_[tag];\n`（g_code.i 的全局对象行） | `[tag]` |
| `ADD_ME_TEMP` | `\tp->addMe(g_[tag].where());\n`（g_code_func.i 的注册行） | `[tag]` |
| `DEFINE_NAMESPACE_TRMP` / `USING_NAMESPACE_TRMP` / `DEFINE_CLASS_TRMP` | 命名空间/using/类声明片段 | `[tag]` |

生成物中 `tree.cpp`/`tree.h` 是"模板 + 手写业务"混合样板：`Ctree`/`tree_node`/`tree_func`
骨架来自模板，`traversal()`、`operator +=`、测试 main 由人补写。

## 3. 包胶水公式（src/code/code.h）

每条约定的作用（括号内为 package 变体）：

| 宏 | 默认（单包） | 带包名变体 |
| --- | --- | --- |
| `GLOBAL_CLASS` / `GLOBAL_CODE` / `GLOBAL_CODE_H/I/FUNC_I` | `"global_class"`、`"g_code"`、`g_code.h/i/func.i` 文件名 | `GLOBAL_CODE_FUNC_I_PACKAGE "%s_g_code_func.i"` |
| `G_CODE_H_DEFINE`（`_PACKAGE`） | `#ifndef G_CODE_H\n#define G_CODE_H\n` | `#ifndef %s_G_CODE_H …` |
| `G_CODE_I_DEFINE`（`_PACKAGE`） | `#ifndef G_CODE_I\n#define G_CODE_I\n` | `#ifndef %s_G_CODE_I …` |
| `G_CODE_FUNC_I_DEFINE`（`_PACKAGE`） | `#ifndef G_CODE_FUNC_I …` | `#ifndef %s_G_CODE_FUNC_I …` |
| `G_CODE_ALL_H`（`_PACKAGE`） | `\t#include "all_h_include.h"\n` | `\t#include "%s_all_h_include.h"\n` |
| `G_CODE_ADD_OBJECT`（`_PACKAGE`） | `void add_objects(Object *p)\n{\n` | `void %s_add_objects(Object *p)\n{\n` |
| `G_CODE_ADD_OBJECT_H`（`_PACKAGE`） | `\tvoid add_objects(Object *p);\n` | `\tvoid %s_add_objects(Object *p);\n` |
| `EXTERN_KEYWOED` | `\textern\t`（g_code.h 里生成 extern 声明用） | — |

实际产物（以 `src/ctype/` 为例，11 个 `*_g_code.i` 家族之一）：

```c
// ctype_g_code.h
#ifndef CTYPE_G_CODE_H
#define CTYPE_G_CODE_H
    #include "ctype_all_h_include.h"
    void ctype_add_objects(Object *p);
#endif
// ctype_g_code.i
#include "ctype_all_h_include.h"
    Cctype  g_ctype ;
    Cisalnum g_isalnum ;
    ...
    #include "ctype_g_code_func.i"
// ctype_g_code_func.i
void ctype_add_objects(Object *p) { p->addMe(g_ctype.where()); ... }
```

仓库现有 11 个 g_code 家族：`cstdio/cstdlib/ctime/ctype/libc/math/message/operator/string/iwant`
（以及 `template` 之外的通用 `g_code` 机制）。包级聚合头由 `all_h_include.bat` /
`build-all_h_include.bat`（目录 → `all_h_include.h` / 分包 `*_all_h_include.h`）维护。

## 4. 当前 Ccode 的 create 流程（源码事实）

`src/code/code.cpp` + `code.h`：

1. `Ccode::do_action` 根据 `code_action.i` 取动作位；`create_h/create_c/create_func` 是
   `bit_and` 组合位（`CodeAtcionClass::create`）；
2. 旧式调用（无动作词）→ 全部 create 位；`init_file(argv[1])` 定目标路径，
   `argc>2` 时 `set_package_action()` 用 `argv[2]` 作为包名；
3. `create_cmd(argc, argv)`：从参数末尾开始 `Cpath::list_s()` 列目录文件名，
   对每个文件 `execute()` 回调 `Ccode::func/create_action`；
4. `create_head()` / `create_action()` / `create_tail()` 用 `G_CODE_*` 宏写
   `g_code.h` / `g_code.i` / `g_code_func.i`（全局对象 `C[tag] g_[tag];`、`addMe` 行）：
   - 头部：`G_CODE_H_DEFINE(_PACKAGE)` + `G_CODE_ALL_H(_PACKAGE)` + `G_CODE_ADD_OBJECT_H(_PACKAGE)`；
   - 主体：`GLOBAL_CLASS_TEMP`/`EXTERN_KEYWOED` 生成全局对象/extern；
   - 尾部：`ADD_ME_TEMP` 生成注册、`G_CODE_FUNC_I_DEFINE` 收尾；
5. 类文件本身（.h/.cpp）由**模板层** `CLASS_H_TEMP/CLASS_CPP_TEMP/MAIN_TEMP` 生成
   （legacy `code.exe` 的 `class`/`main` 模式；当前源码未包含该模式，见 §5）。

> 结论：`GLOBAL_*` 负责"包胶水"，`temp_def.h` 负责"单类文本"，`code_action.i` 负责"动作位"。
> 三者的组合就是完整的包生成；扩展点也分别在这三层。

## 5. 生成引擎的真实归属（已核实）

### 5.1 `batch/code.exe` 是统一调度器

`src/code/code.cpp` 的 `CODE_TEST` 入口：

```cpp
int main(int argc, char *argv[])
{
    Ccode c;
    c.add_global_objects();          // 装载全局对象宇宙
    c.dispatch_cmd(argc, argv);      // 按 argv[1] 分派命令对象
}
```

`Object::dispatch_cmd`（`src/object/object.cpp:1551`）用 `isMe(argv[1])` 命中命令对象，否则遍历
`family`；因此同一个 exe 可执行多条命令：

| argv[1] | 命令对象 | 源码 | 行为 |
| --- | --- | --- | --- |
| `class` | `Cclass` | `src/class/class.cpp` | `deal_cmd` 为每个 tag 写 `<tag>.h/.cpp`（`CLASS_H_TEMP/CLASS_CPP_TEMP`） |
| `main` | `Cmain` | `src/main/main.cpp` | `create_main` 动作向已有 `.cpp` 追加 `MAIN_TEMP`（`is_exist_func(...,"main")` 去重） |
| `code` | `Ccode` | `src/code/code.cpp` | 生成/校验/树/优化/VCS；legacy create 写 `g_code.h/i/func.i` |

这解释了 `batch/code.exe` 内出现 `create_main`、`[template_spec]`、`create_h/c/func` 的原因：
它们来自 **class/main/code 三个包** 的字符串，并不是"缺失的独立生成器"。
此前"旧二进制与当前源码不同源"的结论**错误**，现更正：同一 exe = 当前 `code.cpp` + 其他包对象，
通过 `add_global_objects()/dispatch_cmd` 组合。

### 5.2 Cclass 的真实生成逻辑（src/class/class.cpp）

```cpp
int Cclass::deal_cmd(int argc, char *argv[])
{
    do{
        argc--;
        if(argc<1) break;
        if(this->create((void *)argv[argc])) continue;  // 1) 替换模板
        this->f_name=argv[argc]; this->f_name+=".h";    // 2) 不存在才写 .h
        if(0==this->is_exist()) this->f_append((char *)this->temp.c_str());
        this->f_name=argv[argc]; this->f_name+=".cpp";  // 3) 不存在才写 .cpp
        if(0==this->is_exist()) this->f_append((char *)this->cpp_temp.c_str());
    }while(argc>0);
}
```

- `Cclass::create`（class.cpp:40）：`is_definable(tag)` → `s_rep=tag` → `replace_temp(1)`
  （大小写各替换一次 `[TAG]/[tag]`）→ 对 `cpp_temp` 做同样替换；
- `Object::replace_temp(int upper_s)`（object.cpp:795）→ `toupper_replace` + `s_replace`；
- 模板：`CLASS_H_TEMP` / `CLASS_CPP_TEMP`（src/template/temp_def.h）；
- 语法：`CLASS_SYNTAX`（src/syntax/syntax_def.h）
  `[template_spec] class [decl_spec] tag[:base_list] { [member_list] [func_list] }[declarators];`
- **关键缺口**：`member_list/func_list/base_list/decl_spec` 只声明、未填充；`create` 只替换 tag。
  **2026-12-10 已补**：`Cclass::create_spec` 实现 spec 解析与类体生成，见 §6 与 `doc/class-class/01-class-template-engine.md`。
  即"类体成员/方法/基类"是 name-first 占位设计，尚未实现；`code class tree` 只生成空类骨架。
- `Cmain::create_main_cmd`（main.cpp:30）把 `MAIN_TEMP` 追加到 `<tag>.cpp`，用
  `is_exist_func(f_name,"main")` 去重；`Cmain::deal_cmd` 走 `main_action.i` 的 `create_main` 位。

### 5.3 Ccode 的 g_code 胶水与 GLOBAL_* 宏

`Ccode::init_file`（code.cpp:31）/`set_package_action`（:50）/`create_action`（:61）/
`create_head`（:106）/`create_tail`（:163）/`create_cmd`（:202）/`deal_cmd`（:218）
用 `GLOBAL_*` 宏写 `g_code.h/i/func.i`（单包/带包名两套）。`src/code` 自身不注册 g_code；
`cstdio/cstdlib/ctype/...` 共 11 个家族对应 package 变体。

### 5.4 语法宏与实际实现对照

| 语法元素 | 定义位置 | 当前状态 |
| --- | --- | --- |
| `template_spec/decl_spec/base_list/member_list/func_list` | `src/class/class.h` | 仅声明，**未解析/未填充** |
| `CLASS_SYNTAX` | `src/syntax/syntax_def.h` | 语法说明字符串，未参与生成 |
| `CLASS_H_TEMP/CLASS_CPP_TEMP/MAIN_TEMP` | `src/template/temp_def.h` | ✅ 实际用于生成 |
| `GLOBAL_* / G_CODE_*` | `src/code/code.h` | ✅ 实际用于 g_code 胶水 |
| 聚合头 | `batch/all_h_include.bat`、`build-all_h_include.bat` | ✅ 目录扫描生成 `*_all_h_include.h` |

结论：旧 template_spec 的"成员/函数/基类"能力是**待实现扩展点**，不是丢失的源码；
`code_generate.h` 就是把这个扩展点实现成可执行公式（§6），并独立验证。

## 6. 扩展宏族：src/code/code_generate.h

新增的"更灵活"公式（与 `GLOBAL_*` 同风格，纯宏、可被任意生成器展开）：

| 宏 | 扩展点 |
| --- | --- |
| `CG_CLASS_H_TEMP` | 类模板带 `[base]`、`[members]`（字段）、`[funcs]`（方法声明） |
| `CG_CLASS_CPP_TEMP` | cpp 模板带 `[ctor_body]`（字段初始化）、`[method_defs]`（方法实现） |
| `CG_MAIN_TEMP` | 包级测试 main 模板（`[main]` 注入断言） |
| `CG_ALL_H_PACKAGE` | `_all_h_include.h` 聚合头 |
| `CG_G_CODE_H/I/FUNC_I_PACKAGE` | 与 `G_CODE_*_PACKAGE` 同形的注册三件套（含 `[globals]`/`[add_me]`） |
| `CG_MAKEFILE_PACKAGE` | 包 Makefile |
| `CG_ACTION_H/I_PACKAGE` | 动作枚举 + `Action[]` 表 + COUNT（含 BITn 与锚点行） |

展开器 `ai/tools/code_macro_gen.py`：

1. 解析 `code_generate.h` 的多行 `#define`（含 `\` 续行、C 转义）；
2. 读 JSON spec（类/字段/方法/动作），把 `[tag]/[TAG]/[pkg]/[PKG]/[base]/[members]/[funcs]/...` 代入；
3. 生成 `<pkg>_<class>.h/.cpp`、`_all_h_include.h`、`_g_code.{h,i}`、`_g_code_func.i`、
   `_action.{h,i,cpp}`、`Makefile`、`<pkg>_test.cpp`；
4. `--build` 用 Zig clang + 最小 Object 桩编译并运行断言；
5. 写 `ai/code-package/macro_gen_report.json`（files/hashes/validation）。

演示（spec：`ai/code-package/tools/macro_spec.json`，2 类/3 字段/2 方法/2 动作）：

```text
python ai/tools/code_macro_gen.py --out %TEMP%\macro_demo --build
generated 13 files
MACROGEN pass=8 fail=0
```

生成物摘录（字段/方法/动作真实进模板，而非空 `my_init`）：

```cpp
class Cmacrodemo_goal :public Object {
public:
    double weight;
    std::string title;
    int score(int k);
};
int Cmacrodemo_goal::score(int k) { return k * (int)this->weight; }
```

## 7. 与 iwant 类库的关系

- `batch/iwant.bat` 仍走 legacy `code class`/`create_main` 生成 12 轴骨架（与 tree.bat 同源），
  再由 `ai/tools/iwant_selfgen.py --extend` 写 Ciwant 核心与 `iwant_g_code.*`；
- `src/iwant` 的 `iwant_g_code.i/func.i` 与 ctype 家族同形（含 `g_iwant`/`g_iwant_<axis>` 与
  `iwant_add_objects`），但当前由 Python 拼字符串而不是 Ccode 宏展开；
- 后续应把 `iwant_selfgen.py` 的模板换成 `code_generate.h` 公式（或直接调用 Ccode 的 create），
  使"类模板/包胶水/注册"全部由同一宏层产生——这是统一到 `src/code` 的第一步。

## 8. 强化与自迭代路线（与 kb40 一致）

1. **P1 公式化**：所有模板进 `code_generate.h`/`temp_def.h`；生成器只做变量替换与文件落盘；
2. **P2 规格化**：类/字段/方法/动作/注册/测试点进 JSON 或 code.kdb/SQL（`code` 包已有知识库）；
3. **P3 接入 Ccode**：用 `code_cli gen/actiongen/selfhost` 作为后端，缺类/缺注册由 `repair` 补；
4. **P4 循环**：生成→编译→跑断言→记录→按结果更新 spec；失败回滚（git/备份）；
5. **P5 自举护栏**：沙箱输出、0 warning + 断言全绿才写回 src、人工/AI 复核、可回滚提交；
   禁止未验证的自我修改直接进入生产包。

## 9. 命令与验证

```powershell
# 宏公式展开演示（13 文件 / 8 断言）
python ai/tools/code_macro_gen.py --out $env:TEMP\macro_demo --build
# 报告
Get-Content ai/code-package/macro_gen_report.json

# iwant 类库（legacy 清单 + 包胶水）
cmd /c batch\iwant.bat
cmd /c batch\iwant_loop.bat

# 既有 code 包门禁（未改 src/code 行为）
powershell -File ai/code-package/validation/build.ps1
powershell -File ai/code-package/validation/smoke.ps1   # pass=641
```

实测：`MACROGEN pass=8 fail=0`（0 warning）；`IWANT pass=33 fail=0`；
`code` 包 smoke 641 保持通过（本次只新增宏头/工具，未改 create 逻辑）。

## 10. 局限

- `batch/code.exe` 的旧 template_spec 源码缺失，无法从当前 checkout 重建，故"code.exe = src/code"
  的说法与事实冲突（§5），需要作者确认/补源码；
- `code_generate.h` 是新增宏层，尚未被 `Ccode` 本体调用，属于"可用的扩展点 + 独立验证"；
- `code_macro_gen.py` 只支持字段/方法/动作/测试的简单子集，尚未支持继承链、模板参数、
  多文件类体、文档注释与 code.kdb 规格；
- 自动生成与自我迭代仍未接入 `src/code` 的 IR/知识库/修复闭环，属于 P1–P2 阶段。
