# 12 file 命令行详细帮助（CLI Reference）

> 适用版本：2026-12-30 构建（`src/file` 73 条动作：43 条旧命令 + 30 条新命令，含 File Tree 子系统）。
> 本文与代码同步：动作表、参数与默认值来自 `src/file/file_action.i`、`file.cpp::set_action_parameter`、`file.cpp::do_action`。
> 可直接运行的验证包：[`demo/`](demo/README.md)（`file.exe` + `test_file.bat`，39 项自测）。

## 0. 一分钟上手

```bat
file write a.txt hello          :: 原子写：a.txt = hello
file read a.txt                 :: 输出：hello
file append a.txt -world        :: 追加
file cat a.txt 2 5              :: 从偏移 2 取 5 字节
file head a.txt 1               :: 第一行
file sha256 a.txt               :: 打印 SHA-256
file stat a.txt                 :: 类型/大小/时间/inode
file mkdir out\logs -p          :: 递归建目录（幂等）
file walk out                   :: 递归列路径
file tree . --depth 2 --attrs   :: 文件树（带属性）
file ftree check . --live       :: 文件树一致性校验
```

完整命令表：不带参数运行 `file`，或运行 `demo\test_file.bat struct`。

## 1. 调用约定

### 1.1 可执行文件

| 构建 | 路径 | 说明 |
| --- | --- | --- |
| 完整工程 | `winIwant\file\x64\<Config>\file.exe` | VS2022 构建，含全部旧命令的真实实现 |
| 验证包（本机可跑） | `doc\file\file-class\demo\file.exe` | 真实 `src/file` + 旧依赖桩，29 条新命令完整可用 |

### 1.2 参数位置（固定契约）

```
file <action> <param1> [param2] [param3] ...
       ↑        ↑
     argv[1]  argv[2] = 主参数（文件名 / 目录名 / 路径）
```

| 位置 | 含义 | 备注 |
| --- | --- | --- |
| `argv[0]` | 程序名（或上层派发词） | 被 `Object::dispatch_cmd` 调用时会前移 |
| `argv[1]` | **动作词** | 小写、区分大小写；不认识时打印动作表 |
| `argv[2]` | **主参数** | 文件名/目录名；`list/walk/tree/du/glob` 可省略（默认 `.`） |
| `argv[3+]` | 次参数 | 偏移、长度、模式、模式串、输出名等 |
| `silent` | 开关词（可出现在任意位置） | 抑制部分回显/诊断，见 1.4 |

### 1.3 关于 `silent`

```bat
file exist a.txt silent     :: 不打印 is_exist=1，退出码仍为 1
```

`silent` 由 `Object::get_cmd` 从命令行**任意位置**扫描，命中即置 `silent=1`；
它只抑制**诊断/回显**（`is_exist`、`f_size`、`checksum`、`crc`、`cut` 的回显、新命令的统一错误文本），
**不抑制数据输出**（`read/head/wc/od/grep/stat/...` 照常输出）。

### 1.4 参数风格：旧命令位置参数，File Tree 命令使用长选项

旧命令坚持**位置参数**（`--offset`/`-n` 这类不识别）：

```bat
file cat a.txt 2 5 hex_offset      :: 不是 file cat a.txt --offset 2 --length 5
file mkdir d1\d2 -p                :: -p 必须出现在 argv[3]
file cut a.txt 0 100 out.bin       :: start size out 按位置
```

File Tree 子系统（`file tree` / `file ftree`）在位置参数之外显式解析长选项：`--depth N`、`--limit N`、`--follow`、`--no-hidden`、`--attrs`、`--json`、`--sort ...`、`--type ...`、`--min-size/--max-size`、`--ignore-case`、`--recursive`、`--parents`、`--live`、`--help`；选项可出现在位置参数前后，未知选项报错。不支持 `--opt=value`、短选项合并；`--` 终止符可用（其后的参数一律视为位置参数，用于以 `-` 开头的名字）。`silent` 仍由 `get_cmd` 在任意位置识别。

### 1.5 平台差异

| 能力 | Windows | POSIX |
| --- | --- | --- |
| 权限 `chmod` | 只映射"只读"位（0200 有=可写） | 完整 `mode_t`（`0644`/`u+x` 不支持，仅八进制） |
| 属主 `chown` | 不支持（本版无此命令） | 库函数存在，本版未暴露 CLI |
| 类型 `type` | `regular/directory/symlink/junction` | `regular/directory/symlink/other` |
| 时间 | `FILETIME` 转 Unix 秒 | `time_t` 秒 |
| 链接遍历 | junction/符号链接只列不递归（tree 标 `@`） | 符号链接目录不递归 |
| 换行 | 输出 `\r\n`（CRT 文本模式） | 输出 `\n` |

## 2. 输出、错误与退出码

### 2.1 输出通道

- 数据与绝大多数错误都写 **stdout**（历史实现如此），`stderr` 仅用于少量运行期告警。
- File Tree 命令把**数据写 stdout、构建/选项诊断写 stderr**（`silent` 抑制 stderr），便于 `file tree ... > tree.txt` 保持纯净。
- `tree` 无选项时节点按名称排序；根路径的尾斜杠/`/.` 归一后快照哈希一致（`ftree hash dir`、`dir/`、`dir/.`、`cd dir && ftree hash .` 相同）。`--follow` 下根链接无法跟随时按 root 失败退出 1。
- 因此脚本里建议同时重定向：`file stat x > out.txt 2>&1`。

### 2.2 退出码总表

| 码 | 含义 | 出现在 |
| ---: | --- | --- |
| 0 | 成功 | 全部命令 |
| 1 | 失败（通用） | 参数非法、文件不存在、I/O 错误、`grep` 未命中、`verify` 不匹配、`cmp` 不同、`compare` 不同 |
| 2..255 | **结果值**（旧命令遗留） | `size`=字节数、`cut/copy`=写入字节数、`walk/glob/tree`=条目数 |

进程退出码只有 8 位：**结果值 >255 会取模**（300 字节文件 `size` 退出码为 44）。
需要精确结果时**读 stdout**，不要读退出码。

### 2.3 三个必须记住的旧命令陷阱

| 命令 | 陷阱 | 正确姿势 |
| --- | --- | --- |
| `exist a.txt` | 存在 → 退出码 **1**；不存在 → 0（与 shell 习惯相反） | 读输出 `is_exist=1`，或 `if not errorlevel 1` 判"不存在" |
| `size a.txt` | 退出码是字节数，且 stdout 会打印 `a.txt size=N` | 解析 `size=` 后面的数字 |
| `copy/cut/walk/glob/tree` | 退出码是**字节数/条目数** | 只判 `==0` 表示"没有产出"会误判 |

新命令统一：成功 0、失败 1（程序出口已把负值 `-1` 映射成 `1`）。

### 2.4 错误文本

```text
Error:can not open the x.txt file.          :: head/tail/wc/od/sha256 等
Error:can not open the x.txt file.          :: grep
Error:can not open file.                    :: cmp
Error: mode must be octal 0..07777:abc      :: chmod 参数非法
Error: truncate size must not be negative:-1
Error: truncate size is too large:9223372036854775807
Error: offset must be a non-negative integer:-5
Error: start out of file size               :: cat 的 start 越界
Error: start out of target file size        :: swap 的 start 越界
Error: time out of range 0..253402300799:<值>
Error:too many path components              :: normalize 超过 255 段
Error:command failed on missing.txt         :: stat/type/times/du/mkdir/... 的统一失败文本（tree 已改为精确错误）
Error: stat 'missing': errno 2: No such file or directory   :: tree/ftree 构建错误（stderr）
Error: unknown option: --bogus              :: tree/ftree 未知选项（stderr）
Error: refusing to remove the tree root     :: ftree remove 根/越界拒绝
Error:unknown action:unknowncmd             :: 未知动作（随后打印 73 条动作表）
```

## 3. 命令详解

> 约定：`<必填>`、`[可选]`；所有示例都在 2026-11-28 构建上实测。

### 3.1 读取与显示

#### `read` — 读取整个文件

```bat
file read <file>
```

- 等价于 `cat` 的默认参数：从 0 到文件尾、按字符串输出。
- **注意**：`read` 不接受区间参数（多给的参数被忽略）；要区间请用 `cat`。
- 输出：文件原始字节到 stdout；退出码 0（成功）/1（打不开）。

```bat
> file read a.txt
hello-cli
```

#### `cat` — 按区间/格式输出

```bat
file cat <file> [start] [size] [DisplayType]
```

| 参数 | 默认 | 说明 |
| --- | --- | --- |
| `start` | 0 | 字节偏移，支持 `0x` 前缀 |
| `size` | -1 | 字节数；-1=到文件尾；越界自动裁剪 |
| `DisplayType` | `string` | `string` / `hex` / `hex_offset`（大小写敏感） |

- 输出：区间内容；`hex` 为 `61 62 ` 形式，`hex_offset` 带地址与 ASCII 列。
- 退出码：0/1。`start > 文件大小` 返回 1。

```bat
> file cat note.txt 2 5
llo-c
```

#### `head` — 前 N 行

```bat
file head <file> [lines]
```

- 默认 10 行；`lines=0` 输出空；负数/非数字报错并返回 1。
- 流式读取，不整文件载入。

```bat
> file head lines.txt 2
l1
l2
```

#### `tail` — 后 N 行

```bat
file tail <file> [lines]
```

- 默认 10 行；从文件尾按 64 KiB 块反向扫描，不整文件载入。
- 兼容末尾无换行；`lines=0` 输出空。

```bat
> file tail lines.txt 2
l4
l5
```

#### `wc` — 行/词/字节统计

```bat
file wc <file>
```

- 输出格式：`<lines> <words> <bytes> <file>`；词以空白分隔。
- 退出码 0/1。

```bat
> file wc lines.txt
5 5 15 lines.txt
```

#### `od` — 十六进制转储

```bat
file od <file> [offset] [length]
```

- 默认 `offset=0`、`length=到文件尾`；每行 16 字节，左侧 8 位十六进制地址。
- `offset` 必须 ≥0；`length=-1` 表示到文件尾；其他负值报错。
- 64 位偏移（Windows 用 `_fseeki64`）。

```bat
> file od abc.txt 0 4
00000000 61 62 63                                         |abc|
```

#### `grep` — 内容匹配（只读）

```bat
file grep <file> <pattern>
```

- 按**字节**匹配（二进制安全），命中行输出 `<行号>:<整行>`，行号从 1 开始。
- 不写文件；失败（未命中）退出码 1，命中 0，打不开 1。
- `pattern` 为字面量，不是正则。

```bat
> file grep lines.txt l3
3:l3
> file grep lines.txt zzz
(无输出，退出码 1)
```

### 3.2 写入与内容编辑

#### `write` — 原子覆盖写

```bat
file write <file> <text>
```

- 同目录临时文件 → `fflush` → `_commit`/`fsync` → 原子 `rename`；失败清理临时文件。
- `text` 是**一个参数**：含空格需加引号；不自动追加换行。
- 目标不存在则创建；存在则替换；退出码 0/1。

```bat
> file write note.txt hello-cli
(无输出，退出码 0)
```

#### `append` — 追加

```bat
file append <file> <text>
```

- 以 `out|app` 打开：不存在则创建；不自动加换行；退出码 0/1。

#### `truncate` — 截断/扩展

```bat
file truncate <file> <size>
```

- `size` 支持十进制与 `0x`；负数被拒绝；`0` 清空文件。
- 扩展时按系统语义补零（可能稀疏）。退出码 0/1。

#### `touch` — 创建/刷新时间

```bat
file touch <file>
```

- 不存在则创建空文件；存在则把 **访问时间与修改时间** 置为当前（Windows 显式 `SetFileTime`）。
- 退出码 0/1。

#### `insert` / `ins`、`replace` / `rp` — 旧的内容编辑命令

| 命令 | 参数（帮助表原文） |
| --- | --- |
| `insert` | `<input_file> <output_file> <insert_data> <F:file\|S:string> <offset/line/find> <L/O/B/A>` |
| `replace` | `<in> <out> <find> <replace> <S:string\|F:file\|L:line> [end_find] [1/0]` |

- 二者委托仓库既有 `Cinsert` / `Creplace`，参数全部位置传递。
- **当前验证包（demo）中这两个模块是桩**，只验证派发；真实行为以完整工程构建为准。

### 3.3 复制、移动、删除、交换

#### `copy` / `cp` — 复制

```bat
file copy <src> [dst]
```

- 默认 `dst = cfile.out`（会静默覆盖同名文件）。实现为 `cut(src, 0, -1, dst)`。
- 退出码：**写入字节数**（旧语义）。

```bat
> file copy abc.txt b.txt
cut file:abc.txt from=0x00000000 size=to_end out=b.txt
(退出码=3)
```

#### `cut` — 取一段另存

```bat
file cut <src> [start] [size] [out]
```

- 默认 `start=0`、`size=-1`（到文件尾）、`out=cfile.out`。
- 退出码：写入字节数；参数/文件错误返回 1。

```bat
> file cut abc.txt 0 2 part.bin
cut file:abc.txt from=0x00000000 size=0x00000002 out=part.bin
(退出码=2)
```

#### `move` / `mv`、`rename` / `rn` — 改名/移动

```bat
file rename <old> [new]
```

- `new` 默认 `cfile.out`；同卷原子改名；**跨卷/跨设备会失败并返回 1**（本版没有复制+删除回退，需先用 `copy` 再 `remove`）。
- 退出码 0/1。

#### `remove` / `rm` / `delete` / `del` — 删除

```bat
file remove <file>
```

- 只删文件/空目录项，不支持递归；失败打印 `Error deleting file :x`，退出码 1。

#### `swap` — 把源覆盖到目标区间

```bat
file swap <src> <target> <start> <size> [out]
```

- `size=-1` 表示整份 src；`start+size` 超过 target 时自动裁剪；`out` 默认 `out_file`。
- 输出写入 out（target 原件不改）。退出码 0/1。

```bat
> file swap src.txt target.txt 3 -1 swapped.txt
(无输出，退出码 0；swapped.txt = target 前 3 字节 + src + target 剩余)
```

### 3.4 合并

#### `merge` / `+` — 顺序拼接

```bat
file merge <file1> [file2 ...] <output>
```

- **输出文件在最后**；先写同目录临时文件，成功后原子替换。
- 无 shell 参与：文件名含空格、`&`、`|` 不会注入；输出同时是输入也安全。
- 退出码 0/1。

```bat
> file merge "in one.txt" "in two.txt" merged.txt
(无输出，退出码 0)
```

### 3.5 元数据

#### `stat` — 完整元数据

```bat
file stat <path>
```

- Windows 输出：`name/type/size/attr/mtime/atime/ctime/inode/links`（时间为 Unix 秒 + 本地时间）。
- POSIX 输出：`name/type/size/mode/uid/gid/inode/links/mtime/atime/ctime`。
- 失败（不存在等）打印 `Error:command failed on X`，退出码 1。

```bat
> file stat note.txt
name=note.txt
type=regular
size=14
attr=0x00000020
mtime=1795871675 (2026-11-28 21:14:35)
atime=1795871675 (2026-11-28 21:14:35)
ctime=1795871674 (2026-11-28 21:14:34)
inode=9288674231670663
links=1
```

#### `type` — 类型判定

```bat
file type <path>
```

- 输出：`regular` / `directory` / `symlink` / `junction`（Windows） / `other`（POSIX 特殊文件）。
- 不跟随符号链接（POSIX 用 `lstat`）。退出码 0/1。

#### `times` — 读取/设置时间

```bat
file times <path> [unixtime]
```

- 不带时间：打印 mtime/atime/ctime（Unix 秒 + 本地时间）。
- 带时间（≥0）：设置修改时间；**打印的是设置前的值**；平台语义见 1.5。
- 负数报错。退出码 0/1。

#### `chmod` — 权限

```bat
file chmod <path> <octal-mode>
```

- `mode` 必须为八进制（`644`、`0644`、`755`），范围 `0..07777`；非法值报错并退出 1。
- Windows 只映射只读位；POSIX 完整权限。

#### `du` — 目录占用

```bat
file du [dir]
```

- 默认 `.`；递归累加**普通文件**字节数，不跟随 junction/符号链接目录，跳过过深路径。
- 输出：`du=<字节数>\t<目录>`；扫描失败退出 1。

```bat
> file du .
du=23    .
```

#### `size` — 文件大小（旧）

```bat
file size <file>
```

- stdout：`<file> size=<N>`；**退出码 = N mod 256**（见 2.3）。

#### `exist` — 存在性（旧）

```bat
file exist <path>
```

- stdout：`is_exist=1/0`；**退出码：存在=1，不存在=0**。

### 3.6 目录与遍历

#### `list` / `ls` / `dir` / `ll` — 列目录（旧）

```bat
file list [dir] [term]
```

- 默认 `dir="."`；`term` 为名字过滤（旧实现按子串/通配，具体由 `Cpath` 决定）。
- 递归列举由 `Cpath::list(..., recursive=1)` 完成。
- **demo 构建中 `Cpath` 是桩**，只验证参数与派发；真实输出以完整工程为准。

#### `find` / `fd` — 按名字查找（旧）

```bat
file find <dir> [term]
```

- 与 `list` 同一实现（打印 `dir=...` 后列举）；`term` 省略时打印 `dir=<dir>\`。

#### `mkdir` — 建目录

```bat
file mkdir <dir> [-p]
```

- `-p` 必须是第三个参数：逐级创建，**已存在视为成功**（幂等）。
- 无 `-p` 时父目录必须存在；失败打印 `Error:command failed on X`，退出 1。

```bat
> file mkdir d1\d2 -p
(退出码 0；再次执行仍为 0)
```

#### `rmdir` — 删空目录

```bat
file rmdir <dir>
```

- 只能删空目录；非空失败，退出 1。

#### `walk` — 递归路径清单

```bat
file walk [dir]
```

- 默认 `.`；每行一个路径；不跟随 junction/符号链接目录，深度上限 128。
- 退出码：**条目数**（旧语义）。

#### `tree` — 文件树展示（File Tree 子系统）

```bat
file tree [dir] [--depth N] [--limit N] [--follow] [--no-hidden] [--attrs] [--json] [--sort name|size|mtime|none]
```

- 默认 `.`；目录带 `/`，链接/junction 带 `@`；缩进 2 空格；无选项时保持旧输出形态（节点按名称排序，确定性）。
- 退出码 = 后代条目数（>INT_MAX 截断）；构建/选项错误写 stderr，退出 1。旧命令的 `Error:command failed on ...` 统一文本不再用于 `tree`。
- `--depth 0` 只输出根；`--limit N` 超限后树被标记 `truncated` 并在 stderr 报 `limit` 错误；`--follow` 防环（`cycle` 标志）；`--attrs` 追加 `[kind=... size=... mode=... mtime=... target=...]`；`--json` 输出完整 JSON（root/options/stats/hash/errors/tree）。
- 完整语义/限制见 [`15-file-tree.md`](15-file-tree.md)。

#### `glob` — 单层通配

```bat
file glob [dir] [pattern]
```

- 默认 `dir="."`、`pattern="*"`；仅 `*`、`?` 两个通配符（不支持 `[]`）。
- 退出码：**命中条目数**。

#### `ftree` — 文件树查询、校验与管理

```bat
file ftree <command> <dir> [args] [options]
```

| 命令 | 语法 | 说明 |
| --- | --- | --- |
| `tree` | `ftree tree <dir> [options]` | 与 `tree` 同样的树输出；成功退出 0 |
| `stat` | `ftree stat <dir> [options]` | 统计：entries/files/directories/symlinks/others/bytes/blocks/max_depth/errors/truncated/hash；`--json` |
| `find` | `ftree find <dir> [pattern] [--type f\|d\|l] [--min-size N] [--max-size N] [--ignore-case] [--json]` | 按名称通配与属性过滤，输出完整路径（缺省 pattern `*`；不匹配根） |
| `lca` | `ftree lca <dir> <path1> <path2> [--json]` | 最近公共祖先、距离、深度 |
| `hash` | `ftree hash <dir> [--json]` | 确定性快照哈希（名称/类型/大小/权限/mtime/链接目标） |
| `check` | `ftree check <dir> [--live] [--json]` | 内部不变量 + 可选实时对比；`tree_check=ok`/`fail`；失败退出 1 |
| `mkdir` | `ftree mkdir <dir> <rel> [--parents]` | 建目录（根内相对路径；拒绝 `..`/符号链接中间件） |
| `touch` | `ftree touch <dir> <rel>` | 创建/更新时间（拒绝目录/链接） |
| `remove` | `ftree remove <dir> <rel> [--recursive]` | 删文件/链接/空目录；递归不跟随链接；拒绝根 |
| `rename` | `ftree rename <dir> <rel> <newpath>` | 根内移动/改名（`newpath` 相对根）；不覆盖 |
| `chmod` | `ftree chmod <dir> <rel> <mode>` | 八进制 0..07777；拒绝链接 |
| `times` | `ftree times <dir> <rel> <time>` | 设置 mtime（0..253402300799）；拒绝链接 |

- 通用选项与 `tree` 相同（`--depth/--limit/--follow/--no-hidden/--attrs/--json/--sort`），另支持 `--type/--min-size/--max-size/--ignore-case/--recursive/--parents/--live/--help`；每个子命令仅接受适用选项；`--` 之后一律按位置参数解析。
- 写类操作（`mkdir/touch/remove/rename/chmod/times`）在 POSIX 上使用 `openat(O_NOFOLLOW)` 逐段解析 + `*at` 系统调用，拒绝 `..`/绝对路径/根/符号链接中间件；递归删除不跟随链接；`rename` 不覆盖已有目标（Linux `renameat2(RENAME_NOREPLACE)`）。
- `ftree` 成功退出 0，参数/操作/`check` 失败退出 1；管理操作成功行：`ftree_op=ok op=<cmd> path=<rel> entries=<n>`。
- 详细设计与安全边界见 [`15-file-tree.md`](15-file-tree.md)。

### 3.7 校验与比较

#### `sha256` — 流式 SHA-256

```bat
file sha256 <file>
```

- 输出：`<hex>  <file>`（两个空格，兼容 `sha256sum` 习惯）；1 MiB 分块，内存 O(1)。
- 退出码 0/1。

```bat
> file sha256 abc.txt
ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad  abc.txt
```

#### `verify` — 与期望摘要比对

```bat
file verify <file> <64-hex>
```

- 长度必须 64（大小写均可）；匹配输出 `verify=OK` 退出 0，否则 `verify=FAIL` 退出 1。

```bat
> file verify abc.txt ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad
verify=OK
> file verify abc.txt 00
verify=FAIL (expect 2 hex chars)
expect=00
```

#### `cmp` — 字节级首差

```bat
file cmp <file1> <file2>
```

- 相同输出 `same` 退出 0；不同输出 `differ at <偏移> (0xNN vs 0xMM)` 退出 1；
- 文件大小不同会在末尾报 `differ at <位置> (size)`；1 MiB 分块比较。

#### `checksum` / `chksum` — 字节和

```bat
file checksum <file>
```

- 64 位累加，输出 `check_sum=0x%016llX`；退出码 0/1（不再把结果当返回值）。

```bat
> file checksum abc.txt
check_sum=0x0000000000000126
```

#### `crc` — CRC 摘要（旧）

```bat
file crc <file> [func]
```

- 默认 `crc32`，可用 `crc8/crc16_*/crc32_mpeg_2` 等（见 `Ccrc`）；输出 `check_crc=0x%08X`。
- **demo 构建为桩**。

#### `md5` — MD5（旧，建议改用 sha256）

```bat
file md5 <file> [before] [after]
```

- 输出摘要并可选前后缀打印；**demo 构建为桩**。

#### `compare` / `fc` — 内容是否相等（旧）

```bat
file compare <file1> <file2>
```

- 会先打印两侧 `size=`（`f_size` 的回显），再打印 `file : a == b` 或 `!=`。
- 退出码：0 相等、1 不等、错误返回 1。**文件缺失/不可读会报 `Error occur when compare file`，不再误判为相等。**

```bat
> file compare abc.txt note.txt
abc.txt size=3
note.txt size=5
file : abc.txt != note.txt
```

#### `different` / `diff` — 行级差分（旧）

```bat
file different <file1> <file2> [diff-log]
```

- 默认日志 `diff.log`；实现为 `Ctext_line` 行差分。
- **demo 构建为桩**；真实输出格式见 `03` 篇与 `O-184`。

### 3.8 路径与名称

#### `basename` / `dirname` / `ext`

```bat
file basename <path>
file dirname  <path>
file ext      <path>
```

- `basename` 取最后一段；`dirname` 取目录部分（无分隔符时为 `.`）；`ext` 输出不带点的扩展名（无则空行）。
- 均为纯字符串处理，不访问磁盘；退出码 0。

#### `join` — 拼接

```bat
file join <dir> <name>
```

- 目录已有分隔符则不重复添加；Windows 用 `\`，POSIX 用 `/`。

#### `normalize` — 归一化

```bat
file normalize <path>
```

- 消去 `.`、`..`、重复分隔符；保留盘符；输出使用平台分隔符。
- 已知限制：UNC 前导双分隔符会被归一为单个（待修）。

#### `realpath` — 绝对路径

```bat
file realpath <path>
```

- POSIX：`realpath()`；Windows：`GetFullPathName` + `GetFinalPathNameByHandle`（解析链接）。
- 输出绝对路径；失败退出 1。

```bat
> file realpath abc.txt
C:\Users\PC\AppData\Local\Temp\cli-doc-93c5ae\abc.txt
```

#### `temp` — 临时名

```bat
file temp <path>
```

- 生成同目录临时文件名（含 pid 与自增序号），**只打印、不创建**。
- 输出如 `abc.txt.tmp.24124.1`。

## 4. 旧命令兼容与陷阱（43 条）

| 命令 | 行为 | 注意 |
| --- | --- | --- |
| `add` | **仍是 create/清空**（不是追加） | 需要追加用 `append`；`add` 会清空已有文件 |
| `create` | 创建/清空 | 无"仅创建不覆盖"语义 |
| `exist` | 存在=1，不存在=0 | 退出码与 shell 习惯相反 |
| `size` | 字节数即退出码 | >255 取模；以 stdout 为准 |
| `cut`/`copy` | 退出码=写入字节数 | `copy` 缺省输出 `cfile.out` 会覆盖 |
| `walk`/`glob`/`tree` | 退出码=条目数 | 空目录返回 0，与非空"成功"难区分 |
| `merge` | 输出在最后 | 旧版曾用 `system()`；现已去 shell |
| `swap` | 输出到 out，原 target 不变 | `size=-1` 为整份 src |
| `find`/`list`/`fr` | 依赖 `Cpath` | demo 构建为桩；`fr` 会写文件（真实工程） |
| `replace`/`insert` | 依赖 `Creplace`/`Cinsert` | demo 构建为桩 |
| `crc`/`md5`/`different` | 依赖各自模块 | demo 构建为桩 |
| `silent` | 任意位置开关 | 只抑制部分回显，不抑制数据 |

## 5. 典型用法脚本

### 5.1 写日志并按大小切分

```bat
file append app.log "[2026-11-28 21:00] service started"
file size app.log
file cut app.log 0 1048576 part001.log
```

### 5.2 原子替换配置并留备份

```bat
file copy config.ini config.bak
file write config.ini "[main]"
file append config.ini "port=8080"
file verify config.ini <64-hex>
```

> 本 CLI 的 `write/append` **不会自动加换行**，需要换行时请用支持换行的编辑器/脚本生成，或分多次写。

### 5.3 目录清单 + 摘要

```bat
file walk src > list.txt
file sha256 src\main.cpp > main.sha256
file verify src\main.cpp <64-hex>
```

### 5.4 目录树与空间

```bat
file tree . > tree.txt
file du .
```

## 6. 故障排查

| 现象 | 原因 | 处理 |
| --- | --- | --- |
| 无输出且退出 1 | 文件不存在/参数非法 | 看是否有 `Error:`；`silent` 会隐藏部分提示 |
| `if errorlevel 1` 判不到失败 | 旧命令返回 `-1` 或结果值 | 新版已映射负值为 1；旧命令看 stdout |
| 输出中文/路径乱码 | cmd 代码页与 UTF-8 不一致 | 先 `chcp 65001`，或把输出重定向到文件再按 UTF-8 读取（本 CLI 没有 `--` 选项） |
| `list` 只打印 `stub:Cpath::list` | demo 构建用桩 | 用完整工程构建的 `file.exe` |
| `size` 退出码不对 | 结果值 >255 取模 | 解析 stdout |
| `mkdir -p` 报错 | 旧版本非幂等 | 本版已修，重复执行为 0 |

## 7. 安全、健壮性与已知限制

### 7.1 已做的加固

| 项 | 做法 |
| --- | --- |
| 原子写临时文件 | 同目录独占创建：POSIX `open(O_CREAT\|O_EXCL,0600)`、Windows `CreateFileA(CREATE_NEW)`；名字冲突自动重试（最多 1000 次），**不会跟随他人预置的链接/文件** |
| 落盘 | 写临时文件后 `fflush` → `_commit`/`fsync` → 才 `rename`；失败清理临时文件 |
| 无 shell | `merge` 等全部自己流式复制，不调用 `system()`/`popen()`，文件名含 `& | > ^` 也不注入 |
| 参数范围 | `truncate ≤ 2^63-1`；`times ∈ [0, 253402300799]`；`chmod ∈ 0..07777`；`offset ≥ 0`、`length ≥ -1`；`normalize` ≤255 段且 ≤4096 字节 |
| 整数宽度 | 文件偏移/长度用 `size_t`（Windows 上 `long` 是 32 位，已全部避开）；`fseek/ftell` 用 64 位版本 |
| 写结果校验 | `fwrite` 返回不足即报错，不会“短写当成功” |
| 递归/链接 | 目录递归深度上限 128；junction、符号链接目录只列不跟入（`tree` 标 `@`） |
| 内存上限 | `grep` 单行显示缓冲上限 1 MiB（超出截断并加 `...`）；其余命令按 64 KiB–1 MiB 分块 |
| 缺失文件 | `compare/different` 等不再把“两个读不到的文件”判为相等 |

### 7.2 仍然存在的限制（有意保留/待做）

1. **输出目标会跟随符号链接**：`cut/copy/merge/swap` 的目标若是指向别处的链接，写入会落到链接目标（与 POSIX `cp` 默认行为一致）。要高安全地用 `write`（原子替换，不跟随）。
2. **UNC 归一化**：`normalize` 会把 `\\server\share` 的前导双分隔符归一成单个，尚未保留 UNC 语义。
3. **Windows 窄字符路径**：新命令使用 ANSI Win32 API，超长路径（`\\?\`）与非当前代码页字符可能失败；失败会明确报错，不会静默写错。
4. **32 位 `time_t` 平台**：`times` 的可用范围受平台 `time_t` 限制（64 位平台为 1970–9999）。
5. **符号链接竞态**：`is_exist`/`stat` 与后续操作之间仍存在 TOCTOU 窗口（属既有设计，见 `O-064`）；原子写只保证“写”这一步。

## 附录 A 动作总表（73 条，按枚举值排序）

> 由 `ai/file-class/tools/gen_cli_tables.py` 从 `src/file/file_action.h` + `file_action.i` 直接生成，改代码后重跑即可同步。

| # | 命令 | 参数（帮助表原文） | 类型 |
| ---: | --- | --- | --- |
| 1 | `read` | `read <FileName>` | 旧 |
| 2 | `cat` | `cat  <FileName> [start] [size] [DisplayType={string,hex,hex_offset}]` | 旧 |
| 3 | `cut` | `cut  <FileName> [start] [size] [outfilename]` | 旧 |
| 4 | `copy` | `copy <FileName> [outfilename]` | 旧 |
| 5 | `cp` | `cp   <FileName> [outfilename]` | 旧 |
| 6 | `create` | `create <FileName>` | 旧 |
| 7 | `add` | `add   <FileName>` | 旧 |
| 8 | `remove` | `remove <FileName>` | 旧 |
| 9 | `rm` | `rm   <FileName>` | 旧 |
| 10 | `delete` | `delete <FileName>` | 旧 |
| 11 | `del` | `del   <FileName>` | 旧 |
| 12 | `rename` | `rename <OldFileName> [NewFileName]` | 旧 |
| 13 | `rn` | `rn   <OldFileName> [NewFileName]` | 旧 |
| 14 | `move` | `move   <OldFileName> [NewFileName]` | 旧 |
| 15 | `mv` | `mv   <OldFileName> [NewFileName]` | 旧 |
| 16 | `exist` | `exist <FileName>` | 旧 |
| 17 | `ex` | `ex   <FileName>` | 旧 |
| 18 | `size` | `size <FileName>` | 旧 |
| 19 | `sz` | `sz   <FileName>` | 旧 |
| 20 | `merge` | `merge file[1] ... file[n] OutputFilename` | 旧 |
| 21 | `+` | `+ file[1] ... file[n] OutputFilename` | 旧 |
| 22 | `replace` | `replace   <InFileName> <OutFileName> <find> <replace> <type=S:string or F:file> [end_find] [1/0 1:replace_end 0:no replace]` | 旧 |
| 23 | `rp` | `rp   <InFileName> <OutFileName> <find> <replace> <type=S:string or F:file or L:line> [end_find] [1/0 1:replace_end 0:no replace]` | 旧 |
| 24 | `compare` | `compare   <FileName1> <FileName2>` | 旧 |
| 25 | `fc` | `fc  <FileName1> <FileName2>` | 旧 |
| 26 | `insert` | `insert   <input_file> <output_file> <instert_data> <data_type:F:file S:string> <offset/linue_number/find_data> <L:linue_number O:insert_offset B:find_data Before A:find_data after>` | 旧 |
| 27 | `ins` | `ins  <input_file> <output_file> <instert_data> <data_type:F:file S:string> <offset/linue_number/find_data> <L:linue_number O:insert_offset B:find_data Before A:find_data after>` | 旧 |
| 28 | `checksum` | `checksum   <FileName>` | 旧 |
| 29 | `chksum` | `chksum  <FileName>` | 旧 |
| 30 | `crc` | `crc   <FileName> [math]` | 旧 |
| 31 | `md5` | `md5   <FileName> [before_print] [after_print]` | 旧 |
| 32 | `find` | `find <dir> <term>` | 旧 |
| 33 | `fd` | `fd <dir> <term>` | 旧 |
| 34 | `find_relpace` | `find_relpace <dir> <term> <find_string> <target_strring>` | 旧 |
| 35 | `fr` | `fr <dir> <term> <find_string> <target_strring>` | 旧 |
| 36 | `list` | `list <dir> <term>` | 旧 |
| 37 | `ls` | `ls <dir> <term>` | 旧 |
| 38 | `dir` | `dir <dir> <term>` | 旧 |
| 39 | `ll` | `ll <dir> <term>` | 旧 |
| 40 | `different` | `different   <FileName1> <FileName2>` | 旧 |
| 41 | `diff` | `diff  <FileName1> <FileName2>` | 旧 |
| 42 | `swap` | `swap   <source_file> <target_file> <start_offset> <size> [out_file]` | 旧 |
| 43 | `sw` | `sw     <source_file> <target_file> <start_offset> <size> [out_file]` | 旧 |
| 44 | `write` | `write <FileName> <Text>` | 新 |
| 45 | `append` | `append <FileName> <Text>` | 新 |
| 46 | `truncate` | `truncate <FileName> <Size>` | 新 |
| 47 | `touch` | `touch <FileName>` | 新 |
| 48 | `stat` | `stat <Path>` | 新 |
| 49 | `type` | `type <Path>` | 新 |
| 50 | `times` | `times <Path> [UnixTime]` | 新 |
| 51 | `chmod` | `chmod <Path> <Mode>` | 新 |
| 52 | `head` | `head <FileName> [Lines]` | 新 |
| 53 | `tail` | `tail <FileName> [Lines]` | 新 |
| 54 | `wc` | `wc <FileName>` | 新 |
| 55 | `od` | `od <FileName> [Offset] [Length]` | 新 |
| 56 | `grep` | `grep <FileName> <Pattern>` | 新 |
| 57 | `mkdir` | `mkdir <DirName> [-p]` | 新 |
| 58 | `rmdir` | `rmdir <DirName>` | 新 |
| 59 | `walk` | `walk <DirName>` | 新 |
| 60 | `tree` | `tree <DirName> [--depth N] [--follow] [--no-hidden] [--attrs] [--json] [--sort name\|size\|mtime\|none] [--limit N]` | 新 |
| 61 | `glob` | `glob <DirName> <Pattern>` | 新 |
| 62 | `sha256` | `sha256 <FileName>` | 新 |
| 63 | `verify` | `verify <FileName> <Hex>` | 新 |
| 64 | `cmp` | `cmp <FileName1> <FileName2>` | 新 |
| 65 | `realpath` | `realpath <Path>` | 新 |
| 66 | `normalize` | `normalize <Path>` | 新 |
| 67 | `basename` | `basename <Path>` | 新 |
| 68 | `dirname` | `dirname <Path>` | 新 |
| 69 | `ext` | `ext <Path>` | 新 |
| 70 | `join` | `join <DirName> <Name>` | 新 |
| 71 | `temp` | `temp <Path>` | 新 |
| 72 | `du` | `du <DirName>` | 新 |
| 73 | `ftree` | `ftree <command> <dir> [args] [options]`（tree/stat/find/lca/hash/check/mkdir/touch/remove/rename/chmod/times） | 新（File Tree） |

## 附录 B 默认值速查

| 命令 | 默认值 |
| --- | --- |
| `cat` | start=0，size=-1（到 EOF），DisplayType=`string` |
| `cut` | start=0，size=-1，out=`cfile.out` |
| `copy`/`cp` | out=`cfile.out`（CLI；API 层默认 `out_file`） |
| `rename`/`rn`/`move`/`mv` | new=`cfile.out`（CLI） |
| `swap` | start=0，size=-1，out=`out_file` |
| `head`/`tail` | lines=10 |
| `od` | offset=0，length=到 EOF，每行 16 字节 |
| `truncate` | 无默认（必须给 size） |
| `times` | 无参数=只读；给时间=设置 mtime |
| `list`/`walk`/`tree`/`du`/`glob` | dir=`.` |
| `glob` | pattern=`*` |
| `different` | diff log=`diff.log` |
| `write`/`append`/`grep`/`verify`/`join` | 次参数必填，无默认 |

## 附录 C 当前 demo 构建的桩命令

`list` `ls` `dir` `ll` `find` `fd` `find_relpace` `fr` `replace` `rp` `insert` `ins` `crc` `md5` `different` `diff`

这些命令只验证**参数解析与派发**，真实行为需用 `winIwant` 完整工程构建的 `file.exe`。
其余命令（含 29 条新命令）都是真实 `src/file` 代码。

## 附录 D 相关文档

| 文档 | 内容 |
| --- | --- |
| [`03-cli-mechanics.md`](03-cli-mechanics.md) | 调用链、六步协议、43 条旧命令逐条参数表 |
| [`02-cfile-api-reference.md`](02-cfile-api-reference.md) | 每个成员函数的前置条件/副作用/返回值 |
| [`11-implementation-log.md`](11-implementation-log.md) | 29 条命令与两轮修复的实现记录 |
| [`demo/README.md`](demo/README.md) | 可直接运行的 `file.exe` + `test_file.bat` |
