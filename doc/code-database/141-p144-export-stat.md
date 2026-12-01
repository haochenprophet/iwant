# 141 P144：export-git index stat 策略（--worktree 写真实 stat、--no-stat 冻结零 stat）

> **轮次**：P144（goal 第 39 轮）｜**写域**：本文、capability note、README 索引｜**状态**：**纯能力增量轮**——
> P128 的 `.git/index` 总是写「只有 mode 非零」的零 stat，git 每次 `status` 都要对每个条目重新哈希内容；
> P144 让 `--worktree` 导出在**工作区物化之后**就地取真实 stat 写进 DIRC v2，新增 `--no-stat` 显式保留
> P128 零 stat 行为，成功行**尾部追加** `stat=real|zero`。
> **依据**：P128 限制 #1/待实测项（[125 §5 #1](125-p128-git-index-export.md)）；P143 的 P144 建议 #1
> 「git index stat 回写（连续性最高）」（[140 §6 #1](140-p143-diff-gate-help-check.md)）。
> 实现由 P144 实现轮（stat-worker）落盘，本文只读校准，不修改 `src/`。
> **口径**：§1 基线是 2026-12-01 P143 集成后代码的只读实测（build **46 源**、help **81 行**、smoke **619**、
> capability **35**、文档 `01`–`140`）；§2 为实现契约，行号/计数按 2026-12-01 实现轮落盘代码（提交前快照）校正；
> 官方门禁由 Lead 回填。
> **输出契约**：P0–P143 冻结的 stdout/stderr、退出码、oid、容器字节与 help 既有行顺序不变（usage 行仅追加
> `[--no-stat]` 并新增 1 行说明）；export-git 成功行**尾部追加** ` stat=real|zero`；新增 1 个 opt-in 选项
> `--no-stat`；help 81→82；smoke 619→621；build 46 源不变；capability 35 条不变（只追加 note）。

## 0. 结论摘要

1. **问题**：P128 的 DIRC v2 index 里 9 个 stat 字（ctime/mtime 的 sec+nsec、dev、ino、uid、gid、size）恒为 0，
   只有 mode 合法；git 接受但**每次 `git status` 对每个条目 stat 未命中 → `ce_compare_data` 重新哈希内容**，
   成本随文件数线性增长，且 git 可能回写 `.git/index` 刷新 stat cache。
2. **策略三条**：有 `--worktree` 时默认写**真实 stat**（`stat=real`）；无 `--worktree` 时**保持全零**
   （没有工作区文件可 stat，`stat=zero`）；`--worktree --no-stat` 显式强制零 stat（**P128 字节兼容路径**）。
3. **真实 stat 来源于物化后的工作区文件**：P128 已保证 index 最后写；P144 在「文件原子落盘成功」之后、
   写 index 之前逐文件取 stat，所以 index 描述的是**盘上那一份文件**，而不是源 `.code` blob 的元数据。
   数据模型：[code_vcs_index.h](../../src/code/code_vcs_index.h) 新增 `code_vcs_index_stat`（9×u32，构造清零）+
   `entry.stat`；`build_binary_index` 按 DIRC v2 原偏移写 10 个 u32，**mode 仍在 entry 偏移 24**，读侧不改。
4. **Windows 填充策略**：`GetFileAttributesExA` 取 `ftCreationTime`（→ctime）、`ftLastWriteTime`（→mtime）与
   文件大小；FILETIME 100ns 换算成 **sec+nsec（100ns 粒度）**；`dev/ino/uid/gid` 填 0（与 Git for Windows 的
   `git ls-files --debug` 实测一致）；`size` 取低 32 位。POSIX 用 `stat()` 的 `st_ctim/st_mtim` 与
   `st_dev/st_ino/st_uid/st_gid/st_size`（截断 u32）；`--worktree` 只物化普通文件，无需 `lstat` 分支。
5. **失败语义**：stat 失败 = 导出失败（`vcs_error: export git: can not stat work tree file: <path>` + exit 1）且
   **index 不写**——P128「有 index ⇒ 工作区文件已就位」的不变式保持不变。**输出扩展**：
   `vcs_export_git=ok objects=N refs=R head=<oid40> index=1 worktree=W packed_refs=P stat=real|zero`；旧字段顺序/
   前缀与既有 smoke 正则（`index=1`/`worktree=1`/`packed_refs=1`）全部不受影响。
6. **字节确定性与兼容性**：`--no-stat` 下同一输入两次导出 `.git/index` **逐字节相同**，且与 P143 旧 exe 的
   `--worktree` 导出 index 相同；`stat=real` 不承诺跨次字节相同（ctime/mtime 随物化时刻变化），但 path/oid/mode/
   排序/trailer 不变。既有 619 条 smoke 零回归（+2→621）、build 46 源与 help 命令名集合不变、`.code` 文本 index
   与 add/commit/merge 写出的二进制 index 字节不变（新 stat 成员默认全零）。
7. **限制先写 + P145**：无工作区时无法生成真实 stat；Windows dev/ino/uid/gid 无真实值、ctime=创建时间（与 POSIX
   不同）、size/dev/ino 受 u32 截断；**racy timestamp** 使「刚导出的仓库第一次 status」仍可能回退内容哈希。
   P145 建议：门禁串联（diff.ps1 基线/vcs_oracle real stat 对拍）、submodule/gitlink、SHA-1 全链路、构建/工具收口。

## 1. 背景

### 1.1 P128 的零 stat 与其代价

P128 的 `export_write_index`（[code_vcs_gitpack.cpp:2879-2909](../../src/code/code_vcs_gitpack.cpp)）只把
`export_file` 转成 `code_vcs_index_entry{path, oid, mode, stage}`，交给
`Ccode_vcs_index::save_binary_index`（[code_vcs_index.cpp:1100-1119](../../src/code/code_vcs_index.cpp)）。
序列化在 `build_binary_index`（[:983-1075](../../src/code/code_vcs_index.cpp)）：stat 区 40B = 10 个 u32 big-endian，
ctime/mtime 的 sec+nsec、dev、ino、uid、gid、size 全 0，只有 mode（entry 偏移 24）是合法值
（0100644/0100755/0120000/0160000；逐字段来源见 §2.3）。P128 实测 stat 全零被 git 2.45 接受
（`ls-files`/`write-tree`/`status` 正常），mode 写 0 才会触发 `BUG: unsupported ce_mode: 0`；DIRC 的 stat 本质是
**git 的 stat cache**，未命中时 git 退化成「按内容确认」，正确性不受影响，代价是性能与 index 回写。

`git status` 对每个条目先比较 stat（ctime/mtime/size 等），不相等或命中 racy 规则时调用 `ce_compare_data`
把文件内容哈希一遍再与 oid 比较；零 stat 意味着**所有条目永远缓存未命中**（每次 status 全量哈希 O(工作区字节数)，
且 git 可能把 stat 写回 index 刷新 cache，P128 开放实测项）。P128 的验收只保证「`git status --porcelain` 为空」，
没有保证「status 走 stat 快路径」；P143 因此把「git index stat 回写」列为 P144 连续性最高项
（[140 §6 #1](140-p143-diff-gate-help-check.md)）。

### 1.2 为什么真实 stat 必须先有工作区

stat 描述的是**文件系统里的对象**：ctime/mtime 是 inode 时间、size 是盘上字节数、dev/ino 是文件系统身份。
`.code` blob 只有 SHA-256 与 payload，没有 inode/时间；只有 `--worktree` 把 blob 物化成真实文件之后这些值才存在：

| 导出形态 | 有工作区文件？ | 能取真实 stat？ | P144 行为 |
| --- | --- | --- | --- |
| 默认（只写 `.git`） | 否 | 否 | stat 全零，`stat=zero`（P128 不变） |
| `--worktree` | 是（物化成功后） | 是 | 写真实 stat，`stat=real`（P144 默认） |
| `--worktree --no-stat` | 是 | 可以但显式不用 | stat 全零，`stat=zero`（兼容路径） |

### 1.3 本轮范围与非目标

| 做（P144 实现域） | 不做（P145+） |
| --- | --- |
| `--worktree` 默认 real stat；`--no-stat` 零 stat；无 `--worktree` 保持零 stat | `git update-index --refresh` 等价命令、index 扩展段（TREE/REUC/UNTR/FSMN/EOIE/IEOT） |
| DIRC v2 stat 9 字段真实写入（Windows `GetFileAttributesExA` / POSIX `stat()`） | index v3/v4、split/sparse index、cache-tree |
| 输出追加 `stat=real|zero`；help +1 行；smoke +2 | submodule/gitlink、symlink 物化、SHA-1 全链路、delta/pack 写出 |

## 2. 设计

### 2.1 命令面：`export-git <dir> [--ref <ref>] [--packed-refs] [--worktree] [--no-stat]`

| 参数 | 语义 | 默认 |
| --- | --- | --- |
| `--worktree` | 物化 HEAD tree 普通文件（P128 不变）；P144 起**同时**为这些文件取真实 stat | 关 |
| `--no-stat` | **P144 新增**：强制 index stat 全零（P128 字节行为）；可单独出现（无 `--worktree` 时冗余但合法），可与其它选项任意组合、可重复出现（幂等置位） | 关 |
| 无 `--worktree` | 无可 stat 文件 → stat 全零（即使不写 `--no-stat`） | — |

`--no-stat` 只影响 stat 写入，不影响工作区物化与 objects/refs/HEAD/config 行为；输出 `stat` 字段反映**实际生效策略**。
选项未知/missing/重复 `--ref` 的报错路径不变（P127/P128 口径），usage 只追加 `[--no-stat]`。

### 2.2 策略矩阵（实现必须逐格一致）

| `--worktree` | `--no-stat` | index stat 区 | 成功行 `stat=` | 备注 |
| --- | --- | --- | --- | --- |
| 否 | 否 | 全零（mode 除外） | `zero` | P128 行为 |
| 是 | 否 | **真实 stat** | `real` | P144 默认新行为 |
| 否 | 是 | 全零 | `zero` | 冗余开关，幂等 |
| 是 | 是 | 全零 | `zero` | P128 字节兼容/确定性路径 |

### 2.3 DIRC v2 stat 字段与数据来源

单条 entry 固定头仍是 62B = stat 40B + oid 20B + flags 2B（SHA-1 仓库），P144 只改 stat 40B 的内容：

| entry 偏移 | 长度 | 字段 | Windows 来源 | POSIX 来源 |
| --- | --- | --- | --- | --- |
| 0 / 4 | 4 / 4 | ctime sec / nsec | `ftCreationTime` 换算的秒 / 100ns 余量 ×100 | `st_ctime` / `st_ctim.tv_nsec` |
| 8 / 12 | 4 / 4 | mtime sec / nsec | `ftLastWriteTime` 换算的秒 / 100ns 余量 ×100 | `st_mtime` / `st_mtim.tv_nsec` |
| 16 | 4 | dev | `0` | `st_dev` 截断 u32 |
| 20 | 4 | ino | `0` | `st_ino` 截断 u32 |
| 24 | 4 | **mode** | 不变（合法 mode，P128 语义） | 不变 |
| 28 / 32 | 4 / 4 | uid / gid | `0` / `0` | `st_uid` / `st_gid` 截断 u32 |
| 36 | 4 | size | 文件大小低 32 位 | `st_size` 截断 u32 |

- **mode 位置不动**（offset 24），仍必须是合法 mode；`code_vcs_index_stat` 只有 9 个字段、mode 留在 entry；
  全部按 u32 big-endian 写，与 P128 的 10×u32 布局同构；v2 无 extended flags、无 64 位 size（§5 #2）。
- `code_vcs_index_stat` 默认构造全零：add/commit/merge 等既有写侧不填 stat，**它们写出的 index 字节与 P143 一致**。

### 2.4 Windows 填充策略

`--worktree` 把文件用「同目录临时文件 + fsync + rename」原子落盘（`Ccode_vcs_tree::write_worktree_file`，
[code_vcs_tree.cpp:591-635](../../src/code/code_vcs_tree.cpp)）；**rename 成功之后**对最终路径调用一次
`GetFileAttributesExA`（[code_vcs_gitpack.cpp:2931-2988](../../src/code/code_vcs_gitpack.cpp) 的
`code_vcs_gitpack_export_stat_file`）取 `WIN32_FILE_ATTRIBUTE_DATA`：ctime←`ftCreationTime`（NTFS CreationTime，
与 Git for Windows 的 ctime 语义一致）、mtime←`ftLastWriteTime`、size←文件大小低 32 位、dev/ino/uid/gid←0
（Windows 无 POSIX inode/uid/gid，Git for Windows 实测亦为 0）。用 `GetFileAttributesExA` 而不是 mingw
`struct stat` 的原因：后者只带整秒，会丢掉 git 需要的 100ns 精度。

FILETIME 换算：单位 100ns、起点 1601-01-01；`ticks = (u64)high<<32 | low`，先减 1601→1970 的
116,444,736,000,000,000（早于 1970 饱和为 0），再 `sec = ticks / 10000000`、`nsec = (ticks % 10000000) * 100`
（纳秒字段是 **100ns 粒度**，不是任意纳秒）。非普通文件检查失败报 `work tree stat is not a regular file: <path>`。
依据是本机 `git ls-files --debug` 实测 ctime=创建时间、mtime=最后写时间、dev/ino/uid/gid 全 0、size=字节数——
P144 与 Git for Windows 的字段语义对齐，git 才能把这 40B 当有效 stat cache。

### 2.5 POSIX 填充策略

`#if LINUX_OS` 分支对物化后的路径调用 `stat()`（只物化普通文件，不需要 `lstat`）：ctime 取 `st_ctime` 秒 +
`st_ctim.tv_nsec`（元数据变更时间，POSIX 语义）、mtime 取 `st_mtime` 秒 + `st_mtim.tv_nsec`，
dev/ino/uid/gid/size 截断 u32。`--worktree` 在 POSIX 上仍为 `100755` 补 `chmod 0755`（P128 不变），chmod 会
更新 ctime，因此 **stat 必须在 chmod 之后取**（顺序：写文件 → chmod → stat → 全部成功后写 index）。

### 2.6 实现落点（行号为 2026-12-01 实现轮落盘的提交前快照）

| 文件 | 改动 | 职责 |
| --- | --- | --- |
| [code_vcs_index.h](../../src/code/code_vcs_index.h) | 新增 `struct code_vcs_index_stat`（[:24-41](../../src/code/code_vcs_index.h)，9×u32，构造清零）；`code_vcs_index_entry`（[:43-53](../../src/code/code_vcs_index.h)）增加 `stat` 成员并补默认构造；P144 契约注释 | 数据模型 |
| [code_vcs_index.cpp](../../src/code/code_vcs_index.cpp) | `build_binary_index`（[:983-1075](../../src/code/code_vcs_index.cpp)）stat 写循环（[:1054-1063](../../src/code/code_vcs_index.cpp)）从「只有 mode」改为「9 个字 + mode」；`save_binary_index`（[:1100-1119](../../src/code/code_vcs_index.cpp)）不变；读侧不改 | 序列化 |
| [code_vcs_gitpack.cpp](../../src/code/code_vcs_gitpack.cpp) | `export_file`（[:240-249](../../src/code/code_vcs_gitpack.cpp)）加 `stat`；新增 `code_vcs_gitpack_export_stat_file`（[:2931-2988](../../src/code/code_vcs_gitpack.cpp)）与 FILETIME 换算（[:2914-2922](../../src/code/code_vcs_gitpack.cpp)）；`export_write_worktree`（[:2995-3033](../../src/code/code_vcs_gitpack.cpp)）落盘/chmod 后按需 stat；`export_write_index`（[:2879-2909](../../src/code/code_vcs_gitpack.cpp)）拷 stat；`cmd_export_git`（[:3607](../../src/code/code_vcs_gitpack.cpp)）解析 `--no-stat`（[:3668-3673](../../src/code/code_vcs_gitpack.cpp)）、`real_stat` 策略（[:3954](../../src/code/code_vcs_gitpack.cpp)）、输出追加 `stat=`（[:3964-3967](../../src/code/code_vcs_gitpack.cpp)） | 写侧主体 |
| [code_vcs_help.cpp](../../src/code/code_vcs_help.cpp) | usage 行（[:87](../../src/code/code_vcs_help.cpp)）追加 `[--no-stat]`；export-git 说明（[:90-91](../../src/code/code_vcs_help.cpp)）由 1 行拆为 2 行；help **81 → 82 行**（文件 111 行） | 帮助文本 |
| [smoke.ps1](../../ai/code-package/validation/smoke.ps1) | +2 条断言（[:1753-1764](../../ai/code-package/validation/smoke.ps1) real stat、[:1765-1782](../../ai/code-package/validation/smoke.ps1) no-stat），619 → **621** | 回归门禁 |

build 源清单不变（46 源，不新增 `.cpp`）；常量不变（`CODE_VCS_INDEX_STAT`=40 等）；`code_vcs.h` 无接口变化。
实现规模（提交前快照）：`gitpack.cpp` 3,893→**4,005**、`index.h` 82→**106**、`index.cpp` 1,115→**1,136**、
`help.cpp` 110→**111**（help 表 81→82 行）。

### 2.7 写序、失败原子性与确定性

P128 写序不变，P144 只把「取 stat」插在「工作区物化」与「写 index」之间：

```text
translate → head_tree → collect_tree → sort_files → check_worktree(可选，写前)
→ 建 target → loose 对象 → 建 .git/refs → refs → HEAD → config
→ --worktree 物化每个文件（写/rename/chmod）→ 逐文件 stat（P144）
→ index（最后写，stat 已在手）→ 输出 stat=real|zero
```

- **fail-closed**：`GetFileAttributesExA`/`stat` 失败立即 `can not stat work tree file: <path>` + exit 1，不写 index；
  stat 在 `export_write_worktree` 的每个文件循环内执行（写/rename/chmod 之后、下一个文件之前），
  `real_stat=false` 时整段跳过、stat 结构保持全零；
- 写阶段中途 I/O 失败仍会留下部分 loose 对象/refs/工作区文件（可重跑收敛，P128 语义）；index 最后写，
  不会出现「index 指向未物化/未 stat 的文件」；
- **确定性**：`stat=zero` 时 index 与 P128 逐字节相同且两次导出相同；`stat=real` 的字节随 ctime/mtime 变化，
  **不承诺**两次导出 byte-identical（entry 集合/oid/排序/trailer 仍一致）。

### 2.8 输出契约与错误面

| 场景 | stdout | exit |
| --- | --- | --- |
| 默认（无 `--worktree`） | `vcs_export_git=ok objects=N refs=R head=<oid40> index=1 worktree=0 packed_refs=0 stat=zero` | 0 |
| `--worktree` | `... worktree=1 packed_refs=0 stat=real` | 0 |
| `--worktree --no-stat` | `... worktree=1 packed_refs=0 stat=zero` | 0 |
| 其它组合 | 字段顺序不变，`stat` 由实际策略决定 | 0 |
| 任何失败 | `vcs_error: export git: <detail>`（stdout 不打印成功行） | 1 |

兼容性：P127 前缀与 P128 的 `index/worktree/packed_refs` 字段位置/含义不变，既有 smoke 正则继续匹配；新增错误
文本为 `can not stat work tree file: <path>` 与 `work tree stat is not a regular file: <path>`（判定仍以
`vcs_error:` 前缀 + exit 1 为准，文本不逐字冻结）。

### 2.9 help、常量与规模

help 表（[code_vcs_help.cpp:10-93](../../src/code/code_vcs_help.cpp)，P143 后 81 行）的 usage 行追加 `[--no-stat]`、
export-git 说明新增 1 行（**82 行**，[:87-91](../../src/code/code_vcs_help.cpp)）；`help_consistency_check.py` 按
「2 个前导空格后的首个 token」解析命令名，usage 命令名仍是 `export-git`、新增说明行缩进更深不产生新命令名 →
`commands=34` 不变（本文档轮实测 `help_consistency=ok commands=34`）。smoke +2（§4.2）；build 46 源不变；
capability 35 条不变。

## 3. 使用示例

### 3.0 夹具与默认导出（无 `--worktree`）：stat=zero（P128 行为）

```powershell
mkdir E:\work\p144-a; cd E:\work\p144-a
$CLI = 'E:\github\iwant\ai\code-package\validation\code_cli.exe'
& $CLI vcs init .; "hello p144" > a.txt; & $CLI vcs add a.txt; & $CLI vcs commit -m "stat work"
& $CLI vcs export-git E:\work\p144-git1
# 预期：vcs_export_git=ok objects=3 refs=1 head=<40 hex> index=1 worktree=0 packed_refs=0 stat=zero
# HEAD tree 展开为 a.txt 1 条；没有工作区文件可 stat，index stat 全零（与 P128 逐字节相同）
```

### 3.1 `--worktree`：真实 stat + git 快路径

```powershell
& $CLI vcs export-git E:\work\p144-git2 --worktree
# 预期：... index=1 worktree=1 packed_refs=0 stat=real
git -C E:\work\p144-git2 ls-files --debug
# 预期：a.txt；ctime/mtime 为物化时刻（100ns 粒度）、dev=ino=uid=gid=0、size=10、flags=0
git -C E:\work\p144-git2 status --porcelain     # 预期：无输出
git -C E:\work\p144-git2 fsck --strict          # 预期：exit 0
& $CLI vcs read-tree --index E:\work\p144-git2\.git\index
# 预期：vcs_read_tree=ok entries=1 source=git（自校验通道，输出格式与 P128 一致）
```

### 3.2 `--worktree --no-stat`：零 stat 的字节确定性

```powershell
& $CLI vcs export-git E:\work\p144-git3a --worktree --no-stat
& $CLI vcs export-git E:\work\p144-git3b --worktree --no-stat
# 两条输出都含 stat=zero
Get-FileHash E:\work\p144-git3a\.git\index, E:\work\p144-git3b\.git\index -Algorithm SHA256
# 预期：两个 index 哈希相同（零 stat 与物化时刻无关）；若有 P143 旧 exe，其 --worktree 导出 index 亦逐字节相同
```

### 3.3 组合与错误路径

```powershell
& $CLI vcs export-git E:\work\p144-git4 --worktree --packed-refs   # 预期 worktree=1 packed_refs=1 stat=real
& $CLI vcs export-git E:\work\p144-git5 --no-stat                  # 无 --worktree 时冗余但合法，stat=zero
& $CLI vcs export-git E:\work\p144-git6 --bogus
# 预期：vcs_error: export git: unknown option: --bogus（usage 行含 [--no-stat]）  exit 1
& $CLI vcs help | Select-String 'export-git'
# 预期：usage 行含 [--no-stat]，并有一行说明 --worktree/--no-stat 的 stat 策略
```

## 4. 验证

### 4.1 官方门禁（Lead 在共享位置回填）

<!-- LEAD: P144 共享位置复跑（2026-12-01，Lead 回填）：
- build.ps1 / build_gen.ps1：46 源，0 error / 0 warning
- smoke.ps1：code-cli: pass=621 fail=0（619 + 2 条 P144 断言）
- vcs help：82 行；help_consistency_check.py：help_consistency=ok commands=34
- python ai\code-package\tools\capability_check.py：capability=ok total=35 supported=35 partial=0 planned=0
- doc_links_check.py：doc_links=ok files=<F> links=<L>；tools_check.py：tools_check=ok checkers=17 failed=0
- git 对拍：status --porcelain 空、fsck --strict 0 错、ls-files --stage 一致、ls-files --debug 字段与 index 40B 对齐、
  两次 no-stat 导出 index 哈希相同、real stat 下 status 前后 .git/index 是否被回写（哈希/mtime 双验）
- diff.ps1：矩阵 export 步改为 `export-git export3 --worktree --no-stat`，new-vs-new `diff=ok steps=224`；
  以 P144 前旧 exe 作 -Old 属预期失败（help 82 行、`stat=` 字段、旧 exe 不识别 --no-stat），基线由 Lead 定（§5 #7）
-->

### 4.2 2 条新增 smoke 断言（已落盘，smoke **621** 条）

1. **`vcs export-git real stat`**（[smoke.ps1:1753-1764](../../ai/code-package/validation/smoke.ps1)）：`--worktree`
   导出成功、输出匹配 `stat=real`；独立解析 `.git/index` 的 DIRC v2 条目（entry 起点 12，mtime 秒在绝对
   偏移 20-23、size 在 48-51），断言 **mtime>0 且 size>0**，证明真实 stat 写入。
2. **`vcs export-git no-stat`**（[smoke.ps1:1765-1782](../../ai/code-package/validation/smoke.ps1)）：
   `--worktree --no-stat` 导出成功、输出匹配 `stat=zero`；断言 stat 区 41 字节（绝对 12-51，跳过 mode 的
   36-39）全零，且其 `.git/index` 的 SHA-256 与**默认导出**（`out1.git`，零 stat）逐字节相同 → P128 字节兼容。

`<!-- LEAD: 官方 smoke 复跑确认 pass=621 fail=0 -->`

### 4.3 git 2.45.2 对拍方法（本机 `git version 2.45.2.windows.1`）

```powershell
& $CLI vcs export-git E:\work\p144-x --worktree
git -C E:\work\p144-x ls-files --debug        # A. stat 字段逐条对拍（100ns 粒度、dev/ino/uid/gid=0、size=字节数）
$idx = 'E:\work\p144-x\.git\index'; $before = (Get-FileHash $idx).Hash
git -C E:\work\p144-x status --porcelain; $after = (Get-FileHash $idx).Hash   # 预期无输出；B. 快路径 before == after
git -C E:\work\p144-x ls-files --stage; git -C E:\work\p144-x fsck --strict   # 与 vcs ls-files --stage 一致；fsck exit 0
git -C E:\work\p144-x update-index --refresh  # racy timestamp（§5 #3）下首次可能重哈希个别条目，记录是否改写 index
# 实现轮实测：status 空、fsck 0 错、ls-files oid 与 hash-object 一致；real stat 首次 status 后 index 内容不变
# （零 stat 模式会被 git 回写填 stat，内容改变）；C. 零 stat 确定性：两次 --worktree --no-stat 导出，index 哈希相同
# <!-- LEAD: git status/refresh 前后 .git/index 哈希是否变化 -->
```

### 4.4 文档轮只读实测（2026-12-01，本文写域内）

| 项 | 实测 | 来源 |
| --- | --- | --- |
| P144 落盘代码 | `gitpack.cpp` **4,005** 行 / `gitpack.h` 146 / `index.cpp` **1,136** / `index.h` **106** / `help.cpp` **111** 行（help 表 **82** 行）；`code_vcs.h` 450 无接口变化；对 P143 基线分别 +112/+21/+24/+1，build 源 46 不变 | 实现轮落盘提交前快照 + 本文只读复核 |
| build/smoke/help | build.ps1/build_gen.ps1 各 **46 源**；smoke **621** 条 `Check`（619+2，[smoke.ps1:1753-1782](../../ai/code-package/validation/smoke.ps1)）；help **82 行**、`help_consistency=ok commands=34` | 全文/表计数 + 本文档轮实测 |
| capability/文档 | `capability=ok total=35 supported=35 partial=0 planned=0`（note 追加 `; P144 export stat`，条目仍 35，`json.load` 通过）；README 计数 `01`–`141`、索引加本文；doc_links 见 §4.1 | 本文档轮实测 |

### 4.5 待 Lead 回填清单

1. 官方 `build.ps1`/`build_gen.ps1`（46 源 0/0）、`smoke.ps1`（**pass=621 fail=0**）、`vcs help` 82 行与 `help_consistency_check.py commands=34`；git 对拍（`ls-files --debug` 字段、status 前后 index 哈希、`fsck --strict`、`ls-files --stage`、两次 no-stat 字节相同）；`diff.ps1` 的 new-vs-new `diff=ok steps=224`、capability/doc_links/tools_check 最终输出；commit 与 tag。

## 5. 限制（如实）

1. **无工作区时无法生成真实 stat**：默认导出只写 `.git`，没有可 stat 的文件，零 stat 是唯一合法选择；
   `--no-stat` 在无 `--worktree` 时只是把默认行为显式化。
2. **Windows 字段语义与 POSIX 不等价**：dev/ino/uid/gid 恒 0（Windows 无 POSIX inode/uid/gid）；ctime=NTFS
   **创建时间**，POSIX ctime=元数据变更时间；size/dev/ino 为 u32 截断（>4 GiB 文件 size 不精确，git 自身也用
   u32 并提示 truncated）。git 只把 40B 当 stat cache，语义差异不影响正确性，但同一 index 跨平台不可复用。
3. **racy timestamp**：index 与工作区文件几乎同时写出，git 的 `is_racy_timestamp` 会把「stat 与 index mtime
   相近」的条目当可疑，**第一次 status/refresh 仍可能对部分条目回退内容哈希**（正确但第一次不保证 0 哈希）；
   real stat 消掉的是「每次全量重哈希 + 可能回写 index」的常态。
4. **不实现 index 刷新协议**：P144 只在导出时一次性写 stat；导出后文件修改/`git add`/`git commit` 的 stat 刷新
   完全由 git 自己完成；本仓库没有 `vcs update-index --refresh` 等价命令。
5. **stat 失败原子性边界**：stat 在 worktree 物化之后、index 之前；stat 失败时已写出的 objects/refs/工作区文件
   保留（重跑收敛），index 不写；stat 在 chmod（POSIX 100755）之后取，保证 ctime 与盘上一致。
6. **`.code` 侧与 CRLF 均不受影响**：新 stat 成员只被 export 写侧填充，add/commit/merge 构造 entry 时为零 →
   `.code/index` 文本与二进制写侧字节不变（需 diff 实测确认，`<!-- LEAD: .code index 字节不变 -->`）；
   工作区按 blob 原字节写（P128 不变），`core.autocrlf` 场景下 git 可能视为 modified。
7. **P143→P144 差分口径（已实现配套）**：help 81→82 行、成功行多 `stat=` 字段、`--worktree` 的 index 字节变化
   都会让旧/新差分报预期差异；实现轮已把 diff.ps1 矩阵 export 步改为 `--worktree --no-stat`（new-vs-new
   `diff=ok steps=224`），但用 P144 前旧 exe 作 `-Old` 必然失败（help/字段/未知选项），跨版本基线仍需维护。
8. **性能未测**：每文件多一次 `GetFileAttributesExA`/`stat` syscall（O(N)），大仓库导出耗时增加；未做基准与
   批量/异步优化（需实测确认）。
9. **平台与既有非目标**：Windows 实测、POSIX 分支只编译不运行；FAT/网络盘 ctime 可能为 0 或精度更粗；
   无 index 扩展段、无 v3/v4、无 split/sparse index、无 submodule/gitlink、无 symlink 物化、无 delta/pack 写出。

## 6. P145 建议

1. **门禁串联（连续性最高）**：把 P144 的预期差异接入 [diff.ps1](../../ai/code-package/validation/diff.ps1)
   （以 P144 新 exe 为基线重跑 224 步，或对 export-git/help 差异加白名单）；把「real stat 写入 +
   `git ls-files --debug` 对拍 + 两次 no-stat 字节相同」做成
   [vcs_oracle.ps1](../../ai/code-package/validation/vcs_oracle.ps1) 的新断言（无 git 时 skipped）。
2. **submodule/gitlink 起步**：`160000` 模式的对象映射与嵌套 `.code`/`.git` 发现（P128/P143 已列），
   `.gitmodules` 与递归物化另设语义。
3. **SHA-1 全链路**：评估原生 sha1 仓库的 loose/pack 读写，或至少 sha1 仓库的 clone/fetch/push，避免
   import-git/export-git 全量翻译；与 `.code` SHA-256 仓储做双向桥。
4. **构建/工具收口**：抽 `sources.ps1` 消除 `build.ps1`/`build_gen.ps1` 双份 46 源；smoke 的 `checkers=17`
   改为解析 `tools_check --list` 的 `checkers=N`；把 export stat 校验收进一个自动发现的 checker。
5. **index 能力栈补完**：TREE/REUC/UNTR/FSMN 扩展段、cache-tree、v3/v4、split/sparse index 与
   `vcs update-index --refresh` 等价命令——real stat 落地后，这些是「index 3.0」的剩余部分。

## 7. 版本

| 项 | 值 |
| --- | --- |
| 轮次 | **P144**（export-git `--worktree` 写真实 DIRC v2 stat；新增 `--no-stat` 保留 P128 零 stat 字节；输出追加 `stat=real|zero`；help 81→82；smoke 619→621；build 46 源不变） |
| 实现提交 | `<!-- LEAD: 回填 commit（一行英文 ≤72 字符；实现轮未提交） -->` |
| tag | `<!-- LEAD: code-package-p144（是否推送由 Lead/用户决定） -->` |
| 实现（写域外） | [code_vcs_index.h](../../src/code/code_vcs_index.h)（`code_vcs_index_stat` + entry.stat）；[code_vcs_index.cpp](../../src/code/code_vcs_index.cpp)（`build_binary_index` 写 stat）；[code_vcs_gitpack.cpp](../../src/code/code_vcs_gitpack.cpp)（export_file.stat、write_worktree 取 stat、write_index 拷贝、`--no-stat` 解析、输出）；[code_vcs_help.cpp](../../src/code/code_vcs_help.cpp)（help 81→82）；[smoke.ps1](../../ai/code-package/validation/smoke.ps1)（+2 断言 → 621） |
| 修改（本文写域） | [capability.json](../../ai/code-package/validation/capability.json)：`vcs-object-store` note 追加 `; P144 export stat`（条目 **35 不变**）；[README.md](README.md)：索引加本文、计数 `01`–`141`；新增本文 |
| 门禁目标 | `<!-- LEAD: 回填实测 -->` build 46 源 0/0；smoke **621/621**；help **82**；capability 35/35/0/0；git 对拍；两次 no-stat index 字节相同；doc_links 0 broken |
| 版本占位 | `<!-- LEAD: commit/tag；export-git 成功行最终文本；--no-stat 错误路径文本；build 0/0 实测 -->` |
