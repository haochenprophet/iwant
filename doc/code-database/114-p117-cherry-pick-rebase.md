# 114 P117：`vcs cherry-pick` / `vcs rebase`（单父重放与状态机）

> **轮次**：P117 = P116 §6 #1 的「rebase / cherry-pick」落地
> （[113-p116-merge-worker-diff3.md](113-p116-merge-worker-diff3.md) §6 #1；同项更早见于
> [111-p114-merge-continue.md](111-p114-merge-continue.md) §6 #4 与
> [112-p115-tree-commit-split.md](112-p115-tree-commit-split.md) §6 #4；
> git 映射见 [103-p106-git-vcs-map.md](103-p106-git-vcs-map.md) §2.3 的 `cherry-pick`/`rebase` 行）。
> **任务**：P116 结束时 `code_vcs.cpp` **1,367 行**、`code_vcs_merge.cpp` **1,487 行**；`vcs` 有
> 17 个业务子命令，历史编辑只有 merge（fast-forward / 三方合并 / 冲突态 / abort / continue），
> **缺 `cherry-pick` 与 `rebase`**：没有 `CHERRY_PICK_HEAD`/`REBASE_HEAD` 状态文件、没有单父重放，
> `commit`/`checkout` 守卫只认 `MERGE_HEAD`（P115 语义，[113](113-p116-merge-worker-diff3.md) §5 #9）。
> 本轮做三件事：
> (a) 在 **`Ccode_vcs_merge`** 内新增 `cmd_cherry_pick`/`cmd_rebase` 两个子命令体与一套单父重放
> 引擎，复用其 P110 行级三方合并与 P113 xdiff marker 引擎，**不新增 `.h/.cpp` 源文件**
> （build 源列表 33 不变）；
> (b) 新增状态文件 **`CHERRY_PICK_HEAD`/`CHERRY_PICK_MSG`** 与
> **`REBASE_HEAD`/`REBASE_UPSTREAM`/`REBASE_TODO`/`ORIG_HEAD`**，配 `--continue`/`--abort`；
> (c) 把 `commit`/`checkout` 守卫从「merge 进行中」扩为「**cherry-pick / rebase 进行中拒绝**」，
> 并让 cherry-pick/rebase 自身在 merge/对端操作进行中拒绝；`add`/`status`/`diff` 在冲突态照常工作。
> **写域**：本文只新增；`ai/code-package/validation/capability.json` 只在 `vcs-object-store` 的
> note 末尾追加 `; P117 cherry-pick/rebase`（条目数 35 不变，仍 35/35/0/0）。
> `src/code/code_vcs.{h,cpp}`、`src/code/code_vcs_merge.{h,cpp}`、
> [build.ps1](../../ai/code-package/validation/build.ps1)/[build_gen.ps1](../../ai/code-package/validation/build_gen.ps1)、
> [smoke.ps1](../../ai/code-package/validation/smoke.ps1) 由 P117 实现轮（pick-worker）与 Lead 改，
> 本文不越界。
> **证据（P116 基线，2026-12-01 04:01 工作区快照）**：`code_vcs.cpp` **1,367 行**、
> `code_vcs.h` **153 行**、`code_vcs_merge.cpp` **1,487 行**、`code_vcs_merge.h` **108 行**；
> 其余 worker 行数同 [113](113-p116-merge-worker-diff3.md) §2.8；smoke **549** 条
> （[smoke.ps1](../../ai/code-package/validation/smoke.ps1) 的 `Check` 断言实测）；
> [build.ps1](../../ai/code-package/validation/build.ps1)/[build_gen.ps1](../../ai/code-package/validation/build_gen.ps1)
> 源列表各 **33** 条；`doc_links=ok files=118 links=1303`（本文加入前，本文实测）。
> **实现快照**：P117 实现+验证已于 2026-12-01 **04:52** 完成（实现轮 task-111 已 complete）：
> `code_vcs.cpp` **1,426 行**、`code_vcs.h` **166 行**、`code_vcs_merge.cpp` **2,578 行**、
> `code_vcs_merge.h` **163 行**（合计 4 文件 **4,333 行**，+1,218 行）；build 源列表 **33 不变**；
> `vcs help` **28 → 42 行 printf（+14 行，1 行改写）**。实现轮自测（**非正式门禁**）：
> 33 TU 独立编译 0 warning、105 + 20 + 8 checks 全 PASS、隔离副本 smoke **549/0**、
> `vcs_oracle=ok`、git 2.45.2 SHA-256 对拍 cherry-pick oid 与线性 rebase tip oid 相同；
> 未覆盖共享 `code_cli.exe`。Lead 集成轮已把 smoke 从 **549 增至 556**（+7 条，AGENTS §5
> 冻结 `pass=556 fail=0`）。**行号以实现轮最终代码为准**，正式门禁数字用
> `<!-- LEAD: ... -->` 占位（§4.6 列回填清单）。
> **输出契约**：P116 及以前**全部 `vcs_*` stdout 行、stderr 行、退出码、对象 oid、`.code/` 既有文件
> 字节冻结**；P117 只**新增** `vcs_cherry_pick*`/`vcs_rebase*` 输出行、`vcs help` 的 14 行、
> 六类新状态文件与守卫/错误文案；`vcs` 仍 `BIT20`、`CODE_ACTION_COUNT`=21、64 个壳类保持空壳。

---

## 0. 结论摘要

1. **不新增文件/类**：cherry-pick/rebase 是 `Ccode_vcs_merge`（P116 的 merge worker）新增的
   **两个子命令体**与一套 `code_vcs_pick_*` 单父重放引擎；`Ccode_vcs` 只加
   `cmd_cherry_pick`/`cmd_rebase` 两个薄包装、`run()` 两条分派与 `commit`/`checkout` 守卫
   （[code_vcs.cpp:172-173/1227-1243/1257-1273/1285-1295](../../src/code/code_vcs.cpp)）。
   build 源列表 **33 不变**，动作表/`CODE_ACTION_COUNT`/64 壳类零改动。
2. **cherry-pick 语义 = 单提交的三方合并**：`base` = 被重放提交的**第一父** tree（root 提交 ⇒
   空文件表）、`ours` = 当前 `HEAD` tree、`theirs` = 被重放提交 tree；文件级/行级合并直接复用
   P110/P113 引擎（[code_vcs_merge.cpp:1642-1684](../../src/code/code_vcs_merge.cpp) 的
   `code_vcs_pick_prepare` → `merge_files`）。新 commit 只有 1 个 parent（当前 `HEAD`），与 merge
   的双父不同。
3. **author 保留 + committer 更新**：pick 的 commit payload 单独拼装
   （[code_vcs_merge.cpp:1692-1728](../../src/code/code_vcs_merge.cpp) 的
   `code_vcs_pick_build_payload`）：`author` 行**逐字节取原提交**（name/email/unix/tz 原文，含时区），
   `committer` 行取当前 ident（优先级 `--author/--date` > `VCS_AUTHOR_*` > 缺省
   `iwant <iwant@localhost> 1700000000 +0800`，P115 语义）；message/tree 按原语义。因此
   **同输入 ⇒ 同 oid**，可与 git sha256 对拍（§4.3）。
4. **cherry-pick 输出**：干净 `vcs_cherry_pick=ok commit=<new> source=<orig> parents=<0|1>`
   （unborn HEAD 时 parents=0，否则 1）；`--no-commit`（别名 `-n`）干净
   `vcs_cherry_pick=ok staged=1 commit=none`；冲突逐路径 `vcs_cherry_pick_conflict <path>` +
   末行 `vcs_cherry_pick=failed conflicts=N`、exit 1。
5. **cherry-pick 冲突态**：pick 开始前先做 **dirty 检查**（当前 HEAD tree vs index/work tree，
   未跟踪/已暂存本地修改 → `vcs_error: local changes would be overwritten`，**任何 marker/state
   写入之前拒绝**，[:2385-2387](../../src/code/code_vcs_merge.cpp)）；冲突时工作区写 P113 风格冲突
   marker（默认 2-way；`VCS_MERGE_CONFLICT_STYLE=diff3` 同样生效，见 §2.4 #5）、`.code/index` 写
   DIRC v2 stage 1/2/3、`.code/CHERRY_PICK_HEAD` = 被重放提交 oid、`.code/CHERRY_PICK_MSG` = 原提交
   消息；**不写 commit、不动 ref/HEAD**。冲突写侧与 merge 共用
   `conflict_state_write(... kind)`（[code_vcs_merge.cpp:970-1152](../../src/code/code_vcs_merge.cpp)）。
6. **cherry-pick 收尾**：`--continue` 要求 `CHERRY_PICK_HEAD` 存在且 index 无 stage 1/2/3，
   stage-0 index → tree → 单父 commit（parent=当前 HEAD；author 取 `CHERRY_PICK_HEAD` 对应提交、
   message 取 `CHERRY_PICK_MSG` 优先）→ 原子 ref/reflog → 清状态 →
   `vcs_cherry_pick_continue=ok commit=<new>`；`--abort` 用 HEAD tree 恢复工作区/L1 index 并清状态 →
   `vcs_cherry_pick_abort=ok, files=N`（**逗号是冻结字面量**）。无状态 → stderr
   `vcs_error: no cherry-pick in progress`、exit 1。
7. **rebase 语义 = 线性重放**：upstream 已在 HEAD 祖先里 → `vcs_rebase=ok type=up-to-date`（无写操作）；
   HEAD 在 upstream 祖先里 → 快进（工作区/index 物化为 upstream tree + 原子 ref/reflog，reflog
   `rebase: fast-forward to <upstream>`）→ `vcs_rebase=ok type=fast-forward`；否则求 merge base，
   把 **HEAD 第一父链上、merge base 之后**的提交（oldest → newest）逐个重放到 **upstream** 之上
   （[code_vcs_merge.cpp:2405-2553](../../src/code/code_vcs_merge.cpp)）。
8. **rebase 的两段式写序**：先把当前分支 ref **重置到 upstream**（工作区/index 物化为 upstream tree，
   reflog `rebase: start at <upstream>`），再逐提交重放并**逐提交前移当前分支 ref**（reflog
   `rebase (pick): <subject>`）；`ORIG_HEAD`/`REBASE_UPSTREAM`/`REBASE_TODO` 在重置**之前**写，
   `REBASE_HEAD` 每个重放步写。全部完成输出
   `vcs_rebase=ok type=rebase commits=N from=<old> to=<new>`（N = 重放集合大小）。
9. **rebase 冲突态**：工作区 marker + index stage 1/2/3 + `.code/REBASE_HEAD`（当前正在重放的
   orig oid）+ `.code/REBASE_UPSTREAM`（upstream oid）+ `.code/REBASE_TODO`（剩余 orig 一行一个，
   首行 = 当前待解决）+ `.code/ORIG_HEAD`（rebase 前 HEAD）；逐路径 `vcs_rebase_conflict <path>` +
   末行 `vcs_rebase=failed conflicts=N at=<orig>`、exit 1；**不写 commit、不动 ref**。
10. **rebase 收尾**：`--continue` 校验 `REBASE_TODO` 非空且首行 == `REBASE_HEAD`，为当前 orig 生成
    单父 commit（author/message 取原提交，reflog `rebase (pick): <subject>`）→
    `vcs_rebase_continue=ok commit=<new>`，再按 `REBASE_TODO` 续放；全部完成后接标准
    `vcs_rebase=ok type=rebase commits=N from=<old> to=<new>`；再冲突则从新 `REBASE_HEAD` 续报
    `vcs_rebase=failed conflicts=N at=<orig>`。`--abort` 用 `ORIG_HEAD` 恢复 ref/HEAD 与工作区/index
    （reflog `rebase: abort`），清四类状态文件 → `vcs_rebase_abort=ok commit=<orig_head> files=N`；
    无状态 → stderr `vcs_error: no rebase in progress`、exit 1。
11. **守卫扩展**：`vcs commit` 在 cherry-pick/rebase 进行中拒绝并提示对应 `--continue`/`--abort`
    （先 cherry-pick 后 rebase；merge 守卫仍由 P116 worker 报）；`vcs checkout` 同样拒绝、不移动
    工作区；`vcs cherry-pick`/`vcs rebase` 自身在 merge/对端操作进行中拒绝（跨状态）；merge 命令
    本身仍不检查 cherry-pick/rebase（§5 #10）。守卫全部在命令层薄包装/merge worker 内完成，
    commit/tree worker 文件不改。
12. **help**：`vcs help` **新增 14 行**（commit 守卫 1 行、checkout 守卫改写 1 行、cherry-pick 7 行、
    rebase 6 行），旧 help 行除 checkout 守卫那一行外逐字节不变
    （[code_vcs.cpp:187-232](../../src/code/code_vcs.cpp)）。
13. **门禁现状**：build/build_gen **33 源不变**，0 error / 0 warning；既有 smoke **549** 零回归 +
    Lead 集成新增 **7** 条 = **556**（AGENTS §5 已冻结 `pass=556 fail=0`）；`action_diff` 20/20/20
    不变；`vcs_oracle.ps1` 不变；旧/新 exe 差分中 help 步排除后 0 差异；capability 35/35/0/0
    （本文实测）；实现轮自测 33 TU 0 warning、105+20+8 checks、隔离 smoke 549/0、git oid 对拍通过。
14. **不做**（P118+，见 §6）：交互式 rebase（`-i`/edit/reword/squash/fixup/drop）、`--onto`、
    `--skip`、autosquash、`--rebase-merges`、空提交跳过、`-x`/`-e`/`-m` 选父、stash、
    remote fetch/push、packfile、index 写侧 worker、status/diff worker 拆分。

---

## 1. 背景

### 1.1 P116 之后：历史编辑只剩 cherry-pick/rebase

P106–P116 依次在 `src/code/code_vcs*` 落对象库/命令（P106/P107）、三区 status/diff/rev-list
（P108）、branch/tag/checkout（P109）、merge（P110）、Odb/Refs 拆分（P111）、index v2 读取（P112）、
冲突标记与 stage（P113）、`merge --continue`（P114）、Tree/Commit worker 与 merge 守卫（P115）、
Merge worker 与 diff3 段（P116）。P116 结束时 `vcs` 的现状：

| 面 | P116 现状 | 证据（P116 基线行号） |
| --- | --- | --- |
| 子命令 | `init/hash-object/cat-file/rev-parse/status/write-tree/add/commit/log/diff/rev-list/branch/tag/checkout/merge/read-tree/ls-files/help`（18 个分发项，含 help） | [code_vcs.cpp:135-183](../../src/code/code_vcs.cpp) |
| worker | `Ccode_vcs_odb`/`Ccode_vcs_refs`/`Ccode_vcs_index`/`Ccode_vcs_tree`/`Ccode_vcs_commit`/`Ccode_vcs_merge` 六个值成员 | [code_vcs.h:104-109](../../src/code/code_vcs.h) |
| 合并 | fast-forward / 真三方合并 / 冲突 marker（2-way + 可选 diff3）/ stage 1/2/3 / abort / continue | [code_vcs_merge.cpp:935-1250](../../src/code/code_vcs_merge.cpp)（P116 基线） |
| 历史编辑 | **只有 merge**；无 cherry-pick、无 rebase、无 stash/am/apply | [code_vcs_commit.h:33-36](../../src/code/code_vcs_commit.h) |
| 守卫 | `commit`/`checkout` 只拒 `MERGE_HEAD` | [code_vcs_commit.cpp:292-296](../../src/code/code_vcs_commit.cpp)、[code_vcs_tree.cpp:696](../../src/code/code_vcs_tree.cpp) |

- git 映射早已把两者列为 R8 长尾：`cherry-pick` = 「单提交重放 + `CHERRY_PICK_HEAD` 中间态」、
  `rebase` = 「commit 重放（无冲突快路径优先），冲突中间态」
  （[103-p106-git-vcs-map.md](103-p106-git-vcs-map.md) §2.3、§9.5 R8）。
- P116 §6 #1 把「rebase/cherry-pick」列为本轮第一建议，并明确「`--continue/--skip/--abort` 三入口
  与 merge 共享状态清理与输出契约；把 P115 的 commit/checkout 守卫扩展为『进行中 rebase/cherry-pick
  拒绝』」（[113](113-p116-merge-worker-diff3.md) §6 #1）。本轮按该建议落地（`--skip` 除外，见 §5）。

### 1.2 为什么 cherry-pick/rebase 是 merge 的直接延续

1. **语义只差 parent 数与 base 取值**：三者共用「三份 blob 文件表 → 干净结果/冲突 → 收尾」的决策
   骨架；merge 的 base 是 merge-base、parents 是 `HEAD, THEIRS`；cherry-pick 的 base 是**目标提交
   第一父**、parent 只有 `HEAD`；rebase 的每个重放步与 cherry-pick 同构，只是把「目标提交」换成
   「重放序列里的原提交」并循环。
2. **三板斧已 P116 备齐**：行级/文件级三方合并 `merge_file_content`/`merge_files`
   （[code_vcs_merge.h:127-135](../../src/code/code_vcs_merge.h)）、冲突写侧（P117 抽成
   `conflict_state_write` 的 `kind` 参数，[code_vcs_merge.cpp:970-1152](../../src/code/code_vcs_merge.cpp)）、
   abort/continue 骨架（[code_vcs_merge.cpp:1184/1231](../../src/code/code_vcs_merge.cpp)）。
3. **收尾原语已存在**：`write_files_tree`/`write_index_tree`/`materialize_files`/`checkout_dirty`
   （[code_vcs_tree.h:87-93](../../src/code/code_vcs_tree.h)）、`read_commit_files`/`collect_ancestors`/
   `find_merge_base`（[code_vcs_commit.h:54-63](../../src/code/code_vcs_commit.h)）、`read_head`/
   `update_ref_atomic`/`resolve_commit`（[code_vcs_refs.h:36-39](../../src/code/code_vcs_refs.h)）。
4. **风险可控**：不新增合并语义、不改对象字节；新能力集中在**状态文件 + 单父 commit + 重放循环**，
   默认路径（既有 18 个分发项）零改动可逐字节差分验证（§4.4）。

### 1.3 本轮实现选择：worker 内扩展而不是新拆 worker

- 104 §5.2 的 worker 拆分路线（Odb/Refs/Index/Tree/Commit/Merge/Repo/Status/Rev/Util/Walk）在
  P111/P112/P115/P116 已落 Odb/Refs/Index/Tree/Commit/Merge；剩余 Status/Rev/Util/Walk/Repo 与
  index 写侧仍在命令层（[104-p107-code-folder-audit.md](104-p107-code-folder-audit.md) §5.2）。
- P117 是**功能轮**：cherry-pick/rebase 与 merge 同属「三份 payload → 结果/冲突 → 收尾」的决策层，
  自然落在 `Ccode_vcs_merge` 内（复用其 marker 引擎与冲突写侧），**不增设第 7 个 worker**。
  这与「每轮一个 worker」的节奏不同，属刻意取舍：先把 git 命令面补齐，worker 拆分留给 P118
  （§6 #3）。相应地 **build 源列表 33 条不变**，无工程/动作表同步项。
- 代价：`code_vcs_merge.cpp` **1,487 → 2,578 行**（+1,091，+73.4%），worker 职责从「merge」变成
  「三方合并引擎 + 历史编辑重放」；104 的 800 行/文件阈值对 worker 仍未强制（§5）。

### 1.4 范围与非目标

| 做（P117） | 不做（P118+，见 §5/§6） |
| --- | --- |
| `vcs cherry-pick <commit> [--no-commit\|-n]`、`--continue`、`--abort` | `cherry-pick -x/-e/-m/--ff/--allow-empty`、多提交区间/`<rev>...`、`--signoff` |
| `vcs rebase <upstream>`、`--continue`、`--abort` | 交互式 `-i`（pick/edit/reword/squash/fixup/drop/reorder）、`--skip`、`--onto`、`--root`、`--autostash`、`--rebase-merges` |
| 复用 P110 行级合并 + P113 冲突 marker / stage / continue / abort 骨架（抽成 `conflict_state_write(kind)`） | 新合并算法、rename 检测、二进制 marker、CRLF marker、空提交跳过 |
| 新状态文件 `CHERRY_PICK_HEAD`/`CHERRY_PICK_MSG`、`REBASE_HEAD`/`REBASE_UPSTREAM`/`REBASE_TODO`/`ORIG_HEAD` | `MERGE_MODE`、`rebase-merge/` 目录结构、git 的 `rebase (start/finish)` reflog 文案 |
| author 保留 + committer 更新的单父 commit（可与 git sha256 对拍 oid） | `--reset-author`、GPG 签名、`--edit` 改消息 |
| commit/checkout 守卫扩为 cherry-pick/rebase；cherry-pick/rebase 自身跨状态守卫 | merge 命令检查进行中的 cherry-pick/rebase、`merge <new-target>` 进行中拒绝 |
| help 新增 14 行；build 33 源、动作表零改动 | 改 stdout/退出码/oid/`.code` 既有格式；拆 Status/Rev 等 worker |
| 本文只新增 doc；capability note 追加一处；条目数 35 不变 | 改 README/AGENTS/104–113 等写域外文档（Lead 集成时统一回填） |

### 1.5 排程与合同偏差（如实报告）

1. **不新增 worker 文件**：P117 标题是「cherry-pick/rebase 功能」，未要求拆 worker；实现落在
   `Ccode_vcs_merge` 内、build 33 源不变。P116 §6 #4 的「status/rev worker 拆分」被推迟到 P118
   （§6 #3），本文如实记录该取舍。
2. **状态文件命名与 git 不完全同名**：cherry-pick 用 `CHERRY_PICK_HEAD` + **`CHERRY_PICK_MSG`**
   （git 用 `CHERRY_PICK_HEAD` + `MERGE_MSG` 复用）；rebase 用 `REBASE_HEAD`/`REBASE_UPSTREAM`/
   **`REBASE_TODO`**（自研续放清单）+ **`ORIG_HEAD`**（git 的 rebase 中间态在 `.git/rebase-merge/`
   目录里，本实现是 `.code/` 下的扁平文件）。这是最小实现的刻意简化，不影响命令面语义。
3. **rebase 的 ref 移动时机与 git 不同**：git 在 rebase 期间用 detached HEAD、结束时一次更新分支；
   本实现先把分支**重置到 upstream**（reflog `rebase: start at <upstream>`），再**逐提交前移**
   当前分支 ref（reflog `rebase (pick): <subject>`）。好处是中断后 `REBASE_TODO` 可直接续放，
   代价是中断窗口里分支已指向部分重放结果（`ORIG_HEAD` 是唯一恢复点，§2.5/§5 #6）。
4. **marker 标签差异沿 P113/P116 并更明确**：本实现 `<<<<<<< ours` / `>>>>>>> <orig-oid>`（64 位
   源提交 oid，不是 rev 文本也不是短 oid），git 用 `<<<<<<< HEAD` / `>>>>>>> <short-oid|rev>`；
   对拍必须规约标签（§4.3）。
5. **`--skip` 不在本轮**：P116 §6 #1 提到三入口，本轮只落 `--continue`/`--abort`；`--skip` 与
   空提交跳过留给 P118（§5 #5/#6）。
6. **cherry-pick 的 `parents` 字段**：unborn HEAD 时 `ours` 为空文件表，pick 会生成 `parents=0`
   的 root commit（输出 `parents=0`）；正常仓库 `parents=1`。这是输出契约的一部分，不是 bug。
7. **文档索引**：`README.md`/`DEVELOPER-GUIDE.md`/`AGENTS.md` §5/`39-p37-delivery-archive.md`
   的 smoke/capability/文档索引数字由 Lead 集成时统一回填（本文写域外）。

---

## 2. 设计

### 2.1 文件布局与类图（P117 后：零新增文件）

**目录/文件布局**（`src/code/`，P117 后；只改四个文件）：

```text
src/code/
  code_vcs.h            命令层头：class Ccode_vcs（值成员 odb/refs/index/tree/commit/merge）+
                        run/20 个 cmd_*；P117 新增 cmd_cherry_pick/cmd_rebase（:144-145）
  code_vcs.cpp          命令层：run/help/find_repo/cmd_*、add_path、status_xy/diff、
                        P117 新增两个薄包装（:1285-1295）+ commit/checkout 守卫（:1227-1243/:1257-1273）
                        + run() 两条分派（:172-173）+ help 14 行（:205/:210/:215-227）
  code_vcs_odb.h/.cpp   对象库 + 共享 free functions（P111，不变）
  code_vcs_refs.h/.cpp  引用层 refs/HEAD/reflog/rev（P111，不变）
  code_vcs_index.h/.cpp 二进制 DIRC 读 + 写（P112/P113，不变）
  code_vcs_tree.h/.cpp  tree worker（P115，不变）
  code_vcs_commit.h/.cpp commit worker（P115，不变）
  code_vcs_merge.h/.cpp merge worker（P116）：P117 新增 cherry-pick/rebase 子命令体、单父重放引擎
                        （code_vcs_pick_*，:1555-2305）与状态文件 helper（:772-802）、
                        conflict_state_write(kind)（:970-1152）、cmd_cherry_pick（:2310）、
                        cmd_rebase（:2413）
  Makefile              通配 `*.cpp`，本轮无新增文件，无需改
```

**类图（文字版）**：

```text
Object（src/object/object.h，唯一根）
 ├─ Ccode_vcs            命令层（唯一 stdout 结果行生产者 + 动作入口 run()）
 │    ├─ 值成员 Ccode_vcs_odb     odb;      对象字节/oid/树展开/commit 解析
 │    ├─ 值成员 Ccode_vcs_refs    refs;     refs/HEAD/reflog/rev（持 odb*）
 │    ├─ 值成员 Ccode_vcs_index   index;    二进制 DIRC 读写（stateless）
 │    ├─ 值成员 Ccode_vcs_tree    tree;     P115
 │    ├─ 值成员 Ccode_vcs_commit  commit;   P115
 │    └─ 值成员 Ccode_vcs_merge   merge;    P116 merge + P117 cherry-pick/rebase（持 5 个指针）
 ├─ Ccode_vcs_merge       merge/历史编辑 worker（不实现 deal_cmd）
 ├─ Ccode_vcs_tree        tree worker（P115）
 ├─ Ccode_vcs_commit      commit worker（P115）
 ├─ Ccode_vcs_index       读取 worker（P112）
 ├─ Ccode_vcs_refs        引用层（P111）
 └─ Ccode_vcs_odb         对象库（P111）
```

- **组合而非继承**：六个 worker 都直接派生 `Object`；`Ccode_vcs` 用值成员持有并接线
  （[code_vcs.h:115-120](../../src/code/code_vcs.h)、[code_vcs.cpp:97-101](../../src/code/code_vcs.cpp)），
  `Ccode_vcs_merge` 持 `odb*/refs*/index*/tree*/commit*` 五个指针
  （[code_vcs_merge.h:116-120](../../src/code/code_vcs_merge.h)）；P117 不新增指针、不新增 worker。
- **不实现 `deal_cmd`、不进动作表**：cherry-pick/rebase 是子命令体，动作分发仍由壳类 `Ccode` 的
  `vcs_cmd()` → `Ccode_vcs::run()` 完成；`vcs` 仍 `BIT20`，`CODE_ACTION_COUNT`=21 不变
  （[code_action.i](../../src/code/code_action.i) 零改动）。
- **门面**：`Ccode_vcs::cmd_cherry_pick`/`cmd_rebase` 是 `this->merge.cmd_cherry_pick(args, *this)` /
  `this->merge.cmd_rebase(args, *this)` 的薄包装（与 P116 `cmd_merge` 同款，
  [code_vcs.cpp:1275-1295](../../src/code/code_vcs.cpp)）。
- **守卫落点**：`Ccode_vcs::cmd_commit`/`cmd_checkout` 先 `find_repo()`，再查 cherry-pick/rebase
  状态（[code_vcs.cpp:1227-1243/1257-1273](../../src/code/code_vcs.cpp)），之后才委托
  `commit/*`、`tree/*` worker（worker 内保留原 merge 守卫，文件不改）。

### 2.2 `Ccode_vcs_merge` 新增职责

**职责**（P117 新增，按 P116 的合并/冲突/收尾原语复用，不改默认 merge 语义）：

1. **`cmd_cherry_pick`**（[:2310-2406](../../src/code/code_vcs_merge.cpp)）：参数解析
   （`<commit>`、`--no-commit`/`-n`、`--continue`、`--abort` 互斥）、`find_repo`、跨状态守卫、
   解析源提交与第一父、取三份文件表（`code_vcs_pick_prepare`）、**pick 前 dirty 检查**
   （[:2385-2387](../../src/code/code_vcs_merge.cpp)，脏工作区在写任何 marker/状态前拒绝）、
   `merge_files` → 干净（单父 commit + ref/reflog 或 `--no-commit` 只 stage）/
   冲突（marker + stage + `CHERRY_PICK_*`）。
2. **`cmd_rebase`**（[:2413-2561](../../src/code/code_vcs_merge.cpp)）：参数解析
   （`<upstream>`、`--continue`、`--abort` 互斥）、`find_repo`、跨状态守卫、祖先判定
   （up-to-date / fast-forward / 重放）、merge base + 第一父序列收集（`code_vcs_rebase_collect`）、
   写 `ORIG_HEAD`/`REBASE_UPSTREAM`/`REBASE_TODO`、重置到 upstream、逐提交重放
   （`code_vcs_rebase_pick_one` → 干净 commit+ref/reflog；冲突 → marker+stage+`REBASE_*`）。
3. **单父重放引擎**（`code_vcs_pick_*`，[:1555-2305](../../src/code/code_vcs_merge.cpp)）：
   - `code_vcs_pick_data`（一次 pick 的源提交字段 + 三侧文件表/结果/冲突）；
   - `code_vcs_pick_read_commit`：从 commit payload 直接抽 `author` 原文与完整 message/subject
     （P115 的 payload builder 把同一 ident 写 author/committer，因此 pick 需要单独拼装，见 #4）；
   - `code_vcs_pick_prepare`：base=源提交第一父 tree、ours=HEAD tree、theirs=源 tree → `merge_files`；
   - `code_vcs_pick_build_payload`：`tree/parent*/author(原文)/committer(当前 ident)/空行/message`
     的 git payload 字节；
   - `code_vcs_pick_commit_map`：写 tree 对象 → commit 对象 → 物化工作区/index → 原子 ref/reflog；
   - `code_vcs_pick_check_dirty`：`checkout_dirty` 拒绝本地改动覆盖。
4. **cherry-pick 状态入口**（[:1781-1924](../../src/code/code_vcs_merge.cpp)）：
   `code_vcs_cherry_pick_report`（冲突写侧 + 输出）、`code_vcs_cherry_pick_continue`、
   `code_vcs_cherry_pick_abort`。
5. **rebase 状态/重放 helper**（[:1926-2303](../../src/code/code_vcs_merge.cpp)）：
   `code_vcs_rebase_write_todo`/`read_todo`、`code_vcs_rebase_collect`、`code_vcs_rebase_move_to`
   （复用 P115 checkout 内核：物化 + 原子 ref/reflog）、`code_vcs_rebase_applied`、
   `code_vcs_rebase_pick_one`、`code_vcs_rebase_report`、`code_vcs_rebase_abort`、
   `code_vcs_rebase_continue`。
6. **共用冲突写侧**：P116 的 `merge_conflict_state` 拆成
   `conflict_state_write(..., style, kind)`（[:970](../../src/code/code_vcs_merge.cpp)）+
   薄包装 `merge_conflict_state`（[:1157](../../src/code/code_vcs_merge.cpp)）；`kind ∈
   {MERGE, CHERRY_PICK, REBASE}` 选择最后写的状态文件组（merge 三件套 / `CHERRY_PICK_HEAD`+
   `CHERRY_PICK_MSG` / `REBASE_HEAD`），marker/stage/工作区写序与 P113 完全一致。
7. **状态判定 free functions**（导出，[code_vcs_merge.h:63-66](../../src/code/code_vcs_merge.h)）：
   `code_vcs_cherry_pick_in_progress`（`CHERRY_PICK_HEAD` 存在）、
   `code_vcs_rebase_in_progress`（`REBASE_HEAD` 或 `REBASE_TODO` 存在，容忍撕裂状态）。
8. **状态清理**：`code_vcs_cherry_pick_clear_state`（2 文件）、`code_vcs_rebase_clear_state`
   （4 文件），成功/abort 后全部清理（[:772-802](../../src/code/code_vcs_merge.cpp)）。

**数据成员**：不变（`cwd`/`repo_root`/`repo_dir` + 五个指针）。
**不变量**：marker 内容不进对象库；冲突路径不写 commit/ref；`--abort` 不做 dirty 检查
（abort 就是把工作区拉回已知状态）；成功收尾后不留任何 `CHERRY_PICK_*`/`REBASE_*`/`ORIG_HEAD`；
`continue` 失败（ref 写失败）保留状态可重入；重放过程中每个新 commit 的 parent 都是**当前** HEAD
（不是原提交的 parent，否则 rebase 会接回旧链）；rebase 在重置到 upstream 之前先写 `ORIG_HEAD`，
保证 abort 有恢复点。

### 2.3 方法/状态文件清单（P117 新增；行号 = 04:52 实现快照）

**`Ccode_vcs` 命令层（2 个新方法 + 2 处守卫 + 2 条分派 + help）**：

| # | 方法/位置 | 职责 / 契约 | 行号 |
| --- | --- | --- | --- |
| 1 | `cmd_cherry_pick(args)` | 薄包装：`this->merge.cmd_cherry_pick(args, *this)` | [code_vcs.cpp:1285-1288](../../src/code/code_vcs.cpp) |
| 2 | `cmd_rebase(args)` | 薄包装：`this->merge.cmd_rebase(args, *this)` | [code_vcs.cpp:1292-1295](../../src/code/code_vcs.cpp) |
| 3 | `cmd_commit` 守卫扩展 | `find_repo()` 后：cherry-pick → rebase 拒绝，再委托 commit worker（merge 守卫不变） | [code_vcs.cpp:1227-1243](../../src/code/code_vcs.cpp) |
| 4 | `cmd_checkout` 守卫扩展 | 同上（checkout 被拒、不移动工作区） | [code_vcs.cpp:1257-1273](../../src/code/code_vcs.cpp) |
| 5 | `run()` 分派 | `else if (cmd == "cherry-pick")` / `else if (cmd == "rebase")` | [code_vcs.cpp:172-173](../../src/code/code_vcs.cpp) |
| 6 | `cmd_help()` | 新增 14 行（commit 守卫 1、checkout 守卫改写 1、cherry-pick 7、rebase 6） | [code_vcs.cpp:187-232](../../src/code/code_vcs.cpp) |

**`Ccode_vcs_merge` worker（2 个子命令体 + 状态/重放 helper；行号见左）**：

| # | 方法（实现定稿名） | 职责 / 契约 | 行号 |
| --- | --- | --- | --- |
| 1 | `cmd_cherry_pick(args, vcs)` | cherry-pick 子命令体：参数/跨状态守卫/解析/合并/收尾 | :2310-2406 |
| 2 | `cmd_rebase(args, vcs)` | rebase 子命令体：参数/跨状态守卫/类型判定/重放/收尾 | :2413-2561 |
| 3 | `conflict_state_write(..., style, kind)` | 共用冲突写侧：marker/stage/状态文件组（新） | :970-1152 |
| 4 | `merge_conflict_state(...)` | P116 薄包装：`kind=CODE_VCS_CONFLICT_MERGE` | :1157-1179 |
| 5 | `code_vcs_cherry_pick_report` | 读 style → `conflict_state_write(kind=CHERRY_PICK)` → 冲突行/汇总 | :1781-1799 |
| 6 | `code_vcs_cherry_pick_continue` | 校验 + stage0 tree + 单父 commit（author/message 取源提交）+ ref/reflog + 清状态 | :1805-1882 |
| 7 | `code_vcs_cherry_pick_abort` | 当前 HEAD tree → 工作区/L1 index；清 `CHERRY_PICK_*` | :1887-1924 |
| 8 | `code_vcs_rebase_write_todo`/`read_todo` | `REBASE_TODO` 一行一个 oid（首行=当前），写完读回校验 | :1928-1973 |
| 9 | `code_vcs_rebase_collect` | 第一父链 HEAD→base，反向成 oldest→newest；上限 10,000 | :1976-2017 |
| 10 | `code_vcs_rebase_move_to` | 物化目标 tree + 原子 ref/reflog（初始重置 / 快进共用） | :2021-2044 |
| 11 | `code_vcs_rebase_pick_one` | 单步重放：prepare → 冲突/脏检查 → 写 commit + ref/reflog | :2075-2095 |
| 12 | `code_vcs_rebase_report` | 读 style → `conflict_state_write(kind=REBASE)` → 冲突行 + `at=<orig>` | :2097-2118 |
| 13 | `code_vcs_rebase_abort` | `ORIG_HEAD` 恢复 ref/HEAD + 工作区/index；清四文件 | :2121-2174 |
| 14 | `code_vcs_rebase_continue` | 校验 `REBASE_TODO[0]==REBASE_HEAD` → 当前 orig 收尾 → 续放剩余 | :2177-2303 |
| 15 | `code_vcs_cherry_pick_in_progress`/`code_vcs_rebase_in_progress` | 状态判定（导出，守卫用） | :790-802 |

**新增状态文件（`<repo>/.code/` 下；写入顺序即表序）**：

| 文件 | 内容（逐字节） | 写者 | 读取者 | 清理时机 | 上限 |
| --- | --- | --- | --- | --- | --- |
| `CHERRY_PICK_HEAD` | 被重放提交的 64 位 sha256 + `\n` | cherry-pick 冲突写侧（`conflict_state_write`，index 之后） | `--continue`（author/message 来源）、守卫 | continue/abort 成功 | 4,096（`CODE_VCS_MAX_REF`） |
| `CHERRY_PICK_MSG` | 原提交消息（去尾随换行）+ `\n` | 同上 | `--continue` 的 commit message（优先于从提交重读） | 同上 | 1 MiB（`CODE_VCS_MAX_MESSAGE`） |
| `ORIG_HEAD` | rebase 前 HEAD 的 commit oid + `\n` | `cmd_rebase`（**重置到 upstream 之前**） | `--abort` 恢复目标 | 收尾/abort | 4,096 |
| `REBASE_UPSTREAM` | upstream 解析后的 commit oid + `\n` | `cmd_rebase`（重置前） | `--continue` 的 commits 统计 | 收尾/abort | 4,096 |
| `REBASE_TODO` | 剩余 orig oid，**一行一个**；首行 = 当前待解决 | `cmd_rebase`（重置前写全集；每步写 `[i..]`）/`--continue` 续写 | `--continue` 续放 | 收尾/abort | 1 MiB（读入上限） |
| `REBASE_HEAD` | 当前正在重放的 orig oid + `\n` | 每个重放步开头；冲突写侧再写一次 | `--continue`（当前提交的 author/message） | 每步改写；收尾/abort 删 | 4,096 |

- 状态文件都是普通 `.code/` 小文件，不进对象库；写入走
  `code_vcs_write_file_locked`（lock + rename，[code_vcs_merge.cpp:738-748](../../src/code/code_vcs_merge.cpp)），
  与 P113/P114 的 `MERGE_*` 同款；状态文件均在「对象/工作区/index 写成功之后」写，使失败路径可恢复。
- 状态文件存在性即「进行中」判据：`CHERRY_PICK_HEAD` / `REBASE_HEAD`/**`REBASE_TODO`**（rebase
  容忍撕裂状态，[code_vcs_merge.cpp:790-802](../../src/code/code_vcs_merge.cpp)）。
- 同一时刻三种状态互斥：cherry-pick/rebase 子命令自身在 merge/对端状态存在时拒绝（§2.6）。

**新增宏/常量（`code_vcs_merge.h`）**：

```text
CODE_VCS_CHERRY_PICK_USAGE     cherry-pick 的 usage（:16-17）
CODE_VCS_REBASE_USAGE          rebase 的 usage（:18-19）
CODE_VCS_CHERRY_PICK_HEAD_FILE / _MSG_FILE    "CHERRY_PICK_HEAD" / "CHERRY_PICK_MSG"（:36-37）
CODE_VCS_REBASE_HEAD_FILE / _UPSTREAM_FILE / _TODO_FILE   "REBASE_HEAD" / "REBASE_UPSTREAM" / "REBASE_TODO"（:38-40）
CODE_VCS_ORIG_HEAD_FILE        "ORIG_HEAD"（:41）
CODE_VCS_REBASE_MAX_COMMITS    10000（第一父重放上限，:42）
CODE_VCS_CONFLICT_MERGE/CHERRY_PICK/REBASE   0/1/2（:44-46）
```

### 2.4 cherry-pick 设计

**决策流程（`vcs cherry-pick <commit> [--no-commit|-n]`，[:2305-2398](../../src/code/code_vcs_merge.cpp)）**：

```text
参数解析（--no-commit/-n, --continue, --abort；continue/abort 与 target/no-commit 互斥）
find_repo → --abort/--continue 直接分派（先于跨状态守卫）
   → 跨状态守卫：merge → rebase → cherry-pick（命中即报对应 in progress，exit 1）
   → resolve_commit(<commit>) → code_vcs_pick_prepare：
        base = 源提交第一父 tree（root ⇒ 空表）；ours = HEAD tree（unborn ⇒ 空表）；
        theirs = 源提交 tree；merge_files(base, ours, theirs) → result + conflicts
   → checkout_dirty(ours) 拒绝本地改动（**任何 marker/state 写入之前**；脏工作区直接失败）
   ├─ conflicts 为空（clean）
   │     → filter(result) → checkout_dirty(result) 拒绝本地改动
   │     ├─ --no-commit：materialize(ours → result)（工作区 + stage-0 L1 index）
   │     │              → vcs_cherry_pick=ok staged=1 commit=none（不写 commit、不动 ref）
   │     └─ 默认：write_files_tree → pick_build_payload(author=源提交原文, committer=当前 ident,
   │              message=源提交消息) → write commit → materialize(ours → result)
   │              → update_ref_atomic(ref, new, head_sha, ident, "cherry-pick: <subject>")
   │              → vcs_cherry_pick=ok commit=<new> source=<orig> parents=<0|1>
   └─ conflicts 非空
         code_vcs_cherry_pick_report：读 VCS_MERGE_CONFLICT_STYLE →
         conflict_state_write(..., target_oid=orig_oid, kind=CHERRY_PICK)：
             工作区 marker + stage 1/2/3 index + CHERRY_PICK_HEAD + CHERRY_PICK_MSG
         → 逐路径 vcs_cherry_pick_conflict <path> + vcs_cherry_pick=failed conflicts=N → exit 1
```

**语义要点（与 git 对齐/刻意差异）**：

1. **三方输入**：base = 源提交的**第一父**（git 对普通提交的默认行为；对 merge commit 即隐含
   `-m 1`，本轮不提供 `-m` 选父，见 §5 #7）；ours = 当前 HEAD tree（unborn 时为空表，得到
   `parents=0` 的 root commit）；theirs = 源提交 tree。文件级判定（一方==base 取另一方、双方相同
   取之、不同即冲突、delete/modify）与行级 LCS/marker 全部复用 P110/P113
   （[code_vcs_merge.cpp:1645-1687](../../src/code/code_vcs_merge.cpp)）。pick 开始前还有一次对
   **ours**（HEAD tree）的 dirty 检查：未跟踪/已暂存本地修改在写任何 marker/状态之前拒绝
   （[:2385-2387](../../src/code/code_vcs_merge.cpp)）。
2. **author 保留**：commit payload 由 `code_vcs_pick_build_payload` 单独拼
   （[code_vcs_merge.cpp:1692-1728](../../src/code/code_vcs_merge.cpp)）：`author` 行取原提交 payload
   原文（name/email/unix/tz 四段原样，时区不换算），`committer` 行取当前 ident；message 取原提交
   消息（去尾随换行）；tree 取合并结果。**同 tree/parent/message/author/committer ⇒ 同 oid**。
3. **单父**：parent 只有当前 HEAD（含 detached HEAD）；unborn HEAD 时无 parent（`parents=0`）——
   这是 P117 的输出契约，不额外报 "no commits yet"。
4. **`--no-commit`（别名 `-n`）**：只做「合并结果 → 工作区 + index（stage 0）」，不写 commit、
   不动 ref/HEAD、不写 `CHERRY_PICK_*`；输出 `staged=1 commit=none`。冲突路径**不受 `--no-commit`
   影响**：冲突仍然进入冲突态（否则用户无法 `--continue` 收尾），与 git `cherry-pick -n` 冲突行为
   一致（代码在 `--no-commit` 分支之前先判冲突，[:2385-2394](../../src/code/code_vcs_merge.cpp)）。
5. **冲突态**：marker 默认 2-way（`<<<<<<< ours` / `=======` / `>>>>>>> <orig-oid>`；
   `VCS_MERGE_CONFLICT_STYLE=diff3` 时加 `||||||| base` 段——三命令共用
   `conflict_state_write`，`code_vcs_cherry_pick_report` 显式读取 style，
   [:1781-1799](../../src/code/code_vcs_merge.cpp)）；index 为 DIRC v2 stage 1(base)/2(ours)/
   3(theirs)；二进制冲突保留 ours、delete/modify 保留存活侧（P113 契约）；`CHERRY_PICK_HEAD`/
   `CHERRY_PICK_MSG` 在 index 之后写，写完才打印冲突行与汇总。
6. **`--continue`**：要求 `CHERRY_PICK_HEAD` 存在 + index 无 unmerged（用 `merge_index_stages`，
   [code_vcs.cpp:693](../../src/code/code_vcs.cpp)）；stage-0 index → `write_index_tree` → 单父 commit
   （parent=当前 HEAD；author 取 `CHERRY_PICK_HEAD` 对应提交，message 优先取 `CHERRY_PICK_MSG`）→
   `update_ref_atomic`（reflog `cherry-pick: <subject>`）→ 清两个状态文件 →
   `vcs_cherry_pick_continue=ok commit=<new>`。
   ```text
   vcs cherry-pick --continue 的判定顺序（:1827-1882）
     no cherry-pick in progress → unmerged index entries remain →
     can not read/invalid CHERRY_PICK_HEAD → （可选）can not read CHERRY_PICK_MSG →
     当前 HEAD → 当前 ident → stage0 tree → 单父 commit → ref/reflog → 清状态
   ```
7. **`--abort`**：读 HEAD/HEAD tree，用 index 现有条目作为 old 文件表
   （`read_index`，兼容 DIRC v2 冲突态与 L1 文本），`materialize(old → HEAD tree)` 恢复工作区与
   L1 index，清 `CHERRY_PICK_*` → `vcs_cherry_pick_abort=ok, files=N`（**逗号是冻结字面量**，
   N = HEAD tree 文件数）。cherry-pick 在提交成功前从不移动 HEAD，所以 abort 无需回滚 ref。
8. **无状态**：`--continue`/`--abort` 在无 `CHERRY_PICK_HEAD` 时 → stderr
   `vcs_error: no cherry-pick in progress`、exit 1、无副作用。
9. **写序（干净路径）**：解析/合并 → dirty 检查 → 收 ident → 写 tree/commit 对象 → 物化工作区/index
   → 原子写 ref（分支或 detached HEAD）+ reflog → 输出。与 P116 merge 干净路径同序；崩溃时最坏是
   「对象已写、ref 未动」，命令可重跑。
10. **输出契约**：

| 场景 | stdout | stderr | exit |
| --- | --- | --- | --- |
| clean | `vcs_cherry_pick=ok commit=<new> source=<orig> parents=<0\|1>` | — | 0 |
| clean + `--no-commit`/`-n` | `vcs_cherry_pick=ok staged=1 commit=none` | — | 0 |
| 冲突 | 每路径 `vcs_cherry_pick_conflict <path>` + `vcs_cherry_pick=failed conflicts=N` | — | 1 |
| 脏工作区（目标覆盖本地改动） | 无结果行 | `vcs_error: local changes would be overwritten`（复用 merge 文案） | 1 |
| `--continue` | `vcs_cherry_pick_continue=ok commit=<new>` | — | 0 |
| `--abort` | `vcs_cherry_pick_abort=ok, files=N` | — | 0 |
| 无状态 continue/abort | — | `vcs_error: no cherry-pick in progress` | 1 |
| 进行中 merge/rebase/cherry-pick 时再发起 | — | 对应 `... in progress (use ... --continue or --abort)` | 1 |
| 参数/目标解析失败 | — | `vcs_error: <原因>` | 1 |

### 2.5 rebase 设计

**决策流程（`vcs rebase <upstream>`，[:2405-2553](../../src/code/code_vcs_merge.cpp)）**：

```text
参数解析（<upstream> | --continue | --abort；互斥）
find_repo → --abort/--continue 直接分派
   → 跨状态守卫：merge → cherry-pick → rebase（命中即报，exit 1）
   → read_head（空 ⇒ no commits yet）→ resolve_commit(upstream)
   → collect_ancestors(HEAD) / collect_ancestors(upstream)
   ├─ upstream == HEAD 或 upstream ∈ HEAD 祖先
   │     ⇒ vcs_rebase=ok type=up-to-date（无副作用）
   ├─ HEAD ∈ upstream 祖先
   │     ⇒ code_vcs_rebase_move_to(upstream)（物化 upstream tree + 原子 ref/reflog
   │        "rebase: fast-forward to <upstream>"）⇒ vcs_rebase=ok type=fast-forward
   └─ 否则：find_merge_base(HEAD, upstream 祖先)
        ├─ base 为空 ⇒ vcs_error: refusing to rebase unrelated histories（exit 1）
        └─ code_vcs_rebase_collect(HEAD, base)：沿第一父链取 base 之后的提交，反转为 oldest→newest
             ├─ 链走不到 base ⇒ vcs_error: upstream is not an ancestor of HEAD（防御性，exit 1）
             └─ 空集合 ⇒ 防御性 vcs_rebase=ok type=up-to-date
        → 读 upstream tree + filter → checkout_dirty(upstream tree) 拒绝本地改动
        → 写 ORIG_HEAD（rebase 前 HEAD）、REBASE_UPSTREAM（upstream oid）、REBASE_TODO（全集）
        → code_vcs_rebase_move_to(upstream)（reflog "rebase: start at <upstream>"，分支 ref=upstream）
        → 逐提交重放（i = 0..N-1）：
             写 REBASE_HEAD = commits[i]；写 REBASE_TODO[ i.. ]
             code_vcs_rebase_pick_one：prepare（base=原提交第一父, ours=当前 HEAD, theirs=原提交）
             ├─ clean：filter/dirty → commit（parent=当前 HEAD；author=原提交；committer=当前 ident；
             │         reflog "rebase (pick): <subject>"）→ head_sha=新 commit → 下一步
             └─ conflict：code_vcs_rebase_report：读 style → conflict_state_write(kind=REBASE)
                          → 每路径 vcs_rebase_conflict <path>
                          → vcs_rebase=failed conflicts=N at=<orig> → exit 1
        → 全部完成：清 REBASE_* / ORIG_HEAD
        → vcs_rebase=ok type=rebase commits=N from=<orig_head> to=<new_head>
```

**语义要点**：

1. **祖先判定复用 P115**：`collect_ancestors`（[code_vcs_commit.h:60-63](../../src/code/code_vcs_commit.h)）
   分别取 HEAD/upstream 可达集；up-to-date/fast-forward 的判据与 P110 merge 相同，区别是 rebase
   在 fast-forward 时走 `code_vcs_rebase_move_to`（物化 + 原子 ref，reflog 前缀 `rebase:`）。
2. **重放集合**：`find_merge_base` 找到共同祖先（第一父链语义，P115），再沿 HEAD 第一父链收集
   base 之后的提交（oldest→newest，`code_vcs_rebase_collect`）。所以既覆盖「upstream 在 HEAD
   链上」（无分叉）场景，也覆盖「HEAD 与 upstream 分叉」场景（重放到 upstream 之上）；
   分叉时 base 是两条第一父链的共同祖先。第一父链长度上限
   `CODE_VCS_REBASE_MAX_COMMITS`=10,000（超限 `vcs_error: too many commits to rebase`）。
3. **每个重放提交的 author/committer**：author 保留原提交原文（name/email/date/tz），committer =
   当前 ident（与 cherry-pick 同规则），message 保留原提交消息；parent 只有**当前** HEAD
   （不是原 parent，否则链会接回旧历史）。
4. **两段式 ref 移动**：先把当前分支（或 detached HEAD）**重置到 upstream**（reflog
   `rebase: start at <upstream>`），再每重放成功一个提交就原子前移 ref（reflog
   `rebase (pick): <subject>`）。最终 `from=<old>` = `ORIG_HEAD`，`to=<new>` = 最后一个新提交，
   `commits=N` = **重放集合大小**（`--continue` 收尾时 N = 当前 HEAD 到 upstream 的第一父距离 +
   剩余 TODO 数）。与 git 的「结束一次性更新 ref」不同（§1.5 #3、§5 #4）。
5. **冲突态**：写 `REBASE_HEAD`（当前 orig）、`REBASE_UPSTREAM`（upstream oid）、
   `REBASE_TODO`（剩余序列，首行=当前）、`ORIG_HEAD`（rebase 前 HEAD）；工作区 marker、index
   stage 1/2/3、二进制/delete-modify 处理同 cherry-pick/merge；marker 目标标签是 **orig 的 64 位
   oid**，`VCS_MERGE_CONFLICT_STYLE=diff3` 同样生效（`code_vcs_rebase_report` 显式读 style）。
   `at=<orig>` = 触发冲突的原提交 oid。
6. **`--continue`**（[:2176-2300](../../src/code/code_vcs_merge.cpp)）：
   ```text
   no rebase in progress → unmerged index entries remain →
   ORIG_HEAD / REBASE_UPSTREAM / REBASE_HEAD 读取与校验 →
   REBASE_TODO 非空、首行 == REBASE_HEAD（否则 "rebase state mismatch: ..."）→
   读当前 orig 的 author/message → stage0 tree → 单父 commit → ref/reflog →
   vcs_rebase_continue=ok commit=<new> →
   按 TODO[1..] 续放：全部干净 → 清状态 + vcs_rebase=ok type=rebase commits=N from=<old> to=<new>；
   再冲突 → 更新 REBASE_HEAD/TODO 并输出 vcs_rebase=failed conflicts=N at=<orig>
   ```
   注意 `--continue` **先打印当前提交的 continue 行**，再打印最终 rebase 汇总（或下一处冲突）；
   两个输出都属契约。
7. **`--abort`**（[:2120-2171](../../src/code/code_vcs_merge.cpp)）：读 `ORIG_HEAD` → 当前 HEAD tree
   → `materialize(当前 HEAD → ORIG_HEAD tree)`（工作区 + L1 index）→ 若 head != ORIG_HEAD 则
   `update_ref_atomic` 把当前分支/detached HEAD 移回（reflog `rebase: abort`）→ 清四个状态文件 →
   `vcs_rebase_abort=ok commit=<orig_head> files=N`（N = ORIG_HEAD tree 文件数）；不做 dirty 检查。
8. **空集合/空提交**：TODO 为空被 up-to-date 分支拦截；单个提交重放结果为「树与当前 HEAD 相同」
   时**仍会生成空 commit**（无 `--allow-empty` 判定，也不跳过），见 §5 #6。
9. **写序（单步干净）**：merge → dirty 检查 → 写 tree/commit 对象 → 物化工作区/index → 原子
   ref/reflog → 写 `REBASE_HEAD`/`REBASE_TODO` 供下一步；冲突时先写工作区/index 再写状态文件，
   最后打印冲突行（P113 契约：状态写完才输出汇总）。
10. **输出契约**：

| 场景 | stdout | stderr | exit |
| --- | --- | --- | --- |
| up-to-date | `vcs_rebase=ok type=up-to-date` | — | 0 |
| fast-forward | `vcs_rebase=ok type=fast-forward` | — | 0 |
| 全部重放成功 | `vcs_rebase=ok type=rebase commits=N from=<old> to=<new>` | — | 0 |
| 冲突 | 每路径 `vcs_rebase_conflict <path>` + `vcs_rebase=failed conflicts=N at=<orig>` | — | 1 |
| `--continue`（当前提交成功） | `vcs_rebase_continue=ok commit=<new>` | — | 0 |
| `--continue`（全部完成） | 上述行 + `vcs_rebase=ok type=rebase commits=N from=<old> to=<new>` | — | 0 |
| `--abort` | `vcs_rebase_abort=ok commit=<orig_head> files=N` | — | 0 |
| 无状态 continue/abort | — | `vcs_error: no rebase in progress` | 1 |
| 进行中 merge/cherry-pick/rebase 时再发起 | — | 对应 `... in progress (use ... --continue or --abort)` | 1 |
| 参数/上游解析失败 | — | `vcs_error: <原因>` | 1 |

### 2.6 commit / checkout / 跨状态守卫

**现状**（P115/P116）：`commit` 在 `MERGE_HEAD` 存在时由 **commit worker** 拒绝
（[code_vcs_commit.cpp:292-296](../../src/code/code_vcs_commit.cpp)）：
`vcs_error: merge in progress (use merge --continue or --abort)`；`checkout` 在 **tree worker**
拒绝（[code_vcs_tree.cpp:696](../../src/code/code_vcs_tree.cpp)）：
`vcs_error: merge in progress (use merge --abort)`。

**P117 扩展**：

| 命令 | 检查顺序 | 命中时 stderr（`vcs_error:` 前缀由 `code_vcs_error` 统一加） | 副作用 |
| --- | --- | --- | --- |
| `vcs commit` | ① `CHERRY_PICK_HEAD` ② `REBASE_HEAD`/`REBASE_TODO`（命令层）→ ③ merge（worker 内 `MERGE_HEAD`） | ① `cherry-pick in progress (use cherry-pick --continue or --abort)` ② `rebase in progress (use rebase --continue or --abort)` ③ `merge in progress (use merge --continue or --abort)` | 无（不写对象/ref） |
| `vcs checkout` | 同上 | ①②同上；③ `merge in progress (use merge --abort)` | 无（不移动工作区） |
| `vcs cherry-pick`（非 continue/abort） | ① merge ② rebase ③ cherry-pick | ①②③ 对应 `merge/rebase/cherry-pick in progress (use ... --continue or --abort)` | 无 |
| `vcs rebase`（非 continue/abort） | ① merge ② cherry-pick ③ rebase | 同上 | 无 |
| `vcs merge` | **不检查** cherry-pick/rebase（P116 行为） | — | — |

- 三种状态文件正常互斥；跨状态守卫由 cherry-pick/rebase 子命令在 `find_repo` 后、参数解析后检查
  （[:2368-2383](../../src/code/code_vcs_merge.cpp)、[:2476-2490](../../src/code/code_vcs_merge.cpp)）；
  `commit`/`checkout` 的守卫在命令层薄包装（worker 文件不改）。
- `add`/`status`/`diff` 在三种冲突态照常工作（`add` 逐路径解决、`status` 用 `UU/AA/DU/UD` 冲突码；
  复用 P114 语义，[code_vcs_commit.h:33-36](../../src/code/code_vcs_commit.h) 的既有说明同步更新）。
- `cherry-pick --continue|--abort`、`rebase --continue|--abort` 不受守卫影响（不同子命令）。

### 2.7 输出契约与行为冻结

| 面 | P117 后的契约 |
| --- | --- |
| `vcs_*` stdout（既有命令） | **全部冻结**（P106–P116 smoke 549 条断言的逐字节/正则契约）；唯一新增段落是 `vcs help` 的 **14 行** |
| `vcs_*` stdout（新命令） | 只输出 §2.4/§2.5 表里的 `vcs_cherry_pick*`/`vcs_rebase*` 行；每个结果一行、无额外诊断 |
| `vcs_error:`/`vcs_warn:` stderr | 冻结；**新增**：守卫三条（commit/checkout × 两种新状态、cherry-pick/rebase 跨状态各三条）、两条「no ... in progress」、参数/解析/状态损坏错误（都走既有 `vcs_error:` 格式） |
| 退出码 | 现有语义冻结；新命令：成功 0、冲突 1、无状态/参数错误/脏工作区 1 |
| `vcs help` | **+14 行**：commit 守卫 1 行、checkout 守卫 1 行改写、cherry-pick 7 行、rebase 6 行；其余行逐字节不变 |
| `.code/` 既有文件 | 冻结：`objects/`、`refs/`、`HEAD`、`index`（文本 L1 / DIRC v2）、`logs/`、`MERGE_*` 字节格式不变；**新增**六类 `CHERRY_PICK_*`/`REBASE_*` 小文件（§2.3） |
| 对象 oid | 冻结：既有对象的 blob/tree/commit 字节不变；新提交按 git 语义（author 原文 + 当前 committer + 单父）产生，同输入 ⇒ 同 oid |
| 动作表 / `main_return_value` | 冻结：`vcs` 仍 `BIT20`、`CODE_ACTION_COUNT`=21；`run()` 设返回码 |
| 工作区冲突文件 | 沿用 P113/P116：默认 2-way marker（三命令共用 `conflict_state_write`，diff3 由 env 选择） |
| 平台 | Windows 分支实测；Linux 分支只编译未运行（P106–P116 同样限制） |

### 2.8 行数预算 / 实现快照

| 文件 | P116 基线（2026-12-01 04:01） | P117 实现快照（2026-12-01 04:52） | 变化 |
| --- | --- | --- | --- |
| `code_vcs.cpp` | **1,367** | **1,426** | +59（守卫 + help + 分派 + 两个薄包装） |
| `code_vcs.h` | **153** | **166** | +13（2 个 `cmd_*` 声明 + P117 注释） |
| `code_vcs_merge.cpp` | **1,487** | **2,578** | +1,091（单父重放引擎/状态/两子命令体/共用冲突写侧） |
| `code_vcs_merge.h` | **108** | **163** | +55（usage/状态文件宏/冲突 kind/声明） |
| tree/commit/index/odb/refs 五个 worker（10 文件） | 同 [113](113-p116-merge-worker-diff3.md) §2.8 | **零改动** | 0（守卫在命令层，不动 worker） |
| **合计** | 7,791（14 个文件） | **9,009**（14 个文件，+1,218 / +15.6%） | 只改 4 个文件，**不新增文件** |

- **build 源列表 33 不变**（[build.ps1](../../ai/code-package/validation/build.ps1)/
  [build_gen.ps1](../../ai/code-package/validation/build_gen.ps1) 各 33 条 `$sources` 项），
  `src/code/Makefile` 通配无需改。
- `vcs help` printf 行数 **28 → 42（+14）**，是默认路径唯一的 stdout 段落变化。
- 行数/行号口径：取自 2026-12-01 04:52 实现轮最终快照（task-111 complete）；若 Lead 集成时
  再修补，以代码为准（§4.1/§4.6）。

---

## 3. 使用示例

> 以下 `vcs ...` 均指 `code_cli.exe vcs ...`；`$` 前缀的是命令，紧跟的 `vcs_*` 行是**按契约应出现**
> 的输出（逐字节以实现轮为准；`<...>` 为字段占位）。身份用 `VCS_AUTHOR_*` 固定，便于复现 oid。

### 3.1 cherry-pick（干净重放）

```bash
$ vcs init .
$ ... 在 master 上提交 base（VCS_AUTHOR_NAME=smoke / EMAIL / DATE 固定）
$ vcs branch feature && vcs checkout feature
$ ... 在 feature 上提交一个改动（author=smoke / date 固定）
$ vcs checkout master
$ vcs rev-parse feature            # => vcs_rev=<feature-oid>
$ vcs cherry-pick feature
vcs_cherry_pick=ok commit=<new-oid> source=<feature-oid> parents=1
$ vcs log
vcs_log sha=<new-oid> tree=<tree> parents=1 author=smoke <smoke@example.com> 1700000000 +0800 subject=<原消息>
```

- 新提交的 `author` 行 = 被 cherry-pick 提交的 author（含日期/时区），`committer` 行 = 当前
  `VCS_AUTHOR_*`；因此与 git 同配置的 `git cherry-pick` 应产生相同 oid（§4.3）。
- reflog 追加一条 `... cherry-pick: <subject>`（[code_vcs_merge.cpp:2397-2404](../../src/code/code_vcs_merge.cpp)）。

### 3.2 cherry-pick `--no-commit`

```bash
$ vcs cherry-pick feature --no-commit     # 或 -n
vcs_cherry_pick=ok staged=1 commit=none
$ vcs rev-parse HEAD              # 不变（输出旧 oid）
$ vcs status --porcelain
vcs_status_line A  <path>         # 或 M  视改动类型
vcs_status=ok staged=1 unstaged=0 untracked=0
```

### 3.3 cherry-pick 冲突 → 解决 → `--continue`

```bash
$ vcs cherry-pick conf
vcs_cherry_pick_conflict a.txt
vcs_cherry_pick=failed conflicts=1
# exit 1；工作区 a.txt 含 <<<<<<< ours / ======= / >>>>>>> <conf-oid>
# .code/CHERRY_PICK_HEAD/CHERRY_PICK_MSG 存在
$ vcs ls-files --stage
vcs_ls_files_line 100644 <base-oid>   1 a.txt
vcs_ls_files_line 100644 <ours-oid>   2 a.txt
vcs_ls_files_line 100644 <theirs-oid> 3 a.txt
$ vcs checkout master             # 拒绝：cherry-pick in progress (use cherry-pick --continue or --abort)
$ vcs commit -m blocked           # 拒绝：同上
$ ... 编辑 a.txt 解决冲突 ...
$ vcs add a.txt
$ vcs cherry-pick --continue
vcs_cherry_pick_continue=ok commit=<new-oid>
$ vcs log                         # 新提交：parents=1、author=原提交、subject=原消息
```

### 3.4 cherry-pick `--abort`

```bash
$ vcs cherry-pick --abort
vcs_cherry_pick_abort=ok, files=N     # 注意 "ok," 的逗号是冻结字面量
$ vcs status --porcelain
vcs_status=ok staged=0 unstaged=0 untracked=0
```

### 3.5 rebase（up-to-date / fast-forward / 线性重放）

```bash
$ vcs rebase master
vcs_rebase=ok type=up-to-date            # master 已在 HEAD 祖先里
$ vcs rebase feature                     # HEAD 是 feature 祖先 ⇒ 快进到 feature
vcs_rebase=ok type=fast-forward
$ vcs checkout feature2                  # feature2 在旧 base 上提交 2 个
$ vcs rebase master
vcs_rebase=ok type=rebase commits=2 from=<old-head> to=<new-head>
$ vcs log                                # 两个提交被重放到 master 之上：parents=1、author 保留
```

### 3.6 rebase 冲突 → 解决 → `--continue`

```bash
$ vcs rebase master
vcs_rebase_conflict a.txt
vcs_rebase=failed conflicts=1 at=<orig-oid>
# exit 1；.code/REBASE_HEAD/REBASE_UPSTREAM/REBASE_TODO/ORIG_HEAD 存在
# REBASE_TODO 首行 = 当前 orig；REBASE_HEAD = 当前 orig
$ vcs checkout master                     # 拒绝：rebase in progress (use rebase --continue or --abort)
$ vcs commit -m blocked                   # 拒绝：同上
$ ... 解决 a.txt ...
$ vcs add a.txt
$ vcs rebase --continue
vcs_rebase_continue=ok commit=<new-oid>   # 当前 orig 收尾
vcs_rebase=ok type=rebase commits=2 from=<old> to=<new>   # 若剩余序列全干净（否则下一处冲突行）
```

### 3.7 rebase `--abort`

```bash
$ vcs rebase --abort
vcs_rebase_abort=ok commit=<orig_head> files=N
$ vcs rev-parse HEAD                      # 回到 rebase 前
$ vcs status --porcelain
vcs_status=ok staged=0 unstaged=0 untracked=0
```

### 3.8 无状态错误 / 跨状态守卫

```bash
$ vcs cherry-pick --continue
vcs_error: no cherry-pick in progress     # stderr；exit 1
$ vcs rebase --abort
vcs_error: no rebase in progress          # stderr；exit 1
# 冲突态中再发起另一种历史编辑：
$ vcs cherry-pick other
vcs_error: merge in progress (use merge --continue or --abort)      # 若 merge 冲突态
$ vcs rebase master
vcs_error: cherry-pick in progress (use cherry-pick --continue or --abort)   # 若 cherry-pick 冲突态
```

---

## 4. 验证

### 4.1 门禁表（Lead 集成实测回填）

| 门禁 | 期望 | 实测 |
| --- | --- | --- |
| `powershell -File ai\code-package\validation\build.ps1` | 0 error / 0 warning（**33 源，不变**） | `<!-- LEAD: build 0/0 -->` |
| `powershell -File ai\code-package\validation\build_gen.ps1` | 0 error / 0 warning（33 源 + 生成动作表） | `<!-- LEAD: build_gen 0/0 -->` |
| `powershell -File ai\code-package\validation\smoke.ps1` | 549 + 7 = **556**，fail=0（AGENTS §5 已冻结） | `<!-- LEAD: pass=556 fail=0 -->` |
| `python ai\code-package\tools\action_diff.py` | 20/20/20 不变（不动动作表） | `<!-- LEAD: action_diff=ok actions=20 enum_bits=20 table_words=20 -->` |
| `powershell -File ai\code-package\validation\vcs_oracle.ps1` | 既有对象对拍结果不变（无 git 则 skipped） | `<!-- LEAD: vcs_oracle=ok objects=... blob=ok tree=ok commit=ok -->` |
| 旧/新 exe 差分（§4.4） | 既有命令序列 **0 差异**（help 步排除；新子命令不进差分） | `<!-- LEAD: 回填命令步数与差异数 -->` |
| `python ai\code-package\tools\capability_check.py` | `total=35 supported=35 partial=0 planned=0` | `capability=ok total=35 supported=35 partial=0 planned=0`（本文实测，2026-12-01） |
| `python ai\code-package\tools\doc_links_check.py` | broken=0（本文加入后） | `doc_links=ok files=119 links=1386`（本文实测，无 broken 字段即 0；Lead 集成后复查） |
| P106–P116 旧 vcs 断言 | 549 条全绿（`help vcs usage` 起） | `<!-- LEAD: 549/549 -->` |
| git cherry-pick / rebase 对拍（§4.3） | 同身份/同时间/同消息下 commit oid 一致；冲突 marker 规约标签后内容一致 | `<!-- LEAD: pick_oracle=ok cases=N -->` |
| 独立编译（win + linux 目标） | `build.ps1` 33 源 0 warning；修改的 4 个 `.cpp/.h` 的 `x86_64-linux-musl` 单文件编译 0 warning | `<!-- LEAD: 实现轮独立编译结果 -->` |
| 实现轮自测（**非正式门禁**，04:52） | 33 TU 独立编译 0 warning；105 + 20 + 8 checks PASS（cherry-pick/rebase 干净/冲突/continue/abort/--no-commit/守卫/边界/dirty）；隔离副本 smoke 549/0；`vcs_oracle=ok`；git 2.45.2 SHA-256 对拍 oid 相同（cherry-pick `272a5e65…`、线性 rebase tip `74462b7e…`） | 实测（pick-worker，2026-12-01） |

### 4.2 smoke 新增 7 条（Lead 已集成 `vcsRepo9`）

[smoke.ps1](../../ai/code-package/validation/smoke.ps1) 新增 `$vcsRepo9`（[:1499-1544](../../ai/code-package/validation/smoke.ps1)），
固定 `VCS_AUTHOR_*`（author/committer 可复现），共 **7** 条 `Check`：既有 **549 → 556**
（+7；任务合同写 6 条，Lead 集成时多写「`vcs rebase fast-forward`」一条，AGENTS §5 已冻结
`pass=556 fail=0`）。

| # | 断言标签（smoke.ps1） | 构造 | 断言字面量（已集成代码） |
| --- | --- | --- | --- |
| 1 | `vcs cherry-pick clean` | master base + side 一次提交；master 上 `cherry-pick side` | exit 0、`vcs_cherry_pick=ok commit=[0-9a-f]{64} source=` 且 `parents=1` |
| 2 | `vcs rebase linear` | topic 在旧 master 上提交，master 前进后 `rebase master` | exit 0、`vcs_rebase=ok type=rebase commits=1` |
| 3 | `vcs rebase fast-forward` | master 是 topic 祖先时 `rebase topic` | exit 0、`vcs_rebase=ok type=fast-forward` |
| 4 | `vcs cherry-pick conflict` | 两侧改 `a.txt` 不同内容后 `cherry-pick conf` | exit≠0、`vcs_cherry_pick=failed conflicts=1` |
| 5 | `vcs cherry-pick abort` | 冲突态 `cherry-pick --abort` | exit 0、`vcs_cherry_pick_abort=ok` |
| 6 | `vcs rebase conflict` | `rebase conf` 冲突 | exit≠0、`vcs_rebase=failed conflicts=1 at=` |
| 7 | `vcs rebase abort` | 冲突态 `rebase --abort` | exit 0、`vcs_rebase_abort=ok` |

- 七条都只读工作区/index/`.code` 状态与命令输出，不替换旧断言；`Check` 计数 **549 → 556**。
- smoke **未覆盖**（由实现轮自测与 §2 契约覆盖）：`--no-commit`、`--continue`、无状态错误、
  `commit`/`checkout` 守卫、跨状态守卫、diff3 marker、detached HEAD、dirty 拒绝。
- 段末 `Remove-Item vcsRepo9` 与 `VCS_AUTHOR_*` 清理，不污染后续段。

### 4.3 与 git 对拍方法

**环境**：Windows + git **2.45.2.windows.1** + `code_cli.exe`（P117 构建）+ 固定身份/时间
（`VCS_AUTHOR_*` 与 `GIT_AUTHOR_*`/`GIT_COMMITTER_*` 一一对应，日期用 `1700000000 +0800`）。

**cherry-pick 对拍（commit oid）**：

1. git 侧 `git init --object-format=sha256`，固定 `GIT_AUTHOR_NAME/EMAIL/DATE` 与
   `GIT_COMMITTER_NAME/EMAIL/DATE`，构造同 DAG/同内容/同 message 的 `base` 与 `feature` 提交。
2. vcs 侧用 `VCS_AUTHOR_*` 构造同 DAG/内容/message（P107 起 tree/commit payload 与 git sha256
   同字节）。
3. `git cherry-pick feature` 与 `vcs cherry-pick feature`；比较新 commit oid：
   `git rev-parse HEAD` vs `vcs rev-parse HEAD`；再比 `git cat-file -p` 与 `vcs cat-file -p` 的
   author/committer/parent/message 行。
4. 判据：oid 一致；author 行 = 原提交（日期/时区原文），committer 行 = 当前固定 ident。
   注意 git 的 `CHERRY_PICK_HEAD`/`MERGE_MSG` 与本实现的 `CHERRY_PICK_*` 文件无关（只比对象与 ref）。

**rebase 对拍（重放链 oid）**：

1. 同 DAG；`git rebase master` 与 `vcs rebase master` 分别在两个隔离仓库执行；固定
   `GIT_COMMITTER_DATE`（否则 committer 时间不同 oid 必然不同）。
2. `git log --format=%H`（first-parent）与 `vcs rev-list`/`vcs log` 逐项比较；同时比较每个提交的
   author 行（应逐字节等于 rebase 前）与 parent（单父、接在当前 HEAD 上）。
3. 判据：重放链 oid 逐项一致；`vcs_rebase=ok type=rebase commits=N` 与 git 重放数量一致
   （注意 git rebase 默认会跳过「空 diff」提交，本实现不会，见 §5 #6——对拍需避免空提交用例）。
   **不比较** reflog 行数与 ref 更新时机（本实现先重置到 upstream、再逐提交移动，§1.5 #3）。

**冲突对拍**：

1. 同 DAG 制造同文件冲突；git 用 `git cherry-pick`/`git rebase` 后读工作区文件与
   `git ls-files -u`；vcs 读工作区文件与 `vcs ls-files --stage`。
2. 标签规约：`<<<<<<< HEAD` → `<<<<<<< ours`；`>>>>>>> <short-oid|rev>` 统一为
   `>>>>>>> <orig-oid>` 后再逐行 diff；index 只比 stage/oid/path（不比 stat 字节与扩展段）。
3. 判据：规约后文件内容逐行一致、stage 集合一致；`vcs_cherry_pick_conflict`/`vcs_rebase_conflict`
   的路径集合与 git 的 unmerged 路径一致；`at=<orig>` 与 git 停下的提交一致。

**边界**：root 提交 cherry-pick（无 base）、`--no-commit`、up-to-date、fast-forward、rebase 冲突后
`--continue` 再冲突、`--abort` 恢复；不纳入对拍：空提交（§5 #6）、多父提交重放（§5 #1）、CRLF（§5 #17）。

**实现轮对拍证据（2026-12-01 04:52，pick-worker）**：按上述方法在本机 git 2.45.2 SHA-256 仓库
完成干净场景对拍——cherry-pick 干净 commit oid 与 git 相同（`272a5e65…`），线性 rebase 最终
tip oid 与 git 相同（`74462b7e…`）；**仅覆盖干净场景**（author/committer/消息/链），冲突 marker
的标签规约逐行 diff 与 `ls-files -u` 对照由 Lead 集成时补（§4.6）。

### 4.4 旧/新差分（既有路径零回归）

1. **保留旧 exe**：P116 门禁通过的 `code_cli.exe` 复制为 `code_cli_old.exe`；新 exe 由 P117 源构建。
2. **同一工作区双跑**：沿用 P115/P116 的差分序列（102 命令步 + 写文件步 + 二进制步），
   既有命令（含 merge/continue/abort、status/diff、checkout、commit）old/new 各跑一遍，比较
   stdout/stderr 字节 + 退出码 + 捕获的 64-hex oid。
3. **P117 预期**：默认路径 0 差异；唯一差异是 `vcs help` 新增 14 行 → `help_steps_excluded=1`。
   `cherry-pick`/`rebase` 步旧 exe 不认识（`unknown subcommand`），**不进差分**，由 smoke 7 条与
   §4.3 对拍覆盖。
4. **覆盖边界（如实）**：差分只证明命令序列级行为一致，不覆盖并发（同 ref 两进程）、崩溃窗口
   （rebase 重置/逐提交 ref 移动的中间态）、文件系统差异（大小写/长路径/非 ACP 字符）；
   P115/P116 的差分脚本仍未固化（§6 #8）。

### 4.5 实现与本文实测（doc-worker41，2026-12-01 04:5x）

- **只读核对基线**（P116 工作区快照 2026-12-01 04:01）：`code_vcs.cpp` **1,367 行**、
  `code_vcs.h` **153 行**、`code_vcs_merge.cpp` **1,487 行**、`code_vcs_merge.h` **108 行**；
  smoke **549**（`Check` 计数实测）；`build.ps1`/`build_gen.ps1` 各 **33** 条源；
  `doc_links=ok files=118 links=1303`（本文加入前）。
- **P117 实现+验证快照**（2026-12-01 **04:52**，工作区、未提交；pick-worker 完成、task-111
  complete）：`code_vcs.cpp` **1,426 行**、`code_vcs.h` **166 行**、`code_vcs_merge.cpp`
  **2,578 行**、`code_vcs_merge.h` **163 行**；4 文件合计 **4,333 行**（+1,218）；build 33 源不变；
  help printf **42 行**（+14）；新函数/状态文件/输出行按 §2 自代码核对
  （`cmd_cherry_pick` :2310、`cmd_rebase` :2413、`conflict_state_write` :970、pick 前 dirty
  :2385-2387、守卫 :2368-2383/:2476-2490 等）。
- **实现轮验证证据（非正式门禁）**：33 TU 独立编译 0 warning；自测 **105 + 20 + 8** checks 全 PASS
  （干净/冲突/continue/abort/`--no-commit`/无状态/守卫/边界/detached HEAD/diff3/dirty）；隔离副本
  smoke **pass=549 fail=0**；`vcs_oracle=ok`；git 2.45.2 SHA-256 对拍 oid 相同
  （cherry-pick `272a5e65…`、线性 rebase tip `74462b7e…`）；`%TEMP%` 全隔离、未覆盖共享
  `code_cli.exe`。
- **Lead 集成轮**：`smoke.ps1` 已新增 `vcsRepo9` 7 条断言（**549 → 556**，AGENTS §5 冻结
  `pass=556 fail=0`）；官方 build/smoke/差分/对拍结果由 Lead 回填（§4.1）。
- **capability.json 改后**：`python -c "import json; json.load(...)"` 通过（`items=35`），
  `vcs-object-store` note 末尾为 `; P117 cherry-pick/rebase`；
  `python ai\code-package\tools\capability_check.py` →
  `capability=ok total=35 supported=35 partial=0 planned=0`。
- **doc_links（本文加入后）**：`doc_links=ok files=119 links=1386`（无 broken，实测）。

### 4.6 待 Lead 回填清单

1. `build.ps1`/`build_gen.ps1` 0 error / 0 warning（**33 源不变**）官方结果；
2. `smoke.ps1` **pass=556 fail=0** 官方运行结果（7 条标签已集成，§4.2）；
3. §4.3 git cherry-pick/rebase 对拍的正式扩展结果（冲突 marker 规约标签逐行 diff、`ls-files -u`
   对照、用例数；干净场景 oid 已由实现轮对拍通过）；
4. §4.4 旧/新差分官方结果（命令步数、`help_steps_excluded=1`、differences=0）；
5. `action_diff` 20/20/20、`vcs_oracle.ps1` 不变、Linux 分支编译 0 warning；
6. `doc_links` broken=0 与 capability note 集成后复查（35/35/0/0）；
7. `vcs help` 14 行的最终文案与旧/新差分中 help 步的排除步数；
8. 若 Lead 集成时对实现做修补，行号以最终代码为准（§2.2/§2.3/§2.8）。

---

## 5. 限制（如实）

1. **rebase 只支持第一父线性历史**：重放集合 = HEAD 第一父链上、merge base 之后的提交；merge
   commit 的**多父拓扑不保留**（作为单父提交重放其 tree），无 `--rebase-merges`；第一父链走不到
   merge base（异常/无关历史）会报 `upstream is not an ancestor of HEAD` / `refusing to rebase
   unrelated histories`。
2. **无交互式 rebase**：无 `-i`，无 pick/edit/reword/squash/fixup/drop、无排序/压缩/改写消息；
   `REBASE_TODO` 只是内部续放清单，不是用户可编辑的 todo 文件。
3. **无 `--onto`**：只支持 `rebase <upstream>` 一参数形式；无 `--root`/`--fork-point`/`--keep-base`/
   `--autostash`。
4. **无 autosquash**：不识别 `fixup!`/`squash!` 前缀，无 `--autosquash`。
5. **无 `--skip`**：冲突只能 `--continue` 或 `--abort`；跳过当前提交需 abort 后手工重来
   （P116 §6 #1 的第三入口未落）。
6. **空提交不跳过/不拒绝**：重放或拣选后的树若与当前 HEAD 相同，仍会生成空 commit
   （没有 `--allow-empty` 判定、也没有 git 的空提交跳过逻辑）；git 对 rebase/cherry-pick 的空
   提交有专门提示/跳过，对拍时需回避。
7. **cherry-pick 固定第一父、无更多选项**：无 `-m`（选父）、`-x`（追加 cherry picked from 行）、
   `-e`（编辑消息）、`--ff`、`--allow-empty`、`--signoff`；`-n` 是 `--no-commit` 的别名。
8. **rebase 的 ref 移动时机与 git 不同**：先重置到 upstream（reflog `rebase: start at ...`），
   再逐提交原子前移并能中断续放；git 用 detached HEAD 中间态、结束一次更新。中断窗口内分支已指向
   部分重放结果，恢复只能靠 `ORIG_HEAD` + `rebase --abort`；并发/崩溃语义比 git 弱。
9. **状态文件是自研扁平格式**：`CHERRY_PICK_MSG`/`REBASE_TODO`/`ORIG_HEAD` 与 git 的
   `MERGE_MSG`/`rebase-merge/` 目录不兼容；不写 git 的 `rebase (start/finish)` reflog 文案；
   `REBASE_TODO` 的撕裂状态只能靠 `REBASE_HEAD`/`REBASE_TODO` 存在性与首行一致性检测。
10. **跨状态守卫不对称**：cherry-pick/rebase 在 merge/对端进行中会拒绝；`commit`/`checkout`
    在三种状态都拒绝；但 **`vcs merge` 本身仍不检查** cherry-pick/rebase 状态（P116 未扩范围），
    理论上可在进行中的 pick 上再发起 merge。
11. **无 `add -u`/`rerere`**：冲突解决仍是逐路径 `add`（P114 语义）；无自动 stage 已解决路径、
    无冲突解决记忆，`--continue` 只查 index stage、不扫描工作区残留 `<<<<<<<`。
12. **冲突 marker 标签与 git 不同**（P113 起）：`<<<<<<< ours`/`>>>>>>> <orig-oid>`（64 位 oid）
    vs git 的 `<<<<<<< HEAD`/`>>>>>>> <short-oid|rev>`；对拍必须规约（§4.3）。
13. **`VCS_MERGE_CONFLICT_STYLE=diff3` 对三种冲突写侧都生效**：三个命令共用
    `conflict_state_write`，env 非法值在冲突写侧报错；clean/up-to-date/fast-forward/`--no-commit`
    干净路径不读该 env。
14. **消息/作者来源固定**：`--continue` 的 message 取 `CHERRY_PICK_MSG` 优先、否则从源提交重读；
    无编辑器、无 `-m` 改写；author 固定原提交，无 `--reset-author`。
15. **无补丁族/远程族**：无 `stash`/`apply`/`am`/`format-patch`（P110 §6 仍缺）、无
    `remote`/`fetch`/`push`/`clone`/`pull`（P103 R6）；无 packed-refs、ref 删除/改名。
16. **index 仍双编码**：常态文本 L1、冲突态 DIRC v2；无 stat cache、`index --upgrade`、
    `ls-files -u/--unmerged`（用 `ls-files --stage` 代替）；index 写侧未拆 worker。
17. **对象/refs 限制沿 P106–P116**：无 packfile/zlib/可执行位（恒 100644）/符号链接/mode 变体；
    `update_ref_atomic` 仍 lock+rename（旧值只用于 reflog，非真 CAS）。
18. **平台未验证**：Windows 分支实测；Linux 只编译未运行；CRLF 文件 marker 行恒 LF（P113 遗留）；
    长路径/非 ACP 字符受 P106–P116 同样限制。
19. **不落 SQL / 不联动 tree-opt / 不改动作表**：P117 不新增 `code_v3_*` 表；`vcs` 仍 `BIT20`；
    64 个壳类保持空壳（cherry-pick/rebase 也没有对应壳类实现，语义在 vcs 子命令内）。
20. **无 oracle 脚本落地**：§4.3 的 git 对拍是手工方法，未固化为 `vcs_pick_oracle.ps1`；
    P115/P116 的差分脚本也未固化（§6 #8）。
21. **文档索引/归档未同步**：README/DEVELOPER-GUIDE/AGENTS §5/104 §7/108–113 §7 的 smoke/
    capability/文档索引数字由 Lead 集成时统一回填（本文写域外）。
22. **实现轮自测不是正式门禁**：P117 实现轮的 build/smoke/对拍快照由实现轮与 Lead 回填；
    官方 build/smoke/oracle 以 `<!-- LEAD: -->` 为准。
23. **pick 前要求工作区/index 干净**：cherry-pick 在写任何 marker/状态**之前**对 HEAD tree 做
    dirty 检查（未跟踪/已暂存/未暂存修改 → `local changes would be overwritten`，exit 1）；
    rebase 在重置到 upstream 前对 upstream tree 检查、每个重放步再对结果检查。因此脏工作区下
    即使「会冲突」也**不会**进入冲突态；rebase 中途若后续 pick 新增的文件与**未跟踪文件**冲突，
    会在重放中途中止并保留 `REBASE_*` 状态（可 `--abort`，不丢数据）。
24. **无 `rm`/`mv` 命令**：delete/modify 冲突仍按 P113 契约保留存活侧并写 stage 1/2/3，
    但仓库没有 `vcs rm` 可自动 stage 删除侧，需用户手工 `add`/删除文件后 `--continue`。
25. **对拍/验证覆盖边界**：实现轮 git 对拍只覆盖**干净场景**（cherry-pick oid、线性 rebase tip
    oid）；冲突 marker 的标签规约逐行 diff、`ls-files -u` 对照、CRLF、多父、空提交等未纳入
    自动对拍；smoke 7 条也不覆盖 `--no-commit`/`--continue`/守卫/diff3。

---

## 6. P118 建议

1. **remote 族 fetch/push**（P116 §6 #3 顺延）：最小 `remote`/`fetch`/`push`（本地路径协议或
   file:// 骨架），依赖 refs CAS/远端 ref 命名空间；packfile/压缩作为后续轮。
2. **index worker（写侧）**（P115 §6 #2、P116 §6 #2 顺延）：把 `save_index`/冲突态 DIRC v2 写/
   `add` 的 stage 处理、stat cache、`ls-files -u/--unmerged`、`index --upgrade` 收进
   `Ccode_vcs_index`，统一文本/二进制两种编码；为 diff 三侧输出与 rebase 期间的 index 语义铺路。
3. **status/diff worker 拆分**（104 §5.2 主线）：把 `status_porcelain`/`walk_status`/`cmd_diff`
   （[code_vcs.cpp:720-921](../../src/code/code_vcs.cpp)）拆成 `Ccode_vcs_status`，让
   `code_vcs.cpp` 从 1,426 行向 800 行阈值靠近；顺带统一 `CcodeVcs*` 命名（104 决策与
   `Ccode_vcs_*` 的偏差，[113](113-p116-merge-worker-diff3.md) §1.5 #4）。
4. **gc/reflog 增强**（103 R7）：`gc`（不可达对象清理 + count-objects，不 repack）、
   `reflog [show|expire]`（读 `.code/logs/HEAD`）、`MERGE_MODE`/`ORIG_HEAD` 语义补全、
   `checkout --ours/--theirs`、`add -u` 自动 stage 已解决路径。
5. **cherry-pick/rebase 增强**：`--skip`、`--onto`、`--allow-empty`、空提交跳过、`-x`/`-e`、
   `-m` 选父、`-i` 的最小 pick 列表（REBASE_TODO 用户可编辑）、rebase 中间态改用 detached HEAD
   对齐 git、`--rebase-merges`（保留多父拓扑）。
6. **跨状态守卫补全**：`merge <new-target>` 及 `merge` 本身在 cherry-pick/rebase 进行中拒绝；
   `commit --no-edit` 收尾；三种状态文件互斥的强校验。
7. **冲突风格产品化**（P116 §6 #5）：读 `.code/config` 的 `merge.conflictStyle`（或
   `--conflict-style`），支持 `zdiff3`，env 保留为覆盖入口；对齐 CRLF marker（P113 遗留）。
8. **差分/对拍/单测固化**：把 P115 `diff_p114.ps1`、P116 diff3 对拍、P117 cherry-pick/rebase
   git 对拍固化为 `ai/code-package/validation/vcs_split_diff.ps1` / `vcs_pick_oracle.ps1`
   （old-exe/git 缺失时 skipped），纳入 `tools_check`；`CODE_VCS_MERGE_TEST` 等守卫 `main`
   补 cherry-pick/rebase 场景单测（干净/冲突/continue/abort/守卫/多提交重放/root 提交/空提交）。
9. **文档/归档同步**：README/DEVELOPER-GUIDE/AGENTS §5/104 §7/108–113 §7 的 smoke 556、
   capability note、文档索引 01–114 统一回填；本文 §2.8 的行数表已按 04:52 快照核对。

---

## 7. 版本

| 项 | 值 |
| --- | --- |
| 轮次 | **P117**（`vcs cherry-pick`/`vcs rebase`：单父重放、author 保留 + committer 更新、`CHERRY_PICK_HEAD`/`CHERRY_PICK_MSG` 与 `REBASE_HEAD`/`REBASE_UPSTREAM`/`REBASE_TODO`/`ORIG_HEAD` 状态、continue/abort、commit/checkout 守卫扩展与跨状态守卫；**不新增源文件**，build 33 源不变） |
| 新增 | `doc/code-database/114-p117-cherry-pick-rebase.md`（本文，doc-worker41，task-110） |
| 修改 | `ai/code-package/validation/capability.json`：`vcs-object-store` note 追加 `; P117 cherry-pick/rebase`（条目 35 不变，35/35/0/0） |
| 实现（写域外，P117 快照 2026-12-01 04:52） | 修改 `src/code/code_vcs.cpp`（1,426 行）、`src/code/code_vcs.h`（166 行）、`src/code/code_vcs_merge.cpp`（2,578 行）、`src/code/code_vcs_merge.h`（163 行）共 4 个文件（合计 4,333 行，+1,218）；`build.ps1`/`build_gen.ps1` 源列表 33 不变；`smoke.ps1` 由 Lead 加 7 条断言（`vcsRepo9`，549→556）；行号以实现轮最终代码为准 |
| capability_check | `capability=ok total=35 supported=35 partial=0 planned=0`（doc-worker41 实测，2026-12-01） |
| doc_links_check | `doc_links=ok files=119 links=1386`（doc-worker41 实测，无 broken；Lead 集成后复查） |
| smoke | 549 + 7 = **556**（AGENTS §5 已冻结 `pass=556 fail=0`；官方运行结果 `<!-- LEAD: pass=556 fail=0 -->`） |
| build | `<!-- LEAD: build/build_gen 0 error 0 warning，33 源 -->` |
| 旧/新差分 | `<!-- LEAD: 既有命令序列 0 差异（help 步排除 1 步、+14 行） -->` |
| git 对拍 | 实现轮干净场景：cherry-pick oid 与线性 rebase tip oid 均与 git 2.45.2 SHA-256 相同（`272a5e65…` / `74462b7e…`）；冲突标签规约对拍 `<!-- LEAD: pick_oracle=ok cases=N -->` |
| vcs_oracle | `<!-- LEAD: vcs_oracle=ok ...（无 git 则 skipped，不算失败） -->` |
| 实现轮自测 | 33 TU 独立编译 0 warning；105 + 20 + 8 checks PASS；隔离副本 smoke **pass=549 fail=0**；`vcs_oracle=ok`；`%TEMP%` 全隔离、未覆盖共享 `code_cli.exe`（pick-worker 实测，2026-12-01） |
| commit | `<!-- LEAD: 一行英文 ≤72 字符 -->` |
| tag | `code-package-p117`（Lead 决定是否推送） |
| 实测时间/环境 | 2026-12-01（Asia/Shanghai），Windows + Python 3.12 + git 2.45.2.windows.1；capability/doc_links 由 doc-worker41 实测；P117 实现由 pick-worker 落地、Lead 集成；行号以实现轮代码为准 |
