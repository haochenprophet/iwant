# 125 P128：export-git 写 git index / 工作区 / packed-refs（导出仓库可直接 `git status`）

> **轮次**：P128 = P127（[124-p127-export-git.md](124-p127-export-git.md)）之后的续轮：
> P127 已经把 `.code` 的 **SHA-256** 历史反向翻译成 git **SHA-1** 对象并写出 loose refs/HEAD/config，
> 但目标 `.git/` 里**没有 index、没有工作区、没有 packed-refs**——真实 git 读得到历史，却把工作区显示成
> 全部 deleted/untracked。本轮补上导出仓库的「最后一公里」：**二进制 DIRC v2 index（总是写）**、
> **`--worktree` 工作区物化（opt-in）**、**`--packed-refs`（opt-in，含 annotated tag 的 `^` peel 行）**。
> **任务**：让 `vcs export-git <dir>` 产出的标准 git 仓库在 `--worktree` 下可以 **`git status` 直接干净**、
> `git ls-files --stage`/`git fsck` 与我们的 index 逐条对拍；`--packed-refs` 让 refs 收敛成单文件，
> 对齐 git 在 `git gc`/`git pack-refs --all` 之后的仓库形态。
> **写域**：本文只新增本文件；[capability.json](../../ai/code-package/validation/capability.json)
> 只在 `vcs-object-store` 的 note 末尾追加 `; P128 export index/worktree/packed-refs`（条目数 **35 不变**）。
> `src/code/code_vcs_gitpack.*`、`code_vcs_index.*`、`code_vcs.cpp`、[build.ps1](../../ai/code-package/validation/build.ps1)/
> [build_gen.ps1](../../ai/code-package/validation/build_gen.ps1)/[smoke.ps1](../../ai/code-package/validation/smoke.ps1)
> 由 P128 实现轮（gitexport2-worker）与 Lead 持有，本文只读校准；**不执行任何 git 写操作**。
> **证据**：本文档轮可复核实测为源码行数、smoke 条数（590）、build 源数（39）、help 行数（68）、
> capability（35/35/0/0）与 doc_links（写出本文后复跑，§4.4）；P128 的端到端证据
> （`git status`/`git ls-files`/`git fsck`、packed-refs 对拍、smoke 593）由 Lead 在实现落盘后回填，
> 全文以 `<!-- LEAD: ... -->` 标出（§4/§7/附录 D）。
> **输出契约**：P0–P127 冻结的全部 `vcs_*` stdout/stderr、退出码、对象 oid、VSPK/VSPI 容器字节与
> `help` 既有行**全部不变**；`export-git` 成功行保留 P127 前三个字段顺序，**尾部追加**
> `index=<0|1> worktree=<0|1> packed_refs=<0|1>`；`export-git` **新增 2 个 opt-in 选项**
> （`--worktree`、`--packed-refs`），`--ref` 语义不变；help 仍 **68 行**（只更新 export-git 那一行的文本）、
> 新增 3 条 smoke 断言（590 → **593**）、capability 35 条不变、build **39 源不变**（不新增 `.cpp`）。

---

## 0. 结论摘要

1. **index 总是写**：`vcs export-git <dir>` 在写出 loose 对象/refs 的同时，按导出的 HEAD commit tree 生成
   `<git-dir>/index`（二进制 **DIRC v2**、SHA-1 20 字节 oid、无扩展段、尾部 20 字节 SHA-1）。
   目标从「git 能读历史」升级为「git 有正规暂存区」：`git ls-files --stage`、`git write-tree`、
   `git status` 都有 index 可读（§2.3/§2.4）。
2. **写侧全部复用既有实现**：DIRC v2 序列化用 P112/P113 已有的
   [Ccode_vcs_index::build_binary_index](../../src/code/code_vcs_index.cpp)（[:966-1075](../../src/code/code_vcs_index.cpp)）
   与原子写 [`save_binary_index`](../../src/code/code_vcs_index.cpp)（[:1077-1098](../../src/code/code_vcs_index.cpp)），
   **`code_vcs_index.*` 本轮零改动**；工作区文件写出复用
   [Ccode_vcs_tree::write_worktree_file](../../src/code/code_vcs_tree.cpp)（[:591-635](../../src/code/code_vcs_tree.cpp)）
   的「同目录临时文件 + fsync + rename」；packed-refs 读侧复用 P126/P127 的格式定义
   （[code_vcs_gitpack.cpp:1610-1673](../../src/code/code_vcs_gitpack.cpp)）。
3. **DIRC v2 逐字段可核对**：12B header（`DIRC`+u32be version=2+u32be count）；
   每条固定头 **62B**（10×u32be stat **40B**，除第 7 个 u32（mode）外全零；+20B raw SHA-1 oid；
   +2B flags/path_len；v2 无 extended flags）；path 原始字节 + NUL；条目从**条目起点**补齐到 8 字节倍数；
   全文件尾部 20B SHA-1。固定头 62 = 40+20+2，SHA-256 仓为 74（§2.3、附录 A）。
4. **tree 递归与字节排序**：从导出 HEAD commit 的 tree 出发递归展开；目录（`40000`）不进入 index，
   普通文件/symlink/gitlink 变成扁平路径条目；mode 映射 `100644→0100644`、`100755→0100755`、
   `120000→0120000`、`160000→0160000`；最终按 **path 无符号字节序（memcmp）** 排序（与 `git ls-files` 序一致）。
5. **`--worktree` 工作区物化（opt-in）**：把导出 HEAD tree 的普通文件（100644/100755）按 blob 内容写到
   `<dir>/<path>`，使 `git status` 直接干净；遇到 `120000` symlink / `160000` gitlink **fail-closed**
   （写前报错，不落盘）；Windows 无执行位，100755 的 exec 语义是已知限制（§2.5、§5）。
6. **`--packed-refs`（opt-in）**：`refs/heads/*` + `refs/tags/*` 按 ref 名字节序写进
   `<git-dir>/packed-refs`（annotated tag 后跟 `^<peeled 40hex>` 行，合法轻量 tag 不写 peel 行）；
   **HEAD 分支额外保留一条 loose ref** 保证符号 HEAD 解析稳定（tags-only detached HEAD 不写 loose ref）。
7. **HEAD 指向策略不变**：`--ref` → `.code/HEAD` 符号分支 → `master` → 第一个分支；tags-only 历史把 HEAD
   detach 在第一个可 peel 到 commit 的 tag 上；HEAD 文本仍是 `ref: refs/heads/<b>\n` 或 `<40hex>\n`（§2.6）。
8. **输出字段扩展**：`vcs_export_git=ok objects=N refs=R head=<oid40> index=E worktree=W packed_refs=P`，
   `E/W/P ∈ {0,1}`（E 恒 1；W/P 由选项与实际写出决定）；P127 断言用到的前缀不变（§2.8）。
9. **先校验、后落盘**：对象翻译 → HEAD tree 展开（mode/路径/名称校验）→ index 序列化 → packed-refs
   文本（含 peel）→ 工作区文件表全部在内存完成；任何结构错误都在第一个 `.git` 字节之前失败（§2.7）。
10. **自校验通道**：导出的 `<git-dir>/index` 可被本仓库自己的
    `vcs read-tree --index <path>`（[code_vcs.cpp:947-1009](../../src/code/code_vcs.cpp)）与
    `vcs ls-files --stage`（[:1013-1059](../../src/code/code_vcs.cpp)）读回，形成「我们写 → 我们读」与
    「我们写 → git 读」双通道对拍（§3/§4.3）。
11. **限制（先写在前面）**：index stat **全零**（git 接受，但每次 status 全量重哈希，git 可能回写 index
    刷新 stat，需实测）；无 index 扩展段（TREE/REUC/UNTR…）；无 reflog；**无 delta / 无 pack 写出**（沿用
    P127：只写 loose zlib 对象，不写 `objects/pack/*`；P121 的 `.code` 单 pack 也无 delta）；SHA-1 无碰撞
    防护；worktree 不支持 symlink/gitlink/exec bit；`--packed-refs` 只覆盖 heads/tags。详见 §5。
12. **P129 建议**：`.code/packed-refs` 写侧补完（pack-refs 命令）、SHA-1 仓库全链路（原生 object-format=sha1）、
    完整 index 能力栈（v3/v4 + 真实 stat cache + split/sparse，即作者口径的「index 3.0」）、
    submodule/gitlink、delta/pack 写出（§6）。

---

## 1. 背景

### 1.1 P127 导出只写了对象和 refs，没有 index/工作区

P127 的 `cmd_export_git`（[code_vcs_gitpack.cpp:3105-3383](../../src/code/code_vcs_gitpack.cpp)）已实现：

| 已写 | 位置（P127 落盘实现） |
| --- | --- |
| zlib loose 对象 | `<git-dir>/objects/<sha1[0:2]>/<sha1[2:]>`（[write_object :2601-2648](../../src/code/code_vcs_gitpack.cpp)） |
| branch/tag 的 loose ref | `<git-dir>/refs/heads/**`、`refs/tags/**`（[:3336-3355](../../src/code/code_vcs_gitpack.cpp)） |
| HEAD | `ref: refs/heads/<b>\n` 或 detached `<40hex>\n`（[:3356-3372](../../src/code/code_vcs_gitpack.cpp)） |
| 最小 config | `[core] repositoryformatversion/filemode/bare`（[:3373-3378](../../src/code/code_vcs_gitpack.cpp)） |
| **不写** | `<git-dir>/index`、工作区文件、`<git-dir>/packed-refs`、`objects/pack/*`、`.git/logs/**` |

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
  （[04-minimal-impl.md:665](../../ai/kb/git-research/04-minimal-impl.md)）——本轮的实测口径见 §4.3/§5 #1。

另一边，`git gc`/`git pack-refs --all` 会把 `refs/heads/*`、`refs/tags/*` 折叠进单文件
`.git/packed-refs`（首行 `# pack-refs with: peeled fully-peeled sorted`，annotated tag 的 ref 行
后面紧跟 `^<peeled-oid>`；**loose 优先于 packed**）。P126 的读侧已经实现了这个格式
（[code_vcs_gitpack.cpp:1610-1673](../../src/code/code_vcs_gitpack.cpp) 跳过 `#`/`^` 行、loose 覆盖 packed，
[collect_refs :1702-1727](../../src/code/code_vcs_gitpack.cpp)），P127 的 `.code` 侧
packed-refs 读侧也沿用它（[124 §2.7.1](124-p127-export-git.md)）；**写侧**一直是缺口。

### 1.3 本轮需要的三块新能力与已有基础

| 能力 | 本轮做法 | 已有可复用基础 |
| --- | --- | --- |
| `.git/index`（DIRC v2） | 从导出 HEAD tree 生成扁平条目 → 复用 `build_binary_index`/`save_binary_index` | P112 读侧字段模型（[code_vcs_index.h:24-52](../../src/code/code_vcs_index.h)）；P113 冲突 index 写侧（[124 §2.3](123-p126-gitpack-import.md) 同源 writer，[:966-1098](../../src/code/code_vcs_index.cpp)） |
| 工作区物化 | 按 blob payload 写 `<dir>/<path>`，临时文件 + 原子 rename | `Ccode_vcs_tree::write_worktree_file`（[:591-635](../../src/code/code_vcs_tree.cpp)）、路径安全校验 `code_vcs_is_safe_worktree_path`（[:110-124](../../src/code/code_vcs_tree.cpp)） |
| `.git/packed-refs` | heads+tags 排序、annotated tag 递归 peel 写 `^` 行、HEAD 分支留 loose ref | 读侧格式与 `^` 语义（[:1610-1673](../../src/code/code_vcs_gitpack.cpp)）、tag peel（`Ccode_vcs_refs::peel_tag`，P127 已用 [:3302-3320](../../src/code/code_vcs_gitpack.cpp)）；`.code` packed-refs 行格式见 [29-git-internals-kb.md:241-256](../../ai/kb/29-git-internals-kb.md) |

P128 不新增源文件、不引入新依赖：index 写侧是既有的、对象翻译/压缩/写 loose 对象是 P127 既有的、
refs 原子写是 P119–P127 既有的（`code_vcs_write_file_locked`，[code_vcs_odb.cpp:429](../../src/code/code_vcs_odb.cpp)）。
本轮真正的新增是：**HEAD tree → 扁平 index/工作区表**、**packed-refs 文本与 peel**、**输出字段**。

### 1.4 本轮范围与非目标

| 类别 | 内容 |
| --- | --- |
| **读（源 `.code`）** | `.code/objects/**`（loose 优先、VSPK pack 回退）、`.code/refs/heads|tags`、`.code/HEAD`；对象翻译沿用 P127 |
| **写（目标 git）** | `<git-dir>/objects/**`（P127 不变）、`<git-dir>/index`（**总是**）、`refs/heads|tags/**` 或 `<git-dir>/packed-refs`（二选一由选项决定）、`<git-dir>/HEAD`、`<git-dir>/config`、可选工作区文件 |
| **不做** | index v3/v4、扩展段（TREE/REUC/UNTR/FSMN/EOIE/IEOT）、真实 stat cache、split/sparse index、reflog、submodule/gitlink 工作区、symlink 物化、delta/pack 写出、SHA-1 碰撞防护、增量/`--force`、并发 git 锁 |

---

## 2. 设计

### 2.1 文件布局与角色（P128 设计面；行数以最终落盘为准）

| 文件 | P127 末（本文档轮实测） | P128 角色 | 落盘行数（回填） |
| --- | --- | --- | --- |
| [code_vcs_gitpack.h](../../src/code/code_vcs_gitpack.h) | **120** | 契约注释更新（export 写 index/工作区/packed-refs），`cmd_export_git` 签名不变 | `<!-- LEAD: 落盘行数 -->` |
| [code_vcs_gitpack.cpp](../../src/code/code_vcs_gitpack.cpp) | **3,419** | 新增 HEAD tree 展开、index 构造、工作区物化、packed-refs/peel；选项解析与输出扩展 | `<!-- LEAD: 落盘行数 -->` |
| [code_vcs_index.h](../../src/code/code_vcs_index.h) | **82** | **零改动**（DIRC v2 写侧已存在） | 82（不变） |
| [code_vcs_index.cpp](../../src/code/code_vcs_index.cpp) | **1,115** | **零改动**（`build_binary_index`/`save_binary_index` 直接复用） | 1,115（不变） |
| [code_vcs_tree.cpp](../../src/code/code_vcs_tree.cpp) | **747** | **零改动**（复用 `write_worktree_file`/路径校验） | 747（不变） |
| [code_vcs.cpp](../../src/code/code_vcs.cpp) | **1,362** | 只更新 help 的 `export-git` 一行文本（68 行不变）+ 委托不变 | `<!-- LEAD: 落盘行数 -->` |
| [build.ps1](../../ai/code-package/validation/build.ps1) | **39 源** | **不变**（无新增 `.cpp`） | — |
| [smoke.ps1](../../ai/code-package/validation/smoke.ps1) | **590 条 Check** | +3 条 P128 断言 → **593** | `<!-- LEAD: 593 条 -->` |

`Ccode_vcs_gitpack` 仍是唯一实现 export 的 worker：翻译（P127）与新的 index/worktree/packed-refs 阶段
共享同一 `code_vcs_gitpack_export_context`；命令对象 `Ccode_vcs::cmd_export_git`
（[code_vcs.cpp:1344-1347](../../src/code/code_vcs.cpp)）仍只做一行转发。

### 2.2 命令面：`export-git <dir> [--ref <ref>] [--packed-refs] [--worktree]`

```text
usage: export-git <dir> [--ref <ref>] [--packed-refs] [--worktree]
```

| 参数 | 语义 | 默认 |
| --- | --- | --- |
| `<dir>` | 目标 git 工作树根（`.git` 写在其下）。**必须不存在或为空目录**；非目录/非空 → `vcs_error` + exit 1（P127 行为不变） | 必填 |
| `--ref <ref>` | 选择 `.git/HEAD` 指向的分支；接受 `refs/heads/<b>` 与短名 `<b>`。解析到 `heads` 集合内，否则 `unknown ref` | `.code/HEAD` 符号分支 → `master` → 第一个 head |
| `--packed-refs` | refs/heads、refs/tags 写入 `<git-dir>/packed-refs`（annotated tag 带 `^` peel 行）；不写 tags 的 loose ref；唯一 loose ref 是 HEAD 分支 | 关（写 loose 分支/标签） |
| `--worktree` | 把导出 HEAD commit tree 的普通文件物化到 `<dir>/<path>`（使 `git status` 干净） | 关（只写 `.git`，不写工作区） |
| `--dry-run` | **本轮不支持**（P127 设计稿有、落盘实现没有；P128 不引入，见 §5 #8） | — |

`--ref` 解析与 P127 完全一致（[code_vcs_gitpack.cpp:3238-3270](../../src/code/code_vcs_gitpack.cpp)）。
选项未知（`--bogus`）、缺 `<dir>`、`--ref` 缺值/重复 → usage/`unknown option` + exit 1，
沿用 P127 的 `vcs_error: export git: ...` 口径（旧 smoke 断言继续通过）。

### 2.3 `<git-dir>/index`：DIRC v2 逐字段（本轮核心字节布局）

**写入口**：`Ccode_vcs_index::save_binary_index(<git-dir>/index, entries)`
（[:1077-1098](../../src/code/code_vcs_index.cpp)）→ `build_binary_index`（[:966-1075](../../src/code/code_vcs_index.cpp)）
→ `code_vcs_write_file_locked`（同目录 `.lock` 独占创建 + write + fsync + rename，
[code_vcs_odb.cpp:429](../../src/code/code_vcs_odb.cpp)）。**本轮不改 index 实现**：
条目 oid 传入 40 位 hex 时，writer 自动按 **20 字节 SHA-1 oid + 20 字节 SHA-1 尾部**序列化
（[:1064-1072](../../src/code/code_vcs_index.cpp)）。

文件整体：

```text
 偏移   长度  字段
 0      4     "DIRC"（magic）
 4      4     u32 big-endian version = 2
 8      4     u32 big-endian entry count（= HEAD tree 展开后的普通文件/symlink/gitlink 条目数）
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
  但不在 index 里（与 `git clone`/`git checkout` 后的语义一致）。

单条 entry 长度计算（git 的 `cache_entry_size` 等价）：

```text
entry_bytes = round_up(62 + path_len + 1, 8)          # SHA-1 仓库
例：path "a.txt"（5B）  → 62 + 5 + 1 = 68 → 72B（补 4B）
    path "src/main.cpp"（12B）→ 62 + 12 + 1 = 75 → 80B（补 5B）
```

### 2.4 tree 递归与字节排序：从 HEAD commit 到扁平 index 条目

导出的 HEAD 由 §2.6 决定；其 commit 的 `tree` 是本次 index 的唯一根：

1. **定位根 tree**：P127 翻译阶段已把 HEAD commit 翻译成 git commit（40 hex `tree `/`parent `）。
   展开时可从「已翻译 commit payload 的 `tree <40hex>` 行」出发，按 40 hex 查翻译上下文里的
   对象条目；也可以从 `.code` 侧 HEAD commit payload 的 `tree <64hex>` 行出发，用
   `ctx.objects[sha256].sha1` 换 40 hex。两种等价，建议实现保留 `sha256`（用于取 blob payload）
   与 `sha1`（用于 index/对象名）双字段
   （实现计划的结构：`struct code_vcs_gitpack_export_file {path, mode, index_mode, sha1, sha256}`）。
2. **递归展开**：对每个 tree payload 用 P127 的
   `code_vcs_gitpack_parse_native_tree`（[code_vcs_gitpack.cpp:2140-2198](../../src/code/code_vcs_gitpack.cpp)）
   逐条解析 `<mode> <name>\0<32B sha256>`：
   - `40000`/`040000`（目录）→ 递归，子前缀 `rel = rel.empty() ? name : rel + "/" + name`；
   - `100644`/`100755`/`120000`/`160000`（叶子）→ 一条 index 条目；
   - 其它 mode → 写前失败（P127 `export_mode_type` 的同一份白名单，[:2126-2135](../../src/code/code_vcs_gitpack.cpp)）。
3. **mode 映射**（`.code` tree mode 文本 → git index mode → 工作区动作）：

   | `.code` tree mode | index mode（八进制） | `--worktree` 动作 |
   | --- | --- | --- |
   | `100644` | `0100644` | 写普通文件 |
   | `100755` | `0100755` | 写普通文件（Windows 无 exec 位，见 §5 #3） |
   | `120000` | `0120000` | **fail-closed 报错**（不写工作区） |
   | `160000` | `0160000` | **fail-closed 报错**（不写工作区；且翻译阶段通常已因 gitlink 目标对象缺失而失败） |
   | `40000`/`040000` | 不产生条目 | 递归目录 |

4. **条目校验**（全部在写前完成）：
   - path 非空、长度 ≤ 4096、`/` 分隔、无空段/`.`/`..`/NUL（索引写侧 `code_vcs_index_path_safe`
     [:69-87](../../src/code/code_vcs_index.cpp) 与工作区侧 `code_vcs_is_safe_worktree_path`
     [:110-124](../../src/code/code_vcs_tree.cpp) 双重校验）；
   - tree 名称非空、不含 `/`（P127 parse 已保证）；目录深度 ≤ `CODE_VCS_MAX_DEPTH`=128
     （[code_vcs_odb.h:12](../../src/code/code_vcs_odb.h)）；
   - 叶子对象必须是 blob（`120000` 的 blob 内容是链接目标；`160000` 是 commit——若 `.code` 里真有该 commit
     对象，index 仍忠实写 `0160000`，但工作区不物化）。
5. **全局排序**：把收集到的扁平表按 **path 无符号字节序** 排序（`std::sort` + 与
   `code_vcs_index_path_compare` 相同的比较语义），保证与 `git ls-files` 的顺序一致；
   writer 内部还会再按 `(path, stage)` 排序一次（幂等、无副作用）。
   注意：递归 DFS 的 tree 内顺序是 git 的 `base_name_compare`（目录以 `/` 参与比较），
   而 index 要求全路径 memcmp 序；两者对同一棵树的结果一致，但**显式全局排序是正确性兜底**；
6. **条目数上限/计数**：count 写 u32；每个文件条目消耗一个 index 槽位，目录不占槽位；
   index 大小超 256 MiB → 写前失败（writer 内部同样检查）。

### 2.5 `--worktree`：工作区物化（opt-in）

```text
<dir>/                         目标工作树根（target）
<dir>/.git/index               总是写出的 DIRC v2 index
<dir>/<path>                   --worktree 时写出的普通文件（100644/100755）
<dir>/<dir>/<path>             多级目录按需创建
```

流程：

1. 复用 §2.4 的扁平表；`--worktree` 打开时，表里出现 `120000`/`160000` **立即失败**
   （fail-closed，目标目录不落盘）；普通文件继续；
2. 每个条目的内容 = `.code` blob 的 payload（`ctx.objects[sha256].payload`；blob 翻译后逐字节不变，
   P127 §2.4）。写出调用 `Ccode_vcs_tree::write_worktree_file`
   （[:591-635](../../src/code/code_vcs_tree.cpp)）：先 `code_vcs_make_dirs` 建父目录 →
   同目录 `code_vcs_checkout_` 前缀临时文件 → 写+fsync → `fclose` → `code_vcs_rename_replace` 原子替换；
   失败清理临时文件；
3. 路径安全：不接受绝对路径、盘符、`..`、空段；`\\` 等 native 分隔符被 `code_vcs_is_safe_worktree_path`
   拒绝（防 tree 名称夹带 Windows 分隔符逃逸）；
4. `.git` 自身绝不写入工作区文件（实现计划在物化前拒绝首段为 `.git`/`.git/...` 的 tree 路径；
   该规则与 `code_vcs_is_repo_internal_path` 对 `.code` 的处理同构，[code_vcs_tree.cpp:101-105](../../src/code/code_vcs_tree.cpp)——
   若落盘实现未覆盖，由 Lead 在附录 D 校正并补断言）；
5. 文件权限：只写内容，不设置 POSIX 执行位（Windows 无 `chmod` 等价语义）；index 里 `100755` 仍是
   `0100755`，因此 POSIX 上 `git status` 可能看到 mode change、Windows 上行为需实测（§5 #3）；
6. 不删除目标里既有的文件（目标必须不存在或为空，见 §2.2），不写 `.git/` 内部，不写 `.gitattributes`
   驱动的 LF/CRLF 转换（按 blob 原字节写，见 §5 #10）。

### 2.6 `.git/packed-refs`（opt-in）与 HEAD 指向策略

#### 2.6.1 packed-refs 文件格式

`--packed-refs` 时，refs 的唯一真相文件是 `<git-dir>/packed-refs`：

```text
# pack-refs with: peeled fully-peeled sorted
<40 hex sha1> refs/heads/<branch>
<40 hex sha1> refs/heads/<branch2>
<40 hex sha1> refs/tags/<lightweight-tag>
<40 hex sha1> refs/tags/<annotated-tag>
^<40 hex sha1>                       # annotated tag 递归 peel 后的目标（紧跟上一行）
```

- **首行 header**：`# pack-refs with: peeled fully-peeled sorted`；本实现声明三个 trait：
  `peeled`/`fully-peeled`（所有 annotated tag 都带 `^` 行）、`sorted`（下面的 ref 行按 refname 字节序）；
  git 解析只要求首字符 `#`（读侧 [:1643-1645](../../src/code/code_vcs_gitpack.cpp) 直接跳过 `#` 行）。
- **排序**：`refs/heads/...` 与 `refs/tags/...` 合并后按**完整 refname 的无符号字节序**排序
  （`refs/heads/` < `refs/tags/`，各自内部按名字节序）；`^` 行紧跟在对应 tag 行之后，不参与排序。
- **对象名**：目标 git 侧一律 **40 hex SHA-1**（翻译后的对象名）。
- **`^` peel 行**：只对 **annotated tag**（ref 指向 tag 对象）写；内容为 tag 链**递归解引用到非 tag 对象**
  后的 40 hex（`tag→tag→commit` 要一路 peel 到底，设深度上限 + 环检测；失败/成环 → 写前 `vcs_error`）。
  轻量 tag（ref 直接指向 commit/tree/blob）**不写** peel 行。
- **文件写出**：整份文本一次性构造（校验/排序/peel 全在内存）→
  `code_vcs_write_file_locked(<git-dir>/packed-refs, text)`（`.lock` + rename 原子写）；
  失败 → `vcs_error: export git: can not write git packed-refs: <path>`。

#### 2.6.2 loose refs 与 packed-refs 的取舍

| 场景 | packed-refs 内容 | loose refs |
| --- | --- | --- |
| 默认（无 `--packed-refs`） | 不写 | 每个 head/tag 一个 loose 文件（P127 行为） |
| `--packed-refs` | 全部 heads + tags | **只保留 HEAD 指向的分支**（`refs/heads/<b>`，与 packed 同值），其余 head/tag 只存在于 packed-refs |
| `--packed-refs` 且 tags-only（detached HEAD） | 全部 tags | **不写任何 loose ref**，HEAD 为 detached 40 hex |

为什么 HEAD 分支保留 loose ref：HEAD 文本是符号引用 `ref: refs/heads/<b>\n`，现代 git 能解析
packed 中的目标，但保留同值 loose ref 可避免不同 git 版本/工具在「unborn/符号解析」上的边界差异
（loose 覆盖 packed 且值相同，语义不变）；这也与 `git pack-refs --all` 之后 `HEAD` 仍指向 packed 分支的
形态兼容。tags-only detached HEAD 没有分支可保留，故不写 loose。

#### 2.6.3 HEAD 指向策略（与 P127 一致，不改）

HEAD 候选分支（[code_vcs_gitpack.cpp:3238-3270](../../src/code/code_vcs_gitpack.cpp)）：

1. `--ref <ref>`：去掉 `refs/heads/` 前缀后在 `heads` 集合中查找，找不到 → 写前 `unknown ref: <ref>`；
2. 否则 `.code/HEAD` 是符号引用且目标分支在导出集合内 → 用它；
3. 否则 `heads` 里有 `master` → `master`；
4. 否则 `heads` 的第一个（`std::map` 字典序）；
5. `heads` 为空（tags-only）→ detach：按 tag 名顺序找第一个 peel 到 commit 的 tag，HEAD = 该 commit 的 40 hex
   （[code_vcs_gitpack.cpp:3302-3320](../../src/code/code_vcs_gitpack.cpp)）；一个都找不到 → 写前失败
   `no commit to export (refs/tags does not reach a commit)`。

写出的 HEAD 文本（[:3356-3372](../../src/code/code_vcs_gitpack.cpp)）：

```text
ref: refs/heads/<default-branch>\n      # 有分支时（含 --packed-refs 时仍写符号 HEAD）
<40 hex sha1>\n                          # tags-only detach 时
```

`--worktree` 物化的就是该 HEAD commit 的 tree（不是 `--ref` 之外的其它分支）。

### 2.7 写序、失败原子性与安全边界

设计写序（计划，落盘后以代码为准）：

1. **源定位/refs/HEAD 解析**（P127 已有，[:3179-3269](../../src/code/code_vcs_gitpack.cpp)）；
2. **全量对象翻译**（P127 已有，先于任何写：坏对象/依赖缺失/环/超限都在写前失败，
   [:3271-3321](../../src/code/code_vcs_gitpack.cpp)）；
3. **HEAD tree 展开 + index 条目/工作区文件表/packed-refs 文本构造**（本轮新增，全在内存）：
   mode 白名单、路径安全、`--worktree` 的 symlink/gitlink fail-closed、peel 环/深度、index 序列化预校验；
   **任何失败仍发生在第一个 `.git` 字节之前**；
4. **写 loose 对象**（P127 已有，内容寻址、已存在跳过，[:3329-3335](../../src/code/code_vcs_gitpack.cpp)）；
5. **写 refs**：默认模式写 loose heads/tags；`--packed-refs` 写 `packed-refs` + 可选 HEAD 分支 loose ref；
6. **写 index**：`save_binary_index(<git-dir>/index)`；目标必须为空，所以不存在覆盖用户 index 的问题；
7. **`--worktree` 写工作区文件**（临时文件 + rename）；
8. **写 HEAD / config**（P127 已有，[:3356-3378](../../src/code/code_vcs_gitpack.cpp)）；
9. **输出**成功行（§2.8）。

原子性边界（如实）：

- 翻译、展开、序列化、peel 全部在写前完成；坏 `.code`、坏 tree mode、symlink/gitlink（`--worktree`）、
  非法路径、packed-refs peel 失败都不会留下半截 index/worktree/packed-refs；
- 写阶段中途 I/O 失败（磁盘满/权限/杀毒占用）：可能留下部分 loose 对象（内容寻址，无害，重跑补齐）、
  部分工作区文件或半份 packed-refs（`.lock`+rename 保证 packed-refs 要么旧要么新，单文件原子）；
  refs/index/worktree 之间**没有跨文件事务**，重跑幂等收敛；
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

字段口径：

| 字段 | 含义 |
| --- | --- |
| `objects=N` | 本次实际写出的 git 对象文件数（P127 口径：已存在同对象名跳过则不计） |
| `refs=R` | 导出的 heads + tags 数量（P127 口径；与 loose/packed 形态无关） |
| `head=<oid40>` | `.git/HEAD` 解析到的 40 hex（符号 HEAD 时是其目标分支的 commit） |
| `index=E` | **恒 1**：index 总是写（即使 HEAD tree 是 0 文件，也写「header+count=0+trailer」的合法空 index） |
| `worktree=W` | 1 = `--worktree` 且全部文件物化成功；0 = 未请求 |
| `packed_refs=P` | 1 = `--packed-refs` 且 packed-refs 写出成功；0 = 未请求 |

兼容性：P127 落盘的 3 条 smoke 断言是 `export-git` 的参数/目标错误路径（[smoke.ps1:1714-1721](../../ai/code-package/validation/smoke.ps1)：缺参、目录非空、`--bogus`），不读取成功行字段；P128 尾部追加字段不会影响这些断言，成功导出的 E2E 证据由 Lead 按 §4.3 复核。3 条新增 P128 断言见 §4.2。

新增错误文本（**不逐字冻结**，判定以 `vcs_error:` 前缀 + exit 1 + 写前失败为准）：

```text
usage: export-git <dir> [--ref <ref>] [--packed-refs] [--worktree]
unknown option: <opt>
can not write git index: <path>
can not write git packed-refs: <path>
can not write worktree file: <path>
worktree needs plain files (unsupported tree entry mode <mode>: <path>)
can not peel tag: <ref> / tag peel cycle: <ref>
invalid tree path: <path> / worktree path too long: <path>
```

### 2.9 分派、help、常量与行数预算

- **分派不变**：`Ccode_vcs::run` 的 `export-git` 分支（[code_vcs.cpp:155](../../src/code/code_vcs.cpp)）
  与 `cmd_export_git` 委托（[:1344-1347](../../src/code/code_vcs.cpp)）不改；
- **help 行数不变（68）**，只更新 `export-git` 那一行（[code_vcs.cpp:235](../../src/code/code_vcs.cpp)）：

  ```text
  export-git <dir> [--ref <ref>] [--packed-refs] [--worktree]  write a standard git repository (sha1) from the .code objects
  ```

- **动作表/枚举不变**：`export-git` 不是 action；`vcs` 仍 `BIT20`、`CODE_ACTION_COUNT`=21、64 个壳类空壳不变；
- **build 39 源不变**：不新增 `.cpp`；index 写侧与 worktree helper 都是既有 TU；
- **复用常量**（P128 新增常量应为零或仅路径/后缀）：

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
| `CODE_VCS_MAX_PATH` / `CODE_VCS_MAX_DEPTH` | 4096 / 128 | [code_vcs_odb.h:11-12](../../src/code/code_vcs_odb.h) | 路径/递归深度 |
| 新增 `CODE_VCS_GITPACK_EXPORTED_INDEX` 等相对路径 | 设计面 | — | `index`/`packed-refs` 相对名 |

- **行数预算（回填）**：`gitpack.cpp` 预计 +250~400 行；`gitpack.h` 契约注释 +10~20 行；
  `code_vcs.cpp` 只改 1 行文本；`index.*`、`tree.*`、`build.ps1` 不动。`<!-- LEAD: 各文件最终行数 -->`

---

## 3. 使用示例

> **口径说明**：P128 的实现由 gitexport2-worker 落盘、Lead 集成；本节命令与输出是**设计口径的预期值**
> （计数随夹具对象数而定），端到端实测输出由 Lead 按 §4.3 复跑回填（`<!-- LEAD: ... -->`）。
> 夹具沿用 P127 文档的 native `.code` 仓库（[124 §3.0](124-p127-export-git.md)），另增加子目录文件以覆盖
> tree 递归与 index 排序。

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
#     stat cache；内容一致所以输出仍干净，是否回写 index 由 LEAD 实测（§4.3/§5 #1）
git -C E:\work\p128-a-wt ls-files
# 预期：a.txt / b.txt / sub/c.txt
git -C E:\work\p128-a-wt fsck --full
# 预期：exit 0（loose 对象 + index 均合法）
```

### 3.3 `--packed-refs`：refs 收敛成单文件

```powershell
code_cli.exe vcs export-git E:\work\p128-a-pr --packed-refs
# 预期：vcs_export_git=ok objects=7 refs=4 head=<40 hex> index=1 worktree=0 packed_refs=1
Get-Content E:\work\p128-a-pr\.git\packed-refs
# 预期（节选，按 refname 排序）：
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
git -C E:\work\p128-a-pr fsck --full
# 预期：exit 0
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

### 3.5 错误场景（预期）

```powershell
cd E:\work\p128-a
code_cli.exe vcs export-git out --bogus
# vcs_error: export git: unknown option: --bogus                 exit 1
code_cli.exe vcs export-git out --ref no-such
# vcs_error: export git: unknown ref: no-such                    exit 1（写前）
code_cli.exe vcs export-git notempty                             # 目录非空
# vcs_error: export git: target directory is not empty: ...       exit 1（P127 行为不变）

# 含 symlink/gitlink 的历史（例如从 git import 的仓库）加 --worktree：
code_cli.exe vcs export-git out-sym --worktree
# 预期（fail-closed，目标不落盘）：
# vcs_error: export git: worktree needs plain files (unsupported tree entry mode 120000: <path>)   exit 1
# 不加 --worktree 时 index 仍按 0120000 忠实写出，导出成功
```

---

## 4. 验证

### 4.1 官方门禁（Lead 回填）

| 门禁 | 期望 | 结果 |
| --- | --- | --- |
| [build.ps1](../../ai/code-package/validation/build.ps1) | **39 源不变**、0 error / 0 warning | `<!-- LEAD: build 0 error / 0 warning，39 源 -->` |
| [build_gen.ps1](../../ai/code-package/validation/build_gen.ps1) | `[build_gen] ok` | `<!-- LEAD: [build_gen] ok -->` |
| [smoke.ps1](../../ai/code-package/validation/smoke.ps1) | **pass=593 fail=0**（590 + 3 条 P128 断言） | `<!-- LEAD: pass=593 fail=0，P128 断言全绿 -->` |
| `vcs help` | **68 行**（行数不变，只更新 export-git 文本） | `<!-- LEAD: vcs help 68 行 -->` |
| action_diff | 动作表/枚举不变（vcs=BIT20、`CODE_ACTION_COUNT`=21） | `<!-- LEAD: action_diff ok，表不变 -->` |
| capability | 35/35/0/0（只追加 note） | `capability=ok total=35 supported=35 partial=0 planned=0`（本文档轮实测，见 §4.4） |
| doc_links | `doc_links=ok`（本文写出后复跑） | `doc_links=ok files=130 links=2200`（本文档轮写出后实测，见 §4.4） |
| git 2.45.2 对拍 | `git status` 干净、`git ls-files --stage` 与 index 一致、`git fsck` 通过、packed-refs 可读 | `<!-- LEAD: 见 §4.3 四组实测 -->` |
| POSIX 分支 | 只编译不运行（沿用既有边界） | `<!-- LEAD: POSIX compile -->` |

### 4.2 3 条新增 smoke 断言口径

P128 的 3 条断言应覆盖「index 存在且可读、`--worktree` 物化、`--packed-refs` + peel」三个面
（具体 Check 文本以 smoke.ps1 落盘为准）：

1. **index 生成**：native `.code` 仓库执行 `vcs export-git <tmp>\out`，退出 0 且输出匹配
   `vcs_export_git=ok objects=[0-9]+ refs=[0-9]+ head=[0-9a-f]{40} index=1 worktree=0 packed_refs=0`；
   `<tmp>\out\.git\index` 存在且以 `DIRC` + version 2 开头；`vcs read-tree --index <tmp>\out\.git\index`
   输出 `source=git` 且 `entries=` 大于 0。
2. **`--worktree` 物化**：`vcs export-git <tmp>\out-wt --worktree` 输出 `worktree=1`；
   `<tmp>\out-wt\<file>` 内容与 `.code` 中 blob 一致（`vcs cat-file -p` 对拍）；
   再跑 `vcs ls-files --stage`（cwd=`out-wt`）`files=` 与 index 条目数一致。
3. **`--packed-refs` + `^` peel**：`vcs export-git <tmp>\out-pr --packed-refs` 输出 `packed_refs=1`；
   `<tmp>\out-pr\.git\packed-refs` 含 `refs/heads/` 与 `refs/tags/` 行，annotated tag 行后一行以 `^` 开头；
   tags 的 loose ref 不存在、HEAD 分支的 loose ref 存在。

`<!-- LEAD: 以上为断言口径；实际 3 条 Check 文本与 pass=593 以 smoke.ps1 落盘/复跑为准 -->`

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
git -C E:\work\p128-a-x ls-files | Measure-Object -Line      # = index 条目数
```

**B. `git status` 干净性**

```powershell
git -C E:\work\p128-a-x status --porcelain        # 预期：无输出
git -C E:\work\p128-a-x status                    # 预期："nothing to commit, working tree clean"
git -C E:\work\p128-a-x diff-files                 # 预期：无输出（stat 全零会先按内容确认）
git -C E:\work\p128-a-x update-index --refresh
# 零 stat 的关键实测：refresh 是否改写 .git/index（stat cache 回填）、status 退出码与是否报
# "needs update"，结果由 Lead 回填：<!-- LEAD: git status 前后 .git/index 是否变化 / diff-files 输出 -->
```

**C. `git fsck` 与对象/refs**

```powershell
git -C E:\work\p128-a-x fsck --full               # 预期 exit 0，无 error/missing
git -C E:\work\p128-a-x rev-parse HEAD            # = 导出输出里的 head=<40 hex>
git -C E:\work\p128-a-x log --oneline             # 预期 first commit
git -C E:\work\p128-a-x show-ref                  # 默认模式列 loose refs
code_cli.exe vcs export-git E:\work\p128-a-p --packed-refs
git -C E:\work\p128-a-p show-ref                  # packed-refs 模式的 refs 集合应与默认模式相同
git -C E:\work\p128-a-p tag -l                    # v1 v2
git -C E:\work\p128-a-p fsck --full               # 预期 exit 0
```

**D. packed-refs 的 peel 行对拍**

```powershell
git -C E:\work\p128-a-p rev-parse 'refs/tags/v2^{}'      # annotated tag peel 后的 commit
# 期望：等于 .git/packed-refs 中 v2 下一行 "^<40 hex>" 的值
git -C E:\work\p128-a-p rev-parse refs/tags/v1            # 轻量 tag 直接是 commit；packed-refs 无 ^ 行
```

**E. 往返/回归（P127 已有，P128 不回归）**

- `git fsck --strict` 通过、`git gc` 可执行（loose 对象可打包）；
- P126 导入 → P127 export → P128 export 的 `git rev-list --objects --all` 对象集合仍与原件一致
  （P128 只加 index/worktree/packed-refs，不改对象/ref 翻译）；
- `git status` 在**无** `--worktree` 时仍显示删除/未跟踪（与 P127 行为一致，证明 index 是增量能力）。

修复记录/边界：`--worktree` 写入目标必须是空目录，因此不存在「覆盖用户工作区文件」的测试项；
若未来支持既有仓库增量导出（P129），需要补「保留用户未跟踪文件/只更新差异」的用例。

### 4.4 文档轮证据（P127 源码快照 + 可自查项，2026-12-01）

| 项 | 实测 | 来源 |
| --- | --- | --- |
| P127 源码快照（本文档轮实测） | `gitpack.h` **120 行** / `gitpack.cpp` **3,419**；`index.h` 82 / `index.cpp` 1,115；`tree.h` 101 / `tree.cpp` 747；`code_vcs.h` 291 / `code_vcs.cpp` 1,362 | 逐文件 `(Get-Content).Length` 实测（2026-12-01 09:4x） |
| index 写侧现状 | `build_binary_index` [:966-1075](../../src/code/code_vcs_index.cpp)、`save_binary_index` [:1077-1098](../../src/code/code_vcs_index.cpp)；stat 除 mode 外全零、无扩展、SHA-1 尾部 | 只读源码 |
| worktree helper 现状 | `write_worktree_file` [:591-635](../../src/code/code_vcs_tree.cpp)（临时文件+fsync+rename）；路径安全 [:110-124](../../src/code/code_vcs_tree.cpp) | 只读源码 |
| packed-refs 读侧现状 | [:1610-1673](../../src/code/code_vcs_gitpack.cpp)；`^` 行跳过、`#` 行跳过、loose 优先（[collect_refs :1702-1727](../../src/code/code_vcs_gitpack.cpp)） | 只读源码 |
| export 现状 | `cmd_export_git` [:3105-3383](../../src/code/code_vcs_gitpack.cpp)；输出 [:3379-3381](../../src/code/code_vcs_gitpack.cpp) | 只读源码 |
| build 源列表 | **39**（[build.ps1:14-54](../../ai/code-package/validation/build.ps1) 的 `$sources`） | 静态计数 |
| help 基线 | `cmd_help` printf **68 行**（[code_vcs.cpp:167-238](../../src/code/code_vcs.cpp)） | 静态计数 |
| smoke 基线 | **590** 条 `Check '...'`（P127 基线；+3 后应为 593） | 静态计数 |
| capability | `capability=ok total=35 supported=35 partial=0 planned=0`（本文档轮实测） | 本文写 capability 后复跑（§7） |
| doc_links | 写出本文前 `files=129 links=2091`；写出本文后 `files=130 links=2200`（实测） | 本文档轮实测 |
| 端到端 index/worktree/packed-refs | **待 P128 实现落盘后由 Lead 回填**（§4.1/§4.3） | — |

### 4.5 待 Lead 回填清单

1. `build.ps1` 0 error / 0 warning（39 源）与 `build_gen.ps1` 结果；
2. `smoke.ps1` **pass=593 fail=0** 及 3 条新增断言的文本/覆盖；
3. `vcs help` 落盘行数（应 **68**）与 export-git 行文本；
4. `action_diff` / POSIX 分支编译结果；
5. git 2.45.2：`git status` 干净性（含 stat 零是否回写 index）、`git ls-files --stage` 逐条对拍、
   `git fsck --full`、packed-refs `^` peel 对拍（§4.3 A–D）；
6. `capability_check.py` / `doc_links_check.py` 最终输出；
7. P128 实现文件最终行数与本文 §2.1/§7 数字一致性（若落盘后继续改，以最终代码为准）；
8. 选项/输出/错误文本与附录 D 的「计划口径」是否出现偏差；
9. commit message（一行英文 ≤72 字符）与 tag（`code-package-p128`，是否推送由 Lead 定）；
10. `doc/code-database/README.md` 的文档索引（01–124 → 01–125）由 Lead 收口（本文写域外）。

---

## 5. 限制（如实）

1. **index stat 全零**：ctime/mtime/dev/ino/uid/gid/size 全写 0，只写合法 mode。git 2.45 已实测接受这种
   最小 v2 index（`ls-files`/`write-tree`/`status`），但代价是 `git status` 每次对每个文件做内容哈希
   （`ce_compare_data`）而非 stat 快路径；git 是否会在 `status`/`add`/`commit` 过程中**回写 `.git/index`**
   刷新 stat cache 属当时遗留的开放问题（[04-minimal-impl.md:665](../../ai/kb/git-research/04-minimal-impl.md)），
   本轮只保证「内容一致 → `git status` 输出干净」，回写行为由 Lead 实测（§4.3 B）。
   不写真实 stat 也意味着 `git status` 的性能会随仓库文件数线性变差。
2. **index 只覆盖 HEAD tree**：只生成当前 HEAD commit 的条目；其它分支/标签的历史在对象库中可达但
   不在 index（git 语义本就只有一个 index）。**不写任何扩展段**（TREE/REUC/UNTR/FSMN/EOIE/IEOT）：
   git 会当作没有 cache-tree 重新计算；没有 skip-worktree/intent-to-add 等扩展语义。
3. **`--worktree` 只物化普通文件**：`120000` symlink 与 `160000` gitlink **fail-closed**（写前报错，
   目标不落盘）；不创建符号链接、不设置执行位。Windows 无 POSIX exec 位：index 写 `0100755` 的文件
   物化后仍是普通文件，POSIX 上 `git status` 可能报 mode change、Windows 上 `core.filemode=true` 的
   实际比较行为**需实测确认**；CRLF/`core.autocrlf`、`.gitattributes` 转换不处理（按 blob 原字节写）。
4. **`--packed-refs` 只覆盖 heads/tags**：与 P127 导出范围一致；其它 ref 命名空间（remotes/notes/replace）
   不导出。HEAD 分支仍保留一条 loose ref，因此不是 `git pack-refs --all` 那样的「零 loose ref」形态；
   `^` peel 行按 annotated tag 递归解引用生成，peel 环/超深会失败。
5. **无 reflog**：不写 `.git/logs/HEAD`、`.git/logs/refs/**`；导出后 `git reflog` 为空（`git log` 正常），
   需要 reflog 的工具/流程需自行 `git update-ref` 或后续操作生成。
6. **无 delta / 单 pack 无 delta**：沿用 P127——只写 loose zlib 对象，不写 `objects/pack/*.pack|*.idx`、
   不写多 pack、multi-pack-index、bitmap、commit-graph、alternates；目标仓库是海量小文件，体积/文件数
   大于 `git gc` 产物；导出后建议用户自行 `git gc`/`git repack`（git 侧操作，不在本轮）。
7. **SHA-1 只作兼容标识，不是安全边界**：同 P127 §5 #5；不实现 git 的 sha1dc 碰撞检测，
   `import.map` 反向对照只能发现不一致，不能抵御恶意构造的 SHA-1 碰撞。
8. **无 `--dry-run` / 无 `--force` / 无增量**：每次全量翻译并写对象（已存在同对象名跳过），
   目标必须不存在或为空；不能向既有 git 仓库增量更新同一分支；不合并既有 `.git/HEAD`/`config`。
9. **无并发/git 锁**：不按 git 的 lock 协议与运行中的 git 进程互斥；`.git/index.lock` 只是
   `save_binary_index` 自己的 `.lock` 临时文件。导出期间外部工具写同一目标可能互相覆盖。
10. **路径/编码边界**：tree 名称按 raw 字节写入 index/工作区；Windows 文件名编码为 ACP/UTF-16 转换，
    非 ACP 字符、长路径（未用 `\\?\`）、UNC 可能失败（沿用既有边界，[AGENTS §8](../../AGENTS.md)）；
    git 要求路径 UTF-8 NFC，本实现不做 Unicode 归一化。
11. **submodule / gitlink 不支持**：`160000` 的 gitlink 目标对象通常不在 `.code` 对象库，翻译阶段即失败；
    `--worktree` 明确拒绝；`.gitmodules`、嵌套仓库均不处理（P129 §6 #4）。
12. **失败原子性边界**：翻译/展开/序列化/peel 在写前完成；写阶段中途 I/O 失败会留下部分 loose 对象
    （内容寻址、可重跑补齐）、部分工作区文件或半份 refs/index；`.lock`+rename 保证单文件原子，
    但文件之间无事务/回滚。
13. **错误文本不冻结**：`vcs_error: export git: ...` 的新增文本（§2.8）不属于 P106–P127 冻结行；
    判定以「`vcs_error:` 前缀 + exit 1 + 写前失败」为准。
14. **文档索引未同步**：`doc/code-database/README.md` 的「文档 01–N」由 Lead 收口时统一回填（本文写域外）；
    本文只保证自身相对链接有效（§4.1）。

---

## 6. P129 建议

1. **`.code/packed-refs` 写侧补完**：新增 `vcs pack-refs [--all]`（或 `gc`/`repack` 末尾）把 loose refs
   排序合并进 `.code/packed-refs`：原子整份重写、annotated tag 保留 `^` peel 行、loose 删除、
   崩溃后 loose/packed 至少一侧可读；与 `update_ref_atomic` 的 lock/rename 语义对齐。
   同时把 `--packed-refs` 的 **trait 行/peel 行**与 `git pack-refs --all` 产物做逐字节对拍（含无 peel 的轻量 tag 场景）。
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
8. **工作区物化语义**：symlink（有权限平台）、exec bit、CRLF/autocrlf 与 `.gitattributes`、
   文件时间戳/排序；把「`--worktree` 后 `git status` 干净」固定成回归断言。
9. **测试固化**：把「index 条目/排序/尾部哈希与 git 对拍、`git ls-files --stage`、`git status` 干净、
   packed-refs 排序与 `^` peel、工作区内容」写进
   [vcs_oracle.ps1](../../ai/code-package/validation/vcs_oracle.ps1)（无 git 时 skipped）或
   `CODE_VCS_GITPACK_TEST` guarded main。

---

## 7. 版本

| 项 | 值 |
| --- | --- |
| 轮次 | **P128**（export-git 写 git index/工作区/packed-refs：DIRC v2 index 总是写；`--worktree` 物化普通文件；`--packed-refs` 含 `^` peel 行；输出追加 index/worktree/packed_refs 字段；无 index 扩展/真实 stat/reflog/delta pack/submodule） |
| 新增（实现，写域外） | [code_vcs_gitpack.h](../../src/code/code_vcs_gitpack.h)/[.cpp](../../src/code/code_vcs_gitpack.cpp)：HEAD tree 展开（`code_vcs_gitpack_export_collect_tree` 等）、index 构造（`..._build_index`）、工作区物化（`..._materialize_worktree`）、packed-refs 与 peel（`..._write_packed_refs`/`..._peel`）、选项解析与输出扩展；[code_vcs.cpp](../../src/code/code_vcs.cpp) 只更新 help 一行；[smoke.ps1](../../ai/code-package/validation/smoke.ps1) +3 断言 `<!-- LEAD: 各文件行数落盘回填 -->` |
| 修改（本文写域） | [capability.json](../../ai/code-package/validation/capability.json)：`vcs-object-store` note 追加 `; P128 export index/worktree/packed-refs`（条目 **35 不变**） |
| 新增（文档，写域） | `doc/code-database/125-p128-git-index-export.md`（本文） |
| capability_check | `capability=ok total=35 supported=35 partial=0 planned=0`（本文档轮实测，2026-12-01；Lead 集成后复查） |
| doc_links_check | `doc_links=ok files=130 links=2200`（本文写出后实测，2026-12-01） |
| build（官方） | `<!-- LEAD: build/build_gen 0 error 0 warning，39 源 -->` |
| smoke | `<!-- LEAD: pass=593（590+3）fail=0 -->` |
| help | `<!-- LEAD: vcs help 68 行（行数不变，export-git 文本更新） -->` |
| action_diff | `<!-- LEAD: 动作表/枚举不变（vcs=BIT20，CODE_ACTION_COUNT=21） -->` |
| git 证据 | `<!-- LEAD: status 干净 / ls-files --stage 逐条一致 / fsck exit 0 / packed-refs ^ 对拍 -->` |
| 规模基线（P127，文档轮实测） | `gitpack.cpp` **3,419**、`gitpack.h` 120、`index.cpp` 1,115、`index.h` 82、`tree.cpp` 747、`code_vcs.cpp` 1,362；help 68；smoke 590；build 39 源 |
| 规模（P128 落盘后） | `<!-- LEAD: gitpack/index/tree/code_vcs 行数；build 39 源不变 -->` |
| 文档轮端到端实测 | 本文只读 P127 源码快照并实测 capability/doc_links/smoke 计数；P128 导出/对拍由 Lead 回填（§4.3） |
| 实测时间/环境 | 2026-12-01（Asia/Shanghai）；Windows；git 2.45.2.windows.1（对拍由 Lead 回填）；Zig clang（build 工具链） |
| commit | `<!-- LEAD: 一行英文 ≤72 字符 -->` |
| tag | `code-package-p128`（Lead 决定是否推送） |

---

## 附录 A：DIRC v2 index / packed-refs / 输出契约速查

```text
.git/index（本轮总是写；SHA-1 仓库）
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

.git/packed-refs（--packed-refs）
  # pack-refs with: peeled fully-peeled sorted
  <40 hex> refs/heads/<b>
  <40 hex> refs/tags/<lightweight>          （无 ^ 行）
  <40 hex> refs/tags/<annotated>            （tag 对象）
  ^<40 hex>                                  （递归 peel 后的目标）
  排序：refname 无符号字节序；^ 行紧跟其 tag 行
  loose 覆盖 packed；--packed-refs 时仅 HEAD 分支保留 loose 同名 ref

成功输出（P127 前缀不变，尾部追加）
  vcs_export_git=ok objects=N refs=R head=<oid40> index=<E> worktree=<W> packed_refs=<P>
  默认：index=1 worktree=0 packed_refs=0
  E=1 恒；W=1 当 --worktree；P=1 当 --packed-refs

目标目录（--worktree 时）
  <dir>/.git/{objects/**, refs/**|packed-refs, HEAD, config, index}
  <dir>/<path>                                  普通文件（100644/100755）
  不写：.git/logs/**、objects/pack/*、工作区 symlink/gitlink

git 侧验收命令
  git -C <out> status --porcelain         # --worktree 后应为空
  git -C <out> ls-files --stage           # 与 vcs ls-files --stage 对拍
  git -C <out> fsck --full                # exit 0
  git -C <out> show-ref / tag -l          # packed-refs 可读
  git -C <out> rev-parse 'refs/tags/<t>^{}'   # = packed-refs 的 ^ 行
```

## 附录 B：P128 错误文本速查（设计口径，细节不逐字冻结）

```text
用法/参数（前缀 vcs_error: export git:）
  usage: export-git <dir> [--ref <ref>] [--packed-refs] [--worktree]
  unknown option: <opt>
  not a repository (no .code directory from <cwd>)
  unknown ref: <ref>
  target directory is not empty: <path>
  target path is not a directory: <path>
  can not create target directory: <path>

index / worktree / packed-refs
  can not write git index: <path>
  can not write git packed-refs: <path>
  can not write worktree file: <path>
  worktree needs plain files (unsupported tree entry mode <mode>: <path>)
  worktree path too long: <path>
  can not peel tag: <ref>
  tag peel cycle: <ref>

源对象/翻译（P127 既有）
  corrupt object: <oid>
  object not found: <oid>
  object dependency cycle at <oid>
  unsupported tree entry mode <mode> in <oid>
  translated payloads too large (max 1 GiB)
  can not write git object: <sha1>
  can not write git ref: <ref>
  can not write: <path>
```

> 判定以「`vcs_error:` 前缀 + exit 1 + 写前失败」为准；warn 行不改变退出码。

## 附录 C：index/worktree/packed-refs 对拍脚本骨架

```python
# -*- coding: utf-8 -*-
# 用法：python p128_cross_check.py <git> <code_cli> <exported-git-dir> [<tag>]
# 前置：已执行 vcs export-git <dir> --worktree --packed-refs
import subprocess, sys

GIT, CLI, OUT = sys.argv[1], sys.argv[2], sys.argv[3]
TAG = sys.argv[4] if len(sys.argv) > 4 else "v2"

def run(args, cwd=None):
    return subprocess.run(args, cwd=cwd, capture_output=True, text=True,
                          encoding="utf-8", errors="replace")

def git(*args):
    return run([GIT, "-C", OUT, *args])

# 1) fsck + status 干净
r = git("fsck", "--full")
assert r.returncode == 0 and "error:" not in r.stderr, r.stderr
r = git("status", "--porcelain")
assert r.returncode == 0 and r.stdout.strip() == "", r.stdout
print("p128 status=clean fsck=ok")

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
r = run([CLI, "vcs", "read-tree", "--index", OUT + r"\.git\index"])
assert r.returncode == 0 and "source=git" in r.stdout, r.stdout
print("p128 read_tree=" + r.stdout.strip())

# 4) packed-refs 的 ^ peel 行 = git 的 ^{}
text = open(OUT + r"\.git\packed-refs", encoding="utf-8").read().splitlines()
i = next(k for k, ln in enumerate(text) if ln.endswith("refs/tags/" + TAG))
if text[i + 1].startswith("^"):
    peeled = text[i + 1][1:]
    assert git("rev-parse", "refs/tags/%s^{}" % TAG).stdout.strip() == peeled
print("p128 packed_refs=ok")
```

## 附录 D：P128 交付口径校正（Lead 集成实测）

> 说明：P128 实现由 gitexport2-worker 落盘，本文档轮开始时**尚未落盘**；本附录记录「计划口径」
> 与最终实现的差异。**落盘后以本节为准**，由 Lead 填实测/差异，本文 §2 相应段落随之校正。

- 计划口径（gitexport2-worker，2026-12-01）：
  - 选项：`vcs export-git <dir> [--ref <ref>] [--packed-refs] [--worktree]`，两新选项均 opt-in，默认关；
  - index **总是写**（E 恒 1），DIRC v2、20B SHA-1 oid、stat 除 mode 外全零、无扩展、尾部 20B SHA-1；
  - `--worktree`：只物化 100644/100755，120000/160000 fail-closed（目标不落盘）；
  - `--packed-refs`：heads+tags 排序写 packed-refs、annotated tag 写 `^` peel 行、唯一 loose ref 是
    HEAD 分支（tags-only detached 不写 loose）；
  - 输出：`vcs_export_git=ok objects=N refs=R head=<oid40> index=<E> worktree=<W> packed_refs=<P>`；
  - HEAD 策略、目标目录校验、`--ref` 语义与 P127 相同；不新增源文件（build 39 源）、help 68 行；
  - 复用 `Ccode_vcs_index::build_binary_index/save_binary_index` 与
    `Ccode_vcs_tree::write_worktree_file`，`code_vcs_index.*`/`code_vcs_tree.*` 不改。
- 落盘后需核对/回填：`<!-- LEAD: 选项/默认值、输出字段实际文本、写序、错误文本、新增函数与该行号、smoke 3 条断言的准确文本、git status/fsck/ls-files 实测结论 -->`
- 若实现与计划出现偏差（例如 `--worktree` 对 120000 改为跳过而非报错、packed-refs 写 loose refs 的范围变化、
  写序调整、输出字段顺序/命名不同），以实际代码 + 本节为准，并同步修正 §2.2/§2.5/§2.6/§2.8 与 §4.2。
