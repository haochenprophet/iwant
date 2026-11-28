# 01 五层框架：package → namespace → class → command → action 在 src/file 的落地

<!-- 定稿文件。过程稿与自检记录见 ai/file-class/；机器可读版见 ../data/。 -->
> **定稿说明**：本文由 `ai/file-class/drafts/01-five-layer-framework.md` 定稿提升，原始草稿、子任务自检记录与写作契约保留在 `ai/file-class/`（AI 工作区）。同目录 `data/optimizations.csv` / `data/optimizations.json` 是 300 条优化的机器可读版本。

> 导语：本篇以 `src/file/` 为标本，逐层拆解 iwant 的建包五层框架（package、namespace、class、command、action）在这一包里的实例化：每层的落点文件、命名规则、铁律，以及它与 `object/` 内核（六步 `deal_cmd`、`Action` 表、`is_action`、`action_help`、`get_action`、`dispatch_cmd`）的契约关系。全部结论以源码行号为准，行号统一写成 `src/file/file.cpp:114` 形式；与 `ai/skills/iwant-package/SKILL.md` 规范不一致处集中列在第 8 节。本篇只做结构解剖，逐命令的 CLI 行为、参数表、退出码与错误文本见 03 篇；逐函数的 API 语义见 02 篇；缺陷编号见 05 篇。凡源码不能直接确认的运行期表现，一律标注“需实测确认”。结论汇总见第 9 节“本章结论”。

## 1 五层总图

```
src/file/                                  L1 package（目录 = 包 = alias = MK_TAG）
  file.h  file.cpp                         L2 namespace n_file + L3 class Cfile（命令对象）
    file_action.h                          L4 command：enum FileAtcionClass / FileAtcion
    file_action.i                          L5 action：43 个 HELP 宏 + Action file_action[] + COUNT
  fileAllot.h  fileAllot.cpp               L3 worker CfileAllot + POD CfileMem（独立命名空间）
  Makefile                                 L1 包级构建（MK_TAG = file）
```

| 层 | file 包落点 | 命名 | 铁律（file 实例） | 证据 |
| --- | --- | --- | --- | --- |
| package | `src/file/`（7 个文件，共 1370 行） | 目录名 `file`；`MK_TAG = file` | 目录名 = 包名 = `alias` = `MK_TAG` | `src/file/Makefile:1`、`src/file/file.cpp:14` |
| namespace | `n_file`、`n_fileAllot` | `n_` + 包名 | 一包一命名空间，闭合后 `using namespace` | `src/file/file.h:9`、`src/file/fileAllot.h:6` |
| class | `Cfile`、`CfileAllot`、`CfileMem` | `C` + 包名；worker/POD 另起文件 | 包根类 = `C` + 包名；三角色齐全 | `src/file/file.h:11`、`src/file/fileAllot.h:7`、`src/file/fileAllot.h:20` |
| command | `file_action.h` + `Cfile::deal_cmd` + 六步协议 | `<pkg>_action.h` | 一包一个命令对象，只有它实现 `deal_cmd` | `src/file/file.cpp:790-820` |
| action | `file_action.i` 的 43 条 `Action` + 锚点 + `FILE_ACTION_COUNT` | `<pkg>_action.i` | 枚举 + HELP 宏 + 表 + 锚点 + COUNT | `src/file/file_action.i:69-133` |

一句话概括：file 包把“文件能力”拆成 **1 个包根目录 + 2 个命名空间 + 3 个类 + 1 个命令对象 + 43 条动作**，五层要素齐全；但动作值写法、命令对象与内核的接线方式、帮助与返回码风格均与 `ai/skills/iwant-package/SKILL.md` 的规范有偏离（见第 8 节）。

## 2 L1 package：`src/file/`

### 2.1 包内 7 个文件

| 文件 | 行数 | 角色 |
| --- | ---: | --- |
| `file.h` | 85 | `Cfile` 声明：12 个数据成员 + 54 个函数声明 |
| `file.cpp` | 834 | `Cfile` 实现：55 个成员函数定义 + `FILE_TEST` 下的 `main` |
| `file_action.h` | 77 | `enum class FileAtcionClass`（20 项）、`enum class FileAtcion`（44 项） |
| `file_action.i` | 135 | 43 个 HELP 宏 + `Action file_action[]` 44 行（43 动作 + 1 锚点）+ COUNT |
| `fileAllot.h` | 46 | `CfileMem`（POD）与 `CfileAllot`（worker）声明 |
| `fileAllot.cpp` | 172 | `CfileAllot`/`CfileMem` 实现 |
| `Makefile` | 21 | `MK_TAG = file`，Linux 构建参数 |

行数为 `Get-Content` 计数的物理行（含空行）；合计 1370 行。`file.h` 的数据成员见 `src/file/file.h:14-24`，函数声明见 `src/file/file.h:26-79`；`file.cpp` 的成员函数定义分布见 `src/file/file.cpp:11`（`my_init`）至 `src/file/file.cpp:790`（`deal_cmd`），测试入口在 `src/file/file.cpp:828`。

> 基线核对：`ai/file-class/_brief.md` 第 2 节写“7 个文件、约 980 行”、1.2 节写“39 个成员函数定义；file.h 声明 44 个重载”。按源码实际计数为 **1370 行**、**55 个成员函数定义 + 1 个测试 main**、**54 个函数声明**。写作以源码为准，差异已记入 `ai/file-class/notes/kb-framework-selfcheck.md`。

### 2.2 “四个同一”

- 目录名 `file`：`src/file/`。
- `MK_TAG = file`：`src/file/Makefile:1`。
- `Object::alias = "file"`：`src/file/file.cpp:14`（`Cfile::my_init` 内）。
- 类名去 `C` = `file`：`Cfile` 声明于 `src/file/file.h:11`。
- 命名空间后缀同为 `file`：`n_file` 于 `src/file/file.h:9`；但 worker 另起 `n_fileAllot`（`src/file/fileAllot.h:6`），是本包对“一致”的第一处放宽，见第 8 节。

### 2.3 包的入口模型

file 包**没有** `file_g_code.i` 这类全局注册文件（包内 7 个文件清单可证）：它不能被全局对象树自动装配，只能由调用方显式实例化后使用。两种进入方式：

1. 独立可执行入口：`Cfile f; f.deal_cmd(argc, argv); return f.main_return_value;`（`src/file/file.cpp:828-833`，仅 `FILE_TEST` 打开时编译）。
2. 被父对象的家族树派发：父对象 `dispatch_cmd` 命中 `isMe("file")` 或 `isMe("Cfile")` 后调用 `deal_cmd(argc-1, &argv[1])`（`src/object/object.cpp:1443-1449`），细节见 03 篇第 2.3 节。

### 2.4 构建落点

- Linux：`src/file/Makefile:7-14` 用 `g++ -std=gnu++11 -DLINUX_OS -D$(main)_TEST=1`；因此 `FILE_TEST` 是否定义取决于 `main` 变量（`src/file/file.cpp:822-826` 默认值为 0）。
- Windows：`winIwant/file/file/file.vcxproj:102-108`（Debug x64）与 `:116-124`（Release x64）的 `AdditionalOptions` 显式加入 `/D FILE_TEST=1 /D WINDOWS_OS=1`，并设置 `/I "../../..\src"`。
- 两套构建都靠外部宏选择平台分支；`src/file/file.cpp:537`（`#if LINUX_OS`）与 `:555`（`#if WINDOWS_OS`）各定义一份 `merge`，宏同时定义或都不定义都会出问题，见第 8.2 节。

## 3 L2 namespace

### 3.1 命名空间与闭合

```cpp
// src/file/file.h:9
namespace n_file {
    class Cfile : public CmyMemory { ... };
}
using namespace n_file;   // src/file/file.h:83
```

```cpp
// src/file/fileAllot.h:6
namespace n_fileAllot {
    class CfileMem { ... };       // :7
    class CfileAllot : public Object { ... }; // :20
}
using namespace n_fileAllot;      // src/file/fileAllot.h:45
```

- 命名空间名 = `n_` + 包名（至少 `n_file` 符合）；闭合后立即 `using namespace`，调用方写 `Cfile` 即可，不必写 `n_file::Cfile`（`src/file/file.h:83`）。
- 头文件守卫：`FILE_H`（`src/file/file.h:1-2`）、`FILE_ACTION_H`（`src/file/file_action.h:1-2`）、`FILE_ACTION_I`（`src/file/file_action.i:1-2`）符合“文件名大写 + `_H`”习惯；`FILEALLOT_H`（`src/file/fileAllot.h:1-2`）少一个下划线，守卫命名并不统一。
- 一个包两个命名空间：`n_file` 与 `n_fileAllot`。这使头文件底部出现两处 `using namespace`，两个命名空间的所有符号都直接进入全局（`src/file/file.h:83`、`src/file/fileAllot.h:45`）。

### 3.2 头文件包含关系（包内）

| 文件 | 包含的头 | 证据 |
| --- | --- | --- |
| `file.h` | `memory/myMemory.h`、`algorithm/search.h`、`output/display.h` | `src/file/file.h:4-6` |
| `file_action.h` | `bit/bits_def.h`、`action/action_type.h` | `src/file/file_action.h:3-4` |
| `file.cpp` | `file.h`、`file_action.i`、`stdio.h`、`algorithm/replace.h`、`algorithm/insert.h`、`math/crc.h`、`math/md5.h`、`path/path.h`、`text/text_line.h` | `src/file/file.cpp:1-9` |
| `fileAllot.h` | `object/object.h` | `src/file/fileAllot.h:4` |
| `fileAllot.cpp` | `fileAllot.h` | `src/file/fileAllot.cpp:2` |

`file_action.i` 只在 `file.cpp` 包含（`src/file/file.cpp:2`），符合“动作表放 `.i`、单 TU 定义”的约定，否则会在多 TU 链接时产生重复符号。

## 4 L3 class：包内三角色

| 角色 | 类 | 基类 | 职责 | 是否命令对象 | 证据 |
| --- | --- | --- | --- | --- | --- |
| 命令对象 | `Cfile` | `CmyMemory` → `Object` | 承载字段、`deal_cmd`、动作分派、业务方法 | 是（唯一实现 `deal_cmd`） | `src/file/file.h:11`、`src/file/file.cpp:790` |
| worker | `CfileAllot` | `Object` | 整文件读入、`ftell` 取长、显示、`strtok` 分词 | 否 | `src/file/fileAllot.h:20` |
| POD | `CfileMem` | 无 | 三指针 + 三尺寸/空标志的纯数据 | 否 | `src/file/fileAllot.h:7-18` |

### 4.1 命令对象 `Cfile`

- 继承链：`Cfile : public CmyMemory`（`src/file/file.h:11`），`CmyMemory : public Object`（`src/memory/myMemory.h:16`）。因此 `Cfile` 同时具备对象体系（`id`、`name`、`alias`、`action`、`cmd`、`silent`、`main_return_value`）与内存缓冲（`addr`、`size`、`type`、`allot()`）。
- 公有数据成员（`src/file/file.h:14-24`）：`f_name`、`s_output_fname`、`ap_fs`、`src_file`、`target_file`、`fname_left`、`fname_right`、`diff_file`、`crc_func`、`swap_start`、`swap_size`、`display_type`；全部 public，无封装。
- 构造与析构：`Cfile()` 调 `my_init`（`src/file/file.cpp:28-31`）；`Cfile(char* fname)` 在 `my_init` 后立刻 `f_read(fname)`（`src/file/file.cpp:33-37`，注意它**不设置** `this->f_name`）；`~Cfile()` 只关闭 `ap_fs`（`src/file/file.cpp:39-42`），缓冲区由 `CmyMemory::~CmyMemory` → `delete_me()` 释放（`src/memory/myMemory.cpp:28-31`、`:72-80`）。
- `my_init`（`src/file/file.cpp:11-26`）设置 `name = "Cfile"`、`alias = "file"`、`s_output_fname = "out_file"`、`display_type = string`，并把各 `char*` 槽置空；**未设置** `Object::package`（字段定义 `src/object/object.h:202`），与 `ai/kb/08-conventions.md:34` 的建包清单“`package="<pkg>"`”不符。
- 缓冲区语义：`f_read` 用 `allot(len+1, FileData_T, MY_MEMORY_REALLOT)` 申请（`src/file/file.cpp:122`），`new char[size]` 在 `CmyMemory::allot`（`src/memory/myMemory.cpp:43-65`），`delete[]` 在 `delete_me`（`src/memory/myMemory.cpp:72-80`）；读完 `this->size = len`（`src/file/file.cpp:140`），而不是注释所说的 `file_size+1`（`src/file/file.cpp:114`）。这解释了 `f_size()` 里 `this->size - 1` 的 off-by-one（`src/file/file.cpp:107-111`）。

### 4.2 worker `CfileAllot` 与 POD `CfileMem`

- `CfileMem`（`src/file/fileAllot.h:7-18`）：`char *start/current/end`、`size_t file_size/read_size`、`bool empty`，构造与 `clear()` 全部归零（`src/file/fileAllot.cpp:4-17`）。
- `CfileAllot`（`src/file/fileAllot.h:20-43`）：3 个构造函数（默认/文件名/`FILE*`，`src/file/fileAllot.cpp:26-44`）、4 个 `allot` 重载（`src/file/fileAllot.cpp:74/79/98/103`）、`fsize`（`:115-119`）、3 个 `display`（`:121/131/136`）、2 个 `token`（`:146/159`）、2 个 `freeMe`（`:51/56`）。它用 `malloc`/`free`（`src/file/fileAllot.cpp:85`、`:59`），与 `CmyMemory` 的 `new[]`/`delete[]`（`src/memory/myMemory.cpp:55`、`:76`）是两套分配器，不可混用于同一块内存。
- **关键事实：`Cfile` 不引用 `CfileAllot`。** `file.h` 只包含 `memory/search/display`（`src/file/file.h:4-6`），`file.cpp` 的 include 列表（`src/file/file.cpp:1-9`）没有 `fileAllot.h`；包内检索 `CfileAllot` 只命中 `fileAllot.h`/`fileAllot.cpp` 自身。因此 worker 在当前版本是“孤立件”，只由它自己的 `FILEALLOT_TEST` 测试入口使用（`src/file/fileAllot.cpp:164-172`）。这与 `ai/kb/18-file-package.md` 第 8 节“Cfile 用到 CfileAllot”的描述不一致，以源码为准。
- 设计契约问题：`Cfile` 无拷贝构造/拷贝赋值/移动操作，而 `addr` 是裸 `char*`，默认拷贝会 double free；`Object::~Object()`（`src/object/object.h:249`）与 `CmyMemory::~CmyMemory()`（`src/memory/myMemory.h:27`）都不是 virtual，但类含虚函数，经基类指针删除派生对象是 UB；`Cfile` 也没有覆盖 `my_size()`，继承到的 `Object::my_size()` 返回 `sizeof(Object)`（`src/object/object.cpp:1009-1012`）而非 `sizeof(Cfile)`。

## 5 L4 command：`deal_cmd` 与 Object 内核契约

### 5.1 六步协议：通用版与 file 重写版

`Object` 提供的通用版本是 `deal_cmd(argc, argv, action, action_count, min_input)`（`src/object/object.cpp:1470-1504`）；`Cfile` 没有复用它，而是手写了一份少一个 `min_input` 参数的版本（`src/file/file.cpp:790-820`），把最小输入硬编码为 3。

| 步骤 | 通用版（`Object::deal_cmd`） | file 重写版（`Cfile::deal_cmd`） | 差异 |
| --- | --- | --- | --- |
| 1 输入检查 | `argc < min_input` → `action_help` + `-1`（`object.cpp:1475-1479`） | `argc < 3` → `action_help(file_action, 44)` + `-1`（`file.cpp:795-799`） | 参数个数阈值不可配置 |
| 2 存命令行 | `cmd.argc/argv = argc/argv`（`object.cpp:1482-1483`） | 同（`file.cpp:802-803`） | 一致 |
| 3 silent | `get_cmd(argc, argv, "silent") > 0` → `silent = 1`（`object.cpp:1486`） | 同（`file.cpp:806`） | 一致 |
| 4 取动作 | `get_action(action, count, argv[1])`；0 则 `atoll(argv[1])`；仍 0 → `-1`（`object.cpp:1489-1491`） | 同（`file.cpp:809-811`） | 一致 |
| 5 设参数 | 失败 → `action_help` + `-1`（`object.cpp:1494-1498`） | 失败 → 直接 `-1`（`file.cpp:814`），是否打印帮助取决于 `set_action_parameter` 内部分支 | **不一致**：file 的失败路径可能只给一个退出码 |
| 6 执行 | `do_action(action)`，把 `Action*` 当 `void*` 传入（`object.cpp:1501`） | `do_action()`（`file.cpp:817`），忽略参数 | 两套 `do_action` 语义并存 |
| 返回 | `return 0`（`object.cpp:1503`） | `return 0`（`file.cpp:819`） | 都丢弃 `main_return_value` |

`Cfile::do_action` 的签名是 `int do_action(void* a = nullptr)`（`src/file/file.h:77`），与基类虚函数 `virtual int do_action(void * a)`（`src/object/object.h:370`）匹配；但它完全不用 `a`，而是用成员 `this->action` 做 `if` 链（`src/file/file.cpp:639-667`）。

### 5.2 Action 表的数据结构与锚点语义

- `ACTION_T` 是 64 位无符号整数（`src/action/action_type.h:4`），本意是“一位一动作”；`EatcionRelation` 提供 `equal/large/bit_and/...` 等 15 种命中关系（`src/action/action_type.h:7-23`）。
- `Action` 六个字段：`action_class`、`t`、`r`、`action`、`name`、`help`（`src/action/action_type.h:36-45`）。`action` 字段可指向 `ActionInfo`（`src/action/action_type.h:25-34`），用于表驱动回调。
- 结束锚点判据：`is_action_end` 要求 `t == 0 && action_class == 0 && name == nullptr`（`src/object/object.cpp:915-919`）。file 的锚点写作 `{ 0,0,EatcionRelation::none,nullptr }`（`src/file/file_action.i:130`），未写的 `help` 字段由聚合初始化补 0，因此满足锚点判据。
- `FILE_ACTION_COUNT` = `sizeof(file_action)/sizeof(Action)` = 44（`src/file/file_action.i:133`），循环时靠 `is_action_end` 在锚点处提前退出（`src/object/object.cpp:937-940`），所以实际扫描 43 条。

### 5.3 内核 API 使用矩阵

| 内核设施 | 定义位置 | file 的调用点 | 状态 |
| --- | --- | --- | --- |
| `get_cmd` | `src/object/object.cpp:1649-1657` | `src/file/file.cpp:806` | 使用（仅查 `silent`） |
| `get_action(Action*, count, name)` | `src/object/object.cpp:934-942` | `src/file/file.cpp:809` | 使用 |
| `action_help(Action*, count)` | `src/object/object.cpp:921-932` | `src/file/file.cpp:737/747/757/777/797` | 使用 |
| `set_main_ret` | `src/object/object.h:290` | `src/file/file.cpp:641-665` 每个分支 | 使用 |
| `get_action(char* name)` | `src/object/object.cpp:944-955` | 无 | **未使用**；且该实现会自增 `action_table` 指针（`:951`） |
| `set_action(Action*, int)` | `src/object/object.cpp:852-858` | 无 | **未使用**，`action_table` 恒为空 |
| `is_action(ACTION_T, ACTION_T, EatcionRelation)` | `src/object/object.cpp:866-884` | 无 | **未使用** |
| `deal_action(Action*, int, Object*)` | `src/object/object.cpp:886-897` | 无 | **未使用**；即使调用，file 表所有 `action` 字段均为 `nullptr`，会被 `:892` 的判空跳过 |
| `dispatch_cmd` | `src/object/object.cpp:1437-1468` | 不由 file 自身调用，是父对象进入 file 的入口 | 使用（间接） |
| 通用六步 `deal_cmd` | `src/object/object.cpp:1470-1504` | 无 | **未使用**（file 重写了自己的六步） |
| `func(void*)` 虚钩子 | `src/object/object.h:378` | `src/file/file.cpp:366-391` 覆盖；经 `Object::execute(void*)` → `func`（`src/object/object.cpp:490-493`）被 `Cpath::execute` 调用（`src/path/path.cpp:274-286`） | 使用（仅 `fr` 动作路径） |
| `create(void*)` 虚钩子 | `src/object/object.h:379` | `src/file/file.cpp:393-406` 覆盖 | 使用 |
| `different(void*)` 虚钩子 | `src/object/object.h:388` | 未覆盖：`Cfile::different(char*, char*, char*)` 与 `Cfile::different(char*)`（`src/file/file.h:70-71`）只是重载，不构成覆盖 | **契约缺口**：经基类指针调用会落到 `Object::different`（`src/object/object.cpp:1546-1550`） |

结论：file 只用到 Object 内核的“取词、取动作、打印帮助、记录返回码、命令行快照”这一小组设施；`Action` 表的表驱动能力（`action` 指针 + `is_action` + `deal_action`）在 file 包内是死代码。这是 file 与内核契约最重要的一处偏离。

### 5.4 `dispatch_cmd` 与 argv 前移

父对象的派发逻辑（`src/object/object.cpp:1437-1468`）：

```cpp
if (argc > 2 && strcmp(argv[1], "runme") == 0) return this->dispatch_runme(argv[2], &this->cmd); // :1441
if (this->isMe(argv[1])) { this->deal_cmd(argc - 1, &argv[1]); return 0; }                        // :1443-1449
```

- `isMe` 比较的是对象的 `name` 或 `alias`（`src/object/object.cpp:268-273`），所以父对象命令行里写 `file` 或 `Cfile` 都能命中。
- 命中后 argv 整体前移一位：新 `argv[0]` = 原 `argv[1]`（类名），新 `argv[1]` = 原 `argv[2]`（动作词）。`Cfile` 内部因此始终把动作词记作 `argv[1]`（`src/file/file.cpp:670` 的注释、`:809` 的取词），与独立运行 `file.exe <action> ...` 时的布局（`argv[0]` 为程序名）完全同构。
- `dispatch_cmd` 丢弃 `deal_cmd` 返回值并固定 `return 0`（`src/object/object.cpp:1448-1449`），这是 03 篇“退出码丢失”链路上的第一环；另外家族遍历分支无论子对象是否成功都 `return -1`（`:1452-1467`）。

## 6 L5 action：43 条动作全表

### 6.1 枚举与表的规模核对

| 核对项 | 事实 | 证据 |
| --- | --- | --- |
| `FileAtcionClass` 枚举项 | 20 项（`none` + 19 个分组） | `src/file/file_action.h:6-28` |
| `FileAtcion` 枚举项 | 44 项（`none` + 43 条动作） | `src/file/file_action.h:30-75` |
| 动作值形态 | 顺序整数 1…43，`none = 0`；**不是 `BITn`** | `src/file/file_action.h:31-74` |
| 表内行数 | 43 条动作 + 1 条锚点 = 44 行 | `src/file/file_action.i:69-131` |
| `FILE_ACTION_COUNT` | 44（含锚点） | `src/file/file_action.i:133` |
| 表项关系列 | 43 条全部 `EatcionRelation::equal` | `src/file/file_action.i:70-128` |
| 表项 `action` 列 | 43 条全部 `nullptr` | `src/file/file_action.i:70-128` |
| 表内 `action_class` 使用 | 18 个分组被引用；`none`、`write` 从未出现 | 按 `src/file/file_action.i:70-128` 统计 |
| HELP 宏数 | 43 个（每条动作一个） | `src/file/file_action.i:6-67` |

### 6.2 43 条动作全表

说明：下表按 `file_action.i` 的物理行序排列，`.i 行` 即表项所在行；“序号值”是 `FileAtcion` 的隐式枚举值；“别名对”列是共用同一 `do_action` 分支的命令词组；参数槽用 CLI 口径（`argv[0]` 为程序名/类名，`argv[1]` 为动作词）；`merge`/`replace`/`insert` 三个动作在 `do_action` 里会把 `argv` 前移一位再交给内部函数，CLI 位置不变。

| .i 行 | 动作词 | 枚举值 | 序号值 | 别名对 | HELP 宏 | do_action 分支 | 参数槽 | 示例 |
| ---: | --- | --- | ---: | --- | --- | --- | --- | --- |
| 70 | `read` | `FileAtcion::read` | 1 | —（实现复用 `cat()`，不是别名） | `FILE_READ_HELP` | `src/file/file.cpp:641` | `argv[2]=file` | `file read a.txt` |
| 71 | `cat` | `FileAtcion::cat` | 2 | — | `FILE_CAT_HELP` | `src/file/file.cpp:642` | `argv[2]=file, argv[3]=start, argv[4]=size, argv[5]=type` | `file cat a.txt 0 16 hex` |
| 72 | `cut` | `FileAtcion::cut` | 3 | — | `FILE_CUT_HELP` | `src/file/file.cpp:643` | `argv[2]=file, argv[3]=start, argv[4]=size, argv[5]=out` | `file cut a.txt 1 2 part.bin` |
| 73 | `copy` | `FileAtcion::copy` | 4 | `copy` ↔ `cp` | `FILE_COPY_HELP` | `src/file/file.cpp:644` | `argv[2]=file, argv[3]=out` | `file copy a.txt b.bin` |
| 74 | `cp` | `FileAtcion::cp` | 5 | `copy` ↔ `cp` | `FILE_CP_HELP` | `src/file/file.cpp:644` | `argv[2]=file, argv[3]=out` | `file cp a.txt b.bin` |
| 75 | `create` | `FileAtcion::create` | 6 | `create` ↔ `add` | `FILE_CREATE_HELP` | `src/file/file.cpp:645` | `argv[2]=file` | `file create new.txt` |
| 76 | `add` | `FileAtcion::add` | 7 | `create` ↔ `add` | `FILE_ADD_HELP` | `src/file/file.cpp:645` | `argv[2]=file` | `file add new.txt` |
| 78 | `remove` | `FileAtcion::remove` | 8 | `remove/rm/delete/del` | `FILE_REMOVE_HELP` | `src/file/file.cpp:647-648` | `argv[2]=file` | `file remove a.txt` |
| 79 | `rm` | `FileAtcion::rm` | 9 | `remove/rm/delete/del` | `FILE_RM_HELP` | `src/file/file.cpp:647-648` | `argv[2]=file` | `file rm a.txt` |
| 80 | `delete` | `FileAtcion::_delete` | 10 | `remove/rm/delete/del` | `FILE_DELETE_HELP` | `src/file/file.cpp:647-648` | `argv[2]=file` | `file delete a.txt` |
| 81 | `del` | `FileAtcion::del` | 11 | `remove/rm/delete/del` | `FILE_DEL_HELP` | `src/file/file.cpp:647-648` | `argv[2]=file` | `file del a.txt` |
| 83 | `rename` | `FileAtcion::rename` | 12 | `rename/rn/move/mv` | `FILE_RENAME_HELP` | `src/file/file.cpp:650-651` | `argv[2]=old, argv[3]=new` | `file rename a.txt b.txt` |
| 84 | `rn` | `FileAtcion::rn` | 13 | `rename/rn/move/mv` | `FILE_RN_HELP` | `src/file/file.cpp:650-651` | `argv[2]=old, argv[3]=new` | `file rn a.txt b.txt` |
| 85 | `move` | `FileAtcion::move` | 14 | `rename/rn/move/mv` | `FILE_MOVE_HELP` | `src/file/file.cpp:650-651` | `argv[2]=old, argv[3]=new` | `file move a.txt b.txt` |
| 86 | `mv` | `FileAtcion::mv` | 15 | `rename/rn/move/mv` | `FILE_MV_HELP` | `src/file/file.cpp:650-651` | `argv[2]=old, argv[3]=new` | `file mv a.txt b.txt` |
| 88 | `exist` | `FileAtcion::exist` | 16 | `exist` ↔ `ex` | `FILE_EXIST_HELP` | `src/file/file.cpp:652` | `argv[2]=file` | `file exist a.txt` |
| 89 | `ex` | `FileAtcion::ex` | 17 | `exist` ↔ `ex` | `FILE_EX_HELP` | `src/file/file.cpp:652` | `argv[2]=file` | `file ex a.txt` |
| 91 | `size` | `FileAtcion::size` | 18 | `size` ↔ `sz` | `FILE_SIZE_HELP` | `src/file/file.cpp:653` | `argv[2]=file` | `file size a.txt` |
| 92 | `sz` | `FileAtcion::sz` | 19 | `size` ↔ `sz` | `FILE_SZ_HELP` | `src/file/file.cpp:653` | `argv[2]=file` | `file sz a.txt` |
| 94 | `merge` | `FileAtcion::merge` | 20 | `merge` ↔ `+` | `FILE_MERGE_HELP` | `src/file/file.cpp:654` | `argv[2..argc-2]=输入, argv[argc-1]=out` | `file merge a.txt b.txt out.bin` |
| 95 | `+` | `FileAtcion::merge_op` | 21 | `merge` ↔ `+` | `FILE_MERGE_OP_HELP` | `src/file/file.cpp:654` | `argv[2..argc-2]=输入, argv[argc-1]=out` | `file + a.txt b.txt out.bin` |
| 97 | `replace` | `FileAtcion::replace` | 22 | `replace` ↔ `rp` | `FILE_REPLACE_HELP` | `src/file/file.cpp:655` | `argv[2]=in, argv[3]=out, argv[4]=find, argv[5]=replace, argv[6]=type, argv[7]=endfind, argv[8]=flag` | `file replace in.txt out.txt foo bar S` |
| 98 | `rp` | `FileAtcion::rp` | 23 | `replace` ↔ `rp` | `FILE_RP_HELP` | `src/file/file.cpp:655` | 同上 | `file rp in.txt out.txt foo bar S` |
| 100 | `compare` | `FileAtcion::compare` | 24 | `compare` ↔ `fc` | `FILE_COMPARE_HELP` | `src/file/file.cpp:656` | `argv[2]=f1, argv[3]=f2` | `file compare a.txt b.txt` |
| 101 | `fc` | `FileAtcion::fc` | 25 | `compare` ↔ `fc` | `FILE_FC_HELP` | `src/file/file.cpp:656` | `argv[2]=f1, argv[3]=f2` | `file fc a.txt b.txt` |
| 103 | `insert` | `FileAtcion::insert` | 26 | `insert` ↔ `ins` | `FILE_INSERT_HELP` | `src/file/file.cpp:658` | `argv[2]=in, argv[3]=out, argv[4]=data, argv[5]=F/S, argv[6]=offset/line/find, argv[7]=L/O/B/A` | `file insert in.txt out.txt X S 0 L` |
| 104 | `ins` | `FileAtcion::ins` | 27 | `insert` ↔ `ins` | `FILE_INS_HELP` | `src/file/file.cpp:658` | 同上 | `file ins in.txt out.txt X S 0 L` |
| 106 | `checksum` | `FileAtcion::checksum` | 28 | `checksum` ↔ `chksum` | `FILE_CHECKSUM_HELP` | `src/file/file.cpp:659` | `argv[2]=file` | `file checksum a.txt` |
| 107 | `chksum` | `FileAtcion::chksum` | 29 | `checksum` ↔ `chksum` | `FILE_CHKSUM_HELP` | `src/file/file.cpp:659` | `argv[2]=file` | `file chksum a.txt` |
| 109 | `crc` | `FileAtcion::crc` | 30 | — | `FILE_CRC_HELP` | `src/file/file.cpp:660` | `argv[2]=file, argv[3]=func（可选）` | `file crc a.txt crc16_modbus` |
| 111 | `md5` | `FileAtcion::md5` | 31 | — | `FILE_MD5_HELP` | `src/file/file.cpp:661` | `argv[2]=file, argv[3]=before, argv[4]=after` | `file md5 a.txt "before:" "after:"` |
| 113 | `find` | `FileAtcion::find` | 32 | `find` ↔ `fd` | `FILE_FIND_HELP` | `src/file/file.cpp:662` | `argv[2]=dir, argv[3]=term` | `file find . cpp` |
| 114 | `fd` | `FileAtcion::fd` | 33 | `find` ↔ `fd` | `FILE_FD_HELP` | `src/file/file.cpp:662` | `argv[2]=dir, argv[3]=term` | `file fd . cpp` |
| 116 | `find_relpace` | `FileAtcion::find_replace` | 34 | `find_relpace` ↔ `fr` | `FILE_FIND_RELPACE_HELP` | `src/file/file.cpp:663` | `argv[2]=dir, argv[3]=term, argv[4]=find, argv[5]=target` | `file find_relpace . cpp foo bar` |
| 117 | `fr` | `FileAtcion::fr` | 35 | `find_relpace` ↔ `fr` | `FILE_FR_HELP` | `src/file/file.cpp:663` | 同上 | `file fr . cpp foo bar` |
| 119 | `list` | `FileAtcion::list` | 36 | `list/dir/ll/ls` | `FILE_LIST_HELP` | `src/file/file.cpp:664` | `argv[2]=dir, argv[3]=term` | `file list . cpp` |
| 120 | `dir` | `FileAtcion::dir` | 38 | `list/dir/ll/ls` | `FILE_DIR_HELP` | `src/file/file.cpp:664` | `argv[2]=dir, argv[3]=term` | `file dir . cpp` |
| 121 | `ll` | `FileAtcion::ll` | 39 | `list/dir/ll/ls` | `FILE_LL_HELP` | `src/file/file.cpp:664` | `argv[2]=dir, argv[3]=term` | `file ll . cpp` |
| 122 | `ls` | `FileAtcion::ls` | 37 | `list/dir/ll/ls` | `FILE_LS_HELP` | `src/file/file.cpp:664` | `argv[2]=dir, argv[3]=term` | `file ls . cpp` |
| 124 | `different` | `FileAtcion::different` | 40 | `different` ↔ `diff` | `FILE_DIFFERENT_HELP` | `src/file/file.cpp:657` | `argv[2]=f1, argv[3]=f2, argv[4]=diff_log` | `file different a.txt b.txt diff.log` |
| 125 | `diff` | `FileAtcion::diff` | 41 | `different` ↔ `diff` | `FILE_DIFF_HELP` | `src/file/file.cpp:657` | `argv[2]=f1, argv[3]=f2, argv[4]=diff_log` | `file diff a.txt b.txt diff.log` |
| 127 | `swap` | `FileAtcion::swap` | 42 | `swap` ↔ `sw` | `FILE_SWAP_HELP` | `src/file/file.cpp:665` | `argv[2]=src, argv[3]=target, argv[4]=start, argv[5]=size, argv[6]=out` | `file swap a.txt b.txt 0 2 out.bin` |
| 128 | `sw` | `FileAtcion::sw` | 43 | `swap` ↔ `sw` | `FILE_SW_HELP` | `src/file/file.cpp:665` | 同上 | `file sw a.txt b.txt 0 2 out.bin` |

### 6.3 与 `do_action` 的逐一核对

核对方法：抽取 `file_action.i:70-128` 的 43 个 `(ACTION_T)FileAtcion::X` 与 `file.cpp:641-665` 中出现的 43 个 `FileAtcion::X`，做集合比较。结果：**`do_action` 侧 43 个不同枚举值、43 次提及；与表侧 43 条一一对应，无缺失、无多余**。`do_action` 共 21 个 `if` 分支（`src/file/file.cpp:641-665`）：其中 16 个是多命令分支（13 对 `A||B` + 3 组四命令），5 个是单命令分支（`read`、`cat`、`cut`、`crc`、`md5`），43 条动作才落到 21 个分支上。

核对中发现 3 个必须记录的结构事实：

1. **表序与序号错位**：`list` 组在表中是 `list`（`src/file/file_action.i:119`，序号 36）→ `dir`（`:120`，序号 38）→ `ll`（`:121`，序号 39）→ `ls`（`:122`，序号 37）。枚举与序号值本身正确，但表行序把 `ls` 放到了最后；由于 `action_help` 按表序打印（`src/object/object.cpp:924-930`），帮助里会出现 `38 dir` 在 `37 ls` 之前。
2. **`read` 不是 `cat` 的别名**：二者 `t` 不同（1 与 2），但 `do_action` 里 `read` 调 `this->cat()`（默认参数，`src/file/file.cpp:641`），即“读全文并按 string 显示”；因此 `read` 只有 `argv[2]` 生效，`cat` 的 start/size/type 参数对它无效。
3. **`do_action` 恒 `return 0`**（`src/file/file.cpp:666`），每个分支只把业务返回值写进 `main_return_value`（`set_main_ret`，`src/object/object.h:290`）；是否“失败”完全由方法返回值语义决定，而 file 的方法大量返回“结果值”（`checksum` 返回校验和、`cut` 返回字节数、`exist` 返回 0/1 等），见 03 篇第 9 节。

### 6.4 HELP 宏的文本问题（写作时不要照抄）

- 拼写错误被固化为命令词与宏名：`find_replace` → `find_relpace`（`src/file/file_action.h:65`、`src/file/file_action.i:116`），宏名 `FILE_FIND_RELPACE_HELP`（`src/file/file_action.i:53`）；HELP 文本里 `instert_data`、`linue_number`、`target_strring`（`src/file/file_action.i:40-41`、`:53-54`）。
- `FILE_MERGE_OP_HELP` 以 `+` 开头（`src/file/file_action.i:32`），帮助行的形态是“数字 + 命令词 + `:` + 文本”（`src/object/object.cpp:927-928`），因此会出现 `21 + :+ file[1] ...` 这种双重符号。
- `FILE_ADD_HELP` 只写 `add <FileName>`（`src/file/file_action.i:13`），但 `add` 的实现与 `create` 共用（`src/file/file.cpp:645`），走的是 `in|out|trunc` 的 `create()`（`src/file/file.cpp:393-406`），**不是追加**；`f_append` 在该路径中未被调用。
- `FILE_RN_HELP` 把新名字写成 `[NewFileName]`（可选，`src/file/file_action.i:21`），但 `set_action_parameter` 在缺省时把目标名设为 `CFILE_FILE_OUT`（`"cfile.out"`，`src/file/file.h:8`、`src/file/file.cpp:722-723`），实际是“重命名到 cfile.out”，不是保持原名。

## 7 依赖与分层

### 7.1 fan-out（file 依赖谁）

| 被包含包/头 | 包含位置 | 实际用途 | 判定 |
| --- | --- | --- | --- |
| `object`（`object/object.h`） | `src/file/fileAllot.h:4` | `Object` 基类（`src/file/fileAllot.h:20`） | 使用 |
| `memory`（`memory/myMemory.h`） | `src/file/file.h:4` | `CmyMemory` 基类与缓冲（`src/file/file.h:11`） | 使用 |
| `output`（`output/display.h`） | `src/file/file.h:6` | `DisplayType`、`Cdisplay::display`（`src/file/file.cpp:241`） | 使用 |
| `algorithm`（`search.h`/`replace.h`/`insert.h`） | `src/file/file.h:5`、`src/file/file.cpp:4-5` | `search.h` 未发现使用；`Creplace`（`src/file/file.cpp:575`）、`Cinsert`（`src/file/file.cpp:587`）使用 | `search.h` 为死包含 |
| `action`（`action/action_type.h`） | `src/file/file_action.h:4` | `ACTION_T`/`Action`/`EatcionRelation`（`src/file/file_action.i:69-131`） | 使用 |
| `bit`（`bit/bits_def.h`） | `src/file/file_action.h:3` | 未使用 `BITn`（动作值是顺序整数，`src/file/file_action.h:31-74`） | 死包含 |
| `math`（`crc.h`/`md5.h`） | `src/file/file.cpp:6-7` | `Ccrc`（`:179`）、`Cmd5`（`:206`） | 使用 |
| `path`（`path.h`） | `src/file/file.cpp:8` | `Cpath`（`:317`、`:331`） | 使用 |
| `text`（`text_line.h`） | `src/file/file.cpp:9` | `Ctext_line`（`:473-477`） | 使用 |
| 标准 C 头 | `src/file/file.cpp:3` | `printf`/`fopen` 等 | 使用 |

按包计：直接包含 9 个包（object、memory、output、algorithm、action、bit、math、path、text），其中 `bit` 与 `algorithm/search.h` 是从未使用的死包含。

### 7.2 fan-in（谁依赖 file）

直接 `#include "file/file.h"` 的文件（去重后 9 个 + 1 个聚合头）：

| 依赖方 | 位置 |
| --- | --- |
| `class` 包 | `src/class/class.h:4` |
| `code` 包 | `src/code/code.h:4` |
| `main` 包 | `src/main/main.h:4` |
| `collect` 包 | `src/collect/collect_file.h:6` |
| `stock` 包 | `src/stock/stock_question.h:50` |
| `algorithm/replace.h` | `src/algorithm/replace.h:6` |
| `algorithm/insert.cpp` | `src/algorithm/insert.cpp:4` |
| `math/sha.cpp` | `src/math/sha.cpp:2` |
| `math/sum.cpp` | `src/math/sum.cpp:2` |
| 聚合头 `all/all_h_include.h` | `src/all/all_h_include.h:486` |

### 7.3 分层判定

- file 属于基础设施层（`ai/kb/02-architecture.md:15-20` 的 L2）。它的 fan-out 全部落在 L0（object/action）与 L2（memory/output/math/path/text/bit/algorithm），**没有反向包含任何 L3 领域包**；fan-in 来自 L3/L4（class/code/main/collect/stock），方向正确。
- 唯一的层次噪声在构建层：`src/file/Makefile:5` 的 `source_code` 把 `../code/*.cpp`、`../stock/*.cpp`、`../home/*.cpp`、`../my_sql/*.cpp` 等 L3/L4 源文件一起拉进 file 的测试可执行文件（因为测试 main 包含 `all/all_h_include.h`（`src/file/file.cpp:827`）需要链接全库对象）。这是“链接耦合”而非“头文件依赖”，但会让 file 的独立构建依赖上层包，评审时应区分。
- `CfileAllot` 作为 worker 并未接入命令对象（第 4.2 节），因此包内的类分层只停留在文件布局层面，实际运行路径是“Cfile 单类 + 依赖包工具类”。

## 8 与 `ai/skills/iwant-package` 规范的一致与偏离

### 8.1 一致项

| 规范 | 规范证据 | file 证据 | 判定 |
| --- | --- | --- | --- |
| 目录名 = 命名空间后缀 = `alias` = `MK_TAG` | `ai/skills/iwant-package/SKILL.md:21` | `src/file/Makefile:1`、`src/file/file.cpp:14`、`src/file/file.h:9` | 一致（`n_file`；worker 的 `n_fileAllot` 见偏离表） |
| 包根类 = `C` + 包名，放在包名同名文件 | `SKILL.md:23` | `src/file/file.h:11`、`src/file/file.cpp:13` | 一致 |
| 命名空间闭合后立即 `using namespace` | `SKILL.md:22` | `src/file/file.h:83`、`src/file/fileAllot.h:45` | 一致 |
| 一包一个命令对象，只有它实现 `deal_cmd` | `SKILL.md:24` | 全包仅 `Cfile` 有 `deal_cmd`（`src/file/file.cpp:790`） | 一致 |
| 动作表放 `.i`，有锚点与 `COUNT` | `SKILL.md:25`、`:80-83` | `src/file/file_action.i:69-133` | 一致 |
| HELP 宏齐全，动作表引用宏 | `SKILL.md:25`、`:69-71` | `src/file/file_action.i:6-67` 共 43 个 | 一致 |
| 包内三角色：命令对象 / worker / POD | `SKILL.md:177-183` | `Cfile`/`CfileAllot`/`CfileMem`（`src/file/file.h:11`、`src/file/fileAllot.h:7`、`:20`） | 结构一致；worker 未接线（见偏离） |
| `argv[2]` 恒为主参数 | `SKILL.md:173` | 43 条全部以 `argv[2]` 为主语（`src/file/file.cpp:674` 统一下发 `f_name`） | 一致 |
| 参数写进对象字段，跨函数传递 | `SKILL.md:173` | `f_name`/`s_output_fname`/`range_start`/`range_amount` 等（`src/file/file.cpp:674`、`:686-693`、`:722`、`:732-734`、`:780-784`） | 一致 |
| `do_action` 一对一 `set_main_ret`，别名合并 | `SKILL.md:205` | `src/file/file.cpp:641-665` 共 21 个分支覆盖 43 个动作值 | 一致 |
| worker/POD 无动作、无 `deal_cmd` | `SKILL.md:182-183` | `src/file/fileAllot.h:20-43` 无动作表、无命令入口 | 一致 |
| 包根 `.cpp` 尾部有 `<PKG>_TEST` 测试 main | `SKILL.md:208` | `src/file/file.cpp:826-834` | 一致 |

### 8.2 偏离项

| # | 偏离 | 规范证据 | file 证据 | 影响 |
| ---: | --- | --- | --- | --- |
| 1 | 动作值是顺序整数，不是 `BITn` | `SKILL.md:55`、`:170`、`:200` | `src/file/file_action.h:31-74` | 动作不能位组合，`is_action(..., bit_and)` 在 file 上无意义；一旦表项错位会静默命中错动作 |
| 2 | 一个包两个命名空间（`n_file`、`n_fileAllot`） | `SKILL.md:22` | `src/file/file.h:9`、`src/file/fileAllot.h:6` | 头文件底部两处 `using namespace`，符号污染加倍；与“一包一命名空间”的自检项冲突 |
| 3 | `Object::package` 未赋值 | `ai/kb/08-conventions.md:34` 建包清单要求 `package="<pkg>"`；字段定义 `src/object/object.h:202` | `src/file/file.cpp:11-26` 只设 `name`/`alias` | 对象自描述缺一项；若上层按 `package` 路由/统计会失真 |
| 4 | `FileAtcionClass` 是死字段 | `SKILL.md:52`（处理器分组）；`ai/kb/19-package-constraints.md:59-60`（`action_class` 表示“谁负责执行”） | 表第 1 列填了分组（`src/file/file_action.i:70-128`），但 `Object::deal_action` 按 `a[i].action` 判空跳过（`src/object/object.cpp:892`），file 表该列全 `nullptr`；且 `none`/`write` 两个分组从未使用 | 表结构多一列无效信息，误导“有表驱动派发”的读者 |
| 5 | 双派发：`do_action` 用 `if` 链，内核表驱动设施未接线 | `SKILL.md:25`（动作表应驱动执行）；`ai/kb/02-architecture.md:69-74`（机制三位掩码 action + 表驱动） | `src/file/file.cpp:639-667`；`set_action`/`get_action(char*)`/`is_action`/`deal_action` 均未使用（见 5.3 表） | `Action.action` 指针、`EatcionRelation` 的比较语义全部失效；新增动作必须同时改 enum、HELP 宏、动作表、`set_action_parameter`、`do_action` 五处 |
| 6 | `deal_cmd` 成功路径固定 `return 0`，且 main 不采用其返回值 | `SKILL.md:144-155` 的模板要求 `return (main_return_value == 0) ? 0 : -1` | `src/file/file.cpp:819` 直接 `return 0`；`src/file/file.cpp:831-832` 丢弃返回值，改看 `main_return_value` | 退出码与 `deal_cmd` 返回码脱钩；详见 03 篇第 9 节 |
| 7 | `set_action_parameter` 三件套（校验/默认值/帮助）不完整 | `SKILL.md:174` | `find`/`list` 没有任何校验分支（`src/file/file.cpp:742-759` 只覆盖 `fr`；`find` 反而在 `do_action` 里直接读 `argv[3]`，`:662`、`:664`）；`read`/`create`/`remove`/`size` 等也无校验 | 缺参行为不一致：有的打 43 条动作帮助，有的只打一行消息，有的静默成功（03 篇第 7、8 节） |
| 8 | 别名数量超标 | `SKILL.md:172`（每动作别名 ≤ 2） | `remove` 组 4 个命令词（`src/file/file_action.i:78-81`）；`list` 组 4 个（`:119-122`） | 帮助文本噪声，用户难以判断该用哪个 |
| 9 | 命令词与 enum 不一致处没有注释 | `SKILL.md:171` | `_delete`→`delete`（`src/file/file_action.h:41`）、`merge_op`→`+`（`:52`）、`find_replace`→`find_relpace`（`:65`） | 拼写错误被固化为用户契约，改名即破坏兼容 |
| 10 | `read`/`cat` 语义相近但不是别名，帮助未说明 | `SKILL.md:171-175` | `src/file/file.cpp:641-642` | 用户以为 `read` 支持 start/size，实际参数被忽略 |
| 11 | 错误路径帮助不一致 | `SKILL.md:173`（缺参 → `action_help` + `-1`） | `compare`/`different`/`fr`/`swap` 走 `action_help`（`src/file/file.cpp:737`、`:747`、`:757`、`:777`）；`replace`/`insert` 只打一行消息（`:576-580`、`:588-592`）；`find`/`list` 静默成功 | 用户拿不到可执行的用法提示 |
| 12 | 包根类缺少 `package` 之外的规范字段/控制 | `SKILL.md:194-209` 自检清单 | 无拷贝控制、析构非虚、`my_size` 未覆盖（`src/object/object.cpp:1009-1012`）、`different(char*)` 未覆盖 `Object::different(void*)`（`src/object/object.h:388`） | 资源所有权与多态删除不安全；基类指针调用 `different()` 走空实现 |
| 13 | worker 存在但未接入命令对象 | `SKILL.md:181-183`（角色判据表） | `Cfile` 的 include 列表无 `fileAllot.h`（`src/file/file.cpp:1-9`）；`CfileAllot` 只被自身测试使用（`src/file/fileAllot.cpp:164-172`） | 两套读取/分配实现并存，维护者容易误以为命令行走 `CfileAllot` |
| 14 | Makefile 把 L3/L4 源文件拉进本包构建 | `SKILL.md:186-192` 依赖分层 | `src/file/Makefile:5` 含 `../code`、`../stock`、`../home`、`../my_sql` 等 | 仅链接层面，但会让“基础包不依赖领域包”的评审信号失真 |
| 15 | 平台宏用 `#if` 而非 `#ifdef`，且同一函数两处定义 | `SKILL.md` 未覆盖（属跨平台约定缺口） | `src/file/file.cpp:537`（`#if LINUX_OS`）与 `:555`（`#if WINDOWS_OS`）各定义一份 `Cfile::merge`；`src/file/file.cpp:654` 无条件引用 | 两宏同时定义 → 重定义编译错误；都不定义 → 链接缺符号。构建必须恰好提供一个 |
| 16 | 返回“结果值”当状态码 | `SKILL.md:219` 常见错误表（`checksum` 的 >0 被当失败）；`ai/kb/08-conventions.md:7` | `checksum` 返回校验和（`src/file/file.cpp:164`）、`cut` 返回字节数（`:268`）、`size` 返回文件大小（`:653`）、`exist` 返回 0/1（`:652`） | 进程退出码语义混乱，详见 03 篇第 9 节 |

### 8.3 结论

file 包是“**结构范本**”，不是“合规范本”。五层骨架、包内三角色、动作表三段式、六步协议、`argv[2]` 主语约定都可以照抄；但动作值必须改成 `BITn`、命令词与 enum 不一致处必须注释、缺参必须统一 `action_help + return -1`、`do_action`/`deal_cmd` 的返回码必须统一，且不要把 `FileAtcionClass` 这种死字段带进新包。

## 9 本章结论

- file 包的五层落点清晰：`src/file/`（package）→ `n_file`/`n_fileAllot`（namespace）→ `Cfile`/`CfileAllot`/`CfileMem`（class）→ `file_action.h` + `deal_cmd`（command）→ `file_action.i` 的 43 条动作（action）。
- 包名“四个同一”成立：目录名 `file`、`MK_TAG = file`、`alias = "file"`、类名 `Cfile`；但命名空间出现了 `n_file` 与 `n_fileAllot` 两个，违反“一包一命名空间”。
- 命令对象只有 `Cfile` 一个（唯一实现 `deal_cmd`）；worker `CfileAllot` 与命令对象没有接线，当前是孤立件，`ai/kb/18-file-package.md` 第 8 节的“Cfile 用到 CfileAllot”与源码不符。
- `Cfile : CmyMemory : Object`，公有数据成员 12 个、无封装、无拷贝控制、析构非虚、`my_size` 未覆盖，资源所有权依赖 `CmyMemory::delete_me`。
- `Cfile::deal_cmd` 是通用六步的手写重写版（`src/file/file.cpp:790-820`），比通用版少了 `min_input` 参数、步骤 5 失败时不统一打印帮助、成功路径固定 `return 0`。
- 内核契约只被用到一小部分：`get_cmd`、`get_action(Action*,count,name)`、`action_help`、`set_main_ret`、`func`/`create` 虚钩子；`get_action(char*)`、`set_action`、`is_action`、`deal_action`、通用六步全部未接线。
- 动作表 43 条 + 锚点，`FILE_ACTION_COUNT = 44`；43 条 `do_action` 全覆盖、无遗漏；但表序把 `ls` 排在 `dir`/`ll` 之后，导致帮助里序号 36→38→39→37。
- `FileAtcionClass` 是死字段：20 个分组里 `none`、`write` 从未出现，且内核 `deal_action` 因 `action` 列全为 `nullptr` 而永远不会派发。
- 43 条动作的 HELP 宏齐全，但存在拼写固化（`find_relpace`）、语义误导（`add` 实为 create/truncate、`rn` 缺省改名成 `cfile.out`）和格式问题（`+` 命令的 HELP 以 `+` 开头）。
- 动作值是顺序整数 1…43 而非 `BITn`，是本包与 `iwant-package` 规范最大的结构性偏离；`copy/cp`、`remove/rm/delete/del`、`rename/rn/move/mv`、`list/dir/ll/ls` 等 alias 靠 `do_action` 的 `||` 合并。
- 43 条动作全部遵守 `argv[2]` 主语约定；参数经 `set_action_parameter` 落到对象字段（`f_name`、`s_output_fname`、`range_start`、`range_amount`、`fname_left`、`fname_right`、`crc_func`、`swap_*`、`before`、`after`），再由 `do_action` 使用。
- 依赖方向正确：fan-out 全在 L0/L2，无反包含 L3；fan-in 来自 class/code/main/collect/stock 等 L3/L4；`bit/bits_def.h` 与 `algorithm/search.h` 是死包含，Makefile 把 L3/L4 源文件拉进本包构建属链接耦合。
- 与规范的一致项 12 条、偏离项 16 条（第 8 节），其中必须先改的是：动作值 `BITn`、双派发/死字段、`deal_cmd` 返回码、缺参帮助统一、返回“结果值”当状态码。
