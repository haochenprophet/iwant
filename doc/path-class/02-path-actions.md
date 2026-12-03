# 02 — path 路径动作（增/删/查/改/show）10 轮循环

> 目标：在已有纯路径类库之上，补齐**所有操作系统文件路径相关 action**：查（stat/属性/类型/大小/
> 时间/卷/磁盘余量/show）、增（mkdir/mkdirs/touch/create-empty）、删（remove-file/remove-dir/
> remove-tree 安全递归）、改（rename/move/属性/时间/link）、find/glob/tree/du。
> 每轮 0 warning + smoke（Python `os/pathlib/shutil` 对照）+ 文档 + commit/push。
> 能力矩阵：`ai/path-class/path_action_matrix.json`（50 项 / 8 轮）。

## 1. 设计与安全原则

1. **破坏性动作默认安全**：删除拒绝卷根/盘符根/空路径；递归删除限制深度（128）且**不跟随**符号链接/联接点；
2. **动作走 Cpath 动作表**：新增位 `1ull << 36..`，命令词小写连字符，HELP 宏必填；
3. **输出稳定机器行**：`key=value` 形式便于 CLI 与测试解析（show/stat）；
4. **错误契约**：`<0` 失败并在 stdout 打印 `error=...`，`==0` 成功，退出码由 `main_return_value` 映射（负→1）；
5. **平台分支**：Windows 用 Win32 API（UTF-8↔UTF-16），POSIX 用 `lstat/statvfs/readlink` 分支。

## 2. 第 11 轮：查/展示（query & show）

新增 `CpathInfo` 与 `CpathFs` 查询 API：

| API | 语义 | Windows 实现 | POSIX 实现 |
| --- | --- | --- | --- |
| `CpathFs::info(path, out)` | exists/type/size/mtime/atime/ctime/attributes/readonly/hidden/system/link | `GetFileAttributesW` + `GetFileInformationByHandle` | `lstat` |
| `type_name(info)` | `file|dir|link|missing|other` | 同左 | 同左 |
| `is_link(path)` | 是否重解析点/符号链接 | `FILE_ATTRIBUTE_REPARSE_POINT` | `S_ISLNK` |
| `readlink(path, out)` | 解析后的链接目标；非链接返回 -1 + `not a link` | 对普通句柄取 `GetFinalPathNameByHandleW`（解析后路径） | `readlink()` |
| `volume_root(path)` | 卷根：`C:\`、`\\server\share\`、POSIX `/` | 词法（绝对化 + split，不依赖 `GetVolumePathNameW`） | `/` |
| `disk_free(path)` | 卷可用字节 | `GetDiskFreeSpaceExW` | `statvfs` |

新增动作（`1ull << 36..46`）：`stat`、`size`、`mtime`、`atime`、`type`、`attrs`、`show`、
`volume`、`disk-free`、`is-link`、`readlink`；`show` 额外输出 `path/absolute/canonical/url/volume`。

验证（临时目录 fixture）：
- `stat` 的 type/size/mtime 与 `os.stat` 逐项相等；`type` 的 file/dir/missing 三态；
- `show` 的 absolute 与 `os.path.abspath` 相等、url 以 `file://` 开头、volume 非空；
- `volume` 与 `os.path.splitdrive(abspath)[0] + "\\"` 相等；`disk-free` 与 `shutil.disk_usage().free`
  误差 ≤ max(64 MiB, 1%)；
- `is-link` 普通文件为 0；`readlink` 非链接退出码 1 且含 `not a link`；
- CLI：`path_cli stat <file>` 输出含 `type=file`。

本轮修掉的两个实现缺陷：
1. `GetVolumePathNameW` 返回字符串在验证环境的窄化结果只剩盘符首字母 → 改为**词法推导卷根**
   （绝对化 + split 盘的 drive/UNC），行为更稳定且对不存在路径也可用；
2. `is_link` 局部变量遮蔽同名方法导致编译失败（`info(path, info)`）→ 改名 `st` 并显式
   `CpathFs::info`。

```text
[build] 0 warning
SMOKE pass=433 fail=0
actions_check=ok actions=47 words=57 errors=0
```
矩阵：阶段 2 **9/50 done**（本轮 9 项）。

## 3. 第 12 轮：增（create actions）

| 动作 | API | 契约 | 验证 |
| --- | --- | --- | --- |
| `mkdir <dir>` | `CpathFs::make_dir(p, false, false)` | 只建一层；已存在（含目录）失败 `already exists`；父目录不存在失败 `parent directory missing` | 3 例 |
| `mkdirs <dir>` | `make_dir(p, true, true)` | 递归建链；最终目录已存在 → 成功（幂等）；路径上是文件 → `exists and is not a directory` | 3 例 |
| `touch <file>` | `CpathFs::touch` | 不存在则创建空文件；存在则保留内容并更新 atime/mtime | 3 例（含 mtime 前进断言） |
| `create-empty <file>` | `CpathFs::create_empty` | 独占创建（`CREATE_NEW` / `O_CREAT|O_EXCL`）；已存在失败且不改内容 | 2 例 |
| `temp-path <dir> [prefix]` | `CpathFs::temp_path` | 返回**尚不存在**的唯一路径（pid+tick+counter，最多 10000 次探测）；默认目录为系统 temp | 2 例（唯一性 + 前缀/父目录） |

实现要点：
- Windows 用 `CreateDirectoryW` / `CreateFileW(CREATE_NEW|OPEN_ALWAYS)` / `SetFileTime`；
  POSIX 分支用 `mkdir(0777)` / `open(O_CREAT)` / `utimensat`；
- `mkdirs` 走词法 split 的组件链逐层创建，不依赖 `SHCreateDirectory`；
- `touch` 用 `OPEN_ALWAYS` + 当前 `SYSTEMTIME→FILETIME`，因此不会截断已有内容。

本轮修掉的问题：
1. 动作词 `temp` 与 harness 既有的“系统临时目录”动作冲突（输出变成了 temp_dir）→ 命令词改为
   **`temp-path`**，动作位仍为 `temp_path`；
2. `PathAtcionClass` 缺少 `create` 分组导致动作表编译失败 → 增加 `create = 8`；
3. `make_dir` 里用逗号表达式写错误返回不可读 → 拆成显式分支。

```text
[build] 0 warning
SMOKE pass=448 fail=0
actions_check=ok actions=52 words=62 errors=0
```
矩阵：阶段 2 **17/50 done**。

## 4. 第 13 轮：删（delete actions）

| 动作 | API | 契约 | 验证 |
| --- | --- | --- | --- |
| `remove-file <file>` | `CpathFs::remove_file` | 缺失 → `not found`；目录路径 → `is a directory`；只读文件自动清属性后删除 | 3 例 |
| `remove-dir <dir>` | `CpathFs::remove_dir` | 缺失 → `not found`；文件路径 → `not a directory`；非空 → `directory not empty` | 3 例 |
| `remove-tree <dir>` | `CpathFs::remove_tree` | 递归删除；安全拒绝：空路径、`.`、`..`、当前工作目录、盘符根/UNC 根/`/`；深度上限 128；**目录重解析点（junction/symlink）只删链接本身，不跟随目标** | 4 例 + junction（可用时） |

实现要点：
- Windows 递归 `FindFirstFileW` + `DeleteFileW`/`RemoveDirectoryW`，只读文件先 `SetFileAttributesW(NORMAL)`；
- POSIX 分支 `opendir/readdir/lstat/unlink/rmdir`，`S_ISLNK` 时 `unlink` 而不递归；
- 顶层路径本身是 junction 时只 `RemoveDirectoryW` 删除链接；
- 安全校验用词法绝对化 + `CpathParse` 根判定，不依赖外部命令。

本轮修掉的三个真实缺陷：
1. **递归删除重复删目录**：helper 递归返回时已经删除了子目录，父层又 `RemoveDirectoryW` 一次 →
   `remove directory failed`；修复父层不再二次删除（Windows/POSIX 两分支同修）；
2. `remove_tree(".")` 会先绝对化再判断，导致 “.” 保护失效 → 在入口显式拒绝 `.`/`..`；
3. 额外加入**当前工作目录拒绝**保护（对比 `getcwd` 规范化结果）。

验证说明（如实）：深度上限 128 是代码级保证；本机 fixture 未构造 130 层深树（Windows MAX_PATH 限制），
junction 安全性在系统允许 `mklink /J` 时有运行时断言，否则打印 SKIP。

```text
[build] 0 warning
SMOKE pass=460 fail=0
actions_check=ok actions=55 words=68 errors=0
```
矩阵：阶段 2 **25/50 done**。

## 5. 第 14 轮：改（rename / 属性 / 时间 / symlink）

| 动作 | API | 契约 | 验证 |
| --- | --- | --- | --- |
| `rename\|move\|mv <from> <to> [--force]` | `CpathFs::rename_path` | 缺失源 `not found`；目标存在且无 `--force` → `already exists`；`--force` 覆盖；跨卷 `cross-volume rename not supported`（不静默复制） | 4 例 |
| `set-readonly <path> [1\|0]` | `set_attribute(kind=0)` | Windows `FILE_ATTRIBUTE_READONLY`；POSIX 清/置写位（`chmod`） | 2 例 |
| `set-hidden <path> [1\|0]` | `set_attribute(kind=1)` | Windows `FILE_ATTRIBUTE_HIDDEN`；POSIX **明确报不支持**（不假成功） | 2 例 |
| `set-times <path> <mtime> [atime]` | `set_times` | unix 秒；`atime` 省略时等于 mtime；Windows `SetFileTime`/POSIX `utimensat` | 1 例 |
| `symlink <target> <link>` | `create_symlink` | Windows `CreateSymbolicLinkW`（自动判别目标是否目录，权限不足给 `symlink requires developer mode/privilege`）；POSIX `symlink()` | 条件断言（成功则校验 link/readlink） |

参数槽扩展：`s_arg4`（第三位置参数）、`--force` 开关（`force_rules`），由 `set_action_parameter` 统一解析。

验证（Windows 实测）：
- `rename` 文件/目录、缺失/已存在/`--force` 覆盖全部断言通过；
- `set-readonly`/`set-hidden` 后 `stat` 的 `readonly/hidden` 位翻转正确并恢复；
- `set-times 1234567890` 后 `stat.mtime == 1234567890`；
- `symlink` 在系统允许时创建成功且 `is-link=1`、`readlink` 解析回目标；权限不足时验证错误文本。

```text
[build] 0 warning
SMOKE pass=471 fail=0
actions_check=ok actions=60 words=75 errors=0
```
矩阵：阶段 2 **33/50 done**。

## 6. 第 15 轮：find / tree / du / list-detail（动作位收满 64 位）

| 动作 | API | 语义 | 验证 |
| --- | --- | --- | --- |
| `find`（别名 `glob`） | `CpathFs::find(root, pattern, ci)` | 递归查找文件；pattern 含 `/` 或 `\\` 时按相对路径 `match_path`，否则按基名 `match`；深度 128；不进入重解析点 | 4 例（基名/`--ci`/相对路径/`**`）+ 坏根 |
| `tree <root> [depth]` | `tree(root, max_depth)` | 缩进树；目录带 `/`；按名排序；`depth` 默认 3，`<=0` 表示不限制（仍受 128 上限） | 2 例（depth=1 精确行、depth=3 含深层文件） |
| `du <root>` | `du(root, bytes, files)` | 递归累计字节与文件数（不跟链接） | 2 例（bytes=14、files=4） |
| `list-detail <dir>` | `list_detail(dir)` | 每行 `<type> <size> <name>`（排序；link 优先于 dir） | 1 例（file 3 root.txt / dir 0 sub） |

实现：Windows `FindFirstFileW` 递归 + `std::sort` 保证确定性输出；文件大小用 `nFileSizeHigh/Low`
或 `CpathFs::info`；POSIX 分支声明但未在本机运行（如实）。

动作表随之到 **64 个动作位（bit 0..63 全部用满）、81 个命令词**；`actions_check` 仍全绿。

```text
[build] 0 warning
SMOKE pass=482 fail=0
actions_check=ok actions=64 words=81 errors=0
```
矩阵：阶段 2 **39/50 done**。

## 7. 第 16 轮：安全与错误码

新增统一校验 `CpathFs::validate_path(path)`（创建/删除/改名/属性/时间/链接等**所有变更类动作**前置）：

| 规则 | 错误文本 | 验证 |
| --- | --- | --- |
| 空路径 | `empty path` | CLI 参数缺失/空 |
| 组件长度 > 255 字节 | `path component too long (limit 255)` | 256 字符组件被拒 |
| 整路径长度 > 4096 字节 | `path too long (limit 4096)` | 50×100 字符路径被拒 |
| 删除根/`.`/`..`/cwd | `refuse to remove ...` | 第 13 轮已测 |
| 深度 > 128 | `directory depth exceeds 128` | 代码级（fixture 限制，见第 13 轮说明） |
| 不跟随 junction | 删除链接本身 | `mklink /J` 可用时实测 |

错误契约统一为：stdout 打印 `error=<text>`，`main_return_value = -1`，CLI 退出码 1；
`path_cli` 无参数时打印 `usage:` 并返回 2；`deal_cmd` 未知动作打印 `unknown action` 并列出动作表。

帮助覆盖：`path_cli help` 输出动作表 + usage；smoke 断言 12 个代表性命令词全部出现、
动作行 ≥ 60（实际 64 动作全部带 HELP 宏，`actions_check` 静态保证）。

```text
[build] 0 warning
SMOKE pass=492 fail=0
actions_check=ok actions=64 words=81 errors=0
```
矩阵：阶段 2 **45/50 done**（剩余：全量 smoke、矩阵 100%、文档索引、actions_check 确认、最终 gate）。

## 8. 收口：阶段 2 完成（50/50）

### 8.1 动作总表（64 位 ACTION_T 全部使用）

| 组 | 动作 |
| --- | --- |
| 查询/展示（11） | stat、size、mtime、atime、type、attrs、show、volume、disk-free、is-link、readlink |
| 增（5） | mkdir、mkdirs、touch、create-empty、temp-path |
| 删（3） | remove-file、remove-dir、remove-tree（安全递归） |
| 改（5） | rename/move/mv、set-readonly、set-hidden、set-times、symlink |
| 查找/树/统计（4） | find/glob、tree、du、list-detail/ls-detail |
| 既有纯路径（36） | 第 1-9 轮的动作（detect/normalize/join/url/ftp/http/fs 解析等） |

共 **64 个动作位、81 个命令词**，`actions_check=ok actions=64 words=81 errors=0`。

### 8.2 最终验证

```text
[build] ok: ai/path-class/validation/path_test.exe   # 0 warning
[build] ok: ai/path-class/validation/path_cli.exe    # 0 warning
SMOKE pass=492 fail=0
actions_check=ok actions=64 words=81 errors=0
```

阶段 1 矩阵 **87/87**、阶段 2 矩阵 **50/50**，全部完成。

### 8.3 安全与错误契约（终态）

- 变更类动作统一 `validate_path`：空路径、组件 >255、整路径 >4096 直接拒绝；
- `remove-tree`：拒绝根/`.`/`..`/当前工作目录；深度上限 128；junction 只删链接本身；
- `rename`：跨卷明确报错，不静默复制；`--force` 才覆盖目标；
- 所有失败：stdout `error=<text>`、退出码 1；`path_cli` 无参 usage 返回 2。

### 8.4 如实限制

- POSIX 分支未在本机运行（Windows 环境）：`lstat/statvfs/readlink/utimensat` 等分支只做了代码级编写，
  验证以 Windows 真实行为为准；
- 深度 128 的运行时 fixture 受 Windows MAX_PATH 限制未构造 130 层树，属代码级保证；
- `symlink` 需要开发者模式/权限，权限不足时按契约报错，smoke 分支验证；
- `list-detail` 的 Windows 大小经 `CpathFs::info` 回查（精确值），POSIX 分支未运行。

> 目标（补齐所有路径相关增/删/查/改/show 动作并用 smoke 闭环）已达成，停止循环。
