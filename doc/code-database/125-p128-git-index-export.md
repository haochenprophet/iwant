# 125 P128：export-git 写 git index / 工作区 / packed-refs（导出仓库可直接 `git status`）

> **轮次**：P128 = P127（[124-p127-export-git.md](124-p127-export-git.md)）之后的续轮：
> P127 已经把 `.code` 的 **SHA-256** 历史反向翻译成 git **SHA-1** 对象并写出 loose refs/HEAD/config，
> 但目标 `.git/` 里**没有 index、没有工作区、没有 packed-refs**——真实 git 读得到历史，却把工作区显示成
> 全部 deleted/untracked。本轮补上导出仓库的「最后一公里」：**二进制 DIRC v2 index（总是写）**、
> **`--worktree` 工作区物化（opt-in）**、**`--packed-refs`（opt-in，含 annotated tag 的 `^` peel 行）**。
> 实现已落盘并合入 commit **`92d83ce1`**（`Add git index worktree and packed refs export`），本文按最终代码校正。
> **任务**：让 `vcs export-git <dir>` 产出的标准 git 仓库在 `--worktree` 下可以 **`git status` 直接干净**、
> `git ls-files --stage`/`git fsck` 与我们的 index 逐条对拍；`--packed-refs` 让 refs 收敛成单文件，
> 对齐 git 在 `git gc`/`git pack-refs --all` 之后的仓库形态。
> **写域**：本文只新增/校正本文件；[capability.json](../../ai/code-package/validation/capability.json)
> 只在 `vcs-object-store` 的 note 末尾追加 `; P128 export index/worktree/packed-refs`（条目数 **35 不变**）。
> `src/code/code_vcs_gitpack.*`、`code_vcs.cpp`、[build.ps1](../../ai/code-package/validation/build.ps1)/
> [build_gen.ps1](../../ai/code-package/validation/build_gen.ps1)/[smoke.ps1](../../ai/code-package/validation/smoke.ps1)
> 由 P128 实现轮（gitexport2-worker）与 Lead 持有，本文只读校准；**不执行任何 git 写操作**。
> **证据**：本文档轮可复核实测为源码行数、smoke 条数（**594**）、build 源数（39）、help 行数（**71**）、
> capability（35/35/0/0）与 doc_links（写出本文后复跑，§4.4）；P128 端到端证据由实现轮自测提供
> （**135/135 PASS**、共享 smoke **594/594**、`git fsck --strict` 0 错误、`git status --porcelain` 空、
> `git ls-files` 与 `git ls-tree` 一致、tags-only detached、symlink 120000、export→`git gc`→import 往返），
> 官方 build/build_gen/action_diff 复跑与文档索引由 Lead 收口，仍以 `<!-- LEAD: ... -->` 标出（§4/§7/附录 D）。
> **输出契约**：P0–P127 冻结的全部 `vcs_*` stdout/stderr、退出码、对象 oid、VSPK/VSPI 容器字节与
> `help` 既有行**全部不变**；`export-git` 成功行保留 P127 前三个字段顺序，**尾部追加**
> `index=<0|1> worktree=<0|1> packed_refs=<0|1>`；`export-git` **新增 2 个 opt-in 选项**
> （`--worktree`、`--packed-refs`），`--ref` 语义不变；help 由 **68 → 71 行**（export-git 由 1 行命令
> 扩为 4 行说明，其余行不动）、新增 **4 条 smoke 断言**（590 → **594**）、capability 35 条不变、
> build **39 源不变**（不新增 `.cpp`）。

---

## 0. 结论摘要

1. **index 总是写，且最后写**：`vcs export-git <dir>` 在写出 loose 对象/refs/HEAD/config 并（可选）物化
   工作区之后，按导出的 HEAD commit tree 生成 `<git-dir>/index`（二进制 **DIRC v2**、SHA-1 20 字节 oid、
   无扩展段、尾部 20 字节 SHA-1）。index 放最后，保证「存在的 index 一定描述已经实际存在的工作区文件」
   （实现注释 [code_vcs_gitpack.cpp:3840-3848](../../src/code/code_vcs_gitpack.cpp)）。
2. **写侧全部复用既有实现**：DIRC v2 序列化用 P112/P113 已有的
   [`Ccode_vcs_index::build_binary_index`](../../src/code/code_vcs_index.cpp)（[:970-1075](../../src/code/code_vcs_index.cpp)）
   与原子写 [`save_binary_index`](../../src/code/code_vcs_index.cpp)（[:1079-1098](../../src/code/code_vcs_index.cpp)），
   **`code_vcs_index.*` 本轮零改动**；工作区文件写出复用
   [Ccode_vcs_tree::write_worktree_file](../../src/code/code_vcs_tree.cpp)（[:591-635](../../src/code/code_vcs_tree.cpp)）
   的「同目录临时文件 + fsync + rename」；packed-refs 读侧复用 P126/P127 的格式定义
   （[code_vcs_gitpack.cpp:1625-1688](../../src/code/code_vcs_gitpack.cpp)）。
3. **DIRC v2 逐字段可核对**：12B header（`DIRC`+u32be version=2+u32be count）；
   每条固定头 **62B**（10×u32be stat **40B**，除第 7 个 u32（mode）外全零；+20B raw SHA-1 oid；
   +2B flags/path_len；v2 无 extended flags）；path 原始字节 + NUL；条目从**条目起点**补齐到 8 字节倍数；
   全文件尾部 20B SHA-1。固定头 62 = 40+20+2，SHA-256 仓为 74（§2.3、附录 A）。
4. **tree 递归与字节排序**：`head_tree` 解析导出 HEAD commit 的 `tree <64hex>`；`collect_tree` 递归展开
   native tree（目录 `40000` 只递归、不进入 index），叶子变成扁平路径条目；mode 映射
   `100644→0100644`、`100755→0100755`、`120000→0120000`、`160000→0160000`；`sort_files` 按
   **path 无符号字节序（memcmp）** 排序并拒绝重复路径/超长路径（与 `git ls-files` 序一致）。
5. **`--worktree` 工作区物化（opt-in）**：把导出 HEAD tree 的普通文件（100644/100755）按 blob 内容写到
   `<dir>/<path>`，使 `git status` 直接干净；POSIX 上对 100755 `chmod 0755`；遇到 `120000` symlink /
   `160000` gitlink **fail-closed**（`work tree export supports regular files only`，写前失败、目标不落盘）；
   拒绝 `.git`/`.code` 路径与夹带 host 分隔符的路径（§2.5）。
6. **`--packed-refs`（opt-in）**：`refs/heads/*` + `refs/tags/*` 按 ref 名字节序写进
   `<git-dir>/packed-refs`（首行 `# pack-refs with: peeled fully-peeled sorted`；annotated tag 后跟
   `^<peeled 40hex>` 行，tag 链递归 peel 到首个非 tag 对象、深度上限 16）；**HEAD 分支额外保留一条
   loose ref** 保证符号 HEAD 解析稳定（tags-only detached HEAD 不写任何 loose ref）。
7. **`.git/refs` 目录总是显式创建**：git 用 `HEAD`/`objects`/`refs` 判定一个目录是不是仓库；tags-only
   detached + `--packed-refs` 时没有任何 loose ref，若不建 `<git-dir>/refs`，`git status/fsck/show-ref`
   会报 `fatal: not a git repository`。因此写 refs 前总是 `make_dirs(<git-dir>/refs)`
   （[code_vcs_gitpack.cpp:3763-3769](../../src/code/code_vcs_gitpack.cpp)）。
8. **HEAD 指向策略不变**：`--ref` → `.code/HEAD` 符号分支 → `master` → 第一个分支；tags-only 历史把 HEAD
   detach 在第一个可 peel 到 commit 的 tag 上；HEAD 文本仍是 `ref: refs/heads/<b>\n` 或 `<40hex>\n`（§2.6）。
9. **输出字段扩展**：`vcs_export_git=ok objects=N refs=R head=<oid40> index=E worktree=W packed_refs=P`，
   `E/W/P ∈ {0,1}`（E 恒 1；W/P 由选项决定）；P127 断言用到的前缀不变（§2.8）。
10. **先校验、后落盘**：对象翻译 → `head_tree` → `collect_tree` → `sort_files` → `--worktree` 预检
    （`check_worktree`）全部在内存完成；任何结构错误都在第一个 `.git` 字节之前失败（§2.7）。
11. **自校验通道**：导出的 `<git-dir>/index` 可被本仓库自己的
    `vcs read-tree --index <path>`（[code_vcs.cpp:950-1012](../../src/code/code_vcs.cpp)）与
    `vcs ls-files --stage`（[:1016-1062](../../src/code/code_vcs.cpp)）读回，形成「我们写 → 我们读」与
    「我们写 → git 读」双通道对拍（§3/§4.3）。
12. **限制（先写在前面）**：index stat **全零**（git 接受，但每次 status 全量重哈希，git 可能回写 index
    刷新 stat，需实测）；无 index 扩展段（TREE/REUC/UNTR…）；无 reflog；**无 delta / 无 pack 写出**（沿用
    P127：只写 loose zlib 对象，不写 `objects/pack/*`；P121 的 `.code` 单 pack 也无 delta）；SHA-1 无碰撞
    防护；worktree 不支持 symlink/gitlink/Windows exec bit；`--packed-refs` 只覆盖 heads/tags。详见 §5。
13. **P129 建议**：`.code/packed-refs` 写侧补完（pack-refs 命令）、SHA-1 仓库全链路（原生 object-format=sha1）、
    完整 index 能力栈（v3/v4 + 真实 stat cache + split/sparse，即作者口径的「index 3.0」）、
    submodule/gitlink、delta/pack 写出（§6）。

---

## 1. 背景

### 1.1 P127 导出只写了对象和 refs，没有 index/工作区

P127 的 `cmd_export_git` 已实现（P128 在其上扩展，最终函数位于
[code_vcs_gitpack.cpp:3493-3857](../../src/code/code_vcs_gitpack.cpp)）：

| 已写 | 位置（P128 落盘实现） |
| --- | --- |
| zlib loose 对象 | `<git-dir>/objects/<sha1[0:2]>/<sha1[2:]>`（[write_object :2618-2663](../../src/code/code_vcs_gitpack.cpp)） |
| branch/tag 的 loose ref | `<git-dir>/refs/heads/**`、`refs/tags/**`（[:3794-3815](../../src/code/code_vcs_gitpack.cpp)） |
| HEAD | `ref: refs/heads/<b>\n` 或 detached `<40hex>\n`（[:3817-3833](../../src/code/code_vcs_gitpack.cpp)） |
| 最小 config | `[core] repositoryformatversion/filemode/bare`（[:3834-3839](../../src/code/code_vcs_gitpack.cpp)） |
| **P128 新增** | `<git-dir>/index`（总是）、`refs/**` 目录（总是）、`<git-dir>/packed-refs`（`--packed-refs`）、工作区文件（`--worktree`） |
| **仍不写** | `objects/pack/*`、`.git/logs/**`、multi-pack-index/bitmap/commit-graph、`.git/refs/remotes/**` 等其它命名空间 |

因此 P127 的验收里已经明确记录：「导出完成后 `git status` 会把工作树文件显示为全部
untracked/deleted，用户需 `git reset --hard`/`git checkout -- .`」——这是 P128 要消掉的缺口
（[124 §2.3 :237-239](124-p127-export-git.md)、[124 附录 D :935-942](124-p127-export-git.md)）。
P128 的 P127 建议第 2 条就是本轮的入口：「git index 生成：按导出的 HEAD tree 写 `<git-dir>/index`
（二进制 DIRC v2），可选 `--worktree` 同时 materialize 工作树，使导入/导出后 `git status` 直接干净」
（[124 §6 #2 :761-763](124-p127-export-git.md)）。

### 1.2 git 的 index 与 packed-refs：导出仓库缺的两块拼图

git 的三区模型是 **工作区 / index（暂存）/ HEAD tree（版本）**：`git status` 同时比较
「HEAD tree ↔ index」和「index ↔ 工作区」；`git add` 把工作区内容哈希进对象库并更新 index；
`git commit` 从 index 生成 tree。没有 `.git/index` 的仓库虽然 `git log`/`git fsck` 可读，
但 `git status`/`git add`/`git commit` 全部退化成「工作区全是未跟踪/缺失」。
index 的磁盘格式就是 **DIRC v2**（`DIRC` + 大端整数 + 排序条目 + 可选扩展 + 尾部哈希），
其在 git 内部的最小可接受布局、stat 全零是否合法、mode 必须合法等结论，
在本仓库的 git 研究里已有**实测**（[ai/kb/29-git-internals-kb.md:211-239](../../ai/kb/29-git-internals-kb.md)、
[ai/kb/git-research/04-minimal-impl.md:414-437](../../ai/kb/git-research/04-minimal-impl.md)）：

- stat（ctime/mtime/dev/ino/uid/gid/size）全零 **被 git 2.45 接受**：`ls-files`/`write-tree`/`status` 正常；
- **mode 写 0 会触发 git `BUG: read-cache.c:332: unsupported ce_mode: 0`（exit 3）**，所以 mode 必须写合法值；
- stat 全零的代价是 `git status` 每次都要 `ce_compare_data` 重新哈希文件（正确但慢），
  且 git 是否会在某些命令里**回写 index 刷新 stat** 是当时的开放问题
  （[04-minimal-impl.md:665](../../ai/kb/git-research/04-minimal-impl.md)）——本轮实测与口径见 §4.3/§5 #1。

另一边，`git gc`/`git pack-refs --all` 会把 `refs/heads/*`、`refs/tags/*` 折叠进单文件
`.git/packed-refs`（首行 `# pack-refs with: peeled fully-peeled sorted`，annotated tag 的 ref 行
后面紧跟 `^<peeled-oid>`；**loose 优先于 packed**）。P126 的读侧已经实现了这个格式
（[code_vcs_gitpack.cpp:1625-1688](../../src/code/code_vcs_gitpack.cpp) 跳过 `#`/`^` 行、loose 覆盖 packed，
[collect_refs :1719-1742](../../src/code/code_vcs_gitpack.cpp)），P127 的 `.code` 侧
packed-refs 读侧也沿用它（[124 §2.7.1](124-p127-export-git.md)）；**写侧**一直是缺口。

另一个容易忽略的 git 仓库判定：`setup.c: is_git_directory()` 检查 `<git-dir>/{HEAD,objects,refs}`。
P127 的导出总是写 loose ref（其父目录顺带创建了 `refs/`），所以不会暴露问题；P128 的
`--packed-refs` + tags-only detached HEAD 是第一个「没有任何 loose ref」的导出形态，必须显式创建
`<git-dir>/refs`，否则 git 直接不认这个目录为仓库（§2.6.2/§2.7，实现
[:3763-3769](../../src/code/code_vcs_gitpack.cpp)）。

### 1.3 本轮需要的三块新能力与已有基础

| 能力 | 本轮做法 | 已有可复用基础 |
| --- | --- | --- |
| `.git/index`（DIRC v2） | 从导出 HEAD tree 生成扁平条目 → 复用 `build_binary_index`/`save_binary_index` | P112 读侧字段模型（[code_vcs_index.h:24-52](../../src/code/code_vcs_index.h)）；P113 冲突 index 写侧（同一 writer，[:970-1098](../../src/code/code_vcs_index.cpp)） |
| 工作区物化 | 按 blob payload 写 `<dir>/<path>`，临时文件 + 原子 rename，POSIX chmod | `Ccode_vcs_tree::write_worktree_file`（[:591-635](../../src/code/code_vcs_tree.cpp)）、路径安全校验 `code_vcs_is_safe_worktree_path`（[:110-124](../../src/code/code_vcs_tree.cpp)） |
| `.git/packed-refs` | heads+tags 排序、annotated tag 递归 peel 写 `^` 行、HEAD 分支留 loose ref | 读侧格式与 `^` 语义（[:1625-1688](../../src/code/code_vcs_gitpack.cpp)）、tag peel（`Ccode_vcs_refs::peel_tag`，P127 已用 [:3706-3728](../../src/code/code_vcs_gitpack.cpp)）；`.code` packed-refs 行格式见 [29-git-internals-kb.md:241-256](../../ai/kb/29-git-internals-kb.md) |
| `.git/refs` 目录 | 写 refs 前总是创建 | git 仓库判定要求；目录常量复用现有路径 helper |

P128 不新增源文件、不引入新依赖：index 写侧是既有的、对象翻译/压缩/写 loose 对象是 P127 既有的、
refs 原子写是 P119–P127 既有的（`code_vcs_write_file_locked`，[code_vcs_odb.cpp:429](../../src/code/code_vcs_odb.cpp)）。
本轮真正的新增是：**HEAD tree → 扁平 index/工作区表**、**packed-refs 文本与 peel**、**`.git/refs` 目录**、
**输出字段与 help/断言**。

### 1.4 本轮范围与非目标

| 类别 | 内容 |
| --- | --- |
| **读（源 `.code`）** | `.code/objects/**`（loose 优先、VSPK pack 回退）、`.code/refs/heads|tags`、`.code/HEAD`；对象翻译沿用 P127 |
| **写（目标 git）** | `<git-dir>/objects/**`（P127 不变）、`<git-dir>/refs/`（目录）、`refs/heads|tags/**` 或 `<git-dir>/packed-refs`（由选项决定）、`<git-dir>/HEAD`、`<git-dir>/config`、`<git-dir>/index`（**总是**）、可选工作区文件 |
| **不做** | index v3/v4、扩展段（TREE/REUC/UNTR/FSMN/EOIE/IEOT）、真实 stat cache、split/sparse index、reflog、submodule/gitlink 工作区、symlink 物化、delta/pack 写出、SHA-1 碰撞防护、增量/`--force`、并发 git 锁 |

---

## 2. 设计

### 2.1 文件布局与角色（P128 落盘实测；行数为 2026-12-01 快照）

| 文件 | P127 末（本文档轮实测） | P128 落盘 | P128 角色 |
| --- | --- | --- | --- |
| [code_vcs_gitpack.h](../../src/code/code_vcs_gitpack.h) | **120** | **146** | P128 契约注释（[:96-126](../../src/code/code_vcs_gitpack.h)）+ `cmd_export_git` 声明（[:140](../../src/code/code_vcs_gitpack.h)） |
| [code_vcs_gitpack.cpp](../../src/code/code_vcs_gitpack.cpp) | **3,419** | **3,893** | 新增 `export_file` 结构（[:237](../../src/code/code_vcs_gitpack.cpp)）、tree 展开/排序/HEAD tree、worktree 预检/物化、index 写出、peel/packed-refs、选项与输出扩展 |
| [code_vcs_index.h](../../src/code/code_vcs_index.h) | **82** | **82（不变）** | DIRC v2 常量/字段模型；写侧已存在 |
| [code_vcs_index.cpp](../../src/code/code_vcs_index.cpp) | **1,115** | **1,115（不变）** | `build_binary_index`（[:970-1075](../../src/code/code_vcs_index.cpp)）/`save_binary_index`（[:1079-1098](../../src/code/code_vcs_index.cpp)）直接复用 |
| [code_vcs_tree.cpp](../../src/code/code_vcs_tree.cpp) | **747** | **747（不变）** | 复用 `write_worktree_file`/路径校验 |
| [code_vcs.h](../../src/code/code_vcs.h) | **291** | **303** | P128 契约注释（[:195-230](../../src/code/code_vcs.h)） |
| [code_vcs.cpp](../../src/code/code_vcs.cpp) | **1,362** | **1,365** | help 的 export-git 由 1 行扩为 4 行（[:235-238](../../src/code/code_vcs.cpp)），help 总数 68→**71**；分派/委托不变 |
| [build.ps1](../../ai/code-package/validation/build.ps1) | **39 源** | **39（不变）** | 无新增 `.cpp` |
| [smoke.ps1](../../ai/code-package/validation/smoke.ps1) | **590 条 Check** | **594 条** | +4 条 P128 断言（[:1733-1743](../../ai/code-package/validation/smoke.ps1)） |

`Ccode_vcs_gitpack` 仍是唯一实现 export 的 worker：P127 翻译与新的 index/worktree/packed-refs 阶段
共享同一 `code_vcs_gitpack_export_context`；命令对象 `Ccode_vcs::cmd_export_git`
（[code_vcs.cpp:1347-1350](../../src/code/code_vcs.cpp)）仍只做一行转发。

### 2.2 命令面：`export-git <dir> [--ref <ref>] [--packed-refs] [--worktree]`

```text
usage: export-git <dir> [--ref <ref>] [--packed-refs] [--worktree]
```

| 参数 | 语义 | 默认 |
| --- | --- | --- |
| `<dir>` | 目标 git 工作树根（`.git` 写在其下）。**必须不存在或为空目录**；非目录/非空 → `vcs_error` + exit 1（P127 行为不变） | 必填 |
| `--ref <ref>` | 选择 `.git/HEAD` 指向的分支；接受 `refs/heads/<b>` 与短名 `<b>`。解析到 `heads` 集合内，否则 `unknown ref` | `.code/HEAD` 符号分支 → `master` → 第一个 head |
| `--packed-refs` | refs/heads、refs/tags 写入 `<git-dir>/packed-refs`（annotated tag 带 `^` peel 行）；不写 tags 的 loose ref；唯一 loose ref 是 HEAD 分支 | 关（写 loose 分支/标签） |
| `--worktree` | 把导出 HEAD commit tree 的普通文件物化到 `<dir>/<path>`（使 `git status` 干净；POSIX 上 100755 设执行位） | 关（只写 `.git`，不写工作区） |
| `--dry-run` | **本轮不支持**（P127 设计稿有、落盘实现没有；P128 不引入，见 §5 #8） | — |

两选项均为 opt-in、可组合、可重复出现（幂等置位）；`--ref` 解析与 P127 完全一致
（[code_vcs_gitpack.cpp:3643-3675](../../src/code/code_vcs_gitpack.cpp)）。
选项未知（`--bogus`）、缺 `<dir>`、`--ref` 缺值/重复 → usage/`unknown option` + exit 1，
沿用 P127 的 `vcs_error: export git: ...` 口径（旧 smoke 断言继续通过）。

### 2.3 `<git-dir>/index`：DIRC v2 逐字段（本轮核心字节布局）

**写入口**：`Ccode_vcs_index::save_binary_index(<git-dir>/index, entries)`
（[:1079-1098](../../src/code/code_vcs_index.cpp)）→ `build_binary_index`
（[:970-1075](../../src/code/code_vcs_index.cpp)）→ `code_vcs_write_file_locked`（同目录 `.lock`
独占创建 + write + fsync + rename，[code_vcs_odb.cpp:429](../../src/code/code_vcs_odb.cpp)）。
**本轮不改 index 实现**：条目 oid 传入 40 位 hex 时，writer 自动按 **20 字节 SHA-1 oid + 20 字节
SHA-1 尾部**序列化（[:1064-1072](../../src/code/code_vcs_index.cpp)）。P128 的 `write_index`
（[code_vcs_gitpack.cpp:2872-2901](../../src/code/code_vcs_gitpack.cpp)）只做三件事：把
`export_file` 转成 `code_vcs_index_entry`（`oid = sha1`、`mode = index_mode`、`stage = 0`）、
`make_dirs(<git-dir>)`、`vcs.index.save_binary_index(...)`。

文件整体：

```text
 偏移   长度  字段
 0      4     "DIRC"（magic）
 4      4     u32 big-endian version = 2
 8      4     u32 big-endian entry count（= HEAD tree 展开后的文件/symlink/gitlink 条目数）
 12     ...   entry[count]（按 path 无符号字节序、同 path 按 stage 排序）
 ...    0     extension*：P128 不写任何扩展段（TREE/REUC/UNTR/… 都没有）
 +0     20    trailer = SHA-1(header + entries + extensions 的全部前序字节)
```

单条 entry（SHA-1 仓库；**固定头 62B** = stat 40B + oid 20B + flags 2B）：

| entry 内偏移 | 长度 | 字段 | P128 取值 |
| --- | --- | --- | --- |
| 0 | 4 | ctime seconds | **0** |
| 4 | 4 | ctime nanoseconds | **0** |
| 8 | 4 | mtime seconds | **0** |
| 12 | 4 | mtime nanoseconds | **0** |
| 16 | 4 | dev | **0** |
| 20 | 4 | ino | **0** |
| 24 | 4 | mode | **合法 mode**：`0100644`/`0100755`/`0120000`/`0160000`（八进制；16 进制 0x81A4/0x81ED/0xA000/0xE000） |
| 28 | 4 | uid | **0** |
| 32 | 4 | gid | **0** |
| 36 | 4 | file size（u32 截断） | **0** |
| 40 | 20 | object name（raw） | 翻译后的 git SHA-1（20 字节） |
| 60 | 2 | flags（u16 be） | `name_len \| (stage << 12)`；**bit15 assume-valid=0、bit14 extended=0**、bits13–12 stage=0、bits11–0 name_len（≥0x0FFF 时写 0x0FFF） |
| 62 | name_len | path | 仓库根相对的 `/` 分隔路径（原始字节，**不含 NUL**） |
| 62+name_len | 1 | NUL | 0 |
| … | 0–7 | padding | 全 0；补齐到「**从该条目起点算起**」的 8 字节倍数 |

关键不变式：

- **stat 区 40B 只有 mode 非零**（第 7 个 u32，entry 偏移 24）。理由与实测依据：
  mode 必须合法（否则 git `status` 直接 `BUG: unsupported ce_mode: 0`），stat 全零则被 git 接受
  （[29-git-internals-kb.md:220-232](../../ai/kb/29-git-internals-kb.md)、
  [04-minimal-impl.md:414-436](../../ai/kb/git-research/04-minimal-impl.md)）；
- **v2 没有 extended flags**：bit14（`0x4000`）必须 0；stage 恒 0（导出没有冲突态）；
- **路径长度上限** 4096（`CODE_VCS_INDEX_MAX_PATH`，[code_vcs_index.h:11](../../src/code/code_vcs_index.h)）；
  name_len 上限 0x0FFF（超长写 0x0FFF，git 会扫描 NUL 取真实长度）；
- **整文件上限** 256 MiB（`CODE_VCS_INDEX_MAX_FILE`，[:10](../../src/code/code_vcs_index.h)）；条目数 u32；
- **条目排序 = path 的无符号字节序（memcmp）**，同 path 按 stage；
  writer 内部的 `code_vcs_index_path_compare`（[:106-122](../../src/code/code_vcs_index.cpp)）用
  `unsigned char` 比较，保证 UTF-8/高位字节与 git 一致（[:106-107](../../src/code/code_vcs_index.cpp) 注释）；
- **目录不进入 index**：tree 的 `40000` 只是递归展开的容器（§2.4）；
- **index 只表达 HEAD tree**：git 只有一个 index，导出只会有一个 HEAD；其它分支/标签的历史在同对象库，
  但不在 index 里（与 `git clone`/`git checkout` 后的语义一致）；
- **索引写最后**（§2.7）：`--worktree` 物化成功后才写 index，保证 index 与工作区内容同源、同校验。

单条 entry 长度计算（git 的 `cache_entry_size` 等价）：

```text
entry_bytes = round_up(62 + path_len + 1, 8)          # SHA-1 仓库
例：path "a.txt"（5B）  → 62 + 5 + 1 = 68 → 72B（补 4B）
    path "src/main.cpp"（12B）→ 62 + 12 + 1 = 75 → 80B（补 5B）
```

### 2.4 tree 递归与字节排序：从 HEAD commit 到扁平 index 条目

导出的 HEAD 由 §2.6 决定；其 commit 的 tree 是本次 index/工作区文件的唯一根。实现分四步
（均为「写前」阶段）：

1. **`head_tree`（[:2799-2826](../../src/code/code_vcs_gitpack.cpp)）**：`export_read` 读导出 HEAD commit
   的 `.code` payload，`parse_native_commit` 取出 `tree <64hex>`（32B SHA-256），返回该 tree 的对象名。
   HEAD commit 来自 `default_branch` 的 head（[:3701-3705](../../src/code/code_vcs_gitpack.cpp)）或
   tags-only 的 peel 目标（[:3706-3728](../../src/code/code_vcs_gitpack.cpp)）。
2. **`collect_tree`（[:2698-2769](../../src/code/code_vcs_gitpack.cpp)）**：从该 tree 的 sha256 递归。
   翻译上下文只保存翻译后的 payload、不保存 tree 的 mode 文本，所以这里**重新读 native tree**，
   用 P127 的 `parse_native_tree`（[:2154](../../src/code/code_vcs_gitpack.cpp)）逐条解析
   `<mode> <name>\0<32B sha256>`：
   - 目录 `40000`/`040000` → 递归，子前缀 `path = prefix.empty() ? name : prefix + "/" + name`；
     深度超过 `CODE_VCS_MAX_DEPTH`（128）→ `tree too deep`；
   - 叶子 → `code_vcs_gitpack_export_file{path, mode, index_mode, sha1, sha256}`：
     `index_mode` 由 `export_index_mode`（[:2685-2692](../../src/code/code_vcs_gitpack.cpp)）映射
     `100644→0100644`、`100755→0100755`、`120000→0120000`、`160000→0160000`，其它 mode 报
     `unsupported tree entry mode`；`sha1` 从 `ctx.objects[sha256]` 取（必须 `state==2`，否则
     `untranslated tree entry`）；
   - 名称 `"."`/`".."` 直接拒绝（`tree entry name is not a safe path`）。
3. **`sort_files`（[:2774-2795](../../src/code/code_vcs_gitpack.cpp)）**：按 path 无符号字节序
   `std::sort`（比较器 `export_file_less`，[:2667-2681](../../src/code/code_vcs_gitpack.cpp)）；
   排序后逐条拒绝 `path > 4096`（`tree path too long: <前 64 字节>...`）与重复 path
   （`duplicate tree path: <path>`，两个 tree 条目扁平化到同一路径会让 index 产生歧义）。
4. **`check_worktree`（仅在 `--worktree` 时，[:2831-2866](../../src/code/code_vcs_gitpack.cpp)）**：
   见 §2.5。全部通过后进入写阶段（§2.7），因此 index 与工作区永远描述同一份已验证的扁平表。

mode 映射与工作区动作：

| `.code` tree mode | index mode（八进制） | `--worktree` 动作 |
| --- | --- | --- |
| `100644` | `0100644` | 写普通文件 |
| `100755` | `0100755` | 写普通文件（POSIX `chmod 0755`；Windows 无 exec 位，见 §5 #3） |
| `120000` | `0120000` | **fail-closed 报错**（`work tree export supports regular files only`，不写工作区） |
| `160000` | `0160000` | **fail-closed 报错**（同上；翻译阶段通常已因 gitlink 目标对象缺失而失败） |
| `40000`/`040000` | 不产生条目 | 递归目录 |

排序的语义说明：递归 DFS 的 tree 内顺序是 git 的 `base_name_compare`（目录以 `/` 参与比较），
而 index 要求全路径 memcmp 序（例如 `a.txt` < `a/x`）；两者对同一棵树的结果一致，但 `sort_files`
的**显式全局排序是正确性兜底**，writer 内部还会按 `(path, stage)` 再排序一次（幂等、无副作用）。

### 2.5 `--worktree`：工作区物化（opt-in）

```text
<dir>/                         目标工作树根（target）
<dir>/.git/index               总是写出的 DIRC v2 index（最后写）
<dir>/<path>                   --worktree 时写出的普通文件（100644/100755）
```

流程：

1. **写前预检**（`check_worktree`，[:2831-2866](../../src/code/code_vcs_gitpack.cpp)，在任何写之前）：
   - path 的**首段**（大小写不敏感，`code_vcs_lower`）等于 `.git` → `HEAD tree contains a .git path`；
   - 只有 `100644`/`100755` 可物化，出现 `120000`/`160000` →
     `work tree export supports regular files only: <path> (<mode>)`；
   - `.code` 内部路径（`code_vcs_is_repo_internal_path`）→ `work tree path is reserved`；
   - `code_vcs_is_safe_worktree_path` 不通过（夹带 host 分隔符、空段、`..` 等）→ `invalid work tree path`；
   - 任何一条失败都发生在第一个 `.git` 字节之前，**目标目录不被创建/写入**（fail-closed）。
2. **物化**（`write_worktree`，[:2906-2938](../../src/code/code_vcs_gitpack.cpp)）：复用
   `Ccode_vcs_tree::write_worktree_file`（[:591-635](../../src/code/code_vcs_tree.cpp)）——建父目录 →
   同目录 `code_vcs_checkout_` 前缀临时文件 → 写+fsync → `fclose` → `code_vcs_rename_replace` 原子替换；
   内容取 `.code` blob 的翻译后 payload（`ctx.objects[sha256].payload`；blob 翻译后逐字节不变，
   P127 §2.4），失败报 `can not materialize work tree file: <path>`；
3. **POSIX 执行位**：`#if LINUX_OS` 下对 `100755` 调 `chmod(full, 0755)`，失败报
   `can not set the executable bit: <path>`；Windows 分支没有 exec 位语义（§5 #3）；
4. **写序**：工作区全部写成功后才写 index（§2.7），因此「有 index ⇒ 工作区文件已经就位」；
5. 不删除目标里既有的文件（目标必须不存在或为空，见 §2.2），不写 `.git/` 内部，不写
   `.gitattributes` 驱动的 LF/CRLF 转换（按 blob 原字节写，见 §5 #10）。

### 2.6 `.git/packed-refs`（opt-in）、`.git/refs` 目录与 HEAD 指向策略

#### 2.6.1 packed-refs 文件格式

`--packed-refs` 时，refs 的唯一真相文件是 `<git-dir>/packed-refs`（`write_packed_refs`，
[code_vcs_gitpack.cpp:2992-3034](../../src/code/code_vcs_gitpack.cpp)）：

```text
# pack-refs with: peeled fully-peeled sorted
<40 hex sha1> refs/heads/<branch>
<40 hex sha1> refs/heads/<branch2>
<40 hex sha1> refs/tags/<lightweight-tag>
<40 hex sha1> refs/tags/<annotated-tag>
^<40 hex sha1>                       # annotated tag 递归 peel 后的目标（紧跟上一行）
```

- **首行 header**（逐字节）：`"# pack-refs with: peeled fully-peeled sorted\n"`；声明三个 trait：
  `peeled`/`fully-peeled`（所有 annotated tag 都带 `^` 行）、`sorted`（ref 行按 refname 字节序）；
  git 解析只要求首字符 `#`（读侧 [:1658-1660](../../src/code/code_vcs_gitpack.cpp) 直接跳过 `#` 行）。
- **排序**：先写 `heads`（`std::map` 名字节序），再写 `tags`（名字节序）——由于
  `refs/heads/` 的字节序小于 `refs/tags/`，这等价于「完整 refname 无符号字节序」的全局排序；
  `^` 行紧跟在对应 tag 行之后，不参与排序。
- **对象名**：目标 git 侧一律 **40 hex SHA-1**（翻译后的对象名）。
- **`^` peel 行**：只对 **annotated tag**（对象的 git type == tag）写；`export_peel`
  （[:2943-2988](../../src/code/code_vcs_gitpack.cpp)）沿 `.code` 的 64 hex `object` 引用递归解引用
  到**首个非 tag 对象**，深度上限 `CODE_VCS_GITPACK_MAX_TAG_PEEL` = **16**
  （[code_vcs_gitpack.cpp:36](../../src/code/code_vcs_gitpack.cpp)），超深报 `tag chain too deep`；
  轻量 tag（ref 直接指向 commit/tree/blob）**不写** peel 行。
- **文件写出**：整份文本一次性构造（校验/排序/peel 全在内存）→
  `export_write_text`（[:2599-2615](../../src/code/code_vcs_gitpack.cpp)，临时文件 + rename）；
  失败 → `vcs_error: export git: can not write: <path>`（不单独区分 packed-refs 文本）。

#### 2.6.2 loose refs、`.git/refs` 目录与 packed-refs 的取舍

| 场景 | packed-refs 内容 | loose refs | `.git/refs/` 目录 |
| --- | --- | --- | --- |
| 默认（无 `--packed-refs`） | 不写 | 每个 head/tag 一个 loose 文件（P127 行为） | 总是创建（loose ref 的父目录之外还显式 `make_dirs`） |
| `--packed-refs` | 全部 heads + tags | **只保留 HEAD 指向的分支**（`refs/heads/<b>`，与 packed 同值），其余 head/tag 只存在于 packed-refs | 总是创建 |
| `--packed-refs` 且 tags-only（detached HEAD） | 全部 tags | **不写任何 loose ref** | **必须显式创建**：否则 git `is_git_directory()` 认为 `<git-dir>` 不是仓库，实测 `git status/fsck/show-ref` 报 `fatal: not a git repository` |

为什么 HEAD 分支保留 loose ref：HEAD 文本是符号引用 `ref: refs/heads/<b>\n`，现代 git 能解析
packed 中的目标，但保留同值 loose ref 可避免不同 git 版本/工具在「unborn/符号解析」上的边界差异
（loose 覆盖 packed 且值相同，语义不变）；这也与 `git pack-refs --all` 之后 `HEAD` 仍指向 packed 分支的
形态兼容。tags-only detached HEAD 没有分支可保留，故不写 loose——于是 `.git/refs` 目录成为
「仓库可识别性」的关键，写 refs 前无条件
`code_vcs_make_dirs(<git-dir>/refs)`（[:3763-3769](../../src/code/code_vcs_gitpack.cpp)，
失败 `can not create git refs directory: <git-dir>`）。

#### 2.6.3 HEAD 指向策略（与 P127 一致，不改）

HEAD 候选分支（[code_vcs_gitpack.cpp:3643-3675](../../src/code/code_vcs_gitpack.cpp)）：

1. `--ref <ref>`：去掉 `refs/heads/` 前缀后在 `heads` 集合中查找，找不到 → 写前 `unknown ref: <ref>`；
2. 否则 `.code/HEAD` 是符号引用且目标分支在导出集合内 → 用它；
3. 否则 `heads` 里有 `master` → `master`；
4. 否则 `heads` 的第一个（`std::map` 字典序）；
5. `heads` 为空（tags-only）→ detach：按 tag 名顺序找第一个 peel 到 commit 的 tag，HEAD = 该 commit 的 40 hex
   （[code_vcs_gitpack.cpp:3706-3728](../../src/code/code_vcs_gitpack.cpp)）；一个都找不到 → 写前失败
   `no commit to export (refs/tags does not reach a commit)`。

写出的 HEAD 文本（[:3817-3833](../../src/code/code_vcs_gitpack.cpp)）：

```text
ref: refs/heads/<default-branch>\n      # 有分支时（含 --packed-refs 时仍写符号 HEAD）
<40 hex sha1>\n                          # tags-only detach 时
```

`--worktree` 物化的就是该 HEAD commit 的 tree（不是 `--ref` 之外的其它分支）。

### 2.7 写序、失败原子性与安全边界

实际写序（[code_vcs_gitpack.cpp:3676-3856](../../src/code/code_vcs_gitpack.cpp)）：

1. **源定位/refs/HEAD 解析**（P127 已有，[:3584-3675](../../src/code/code_vcs_gitpack.cpp)）；
2. **全量对象翻译**（P127 已有，先于任何写：坏对象/依赖缺失/环/超限都在写前失败，
   [:3676-3728](../../src/code/code_vcs_gitpack.cpp)）；
3. **P128 扁平化**（全在内存，[:3729-3748](../../src/code/code_vcs_gitpack.cpp)）：
   `head_tree` → `collect_tree` → `sort_files` →（`--worktree`）`check_worktree`；
   mode 白名单、路径安全、`.git`/`.code` 拒绝、symlink/gitlink fail-closed、深度/重复/超长路径检查；
   **任何失败仍发生在第一个 `.git` 字节之前**；
4. **创建目标目录**（[:3749-3755](../../src/code/code_vcs_gitpack.cpp)）；
5. **写 loose 对象**（P127 已有，内容寻址、已存在跳过，[:3756-3762](../../src/code/code_vcs_gitpack.cpp)）；
6. **总是创建 `<git-dir>/refs`**（[:3763-3769](../../src/code/code_vcs_gitpack.cpp)）：
   即使默认模式（loose ref 写入时也会创建父目录），这里显式创建，保证 tags-only + `--packed-refs`
   的零 loose ref 形态仍是 git 认可的仓库；
7. **写 refs**（[:3770-3816](../../src/code/code_vcs_gitpack.cpp)）：
   `--packed-refs` → 写 packed-refs + 可选 HEAD 分支 loose ref；默认 → 写全部 loose heads/tags；
8. **写 HEAD**（[:3817-3833](../../src/code/code_vcs_gitpack.cpp)）、**写 config**
   （[:3834-3839](../../src/code/code_vcs_gitpack.cpp)）；
9. **`--worktree` 物化工作区**（[:3840-3847](../../src/code/code_vcs_gitpack.cpp)）；
10. **最后写 index**（[:3848-3851](../../src/code/code_vcs_gitpack.cpp)）：
    实现注释明确「index 最后写，保证既有 index 始终描述实际存在的工作区文件」；
11. **输出**成功行（§2.8）。

原子性边界（如实）：

- 翻译、扁平化、排序、worktree 预检、index 序列化预校验全部在写前完成；坏 `.code`、坏 tree mode、
  symlink/gitlink（`--worktree`）、非法路径、`.git`/`.code` 路径都不会留下半截 index/worktree/packed-refs；
- 写阶段中途 I/O 失败（磁盘满/权限/杀毒占用）：可能留下部分 loose 对象（内容寻址，无害，重跑补齐）、
  部分 refs 或部分工作区文件；`.lock`+rename 保证**单文件**原子（packed-refs、单条 loose ref、index、
  每个工作区文件），但文件之间**没有跨文件事务**，重跑幂等收敛；
- index 最后写：worktree 物化失败时不写 index，不会出现「index 指向不存在文件」；
- 目标目录必须不存在或为空，因此不存在「与既有 git 仓库冲突/覆盖」问题（`--force` 不在本轮）；
- **不与运行中的 git 进程互斥**：`.git/index.lock` 只由 `save_binary_index` 自己的 `.lock` 短暂创建，
  不是 Git 的 lock 协议；导出期间外部 git 进程写同一目标不在防护范围（§5 #9）。

### 2.8 输出契约与错误面

| 场景 | stdout | exit |
| --- | --- | --- |
| 正常导出（无选项） | `vcs_export_git=ok objects=N refs=R head=<oid40> index=1 worktree=0 packed_refs=0` | 0 |
| `--worktree` | `... index=1 worktree=1 packed_refs=0` | 0 |
| `--packed-refs` | `... index=1 worktree=0 packed_refs=1` | 0 |
| 两选项同时 | `... index=1 worktree=1 packed_refs=1` | 0 |
| 任何失败 | `vcs_error: export git: <detail>`（stderr 行，stdout 不打印成功行） | 1 |

字段口径（printf 位于 [code_vcs_gitpack.cpp:3852-3855](../../src/code/code_vcs_gitpack.cpp)）：

| 字段 | 含义 |
| --- | --- |
| `objects=N` | 本次实际写出的 git 对象文件数（P127 口径：已存在同对象名跳过则不计） |
| `refs=R` | 导出的 heads + tags 数量（P127 口径；与 loose/packed 形态无关） |
| `head=<oid40>` | `.git/HEAD` 解析到的 40 hex（符号 HEAD 时是其目标分支的 commit） |
| `index=1` | **恒 1**：index 总是写（HEAD tree 为 0 文件时写「header+count=0+trailer」的合法空 index） |
| `worktree=W` | 1 = `--worktree` 且全部文件物化成功；0 = 未请求 |
| `packed_refs=P` | 1 = `--packed-refs` 且 packed-refs 写出成功；0 = 未请求 |

兼容性：P127 落盘的 3 条 smoke 断言是 `export-git` 的参数/目标错误路径
（[smoke.ps1:1714-1721](../../ai/code-package/validation/smoke.ps1)：缺参、目录非空、`--bogus`），
不读取成功行字段；P128 尾部追加字段不影响这些断言，4 条新增断言见 §4.2。

新增错误文本（实现口径，**不逐字冻结**；判定以 `vcs_error:` 前缀 + exit 1 + 写前失败为准）：

```text
usage: export-git <dir> [--ref <ref>] [--packed-refs] [--worktree]
unknown option: <opt>
target directory is not empty: <path>
target path is not a directory: <path>
target directory is inside the .code repository: <path>
can not read target directory: <path>
can not create target directory: <path>
can not create git directory: <git-dir>
can not create git refs directory: <git-dir>            （P128 新增，tags-only 场景必需）
can not write .git/index                                （P128 新增）
can not write: <path>                                   （refs/HEAD/config/packed-refs 统一文本）
can not materialize work tree file: <path>              （P128 新增）
can not set the executable bit: <path>                  （P128 新增，POSIX）
work tree export supports regular files only: <path> (<mode>)   （P128 新增，symlink/gitlink）
HEAD tree contains a .git path: <path>                  （P128 新增）
work tree path is reserved: <path>                      （P128 新增，.code 内部路径）
invalid work tree path: <path>                          （P128 新增）
tree too deep: <sha256> / exported HEAD is not a commit: <sha256> / not a tree object: <sha256>
tree entry name is not a safe path: <name> / unsupported tree entry mode <mode> in <path>
untranslated tree entry: <path> / untranslated work tree blob: <path>
untranslated branch target: <ref> / untranslated tag target: <ref>
tree path too long: <前 64 字节>... / duplicate tree path: <path>
tag chain too deep: <sha256> / corrupt tree object <sha256>: <detail>
```

P127 既有错误（`corrupt object` / `object not found` / `object dependency cycle` /
`translated payloads too large` / `can not write git object` / `no refs to export` / `unknown ref` 等）不变。

### 2.9 分派、help、常量与行数

- **分派不变**：`Ccode_vcs::run` 的 `export-git` 分支（[code_vcs.cpp:155](../../src/code/code_vcs.cpp)）
  与 `cmd_export_git` 委托（[:1347-1349](../../src/code/code_vcs.cpp)）不改；
- **help 从 68 行变 71 行**：export-git 由 1 行扩为 4 行（[code_vcs.cpp:235-238](../../src/code/code_vcs.cpp)）：

  ```text
    export-git <dir> [--ref <ref>] [--packed-refs] [--worktree]
                            write a standard git repository (sha1) from the .code objects: loose
                            objects, loose or packed refs, HEAD/config and a DIRC v2 .git/index;
                            --worktree also materializes the HEAD commit tree into <dir>
  ```

- **动作表/枚举不变**：`export-git` 不是 action；`vcs` 仍 `BIT20`、`CODE_ACTION_COUNT`=21、64 个壳类空壳不变；
- **build 39 源不变**：不新增 `.cpp`；index 写侧与 worktree helper 都是既有 TU；
- **常量**（P128 仅新增 1 个 peel 深度常量）：

| 常量 | 值 | 来源 | 用途 |
| --- | --- | --- | --- |
| `CODE_VCS_INDEX_HEADER` | 12 | [code_vcs_index.h:12](../../src/code/code_vcs_index.h) | DIRC 头 |
| `CODE_VCS_INDEX_STAT` | 40 | [:13](../../src/code/code_vcs_index.h) | 10×u32be stat 区 |
| `CODE_VCS_INDEX_FLAGS` | 2 | [:14](../../src/code/code_vcs_index.h) | flags |
| `CODE_VCS_INDEX_NAME_MASK` | 0x0fff | [:17](../../src/code/code_vcs_index.h) | path_len 上限 |
| `CODE_VCS_INDEX_ALIGN` | 8 | [:20](../../src/code/code_vcs_index.h) | 条目 8 字节对齐 |
| `CODE_VCS_INDEX_MAX_FILE` | 256 MiB | [:10](../../src/code/code_vcs_index.h) | index 总大小 |
| `CODE_VCS_INDEX_MAX_PATH` | 4096 | [:11](../../src/code/code_vcs_index.h) | 路径上限 |
| `CODE_VCS_GITPACK_SHA1_SIZE/HEX` | 20/40 | [gitpack.cpp:19-20](../../src/code/code_vcs_gitpack.cpp) | index oid、packed-refs 行宽 |
| `CODE_VCS_GITPACK_MAX_OBJECT` | 64 MiB | [:30](../../src/code/code_vcs_gitpack.cpp) | 单对象上限（工作区文件内容亦受此约束） |
| `CODE_VCS_GITPACK_MAX_TOTAL` | 1 GiB | [:31](../../src/code/code_vcs_gitpack.cpp) | 翻译缓存总量（工作区物化复用翻译 payload） |
| **`CODE_VCS_GITPACK_MAX_TAG_PEEL`** | **16** | **[:36](../../src/code/code_vcs_gitpack.cpp)** | **P128 新增：packed-refs 的 annotated tag 链 peel 深度** |
| `CODE_VCS_MAX_PATH` / `CODE_VCS_MAX_DEPTH` | 4096 / 128 | [code_vcs_odb.h:11-12](../../src/code/code_vcs_odb.h) | 路径/递归深度 |

- **行数**：`gitpack.cpp` +474 行（3,419 → 3,893）；`gitpack.h` +26（120 → 146）；
  `code_vcs.h` +12（291 → 303）；`code_vcs.cpp` +3（1,362 → 1,365）；`code_vcs_index.*`、
  `code_vcs_tree.*`、`build.ps1` 不变。

---

## 3. 使用示例

> **口径说明**：P128 实现已落盘（commit `92d83ce1`），本节命令与输出按最终实现编写；计数随夹具对象数
> 而定。实现轮已用独立自测脚本（`%TEMP%\p128\test_p128.ps1`，135/135 PASS）覆盖下列场景，
> 官方门的 Lead 复核见 §4。

### 3.0 夹具

```powershell
mkdir E:\work\p128-a; cd E:\work\p128-a
code_cli.exe vcs init .
"hello p128" > a.txt
"nested" > b.txt
mkdir sub; "deep" > sub\c.txt
code_cli.exe vcs add a.txt b.txt sub\c.txt
code_cli.exe vcs commit -m "first commit"
code_cli.exe vcs branch topic
code_cli.exe vcs tag v1                        # 轻量 tag -> commit
code_cli.exe vcs tag v2 -m "release v2"        # annotated tag -> tag 对象
```

预期 HEAD tree 展开（index 条目）：`a.txt`、`b.txt`、`sub/c.txt`（3 条；目录 `sub` 不产生条目）。

### 3.1 只写 index（默认，无 `--worktree`）

```powershell
code_cli.exe vcs export-git E:\work\p128-a-git
# 预期：vcs_export_git=ok objects=7 refs=4 head=<40 hex> index=1 worktree=0 packed_refs=0
# 对象数：3 blob（a.txt/b.txt/sub/c.txt）+ 2 tree（根 + sub）+ 1 commit + 1 annotated tag 对象 = 7
```

预期写入：

```text
E:\work\p128-a-git\.git\objects\<2>\<38>     7 个 loose zlib 对象（P127 不变）
E:\work\p128-a-git\.git\refs\heads\master    40 hex
E:\work\p128-a-git\.git\refs\heads\topic     40 hex
E:\work\p128-a-git\.git\refs\tags\v1         40 hex（lightweight -> commit）
E:\work\p128-a-git\.git\refs\tags\v2         40 hex（annotated tag 对象）
E:\work\p128-a-git\.git\HEAD                 "ref: refs/heads/master\n"
E:\work\p128-a-git\.git\config               [core] 三行（P127 不变）
E:\work\p128-a-git\.git\refs\                目录总是存在（P128 显式创建）
E:\work\p128-a-git\.git\index                DIRC v2，count=3，尾部 20B SHA-1（本轮新增）
不存在：工作区文件、.git/packed-refs、.git/logs/**
```

自校验（本仓库命令读回自己写的 index）：

```powershell
cd E:\work\p128-a-git
code_cli.exe vcs read-tree --index .git\index
# 预期：vcs_read_tree=ok entries=3 source=git
code_cli.exe vcs ls-files --stage
# 预期：
# vcs_ls_files_line 100644 <sha1 a.txt> 0 a.txt
# vcs_ls_files_line 100644 <sha1 b.txt> 0 b.txt
# vcs_ls_files_line 100644 <sha1 sub/c.txt> 0 sub/c.txt
# vcs_ls_files=ok files=3
```

此时 `git status` 仍然**不干净**（index/tree 一致，但工作区没有任何文件 → 显示删除）——这正是 `--worktree`
要解决的场景：

```powershell
git -C E:\work\p128-a-git status --porcelain
# 预期：<空格>D a.txt / <空格>D b.txt / <空格>D sub/c.txt
# （porcelain 两列：X=index 对 HEAD，Y=工作区对 index；index 与 HEAD 一致、工作区缺文件 →
#   X=空格、Y=D，即未暂存的删除；无 index 时则是 untracked 全量）
```

### 3.2 `--worktree`：工作区物化后 `git status` 干净

```powershell
code_cli.exe vcs export-git E:\work\p128-a-wt --worktree
# 预期：vcs_export_git=ok objects=7 refs=4 head=<40 hex> index=1 worktree=1 packed_refs=0
git -C E:\work\p128-a-wt status --porcelain
# 预期：无输出（exit 0）——index 与 HEAD tree 一致、index 与工作区内容一致
# 注：index stat 全零，git 首次 status 会按内容重新哈希（ce_compare_data），可能顺手刷新 .git/index 的
#     stat cache；内容一致所以输出仍干净。实现轮实测：git status --porcelain 为空；
#     status 前后 .git/index 是否被 git 改写由 LEAD 补充实测（§4.3/§5 #1）
git -C E:\work\p128-a-wt ls-files
# 预期：a.txt / b.txt / sub/c.txt
git -C E:\work\p128-a-wt fsck --strict
# 预期：exit 0（loose 对象 + index 均合法；实现轮实测 0 错误）
```

### 3.3 `--packed-refs`：refs 收敛成单文件

```powershell
code_cli.exe vcs export-git E:\work\p128-a-pr --packed-refs
# 预期：vcs_export_git=ok objects=7 refs=4 head=<40 hex> index=1 worktree=0 packed_refs=1
Get-Content E:\work\p128-a-pr\.git\packed-refs
# 预期（逐字节，按 refname 排序）：
# # pack-refs with: peeled fully-peeled sorted
# <40 hex master> refs/heads/master
# <40 hex topic> refs/heads/topic
# <40 hex v1> refs/tags/v1
# <40 hex v2 tag 对象> refs/tags/v2
# ^<40 hex v2 peel 到 commit 的目标>
# loose ref 只剩 HEAD 分支：
Test-Path E:\work\p128-a-pr\.git\refs\heads\master   # True（与 packed 同值）
Test-Path E:\work\p128-a-pr\.git\refs\tags\v2        # False（只在 packed）
git -C E:\work\p128-a-pr show-ref
# 预期列出 refs/heads/master、refs/heads/topic、refs/tags/v1、refs/tags/v2
git -C E:\work\p128-a-pr fsck --strict
# 预期：exit 0（实现轮实测）
```

**tags-only detached + `--packed-refs`（`.git/refs` 修复的回归场景）**：

```powershell
# 夹具：只有 annotated tag、没有 refs/heads 的 .code 仓库
code_cli.exe vcs tag v2 -m "release v2"        # 在某 commit 上打 annotated tag，然后删除所有分支文件
code_cli.exe vcs export-git E:\work\p128-a-tagpr --packed-refs
# 预期：head=<tag peel 后的 commit>；.git/HEAD 为 "<40 hex>\n"（detached）
# 预期：.git/packed-refs 只有 refs/tags/v2 + ^ 行；没有任何 loose ref；
#       但 .git/refs 目录存在（否则 git 不认这个仓库）
Test-Path E:\work\p128-a-tagpr\.git\refs             # True（P128 显式创建）
git -C E:\work\p128-a-tagpr status --porcelain       # 不报 "not a git repository"；无 --worktree 时显示删除
git -C E:\work\p128-a-tagpr show-ref                 # 列出 refs/tags/v2（来自 packed-refs）
git -C E:\work\p128-a-tagpr fsck --strict            # exit 0
```

### 3.4 两选项同时 / `--ref` 过滤

```powershell
code_cli.exe vcs export-git E:\work\p128-a-all --worktree --packed-refs
# 预期：vcs_export_git=ok objects=7 refs=4 head=<40 hex> index=1 worktree=1 packed_refs=1
# 预期：.git/packed-refs + HEAD 分支 loose ref + 工作区 a.txt/b.txt/sub/c.txt 同时存在
git -C E:\work\p128-a-all status --porcelain     # 预期无输出

# --ref 只影响 HEAD 指向（不改导出 refs 集合；P127 语义：--ref 只选默认分支）
code_cli.exe vcs export-git E:\work\p128-a-topic --ref refs/heads/topic --worktree
# 预期：head=<topic commit>；index/工作区来自 topic 的 tree；refs 仍是 master/topic/v1/v2
```

### 3.5 错误场景（预期，实现轮已自测）

```powershell
cd E:\work\p128-a
code_cli.exe vcs export-git out --bogus
# vcs_error: export git: unknown option: --bogus                 exit 1
code_cli.exe vcs export-git out --ref no-such
# vcs_error: export git: unknown ref: no-such                    exit 1（写前）
code_cli.exe vcs export-git notempty                             # 目录非空
# vcs_error: export git: target directory is not empty: ...       exit 1（P127 行为不变）

# 含 symlink/gitlink 的历史（例如从真实 git import 的仓库）加 --worktree：
code_cli.exe vcs export-git out-sym --worktree
# 预期（fail-closed，目标不落盘）：
# vcs_error: export git: work tree export supports regular files only: <path> (120000)   exit 1
# 不加 --worktree 时 index 仍按 0120000/0160000 忠实写出，导出成功
```

---

## 4. 验证

### 4.1 官方门禁

| 门禁 | 期望 | 结果 |
| --- | --- | --- |
| [build.ps1](../../ai/code-package/validation/build.ps1) | **39 源不变**、0 error / 0 warning | 实现轮：同源 Zig clang 全量 temp 编译 `-Wall -Wextra` **0 warning**；官方 build 复跑 `<!-- LEAD: build 0/0 -->` |
| [build_gen.ps1](../../ai/code-package/validation/build_gen.ps1) | `[build_gen] ok` | `<!-- LEAD: [build_gen] ok -->` |
| [smoke.ps1](../../ai/code-package/validation/smoke.ps1) | **pass=594 fail=0**（590 + 4 条 P128 断言） | 静态计数 **594**；实现轮共享 smoke **594/594 PASS**（[AGENTS.md §5](../../AGENTS.md) 门禁已更新为 594） |
| `vcs help` | **71 行**（68 + export-git 说明 3 行） | 静态计数 **71**（`cmd_help` printf，[code_vcs.cpp:167-241](../../src/code/code_vcs.cpp)） |
| action_diff | 动作表/枚举不变（vcs=BIT20、`CODE_ACTION_COUNT`=21） | `<!-- LEAD: action_diff ok，表不变 -->` |
| capability | 35/35/0/0（只追加 note） | `capability=ok total=35 supported=35 partial=0 planned=0`（本文档轮实测，见 §4.4） |
| doc_links | `doc_links=ok`（本文写出后复跑） | `doc_links=ok files=130 links=2261`（本文档轮写出后实测，见 §4.4） |
| git 2.45.2 对拍 | `git status` 干净、`git ls-files --stage` 与 index 一致、`git fsck` 通过、packed-refs 可读 | 实现轮实测：`git fsck --strict` 0 错误、`git status --porcelain` 空、`git ls-files` 与 `git ls-tree` 一致、`git show-ref`/`tag` 正常、tags-only detached 可识别（详见 §4.3） |
| POSIX 分支 | 只编译不运行（沿用既有边界） | 实现轮：`-DWINDOWS_OS=0 -DLINUX_OS=1` 编译 **0 error** |

### 4.2 4 条新增 smoke 断言（落盘实测）

P128 的 4 条断言覆盖「index 存在、DIRC magic、`--worktree` 物化、`--packed-refs` 文件」四个面
（[smoke.ps1:1733-1743](../../ai/code-package/validation/smoke.ps1)）：

1. **`vcs export-git index`**（[:1733-1734](../../ai/code-package/validation/smoke.ps1)）：
   默认 `export-git out1.git` 退出 0 且输出匹配 `vcs_export_git=ok .*index=1`。
2. **`vcs export-git index dirc`**（[:1735-1738](../../ai/code-package/validation/smoke.ps1)）：
   `out1.git/.git/index` 存在，且前 4 字节为 **`DIRC`**（独立二进制解析校验）。
3. **`vcs export-git worktree`**（[:1739-1740](../../ai/code-package/validation/smoke.ps1)）：
   `--worktree` 退出 0、输出含 `worktree=1`，且 `out2.git\a.txt` 被物化。
4. **`vcs export-git packed refs`**（[:1741-1743](../../ai/code-package/validation/smoke.ps1)）：
   `--packed-refs` 退出 0、输出含 `packed_refs=1`、`.git/packed-refs` 存在且含 `refs/heads/master`。

`<!-- LEAD: 官方 smoke 复跑确认 pass=594 fail=0 -->`

### 4.3 git 2.45.2 对拍方法（本机 `git version 2.45.2.windows.1`）

**A. index 条目对拍（逐条目，不比 stat 字节）**

```powershell
code_cli.exe vcs export-git E:\work\p128-a-x --worktree
git -C E:\work\p128-a-x ls-files --stage
# 每行：<mode> <40 hex sha1> <stage>\t<path>
cd E:\work\p128-a-x
code_cli.exe vcs ls-files --stage
# 每行：vcs_ls_files_line <mode 八进制> <40 hex sha1> <stage> <path>
# 期望：两边 mode/oid/stage/path 集合逐条相等（index 顺序也相等，因为都是 path 字节序）
# 实现轮实测：git ls-files 与 git ls-tree -r 的文件集合一致；vcs ls-files 与 git ls-files --stage 一致
git -C E:\work\p128-a-x ls-files | Measure-Object -Line      # = index 条目数
```

**B. `git status` 干净性与零 stat 行为**

```powershell
git -C E:\work\p128-a-x status --porcelain        # 实现轮实测：无输出
git -C E:\work\p128-a-x status                    # 预期："nothing to commit, working tree clean"
git -C E:\work\p128-a-x diff-files                 # 预期：无输出（stat 全零会先按内容确认）
git -C E:\work\p128-a-x update-index --refresh
# 零 stat 的关键实测：refresh 是否改写 .git/index（stat cache 回填）、status 退出码与是否报
# "needs update"，由 Lead 补充：<!-- LEAD: git status 前后 .git/index 是否变化 / diff-files 输出 -->
```

**C. `git fsck` 与对象/refs**

```powershell
git -C E:\work\p128-a-x fsck --strict             # 实现轮实测：exit 0，0 error
git -C E:\work\p128-a-x rev-parse HEAD            # = 导出输出里的 head=<40 hex>
git -C E:\work\p128-a-x log --oneline             # 预期 first commit
git -C E:\work\p128-a-x show-ref                  # 默认模式列 loose refs
code_cli.exe vcs export-git E:\work\p128-a-p --packed-refs
git -C E:\work\p128-a-p show-ref                  # packed-refs 模式的 refs 集合应与默认模式相同
git -C E:\work\p128-a-p tag -l                    # v1 v2
git -C E:\work\p128-a-p fsck --strict             # exit 0
```

**D. packed-refs 的 peel 行对拍**

```powershell
git -C E:\work\p128-a-p rev-parse 'refs/tags/v2^{}'      # annotated tag peel 后的 commit
# 期望：等于 .git/packed-refs 中 v2 下一行 "^<40 hex>" 的值
git -C E:\work\p128-a-p rev-parse refs/tags/v1            # 轻量 tag 直接是 commit；packed-refs 无 ^ 行
```

**E. 往返/回归（P127 已有，P128 不回归）**

- 实现轮实测：export → `git gc` → `vcs import-git` 往返后 `.code` 对象集合 sha256 一致；
- `git fsck --strict` 通过、`git gc` 可执行（loose 对象可打包）；
- P126 导入 → P127 export → P128 export 的 `git rev-list --objects --all` 对象集合仍与原件一致
  （P128 只加 index/worktree/packed-refs，不改对象/ref 翻译）；
- `git status` 在**无** `--worktree` 时仍显示删除/未跟踪（与 P127 行为一致，证明 index 是增量能力）。

**F. symlink / gitlink 场景（实现轮实测）**

```powershell
# 真实 git 仓库含 symlink（mode 120000）-> git gc -> vcs import-git -> vcs export-git
# 1) 不带 --worktree：导出成功，index 中该条目为 0120000（git ls-files --stage 可验证）
# 2) 带 --worktree：写前失败，目标目录不创建：
#    vcs_error: export git: work tree export supports regular files only: <path> (120000)   exit 1
```

### 4.4 文档轮证据（P128 源码快照 + 可自查项，2026-12-01）

| 项 | 实测 | 来源 |
| --- | --- | --- |
| P128 源码快照（本文档轮实测） | `gitpack.h` **146** / `gitpack.cpp` **3,893**；`gitpack.cpp` 新增 P128 区 [:2665-3034](../../src/code/code_vcs_gitpack.cpp)；`index.h` 82 / `index.cpp` 1,115（不变）；`tree.h` 101 / `tree.cpp` 747（不变）；`code_vcs.h` 303 / `code_vcs.cpp` 1,365 | 逐文件 `(Get-Content).Length` 实测（2026-12-01 10:2x） |
| P128 新增函数行号 | `export_file` [:237](../../src/code/code_vcs_gitpack.cpp)、`collect_tree` [:2698](../../src/code/code_vcs_gitpack.cpp)、`sort_files` [:2774](../../src/code/code_vcs_gitpack.cpp)、`head_tree` [:2799](../../src/code/code_vcs_gitpack.cpp)、`check_worktree` [:2831](../../src/code/code_vcs_gitpack.cpp)、`write_index` [:2872](../../src/code/code_vcs_gitpack.cpp)、`write_worktree` [:2906](../../src/code/code_vcs_gitpack.cpp)、`peel` [:2943](../../src/code/code_vcs_gitpack.cpp)、`write_packed_refs` [:2992](../../src/code/code_vcs_gitpack.cpp)、`cmd_export_git` [:3506](../../src/code/code_vcs_gitpack.cpp)、refs 目录 [:3763-3769](../../src/code/code_vcs_gitpack.cpp)、成功 printf [:3852](../../src/code/code_vcs_gitpack.cpp) | 只读源码 |
| index 写侧复用 | `build_binary_index` [:970-1075](../../src/code/code_vcs_index.cpp)、`save_binary_index` [:1079-1098](../../src/code/code_vcs_index.cpp)，`code_vcs_index.*`/`code_vcs_tree.*`/`code_vcs_pack.*` 均未改动 | 只读源码 + mtime |
| packed-refs 读侧现状 | [:1625-1688](../../src/code/code_vcs_gitpack.cpp)；`#`/`^` 行跳过、loose 优先（[collect_refs :1719-1742](../../src/code/code_vcs_gitpack.cpp)） | 只读源码 |
| help / smoke / build | help printf **71 行**（68+3）；smoke **594** 条 `Check '...'`（590+4）；build **39 源**不变 | 静态计数 |
| capability | `capability=ok total=35 supported=35 partial=0 planned=0`（本文档轮实测） | 本文写 capability 后复跑（§7） |
| doc_links | 写出本文前 `files=129 links=2091`；写出本文后 `files=130 links=2261`（实测） | 本文档轮实测 |
| 实现轮自测 | `%TEMP%\p128\test_p128.ps1` **135/135 PASS**：默认/`--worktree`/`--packed-refs`/组合/`--ref`、index 独立二进制解析（DIRC/版本/trailer/stat 全零/字节序）、`git fsck --strict` 0 错、`git status --porcelain` 空、`ls-files` 与 `ls-tree` 一致、tags-only detached、export→`git gc`→import 往返 sha256 一致、symlink 120000、失败路径；共享 smoke **594/594** | 实现轮报告（gitexport2-worker） |
| 端到端官方复核 | `<!-- LEAD: 官方 build/build_gen/action_diff 复跑；git status 前后 index 是否回写 -->` | — |

### 4.5 待 Lead 回填清单

1. `build.ps1` 0 error / 0 warning（39 源）与 `build_gen.ps1` 结果（实现轮 temp 编译已 0 warning）；
2. 官方 `smoke.ps1` 复跑确认 **pass=594 fail=0**；
3. `vcs help` 落盘行数确认 **71** 与 export-git 4 行文本；
4. `action_diff` / POSIX 分支编译结果（实现轮 POSIX 编译 0 error）；
5. git 2.45.2：`git status` 前后 `.git/index` 是否被改写（stat cache 回填）、`diff-files` 输出；
6. `capability_check.py` / `doc_links_check.py` 最终输出；
7. 实现文件最终行数与本文 §2.1/§7 数字一致性（若后续再改，以最终代码为准）；
8. commit message（一行英文 ≤72 字符，实现提交为 `92d83ce1`）与 tag（`code-package-p128`，是否推送由 Lead 定）；
9. `doc/code-database/README.md` 的文档索引（01–124 → 01–125）由 Lead 收口（本文写域外）。

---

## 5. 限制（如实）

1. **index stat 全零**：ctime/mtime/dev/ino/uid/gid/size 全写 0，只写合法 mode。git 2.45 已实测接受这种
   最小 v2 index（`ls-files`/`write-tree`/`status`），但代价是 `git status` 每次对每个文件做内容哈希
   （`ce_compare_data`）而非 stat 快路径；git 是否会在 `status`/`add`/`commit` 过程中**回写 `.git/index`**
   刷新 stat cache 属遗留开放问题（[04-minimal-impl.md:665](../../ai/kb/git-research/04-minimal-impl.md)），
   本轮实现轮实测 `git status --porcelain` 为空，回写行为由 Lead 补充实测（§4.3 B）。
   不写真实 stat 也意味着 `git status` 的性能会随仓库文件数线性变差。
2. **index 只覆盖 HEAD tree**：只生成当前 HEAD commit 的条目；其它分支/标签的历史在对象库中可达但
   不在 index（git 语义本就只有一个 index）。**不写任何扩展段**（TREE/REUC/UNTR/FSMN/EOIE/IEOT）：
   git 会当作没有 cache-tree 重新计算；没有 skip-worktree/intent-to-add 等扩展语义。
3. **`--worktree` 只物化普通文件**：`120000` symlink 与 `160000` gitlink **fail-closed**（写前报错，
   目标不落盘）；不创建符号链接。POSIX 上 100755 会 `chmod 0755`；Windows 无 POSIX exec 位：index 写
   `0100755` 的文件物化后仍是普通文件，`core.filemode=true` 与实际文件状态可能不一致（`git status`
   是否报 mode change **需在 Windows 上实测确认**）；CRLF/`core.autocrlf`、`.gitattributes` 转换不处理
   （按 blob 原字节写）。
4. **`--packed-refs` 只覆盖 heads/tags**：与 P127 导出范围一致；其它 ref 命名空间（remotes/notes/replace）
   不导出。HEAD 分支仍保留一条 loose ref，因此不是 `git pack-refs --all` 那样的「零 loose ref」形态；
   `^` peel 行只对 annotated tag 生成，tag 链 peel 深度上限 **16**，超深/成环会写前失败。
5. **`.git/refs` 目录总是创建**：这是 git 仓库识别（`HEAD`/`objects`/`refs` 三件套）的兼容要求，
   即使默认模式也显式 `make_dirs`；tags-only + `--packed-refs` 的全部 loose ref 为 0，仅靠该目录
   让 `git status/fsck/show-ref` 正常工作。
6. **无 reflog**：不写 `.git/logs/HEAD`、`.git/logs/refs/**`；导出后 `git reflog` 为空（`git log` 正常），
   需要 reflog 的工具/流程需自行 `git update-ref` 或后续操作生成。
7. **无 delta / 无 pack 写出**：沿用 P127——只写 loose zlib 对象，不写 `objects/pack/*.pack|*.idx`、
   不写多 pack、multi-pack-index、bitmap、commit-graph、alternates（P121 的 `.code` 单 pack 亦无 delta）；
   目标仓库是海量小文件，体积/文件数大于 `git gc` 产物；导出后建议用户自行 `git gc`/`git repack`
   （git 侧操作，不在本轮）。
8. **SHA-1 只作兼容标识，不是安全边界**：同 P127 §5 #5；不实现 git 的 sha1dc 碰撞检测，
   `import.map` 反向对照只能发现不一致，不能抵御恶意构造的 SHA-1 碰撞。
9. **无 `--dry-run` / 无 `--force` / 无增量**：每次全量翻译并写对象（已存在同对象名跳过），
   目标必须不存在或为空；不能向既有 git 仓库增量更新同一分支；不合并既有 `.git/HEAD`/`config`。
10. **无并发/git 锁**：不按 git 的 lock 协议与运行中的 git 进程互斥；`.git/index.lock` 只是
    `save_binary_index` 自己的 `.lock` 临时文件。导出期间外部工具写同一目标可能互相覆盖。
11. **路径/编码边界**：tree 名称按 raw 字节写入 index/工作区；Windows 文件名编码为 ACP/UTF-16 转换，
    非 ACP 字符、长路径（未用 `\\?\`）、UNC 可能失败（沿用既有边界，[AGENTS §8](../../AGENTS.md)）；
    git 要求路径 UTF-8 NFC，本实现不做 Unicode 归一化。
12. **submodule / gitlink 不支持**：`160000` 的 gitlink 目标对象通常不在 `.code` 对象库，翻译阶段即失败；
    `--worktree` 明确拒绝；`.gitmodules`、嵌套仓库均不处理（P129 §6 #4）。
13. **失败原子性边界**：翻译/扁平化/排序/预检/序列化在写前完成；写阶段中途 I/O 失败会留下部分 loose
    对象（内容寻址、可重跑补齐）、部分工作区文件或部分 refs；`.lock`+rename 保证单文件原子，
    但文件之间无事务/回滚。index 最后写，因此不会出现 index 指向未物化文件的状态。
14. **错误文本不冻结**：`vcs_error: export git: ...` 的新增文本（§2.8）不属于 P106–P127 冻结行；
    判定以「`vcs_error:` 前缀 + exit 1 + 写前失败」为准。
15. **文档索引未同步**：`doc/code-database/README.md` 的「文档 01–N」由 Lead 收口时统一回填（本文写域外）；
    本文只保证自身相对链接有效（§4.1）。

---

## 6. P129 建议

1. **`.code/packed-refs` 写侧补完**：新增 `vcs pack-refs [--all]`（或 `gc`/`repack` 末尾）把 loose refs
   排序合并进 `.code/packed-refs`：原子整份重写、annotated tag 保留 `^` peel 行、loose 删除、
   崩溃后 loose/packed 至少一侧可读；与 `update_ref_atomic` 的 lock/rename 语义对齐。
   同时把 P128 的 `--packed-refs` trait 行/peel 行与 `git pack-refs --all` 产物做逐字节对拍
   （含无 peel 的轻量 tag 场景）。
2. **SHA-1 仓库全链路**：让 vcs 引擎以 git 原生 **SHA-1 对象格式**直接读写一个 `.git` 仓库
   （`core.repositoryformatversion`/`object-format=sha1`、SHA-1 index/refs/pack 读写、
   `rev-parse --show-object-format` 级兼容），而不是「SHA-256 `.code` + 翻译层」；
   与现有 `.code` SHA-256 仓储做双向桥（P126 import/P127 export 的映射表可复用）。
   这是「iwant 与 git 真正互通」的终局形态。
3. **完整 index 能力栈（作者口径的「index 3.0」）**：
   - index v3/v4：extended flags（skip-worktree/intent-to-add）、v4 前缀压缩路径；
   - **真实 stat cache 回填**（ctime/mtime/dev/ino/uid/gid/size，Windows 语义单独实测），
     消除「每次 status 全量重哈希」的代价，并支持 `git status` 的 stat 快路径；
   - 扩展段：TREE（cache-tree）、REUC、UNTR、FSMN、EOIE、IEOT；
   - split index / sparse index；`vcs update-index --refresh` 等价命令；与 `git update-index --index-version 2/3/4`
     产物逐字段对拍。
4. **submodule / gitlink**：`160000` 的对象映射（import/export 都不丢）、`.gitmodules`、嵌套仓库、
   递归物化（`--recurse-submodules`）；submodule 的 index/工作区语义与普通文件不同，需要单独设计。
5. **delta / pack 写出**：git pack v2 写侧（OFS/REF delta、idx v2、CRC32、pack/index 双 SHA-1 校验和），
   `--pack` 选项与 `git gc` 产物对拍；与 P121–P124 的 VSPK 容器明确分层（VSPK 仍服务 `.code` 自身）。
6. **导出映射持久化与增量**：sha256→sha1 映射落盘（`.code/export.map`）、已导出对象跳过、
   `--since`/`--max-count`/浅导出、大仓库流式写（当前 1 GiB 翻译缓存上限）。
7. **覆盖策略与元数据**：`--force`（带旧值校验的 ref 更新）、导出后写 `.git/logs/**` reflog、
   `--branch` 指定导出默认分支、HEAD 切换、并发 git 进程检测。
8. **工作区物化语义**：symlink（有权限平台）、Windows exec bit 模拟、CRLF/autocrlf 与 `.gitattributes`、
   文件时间戳/排序；把「`--worktree` 后 `git status` 干净」固定成回归断言（P128 已有 4 条断言基础）。
9. **测试固化**：把「index 条目/排序/尾部哈希与 git 对拍、`git ls-files --stage`、`git status` 干净、
   packed-refs 排序与 `^` peel、tags-only `.git/refs`、工作区内容」写进
   [vcs_oracle.ps1](../../ai/code-package/validation/vcs_oracle.ps1)（无 git 时 skipped）或
   `CODE_VCS_GITPACK_TEST` guarded main。

---

## 7. 版本

| 项 | 值 |
| --- | --- |
| 轮次 | **P128**（export-git 写 git index/工作区/packed-refs：DIRC v2 index 总是写且最后写；`--worktree` 物化普通文件 + POSIX chmod；`--packed-refs` 含 `^<peeled>` 行；`.git/refs` 总是创建；输出追加 index/worktree/packed_refs 字段；无 index 扩展/真实 stat/reflog/delta pack/submodule） |
| 实现提交 | **92d83ce1** `Add git index worktree and packed refs export`（Lead 合入；本文档同一提交） |
| 新增（实现，写域外） | [code_vcs_gitpack.h](../../src/code/code_vcs_gitpack.h)（120→146，契约注释）+ [.cpp](../../src/code/code_vcs_gitpack.cpp)（3,419→3,893：`export_file` 结构、`collect_tree`/`sort_files`/`head_tree`/`check_worktree`/`write_index`/`write_worktree`/`peel`/`write_packed_refs`、`.git/refs` 创建、选项与输出）；[code_vcs.h](../../src/code/code_vcs.h)（291→303 契约注释）；[code_vcs.cpp](../../src/code/code_vcs.cpp)（1,362→1,365：help export-git 1→4 行，help 68→71）；[smoke.ps1](../../ai/code-package/validation/smoke.ps1)（590→594，+4 断言）。`code_vcs_index.*`/`code_vcs_tree.*`/`code_vcs_pack.*`/`build.ps1` 未改动 |
| 修改（本文写域） | [capability.json](../../ai/code-package/validation/capability.json)：`vcs-object-store` note 追加 `; P128 export index/worktree/packed-refs`（条目 **35 不变**） |
| 新增（文档，写域） | `doc/code-database/125-p128-git-index-export.md`（本文） |
| capability_check | `capability=ok total=35 supported=35 partial=0 planned=0`（本文档轮实测，2026-12-01；Lead 集成后复查） |
| doc_links_check | `doc_links=ok files=130 links=2261`（本文写出后实测，2026-12-01） |
| build | 实现轮同源 `-Wall -Wextra` temp 编译 0 warning、POSIX 分支 0 error；官方 build/build_gen `<!-- LEAD -->` |
| smoke | **594/594 PASS**（实现轮共享 smoke；静态计数 594 = 590+4） |
| help | **71 行**（68+3；export-git 4 行说明） |
| action_diff | `<!-- LEAD: 动作表/枚举不变（vcs=BIT20，CODE_ACTION_COUNT=21） -->` |
| git 证据 | 实现轮：`git fsck --strict` exit 0 / `git status --porcelain` 空 / `git ls-files` 与 `git ls-tree` 一致 / `git show-ref`/`tag` 正常 / tags-only detached 可识别 / export→`git gc`→import 往返 sha256 一致 / symlink 120000 fail-closed |
| 规模基线（P127） | `gitpack.cpp` 3,419、`gitpack.h` 120、`index.cpp` 1,115、`index.h` 82、`tree.cpp` 747、`code_vcs.cpp` 1,362、`code_vcs.h` 291；help 68；smoke 590；build 39 源 |
| 规模（P128 落盘） | `gitpack.cpp` **3,893**、`gitpack.h` **146**、`code_vcs.cpp` **1,365**、`code_vcs.h` **303**；`index.*`/`tree.*` 不变；help **71**；smoke **594**；build 39 源 |
| 文档轮端到端实测 | 本文只读 P128 源码快照并实测 capability/doc_links/smoke/help 计数；P128 导出/对拍证据见实现轮 135/135 自测（§4.4） |
| 实测时间/环境 | 2026-12-01（Asia/Shanghai）；Windows；git 2.45.2.windows.1；Zig clang（build 工具链） |
| commit（文档收口） | `<!-- LEAD: 一行英文 ≤72 字符 -->` |
| tag | `code-package-p128`（Lead 决定是否推送） |

---

## 附录 A：DIRC v2 index / packed-refs / 输出契约速查

```text
.git/index（总是写；最后写；SHA-1 仓库）
  header   12B : "DIRC" + u32be 2 + u32be entry_count
  entry[count] : 每条
      offset 0   40B stat（10×u32be：ctime/mtime/dev/ino/mode/uid/gid/size）
                     → 只有第 24 字节处的 mode 非零，其余 0
      offset 40  20B raw SHA-1 oid（翻译后的 git 对象名）
      offset 60  2B  flags（u16be：bit15 assume-valid=0，bit14 extended=0，
                             bits13-12 stage=0，bits11-0 name_len 上限 0xFFF）
      offset 62  path_len 字节 path + 1B NUL + 0..7B NUL 填充
                     → 条目总长 round_up(62 + path_len + 1, 8)
  extension* : 本轮不写任何扩展（TREE/REUC/UNTR/FSMN/EOIE/IEOT 均无）
  trailer  20B : SHA-1(header + entries + extensions 全部前序字节)
  排序：path 无符号字节序（memcmp），同 path 按 stage；目录 40000 不进入 index
  模式：0100644 / 0100755 / 0120000 / 0160000（八进制）

.git/packed-refs（--packed-refs；逐字节）
  # pack-refs with: peeled fully-peeled sorted
  <40 hex> refs/heads/<b>
  <40 hex> refs/tags/<lightweight>          （无 ^ 行）
  <40 hex> refs/tags/<annotated>            （tag 对象）
  ^<40 hex>                                  （递归 peel 后的目标；深度上限 16）
  排序：refname 无符号字节序（实现先 heads 后 tags，字节序上等价）；^ 行紧跟其 tag 行
  loose 覆盖 packed；--packed-refs 时仅 HEAD 分支保留 loose 同名 ref

.git/refs/（总是创建）
  git 仓库识别要求 <git-dir>/{HEAD,objects,refs}；tags-only detached + --packed-refs
  没有任何 loose ref，若不建 refs 目录，git 报 "fatal: not a git repository"

成功输出（P127 前缀不变，尾部追加）
  vcs_export_git=ok objects=N refs=R head=<oid40> index=<E> worktree=<W> packed_refs=<P>
  默认：index=1 worktree=0 packed_refs=0；E=1 恒；W=1 当 --worktree；P=1 当 --packed-refs

目标目录（--worktree 时）
  <dir>/.git/{objects/**, refs/**, packed-refs?, HEAD, config, index}
  <dir>/<path>                                  普通文件（100644/100755；POSIX 100755 chmod）
  不写：.git/logs/**、objects/pack/*、工作区 symlink/gitlink

写序（实现）
  translate → head_tree → collect_tree → sort_files → check_worktree(可选，写前)
  → 建 target → loose 对象 → 建 refs/ → refs（packed 或 loose）→ HEAD → config
  → worktree 物化（可选）→ index（最后）→ 输出

git 侧验收命令
  git -C <out> status --porcelain         # --worktree 后应为空
  git -C <out> ls-files --stage           # 与 vcs ls-files --stage 对拍
  git -C <out> fsck --strict              # exit 0
  git -C <out> show-ref / tag -l          # packed-refs 可读
  git -C <out> rev-parse 'refs/tags/<t>^{}'   # = packed-refs 的 ^ 行
```

## 附录 B：P128 错误文本速查（实现口径，细节不逐字冻结）

```text
用法/参数（前缀 vcs_error: export git:）
  usage: export-git <dir> [--ref <ref>] [--packed-refs] [--worktree]
  unknown option: <opt>
  not a repository (no .code directory from <cwd>)
  unknown ref: <ref>
  target directory is not empty: <path>
  target path is not a directory: <path>
  target directory is inside the .code repository: <path>
  can not read target directory: <path>
  can not create target directory: <path>
  no refs to export

index / refs 目录 / work tree / packed-refs
  can not create git directory: <git-dir>
  can not create git refs directory: <git-dir>
  can not write .git/index
  can not write: <path>                       （refs/HEAD/config/packed-refs 统一文本）
  can not materialize work tree file: <path>
  can not set the executable bit: <path>
  work tree export supports regular files only: <path> (<mode>)
  HEAD tree contains a .git path: <path>
  work tree path is reserved: <path>
  invalid work tree path: <path>

源对象/扁平化/翻译
  tree too deep: <sha256>
  exported HEAD is not a commit: <sha256>
  not a tree object: <sha256>
  tree entry name is not a safe path: <name>
  unsupported tree entry mode <mode> in <path>
  untranslated tree entry: <path>
  untranslated branch target: <ref>
  untranslated tag target: <ref>
  untranslated work tree blob: <path>
  tree path too long: <前 64 字节>...
  duplicate tree path: <path>
  tag chain too deep: <sha256>
  corrupt tree object <sha256>: <detail>
  corrupt tag object <sha256>: <detail>

P127 既有（不变）
  corrupt object: <oid>
  object not found: <oid>
  object dependency cycle at <oid>
  translated payloads too large (max 1 GiB)
  can not write git object: <sha1>
  no commit to export (refs/tags does not reach a commit)
```

> 判定以「`vcs_error:` 前缀 + exit 1 + 写前失败」为准；warn 行不改变退出码。

## 附录 C：index/worktree/packed-refs 对拍脚本骨架

```python
# -*- coding: utf-8 -*-
# 用法：python p128_cross_check.py <git> <code_cli> <exported-git-dir> [<tag>]
# 前置：已执行 vcs export-git <dir> --worktree --packed-refs 且 <dir> 内已有工作区
import subprocess, sys

GIT, CLI, OUT = sys.argv[1], sys.argv[2], sys.argv[3]
TAG = sys.argv[4] if len(sys.argv) > 4 else "v2"

def run(args, cwd=None):
    return subprocess.run(args, cwd=cwd, capture_output=True, text=True,
                          encoding="utf-8", errors="replace")

def git(*args):
    return run([GIT, "-C", OUT, *args])

# 1) fsck + status 干净 + refs 目录存在
r = git("fsck", "--strict")
assert r.returncode == 0 and "error:" not in r.stderr, r.stderr
r = git("status", "--porcelain")
assert r.returncode == 0 and r.stdout.strip() == "", r.stdout
import os
assert os.path.isdir(os.path.join(OUT, ".git", "refs"))
print("p128 status=clean fsck=ok refs_dir=ok")

# 2) index 条目逐条对拍（mode/oid/stage/path）
g = git("ls-files", "--stage").stdout.splitlines()
c = run([CLI, "vcs", "ls-files", "--stage"], cwd=OUT).stdout.splitlines()
c = [ln for ln in c if ln.startswith("vcs_ls_files_line ")]
def gkey(ln):
    mode, oid, stage, path = ln.split(None, 3)
    return (mode, oid, stage, path)
def ckey(ln):
    _, mode, oid, stage, path = ln.split(None, 4)
    return (mode, oid, stage, path)
assert sorted(gkey(x) for x in g) == sorted(ckey(x) for x in c), (g, c)
print("p128 index_entries=%d match" % len(g))

# 3) vcs read-tree 能读回同一个 index
r = run([CLI, "vcs", "read-tree", "--index", os.path.join(OUT, ".git", "index")])
assert r.returncode == 0 and "source=git" in r.stdout, r.stdout
print("p128 read_tree=" + r.stdout.strip())

# 4) packed-refs 的 ^ peel 行 = git 的 ^{}
text = open(os.path.join(OUT, ".git", "packed-refs"), encoding="utf-8").read().splitlines()
i = next(k for k, ln in enumerate(text) if ln.endswith("refs/tags/" + TAG))
if text[i + 1].startswith("^"):
    peeled = text[i + 1][1:]
    assert git("rev-parse", "refs/tags/%s^{}" % TAG).stdout.strip() == peeled
print("p128 packed_refs=ok")
```

## 附录 D：P128 交付口径（实现已落盘，commit 92d83ce1）

> 说明：P128 实现由 gitexport2-worker 落盘并由 Lead 合入 `92d83ce1`，本文档按**最终代码**校正；
> 本附录记录最终实现与设计/计划口径的差异，作为 §2 各段的注脚。后续若实现再变，以代码为准并同步本节。

- **最终实现（src/code/code_vcs_gitpack.cpp，commit 92d83ce1 行号）**：
  - `struct code_vcs_gitpack_export_file` [:237](../../src/code/code_vcs_gitpack.cpp)（path/mode/index_mode/sha1/sha256）；
  - `export_file_less` [:2667](../../src/code/code_vcs_gitpack.cpp)、`export_index_mode` [:2685](../../src/code/code_vcs_gitpack.cpp)；
  - `export_collect_tree` [:2698](../../src/code/code_vcs_gitpack.cpp)（递归 native tree，depth ≤ 128，`.`/`..` 拒绝）；
  - `export_sort_files` [:2774](../../src/code/code_vcs_gitpack.cpp)（字节序排序 + 重复/超长路径拒绝）；
  - `export_head_tree` [:2799](../../src/code/code_vcs_gitpack.cpp)（解析导出 HEAD commit 的 tree）；
  - `export_check_worktree` [:2831](../../src/code/code_vcs_gitpack.cpp)（仅 100644/100755；`.git`/`.code`/分隔符/不安全路径失败）；
  - `export_write_index` [:2872](../../src/code/code_vcs_gitpack.cpp)（复用 `save_binary_index`，40hex oid、stat 全零仅 mode、stage 0、8 字节 padding、尾部 SHA-1）；
  - `export_write_worktree` [:2906](../../src/code/code_vcs_gitpack.cpp)（复用 `Ccode_vcs_tree::write_worktree_file`；POSIX 100755 `chmod 0755`）；
  - `export_peel` [:2943](../../src/code/code_vcs_gitpack.cpp)（tag 链 peel 到首个非 tag，深度上限 `CODE_VCS_GITPACK_MAX_TAG_PEEL`=16）；
  - `export_write_packed_refs` [:2992](../../src/code/code_vcs_gitpack.cpp)（header + heads/tags 排序行 + annotated tag `^` 行）；
  - `cmd_export_git` [:3506](../../src/code/code_vcs_gitpack.cpp)；`.git/refs` 总是创建 [:3763-3769](../../src/code/code_vcs_gitpack.cpp)；成功 printf [:3852](../../src/code/code_vcs_gitpack.cpp)。
- **与早期设计稿相比的实际差异（均已按代码更正）**：
  1. **写序**：index 不是「refs 之前」，而是**最后写**（worktree 物化之后）；
  2. **`.git/refs` 目录总是显式创建**（tags-only + `--packed-refs` 零 loose ref 时是 git 仓库识别的必要条件）；
  3. **help 从 68 行变 71 行**（export-git 1 → 4 行说明）；smoke **+4 条断言**（590 → 594，不是 +3）；
  4. **POSIX 100755 会 chmod**；`--worktree` 拒绝 symlink/gitlink 的准确文本为
     `work tree export supports regular files only: <path> (<mode>)`；
  5. index 失败文本 `can not write .git/index`、refs 目录失败文本
     `can not create git refs directory: <git-dir>`，其它 refs/HEAD/config/packed-refs 写出失败统一
     `can not write: <path>`；
  6. index 写侧复用现有 `Ccode_vcs_index::build_binary_index`/`save_binary_index`（`code_vcs_index.*` 未改），
     `code_vcs_pack.*` 未改。
- **实现轮自测证据**：`%TEMP%\p128\test_p128.ps1` **135/135 PASS**；共享 smoke **594/594 PASS**；
  `git fsck --strict` 0 错误；`git status --porcelain` 空；`git ls-files` 与 `git ls-tree` 一致；
  `git show-ref`/`tag`/`log`/`cat-file` 正常；tags-only detached 可识别；export→`git gc`→import
  往返 sha256 一致；symlink 120000 在 `--worktree` 下 fail-closed、不加选项时 index 忠实写 0120000；
  非空目标/坏选项/未知 ref/无 refs 等失败路径全部 `vcs_error` + exit 1；temp 编译 `-Wall -Wextra`
  0 warning；POSIX 分支编译 0 error；共享 `code_cli.exe` 未被覆盖。
- 待 Lead 回填：官方 build/build_gen/action_diff 复跑、`git status` 前后 `.git/index` 是否被 git 回写、
  README 文档索引、最终 commit/tag（见 §4.5/§7）。
