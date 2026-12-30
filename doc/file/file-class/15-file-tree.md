# 15 File Tree 子系统：用 tree 包实现的文件目录树

> 适用版本：2026-12-30（`src/file` 19 文件 / 9 类 / 73 动作；`fileTree.h` 299 行、`fileTree.cpp` 4,476 行）。
> 实现：`CfileTree`（`src/file/fileTree.h/.cpp`，namespace `n_fileTree`），CLI 入口：`file tree ...` 与 `file ftree ...`。
> 依赖：`src/tree`（`Ctree`、`tree_node`、`Ctree_algo`、`Ctree_generic`、`tree_payload`），不复制树容器/算法实现。

## 1. 为什么要做文件树

原 `file tree` 只是 `fileDir.cpp` 里的递归 `printf`：固定 1024 字节路径缓冲、深度 128 上限、不保留属性、无法查询/定位/校验，也不能对目录做安全管理。File Tree 把"一次目录读取"变成**内存中的、由 tree 包拥有的、带完整属性的目录树**，让遍历、查询、LCA、快照哈希、一致性校验和受控变更共享同一份模型。

设计原则：

1. **树容器与算法交给 tree 包**：`CfileTree::tree_` 是 `n_tree::Ctree`；根/子节点通过 `new_root`/`new_child` 分配并由 `Ctree` 统一释放；遍历/高度/LCA 用 `Ctree_algo`；快照哈希/相等用 `Ctree_generic`；元数据用 `tree_payload` 的 owned custom payload（tag `filetree.meta.v1`）。
2. **属性不丢、不截断**：每个节点有 `FileTreeMeta`（类型、权限、大小、blocks、mtime/atime/ctime 秒+纳秒、dev/ino/nlink/uid/gid、Windows 属性、链接目标、错误/隐藏/只读/可执行/跟随/环标志）。
3. **默认安全**：默认不跟随符号链接/junction/reparse；需要时显式 `--follow`，并用 `(dev,ino)` / `(volume,file-id)` 已访问集合切断目录环；`max_entries`（默认 1,000,000，硬上限 2,000,000）与深度硬上限 4096 防止失控。
4. **错误可解释**：不可读目录、`lstat`/`readlink`/follow 失败不会让整棵树崩溃，而是写入 `errors()`（路径+操作+errno/Win32 码）并给节点打 `error` 标志；root 本身失败才返回 -1。
5. **默认兼容**：`file tree [dir]` 无选项时保持旧输出形态（根路径一行、2 空格缩进、目录 `/`、链接 `@`、退出码=后代条目数），默认按名称排序以获得确定性；`file tree [dir] [options]` 才启用新能力。
6. **不静默破坏**：管理操作拒绝 `..`、绝对路径、根自身、经符号链接逃逸；删除不跟随链接；失败报告错误，并尽量刷新树保持与磁盘一致。

## 2. 数据模型与 tree 包映射

| 文件树概念 | 落点 |
| --- | --- |
| 节点集合/所有权 | `CfileTree::tree_` (`n_tree::Ctree`)；`root()` 取唯一根；复制 `CfileTree` 深拷贝 `Ctree`（custom payload 通过 `ops.clone` 深拷贝元数据）；根节点内部 label 统一为 `.`（`name_of(root)` 返回根 basename，渲染/JSON 根名用 `name_of`），使快照不依赖根路径拼写 |
| 名称 / 类型 / 权限 / 大小 | `tree_node::label` / `type` (`FileTreeKind`) / `property` (mode&07777) / `value`（普通文件为字节数，其余 0；完整属性在 payload） |
| 扩展属性 | `tree_node::payload` = `tree_payload::make_custom(new FileTreeMeta, sizeof, &ops, owned=true)`；`COPY` 由 `meta_clone` 复制，析构由 `meta_destroy` 释放 |
| 父子关系与顺序 | `Ctree::new_child` → `tree_node::add_sub_node`（维护 `parent`）；子节点按 `FileTreeOptions::sort` 排序：`name`（默认，字节序）、`size`（大→小）、`mtime`（新→旧）、`none`（枚举顺序） |
| 遍历/度量 | `CfileTree::preorder/postorder/level_order` 直接走 `Ctree`；`height()`、`lca_nodes()`、`distance_nodes()` 用 `Ctree_algo` |
| 快照哈希/相等 | `snapshot_hash()` 用 `Ctree_generic::content_hash` + `tree_traits`：根节点只比元数据（label 归一为 `.`、隐藏位清零），非根比较 name + kind/flags/size/mode/mtime/windows_attributes/link_target；`same_snapshot()`/`diff()` 同一规则；因此 `dir`、`dir/`、`dir/.`、`.`（cwd=dir）得到同一快照哈希 |
| 树校验 | `check()` 独立检查单根、所有权、环/共享节点、parent/child 一致性、metadata/type/mode 一致性、缓存统计、快照哈希；`--live` 再重建对比 |

`FileTreeKind`：`unknown/regular/directory/symlink/fifo/socket/block_device/char_device/other`。
标志位：`hidden`、`readonly`、`executable`、`symlink`、`reparse`、`followed`、`error`、`cycle`。

### 2.1 平台采集

- **POSIX/Linux**：`lstat` 获取条目本身（不跟随）；链接用 `readlink` 读取目标；`--follow` 时对链接再 `stat` 跟随（保留 `symlink_target` 与 `followed` 标志）。时间从 `st_mtim/st_atim/st_ctim` 取秒+纳秒；`blocks` 为 `st_blocks`（512B 单位）；uid/gid/dev/ino/nlink 原样保留。
- **Windows**：`CreateFileA(..., FILE_FLAG_BACKUP_SEMANTICS [| FILE_FLAG_OPEN_REPARSE_POINT])` + `GetFileInformationByHandle` 获取属性/大小/时间/卷号/文件索引/链接数；reparse 用 `GetFinalPathNameByHandleA` 尽力取目标；`--follow` 时不带 `OPEN_REPARSE_POINT` 以跟随。Windows 未在真实 MSVC 运行环境执行，仅布局与语法检查（见 §6 限制）。

### 2.2 错误与边界语义

- `build()` 返回 0 当且仅当 root 成功 `lstat/stat` 且树可用；root 失败、空路径、NUL、非法选项、分配失败返回 -1 并清空树。
- 子条目 `lstat` 失败：记录 `errors()`，跳过该节点；目录打不开/读不全：保留目录节点并打 `error` 标志、记录错误；链接 `readlink` 失败：保留链接节点并打 `error`；`--follow` 悬空链接：记录 `follow-stat` 错误并保留 symlink 节点。
- 超过 `max_entries`：保留已收集节点、`truncated=true`、记录 `limit` 错误、停止扩展；深度硬上限同理记录 `depth`。
- 遍历是迭代的：显式栈（目录帧 + 候选条目），深度只受硬上限约束；递归删除 POSIX 也用显式栈，不占调用栈。
- 不可读/无权限条目不会导致 UB；`silent` 只抑制诊断，不影响数据输出与退出码。

## 3. CfileTree API 速查

```cpp
#include "file/fileTree.h"
using namespace n_fileTree;

CfileTree ft;
FileTreeOptions opt;            // max_depth=(size_t)-1, max_entries=1e6, follow=false, hidden=true, sort=name
if (ft.build("/some/dir", opt) != 0) { /* root 错误在 ft.errors() */ }

const FileTreeStats &st = ft.stats();   // entries/files/directories/symlinks/others/bytes/blocks/max_depth/errors/truncated
tree_node *root = ft.root();
tree_node *n = ft.node_at("dir1/sub/deep.txt"); // 相对 root；root 为绝对路径时也接受 root 内绝对路径
std::string rel = ft.relative_path_of(n);       // "." 或 "a/b"
std::string full = ft.path_of(n);
std::string abs = ft.name_of(n);                // 当前条目名（节点 label）

FileTreeQuery q;
q.pattern = "*.txt"; q.filter_kind = true; q.kind = FileTreeKind::regular;
q.has_min_size = true; q.min_size = 100; q.ignore_case = false;
std::vector<tree_node *> hits = ft.find(q);

tree_node *l = ft.lca_paths("dir1/sub/deep.txt", "dir1/f1.bin");
int d = ft.distance_paths("dir1/sub/deep.txt", "dir1/f1.bin");

unsigned long long h = 0;
ft.snapshot_hash(h);                  // 确定性快照哈希
bool same = ft.same_snapshot(other);  // 结构+元数据+名称相等
std::vector<FileTreeChange> diff;     // added/removed/changed（相对路径）
ft.diff(other, diff);

std::vector<std::string> issues;
bool ok = ft.check(false, issues);    // 内部不变量
ok = ft.check(true, issues);          // 再与磁盘实时重建对比（missing/added/changed）
```

只读渲染与 CLI 帮助：`render_tree(attrs)`、`to_json()`、`render_stats(json)`、`glob_match()`、`run_tree_cli()`、`run_ftree_cli()`。

### 3.1 安全管理操作

| API | 语义 |
| --- | --- |
| `make_directory(rel, parents)` | 建目录；`parents` 逐级创建幂等；中间路径必须为真实目录（非符号链接）；已存在最终非目录/文件报错 |
| `touch_file(rel)` | 创建/更新普通文件时间；拒绝目录、符号链接/reparse；不跟随链接 |
| `remove_path(rel, recursive)` | 删文件/链接/空目录；`recursive` 递归删除目录且**从不跟随**目录内符号链接；拒绝根、`..`、绝对路径、经符号链接的路径 |
| `rename_path(rel, new_path)` | 根内移动/改名；`new_path` 相对根；目标必须不存在；拒绝移入自身子树、根、`..`、经符号链接父目录 |
| `chmod_path(rel, mode)` | 0..07777；拒绝链接/根；POSIX `chmod`，Windows 映射只读位 |
| `set_times_path(rel, mtime)` | 0..253402300799；拒绝链接/根；POSIX `utimensat` 只改 mtime，Windows `SetFileTime` |

所有操作成功后都会 `rebuild()` 刷新树；失败时尽量 `rebuild()` 并返回错误（`err_out`），避免内存树静默落后于磁盘。

**POSIX 实现（R2 加固）**：不再用拼接好的路径字符串直接做 `mkdir/chmod/touch/remove/rename/times`，而是从 `open(root, O_RDONLY|O_DIRECTORY|O_CLOEXEC)` 开始，用 `openat(O_NOFOLLOW|O_DIRECTORY)` 逐段打开父目录（中间任一符号链接/非目录直接失败），再用 `*at` 系统调用：
- `mkdirat` + `openat(O_NOFOLLOW|O_DIRECTORY)` 验证每一级（`--parents`）；
- `fstatat(AT_SYMLINK_NOFOLLOW)` 检查最终项；`fchmod`/`fchmodat` 回退、`utimensat(AT_SYMLINK_NOFOLLOW)`、`openat(O_NOFOLLOW)` 创建/touch；
- 递归删除用 `openat(O_NOFOLLOW|O_DIRECTORY)` 打开子目录，`unlinkat` 删除文件和 `AT_REMOVEDIR` 删除目录；全程不跟随符号链接；
- 改名用 Linux `renameat2(RENAME_NOREPLACE)`（不可用时回退为 `fstatat` 检查 + `renameat`），在系统调用层面拒绝覆盖已有目标。
因此路径替换型 TOCTOU 在 POSIX 上被显著收敛（仅 `chmod` 对无法打开的条目回退 `fchmodat` 仍保留极小窗口）；`--` 终止符可保护以 `-` 开头的名字。

## 4. CLI

### 4.1 `file tree`（旧契约 + 选项）

```
file tree [dir] [options]
```

无选项保持旧输出：首行 `dir`；子项 2 空格/层；目录 `/`；链接/junction `@`；退出码=后代条目数（>INT_MAX 截断），错误诊断写 stderr、`silent` 抑制。

| 选项 | 含义 |
| --- | --- |
| `--depth N` | 0=只看根；N=最大层数（0..4096）；默认不限（硬上限 4096） |
| `--limit N` | 最大节点数（1..2,000,000；默认 1,000,000）；超限记 `truncated` |
| `--follow` | 跟随符号链接/junction（已访问 `(dev,ino)` 防环，环节点标 `cycle`） |
| `--no-hidden` | 跳过点文件/目录（POSIX）或 `FILE_ATTRIBUTE_HIDDEN`（Windows） |
| `--attrs` | 行尾追加 `[kind=... size=... mode=... mtime=... target=...]` |
| `--json` | 输出完整 JSON（root/options/stats/hash/errors/tree；含每个节点全部属性） |
| `--sort name|size|mtime|none` | 子项排序：名称字节序（默认）/大小降序/mtime 新→旧/枚举序 |

### 4.2 `file ftree`（文件树管理与查询）

```
file ftree <command> <dir> [args] [options]
```

| 命令 | 语法 | 输出/行为 |
| --- | --- | --- |
| `tree` | `ftree tree <dir> [options]` | 与 `tree` 相同的树输出（成功退出 0；构建诊断到 stderr） |
| `stat` | `ftree stat <dir> [options]` | 文本 `root=/entries=/files=/directories=/symlinks=/others=/bytes=/blocks=/max_depth=/errors=/truncated=/hash=` 或 JSON |
| `find` | `ftree find <dir> [pattern] [--type f|d|l] [--min-size N] [--max-size N] [--ignore-case] [--json]` | 匹配条目完整路径（pattern 支持 `*`/`?`；缺省 `*`；不匹配根；退出 0 即使 0 命中） |
| `lca` | `ftree lca <dir> <path1> <path2> [--json]` | `lca=<相对路径>/distance=/depth_a=/depth_b=` |
| `hash` | `ftree hash <dir> [--json]` | `hash=<16 位十六进制>`；快照包含 name/kind/flags/size/mode/mtime/link_target |
| `check` | `ftree check <dir> [--live] [--json]` | 内部不变量 +（`--live`）实时对比；`tree_check=ok` 或 `tree_check=fail issues=N` + `issue=` 行；失败退出 1 |
| `mkdir` | `ftree mkdir <dir> <rel> [--parents]` | 建目录；输出 `ftree_op=ok op=mkdir path=... entries=...` |
| `touch` | `ftree touch <dir> <rel>` | 创建/更新普通文件 |
| `remove` | `ftree remove <dir> <rel> [--recursive]` | 删文件/链接/空目录；递归不跟随链接 |
| `rename` | `ftree rename <dir> <rel> <newpath>` | 根内移动/改名（`newpath` 相对根）；不覆盖 |
| `chmod` | `ftree chmod <dir> <rel> <mode>` | 八进制 0..07777 |
| `times` | `ftree times <dir> <rel> <unix_time>` | 0..253402300799 |

通用选项：`--depth N --limit N --follow --no-hidden --attrs --json --sort ... --type ... --min-size --max-size --ignore-case --recursive --parents --live --help`；每个子命令只接受自身适用的选项，未知选项报错。`ftree --help` 打印完整用法。构建期错误写 stderr（`silent` 抑制），数据写 stdout；`ftree` 查询命令成功即退出 0，`check`/管理操作失败退出 1。

### 4.3 示例

```bat
file tree . --depth 2 --attrs
file tree src --json > tree.json
file tree root --follow --no-hidden --sort size
file ftree stat root
file ftree find root "*.cpp" --type f --min-size 1000
file ftree lca root dir1/sub/deep.txt dir1/f1.bin
file ftree hash root
file ftree check root --live
file ftree mkdir root new/sub --parents
file ftree touch root new/sub/a.txt
file ftree rename root new/sub/a.txt new/sub/b.txt
file ftree remove root new --recursive
```

## 5. 验证

Linux 主验证门禁（真实 `Cfile::deal_cmd` + `CfileTree`，`src/file` + `src/tree` + 共享最小 Object/Udata 桩）：

```bash
python3 ai/file-class/validation/file_tree_check.py            # 构建 + API + CLI + 差分
python3 ai/file-class/validation/file_tree_check.py --asan     # ASan/UBSan
python3 ai/file-class/validation/file_tree_check.py --debug    # _GLIBCXX_DEBUG
```

覆盖（2026-12-30，首轮基线）：

- **API 自测** `TREE_FILE_API pass=333 fail=0`（R5；R1 179 / R2 264 / R3 312）：构建/属性/遍历/路径/LCA/查询/复制/哈希/diff/check/选项/限额边界（1/2/5/17/18）/跟随防环/根链接/错误/漂移检测（chmod/增删后 `check(live)` 与 `diff`）/管理操作/符号链接拒绝/只读文件与目录。
- **CLI + 差分** `TREE_FILE_CHECK pass=225 fail=0`（R5；R1 166 / R2 190 / R3 217）：`tree` 默认格式与选项、`--attrs/--json` 全字段对照 Python `os.lstat`、`ftree` 全部子命令、随机目录树（6 棵）对照 `os.scandir/lstat` 与 `fnmatch`、特殊文件名（引号/反斜杠/制表/换行/中文/非 UTF-8 字节转义）、250 层深链及递归删除、不可读目录、跨根路径拒绝、根链接/悬空根、`--` 终止符、快照哈希路径无关、>4GiB 稀疏文件 64 位大小、JSON 可解析。
- ASan/UBSan 与 `_GLIBCXX_DEBUG` 下本轮 R5 复跑（根失败/宽限/新增损坏树测试前）为 331+217 全绿，R9 最终复跑以最新为准；fuzz ASan/debug quick 76/0。Windows 分支语法：`file_win_syntax_check.py` → `FILE_WIN_SYNTAX pass=2 fail=0`（`file.cpp` + `fileTree.cpp`，Win32 stub）。

### 5.1 模糊/属性测试（R5）

`python3 ai/file-class/validation/file_tree_fuzz.py [--quick] [--asan|--debug] [--seed N] [--ops N] [--args N]`：

1. **模型差分操作序列**：随机目录树（文件/目录/符号链接/点文件/空格名）上随机执行 `mkdir`/`mkdir --parents`/`touch`/`chmod`/`times`/`rename`/`remove`/`remove --recursive` 与经符号链接的越权尝试；每步核对 CLI 返回值、文件系统实际状态，并运行 `ftree check --live`；每 5 步用 `tree --json` 与 Python `os.lstat` 全字段对照。
2. **随机 CLI 参数**：从全部选项/子命令/非法值中随机组合调用，要求不崩溃、不挂起、退出码 0..255；成功且含 `--json` 的查询命令必须输出可解析 JSON。
3. 结合 `tree_main --api-selftest` 内的损坏树测试（label/value/parent/额外根/未拥有子节点/重复边/不可达 owned 节点）与 `_GLIBCXX_DEBUG`/ASan 复跑。

结果（seed 20261230）：默认 `ops=40,args=80` → **`TREE_FILE_FUZZ pass=170 fail=0`**；`--quick`（18/40）→ 76/0；`--asan --quick` 与 `--debug --quick` 均 76/0；完整 `file_tree_check.py` 在 ASan/UBSan 与 `_GLIBCXX_DEBUG` 下通过。

其他 R5 加固：**根目录打不开/读不出按 root 失败处理**（`tree`/`ftree` 退出非 0，不再“空树成功”）；`ftree remove` 在 fd 耗尽（RLIMIT_NOFILE=48、80 层、remove 递归）时返回明确错误而非崩溃/越权；宽目录 `--limit 50` 严格 50 节点；`--depth 10` 严格 11 节点且不标记 truncated；损坏树 `check` 逐类检出。

### 5.2 性能基准（R4）

`python3 ai/file-class/validation/file_tree_bench.py [--quick] [--files N --dirs M --deep K]` 以 `-O2` 构建并测量 API 与 CLI（取多次最小值）。基准 tree：`benchroot/` 下 200 目录 × 100 文件（20,000 文件，128B），另建 500 层深链；quick 模式 2,000 文件/20 目录/120 层。

**A/B（2,000 文件 / 20 目录 / 120 层，同一 fixture、同一 tree_main，R3 基线 vs R4 优化）**：

| 指标 | R3（`Ctree::contains` 每节点遍历 + 每节点扫父节点子表） | R4（`owned_nodes` 查找 + 子→父/前序/owned 计数校验 + 高度） | 提升 |
| --- | ---: | ---: | ---: |
| API `check` | 781.5 ms | **3.5 ms** | ~223× |
| API `stats`（`render_stats` 含快照哈希） | 1.5 ms | 1.1 ms | — |
| CLI `ftree check`（含进程+构建+JSON? 文本） | 807.7 ms | **24.2 ms** | ~33× |
| 深链 120 层 API `check` | 2.1 ms | **0.2 ms** | ~10× |
| API `build` / `hash` / `find` / `json` | 15.6 / 1.1 / 0.5 / 25.5 ms | 17.1 / 1.0 / 0.5 / 26.0 ms | 基本持平 |

**全量（20,000 文件 / 200 目录 / 500 层深链，`-O2`）**：

```text
API  entries=20201 build=667.4ms hash=15.5ms find=6.7ms copy=51.0ms check=50.4ms render=3.9ms json=254.4ms stats=14.4ms
CLI  tree_json=1037.3ms tree_attrs=716.3ms ftree_stat=722.7ms ftree_hash=713.0ms ftree_check=740.6ms ftree_find=703.2ms ftree_stat_json=715.0ms
DEEP levels=500 entries=502 build=61.8ms check=1.0ms hash=0.3ms render=0.3ms json=79.7ms
```

R9 最终复跑：`API entries=20201 build=852.4ms hash=16.1ms find=6.6ms copy=58.1ms check=53.6ms render=4.5ms json=315.1ms stats=17.1ms`；`CLI 0.63–1.22s`；深链 500 层 `build=64.8ms check=0.9ms json=76.6ms`（与 R4 差异来自机器负载）。

优化点（`src/file/fileTree.cpp`）：`check()` 不再对每个节点调用 `Ctree::contains()`（原实现每次 O(n)，整体 O(n²)），改用 `Ctree::owned_nodes` 查找；删除逐节点扫描父节点子表的 O(n²) 路径，改由“所有子→父指针一致 + 前序遍历 + `owned_nodes.size()==nodes.size()`”保证完整性；`refresh_stats()`/`check()` 的最大深度改用 `tree_.height()-1`（O(n)）；`find()` 仅在 `max_depth>0` 时计算深度；`lca_nodes/distance_nodes` 的归属检查用 `owned_nodes`。`check` 对 20k 节点从基线外推约 80s 降到 50ms。

**R9 最终复跑（最终源，含根错误统一 root 失败）**：`file_tree_check` 在 normal、ASan/UBSan、`_GLIBCXX_DEBUG` 三模式均 **API 333/0 + CLI/差分 225/0**；`file_tree_fuzz` 默认 **170/0**、`--quick --asan` 与 `--quick --debug` 各 **76/0**；`file_legacy_check` **63/0**；`file_win_syntax_check` **2/0**；严格编译 0 警告、cppcheck 0；全量基准见 §5.2。审计报告见 [`16-file-tree-audit.md`](16-file-tree-audit.md)。

**R8 全量回归**：`file` 侧 `file_tree_check` **333/225**、`file_tree_fuzz` 170/0、`file_legacy_check` 63/0、`file_win_syntax_check` 2/0、`file_tree_bench --quick`（check 4.6ms）、严格 `-Wall -Wextra -Werror -Wpedantic -Wconversion -Wsign-conversion -Wshadow` 0 警告、`cppcheck` 0 findings；仓库静态门禁 `codebase-map`/`vs_project_sync`（7645/7488、file 783/19）/`portability64`（errors=0，warning≤1）/`keyword_matrix`（22 语言）/`file_action_check`（74/73/73）/`action_table_style`（tables=15）/`command_catalog`/`kb_check`/`tree_matrix`/`objective_check` 全绿；`src/tree` 包全量回归：`TREE_ALGO 68077/0`（real_headers=29）、`actions_check 33/35`、`TREE_CLI 393/0`、`hardening_check ok`、`tree_demo 88/189`、`TREE_PAYLOAD 710/0`、`TREE_GENERIC 925/0`、`TREE_EXAMPLE 28/0`、`TREE_ROBUSTNESS 692/0`、`TREE_FUZZ normal 28260/0 + asan 7644/0`、`TREE_PAYLOAD_FUZZ normal 95520/0`、`TREE_BENCH 219/0 n=50k total_ms=2247`。另：根节点**任何**元数据/readlink/follow 错误（不仅 follow 悬空）现统一按 root 失败（`build` 返回 -1），R9 最终复跑确认。

**R7 数据/工具链同步**：修复 `kb_check.py actions` 只从 `file_action.i` 读 HELP 导致全部 `help=null` 的问题（HELP 宏按 AT-14 在 `file_action.h`，现在同时读取行与 HELP），重新导出 `data/actions.json`（**73 条，help 全部非空**）；`gen_cli_tables.py` 同步修复并重生成 `ai/file-class/notes/cli-action-table.md`（73 行）；`command_catalog.py all` 刷新 `commands.json/csv/help`（C-054 `tree` 行同步为 File Tree 选项）；`doc/file/file-class/tools/` 下的 `kb_check.py`/`command_catalog.py` 副本同步；导出文件保留 CRLF 以匹配仓库既有格式。README/KB21/KB18 的 43→73、行数等当前计数已对齐。

**R6 构建/依赖回归**：`src/file` 开始依赖 `src/tree` 后，除 `src/file/Makefile` 外，其余 50 个包含 `../file/*.cpp` 的包级 Makefile 都补入 `../tree/*.cpp`（`src/tree/Makefile` 自身已有 `*.cpp`，不重复）；`file_tree_win_syntax_check.py` 通过；`file_legacy_check.py`（smoke.ps1/security.ps1 的 POSIX 移植）**63/0**，确认旧命令无回归；`cppcheck` 对 `fileTree.cpp` **0 findings**（局部 `Frame` 与 `tree_map.h` 的 `Frame` 同名误报，改名 `BuildFrame` 消除）。

Windows：`ai/file-class/validation/build.ps1` 已把 `fileTree.cpp` 与 `src/tree/*.cpp` 纳入 `file_class_test.exe` 及 `file_tree_test.exe`；`file_win_syntax_check.py` 用 `WINDOWS_OS=1` + 最小 Win32 头做语法/类型检查（R3 新增，通过），Windows 分支仍未经真实 MSVC 运行（本仓库 Linux 会话无法执行），属已知限制。

## 6. 已知限制（与实现同步，不隐藏）

1. **Windows 未实跑**：符号链接/junction 读取与 `MoveFileExA` 等仅在代码层实现；ANSI Win32 API 的 `MAX_PATH`/非 ACP 路径限制沿用仓库既有约定。
2. **TOCTOU**：POSIX 已改用 `openat(O_NOFOLLOW)` 逐段解析 + `*at` 操作把窗口收敛到系统调用层；`chmod` 在条目不可打开时回退 `fchmodat` 仍有极小窗口；Windows 仍按路径调用（未实跑）。
3. **符号链接/重 parse 操作**：`chmod/times/touch` 拒绝链接；`remove` 删除链接本身而不跟随；`--follow` 下同一目录被多个链接指向时只展开一次，其余标 `cycle`。
4. **快照哈希字段**：名称、kind、flags（排除 transient `error`）、size、mode、mtime、Windows 属性、link target；不含 atime/ctime/dev/ino/uid/gid（避免读操作/跨卷复制改变快照）；根节点名称参与哈希，跨根名比较请用 `diff`。
5. **非 UTF-8 文件名**：`--json` 输出对非法 UTF-8 字节做 `\u00XX` 转义以保证 JSON 合法；文本输出按原始字节写 stdout（与旧 CLI 一致）。
6. **内存/描述符**：每个节点 = `tree_node` + 一份 `FileTreeMeta` + 名称/链接目标；`max_entries` 上限 200 万；排序模式 `size/mtime` 需先收集当前目录全部候选（单个大目录内存正比于目录项数）；POSIX 递归删除每层持有一个目录 fd，极深目录受进程 `RLIMIT_NOFILE` 限制（EMFILE 显式报错；250 层已测试）。
7. **`ftree` 选项语法**：固定位置参数 + `--opt value`（不支持 `--opt=value`、短选项合并）；默认只把 `file tree` 的旧无选项行为视作兼容承诺。
8. **平台**：POSIX 分支使用 `lstat/readlink/stat/opendir/futimens/utimensat/O_NOFOLLOW`；Windows 分支为独立实现（见 §2.1），未在真实 Windows 环境执行。

## 7. 变更登记

- 2026-12-30（file-tree 战役 R1）：新增 `CfileTree`/`fileTree.h/.cpp`、`ftree` 动作、`tree` 选项与 `ftree` 子命令；共享验证桩升级（Udata/Object 对齐 tree 包）；新增 Linux API+CLI 差分门禁；`vs_project_sync` 为 file 工程补入 `src/tree` 依赖；文档/KB/矩阵同步。
- 2026-12-31（file-tree 战役 R10）：收尾核对（工作区干净、远端与本地一致）；R1–R9 全部推送；审计报告 `16`、10 轮记录与最终门禁索引定稿。
- 2026-12-31（file-tree 战役 R9）：最终源 normal/ASan/debug 复跑 333/225；fuzz 170/0（ASan/debug quick 76/0）；legacy 63/0；win syntax 2/0；新增 `16-file-tree-audit.md`（10 轮审计/缺陷台账/安全模型/基准/残留限制）；文档计数 253、README 文档地图、codebase-map/tree_matrix 同步。
- 2026-12-31（file-tree 战役 R8）：全仓库门禁回归全绿（file 333/225、fuzz 170、legacy 63、win 2、strict/cppcheck 0；tree 12 项全绿；repo 静态门禁全绿）；根节点任意读取错误统一 root 失败（fileTree.cpp 4,476 行）；R8 文件门禁为补丁前构建，R9 最终复跑。
- 2026-12-31（file-tree 战役 R7）：修复动作 HELP 导出（读 `file_action.h`）并重导出 73 条 `actions.json`；重生成 `cli-action-table.md`；`commands.*` 同步 C-054；工具副本/README/KB 计数对齐。
- 2026-12-31（file-tree 战役 R6）：51 个 Makefile 补 `../tree/*.cpp` 依赖；新增 `file_legacy_check.py`（旧命令 POSIX 回归 63/0）；`cppcheck` fileTree 0 findings（`BuildFrame` 命名消除与 tree_map Frame 的误报）；复跑门禁 API 333 / CLI 225 / fuzz quick 76 / win syntax 2。
- 2026-12-30（file-tree 战役 R5）：模型差分操作 fuzz + 随机 CLI 参数 fuzz（`file_tree_fuzz.py`，默认 170/0、quick 76/0、ASan/debug 76/0）；API 损坏树 `check` 检出（label/value/parent/额外根/未拥有/重复边/不可达）；根目录打开失败按 root 失败；width `--limit 50`、`--depth 10`、fd 耗尽（RLIMIT_NOFILE=48）递归删除错误处理；API 333 / CLI 225。
- 2026-12-30（file-tree 战役 R4）：性能/规模；`check`/`refresh_stats`/`find`/LCA 复杂度优化（20k 节点 check 50ms）；新增 `file_tree_bench.py`（API+CLI+深链、`--quick`、JSON 输出）与 R3/R4 A/B 数据（2k 文件 check 781.5→3.5ms，CLI check 807.7→24.2ms）。
- 2026-12-30（file-tree 战役 R3）：`check()` 增加 value/size 与根 label 不变量；Windows 分支补 reparse 原属性检测、follow 标志、动态 `GetFinalPathNameByHandleA` 缓冲；新增 `file_win_syntax_check.py`（Win32 stub 编译 `file.cpp`/`fileTree.cpp` 通过）；新增 `glob_match`/`node_at`/`find`/truncated-copy/跨目录 rename/目录 chmod/times/锁目录失败/递归删符号链接目录等 API 与 CLI 测试（API 312 / CLI 217）。
- 2026-12-30（file-tree 战役 R2）：根 label 归一 `.`、快照路径无关（`dir`/`dir/`/`dir/.`/`.` 同哈希）、根隐藏位清零、根 `--follow` 失败按 root 失败；支持 `--` 终止符；POSIX 管理操作改为 `openat(O_NOFOLLOW)` + `*at`（`mkdirat`/`fstatat`/`fchmod`/`utimensat`/`unlinkat`/`renameat2(RENAME_NOREPLACE)`），递归删除不跟随链接；补限额边界、漂移/`diff`/`check(live)`、根链接、只读文件/目录、`--`、大稀疏文件与 250 层深链删除测试；`fileTree.cpp` 4,081→4,467 行，API 264 / CLI 190（normal/ASan/debug）。
