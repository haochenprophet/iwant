# 115 P118：`vcs remote` / `push` / `fetch` / `clone`（本地路径协议起步）

> **轮次**：P118 = P117 §6 #1 的「remote 族 fetch/push」落地
> （[114-p117-cherry-pick-rebase.md](114-p117-cherry-pick-rebase.md) §6 #1；同项更早见于
> [113-p116-merge-worker-diff3.md](113-p116-merge-worker-diff3.md) §6 #3、
> [104-p107-code-folder-audit.md](104-p107-code-folder-audit.md) §4.5 R6 与该文 §5.2 的
> `CcodeVcsRepo/Refs` 职责、git 映射见
> [103-p106-git-vcs-map.md](103-p106-git-vcs-map.md) §2.3 的 `remote`/`fetch`/`push`/`clone`
> 行与 §9.5 R6）。
> **任务**：P117 结束时 `vcs` 有 **19 个业务子命令 + help**、6 个 worker、历史编辑
> （merge/cherry-pick/rebase）已齐，但**没有远程层**：无 `.code/config`、无 remote/fetch/push/clone
> 子命令，`code_push.cpp`/`code_fetch.cpp`/`code_clone.cpp`/`code_pull.cpp` 仍是只有
> `my_init` 的空壳（64 壳类之一，[code_push.cpp:1-12](../../src/code/code_push.cpp)）。
> P118 实际落地为：
> (a) 新增 **`.code/config`**（`key=value` 行，`remote.<name>.url=<本地路径>`）与
> **lock + fsync + rename** 原子写；
> (b) 新增 **`Ccode_vcs_remote` worker**（`code_vcs_remote.{h,cpp}`，build 源列表 **33 → 34**）：
> 远端 = 本地路径下的 `.code` 仓库，访问方式是把 `Ccode_vcs_odb`/`Ccode_vcs_refs` 实例绑到远端
> `.code`，**对象按 loose 文件 raw 字节复制并复算 oid 校验**，不解析任何传输字节；
> (c) 新增子命令 `init --bare`、`remote`/`remote add`/`remote remove`、
> `fetch <remote>`、`push <remote> <branch>`、`clone <path> <dir>`：
> **non-fast-forward 拒绝 + 远端 ref 原子更新 + 首推时远端 HEAD 指向该分支 + clone 物化 HEAD tree**；
> (d) 输出契约只**追加** `vcs_remote*`/`vcs_push*`/`vcs_fetch*`/`vcs_clone*`/`vcs_init=... bare=1`
> 结果行与 `vcs help` 的 remote 段落，P106–P117 的 stdout/stderr/退出码/对象 oid/`.code` 既有
> 文件字节冻结。
> **写域**：本文只新增；`ai/code-package/validation/capability.json` 只在 `vcs-object-store` 的
> note 末尾追加 `; P118 remote/push/fetch/clone`（条目数 35 不变，仍 35/35/0/0）。
> `src/code/code_vcs*`、`ai/code-package/validation/build.ps1`/`build_gen.ps1`/
> `smoke.ps1` 由 P118 实现轮与 Lead 改，本文不越界。
> **证据（P117 基线，2026-12-01 05:0x 只读实测）**：P117 快照 `src/code/code_vcs*` 共 **14 个文件
> 9,009 行**——`code_vcs.cpp` 1,426、`code_vcs.h` 166、`code_vcs_merge.cpp` 2,578、
> `code_vcs_merge.h` 163、`code_vcs_odb.cpp` 1,307、`code_vcs_odb.h` 137、`code_vcs_refs.cpp` 560、
> `code_vcs_refs.h` 57、`code_vcs_index.cpp` 1,115、`code_vcs_index.h` 82、`code_vcs_tree.cpp` 747、
> `code_vcs_tree.h` 101、`code_vcs_commit.cpp` 497、`code_vcs_commit.h` 73；smoke `Check`
> **556** 条（[smoke.ps1](../../ai/code-package/validation/smoke.ps1) 1,549 行，最后修改 04:52，
> 尚未加 P118 断言）；[build.ps1](../../ai/code-package/validation/build.ps1)/
> [build_gen.ps1](../../ai/code-package/validation/build_gen.ps1) 源列表 P117 时为 **33**。
> **P118 实现快照（2026-12-01 05:02–05:10，工作区只读核对）**：新增
> `code_vcs_remote.cpp` **1,041** 行（05:03:30）、`code_vcs_remote.h` **96** 行（05:02:54）；
> `code_vcs.cpp` **1,426 → 1,454**（+28：4 个薄包装 + 4 条分派 + `init --bare` + help 8 行，
> 05:07:41）；`code_vcs.h` **166 → 180**（+14：include、P118 注释、`remote` 值成员、
> 4 个 `cmd_*` 声明，05:03:37）；
> 其余 12 个 vcs 文件零改动；16 个文件合计 **10,188 行**（+1,179）。
> `vcs` 分派 **23 个业务子命令 + help**（[code_vcs.cpp:163-186](../../src/code/code_vcs.cpp)）；
> `vcs help` **50 行 printf**（42 → 50，[code_vcs.cpp:199-248](../../src/code/code_vcs.cpp)）；
> build/build_gen 源列表 **34**（[build.ps1](../../ai/code-package/validation/build.ps1) 已同步）；
> smoke 由 Lead 集成 `$vcsRepo10` **6** 条断言，**556 → 562**（smoke.ps1 05:10:28，
> AGENTS §5 已冻结 `pass=562 fail=0`，[smoke.ps1:1547-1574](../../ai/code-package/validation/smoke.ps1)）。
> 本文按该实现快照写**最终契约**；官方 build/自测数字仍用 `<!-- LEAD: ... -->` 占位（§4.5 回填清单）。
> **输出契约**：P106–P117 全部 `vcs_*` stdout 行、stderr 行、退出码、对象 oid、`.code/` 既有文件
> 字节冻结；P118 只**新增** `vcs_init=ok repo=... bare=1`（仅 `--bare` 分支）、
> `vcs_remote*`/`vcs_push*`/`vcs_fetch*`/`vcs_clone*` 结果行、`vcs help` 的 8 行与 `.code/config`；
> `vcs` 仍 `BIT20`、`CODE_ACTION_COUNT`=21、64 个壳类保持空壳。

---

## 0. 结论摘要

1. **落点**：新增第 7 个 worker **`Ccode_vcs_remote`**（[code_vcs_remote.h:68-91](../../src/code/code_vcs_remote.h)），
   `Ccode_vcs` 以值成员持有并接线（[code_vcs.h:130](../../src/code/code_vcs.h)、
   [code_vcs.cpp:102-105](../../src/code/code_vcs.cpp)），4 个薄包装委托
   （[code_vcs.cpp:1303-1322](../../src/code/code_vcs.cpp)），**不实现 `deal_cmd`、不进动作表**；
   build 源列表 **33 → 34**。
2. **配置面**：`<repo>/.code/config` 是文本 `key=value` 一行一键；remote 记为
   `remote.<name>.url=<绝对本地路径>`。读写函数为 `code_vcs_config_read/get/set/remove/list_remotes`
   （[code_vcs_remote.cpp:59/103/136/179/217](../../src/code/code_vcs_remote.cpp)）；写走
   `code_vcs_write_file_locked`（独占 `.lock` + `fflush`/`fsync` + rename，
   [code_vcs_odb.cpp:428-460](../../src/code/code_vcs_odb.cpp)），失败不留半文件。
   未知行原样保留、重复键替换并去重、空行在重写时丢弃；**无注释语法、无 `format` 键**。
3. **remote 名规则**：1–64 字节 `[A-Za-z0-9._-]`，不得为 `.`/`..`/`HEAD`、不得含 `..`、不得以 `.`
   结尾（[code_vcs_remote.cpp:23-40](../../src/code/code_vcs_remote.cpp)）。
4. **remote 子命令**：`remote`（列表）、`remote add <name> <path>`、`remote remove <name>`。
   `add` 把相对路径按**当前进程 cwd** 解析并归一化为绝对路径后写入（不检查路径是否存在）；
   重名 `vcs_error: remote already exists: <name>`；输出
   `vcs_remote_add=ok name=<name> path=<abs>`。`remove` 只删 config 行（不动对象/refs），输出
   `vcs_remote_remove=ok name=<name>`。
5. **`init --bare`**：`cmd_init` 新增 `--bare` 选项，骨架与普通 init 相同（objects/refs/heads/HEAD/
   index），只是语义上声明“远端侧无工作树”；输出 `vcs_init=ok repo=<dir> bare=1`（非 bare 输出
   `vcs_init=ok repo=<dir>` 逐字节不变，[code_vcs.cpp:308-346](../../src/code/code_vcs.cpp)）。
6. **远端形态**：远端 = 本地路径下的 `.code` 仓库（`<root>/.code` 或直接 `<root>` 就是 `.code`）。
   `code_vcs_remote_locate` 返回 0 找到 / 1 路径缺失或空目录（push 可自动建 bare）/ 2 存在但不可用
   （[code_vcs_remote.cpp:262-289](../../src/code/code_vcs_remote.cpp)）。**没有网络协议**；URL 不做
   scheme 识别，`https://...` 之类会按本地路径解析后报
   `vcs_error: remote repository not found: <url>` 或 `not a .code repository: <url>`。
7. **push**：`vcs push <remote> <branch>`（**两个参数都必填**）。远端路径缺失/空目录 ⇒ 先
   `code_vcs_init_bare_repo` 建 bare 并打印 `vcs_push_init=bare path=<path>`；本地分支必须存在；
   远端分支已存在且 oid 不同时，用 `collect_ancestors(新 tip)` 判定远端 tip 是否为祖先，
   **不是则 non-fast-forward 拒绝**；通过后复制从新 tip 可达的 commit/tree/blob 对象（远端已有
   oid 跳过，每个复制对象复算 SHA-256 校验），最后原子更新远端 `refs/heads/<branch>`（reflog
   `push <branch>`）；远端 HEAD 处于 unborn（缺失/目标 ref 不存在）时把它指向该分支，输出
   `vcs_push=ok remote=<name> branch=<branch> from=<old|none> to=<new> objects=N`。
   已最新（from==to）也打印同一行（`objects` 通常 0），**没有单独的 up-to-date 行**。
8. **non-fast-forward 拒绝**：stderr 仅 `vcs_error: non-fast-forward`、exit 1；**stdout 无失败行**；
   判定发生在对象复制与 ref 写入**之前**，拒绝时远端对象/ref 都不写
   （[code_vcs_remote.cpp:865-874](../../src/code/code_vcs_remote.cpp)）。无 `--force`（P119）。
9. **fetch**：`vcs fetch <remote>`（一个参数）。复制远端**全部 loose 对象**（逐对象复算 oid 校验），
   然后对每个远端 `refs/heads/*` 原子更新本地 `refs/remotes/<name>/<branch>`（reflog
   `fetch <name>`，oid 未变则跳过）；`refs/tags/*` 只读取计数、**不落远端 tag ref**；输出一行
   `vcs_fetch=ok remote=<name> refs=N objects=M`，其中 `refs = heads 数 + tags 数`。
   **没有逐 ref 行、不写 `FETCH_HEAD`、不 prune、不碰 HEAD/index/工作区**。
10. **clone**：`vcs clone <path> <dir>`（**两个参数都必填**）。先校验源（不存在/非仓库直接失败，
    不创建目标），目标必须是**不存在**或**空目录**；用 bare 骨架建目标，把 `Ccode_vcs` 的
    `repo_root/repo_dir` 重绑到目标（`sync_repo`），复制源全部 loose 对象与 `refs/heads/*`，
    HEAD 选择：源 HEAD 指向已复制分支（或已复制 commit）则沿用，否则回退 `refs/heads/master`、
    再退第一个分支；空源保持 init 默认 HEAD；最后把 HEAD tree 物化到工作区并重写 `.code/index`，
    输出 `vcs_clone=ok from=<src> to=<dst> refs=N objects=M files=K`。
    **clone 不写 `remote.origin.url`**（克隆后 `vcs remote` 为空，需手工 `remote add`；§5 #4）。
11. **对象字节不动**：复制的是 `.code/objects/<2hex>/<62hex>` 原生 loose 文件，复制前
    `hash_blob` 复算并比对 oid（不匹配 `vcs_error: corrupt object: <oid>`），故所有 oid 逐字节不变；
    不引入 zlib/packfile/packed-refs，远端必须是 `.code` 格式（**不能**与 `.git` 仓库互通）。
12. **崩溃一致性**：写序固定「对象 → ref」；对象内容寻址、重复复制幂等，崩溃只留不可达对象
    （P119 `gc` 清理）；ref 是唯一原子点（`.lock` + rename）。但 `update_ref_atomic` 的 `old_sha`
    只写 reflog、**不是真 CAS**：push 的 non-ff 判定与 ref 更新之间存在并发窗口（§5 #10）。
13. **守卫**：`remote add/remove` 重名/未知名、`push` 分支不存在、`fetch` 远端不存在、
    `clone` 目标存在/非空、远端不是 `.code` 仓库 ⇒ 均 `vcs_error:` + exit 1；不写半截 ref。
    merge/cherry-pick/rebase 进行中**不额外拦截** push/fetch（本轮不改这些命令的守卫）。
14. **help**：`vcs help` **42 → 50 行**（`init --bare` 1 行 + remote 3 行 + fetch 1 行 +
    push 2 行 + clone 1 行），旧行逐字节不变（[code_vcs.cpp:202/241-247](../../src/code/code_vcs.cpp)）。
15. **门禁**：smoke **556 + 6 = 562**（`$vcsRepo10` 6 条已由 Lead 集成，
    [smoke.ps1:1547-1574](../../ai/code-package/validation/smoke.ps1)；AGENTS §5 已冻结
    `pass=562 fail=0`）；build/build_gen **34 源 0 error / 0 warning**；`action_diff` 20/20/20 不变；
    `vcs_oracle.ps1` 不变；旧 556 条断言零回归；capability **35/35/0/0**（本文实测）。
16. **不做**（P119+，见 §5/§6）：网络协议/认证、pull、`--force`、prune/删远 ref、远端 tag ref、
    packfile/packed-refs、`FETCH_HEAD`、`ls-remote`、push/fetch 缺省分支、clone 缺省目标目录、
    clone 记录 origin、status/diff worker 拆分、gc/reflog 增强。
17. **快照口径**：§2/§3 的行号与输出以 2026-12-01 **05:02–05:10** 实现快照为准
    （源码 05:02–05:07、smoke 05:10:28）；官方 build/自测结果用 `<!-- LEAD: ... -->` 回填（§4.5）。

---

## 1. 背景

### 1.1 P117 之后：git 命令面只剩远程层

P106–P117 依次在 `src/code/code_vcs*` 落对象库/命令（P106/P107）、三区 status/diff/rev-list
（P108）、branch/tag/checkout（P109）、merge（P110）、Odb/Refs 拆分（P111）、index v2 读取
（P112）、冲突标记与 stage（P113）、`merge --continue`（P114）、Tree/Commit worker 与 merge
守卫（P115）、Merge worker 与 diff3 段（P116）、cherry-pick/rebase（P117）。P117 结束时：

| 面 | P117 现状 | 证据 |
| --- | --- | --- |
| 子命令 | `init/hash-object/cat-file/rev-parse/status/write-tree/add/commit/log/diff/rev-list/branch/tag/checkout/merge/cherry-pick/rebase/read-tree/ls-files`（19 个业务 + help；P118 后 23 个） | 现行号 [code_vcs.cpp:163-186](../../src/code/code_vcs.cpp) |
| worker | `Ccode_vcs_odb`/`Ccode_vcs_refs`/`Ccode_vcs_index`/`Ccode_vcs_tree`/`Ccode_vcs_commit`/`Ccode_vcs_merge` 六个值成员（P118 加第 7 个 `Ccode_vcs_remote`） | 现行号 [code_vcs.h:124-130](../../src/code/code_vcs.h) |
| 历史编辑 | merge / cherry-pick / rebase 三种状态机齐全 | [code_vcs_merge.h:86-109](../../src/code/code_vcs_merge.h) |
| 配置 | **无** `.code/config`、无 config 读写代码 | 本文实测（P117 快照 grep=0） |
| 远程 | **无** remote/fetch/push/clone/pull；`code_push/fetch/clone/pull` 四壳类仅 `my_init` | [code_push.cpp:1-12](../../src/code/code_push.cpp) |
| 对象/ref | loose 对象（raw，SHA-256）、loose refs（lock+rename）、reflog；**无** packed-refs/packfile | [code_vcs_odb.h:91-96](../../src/code/code_vcs_odb.h)、[code_vcs_refs.h:17-22](../../src/code/code_vcs_refs.h) |

- git 映射早已把远程族列为 **R6/P3**：`remote`/`fetch`/`pull`/`push`/`clone` 五条 + `config`，
  传输先用**本地路径协议**，packfile/压缩后置
  （[103-p106-git-vcs-map.md](103-p106-git-vcs-map.md) §2.3 行 140–144、§9.5 R6）。
- R6 的验收口径是**状态断言**而非 git oracle（`.code` 非 git 仓库）：
  A→B push 后 refs/objects 可见、clone 后 log 一致、非 ff 拒绝、`ls-remote` 列表
  （[103](103-p106-git-vcs-map.md) §9.5 行 950）。
- P117 §6 #1 把「remote 族 fetch/push」列为下一轮第一建议
  （[114](114-p117-cherry-pick-rebase.md) §6 #1）。P118 按该建议落地，但把范围收敛为
  **remote + fetch + push + clone + init --bare**，`ls-remote`/`pull` 顺延（§5/§6）。

### 1.2 P118 实际落地（实现快照 05:02–05:10）

本轮新增一个 worker 而不是把 remote 塞进命令层（与 P111/P115/P116 的拆分节奏一致），
命令层只加薄包装：

| 面 | P118 现状 | 证据 |
| --- | --- | --- |
| 文件 | 新增 `code_vcs_remote.{h,cpp}`；`code_vcs.cpp` 1,426 → **1,454**、`code_vcs.h` 166 → **180**；其余 12 文件零改动；16 文件合计 **10,188 行** | 本文实测（05:07:41 快照） |
| 分派 | 23 个业务子命令 + help（新增 `remote/fetch/push/clone` 4 条） | [code_vcs.cpp:182-185](../../src/code/code_vcs.cpp) |
| worker | 新增 `Ccode_vcs_remote` 值成员 `remote`，4 个薄包装委托 | [code_vcs.h:130](../../src/code/code_vcs.h)、[code_vcs.cpp:1303-1322](../../src/code/code_vcs.cpp) |
| init | 新增 `init --bare [dir]`，骨架与普通 init 相同；`vcs_init=ok repo=... bare=1` | [code_vcs.cpp:307-345](../../src/code/code_vcs.cpp) |
| 配置 | `.code/config`、`remote.<name>.url`、原子写、未知行保留、`remote remove` | [code_vcs_remote.cpp:59-256](../../src/code/code_vcs_remote.cpp) |
| 远程 | 本地路径 bare `.code` 远端；loose 对象复制 + oid 复算；non-ff 拒绝；远端 ref 原子更新；首推写远端 HEAD | [code_vcs_remote.cpp:262-1024](../../src/code/code_vcs_remote.cpp) |
| help | 50 行 printf（+8） | [code_vcs.cpp:197-250](../../src/code/code_vcs.cpp) |
| build | build/build_gen 源列表 **34** | [build.ps1](../../ai/code-package/validation/build.ps1) |
| smoke | `$vcsRepo10` 6 条断言由 Lead 集成，**556 → 562**，AGENTS §5 冻结 | [smoke.ps1:1547-1574](../../ai/code-package/validation/smoke.ps1) |
| 动作表 | `vcs` 仍 `BIT20`、`CODE_ACTION_COUNT`=21；64 壳类保持空壳 | [code_action.i](../../src/code/code_action.i) 零改动 |

### 1.3 为什么远程层是当前最自然的下一步

1. **用户可见缺口最大**：本地命令面已经能完成 init→add→commit→branch→merge→rebase 的闭环，
   但仓库之间无法交换历史；P117 后 `vcs` 没有任何跨仓库命令。
2. **依赖已全部就绪**：对象读写（`Ccode_vcs_odb`）、refs/HEAD/reflog 原子写（`Ccode_vcs_refs`）、
   祖先集/merge base（`Ccode_vcs_commit::collect_ancestors`/`find_merge_base`）、checkout 物化
   （`Ccode_vcs_tree::materialize_files`/`write_head_atomic`）都在 P107–P117 备齐；远程层只是
   **换一个 repo_dir 复用它们**，再加一份配置和一个传输编排。
3. **本地路径协议先行的收益/成本比最好**：不需要 socket/HTTP/认证/协议字节，先用文件系统路径
   把 push/fetch/clone 的**语义、写序、错误面**固定下来；将来换网络协议时只替换“字节搬运层”，
   对象模型与 ref 语义不变（103 §9.5 R6 的路线）。
4. **风险可控**：不新增对象字节格式、不改旧命令；差异集中在新增 worker、`.code/config` 一个
   新文件与 help/`init --bare` 追加，旧 556 条 smoke 可逐字节比对（§4.3）。

### 1.4 排程与合同偏差（如实报告）

1. **实现轮与文档并发**：P118 实现代码在 2026-12-01 05:02–05:07 落盘（P117 之后约 10 分钟），
   smoke 6 条在 05:10:28 集成；本文在其后（05:1x）按实现快照校准；本版不再使用“建议契约”，
   §2/§3 的语法、输出行、错误文案均以 `code_vcs_remote.{h,cpp}` 与 `code_vcs.cpp` 为准。
   官方 build/smoke/自测数字仍以 Lead 为准。
2. **`ls-remote` 未落地**：原建议把它列为可选；实现轮没有做，103 R6 的 `ls-remote` 断言顺延
   P119（§4.6 #1、§6 #3）。
3. **`push`/`clone` 参数都必填**：`push <remote> <branch>`（不默认当前分支）、
   `clone <path> <dir>`（不默认目标目录），比 git 的最小实现更严格；已在 §2.8/§3 按实现写。
4. **`clone` 不写 `remote.origin.url`**：实现只复制对象/refs/HEAD/工作区，不写 config；
   克隆后 `vcs remote` 为空，需手动 `remote add origin <src>`。这是本轮最明显的语义缺口（§5 #4）。
5. **`fetch` 无逐 ref 输出、无 up-to-date 行**：输出只有一行汇总，且 `refs=` 计入 tags
   （tags 只读计数、不建远端 tag ref）；`push` 已最新时也打印同一 `vcs_push=ok` 行（from==to）。
6. **`push` 会移动远端 HEAD**（与初版设计相反）：当远端 HEAD 缺失/指向不存在 ref 时，首推后
   远端 HEAD 被写成 `ref: refs/heads/<branch>`（[code_vcs_remote.cpp:884-888](../../src/code/code_vcs_remote.cpp)）。
7. **网络 URL 无显式拒绝**：`remote add` 只做路径字符串校验，不识别 `file://`/`http(s)://`；
   push/fetch/clone 把它们当本地相对路径解析，最终报 `remote repository not found`/
   `not a .code repository`。文案不是专门的 “unsupported URL”（§5 #1）。
8. **相对路径解析不一致**：`remote add` 按进程 cwd 解析并写成绝对路径；而已有 config 里的
   相对 URL（手写）在 fetch/push 时按 **repo_root** 解析（[code_vcs_remote.cpp:724/815](../../src/code/code_vcs_remote.cpp)）；
   clone 源路径按 cwd 解析。这是历史入口差异，文档按实现如实记录（§5 #13）。
9. **对象选择策略不同**：push 用可达闭包（commit 全父链 + tree 递归），fetch/clone 扫描并复制
   **远端全部 loose 对象**（含不可达对象）；两者都逐对象复算 oid。
10. **`init --bare` 是新能力**：原建议说不新增，实现轮仍加了（对远端体验必要），且
    `vcs_init=ok repo=... bare=1` 是 additive 输出；普通 init 输出不变。
11. **smoke 已同步**：Lead 已把 `$vcsRepo10` **6** 条断言集成进
    [smoke.ps1](../../ai/code-package/validation/smoke.ps1)（05:10:28，1,579 行），
    `Check` 计数 **556 → 562**，AGENTS §5 冻结 `pass=562 fail=0`；官方运行结果仍以 Lead 复跑为准。
12. **文档索引**：README/DEVELOPER-GUIDE/AGENTS §5/`39-p37-delivery-archive.md` 的 smoke/
    capability/文档索引数字由 Lead 集成时统一回填（本文写域外）。

### 1.5 本轮范围与非目标

| 做（P118，已实现） | 不做（P119+，见 §5/§6） |
| --- | --- |
| `.code/config`（`key=value`、`remote.<name>.url`、原子写、`remote remove`） | `.git/config` 兼容、`config` 子命令、include/多值/条件、`format/storage` 键 |
| `remote` / `remote add` / `remote remove` / `init --bare` | `ls-remote`、`remote rename`、`push --all`、tag 传输 |
| 本地路径 bare `.code` 远端；`Ccode_vcs_remote` worker（build 34） | 网络协议/认证/代理、`file://` 语法糖、跨 `.git` 仓库 |
| `push <remote> <branch>`：可达闭包复制、non-ff 拒绝、远端 ref 原子更新、首推写远端 HEAD | `--force`/`--force-with-lease`、缺省分支、push 多 ref |
| `fetch <remote>`：全量 loose 复制、`refs/remotes/<name>/<branch>` 更新、tags 计数 | `pull`、prune、`FETCH_HEAD`、refspec 配置 |
| `clone <path> <dir>`：骨架 + 对象/refs 复制 + HEAD 选择 + HEAD tree 物化 | clone 缺省目标目录、写 origin config、浅克隆 |
| 输出契约/help 8 行；build 34；旧输出零改动 | packfile/zlib/packed-refs、并发传输、prune/gc、status/diff worker 拆分 |
| 本文只新增 doc；capability note 追加一处；条目数 35 不变 | 改 README/AGENTS/104–114 等写域外文档（Lead 集成时统一回填） |

---

## 2. 设计

### 2.1 文件布局与类图（P118 实现快照）

```text
src/code/
  code_vcs.h/.cpp              命令层：run/help/find_repo/cmd_*；P118 新增
                               4 个薄包装（cmd_remote/cmd_fetch/cmd_push/cmd_clone）
                               + run() 4 条分派 + help 8 行 + init --bare
  code_vcs_remote.h/.cpp       新增（1,041 + 96 行）：Ccode_vcs_remote
                               = .code/config 读写
                               + 远端 .code 定位/建 bare 骨架
                               + loose 对象扫描/复制/oid 校验
                               + 可达闭包收集、non-ff 判定、remote/fetch/push/clone 子命令体
  code_vcs_odb.h/.cpp         对象库（P111，不变）：store_object/hash_blob/read_object
  code_vcs_refs.h/.cpp        refs/HEAD/reflog（P111，不变）：update_ref_atomic/create_ref_locked
  code_vcs_commit.h/.cpp      commit 层（P115，不变）：collect_ancestors/read_ident
  code_vcs_tree.h/.cpp        tree 层（P115，不变）：materialize_files/head_tree_files
  code_vcs_merge.h/.cpp       merge 引擎（P116/P117，不变）
  code_vcs_index.h/.cpp       index 读取（P112，不变）
```

**类图（文字版）**：

```text
Object（src/object/object.h，唯一根）
 ├─ Ccode_vcs                 命令层（唯一 stdout 结果行生产者 + 动作入口 run()）
 │    ├─ 值成员 Ccode_vcs_odb     odb;      本地对象库
 │    ├─ 值成员 Ccode_vcs_refs    refs;     本地 refs/HEAD/reflog
 │    ├─ 值成员 Ccode_vcs_index   index;    二进制 DIRC 读取
 │    ├─ 值成员 Ccode_vcs_tree    tree;     物化/checkout
 │    ├─ 值成员 Ccode_vcs_commit  commit;   祖先集/merge base
 │    ├─ 值成员 Ccode_vcs_merge   merge;    merge/cherry-pick/rebase
 │    └─ 值成员 Ccode_vcs_remote  remote;   P118 新增（持 4 个本地 worker 指针）
 └─ Ccode_vcs_remote          远程/配置 worker（不实现 deal_cmd、不进动作表）
      ├─ std::string cwd/repo_root/repo_dir   由 Ccode_vcs 发布
      ├─ 指针 odb/refs/tree/commit            指向 Ccode_vcs 的本地 worker
      └─ 远端访问：局部 Ccode_vcs_odb remote_odb / Ccode_vcs_refs remote_refs
         （remote_odb.repo_dir = <remote>/.code，remote_refs.odb = &remote_odb）
```

- **组合而非继承**：`Ccode_vcs_remote` 直接派生 `Object`；远端仓库通过**局部第二组实例**
  访问（`cmd_fetch`/`cmd_push`/`cmd_clone` 内的 `Ccode_vcs_odb remote_odb` +
  `Ccode_vcs_refs remote_refs`，[code_vcs_remote.cpp:701-702/785-786/913-914](../../src/code/code_vcs_remote.cpp)），
  不引入全局状态、不 chdir。
- **不实现 `deal_cmd`、不进动作表**：四类命令仍是 `vcs` 子命令，由 `Ccode_vcs::run()` 分派；
  `vcs` 仍 `BIT20`、`CODE_ACTION_COUNT`=21（[code_action.i](../../src/code/code_action.i) 零改动）。
- **接线**：`my_init` 里 `remote.odb/refs/tree/commit = &...`，`sync_repo()` 里发布
  `cwd/repo_root/repo_dir`（[code_vcs.cpp:102-105/137-139](../../src/code/code_vcs.cpp)）。
- **clone 的反向绑定**：`cmd_clone` 在目标骨架建好后把 `vcs.repo_root/repo_dir` 指向目标并
  `sync_repo()`，让自己的 refs/tree/odb 立即操作新仓库（[code_vcs_remote.cpp:969-972](../../src/code/code_vcs_remote.cpp)）；
  CLI 每条命令一个进程，命令返回后进程退出，无跨命令残留问题。

### 2.2 远程配置 `.code/config`

**(1) 文件格式**：纯文本，一行一个 `key=value`，LF 结尾；读取时去掉行尾 `\r`、丢弃空行；
**没有注释语法**（`#` 开头行只是“未知行”，会被保留但不解释）。remote 键唯一形式：

```text
# <repo>/.code/config（示例；文件名就是 config，无扩展名）
remote.origin.url=E:\repos\server
remote.backup.url=\\host\share\mirror
```

- **键文法**：`remote.<name>.url`；`<name>` 满足 §0 #3 的 remote 名规则。
  其它行（含未知键、无 `=` 行）在重写时**原样保留**；`list_remotes` 遇到非法 remote 项打
  `vcs_warn: invalid remote entry, skipped: <key>`、空值打 `vcs_warn: empty remote path, skipped: <name>`。
- **值**：`=` 之后整行，非空、≤ `CODE_VCS_MAX_PATH`(4096)、不含控制字节（CR/LF 会破坏
  key=value 行，[code_vcs_remote.cpp:44-55](../../src/code/code_vcs_remote.cpp)）；不做引号/转义/
  环境变量展开。`remote add` 写入的是**归一化绝对路径**。
- **重复键**：`code_vcs_config_get` 取**第一处**；`code_vcs_config_set` 替换第一处并**丢弃后续重复项**；
  `remove` 删除全部同名键。

**(2) 读取 API**（[code_vcs_remote.cpp:59-256](../../src/code/code_vcs_remote.cpp)）：

| 函数 | 行为 |
| --- | --- |
| `code_vcs_config_read(path, lines)` | 文件缺失 ⇒ 空配置（0）；存在但打不开/读错误 ⇒ -1；超过 `CODE_VCS_MAX_FILE`（64 MiB）⇒ `vcs_error: configuration file too large`、-1 |
| `code_vcs_config_get(lines, key, value)` | 精确 `key=` 前缀匹配（键不 trim），命中返回 0 并给 value，否则 1 |
| `code_vcs_config_set(path, key, value)` | 校验 value 后读旧行、替换/追加、`code_vcs_write_file_locked` 原子写；读/写失败分别报 `can not read/write configuration file: <path>` |
| `code_vcs_config_remove(path, key)` | 删除全部同名键并原子重写；键不存在 ⇒ `vcs_error: configuration key not found: <key>`、1 |
| `code_vcs_config_list_remotes(path, remotes)` | 解析 `remote.<name>.url` 到 `map<name, value>`（排序），忽略其它行，非法项 warn 后跳过 |

- **原子写**：`code_vcs_write_file_locked`（[code_vcs_odb.cpp:428-460](../../src/code/code_vcs_odb.cpp)）
  独占创建 `<config>.lock`（`fopen "wbx"`）→ 写 → `fflush` → `fsync`/`_commit` → close → rename；
  任一步失败删 lock 并返回 1，**旧 config 保持原样**。并发 add 时后到者报
  `vcs_error: path locked: <config>.lock`、exit 1。
- `.code/config` 在 `.code` 内，天然不被工作区遍历/status/diff 看到（P106 起 `.code` 被排除，
  [code_vcs.cpp:844](../../src/code/code_vcs.cpp)）；它不参与对象闭包、不写 reflog、不物化。

**(3) `remote` 子命令**（[code_vcs_remote.cpp:590-684](../../src/code/code_vcs_remote.cpp)）：

| 命令 | 行为 | 成功输出 | 错误 |
| --- | --- | --- | --- |
| `vcs remote` | 列表（按名字排序） | 每行 `vcs_remote_line <name> <path>`，末行 `vcs_remote=ok remotes=N` | 非仓库 `not a repository...`；config 读失败 |
| `vcs remote add <name> <path>` | 相对路径按 cwd 解析成绝对路径；不检查路径是否存在；重名拒绝 | `vcs_remote_add=ok name=<name> path=<abs>` | `usage: remote add <name> <path>` / `invalid remote name: <name>` / `invalid remote path: <path>` / `remote already exists: <name>` |
| `vcs remote remove <name>` | 只删 config 行（不动对象/refs/跟踪 ref） | `vcs_remote_remove=ok name=<name>` | `usage: remote remove <name>` / `unknown remote: <name>`（名字非法也报这个） |
| 其它 | — | — | `usage: remote \| remote add <name> <path> \| remote remove <name>` |

### 2.3 本地路径远端与 bare `.code` 仓库

**(1) 远端定位**（`code_vcs_remote_locate`，[code_vcs_remote.cpp:262-289](../../src/code/code_vcs_remote.cpp)）：

```text
输入 path 先 code_vcs_normalize
  是普通文件                        ⇒ 2（不可用）
  <path>/.code 目录存在             ⇒ 0（检查其中 objects/ 存在，否则 2）；code_dir=<path>/.code
  <path> 自身含 objects/ 与 HEAD    ⇒ 0；code_dir=<path>（直接传 .code 目录）
  <path> 不存在 或 空目录           ⇒ 1（push 可自动 init --bare）
  其它（非空但不是仓库）             ⇒ 2（不可用）
```

- **`init --bare`**（`code_vcs_init_bare_repo`，[code_vcs_remote.cpp:291-330](../../src/code/code_vcs_remote.cpp)）：
  建 `.code/{objects,refs/heads}`、`HEAD`（默认 `ref: refs/heads/master\n`）、空 `index`；
  与普通 `init` 的骨架完全相同，`--bare` 只标记“远端侧无工作树”。`vcs init --bare [dir]`
  输出 `vcs_init=ok repo=<dir> bare=1`（[code_vcs.cpp:343-344](../../src/code/code_vcs.cpp)）。
  同一 helper 也被 push 的“远端缺失自动建 bare”复用。
- **URL 形态**：只接受本地路径。`remote add` 存归一化绝对路径；fetch/push 读到**非绝对**的
  存量 URL 时按 `repo_root` 拼（[code_vcs_remote.cpp:724/815](../../src/code/code_vcs_remote.cpp)）。
  网络 scheme 不做专门识别，按路径解析后报“远端不存在/不是仓库”（§5 #1）。
- 远端必需 `objects/`（直接传 `.code` 目录时还要 `HEAD`）；`refs/` 缺失按空处理。
  缺 `objects/` 或路径不可用 ⇒ `not a .code repository: <url>`
  （fetch/clone）或 `not a .code repository: <url>`（push，路径存在但非仓库时）。
  远端索引/工作区不是必需项。

**(2) bare `.code` 仓库与 ref 命名空间**：

- 定义：目录中只有 `.code/`（`vcs init --bare <dir>` 或 `vcs init <dir>` 后不 add 文件）；
  远端工作区可有可无。
- 本轮只交换 `refs/heads/*`；`refs/tags/*` 在 fetch 时被读取并计入 `refs=`，但**不写远端 tag ref**；
  远端的 `refs/remotes/*` 不读不写。
- push/fetch/clone 只读写远端 `.code`：对象进 `objects/`、ref 进 `refs/`、reflog 进 `logs/`；
  **不写**远端 index，**不物化**远端工作区（若远端是工作树仓库，其工作区会变旧，§5 #8）。

**(3) 对象复制（raw loose 文件 + oid 复算）**：

- 枚举对象：`code_vcs_remote_scan_objects` 遍历 `<code>/objects/<2hex>/<62hex>`，只收
  2 位 fan-out 目录下的 62 位十六进制文件名（[code_vcs_remote.cpp:338-384](../../src/code/code_vcs_remote.cpp)）；
  packfile/临时文件不会被枚举（本轮也不产生）。
- 复制：`code_vcs_remote_copy_into(from_odb, to_odb, oids, copied)`
  （[code_vcs_remote.cpp:388-422](../../src/code/code_vcs_remote.cpp)）：
  目标已有该 oid ⇒ 跳过；否则 `read_object` → `hash_blob` 复算 SHA-256 → 与 oid 不符报
  `vcs_error: corrupt object: <oid>` → `store_object`（内容寻址，temp+rename）；
  `copied` 只统计**实际新写**对象。列表长度 > `CODE_VCS_REMOTE_MAX_OBJECTS`(100000) 报
  `too many objects to transfer`。
- 对象体积沿用 `CODE_VCS_MAX_FILE` = 64 MiB（`read_object` 的既有上限）。
- **push 的对象选择是可达闭包**：`code_vcs_remote_collect_commit`
  （[code_vcs_remote.cpp:428-501](../../src/code/code_vcs_remote.cpp)）从被推 commit 出发，
  沿**全部 parent** 展开 commit、解析每个 commit 的 tree、递归 tree 子项收集 subtree/blob；
  迭代实现、上限 100000（`too many objects to push`）、树/对象损坏即报错。
- **fetch/clone 的对象选择是远端全量 loose**（`scan_objects` 后直接整表复制），不做到达性过滤
  ——把不可达对象也带过来是允许的简化（可被 P119 `gc` 清理，§5 #7）。

### 2.4 push 设计

**决策流程（`vcs push <remote> <branch>`，[code_vcs_remote.cpp:770-893](../../src/code/code_vcs_remote.cpp)）**：

```text
参数：必须恰好 2 个；remote 名合法、branch 名合法（refs/heads/ 短名校验）
find_repo（本地）
find_remote(name, url) → 读 .code/config
locate(url)：
  ==1（路径缺失/空目录）⇒ code_vcs_init_bare_repo(url) 打印 vcs_push_init=bare path=<url>
                            remote_code=<url>/.code
  !=0 且非 1          ⇒ vcs_error: not a .code repository: <url>，exit 1
本地 refs/heads/<branch> 必须存在（否则 unknown branch: <branch>）
new_oid = resolve(ref)
remote ref 文件存在 ⇒ 读 old_oid（非法值报 invalid remote branch value）
若 old_oid 非空且 != new_oid：
    ancestors = collect_ancestors(new_oid)（全部 parent）
    若 old_oid ∉ ancestors ⇒ vcs_error: non-fast-forward，exit 1（对象/ref 都不写）
对象：collect_commit(local, new_oid) → oids（可达闭包）
      copy_into(local_odb, remote_odb, oids)（跳过已有、复算 oid）
若 old_oid != new_oid：
    remote_refs.update_ref_atomic(refs/heads/<branch>, new_oid, old_oid,
                                  ident, "push <branch>")   # lock+rename+reflog
远端 HEAD unborn（缺失/指向不存在 ref）⇒ write_head_atomic("ref: " + ref + "\n")
输出 vcs_push=ok remote=<name> branch=<branch> from=<old|none> to=<new> objects=<copied>
```

**语义要点**：

1. **参数严格**：`push` 必须显式给远端与分支（如 `push origin master`），不支持“默认当前分支”
   （§1.4 #3、§5 #5）。`remote` 名非法报 `unknown remote`，分支名非法报 `invalid branch name`。
2. **自动建 bare**：远端路径**不存在或为空目录**时，push 先建 `<url>/.code` 骨架并打印
   `vcs_push_init=bare path=<url>`，再按正常流程推送；路径存在但不是仓库 ⇒ 直接失败，不自动覆盖
   （这是便利与安全的分界：空目录可建，非空目录不碰）。
3. **non-ff 判定在复制之前**：远端已有分支且 oid 不同时，用 `collect_ancestors(new_oid)` 判
   `old_oid ∈ ancestors`；不满足即 `vcs_error: non-fast-forward`、exit 1，**不复制对象、不写 ref**
   （[code_vcs_remote.cpp:865-874](../../src/code/code_vcs_remote.cpp)）。
4. **对象先于 ref**：可达闭包复制成功后才 `update_ref_atomic`（已有 ref）：
   独占 `.lock` → 写 reflog `push <branch>` → rename；新 ref 也走同一函数（`old_oid` 为空）。
   崩溃窗口最坏留不可达对象，不会让远端 ref 指向缺失对象。
5. **首推移动远端 HEAD**：`code_vcs_remote_head_unborn` 判定远端 HEAD
   （缺失/无法解析/目标 ref 不存在）为 unborn 时，把远端 HEAD 写成
   `ref: refs/heads/<branch>`（[code_vcs_remote.cpp:884-888](../../src/code/code_vcs_remote.cpp)）；
   远端 HEAD 已有效时**不改变**它。
6. **已最新**：`old_oid == new_oid` 时仍会跑对象收集/复制（通常 0 个新对象）、跳过 ref 更新，
   最后打印 `from==to` 的 `vcs_push=ok`；没有单独的 `status=up-to-date` 行（§1.4 #5）。
7. **ident/reflog**：reflog 的 ident 用 `commit->read_ident("", "")`（`VCS_AUTHOR_*` > 缺省，
   无命令级 `--author` 参数），message 为 `push <branch>`。
8. **输出契约**：

| 场景 | stdout | stderr | exit |
| --- | --- | --- | --- |
| 远端缺失，自动建 bare | `vcs_push_init=bare path=<url>` + `vcs_push=ok remote=<name> branch=<branch> from=none to=<new> objects=N` | — | 0 |
| fast-forward（已有远 ref） | `vcs_push=ok remote=<name> branch=<branch> from=<old> to=<new> objects=N` | — | 0 |
| 已最新 | `vcs_push=ok remote=<name> branch=<branch> from=<oid> to=<oid> objects=<通常 0>` | — | 0 |
| non-fast-forward | — | `vcs_error: non-fast-forward` | 1 |
| 远端存在但不是仓库 | — | `vcs_error: not a .code repository: <url>` | 1 |
| remote 未配置/名字非法 | — | `vcs_error: unknown remote: <name>` | 1 |
| 本地分支不存在 | — | `vcs_error: unknown branch: <branch>` | 1 |
| 参数缺失/非法/选项式参数 | — | `vcs_error: usage: push <remote> <branch>` | 1 |
| 远端 ref 损坏 | — | `vcs_error: can not read remote branch: <branch>` / `invalid remote branch value: <branch>` | 1 |

### 2.5 fetch 设计

**决策流程（`vcs fetch <remote>`，[code_vcs_remote.cpp:689-764](../../src/code/code_vcs_remote.cpp)）**：

```text
参数：恰好 1 个；remote 名合法
find_repo（本地）→ find_remote → locate(url)
  ==1 ⇒ vcs_error: remote repository not found: <url>
  !=0 ⇒ vcs_error: not a .code repository: <url>
remote_odb.repo_dir = remote_code；remote_refs.repo_dir = remote_code、odb=&remote_odb
读远端 refs/heads/* 与 refs/tags/*（tags 只计数）
scan_objects(remote) → oids；copy_into(remote_odb, local_odb, oids)  # 全量、复算 oid
对每个 heads/<branch>：
    tracking = refs/remotes/<name>/<branch>
    old = resolve(tracking)（不存在则空）
    old == 远端 oid ⇒ 跳过（不写 reflog）
    否则 update_ref_atomic(tracking, oid, old, ident, "fetch <name>")
输出 vcs_fetch=ok remote=<name> refs=<heads+tags> objects=<copied>
```

**语义要点**：

1. **只写对象 + 远端跟踪 ref**：不读/写 HEAD、index、工作区；fetch 后 `vcs status --porcelain`
   应保持原状（§4.3 断言）。
2. **全量 loose 复制**：`scan_objects` 枚举远端所有对象、逐对象复算 oid 后复制（不是可达闭包），
   不可达对象也会被带过来（§5 #7）。
3. **跟踪 ref**：`refs/remotes/<name>/<branch>`，通过 `update_ref_atomic` 写入（reflog
   `fetch <name>`）；oid 未变时跳过（不追加无意义 reflog）。
4. **tags 只计数**：`refs/tags/*` 被 `list_refs` 读取，但本轮不建 `refs/tags/*` 远端命名空间，
   `refs=` 汇总 = heads 数 + tags 数；**没有逐 ref 输出行**。
5. **不 prune、不写 `FETCH_HEAD`**：远端删掉的分支本地跟踪 ref 保留；`FETCH_HEAD` 顺延 P119。
6. **输出契约**：

| 场景 | stdout | stderr | exit |
| --- | --- | --- | --- |
| 有更新 | `vcs_fetch=ok remote=<name> refs=<heads+tags> objects=<copied>` | — | 0 |
| 无更新（已最新） | 同上，`objects=0`（仍打印汇总行） | — | 0 |
| 空远端 | `vcs_fetch=ok remote=<name> refs=0 objects=0` | — | 0 |
| remote 未配置/名字非法 | — | `vcs_error: unknown remote: <name>` | 1 |
| 远端路径缺失 | — | `vcs_error: remote repository not found: <url>` | 1 |
| 远端存在但不是仓库 | — | `vcs_error: not a .code repository: <url>` | 1 |
| 参数缺失/多余/选项式参数 | — | `vcs_error: usage: fetch <remote>` | 1 |

### 2.6 clone 设计

**决策流程（`vcs clone <path> <dir>`，[code_vcs_remote.cpp:898-1024](../../src/code/code_vcs_remote.cpp)）**：

```text
参数：恰好 2 个；源/目标都不能以 '-' 开头（unknown option 报错）
source 相对 cwd 归一化为绝对；locate(source)
  ==1 ⇒ vcs_error: source repository not found: <source>
  !=0 ⇒ vcs_error: not a .code repository: <source>
target 相对 cwd 归一化为绝对：
  是普通文件          ⇒ vcs_error: destination exists: <target>
  是目录且非空        ⇒ vcs_error: destination directory not empty: <target>
  目录不存在/空目录    ⇒ 允许（空目录会在其中建 .code）
init_bare_repo(target)                # .code 骨架
vcs.repo_root=target; vcs.repo_dir=<target>/.code; vcs.sync_repo()
读源 refs/heads/*；scan_objects(source) → copy_into(src_odb, local_odb, oids)  # 全量
对每个源分支：create_ref_locked("refs/heads/<branch>", oid)
HEAD 选择：
  源 HEAD = "ref: <ref>" 且 <ref> 已复制     ⇒ 沿用
  源 HEAD = 裸 oid 且该 commit 对象已复制     ⇒ detached（写 oid + "\n"）
  否则有分支                               ⇒ refs/heads/master（缺失则第一个分支）
  空源                                     ⇒ 不写 HEAD（保留 init 默认 master）
refs->head_tree_files(files) → code_vcs_filter_tree_files → tree->materialize_files(空, files)
  # 写目标工作区 + 重写 .code/index
输出 vcs_clone=ok from=<source> to=<target> refs=<heads 数> objects=<copied> files=<文件数>
```

**语义要点**：

1. **先校验源、后创建目标**：源不存在/不是仓库时直接失败，连目标目录都不建；目标必须是
   **不存在**或**空目录**（空目录允许，类似 git 的“clone 进空目录”）。
2. **只打印一行结果**：不打印 `vcs_init`/`vcs_checkout` 中间行——clone 复用
   `code_vcs_init_bare_repo`、`materialize_files`、`write_head_atomic` 等内部 helper，
   而不是会 printf 的 `cmd_init`/`cmd_checkout`。
3. **HEAD 选择规则**：源 HEAD 指向的分支在复制集合里就沿用；源是 detached 且 commit 对象已在
   新库中则保持 detached；否则回退 master / 第一个分支；空源保留 init 默认 HEAD（unborn）。
4. **物化只做 HEAD tree**：其它分支只建 ref、不 checkout；`.code/index` 由
   `materialize_files` 重写为 HEAD tree 的 L1 文本索引，`vcs status --porcelain` 应干净。
5. **不写 origin config**：clone 不写 `remote.origin.url`，克隆后 `vcs remote` 为空；
   需要远端配置时手工 `vcs remote add origin <src>`（§5 #4）。
6. **失败无回滚**：中途失败（如 ref 写失败）会留下部分目标仓库（已建骨架/部分对象），
   需手工删除后重试（§5 #14）。
7. **输出契约**：

| 场景 | stdout | stderr | exit |
| --- | --- | --- | --- |
| 正常克隆（源有提交） | `vcs_clone=ok from=<src> to=<dst> refs=<heads> objects=<copied> files=<files>` | — | 0 |
| 空源仓库 | `vcs_clone=ok from=<src> to=<dst> refs=0 objects=0 files=0` | — | 0 |
| 源不存在 / 非仓库 | — | `vcs_error: source repository not found: <src>` / `not a .code repository: <src>` | 1 |
| 目标已存在/非空 | — | `vcs_error: destination exists: <target>` / `destination directory not empty: <target>` | 1 |
| 参数缺失/选项式参数 | — | `vcs_error: usage: clone <path> <dir>` / `unknown option: <arg>` | 1 |

### 2.7 non-fast-forward 判定

**判据**（只在 push 使用；fetch/clone 不做 ff 检查）：

```text
远端 ref 不存在                  ⇒ 允许（新建远端分支）
old_oid == new_oid               ⇒ 已最新（不写 ref，仍打印 ok）
old_oid ∈ ancestors(new_oid)     ⇒ fast-forward（允许）
否则（远端更新/分叉/无关历史）     ⇒ 拒绝：vcs_error: non-fast-forward，exit 1
```

- `ancestors()` 用 `Ccode_vcs_commit::collect_ancestors`（BFS、含自身、**全部 parent**，
  [code_vcs_commit.cpp:123-168](../../src/code/code_vcs_commit.cpp)）；
  与 P110 merge 的祖先判定同一内核。
- **拒绝发生在对象复制与 ref 写入之前**（[code_vcs_remote.cpp:865-874](../../src/code/code_vcs_remote.cpp)），
  因此 non-ff 失败是零副作用（远端既无新对象也无 ref 变化）。
- **无 `--force`**：本轮任何情况下都不覆盖远端历史；`--force`/`--force-with-lease` 留 P119。
- **并发窗口**：判定读 old_oid 与 ref 更新不在同一临界区（`update_ref_atomic` 的 `old_sha`
  只写 reflog，不是 CAS），两进程同时 push 同一分支时后写者可能覆盖前写者（§5 #10）。

### 2.8 命令面与输出契约汇总

**新增/变更子命令（实现定稿）**：

| 命令 | 语法 | 说明 |
| --- | --- | --- |
| `init` | `vcs init [--bare] [dir]` | 新增 `--bare`；bare 输出 `vcs_init=ok repo=<dir> bare=1`，普通输出不变 |
| `remote` | `vcs remote` | 列表：`vcs_remote_line <name> <path>` + `vcs_remote=ok remotes=N` |
| `remote add` | `vcs remote add <name> <path>` | 相对路径按 cwd 解析；不检查存在性；重名拒绝 |
| `remote remove` | `vcs remote remove <name>` | 只删 config 行 |
| `fetch` | `vcs fetch <remote>` | 复制远端全部 loose 对象 + 更新 `refs/remotes/<name>/<branch>` |
| `push` | `vcs push <remote> <branch>` | 可达闭包复制 + non-ff 拒绝 + 远端 ref/HEAD 更新 |
| `clone` | `vcs clone <path> <dir>` | 建目标 + 全量对象/refs 复制 + HEAD tree 物化 |

**新增 stdout 行（逐字节）**：

```text
vcs_remote_line <name> <path>
vcs_remote=ok remotes=N
vcs_remote_add=ok name=<name> path=<abs path>
vcs_remote_remove=ok name=<name>
vcs_fetch=ok remote=<name> refs=<heads+tags> objects=<copied>
vcs_push_init=bare path=<path>          # 仅远端缺失自动建 bare 时打印
vcs_push=ok remote=<name> branch=<branch> from=<old|none> to=<new> objects=<copied>
vcs_clone=ok from=<source> to=<target> refs=<heads> objects=<copied> files=<files>
vcs_init=ok repo=<dir> bare=1           # 仅 init --bare
```

**新增 stderr 行（`vcs_error:` 前缀，节选）**：

```text
unknown remote: <name>              invalid remote name: <name>        remote already exists: <name>
invalid remote path: <path>         remote repository not found: <url> not a .code repository: <url>
non-fast-forward                    source repository not found: <src> destination exists: <target>
destination directory not empty: <target>     usage: remote | remote add ... | remote remove ...
usage: fetch <remote>               usage: push <remote> <branch>     usage: clone <path> <dir>
can not read configuration file: <path>       corrupt object: <oid>   too many objects to transfer
```

**行为冻结**：

| 面 | P118 后的契约 |
| --- | --- |
| `vcs_*` stdout（既有 19 命令） | **全部冻结**（P106–P117 smoke 556 条断言逐字节/正则）；`vcs init` 非 `--bare` 输出不变；`vcs help` 只追加 8 行 |
| `vcs_*` stdout（新命令） | 只输出上表行；`push` 自动建 bare 时先 `vcs_push_init=bare` 再 `vcs_push=ok`；无额外诊断 |
| 退出码 | 现有语义冻结；新命令：成功 0、non-ff/参数/IO 错误 1 |
| `.code/` 既有文件 | 冻结：`objects/`、`refs/`、`HEAD`、`index`、`logs/`、`MERGE_*`、`CHERRY_PICK_*`、`REBASE_*` 字节格式不变；**新增** `.code/config`、`refs/remotes/`（本地 fetch）与远端 `logs/refs/heads/*`（push） |
| 对象 oid | 冻结：既有对象字节不变；push/fetch/clone 只复制 loose 原始字节并复算校验，**不改变任何 oid** |
| 动作表 / `main_return_value` | 冻结：`vcs` 仍 `BIT20`、`CODE_ACTION_COUNT`=21；`run()` 设返回码 |
| 平台 | Windows 分支实测；Linux 分支只编译未运行（P106–P117 同样限制） |

### 2.9 help / 常量

- `vcs help` 新增 8 行（[code_vcs.cpp:203/242-248](../../src/code/code_vcs.cpp)）：

```text
  init --bare [dir]       create the .code skeleton without a work tree (remote side)
  remote                  list remotes: vcs_remote_line <name> <path>, then vcs_remote=ok remotes=N
  remote add <name> <path>    record remote.<name>.url=<path> in .code/config (atomic write)
  remote remove <name>    drop a configured remote
  fetch <remote>          copy a local .code remote object store and update refs/remotes/<name>/<branch>
  push <remote> <branch>  copy reachable objects, fast-forward only, update the remote branch+HEAD
                          a missing remote path is initialized with init --bare first
  clone <path> <dir>      clone a local .code repository and materialize its HEAD tree
```

- 常量（[code_vcs_remote.h:13-17](../../src/code/code_vcs_remote.h)）：
  `CODE_VCS_REMOTE_CONFIG "config"`、`CODE_VCS_REMOTE_HEAD_DEFAULT "ref: refs/heads/master\n"`、
  `CODE_VCS_REMOTE_MAX_NAME 64`、`CODE_VCS_REMOTE_MAX_OBJECTS 100000`、
  `CODE_VCS_REMOTE_REF_PREFIX "refs/remotes/"`；配置值/路径上限复用 `CODE_VCS_MAX_PATH` 与
  `CODE_VCS_MAX_FILE`。

### 2.10 行数预算 / 实现快照

| 文件 | P117 基线（2026-12-01 05:0x） | P118 实现快照（2026-12-01 05:02–05:10） | 变化 |
| --- | --- | --- | --- |
| `code_vcs.cpp` | 1,426 | **1,454** | +28（4 薄包装 + 4 分派 + init --bare + help 8 行） |
| `code_vcs.h` | 166 | **180** | +14（include、P118 注释、remote 值成员、4 声明） |
| `code_vcs_remote.cpp` | — | **1,041** | 新增（配置/远端访问/对象复制/4 子命令） |
| `code_vcs_remote.h` | — | **96** | 新增（常量/helper 声明/类） |
| tree/commit/index/odb/refs/merge 12 文件 | 7,417 | **零改动** | 0 |
| **合计** | 9,009（14 文件） | **10,188**（16 文件，+1,179 / +13.1%） | 只改 2 + 新增 2 |
| build 源列表 | 33 | **34** | +1（`code_vcs_remote.cpp`） |
| smoke `Check` | 556 | **562** | +6（`$vcsRepo10`，Lead 集成） |
| `vcs help` printf | 42 | **50** | +8 |

- 行数口径取自 2026-12-01 05:02–05:10 实现快照（源码 05:07:41、smoke 05:10:28）；
  若 Lead 集成时再修补，以代码为准。

---

## 3. 使用示例

> 以下 `vcs ...` 均指 `code_cli.exe vcs ...`；`$` 前缀是命令，紧跟的 `vcs_*` 行是**实现契约**
> 输出（逐字节；`<...>` 为字段占位）。身份用 `VCS_AUTHOR_*` 固定，便于复现 oid。
> `SRV` 表示远端 bare `.code` 目录。

### 3.1 init --bare / remote add / 列表 / 删除

```bash
$ vcs init --bare E:\tmp\srv
vcs_init=ok repo=E:\tmp\srv bare=1
$ vcs init .                                  # 本地仓库 A
vcs_init=ok repo=E:\tmp\a
$ vcs remote
vcs_remote=ok remotes=0
$ vcs remote add origin E:\tmp\srv            # 也可先 vcs init E:\tmp\srv 再当远端
vcs_remote_add=ok name=origin path=E:\tmp\srv
$ vcs remote
vcs_remote_line origin E:\tmp\srv
vcs_remote=ok remotes=1
$ type .code\config
remote.origin.url=E:\tmp\srv
$ vcs remote remove origin
vcs_remote_remove=ok name=origin
```

### 3.2 push（首次 / fast-forward / 已最新）

```bash
$ ... 在 A 上 init/add/commit 两次（VCS_AUTHOR_* 固定）...
$ vcs push origin master
vcs_push=ok remote=origin branch=master from=none to=<oid> objects=N
$ vcs push origin master                      # 再推一次（已最新）
vcs_push=ok remote=origin branch=master from=<oid> to=<oid> objects=0
# 远端 E:\tmp\srv\.code\refs\heads\master = <oid>；HEAD = "ref: refs/heads/master"
$ vcs push origin master --force              # 不支持：--force 被当成第 3 个参数
vcs_error: usage: push <remote> <branch>      # exit 1
```

- 若远端路径尚不存在：`push` 先建 bare 并打印
  `vcs_push_init=bare path=<远端路径>`，再打印 `vcs_push=ok ... from=none`。
- 远端 HEAD 只有在缺席/指向不存在 ref 时才会被改成 `ref: refs/heads/master`。

### 3.3 push 被 non-fast-forward 拒绝

```bash
$ ... 远端分支被另一仓库推进（B push 了新提交）...
$ vcs push origin master             # A 的历史落后/分叉
vcs_error: non-fast-forward          # stderr；exit 1，stdout 无结果行
# 远端 ref 与对象均未改变（先判定、后复制）
$ vcs fetch origin                   # 先取回远端
vcs_fetch=ok remote=origin refs=1 objects=M
$ vcs merge refs/remotes/origin/master   # 或 rebase（P110/P117 语义）
```

### 3.4 fetch（全量对象复制 + 跟踪 ref；不碰工作区）

```bash
$ vcs fetch origin
vcs_fetch=ok remote=origin refs=2 objects=M    # refs = 远端 heads 数 + tags 数
$ vcs status --porcelain                        # 工作区/index/HEAD 均未被 fetch 改动
vcs_status=ok staged=0 unstaged=0 untracked=0
$ vcs rev-parse refs/remotes/origin/master
vcs_rev=<oid>
```

### 3.5 clone（源仓库 → 新工作仓库）

```bash
$ vcs clone E:\tmp\srv E:\tmp\clone_a
vcs_clone=ok from=E:\tmp\srv to=E:\tmp\clone_a refs=2 objects=N files=K
$ cd E:\tmp\clone_a
$ vcs log
vcs_log sha=<oid> tree=<tree> parents=1 author=smoke <smoke@example.com> 1700000000 +0800 subject=...
vcs_log=ok commits=2
$ vcs status --porcelain             # 克隆后工作区干净
vcs_status=ok staged=0 unstaged=0 untracked=0
$ vcs remote                         # clone 不写 origin config（§5 #4）
vcs_remote=ok remotes=0
$ vcs remote add origin E:\tmp\srv   # 需要远端配置时手工补
vcs_remote_add=ok name=origin path=E:\tmp\srv
```

### 3.6 错误场景

```bash
$ vcs clone E:\tmp\srv E:\tmp\clone_a
vcs_error: destination exists: E:\tmp\clone_a          # stderr；exit 1
$ vcs clone E:\tmp\srv                                # 参数不足
vcs_error: usage: clone <path> <dir>                   # exit 1
$ vcs push nope master
vcs_error: unknown remote: nope                        # exit 1
$ vcs push origin nosuch
vcs_error: unknown branch: nosuch                      # exit 1
$ vcs fetch nope
vcs_error: unknown remote: nope                        # exit 1
$ vcs remote add origin https://example.com/repo
vcs_remote_add=ok name=origin path=<归一化后的本地绝对路径>   # 不加 scheme 校验
$ vcs fetch origin
vcs_error: remote repository not found: ...            # 网络 URL 被当本地路径解析（§5 #1）
```

### 3.7 远端 HEAD 与远端工作区

```bash
# 1) 首推后远端 HEAD 指向被推分支（仅当原 HEAD unborn；假设本地已有 topic 分支）：
$ vcs init --bare E:\tmp\srv2
$ vcs remote add origin2 E:\tmp\srv2
$ vcs push origin2 topic
vcs_push=ok remote=origin2 branch=topic from=none to=<oid> objects=N
$ type E:\tmp\srv2\.code\HEAD
ref: refs/heads/topic
# 2) 远端若是工作树仓库，push 只改其 .code，不更新其工作区/index（§5 #8）：
$ vcs push origin master     # 远端工作区文件可能仍是旧内容，远端 status 会显示差异
```

---

## 4. 验证

### 4.1 门禁表（Lead 集成实测回填）

| 门禁 | 期望 | 实测 |
| --- | --- | --- |
| `powershell -File ai\code-package\validation\build.ps1` | 0 error / 0 warning（**34 源**） | `<!-- LEAD: build 0/0 sources=34 -->` |
| `powershell -File ai\code-package\validation\build_gen.ps1` | 0 error / 0 warning（34 源 + 生成动作表） | `<!-- LEAD: build_gen 0/0 -->` |
| `powershell -File ai\code-package\validation\smoke.ps1` | 556 + 6 = **562**，fail=0（AGENTS §5 已冻结） | `<!-- LEAD: pass=562 fail=0 -->` |
| `python ai\code-package\tools\action_diff.py` | 20/20/20 不变（不动动作表） | `<!-- LEAD: action_diff=ok actions=20 enum_bits=20 table_words=20 -->` |
| `powershell -File ai\code-package\validation\vcs_oracle.ps1` | 既有对象对拍结果不变（无 git 则 skipped） | `<!-- LEAD: vcs_oracle=ok objects=... blob=ok tree=ok commit=ok -->` |
| 旧/新 exe 差分（§4.3） | 既有命令序列 **0 差异**（help 步排除；新子命令不进差分） | `<!-- LEAD: 回填命令步数与差异数 -->` |
| `python ai\code-package\tools\capability_check.py` | `total=35 supported=35 partial=0 planned=0` | `capability=ok total=35 supported=35 partial=0 planned=0`（本文实测，2026-12-01） |
| `python ai\code-package\tools\doc_links_check.py` | broken=0（本文加入后） | `doc_links=ok files=120 links=1465`（本文实测，无 broken） |
| P106–P117 旧 vcs 断言 | 556 条全绿（`vcsRepo1`–`vcsRepo9`） | `<!-- LEAD: 556/556 -->` |
| P118 新 smoke 断言（`$vcsRepo10`） | 6 条全绿（init bare/remote add list/push/fetch/clone/clone head） | `<!-- LEAD: 6/6 -->` |
| A→B 远端 round-trip（§4.3） | push 后远端 refs/objects 可见；clone 后 log/oid/工作区一致；non-ff 拒绝；fetch 更新跟踪 ref | `<!-- LEAD: remote_roundtrip=ok cases=N -->` |
| 独立编译（win + linux 目标） | `build.ps1` 34 源 0 warning；新增/修改 `.cpp/.h` 的 `x86_64-linux-musl` 单文件编译 0 warning | `<!-- LEAD: 实现轮独立编译结果 -->` |
| 实现轮自测（**非正式门禁**） | `Ccode_vcs_remote` 新增 TU 独立编译 0 warning；隔离仓库场景（remote add/list/remove、init --bare、push 首推/ff/已最新/non-ff、fetch、clone、错误路径）全 PASS；不覆盖共享 `code_cli.exe` | `<!-- LEAD: 自测 checks=N PASS -->` |

### 4.2 smoke 新增 6 条（Lead 已集成 `$vcsRepo10`）

Lead 已在 [smoke.ps1:1547-1574](../../ai/code-package/validation/smoke.ps1) 集成 `$vcsRepo10`
（一个工作仓库 A + bare 远端 `remote.git` + clone 目标），固定 `VCS_AUTHOR_*`，共 **6** 条
`Check`，使既有 **556 → 562**（AGENTS §5 已冻结 `pass=562 fail=0`）：

| # | 断言标签（已集成） | 构造 | 断言字面量（已集成） |
| --- | --- | --- | --- |
| 1 | `vcs init bare` | `vcs init --bare <vcsBare>` | exit 0、`vcs_init=ok .*bare=1` |
| 2 | `vcs remote add list` | `vcs remote add origin <vcsBare>` 后 `vcs remote` | exit 0、`vcs_remote_line origin `、`vcs_remote=ok remotes=1` |
| 3 | `vcs push` | A 提交后 `vcs push origin master` | exit 0、`vcs_push=ok remote=origin branch=master from=none to=[0-9a-f]{64}` |
| 4 | `vcs fetch` | `vcs fetch origin` | exit 0、`vcs_fetch=ok remote=origin refs=` |
| 5 | `vcs clone` | `vcs clone <vcsBare> <vcsClone>` | exit 0、`vcs_clone=ok from=`、`files=1` |
| 6 | `vcs clone head` | 进 clone 目录 `vcs rev-parse HEAD` | exit 0、`vcs_rev=<A 的 HEAD oid>` |

- 六条只读工作区/index/`.code` 与命令输出，不替换旧断言；`Check` 计数 **556 → 562**。
- smoke **未覆盖**（由实现轮自测与 §2 契约覆盖）：non-fast-forward 拒绝、`remote remove`、空远端
  clone、detached HEAD、多个 remote、并发 push、config 损坏、相对路径/跨盘符、100000 对象上限、
  clone 失败残留。
- 段末 `Remove-Item $vcsRepo10` 与 `VCS_AUTHOR_*` 清理，不污染后续段（沿用
  [smoke.ps1:1499-1544](../../ai/code-package/validation/smoke.ps1) 的 `vcsRepo9` 写法）。

### 4.3 round-trip 验证方法（无 git oracle）

`.code` 不是 git 仓库，R6 没有直接 oracle（[103](103-p106-git-vcs-map.md) §9.5 R6），用
**两仓库互检 + 文件级断言**（基础闭环已由 §4.2 的 6 条 smoke 覆盖，下面是完整手工/可脚本化步骤）：

1. **隔离环境**：`%TEMP%\vcs_remote_<guid>\{server,a,b,c}`；`server` 用 `vcs init --bare` 建；
   A/B/C 各自 `vcs init`；固定 `VCS_AUTHOR_*` 使 oid 可复现。
2. **push 断言**：A 提交后 `vcs push origin master`；检查
   `server/.code/refs/heads/master` 内容 = A 的 `rev-parse HEAD`；
   对 A 的可达对象逐个核对其 oid 在 `server/.code/objects/<aa>/<rest>` 存在；
   再 push 一次 ⇒ `vcs_push=ok ... from=<oid> to=<oid> objects=0`，对象文件数不变。
3. **non-ff 断言**：B 推新提交到同一分支后 A push ⇒ exit 1、stderr 含 `non-fast-forward`、
   `server/.code/refs/heads/master` 字节不变、对象目录无新增。
4. **fetch 断言**：A `vcs fetch origin` ⇒ `refs/remotes/origin/master` = server ref；
   A 的 HEAD/index/工作区 `vcs status --porcelain` 不变；`vcs rev-parse refs/remotes/origin/master`
   与 server ref 相同；`vcs_fetch=ok remote=origin refs=` 的 refs 含 heads+tags。
5. **clone 断言**：C = `vcs clone server C`；`vcs log` 与 A 的 `vcs log` 逐行一致
   （sha/tree/parents/author/subject）；工作区文件字节 = A 的 HEAD tree 物化结果；
   `vcs status --porcelain` 干净；C 的 `.code/refs/heads/*` 与 server 一致。
6. **旧/新差分**：保留 P117 的 `code_cli.exe` 为 `code_cli_old.exe`，新 exe 跑既有 102 命令步
   （含 merge/cherry-pick/rebase/status/diff/checkout/commit），比较 stdout/stderr/退出码/oid；
   预期仅 `vcs help` 差异（+8 行）与 `init --bare` 新步，`help_steps_excluded=1`（§4.5 #4）。
7. **边界**：空远端 fetch/clone、远端缺失 push（自动建 bare）、远端非仓库、目标非空、
   config 损坏、相对路径、detached 源 HEAD——均有明确 stderr + exit 1，且不写半截 ref。

### 4.4 实现与本文实测（doc-worker42，2026-12-01 05:0x–05:1x）

- **只读基线（P117 快照）**：14 个 vcs 文件 **9,009 行**；19 业务子命令 + help；help printf **42**；
  smoke `Check` **556**；build/build_gen 源列表 **33**；vcs 文件 `config` 关键字命中 **0**；
  `code_pull/push/fetch/clone` 四壳类空壳。
- **P118 实现快照（05:02–05:10 只读核对）**：新增 `code_vcs_remote.cpp` **1,041** 行、
  `code_vcs_remote.h` **96** 行；`code_vcs.cpp` **1,454**、`code_vcs.h` **180**；16 文件 **10,188** 行；
  build/build_gen **34** 源；`vcs help` **50** 行 printf；分派 **23 业务 + help**；
  `init --bare`、`.code/config`、remote/fetch/push/clone 按 §2 契约核对
  （`cmd_remote` :590、`cmd_fetch` :689、`cmd_push` :770、`cmd_clone` :898、
  `code_vcs_remote_locate` :262、`code_vcs_init_bare_repo` :291、`config_set` :136）。
- **smoke**：Lead 已集成 `$vcsRepo10` **6** 条断言（[smoke.ps1:1547-1574](../../ai/code-package/validation/smoke.ps1)，
  05:10:28，1,579 行），`Check` **556 → 562**；AGENTS §5 已冻结 `pass=562 fail=0`；
  标签与字面量见 §4.2。
- **capability.json 改后**：`python -c "import json; json.load(...)"` 通过（`items=35`），
  `vcs-object-store` note 末尾为 `; P118 remote/push/fetch/clone`；
  `python ai\code-package\tools\capability_check.py` →
  `capability=ok total=35 supported=35 partial=0 planned=0`。
- **doc_links（本文加入后）**：`doc_links=ok files=120 links=1465`（无 broken，本文实测）。
- **未做**：未构建/未运行共享 `code_cli.exe`（实现轮与 Lead 的负责范围），行为契约来自源码
  只读核对；官方门禁见 §4.1 的 `<!-- LEAD: ... -->`。

### 4.5 待 Lead 回填清单

1. `build.ps1`/`build_gen.ps1` 0 error / 0 warning 官方结果（**34 源**）；
2. `smoke.ps1` **pass=562 fail=0** 官方运行结果（6 条 `$vcsRepo10` 已集成，§4.2；AGENTS §5 冻结）；
3. §4.3 round-trip 的正式结果（push/fetch/clone 用例数、对象/ref 逐文件核对结论）；
4. 旧/新差分官方结果（命令步数、`help_steps_excluded`、differences=0）；
5. `action_diff` 20/20/20、`vcs_oracle.ps1` 不变、Linux 分支编译 0 warning；
6. `doc_links` broken=0 与 capability note 集成后复查（35/35/0/0）；
7. 实现轮自测结果（新增 TU 编译 0 warning、隔离场景 checks 数）；
8. 若 Lead 集成时对实现做修补，行号/输出文案以最终代码为准（§2.10、§3）。

### 4.6 实现定稿与原建议契约的差异（已对齐）

下列差异在本文中**已按实现定稿**，不是待办项；记录在此便于后续轮次追溯：

1. `ls-remote` 未实现（原建议可选项）→ 顺延 P119；
2. `clone` 不写 `remote.origin.url`（原建议写 config）→ 作为 P118 限制 + P119 建议；
3. `push` 分支、`clone` 目标目录均为**必填**（原建议可省略/取缺省）；
4. `fetch` 无逐 ref 输出行、`push` 无 `status=up-to-date` 行；`fetch` 的 `refs=` 计入 tags；
5. `push` 在远端 HEAD unborn 时**会**把远端 HEAD 指向首推分支（原建议“不更新远端 HEAD”作废）；
6. 网络 URL 无显式 scheme 拒绝（按本地路径解析后报“远端不存在/不是仓库”）；
7. 相对路径解析：`remote add` 按 cwd、存量相对 URL 在 fetch/push 按 repo_root（不一致，§5 #13）；
8. 对象选择：push 用可达闭包，fetch/clone 复制远端全部 loose 对象；
9. `init --bare` 新增，且 `vcs_init=... bare=1` 为 additive 输出；
10. smoke 6 条已由 Lead 集成（`$vcsRepo10`，556 → 562）；本文行号以 05:02–05:10 快照为准。

---

## 5. 限制（如实）

1. **仅本地路径，无网络协议**：远端只接受本地文件系统路径；没有 socket/HTTP/SSH 传输与认证。
   网络 URL（`https://...` 等）**没有专门的 scheme 拒绝文案**——`remote add` 会把它当路径字符串
   归一化保存，fetch/push 解析后报 `remote repository not found` / `not a .code repository`。
2. **无认证/授权**：本地路径即权限边界；不读凭据、不做用户校验；远端目录的读写权限即全部安全模型。
3. **无 packfile / zlib / packed-refs**：对象逐 loose 复制，refs 逐 loose 文件；不支持
   `packed-refs`、pack、delta、压缩；对象多时 IO 次数线性增长（P119 性能项）。
4. **clone 不记录 origin**：`vcs clone` 只复制对象/refs/HEAD/工作区与 index，**不写**
   `remote.origin.url`；克隆后 `vcs remote` 为空，需手工 `vcs remote add origin <src>`。
   这是与 git clone 最明显的语义差距（P119 §6 #3）。
5. **push/fetch 参数不提供缺省**：`push` 必须显式 `<remote> <branch>`（不默认 HEAD 分支）；
   `fetch` 必须显式 `<remote>`（不支持只给 URL）；`clone` 必须显式目标目录。
6. **只交换 `refs/heads/*`**：不传输 tag（无远端 tag ref）、不传 `refs/notes/*` 等命名空间；
   `fetch` 的 `refs/tags/*` 只读取计数；`push` 不更新远端 tag。
7. **对象选择不统一**：fetch/clone 复制远端**全部 loose 对象**（含不可达对象），push 用可达闭包；
   不可达对象可被 P119 `gc` 清理；`objects=` 是“实际新写数”。
8. **远端工作区不更新**：push 只改远端 `.code`；若远端是非 bare 工作树，其工作区/index 与
   `.code` 会不一致（不打印 git 式 “checked out branch” 警告；文档明示该风险）。
9. **自动建 bare 的双面性**：push 到**不存在/空目录**的远端路径会自动 `init --bare` 并打印
   `vcs_push_init=bare`；路径拼写错误会静默创建新仓库而不是报错（可用已有非空目录避免）。
10. **判定与更新非真 CAS**：`update_ref_atomic` 的 `old_sha` 只用于 reflog
    （[code_vcs_refs.cpp:218](../../src/code/code_vcs_refs.cpp)），push 的 non-ff 判定与 ref 更新
    之间存在并发窗口；两进程同时 push 同一分支可能后写覆盖先写。
11. **fetch 不做 prune / 不写 `FETCH_HEAD`**：远端删除分支后，本地 `refs/remotes/*` 保持旧值；
    `FETCH_HEAD`（URL/分支文本）留 P119；无 refspec 配置。
12. **clone 只物化 HEAD tree**：其它分支只建 ref、不 checkout；不支持浅克隆/子模块/稀疏/`--bare`
    目标选项；源 HEAD 无提交时空克隆只留 init 默认 HEAD。
13. **路径/配置细节限制**：config 无注释/引号/转义/include；键值不 trim；`remote add` 按进程
    cwd 解析相对路径，而存量相对 URL 在 fetch/push 按 repo_root 解析（历史入口差异）；
    值不得含控制字节、≤ 4096 字节；config 文件 ≤ 64 MiB。
14. **失败无回滚**：clone 中途失败（如 ref/index 写失败）会留下部分目标仓库（已建骨架/部分对象），
    需手工删除后重试；push 中途失败只保证“ref 不会指向缺失对象”，可能留不可达对象。
15. **对象数量/大小上限**：单次处理对象数上限 100,000（`CODE_VCS_REMOTE_MAX_OBJECTS`），
    单对象 ≤ 64 MiB（`CODE_VCS_MAX_FILE`）；超限报错，无分批/断点续传。
16. **无 fsck/完整性校验之外的保护**：复制时复算 oid 能挡住损坏对象，但不对对象图做完整性检查，
    也不校验远端已有对象字节（信任内容寻址）；恶意/损坏远端可能导致后续命令失败（P119 `fsck`）。
17. **无并发/多线程传输**：串行复制；无进度输出；无重试；远端目录被占用（Windows 文件锁）时失败。
18. **`remote remove` 不清理附属状态**：只删 config 行，不删 `refs/remotes/<name>/*`、不删对象、
    不删远端 `HEAD` 指向；重新 add 同名 remote 会复用旧跟踪 ref。
19. **路径/平台限制沿 P106–P117**：长路径（未用 `\\?\`）、非 ACP 字符、UNC 路径在部分操作可能失败；
    `remote add` 归一化的绝对路径与用户字面输入可能不同（大小写/分隔符按平台）。
20. **对象/模式限制沿 P106–P117**：只存 regular blob（mode 恒 100644），无 symlink/可执行位；
    不能与 `.git` 仓库互通（既不能 push 到 `.git`，也不能 clone `.git`）。
21. **不落 SQL / 不联动 tree-opt / 不改动作表**：P118 不新增 `code_v3_*` 表；`vcs` 仍 `BIT20`；
    64 个壳类保持空壳（`Ccode_push/fetch/clone/pull` 不实现 `deal_cmd`，语义在 vcs 子命令内）。
22. **无 oracle 脚本落地**：§4.3 是手工/可脚本化方法，尚未固化为
    `vcs_remote_oracle.ps1`（P119 §6 #7）。
23. **文档索引/归档未同步**：README/DEVELOPER-GUIDE/AGENTS §5/104 §7/108–114 §7 的 smoke/
    capability/文档索引数字由 Lead 集成时统一回填（本文写域外）。
24. **实现轮自测不是正式门禁**：§4.1 的 build/smoke/round-trip 数字以实现轮与 Lead 回填为准；
    官方门禁以 `<!-- LEAD: -->` 为准。
25. **共享 `code_cli.exe` 不被覆盖**：实现轮在 `%TEMP%` 用独立编译产物自测；正式 build 由 Lead
    在共享位置执行（沿用 P115–P117 纪律）。

---

## 6. P119 建议

1. **status/diff worker 拆分**（104 §5.2 主线，P117 §6 #3 顺延）：把
   `status_porcelain`/`walk_status`/`cmd_diff`/`cmd_rev_list`（现行号
   [code_vcs.cpp:725-1037](../../src/code/code_vcs.cpp) 与
   [code_vcs.cpp:1255](../../src/code/code_vcs.cpp)）收进
   `Ccode_vcs_status`/`Ccode_vcs_rev`，让 `code_vcs.cpp` 从 1,454 行向 800 行阈值靠近；
   顺带统一 `CcodeVcs*` 与 `Ccode_vcs_*` 的命名偏差（104 §5.6）。
2. **gc / reflog 增强**（103 R7）：`gc`（不可达 loose 对象清理 + `count-objects`，不 repack）、
   `reflog [show|expire]`（读 `.code/logs/HEAD` 与 remote 分支 reflog）、`fetch --prune`
   （配合 P118 的远端跟踪 ref）、`remote remove` 时清理 `refs/remotes/<name>/*`。
3. **remote 协议增强**（P118 §5 #1–#4 的直接延伸，按优先级）：
   (a) `clone` 写 `remote.origin.url`（或 `--origin` 选项）；
   (b) `pull`（fetch + ff/merge/rebase 的组合，复用 P110/P117）；
   (c) `push`/`fetch` 缺省参数（push 当前分支）与 `push --all`；
   (d) `ls-remote`、`FETCH_HEAD`、refspec（`remote.<name>.fetch`）；
   (e) tag 传输（`--tags`/`--follow-tags`）与远端 tag ref 命名空间；
   (f) `--force`/`--force-with-lease`（需要旧值 CAS）、`--dry-run`；
   (g) 网络 URL 的显式识别与清晰错误（`unsupported remote protocol`），以及未来网络协议骨架；
   (h) packfile/packed-refs 作为性能轮（`fetch-pack`/`send-pack` 数据面语义）。
4. **对象可达闭包与传输性能**：fetch/clone 从“全量 loose 复制”改为“可达闭包 + 批量复制 +
   可选 pack”；加对象/字节计数与 `--dry-run`；对象数上限参数化。
5. **index worker（写侧）**：把 `save_index`/冲突态 DIRC v2 写/`add` 的 stage 处理收进
   `Ccode_vcs_index`，统一文本/二进制编码；为 fetch 后“跟踪 ref + index 状态”与 rebase 期间
   index 语义铺路（P115 §6 #2、P117 §6 #2 顺延）。
6. **配置产品化**：`.code/config` 已存在后，补 `merge.conflictStyle`（P116 §6 #5 的 env 保留为
   覆盖入口）、`user.name/user.email`、`remote.<name>.fetch` refspec、`format/storage` 键；
   修正 `remote add` 与 fetch/push 的相对路径解析基准不一致（统一为 repo_root 或 cwd）。
7. **差分/对拍/单测固化**：把 §4.3 固化为 `ai/code-package/validation/vcs_remote_oracle.ps1`
   （两仓互检 + old-exe 差分；无 git/无旧 exe 时 skipped），纳入 `tools_check`；
   在 guarded `main` 补 remote 单测（remote add/remove、init --bare、push 首推/ff/已最新/non-ff、
   fetch、clone、空远端、目标非空、config 损坏）。
8. **守卫与安全补全**：push/fetch 在 merge/cherry-pick/rebase 进行中的行为显式化；
   远端路径校验（拒绝对 `.code` 内部路径、拒绝把远端指向自身）、防止 `..` 逃逸与符号链接
   跟随（沿 P106 路径守卫）；记录远端 URL 的规范化规则并统一错误文案。
9. **文档/归档同步**：README/DEVELOPER-GUIDE/AGENTS §5/104 §7/108–114 §7 的 smoke 562、
   capability note、文档索引 01–115 统一回填；本文 §2.10 的行数表在 Lead 集成后核对。

---

## 7. 版本

| 项 | 值 |
| --- | --- |
| 轮次 | **P118**（`vcs remote`/`remote add`/`remote remove`/`push`/`fetch`/`clone` 起步 + `init --bare`：`.code/config` key=value 原子写、本地路径 bare `.code` 远端、loose 对象复制 + oid 复算、push non-ff 拒绝 + 远端 ref 原子更新 + 首推写远端 HEAD、fetch 全量对象 + `refs/remotes/*`、clone 物化 HEAD tree；**不新增网络协议/packfile/认证**） |
| 新增 | `doc/code-database/115-p118-remote-push-fetch.md`（本文，doc-worker42，task-112）；`src/code/code_vcs_remote.cpp` 1,041 行、`src/code/code_vcs_remote.h` 96 行（实现轮） |
| 修改 | `ai/code-package/validation/capability.json`：`vcs-object-store` note 追加 `; P118 remote/push/fetch/clone`（条目 35 不变，35/35/0/0）；`src/code/code_vcs.cpp` 1,454 行、`src/code/code_vcs.h` 180 行；`ai/code-package/validation/smoke.ps1` 新增 `$vcsRepo10` 6 条（556 → 562）；build/build_gen 源列表 34 |
| 实现（写域外，P118 快照 2026-12-01 05:02–05:10） | 新增 `code_vcs_remote.{h,cpp}`（1,041 + 96 行）；修改 `code_vcs.cpp`（+28：4 薄包装 + 4 分派 + init --bare + help 8 行）、`code_vcs.h`（+14）；16 个 vcs 文件合计 **10,188 行**（+1,179）；build/build_gen **33 → 34**；`vcs help` 42 → 50 行；smoke 556 → 562；行号以实现轮最终代码为准 |
| capability_check | `capability=ok total=35 supported=35 partial=0 planned=0`（doc-worker42 实测，2026-12-01） |
| doc_links_check | `doc_links=ok files=120 links=1465`（doc-worker42 实测，无 broken；Lead 集成后复查） |
| smoke | 556 + 6 = **562**（`$vcsRepo10` 6 条已由 Lead 集成，§4.2；AGENTS §5 已冻结 `pass=562 fail=0`，官方运行结果 `<!-- LEAD: pass=562 fail=0 -->`） |
| build | `<!-- LEAD: build/build_gen 0 error 0 warning，34 源 -->` |
| 旧/新差分 | `<!-- LEAD: 既有命令序列 0 差异（help 段排除 1 步；init --bare 新步） -->` |
| round-trip | `<!-- LEAD: remote_roundtrip=ok cases=N（push/fetch/clone/non-ff） -->` |
| vcs_oracle | `<!-- LEAD: vcs_oracle=ok ...（无 git 则 skipped，不算失败） -->` |
| 实现轮自测 | `<!-- LEAD: 自测 checks=N PASS；隔离环境；共享 code_cli.exe 未覆盖 -->` |
| commit | `<!-- LEAD: 一行英文 ≤72 字符 -->` |
| tag | `code-package-p118`（Lead 决定是否推送） |
| 实测时间/环境 | 2026-12-01（Asia/Shanghai），Windows + Python 3.12；capability/doc_links 由 doc-worker42 实测；P118 实现由实现轮落地、Lead 集成；行号以实现轮代码为准 |
