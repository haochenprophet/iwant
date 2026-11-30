# 105 P108：三区状态 `status --porcelain`、`diff [--cached]` 与 `rev-list`

> **轮次**：P108 = R3（git 52 命令排程里的「diff + status 三态 + rev-list」，
> 见 [104-p107-code-folder-audit.md](104-p107-code-folder-audit.md) §4.5、
> [103-p106-git-vcs-map.md](103-p106-git-vcs-map.md) §9.5）。
> **任务**：P107 已把提交链（对象库/tree/commit/add/log/refs）打通；P108 补三个查看面：
> HEAD↔index↔worktree 三区状态（`--porcelain` XY）、工作区/暂存区差异（`diff`/`--cached`）、
> 提交历史列表（`rev-list --max-count`）。
> **写域**：本文只新增；`ai/code-package/validation/capability.json` 只在 `vcs-object-store`
> 的 note 末尾追加 `; P108 status XY/diff/rev-list`（条目数 35 不变）。
> `src/code/code_vcs.*`、`smoke.ps1` 由 P108 实现轮 / Lead 改，本文不越界。
> **证据**：设计契约来自 Lead（2026-12-01 00:5x）；代码行号是 **P108 实现快照**
> （`code_vcs.cpp` 3,070 行、`code_vcs.h` 162 行，[code_vcs.h:34-40](../../src/code/code_vcs.h)
> 的 Round 3 注释），后续轮次会移动行号，**以函数名为准**；
> 实测数字用 `<!-- LEAD: ... -->` 占位。

---

## 0. 结论摘要

1. **`status --porcelain`**：把 P107 的两态（index×worktree）扩成 **HEAD×index×worktree 三区**，
   逐行 `vcs_status_line <XY> <path>`（**空列用 `_`**，只列有变化的路径）：
   基础码 `??` / `A_` / `_M` / `M_` / `D_` / `_D`，
   XY 两列独立判定（也会出现 `MM`、`AM` 等组合码）；
   汇总 `vcs_status=ok staged=S unstaged=U untracked=T`。
2. **兼容策略**：`status` 不带 `--porcelain` 时**保持 P107 输出一字不改**
   （`vcs_status=ok untracked=N modified=M` + `vcs_status_line ??|M <path>`），
   头文件注释明确「Legacy status output ... stays byte-identical」
   （[code_vcs.h:37-38](../../src/code/code_vcs.h)）；P106/P107 的旧 smoke 断言不受影响。
3. **`diff [--cached]`**：默认「worktree vs index」，`--cached` 为「index vs HEAD tree」；
   文件级 unified 头（`--- a/<path>` / `+++ b/<path>` / 单个 `@@`）+ `-`/`+` 行，
   公共前后缀先裁掉，**每侧最多 100 行、每文件最多 200 行差异输出**；
   单侧 >16 MiB 或前 8000 字节含 NUL → 跳过。
   汇总 `vcs_diff=ok files=N added=A removed=R skipped=K`；无差异 files=0、exit 0。
   注意：**默认 diff 也要求 HEAD 已有提交**（未出生 HEAD 报 `no commits yet`、exit 1），
   `--cached` 才允许未出生 HEAD（以空树为基准）。
4. **`rev-list [--max-count N]`**：从 **HEAD** 沿**第一父**链输出
   `vcs_rev_list_line <oid>`，汇总 `vcs_rev_list=ok commits=N`；`--max-count N`
   （也接受 `--max-count=N`）截断，N 为 0 时输出 0 条、exit 0；空仓库 exit 1。
   只接受 `--max-count`，不接受别的修订参数（不同于 `git rev-list <rev>`）。
5. **门禁**：smoke 新增 6 条断言，`511 + 6 = 517`；`build` 0 error / 0 warning；
   capability 仍 35 条（35/0/0）；`action_diff` 仍 20/20/20（P108 不动动作表）。
   <!-- LEAD: 实测 smoke / build / oracle 数字回填 §4 -->
6. **不做**（P109+）：rename/二进制 diff 的完整语义、合并拓扑、分支/标签/切换、引擎拆文件、
   `.git` 互操作。

---

## 1. 背景

### 1.1 P107 已完成提交链，但只「能提交」，不「能看」

P106/P107 在 [src/code/code_vcs.cpp](../../src/code/code_vcs.cpp) 上落了 git 风格对象库
（`.code/objects`、SHA-256、raw loose 对象）与最小提交链，`vcs` 子命令由
`Ccode_vcs::run`（[code_vcs.cpp:965](../../src/code/code_vcs.cpp)）路由：

| 能力 | 子命令 | P108 快照证据（函数/行） |
| --- | --- | --- |
| 对象库 | `init` / `hash-object` / `cat-file` | `cmd_init`（[:1059](../../src/code/code_vcs.cpp)）、`cmd_hash_object`（[:1378](../../src/code/code_vcs.cpp)）、`cmd_cat_file`（[:1438](../../src/code/code_vcs.cpp)） |
| 引用 | `rev-parse` | `resolve_rev`（[:1520](../../src/code/code_vcs.cpp)）、`read_head`（[:1569](../../src/code/code_vcs.cpp)） |
| 提交链 | `add` / `write-tree` / `commit` / `log` | `cmd_add`（[:2011](../../src/code/code_vcs.cpp)）、`write_index_tree`（[:2155](../../src/code/code_vcs.cpp)）、`cmd_commit`（[:2346](../../src/code/code_vcs.cpp)）、`cmd_log`（[:2472](../../src/code/code_vcs.cpp)） |
| 两态状态 | `status`（无选项） | `cmd_status`（[:2820](../../src/code/code_vcs.cpp)）/`walk_status`（[:2749](../../src/code/code_vcs.cpp)） |

P107 结束时 code-cli smoke **511/511**，其中 vcs 断言 13 条
（[smoke.ps1:1258-1304](../../ai/code-package/validation/smoke.ps1)），
`vcs_oracle.ps1` 用本机 git 2.45 对拍 blob/tree/commit 对象 oid 通过
（P107 note，见 `capability.json` 的 `vcs-object-store` 条目）。

### 1.2 P108 要补的三块（缺口来自 104 §8 与 103 §9.5）

1. **status 只有两态**：P107 的 `walk_status` 只拿 `.code/index` 与工作区比，
   输出 `??`（未跟踪）/`M`（工作区改动）；**看不到 HEAD 侧**，无法回答
   「哪些改动已暂存、哪些还在工作区」。git 的 `status --porcelain` 用 XY 两列表达三区。
2. **没有 diff**：`Ccode_diff` 是空壳；103 §2.3 把 `diff [--staged]` 定为 R3。
   P107 有 index、有 HEAD tree、有工作区，但三者没有比较入口；tree 只有写入
   （`build_index_tree`/`write_tree_node`，[:2065](../../src/code/code_vcs.cpp)/[:2105](../../src/code/code_vcs.cpp)），
   没有读取。
3. **没有历史列表**：`cmd_log`（[:2472](../../src/code/code_vcs.cpp)）会沿父链打印
   `vcs_log sha=... tree=... parents=... author=... subject=...`，但只面向人读；
   脚本要的是**纯 oid 列表 + 条数上限**，即 `rev-list --max-count`。
   父链遍历本身已存在（`cmd_log` 只取 `commit.parents[0]`，第一父）。

### 1.3 范围与非目标

| 做 | 不做（P109+，见 §6） |
| --- | --- |
| `status --porcelain` 三区 XY + 兼容旧输出 | rename/冲突/ignore 规则 |
| `diff`（worktree↔index）与 `diff --cached`（index↔HEAD） | 二进制内容 diff、`--stat`/`--name-only` |
| `rev-list [--max-count N]`（第一父、oid 列表） | `--count`/`--all`/`--topo-order`/`--objects` |
| 只改 `src/code/code_vcs.h/.cpp`；不动动作表（20 行/`CODE_ACTION_COUNT`=21） | 改 `code_action.*`/`actions.kdb`/新 SQL 表 |
| `smoke.ps1` 追加 6 条断言；capability note 追加一处 | 改 README/AGENTS/104 等写域外文档（Lead 集成时统一） |

---

## 2. 设计

### 2.1 三区模型：HEAD / INDEX / WORKTREE

| 区 | 落盘位置 | 读取入口（P108 快照） |
| --- | --- | --- |
| **HEAD** | `.code/refs/heads/<name>` → commit 对象 → `tree` 字段 | `read_head`（[:1569](../../src/code/code_vcs.cpp)）、`resolve_rev`（[:1520](../../src/code/code_vcs.cpp)）、`parse_commit`（[:2270](../../src/code/code_vcs.cpp)） |
| **INDEX（暂存区）** | `.code/index`，每行 `<sha256> <path>`（`/` 分隔） | `load_index`（[:1762](../../src/code/code_vcs.cpp)）、`save_index`（[:1809](../../src/code/code_vcs.cpp)） |
| **WORKTREE（工作区）** | `<repo_root>` 下除 `.code` 外的文件 | `walk_worktree`（[:2630](../../src/code/code_vcs.cpp)） |

三区两两比较得到三种状态：

- **HEAD ↔ INDEX** = staged（已暂存；暂存区相对上次提交的变化）；
- **INDEX ↔ WORKTREE** = unstaged（已跟踪文件在工作区又改/删了）；
- **HEAD/INDEX 都不含、WORKTREE 存在** = untracked（未跟踪）。

P108 新增了 **HEAD tree 只读解析**（P107 只有写入）：

- `flatten_tree`（[:2538](../../src/code/code_vcs.cpp)）：递归解析 tree payload
  （entry 为 `"<mode> <name>\0<32 字节 raw oid>"`，目录 mode `40000`），
  产出扁平 `path → blob oid`；
- `head_tree_files`（[:2603](../../src/code/code_vcs.cpp)）：HEAD 符号引用 → commit → tree；
  **未出生分支（无提交）返回空 map**（[:2612](../../src/code/code_vcs.cpp)）；
- `walk_worktree`（[:2630](../../src/code/code_vcs.cpp)）：遍历工作区并算每个文件 blob oid；
  读不了/超限的文件保留空 sha（内容未知），供 status/diff 跳过。

### 2.2 `status --porcelain`：XY 语义与兼容策略

**命令**：`code_cli.exe vcs status --porcelain`（仓库任意子目录执行，向上发现 `.code`）。

**逐行输出**（按 path 字典序，一次一行、一文件一行；**已跟踪且未变的路径不输出**）：

```text
vcs_status_line <XY> <path>
```

X、Y 两列**独立判定**（`status_porcelain`，[:2694](../../src/code/code_vcs.cpp)）；
空列统一用 **`_`**（两字符 XY，便于脚本正则）：

| 列 | 比较 | 取值 |
| --- | --- | --- |
| **X（staged）** | HEAD tree ↔ index | `A` 新增、`M` 修改、`D` 删除、`_`=一致 |
| **Y（unstaged）** | index ↔ worktree | `M` 修改、`D` 删除、`_`=一致或不在 index |
| untracked | HEAD/index 都不含 | `??`（单行两字符） |

六种常见基础码：

| XY | 含义 | 判定（相对上一提交 HEAD） |
| --- | --- | --- |
| `??` | untracked | 不在 index、也不在 HEAD tree，工作区存在 |
| `A_` | staged added | 在 index、不在 HEAD tree |
| `M_` | staged modified | 在 index、在 HEAD tree，index 的 blob oid 与 HEAD tree 不同 |
| `D_` | staged deleted | 在 HEAD tree、不在 index |
| `_M` | unstaged modified | 在 index，工作区内容哈希与 index 不同 |
| `_D` | unstaged deleted | 在 index，工作区文件不存在 |

两列独立判定，所以也会出现**组合码**：`MM`（暂存后又改）、`AM`（新增后又改）、
`MD`（暂存修改后又删）、`AD`（新增后又删）等。删除文件时另一列保持空列 `_`
（[code_vcs.cpp:2689-2693](../../src/code/code_vcs.cpp)）。

**输出顺序**：先打全部逐文件行，**最后一行**才是汇总（[:2745](../../src/code/code_vcs.cpp)）。

**汇总行**：

```text
vcs_status=ok staged=<S> unstaged=<U> untracked=<T>
```

- `S` = X 为 `A`/`M`/`D` 的行数；`U` = Y 为 `M`/`D` 的行数；`T` = `??` 行数；
- 全部干净时 `staged=0 unstaged=0 untracked=0`，exit 0；
- 非仓库 → `vcs_error: not a repository ...`、exit 1（沿用 P107 错误行）；
  index 读失败/tree 对象损坏 → `vcs_error: ...`、exit 1；
- **HEAD ref 指向非 commit 对象**（P106 smoke 手工写 ref 的场景）→ 按未出生分支处理，
  stderr 打 `vcs_warn: HEAD is not a commit, treated as unborn: <sha>`，不报错
  （[:2617-2621](../../src/code/code_vcs.cpp)）。

**兼容策略（硬约束）**：

1. **不带 `--porcelain` 时输出完全保持 P107**：
   `vcs_status=ok untracked=N modified=M` + `vcs_status_line ??|M <path>`；
   头文件注释承诺「Legacy status output ... stays byte-identical」
   （[code_vcs.h:37-38](../../src/code/code_vcs.h)）。
   旧断言 [smoke.ps1:1278](../../ai/code-package/validation/smoke.ps1)
   与 [:1304](../../ai/code-package/validation/smoke.ps1) 必须继续绿。
2. **旧行格式只能追加、不能改**（104 §5.1 第 4 条）：`untracked=`/`modified=` 行不动，
   新语义全部放进 `--porcelain` 分支；新增 smoke 断言只断言 `--porcelain` 行。
3. `--short`/`-s`（P107 的「只打印逐行」开关）保留；`--porcelain` 在选项解析后**优先**返回
   （[:2846](../../src/code/code_vcs.cpp)），两个一起给时按三区模式输出。
4. 动作表零变更：`vcs` 仍是 action `BIT20`，子命令走 `run()` 的 if/else 路由
   （[:965-1005](../../src/code/code_vcs.cpp)）。

**实现方式**：`status_porcelain` 一次取三张 map（`load_index`、`head_tree_files`、
`walk_worktree`），合并 path 集合排序去重后逐 path 判 X/Y，最后打汇总
（[:2694-2747](../../src/code/code_vcs.cpp)）。空仓库（未出生 HEAD）也能工作：
HEAD 侧为空，index 里的文件显示 `A_`、工作区新文件显示 `??`。

### 2.3 `diff [--cached]`：文件级差异与 200 行上限

**命令**：

- `code_cli.exe vcs diff`：**worktree vs index**（已暂存的文件，在工作区又改了/删了）；
- `code_cli.exe vcs diff --cached`：**index vs HEAD tree**（已暂存、等待提交的差异）。
- 只接受可选 `--cached`；其他参数 → `vcs_error: unknown option: <opt>`、exit 1。
- 只比较 index 里已跟踪的路径（默认）或 index∪HEAD 的路径（`--cached`）；
  **未跟踪文件不进 diff**（与 git 一致）。
- **未出生 HEAD**：默认 `diff` 直接报 `vcs_error: no commits yet`、exit 1
  （[:2894-2898](../../src/code/code_vcs.cpp)）；`--cached` 允许，HEAD 侧按空树处理
  （index 条目全部表现为新增）。

**逐文件输出**（简化 unified diff，`code_vcs_emit_diff`，
[:743-797](../../src/code/code_vcs.cpp)）：

```text
--- a/<path>
+++ b/<path>
@@ -<old_start>,<old_count> +<new_start>,<new_count> @@
-<旧侧变化行>
+<新侧变化行>
```

- 先裁掉两侧公共前后缀，只输出中间变化段：一个文件**一个 hunk**；
- 头两行**总是** `--- a/<path>` / `+++ b/<path>`（新增/删除文件不用 `/dev/null`，
  缺失侧按空内容参与比较）；
- `@@` 的 `old_count`/`new_count` 是**完整**变化行数（不受显示上限影响），
  `-` 行先打、`+` 行后打；
- **显示上限**：每侧最多 100 行（`CODE_VCS_DIFF_SIDE_LINES`），
  即单文件最多 **200 行**变化行（`CODE_VCS_DIFF_MAX_LINES`；
  [code_vcs.cpp:31-32](../../src/code/code_vcs.cpp)）。超限**静默截断**，不打印提示；
- `added`/`removed` 统计的是完整变化行数，不是截断后的打印行数。

**上限与跳过**（[:759-764](../../src/code/code_vcs.cpp)）：

| 项 | 规则 |
| --- | --- |
| 单侧大小 | 任一侧 > **16 MiB**（`CODE_VCS_DIFF_MAX`）→ 跳过 |
| 二进制 | 任一侧前 **8000** 字节（`CODE_VCS_BINARY_SCAN`）内出现 NUL → 跳过 |
| 内容未知 | 工作区文件哈希阶段已判超限/不可读（空 sha）→ 跳过 |
| 计数 | 跳过文件数记 `skipped=K`，不计入 `files=N`；工作区硬读失败则 `vcs_error` exit 1 |

**汇总行**（总是带 `skipped`，且总是最后一行，[:2966](../../src/code/code_vcs.cpp)）：

```text
vcs_diff=ok files=<N> added=<A> removed=<R> skipped=<K>
```

- `N` = 实际输出差异的文件数；`A`/`R` = 所有文件 `+`/`-` 行的总行数；
- 无任何差异：`vcs_diff=ok files=0 added=0 removed=0 skipped=0`，exit 0
  （空结果是成功，不是错误）；
- 非仓库/index 读失败/HEAD 解析失败 → `vcs_error: ...`、exit 1。

### 2.4 `rev-list [--max-count N]`：第一父遍历与条数截断

**命令**：`code_cli.exe vcs rev-list [--max-count N]`（`cmd_rev_list`，
[:2971-3055](../../src/code/code_vcs.cpp)）。

- **只从 HEAD 出发**：不接受修订参数（P108 无 `<rev>` 形参；
  非选项参数 → `vcs_error: usage: rev-list [--max-count N]`、exit 1）；
- 沿**第一父**链（`commit.parents[0]`，与 `cmd_log` 一致）逐条输出，**新→旧**：

```text
vcs_rev_list_line <oid>
```

- 汇总：`vcs_rev_list=ok commits=<N>`，N 为实际输出条数；
- `--max-count N` 与 `--max-count=N` 两种写法都接受；N 为**非负十进制**（[:350-366](../../src/code/code_vcs.cpp)）：
  - `--max-count 0` → 输出 0 条、`commits=0`、exit 0；
  - N 大于历史长度 → 输出全部，`commits` 为实际数；缺省不限；
  - 缺值/非法值（负数、字母、溢出）→ `vcs_error: usage: rev-list ...` 或
    `vcs_error: invalid --max-count: <v>`、exit 1；
- 空仓库（未出生 HEAD，无提交）→ `vcs_error: no commits yet`、exit 1；
- HEAD 指向非 commit / 对象损坏 / 父链成环 → `vcs_error: ...`、exit 1
  （沿用 `cmd_log` 的环检测）；
- 只输出 oid，不打印 tree/author/subject（需要详情用 `vcs log`）。

**与 `log` 的关系**：同一套第一父遍历，`log` 是详细版、`rev-list` 是 oid 列表版。
P107 的 `cmd_log` 保留原输出；P108 没有把遍历抽成独立 worker（引擎拆分留给 P109，§6）。

### 2.5 实现落点（P108 快照，行号以函数名为准）

| 改动 | 位置（P108 快照） | 说明 |
| --- | --- | --- |
| status 三区 | `status_porcelain`（[:2694](../../src/code/code_vcs.cpp)）、`cmd_status` `--porcelain` 分支（[:2820](../../src/code/code_vcs.cpp)） | 旧 `walk_status`/旧分支不动，保证 byte-identical |
| HEAD tree 解析 | `flatten_tree`（[:2538](../../src/code/code_vcs.cpp)）、`head_tree_files`（[:2603](../../src/code/code_vcs.cpp)） | commit → tree → 递归子树 → 扁平 `path→oid` |
| 工作区快照 | `walk_worktree`（[:2630](../../src/code/code_vcs.cpp)） | 相对路径 → blob oid；不可读内容留空 sha |
| diff | `cmd_diff`（[:2860](../../src/code/code_vcs.cpp)）、`code_vcs_emit_diff`（[:743](../../src/code/code_vcs.cpp)） | 两种基准 + 公共前后缀裁剪 + 单 hunk + 显示上限 |
| rev-list | `cmd_rev_list`（[:2971](../../src/code/code_vcs.cpp)）、`code_vcs_parse_count`（[:350](../../src/code/code_vcs.cpp)） | 第一父遍历 + `--max-count` |
| 路由/帮助 | `run()`（[:965-1005](../../src/code/code_vcs.cpp)）、`cmd_help()`（[:1007-1026](../../src/code/code_vcs.cpp)） | 增 `diff`/`rev-list` 分发与 usage 行（[:1017-1019](../../src/code/code_vcs.cpp)） |
| smoke | [smoke.ps1](../../ai/code-package/validation/smoke.ps1) 末尾 vcs 段 | 追加 6 条断言（§4.2） |
| capability | `capability.json`（`vcs-object-store`，[:244](../../ai/code-package/validation/capability.json)） | note 末尾追加 `; P108 status XY/diff/rev-list`，条目数不变 |

约束：只改上述源码/断言/note；不改动作表（20 行）、不改 64 个 `Ccode_<verb>` 壳、
不新增文件（引擎拆分推迟到 P109）；错误行统一 `vcs_error:`，退出码 0/1。

---

## 3. 使用示例

以下在临时目录执行；`code_cli.exe` 为 `ai/code-package/validation/code_cli.exe`，
oid 只写前 8 位示意，实际为 64 位小写 hex。

### 3.1 准备一个仓库（P107 命令）

```powershell
cd $env:TEMP\p108_demo
& code_cli.exe vcs init .
Set-Content a.txt "one"
New-Item -ItemType Directory sub | Out-Null
Set-Content sub\b.txt "bee"
& code_cli.exe vcs add a.txt sub
& code_cli.exe vcs commit -m "first"
# vcs_commit=ok sha=1a2b3c4d... tree=... parent=none
```

### 3.2 三区状态 `--porcelain`

```powershell
# 改工作区并暂存 a.txt；删 sub/b.txt 只删工作区（index 仍有）；新增 c.txt 不暂存
Set-Content a.txt "one more"
& code_cli.exe vcs add a.txt
Set-Content c.txt "new"
Remove-Item sub\b.txt
& code_cli.exe vcs status --porcelain
```

```text
vcs_status_line M_ a.txt
vcs_status_line _D sub/b.txt
vcs_status_line ?? c.txt
vcs_status=ok staged=1 unstaged=1 untracked=1
```

```powershell
# 暂存后又改：同一文件两列都有变化 → 组合码 MM
Set-Content a.txt "one more plus"
& code_cli.exe vcs status --porcelain
# vcs_status_line MM a.txt
```

```powershell
# 兼容：不带 --porcelain 时仍是 P107 两态输出（byte-identical）
& code_cli.exe vcs status
```

```text
vcs_status=ok untracked=1 modified=1
vcs_status_line M a.txt
vcs_status_line ?? c.txt
```

（旧行里的 `M` 不区分 staged/未暂存；需要三区请用 `--porcelain`。）

### 3.3 差异 `diff` 与 `diff --cached`

```powershell
& code_cli.exe vcs diff
# 工作区 vs index：只列「暂存后又改」的文件
```

```text
--- a/a.txt
+++ b/a.txt
@@ -1,1 +1,1 @@
-one more
+one more plus
vcs_diff=ok files=1 added=1 removed=1 skipped=0
```

```powershell
& code_cli.exe vcs diff --cached
# index vs HEAD：列已暂存、等待 commit 的差异
```

```text
--- a/a.txt
+++ b/a.txt
@@ -1,1 +1,1 @@
-one
+one more
vcs_diff=ok files=1 added=1 removed=1 skipped=0
```

```text
# 无差异时（已 commit、工作区干净）
vcs_diff=ok files=0 added=0 removed=0 skipped=0   # exit 0
```

### 3.4 历史列表 `rev-list`

```powershell
# 3.1 之后再 commit 一次，形成两个提交
& code_cli.exe vcs commit -a -m "second"
& code_cli.exe vcs rev-list
```

```text
vcs_rev_list_line 4d3c2b1a...
vcs_rev_list_line 1a2b3c4d...
vcs_rev_list=ok commits=2
```

```powershell
& code_cli.exe vcs rev-list --max-count 1
```

```text
vcs_rev_list_line 4d3c2b1a...
vcs_rev_list=ok commits=1
```

```powershell
# 空仓库（init 后未 commit）→ exit 1
& code_cli.exe vcs rev-list
# vcs_error: no commits yet
```

---

## 4. 验证

### 4.1 门禁表（Lead 集成实测回填）

| 门禁 | 期望 | 实测 |
| --- | --- | --- |
| `powershell -File ai\code-package\validation\build.ps1` | 0 error / 0 warning | `<!-- LEAD: build 0/0 -->` |
| `powershell -File ai\code-package\validation\build_gen.ps1` | 0 error / 0 warning | `<!-- LEAD: build_gen 0/0 -->` |
| `powershell -File ai\code-package\validation\smoke.ps1` | 511 + 6 = **517**，fail=0 | `<!-- LEAD: pass=517 fail=0 -->` |
| `python ai\code-package\tools\action_diff.py` | 20/20/20 不变（P108 不动动作表） | `<!-- LEAD: action_diff=ok actions=20 enum_bits=20 table_words=20 -->` |
| `powershell -File ai\code-package\validation\vcs_oracle.ps1` | `vcs_oracle=ok ...`（无 git 则 skipped，不算失败） | `<!-- LEAD: vcs_oracle=... -->` |
| `python ai\code-package\tools\capability_check.py` | `total=35 supported=35 partial=0 planned=0` | `capability=ok total=35 supported=35 partial=0 planned=0`（本文实测） |
| `python ai\code-package\tools\doc_links_check.py` | broken=0（本文加入后） | `doc_links=ok files=110 links=843`（本文实测，Lead 集成后再回填最终值） |
| `vcs status` 旧断言 | 1278/1304 两条不变 | `<!-- LEAD: vcs status untracked / vcs status clean 仍绿 -->` |
| `vcs status --porcelain` 手工冒烟 | 六种/组合码与汇总计数正确 | 实现轮独立 exe 实测 `A_`/`_M`/`M_`/`??` 与 `staged`/`unstaged` 计数正确（vcs3-worker） |
| `vcs diff` / `diff --cached` 手工冒烟 | 头/`@@`/`-+` 行、files 计数正确 | 实现轮独立 exe 实测 `hello→hello2` 用例：`files=1 added=1 removed=1 skipped=0`（vcs3-worker） |
| 实现轮独立编译 | 0 warning | MSVC 目标与 x86_64-linux-musl 分支均 0 warning（vcs3-worker） |

### 4.2 smoke 新增 6 条断言（Lead 写入 `smoke.ps1` vcs 段）

| # | 断言标签 | 断言内容（契约） |
| --- | --- | --- |
| 1 | `vcs status porcelain` | `--porcelain` 输出含 `vcs_status_line ?? <untracked>` 与 `vcs_status=ok staged=... unstaged=... untracked=...` |
| 2 | `vcs status staged` | `add` 后 `status --porcelain` 出现 `A_`/`M_`（staged 计数 > 0） |
| 3 | `vcs diff worktree` | 改工作区文件后 `diff` 输出 `--- a/`、`+++ b/`、`@@`、`-`/`+` 行，`vcs_diff=ok files=1` |
| 4 | `vcs diff cached` | `add` 后未 commit 时 `diff --cached` 有差异；干净工作区 `files=0` exit 0 |
| 5 | `vcs rev-list` | 提交数与实际一致（如 2 提交 → `commits=2`）、行数=提交数、HEAD 的 oid 在首行 |
| 6 | `vcs rev-list max-count` | `--max-count 1` → `commits=1` 且只 1 行 |

> 新断言只追加，不改旧断言；断言的精确正则/期望字符串以 `smoke.ps1` 实际写入为准，
> 上表是契约摘要。`<!-- LEAD: 回填 6 条实际断言文本/行号 -->`

### 4.3 实现轮证据与未实测项

**实现轮证据（vcs3-worker，独立 exe，2026-12-01 01:0x）**：

- `src/code/code_vcs.h/.cpp` 独立编译 **0 warning**（MSVC 目标 + x86_64-linux-musl 分支）；
- 既有 smoke **511/511 全绿**（独立 exe 跑通，无回归）；
- 手工冒烟（fresh repo）：add 后 `vcs_status_line A_ a.txt` +
  `vcs_status=ok staged=1 unstaged=0 untracked=0`；commit 后改内容未 add →
  `_M a.txt`、`staged=0 unstaged=1`；add 后 → `M_ a.txt`、`staged=1`；
- diff 冒烟：commit 后改 `hello→hello2` 未 add → hunk + `vcs_diff=ok files=1 added=1
  removed=1 skipped=0`；add 后默认 diff → `files=0`，`--cached` → 同一 hunk；
- rev-list 冒烟：2 提交 → 2 行 `vcs_rev_list_line` + `commits=2`；`--max-count 1` →
  1 行 + `commits=1`；空仓库 → `vcs_error: no commits yet` exit 1。

**仍需 Lead/后续实测确认**：

- 6 条新 smoke 断言的精确正则与落点（`<!-- LEAD: 回填 -->`）；
- `diff` 截断（>100 行/侧）与 `skipped=K` 的大文件/二进制用例：实现层覆盖，
  smoke 未构造大数据样本；
- `status --porcelain` 与 `git status --porcelain` 的集合对比（103 §9.5.1 的 oracle）
  未做；当前 oracle 只对拍对象 payload/oid；
- Windows CRLF 对大文件 diff 行数的影响、Linux 分支未回归；
- 共享 `code_cli.exe` 需 Lead 重编译后 smoke 才能看到 517。

---

## 5. 限制（如实）

1. **文本 diff 是简化实现**：先裁公共前后缀、整文件一个 hunk、无上下文行、
   无最小编辑脚本（非 Myers/patience），`@@` 计数语义与 git 的 hunk 头不保证逐字节一致；
   输出适合人读与行数断言，**不保证**与 `git diff` 一致。
2. **显示上限 200 行/文件**：每侧 100 行、静默截断；`@@` 与 `added`/`removed`
   仍是完整计数，截断部分只能看汇总数字。
3. **无 rename/copy 检测**：文件改名表现为「旧路径删除 + 新路径新增」；无相似度评分。
4. **无二进制 diff**：只按「前 8000 字节含 NUL」判二进制并计 `skipped`，不输出内容；
   含 NUL 较晚的「伪文本」会被当文本处理（可能输出乱码行），反之 8000 字节后含 NUL
   的文本也可能被误跳。
5. **只走第一父遍历**：`log`/`rev-list` 遇到 merge 提交只走 `parents[0]`，
   另一侧历史不可见；`rev-list` 没有 `<rev>` 参数（只能 HEAD）、
   无 `--all`/`--topo-order`/`--reverse`/`--objects`/`--count`。
6. **status 无 ignore/目录聚合/冲突态**：`.code` 自身跳过，但没有 `.codeignore`；
   untracked 按文件逐条列出（不聚合目录）；无未合并/冲突状态；
   XY 两列独立判定会产生 `MM`/`AM` 等组合码（不是 bug，但不是 git 的完整状态机）。
7. **默认 `diff` 也要求已有提交**：未出生 HEAD 时 `vcs diff` 报 `no commits yet`
   （即使比较的是 worktree 与 index）；`--cached` 才允许空 HEAD。
8. **性能**：status/diff 每次对工作区文件全量哈希（无 index stat cache），大仓慢；
   工作区遍历沿用 P107 的深度 128、路径 4096、单文件 64 MiB 上限；
   diff 的单侧 16 MiB 上限小于对象上限。
9. **路径/平台**：窄字符 API、长路径（>260）与 CRLF 换行会影响哈希与 diff 行数；
   与 P106/P107 相同的 Windows 约束，Linux 未回归。
10. **`.code` 与 `.git` 不互通**：raw 对象存储、SHA-256（非 git 默认 SHA-1）、无 packfile，
    不能用 `git` 直接打开 `.code`；oracle 只做对象 payload/oid 对拍。
11. **没有 SQL/数据库落盘**：P108 不新增 `code_v3_vcs.sql` 表；diff/status/rev-list 结果不落库，
    也不做 `tree`/`opt` 联动（属于 P109+ 的可选方向）。
12. **capability 只改 note**：本轮不拆 `vcs-diff`/`vcs-status-three-state` 独立条目
    （104 §8.6 曾建议拆，Lead 决定保持 35 条，P109 再评估）。

---

## 6. P109 建议

1. **引擎拆分（104 §5.2 的 10 worker 落地）**：`code_vcs.cpp` 已 **3,070 行**、超过 800 行阈值，
   P108 又加 diff/rev-list。P109 优先把状态/遍历/差异抽成
   `CcodeVcsStatus`/`CcodeVcsWalk`/`CcodeVcsDiff`（单类单文件、`: public Object`、
   不实现 `deal_cmd`、不打印 CLI 行），`build.ps1`/`build_gen.ps1` 源列表同步；
   拆分只挪内部结构，`vcs_*` 输出/退出码冻结不变。
2. **分支与标签**：`branch`（列/建/删）、轻量 `tag`、`switch`/`checkout`（HEAD 符号引用切换）、
   `update-ref`/`symbolic-ref`/`for-each-ref`——refs 读写与原子写 P107 已有基础；
   同时把 status/diff/rev-list 的 HEAD 解析扩到任意分支。
3. **diff 增强**：`--stat`/`--name-only`、上下文行数与多 hunk、rename 检测、
   二进制摘要；复刻 `Cfile::different` 做统一 diff 算法；
   `--staged` 别名（git 用户习惯）可考虑。
4. **rev-list 增强**：`--count`、`--all`、`--topo-order`/`--reverse`、任意 `<rev>`/短前缀、
   merge 双父遍历；与 `log --format` 共享遍历内核。
5. **oracle 扩展**（103 §9.5.1）：`git status --porcelain` 集合对比（无 ignore/rename/冲突用例）、
   `git diff` 行数、`git log --format=%H` 顺序；无 git 时 skipped。
6. **状态性能**：index v2 stat cache、ignore 规则、目录级聚合；大文件流式哈希。
7. **归档同步（Lead 写域）**：README/DEVELOPER-GUIDE/39 归档/104 §7 的 smoke 511→517、
   capability note、文档索引 01–105 等数字在 P109 集成时统一回填；
   `vcs help` 已增 diff/rev-list 用法行（[:1017-1019](../../src/code/code_vcs.cpp)）。

---

## 7. 版本

| 项 | 值 |
| --- | --- |
| 轮次 | **P108**（R3：status 三态 + diff + rev-list） |
| 新增 | `doc/code-database/105-p108-status-diff-revlist.md`（本文，doc-worker32，task-100） |
| 修改 | `ai/code-package/validation/capability.json`：`vcs-object-store` note 追加 `; P108 status XY/diff/rev-list`（条目 35 不变，35/0/0；`capability_check=ok`） |
| 实现（写域外） | `src/code/code_vcs.h`（P108 快照 162 行）、`src/code/code_vcs.cpp`（P108 快照 3,070 行）：新增 `status_porcelain`/`head_tree_files`/`flatten_tree`/`walk_worktree`/`cmd_diff`/`cmd_rev_list` 及 diff/遍历 helper；`smoke.ps1` +6 断言（Lead）；最终行数 `<!-- LEAD: 回填 -->` |
| 实现轮自证 | 独立编译 0 warning（MSVC + x86_64-linux-musl）；独立 exe 跑既有 smoke 511/511 全绿；status/diff/rev-list 手工冒烟见 §4.3（vcs3-worker） |
| smoke | 511 → **517**（`<!-- LEAD: pass=517 fail=0 -->`） |
| build | `<!-- LEAD: build/build_gen 0 error 0 warning -->` |
| oracle | `<!-- LEAD: vcs_oracle.ps1 结果 -->` |
| commit | `<!-- LEAD: 一行英文 ≤72 字符 -->` |
| tag | `code-package-p108`（Lead 决定是否推送） |
| 实测时间/环境 | 2026-12-01（Asia/Shanghai），Windows + Python 3.12；capability_check 与 doc_links_check 由 doc-worker32 实测 |
