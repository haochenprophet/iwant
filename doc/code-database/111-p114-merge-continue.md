# 111 P114：merge --continue / 冲突态 status（UU/AA/DU/UD）

> **轮次**：P114 = P113 §7 的「`merge --continue` 真实现」（[110-p113-diff3-conflict.md](110-p113-diff3-conflict.md)
> §7 #1）与「stage 语义闭环 / status 冲突码」（同文档 §7 #3）的最小落地；排程来源
> [107-p110-merge.md](107-p110-merge.md) §6（merge 排程）、[104-p107-code-folder-audit.md](104-p107-code-folder-audit.md)
> §4.5 R5–R6（merge 中间态链）与 §5.2（tree/index/commit 的 worker 拆分方向）。
> **任务**：P113 已把冲突做成**可恢复中间态**（工作区 2-way 标记 + `.code/index` DIRC v2
> stage 1/2/3 + `.code/MERGE_HEAD` + `merge --abort`），但 `merge --continue` 只是诚实占位，
> `status` 也不消费冲突态。P114 打通闭环：
> (a) 冲突时写 `.code/MERGE_MSG`（合并消息）与 `.code/MERGE_NAME`（target 原文）；
> (b) `merge --continue` 在「MERGE_HEAD 存在 + index 无未合并 stage」时，用 **stage 0** index 走
> write-tree 内核构建 tree、以 `HEAD` + `MERGE_HEAD` 为**双父**生成 merge commit、通过 lock+rename
> 原子写 ref/reflog，成功后清 `MERGE_HEAD`/`MERGE_MSG`/`MERGE_NAME`；
> (c) `status --porcelain` 把未合并 stage 映射为 **UU/AA/DU/UD** 冲突码，并在汇总行**追加**
> `conflicts=N` 字段（仅 N>0 时追加，无冲突汇总行逐字节不变）；
> (d) `add` 解决**单个路径**时保留其它冲突路径的 stage 1/2/3，最后一条冲突解决后 index 才回退
> L1 文本——多路径冲突可以逐文件解决。
> **写域**：本文只新增；`ai/code-package/validation/capability.json` 只在 `vcs-object-store`
> 的 note 末尾追加 `; P114 merge continue`（条目数 35 不变，仍 35/35/0/0）。
> `src/code/code_vcs.h/.cpp`、[smoke.ps1](../../ai/code-package/validation/smoke.ps1) 由 P114 实现轮
> （continue-worker）与 Lead 改，本文不越界。
> **证据**：P113 基线 `code_vcs.cpp` **3,549 行**、`code_vcs.h` **185 行**、
> [code_vcs_index.cpp](../../src/code/code_vcs_index.cpp) **1,115 行**、
> [code_vcs_index.h](../../src/code/code_vcs_index.h) **82 行**、
> [code_vcs_odb.cpp](../../src/code/code_vcs_odb.cpp)/[code_vcs_odb.h](../../src/code/code_vcs_odb.h)
> **1,307/137 行**、[code_vcs_refs.cpp](../../src/code/code_vcs_refs.cpp)/[code_vcs_refs.h](../../src/code/code_vcs_refs.h)
> **560/57 行**；code-cli smoke **539** 条（[smoke.ps1](../../ai/code-package/validation/smoke.ps1)
> 的 `Check` 断言总数，本文实测）。
> P114 实现轮（continue-worker）已于 2026-12-01 02:53 在**工作区落地**（未提交）：本文按实现快照
> 核对，快照行数 `code_vcs.cpp` **3,804 行**、`code_vcs.h` **199 行**（index/odb/refs 的 6 个文件不变）；
> **行号以函数名为准**，Lead 正式集成数字（build/smoke/oracle）用 `<!-- LEAD: ... -->` 占位。
> **输出契约**：冲突时 stdout 仍是 P110/P113 的 `vcs_merge_conflict <path>` 每路径一行 +
> `vcs_merge=failed conflicts=N`、exit 1（P114 不新增行）；`--continue` 成功新增
> `vcs_merge_continue=ok commit=<oid> parents=2 files=<N>`；`status --porcelain` 冲突行沿用
> `vcs_status_line <XY> <path>`（`XY` 为 `UU/AA/DU/UD`），汇总行仅在冲突数 >0 时追加 ` conflicts=N`；
> 其余既有行冻结。

---

## 0. 结论摘要

1. **P114 完成 merge 闭环**：`vcs merge <target>` 冲突 → 逐路径解决（编辑 + `vcs add`）→
   `vcs merge --continue` → 生成**双父 merge commit** 并原子移动当前分支，最后清掉
   `MERGE_HEAD`/`MERGE_MSG`/`MERGE_NAME`；不再只有 `--abort` 一条出路。
2. **三个状态文件**：P113 的 `.code/MERGE_HEAD`（目标 oid）之外，P114 新增
   `.code/MERGE_MSG`（合并提交消息）与 `.code/MERGE_NAME`（target 原文）；三者都是单行文本 +
   `\n`、都走 `code_vcs_write_file_locked`（`.lock` 独占 + fsync + rename）写入。
3. **`--continue` 的两条前置**：(a) `.code/MERGE_HEAD` 存在（否则
   `vcs_error: no merge in progress`，exit 1）；(b) `.code/index` **没有未合并 stage**
   （`merge_index_stages` 为空；否则 `vcs_error: unmerged index entries remain`，exit 1）。
   两条都在写任何对象/ref 之前判定，失败**不改仓库状态**，可继续解决后再试。
4. **tree 由 stage 0 构建**：continue 用既有 write-tree 内核 `write_index_tree`（`load_index` 只取
   stage 0 的 `path → blob oid`）写 tree 对象；未合并 stage 只用于拒绝判定，绝不进 tree。
5. **双父 commit**：parents 顺序 = **ours（HEAD）在前、theirs（MERGE_HEAD）在后**；身份/时间沿用
   P107 规则（`read_ident("", "", ident)`，无 `--author` 参数面）；消息优先级 =
   `MERGE_MSG` 内容 > 由 `MERGE_NAME` 生成的 P110 默认消息（`Merge branch '<name>'` /
   `Merge commit '<oid>'`）> `Merge <12 位短 oid>`；不启动编辑器。
6. **ref/reflog 原子写后清状态**：`refs.update_ref_atomic`（`.lock` 独占 + reflog 先追加 + rename）
   移动当前分支或 HEAD；**只有 ref 写成功后才**清三个状态文件，ref 失败保留 `MERGE_HEAD`，
   合并可重试（`<!-- LEAD: 重试 oid 可复现性复跑 -->`）。
7. **status 冲突码**：`vcs status --porcelain` 对每个未合并路径输出
   `vcs_status_line <UU|AA|DU|UD> <path>`，按 stage 掩码判定：
   有 ours+theirs → 有 base 为 `UU`、无 base 为 `AA`；只有 ours（stage 2）→ `UD`；
   只有 theirs（stage 3）→ `DU`；防御性兜底 `UU`。未合并路径**不计入** staged/unstaged/untracked。
8. **`conflicts` 字段兼容策略**：无冲突时汇总行**逐字节不变**
   `vcs_status=ok staged=%u unstaged=%u untracked=%u`；有冲突时在行尾追加
   ` conflicts=%u`（N = 未合并路径数）。P108–P113 的旧 smoke 断言按子串匹配继续成立。
9. **解决判定 = 用户显式 `add`**：P114 不自动扫描工作区（无 `add -u` 语义）；`--continue` 只信
   index。`add` 在冲突态下按路径解决：把该路径写回 stage 0、**保留其它路径的 stage 1/2/3**
   （仍写 DIRC v2），直到最后一条冲突被解决才写回 L1 文本 index。
10. **旧 `vcs status`（无 `--porcelain`）不变**：仍走 `walk_status` + `load_index` 的 stage 0 视图，
    冲突期间冲突路径显示 `D_` 一类；P114 只在 `--porcelain` 三区视图消费冲突 stage。
11. **`--abort` 一并清理三个状态文件**：P113 只删 `MERGE_HEAD`；P114 统一
    `code_vcs_merge_clear_state` 删 `MERGE_HEAD`/`MERGE_MSG`/`MERGE_NAME`（缺失不报错）；clean/ff
    merge 成功路径同样清理残留。
12. **门禁预期**：既有 smoke 539 保持 + 新增 5 条 = **543**（`<!-- LEAD: pass=543 fail=0 -->`）；
    `build`/`build_gen` 0 error / 0 warning（源列表仍 30，P114 不新增源文件）；`action_diff` 20/20/20
    不变；capability 仍 **35/35/0/0**；既有 `vcs_oracle.ps1` 结果不变。
13. **不做**（P115+，见 §6）：tree/commit/merge/status worker 拆分、rebase/cherry-pick、
    diff3 的 `||||||| base` 段、`add -u`/自动解决、`MERGE_MSG` 编辑器、`MERGE_MODE`/`ORIG_HEAD`、
    `commit`/`checkout` 的 MERGE_HEAD 守卫、完整 index v2 通用写侧、`AU/UA/DD`/rename 检测、remote 族。

---

## 1. 背景

### 1.1 P113 留下的冲突中间态

P113（[110-p113-diff3-conflict.md](110-p113-diff3-conflict.md)）把 merge 冲突从 P110 的「整单拒绝」
升级为 git 式中间态。冲突时（默认模式）：

```text
工作区        <path> 写入 2-way 标记（<<<<<<< ours / ======= / >>>>>>> <target>）
.code/index   DIRC v2，冲突路径写 stage 1=base / 2=ours / 3=theirs（缺失侧不写），干净路径 stage 0
.code/MERGE_HEAD  目标 commit oid + '\n'
HEAD/refs/reflog  不动；不写 commit；stdout 仍是 vcs_merge_conflict/vcs_merge=failed；exit 1
```

P113 同时给出恢复入口 `merge --abort`（HEAD tree 覆盖工作区 + 写回 L1 文本 index + 删 `MERGE_HEAD`，
输出 `vcs_merge_abort=ok, files=N`）。但**没有继续入口**：

```text
vcs merge --continue
# vcs_error: merge --continue not implemented (use --abort)     // P113 诚实占位
```

P113 实现落点（P113 快照行号）：`merge_conflict_state`
[code_vcs.cpp:2995](../../src/code/code_vcs.cpp)、`merge_abort` [:3159](../../src/code/code_vcs.cpp)、
`merge_continue` 占位 [:3199](../../src/code/code_vcs.cpp)、`cmd_merge` [:3219](../../src/code/code_vcs.cpp)、
merge state helpers [:846-869](../../src/code/code_vcs.cpp)。

### 1.2 P113 遗留的三个缺口

1. **无法「解决后续跑」**：冲突解决（编辑文件 + `vcs add`）之后没有命令能把这次合并收尾；
   `vcs commit` 也没有 MERGE_HEAD 守卫，直接提交会生成**单父**普通提交并留下 `MERGE_HEAD`
   （[110-p113-diff3-conflict.md](110-p113-diff3-conflict.md) §6 #5/#16）。
2. **没有 `MERGE_MSG`/`MERGE_NAME`**：P113 的冲突中间态只存目标 oid，不存「这次合并的提交消息」
   与 target 原文；即使实现 `--continue`，也拿不到合并时 `-m` 指定的消息（P110 的默认消息函数
   `code_vcs_merge_message` 只在**成功**路径调用，冲突路径未落盘）。
3. **status 不消费 stage**：`load_index`（[code_vcs.cpp:1305](../../src/code/code_vcs.cpp)）把 DIRC v2
   的 **stage 0** 取回旧 `map<path,oid>`，冲突路径（只有 1/2/3）在旧命令视角下「HEAD 有、index 无」，
   `status --porcelain` 显示 `D_`/`_D`，没有 git 的 `UU/AA/DU/UD`；冲突数量也不可见。
   另外 P113 的 `add` 一写就是 L1 文本 index（**所有** stage 丢弃），多路径冲突解决一个路径会
   顺手清掉其它路径的 stage，`--continue` 无从判断剩余冲突。

### 1.3 P114 要补的一块

| 能力 | P113 现状 | P114 |
| --- | --- | --- |
| 合并消息/target 落盘 | 无 | 冲突时写 `MERGE_MSG` + `MERGE_NAME` |
| 冲突解决检测 | 无 | `merge_index_stages` 为空才允许 continue，否则报错拒绝 |
| 继续合并 | 诚实占位 | `merge --continue`：stage 0 → tree → 双父 commit → 原子 ref/reflog → 清 `MERGE_*` |
| 多路径冲突解决 | `add` 丢弃所有 stage | `add` 按路径解决，保留其它路径 stage，最后一条才回 L1 |
| 冲突状态可见性 | `status` 看不到 stage | `--porcelain` 输出 `UU/AA/DU/UD` + 汇总 `conflicts=N`（仅 N>0） |
| 状态清理 | `--abort`/clean merge 只清 `MERGE_HEAD` | 统一清理 `MERGE_HEAD` + `MERGE_MSG` + `MERGE_NAME` |
| 旧输出兼容 | 539 条 smoke | 539 + 5 = 543（新增断言见 §4.2） |

P114 仍是**命令层增量**：`vcs` 子命令仍 17 个、动作表不动（`vcs` = `BIT20`）、不新增 `.cpp`
（build 源列表仍 30）、不落 SQL、不改对象/树字节格式。

### 1.4 范围与非目标

| 做（P114） | 不做（P115+，见 §6） |
| --- | --- |
| `merge --continue` 真实现（前置/双父/消息/tree/ref/reflog/清理） | `add -u` 式自动解决、`commit`/`checkout` 的 MERGE_HEAD 守卫 |
| 冲突时写 `MERGE_MSG`/`MERGE_NAME`；abort/clean/ff 统一清理 | `MERGE_MSG` 编辑器 / `GIT_EDITOR` / `-e`；`MERGE_MODE`/`ORIG_HEAD` |
| `add` 冲突态按路径解决（保留其它 stage） | `add --all`/`-u`、`checkout --ours/--theirs` |
| `status --porcelain` 的 `UU/AA/DU/UD` + `conflicts=N` 追加字段 | `AU/UA/DD`、rename/copy 检测、`ls-files -u`、diff 三侧输出 |
| 旧 539 断言零回归 + 新增 5 条（Lead 写入 smoke） | tree/commit/merge/status worker 拆分、rebase/cherry-pick、diff3 base 段 |

---

## 2. 设计

> 本节按 P114 实现快照（2026-12-01 02:53，工作区未提交）核对。P114 只改 2 个已存在源文件
> （`src/code/code_vcs.h`、`src/code/code_vcs.cpp`）；`smoke.ps1` 由 Lead 集成；
> `code_vcs_odb.*`/`code_vcs_refs.*`/`code_vcs_index.*` **不改**（复用其既有能力）。
> **行号以函数名为准**。

### 2.1 文件、类、依赖

```text
src/code/code_vcs.h            + merge_conflict_state 增加 message 参数（[code_vcs.h:158-164]）
                               + merge_continue 注释改为真实现（[code_vcs.h:166]）
                               + merge_index_stages 声明（path -> 1<<stage，[code_vcs.h:167]）
                               + P114 注释段与 Not implemented 列表更新（[code_vcs.h:67-83]）
src/code/code_vcs.cpp          + CODE_VCS_MERGE_MSG_FILE / CODE_VCS_MERGE_NAME_FILE /
                                 CODE_VCS_MERGE_SHORT_OID 常量（[:33-35]）
                               + merge state helpers：state_path/write_file/clear_file/clear_state
                                 与 conflict_code（[:849-910]）
                               + merge_conflict_state：写 MERGE_MSG/MERGE_NAME（[:3293-3297]）
                               + merge_continue：真实现（[:3356-3456]）
                               + merge_abort：清理三个状态文件（[:3343]）
                               + cmd_add：冲突态按路径解决、保留其它 stage（[:1611-1658]）
                               + status_porcelain：冲突码 + conflicts 字段（[:2131-2219]）
                               + cmd_merge：冲突分支计算 state_message 并传参（[:3622-3629]）
                               + help：status 冲突码行 + merge --abort/--continue 行（[:1006,1017,1018]）
src/code/code_vcs_index.*      不改：read_index 已能读 DIRC v2/v3（含 stage）；save_binary_index 已有
src/code/code_vcs_refs.*       不改：update_ref_atomic 已实现 lock+rename+reflog 顺序
src/code/code_vcs_odb.*        不改：write_object/build_commit_payload/read_text 复用
```

**依赖方向不变**：`Ccode_vcs`（命令层）→ `Ccode_vcs_odb` / `Ccode_vcs_refs` / `Ccode_vcs_index`；
`Ccode_vcs` 已持有值成员 `odb`/`refs`/`index`（[code_vcs.h:90-92](../../src/code/code_vcs.h)），
P114 不引入新成员、不新增文件、不改动作表。

**复用的既有 helper**（P114 快照行号）：

| 用途 | 既有函数 |
| --- | --- |
| 从 index 写 tree（write-tree 内核） | `write_index_tree`（[code_vcs.cpp:1767](../../src/code/code_vcs.cpp)）→ `build_files_tree`/`write_tree_node` |
| 写 commit 对象 | `odb.build_commit_payload` / `odb.write_object`（[code_vcs_odb.h:129-131](../../src/code/code_vcs_odb.h)） |
| 原子写 ref + reflog | `refs.update_ref_atomic`（[code_vcs_refs.cpp:218](../../src/code/code_vcs_refs.cpp)） |
| 读 HEAD / HEAD tree | `refs.read_head` / `refs.head_tree_files`（[code_vcs_refs.h:37/49](../../src/code/code_vcs_refs.h)） |
| 读 index（含 stage） | `Ccode_vcs_index::read_index`（[code_vcs_index.h](../../src/code/code_vcs_index.h)） |
| 身份/时间 | `read_ident` + `code_vcs_ident_text`（[code_vcs.cpp:1811](../../src/code/code_vcs.cpp)） |
| 默认 merge 消息 | `code_vcs_merge_message`（[code_vcs_refs.cpp:11](../../src/code/code_vcs_refs.cpp)） |
| 单行文本原子写/删除 | `code_vcs_write_file_locked` / `code_vcs_file_exists`（[code_vcs_odb.h:58/71](../../src/code/code_vcs_odb.h)） |
| 对象文本读 | `odb.read_text`（[code_vcs_odb.h:110](../../src/code/code_vcs_odb.h)） |

### 2.2 命令语法与参数

```text
code_cli.exe vcs merge --continue
code_cli.exe vcs status --porcelain
```

- `--continue` 仍是**独占模式**（P113 参数解析沿用，P114 不改语法）：不能带 target，也不能与
  `-m`/`--ff-only`/`--no-ff`/`--no-markers` 组合；`--abort` 与 `--continue` 同时给 →
  `vcs_error: options --abort and --continue are mutually exclusive`；再带其它参数 →
  `vcs_error:` + 统一 usage（`CODE_VCS_MERGE_USAGE`，[code_vcs.cpp:27-28](../../src/code/code_vcs.cpp)）。
- 解析顺序不变：先收布尔 → 独占校验 → `find_repo()` → `continue_mode` 直接
  `return merge_continue()`（[code_vcs.cpp:3563-3569](../../src/code/code_vcs.cpp)）；因此**非仓库**
  里先报 `not a repository ...`，进仓库后才判 `no merge in progress`。
- `status` 参数面完全不变（`--short` / `--porcelain`）；P114 只改 `--porcelain` 的**输出内容**，
  不新增开关；旧 `status`（无 `--porcelain`）行为不变。
- `--no-markers` 语义不变（P110 整单拒绝）：不写工作区/index/`MERGE_HEAD`/`MERGE_MSG`/`MERGE_NAME`，
  因此该分支之后 `--continue` 仍报 `no merge in progress`。

### 2.3 状态文件：`MERGE_HEAD` / `MERGE_MSG` / `MERGE_NAME`

```text
路径：<repo_root>/.code/MERGE_HEAD  内容：<target_commit_oid>\n          // 64 位小写 hex
路径：<repo_root>/.code/MERGE_MSG   内容：<合并提交消息>\n              // 命令行 -m 或默认消息
路径：<repo_root>/.code/MERGE_NAME  内容：<target 原文>\n               // 如 conf / refs/heads/conf / oid
写入：默认冲突写侧（merge_conflict_state）在 .code/index（DIRC v2）之后，
      顺序 MERGE_HEAD → MERGE_MSG → MERGE_NAME，每行都走 code_vcs_write_file_locked
      （同目录 .lock 独占 + fsync + rename，[code_vcs.cpp:867-871]）
清理：merge --continue 成功（ref 更新之后）、merge --abort 成功、clean/ff merge 成功
      （统一 code_vcs_merge_clear_state，[:888-893]；缺失文件不报错，删除失败只 warn）
```

- **消息来源（P114 写入时）**：`cmd_merge` 冲突分支计算
  `state_message = have_message ? message : code_vcs_merge_message(target, target_oid)`，
  `code_vcs_strip_trailing_newlines` 后传给 `merge_conflict_state`
  （[code_vcs.cpp:3622-3629](../../src/code/code_vcs.cpp)）。即：
  `-m <message>` 优先；缺省规则同 P110 成功路径——短分支名/`refs/heads/<name>` →
  `Merge branch '<name>'`，否则（oid 等）→ `Merge commit '<oid>'`
  （[code_vcs_refs.cpp:11-27](../../src/code/code_vcs_refs.cpp)）。
- **`MERGE_NAME` 的用途**：只服务 `--continue` 的**回退默认消息**——若用户删掉了 `MERGE_MSG`，
  还能用 target 原文重建 P110 默认消息；git 没有这个文件（见 §5 #4）。
- **不写的内容**：不写 git 风格注释段（`# Conflicts:` 之类）、不写 `MERGE_MODE`/`ORIG_HEAD`；
  冲突 stdout 不新增行、不打印这三个文件的内容。
- **`--no-markers` 分支不写、`--abort`/clean/ff 会清**：保证「冲突中间态存在」判据始终是
  `MERGE_HEAD`（`code_vcs_merge_in_progress`，[:861-864](../../src/code/code_vcs.cpp)）。

### 2.4 冲突态 index 的读取与 unmerged 判定

`merge --continue` 必须先回答「冲突是否已解决」。判据 = **index 里是否还有 stage != 0 的条目**：

```text
merge_index_stages(stages):                         // [code_vcs.cpp:2104-2120]
  .code/index 不存在 -> stages 为空（无冲突可报）
  Ccode_vcs_index::read_index(<repo>/.code/index, entries, source)
      source=git  -> DIRC v2/v3（冲突态；条目带 stage 1/2/3）
      source=text -> L1 文本（解决后 add 写回；条目全 stage 0）
  stage 0 条目跳过；其余 stages[path] |= 1u << stage
  （bit 1 = base stage 1，bit 2 = ours stage 2，bit 3 = theirs stage 3）
```

- stages 非空 → **拒绝 continue**：`vcs_error: unmerged index entries remain`、exit 1
  （[code_vcs.cpp:3382-3387](../../src/code/code_vcs.cpp)）；**不写 tree/commit/ref，不动 `MERGE_*`**。
- stages 为空 → continue 用 `write_index_tree`（进而 `load_index` 只取 stage 0）构建 tree；
  stage 1/2/3 的 blob 不参与。
- 与 `load_index` 的关系：`load_index` 只取 stage 0（P113 升级，[:1305-1333](../../src/code/code_vcs.cpp)）；
  continue/status/add 需要**知道 stage 是否存在**，因此统一走 `merge_index_stages`（内部直接用
  `Ccode_vcs_index::read_index` 拿全量条目），不能只依赖 `map<path,oid>`。
- text index 的 stage 恒 0（P112 `read_text_index` 行为），所以「全部解决后」的 L1 index 天然通过判定。

### 2.5 `merge --continue` 总流程

```text
merge_continue():                                   // [code_vcs.cpp:3356-3456]，入口已 find_repo
  1. MERGE_HEAD 不存在 -> vcs_error: no merge in progress, return 1          [:3377-3381]
  2. merge_index_stages(stages)
       读 index 失败 -> 其内部 vcs_error（如 invalid index ...），return 1
       stages 非空   -> vcs_error: unmerged index entries remain, return 1   [:3382-3387]
  3. 读 MERGE_HEAD 文本（max CODE_VCS_MAX_REF=4096）
       读失败 -> vcs_error: can not read merge state: <path>                  [:3388-3392]
       trim 后非 64hex -> vcs_error: invalid MERGE_HEAD: <text>               [:3394-3398]
       读对象失败 -> odb 的 vcs_error；类型非 commit ->
                     vcs_error: MERGE_HEAD is not a commit: <sha>             [:3405-3410]
  4. refs.read_head(head_ref, head_sha)；head_sha 空 -> vcs_error: no commits yet [:3412-3416]
  5. 消息优先级：MERGE_MSG 存在 -> odb.read_text（max 1 MiB）
                   读失败 -> vcs_error: can not read merge message: <path>    [:3419-3427]
                 else MERGE_NAME 存在且可读 -> trim 后非空 ->
                   message = code_vcs_merge_message(target_name, merge_sha)    [:3428-3436]
                 else message = "Merge " + merge_sha.substr(0, 12)             [:3438]
       code_vcs_strip_trailing_newlines(message)
  6. read_ident("", "", ident) -> ident_line                                    [:3440-3441]
  7. write_index_tree(tree_oid, files)   // stage 0 index -> tree 对象          [:3442]
  8. parents = [head_sha, merge_sha]（ours 在前、theirs 在后）                  [:3443-3444]
  9. odb.build_commit_payload + odb.write_object("commit", payload, commit_oid) [:3445-3446]
 10. ref_name = head_ref.empty() ? "HEAD" : head_ref
     refs.update_ref_atomic(ref_name, commit_oid, head_sha, ident_line, message) [:3447-3451]
        -> 失败：return 1，三个状态文件保留（合并可重试）
 11. code_vcs_merge_clear_state() 清 MERGE_HEAD/MERGE_MSG/MERGE_NAME            [:3452]
 12. printf("vcs_merge_continue=ok commit=%s parents=2 files=%llu\n", ...)     [:3453-3454]
     return 0
```

关键设计点：

1. **先拒绝后落盘**：MERGE_HEAD 判据 → unmerged 判据 → 读对象/HEAD/消息 → 写 tree/commit →
   写 ref → 清状态。前两步失败不产生任何写入。
2. **不碰工作区**：continue 只信 index——冲突期间对工作区的编辑只有 `vcs add` 之后才进 index/tree；
   未 stage 的工作区改动被忽略（git 会检查工作区是否还有冲突标记，我们**不做**，见 §5 #5）。
3. **写序（崩溃窗口最小化）**：对象（tree/commit）→ ref（lock+reflog+rename）→ 清 `MERGE_*` → stdout。
   tree/commit 写失败无可见状态；ref 写失败 `MERGE_HEAD` 仍在，重跑 continue 幂等生成同一 commit
   （同 tree/父/身份/消息 ⇒ 同 oid，P107 可复现性；`update_ref_atomic` 的 old_sha 只写 reflog，
   不是真 CAS，见 §5 #10）。
4. **`files` 计数**：成功行的 `files=` 是 `write_index_tree` 返回的 stage 0 文件数（提交树体量），
   不是工作区文件数、不是冲突数。
5. **空 index / 空 tree**：`write_index_tree` 对空 index 写空 tree 对象（合法），continue 会提交
   「无文件」的 merge commit——不做额外拒绝（与 git 允许空合并树一致）。
6. **`MERGE_MSG` 的换行**：写状态文件时 `code_vcs_write_file_locked` 统一补一个 `\n`；
   continue 读取后 `code_vcs_strip_trailing_newlines` 再交给 `build_commit_payload`（后者补一个尾
   `\n`），保证同消息同 oid。
7. **reflog**：成功后 `update_ref_atomic` 自动追加 `logs/HEAD` + `logs/refs/heads/<name>` 两条
   （P111 原则：reflog 先于 ref rename 追加，rename 失败保留旧 ref）；reflog 消息 = 合并消息首行。

### 2.6 双父 commit 与消息规则

commit payload 沿用 P107/P110 格式（[code_vcs.h:30-32](../../src/code/code_vcs.h)）：

```text
tree <tree_oid>\n
parent <head_sha>\n                 // ours（HEAD）
parent <merge_head_oid>\n           // theirs（.code/MERGE_HEAD）
author <name> <email> <unix> <tz>\n
committer <name> <email> <unix> <tz>\n
\n
<message>\n
```

- **父顺序固定** ours, theirs（与 P110 clean merge 相同）；`vcs log` 的 `parents=<N>` 为 2。
- **身份**：`read_ident("", "", ident)`——continue 不接受 `--author`/`--date`；同一状态重试时，
  只要环境变量/默认时间与消息不变，commit oid 可复现。
- **消息**：`MERGE_MSG` 优先（存在即使用，即使为空）；否则 `MERGE_NAME` 重建 P110 默认消息；
  都不可用 → `Merge <12 位短 oid>`。消息**不**追加 `# Conflicts:` 列表（简化；见 §5 #4）。
- **`-m` 与冲突**：`merge -m <msg>` 在冲突时把消息写进 `MERGE_MSG`，continue 用它作为 merge commit
  消息；clean merge 的 `-m` 行为不变（P110）。

### 2.7 `status --porcelain` 的冲突码与 `conflicts` 字段

**冲突码（`code_vcs_conflict_code(stages)`，[code_vcs.cpp:900-910](../../src/code/code_vcs.cpp)）**：

| stage 掩码（ours / theirs / base） | 含义 | 输出 |
| --- | --- | --- |
| ours + theirs + base | 双方都修改同一文件 | `UU` |
| ours + theirs，无 base | 双方都新增（add/add） | `AA` |
| 只有 ours（stage 2） | ours 修改、theirs 删除 | `UD` |
| 只有 theirs（stage 3） | ours 删除、theirs 修改 | `DU` |
| 其它（防御兜底） | 单侧无 base 的异常组合 | `UU` |

- P113 冲突写侧的实际组合：both-modified → 1/2/3 → `UU`；add/add → 2/3 → `AA`；
  delete/modify → 1/3 → `DU` 或 1/2 → `UD`；因此四类码覆盖全部既有冲突场景（§5 #1 的近似边界）。
- 行格式不变：`vcs_status_line <XY> <path>`，路径仍是仓库相对 `/` 路径；冲突路径**不走**
  `??`/`D_`/`_D`/`A_` 旧列，避免同一路径出现两行（[:2178-2183](../../src/code/code_vcs.cpp)）。
- **计数兼容**：未合并路径**不计入** `staged`/`unstaged`/`untracked`，只计入 `conflicts`。
- **汇总行兼容策略**（硬约束，[:2209-2217](../../src/code/code_vcs.cpp)）：
  - 无冲突时：`vcs_status=ok staged=%u unstaged=%u untracked=%u` **逐字节不变**；
  - 有冲突时：在**行尾追加** ` conflicts=%u`，前缀保持原样
    （如 `vcs_status=ok staged=0 unstaged=0 untracked=0 conflicts=1`）；
  - 旧 smoke 用子串匹配，追加字段不破坏它们；新 smoke 断言 `conflicts=1` 走追加字段。
- **`add` 解决后**：冲突路径变 stage 0 条目；当最后一条冲突解决时 `cmd_add` 写回 **L1 文本**
  index（[code_vcs.cpp:1653-1657](../../src/code/code_vcs.cpp)），`status --porcelain` 恢复
  普通 XY/干净行、不再有 `conflicts` 字段。
- **旧 `status`（无 `--porcelain`）不变**：继续走 `walk_status` + `load_index` 的 stage 0 视图，
  冲突期间冲突路径仍显示 `D_` 一类（P113 边界，P114 不修）。

### 2.8 输出契约（硬约束）

| 情形 | stdout | stderr | 退出码 |
| --- | --- | --- | --- |
| 冲突（默认模式，P113 行为） | `vcs_merge_conflict <path>` 每路径 + `vcs_merge=failed conflicts=<N>` | 无 | 1 |
| 冲突后 `status --porcelain` | 冲突行 `vcs_status_line UU/AA/DU/UD <path>`；汇总行有冲突时追加 ` conflicts=<N>` | 无 | 0 |
| `--continue` 成功 | `vcs_merge_continue=ok commit=<oid> parents=2 files=<N>` | 无 | 0 |
| `--continue` 无进行中 merge | — | `vcs_error: no merge in progress` | 1 |
| `--continue` 仍有未合并 stage | — | `vcs_error: unmerged index entries remain` | 1 |
| `--continue` MERGE_HEAD 读失败 | — | `vcs_error: can not read merge state: <path>` | 1 |
| `--continue` MERGE_HEAD 非法 | — | `vcs_error: invalid MERGE_HEAD: <text>` | 1 |
| `--continue` MERGE_HEAD 非 commit | — | `vcs_error: MERGE_HEAD is not a commit: <sha>` | 1 |
| `--continue` MERGE_MSG 读失败 | — | `vcs_error: can not read merge message: <path>` | 1 |
| `--continue` ref 写失败 | — | refs 层 `vcs_error:`（如 `ref locked: ...`），`MERGE_*` 保留 | 1 |
| `--abort` 成功 | `vcs_merge_abort=ok, files=<N>` | 无 | 0 |
| `--abort` 无进行中 merge | — | `vcs_error: no merge in progress` | 1 |
| `--abort` 与 `--continue` 同给 | — | `vcs_error: options --abort and --continue are mutually exclusive` | 1 |
| 非仓库 | — | `vcs_error: not a repository (no .code directory from <cwd>)` | 1 |
| clean/ff/up-to-date merge | 与 P110 逐字节相同 | 无 | 0 |

- **冲突 stdout 不新增行**：P110/P113 的 `vcs_merge_conflict`/`vcs_merge=failed` 保持；
  三个状态文件落盘不打印任何行。
- **continue 成功行逐字**：`vcs_merge_continue=ok commit=<64hex> parents=2 files=<N>`（`files` 为
  `%llu`）；smoke 断言可按 `vcs_merge_continue=ok` + `parents=2` 匹配。
- **先落盘后打印**：continue 的 tree/commit/ref 写成功、状态清理之后才打印成功行；任一失败走
  `vcs_error:`。

### 2.9 既有行为零影响

1. **clean/ff/up-to-date merge**：输出/写序/对象字节与 P110 相同；唯一变化是成功路径统一清理
   `MERGE_HEAD`/`MERGE_MSG`/`MERGE_NAME`（正常仓库无残留，幂等）。
2. **普通仓库的旧命令**：`add`/`commit`/`checkout`/`diff`/`read-tree`/`ls-files` 在非冲突态
   逐字节不变（`cmd_add` 仅在 `merge_index_stages` 非空时才走「保留 stage」分支）。
3. **冲突态旧命令的读面**：仍与 P113 相同（stage 0 视图）；P114 只新增 `--porcelain` 冲突码与
   `add` 的逐路径解决。
4. **动作表/枚举/壳类不动**：`vcs` = `BIT20`；`action_diff` 20/20/20；`Ccode_merge` 等壳类仍空壳。
5. **构建**：不新增 `.cpp`，build 源列表仍 30；`Makefile` 通配无需改。
6. **help 更新（P114 快照，逐字节，[code_vcs.cpp:995-1023](../../src/code/code_vcs.cpp)）**：

```text
  status --porcelain      three-way HEAD/index/work tree status as XY lines
                          conflict codes: UU both modified, AA both added, DU deleted by us, UD deleted by them
  merge --abort           restore the HEAD tree into work tree/index and drop the merge state
  merge --continue        commit a resolved merge: stage-0 index, parents HEAD+MERGE_HEAD, reflog
```

7. **头文件注释**：`code_vcs.h` 新增 P114 段（[:67-78](../../src/code/code_vcs.h)）与
   「Not implemented」更新（[:79-83](../../src/code/code_vcs.h)：diff3 base、`MERGE_MODE`/`ORIG_HEAD`、
   commit/checkout 的 MERGE_HEAD 守卫仍缺）。
8. **smoke**：既有 539 条中只有 P113 的 `vcs merge continue stub` 断言需要**替换文本**
   （P114 后不再报 `not implemented`；未解决时是 `unmerged index entries remain`），条数不变；
   再新增 5 条（§4.2），总 543。

### 2.10 实现落点（P114 快照 2026-12-01 02:53，行号以函数名为准）

| 改动 | 位置 | 说明 |
| --- | --- | --- |
| 常量 | `code_vcs.cpp:33-35` | `MERGE_MSG`/`MERGE_NAME` 文件名、短 oid 长度 12 |
| merge state helpers | `code_vcs.cpp:849-910` | state_path/write_file/clear_file/clear_state + `conflict_code` |
| abort 清理 | `merge_abort`（[:3309-3346]） | 统一清三个状态文件，行 `vcs_merge_abort=ok, files=N` |
| continue | `merge_continue`（[:3356-3456]） | 前置/unmerged/tree/双父/ref/清理/输出（§2.5） |
| 冲突写侧 | `merge_conflict_state`（[:3142-3304]） | message 参数 + MERGE_MSG/MERGE_NAME（[:3293-3297]） |
| 冲突消息计算 | `cmd_merge`（[:3622-3629]） | `-m` 或默认消息 → state_message |
| status 冲突码 | `merge_index_stages`（[:2104-2120]）+ `status_porcelain`（[:2131-2219]） | stage 掩码 → UU/AA/DU/UD；`conflicts` 追加 |
| add 逐路径解决 | `cmd_add`（[:1611-1658]） | 保留其它路径 stage；最后一条解决后回 L1 |
| help | `cmd_help`（[:995-1023]） | status 冲突码行 + merge 两行（§2.9 #6） |
| save/clean | `cmd_merge`（[:3659]） | 成功路径 `code_vcs_merge_clear_state` |
| smoke | [smoke.ps1](../../ai/code-package/validation/smoke.ps1) `vcsRepo7` 段 | 旧 stub 断言替换 + 新增 5 条（Lead） |
| capability | [capability.json](../../ai/code-package/validation/capability.json) | note 追加 `; P114 merge continue`（35 不变） |

**P114 实现快照**：`code_vcs.cpp` **3,804 行**、`code_vcs.h` **199 行**；实现轮自测证据由
continue-worker/Lead 回填（`<!-- LEAD: 实现轮自测 build/临时 smoke 数字 -->`）；官方门禁见 §4.1。

---

## 3. 使用示例

> 以下命令假设 `code_cli.exe` 在 `ai/code-package/validation/`；oid 只写前 8 位示意，实际为 64 位
> 小写 hex。输出按 P114 契约书写，最终行以 Lead 构建回填为准（`<!-- LEAD: ... -->`）。

### 3.1 构造冲突（P113 行为 + P114 状态文件）

```powershell
cd $env:TEMP; New-Item -ItemType Directory p114_demo; cd p114_demo
& code_cli.exe vcs init .
Set-Content -Path a.txt -Value 'base' -NoNewline
& code_cli.exe vcs add a.txt; & code_cli.exe vcs commit -m 'base'
& code_cli.exe vcs branch feature; & code_cli.exe vcs checkout feature
Set-Content -Path a.txt -Value 'feature-side' -NoNewline
& code_cli.exe vcs commit -a -m 'feature side'
& code_cli.exe vcs checkout master
Set-Content -Path a.txt -Value 'master-side' -NoNewline
& code_cli.exe vcs commit -a -m 'master side'
& code_cli.exe vcs merge feature
# vcs_merge_conflict a.txt
# vcs_merge=failed conflicts=1          (exit 1)
Get-Content .code\MERGE_HEAD
# <feature-branch-commit-oid>
Get-Content .code\MERGE_MSG
# Merge branch 'feature'               ← P114 新增：冲突时落盘消息
Get-Content .code\MERGE_NAME
# feature                              ← P114 新增：target 原文
```

### 3.2 `status --porcelain` 冲突码

```powershell
& code_cli.exe vcs status --porcelain
# vcs_status_line UU a.txt
# vcs_status=ok staged=0 unstaged=0 untracked=0 conflicts=1    ← 行尾追加 conflicts
```

- 冲突期间 HEAD/分支 ref 未动：`vcs branch` 的 `*` 仍在 master；
- 旧 `vcs status`（不带 `--porcelain`）与 P113 一致（冲突路径按 stage 0 视图显示，不是 `UU`）。

### 3.3 解决冲突并 `--continue`

```powershell
Set-Content -Path a.txt -Value 'merged-side' -NoNewline
& code_cli.exe vcs add a.txt
& code_cli.exe vcs status --porcelain
# vcs_status=ok staged=0 unstaged=0 untracked=0                   ← 无冲突行、无 conflicts 字段
& code_cli.exe vcs merge --continue
# vcs_merge_continue=ok commit=<merge-commit> parents=2 files=1   (exit 0)
& code_cli.exe vcs log
# vcs_log sha=<merge-commit> tree=<tree> parents=2 ...            ← 双父
Test-Path .code\MERGE_HEAD
# False
Test-Path .code\MERGE_MSG
# False
Test-Path .code\MERGE_NAME
# False
```

- 默认消息 = `Merge branch 'feature'`（`MERGE_MSG` 内容）；用 `merge -m 'custom'` 构造冲突时，
  continue 的消息就是 `custom`（消息首行进 reflog）。
- 身份/时间同环境变量（`VCS_AUTHOR_NAME/EMAIL/DATE`）；同 tree+父+消息+身份 ⇒ 同 commit oid。

### 3.4 未解决时 `--continue` 被拒绝

```powershell
# 冲突后直接 --continue（没有 vcs add）
& code_cli.exe vcs merge --continue
# vcs_error: unmerged index entries remain                     (exit 1)
Test-Path .code\MERGE_HEAD
# True                                                          ← 中间态保留，可继续解决
```

### 3.5 多路径冲突：逐路径解决

```powershell
# 两个文件冲突后只解决 a.txt
& code_cli.exe vcs add a.txt
& code_cli.exe vcs status --porcelain
# vcs_status_line UU b.txt
# vcs_status=ok staged=0 unstaged=0 untracked=0 conflicts=1
& code_cli.exe vcs merge --continue
# vcs_error: unmerged index entries remain                     (exit 1；b.txt 仍未解决)
& code_cli.exe vcs add b.txt
& code_cli.exe vcs merge --continue
# vcs_merge_continue=ok commit=<oid> parents=2 files=2        (exit 0；index 回 L1 文本)
```

### 3.6 `--abort` 一并清理三个状态文件

```powershell
& code_cli.exe vcs merge --abort
# vcs_merge_abort=ok, files=1
Test-Path .code\MERGE_HEAD   # False
Test-Path .code\MERGE_MSG    # False
Test-Path .code\MERGE_NAME   # False
Get-Content a.txt
# master-side                                                   ← 恢复 HEAD 内容
```

### 3.7 clean merge 不受影响

```powershell
# 两分支改不同文件：无冲突
& code_cli.exe vcs merge feature2
# vcs_merge=ok type=merge from=<ours> to=<theirs> commit=<new> files=N   (exit 0)
Test-Path .code\MERGE_MSG
# False
& code_cli.exe vcs status --porcelain
# vcs_status=ok staged=0 unstaged=0 untracked=0                  ← 无 conflicts 字段
```

---

## 4. 验证

### 4.1 门禁表（Lead 集成实测回填）

| 门禁 | 期望 | 实测 |
| --- | --- | --- |
| `powershell -File ai\code-package\validation\build.ps1` | 0 error / 0 warning（30 源，不新增文件） | `<!-- LEAD: build 0/0 -->` |
| `powershell -File ai\code-package\validation\build_gen.ps1` | 0 error / 0 warning | `<!-- LEAD: build_gen 0/0 -->` |
| `powershell -File ai\code-package\validation\smoke.ps1` | 539 + 5 = **543**，fail=0 | `<!-- LEAD: pass=543 fail=0 -->` |
| 旧 `vcs merge continue stub` 断言 | 替换为 P114 语义（条数不变） | `<!-- LEAD: 旧断言替换后 539 不回归 -->` |
| `python ai\code-package\tools\action_diff.py` | 20/20/20 不变（不动动作表） | `<!-- LEAD: action_diff=ok actions=20 enum_bits=20 table_words=20 -->` |
| `powershell -File ai\code-package\validation\vcs_oracle.ps1` | 既有对象对拍结果不变（无 git 则 skipped） | `<!-- LEAD: vcs_oracle=ok objects=5 ... -->` |
| git 对拍（§4.3） | 同 DAG/内容/身份/时间下的 merge commit oid 与 git sha256 仓库一致；`status --porcelain` 冲突码对齐 | `<!-- LEAD: merge continue oracle ok -->` |
| `python ai\code-package\tools\capability_check.py` | `total=35 supported=35 partial=0 planned=0` | `capability=ok total=35 supported=35 partial=0 planned=0`（本文实测） |
| `python ai\code-package\tools\doc_links_check.py` | broken=0（本文加入后） | 本文实测，见 §4.4 |
| P107–P113 旧 vcs 断言 | 除 continue stub 断言替换外全绿（539 条不回归） | `<!-- LEAD: 旧 vcs 断言全绿 -->` |

### 4.2 smoke 新增 5 条（预期，Lead 写入 `vcsRepo7` 段）

在 [smoke.ps1](../../ai/code-package/validation/smoke.ps1) 既有 `vcsRepo7` 冲突场景（P113 的 6 条）
之后接续：先断言冲突态可见性，再解决并 continue。预期 **539 + 5 = 543**：

| # | 建议断言标签 | 构造 | 断言内容（字面量按实现快照） |
| --- | --- | --- | --- |
| 1 | `vcs status conflicts` | 默认 `merge conf` 冲突后（P113 已有中间态） | 输出含 `vcs_status_line UU a.txt` 且汇总行含 `conflicts=1` |
| 2 | `vcs merge continue unresolved` | 不 `add` 直接 `merge --continue` | exit ≠0 且输出含 `vcs_error: unmerged index entries remain` |
| 3 | `vcs merge continue ok` | `Set-Content a.txt 'merged-side'` + `vcs add a.txt` + `merge --continue` | exit 0 且输出含 `vcs_merge_continue=ok` / `parents=2` |
| 4 | `vcs merge continue parents` | 同上后 `vcs log` | `vcs_log=ok` 且输出含 `parents=2`（双父 merge commit） |
| 5 | `vcs merge continue clean` | 同上后 `status --porcelain` + `Test-Path` 三个状态文件 | 工作区为解决后内容、`vcs_status=ok staged=0 unstaged=0 untracked=0`、`MERGE_HEAD`/`MERGE_MSG`/`MERGE_NAME` 均不存在 |

- 旧断言 `vcs merge continue stub`（P113 :1444，匹配 `merge --continue not implemented`）必须随 P114
  改为 #2 或删除后由 #2 覆盖——**只改文本/调用，条数不变**（539 口径）。
- 新增 5 条依旧在 `vcsRepo7` 临时目录内、不依赖本机 git；continue 断言的输出行字面量以实现快照为准
  （`<!-- LEAD: 回填 smoke 5 条的标签/行号/字面量 -->`）。

### 4.3 git 对拍

**A. merge commit oid 对拍（同 DAG/内容/身份/时间）**

```powershell
# 两侧同样构造 base → feature/conf（theirs 改 a.txt）→ master（ours 改 a.txt）→ 冲突
# 解决内容固定为 'merged-side'；身份/时间固定：
$env:GIT_AUTHOR_NAME='iwant'; $env:GIT_AUTHOR_EMAIL='iwant@localhost'
$env:GIT_COMMITTER_NAME='iwant'; $env:GIT_COMMITTER_EMAIL='iwant@localhost'
$env:GIT_AUTHOR_DATE='1700000000 +0800'; $env:GIT_COMMITTER_DATE='1700000000 +0800'
# git 侧：git -c core.autocrlf=false merge conf（冲突）→ git add a.txt → git commit --no-edit
# code 侧：vcs merge conf → vcs add a.txt → vcs merge --continue
# 断言：两侧 merge commit 的 tree oid 相同、两个 parent oid 相同；
#       默认消息都是 Merge branch 'conf'（MERGE_MSG 首行）→ commit oid 相同
```

- 默认消息在 git `--no-edit` 下是 `Merge branch 'conf'`（与本实现 `code_vcs_merge_message` 规则一致）；
  若 code 侧消息行尾/空行归一化不同，先对拍 **tree + parent 集合 + 消息文本**，commit oid 只在
  消息逐字节一致时才要求相同（差异如实记入 `<!-- LEAD: -->`）。
- 对象名同源（P107 `vcs_oracle.ps1` 已证 blob/tree/commit oid 与 git sha256 一致）。

**B. `status --porcelain` 冲突码对拍**

```powershell
# git 侧：冲突后 git status --porcelain=v1
#   UU a.txt
# code 侧：vcs status --porcelain
#   vcs_status_line UU a.txt
# 归一化：去掉 "vcs_status_line " 前缀、git 行首两列对齐后逐行比较
```

- 覆盖四种组合：both-modified（UU）、add/add（AA）、delete/modify 两个方向（DU/UD）；
  构造与 P113 §4.7 相同；git 侧 `git status --porcelain` 的输出语义作为 oracle。
- git 还可能输出 `AU/UA/DD`（我们的 P113 写侧不产生这些组合，不做）；rename 检测不比较。

**C. MERGE_MSG / 状态清理对拍**

```powershell
git rev-parse MERGE_HEAD                 # 目标 commit oid
Get-Content .code\MERGE_HEAD             # 同一 oid + '\n'
Get-Content .code\MERGE_MSG              # 与 git 的 .git/MERGE_MSG 比较：只比较消息首行（去掉注释段）
Get-Content .code\MERGE_NAME             # 我们的扩展文件，git 无对应物，不比较
# merge --continue / --abort 成功后：三个 .code/MERGE_* 都不存在
```

- git 的 `MERGE_MSG` 含 `# Conflicts:` 注释段（编辑器用），我们**不写注释段**；只比较**首行
  默认消息**（`Merge branch '<name>'`）或 `-m` 文本，注释段差异如实记入 §5。
- 本机无 git → 全部对拍 skipped（不阻塞、不静默通过）。

### 4.4 本文实测（文档轮，doc-worker38）

- `capability.json` 改后 `python -c "import json; json.load(...)"` 通过：`json_ok items=35`，
  `vcs-object-store` note 末尾为 `; P114 merge continue`；
- `python ai/code-package/tools/capability_check.py`：
  `capability=ok total=35 supported=35 partial=0 planned=0`；
- `python ai/code-package/tools/doc_links_check.py`（本文加入后）：`<!-- LEAD: 回填 doc_links -->`
  （当前实测：`doc_links=ok files=116 links=1194`，broken=0）；
- 基线：smoke `Check` 断言 **539**（本文实测），P113 快照行数见文档头；
- **P114 实现快照**（2026-12-01 02:53 工作区、未提交；实现轮 continue-worker 落地）：
  `code_vcs.cpp` **3,804 行**、`code_vcs.h` **199 行**；`code_vcs_index.*`（1,115/82）、
  `code_vcs_odb.*`（1,307/137）、`code_vcs_refs.*`（560/57）不变；新增
  `MERGE_MSG`/`MERGE_NAME`、`merge_continue`、`merge_index_stages`、`cmd_add` 逐路径解决、
  `status_porcelain` 冲突码（行号见 §2.10）；
- 实现轮自测证据由 continue-worker/Lead 回填（`<!-- LEAD: 实现轮自测（build/临时 smoke 数字） -->`，
  非正式门禁）。

### 4.5 待 Lead 回填清单

1. `build.ps1`/`build_gen.ps1` 0 error / 0 warning（30 源）官方结果；`action_diff` 20/20/20；
   `vcs_oracle` 不变；
2. `smoke.ps1` 旧 `continue stub` 断言替换 + 新增 5 条后的官方 **pass=543 fail=0**、5 条标签/行号/字面量；
3. §4.3 A/B/C 对拍结果（merge commit oid / status 冲突码 / MERGE_MSG+清理）；
4. doc_links broken=0 与 capability note 集成后复查（35/35/0/0）；
5. 最终实现行数/行号确认（P114 快照：3,804/199；若实现轮继续修补则以代码为准）。

---

## 5. 限制（如实）

1. **冲突码语义是近似**：`code_vcs_conflict_code` 用 stage 位掩码判断，只输出 P113 写侧能产生的
   `UU/AA/DU/UD`；不输出 `AU/UA/DD`；不检测 rename/copy（重命名的 git 状态会与本实现不同）；
   单侧无 base 的异常组合防御性报 `UU`。
2. **没有 `add -u` 式自动解决**：P114 不扫描工作区、不自动把「删除了的文件」或「已编辑文件」
   stage；用户必须显式 `vcs add <path>` 才能让 `--continue` 看到解决（`--continue` 只信 index）。
   多路径冲突需要逐路径 `add`（每条 `add` 保留其它路径 stage）。
3. **没有 `MERGE_MSG` 编辑器**：`--continue` 不能改提交消息（无 `-e`/`GIT_EDITOR`/交互输入）；
   消息只能来自冲突时的 `-m` 或默认规则；`MERGE_MSG` 存在即使用（即使空），只有文件缺失才回退
   `MERGE_NAME` 默认消息、再回退 `Merge <12 位短 oid>`。
4. **状态文件不是 git 兼容格式**：`MERGE_MSG` 不写 `# Conflicts:` 注释段；`MERGE_NAME` 是本实现
   的扩展文件（git 没有），只用于默认消息回退；`Merge <短 oid>` 兜底消息是自定义格式。
5. **continue 不检查工作区**：未 stage 的工作区改动被忽略；不检查工作区是否仍有 `<<<<<<<` 标记
   （git 会检查并拒绝）；工作区里删除但未 `add` 的文件同样不会从 tree 消失。
6. **没有 `commit`/`checkout` 的 MERGE_HEAD 守卫**（P114 头注释仍列为 Not implemented）：冲突期间
   直接 `vcs commit -m ...` 仍会按 stage 0 生成**单父**普通提交并留下 `MERGE_HEAD`/`MERGE_MSG`
   （P113 遗留）；`commit -a` 会把标记内容重新 add 成 stage 0；`checkout` 也不拒绝 merge 进行中。
7. **`--abort` 仍是「丢弃中间态」**：不做 dirty 检查，冲突后手工修改的 tracked 内容会被 HEAD 覆盖；
   现在会同时删 `MERGE_HEAD`/`MERGE_MSG`/`MERGE_NAME`。
8. **空 index/空 tree**：全部冲突路径被删除后 `--continue` 会提交空 tree 的 merge commit（允许），
   实现不额外拒绝；`files=0`。
9. **状态清理非事务**：continue 的「ref 写成功 → 清 `MERGE_*`」之间崩溃会留下
   「ref 已移动 + 状态文件仍在」；此时再 `--continue` 会以新 HEAD 为第一父再生成一个 merge commit
   （`update_ref_atomic` 的 old_sha 只写 reflog，不是真 CAS，见 #10）。删除失败只 warn。
10. **并发未加锁**：`.lock` 只保护单文件（ref/index/状态文件）；「读 HEAD → 写 commit → update ref」
    期间另一进程的 commit/merge 不会被检测（`update_ref_atomic` 不比较当前 ref 值，P109 已知债务）。
11. **对象/路径上限沿用**：单文件 64 MiB（`CODE_VCS_MAX_FILE`）、`MERGE_MSG` 读取上限 1 MiB
    （`CODE_VCS_MAX_MESSAGE`）、`MERGE_HEAD` 读取上限 4,096；path ≤4096/段 ≤255、递归 ≤128；
    超限错误走 `vcs_error:`；不改对象库格式（裸 SHA-256、无 zlib/packfile）。
12. **跨平台未验证**：Linux 分支只编译未运行；CRLF 文件、长路径/非 ACP 字符受 P106–P113 同样限制；
    冲突标记行恒 LF（P113 #4）。
13. **不落 SQL / 不联动 tree/opt / 不改动作表**：P114 不新增 `code_v3_*` 表；`vcs` 仍 `BIT20`；
    64 个壳类保持空壳；不新增 oracle 脚本（§4.3 的方法留待固化）。
14. **文档索引/归档未同步**：README/DEVELOPER-GUIDE/104 §7/108 §7/AGENTS §5 的 smoke/capability/
    文档索引数字由 Lead 集成时统一回填（本文写域外）。
15. **实现轮自测不是门禁**：本文 §4.4 的实现快照/自测数字由实现轮与 Lead 回填；官方 build/smoke/
    oracle 以 `<!-- LEAD: -->` 为准。

---

## 6. P115 建议

1. **tree/commit/merge/status worker 拆分（104 §5.2 主线，首要）**：`code_vcs.cpp` P114 后
   **3,804 行**；把 tree 写入（`write_tree_node`/`write_files_tree`/`write_index_tree`）、commit
   构造（`build_commit_payload`/`write_object("commit")`/ref 收尾）、merge 状态机
   （conflict state/continue/abort）、status 计算拆成 `Ccode_vcs_tree`/`Ccode_vcs_commit`/
   `Ccode_vcs_merge`/`Ccode_vcs_status` worker（单类单文件、`: public Object`、不实现 `deal_cmd`、
   不打印 CLI 行）；build 源列表同步（30 → 34）。
2. **`commit`/`checkout` 的 merge 状态守卫 + 自动收尾**：`MERGE_HEAD` 存在时 `vcs commit` 要么拒绝
   并提示 `merge --continue`，要么像 git 一样自动把 `MERGE_HEAD` 作为第二父收尾；补
   `MERGE_MODE`/`ORIG_HEAD`、`commit --no-edit`、`checkout` 拒绝进行中 merge。
3. **`add -u` / 冲突解决便利**：`vcs add -u`（tracked 全量 stage，含删除）、`add --all`、
   `checkout --ours/--theirs`、`merge --continue` 前的工作区标记检查（`<<<<<<<` 检测）与
   `--continue` 的 `-m` 改消息（编辑器可选）。
4. **rebase / cherry-pick**：复用 P114 的「状态文件/消息/tree/ref 原子写」骨架，引入
   `CHERRY_PICK_HEAD`/`REBASE_HEAD` 状态与单父重放；`--continue/--skip/--abort` 三入口；
   与 `merge --continue` 共享状态清理/输出契约。
5. **diff3 base 段**：把 P113 的 2-way 标记升级为可选 `||||||| base` 段
   （`merge.conflictStyle=merge|diff3|zdiff3`、`--conflict-style`），补 `merge-file` 的
   ZEALOUS_ALNUM 对齐。
6. **index v2 通用写侧**：`save_index` 自动/按配置写 DIRC v2（stat cache、扩展段 TREE/REUC）、
   `index --upgrade`/`--debug-index`，让冲突态与普通态统一编码；为 `ls-files -u`/`diff` 三侧输出铺路。
7. **status 语义补全**：`AU/UA/DD`、rename/copy 检测、`ls-files -u/--unmerged`、`diff` 未合并条目
   三侧输出；`--short` 格式也消费冲突态；旧 status 也显示冲突。
8. **oracle/单测固化**：把 §4.3 的 A/B/C 固化成 `vcs_merge_oracle.ps1`（git 缺失 skipped，纳入
   `tools_check`）；`CODE_VCS_TEST` 守卫 main 补 continue 场景（未解决拒绝/解决成功/双父/清理/
   多路径逐条解决/空 tree）。
9. **文档/归档同步**：README/DEVELOPER-GUIDE/104 §7/108 §7/AGENTS §5 的 smoke 543、capability note、
   文档索引 01–111 统一回填；`Ccode_vcs_*` 命名与 104 的 `CcodeVcs*` 计划统一。

---

## 7. 版本

| 项 | 值 |
| --- | --- |
| 轮次 | **P114**（merge --continue：MERGE_MSG/MERGE_NAME + unmerged 守卫 + stage 0 tree + 双父 commit + 原子 ref/reflog + 清三个状态文件；status --porcelain 冲突码 UU/AA/DU/UD + conflicts 追加字段；add 逐路径解决） |
| 新增 | `doc/code-database/111-p114-merge-continue.md`（本文，doc-worker38，task-107） |
| 修改 | `ai/code-package/validation/capability.json`：`vcs-object-store` note 追加 `; P114 merge continue`（条目 35 不变，35/35/0/0） |
| 实现（写域外，P114 快照 2026-12-01 02:53） | `src/code/code_vcs.h/.cpp`（3,804/199 行）：MERGE_MSG/MERGE_NAME、`merge_continue`、`merge_index_stages`、`merge_conflict_state` 消息参数、abort/clean 统一清理、`cmd_add` 逐路径解决、`status_porcelain` 冲突码、help；`smoke.ps1` 旧 stub 断言替换 + 新增 5 条；最终行号以代码为准 |
| capability_check | `capability=ok total=35 supported=35 partial=0 planned=0`（doc-worker38 实测，2026-12-01） |
| doc_links_check | `doc_links=ok files=116 links=1194`（doc-worker38 实测，broken=0；基线 115 文件/1,147 链接，本文 +1 文件） |
| smoke | 539 + 5 = **543**（`<!-- LEAD: pass=543 fail=0 -->`；Lead 集成 smoke.ps1 后回填） |
| build | `<!-- LEAD: build/build_gen 0 error 0 warning，30 源 -->` |
| git 对拍 | `<!-- LEAD: merge continue commit oid / status 冲突码 / MERGE_MSG+清理 oracle 结果 -->` |
| 实现轮自测 | `<!-- LEAD: 回填实现轮自测数字（临时构建，非正式门禁） -->` |
| commit | `<!-- LEAD: 一行英文 ≤72 字符 -->` |
| tag | `code-package-p114`（Lead 决定是否推送） |
| 实测时间/环境 | 2026-12-01（Asia/Shanghai），Windows + Python 3.12；capability/doc_links 由 doc-worker38 实测；P114 实现由 continue-worker 落地、Lead 集成；行号以函数名为准 |
