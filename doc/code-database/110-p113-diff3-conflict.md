# 110 P113：diff3 冲突标记 / index stage 1/2/3 / merge --abort

> **轮次**：P113 = P112 §7 的「diff3 冲突标记 + stage 1/2/3」（[109-p112-index-v2.md](109-p112-index-v2.md) §7 第 2 条）
> 的最小落地；排程来源见 [107-p110-merge.md](107-p110-merge.md) §6 #3（P110 把冲突标记/stage 顺延到 P111+）、
> [104-p107-code-folder-audit.md](104-p107-code-folder-audit.md) §4.5 的 P110 = R5 行与 §5.2 的 worker 拆分计划。
> **任务**：P110 的冲突策略是**整单拒绝**（不写工作区标记、不写 index stage、没有 MERGE_HEAD、没有
> `--abort`/`--continue`）；P112 只实现 index v2 **读取**（`Ccode_vcs_index`，写侧顺延）。P113 把 merge
> 冲突从「失败即回滚」升级为 **git 式中间态**：默认冲突时向工作区写冲突标记、把 `.code/index` 写成
> 带 stage 1/2/3 的二进制 DIRC v2、写 `.code/MERGE_HEAD`；新增 `merge --abort` 恢复、
> `--no-markers` 回退到 P110 整单拒绝、`merge --continue` 诚实占位（只报未实现）。
> **写域**：本文只新增；`ai/code-package/validation/capability.json` 只在 `vcs-object-store`
> 的 note 末尾追加 `; P113 diff3 conflicts`（条目数 35 不变，仍 35/35/0/0）。
> `src/code/code_vcs.h/.cpp`、`src/code/code_vcs_index.h/.cpp`、`smoke.ps1` 由 P113 实现轮
> （conflict-worker）与 Lead 改，本文不越界。
> **证据**：P112 基线（P112 完成时）`code_vcs.cpp` **2,835 行**、`code_vcs.h` **167 行**、
> [code_vcs_index.cpp](../../src/code/code_vcs_index.cpp) **967 行**、
> [code_vcs_index.h](../../src/code/code_vcs_index.h) **73 行**；code-cli smoke **533** 条
> （[smoke.ps1](../../ai/code-package/validation/smoke.ps1) 的 `Check` 断言总数，本文实测）。
> P113 实现轮（conflict-worker）已于 2026-12-01 02:41 在**工作区落地**（未提交）：本文按实现快照
> 核对，快照行数 `code_vcs.cpp` **3,549 行**、`code_vcs.h` **185 行**、
> [code_vcs_index.cpp](../../src/code/code_vcs_index.cpp) **1,115 行**、
> [code_vcs_index.h](../../src/code/code_vcs_index.h) **82 行**；**行号以函数名为准**，Lead 正式
> 集成数字（build/smoke/oracle）用 `<!-- LEAD: ... -->` 占位。
> **命名说明（重要）**：本文标题的「diff3」是轮次名（三方合并冲突标记），本轮实现的标记是
> **git `merge-file` 风格的 2-way 标记**（`<<<<<<< ours` / `=======` / `>>>>>>> <target>`，LF 行尾），
> **不输出 `||||||| base` 的 diff3 段**；这与 P112 §7 第 2 条写的 `<<<<<<< ours` / `||||||| base` /
> `=======` / `>>>>>>> theirs` 有偏差，偏差如实记入 §6 与 §7（P114 可补 diff3 段）。
> **输出契约**：默认冲突 stdout 仍为 P110 的 `vcs_merge_conflict <path>` + `vcs_merge=failed conflicts=N`、
> exit 1（不新增行）；`--abort` 成功新行 `vcs_merge_abort=ok, files=N`（逗号逐字）；
> `--continue`/`--abort` 错误走 `vcs_error:`。既有成功行与其余 531 条断言冻结（P110 冲突两条只改
> 调用、不改断言文本）。

---

## 0. 结论摘要

1. **默认冲突 = git 式中间态**：`vcs merge <target>` 出现冲突时，不再「什么都不写」——工作区写入冲突
   标记（文本冲突）、`.code/index` 写成**二进制 DIRC v2 + stage 1/2/3**、`.code/MERGE_HEAD` 写入目标
   提交 oid；HEAD/分支 ref/reflog **不动**；stdout 仍是 P110 的两类冲突行、exit 1。
2. **标记是 git merge-file 风格 2-way 标记**（本轮不做 diff3 base 段）：
   `<<<<<<< ours\n` + ours 内容 + `=======\n` + theirs 内容 + `>>>>>>> <target>\n`；`<target>` 是命令行
   原始 target 文本（分支短名或 64 hex oid，不加引号、不加 `refs/heads/` 前缀）；只包冲突 hunk，
   非冲突 hunk 正常合并；hunk 分组 = git `xdl_do_merge` 的 **XDL_MERGE_ZEALOUS 移植**
   （冲突细化 + 间隔 ≤3 行合并，§2.4/§3.2）。
3. **index 写侧最小落地**：冲突时 `.code/index` 从 L1 文本升级为 git `DIRC` **v2**（40B 全零 stat、
   mode `0100644`、u16 flags 带 stage、path+NUL+8 字节对齐、尾部哈希；oid 宽度由首条 oid 决定，
   我们对象库是 SHA-256 → 32B raw oid + 32B SHA-256 trailer）；新增 `Ccode_vcs_index`
   `build_binary_index`（序列化）/`save_binary_index`（`.lock`+rename 落盘）；**不新增 sidecar 文件**。
   stage 语义：**1=base / 2=ours / 3=theirs**，只写存在的侧；同一路径的干净合并结果写 stage 0。
4. **`load_index` 升级**：`Ccode_vcs::load_index`（[code_vcs.cpp:815](../../src/code/code_vcs.cpp)）识别
   `DIRC` 文件头后复用 P112 的 `Ccode_vcs_index::read_binary_index` 解析，**只取 stage 0** 填回旧
   `map<path,oid>`；文本 L1 路径逐字节不变。因此旧命令（status/diff/commit/checkout/…）在冲突态
   仍可跑，但看不到 stage 1/2/3（§6 #5）。
5. **`--abort` 恢复**：要求 `.code/MERGE_HEAD` 存在（否则 `vcs_error: no merge in progress`、exit 1）；
   以 HEAD 提交树为目标、以「当前 index 的 stage 0 + 冲突 stage 路径」为 old_files，调用既有
   `materialize_files(old_files, HEAD_tree)` → `save_index(HEAD_tree)` 写回 **L1 文本** → 删除
   `MERGE_HEAD`；输出 `vcs_merge_abort=ok, files=N`、exit 0；untracked 文件保留、HEAD/ref/reflog 不动。
6. **`--no-markers` = P110 整单拒绝兼容**：不写工作区、不写 index、不写 ref、不写 MERGE_HEAD；
   只 stdout `vcs_merge_conflict <path>` 每行 + `vcs_merge=failed conflicts=N`、exit 1。
   存量 smoke 的「冲突后干净状态」断言改走这个开关（§5.2）。
7. **`merge --continue` 诚实占位**：有 MERGE_HEAD →
   `vcs_error: merge --continue not implemented (use --abort)`、exit 1；无 MERGE_HEAD →
   `vcs_error: no merge in progress`、exit 1。**不假装能续跑**。
8. **参数面**：`merge` 新增 `--abort` / `--continue` / `--no-markers`；`--abort`/`--continue` **独占**
   （不带 target、不与 `-m`/`--ff-only`/`--no-ff`/`--no-markers` 组合；二者同时给 → 
   `options --abort and --continue are mutually exclusive`），`--no-markers` 可与其它 merge
   选项组合；help 追加两行（`merge --abort`、`merge --continue`），参数错误走 `vcs_error:` + usage。
9. **冲突文件内容规则**：文本冲突才写标记；**二进制冲突**（前 8000 字节含 NUL，且两侧都在）不写
   标记、工作区保留 ours payload；**delete/modify** 不写标记、工作区写存在侧内容（git 同款）；
   **add/add** 无 base 段、直接 2-way 标记（一侧为空时 P110 判冲突，我们退化为整文件标记，比 git
   保守）；无尾换行文件按 `git merge-file`/`git merge` 实测对齐（§3.1）。
10. **门禁预期**：既有 smoke 533 保持 + 新增 **6** 条 = **539**（`<!-- LEAD: pass=539 fail=0 -->`）；
    `build`/`build_gen` 0 error/0 warning（源列表仍 30，P113 不新增源文件）；`action_diff` 20/20/20
    不变（不动动作表）；capability 仍 **35/35/0/0**；既有 `vcs_oracle.ps1` 结果不变。
11. **对拍方法**：标记字节用**同场景真实 `git merge`**（SHA-256 仓库、同内容同分支）对拍——除
    首标签 `<<<<<<< HEAD`→`<<<<<<< ours` 外**逐字节一致**；同三份 blob 上 `git merge-file
    -L ours -L base -L <target>` 可做完全逐字节补充；index stage 用两种 oracle：(a) 同场景
    `git ls-files --stage` 逐行对拍，(b) **把我们的 `.code/index` 拷进 git sha256 仓的 `.git/index`
    后 `git ls-files --stage`** 与 git 自己冲突 index 逐行一致（我们的 blob oid 与 git sha256
    对象名同源，P107 `vcs_oracle.ps1` 已证）；MERGE_HEAD 用 `git rev-parse MERGE_HEAD` 对拍（§3）。
12. **不做**（P114+）：`merge --continue` 真实现（MERGE_MSG + 解决检测 + 双父 commit）、diff3 的
    `||||||| base` 段/`merge.conflictStyle=zdiff3`、三方 merge driver/`-X ours/theirs`、CRLF 归一化、
    `status --porcelain` 的 `UU/AA/DU/UD`、index v2 通用写侧（`save_index` 自动 v2/`index --upgrade`）、
    MERGE_MSG/ORIG_HEAD、tree/commit worker 拆分、remote 族。P114 建议见 §7。

---

## 1. 背景

### 1.1 P110：冲突 = 整单拒绝，没有任何中间态

P110 的 `cmd_merge`（[code_vcs.cpp:3219](../../src/code/code_vcs.cpp)，P113 快照行号）在三条历史
分叉时做文件级快速路径 + 行级 LCS 三方合并（`merge_file_content` [:2850](../../src/code/code_vcs.cpp)、
`merge_files` [:2946](../../src/code/code_vcs.cpp)、`code_vcs_merge3` [:265](../../src/code/code_vcs.cpp)）。
冲突策略写死为「预检全量、整单拒绝」：

```text
vcs_merge_conflict a.txt
vcs_merge=failed conflicts=1        // exit 1
```

- **不写工作区**：冲突路径保持 HEAD 侧（ours）内容原样，不出现 `<<<<<<<`/`=======`/`>>>>>>>`；
- **不写 index 冲突态**：`.code/index` 保持 merge 前的 L1 文本，没有 stage 1/2/3；
- **不写 tree/commit/refs/reflog**：HEAD、分支 ref、`logs/*` 全不动；
- **没有 MERGE_HEAD**：没有「merge 进行中」的仓库状态，也就无从 `--abort`/`--continue`；
- 唯一副作用：冲突前已成功行级合并的文件会先写 blob 对象（不可达对象，无害）。

P110 的契约（Round 5 注释仍保留在 [code_vcs.h:46-52](../../src/code/code_vcs.h)；P113 在其后新增
「可恢复中间态」段落 [:59-71](../../src/code/code_vcs.h)）：「A conflict writes no commit and no ref:
the work tree and .code/index keep ours (no conflict markers) and the command exits 1」；P110 时的
「Not implemented」列表含「conflict stage 1/2/3 entries in the index」，P113 后更新为
[:67-71](../../src/code/code_vcs.h)（`status` 不消费冲突态、无 UU/AA/DU/UD、无 `--continue`、
无 diff3 base 段）。P110 文档见 [107-p110-merge.md](107-p110-merge.md) §2.4/§5 #2。

P110 这样做的代价（[107-p110-merge.md](107-p110-merge.md) §2.4）：**用户拿不到 git 式中间态**——
无法在冲突文件里看到两侧内容、无法用 `ls-files --stage` 检查 base/ours/theirs、无法 `--abort`
回滚一次写了一半的合并；只能自己决定保留哪一侧，再重新 merge。

### 1.2 P112：index v2 只读，stage 能读不能写

P112 新增独立 worker `Ccode_vcs_index`（[code_vcs_index.h](../../src/code/code_vcs_index.h) /
[code_vcs_index.cpp](../../src/code/code_vcs_index.cpp)），实现 git DIRC v2/v3 **只读**解析：

- `read_index()`（[code_vcs_index.cpp:901](../../src/code/code_vcs_index.cpp)）——二进制 `DIRC`
  或文本 L1 回退，`source="git"|"text"`；
- `read_binary_index()`——SHA-1/SHA-256 宽度自适应（先 32B、再 20B，靠 32B/20B 尾哈希判定）、
  trailer 校验、扩展段跳过、v4 拒绝；
- 条目结构 `code_vcs_index_entry { path; oid; mode; stage; }`（[code_vcs_index.h:25-31](../../src/code/code_vcs_index.h)），
  **stage 只解析并输出**（`ls-files --stage`），没有写侧：`read_text_index`（[:849](../../src/code/code_vcs_index.cpp)）
  给文本条目固定 `mode=0100644`、`stage=0`；
- [code_vcs_index.h:46-47](../../src/code/code_vcs_index.h) 明写 missing behavior：「no index writing,
  no version 4, no split index ...」；P112 文档 [109-p112-index-v2.md](109-p112-index-v2.md) §7 #1
  把「index 写 v2（写侧主线）」列为下一轮建议。

所以 P113 之前：**stage 能读、不能写**——merge 冲突没有冲突条目可写；`merge` 冲突路径也没有
「把 L1 文本 index 变成 stage 版」的编码器。

### 1.3 P113 要补的一块：冲突从「失败」变成「中间态」

git 把冲突当成**中间态**而不是失败（[03-commands.md](../../ai/kb/git-research/03-commands.md) §「冲突不是
“失败”而是“中间态”」）：merge 冲突时 index 留 stage 1/2/3、留下状态文件（`MERGE_HEAD`），此时
`status` 用 `U*` 表示、`commit` 被拒绝（除非冲突已解决），另提供 `--abort`/`--continue`。P113 取
其中**最小、可验证、可回退**的一块：

| 能力 | P110 现状 | P113 |
| --- | --- | --- |
| 工作区冲突标记 | 无 | 默认写 2-way 标记（ours/`=======`/target），`--no-markers` 回退无标记 |
| index 冲突态 | 无 | 冲突时写 DIRC v2 stage 1/2/3（base/ours/theirs），干净路径 stage 0 |
| merge 进行中标记 | 无 | `.code/MERGE_HEAD` = 目标 commit oid |
| 回滚 | 无 | `merge --abort` 恢复 HEAD 工作区/index 并清 MERGE_HEAD |
| 继续 | 无 | `merge --continue` 只报「未实现，请用 --abort」（诚实占位） |
| 旧整单拒绝 | 默认 | `--no-markers` 保持（smoke 兼容） |
| stdout 契约 | `vcs_merge_conflict`/`vcs_merge=failed` | 冲突时**不变**（只新增 abort 行） |

P113 完成后，`vcs` 子命令仍是 17 个、动作表不动；`code_vcs.cpp` 继续承担命令层，index 写侧
落在 P112 的 `Ccode_vcs_index` 上（这是 P112 铺垫的直接收益，也是 104 §5.2 拆 worker 路线的中间步）。

### 1.4 范围与非目标

| 做（P113） | 不做（P114+，见 §7） |
| --- | --- |
| 默认冲突写工作区标记（2-way，ours/target 标签，只包冲突 hunk） | diff3 的 `||||||| base` 段、zdiff3、`merge.conflictStyle` 配置 |
| 冲突时 `.code/index` 写 DIRC v2 stage 1=base/2=ours/3=theirs（只写存在的侧） | index v2 **通用**写侧（`save_index` 自动 v2、`index --upgrade`、`--debug-index`、`.git/index` 布局） |
| `.code/MERGE_HEAD`（目标 oid + LF）；clean merge/ff/abort 时清理 | `MERGE_MSG`/`MERGE_MODE`/`ORIG_HEAD`；冲突解决后 `commit` 自动收尾 |
| `merge --abort` 恢复 HEAD 工作区 + L1 index + 删 MERGE_HEAD | `merge --continue` 真实现；`status --porcelain` 的 `UU/AA/DU/UD`；`add` 解决冲突后清 stage |
| `merge --no-markers`（P110 整单拒绝兼容） | 三方 merge driver、`-X ours/theirs`、`--strategy`、`.gitattributes` |
| `merge --continue` 诚实占位（`vcs_error:` + exit 1） | CRLF/EOL 归一化；二进制三方合并 |
| help 两行 + 常量/usage 更新；既有 smoke 533 + 新增 6 = 539 | 动作表/枚举/壳类改动；SQL/数据库改动；remote 族 |

---

## 2. 设计

> 实现轮（conflict-worker）契约 = 本节基准；**函数名/行号/最终措辞以落地代码为准**。
> P113 只改 4 个已存在文件：`src/code/code_vcs.h`、`src/code/code_vcs.cpp`、
> `src/code/code_vcs_index.h`、`src/code/code_vcs_index.cpp`；**不新增源文件**（build 源列表仍 30）。

### 2.1 文件、类、依赖

**修改点（实现轮写域）**：

```text
src/code/code_vcs.h            + P113 新 public helper 声明（已落地）：
                                 merge_conflict_state(base_files, ours_files, theirs_files,
                                   clean_files, conflicts, target_oid, target)  // [code_vcs.h:146-151]
                                 merge_abort() / merge_continue()                // [code_vcs.h:152-153]
                               + Round 5 注释 + P113 注释 + Not implemented 更新
                               + cmd_merge 参数扩展（--abort/--continue/--no-markers）
src/code/code_vcs.cpp          + cmd_merge 分支（abort/continue/默认冲突写侧/--no-markers）
                               + 冲突 hunk 输出（markers，复用 P110 的 LCS/锚点分段）
                               + merge state：CODE_VCS_MERGE_HEAD_FILE + MERGE_HEAD 读写/删除
                               + load_index 升级（DIRC v2 → 只取 stage 0）
                               + help 两行 + usage 宏扩展（[code_vcs.cpp:28] 已更新）
src/code/code_vcs_index.h      + 写侧方法声明（已落地）：
                                 build_binary_index(entries, data)          // 序列化 DIRC v2
                                 save_binary_index(path, entries)          // .lock + rename 落盘
                               + 头注释改为「读写双向 + 写侧范围」         // [code_vcs_index.h:46-52]
src/code/code_vcs_index.cpp    + DIRC v2 序列化（oid 宽度由 entry 决定：32B sha256 / 20B sha1、
                                 stat 全零 + mode、stage flags、8 字节对齐、尾哈希）
                               + 复用 P112 自带 SHA-256（code_vcs_index_sha256，[:444]）
```

**类与依赖不变**：`Ccode_vcs : public Object`（命令层，唯一实现 `run()`/`cmd_*`）、
`Ccode_vcs_index : public Object`（index codec worker，不实现 `deal_cmd`/不进动作表）、
`Ccode_vcs_odb`/`Ccode_vcs_refs` 不动。`Ccode_vcs` 已持有值成员 `index`（[code_vcs.h:71](../../src/code/code_vcs.h)），
P113 直接调用其新写方法，不需要新成员。

**可复用的既有 helper**（不要重复造轮子）：

| 用途 | 既有函数（P112 快照行号） |
| --- | --- |
| 合并结果落盘/删文件/写 index | `materialize_files`（[code_vcs.cpp:2205](../../src/code/code_vcs.cpp)）→ `write_worktree_file`（[:2156](../../src/code/code_vcs.cpp)）+ `save_index`（[:862](../../src/code/code_vcs.cpp)） |
| 脏检查 | `checkout_dirty`（[:2113](../../src/code/code_vcs.cpp)） |
| HEAD 树 | `Ccode_vcs_refs::head_tree_files`（[code_vcs_refs.cpp:467](../../src/code/code_vcs_refs.cpp)）、`read_head`（[:129](../../src/code/code_vcs_refs.cpp)） |
| commit/blob 读写 | `Ccode_vcs_odb::read_blob_payload`/`write_object`/`read_commit_files`（[code_vcs_odb.h](../../src/code/code_vcs_odb.h)） |
| 行级三方合并 | `code_vcs_merge3`（[:263](../../src/code/code_vcs.cpp)）、`code_vcs_merge_segment`（[:237](../../src/code/code_vcs.cpp)）、`code_vcs_lcs_match`（[:153](../../src/code/code_vcs.cpp)）、`code_vcs_split_text_lines` |
| 原子写 | `code_vcs_write_file_locked`（`code_vcs_odb.cpp`，同目录 `.lock` + fsync + rename） |
| index 二进制读写 | P112 `read_binary_index`/`read_index`（[code_vcs_index.cpp:901](../../src/code/code_vcs_index.cpp)）、自带 SHA-1/SHA-256 |

### 2.2 命令语法与参数解析

```text
code_cli.exe vcs merge <branch-or-oid> [--ff-only] [--no-ff] [-m <message>] [--no-markers]
code_cli.exe vcs merge --abort
code_cli.exe vcs merge --continue
```

- usage 宏（P113 实现快照，[code_vcs.cpp:28](../../src/code/code_vcs.cpp)）：
  `usage: merge <branch-or-oid> [--ff-only] [--no-ff] [-m <message>] [--no-markers] | merge --abort | merge --continue`
  （三条形态共用一个 usage 字符串；P113 实现快照已确认）。

- `--abort`/`--continue` 是**独占模式**：`--abort` 与 `--continue` 同时出现 →
  `vcs_error: options --abort and --continue are mutually exclusive`；再带 target/`-m`/`--ff-only`/
  `--no-ff`/`--no-markers` → `vcs_error:` + 统一 usage 行（P113 实现快照，
  [code_vcs.cpp:27-28](../../src/code/code_vcs.cpp)：
  `usage: merge <branch-or-oid> [--ff-only] [--no-ff] [-m <message>] [--no-markers] | merge --abort | merge --continue`）、
  exit 1。
- 解析顺序（实现快照 [code_vcs.cpp:3249-3314](../../src/code/code_vcs.cpp)）：先收集三个布尔
  （`no_markers`/`abort_mode`/`continue_mode`）→ 独占校验 → `find_repo()` → abort/continue 直接
  `return merge_abort()/merge_continue()`；因此**非仓库**里 `merge --abort` 先报
  `vcs_error: not a repository (no .code directory from <cwd>)`，进仓库后才判 `no merge in progress`。
- `--no-markers` 可与 `--ff-only`/`--no-ff`/`-m` 组合；只影响**冲突写侧**，不影响类型判定/成功行。
- 其余参数解析规则沿用 P110：恰好 1 个 target；`-m`/`--message` 缺值 → usage；未知 `-` 选项 →
  `vcs_error: unknown option: <opt>`、exit 1；`--ff-only` 与 `--no-ff` 互斥。
- **类型判定/write 顺序在前置阶段完全不变**：up-to-date / fast-forward / 真三方 merge 的成功路径
  输出与写序与 P110 逐字节一致（§2.10）。新增逻辑只插在「真三方合并结果含冲突」这一支路上。

### 2.3 冲突处理总流程

```text
cmd_merge(target, ff_only, no_ff, no_markers, abort, continue):
  0. 解析参数（§2.2）→ 独占校验 → find_repo()
     abort_mode -> return merge_abort()；continue_mode -> return merge_continue()
  1. read_head()；resolve_commit(target)                        // 与 P110 相同
  2. collect_ancestors() 两侧 → 类型判定
       up-to-date   -> 输出 `vcs_merge=ok type=up-to-date`，return 0   // 不写任何东西
       fast-forward -> 走 P110 checkout kernel；ref 更新后清 MERGE_HEAD；return 0
       --ff-only 不可快进 -> vcs_error，return 1
  3. find_merge_base() + read base/ours/theirs 文件表；merge_files() 收集 conflicts
     （result_files 此时只含「干净解决」的路径，冲突路径被剔出）
  4. conflicts 为空 -> 与 P110 完全相同的合并提交/写序；ref 更新后
     `code_vcs_merge_clear_head()`（清理可能残留的 MERGE_HEAD）；return 0
  5. conflicts 非空：
     if (--no-markers)：
        for path in conflicts: printf("vcs_merge_conflict %s\n", path)
        printf("vcs_merge=failed conflicts=%u\n", N)
        return 1                                    // 不写工作区/index/ref/MERGE_HEAD
     else（默认）-> merge_conflict_state(base, ours, theirs, result_files, conflicts,
                                          target_oid, target)：              // 返回 1
        a. clean 路径：filter .code 内部路径 → 读 blob → 写工作区 + stage 0 index 条目
        b. 冲突路径：ours/theirs 都存在时——
             文本（无 NUL）-> code_vcs_merge_markers 生成 2-way 标记内容；
                            若行引擎认为其实可干净合并（空侧 add/add 等）-> 整文件标记兜底
             二进制       -> 工作区保留 ours payload（不写标记）
           delete/modify（只有一侧存在）-> 工作区写存在侧 payload（不写标记）
           每侧存在则写 stage 1(base)/2(ours)/3(theirs)，mode 0100644
        c. 写工作区文件（按 path 排序，`write_worktree_file`）→ 删除「ours 有、结果没有」的 cleaned
           删除路径
        d. `.code/index` 写 DIRC v2（clean stage 0 + 冲突 stage 1/2/3，`save_binary_index`）
        e. `.code/MERGE_HEAD` 写目标 commit oid + '\n'（`code_vcs_merge_write_head`）
        f. stdout：同 P110 冲突行（`vcs_merge_conflict` 每路径 + `vcs_merge=failed conflicts=N`）
        g. return 1
```

关键设计点：

1. **冲突文件内容不写 blob 对象**（与 git 一致）：标记内容只落工作区，不进对象库；index 里冲突路径
   引用的是 base/ours/theirs 的 blob oid（已存在），不是标记内容。因此 `cat-file -p` 能拿到三侧
   原始内容，工作区看到的是带标记的合成内容（标记内容不进对象库也是「abort 只依赖 HEAD」的前提）。
2. **干净路径照常写对象**：`merge_files` 已把非冲突路径的行级合并结果写成 blob（P110 行为），
   `merge_conflict_state` 只是把它们从对象库读出写到工作区并加 stage 0（与 git「冲突时也把能合并的
   改动落盘」一致），所以冲突后 `vcs status` 只剩冲突路径的异常（§6 #5）。
3. **写序（崩溃窗口最小化）**：工作区（clean 路径 + 冲突标记文件）→ `.code/index` v2 →
   `.code/MERGE_HEAD` → stdout。崩溃在任一中间点：HEAD/ref 未动，工作区可能半旧半新，重跑 merge
   会被脏检查拒绝；有 MERGE_HEAD 时可用 `--abort` 恢复；没有 MERGE_HEAD 时按 §6 #9 的窗口处理。
4. **`--no-markers` 分支必须在任何写操作之前返回**：保持 P110 的「冲突时工作区/index/ref/reflog
   与执行前逐字节一致」契约（只有不可达 blob 例外）。
5. **冲突行输出时机**：`merge_conflict_state` 先写中间态，最后才打冲突行（与 git 一致：状态落盘
   成功才报告冲突；写失败则 `vcs_error:` + exit 1，不打印冲突行）。
6. **成功 merge 清理残留 MERGE_HEAD**：clean/ff 成功路径在 ref 更新之后调用
   `code_vcs_merge_clear_head()`（[:3404](../../src/code/code_vcs.cpp)），保证「成功 merge 后没有
   中间态」；`--no-markers` 不写也不清。

### 2.4 冲突标记字节格式（工作区）

**格式（逐字节，`\n` = 0x0A）**：

```text
<<<<<<< ours\n
<ours 侧 hunk 内容>          // 每行原文 + '\n'（保持原字节，不做 CRLF 归一化）
=======\n
<theirs 侧 hunk 内容>        // 每行原文 + '\n'
>>>>>>> <target>\n
```

规则：

1. **标签字面量固定**：第一行 `<<<<<<< ours`（7 个 `<` + 空格 + `ours`）；分隔行 `=======`（7 个 `=`）；
   末行 `>>>>>>> <target>`（7 个 `>` + 空格 + 命令行 target 原文）。target 不 trim、不加引号、不补
   `refs/heads/` 前缀、不缩短 oid；例如 `>>>>>>> feat`、`>>>>>>> refs/heads/feat`、`>>>>>>> 64hex`。
2. **只包冲突 hunk**：非冲突 hunk 输出正常三方合并结果（与 P110 的 clean 合并一致）；同一文件可以
   有多个 marker 块，每个块三行标记。
3. **hunk 分组 = git xdiff 移植**（实现快照：`code_vcs_merge_records`，[:582](../../src/code/code_vcs.cpp)）：
   P113 的标记输出不直接用 P110 的「锚点分段」，而是移植 git `xdl_do_merge` 的
   **XDL_MERGE_ZEALOUS 级别**（`git merge` 使用的级别）：base 上重叠的改动合并为一个 region，
   冲突 region 先用两侧 diff 细化（`code_vcs_merge_refine_regions`），两个冲突块之间只隔
   **≤3 行**非冲突内容时合并成一个 marker 块（`CODE_VCS_MERGE_SIMPLIFY_GAP`=3，
   [code_vcs.cpp:33](../../src/code/code_vcs.cpp) / `code_vcs_merge_simplify_regions` [:558](../../src/code/code_vcs.cpp)）；
   `git merge-file` 的 ZEALOUS_ALNUM 额外规则**不复刻**（§3.2 对拍注意）。P110 的 clean 合并路径
   仍用原 `code_vcs_merge3`，输出不变（两条引擎只在「冲突写标记」这一支路分叉）。
4. **行尾**：标记行固定 LF。实现不做 CRLF 检测/归一化：含 `\r` 的内容行保留 `\r`，同一文件里
   标记行（LF）与内容行（`\r\n`）会混排；**CRLF 文件与 git 不完全一致**（git merge-file 实测
   标记行也写 CRLF，§3.2），列入 §6 #4。
5. **无尾换行文件**：`code_vcs_merge_copy` 模拟 git `xdl_recs_copy(add_nl=1)`——冲突 hunk 的内容
   行按行补 `\n`，若最后一个 hunk 是冲突块，文件以 `>>>>>>> <target>\n` 结束（尾换行被标记行
   强制补齐）；若冲突块之后还有干净尾部，则尾部沿用 P110 `merge3` 的尾换行约定（源文件无尾换行
   时结果也不带尾换行）。本文实测 git merge-file 同规则（§3.2）。
6. **二进制冲突**（base/ours/theirs 任一 payload 前 8000 字节含 NUL）：**不写标记**；ours/theirs
   都在时工作区保留 **ours** payload（git 同款，[:3063](../../src/code/code_vcs.cpp)）；index 仍写
   存在的 stage 1/2/3。
7. **delete/modify 冲突**（一侧缺失）：**不写标记**；工作区写存在侧内容（git 同款），index 写
   存在的 stage（缺哪侧不写哪侧）。
8. **add/add 冲突**（无 base）：直接 2-way 标记（无 `|||||||` base 段）；index 写 stage 2/3，
   不写 stage 1。若行引擎对「空侧 add/add」判成可干净合并（git 自身也会 auto-merge 这种情形，但
   P110 的文件级判定已把它算冲突），`code_vcs_merge_markers` 返回 1，此时走
   `code_vcs_merge_whole_markers` 的**整文件 2-way 标记兜底**（[:699](../../src/code/code_vcs.cpp)）
   ——我们比 git 保守：仍报冲突并给出整文件标记，而不是自动合并。
9. **大小/条数上限**：沿用 P110/P112 的 64 MiB 单文件、`CODE_VCS_MAX_FILE`、20,000 行/侧、
   DP 4,000,000 格上限；标记内容超 64 MiB → `vcs_error: conflict marker file too large: <path>`、
   exit 1（[:3072](../../src/code/code_vcs.cpp)）；`.code` 内部路径出现在冲突表 →
   `vcs_error: invalid merge path: <path>`（[:3037](../../src/code/code_vcs.cpp)）。
10. **标记引擎与 P110 clean 合并的关系**：`merge_files`（P110）决定「是否冲突/干净结果」，P113
   只在冲突文件上再跑 xdiff 移植引擎生成标记；因此同一对分支的 **clean 合并结果**与 P110 逐字节
    一致，marker 文件的 hunk 划分则向 git 靠拢（§3）。

### 2.5 index stage 1/2/3 + MERGE_HEAD（冲突中间态）

#### 2.5.1 `.code/index` 的 DIRC v2 字节布局

冲突时把 `.code/index` 从 L1 文本 `<oid> <path>\n` 重写为 git DIRC v2（以 SHA-256 仓库为例；写侧
按首条 entry 的 oid 文本宽度自适应：40 hex → SHA-1/20B，64 hex → SHA-256/32B）：

```text
header  := "DIRC" u32be version=2 u32be entry_count
entry   := stat(40B, 全 0) | oid(32B raw sha256) | flags(u16be) | path | NUL pad
  stat  := ctime_sec|ctime_nsec|mtime_sec|mtime_nsec|dev|ino|mode|uid|gid|size  // 10 × u32be
  mode  := 0x000081A4 (0100644)
  flags := (stage & 3) << 12 | name_len   // name_len = path 字节数（<0xFFF；否则 0xFFF 哨兵）
  path  := 仓库相对路径，'/' 分隔，无前导 '/'，逐段非空/非 "."/".."
  pad   := 先补 1 个 NUL，再补 NUL 使 (74 + path_len + 1 + pad) 为 8 的倍数
trailer := SHA-256(header + entries)     // 32B，覆盖 trailer 之前全部字节
entry 排序 := path 字节序升序，同 path 再按 stage 升序（与 git 一致）
```

- `entry` 固定头 = 40（stat）+ 32（sha256 oid）+ 2（flags）= **74B**（SHA-1 为 62B）；写侧宽度由
  首条 entry 的 oid 文本决定（空 entries 缺省 SHA-256），我们对象库是 SHA-256 → 实际写 32B 布局。
- **stat 全零**：P112 读取器只跳过 stat、不校验；git 2.x 接受全零 stat（P0 已实测，P112 §7 #1
  同款前提）。**mode 必须合法**（0 会触发 git BUG），统一 `0100644`（stat 的第 7 个 u32，offset 24）。
- **不写扩展段**：`TREE`/`REUC`/`UNTR`/… 一律不写（P112 能读但 P113 不生成）。
- **宽度/尾哈希**：P112 读取器按「先 SHA-256 32B、再 SHA-1 20B」解析，尾哈希对得上即成功；P113
  （SHA-256 对象库）写 32B 布局，`read-tree`/`ls-files` 会报 `source=git`（**目录是 `.code` 也会报
  git**，因为 `source` 表示「二进制 DIRC」，不是「来自 .git」——这是命名边角，§6 #6）。

#### 2.5.2 stage 分配与条目集合

```text
阶段语义（git 同一套）：stage 1 = base，stage 2 = ours(HEAD)，stage 3 = theirs(target)
冲突路径 P：
  base 存在   -> 写 stage 1（base blob oid）
  ours 存在   -> 写 stage 2（HEAD blob oid）
  theirs 存在 -> 写 stage 3（target blob oid）
  缺失的侧不写（add/add 只有 2/3；delete/modify 只有 1/3 或 1/2；both-delete 不是冲突）
干净路径（合并结果里的所有非冲突 path）-> 写 stage 0（合并后的 blob oid）
删除的干净路径 -> 不出现在 index
```

- 条目集合 = 「合并结果表（stage 0）」∪「冲突路径的 stage 1/2/3」；冲突路径**没有 stage 0**（这是
  git 的未合并条目语义；旧命令因此看不到它们，§6 #5）。
- 排序按 `(path 字节序, stage 升序)`；同 path 的 1/2/3 连续。
- **不写 stat cache**：全零 stat 不参与 `status`/`checkout` 快路径（P112/P113 都不使用 stat）。
- **`load_index` 兼容**：`Ccode_vcs::load_index` 读文件前 4 字节；`DIRC` → 走
  `Ccode_vcs_index::read_binary_index`，把 **stage 0 条目**放回 `map<path,oid>`（非 0 stage 忽略），
  出错沿用 `vcs_error:`；非 `DIRC` 走原文本解析（逐字节不变）。因此冲突期间 `status`/`diff`/`commit`/
  `checkout` 不会因为二进制 index 直接报错，但**看不到冲突 stage**。

#### 2.5.3 MERGE_HEAD

```text
路径：<repo_root>/.code/MERGE_HEAD
内容：<target_commit_oid>\n         // 64 位小写 hex + LF，无其它行
```

- **写时机**：默认冲突写侧的最后一步（index v2 落盘之后）：`code_vcs_merge_write_head` →
  `code_vcs_write_file_locked(<repo>/.code/MERGE_HEAD, oid + "\n")`（[:851-854](../../src/code/code_vcs.cpp)）。
- **清理时机**：clean merge（含 `--no-ff`）与 fast-forward 成功后在 ref 更新之后删除
  （`code_vcs_merge_clear_head`，[:857-863](../../src/code/code_vcs.cpp)，缺失文件不报错、删除失败
  只 `code_vcs_warn("can not remove merge state file: ...")`）；`merge --abort` 成功后删除；
  `--no-markers` 不写也不删（保持 P110 的「不写任何东西」）。
- **不写 MERGE_MSG/MERGE_MODE/ORIG_HEAD**：`--continue` 是占位，不需要消息；恢复只依赖 HEAD。
- 存在 MERGE_HEAD 即「merge 进行中」，是 `--abort`/`--continue` 的唯一判据
  （`code_vcs_merge_in_progress` = 文件存在，[:846-849](../../src/code/code_vcs.cpp)）。

#### 2.5.4 index 写方法（`Ccode_vcs_index`，已落地）

- **`build_binary_index(entries, data)`**：把 `std::vector<code_vcs_index_entry>` 序列化为完整
  DIRC v2 字节串（含 trailer），入口先按 `(path, stage)` 排序；oid 宽度由**首条 entry 的 oid 文本**
  决定（40 hex → SHA-1/20B，64 hex → SHA-256/32B；空 entries 缺省 SHA-256），因此同一写侧可服务两种
  仓库宽度（我们的对象库是 SHA-256 → 实际总走 32B 分支）。
- **`save_binary_index(path, entries)`**：`build_binary_index` + `code_vcs_write_file_locked`
  （同目录 `.lock` 独占 + fsync + rename），失败保留旧 index。签名见
  [code_vcs_index.h:73-76](../../src/code/code_vcs_index.h)。
- 条目编码：10×u32 stat（**只有 mode 在 offset 24 非零**，其余全 0）+ raw oid + u16 flags
  （`(stage << 12) | name_len`，path ≥0xFFF 时写 0xFFF 哨兵）+ path + NUL + 8 字节对齐补 0；
  trailer = 同一宽度的 SHA-1/SHA-256（复用 P112 自带实现 `code_vcs_index_sha256`，[:444]）。
- 写前校验（错误都是 `vcs_error: invalid index: <detail>`、exit 1）：`empty index path`、
  `index path too long`、`invalid object name width: <n>`、`invalid object name: <oid>`、
  `unknown file mode: <oct>`（白名单 `0100644/0100755/0120000/0160000`）、
  `invalid merge stage: <n>`（0..3）、`path escapes the repository: <path>`、
  `serialized index too large (max 256 MiB)`。
- 头注释同步：P112 的「no index writing」改为「读写双向 + 写侧范围（v2、stat 全零、无扩展、
  无 v4）」；**不引入 zlib/openssl/第三方依赖**。

### 2.6 `merge --abort`（恢复）

**触发**：`vcs merge --abort`（独占，无 target）。**前置**：`<repo>/.code/MERGE_HEAD` 存在。

```text
merge_abort():                                   // 入口已由 cmd_merge 完成 find_repo()
  1. MERGE_HEAD 不存在 -> vcs_error: no merge in progress，return 1
  2. read_head(head_ref, head_sha)；head_sha 空 -> vcs_error: no commits yet，return 1
  3. head_files = head_tree_files() + code_vcs_filter_tree_files()
  4. index 存在则 read_index(<repo>/.code/index) → old_files：所有条目 path→oid
     （冲突 stage 1/2/3 路径与 clean stage 0 路径都进 old_files，重复 path 后写覆盖）
  5. materialize_files(old_files, head_files)：
       - 写 HEAD 树的全部 tracked 文件（冲突标记被 HEAD 内容覆盖）
       - 删除「old_files 有、HEAD 没有」的合并新增文件
       - save_index(head_files) 写回 L1 文本（恢复普通格式）
  6. code_vcs_merge_clear_head() 删除 MERGE_HEAD（失败只 warn）
  7. printf("vcs_merge_abort=ok, files=%u\n", head_files.size())   // N = HEAD 树文件数
     return 0
```

- **实现快照**：`Ccode_vcs::merge_abort` [code_vcs.cpp:3153-3190](../../src/code/code_vcs.cpp)；
  失败路径：`no merge in progress` / `no commits yet` / 读 HEAD 失败 / 读 index 失败
  （`vcs_error: invalid index: ...`）/ materialize 失败（`vcs_error: ...`），全部 exit 1。
- **untracked 文件保留**：old_files 只含 index 条目（tracked 路径），materialize 不碰未跟踪文件。
- **不做 dirty 拒绝**：abort 的语义就是丢弃冲突中间态（= git `reset --merge` 的简化版）；用户在
  冲突后手工改过的 tracked 内容会被 HEAD 覆盖（§6 #8）。
- **HEAD/ref/reflog 不动**：冲突期间 HEAD 本就未移动，abort 只重置工作区/index，不写 reflog。
- **MERGE_HEAD 内容仅作「进行中」判据**：恢复只依赖 HEAD；文件内容（目标 oid）不被解析校验，
  即使内容损坏也按「存在即进行中」恢复并删除。
- **输出行逐字**：`vcs_merge_abort=ok, files=N`（**逗号**，用户/Lead 要求的原文，**不是**
  `vcs_merge=ok` 风格）；成功 exit 0；错误 `vcs_error: no merge in progress` 等 exit 1。

### 2.7 `merge --no-markers`（P110 兼容）

**语义：完全回到 P110 的整单拒绝。**

- 不写工作区（无标记、无 clean 合并结果落盘）、不写 index、不写 ref/reflog、不写 MERGE_HEAD；
- 但**合并计算阶段**可能已写不可达 blob 对象（P110 同款副作用，无害）；
- stdout 仍逐行 `vcs_merge_conflict <path>` + 汇总 `vcs_merge=failed conflicts=N`、exit 1；
- 可通过 `--no-markers` 与 `--ff-only`/`--no-ff`/`-m` 组合；对无冲突 merge/ff/up-to-date 无影响；
- 存量 smoke 的「冲突 + 冲突后干净状态」断言切到该开关（§5.2），保证 P110 契约仍可回归。

### 2.8 `merge --continue`（诚实占位）

```text
cmd_merge_continue():
  1. find_repo()
  2. MERGE_HEAD 不存在 -> vcs_error: no merge in progress，return 1
  3. MERGE_HEAD 存在   -> vcs_error: merge --continue not implemented (use --abort)，return 1
```

- **不假装续跑**：不检查冲突是否已解决、不校验 index、不写 commit/ref/MERGE_HEAD；只给出可行出路
  （`--abort`）。
- 错误文本逐字（P113 落实现，[code_vcs.cpp:3191-3200](../../src/code/code_vcs.cpp)）：
  `vcs_error: merge --continue not implemented (use --abort)` / `vcs_error: no merge in progress`；
  实现快照已确认，无需再回填。

### 2.9 输出契约（硬约束）

| 情形 | stdout | stderr | 退出码 |
| --- | --- | --- | --- |
| 默认冲突（新中间态） | `vcs_merge_conflict <path>` 每冲突路径一行 + `vcs_merge=failed conflicts=<N>` | 无 | 1 |
| `--no-markers` 冲突 | 同上（逐字节与 P110 相同） | 无 | 1 |
| `--abort` 成功 | `vcs_merge_abort=ok, files=<N>` | 无 | 0 |
| `--abort` 无进行中 merge | — | `vcs_error: no merge in progress` | 1 |
| `--continue` 有 MERGE_HEAD | — | `vcs_error: merge --continue not implemented (use --abort)` | 1 |
| `--continue` 无 MERGE_HEAD | — | `vcs_error: no merge in progress` | 1 |
| `--abort` 与 `--continue` 同时给 | — | `vcs_error: options --abort and --continue are mutually exclusive` | 1 |
| `--abort`/`--continue` 带 target/其它选项 | — | `vcs_error:` + 统一 usage 行（含 `merge --abort`/`--continue`） | 1 |
| 非仓库里 `merge --abort`/`--continue` | — | `vcs_error: not a repository (no .code directory from <cwd>)`（先于 `no merge in progress`） | 1 |
| 未知选项 | — | `vcs_error: unknown option: <opt>`（可选 + usage 行） | 1 |
| clean/ff merge、up-to-date | 与 P110 逐字节相同（`vcs_merge=ok type=...`） | 无 | 0 |
| 其它失败（脏工作区/无关历史/…） | 与 P110 相同 | `vcs_error:` | 1 |

- **冲突不新增 stdout 行**（除 abort 行）：脚本按 `vcs_merge=failed conflicts=N` 解析的旧行为不变；
- **abort 行含逗号**：`vcs_merge_abort=ok, files=N`——按给定原文逐字（不是列表/键值对风格），smoke
  断言必须按字面写；
- 冲突行**先落盘后打印**：写工作区/index/MERGE_HEAD 任一失败都走 `vcs_error:` + exit 1，不打印
  `vcs_merge_conflict`（避免「报告冲突但状态没写成」）。

### 2.10 既有行为零影响

1. **clean/ff/up-to-date merge**：输出行、写序、对象字节、reflog、ref 全部与 P110 相同；唯一新增是
   成功路径顺带清理可能残留的 MERGE_HEAD（正常仓库无残留，删除是幂等的）。
2. **非冲突态的其它命令**：`load_index` 文本路径不变；`save_index` 仍只写 L1 文本；`add`/`commit`/
   `checkout`/`status`/`diff`/`read-tree`/`ls-files` 在**普通仓库**（`.code/index` 为 L1）逐字节不变。
3. **conflict 态的扩展读**：`read-tree`/`ls-files --stage` 能读新写的 v2（P112 已支持），输出
   `source=git` 与 stage 列——这是**追加能力**，只在冲突态出现。
4. **动作表/枚举/壳类不动**：`vcs` 仍是 `BIT20`；`code_action.i` 20 行、`CODE_ACTION_COUNT`=21、
   `action_diff.py` 20/20/20 不变；`Ccode_merge` 等壳类保持空壳。
5. **构建**：不新增 `.cpp`，`build.ps1`/`build_gen.ps1` 源列表仍 30；`Makefile` 通配无需改。
6. **help 追加两行，merge 行加 `--no-markers`**（不删旧行；实现快照
   [code_vcs.cpp:968-970](../../src/code/code_vcs.cpp)，逐字节）：

```text
  merge <branch|oid> [--ff-only] [--no-ff] [-m <msg>] [--no-markers]  fast-forward or three-way merge
  merge --abort           restore the HEAD tree into work tree/index and drop MERGE_HEAD
  merge --continue        not implemented yet (use --abort)
```

7. **头文件注释**：`code_vcs.h` 新增 P113 段（[:59-71](../../src/code/code_vcs.h)）与
   「Not implemented」更新（[:67-71](../../src/code/code_vcs.h)：`status` 不消费冲突态、无 UU/AA/DU/UD、
   `--continue` 只有占位、无 diff3 base 段）；`code_vcs_index.h` 的 missing behavior 改为读写范围
   （[:46-52](../../src/code/code_vcs_index.h)）。
8. **smoke**：既有 533 条中只有 P110 的 `vcs merge conflict` **调用**追加 `--no-markers`（断言文本与
   条数不变，`vcs merge clean state` 继续成立）；其余 vcs/非 vcs 断言不动，再追加 6 条（§5.2）。
9. **文本 index 读取面不变**：`load_index` 只在文件头是 `DIRC` 时改走二进制解析，其余逐字节沿用；
   非冲突仓库的任何命令行为不受影响（`add`/`commit` 冲突态下的行为见 §6 #5，是 P113 的已知边界，
   不是回归：它们读到的就是 stage 0 集合）。

### 2.11 实现落点（P113 实现快照，行号以函数名为准）

| 改动 | 位置（P113 实现快照，行号以函数名为准） | 说明 |
| --- | --- | --- |
| merge 参数/分支 | `cmd_merge`（P113 快照 [:3219](../../src/code/code_vcs.cpp)） | `--abort`/`--continue`/`--no-markers` 解析与路由（abort/continue 在 `find_repo()` 后直接分流）；默认冲突写侧 |
| abort/continue | `Ccode_vcs::merge_abort()` [:3159](../../src/code/code_vcs.cpp) / `merge_continue()` [:3199](../../src/code/code_vcs.cpp)（声明 [code_vcs.h:152-153](../../src/code/code_vcs.h)） | MERGE_HEAD 判据、materialize、输出行 |
| merge state | `CODE_VCS_MERGE_HEAD_FILE`（[:32](../../src/code/code_vcs.cpp)）、`code_vcs_merge_head_path`/`in_progress`/`write_head`/`clear_head`（[:847-869](../../src/code/code_vcs.cpp)）+ `merge_conflict_state(...)`（[:2995](../../src/code/code_vcs.cpp)） | `<repo>/.code/MERGE_HEAD` 读写删、markers+stage+clean 落盘 |
| 冲突标记引擎 | `code_vcs_merge_records`（[:582](../../src/code/code_vcs.cpp)，git xdl_do_merge 移植）+ `code_vcs_merge_refine_regions` [:502](../../src/code/code_vcs.cpp) + `code_vcs_merge_simplify_regions` [:558](../../src/code/code_vcs.cpp) + `code_vcs_merge_markers` [:726](../../src/code/code_vcs.cpp) + `code_vcs_merge_whole_markers` [:699](../../src/code/code_vcs.cpp) | 2-way 标记、冲突分组/细化/间隔合并、二进制/delete-modify/add/add 分支 |
| index v2 写 | `Ccode_vcs_index::build_binary_index` / `save_binary_index`（[code_vcs_index.h:73-76](../../src/code/code_vcs_index.h)，已落地） | DIRC v2 + stage flags + 尾哈希 + .lock 落盘 |
| index 读兼容 | `Ccode_vcs::load_index`（[:1263](../../src/code/code_vcs.cpp)） | `DIRC` → `read_binary_index` → 只取 stage 0 |
| help/usage | `cmd_help`（[:954](../../src/code/code_vcs.cpp)）、`CODE_VCS_MERGE_USAGE`（[:27-28](../../src/code/code_vcs.cpp)） | +2 行、merge 行加 `--no-markers`、usage 含 abort/continue |
| 常量 | `CODE_VCS_MERGE_USAGE`、`CODE_VCS_MERGE_HEAD_FILE`、`CODE_VCS_MERGE_SIMPLIFY_GAP`=3（[:33](../../src/code/code_vcs.cpp)） | 路径/标签字面量/冲突间隔阈值 |
| smoke | [smoke.ps1](../../ai/code-package/validation/smoke.ps1) 末尾 vcs 段 | 旧冲突断言加 `--no-markers`；+6 条（§5.2） |
| capability | [capability.json](../../ai/code-package/validation/capability.json) `vcs-object-store` | note 追加 `; P113 diff3 conflicts`，条目 35 不变 |
| 头注释 | [code_vcs.h](../../src/code/code_vcs.h) Round 5/Not implemented、[code_vcs_index.h](../../src/code/code_vcs_index.h) 读写范围 | 冲突中间态 + 写侧范围更新（已落地） |

**P113 实现快照（已落地，2026-12-01 02:41）**：`code_vcs.cpp` **3,549 行**、`code_vcs.h` **185 行**、
`code_vcs_index.cpp` **1,115 行**、`code_vcs_index.h` **82 行**；实现轮自测 **121/121**（§5.3），
官方门禁数字待 Lead 回填（`<!-- LEAD: build/smoke/oracle 正式结果 -->`）。

---

## 3. 标记字节格式与对拍方法

**目标**：证明两件事——(a) 工作区冲突标记字节与 git 同场景一致（标签归一后逐字节）；(b) 冲突态
index 的 stage 1/2/3 条目与 git 的未合并 index 逐行一致（mode/oid/stage/path）。

### 3.1 字节格式（形式化 + 实测基准）

```text
conflicted_file := (clean_lines | conflict_block)*
conflict_block  := "<<<<<<< ours\n" ours_lines "=======\n" theirs_lines ">>>>>>> " target "\n"
ours_lines / theirs_lines := 源侧行内容逐行 + '\n'（保持原字节；CRLF 的 '\r' 留在内容里）
target          := 命令行 target 原文（短分支名 / refs/heads/name / 64 hex）
```

本文实测基准（git 2.45.2，临时目录、隔离 `GIT_CONFIG_GLOBAL/SYSTEM`、`core.autocrlf=false`；
2026-12-01）：

```text
# base=A\nB\nC\n  ours=A\nours\nC\n  theirs=A\ntheirs\nC\n
git merge-file -p -L ours -L base -L feat ours base theirs   # exit 1
A\n<<<<<<< ours\nours\n=======\ntheirs\n>>>>>>> feat\nC\n
```

| 场景 | 实测字节结论（git merge-file） |
| --- | --- |
| 单冲突、有尾换行 | 上述 50B：`41 0a 3c*7 20 "ours" 0a "ours" 0a 3d*7 0a "theirs" 0a 3e*7 20 "feat" 0a 43 0a` |
| 冲突块在文件末尾（无尾换行源） | 以 `>>>>>>> feat\n` 结束（标记行强制 LF 收尾，49B 与有尾换行时相同） |
| 冲突块后有干净尾部（无尾换行源） | 尾部干净行不带尾换行（`...>>>>>>> feat\nC`，最后 `43`） |
| 冲突块间隔 2 行 / 3 行干净内容 | 合并成**一个** marker 块（干净行两侧各一份） |
| 冲突块间隔 4 行干净内容 | 保留**两个**独立 marker 块 |
| add/add（base 为空） | 2-way 标记，无 `|||||||` 段：`<<<<<<< ours\nours-new\n=======\ntheirs-new\n>>>>>>> feat\n` |
| CRLF 输入 | git 连标记行也用 `\r\n`（本轮不跟随，§6 #4，对拍只用 LF fixture） |
| `git merge-file --diff3` | 多出 `||||||| base\n` + base hunk 段（本轮**不输出**，§6 #2） |

**我们的格式 = 上表 2-way 规格**，与 git 的唯一差异是 CRLF 标记行与（本轮不输出的）diff3 base 段；
对拍时只用 LF fixture 并固定 target 字面量。另需注意：P113 标记引擎是 **git `xdl_do_merge` 的
XDL_MERGE_ZEALOUS 移植**（§2.4 规则 3），与 `git merge` 同级；`git merge-file` 带 ZEALOUS_ALNUM
额外规则（实现注释明确「intentionally not applied」，[code_vcs.cpp:552-554](../../src/code/code_vcs.cpp)），
个别 hunk 划分可能与 merge-file 不同——**逐字节对拍只用简单 fixture**（单冲突/add-add/间隔 ≥4 行），
复杂 fixture 只比较标记结构（标记行存在、无 `|||||||`、无残留冲突标记）。

### 3.2 对拍方法

**环境隔离（PowerShell，git 缺失时 skipped）**：

```powershell
$root = Join-Path $env:TEMP ('vcs_merge_oracle_' + [guid]::NewGuid().ToString('N').Substring(0,8))
New-Item -ItemType Directory -Path $root | Out-Null
$env:GIT_CONFIG_GLOBAL = Join-Path $root 'gitconfig'
$env:GIT_CONFIG_SYSTEM = Join-Path $root 'gitsystem'
$env:LC_ALL = 'C'; $env:LANG = 'C'
# 每个 git 调用：git -c core.autocrlf=false -c core.filemode=false --no-pager ...
# git.exe：PATH 或 C:\Program Files\Git\cmd\git.exe（本机 2.45.2）
```

**A. 标记字节对拍（首选：同三份 blob payload，隔离 merge 算法差异）**

```powershell
# 1) 用我们的对象库导出三侧原始 payload（ASCII、LF、无 CRLF）
#    注意：用 cmd 的重定向保留原始字节；PowerShell 的 '>' 会按 UTF-16/格式化重编码，不能用
cmd /c "code_cli.exe vcs cat-file -p <base_oid>   > base.txt"
cmd /c "code_cli.exe vcs cat-file -p <ours_oid>   > ours.txt"
cmd /c "code_cli.exe vcs cat-file -p <theirs_oid> > theirs.txt"
# 2) git 直接按同样三份文件生成标记（in-place 写文件后按字节比较）
Copy-Item ours.txt out.txt -Force
& $git merge-file -L ours -L base -L <target> out.txt base.txt theirs.txt   # exit 1
# 3) 与我们冲突后的工作区文件逐字节比较
$gitBytes = [IO.File]::ReadAllBytes((Join-Path $root 'out.txt'))
$ourBytes = [IO.File]::ReadAllBytes((Join-Path $pwd 'a.txt'))
if ([Convert]::ToBase64String($gitBytes) -ne [Convert]::ToBase64String($ourBytes)) { fail }
```

- 固定 target 字面量（如分支名 `feat`），则我们的第三行 `>>>>>>> feat` 与 `-L feat` 完全同字节；
- **多 hunk 用例**要覆盖「间隔 ≤3 行合并 / ≥4 行分开」两种（§3.1 实测）；
- **add/add** 用空 base 文件；**无尾换行**用 `[IO.File]::WriteAllBytes` 构造（避免 PowerShell 加换行）；
- 二进制冲突/delete-modify **不比对标记**（本来就不写），只比对工作区保留侧内容与 index stage；
- **只在简单 fixture 上做逐字节**：`git merge-file` 的 ZEALOUS_ALNUM 规则与实现（ZEALOUS 移植）
  不同，复杂 hunk 划分可能不一致；逐字节用例固定为「单冲突 / add-add / 两冲突间隔 4 行」。

**B. 同场景 `git merge` 对拍（归一化标签）**

```powershell
# 在 SHA-256 仓库里构造同样分叉并 merge，git 的标记标签是 HEAD/<branch>
git init --object-format=sha256 gitrepo; cd gitrepo
# ... 同内容提交、branch feat、master 改 ours 侧 ...
git checkout master; git merge feat        # 冲突，工作区出现标记
# 我们的标记：<<<<<<< ours ... >>>>>> feat
# git 的标记：<<<<<<< HEAD ... >>>>>> feat
# 归一化：git 内容 replace('<<<<<<< HEAD', '<<<<<<< ours') 后逐字节比较
```

- 两边 hunk 划分一致时（**实现是 git xdl_do_merge 的 ZEALOUS 移植，与 `git merge` 同级**，
  简单场景应一致）才做**逐字节**比较；hunk 划分受两套合并算法影响，差异用例只比较「标记行在、
  无 `|||||||`、工作区无残留冲突标记」的结构；
- 本方法主要验证「真实 git merge 的标记形态 = `<<<<<<< <ours-label>`/`=======`/`>>>>>>> <target>`」，
  且是本轮**首选** oracle（`git merge-file` 只做简单 fixture 的字节补充）。

**C. index stage 对拍（同场景 SHA-256 仓库）**

```powershell
git init --object-format=sha256 gitrepo
# 同样 base/ours/theirs 内容与提交；git merge feat（冲突）
git ls-files --stage
# 100644 <blob-oid-64hex> 1 a.txt
# 100644 <blob-oid-64hex> 2 a.txt
# 100644 <blob-oid-64hex> 3 a.txt
code_cli.exe vcs ls-files --stage        # 在 .code 仓库同场景冲突后
# 归一化：git 明细行 TAB→空格；两侧都去掉固定前缀后逐行比较
```

- **blob oid 同源**：我们的 blob 对象名 = SHA-256(`"blob <size>\0<payload>"`)，与 git SHA-256
  仓库的对象名算法一致（P107 `vcs_oracle.ps1` 已证）；所以同内容同 oid，stage 行可直接对拍；
- 比较四元组 `mode oid stage path`；**不比** stat 字节（我们全零）、index 原始字节、扩展段；
- 顺序：双方都按 `(path 字节序, stage 升序)`；先按原顺序比较，再允许排序后兜底；
- 断言 `vcs_ls_files=ok files=N` 与 git 条目数相等；再断言 `vcs read-tree` 的
  `vcs_read_tree=ok entries=N source=git`（冲突态下 `.code/index` 是 DIRC，source 报 git，§6 #6）。

**C2. 反向 oracle（更强：git 读我们的 index）**

```powershell
# 冲突后：把我们的二进制 index 拷进干净的 git sha256 仓库，让 git 自己解析
git init --object-format=sha256 gitcheck
Copy-Item .code\index gitcheck\.git\index -Force
git -C gitcheck ls-files --stage
# 与「同场景 git 自己 merge 冲突后的 git ls-files --stage」逐行比较（mode/oid/stage/path）
```

- 这条对拍直接验证 **DIRC v2 写侧字节合法**：git 能完整读回并解析 stage 1/2/3，stat 全零被 git
  接受（只在后续命令触发 refresh，不影响 `ls-files` 只读）；
- 实现轮自测已通过：把 `.code/index` 拷进 git sha256 仓后 `git ls-files --stage` 与 git 自己冲突
  index **逐行一致**（见 §5.3）；官方 exe 复跑待 Lead（`<!-- LEAD: git 读我们的 index 对拍 -->`）；
- 注意：这条对拍要求 `.code` 仓库与 git 仓内容/oid 同源（都是 SHA-256 blob 对象名），因此只比
  冲突态 index，不动对象库。

**D. MERGE_HEAD 对拍**

```powershell
git rev-parse MERGE_HEAD                 # 目标 commit oid
Get-Content .code\MERGE_HEAD             # 同一 oid + 换行
# 断言：两者 trim 后相等；clean/ff/abort 后 .code/MERGE_HEAD 不存在
```

**E. `--no-markers` 回归（无 git oracle）**

- 断言冲突后工作区仍是 ours 内容、`.code/index` 仍是 L1 文本、无 `.code/MERGE_HEAD`、
  `vcs status --porcelain` 干净、stdout 行与 P110 逐字节一致（= 存量 smoke 的那两条）。

**F. 限制与不比较项**（写进 oracle 报告，避免「看起来全对」）：

- 不比较：index 原始字节（stat 全零 vs git stat）、扩展段（git 可能写 TREE/REUC）、git 提示语/
  颜色、CRLF 文件（本轮不归一化）、rename/copy（未实现）；
- 本机无 git → `vcs_merge_oracle=skipped reason=git not found`、exit 0（不阻塞、不静默通过）；
- 是否把 A/C/D 固化成 `vcs_merge_oracle.ps1` 并纳入 `tools_check`：Lead 决定（§7 #6）。

### 3.3 本文实测的对拍结论（临时目录，2026-12-01）

- `git merge-file`（in-place 模式避免 PowerShell 重定向重编码，`-L ours -L base -L feat`）：单冲突
  产出 50B，标记行 LF、内容行 LF、标签 `ours`/`feat`，与本文 §2.4 格式一致；
- 冲突块间隔 2/3 行→合并、4 行→分开（上表）；
- add/add 无 base 段（`|||||||` 只在 `--diff3` 下出现）；
- 冲突块在 EOF 时以 `>>>>>>> feat\n` 结束；冲突块后有干净尾部时保留源文件的尾换行约定；
- CRLF 输入时 git 标记行也是 CRLF（本轮不跟随，列入限制）；
- **实现引擎口径**：P113 把 git `xdl_do_merge` 的 **XDL_MERGE_ZEALOUS** 级别移植进
  `code_vcs_merge_records`（[code_vcs.cpp:373-380](../../src/code/code_vcs.cpp) 注释），
  `git merge-file` 的 ZEALOUS_ALNUM 特例不复刻；因此 oracle 以「同场景 `git merge` + 标签归一」
  为主、`merge-file` 简单 fixture 字节为辅（§3.2 A/B）；
- **实现轮自测结论（局部证据，非正式门禁）**：7 个文本 fixture（simple / 无尾换行 / addadd /
  gap3 / gap4 / adjacent / refine）的标记与真实 `git merge` 输出**逐字节一致**（仅首标签
  `<<<<<<< HEAD`→`<<<<<<< ours` 归一化，末标签本就是 target 原文）；index 反向 oracle（§3.2 C2）
  git 读回逐行一致；详见 §5.3；
- **正式门禁**仍待 Lead 用官方 exe 复跑（`<!-- LEAD: 回填 P113 标记 oracle 与 stage oracle 正式结果 -->`）。

---

## 4. 使用示例

> 以下命令假设 `code_cli.exe` 在 `ai/code-package/validation/`；oid 只写前 8 位示意，实际为 64 位
> 小写 hex。输出按 P113 契约书写，最终行以 Lead 构建回填为准（`<!-- LEAD: ... -->`）。

### 4.1 构造冲突

```powershell
cd $env:TEMP; New-Item -ItemType Directory p113_demo; cd p113_demo
& code_cli.exe vcs init .
Set-Content -Path a.txt -Value 'base' -NoNewline
& code_cli.exe vcs add a.txt; & code_cli.exe vcs commit -m 'base'
& code_cli.exe vcs branch feature; & code_cli.exe vcs checkout feature
Set-Content -Path a.txt -Value 'feature-side' -NoNewline
& code_cli.exe vcs commit -a -m 'feature side'
& code_cli.exe vcs checkout master
Set-Content -Path a.txt -Value 'master-side' -NoNewline
& code_cli.exe vcs commit -a -m 'master side'
```

### 4.2 默认冲突（写标记 + stage + MERGE_HEAD）

```powershell
& code_cli.exe vcs merge feature
# vcs_merge_conflict a.txt
# vcs_merge=failed conflicts=1          (exit 1)
Get-Content a.txt
# <<<<<<< ours
# master-side
# =======
# feature-side
# >>>>>>> feature
& code_cli.exe vcs ls-files --stage
# vcs_ls_files_line 100644 <base-oid> 1 a.txt
# vcs_ls_files_line 100644 <ours-oid> 2 a.txt
# vcs_ls_files_line 100644 <theirs-oid> 3 a.txt
# vcs_ls_files=ok files=3
& code_cli.exe vcs read-tree
# vcs_read_tree=ok entries=3 source=git        ← 冲突态 .code/index 是 DIRC 二进制
Get-Content .code\MERGE_HEAD
# <feature-branch-commit-oid>
```

- HEAD/分支 ref 未动：`vcs branch` 的 `*` 仍在 master、`vcs log` 仍是 master 的最后提交；
- 干净路径（若有）已落盘并 stage 0，`vcs status --porcelain` 只报冲突路径（显示为 `D_` 等，§6 #5）。

### 4.3 `merge --abort` 恢复

```powershell
& code_cli.exe vcs merge --abort
# vcs_merge_abort=ok, files=1
Get-Content a.txt
# master-side                      ← 恢复 HEAD 内容
& code_cli.exe vcs status --porcelain
# vcs_status=ok staged=0 unstaged=0 untracked=0
Test-Path .code\MERGE_HEAD
# False
```

### 4.4 再次 `--abort`（没有进行中 merge）

```powershell
& code_cli.exe vcs merge --abort
# vcs_error: no merge in progress    (exit 1)
```

### 4.5 `--no-markers`（P110 兼容）

```powershell
& code_cli.exe vcs merge --no-markers feature
# vcs_merge_conflict a.txt
# vcs_merge=failed conflicts=1       (exit 1)
Get-Content a.txt
# master-side                        ← 无标记
& code_cli.exe vcs status --porcelain
# vcs_status=ok staged=0 unstaged=0 untracked=0
Test-Path .code\MERGE_HEAD
# False
```

### 4.6 `merge --continue`（诚实占位）

```powershell
& code_cli.exe vcs merge feature    # 默认冲突，进入中间态
& code_cli.exe vcs merge --continue
# vcs_error: merge --continue not implemented (use --abort)   (exit 1)
& code_cli.exe vcs merge --abort    # 唯一可行出路
# vcs_merge_abort=ok, files=1
```

### 4.7 add/add 与 delete/modify

```powershell
# add/add：两侧各自新增同名文件、内容不同
& code_cli.exe vcs merge feature
# vcs_merge_conflict added.txt
Get-Content added.txt
# <<<<<<< ours
# ours-new
# =======
# theirs-new
# >>>>>>> feature
& code_cli.exe vcs ls-files --stage
# vcs_ls_files_line 100644 <ours-oid> 2 added.txt
# vcs_ls_files_line 100644 <theirs-oid> 3 added.txt     ← 无 stage 1（没有 base）

# delete/modify：ours 删除、theirs 修改
& code_cli.exe vcs merge --abort
& code_cli.exe vcs merge feature
# vcs_merge_conflict gone.txt
Get-Content gone.txt                 # 保留存在侧（theirs）内容，无标记
& code_cli.exe vcs ls-files --stage
# vcs_ls_files_line 100644 <base-oid> 1 gone.txt
# vcs_ls_files_line 100644 <theirs-oid> 3 gone.txt     ← 无 stage 2（ours 删除）
```

### 4.8 二进制冲突

```powershell
# a.bin 两侧都改（前 8000 字节含 NUL）
& code_cli.exe vcs merge feature
# vcs_merge_conflict a.bin
# 工作区 a.bin = ours 内容（无标记）；index 写 stage 1/2/3（存在的侧）
& code_cli.exe vcs ls-files --stage
# vcs_ls_files_line 100644 <base-oid> 1 a.bin
# vcs_ls_files_line 100644 <ours-oid> 2 a.bin
# vcs_ls_files_line 100644 <theirs-oid> 3 a.bin
```

### 4.9 clean merge 不受影响

```powershell
# 两分支改不同文件：无冲突
& code_cli.exe vcs merge feature2
# vcs_merge=ok type=merge from=<ours> to=<theirs> commit=<new> files=N   (exit 0)
Test-Path .code\MERGE_HEAD
# False                              ← 成功 merge 后无中间态
& code_cli.exe vcs status --porcelain
# vcs_status=ok staged=0 unstaged=0 untracked=0
```

---

## 5. 验证

### 5.1 门禁表（Lead 集成实测回填）

| 门禁 | 期望 | 实测 |
| --- | --- | --- |
| `powershell -File ai\code-package\validation\build.ps1` | 0 error / 0 warning（30 源，不新增文件） | `<!-- LEAD: build 0/0 -->` |
| `powershell -File ai\code-package\validation\build_gen.ps1` | 0 error / 0 warning（30 源 + 生成动作表） | `<!-- LEAD: build_gen 0/0 -->` |
| `powershell -File ai\code-package\validation\smoke.ps1` | 533 + 6 = **539**，fail=0 | `pass=539 fail=0`（Lead 集成口径，[AGENTS.md](../../AGENTS.md) §5 已改为 539；`smoke.ps1` 现有 539 条 `Check`） |
| 既有 `vcs merge conflict`/`vcs merge clean state` 断言 | 调用改 `--no-markers` 后仍绿（条数不变） | `<!-- LEAD: 旧冲突断言 2/2 -->` |
| `python ai\code-package\tools\action_diff.py` | 20/20/20 不变（P113 不动动作表） | `<!-- LEAD: action_diff=ok actions=20 enum_bits=20 table_words=20 -->` |
| `powershell -File ai\code-package\validation\vcs_oracle.ps1` | 既有对象对拍结果不变（无 git 则 skipped） | `<!-- LEAD: vcs_oracle=ok objects=5 ... -->` |
| 标记 oracle（§3.2 A/B） | 7 个文本 fixture（simple/nonl/addadd/gap3/gap4/adjacent/refine）的标记与真实 `git merge` 输出逐字节一致（仅首标签 `HEAD`→`ours` 归一） | `<!-- LEAD: marker oracle 7/7 -->`（实现轮自测已 7/7，见 §5.3） |
| index stage oracle（§3.2 C/C2） | (a) 同场景 `git ls-files --stage` 逐行一致；(b) 反向 oracle：git 读我们的 `.code/index` 后逐行一致 | `<!-- LEAD: stage oracle 1/2/3 + reverse ok -->`（实现轮自测 C2 已过，见 §5.3） |
| MERGE_HEAD oracle（§3.2 D） | 内容 = target commit oid；clean/ff/abort 后消失 | `<!-- LEAD: merge_head oracle ok -->` |
| `--no-markers` 回归（§3.2 E） | 工作区/index/MERGE_HEAD 全不动、status 干净、输出与 P110 一致 | `<!-- LEAD: no-markers regression ok -->` |
| `python ai\code-package\tools\capability_check.py` | `total=35 supported=35 partial=0 planned=0` | `capability=ok total=35 supported=35 partial=0 planned=0`（本文实测） |
| `python ai\code-package\tools\doc_links_check.py` | broken=0（本文加入后） | 本文实测，见 §5.3 |
| P107–P112 旧 vcs 断言 | 除「冲突断言加 `--no-markers`」外全绿（533 条不回归） | `<!-- LEAD: 旧 vcs 断言全绿 -->` |

> 上表 `<!-- LEAD: ... -->` 指 **Lead 正式集成**（官方 exe + 正式 smoke 539 + oracle），
> 实现轮临时 patched 构建的自测数字只在 §5.3 记录，不冒充门禁结论。

### 5.2 smoke 新增 6 条断言（Lead 已写入 `smoke.ps1` 新 `vcsRepo7` 段）

**存量改动（只改调用、不改断言条数）**：P110 段 `vcs merge conflict` 前那条
`Run @('vcs','merge','conf')`（[smoke.ps1:1395](../../ai/code-package/validation/smoke.ps1)）改为
`Run @('vcs','merge','conf','--no-markers')`，使紧随其后的
`vcs merge clean state`（[:1397-1398](../../ai/code-package/validation/smoke.ps1)）继续成立。

**新增 6 条**（Lead 集成实测版，[smoke.ps1:1424-1449](../../ai/code-package/validation/smoke.ps1)；
只追加不改旧断言）：

| # | 断言标签（smoke.ps1 行号） | 构造（不依赖本机 git） | 断言内容 |
| --- | --- | --- | --- |
| 1 | `vcs merge conflict fail`（:1438） | `vcsRepo7`：base → 分支 `conf` 改 theirs → master 改 ours → 默认 `merge conf`（不带 `--no-markers`） | exit ≠0 且输出 `vcs_merge=failed conflicts=1` |
| 2 | `vcs conflict markers`（:1440） | 同上冲突中间态 | `a.txt`（Raw）含 `<<<<<<< ours`、`=======`、`>>>>>>> conf` |
| 3 | `vcs conflict stages`（:1442） | 同上 | `vcs ls-files --stage` 出现 `vcs_ls_files_line 100644 <64hex> 1 a.txt`、`... 2 a.txt`、`... 3 a.txt` |
| 4 | `vcs merge continue stub`（:1444） | 同上（MERGE_HEAD 仍在） | exit ≠0 且输出含 `merge --continue not implemented` |
| 5 | `vcs merge abort`（:1446） | 同上后 `merge --abort` | exit 0 且输出含 `vcs_merge_abort=ok` |
| 6 | `vcs merge abort clean`（:1449） | 同上后读 `a.txt` + `status --porcelain` | `a.txt` 恢复为 ours 侧（`ours-side`）；`vcs_status=ok staged=0 unstaged=0 untracked=0` |

- **533 + 6 = 539**（P112 基线 533，旧断言里只有 :1395 的调用加 `--no-markers`、条数不变）；
- 6 条都在 `vcsRepo7` 临时目录 + 相对 `vcs` 调用；不依赖本机 git（stage 用我们自己的
  `ls-files --stage`）；冲突 target 用分支 `conf`，因此末标签字面量是 `>>>>>>> conf`；
- **MERGE_HEAD 内容没有被单独 smoke 断言**（由 stage 1/2/3 + abort 输出间接覆盖；实现轮自测
  单独验证过内容 = target oid + `\n`，见 §5.3）。

### 5.3 本文实测与待实现回填

**本文（文档轮，doc-worker37）实测**（2026-12-01）：

- `capability.json` 改后 `python -c "import json; json.load(...)"` 通过
  （`json_ok items=35`，`vcs-object-store` note 末尾为 `; P112 index v2 read; P113 diff3 conflicts`）；
- `python ai/code-package/tools/capability_check.py` 输出：
  `capability=ok total=35 supported=35 partial=0 planned=0`；
- `python ai/code-package/tools/doc_links_check.py` 输出（本文加入后）：
  `doc_links=ok files=115 links=1147`（基线 114 文件/1,054 链接 → +1 文件/+93 链接，broken=0）；
- 基线（P112 完成时）：`code_vcs.cpp` **2,835 行**、`code_vcs.h` **167 行**、
  [code_vcs_index.cpp](../../src/code/code_vcs_index.cpp) **967 行**、
  [code_vcs_index.h](../../src/code/code_vcs_index.h) **73 行**；code-cli smoke **533** 条
  （`smoke.ps1` 的 `Check` 断言总数，本文实测；其中 vcs 段含 P110 冲突两条、P112 read-tree/
  ls-files 断言）；
- `git merge-file` 对拍基准（§3.1/§3.3，git 2.45.2，隔离临时目录）：标记字节、多 hunk 阈值
  （间隔 ≤3 合并/≥4 分开）、add/add、无尾换行、CRLF 行为均已实测记录；
- **P113 实现快照**（2026-12-01 02:41 工作区、未提交；实现轮 conflict-worker 落地）：
  `code_vcs.cpp` **3,549 行**、`code_vcs.h` **185 行**、`code_vcs_index.cpp` **1,115 行**、
  `code_vcs_index.h` **82 行**；新增标记引擎（xdiff ZEALOUS 移植）、`merge_conflict_state`、
  `merge_abort`/`merge_continue`、index 写侧、`load_index` DIRC 兼容（行号见 §2.11）。

**P113 实现轮（conflict-worker）自测证据**（2026-12-01，全部在 `%TEMP%` 私建、不覆盖共享 exe；
**非 Lead 正式集成**，不冒充门禁）：

- 编译：build（30 源、`-Wall -Wextra`、输出 `%TEMP%\code_cli_p113.exe`）**0 error / 0 warning**；
  build_gen 变体（actiongen 20 actions + `-DCODE_ACTION_USE_GEN=1`）**0 warning**；
- P113 自测 **121/121 pass**（临时脚本，含 git 对拍）：7 个文本 fixture（simple / 无尾换行 nonl /
  addadd / gap3 / gap4 / adjacent / refine）标记与真实 `git merge` 输出**逐字节一致**（仅首标签
  `<<<<<<< HEAD`→`<<<<<<< ours` 归一化，因 git 固定写 HEAD 而我们的契约写 ours；末标签即 target
  原文）；二进制冲突工作区 = ours 原始字节 + stage 1/2/3；`--no-markers` 不写工作区/index/HEAD/
  MERGE_HEAD；`--abort` 输出 `vcs_merge_abort=ok, files=N` 且恢复 HEAD 树、写回 L1 文本 index、
  删除 MERGE_HEAD、clean 后 porcelain `staged=0 unstaged=0`；`--continue` 两种错误文本与退出码符合
  §2.8；MERGE_HEAD 内容 = target oid + `\n`；冲突时干净路径正常合并并写 stage 0（与 git 一致）；
- index 反向 oracle（§3.2 C2）：把 `.code/index` 拷进 git sha256 仓 `.git/index` 后
  `git ls-files --stage` 与 git 自己冲突 index **逐行一致**（mode/oid/stage/path）；
- 存量回归（临时 patched smoke 副本，只把 `$repoRoot` 指回真实仓库 + `smoke.ps1:1395` 改加
  `'--no-markers'`）：**pass=533 fail=0**；`vcs_oracle=ok objects=5 blob=ok tree=ok commit=ok`；
  `action_diff=ok actions=20 enum_bits=20 table_words=20`；`help_text_check=ok topics=11`；
- **Lead 集成状态（2026-12-01 02:44，已发生）**：`smoke.ps1` 已加入 `vcsRepo7` 段 6 条断言并把
  :1395 冲突调用改为 `merge conf --no-markers`（共 **539** 条 `Check`）；共享 `code_cli.exe` 已重建
  （02:44）；[AGENTS.md](../../AGENTS.md) §5 的 code-cli 门禁已改为 `pass=539 fail=0`。剩余待回填的
  只是 build/oracle 的正式数字（§5.1 的 `<!-- LEAD: ... -->`）。

**Lead 已集成（2026-12-01 02:44）**：

- `smoke.ps1` 已加入 `vcsRepo7` 段 6 条断言并把 :1395 冲突调用改为 `merge conf --no-markers`，
  现有 **539** 条 `Check`；共享 `code_cli.exe` 已重建（mtime 02:44:26）；
- [AGENTS.md](../../AGENTS.md) §5 的 code-cli 门禁口径：`pass=539 fail=0`。

**仍待 Lead 正式回填（官方门禁口径）**：

- `build.ps1`/`build_gen.ps1` 0 error / 0 warning（30 源）；
- §3.2 的 A/B/C/C2/D/E 对拍用官方 exe 复跑一次（标记逐字节 / stage 逐行 / git 读我们的 index）；
- `vcs_oracle.ps1`（对象对拍不变）、`action_diff.py` 20/20/20。

### 5.4 待 Lead 回填清单

1. `build.ps1`/`build_gen.ps1` 0 error / 0 warning（30 源）官方结果；`action_diff` 20/20/20；`vcs_oracle` 不变；
2. §3.2 A/B/C/C2/D/E 用官方 exe 复跑结果（标记逐字节 / stage 逐行 / git 读我们的 index）；
3. MERGE_HEAD 内容与 clean/ff/abort 清理的官方复跑（smoke 未单独断言，见 §5.2）；
4. capability note 集成后复查（`; P113 diff3 conflicts`，35/35/0/0）与 doc_links broken=0（本文实测已过）；
5. 最终实现行数/行号确认（当前快照：code_vcs.cpp 3,549 / code_vcs.h 185 /
   code_vcs_index.cpp 1,115 / code_vcs_index.h 82）。

---

## 6. 限制（如实）

1. **`--continue` 未实现**：只报 `vcs_error: merge --continue not implemented (use --abort)`；
   冲突后没有「解决 + add + continue → 双父 merge commit」的续跑入口；想完成合并只能 `--abort`
   重来（或手工改完再 `commit`，但见 #5 的 MERGE_HEAD 残留问题）。P114 建议见 §7 #1。
2. **不输出 diff3 base 段**：标记是 **git merge 风格 2-way**（`<<<<<<< ours` / `=======` /
   `>>>>>>> <target>`），没有 `||||||| base` 段、没有 zdiff3；与 P112 §7 第 2 条的完整 diff3 建议
   有偏差（本轮按实现轮契约），P114 可加 `merge.conflictStyle=merge|diff3|zdiff3`。
3. **无三方 merge driver / `-X ours/theirs` / `--strategy`**：**clean 合并**仍用 P110 的简化
   LCS + 锚点分段 + 公共前后缀回退；**冲突标记的 hunk 分组**用 git xdiff `XDL_MERGE_ZEALOUS`
   移植（`code_vcs_merge_records`，[code_vcs.cpp:373-380](../../src/code/code_vcs.cpp)），
   两者都不是完整 diff3/recursive：无 virtual base、无 rename/copy 检测、无 `.gitattributes`
   驱动、无二进制合并；**底层 diff 复用 P110 的 LCS（不是 xdiff 的 Myers/change_compact）**，
   重复行/歧义匹配场景可能与 git 的分组不同；**单侧 >20,000 行或 DP 表超限**时走
   `code_vcs_prefix_suffix_match` 回退，标记分组可能比 git 粗（更保守/更易冲突）。
4. **无 CRLF/EOL 归一化**：把 `\r` 当行内容；标记行固定 LF（git merge-file 对 CRLF 文件会连
   标记行一起 CRLF，我们不同，见 §3.1）；Windows 下 CRLF 冲突文件的标记字节**不保证与 git 一致**；
   oracle 只用 LF fixture；`\ No newline at end of file` 类提示不输出。
5. **stage 写入范围有限（本轮最大边界）**：
   - 只有**冲突中间态**把 `.code/index` 写成 DIRC v2（stat 全零、mode 0100644、无扩展、无 v4；
     oid 宽度由 oid 决定，实际 SHA-256/32B）；clean merge/ff、普通 `add`/`commit`/`checkout`
     仍写 L1 文本，**不是** index v2 通用写侧；
   - `load_index` 升级后只取 stage 0：冲突路径在旧命令视角下是「HEAD 有、index 无」→
     `status --porcelain` 显示 `D_`（**没有** `UU/AA/DU/UD` 语义），`diff --cached` 会把冲突路径
     当删除；
   - `commit` **没有 MERGE_HEAD 守卫**：冲突期间直接 `commit` 会提交 stage 0 集合（冲突路径被
     静默丢弃）；`commit -a` 会把带标记工作区重新 add 成 stage 0；MERGE_HEAD 不会被清；
   - `add` 可以「解决」冲突：把 stage 0 写回 L1 index（冲突 stage 丢失），但 MERGE_HEAD 仍在，
     需要 `--abort` 或 P114 的 `--continue` 清理；
   - `status`/`diff`/`commit` 不感知 merge 进行中状态（只有 `--abort`/`--continue` 看 MERGE_HEAD）；
   - 冲突态 index 被旧命令读取时走 `load_index` 的 **64 MiB** 上限（`CODE_VCS_MAX_FILE`），
     而 `read-tree`/`ls-files` 走 P112 的 256 MiB 上限——超大冲突 index 上两条路径行为不同（§6 #13）。
6. **索引/格式边角**：冲突态 `.code/index` 是二进制 DIRC，`read-tree`/`ls-files` 会报
   `source=git`（source 表示格式而非来源；纯 `.code` 仓库也会这样）；同一个目录若同时有
   `.git/index`，P112 的默认路径优先 `.git/index`，`ls-files` 读到的可能不是我们的冲突 index
   （`read-tree --index .code/index` 可显式指定）；v2 index 不被旧版工具链认（我们自己的 `status`
   靠升级后的 `load_index`，git 可读但 stat 全零）。
7. **二进制/delete-modify 不写标记**：二进制冲突（两侧都在）工作区保留 ours payload；
   delete/modify（一侧缺失）保留存在侧；用户看不到「两边内容」，只能靠 `ls-files --stage` +
   `cat-file` 自己判断。**add/add 且一侧为空**时 P110 判冲突（git 自身会自动合并该情形），我们
   退化为整文件 2-way 标记（`code_vcs_merge_whole_markers`，比 git 保守，不静默丢内容）。
8. **abort 是「丢弃中间态」语义**：不做 dirty 拒绝，冲突后手工修改的 tracked 内容会被 HEAD 覆盖
   （untracked 保留）；没有 `ORIG_HEAD`/`MERGE_MSG`，abort 依赖 HEAD 从未移动这一事实。
9. **崩溃窗口非事务**：工作区写到一半、index v2 已写而 MERGE_HEAD 未写、MERGE_HEAD 已写而 stdout
   未打印等窗口存在（§2.3）；有 MERGE_HEAD 时可用 `--abort` 恢复，缺少 MERGE_HEAD 时需手工恢复
   （P110 的写序原则：HEAD/ref 最后写，保证 ref 未动则 HEAD 仍旧）。
10. **并发未加锁**：merge 与其它命令并发时，`.lock` 只保护单文件（index/ref）写入；「读 HEAD →
    合并 → 写中间态」期间另一个进程的 commit/merge 不会被检测（P110/P111 遗留 CAS 债务，P114）。
11. **失败路径可能已落不可达对象**：冲突前已成功行级合并的 blob 会先写对象库；冲突/写失败后
    这些 blob 是无害的不可达对象（无 GC/fsck），与 P110 相同。
12. **冲突路径的写入尚未事务化**：工作区多个文件写/删中途失败会留下部分新/旧文件；index v2 写入
    走 `.lock`+rename 单文件原子，但「工作区 + index + MERGE_HEAD」三者不是原子事务。
13. **对象/路径上限沿用**：单文件 64 MiB、index 文件上限 256 MiB（P112 读取器），但旧命令读
    `.code/index` 走 `load_index` 的 64 MiB（`CODE_VCS_MAX_FILE`）——冲突态 index 超过 64 MiB 时
    旧命令报 `can not read index`；path ≤4096/段 ≤255、递归 ≤128；超限错误走 `vcs_error:`；
    不改对象库格式（仍是裸 SHA-256 对象、无 zlib/packfile）。
14. **不落 SQL / 不联动 tree/opt / 不改动作表**：P113 不新增 `code_v3_*` 表；vcs 仍是 BIT20；
    64 个壳类保持空壳；P113 不新增 oracle 脚本（方法见 §3，固化留 P114）。
15. **文档索引/归档未同步**：README/DEVELOPER-GUIDE/104 §7/108 §7/AGENTS §5 的 smoke/capability/
    文档索引数字由 Lead 集成时统一回填（本文写域外）。
16. **MERGE_HEAD 无「进行中」守卫（除 --abort/--continue）**：冲突未解决时再次 `merge <target>`
    不会拒绝，而是按当前 HEAD 重新计算并**覆盖**中间态（工作区/index/MERGE_HEAD 被重写）；
    同样 `checkout`/`commit`/`add` 不检查 MERGE_HEAD。P114 建议加守卫（§7 #7）。
17. **跨平台未验证**：Linux 分支只编译未运行；CRLF 文件标记行恒 LF（§6 #4）；长路径/非 ACP
    字符受 P106–P112 同样的 Windows 限制。
18. **实现轮自测不是门禁**：§5.3 的 121/121、533/533、对象对拍等来自 `%TEMP%` 临时 patched
    构建/脚本，用 `<!-- LEAD: -->` 标出的官方 build/smoke/oracle 仍需 Lead 重建共享 exe 后实测。

---

## 7. P114 建议

1. **`merge --continue` 真实现（首要）**：写 `MERGE_MSG`（默认消息 = P110 的
   `Merge branch '<name>'`）、冲突解决检测（index 无 stage>0 且无缺失的 stage 0）、用
   `HEAD`+`MERGE_HEAD` 双父生成 merge commit、清 MERGE_HEAD/reflog；`commit` 在 MERGE_HEAD 存在时
   拒绝或自动收尾；`--abort` 增加 `reset --merge` 式 dirty 保留语义。
2. **index v2 写侧通用化**：`save_index` 按配置/自动写 v2（stat 可先全零，P0 已证 git 接受），
   `vcs index --upgrade`（L1→v2）、`--debug-index`（强制文本读）、`index_format=text|v2`；
   补 `save_binary_index` 的 SHA-1 布局/扩展段（TREE/REUC/UNTR）写侧，最终与 `.git/index` 互通。
3. **stage 语义闭环**：`status --porcelain` 追加 `UU/AA/DU/UD`（不改旧两列行）；`add` 解决冲突时
   删除 stage 1/2/3 写回 stage 0；`ls-files -u`/`--unmerged`；`diff` 对未合并条目的三侧输出。
4. **tree/commit worker 拆分（104 §5.2）**：把 merge/冲突标记/index 写侧从命令层拆到
   `Ccode_vcs_merge`/`Ccode_vcs_tree`/`Ccode_vcs_commit`/`Ccode_vcs_status` worker（单类单文件、
   `: public Object`、不实现 `deal_cmd`、不打印 CLI 行）；`code_vcs.cpp` 控行数；build 源列表同步。
5. **diff3 段与 conflictStyle**：输出 `||||||| <base label>` 段（本轮的偏差），支持
   `merge.conflictStyle=merge|diff3|zdiff3`、`--conflict-style` 参数；补 `merge-base --all` 与
   多基线递归（rename/copy 检测顺带）。
6. **oracle/单测固化**：把 §3.2 的 A/B/C/D/E 固化成 `vcs_merge_oracle.ps1`（git 缺失 skipped），
   纳入 `tools_check`；`CODE_VCS_TEST`/`CODE_VCS_INDEX_TEST` 守卫 main 加冲突字节 fixture
   （文本/二进制/delete-modify/add-add/CRLF/无尾换行/多 hunk 阈值）。
7. **完整 merge 状态文件**：`MERGE_MSG`/`MERGE_MODE`/`ORIG_HEAD`、`reset`/`restore` 命令、
   冲突期间 `checkout`/`commit`/`merge` 的 MERGE_HEAD 守卫；并发锁（refs CAS + merge 状态锁）。
8. **remote 族/R8 回到排程**：stash/apply/am/describe/cherry-pick/rebase/bisect/worktree 依赖
   merge 中间态与 index stage 语义（[104-p107-code-folder-audit.md](104-p107-code-folder-audit.md)
   §4.5 R8）；在 P114 完成 merge --continue 与 index v2 写侧后重启。
9. **文档/归档同步**：README/DEVELOPER-GUIDE/104 §7/108 §7/AGENTS §5 的 smoke 539、capability note、
   文档索引 01–110、命名偏差（`Ccode_vcs_*` snake_case vs 104 的 `CcodeVcs*`）统一回填。

---

## 8. 版本

| 项 | 值 |
| --- | --- |
| 轮次 | **P113**（merge 冲突中间态：工作区 2-way 标记 + `.code/index` DIRC v2 stage 1/2/3 + MERGE_HEAD + `--abort`/`--no-markers`/`--continue` 占位） |
| 新增 | `doc/code-database/110-p113-diff3-conflict.md`（本文，doc-worker37，task-106） |
| 修改 | `ai/code-package/validation/capability.json`：`vcs-object-store` note 追加 `; P113 diff3 conflicts`（条目 35 不变，35/35/0/0） |
| 实现（写域外，P113 快照 2026-12-01 02:41） | `src/code/code_vcs.h/.cpp`（3,549 行）：`cmd_merge` 参数/冲突写侧、xdiff ZEALOUS 移植标记引擎、MERGE_HEAD 读写删、`merge_abort`/`merge_continue`、`load_index` DIRC v2 兼容、help/usage；`src/code/code_vcs_index.h/.cpp`（82/1,115 行）：DIRC v2 读写（`build_binary_index`/`save_binary_index`，stage/stat 全零/尾哈希）；`code_vcs.h` 185 行；最终行号以代码为准 |
| capability_check | `capability=ok total=35 supported=35 partial=0 planned=0`（doc-worker37 实测，2026-12-01） |
| doc_links_check | `doc_links=ok files=115 links=1147`（doc-worker37 实测，本文加入后 broken=0；基线 114 文件/1,054 链接） |
| smoke | 533 + 6 = **539**（Lead 集成：`smoke.ps1` 现有 539 条 Check，AGENTS §5 口径 pass=539 fail=0） |
| build | `<!-- LEAD: build/build_gen 0 error 0 warning，30 源 -->` |
| 标记 oracle | 实现轮自测：7 个文本 fixture 与真实 `git merge` 输出逐字节一致（仅首标签 `HEAD`→`ours` 归一）；官方 exe 复跑 `<!-- LEAD: marker oracle 7/7 official -->` |
| index stage oracle | 实现轮自测：同场景 `git ls-files --stage` 与「git 读我们的 `.code/index`」均逐行一致；官方 exe 复跑 `<!-- LEAD: stage oracle 1/2/3 + reverse official -->` |
| MERGE_HEAD oracle | `<!-- LEAD: MERGE_HEAD = target commit oid；clean/ff/abort 后删除 -->` |
| 实现轮自测 | **121/121 pass**（临时脚本，含 git 对拍）；build/build_gen 0 error/0 warning（30 源，临时输出）；存量 smoke 临时 patched 副本 **533/533**、`vcs_oracle=ok objects=5`、`action_diff` 20/20/20、`help_text_check=ok topics=11`；**非正式门禁**（详见 §5.3） |
| commit | `<!-- LEAD: 一行英文 ≤72 字符 -->` |
| tag | `code-package-p113`（Lead 决定是否推送） |
| 实测时间/环境 | 2026-12-01（Asia/Shanghai），Windows + Python 3.12 + git 2.45.2；capability/doc_links 由 doc-worker37 实测；P113 实现与实现轮自测（121/121、build 0/0、临时 smoke 533/533）由 conflict-worker 落地；Lead 已集成（smoke.ps1 539 条、code_cli.exe 重建于 02:44、AGENTS §5 口径 pass=539），build/oracle 正式数字待回填（行号以函数名为准） |
