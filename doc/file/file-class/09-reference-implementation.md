# 09 参考实现：`refsrc/` 的设计、验证与回接路径

> 目的不是再造一个 `file.exe`，而是回答一个问题：**这 300 条建议里最关键的改造，真的能写出来、编出来、跑起来吗？**
> 答案在 `refsrc/`：一个 2137 行、无第三方依赖、Windows/POSIX 双分支的 C++17 参考实现，
> 当前环境实测 **编译零警告、44 项冒烟测试全绿、Linux-musl 目标 5/5 编译通过**。

## 1. 目录与五层映射

| 五层 | `src/file` 的做法 | `refsrc/` 的做法 | 文件 |
| --- | --- | --- | --- |
| package | `src/file/`，7 文件 | `refsrc/`，5 `.cpp` + 4 `.h` + 动作表 | 全部 |
| namespace | `n_file` / `n_fileAllot` | `n_file2` 单命名空间（POD 不再单独开域） | `fs_core.h`、`file2.h` |
| class | `Cfile : CmyMemory : Object` + `CfileAllot` + `CfileMem` | `Cfile2`（命令对象）+ `FileHandle`/`Status`/`ByteRange`（资源与值类型） | `file2.h`、`fs_core.h` |
| command | `Cfile::deal_cmd` 重写六步 | `Cfile2::deal_cmd`/`run`：解析 → 查表 → 分派 → 返回退出码 | `file2.cpp` |
| action | `FileAtcion` 顺序值 + 44 行表 + `do_action` if 链 | `FileAction` 全部 `BITn` + `kFileCommands[]` 单表 + `execute` 单 switch | `file2_action.h`、`file2_action.i` |

分层依赖：`file2` → `fs_core` → 平台 API；`fs_hash`/`fs_text` 只依赖 `fs_core` 与标准库。没有包间反向依赖，也没有全局对象。

## 2. 十二个关键设计决策

| # | 决策 | 解决的问题 | 对应条目 |
| --- | --- | --- | --- |
| 1 | `Status` + `Err` 枚举 + `Result<T>`，系统错误码保留在 `system_code` | 返回码混用（结果值当状态码）、`-1` 哨兵、失败静默 | `O-273` `O-274` `O-174` |
| 2 | `FileHandle` move-only，析构自动关闭；禁用拷贝 | 裸 `FILE*`/裸 `char*` 所有权、double free、泄漏 | `O-272` `O-276` `O-157` |
| 3 | 全部尺寸用 `uint64_t`，`ByteRange` 统一区间并 `clamp_range` | 32 位截断、负 size 下溢、越界读 | `O-004` `O-041` `O-175` |
| 4 | `read_at`/`write_all`/`write_at` 内部循环处理短读/短写/EINTR | `fread`/`fwrite` 单次调用假设 | `O-002` `O-034` |
| 5 | `read_all(path, range, max_bytes)` 显式上限 + 长度裁剪 | 整文件读入、`cat` 区间错、超长文件 OOM | `O-001` `O-021` |
| 6 | `write_atomic`：同目录临时文件 → 写 → `fsync` → `rename` → `fsync(dir)` | 覆盖写无原子性、崩溃留半截文件 | `O-121` `O-124` `O-123` |
| 7 | `sync`/`sync_directory`/`replace_file` 平台分支封装 | Windows 无目录 fsync、`rename` 覆盖语义差异 | `O-123` `O-127` |
| 8 | 校验全程流式（`Sha256`/`CRC32C` 增量），1 MiB 缓冲 | `checksum`/`crc`/`md5` 整文件驻留、int 溢出、算法过时 | `O-141` `O-147` `O-206` `O-210` |
| 9 | `find_bytes` 用 `memchr + memcmp`（二进制安全，无 NUL 假设） | `strstr` 截断、空指针比较 | `O-030` `O-190` `O-195` |
| 10 | `diff_lines` 实现 Myers O(ND)，带编辑距离上限与 `exceeded` 标志 | `Ctext_line::diff` 的 O(n×m)、无最短编辑脚本 | `O-181` `O-182` `O-184` |
| 11 | 命令表 `kFileCommands[]`：命令词/别名/动作/usage/help 一行；`BITn` 值域 | 43 条 if 链、顺序值、COUNT 含锚点、帮助拼写 | `O-248` `O-245` `O-244` `O-255` `O-256` |
| 12 | 退出码契约 `0/1/2/3/4`，`--json`/`--dry-run`/`-q`/`-v` 统一解析 | 退出码丢失、缺参静默、无机器可读输出 | `O-241` `O-243` `O-246` `O-247` `O-253` `O-254` |

另有两条工程性决策：**不调用 `system()`**（`merge` 用流式拼接 + 原子替换，`O-171`）；**库层不打印**（诊断由 CLI 层输出，`O-267` `O-293`）。

## 3. 与 `Cfile` 的 API 对照

| `Cfile` | `refsrc` 替代 | 语义差异（有意为之） |
| --- | --- | --- |
| `my_init` | `Cfile2()` | 无 `name/alias` 字符串，无 `Object` 基类 |
| `f_read(f_name)` | `read_all(path,{0,kAll})` | 失败返回 `Status`，不再"读一半也算成功" |
| `f_size()` | `file_size(path)` | 返回 `uint64_t`，不返回 `size-1` |
| `f_write(name,addr,size)` | `write_file` / `write_atomic` | 后者默认原子替换 |
| `f_append(...)` | `FileHandle::write_all`（追加需 `size()+write_at`） | 未提供 append 命令（见 §6 局限） |
| `cat(start,size,type)` | `read --offset --length [--hex]` | 区间语义修正；hex 带地址列 |
| `cut` | `cut <src> <out> [--offset --length]` | 参数顺序改为显式 `--offset` |
| `copy` | `copy`（`CopyOptions.atomic`） | 默认原子；`--no-atomic` 可关 |
| `f_find` | `search <file> <needle>` | 二进制安全，返回全部偏移 |
| `find`/`list`（目录） | `list [dir]` | 仅一级目录；递归/通配待接 `Cpath`（`O-277`） |
| `compare` | `compare`（`same_content`） | 分块 `memcmp`，每文件只开一次 |
| `different` | `diff`（Myers） | 行级最短编辑脚本，不再整文件逐字节预比较 |
| `merge` | `merge <out> <in...>` | 无 shell、流式、原子替换 |
| `checksum`/`crc`/`md5` | `hash --algo crc32c\|sha256` | 流式 + 固定宽度输出 |
| `deal_cmd` | `run(args,out,err)` / `deal_cmd(argc,argv)` | 返回真实退出码，可注入流做单测 |
| `set_action_parameter` | `parse_options` | 集中解析，未知选项报错 |
| `do_action` | `execute(FileAction, ...)` | 单 switch，表驱动 |
| `main` | `main.cpp` | `return app.deal_cmd(...)` |

未对应（刻意保留在 `Cfile`）：`replace`/`insert`/`swap`/`find_relpace`/`is_exist_func`/`func` 回调/`CfileAllot`/`CfileMem`。

## 4. 实测结果

| 项目 | 结果 | 证据 |
| --- | --- | --- |
| Windows 编译（Zig 0.17.1 自带 clang + libc++，`-std=c++17 -O2 -Wall -Wextra`） | 0 error / 0 warning，产出 `file2.exe`（1,040,384 B） | 构建日志；二进制在 `ai/file-class/artifacts/` |
| Linux-musl 交叉编译（`-target x86_64-linux-musl -c`） | 5/5 目标文件编译通过（POSIX 分支语法与类型检查） | `ai/file-class/artifacts/*.linux.o` |
| 冒烟测试（`refsrc/tests/smoke.ps1`，44 项断言） | **44 PASS / 0 FAIL** | 覆盖 version/help/未知命令/创建/读/区间读/JSON/十六进制/SHA-256 已知向量/CRC32C 已知向量/未知算法/存在性/复制/比较/切分/搜索/差分/合并/列目录/改名/dry-run/删除/缺参/不存在 |
| 已知向量 | `sha256("abc")=ba7816bf…f20015ad`；`crc32c("123456789")=e3069283` | 与 NIST FIPS 180-4、CRC32C 标准校验值一致 |
| 临时文件残留 | 测试断言 `*.tmp.*` 为 0 | 原子写在成功/失败路径都清理 |

复现命令见 [`README.md`](README.md) §5；原始构建产物与日志存放在 `ai/file-class/artifacts/`（不随 `doc/` 交付，避免二进制入库）。

## 5. 这份实现验证了哪些条目

**已落地并可运行验证（32 条，其中 P0 26 条、P1 6 条）**：
`O-001` `O-002` `O-012` `O-018` `O-021` `O-030` `O-034` `O-041`（区间裁剪）`O-061` `O-103` `O-121` `O-141` `O-147` `O-171` `O-181` `O-182` `O-190` `O-195` `O-216` `O-241` `O-243` `O-245` `O-246` `O-247` `O-248` `O-253`（`--json`）`O-255` `O-256` `O-272` `O-273` `O-274` `O-276`

**部分验证（设计已体现、未做完整实现）**：
`O-123`（Windows 侧只用了 `MoveFileExW`，未测目录持久化）、`O-124`（原子写覆盖 `cut`，但 `merge` 的多输入事务仍简化）、`O-136`（无 append 日志）、`O-166`/`O-169`（临时名含 pid+计数，未用 `mkstemp`/`O_EXCL` 语义）、`O-208`/`O-211`（校验未做多线程/SIMD）、`O-220`（`copy` 仍是缓冲循环，未用 `copy_file_range`/`CopyFileEx`）、`O-268`（有 `--json`，无 `--csv`）、`O-293`（无日志级别）。

**未覆盖**：`O-121` 之外的崩溃注入实测、`O-129`/`O-130` 的事务日志、`O-184` 的上下文合并输出、`O-185` 的滚动哈希块匹配、`O-222` 稀疏洞、`O-228` 预取提示、io_uring/IOCP 异步路径。

## 6. 局限（必须知道）

1. **不是 drop-in 替换**：17 个命令词、15 个动作，而 `Cfile` 有 43 条动作；旧命令词/旧返回码不兼容。
2. **只验证了 Windows 运行 + Linux 编译**：POSIX 分支没有真机跑过（本机无 Linux）。
3. **构建链路不同**：`src/file` 用 `gnu++11` + Makefile/`.vcxproj`；`refsrc` 用 C++17 + 本机 Zig 工具链（因缺 Windows SDK，MSVC 无法链接）。回接时要回到项目统一工具链。
4. **没有 `Object` 基类**：`refsrc` 刻意不继承 `Object`，以避免把框架的技术债带进样板；回接时 `Cfile2` 应改为继承 `Object` 并保留 `my_init/do_action/set_action_parameter` 覆盖。
5. **diff 有编辑距离上限**：默认 1024，超限返回 `exceeded` 而不是错误结果（正确性优先于"看起来有输出"）。

## 7. 回接到 `src/file` 的六步

1. **先加测试**：把 `refsrc/tests/smoke.ps1` 改写成针对 `file.exe` 的用例（先允许失败），作为回归基线（`O-234`）。
2. **加基础设施**：把 `fs_core.h/.cpp` 的 `Status`/`Result`/`FileHandle`/`write_atomic` 平移为 `src/file/fs_core.*`，命名空间 `n_file`，不引入 C++17 专有特性（`std::string_view` 用 `const std::string&` 替代）以兼容 `gnu++11`（`O-283` 分两步）。
3. **改 I/O 内核**：`Cfile::f_read/f_write/f_size` 内部改调新层，签名与返回值保持不变（`O-001` `O-018` `O-034` 的兼容做法）；新增 `f_read_range` 供 `cat` 使用。
4. **改命令层**：`set_action_parameter` 换成 `parse_options` 风格，`do_action` 改成单表 `switch`；动作枚举先加 `BITn` 别名、保留旧顺序值一版（`O-248` 的三步迁移）。
5. **改退出码**：`deal_cmd` 返回 `main_return_value`，`main` 直接 `return`；同时提供 `--legacy-exit` 开关（`O-241` + `O-292`）。
6. **补齐 43 条命令**：按 `refsrc` 的模式逐条迁移 `insert/replace/swap/find_relpace`，每迁一条补一条用例；`CfileAllot` 要么接入 `f_read` 内存映射，要么标记弃用（`01` 篇已指出它是孤立 worker）。

## 8. 结论

- 300 条建议里，**P0 的 45 条中有 26 条**在 `refsrc` 里有对应实现或明确的设计决策（见 §5），说明这批建议不是"理论上可行"，而是"已经跑通"。
- 剩下的 P0 主要是**崩溃注入与 Windows 语义实测**（`O-123`/`O-124`/`O-129`/`O-130`），需要 `08` 篇 §6 的度量基础设施，属于"有方案、待环境"。
- 参考实现的真正价值在于**把改造形状固定下来**：只要新的 `src/file` 在接口层保留 `Cfile` 的名字、在实现层换成 `fs_core` 的语义，43 条命令的迁移就是机械工作，而不是重新设计。
