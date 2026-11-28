# kb-framework 自检报告（task-1：草稿 01 / 03）

> 执行者：kb-framework（子智能体）。任务：`task-1`。
> 产物：`ai/file-class/drafts/01-five-layer-framework.md`、`ai/file-class/drafts/03-cli-mechanics.md`。
> 事实来源：`src/file/`、`src/object/`、`src/action/`、`src/memory/`、`src/main/`、`src/path/`、`src/math/`、`src/text/`、`src/output/`、`winIwant/file/`、`ai/skills/iwant-package/SKILL.md`、`ai/kb/`。
> 行号校验工具：.NET `File.ReadAllLines` 逐条比对（Windows PowerShell 5.1 的 `Get-Content` 对纯 LF 长行文件会错误合并行，已弃用其计数）。

## 1 产物与篇幅

| 文件 | 物理行数 | 字符数 | 汉字数 | 表格数 | 表格行数 | 完整路径引用 | 同文件简写引用 | “需实测确认” |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| `drafts/01-five-layer-framework.md` | 366 | 33,361 | 4,171 | 12 | 164 | 263 | 42 | 1 |
| `drafts/03-cli-mechanics.md` | 551 | 37,608 | 5,683 | 22 | 265 | 205 | 81 | 9 |

- 01 的关键表：43 条动作全表（43 个数据行，每行 10 个竖线，无断行）；此外有五层总图 5 行、文件表 7 行、头文件包含表 5 行、三角色表 3 行、六步对比 7 行、内核 API 矩阵 12 行、规模核对 9 行、fan-out 10 行、fan-in 10 行、一致项 12 行、偏离项 16 行。
- 03 的关键表：43 条命令参数表（43 个数据行，每行 9 个竖线，无断行）；此外有调用链步骤表 8 行、argv 布局 6 行、silent 抑制点 5 行、silent 占位 8 行、参数分支 8 行、do_action 21 行、8 个示例、退出码语义 9 行、旧产物观察 15 行、退出码丢失 6 条、错误文本 19+8+7 行、平台差异 13 行。
- 两篇结构合规：文首均有 `> 导语：`；文末均有“本章结论”列表（01 在第 9 节，第 352 行；03 在第 12 节，第 538 行）。
- 表格完整性：两篇目标表均在同一节内连续，中间无空行/小标题打断；每行竖线数与表头一致（校验脚本见第 2 节）。

## 2 43 条动作核对结果

校验方法：

1. 从 `src/file/file_action.i:70-128` 抽 43 个 `(ACTION_T)FileAtcion::X` 与每行命令词。
2. 从 `src/file/file.cpp:641-665` 抽全部 `FileAtcion::X`，去重。
3. 集合比较 + 01 表格 `(.i 行号, 命令词)` 与源码逐行比对 + 03 命令表命令词集合比对。

结果：

- `.i` 表 43 行；`do_action` 侧 43 个不同枚举值、43 次提及；**缺失 0、多余 0**（脚本 `missing_in_do_action=` 空、`extra_in_do_action=` 空）。
- 01 动作表 43 行，`.i 行号` 与命令词对 `file_action.i` **0 处不一致**。
- 03 命令参数表 43 个命令词，与 `.i` 43 个命令词集合 **0 差异**（另有两个 `file.exe ...` 示例行被宽松正则误计，已人工排除）。
- 发现并写入 01 的结构事实：表序错位 `list(36) → dir(38) → ll(39) → ls(37)`（`file_action.i:119-122`）；`FILE_ACTION_COUNT = 44`（`:133`）；HELP 宏 43 个（`:6-67`）；`action_class` 列 18/20 分组被引用（`none`、`write` 未用）；43 条 `action` 列全为 `nullptr`。
- `do_action` 21 个分支的构成：16 个多命令分支（13 对 + 3 组四命令）+ 5 个单命令分支（`read`/`cat`/`cut`/`crc`/`md5`）。

## 3 行号抽查 10 处

抽查方式：用 `File.ReadAllLines` 取 `文件[行号-1]`，人工核对“文档声称”与“源码实际”。

| # | 引用 | 源码实际内容（截断） | 在文档中的用途 | 结论 |
| ---: | --- | --- | --- | --- |
| 1 | `src/file/file.cpp:674` | `this->f_name = argv[2];` | 43 条动作的公共主参数落槽 | 一致 |
| 2 | `src/file/file.cpp:806` | `if (this->get_cmd(argc, argv, (char*)"silent") > 0) this->silent = 1;` | silent 的位置无关扫描 | 一致 |
| 3 | `src/file/file.cpp:810` | `if (this->action == 0) this->action = atoll(argv[1]);//no name` | 数字动作回退 | 一致 |
| 4 | `src/file/file.cpp:723` | `else { this->s_output_fname = (char*)CFILE_FILE_OUT; }` | copy/rn/mv 缺省输出名是 `cfile.out` | 一致 |
| 5 | `src/file/file.cpp:662` | `if (... FileAtcion::find ...) ... this->find(this->cmd.argv[2], this->cmd.argv[3]);` | find/fd 不校验 argc 直接读 argv[3] | 一致 |
| 6 | `src/object/object.cpp:1448` | `this->deal_cmd(argc - 1, &argv[1]);` | dispatch_cmd 的 argv 前移 | 一致 |
| 7 | `src/object/object.cpp:1649` | `int Object::get_cmd(int argc, char *argv[], char *cmd)` | silent 词扫描实现 | 一致 |
| 8 | `src/object/object.cpp:934` | `ACTION_T Object::get_action(Action * a, int count, char * name)` | 名称查表实现 | 一致 |
| 9 | `src/file/file_action.i:130` | `{ 0,0,EatcionRelation::none,nullptr },` | 动作表锚点 | 一致 |
| 10 | `src/file/file.cpp:641` | `if (... FileAtcion::read) this->set_main_ret(this->cat());` | read 复用 cat 默认参数 | 一致 |

补充：两篇全文共出现 263 处带完整路径的引用、42 处同文件简写引用；按 `(文件, 行)` 去重（区间引用按起点、终点各计一个目标）得到 **356 个唯一引用目标**，逐条检查文件存在性与行号范围：**0 个文件缺失、0 个越界**。另人工复核了区间端点：`file.cpp:538-553`（Linux merge）、`573-583`（replace）、`585-595`（insert）、`597-631`（swap）、`object.h:122-130`（Ccmd）、`fileAllot.h:29-35`（4 个 allot 重载）、`object.cpp:90-96`（Object 构造初始化）、`object.cpp:1500-1503`（通用六步 step6/return）等，均与引用语义一致。

## 4 与 `_brief.md` 不一致之处

以下按“brief 原文 → 源码事实”列出；两篇草稿均以源码为准，未照抄 brief。

| # | brief 位置 | brief 说法 | 源码/实测事实 | 证据 |
| ---: | --- | --- | --- | --- |
| 1 | §2 表格 | file 包“7 个文件、约 980 行” | 实际 7 个文件共 **1370 行**：file.h 85 + file.cpp 834 + file_action.h 77 + file_action.i 135 + fileAllot.h 46 + fileAllot.cpp 172 + Makefile 21 | 逐文件 `ReadAllLines` 计数 |
| 2 | §1.2 表头 | “共 39 个成员函数定义” | **55 个** `Cfile::` 成员函数定义（含 2 构造 + 1 析构 + 6 个 `f_append` 重载等），另有 1 个 `FILE_TEST` 下 `main` | `src/file/file.cpp:11-790`、`:828` |
| 3 | §1.2 表头 | “file.h 声明 44 个重载” | **54 个函数声明**（`src/file/file.h:26-79`，另 12 个公有数据成员在 `:14-24`） | `file.h` 行数/声明计数 |
| 4 | §1.5 | `CfileAllot` “allot ×5” | **4 个** `allot` 重载：`allot(FILE*, CfileMem*)`、`allot(char*, CfileMem*)`、`allot(char*)`、`allot(FILE*)` | `src/file/fileAllot.h:31-34`；定义 `src/file/fileAllot.cpp:74/79/98/103` |
| 5 | §1.2 `is_exist` 行 | “目录也返回 1” | Windows 旧产物实测目录返回 **0**（`is_exist=0`，`$LASTEXITCODE=0`）；Linux 未实测。`std::fstream` 对目录的打开结果是平台/实现相关的，需实测确认 | `src/file/file.cpp:44-55`；本报告第 6 节探针 |
| 6 | §1.7 #4 | `different` “用成员指针打印（file.cpp:493、500）” | 493 是 3 参版本打印；**500 是 `}`**，2 参重载的打印在 **507-509** | `src/file/file.cpp:493`、`:499-500`、`:507-509` |
| 7 | §1.2 `deal_cmd` 行 | “返回 0 恒定，丢弃 main_return_value” | `deal_cmd` 有 3 条早期 `return -1`（`file.cpp:795-799`、`:811`、`:814`）；成功路径 `:819` 返回 0。准确说法：**main 不使用 deal_cmd 返回值，只看 main_return_value**；“恒定返回 0”不成立于错误路径 | `src/file/file.cpp:790-820`、`:831-832` |
| 8 | §1.7 #20 | “`s_output_fname` 默认 `"out_file"` 会静默覆盖同名文件（cut/copy/rn/swap）” | my_init 的 `"out_file"`（`:24`）只在 **swap** 缺省时保留；cut/copy/rn/mv 在 `set_action_parameter` 里被显式改成 `CFILE_FILE_OUT="cfile.out"`（`:693`、`:723`）。因此默认覆盖名：cut/copy/cp/rn/mv = `cfile.out`；swap = `out_file` | `src/file/file.cpp:24`、`:693`、`:723`、`:784`；`src/file/file.h:8` |
| 9 | §1.4 | “Windows 构建：…（VS2022，`FILE_TEST` 定义）” | 结论成立，但落点不是 `PreprocessorDefinitions`，而是 `AdditionalOptions` 里的 `/D FILE_TEST=1 /D WINDOWS_OS=1` | `winIwant/file/file/file.vcxproj:108`、`:124` |
| 10 | 资产章（非本篇） | `ai/kb/18-file-package.md` 第 8 节称 `Cfile` 用到 `CfileAllot` | 源码不成立：`file.cpp` 的 include 列表（`:1-9`）无 `fileAllot.h`；包内 `CfileAllot` 仅出现在 `fileAllot.h/.cpp` 自身与其实测入口。草稿 01 已按源码写为“孤立 worker” | `src/file/file.h:4-6`、`src/file/file.cpp:1-9`、`src/file/fileAllot.cpp:164-172` |

补充说明（未改动 brief，仅记录）：brief §1.2 对 `checksum` 溢出、`f_read` 短读、`swap=-1` 等缺陷的描述与源码一致；§1.3/§1.4 的动作表、argv、silent、退出码主线事实均核对通过。

## 5 不确定项 / 需实测确认清单

1. **当前源码构建物的运行行为**：仓库根 `file.exe` 是 2024-05-16 15:57:48 的旧产物（101,888 字节），其帮助只有 35 条动作（缺 `list/dir/ll/ls/different/diff/swap/sw`），且 `md5` 帮助无 before/after，说明它早于当前源码。所有“旧产物实测”只用于核对返回码通路，不能代表当前源码。
2. POSIX 退出码截断值（-1→255、294→38、256→0）为按 POSIX wait 状态规则推导，未在 Linux 构建物上实测。
3. `exist <dir>` 在 Linux 上是否返回 1（brief 称 1，Windows 旧产物实测 0）。
4. Linux 下 `merge` 只给一个参数时 `cat > out` 是否挂起（源码推导，未实测）。
5. Linux `system()` 的返回码编码（wait status vs 退出码）及 `merge` 退出码映射。
6. Windows `cmd` 下 `%ERRORLEVEL%` 对 -1 的显示形式（PowerShell 的 `$LASTEXITCODE` 实测为 -1）。
7. `winIwant/file/file/file.vcxproj` 设置 `CharacterSet=Unicode` 时，MSBuild 是否实际注入 `UNICODE/_UNICODE`（未查看生成的 cl 命令行）；注入与否影响 `DIR_T` 宽窄。
8. Windows `copy` 的输出文本（“1 file(s) copied”）随系统语言/版本变化。
9. `md5` 失败时摘要区未初始化（`Cmd5::my_init` 未清零，`src/math/md5.cpp:2-12`）；旧产物实测打印 32 个 `0`，当前构建可能是任意值。
10. `find` 横幅里的 `printf("%s", nullptr)` 属 UB；glibc/UCRT 实测输出 `(null)`，但标准不保证。
11. `CfileAllot::fsize` 的 2 GB 上限（`ftell` 返回 `long`，源码注释在 `src/file/fileAllot.cpp:118`）对 >2 GB 文件的实际行为。
12. 当前源码下 `cat start 越界`、`cut` 负 `start`、`swap size==-1` 的实际崩溃/越界形态（未用当前构建物实测；旧产物 `cat a.txt 99` 无输出、退出 0，是 `Cdisplay::display` 的 `start > end` 保护 + `cat` 忽略返回值造成的）。

## 6 旧产物探针记录（仅证返回码通路，非当前源码结论）

- 探针对象：`E:\github\iwant\file.exe`（101,888 字节，2024-05-16 15:57:48）。
- 方法：复制到 `%TEMP%` 独立目录，按需创建 `a.txt`（`abc`，3 字节）/`b.txt`（`abc`）/`c.txt`（`abd`）与 `subdir`；逐条执行并记录 stdout 与 `$LASTEXITCODE`；结束后删除临时目录。未在仓库工作区产生文件。
- 帮助行数：旧产物无参数时输出 `[action]:` + 35 条动作（当前源码为 43 条）。

| 命令 | stdout（摘要） | 退出码 |
| --- | --- | ---: |
| `file.exe`（无参数） | 36 行帮助（35 动作） | -1 |
| `file.exe nope a.txt` | 空 | -1 |
| `file.exe 999 a.txt` | 空 | -1 |
| `file.exe 1 a.txt` | `abc` | 0 |
| `file.exe 12abc a.txt b2.txt` | 空（`a.txt` 改名为 `b2.txt`） | 0 |
| `file.exe exist a.txt` | `is_exist=1` | 1 |
| `file.exe exist missing.txt` | `is_exist=0` | 0 |
| `file.exe exist a.txt silent` | 空 | 1 |
| `file.exe size a.txt` | `a.txt size=3` | 3 |
| `file.exe size missing.txt` | 空 | -1 |
| `file.exe read missing.txt` | 空 | -1 |
| `file.exe checksum a.txt` | `check_sum=0x00000126` | 294 |
| `file.exe md5 a.txt` | `900150983CD24FB0D6963F7D28E17F72` | 0 |
| `file.exe md5 missing.txt` | 错误消息 + 32 个 `0` | -1 |
| `file.exe compare a.txt b.txt` | `file : a.txt == b.txt` | 0 |
| `file.exe compare a.txt c.txt` | `file : a.txt != c.txt` | 1 |
| `file.exe compare m1.txt m2.txt`（都不存在） | `file : m1.txt == m2.txt` | 0 |
| `file.exe cp a.txt` | 空（生成 `cfile.out`） | 3 |
| `file.exe cut a.txt 0 2 silent` | 空（生成名为 `silent` 的文件） | 2 |
| `file.exe cut a.txt 99 2 out.bin` | `Cfile::cut start out of file size` | 0 |
| `file.exe create no_such_dir\x.bin` | 空 | 0 |
| `file.exe add added.bin` | 空（创建文件，证实 `add=create`） | 0 |
| `file.exe rn a.txt` | 空（`a.txt` 改名为 `cfile.out`） | 0 |
| `file.exe exist subdir`（目录） | `is_exist=0` | 0 |
| `file.exe find .` | `dir=.\(null)` | 0 |
| `file.exe cat a.txt 0 2 hex` | `61  62` 与 `62` 两段（证实 `Cdisplay::display` hex 分支重复输出） | 0 |
| `file.exe cat a.txt 99` | 空 | 0 |
| `file.exe fr . txt` | 36 行帮助 | -1 |
| `file.exe swap a.txt b.txt 0 2` | 空（旧产物无 `swap` 动作，按未知动作处理） | -1 |

## 7 写入范围声明

- 本任务只创建/修改：
  - `ai/file-class/drafts/01-five-layer-framework.md`
  - `ai/file-class/drafts/03-cli-mechanics.md`
  - `ai/file-class/notes/kb-framework-selfcheck.md`（本文件）
- 未修改 `src/`、`doc/` 下任何文件。`git status --porcelain` 只显示 `?? ai/file-class/` 与 `?? doc/file/file-class/`（后者非本任务产物），无 tracked 文件变更。

## 8 结论

- 两篇草稿均满足 task-1 的格式与内容要求：导语 + 本章结论、43 条动作/命令全表、完整调用链、8 个真实命令示例（含 silent 位置、缺参、非法动作、退出码）、错误文本清单、Win/Linux 差异、退出码丢失分析。
- 全部结论可回指源码行号；356 个唯一引用目标 0 越界；43 条动作与 `do_action` 双向核对 0 差异。
- 与 brief 的 10 处不一致已按源码纠正并记录（第 4 节）；12 项不确定已标注“需实测确认”（第 5 节）。
