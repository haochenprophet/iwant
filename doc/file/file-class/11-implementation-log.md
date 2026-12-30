# 11 实现记录：file 包能力地图落地（2026-11-28）

> 目标：**严格沿用现有代码风格与逻辑结构**，把 `10-command-catalog.md` 里最高频的 29 条命令真正实现进 `src/file`，同时修掉阻碍这些命令的既有缺陷。
> 结论：新增 10 个文件 / 1620 行，改造 4 个既有文件（+492 / −76 行），**29 条新命令 + 12 处修复**；用真实 `Cfile::deal_cmd` 编译运行，**0 warning、54/54 断言通过**，Linux-musl 交叉编译 6/6。

## 1. 约束与取舍

| 约束 | 落地方式 |
| --- | --- |
| 严格沿用风格 | Tab 缩进、`this->` 前缀、Allman 花括号、`int Cfile::func()`、`//` 注释、`printf` 输出、`#if WINDOWS_OS`/`#if LINUX_OS`、`n_<pkg>` 命名空间、包内 worker 角色、`.i` 动作表 + HELP 宏、每个 `.cpp` 末尾 `#if <TAG>_TEST` |
| 沿用现有逻辑结构 | 命令对象仍只有 `Cfile`（`deal_cmd` 六步 → `set_action_parameter` 落参 → `do_action` 分派）；参数槽复用既有 `range_start/range_amount/s_output_fname`，新增 `s_data` 与 `recursive` 两个字段；动作值继续用**顺序整数**（与现表一致），不引入新框架 |
| 代码最优化 | 全部 I/O 分块流式（64 KiB），无整文件常驻；`tail` 反向块扫描；查找用 `memchr+memcmp`（二进制安全）；SHA-256 流式 1 MiB；覆盖写走同目录临时文件 + 原子 rename；累加用 64 位 |
| 不破坏旧命令 | 43 个旧动作词全部保留、行为不变（`exist` 仍返回 1 表示存在）；只修缺陷，不改协议 |

## 2. 变更清单

| 文件 | 行数 | 说明 |
| --- | ---: | --- |
| `src/file/fileMeta.h/.cpp` | 30 / 382 | `CfileMeta`：`stat`、`type`、`times`、`chmod`、`truncate`、`touch`、`du` |
| `src/file/fileText.h/.cpp` | 33 / 364 | `CfileText`：`head`、`tail`、`wc`、`od`、`grep`、`cmp`、`find_bytes` |
| `src/file/fileDir.h/.cpp` | 28 / 255 | `CfileDir`：`mkdir -p`、`rmdir`、`walk`、`tree`、`glob`、通配匹配 |
| `src/file/fileHash.h/.cpp` | 23 / 225 | `CfileHash`：流式 SHA-256、`verify` |
| `src/file/filePath.h/.cpp` | 27 / 253 | `CfilePath`：`basename`、`dirname`、`ext`、`join`、`normalize`、`realpath`、`temp` |
| `src/file/file_action.h` | +32 | `FileAtcion` 追加 29 个枚举值 |
| `src/file/file_action.i` | +73 | 29 个 HELP 宏 + 29 行动作表（锚点补 6 字段初始化） |
| `src/file/file.h` | +11 | 引入 5 个 worker 头、`s_data`/`recursive`/`s_offset`/`s_size`/`s_time` 字段、`f_write_atomic` 声明 |
| `src/file/file.cpp` | +442/−76 | 12 处修复 + 参数校验/默认值 + 29 个派发分支 + `f_write_atomic` + 原子 merge |
| `winIwant/file/file/file.vcxproj` | +10 | 新 `.cpp`/`.h` 登记（MSVC 工程显式列文件；Makefile 用通配符无需改） |

工程上仍保持"一包一个命令对象"：`Cfile` 是唯一实现 `deal_cmd` 的类，5 个 worker 只提供能力方法，符合仓库"包内三角色"约定。

## 3. 新增命令（29 条）

| 命令 | 语法（`file <cmd> ...`） | 作用 | 目录编号 | 主要优化条目 |
| --- | --- | --- | --- | --- |
| `write` | `write <FileName> <Text>` | 原子覆盖写 | C-012 | `O-121` `O-034` |
| `append` | `append <FileName> <Text>` | 追加（不存在则创建） | C-014 | `O-012` `O-136` |
| `truncate` | `truncate <FileName> <Size>` | 截断/扩展到指定长度 | C-016 | `O-174` |
| `touch` | `touch <FileName>` | 创建空文件/刷新时间 | C-017 | `O-168` |
| `stat` | `stat <Path>` | 类型、大小、时间、链接数、inode | C-041 | `O-061` `O-080` |
| `type` | `type <Path>` | 类型判定（不跟随链接） | C-042 | `O-061` |
| `times` | `times <Path> [UnixTime]` | 读/写时间戳 | C-045 | `O-103` |
| `chmod` | `chmod <Path> <Mode>` | 权限（Windows 映射只读位） | C-046 | `O-168` |
| `du` | `du <DirName>` | 目录占用汇总 | C-052 | `O-077` |
| `head` | `head <FileName> [Lines]` | 前 N 行（流式） | C-002 | `O-001` `O-188` |
| `tail` | `tail <FileName> [Lines]` | 后 N 行（反向块扫描） | C-003 | `O-001` |
| `wc` | `wc <FileName>` | 行/词/字节 | C-004 | `O-001` |
| `od` | `od <FileName> [Offset] [Length]` | 十六进制 + ASCII 转储 | C-006 | `O-229` |
| `grep` | `grep <FileName> <Pattern>` | 二进制安全内容匹配 | C-074 | `O-030` `O-190` |
| `mkdir` | `mkdir <DirName> [-p]` | 建目录，`-p` 递归 | C-055 | `O-077` |
| `rmdir` | `rmdir <DirName>` | 删空目录 | C-056 | `O-077` |
| `walk` | `walk <DirName>` | 递归路径列表 | C-057 | `O-082` |
| `tree` | `tree <DirName>` | 树形展示 | C-054 | `O-082` |
| `glob` | `glob <DirName> <Pattern>` | `*`/`?` 通配 | C-058 | `O-088` |
| `sha256` | `sha256 <FileName>` | 流式 SHA-256 | C-086 | `O-147` `O-206` |
| `verify` | `verify <FileName> <Hex>` | 摘要比对，失败退出 1 | C-089 | `O-147` |
| `cmp` | `cmp <FileName1> <FileName2>` | 首差字节位置 | C-093 | `O-216` |
| `realpath` | `realpath <Path>` | 绝对路径（解析链接） | C-067 | `O-100` |
| `normalize` | `normalize <Path>` | `.`/`..`/分隔符归一 | C-065 | `O-100` |
| `basename` | `basename <Path>` | 取文件名 | C-061 | — |
| `dirname` | `dirname <Path>` | 取目录部分 | C-062 | — |
| `ext` | `ext <Path>` | 取扩展名 | C-063 | — |
| `join` | `join <DirName> <Name>` | 跨平台拼接 | C-064 | — |
| `temp` | `temp <Path>` | 同目录临时名（含 pid+序号） | C-068 | `O-166` |

未实现的 95 条见 `10-command-catalog.md`（`sort`/`zip`/`lock`/`shred`/`watch` 等），按目录的 P1–P3 继续。

## 4. 修复的 12 处缺陷

| # | 位置 | 修复前 | 修复后 | 对应条目 |
| --- | --- | --- | --- | --- |
| 1 | `Cfile::f_read` | 读不满仍按 `tellg()` 的 `len` 记账，未初始化堆区被当成数据 | 以 `gcount()` 为有效长度，只 `error++` 不改长度 | `O-002` `F-07` |
| 2 | `Cfile::f_size()` | `size > 0` 时返回 `size-1`，比真实小 1 | 有缓冲区即返回 `size`，无则回退 `stat` | `O-018` |
| 3 | `Cfile::cat` | 区间终点写成 `addr+size`，带 `start` 时显示到文件尾 | 终点改为 `addr+start+size`，并拒绝 `start>size` | `O-021` `F-21` |
| 4 | `Cfile::cut` | 忽略 `f_read` 失败；`start>size` 返回 0 假成功；`fwrite` 不校验 | 失败返回 -1；边界统一裁剪；`fwrite` 结果不写即返回错 | `O-025` |
| 5 | `Cfile::swap` | `size==-1` 时后续仍用 -1 计算 → 越界读 1 字节；`size>src.size` 不校验 | 先归一 `size`（默认整源、上限源/目标剩余），三段 `fwrite` 全校验 | `O-041` `F-03` |
| 6 | `Cfile::checksum` | `unsigned int` 累加，>8.4 MB 全 0xFF 溢出为负；返回值兼作结果 | `unsigned long long` 累加，`0x%016llX` 输出，成功返回 0、失败 -1 | `O-141` `F-17` |
| 7 | `Cfile::f_append` | 打开/写入失败仍返回 0 | 检查 `is_open`、`flush`、`good()`，失败关闭并返回 -1 | `O-012` `F-17` |
| 8 | `Cfile::create` | `trunc` 打开失败返回 0；流不关闭 | 检查 `is_open`，成功后 `close`，失败 -1 | `O-124` |
| 9 | `Cfile::merge` | 拼 `cat >` / `copy /B` 交给 `system()`：空格失败、命令注入、先截断输出 | 去掉 shell，1 MiB 分块流式写成目标文件，全路径校验 | `O-171` `O-132` `F-05` |
| 10 | `Cfile::different` | 打印 `this->fname_left/right`（API 调用时为空指针） | 打印入参 `fname_left/fname_right` | `F-04` |
| 11 | `Cfile::is_exist_func` | `*(cp-1)` 在 `cp==addr` 时越界读 | 增加 `cp==addr` 判断 | `F-10` |
| 12 | `Cfile::f_find` | `strstr` 遇 `'\0'` 截断（二进制不安全）；空文件名 UB | 增加空指针校验；改用 `CfileText::find_bytes`（`memchr+memcmp`） | `O-030` `O-190` |

另：新增 `Cfile::f_write_atomic`（同目录临时文件 → `fflush` → `_commit`/`fsync` → `MoveFileExA(MOVEFILE_WRITE_THROUGH)` / `rename`），供 `write` 使用；动作表锚点补全 6 字段初始化，消掉 `-Wmissing-field-initializers`。

### 4.1 第二轮审查：C++ 语义、默认参数与平台边界

第一轮"能跑"不等于"没有 bug"。按 C++ 的默认参数、隐式转换、栈/堆、32 位 `long`、Windows 重解析点逐项复查，**实测确认 4 个、静态确认 13 个**问题，全部给出根因并逐行修复：

| # | 现象（或风险） | 根本原因 | 修复 |
| --- | --- | --- | --- |
| 1 | `merge m.txt m.txt` 把文件清空 | 先 `fopen(out,"wb")` 截断，而 out 同时是输入 | 先写同目录临时文件，成功后再 `rename` 覆盖；同时把 1 MiB 栈缓冲降到 64 KiB |
| 2 | `chmod f abc` 退出 0 且文件变只读 | `strtol` 未检查 `endptr`，`"abc"` 解析成 0 → `chmod(0)` | 校验 `endptr` 与范围 `0..07777`，非法时打印错误并返回 -1 |
| 3 | `touch` 在 Windows 上不刷新 mtime | `CreateFileA`+`CloseHandle` 不修改时间戳 | 打开 `FILE_WRITE_ATTRIBUTES` 后 `SetFileTime(now)` |
| 4 | `walk` 遇到 junction 无限递归（实测栈溢出） | `FILE_ATTRIBUTE_DIRECTORY` 判断把重解析点当目录 | 重解析点只列出不递归（tree 标 `@`），并加深度上限 128；`du` 同样跳过 |
| 5 | 潜在栈溢出 | `char buf[1<<20]` 正好等于 MSVC 默认 1 MB 栈 | 全部改 64 KiB 分块 |
| 6 | >2 GiB 文件 `tail/od` 偏移错 | Windows `long` 是 32 位，`fseek/ftell` 截断 | `_fseeki64/_ftelli64`（Win）、`fseeko/ftello`（POSIX），偏移用 `long long` |
| 7 | 真实工程可能编译失败 | `fileText.h` 用了 `std::vector`、`FILE*` 却没 include；真实 `object.h` 不含 `<vector>`，验证桩恰好含了，掩盖问题 | 头文件补 `<vector>/<stdio.h>`，`.cpp` 补 `<stdlib.h>` |
| 8 | `truncate f -1` 可能收到 `SIZE_MAX` | `size_t` 默认参数 `-1` 与用户负值混用 | 显式写 `(size_t)-1`；CLI 层拒绝负数（实测已拒绝） |
| 9 | 大文件 `truncate/od` 参数被截断 | 解析结果存 `long`（Win 32 位） | 新增 `size_t s_offset/s_size`、`long long s_time` 承载 64 位参数 |
| 10 | `list/walk/tree/du/glob` 无参直接报帮助 | 沿用 `argc<3` 硬门槛，未按系统默认补参 | 默认 `"."`、`glob` 默认 `"*"`；`deal_cmd` 最小参数 3→2，其余动作仍强制给参 |
| 11 | `head f 0` 打印 10 行 | 默认值与用户显式 0 混为一谈 | 只有"未提供"才用默认 10；显式 0 输出 0 行 |
| 12 | 原子写不够"原子" | `fflush` 后直接 rename，掉电可能 0 字节 | 增加 `_commit/fsync` 与 `fclose` 返回值检查；临时名 `snprintf` 截断检查 |
| 13 | `verify f <短hex>` 打印异常 | 未校验期望串长度，比较可能越过 NUL | 长度必须 64，否则直接报 FAIL 并给出实际长度 |
| 14 | 超长路径下 `walk/glob/du` 结果错 | `snprintf` 截断返回值被忽略 | 检查返回值，超长条目跳过而不是使用截断路径 |
| 15 | `printf("%s", NULL)` 未定义 | `find`/`find_relpace` 的 term 可能为空指针 | 打印前改 `term?term:""` |
| 16 | 追加到新文件依赖实现细节 | `in\|out\|app` 对"文件不存在"的行为在标准里不保证 | 改为 `out\|app`，创建/追加语义明确 |
| 17 | `rmdir` 的 `recursive` 分支是死代码且会删父目录 | 未被调用、语义危险 | 删除该参数与分支，CLI 只做"删空目录" |

> 验证方式：先写探针脚本复现（merge 清空、chmod 改只读、touch 不生效、junction 递归），修复后同样探针复测；再把 12 条场景固化进 `smoke.ps1`，总数从 42 增至 **54**。

### 4.2 CLI 出口码适配（cmd/batch 可检测）

批量测试暴露了一个进程边界问题：失败路径的 `main_return_value` 是 `-1`，而 cmd 的 `if errorlevel` 按**有符号**比较，`-1` 检测不到（`errorlevel` 显示 -1，`if errorlevel 1` 为假）。修复：`file.cpp` 的 `FILE_TEST` 入口与验证壳 `main` 统一把负值映射为 `1`：

```cpp
ret = f.main_return_value;
if (ret < 0) ret = 1;//process exit code must be 0..255 for cmd/bash
return ret;
```

这是**进程边界**的适配，不动 `deal_cmd` 返回值（避免影响 `Object::dispatch_cmd` 的 `ret` 判断），也不动旧命令把结果值当退出码的既有语义。
配套产物：`doc/file/file-class/demo/`（`file.exe` + `test_file.bat`），自测 **39/39 通过**，覆盖 29 条新命令与 12 处修复。

### 4.3 第三轮安全审计（按“漏洞”标准复查）

前两轮解决“能不能跑/算得对不对”，这一轮按**可被利用的缺陷**复查：临时文件、整数溢出、未检查的写、空指针读、无界内存。实测确认 6 个、代码审查确认 5 个，全部修复：

| # | 漏洞/缺陷 | 根本原因 | 修复 |
| --- | --- | --- | --- |
| 1 | `compare m1 m2`（两个都不存在）输出 `==`、退出 0 | `f_read` 失败后 `addr=null, size=0`，两边 0 字节被判相等；`f_size` 的错误也没检查 | `compare` 检查 `f_size==(size_t)-1` 与 `addr==nullptr`；缺失文件返回 -1 |
| 2 | `different` 同样把缺失文件判相等（真实构建还有空指针 `split_line` 崩溃风险） | 同上，`Cfile left(fname)` 构造失败未检查 | 构造后检查 `addr`，失败打印并返回 -1 |
| 3 | `cut a.txt 9223372036854775800 100 out` **写出 5 字节并退出 5（假成功）** | 参数存进 `long`（Windows 32 位）被截断成负数，`start<0` 又被钳成 0 | `cut/cat/swap` 的 `start/size` 全程 `size_t`（新增 `s_offset/s_size`），用 `strtoll` 解析后校验范围 |
| 4 | `swap` 大 `start` 被截断成 -1，输出错误但退出 0 | 同上，`size_t` 与 `long` 互转 | 签名改 `size_t`，越界打印错误并返回 -1 |
| 5 | 原子写/`merge` 的临时名可预测（`<target>.tmp.<pid>`），`fopen("wb")` 会跟随预置链接 | 临时文件没有独占创建 | `file_temp_open()`：POSIX `open(O_CREAT\|O_EXCL,0600)`、Windows `CreateFileA(CREATE_NEW)`，冲突重试 1000 次 |
| 6 | `cut` 忽略 `fwrite` 返回值 → 磁盘满/短写仍报成功 | 只 `fwrite` 不校验 | 校验 `usize != fwrite(...)`，失败打印并返回 -1 |
| 7 | `f_read` 在 `tellg()` 失败时把 -1 当 `size_t`，可能触发巨大分配 | `size_t len=is.tellg()` | 先用 `std::streamoff` 判 `<0` |
| 8 | `f_write`/`f_write_atomic` 允许 `addr=null,size>0` | 缺前置条件 | 参数校验，直接返回 -1 |
| 9 | `times` 巨大时间导致 FILETIME 计算溢出；`truncate` 可传 >2^63-1；`chmod` worker 不校验范围 | 缺范围校验（CLI 有、worker 没有） | CLI 限制 `time ∈ [0,253402300799]`、`truncate ≤ 2^63-1`；worker 再校验一次（纵深防御） |
| 10 | `normalize` 超过 255 段会**静默丢段**；拼接无显式边界检查 | `if(npart<255)` 静默丢弃；`out` 写入未判剩余空间 | 超限报 `too many path components`；每次拼接前检查 `used+tlen+2 < sizeof(out)` |
| 11 | `grep` 对无换行大文件按整行缓冲，内存随文件增长 | `line` 无上限 | 单行显示上限 1 MiB，超出置 `line_cut` 并打印 `...` |

> 验证：修复前用探针逐条复现（见 `ai/file-class/notes/` 的运行记录），修复后复测：缺失文件 `compare/different` 返回 1；`cut/swap/cat` 巨大偏移返回 1 且不写文件；`times` 超范围报错；`normalize` 300 段报错；`grep` 3 MB 无换行文件只占 1 MiB 行缓冲。
> 回归：`smoke.ps1` 从 54 增至 **60/60**、`test_file.bat` **39/39**、Linux-musl 交叉编译 **6/6**。

## 5. 性能与安全设计要点

1. **无整文件常驻**：`head/tail/wc/od/grep/cmp/sha256` 全部 64 KiB–1 MiB 分块；`tail` 从文件尾反向按块找换行，复杂度 O(尾部字节)，不是 O(文件)。
2. **二进制安全**：`grep` 与 `f_find` 用 `memchr` 定位首字节 + `memcmp` 比较，不再依赖 `'\0'`。
3. **两遍 grep**：第一遍流式收集命中偏移（上限 10 万），第二遍单次顺序扫描把偏移映射到行号并打印整行，内存 O(1) 行缓冲。
4. **原子写**：`write` 不直接 `fopen("wb")`，避免"截断后崩溃留半截"；临时名含 pid，失败清理。
5. **64 位尺寸与累加**：`truncate/du/checksum/sha256` 全程 `unsigned long long`/`size_t`，不再用 `int` 承接字节数。
6. **路径安全**：`walk/tree/glob` 显式跳过 `.`/`..`；`mkdir -p` 逐级创建并容忍已存在；`normalize` 处理盘符、UNC 前导、`.`/`..` 栈。

## 6. 验证证据

```text
# 编译（真实 src/file + 最小桩，Zig 自带 clang/libc++）
powershell -File ai/file-class/validation/build.ps1
  → [build] ok ; -Wall -Wextra 0 warning

# 端到端（真实 Cfile::deal_cmd）
powershell -File ai/file-class/validation/smoke.ps1
  → pass=54 fail=0

# 第二轮探针（修复前后各跑一次）
merge m.txt m.txt        → 修复前内容被清空；修复后保持 KEEP
chmod c.txt abc         → 修复前退出 0 且变只读；修复后报错、属性不变
times t.txt 1000000000 + touch → 修复前 mtime 停在 2001；修复后刷新为当前
walk cycle（junction）   → 修复前无限递归栈溢出；修复后 2 行结束、不跟入

# POSIX 分支静态编译（x86_64-linux-musl，仅编译不运行）
python -m ziglang c++ -target x86_64-linux-musl -std=c++11 -c -DLINUX_OS=1 ...
  → fileMeta/fileText/fileDir/fileHash/filePath/file 6/6 通过

# 动作表一致性（枚举/表/参数/派发）
python ai/file-class/tools/file_action_check.py
  → enum values: 73 (none + 72) ; table rows: 72 ; impl references: 72 ; errors=0
```

`smoke.ps1` 的关键断言：`cat` 区间修复（`abcdef` 取 2,3 → `cde`）、`swap` 负 size（`0123456789`+`AB`@3 → `012AB56789`）、`merge` 文件名含空格与 `&` 仍正确、`merge` 输出=输入不丢数据、`checksum abc` → `0x0000000000000126`、`sha256("abc")` 标准向量、`grep` 命中行号、`mkdir -p` 嵌套、`walk/tree/glob`、`glob` 默认 `*`、`list/du` 默认 `.`、`normalize` 盘符、`realpath` 与 `Join-Path` 一致、`chmod` 非法模式被拒、`truncate -1`/`od -5` 被拒、`verify` 短摘要被拒、`head/tail 0` 输出为空、`times 0` 可设 epoch。

验证壳的边界（必须知道）：`list/find/fr/replace/insert/crc/md5/different` 的依赖被桩替换，只验证派发不验证旧行为；只在 Windows 上跑过；未链接真实 `object.cpp`。详见 `ai/file-class/validation/README.md`。

## 7. 风格符合性自检

| 项 | 结论 |
| --- | --- |
| 缩进/花括号 | Tab；函数与代码块 Allman；单行 `if(...) return` 保留 |
| 成员访问 | 全量 `this->`；类名 `C` + 名词；worker 名 `CfileMeta` 等 |
| 文件布局 | `#ifndef X_H` 守卫 → 必要 include → `namespace n_x` → 类 → `using namespace` → `#endif` |
| 平台宏 | `#if WINDOWS_OS` / `#if LINUX_OS`，无 `#ifdef`；Windows 用 ANSI Win32（与 `Cfile` 的 `fstream/char*` 路径一致） |
| 动作层 | 枚举顺序值、`.i` 单表、HELP 宏、锚点、`FILE_ACTION_COUNT` 不变 |
| 自测入口 | 每个新 `.cpp` 末尾 `//#define X_TEST 0//1` + `#if X_TEST int main()` |
| 输出/错误 | `printf("Error:can not ...")` 句式沿用；成功静默、失败返回 -1 |

## 8. 与 300 条优化、124 条命令目录的关系

- 本次落地覆盖 `10-command-catalog.md` 的 **29/124** 条命令；P0 的 24 条里**能力已具备 21 条**（7 条新实现：`write`/`append`/`stat`/`mkdir`/`walk`/`grep`/`sha256`，14 条由既有命令承担），剩 3 条属破坏性语义调整（`add`→`append`、`grep-replace` 默认 dry-run、`create` 默认不清空），本次**未改旧语义**。
- 修复对应 300 条中的 **13 条 P0**：`O-002` `O-012` `O-018` `O-021` `O-025` `O-030` `O-041` `O-121`（新增原子写）`O-141` `O-147` `O-171` `O-190` `O-216`。
- 未改 `deal_cmd` 的返回语义（仍返回 0，退出码由 `main_return_value` 决定），避免影响 `Object::dispatch_cmd` 的 `ret` 判断；CLI 退出码链路保持现状。

## 9. 局限与下一步

1. **未在本机跑真实工程构建**：缺 Windows SDK 与 Linux 工具链；验证壳已证明 `src/file` 在 C++11 下可编译，但产品构建（MSVC `vcxproj` / g++ `Makefile`）仍需在具备环境的机器上跑一次。
2. `#if LINUX_OS` 分支已用 `x86_64-linux-musl` 交叉**编译** 6/6 通过（`stat/chmod/truncate/utime/opendir/realpath` 等类型与头文件都过编译），但**未在 Linux 上运行**测试；建议在 Linux 上跑一次等价 smoke。
3. 仍保留的既有问题：`FILE_ACTION_COUNT` 含锚点（循环在锚点处 break，实际无害）；43 个旧动作值仍是顺序整数而非 `BITn`；`object/` 的全局注册未涉及。
4. 下一步建议：按 `10-command-catalog.md` 的 P1 继续（`sha1/sha512`、`split/unsplit`、`sort/uniq`、`tree` 增强、`newer/bigger`、`lock`），并把现有 42 条断言扩成"每命令 6 场景"的矩阵。

## 10. 2026-12-01 动作表书写规范与 C/C++ 缺陷修复

起因：`code_action.i` 把 17 条 `CODE_*_HELP` 的 `#define` 写进了 `Action code_action[] = {...}` 初始化器内部（宏夹在第 3 行与第 17 行动作之间）。预处理先于语法分析，`#define` 因此**能编过**，但一张表被劈成两段；更关键的是帮助串只对 include 该 `.i` 的唯一 TU 可见，别的 `.cpp` 想复用只能再抄一份。定稿规则：**帮助串属于 `<pkg>_action.h`，`.i` 只留 `#include` + 表**。

| 类别 | 内容 | 证据 |
| --- | --- | --- |
| 规范 | 新增 `ai/file-class/tools/action_table_style.py`：AT-01 单表 / AT-02 表内禁预处理 / AT-03 全零锚点最后一行 / AT-04 `COUNT` 宏同名 / AT-05 TAB 缩进 / AT-06 6 字段 / AT-07 无行尾空白 / AT-12 CLI word 不重复 / AT-14 **`.i` 内禁止 `_HELP` 宏**；`--fix-align` 按 6 列对齐重排 | `python ai/file-class/tools/action_table_style.py` → `tables=9 errors=0 warnings=0` |
| 架构 | 7 个包共 138 条帮助宏从 `.i` 移入 `_action.h`（放在 `using namespace` 前）：code 17+3、file 72、cmos 20、my_sql 13、keywords 4、build 2、relation 7。`.i` 现在只有 `#include "<pkg>_action.h"` + 表 + `COUNT` | `file_action.h:108-205`、`code_action.h:52-72`、`file_action.i:8`、`code_action.i:10` |
| 生成器 | `CcodeActionGen::gen_compat` 不再自己 `#define CODE_*_HELP`（会和头文件重复定义、且帮助串会两处漂移），改为 `#include "code_action.h"` 后直接引用；新增 `code_upper_word()` 复用大小写转换 | `code_actiongen.cpp:16-22,261-292`；`build_gen.ps1` → ok |
| 格式 | 9 张 `Action` 表（code/file/build/keywords/relation/main/cmos/my_sql/stock_db）统一为"6 列对齐 + 锚点注释 + `COUNT` 宏"；`(char*)` 统一为 `(char *)`（100 处） | `git diff -w -- src/file/file_action.i` 只含宏搬移 |
| 语义修复 | `cmos_action.i`：`rw/RW` 两行曾复用 `write/w`、`and/a/A` 三行曾复用 `dump/d/D`，`get_action` 取首个匹配 → 5 个动作词永远不可达；改为 `"rw" "RW" "and" "a" "A"` | AT-12 可复现该类缺陷 |
| 语义修复 | `my_sql_action.i`：`update_uuid` 的帮助串误用 `ADD_UUID_HELP`，改为已定义的 `UPDATE_UUID_HELP` | `my_sql_action.h` 中两条宏并存 |
| 语义修复 | `stock_db_action.i`：37 行动作表缺 help 字段且未缩进，补 `(char *)nullptr` 并 TAB 缩进 | `stock_db_action.i:132-170` |
| C++ 修复 | `code.cpp`：删除 17 行 `strcmp` 派发阶梯与重复的 `code_is_intel_word` 名单，动作名→位值只由 `code_action.i` 决定；仅保留 `opt-flow`/`tree-flow` 两个"只有帮助、没有动作"的词 | `code.cpp:249,706-708`；594/594 断言不变 |
| 安全修复 | `code.cpp`：8 处 `sprintf(this->code_buf, ...)` 改为 `snprintf(this->code_buf, CODE_BUF_LEN, ...)`，包名来自 argv，4 KiB 缓冲原先可被撑爆 | `code.cpp:136-214`；`CODE_BUF_LEN` = `code.h:47` |
| 风格修复 | `code.cpp`：10 处 `if (...) {` 改 Allman；未知动作词改为打印 `Error:unknown action:<word>` + 动作表后返回 -1（原先静默 -1） | `code.cpp:792-813` |
| 门禁修复 | `ai/file-class/validation/stub/object/object.h` 缺 `Object::copy/different` 与 `REGISTER_OBJECT_CLASS`，导致 file 验证壳编不过；补齐声明与空宏（桩不链接 `object.cpp`，故不启用类工厂） | `build.ps1` → `[build] ok`，0 warning |
| 清理 | 删除 `src/code/code_vcs.{cpp,h}~RF*.TMP` 三个编辑器残留 | `git status` 不再出现 |

回归证据（全部本轮重跑）：

```text
python ai/file-class/tools/action_table_style.py   → tables=9 errors=0 warnings=0
python ai/file-class/tools/file_action_check.py    → enum 73 / rows 72 / errors=0
powershell -File ai/file-class/validation/build.ps1      → ok, -Wall -Wextra 0 warning
powershell -File ai/file-class/validation/smoke.ps1      → pass=60 fail=0
powershell -File ai/file-class/validation/security.ps1   → pass=12 fail=0
cmd /c "doc\file\file-class\demo\test_file.bat nopause"  → PASS=39 FAIL=0
powershell -File ai/code-package/validation/build.ps1    → ok
powershell -File ai/code-package/validation/smoke.ps1    → pass=594 fail=0
powershell -File ai/code-package/validation/build_gen.ps1→ ok（生成表变体，宏来自 code_action.h）
python -m ziglang c++ -target x86_64-linux-musl ... src/file/file.cpp → 编译通过
ai/object-factory/build_miniworld.ps1 → checks=227 fail=0
ai/object-factory/build_keywords.ps1  → checks=139 fail=0
cmos_action.i + my_sql_action.i 单独 TU 编译 → ok
```

保留未改（有意）：`Atcion`/`EatcionRelation` 的历史拼写（跨 9 个包、改名属独立重构）；`Action xxx_action[]` 仍未加 `static`（当前单 TU include，已写入 CS-08 处置项）；`object.cpp` 的 `system()` 属内核遗留，未在本轮触碰。

## 11. 2026-12-30 File Tree 子系统（`CfileTree` + `tree` 选项 + `ftree`）

目标：把 `file tree` 从递归打印升级为基于 `src/tree` 的目录树系统，支持任意目录的属性采集、遍历、查询、LCA、快照哈希、校验与受控变更；保持旧 `file tree [dir]` 输出兼容。

| 项 | 内容 |
| --- | --- |
| 新文件 | `src/file/fileTree.h`（299 行）/ `fileTree.cpp`（4,081 行）；`namespace n_fileTree`；class `CfileTree : public Object`（worker，无 `deal_cmd`） |
| 复用 tree 包 | `Ctree`（所有权/深拷贝）、`tree_node`（父子/标签）、`tree_payload` owned custom metadata（`filetree.meta.v1`）、`Ctree_algo`（遍历/高度/LCA/距离/环检测）、`Ctree_generic`（快照 content_hash/equal + traits） |
| 新动作 | `ftree`（`file_action.h/.i` 追加；73 动作 / 74 枚举 / 73 表行；`FILE_FTREE_HELP`）；`tree` 改为调用 `CfileTree::run_tree_cli`，旧无选项输出兼容、选项扩展；`file.cpp` 新增 `#include "fileTree.h"` 与两个派发分支 |
| 数据模型 | `FileTreeKind` 9 类；`FileTreeMeta` 完整属性（类型/权限/大小/blocks/时间秒+纳秒/dev/ino/nlink/uid/gid/Windows 属性/链接目标/标志）；`FileTreeStats`；`FileTreeError`（path/operation/code/text）；`FileTreeQuery`/`FileTreeChange` |
| 构建 | 迭代 DFS（显式目录帧栈），`lstat`/`readlink`/`stat`（follow）；默认不跟随链接，`--follow` 用 `(dev,ino)`/`(volume,file-id)` 防环并标 `cycle`；`max_depth` 默认不限/硬上限 4096；`max_entries` 默认 1,000,000/硬上限 2,000,000；排序 name/size/mtime/none；隐藏过滤；错误记录不中断 |
| 查询/管理 | `find`（pattern `*`/`?` + kind/min/max size/depth + ignore-case）、`lca_paths/距离`、`snapshot_hash/same_snapshot`、`diff`、`check(live)`；`make_directory/touch_file/remove_path/rename_path/chmod_path/set_times_path`（根内、拒绝 `..`/绝对路径/根/符号链接中间件；递归删除不跟随链接；操作后重建树） |
| CLI | `file tree [dir] [--depth/--limit/--follow/--no-hidden/--attrs/--json/--sort]`；`file ftree <tree|stat|find|lca|hash|check|mkdir|touch|remove|rename|chmod|times> <dir> ...`；数据 stdout、诊断 stderr（`silent` 抑制）；`ftree check` 失败退出 1 |
| 验证壳 | `ai/file-class/validation/stub/object/object.h` 合并 tree 包所需完整 `Udata/UdataType/u_data` 与 Object 方法；`stub_impl.cpp` 补 `my_size/func/get/execute/display/allot/delete_allot/s_ws/ws_s/wc_s/addMe/where/copy/different`；`build.ps1` 纳入 `fileTree.cpp` + `src/tree/*.cpp`，并新增 `file_tree_test.exe`；`tree_main.cpp` 提供 `--api-selftest` 与 `deal_cmd` |
| 新门禁 | `ai/file-class/validation/file_tree_check.py`：构建 + API 自测 + CLI/差分 + 特殊名称/深链/不可读/符号链接/操作；支持 `--asan`、`--debug`、`--quick`、`--skip-build --exe` |
| 验证结果 | Linux：`TREE_FILE_API pass=179 fail=0`；`TREE_FILE_CHECK pass=166 fail=0`（normal / ASan/UBSan / `_GLIBCXX_DEBUG` 全绿）；`file_action_check` 74/73/73 errors=0；`action_table_style` tables=15 errors=0；`command_catalog` errors=0；`vs_project_sync` ok；`codebase_survey` ok；`tree_matrix` ok；`objective_check` 704/0 |
| 工程同步 | `vs_project_sync.py` 为 main 工程新增 `fileTree.*`（7645 项/7488 src）；file 工程手工补入 `src/tree` 61 文件（783 项/19 src_file）；`codebase-map.json` 更新（7393 文件/262,410 行/2846 class/456 actions/252 docs）；`tree_matrix.json`/`tree_matrix.py`/`doc/tree/05`/`06`/`doc/winIwant`/`ai/kb/45`/`README`/`AGENTS` 同步 |
| 已知限制 | Windows 未实跑（仅代码层与 build 配置）；TOCTOU 窗口；非 UTF-8 名称 JSON 转义；内存与排序前置收集；详见 `15-file-tree.md` §6 |

回归命令（Linux 可复跑）：

```text
python3 ai/file-class/validation/file_tree_check.py            -> TREE_FILE_API pass=179 fail=0; TREE_FILE_CHECK pass=166 fail=0
python3 ai/file-class/validation/file_tree_check.py --asan     -> pass=179 / 166
python3 ai/file-class/validation/file_tree_check.py --debug    -> pass=179 / 166
python3 ai/file-class/tools/file_action_check.py               -> enum 74 / rows 73 / errors=0
python3 ai/file-class/tools/action_table_style.py              -> tables=15 errors=0 warnings=0
python3 ai/file-class/tools/command_catalog.py check           -> errors=0
python3 ai/tools/vs_project_sync.py --check                    -> ok (7645/7488; file 783/19)
python3 ai/tools/codebase_survey.py --check                    -> ok (7393 files, 456 actions)
python3 ai/tree-class/tools/tree_matrix.py --check             -> ok
python3 ai/tree-class/tools/objective_check.py                 -> 704/0
```

### 11.1 R2（2026-12-30）：根/快照语义与 POSIX 操作安全

| 项 | 内容 |
| --- | --- |
| 根语义 | 根节点内部 label 归一 `.`（`name_of(root)` 返回 basename）；根隐藏位清零；快照 traits 跳过根 label，比较非根 name + 元数据；`--follow` 根链接无法跟随直接返回 -1 |
| 快照一致性 | `snapshot_hash` 改用 `Ctree_generic::content_hash(..., tree_match_values)` + 自定义 traits（含非根 name 与元数据），`dir`/`dir/`/`dir/.`/`.` 哈希一致；`same_snapshot`/`diff` 同规则；`diff`/`check(live)` 覆盖 chmod、增删条目漂移 |
| 选项解析 | `--` 终止符；参数值严格十进制/八进制校验（拒绝空白/符号/溢出）；未知选项与不适用选项均报错 |
| POSIX 操作加固 | `make_directory/touch_file/remove_path/rename_path/chmod_path/set_times_path` 改为 `open(root)+openat(O_NOFOLLOW|O_DIRECTORY)` 逐段解析 + `mkdirat/fstatat/fchmod/utimensat/unlinkat/renameat2(RENAME_NOREPLACE)`；递归删除以 fd 遍历且不跟随链接；`touch` 对 owner 只读文件可更新时间，`chmod 0000` 走 `fchmodat` 回退；`EMFILE` 显式报错 |
| 新增测试 | API 179→**264**：限额边界 1/2/5/17/18、漂移/diff/check(live)、根链接/悬空根、符号链接目录、非空目录不递归删除、只读文件/目录、根拒绝；CLI 166→**190**：哈希路径无关、`--`、限额 JSON、mtime 排序、链接根、绝对路径 LCA、帮助、只读文件/目录、>4GiB 稀疏文件、250 层递归删除 |
| 结果 | Linux normal/ASan/UBSan/`_GLIBCXX_DEBUG`：API 264/0，CLI 190/0；`fileTree.cpp` 4,440 行，`src/file` 8,396 行；`codebase-map` 262,769 行；tree_matrix/objective 绿 |

### 11.2 R3（2026-12-30）：Windows 分支与边界审计

- `check()` 新增节点 `value`/size 一致性与根 label `.` 归一校验；Windows `inspect_windows` 先读原始属性以正确标记 reparse/symlink/followed，并动态扩展 `GetFinalPathNameByHandleA` 缓冲（最长到 32 KiB）。
- 新增 `ai/file-class/validation/file_win_syntax_check.py`：最小 Win32 stub + `WINDOWS_OS=1` 编译 `src/file/file.cpp`、`src/file/fileTree.cpp`，`FILE_WIN_SYNTAX pass=2 fail=0`；仅语法/类型检查，不代替真实 MSVC 运行。
- 新增边界测试：`glob_match` 空串/`?`/`*`/忽略大小写；`node_at` 空/`./`/重复分隔/尾斜杠/`..`/绝对路径归一；`find` include_root/空 pattern/类型/大小；截断树复制；跨目录 rename、目录 chmod/times、锁目录递归删除失败后树一致、递归删除符号链接目录不伤目标；CLI 选项前置/`--json` 默认根/`silent`/类型别名/空 pattern/lca 自反与根距离/选项与参数拒绝/只读目录失败。
- 结果：API **312/0**、CLI **217/0**；`fileTree.cpp` 4,467 行；`src/file` 8,423 行；`codebase-map` 262,796 行；tree matrix/objective 绿；`portability64` errors=0（唯一 warning 在非 file 的 `src/uri`）。

### 11.3 R4（2026-12-30）：性能与规模优化

- 发现：`CfileTree::check()` 对每个节点调用 `Ctree::contains()`（每次 O(n) 遍历）并扫描父节点的全部子节点 → O(n²)；`refresh_stats()` 对每个节点 `depth_of()`；`find()` 无条件计算深度。2k 文件树 `check` 需 781.5ms。
- 修复：`check()` 改用 `owned_nodes` 查找；移除逐节点父→子扫描（改由子→父指针、前序遍历、owned 计数共同保证）；`refresh_stats`/`check` 最大深度用 `tree_.height()-1`；`find` 仅在 `max_depth>0` 时取深度；`lca_nodes`/`distance_nodes` 归属检查用 `owned_nodes`。
- 基准（`file_tree_bench.py`，-O2，同 fixture）：2k 文件 API check **781.5→3.5ms**、CLI check **807.7→24.2ms**、120 层深链 check **2.1→0.2ms**；20k 文件 API build 667.4ms / hash 15.5ms / find 6.7ms / check 50.4ms / json 254.4ms，CLI 约 0.7–1.0s；500 层深链 build 61.8ms / check 1.0ms / json 79.7ms。
- 回归：`file_tree_check.py` 全量通过（API 312 / CLI 217，R4 复跑）；`fileTree.cpp` 4,469 行；`src/file` 8,425 行；`codebase-map` 262,798 行。

### 11.4 R5（2026-12-30）：模型差分 fuzz 与损坏树/资源边界

- 新增 `ai/file-class/validation/file_tree_fuzz.py`：随机建树 + 随机管理操作（含符号链接越权尝试）→ 逐步核对 CLI/文件系统/`ftree check --live`/`tree --json` vs Python lstat；随机 CLI 参数 80 组，不崩不挂；默认 170/0、quick 76/0；ASan/debug quick 各 76/0。
- 新增损坏树 API 测试：根 label 篡改、节点 value/size 不一致、parent 指向错误、parent 缺失、额外 root、未拥有 rogue 子节点、重复 child 边、不可达 owned 节点；`check()` 全部检出。
- 根目录 `opendir` 失败（不可读 root）按 root 失败：`build` 返回 -1、`tree`/`ftree` 退出非 0（旧行为是 root 节点+error 但返回 0 的“假成功”）；子目录不可读仍保留节点/错误不中断。
- 资源边界：宽目录 300 文件 `--limit 50` 精确 50 节点；`--depth 10` 精确 11 节点、不标 truncated；80 层树在 `RLIMIT_NOFILE=48` 下递归删除返回明确 EMFILE 错误且不崩溃、不越权；清理恢复。
- 结果：API **333/0**、CLI **225/0**、fuzz 170/0；`fileTree.cpp` 4,479 行；`src/file` 8,435 行；`codebase-map` 262,808 行；tree matrix/objective 绿。

### 11.5 R6（2026-12-31）：构建依赖与旧命令回归

- `src/file` 新增对 `src/tree` 的链接依赖后，为 51 个含 `../file/*.cpp` 的 Makefile 追加 `../tree/*.cpp`（`src/tree/Makefile` 自带 `*.cpp`，不重复）；`winIwant/file/file/file.vcxproj` 已由 R1 补入 61 个 `src/tree` 文件（783 项 / 19 src_file），主工程 7645/7488；`build.ps1` 源列表已包含 `fileTree.cpp` + `src/tree/*.cpp`。
- 新增 `ai/file-class/validation/file_legacy_check.py`：把 Windows `smoke.ps1`（60 项）与 `security.ps1`（12 项）的断言移植到 POSIX 真实 `Cfile::deal_cmd`，覆盖读写/元数据/哈希/比较/目录/路径/交换/合并/校验和/原子写/边界拒绝；结果 **63/0**。
- `cppcheck --enable=warning,performance,portability` 对 `src/file/fileTree.cpp` 0 findings；此前 10 条 `Frame` 字段误报来自与 `tree_map.h` 内部 `Frame` 同名，局部结构改名 `BuildFrame` 消除。`fileTree.cpp` 4,479 行。
- 回归：file_tree_check 333/225；fuzz quick 76/0；win syntax 2/0；legacy 63/0；portability64 errors=0（唯一 warning 在非 file 的 `src/uri`）；tree_matrix/objective 绿。

### 11.6 R7（2026-12-31）：动作表/命令目录/工具链同步

- 缺陷：`kb_check.py actions` 与 `gen_cli_tables.py` 只在 `file_action.i` 中找 `FILE_*_HELP`，而 AT-14 规定 HELP 宏在 `file_action.h` → 导出的 73 条 `help` 全为 null、notes CLI 表参数列为空。
- 修复：`export_actions` 与 `gen_cli_tables` 从 `file_action.h` 读取 HELP（无 `.h` 时回退 `.i`）；`actions.json` 补 73 条（43 旧 + 30 新，含 `tree`/`ftree`），`source` 统一 POSIX 路径；HELP 行号指向 `.i` 实际行。
- 数据：`kb_check.py actions` → 73/73 help；`gen_cli_tables.py` → notes 73 行（legacy=43）；`command_catalog.py all` → 124 commands，C-054 `tree` 同步为 `--limit/--follow/--no-hidden/--attrs/--sort`；导出 JSON/CSV/help 保持 CRLF。`doc/file/file-class/tools/` 副本同步修复。
- 文档：README 动作数 73 / 表行 74 / 枚举 74、actions.json 73；KB21/KB18/KB/ai README 的 5,591→5,989、4,081/4,440→4,479 等当前计数对齐；`ai/file-class/README` 同步。
- 门禁：kb_check errors=0；command_catalog errors=0；file_action_check 74/73/73 errors=0；action_table_style tables=15 errors=0；tree_matrix/objective 绿。

### 11.7 R8（2026-12-31）：全仓库门禁回归

- file 门禁：`file_tree_check` 333/225（normal 构建）、`file_tree_fuzz` 170/0、`file_legacy_check` 63/0、`file_win_syntax_check` 2/0、`file_tree_bench --quick`（2k：build 21.3ms/check 4.6ms/json 26.4ms；深链 120：check 0.2ms）、严格编译 0 警告、`cppcheck` 0 findings。
- 仓库静态：`codebase-map=ok`（7393/262,805/2846/456/252）、`vs_project_sync=ok`（7645/7488；file 783/19）、`portability64=pass`（errors=0，warning 1 在 uri）、`keyword_matrix=pass`（22 语言、662 类、missing=0）、`file_action_check` 74/73/73、`action_table_style` 15/0、`command_catalog=ok`、`kb_check=ok`、`tree_matrix=ok`、`objective_check=ok`（704/20）。
- tree 包全量回归（src/tree 未改动）：smoke 68077/0、actions 33/35、cli 393/0、hardening ok、demo 88/189、payload 710/0、generic 925/0、example 28/0、robustness 692/0、fuzz normal 28260/0 + ASan 7644/0、payload_fuzz 95520/0、bench 219/0（n=50k，2247ms）。
- 补丁：根节点 `root_info.error` 一律按 root 失败（不再只对 `--follow` 悬空 root 生效），避免 root readlink/follow-stat 失败却返回 0 的“半成功”；`fileTree.cpp` 4,476 行、`src/file` 8,432 行。R9 以该最终源复跑 file normal/ASan/debug。

### 11.8 R9（2026-12-31）：最终验证与审计报告

- 最终源复跑（含 R8 根错误统一 root 失败补丁）：`file_tree_check` normal/ASan/UBSan/`_GLIBCXX_DEBUG` 三模式全部 API **333/0**、CLI **225/0**；`file_tree_fuzz` 默认 **170/0**，`--quick --asan` 76/0，`--quick --debug` 76/0；`file_legacy_check` 63/0；`file_win_syntax_check` 2/0；严格编译 0 警告；cppcheck 0；全量 20k/200 目录/500 层基准通过：API build 852.4ms / check 53.6ms / json 315.1ms，CLI 0.63–1.22s，深链 500 build 64.8ms / check 0.9ms（R4 同机 667.4/50.4/254.4ms；差异来自负载；见 `16-file-tree-audit.md` §7）。
- 新增 `doc/file/file-class/16-file-tree-audit.md`：交付/架构、十轮记录、缺陷台账 D1–D14、安全与边界模型、验证矩阵、性能、兼容性、复现、残留限制、结论；README 文档地图更新；codebase-map 文档计数 253、tree_matrix `codebase_docs=253` 同步。
- 文档/数据门禁：`kb_check`、`command_catalog`、`file_action_check`、`action_table_style`、`codebase_survey --check`、`tree_matrix --check`、`objective_check`、`vs_project_sync --check`、`portability64 --check`、`hygiene` 全绿。

### 11.9 R10（2026-12-31）：收尾

- 最终状态：`CfileTree` 299 + 4,476 行；`src/file` 8,432 行；73 动作；验证 API 333 / CLI 225（normal/ASan/debug）、fuzz 170/0、legacy 63/0、win syntax 2/0；`src/tree` 全量回归绿（R8）；审计报告 `16-file-tree-audit.md`、进度 `ai/file-class/PROGRESS.md` 与 `15`/`16`/README/KB/数据/VS/Makefile 同步；远端与本地一致，10 轮战役完成。
