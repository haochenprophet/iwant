# 112 P115：`Ccode_vcs` tree/commit worker 拆分与 merge 守卫

> **轮次**：P115 = P114 §6 的「tree/commit worker 拆分」（[111-p114-merge-continue.md](111-p114-merge-continue.md)
> §6 #1）与「`commit`/`checkout` 的 MERGE_HEAD 守卫」（同文档 §6 #2）的最小落地；排程来源
> [104-p107-code-folder-audit.md](104-p107-code-folder-audit.md) §4.5/§5.2 的 10 个 `CcodeVcs*` worker
> 第 5/6 个（`Tree`/`Commit`）。
> **任务**：P114 后 `code_vcs.cpp` **3,804 行**、单类 `Ccode_vcs` 仍同时承担命令、tree/index 写入、
> 工作区物化、commit/history、status/diff、branch/tag 与 merge 状态机。P115 做两件事：
> (a) 把 **tree 层**（路径守卫、文本 index 读写、tree 对象构建/写出、工作区遍历/物化、checkout）
> 拆成 `Ccode_vcs_tree`，把 **commit 层**（ident 优先级、commit payload 委托、父链遍历、commit/log/
> rev-list）拆成 `Ccode_vcs_commit`，命令层只留分发与 merge 引擎；
> (b) 补 **merge 中间态守卫**：`.code/MERGE_HEAD` 存在时 `vcs commit`/`vcs checkout` 拒绝并退出 1，
> `merge --abort`/`merge --continue` 照常可用。
> **写域**：本文只新增；`ai/code-package/validation/capability.json` 只在 `vcs-object-store` 的 note
> 末尾追加 `; P115 tree/commit split`（条目数 35 不变，仍 35/35/0/0）。
> `src/code/code_vcs*.{h,cpp}`、[build.ps1](../../ai/code-package/validation/build.ps1)/
> [build_gen.ps1](../../ai/code-package/validation/build_gen.ps1)、
> [smoke.ps1](../../ai/code-package/validation/smoke.ps1) 由 P115 实现轮（split3-worker）与 Lead 改，
> 本文不越界。
> **证据**：P114 基线（2026-12-01 02:53 工作区快照，未提交）`code_vcs.cpp` **3,804 行**、
> `code_vcs.h` **199 行**，`code_vcs_index.*`（1,115/82）、`code_vcs_odb.*`（1,307/137）、
> `code_vcs_refs.*`（560/57）不变；smoke **543** 条（[smoke.ps1](../../ai/code-package/validation/smoke.ps1)
> 的 `Check` 断言总数，本文实测）；build 源列表 **30**。
> P115 实现轮已于 2026-12-01 **03:17:07** 在**工作区落地**（未提交）：本文按实现快照核对，
> 快照行数 `code_vcs.cpp` **2,727 行**、`code_vcs.h` **163 行**、
> [code_vcs_tree.cpp](../../src/code/code_vcs_tree.cpp)/[code_vcs_tree.h](../../src/code/code_vcs_tree.h)
> **747/101 行**、[code_vcs_commit.cpp](../../src/code/code_vcs_commit.cpp)/[code_vcs_commit.h](../../src/code/code_vcs_commit.h)
> **497/73 行**；**行号以函数名为准**，正式门禁数字（build/smoke/oracle/差分）用
> `<!-- LEAD: ... -->` 占位。
> **输出契约**：拆分只挪内部结构，**`vcs_*` stdout 行、`vcs_error:`/`vcs_warn:` stderr 行、退出码、
> `.code/` 文件字节格式全部冻结**，只有两处**新增**输出：`vcs help` 增加 2 行守卫说明
> （`commit`/`checkout` 各 1 行，[code_vcs.cpp:888-889](../../src/code/code_vcs.cpp)、
> [:893-894](../../src/code/code_vcs.cpp)），以及 merge 中间态下原本不存在的两条拒绝错误
> （`vcs_error: merge in progress (...)`）。smoke **543** 条断言零回归，新增 2 条守卫断言后
> **545**（`<!-- LEAD: pass=545 fail=0 -->`）。

---

## 0. 结论摘要

1. **两个 worker 落地**：`Ccode_vcs_tree`（tree 对象 + 文本 index 读写 + 工作区遍历/物化 + checkout，
   **747 行 .cpp / 101 行 .h**）与 `Ccode_vcs_commit`（ident/commit payload/父链/commit-log-rev-list，
   **497 行 .cpp / 73 行 .h**）；两者都是 `: public Object`、单类单文件、**不实现 `deal_cmd`、
   不进动作表**（104 §5.1/§5.2）。
2. **命令层显著瘦身**：`code_vcs.cpp` **3,804 → 2,727 行**（−1,077 行，−28.3%）、`code_vcs.h`
   **199 → 163 行**（−36 行）。`code_vcs*.{h,cpp}` 12 个文件合计 **7,566 行**，拆分前 8 个文件
   合计 **7,261 行**，净增 **305 行**全部是头文件声明、构造/析构/`my_init`、`cmd_*` 转发与
   `#if CODE_VCS_*_TEST` 守卫 `main` 的样板，**没有新增语义**。
3. **切分线**：tree = 「**扁平 path→blob 映射 ↔ 嵌套 tree 对象 ↔ 文本 L1 index ↔ 工作区**」的
   三向换算；commit = 「**tree + parents + ident + message ↔ commit 对象字节**」+ 父链遍历 +
   commit/log/rev-list 三个子命令。对象字节/语法仍由 `Ccode_vcs_odb` 写（`build_commit_payload`/
   `parse_commit`/`read_commit_files` 在 odb 保留，commit worker 只做委托 + ident）。
4. **组合而非继承**：`Ccode_vcs` 用**值成员**持有 `Ccode_vcs_odb odb; Ccode_vcs_refs refs;
   Ccode_vcs_index index; Ccode_vcs_tree tree; Ccode_vcs_commit commit;`
   （[code_vcs.h:96-100](../../src/code/code_vcs.h)）；`tree` 持 `odb*/refs*/index*` 三个指针
   （[code_vcs_tree.h:63-65](../../src/code/code_vcs_tree.h)），`commit` 只持 `odb*`
   （[code_vcs_commit.h:43](../../src/code/code_vcs_commit.h)），指针在 `Ccode_vcs::my_init`
   统一接线（[code_vcs.cpp:788-791](../../src/code/code_vcs.cpp)）。
5. **路径发布**：`sync_repo` 把 `cwd/repo_root/repo_dir` 发布给 odb/refs/index/tree/commit
   五处（[code_vcs.cpp:807-820](../../src/code/code_vcs.cpp)）；`find_repo()`/`find_index_repo()`
   成功后立即调用 `sync_repo()`，因此 worker 在命令体内读到的仓库路径总是最新的。
6. **委托方向（命令层 → worker）**：`cmd_add`/`cmd_write_tree`/`status_porcelain`/`walk_status`/
   `cmd_diff`/`cmd_merge`/`merge_abort`/`merge_continue` 直接 `this->tree.*`；`cmd_commit`/
   `cmd_log`/`cmd_rev_list` 是 `this->commit.cmd_*` 的薄包装（[code_vcs.cpp:1893-1914](../../src/code/code_vcs.cpp)）；
   `cmd_checkout` 是 `this->tree.cmd_checkout` 的薄包装；`cmd_tag`/`cmd_merge`/`merge_continue`
   用 `this->commit.read_ident/collect_ancestors/find_merge_base`。
7. **结构体/宏迁移**：`code_vcs_tree_entry`/`code_vcs_tree_node` 与 5 个路径守卫 free function
   （`code_vcs_path_split`/`is_repo_internal_path`/`is_safe_worktree_path`/
   `is_checkout_skipped_path`/`filter_tree_files`）移入 `code_vcs_tree.h`
   （[code_vcs_tree.h:16-42](../../src/code/code_vcs_tree.h)）；`MERGE_HEAD` 路径/判据
   （`code_vcs_merge_head_path`/`code_vcs_merge_in_progress`）、`CODE_VCS_MAX_MESSAGE`、
   `CODE_VCS_MERGE_HEAD_FILE`、`CODE_VCS_COMMIT_USAGE`、`CODE_VCS_MERGE_MAX_WALK` 移入
   commit 模块；`MERGE_MSG`/`MERGE_NAME` 宏与 merge 状态机仍在命令层。
8. **守卫语义（commit）**：`Ccode_vcs_commit::cmd_commit` 在参数解析、`find_repo()` 之后、
   `read_head`/`-a` 暂存/写 tree/写对象/写 ref **之前**判 `code_vcs_merge_in_progress(vcs.repo_dir)`；
   命中 → `vcs_error: merge in progress (use merge --continue or --abort)`、exit 1，
   **不产生任何对象/ref/index/工作区写入**（[code_vcs_commit.cpp:292-296](../../src/code/code_vcs_commit.cpp)）。
   `-a` 的暂存发生在守卫之后，因此不会再把冲突标记重新 add 成 stage 0（P114 遗留问题 #6 修复）。
9. **守卫语义（checkout）**：`Ccode_vcs_tree::cmd_checkout` 在参数校验、`find_repo()` 之后、
   解析目标/展开 tree/脏检查/物化/写 HEAD **之前**判同一判据；命中 →
   `vcs_error: merge in progress (use merge --abort)`、exit 1，仓库与工作区不动
   （[code_vcs_tree.cpp:696-700](../../src/code/code_vcs_tree.cpp)）。分支与 detached 两种
   checkout 都被拦截。
10. **abort/continue 照常可用**：守卫只加在 `cmd_commit`/`cmd_checkout`；`vcs merge --abort`/
    `vcs merge --continue` 走 `cmd_merge` 的 `abort_mode`/`continue_mode` 分发（未被守卫），
    两者判据仍是 `.code/MERGE_HEAD` 存在，语义与 P114 完全一致。P114 的 `vcsRepo7` 冲突流程
    原样通过，新增 2 条断言在 abort 之前先验证 commit/checkout 被拒绝、再 abort 成功。
11. **守卫是拒绝不是自动收尾**：`vcs commit` 不会像 git 那样把 `MERGE_HEAD` 作为第二父收尾，
    而是引导用户用 `merge --continue`；本轮不做 `commit --no-edit`、`MERGE_MODE`/`ORIG_HEAD`。
12. **help 文本新增 2 行**：`vcs help` 的 commit/checkout 条目各追一行拒绝说明
    （[code_vcs.cpp:888-889](../../src/code/code_vcs.cpp)、[:893-894](../../src/code/code_vcs.cpp)），
    这是拆分轮唯一的 stdout 变化；旧/新差分必须把 `vcs help` 步排除，并在冲突 merge 步后
    补 `merge --abort` 使序列回到干净状态（见 §4.3）。
13. **门禁预期**：既有 smoke **543** 零回归 + 新增 2 条守卫断言 = **545**
    （`<!-- LEAD: pass=545 fail=0 -->`）；`build`/`build_gen` 0 error / 0 warning（源列表
    **30 → 32**，各 +2 行）；`action_diff` 20/20/20、`vcs_oracle.ps1` 结果不变；旧/新差分
    **≥100 步 0 差异**（P114 适配后 102 命令步，help 步排除，见 §4.3）；capability 仍
    **35/35/0/0**。
14. **不做**（P116+，见 §6）：index 写侧 worker（二进制 DIRC 通用写/stat cache）、diff worker、
    merge worker（三方合并/冲突态/continue/abort 仍在命令层）、status/rev/walk/util/repo worker、
    `merge <new-target>` 的进行中守卫、`commit --no-edit` 收尾、diff3 base 段、rebase/cherry-pick。
    命令层 2,727 行仍**远超 800 行阈值**，拆分必须继续。

---

## 1. 背景

### 1.1 P114 之后：一个类、一个文件、仍是七层职责

P106–P114 在 [src/code/code_vcs.cpp](../../src/code/code_vcs.cpp)（**3,804 行**）与
[src/code/code_vcs.h](../../src/code/code_vcs.h)（**199 行**）里依次落了对象库/命令（P106/P107）、
三区 status/diff/rev-list（P108）、branch/tag/checkout（P109）、merge（P110）、Odb/Refs 拆分（P111）、
index v2 读取（P112）、diff3 冲突标记 + stage（P113）、`merge --continue` 与冲突态 status（P114）。
P111 只拆出 `Ccode_vcs_odb`/`Ccode_vcs_refs`，P112 只拆出读取侧的 `Ccode_vcs_index`；
到 P114 结束，`Ccode_vcs` 仍按「层」混着以下职责（行号为 P114 快照）：

| # | 层 | 拆分前落点（`code_vcs.cpp`，P114 快照） | 约行数 | 现状问题 |
| --- | --- | --- | --- | --- |
| 1 | 命令层 | `run` `:945`、`cmd_help` `:995`、17 个 `cmd_*`、全部 `printf` | 贯穿全文件 | 与内核同文件 |
| 2 | 文本 index / 工作区 | `load_index` `:1305`、`save_index` `:1368`、`rel_from_root` `:1394`、`add_file` `:1435`、`walk_add` `:1471`、`walk_worktree` `:2042`、`add_path` `:1508`、`cmd_add` `:1570` | 约 700 | 文本 L1 与工作区遍历埋在命令类 |
| 3 | tree 对象写入 | 排序 `:40-66`、路径守卫 `:69-149`、`build_files_tree` `:1669`、`build_index_tree` `:1708`、`write_tree_node` `:1717`、`write_index_tree` `:1767`、`write_files_tree` `:1779`、结构体 h`:181-194` | 约 350 | 与命令混编，merge/commit 复用要穿过命令类 |
| 4 | commit / history | `read_ident` `:1811`、`cmd_commit` `:1863`、`cmd_log` `:1989`、`cmd_rev_list` `:2443`、`collect_ancestors` `:2903`、`find_merge_base` `:2950` | 约 500 | ident 规则与命令绑定，merge 复用困难 |
| 5 | status / diff | `status_porcelain` `:2131`、`walk_status` `:2221`、`cmd_status` `:2292`、`cmd_diff` `:2332` | 约 450 | 未拆 worker（P116+） |
| 6 | checkout 物化 | `checkout_dirty` `:2723`、`write_worktree_file` `:2766`、`materialize_files` `:2815`、`cmd_checkout` `:2847` | 约 300 | 工作区写序与命令耦合 |
| 7 | merge 内核与冲突态 | `merge_file_content` `:2996`、`merge_files` `:3092`、`merge_conflict_state` `:3142`、`merge_abort` `:3309`、`merge_continue` `:3356`、`cmd_merge` `:3468` | 约 900 | 本轮**不拆**（P116+） |

[104 §5.2](104-p107-code-folder-audit.md) 早已排定 10 个 worker
（`CcodeVcsRepo/Odb/Refs/Index/Tree/Commit/Status/Rev/Util/Walk`）；P111 落 Odb/Refs、P112 落
Index（读侧），P115 落 **Tree/Commit**（第 5/6 个）。拆分前 P114 的 `code_vcs.cpp` 已 3,804 行，
继续加 merge/rebase 前必须先拆。

### 1.2 为什么本轮先拆 tree / commit

1. **复用面最大**：tree 写内核被 `write-tree`、`commit`、`merge`（clean/ff）、`merge --continue`
   四条路径复用；commit 层被 `commit`、`log`、`rev-list`、`merge`、`merge --continue` 复用。
   先拆它们，后续 merge worker 可以直接复用同一批方法而不是复制。
2. **边界最清晰**：tree 层只做「映射 ↔ 对象字节 ↔ 文件系统」的换算；commit 层只做
   「ident/父子关系 ↔ commit 字节」；两者都不涉及合并策略与冲突决策，抽出不改变语义。
3. **行为最容易冻结**：tree/commit 方法本身只通过共享 `code_vcs_error`/`code_vcs_warn`
   或 `cmd_*` 输出；算法原样搬迁，P114 smoke 543 条可原样通过（实现轮实测
   `smoke_new.log: pass=543 fail=0`）。
4. **风险可控**：merge 内核（三方合并/冲突态/continue/abort）与工作区/index 耦合最深，留到
   P116+ 单独拆；本轮只把它的**内核调用**改为委托 `tree`/`commit`，不改逻辑。

### 1.3 P114 留下的守卫缺口

P114 的 `merge --continue` 已经能用，但 `commit`/`checkout` 没有 MERGE_HEAD 守卫
（[111-p114-merge-continue.md](111-p114-merge-continue.md) §5 #6 明确列为「P114 限制」）：

```text
# 冲突中间态（.code/MERGE_HEAD 存在，index 有 stage 1/2/3）下：
vcs commit -m x          # P114：按 stage 0 生成单父普通提交，MERGE_HEAD/MERGE_MSG 残留 → 仓库不一致
vcs commit -a -m x       # P114：把冲突标记重新 add 成 stage 0，破坏冲突态
vcs checkout master      # P114：不拒绝，直接覆盖工作区/index/HEAD → 合并中间态被静默丢弃
```

git 在这些场景分别报错（`You have not concluded your merge` / `need to resolve your current index`），
P114 文档 §6 #2 把「`commit`/`checkout` 的 merge 状态守卫」列为 P115 建议；本轮落地
**最小语义**：拒绝 + 保留中间态 + 引导 `merge --abort/--continue`。

### 1.4 范围与非目标

| 做（P115） | 不做（P116+，见 §5/§6） |
| --- | --- |
| 新增 `Ccode_vcs_tree`（`code_vcs_tree.h/.cpp`）：路径守卫、文本 index 读写、tree 对象构建/写出、工作区遍历/物化、`cmd_checkout` | 拆 merge worker（三方合并/冲突态/continue/abort 留在 `Ccode_vcs`） |
| 新增 `Ccode_vcs_commit`（`code_vcs_commit.h/.cpp`）：ident、commit payload 委托、父链、`cmd_commit/cmd_log/cmd_rev_list` | 拆 status/rev/walk/util/repo worker |
| 命令层改为 `this->tree.*` / `this->commit.*` 直接委托，删除旧方法签名 | 保留旧签名转发兼容层（明确不做） |
| `code_vcs_tree_entry`/`node`、路径守卫 free function 移入 tree；`MERGE_HEAD` 判据/宏移入 commit | 改 `vcs_*` 输出/退出码/`.code/` 文件格式/对象字节（help 2 行除外） |
| `commit`/`checkout` 的 MERGE_HEAD 守卫（拒绝、exit 1、无副作用） | `commit --no-edit` 自动收尾、`MERGE_MODE`/`ORIG_HEAD`、`merge <new-target>` 守卫 |
| `build.ps1`/`build_gen.ps1` 源列表各 +2 行（30 → 32）；Makefile 通配不变 | 改动作表（`vcs` 仍 `BIT20`）、改 64 个壳类、新增 `vcs` 子命令 |
| 旧/新 exe ≥100 步差分 0 差异；smoke 543 零回归 + 2 条守卫断言 | index 写侧 worker、diff3 base 段、rebase/cherry-pick、remote 族 |
| 本文只新增 doc；capability note 追加一处；条目数 35 不变 | 改 README/AGENTS/104/108–111 等写域外文档（Lead 集成时统一回填） |

### 1.5 排程与命名偏差（如实报告）

1. **命名偏差**：[104 §5.2](104-p107-code-folder-audit.md) 的命名决策是类用 `CcodeVcsTree`/
   `CcodeVcsCommit`（CamelCase，对齐 `CcodeKnowledge`），并注明旧 `Ccode_vcs` 的下划线偏差
   「P114 统一」。P115 实现定稿为 **`Ccode_vcs_tree` / `Ccode_vcs_commit`**（与
   `Ccode_vcs_odb`/`Ccode_vcs_refs`/`Ccode_vcs_index` 同风格、与 snake_case 文件名
   `code_vcs_tree.cpp`/`code_vcs_commit.cpp` 对应）。本文按**实现快照**记录；与 104 的命名
   决策**冲突**，按 AGENTS「代码赢」原则如实报告，统一改名留给 Lead/用户决策。
2. **顺序偏差**：104 §4.5 原排程 P115 附近还有 remote 族与「真 refs CAS」等条目；本轮按 P114 §6
   的 tree/commit 拆分 + 守卫优先，remote 族继续顺延（不新增命令）。
3. **行号偏差**：拆分后 `code_vcs.cpp` 行号整体前移约 1,077 行；本文所有「拆分前」行号为
   **P114 快照**，「拆分后」行号为 **P115 实现快照 2026-12-01 03:17:07**；引用时以**函数名**为准。
4. **文档索引**：`README.md`/`DEVELOPER-GUIDE.md`/`AGENTS.md` §5/`39-p37-delivery-archive.md`
   的 smoke/capability/文档索引数字由 Lead 集成时统一回填（本文写域外）。

---

## 2. 设计

### 2.1 文件布局与类图

**目录/文件布局**（`src/code/`，P115 后）：

```text
src/code/
  code_vcs.h            命令层头：class Ccode_vcs（值成员 odb/refs/index/tree/commit）+ run/命令分发/
                        17 个业务 cmd_* + cmd_help + merge 内核 + status/diff/rev-list 之外的 helper
  code_vcs.cpp          命令层：run/help/find_repo/cmd_*、add_path、merge 内核、冲突态、status/diff
  code_vcs_odb.h/.cpp   对象库 + 共享 free functions（P111，不变）
  code_vcs_refs.h/.cpp  引用层 refs/HEAD/reflog/rev（P111，不变）
  code_vcs_index.h/.cpp 二进制 DIRC 读取 + 文本 L1（P112，不变）
  code_vcs_tree.h/.cpp  tree worker（P115 新增）：路径守卫、文本 index 读写、tree 对象、工作区
                        遍历/物化、checkout
  code_vcs_commit.h/.cpp commit worker（P115 新增）：ident、commit payload 委托、父链、
                        commit/log/rev-list、MERGE_HEAD 判据
  Makefile              通配 `*.cpp`，新增文件自动纳入，无需改
```

**类图（文字版）**：

```text
Object（src/object/object.h，唯一根）
 ├─ Ccode_vcs           命令层（唯一 stdout 结果行生产者 + 动作入口 run()）
 │    ├─ 值成员 Ccode_vcs_odb     odb;      对象字节/oid/树展开/commit 解析
 │    ├─ 值成员 Ccode_vcs_refs    refs;     refs/HEAD/reflog/rev（持 odb*）
 │    ├─ 值成员 Ccode_vcs_index   index;    二进制 DIRC 读取（stateless）
 │    ├─ 值成员 Ccode_vcs_tree    tree;     持 odb*/refs*/index*（P115）
 │    └─ 值成员 Ccode_vcs_commit  commit;   持 odb*（P115）
 ├─ Ccode_vcs_tree       tree worker（不实现 deal_cmd；cmd_checkout 是子命令体）
 ├─ Ccode_vcs_commit     commit worker（不实现 deal_cmd；cmd_commit/log/rev-list 是子命令体）
 ├─ Ccode_vcs_index      读取 worker（P112）
 ├─ Ccode_vcs_refs       引用层（P111）
 └─ Ccode_vcs_odb        对象库（P111）
```

- **组合而非继承**：五个类都直接派生 `Object`；`Ccode_vcs` 用**值成员**持有五个 worker/
  组件，worker 之间只通过指针连接（`tree.odb/refs/index`、`commit.odb`、`refs.odb`），
  指针在 `Ccode_vcs::my_init` 接线（[code_vcs.cpp:788-791](../../src/code/code_vcs.cpp)），
  值成员声明顺序 `odb → refs → index → tree → commit` 保证接线时对象都已构造。
- **不实现 `deal_cmd`、不进动作表**：worker 实现的是普通语义方法与子命令体；动作分发仍由
  壳类 `Ccode` 的 `vcs_cmd()` → `Ccode_vcs::run()` 完成（[code.cpp:641](../../src/code/code.cpp)）；
  `vcs` 仍是一个动作（`BIT20`）。
- **命名与别名**：tree/commit 的 `my_init` 设 `name`/`alias`
  （`Ccode_vcs_tree`/`code_vcs_tree`、`Ccode_vcs_commit`/`code_vcs_commit`），
  沿用 AGENTS §2 构造约定；每个 `.cpp` 末尾有 `#if CODE_VCS_TREE_TEST`/`CODE_VCS_COMMIT_TEST`
  守卫 `main`（默认 0）。

### 2.2 `Ccode_vcs_tree`：tree 对象 + 文本 index + 工作区物化

**职责**（照 P114 快照原样搬迁，不改语义）：

1. **路径守卫**（free function，供命令层共用）：`code_vcs_path_split`（逐段校验：非空、
   ≤255 字节/段、非 `.`/`..`、无控制字符、≤`CODE_VCS_MAX_DEPTH` 段、总长
   ≤`CODE_VCS_MAX_PATH`）、`code_vcs_is_repo_internal_path`（`.code` 内部永不物化）、
   `code_vcs_is_safe_worktree_path`（tree 名不得夹带原生分隔符，如 Windows `\`）、
   `code_vcs_is_checkout_skipped_path`、`code_vcs_filter_tree_files`（物化前过滤/拒绝）。
2. **文本 L1 index 读写**：`load_index` 读 `.code/index`——若首 4 字节是 `DIRC` 走
   `Ccode_vcs_index::read_binary_index` 且**只取 stage 0**（冲突态下未解决路径视为不在
   index），否则按 `<sha> <path>` 逐行解析（P114 行为原样）；`save_index` 写回文本 L1
   （`lock+rename` 原子写，路径逐段校验）。
3. **tree 对象构建/写出**：`build_files_tree`（扁平 map → 嵌套节点，路径冲突报错）→
   `write_tree_node`（文件 `100644`/目录 `40000`，按 git `base_name_compare` 排序：
   `a.txt` < `a/` < `a0.txt`，写 `"tree"` 对象，递归计数）→ `write_index_tree`
   （读文本/Binary stage 0 index → tree oid + 文件数）或 `write_files_tree`（任意扁平 map，
   merge 使用，不碰 `.code/index`）。
4. **工作区遍历/物化**：`rel_from_root`（绝对路径 → 仓库相对 `/` 路径，Windows 大小写不敏感）、
   `add_file`/`walk_add`（工作区文件 → blob oid，交给 `odb.write_object`）、
   `walk_worktree`（工作区 → 相对路径→blob 映射，未读文件为空串）、
   `checkout_dirty`（目标树对工作区/index 的脏判定）、`write_worktree_file`（同目录临时文件
   `_fseeki64`/原子 rename）、`materialize_files`（写目标树 → 删除离开树的跟踪文件 → 重写
   `.code/index`，先物化后由调用方更新 HEAD，崩溃窗口与 P109 一致）。
5. **`cmd_checkout`**：参数/仓库/守卫 → `resolve_checkout_target` → 读 commit → `flatten_tree`
   → 过滤 → 脏检查 → 物化 → 最后 `write_head_atomic`（分支 `ref: refs/heads/<name>`
   或 detached oid）。输出 `vcs_checkout=ok target=... mode=branch|detached files=N`。

**方法清单**（15 个 public 语义方法 + 4 个生命周期成员（含内联 `my_size`）；另有 5 个导出
free function 与 2 个 static 比较器；旧位置为 P114 快照行号）：

| # | 方法 | 旧位置（`code_vcs.cpp`） | 职责 / 契约 | 备注 |
| --- | --- | --- | --- | --- |
| 1 | 构造/析构/`my_init`/`my_size` | 无（新） | name/alias、清路径、三个指针置 `nullptr` | [code_vcs_tree.cpp:15-36](../../src/code/code_vcs_tree.cpp) |
| 2 | `load_index` | `:1305` | `.code/index` → 扁平 `path→oid`；DIRC 取 stage 0、文本逐行；缺失=空 index | 读侧 |
| 3 | `save_index` | `:1368` | 扁平 map → 文本 L1 index，原子写 | 写侧（冲突态仍走 `Ccode_vcs_index::save_binary_index`，在命令层） |
| 4 | `rel_from_root` | `:1394` | 绝对路径 → 仓库相对 `/` 路径 | 大小写不敏感（Windows） |
| 5 | `add_file` | `:1435` | 一个工作区文件 → blob oid → changes | 经 `odb.write_object` |
| 6 | `walk_add` | `:1471` | 递归暂存目录（深度上限 128） | add 的目录分支 |
| 7 | `walk_worktree` | `:2042` | 工作区 → 相对路径→blob 映射 | status/diff 用 |
| 8 | `build_files_tree` | `:1669` | 扁平 map → 嵌套 tree 节点 + 文件数 | 路径冲突报错 |
| 9 | `build_index_tree` | `:1708` | `load_index` + `build_files_tree` | 组合 |
| 10 | `write_tree_node` | `:1717` | 递归写 tree 对象（`base_name_compare` 排序） | 对象字节由 odb 写 |
| 11 | `write_index_tree` | `:1767` | `.code/index` → tree oid + 文件数 | write-tree/commit/continue 复用 |
| 12 | `write_files_tree` | `:1779` | 任意扁平 map → tree oid + 文件数 | merge 用，不读 index |
| 13 | `checkout_dirty` | `:2723` | 目标树对工作区/index 的脏判定 | checkout/merge 共用 |
| 14 | `write_worktree_file` | `:2766` | 原子写一个工作区文件（临时文件+rename） | 永不写 `.code` |
| 15 | `materialize_files` | `:2815` | 目标树 → 工作区 + `.code/index`，删除离开树的文件 | 先物化后写 HEAD |
| 16 | `cmd_checkout` | `:2847` | checkout 子命令体（**含 P115 守卫**） | tree worker 中唯一打印 stdout 的方法 |

**数据成员**：`cwd`/`repo_root`/`repo_dir`（由命令层发布）+ `Ccode_vcs_odb *odb`/
`Ccode_vcs_refs *refs`/`Ccode_vcs_index *index`（命令层持有，构造后接线）。
**不变量**：tree 名排序按 git `base_name_compare`；对象字节只由 odb 写；工作区文件只走
「临时文件 + rename」；永不把 `.code` 写进工作区；不实现可执行位（恒 `100644`）、
symlink/tree 模式与冲突 stage 写入。

### 2.3 `Ccode_vcs_commit`：commit 对象层 + 父链 + 历史命令

**职责**：

1. **ident/时间优先级**：`read_ident`——`--author`/`--date` 参数 > `VCS_AUTHOR_NAME/EMAIL/DATE`
   环境变量 > 默认 `iwant <iwant@localhost> 1700000000 +0800`；author 与 committer 用同一值，
   保证同 tree/parent/message/identity ⇒ 同 commit oid（P107 契约）。
2. **commit payload 委托**：`parse_commit`/`read_commit_files`/`build_commit_payload` 是
   `Ccode_vcs_odb` 同名方法的薄包装（[code_vcs_commit.cpp:40-58](../../src/code/code_vcs_commit.cpp)）——
   payload 语法与对象字节仍归 odb，commit worker 只提供**单一入口**。
3. **父链遍历**：`collect_ancestors`（全父 BFS，自身包含，访问上限
   `CODE_VCS_MERGE_MAX_WALK`=1,000,000）与 `find_merge_base`（沿 ours 第一父链找第一个被
   theirs 可达的 commit；多基线/交叉合并只取第一，未共同祖先返回空 base）。
4. **历史子命令**：`cmd_commit`（参数解析、守卫、`-a` 暂存、tree/commit 对象、ref/reflog 收尾）、
   `cmd_log`（第一父链逐条打印）、`cmd_rev_list`（第一父链 + `--max-count`）。
5. **merge 中间态判据**：`code_vcs_merge_head_path`/`code_vcs_merge_in_progress` 从命令层
   搬到这里（[code_vcs_commit.h:17-21](../../src/code/code_vcs_commit.h)），供 commit 守卫、
   checkout 守卫、`merge_abort`、`merge_continue` 共用同一份判断。

**方法清单**（9 个 public 语义方法 + 4 个生命周期成员（含内联 `my_size`）+ 2 个 free function；
`.cpp` 共 14 个定义；旧位置为 P114 快照行号）：

| # | 方法 | 旧位置（`code_vcs.cpp`） | 职责 / 契约 | 备注 |
| --- | --- | --- | --- | --- |
| 1 | 构造/析构/`my_init`/`my_size` | 无（新） | name/alias、清路径、`odb=nullptr` | [code_vcs_commit.cpp:17-36](../../src/code/code_vcs_commit.cpp) |
| 2 | `parse_commit` | odb 内（P111 已拆） | 委托 `odb.parse_commit` | 统一入口 |
| 3 | `read_commit_files` | odb 内 | 委托 `odb.read_commit_files` | 统一入口 |
| 4 | `build_commit_payload` | odb 内 | 委托 `odb.build_commit_payload` | 统一入口 |
| 5 | `read_ident` | `:1811` | 参数 > env > 默认；校验 name/email | ident 唯一实现 |
| 6 | `collect_ancestors` | `:2903` | 全父 BFS，自身包含 | merge 用 |
| 7 | `find_merge_base` | `:2950` | ours 第一父链 ∩ theirs 可达 | 多基线取第一（P110 遗留） |
| 8 | `cmd_commit` | `:1863` | commit 子命令体（**含 P115 守卫**） | 打印 `vcs_commit=ok` |
| 9 | `cmd_log` | `:1989` | 第一父链 log 行 | 打印 `vcs_log` |
| 10 | `cmd_rev_list` | `:2443` | `--max-count` 第一父链 | 打印 `vcs_rev_list` |
| 11 | `code_vcs_merge_head_path` | `:856`（static） | `<repo>/.code/MERGE_HEAD` 路径 | free function，导出 |
| 12 | `code_vcs_merge_in_progress` | `:861`（static） | `file_exists(MERGE_HEAD)` | 守卫唯一判据 |

**数据成员**：`cwd`/`repo_root`/`repo_dir` + `Ccode_vcs_odb *odb`；**不持有 refs/tree**，
需要读写 ref/index 的子命令通过参数 `Ccode_vcs &vcs` 回调（见 §2.5）。
**不变量**：commit oid 可复现（同 tree/parent/ident/message）；父序固定（`commit` 单父 =
HEAD，merge 双父 = ours 在前、theirs 在后）；`MERGE_HEAD` 存在时**不**从 index 造 merge
commit（那是 `merge --continue` 的职责）。

### 2.4 `Ccode_vcs`：命令层保留范围

拆分后命令层 **2,727 行**，保留「分发 + 输出 + merge 引擎 + status/diff/branch/tag」：

| 命令/块 | 方法（P115 行号） | 说明 |
| --- | --- | --- |
| 路由 | `run` `:822`、`my_init` `:779`、`cmd_help` `:872`、`find_repo` `:904`、`find_index_repo` `:932`、`sync_repo` `:807` | 17 个业务子命令 + `help` 的 if/else；`main_return_value` 仍由 `run` 设 |
| 对象/引用命令 | `cmd_init` `:959`、`cmd_hash_object` `:1012`、`cmd_cat_file` `:1072`、`cmd_rev_parse` `:1154`、`cmd_branch` `:1703`、`cmd_tag` `:1773` | 语义委托 odb/refs；`cmd_tag` 用 `commit.read_ident` |
| index / add | `add_path` `:1180`、`cmd_add` `:1242` | `tree.rel_from_root/walk_add/add_file`；冲突态逐路径解决仍在命令层 |
| tree | `cmd_write_tree` `:1340` | 薄封装 `tree.write_index_tree` |
| commit/history | `cmd_commit` `:1895`、`cmd_log` `:1900`、`cmd_rev_list` `:1905`、`cmd_checkout` `:1911` | 薄封装 `commit.*` / `tree.cmd_checkout` |
| 三区/历史 | `status_porcelain` `:1390`、`walk_status` `:1480`、`cmd_status` `:1551`、`cmd_diff` `:1591` | `tree.load_index/walk_worktree` + 自写 XY/diff |
| merge 内核 | `merge_index_stages` `:1363`、`merge_file_content` `:1919`、`merge_files` `:2015`、`merge_conflict_state` `:2065`、`merge_abort` `:2232`、`merge_continue` `:2279`、`cmd_merge` `:2391` | 本轮**不拆**；内核调用改为委托 tree/commit |
| 其他 | `cmd_read_tree` `:2600`、`cmd_ls_files` `:2666` | P112 读取命令，不变 |

### 2.5 委托方向与依赖图

**依赖方向（无循环 include，命令层双向但 worker 不持有命令对象）**：

```text
Ccode_vcs（命令层，持有值成员并设指针）
   │  值成员 / 调用
   ├──────────────→ Ccode_vcs_tree ──→ Ccode_vcs_odb（对象写）
   │                     ├──────────→ Ccode_vcs_refs（HEAD/ref）
   │                     └──────────→ Ccode_vcs_index（DIRC 读）
   ├──────────────→ Ccode_vcs_commit ──→ Ccode_vcs_odb
   ├──────────────→ Ccode_vcs_refs ────→ Ccode_vcs_odb（P111）
   └──────────────→ Ccode_vcs_odb / Ccode_vcs_index（命令层也直接用）
```

- **头文件规则**：`code_vcs_tree.h` include `object/object.h` + odb/refs/index 三个头；
  `code_vcs_commit.h` include `object/object.h` + odb；两个 worker 头都用
  `class Ccode_vcs;` **前向声明**命令对象（不 include `code_vcs.h`）；`code_vcs.h` include
  全部五个 worker 头；worker `.cpp` 才 include `code_vcs.h`。
- **唯一「反向」边**：worker 的子命令体签名是 `cmd_xxx(args, Ccode_vcs &vcs)`——
  tree 用 `vcs.find_repo()`/`vcs.repo_dir`（守卫）+ 自己的 `refs*/index*`；
  commit 用 `vcs.find_repo()`/`vcs.refs`/`vcs.tree`。worker **不持有** `Ccode_vcs`，
  只借用引用；命令层不反过来调用 worker 的内部数据成员。
- **为什么采用回调**：`commit` 子命令需要「读 HEAD → 写 tree → 更新 ref」，如果让 commit
  worker 再持有 refs/tree 指针就变成多层交叉持有；P115 选择「命令对象传入」保持
  worker 成员最少（commit 只有 odb*）。代价是子命令体与命令对象耦合（§5 #7 如实记录）。
- **共享工具不复制**：路径守卫、`filter_tree_files` 等 free function 在 `code_vcs_tree.h`
  声明、`code_vcs_tree.cpp` 定义，命令层 merge 状态机直接调用（不再有 static 副本）。

### 2.6 结构体 / 宏 / static 函数迁移清单

| 原位置（P114 `code_vcs.h/.cpp`） | P115 位置 | 说明 |
| --- | --- | --- |
| `code_vcs_tree_entry`（h:181-187） | `code_vcs_tree.h:29-35` | tree 序列化条目 |
| `code_vcs_tree_node`（h:189-194） | `code_vcs_tree.h:37-42` | 嵌套目录节点 |
| `code_vcs_base_name_compare`（static `:40`） | `code_vcs_tree.cpp:40`（static） | 只在 tree 内用，保持 static |
| `code_vcs_tree_entry_less`（static `:62`） | `code_vcs_tree.cpp:62`（static） | 同上 |
| `code_vcs_path_split`（static `:69`） | `code_vcs_tree.h:23` 声明 / `.cpp:69` 定义 | 导出给命令层（`add_path` 用） |
| `code_vcs_is_repo_internal_path`（static `:102`） | `code_vcs_tree.h:24` / `.cpp:102` | 导出 |
| `code_vcs_is_safe_worktree_path`（static `:110`） | `code_vcs_tree.h:25` / `.cpp:110` | 导出 |
| `code_vcs_is_checkout_skipped_path`（static `:127`） | `code_vcs_tree.h:26` / `.cpp:127` | 导出 |
| `code_vcs_filter_tree_files`（static `:134`） | `code_vcs_tree.h:27` / `.cpp:134` | 导出；merge 状态机用 |
| `code_vcs_merge_head_path`（static `:856`） | `code_vcs_commit.h:18` / `.cpp:60` | 导出；abort/continue 用 |
| `code_vcs_merge_in_progress`（static `:861`） | `code_vcs_commit.h:21` / `.cpp:65` | 导出；守卫判据 |
| `CODE_VCS_MAX_MESSAGE`（`cpp:20`） | `code_vcs_commit.h:10` | commit 消息上限，commit 命令用 |
| `CODE_VCS_MERGE_HEAD_FILE`（`cpp:32`） | `code_vcs_commit.h:11` | MERGE_HEAD 文件名 |
| `CODE_VCS_COMMIT_USAGE`（`cpp:25-26`） | `code_vcs_commit.cpp:7-8` | 只在 commit 命令用，留在 cpp |
| `CODE_VCS_MERGE_MAX_WALK`（`cpp:31`） | `code_vcs_commit.cpp:9` | 父链访问上限 |
| `CODE_VCS_MERGE_MSG_FILE`/`MERGE_NAME_FILE`/`MERGE_SHORT_OID`（`cpp:28-30`） | 仍在 `code_vcs.cpp` | merge 状态机在命令层，本轮不搬 |
| `code_vcs_tree_*` 方法 15 个 public | `Ccode_vcs_tree` | 见 §2.2 |
| `read_ident`/`collect_ancestors`/`find_merge_base`/`cmd_commit`/`cmd_log`/`cmd_rev_list` | `Ccode_vcs_commit` | 见 §2.3 |
| `load_index`/`save_index`/`rel_from_root`/`add_file`/`walk_add`/`walk_worktree`/`build_*`/`write_*`/`checkout_dirty`/`write_worktree_file`/`materialize_files`/`cmd_checkout` | `Ccode_vcs_tree` | 旧签名从 `Ccode_vcs` 删除 |

> 行号说明：左列为 P114 快照，右列为 P115 实现快照（2026-12-01 03:17:07）；以函数名确认。

### 2.7 build 源列表变化

- [build.ps1](../../ai/code-package/validation/build.ps1) 与
  [build_gen.ps1](../../ai/code-package/validation/build_gen.ps1) 的 `$sources` 各在
  `code_vcs_index.cpp` 与 `code_vcs.cpp` 之间追加 **2 行**：

```powershell
    (Join-Path $root 'src\code\code_vcs_tree.cpp'),
    (Join-Path $root 'src\code\code_vcs_commit.cpp'),
```

- 源文件总数 **30 → 32**（两个脚本一致；实现快照已落地，实测 build 源 32）。
- `src/code/Makefile` 用 `*.cpp` 通配，新增文件自动纳入，**无需改**。
- `winIWant/*.vcxproj` 不包含 `src/code/` 源列表（grep 无 `code_vcs.cpp` 条目），本轮无工程同步项。
- **动作表零改动**：`code_action.i`/`code_actiongen.cpp`/`actions.kdb`/`CODE_ACTION_COUNT`=21
  不变；`vcs` 仍 `BIT20`，子命令走 `run()` if/else；64 个壳类保持空壳。
- **头文件聚合**：`src/all/all_h_include.h` 不新增/删除壳类，worker 头不进全局包含表。

### 2.8 行数预算 / 实测

| 文件 | 拆分前（P114，3,804 快照） | 拆分后（P115，2026-12-01 03:17:07） | 变化 |
| --- | --- | --- | --- |
| `code_vcs.cpp` | **3,804** | **2,727** | −1,077（−28.3%） |
| `code_vcs.h` | **199** | **163** | −36 |
| `code_vcs_tree.h` | — | **101** | +101（新） |
| `code_vcs_tree.cpp` | — | **747** | +747（新） |
| `code_vcs_commit.h` | — | **73** | +73（新） |
| `code_vcs_commit.cpp` | — | **497** | +497（新） |
| `code_vcs_odb.*` | 1,307/137 | 1,307/137 | 0 |
| `code_vcs_refs.*` | 560/57 | 560/57 | 0 |
| `code_vcs_index.*` | 1,115/82 | 1,115/82 | 0 |
| **合计（12 个文件）** | **7,261**（8 个文件） | **7,566** | **+305（+4.2%）** |

- 净增 305 行 = 两个 worker 头的类声明 + 构造/析构/`my_init`/`my_size` + `cmd_*` 转发 +
  `#if CODE_VCS_*_TEST` 守卫 `main` 的样板；**没有新增业务语义**。
- `code_vcs.cpp` 仍 2,727 行，**远超** 104 §5.1 的 800 行阈值，P116 必须继续拆（§6）。

### 2.9 输出契约与行为冻结

| 面 | P115 后的契约 |
| --- | --- |
| `vcs_*` stdout 行 | **全部冻结**（P106–P114 smoke 543 条断言的逐字节/正则契约）；唯一新增是 `vcs help` 的 2 行守卫说明（commit/checkout 各 1 行） |
| `vcs_error:`/`vcs_warn:` stderr | 冻结；**新增**两条 `vcs_error: merge in progress (...)`（只在 merge 中间态出现，P114 之前该场景不报错） |
| 退出码 | 冻结（成功 0 / 失败 1）；守卫命中 exit 1 |
| `.code/` 文件 | 冻结：`objects/`、`refs/`、`HEAD`、`index`（文本 L1 / DIRC v2）、`logs/`、`MERGE_HEAD`/`MERGE_MSG`/`MERGE_NAME` 字节格式不变 |
| 对象 oid | 冻结：同 tree/parent/ident/message ⇒ 同 commit oid（P107 可复现性）；tree oid 由同一 `base_name_compare` 决定 |
| 动作表 / `main_return_value` | 冻结：`vcs` 仍 `BIT20`、`CODE_ACTION_COUNT`=21、`run()` 设返回码 |
| 平台 | Windows 分支实测；Linux 分支只编译未运行（P106–P114 同样限制） |

### 2.10 拆分不改的语义

1. **算法原样搬迁**：tree 排序/序列化、index 解析、ident 优先级、父链 BFS、第一父 merge base
   逐行搬移，不改逻辑；错误文本与判定顺序（除新增守卫外）保持原样。
2. **写序保持**：对象（odb）→ 工作区 → index → reflog → ref/HEAD 的 `lock+rename`；
   `merge_continue`/`cmd_merge` 的「先写对象、后写 ref、最后清 MERGE_*」顺序不变。
3. **merge 引擎只换内核调用**：`merge_abort` 用 `tree.materialize_files`、`merge_continue` 用
   `commit.read_ident` + `tree.write_index_tree` + `odb.build_commit_payload`、`cmd_merge` 用
   `commit.collect_ancestors/find_merge_base/read_ident` + `tree.checkout_dirty/write_files_tree/
   materialize_files`，逻辑（含 `--no-markers`/stage/回退消息）不变。

---

## 3. 守卫设计（merge 中间态）

### 3.1 判据：只认 `MERGE_HEAD`

```text
repo_dir = <repo_root>/.code
code_vcs_merge_in_progress(repo_dir) := code_vcs_file_exists(repo_dir/MERGE_HEAD)
```

- 判据唯一、无状态：`MERGE_HEAD` 存在即「merge 未完成」；不看 `MERGE_MSG`/`MERGE_NAME`，
  不看 index 是否还有 stage 1/2/3，不看工作区是否还有 `<<<<<<<` 标记。
- 因此「已 resolve 但还没 `merge --continue`」也仍被 commit/checkout 拒绝——这是有意的：
  收尾只允许 `merge --continue`（避免出现「先普通 commit 再 continue」的双提交）。
- 判据与 P113/P114 完全同源（旧 static `:861` 搬成 commit 模块 free function
  [code_vcs_commit.cpp:65](../../src/code/code_vcs_commit.cpp)）；`merge_abort`/
  `merge_continue`/两个守卫共用同一实现，不会出现「一处认 MERGE_HEAD、一处认 index」的分裂。
- `--no-markers` 冲突不写 `MERGE_HEAD`，因此守卫**不触发**，与 P110 整单拒绝语义一致。

### 3.2 `commit` 守卫（`Ccode_vcs_commit::cmd_commit`）

**判定顺序（P115 实现快照）**：

```text
1. 解析 -m/--message、-a/--all、--author、--date、未知选项、多余参数
   → usage 错误 priority 最高（即使 merge 进行中，缺 -m 仍先报 usage）
2. have_message 检查、message 长度 ≤ CODE_VCS_MAX_MESSAGE
3. vcs.find_repo() 失败 → "not a repository ..."
4. ★ code_vcs_merge_in_progress(vcs.repo_dir) 命中
      → vcs_error: merge in progress (use merge --continue or --abort)
      → return 1（不写任何对象/ref/index/工作区）
5. vcs.refs.read_head(...)
6. -a：tree.load_index → tree.walk_add(vcs.repo_root) → tree.save_index
7. read_ident（--author/--date/env/默认）
8. tree.write_index_tree（stage 0 index → tree 对象）
9. 旧 HEAD 读父 commit 校验 + build_commit_payload + odb.write_object("commit")
10. refs.update_ref_atomic（lock + reflog + rename）
```

**关键语义**：

1. **无副作用拒绝**：第 4 步在 `read_head`/`-a` 暂存/写 tree/写 commit/写 ref **之前**，
   守卫命中时仓库状态、`MERGE_*`、index、工作区全部不变；可随后 `merge --abort` 或
   `merge --continue`，也可先 `add` 解决再 continue。
2. **`-a` 不再破坏冲突态**：P114 的 `vcs commit -a -m x` 会把冲突标记重新 add 成 stage 0；
   P115 守卫先于 `stage_all` 分支，`-a` 不会执行。
3. **错误在 stderr**：`vcs_error: merge in progress (use merge --continue or --abort)`，
   stdout 不变，退出码 1（[code_vcs_commit.cpp:292-296](../../src/code/code_vcs_commit.cpp)）。
4. **不自动收尾**：守卫不做「把 MERGE_HEAD 作为第二父」的 git 式收尾；收尾唯一入口是
   `merge --continue`（§3.4）。
5. **help 同步**：`vcs help` 的 commit 条目追加一行
   `refused while .code/MERGE_HEAD exists (use merge --continue or --abort)`
   （[code_vcs.cpp:888-889](../../src/code/code_vcs.cpp)）。

### 3.3 `checkout` 守卫（`Ccode_vcs_tree::cmd_checkout`）

**判定顺序（P115 实现快照）**：

```text
1. args.size()==2 且 args[1] 非空、不以 '-' 开头 → 否则 usage: checkout <branch|commit>
2. vcs.find_repo() 失败 → "not a repository ..."
3. ★ code_vcs_merge_in_progress(vcs.repo_dir) 命中
      → vcs_error: merge in progress (use merge --abort)
      → return 1（不解析目标、不展开 tree、不做脏检查、不物化、不写 HEAD）
4. refs.resolve_checkout_target（分支/oid/detached）
5. odb.read_object_any + parse_commit + flatten_tree + filter_tree_files
6. checkout_dirty → dirty 则 "local changes would be overwritten"（P109 语义）
7. refs.head_tree_files + materialize_files（工作区 + .code/index）
8. write_head_atomic（分支 "ref: refs/heads/<name>\n" 或 detached oid + "\n"）
```

**关键语义**：

1. **分支与 detached 同等拦截**：守卫在目标解析之前，因此 `checkout master` 与
   `checkout <oid>` 都被拒绝；`checkout` 的首个错误是 merge 错误，而不是目标解析错误。
2. **无副作用**：脏检查、工作区物化、`.code/index` 重写、HEAD 写都不会发生；
   冲突中间态（工作区标记 + stage + `MERGE_*`）完整保留。
3. **错误文本独立于 commit**：`vcs_error: merge in progress (use merge --abort)`
   （[code_vcs_tree.cpp:696-700](../../src/code/code_vcs_tree.cpp)）——checkout 不能收尾
   merge，只能先 abort，因此提示只给 `--abort`。
4. **help 同步**：`vcs help` 的 checkout 条目追加一行
   `refused while a merge is in progress (use merge --abort first)`
   （[code_vcs.cpp:893-894](../../src/code/code_vcs.cpp)）。

### 3.4 `merge --abort` / `merge --continue` 照常可用

- 守卫**不在** `cmd_merge` 入口加：`cmd_merge` 先做参数互斥校验（`--abort`/`--continue`
  与 target/`-m`/`--ff-only`/`--no-ff`/`--no-markers` 互斥）、`find_repo()`，随后
  `abort_mode`/`continue_mode` 直接分发到 `merge_abort()`/`merge_continue()`
  （[code_vcs.cpp:2391](../../src/code/code_vcs.cpp) 起的 `cmd_merge`）；
- `merge_abort`：判 `MERGE_HEAD` 存在 → 读 HEAD tree → `tree.materialize_files` 恢复工作区/index
  → `code_vcs_merge_clear_state` 删三个状态文件 → `vcs_merge_abort=ok, files=N`。
  **不做 dirty 检查**（abort 的语义就是丢弃中间态，P113 起如此）。
- `merge_continue`：判 `MERGE_HEAD` 存在 + index 无 unmerged stage → 读 `MERGE_HEAD`/消息
  → `commit.read_ident` + `tree.write_index_tree` + `odb.build_commit_payload`（双父
  HEAD,MERGE_HEAD）→ `refs.update_ref_atomic` → 清 `MERGE_*` → `vcs_merge_continue=ok ...`。
- 因此用户路径唯一且闭环：**冲突 → 编辑 + `vcs add` → `vcs merge --continue`** 或
  **冲突 → `vcs merge --abort`**；`commit`/`checkout` 不再提供绕过路径。
- 实现轮实测（`smoke_new.log`）显示 P114 的 543 条（含 abort/continue 流程）零回归；
  Lead 新增的 2 条守卫断言安排在该流程的冲突态里先验证拒绝、再走 abort/continue。

### 3.5 守卫之外仍可用的命令

| 命令 | merge 中间态下 | 说明 |
| --- | --- | --- |
| `vcs add <path>` | **可用** | 解决冲突的唯一显式入口（逐路径替换 stage 1/2/3 为 stage 0） |
| `vcs status [--porcelain]` | 可用 | 冲突行 `UU/AA/DU/UD` + `conflicts=N`（P114） |
| `vcs diff [--cached]` | 可用 | 按 stage 0 / 工作区视图 diff（P114 边界） |
| `vcs log` / `rev-list` / `cat-file` / `rev-parse` | 可用 | 只读历史/对象 |
| `vcs ls-files --stage` / `read-tree` | 可用 | 查看 stage 1/2/3（P112/P113） |
| `vcs branch` / `tag` | 可用 | 读/建 ref；不触碰 merge 状态 |
| `vcs write-tree` | 可用 | 按 stage 0 写 tree（不含未解决 stage） |
| `vcs merge --abort` / `--continue` | 可用 | §3.4 |
| `vcs merge <new-target>` | **未拦截**（限制） | P115 只守卫 commit/checkout；进行中再发起合并可被 clean/ff 路径清掉旧状态（git 会拒绝；见 §5 #6） |
| `vcs commit` / `vcs checkout` | **拒绝** | 本轮守卫对象 |

### 3.6 与 git 语义的差异（如实）

1. **commit 是「拒绝」不是「收尾」**：git 的 `commit` 在冲突解决后会自动以 `MERGE_HEAD`
   为第二父完成合并；本实现要求显式 `merge --continue`，`commit` 永远拒绝。
2. **没有 `commit --no-edit`/编辑器**：消息只能来自冲突时的 `-m`（`MERGE_MSG`）或默认规则，
   守卫态下也无法用 commit 改消息（P114 限制延续）。
3. **没有 `MERGE_MODE`/`ORIG_HEAD`**：守卫只依赖 `MERGE_HEAD` 单文件。
4. **checkout 无 `--ours/--theirs`/`--merge`**：冲突态一律拒绝，不提供三路 checkout。
5. **`merge <new-target>` 不拒绝**：git 报 `You have not concluded your merge`；本实现仍会
   从当前 HEAD 尝试合并（限制，P116 建议补）。
6. **手写/损坏的 `MERGE_HEAD`**：只要文件存在就拦截 commit/checkout；`merge --continue`
   会进一步校验其内容（非法 oid 报 `invalid MERGE_HEAD`，非 commit 报
   `MERGE_HEAD is not a commit`，P114 行为）。

### 3.7 守卫输出契约

| 场景 | stdout | stderr | 退出码 | 仓库副作用 |
| --- | --- | --- | --- | --- |
| merge 进行中 `vcs commit -m x` | —（无新增行） | `vcs_error: merge in progress (use merge --continue or --abort)` | 1 | 无（不写对象/ref/index/工作区） |
| merge 进行中 `vcs commit -a -m x` | — | 同上 | 1 | 无（`-a` 暂存不执行） |
| merge 进行中 `vcs checkout <target>` | — | `vcs_error: merge in progress (use merge --abort)` | 1 | 无（不解析目标/不物化/不写 HEAD） |
| merge 进行中 `vcs merge --abort` | `vcs_merge_abort=ok, files=N` | — | 0 | 工作区/index 回 HEAD 树，删 `MERGE_*` |
| merge 进行中 `vcs merge --continue`（未解决） | — | `vcs_error: unmerged index entries remain` | 1 | 无（P114 语义） |
| merge 进行中 `vcs merge --continue`（已解决） | `vcs_merge_continue=ok commit=<oid> parents=2 files=N` | — | 0 | 双父 commit + 原子 ref + 清 `MERGE_*` |

---

## 4. 验证

### 4.1 门禁表（Lead 集成实测回填）

| 门禁 | 期望 | 实测 |
| --- | --- | --- |
| `powershell -File ai\code-package\validation\build.ps1` | 0 error / 0 warning（**32 源**） | `<!-- LEAD: build 0/0 -->` |
| `powershell -File ai\code-package\validation\build_gen.ps1` | 0 error / 0 warning（32 源 + 生成动作表） | `<!-- LEAD: build_gen 0/0 -->` |
| `powershell -File ai\code-package\validation\smoke.ps1` | 543 + 2 = **545**，fail=0 | `<!-- LEAD: pass=545 fail=0 -->` |
| `python ai\code-package\tools\action_diff.py` | 20/20/20 不变（不动动作表） | `<!-- LEAD: action_diff=ok actions=20 enum_bits=20 table_words=20 -->` |
| `powershell -File ai\code-package\validation\vcs_oracle.ps1` | 既有对象对拍结果不变（无 git 则 skipped） | `<!-- LEAD: vcs_oracle=ok objects=... blob=ok tree=ok commit=ok -->` |
| 旧/新 exe 差分（§4.3） | P114 适配后 **102 命令步 0 差异**（help 步排除） | `<!-- LEAD: 回填命令步数与差异数 -->` |
| `python ai\code-package\tools\capability_check.py` | `total=35 supported=35 partial=0 planned=0` | `capability=ok total=35 supported=35 partial=0 planned=0`（本文实测，2026-12-01） |
| `python ai\code-package\tools\doc_links_check.py` | broken=0（本文加入后） | `<!-- LEAD: doc_links=ok files=117 links=... broken=0 -->` |
| P106–P114 旧 vcs 断言 | 45 条全绿（`help vcs usage` 起） | `<!-- LEAD: 45/45 -->` |
| 独立编译（win + linux 目标） | `build.ps1` 32 源 0 warning；3 个新增/修改 `.cpp` 的 `x86_64-linux-musl` 单文件编译 0 warning | `<!-- LEAD: 实现轮独立编译结果 -->` |

### 4.2 smoke 新增 2 条（预期，Lead 写入 `vcsRepo7` 冲突段）

在 [smoke.ps1](../../ai/code-package/validation/smoke.ps1) 既有 `vcsRepo7` 冲突场景
（P113/P114 的 10 条断言，[:1438](../../ai/code-package/validation/smoke.ps1) 起）**冲突态里、
`vcs merge --abort` 之前**接续 2 条；预期 **543 + 2 = 545**：

| # | 建议断言标签 | 构造 | 断言内容（字面量按实现快照） |
| --- | --- | --- | --- |
| 1 | `vcs commit merge guard` | 默认 `vcs merge conf` 冲突后（`MERGE_HEAD` 存在、index 有 stage 1/2/3），直接 `vcs commit -m guard` | exit ≠0 且输出含 `vcs_error: merge in progress (use merge --continue or --abort)`；`Test-Path .code\MERGE_HEAD` 仍 True |
| 2 | `vcs checkout merge guard` | 同上冲突态，`vcs checkout master` | exit ≠0 且输出含 `vcs_error: merge in progress (use merge --abort)`；冲突标记/`MERGE_HEAD` 仍在 |

- 两条断言放在 abort 之前，可以同时证明「守卫拒绝」与「abort/continue 仍可用」：
  随后既有 `vcs merge abort`（[:1445-1446](../../ai/code-package/validation/smoke.ps1)）必须继续通过。
- 守卫错误走 stderr；smoke 的 `Run` 同时捕获 stdout/stderr（P106 起），断言用 `-match` 子串。
- 不替换任何旧断言，纯新增 2 条；`Check` 计数 543 → 545。

### 4.3 旧/新差分（≥100 步）

**方法**（沿用 P111 §5.3 的双跑框架，[108-p111-engine-split.md](108-p111-engine-split.md)）：

1. **保留旧 exe**：P114 门禁通过的 `code_cli.exe`（2026-12-01 03:04:33）复制为
   `code_cli_old.exe`；新 exe 由 P115 源构建（`build_new.log: [build] ok`）。
2. **同一工作区双跑**：差分脚本按顺序执行「写文件 / 写二进制 / vcs 命令」步骤，每一步
   分别喂给 old/new 两个 exe，记录 stdout 字节、stderr 字节、退出码与捕获的 64-hex oid。
3. **P111 原序列不能直接复用**：P111 的 `diff.ps1`（111 步 = 101 命令步 + 9 写文件步 +
   1 二进制步）在 #82 `vcs merge topic` 之后直接继续 commit/checkout；P113+ 的该 merge 是
   **冲突**并留下可恢复中间态，旧 exe（P114，无守卫）会继续单父 commit/checkout，新 exe
   （P115）按设计拒绝，于是首次双跑出现 **15 处差异**：
   `#5`（`vcs help` 新增 2 行）与 `#87/#90/#93/#94/#97/#99–#102/#105/#106/#108–#110`
   （守卫拒绝导致后续序列分叉）。这是**预期的行为变化，不是拆分回归**——smoke 543 条零回归，
   无 merge 中间态的路径逐字节一致（实现轮 `diff_full_out.txt` 实测 15 处 DIFF）。
4. **P115 适配（实现轮 `diff_p114.ps1`）**：
   - 在 #82 冲突 merge 后插入 `vcs merge --abort`（旧/新两侧都是 P113+ 冲突态，abort 后
     回到同一干净状态再继续，脚本内 `@99` token 相应改为 `@100`）；
   - `vcs help` 步仍执行但**不计入差异**（`help_steps_excluded=1`；2 行守卫说明属设计内变化）；
   - 比较逻辑、stdout/stderr/退出码判据不变。
5. **场景清单（适配后 112 步 = 102 命令步 + 9 写文件步 + 1 二进制步）**：覆盖 P106–P114
   全部 vcs 能力面：init/hash-object/cat-file（blob/tree/commit/tag）/
   rev-parse/status（三态与非法选项）/diff（worktree/cached）/add（文件/目录/`.code`/缺失）/
   write-tree/commit（`-m`/`--author`/`--date`/`-a`/usage）/log/rev-list（`--max-count` 两种写法）/
   branch（建/重名/非法名）/tag（轻量/annotated/重名）/checkout（分支/oid/脏拒绝）/
   merge（ff/up-to-date/三方/冲突/`--ff-only`/`--no-ff`/`--no-markers`/`--abort`/`--continue`、
   双父 commit、status 冲突码 UU/AA/DU/UD）/read-tree/ls-files（含损坏 index 与缺失文件）。
   判据：stdout 逐字节、stderr 逐字节、退出码全同，**differences=0**。
   正式结果：`<!-- LEAD: p111_diff cmd_steps=102 total_steps=112 differences=0 help_steps_excluded=1 -->`。
6. **守卫不进差分**：commit/checkout 守卫是 P115 有意的行为变化，由 smoke 新增 2 条断言覆盖
   （§4.2）；差分只证明「非守卫路径」零回归。
7. **覆盖边界（如实）**：差分只证明命令序列级行为一致，不覆盖并发（同 ref 两进程）、
   崩溃窗口（kill 在 rename 前）、文件系统差异（大小写/长路径/非 ACP 字符）与
   `vcs help` 的预期变化；脚本目前只在 `%TEMP%\p115`，固化见 §6 #8。

### 4.4 本文实测（文档轮，doc-worker39，2026-12-01）

- `capability.json` 改后 `python -c "import json; json.load(...)"` 通过：`json_ok items=35`，
  `vcs-object-store` note 末尾为 `; P115 tree/commit split`；
- `python ai\code-package\tools\capability_check.py`：
  `capability=ok total=35 supported=35 partial=0 planned=0`；
- `python ai\code-package\tools\doc_links_check.py`（本文加入前）：`doc_links=ok files=116 links=1195`；
  加入后由 Lead 回填 broken=0；
- 基线只读核对：`code_vcs.cpp` **3,804 行**、`code_vcs.h` **199 行**；`index/odb/refs`
  六个文件 1,115/82、1,307/137、560/57 不变；smoke [smoke.ps1](../../ai/code-package/validation/smoke.ps1)
  `Check` 断言 **543**；build/build_gen 源列表 **30** → 实现快照 **32**；
- **P115 实现快照**（2026-12-01 03:17:07，工作区、未提交；实现轮 split3-worker 落地）：
  `code_vcs.cpp` **2,727**、`code_vcs.h` **163**、`code_vcs_tree.cpp/.h` **747/101**、
  `code_vcs_commit.cpp/.h` **497/73**；build 源 32；
- 以下为实现轮自测证据（实现轮/Lead 回填正式结果，非本文件门禁）：
  `%TEMP%\p115\build_new.log` = `[build] ok`；`%TEMP%\p115\smoke_new.log` 末行 =
  `code-cli: pass=543 fail=0`；3 个新增/修改 `.cpp`（`code_vcs.cpp`/`code_vcs_tree.cpp`/
  `code_vcs_commit.cpp`）的 win/linux 独立编译对象已产出
  （`compile_*_win.o`/`compile_*_linux.o`，2026-12-01 03:17:48–03:18:17）；
  差分脚本 `diff.ps1`（111 步/101 命令步）已双跑：首次 15 处差异全部来自 `vcs help` 2 行与
  守卫拒绝（#5/#87/#90/#93/#94/#97/#99–#102/#105/#106/#108–#110，属预期行为变化）；
  P114 适配脚本 `diff_p114.ps1`（插入 `merge --abort` + help 步排除，预期 112 步/102 命令步
  0 差异）已生成，官方结果由 Lead 重跑回填。

### 4.5 待 Lead 回填清单

1. `build.ps1`/`build_gen.ps1` 0 error / 0 warning（**32 源**）官方结果；
2. `smoke.ps1` 新增 2 条守卫断言后的 **pass=545 fail=0**、2 条标签/字面量；
3. §4.3 旧/新差分官方结果（`diff_p114.ps1`：102 命令步 0 差异，`help_steps_excluded=1`；
   P111 原序列的 15 处差异为预期行为变化，不作为门禁）；
4. `action_diff` 20/20/20、`vcs_oracle.ps1` 不变、Linux 分支编译 0 warning；
5. `doc_links` broken=0 与 capability note 集成后复查（35/35/0/0）；
6. 最终实现行数/行号确认（P115 快照：2,727/163/747/101/497/73；若实现轮继续修补则以代码为准）。

---

## 5. 限制（如实）

1. **只拆了 2 个 worker（累计 5/10）**：104 §5.2 的 10 个里已落 `Odb`/`Refs`/`Index`（读侧）/
   `Tree`/`Commit`；`Repo/Status/Rev/Util/Walk` 未拆，merge 状态机与 diff 也不在 10 个名单内
   但同样仍在命令层。`code_vcs.cpp` 拆分后仍 **2,727 行**（远超 800 阈值），P116 必须继续。
2. **命令层仍是唯一输出点，但 worker 子命令体也打印 stdout**：`Ccode_vcs_commit::cmd_commit/
   cmd_log/cmd_rev_list` 与 `Ccode_vcs_tree::cmd_checkout` 直接 `printf` `vcs_*` 行，
   与 104 §5.1「worker 不实现 `deal_cmd`、不打印 CLI 行」的原始约定**有偏差**。
   取舍：为保证输出逐字节冻结，把子命令体整体搬走比「只搬内核 + 命令层保留全部 printf」
   改动更小；代价是 worker 有了输出职责。命令层保留同名薄包装（`Ccode_vcs::cmd_*`）。
3. **worker 子命令体与命令对象耦合**：`cmd_xxx(args, Ccode_vcs &vcs)` 通过引用回调
   `vcs.find_repo()/vcs.refs/vcs.tree/vcs.repo_dir`（commit 的 `-a` 用 `vcs.tree`），
   worker 头前向声明 `class Ccode_vcs;`、`.cpp` include `code_vcs.h`。这是**受控的反向依赖**：
   worker 不持有命令对象、不访问其私有状态，但「worker 可独立编译/单测」的纯度下降。
   若 P116 拆 merge worker，应把「读 HEAD/写 ref/index」抽成显式参数或 `Ccode_vcs_work` 上下文，
   消除该反向边。
4. **commit 构造存在两条路径**：`Ccode_vcs_commit::cmd_commit` 走
   `commit.build_commit_payload`（包装 odb），而 `merge_continue`/`cmd_merge` 仍直接
   `this->odb.build_commit_payload`（[code_vcs.cpp:2368](../../src/code/code_vcs.cpp)、
   [:2566-2570](../../src/code/code_vcs.cpp) 附近）。两者产物字节相同（同 odb 实现），
   但入口不统一；P116 拆 merge worker 时应统一到 commit 层。
5. **tree worker 不写二进制 DIRC stage**：`save_index` 只写文本 L1；冲突态 DIRC v2 的
   stage 1/2/3 仍由命令层 `merge_conflict_state` + `Ccode_vcs_index::save_binary_index` 直接写
   （与 P113/P114 一致）。index 写侧 worker 未拆（§6 #2）。
6. **守卫只覆盖 commit/checkout**：merge 进行中再次 `vcs merge <new-target>` 不被拒绝
   （git 会拒绝并在 clean/ff 成功路径清旧状态）；`vcs checkout -b`/分支创建等也不拦截。
   本轮范围按 P114 §6 #2 最小化，不扩大。
7. **守卫是拒绝不是自动收尾**：不支持 `commit --no-edit` 的 git 式合并收尾，也不支持
   `MERGE_MODE`/`ORIG_HEAD`；用户必须走 `merge --continue`/`merge --abort`（§3.6）。
8. **守卫判据只看 MERGE_HEAD**：手工创建的 `MERGE_HEAD` 会拦截 commit/checkout；
   resolved 但未 continue 的状态也继续拦截；没有「工作区是否仍含冲突标记」的检查
   （P114 §5 #5 延续）。
9. **merge 引擎仍在命令层**：`merge_file_content`/`merge_files`/`merge_conflict_state`/
   `merge_abort`/`merge_continue`/`cmd_merge` 约 900 行仍在 `Ccode_vcs`；本轮只把其内核调用
   改为 `tree.*`/`commit.*`，算法/写序/错误文本不变（也是差分能 0 差异的前提）。
10. **status/diff/rev 未拆**：`status_porcelain`/`walk_status`/`cmd_status`/`cmd_diff` 仍在
    命令层；`walk_worktree`/`load_index` 已委托 tree，但三区比较与 diff 输出未迁移。
11. **文本 L1 index 仍是默认写格式**：拆分不改 P113/P114 的「冲突态 DIRC v2、解决完回 L1 文本」
    双格式策略；index v2 写侧/stat cache 仍是 P116+。
12. **行数不是契约**：`code_vcs.cpp ≤ 2,700` 级别是实现目标（当前 2,727）；实际值以代码为准。
13. **差分覆盖有限**：旧/新差分只证明「≥100 步命令序列行为一致」，不覆盖并发、崩溃窗口、
    文件系统差异（§4.3 #6）；`vcs help` 的 2 行差异是有意的预期差异，不是回归。
14. **平台未验证**：Linux 分支只编译未运行；CRLF、长路径/非 ACP 字符受 P106–P114 同样限制。
15. **不落 SQL / 不联动 tree-opt / 不改动作表**：P115 不新增 `code_v3_*` 表；`vcs` 仍 `BIT20`；
    64 个壳类保持空壳；不新增 oracle 脚本（差分脚本目前只在 `%TEMP%\p115`，固化见 §6 #8）。
16. **文档索引/归档未同步**：README/DEVELOPER-GUIDE/AGENTS §5/104 §7/108–111 §7 的 smoke/
    capability/文档索引数字由 Lead 集成时统一回填（本文写域外）。
17. **实现轮自测不是正式门禁**：§4.4 的 build/smoke/差分快照由实现轮与 Lead 回填；
    官方 build/smoke/oracle 以 `<!-- LEAD: -->` 为准。

---

## 6. P116 建议

1. **diff3 base 段（P113 遗留）**：把 2-way 标记升级为可选 `||||||| base` 段
   （`merge.conflictStyle=merge|diff3|zdiff3`、`--conflict-style`），补 `merge-file` 的
   ZEALOUS_ALNUM 对齐；冲突态 index 已有 stage 1（base），实现条件成熟。
2. **index worker（写侧）**：把 `save_index`/冲突态 DIRC v2 写/`add` 的 stage 处理、stat cache、
   `ls-files -u/--unmerged`、`index --upgrade` 收进 `Ccode_vcs_index`，统一文本/二进制两种
   编码；为 `diff` 未合并条目三侧输出铺路。
3. **merge worker**：把 `merge_file_content`/`merge_files`/`merge_conflict_state`/
   `merge_abort`/`merge_continue`/`cmd_merge` 拆成 `Ccode_vcs_merge`（或 merge/diff 两个），
   依赖 `commit`（merge base/commit 构造）+ `tree`（写树/物化）+ `index`（stage）；
   命令层只留分发与 `--abort/--continue` 参数校验。
4. **rebase / cherry-pick**：复用本轮 commit/tree worker 骨架，引入 `CHERRY_PICK_HEAD`/
   `REBASE_HEAD` 状态文件与单父重放；`--continue/--skip/--abort` 三入口与 merge 共享
   状态清理/输出契约；同时把本轮守卫扩展为「进行中 rebase/cherry-pick 拒绝 commit/checkout」。
5. **守卫补全**：`merge <new-target>` 进行中拒绝、`commit --no-edit` 收尾（或明确继续拒绝）、
   `MERGE_MODE`/`ORIG_HEAD`、`checkout --ours/--theirs`、`add -u` 自动 stage 已解决路径。
6. **status/rev/walk/util/repo worker**：按 104 §5.2 继续拆，目标 `code_vcs.cpp` 降到 800 行内；
   顺带统一 `CcodeVcs*` 命名（104 决策与本实现 `Ccode_vcs_*` 的偏差，见 §1.5）。
7. **worker 反向依赖治理**：把 `cmd_xxx(args, Ccode_vcs &vcs)` 的回调改为显式上下文
   （refs/tree/index 引用或 `Ccode_vcs_work` 小对象），让 worker 子命令体不再 include
   `code_vcs.h`；同时决定「worker 是否允许打印 stdout」并把结论写回 104 §5.1。
8. **差分/单测固化**：把 `%TEMP%\p115\diff_p114.ps1`（P114 适配：冲突 merge 后 abort、
   help 步排除，102 命令步）与 P111 原脚本 `diff.ps1` 一起固化为
   `ai/code-package/validation/vcs_split_diff.ps1`（old-exe 缺失时 skipped），纳入
   `tools_check`；`CODE_VCS_TREE_TEST`/`CODE_VCS_COMMIT_TEST` 守卫 `main` 补
   tree 排序/物化、ident 优先级、父链、守卫场景的单测。
9. **文档/归档同步**：README/DEVELOPER-GUIDE/AGENTS §5/104 §7/108–111 §7 的 smoke 545、
   capability note、文档索引 01–112 统一回填；本文的行数表在 P116 落地后再核对一次。

---

## 7. 版本

| 项 | 值 |
| --- | --- |
| 轮次 | **P115**（`Ccode_vcs_tree`/`Ccode_vcs_commit` worker 拆分 + `commit`/`checkout` 的 MERGE_HEAD 守卫：拒绝无副作用、abort/continue 可用；`vcs help` +2 行；build 源 30 → 32） |
| 新增 | `doc/code-database/112-p115-tree-commit-split.md`（本文，doc-worker39，task-108） |
| 修改 | `ai/code-package/validation/capability.json`：`vcs-object-store` note 追加 `; P115 tree/commit split`（条目 35 不变，35/35/0/0） |
| 实现（写域外，P115 快照 2026-12-01 03:17:07） | 新增 `src/code/code_vcs_tree.{h,cpp}`（101/747 行）、`src/code/code_vcs_commit.{h,cpp}`（73/497 行）；修改 `src/code/code_vcs.h/.cpp`（163/2,727 行）；`build.ps1`/`build_gen.ps1` 各 +2 源；`smoke.ps1` 由 Lead 加 2 条守卫断言；最终行号以代码为准 |
| capability_check | `capability=ok total=35 supported=35 partial=0 planned=0`（doc-worker39 实测，2026-12-01） |
| doc_links_check | `<!-- LEAD: doc_links=ok files=117 links=... broken=0 -->`（本文加入前基线：files=116 links=1195） |
| smoke | 543 + 2 = **545**（`<!-- LEAD: pass=545 fail=0 -->`；Lead 集成 smoke.ps1 后回填） |
| build | `<!-- LEAD: build/build_gen 0 error 0 warning，32 源 -->` |
| 旧/新差分 | `<!-- LEAD: diff_p114 102 命令步 0 差异（help 步排除；P111 原序列 15 处预期差异） -->` |
| vcs_oracle | `<!-- LEAD: vcs_oracle=ok ...（无 git 则 skipped，不算失败） -->` |
| 实现轮自测 | `<!-- LEAD: 回填实现轮自测（build ok / smoke 543/543 / win+linux 独立编译） -->` |
| commit | `<!-- LEAD: 一行英文 ≤72 字符 -->` |
| tag | `code-package-p115`（Lead 决定是否推送） |
| 实测时间/环境 | 2026-12-01（Asia/Shanghai），Windows + Python 3.12；capability/doc_links 由 doc-worker39 实测；P115 实现由 split3-worker 落地、Lead 集成；行号以函数名为准 |
