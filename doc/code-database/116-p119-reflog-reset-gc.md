# 116 P119：`vcs reflog` / `reset` / `gc`（历史恢复与对象清理）

> **轮次**：P119 = P118 §6 #2 的「gc / reflog 增强」+ 103 §2.3/§9.5 里 P1 的 `reset`
> （工作区三档复位）落地。更早登记于
> [103-p106-git-vcs-map.md](103-p106-git-vcs-map.md) §2.3 行 137（reset）/153（gc）/154（reflog）、
> §9.5 R7 行 951（`gc` 后计数下降、reflog 行格式）与 §9.3.5 行 801-807（reflog 行格式）、
> [104-p107-code-folder-audit.md](104-p107-code-folder-audit.md) §4.5 R7（维护层）、
> [115-p118-remote-push-fetch.md](115-p118-remote-push-fetch.md) §6 #2（gc/reflog 增强顺延）。
> **任务**：P118 结束时 `vcs` 有 **23 个业务子命令 + help**、7 个 worker、远程层
> （remote/fetch/push/clone）已齐，但**历史只能看不能回退、对象只增不减**：
> (a) reflog 只写不读 —— `.code/logs/HEAD` 与 `.code/logs/refs/heads/<name>` 由
> `Ccode_vcs_refs::append_reflog` 在每次 ref 原子更新前追加（P107 起），却没有命令读它；
> (b) `reset` 缺失 —— 无法把分支/HEAD 退回某个历史提交（soft/mixed/hard 三档都没有）；
> (c) `gc` 缺失 —— fetch/clone 复制远端**全部 loose 对象**、reset 丢弃的提交、rebase/cherry-pick
> 换掉的旧提交、`hash-object -w` 写入的临时 blob 都成为不可达对象，只能手工删目录。
> P119 实际落地为：
> (a) **`Ccode_vcs_refs::read_reflog`**：读 `logs/HEAD`，再用当前分支日志补足 HEAD 日志没有的行
> （按 `old+new+ident+msg` 去重；HEAD 日志缺失/为空时直接用分支日志），
> 按 `<old> <new> <ident>[\t<subject>]` 解析，`--limit N` 只取最近 N 条；
> (b) **`vcs reset [--soft|--mixed|--hard] [<rev>]`**：默认 `--mixed`、rev 默认 `HEAD`；
> soft 只移 ref，mixed 再重置 index，hard 再物化工作区；ref/HEAD 最后经
> `update_ref_atomic` 原子移动并写 reflog `reset: moving to <rev>`；merge/cherry-pick/rebase
> 任一进行中直接拒绝（不写任何文件）；
> (c) **`vcs gc [--dry-run]`**（新增第 8 个 worker **`Ccode_vcs_gc`**）：从
> `refs/heads/*`、`refs/tags/*`、`refs/remotes/*`、HEAD 与全部 reflog 行的 old/new 出发做
> 可达性遍历（commit→tree/parent、tag→object、tree→blob/subtree），删除
> `.code/objects/<2hex>/<62hex>` 中不可达的 loose 对象并清理空分片目录，`--dry-run` 只统计；
> (d) 输出契约只**追加** `vcs_reflog*`/`vcs_reset*`/`vcs_gc*` 结果行与 `vcs help` 4 行，
> P106–P118 的 stdout/stderr/退出码/对象 oid/`.code` 既有文件字节冻结；build 源列表 **34 → 35**。
> **写域**：本文只新增；`ai/code-package/validation/capability.json` 只在 `vcs-object-store` 的
> note 末尾追加 `; P119 reflog/reset/gc`（条目数 35 不变，仍 35/35/0/0）。
> `src/code/code_vcs*`、`ai/code-package/validation/build.ps1`/`build_gen.ps1`/`smoke.ps1`
> 由 P119 实现轮与 Lead 改，本文不越界。
> **证据（P118 基线，2026-12-01 05:0x–05:1x 只读实测）**：P118 快照 `src/code/code_vcs*`
> 共 **16 个文件 10,188 行** —— `code_vcs.cpp` 1,454、`code_vcs.h` 180、
> `code_vcs_remote.cpp` 1,041、`code_vcs_remote.h` 96、`code_vcs_merge.cpp` 2,578、
> `code_vcs_merge.h` 163、`code_vcs_commit.cpp` 497、`code_vcs_commit.h` 73、
> `code_vcs_tree.cpp` 747、`code_vcs_tree.h` 101、`code_vcs_index.cpp` 1,115、
> `code_vcs_index.h` 82、`code_vcs_odb.cpp` 1,307、`code_vcs_odb.h` 137、
> `code_vcs_refs.cpp` 560、`code_vcs_refs.h` 57；`vcs` 分派 **23 个业务子命令 + help**
> （[code_vcs.cpp:163-186](../../src/code/code_vcs.cpp)）；`vcs help` **50 行 printf**
> （[code_vcs.cpp:197-250](../../src/code/code_vcs.cpp)）；smoke `Check` **562**
> （[smoke.ps1](../../ai/code-package/validation/smoke.ps1) 1,579 行，最后修改 05:10:28）；
> [build.ps1](../../ai/code-package/validation/build.ps1)/
> [build_gen.ps1](../../ai/code-package/validation/build_gen.ps1) 源列表 **34**；
> `src/code` 中 reflog 读命令 / `reset` / `gc` 命中 **0**（grep 只命中写侧注释与函数）；
> `vcs` 仍 `BIT20`、`CODE_ACTION_COUNT`=21、64 个壳类保持空壳。
> **P119 实现快照（settle-worker，2026-12-01 05:17–05:21 落盘，本文按该快照校准）**：新增
> `code_vcs_gc.cpp` **397** 行、`code_vcs_gc.h` **50** 行（build 源列表 **34 → 35**）；
> `code_vcs_refs.cpp` **560 → 658**（+98：`read_reflog` 解析）、`code_vcs_refs.h` **57 → 71**
> （+14：`code_vcs_reflog_entry` 结构与 `read_reflog` 声明）；`code_vcs.cpp` **1,454 → 1,715**
> （+261：`cmd_reflog`/`cmd_reset`/`cmd_gc` + 3 条分派 + help 4 行 + 成员接线）、
> `code_vcs.h` **180 → 199**（+19）；其余 12 个 vcs 文件零改动；**18 文件合计 11,027 行**
> （+839）；分派 **23 → 26 个业务子命令 + help**；`vcs help` **50 → 54 行 printf**；
> 行为契约见 §2，**行号以实现轮最终代码为准**（§4.5 回填清单）。
> **输出契约**：P106–P118 全部 `vcs_*` stdout/stderr 行、退出码、对象 oid、`.code/` 既有文件字节
> 冻结；P119 只**新增** `vcs_reflog_line`/`vcs_reflog=ok`、`vcs_reset=ok`、`vcs_gc=ok` 结果行、
> `vcs help` 4 行与新的删除动作（仅 `gc` 显式执行；其余命令行为不变）；`vcs` 仍 `BIT20`、
> `CODE_ACTION_COUNT`=21、64 个壳类保持空壳。

---

## 0. 结论摘要

1. **落点**：新增第 8 个 worker **`Ccode_vcs_gc`**（`src/code/code_vcs_gc.{h,cpp}`），
   `Ccode_vcs` 以值成员持有并接线（include、P119 注释、成员 `gc`、`sync_repo` 发布），
   命令层 3 个薄包装 `cmd_reflog`/`cmd_reset`/`cmd_gc` 委托或直写；**不实现 `deal_cmd`、
   不进动作表**；build/build_gen 源列表 **34 → 35**。
2. **reflog 只读**：`vcs reflog [show] [--limit N]`。来源以 `<repo>/.code/logs/HEAD` 为主；
   attached 时再读当前分支 `<repo>/.code/logs/refs/heads/<branch>`，**只把 HEAD 日志没有的行
   追加到尾部**（按 `old new ident<TAB>msg` 去重；HEAD 日志缺失/为空时整份取分支日志）。
   行格式 `<old> <new> <ident>[\t<subject>]`（`ident` = `name <email> unix tz`；损坏行
   `vcs_warn` 后跳过；整文件 ≤ 64 MiB），`--limit` 取尾部最近 N 条（仍按旧→新顺序打印）。
   逐行 `vcs_reflog_line <old> <new> <ident> <msg>`（msg 空时省略该字段）、汇总
   `vcs_reflog=ok entries=N`；无任何 reflog ⇒ `vcs_error: no reflog entries`、exit 1。
   不写 reflog、不 expire、不提供 `HEAD@{n}` 解析。
3. **reset 三档**：`vcs reset [--soft|--mixed|--hard] [<rev>]`，模式默认 `mixed`、rev 默认
   `HEAD`，选项与 rev 顺序任意；目标经既有 `resolve_commit` 解析并校验必须是 commit。
   - `--soft`：只移动当前 ref/HEAD（reflog `reset: moving to <rev>`），index 与工作区**不动**；
   - `--mixed`：再按目标 commit tree 重写 `.code/index`（L1 文本、stage 0），工作区不动；
   - `--hard`：再用 `materialize_files(old HEAD tree, target tree)` 物化工作区、删除目标 tree 中
     不存在的 tracked 文件并重写 index（覆盖未提交修改、不删 untracked）。
   写序为「先校验并展开目标 tree → 按模式写 index/工作区 → 最后 `update_ref_atomic` 移动 ref」，
   ref 是唯一原子点；attached 分支 `update_ref_atomic(refs/heads/<b>, ...)` 同时追加
   `logs/HEAD` 与 `logs/refs/heads/<b>`，detached 走 `update_ref_atomic("HEAD", ...)` 只写
   `logs/HEAD`。成功行 `vcs_reset=ok mode=<soft|mixed|hard> target=<64hex> from=<old|->`。
4. **reset 守卫**：`.code/MERGE_HEAD`、`.code/CHERRY_PICK_HEAD`、`.code/REBASE_HEAD`（或
   `REBASE_TODO`）任一存在 ⇒ `vcs_error: merge state in progress`、exit 1，**不写 ref/index/
   工作区**；与 P115/P117 的 commit/checkout 守卫同一口径（合并/拣选/变基进行中先 abort 或
   continue）。参数错误 `vcs_error: usage: reset [--soft|--mixed|--hard] [<rev>]`；未知 rev 走既有
   `vcs_error: unknown revision: <rev>`；以上 exit 1。
5. **gc 可达性**：`vcs gc [--dry-run]`。可达根 = `refs/heads/*`、`refs/tags/*`（含 annotated tag
   对象本身与其 `object` 目标）、`refs/remotes/*` 的 ref 值 + HEAD 解析出的 oid +
   `.code/logs/HEAD` 与 `.code/logs/refs/**` 下**所有文件**每行的 `<old>`/`<new>`；遍历
   commit→tree/全部 parent、tag→object、tree→每个条目的 blob/subtree；对象存在性用
   `Ccode_vcs_odb::has_object` 判定，缺失对象跳过（不因缺失而误删/失败）。
6. **gc 删除**：枚举 `<repo>/.code/objects/<2hex>/<62hex>`，只处理 2 位 fan-out 目录下 62 位
   十六进制文件名的 loose 对象；不在可达集的 `remove()`，删后尝试删除空分片目录（非空失败
   忽略）；**非对象名文件（临时/残留）不动**。输出 `vcs_gc=ok reachable=N pruned=M`；
   `--dry-run` 只遍历不删，输出 `vcs_gc=ok reachable=N pruned=0 dry_run=1`（**不报预计删除
   数**，§2.4）。非仓库/`.code/objects` 不存在 ⇒
   `vcs_error: object store not found: <path>`、exit 1；参数错误 ⇒
   `vcs_error: usage: gc [--dry-run]`、exit 1。
7. **gc 的边界（如实）**：可达根**不含** `.code/index`、`.code/MERGE_HEAD`/`CHERRY_PICK_HEAD`/
   `REBASE_HEAD`/`REBASE_TODO`/`ORIG_HEAD` 等操作状态文件，也**没有** git 的 prune 宽限期/
   `gc.pruneExpire`/`--prune=<date>`：仅被 index stage 或冲突状态引用的对象、最近刚产生但已
   不可达的对象都可能被立即删除（§5 #1–#3）。遍历**无对象数上限**（队列/可达集随对象数线性
   增长，超大仓库需先 packs），缺失对象只 warn 不中断、损坏 tree/tag 则中止且不进入删除；
   `gc` **不打包/不 repack**（无 packfile、无 delta、无 zlib），只做 loose 对象清理。
8. **复用内核（零新增对象格式）**：reflog 行格式沿用 `append_reflog`
   （[code_vcs_refs.cpp:177-216](../../src/code/code_vcs_refs.cpp)）；reset 复用
   `resolve_commit`/`read_head`/`flatten_tree`/`head_tree_files`/`load_index`/`save_index`/
   `materialize_files`/`update_ref_atomic`；gc 复用 `walk_refs`/`has_object`/
   `read_object_any`/`parse_commit`/`object_path`/`code_vcs_list_dir`；`read_reflog`
   （refs worker 新增）同时服务 `reflog` 命令与 `gc` 的 reflog 根
   （[code_vcs_refs.cpp:237-314](../../src/code/code_vcs_refs.cpp)）。
9. **崩溃一致性**：reset 先校验目标、写 index/工作区、最后移动 ref（崩溃窗口内 index/工作区
   可能已是目标而 ref 仍旧值，与 git reset 同型；不会出现 ref 指向缺失对象）；gc 只删不可达
   对象，中途失败/中断不会删除可达对象（扫描先行、删除逐文件），但**没有仓库锁**：与并发
   commit/push 竞争时存在「扫描后对象刚被引用又被删」的理论窗口（§5 #11）。
10. **输出契约**：P106–P118 的 23 个业务子命令 stdout/stderr/退出码/oid/`.code` 既有文件字节
    全部冻结；`vcs help` 只追加 4 行（reflog 1 + reset 1 + reset 说明 1 + gc 1，位置在
    `clone` 之后、`help` 之前）；`vcs` 仍 `BIT20`、`CODE_ACTION_COUNT`=21；动作表零改动
    （`action_diff` 仍 20/20/20）。
11. **门禁**：smoke 新增 5 类断言（**gc 拆成 dry-run/prune 两条 `Check`，共 6 条**）——Lead 已
    集成 `$vcsRepo11`（[smoke.ps1:1577-1604](../../ai/code-package/validation/smoke.ps1)，
    2026-12-01 05:25），smoke 源文件 `Check` 行数 **562 → 568**；AGENTS §5 已冻结
    `pass=568 fail=0`（口径与 6 条新 `Check` 一致）。build/build_gen
    **35 源 0 error / 0 warning**；`action_diff` 20/20/20 不变；`vcs_oracle.ps1` 不变；旧 562 条
    断言零回归；capability **35/35/0/0**（本文实测）；官方运行数字用 `<!-- LEAD: ... -->`
    占位（§4.1、§4.5）。
12. **不做**（P120+，见 §5/§6）：reflog 写侧/expire/`@{n}`、gc 打包/宽限期/`count-objects`/
    `fsck`/prune 时间参数、`fetch --prune`、`remote remove` 清理跟踪 ref、reset pathspec/
    `--merge`/`--keep`/`ORIG_HEAD`、packfile/packed-refs、status/diff worker 拆分、网络协议/
    认证、pull/`--force`、SQL 落库。
13. **快照口径**：本文 §2/§3 已按 2026-12-01 **05:17–05:21** 落盘的实现代码逐项校准；官方
    build/smoke/round-trip 数字由 Lead 集成后回填（§4.1、§4.5）。

---

## 1. 背景

### 1.1 P118 之后：历史可见但不可回退，对象只增不减

P106–P118 依次在 `src/code/code_vcs*` 落对象库/提交链（P106/P107）、三区 status/diff/rev-list
（P108）、branch/tag/checkout（P109）、merge（P110）、Odb/Refs 拆分（P111）、index v2 读取
（P112）、diff3 冲突与 stage（P113）、`merge --continue`（P114）、Tree/Commit worker 与守卫
（P115）、Merge worker 与 diff3 段（P116）、cherry-pick/rebase（P117）、remote/push/fetch/clone
（P118）。P118 结束时：

| 面 | P118 现状 | 证据 |
| --- | --- | --- |
| 子命令 | `init/hash-object/cat-file/rev-parse/status/write-tree/add/commit/log/diff/rev-list/branch/tag/checkout/merge/cherry-pick/rebase/read-tree/ls-files/remote/fetch/push/clone`（23 业务 + help；P119 后 26） | [code_vcs.cpp:163-186](../../src/code/code_vcs.cpp) |
| worker | `Ccode_vcs_odb`/`_refs`/`_index`/`_tree`/`_commit`/`_merge`/`_remote` 七个值成员（P119 加第 8 个 `_gc`） | [code_vcs.h:124-130](../../src/code/code_vcs.h) |
| reflog | **写侧已齐**：`append_reflog` 追加 `logs/HEAD` + `logs/refs/heads/<name>`；`update_ref_atomic` 在 ref rename 前写 reflog | [code_vcs_refs.cpp:177-216](../../src/code/code_vcs_refs.cpp)、[:218-294](../../src/code/code_vcs_refs.cpp) |
| reflog 读 | **无**：没有子命令、没有解析函数；`Ccode_vcs_commit` 注释明确 "no reflog read" | [code_vcs_commit.h:33](../../src/code/code_vcs_commit.h)、grep=0 |
| 历史恢复 | **无 `reset`**：只能 `checkout <branch|commit>`（切 HEAD）或 `merge --abort`（回 HEAD tree）；不能把当前分支退到旧提交 | [code_vcs_tree.cpp:672-730](../../src/code/code_vcs_tree.cpp) |
| 对象清理 | **无 `gc`/`prune`**：fetch/clone 复制远端**全部 loose 对象**（含不可达）；reset/rebase/cherry-pick 丢弃的提交、`hash-object -w` 的临时 blob 均永久留在 `objects/` | [code_vcs_remote.cpp](../../src/code/code_vcs_remote.cpp)（scan_objects 全量） |
| 对象/ref | loose 对象（raw，SHA-256）、loose refs（lock+rename）、reflog；**无** packed-refs/packfile | [code_vcs_odb.h:91-96](../../src/code/code_vcs_odb.h)、[code_vcs_refs.h:17-22](../../src/code/code_vcs_refs.h) |

- git 映射早已把 reset 列为 **P1/R4**（「HEAD/index/工作区三档复位」）、把 gc/reflog 列为
  **P2/R7**（「不可达对象清理 + count-objects，不 repack」「读 `.code/logs/HEAD` 与 remote 分支
  reflog」，[103](103-p106-git-vcs-map.md) §2.3 行 137/153/154 与 §9.5 R7 行 951）。
- R7 的验收口径是**状态断言**而非 git oracle：gc 后对象计数下降、可达对象仍在、refs 不变；
  reflog 行格式与 git 一致（内容按本实现身份）而**不要求逐字节对拍**
  （[103](103-p106-git-vcs-map.md) §9.5 R7）。P119 按该口径落地。
- P118 §6 #2 把「gc / reflog 增强」列为下一轮第一建议，并提到 `fetch --prune` 与
  `remote remove` 清理跟踪 ref（[115](115-p118-remote-push-fetch.md) §6 #2）；P119 取其中的
  **reflog 读取 + gc**，再补 P1 的 **reset**，`fetch --prune`/`remote remove` 清理顺延（§6）。

### 1.2 P119 实际落地（实现快照 2026-12-01 05:17–05:21）

本轮把「读历史」放回 refs worker（reflog 是 ref 的日志，天然属于 refs 层）、把「对象维护」拆成
新的 gc worker（与 P111 Odb/Refs、P115 Tree/Commit、P116 Merge、P118 Remote 的拆分节奏一致），
命令层只加薄包装：

| 面 | P119 现状 | 证据 |
| --- | --- | --- |
| 文件 | 新增 `code_vcs_gc.{h,cpp}`（397 + 50 行）；`code_vcs.cpp` 1,715、`code_vcs.h` 199、`code_vcs_refs.cpp` 658、`code_vcs_refs.h` 71；其余 12 文件零改动；18 文件 **11,027 行** | §2.1、§2.7 |
| 分派 | **26 个业务子命令 + help**（新增 `reflog`/`reset`/`gc` 3 条） | [code_vcs.cpp:168-197](../../src/code/code_vcs.cpp) |
| worker | 第 8 个值成员 `Ccode_vcs_gc gc`；`cmd_gc` 薄包装委托，`cmd_reflog` 直用 refs、`cmd_reset` 复用 tree/refs/commit | §2.1 |
| reflog | `Ccode_vcs_refs::read_reflog(path, entries)` + `code_vcs_reflog_entry`：解析 `<old> <new> <ident>[\t<subject>]` | §2.2 |
| reset | `--soft` ref；`--mixed` ref+index；`--hard` ref+index+工作区；reflog `reset: moving to <rev>`；merge/拣选/变基状态守卫 | §2.3 |
| gc | 可达性根集 + tag/commit/tree 遍历 + loose 对象分片删除 + `--dry-run`（pruned=0） | §2.4 |
| help | **50 → 54 行 printf**（reflog 1 + reset 1 + reset 说明 1 + gc 1） | §2.6 |
| build | build/build_gen 源列表 **34 → 35** | build.ps1:48、build_gen.ps1:52 |
| smoke | `$vcsRepo11` **6 条 `Check`** 已集成，**562 → 568**；AGENTS §5 冻结 `pass=568 fail=0`（§4.2） | AGENTS §5 |
| 动作表 | `vcs` 仍 `BIT20`、`CODE_ACTION_COUNT`=21；64 壳类保持空壳 | [code_action.i](../../src/code/code_action.i) 零改动 |

### 1.3 为什么 reflog/reset/gc 是当前最自然的下一步

1. **用户可见缺口最大**：P118 后本地命令面已经能 init→add→commit→branch→merge→rebase→
   remote→push/fetch/clone 走完闭环，但**做错了回不去**：没有 reset，误提交只能手工改 ref 文件；
   对象只增不减，一次 fetch 全量复制 + 一次 rebase 就会留下大量不可达对象。
2. **依赖已全部就绪**：reflog 已有稳定写侧格式（P107 起，`append_reflog`）；`resolve_commit`
   能解析 HEAD/`refs/heads/<b>`/短名/裸 oid 并校验 commit；`flatten_tree`/`head_tree_files`
   能拿到任一 commit 的扁平 tree；`materialize_files` + `save_index` 就是 checkout 内核
   （写工作区/删 tracked/重写 L1 index）；`walk_refs` 能枚举全部 loose ref；gc 只是「多源根集 +
   对象图遍历 + 删除」，不引入新对象格式。
3. **风险可控**：reflog 纯只读；reset 不动对象库（只移 ref、重写 index/工作区，失败不回滚但
   不会产生坏对象）；gc 只删**已证明不可达**的 loose 对象，且删除是逐文件 `remove()`，中断
   只会少删不会多删。旧 562 条 smoke 可逐字节比对（§4.3）。
4. **为 P120 的 packfile/远程增强铺路**：gc 的「可达闭包」算法与 push 的 `collect_commit`
   （可达对象收集）同构；将来 fetch 从「全量复制」改为「可达闭包 + prune」、gc 从「删 loose」
   升级为「repack + prune」时，根集定义与遍历骨架可以直接复用。

### 1.4 排程与合同偏差（如实报告）

1. **实现轮与文档并发**：P119 代码在 2026-12-01 05:17–05:19 由实现轮 settle-worker 落盘，
   本文按落盘代码逐项只读核对（语法/输出行/错误文案/行号），不再使用「建议契约」；官方
   build/smoke/自测数字仍由 Lead 回填（§4.5）。
2. **任务描述写「reflog 读取 logs/HEAD+分支」**：实现取「HEAD 日志为主 + 当前分支日志去重补足」
   ——HEAD 日志缺失/为空时整份取分支日志，非空时只追加 HEAD 日志没有的行（按
   `old+new+ident+msg` 去重，追加在尾部）；`update_ref_atomic` 双写使两日志大量重叠，去重后
   不重复打印（§2.2）。
3. **任务描述写「gc 可达性遍历（refs+HEAD+reflog）」**：实现把根集扩为
   `refs/heads + refs/tags + refs/remotes`（三种 ref 命名空间）并保证 annotated tag 对象本身
   可达，比字面更完整；但仍**不含** index/操作状态文件（§5 #3）。
4. **reset 超出任务描述的字面范围**：任务只要求「三种模式语义与 ref/index/工作区动作、reflog
   行、merge 状态守卫」，实现还把 cherry-pick/rebase 状态纳入同一守卫（文案统一
   `merge state in progress`），与 P115/P117 的 commit/checkout 守卫一致。
5. **gc 无宽限期**：按 P118 §6 #2 的「不可达 loose 对象清理」字面落地，没有 git 的
   `gc.pruneExpire`/`--prune=<date>`（§5 #1/#2）；`count-objects`/`fsck` 未做。
6. **`reset --hard` 不检查脏工作区**：与 git 一致（硬复位本来就丢弃未提交修改），没有
   checkout 的 `local changes would be overwritten` 守卫；tracked 修改被覆盖、tracked 删除被
   恢复、untracked 文件保留。
7. **`--mixed`/`--hard` 写 L1 文本 index**：与 checkout/merge --abort 的现有内核一致，不是
   DIRC v2；stat cache 不保留（P112 的 index v2 仍只读）。
8. **smoke 已由 Lead 集成**：`$vcsRepo11` 的 5 类断言被拆成 **6 条 `Check`**（gc dry-run /
   gc prune 分列），smoke 源文件 `Check` 计数 **562 → 568**；AGENTS §5 已同步冻结
   `pass=568 fail=0`（§4.2）。
9. **文档索引**：README/DEVELOPER-GUIDE/AGENTS §5/`39-p37-delivery-archive.md` 的 smoke/
   capability/文档索引数字由 Lead 集成时统一回填（本文写域外）。

### 1.5 本轮范围与非目标

| 做（P119，契约） | 不做（P120+，见 §5/§6） |
| --- | --- |
| `reflog [show] [--limit N]` 只读（HEAD 日志为主、当前分支日志去重补足） | reflog 写侧拓展、`reflog expire`、`--all`、`HEAD@{n}`/`@{n}` 修订语法、date 过滤 |
| `reset [--soft|--mixed|--hard] [<rev>]`：三档 ref/index/工作区 | reset `<path>` pathspec、`--merge`/`--keep`/`--quiet`、`ORIG_HEAD` 维护 |
| reset 的 merge/cherry-pick/rebase 状态守卫 + reflog 行 | 冲突中 reset 的自动解冲突语义（先 continue/abort） |
| `gc [--dry-run]`：refs+HEAD+reflog 可达性、loose 对象分片删除 | packfile/delta/zlib、`gc --prune=<date>`/宽限期、`count-objects`、`fsck`、`fetch --prune` |
| `Ccode_vcs_gc` worker；`read_reflog`；build 34→35 | status/diff worker 拆分、index worker 写侧、packed-refs |
| help +4 行；旧 23 命令输出零改动；动作表零改动 | 网络协议/认证、pull、`--force`、远端 tag ref、refspec |
| 本文只新增 doc；capability note 追加一处；条目数 35 不变 | 改 README/AGENTS/104–115 等写域外文档（Lead 集成时统一回填） |

---
## 2. 设计

### 2.1 文件布局与类图（P119 实现快照，2026-12-01 05:17–05:21）

```text
src/code/
  code_vcs.h/.cpp              命令层：+ cmd_reflog / cmd_reset / cmd_gc 3 个入口
                               + run() 3 条分派 + help 4 行
                               + include code_vcs_gc.h、P119 注释、值成员 gc、sync_repo 发布
  code_vcs_refs.h/.cpp         refs 层：+ struct code_vcs_reflog_entry {old_sha,new_sha,ident,message}
                               + read_reflog(path, entries)（解析 logs/HEAD、logs/refs/**）
  code_vcs_gc.h/.cpp           新增（build 第 35 个源，397 + 50 行）：Ccode_vcs_gc
                               = 可达性根集（refs/heads|tags|remotes + HEAD + reflog）
                               + 对象图遍历（commit/tag/tree/blob）
                               + loose 对象枚举 / 分片删除 / --dry-run
                               + cmd_gc
  code_vcs_odb.h/.cpp          对象库（P111，不变）：has_object/read_object_any/parse_commit/
                               object_path/code_vcs_list_dir
  code_vcs_commit.h/.cpp       commit 层（P115，不变）：read_ident/parse_commit（经 odb）
  code_vcs_tree.h/.cpp         tree 层（P115，不变）：load_index/save_index/materialize_files/
                               head_tree_files/checkout 内核
  code_vcs_merge.h/.cpp        merge 引擎（P116/P117，不变）：状态文件与 *_in_progress 守卫
  code_vcs_index.h/.cpp        index 读取（P112，不变）
  code_vcs_remote.h/.cpp       remote 协议（P118，不变）
```

**类图（文字版）**：

```text
Object（src/object/object.h，唯一根）
 ├─ Ccode_vcs                 命令层（唯一 stdout 结果行生产者 + 动作入口 run()）
 │    ├─ 值成员 Ccode_vcs_odb     odb;      本地对象库
 │    ├─ 值成员 Ccode_vcs_refs    refs;     refs/HEAD/reflog（P119 加 read_reflog）
 │    ├─ 值成员 Ccode_vcs_index   index;    二进制 DIRC 读取（只读）
 │    ├─ 值成员 Ccode_vcs_tree    tree;     树构建/物化/checkout
 │    ├─ 值成员 Ccode_vcs_commit  commit;   身份/父链/log
 │    ├─ 值成员 Ccode_vcs_merge   merge;    merge/cherry-pick/rebase
 │    ├─ 值成员 Ccode_vcs_remote  remote;   P118 本地路径远端协议
 │    └─ 值成员 Ccode_vcs_gc      gc;       P119 新增（持 odb/refs 指针）
 └─ Ccode_vcs_gc              对象维护 worker（不实现 deal_cmd、不进动作表）
      ├─ std::string cwd/repo_root/repo_dir   由 Ccode_vcs 发布
      ├─ 指针 odb/refs                        指向 Ccode_vcs 的本地 worker
      └─ 内部：roots 向量 + reachable 映射 + pruned 计数（不新增对象格式）
```

- **组合而非继承**：`Ccode_vcs_gc` 直接派生 `Object`；命令对象以值成员持有它，
  `my_init` 里 `gc.odb = &odb; gc.refs = &refs;`（[code_vcs.cpp:83-108](../../src/code/code_vcs.cpp)），
  `sync_repo()` 发布 `cwd/repo_root/repo_dir`（[code_vcs.cpp:122-144](../../src/code/code_vcs.cpp)），
  沿用 P118 remote 的接线方式。
- **不实现 `deal_cmd`、不进动作表**：三个命令仍是 `vcs` 子命令，由 `Ccode_vcs::run()` 分派
  （[code_vcs.cpp:146-203](../../src/code/code_vcs.cpp)）；`vcs` 仍 `BIT20`、
  `CODE_ACTION_COUNT`=21（[code_action.i](../../src/code/code_action.i) 零改动）。
- **reflog 读取放 refs 层而不是新 worker**：reflog 的路径与行格式是 refs 层的私产
  （`append_reflog` 就在 [code_vcs_refs.cpp:177-216](../../src/code/code_vcs_refs.cpp)），
  读侧 `read_reflog` 放同一文件避免格式复制
  （[code_vcs_refs.cpp:237-314](../../src/code/code_vcs_refs.cpp)）；`gc` 需要同一解析来收集
  reflog 根，两处共用。
- **gc 读取对象不经过 commit/tree worker**：遍历需要拿到 **tree 对象本身**（subtree oid）与
  commit 的全部 parent，`flatten_tree`/`read_commit_files` 只返回扁平 blob 映射，不够用；
  gc 因此直接用 `Ccode_vcs_odb::has_object`/`read_object_any`/`parse_commit` 与 tree payload
  解析（格式与 `flatten_tree` 相同，[code_vcs_gc.cpp:107-128](../../src/code/code_vcs_gc.cpp)），
  不向 commit/tree worker 加接口。

### 2.2 reflog 读取设计

**(1) 文件与行格式**（写侧既有契约，P107 起；读侧必须逐字节兼容）：

```text
<repo>/.code/logs/HEAD                       当前分支/HEAD 的 reflog
<repo>/.code/logs/refs/heads/<name>          分支 reflog（update_ref_atomic 双写）
<repo>/.code/logs/refs/remotes/<name>/<br>   fetch 写的跟踪 ref reflog（gc 根集也用）
```

```text
<old> <new> <ident>[\t<subject>]\n
  old  = 64 位小写十六进制；首次写入是全 0（append_reflog 用 CODE_VCS_ZERO_SHA）
  new  = 64 位小写十六进制
  ident= "<name> <email> <unix> <tz>"，即 code_vcs_ident_text 的输出，例如
         "iwant <iwant@localhost> 1700000000 +0800"
  subject = reflog message 的第一行（append_reflog 取 code_vcs_first_line）；
          commit 记为提交消息首行，reset 记为 "reset: moving to <rev>"，
          merge 记为 "Merge branch 'x'" / merge 消息，fetch/push 为 "fetch <name>"/"push <branch>"；
          为空时 append_reflog 不写 tab（行尾即 ident 的时区字段）
```

- **写序**：`update_ref_atomic` 先追加 `logs/HEAD` 与 `logs/refs/<ref>`，再 rename ref
  （[code_vcs_refs.cpp:316-392](../../src/code/code_vcs_refs.cpp)）——所以 reflog 是"先于 ref
  可见"的追加日志；若 rename 失败，日志里可能留下一行而 ref 未变（既有行为，P119 不改）。
- **解析**（`read_reflog`，[code_vcs_refs.cpp:237-314](../../src/code/code_vcs_refs.cpp)）：
  逐行去掉行尾 `\r`、跳过空行；按前两个空格切出 `<old>`/`<new>`（各必须 64hex，否则
  `vcs_warn: invalid reflog line/object name, skipped: <path>`）；余下按**第一个 tab** 切成
  `ident`（到 tab 前，trim 后须为 ≤512 字节可打印 ASCII，否则
  `vcs_warn: invalid reflog identity, skipped: <path>`）与 `message`（tab 后整行，可含空格；
  缺 tab ⇒ `message` 为空）。**损坏行只跳过 + `vcs_warn`（stderr），不影响 exit code**；
  只有一条有效行都没有时才算 `no reflog entries`。
- **读取上限**：整文件读取，上限 `CODE_VCS_MAX_FILE`(64 MiB)；超过报
  `vcs_error: reflog too large (max 64 MiB): <path>`、exit 1；打不开报
  `vcs_error: can not read reflog: <path>`、exit 1；**文件不存在按空 reflog 处理（0 条，不报错）**。
- **只读**：不创建/截断任何文件，不写 reflog，不 expire。

**(2) 来源选择**（实现快照）：

```text
repo = find_repo()
refs.read_head(head_ref, head_sha)            # <0 读失败；attached 时 head_ref = refs/heads/<b>
entries = read_reflog(<repo>/.code/logs/HEAD) # 缺失 = 空
if attached（head_ref 非空）:
    branch = read_reflog(<repo>/.code/logs/<head_ref>)   # 如 logs/refs/heads/master
    if entries 为空: entries = branch                    # HEAD 日志缺失/为空 ⇒ 整份使用分支日志
    else: 把 branch 中 key(old+new+ident+\t+msg) 不在 entries 的行追加到 entries 尾部
if entries 为空: vcs_error: no reflog entries，exit 1
```

- 因为 `update_ref_atomic` 对 attached 分支**双写**（HEAD 日志 + 分支日志），HEAD 日志通常
  已含全部分支日志行；去重后只补"HEAD 日志缺的行"（异常仓库/手工移动日志），从而
  **既不重复打印，也不会漏掉分支独有行**。
- 补充行**追加在尾部**，不按时间重排序（HEAD 日志为主序；§5 #6）。
- `show` 是可选空动作（只允许出现一次），只为语法对称；**不支持** `reflog <branch>`、
  `--all`、`HEAD@{n}` 等修订语法（§5 #5/#18）。

**(3) `--limit N`**：

- `N` 为非负十进制，用 `code_vcs_parse_count` 严格解析（拒绝 `-1`、`abc`、空串、溢出；
  `--limit=0` 合法）；`--limit N` 与 `--limit=N` 两种写法都支持；多次给 `--limit` 时以最后
  一次为准（实现现状）。
- 打印序是**旧 → 新**；取**尾部最近 N 条**（`N >= 条数` 取全部；`N = 0` 一条不打印、
  `entries=0`），起点 = `条数 - N`。

**(4) 输出契约**：

```text
每行：vcs_reflog_line <old> <new> <ident> <msg>
汇总：vcs_reflog=ok entries=N
  - msg 为空时整段省略（不写第 4 个字段，行尾不补空格）
  - old 为首次写入的全 0 sha
  - entries 是本次实际打印的行数（--limit 截断后）
```

| 场景 | stdout | stderr | exit |
| --- | --- | --- | --- |
| 正常（HEAD 日志 + 分支补充） | N 条 `vcs_reflog_line ...` + `vcs_reflog=ok entries=N` | — | 0 |
| 正常（HEAD 日志为空 ⇒ 分支日志） | 同上 | — | 0 |
| 有损坏行 | 有效行照常输出 | `vcs_warn: invalid reflog line, skipped: <path>` 等 | 0 |
| `--limit N` 截断 | 最近 N 条 + `entries=N` | — | 0 |
| 无任何 reflog | — | `vcs_error: no reflog entries` | 1 |
| `--limit` 非法 | — | `vcs_error: invalid --limit: <v>` | 1 |
| 未知选项/多余参数 | — | `vcs_error: unknown option: <a>` + `vcs_error: usage: reflog [show] [--limit N]` | 1 |
| 非仓库 | — | `vcs_error: not a repository (no .code directory from <cwd>)` | 1 |
| 读失败/超限 | — | `vcs_error: can not read reflog: <path>` / `vcs_error: reflog too large (max 64 MiB): <path>` | 1 |

### 2.3 reset 设计

**(1) 语法与解析**：

```text
vcs reset [--soft|--mixed|--hard] [<rev>]
  - 模式默认 --mixed；rev 默认 HEAD；选项与 rev 顺序任意（reset <rev> --hard 合法）
  - 三种模式字面量精确匹配；重复出现模式（含相同模式）⇒ usage 错误
  - 多于一个 rev、未知选项、空参数 ⇒ usage 错误
  - 用法错误文案：vcs_error: usage: reset [--soft|--mixed|--hard] [<rev>]
```

**(2) 当前状态与目标解析**（`cmd_reset`，[code_vcs.cpp:1604-1693](../../src/code/code_vcs.cpp)）：

```text
解析参数（模式默认 mixed、rev 默认空 ⇒ 目标 HEAD）
find_repo()                                     # 失败：not a repository ...
守卫（见下 (6)）                                 # 失败：merge state in progress
refs.read_head(head_ref, old_sha)               # <0 读失败；old_sha 空 = unborn
target = refs.resolve_commit(rev)               # HEAD|refs/heads/<b>|<短名>|<64hex>
                                                # 内部已 has_object + type==commit 校验
                                                # 失败：unknown revision: <rev> / not a commit: <oid>
odb.read_object_any(target) → payload
commit.parse_commit(target, payload) → commit.tree
flatten_tree(commit.tree, "", target_files, 0)
code_vcs_filter_tree_files(target_files)        # 与 checkout 同一路径守卫
old_files（仅 --hard 需要）= refs.head_tree_files()  # unborn ⇒ 空
```

- **不解析 `^`/`~`/`@{n}`**：目标只接受 `resolve_commit` 现有的四种形式（§5 #18），
  示例中的"退一步"必须显式给旧提交 oid 或分支名（可用 `vcs log`/`vcs rev-list` 取 oid）。
- **目标是 commit 且对象存在**：`resolve_commit` 已做 `has_object` + type 校验，reset 不额外放宽。

**(3) 三档动作（精确到文件）**：

| 模式 | 当前 ref/HEAD | `.code/index` | 工作区 | 物化方式 |
| --- | --- | --- | --- | --- |
| `--soft` | 移到 target（attached 写 `refs/heads/<b>`，detached 写 `HEAD`） | **不动** | **不动** | — |
| `--mixed` | 移到 target | 重写为 target tree（L1 文本，stage 0；**不保留**旧 index 的多余条目） | **不动** | `tree.save_index(target_files)` |
| `--hard` | 移到 target | 重写为 target tree | 写 target 全部文件（同目录临时文件 + 原子 rename），删除旧 HEAD 有而 target 没有的 **tracked** 文件，**untracked 文件保留** | `tree.materialize_files(old_files, target_files)`（内部 `save_index`） |

- **与 checkout 的差异**：checkout 先 `checkout_dirty` 拒绝脏工作区并切换 HEAD 的
  symbolic/detached 形态；reset 只移动当前 ref 指向（**不改变 HEAD 的附着方式**：attached
  仍 attached、detached 仍 detached），`--hard` **不检查脏**、直接覆盖未提交修改（git 语义，
  §5 #7）。
- **`--hard` 不删 untracked**：只按 old HEAD tree 删除"曾是 tracked"的文件；工作区里
  untracked 文件（含 `.code` 内部）不会被动（与 checkout 的 `materialize_files` 行为一致）。
- **index 形态**：`--mixed`/`--hard` 写 L1 文本索引（`"<sha> <path>"` 行），不是 DIRC v2；
  冲突态（binary index stage 1/2/3）由守卫挡住，不会被覆盖（§5 #10）。

**(4) 写序与崩溃一致性**：

```text
目标校验/展开（只读）→ [--mixed] save_index → [--hard] materialize_files（工作区+index）
→ update_ref_atomic(当前 ref 或 HEAD, target, old_sha, ident, "reset: moving to <rev>")
→ 打印 vcs_reset=ok ...
```

- **ref 最后写**：任何目标解析/flatten/index/工作区失败都在 ref 移动前返回，ref 不会指向
  "index/工作区还没准备好"的目标；反之 index/工作区可能先落到目标而 ref 仍旧值（例如
  `--hard` 物化中途失败）——需要重试或手工处理，但**不会产生坏对象/坏 ref**（§5 #9）。
- **ident/reflog**：`commit.read_ident("", "")` 取当前身份/时间（`VCS_AUTHOR_*` > 缺省），
  reflog message 固定 `reset: moving to <rev>`（`<rev>` 为用户输入的 token 原样；未给 rev 时
  为 `reset: moving to HEAD`）。
- **attached vs detached 的 reflog 路径**：复用既有 `update_ref_atomic` 语义——
  attached ⇒ 同时追加 `logs/HEAD` 与 `logs/refs/heads/<b>`；detached ⇒
  `update_ref_atomic("HEAD", ...)` 只写 `HEAD` 文件与 `logs/HEAD`
  （[code_vcs_refs.cpp:316-392](../../src/code/code_vcs_refs.cpp)）。
- **目标与当前相同**：不特殊短路，仍写 ref（同值）与一行 reflog（`from == target`），
  与 git reset 的"总是记一条"一致。

**(5) 输出契约**：

```text
vcs_reset=ok mode=<soft|mixed|hard> target=<64hex> from=<old 64hex | "-">
```

| 场景 | stdout | stderr | exit |
| --- | --- | --- | --- |
| `--soft`/`--mixed`/`--hard` 成功 | `vcs_reset=ok mode=<m> target=<oid> from=<old\|->` | — | 0 |
| unborn HEAD 上 reset 到某提交 | 同上，`from=-` | — | 0 |
| 目标与 HEAD 相同 | 同上，`target==from` | — | 0 |
| 未知 rev / 非 commit | — | `vcs_error: unknown revision: <rev>` / `vcs_error: not a commit: <oid>` | 1 |
| 未知选项 | — | `vcs_error: unknown option: <a>` + `vcs_error: usage: reset [--soft\|--mixed\|--hard] [<rev>]` | 1 |
| 参数错误（重复模式/多 rev） | — | `vcs_error: usage: reset [--soft\|--mixed\|--hard] [<rev>]` | 1 |
| merge/cherry-pick/rebase 进行中 | — | `vcs_error: merge state in progress` | 1 |
| 非仓库 | — | `vcs_error: not a repository (no .code directory from <cwd>)` | 1 |

**(6) 守卫（merge 状态）**：

```text
code_vcs_merge_in_progress(repo_dir)          # .code/MERGE_HEAD 存在
|| code_vcs_cherry_pick_in_progress(repo_dir) # .code/CHERRY_PICK_HEAD 存在
|| code_vcs_rebase_in_progress(repo_dir)      # .code/REBASE_HEAD 或 REBASE_TODO 存在
⇒ vcs_error: merge state in progress，exit 1，不写任何文件
```

- 三个判定函数是 P113/P117 的现成实现（[code_vcs_commit.h:17-21](../../src/code/code_vcs_commit.h)、
  [code_vcs_merge.cpp:788-802](../../src/code/code_vcs_merge.cpp)），行为："先完成/中止其中的
  merge/cherry-pick/rebase，再 reset"；文案统一为 `merge state in progress`（不区分三种状态，
  与任务契约一致）。
- **检查顺序在一切写操作之前**：`find_repo` 后立刻检查，避免"只写了一半点"的状态。

### 2.4 gc 设计

**(1) 可达根集**（[code_vcs_gc.cpp:38-105](../../src/code/code_vcs_gc.cpp)）：

```text
refs/heads/*        refs.list_refs("refs/heads")
refs/tags/*         refs.list_refs("refs/tags")：annotated tag 的 ref 值指向 tag 对象，
                    tag 对象本身可达，其 "object" 目标由遍历跟进
refs/remotes/*      refs.list_refs("refs/remotes")：P118 fetch 的跟踪 ref
HEAD                refs.read_head → 解析后的 oid（unborn/空跳过；读失败 ⇒ 中止）
reflog              logs/HEAD + logs/refs/** 下所有普通文件（跳过 *.lock），逐行 old/new；
                    全 0（首次写入的 old）不作为根
```

- 根读取失败即中止、**绝不进入删除阶段**（`read_head` 失败 / reflog 文件读失败 /
  `list_refs` 失败都会让 gc 直接返回 1）；`logs/refs` 目录不存在视为"没有分支日志"跳过，
  存在但打不开 ⇒ `vcs_error: can not open reflog directory: <dir>`；目录深度 >
  `CODE_VCS_MAX_DEPTH`(128) ⇒ `vcs_error: reflog directory too deep: <dir>`。
- reflog 行的解析复用 `read_reflog`（§2.2）：**损坏行 warn 后跳过**（不阻断 gc），
  但**文件读失败 = 错误**——避免"只读到半个 reflog"就删对象。
- **为什么要 reflog 根**：reset --soft/checkout/branch 切换/rebase 丢弃的旧提交，通常只被
  reflog 引着；reflog 是"误操作后悔药"，gc 必须保留它引用的对象（与 git 的 reflog 是 root
  一致）。真正被删的是**从未进入任何 ref/reflog 的对象**——`hash-object -w` 的临时 blob、
  fetch/clone 带过来的不可达对象、失败操作残留的新对象。
- **不进入根集的状态**（如实）：`.code/index`（stage 0 或冲突 stage 的 oid）、`.code/MERGE_HEAD`、
  `.code/CHERRY_PICK_HEAD`、`.code/REBASE_HEAD`、`.code/REBASE_TODO`、`.code/ORIG_HEAD`、
  `.code/MERGE_MSG` 等；只被这些引用的对象可被删除（§5 #3）。**merge/cherry-pick/rebase
  进行中不建议跑 gc**（实现轮不加守卫，见 §5 #3）。
- **ref 值校验**：`walk_refs` 已按 `code_vcs_is_valid_ref_name`/`code_vcs_is_sha` 过滤，
  非法 ref 文件 `vcs_warn` 后跳过（[code_vcs_refs.cpp:480-534](../../src/code/code_vcs_refs.cpp)）。

**(2) 对象图遍历**（`code_vcs_gc_walk`，[code_vcs_gc.cpp:148-211](../../src/code/code_vcs_gc.cpp)）：

```text
queue = roots（逐个入队；visited 去重防环）
while head < queue.size():
  oid = queue[head++]
  if reachable[oid]: continue
  if !odb.has_object(oid):
      vcs_warn: missing object referenced by the repository: <oid>   # 跳过、不计 reachable
      continue
  odb.read_object_any(oid, type, payload)   # 失败 ⇒ vcs_error + exit 1（不删）
  reachable[oid] = 1
  commit: parse_commit（失败中止）→ 入队 tree + 全部 parent
  tree:   逐条目 "<mode> <name>\0<32 字节 raw oid>" → 入队每项（blob/subtree 统一）；
          条目格式坏 ⇒ vcs_error: corrupt tree object: <oid> + exit 1
  tag:    payload 首行 "object <64hex>\n" → 入队该目标；
          格式坏 ⇒ vcs_error: corrupt tag object: <oid> + exit 1
  blob:   叶子，无子项
  其它:   vcs_warn: unknown object type, kept: <type>（计入 reachable，不再展开）
```

- **tree 条目格式与 `flatten_tree` 完全一致**：mode 文本（`100644`/`40000`）+ 空格 + name +
  NUL + 32 字节原始 SHA-256（[code_vcs_odb.cpp:1176-1240](../../src/code/code_vcs_odb.cpp)）；
  gc 的解析见 [code_vcs_gc.cpp:107-128](../../src/code/code_vcs_gc.cpp)。
- **队列迭代**（不递归），`reachable` 兼作 visited 映射；同一 oid 只访问一次。
- **缺失对象**（ref/reflog 指向已被手工删掉的文件）只 warn、不中断、不计数——不因为仓库
  有洞就拒绝清理；**损坏对象（读失败/tree/tag 格式错）则中止**，保证删除阶段基于完整图。
- **无遍历规模上限**：队列与可达集随对象数线性增长（实现未设常量上限），超大仓库需依赖
  P120 的 packfile/增量方案（§5 #17、§6 #2）。

**(3) loose 对象枚举与删除**（`code_vcs_gc_prune`，[code_vcs_gc.cpp:226-287](../../src/code/code_vcs_gc.cpp)）：

```text
objects_dir = <repo>/.code/objects
     不存在 ⇒ vcs_error: object store not found: <objects>，exit 1
list_dir(objects) 失败 ⇒ vcs_error: can not open object store: <objects>，exit 1
for 每个 <objects>/<2hex> 分片目录（目录名必须 2 位十六进制；否则跳过）:
   list_dir(fan) 失败 ⇒ vcs_error: can not open object directory: <fan>，exit 1
   for 每个 <62hex> 普通文件名（否则跳过——临时/残留文件绝不动）:
       oid = lower(2hex + 62hex)
       if oid ∈ reachable: continue
       if dry_run: continue            # 只枚举，不计数
       remove(<fan>/<name>) 失败 ⇒ vcs_error: can not remove unreachable object: <oid>，exit 1
       ++pruned
   if !dry_run: 尝试删除空分片目录（非空/失败 ⇒ 忽略）
```

- **顺序**：先完成根收集与全图遍历（walk），再进入枚举/删除（prune）——删除阶段看到的
  `reachable` 是完整可达集；但**删除发生在枚举过程中**（逐文件 `remove`，不是先列待删表再删），
  删除失败会中止，已删部分不回滚（都是不可达对象，数据面无损）。
- **`--dry-run`**：走完根收集、遍历、枚举，但不 `remove`、不计数（`pruned` 恒 0）、不删空分片
  目录；只报告 `reachable`，**不报"预计删除数"**。
- **支持删除动作只发生在这里**：`gc` 是 P119 唯一会主动删对象文件的命令；其它命令不删对象
  （checkout/reset/merge 只写不删）。
- **不影响远端**：gc 只操作本地 `.code/objects`；远端 `.code` 仓库由 push/fetch 独立维护，
  gc 不感知（已推送对象即使本地被删，远端仍保留）。

**(4) 输出契约**：

```text
vcs_gc=ok reachable=N pruned=M            # 实删
vcs_gc=ok reachable=N pruned=0 dry_run=1  # --dry-run（实现固定 pruned=0，不报预计删除数）
```

| 场景 | stdout | stderr | exit |
| --- | --- | --- | --- |
| 正常（无不可达对象） | `vcs_gc=ok reachable=N pruned=0` | — | 0 |
| 正常（有不可达对象，实删） | `vcs_gc=ok reachable=N pruned=M` | — | 0 |
| `--dry-run` | `vcs_gc=ok reachable=N pruned=0 dry_run=1` | — | 0 |
| 根中引用缺失对象 | 正常汇总（缺失对象不计 reachable） | `vcs_warn: missing object referenced by the repository: <oid>` | 0 |
| 根中对象类型未知 | 正常汇总（该对象计入 reachable） | `vcs_warn: unknown object type, kept: <type>` | 0 |
| `.code/objects` 缺失 | — | `vcs_error: object store not found: <path>` | 1 |
| 未知选项 | — | `vcs_error: unknown option: <a>` + `vcs_error: usage: gc [--dry-run]` | 1 |
| 多余位置参数 | — | `vcs_error: usage: gc [--dry-run]` | 1 |
| 非仓库 | — | `vcs_error: not a repository (no .code directory from <cwd>)` | 1 |
| reflog/对象读取失败、tree/tag 损坏 | — | `vcs_error: ...`（中止，不进入删除或已删部分不回滚） | 1 |
| 删除失败 | — | `vcs_error: can not remove unreachable object: <oid>` | 1 |

- `reachable=N` 口径：**实际遍历到且存在的对象数**（同一 oid 只计一次；根集中缺失的对象
  不计数；未知类型的对象计入）；`pruned=M` 口径：**实际删除的 loose 对象数**；`--dry-run`
  下恒为 `0`（实现不预估删除数）。
- 输出只有一行汇总（无逐对象行、无进度）；`--dry-run` 与实删共用前缀，便于 smoke 正则。

### 2.5 命令面与输出契约汇总

**新增子命令（实现定稿）**：

| 命令 | 语法 | 说明 |
| --- | --- | --- |
| `reflog` | `vcs reflog [show] [--limit N]` | 只读：HEAD 日志为主、当前分支日志补足缺行（去重）；`--limit` 取最近 N 条 |
| `reset` | `vcs reset [--soft\|--mixed\|--hard] [<rev>]` | 默认 mixed/HEAD；move ref + （mixed）index +（hard）工作区；merge 状态守卫 |
| `gc` | `vcs gc [--dry-run]` | 可达性遍历（refs/heads|tags|remotes+HEAD+reflog）+ loose 对象分片删除；dry-run 只遍历（pruned=0） |

**新增 stdout 行（逐字节）**：

```text
vcs_reflog_line <old> <new> <ident> <msg>        # msg 空时省略（无行尾空格）
vcs_reflog=ok entries=N
vcs_reset=ok mode=<soft|mixed|hard> target=<64hex> from=<old 64hex|->
vcs_gc=ok reachable=N pruned=M                   # 实删
vcs_gc=ok reachable=N pruned=0 dry_run=1         # --dry-run（固定 pruned=0）
```

**新增 stderr 行（`vcs_error:`/`vcs_warn:` 前缀，节选；逐字节以实现轮代码为准）**：

```text
usage: reflog [show] [--limit N]       invalid --limit: <v>        unknown option: <a>
no reflog entries                     can not read reflog: <path>
reflog too large (max 64 MiB): <path>  invalid reflog line, skipped: <path>（warn）
invalid reflog object name, skipped: <path>（warn）  invalid reflog identity, skipped: <path>（warn）
usage: reset [--soft|--mixed|--hard] [<rev>]        merge state in progress
unknown revision: <rev>（既有）        not a commit: <oid>（既有）
usage: gc [--dry-run]                  object store not found: <path>
can not open object store: <path>      can not open object directory: <path>
reflog directory too deep: <path>      can not open reflog directory: <path>
missing object referenced by the repository: <oid>（warn）   unknown object type, kept: <type>（warn）
corrupt tree object: <oid>             corrupt tag object: <oid>      can not remove unreachable object: <oid>
```

**行为冻结**：

| 面 | P119 后的契约 |
| --- | --- |
| `vcs_*` stdout（既有 23 命令） | **全部冻结**（P106–P118 smoke 562 条断言逐字节/正则）；`vcs help` 只追加 4 行 |
| `vcs_*` stdout（新命令） | 只输出上表行；`reflog` 先逐行后汇总；`reset`/`gc` 单行汇总；无额外诊断 |
| 退出码 | 现有语义冻结；新命令：成功 0、参数/状态/IO 错误 1 |
| `.code/` 既有文件 | 冻结：`objects/`（仅 `gc` 显式删除不可达 loose 对象）、`refs/`、`HEAD`、`index`（reset mixed/hard 重写 L1）、`logs/`（reset 追加一行）、`MERGE_*`/`CHERRY_PICK_*`/`REBASE_*` 字节格式不变 |
| 对象 oid | 冻结：P119 不写新对象格式、不重算任何既有对象；reset/gc 不产生新对象 |
| 动作表 / `main_return_value` | 冻结：`vcs` 仍 `BIT20`、`CODE_ACTION_COUNT`=21；`run()` 设返回码 |
| 平台 | Windows 分支实测；Linux 分支只编译未运行（P106–P118 同样限制） |

### 2.6 help / 常量

- `vcs help` **50 → 54 行 printf**，新增 4 行（[code_vcs.cpp:256-259](../../src/code/code_vcs.cpp)，
  位置在 `clone` 之后、`help` 之前）：

```text
  reflog [show] [--limit N]  print reflog lines vcs_reflog_line <old> <new> <ident> <msg>
  reset [--soft|--mixed|--hard] [<rev>]  move the current ref to <rev> (default --mixed HEAD)
                          --soft: ref only; --mixed: ref+index; --hard: ref+index+work tree (overwrites local changes)
  gc [--dry-run]          prune loose objects unreachable from refs/HEAD/reflogs; --dry-run only reports
```

- **常量**：沿用 `CODE_VCS_MAX_FILE`(64 MiB)/`CODE_VCS_MAX_PATH`(4096)/`CODE_VCS_MAX_REF`(4096)/
  `CODE_VCS_MAX_DEPTH`(128)（[code_vcs_odb.h:10-16](../../src/code/code_vcs_odb.h)）；
  gc 未新增独立的遍历上限常量（无对象数上限，§5 #17）；reflog 读取上限复用
  `CODE_VCS_MAX_FILE`。
- **reflog 路径**：`logs/HEAD`、`logs/refs/...` 由字符串拼接（与 `append_reflog` 的调用方
  [code_vcs_refs.cpp:372-380](../../src/code/code_vcs_refs.cpp) 完全一致），不新增路径常量。

### 2.7 行数预算 / 实现快照

| 文件 | P118 基线 | P119 实现快照（2026-12-01 05:17–05:21） | 变化 |
| --- | --- | --- | --- |
| `code_vcs.cpp` | 1,454 | **1,715** | +261（`cmd_reflog` 131 行 + `cmd_reset` 90 行 + `cmd_gc` 薄包装 + 3 分派 + help 4 行 + 成员/接线） |
| `code_vcs.h` | 180 | **199** | +19（include、P119 注释、`cmd_reflog`/`cmd_reset`/`cmd_gc` 声明、`gc` 值成员） |
| `code_vcs_refs.h` | 57 | **71** | +14（`code_vcs_reflog_entry` 结构 + `read_reflog` 声明 + 注释） |
| `code_vcs_refs.cpp` | 560 | **658** | +98（`code_vcs_is_valid_reflog_ident` + `read_reflog` 解析） |
| `code_vcs_gc.h` | — | **50** | 新增（类 / 注释 / `cmd_gc` 声明） |
| `code_vcs_gc.cpp` | — | **397** | 新增（根集/遍历/枚举/删除/`cmd_gc`） |
| 其余 12 个 vcs 文件 | 7,937 | **零改动** | 0 |
| **合计** | **10,188（16 文件）** | **11,027（18 文件）** | **+839** |
| build 源列表 | 34 | **35** | +1（`code_vcs_gc.cpp`，build.ps1:48 / build_gen.ps1:52） |
| smoke `Check` | 562 | **568**（Lead 已集成 6 条；AGENTS §5 冻结 `pass=568`） | +6 |
| `vcs help` printf | 50 | **54** | +4 |
| 子命令 | 23 业务 + help | **26 业务 + help** | +3 |

- 行数取自 2026-12-01 05:17–05:19 落盘快照；若 Lead 集成时再修补，以最终代码为准
  （§4.5 #6）。

---
## 3. 使用示例

> 以下 `vcs ...` 均指 `code_cli.exe vcs ...`；`$` 前缀是命令，紧跟的 `vcs_*` 行是**实现契约**
> 输出（`<...>` 为字段占位；`<C1>`/`<C2>` 为 64 位十六进制 oid）。身份用 `VCS_AUTHOR_*` 固定，
> 便于复现 oid。示例中的 oid 皆为示意，实际以本地运行结果为准。

### 3.1 准备：两个提交

```bash
$ vcs init .
vcs_init=ok repo=E:\tmp\p119
$ set-content a.txt "first"         # 无换行
$ vcs add a.txt
vcs_add=ok added=1
$ vcs commit -m "first"
vcs_commit=ok sha=<C1> tree=<T1> parent=none
$ set-content a.txt "second"
$ vcs add a.txt
vcs_add=ok added=1
$ vcs commit -m "second"
vcs_commit=ok sha=<C2> tree=<T2> parent=<C1>
```

### 3.2 reflog（HEAD 日志 / 分支日志补足 / --limit）

```bash
$ vcs reflog
vcs_reflog_line 0000000000000000000000000000000000000000000000000000000000000000 <C1> iwant <iwant@localhost> 1700000000 +0800 first
vcs_reflog_line <C1> <C2> iwant <iwant@localhost> 1700000000 +0800 second
vcs_reflog=ok entries=2
$ vcs reflog show --limit 1
vcs_reflog_line <C1> <C2> iwant <iwant@localhost> 1700000000 +0800 second
vcs_reflog=ok entries=1
$ vcs reflog --limit 0
vcs_reflog=ok entries=0
$ vcs reflog --limit -1
vcs_error: invalid --limit: -1        # stderr；exit 1
$ vcs reflog nope
vcs_error: usage: reflog [show] [--limit N]   # stderr；exit 1
```

- 第 1 条 `vcs_reflog_line` 的 `<old>` 是全 0（首次写入），`<new>` = 第一个提交 oid；
  `ident` 是固定身份的 `code_vcs_ident_text` 输出；行尾 `<msg>` 为提交消息首行
  （commit 的 reflog message 就是提交消息，见 [code_vcs_commit.cpp:328-337](../../src/code/code_vcs_commit.cpp)）。
- 新建仓库还没有任何 reflog 时：

```bash
$ vcs init E:\tmp\empty
vcs_init=ok repo=E:\tmp\empty
$ cd E:\tmp\empty
$ vcs reflog
vcs_error: no reflog entries         # stderr；exit 1
```

- 手写 ref / 只有分支日志的仓库：`logs/HEAD` 缺失或为空时整份取当前分支
  `.code/logs/refs/heads/<name>`；HEAD 日志非空但分支日志有额外行时，这些行**追加在末尾**
  （按 `old+new+ident+msg` 去重，输出格式不变）。
- reflog 文件有坏行时：坏行 `vcs_warn: invalid reflog line/object name/identity, skipped: <path>`
  跳过，有效行照常输出，exit 0（只有一条有效行都没有才报 `no reflog entries`）。

### 3.3 reset --soft / --mixed / --hard

```bash
$ vcs rev-parse HEAD
vcs_rev=<C2>
$ vcs reset --soft <C1>
vcs_reset=ok mode=soft target=<C1> from=<C2>
$ vcs status --porcelain                 # HEAD 退回 C1，index/工作区仍是 C2 内容
vcs_status_line M_ a.txt
vcs_status=ok staged=1 unstaged=0 untracked=0
$ type a.txt
second
```

```bash
$ vcs reset --mixed <C1>                 # HEAD 已是 C1，这次把 index 也退回 C1
vcs_reset=ok mode=mixed target=<C1> from=<C1>
$ vcs status --porcelain
vcs_status_line _M a.txt                 # 工作区 "second" vs index "first"
vcs_status=ok staged=0 unstaged=1 untracked=0
$ type a.txt
second
```

```bash
$ vcs reset --hard <C1>                  # 工作区+index 都退回 C1
vcs_reset=ok mode=hard target=<C1> from=<C1>
$ type a.txt
first
$ vcs status --porcelain
vcs_status=ok staged=0 unstaged=0 untracked=0
```

- **不带参数**的 `vcs reset` 等价于 `vcs reset --mixed HEAD`：只把 index 重置回 HEAD tree
  （丢弃已 `add` 未提交的暂存改动，工作区内容保留）：

```bash
$ ...在 C2 上修改 a.txt 并 vcs add a.txt...
$ vcs status --porcelain
vcs_status_line M_ a.txt
$ vcs reset
vcs_reset=ok mode=mixed target=<C2> from=<C2>
$ vcs status --porcelain
vcs_status_line _M a.txt                  # 退回未暂存状态，工作区修改仍在
vcs_status=ok staged=0 unstaged=1 untracked=0
```

- **unborn HEAD**（仓库还没有任何提交）也可以 reset 到已存在的提交（例如从 fetch/branch
  留下的提交），`from` 为 `-`：

```bash
$ vcs reset --hard <C1>
vcs_reset=ok mode=hard target=<C1> from=-
```

- reset 之后 reflog 会多出 `reset: moving to <rev>` 行（attached 时同时写
  `logs/HEAD` 与 `logs/refs/heads/<b>`）：

```bash
$ vcs reflog --limit 3
vcs_reflog_line <C1> <C2> iwant <iwant@localhost> 1700000000 +0800 reset: moving to <C1>
vcs_reflog_line <C1> <C1> iwant <iwant@localhost> 1700000000 +0800 reset: moving to <C1>
vcs_reflog_line <C1> <C1> iwant <iwant@localhost> 1700000000 +0800 reset: moving to <C1>
vcs_reflog=ok entries=3
```

- 三次 reset 的 reflog 行 old/new 依次是 `C2→C1`（soft）、`C1→C1`（mixed）、`C1→C1`（hard）；
  `ident` 固定（`VCS_AUTHOR_DATE` 固定），message 为 `reset: moving to <C1>`。

### 3.4 merge / cherry-pick / rebase 状态守卫

```bash
$ vcs merge side                          # 冲突 ⇒ exit 1，.code/MERGE_HEAD 存在
vcs_merge=failed conflicts=1
$ vcs reset --hard HEAD
vcs_error: merge state in progress        # stderr；exit 1，不写任何文件
$ vcs merge --abort
vcs_merge_abort=ok files=1
$ vcs reset --hard HEAD                   # 冲突态清掉后才可以
vcs_reset=ok mode=hard target=<HEAD oid> from=<HEAD oid>
```

```bash
$ vcs cherry-pick <Cx>                    # 冲突 ⇒ CHERRY_PICK_HEAD 存在
vcs_cherry_pick=failed conflicts=1
$ vcs reset --soft HEAD
vcs_error: merge state in progress        # 同一个守卫
$ vcs cherry-pick --abort
vcs_cherry_pick_abort=ok
$ vcs rebase <upstream>                   # 冲突 ⇒ REBASE_HEAD/REBASE_TODO 存在
vcs_rebase=failed conflicts=1 at=<Cx>
$ vcs reset --hard HEAD
vcs_error: merge state in progress        # rebase 也拦
$ vcs rebase --abort
vcs_rebase_abort=ok
```

### 3.5 gc --dry-run 与实删

**(1) 孤对象（`hash-object -w` 写入但无任何 ref/reflog 引用）**：

```bash
$ set-content orphan.txt "temporary"
$ vcs hash-object -w orphan.txt
vcs_hash=ok sha256=<O> stored=1
$ vcs gc --dry-run
vcs_gc=ok reachable=<N> pruned=0 dry_run=1
$ vcs gc
vcs_gc=ok reachable=<N> pruned=1
$ vcs gc
vcs_gc=ok reachable=<N> pruned=0
```

- `<O>` 对应 `.code/objects/<O 前 2 位>/<O 后 62 位>`；dry-run 只遍历（`pruned=0`，不报预计
  删除数）且文件仍在；实删后文件消失、`pruned=1`；第二次 gc 的 `pruned=0`（幂等）。

**(2) fetch/clone 带来的不可达对象**（P118 的已知行为：fetch/clone 复制远端**全部 loose
对象**，包括远端自己的孤对象，[115](115-p118-remote-push-fetch.md) §2.3/§5 #7）：

```bash
$ ...在远端仓库里 vcs hash-object -w junk.txt（远端孤对象 <J>）...
$ vcs fetch origin
vcs_fetch=ok remote=origin refs=1 objects=<K>     # 本地也拿到了 <J>
$ vcs gc --dry-run
vcs_gc=ok reachable=<N> pruned=0 dry_run=1         # <J> 在本地无 ref/reflog 引用；不删除
$ vcs gc
vcs_gc=ok reachable=<N> pruned=1
```

**(3) reset 丢弃的提交**：**仍然保留**——被 reset 移动的旧提交 oid 出现在 reflog 行的
`<old>` 字段里，而 reflog 是 gc 的根；所以「reset --soft 退回后再 gc」不会删掉被退回的提交，
这正是 reflog 作为后悔药的语义（要真正清掉需要 reflog expire，P119 未实现，§5 #5）。

**(4) 空仓库 / 无不可达对象**：

```bash
$ vcs init E:\tmp\fresh
$ vcs gc
vcs_gc=ok reachable=0 pruned=0
$ vcs gc --dry-run
vcs_gc=ok reachable=0 pruned=0 dry_run=1
```

### 3.6 错误场景

```bash
$ vcs reset nosuch
vcs_error: unknown revision: nosuch        # stderr；exit 1
$ vcs reset --hard HEAD extra
vcs_error: usage: reset [--soft|--mixed|--hard] [<rev>]     # exit 1
$ vcs reset --soft --hard
vcs_error: usage: reset [--soft|--mixed|--hard] [<rev>]     # 模式重复；exit 1
$ vcs gc --force
vcs_error: unknown option: --force           # stderr
vcs_error: usage: gc [--dry-run]             # exit 1
$ vcs gc extra
vcs_error: usage: gc [--dry-run]             # 多余参数；exit 1
$ cd E:\tmp\not_a_repo
$ vcs gc
vcs_error: not a repository (no .code directory from E:\tmp\not_a_repo)   # exit 1
$ vcs reflog
vcs_error: not a repository (no .code directory from E:\tmp\not_a_repo)   # exit 1
```

### 3.7 gc 与 remote 的边界

```bash
$ ...A 仓库 push 到远端 server 后...
$ vcs gc                                  # 不感知 remote：只清本地 .code/objects
vcs_gc=ok reachable=<N> pruned=0
$ vcs fetch origin                        # 远端对象/ref 不受本地 gc 影响；fetch 仍可全量复制
vcs_fetch=ok remote=origin refs=1 objects=<M>
$ vcs push origin master                  # 本地已 gc 不掉「从 HEAD/refs/reflog 可达」的对象，
vcs_push=ok remote=origin branch=master from=<old> to=<new> objects=<K>   # push 仍能复算并复制缺失对象
```

---

## 4. 验证

### 4.1 门禁表（Lead 集成实测回填）

| 门禁 | 期望 | 实测 |
| --- | --- | --- |
| `powershell -File ai\code-package\validation\build.ps1` | 0 error / 0 warning（**35 源**） | `<!-- LEAD: build 0/0 sources=35 -->` |
| `powershell -File ai\code-package\validation\build_gen.ps1` | 0 error / 0 warning（35 源 + 生成动作表） | `<!-- LEAD: build_gen 0/0 -->` |
| `powershell -File ai\code-package\validation\smoke.ps1` | 562 + 6 = **568**（`$vcsRepo11` 6 条 Check，§4.2） | `pass=568 fail=0`（AGENTS §5 已冻结；Lead 复跑数） |
| `python ai\code-package\tools\action_diff.py` | 20/20/20 不变（不动动作表） | `<!-- LEAD: action_diff=ok actions=20 enum_bits=20 table_words=20 -->` |
| `powershell -File ai\code-package\validation\vcs_oracle.ps1` | 既有对象对拍结果不变（无 git 则 skipped） | `<!-- LEAD: vcs_oracle=ok objects=... blob=ok tree=ok commit=ok -->` |
| 旧/新 exe 差分（§4.3） | 既有命令序列 **0 差异**（help 步排除；新子命令不进差分） | `<!-- LEAD: 回填命令步数与差异数 -->` |
| `python ai\code-package\tools\capability_check.py` | `total=35 supported=35 partial=0 planned=0` | `capability=ok total=35 supported=35 partial=0 planned=0`（本文实测，2026-12-01） |
| `python ai\code-package\tools\doc_links_check.py` | broken=0（本文加入后） | `doc_links=ok files=121 links=1523`（本文实测，2026-12-01） |
| P106–P118 旧 vcs 断言 | 562 条全绿（`vcsRepo1`–`vcsRepo10`） | `<!-- LEAD: 562/562 -->`（实现轮隔离副本实测 `pass=562 fail=0`） |
| P119 新 smoke 断言（`$vcsRepo11`） | **6 条**全绿（reflog entries / reset soft / reset mixed / reset hard / gc dry-run / gc prune） | `<!-- LEAD: 6/6 -->`（Lead 已集成，[smoke.ps1:1588-1601](../../ai/code-package/validation/smoke.ps1)；实现轮预演 5/5，§4.4） |
| gc 可达性 round-trip（§4.3） | 孤对象 dry-run 不删、实删后消失、二次 gc=0、可达对象/refs 不变 | `<!-- LEAD: gc_roundtrip=ok cases=N -->`（实现轮自测覆盖，§4.4） |
| reset round-trip（§4.3） | 三档后 HEAD/index/工作区三元组与 git 同构；reflog 行数正确；旧 562 零回归 | `<!-- LEAD: reset_roundtrip=ok cases=N -->`（实现轮自测覆盖，§4.4） |
| reflog 与 git 格式对照 | 字段结构 `<old> <new> <ident>[\t<msg>]` 一致；消息文本差异如实记录 | `<!-- LEAD: reflog_format=ok entries=N -->` |
| 独立编译（win + linux 目标） | build 35 源 0 warning；新增/修改 `.cpp/.h` 的 `x86_64-linux-musl` 单文件编译 0 warning | `build.ps1` **35 源 exit 0 / warning=0**、`build_gen.ps1` exit 0 / warning=0（实现轮 `%TEMP%` 隔离副本，非共享 exe；Linux 目标待 Lead） |
| 实现轮自测（**非正式门禁**） | 新增 TU 独立编译 0 warning；隔离仓库场景（reflog / reset 3 档 / 守卫 / gc dry-run+实删 / 错误路径）全 PASS；不覆盖共享 `code_cli.exe` | **73/73 PASS**（settle-worker `%TEMP%\p119_selftest.ps1`，覆盖 reflog 行/`--limit`/三档 reset/三守卫/gc dry-run 实删二次幂等/tag 保留/reflog 旧提交保留/错误路径） |

### 4.2 smoke 集成（`$vcsRepo11`，Lead 已集成，2026-12-01 05:25）

Lead 已在 [smoke.ps1:1577-1604](../../ai/code-package/validation/smoke.ps1) 集成
`$vcsRepo11`：固定 `VCS_AUTHOR_*`，`a.txt`=`one` 提交 `<C1>`，`b.txt`=`two` 提交 `<C2>`。
共 **6 条 `Check`**（gc 拆成 dry-run / prune 两条），smoke 源文件 `Check` 行数
**562 → 568**；AGENTS §5 已冻结 `pass=568 fail=0`（与 6 条新 `Check` 的口径一致）。

| # | 断言标签（已集成） | 构造（smoke.ps1:1581-1601） | 断言字面量（已集成） |
| --- | --- | --- | --- |
| 1 | `vcs reflog entries` | 两次提交后 `vcs reflog` | exit 0、`vcs_reflog=ok entries=2` |
| 2 | `vcs reset soft` | `vcs reset --soft <C1>` | exit 0、`vcs_reset=ok mode=soft target=` |
| 3 | `vcs reset mixed` | `vcs reset <C2>`（不给模式 ⇒ 默认 mixed） | exit 0、`vcs_reset=ok mode=mixed target=` |
| 4 | `vcs reset hard` | `vcs reset --hard <C2>` | exit 0、`vcs_reset=ok mode=hard target=`、`b.txt` 存在 |
| 5 | `vcs gc dry-run` | `hash-object -w orphan.txt` 后 `vcs gc --dry-run` | exit 0、`vcs_gc=ok reachable=[0-9]+ pruned=0 dry_run=1` |
| 6 | `vcs gc prune` | 紧接 `vcs gc` | exit 0、`vcs_gc=ok reachable=[0-9]+ pruned=[1-9]` |

- **计数对账（如实）**：实现轮按「5 条」预演（gc 的 dry-run+prune 合成 1 条），Lead 集成时把
  gc 拆成 2 条 `Check` ⇒ 源文件实际 6 条新断言、`Check` 计数 **562 → 568**，AGENTS §5 按
  实际集成冻结 `pass=568 fail=0`；两者已一致（早期合同草稿的 +5=567 口径作废）。
- 集成版只断言行输出（dry-run 的 `pruned=0 dry_run=1`、实删的 `pruned=[1-9]`），**未在
  dry-run 与实删之间做 `Test-Path`**；若后续要加强「dry-run 后对象仍在」的断言，必须按顺序
  dry-run → `Test-Path` 存变量 → 实删 → `-not (Test-Path ...)`，否则实删后必然 false
  （实现轮 `p119_smoke5.ps1` 踩过此坑）。
- smoke **未覆盖**（由实现轮自测与 §2 契约覆盖）：reflog 分支日志补足/去重、损坏 reflog 行、
  `--limit` 边界（0/超大/溢出）以外的非法值、reset unborn HEAD、reset detached HEAD、
  `--hard` 丢弃未提交修改、reset 守卫的三种状态逐个、gc 的可达 tag/远程跟踪 ref、
  gc 大对象/大量对象、gc 删除失败、并发 commit 竞争。
- 段末 `Remove-Item $vcsRepo11` 与 `VCS_AUTHOR_*` 清理，沿用 `$vcsRepo10` 的写法
  （[smoke.ps1:1602-1604](../../ai/code-package/validation/smoke.ps1)）。

### 4.3 round-trip / 与 git 对拍方法（无直接 oracle 的部分）

`.code` 不是 git 仓库，`vcs` 没有逐字节 oracle；用**状态三元组 + 双仓库对照 + 文件级断言**：

1. **reset 三档状态断言**（可脚本化）：隔离仓库提交两次得 `<C1>`/`<C2>`，依次执行
   `reset --soft <C1>` / `--mixed <C1>` / `--hard <C1>`，每步记录：
   - `vcs rev-parse HEAD`（或读 `.code/refs/heads/master` 与 `HEAD`）变为 `<C1>`；
   - `.code/index`：soft 后字节不变（仍 C2 树）、mixed/hard 后为 C1 树（`vcs ls-files` 对比）；
   - 工作区 `a.txt`：soft/mixed 后仍 `second`、hard 后 `first`；
   - `vcs status --porcelain`：soft `staged=1`、mixed `staged=0 unstaged=1`、hard 全 0；
   - `.code/logs/HEAD` 每次追加一行，末行 `<old> <new>` 与 `reset: moving to <rev>` 正确，
     attached 时 `logs/refs/heads/master` 同步追加。
2. **与 git 的同构对照**（有 git 时）：在 `%TEMP%` 建两个仓库——`git init --object-format=sha256`
   与 `vcs init`；同文件内容序列、同身份/时间（`GIT_AUTHOR_*`/`GIT_COMMITTER_*` 与
   `VCS_AUTHOR_*` 取值一致），各自提交两次后执行同名 reset 操作，比较：
   - 三方 ref/HEAD oid 相同（对象字节格式一致，见 P107 `vcs_oracle.ps1`）；
   - `git status --porcelain` 与 `vcs status --porcelain` 的 XY 集合/路径一致（忽略 index stat）；
   - 工作区文件逐字节一致；`git reflog` 与 `vcs reflog` 的**行数与 old/new 字段**一致
     （消息文本不做逐字节：git 的 commit 行有 `commit:` 前缀，vcs 记消息首行，属既有差异）；
   - `git reset` 不支持 `--limit` 等 vcs 扩展项，只对照三档主体行为。
3. **gc 可达性断言**：构造 5 类对象——(a) HEAD 提交链可达；(b) 分支独有提交；(c) annotated tag
   及其目标；(d) reflog 里 `<old>` 引用的被 reset/checkout 丢弃提交；(e) `hash-object -w` 孤对象。
   `vcs gc --dry-run` ⇒ `pruned=0`（不删不计数）、(e) 仍在；实删后 (a)–(d) 对象文件仍在、
   (e) 消失且 `pruned` 等于 (e) 的数量；`refs/heads|tags|remotes` 文件字节不变；二次 gc `pruned=0`。
4. **gc 与 git 的对照**（可选）：git 仓库同样构造孤对象，`git count-objects -v` 与
   `git gc --prune=now`（先 `git reflog expire --expire=now --all`）后 loose count 下降；
   vcs 只做 loose 清理、不 repack，因此**只对照"孤对象被删/可达对象保留"的集合关系**，
   不比较 pack/占用字节。
5. **旧/新差分**：保留 P118 的 `code_cli.exe` 为 `code_cli_old.exe`，新 exe 跑既有命令序列
   （含 merge/cherry-pick/rebase/status/diff/checkout/remote/fetch/push/clone 等），比较
   stdout/stderr/退出码/oid；预期仅 `vcs help` 差异（+4 行）与新子命令步，`help_steps_excluded=1`。
6. **边界**：空 reflog、损坏 reflog 行、unborn/detached HEAD 上的 reset、非 commit 目标、
   非仓库、`--limit` 非法值、gc 空 objects/非对象残留文件、merge 三状态守卫——均有明确
   stderr + exit 1，且不写半截 ref/index。

### 4.4 实现与本文实测（doc-worker43，2026-12-01 05:1x–05:2x）

- **只读基线（P118 快照）**：16 个 vcs 文件 **10,188 行**；23 业务子命令 + help；help printf
  **50** 行；smoke `Check` **562**；build/build_gen 源列表 **34**；`src/code` grep
  reflog 读/reset/gc = 0；`append_reflog` 双写 `logs/HEAD` + `logs/refs/<ref>`（P119 读侧契约
  据此写）。
- **P119 实现快照（settle-worker，2026-12-01 05:17–05:21 落盘，本文已逐项只读核对）**：
  `reflog [show] [--limit N]`（HEAD 日志为主 + 分支日志去重补足）、
  `reset [--soft|--mixed|--hard] [<rev>]`（默认 mixed/HEAD）、`gc [--dry-run]`；新增
  `code_vcs_gc.{h,cpp}`（397 + 50 行，build 35）、`Ccode_vcs_refs::read_reflog`（+98 行）、
  命令层 `cmd_reflog`/`cmd_reset`/`cmd_gc` + 3 分派 + help 4 行 + 第 8 个值成员
  （`code_vcs.cpp` 1,715 行、`code_vcs.h` 199 行）；18 个 vcs 文件 **11,027 行**；
  smoke 5 类断言（Lead 集成版拆成 6 条 `Check`，§4.2；实现轮独立脚本 5/5 预演），
  准确行号/行数见 §2.7。
- **实现轮实测证据（settle-worker，`%TEMP%` 隔离副本，未覆盖共享 `code_cli.exe`）**：
  `build.ps1` **35 源 exit 0 / warning=0**、`build_gen.ps1` exit 0 / warning=0；
  既有 smoke **pass=562 fail=0**（smoke.ps1 未被实现轮改动）；
  P119 standalone 自测 **73/73 PASS**（reflog 行/`entries`/`--limit` 边界、reset soft/mixed/hard
  三档 ref/index/worktree 差异、默认 mixed、detached/跨 commit/unborn `from=-`、三状态守卫、
  reflog 消息、hard 删除左树 tracked、gc dry-run/实删/二次幂等/tag 保留/reflog 旧提交保留/
  错误路径）；`%TEMP%\p119_smoke5.ps1` 预演 §4.2 的 5 条 **5/5 PASS**，字面量：
  dry `reachable=6 pruned=0 dry_run=1`、实删 `reachable=6 pruned=1`、二次 `reachable=6 pruned=0`；
  soft 后 `M_ a.txt` + `staged=1 unstaged=0`、mixed 后 `_M a.txt` + `staged=0 unstaged=1`、
  hard 后 `a.txt=first` 且 clean、`reflog --limit 3` 含 `reset: moving to`。
- **capability.json 改后**：`python -c "import json; json.load(...)"` 通过（`items=35`），
  `vcs-object-store` note 末尾为 `; P119 reflog/reset/gc`；
  `python ai\code-package\tools\capability_check.py` →
  `capability=ok total=35 supported=35 partial=0 planned=0`（本文实测，2026-12-01）。
- **doc_links（本文加入后）**：`doc_links=ok files=121 links=1523`（无 broken，本文实测，
  2026-12-01）。
- **未做**：未构建/未运行共享 `code_cli.exe`（实现轮与 Lead 的负责范围）；P119 语法/输出/错误
  文案按 05:17–05:21 落盘代码只读核对，官方门禁见 §4.1 的 `<!-- LEAD: ... -->`。

### 4.5 待 Lead 回填清单

1. `build.ps1`/`build_gen.ps1` 0 error / 0 warning 官方结果（**35 源**）；
2. `smoke.ps1` 官方运行结果：AGENTS §5 已冻结 `pass=568 fail=0`；Lead 集成版 `$vcsRepo11`
   实际 **6 条 Check**（gc 拆 dry-run/prune），源文件计数 **562 → 568**，两处口径已一致
   （本文 §4.2/§7 同口径）；
3. §4.3 reset/gc round-trip 的正式结果（用例数、三档状态断言、孤对象/可达对象集合核对）；
4. 旧/新差分官方结果（命令步数、`help_steps_excluded`、differences=0）；
5. `action_diff` 20/20/20、`vcs_oracle.ps1` 不变、Linux 分支编译 0 warning；
6. Lead 集成后如对实现再做修补，以最终代码为准；本文 §2/§4.4 的行号/行数为 **05:21 落盘
   快照**（`code_vcs.cpp` 1,715 行等，§2.7）；
7. 性能实测：gc 无对象数上限，大对象数仓库的耗时/内存（`reachable` 映射/队列）需实测确认
   （需实测，写入 §5 #17）；reflog 64 MiB 上限的边界行为需实测确认；
8. 实现轮自测与预演已由 settle-worker 完成并回报：**73/73 PASS**（standalone）、
   `%TEMP%\p119_smoke5.ps1` **5/5 PASS**、`build.ps1` 35 源 0 warning、既有 smoke 562/562
   （均在 `%TEMP%` 隔离副本，不覆盖共享 exe）；官方复跑仍由 Lead 执行（§4.1）；
9. `doc_links` broken=0 与 capability note 集成后复查（35/35/0/0）；
10. smoke 集成版 **6 条**标签/构造以 `smoke.ps1:1577-1604` 为准（§4.2），AGENTS §5 已冻结
    `pass=568 fail=0`。

### 4.6 实现定稿与原建议契约的差异（已对齐）

下列差异在本文中**已按实现契约定稿**，不是待办项；记录在此便于后续轮次追溯：

1. **reflog 来源是"HEAD 日志为主 + 当前分支日志去重补足"**：HEAD 日志通常已含分支日志全部行
   （`update_ref_atomic` 双写），去重后只追加 HEAD 日志没有的行（且追加在尾部，不按时间重排）；
   HEAD 日志缺失/为空时整份取分支日志。任务描述字面的"logs/HEAD+分支"二选一已按实际实现
   细化为该规则（§2.2）。
2. **gc 根集扩为 `refs/heads` + `refs/tags` + `refs/remotes` + HEAD + 全部 reflog**，比任务描述
   "refs+HEAD+reflog" 更完整（tag 对象与其目标都要可达）；仍不含 index/操作状态文件（§5 #3）。
3. **reset 守卫覆盖 merge + cherry-pick + rebase**（任务只写"merge 状态守卫"），文案统一
   `merge state in progress`。
4. **reflog 命令不接受分支参数**：`reflog <branch>` 不支持；当前分支日志只作为"补足缺行"
   来源（HEAD 日志缺失时整份使用），不会把远程/其它分支 reflog 列出来。
5. **gc 没有 `count-objects`**（P118 §6 #2 提到），也没有宽限期/`--prune=<date>`；
   `fetch --prune` 与 `remote remove` 清理跟踪 ref 顺延 P120（§6）。
6. **`reset --hard` 不检查脏工作区**（与 git 一致；checkout 的 `local changes would be
   overwritten` 守卫不复用），`--hard` 直接覆盖未提交修改。
7. **`--mixed`/`--hard` 写 L1 文本 index**，不是 DIRC v2；冲突态由守卫拦住，binary index 不被
   覆盖。
8. smoke 5 类断言已由 Lead 集成为 **6 条 `Check`**（gc 拆两条，§4.2），
   `Check` 计数 562 → **568**；AGENTS §5 冻结的 568 需与之一致（§4.5 #2）。
9. 本文行号已按 **05:21 落盘代码**校准（§2.7）；若 Lead 集成时再修补，以最终代码为准。
10. **`gc --dry-run` 不报预计删除数**：实现固定输出 `pruned=0 dry_run=1`（只报告 `reachable`），
    与任务契约草稿"dry-run 报将删数"不同；§2.4/§3.5 已按实现写。
11. **`gc` 无遍历对象数上限**：队列/可达映射随对象数线性增长（无 `MAX_OBJECTS` 常量）；任务
    契约草稿的"超限报错"未实现，已作为限制写入 §5 #17。

---
## 5. 限制（如实）

1. **`gc` 无打包/无 repack**：只删 loose 对象，不产生 packfile、不做 delta 压缩、不碰
   `packed-refs`；对象多时 IO 仍是"逐文件"线性数量级，`gc` 后对象数下降但**体积不会更紧凑**
   （P120 packfile 轮，§6 #2）。
2. **`gc` 无 prune 宽限期**：没有 git 的 `gc.pruneExpire`（默认约两周）与 `--prune=<date>`；
   `gc` 一旦认定不可达**立即删除**。刚创建但尚未被 ref/reflog 引用的对象（并发操作、失败操作
   的新对象、临时 `hash-object -w`）会被一并清掉，无法"最近不删"（§6 #5）。
3. **`gc` 不把 index / 操作状态文件当根**：`.code/index`（含 stage 1/2/3 的 oid）、
   `.code/MERGE_HEAD`、`.code/CHERRY_PICK_HEAD`、`.code/REBASE_HEAD`/`REBASE_TODO`、
   `.code/ORIG_HEAD` 引用的对象**不在可达集**。因此：仅 `add` 未 commit 的 blob、冲突三方的
   stage 对象、merge/cherry-pick/rebase 进行中的目标提交，理论上可能被 `gc` 删除；
   **这些状态进行中不要跑 gc**（实现轮不加守卫）。
4. **`reset` 无 pathspec**：不能 `reset <path>` 只复位单个/部分文件（git 的
   `git reset [--] <pathspec>` 语义）；只能整树复位到某个 commit。也没有 `--merge`/
   `--keep`/`--quiet`/`--no-refresh` 等选项。
5. **`reflog` 仅读**：不写、不 `expire`、不删除、不 rotate；没有 `--all`（只读当前 HEAD 视角
   的 HEAD 日志 + 当前分支日志补足，其它分支/远程跟踪 ref 的 reflog 不列出）、没有
   `HEAD@{n}`/`<ref>@{n}` 修订语法、没有日期/作者过滤；因此 **reset 退回的提交无法通过
   reflog expire + gc 真正清掉**（reflog 一直是 gc 根），对象清理只能针对"从未进过
   ref/reflog"的对象。
6. **`reflog` 的分支补足不是时间归并**：HEAD 日志为主序，分支日志里 HEAD 没有的行按
   `old+new+ident+msg` 去重后**追加在末尾**；若两份日志顺序本来不一致，补足行的位置可能不在
   正确时间点。想要严格时序需要 `reflog expire`/重写日志（P120）。
7. **`reset --hard` 不留后路**：不检查脏工作区、不产生备份、不写 `ORIG_HEAD`；未提交的
   tracked 修改被覆盖、tracked 删除被恢复，untracked 文件保留不删。误用后只能依赖 reflog
   里旧 HEAD oid 手工找回（`vcs log`/`vcs rev-list` 查 oid 后 reset 回去）。
8. **`reset` 不更新 `ORIG_HEAD`**：git 的 merge/rebase/reset 部分场景会写 `ORIG_HEAD`，
   P119 不维护（P117 rebase 自己的 `ORIG_HEAD` 语义不变）。
9. **reset 失败无回滚**：`--mixed`/`--hard` 先写 index/工作区、最后移 ref；若物化中途失败
   （磁盘满/权限/路径冲突），可能留下"index/工作区已是目标、ref 仍旧值"的不一致状态，
   需重跑或手工处理；但不会产生坏对象/坏 ref，也不会让 ref 指向缺失对象。
10. **`reset --mixed`/`--hard` 写 L1 文本索引**：不是 DIRC v2，丢 stat cache；冲突态的 binary
    index 不会被 reset 覆盖（被守卫拦住），但 reset 之后的 index 一定是 L1 文本形态。
11. **`gc` 无仓库锁/无并发保护**：CLI 单进程假设；gc 先遍历再删除，若遍历后、删除前有并发
    commit/push 把某对象变为可达，理论上会误删刚被引用的对象（窗口极小，没有 lock/CAS 防护；
    P120 可加 `.code/gc.lock` 或 fsck 兜底，§6 #5）。
12. **`gc` 不做完整性校验**：不验证对象字节的 SHA-256、不做 `fsck`；缺失对象只
    `vcs_warn: missing object referenced by the repository` 后跳过；**损坏 tree/tag/读取失败
    会中止且不进入删除**（保证删除基于完整的图），但已删的前序对象不回滚。
13. **`gc` 删除失败不回滚**：`remove()` 失败即报错退出，已删的不可达对象不恢复；未删的留在
    原地，重跑可继续（幂等）。
14. **`gc` 只认规范 loose 对象名**：只枚举 `objects/<2hex>/<62hex>`；临时文件、非规范命名的
    残留一律忽略（不删），可能长期占用空间；空分片目录删除失败也被忽略。
15. **`gc` 不感知远端**：只清本地 `.code/objects`；远端仓库的对象/ref 不受影响，本地被删的
    对象若仍被远端引用，需重新 `fetch`/`push` 才会回到本地。
16. **`reflog` 读失败/损坏行的边界（已实现）**：整文件读取上限 64 MiB（超限
    `reflog too large (max 64 MiB): <path>`）；文件不存在 = 空 reflog（不报错）；打不开
    `can not read reflog: <path>`；损坏行 `vcs_warn` 后跳过、exit 0；只有 0 条有效行才
    `no reflog entries`、exit 1。
17. **`gc` 无遍历对象数上限**：`roots`/`reachable`/队列随对象数线性增长，超大仓库的耗时与
    内存未做保护、未分批；也没有进度输出。对象数大时建议先靠 `reset/reflog` 缩小历史或等
    P120 的 packfile/增量方案（§6 #2、§6 #5）。
18. **`reset`/`reflog` 不接受修订表达式**：只认 `HEAD`、`refs/...`、`<短分支名>`、64hex 裸 oid
    （沿用 `resolve_rev`/`resolve_commit`，[code_vcs_refs.cpp:80-127](../../src/code/code_vcs_refs.cpp)）；
    没有 `^`/`~`/`@{}`/短 hash/前缀匹配。
19. **`reflog` 输出便于人读而非机器解析**：`ident` 内已含空格（`name <email> unix tz`），整行
    按空格切分不唯一；如要机器解析需要按"前 2 字段 + ident（到 tab）+ 余下"的规则（§2.2）。
20. **没有 reflog 的写入策略变化**：P119 不改变 `update_ref_atomic` 的双写行为；`reflog` 命令
    本身不写 reflog，只有 reset/commit/merge/branch 等既有写路径继续追加。
21. **无 SQL / 不联动 tree-opt / 不改动作表**：P119 不新增 `code_v3_*` 表；`vcs` 仍 `BIT20`；
    64 个壳类保持空壳（`Ccode_gc` 等壳类不实现 `deal_cmd`，语义在 vcs 子命令内）。
22. **文档索引/归档未同步**：README/DEVELOPER-GUIDE/AGENTS §5/104 §7/108–115 §7 的 smoke
    568、capability note、文档索引 01–116 由 Lead 集成时统一回填（本文写域外）。
23. **平台限制沿 P106–P118**：Windows 分支实测、Linux 只编译；长路径（未用 `\\?\`）、非 ACP
    字符、UNC 路径在部分操作可能失败；`remove()`/目录清理受 Windows 文件占用影响。
24. **`gc` 后对象计数口径**：`reachable=N` 是"遍历到且存在"的对象数，不等于 `objects/` 目录
    文件总数（缺失对象、非规范文件不计）；`pruned=M` 是本次删除数，不是历史累计。

---

## 6. P120 建议

1. **status/diff worker 拆分**（104 §5.2 主线，P117 §6 #3、P118 §6 #1 顺延）：把
   `status_porcelain`/`walk_status`/`cmd_diff`/`cmd_rev_list`（P119 快照
   [code_vcs.cpp:737-825](../../src/code/code_vcs.cpp)、
   [:827-896](../../src/code/code_vcs.cpp)、
   [:938-1048](../../src/code/code_vcs.cpp)、
   [:1267](../../src/code/code_vcs.cpp)）收进 `Ccode_vcs_status`/`Ccode_vcs_rev`，让
   `code_vcs.cpp` 从 **1,715 行**向 800 行阈值靠近；顺带统一 `CcodeVcs*` 与
   `Ccode_vcs_*` 的命名偏差（104 §5.6）。
2. **packfile / 存储性能轮**（P118 §6 #3(h) 顺延）：zlib/deflate 落盘（stored block 起步）、
   `objects/pack/*.pack` + `.idx`、delta、`packed-refs`；`gc` 从"删 loose"升级为
   "repack + prune"（此时 `gc.pruneExpire` 宽限期与 `count-objects -v` 一起做）；对象多时
   reset/reflog/gc 的性能才有质变。
3. **remote 协议增强**（P118 §6 #3 的直接延伸，按优先级）：
   (a) `clone` 写 `remote.origin.url`（或 `--origin` 选项）；
   (b) `pull`（fetch + ff/merge/rebase 的组合，复用 P110/P117）；
   (c) `push`/`fetch` 缺省参数（push 当前分支）与 `push --all`；
   (d) `ls-remote`、`FETCH_HEAD`、refspec（`remote.<name>.fetch`）；
   (e) tag 传输（`--tags`/`--follow-tags`）与远端 tag ref 命名空间；
   (f) `--force`/`--force-with-lease`（需要旧值 CAS）、`--dry-run`；
   (g) 网络 URL 的显式识别与清晰错误（`unsupported remote protocol`），未来网络协议骨架；
   (h) `fetch --prune`（复用 P119 gc 的可达性/删除内核，删本地跟踪 ref 与不可达对象）、
   `remote remove` 清理 `refs/remotes/<name>/*`（P118 §5 #18）。
4. **reflog 写侧/产品化**：`reflog expire`（按时间/数量裁剪）、`reflog delete`、`--all`、
   `HEAD@{n}`/`<ref>@{n}` 修订语法；把 reflog 作为 `reset`/`checkout`/`merge`/`rebase` 的
   统一"后悔药"入口（P119 的只读版是第一步）。
5. **gc 完善**：宽限期（`gc.pruneExpire`/`--prune=<date>`）、把 index/操作状态文件纳入根集、
   `count-objects`、`fsck`（对象完整性 + 引用缺失）、仓库锁（`.code/gc.lock`）防并发、
   `--prune=now`、`gc --auto` 阈值。
6. **reset 完善**：`reset <path>` pathspec、`--merge`/`--keep`、`--quiet`、`ORIG_HEAD`
   维护、detached HEAD 下的 reflog 输出、与 `restore` 命令的分工（103 §2.3 的 restore 行）。
7. **配置产品化**：`.code/config` 补 `gc.pruneExpire`、`core.logAllRefUpdates`、
   `merge.conflictStyle`、`user.name/user.email`、`remote.<name>.fetch` refspec；
   修 `remote add` 与 fetch/push 相对路径解析基准不一致（P118 §5 #13）。
8. **差分/对拍/单测固化**：把 §4.3 固化为 `ai/code-package/validation/vcs_maintenance_oracle.ps1`
   （reset 三档 + gc 可达性/删除 + 与 git 同构对照；无 git/无旧 exe 时 skipped），纳入
   `tools_check`；在 guarded `main` 补 reflog/reset/gc 单测（分支日志补足、损坏行、unborn/detached、
   守卫、dry-run、空 objects、非规范名）。
9. **文档/归档同步**：README/DEVELOPER-GUIDE/AGENTS §5/104 §7/108–115 §7 的 smoke 568、
   capability note、文档索引 01–116 统一回填；本文 §2.7 的行数表在 Lead 集成后核对。

---

## 7. 版本

| 项 | 值 |
| --- | --- |
| 轮次 | **P119**（`vcs reflog` 只读 / `reset` 三档 / `gc` 可达性清理 + `--dry-run`：reflog 读 `logs/HEAD` + 当前分支日志去重补足与 `--limit`、reset 的 ref/index/工作区动作与 `reset: moving to` reflog 行、merge/cherry-pick/rebase 状态守卫、gc 的 refs+HEAD+reflog 可达性遍历与 loose 分片删除；**不新增网络协议/packfile/reflog 写侧**） |
| 新增 | `doc/code-database/116-p119-reflog-reset-gc.md`（本文，doc-worker43，task-114）；`src/code/code_vcs_gc.cpp` 397 行、`src/code/code_vcs_gc.h` 50 行（实现轮，写域外） |
| 修改 | `ai/code-package/validation/capability.json`：`vcs-object-store` note 追加 `; P119 reflog/reset/gc`（条目 35 不变，35/35/0/0）；`src/code/code_vcs.cpp` 1,715、`code_vcs.h` 199、`code_vcs_refs.cpp` 658、`code_vcs_refs.h` 71（实现轮）；build/build_gen 源列表 34 → 35；smoke `$vcsRepo11` **6 条 Check**（562 → 568，Lead 集成） |
| 实现（写域外，P119 快照 2026-12-01 05:17–05:21） | 新增 `Ccode_vcs_gc` worker（根集/遍历/分片删除/`--dry-run`，输出固定 `pruned=0 dry_run=1`）；`Ccode_vcs_refs::read_reflog` + `code_vcs_reflog_entry`；命令层 `cmd_reflog`/`cmd_reset`/`cmd_gc` + 3 分派 + help 4 行 + 第 8 个值成员；`vcs help` 50 → 54 行；18 文件 11,027 行（+839） |
| capability_check | `capability=ok total=35 supported=35 partial=0 planned=0`（doc-worker43 实测，2026-12-01） |
| doc_links_check | `doc_links=ok files=121 links=1523`（doc-worker43 实测，无 broken；Lead 集成后复查） |
| smoke | 562 + 6 = **568**（`$vcsRepo11` **6 条 Check** 已集成，§4.2；AGENTS §5 已冻结 `pass=568 fail=0`） |
| build | `<!-- LEAD: build/build_gen 0 error 0 warning，35 源 -->` |
| 旧/新差分 | `<!-- LEAD: 既有命令序列 0 差异（help 段排除 1 步；新子命令不进差分） -->` |
| reset/gc round-trip | `<!-- LEAD: reset_roundtrip=ok cases=N；gc_roundtrip=ok cases=N -->` |
| vcs_oracle | `<!-- LEAD: vcs_oracle=ok ...（无 git 则 skipped，不算失败） -->` |
| 实现轮自测 | **73/73 PASS**（settle-worker `%TEMP%\p119_selftest.ps1`；隔离副本，共享 `code_cli.exe` 未覆盖）；`p119_smoke5.ps1` 预演 5/5（§4.4） |
| commit | `<!-- LEAD: 一行英文 ≤72 字符 -->` |
| tag | `code-package-p119`（Lead 决定是否推送） |
| 实测时间/环境 | 2026-12-01（Asia/Shanghai），Windows + Python 3.12；capability/doc_links 由 doc-worker43 实测；P119 实现由 settle-worker 落地（05:17–05:21 定稿）、Lead 集成；行号按 05:21 实现快照（§2.7） |

