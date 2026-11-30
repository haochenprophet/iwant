# 117 P120：`vcs status` / `diff` worker 拆分

> **轮次**：P120 = P119 §6 #1 的「status/diff worker 拆分」落地：把 `Ccode_vcs` 命令层里
> `status`（两态全量扫描 + 三态 `--porcelain`）与 `diff`（工作区/`--cached` 简化 unified 行输出）
> 拆成 **`Ccode_vcs_status` / `Ccode_vcs_diff`** 两个 worker，命令层只留薄委托。排程来源
> [104-p107-code-folder-audit.md](104-p107-code-folder-audit.md) §5.2 第 7 个 worker
> `CcodeVcsStatus` 与 §8 #4「新增 `CcodeVcsDiff`（第 11 个 worker）」；
> [114-p117-cherry-pick-rebase.md](114-p117-cherry-pick-rebase.md) §6 #3、
> [115-p118-remote-push-fetch.md](115-p118-remote-push-fetch.md) §6 #1、
> [116-p119-reflog-reset-gc.md](116-p119-reflog-reset-gc.md) §6 #1 连续顺延。
> **任务**：P119 结束时 `src/code/code_vcs.cpp` **1,715 行**（`code_vcs.h` 199 行，18 个 vcs 文件
> **11,027 行**），8 个 worker（odb/refs/index/tree/commit/merge/remote/gc）已拆，但
> **status/diff 仍与命令层混编**：
> (a) status 三块——`status_porcelain`（[code_vcs.cpp:737-825](../../src/code/code_vcs.cpp)，
> 三视图 HEAD/index/worktree 的 XY 输出与 UU/AA/DU/UD 冲突码）、`walk_status`
> （[:827-896](../../src/code/code_vcs.cpp)，工作区递归扫描出 `??`/`M`）、`cmd_status`
> （[:898-933](../../src/code/code_vcs.cpp)，`--short`/`--porcelain` 参数与旧两态输出）；
> 外加共享 helper `merge_index_stages`（[:710-726](../../src/code/code_vcs.cpp)，
> 被 `cmd_add` 与 merge worker 复用）；
> (b) diff 两块——`code_vcs_emit_diff`（[:27-81](../../src/code/code_vcs.cpp)，简化 unified
> diff 内核）与 `cmd_diff`（[:938-1046](../../src/code/code_vcs.cpp)，默认工作区 vs index、
> `--cached` index vs HEAD），外加 3 个 diff 常量（[:20-22](../../src/code/code_vcs.cpp)）；
> (c) merge stage 状态两块——`merge_index_stages`（读 index 的 stage 1/2/3 位图，
> 被 add 与 merge worker 复用）与 `cmd_add` 内联的 stage 写回段（[:630-678](../../src/code/code_vcs.cpp)，
> 「一个路径解决后保留其它路径 stage，全部解决后写回 L1 文本 index」）。
> P120 实际落地为：**`Ccode_vcs_status`**（`src/code/code_vcs_status.{h,cpp}`）收 `cmd_status`/
> `status_porcelain`/`walk_status` **以及 merge stage 状态的 `merge_index_stages`/
> `save_add_index`**（命令层保留 `Ccode_vcs::merge_index_stages` 一行委托供 merge worker 调用），
> **`Ccode_vcs_diff`**（`src/code/code_vcs_diff.{h,cpp}`）收 `cmd_diff` 与
> diff 内核/常量；`Ccode_vcs` 只保留一行式委托 `cmd_status`/`cmd_diff`，
> `run()` 分派与 `vcs help` **零改动**；build/build_gen 源列表 **35 → 37**。
> **写域**：本文只新增；`ai/code-package/validation/capability.json` 只在 `vcs-object-store` 的
> note 末尾追加 `; P120 status/diff workers`（条目数 35 不变，仍 35/35/0/0）。
> `src/code/code_vcs*`、[build.ps1](../../ai/code-package/validation/build.ps1)/
> [build_gen.ps1](../../ai/code-package/validation/build_gen.ps1)/
> [smoke.ps1](../../ai/code-package/validation/smoke.ps1) 由 P120 实现轮（split4-worker）与
> Lead 改，本文不越界。
> **证据（P119 基线，2026-12-01 05:21 快照，只读实测）**：18 个 vcs 文件 **11,027 行** ——
> `code_vcs.cpp` **1,715**、`code_vcs.h` **199**、`code_vcs_odb.cpp/h` 1,307/137、
> `code_vcs_refs.cpp/h` 658/71、`code_vcs_index.cpp/h` 1,115/82、`code_vcs_tree.cpp/h` 747/101、
> `code_vcs_commit.cpp/h` 497/73、`code_vcs_merge.cpp/h` 2,578/163、
> `code_vcs_remote.cpp/h` 1,041/96、`code_vcs_gc.cpp/h` 397/50；`vcs` 分派 **26 个业务子命令 + help**
> （[code_vcs.cpp:163-199](../../src/code/code_vcs.cpp)）；`vcs help` **54 行 printf**
> （[:205-262](../../src/code/code_vcs.cpp)）；smoke `Check` **568**；
> build/build_gen 源列表 **35**；`vcs` 仍 `BIT20`、`CODE_ACTION_COUNT`=21、64 个壳类保持空壳。
> **P120 实现快照（split4-worker，2026-12-01 05:3x 落盘，本文按该快照校准）**：新增
> [code_vcs_status.cpp](../../src/code/code_vcs_status.cpp) **347** 行、
> [code_vcs_status.h](../../src/code/code_vcs_status.h) **76** 行、
> [code_vcs_diff.cpp](../../src/code/code_vcs_diff.cpp) **229** 行、
> [code_vcs_diff.h](../../src/code/code_vcs_diff.h) **52** 行（build 源列表 **35 → 37**）；
> `code_vcs.cpp` **1,715 → 1,297**、`code_vcs.h` **199 → 205**；其余 16 个 vcs 文件零改动
> （merge worker 的三处 `vcs.merge_index_stages` 调用经命令层一行委托保持原样）；
> **22 文件合计 11,319 行**（+292）；分派仍 **26 个业务子命令 + help**、`vcs help` 仍
> **54 行**（本轮不改 help）。
> **输出契约**：P106–P119 全部 `vcs_*` stdout/stderr 行、退出码、对象 oid、`.code/` 既有文件字节
> **全部冻结**；P120 **不新增任何输出行、不改 help**——纯结构拆分，旧/新 exe 差分
> **≥100 步 0 差异**（§4.3）；`vcs` 仍 `BIT20`、`CODE_ACTION_COUNT`=21。

---

## 0. 结论摘要

1. **两个 worker 落地**：`Ccode_vcs_status`（status 子命令体 + 三态 porcelain + 两态 walk +
   merge stage 状态：`merge_index_stages`/`save_add_index`）与 `Ccode_vcs_diff`（diff 子命令体 +
   简化 unified diff 内核 + 3 个常量），两者都是 `: public Object`、单类单文件、
   **不实现 `deal_cmd`、不进动作表**（104 §5.2/§5.3 规则）。
2. **命令层瘦身**：`code_vcs.cpp` **1,715 → 1,297 行**（净 −418 行：搬出约 425 行，
   新增薄委托/接线/注释约 7 行）；`code_vcs.h` **199 → 205 行**（+6：2 个 include、
   2 个值成员、P120 注释段、`merge_index_stages` 委托注释）；22 文件 **11,319 行**（+292，
   全部是新 worker 的声明/构造/`my_init`/转发样板与 moved 代码的净差，见 §2.7）。
3. **切分线**：
   - status = 「**HEAD tree / index / work tree 三个扁平 `path→oid` 视图的比较 + 状态行输出**」
     （三视图来源：`refs.head_tree_files`、`tree.load_index`、`tree.walk_worktree`）；
   - merge stage 状态 = 「**index stage 1/2/3 位图的读取 + `add` 解决路径后的 stage-0 写回**」
     （`merge_index_stages` 服务 status 冲突码、merge --continue 守卫与 add；`save_add_index`
     是 `cmd_add` 原来的内联写回段，拆出后 add 经 worker 写 index）；
   - diff = 「**两组 `path→oid` 映射的两两比较 + 简化 unified 行输出**」
     （默认工作区 vs index、`--cached` index vs HEAD；对象/工作区字节由 odb 读）。
   三者中 diff 与 status 的查询路径都只读；status worker 的唯一写路径是 `save_add_index`
   （写 `.code/index`，仅 `vcs add` 走到，行为不变，§2.2/§5 #4）。
4. **组合而非继承**：`Ccode_vcs` 用**值成员**持有 `Ccode_vcs_status status; Ccode_vcs_diff diff;`
   （与 odb/refs/index/tree/commit/merge/remote/gc 同级）；worker 通过指针/参数拿依赖，
   指针在 `Ccode_vcs::my_init` 统一接线、路径在 `sync_repo()` 统一发布（§2.1/§2.4）。
5. **薄委托**：命令层保留 `Ccode_vcs::cmd_status`/`cmd_diff` 两个**一行式包装**
   （`return this->status.cmd_status(args, *this);` / `return this->diff.cmd_diff(args, *this);`），
   因此 `run()` 的 26 条分派、`vcs help` 54 行、`vcs` 的 `BIT20` 与 `CODE_ACTION_COUNT`=21
   全部**零改动**；`main_return_value` 语义不变。
6. **只搬代码、不加能力**：status/diff 的算法、参数、输出行、错误文案、退出码逐字节不变；
   没有新增子命令/选项/断言/对象格式；旧 568 条 smoke 断言零回归（§4.2）。
7. **status 语义（冻结）**：`vcs status` 旧两态保持——`--short` 时只打印
   `vcs_status_line <??|M> <path>`；默认先打印 `vcs_status=ok untracked=N modified=N` 再按
   map 序打印 `vcs_status_line`；`--porcelain` 走三视图 XY（`A/M/D/_` 两列），冲突路径打印
   `UU/AA/DU/UD` 且汇总行**仅当 conflicts>0 时**追加 ` conflicts=N`（无冲突汇总字节不变）。
8. **diff 语义（冻结）**：默认工作区 vs index，`--cached` index vs HEAD；文本文件逐文件输出
   `--- a/<path>`、`+++ b/<path>`、一个 `@@ -o,n +o,n @@` 头、`-`/`+` 行（公共前后缀裁剪，
   每侧最多 `CODE_VCS_DIFF_MAX_LINES/2`=100 行）；单侧 >16 MiB 或二进制计入 `skipped`；
   汇总 `vcs_diff=ok files=N added=N removed=N skipped=N`。unborn HEAD 上默认 diff 报
   `vcs_error: no commits yet`（既有行为）。
9. **共享 helper 归位**：`merge_index_stages`（读 index 的 stage 1/2/3 位图）与
   `save_add_index`（`add` 的 stage 写回）**移入 `Ccode_vcs_status`**；`cmd_add` 改调
   `status.save_add_index`；命令层保留**一行委托** `Ccode_vcs::merge_index_stages`
   （merge worker 的 3 处 `vcs.merge_index_stages` 调用不变），对 merge 侧完全透明，
   调用点语义不变（§2.4）。
10. **门禁预期**：smoke **568 不变**（本轮不加断言）；build/build_gen **37 源 0 error /
    0 warning**；旧/新差分 **≥100 步 0 差异**（help 不排除）；`action_diff` 20/20/20、
    `vcs_oracle.ps1` 不变；capability **35/35/0/0**（§4.1 占位由 Lead 回填）。
11. **不做**（P121+，见 §5/§6）：`Ccode_vcs_rev`/`Ccode_vcs_walk`/`Ccode_vcs_repo`/
    `Ccode_vcs_util` worker、index 写侧 worker、packfile/packed-refs/zlib、remote refspec/tag
    传输、gc 宽限期/count-objects/fsck、diff 重命名检测/上下文行/`--stat`、status stat cache。
12. **快照口径**：本文 §2/§4.4 按实现轮落盘代码只读校准；官方 build/smoke/差分数字由 Lead
    集成后回填（§4.1、§4.5）。

---

## 1. 背景

### 1.1 P119 之后：8 个 worker 已拆，status/diff 仍混在 1,715 行命令层

P106–P119 在 `src/code/code_vcs*` 里依次落了对象库/提交链（P106/P107）、三区
status/diff/rev-list（P108）、branch/tag/checkout（P109）、merge（P110）、Odb/Refs 拆分
（P111）、index v2 读取（P112）、diff3 冲突与 stage（P113）、`merge --continue`（P114）、
Tree/Commit worker 与守卫（P115）、Merge worker 与 diff3 段（P116）、cherry-pick/rebase
（P117）、remote/push/fetch/clone（P118）、reflog/reset/gc（P119）。P119 结束时的现状：

| 面 | P119 现状 | 证据 |
| --- | --- | --- |
| 文件/行数 | 18 个 vcs 文件 **11,027 行**；`code_vcs.cpp` **1,715**、`code_vcs.h` **199** | [116](116-p119-reflog-reset-gc.md) §2.7 |
| worker | **8 个值成员**：`odb`/`refs`/`index`/`tree`/`commit`/`merge`/`remote`/`gc` | [code_vcs.h:139-146](../../src/code/code_vcs.h) |
| status | `status_porcelain`（三态 XY）[:737-825](../../src/code/code_vcs.cpp)、`walk_status`（两态扫描）[:827-896](../../src/code/code_vcs.cpp)、`cmd_status`（参数/输出）[:898-933](../../src/code/code_vcs.cpp) **仍在命令类** | grep 命中 |
| diff | `code_vcs_emit_diff`（内核）[:27-81](../../src/code/code_vcs.cpp)、`cmd_diff` [:938-1046](../../src/code/code_vcs.cpp)、常量 [:20-22](../../src/code/code_vcs.cpp) **仍在命令类** | grep 命中 |
| 共享 helper | `merge_index_stages` [:710-726](../../src/code/code_vcs.cpp) + `cmd_add` 的 stage 写回段 [:630-678](../../src/code/code_vcs.cpp)（add 与 merge worker 复用） | [:635](../../src/code/code_vcs.cpp)、[code_vcs_merge.cpp:1257](../../src/code/code_vcs_merge.cpp) |
| 分派 | **26 个业务子命令 + help**：`status`（[:172](../../src/code/code_vcs.cpp)）、`diff`（[:177](../../src/code/code_vcs.cpp)） | [code_vcs.cpp:146-203](../../src/code/code_vcs.cpp) |
| help | **54 行 printf**：status 3 行（[:215-217](../../src/code/code_vcs.cpp)）、diff 1 行（[:218](../../src/code/code_vcs.cpp)） | [:205-262](../../src/code/code_vcs.cpp) |
| 动作 | `vcs` 仍 `BIT20`、`CODE_ACTION_COUNT`=21、64 个壳类空壳 | [code_action.i](../../src/code/code_action.i) 零改动 |
| 目标 | [104 §5.2](104-p107-code-folder-audit.md) 的 10 worker 目标还差 **Status/Rev/Util/Walk/Repo**；§8 #4 的 `CcodeVcsDiff` 是第 11 个 | 104 §5.2 行 467-497、§8 #4 行 651 |

> 表中行号是 **P119 快照（2026-12-01 05:21）** 的历史位置；P120 之后 `code_vcs.cpp` 已重排为
> 1,297 行（§2.7），行内链接只指向文件、不再对应原行号。P120 后的当前位置见 §2.4/§2.6
> 与 §2.7。

- [104 §5.2](104-p107-code-folder-audit.md) 的触发点是 `code_vcs.cpp` >800 行阈值且多个
  `cmd_*` 混编；P111–P119 已把 Odb/Refs/Index（读）/Tree/Commit/Merge/Remote/Gc 拆出，
  命令层从 **4,476 → 1,715 行**，但仍是阈值的 **2.1 倍**；P120 取其中最大的一块只读命令
  status/diff（约 380 行）继续瘦身。
- status/diff 是 **P108 落地的命令面**：P108 在 [code_vcs.cpp](../../src/code/code_vcs.cpp) 里
  新增 `status --porcelain` 三态与 `diff [--cached]`，当时就与对象库/命令层同文件；P111 拆分
  只动了 Odb/Refs、P115 动了 Tree/Commit，status/diff 一直顺延到 P120。

### 1.2 为什么 status/diff 是当前最自然的下一步

1. **排程最久**：[104 §5.2](104-p107-code-folder-audit.md) 把 `CcodeVcsStatus` 排为第 7 个
   worker、§8 #4 把 `CcodeVcsDiff` 排为第 11 个；P117 §6 #3、P118 §6 #1、P119 §6 #1 连续三轮
   把它列为下一轮第一建议。P111–P119 已完成 8 个 worker，本轮正好补齐 status/diff。
2. **只读命令、风险最低**：`status`/`diff` 命令本身只读 `.code/HEAD`（经 refs）、
   `.code/index`（经 tree）、工作区（经 tree）与对象字节（经 odb），拆分不涉写序、崩溃
   窗口与守卫；旧/新差分可以做「全部命令步 0 差异」的强冻结。（status worker 额外承载
   `add` 的 index 写回段 `save_add_index`，但只在 `vcs add` 路径走到，见 §2.2。）
3. **依赖已全部就绪**：status 需要 `refs.head_tree_files`、`tree.load_index`、
   `tree.walk_worktree`、`odb.hash_file_blob` 与 index stage 读取；diff 需要
   `refs.read_head`/`refs.head_tree_files`、`tree.load_index`/`tree.walk_worktree`、
   `odb.read_blob_payload`/`odb.read_file`——全部是 P111–P119 的现成接口，**不新增接口**。
4. **体积与耦合合适**：status 三块约 200 行（含注释）+ merge stage 状态约 70 行
   （`merge_index_stages` 与 `cmd_add` 内联 stage 写回段）、diff 两块约 170 行（含常量）；
   它们与命令层只通过「仓库路径 + 只读子 worker」耦合，没有 merge/checkout 那种写序纠缠。
5. **为 P121+ 的 index 写侧/rev worker 铺路**：先拆只读命令面，后续把 `Ccode_vcs_rev`/
   `Ccode_vcs_walk` 与 index 写侧 worker 落地时，命令层只剩「参数解析 + 薄委托」，拆分
   边际成本更低（§6）。

### 1.3 P120 实际落地（实现快照 2026-12-01 05:3x）

| 面 | P120 现状 | 证据 |
| --- | --- | --- |
| 文件 | 新增 `code_vcs_status.{h,cpp}`（76/347 行）、`code_vcs_diff.{h,cpp}`（52/229 行）；`code_vcs.cpp` **1,715 → 1,297**、`code_vcs.h` **199 → 205**；其余 16 文件零改动；22 文件 **11,319 行** | §2.1/§2.7 |
| status worker | `Ccode_vcs_status`：`cmd_status` + `status_porcelain` + `walk_status` + `merge_index_stages`/`save_add_index`（index stage 状态） | §2.2 |
| diff worker | `Ccode_vcs_diff`：`cmd_diff` + `emit_diff` + 3 个常量 | §2.3 |
| 接线 | 值成员 `status`/`diff`；指针 odb/refs/index/tree（diff 无 index）；`my_init` 接线、`sync_repo` 发布三路径 | §2.4 |
| 委托 | 命令层 `cmd_status`/`cmd_diff` 一行式包装；`run()` 26 条分派与 help 54 行零改动 | §2.4/§2.6 |
| 输出 | **零新增/零改动**；旧 568 条 smoke 断言零回归（不加新断言） | §4.2 |
| build | build/build_gen 源列表 **35 → 37**（+2 个 `.cpp`） | build.ps1/build_gen.ps1 |
| 行数阈值 | 命令层 **1,297 行**仍 **>800 阈值**；达到 104 §5.2 的「run+help ≈150–200 行」还需 P121+ 继续拆 | §5 #1 |

### 1.4 排程与合同偏差（如实报告）

1. **命名偏差**：[104 §5.2](104-p107-code-folder-audit.md) 的命名决策是类用 `CcodeVcsStatus`/
   `CcodeVcsDiff`（CamelCase），并注明旧 `Ccode_vcs` 下划线偏差「P114 统一」。P120 实现与
   P111/P115 一致，沿用 **`Ccode_vcs_status` / `Ccode_vcs_diff`**（与现有 8 个 worker 同风格、
   与 snake_case 文件 `code_vcs_status.cpp` 对应）。本文按**实现快照**记录，按 AGENTS
   「代码赢」原则如实报告；统一改名留给 Lead/用户决策。
2. **rev-list 未一起拆**：[116 §6 #1](116-p119-reflog-reset-gc.md) 建议把 `cmd_rev_list` 与
   status/diff 一起收进 `Ccode_vcs_status`/`Ccode_vcs_rev`；P120 只拆 status/diff（Lead 口径，
   build 只 +2 源），`cmd_rev_list`（[code_vcs.cpp:849-852](../../src/code/code_vcs.cpp)）与
   `Ccode_vcs_rev`/`Ccode_vcs_walk` 顺延 P121+（§5 #2、§6 #5）。
3. **与 P115 的差异**：P115 拆分时顺手改了 help +2 行守卫说明，旧/新差分需排除 help 步；
   P120 **不改 help、不改任何输出**，因此旧/新差分**不排除 help 步**（§4.3）。
4. **共享 helper 一起归位**：`merge_index_stages` 同时服务 `add`（决定写 L1 文本还是二进制
   冲突 index）与 merge worker（三处 `vcs.merge_index_stages` 调用），`cmd_add` 的 stage 写回
   段也内联在命令层；本轮把它们收进 `Ccode_vcs_status`（`merge_index_stages`/
   `save_add_index`），`cmd_add` 改调 `status.save_add_index`；命令层保留
   `merge_index_stages` 一行委托，merge worker 的调用点不变，**语义与写序不变**（§2.2/§2.4）。
5. **文档索引**：README/DEVELOPER-GUIDE/AGENTS §5/104 §7/108–116 §7 的 smoke 568、capability
   note、文档索引 01–117 由 Lead 集成时统一回填（本文写域外）。

### 1.5 本轮范围与非目标

| 做（P120，契约） | 不做（P121+，见 §5/§6） |
| --- | --- |
| 新增 `Ccode_vcs_status`：`cmd_status`/`status_porcelain`/`walk_status` | 新增 status 子命令/选项（`--ignored`、`-uno`、stat cache、`--ahead/--behind`） |
| 新增 `Ccode_vcs_diff`：`cmd_diff`/`emit_diff`/3 个常量 | diff 重命名/复制检测、上下文行（`-U`）、`--stat`/`--name-only`、`--no-index` |
| 命令层 `cmd_status`/`cmd_diff` 改薄委托；`run()`/help/动作表零改动 | `Ccode_vcs_rev`/`Ccode_vcs_walk`/`Ccode_vcs_repo`/`Ccode_vcs_util` worker |
| status/diff 命令只读；status worker 额外承载 add 的 index 写回（`save_add_index`，行为不变） | index 写侧 worker（DIRC v2 写/stat cache/add stage） |
| build/build_gen 源列表 35 → 37 | packfile/packed-refs/zlib、remote refspec/tag 传输、gc 宽限期 |
| 旧/新 exe ≥100 步差分 0 差异；smoke 568 零回归（不加断言） | 改 `vcs_*` 输出/退出码/`.code/` 文件字节/对象 oid |
| 本文只新增 doc；capability note 追加一处；条目数 35 不变 | 改 README/AGENTS/104–116 等写域外文档（Lead 集成时统一回填） |

---

## 2. 设计

### 2.1 文件布局与类图（P120 实现快照）

**目录/文件布局**（`src/code/`，P120 后）：

```text
src/code/
  code_vcs.h/.cpp            命令层：run/help/find_repo/sync_repo + 剩余子命令体
                             （init/hash-object/cat-file/rev-parse/add/write-tree/branch/tag/
                             commit/log/rev-list/checkout/merge/cherry-pick/rebase/read-tree/
                             ls-files/remote/fetch/push/clone/reflog/reset/gc/help）
                             + 薄委托 cmd_status/cmd_diff + merge_index_stages（一行委托到 status）
  code_vcs_status.h/.cpp     新增（build 第 36 个源）：Ccode_vcs_status
                             = cmd_status（--short 两态 / --porcelain 三态）
                             + status_porcelain（HEAD/index/worktree 三视图 XY + 冲突码）
                             + walk_status（工作区递归扫描 ??/M）
                             + merge_index_stages / save_add_index（index stage 1/2/3 读取 +
                               add 解决路径后的 stage-0 写回）
  code_vcs_diff.h/.cpp       新增（build 第 37 个源）：Ccode_vcs_diff
                             = cmd_diff（工作区 vs index / --cached index vs HEAD）
                             + emit_diff（简化 unified diff 内核）
                             + CODE_VCS_DIFF_MAX / CODE_VCS_DIFF_MAX_LINES / CODE_VCS_DIFF_SIDE_LINES
  code_vcs_odb.h/.cpp        对象库（P111，不变）
  code_vcs_refs.h/.cpp       引用层 refs/HEAD/reflog（P111，不变）
  code_vcs_index.h/.cpp      二进制 DIRC 读取（P112，不变；写侧在 tree/merge/status）
  code_vcs_tree.h/.cpp       tree/index 文本/工作区物化/checkout（P115，不变）
  code_vcs_commit.h/.cpp     commit/ident/父链/历史（P115，不变）
  code_vcs_merge.h/.cpp      merge/cherry-pick/rebase 引擎（P116/P117，不变）
  code_vcs_remote.h/.cpp     远程协议（P118，不变）
  code_vcs_gc.h/.cpp         可达性/loose 清理（P119，不变）
```

**类图（文字版）**：

```text
Object（src/object/object.h，唯一根）
 ├─ Ccode_vcs                   命令层（run() 分派 + help + 剩余子命令体）
 │    ├─ 值成员 Ccode_vcs_odb     odb;      本地对象库
 │    ├─ 值成员 Ccode_vcs_refs    refs;     refs/HEAD/reflog
 │    ├─ 值成员 Ccode_vcs_index   index;    二进制 DIRC 读取（只读）
 │    ├─ 值成员 Ccode_vcs_tree    tree;     树构建/物化/checkout
 │    ├─ 值成员 Ccode_vcs_commit  commit;   身份/父链/log
 │    ├─ 值成员 Ccode_vcs_merge   merge;    merge/cherry-pick/rebase
 │    ├─ 值成员 Ccode_vcs_remote  remote;   本地路径远端协议
 │    ├─ 值成员 Ccode_vcs_gc      gc;       可达性 + loose 清理（P119）
 │    ├─ 值成员 Ccode_vcs_status  status;   P120 新增（持 odb/refs/index/tree 指针；含 merge stage 状态）
 │    └─ 值成员 Ccode_vcs_diff    diff;     P120 新增（持 odb/refs/tree 指针）
 ├─ Ccode_vcs_status           status 两态/三态 + merge stage 状态 worker（不实现 deal_cmd、不进动作表；
 │                             唯一写路径 save_add_index 写 .code/index）
 └─ Ccode_vcs_diff             只读行 diff worker（不实现 deal_cmd、不进动作表）
```

- **组合而非继承**：两个新 worker 都直接派生 `Object`；命令对象以值成员持有，
  `my_init` 里接线指针（[code_vcs.cpp:43-49](../../src/code/code_vcs.cpp)），
  `sync_repo()` 发布 `cwd/repo_root/repo_dir`（[code_vcs.cpp:88-93](../../src/code/code_vcs.cpp)），
  沿用 P117/P118/P119 的接线方式。
- **不实现 `deal_cmd`、不进动作表**：status/diff 仍是 `vcs` 子命令，由 `Ccode_vcs::run()`
  分派（[code_vcs.cpp:96-153](../../src/code/code_vcs.cpp)）；`vcs` 仍 `BIT20`、
  `CODE_ACTION_COUNT`=21（[code_action.i](../../src/code/code_action.i) 零改动）。
- **命名/别名**：两个 worker 的 `my_init` 设 `name`/`alias`
  （`Ccode_vcs_status`/`code_vcs_status`、`Ccode_vcs_diff`/`code_vcs_diff`）；每个 `.cpp`
  末尾有 `#if CODE_VCS_STATUS_TEST`/`CODE_VCS_DIFF_TEST` 守卫 `main`（默认 0），
  沿用 AGENTS §2 与既有 worker 约定。

### 2.2 `Ccode_vcs_status`：三视图比较 + status 子命令

**职责**（照 P119 快照原样搬迁，不改语义；实现文件
[code_vcs_status.h:45-71](../../src/code/code_vcs_status.h) 与
[code_vcs_status.cpp:44-330](../../src/code/code_vcs_status.cpp)）：

1. **`cmd_status(args, vcs)`**：解析 `--short|-s`、`--porcelain`（未知选项报
   `vcs_error: unknown option: <a>`、exit 1）→ `find_repo()`（失败报
   `vcs_error: not a repository (no .code directory from <cwd>)`）→ `--porcelain` 走
   `status_porcelain()`；否则 `tree.load_index()` + `walk_status()`，**先**（`--short` 不打印）
   打印旧汇总 `vcs_status=ok untracked=N modified=N`，再按 map 序打印
   `vcs_status_line <??|M> <path>`。
2. **`status_porcelain()`**：三视图并集——`tree.load_index`（index）、
   `refs.head_tree_files`（HEAD tree）、`tree.walk_worktree`（工作区）、
   `merge_index_stages`（冲突 stage 位图）；排序去重后逐路径输出：
   - `X`（index vs HEAD）：缺失→`A`、HEAD 有 index 无→`D`、oid 不同→`M`、相同→`_`；
   - `Y`（worktree vs index）：index 有工作区无→`D`、内容不同→`M`、相同→`_`；
   - 三处都没有→`vcs_status_line ?? <path>` 并计 untracked；
   - 冲突路径→git 两字母冲突码 `UU/AA/DU/UD`（`code_vcs_conflict_code`），计入 conflicts；
   - 汇总 `vcs_status=ok staged=N unstaged=N untracked=N`，**仅 conflicts>0 时**追加
     ` conflicts=N`（无冲突汇总与 P108 逐字节一致）。
3. **`walk_status(dir, rel, depth, index, hits, untracked, modified)`**：工作区递归扫描
   （深度上限 `CODE_VCS_MAX_DEPTH`=128、单路径 `CODE_VCS_MAX_PATH`、depth 0 跳过 `.code`、
   `odb.hash_file_blob` 与 index oid 比较），命中 `??`/`M` 并计数；大文件/读失败
   `vcs_warn` 后跳过（既有行为）。
4. **`merge_index_stages(stages)`**：读 `.code/index`（`index.read_index`），把每个 stage
   1/2/3 条目压成 `path -> 1<<stage` 位图（bit 1=base、bit 2=ours、bit 3=theirs）；index
   缺失/只有 stage 0 ⇒ 空 map（无冲突）；读失败返回 1。status 用它算 `UU/AA/DU/UD`，
   merge --continue/--abort 守卫（[code_vcs_merge.cpp](../../src/code/code_vcs_merge.cpp)）
   用它判未解决路径，`cmd_add` 用它决定 index 写回形态。命令层保留一行委托
    `Ccode_vcs::merge_index_stages`（`this->status.merge_index_stages`），merge worker 的
   三处 `vcs.merge_index_stages` 调用不用改（`merge_index_stages` 本身由 merge worker 的
   continue/abort/pick 三处守卫使用）。
5. **`save_add_index(index, changes)`**：`cmd_add` 解决冲突路径后的 index 写回段（原
   [code_vcs.cpp:630-678](../../src/code/code_vcs.cpp) 内联）——读现有 binary index，保留
   其它路径的 stage 1/2/3 条目，把本次 add 的路径写成 stage 0；仍有其它未解决路径时写回
   binary DIRC v2（`index.save_binary_index`），全部解决后写回 L1 文本 index
   （`tree.save_index`）。这是 status worker 的**唯一写路径**（只写 `.code/index`）。
6. **只读边界**：除 `save_add_index` 外不写任何文件（不写 ref/HEAD/工作区/对象）；
   `hits` 用 `std::map` 保证输出顺序稳定；错误/警告文案沿用命令层的
   `code_vcs_error`/`code_vcs_warn`。

**方法清单**（旧位置为 P119 快照 `code_vcs.cpp` 行号；新位置以实现快照行号为准）：

| # | 方法 | 旧位置（`code_vcs.cpp`） | 职责 / 契约 | 备注 |
| --- | --- | --- | --- | --- |
| 1 | 构造/析构/`my_init`/`my_size` | 无（新） | name/alias、清路径、依赖指针置 `nullptr` | 生命周期样板 |
| 2 | `cmd_status` | `:898-933`（36 行） | status 子命令体：参数、仓库、两态/三态分发 | 新 worker 唯一子命令入口 |
| 3 | `status_porcelain` | `:737-825`（89 行） | 三视图 XY + 冲突码 + 汇总 | 只读；冲突码来自 stage 位图 |
| 4 | `walk_status` | `:827-896`（70 行） | 工作区递归扫描 → `??`/`M` | 旧两态输出内核 |
| 5 | `merge_index_stages` | `:710-726`（20 行） | index stage 1/2/3 位图读取 | 从命令层移入；status/merge/add 共用 |
| 6 | `save_add_index` | `:630-678`（约 49 行，原 `cmd_add` 内联段） | add 的 stage-0 写回；保留其它路径 stage | status worker 唯一写入点（`.code/index`） |

**数据成员**：`cwd`/`repo_root`/`repo_dir`（由命令层发布）+ `Ccode_vcs_odb *odb`/
`Ccode_vcs_refs *refs`/`Ccode_vcs_index *index`/`Ccode_vcs_tree *tree`（命令层持有、构造后
接线）；stage 位图读取与 add 的 stage 写回都由本 worker 提供（`merge_index_stages`/
`save_add_index`）——`cmd_add` 经 `this->status.save_add_index` 调用，merge worker 经命令层
`vcs.merge_index_stages` 一行委托调用。
**不变量**：三视图都取「扁平 `path→oid` 映射」再比较；输出行只在 `cmd_status`/`status_porcelain`
打印；除 `save_add_index` 外永不写仓库；index 写回形态（binary DIRC v2 vs L1 文本）与
P114–P119 逐字节一致。

### 2.3 `Ccode_vcs_diff`：两组映射比较 + 简化 unified diff

**职责**（照 P119 快照原样搬迁，不改语义；实现文件
[code_vcs_diff.h:31-47](../../src/code/code_vcs_diff.h) 与
[code_vcs_diff.cpp:15-212](../../src/code/code_vcs_diff.cpp)）：

1. **`cmd_diff(args, vcs)`**：解析 `--cached`（未知选项报 `vcs_error: unknown option: <a>`）→
   `find_repo()` → `tree.load_index()` → `refs.read_head()`；非 `--cached` 且 unborn HEAD 报
   `vcs_error: no commits yet`、exit 1；选两侧映射：
   - 默认：旧 = index，新 = `tree.walk_worktree`（工作区）；
   - `--cached`：旧 = `refs.head_tree_files`（HEAD tree），新 = index；
   并集排序去重，两侧 oid 相同则跳过；对象侧用 `odb.read_blob_payload`，工作区侧用
   `odb.read_file`（`CODE_VCS_DIFF_MAX`=16 MiB 上限，超限计入 skipped）；工作区内容未知
   （walk 返回空串）`vcs_warn` 后计 skipped；读失败 `vcs_error: can not read file: <path>`。
2. **`emit_diff(path, old, new, added, removed, skipped)`**：两侧 >16 MiB 或二进制→skipped；
   按行切分、公共前缀/后缀裁剪（无变化返回 0 且不计数）；`old_mid/new_mid` 计入
   `added/removed`；打印 `--- a/<path>`、`+++ b/<path>`、`@@ -<start>,<n> +<start>,<n> @@`、
   `-` 行（旧侧）与 `+` 行（新侧），每侧最多 `CODE_VCS_DIFF_SIDE_LINES`=100 行（超出截断但
   `added/removed` 计完整数）；成功返回 0、跳过返回 1。
3. **汇总**：`vcs_diff=ok files=N added=N removed=N skipped=N`（files 为真正 emit 的文件数，
   added/removed 为行数，skipped 为二进制/超限/内容未知文件数）。
4. **只读**：不写对象/index/ref/工作区；diff 只读对象字节与工作区文件。

**方法清单**（旧位置为 P119 快照；`emit_diff` 由文件内 static 函数搬为 worker 内部
free function，不导出）：

| # | 方法 | 旧位置（`code_vcs.cpp`） | 职责 / 契约 | 备注 |
| --- | --- | --- | --- | --- |
| 1 | 构造/析构/`my_init`/`my_size` | 无（新） | name/alias、清路径、依赖指针置 `nullptr` | 生命周期样板 |
| 2 | `cmd_diff` | `:938-1046`（109 行） | diff 子命令体：参数、仓库、两侧映射选择、逐文件 emit、汇总 | 新 worker 唯一子命令入口 |
| 3 | `emit_diff` | `:27-81`（55 行）+ 常量 `:20-22` | 简化 unified diff 内核：二进制/超限跳过、前后缀裁剪、±行上限 | 文件内 static/free function，不导出 |
| 4 | 常量 | `:20-22` | `CODE_VCS_DIFF_MAX`=16 MiB、`CODE_VCS_DIFF_MAX_LINES`=200、`CODE_VCS_DIFF_SIDE_LINES`=100 | 随内核进入 diff 模块 |

**数据成员**：`cwd`/`repo_root`/`repo_dir` + `Ccode_vcs_odb *odb`/`Ccode_vcs_refs *refs`/
`Ccode_vcs_tree *tree`（diff 不直接用 `Ccode_vcs_index`：index 读取经 tree 的
`load_index`）。
**不变量**：比较单位是「扁平 `path→oid` 映射」，只有 oid 不同才读字节；输出顺序按 path
字典序；单文件输出上限 200 行、对象/工作区单侧读取上限 16 MiB（既有契约）。

### 2.4 接线与薄委托

**命令对象字段/接线**（实现快照）：

```text
Ccode_vcs::my_init:
    this->status.odb = &this->odb;      this->status.refs = &this->refs;
    this->status.index = &this->index;  this->status.tree = &this->tree;
    this->diff.odb = &this->odb;        this->diff.refs = &this->refs;
    this->diff.tree = &this->tree;
Ccode_vcs::sync_repo:
    status/diff 的 cwd/repo_root/repo_dir 三路径同步发布（与 odb/refs/... 一致）
```

**薄委托**（命令层保留的入口，`run()`/help 不动；[code_vcs.cpp:612-628](../../src/code/code_vcs.cpp)）：

```text
int Ccode_vcs::cmd_status(std::vector<std::string> &args)
{
    return this->status.cmd_status(args, *this);
}
int Ccode_vcs::cmd_diff(std::vector<std::string> &args)
{
    return this->diff.cmd_diff(args, *this);
}
```

- **委托方向**：命令层 → worker（`this->status.cmd_status` / `this->diff.cmd_diff`）；
  worker 反向只调用 `vcs.find_repo()`（仓库发现）并用已发布字段/自己的子 worker 读仓库，
  不回调命令层的参数解析/输出逻辑。
- **为什么 worker 入口带 `Ccode_vcs &vcs`**：与 P115/P116/P117 的
  `cmd_commit(args, *this)`/`cmd_merge(args, *this)`/`merge_continue(vcs)` 同风格——worker 需要
  `find_repo()`/`repo_root`/共享 helper 时直接拿命令对象，避免复制上下文；`Ccode_vcs` 只在
  `.cpp` 里被 include（头文件仅前向声明）。
- **共享 helper 归位**：`merge_index_stages` 与 `cmd_add` 的 stage 写回段一起移入
  `Ccode_vcs_status`：`cmd_add` 改调 `this->status.save_add_index(index, changes)`
  （[code_vcs.cpp:582](../../src/code/code_vcs.cpp)）；命令层保留一行委托
  `Ccode_vcs::merge_index_stages` → `this->status.merge_index_stages(stages)`
  （[code_vcs.cpp:613-616](../../src/code/code_vcs.cpp)），因此 merge worker 的三处
  `vcs.merge_index_stages(...)`（[code_vcs_merge.cpp:1257/1832/2208](../../src/code/code_vcs_merge.cpp)）
  **完全不用改**。拆分后 stage 语义只有一份实现，`vcs add` 路径上的 index 写回行为不变
  （binary DIRC v2 ↔ L1 文本的切换判据仍是「是否还有其它未解决路径」）。
- **运行顺序**：`run()` 先 `code_vcs_get_cwd()` + `sync_repo()`，因此 worker 在命令体内读到的
  仓库路径总是最新的（与 P115–P119 一致）。

### 2.5 输出契约与行为冻结

| 面 | P120 后的契约 |
| --- | --- |
| `vcs_*` stdout（既有 26 命令） | **全部冻结**（P106–P119 smoke 568 条断言逐字节/正则）；status/diff 输出不变 |
| `vcs help` | **不变**（仍 54 行 printf；本轮不加行、不改行） |
| `vcs_*` stderr | 冻结：`vcs_error:`/`vcs_warn:` 行文本与顺序不变 |
| 退出码 | 冻结：status/diff 成功 0，参数/仓库/IO 错误 1；`main_return_value` 不变 |
| `.code/` 文件 | **status/diff 查询路径零写入**；唯一例外是 `vcs add` 的 index stage 写回（`status.save_add_index`，行为与 P114–P119 逐字节一致）；status/diff 不产生/截断/重命名任何 ref/HEAD/对象文件 |
| 对象 oid | 冻结：不写对象、不重算任何既有对象 |
| 动作表 / `vcs` 动作 | 冻结：`vcs` 仍 `BIT20`、`CODE_ACTION_COUNT`=21；64 个壳类保持空壳 |
| 平台 | Windows 分支实测；Linux 分支只编译未运行（P106–P119 同样限制） |

### 2.6 help / 分派 / 常量

- **`vcs help`**：54 行 printf **零改动**（status 3 行 [:165-167](../../src/code/code_vcs.cpp)、
  diff 1 行 [:168](../../src/code/code_vcs.cpp) 原样保留）。这是本轮与 P115（help +2 行）的
  关键差异：旧/新差分**不需要排除 help 步**。
- **分派**：`run()` 的 26 条分派（[:118-149](../../src/code/code_vcs.cpp)）零改动，
  `status`/`diff` 两条仍指向 `Ccode_vcs::cmd_status`/`cmd_diff`（薄委托）。
- **常量**：3 个 diff 常量（16 MiB / 200 行 / 100 行）随 diff 内核移入 `code_vcs_diff` 模块；
  status 复用 `CODE_VCS_MAX_DEPTH`(128)/`CODE_VCS_MAX_PATH`(4096)（[code_vcs_odb.h](../../src/code/code_vcs_odb.h)），
  **不新增常量**。
- **不新增子命令/选项**：`vcs status [--short|--porcelain]`、`vcs diff [--cached]` 语法与
  P108–P119 完全一致。

### 2.7 行数预算 / 实现快照

| 文件 | P119 基线 | P120 实现快照（2026-12-01 05:3x） | 变化 |
| --- | --- | --- | --- |
| `code_vcs.cpp` | 1,715 | **1,297** | −418（status 三块约 204 行 + merge stage 约 69 行 + diff 两块约 173 行搬出；新增 2 个薄委托、2 处接线/发布与注释） |
| `code_vcs.h` | 199 | **205** | +6（2 个 include、2 个值成员、P120 注释段、`merge_index_stages` 委托注释） |
| `code_vcs_status.h` | — | **76** | 新增（类/职责注释/5 个方法声明/4 个依赖指针/生命周期） |
| `code_vcs_status.cpp` | — | **347** | 新增（构造/`my_init`、`merge_index_stages`、`save_add_index`、`status_porcelain`、`walk_status`、`cmd_status`、guarded main） |
| `code_vcs_diff.h` | — | **52** | 新增（类/职责注释/`cmd_diff` 声明/3 个依赖指针/生命周期） |
| `code_vcs_diff.cpp` | — | **229** | 新增（`code_vcs_emit_diff` 内核 + 3 常量、构造/`my_init`、`cmd_diff`、guarded main） |
| 其余 16 个 vcs 文件 | 9,113 | **零改动** | 0（merge worker 经命令层一行委托继续调用 `merge_index_stages`） |
| **合计** | **11,027（18 文件）** | **11,319（22 文件）** | **+292** |
| build 源列表 | 35 | **37** | +2（`code_vcs_status.cpp`、`code_vcs_diff.cpp`） |
| smoke `Check` | 568 | **568** | 0（本轮不加断言） |
| `vcs help` printf | 54 | **54** | 0 |
| 子命令 | 26 业务 + help | **26 业务 + help** | 0 |

- 行数取自实现轮落盘快照；若 Lead 集成时再修补，以最终代码为准（§4.5 #4）。
- 拆分本身只搬代码：新 worker 的样板（类声明、构造/析构、`my_init`、转发、guarded main）
  是净增的行数，**没有新增语义**。

---

## 3. 使用示例

> 以下 `vcs ...` 均指 `code_cli.exe vcs ...`；`$` 前缀是命令，紧跟的 `vcs_*` 行是**实现契约**
> 输出（`<...>` 为字段占位）。P120 是纯结构拆分，**本文所有示例输出在 P119 与 P120 上
> 逐字节相同**，可作为旧/新差分的手工对照（§4.3）。

### 3.1 status 旧两态（默认 / --short）

```bash
$ vcs status
vcs_status=ok untracked=0 modified=1
vcs_status_line M a.txt                      # map 序（字典序）逐行
$ vcs status --short
vcs_status_line M a.txt                      # 不打印汇总行
$ vcs status -s
vcs_status_line M a.txt
$ vcs status --porcelain
vcs_status_line _M a.txt
vcs_status=ok staged=0 unstaged=1 untracked=0
```

- 旧两态（无 `--porcelain`）比较的是 **index vs 工作区**：未跟踪 `??`、内容变化 `M`；
  默认先汇总后明细，`--short|-s` 只打明细。
- `--porcelain` 是三视图（HEAD↔index↔worktree）XY 行，见下节。

### 3.2 status --porcelain 三态与冲突码

```bash
$ ...在已提交的 a.txt 上做三类改动...
$ vcs status --porcelain
vcs_status_line A_ new.txt                   # index 新增（HEAD 无、index 有）
vcs_status_line M_ a.txt                     # index 相对 HEAD 修改
vcs_status_line _M b.txt                     # 工作区相对 index 修改
vcs_status_line ?? untracked.txt             # 三处都没有
vcs_status=ok staged=2 unstaged=1 untracked=1
$ ...merge 冲突后...
$ vcs status --porcelain
vcs_status_line UU a.txt                     # stage 2+3
vcs_status_line AA both_added.txt            # stage 2+3 无 base
vcs_status_line DU del_by_us.txt
vcs_status_line UD del_by_them.txt
vcs_status=ok staged=0 unstaged=0 untracked=0 conflicts=4
```

- `X` = index vs HEAD（`A` 新增 / `M` 修改 / `D` 删除 / `_` 相同）；`Y` = worktree vs index
  （`M` / `D` / `_`）；`??` 未跟踪；冲突路径直接打印 `UU/AA/DU/UD` 且**不再打印两列**。
- 汇总行**只在冲突数 >0 时**追加 ` conflicts=N`，因此无冲突仓库的汇总行与 P108 逐字节相同。

### 3.3 diff（默认 / --cached）

```bash
$ vcs diff
--- a/a.txt
+++ b/a.txt
@@ -1,1 +1,1 @@
-one
+two
vcs_diff=ok files=1 added=1 removed=1 skipped=0
$ vcs diff --cached
--- a/a.txt
+++ b/a.txt
@@ -1,1 +1,1 @@
-one
+two
vcs_diff=ok files=1 added=1 removed=1 skipped=0
```

- 默认比较 **index vs 工作区**；`--cached` 比较 **HEAD tree vs index**。
- 输出为**简化的 unified diff**：`--- a/<path>` / `+++ b/<path>` / 一个 `@@ -o,n +o,n @@` 头，
  然后 `-`（旧侧）与 `+`（新侧）行；公共前缀/后缀不打印，每侧最多 100 行。
- 二进制或单侧 >16 MiB 的文件计入 `skipped`、不打印内容；unborn HEAD 上默认 diff 报
  `vcs_error: no commits yet`、exit 1。

### 3.4 错误场景（P120 前后逐字节一致）

```bash
$ vcs status --bogus
vcs_error: unknown option: --bogus        # stderr；exit 1
$ vcs diff --staged
vcs_error: unknown option: --staged       # stderr；exit 1（只认 --cached）
$ cd E:\tmp\not_a_repo
$ vcs status
vcs_error: not a repository (no .code directory from E:\tmp\not_a_repo)   # exit 1
$ cd E:\tmp\empty_repo                    # 已 init、未提交
$ vcs diff
vcs_error: no commits yet                 # 默认 diff 需要 HEAD；exit 1
$ vcs diff --cached                       # --cached 在 unborn HEAD 上可工作
vcs_diff=ok files=0 added=0 removed=0 skipped=0
```

### 3.5 拆分前后对照（同一序列逐字节相同）

```text
同一仓库、同一工作区，旧 exe（P119 构建）与新 exe（P120 构建）各跑一遍：
  vcs init . ; set-content a.txt one ; vcs add a.txt ; vcs commit -m one ;
  set-content a.txt two ; vcs status ; vcs status --porcelain ; vcs status -s ;
  vcs diff ; vcs add a.txt ; vcs status --porcelain ; vcs diff --cached ;
  ...（其余命令步见 §4.3，共 ≥100 步）
⇒ stdout/stderr/退出码/对象 oid 全部相同（差异=0，help 也不排除）
```

---

## 4. 验证

### 4.1 官方门禁（Lead 回填）

```text
<!-- LEAD: build.ps1 / build_gen.ps1 0 error / 0 warning，37 源 -->
<!-- LEAD: smoke.ps1 pass=568 fail=0（本轮 0 条新断言，旧 568 条零回归） -->
<!-- LEAD: 旧/新 exe 差分 ≥100 步，stdout/stderr/退出码差异=0（help 不排除） -->
<!-- LEAD: action_diff 20/20/20、vcs_oracle.ps1 结果不变 -->
<!-- LEAD: capability 35/35/0/0；doc_links broken=0 -->
```

> 实现轮（split4-worker）已在**隔离临时副本**完成预演并全部通过（build/build_gen 0/0、
> smoke 568/568、旧/新差分 230 步 0 差异、Linux 3 个改动 cpp 0 warning、vcs_oracle=ok；
> 共享 `code_cli.exe` 未覆盖），详细数字见 §4.4。官方共享位置复跑与 `action_diff` 仍由
> Lead 回填上述占位。

### 4.2 smoke：568 条零回归（本轮不加断言）

P120 不改任何输出，所以 smoke 断言集与 P119 完全相同（**568 条 `Check`**）。
与本轮直接相关的既有断言（[smoke.ps1](../../ai/code-package/validation/smoke.ps1)）：

| `Check` 标签 | 行号 | 断言要点 |
| --- | --- | --- |
| `vcs status untracked` | [:1278](../../ai/code-package/validation/smoke.ps1) | `vcs_status=ok untracked=1 modified=0` |
| `vcs status clean` | [:1304](../../ai/code-package/validation/smoke.ps1) | `vcs_status=ok untracked=0 modified=0` |
| `vcs status porcelain` | [:1320](../../ai/code-package/validation/smoke.ps1) | `_M a.txt` + `staged=0 unstaged=1 untracked=0` |
| `vcs diff worktree` | [:1322](../../ai/code-package/validation/smoke.ps1) | `vcs_diff=ok files=1 added=1 removed=1` |
| `vcs status staged` | [:1325](../../ai/code-package/validation/smoke.ps1) | `M_ a.txt` + `staged=1 unstaged=0` |
| `vcs diff cached` | [:1327](../../ai/code-package/validation/smoke.ps1) | `vcs_diff=ok files=1 added=1 removed=1` |
| `vcs diff3 markers` | [:1486](../../ai/code-package/validation/smoke.ps1) | 冲突 marker 布局（间接依赖 status 冲突态） |
| `vcs diff3 invalid style` | [:1490](../../ai/code-package/validation/smoke.ps1) | `invalid VCS_MERGE_CONFLICT_STYLE` |

- 预期：**pass=568 fail=0**（与 AGENTS §5 冻结口径一致）；本轮**不新增** `Check`。
- 拆分轮不加断言的依据：输出逐字节冻结（§2.5），旧断言本身就是拆分正确性的回归证据；
  如需更强保障，P121 建议补 worker 单测（§6 #8）。

### 4.3 旧/新差分：≥100 步 0 差异

**方法**：

1. 保留 P119 构建的 `code_cli.exe` 为 `code_cli_old.exe`（或从 P119 tag/工作区快照重建）；
2. 用同一份脚本在 `%TEMP%` 建两个独立仓库，分别跑**同一命令序列**（≥100 步），收集
   stdout/stderr/退出码/新生成对象 oid；
3. 逐字节 diff；P120 预期 **differences=0**（**不排除 `vcs help` 步**——本轮 help 零改动）。

**建议覆盖的命令步**（P106–P119 全部子命令 + status/diff 重点）：

```text
init / init --bare / hash-object (-w) / cat-file -t|-p / rev-parse /
status（默认/--short/--porcelain，含 untracked/modified/staged/冲突态）/
diff（默认/--cached，含二进制/大文件跳过路径）/
add / write-tree / commit（-a）/ log / rev-list（--max-count）/
branch（list/create）/ tag（lightweight/annotated）/ checkout（branch/commit）/
merge（ff/--no-ff/冲突/--abort/--continue）/ cherry-pick（clean/--no-commit/冲突/--continue/
--abort）/ rebase（up-to-date/ff/replay/冲突/--continue/--abort）/
read-tree / ls-files（--stage）/ remote（add/remove/list）/ fetch / push / clone /
reflog（--limit）/ reset（--soft/--mixed/--hard）/ gc（--dry-run）/ help
```

**判定**：所有命令步 stdout、stderr、退出码、对象 oid、`.code/` 文件字节**完全一致**
（`differences=0`；步数由 Lead 实测回填）。status/diff 的每个分支都至少出现一次
（两态/三态/`--cached`/跳过/错误路径），旧/新差分才足以证明搬迁无副作用。

**实现轮预演（split4-worker，隔离副本）**：旧（P119 共享 exe 的副本）/新**230 命令步 +
仓库状态 hash 0 差异**，覆盖 `status --porcelain`/`--short`/`diff`/`--cached`、
`UU/AA` 冲突与**双冲突多路径 add 保留 stage**、cherry-pick/rebase 冲突态 status、
reset/reflog/gc；`vcs help` 步也 **0 差异**（§4.4）。

### 4.4 本文实测（doc-worker44，2026-12-01 05:3x）

- **只读基线（P119 快照）**：18 个 vcs 文件 **11,027 行**；`code_vcs.cpp` **1,715**、
  `code_vcs.h` **199**；8 个 worker；26 业务子命令 + help；help **54** 行；smoke `Check`
  **568**；build/build_gen 源列表 **35**；`src/code` grep `Ccode_vcs_status`/`Ccode_vcs_diff` = 0
  （P120 前）。
- **capability.json 改后**：`python -c "import json; json.load(...)"` 通过（`items=35`），
  `vcs-object-store` note 末尾为 `; P120 status/diff workers`；
  `python ai\code-package\tools\capability_check.py` →
  `capability=ok total=35 supported=35 partial=0 planned=0`（本文实测，2026-12-01）。
- **P120 实现快照（split4-worker 落盘后本文只读核对）**：新增
  [code_vcs_status.h](../../src/code/code_vcs_status.h)/[code_vcs_status.cpp](../../src/code/code_vcs_status.cpp)
  **76/347 行**、[code_vcs_diff.h](../../src/code/code_vcs_diff.h)/[code_vcs_diff.cpp](../../src/code/code_vcs_diff.cpp)
  **52/229 行**；`code_vcs.cpp` **1,715 → 1,297**、`code_vcs.h` **199 → 205**；22 文件
  **11,319 行**（+292）；build 源列表 **35 → 37**；命令层 `cmd_status`/`cmd_diff`/
  `merge_index_stages` 为一行式委托；`run()` 与 help 零改动（§2.7）。
- **doc_links（本文加入后）**：`doc_links=ok files=122 links=1609`（无 broken，本文实测，
  2026-12-01）。
- **独立编译（doc-worker44，输出到 `%TEMP%`，不覆盖共享 `code_cli.exe`）**：按
  [build.ps1](../../ai/code-package/validation/build.ps1) 同参数（37 源、`-Wall -Wextra`）
  编译 `%TEMP%\code_cli_p120_doccheck.exe`：**exit 0、无 error/warning**（2026-12-01 05:4x，
  只读验证；官方 build 由 Lead 回填）。
- **冒烟（同一临时 exe，`%TEMP%` 隔离仓库）**：`vcs init` → `add` → `status`（默认
  `untracked=0 modified=0`）→ `status --porcelain`（`A_ a.txt` + `staged=1`）→ `commit` →
  `diff`（`files=0`）→ 改文件 → `status --porcelain`（`_M a.txt` + `unstaged=1`）→
  `diff`（`---/+++/@@` + `files=1 added=1 removed=1`）→ `add` → `diff --cached`（同上）→
  `status --porcelain`（`M_ a.txt` + `staged=1`）全部 **exit 0、输出与 §3 示例一致**；
  `help vcs` 仍为 54 行帮助头。**未覆盖**：冲突态 add 的 `save_add_index` binary 分支
  （需 Lead 的 smoke/实测确认）。
- **实现轮自测（split4-worker，隔离临时副本，2026-12-01 05:3x–05:4x）**：
  `build.ps1`/`build_gen.ps1` 均 **exit 0 / warning=0**（37 源，`-Wall -Wextra`）；
  smoke **568/568**；旧（P119 共享 exe 的副本）/新**230 命令步 + 仓库状态 hash 0 差异**
  （覆盖 §4.3 列表，含 `UU/AA` 与双冲突多路径 add、cherry-pick/rebase 冲突态 status；
  `vcs help` 步也 0 差异）；Linux `x86_64-linux-musl` 单文件编译 3 个改动 `.cpp`
  **0 warning**；`vcs_oracle=ok`；共享 `code_cli.exe` **未覆盖**（SHA256 `E873E8AB…`，
  仍为 P119 构建）。
- **未做**：未覆盖共享 `code_cli.exe`（实现轮与 Lead 的负责范围）；官方门禁见 §4.1。

### 4.5 待 Lead 回填清单

1. `build.ps1`/`build_gen.ps1` 0 error / 0 warning 官方结果（**37 源**）；
2. `smoke.ps1` 官方运行结果：**pass=568 fail=0**（本轮 0 条新断言，AGENTS §5 口径不变）；
3. 旧/新差分官方结果（命令步数 ≥100、`differences=0`、help 不排除）；
4. Lead 集成后如对实现再做修补，以最终代码为准；本文 §2.7 的行数/行号为**实现轮落盘快照**；
5. `action_diff` 20/20/20、`vcs_oracle.ps1` 不变、Linux 分支编译 0 warning；
6. `doc_links` broken=0 与 capability note 集成后复查（35/35/0/0）；
7. README/DEVELOPER-GUIDE/AGENTS §5/104 §7/108–116 §7 的 smoke 568、文档索引 01–117 统一回填；
8. commit 信息（一行英文 ≤72 字符）与 tag（`code-package-p120`，Lead 决定是否推送）。

---

## 5. 限制（如实）

1. **命令层仍远超 800 行阈值**：拆分后 `code_vcs.cpp` 仍 **1,297 行**（约 1.3k），距
   [104 §5.2](104-p107-code-folder-audit.md) 的「`run()` + `cmd_help()` + 共享上下文
   ≈150–200 行」目标还差很多；status/diff 只是 8 个 worker 之后的两块。
2. **尚未拆的 worker**：[104 §5.2](104-p107-code-folder-audit.md) 的 10 个 worker 还差
   `CcodeVcsRepo`/`CcodeVcsUtil`/`CcodeVcsWalk`/`CcodeVcsRev`，§8 #4 的 `CcodeVcsDiff` 本轮
   只作为第 11 个落地——`cmd_rev_list`/`cmd_log` 委托、仓库发现/路径工具/共享 free function
   仍在命令层与 odb 头里。
3. **index worker 仍只有读侧**：`Ccode_vcs_index` 负责二进制 DIRC 读取；index 写侧
   （`save_index` 文本 L1、冲突态 DIRC v2 写、`add` 的 stage 处理）分散在
   `Ccode_vcs_tree`/`Ccode_vcs_merge` 与新 `Ccode_vcs_status`（`save_add_index`）里，
   P120 不动（§6 #4）。
4. **status worker 带一条写路径**：`save_add_index`（原 `cmd_add` 内联段）会写
   `.code/index`，因此 status worker 不是纯只读层；它只在 `vcs add` 路径走到（含冲突解决
   时的 binary DIRC v2 写回），行为与 P114–P119 一致。若 P121 拆 index 写侧，应把
   `save_add_index` 与 stage 读写一起收进 `Ccode_vcs_index`，让 status/diff 回归纯只读（§6 #4）。
5. **两个 worker 仍打印 stdout 结果行**：status/diff 的输出行（`vcs_status_line`、
   `vcs_status=ok`、`vcs_diff=ok`、`diff` 的 `---/+++/@@/±` 行）仍由 worker 内 `printf`
   产生，与 P115–P119 的 worker 一致；「命令层独占 stdout」并非架构强制，靠输出契约冻结。
6. **status 仍全量哈希工作区**：`walk_status`/`walk_worktree` 对每个 tracked 文件重算 blob
   oid（`odb.hash_file_blob`），没有 stat cache（index v2 的 ctime/mtime/size 不参与），
   大仓库 status 是 O(工作区文件数 × 文件大小) 的线性扫描（P112 只做了读取）。
7. **diff 仍是简化实现**：无重命名/复制检测、无上下文行（只打一个 `@@` 头与全量 ±行）、
   无 `--stat`/`--name-only`/`--unified`/`--staged` 别名、无 `--no-index`、无外部 diff 驱动；
   每文件 ± 各截断 100 行、单侧 16 MiB 跳过（既有契约，P108 起）。
8. **无新增行为/断言**：本轮 smoke 不新增 `Check`，worker 内部新方法（如 `status_porcelain`
   独立入口）只有旧断言覆盖；guarded `main`（`CODE_VCS_STATUS_TEST`/`CODE_VCS_DIFF_TEST`）
   保持 AST 入口、无单测向量（§6 #8）。
9. **旧/新差分覆盖边界**：≥100 步差分证明常规命令序列逐字节一致，不覆盖并发（同 ref 两个
   进程）、崩溃窗口、超大文件/超长路径/损坏对象等极端路径（与 P111–P119 相同）。
10. **只读边界**：status/diff 查询路径不写 `.code`（唯一写入是 `add` 路径的
    `save_add_index`），因此这两个命令自身没有崩溃一致性/回滚风险；但也意味着它们无法用于
    修复仓库状态（只报告）。
11. **行数目标不是契约**：§2.7 的数字以落盘快照为准；Lead 集成时若有修补，以最终代码为准。
12. **命名偏差未统一**：实现沿用 `Ccode_vcs_status`/`Ccode_vcs_diff`（snake_case），与
    [104 §5.2](104-p107-code-folder-audit.md) 的 `CcodeVcsStatus`/`CcodeVcsDiff` 决策冲突
    （P111/P115 同样如此）；按「代码赢」如实记录（§1.4 #1）。
13. **不落 SQL / 不联动 tree-opt / 不改动作表**：P120 不新增 `code_v3_*` 表、不与
    tree/opt 工具联动；`vcs` 仍 `BIT20`、`CODE_ACTION_COUNT`=21、64 个壳类保持空壳。
14. **rev-list 仍混在命令层**：`cmd_rev_list` 未随 status/diff 拆出（Lead 口径），
    `Ccode_vcs_rev`/`Ccode_vcs_walk` 顺延 P121+（§6 #5）。
15. **packfile 未支持**：objects 仍全为 loose（raw），status/diff 每次按 oid 读对象文件；
    对象多时（fetch 全量复制、rebase 残留）status/diff 的 IO 无 pack 索引加速
    （P121 packfile 只读，§6 #1）。
16. **平台限制沿 P106–P119**：Windows 分支实测、Linux 只编译未运行；长路径（未用 `\\?\`）、
    非 ACP 字符、UNC 路径在部分操作可能失败；工作区遍历深度上限 128、单路径 4096。
17. **文档索引/归档未同步**：README/DEVELOPER-GUIDE/AGENTS §5/104 §7/108–116 §7 的 smoke
    568、capability note、文档索引 01–117 由 Lead 集成时统一回填（本文写域外）。
18. **worker 依赖以命令对象为上下文**：两个 worker 的 `cmd_*` 入口都带 `Ccode_vcs &vcs`
    （用 `find_repo()`/仓库路径），status worker 另持 odb/refs/index/tree 指针；它们不是完全
    自包含的独立组件，未来若要做库化/复用（非 CLI 场景），需要先抽
    `Ccode_vcs_repo`/`Ccode_vcs_util`（§6 #5）。
19. **status 的冲突码依赖 index 读侧**：`UU/AA/DU/UD` 来自 index stage 1/2/3 位图；
    若 index 文件损坏/不可读，status 与 merge --continue 一样报错退出（既有行为）。
20. **merge stage 状态放在 status worker 是折中**：`merge_index_stages`/`save_add_index`
    本质属于 P113/P114 的冲突态，与 status 命令语义不是一类；放在 status worker 是因为
    `status --porcelain` 的冲突码与 add 的 stage 写回都消费它（merge worker 经命令层一行
    委托调用）。若 P121 拆 merge/conflict 或 index 写侧 worker，这两个方法应随冲突态/index
    写侧迁走（§6 #3/#4）。

---

## 6. P121 建议

1. **packfile 只读（性能轮第一步）**：解析 `objects/pack/*.idx`（fan-out + oid 排序表 +
   24 位 offset）与 `*.pack`（"PACK" 头、对象数、每对象 type/size 头 + zlib/deflate 数据、
   OFS/REF delta 链），让 `Ccode_vcs_odb` 的 `has_object`/`read_object_any` 在 loose 未命中时
   回落到 pack 读取（先只读、不写 pack）；`fetch`/`clone` 从「全量 loose 复制」升级为
   「pack 传输 + 解包（stored block 起步）」的路线图。**本轮只读**：不实现 repack/delta 写入。
2. **remote refspec / tag（P118/P119 顺延）**：
   (a) `.code/config` 的 `remote.<name>.fetch` refspec（`+refs/heads/*:refs/remotes/<n>/*`），
   fetch/push/clone 按 refspec 选择分支而不是全量；
   (b) tag 传输：`push --tags`/`--follow-tags`、`refs/tags/*` 命名空间、`ls-remote` 列出
   远端 refs、`FETCH_HEAD`；
   (c) `pull`（fetch + ff/merge/rebase 组合）、`fetch --prune`（复用 P119 gc 可达性内核）、
   `remote remove` 清理 `refs/remotes/<name>/*`；
   (d) `push --force-with-lease`（需要旧值 CAS，P111 §5 #9 的 refs CAS 收紧）。
3. **gc 增强（P119 限制的补齐）**：宽限期 `gc.pruneExpire`/`--prune=<date>`（recent
   unreachable 不立即删）、把 `.code/index` 与 `MERGE_HEAD`/`CHERRY_PICK_HEAD`/`REBASE_HEAD`
   纳入根集、`count-objects -v`（loose/pack/大小统计）、`fsck`（对象完整性 + 引用缺失）、
   `.code/gc.lock` 防并发、`gc --auto` 阈值、与 packfile 只读联动的 repack 路线图。
4. **index worker 写侧（P115/P117/P118 连续顺延）**：把 `save_index`（文本 L1）、冲突态
   DIRC v2 写、`add` 的 stage 处理、stat cache、`ls-files -u/--unmerged` 收进
   `Ccode_vcs_index`，统一文本/二进制两种编码；status 随后可改用 stat cache 加速
   （§5 #6），diff 可用 stage 视图做 unmerged diff。
5. **`Ccode_vcs_rev`/`Ccode_vcs_walk`/`Ccode_vcs_repo`/`Ccode_vcs_util`**：把
   `cmd_rev_list`/`cmd_log` 委托、名称→oid 解析（`^~`/短前缀/tag 回退）、仓库发现/路径
   工具/共享 free function（hex/原子写/`vcs_error:`）从命令层与 odb 头抽出；同时把
   `build.ps1`/`build_gen.ps1` 的两份源列表抽成共享 `sources.ps1`（104 §5.2 建议）。
6. **status/diff 命令面增强**：status 的 `--ignored`/`-uno`/`--ahead/--behind`；diff 的
   `--stat`/`--name-only`/`--unified=N`/`--staged` 别名/rename 检测（需要内容相似度）/
   `--no-index`；均只**追加**输出行，保持旧行冻结（AGENTS §6/104 风险 2 的同一口径）。
7. **配置产品化**：`.code/config` 补 `gc.pruneExpire`、`core.logAllRefUpdates`、
   `merge.conflictStyle`、`user.name/user.email`、`remote.<name>.fetch`；
   修 `remote add` 与 fetch/push 相对路径解析基准不一致（P118 §5 #13 顺延）。
8. **差分/对拍/单测固化**：把 §4.3 的旧/新差分固化成
   `ai/code-package/validation/vcs_split_diff.ps1`（无旧 exe 时 skipped），纳入 `tools_check`；
   在 `CODE_VCS_STATUS_TEST`/`CODE_VCS_DIFF_TEST` guarded main 补单测（两态/三态/冲突码、
   二进制/大文件跳过、unborn/`--cached`、空工作区）。
9. **文档/归档同步**：README/DEVELOPER-GUIDE/AGENTS §5/104 §7/108–116 §7 的 smoke 568、
   capability note、文档索引 01–117 统一回填；命名偏差（§5 #12）由 Lead/用户决定是否统一。

---

## 7. 版本

| 项 | 值 |
| --- | --- |
| 轮次 | **P120**（status/diff worker 拆分：`Ccode_vcs_status` 收 status 两态/三态与工作区扫描，`Ccode_vcs_diff` 收 diff 与简化 unified 内核；命令层薄委托；**不新增命令/输出/断言**） |
| 新增 | `doc/code-database/117-p120-status-diff-workers.md`（本文，doc-worker44，task-115）；[code_vcs_status.cpp](../../src/code/code_vcs_status.cpp) 347 行、[code_vcs_status.h](../../src/code/code_vcs_status.h) 76 行、[code_vcs_diff.cpp](../../src/code/code_vcs_diff.cpp) 229 行、[code_vcs_diff.h](../../src/code/code_vcs_diff.h) 52 行（实现轮，写域外） |
| 修改 | `ai/code-package/validation/capability.json`：`vcs-object-store` note 追加 `; P120 status/diff workers`（条目 35 不变，35/35/0/0）；`src/code/code_vcs.cpp` 1,715 → 1,297、`code_vcs.h` 199 → 205（实现轮）；build/build_gen 源列表 **35 → 37** |
| 实现（写域外，P120 快照 2026-12-01 05:3x） | 新增 `Ccode_vcs_status`（`cmd_status`/`status_porcelain`/`walk_status`/`merge_index_stages`/`save_add_index`）与 `Ccode_vcs_diff`（`cmd_diff`/`emit_diff`/3 常量）；命令层 `cmd_status`/`cmd_diff`/`merge_index_stages` 一行式委托；`run()`/help/动作表零改动；22 文件 11,319 行（+292） |
| capability_check | `capability=ok total=35 supported=35 partial=0 planned=0`（doc-worker44 实测，2026-12-01） |
| doc_links_check | `doc_links=ok files=122 links=1609`（doc-worker44 实测，无 broken；Lead 集成后复查） |
| smoke | **568 不变**（本轮 0 条新断言；旧 568 条零回归，§4.2） |
| build | `<!-- LEAD: build/build_gen 0 error 0 warning，37 源 -->` |
| 旧/新差分 | `<!-- LEAD: 既有命令序列 ≥100 步 0 差异（help 不排除） -->` |
| action_diff | `<!-- LEAD: 20/20/20 不变 -->` |
| vcs_oracle | `<!-- LEAD: vcs_oracle=ok ...（无 git 则 skipped，不算失败） -->` |
| 实现轮自测 | **build/build_gen exit 0 / warning=0（37 源）；smoke 568/568；旧/新差分 230 命令步 0 差异（含 help）；Linux 3 个改动 cpp 0 warning；vcs_oracle=ok**（split4-worker 隔离副本，共享 `code_cli.exe` 未覆盖，SHA256 E873E8AB…）；官方共享位置复跑见 §4.1 `<!-- LEAD -->` |
| commit | `<!-- LEAD: 一行英文 ≤72 字符 -->` |
| tag | `code-package-p120`（Lead 决定是否推送） |
| 实测时间/环境 | 2026-12-01（Asia/Shanghai），Windows + Python 3.12；capability/doc_links 由 doc-worker44 实测；P120 实现由 split4-worker 落地、Lead 集成；行号按落盘实现快照（§2.7） |
