# 04 最小 git 实现与 C++ 落地参考

> 系列：`ai/kb/git-research/`（01 官方格式、02 git 源码、03 命令语义、04 最小实现）
> 关联任务：task-94（本文）、task-89（P106 `Ccode_vcs` 第一轮）、task-90（git↔code 映射与排程）、task-91/92/93（同系列 01/02/03）
> 定位：给"在 iwant 内实现一个最小 git 引擎"提供可执行的模块划分、C++ 类设计、兼容/偏离取舍与测试策略；**本文只是研究，不改任何代码**。
> 实测环境：Windows NT 10.0.19045（Windows 10）；PowerShell 5.1.19041.6456；**`git --version` = `git version 2.45.2.windows.1`**，路径 `C:\Program Files\Git\cmd\git.exe`，`git --exec-path` = `C:/Program Files/Git/mingw64/libexec/git-core`。实测日期 2026-12-01，临时目录均已清理。
> 结论速览：P0 八个命令必须引入 **tree/commit 对象 + index + refs 原子写**；P106 现有"`.code` + 无压缩 + SHA-256 + 文本 index + 裸写 refs"在自证语义上可行，但不具备 git 互读；若未来要 git 互读，最低成本路径是"stored-deflate zlib 写出 + index v2 全零 stat + `.git` 布局"，本文给出了全部实测依据。

---

## 0. TL;DR（给 Lead / P107 的 10 条结论）

1. **最小命令集 = 8 条**：`init / hash-object / cat-file / rev-parse / status / add / commit / log`。其中 `add`、`commit`、`log` 是 P106 当前（`src/code/code_vcs.h:37-42` 只有 `init/hash-object/cat-file/rev-parse/status/help`）的最大缺口。
2. **最小对象模型 = 3 类对象 + 2 个命名空间**：blob/tree/commit；refs（HEAD + `refs/heads/*`）与 index。tag、packfile、reflog、config、ignore、merge 全部可以推迟。
3. **模块按 5 层切**：CLI → 用例（add/commit/status/log）→ 数据模型（Tree/Commit/Index/Ref）→ 存储（Odb/Refs/Worktree）→ 基础（Hash/Hex/Path/AtomicFile）。
4. **C++ 落地可先保持 `Ccode_vcs` 单类**（与 P106 一致），R2 引入 tree/commit 时再按 iwant 约定拆 worker 类（各自文件、派生 `Object`、不实现 `deal_cmd`、动作表仍只在 `Ccode`）。
5. **zlib 可省**（P106 已省）。若要"git 能读我们的对象"，不需要完整 deflate：**zlib 头 `78 01` + deflate stored block + adler32** 即可，实测 git 2.45 能读取我们手工构造的 25 字节对象；不压缩的裸对象会被 git 拒绝（`inflate: data stream error (incorrect header check)`）。
6. **SHA-256 是 P106 的正确选择**：iwant 只有 SHA-256 实现（`src/math/sha.h`、`src/file/fileHash.h`），没有 SHA-1 摘要实现；git 2.45 也支持 `--object-format=sha256` 仓库（实测），可作为**对象身份 oracle**，即使我们的存储格式与 git 不同。
7. **packfile 必须推迟**：最小实现只做 loose objects；代价是无法读取 `git clone` 下来的 packed 仓库、无 gc；测试上用新初始化的仓库或 `git unpack-objects` 规避。
8. **index 可三级简化**：L0 无 index（CodeCrafters 的 write-tree 假设全部已暂存）→ L1 文本 index（P106）→ L2 git index v2。实测：**手工构造的 v2 index（stat 全零、无扩展、只保证 mode+oid+path+校验和正确）被 git 2.45 正常接受**（`ls-files`/`write-tree`/`status` 均可用），这给"简化 index 也可被 git 读"提供了依据。
9. **refs 原子写建议 R2 就做**：git 的锁文件协议是 `<ref>.lock`（`O_CREAT|O_EXCL`）→ 写入 → `rename` 覆盖；并遵守"先写对象、最后更新 ref"的提交顺序，避免悬空引用。
10. **本机 `git.exe` 可以作为 oracle 直接使用**（已实测），但必须隔离全局配置、固定身份/时间、关闭 `core.autocrlf`，且 PowerShell 5.1 处理二进制要用 `cmd /c ... < in > out`；oracle 只能比"对象身份/内容/语义"，不能比自定义输出文本与 index 原始字节。

---

## 1. 最小可用 repo：命令面与数据流

### 1.1 P0 八个命令的最小语义（含本机 git 2.45 实测）

| 命令 | 最小语义 | 读/写 | 依赖模块 | 本机 git 实测（2026-12-01） | P106 覆盖 |
| --- | --- | --- | --- | --- | --- |
| `init [dir]` | 建目录骨架：objects、refs/heads、HEAD、index；已存在时幂等 | 写 | Repo | `Initialized empty Git repository in .../.git/`，exit 0；再执行 `Reinitialized existing Git repository in ...`，exit 0；`HEAD` 内容 `ref: refs/heads/master` | `cmd_init`（`code_vcs.h:37`） |
| `hash-object [-w] <file>` | 文件字节 → `blob` 对象，返回 oid；`-w` 落盘 | 读文件/写对象 | Odb+Hash | `hello\n` 的 blob oid = `ce013625030ba8dba906f756967f9e9ca394464a`，与 SHA-1(`blob 6\0hello\n`) 实测一致；落盘对象首字节 `78 01`（zlib） | `cmd_hash_object`（`:38`），SHA-256、无压缩 |
| `cat-file -t/-s/-p <oid>` | 读对象，输出类型/大小/payload（`-p` 原样） | 读对象 | Odb | `-t` → `blob`，`-s` → `6`，`-p` → `hello`；坏 oid：`fatal: Not a valid object name ...`，exit **128** | `cmd_cat_file`（`:39`），仅 blob |
| `rev-parse <rev>` | 名称→oid：`HEAD`、`refs/heads/<b>`、`<b>`、完整/短前缀 oid | 读 refs/objects | Refs+Rev | `HEAD` 输出 40 hex；`rev-parse nope` 先原样打印 `nope` 再 fatal，exit **128**；`HEAD^{tree}` 可用 | `cmd_rev_parse`（`:40`），HEAD/master/oid |
| `status [--short]` | 三区比较：HEAD tree ↔ index ↔ worktree；输出 XY 码 + untracked | 读全部 | Status+Index+Tree | 实测：`A  a.txt`（暂存新增）、` M a.txt`（已跟踪修改）、`?? b.txt`（未跟踪）、`AD d.txt`（暂存新增后又删除）；正常 exit **0**；非仓库 `fatal: not a git repository ...`，exit **128** | `cmd_status`（`:41`），仅 untracked/modified 计数 |
| `add <path>` | 文件→blob 落盘；更新 index | 读文件/写对象+index | Odb+Index | `git add` exit 0；随后 `status --porcelain` 为 `A  a.txt`；index 头 `DIRC`、version 2、count=1 | 无 |
| `commit -m <msg>` | index→tree；`tree+parent(s)+author+committer+空行+msg`→commit；最后更新 HEAD 指向的 ref | 写对象+refs | Tree+Commit+Refs | 实测 commit 对象正文 4 段（tree/parent/author/committer），`[master (root-commit) 598b2ae] first commit`，exit 0 | 无 |
| `log` | 从 HEAD 沿 parent 链遍历，打印 oid + 首行消息 | 读 objects+refs | Commit+Rev | `git log --oneline` → `598b2ae first commit`；`--format='%H|%s|%an|%ae'` 可脚本化 | 无 |

> 注：`git cat-file <type> <object>` 是旧式语法；`git cat-file -p` 才是常用形式。`rev-parse` 在参数无法解析时会把参数原样打到 stdout 再 fatal（实测），我们的实现不必模仿这个"副作用"，但 oracle 对比时要以退出码/最终值为准。

### 1.2 端到端数据流（最小实现视角）

```
init            mkdir repo/.code/{objects,refs/heads}
                HEAD = "ref: refs/heads/master\n"
                index = 空（文本 0 行 / v2 空表）

hash-object -w  file bytes
                -> object = "blob <len>\0" + bytes      # 对象信封
                -> oid = SHA-256(object)                # 先有对象名，再落盘
                -> .code/objects/<oid[0:2]>/<oid[2:]>

add <path>      blob_oid = hash-object -w(path)
                -> index[path] = blob_oid               # 只有 path + oid 的最小索引

commit          entries = index 按 path 排序
                -> 逐级聚合：tree = serialize(entries)   # 目录递归 + 排序规则
                -> tree_oid = write_object("tree", tree)
                -> commit = "tree <tree_oid>\n"
                            "parent <head_oid>\n"         # 首提交省略
                            "author Name <mail> <ts> <tz>\n"
                            "committer Name <mail> <ts> <tz>\n"
                            "\n" + message
                -> head_ref = resolve(HEAD)               # "ref: refs/heads/master" -> 该 ref
                -> 原子写 refs/heads/master = commit_oid  # 先写对象，最后写 ref

log             oid = resolve(HEAD)
                while oid: 打印 oid + 首行消息; oid = commit.parents[0]

status          对每个 index 项 + 工作区文件做三方对比：
                HEAD tree vs index  -> X（A/M/D）
                index vs worktree   -> Y（M/D/空）
                worktree 中不在 index 的 -> "??"

rev-parse       HEAD / refs/heads/<b> / <b> / 完整 oid / 唯一短前缀 -> oid

cat-file        oid -> 读对象信封 -> 校验 type/size -> -t/-s/-p 输出
```

**三区模型**是最容易在实现里"省掉"却省不掉的：没有 index，`add` 的语义无处落脚，`status` 也无法区分"已暂存修改"和"未暂存修改"。

### 1.3 三个参考实现的对照（决定抄什么、不抄什么）

| 维度 | wyag（Write yourself a Git） | CodeCrafters Build your own Git | 本方案建议 |
| --- | --- | --- | --- |
| 语言/规模 | Python 3.10，约 983 行（官网） | 多语言 starter，按 stage 递进 | C++11，iwant `src/code` 包 |
| 命令覆盖 | 15 个：init/add/rm/status/commit/log/cat-file/hash-object/ls-files/ls-tree/rev-parse/show-ref/checkout/tag/check-ignore | 7 个 stage：init、读 blob、写 blob、读 tree、写 tree、commit-tree、clone；**没有 add/commit 这两个 porcelain** | P0 8 条 + 后续 ls-tree/ls-files |
| 索引 | 完整实现 index v2 的读/写（§8-§9） | **不实现 index**：write-tree 阶段"假设工作区全部已暂存" | L1 文本 index（P106 现状）→ 可选 L2 v2 |
| 提交 | 实现 `commit`：由 index 写 tree + commit 对象 | 只有 `commit-tree`（自己给 tree oid 和 parent） | R2 实现完整 `commit` |
| 引用 | 有 refs 读写、`show-ref`、`object_find`/`rev-parse` | 无（clone 后由传输协议落 refs） | P0 实现 HEAD + heads |
| 网络/克隆 | 不做 packfile（书中 §4.8 明确"太复杂"），无 clone | 最后一个 stage：clone（packfile + transfer protocol，最难） | **明确不做** |
| Windows | 明说"不知道在 Windows 上会怎样"，测试脚本要求 bash | 平台无关，但 tester 在服务端 | Windows 是主战场，测试必须自建（见 §4） |
| 测试方法 | **用真实 git 做 oracle**，逐命令 `cmp` 输出（`wyag-tests.sh`） | 平台 tester 隐藏用例 | 同 wyag 思路：对象身份/内容用 git.exe 对比（§4.6） |

结论：
- **对象层、tree/commit 序列化、index v2 布局、refs 解析**可以直接参考 wyag 的"自底向上、每章一个命令"的骨架；
- **阶段划分**参考 CodeCrafters（先对象、后高层命令），但它的 write-tree 简化（无 index）不能照抄到 `add/commit`；
- **命令输出/退出码的行为**以 git 2.45 实测为准（详见同系列 03-commands.md），不要追求 UI 完全一致。

---

## 2. 模块划分与 C++ 类设计建议

### 2.1 分层（依赖只能向下）

```
L5 CLI / 输出层        vcs 子命令解析、vcs_* 输出行、退出码、help
L4 用例层              add / commit / status / log / rev-parse / hash-object / cat-file
L3 数据模型层          VcsTree / VcsCommit / VcsIndex / VcsRef / 身份与时间
L2 存储层              Odb（对象库） / Refs（引用） / Worktree（工作区遍历）
L1 基础层              Hash（SHA-256）/ Hex / Path / AtomicFile / 错误码与错误行
```

约束：
- L4 不得直接拼 `.code/objects/...` 路径，只能通过 L2；
- L2 不得依赖 L3（Odb 只认 `type` + `payload` 字节，不知道 tree/commit 语义）；
- L1 不依赖任何业务对象；
- 所有路径拼接集中在 `Repo`/`Path`，禁止散落的字符串拼接（AGENTS 路径长度上限 4096、组件 255）。

### 2.2 模块表（建议文件与关键 API）

| 模块 | 职责 | 关键 API（建议签名，返回 0/-1） | 依赖 | 建议落点 |
| --- | --- | --- | --- | --- |
| Repo | 向上发现仓库、init 目录骨架、路径计算、写 `config`（可选） | `int find(std::string &root)`、`int create(const std::string &dir)`、`std::string object_path(oid)` | Util | `code_vcs_repo.*` |
| Odb | 对象信封（`"<type> <size>\0"`）的序列化/校验/哈希/落盘/读取 | `int write(const std::string &type, const std::vector<unsigned char> &payload, std::string &oid)`、`int read(oid, std::string &type, std::vector<unsigned char> &payload)`、`int exists(oid)` | Hash/Util | `code_vcs_odb.*` |
| Refs | HEAD 符号引用、`refs/heads/*` 解析/更新（原子）、名称校验 | `int resolve(const std::string &rev, std::string &oid)`、`int update_head(const std::string &oid)`、`int update(const std::string &ref, const std::string &oid)` | AtomicFile | `code_vcs_refs.*` |
| Index | L1 文本 `"<oid> <path>"` 的读写/增删/查找；L2 预留 v2 编解码 | `int load(std::map<std::string,std::string> &idx)`、`int save(...)`、`int put(path, oid)`、`int remove(path)` | Util | `code_vcs_index.*`（P106 内联，R3 可迁） |
| Tree | index→tree 的递归构建、tree 解析、排序、`ls-tree` | `int build(const std::map<...> &idx, std::string &tree_oid)`、`int parse(oid, std::vector<VcsTreeEntry> &out)` | Odb | `code_vcs_tree.*` |
| Commit | commit 对象构建/解析、身份与时间、首父遍历 | `int build(tree_oid, parents, ident, msg, std::string &oid)`、`int parse(oid, VcsCommit &out)`、`int first_parent(commit, std::string &parent)` | Odb | `code_vcs_commit.*` |
| Status | 工作区遍历（跳过 `.code`）、三方比较、XY 码 | `int scan(std::vector<VcsStatusItem> &out)` | Index/Tree/Worktree | `code_vcs_status.*` |
| Rev | 名称→oid（HEAD/refs/heads/x/x/完整 oid/唯一短前缀） | `int parse(const std::string &name, std::string &oid)` | Refs/Odb | `code_vcs_rev.*` |
| Worktree | 目录遍历、路径归一化、跳过特殊文件、深度上限 | `int walk(const std::string &rel, callback)` | Path | `code_vcs_worktree.*` |
| Util | hex 编解码、原子写、路径校验、错误行 | `hex_encode/hex_decode`、`atomic_write(path, data, n)`、`path_join`、`valid_ref_name` | 无 | `code_vcs_util.*` |

> 以上是建议的**长期**拆分；P106 Round 1 继续用单文件 `code_vcs.h/.cpp`（`code_vcs.h:24-61` 已列出 `find_repo/object_path/resolve_rev` 与对象、status 辅助函数）完全合理，避免过早拆包。拆分触发点：R2 引入 tree/commit 后单文件超过约 800 行，或 `cmd_*` 超过 6 个。

### 2.3 C++ 类设计（对齐 iwant 约定）

| 类/结构 | 文件 | 职责 | 基类 | 备注 |
| --- | --- | --- | --- | --- |
| `Ccode_vcs` | `src/code/code_vcs.*` | 外观 + CLI 分发（`run()`） | `Object` | **不是命令对象**：`deal_cmd` 仍只在 `Ccode`；R2 由 `Ccode` 的 `vcs` 动作路由（动作表/枚举扩容归 Lead，按 `AGENTS.md` §2 第 4 条） |
| `Ccode_vcsRepo` | `code_vcs_repo.*` | 仓库发现/init/路径 | `Object` | `find_repo()` 从 `code_vcs.h:44` 迁出 |
| `Ccode_vcsOdb` | `code_vcs_odb.*` | 对象读写/哈希 | `Object` | 内含 `Csha`/`CfileHash` 的使用策略 |
| `Ccode_vcsRefs` | `code_vcs_refs.*` | refs 解析/原子更新 | `Object` | HEAD 符号引用解析放这里 |
| `Ccode_vcsIndex` | `code_vcs_index.*` | index 编解码 | `Object` | L1/L2 两套 codec 用 `mode` 字段切换 |
| `Ccode_vcsTree` | `code_vcs_tree.*` | tree 序列化/排序/解析 | `Object` | 排序比较器单独静态函数 |
| `Ccode_vcsCommit` | `code_vcs_commit.*` | commit 构建/解析 | `Object` | 身份与时间解析独立函数 |
| `Ccode_vcsStatus` | `code_vcs_status.*` | 工作区遍历/XY | `Object` | 深 128 上限、不跟随 junction/symlink |
| `Ccode_vcsRev` | `code_vcs_rev.*` | 名称解析 | `Object` | 短前缀唯一性扫描 |

数据结构建议（放 `code_vcs_types.h` 或各 worker 头）：

```cpp
struct VcsObject { std::string type; std::vector<unsigned char> payload; };

struct VcsTreeEntry {
    std::string mode;      // "100644" / "100755" / "40000"（目录，注意不是 "040000"）
    std::string name;      // 单段文件名，不含 '/'
    std::string oid_hex;   // 64 hex（SHA-256）或 40 hex（SHA-1）
};

struct VcsIndexEntry {
    std::string oid_hex;
    std::string path;      // 仓库根相对路径，'/' 分隔
    unsigned int mode;     // 100644 / 100755；L2 需要；L1 文本 index 可省略
};

struct VcsIdentity { std::string name; std::string email; long long timestamp; std::string tz; };

struct VcsCommitInfo {
    std::string tree_oid;
    std::vector<std::string> parents;  // 0..n
    VcsIdentity author;
    VcsIdentity committer;
    std::string message;
};
```

设计要点：
1. **oid 在公共 API 用 hex `std::string`**（与 P106 现状一致），只在 tree/index/二进制边界转 32/20 字节；新增 `hex_decode/hex_encode` 两个 util 函数，拒绝奇数长度/非 hex 字符。
2. **对象信封只允许 4 种类型**（`blob/tree/commit/tag`），最小实现只写前 3 种；`tag` 只读兼容或直接拒绝（需在文档/help 写明）。
3. **错误协议**：内部函数返回 `0` 成功、`-1` 失败（`AGENTS.md` §2 第 6 条：`<0` 失败，`==0` 成功，`>0` 结果，禁止把字节数/oid 当状态码）；CLI 层把失败映射为退出码 `1`（P106 `run()` 已是 0/1，`code_vcs.h:34`）。错误行统一 `vcs_error: <msg>`，写 stderr，不再附加调试打印。
4. **无全局可变状态**；`Ccode_vcs` 成员只保留 `cwd/repo_root/repo_dir`（`code_vcs.h:27-29`），worker 由 `run()` 内栈上创建或 `this` 持有，避免跨命令残留。
5. **文件 I/O 一律 stdio + 返回值检查**（`fopen/fread/fwrite/fflush/fclose`），遵循 `CfileHash::sha256_hex` 的检查风格（`src/file/fileHash.cpp:153-179`）；禁止 `system()/popen()`（`AGENTS.md` §6）。
6. **路径**：统一 `'/'`，拒绝 `\0`、绝对路径、`.`/`..`/`.code`/`.git` 段；单段 ≤255、总长 ≤4096；Windows 上大小写不敏感（去重按 `tolower` 会比较保守，明确写"大小写冲突需实测确认"）。

### 2.4 核心算法伪代码（可直接翻译成 C++）

**2.4.1 写对象（Odb::write）**

```cpp
// type ∈ blob/tree/commit；payload 是对象内容（不含信封）
std::vector<unsigned char> obj;
obj = type + " " + decimal(payload.size()) + '\0' + payload;
std::string oid = sha256_hex(obj.data(), obj.size());     // 小写 64 hex
std::string path = repo_dir + "/objects/" + oid.substr(0,2) + "/" + oid.substr(2);
if (!exists(path)) {                                       // 对象不可变，已存在即成功
    if (mkdir_p(dirname(path)) != 0) return -1;
    if (atomic_write(path, obj.data(), obj.size()) != 0) return -1;  // 同目录临时文件+rename
}
return 0;
```

**2.4.2 读对象（Odb::read）**

```cpp
// 1) 读文件到内存（上限 64 MiB，P106 既有约束；超限报错）
// 2) 若是 git 兼容模式：先 zlib inflate（见 §3.2；最小实现可只支持自家 raw 存储）
// 3) 解析信封：找第一个 ' '，再找第一个 '\0'；type 只接受 blob/tree/commit/tag
// 4) size = decimal(type 与 '\0' 之间)，必须等于 payload.size()，否则 -1
// 5) 校验可选：重新计算 hash 与文件名一致（cat-file 默认不必；fsck 才做）
```

**2.4.3 index 写入（L1 文本，P106 现状；L2 见 §3.5）**

```text
# L1 格式（每行）：
<64hex-oid> <path>\n        # path 相对仓库根，'/' 分隔，按 path 排序写出

# 语义
add:    读文件 -> write_object("blob") -> 覆盖/插入该 path 行 -> save
status: load 成 std::map<path, oid>；遍历工作区（跳过 .code）做比较
```

**2.4.4 由 index 构建 tree（递归）**

```text
build(dir_entries):
    entries = []
    for name in 当前层名字集合:
        if name 是子目录: oid = build(子目录); mode = "40000"; type = "tree"
        else:            oid = index[dir/name];  mode = "100644" 或 "100755"
        entries.push({mode, name, oid})
    sort(entries, tree_sort_key)          # 见下
    payload = for e in entries: e.mode + " " + e.name + '\0' + raw32(e.oid)
    return write_object("tree", payload)
```

**tree 条目排序规则**（实测确认，最容易写错）：
- 按名字的**字节序**排序（`memcmp`，不区分 locale、不特判 `'/'`）；
- **目录条目比较时视作名字后加 `'/'`**（即 "foo" 目录按 "foo/" 比较）。
- 实测（git 2.45，`git cat-file tree` 原始字节）：同一层有文件 `d.txt`、目录 `d`、文件 `d0.txt` 时，顺序是 `d.txt` → 目录 `d` → `d0.txt`：`'.'(46) < '/'(47) < '0'(48)`，因此 "d.txt" 在 "d/" 前、"d/" 在 "d0.txt" 前。
- 原始 tree 里**目录 mode 是 `40000`（5 字符）**；`git cat-file -p`/`git ls-tree` 的**展示**才是 6 字符 `040000`。实测 tree 原始字节：`31303036343420612e74787400 <20B oid> 34303030302073756200 <20B oid>`（即 `100644 a.txt\0...40000 sub\0...`）。

**2.4.5 构建 commit（字段顺序即身份，不能改）**

```text
content = "tree " + tree_oid + "\n"
for p in parents: content += "parent " + p + "\n"
content += "author " + name + " <" + email + "> " + dec(ts) + " " + tz + "\n"
content += "committer " + name + " <" + email + "> " + dec(ts) + " " + tz + "\n"
content += "\n" + message            # message 以 "\n" 结尾（git commit -m 实测如此）
oid = write_object("commit", content) # 再原子更新 HEAD 指向的 ref
```

- `author` 与 `committer` 可以相同（最小实现先相同）；`gpgsig`/`mergetag`/`encoding` 一律不写。
- **同样的 tree+parent(s)+author+committer+message 必须得到同一个 oid**；字段顺序/空格/时间格式任何变化都会改变 oid（wyag 的"对象身份第二条规则"）。
- 时间戳用 **Unix 秒 + 时区偏移**（如 `1700000000 +0800`，实测 git 2.45 输出）；最小实现可用 `time(nullptr)` + 本地时区，测试用环境变量固定。

**2.4.6 refs 原子更新（建议 R2 就做，见 §3.6）**

```text
oid = commit_oid
head = read_text(repo/.code/HEAD)                  # "ref: refs/heads/master\n"
if starts_with(head, "ref: "):
    ref = head.substr(5) 去空白
    path = repo/.code/ + ref                       # refs/heads/<branch>
else:
    path = repo/.code/HEAD                          # detached（最小实现可先拒绝）
lock = path + ".lock"
fd = open(lock, O_CREAT|O_EXCL|O_WRONLY, 0666)     # 已存在 -> 并发写，报 vcs_error: ref locked
write(fd, oid + "\n"); fflush; fsync/_commit; close
rename(lock, path)                                  # Windows: MoveFileEx(REPLACE_EXISTING)/ReplaceFile
```

**2.4.7 status 的三方比较（XY 码）**

| X（HEAD↔index） | Y（index↔worktree） | 含义 | git porcelain 实测样例 |
| --- | --- | --- | --- |
| `A` | 空 | 暂存新增 | `A  a.txt` |
| 空 | `M` | 已跟踪、仅工作区修改 | ` M a.txt` |
| `A` | `D` | 暂存新增后又被删除 | `AD d.txt` |
| 空 | `?`（未跟踪） | 不在 index | `?? b.txt` |
| `D` | 空 | 暂存删除（`git rm`） | 需实测确认（本文未跑） |

实现顺序：先 load index；遍历工作区（跳过 `.code`）计算每个 path 的当前 blob oid（**注意：只 hash 一次并缓存**）；再与 index 比较得 Y；再与 HEAD tree 的平坦化结果比较得 X；未出现在 index 的记为 `??`。最小实现可以只输出 `??/M/A/D` 子集，**不要把未实现的码静默输出成空格**。

**2.4.8 rev-parse**

```text
resolve(name):
    name == "HEAD"          -> 读 HEAD，若是 "ref: ..." 则递归解析该 ref，否则直接是 oid
    name 以 "refs/" 开头    -> 读对应 ref 文件
    否则 name 是分支名      -> 读 refs/heads/<name>
    否则像 oid（40/64 hex） -> 校验 objects/<前2>/<后> 存在
    否则唯一短前缀          -> 扫 objects 目录（最小实现可推迟）
    失败 -> vcs_error: unknown revision: <name>
```

### 2.5 复用 iwant 现有设施（实测存在性）

| 需求 | 现有设施 | 位置 | 用法/注意 |
| --- | --- | --- | --- |
| SHA-256（内存） | `Csha::sha256(const uint8*, uint64)`、`Csha::sha256(msg,len,digest)` | `src/math/sha.h:67-75,86-89`；`src/math/sha.cpp:70-73,590` | 栈上 `Csha sha; sha.sha256(data,len);` 后取 `digest.digest_256` 转 hex；**可避免临时文件**（`code_vcs.h:23` 现计划"用 CfileHash::sha256_hex 对临时文件哈希"，建议 R2 改为内存版） |
| SHA-256（文件） | `CfileHash::sha256_hex(char*, char*, size_t)` | `src/file/fileHash.h:16`；`src/file/fileHash.cpp:153-179` | 只适合整文件；chunk 1 MiB；需 out_size ≥65 |
| 读文件并检查 | stdio 模式 | `src/file/fileHash.cpp:163-169` | `fopen/fread/fclose` 全检查；短读即错误 |
| 原子写 | iwant 既有约定 | `AGENTS.md` §6 | 同目录独占创建临时文件 → 写入 → `fflush`→`_commit/fsync` → `rename`；Windows `rename` 不能覆盖已存在文件，用 `MoveFileEx(..., MOVEFILE_REPLACE_EXISTING)` 或 `ReplaceFile` |
| 返回码 | iwant 约定 | `AGENTS.md` §2 第 6 条 | `<0` 失败、`0` 成功、`>0` 结果；新代码禁止重载结果值为状态 |
| 独立自测 main | 项目惯例 | `AGENTS.md` §2 第 8 条 | `//#define CODE_VCS_TEST 0//1` + guarded `main`；`code_vcs.h` 目前**没有**测试 main，建议 R2 补 |
| 风格 | tabs/Allman/`this->`/`#if WINDOWS_OS` | `AGENTS.md` §2 第 7 条 | 平台分支用宏不要 `#ifdef` |

> 注意：`Csha::sha256(const uint8*, uint64)` 写入 `this->digest`（union，`sha.h:42-49`），取 `digest_256` 的 32 字节；`Csha::sha256(msg,len,digest)`（`sha.cpp:590`）可直接写调用方缓冲。二者都是成员函数，需实例；`sha.cpp:909` 的测试 main 已有 `Csha sha;` 栈上使用的先例。**R2 落地前需实测**：在 `Ccode_vcs` 内构造 `Csha` 是否触发 `Object` 基类的任何副作用/全局注册（从现有用法看应无，但按 AGENTS"需实测确认"标注）。

### 2.6 分轮落地路线（建议给 Lead 排 P107+）

| 轮次 | 新增能力 | 关键文件 | 验收（可测） |
| --- | --- | --- | --- |
| R1 = P106（进行中） | `.code` 骨架；SHA-256 blob；init/hash-object/cat-file/rev-parse/status/help | `code_vcs.h/.cpp` | 现有独立编译 + 手工 CLI 输出 |
| R2 = P107（建议） | tree/commit 对象；`add`；`commit`；`log`；refs 原子更新；文本 index 增删；身份/时间（env 可覆盖） | + `code_vcs_tree/commit/index/refs.*` | 与 git sha256 oracle 的 blob/tree/commit oid 完全一致（§4.7 向量）；`log` 链正确；两次 commit 幂等 |
| R3 | `status` XY 完整；`rev-parse` 短前缀/`refs/heads`；`cat-file tree/commit`；`ls-tree`/`ls-files` | + `code_vcs_status/rev.*` | oracle 对照：树字节/oid、cat-file 内容、status 集合语义 |
| R4（可选，仅当要 git 互读） | git 兼容模式：`.git` 布局 + stored-deflate zlib + index v2 + SHA-1/SHA-256 开关 + `config` | + `code_vcs_codec.*` | `git -C repo status/cat-file/ls-files` 直接可读（§3.8 矩阵） |

---

## 3. 与 git 的兼容/偏离取舍

### 3.1 取舍总表

| 编号 | 决策 | 建议选择（P106/P107） | 收益 | 代价 | 何时可回退/升级 |
| --- | --- | --- | --- | --- | --- |
| T1 | loose object 是否 zlib 压缩 | **不压缩**（P106 现状，自定义 layout） | 零依赖、实现最短、可直接 hexdump 调试 | 与 git 对象不互读；磁盘约 2–4× | 若要 git 读：加 stored-deflate 写出（约 40 行，实测可行）；读 git 对象再加 inflate |
| T2 | 哈希 SHA-256 vs SHA-1 | **SHA-256**（P106 现状） | 复用 iwant 现有实现；无 SHA-1 新代码；更安全 | 默认 git 仓库（SHA-1）不能直接做 oracle；oid 宽度/提交文本/索引尾校验全为 64/32 字节 | 需要 SHA-1 时新增 ~120 行 SHA-1（或链 OpenSSL/BCrypt），并做 `VCS_OID_LEN` 开关 |
| T3 | packfile | **只做 loose objects** | 省掉整个 pack/idx/delta 子系统 | 不能读 clone 下来的 packed 仓库；无 gc；磁盘线性增长 | 未来只读 pack index v2（fanout/offset/delta）单独排期 |
| T4 | index | **L1 文本 index**（P106）；需要 git 互读时升 **L2 v2（stat 全零）** | L1 调试简单；L2 已被实测证明 git 可接受 | L1 非 git 可读；L2 每次 status 需全量重算 | 随时可加 L2 codec，L1 保留为 `--debug-index` |
| T5 | refs 写入 | **原子写（lock+rename）**，R2 必须 | 崩溃不产生半截 ref；并发写有互斥 | 代码量约 40–80 行；Windows rename 需专门处理 | 后续加 reflog/packed-refs |
| T6 | 命令输出/退出码 | 自定义 `vcs_*=` 行 + 0/1 退出码；不对齐 git 文本 | 可脚本化、稳定 | 不能直接套用 git 的 shell 消费脚本 | 需要时加 `--porcelain=git` 模式（单独排期） |
| T7 | Windows 行为 | 显式关闭 autocrlf/filemode 做测试；路径统一 `/`；大小写不敏感 | 行为可预测 | 与 Linux 仓库交互时 CRLF 风险 | 后续支持 `core.autocrlf` 等价配置 |
| T8 | 安全边界 | 64 MiB 单对象、深度 128、路径 4096/255、refname 校验、不跟随链接 | 与 AGENTS 一致 | 超大文件/极端仓库被拒 | 按需流式化（先不做） |

### 3.2 T1：zlib 可省，但"git 可读"有 40 行成本的中间方案

**git 的事实**（已核对）：
- loose object 文件 = **zlib 压缩**的 `"<type> <size>\0<payload>"`；Pro Git 的 Object Storage 一节给出了 Ruby `Zlib::Deflate.deflate(store)` 与写 `.git/objects/<sha[0:2]>/<sha[2:]>` 的完整过程；`hash-function-transition` 也明确"Loose objects use zlib compression"。
- 实测：我们让 git 写 `hello\n` 的 blob，落盘文件 21 字节，**首两字节 `78 01`**（zlib CMF/FLG），对象名 `ce0136...` 与 SHA-1(`blob 6\0hello\n`) 一致。
- 实测：把**未压缩**的 `"blob 7\0rawobj\n"` 直接放到 `.git/objects/...`，`git cat-file` 报 `error: inflate: data stream error (incorrect header check)` → `fatal: Not a valid object name ...`，exit 128。**所以"raw 存储"与"git 可读"不可兼得，除非加 zlib 外壳。**

**三条路线**（按成本排序）：

| 路线 | 写法 | 读法 | 是否 git 可读 | 代码量 |
| --- | --- | --- | --- | --- |
| A. 完全不压缩（P106 现状） | 直接写信封+payload | 直接读 | 否 | 0 |
| B. 最小 zlib 写出（推荐给"想被 git 读"） | zlib 头 + **stored** deflate block + adler32 | 若只读自家对象：仍直接读；若读 git 写出的对象：需要 inflate | **是**（实测） | 约 40–60 行 |
| C. 完整 deflate/inflate | 用 zlib / miniz / puff.c | 同左 | 是 | 第三方或 ~500 行 |

**B 的具体算法（实测有效）**：
- zlib 头：`0x78 0x01`（`0x78*256+0x01 = 30721` 能被 31 整除，满足 FCHECK）；
- deflate **stored block**：`BFINAL(1bit) BTYPE=00(2bit)` 补到字节边界 → 单字节 `0x01`（最后一块）或 `0x00`（还有后续）；随后 `LEN`（2 字节小端）、`NLEN`（`~LEN`，2 字节小端）、原始字节；单块原始数据最大 65535 字节，超过要分块，最后一块 `BFINAL=1`；
- 结尾 adler32（4 字节**大端**）：`a=1,b=0; for byte: a=(a+byte)%65521; b=(b+a)%65521; adler=(b<<16)|a`。
- **实测**：用上述规则手工构造 `"blob 7\0blocky\n"`（14 字节对象，zlib 流 25 字节），放入 `.git/objects/3b/cd4310...` 后，`git cat-file -p 3bcd4310...` 输出 `blocky`、`git cat-file -t` 输出 `blob`、exit 0。
- 读 git 写出的对象则必须实现/嵌入 inflate：Mark Adler 的 `puff.c`（zlib 贡献目录、公共领域、单文件、约 500 行）或 `miniz`（单文件 zlib 兼容）是低依赖选择；也可以直接用系统 zlib。libgit2 的做法是"系统 zlib 优先、可 `USE_BUNDLED_ZLIB=ON` 回退"（见其 README 的 `USE_BUNDLED_ZLIB`），可作为依赖管理参考。

> 结论：**P106 保持不压缩**（与 `.code` 自定义 layout 匹配）；若将来切到 `.git` layout，先实现 B 的写出即可让 `git cat-file/ls-files` 读取我们写的对象，inflate 留到"需要读 git 生成对象"时再补。

### 3.3 T2：SHA-256 vs SHA-1

**git 的事实**：
- 默认仓库仍是 SHA-1（`core.repositoryformatversion=0`），对象名 40 hex；
- SHA-256 仓库可通过 `git init --object-format=sha256` 创建（git 2.45 实测可用）：`core.repositoryformatversion=1`、`extensions.objectFormat=sha256`，对象名 64 hex；
- SHA-256 仓库里 commit/tree 内部引用的 oid 也是 64 hex（实测 commit 正文 `tree 96449e...`，64 hex）；index 尾部校验和 32 字节（实测 1 项 index 169 字节，`DIRC`、count=1，尾 32 字节）；
- git 设计文档 `hash-function-transition`：SHA-256 是官方选定后继；SHA-1 用 SHA-1DC 加固实现；SHA-256 仓库有格式扩展、兼容映射等一整套机制。

**iwant 的事实**（实测 grep）：
- 有 SHA-256：`src/math/sha.h`（`Csha`，含内存版 `sha256`）与 `src/file/fileHash.h`（`CfileHash::sha256_hex`）；
- **没有 SHA-1 摘要实现**：`src/` 里只有 `src/instruction/SHA1MSG1.h` 等 **x86 SHA 指令**包装类，不是 SHA-1 哈希算法。

**结论**：
- P106 选 SHA-256 是"少写代码 + 安全"的合理选择；
- oid 宽度必须常量化：`VCS_OID_LEN`（32 或 20）、`VCS_OID_HEX`（64 或 40）；受影响位置：tree 条目 raw oid、commit 的 `tree/parent` 行、index 尾部校验、refs 文件、目录短前缀、status 比较、日志输出；
- **oracle 影响**：默认 git（SHA-1）不能直接对比我们的 oid；用 `git init --object-format=sha256` 建仓库即可作为对象身份 oracle（实测 `git hash-object -t tree/commit --stdin` 能复算我们序列化的对象，不需要共享存储，见 §4.6）；
- 如果未来必须兼容默认 git：新增 SHA-1 实现（RFC 3174 约 120 行；或链 OpenSSL `SHA1()` / Windows CNG `BCryptHashData`），并在 `init` 时按 `--object-format` 写 `config`；注意 git 默认用 SHA-1DC 防碰撞变体，普通 SHA-1 对**非恶意内容**哈希结果一致，但若要复刻 git 的碰撞检测语义需专用实现（可先不承诺）。

### 3.4 T3：packfile 推迟

- git 的对象存储是"loose objects → packfile"两级：`git gc` 把 loose 合并成 `.pack` + `.idx`，pack 内用 OFS/REF delta 压缩；`clone/fetch` 下来的仓库**默认都是 packed**。
- 最小实现只做 loose：
  - 优点：对象读写就是"文件读写"，没有 copy/ref delta、没有 idx 二分查找、没有 zlib 流式解压；
  - 代价：
    1) 读不了 packed 仓库（对 oracle 测试影响很大：只能测"新 init + 本地写入"的仓库，或先 `git unpack-objects` 把 pack 展开，wyag §4.8 给了方法：把 `.pack` 移出 gitdir 后 `git unpack-objects` 会把 loose 写回；注意必须 move 不能 copy）；
    2) 没有 gc/repack，磁盘随历史线性增长；
    3) 无法实现 `clone/fetch/push`（这些也是 transfer protocol 的事，远超最小范围）。
- 建议在 README/help 明确写：**"不支持 packed 仓库"**，并在 `cat-file` 找不到对象时提示"可能是 packed object，请先 `git unpack-objects`"。
- 未来若做只读 pack 支持，最低范围是 `.idx` v2（fanout 表、排序 oid 表、CRC、偏移表）+ pack 内对象头解析 + delta 应用；`gitformat-pack` 有完整格式，属于独立里程碑。

### 3.5 T4：index 简化（三个级别 + 实测结论）

**git index v2 规范要点**（来自 gitformat-index）：

| 区域 | 内容 | 字节数 |
| --- | --- | --- |
| 头部 | `DIRC` + version(2) + entry count | 12 |
| 条目（每项） | ctime sec/ns、mtime sec/ns、dev、ino、mode、uid、gid、size（10×u32） | 40 |
| | oid（SHA-1 20 / SHA-256 32） | 20/32 |
| | flags（u16：bit15 assume-valid、bit14 extended(必须 0)、bit13-12 stage、bit11-0 name 长度；长度 ≥0xFFF 时存 0xFFF） | 2 |
| | path（相对仓库根、`/` 分隔、NUL 结尾） | 变长 |
| | 填充：条目补齐到 8 的倍数（保留 NUL） | 1–8 |
| 扩展 | 可选（`TREE`/`REUC`/`UNTR`…），首字节 `A-Z` 的可忽略 | 变长 |
| 尾部 | 对前面全部内容做哈希（SHA-1 20 / SHA-256 32） | 20/32 |

- 条目按 path 的**无符号字节序**排序；同名按 stage 排序；
- mode 字段：高 16 位 0，4-bit 类型（`1000` 普通文件、`1010` symlink、`1110` gitlink），3-bit 0，9-bit 权限（普通文件只有 0644/0755）；**目录不进入 index**。

**实测（关键）**：手工构造最小 v2 index：
- 头部 `DIRC`/v2/count=2；两个条目 `a.txt`、`b.txt`；
- **除 mode 外所有 stat 字段（ctime/mtime/dev/ino/uid/gid/size）全部写 0**，mode 写 `0x81A4`（100644）；
- 无任何扩展；尾部 SHA-1。
- `git ls-files --stage` → `100644 <sha> 0  a.txt` / `b.txt`，exit 0；
- `git write-tree` → 正常输出 tree oid，exit 0；
- `git status --porcelain` → `A  a.txt` / `A  b.txt`（unborn 分支下的正常结果），exit 0；
- `git fsck` → 无对象错误（只有 unborn branch notice）。
- **反例**：同一脚本把 mode 也写 0 时，`git status` 直接 `BUG: read-cache.c:332: unsupported ce_mode: 0`（exit 3），`write-tree` 产出零 mode 的坏 tree（fsck 报 `zeroPaddedFilemode`/`badFilemode`）。→ **mode 必须合法，stat 可以全零。**

**三级简化建议**：

| 级别 | 形态 | 可表达 | git 可读 | 适用 |
| --- | --- | --- | --- | --- |
| L0 | 无 index，write-tree 直接扫工作区（CodeCrafters 做法） | 全部已暂存 | 否（没有 index 文件） | 只做对象演示，不做 `add` 语义 |
| L1 | 文本 `<oid> <path>`（P106 现状） | add/staged 快照 | 否 | R2/R3 主用，实现最小 |
| L2 | v2 二进制（stat 可全零、可省扩展） | 与 git 同构 | **是**（实测） | 仅当要 `.git` 互读时实现；status 会因 stat 失配而每次全量 hash，性能可接受即可 |

**L2 的注意点**：
- 条目 padding 按"条目起始"对齐到 8 的倍数（`62+len(path)+NUL` 向上取整，SHA-1；SHA-256 固定部分 74 字节）；
- 名字长度 ≥0xFFF 写 0xFFF；
- 扩展可以完全不写（git 会当作没有缓存树，重算）；
- stat 全零 → 每次 status 都会 `ce_compare_data` 重新哈希文件（正确但慢），这正是"简化换兼容"的代价；
- Windows 上 `size`/`mtime` 的 stat 语义与 POSIX 不同，若写真实 stat 需单独实测确认。

### 3.6 T5：refs 原子写

**git 的协议**（`git/git` 的 `lockfile.h` 注释原文要点）：
- 改文件前创建 `<filename>.lock`，用 `O_CREAT|O_EXCL` 创建（发现别人已锁就失败/重试）；
- 把新内容写进 lock 文件；
- `rename(lock, filename)` 原子提交；
- 读者不加锁，但保证看到**旧内容或新内容**（依赖 `rename(2)` 原子性）；
- 进程异常退出由 atexit/signal 清理 lock 文件（我们的最小实现可退化为"失败路径显式 unlink"）。

**最小实现建议**（R2 起）：
1. **提交顺序**：先写 blob/tree/commit 对象，**最后**更新 ref；这样崩溃最坏留下不可达对象，不会出现"ref 指向不存在对象"。
2. **HEAD 是符号引用**：`HEAD` 内容 `ref: refs/heads/master\n`，提交时解析出真实 ref 路径再更新，不要直接把 oid 写进 HEAD（除非 detached HEAD，最小实现可拒绝）。
3. **锁与替换**：`<ref>.lock` 独占创建 → 写 `oid + "\n"` → `fflush` → `fsync`/`_commit` → 关闭 → `rename`。
   - POSIX：`rename()` 覆盖已存在文件是原子的；
   - Windows：C 运行时 `rename()` 不能覆盖已存在目标，用 `MoveFileExW(..., MOVEFILE_REPLACE_EXISTING)` 或 `ReplaceFileW`（`AGENTS.md` §6 已给出同类"临时文件+rename"约定，但 Windows 覆盖语义要显式处理）；
   - 失败清理 `.lock`；`EEXIST` 时报 `vcs_error: ref locked: <ref>`。
4. **ref 名校验**：只允许 `refs/heads/<name>`；拒绝 `..`、`~`、`^`、`:`、`?`、`*`、`[`、`\`、控制字符、结尾 `.lock`、空段、结尾 `/`、以 `.` 开头（与 libgit2 的 `git_reference_name_is_valid` 参考语义对齐，最小实现取子集）。
5. **可推迟**：reflog、packed-refs、锁超时/重试退避、目录 fsync（POSIX 上目录 fsync 才能保证 rename 持久化；Windows 无等价简单操作，标注"需实测确认"）。

**P106 现状风险**：`code_vcs.h:21` 明确写"refs are plain files (no reflog, no lock file)"。R2 建议至少把 `update_head` 换成原子写；`status` 的 index 写同理（index 也是"读-改-写"文件）。

### 3.7 T6–T8：其他偏离

- **T6 输出与语义**：不要模仿 git 的文本/退出码细节（如 `rev-parse` 的"打印无效参数到 stdout"、`status` 的颜色/提示语）。保留 P106 的 `vcs_*=` 机器行 + `vcs_error:`。命令退出码统一 0/1（内部 -1）；需要 shell 兼容时另加 `--porcelain=git` 模式，单独排期。
- **T7 Windows 具体坑**：
  - `core.autocrlf`：Git for Windows 可能默认开启，`git add` 会把 CRLF 转 LF；我们按字节哈希，若 oracle 对比时 git 侧转换了，oid 必然不同 → 测试必须 `-c core.autocrlf=false`，或仓库内 `.gitattributes` 显式 `-text`（最小实现不解析 gitattributes，测试用前者）；
  - `core.filemode=false`（Windows 实测默认行为相关）：我们暂不支持 100755，统一写 100644；
  - 文件系统大小写不敏感：`A.txt` 与 `a.txt` 不能共存；index 去重/排序策略要明确；
  - 长路径：>260 字符需 `\\?\` 前缀（`AGENTS.md` §8 已列为已知限制）；我们的路径上限 4096 与 API 选择要一致；
  - `rename` 覆盖语义（见 §3.6）；
  - 时区：commit 的 `+0800` 由本地时区决定；测试用固定 `TZ` 或环境变量覆盖，避免跨机器 flaky。
- **T8 安全/健壮性**：单对象 64 MiB 上限（P106 既有）；解压前限制输出大小（若做 inflate，防 zip bomb）；tree 条目名不得含 `/`、`\0`、`.`、`..`；index path 同样规则且拒绝绝对路径；所有计数/长度做 `uint64` 溢出检查；目录递归深度 128；不跟随 symlink/junction/reparse point；`.code` 从工作区遍历中排除；对恶意仓库（手工构造的 index/tree）只信校验和与结构校验，不做超出格式的假设。

### 3.8 兼容矩阵（选型决策用）

| 布局 | 存储 | 哈希 | git 能直接打开仓库？ | 可用的 oracle | 建议 |
| --- | --- | --- | --- | --- | --- |
| `.code`（自定义） | raw | SHA-256 | 否（git 不认识 `.code`，且对象未压缩） | 仅对象身份：`git init --object-format=sha256` + `git hash-object -t <type> --stdin`（实测） | **P106 现状，推荐 R2/R3 继续** |
| `.git` | raw | SHA-256 | 否（`inflate ... incorrect header check`，实测） | 同左 + 可对比 tree/commit 文本 | 不建议（半兼容） |
| `.git` | stored-zlib | SHA-256 | 需要 `config` 写 `repositoryformatversion=1`/`extensions.objectFormat=sha256`；对象内容/索引还要对齐 | `git status/cat-file/ls-files` 直接可用（需实测 sha256+stored 组合） | 可选 R4 |
| `.git` | stored-zlib | SHA-1 | 是（`config` v0 即可） | 完整 oracle（git 全部命令可读） | 仅当"必须 git 互读"时选；需新增 SHA-1 |

---

## 4. 测试策略

### 4.1 原则

1. **隔离**：每个用例独立临时目录 + 独立仓库；不读用户全局 git 配置；不写仓库工作区（测试目录放 `%TEMP%`）。
2. **确定性**：固定身份、固定时间、固定换行、固定路径分隔符；输出中不出现绝对临时路径（或断言时用正则替换）。
3. **字节级断言优先**：对象 oid/内容/tree 字节用期望常量（§4.7 已验证），命令文本只断言关键行。
4. **幂等**：同一操作重复执行结果不漂移（§4.4）。
5. **退出码是契约**：0 成功 / 非 0 失败；错误信息可读但不做精确文本断言（除 `vcs_error:` 前缀）。
6. **oracle 可选**：有 git 就对比，没有就 `SKIP`（CI 上 Windows 一般有，Linux 需安装）；oracle 失败视为测试失败，不允许静默跳过。

### 4.2 测试金字塔

| 层级 | 内容 | 建议数量（R2） | 手段 |
| --- | --- | --- | --- |
| 单元 | hex 编解码、信封序列化/解析、tree 排序比较器、refname 校验、路径归一化、adler32/zlib stored | 20–30 | 独立编译的 `CODE_VCS_TEST` main 或轻量断言宏 |
| 集成 | init→add→commit→log→cat-file 全链路；status 各状态迁移；两次提交父子链 | 8–12 | 临时目录 + 真实文件系统 |
| oracle | 与 git sha256（或 sha1）仓库对比 blob/tree/commit oid、cat-file payload、ls-tree、rev-parse 值、status 语义 | 8–12 | PowerShell/Python 驱动 git.exe（§4.6） |
| 健壮性 | 坏信封、尺寸不符、截断对象、超限、路径穿越、二进制内容、空文件、CRLF、UTF-8 名、深目录、只读仓库、并发锁 | 15–20 | 手工构造文件/对象 |
| 回归 | 固定测试向量（§4.7）与 CLI 样例输出快照 | 5–10 | 常量表 |

### 4.3 临时目录与隔离（PowerShell 5.1 可直接用）

```powershell
$root = Join-Path $env:TEMP ('vcs-test-' + [guid]::NewGuid().ToString('N').Substring(0,8))
New-Item -ItemType Directory -Path $root | Out-Null
$env:GIT_CONFIG_GLOBAL = Join-Path $root 'gitconfig'    # 空文件即可
$env:GIT_CONFIG_SYSTEM = Join-Path $root 'gitsystemconfig'
git config --file $env:GIT_CONFIG_GLOBAL user.name 'Oracle'
git config --file $env:GIT_CONFIG_GLOBAL user.email 'oracle@example.com'
$env:GIT_AUTHOR_DATE   = '@1700000000 +0800'
$env:GIT_COMMITTER_DATE = '@1700000000 +0800'
# 每个 git 调用都带：-c core.autocrlf=false -c core.filemode=false -c init.defaultBranch=main --no-pager
try {
    # ... 用例 ...
} finally {
    Set-Location $env:TEMP        # 先离开，否则 Windows 偶发"目录正在使用"（实测踩过）
    Remove-Item -Recurse -Force $root
}
```

实测踩坑（写测试脚本时会遇到）：
- **PowerShell 5.1 不改变 .NET 进程 cwd**：`Set-Location` 后 `[System.IO.File]::ReadAllBytes('.git/...')` 仍按进程 cwd 解析，导致"文件找不到"；测试脚本里一律用**绝对路径**。
- **二进制重定向**：`git cat-file -p <oid> > file` 在 PowerShell 里会被当作文本管道；用 `cmd /c "git cat-file ... > out.bin"`（同理 `git hash-object -t tree --stdin < in.bin` 也要用 `cmd /c`），实测可靠。
- 清理目录前先 `Set-Location $env:TEMP`，否则 `Remove-Item -Recurse` 可能报"正在使用"。

### 4.4 幂等性用例（必须过）

| # | 场景 | 操作 | 断言 |
| --- | --- | --- | --- |
| 1 | init 幂等 | `init` 两次 | 两次 exit 0；目录结构一致；HEAD 内容不变（git 实测第二次输出 `Reinitialized existing ...`，exit 0） |
| 2 | 对象写入幂等 | `hash-object -w` 同一文件两次 | 两次 oid 相同；对象文件大小/内容不变；exit 0 |
| 3 | add 幂等 | 同一 path `add` 两次 | index 中该 path 只有一行；oid 不变 |
| 4 | commit 幂等（同输入） | 同 tree、同 parent、同身份/时间/消息 commit 两次 | commit oid 相同；ref 内容仍是同一个 oid（第二次应成功或明确提示"无变化"） |
| 5 | status 幂等 | 连续两次 `status` | 输出逐行一致；index 未被意外改写 |
| 6 | rev-parse 幂等 | `HEAD` 连续解析 | oid 相同；无额外输出 |
| 7 | ref 更新幂等 | 用相同 oid 更新 ref | exit 0；ref 文件内容 `oid+"\n"` 单行无重复 |
| 8 | cat-file 幂等 | `-t/-s/-p` 各两次 | 输出完全一致 |

### 4.5 退出码与输出契约

| 场景 | git 2.45 实测 | 我们的契约（P106 `run()`） |
| --- | --- | --- |
| 命令成功 | 0 | 0 |
| `init` 于已存在仓库 | 0 | 0（幂等） |
| `hash-object/add/commit` 成功 | 0 | 0 |
| 对象不存在（`cat-file`） | 128 + `fatal: Not a valid object name ...` | 1 + `vcs_error: unknown object: <oid>` |
| 非 git 仓库执行 `status` | 128 + `fatal: not a git repository ...` | 1 + `vcs_error: not a vcs repository: <path>` |
| 非法 rev（`rev-parse nope`） | 128（且 stdout 会先打印 `nope`） | 1 + `vcs_error: unknown revision: nope` |
| 参数缺失/未知子命令 | 129/1（因命令而异） | 1 + `vcs_error: ...` |
| `commit` 无变化 | 需实测确认（git 通常 1） | 1 + `vcs_error: nothing to commit`（建议） |
| `status` 正常（有变化） | 0 | 0 |

> 内部函数用 `-1` 表示失败，CLI 层统一转 1；不要出现"用 oid 值/字节数当返回码"（`AGENTS.md` §2 第 6 条）。

### 4.6 用真实 git 做 oracle 的可行性（**可行，已实测**）

**结论**：本机 `git 2.45.2.windows.1` 可直接作为 oracle；关键技巧是**用 `git hash-object -t <type> --stdin` 比较"对象身份"**，它不要求共享存储格式（我们 raw、git zlib 也无所谓），只要双方对同一段对象内容计算同一哈希。
实测证据（2026-12-01，`git init --object-format=sha256` 仓库）：
- 我们手工序列化的 tree 内容（`100644 a.txt\0` + 32 字节 blob raw）→ `git hash-object -t tree --stdin` 输出 `371aac45...`，与 `git write-tree` 完全一致；
- 我们手工序列化的 commit 内容（`tree <64hex>\nauthor...\ncommitter...\n\nfirst commit\n`）→ `git hash-object -t commit --stdin` 输出 `5e9b7101...`，与 `git rev-parse HEAD` 完全一致。

**对比矩阵**：

| # | 对比项 | git 侧命令（隔离环境） | 我们侧 | 可比较性 |
| --- | --- | --- | --- | --- |
| 1 | blob oid | `git hash-object <file>` | `hash-object` 输出 | ✅ 同文件同算法即可（SHA-1 用默认仓库，SHA-256 用 `--object-format=sha256`） |
| 2 | blob 内容 | `git cat-file -p <oid>` | `cat-file -p` | ✅ 逐字节 diff |
| 3 | tree oid | `git add -A && git write-tree`（同一文件集/同一 mode） | `commit` 前置的 tree 构建 | ✅ 用 sha256 仓库可直接比 64 hex；注意 git 的 mode/排序规则（§2.4.4） |
| 4 | tree 内容 | `cmd /c "git cat-file tree <oid> > t.bin"` | 我们的 tree payload | ✅ 逐字节（raw 中目录 mode 是 `40000`） |
| 5 | tree 列表 | `git ls-tree <tree>` | 我们的 `ls-tree` 输出 | ✅ 逐行（mode 展示 6 位 `040000`） |
| 6 | commit oid | 固定 env 后 `git commit -m` 或 `git commit-tree` | `commit` | ✅ 需完全相同的 tree/parent/身份/时间/消息（含结尾 `\n`） |
| 7 | commit 内容 | `git cat-file -p <oid>` | 我们的 commit payload | ✅ 逐字节（若消息/身份一致） |
| 8 | rev-parse | `git rev-parse HEAD` | `rev-parse HEAD` | ✅ 值；退出码语义不同（git 128 vs 我们 1） |
| 9 | status 语义 | `git status --porcelain` | 我们的 status 子集 | ⚠️ 仅简单用例（无 ignore/rename/冲突）；比较集合或映射后的 XY 码 |
| 10 | index 解析 | `git ls-files --stage` | 我们的 index load | ⚠️ 只比解析结果（mode/oid/path），不比原始 stat 字节 |
| 11 | 错误场景 | `git cat-file -p <bad>`、非仓库 `git status` | 对应错误 | ⚠️ 只比"是否失败 + 类别"，不比文本 |

**oracle 使用规范**：
- 全局配置隔离：`GIT_CONFIG_GLOBAL`/`GIT_CONFIG_SYSTEM` 指向临时空文件（或 `GIT_CONFIG_NOSYSTEM=1`），每次调用加 `-c user.name/user.email`；
- 确定性：`GIT_AUTHOR_DATE`/`GIT_COMMITTER_DATE` 固定（实测 `@1700000000 +0800` 可用），或直接 `git commit-tree` + 环境变量；
- 关闭换行/权限转换：`-c core.autocrlf=false -c core.filemode=false`；
- 关闭分页/颜色/交互：`--no-pager`、`GIT_TERMINAL_PROMPT=0`、`TERM=dumb`；
- 二进制输入输出用 `cmd /c` 重定向（见 §4.3）；
- **tree/commit 的 `hash-object --stdin` oracle 必须在 oid 宽度匹配的仓库里跑**：SHA-256 对象用 `--object-format=sha256` 仓库；在 SHA-1 仓库里喂内含 32 字节 oid 的 tree 会被结构校验拒绝（实测，见 §4.7 注）；
- 对比前统一换行/去尾随空白；
- **不可比较**：自定义 `.code` layout（git 打不开）、raw 存储（git 报 inflate 错）、默认 SHA-1 仓库 vs 我们的 SHA-256 oid、packed 仓库、index 原始 stat 字节、status 的完整文本/颜色/提示、git 的 fatal 文本。

### 4.7 已实测测试向量（可直接写进单测常量）

以下向量由真实 git 2.45 交叉验证（环境：`user.name=Oracle`、`user.email=oracle@example.com`、`GIT_AUTHOR_DATE=GIT_COMMITTER_DATE=@1700000000 +0800`；根目录仅一个 `a.txt`，内容 `"hello\n"` 6 字节）；无法用 git 交叉验证的项在表下注明。

| 对象 | 内容/构造 | SHA-1 | SHA-256 |
| --- | --- | --- | --- |
| 空 blob | `"blob 0\0"` | `e69de29bb2d1d6434b8b29ae775ad8c2e48c5391`（git 实测同） | `473a0f4c3be8a93681a267e3b1e9a7dcda1185436fe141f7749120a303721813`（git sha256 实测同） |
| `a.txt` blob | `"blob 6\0hello\n"` | `ce013625030ba8dba906f756967f9e9ca394464a`（git 实测同） | `2cf8d83d9ee29543b34a87727421fdecb7e3f3a183d337639025de576db9ebb4`（git 实测同） |
| tree（1 项） | 内容 = `"100644 a.txt\0"` + `raw32(blob_sha256)`（45 字节） | `44c5e920f510378cf71e08a6c8cedd060370b522`（本地计算，见下注） | `371aac45c3ba401d13c2ce98c9537b4e53c6049b950bf8a33cbc400712d9f4fa`（git `write-tree` 实测同） |
| commit（首提交） | `tree <tree_sha256>\nauthor Oracle <oracle@example.com> 1700000000 +0800\ncommitter Oracle <oracle@example.com> 1700000000 +0800\n\nfirst commit\n`（191 字节） | `4ea7799cb6b120ad85b5492e84732a8c892fba96`（本地计算，见下注） | `5e9b71010400c1dbb30a0e1045531046dbcd261278a0cb6fcc3e2e618d685a87`（git `rev-parse HEAD` 实测同） |

> 注：tree/commit 的 **SHA-1** 一列是本地计算结果——这两段内容内嵌 32 字节 SHA-256 oid，而 `git hash-object -t tree/commit --stdin` 会做结构校验，在 SHA-1 仓库里会拒绝（实测 `error: too-short tree object` / `badTreeSha1: invalid 'tree' line format - bad sha1`，`fatal: refusing to create malformed object`），所以无法用 SHA-1 git 交叉验证；**SHA-256 一列已在 `--object-format=sha256` 仓库全部交叉验证**。空 blob 两列均已实测。

补充已验证事实：
- `git hash-object` 对 `hello\n` 的 oid = SHA-1(`blob 6\0hello\n`)，说明"先信封、再哈希"的顺序正确；
- 空 blob SHA-1 `e69de29b...` 是 git 的固定值；二进制文件（含 `00 01 ff 00 0a`）`cat-file -p` 往返逐字节一致；
- 固定身份/时间后，同样输入两次 commit 的 oid 相同（幂等测试 #4 的基础）。

### 4.8 健壮性/安全用例清单

1. 信封：缺 `type`、缺空格、size 非数字、size 与 payload 不符、payload 含 `\0`、type 未知 → 全部 `-1`，不崩溃。
2. 对象文件：空文件、截断、超大（>64 MiB，应拒绝而非读入内存炸掉）。
3. tree：条目名含 `/`/`\0`/`..`、mode 非法、排序错误、oid 长度错 → 拒绝。
4. index：空文件、截断、count 与实际不符、最后条目无 NUL、校验和不符、路径含 `..`/绝对路径/超长 → 拒绝。
5. refs：refname 含 `..`/`~`/`^`/`:`/`?`/`*`/`[`/`\`/控制字符、超长、`.lock` 结尾、目录穿越 → 拒绝；并发写同一 ref → 第二个报 locked。
6. 工作区：空文件、二进制、CRLF、UTF-8 文件名、深目录（>128 层拒绝）、符号链接/junction（不跟随并跳过）、只读文件（add 可成功，commit 后 checkout 未实现）。
7. 环境：无写权限的 `.code`、磁盘满（模拟失败路径）、临时文件残留清理。
8. 恶意对象：若实现 inflate，限制解压输出 ≤64 MiB（防 zlib bomb）；校验 envelope 的 size 字段优先于实际解压量。

### 4.9 门禁建议（结合本仓库现状）

| 门禁 | 命令/方式 | 通过标准 |
| --- | --- | --- |
| 编译 | 独立编译 `src/code/code_vcs.cpp` + 所需源（zig clang） | 0 error / 0 warning（`-Wall -Wextra`） |
| 自测 main | `#if CODE_VCS_TEST` 变体，链接后运行 | 全部断言通过，exit 0 |
| 集成 smoke | 临时目录 CLI 序列：init→hash-object→cat-file→add→commit→log→status | 关键 `vcs_*=` 行匹配、退出码 0 |
| oracle（可选） | 检测 `git --version`，有则跑 §4.6 矩阵；无则输出 `oracle=skipped reason=git not found` | oracle 全过才算过；skipped 不算失败 |
| 静态/风格 | Tab/Allman/`this->`/`#if WINDOWS_OS`、无 `system()` | 人工/脚本检查 |
| 确定性 | 同一 smoke 重复跑 3 次 | 输出逐字节一致 |

**明确不纳入最小实现测试的内容**：网络/clone/fetch/push、packfile、merge/冲突、diff 算法、`.gitignore`、submodule、symlink 语义、gc/repack、reflog。写进 help 的"不支持"列表，避免测试预期混乱。

---

## 5. 本机实测记录（2026-12-01）

| # | 项 | 命令/操作 | 结果 |
| --- | --- | --- | --- |
| 1 | git 版本 | `git --version` | `git version 2.45.2.windows.1`；`Get-Command git` → `C:\Program Files\Git\cmd\git.exe`；`git --exec-path` → `C:/Program Files/Git/mingw64/libexec/git-core` |
| 2 | 构建信息 | `git version --build-options` | `cpu: x86_64`、`sizeof-long: 4`、`sizeof-size_t: 8`、`shell-path: /bin/sh` |
| 3 | init/重入 | `git init` / 再 `git init` | 输出 `Initialized empty Git repository ...` / `Reinitialized existing ...`，exit 均 0；HEAD=`ref: refs/heads/master` |
| 4 | hash-object | `git hash-object -w a.txt`（内容 `hello\n`） | `ce013625030ba8dba906f756967f9e9ca394464a`；对象文件 21 字节，首字节 `78 01`；SHA-1(`blob 6\0hello\n`) 复算一致 |
| 5 | cat-file | `-t/-s/-p`；坏 oid | `blob`/`6`/`hello`，exit 0；坏 oid `fatal: Not a valid object name ...`，exit 128 |
| 6 | commit | 固定 env 后 `git commit -m 'first commit'` | commit 正文：`tree <40hex>`、`author Oracle <oracle@example.com> 1700000000 +0800`、`committer ...`、空行、消息；exit 0 |
| 7 | index v2 | 1 项 index 读取头 | 137 字节；`DIRC`、version 2、count 1；尾部 20 字节 SHA-1；含 `TREE` 扩展 |
| 8 | rev-parse | `git rev-parse HEAD` / `git rev-parse 'HEAD^{tree}'` / `nope` | 40 hex / 40 hex / stdout 打印 `nope` + `fatal: ambiguous argument ...`，exit 128 |
| 9 | status | 修改+新增文件 | ` M a.txt`、`?? b.txt`；exit 0；非仓库执行 → `fatal: not a git repository ...`，exit 128 |
| 10 | SHA-256 仓库 | `git init --object-format=sha256` | exit 0；`core.repositoryformatversion=1`、`extensions.objectFormat=sha256`；blob/commit 均 64 hex；index 169 字节、尾 32 字节校验 |
| 11 | SHA-256 oracle | `git write-tree`、`git hash-object -t tree --stdin`、`git hash-object -t commit --stdin` | 复算的 tree/commit oid 与仓库内一致（见 §4.7） |
| 12 | tree 原始字节 | `git cat-file tree <tree>`（`cmd /c` 重定向后读字节） | `100644 a.txt\0` + 20 字节 raw oid；含子目录时目录项为 `40000 sub\0`（5 字符，非 `040000`） |
| 13 | tree 排序 | 同层 `d.txt`、目录 `d`、`d0.txt` | 原始顺序 `d.txt` → `d` → `d0.txt`（目录按 `d/` 参与比较） |
| 14 | 空/二进制 blob | 空文件、`00 01 ff 00 0a` | 空 blob `e69de29b...`（SHA-1）/`473a0f4c...`（SHA-256）；二进制 `cat-file -p` 往返逐字节一致 |
| 15 | stored-zlib 兼容 | 手工构造 `78 01 + 01 + LEN/NLEN + payload + adler32` 写入 objects | `git cat-file -p` 输出原内容、`-t` 输出 `blob`，exit 0（证明最小 zlib 写出可行） |
| 16 | raw 对象被拒 | 未压缩信封写入 objects | `error: inflate: data stream error (incorrect header check)` → `fatal: Not a valid object name ...`，exit 128 |
| 17 | 最小 index 兼容 | 手工构造 v2：stat 全零、mode=`0x81A4`、无扩展、SHA-1 尾 | `git ls-files --stage` 正常、`git write-tree` 正常、`git status --porcelain` 输出 `A  a.txt`/`A  b.txt`，exit 0；mode 写 0 时 `git status` 报 `BUG: read-cache.c:332: unsupported ce_mode: 0`（exit 3） |
| 18 | 测试向量 | §4.7 四个对象 | 空 blob/`hello\n` blob 的 SHA-1/SHA-256 均与真实 git 实测一致；tree/commit 的 SHA-256 与 `git write-tree`/`rev-parse HEAD` 一致，SHA-1 为本地计算（SHA-1 仓库拒绝含 SHA-256 oid 的 tree/commit） |
| 19 | 临时目录清理 | 每个 probe 结束 `Remove-Item -Recurse -Force` | 全部 `CLEANUP=ok`（唯一一次失败是 PowerShell cwd 留在被删目录内，见 §4.3） |

---

## 6. 需实测确认 / 开放问题

1. **stored-zlib + SHA-256 组合**：本文只在 SHA-1 仓库验证了 stored-block 对象可被 git 读取；SHA-256 仓库理论上同样（zlib 与哈希无关），但**需实测确认**。
2. **`git commit` 无变化时的退出码**：按 git 文档/常见行为应为 1，本文未在 2.45 上实测，标"需实测确认"。
3. **stat 全零 index 的副作用**：实测 `status` 可用，但 git 是否会在某些命令里回写 index/刷新 stat、以及大仓库下的性能，需在 R4 决策前实测。
4. **Windows `MoveFileEx`/`ReplaceFile` 与 POSIX `rename` 的语义差异**：尤其"目标存在 + 只读文件 + 杀毒软件占用"场景，需要专门用例。
5. **`Csha` 在 `Ccode_vcs` 内栈上构造的副作用**（`Object` 基类是否有全局注册/统计）：R2 编码前小实验确认；若不安全，退回 `CfileHash::sha256_hex` + 临时文件（P106 现有方案）。
6. **非 ASCII 路径**：git 要求路径 UTF-8 NFC；Windows API 与我们的 `std::string` 编码策略（UTF-8 vs ACP）需统一，`status`/`add` 的排序与比较要实测。
7. **64 MiB 上限是否够用**：代码仓库常见单文件可能更大；是否改为流式哈希（`Csha` 需要 update 接口，`src/math/sha.h:86-89` 有 `sha256_update`）需评估。
8. **是否需要 git 互读（决定 R4 是否做）**：若 Lead 只需要"code 包内自洽的版本快照"，保持 `.code`/raw/SHA-256 最省；若要求"能用系统 git 打开检查"，则必须走 `.git` + zlib + 合法 index 路线，并新增 SHA-1 或 `--object-format=sha256` 配置。
9. **短 oid 解析**：`rev-parse` 的 4–39/4–63 位前缀唯一性扫描需要遍历 objects 目录，最小实现可推迟；错误信息与歧义处理需定义。
10. **并发/锁**：多进程同时 `add/commit` 时的 index/ref 锁策略（超时、重试、清理残留 `.lock`）未实测；建议 R2 只做"失败即报错"。

---

## 7. 引用 URL

**git 官方文档（格式与命令）**
- Pro Git v2 — Git Internals: Git Objects（对象/树/提交/对象存储/zlib 示例）：<https://git-scm.com/book/en/v2/Git-Internals-Git-Objects>；源文件 <https://github.com/progit/progit2/blob/main/book/10-git-internals/sections/objects.asc>
- Pro Git v2 — Git Internals: Git References（refs/HEAD/tags/remotes，`update-ref`）：<https://git-scm.com/book/en/v2/Git-Internals-Git-References>；源文件 <https://github.com/progit/progit2/blob/main/book/10-git-internals/sections/refs.asc>
- gitformat-index（index v2/v3/v4 布局）：<https://git-scm.com/docs/gitformat-index>
- hash-function-transition（SHA-1→SHA-256 设计、loose 对象 zlib、SHA-1DC）：<https://git-scm.com/docs/hash-function-transition>
- git catalog：`init` <https://git-scm.com/docs/git-init>、`hash-object` <https://git-scm.com/docs/git-hash-object>、`cat-file` <https://git-scm.com/docs/git-cat-file>、`rev-parse` <https://git-scm.com/docs/git-rev-parse>、`status` <https://git-scm.com/docs/git-status>、`add` <https://git-scm.com/docs/git-add>、`commit` <https://git-scm.com/docs/git-commit>、`commit-tree` <https://git-scm.com/docs/git-commit-tree>、`log` <https://git-scm.com/docs/git-log>、`ls-tree` <https://git-scm.com/docs/git-ls-tree>、`write-tree` <https://git-scm.com/docs/git-write-tree>、`read-tree` <https://git-scm.com/docs/git-read-tree>、`update-index` <https://git-scm.com/docs/git-update-index>、`update-ref` <https://git-scm.com/docs/git-update-ref>、`symbolic-ref` <https://git-scm.com/docs/git-symbolic-ref>、`repository-layout` <https://git-scm.com/docs/gitrepository-layout>、`format-pack` <https://git-scm.com/docs/gitformat-pack>
- Git 源码 `lockfile.h`（`.lock` + `O_CREAT|O_EXCL` + `rename` 原子写协议）：<https://github.com/git/git/blob/master/lockfile.h>（raw：<https://raw.githubusercontent.com/git/git/master/lockfile.h>）

**wyag（Write yourself a Git）**
- 书（对象库/索引/引用/15 个命令，983 行 Python）：<https://wyag.thb.lt/>
- 配套测试脚本（用真实 git 做 oracle 的 `cmp` 写法）：<https://github.com/thblt/write-yourself-a-git/blob/master/wyag-tests.sh>
- 书源码仓库：<https://github.com/thblt/write-yourself-a-git>

**CodeCrafters Build your own Git**
- 挑战页：<https://codecrafters.io/challenges/git>
- 课程定义（7 个 stage、tester 源码链接、write-tree"不做 index"的说明）：<https://github.com/codecrafters-io/build-your-own-git/blob/main/course-definition.yml>
- 官方 tester 仓库：<https://github.com/codecrafters-io/git-tester>

**libgit2（架构/依赖/哈希）**
- README（`USE_BUNDLED_ZLIB`、SHA1DC 默认、SHA256 experimental、ODB/refs/index 能力清单、依赖说明）：<https://github.com/libgit2/libgit2#readme>
- odb API 参考（loose+packed 默认后端、stream 读写）：<https://libgit2.org/docs/reference/main/odb/index.html>
- refs API 参考（direct/symbolic、packed refs、参考名校验）：<https://libgit2.org/docs/reference/main/refs/index.html>
- Learning Center（官方没有独立 architecture 指南页，`docs/guides/architecture/` 实测 404）：<https://libgit2.org/docs/>

**zlib / DEFLATE**
- RFC 1950（zlib 格式，CMF/FLG/adler32）：<https://www.rfc-editor.org/rfc/rfc1950>
- RFC 1951（DEFLATE，stored/fixed/dynamic block）：<https://www.rfc-editor.org/rfc/rfc1951>
- puff.c（Mark Adler，公共领域的最小 inflate，zlib/contrib）：<https://github.com/madler/zlib/blob/master/contrib/puff/puff.c>
- miniz（单文件 zlib 兼容实现，备选）：<https://github.com/richgel999/miniz>

**SHA**
- SHA-1：FIPS 180-4 / RFC 3174 <https://www.rfc-editor.org/rfc/rfc3174>
- SHA-2（SHA-256）：NIST FIPS 180-4 <https://csrc.nist.gov/pubs/fips/180-4/upd1/final>
- iwant 现有 SHA-256：`src/math/sha.h`、`src/math/sha.cpp`、`src/file/fileHash.h`、`src/file/fileHash.cpp`（本仓库）

**iwant 内部依据**
- `src/code/code_vcs.h`（P106 布局/差异说明/接口）
- `src/math/sha.h:51-105`、`src/math/sha.cpp:70-73,590`（`Csha` 内存哈希）
- `src/file/fileHash.h:16`、`src/file/fileHash.cpp:153-179`（文件 SHA-256）
- `AGENTS.md` §2（类/命令/动作/返回码/风格/测试 main）、§6（健壮性与安全）、§7（Git 规则）

---

## 8. P106 现状 ↔ 最小 git 差距清单（给 P107 排期用）

| 能力 | P106 现状（`src/code/code_vcs.h`） | 最小 git 差距 | 建议轮次 |
| --- | --- | --- | --- |
| 对象类型 | 只有 blob（`:20`） | tree、commit（tag 可延后） | R2 |
| 对象存储 | raw、`objects/<sha2>/<sha38>`（`:13`） | 可选 zlib 外壳（§3.2） | R4 |
| 哈希 | SHA-256（`:19`） | 保持；宽度常量（§3.3） | R2 |
| index | 文本 `"<sha256> <path>"`（`:16`） | L1 够用；L2 v2 可选（§3.5） | R2/R4 |
| refs | 纯文件、无 lock（`:21`） | 原子写（§3.6）+ HEAD 符号解析 | R2 |
| 命令 | init/hash-object/cat-file/rev-parse/status/help（`:37-42`） | + add/commit/log、cat-file tree/commit、ls-tree/ls-files | R2/R3 |
| 身份/时间 | 无 | author/committer（env/配置覆盖，测试固定） | R2 |
| 三方状态 | 仅 untracked/modified 计数（`:55-59`） | X/Y 语义（A/M/D/?） | R3 |
| 测试 | 独立编译 + 手工输出 | 单测向量 + oracle 套件（§4） | R2 |
| 文档 | `code_vcs.h:11-23` 注释 | help 文本补新子命令与"不支持 packed"声明 | R2 |

---

*本文只新增 `ai/kb/git-research/04-minimal-impl.md`；未改动仓库其他文件，未执行 git 操作。*
