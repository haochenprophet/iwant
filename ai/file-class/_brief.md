# file-class 研究/写作总纲（所有子任务必读）

本文件是 `ai/file-class/` 工作区的唯一事实基线与格式契约。**先读完本文件再动手**，不要凭印象写。

## 0. 目标与目录分工

研究对象：`src/file/`（`file.h` `file.cpp` `file_action.h` `file_action.i` `fileAllot.h` `fileAllot.cpp` `Makefile`），及其依赖框架（`object/` `memory/` `action/` `path/` `output/` `algorithm/` `math/` `text/` `main/` `all/` `global/`）。

| 路径 | 角色 | 谁写 |
| --- | --- | --- |
| `ai/file-class/drafts/*.md` | **工作草稿**（AI 生成物，允许粗糙，但事实必须准） | 各子智能体 |
| `ai/file-class/_brief.md` | 本纲 | 主智能体 |
| `ai/file-class/notes/` | 研究笔记、验证明细 | 各子智能体 |
| `ai/file-class/tools/` | 校验/导出脚本 | 主智能体 |
| `doc/file/file-class/` | **最终交付**（定稿文档+数据+参考实现） | 主智能体定稿 |

硬规则：**不要修改 `src/` 下任何文件**，不要写 `doc/`（那是主智能体定稿区）。只写 `ai/file-class/drafts/`、`ai/file-class/notes/`。

## 1. 已核实事实基线（可直接引用；行号已核对，勿再猜）

### 1.1 类结构

- `Cfile : public CmyMemory`，`CmyMemory : public Object`（`src/file/file.h:11`、`src/memory/myMemory.h:16`）。
- `Cfile` 公有数据成员（`file.h:14-24`，共 **12 个**）：`string f_name`（目标文件）、`string s_output_fname`（输出名，默认 `"out_file"`）、`std::fstream ap_fs`、`char *src_file`、`char *target_file`、`char *fname_left`、`char *fname_right`、`char *diff_file`（默认 `"diff.log"`）、`char *crc_func`、`size_t swap_start/swap_size`、`DisplayType display_type`。**全部 public**，无封装。
- 构造：`Cfile()`（`file.cpp:28`）、`Cfile(char* fname)`（`file.cpp:33`，构造即读盘）、析构 `~Cfile()`（`file.cpp:39`，只 `close()` 不 `delete`；内存由 `CmyMemory::~CmyMemory` 释放）。
- `Cfile::my_init`（`file.cpp:11`）设置 `name="Cfile"`、`alias="file"`、各指针 null、`s_output_fname="out_file"`、`display_type=string`。
- **无**拷贝构造/拷贝赋值/移动构造/移动赋值；`addr` 为裸 `char*`，`CmyMemory::allot` 用 `new char[size]`，`delete_me` 用 `delete[]` —— 默认拷贝会造成 double free（rule of three 违背）。
- `Object::~Object()`（`object.h:249`）与 `CmyMemory::~CmyMemory()`（`myMemory.h:27`）**都不是 virtual**，但类含虚函数（`Object::func/my_init/deal_cmd/do_action` 等），经基类指针删除派生对象是 UB。

### 1.2 函数清单（经子任务实测复核：`file.h` 声明 **54 个函数**；`file.cpp` 有 **55 个成员函数定义** + 1 个测试 `main`）

| 组 | 行号 | 要点 |
| --- | --- | --- |
| `is_exist` | 44 / 57 | 用 `std::fstream` 打开判存在；成功/失败都向 stdout 打印（除非 `silent`）；目录也返回 1 |
| `f_append` ×6 | 63,77,83,89,286,292 | `in\|out\|app` 打开、**每次调用后 close**、**不检查流状态**、失败仍 `return 0` |
| `f_size` | 96 / 107 | 两个版本；打开失败 `return -1`（`size_t` → SIZE_MAX）；`f_size()` 用 `this->size-1` |
| `f_read` | 114 / 146 | 整文件读入 `addr`，`allot(len+1,FileData_T,MY_MEMORY_REALLOT)`，末尾补 `'\0'`，**`this->size=len`**；读不满只 `error++` 仍把 `len` 当有效长度 |
| `checksum` | 152 / 167 | 逐字节 `unsigned char` 累加，**返回值类型 int**（>8.4MB 的 0xFF 数据会溢出为负）；整文件读入 |
| `crc` | 173 / 197 | 借 `Ccrc::execute(func,addr,size,&crc)`；默认 `"crc32"`；结果走出参，打印受 `silent` 控制 |
| `md5` | 203 / 214 | 借 `Cmd5::file()`（**流式 1KB 分块**，`src/math/md5.cpp:173`），`before/after` 前后缀打印；`md5()` 未判空文件名 |
| `before_md5`/`after_md5` | 219 / 227 | 前缀/后缀打印钩子 |
| `cat` | 235 | 先整文件读入，再 `Cdisplay::display(addr+start, addr+size, t)` —— **end 用了 `addr+size` 而不是 `addr+start+size`，带 start 时显示区间错误** |
| `cut` | 245 / 271 | 整文件读入后 `fwrite(addr+start,size)`；`start>size` 打印后 `return 0`（假成功）；`f_read` 返回值被忽略；返回 `size`（int） |
| `copy` | 276 / 281 | 内部就是 `cut(f,0,-1,to)` |
| `f_find` | 297 / 310 | 用 `strstr`（遇 `'\0'` 停止，二进制不安全）；`if(size==0||f_name!=f_name)` 用 `std::string != char*`（`f_name` 为 null 时 UB）；无跨块匹配 |
| `find`/`list` | 315 / 324 | 都转发 `Cpath::list(dir,term,0,1,1)`（display=0、入列表=1、递归=1），`list` 只是 `find` 的别名 |
| `find_relpace` | 329 | 递归列目录后 `p.execute(this)` → 逐文件回调 `Cfile::func` |
| `is_exist_func` | 341 | 逐次 `f_find` 后判 `*(cp-1)`，`cp==addr` 时**越界读 1 字节**；`dispaly` 拼写错误 |
| `func` | 366 | 回调：`fr` 走 `Creplace::replace(p,p,argv[4],argv[5])`（**argv 未判长度**）；`read/cat` 走 `f_read(p)` |
| `create` | 393 | `in\|out\|trunc` 打开后**不关闭**、不检查失败 |
| `rm`/`rn` | 408 / 422 | `remove()`/`rename()` 薄封装；空名字时 `c_str()` 为 `""` |
| `compare` | 435 / 456 | 先各 `f_size` 一次，再各构造一个 `Cfile` 读一遍 → **每个文件 2 次打开/读取**；返回值 0 相等 / 1 不等 / -1 错误 |
| `different` | 467 / 502 | 读两文件 → `Ctext_line::split_line` → `diff()`；**`printf` 用的是 `this->fname_left/right`（可为 null）而非入参**；相等分支只逐字节比 |
| `f_write` ×3 | 513,526,532 | `fopen("wb")` 全量覆盖；`end<=start` 返回 **-1（size_t）**；`f_write(name)` 用当前缓冲区 |
| `merge` | 538(Linux)/556(Win) | **拼字符串交给 `system()`**：Linux `cat a b > out`、Windows `copy /B a + b out`；文件名不转义 → 空格失败、命令注入 |
| `replace` | 573 | 转发 `Creplace::replace(argc,argv)`，`argc<6` 报错 |
| `insert` | 585 | 转发 `Cinsert::insert(argc,argv)`，`argc<7` 报错 |
| `swap` | 597 / 633 | `src[0..size)` 覆盖 `target[start..]` 后接 `target[start+size..]`；**`size==-1` 时 `write_size=src.size` 但后续仍用 `size=-1` 算 `target.size-start+1`** → 越界读 1 字节；`size>src.size` 未校验；`fwrite` 返回值未查 |
| `do_action` | 639 | 43 条动作的 `if` 链，逐条 `set_main_ret(...)`；**忽略各函数返回值的语义差别**；恒 `return 0` |
| `set_action_parameter` | 671 | `this->f_name=argv[2]` 无条件；`crc/cut/cat/copy-rename-compare-fr-md5-swap` 分支分别解析参数；`find/list` **完全不校验** |
| `deal_cmd` | 790 | 六步：`argc<3` 打帮助 → 存 `cmd` → `get_cmd("silent")` → `get_action`（0 则 `atoll(argv[1])`）→ `set_action_parameter` → `do_action`；**返回 0 恒定，丢弃 `main_return_value`** |
| `main` | 828 | 仅在 `#if FILE_TEST` 内，`#include "all/all_h_include.h"`，`Cfile f; f.deal_cmd(argc,argv); return f.main_return_value;` |

### 1.3 动作表

- `FileAtcion` 枚举（`file_action.h:30-75`）：`none, read, cat, cut, copy, cp, create, add, remove, rm, _delete, del, rename, rn, move, mv, exist, ex, size, sz, merge, merge_op, replace, rp, compare, fc, insert, ins, checksum, chksum, crc, md5, find, fd, find_replace, fr, list, ls, dir, ll, different, diff, swap, sw`。
- **值是顺序整数，不是 `BITn`**（与 `ai/skills/iwant-package/SKILL.md` 的"动作值必须 = BITn"规范冲突，属包级技术债）。
- `FileAtcionClass`（`file_action.h:6-28`）只在动作表第 1 列出现，**运行期无人使用**（`Object::deal_action` 按 `a[i].action` 指针派发，而 file 表该列全为 `nullptr`）。
- `file_action[]`（`file_action.i:69-131`）：**43 条动作 + 1 条锚点 = 44 行**；`FILE_ACTION_COUNT=44`；锚点为 `{0,0,none,nullptr}`（少两个字段，`help` 为 null）。
- HELP 宏（`file_action.i:6-67`）：43 条中 `FILE_MERGE_OP_HELP`、`FILE_FR_HELP`、`FILE_FIND_RELPACE_HELP` 等存在拼写/命名问题（`relpace`、`instert_data`、`linue_number`）。
- `Cfile::do_action` 用 `if` 链而非 `Object::deal_action`，两套派发机制并存，后者在 file 包内是死代码。

### 1.4 命令行链路（已核实）

```
file.exe <action> <arg2> [arg3..argN] [silent]
  main()                      file.cpp:828  (仅 FILE_TEST)
  └ Cfile::deal_cmd           file.cpp:790
      ├ argc<3 → action_help(file_action, 44) → -1
      ├ cmd.argc/cmd.argv    ← 原始 argv（含 argv[0]）
      ├ get_cmd(argc,argv,"silent")  → silent=1   object.cpp:1649
      ├ get_action(file_action,44,argv[1]) → ACTION_T；未命中则 atoll(argv[1])；仍 0 → -1
      ├ set_action_parameter  file.cpp:671  ← 参数落字段
      └ do_action             file.cpp:639  ← 分支执行 + set_main_ret
```

关键事实：
- `argv[0]` 是程序名或**上层命令词**（`dispatch_cmd` 会把 `argv` 前移一位再调 `deal_cmd`，见 `object.cpp:1448`），因此 `Cfile` 内部把动作词一律记作 `argv[1]`。
- `silent` 不是动作，是**位置无关的开关词**：`get_cmd` 从尾向头扫，命中即 `silent=1`（不删除该词，仍占用一个 argv 槽）。
- C 标准保证 `argv[argc]==nullptr`，所以 `argv[3]` 在 `argc==3` 时读到的是空指针而非越界 —— 这是 `file.exe find dir`（缺 term）不崩但静默失败的原因。
- `main_return_value` 初值 `-1`（`object.cpp:123`），只有 `set_main_ret` 改动；`deal_cmd` 不返回它，只有测试 `main` 用它。
- Windows 构建：`winIwant/file/file.vcxproj`（VS2022，`FILE_TEST` 定义）；Linux：`src/file/Makefile`（`g++ -std=gnu++11 -DLINUX_OS -D$(main)_TEST=1`）。仓库根 `file.exe` 为 2024-05-16 的旧产物。

### 1.5 `CfileAllot`（`fileAllot.*`）

- `CfileMem`（POD，`fileAllot.h:7-18`）：`start/current/end/file_size/read_size/empty` + `clear()`。
- `CfileAllot : public Object`：三构造（无参/文件名/`FILE*`）、`allot` ×5、`fsize`、`display` ×3、`token` ×2、`freeMe` ×2。
- 用 `malloc/free`（与 `CmyMemory` 的 `new[]/delete[]` **两套分配器**）；`fsize` 用 `fseek END + ftell`（`long`，32 位平台 2GB 上限，源码注释已承认）。
- `token()` 用 `strtok` **原地改写缓冲区**；`token(delimit)` 返回恒 0，丢弃所有 token。
- 无拷贝控制；`~CfileAllot` 释放 `file_m.start`。

### 1.6 框架契约（`object/`）

- 六步 `deal_cmd(argc,argv,action,count,min_input)`（`object.cpp:1470`）是通用版本；`Cfile` 自己重写了一份（少了 `min_input` 参数，硬编码 3）。
- `Object::get_action(char* name)`（`object.cpp:944`）会**移动 `this->action_table` 指针**（bug）；带 `Action*` 参数的版本不移动。
- `Object::is_action_end`（`object.cpp:915`）判据是 `t==0 && action_class==0 && name==nullptr`。
- 返回码语义（仓库级约定）：`<0` 无事可做/失败，`==0` 成功，`>0` 失败（见 `ai/kb/08-conventions.md`）。file 包内大量函数违反（返回"结果值"当状态码，如 `checksum`、`f_size`、`cut`、`f_write`）。
- 诊断输出：`OUT_LINE`/`AT_LINE`/`WHERE_I` 宏、`printf` 与 `std::cout` 混用；`silent` 字段用于抑制。

### 1.7 已知缺陷清单（seed，写作时必须被覆盖到，编号将在定稿用 F-xx）

1. `Cfile::cat` 显示区间错误（`file.cpp:241`）。
2. `Cfile::f_size()` off-by-one（`file.cpp:107-109` vs `f_read` 的 `size=len`）。
3. `Cfile::swap` 在 `size==-1` 时越界读、`size>src.size` 未校验（`file.cpp:614-626`）。
4. `Cfile::different` 用成员指针打印（`file.cpp:493`、`500`），API 调用时为空指针。
5. `Cfile::merge` 命令注入 / 空格文件名失败（`file.cpp:538-570`）。
6. `Cfile::checksum` 返回 `int`，求和溢出（`file.cpp:152-165`）。
7. `Cfile::f_read` 读不满时仍以 `len` 为有效长度（`file.cpp:131-140`）。
8. `Cfile::f_append` 忽略流状态、失败报成功（`file.cpp:63-75`）。
9. `Cfile::create` 不关闭流、不检查失败（`file.cpp:393-406`）。
10. `Cfile::is_exist_func` 的 `*(cp-1)` 越界（`file.cpp:351`）。
11. `Cfile::compare` 双倍 I/O（`file.cpp:437-450`）。
12. `Cfile::f_find` 用 `strstr` 处理二进制 + null 指针 UB（`file.cpp:297-308`）。
13. `Cfile::cut` 忽略 `f_read` 失败、`start>size` 返回 0（`file.cpp:245-269`）。
14. `Object::get_action(char*)` 副作用（`object.cpp:944-955`）。
15. `Object`/`CmyMemory` 析构非虚 + `Cfile` 无拷贝控制（double free/UB）。
16. 动作值是顺序值而非 `BITn`；`FileAtcionClass` 死字段；`do_action` 与 `Object::deal_action` 双轨。
17. `deal_cmd` 恒返回 0，退出码丢失。
18. `find`/`list` 缺参不校验（`argv[3]` 为空指针传入 `Cpath::list`）。
19. `f_write`/`f_size` 用 `size_t` 返回 `-1` 哨兵。
20. `s_output_fname` 默认 `"out_file"` 会**静默覆盖**同名文件（`cut`/`copy`/`rn`/`swap`）。

> 以上均可再核实。发现新缺陷请加入，**不要为了凑数编造行号**。

## 2. 五层框架（写作骨架）

| 层 | file 包落点 | 事实 |
| --- | --- | --- |
| package | `src/file/`（目录名 = MK_TAG = 命名空间后缀 = alias） | 7 个文件、约 980 行；依赖 `object/memory/action/path/output/algorithm/math/text` |
| namespace | `n_file`（`file.h:9`），`n_fileAllot`（`fileAllot.h:6`），闭合后 `using namespace` | 命名空间与类名不释放到全局则调用方要写 `n_file::Cfile` |
| class | `Cfile`（命令对象）、`CfileAllot`（worker）、`CfileMem`（POD） | 包内三角色齐全，是本仓库"建包"范本 |
| command | `deal_cmd` + 动作表 + `action_help` | 一包一个命令对象；`Cfile::deal_cmd` 重写了通用六步 |
| action | `FileAtcion` enum + `Action[]` + HELP 宏 + 锚点 | 43 动作 + 锚点；值非 BITn；表格在 `.i` 中（单 TU 约定） |

## 3. 文献 ID 契约（写优化条目时引用）

**只允许**引用下表中的 ID；编号固定，不得改号、不得新增编号（文献作者可在 S01–S40 内修正元数据，并可新增 S41–S60）。

| ID | 文献（元数据待文献作者核实） | 用于 |
| --- | --- | --- |
| S01 | POSIX.1-2017 / IEEE Std 1003.1-2017（The Open Group Base Specifications Issue 7） | 语义基线：open/read/write/fsync/rename/unlink/stat |
| S02 | Linux man-pages（read(2) write(2) fsync(2) open(2) rename(2) mmap(2) copy_file_range(2)） | 系统调用契约、EINTR/短读/原子性 |
| S03 | Microsoft Learn：File Management Functions、CreateFileW、ReadFile、FlushFileBuffers、MoveFileEx、GetFileAttributesEx | Windows 语义与 `\\?\` 长路径 |
| S04 | Ritchie & Thompson, The UNIX Time-Sharing System, CACM 1974 | 文件即字节流的设计原点 |
| S05 | McKusick et al., A Fast File System for UNIX, ACM TOCS 1984 | 块/片段/元数据布局 |
| S06 | Rosenblum & Ousterhout, The Design and Implementation of a Log-Structured File System, ACM TOCS 1992 | 顺序写、日志结构 |
| S07 | Seltzer et al., File System Logging versus Clustering, USENIX ATC 1995 | 日志 vs 软更新 |
| S08 | Tweedie, Journaling the Linux ext2fs File System, LinuxExpo 1998 | 日志模式与崩溃一致性 |
| S09 | Mathur et al., The new ext4 filesystem: current status and future plans, OLS 2007 | ext4 延迟分配/extent |
| S10 | Pillai et al., All File Systems Are Not Created Equal, OSDI 2014 | 应用层崩溃一致性协议（fsync/rename 顺序） |
| S11 | Nightingale et al., Rethink the Sync, OSDI 2006 / ACM TOCS 2008 | 同步语义与性能权衡 |
| S12 | Chen et al., Using Crash Hoare Logic for Certifying the FSCQ File System, SOSP 2015 | 崩溃一致性形式化 |
| S13 | Axboe, Efficient IO with io_uring, 2019（kernel docs） | 异步 I/O、批量提交 |
| S14 | Axboe, Linux Block IO: Multi-queue SSD Access, SYSTOR 2013 | 现代存储并行度 |
| S15 | Ousterhout, Why Aren't Operating Systems Getting Faster As Fast as Hardware?, USENIX 1990 | 系统调用/内存拷贝开销 |
| S16 | Harter et al., A File Is Not a File, SOSP 2011 | 真实 workload 的 I/O 尺寸分布 |
| S17 | Ghemawat et al., The Google File System, SOSP 2003 | 大文件/追加/校验和 |
| S18 | O'Neil et al., The Log-Structured Merge-Tree, Acta Informatica 1996 | 写放大/合并 |
| S19 | Bonwick et al., ZFS End-to-End Data Integrity, 2006（元数据待核） | 端到端校验和 |
| S20 | Myers, An O(ND) Difference Algorithm and Its Variations, Algorithmica 1986 | 行级 diff |
| S21 | Hunt & McIlroy, An Algorithm for Differential File Comparison, Bell Labs 1976 | diff 工程实现 |
| S22 | Tichy, The String-to-String Correction Problem with Block Moves, ACM TOCS 1984 | 块移动/增量编码 |
| S23 | Percival, Naive Differences of Executable Code (bsdiff), 2003 | 二进制差分 |
| S24 | Karp & Rabin, Efficient Randomized Pattern-Matching Algorithms, IBM J. Res. Dev. 1987 | 滚动哈希/分块 |
| S25 | Knuth, Morris & Pratt, Fast Pattern Matching in Strings, SIAM J. Comput. 1977 | 线性匹配 |
| S26 | Boyer & Moore, A Fast String Searching Algorithm, CACM 1977 | 亚线性匹配 |
| S27 | Koopman & Chakravarty, CRC Polynomial Selection for Embedded Networks, DSN 2004 | CRC 选型与检错能力 |
| S28 | NIST FIPS 180-4, Secure Hash Standard（SHA-2） | SHA-256 语义 |
| S29 | RFC 1321, The MD5 Message-Digest Algorithm, 1992 | MD5 已不安全 |
| S30 | NIST FIPS 202, SHA-3 Standard | 现代哈希备选 |
| S31 | Merkle, A Certified Digital Signature, CRYPTO 1989 | 哈希树/增量校验 |
| S32 | Kleppmann, Designing Data-Intensive Applications, O'Reilly 2017 | 持久性/原子改名实践 |
| S33 | SQLite, Atomic Commit In SQLite（sqlite.org/atomiccommit.html） | 回滚日志/WAL 的工程范例 |
| S34 | SQLite, How To Corrupt An SQLite Database File | 崩溃/部分写的真实案例 |
| S35 | Drepper, What Every Programmer Should Know About Memory, 2007 | 缓存/内存带宽 |
| S36 | ISO/IEC 14882:2020（C++20）、ISO/IEC 9899:2018（C18） | `std::filesystem`、`std::span`、`std::expected` 依据 |
| S37 | Stroustrup & Sutter, C++ Core Guidelines | RAII、资源所有权、错误处理 |
| S38 | SEI CERT C++ Coding Standard | 整数溢出、资源泄漏、异常安全 |
| S39 | CWE-22 / CWE-362 / CWE-367 / CWE-377 | 路径穿越、竞态、TOCTOU、临时文件 |
| S40 | Dean & Barroso, The Tail at Scale, CACM 2013 | 并行/尾延迟 |
| S41+ | 文献作者新增（每条须可验证：DOI/arXiv/官方文档 URL） | — |

## 4. 300 条优化：分区与边界（严格）

| 分区 | 编号 | 文件 | 主题范围 | 不得涉及 |
| --- | --- | --- | --- | --- |
| P1 | O-001…O-060 | `drafts/opt-01-io-core.md` | 数据通路与 I/O 核心：`f_read/f_write/f_append/f_size/cat/cut/copy/f_find`、缓冲区所有权、二进制安全、短读/EINTR、大文件、文本/二进制模式、编码、流式 vs 全量、mmap、`pread/pwrite`、`readv/writev`、`copy_file_range/sendfile`、`io_uring/IOCP`、`O_DIRECT`、块大小、页缓存提示、部分写、零拷贝 | 目录/路径（P2）、持久性协议（P3）、算法选型（P4）、CLI/框架（P5） |
| P2 | O-061…O-120 | `drafts/opt-02-metadata-path.md` | 元数据/目录/路径/名称：`is_exist`、`rm/rn/create`、`list/find/fr`、`Cpath` 协作、`stat/lstat/fstat`、类型判定、时间戳、权限位、属主、硬/软链接、junction、ADS、目录枚举与排序、递归与符号链接环、通配/`term`、路径规范化、分隔符、相对/绝对、盘符、UNC、`\\?\` 长路径、保留名/8.3、大小写、Unicode/UTF-16/UTF-8/BOM、非法字符、路径拼接、穿越防护、`is_exist` 的 TOCTOU 语义、列表输出格式与 UX | 崩溃一致性（P3）、匹配算法（P4）、跨命令统一 CLI 设计（P5） |
| P3 | O-121…O-180 | `drafts/opt-03-reliability-safety.md` | 可靠性/一致性/安全：原子写（temp+rename）、`fsync/fdatasync`/目录 fsync、崩溃一致性协议、日志/WAL 借鉴、`checksum/crc/md5` 的**语义与选型**、流式校验、比较/差分/合并/替换/插入的**事务语义**、锁（flock/fcntl/LockFileEx）、并发与线程安全（`ap_fs`、成员状态）、TOCTOU/符号链接攻击、临时文件、创建权限/umask、安全擦除、备份/回滚、`errno` 分类与错误码、异常安全、资源泄漏、整数溢出与 `-1` 哨兵、`system()` 注入、权限提升 | I/O 实现细节（P1）、哈希吞吐（P4）、CLI 设计（P5）、目录枚举（P2） |
| P4 | O-181…O-240 | `drafts/opt-04-performance-algo.md` | 性能/算法/内存/测试：diff（`Ctext_line::diff`）、replace（`Creplace` 的查找）、insert、`strstr`→`memmem`/BM/KMP、多模式匹配、滚动哈希分块、二进制差分、校验吞吐（分块/SIMD/多线程/`mmap`）、比较的块级/并行化、`copy_file_range`/稀疏文件、预分配、readahead、内存分配策略（`new[]` vs `vector`/`span`/`unique_ptr`）、缓冲复用、大文件分块、`fadvise`、syscall 次数、基准方法、单元/属性/模糊测试、ASan/TSan/Valgrind、CI 双平台 | 完整性与安全语义（P3）、CLI/类结构（P5）、路径（P2） |
| P5 | O-241…O-300 | `drafts/opt-05-architecture-cli.md` | 架构/CLI/API/工程化：五层框架落地问题、`FileAtcion` 值域/`BITn`、动作表与锚点、`FILE_ACTION_COUNT`、`FileAtcionClass` 死字段、双派发、`deal_cmd` 六步与返回值/退出码、`argv` 契约与缺参、`--help/--version`、帮助文本、别名语义（`cp/copy`、`mv/rename`）、`silent`/`-q`/`-v`、机器可读输出（JSON/CSV）、dry-run、进度、类设计（RAII/`Result<T>`/`error_code`/`string_view`/`std::filesystem`）、接口分层（`IFileSystem`/`FileHandle`）、const/override/noexcept、头文件与依赖、C++ 标准升级、构建（Makefile/CMake/警告/消毒器）、打包（man/`--help`/单文件分发）、文档与 Doxygen、命名（`FileAtcion`/`relpace`/`fr`）、i18n、日志/可观测性、可测试性（依赖注入）、跨平台 `#if`、`WINDOWS_OS`/`LINUX_OS` 同时定义风险、全局对象/单例/析构顺序、向后兼容与废弃策略、插件化/注册表、代码生成接入 | 单项算法的具体实现（P4）、逐函数 I/O 细节（P1） |

**分配规则**：每区 60 条，编号连续无空号；每条必须"目标符号 + 行号"具体到函数或具体 CLI 行为，禁止"建议优化性能"这类空话；同一分区内不得出现重复主题（不同函数上的同类问题算不同条目，但方案要有差异）。

## 5. 条目模板（严格按此格式，供脚本解析）

```markdown
### O-001 f_read：流式读取替代整文件常驻
- 目标: `Cfile::f_read` — `src/file/file.cpp:114`
- 层次: I/O 核心 / 内存所有权
- 现状: 144 字以内，必须含代码事实（可引用行号），说明为什么是问题。
- 建议: 144 字以内，一句话可执行结论。
- 方案: 3–10 行；给出接口签名/伪代码/步骤/迁移方式；必要时附 ```cpp 片段（≤15 行）。
- 收益: 可度量（内存 O(1)、syscall 次数、常数级/局部性、可测指标）。
- 风险: 低|中|高 · 优先级 P0|P1|P2
- 参考: [S02] read(2) §EINTR；[S16]
```

格式细则：
- 编号必须 `O-001` 三段式、零填充；标题 ≤ 30 字、中文、不以句号结尾。
- 字段名固定（`目标/层次/现状/建议/方案/收益/风险/参考`），顺序固定，**一个都不能少**。
- 每条目标符号唯一化：同一函数多条时标题必须能区分（如 `f_read：短读处理`、`f_read：缓冲区所有权`）。
- 优先级分布：P0 ≤ 10 条/区，P1 ≤ 22 条/区，其余 P2。
- 参考文献只用 `[Sxx]` 形式；每区至少 20 条引用文献，且至少覆盖 8 个不同 ID。
- 文首写一段 6–10 行导语（本区覆盖什么、P0 清单），文末不写总结。

## 6. 质量红线

1. **不编造**：不虚构 API、不虚构行号、不虚构文献。不确定就写"需实测确认"并降级为 P2。
2. **可落地**：每条"方案"必须能让一个熟悉 C++11 的工程师直接动手；涉及平台差异要写清 Windows/Linux。
3. **不重复**：先扫本区已有条目再写；跨区撞车由主智能体合并，但你要尽量避让。
4. **不注水**：禁止"使用更好的算法""增加注释"这类无信息量条目；必须绑定到具体符号/参数/语义。
5. **口径一致**：返回码语义用 `<0 失败/==0 成功/>0 结果值`；术语用 `argv[1]=动作词`；行号用 `src/file/file.cpp:114` 形式。
6. **中文写作**：技术名词保留英文（`fsync`、`mmap`、`TOCTOU`）；不用 emoji；不用"我们"。
7. 只写你负责的文件；写完在最终回复里给出：条数、P0 清单（编号+标题）、引用到的 Sxx、与相邻区的边界说明、你不确定的事实。

## 7. 已有资产（避免重复造轮子）

- `ai/kb/` 12 篇项目级知识（架构、Object 内核、约定、坑）。
- `ai/skills/iwant-package/SKILL.md`：五层建包规范（含 file 的反面教材）。
- `ai/kb/08-conventions.md`、`ai/kb/10-pitfalls.md`：仓库约定与坑。
- `doc/file/file.txt`：PHP Filesystem 函数清单（可作"对标能力矩阵"素材）。
- `doc/directory/*.txt`：Windows 目录枚举资料。
- `doc/file/coff.pdf`：COFF 格式资料（与本任务弱相关）。

读完本纲后，先 `read` 目标源码，再动笔。
