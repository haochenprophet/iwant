# 10 文件操作命令扩充方案（Command Catalog v2）

> 本文回答一个问题：**把 `src/file` 现有 43 条动作，扩充成一套「覆盖日常文件处理全流程」的命令集，应该长什么样、怎么命名、怎么排期、怎么落地。**
>
> **一页结论**：43 → **124 条命令**（147 个命令词：43 条旧词全部保留、104 条新增），分 14 个功能族；命令身份与 `ACTION_T` 位掩码**解耦**（124 条命令不可能塞进 64 位）；CLI 统一 8 个退出码、4 种输出格式（text/json/csv/porcelain）、14 个通用选项；分 4 期落地，每期都可独立发布。
>
> 配套数据：[`data/commands.json`](data/commands.json)（机器可读）、[`data/commands.csv`](data/commands.csv)；校验工具：[`tools/command_catalog.py`](tools/command_catalog.py)。

## 0. 口径与边界

| 项 | 说明 |
| --- | --- |
| 「命令」定义 | CLI 第一参数的动作词（如 `read`），含别名；一个动作词对应一个命令 id |
| 「现有」 | 当前 `file_action.i` 中已注册的 43 个动作词 |
| 计数 | 命令条目数（同一行为的多别名算 1 条；别名在括号内列出） |
| 不做什么 | 不做交互式编辑器、HTTP/FTP 传输、守护进程、挂载管理；`xargs`/`batch` 只允许调用**本程序内建命令**，绝不拼接 shell |
| 与既有的关系 | 是 [`07-optimizations/`](07-optimizations/README.md) 中 P5 架构类条目的**命令层展开**，不改变 300 条的编号与含义 |

## 1. 现状梳理：43 条动作的能力地图

### 1.1 按能力归类

| 能力族 | 现有命令词 | 条数 | 评估 |
| --- | --- | ---: | --- |
| 读与显示 | `read` `cat` | 2 | 只有"整体/区间输出"，无 head/tail/wc/od/strings |
| 写入与编辑 | `create` `add` `insert` `ins` `replace` `rp` | 6 | **`add` 实为清空**（`file_action.i:76`→`create`）；无 append/truncate/touch/原子写 |
| 复制/移动/删除 | `copy` `cp` `cut` `move` `mv` `rename` `rn` `remove` `rm` `delete` `del` | 11 | 无 `-r` 递归、无 `--force` 语义、默认输出名会静默覆盖（F-20） |
| 合并/交换 | `merge` `+` `swap` `sw` | 4 | `merge` 走 `system()`（F-05）；`swap` 有越界缺陷（F-03） |
| 存在与大小 | `exist` `ex` `size` `sz` | 4 | 无 stat（时间/权限/类型/inode） |
| 目录 | `list` `dir` `ll` `ls` `find` `fd` | 6 | 无 mkdir/rmdir/tree/walk/glob；`list` 不支持 `-R`/`--json` |
| 内容查找 | `find_relpace` `fr` | 2 | 只有"目录名 + 术语"再逐文件替换；无 grep（只读匹配） |
| 校验 | `checksum` `chksum` `crc` `md5` | 4 | 无 SHA-1/256/512、无 verify、`checksum` 用 int 溢出（O-141） |
| 比较/差分 | `compare` `fc` `different` `diff` | 4 | 无 cmp（首差位置）、无 patch 应用、无 diffstat |
| 其他 | — | 0 | 无编码转换、无压缩归档、无锁、无安全擦除、无空间查询、无变更监视 |

合计 43 条；**「写」占 6 条但缺最常用的 append，「目录」占 6 条但建不了目录**，这是扩充的第一优先级依据。

### 1.2 能力缺口矩阵（对照 20 个最常用文件操作）

| 常见操作 | 代表工具 | 现状 | 缺口 |
| --- | --- | --- | --- |
| 查看前/后 N 行 | `head` `tail` | ✘ | 只能 `cat --offset/--length`（字节，不是行） |
| 统计行/词/字节 | `wc` | ✘ | 无 |
| 十六进制查看 | `od` `xxd` | ✘ | 只有 `cat --hex`（受 `O-229` O(n²) 影响） |
| 建目录/删目录 | `mkdir` `rmdir` | ✘ | **完全没有** |
| 递归遍历 | `find` `fd` | 部分 | `list` 递归但不返回结构化结果 |
| 内容搜索 | `grep` | ✘ | 只能"替换"，不能"只查" |
| 元数据 | `stat` | ✘ | 只有 size/exist |
| 权限/时间 | `chmod` `touch` | ✘ | 无 |
| 原子写 | — | ✘ | `f_write` 直接 `fopen("wb")`（O-121） |
| 摘要 | `sha256sum` | 部分 | 只有 CRC/MD5 |
| 编码转换 | `iconv` | ✘ | 无 |
| 压缩/归档 | `gzip` `zip` | ✘ | 无 |
| 文件锁 | `flock` | ✘ | 无 |
| 安全擦除 | `shred` | ✘ | 无 |
| 空间查询 | `df` `du` | ✘ | 无 |
| 变更监视 | `inotifywait` | ✘ | 无 |
| 批量执行 | `xargs` | ✘ | 无 |
| 路径处理 | `basename` `realpath` | ✘ | 无 |
| 链接 | `ln` `readlink` | ✘ | 无 |
| 字节比较 | `cmp` | ✘ | 只有"是否相等" |

### 1.3 五个结构性缺口（决定命令族划分）

1. **元数据真空**：除了大小与存在性，时间戳、权限、属主、类型、inode、链接数全部不可见。
2. **目录操作残缺**：不能建目录、不能删目录、不能结构化遍历，导致 `merge`/`fr` 只能手工喂路径。
3. **"写"不安全**：没有 append（`add` 是清空）、没有原子写、没有 `--force` 保护。
4. **内容检索只有"替换"**：缺少只读的 `grep`，用户被迫用 `fr` 做有副作用的搜索。
5. **无编码/压缩/摘要/锁**：现代文件处理的高频能力缺失，反而在 `crc`/`md5` 上停留。

## 2. 设计原则（13 条，写新命令前逐条对照）

| # | 原则 | 具体要求 |
| --- | --- | --- |
| D1 | **动词优先、单数名词次之** | `read`/`write`/`merge`；避免 `file_read`、`doCopy` |
| D2 | **旧词永不删除** | 43 个词保留为命令或别名；破坏性含义变更（`add`）走兼容开关（见 §7） |
| D3 | **一对一一语义** | `find` 只做名字/属性匹配；`grep` 只做内容匹配；`glob` 只做通配展开；不复用一词两义 |
| D4 | **默认安全** | 默认不递归、不跟随符号链接、不覆盖已存在文件；覆盖必须 `--force`，删除必须 `--force` 或交互确认 |
| D5 | **默认不落盘** | 读类命令输出 stdout；写文件必须显式 `-o/--out` 或位置参数 |
| D6 | **原子写优先** | 所有"覆盖已有文件"的命令默认走 temp+fsync+rename（O-121），`--no-atomic` 才能关 |
| D7 | **错误必须可分类** | 统一 `errno`/`GetLastError` → 7 类错误码 → 退出码（§6.2） |
| D8 | **输出可机器读** | 每个命令都支持 `--json`；批处理命令额外支持 `--csv`/`--porcelain` |
| D9 | **可预演** | 破坏性命令支持 `--dry-run`，打印将要做的每一步 |
| D10 | **stdin/stdout 是一等公民** | `-` 表示 stdin/stdout；管道友好，`--quiet` 只留数据 |
| D11 | **区间统一** | 所有字节区间用 `--offset/--length`（不是位置参数），行区间用 `--lines A:B` |
| D12 | **不拼 shell** | 禁止 `system()`/`popen()`；批量命令只调用内建处理函数（O-171） |
| D13 | **平台差异显式化** | 不支持的平台返回 `unsupported`（退出码 3），并在 `--help` 标注；不允许静默降级 |

## 3. 动作位预算：为什么必须改派发模型

### 3.1 冲突

- `ACTION_T` 是 `unsigned long long`（`src/action/action_type.h:4`），64 位；当前 43 条动作各占一位，**只剩 21 位**。
- 本方案 124 条命令 → 64 位**根本放不下**；若继续扩位，`Object::is_action` 的 `bit_and/bit_or/bit_xor` 语义也会被"命令身份"污染（组合语义与身份枚举混在一个值里）。

### 3.2 三级模型（推荐）

```
CommandId   uint16   1..N       命令身份（C-001..C-124），唯一、稳定、可序列化
Group       uint8    1..14      功能族（读/写/复制/元数据/目录/…），用于 help 分组与权限策略
Flags       ACTION_T (64 位)    行为标志：kWrite / kRecursive / kNeedsOutput / kDestructive /
                                kJsonCapable / kPlatformWinOnly / kDeprecated …（可组合）
```

`CommandSpec` 取代现有 `Action` 表：

```cpp
struct CommandSpec {
    uint16_t    id;        // C-xxx
    const char* name;      // 主命令词
    const char* alias;     // 次别名（NULL 表示无）
    uint8_t     group;     // 功能族
    ACTION_T    flags;     // 行为标志位（不再是"命令身份"）
    int       (*handler)(Cfile2&, const Parsed&, std::ostream&, std::ostream&);
    const char* usage;
    const char* help;
};
```

派发：`find_command(name)` → `spec->handler(...)`；`Object::is_action` 只用于 flags，保留 `bit_and` 等关系语义。

### 3.3 迁移三步（与 `O-248` 兼容）

1. **并存**：保留 `FileAtcion` 枚举的 43 个旧值（数字不变），新增命令只用 `CommandId`；表行同时写旧 `t` 与新 `id`。
2. **切换**：`do_action` 改为查 `CommandSpec` 表；旧 `t` 仅用于 `--legacy-exit`/旧脚本兼容。
3. **收尾**：删除 `atoll` 数字回退（`O-242`），`FileAtcion` 退化为 deprecated 头文件，一个版本后移除。

> 这条设计直接决定"能不能继续扩命令"：不解决 64 位预算，124 条命令只能做成 43 条的子集别称。

## 4. 命令总表（124 条，14 族）

> 列说明：**编号**用于 `commands.json` 与实现台账；**状态**：现有 / 现有·扩展 / 新增 / 别名 / 重命名；**优先级**：P0 立即、P1 第二阶段、P2 第三阶段、P3 以后。
> 每行语法中的 `[ ]` 为可选、`< >` 为必填；`-` 表示 stdin/stdout。

### 4.1 读取与显示（11 条）

| 编号 | 命令（别名） | 语法 | 语义与关键参数 | 状态 | 优先级 |
| --- | --- | --- | --- | --- | --- |
| C-001 | `read` (`cat`) | `read <file> [--offset N] [--length N] [--encoding E]` | 输出内容到 stdout；区间统一 `--offset/--length` | 现有·扩展 | P0 |
| C-002 | `head` | `head <file> [-n N] [--bytes N]` | 前 N 行（默认 10）；`--bytes` 按字节 | 新增 | P1 |
| C-003 | `tail` | `tail <file> [-n N] [--bytes N] [--follow]` | 后 N 行；`--follow` 轮询追加 | 新增 | P1 |
| C-004 | `wc` | `wc <file> [--lines] [--words] [--bytes] [--chars]` | 计数；默认四项全出 | 新增 | P1 |
| C-005 | `nl` | `nl <file> [--start N] [--width W] [--sep S]` | 加行号输出 | 新增 | P2 |
| C-006 | `od` | `od <file> [--offset N] [--length N] [--width 16] [--oct]` | 十六/八进制转储，带地址列 | 新增 | P1 |
| C-007 | `strings` | `strings <file> [--min 4] [--encoding E]` | 提取连续可打印串 | 新增 | P2 |
| C-008 | `base64` | `base64 <file> [-o OUT] [--wrap N]` | Base64 编码 | 新增 | P2 |
| C-009 | `base64-decode` (`unbase64`) | `base64-decode <file> [-o OUT] [--strict]` | Base64 解码；非法字符报错 | 新增 | P2 |
| C-010 | `tee` | `tee <file> [--append] [--force]` | 同时写 stdout 与文件 | 新增 | P1 |
| C-011 | `follow` | `follow <file> [--from-end] [--interval MS]` | 轮询式"持续看"，不依赖 OS 通知 | 新增 | P3 |

### 4.2 写入与内容编辑（10 条）

| 编号 | 命令（别名） | 语法 | 语义与关键参数 | 状态 | 优先级 |
| --- | --- | --- | --- | --- | --- |
| C-012 | `write` | `write <file> [--data S] [--from FILE] [-] [--force]` | 原子写；默认不覆盖已存在 | 新增 | P0 |
| C-013 | `create` | `create <file> [--force] [--perm 0644]` | 创建空文件；`--force` 才允许清空 | 现有·扩展 | P0 |
| C-014 | `append` | `append <file> [--data S] [--from FILE] [-]` | 追加；不存在则创建 | 新增 | P0 |
| C-015 | `add` | `add <file> ...` | **语义变更**：改为 `append` 别名；旧"清空"行为由 `--legacy-add` 保留一版 | 重命名 | P0 |
| C-016 | `truncate` | `truncate <file> <size> [--sparse]` | 截断/扩展到指定长度 | 新增 | P1 |
| C-017 | `touch` | `touch <file>... [--mtime T] [--atime T] [--no-create]` | 创建空文件或更新时间戳 | 新增 | P1 |
| C-018 | `insert` (`ins`) | `insert <in> <out> <data> <type> <where> <pos>` | 插入（保留现有 6 参数语义） | 现有 | P1 |
| C-019 | `replace` (`rp`) | `replace <in> <out> <find> <rep> <type> [...]` | 字面替换（保留现有语义） | 现有 | P1 |
| C-020 | `sub` | `sub <file> --pattern RE --replace S [--global] [-i] [-o OUT]` | 正则替换（按行），`--global` 全匹配 | 新增 | P2 |
| C-021 | `patch` | `patch <file> <diff> [-o OUT] [--reverse] [--fuzz N]` | 应用 unified diff | 新增 | P2 |

### 4.3 复制、移动、删除、交换（12 条）

| 编号 | 命令（别名） | 语法 | 语义与关键参数 | 状态 | 优先级 |
| --- | --- | --- | --- | --- | --- |
| C-022 | `copy` (`cp`) | `copy <src> <dst> [-r] [--preserve] [--no-atomic] [--force]` | 复制；`-r` 递归；`--preserve` 保留时间/权限 | 现有·扩展 | P0 |
| C-023 | `cut` | `cut <src> <out> [--offset N] [--length N]` | 字节区间另存（不修改源） | 现有·扩展 | P0 |
| C-024 | `move` (`mv`) | `move <src> <dst> [--force] [--no-clobber]` | 移动/改名；跨卷自动复制+删除 | 现有·扩展 | P0 |
| C-025 | `rename` (`rn`) | `rename <old> <new> [--force]` | 同卷原子改名 | 现有·扩展 | P0 |
| C-026 | `remove` (`rm`, `delete`, `del`) | `remove <path>... [-r] [-f] [--dry-run]` | 删除；`-r` 递归；`-f` 不存在不报错 | 现有·扩展 | P0 |
| C-027 | `swap` (`sw`) | `swap <src> <target> <offset> <size> [out]` | 把 src 覆盖到 target 的指定区间，输出到 out | 现有·扩展 | P0 |
| C-028 | `copytree` | `copytree <srcdir> <dstdir> [--include G] [--exclude G] [--preserve]` | 递归复制目录（保留空目录） | 新增 | P1 |
| C-029 | `rmtree` | `rmtree <dir> [--force] [--dry-run]` | 递归删除目录（默认需 `--force`） | 新增 | P1 |
| C-030 | `update` | `update <src> <dst> [--recursive]` | 仅当目标更旧或缺失时复制 | 新增 | P2 |
| C-031 | `backup` | `backup <file> [--suffix .bak] [--link]` | 备份；`--link` 用硬链接（O(1)） | 新增 | P2 |
| C-032 | `restore` | `restore <file> [--suffix .bak]` | 从备份恢复（原子替换） | 新增 | P2 |
| C-033 | `sync` | `sync <path>... [--dir]` | 刷盘：文件 `fsync` / 目录 `fsync` | 新增 | P1 |

### 4.4 合并、拆分与排序（7 条）

| 编号 | 命令（别名） | 语法 | 语义与关键参数 | 状态 | 优先级 |
| --- | --- | --- | --- | --- | --- |
| C-034 | `merge` (`+`) | `merge <out> <in>... [--force]` | 顺序拼接为 out（无 shell、原子替换） | 现有·扩展 | P0 |
| C-035 | `split` | `split <file> [--lines N] [--bytes N] [--prefix P] [--digits D]` | 拆分分片 | 新增 | P2 |
| C-036 | `unsplit` | `unsplit <prefix> <out> [--sort {name,number}]` | 按命名规则合并分片 | 新增 | P2 |
| C-037 | `sort` | `sort <file> [-k N] [-n] [-r] [-u] [--stable] [-o OUT]` | 行排序 | 新增 | P2 |
| C-038 | `uniq` | `uniq <file> [-c] [-d] [-u] [-o OUT]` | 相邻行去重/计数 | 新增 | P2 |
| C-039 | `interleave` | `interleave <a> <b> [-o OUT]` | 两文件按行交错 | 新增 | P3 |
| C-040 | `shuffle` | `shuffle <file> [--seed N] [-o OUT]` | 行随机打乱（seed 可复现） | 新增 | P3 |

### 4.5 元数据与属性（12 条）

| 编号 | 命令（别名） | 语法 | 语义与关键参数 | 状态 | 优先级 |
| --- | --- | --- | --- | --- | --- |
| C-041 | `stat` | `stat <path>... [--field NAME]... [--json]` | 完整元数据：类型/大小/权限/属主/三个时间/inode/链接数 | 新增 | P0 |
| C-042 | `type` | `type <path>` | 类型判定：regular/dir/symlink/fifo/socket/device | 新增 | P1 |
| C-043 | `size` (`sz`) | `size <file> [--json] [--apparent]` | 字节大小（64 位） | 现有 | P0 |
| C-044 | `exist` (`ex`) | `exist <path>` | 存在性；0 存在 / 2 不存在 / 3 无权限 | 现有·扩展 | P0 |
| C-045 | `times` | `times <path> [--set mtime=T] [--set atime=T] [--json]` | 读/写时间戳 | 新增 | P1 |
| C-046 | `chmod` | `chmod <mode> <path>... [-R]` | 权限（POSIX 八进制；Windows 映射只读） | 新增 | P1 |
| C-047 | `chown` | `chown <user>[:<group>] <path>... [-R]` | 属主（POSIX；Windows 返回 unsupported） | 新增 | P2 |
| C-048 | `chgrp` | `chgrp <group> <path>... [-R]` | 属组 | 新增 | P2 |
| C-049 | `attrs` | `attrs <path> [--set hidden=on] [--json]` | 文件属性（Windows 4 属性 / POSIX 摘要） | 新增 | P2 |
| C-050 | `xattr` | `xattr <path> [--get N] [--set N=V] [--list] [--remove N]` | 扩展属性（含 Windows ADS） | 新增 | P3 |
| C-051 | `links` | `links <path> [--list]` | 硬链接计数与指向 | 新增 | P3 |
| C-052 | `du` | `du <dir> [--depth N] [--apparent] [--json]` | 目录占用汇总 | 新增 | P2 |

### 4.6 目录与遍历（8 条）

| 编号 | 命令（别名） | 语法 | 语义与关键参数 | 状态 | 优先级 |
| --- | --- | --- | --- | --- | --- |
| C-053 | `list` (`ls`, `dir`, `ll`) | `list [dir] [--all] [--sort {name,size,time}] [--json] [--long]` | 列目录；`--long` 等价 `ll` | 现有·扩展 | P0 |
| C-054 | `tree` | `tree [dir] [--depth N] [--limit N] [--follow] [--no-hidden] [--attrs] [--json] [--sort name\|size\|mtime\|none]` | 文件树展示（File Tree；另见 `ftree`） | 新增 | P2 |
| C-055 | `mkdir` | `mkdir <dir>... [-p] [--perm 0755]` | 建目录；`-p` 递归且已存在不报错 | 新增 | P0 |
| C-056 | `rmdir` | `rmdir <dir>... [-p] [--force]` | 删空目录；`-p` 逐级删空父目录 | 新增 | P1 |
| C-057 | `walk` | `walk <dir> [--include G] [--exclude G] [--type {f,d,l}] [--maxdepth N] [--json]` | 递归遍历并输出结构化路径 | 新增 | P0 |
| C-058 | `glob` | `glob <pattern> [--root DIR] [--json]` | 通配展开（不递归，`*`/`?`/`[]`） | 新增 | P1 |
| C-059 | `sync-dir` | `sync-dir <dir>` | 目录项落盘（POSIX `fsync(dir)`） | 新增 | P2 |
| C-060 | `tempdir` | `tempdir [--prefix P] [--keep]` | 创建 0700 临时目录并打印路径 | 新增 | P2 |

### 4.7 路径与名称（8 条）

| 编号 | 命令（别名） | 语法 | 语义与关键参数 | 状态 | 优先级 |
| --- | --- | --- | --- | --- | --- |
| C-061 | `basename` | `basename <path> [--suffix S]` | 取文件名 | 新增 | P2 |
| C-062 | `dirname` | `dirname <path>` | 取目录部分 | 新增 | P2 |
| C-063 | `ext` | `ext <path> [--set E]` | 扩展名读取/替换（只打印新名） | 新增 | P2 |
| C-064 | `join` | `join <dir> <name>` | 跨平台拼接（分隔符归一） | 新增 | P2 |
| C-065 | `normalize` | `normalize <path>` | 消去 `.`/`..`/重复分隔符 | 新增 | P1 |
| C-066 | `absolute` | `absolute <path>` | 转绝对路径（不解析链接） | 新增 | P1 |
| C-067 | `realpath` | `realpath <path>` | 解析符号链接与 `..`（POSIX `realpath`） | 新增 | P1 |
| C-068 | `temp` | `temp [--prefix P] [--dir D]` | 生成同目录临时文件名（不创建） | 新增 | P2 |

### 4.8 链接（4 条）

| 编号 | 命令（别名） | 语法 | 语义与关键参数 | 状态 | 优先级 |
| --- | --- | --- | --- | --- | --- |
| C-069 | `link` | `link <target> <linkpath>` | 硬链接（同卷） | 新增 | P2 |
| C-070 | `symlink` | `symlink <target> <linkpath> [--dir]` | 符号链接；`--dir` 在 Windows 建 junction | 新增 | P1 |
| C-071 | `readlink` | `readlink <link> [-f]` | 读链接目标；`-f` 递归解析 | 新增 | P1 |
| C-072 | `junction` | `junction <target-dir> <linkpath>` | Windows 目录联接（无管理员权限时降级 symlink） | 新增 | P3 |

### 4.9 查找与过滤（9 条）

| 编号 | 命令（别名） | 语法 | 语义与关键参数 | 状态 | 优先级 |
| --- | --- | --- | --- | --- | --- |
| C-073 | `find` (`fd`) | `find <dir> <term> [--type {f,d}] [--maxdepth N]` | 名字/术语匹配（保留现有语义） | 现有·扩展 | P1 |
| C-074 | `grep` | `grep <pattern> <file>... [-r] [-n] [-i] [--binary] [--max-count N] [--json]` | 内容匹配（只读）；`-r` 递归目录 | 新增 | P0 |
| C-075 | `grep-replace` (`find_relpace`, `fr`) | `grep-replace <dir> <term> <find> <target> [--dry-run]` | 递归内容替换（原 `fr` 升级；默认 dry-run） | 新增 | P0 |
| C-076 | `newer` | `newer <dir> <time> [--older] [--json]` | 按时间过滤 | 新增 | P2 |
| C-077 | `bigger` | `bigger <dir> <size> [--smaller] [--json]` | 按大小过滤 | 新增 | P2 |
| C-078 | `empty` | `empty <dir> [--files] [--dirs]` | 找空文件/空目录 | 新增 | P2 |
| C-079 | `count` | `count <pattern> <file> [-r]` | 匹配计数（只输出数字） | 新增 | P3 |
| C-080 | `xargs` | `xargs <listfile> -- <command> [args...]` | 批量调用**内建命令**（不拼 shell） | 新增 | P3 |
| C-081 | `locate` | `locate <term> [--index FILE] [--rebuild]` | 基于索引的快速查找 | 新增 | P3 |

### 4.10 校验与摘要（9 条）

| 编号 | 命令（别名） | 语法 | 语义与关键参数 | 状态 | 优先级 |
| --- | --- | --- | --- | --- | --- |
| C-082 | `checksum` (`chksum`) | `checksum <file>... [--json]` | 校验和（宽位累加，修 O-141） | 现有·扩展 | P0 |
| C-083 | `crc` | `crc <file> [--algo {crc32,crc32c}] [--json]` | CRC 摘要 | 现有·扩展 | P1 |
| C-084 | `md5` | `md5 <file> [--json]` | MD5（打印弃用警告） | 现有·弃用 | P1 |
| C-085 | `sha1` | `sha1 <file> [--json]` | SHA-1（兼容用，不建议新用） | 新增 | P2 |
| C-086 | `sha256` | `sha256 <file>... [--json]` | SHA-256（推荐默认摘要） | 新增 | P0 |
| C-087 | `sha512` | `sha512 <file> [--json]` | SHA-512 | 新增 | P2 |
| C-088 | `blake2` | `blake2 <file> [--bits 256] [--json]` | BLAKE2b（高速） | 新增 | P3 |
| C-089 | `verify` | `verify <file> --expect HEX [--algo NAME] [--manifest FILE]` | 与期望值/清单比对 | 新增 | P1 |
| C-090 | `hashtree` | `hashtree <dir> [--algo sha256] [--json]` | 目录 Merkle 哈希树 | 新增 | P3 |

### 4.11 比较与差分（8 条）

| 编号 | 命令（别名） | 语法 | 语义与关键参数 | 状态 | 优先级 |
| --- | --- | --- | --- | --- | --- |
| C-091 | `compare` (`fc`) | `compare <a> <b> [--json]` | 内容是否相等（分块 memcmp） | 现有·扩展 | P0 |
| C-092 | `different` (`diff`) | `different <a> <b> [--out FILE] [--json] [--max-edits N]` | 行级差分（Myers） | 现有·扩展 | P0 |
| C-093 | `cmp` | `cmp <a> <b> [--brief] [--offset N]` | 首差位置（字节级） | 新增 | P1 |
| C-094 | `diffstat` | `diffstat <diff> [--json]` | 差异统计（增/删/改行数） | 新增 | P2 |
| C-095 | `bsdiff` | `bsdiff <old> <new> <patch>` | 二进制差分补丁生成 | 新增 | P3 |
| C-096 | `bspatch` | `bspatch <old> <patch> <out>` | 二进制补丁应用 | 新增 | P3 |
| C-097 | `delta` | `delta <basis> <target> --signature S 或 --apply P` | rsync 式滚动哈希增量 | 新增 | P3 |
| C-098 | `merge3` | `merge3 <base> <ours> <theirs> [-o OUT] [--markers]` | 三方合并（冲突标记） | 新增 | P3 |

### 4.12 编码与换行（8 条）

| 编号 | 命令（别名） | 语法 | 语义与关键参数 | 状态 | 优先级 |
| --- | --- | --- | --- | --- | --- |
| C-099 | `encoding` | `encoding <file> <from> <to> [-o OUT]` | 转码（UTF-8/UTF-16/GBK，iconv 语义） | 新增 | P2 |
| C-100 | `bom` | `bom <file> [-o OUT]` | 添加 BOM（按 `--encoding`） | 新增 | P2 |
| C-101 | `strip-bom` | `strip-bom <file> [-o OUT]` | 去除 BOM | 新增 | P2 |
| C-102 | `dos2unix` | `dos2unix <file> [-o OUT] [--keep-cr]` | CRLF→LF | 新增 | P2 |
| C-103 | `unix2dos` | `unix2dos <file> [-o OUT]` | LF→CRLF | 新增 | P2 |
| C-104 | `utf16` | `utf16 <file> [--be] [--to {utf8,utf16}] [-o OUT]` | UTF-16 与 UTF-8 互转 | 新增 | P2 |
| C-105 | `check-encoding` | `check-encoding <file> [--expect E] [--json]` | 探测编码/非法字节位置 | 新增 | P2 |
| C-106 | `eol` | `eol <file> [--set {lf,crlf}] [-o OUT]` | 统一行尾（`--set` 才改写） | 新增 | P2 |

### 4.13 归档与压缩（8 条）

| 编号 | 命令（别名） | 语法 | 语义与关键参数 | 状态 | 优先级 |
| --- | --- | --- | --- | --- | --- |
| C-107 | `gzip` | `gzip <file> [-o OUT] [-k] [-1..-9]` | Gzip 压缩 | 新增 | P3 |
| C-108 | `gunzip` | `gunzip <file> [-o OUT]` | Gzip 解压 | 新增 | P3 |
| C-109 | `zip` | `zip <archive> <file>... [--exclude G]` | 打包（store/deflate） | 新增 | P3 |
| C-110 | `unzip` | `unzip <archive> [-d DIR] [--filter G]` | 解包（含目录穿越防护） | 新增 | P3 |
| C-111 | `tar` | `tar <archive> <file>... [--format {ustar,pax}]` | 打包 tar | 新增 | P3 |
| C-112 | `untar` | `untar <archive> [-d DIR] [--filter G]` | 解包 tar | 新增 | P3 |
| C-113 | `archive-list` | `archive-list <archive> [--json]` | 列出归档成员/大小 | 新增 | P3 |
| C-114 | `archive-extract` | `archive-extract <archive> <member> [-o OUT]` | 按成员解包到指定位置 | 新增 | P3 |

### 4.14 锁、安全、空间、监视、批量（10 条）

| 编号 | 命令（别名） | 语法 | 语义与关键参数 | 状态 | 优先级 |
| --- | --- | --- | --- | --- | --- |
| C-115 | `lock` | `lock <file> [--wait MS] [--exclusive] [--timeout S]` | 加锁（`flock`/`LockFileEx`） | 新增 | P1 |
| C-116 | `unlock` | `unlock <file>` | 解锁 | 新增 | P2 |
| C-117 | `shred` | `shred <file> [--passes 3] [--zero] [--remove]` | 多遍覆写 + 刷盘 + 可选删除（尽力而为） | 新增 | P2 |
| C-118 | `encrypt` | `encrypt <file> --key FILE [-o OUT] [--algo aes-256-gcm]` | 认证加密 | 新增 | P3 |
| C-119 | `decrypt` | `decrypt <file> --key FILE [-o OUT]` | 解密并校验认证标签 | 新增 | P3 |
| C-120 | `sign` | `sign <file> --key FILE [--algo {ed25519,sha256}]` | 分离签名 | 新增 | P3 |
| C-121 | `verify-sign` | `verify-sign <file> --sig FILE [--key FILE]` | 验签 | 新增 | P3 |
| C-122 | `df` | `df [path] [--json]` | 卷容量/可用空间（`statvfs`/`GetDiskFreeSpaceEx`） | 新增 | P2 |
| C-123 | `watch` | `watch <dir> [--events c,m,d] [--interval MS] [--json]` | 目录变更监视（inotify/ReadDirectoryChangesW，缺失时轮询降级） | 新增 | P3 |
| C-124 | `batch` | `batch <script> [--continue-on-error] [--json]` | 逐行执行内建命令（不拼 shell） | 新增 | P3 |

> 合计 **124 条**（C-001–C-124，147 个命令词）：43 条旧词全部保留，新增 104 个命令词；按优先级 P0 24 / P1 28 / P2 43 / P3 29。
> 表由 [`tools/command_catalog.py`](tools/command_catalog.py) 校验：命令词/别名唯一、编号连续、旧词全覆盖、每族条数与标题一致；机器可读版 [`data/commands.json`](data/commands.json)。
> **落地进度（2026-11-28）**：已实现 29 条（`write`/`append`/`truncate`/`touch`/`stat`/`type`/`times`/`chmod`/`du`/`head`/`tail`/`wc`/`od`/`grep`/`mkdir`/`rmdir`/`walk`/`tree`/`glob`/`sha256`/`verify`/`cmp`/`realpath`/`normalize`/`basename`/`dirname`/`ext`/`join`/`temp`），实现记录与验证见 [`11-implementation-log.md`](11-implementation-log.md)。
> **File Tree 扩展（2026-12-30）**：`tree` 已升级为基于 `src/tree` 的文件树（选项见上），并新增独立动作 `ftree`（`tree/stat/find/lca/hash/check/mkdir/touch/remove/rename/chmod/times` 子命令，当前动作表 73 条）；设计与验证见 [`15-file-tree.md`](15-file-tree.md)。

## 5. 重点命令详述（22 条命令 / 17 组，落地前必须写清的语义）

### C-041 `stat` —— 元数据总入口

```
stat <path>... [--field name|size|type|mode|uid|gid|mtime|atime|ctime|inode|nlink]... [--json]
```
- 输出：默认多行 `key: value`；`--field` 可重复，只输出指定字段；`--json` 输出对象数组。
- 语义：POSIX `stat/lstat`（`--follow` 切换），Windows `GetFileAttributesExW` + 安全描述符（属主/权限尽力而为）。
- 退出码：全部路径成功 0；部分失败 5（partial）并逐行报错；全失败 2/3。
- 关联：`O-061`（用 stat 判存在）、`O-080`（长路径）、`O-103`（编码）。

### C-012 `write` / C-014 `append` —— 安全写入

```
write <file> [--data S | --from FILE | -] [--force] [--perm 0644]
append <file> [--data S | --from FILE | -]
```
- `write` 默认：目标存在则报错（退出码 2），`--force` 才覆盖；覆盖走 `write_atomic`（同目录临时文件 → `fsync` → `rename` → `fsync(dir)`）。
- `append`：以 `O_APPEND` 打开（POSIX）或 `FILE_APPEND_DATA`（Windows），单次写入 ≤ 1 MiB 由上层分块；不截断。
- `-` 从 stdin 读；`--data` 与 `--from` 互斥。
- 关联：`O-121` `O-124` `O-136` `O-166`。

### C-055 `mkdir` / C-056 `rmdir` —— 目录基本操作

```
mkdir <dir>... [-p] [--perm 0755]
rmdir <dir>... [-p] [--force]
```
- `-p`：逐级创建，已存在视为成功（幂等）；`rmdir -p` 逐级删除空父目录，遇非空停止并保留。
- 权限受 `umask` 影响（`--perm` 是请求值，不是结果值）；Windows 只映射"只读"属性。
- 关联：`O-168`（create 权限）、`O-170`（Windows 属性）。

### C-057 `walk` —— 结构化递归遍历

```
walk <dir> [--include G] [--exclude G] [--type f|d|l] [--maxdepth N] [--follow] [--json]
```
- 默认不跟随符号链接；检测到目录环（`O-082`）时报错并继续（退出码 5）。
- `--include/--exclude` 用 glob，先 include 后 exclude；输出顺序稳定（按路径字节序）。
- JSON 每项：`{"path","type","size","mtime"}`。

### C-074 `grep` —— 只读内容匹配

```
grep <pattern> <file|dir>... [-r] [-n] [-i] [--binary] [--max-count N] [--json]
```
- 默认按行匹配（`--binary` 时按字节，用 `memmem`，`O-190`）；`-r` 递归目录等价 `walk` + 逐文件。
- 输出 `path:line:content`；`--json` 输出匹配数组（含 offset）。
- 退出码：有匹配 0；无匹配 2；I/O 错误 3。**与 `fr` 的区别：`grep` 永不写文件。**

### C-075 `grep-replace` —— 递归替换（原 `fr`）

```
grep-replace <dir> <term> <find> <target> [--include G] [--dry-run] [--force]
```
- **默认 `--dry-run`**（只打印将改动的文件与次数）；真正写入需 `--force`。
- 每个文件走 `write_atomic`；单文件失败不影响其余文件，最终退出码 5。
- 旧词 `find_relpace`/`fr` 保留为别名，行为改为"默认 dry-run"（破坏性变更，见 §7）。

### C-022 `copy` / C-028 `copytree` —— 复制

```
copy <src> <dst> [-r] [--preserve] [--no-atomic] [--force] [--no-clobber]
copytree <srcdir> <dstdir> [--include G] [--exclude G] [--preserve]
```
- 默认不覆盖已存在（`--force` 才覆盖），覆盖走原子替换；`--preserve` 复制权限/时间（POSIX `fchmod/futimens`；Windows `SetFileTime`）。
- 大文件优先 `copy_file_range`（Linux）/`CopyFileEx`（Windows），失败回退 1 MiB 缓冲循环（`O-220` `O-221`）。

### C-033 `sync` —— 持久化

```
sync <path>... [--dir]
```
- 文件：`fsync`/`FlushFileBuffers`；`--dir`：POSIX 打开目录 `fsync`；Windows 返回 `unsupported`（改用 `MoveFileExW(WRITE_THROUGH)`，见 `O-123`）。

### C-046 `chmod` / C-045 `times` —— 权限与时间

```
chmod <mode> <path>... [-R]
times <path> [--set mtime=2026-11-28T12:00:00Z] [--set atime=...] [--json]
```
- `mode` 支持 `0644`/`u+x` 两种写法；Windows 只识别"只读"位，其余位返回 `unsupported` 提醒。
- `times --set` 用 `utimensat`（POSIX）/`SetFileTime`（Windows）；时间格式 ISO-8601，未带时区按本地。

### C-082 `checksum` / C-086 `sha256` / C-089 `verify` —— 摘要与校验

```
checksum <file>... [--json]          # 宽位累加，输出十进制/十六进制
sha256 <file>... [--json]            # 流式，1 MiB 分块
verify <file> --expect HEX [--algo sha256]
```
- `checksum` 修 `O-141`：累加用 `uint64_t`，输出固定宽度；`sha256` 流式（`O-206` `O-210`）。
- `verify` 只返回 0/7（校验不符），便于脚本判断。

### C-093 `cmp` —— 字节级首差

```
cmp <a> <b> [--brief] [--offset N] [--length L]
```
- 输出首个不同字节的偏移与两侧十六进制；`--brief` 只输出"differ"；退出码 0/4/3。

### C-098 `merge3` —— 三方合并

```
merge3 <base> <ours> <theirs> [-o OUT] [--markers]
```
- 无冲突直接输出合并结果；有冲突时按 `--markers` 生成 `<<<<<<< / ======= / >>>>>>>`，退出码 4。

### C-115 `lock` —— 跨进程锁

```
lock <file> [--wait MS] [--exclusive] [--timeout S] [--holder FILE]
```
- POSIX `flock(LOCK_EX|LOCK_NB)` + 超时轮询；Windows `LockFileEx`。
- 锁句柄保持到进程退出（或 `unlock`）；`--holder` 记录 pid/时间便于诊断。
- 拿不到锁返回 6（busy），不是 3。

### C-117 `shred` —— 安全擦除（尽力而为）

```
shred <file> [--passes 3] [--zero] [--remove]
```
- 随机覆写 N 遍 + 每遍 `fsync` + 可选清零 + 可选删除；对 SSD/CoW/快照只能"尽力"，文档必须写明（`O-177`）。

### C-122 `df` / C-052 `du` —— 空间

```
df [path] [--json]
du <dir> [--depth N] [--apparent] [--json]
```
- `df` 用 `statvfs`/`GetDiskFreeSpaceEx`；`du` 默认按 512B 块统计，`--apparent` 用逻辑大小，遇到硬链接只计一次。

### C-123 `watch` —— 变更监视

```
watch <dir> [--events c,m,d] [--interval MS] [--json]
```
- Linux `inotify`、Windows `ReadDirectoryChangesW`；不可用时 `--interval` 轮询快照比对（默认 500ms），并在 `--json` 标注 `"backend":"poll"`。

## 6. 通用选项、输出契约与退出码

### 6.1 通用选项（所有命令可用，除非 `--help` 标注不支持）

| 选项 | 语义 | 备注 |
| --- | --- | --- |
| `--json` | 输出 JSON（稳定字段，供脚本消费） | 与 `--quiet` 互斥 |
| `--csv` | 表格型结果输出 CSV（批处理命令） | 列名固定，首行表头 |
| `--porcelain` | TAB 分隔、无本地化文案 | 供 shell 管道 |
| `-q/--quiet` | 只输出数据，不输出提示/统计 | 错误仍走 stderr |
| `-v/--verbose` | 逐项输出处理过程 | 可重复（`-vv` 更详细，`O-300`） |
| `-n/--dry-run` | 只打印计划，不写盘 | 破坏性命令默认要求显式确认 |
| `--force` | 允许覆盖/删除/写只读 | 与 `--dry-run` 互斥 |
| `-r/--recursive` | 递归目录 | 默认关闭 |
| `--follow` | 跟随符号链接 | 默认关闭 |
| `--include G` / `--exclude G` | glob 过滤（可重复） | 先 include 后 exclude |
| `--encoding E` | 输入/输出编码（`utf-8`/`utf-16le`/`gbk`） | 默认 `utf-8` |
| `--no-atomic` | 关闭原子写（调试用） | 生产不建议 |
| `--timeout S` | 单命令超时 | 超时退出码 3 |
| `--` | 选项结束，其后全为位置参数 | 支持 `-` 文件名 |

### 6.2 退出码（7 类，向后兼容旧 0/1/2/3/4）

| 码 | 含义 | 典型场景 |
| ---: | --- | --- |
| 0 | 成功 | 全部路径处理成功 |
| 1 | 用法错误 | 缺参、未知选项、非法组合 |
| 2 | 不存在 | 路径不存在（`ENOENT`） |
| 3 | I/O 或系统错误 | 权限、磁盘满、超时、`unsupported` |
| 4 | 结果不同 | `compare` 不等、`diff` 有差异、`cmp` 首差、`merge3` 冲突 |
| 5 | 部分成功 | 批量处理中部分路径失败（逐行报错） |
| 6 | 忙/被锁 | `lock` 超时、文件被占用 |
| 7 | 校验失败 | `verify`/`verify-sign` 不匹配 |

### 6.3 错误与 JSON 契约

```text
file: stat: /data/a.txt: Permission denied (errno=13)
```
```json
{"ok":false,"command":"stat","error":{"code":"permission","errno":13,"path":"/data/a.txt","message":"Permission denied"}}
```
- 成功：`{"ok":true,"command":"size","data":{...}}`；数组型结果直接放 `data`。
- 所有 JSON 字段一次性定义、不再改名；新增字段只能追加（脚本兼容）。

## 7. 旧词迁移与别名表（43 条逐一）

| 状态 | 旧词 | 新归属 | 兼容策略 |
| --- | --- | --- | --- |
| 不变 | `read` `cat` `cut` `copy` `cp` `remove` `rm` `delete` `del` `rename` `rn` `move` `mv` `exist` `ex` `size` `sz` `merge` `+` `compare` `fc` `different` `diff` `swap` `sw` `insert` `ins` `replace` `rp` `checksum` `chksum` `crc` `md5` `list` `ls` `dir` `ll` `find` `fd` | 同名命令或别名 | 行为不变，只增加新选项 |
| 破坏性变更 | `add` | `append` 的别名（原为 create/trunc） | 提供 `--legacy-add` 恢复旧行为一个版本；CHANGELOG 置顶 |
| 破坏性变更 | `find_relpace` `fr` | `grep-replace` 的别名 | 默认改为 `--dry-run`；`--force` 才写盘；文档标注 |
| 语义收紧 | `create` | 同名命令 | 默认不再清空已存在文件，需 `--force` |
| 语义收紧 | `copy`/`move`/`rename` | 同名命令 | 默认不覆盖，需 `--force` |
| 弃用 | `md5` | 保留 | 打印"MD5 已不适合完整性校验，建议 sha256" |
| 别名合并 | `+` | `merge` | 解析时先做命令词归一化 |

> 迁移窗口：一个 minor 版本。窗口内旧行为通过 `--legacy-*` 开关可用；窗口结束删除开关但**保留命令词**（D2）。

## 8. 实现落点：模块与五层结构

### 8.1 新增模块（保持"一包一命令对象"）

| 模块 | 职责 | 主要命令 | 依赖 |
| --- | --- | --- | --- |
| `file.h/.cpp`（`Cfile`） | 命令对象：解析、派发、help、退出码 | 全部 | 下列 worker |
| `fs_core.*`（由 `refsrc` 提升） | `Status/Result`、`FileHandle`、`ByteRange`、原子写、复制、比较 | 全部 | 平台 API |
| `file_meta.*` | stat/chmod/times/attrs/du/df | C-041…C-052、C-122 | `fs_core` |
| `file_dir.*` | mkdir/rmdir/tree/walk/glob/copytree/rmtree | C-053…C-060、C-028/029 | `fs_core`、`file_meta` |
| `file_text.*` | head/tail/wc/nl/sort/uniq/sub/grep | C-002…C-007、C-020、C-037…C-040、C-074 | `fs_core` |
| `file_digest.*` | checksum/crc/sha/verify/hashtree | C-082…C-090 | `fs_core` |
| `file_diff.*` | diff/cmp/diffstat/patch/bsdiff/delta/merge3 | C-091…C-098、C-021 | `file_text` |
| `file_codec.*` | encoding/bom/dos2unix/utf16/base64 | C-008/009、C-099…C-106 | `fs_core` |
| `file_archive.*` | gzip/zip/tar 及解包 | C-107…C-114 | `fs_core` |
| `file_lock.*` | lock/unlock/shred/watch | C-115…C-117、C-123 | `fs_core` |
| `file_path.*` | basename…realpath/temp | C-061…C-068 | `fs_core` |

### 8.2 命令表与派发骨架

```cpp
// file_action.h —— 命令身份（不再是 64 位掩码）
enum class FileCommandId : uint16_t { none = 0, read = 1, cat = 2, /* … */ write = 12, /* … */ };

// file_action.i —— 单表，行数 = 命令数（124），锚点用 id=0
static const CommandSpec kFileCommands[] = {
    {1, "read", "cat", kGroupRead, kFlagNone, cmd_read,
     "read <file> [--offset N] [--length N] [--encoding E]", "输出文件内容"},
    /* … */
    {0, nullptr, nullptr, 0, kFlagNone, nullptr, nullptr, nullptr}, // 锚点
};

// file.cpp —— 派发
int Cfile::do_action(void* a) {
    const CommandSpec* spec = this->found_;          // deal_cmd 阶段解析
    if (!spec || !spec->handler) return kExitUsage;
    return spec->handler(*this, this->parsed_, std::cout, std::cerr);
}
```

### 8.3 与既有 `Action`/`Object` 的关系

- 保留 `Object::is_action`（`object.cpp:866`）用于**行为标志**（如 `kDestructive` 需要 `--force`），不再承载命令身份。
- `action_help` 按 `group` 分组输出；`get_action` 改为 `find_command`（哈希或有序数组 + 二分）。
- `deal_cmd` 六步协议不变，只是"取 action"变成"取命令 id + 解析通用选项"。

## 9. 分期路线（每期可独立发布）

| 期 | 命令数 | 内容 | 预估 |
| --- | ---: | --- | ---: |
| **P0 打地基** | 24 | 现有语义修复 + 统一选项/退出码/JSON 骨架 + 最高频命令（`read`/`write`/`append`/`create`/`remove`/`copy`/`move`/`rename`/`merge`/`stat`/`mkdir`/`walk`/`grep`/`grep-replace`/`sha256` 等） | 2–3 周 |
| **P1 高频补齐** | 28 | `head`/`tail`/`wc`/`od`/`tee`/`truncate`/`touch`/`chmod`/`times`/`rmdir`/`glob`/`copytree`/`rmtree`/`sync`/`cmp`/`verify`/`lock`/`readlink`/`symlink`/`normalize`/`absolute`/`realpath`/`type`/`update`/`backup`/`restore`/`tempdir`/`temp` | 3–4 周 |
| **P2 文本·元数据·编码** | 43 | `nl`/`strings`/`base64`/`sub`/`patch`/`sort`/`uniq`/`split`/`unsplit`/`tree`/`newer`/`bigger`/`empty`/`du`/`df`/`attrs`/`chown`/`chgrp`/`diffstat`/`encoding`/`bom`/`dos2unix`/`utf16`/`eol` … | 5–6 周 |
| **P3 高级与归档** | 29 | `gzip`/`zip`/`tar`/`untar`/`archive-*`/`shred`/`watch`/`batch`/`xargs`/`locate`/`bsdiff`/`bspatch`/`delta`/`merge3`/`encrypt`/`decrypt`/`sign` … | 持续 |

> 四期合计 24+28+43+29 = 124，与 §4 的优先级汇总一致；每期结束都可发布（P0 完成即解决"write 不安全、grep 缺失、无退出码"三个最痛问题）。

## 10. 测试矩阵与验收

每个命令至少 6 个场景：正常、缺参、路径不存在、无权限、超长路径、并发；读写类追加"崩溃注入"与"大文件（>4 GiB）"。

| 层 | 用例 | 工具 |
| --- | --- | --- |
| 单元 | 每个 worker 的纯函数（区间裁剪、行切分、glob 匹配、摘要） | `file2_test` / CTest |
| 契约 | `--help` 文本与 `commands.json` 一致；退出码表 | 生成器 + 黄金文件 |
| 端到端 | 124 命令 × 6 场景 | 表驱动 PowerShell/bash |
| 兼容 | 43 旧词 + `--legacy-*` 行为 | 旧脚本回归集 |
| 安全 | 路径穿越（zip 解包）、符号链接攻击、临时文件 | 专项用例 |
| 性能 | 摘要/比较/遍历吞吐 | `O-230`/`O-231` 基准 |

验收（DoD）：
1. `file --help` 能按 14 族列出 124 条，条目与 `data/commands.json` 逐字一致；
2. 每个命令都有 `--json` 与退出码用例；
3. 旧 43 词全部可用（含别名），破坏性变更只在 `--legacy-*` 下保留旧行为；
4. `python ai/file-class/tools/command_catalog.py check` 通过。

## 11. 与 300 条优化的映射

| 命令族 | 必做优化条目 |
| --- | --- |
| 读与显示 | `O-001` `O-002` `O-021` `O-188` `O-228` `O-229` |
| 写入与编辑 | `O-012` `O-034` `O-121` `O-124` `O-136` `O-166` |
| 复制/移动/删除 | `O-028` `O-220` `O-221` `O-272` `O-276` |
| 元数据与属性 | `O-061` `O-062` `O-064` `O-080` `O-103` `O-168` `O-170` |
| 目录与遍历 | `O-077` `O-080` `O-082` `O-088` `O-277` |
| 查找与过滤 | `O-030` `O-182` `O-190` `O-195` |
| 校验与摘要 | `O-141` `O-142` `O-147` `O-206` `O-210` `O-211` |
| 比较与差分 | `O-181` `O-184` `O-216` `O-219` |
| 编码与换行 | `O-103` `O-105`（编码探测/转换） |
| 锁与安全 | `O-155` `O-156` `O-166` `O-177` |
| CLI 与兼容 | `O-241` `O-242` `O-243` `O-245` `O-246` `O-247` `O-248` `O-253` `O-254` `O-258` `O-268` `O-270` `O-292` |

> 规则：**先修条目、再加命令**。例如 `sha256` 依赖 `O-206`（流式）与 `O-147`（算法选型）；`grep` 依赖 `O-190`（memmem）；`write` 依赖 `O-121`（原子写）。没修就加命令，只会把缺陷复制到更多入口。

## 12. 风险与不做的事

| # | 风险 | 缓解 |
| --- | --- | --- |
| R1 | 124 条命令导致 help/文档膨胀 | 按族分组 + `file help <族>`；`--help` 只列当前族 |
| R2 | 破坏性行为变更（`add`/`fr`/`create`） | 一版 `--legacy-*` 窗口 + CHANGELOG + 默认 dry-run |
| R3 | 64 位动作位仍被误用 | §3 三级模型 + `static_assert(sizeof(ACTION_T)==8)` + code review 检查 |
| R4 | 平台差异（chown/junction/目录 fsync） | 返回 `unsupported`（3），`--help` 标注平台 |
| R5 | 编码/归档自研质量 | 编码用系统 iconv（POSIX）/`MultiByteToWideChar`（Windows）；压缩先用 zlib，不手写 deflate |
| R6 | 命令膨胀导致测试不可维护 | 生成器产出用例骨架 + 表驱动 + 黄金输出 |
| R7 | 安全边界（zip 穿越、符号链接、临时文件） | 解包白名单 + `O_EXCL` + `--force` 才覆盖 |

**不做**：网络传输（FTP/SMTP 已有专包）、交互式分页器、文件系统挂载/格式化、shell 解释器、跨机器同步（rsync over network）。

---

**附：一页速查（可直接放进 `file --help` 头部）**

```
读取: read head tail wc nl od strings base64 base64-decode tee follow
写入: write create append add truncate touch insert replace sub patch
复制: copy copytree update backup restore cut move rename remove rmtree swap sync
合并: merge split unsplit sort uniq interleave shuffle
元数据: stat type size exist times chmod chown chgrp attrs xattr links du
目录: list tree mkdir rmdir walk glob sync-dir tempdir
路径: basename dirname ext join normalize absolute realpath temp
链接: link symlink readlink junction
查找: find grep grep-replace newer bigger empty count xargs locate
校验: checksum crc md5 sha1 sha256 sha512 blake2 verify hashtree
比较: compare different cmp diffstat bsdiff bspatch delta merge3
编码: encoding bom strip-bom dos2unix unix2dos utf16 check-encoding eol
归档: gzip gunzip zip unzip tar untar archive-list archive-extract
安全: lock unlock shred encrypt decrypt sign verify-sign df watch batch
```
