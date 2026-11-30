# 106 P109：分支 `branch`、标签 `tag` 与检出 `checkout`

> **轮次**：P109 = R4（git 52 命令排程里的「branch/tag/checkout」，即引用层 P1 的第一批
> 工作区切换命令，见 [104-p107-code-folder-audit.md](104-p107-code-folder-audit.md) §4.5 的
> `P109 = R4` 行、[103-p106-git-vcs-map.md](103-p106-git-vcs-map.md) §9.5 的 R4 验收）。
> **任务**：P108 已把「提交 + 三区查看」打通（`status --porcelain` / `diff` / `rev-list`，
> 见 [105-p108-status-diff-revlist.md](105-p108-status-diff-revlist.md)）；P109 补 refs 的
> **可写语义面**：分支（列/建）、标签（轻量/annotated + 剥离显示）、检出（附着分支/detached）。
> **写域**：本文只新增；`ai/code-package/validation/capability.json` 只在 `vcs-object-store`
> 的 note 末尾追加 `; P109 branch/tag/checkout`（条目数 35 不变）。
> `src/code/code_vcs.*`、`smoke.ps1` 由 P109 实现轮 / Lead 改，本文不越界。
> **证据**：设计契约来自 Lead（2026-12-01 01:0x）；P109 实现代码已并发落地，
> 本文按 **P109 实现快照** 核对：`code_vcs.cpp` 3,673 行、`code_vcs.h` 185 行
> （[code_vcs.h:35-47](../../src/code/code_vcs.h) 的 Round 4 注释）；实现轮还会继续改，
> **行号以函数名为准**；实测数字用 `<!-- LEAD: ... -->` 占位。
> **输出行契约**：§2/§3 的 `vcs_branch*` / `vcs_tag*` / `vcs_checkout*` 行与实现一致；
> 实现轮/Lead 集成若再改 token，须同步本文与 `smoke.ps1` 断言。

---

## 0. 结论摘要

1. **`branch`（列/建，不删）**：读 `.code/refs/heads/` 递归列分支，逐行
   `vcs_branch_line <name> <oid>`（当前分支行尾追加 **` *`**），汇总
   `vcs_branch=ok branches=<N>`；`branch <name> [<rev>]` 建分支（默认起点 HEAD，可给起点），
   **原子 ref 写**：`.lock` 独占创建 → 写入 + fsync → rename（`create_ref_locked`
   → `code_vcs_write_file_locked`）；**不写 reflog**（只有 commit 走 `update_ref_atomic`）。
2. **`tag`（轻量/annotated）**：轻量 tag 只写 `refs/tags/<name>` 一行 64 hex（无对象）；
   **带 `-m` 即 annotated**（P109 没有 `-a` 选项）：写 **git 原生 tag 对象**
   （`object/type/tag/tagger/空行/message`，envelope 为 `"tag <size>\0<payload>"`、SHA-256 oid），
   再把 ref 指向 tag 对象。**剥离显示**：`tag` 列表对每个 tag 调 `peel_tag`，
   只打印剥离后的 commit oid（annotated 与 lightweight 行格式相同）；
   `cat-file -t` 返回 `tag`、`cat-file -p` 打原文，不剥。
3. **`checkout`（附着/detached）**：`checkout <branch>` 写符号 HEAD
   （`ref: refs/heads/<name>`）；`checkout <64hex>` 写 detached HEAD（直接 oid）。
   顺序：**目标 tree → 工作区文件（临时文件+rename）→ 删旧文件 → `.code/index` → 最后 HEAD**
   （`write_head_atomic`，lock+rename），保证崩溃时 HEAD 仍指旧提交、可用 status 看到不一致后重跑。
   **未提交修改拒绝策略（保守）**：staged/unstaged 任一差异，或未跟踪文件与目标树路径冲突 →
   `vcs_error: local changes would be overwritten`、exit 1，**不写任何文件**。
4. **门禁**：smoke 新增 6 条断言，`517 + 6 = 523`；`build` / `build_gen` 0 error / 0 warning；
   capability 仍 35 条（35/0/0）；`action_diff` 仍 20/20/20（P109 不动动作表）。
   `<!-- LEAD: 实测 smoke / build / oracle 数字回填 §4 -->`
5. **不做**（P110+）：merge（三路合并/冲突）、stash、reset/restore/show、rm/mv/clean、远程、
   短 hash/`^`/`~`、tag/分支删除与签名、checkout 路径级检出/`-b`/`-f`、引擎拆分、index v2。

---

## 1. 背景

### 1.1 P108 已完成：能提交、能看，但不能「换线」

P106–P108 在 [src/code/code_vcs.cpp](../../src/code/code_vcs.cpp) 上落了 git 风格对象库与
最小版本链，`vcs` 子命令由 `Ccode_vcs::run`（[:973](../../src/code/code_vcs.cpp)）路由：

| 层 | 能力 | 子命令 | P109 实现快照证据（函数/行） |
| --- | --- | --- | --- |
| 对象库 | init/hash-object/cat-file | `init`/`hash-object`/`cat-file` | `cmd_init`（[:1073](../../src/code/code_vcs.cpp)）、`cmd_hash_object`、`cmd_cat_file` |
| 引用（只读） | rev-parse / HEAD | `rev-parse` | `resolve_rev`、`read_head` |
| 引用（写） | 提交时原子更新分支 ref + reflog | `commit` | `update_ref_atomic`（[:1672](../../src/code/code_vcs.cpp)）、`append_reflog` |
| 提交链 | add/write-tree/commit/log | `add`/`write-tree`/`commit`/`log` | `cmd_add`、`write_index_tree`、`cmd_commit`、`cmd_log` |
| 三区查看 | status/diff/rev-list | `status`/`diff`/`rev-list` | `status_porcelain`、`cmd_diff`、`cmd_rev_list` |

P108 结束时 code-cli smoke **517/517**（vcs 断言 19 条，从
[smoke.ps1:1258](../../ai/code-package/validation/smoke.ps1) 的 `help vcs usage` 到
[:1331](../../ai/code-package/validation/smoke.ps1) 的 `vcs rev-list max-count`）。

### 1.2 P109 要补的三块（缺口来自 104 §4.5 与 103 §9.5）

1. **没有分支**：refs 只有提交时被写入的「当前分支」——`cmd_commit` 用
   `read_head` 得到 `ref_name` 后调 `update_ref_atomic`，没有任何命令能列出 `refs/heads/*`
   或新建分支；104 §4.2/§4.3 把 `branch`、`for-each-ref`、`symbolic-ref` 都排在 R4。
2. **没有标签**：对象层只有 blob/tree/commit，`cat-file -t` 不可能返回 `tag`；
   `refs/tags/` 在 `cmd_init` 中不创建（[:1095-1096](../../src/code/code_vcs.cpp) 只建
   `refs/heads`），103 §9.3 的 tag 对象格式从未落地。
3. **不能检出**：`read_head` 已能区分符号 HEAD / detached，`update_ref_atomic` 也能写 HEAD 的
   oid，但没有 tree→工作区→index 的写回路径；P109 前头文件注释写着
   「Not implemented: packfiles, **checkout**/merge, ...」，P109 后已更新为
   [code_vcs.h:35-47](../../src/code/code_vcs.h)：Round 4 覆盖 branch/tag/checkout，
   Not implemented 列表只剩 packfiles、merge、index v2/stat cache、branch rename/delete、
   tag delete、remote refs 等。

### 1.3 范围与非目标

| 做（P109） | 不做（P110+，见 §6） |
| --- | --- |
| `branch`（列/建）与分支 ref 的原子写 | 删/改名分支、上游跟踪、`-a`/`-r`、`--contains` |
| `tag` 轻量 + annotated 对象 + 列表剥离显示 | tag 签名（GPG/X.509）、删除/改写、`-l` 通配、版本序排序 |
| `checkout <branch>` 附着 / `checkout <oid>` detached | 路径级 `checkout -- <path>`、`-b`/`-B`/`-f`/`--orphan`/`-` |
| tree→worktree→index→HEAD 的固定写序与未提交修改拒绝 | 三路合并/冲突标记（P110 merge）、stash（P113） |
| 只改 `src/code/code_vcs.h/.cpp`；不动动作表（20 行/`CODE_ACTION_COUNT`=21） | reset/restore/show/rm/mv/clean、远程、引擎拆分、index v2 |
| `smoke.ps1` 追加 6 条断言；capability note 追加一处 | 改 README/AGENTS/105 等写域外文档（Lead 集成时统一） |

---

## 2. 设计

### 2.1 refs/HEAD 现状与 P109 新增的 ref 能力

**落盘布局**（P106 起，P109 增加 `refs/tags`，见 [code_vcs.h:16-23](../../src/code/code_vcs.h)）：

| 位置 | 内容 | 读写入口 |
| --- | --- | --- |
| `.code/HEAD` | 符号：`ref: refs/heads/master\n`；detached：一行 64 hex | 读 `read_head`；写 `write_head_atomic`（[:1785](../../src/code/code_vcs.cpp)） |
| `.code/refs/heads/<name>` | 一行 64 hex（分支指向的 commit） | 读 `list_refs`/`ref_exists`/`resolve_rev`；建 `create_ref_locked`（[:1759](../../src/code/code_vcs.cpp)） |
| `.code/refs/tags/<name>` | 一行 64 hex（轻量 = commit；annotated = tag 对象） | 同上（**P109 新增**） |
| `.code/logs/HEAD` | reflog：`<old> <new> <ident>[\t<subject>]` | `append_reflog`（仅 commit 调用） |
| `.code/logs/refs/heads/<name>` | 分支 reflog（同格式） | `append_reflog`（仅 commit 调用） |

**P109 新增的 ref helper**（都在 [code_vcs.cpp](../../src/code/code_vcs.cpp)）：

| helper | 行（P109 快照） | 语义 |
| --- | --- | --- |
| `ref_exists(ref_name)` | [:1751](../../src/code/code_vcs.cpp) | ref 文件存在性（先校验 ref 名，不跟随 `.lock`） |
| `create_ref_locked(ref_name, sha)` | [:1759](../../src/code/code_vcs.cpp) | **建 ref 专用**：校验 sha/ref 名 → `code_vcs_write_file_locked`（`.lock` 独占 + rename），**不写 reflog** |
| `write_head_atomic(text)` | [:1785](../../src/code/code_vcs.cpp) | HEAD 文本原子替换（符号 `ref: ...` 与 detached oid 都走这里） |
| `resolve_commit(rev, oid)` | [:1791](../../src/code/code_vcs.cpp) | 解析「必须是 commit」的修订：空 rev=HEAD；未出生 HEAD → `no commits yet`；非 commit → `not a commit` |
| `list_refs(prefix, refs)` / `walk_refs(...)` | [:1833](../../src/code/code_vcs.cpp) / [:1842](../../src/code/code_vcs.cpp) | 递归列 refs/heads、refs/tags；跳 `.lock`；非法名字/值/读失败 → `vcs_warn ... skipped`（只有根目录打不开才报错） |
| `peel_tag(oid, peeled)` | [:1899](../../src/code/code_vcs.cpp) | 沿 `tag` 对象的 `object <hex>` 头追到非 tag 对象；深度上限 **32** |

**已有原子写能力**（复用）：
`update_ref_atomic` 用 `fopen(path + ".lock", "wbx")` 独占创建 → 写入 + `code_vcs_sync_stream`
→ `code_vcs_rename_replace`（Windows `MoveFileExA` / POSIX `rename`，
[:443](../../src/code/code_vcs.cpp)），失败路径删除 lock；
`code_vcs_write_file_locked`（[:455](../../src/code/code_vcs.cpp)）与 `create_ref_locked`、
`write_head_atomic`、`save_index` 共用这条路径；工作区单文件用
`code_vcs_open_temp`（[:490](../../src/code/code_vcs.cpp)）+ rename。

**P109 不改变 commit 的原子写语义**：只新增「建 ref」与「写 HEAD」两条路径；
`update_ref_atomic` 的 `old_sha` 仍只用于 reflog，**没有做真正的 CAS 比较**
（不校验 ref 当前值是否等于 old）。建分支/标签前的「是否已存在」用 `ref_exists` 先查重；
并发窗口留给 P110 的 index v2/refs CAS 一并收紧。

### 2.2 `branch`：列 / 建 + 原子 ref

**命令**（`cmd_branch`，[:3251](../../src/code/code_vcs.cpp)）：

- `code_cli.exe vcs branch`：列本地分支（`refs/heads` 命名空间）。
- `code_cli.exe vcs branch <name> [<rev>]`：在 `<rev>`（默认 `HEAD`）上建分支 `<name>`。
- 只接受 0/1/2 个非选项参数；`-d/-m` 等 → `vcs_error: unknown option: <opt>`、exit 1；
  3 个及以上 → `vcs_error: usage: branch [<name> [<rev>]]`、exit 1。

**列分支**：

- `list_refs("refs/heads", refs)` 递归遍历（分支名可含 `/`，如 `feature/x`），
  深度上限 `CODE_VCS_MAX_DEPTH`=128；跳过 `*.lock` 文件，子目录递归进入；
- 非法 ref 名字/值 → 打 `vcs_warn ... skipped` 后**跳过**（列表不因单个坏 ref 整体失败）；
- 输出按 ref 全名（`refs/heads/...`）字典序；当前分支（`read_head` 的 `ref_name` 与 ref 全名相等）
  在行尾追加两个字符 **` *`**；detached HEAD 时无任何标记：

```text
vcs_branch_line <name> <oid>
vcs_branch_line <name2> <oid2> *          ← 当前分支
vcs_branch=ok branches=<N>
```

- 空仓库（`init` 后、无任何 refs）：`branches=0`、exit 0（refs 目录不存在不是错误）。
- `read_head` 失败（HEAD 损坏）→ 现有 `vcs_error`、exit 1。

**建分支**（`cmd_branch` 非空 name 分支）：

1. 仓库发现（`find_repo`），非仓库 → `vcs_error: not a repository ...`、exit 1。
2. 名字校验：`code_vcs_is_valid_short_ref_name("refs/heads/", name)`
   （[:838-843](../../src/code/code_vcs.cpp)：空名/`HEAD` 保留/超长/非法字符/`..`/`//`/`.lock`
   结尾等）→ 非法 `vcs_error: invalid branch name: <name>`、exit 1。
3. 解析起点：`resolve_commit(rev, oid)`（[:1791](../../src/code/code_vcs.cpp)）：
   - 默认 `<rev>` 为空 → HEAD；未出生 HEAD → `vcs_error: no commits yet`、exit 1；
   - 显式 `<rev>` 走 `resolve_rev`（`HEAD`/`refs/...`/分支短名/64 hex；**P109 不扩
     短 hash/`^`/`~`/tag 裸名**）→ 失败 `vcs_error: unknown revision: <rev>`、exit 1；
   - 解析结果必须是 commit（`read_object_any` 校验 type）→ 否则 `vcs_error: not a commit: <oid>`、exit 1。
4. 查重：`ref_exists("refs/heads/" + name)` → 已存在
   `vcs_error: branch already exists: <name>`、exit 1。
5. 原子写：`create_ref_locked(ref_name, oid)`（`.lock` 独占创建 + 写 + fsync + rename；
   残留 `.lock` 是硬错误 `vcs_error: path locked: <path>`，不自动删除）。
6. 输出：

```text
vcs_branch=ok name=<name> sha=<oid>
```

- **不写对象**（起点 commit 已存在），所以建分支是**单文件原子操作**；
- **不写 reflog**：P109 的 `create_ref_locked` 只写 ref 文件；`logs/refs/heads/<name>` 与
  `logs/HEAD` 不新增行（reflog 仍由 `commit` 的 `update_ref_atomic` 维护）。这是与 git 的
  已知差异，记入 §5。
- 失败时不留 `.lock`（`code_vcs_write_file_locked` 各失败路径 `remove`）。

### 2.3 `tag`：轻量 / annotated 对象字节格式与剥离显示

**命令**（`cmd_tag`，[:3321](../../src/code/code_vcs.cpp)）：

- `code_cli.exe vcs tag`：列 `refs/tags/*`。
- `code_cli.exe vcs tag <name> [<rev>]`：**轻量 tag**，ref 直接指向 commit（默认 `HEAD`）。
- `code_cli.exe vcs tag <name> -m <message> [<rev>]`：**annotated tag**
  （**P109 用 `-m` 触发 annotated，没有 `-a` 选项**；`-a` 会报 `unknown option`），
  先写 tag 对象、再写 ref 指向 tag 对象。
- 名字校验：`code_vcs_is_valid_short_ref_name("refs/tags/", name)`；非法 →
  `vcs_error: invalid tag name: <name>`、exit 1；已存在 →
  `vcs_error: tag already exists: <name>`、exit 1。
- `<rev>` 解析同 §2.2 的 `resolve_commit`（默认 HEAD；必须 commit）；annotated 的
  `type` 行固定 `commit`。
- 列表时给 `-m` 但无 name → `vcs_error: usage: tag [<name> [<rev>]] [-m <message>]`、exit 1。

**轻量 tag（lightweight）**：

- 不写对象；只写 `.code/refs/tags/<name>` 一行目标 commit oid（64 hex）；
- 输出：

```text
vcs_tag=ok name=<name> sha=<commit_oid>
```

**annotated tag 对象字节格式**（对齐 git sha256 对象模型；与 103 §9.3.4 一致）：

payload（`\n` 为真实换行；[:3424-3433](../../src/code/code_vcs.cpp)）：

```text
object <target_commit_oid>\n
type commit\n
tag <name>\n
tagger <name> <email> <unix> <tz>\n
\n
<message>\n
```

- `object`：被指向 commit 的 64 hex；
- `tag`：标签名（与 ref 名一致，不含 `refs/tags/` 前缀）；
- `tagger`：`read_ident("", "")`（[:2377](../../src/code/code_vcs.cpp)）的缺省身份
  （`VCS_AUTHOR_NAME/EMAIL/DATE` 环境变量 > 缺省 `iwant <iwant@localhost> 1700000000 +0800`；
  **tag 没有 `--author`/`--date` 选项**），格式同 commit 的 `code_vcs_ident_text`；
- `<message>`：去掉末尾 CR/LF 后补**一个** `\n`（`code_vcs_strip_trailing_newlines`）；
  **空消息**（`-m ""`）以空行结束、不追加空消息行（与 git 写出的字节一致）；
- 对象 envelope：`"tag <十进制 size>\0<payload>"`，oid = SHA-256
  （`write_object("tag", payload, oid)`）；对象落盘路径与 blob/tree/commit 相同
  （`.code/objects/<xx>/<rest>`）。同一 target/name/ident/message 产生同一 oid；
- 写入顺序：**先写 tag 对象，成功后 `create_ref_locked` 原子写 ref**；对象已落盘但 ref 未更新时，
  只是一个不可达对象（无副作用）。
- 输出（`sha` = tag 对象 oid，`object` = 被指向 commit oid）：

```text
vcs_tag=ok name=<name> sha=<tag_oid> object=<commit_oid>
```

**列表与剥离显示（peeling）**：

- `vcs tag` 逐行（按 ref 全名字典序；**每行只打印剥离后的对象 oid**，见
  [:3374-3388](../../src/code/code_vcs.cpp)）：

```text
vcs_tag_line <name> <peeled_oid>
vcs_tag=ok tags=<N>
```

  - 轻量：`peeled_oid` 就是 ref 里的 commit oid；
  - annotated：`peel_tag` 沿 tag 对象 `object` 头一路剥到 commit，`peeled_oid` 是 commit oid；
  - 列表**不显示** tag 对象 oid、`type=`、`target=` 字段（tag 对象 oid 需从
    `vcs_tag=ok name=... sha=...` 创建输出现场记录，或用 `cat-file -t` 逐个验）；
  - `N` = tag 总数；空仓库 `tags=0`、exit 0。
- **剥链**：`peel_tag` 深度上限 **32**；超过或 payload 头不是 `object <hex>` → 返回 1，
  列表报 `vcs_error: can not peel tag: <name>`、exit 1。
  实现**没有** seen 集合，环会一直追到 32 次上限后失败（不会死循环）。
- `cat-file -t <tag_oid>` 返回 `vcs_type=tag`；`cat-file -p <tag_oid>` 原样输出 tag payload
  （不剥、不美化；`vcs_cat=ok type=tag size=<N>` 仍写 stderr）。
- `rev-parse <tag名>`：**P109 不扩解析**——tag 名不是 `HEAD`/`refs/heads/...`/64 hex，
  `resolve_rev` 仍返回 `vcs_error: unknown revision: <rev>`；需要 tag oid 用创建输出或
  `refs/tags/<name>` 全路径给 `resolve_rev`（`refs/...` 分支支持，返 ref 值原样）。
- 「剥离显示」只发生在 `vcs tag` 列表；`cat-file` 保持原样；tag 名进 checkout 留到 P110+。

**为什么这样分层**：轻量 tag 是「纯 ref」，annotated tag 是「对象 + ref」；
如果把 annotated 也当纯 ref，就会丢失 tagger/message，也无法 `cat-file -t tag`——
所以对象字节格式必须按 git 原样落盘，才能在 oracle 里用
`git hash-object -t tag --stdin` 复算 oid（无 git 则 skipped）。

### 2.4 `checkout`：分支 / detached + tree→worktree/index + HEAD 原子写

**命令**（`cmd_checkout`，[:3584](../../src/code/code_vcs.cpp)）：

- `code_cli.exe vcs checkout <branch>`：**附着**到已有分支。
- `code_cli.exe vcs checkout <64hex>`：**detached**（HEAD 直接写 commit oid）。
- 必须恰好 1 个非选项参数；少参/多参/`-` 开头 →
  `vcs_error: usage: checkout <branch|commit>`、exit 1。
- 解析（`resolve_checkout_target`，[:3443](../../src/code/code_vcs.cpp)）：
  - 64 hex → `detached=true`；
  - 否则按分支名处理（也接受完整 `refs/heads/<name>`）；ref 不存在/非法/内容非 hex →
    `vcs_error: unknown revision: <target>`、exit 1；
  - 解析结果对象必须存在（`.code/objects/...` 文件存在）且 type=`commit`，
    否则 `vcs_error: unknown revision` / `vcs_error: not a commit: <oid>`、exit 1；
  - **tag 名不支持**（裸 tag 名会被当分支名 → unknown revision；annotated tag oid 会被当
    detached oid 但 type 非 commit → `not a commit`）。

**读目标树**：

1. 仓库发现；`read_object_any` + `parse_commit` 取目标 commit 的 `tree`；
2. `flatten_tree(target_tree, "", target_files, 0)`（[:2730](../../src/code/code_vcs.cpp)）
   得到 `path → blob oid` 扁平表；
3. `head_tree_files(old_files)` 取旧 HEAD 树（未出生 HEAD → 空表）。

**未提交修改拒绝策略（保守，P109 契约；`checkout_dirty`，[:3498](../../src/code/code_vcs.cpp)）**：

检出前做三项检查，任一命中即**整体拒绝**（不写工作区、不写 index、不写 HEAD）：

| 项 | 比较 | 判定 |
| --- | --- | --- |
| **staged** | `.code/index` vs HEAD tree（`load_index` + `head_tree_files`） | 任一 path 的 oid 不同 / 仅一侧存在 → dirty |
| **unstaged** | `.code/index` vs 工作区（`walk_worktree`） | 任一已跟踪 path 内容 oid 不同、文件缺失、或内容不可读（空 sha）→ dirty |
| **untracked 冲突** | 目标树要写的 path | 该 path 不在 index/HEAD 但工作区已存在 → dirty（避免覆盖未跟踪文件） |

错误行（**统一一条，不带路径**）：

```text
vcs_error: local changes would be overwritten
```

exit 1；**不输出 `vcs_checkout=ok`**。

说明：这比 git 严格（git 只拒绝真正会被覆盖的路径）。P109 用「脏工作区一律拒绝」换取
实现简单与绝不丢数据；P110 merge 之后再放宽为「只拒绝冲突路径 + 提示 stash」。

**写顺序（崩溃一致性）**：

1. **工作区写入**：对 `target_files` 每个 path：
   - 路径 = `code_vcs_native_path(repo_root, rel)`；目录逐级 `code_vcs_make_dirs`；
   - 读 blob（`read_blob_payload`）→ `write_worktree_file`（[:3536](../../src/code/code_vcs.cpp)）：
     同目录临时文件 `code_vcs_open_temp("code_vcs_checkout_")` → 写 + fsync →
     `code_vcs_rename_replace`；失败清理临时文件；
2. **删除旧文件**：`old_files` 中不在 `target_files` 的 path → `remove()` 工作区文件
   （已通过脏检查保证未被本地修改；文件不存在则跳过；空目录不删，P109 简化）；
3. **写 index**：`save_index(target_files)`（lock+rename），index 与目标 tree 完全一致；
4. **最后写 HEAD**：`write_head_atomic(...)`（lock+rename）：
   - 分支：`ref: refs/heads/<name>\n`；
   - detached：`<oid>\n`。
   **不写 reflog**（HEAD 替换只走 `write_head_atomic`，不 append `logs/HEAD`）。
5. 输出（`files=N` = 目标树文件数；删除数不单列）：

```text
vcs_checkout=ok target=<target> mode=branch files=<N>
vcs_checkout=ok target=<target> mode=detached files=<N>
```

- **幂等**：检出当前分支且工作区干净 → 仍写一遍（或内容相同仍 rename），输出不变；exit 0。
- **未出生 HEAD**：HEAD 无 commit 时 `head_tree_files` 为空、index 通常为空 →
  脏检查通过；若目标分支已有 commit，允许检出（写工作区/index 后 HEAD 改为符号引用）。
  目标分支不存在/内容非法 → `vcs_error: unknown revision: <target>`、exit 1
  （checkout 不走 `resolve_commit`，不会输出 `no commits yet`）。
- **错误**：非仓库、未知修订、目标非 commit、HEAD/index/对象读写失败 → 现有 `vcs_error:`、exit 1；
  任何一步失败都**不写 HEAD**，工作区/index 可能已部分更新（见 §5 限制，重跑 checkout 恢复；
  不做回滚）。
- **不跟随符号链接**：tree 没有 symlink 模式（P107 固定 `100644`/`40000`），工作区写入
  路径只按 tree entry 拼接，不做路径级 `checkout -- <path>`。

### 2.5 输出契约与兼容策略（硬约束）

1. **只追加新行，不改旧行**：P107/P108 的 `vcs_status*`、`vcs_diff`、`vcs_rev_list*`、
   `vcs_commit`、`vcs_log` 等输出逐字节不变；`branch`/`tag`/`checkout` 是新路由分支
   （`run` [:1004-1006](../../src/code/code_vcs.cpp)），不触碰旧分支。
2. **汇总行最后打印**：与 P107/P108 一致，逐行在前、`vcs_<cmd>=ok ...` 在最后。
3. **不新增动作**：`vcs` 仍是 action `BIT20`，子命令走 `run()` 的 if/else；
   动作表 20 行、`CODE_ACTION_COUNT`=21、`action_diff` 20/20/20 不变。
4. **help 追加三行**（`cmd_help`，[:1018-1040](../../src/code/code_vcs.cpp)，只追加、不改旧行）：

```text
  branch [<name> [<rev>]] list branches, or create refs/heads/<name> at <rev> (default HEAD)
  tag [<name> [<rev>]] [-m <msg>]  list tags, or create a lightweight/annotated tag
  checkout <branch|commit> switch branch or detach HEAD, overwrite the work tree
```

5. **头文件注释更新**：[code_vcs.h:35-47](../../src/code/code_vcs.h) 的 Round 4 scope 已写
   branch/tag/checkout；`Not implemented` 列表改为 packfiles、merge、index v2/stat cache、
   branch delete/rename、tag delete、remote refs、packed-refs、fsck 等。

### 2.6 实现落点（P109 快照，行号以函数名为准）

| 改动 | 位置（P109 快照） | 说明 |
| --- | --- | --- |
| 路由/帮助 | `run()`（[:973-1016](../../src/code/code_vcs.cpp)）、`cmd_help()`（[:1018-1040](../../src/code/code_vcs.cpp)） | 增 `branch`/`tag`/`checkout` 分发与 usage 行 |
| 分支 | `cmd_branch`（[:3251](../../src/code/code_vcs.cpp)）、`ref_exists`（[:1751](../../src/code/code_vcs.cpp)）、`create_ref_locked`（[:1759](../../src/code/code_vcs.cpp)）、`list_refs`/`walk_refs`（[:1833](../../src/code/code_vcs.cpp)/[:1842](../../src/code/code_vcs.cpp)） | 列 refs/heads + 建分支；ref lock+rename；非法 ref 跳过并 warn |
| 标签 | `cmd_tag`（[:3321](../../src/code/code_vcs.cpp)）、`peel_tag`（[:1899](../../src/code/code_vcs.cpp)）、`resolve_commit`（[:1791](../../src/code/code_vcs.cpp)） | tag 对象字节格式 + 剥链 + 列表；annotated 由 `-m` 触发 |
| 检出 | `cmd_checkout`（[:3584](../../src/code/code_vcs.cpp)）、`resolve_checkout_target`（[:3443](../../src/code/code_vcs.cpp)）、`checkout_dirty`（[:3498](../../src/code/code_vcs.cpp)）、`write_worktree_file`（[:3536](../../src/code/code_vcs.cpp)）、`write_head_atomic`（[:1785](../../src/code/code_vcs.cpp)）；复用 `flatten_tree`/`head_tree_files`/`walk_worktree`/`load_index`/`save_index`/`read_blob_payload`/`code_vcs_open_temp` | 脏检查 + tree→worktree→index→HEAD 写序 |
| smoke | [smoke.ps1](../../ai/code-package/validation/smoke.ps1) 末尾 vcs 段（P108 段止于 [:1331](../../ai/code-package/validation/smoke.ps1)） | 追加 6 条断言（§4.2） |
| capability | `capability.json`（`vcs-object-store`，[:244](../../ai/code-package/validation/capability.json)） | note 末尾追加 `; P109 branch/tag/checkout`，条目数不变 |
| 头注释 | [code_vcs.h:15-47](../../src/code/code_vcs.h) | refs/tags 布局 + Round 4 scope + Not implemented 列表 |

约束：只改上述源码/断言/note；不改动作表（20 行）、不改 64 个 `Ccode_<verb>` 壳、
不新增文件（引擎拆分推迟到 P110）；错误行统一 `vcs_error:`，退出码 0/1。

---

## 3. 使用示例

以下在临时目录执行；`code_cli.exe` 为 `ai/code-package/validation/code_cli.exe`，
oid 只写前 8 位示意，实际为 64 位小写 hex。

### 3.1 准备一个仓库（P107/P108 命令）

```powershell
cd $env:TEMP\p109_demo
& code_cli.exe vcs init .
Set-Content a.txt "one"
New-Item -ItemType Directory sub | Out-Null
Set-Content sub\b.txt "bee"
& code_cli.exe vcs add a.txt sub
& code_cli.exe vcs commit -m "first"
# vcs_commit=ok sha=1a2b3c4d... tree=... parent=none
```

### 3.2 分支 `branch`

```powershell
& code_cli.exe vcs branch
```

```text
vcs_branch_line master 1a2b3c4d... *
vcs_branch=ok branches=1
```

```powershell
& code_cli.exe vcs branch feature
# vcs_branch=ok name=feature sha=1a2b3c4d...
& code_cli.exe vcs branch feature2 1a2b3c4d...
# vcs_branch=ok name=feature2 sha=1a2b3c4d...
& code_cli.exe vcs branch
```

```text
vcs_branch_line feature 1a2b3c4d...
vcs_branch_line feature2 1a2b3c4d...
vcs_branch_line master 1a2b3c4d... *
vcs_branch=ok branches=3
```

```powershell
# 重复创建 → exit 1
& code_cli.exe vcs branch feature
# vcs_error: branch already exists: feature
```

### 3.3 标签 `tag`：轻量 / annotated / 剥离显示

```powershell
& code_cli.exe vcs tag v1
# vcs_tag=ok name=v1 sha=1a2b3c4d...
& code_cli.exe vcs tag v2 -m "release one"
# vcs_tag=ok name=v2 sha=9f8e7d6c... object=1a2b3c4d...
& code_cli.exe vcs tag
```

```text
vcs_tag_line v1 1a2b3c4d...
vcs_tag_line v2 1a2b3c4d...
vcs_tag=ok tags=2
```

（列表里 `v2` 打印的是剥离后的 commit oid，不是 tag 对象 oid；tag 对象 oid 见创建输出。）

```powershell
# annotated tag 对象：类型是 tag，payload 原文（不剥）
& code_cli.exe vcs cat-file -t 9f8e7d6c...
# vcs_type=tag
& code_cli.exe vcs cat-file -p 9f8e7d6c...
```

```text
object 1a2b3c4d...
type commit
tag v2
tagger iwant <iwant@localhost> 1700000000 +0800

release one
# stderr: vcs_cat=ok type=tag size=<N>
```

```powershell
# 重复 tag → exit 1
& code_cli.exe vcs tag v1
# vcs_error: tag already exists: v1
```

### 3.4 检出 `checkout`：分支 / detached

```powershell
# 工作区干净时切换分支
& code_cli.exe vcs checkout feature
# vcs_checkout=ok target=feature mode=branch files=2
Get-Content .code\HEAD
# ref: refs/heads/feature
& code_cli.exe vcs status --porcelain
# vcs_status=ok staged=0 unstaged=0 untracked=0
```

```powershell
# detached：直接检出某个 commit oid
& code_cli.exe vcs checkout 1a2b3c4d...
# vcs_checkout=ok target=1a2b3c4d... mode=detached files=2
Get-Content .code\HEAD
# 1a2b3c4d...(64 hex 一行)
& code_cli.exe vcs branch
# vcs_branch_line feature 1a2b3c4d...
# vcs_branch_line feature2 1a2b3c4d...
# vcs_branch_line master 1a2b3c4d...
# vcs_branch=ok branches=3        ← detached 时没有 * 标记
```

```powershell
# 检出后改文件再切分支 → 拒绝
Set-Content a.txt "dirty"
& code_cli.exe vcs checkout master
# vcs_error: local changes would be overwritten   (exit 1)
```

```powershell
# 先提交或丢弃未提交修改后才能切换
& code_cli.exe vcs commit -a -m "dirty work"
& code_cli.exe vcs checkout master
# vcs_checkout=ok target=master mode=branch files=2
```

```powershell
# 显式 refs/heads/ 全名也可作为 target
& code_cli.exe vcs checkout refs/heads/feature
# vcs_checkout=ok target=refs/heads/feature mode=branch files=2
```

---

## 4. 验证

### 4.1 门禁表（Lead 集成实测回填）

| 门禁 | 期望 | 实测 |
| --- | --- | --- |
| `powershell -File ai\code-package\validation\build.ps1` | 0 error / 0 warning | `<!-- LEAD: build 0/0 -->` |
| `powershell -File ai\code-package\validation\build_gen.ps1` | 0 error / 0 warning | `<!-- LEAD: build_gen 0/0 -->` |
| `powershell -File ai\code-package\validation\smoke.ps1` | 517 + 6 = **523**，fail=0 | `<!-- LEAD: pass=523 fail=0 -->` |
| `python ai\code-package\tools\action_diff.py` | 20/20/20 不变（P109 不动动作表） | `<!-- LEAD: action_diff=ok actions=20 enum_bits=20 table_words=20 -->` |
| `powershell -File ai\code-package\validation\vcs_oracle.ps1` | `vcs_oracle=ok ...`（无 git 则 skipped，不算失败） | `<!-- LEAD: vcs_oracle=... -->` |
| `python ai\code-package\tools\capability_check.py` | `total=35 supported=35 partial=0 planned=0` | `capability=ok total=35 supported=35 partial=0 planned=0`（本文实测） |
| `python ai\code-package\tools\doc_links_check.py` | broken=0（本文加入后） | `doc_links=ok files=111 links=903`（本文实测） |
| `vcs status` / `vcs diff` / `vcs rev-list` 旧断言 | 19 条旧 vcs 断言全部保持绿 | `<!-- LEAD: P107/P108 vcs 断言仍绿 -->` |
| 实现轮独立编译 | 0 warning（MSVC + x86_64-linux-musl 分支） | `<!-- LEAD: 实现轮独立编译结果 -->` |

### 4.2 smoke 新增 6 条断言（Lead 写入 `smoke.ps1` vcs 段）

| # | 断言标签 | 断言内容（契约） |
| --- | --- | --- |
| 1 | `vcs branch list` | `vcs branch` 含 `vcs_branch_line master` 且当前分支行尾 ` *`，`vcs_branch=ok branches=1` |
| 2 | `vcs branch create` | `vcs branch feature` 输出 `vcs_branch=ok name=feature sha=<HEAD>`；`.code/refs/heads/feature` 一行 = HEAD oid；再列 `branches=2` |
| 3 | `vcs tag lightweight` | `vcs tag v1` 输出 `vcs_tag=ok name=v1 sha=<HEAD>`；`vcs tag` 含 `vcs_tag_line v1 <HEAD>`、`tags=1` |
| 4 | `vcs tag annotated` | `vcs tag v2 -m "..."` 输出含 `name=v2`、`sha=<tag_oid>`、`object=<HEAD>`；`cat-file -t <tag_oid>` 返回 `vcs_type=tag`；列表 `vcs_tag_line v2 <HEAD>`（剥离正确）、`tags=2` |
| 5 | `vcs checkout branch` | `vcs checkout feature` 输出 `vcs_checkout=ok target=feature mode=branch`；`.code/HEAD` 为 `ref: refs/heads/feature`；`status --porcelain` 干净 |
| 6 | `vcs checkout detached/dirty` | ① 改工作区文件后 `vcs checkout master` exit 非 0 且输出 `vcs_error: local changes would be overwritten`；② 清理后 `vcs checkout <oid>` 输出 `mode=detached` 且 `.code/HEAD` 一行 = oid（`vcs branch` 无 ` *`） |

> 新断言只追加，不改旧断言；断言的精确正则/期望字符串以 `smoke.ps1` 实际写入为准，
> 上表是契约摘要（6 条为断言的 6 个块，块内可含多条输出检查）。
> `<!-- LEAD: 回填 6 条实际断言文本/行号 -->`

### 4.3 本文实测与待实现轮证据

**本文（文档轮，doc-worker33）实测**：

- `capability.json` 改后 `python -c "import json; json.load(...)"` 通过
  （`json_ok items=35`，`vcs-object-store` note 末尾为 `; P109 branch/tag/checkout`）；
- `python ai/code-package/tools/capability_check.py` 输出：
  `capability=ok total=35 supported=35 partial=0 planned=0`；
- `python ai/code-package/tools/doc_links_check.py` 输出：
  `doc_links=ok files=111 links=903`（本文加入后，broken=0）。

**待 P109 实现轮/Lead 回填**（写作时实现代码已落地，但共享 `code_cli.exe` 尚未重建，
故下面一律是待实测项，不冒充实测）：

- `src/code/code_vcs.h/.cpp` 独立编译 0 warning（MSVC 目标 + x86_64-linux-musl 分支）；
- 既有 smoke 517/517 全绿（独立 exe 跑通，无回归）；
- 手工冒烟：branch 列/建（当前分支 ` *`、ref 文件内容、重复错误）、
  tag 轻量/annotated（创建输出 sha/object、对象 oid、`cat-file -t tag/p`、列表剥离）、
  checkout 分支/detached（HEAD 文件内容、工作区逐字节、index）、
  脏工作区拒绝（HEAD 不变、exit 1、错误行无路径）；
- `vcs_oracle.ps1`：若扩到 annotated tag（`git hash-object -t tag --stdin` 复算 oid），
  记录 `vcs_oracle=ok ... tag=ok`；不扩则如实写 skipped/未覆盖；
- 跨平台：Linux 分支只编译未运行（与 P106–P108 相同）；Windows CRLF 对 checkout
  写回字节/哈希的影响需实测；
- 并发：两个进程同时建同名分支/切分支时 `.lock` 冲突的错误行与退出码。

---

## 5. 限制（如实）

1. **无合并、无 stash**：P109 只能「换树」；不能合并两条历史，也不能把未提交修改暂存起来。
   `checkout` 遇到任何未提交修改一律拒绝，用户需先 `commit` 或手工备份（见 §2.4）。
2. **checkout 不做三路合并/冲突处理**：目标树直接覆盖干净工作区；没有 `merge-base`、
   没有 `<<<<<<<` 标记、没有 index stage 1/2/3；冲突是 P110 `merge` 的工作。
   检出过程也不是事务：工作区多文件写入若中途失败，可能留下部分新/旧文件；
   HEAD 最后写，所以 HEAD 仍指旧提交，可用 `status --porcelain` 看到不一致并重跑 checkout。
3. **未提交修改拒绝策略是保守的**：staged/unstaged/untracked 冲突任一存在即整体拒绝，
   比 git「只拒绝会被覆盖的路径」严格；错误行是固定的
   `vcs_error: local changes would be overwritten`，**不指出冲突 path**（P110 可加 path 提示）。
4. **checkout 参数面窄**：只接受一个 branch 名（可 `refs/heads/<name>` 全名）或 64 hex oid；
   不支持 `-b`/`-B`/`-f`/`--orphan`/`-`、路径级 `checkout -- <path>`、`checkout -p`；
   裸 tag 名不能作为 target。
5. **tag 无签名**：annotated tag 的 payload 不含 `gpgsig`/`mergetag` 等多行头，
   不实现 GPG/X.509 签名与验证；也不支持删除/改写 tag、`-l` 通配、`--contains`、
   `--points-at`、版本序排序；**没有 `-a` 选项**，annotated 由 `-m` 触发（`-m` 只用于 tag）。
6. **tag 列表信息量少**：只打印剥离后的 commit oid，没有 `type=`、没有 tag 对象 oid、
   没有 `annotated=N` 汇总；annotated 的 tag 对象 oid 只能从创建输出或不剥的
   `cat-file -t/-p` 得到。剥链深度 32，**没有 seen 集合**（环会到 32 次后报错，
   不会死循环；错误 `can not peel tag`）。
7. **refs 写入不写 reflog**：`create_ref_locked`（建分支/标签）与 `write_head_atomic`
   （checkout 切 HEAD）都只写 ref 文件；`logs/HEAD` 与 `logs/refs/heads/<name>` 仍只由
   `commit` 的 `update_ref_atomic` 追加。因此 checkout 之后的 HEAD reflog 不反映切换历史，
   与 git 行为不同（P110 可补）。
8. **branch 只列/建**：不删除、不改名、不跟踪上游、无 `-a/-r`；当前分支靠行尾 ` *` 表达，
   detached 时没有标记也没有 `current=` 汇总字段（脚本解析需注意行尾空格星号）。
9. **refs 原子性缺口**：`update_ref_atomic` 的 `old_sha` 只写 reflog、不做真 CAS 比较；
   建分支/标签用「`ref_exists` 查重 + lock+rename」避免覆盖，并发窗口仍在
   （P110 index v2 时一起收紧）。HEAD 符号写与分支 ref 写不是同一个事务。
10. **index 仍是 L1 文本**：`.code/index` 每行 `<sha> <path>`，无 stat cache/mtime/size，
    checkout 后 index 与目标 tree 一致但大仓 status/checkout 慢；
    checkout 逐文件写（内容相同也重写，未做「仅写变化文件」优化）。
11. **工作区边界**：不跟随符号链接（tree 无 symlink 模式）；不删空目录；不清理未跟踪文件
    （untracked 冲突只拒绝、不删除）；旧文件删除用 `remove()`，不处理只读/占用文件的特殊错误；
    `.code` 自身永不进 checkout；路径窄字符/长路径（>260）/CRLF 与 P106–P108 相同的 Windows
    限制，Linux 未回归。
12. **不落 SQL / 不联动 tree/opt**：P109 不新增 `code_v3_vcs.sql` 表，branch/tag/checkout
    结果不落库；不做 `tree`/`opt` 联动；`.code` 与 `.git` 不互通（raw 对象、SHA-256、无 packfile）。
13. **capability 只改 note**：不拆 `vcs-tag`/`vcs-branch`/`vcs-checkout` 独立条目
    （保持 35 条，35/0/0；与 P108 同样的「note 累加」策略）。
14. **动作表不动**：`vcs` 仍是 `BIT20`，所有新能力都是 `run()` 子命令；64 个
    `Ccode_<verb>` 空壳（`Ccode_tag`/`Ccode_select` 等）本轮不升级为 L2 worker。

---

## 6. P110 建议

1. **merge（P110 主线）**：`merge-base`（可达性 BFS/第一父链）→ 3-way blob 合并 →
   冲突标记 `<<<<<<<`/`=======`/`>>>>>>>` + index stage 1/2/3；复用 P109 的
   tree→worktree/index 写回内核与 `flatten_tree`；三区 status 扩展冲突码（`UU`/`AA` 等，
   需要 `status --porcelain` 增列但**不改旧行**）。
2. **引擎拆分（P110 起）**：`code_vcs.cpp` P109 后约 3.7k 行（104 §5.2 的 10 个
   `CcodeVcs*` worker 一个未拆）；P110 优先把 refs/tree/index/checkout 抽成
   `CcodeVcsRefs`/`CcodeVcsTree`/`CcodeVcsIndex`/`CcodeVcsCheckout`，单类单文件、
   `: public Object`、不实现 `deal_cmd`、不打印 CLI 行；`build.ps1`/`build_gen.ps1`
   源列表同步；拆分只挪内部结构，`vcs_*` 输出与退出码冻结。
3. **index v2（stat cache）**：从 L1 文本升二进制 v2（12 字节 header、entry 62 字节 +
   path 填充、SHA-256 32 字节 oid），记录 ctime/mtime/ino/size/mode，status/checkout
   不再全量哈希；保留 L1 文本作 debug 模式；`index.lock` 原子写沿用。
4. **checkout 增强**：路径级 `checkout -- <path>`、`-b`/`-f`、部分检出；
   未提交修改策略从「一律拒绝」放宽为「只拒绝会被覆盖的路径」并把冲突 path 打进错误行；
   补 HEAD reflog（`checkout: moving from <old> to <new>`）。
5. **refs/长尾**：`branch -d`/改名、`tag -d`、`for-each-ref`/`symbolic-ref`/
   `update-ref` 作为 plumbing；`rev-parse` 支持短 hash/`^`/`~`/tag 名回退与剥离
   （`<tag>^{commit}`）；tag 列表补 `type=`/tag 对象 oid/`annotated=N`；
   `show`/`reset`/`restore`/`ls-files`/`ls-tree`/`read-tree`（104 §4.3 的 R4 剩余命令）。
6. **oracle 三件套扩展**：refs 文件内容/`git symbolic-ref` 输出对比、checkout 后工作区
   逐字节、轻量/附注 tag `git cat-file -t tag` 与 `git hash-object -t tag --stdin` oid 对拍；
   无 git 时 `vcs_oracle=skipped`、不算失败。
7. **归档同步（Lead 写域）**：README/DEVELOPER-GUIDE/39 归档/104 §7 的 smoke 517→523、
   文档索引 01–106、capability note、AGENTS §5 门禁数字在 P110 集成时统一回填。

---

## 7. 版本

| 项 | 值 |
| --- | --- |
| 轮次 | **P109**（R4：branch/tag/checkout） |
| 新增 | `doc/code-database/106-p109-branch-tag-checkout.md`（本文，doc-worker33，task-101） |
| 修改 | `ai/code-package/validation/capability.json`：`vcs-object-store` note 追加 `; P109 branch/tag/checkout`（条目 35 不变，35/0/0） |
| 实现（写域外，P109 快照） | `src/code/code_vcs.h` **185 行**、`src/code/code_vcs.cpp` **3,673 行**：新增 `cmd_branch`/`cmd_tag`/`cmd_checkout`、`list_refs`/`walk_refs`/`peel_tag`/`create_ref_locked`/`ref_exists`/`write_head_atomic`/`resolve_commit`/`resolve_checkout_target`/`checkout_dirty`/`write_worktree_file`；`smoke.ps1` +6 断言（Lead）；最终行数 `<!-- LEAD: 回填 -->` |
| capability_check | `capability=ok total=35 supported=35 partial=0 planned=0`（doc-worker33 实测，2026-12-01） |
| doc_links_check | `doc_links=ok files=111 links=903`（doc-worker33 实测，本文加入后 broken=0） |
| smoke | 517 → **523**（`<!-- LEAD: pass=523 fail=0 -->`） |
| build | `<!-- LEAD: build/build_gen 0 error 0 warning -->` |
| oracle | `<!-- LEAD: vcs_oracle.ps1 结果 -->` |
| commit | `<!-- LEAD: 一行英文 ≤72 字符 -->` |
| tag | `code-package-p109`（Lead 决定是否推送） |
| 实测时间/环境 | 2026-12-01（Asia/Shanghai），Windows + Python 3.12；capability_check/doc_links_check 由 doc-worker33 实测；实现快照来自并发落地的 `code_vcs.cpp` |
