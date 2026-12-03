# 04 `file` 包代码风格规范（草稿，可勾选执行）

<!-- 定稿文件。过程稿与自检记录见 ai/file-class/；机器可读版见 ../data/。 -->
> **定稿说明**：本文由 `ai/file-class/drafts/04-code-style.md` 定稿提升，原始草稿、子任务自检记录与写作契约保留在 `ai/file-class/`（AI 工作区）。同目录 `data/optimizations.csv` / `data/optimizations.json` 是 300 条优化的机器可读版本。

> 来源：对 `src/file/`（`file.h` `file.cpp` `file_action.h` `file_action.i` `fileAllot.h` `fileAllot.cpp` `Makefile`）及其直接依赖（`object/` `memory/` `path/` `output/` `algorithm/` `math/` `text/` `main/` `code/`）的实读提炼。
> 每条规则 = **判据**（怎么判）/ **正例**（仓库内真实代码）/ **反例**（仓库内真实代码）/ **处置**（怎么改）。反例优先取 `src/file` 自身。
> 勾选框用于评审/重构 checklist；"现状"列标出本包是否已违反。行号以 2024-06-22 `src/` 快照为准。

## 0. 总览

| 组 | 规则编号 | 主题 |
| --- | --- | --- |
| A 命名 | CS-01 ~ CS-05 | 类/命名空间/成员/函数/拼写 |
| B 文件布局 | CS-06 ~ CS-10 | 头文件、include 顺序、`.i`、测试块、默认参数 |
| C 类结构 | CS-11 ~ CS-15 | 区段顺序、my_init、构造副作用、析构、my_size |
| D 参数与接口 | CS-16 ~ CS-20 | argv 契约、缺参、数值解析、默认值、silent |
| E 返回码与诊断 | CS-21 ~ CS-25 | 返回码、size_t 哨兵、silent 门控、stderr、返回值检查 |
| F 平台与构建 | CS-26 ~ CS-28 | 平台宏、宏完备性、测试入口 |

---

## A. 命名

### CS-01 类名 = `C` + 包名（或转成大驼峰的名词），一个文件一个主类
- **判据**：`src/<pkg>/<pkg>.h` 里主类名应为 `C<pkg>`（包根类）或 `C<pkg>_<名词>`（子类）；文件名 = 类名去 `C`。
- **正例**：`src/file/file.h:11` `class Cfile :public CmyMemory`；`src/file/file.h:83` 包根类名与目录名一致。
- **反例**：`fileAllot.h:20` `class CfileAllot` 与同类 `CfileMem`（`fileAllot.h:7`）大小写风格不一致（`CfileAllot` 是词尾大写，`CfileMem` 是驼峰）——同类内部应统一为 `Cfile_allot`/`CfileMem` 二选一（`ai/kb/08-conventions.md` D 表：子类命名 `<pkg>_<名词>` → `Cfile_allot`）。
- **处置**：保留现状（改名成本高），新类按 `Cfile_<noun>` 新建；在 `ai/kb` 里登记"历史命名豁免"。

### CS-02 命名空间 `n_<pkg>`，闭合后紧跟 `using namespace n_<pkg>;`
- **判据**：`.h` 内为 `namespace n_xxx { ... }`，`#endif` 之前一行是 `using namespace n_xxx;`。
- **正例**：`file.h:9,82-83`；`fileAllot.h:6,44-45`；`display.h:6,43-45`。
- **反例**：无（本包两个头文件都合规）。跨包反例：`path.h:9,32-33` 同型合规；但 `file_action.i:1-4` 只有 `#ifndef` 守卫而无命名空间/`using`，它是纯数据表文件，允许例外。
- **处置**：保持；新增 `.h` 用同一模板。

### CS-03 数据成员小写+下划线，不加 `m_` 前缀；布尔成员用形容词
- **判据**：`class` 的 public 数据成员命名 `[a-z][a-z0-9_]*`；布尔用 `empty/valid/open` 这类形容词。
- **正例**：`file.h:14-24`（`f_name`、`s_output_fname`、`src_file`、`swap_start`、`display_type`）；`fileAllot.h:12-17`（`start/current/end/file_size/read_size/empty`）。
- **反例**：`s_output_fname` 的 `s_` 前缀与同区段无前缀成员（`f_name`/`src_file`）不统一；`Osetting` 里 `s_tag/s_rep/s_cmd`（`object.h:210-243`）用匈牙利式 `s_`，而 `file` 包混用 `f_name`（f_ = file）与 `s_output_fname`（s_ = string）→ 同一类两种前缀体系。
- **处置**：本包内部统一为"无前缀 + 语义名"（`output_fname`）；对外兼容保留旧名，新成员不再加 `f_`/`s_`。

### CS-04 函数名动词开头；`f_` 前缀只留给"文件级 I/O 族"
- **判据**：成员函数名以动词/动词短语开头；`f_read/f_write/f_size/f_append/f_find` 这 5 个族名可保留 `f_`，其它函数不得随意加 `f_`。
- **正例**：`file.cpp` 中 `f_read/f_write/f_size/f_append/f_find` 五个族名与 `is_exist/cat/cut/copy/compare/different/swap/create/rm/rn` 的动词族分离。
- **反例**：`func`（`file.h:64`）是回调，名字与类内 `f_*` 族混淆且信息量为零；`find_relpace`（`file.h:62`）应为 `find_replace`；`is_exist_func`（`file.h:63`）应为 `is_function_declared`。
- **处置**：新 API 按动词命名；`func` 保留（虚函数覆盖，改名会破坏框架契约），在注释里写明"callback"。

### CS-05 标识符拼写必须正确（本包最集中的风格债）
- **判据**：`grep -nE 'Atcion|relpace|dispaly|instert|linue|Objetc|exsit' src/file` 必须为空。
- **正例**：`file.cpp:641-665` 枚举值拼写正确（`FileAtcion::cat` 等）。
- **反例（真实存在）**：
  - `FileAtcion`（应为 `FileAction`）：`file_action.h:30`、`file.h`/`file_action.i` 全包 43 处。
  - `find_relpace`（应为 `find_replace`）：`file.h:74`、`file.cpp:439`、`file_action.i:55`、`file_action.h:155`。
  - `dispaly`（应为 `display`）：`file.h:75`、`file.cpp:451,466`。
  - `instert_data`（应为 `insert_data`）、`linue_number`（应为 `line_number`）：`file_action.h:141-143`。
  - `Objetc`（应为 `Object`）：`file.h:78` 注释。
- **处置**：新增代码不得复制；集中重构时一次性改名（影响 `file_action.i` 的 43 行与 `file.h`），或用宏做别名过渡。

---

## B. 文件布局

### CS-06 include 顺序：自身头 → 包内表/宏 → C/C++ 标准头 → 跨包依赖头
- **判据**：`.cpp` 第一行 include 自身头文件；随后包内 `.i`；标准头（`<stdio.h>` 等）在前，跨包头在后；每个头一行。
- **正例**：`file.cpp:1-9`：`file.h` → `file_action.i` → `<stdio.h>` → `algorithm/replace.h` → `algorithm/insert.h` → `math/crc.h` → `math/md5.h` → `path/path.h` → `text/text_line.h`。
- **反例**：`fileAllot.cpp:1-2` 以一个空行开头，且只 include `fileAllot.h` 就使用 `FILE/fopen/fread/fseek/ftell/malloc/free/strtok/malloc`——全部靠 `object/object.h` 的传递包含；`file.cpp` 用 `strstr/strlen/strcmp/remove/rename/system/fopen/fwrite/fclose/strtoll`（`<cstring>/<cstdio>/<cstdlib>`）同样只靠传递包含。
- **处置**：补 `<cstdio> <cstring> <cstdlib>`；删掉 `file.h:5` 的 `#include "algorithm/search.h"`（`Cfile` 未使用 `Cfind` 任何符号——`f_find` 用的是 C 的 `strstr`）。

### CS-07 头文件守卫 = 文件名大写 + `_H`，`#endif` 带注释
- **判据**：`#ifndef <FILE>_H` / `#define <FILE>_H` … `#endif`；`#endif` 后注释文件名。
- **正例**：`file.h:1-2,85`（`FILE_H`，`#endif` 无注释）；`fileAllot.h:1-2,46`（`FILEALLOT_H`，`#endif` 无注释）、`text_line.h:1-2,45`。
- **反例**：`md5.h:1-2` 守卫为 `MD5_H_H_`（双 `_H_`）；`os.h:1` `#ifndef OS_H ` 行尾多一个空格（不影响功能但脏）；`file_action.i:1` 用 `FILE_ACTION_I` 给"数据表文件"加守卫，暗示它可被多次 include，实则它是定义（见 CS-08）。
- **处置**：新头文件用 `FILE_H` 形式；`md5.h` 改名待集中重构。

### CS-08 包内数据表放 `.i`，帮助串放 `_action.h`，且只允许一个 `.cpp` include 表
- **判据**：`*_action.i` 只含 `#include "<pkg>_action.h"` + `Action xxx_action[] = {...}` + `COUNT` 宏；`<PKG>_*_HELP` 帮助串定义在 `<pkg>_action.h` 里、`using namespace n_<pkg>;` 之前，任何 include 该头的 TU 都能复用；全仓库 `grep -l '#include ".*_action.i"'` 只能命中该包的一个 `.cpp`。
- **正例**：`file.cpp:2` 是唯一 include 点；`file_action.i:8-105` 的 73 行表（72 动作 + 锚点）、`file_action.i:107` 的 `FILE_ACTION_COUNT`；72 条 `FILE_*_HELP` 在 `file_action.h:108-205`。
- **反例**：`code_action.i` 曾把 17 条 `CODE_*_HELP` 的 `#define` 写在数组初始化器内部（落在 `Action code_action[] = {` 与 `};` 之间）。`#define` 是预处理指令，编译器看不到它，所以能编过；但它把一张表劈成两段，且帮助串只对 include 该 `.i` 的那个 `.cpp` 可见，别的 TU 想复用只能再抄一份。
- **反例**：`file_action.i:1-2` 的 `#ifndef FILE_ACTION_I` 守卫会让人误以为它是头文件；`Action file_action[]`（8）是非 `static`、非 `inline` 定义，若第二个 TU include 立刻 `multiple definition` 链接错误（`ai/kb/08-conventions.md` 的 `.i` 单 TU 约定只是口头约定）。
- **处置**：`.i` 只留 `#include` + 表；帮助串一律进 `<pkg>_action.h`（放在 `using namespace` 前一行，宏不受 namespace 影响）；表内禁止任何预处理指令；`.i` 内表加 `static` 或 `inline` 仍待集中重构。
- **门禁**：`python ai/file-class/tools/action_table_style.py` 检查 `src/**/*_action.i` 的 AT-01..AT-14（表唯一、表内无 `#`、**`.i` 内不得有 `_HELP` 宏**、全零锚点、`COUNT` 宏同名、TAB 缩进、6 字段、word 不重复）；`--fix-align` 按 6 列对齐重排。当前 9 张表 `errors=0 warnings=0`。

### CS-09 每个 `.cpp` 末尾放可开关的独立测试块
- **判据**：文件末尾为
  ```cpp
  #ifndef X_TEST
  #define X_TEST 0//1
  #endif
  #if X_TEST
  #include "all/all_h_include.h"
  int main(...) { ... }
  #endif
  ```
- **正例**：`file.cpp:822-833`（`FILE_TEST`）；`text_line.cpp:153-164`（`TEXT_LINE_TEST`）；`path.cpp:3-5`（`PATH_TEST`）。
- **反例**：`fileAllot.cpp:164-172` 只有 `#if FILEALLOT_TEST`，缺 `#ifndef/#define 0//1` 默认值（宏未定义时虽等价于 0，但违反"可一眼看出可开关"的约定）；`main.cpp:90` 用 `#if MAIN_TEST||_TEST` 的复合条件，把"全局 `_TEST`"也当入口开关，与单包约定不一致。
- **处置**：统一模板；测试块内不得依赖 `INCLUDE_ALL_H`（Linux 不可用，`ai/kb/10-pitfalls.md` P2），改用最小 include 集。

### CS-10 默认参数只写在声明处，且同一参数集的默认值只定义一次
- **判据**：`.h` 声明带默认值；`.cpp` 定义不得重复默认值（否则编译错误，属硬规则）；同名语义的参数默认值全包唯一。
- **正例**：`file.h:53`（`cat(start=0,size=-1,t=string)`）、`file.h:54`（`cut(...,out=cfile.out)`）、`file.h:75`（`swap(...,out="out")`）都是声明处默认值，`file.cpp` 定义处无默认值。
- **反例**："输出文件名"在 3 处给了 3 个不同默认：`file.h:8` `CFILE_FILE_OUT="cfile.out"`（`cut`/`copy-rename` 用）、`file.cpp:24` `s_output_fname="out_file"`（`cut()`/`copy()`/`rn()`/`swap()` 用）、`file.h:75` `swap` 形参默认 `"out"`；`diff` 日志又在 `file.h:70`/`file.cpp:19` 两处重复 `"diff.log"`。
- **处置**：抽 `FILE_DEFAULT_OUT`/`FILE_DEFAULT_DIFF` 到 `file.h`（或 `temp_def.h`），全部引用同一常量；"默认输出"必须选不会静默覆盖的值（见 F-20）。

---

## C. 类结构

### CS-11 类内区段顺序：public 数据 → 构造/析构 → `my_init` → 业务方法
- **判据**：`class` 内先 `public:` 数据成员，再 `public:` 构造/析构，再 `my_init`，最后业务函数（可按 brief 1.2 的分组顺序）。
- **正例**：`file.h:13-24`（数据）→ `25`（`public:`）→ `26-28`（构造/析构）→ `29`（`my_init`）→ `30-79`（业务）。
- **反例**：`fileAllot.h:22` 把 `CfileMem file_m;` 放在构造之前，`my_size` 之类生命周期辅助函数夹在业务里（`fileAllot.cpp:19-24` 的 `my_init` 在构造后面定义顺序倒置——文件内定义顺序不必与声明一致，但同包应统一）；`crc.h:13` 的 `my_size()` 定义在 `execute` 前、`insert.h:42` 的 `my_size()` 又在 `my_init` 后，跨包位置不统一。
- **处置**：新类遵循 `file.h` 的顺序；`my_size()` 紧挨 `my_init()`。

### CS-12 `my_init` 必须：设 `name`/`alias`、全部指针置 `nullptr`、给输出名/枚举默认值、`return 0`
- **判据**：`my_init` 体内对每个裸指针成员有 `= nullptr`，每个 `string` 有默认赋值，枚举有默认值；函数以 `return 0;` 结尾。
- **正例**：`file.cpp:11-26`（`Cfile::my_init`：5 个指针 null、2 个 `size_t` 0、`s_output_fname`/`display_type` 默认、`return 0`）；`myMemory.cpp:3-9`（`CmyMemory::my_init`：`allot_flag=0`、name/alias、`return 0`，指针由构造器设）。
- **反例**：`CfileAllot::my_init`（`fileAllot.cpp:19-24`）不初始化 `file_m`（依赖构造函数里的 `clear()`），若通过基类指针 `Object*` 只调 `my_init`，`start/current/end` 为未初始化值 → `freeMe` 随机 `free`。
- **处置**：`my_init` 里补 `this->file_m.clear();`；新类 `my_init` 与构造初始化二选一并保持一致。

### CS-13 构造函数只做初始化；有重副作用（读盘/建文件/起线程）必须在声明处注释
- **判据**：构造函数体 ≤ 3 行且只含赋值/`my_init`；若有 I/O，声明处必须注释 `//read file` 之类。
- **正例**：`file.cpp:28-31`（`Cfile()` 只调 `my_init`）；`file.cpp:33-37`（`Cfile(char*)` 构造即 `f_read`，但未注释——接近反例）。
- **反例**：`Cfile::Cfile(char* fname)`（`file.cpp:33-37`）隐藏一次完整文件 I/O 且吞掉失败；`CfileAllot(char*)`（`fileAllot.cpp:32-37`）、`CfileAllot(FILE*)`（`39-44`）同样构造即读盘，无失败通道。
- **处置**：构造函数不读盘，提供显式 `open()`/返回码；必须保留时在声明处写 `//WARNING: reads file in constructor`。

### CS-14 析构只释放/关闭自己拥有的资源，且析构必须可经基类指针安全调用
- **判据**：`~X` 只处理本类拥有的成员；基类若含虚函数，`~X` 应为 `virtual`；`delete` 与分配方式匹配（`new[]`↔`delete[]`、`malloc`↔`free`）。
- **正例**：`file.cpp:39-42`（`~Cfile` 只 `close()` `ap_fs`，缓冲区留给 `CmyMemory::~CmyMemory`；`myMemory.cpp:72-80` 用 `delete[]` 配对 `new char[]`）。
- **反例**：`object.h:250` `~Object()`、`myMemory.h:27` `~CmyMemory()`、`file.h:28` `~Cfile()` 均**非 virtual**，而类含 61 个虚函数（§4.1）→ 经 `Object*` delete 是 UB；`CfileAllot`（`fileAllot.h:20-43`）用 `malloc/free` 与 `CmyMemory` 的 `new[]/delete[]` 两套分配器并存。
- **处置**：加 `virtual ~Object();`（或至少 `virtual ~CmyMemory();`）；`Cfile` 与 `CfileAllot` 显式 `= delete` 拷贝/移动；统一分配器。

### CS-15 每个类提供 `size_t my_size() { return sizeof(Cx); }`
- **判据**：`grep -n "my_size" src/<pkg>/*.h` 对每个类至少命中一次。
- **正例**：`crc.h:13`（`Ccrc`）、`insert.h:42`（`Cinsert`）、`md5.h:57`（`Cmd5`）、`text_line.h:35`（`Ctext_line`）。
- **反例**：`Cfile`（`file.h` 全文无 `my_size`）、`CfileAllot`/`CfileMem`（`fileAllot.h` 无）、`Cpath`（`path.h` 无）。
- **处置**：按 `ai/kb/08-conventions.md` B 表补齐（`batch/insert-my_size.bat` 已有批量工具思路）。

---

## D. 参数与接口

### CS-16 `argv` 契约统一：`argv[0]`=程序名或上层命令词，`argv[1]`=动作词，`argv[2..]`=参数
- **判据**：所有 `deal_cmd`/`set_action_parameter`/`do_action` 按此下标取值；转发给子组件时显式声明它看到的 `argv[0]` 是什么。
- **正例**：`file.cpp:669-671` 的注释写明 `argv[0]=exe or system cmd, argv[1]=action, argv[2]=...`；`file.cpp:686/699/722/732` 按 `argv[3]+` 取参数；`main.cpp:75-80` 按同约定取。
- **反例**：`file.cpp:654-658` 给 `merge/replace/insert` 传 `(cmd.argc-1, &cmd.argv[1])`，使这三个函数看到的 `argv[0]` 是**动作词**、`argv[1]` 才是第一个文件；而 `Cfile` 自己的注释/其它分支仍按"argv[1]=动作"。同一类内两套下标语义，`replace.cpp:385`（`argv[5]`）、`insert.cpp:271`（`argv[6]`）都建立在"动作词占 0"的前提上。
- **处置**：抽出 `struct FileArgs { int argc; char** argv; }` 或在调用点注释 `//callee sees argv[0]=action`；更彻底的做法是改 `do_action` 传 `(argc-2, &argv[2])` 并统一子组件从 `argv[0]` 取第一个文件。

### CS-17 位置参数"先校验个数、后解引用"
- **判据**：取 `argv[n]` 前必须有 `argc > n` 判断；缺参时打印帮助并返回 `<0`。
- **正例**：`file.cpp:731-738`（compare/different：`argc>3` 才取 `argv[3]`，否则 `action_help` + `-1`）；`file.cpp:776-778`（swap：`argc<6` 直接 help + `-1`）；`file.cpp:576-580`（replace）、`588-592`（insert）。
- **反例**：`file.cpp:662,664` 的 `find/list` 分支直接 `this->cmd.argv[3]`；`set_action_parameter` 对 find/list **没有任何校验分支**（742-759 只处理 `fr`）→ `file find dir` 缺 term 时把 `nullptr` 传给 `printf("%s")`（`file.cpp:318`）与 `Cpath::list`（F-18）。
- **处置**：给 find/list 补 `argc>3` 分支；统一用 `require_args(argc, n, help)` 小工具。

### CS-18 数值参数用 `strtol/strtoll` 并检查 `endptr`，禁止 `atoi/atoll` 静默失败
- **判据**：数值解析必须检查 `*endptr=='\0'`（或用 `std::from_chars`）；解析失败返回错误码而不是 0。
- **正例**：`file.cpp:686/689/699/702/782-783` 都用了 `strtoll(argv[n], &endptr, 0)`（保留了可检查的指针）；`insert.cpp:274/280` 用 `atol`（反例）。
- **反例**：`file.cpp:686,689,699,702,782,783` 全部传了 `&endptr` 却**从不检查** → `file cut f abc` 静默按 start=0 处理；`file.cpp:810`、`main.cpp:81` 用 `atoll(argv[1])` 把非法动作名静默变 0。
- **处置**：抽出 `bool parse_long(const char*, long&)` 并统一；非法输入返回 -1 并打印用法。

### CS-19 输出/日志默认名使用同一常量，且默认值不得静默覆盖已存在文件
- **判据**：全包只有一个 `FILE_DEFAULT_*` 常量族；写文件前若目标已存在且用户未显式指定，必须报错或要求确认。
- **正例**：`file.h:8` 定义了 `CFILE_FILE_OUT`（有常量意识）。
- **反例**：`CFILE_FILE_OUT` 只被 `cut`/`copy` 分支使用（`file.h:54`、`file.cpp:693,723`），`s_output_fname` 默认 `out_file`（`file.cpp:24`）另起一套，`swap` 形参默认 `"out"`（`file.h:75`）第三套；`cut()`/`copy()`/`rn()` 无提醒地覆盖同名文件（F-20）。
- **处置**：统一 `FILE_DEFAULT_OUT`；写入前 `is_exist` 判定（或提供 `-f/--force` 才允许覆盖）。

### CS-20 `silent` 是位置无关开关，必须在参数解析前剥离/跳过
- **判据**：`get_cmd(argc,argv,"silent")` 定位后，`set_action_parameter` 解析位置参数时必须跳过该槽；`silent` 出现在任意位置都不改变其它参数含义。
- **正例**：`object.cpp:1649-1657` 的 `get_cmd` 从尾向头扫描、返回下标；`file.cpp:806` 用 `>0` 判定。
- **反例**：`file.cpp` 只置 `silent=1` 而不删除/跳过该 argv 槽（806）→ `file cat f silent` 时 `silent` 落在 `argv[3]` 被 `strtoll` 解析为 0（699），`file cut f 5 silent` 时 `argv[4]="silent"` 被解析为 0 → size=0（689）；`file cat f 0 10 silent` 的 `display_type`（`argv[5]`）永远解析不到。
- **处置**：`get_cmd` 返回下标后把该元素置空并让解析器跳过空槽；或改为 `--silent` 前缀解析。

---

## E. 返回码与诊断

### CS-21 返回码严格按 `<0 失败 / ==0 成功 / >0 结果值`；结果值不得当状态码
- **判据**：函数返回 0 表示成功、负值表示错误；若需要"结果"，用出参/`optional`/独立函数；`main` 退出码只取状态码。
- **正例**：`file.cpp:408-420`（`rm`：0/-1）、`422-433`（`rn`：0/-1）、`114-144`（`f_read`：0/-1）、`173-195`（`crc`：0/-1，值走出参）。
- **反例（本包重灾区）**：
  - `checksum` 返回校验和（`file.cpp:164`）——`>0x7FFFFFFF` 时为负，被当错误；
  - `cut` 返回写出字节数（`file.cpp:268`）；
  - `f_size` 返回文件大小（`file.cpp:104`）；
  - `f_write` 返回 `fwrite` 字节数（`file.cpp:523`）；
  - `is_exist` 成功返回 1（`file.cpp:51`）；
  - `compare` 用 1 表示"不同"（`file.cpp:439,449`）；
  - `do_action` 把这些值直接 `set_main_ret`（`file.cpp:641-665`）。
- **处置**：先在 `ai/kb/08-conventions.md` 明确"结果值"与"状态码"分离；新增函数一律 int 状态 + 出参；旧 API 在 `do_action` 层做映射（`exist → return 0/1` 映射为 `0/3` 等）。

### CS-22 禁止用 `size_t` 返回 `-1` 哨兵
- **判据**：`size_t` 返回值的函数不得 `return -1`；失败用 `bool`/`int` 状态 + 出参，或 `std::optional<size_t>`。
- **正例**：`Ccrc::execute`（`crc.h:14`）返回 `int` 状态、结果走出参——可作为范式。
- **反例**：`f_size`（`file.cpp:99,110`）、`f_write`（`file.cpp:519,528`）返回 `size_t` 却 `return -1` → `SIZE_MAX`；调用者（`compare`，`file.cpp:437-439`）把它当普通大小比较，导致"两文件都不存在 → 相等"（F-22）。
- **处置**：改签名 `int f_size(const char*, size_t* out)`；短期内在调用点用 `if (v == (size_t)-1)` 显式判并转换。

### CS-23 一切诊断输出必须受 `silent` 门控，且走统一输出前缀
- **判据**：新增 `printf`/`std::cout` 前必须有 `if (this->silent == 0)` 或等价封装；诊断格式统一（`is_exist=`、`size=`、`check_sum=` 这种 `key=value`）。
- **正例**：`file.cpp:53`（`is_exist=`）、`103`（`size=`）、`163`（`check_sum=`）、`193`（`check_crc=`）——都有 `silent` 门控。
- **反例**：`file.cpp:247`（cut 的 `cut file:...`）、`253`、`318`、`332`、`461-463`、`493`、`507-509`、`548`、`567`、`416`、`429`、`259`、`518`、`610`、`135` 全部无条件输出；`silent` 只能关掉一半输出（F-26）。
- **处置**：抽 `void Cfile::report(const char* fmt, ...)`，内部判 `silent`；错误类输出走 stderr（见 CS-24）。

### CS-24 错误信息走 `stderr`，正常结果走 `stdout`
- **判据**：`fprintf(stderr, ...)` 或 `std::cerr`；成功/数据输出用 `stdout`。
- **正例**：无（本包与依赖包全部用 `printf`/`cout`，只能算"预期方向"）。
- **反例**：`file.cpp:259`（`Error:can not create the %s file.`）、`416`（`Error deleting file`）、`429`、`518`、`610`；`f_read` 的 `error: only N could be read`（135）也无换行、无 stderr。
- **处置**：错误路径统一 `fprintf(stderr, ...)`；`silent` 不抑制错误（只抑制进度/信息）。

### CS-25 所有可能失败的资源调用必须检查返回值
- **判据**：`fopen/fclose/fwrite/fread/fflush/system/stream.open/stream.read/malloc` 的返回值都要判断；写类调用至少检查 `fwrite` 条数与 `ferror`。
- **正例**：`file.cpp:258-261`（fopen 失败 return -1）、`517-520`、`609-612`；`fileAllot.cpp:85`（malloc 失败 return 2）、`103-109`（fopen 失败 return EOF）。
- **反例**：`file.cpp:398/404`（`ap_fs.open` 不检查）、`249`（`f_read` 不检查）、`265`（`fwrite` 不检查）、`549/568`（`system` 返回值当成功标志）、`615/619/625`（`fwrite` 写入 `ret` 后不再看）、`521-523`（`fwrite` 结果直接返回，短写无告警）。
- **处置**：写类函数统一返回 `int` 状态；包装 `write_all(FILE*, const void*, size_t)` 循环处理短写。

---

## F. 平台与构建

### CS-26 平台差异集中用 `#if WINDOWS_OS` / `#if LINUX_OS`，一个平台一个整函数，不写裸 `#ifdef WIN32`
- **判据**：平台分支只出现在头文件/单函数级；每个平台分支的代码尽量共享；不得混用 `WIN32/_WIN32/__linux__` 与仓库宏。
- **正例**：`file.cpp:537-553`（Linux `merge`）与 `555-570`（Windows `merge`）整函数二选一；`os.h:4-31` 用仓库宏定义 `DIR_T`；`path.cpp:21-87`/`89-181` 两平台整段实现。
- **反例**：`file.cpp:375-381` 在 `func` 内部用两个 `#if` 包同一行调用（`r.replace(...)`），两分支除指针类型外完全相同，重复代码；`Cpath::display`（`path.cpp:234-246`）同样两分支重复。
- **处置**：把重复行抽成模板函数/宏 `CSYNC_REPLACE(p, find, target)`；新增平台差异必须在函数粒度。

### CS-27 平台宏必须恰好定义一个；缺失时编译期报错而不是链接期报错
- **判据**：`#if !defined(WINDOWS_OS) && !defined(LINUX_OS)` → `#error "target OS macro required"`；不得让某个函数只在平台分支里定义。
- **正例**：仓库构建脚本明确注入宏（Linux：`src/file/Makefile:9` `-DLINUX_OS`；Windows：`winIwant/file/file/file.vcxproj:108,124` `/D WINDOWS_OS=1`）。
- **反例**：`merge` 只在 `#if LINUX_OS`（537）与 `#if WINDOWS_OS`（555）里定义，而 `do_action:654` 无条件引用 `this->merge(...)`；两个宏都没定义时 `merge` 未声明/未定义 → 链接失败而非清晰报错；两个都定义时重复定义。`file.cpp` 全文没有 `#error` 兜底。
- **处置**：在 `file.h` 顶部加平台宏存在性检查；`merge` 提供"未实现"的默认定义（返回 -1 并打印），平台分支只覆盖实现。

### CS-28 测试入口与构建宏严格对齐：`X_TEST` 宏名 = 文件名大写 + `_TEST`，由构建脚本大写注入
- **判据**：源码 `#if FILE_TEST`；Makefile `-D$(main)_TEST=1`；构建脚本把用户输入转大写（`main=${1^^}`）。三者大小写一致。
- **正例**：`file.cpp:822-826`（`FILE_TEST`）；`src/file/Makefile:9`（`-D$(main)_TEST=1`）；`build.sh:10`（`make main=${1^^}`）→ `sh build.sh file` 得到 `-DFILE_TEST=1`，匹配。
- **反例**：`src/Makefile:10` 同型依赖大写变量；若直接 `cd src/file && make main=file`（小写），宏变成 `file_TEST=1`，与 `#if FILE_TEST` 不匹配 → 没有 `main()` → 链接失败（`ai/kb/10-pitfalls.md` P4 的现象同类）；`file.cpp:827` 的 `#include "all/all_h_include.h"` 在 Linux 上因反斜杠 include 不可用（该文件 3067 条 include 全为 `\`，见 `ai/kb/10-pitfalls.md` P2），而 `src/all/all_h_include.h:4` 实读确认为 `"action\action.h"`。
- **处置**：Makefile 增加 `$(if $(filter file,$(main)),$(error main must be uppercase FILE))` 之类守卫；测试块改用最小 include 集，不依赖 `all_h_include.h`。

---

## 附 A：评审勾选清单（28 条，逐条打勾）

> 用法：评审/重构时把对应方框改成 `[x]`；"现状"行给出该规则在本包的当前状态，便于排期。

- [ ] CS-01 类名 = `C` + 包名/名词，一文件一主类
- [ ] CS-02 命名空间 `n_<pkg>` + 尾随 `using namespace`
- [ ] CS-03 数据成员小写+下划线，无 `m_` 前缀
- [ ] CS-04 函数名动词开头，`f_` 只给 I/O 族
- [ ] CS-05 标识符拼写正确（`FileAtcion`/`relpace`/`dispaly` 等清零）
- [ ] CS-06 include 顺序正确 + 标准头显式包含
- [ ] CS-07 头文件守卫 = 文件名大写 + `_H`
- [ ] CS-08 `.i` 数据表单 TU include（定义加 `static`/`inline`）
- [ ] CS-09 每个 `.cpp` 末尾可开关测试块
- [ ] CS-10 默认参数只写在声明处，默认值全包唯一
- [ ] CS-11 类内区段顺序固定
- [ ] CS-12 `my_init` 全字段初始化 + `return 0`
- [ ] CS-13 构造函数无重副作用（或有注释）
- [ ] CS-14 析构只释放自有资源；基类析构 `virtual`
- [ ] CS-15 每类提供 `my_size()`
- [ ] CS-16 `argv` 下标契约统一
- [ ] CS-17 位置参数先校验后解引用
- [ ] CS-18 数值解析检查 `endptr`，禁止 `atoi/atoll` 静默失败
- [ ] CS-19 输出默认名统一，且默认不覆盖已有文件
- [ ] CS-20 `silent` 位置无关，解析前剥离
- [ ] CS-21 返回码 `<0/0/>0` 三态，结果值不混入
- [ ] CS-22 禁止 `size_t` 返回 `-1` 哨兵
- [ ] CS-23 诊断输出受 `silent` 门控
- [ ] CS-24 错误走 `stderr`
- [ ] CS-25 资源调用检查返回值（含短写/close）
- [ ] CS-26 平台差异整函数化，不重复代码
- [ ] CS-27 平台宏恰好一个，缺失 `#error`
- [ ] CS-28 测试宏与文件名/构建脚本大小写对齐

## 附 B：提交前快速检查清单

```bash
# 1) 拼写债（应为空；现状非空）
grep -nE 'Atcion|relpace|dispaly|instert|linue|Objetc' src/file/*.h src/file/*.cpp src/file/*.i

# 2) size_t 返回 -1
grep -nE 'size_t Cfile::|return -1' src/file/file.cpp

# 3) 未受 silent 门控的 printf/cout
grep -nE '(printf|cout)' src/file/file.cpp | grep -v silent

# 4) 未检查返回值的 fopen/fwrite/system/f_read
grep -nE 'fwrite|system\(|f_read\(|ap_fs.open' src/file/file.cpp

# 5) 平台分支完整性
grep -nE '#if (WINDOWS_OS|LINUX_OS)|#error' src/file/file.cpp src/file/file.h

# 6) 测试宏与文件名对齐
grep -n '_TEST' src/file/file.cpp src/file/fileAllot.cpp src/file/Makefile build.sh
```

## 附 C：本包现状统计

| 组 | 条数 | 已遵守 | 部分违反 | 完全违反 |
| --- | --- | --- | --- | --- |
| A 命名 | 5 | CS-02 | CS-01、CS-03、CS-04 | CS-05 |
| B 文件布局 | 5 | CS-10 | CS-06、CS-07、CS-09 | CS-08 |
| C 类结构 | 5 | CS-11、CS-12 | CS-13、CS-15 | CS-14 |
| D 参数与接口 | 5 | CS-16 | CS-17、CS-20 | CS-18、CS-19 |
| E 返回码与诊断 | 5 | — | CS-21、CS-23、CS-25 | CS-22、CS-24 |
| F 平台与构建 | 3 | — | CS-26、CS-28 | CS-27 |
| **合计** | **28** | **5** | **15** | **8** |

> 说明：本表按"本包代码现状"评估，不是评审结论；"完全违反"不代表阻塞发布，只表示该规则在本包内已被系统性破坏，需在重构任务里单独立项。
