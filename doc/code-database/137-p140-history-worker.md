# 137 — P140：Ccode_vcs_history worker 拆分

> **轮次**：P140（goal 第 35 轮）｜**写域**：本文、capability note、README 索引｜**状态**：**严格零漂移结构拆分**——把 `reflog [show] [--limit N]` 与 `reset [--soft|--mixed|--hard] [<rev>]` 两条历史状态命令体（含 reflog 合并去重 helper）从命令层收进 `Ccode_vcs_history`（第 17 个 vcs worker），输出/退出码/help/`.code` 字节全部冻结，**不新增任何解析或命令能力**。
> **依据**：P139 的下一轮建议 [136 §7 #2](136-p139-branch-worker.md)（把 `reflog`（约 139 行）与 `reset`（约 93 行）迁入历史状态 worker，P139 后命令层 **765** 行，再迁这两块可到约 540–560 行）、P137 的 worker 目标 [134 §7 #6](134-p137-rev-worker.md)（`Ccode_vcs_reflog`/历史状态命令收口）、P120 的 worker 拆分先例 [117](117-p120-status-diff-workers.md)、P119 的历史命令实现与行为契约 [116](116-p119-reflog-reset-gc.md)。
> **口径**：§1 的「P139 末现状」是 **2026-12-01 16:22 P139 最终代码**的只读实测；§2/§3.3 的 P140 快照是 **history-worker 落盘后最终代码**的只读核对（`code_vcs.cpp` **765 → 536** / `code_vcs.h` **426 → 439** / `code_vcs_history.h` **58** / `code_vcs_history.cpp` **291**；`vcs help` 仍 **81** 行）；§4 示例是 P139 共享 `code_cli.exe` 的行为契约，P140 拆分后必须逐字节一致；官方门禁数字由 Lead 回填（`<!-- LEAD: ... -->`）。

## 0. 结论摘要

1. **P140 = 把「历史状态的两条命令体」从命令层收进独立 worker**：新增 `Ccode_vcs_history`（[code_vcs_history.h](../../src/code/code_vcs_history.h) / [code_vcs_history.cpp](../../src/code/code_vcs_history.cpp)），命令对象保留 **2 条一行式薄委托**（`cmd_reflog`/`cmd_reset`），`run()` 分派、help、输出、退出码、`.code` 字节全部不变。
2. **迁出量是「整段搬移 + helper 随迁」**：`cmd_reflog` **131 行**、`cmd_reset` **90 行**、reflog 行去重 `static code_vcs_reflog_entry_key` **4 行** = **225 行实体**（另有 **14 行** P119 说明注释、4 处块间空行）；两段命令体与 helper 原样迁入 history worker。
3. **调用链（最终代码）**：`Ccode_vcs::cmd_reflog → history.cmd_reflog`、`cmd_reset → history.cmd_reset`；worker 以 `Ccode_vcs &vcs` 取 `vcs.refs`/`vcs.commit`/`vcs.tree`/`vcs.odb` 与 `vcs.find_repo()`/`vcs.cwd`，**不复制**任何 refs/commit/tree/odb 实现。
4. **零行为漂移**：`vcs_reflog_line=`/`vcs_reflog=`/`vcs_reset=` 行、`vcs_error:` 文本、退出码全部冻结；`vcs help` **81 行**不变；smoke **617 条断言**不变（本轮 0 条新断言）。
5. **规模**：`code_vcs.cpp` **765 → 536**（−229）；`code_vcs.h` **426 → 439**（+13）；新增 [code_vcs_history.h](../../src/code/code_vcs_history.h) **58 行** + [code_vcs_history.cpp](../../src/code/code_vcs_history.cpp) **291 行** = **349 行**；36 个 vcs 文件 **21,172 → 21,305 行**（+133）；worker **16 → 17**；build/build_gen 源列表 **43 → 44**。
6. **行数目标 <550 达成**：实测 **536**（余量 **14**）。精确账：`765 − 243（实体 225 + 说明注释 14 + 块间空行 4） + 14（2 条委托 8 行 + 3 行 P140 注释 + 3 行分隔空行） = 536`；命令层自 P139 的 **765** 行再降 **229** 行，是 P120 以来命令层最低点。
7. **依赖方向不变**：history worker **无状态**——不持 `cwd/repo_root/repo_dir` 字段、不持 sibling 指针，因此 [code_vcs.cpp:5-39](../../src/code/code_vcs.cpp) 的 `my_init` 接线清单与 [:53-56](../../src/code/code_vcs.cpp) 的 `sync_repo` 发布清单都**不需要改**（与 P137 rev、P138 object、P139 branch 同风格）。
8. **历史读/写归属不变**：reflog 行格式/解析/追加/去重键来源仍只有 `Ccode_vcs_refs` 一处实现（`read_reflog`/`append_reflog`/`update_ref_atomic`，P119）；reset 的 ref 移动仍走 `update_ref_atomic`，写序「先 index/工作区、最后 ref」不变；history worker 不新增第二份 reflog 或 ref 存储实现。
9. **限制（先写）**：help 未迁；`add`/`commit`/`checkout` 等命令体与 P115/P117 的 merge 守卫仍在命令层；reflog 无 expire/`@{n}`；reset 无 `--merge`/`--keep`/pathspec/`ORIG_HEAD`；worker 不自包含；build 源列表双份维护；差分/单测未固化。
10. **P141 建议**：index stat 回写（DIRC v2 写侧/refresh）、`add`/`checkout` 命令体继续收口、submodule/gitlink、SHA-1 全链路；工程化补差分固化与 worker 单测。

## 1. 背景

### 1.1 P139 之后的规模（只读基线）

| 面 | P139 末现状 | 证据 |
| --- | --- | --- |
| 文件/行数 | `src/code` 下 **34 个** vcs 文件 **21,172 行**；`code_vcs.cpp` **765**、`code_vcs.h` **426** | 本文实测（2026-12-01 16:22 最终代码，`.h/.cpp` 逐文件行计数求和） |
| worker | **16 个值成员**：`repo`/`odb`/`refs`/`index`/`tree`/`commit`/`rev`/`object`/`branch`/`merge`/`remote`/`gc`/`status`/`diff`/`pack`/`gitpack` | [code_vcs.h:356-371](../../src/code/code_vcs.h) |
| 分派 | `run()` **33 条业务子命令 + help 别名**（`help`/`-h`/`--help`/`/?`） | [code_vcs.cpp:80-113](../../src/code/code_vcs.cpp) |
| help | `vcs help` **81 行**（reflog 1 + reset 2 = 3 行属本轮命令组） | [code_vcs.cpp:124-225](../../src/code/code_vcs.cpp)（组行 `:188-190`） |
| 门禁 | build 43 源 **0 error / 0 warning**、smoke **617/617** | [136](136-p139-branch-worker.md) §5 |

> P140 落盘后：**36 个** vcs 文件 / **21,305 行**、**17 个** worker（`history` 在 `377`）、`code_vcs.cpp` **536** / `code_vcs.h` **439**（§3.3）。

### 1.2 混编现状：历史状态命令组仍在命令层

P119 起 reflog 的**读写内核**已归 `Ccode_vcs_refs`（`read_reflog`/`append_reflog`/`update_ref_atomic`）、目标解析归 `Ccode_vcs_refs::resolve_commit`、commit 解析/身份归 `Ccode_vcs_commit`、tree 展开/index/工作区归 `Ccode_vcs_odb`/`Ccode_vcs_tree`；但两条历史状态**命令体**（参数解析 + 仓库守卫 + 输出）一直留在 `Ccode_vcs`。本轮要收口的就是这三段命令层入口：

| # | 职责 | P139 位置 | 行数 | 现状 |
| --- | --- | --- | --- | --- |
| 1 | `reflog [show] [--limit N]` 参数解析、仓库守卫、HEAD + 当前分支 reflog 合并去重、`--limit` 截断、`vcs_reflog_line=`/`vcs_reflog=` 输出 | `Ccode_vcs::cmd_reflog` [code_vcs.cpp:469-599](../../src/code/code_vcs.cpp) | 131 | 命令层实体（本轮迁入） |
| 2 | reflog 行去重 key（HEAD 与分支 reflog 同一条只打印一次） | `static code_vcs_reflog_entry_key` [code_vcs.cpp:459-462](../../src/code/code_vcs.cpp) | 4 | 命令层 static（本轮随迁，保持 `static`） |
| 3 | `reset [--soft|--mixed|--hard] [<rev>]` 参数解析、merge 守卫、目标解析/展开、按模式写 index/工作树、ref 原子移动、`vcs_reset=` 输出 | `Ccode_vcs::cmd_reset` [code_vcs.cpp:608-697](../../src/code/code_vcs.cpp) | 90 | 命令层实体（本轮迁入） |
| 4 | reflog 读写内核：`read_reflog`/`append_reflog`/`update_ref_atomic`（行格式、去重语义、原子写） | `Ccode_vcs_refs` [code_vcs_refs.cpp](../../src/code/code_vcs_refs.cpp) | — | 保持 refs worker（不迁） |
| 5 | 目标 revision 解析：`resolve_commit` | `Ccode_vcs_refs::resolve_commit` | — | 保持 refs worker（不迁） |
| 6 | commit payload 解析/身份：`parse_commit`/`read_ident` | `Ccode_vcs_commit` | — | 保持 commit worker（不迁） |
| 7 | 目标 tree 展开 + index/工作区写入：`read_object_any`/`flatten_tree`/`save_index`/`materialize_files` | `Ccode_vcs_odb`/`Ccode_vcs_tree` | — | 保持 odb/tree worker（不迁） |

**结论**：`Ccode_vcs_history` 能独立拥有的是 #1–#3（两条命令体 + 只服务 reflog 去重的 `static` helper），#4–#7 继续由 refs/commit/odb/tree 实现。这是「历史状态命令入口层 worker」，不是「reflog 存储或 ref 原子写 worker」。

### 1.3 为什么现在做

1. **上一轮的下一轮建议**：P139 §7 #2 把 `reflog`（约 139 行）/`reset`（约 93 行）点名为命令层下降的下一块，并给出「765 行再迁这两块可到约 540–560 行」的预算；P107 的 worker 目标里历史状态命令收口本来就是规划项。
2. **边界天然稳定**：两条命令在命令层各只有 1 个 `run()` 调用点 + 1 个仅 reflog 使用的 `static` helper，把函数体搬走 + 命令层留同名一行委托，**全部调用点零改动**，这是差分能做到 0 差异的结构前提（与 P135/P137/P138/P139 相同）。
3. **降幅足够跨过 <550 门槛**：P139 后命令层 **765** 行，<550 目标需要迁 **≥216 行**；本组 **225 行实体 + 14 行注释**是命令层剩余最大的成组可迁块，一次达成并为 P141 的 `add`/`checkout` 收口留空间；reflog expire/`@{n}`、reset `--merge`/`--keep`/pathspec 等增量能力也都需要独立入口。

### 1.4 本轮范围与非目标

| 做（P140，契约） | 不做（P141+，见 §6/§7） |
| --- | --- |
| 新增 `Ccode_vcs_history`（第 17 个 worker）与 `code_vcs_history.{h,cpp}` | 新 reflog/reset 能力：expire、`@{n}`、`--merge`/`--keep`/pathspec、`ORIG_HEAD` |
| 迁入 2 条命令 + 1 个 static helper；命令层 2 条一行式薄委托 | 迁 `help`/`add`/`commit`/`checkout`（仍在命令层） |
| build/build_gen 源列表 43 → 44 | 把 refs 的 reflog 读写/atomic 更新或 tree/odb 的实现搬进 history worker（会形成双份实现） |
| 输出/退出码/help/`.code` 字节全部冻结；旧/新差分 ≥120 步 0 差异 | smoke 新增断言（拆分轮 0 条，沿用 617） |
| 本文 + capability note（条目 35 不变）+ README 索引 01–137 | README 其它计数/DEVELOPER-GUIDE/AGENTS §5/104/131 等写域外文档（Lead 集成回填） |

## 2. 设计

### 2.1 文件布局与类图（P140 落盘后）

```text
src/code/
  code_vcs.h/.cpp          命令层（439 / 536 行）：run/help + 剩余命令体 + 2 条历史命令薄委托
  code_vcs_history.h/.cpp  新增（build 第 44 源，branch 与 code_vcs 之间）：Ccode_vcs_history（58/291 行）
                           = reflog/reset 实体 + reflog 去重 static helper；**无状态**
  code_vcs_branch.h/.cpp   P139（不变：branch/tag/pack-refs）
  code_vcs_refs.h/.cpp     refs/HEAD/reflog 读写 + resolve_rev（reflog 行格式/原子更新归它，不变）
  code_vcs_commit.h/.cpp   identity/payload/父链 + merge 进行中守卫（不变）
  code_vcs_tree.h/.cpp     tree 对象/index/工作区（不变）
  code_vcs_odb.h/.cpp      对象字节/oid/loose + pack 回退（不变）
  repo/index/rev/object/merge/remote/gc/status/diff/pack/gitpack   P111–P139，本轮不动
```

```text
Object（src/object/object.h，唯一根）
 ├─ Ccode_vcs                      命令层（run() 分派 + help + 剩余命令体 + 2 条历史命令薄委托）
 │    ├─ 值成员 repo/odb/refs/index/tree/commit/rev/object/branch/merge/remote/gc/status/diff/pack/gitpack（P111–P139）
 │    └─ 值成员 Ccode_vcs_history   history;   ★ P140 新增（第 17 个，无状态）
 └─ Ccode_vcs_history              历史状态命令入口 worker（不实现 deal_cmd、不进动作表）
```

- **组合而非继承**：`Ccode_vcs_history` 直接派生 `Object`；命令对象值成员持有，沿用 P111–P139 接线。
- **无状态**：history worker 没有 `cwd/repo_root/repo_dir` 字段，也没有 sibling 指针；`my_init` 只设 `name="Ccode_vcs_history"`/`alias="code_vcs_history"`（[history.cpp:26-32](../../src/code/code_vcs_history.cpp)），因此命令层 `my_init` 接线与 `sync_repo` 发布清单**都未改**。
- **worker 里仍有 `printf`**：冻结输出行在 history worker 内打印（整段命令体搬移），与 P115–P139 的「整段搬移、输出逐字节冻结」取舍一致。

### 2.2 Ccode_vcs_history 方法清单（2 条业务方法 + 4 条生命周期方法）

[code_vcs_history.h](../../src/code/code_vcs_history.h) 只 **forward declare `class Ccode_vcs;`**，public 面按落盘顺序如下：

| # | 成员（签名） | 类型 | 来源/职责 |
| --- | --- | --- | --- |
| 1 | ctor/dtor + `int my_init(void *p = nullptr);` / `size_t my_size() { return sizeof(Ccode_vcs_history); }` | 生命周期 | ctor 调 `my_init()`，dtor 空实现；name/alias 赋值；`my_size` 内联 |
| 2 | `int cmd_reflog(std::vector<std::string> &args, Ccode_vcs &vcs);` | 命令体 | reflog 列表/`--limit`；P139 `code_vcs.cpp:469-599` 的 131 行实体整体迁入（[history.cpp:46-176](../../src/code/code_vcs_history.cpp)） |
| 3 | `int cmd_reset(std::vector<std::string> &args, Ccode_vcs &vcs);` | 命令体 | reset 三模式；P139 `:608-697` 的 90 行实体整体迁入（[history.cpp:185-274](../../src/code/code_vcs_history.cpp)） |

> **落盘锚点**：`code_vcs_history.h` class 在 `:43`，ctor/dtor/my_init/my_size 在 `:46-49`，2 条命令在 `:51-52`；`code_vcs_history.cpp` 文件头契约 `:6-13`，`static` 去重 helper 在 `:36-39`（保持 `static`，仅本 TU 可见）；guarded main `CODE_VCS_HISTORY_TEST` 在 `:278-291`（沿用包内 `//#define ... 0//1` 约定）；计数口径：**2 条业务方法 + 4 条生命周期方法 = 6 条 public 成员**；头文件无私有方法、无字段。

### 2.3 命令层薄委托（2 条）与 helper 迁出

```cpp
//code_vcs.cpp —— P140 后（落盘原文；P140 说明注释与函数间空行此处省略）
int Ccode_vcs::cmd_reflog(std::vector<std::string> &args)
{
	return this->history.cmd_reflog(args, *this);
}
int Ccode_vcs::cmd_reset(std::vector<std::string> &args)
{
	return this->history.cmd_reset(args, *this);
}
```

**落盘锚点**：`cmd_reflog` [code_vcs.cpp:460-463](../../src/code/code_vcs.cpp)、`cmd_reset` [code_vcs.cpp:465-468](../../src/code/code_vcs.cpp)；成员 `Ccode_vcs_history history;` 在 [code_vcs.h:377](../../src/code/code_vcs.h)（branch 之后、merge 之前）；[code_vcs.h:14](../../src/code/code_vcs.h) 新增 include，[code_vcs.h:337-347](../../src/code/code_vcs.h) 新增 P140 契约段，[:416-417](../../src/code/code_vcs.h) 的声明带 `(thin: Ccode_vcs_history)` 注释。

**helper 迁出**：`code_vcs_reflog_entry_key` 在 P139 是 `code_vcs.cpp:459-462` 的 `static std::string`，只被 `cmd_reflog` 的 HEAD/分支 reflog 合并段使用（§1.2 #2）；本轮整体搬到 history worker 并保持 `static`，命令层不再有 reflog 去重逻辑。

**为什么不删命令层入口**：`run()` 对两条命令的分派（[code_vcs.cpp:103](../../src/code/code_vcs.cpp)/[:104](../../src/code/code_vcs.cpp)）零改动；`Ccode_vcs` 的 public 声明是插件/外部调用面，保留入口才能做到「调用点零改动、差分 0 差异」（与 P135/P137/P138/P139 同一理由）。

### 2.4 与 refs/commit/tree/odb/repo 的职责边界

| 能力 | `Ccode_vcs_history`（P140 新增） | refs/commit/tree/odb/repo（不变） | 说明 |
| --- | --- | --- | --- |
| reflog 参数解析、HEAD/分支 reflog 合并、`--limit` 截断、输出 | ✅ 实体 | — | 原样搬移，错误文本不变；去重 key 是 history 内 `static` |
| reflog 行读取/解析 | ✅ 只调用 | ✅ `refs.read_head`/`refs.read_reflog` | reflog 行格式只有 refs 一处实现 |
| reset 参数/模式解析、merge 守卫、目标展开、输出 | ✅ 实体 | — | 原样搬移 |
| reset 目标 revision → commit oid | ✅ 调 `vcs.refs.resolve_commit` | ✅ `resolve_rev` 语法 + 提交校验 | 名称解析只有 refs 一处实现 |
| reset 目标 commit/tree 展开 | ✅ 调 `vcs.odb.read_object_any`/`flatten_tree` | ✅ odb 对象读 + tree 展开 | 对象/树格式只有 odb/tree 一处实现 |
| reset `--mixed`/`--hard` index/工作区写 | ✅ 调 `vcs.tree.save_index`/`materialize_files`；`--hard` 旧树用 `vcs.refs.head_tree_files` | ✅ tree 的 index L1 写/物化；refs 的 HEAD tree 文件集 | 工作区语义只有 tree 一处实现 |
| reset ref/HEAD 原子移动 + reflog 行 | ✅ 调 `vcs.refs.update_ref_atomic` | ✅ 锁+rename + `append_reflog` | 写序（先 index/工作区、最后 ref）不变 |
| reset 身份读取 | ✅ 调 `vcs.commit.read_ident` + `code_vcs_ident_text` | ✅ commit 身份解析；odb 文本格式化 | 身份优先级不变 |
| 仓库发现/路径 | ✅ 调 `vcs.find_repo()`/`vcs.cwd`/`repo_dir` | ✅ `Ccode_vcs_repo::find_repo` | 仓库发现唯一实现 |

**调用链（最终代码）**：

```text
Ccode_vcs::cmd_reflog → history.cmd_reflog → vcs.refs.read_head/read_reflog；vcs.cwd/repo_dir；static key 去重
Ccode_vcs::cmd_reset  → history.cmd_reset  → vcs.refs.read_head/resolve_commit/head_tree_files/update_ref_atomic
                                            + vcs.odb.read_object_any/flatten_tree + vcs.commit.parse_commit/read_ident
                                            + vcs.tree.save_index/materialize_files + 守卫探测（MERGE/CHERRY_PICK/REBASE）
```

**为什么不把 refs/commit/tree/odb 搬进 history worker**：① 这些实现被 `commit`/`log`/`rev-list`/`merge`/`cherry-pick`/`rebase`/`gc`/`import-git` 等十余条命令复用；② reflog 行格式与 ref 锁+原子重命名是 `.code` 的对外数据契约，只能有一个真源；③ 本轮是零漂移拆分，算法层移动只会增加风险、对行数无净收益。因此取舍是「入口归 history、存储算法留 refs/commit/tree/odb」。

### 2.5 build 源列表 43 → 44

| 脚本 | P139 | P140 | 改动 |
| --- | --- | --- | --- |
| [build.ps1](../../ai/code-package/validation/build.ps1) | 43 源 | **44 源** | `$sources` 增加 `src\code\code_vcs_history.cpp`，位于 branch 与 `code_vcs.cpp` 之间（[:61](../../ai/code-package/validation/build.ps1)） |
| [build_gen.ps1](../../ai/code-package/validation/build_gen.ps1) | 43 源 | **44 源** | 同一位置 +1（[:61](../../ai/code-package/validation/build_gen.ps1)） |

- 编译参数不变：`-std=c++11 -O1 -g0 -Wall -Wextra -Wno-unused-parameter`，`-DWINDOWS_OS=1 -DLINUX_OS=0`；验收仍是 **0 error / 0 warning**。
- `code_vcs_history.cpp` 只 include `code_vcs_history.h` 与 `code_vcs.h`，不引入新的传递依赖；`code_vcs_history.h` 只 include `object/object.h` + `<string>`/`<vector>`（沿用 P138/P139 worker 风格）。

### 2.6 不变式（冻结面）

| 编号 | 不变式 | 违反后果 |
| --- | --- | --- |
| **I1** | reflog/reset 的 stdout 行、stderr 错误文本、退出码逐字节不变 | smoke 中 4 条直接断言 + 大量夹具断言失败 |
| **I2** | `.code/logs/HEAD` 与 `.code/logs/refs/heads/*` reflog 字节、reset 后 `.code/index` 与工作区字节不变（本轮不碰 refs/tree 实现） | 数据格式/工作区漂移 |
| **I3** | `vcs help` **81 行**逐字节不变（reflog/reset 组 3 行仍在命令层） | help 冻结契约漂移 |
| **I4** | `run()` 分派、动作表、`vcs`=`BIT20`、`CODE_ACTION_COUNT` 零改动 | 冻结面漂移 |
| **I5** | refs 的 reflog 读写/原子更新、commit 解析、odb 对象读、tree index/物化各只有一处；history worker 只调用；static helper 保持 `static` 不导出新符号 | 两个真源/行为分叉/调用面漂移 |
| **I6** | history worker 无状态：不新增字段/不新增 `sync_repo` 发布/不改 `my_init` 接线 | 仓库路径双真源 |

## 3. 行数预算

### 3.1 基线（P139 末实测）

- `src/code/code_vcs.cpp` **765 行**；`code_vcs.h` **426 行**；**34 个** vcs 文件 **21,172 行**；**16 个** worker；`run()` 33 条业务分派 + help。
- `vcs help` **81 行**（P139 快照中 reflog/reset 组 3 行在 `code_vcs.cpp:188-190`）。

### 3.2 迁出量测算（P139 行号）

| 函数/代码块 | P139 行号 | 行数 | 迁入 |
| --- | --- | --- | --- |
| `code_vcs_reflog_entry_key`（static 实体） | `code_vcs.cpp:459-462` | 4 | history worker（保持 `static`） |
| `cmd_reflog`（实体） | `:469-599` | 131 | history worker，替换为 4 行委托 |
| `cmd_reset`（实体） | `:608-697` | 90 | history worker，替换为 4 行委托 |
| 说明注释（P119，随体迁走） | `:457-458`/`:464-468`/`:601-607` | 14 | history worker |
| 块间空行（整段删除后归并） | `:456`/`:463`/`:600`/`:698` | 4 | — |
| **命令层净变化** | — | **225 实体 + 14 注释 + 4 空行 → 8 行委托 + 3 行 P140 注释 + 3 行分隔空行** | −243 + 14 = **−229** |

> **不在迁出量内**：refs 的 `read_reflog`/`append_reflog`/`update_ref_atomic`（约 300+ 行相关实现）、refs 的 `resolve_commit`、commit 的 `parse_commit`/`read_ident`、odb 的 `read_object_any`/`flatten_tree`、tree 的 `save_index`/`materialize_files` 全部保持原位；命令层其余大命令体（P140 落盘实测：`add` 52、`commit` 17、`checkout` 20）不在本轮写域。

### 3.3 落盘结果（最终代码实测，2026-12-01）

| 项 | P139 | P140 落盘 | 变化 |
| --- | --- | --- | --- |
| `code_vcs.cpp` | 765 | **536** | −229 |
| `code_vcs.h` | 426 | **439** | +13 |
| `code_vcs_history.h` | — | **58** | 新增 |
| `code_vcs_history.cpp` | — | **291** | 新增 |
| 新增合计 | — | **349** | 58 + 291 |
| vcs 文件数 / 总行数 | 34 / 21,172 | **36 / 21,305** | +2 文件 / +133 |
| worker 数 | 16 | **17** | +1 |
| build / build_gen 源 | 43 | **44** | +1 |
| `vcs help` 行数 | 81 | **81** | 0 |
| smoke 断言 | 617 | **617**（目标不变） | 0 |

> **行数预算结论**：`<550` 目标**达成**，实测 **536 行**（余量 14）。精确账：`765 − 243（实体 225 + 注释 14 + 空行 4） + 14（2 条委托 8 行 + 3 行 P140 注释 + 3 行分隔空行） = 536`；若不留 P140 注释，理论下限约 **533 行**。继续下探应迁 `add`/`checkout`/`commit`（§7 #2），但需先固化差分脚本。

## 4. 使用示例（行为不变）

> **口径**：§4 是两条命令的输出契约（字段/错误文本与 P119 实测行为一致，oid 为夹具值）；P140 拆分后必须逐字节一致——§5.2 的差分即为证据。

### 4.1 `reflog`：列表 / `--limit` / 错误面

```text
> code_cli.exe vcs reflog
vcs_reflog_line <old> <new> iwant <iwant@localhost> 1700000000 +0800 c1
vcs_reflog_line <new> <new2> iwant <iwant@localhost> 1700000010 +0800 reset: moving to HEAD~1
vcs_reflog=ok entries=2                    ← HEAD reflog 为主，缺失/为空时用当前分支 reflog；只补 HEAD 没有的行
> code_cli.exe vcs reflog show --limit 1
vcs_reflog_line <new> <new2> iwant <iwant@localhost> 1700000010 +0800 reset: moving to HEAD~1
vcs_reflog=ok entries=1                    ← 只取最近 N 条，仍按旧→新顺序打印
> code_cli.exe vcs reflog --limit=1        ← --limit N 与 --limit=N 两种写法等价
vcs_reflog=ok entries=1
# 错误面
> vcs reflog --limit abc                   → vcs_error: invalid --limit: abc                 exit=1
> vcs reflog --bad                         → vcs_error: unknown option: --bad
                                             vcs_error: usage: reflog [show] [--limit N]     exit=1
> vcs reflog show show                     → vcs_error: usage: reflog [show] [--limit N]     exit=1
> （空仓库）vcs reflog                     → vcs_error: no reflog entries                   exit=1
> （非仓库）vcs reflog                     → vcs_error: not a repository (no .code directory from <cwd>) exit=1
```

### 4.2 `reset`：三模式

```text
> code_cli.exe vcs reset --soft <rev>
vcs_reset=ok mode=soft target=<64hex> from=<64hex>     ← 只移动当前 ref/HEAD（reflog: reset: moving to <rev>）
> code_cli.exe vcs reset <rev>                          ← 默认 --mixed
vcs_reset=ok mode=mixed target=<64hex> from=<64hex>    ← 再按目标 tree 重写 .code/index（L1 文本、stage 0）
> code_cli.exe vcs reset --hard <rev>
vcs_reset=ok mode=hard target=<64hex> from=<64hex>     ← 再物化工作区：覆盖未提交修改、删除目标 tree 中不存在的 tracked 文件，
                                                        untracked 文件保留（与 git reset --hard 一致）
> code_cli.exe vcs reset                                ← rev 默认 HEAD，等价于 no-op mixed
vcs_reset=ok mode=mixed target=<64hex> from=<64hex>
```

### 4.3 `reset`：守卫与错误面（行为不变）

```text
# MERGE_HEAD / CHERRY_PICK_HEAD / REBASE_HEAD 任一存在
> vcs reset --hard <rev>                   → vcs_error: merge state in progress            exit=1（不写 ref/index/工作区）
# 参数面
> vcs reset --bad                         → vcs_error: unknown option: --bad
                                             vcs_error: usage: reset [--soft|--mixed|--hard] [<rev>] exit=1
> vcs reset --soft --hard                 → vcs_error: usage: reset [--soft|--mixed|--hard] [<rev>] exit=1
> vcs reset a b                           → vcs_error: usage: reset [--soft|--mixed|--hard] [<rev>] exit=1
> vcs reset nosuchrev                     → vcs_error: unknown revision: nosuchrev         exit=1
> （非仓库）vcs reset                     → vcs_error: not a repository (no .code directory from <cwd>) exit=1
```

### 4.4 `help`（81 行不变，本组 3 行）

```text
  reflog [show] [--limit N]  print reflog lines vcs_reflog_line <old> <new> <ident> <msg>
  reset [--soft|--mixed|--hard] [<rev>]  move the current ref to <rev> (default --mixed HEAD)
                          --soft: ref only; --mixed: ref+index; --hard: ref+index+work tree (overwrites local changes)
```

## 5. 验证

### 5.1 官方门禁（Lead 回填）

| 门禁 | P139 冻结值 | P140 目标 | 实测 |
| --- | --- | --- | --- |
| [build.ps1](../../ai/code-package/validation/build.ps1) / [build_gen.ps1](../../ai/code-package/validation/build_gen.ps1) | 43 源 0 error / 0 warning | **44 源 0 error / 0 warning** | 实现轮 `build.ps1 -Out code_cli_p140.exe` → **`[build] ok` 0 error / 0 warning**；`build_gen.ps1` → **`[build_gen] ok` 0 error / 0 warning**（隔离 exe，未覆盖共享 `code_cli.exe`；证据 `E:\github\iwant_tmp\p140\p140_evidence.txt`）；`<!-- LEAD: 共享位置复跑 -->` |
| [smoke.ps1](../../ai/code-package/validation/smoke.ps1) | **617/617** | **617/617 不变**（0 条新断言） | 实现轮 **`code-cli: pass=617 fail=0`**（CWD=仓库根，临时副本 `p140\smoke_p140.ps1` 指向 P140 exe、TEMP 改 E:；`E:\github\iwant_tmp\p140\smoke_p140_2.log`）；`<!-- LEAD: 共享位置复跑 -->` |
| 旧/新差分 | — | **≥120 命令步 0 差异** | 实现轮 **`command steps=203 / state checks=19 / checks passed=222 / failed=0` PASS**（`E:\github\iwant_tmp\p140\diff\p140_diff_report.txt`，连续两次全绿）；`<!-- LEAD: 共享位置复跑 -->` |
| [roundtrip.ps1](../../ai/code-package/validation/roundtrip.ps1) / [vcs_oracle.ps1](../../ai/code-package/validation/vcs_oracle.ps1) / `action_diff.py` | `steps=7` / ok / 20/20/20 | 不变（拆分不碰 reflog 字节、动作表零改动） | `<!-- LEAD: 回填 -->` |
| capability | 35/35/0/0 | **35/35/0/0**（note 追加，条目数不变） | 本文 §5.4 实测 |
| Linux 分支 | 0 error / 0 warning | 改动 TU 编译 0 warning | 实现轮 **`code_vcs.cpp` / `code_vcs_history.cpp` 均 `exit 0` / 0 warning**（`x86_64-linux-musl`，`E:\github\iwant_tmp\p140\out\linux\*.o`）；`<!-- LEAD: 官方复跑 -->` |

### 5.2 旧/新差分：≥120 命令步 0 差异（要求）

**方法**（沿用 P120/P135/P137/P138/P139 的强冻结口径）：

1. 保留 P139 构建的 `code_cli.exe` 为旧 exe（隔离副本，不覆盖共享 `code_cli.exe`）；用 P140 源构建新 exe（`code_cli_p140.exe`），在 `E:\github\iwant_tmp\p140`（C: 盘紧张，不用 `%TEMP%`）建两套**固定绝对路径**夹具，快照-恢复后跑同一命令序列（**≥120 步**）；
2. 每步收集 stdout、stderr、退出码（比较前把世界路径归一化），判据为 **stdout/stderr 原始字节 SHA-256 + 长度 + 退出码全等**（differences=0）；另做 **19 个整仓状态校验**（相对路径 + 每文件 sha256），旧/新 exe 各跑一遍（快照恢复保证起点相同）；
3. 序列必须覆盖两条改动命令：`reflog`（列表/`show`/HEAD+branch dedupe/branch-only 补足/无 subject/CRLF/坏行跳过警告/HEAD 日志缺失或为空回退/无日志/detached/`--limit` 0/1/2/3/4/`=1`/`=0`/两次/缺值/abc/-1/u64max/溢出/空）、`reset`（默认 mixed/`--soft`/`--mixed`/`--hard` × c1/c2/轻量 tag/annotated tag 拒绝/tree oid 拒绝/非法 rev/未知全名/detached/unborn/两模式用法错/跨 commit reset 后 log+status+porcelain+rev-list/MERGE_HEAD·CHERRY_PICK_HEAD·REBASE_HEAD 三守卫拒绝且状态不变），另加 `init`/`add`/`commit`/`branch`/`checkout`/`rev-parse`/`hash-object`/`gc` 等夹具生成步与历史后续观察步（help 按契约排除，另行逐字节核对）。

**实现轮实测**：**`command steps=203 / state checks=19 / checks passed=222 / failed=0` PASS**（`E:\github\iwant_tmp\p140\diff\p140_diff_report.txt`，连续两次全绿；旧/新 exe 各跑一遍，快照-恢复后逐字节比对；脚本 `p140_diff.ps1` 在 `E:\github\iwant_tmp\p140\diff`）；交付 exe `code_cli_p140.exe` sha256=`920E54AD3CAA21E72F697F06365713DAAAFC21E3F10864109101F9B34F2A12D1`。覆盖边界：命令序列级 + 整仓状态级，不含并发/崩溃窗口/Linux 运行。

### 5.3 既有 smoke 断言（与本轮直接相关的冻结面）

| `Check` 标签 | 行号 | 断言要点 |
| --- | --- | --- |
| `vcs reflog entries` | [smoke.ps1:1589](../../ai/code-package/validation/smoke.ps1) | `exit 0` + `vcs_reflog=ok entries=2` |
| `vcs reset soft` | [:1591](../../ai/code-package/validation/smoke.ps1) | `vcs_reset=ok mode=soft target=` |
| `vcs reset mixed` | [:1593](../../ai/code-package/validation/smoke.ps1) | `vcs_reset=ok mode=mixed target=` |
| `vcs reset hard` | [:1595](../../ai/code-package/validation/smoke.ps1) | `vcs_reset=ok mode=hard target=` + `b.txt` 存在（工作区被物化） |

- 本轮**不新增** `Check`（拆分轮不加断言，理由同 P120/P135/P137/P138/P139：输出逐字节冻结，旧断言本身即证据）。

### 5.4 文档轮实测（2026-12-01）

- **最终代码只读核对（落盘后）**：[code_vcs_history.h](../../src/code/code_vcs_history.h) **58 行** / [code_vcs_history.cpp](../../src/code/code_vcs_history.cpp) **291 行**；`code_vcs.cpp` **765 → 536**、`code_vcs.h` **426 → 439**；36 个 vcs 文件 **21,305 行**；2 条薄委托锚点见 §2.3；`Ccode_vcs_history history;` 位于 [code_vcs.h:377](../../src/code/code_vcs.h)；build/build_gen 各 **44 源**；`vcs help` **81 行**；smoke 文件 **617 条 Check**。
- **capability.json**：`vcs-object-store` 的 `note` 末尾追加 `; P140 history worker`，条目 **35 不变**；`python -c "import json; json.load(...)"` 通过；`python ai\code-package\tools\capability_check.py` → **`capability=ok total=35 supported=35 partial=0 planned=0`**（§5.4 实测）。
- **README**：索引新增 `137` 行、文档计数 `01`–`136` → `01`–`137`（[README.md:2](../../doc/code-database/README.md)、[:104](../../doc/code-database/README.md)）。
- **doc_links**：**`doc_links=ok files=142 links=3446`**（本文写出后实测，无 broken；Lead 集成后复跑）。
- **实现轮证据**：`E:\github\iwant_tmp\p140\p140_evidence.txt`（文件/行数/接线行号/编译/差分/smoke/交付 exe sha256 汇总）。
- **未做**：未改任何 `src/`（只读核对）、未覆盖共享 `code_cli.exe`、未执行 git。

### 5.5 待 Lead 回填清单

1. 共享位置官方 `build.ps1` / `build_gen.ps1` 复跑（**44 源 0 error / 0 warning**）；
2. 共享位置官方 `smoke.ps1` 复跑（**pass=617 fail=0**，本轮 0 条新断言）；
3. 旧/新差分复跑（判据不变：≥120 步 0 差异）；
4. `roundtrip.ps1`（`steps=7`）、`vcs_oracle.ps1`、`action_diff`（20/20/20）、`doc_links_check.py` 与 capability 集成后复查；README/DEVELOPER-GUIDE/AGENTS §5/104/131 的下一轮建议统一回填；commit 信息（一行英文 ≤72 字符）与 tag（`code-package-p140`）由 Lead/用户决定。

## 6. 限制（如实，按最终代码核对）

1. **零漂移，无新 reflog/reset 能力**：reflog 无 expire/`--date`/`@{n}`/格式化、不写 reflog；reset 无 `--merge`/`--keep`/pathspec/`ORIG_HEAD`、无 `--quiet`；全部与 P119 一致，P140 未改。
2. **help/add/commit/checkout 仍在命令层**：`cmd_help` 81 行 `printf` 未迁（reflog/reset 组 3 行不动）；`add`（52 行）、`commit`（17 行）、`checkout`（20 行）命令体仍是命令层实体，`cmd_status`/`cmd_diff` 等也仍有命令层包装——这是 §7 与 P141 的目标。
3. **reflog 读写归属 refs**：history worker 只解析参数、调用 `refs.read_head`/`refs.read_reflog` 并在本 TU 内做 HEAD/分支合并去重；`.code/logs/**` 的行格式、解析容错、追加与原子更新全在 `Ccode_vcs_refs`，worker 不感知 reflog 字节细节，也无法单独优化它。
4. **reset 写序/崩溃窗口沿 P119**：先校验目标并展开 tree → 按模式写 index/工作区 → 最后 `update_ref_atomic` 移动 ref；崩溃窗口内 index/工作区可能已是目标而 ref 仍旧值（与 git reset 同型），但不会出现 ref 指向缺失对象。reset 的 index 仍是 L1 文本（非 byte-identical 到 git），失败路径不回滚已写的 index/工作区。
5. **守卫仍在 P115/P117 的 worker helper**：reset 的「merge/cherry-pick/rebase 进行中拒绝」调用 `code_vcs_merge_in_progress`/`code_vcs_cherry_pick_in_progress`/`code_vcs_rebase_in_progress`，守卫实现不在 history worker；`commit`/`checkout` 的同类守卫也仍在命令层。
6. **history worker 无状态但依赖命令对象**：不持字段/指针，方法以 `Ccode_vcs &vcs` 取上下文，因此**不自包含、不能独立库化**；`my_init`/`sync_repo` 未新增发布点（后续若需要缓存，必须重新设计发布）。
7. **build 源列表仍双份维护，差分/单测未固化**：`build.ps1`/`build_gen.ps1` 各自 44 源，`sources.ps1` 仍未落地；≥120 步差分仍靠实现轮/Lead 自建夹具，未固化为 `vcs_split_diff.ps1`；`CODE_VCS_HISTORY_TEST` guarded main 只有 `WHERE_I` 占位，无 worker 级单测。
8. **平台/并发边界与 doc 同步范围**：Windows 实测、Linux 只编译；长路径/UNC/非 ACP 字符限制沿 AGENTS §8；差分覆盖命令序列级，不覆盖并发、崩溃窗口、Linux 运行；本文只改 README 索引/计数、capability note 与本文，DEVELOPER-GUIDE/AGENTS §5/104 §7/136 §7 由 Lead 集成回填。

## 7. P141 建议

1. **git index stat 回写（最高价值/连续性）**：P135–P140 连续多轮列出。当前 `.code/index` 是文本 L1，`add` 每次重扫工作区，`status` 无 stat cache；下一步做 DIRC v2 写侧 + stat cache（mtime/size/ino）+ `add` 增量刷新 + `status` 走缓存，直接降低大仓库 `add/status/commit` 的 O(工作区) 扫描。落点建议：`Ccode_vcs_index` 扩写侧（新增 `save_index_v2`/`refresh`），或按 P120 §4 再拆 index 写 worker。
2. **add/checkout 命令体收口（命令层继续下降）**：P140 后命令层 **536** 行，再迁 `add`（52 行，含 repo 路径守卫与 stage 写入）与 `checkout`（20 行，含工作区物化）可到约 **478** 行（536 − 72 + 约 14 行委托/注释）；`commit`（17 行）可并入同一 worker 或单独 worker。这几个命令都依赖 P115/P117 守卫，迁移时守卫调用面必须保持不变。
3. **submodule/gitlink 起步**：index 160000 模式 + 嵌套 `.code`/`.git` 发现（扩展 P135 的 `find_index_repo`）；P134 矩阵列为 P2。P135 已把仓库发现收口进 repo worker，边际成本最低的下一块。
4. **SHA-1 全链路**：当前对象库固定 SHA-256（[code_vcs_pack.h](../../src/code/code_vcs_pack.h) 注释明示与 git 差异），互操作靠 `import-git`/`export-git` 翻译；建议评估 `--object-format=sha1` 仓库的原生读写（loose/pack 双格式）或至少 sha1 原生仓库的 clone/fetch/push 方案，避免每次互操作全量翻译。
5. **历史命令行为增量轮（可选）**：reflog expire/`--date=relative`/`@{n}` 解析、reset `--merge`/`--keep`/pathspec/`ORIG_HEAD`、reflog 行 subject 规范化；**必须新 smoke 断言 + 差分口径更新**，不能再按「零漂移」处理；届时 history worker 才真正拥有历史命令语义。
6. **工程化 + 遗留（可选）**：抽 `sources.ps1` 消除双份源列表；把旧/新差分固化为 `vcs_split_diff.ps1`（旧 exe 缺失时 skipped）并纳入 `tools_check`；给 history worker 加 `CODE_VCS_HISTORY_TEST` 单测；help 文本数据化（81 行迁移并保持逐字节一致）。

## 8. 版本

| 项 | 值 |
| --- | --- |
| 轮次 | **P140**（`Ccode_vcs_history` worker 拆分：reflog/reset 实体迁入 + reflog 去重 static helper 随迁；命令层 2 条一行薄委托；输出/help/退出码/`.code` 字节全冻结；build 43→44；`code_vcs.cpp` 765→**536**，目标 <550 达成） |
| 实现提交 | `<!-- LEAD: 回填 commit（一行英文 ≤72 字符；实现轮未提交） -->` |
| tag | `<!-- LEAD: code-package-p140（是否推送由 Lead/用户决定） -->` |
| 修改（实现，写域外） | 新增 [code_vcs_history.h](../../src/code/code_vcs_history.h) **58 行** / [code_vcs_history.cpp](../../src/code/code_vcs_history.cpp) **291 行**（349 行）；[code_vcs.cpp](../../src/code/code_vcs.cpp) **765 → 536**；[code_vcs.h](../../src/code/code_vcs.h) **426 → 439**；[build.ps1](../../ai/code-package/validation/build.ps1)/[build_gen.ps1](../../ai/code-package/validation/build_gen.ps1)（43→44 源）；36 个 vcs 文件 21,172 → **21,305** 行 |
| 实现轮验证 | 旧/新差分 **`command steps=203 / state checks=19 / checks passed=222 / failed=0` PASS**（`p140_diff_report.txt`，两次全绿）；build/build_gen **`[build] ok` / `[build_gen] ok` 0 error / 0 warning**；smoke **`pass=617 fail=0`**（`smoke_p140_2.log`）；Linux 两个改动 TU **exit 0 / 0 warning**；证据汇总 `E:\github\iwant_tmp\p140\p140_evidence.txt` |
| 修改（本文写域） | [capability.json](../../ai/code-package/validation/capability.json)：`vcs-object-store` note 追加 `; P140 history worker`（条目 **35 不变**）；[README.md](../../doc/code-database/README.md)：索引加本文、计数 01–137；新增本文 `doc/code-database/137-p140-history-worker.md` |
| capability_check | **`capability=ok total=35 supported=35 partial=0 planned=0`**（本文档轮实测，2026-12-01） |
| build / build_gen | 实现轮 **`[build] ok` / `[build_gen] ok`（44 源 0 error / 0 warning，隔离 exe `code_cli_p140.exe`/`code_cli_gen.exe`，共享 `code_cli.exe` 未覆盖）**；`<!-- LEAD: 共享位置复跑 -->` |
| smoke | 实现轮 **`pass=617 fail=0`**（CWD=仓库根，临时副本指向 P140 exe；`E:\github\iwant_tmp\p140\smoke_p140_2.log`）；`<!-- LEAD: 共享位置复跑 -->` |
| 旧/新差分 | 实现轮 **203 命令步 + 19 状态检查（222/222 通过）0 差异**（`p140_diff_report.txt`）；`<!-- LEAD: 共享位置复跑 -->` |
| roundtrip / oracle / action_diff | `<!-- LEAD: 回填 -->` |
| Linux 分支 / 平台 | 实现轮 **`code_vcs.cpp` / `code_vcs_history.cpp` 均 exit 0 / 0 warning**（`out\linux\*.o`）；`<!-- LEAD: 官方复跑 -->`；Windows 实测、C++11、Zig clang 构建（AGENTS §5） |

## 附录 A：P140 契约速查

| 面 | 契约 |
| --- | --- |
| 新类 | `Ccode_vcs_history`（派生 `Object`，**无状态**；不实现 `deal_cmd`、不进动作表） |
| 新文件 | [src/code/code_vcs_history.h](../../src/code/code_vcs_history.h)（**58 行**）+ [code_vcs_history.cpp](../../src/code/code_vcs_history.cpp)（**291 行**）= 349 行；build 第 44 个源，位于 branch 与 `code_vcs.cpp` 之间 |
| 迁入实体 | `cmd_reflog`（P139 `code_vcs.cpp:469-599`，131 行）、`code_vcs_reflog_entry_key`（`:459-462`，4 行）、`cmd_reset`（`:608-697`，90 行）= **225 行** + 14 行说明注释；helper 保持 `static` |
| 命令层 | 2 条一行式薄委托（[code_vcs.cpp:460-463](../../src/code/code_vcs.cpp)/[:465-468](../../src/code/code_vcs.cpp)）；`run()`/help/`my_init`/`sync_repo` 零改动 |
| 输出 | 零新增/零改动（`vcs_reflog_line=`/`vcs_reflog=`/`vcs_reset=`/`vcs_error:`）；`vcs help` **81 行** |
| 文件格式/动作 | `.code/logs/**` reflog 字节、reset 后 index/工作区全部冻结（本轮不碰 refs/tree/odb 实现）；`vcs`=`BIT20`，动作表/`CODE_ACTION_COUNT`/`deal_cmd` 零改动 |
| 构建 | build/build_gen 各 43 → 44 源；验收 0 error / 0 warning |
| 回归 | smoke **617/617 不变**；旧/新差分 **≥120 步 0 差异**（实现轮与 Lead 复跑） |
| 规模 | `code_vcs.cpp` 765→**536**；`code_vcs.h` 426→**439**；36 vcs 文件 **21,305** 行；worker 17；目标 <550 达成 |
| capability | 条目 35 不变；`vcs-object-store` note 追加 `; P140 history worker` |

## 附录 B：迁移对照（P139 行号 → P140 归属）

| P139 位置（`code_vcs.cpp`） | P140 归属（落盘锚点） | 命令层保留（落盘锚点） |
| --- | --- | --- |
| `code_vcs_reflog_entry_key` `static` `:459-462`（4 行） | `Ccode_vcs_history` 同名 `static` helper（[code_vcs_history.cpp:36-39](../../src/code/code_vcs_history.cpp)） | 删除（`static`，仅 worker 内可见） |
| `cmd_reflog` 实体 `:469-599`（131 行） | `Ccode_vcs_history::cmd_reflog`（[code_vcs_history.cpp:46-176](../../src/code/code_vcs_history.cpp)） | 4 行委托 [code_vcs.cpp:460-463](../../src/code/code_vcs.cpp)（说明注释 :457-459） |
| `cmd_reset` 实体 `:608-697`（90 行） | `Ccode_vcs_history::cmd_reset`（[code_vcs_history.cpp:185-274](../../src/code/code_vcs_history.cpp)） | 4 行委托 [code_vcs.cpp:465-468](../../src/code/code_vcs.cpp) |
| `run()` 分派 `:103`/`:104`；`cmd_help` 组 `:188-190`；`my_init` `:5-39`、`sync_repo` `:53-56` | 命令层不动（`vcs help` 81 行冻结；history worker 无状态，无发布点） | 是 |
| `refs.read_head/read_reflog/resolve_commit/head_tree_files/update_ref_atomic`、`commit.parse_commit/read_ident`、`odb.read_object_any/flatten_tree`、`tree.save_index/materialize_files` | 不动（history worker 只调用） | — |
