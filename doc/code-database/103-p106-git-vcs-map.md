# 103 P106：git ↔ code 一一匹配与优先级（`Ccode_vcs` 设计）

> **已按 git 研究校正（2026-12-01）**：依据 `ai/kb/git-research/` 四份研究
> （[01-internals.md](../../ai/kb/git-research/01-internals.md) 对象/索引/refs/pack 字节格式、
> [02-source.md](../../ai/kb/git-research/02-source.md) git 源码分层与数据流、
> [03-commands.md](../../ai/kb/git-research/03-commands.md) 52 命令语义/退出码/边界、
> [04-minimal-impl.md](../../ai/kb/git-research/04-minimal-impl.md) 最小实现/C++ 落地/本机 git 2.45.2
> oracle 实测），本文已重排命令矩阵与排程，并新增 **§9 研究校正**。校正要点：
> 命令数 **76→52**（P0 8/P1 18/P2 16/P3 10）、**9 项关键语义修正**（tree 排序/index v2/commit 字段/
> refs 原子写/reflog/退出码/zlib stored-block/SHA-256 起步+回退/packfile 推迟）、
> `Ccode_vcs` 原型**保留 + 3 处必改 + worker 拆分**、排程 **R1–R20→R1–R8**。
> **与 §9 冲突的旧口径以 §9 为准**（§3/§4 旧设计保留作历史对照，已在冲突处加校正指针）。
>
> 前置：P103 冻结审计（[100-p103-freeze.md](100-p103-freeze.md)）、P104 交付收尾
> （[101-p104-delivery-close.md](101-p104-delivery-close.md)）、P105 MySQL 连通
> （[102-p105-mysql-connected.md](102-p105-mysql-connected.md)）、交付总览
> （[39-p37-delivery-archive.md](39-p37-delivery-archive.md)）、开发者手册
> （[DEVELOPER-GUIDE.md](DEVELOPER-GUIDE.md)）、包约定（[AGENTS.md](../../AGENTS.md)）。
> 时间：2026-12-01 00:00–00:20（Asia/Shanghai）；**校正轮 2026-12-01（同日，依据上述 4 份研究）**。
> 环境：Windows + Zig clang + Python 3.12；oracle：本机 `git 2.45.2.windows.1`（04 实测）。
> 性质：初稿为**只读调研 + 只新增本文**；**校正轮只改本文**；不改 `src/`、不改其他文档、不做 git 操作。
> 本文是 P106 的"命令面 × 现有类"一张总表 + 分轮排程；代码由实现轮落地，构建/断言/
> commit/tag 由 Lead 回填（§7）。
> 实测基线：P105 冻结口径 `src/code` **166 文件 / 82 类**；P106 R1 新增
> `code_vcs.{h,cpp}` 后为 **168 文件 / 83 类**（命令/动作面：初稿 **19 条动作**；
> 校正时 R1 接线已把 `vcs = BIT20` 与 `actions.kdb` 20 行落到工作区，最终数字以 §7 回填为准）。
> 初稿基线 `smoke.ps1` **498 条断言**、`capability.json` **34 条**、编号文档 **01–102**（本文为第 103 篇）。

## 0. 结论摘要（先看这一段）

| 项 | 结论 |
| --- | --- |
| 矩阵覆盖 | **52 条 git 命令**（按 03 研究校正）：porcelain **37** + plumbing **15**（§2.3/§2.4；旧稿 76 条见 §9.2） |
| 与现有代码的匹配 | 现有空壳/worker 命中 **24 条**（壳 19 + 部分 5）；**完全缺失 28 条**（§2.5，按 52 条重算） |
| P0 清单（8 条） | `init` `hash-object` `cat-file` `rev-parse` `status` `add` `commit` `log` |
| 首轮已落地 | `Ccode_vcs` 引擎 R1：`init/hash-object/cat-file/rev-parse/status/help` 6 个子命令（`src/code/code_vcs.h`、`code_vcs.cpp`）；**初稿时尚未接入 `Ccode`/动作表**，校正时 R1 接线已落工作区（`vcs = BIT20`、`actions.kdb` 20 行；断言数由 Lead 回填 §7） |
| 目标接口 | 新 worker `Ccode_vcs` + action `vcs = BIT20` + `vcs <subcommand> [args...]` 路由（§4） |
| 排程 | **R1–R8**，每轮一个可验证子任务 + oracle 对拍（§5；旧稿 R1–R20 见 §9.5）；P0 分 R1–R2 两轮 |
| 基线兼容 | 498 条断言不减少；受影响的旧断言 1 条（`actiongen_actions=19`→`20`）；目标 **≥499**（§6） |
| 关键设计取舍 | 自有对象库：`.code/`；**raw 默认 + stored-zlib 可选写出**、**SHA-256 起步（SHA-1 回退）**；命令面与 git 对齐，默认**不承诺 `.git` 互通**，需要时按 §9.3.7/§9.3.8 开兼容模式 |
| 研究校正 | **§9（2026-12-01）**：52 命令重排 + 差异表、9 项关键语义修正、原型 3 处必改 + worker 拆分、R1–R8 排程与 oracle 验收 |

## 1. 目标

### 1.1 总目标

让 `code` 包从"代码理解/生成引擎"（tokenize/parse/check/ir/gen/verify/tree/opt）扩展到
**代码版本管理引擎**：自己实现 git 级的对象库与命令面（对象、索引、提交、分支、标签、差异、
检出、合并、远程、历史查询），把"版本"纳入 code 数据库（[ai/kb/25](../../ai/kb/25-code-database-kb.md)）
与自生成闭环（[ai/kb/26](../../ai/kb/26-selfgen-knowledge-base.md)）。

### 1.2 分层目标

| 层 | 目标 | 本轮/后续（校正后 R1–R8） |
| --- | --- | --- |
| 对象层 | 内容寻址对象库（blob→tree→commit→tag），SHA-256 起步、raw 存储 + 可选 stored-zlib、`.code/objects/` | R1 blob；R2 tree/commit；R4 tag |
| 引用层 | `HEAD` + `refs/heads` + `refs/tags`，可解析/可更新/可遍历；loose refs + lock/CAS/rename | R1 读；R2 原子写；R4 branch/tag；R6 远程 refs |
| 索引层 | 暂存区 `.code/index`：L1 文本（调试）→ L2 git index v2（stat 可全零）；status 三态 | R1 读；R2 写 + v2 codec；R3 三态 |
| 工作区层 | 检出/恢复/清理/忽略规则 | R4 checkout/switch/reset/restore；R5 rm/mv/clean；R7 archive |
| 历史层 | commit 父链、log/rev-list/show/blame/reflog | R2 log；R3 rev-list；R4 show；R7 blame/reflog |
| 差异层 | 文本 diff + AST/语义 diff（复用 parser/tree/opt） | R3 |
| 远程层 | 本地路径仓库为第一协议，push/pull/fetch/clone | R6 |
| 语义增强层 | commit 附带 AST 快照（`Ccode_tree` JSON）与 opt 统计 | R2 起逐步（`--ast` 可选） |
| 兼容层 | 498 断言不降、actiongen 19→20、capability 34→35、文档/版本可审计 | §6 |

### 1.3 非目标（明确不做，避免误承诺）

1. **默认不以兼容 `.git` 二进制为目标**：对象 raw 存储、摘要 SHA-256 起步，默认 `.git` 读不了；
    **校正后**提供可选兼容路线（stored-zlib 写出 + index v2 + `.git` 布局，见 §9.3.7/§9.3.8），
    但只作为"需要互通时"的开关，不是 P0 验收项。
2. **SHA-1 回退按需**（默认 SHA-256；SHA-1 约 120 行或链系统库，见 §9.3.8）；packfile **推迟**
   （loose-only，不能读 packed 仓库，见 §9.3.9）；不做 GPG 签名验证。
3. 不做网络协议（git:// / smart HTTP / SSH）；R6 先用**本地路径仓库**。
4. 不做 GUI、不做 IDE 集成、不替换系统 git。
5. 不把版本数据强塞进 MySQL：P0–P1 只落 `.code/` 文件；SQL 落库是 P2 可选（§4.6）。

### 1.4 成功判据（可核对）

1. **52 条 git 命令**在 §2 中**全部有归属**（现有类/action、现状三态、P0–P3；按 03 研究重排，差异见 §9.2）。
2. P0 八条命令端到端可验证：能 `init` 仓库、`hash-object -w`、`cat-file -p`、`rev-parse`、
   `add`、`commit`、`log`、`status`，且对象名稳定（同内容同摘要；tree/commit oid 与 git sha256 oracle 一致）。
3. **R1–R8** 每轮都有**一个**可验证子任务、可粘贴的验收输出与 oracle 对拍方式（§5/§9.5）。
4. 基线不降：既有 498 条断言一条不删；新增 VCS 断言后 `pass≥499 fail=0`；
   `action_diff` 19/19/19 → 20/20/20；`actiongen_actions=19` → `20`；capability 34 → 35。
5. §7 版本占位由 Lead 填齐（commit/tag/实测断言数）。

## 2. 一一匹配矩阵（核心）

> **已按 `03-commands.md` 校正（2026-12-01）**：本节矩阵基准 = **52 条命令**（porcelain 37 + plumbing 15），
> 优先级沿用 03 §2.3（P0 8 / P1 18 / P2 16 / P3 10）。初稿的 76 条矩阵（porcelain 40 + plumbing 36）
> 中不在 52 条内的 **30 条**已移入 §2.6「扩展观察项」，新增/改列/优先级变更的差异清单见 **§9.2**。

### 2.1 基线实测与口径校正

| 事实 | 实测值 | 证据 |
| --- | --- | --- |
| `Ccode_<verb>` 空壳类 | **64 个**（`init/add/commit/diff/merge/push/pull/fetch/clone/fork/tag/revert/update/patch/...`），每个仅 `my_init` 设 `name/alias` | 例：[code_add.cpp](../../src/code/code_add.cpp)、[code_init.h](../../src/code/code_init.h)；`src/code` 65 个 `<600 B` 的 `code_*.cpp` 中含 `code_action` + 64 空壳 |
| `Ccode_*` 头合计 | P105 基线 **66 个** = 64 空壳 + `Ccode_action` + `Ccode_tree`（AST worker，不是空壳）；P106 R1 新增 `Ccode_vcs` → **67 个**（`vcs` 是引擎不是空壳） | [all_h_include.h](../../src/all/all_h_include.h) 收录 65 个 `code_*.h` + `code.h`/`code_action.h`（新 worker 头经 `code.h` 包含，不进该表） |
| 全包类数 | P105 **82 个** = 66 + 16 个引擎类（`Ccode` + Knowledge/Store/Lexer/Parser/Semantic/IR/Gen/Proc/Verify/Debug/SelfGen/ActionGen/Repair/Scan/Optimize）；P106 R1 后 **83 个** | [code.h](../../src/code/code.h)；[100-p103-freeze.md:177](100-p103-freeze.md) |
| 旧审计口径 | 文档 01 记"66 个词条类，只有 `my_init`" | [01-audit-and-vision.md:25-34](01-audit-and-vision.md) |
| 动作 | 初稿 **19 条**（`create_h/create_c/create_func` + 16 条 intel 动作；`set_package` 无表行）+ 全 0 锚点，`CODE_ACTION_COUNT`=20；**R1 接线后 20 条**（+`vcs = BIT20`，`actions.kdb` 20 行，锚点后 `CODE_ACTION_COUNT`=21） | [code_action.h:13-35](../../src/code/code_action.h)、[code_action.i:6-47](../../src/code/code_action.i) |

> **口径校正**：任务书写的"~120 个 `Ccode_<verb>` 壳类"与实测不符；本文按实测 **64 个空壳**
> 建矩阵（另 2 个 `Ccode_*` 是动作类与 AST worker）。若"120"来自"含 66 头文件 + 动作表 +
> 生成物"的宽口径，请以本文实测为准；差异已在本表登记，未改任何历史文档。

### 2.2 现状与优先级定义

| 现状 | 含义 |
| --- | --- |
| **壳** | 64 个空壳类之一：类存在、可 `Object` 注册，但**没有方法、没有 action、没有 CLI 入口**；复用方式=Ccode_vcs 实现命令，壳作为语义单元/未来入口 |
| **部分** | code 包或 file/math 包已有可复用实现（worker/API），但**不是 git 语义**（如 SHA-256、目录遍历、AST 树） |
| **缺失** | 无类、无 action、无实现，纯新增 |

| 优先级 | 含义（按 03 §2.3 依据：依赖自底向上，不是受欢迎程度） |
| --- | --- |
| **P0** | 对象库与最小闭环（init/hash-object/cat-file/rev-parse/status/add/commit/log），先能自用 |
| **P1** | 对象/索引/引用的**可构造面**：tree/commit 构造（write-tree/read-tree/commit-tree/update-index）、refs 操作（update-ref/symbolic-ref/for-each-ref/branch/tag）、工作区切换/还原（checkout/switch/reset/restore）、查看（diff/show/rev-list/ls-tree/ls-files） |
| **P2** | 历史编辑与维护（merge/stash/rm/mv/clean/archive/gc/reflog/describe/cherry-pick/rebase/bisect/worktree/apply/am/format-patch） |
| **P3** | 传输/网络（clone/remote/fetch/pull/push/fetch-pack/send-pack/verify-pack）与只读分析（grep/blame），实现成本最高、可最后补 |

### 2.3 porcelain（37 条，按 03 §2.1 重排）

| git 命令 | `vcs` 子命令 | 最接近现有 class / action | 现状 | 复用方式（引擎落点 + 语义单元） | 优先级 |
| --- | --- | --- | --- | --- | --- |
| `init` | `init [dir]` | `Ccode_init`（壳） | 壳 | R1 `cmd_init`：建 `.code/{objects,refs/heads,HEAD,index}`；壳作语义单元 | P0 |
| `add` | `add <path>...` | `Ccode_add`（壳） | 壳 | R2 `cmd_add`：blob 落库 + 写 index（L2 v2 codec + `index.lock`）；复用 `CfileHash`/`Csha` | P0 |
| `status` | `status [--short]` | 无；最近 action `tree`（AST 统计）/`scan`（目录统计） | 缺失 | R1 `cmd_status`（工作区 vs index 两态）；R3 才做三态 XY（HEAD↔index↔worktree） | P0 |
| `commit` | `commit -m <msg>` | `Ccode_commit`（壳）；action `store`（写库）概念近 | 壳 | R2 `cmd_commit`：write-tree + commit 对象 + ref 原子前移；`--ast` 可选附带 AST 快照 | P0 |
| `log` | `log [--oneline]` | 无 | 缺失 | R2 `cmd_log`：commit 父链回溯、作者/时间/消息；R3 扩到 rev-list | P0 |
| `diff` | `diff [--staged] [<rev>]` | `Ccode_diff`（壳） | 壳 | R3：文本 diff 复用 `Cfile::different`；语义 diff 用 `Ccode_tree` JSON | P1 |
| `branch` | `branch [list\|create\|delete]` | 无 | 缺失 | R4：`refs/heads/*` 增删列（引用层，lock+CAS） | P1 |
| `tag` | `tag [list\|create\|delete]` | `Ccode_tag`（壳） | 壳 | R4：`refs/tags/*`；轻量 + 附注 tag 对象；壳作语义单元 | P1 |
| `checkout` | `checkout <rev> [-- path]` | 无 | 缺失 | R4：tree→index→工作区原子写（`Cfile::f_write_atomic`）；HEAD 移/符号引用改 | P1 |
| `switch` | `switch <branch>` | `Ccode_select`（壳） | 壳 | R4：改 HEAD 符号引用（与 `checkout -b` 区分） | P1 |
| `merge` | `merge <rev>` | `Ccode_merge`（壳） | 壳 | R5：3-way merge-base + blob 比较 + 冲突 stage 1/2/3 + 标记 | P2 |
| `reset` | `reset [--soft\|--mixed\|--hard]` | 无 | 缺失 | R4：HEAD/index/工作区三档复位 | P1 |
| `restore` | `restore <path>...` | 无 | 缺失 | R4：从 index 或 HEAD 取 blob 覆盖工作区 | P1 |
| `stash` | `stash [push\|pop\|list]` | 无 | 缺失 | R8：`refs/stash` + 工作区回退/恢复 | P2 |
| `remote` | `remote [add\|remove\|-v]` | 无 | 缺失 | R6：`.code/config` 的 `remote.<name>.url` 键值 | P3 |
| `fetch` | `fetch <remote>` | `Ccode_fetch`（壳） | 壳 | R6：远端 objects/refs 增量复制（本地路径协议） | P3 |
| `pull` | `pull <remote> <branch>` | `Ccode_pull`（壳） | 壳 | R6：fetch + fast-forward 合并 | P3 |
| `push` | `push <remote> <branch>` | `Ccode_push`（壳） | 壳 | R6：ref+object 复制到远端 `.code`；非 ff 拒绝 | P3 |
| `clone` | `clone <url> [dir]` | `Ccode_clone`（壳） | 壳 | R6：init + fetch + checkout 三合一 | P3 |
| `show` | `show <rev>` | 无 | 缺失 | R4 `cmd_show` = cat-file commit + tree 列表 + diff | P1 |
| `blame` | `blame <file>` | 无 | 缺失 | R7：反向 log + 行级 diff 归属（复用 diff 内核） | P3 |
| `grep` | `grep <pattern> [--kind]` | `Ccode_find`（壳）；action `scan` | 部分 | R7：`CfileText::grep` 文本匹配 + `CcodeLexer` 词法过滤；`scan` 已能列文件/统计 | P3 |
| `ls-files` | `ls-files [--stage]` | `Ccode_file`（壳）；action `scan` | 部分 | R2：读 index 列已跟踪文件（含 mode/stage）；`CcodeScan` 列目录供对照 | P1 |
| `rm` | `rm <path>...` | `Ccode_remove`（壳） | 壳 | R5：index 删 + 工作区删（`Cfile::rm`） | P2 |
| `mv` | `mv <old> <new>` | `Ccode_move`（壳） | 壳 | R5：`Cfile::rn` + index 换路径 | P2 |
| `clean` | `clean [-n]` | `Ccode_delete`（壳） | 壳 | R5：未跟踪文件删除（先 dry-run）；壳作语义单元 | P2 |
| `archive` | `archive <rev> [out_dir]` | 无 | 缺失 | R7：tree 遍历 + 目录副本 + 清单（无压缩、无第三方库） | P2 |
| `gc` | `gc` | 无 | 缺失 | R7：不可达对象清理 + `count-objects` 统计（**不 repack**，packfile 推迟） | P2 |
| `reflog` | `reflog [show]` | 无 | 缺失 | R7：`.code/logs/HEAD` 追加（`old new committer-ident[TAB msg]`，见 §9.3.5） | P2 |
| `describe` | `describe [--tags] <rev>` | 无 | 缺失 | R8：最近可达 tag 距离（`<tag>-N-g<sha>`）；依赖 tag/rev-list | P2 |
| `cherry-pick` | `cherry-pick <rev>...` | 无（`Ccode_revert` 壳为反向语义） | 缺失 | R8：单提交重放 + `CHERRY_PICK_HEAD` 中间态 | P2 |
| `rebase` | `rebase <upstream>` | 无 | 缺失 | R8：commit 重放（无冲突快路径优先），冲突中间态 | P2 |
| `bisect` | `bisect start\|good\|bad\|run` | 无 | 缺失 | R8：二分 + `refs/bisect/*`；`run` 脚本退出码 125=skip 约定 | P2 |
| `worktree` | `worktree add\|list\|remove` | 无 | 缺失 | R8：`.code/worktrees/` 登记；同一分支不可双检出 | P2 |
| `apply` | `apply <patch>` | `Ccode_patch`（壳） | 壳 | R8：补丁文本解析/匹配/写入（复用 file 包文本能力） | P2 |
| `am` | `am <patch>` | `Ccode_patch`（壳） | 壳 | R8：apply + commit（消息从补丁头） | P2 |
| `format-patch` | `format-patch <range>` | `Ccode_patch`（壳） | 壳 | R8：commit→补丁文本（与 `apply` 互逆） | P2 |

### 2.4 plumbing（15 条，按 03 §2.2 重排）

| git 命令 | `vcs` 子命令 | 最接近现有 class / action | 现状 | 复用方式（引擎落点 + 语义单元） | 优先级 |
| --- | --- | --- | --- | --- | --- |
| `hash-object` | `hash-object [-w] <file>` | `Ccode_checksum`（壳）；file 包 `CfileHash::sha256_hex` | 部分 | R1 `cmd_hash_object`：`"blob <size>\0"+内容` 的 SHA-256；R2 改内存版 `Csha`（不再落临时文件） | P0 |
| `cat-file` | `cat-file -t\|-s\|-p <sha>` | `Ccode_file`（壳）；`Cfile::f_read/cat` | 部分 | R1 `cmd_cat_file`：读 `.code/objects/xx/rest` 并校验头；R2 扩 tree/commit/tag | P0 |
| `rev-parse` | `rev-parse <rev>` | 无 | 缺失 | R1 `cmd_rev_parse`：`HEAD`/`refs/heads/<name>`/64 hex（R1 不支持短名/tag/`^~`）；R3 加短前缀 | P0 |
| `rev-list` | `rev-list <rev>` | 无 | 缺失 | R3：`log` 的计算内核（父链/拓扑序/`--count`） | P1 |
| `ls-tree` | `ls-tree <rev> [path]` | `Ccode_tree`（worker）+ action `tree` | 部分 | R2：目录树对象；**注意命名冲突**：`Ccode_tree` 是 AST 树，git tree 是目录快照，输出前缀用 `vcs_tree=` 区分 | P1 |
| `update-index` | `update-index <path>` | 无 | 缺失 | R2：index 写入底层（`add` 的 plumbing 面；`--cacheinfo` 供 oracle 拼 index） | P1 |
| `write-tree` | `write-tree` | `Ccode_tree`（worker，不能直接用） | 缺失 | R2 `cmd_write_tree`：index→tree（递归 hash 子项）；空树 oid 现算不硬编码 | P1 |
| `read-tree` | `read-tree <rev>` | 无 | 缺失 | R4：tree→index（checkout 内核）；R2 先做 tree 解析 | P1 |
| `commit-tree` | `commit-tree <tree>` | `Ccode_commit`（壳） | 壳 | R2：commit 对象构造底层（每父一行、字段顺序固定，§9.3.3）；壳作语义单元 | P1 |
| `update-ref` | `update-ref <ref> <sha>` | 无 | 缺失 | R2：ref 原子写（`<ref>.lock` + old 值 CAS + rename；见 §9.3.4） | P1 |
| `symbolic-ref` | `symbolic-ref [ref]` | 无 | 缺失 | R4：HEAD 读写（R1 已只读解析 `ref: refs/...`） | P1 |
| `for-each-ref` | `for-each-ref` | 无 | 缺失 | R4：ref 遍历（branch/tag 列表面，`%(refname)` 等） | P1 |
| `verify-pack` | — | 无 | 缺失 | **P3 占位/不做**：packfile 推迟（§9.3.9），仅文档声明不支持 | P3 |
| `fetch-pack` | `fetch-pack <repo>` | `Ccode_fetch`（壳） | 缺失 | R6：本地路径协议的拉取数据面（协议文本不解析，以 refs 实际状态为准） | P3 |
| `send-pack` | `send-pack <remote>` | `Ccode_push`（壳） | 壳 | R6：push 的数据面（本地路径协议；非 ff 拒绝） | P3 |

### 2.5 矩阵统计（按 52 条重算）

| 维度 | 数值 | 明细 |
| --- | --- | --- |
| git 命令总数 | **52** | porcelain 37 + plumbing 15 |
| 现有匹配：壳 | **19** | porcelain 17 + plumbing 2（`commit-tree`、`send-pack`） |
| 现有匹配：部分 | **5** | plumbing：`hash-object`/`cat-file`/`ls-tree`；porcelain：`grep`/`ls-files` |
| 完全缺失 | **28** | porcelain 18 + plumbing 10 |
| 优先级分布 | **P0 8 / P1 18 / P2 16 / P3 10** | 见两表合计（8+18+16+10=52） |
| 首轮（R1）已实现 | **6**（含 help） | `init/hash-object/cat-file/rev-parse/status/help`（P0 的 5/8） |
| P0 剩余待实现 | **3** | `add`、`commit`、`log`（均在 R2/P107） |

**P0 清单（8 条，含 R1 已落地 5 条）**：

```text
init            R1 已实现   .code/ 仓库骨架 + HEAD + 空 index
hash-object     R1 已实现   blob 对象名（SHA-256，64 hex）
cat-file        R1 已实现   -t 类型 / -p 内容
rev-parse       R1 已实现   HEAD / refs/heads/<name> / 64 hex
status          R1 已实现   工作区 vs index（untracked/modified；R3 扩三态）
add             R2 待实现   写 index（L2 v2 codec + index.lock）
commit          R2 待实现   tree + commit 对象、ref 原子前移（HEAD deref）
log             R2 待实现   父链历史查询
```

### 2.6 扩展观察项（不在 03 的 52 条矩阵内，保留备查）

> 初稿 76 条矩阵中的以下 **30 条**不在 `03-commands.md` 的 52 条范围内：本文不为其分配
> P0–P3 主矩阵优先级，也不进入 R1–R8 验收；仅作为长尾/后续单独立项时的线索保留。
> 与旧矩阵的完整差异（移出/新增/改列/优先级变更）见 §9.2。

| 类别 | 命令 | 处理 |
| --- | --- | --- |
| 明确不做 | `send-email` | out of scope（不发邮件），仅在 help 中标注 not implemented |
| pack 族（随 packfile 推迟） | `pack-objects` `unpack-objects` | P3 占位/不做（§9.3.9）；`verify-pack` 已在 52 条矩阵中 |
| 扩展观察（03 未覆盖，单独立项再研究） | `fork` `config` `show-ref` `diff-files` `diff-index` `diff-tree` `mktree` `merge-base` `merge-file` `merge-tree` `mktag` `verify-tag` `fsck` `prune` `count-objects` `ls-remote` `fast-import` `receive-pack` `stripspace` `replace` `var` | 不占本轮矩阵；其中 `show-ref`/`diff-*`/`merge-*` 在 R3–R5 需要时以内部函数而非 `vcs` 子命令提供 |
| 协作/长尾（可作 P3 后再议） | `notes` `range-diff` `submodule` `sparse-checkout` `bundle` `request-pull` | 不占本轮矩阵；`request-pull` 只生成文本不发送 |


## 3. 差距分析

### 3.1 git 的四类对象 vs code 包现状

| 对象 | git 语义 | code 包现状 | 差距/设计 |
| --- | --- | --- | --- |
| blob | 文件内容（+ `blob <size>\0` 头） | R1 已建：`"blob <size>\0"+payload`，SHA-256 存储 | 已追平（不含压缩/SHA-1） |
| tree | 目录快照：`mode name\0<20B>` 列表 | **无**；`Ccode_tree` 是 AST 树（语言语义），不是目录树 | R3 新增目录树对象；文档/输出必须区分二者（§2.4 `ls-tree` 行） |
| commit | tree+parent+author+committer+message | 只有 `Ccode_commit` 空壳 | R3 新增 commit 对象（含可选 `ast <sha>` 语义扩展） |
| tag | 轻量 ref / 附注 tag 对象 | 只有 `Ccode_tag` 空壳 | R7：轻量+附注两种 |

### 3.2 refs / HEAD

- git：`refs/heads/*`、`refs/tags/*`、`refs/remotes/*`、`HEAD` 符号引用、`packed-refs` 打包。
- code 包：**无引用概念**（空壳 `Ccode_select` 等只是词条）。
- R1 已建：`.code/HEAD` 内容 `ref: refs/heads/master\n`；`refs/heads/<name>` 为一行 64 hex 文本；
  `resolve_rev` 支持 `HEAD`/`refs/...`/HEAD 短名/64 hex，**不支持短 hash、`^`、`~`、tag 回退**。
- 缺：ref 写入原子性（**R2 起 lock+CAS+rename**，§9.3.4）、packed-refs（推迟）、`refs/remotes`（R6）。

### 3.3 index（暂存区）

> **校正（§9.3.2）**：git index v2 不是"文本行 + 可加列"，而是 `DIRC` 二进制：固定头（stat 字段）
> + raw oid + flags + NUL 结尾 path + 8 字节对齐 + 扩展 + 尾部哈希；**排序是路径全串 memcmp**
> （无目录虚拟 `/`）。L1 文本 index 只保留为 `--debug-index`，R2 起计划切 L2 v2（stat 可全零、
> mode 必须合法）。

- git：二进制 index v2，含 stat cache（mtime/size/mode/ino）→ status 快、可检测竞态。
- code 包：**无暂存区**；R1 只有 `.code/index` 文本行 `<sha256> <path>`，**只读**（`load_index`），
  写入口在 R2。因此 R1 的 `status` 把工作区文件报 `??`/`M` 两态（无 HEAD 侧）。
- 缺：写 index、mode、stat cache、rename 检测、冲突态（R5 后再议）。
- 并发：R2 起 index 写入用 `index.lock`（独占创建）+ rename，失败清理（`AGENTS.md` §6 规则）。

### 3.4 reflog

> **校正（§9.3.5）**：行格式是 `<old-hex> SP <new-hex> SP <committer-ident>[TAB <message>] LF`，
> 不是 `old new author ts msg`；存 `logs/HEAD` 与 `logs/refs/heads/*`，append-only。

- git：`logs/HEAD`、`logs/refs/heads/*`，每次 ref 更新追加 `old new committer-ident[TAB msg]`。
- code 包：**无**。R7 新增 `.code/logs/HEAD` 追加写；R1/R2 不写 reflog（R2 起原子写 ref 时预留钩子）。

### 3.5 packfile

- git：pack + idx，对象 delta 压缩，`.git/objects/pack/*.pack`；`gc/repack/prune-packed` 维护。
- code 包：**无**，且**推迟不做**（loose-only）：验证壳不链接 zlib、无第三方库、对象单文件更可读可调试。
- 代价：小仓库可接受（每个对象一个文件，目录按前 2 位分桶）；大仓库磁盘/句柄压力需实测。
- 因此 `verify-pack` 在 52 条矩阵中为 **P3 占位**；`pack-objects/unpack-objects` 移入 §2.6 扩展观察项。

> **校正（§9.3.9）**：不能读 `git clone` 下来的 **packed 仓库**（clone 默认 packed）；`cat-file`/`fsck`
> 找不到对象时应提示"可能是 packed object，先 `git unpack-objects`"；oracle 用新 init 仓库。

### 3.6 zlib

> **校正（§9.3.7）**：可"不引入 zlib 库"但仍让 git 读——**stored-block 方案**：zlib 头 `78 01` +
> deflate stored block（BFINAL/BTYPE=00 + LEN/NLEN + 原文，单块 ≤65535）+ adler32，约 40–60 行，
> 本机 git 2.45 已实测可读。默认 raw，`object_storage=stored-zlib` 时套外壳。

- git 对象经 zlib deflate 后落盘；code 包 R1 明确"**不压缩**"（[code_vcs.h:18](../../src/code/code_vcs.h)）。
- 验证构建 `build.ps1` 只编 `src/{memory,file,code}` 与 stub，无 zlib 依赖；**不需要链 zlib**，
  stored-block 外壳是纯 C 字节拼接（见 §9.3.7），R2 可作为可选写出。

### 3.7 SHA-1 vs SHA-256

> **校正（§9.3.8）**：SHA-1 从"非目标"改为"**回退项**"：默认 SHA-256，oid 宽度常量化
> （`VCS_OID_LEN`/`VCS_OID_HEX`），需要读默认 git 仓时新增 SHA-1（约 120 行或链系统库）。
> blob 在两种格式下内容相同，tree/commit/tag 因内嵌 oid 宽度不同而必然不同，不可跨格式复用。

- git 默认 SHA-1（40 hex），支持 `--object-format=sha256` 仓库（2.45 实测可用）。
- code 包**现成只有 SHA-256**：`CfileHash::sha256_hex`（[fileHash.h:14-16](../../src/file/fileHash.h)）、
  `n_sha::Csha` 的 `sha256_init/update/final` 流式 API（[sha.h:86-89](../../src/math/sha.h)）。
- **无 SHA-1 实现**：`src/instruction/SHA1MSG1` 等是 x86 指令类占位，不是哈希算法。
- 结论：对象名默认 **SHA-256 / 64 小写 hex**；对象格式自标识（`code-vcs/1`，§4.1）；
  默认**不能直接读 `.git`**，需要互读时按 §9.3.7/§9.3.8 开兼容模式。

### 3.8 工作区 / 暂存区 / 版本库三区模型

| 区 | git | code 包现状 | 设计落点 |
| --- | --- | --- | --- |
| 工作区 | 源文件树 | 已有（源码文件） | 复用（`Cfile`/`CfileDir`） |
| 暂存区 | index v2 | `.code/index` 文本（R1 只读） | R2 写入口 + v2 codec；R3 status 三态 |
| 版本库 | objects + refs | R1 objects/HEAD/空 refs | R2 tree/commit、R4 branch/tag |

### 3.9 其他差异（必须显式承认）

| 维度 | git | code 包（本设计） | 处理 |
| --- | --- | --- | --- |
| 行尾 | `core.autocrlf` 可转换 | **不转换**（按字节哈希） | 文档声明；跨平台换行差异会显示为 modified |
| 大小写 | Linux 敏感/Windows 不敏感 | 路径按原样存 index；Windows 上同名不同大小写会冲突 | R2 起检测重名（需实测确认） |
| 文件模式 | 100644/100755/120000/160000 | R1 无 mode（只有 blob） | tree 对象 R2 记 `100644`/`100755`；index mode 位域必须合法（§9.3.2） |
| 符号链接/重解析点 | 支持 | R1 遍历**跳过**（[code_vcs.cpp:427-479](../../src/code/code_vcs.cpp)） | 明确不支持，错误/警告可读 |
| 忽略规则 | `.gitignore`/`.git/info/exclude` | 无（只跳过 `.code`） | R8 起再议 `check-ignore` + `.codeignore` |
| 权限/时间戳 | stat cache | R1 无 | R2 index v2 stat 可全零（每次全量 hash）；真实 stat 后续 |
| 对象上限 | 无硬限制 | **单文件 64 MiB**、路径 4096、深度 128（R1 常量） | 文档标注；目录 `add` 跳过超限文件并警告，显式 `add <file>` 报错（P172） |
| 并发 | lock/ref 事务 | R1 无 lock（临时文件+rename） | **R2** index/ref 用 `<file>.lock` 独占创建 + CAS + rename（§9.3.4） |

### 3.10 小结：code 包缺什么

1. **对象层**：blob 有了（R1）；tree/commit 在 R2、tag 在 R4；对象遍历/可达性分析 R7。
2. **引用层**：HEAD 只读解析；ref 写入/遍历/原子性 R2（lock+CAS+rename），远程 refs R6。
3. **索引层**：index 只有读（L1 文本）；写 + L2 v2 在 R2，三态在 R3，rename/冲突态 R5 起。
4. **差异/合并**：无可复用的 diff/merge 语义（`Ctext_line::diff` 是 file 包桩，未接入验证壳）。
5. **历史/审计**：R2 log；R3 rev-list；R7 blame/reflog。
6. **远程**：无 remote/config/传输；`Ccode_push/pull/fetch/clone` 只是空壳；R6 用本地路径协议。
7. **git 兼容**：默认 raw/SHA-256/loose-only；stored-zlib 与 SHA-1 为**可选回退**（§9.3.7/§9.3.8）；
   `Ccode_tree` 与 git tree 同名不同义。
8. **数据落库**：code 数据库（68 表）里没有版本/提交/对象模型（§4.6 的 P2 可选项）。
9. **格式细节**：tree 排序/index v2/commit 字段/refs 原子性/reflog 行格式**必须按 §9.3 一次做对**，
   否则对象 oid 与 oracle 全不匹配（初稿的文本 tree/文本 index/逗号 parent 均已废弃）。

## 4. 设计

### 4.1 总体分层与仓库布局

```text
<repo>/.code/
  HEAD                        "ref: refs/heads/master\n"（R1 已建）
  index                       L1 文本行 "<sha256> <path>"（R1 只读；R2 写）
                              → R2 计划升级 L2 git index v2（stat 可全零，§9.3.2）
  refs/heads/<name>           一行 64 hex（R1 已建目录；R2 原子写 lock+CAS+rename）
  refs/tags/<name>            轻量 tag：一行 64 hex（R4）
  objects/<sha[0:2]>/<sha[2:]>对象原文 "<type> <size>\0<payload>"（R1 已建；R2 可选 stored-zlib 外壳）
  logs/HEAD                   reflog 文本（R7）
  config                      key=value（R6；格式键 object_format/object_storage 可提前写）
```

- **自标识**：仓库格式版本 `code-vcs/1`，写入 `.code/config`（R6 前可只写在本文/帮助里）；
  摘要算法 `object_format=sha256|sha1`（默认 sha256）、存储 `object_storage=raw|stored-zlib`
  （默认 raw）。后续若改格式，`config` 值升级（见 §9.3.7/§9.3.8）。
- **分桶**：对象路径 `objects/ab/cdef...`（前 2 字符目录），避免单目录文件过多（SHA-1 时文件名 38 hex）。
- **原子写**：所有对象、ref、index 写入 = 同目录独占临时文件（`wbx`/`CREATE_NEW`/lock）→ 写全 →
  `fflush`/`fsync`/`fclose` 检查 → `rename`（Windows 用 `MoveFileEx(MOVEFILE_REPLACE_EXISTING)`）→
  失败清理（R1 `store_object` 已按此实现，[code_vcs.cpp:771-823](../../src/code/code_vcs.cpp)）。

### 4.2 对象格式

> **校正（§9.3.1/§9.3.3）**：初稿的"文本 tree/逗号 parent"与 git 字节格式冲突，已废弃；下表按 git
> 格式重写。tree/commit 的字节**就是对象 oid 的输入**，格式错则无法与 git oracle 对拍。

| 类型 | 格式（`payload` 前的头固定 `"<type> <decimal size>\0"`） | 轮次 |
| --- | --- | --- |
| blob | `blob <n>\0<raw bytes>` | R1 已实现 |
| tree | 二进制条目直接拼接：`<octal mode> SP <name> NUL <raw_oid>`；目录 mode=`40000`（5 位、无前导 0），文件 `100644`/`100755`，symlink `120000`，gitlink `160000`；name 为单段、不含 `/`；条目按 `base_name_compare` 排序 | R2 |
| commit | `tree <hex>\n` + `parent <hex>\n`×N（第 1 父=主线父，**顺序参与哈希**）+ `author <ident>\n` + `committer <ident>\n` + 可选 `encoding`/`gpgsig`（多行头续行 SP）+ 空行 + message；ident=`<name> <email> <unix-ts> <±HHMM>` | R2 |
| tag | `object <hex>\ntype <commit\|tree\|blob\|tag>\ntag <name>\ntagger <ident>\n\n<message>`（附注 tag；轻量 tag 只是 `refs/tags/<name>` 一行 hex） | R4 |

- **tree 条目无分隔符、无换行**；原始 tree 里目录 mode 是 5 位 `40000`，`cat-file -p`/`ls-tree` 的
  展示才是 `040000`（最高频实现坑）。条目之间不加任何文本包装。
- **排序**：`base_name_compare`——公共前缀 memcmp 后，短名到结尾时**目录虚拟补 `/`**（`46 '.' < 47 '/' < 48 '0'`），
  所以同层 `d.txt` → 目录 `d/` → `d0.txt`。**不要用 `std::sort` 默认字符串序**；index 用另一套
  排序（路径全串 memcmp），两套比较器分开实现（§9.3.1/§9.3.2）。
- **commit**：父每行一条，不得用 `parent a,b` 逗号合并；字段顺序固定为上表顺序；空 message 合法。
- **`ast` 扩展（§4.6）**：code 包自定义头——git 解析时会跳过未知头，但该行**参与 oid**；默认不写，
  `vcs commit --ast` 才写，且该 commit 的 oid 与 git 自然不同（oracle 对比需对去掉 `ast` 行后的
  内容另算，或改用 notes/消息尾注承载语义快照）。
- 空 blob/tree 合法；对象尺寸上限 R1 为 64 MiB（头部 64 字节内）；写对象先算 oid 再查重，
  同内容同文件（已存在即成功），落盘走临时文件+rename。

### 4.3 R1 已实现的接口（R1 实现轮落地的源码接口，本文只引用）

`Ccode_vcs`（[code_vcs.h:24-60](../../src/code/code_vcs.h)）：

| 方法 | 作用 | 证据 |
| --- | --- | --- |
| `run(std::vector<std::string> &args)` | 子命令分派；`0` 成功 / `1` 失败；同时写 `main_return_value` | [code_vcs.cpp:501-535](../../src/code/code_vcs.cpp) |
| `cmd_init [dir]` | 建骨架（幂等）；输出 `vcs_init=ok repo=<abs>` | [code_vcs.cpp:582-632](../../src/code/code_vcs.cpp) |
| `cmd_hash_object [-w] <file>` | blob 摘要；`-w` 落对象库；输出 `vcs_hash=ok sha256=.. stored=0\|1` | [code_vcs.cpp:848-906](../../src/code/code_vcs.cpp) |
| `cmd_cat_file -t\|-p <sha>` | `-t` 打 `vcs_type=..`；`-p` payload 到 stdout、元信息到 stderr | [code_vcs.cpp:908-975](../../src/code/code_vcs.cpp) |
| `cmd_rev_parse <rev>` | 解析 HEAD/refs/64 hex；输出 `vcs_rev=<sha>` | [code_vcs.cpp:1030-1054](../../src/code/code_vcs.cpp) |
| `cmd_status [--short]` | 工作区 vs index；`vcs_status=ok untracked=N modified=N` + `vcs_status_line <??\|M> <path>` | [code_vcs.cpp:1174-1206](../../src/code/code_vcs.cpp) |
| `cmd_help` | 内置帮助（不经数据驱动 help 文件） | [code_vcs.cpp:537-549](../../src/code/code_vcs.cpp) |

复用证据：blob 摘要调用 `CfileHash::sha256_hex`（[code_vcs.cpp:744](../../src/code/code_vcs.cpp)、
[fileHash.h:16](../../src/file/fileHash.h)）；目录遍历跳过符号链接/重解析点；错误统一
`vcs_error: ...` 到 stderr；跨平台 `#if WINDOWS_OS`。

**R1 边界**（必须如实标注）：只有 blob；无 tree/commit/tag；无 `add`；index 只读；ref 只读；
不支持短 hash/`^`/`~`/tag 回退；不支持忽略规则；无 reflog/lock/pack。

> **原型复核（§9.4）**：`Ccode_vcs` 保留为 P0 引擎骨架；3 处必改 = 对象写入支持 stored-zlib 可选 /
> index 计划 v2 / refs 原子写（lock+CAS+rename）；单文件 1221 行已超阈值，R2 前拆 9 个 worker。
> R1 接线后 `vcs` 已可由 `Ccode` 路由（动作表/动作数状态以 §7 回填为准）。

### 4.4 目标 API 扩展（按轮次，校正后）

```text
引用层  ref_read/ref_write/ref_list/head_symbolic/update_symref            R2 写 / R4 完整
对象层  build_tree/write_tree/read_tree/build_commit/parse_commit/build_tag  R2 / R4(tag)
索引层  index_load/index_save/index_add/index_remove/index_v2_codec           R2
历史层  commit_parents/log_walk/rev_list/show_commit/blame_lines              R2/R3/R4/R7
差异层  diff_blob/diff_tree/diff_worktree（文本 + AST）                        R3
合并层  merge_base/merge3（冲突标记 + index stage 1/2/3）                      R5
远程层  remote_add/list/fetch_refs/push_objects/copy_repo                      R6
维护层  fsck_objects/gc_objects/count_objects/reflog_append                    R7
长尾层  stash/apply/am/format-patch/describe/cherry-pick/rebase/bisect/worktree R8
```

### 4.5 CLI 接入：`action vcs = BIT20` + 子命令路由

**动作表 3 件套**（与 [DEVELOPER-GUIDE.md](DEVELOPER-GUIDE.md) §5.1 扩展配方一致）：

1. [code_action.h:13-34](../../src/code/code_action.h)：`enum class CodeAtcion` 追加
   `vcs = BIT20`（`BIT20` 宏已存在，[bits_def.h](../../src/bit/bits_def.h)）。
2. [code_action.i:6-47](../../src/code/code_action.i)：追加
   `#define CODE_VCS_HELP "vcs <subcommand> [args]"`
   与行 `{ (int)CodeAtcionClass::none, (ACTION_T)CodeAtcion::vcs, EatcionRelation::equal, nullptr, (char *)"vcs", (char *)CODE_VCS_HELP },`
   （放在 `tree_find` 后、全 0 锚点前）。动作行 19 → 20，`CODE_ACTION_COUNT`（含锚点）20 → **21**。
3. [code.h](../../src/code/code.h)/[code.cpp](../../src/code/code.cpp)：
   - `code.h`：`#include "code_vcs.h"`；`std::vector<std::string> vcs_args;`（唯一新增成员）；
     `int vcs_cmd();`
   - `code.cpp`：`code_is_intel_word` 白名单加 `"vcs"`；参数路由专用分支把 `argv[2..]`
     拷入 `vcs_args`（其余动作继续用 `s_source/s_kdb/s_mode/s_out` 槽）；
     `do_action` 加 `else if (this->action == (ACTION_T)CodeAtcion::vcs) this->set_main_ret(this->vcs_cmd());`；
     `vcs_cmd()` 内 `Ccode_vcs v; return v.run(this->vcs_args);`；
     命令后 `--help` 分支特殊处理（打印 `Ccode_vcs::cmd_help`，与 `tree` 的 `tree_help` 同构）。
   - 退出码沿用三态：`0` 成功、`1` 结果/失败（如未找到仓库、未知子命令）、`<0` 参数/IO 错误
     （harness 映射为非零）；**不复用摘要/字节数当状态码**（AGENTS.md §2.6）。

**子命令路由表**（`run()` 内 `if/else` 链；R1 已有 6 条，后续逐步加；轮次已按 §9.5 校正）：

| 层 | 子命令 | 轮次 |
| --- | --- | --- |
| 仓库 | `init` `help` | R1 ✅ |
| 对象 | `hash-object` `cat-file` `write-tree` `ls-tree` `commit-tree` `read-tree`（+mktag/verify-tag 由内部函数承担） | R1 ✅ / R2 / R4（tag 相关） |
| 引用 | `rev-parse` `update-ref` `symbolic-ref` `for-each-ref` `branch` `tag` `switch` | R1 ✅ / R2（写）/ R4 |
| 索引/工作区 | `status` `add` `ls-files` `update-index` `reset` `restore` `checkout` `rm` `mv` `clean` | R1 ✅ / R2 / R3（status 三态）/ R4 / R5 |
| 历史/差异 | `commit` `log` `rev-list` `show` `diff`（+diff-files/diff-index/diff-tree 内部） `blame` `reflog` `grep` | R2 / R3 / R4 / R7 |
| 合并/补丁 | `merge`（+merge-base/merge-file/merge-tree 内部） `stash` `apply` `am` `format-patch` | R5 / R8 |
| 远程 | `remote` `config` `fetch` `push` `pull` `clone`（+fetch-pack/send-pack 数据面） | R6 |
| 维护/扩展 | `archive` `gc` `count-objects` `fsck` `prune`（+§2.6 扩展观察项按需） | R7 / R8 |
| 长尾 (P2) | `rebase` `cherry-pick` `bisect` `describe` `worktree` `stash` | R8 |

> **校正**：上表原为 R1–R20 映射，已按 §9.5 的 R1–R8 重排；`show-ref`/`mktree`/`merge-*`/`diff-*`
> 等未列入 52 条矩阵的命令在 R3–R5 作为**内部函数**提供，不是 `vcs` 子命令承诺。

### 4.6 与现有 store/tree/opt/check/scan 的复用

| 场景 | 复用点 | 具体接法 |
| --- | --- | --- |
| `commit` 语义快照 | `Ccode_tree`（8 语言 AST 树） | `tree.build_file()` → `to_json()` → 作为 blob 存入对象库，commit 头加 `ast <sha256>`；git 侧忽略，code 侧 `vcs analyze <commit>` 可回放 |
| `commit` 统计入库 | `CcodeStore`（kdb/JSON/SQL 导出） | P2 可选：`vcs export-db` 把 commit/tree/blob 写进 code 数据库（新增 `code_v3_vcs.sql`，§4.6.1） |
| `diff` 语义增强 | `CcodeParser`/`CcodeOptimize` | 文本 diff 用 `Cfile::different`；AST diff = 两棵 `Ccode_tree` JSON 的节点级对比；`--opt` 时先跑 `CcodeOptimize` 归一化（常量折叠不影响语义 diff 噪声） |
| `grep` | `Ccode_lexer`/`CcodeScan` | 文本命中用 `CfileText::grep`；`--kind` 用词法 token 过滤（注释/字符串可选）；`scan` 的目录遍历可复用为文件枚举 |
| `fsck`/提交门禁 | `CcodeSemantic`（action `check`） | 对象库完整性之外，可选对工作区源文件跑 `check`，把语义错误作为提交前置门禁（默认关，`--check` 开） |
| `status`/`add` 遍历 | `CfileDir`/`CfilePath`/`CfileHash` | 目录遍历/路径规范化/摘要均有现成 API（[fileDir.h:14-18](../../src/file/fileDir.h)、[filePath.h:14-20](../../src/file/filePath.h)、[fileHash.h:16](../../src/file/fileHash.h)） |
| 原子写/读 | `Cfile::f_write_atomic`/`f_read` | 对象/ref/index 临时文件+rename；读取带尺寸上限 |

#### 4.6.1 SQL 落库（P2 可选，不在 P0/P1 验收内）

若要把版本历史纳入 `code` 数据库：新增 `doc/code-database/code_v3_vcs.sql`（沿用 `code_v3_*`
模式：`schema_meta` 升级行 + 表 + 种子），建议 4 表：
`vcs_repository`、`vcs_object`（sha256/type/size/path）、`vcs_commit`（tree/parent/message/time）、
`vcs_ref`（name/type/sha/updated_at）。与 `code_tree_node` 通过 commit 的 `ast` blob 哈希关联，
**不复制 AST 节点**（避免双写）。此文件 P2 再立，本文不预生成 DDL。

### 4.7 输出与退出码约定

> **校正（§9.3.6）**：git 的稳定退出码是 0/1/128/129（+ remote 2/3、bisect run 125）；我们内部三态
> （`<0` 失败 / `0` 成功 / `>0` 结果），CLI 对外只承诺 **0/1**（不采用 128/129），映射见下表。

| 输出 | 约定 |
| --- | --- |
| 成功摘要 | `vcs_<cmd>=ok ...`（如 `vcs_init=ok`、`vcs_hash=ok`、`vcs_status=ok`） |
| 明细行 | `vcs_<noun>_line <code> <path>`（如 `vcs_status_line M a.cpp`） |
| 错误 | stderr `vcs_error: <msg>`；用法错误 `vcs_error: usage: ...`；警告 `vcs_warn: <msg>` |
| 退出码 | `0` 成功（含"负结果"如无差异/无匹配，默认仍 0）；`1` 失败/负结果（未找到仓库、未知子命令、对象损坏、`--exit-code` 下有差异）；`<0` 内部参数/IO，CLI 映射非零 |
| 机器可读 | P2 加 `--json`；`--exit-code`/`-q` 才把负结果变成 1 |
| oracle | 只比"是否非 0 + 类别 + 输出集合"，**不比 fatal 文本**（locale/版本不稳定，03 §1.3） |

| git 退出码 | 含义 | 我们 CLI | 备注 |
| --- | --- | --- | --- |
| 0 | 成功/无事可做 | 0 | init 重入、push 已最新、stash 无改动都是 0 |
| 1 | 预期负结果或普通失败 | 1 | commit 无可提交、`cat-file -e` 不存在、diff/grep 负结果 |
| 2 / 3 | merge 内部失败 / remote 已存在等专用码 | 1 | 仅文本区分，不承诺专用码 |
| 128 | fatal（非仓库/未知修订/坏对象） | 1 | stderr `vcs_error:` 且 stdout 无结果 |
| 129 | usage（未知选项/参数错） | 1 | stderr `vcs_error: usage:` |
| 125 | bisect run 的 skip（脚本约定） | 1 | 仅 bisect 轮（R8）实现时遵循 |

### 4.8 安全与健壮性（对齐 AGENTS.md §6）

1. 路径：工作区路径 ≤ 4096；拒绝绝对路径/`..` 逃逸出仓库根（checkout/restore/archive 必须
   规范化为仓库相对路径后再拼接；R1 已有 `code_vcs_normalize`）。
2. 尺寸：单文件 ≤ 64 MiB（R1）；对象头 ≤ 64 字节；索引/ref 读取带上限（R1 `MAX_REF`）。
   超限时目录 `add` 跳过并输出 `file too large, skipped: <path>`（其余文件照常入索引），
   显式 `add <file>` 报 `file too large (max 64 MiB)` 并退出 1（P172）。
3. 写：同目录独占临时文件 + `fflush`/`fclose`/`rename` 全检查；失败清理；不 `system()/popen()`。
4. 读：`fwrite`/`fflush`/`fclose` 结果全检查；短读=错误（R1 `read_file` 已处理）。
5. 目录：深度上限 128；不跟随符号链接/重解析点（R1 已实现）。
6. 哈希：对象名长度/字符集校验（64 hex，R1 `code_vcs_is_sha`）；`cat-file` 前校验头尺寸一致。
7. 并发：**R2 起** index/ref 用独占 lock（`<file>.lock`，`O_CREAT|O_EXCL`/`CREATE_NEW`）；
   失败即报 `vcs_error: ... locked`，不自动重试；残留 `.lock` 的清理/超时策略后补（§9.3.4）。

### 4.9 与 git 的差异声明（写进 `vcs help`，避免误解）

1. 默认对象 **raw 存储 + SHA-256 + loose-only**，`.git` 与本 `.code` 默认互不识别；
   **需要互读**时走可选兼容模式：`object_storage=stored-zlib` + index v2 + `.git` 布局 +
   `object_format=sha1`（或 git `--object-format=sha256`），见 §9.3.7/§9.3.8。
2. 无 packfile（**不能读 packed 仓库**；`cat-file` 找不到对象时提示 `git unpack-objects`）；
   短 hash/`^~` 语法、网络协议、GPG 后续轮补。
3. `tree` 一词在 code 包有两种含义：`Ccode_tree`=AST，`vcs ls-tree`=目录快照；输出前缀区分。
4. 行尾不转换；符号链接/重解析点跳过；忽略规则 R8 后再议。
5. 退出码只承诺 **0/1**（不模仿 git 的 128/129，映射见 §4.7）。
6. commit 的 `ast` 扩展头会让 oid 偏离 git（默认不写，见 §9.3.3）。

## 5. 优先级排程（R1–R8，每轮一个可验证子任务 + oracle 对拍）

> 约束：每轮结束时仓库必须全绿（编译 0 warning + smoke 全过 + 静态门禁）；断言数只增不减；
> 每轮改动集合控制在 1–3 个文件，互相可回滚。**R 轮次按依赖排序**（对象/refs → 查看/切换 → 合并/远程/长尾）；
> `03-commands.md` 的 P0–P3 是成本/依赖分层，两者不完全同序（如 remote 族 P3 但排 R6、show P1 但排 R4），
> 差异已在 §9.5 登记。R1 = P106（引擎 + action 接入），R2 = P107（P0 补齐）。

| 轮 | 优先级（03） | 子任务（一个可验证动作） | 命令面 | 主要文件；oracle/验收（可粘贴） |
| --- | --- | --- | --- | --- |
| R1 = P106 | P0 | 对象库骨架：`init` + blob `hash-object/-w` + `cat-file` + `rev-parse` + `status`（+help）；**action 接入** | 5+help；动作 `vcs=BIT20` | `code_vcs.{h,cpp}`、`code_action.{h,i}`、`actions.kdb`、build 源列表；验收：`vcs_init=ok`、`vcs_hash=ok sha256=<64hex> stored=1`、`cat-file -p` 回读一致、`vcs_status=ok untracked=N`；门禁 action_diff 20/20/20、build/build_gen 0 warning、smoke ≥499 |
| R2 = P107 | P0 | **tree/commit 对象 + `add`/`commit`/`log` + refs 原子写**；index 计划 v2；stored-zlib 可选；worker 拆分 | add/commit/log + write-tree/commit-tree/ls-tree/update-index/ls-files/update-ref | `Ccode_vcs` 拆 repo/odb/refs/index/tree/commit/status/rev/util 9 个 worker；**oracle**：`git init --object-format=sha256` + `git hash-object -t tree/commit --stdin` 复算 oid 一致（向量见 §9.5.2：tree `371aac45…`、commit `5e9b7101…`）；`git cat-file -t/-p` 往返；两次 commit 幂等；ref 单行 |
| R3 | P1/P0 | **diff + status 三态**（HEAD↔index↔worktree）；`rev-list`；短前缀解析 | diff/status/rev-list | diff 复用 `Cfile::different` + AST diff；**oracle**：简单用例 `git status --porcelain` 集合对比（无 ignore/rename/冲突）；diff 行数/`--staged` 语义 |
| R4 | P1 | **branch/tag/checkout/show**（+switch/reset/restore、symbolic-ref/for-each-ref/read-tree） | 引用层 P1 全部 + 工作区切换/还原 | **oracle**：refs 文件内容/符号 HEAD 对比；checkout 后工作区逐字节；轻量/附注 tag `cat-file -t tag`；`show` 含 commit+tree+diff 段 |
| R5 | P2 | **merge**（3-way + 冲突 stage 1/2/3 + `<<<<<<<`）；rm/mv/clean 工作区联动 | merge/rm/mv/clean（内部 merge-base/merge-file/merge-tree） | **oracle**：无冲突自动 merge commit、冲突文件标记与 index stage（`git ls-files -u` 对照）；rm/mv 后 status |
| R6 | P3 | **remote/push/pull/clone/fetch**（本地路径协议）+ config | 远程族 5 条 + config | 无直接 git oracle（`.code` 非 git 仓库）：断言 A→B push 后 refs/objects 可见、clone 后 log 一致、非 ff 拒绝、`ls-remote` 列表 |
| R7 | P3/P2 | **history/blame/grep/reflog/gc**（+archive/count-objects/fsck/prune） | blame/grep/reflog/gc/archive | **oracle**：`git grep` 命中/无匹配（退出码 0/1 映射）、reflog 行格式对比（格式非内容）、fsck 对象完整性、gc 后计数下降 |
| R8 | P2/P3 | **长尾**：stash/apply/am/format-patch/describe/cherry-pick/rebase/bisect/worktree（+§2.6 扩展观察项按需） | 补丁族/历史编辑族/长尾 | 每命令至少一条正向断言 + 冲突路径明确失败；不做项在 help 标注 `not implemented`；pack 族保持占位 |

**每轮固定动作**：① 只改本轮最小文件集 → ② `build.ps1`/`build_gen.ps1` → ③ `smoke.ps1`（新增断言）
→ ④ 文档/数据同步（§6.4）→ ⑤ oracle 对拍（隔离环境见 §9.5.1；无 git 则 `oracle=skipped`，不算失败）
→ ⑥ commit（一行英文，AGENTS.md §7）→ ⑦ tag（Lead 决定）。

## 6. 每轮验收口径与 498→499 基线兼容

### 6.1 五道门禁（每轮必跑，全绿才算完成）

| 门禁 | 命令 | 期望 |
| --- | --- | --- |
| 编译 | `powershell -File ai/code-package/validation/build.ps1` | **0 error / 0 warning**；`[build] ok` |
| 生成表变体 | `powershell -File ai/code-package/validation/build_gen.ps1` | `[build_gen] ok`（动作表 20 条时 static_assert 全过） |
| 行为 | `powershell -File ai/code-package/validation/smoke.ps1` | **pass≥499 fail=0**（R1 起；只增不减） |
| 静态一致性 | `action_diff.py` / `doc_links_check.py` / `capability_check.py` / `help_text_check.py` | `actions=20 enum_bits=20 table_words=20`；links ok；capability 35；help 11 主题 ok |
| 工具总门 | `python ai/code-package/tools/tools_check.py` | `tools_check=ok checkers=16 failed=0 skipped=0`（不新增工具则 16 不变） |
| 其他 | `python ai/code-package/tools/test_kdb_sql_sync.py`（未改 SQL 可免） | 7/7 OK |
| 提交/推送/标签 | `git commit` 一行英文（`Add\|Update\|Fix` + 具体类/文件，≤72 字符，见 AGENTS.md §7）；`git push` 失败**最多重试 3 次**后停止并报告；`git tag code-package-pNN` | commit 格式合规；push 成功或明确报网络失败；tag 指向本轮 commit（由 Lead 执行，本文不 git） |

### 6.2 改动清单与断言影响矩阵（498 → ≥499）

> **状态（校正时）**：R1 接线已按本表落到工作区（`vcs = BIT20`、`actions.kdb` 20 行、`smoke.ps1`
> 新增 vcs 断言）。本文保留本表作为 R1 验收清单；实测数字（pass 数、`actiongen_actions=20`、
> capability 35）以 §7 由 Lead 回填为准。

| 文件 | 改动 | 影响既有断言 | 处理 |
| --- | --- | --- | --- |
| [code_action.h](../../src/code/code_action.h) | 枚举加 `vcs = BIT20` | 枚举位数 19→20 | `action_diff` 期望 20/20/20 |
| [code_action.i](../../src/code/code_action.i) | 加 HELP 宏 + 表行（锚点前） | 动作行 19→20；`CODE_ACTION_COUNT` 20→21 | 保持锚点全 0；`action_diff` 表词 19→20 |
| [code.h](../../src/code/code.h)/[code.cpp](../../src/code/code.cpp) | 白名单/参数路由/`do_action`/`vcs_cmd`/help 特例 | 无断言破坏（只新增命令） | `help` 输出仍走原路径；`vcs --help` 打印内置帮助 |
| `src/code/code_vcs.h/.cpp` | R1 已存在；后续轮扩展 | 需加入两个 build 脚本源列表 | `build.ps1`/`build_gen.ps1` 各加 1 行 |
| [actions.kdb](../../ai/code-package/validation/actions.kdb) | 加 `action vcs BIT20 "vcs <subcommand> [args]"` | 19→20 行；`actiongen` 输出变 `actiongen_actions=20` | **改 1 条旧断言**：`actiongen 19 actions` → `actiongen 20 actions`（smoke.ps1:265） |
| [smoke.ps1](../../ai/code-package/validation/smoke.ps1) | 新增 VCS 断言；旧 actiongen 断言改 20 | 498 → 498+N | R1 至少 +1（下 §6.3），N=1 时 **499** |
| [capability.json](../../ai/code-package/validation/capability.json) | 加 `vcs-object-store`（supported） | 34→35 | sample 复用 `samples/sample.cpp`；`smoke` 标签必须是 smoke.ps1 中出现的字符串（capability_check.py:47-50） |
| [build.ps1](../../ai/code-package/validation/build.ps1)/[build_gen.ps1](../../ai/code-package/validation/build_gen.ps1) | 源列表加 `code_vcs.cpp` | 无 | 不加则链接失败 |
| [Makefile](../../src/code/Makefile) | 无需改（`*.cpp` 通配） | 无 | POSIX 分支自动包含；`#if WINDOWS_OS` 已处理差异 |
| [all_h_include.h](../../src/all/all_h_include.h) | **无需改**（worker 头经 `code.h` 传递包含；与 `code_store.h` 同例） | 无 | 若未来要全局注册类再补 |
| `doc/code-database/*` | README/DEVELOPER-GUIDE/52-cli-cheatsheet 命令数 17→18、capability/断言数同步（§6.4） | `doc_links_check` 文件数 +1 | 本文由本角色加；其余由 Lead/实现轮同步 |

**最小 499 路径**（R1 建议）：

1. 改 `smoke.ps1:265` 的期望值 19→20（**不增行**，断言仍 1 条）。
2. 新增 1 条断言（任选其一，足以 498→499）：
   - `Check 'actiongen header BIT20' ($actHText -match 'vcs = BIT20') $actHText`，或
   - `Check 'vcs init ok' ($r.Code -eq 0 -and $r.Out -match 'vcs_init=ok repo=') $r.Out`，或
   - `Check 'vcs hash-object deterministic' (... 同一文件两次 sha256 相同 ...)`。
3. 若实现轮新增 N 条 VCS 断言，则目标 `pass=498+N`（本文按**至少 499** 记）。

### 6.3 R1 具体断言草案（供实现轮直接采用）

| 断言名 | 检查 | 期望输出片段 |
| --- | --- | --- |
| `vcs init ok` | `vcs init <tmp>` 退出 0 | `vcs_init=ok repo=` |
| `vcs hash deterministic` | 同文件两次 `hash-object` | 两个 `vcs_hash=ok sha256=` 值相同、64 hex |
| `vcs hash stored` | `hash-object -w` | `stored=1`；`.code/objects/xx/yyyy` 存在 |
| `vcs cat-file type` | `cat-file -t <sha>` | `vcs_type=blob` |
| `vcs cat-file payload` | `cat-file -p <sha>` 输出与源文件逐字节一致 | 无 `vcs_error`；stderr 含 `vcs_cat=ok` |
| `vcs rev-parse head` | `rev-parse HEAD`（HEAD 无提交时） | 退出 1 + `vcs_error: unknown revision`（负例）；有提交后 `vcs_rev=<sha>` |
| `vcs status untracked` | 空 index 的工作区 | `vcs_status=ok untracked=` ≥1；`vcs_status_line ?? <path>` |
| `vcs unknown subcommand` | `vcs nope` | 退出 1 + `vcs_error: unknown subcommand`（负例） |

### 6.4 文档与数据同步清单（每轮）

| 位置 | 同步内容 |
| --- | --- |
| 本文（`103`） | 轮次状态、P 级、实测断言数（§5 表 + §7） |
| [README.md](README.md) | 文档地图加 `103`；状态行 498→499、文档 01–102→01–103、capability 34→35、命令 17→18 |
| [DEVELOPER-GUIDE.md](DEVELOPER-GUIDE.md) | §3 命令表加 `vcs` 行（现为 17 条）；§6 门禁数字（现文 `498/498（pass=497）`、capability 32 为旧口径，本轮一并校正） |
| [52-cli-cheatsheet.md](52-cli-cheatsheet.md) | 增 `vcs` 速查段（init/hash-object/cat-file/rev-parse/status） |
| [39-p37-delivery-archive.md](39-p37-delivery-archive.md) | 交付总览追加 P106 行（Lead 维护） |
| `ai/kb/25-code-database-kb.md`、`ai/skills/iwant-code-database/SKILL.md` | 有 `vcs` 能力后补条目（可选） |
| [actions.kdb](../../ai/code-package/validation/actions.kdb) + [capability.json](../../ai/code-package/validation/capability.json) | 数据先行：动作/能力条目与代码同轮更新 |

### 6.5 回滚与降级

1. 每轮独立可回滚：动作行、smoke 断言、docs 三段分开提交内容；回滚动作行即回 19 条基线，
   但**不允许**让 `smoke` 出现 fail（回滚时同步回滚对应断言）。
2. `vcs` 命令失败不得影响其他 18 条命令：`run()` 只经 `vcs_cmd` 分支，未知子命令返回 1。
3. 对象库损坏：`cat-file`/`fsck` 报 `vcs_error` 且退出 1；不自动删除用户对象。
4. 构建脚本改动回滚：源列表加行可单独还原，`build_gen` static_assert 保证动作表/枚举不漂移。

### 6.6 需实测确认（本文未验证 / 不可只凭推理）

1. 498 基线在新构建 `code_cli.exe` 上复跑仍为 498（避免与 Lead/实现轮争用共享 exe；按冻结轮
   惯例由 Lead 在集成轮实测回填 §7）。
2. `actiongen` 对 20 条 spec 生成的 compat 表（static_assert BIT20）能通过 `build_gen.ps1`。
3. Windows 下 `.code` 目录名与大小写、重解析点跳过、`rename` 跨目录原子性（同卷）。
4. 64 MiB 上限与 `cat-file -p` 大对象内存占用（R1 全量读入内存，需实测阈值）。
5. 路径含非 ASCII 时的 `GetCurrentDirectoryA`/ANSI API 行为（AGENTS.md §8 已知限制：可能直接报错）。
6. `Cfile::f_write_atomic` 由真实 `file.cpp` 提供（`file.cpp:663`），但其"同目录临时文件+rename"
   在本次验证壳尚无 VCS 用例覆盖（R1 未用）→ 需实测确认。
7. **stored-zlib + SHA-256 组合**：04 只在 SHA-1 仓库验证 stored-block 对象可读；SHA-256 仓理论上同理，
   但需实测（R2 兼容模式决策前）。
8. **stat 全零 index 的副作用**：git 2.45 实测 `ls-files --stage`/`write-tree`/`status` 可用，但
   大仓库性能、是否回写 index/刷新 stat 需实测（§9.3.2）。
9. **`git commit` 无变化时的退出码**：文档/惯例为 1，04 未在 2.45 实测（我们映射为 1，见 §4.7）。
10. **Windows `MoveFileEx(MOVEFILE_REPLACE_EXISTING)`/`ReplaceFileW` 与 POSIX `rename` 的差异**：
    目标存在+只读+杀软占用等场景需专门用例（§9.3.4）。
11. **`Csha` 在 `Ccode_vcs` 内栈上构造的副作用**（`Object` 基类全局注册/统计）：R2 编码前小实验；
    不安全则退回 `CfileHash::sha256_hex` + 临时文件（P106 现状）。
12. **reflog 双写**：更新分支（经 HEAD）是否同时写 `logs/HEAD` 与 `logs/refs/heads/x`（经验是都写，
    需实测确认）；message 含换行/控制字符的折叠规则也需实测（§9.3.5）。
13. **packed 仓库探测/提示**：`cat-file` 找不到对象时如何区分"真不存在"与"在 pack 里"（需实测）；
    oracle 用新 init 仓库或 `git unpack-objects` 展开后的仓库（§9.3.9）。

## 7. 版本占位（Lead 回填）

| 项 | 值 |
| --- | --- |
| 轮次 | **P106**（git↔code 映射 + `Ccode_vcs` R1）；**2026-12-01 校正轮**（§9，依据 `ai/kb/git-research/01–04`） |
| 文档 | `doc/code-database/103-p106-git-vcs-map.md`（本文；编号 102→103、md 104→105） |
| 校正范围 | 命令矩阵 76→52（P0 8/P1 18/P2 16/P3 10）、9 项语义修正、原型 3 改 + worker 拆分、排程 R1–R20→R1–R8（§9） |
| 代码 | `src/code/code_vcs.h` / `code_vcs.cpp`（R1 已落地）；`code_action.h/.i`、`code.h/.cpp` 接线（实现轮） |
| 动作 | `vcs = BIT20`；动作行 19→**20**；`CODE_ACTION_COUNT` 20→**21** |
| 断言 | 498 → **499（最低）**；实现轮实测 `pass=______ fail=0` |
| capability | 34 → **35**（`vcs-object-store` supported） |
| 静态门禁 | `action_diff` 20/20/20、`doc_links` ok、`tools_check` 16 checkers ok |
| 构建 | `build.ps1` 0 warning / `build_gen.ps1` ok：`______`（Lead 实测填） |
| commit | `______`（一行英文，≤72 字符） |
| tag | `code-package-p106`（Lead 决定是否推送） |
| 实测时间/环境 | `______`（Windows + Zig clang + Python 3.12） |

## 8. 调研证据索引（只读，本文写作时实测）

> 行号快照：`code_vcs.cpp` 为 2026-12-01 00:07 的 R1 版本（1221 行）；实现轮若继续改该文件，
> 以**函数名**为准，本文 `doc_links` 只校验路径存在、不校验行号。其余文件行号按 P105 基线。
> **校正轮新增** `ai/kb/git-research/01–04` 四份研究作为证据源（下表末四行），研究结论以研究文档为准。

| 主题 | 证据 |
| --- | --- |
| 动作枚举/表/锚点 | [code_action.h:13-35](../../src/code/code_action.h)、[code_action.i:6-47](../../src/code/code_action.i)；`CODE_ACTION_COUNT` 在 [code_action.i:49](../../src/code/code_action.i) |
| 命令分派/帮助 | [code.cpp:236](../../src/code/code.cpp)（intel 白名单）、[:641-661](../../src/code/code.cpp)（do_action）、[:663-768](../../src/code/code.cpp)（deal_cmd）、[:866-928](../../src/code/code.cpp)（help） |
| 空壳类样例 | [code_add.cpp:1-31](../../src/code/code_add.cpp)、[code_init.h:7-14](../../src/code/code_init.h)、[code_commit.h:7-14](../../src/code/code_commit.h) |
| 类注册表 | [all_h_include.h](../../src/all/all_h_include.h)（67 条 `code\` 包含） |
| R1 引擎 | [code_vcs.h:24-60](../../src/code/code_vcs.h)、[code_vcs.cpp:501-535/582-632/848-975/1030-1206](../../src/code/code_vcs.cpp)（行号快照见 §8 表头说明） |
| SHA-256 复用 | [fileHash.h:14-16](../../src/file/fileHash.h)、[fileHash.cpp:153-179](../../src/file/fileHash.cpp)、[sha.h:86-89](../../src/math/sha.h) |
| 文件/路径/遍历复用 | [file.h:40-88](../../src/file/file.h)、[filePath.h:14-20](../../src/file/filePath.h)、[fileDir.h:14-18](../../src/file/fileDir.h)、[fileText.h:18-23](../../src/file/fileText.h) |
| AST/存储/优化复用 | [code_tree.h:39-69](../../src/code/code_tree.h)、[code_store.h:12-28](../../src/code/code_store.h)、[code_optimize.h:14-53](../../src/code/code_optimize.h)、[code_scan.h:12-44](../../src/code/code_scan.h) |
| 动作表自举/校验 | [code_actiongen.cpp:57-106](../../src/code/code_actiongen.cpp)（spec 解析）、[:252-297](../../src/code/code_actiongen.cpp)（compat static_assert） |
| 基线数字 | [100-p103-freeze.md:177-186](100-p103-freeze.md)、[102-p105-mysql-connected.md:181-182](102-p105-mysql-connected.md)；本机 `smoke.ps1` 498 个 `Check` |
| 动作/能力/工具数据 | [actions.kdb](../../ai/code-package/validation/actions.kdb)、[capability.json](../../ai/code-package/validation/capability.json)、[help_text.kdb](../../ai/code-package/validation/knowledge/help_text.kdb) |
| 门禁实现 | [build.ps1](../../ai/code-package/validation/build.ps1)、[build_gen.ps1](../../ai/code-package/validation/build_gen.ps1)、[smoke.ps1:265](../../ai/code-package/validation/smoke.ps1)（actiongen 19）、[:619-620](../../ai/code-package/validation/smoke.ps1)（doc links）、[:657-658](../../ai/code-package/validation/smoke.ps1)（capability） |
| 静态工具 | [action_diff.py:47-68](../../ai/code-package/tools/action_diff.py)、[capability_check.py:42-60](../../ai/code-package/tools/capability_check.py)、[doc_links_check.py:47-60](../../ai/code-package/tools/doc_links_check.py)、[help_text_check.py:17-18](../../ai/code-package/tools/help_text_check.py) |
| 文档旧口径 | [DEVELOPER-GUIDE.md:69](DEVELOPER-GUIDE.md)（17 条命令）、[:93](DEVELOPER-GUIDE.md)（capability 32）、[:139](DEVELOPER-GUIDE.md)（`498/498（pass=497）`） |
| 数据库设计 | [code_v2.sql:474-482](code_v2.sql)（`schema_meta v2`）、[code_v3_selfgen.sql:333-334](code_v3_selfgen.sql)（`schema_meta v3`） |
| git 研究对象/索引/引用格式 | [01-internals.md](../../ai/kb/git-research/01-internals.md)（四类对象字节、tree `base_name_compare`、index v2/v3/v4、refs/HEAD/reflog、pack/.idx） |
| git 源码数据流 | [02-source.md](../../ai/kb/git-research/02-source.md)（add/commit/write-tree/update-ref 事务、merge-ort、revision 遍历、70 文件覆盖） |
| git 命令语义/退出码 | [03-commands.md](../../ai/kb/git-research/03-commands.md)（52 命令矩阵、P0 八命令 129 条断言、0/1/128/129 模型） |
| git 最小实现与 oracle | [04-minimal-impl.md](../../ai/kb/git-research/04-minimal-impl.md)（stored-zlib、index v2 全零 stat、refs lock、测试向量、本机 git 2.45.2 实测） |

## 9. 研究校正（2026-12-01）

> **依据**：`ai/kb/git-research/` 四份研究 —— [01-internals.md](../../ai/kb/git-research/01-internals.md)
> （对象/索引/refs/pack 字节格式）、[02-source.md](../../ai/kb/git-research/02-source.md)（git 源码分层与数据流）、
> [03-commands.md](../../ai/kb/git-research/03-commands.md)（52 命令语义/退出码/边界）、
> [04-minimal-impl.md](../../ai/kb/git-research/04-minimal-impl.md)（最小实现/C++ 落地 + 本机
> `git 2.45.2.windows.1` 实测）。
> **本节是校正轮新增**：§0/§1/§2/§3/§4/§5/§6 中与本节冲突处，**以本节为准**（旧段落保留作历史对照，
> 相关小节已加"校正"指针）。
> **本章规模**：新增 **332 行**（校正轮实测：全文 606→1021 行）；修正条目 **35 条**（C-01…C-35，见 §9.6）；
> 命令矩阵 **52 条**（P0 8/P1 18/P2 16/P3 10）；排程 **R1–R8**（原 R1–R20）。

### 9.1 校正口径与证据级别

| 级别 | 含义 | 用法 |
| --- | --- | --- |
| 文档 | git 官方 man/format 文档（`gitformat-index`/`gitformat-pack`/`git-update-ref` 等） | 直接当规格 |
| 源码 | git/git master 快照（02/03 的 file:line） | 字节/语义细节的唯一权威 |
| 实测 | 本机 `git 2.45.2.windows.1`（04 §5 记录） | oracle 与边界确认 |
| 需实测 | 尚无直接证据 | 写进 §6.6/§9.7，实现前验证 |

- **oracle 只比"对象身份/内容/语义"**：`.code` 布局 git 打不开、raw 存储 git 读不了、默认 SHA-1 仓与
  我们的 SHA-256 oid 不同 → 只能比 blob/tree/commit 的对象身份与内容，**不比自定义输出文本/索引原始字节**。
- 关键 oracle 技巧：`git init --object-format=sha256` + `git hash-object -t tree|commit --stdin`
  可直接复算我们序列化的对象 oid（不要求共享存储格式，见 §9.5.1/§9.5.2）。

### 9.2 命令矩阵校正：52 命令 / 优先级重排

#### 9.2.1 总数与优先级（03 §2.3）

| 优先级 | 数量 | 命令 |
| --- | --- | --- |
| P0 | 8 | init、hash-object、cat-file、rev-parse、status、add、commit、log |
| P1 | 18 | diff、branch、tag、checkout、switch、reset、restore、show、ls-files、rev-list、ls-tree、update-index、write-tree、read-tree、commit-tree、update-ref、symbolic-ref、for-each-ref |
| P2 | 16 | merge、stash、rm、mv、clean、archive、gc、reflog、describe、cherry-pick、rebase、bisect、worktree、apply、am、format-patch |
| P3 | 10 | clone、remote、fetch、pull、push、fetch-pack、send-pack、verify-pack、grep、blame |
| 合计 | **52** | = 37 porcelain + 15 plumbing（8+18+16+10=52） |

#### 9.2.2 与旧 76 矩阵的差异

| 差异类 | 数量 | 明细 |
| --- | --- | --- |
| 移出主矩阵 | **30** | 旧 porcelain 9：`fork` `config` `notes` `range-diff` `submodule` `sparse-checkout` `bundle` `send-email` `request-pull`；旧 plumbing 21：`show-ref` `diff-files` `diff-index` `diff-tree` `mktree` `merge-base` `merge-file` `merge-tree` `mktag` `verify-tag` `fsck` `prune` `count-objects` `ls-remote` `fast-import` `receive-pack` `pack-objects` `unpack-objects` `stripspace` `replace` `var`（去向见 §2.6） |
| 新增（03 覆盖、旧矩阵未列） | **6** | `fetch-pack`（plumbing）；`describe` `cherry-pick` `rebase` `bisect` `worktree`（porcelain） |
| 改列 | **1** | `ls-files`：旧 plumbing → 新 porcelain（P1 不变） |
| 优先级变更（共有命令） | **12** | `rm` P1→P2、`mv` P1→P2、`remote` P2→P3、`fetch` P2→P3、`pull` P2→P3、`push` P2→P3、`clone` P2→P3、`blame` P2→P3、`grep` P2→P3、`read-tree` P2→P1、`commit-tree` P2→P1、`for-each-ref` P2→P1 |
| 计数自洽 | — | 旧 76 = 共有 46 + 移出 30；新 52 = 共有 46 + 新增 6；76−30+6=52 |

> 说明：`merge-base/merge-file/merge-tree`、`show-ref`、`diff-files/diff-index/diff-tree` 仍是 R3–R5 的
> **内部函数**（不作为 `vcs` 子命令承诺），移出主矩阵不等于"不实现"；`fsck/prune/count-objects`
> 在 R7 维护面按需实现。

### 9.3 关键语义修正（9 项）

#### 9.3.1 tree 对象：二进制条目 + `base_name_compare` 排序

- **旧口径（§4.2）**：文本逐行 `<mode> <sha256> <path>\n`，目录项按 path 字节序排序，path 可含 `/`。→ **废弃**。
- **新口径（01 §2.2、04 §2.4.4 实测）**：
  - 条目字节：`<octal mode> SP <name> NUL <raw_oid>`；条目之间**无分隔、无换行**；payload = 条目直接拼接；
  - mode：`40000`（目录，**5 位无前导 0**）/`100644`/`100755`/`120000`/`160000`；`cat-file -p`/`ls-tree`
    的展示才是 6 位 `040000`（最高频实现坑）；
  - name：单段路径分量，不含 `/`、不含 NUL；子目录递归为独立 tree 对象；
  - 排序 `base_name_compare`：公共前缀 memcmp（unsigned char、无 locale）后，短名到结尾时**目录虚拟补 `/`**
    （0x2f）、非目录补 `\0`；推论：`d.txt`(46) < 目录 `d/`(47) < `d0.txt`(48)；`foo`(blob) < `foo.txt`；
  - 同一 tree 内不得重名；**不要用 `std::sort` 默认字符串序**。
- **C++ 约束**：两套比较器分开（`tree_less` 带目录 `/` 规则；`index_less` 纯路径 memcmp，见 §9.3.2）；
  tree 写 = 收集 `(mode,name,raw_oid)` → 排序 → 拼字节 → 写 loose 对象得 oid。

#### 9.3.2 index：v2 最小布局（L1 文本仅调试）

- **旧口径（§3.3/§4.1）**：文本 `<sha256> <path>`，R2 写，stat cache 可加列。→ L1 文本保留为 `--debug-index`，
  **R2 起计划 L2 v2**。
- **新口径（01 §4、04 §3.5 实测）**：
  - 布局：`"DIRC"` + u32be version(2) + u32be entry_count + 条目 + 扩展（可 0 个）+ 尾部哈希；
  - 条目：10×u32 stat（ctime/mtime sec/ns、dev、ino、mode、uid、gid、size）+ oid(raw) + flags(u16) + path + NUL，
    **整条补到 8 的倍数**；固定头 SHA-1 **62 字节** / SHA-256 **74 字节**；
  - mode 位域：普通文件 `100644→0x81A4`、`100755→0x81ED`，symlink `0xA000`，gitlink `0xE000`；**mode 必须合法**；
  - **stat 可全零**：本机 git 2.45 实测 `ls-files --stage`/`write-tree`/`status --porcelain` 均接受
    （代价：每次 status 全量 hash）；**mode 写 0** 会触发 `BUG: read-cache.c:332: unsupported ce_mode: 0`（exit 3）；
  - 排序：路径**全串 memcmp**（`/` 是普通 0x2f，**无目录虚拟规则**），同名按 stage 升序（0 普通、1/2/3 冲突）；
  - 扩展（`TREE`/`REUC`/`UNTR`…）可全部不写；小写签名扩展必须理解否则拒绝（P3 再议）；
  - 写入：`index.lock`（`O_CREAT|O_EXCL`）→ 写 → fsync → rename → 清理。
- **计划**：R2 定义 `Ccode_vcs_index` codec（v2 编解码 + lock），R3 status 三态；L1 文本保留迁移期。

#### 9.3.3 commit：字段顺序与父顺序

- **旧口径（§4.2）**：`parent <sha>[,<sha>]` 逗号合并、`ast` 行插在 committer 后。→ **废弃**。
- **新口径（01 §2.3、02 §6.3）**：
  - `tree <hex>\n` + `parent <hex>\n`（**每父一行；第 1 父=主线父；父顺序参与哈希**，顺序不同=不同 commit）
    + `author <ident>\n` + `committer <ident>\n` + 可选 `encoding`/`gpgsig`/`mergetag`（多行头以 **SP 续行**）
    + 空行 + message；
  - ident = `<name> <email> <unix-ts> <±HHMM>`（秒级 Unix 时间 + 4 位时区；author/committer 可不同）；
  - 空 message 合法；message 可含任意字节（长度驱动，禁止当 C 字符串）；
  - `ast` 是 code 自定义头：git 解析会跳过未知头，但**该行参与 oid** → 默认不写，`--ast` 才写；
    此时同 tree/parent/author/message 的 commit oid 与 git 不同（oracle 需排除该行，或改用 notes/消息尾注）；
  - 写 commit 后**最后**用 ref 事务把 HEAD 解引用的分支前移（先对象后 ref，崩溃最坏留不可达对象）。

#### 9.3.4 refs：lock + rename + CAS（R2 起，不是 P2）

- **旧口径（§3.2/§4.1）**：ref 一行 64 hex，temp+rename，P2 加 lock。→ 加强为 **R2 必须 lock+CAS**。
- **新口径（01 §5.5、02 §5.3、04 §3.6）**：
  1. `lock = <ref>.lock`，`O_CREAT|O_EXCL`（Windows `CREATE_NEW`）创建；失败=并发，报 `vcs_error: ref locked: <ref>`；
  2. 读旧值做 **CAS**（old_oid 必须匹配；全 0 old 表示"必须不存在"）；
  3. 写 `oid + "\n"` → `fflush` → `fsync`/`_commit` → close；
  4. `rename(lock, ref)` 原子发布（POSIX 覆盖原子；Windows `MoveFileExW(..., MOVEFILE_REPLACE_EXISTING)`/`ReplaceFileW`）；
  5. 失败路径 unlink lock；reflog append 在 rename 前/后按实现顺序保证可回滚；
  6. **HEAD 是符号引用**：提交时解析 `ref: refs/heads/<b>` 后更新**分支 ref**，不直接写 HEAD（detached 才写 HEAD）；
  7. refname 校验：拒绝 `..` `~` `^` `:` `?` `*` `[` `\`、控制字符、`.lock` 结尾、空段、结尾 `/`；
  8. packed-refs/reftable **推迟**（loose-only）。
- **提交顺序**：先写 blob/tree/commit 对象，**最后**写 ref；避免"ref 指向不存在对象"。

#### 9.3.5 reflog 行格式

- **旧口径（§3.4）**：追加 `old new author ts msg`。→ **不准确**。
- **新口径（01 §5.4、02 §5.3）**：`logs/HEAD`、`logs/refs/heads/<name>`，每行
  `<old-hex> SP <new-hex> SP <committer-ident>[TAB <message>] LF`（注意是 **committer ident**，
  不是 author+ts 分列）；
  - append-only（`O_APPEND`）；写入条件 `core.logAllRefUpdates` / `update-ref --create-reflog`；
  - message 单行（换行/控制字符折叠规则需实测）；更新分支通常**同时**写 `logs/HEAD` 与
    `logs/refs/heads/x`（需实测确认）；
  - 轮次从旧 R16 提前到 **R7**；R2 原子写 ref 时预留 append 钩子。

#### 9.3.6 退出码模型：git 0/1/128/129 vs 我们 0/1

- **旧口径（§4.7）**：`0` 成功；`1` 结果/失败；`<0` 参数/IO（harness 非零）。→ 补**映射表**（见 §4.7）。
- **新口径（03 §0 第 1/8 条、§1.2）**：
  - git 稳定语义只有三类：`0` 成功；`1` 预期负结果**或**普通失败（diff/grep 无差异、commit 无可提交、
    `cat-file -e` 不存在、symbolic-ref 非符号引用…）；`128` die/fatal；`129` usage；另有少数专用码
    （remote 2/3、merge 内部 2、bisect run 125）；
  - **不存在"退出码即结果"**（diff/grep 的 1 是布尔负结果）；不能用退出码区分失败细节；
  - 我们内部三态（`<0`/`0`/`>0`）不变；CLI 对外 **0/1**：成功 0、失败/负结果 1
    （`vcs_error: usage:` 前缀区分参数错）；负结果命令默认 0 + 机器行，`--exit-code`/`-q` 时才返回 1；
  - oracle 只比"是否非 0 + 类别 + 输出集合"，**不比 fatal 文本**（locale/版本不稳定，03 §1.3）。

#### 9.3.7 zlib：stored-block 兼容方案（可选写出）

- **旧口径（§1.3/§3.6）**：不压缩、P3 前不引入 zlib、`.git` 不可读。→ **仍默认 raw，但提供中间方案**。
- **新口径（04 §3.2，实测有效）**：要让 git 读我们的对象，**不需要完整 deflate/zlib 库**：
  - zlib 头 `78 01`（FCHECK：`0x7801 % 31 == 0`）；
  - deflate **stored block**：`BFINAL(1bit)+BTYPE=00(2bit)` 补到字节边界 → 单字节 `0x01`（最后块）/`0x00`；
    随后 `LEN`（2 字节小端）、`NLEN = ~LEN`（小端）、原始字节；**单块 ≤65535**，超出分块，最后块 `BFINAL=1`；
  - 结尾 adler32（4 字节**大端**）：`a=1,b=0; for byte: a=(a+byte)%65521; b=(b+a)%65521; adler=(b<<16)|a`；
  - 实测：手工构造 25 字节 zlib 流写入 `.git/objects/`，`git cat-file -p/-t` 均成功；**raw 对象被 git 拒绝**
    （`inflate: data stream error (incorrect header check)`）；
  - 读侧自动探测：首字节 `78 01`/`78 9c` 按 zlib 解（需 inflate），否则按 raw；或由 config 的
    `object_storage` 决定；写侧 `object_storage=raw|stored-zlib` 选择，默认 raw；
  - **需实测**：SHA-256 仓 + stored-zlib 组合（04 §6.1）；读 git 生成对象需 inflate（puff.c/miniz 或系统
    zlib，P3 再议）；
  - 收益：git 可直接读我们写的 loose 对象（**不承诺整套 `.git` 互读**，index/refs 布局仍需对齐）。

#### 9.3.8 SHA-256 起步 + SHA-1 回退

- **旧口径（§1.3/§3.7）**："不做 SHA-1（非目标）"、对象名固定 SHA-256。→ **改为回退项**。
- **新口径（01 §3、04 §3.3）**：
  - 默认 **SHA-256**（仓库现成实现：`Csha`/`CfileHash`，无新算法）；`init --object-format=sha256|sha1`，默认 sha256；
  - **oid 宽度常量化**：`VCS_OID_LEN`（32/20）、`VCS_OID_HEX`（64/40）；所有引用字段（tree raw_oid、
    commit 的 `tree/parent` 行、index trailer、refs 文件、目录分片、状态比较）都按 config 推导，禁止硬编码 20/40；
  - SHA-1 回退：约 120 行（RFC 3174）或链 OpenSSL `SHA1()` / Windows CNG；仅当需要读默认 git 仓时启用；
    git 默认 SHA-1 仓仍可作 oracle；对象身份对拍用 `--object-format=sha256` 仓；
  - **跨格式不可复用**：blob 内容相同；tree/commit/tag 因内嵌 oid 宽度不同必然不同；SHA-1DC 碰撞检测语义不承诺。

#### 9.3.9 packfile：明确"推迟"（loose-only）

- **旧口径（§3.5）**：P3 占位、设计上不做。→ **措辞改为"推迟"**（保留未来只读 pack 的可能）。
- **新口径（04 §3.4）**：
  - P0–P2 只做 loose objects；不实现 pack/idx/delta；
  - **不能读 `git clone` 下来的 packed 仓库**（clone 默认 packed）：`cat-file`/`fsck` 找不到对象时提示
    "可能是 packed object，先 `git unpack-objects`"；oracle 用新 init 仓库或 unpack 后的仓库；
  - `gc` 只做不可达清理/`count-objects` 统计，**不 repack**；
  - `verify-pack` 保持 P3 占位（52 矩阵内）；`pack-objects`/`unpack-objects` 移入 §2.6 扩展观察项；
  - 未来只读 pack 的最低范围：`.idx` v2（fanout/排序 oid/CRC/偏移）+ pack 对象头 + delta 应用，单列里程碑。

### 9.4 `Ccode_vcs` 原型复核结论

#### 9.4.1 结论：保留作 P0 引擎骨架

`Ccode_vcs`（[code_vcs.h:24-60](../../src/code/code_vcs.h)、[code_vcs.cpp](../../src/code/code_vcs.cpp)）
**不重写**，保留为 P0 引擎骨架：

1. 六子命令端到端可用（R1 已落地）：`init`/`hash-object`/`cat-file`/`rev-parse`/`status`/`help`
   （[code_vcs.cpp:501-535](../../src/code/code_vcs.cpp) 分派）；
2. 仓库发现、路径归一化、Windows/POSIX 分支（`#if WINDOWS_OS`）、目录遍历跳过 reparse/symlink
   （[code_vcs.cpp:427-479](../../src/code/code_vcs.cpp)）、对象 temp+rename 原子写
   （[code_vcs.cpp:771-823](../../src/code/code_vcs.cpp)）、错误行 `vcs_error:`、`cat-file -p` 二进制
   stdout（[code_vcs.cpp:956-963](../../src/code/code_vcs.cpp)）都可复用；
3. `run()` 分派约定（0 成功 / 1 失败 + `main_return_value`）与 §4.7 映射一致。

#### 9.4.2 必须改的 3 处

| # | 现状（证据） | 改法（轮次） |
| --- | --- | --- |
| 1 | 对象写入只有 raw：`build_blob`（[code_vcs.cpp:684-699](../../src/code/code_vcs.cpp)）、`hash_blob`（[code_vcs.cpp:701-757](../../src/code/code_vcs.cpp)）、`store_object`（[code_vcs.cpp:771-823](../../src/code/code_vcs.cpp)）；`hash_blob` 还把信封写临时文件再 `CfileHash::sha256_hex`（[code_vcs.cpp:744](../../src/code/code_vcs.cpp)） | **对象写入支持 stored-zlib 可选**（§9.3.7）：hash 仍对未压缩信封算（内容寻址不变）；`object_storage=stored-zlib` 时套 `78 01 + stored block + adler32`；读侧自动探测；顺手把 hash 改内存 `Csha`（省 IO，大对象流式留口）——**R2** |
| 2 | index 只有文本读：`load_index`（[code_vcs.cpp:1056-1101](../../src/code/code_vcs.cpp)），无写入口；`walk_status`（[code_vcs.cpp:1103-1172](../../src/code/code_vcs.cpp)）只做 index×worktree 两态 | **index 计划 v2**（§9.3.2）：抽 `Ccode_vcs_index` codec（L1 文本保留 `--debug-index`，L2 v2 + `index.lock`）；`add` 写入；status 三态留 R3——**R2 起** |
| 3 | refs 只读：`resolve_rev`（[code_vcs.cpp:981-1028](../../src/code/code_vcs.cpp)）只解析；`cmd_init` 只写 HEAD 常量；无 lock/CAS/reflog | **refs 原子写**（§9.3.4）：抽 `Ccode_vcs_refs`：`read_ref`/`resolve`（symref 递归+深度上限）/`update(ref,old,new)`（lock+CAS+rename）/`update_symref`；提交顺序先对象后 ref；Windows rename 覆盖单独处理——**R2** |

#### 9.4.3 其他复核（不阻塞，R2/R3 处理）

1. status 只比 index vs 工作区，无 HEAD 侧 → R3 三态；
2. 无 tree/commit/tag、无身份/时间（author/committer）→ R2/R4；
3. `cat-file` 仅 blob、无 `-s`/`-e`/batch → R2 扩类型，选项按需；
4. `rev-parse` 不支持短前缀/`^`/`~`/tag 回退 → R3 短前缀，`^~` 与 tag 回退 R4；
5. `hash-object` 每次落临时文件（[code_vcs.cpp:701-757](../../src/code/code_vcs.cpp)）→ R2 内存哈希；
6. 无 `CODE_VCS_TEST` 测试 main 内容（只有空 guarded main，[code_vcs.cpp:1208-1221](../../src/code/code_vcs.cpp)）→ R2 补单测向量；
7. 64 MiB 单文件上限（[code_vcs.cpp:22](../../src/code/code_vcs.cpp)）与全量读入内存 → 大文件流式化后补。

#### 9.4.4 worker 拆分计划（R2 触发）

- 触发点：单文件 **1221 行**（>800 行阈值）且 `cmd_*` 6 个（=阈值）→ **R2 必须拆**。
- 拆 9 个 worker（均派生 `Object`、各自 `.h/.cpp`、**不实现 `deal_cmd`**、动作表仍只在 `Ccode`）：
  `Ccode_vcsRepo`（仓库发现/init/路径）、`Ccode_vcsOdb`（对象读写/哈希/压缩外壳）、
  `Ccode_vcsRefs`（refs/HEAD/reflog）、`Ccode_vcsIndex`（index L1/L2 codec + lock）、
  `Ccode_vcsTree`（tree 序列化/排序/解析）、`Ccode_vcsCommit`（commit 构建/解析/身份时间）、
  `Ccode_vcsStatus`（工作区遍历/XY）、`Ccode_vcsRev`（名称→oid/短前缀）、`Ccode_vcsUtil`（hex/原子写/路径校验）。
- `Ccode_vcs` 只保留 CLI 分发 + help；`Ccode` 持 `vcs_args` 并调用 `Ccode_vcs::run`；
  输出契约不变（`vcs_*=`/`vcs_error:`），拆分不改变任何断言。
- 动作表/枚举/`CODE_ACTION_COUNT` 只在 `Ccode`（唯一 `deal_cmd`），worker 拆分不影响 §6.2 数字。

### 9.5 排程修订（R1–R8，每轮验收 + oracle）

#### 9.5.1 通用 oracle 环境（每轮复用，04 §4.3/§4.6）

```powershell
$root = Join-Path $env:TEMP ('vcs-test-' + [guid]::NewGuid().ToString('N').Substring(0,8))
New-Item -ItemType Directory -Path $root | Out-Null
$env:GIT_CONFIG_GLOBAL = Join-Path $root 'gitconfig'      # 空文件即可
$env:GIT_CONFIG_SYSTEM = Join-Path $root 'gitsystemconfig'
git config --file $env:GIT_CONFIG_GLOBAL user.name 'Oracle'
git config --file $env:GIT_CONFIG_GLOBAL user.email 'oracle@example.com'
$env:GIT_AUTHOR_DATE    = '@1700000000 +0800'
$env:GIT_COMMITTER_DATE = '@1700000000 +0800'
# 每个 git 调用：-c core.autocrlf=false -c core.filemode=false -c init.defaultBranch=main --no-pager
```

- 有 git 才跑 oracle；无 git 输出 `oracle=skipped reason=git not found`（**skipped 不算失败**）；
  oracle 失败 = 测试失败，不允许静默跳过。
- 二进制重定向用 `cmd /c "git cat-file ... > out.bin"`；PowerShell 路径一律绝对；清理前先离开目录。
- 对象身份 oracle：`git init --object-format=sha256` + `git hash-object -t tree|commit --stdin`
  复算我们序列化的对象（SHA-1 仓会因 oid 宽度拒绝，见 04 §4.7 注）。

#### 9.5.2 已实测测试向量（写进单测常量，04 §4.7）

| 对象 | 内容/构造 | SHA-256 |
| --- | --- | --- |
| 空 blob | `"blob 0\0"` | `473a0f4c3be8a93681a267e3b1e9a7dcda1185436fe141f7749120a303721813` |
| `a.txt` blob | `"blob 6\0hello\n"` | `2cf8d83d9ee29543b34a87727421fdecb7e3f3a183d337639025de576db9ebb4` |
| tree（1 项 `100644 a.txt`） | `"100644 a.txt\0"` + raw32(blob)（45 字节） | `371aac45c3ba401d13c2ce98c9537b4e53c6049b950bf8a33cbc400712d9f4fa` |
| commit（首提交） | `tree <tree>\nauthor Oracle <oracle@example.com> 1700000000 +0800\ncommitter <同上>\n\nfirst commit\n` | `5e9b71010400c1dbb30a0e1045531046dbcd261278a0cb6fcc3e2e618d685a87` |

> 固定身份/时间后同输入两次 commit oid 相同（幂等测试基础）；空 blob 的 SHA-1 为
> `e69de29bb2d1d6434b8b29ae775ad8c2e48c5391`（git 固定值）。

#### 9.5.3 每轮子任务、验收与 oracle 对照（与 §5 一致）

| 轮 | 优先级 | 子任务 | 验收（可粘贴） | oracle 对照 |
| --- | --- | --- | --- | --- |
| R1 = P106 | P0 | 引擎 + action 接入 | `vcs_init=ok`；`vcs_hash=ok sha256=<64hex> stored=1`；`cat-file -p` 回读一致；`action_diff` 20/20/20；`build/build_gen` 0 warning；`smoke` ≥499 | 不需要（自定义 `.code`/SHA-256）；可选 git 只做 blob 身份对拍 |
| R2 = P107 | P0 | tree/commit + add/commit/log + refs 原子写 + index v2 计划 + stored-zlib 可选 + worker 拆分 | `vcs_commit=ok sha=<64hex> tree=<64hex>`；`rev-parse HEAD` 一致；`log --oneline` 链正确；两次 commit 幂等；ref 文件单行；`cat-file -p tree/commit` 往返 | sha256 仓 `hash-object -t tree/commit --stdin` oid 一致（§9.5.2 向量）；`git ls-files --stage`/`write-tree`（若开 v2）；`git cat-file -p` |
| R3 | P1/P0 | diff + status 三态 + rev-list | `vcs_status_line` 出现 `A`/`M`/`D`/`??`；diff 行数/`--staged` 区分；`rev-list --count` 正确 | `git status --porcelain` 集合对比（简单用例）；diff 行数；`git log --format=%H` 顺序 |
| R4 | P1 | branch/tag/checkout/show | 建/列/删分支；`switch` 后 HEAD 符号引用；checkout 后文件逐字节；轻量/附注 tag；show 三段 | refs 文件内容/`symbolic-ref` 输出；`git cat-file -t tag`；`git show` 段语义（不比文本） |
| R5 | P2 | merge + rm/mv/clean | 无冲突自动 merge commit；冲突文件含 `<<<<<<<` 且退出 1；rm/mv 后 status 正确 | 冲突 `git ls-files -u` stage 1/2/3；merge 结果 tree oid |
| R6 | P3 | remote/push/pull/clone/fetch | A→B push 后 refs/objects 可见；clone 后 log 一致；非 ff 拒绝；`ls-remote` 列表 | 无直接 oracle（`.code` 非 git repo）→ 状态断言 + 两侧仓库互检 |
| R7 | P3/P2 | blame/grep/reflog/gc + archive | blame 每行 commit 前缀；grep 命中/无匹配（0/1 映射）；reflog 行格式；gc 计数下降；fsck ok | `git grep` 退出码/命中集合；reflog 行格式（非内容）；`git fsck` 类别 |
| R8 | P2/P3 | 长尾（stash/apply/am/format-patch/describe/cherry-pick/rebase/bisect/worktree） | 每命令一条正向断言；冲突路径明确失败；不做项 help 标注 | `git format-patch` 文本互逆（apply）；`git cherry-pick`/`rebase` 冲突中间态语义 |

#### 9.5.4 与旧 R1–R20 的映射

| 旧轮次 | 旧内容 | 新轮次 |
| --- | --- | --- |
| R1 | 引擎骨架 5+help | R1 |
| R2/R3/R4 | index/add；tree/commit；log | R2（合并为 P0 一轮） |
| R5/R9 | diff；show | R3 / R4 |
| R6/R7/R8 | 引用写；tag；checkout | R4 |
| R10/R11 | rm/mv/clean；reset/restore | R5 / R4 |
| R12 | merge | R5 |
| R13/R17/R18/R19/R20 | stash；补丁族；rebase/cherry-pick；bisect/describe；长尾 | R8 |
| R14 | 远程 | R6 |
| R15/R16 | blame/grep；archive/gc/reflog | R7 |

### 9.6 修正条目清单（35 条）

| ID | 旧口径 | 新口径（依据） |
| --- | --- | --- |
| C-01 | 76 条 git 命令 | **52 条**（03 §2.3；37 porcelain + 15 plumbing） |
| C-02 | porcelain 40 条 | **37 条** |
| C-03 | plumbing 36 条 | **15 条** |
| C-04 | P1 19 条 | **18 条** |
| C-05 | P2 36 条 | **16 条** |
| C-06 | P3 13 条 | **10 条** |
| C-07 | 旧矩阵 76 条全部保留 | 移出 30 条到 §2.6（03 未覆盖） |
| C-08 | 旧矩阵无 describe/cherry-pick/rebase/bisect/worktree/fetch-pack | 新增 6 条（03 覆盖） |
| C-09 | `ls-files` 列为 plumbing | 改列 porcelain（P1 不变） |
| C-10 | `rm`/`mv` 为 P1；`remote`/`fetch`/`pull`/`push`/`clone`/`blame`/`grep` 为 P2；`read-tree`/`commit-tree`/`for-each-ref` 为 P2 | 12 条优先级变更（§9.2.2） |
| C-11 | tree 用文本行 | **二进制条目** `mode SP name NUL raw_oid`（01 §2.2） |
| C-12 | tree 按 path 字节序排序 | **`base_name_compare`**（目录虚拟 `/`）（01 §2.2/04 实测） |
| C-13 | tree 目录 mode 未明确 | `40000`（5 位；展示才 `040000`） |
| C-14 | index 文本行、可加列 | **git index v2** 布局（01 §4/04 §3.5） |
| C-15 | 索引排序未区分 | index 路径全串 memcmp vs tree 目录序，**两套比较器**（01 §4.2） |
| C-16 | commit `parent a[,b]` 逗号合并 | 每父一行、**顺序参与哈希**（01 §2.3/02 §6.3） |
| C-17 | commit 字段/ident 格式未写死 | 顺序 `tree→parent*→author→committer→[extra]→空行→msg`；ident 带时区（01 §2.3） |
| C-18 | `ast` 行"git 忽略该头" | git 解析跳过但**参与 oid**；默认不写，`--ast` 可选（§9.3.3） |
| C-19 | refs temp+rename、P2 加 lock | **R2 起 lock+CAS+rename**（01 §5.5/02 §5.3） |
| C-20 | HEAD 更新方式未写 | 提交时 **deref 到分支 ref** 更新，不直接写 HEAD（02 §5.3） |
| C-21 | reflog `old new author ts msg` | `<old> <new> <committer-ident>[TAB msg]`（01 §5.4） |
| C-22 | reflog 在 R16 | 提前到 **R7**，R2 预留 append 钩子 |
| C-23 | 退出码 0/1/<0 单表 | 补 **git 0/1/128/129 映射表**，CLI 只承诺 0/1（§9.3.6） |
| C-24 | refs 无命名空间/校验 | refname 校验 + `refs/heads`/`refs/tags`/`refs/remotes` 命名空间；packed-refs 推迟（§9.3.4） |
| C-25 | 不压缩、P3 前不引入 zlib | **raw 默认 + stored-zlib 可选**（`78 01`+stored block+adler32）（§9.3.7） |
| C-26 | 不做 SHA-1（非目标） | **SHA-256 起步 + SHA-1 回退**；oid 宽度常量化（§9.3.8） |
| C-27 | 自标识固定 `code-vcs/1` | config 键 `object_format`/`object_storage`，默认 sha256/raw（§4.1） |
| C-28 | packfile "设计上不做" | 措辞改 **"推迟"（loose-only）**；packed 仓库不可读 + 提示 unpack（§9.3.9） |
| C-29 | 排程 R1–R20 | **R1–R8**（§5/§9.5） |
| C-30 | R2 = 索引写入口 + add | **R2 = tree/commit + add/commit/log + refs 原子写 + index v2 + stored-zlib + worker 拆分**（P107） |
| C-31 | status 两态（untracked/modified） | R3 三态 XY（HEAD↔index↔worktree） |
| C-32 | 无 oracle 策略 | 新增 **本机 git 2.45.2 隔离对拍**（§9.5.1） |
| C-33 | 空树 oid 未约定 | **现算** `hash("<type> <size>\0")`，不硬编码 sha1/sha256 常量（02 §9.4） |
| C-34 | 原型 hash 走临时文件 | R2 改 **内存 `Csha`**（省 IO，大对象流式留口）（§9.4.2） |
| C-35 | `.git` 互读"不承诺" | 给出**兼容矩阵**：默认不互读；需要时 stored-zlib + index v2 + `.git` + SHA-1/sha256 config（§9.3.7/§9.3.8） |

### 9.7 需实测确认（校正轮未实测，实现前验证）

1. stored-zlib + SHA-256 组合可被 git 读（04 只在 SHA-1 验证）；
2. stat 全零 index 在大仓库的性能/回写副作用；
3. `git commit` 无变化退出码（预期 1）；
4. Windows `MoveFileEx`/`ReplaceFile` 与 POSIX `rename` 差异（目标存在/只读/占用）；
5. `Csha` 在 `Ccode_vcs` 内栈上构造的副作用；
6. reflog 双写（`logs/HEAD` + `logs/refs/heads/x`）与 message 折叠规则；
7. packed 仓库探测/提示的准确判断；
8. 非 ASCII 路径（UTF-8 vs ACP）与大小写不敏感文件系统的 index 去重策略。

---

*§9 为 2026-12-01 校正轮新增；本轮只改本文，未改 `src/`、未改其他文档、未执行 git 操作。*
