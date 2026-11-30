# 113 P116：`Ccode_vcs_merge` worker 拆分与 diff3 冲突段

> **轮次**：P116 = P115 §6 的「merge worker」（[112-p115-tree-commit-split.md](112-p115-tree-commit-split.md)
> §6 #3）与「diff3 base 段」（同文档 §6 #1）的最小落地；继续
> [104-p107-code-folder-audit.md](104-p107-code-folder-audit.md) §5.2 的 `Ccode_vcs` worker 拆分路线
> （原 10 个 worker 名单之外新增 merge 层；P115 已落 Tree/Commit 第 5/6 个）。
> **任务**：P115 后 `code_vcs.cpp` **2,727 行**里 merge 相关代码仍有 **1,388 行**（口径见 §1.1）：
> P110 行级三方合并、P113 xdiff marker 移植、P113/P114 冲突态与 `merge --abort/--continue`、
> `cmd_merge` 全部与命令层同文件。本轮做两件事：
> (a) 把上述 merge 引擎拆成 **`Ccode_vcs_merge`**（`code_vcs_merge.h/.cpp`），命令层只留分发、
> help、index/tree/commit/refs 编排与 `cmd_merge` 薄包装；
> (b) 给冲突标记加**可选 diff3 段**：`VCS_MERGE_CONFLICT_STYLE=diff3` 时在 `<<<<<<< ours` 与
> `=======` 之间插入 `||||||| base` + base preimage；**默认 2-way marker 逐字节不变**。
> **写域**：本文只新增；`ai/code-package/validation/capability.json` 只在 `vcs-object-store` 的 note
> 末尾追加 `; P116 merge worker/diff3`（条目数 35 不变，仍 35/35/0/0）。
> `src/code/code_vcs_merge.{h,cpp}`、`src/code/code_vcs.{h,cpp}`、
> [build.ps1](../../ai/code-package/validation/build.ps1)/[build_gen.ps1](../../ai/code-package/validation/build_gen.ps1)、
> [smoke.ps1](../../ai/code-package/validation/smoke.ps1) 由 P116 实现轮（merge-worker）与 Lead 改，
> 本文不越界。
> **证据**：P115 基线（commit `b107ac41`，2026-12-01 03:49:25）`code_vcs.cpp` **2,727 行**、
> `code_vcs.h` **163 行**，`code_vcs_tree.cpp/.h` 747/101、`code_vcs_commit.cpp/.h` 497/73、
> `code_vcs_index` 1,115/82、`code_vcs_odb` 1,307/137、`code_vcs_refs` 560/57；smoke **545** 条
> （[smoke.ps1](../../ai/code-package/validation/smoke.ps1) 的 `Check` 断言总数，本文实测）；build 源列表 **32**。
> P116 实现轮已于 2026-12-01 **04:01** 在**工作区落地**（未提交）：本文按实现快照核对，
> 快照行数 `code_vcs_merge.cpp` **1,487 行**、`code_vcs_merge.h` **108 行**、
> `code_vcs.cpp` **1,367 行**、`code_vcs.h` **153 行**；build 源列表 **33**；
> **行号以函数名为准**，正式门禁数字（build/smoke/oracle/差分）用 `<!-- LEAD: ... -->` 占位。
> **输出契约**：默认 merge 的**全部 `vcs_*` stdout 行、stderr 行、退出码、`.code/` 字节格式与工作区
> 冲突标记逐字节冻结**；本轮 stdout 唯一新增是 `vcs help` 的 **1 行** marker-style 说明
> （[code_vcs.cpp:211](../../src/code/code_vcs.cpp)），stderr 唯一新增是**非法**
> `VCS_MERGE_CONFLICT_STYLE` 值的报错（[code_vcs_merge.cpp:72-73](../../src/code/code_vcs_merge.cpp)）；
> `VCS_MERGE_CONFLICT_STYLE=diff3` 只改变冲突**文件内容**的 marker 段，stdout/退出码/index stage/
> 状态文件不变。

---

## 0. 结论摘要

1. **新 worker 落地**：`Ccode_vcs_merge`（`code_vcs_merge.h/.cpp`，**108 / 1,487 行**）承载
   P110 行级三方合并（LCS + oversized prefix/suffix 回退）、P113 marker 引擎（git `xdl_do_merge`
   移植）、P113/P114 冲突态、`merge --abort`/`merge --continue` 与 `cmd_merge`；它是
   `: public Object`、单类单文件、**不实现 `deal_cmd`、不进动作表**（104 §5.2 约定延续）。
2. **命令层显著瘦身**：`code_vcs.cpp` **2,727 → 1,367 行**（−1,360 行，−49.9%）、
   `code_vcs.h` **163 → 153 行**（−10 行）。`code_vcs*.{h,cpp}` 由 **12 个文件 7,566 行**变为
   **14 个文件 7,791 行**，净增 **225 行**（+2.97%）全部是 worker 类声明、构造/析构/`my_init`、
   `cmd_merge` 转发与 `#if CODE_VCS_MERGE_TEST` 守卫 `main` 样板，**没有新增合并语义**。
3. **切分线**：merge = 「**三份 blob payload → 干净结果 / 冲突标记 → 冲突中间态 → 收尾**」的决策层；
   tree/commit/refs/index/odb 五个 worker **原样不动**，merge 只用它们的指针。命令层保留
   `merge_index_stages`（被 add/status/continue 三方共用）、`status`/`diff`/`branch`/`tag`/`add`/
   17 个子命令分发与 help。
4. **组合而非继承**：`Ccode_vcs` 用**值成员**持有 `Ccode_vcs_merge merge;`
   （[code_vcs.h:109](../../src/code/code_vcs.h)）；`merge` 持 `odb*/refs*/index*/tree*/commit*`
   五个指针（[code_vcs_merge.h:71-75](../../src/code/code_vcs_merge.h)），在 `Ccode_vcs::my_init`
   统一接线（[code_vcs.cpp:97-101](../../src/code/code_vcs.cpp)）；`sync_repo` 把
   `cwd/repo_root/repo_dir` 发布给 merge（[code_vcs.cpp:130-132](../../src/code/code_vcs.cpp)）。
5. **委托方向（命令层 → worker）**：`run()` 的 `merge` 分支仍是
   `ret = this->cmd_merge(args)`（[code_vcs.cpp:171](../../src/code/code_vcs.cpp)），
   `Ccode_vcs::cmd_merge` 是 `this->merge.cmd_merge(args, *this)` 的薄包装
   （[code_vcs.cpp:1233-1235](../../src/code/code_vcs.cpp)）。merge 内部反向用到命令对象的只有
   `vcs.find_repo()` 与 `vcs.merge_index_stages()`（[code_vcs_merge.cpp:1177](../../src/code/code_vcs_merge.cpp)；
   P115 §5 #3 的受控反向边**部分保留**，见 §5 #6）。
6. **diff3 段触发**：环境变量 **`VCS_MERGE_CONFLICT_STYLE`**：unset / 空串 / `merge` → P113 2-way
   逐字节不变；`diff3` → 加 base 段；**其他值一律拒绝**（`vcs_error: invalid VCS_MERGE_CONFLICT_STYLE:
   <value> (must be diff3 or merge)`、exit 1），不静默回退（[code_vcs_merge.cpp:57-75](../../src/code/code_vcs_merge.cpp)）。
7. **diff3 段格式**：`<<<<<<< ours` / ours hunk / **`||||||| base`** / base preimage（
   `region.i0/.chg0`）/ `=======` / theirs hunk / `>>>>>>> <target>`，marker 行固定 LF；
   标签沿用 P113 的 `ours`/`<target>`，base 段标签固定 `base`（与 git 的 `||||||| <abbrev-oid>` 不同，
   见 §3.5）。
8. **diff3 ≠ 只加一段**：git 的 `XDL_MERGE_DIFF3` 把 marker 级别降到 **`XDL_MERGE_EAGER`**
   （不再 refine 冲突、不再合并 ≤3 行间隔的冲突块），本实现按同一规则：`merge_records(..., refine=!diff3)`
   （[code_vcs_merge.cpp:512/603-607](../../src/code/code_vcs_merge.cpp)、
   [:687](../../src/code/code_vcs_merge.cpp)）。因此同一对分支的 diff3 冲突块划分可能与默认 2-way
   不同（实测示例见 §3.3），与 git diff3 **同分组**。
9. **边界情形沿用 P113**：add/add 的 diff3 base 段为**空段**（输出 `||||||| base` 后直接
   `=======`，与 git 结构一致）；delete/modify、二进制冲突**不写 marker**（工作区保留存活侧/ours）；
   `--no-markers`、clean merge、fast-forward **不读取** style 变量；whole-file marker 兜底在 diff3 下
   把**整个 base 文件**放进 base 段（[code_vcs_merge.cpp:634-663](../../src/code/code_vcs_merge.cpp)）。
10. **merge 决策不变**：clean/conflict 的文件级判定、行级合并结果、index stage 1/2/3、
    `MERGE_HEAD/MERGE_MSG/MERGE_NAME`、abort/continue 的写序与输出全部不变；diff3 仅影响
    冲突文件写入工作区的**标记内容**（marker 内容不进对象库，P113 契约延续）。
11. **build / smoke 预期**：`build.ps1`/`build_gen.ps1` 源列表 **32 → 33**（各 +1 行
    `code_vcs_merge.cpp`）；既有 smoke **545** 零回归 + Lead 新增 **4** 条 diff3/拆分断言 = **549**
    （`<!-- LEAD: pass=549 fail=0 -->`）。**合同写「32→34」为偏差**：P116 只新增一个源文件（见 §1.5 #1）。
12. **help 变化 1 行**：`vcs help` 的 merge 条目后追加
    `conflict marker style: VCS_MERGE_CONFLICT_STYLE=diff3 adds a "||||||| base" section`
    （[code_vcs.cpp:211](../../src/code/code_vcs.cpp)），是 default 路径唯一的 stdout 变化；
    旧/新差分需把 `vcs help` 步排除（沿用 P115 §4.3 做法，见 §4.4）。
13. **与 git 对拍**：合同写「git `merge -X diff3`」，但本机 git 2.45.2 实测 **`git merge -X diff3`
    直接报 `fatal: unknown strategy option: -Xdiff3`**、`git merge --conflict=diff3` 报
    `error: unknown option`；正确触发是 **`git -c merge.conflictStyle=diff3 merge <branch>`**
    （或单文件 `git merge-file --diff3`）。按后者的实测对照见 §4.3，本文如实记录合同口径偏差。
14. **不做**（P117+，见 §6）：index 写侧 worker、status/rev/walk/util/repo worker、
    rebase/cherry-pick、remote fetch/push、`merge.conflictStyle` 配置读取、`zdiff3`、
    `merge <new-target>` 进行中守卫、CRLF marker。`code_vcs.cpp` 仍 **1,367 行**，**远超**
    104 §5.1 的 800 行阈值，拆分必须继续。

---

## 1. 背景

### 1.1 P115 之后：merge 仍是命令层最大块

P106–P115 在 [src/code/code_vcs.cpp](../../src/code/code_vcs.cpp) 里依次落了对象库/命令（P106/P107）、
三区 status/diff/rev-list（P108）、branch/tag/checkout（P109）、merge（P110）、Odb/Refs 拆分（P111）、
index v2 读取（P112）、diff3 冲突标记 + stage（P113）、`merge --continue` 与冲突态 status（P114）、
tree/commit worker 拆分与 MERGE_HEAD 守卫（P115）。到 P115 结束，命令层仍混着 merge 的全部实现
（行号为 P115 快照 `code_vcs.cpp`）：

| # | merge 块 | P115 落点（`code_vcs.cpp`） | 约行数 |
| --- | --- | --- | --- |
| 1 | merge 宏/常量（usage、行数上限、MERGE_MSG/NAME、short oid、gap=3） | `:24-31` | 8 |
| 2 | P110 行级三方合并（`lcs_match`/`prefix_suffix_match`/`append_segment`/`merge_segment`/`merge3`） | `:36-251` | 216 |
| 3 | P113 marker 引擎（`merge_change`/`merge_region` + `script`/`append_region`/`same_lines`/`refine_regions`/`simplify_regions`/`records`/`copy`/`whole_markers`/`markers`） | `:253-666` | 414 |
| 4 | merge 状态文件 helper（`state_path`/`write_file`/`write_head`/`clear_file`/`clear_state`） | `:727-760` | 34 |
| 5 | 冲突码 `code_vcs_conflict_code`（status 用） | `:762-777` | 16 |
| 6 | `merge_index_stages`（add/status/continue 共用） | `:1363-1379` | 17 |
| 7 | 六个 merge 方法（`merge_file_content`/`merge_files`/`merge_conflict_state`/`merge_abort`/`merge_continue`/`cmd_merge`） | `:1916-2595` | 680 |
| 8 | help 的 merge 三行 | `:895-897` | 3 |
| | **合计（merge 相关）** | | **1,388** |

- 口径说明：上表只计 merge 专属代码；`code_vcs_merge` 拆分后命令层保留
  `merge_index_stages`（17 行，add/status/continue 共用）、help 三行与原 `cmd_merge` 的 5 行薄包装。
- P115 拆分后 `code_vcs.cpp` 2,727 行仍远超 104 §5.1 的 800 行阈值；merge 是剩余**最大单块**，
  P116 必须继续拆（P115 §6 #3）。

### 1.2 为什么本轮先拆 merge

1. **最大且最内聚**：1,388 行全部围绕「三份 payload → 干净结果/冲突 → 冲突态 → 收尾」，
   与 tree/commit 的映射换算、命令层的 stdout 都不同层；拆出后命令层直接降到 1,367 行。
2. **复用面已在 P115 打通**：merge 的实现只依赖 `odb/refs/index/tree/commit` 五个 worker 的
   public 方法（P115 已把 merge 的内核调用改成 `tree.*`/`commit.*`），拆 merge 时
   **不需要再改 tree/commit/refs/index**；本轮 `code_vcs_{odb,refs,index,tree,commit}.*`
   五个 worker 的 **10 个文件零改动**（§2.8）。
3. **行为最容易冻结**：merge 的输入（三份文件表）与输出（工作区/`.code` 状态）都是显式的；
   P113/P114 的 marker 与 stage 已由 smoke 覆盖，拆分只搬家不改逻辑，默认路径可逐字节对拍。
4. **为 diff3 铺路**：P113 的 `code_vcs_merge_region` 已预留 `i0/chg0`（base preimage 范围，
   [code_vcs_merge.cpp:321](../../src/code/code_vcs_merge.cpp)），P110 的 `base_files` 也一直可用；
   先把 merge 收进 worker，再在 worker 内加 diff3 段，改动面最小。
5. **风险可控**：merge 与工作区/index 耦合虽深，但 `--no-markers` 分支已保证「冲突不写任何东西」、
   `--abort` 只依赖 HEAD、`--continue` 走 stage-0 index；拆分不改变这些不变量（§2.9）。

### 1.3 P113 只有 2-way 标记（diff3 段缺口）

P113 的默认冲突写侧只输出两段式标记（[112 §2.4](112-p115-tree-commit-split.md) 与
[110-p113-diff3-conflict.md](110-p113-diff3-conflict.md) §2.4）：

```text
<<<<<<< ours
<ours hunk>
=======
<theirs hunk>
>>>>>>> <target>
```

- 标签固定 `ours`/`<target>`；marker 行固定 LF；`code_vcs_merge_region` 当时就保留了
  `i0/chg0` 字段并注释「kept for a future diff3 style」（P115 快照 `code_vcs.cpp:275`，
  P116 快照 [code_vcs_merge.cpp:321](../../src/code/code_vcs_merge.cpp)）。
- 冲突态 index 的 **stage 1（base）**、`base_files` 映射与 base blob payload 在
  `merge_conflict_state` 里一直可用（[code_vcs_merge.cpp:985-994](../../src/code/code_vcs_merge.cpp)），
  因此补 diff3 段「只差」把 base hunk 写进 marker 文件。
- git 的 `merge.conflictStyle=diff3` 语义并不只是加一段：`XDL_MERGE_DIFF3` 会把合并级别
  降到 `XDL_MERGE_EAGER`（不 refine、不合并间隔冲突块），因此本实现同步调整——否则 base 段
  与 git 的 hunk 边界不一致（§3.3 实测示例）。

### 1.4 范围与非目标

| 做（P116） | 不做（P117+，见 §5/§6） |
| --- | --- |
| 新增 `Ccode_vcs_merge`（`code_vcs_merge.h/.cpp`）：P110 行合并、P113 marker 引擎、P113/P114 冲突态、abort/continue、cmd_merge | 拆 status/rev/walk/util/repo worker |
| 命令层改为 `this->merge.*` 委托；删除 merge 的 static 内核与六个方法签名 | index 写侧 worker（DIRC v2 通用写/stat cache/`index --upgrade`） |
| 冲突码 `code_vcs_conflict_code` 移到 merge worker 头并导出（status 调用） | rebase / cherry-pick / stash / remote fetch/push |
| `VCS_MERGE_CONFLICT_STYLE=diff3` 的 `||||||| base` 段（含 EAGER 分组） | `merge.conflictStyle` 配置读取、CLI `--conflict-style`、`zdiff3` |
| build 源列表 32 → **33**（各 +1 行）；smoke 545 + 4 = 549 | 改动作表（`vcs` 仍 `BIT20`）、改 64 个壳类、新增子命令 |
| 默认 2-way marker/全部行为逐字节冻结；旧/新差分 ≥100 步 0 差异 | 改 `vcs_*` stdout/退出码/`.code` 格式（help +1 行与非法 style 报错除外） |
| 本文只新增 doc；capability note 追加一处；条目数 35 不变 | 改 README/AGENTS/104–112 等写域外文档（Lead 集成时统一回填） |

### 1.5 排程与合同偏差（如实报告）

1. **build 源列表偏差**：任务合同写「build 源列表 32→34」（+2），但 P116 只新增
   `code_vcs_merge.h/.cpp` **一个 C++ 源**（diff3 段在 merge worker 内），build 源列表实际
   **32→33（+1）**；Lead 已确认按实际 33 写并在本文注记偏差。`build.ps1`/`build_gen.ps1`
   各 +1 行 `code_vcs_merge.cpp`（[build.ps1](../../ai/code-package/validation/build.ps1)、
   [build_gen.ps1](../../ai/code-package/validation/build_gen.ps1)）。
2. **git 对拍口径偏差**：合同写「与 git `merge -X diff3` 对拍」；本机 git
   **2.45.2.windows.1** 实测 `git merge -X diff3` → `fatal: unknown strategy option: -Xdiff3`、
   `git merge --conflict=diff3` → `error: unknown option 'conflict=diff3'`，git 的冲突风格由
   **配置 `merge.conflictStyle`** 控制（或单文件 `git merge-file --diff3`）。本文 §4.3 按
   `git -c merge.conflictStyle=diff3 merge <branch>` 写对拍方法，并如实记录该偏差。
3. **行数口径偏差**：任务合同估「merge 引擎 ~1,000 行」；本文按 §1.1 的八块口径实测
   **1,388 行**（P115 文档只估 merge 内核 ~900 行，未计 LCS/marker/状态 helper/冲突码/
   `merge_index_stages`）。两种口径都基于函数范围，行数以代码为准。
4. **命名偏差**：[104 §5.2](104-p107-code-folder-audit.md) 的命名决策是 `CcodeVcsMerge`
   （CamelCase），P115 实现已定稿为 `Ccode_vcs_tree`/`Ccode_vcs_commit`；P116 沿用
   **`Ccode_vcs_merge`**（与 `code_vcs_merge.cpp` 对应）。与 104 的命名决策**冲突**，
   按 AGENTS「代码赢」原则如实报告，统一改名留给 Lead/用户决策（P115 §1.5 #1 同款偏差延续）。
5. **help 输出变化**：拆分轮新增 1 行 marker-style 说明（§2.9），属设计内 stdout 变化；
   旧/新差分把 `vcs help` 步排除（§4.4），smoke 不依赖 help 的逐字节全文。
6. **文档索引**：`README.md`/`DEVELOPER-GUIDE.md`/`AGENTS.md` §5/`39-p37-delivery-archive.md`
   的 smoke/capability/文档索引数字由 Lead 集成时统一回填（本文写域外）。

---

## 2. 设计

### 2.1 文件布局与类图

**目录/文件布局**（`src/code/`，P116 后）：

```text
src/code/
  code_vcs.h            命令层头：class Ccode_vcs（值成员 odb/refs/index/tree/commit/merge）+ run/
                        17 个 cmd_* + cmd_help + status/diff/branch/tag/add 编排 + merge_index_stages
  code_vcs.cpp          命令层：run/help/find_repo/cmd_*、add_path、status_xy/diff、cmd_merge 薄包装
  code_vcs_odb.h/.cpp   对象库 + 共享 free functions（P111，不变）
  code_vcs_refs.h/.cpp  引用层 refs/HEAD/reflog/rev（P111，不变）
  code_vcs_index.h/.cpp 二进制 DIRC 读 + 写（P112/P113，不变）
  code_vcs_tree.h/.cpp  tree worker（P115，不变）
  code_vcs_commit.h/.cpp commit worker（P115，不变）
  code_vcs_merge.h/.cpp merge worker（P116 新增）：行合并、marker 引擎、冲突态、abort/continue、
                        cmd_merge、diff3 段
  Makefile              通配 `*.cpp`，新增文件自动纳入，无需改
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
 │    └─ 值成员 Ccode_vcs_merge   merge;    P116：持 odb*/refs*/index*/tree*/commit*
 ├─ Ccode_vcs_merge       merge worker（不实现 deal_cmd；cmd_merge 是子命令体）
 ├─ Ccode_vcs_tree        tree worker（P115）
 ├─ Ccode_vcs_commit      commit worker（P115）
 ├─ Ccode_vcs_index       读取 worker（P112）
 ├─ Ccode_vcs_refs        引用层（P111）
 └─ Ccode_vcs_odb         对象库（P111）
```

- **组合而非继承**：七个类都直接派生 `Object`；`Ccode_vcs` 用**值成员**持有五个已有 worker +
  `merge`，worker 之间只通过指针连接；merge 持五个指针（
  [code_vcs_merge.h:71-75](../../src/code/code_vcs_merge.h)），指针在
  `Ccode_vcs::my_init` 接线（[code_vcs.cpp:97-101](../../src/code/code_vcs.cpp)），
  值成员声明顺序 `odb → refs → index → tree → commit → merge` 保证接线时对象都已构造。
- **不实现 `deal_cmd`、不进动作表**：merge 实现的是普通语义方法与子命令体；动作分发仍由壳类
  `Ccode` 的 `vcs_cmd()` → `Ccode_vcs::run()` 完成；`vcs` 仍是一个动作（`BIT20`），
  `CODE_ACTION_COUNT`=21 不变。
- **命名与别名**：`Ccode_vcs_merge` 的 `my_init` 设 `name="Ccode_vcs_merge"`、
  `alias="code_vcs_merge"`（[code_vcs_merge.cpp:41-42](../../src/code/code_vcs_merge.cpp)），
  沿用 AGENTS §2 构造约定；`.cpp` 末尾有 `#if CODE_VCS_MERGE_TEST` 守卫 `main`（默认 0，
  [code_vcs_merge.cpp:1474-1487](../../src/code/code_vcs_merge.cpp)）。

### 2.2 `Ccode_vcs_merge`：职责

**职责**（照 P110/P113/P114 原样搬迁，diff3 为新增分支；不改默认语义）：

1. **行级三方合并（P110）**：`merge_file_content` 先做文件级快速判定（一方==base 取另一方、
   双方相同取之、双方不同即冲突；删除/修改冲突），再对三份 blob payload 跑
   `code_vcs_merge3`：LCS 匹配 base→ours/base→theirs，按锚点分段做 segment 三方合并；
   含 NUL 的二进制与超限（64 MiB）直接判冲突，LCS 表格超限（20,000 行/4,000,000 格）回退到
   common prefix/suffix 匹配；干净结果写成 blob 对象，冲突路径不写对象。
2. **marker 引擎（P113 xdiff 移植）**：`code_vcs_merge_records` 把 base→ours、base→theirs
   两个 change script 合并成 region 列表，再用 `refine_regions`（按两侧 diff 细分冲突）与
   `simplify_regions`（≤3 行间隔的冲突合并为一块）得到 `XDL_MERGE_ZEALOUS` 级别的 marker 分组；
   `code_vcs_merge_markers` 输出 `<<<<<<< ours`/`=======`/`>>>>>>> <target>`，
   无尾换行按 git `xdl_recs_copy(add_nl=1)` 处理；行引擎找不到冲突而文件级判定为冲突时走
   `code_vcs_merge_whole_markers` 整文件兜底。
3. **冲突中间态（P113/P114）**：`merge_conflict_state` 把干净路径写 stage 0、冲突路径写
   stage 1(base)/2(ours)/3(theirs) 到二进制 DIRC v2 `.code/index`，把 marker 内容写工作区
   （二进制冲突保留 ours payload；delete-modify 保留存活侧），写 `.code/MERGE_HEAD`（目标 commit oid）、
   `MERGE_MSG`（合并消息）、`MERGE_NAME`（target 原文），最后才打印冲突行；**不动 ref、不写 commit**。
4. **收尾**：`merge_abort` 由 HEAD tree 恢复工作区/index（L1 文本 index）并删三个状态文件；
   `merge_continue` 校验 `MERGE_HEAD` + 无 unmerged stage，用 stage-0 index 写 tree、双父
   （HEAD,MERGE_HEAD）commit、`update_ref_atomic`（含 reflog），成功后才清状态文件。
5. **`cmd_merge`**：参数解析（`--ff-only`/`--no-ff`/`-m`/`--no-markers`/`--abort`/`--continue`
   互斥）、`find_repo`、类型判定（up-to-date/fast-forward/three-way）、merge base、
   `merge_files`、冲突分支（`--no-markers` 整单拒绝 / 默认冲突态）、成功写对象/ref/物化；
   **P116 新增**：默认冲突分支里读取 `VCS_MERGE_CONFLICT_STYLE` 并把 style 传给
   `merge_conflict_state`（[code_vcs_merge.cpp:1418-1427](../../src/code/code_vcs_merge.cpp)）。

**数据成员**：`cwd`/`repo_root`/`repo_dir`（命令层发布）+ `Ccode_vcs_odb *odb`/
`Ccode_vcs_refs *refs`/`Ccode_vcs_index *index`/`Ccode_vcs_tree *tree`/`Ccode_vcs_commit *commit`
（命令层持有，构造后接线）。
**不变量**：marker 内容不进对象库；冲突路径不写 stage 0；成功 merge 后不留 `MERGE_*`；
`--no-markers` 冲突不写工作区/index/ref/`MERGE_*`；`--abort` 不做 dirty 检查；
**diff3 只改 marker 渲染，不改任何判定/写序**。

### 2.3 方法清单

**public 语义方法（6 个）+ 生命周期成员（4 个，含内联 `my_size`）+ 导出 free function（2 个）；
实现快照 `code_vcs_merge.cpp` 1,487 行、`.h` 108 行；旧位置为 P115 快照 `code_vcs.cpp` 行号）**：

| # | 方法 | 旧位置（`code_vcs.cpp`） | 职责 / 契约 | 备注 |
| --- | --- | --- | --- | --- |
| 1 | 构造/析构/`my_init`/`my_size` | 无（新） | name/alias、清路径、五个指针置 `nullptr` | [code_vcs_merge.cpp:29-52](../../src/code/code_vcs_merge.cpp) |
| 2 | `code_vcs_merge_conflict_style`（free） | 无（P116 新） | 读 `VCS_MERGE_CONFLICT_STYLE` → `style`；unset/空/`merge`/`diff3` 合法，其余报错返回 1 | [code_vcs_merge.cpp:57-75](../../src/code/code_vcs_merge.cpp) |
| 3 | `code_vcs_conflict_code`（free） | `:767`（static） | stage 位掩码 → `UU`/`AA`/`DU`/`UD` | 导出；status 用 |
| 4 | `merge_file_content` | `:1919` | 单路径文件级判定 + 行级合并 / 写 blob | 冲突不写对象 |
| 5 | `merge_files` | `:2015` | 三张扁平文件表 → 干净结果表 + 冲突路径表 | 逐路径调用 4 |
| 6 | `merge_conflict_state`（+`int style`） | `:2065` | marker 工作区 + stage 1/2/3 + MERGE_*；最后打印冲突行 | **P116 新增 style 参数** |
| 7 | `merge_abort` | `:2232` | HEAD tree → 工作区/index；删 MERGE_* | 不做 dirty 检查 |
| 8 | `merge_continue`（`Ccode_vcs &vcs`） | `:2279` | 校验 stage 清空 → tree + 双父 commit + ref/reflog → 清状态 | 借 `vcs.merge_index_stages` |
| 9 | `cmd_merge`（`Ccode_vcs &vcs`） | `:2391` | merge 子命令体（含 style 读取与 diff3 分派） | 命令层薄包装转发 |

**内部引擎（merge worker 内的 static 函数，按 P115 函数名对应）**：

| 组 | 函数（P116 快照行号） | 说明 |
| --- | --- | --- |
| LCS/行合并 | `code_vcs_lcs_match` `:80`、`code_vcs_prefix_suffix_match` `:139`、`code_vcs_append_segment` `:157`、`code_vcs_merge_segment` `:164`、`code_vcs_merge3` `:190` | P110 行级合并，算法原样 |
| marker script/region | `code_vcs_merge_script` `:332`、`code_vcs_merge_append_region` `:380`、`code_vcs_merge_same_lines` `:409` | P113 的 change/region 构建 |
| marker 分组 | `code_vcs_merge_refine_regions` `:429`、`code_vcs_merge_simplify_regions` `:485`、`code_vcs_merge_records` `:512`（新增 `bool refine`） | **diff3 传 `refine=false`（EAGER）** |
| marker 输出 | `code_vcs_merge_copy` `:613`、`code_vcs_merge_whole_markers` `:634`（新增 `bool diff3`）、`code_vcs_merge_markers` `:670`（新增 `bool diff3`） | diff3 分支写 `\|\|\|\|\|\|\| base` 段 |
| merge 状态文件 | `code_vcs_merge_state_path` `:738`、`code_vcs_merge_write_file` `:744`、`code_vcs_merge_write_head` `:750`、`code_vcs_merge_clear_file` `:756`、`code_vcs_merge_clear_state` `:765` | static；MERGE_HEAD 路径判据仍用 commit worker 的 free function |

> 行号说明：旧位置为 P115 快照，新位置为 P116 实现快照（2026-12-01 04:01）；以函数名为准。

### 2.4 `Ccode_vcs`：命令层保留范围

拆分后命令层 **1,367 行**，保留「分发 + 输出 + index/tree/commit/refs 编排 + status/diff/branch/tag/add」：

| 命令/块 | 方法（P116 行号） | 说明 |
| --- | --- | --- |
| 路由/help | `run` `:135`、`my_init` `:84`、`cmd_help` `:185`、`find_repo` `:218`、`find_index_repo` `:246`、`sync_repo` `:117` | 17 个业务子命令 + help 的 if/else；`main_return_value` 仍由 `run` 设 |
| 对象/引用命令 | `cmd_init` `:273`、`cmd_hash_object` `:326`、`cmd_cat_file` `:386`、`cmd_rev_parse` `:468`、`cmd_branch` `:1017`、`cmd_tag` `:1087` | 语义委托 odb/refs；`cmd_tag` 用 `commit.read_ident` |
| index / add | `add_path` `:494`、`cmd_add` `:556` | `tree.rel_from_root/walk_add/add_file`；冲突态逐路径解决仍在命令层 |
| tree / commit | `cmd_write_tree` `:654`、`cmd_commit` `:1209`、`cmd_log` `:1214`、`cmd_rev_list` `:1219`、`cmd_checkout` `:1225` | 薄封装 `commit.*` / `tree.*` |
| 三区/历史 | `status_porcelain` `:704`、`walk_status` `:794`、`cmd_status` `:865`、`cmd_diff` `:905` | 用 `tree.load_index/walk_worktree` + `code_vcs_conflict_code`（[:727](../../src/code/code_vcs.cpp)） |
| merge | `cmd_merge` `:1233`、`merge_index_stages` `:677` | `cmd_merge` 只转发 `merge.cmd_merge(args, *this)`；`merge_index_stages` 仍被 add/status/continue 共用 |
| 其他 | `cmd_read_tree` `:1240`、`cmd_ls_files` `:1306`、`code_vcs_emit_diff` `:28` | P112 读取命令与 diff 输出，不变 |

### 2.5 委托方向与依赖图

**依赖方向（无循环 include，命令层单向持有）**：

```text
Ccode_vcs（命令层，持有值成员并设指针）
   │  值成员 / 调用
   ├──────────────→ Ccode_vcs_merge ──→ Ccode_vcs_odb（blob/object/commit 读写）
   │                     ├──────────→ Ccode_vcs_refs（HEAD/ref/update_ref_atomic）
   │                     ├──────────→ Ccode_vcs_index（DIRC v2 读/写）
   │                     ├──────────→ Ccode_vcs_tree（写树/物化/checkout_dirty）
   │                     └──────────→ Ccode_vcs_commit（ident/payload/父链/merge base）
   ├──────────────→ Ccode_vcs_tree / Ccode_vcs_commit（P115）
   ├──────────────→ Ccode_vcs_refs → Ccode_vcs_odb（P111）
   └──────────────→ Ccode_vcs_odb / Ccode_vcs_index（命令层也直接用）
```

- **头文件规则**：`code_vcs_merge.h` include `object/object.h` + odb/refs/index/tree/commit 五个头
  （[code_vcs_merge.h:4-9](../../src/code/code_vcs_merge.h)），用 `class Ccode_vcs;` **前向声明**
  命令对象（不 include `code_vcs.h`）；`code_vcs.h` include 全部六个 worker 头
  （[code_vcs.h:4-10](../../src/code/code_vcs.h)）；worker `.cpp` 才 include `code_vcs.h`
  （[code_vcs_merge.cpp:2](../../src/code/code_vcs_merge.cpp)）。
- **受控反向边**：`cmd_merge(args, Ccode_vcs &vcs)` 借 `vcs.find_repo()`/`vcs.cwd`；
  `merge_continue(vcs)` 借 `vcs.merge_index_stages()`。merge **不持有** `Ccode_vcs`、
  不访问其私有状态；这是 P115 worker 回调模式的延续（P115 §5 #3 的治理建议留到 P117，见 §6 #7）。
- **共享工具不复制**：`code_vcs_merge_in_progress`/`code_vcs_merge_head_path` 仍由
  [code_vcs_commit.h:18-21](../../src/code/code_vcs_commit.h) 导出（commit/checkout 守卫与
  abort/continue 共用同一判据），merge 只调用，不另写副本。
- **冲突码导出**：`code_vcs_conflict_code` 从命令层 static 改为 merge 头导出
  （[code_vcs_merge.h:39](../../src/code/code_vcs_merge.h)），命令层 `status_porcelain`
  直接调用，避免反查 merge 实例。

### 2.6 结构体 / 宏 / static 函数迁移清单

| 原位置（P115 `code_vcs.h/.cpp`） | P116 位置 | 说明 |
| --- | --- | --- |
| `CODE_VCS_MERGE_USAGE`（cpp:24-25） | `code_vcs_merge.h:14-15` | merge 命令 usage |
| `CODE_VCS_MERGE_MAX_LINES/CELLS`（cpp:26-27） | `code_vcs_merge.h:16-17` | 行合并上限 |
| `CODE_VCS_MERGE_MSG_FILE/NAME_FILE`（cpp:28-29） | `code_vcs_merge.h:18-19` | 状态文件名 |
| `CODE_VCS_MERGE_SHORT_OID`（cpp:30） | `code_vcs_merge.h:20` | `Merge <short>` 标签 |
| `CODE_VCS_MERGE_SIMPLIFY_GAP`（cpp:31） | `code_vcs_merge.h:21` | ZEALOUS 3 行间隔 |
| 无（P116 新） | `code_vcs_merge.h:22-24` | `CODE_VCS_MERGE_STYLE_ENV`=**`VCS_MERGE_CONFLICT_STYLE`**、`STYLE_MERGE`=0、`STYLE_DIFF3`=1 |
| `code_vcs_merge_change`（cpp:263-269） | `code_vcs_merge.cpp:309-315` | 两路 diff change |
| `code_vcs_merge_region`（cpp:273-282） | `code_vcs_merge.cpp:319-328` | **`i0/chg0` 注释改为 diff3 base 段（P116）** |
| `code_vcs_lcs_match` 等 5 个 static（cpp:36-251） | `code_vcs_merge.cpp:80-295`（static） | 原样搬迁 |
| marker 引擎 9 个 static（cpp:286-666） | `code_vcs_merge.cpp:332-735` | `records`/`whole_markers`/`markers` 增 `refine`/`diff3` 参数 |
| 状态文件 helper 5 个 static（cpp:728-760） | `code_vcs_merge.cpp:738-770`（static） | 原样搬迁 |
| `code_vcs_conflict_code`（cpp:767，static） | `code_vcs_merge.cpp:773`（**导出**） | status 调用 |
| `Ccode_vcs::merge_file_content`/`merge_files`/`merge_conflict_state`/`merge_abort`/`merge_continue`/`cmd_merge` | `Ccode_vcs_merge::*` | 旧签名从 `Ccode_vcs` 删除 |
| `Ccode_vcs::merge_index_stages`（cpp:1363） | **留在命令层**（[code_vcs.cpp:677](../../src/code/code_vcs.cpp)） | add/status/continue 三方共用；merge_continue 借 `vcs.merge_index_stages` |
| help merge 3 行（cpp:895-897） | 命令层 `cmd_help`（[code_vcs.cpp:208-210](../../src/code/code_vcs.cpp)） | 不变；**新增 1 行 style 说明 :211** |

### 2.7 build 源列表变化

- [build.ps1](../../ai/code-package/validation/build.ps1) 与
  [build_gen.ps1](../../ai/code-package/validation/build_gen.ps1) 的 `$sources` 各在
  `code_vcs_commit.cpp` 与 `code_vcs.cpp` 之间追加 **1 行**：

```powershell
    (Join-Path $root 'src\code\code_vcs_merge.cpp'),
```

- 源文件总数 **32 → 33**（两个脚本一致；实现快照已落地，实测 build 源 33）。
- `src/code/Makefile` 用 `*.cpp` 通配，新增文件自动纳入，**无需改**。
- `winIWant/*.vcxproj` 不包含 `src/code/` 源列表，本轮无工程同步项。
- **动作表零改动**：`code_action.i`/`code_actiongen.cpp`/`actions.kdb`/`CODE_ACTION_COUNT`=21
  不变；`vcs` 仍 `BIT20`，子命令走 `run()` if/else；64 个壳类保持空壳。
- **头文件聚合**：`src/all/all_h_include.h` 不新增/删除壳类，worker 头不进全局包含表。

### 2.8 行数预算 / 实测

| 文件 | 拆分前（P115，b107ac41） | 拆分后（P116 快照 2026-12-01 04:01） | 变化 |
| --- | --- | --- | --- |
| `code_vcs.cpp` | **2,727** | **1,367** | −1,360（−49.9%） |
| `code_vcs.h` | **163** | **153** | −10 |
| `code_vcs_merge.h` | — | **108** | +108（新） |
| `code_vcs_merge.cpp` | — | **1,487** | +1,487（新） |
| `code_vcs_tree.*` | 747/101 | 747/101 | 0 |
| `code_vcs_commit.*` | 497/73 | 497/73 | 0 |
| `code_vcs_index.*` | 1,115/82 | 1,115/82 | 0 |
| `code_vcs_odb.*` | 1,307/137 | 1,307/137 | 0 |
| `code_vcs_refs.*` | 560/57 | 560/57 | 0 |
| **合计** | **7,566**（12 个文件） | **7,791**（14 个文件） | **+225（+2.97%）** |

- 净增 225 行 = merge worker 头类声明（108）+ 构造/析构/`my_init`/`my_size`/`cmd_merge` 转发/
  守卫 `main` 样板（~50）+ 命令层 help 1 行 − 命令层删除的 merge 声明（~10）等；**没有新增合并语义**。
- `code_vcs.cpp` 仍 1,367 行，**远超** 104 §5.1 的 800 行阈值，P117 必须继续拆（§6 #4）。
- **P115 的 tree/commit/index/odb/refs 五个 worker（10 个文件）零改动**（表格 0 变化），证明切分线干净。

### 2.9 输出契约与行为冻结

| 面 | P116 后的契约 |
| --- | --- |
| `vcs_*` stdout 行（默认 style） | **全部冻结**（P106–P115 smoke 545 条断言的逐字节/正则契约）；唯一新增是 `vcs help` 的 1 行 marker-style 说明（[code_vcs.cpp:211](../../src/code/code_vcs.cpp)） |
| `vcs_*` stdout 行（diff3 style） | 与默认 style **逐字节相同**：冲突行 `vcs_merge_conflict <path>`、`vcs_merge=failed conflicts=N`、成功/abort/continue 汇总行都不变（diff3 只改工作区文件内容） |
| `vcs_error:`/`vcs_warn:` stderr | 冻结；**新增**一条 `vcs_error: invalid VCS_MERGE_CONFLICT_STYLE: <value> (must be diff3 or merge)`（只在非法 env 值 + 默认冲突写侧出现） |
| 退出码 | 冻结（成功 0 / 失败 1）；`VCS_MERGE_CONFLICT_STYLE=diff3` 冲突仍 exit 1 |
| `vcs help` | merge 条目后 **+1 行**：`conflict marker style: VCS_MERGE_CONFLICT_STYLE=diff3 adds a "||||||| base" section`（仅这一处 default stdout 变化） |
| `.code/` 文件 | 冻结：`objects/`、`refs/`、`HEAD`、`index`（文本 L1 / DIRC v2）、`logs/`、`MERGE_HEAD`/`MERGE_MSG`/`MERGE_NAME` 字节格式不变；diff3 不改任何 `.code` 文件 |
| 对象 oid | 冻结：merge 的 blob/tree/commit 字节不变（diff3 的 marker 内容**不进对象库**，P113 契约延续）；同输入 ⇒ 同 oid |
| 动作表 / `main_return_value` | 冻结：`vcs` 仍 `BIT20`、`CODE_ACTION_COUNT`=21、`run()` 设返回码 |
| 工作区冲突文件 | 默认 style 逐字节冻结；`VCS_MERGE_CONFLICT_STYLE=diff3` 时只在 marker 块中插入 `\|\|\|\|\|\|\| base` + base hunk（§3.2） |
| 平台 | Windows 分支实测；Linux 分支只编译未运行（P106–P115 同样限制） |

---

## 3. diff3 段设计

### 3.1 触发方式与优先级

**唯一触发方式：进程环境变量 `VCS_MERGE_CONFLICT_STYLE`**（[code_vcs_merge.h:22](../../src/code/code_vcs_merge.h)，
读取实现 [code_vcs_merge.cpp:57-75](../../src/code/code_vcs_merge.cpp)）：

| 取值 | 行为 | 备注 |
| --- | --- | --- |
| 未设置 / 空串 | `STYLE_MERGE`：P113 2-way，逐字节不变 | 默认 |
| `merge` | 同上（显式默认） | 大小写敏感 |
| `diff3` | `STYLE_DIFF3`：加 `\|\|\|\|\|\|\| base` 段 + EAGER 分组 | P116 新能力 |
| 其他任意值（含 `zdiff3`/`DIFF3`/带空格） | **拒绝**：`vcs_error: invalid VCS_MERGE_CONFLICT_STYLE: <value> (must be diff3 or merge)`、exit 1 | 不静默回退，避免手误悄悄改格式 |

**读取时机与作用域**：

1. 只在 `cmd_merge` 的**默认冲突写侧**读取一次（[code_vcs_merge.cpp:1418-1427](../../src/code/code_vcs_merge.cpp)），
   即「冲突已判定、`--no-markers` 已排除」之后、`merge_conflict_state` 之前；
   非法值在**任何工作区/index/`.code` 写入之前**失败（§4.5 实测）。
2. **clean merge、fast-forward、up-to-date、`--no-markers`、`merge --abort`、`merge --continue`
   都不读取**该变量：env 值不影响这些路径，`--no-markers` 冲突也不会因非法值报错（保持 P110
   整单拒绝契约）。
3. **不读 `merge.conflictStyle` 配置**、不读 `.gitattributes`/`merge.<driver>`、无 CLI 选项
   （`--conflict-style` 等不存在）；没有 `merge`/`diff3` 之外的风格（`zdiff3` 属 P117+）。
4. env 是**进程级**的：smoke/差分脚本按步设置/清除（Lead 在 `vcsRepo7` 冲突段前后
   `Set-Item Env:VCS_MERGE_CONFLICT_STYLE` / `Remove-Item`），不会污染其他 merge 断言。

### 3.2 段格式（逐字节）

**diff3 风格的一个冲突块（`\n` = 0x0A，marker 行固定 LF）**：

```text
<<<<<<< ours\n
<ours hunk 内容>          // 每行原文 + '\n'（无尾换行文件按 P113 规则补/不补）
||||||| base\n
<base hunk 内容>          // region.i0/.chg0 指向的 base preimage
=======\n
<theirs hunk 内容>
>>>>>>> <target>\n
```

规则：

1. **标签字面量固定**：首行 `<<<<<<< ours`（7 个 `<` + 空格 + `ours`）；base 行
   `||||||| base`（7 个 `|` + 空格 + `base`）；分隔行 `=======`（7 个 `=`）；末行
   `>>>>>>> <target>`（7 个 `>` + 空格 + 命令行 target 原文）。target 不 trim/不加引号/
   不缩短 oid（P113 标签规则沿用）。
2. **base 段内容 = 冲突 region 的 base preimage**：`code_vcs_merge_markers` 用
   `region.i0`/`region.chg0` 从 `base_text.lines` 复制（[code_vcs_merge.cpp:700-705](../../src/code/code_vcs_merge.cpp)），
   复制规则与 ours/theirs 相同（`code_vcs_merge_copy`，无尾换行文件按原文件约定处理）。
3. **只在冲突块内出现**：非冲突 hunk 正常三方合并输出，不包 marker；同一文件可有多个
   diff3 冲突块，每个块都带自己的 base 段。
4. **whole-file 兜底**：行引擎判成「可干净合并」但 P110 文件级判定为冲突时（典型：空侧
   add/add），diff3 走 `code_vcs_merge_whole_markers`，把**整个 base 文件**作为 base 段
   （[code_vcs_merge.cpp:650-655](../../src/code/code_vcs_merge.cpp)），保持「每个冲突一个
   marker 形状」；无 base 时 base 段为空（§3.4）。
5. **add/add（无 base）**：输出 `<<<<<<< ours` / ours / `||||||| base`（空段，紧随
   `=======`）/ theirs / `>>>>>>> <target>`；与 git diff3 的「空 base 段」结构一致
   （git 的 base 标签是 merge base 的缩略 oid，见 §3.5）。
6. **delete/modify、二进制冲突**：**不写 marker**（P113 契约）：delete/modify 工作区写
   存活侧；二进制冲突工作区保留 **ours** payload；两者都照常写 stage 1/2/3（存在的侧），
   diff3 不改变这些分支。
7. **大小/条数上限**：沿用 P110/P112 的 64 MiB 单文件、`CODE_VCS_MAX_FILE`、20,000 行/侧、
   DP 4,000,000 格上限；marker 内容超 64 MiB → `vcs_error: conflict marker file too large: <path>`、
   exit 1；`.code` 内部路径 → `vcs_error: invalid merge path: <path>`。

### 3.3 生成算法（EAGER level + region base 范围）

**关键点：diff3 风格不是「在 2-way 输出上插一段」，它同时改变 hunk 分组级别**，对齐 git
`xdl_do_merge` 对 `XDL_MERGE_DIFF3` 的处理：

```text
style == merge : merge_records(..., refine=true)
                 → refine_regions（两侧 diff 细分冲突）
                 → simplify_regions（两个冲突块间隔 ≤3 行时合并为一块，XDL_MERGE_ZEALOUS）
style == diff3 : merge_records(..., refine=false)      // XDL_MERGE_EAGER
                 → 不做 refine / simplify；冲突块按 base 上重叠改动原样输出
                 → 每个冲突块用 region.i0/.chg0 打印 base preimage
```

- `merge_records` 新增 `bool refine` 参数（[code_vcs_merge.cpp:508-514](../../src/code/code_vcs_merge.cpp)），
  `merge_markers` 传 `!diff3`（[code_vcs_merge.cpp:687](../../src/code/code_vcs_merge.cpp)）。
- `code_vcs_merge_region` 的 `i0/chg0` 在 region 构建时一直维护（P113 预留），diff3 直接使用。
- **实测差异示例**（同一 DAG：base `A/B/C/D/E`，ours `A/O1/C/O2/E`，theirs `A/T1/C/T2/E`）：

```text
默认 merge（ZEALOUS，2 个冲突被 C 行「间隔 1 行 ≤3」合并成 1 块）：
A
<<<<<<< ours
O1
C
O2
=======
T1
C
T2
>>>>>>> conf
E

diff3（EAGER，不合并，输出 2 个块，C 落在两块之间）：
A
<<<<<<< ours
O1
||||||| base
B
=======
T1
>>>>>>> conf
C
<<<<<<< ours
O2
||||||| base
D
=======
T2
>>>>>>> conf
E
```

- 该示例与 `git -c merge.conflictStyle=diff3 merge conf` 的**分组与段内容逐行一致**，
  只有标签行不同（git：`<<<<<<< HEAD`、`||||||| <base-oid>`；本实现：`<<<<<<< ours`、
  `||||||| base`）——见 §4.3 实测。

### 3.4 边界情形（如实）

| 情形 | 默认 2-way（P113） | diff3（P116） | 与 git diff3 |
| --- | --- | --- | --- |
| 普通文本冲突 | 2-way 块 | 2-way 块 + base 段 | 结构一致，标签不同 |
| 一个文件多冲突 | ZEALOUS 分组（≤3 行合并） | EAGER 分组（不合并） | 分组一致（git 对 diff3 用 EAGER） |
| add/add（无 base） | 2-way 块 | base 段为空（`\|\|\|\|\|\|\| base` 后直接 `=======`） | 结构一致（git 也有空 base 段） |
| whole-file 兜底 | 整文件 2-way | 整文件 2-way + 整个 base 文件段 | 比 git 保守（P113 遗留：仍报冲突而非 auto-merge） |
| delete/modify | 不写 marker，保留存活侧 | 同左（style 无关） | 一致（git 也保留一侧） |
| 二进制 | 不写 marker，保留 ours | 同左 | 一致 |
| `--no-markers` | 整单拒绝，不读 env | 同左 | 无对应（git 无此选项） |
| clean/ff/up-to-date | 不读 env | 同左 | 一致 |
| 无尾换行文件 | P113 规则 | 同规则（base 段也用 `add_nl=1`） | 基本一致（P113 已实测） |
| CRLF 文件 | marker 行 LF，内容保留 `\r` | 同左（base 段同样保留 `\r`） | **不同**：git 对 CRLF 内容也写 CRLF marker 行（P113 遗留限制） |

### 3.5 与 git 的差异（如实）

1. **标签行不同**（P113 起就不同，不是 P116 新问题）：git 用 `<<<<<<< HEAD` 与
   `>>>>>>> <target-branch>`，本实现用 `<<<<<<< ours` 与 `>>>>>>> <target>`；git 的 base 标签
   是 merge base 的**缩略 oid**，本实现固定 `base`。对拍时必须**对齐标签行**再比内容（§4.3）。
2. **无 `merge.conflictStyle` 配置/CLI**：只有 env 变量；git 可用 `-c merge.conflictStyle=diff3`
   或 `git config merge.conflictStyle diff3` 持久化。
3. **无 `zdiff3`**：git 2.45 支持 `merge.conflictStyle=zdiff3`（diff3 的改进版，冲突块收缩）；
   本实现只支持 `merge`/`diff3`，其他值拒绝。
4. **EAGER 分组是刻意对齐**：若只插 base 段而保留 ZEALOUS 分组，marker 块边界会与 git diff3
   不同；本实现选择与 git 同分组（§3.3 实测）。
5. **base 段只在文本冲突里**：delete/modify、二进制冲突不写 marker（git 同款），因此「diff3
   段」对这两类没有体现。
6. **whole-file 兜底比 git 保守**：P113 的 add/add 空侧等场景行引擎可干净合并，但 P110 文件级
   判定先报冲突；diff3 兜底输出整文件 + 整 base，而 git 会 auto-merge。该差异 P113 已记录，
   P116 不修。

### 3.6 输出契约 + 环境变量表

| 场景 | stdout | stderr | 退出码 | 工作区/index 副作用 |
| --- | --- | --- | --- | --- |
| 默认冲突 merge（env 未设） | 冲突行 + `vcs_merge=failed conflicts=N`（冻结） | — | 1 | marker（2-way）+ DIRC stage + `MERGE_*` |
| `VCS_MERGE_CONFLICT_STYLE=diff3` 冲突 merge | **同上逐字节** | — | 1 | marker 含 `\|\|\|\|\|\|\| base` 段；index stage 与 `MERGE_*` 不变 |
| `VCS_MERGE_CONFLICT_STYLE=merge` | 同默认 | — | 1 | 同默认 |
| 非法值（如 `bogus`）+ 将冲突的 merge | 无冲突行（在写之前失败） | `vcs_error: invalid VCS_MERGE_CONFLICT_STYLE: bogus (must be diff3 or merge)` | 1 | **无副作用**（不写工作区/index/`.code`） |
| 非法值 + clean/ff/up-to-date/`--no-markers`/`--abort`/`--continue` | 正常输出 | — | 正常 | 正常（不读 env） |

---

## 4. 验证

### 4.1 门禁表（Lead 集成实测回填）

| 门禁 | 期望 | 实测 |
| --- | --- | --- |
| `powershell -File ai\code-package\validation\build.ps1` | 0 error / 0 warning（**33 源**） | `<!-- LEAD: build 0/0 -->` |
| `powershell -File ai\code-package\validation\build_gen.ps1` | 0 error / 0 warning（33 源 + 生成动作表） | `<!-- LEAD: build_gen 0/0 -->` |
| `powershell -File ai\code-package\validation\smoke.ps1` | 545 + 4 = **549**，fail=0 | `<!-- LEAD: pass=549 fail=0 -->` |
| `python ai\code-package\tools\action_diff.py` | 20/20/20 不变（不动动作表） | `<!-- LEAD: action_diff=ok actions=20 enum_bits=20 table_words=20 -->` |
| `powershell -File ai\code-package\validation\vcs_oracle.ps1` | 既有对象对拍结果不变（无 git 则 skipped） | `<!-- LEAD: vcs_oracle=ok objects=... blob=ok tree=ok commit=ok -->` |
| 旧/新 exe 差分（§4.4） | P115 适配序列 **102 命令步 0 差异**（help 步排除） | `<!-- LEAD: 回填命令步数与差异数 -->` |
| `python ai\code-package\tools\capability_check.py` | `total=35 supported=35 partial=0 planned=0` | `capability=ok total=35 supported=35 partial=0 planned=0`（本文实测，2026-12-01） |
| `python ai\code-package\tools\doc_links_check.py` | broken=0（本文加入后） | `doc_links=ok files=118 links=1302`（本文实测，2026-12-01；无 broken 字段即 0） |
| P106–P115 旧 vcs 断言 | 45 条全绿（`help vcs usage` 起） | `<!-- LEAD: 45/45 -->` |
| git diff3 对拍（§4.3） | 对齐标签后 diff3 段内容逐行一致（多冲突分组/add-add） | `<!-- LEAD: diff3_oracle=ok cases=N -->` |
| 独立编译（win + linux 目标） | `build.ps1` 33 源 0 warning；新增/修改 `.cpp` 的 `x86_64-linux-musl` 单文件编译 0 warning | `<!-- LEAD: 实现轮独立编译结果 -->` |

### 4.2 smoke 新增 4 条（预期，Lead 写入 `vcsRepo7` 冲突段）

在 [smoke.ps1](../../ai/code-package/validation/smoke.ps1) 既有 `vcsRepo7` 冲突场景
（既有冲突流程断言，[:1438](../../ai/code-package/validation/smoke.ps1) 起）**冲突态里、
`vcs merge --abort` 之前**接续 4 条；预期 **545 + 4 = 549**：

| # | 建议断言标签 | 构造 | 断言内容（建议字面量，以 Lead 实现为准） |
| --- | --- | --- | --- |
| 1 | `vcs diff3 markers` | 冲突态先设 `$env:VCS_MERGE_CONFLICT_STYLE='diff3'`，重跑 `vcs merge conf` | 工作区 `a.txt` 含 `<<<<<<< ours`、`\|\|\|\|\|\|\| base`、`>>>>>>> conf`，且 base 段含 base 行 |
| 2 | `vcs diff3 stages` | 同上冲突态 | `vcs ls-files --stage` 仍输出 stage 1/2/3（diff3 不改 index）与 `vcs_ls_files=ok files=3` |
| 3 | `vcs diff3 abort` | diff3 冲突态执行 `vcs merge --abort` | exit 0、`vcs_merge_abort=ok`、工作区恢复 `ours-side`、`vcs_status=ok staged=0 unstaged=0 untracked=0` |
| 4 | `vcs default markers unchanged` | 清除 env 后重跑 `vcs merge conf` | 工作区**不含** `\|\|\|\|\|\|\|`，且含 `<<<<<<< ours`/`=======`/`>>>>>>> conf`（默认 2-way 零回归） |

- 四条都只读工作区/index 与命令输出，不替换任何旧断言；`Check` 计数 545 → 549。
- 建议在 4 条后清理 env（`Remove-Item Env:VCS_MERGE_CONFLICT_STYLE`），避免影响后续
  `vcs merge abort/continue` 旧断言。
- 若 Lead 另加「非法 style 拒绝」断言（stderr + exit 1），需相应增加计数；本文按合同
  「545+4=549」列 4 条。

### 4.3 与 git diff3 对拍方法（含合同口径修正）

**环境**：Windows + git **2.45.2.windows.1**（`C:\Program Files\Git\cmd\git.exe`）+
`code_cli.exe`（P116 实现轮或 Lead 构建）。

**触发方式修正**（本机实测，2026-12-01）：

```text
git merge -X diff3 conf        -> fatal: unknown strategy option: -Xdiff3      （非法！）
git merge --conflict=diff3 conf -> error: unknown option `conflict=diff3'      （非法！）
git -c merge.conflictStyle=diff3 merge conf   -> 正确：产生 ||||||| 段        （采用）
git merge-file --diff3 ours base theirs       -> 单文件对拍（标签为文件名）   （辅助）
```

**推荐流程**（工作区隔离，`%TEMP%` 下双仓库）：

1. 用 `code_cli.exe vcs init` 建 ours 仓，固定 `VCS_AUTHOR_*`；构造 base/ours/theirs 三段内容与
   分支（与 git 侧同 DAG、同文件内容、同 target 名）。
2. git 侧 `git init --object-format=sha256`（对象格式只影响标签 oid，内容对拍无关）+
   `git config user.name/email` + 固定 `GIT_AUTHOR_DATE/GIT_COMMITTER_DATE`；
   `git -c merge.conflictStyle=diff3 merge conf` 产生冲突，读取工作区文件。
3. **标签规约**后逐行比较：
   - `<<<<<<< HEAD` → `<<<<<<< ours`
   - `||||||| <7 位 base oid>` → `||||||| base`
   - `>>>>>>> conf` 两侧一致（target 名相同）
   - 其余行（marker 分隔行、ours/base/theirs hunk 行）逐字节比较。
4. 覆盖用例：
   - 单块冲突（base/ours/theirs 各一段）：段内容一致；
   - **多冲突 + ≤3 行间隔**（§3.3 示例）：git diff3 与默认 2-way 的 hunk 分组不同，
     本实现与 git diff3 **同分组**（这是最容易暴露 EAGER 级别错误的用例）；
   - add/add（无 base）：空 base 段结构一致；
   - delete/modify、二进制：两侧都不写 marker（只比工作区内容与 stage）；
   - 无尾换行文件：尾换行规则一致（P113 已与 `git merge-file` 对拍过）。
5. **对拍判据**：标签规约对齐后 `diff` 为 0；index stage 用 `vcs ls-files --stage` 与
   `git ls-files -u` 的 stage/oid 对照（对象字节同 git sha256 契约，P107 起）。
6. **本次文档轮实测证据**（非正式门禁，见 §4.5）：单块冲突、多冲突分组、add/add 三个场景
   与 git diff3 结构逐行一致（仅标签差异），默认 2-way 与 git `merge.conflictStyle=merge`
   的分组也一致。

**对拍边界（如实）**：git 的 base 标签/HEAD 标签 oid 与分支名不同导致**不能直接逐字节 diff**，
必须先规约标签；CRLF 场景本实现与 git 不同（P113 遗留）；whole-file 兜底比 git 保守，
不纳入对拍判据。

### 4.4 旧/新差分（≥100 步）

1. **保留旧 exe**：P115 门禁通过的 `code_cli.exe` 复制为 `code_cli_old.exe`
   （实现轮 2026-12-01 03:48 复制到 `%TEMP%\p116\code_cli_old.exe`）；新 exe 由 P116 源构建
   （`%TEMP%\p116\build_new.ps1` → `[build] ok`）。
2. **同一工作区双跑**：沿用 P115 适配后的差分序列（实现轮脚本 `%TEMP%\p116\p116_diff.ps1`，
   由 P115 的 `diff_p114.ps1` 派生：「冲突 merge 后插入 `merge --abort`」版本，
   102 命令步 + 9 写文件步 + 1 二进制步 = 112 步），每一步分别喂给 old/new 两个 exe，
   比较 stdout/stderr 字节 + 退出码 + 捕获的 64-hex oid。
3. **P116 预期**：`VCS_MERGE_CONFLICT_STYLE` 未设置（默认 style），merge 决策/写序/输出与
   P115 逐字节一致；唯一差异是 `vcs help` 的 **1 行** style 说明 → **help 步排除**
   （`help_steps_excluded=1`），其余 **differences=0**。
4. **diff3 步不进差分**：diff3 是 P116 新增行为，旧 exe 不认识 env 变量；由 smoke 4 条（§4.2）
   与 git 对拍（§4.3）覆盖。差分只证明「默认风格非 diff3 路径」零回归。
5. **覆盖边界（如实）**：差分只证明命令序列级行为一致，不覆盖并发（同 ref 两进程）、
   崩溃窗口（kill 在 rename 前）、文件系统差异（大小写/长路径/非 ACP 字符）；
   P115 的差分脚本仍未固化到仓库（P115 §6 #8 遗留），P117 建议一并固化。

### 4.5 本文实测（文档轮，doc-worker40，2026-12-01 04:03）

- **只读核对基线**（P115 commit `b107ac41`，2026-12-01 03:49:25）：`code_vcs.cpp` **2,727 行**、
  `code_vcs.h` **163 行**；tree/commit 747/101、497/73；index 1,115/82、odb 1,307/137、
  refs 560/57；smoke **545**（[smoke.ps1](../../ai/code-package/validation/smoke.ps1) 的
  `Check` 断言实测）；build 源列表 **32**。
- **P116 实现快照**（2026-12-01 04:01，工作区、未提交；实现轮 merge-worker 落地）：
  `code_vcs_merge.cpp` **1,487 行**、`code_vcs_merge.h` **108 行**；`code_vcs.cpp` **1,367 行**、
  `code_vcs.h` **153 行**；`build.ps1`/`build_gen.ps1` 源列表 **33**；
  `code_vcs.cpp` 的 `my_init` 接线 [:97-101]，`sync_repo` 发布 [:130-132]，
  `cmd_merge` 薄包装 [:1233-1235]，help style 说明 [:211]。
- **diff3 实测**（用实现轮构建的 `code_cli_new.exe`，2026-12-01 04:03，`%TEMP%` 隔离仓库）：
  - 单块冲突 `VCS_MERGE_CONFLICT_STYLE=diff3`：工作区输出
    `<<<<<<< ours / O1 / ||||||| base / B / ======= / T1 / >>>>>>> conf`（base hunk 正确）；
  - 多冲突分组（base 5 行、两个改动区隔 1 行）：diff3 输出 **2 个冲突块**、公共行 `C` 落在
    两块之间，与 `git -c merge.conflictStyle=diff3` 完全同构；默认 style 输出 **1 个块**
    （ZEALOUS 合并），与 git `merge.conflictStyle=merge` 同构；
  - add/add：diff3 输出空 base 段（`||||||| base` 后直接 `=======`），`ls-files --stage`
    只有 stage 2/3（无 1），与 P113 契约一致；
  - 非法 `VCS_MERGE_CONFLICT_STYLE=bogus`：`vcs_error: invalid VCS_MERGE_CONFLICT_STYLE:
    bogus (must be diff3 or merge)`、exit 1，且未写 `MERGE_HEAD`/marker（无副作用）。
- **capability.json 改后**：`python -c "import json; json.load(...)"` 通过 `json_ok items=35`，
  `vcs-object-store` note 末尾为 `; P116 merge worker/diff3`；
  `python ai\code-package\tools\capability_check.py` →
  `capability=ok total=35 supported=35 partial=0 planned=0`。
- **build 源列表实测**：`build.ps1`/`build_gen.ps1` 各 **33** 条 `(Join-Path ...)`。
- 正式门禁（build/smoke/差分/oracle/doc_links）由 Lead 集成时回填（§4.1 `<!-- LEAD: -->`）。

### 4.6 待 Lead 回填清单

1. `build.ps1`/`build_gen.ps1` 0 error / 0 warning（**33 源**）官方结果；
2. `smoke.ps1` 新增 4 条后的 **pass=549 fail=0**、4 条标签/字面量（若条数变化同步 §4.2）；
3. §4.3 git diff3 对拍的正式结果（用例数/差异数，标签规约后 0 差异）；
4. §4.4 旧/新差分官方结果（102 命令步 0 差异，`help_steps_excluded=1`）；
5. `action_diff` 20/20/20、`vcs_oracle.ps1` 不变、Linux 分支编译 0 warning；
6. `doc_links` broken=0 与 capability note 集成后复查（35/35/0/0）；
7. 最终实现行数/行号确认（P116 快照 1,367/153/108/1,487；若实现轮继续修补则以代码为准）。

---

## 5. 限制（如实）

1. **只新增一个 worker**：P116 只拆 merge（`Ccode_vcs_merge`）；104 §5.2 的 10 个 worker 里
   已落 Odb/Refs/Index/Tree/Commit 与（名单外的）Merge，`Repo/Status/Rev/Util/Walk` 仍未拆；
   status/diff/rev 也不在名单内但同样还在命令层。
2. **命令层仍 1,367 行**：远超 104 §5.1 的 800 行阈值；P117 必须继续拆（§6 #4）。
3. **diff3 只影响 marker 渲染**：冲突判定（P110 文件级 + P113 行级）、干净合并结果、index
   stage、abort/continue、对象字节全部与 style 无关；base 段**不参与**任何合并决策。
4. **无 `merge.conflictStyle` 配置读取**：只有 `VCS_MERGE_CONFLICT_STYLE` 环境变量；
   无 CLI `--conflict-style`、无 `.git/config`/`.code/config`、无 `.gitattributes` merge driver。
5. **无 `zdiff3`**：只支持 `merge`/`diff3`；非法值直接失败（不静默回退），`zdiff3` 报错。
6. **受控反向边保留**：`cmd_merge(args, Ccode_vcs &vcs)` 借 `vcs.find_repo()/vcs.cwd`，
   `merge_continue(vcs)` 借 `vcs.merge_index_stages()`；worker 头前向声明 + `.cpp` include
   `code_vcs.h`，仍有 P115 §5 #3 记录的耦合（治理留到 P117）。
7. **whole-file 兜底比 git 保守**：P113 的 add/add 空侧等仍报冲突并给整文件 marker + 整 base
   段，而 git 会 auto-merge（P113 遗留，P116 不修）。
8. **CRLF 不一致**：marker 行固定 LF，内容行保留 `\r`；git 对 CRLF 文件会写 CRLF marker 行
   （P113 遗留限制延续，diff3 段同样如此）。
9. **无 rebase / cherry-pick / stash**：无 `CHERRY_PICK_HEAD`/`REBASE_HEAD`，无单父重放；
   `commit`/`checkout` 的 merge 守卫只认 `MERGE_HEAD`（P115 语义延续）。
10. **无 remote fetch/push / clone / packfile**：refs 只有本地 loose refs/HEAD；无远程引用、
    packed-refs、对象压缩与传输协议。
11. **index 写侧未拆**：`merge_index_stages` 仍在命令层；`save_binary_index` 仍由
    `Ccode_vcs_index` 直接调用；无 stat cache/`index --upgrade`。
12. **`merge <new-target>` 进行中不拒绝**：P115 只守卫 commit/checkout；merge 进行中再发起
    merge 仍可能走 clean/ff 路径（git 会拒绝；P116 未扩大范围）。
13. **abort/continue 的既有语义限制**：`merge --abort` 不做 dirty 检查；`merge --continue` 不支持
    `--no-edit`/编辑器；无 `MERGE_MODE`/`ORIG_HEAD`（P113/P114/P115 遗留）。
14. **默认 style 的 marker 标签与 git 不同**：`ours`/`<target>`/`base` vs git 的
    `HEAD`/`<branch>`/`<base-oid>`；对拍必须规约标签（§4.3/§3.5）。
15. **异常输入**：非法 style 值在**默认冲突写侧**才报错；clean/ff/`--no-markers` 等路径不读
    该 env（因此 typo 在这些路径「不生效也不报错」——行为冻结优先，已如实记录）。
16. **平台未验证**：Linux 分支只编译未运行；CRLF、长路径/非 ACP 字符受 P106–P115 同样限制。
17. **差分/单测未固化**：P116 的 `%TEMP%\p116\p116_diff.ps1` 与 diff3 手工对拍仍在
    `%TEMP%`，未进仓库；`CODE_VCS_MERGE_TEST` 守卫 `main` 只是占位（P116 未补单测）。
18. **不落 SQL / 不联动 tree-opt / 不改动作表**：P116 不新增 `code_v3_*` 表；`vcs` 仍 `BIT20`；
    64 个壳类保持空壳；不新增 oracle 脚本（对拍方法见 §4.3）。
19. **文档索引/归档未同步**：README/DEVELOPER-GUIDE/AGENTS §5/104 §7/108–112 §7 的 smoke/
    capability/文档索引数字由 Lead 集成时统一回填（本文写域外）。
20. **实现轮自测不是正式门禁**：§4.5 的 build/smoke/差分/diff3 快照由实现轮与 Lead 回填；
    官方 build/smoke/oracle 以 `<!-- LEAD: -->` 为准。

---

## 6. P117 建议

1. **rebase / cherry-pick**（P115 §6 #4 延续）：在 merge worker 的 commit/tree 骨架上引入
   `CHERRY_PICK_HEAD`/`REBASE_HEAD` 状态文件与单父重放；`--continue/--skip/--abort` 三入口与
   merge 共享状态清理与输出契约；把 P115 的 commit/checkout 守卫扩展为「rebase/cherry-pick
   进行中拒绝」。
2. **index worker（写侧）**（P115 §6 #2）：把 `save_index`/冲突态 DIRC v2 写/`add` 的 stage
   处理、stat cache、`ls-files -u/--unmerged`、`index --upgrade` 收进 `Ccode_vcs_index`，
   统一文本/二进制两种编码；为 diff 的三侧输出铺路。
3. **remote 族：fetch/push**（104 §4.5 顺延）：最小 `remote`/`fetch`/`push`（本地 file:// 传输
   或 HTTP 骨架），依赖 refs CAS/远端 ref 命名空间；packfile/压缩可作为后续轮。
4. **status/rev/walk/util/repo worker**：按 104 §5.2 继续拆，把 `code_vcs.cpp` 从 1,367 行降到
   800 行内；顺带统一 `CcodeVcs*` 命名（104 决策与 `Ccode_vcs_*` 的偏差，见 §1.5 #4）。
5. **冲突风格产品化**：读 `.code/config` 的 `merge.conflictStyle`（或 CLI `--conflict-style`），
   支持 `zdiff3`；把 env 保留为覆盖/测试入口；同时对齐 CRLF marker（P113 §6 #4）。
6. **守卫补全**：`merge <new-target>` 进行中拒绝、`commit --no-edit` 收尾（或明确继续拒绝）、
   `MERGE_MODE`/`ORIG_HEAD`、`checkout --ours/--theirs`、`add -u` 自动 stage 已解决路径。
7. **worker 反向依赖治理**（P115 §6 #7）：把 `cmd_xxx(args, Ccode_vcs &vcs)` 的回调改为显式
   上下文（refs/tree/index 引用或 `Ccode_vcs_work` 小对象），让 worker 子命令体不再 include
   `code_vcs.h`；同时决定「worker 是否允许打印 stdout」并把结论写回 104 §5.1。
8. **差分/对拍/单测固化**：把 P115 的 `diff_p114.ps1` 与 P116 的 git diff3 对拍固化为
   `ai/code-package/validation/vcs_split_diff.ps1` / `vcs_diff3_oracle.ps1`（old-exe/git 缺失时
   skipped），纳入 `tools_check`；`CODE_VCS_MERGE_TEST` 守卫 `main` 补 diff3 marker/EAGER 分组/
   非法 style 单测。
9. **文档/归档同步**：README/DEVELOPER-GUIDE/AGENTS §5/104 §7/108–112 §7 的 smoke 549、
   capability note、文档索引 01–113 统一回填；本文的行数表在 P117 落地后再核对一次。

---

## 7. 版本

| 项 | 值 |
| --- | --- |
| 轮次 | **P116**（`Ccode_vcs_merge` worker 拆分 + `VCS_MERGE_CONFLICT_STYLE=diff3` 的 `\|\|\|\|\|\|\| base` 段：默认 2-way 逐字节不变；build 源 32 → 33；help +1 行） |
| 新增 | `doc/code-database/113-p116-merge-worker-diff3.md`（本文，doc-worker40，task-109） |
| 修改 | `ai/code-package/validation/capability.json`：`vcs-object-store` note 追加 `; P116 merge worker/diff3`（条目 35 不变，35/35/0/0） |
| 实现（写域外，P116 快照 2026-12-01 04:01） | 新增 `src/code/code_vcs_merge.cpp`（1,487 行）、`src/code/code_vcs_merge.h`（108 行）；修改 `src/code/code_vcs.cpp`（1,367 行）、`src/code/code_vcs.h`（153 行）；`build.ps1`/`build_gen.ps1` 各 +1 源；`smoke.ps1` 由 Lead 加 4 条 diff3/拆分断言；最终行号以代码为准 |
| capability_check | `capability=ok total=35 supported=35 partial=0 planned=0`（doc-worker40 实测，2026-12-01） |
| doc_links_check | `doc_links=ok files=118 links=1302`（无 broken，即 broken=0；doc-worker40 实测，Lead 集成后复查） |
| smoke | 545 + 4 = **549**（`<!-- LEAD: pass=549 fail=0 -->`；Lead 集成 smoke.ps1 后回填） |
| build | `<!-- LEAD: build/build_gen 0 error 0 warning，33 源 -->` |
| 旧/新差分 | `<!-- LEAD: 102 命令步 0 差异（help 步排除） -->` |
| git diff3 对拍 | `<!-- LEAD: diff3_oracle=ok cases=N（标签规约后 0 差异） -->` |
| vcs_oracle | `<!-- LEAD: vcs_oracle=ok ...（无 git 则 skipped，不算失败） -->` |
| 实现轮自测 | `<!-- LEAD: 回填实现轮自测（build ok / 临时 smoke / diff3 手工对拍 / win+linux 独立编译） -->` |
| commit | `<!-- LEAD: 一行英文 ≤72 字符 -->` |
| tag | `code-package-p116`（Lead 决定是否推送） |
| 实测时间/环境 | 2026-12-01（Asia/Shanghai），Windows + Python 3.12 + git 2.45.2.windows.1；capability/diff3 手工对拍由 doc-worker40 实测；P116 实现由 merge-worker 落地、Lead 集成；行号以函数名为准 |
