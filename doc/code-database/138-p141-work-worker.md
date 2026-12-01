# 138 — P141：Ccode_vcs_work worker 拆分

> **轮次**：P141（goal 第 36 轮）｜**写域**：本文、capability note、README 索引｜**状态**：**严格零漂移结构拆分**——把 `add <path>...` 命令体与 `commit`/`checkout` 命令层包装（含 P117 cherry-pick/rebase 停止守卫）从命令层收进 `Ccode_vcs_work`（第 18 个 vcs worker），输出/退出码/help/`.code` 字节全部冻结，**不新增任何解析或命令能力**。
> **依据**：P140 的下一轮建议 [137 §7 #2](137-p140-history-worker.md)（把 `add`（52 行，含 repo 路径守卫与 stage 写入）与 `checkout`（20 行）迁入 worker，`commit`（17 行）可并入；P140 后命令层 **536** 行）、P120 的 worker 拆分先例 [117](117-p120-status-diff-workers.md)、P115/P117 的守卫与命令体实现 [112](112-p115-tree-commit-split.md)/[114](114-p117-cherry-pick-rebase.md)。
> **口径**：§1 的「P140 末现状」是 **2026-12-01 17:07 P140 最终代码**的只读实测（`code_vcs.cpp` **536** / `code_vcs.h` **439** / 36 个 vcs 文件 **21,305** 行）；§2/§3.3 的 P141 快照是 **work-worker 落盘后最终代码**的只读核对（`code_vcs.cpp` **536 → 449** / `code_vcs.h` **439 → 450** / `code_vcs_work.h` **53** / `code_vcs_work.cpp` **154**；`vcs help` 仍 **81** 行）；§4 示例是 P140 共享 `code_cli.exe` 的行为契约，P141 拆分后必须逐字节一致；官方门禁数字由 Lead 回填（`<!-- LEAD: ... -->`）。

## 0. 结论摘要

1. **P141 = 把「工作区命令入口层」从命令层收进独立 worker**：新增 `Ccode_vcs_work`（[code_vcs_work.h](../../src/code/code_vcs_work.h) / [code_vcs_work.cpp](../../src/code/code_vcs_work.cpp)），命令对象保留 **3 条一行式薄委托**（`cmd_add`/`cmd_commit`/`cmd_checkout`），`run()` 分派、help、输出、退出码、`.code` 字节全部不变。
2. **迁出量是「整段搬移 + 守卫随迁 + 一个委托删除」**：`cmd_add` **52 行**、`cmd_commit` **17 行**、`cmd_checkout` **17 行** = **86 行命令体**；连同 P135 `add_path` 命令层委托（4 行 + 2 行注释，work worker 改为直接调用 `Ccode_vcs_repo::add_path`）与 P140 说明注释 7 行，共 **99 行（含注释）**离开命令层，另有 3 行块间空行归并。
3. **调用链（最终代码）**：`Ccode_vcs::cmd_add → work.cmd_add`、`cmd_commit → work.cmd_commit`、`cmd_checkout → work.cmd_checkout`；worker 以 `Ccode_vcs &vcs` 取 `vcs.repo`/`vcs.tree`/`vcs.commit`/`vcs.status`、`vcs.find_repo()`/`vcs.cwd`/`vcs.repo_dir` **与两个 merge 停止守卫 helper**，不复制任何仓库/工作区/提交实现。
4. **零行为漂移**：`vcs_add_line=`/`vcs_add=ok`/`vcs_commit=ok`/`vcs_checkout=ok` 行、`vcs_error:` 文本（含 cherry-pick/rebase 停止守卫）、退出码全部冻结；`vcs help` **81 行**不变；smoke **617 条断言**不变（本轮 0 条新断言）。
5. **规模**：`code_vcs.cpp` **536 → 449**（−87）；`code_vcs.h` **439 → 450**（+11）；新增 [code_vcs_work.h](../../src/code/code_vcs_work.h) **53 行** + [code_vcs_work.cpp](../../src/code/code_vcs_work.cpp) **154 行** = **207 行**；38 个 vcs 文件 **21,305 → 21,436 行**（+131）；worker **17 → 18**；build/build_gen 源列表 **44 → 45**。
6. **行数目标 <450 达成**：实测 **449**（余量 **1**）。精确账：`536 − 99（86 行命令体 + add_path 委托 6 + 说明注释 7） − 3（块间空行归并） + 15（1 行 P141 注释 + 3 条委托 12 行 + 2 行分隔空行） = 449`；这是 P120 以来命令层最低点。
7. **依赖方向不变**：work worker **无状态**——不持 `cwd/repo_root/repo_dir` 字段、不持 sibling 指针，因此 [code_vcs.cpp:5-39](../../src/code/code_vcs.cpp) 的 `my_init` 接线清单与 [:53-56](../../src/code/code_vcs.cpp) 的 `sync_repo` 发布清单都**不需要改**（与 P137 rev、P138 object、P139 branch、P140 history 同风格）。
8. **命令归属不变**：`add` 的仓库路径守卫/递归 staging 仍只有 `Ccode_vcs_repo::add_path` + `Ccode_vcs_tree` 一处实现，冲突态 stage 重写仍只有 `Ccode_vcs_status::save_add_index` 一处实现；`commit` 主体与 `MERGE_HEAD` 守卫仍在 `Ccode_vcs_commit`，`checkout` 物化与脏工作区/`MERGE_HEAD` 守卫仍在 `Ccode_vcs_tree`；work worker 不新增第二份实现。
9. **限制（先写）**：help 未迁；`run()` 分派仍在命令层；`commit`/`checkout` 的 `MERGE_HEAD` 守卫与全部算法仍在 P115 worker；`add` 无 `-A`/`-u`/pathspec；worker 不自包含；build 源列表双份维护；差分/单测未固化。
10. **P142 建议**：git index stat 回写（DIRC v2 写侧 + stat cache）、help 文本数据驱动（81 行 → `help_text.kdb`）、submodule/gitlink、SHA-1 全链路，另加工程化（`sources.ps1`、差分固化、worker 单测）。

## 1. 背景

### 1.1 P140 之后的规模（只读基线）

| 面 | P140 末现状 | 证据 |
| --- | --- | --- |
| 文件/行数 | `src/code` 下 **36 个** vcs 文件 **21,305 行**；`code_vcs.cpp` **536**、`code_vcs.h` **439** | 本文实测（2026-12-01 17:07 最终代码，`.h/.cpp` 逐文件行计数求和） |
| worker | **17 个值成员**：`repo`/`odb`/`refs`/`index`/`tree`/`commit`/`rev`/`object`/`branch`/`history`/`merge`/`remote`/`gc`/`status`/`diff`/`pack`/`gitpack` | [code_vcs.h:368-384](../../src/code/code_vcs.h)（P140 版本行号） |
| 分派 | `run()` **33 条业务子命令 + help 别名**（`help`/`-h`/`--help`/`/?`） | [code_vcs.cpp:80-113](../../src/code/code_vcs.cpp)（P140 版本） |
| help | `vcs help` **81 行**（`printf` 81 条；add/commit/checkout 组共 7 行属本轮命令组） | [code_vcs.cpp:124-208](../../src/code/code_vcs.cpp)（P141 版本行号未变） |
| 门禁 | build 44 源 **0 error / 0 warning**、smoke **617/617** | [137](137-p140-history-worker.md) §5 |

> P141 落盘后：**38 个** vcs 文件 / **21,436 行**、**18 个** worker（`work` 在 [code_vcs.h:390](../../src/code/code_vcs.h)）、`code_vcs.cpp` **449** / `code_vcs.h` **450**（§3.3）。

### 1.2 混编现状：add 与 commit/checkout 包装仍在命令层

`add` 的仓库路径守卫已归 `Ccode_vcs_repo`（P135 `add_path`）、staging 归 `Ccode_vcs_tree`、冲突 stage 重写归 `Ccode_vcs_status`（P114 `save_add_index`）、`commit` 主体归 `Ccode_vcs_commit`（P115）、`checkout` 物化归 `Ccode_vcs_tree`（P115）；但 **add 命令体**与 **commit/checkout 的命令层包装（P117 停止守卫）**一直留在 `Ccode_vcs`。本轮要收口的就是这三段命令层入口：

| # | 职责 | P140 位置 | 行数 | 现状 |
| --- | --- | --- | --- | --- |
| 1 | `add <path>...` 参数计数/路径存在性守卫、逐参数 staging、index 加载/冲突 stage 写回、`vcs_add_line=`/`vcs_add=ok` 输出 | `Ccode_vcs::cmd_add` [code_vcs.cpp:258-309](../../src/code/code_vcs.cpp) | 52 | 命令层实体（本轮迁入） |
| 2 | `commit -m <msg> [-a]` 的 P117 停止守卫 + 一行转发（`Ccode_vcs_commit::cmd_commit`） | `Ccode_vcs::cmd_commit` [:351-367](../../src/code/code_vcs.cpp) | 17 | 命令层包装（本轮迁入） |
| 3 | `checkout <branch|commit>` 的 P117 停止守卫 + 一行转发（`Ccode_vcs_tree::cmd_checkout`） | `Ccode_vcs::cmd_checkout` [:381-397](../../src/code/code_vcs.cpp) | 17 | 命令层包装（本轮迁入） |
| 4 | `add` 命令层 `add_path` 薄委托（只有 cmd_add 调用） | `Ccode_vcs::add_path` [:253-256](../../src/code/code_vcs.cpp) | 4 | 命令层委托（本轮删除，work 直接调 `vcs.repo.add_path`） |
| 5 | `commit` 主体（`-m/-a/--author/--date` 解析、`-a` 重扫工作区、tree/commit/ref 写、`MERGE_HEAD` 守卫） | `Ccode_vcs_commit::cmd_commit` [code_vcs_commit.cpp:213-342](../../src/code/code_vcs_commit.cpp) | — | 保持 commit worker（不迁） |
| 6 | `checkout` 物化（脏工作区拒绝、`MERGE_HEAD` 守卫、tree/index/工作区/HEAD 写） | `Ccode_vcs_tree::cmd_checkout` [code_vcs_tree.cpp:672-730](../../src/code/code_vcs_tree.cpp) | — | 保持 tree worker（不迁） |
| 7 | 仓库路径守卫 + 递归 staging | `Ccode_vcs_repo::add_path`/`Ccode_vcs_tree::walk_add`/`add_file` | — | 保持 repo/tree worker（不迁） |
| 8 | P117 停止标志读取 | `code_vcs_cherry_pick_in_progress`/`code_vcs_rebase_in_progress`（[code_vcs_merge.h:65-66](../../src/code/code_vcs_merge.h)） | — | 保持 merge worker 的自由函数（不迁） |

**结论**：`Ccode_vcs_work` 能独立拥有的是 #1–#3（add 命令体 + commit/checkout 的命令层守卫包装），并顺带删除 #4（只有 add 使用的命令层委托）；#5–#8 继续由 commit/tree/repo/merge worker 实现。这是「工作区命令入口层 worker」，不是「staging/提交/切换算法 worker」。

### 1.3 为什么现在做

1. **上一轮的下一轮建议**：P140 §7 #2 把 `add`（52 行）与 `checkout`（20 行）点名为命令层下降的下一块，并给出「可到约 478 行」的预算；`commit`（17 行）本来就只是一层守卫包装，可并入同一 worker。
2. **边界天然稳定**：三段代码在命令层各只有 1 个 `run()` 调用点，add 命令体只依赖 4 个 worker 的既有 public 方法，commit/checkout 包装只是「守卫 + 一行转发」；把函数体搬走 + 命令层留同名一行委托，**全部调用点零改动**，这是差分能做到 0 差异的结构前提（与 P135/P137/P138/P139/P140 相同）。
3. **把命令层压到 <450**：P140 后命令层 **536** 行，<450 目标需要迁 **≥86 行**；本组 **99 行（86 行命令体 + 13 行注释/委托）** 是命令层剩余最大的成组可迁块，一次达成，并为 P142 的 help 数据化/增量命令留空间。

### 1.4 本轮范围与非目标

| 做（P141，契约） | 不做（P142+，见 §6/§7） |
| --- | --- |
| 新增 `Ccode_vcs_work`（第 18 个 worker）与 `code_vcs_work.{h,cpp}` | 新 add/commit/checkout 能力：`-A`/`-u`/`--dry-run`、pathspec、`--ours/--theirs`、`rm` |
| 迁入 add 命令体 + commit/checkout 的 P117 停止守卫；命令层 3 条一行式薄委托 | 迁 `help`/`run()` 分派（仍在命令层） |
| 删除只服务 add 的 `Ccode_vcs::add_path` 委托（work 直接调 `vcs.repo.add_path`） | 把 commit/tree/status/repo 的算法搬进 work worker（会形成双份实现） |
| build/build_gen 源列表 44 → 45 | smoke 新增断言（拆分轮 0 条，沿用 617） |
| 输出/退出码/help/`.code` 字节全部冻结；旧/新差分 ≥120 步 0 差异 | README 其它计数/DEVELOPER-GUIDE/AGENTS §5/104/131 等写域外文档（Lead 集成回填） |
| 本文 + capability note（条目 35 不变）+ README 索引 01–138 | `MERGE_HEAD` 守卫与 merge 状态机（P115/P116 归位） |

## 2. 设计

### 2.1 文件布局与类图（P141 落盘后）

```text
src/code/
  code_vcs.h/.cpp          命令层（450 / 449 行）：run/help + 剩余命令体 + 3 条工作区命令薄委托
  code_vcs_work.h/.cpp     新增（build 第 45 源，history 与 code_vcs 之间）：Ccode_vcs_work（53/154 行）
                           = add 命令体 + commit/checkout 的 P117 停止守卫包装；**无状态**
  code_vcs_history.h/.cpp  P140（不变：reflog/reset）
  code_vcs_branch.h/.cpp   P139（不变：branch/tag/pack-refs）
  code_vcs_object.h/.cpp   P138（不变：hash-object/cat-file/write-tree）
  code_vcs_rev.h/.cpp      P137（不变：rev-parse + log/rev-list 转调）
  code_vcs_repo.h/.cpp     P135（不变：仓库发现/init/path 发布 + add_path）
  code_vcs_tree.h/.cpp     P115（不变：tree/index/工作区 + cmd_checkout 主体）
  code_vcs_commit.h/.cpp   P115（不变：identity/payload/父链 + cmd_commit 主体 + MERGE_HEAD 守卫）
  index/rev/object/merge/remote/gc/status/diff/pack/gitpack   P111–P140，本轮不动
```

```text
Object（src/object/object.h，唯一根）
 ├─ Ccode_vcs                      命令层（run() 分派 + help + 剩余命令体 + 3 条工作区命令薄委托）
 │    ├─ 值成员 repo/odb/refs/index/tree/commit/rev/object/branch/history/merge/remote/gc/status/diff/pack/gitpack（P111–P140）
 │    └─ 值成员 Ccode_vcs_work      work;   ★ P141 新增（第 18 个，无状态）
 └─ Ccode_vcs_work                 add/commit/checkout 命令入口 worker（不实现 deal_cmd、不进动作表）
```

- **组合而非继承**：`Ccode_vcs_work` 直接派生 `Object`；命令对象值成员持有，沿用 P111–P140 接线。
- **无状态**：work worker 没有 `cwd/repo_root/repo_dir` 字段，也没有 sibling 指针；`my_init` 只设 `name="Ccode_vcs_work"`/`alias="code_vcs_work"`（[work.cpp:28-34](../../src/code/code_vcs_work.cpp)），因此命令层 `my_init` 接线与 `sync_repo` 发布清单**都未改**。
- **worker 里仍有 `printf`**：冻结输出行在 work worker 内打印（add 整段命令体搬移），与 P115–P140 的「整段搬移、输出逐字节冻结」取舍一致。

### 2.2 Ccode_vcs_work 方法清单（3 条业务方法 + 4 条生命周期方法）

[code_vcs_work.h](../../src/code/code_vcs_work.h) 只 **forward declare `class Ccode_vcs;`**（[:10](../../src/code/code_vcs_work.h)），public 面按落盘顺序如下：

| # | 成员（签名） | 类型 | 来源/职责 |
| --- | --- | --- | --- |
| 1 | ctor/dtor + `int my_init(void *p = nullptr);` / `size_t my_size() { return sizeof(Ccode_vcs_work); }` | 生命周期 | ctor 调 `my_init()`，dtor 空实现；name/alias 赋值；`my_size` 内联（[:40-43](../../src/code/code_vcs_work.h)） |
| 2 | `int cmd_add(std::vector<std::string> &args, Ccode_vcs &vcs);` | 命令体 | add 52 行实体整体迁入（[work.cpp:43-94](../../src/code/code_vcs_work.cpp)） |
| 3 | `int cmd_commit(std::vector<std::string> &args, Ccode_vcs &vcs);` | 守卫包装 | P140 `code_vcs.cpp:351-367` 的 17 行整段迁入（[work.cpp:100-116](../../src/code/code_vcs_work.cpp)） |
| 4 | `int cmd_checkout(std::vector<std::string> &args, Ccode_vcs &vcs);` | 守卫包装 | P140 `code_vcs.cpp:381-397` 的 17 行整段迁入（[work.cpp:121-137](../../src/code/code_vcs_work.cpp)） |

> **落盘锚点**：`code_vcs_work.h` class 在 `:37`，ctor/dtor/my_init/my_size 在 `:40-43`，3 条命令声明在 `:45-47`；`code_vcs_work.cpp` 文件头契约 `:6-15`，`my_init` 在 `:28-34`（name `:31`/alias `:32`），guarded main `CODE_VCS_WORK_TEST` 在 `:141-154`（沿用包内 `//#define ... 0//1` 约定）；计数口径：**3 条业务方法 + 4 条生命周期方法 = 7 条 public 成员**；头文件无私有方法、无字段。

**add 的调用面（原样，只把成员访问改成参数对象）**：`vcs.find_repo()`（[:56](../../src/code/code_vcs_work.cpp)）、`vcs.tree.load_index`（[:79](../../src/code/code_vcs_work.cpp)）、`vcs.repo.add_path(targets[i], changes, vcs)`（[:82](../../src/code/code_vcs_work.cpp)）、`vcs.status.save_add_index`（[:86](../../src/code/code_vcs_work.cpp)）；输出 `vcs_add_line`/`vcs_add=ok`（[:88-92](../../src/code/code_vcs_work.cpp)）逐字节不变。与 P140 唯一的行为等价替换：`this->add_path(arg, changes)` 改为 `vcs.repo.add_path(arg, changes, vcs)`（命令层该委托原本就是这一行）。

**commit/checkout 的守卫（原样）**：`find_repo()` 成功后才检查 `code_vcs_cherry_pick_in_progress(vcs.repo_dir)` 与 `code_vcs_rebase_in_progress(vcs.repo_dir)`，错误文本、检查顺序、`return 1` 全部与 P140 命令层一致（[work.cpp:102-114](../../src/code/code_vcs_work.cpp)/[:123-135](../../src/code/code_vcs_work.cpp)）；随后分别转发 `vcs.commit.cmd_commit(args, vcs)`/`vcs.tree.cmd_checkout(args, vcs)`。

### 2.3 命令层薄委托（3 条）与 add_path 委托删除

```cpp
//code_vcs.cpp —— P141 后（落盘原文）
//P141: add/commit/checkout moved into the Ccode_vcs_work worker (see the class comment there)
int Ccode_vcs::cmd_add(std::vector<std::string> &args)
{
	return this->work.cmd_add(args, *this);
}

int Ccode_vcs::cmd_commit(std::vector<std::string> &args)
{
	return this->work.cmd_commit(args, *this);
}

int Ccode_vcs::cmd_checkout(std::vector<std::string> &args)
{
	return this->work.cmd_checkout(args, *this);
}
```

**落盘锚点**：P141 注释 [code_vcs.cpp:251](../../src/code/code_vcs.cpp)、`cmd_add` [:252-255](../../src/code/code_vcs.cpp)、`cmd_commit` [:257-260](../../src/code/code_vcs.cpp)、`cmd_checkout` [:262-265](../../src/code/code_vcs.cpp)；成员 `Ccode_vcs_work work;` 在 [code_vcs.h:390](../../src/code/code_vcs.h)（history 之后、merge 之前）；[code_vcs.h:15](../../src/code/code_vcs.h) 新增 include，[code_vcs.h:351-359](../../src/code/code_vcs.h) 新增 P141 契约段，[:412-413](../../src/code/code_vcs.h)/[:419](../../src/code/code_vcs.h) 的声明带 `(thin: ...)` 注释。

**删除的委托**：P140 命令层的 `Ccode_vcs::add_path`（4 行，[:253-256](../../src/code/code_vcs.cpp)）只被 `cmd_add` 调用（实测唯一调用点 `:297`）；work worker 改为直接调用 `vcs.repo.add_path`，所以命令层该委托与 [code_vcs.h:431](../../src/code/code_vcs.h)（P140 版本行号）的声明一并删除，`Ccode_vcs_repo::add_path` 仍是唯一实现（[code_vcs_repo.cpp:297](../../src/code/code_vcs_repo.cpp)）。这是本轮唯一一处**公开面收缩**，调用者为零，行为不变。

**为什么不删命令层入口**：`run()` 对三条命令的分派（[code_vcs.cpp:86](../../src/code/code_vcs.cpp)/[:87](../../src/code/code_vcs.cpp)/[:93](../../src/code/code_vcs.cpp)）零改动；`Ccode_vcs` 的 public 声明是插件/外部调用面，保留入口才能做到「调用点零改动、差分 0 差异」（与 P135/P137/P138/P139/P140 同一理由）。

### 2.4 与 repo/tree/commit/status/merge 的职责边界

| 能力 | `Ccode_vcs_work`（P141 新增） | repo/tree/commit/status/merge（不变） | 说明 |
| --- | --- | --- | --- |
| add 参数计数、空参数/路径存在性守卫、`path not found` | ✅ 实体 | — | 原样搬移，错误文本不变 |
| add 仓库相对路径守卫 + 递归 staging | ✅ 只调用 `vcs.repo.add_path` | ✅ `Ccode_vcs_repo::add_path` + `Ccode_vcs_tree::walk_add/add_file` | 路径守卫只有 repo/tree 一处实现 |
| add index 读取 | ✅ 调 `vcs.tree.load_index` | ✅ tree 的 L1 文本 index 读 | index 格式只有 tree/index 一处实现 |
| add 冲突 stage 重写 | ✅ 调 `vcs.status.save_add_index` | ✅ status 的 P113/P114 stage 0 写回 | 冲突 stage 语义只有 status 一处实现 |
| add 输出 `vcs_add_line`/`vcs_add=ok` | ✅ 实体 | — | 冻结行逐字节不变 |
| commit P117 停止守卫（`CHERRY_PICK_HEAD`/`REBASE_HEAD`） | ✅ 实体 | ✅ 标志 helper 在 merge worker | 检查顺序/文本不变；守卫本体不迁 |
| commit 主体、`-a` 重扫工作区、`MERGE_HEAD` 守卫 | ✅ 只转发 `vcs.commit.cmd_commit` | ✅ commit worker | 提交语义只有 commit 一处实现 |
| checkout P117 停止守卫 | ✅ 实体 | ✅ helper 在 merge worker | 与 commit 同型 |
| checkout 物化、脏工作区/`MERGE_HEAD` 守卫 | ✅ 只转发 `vcs.tree.cmd_checkout` | ✅ tree worker | 工作区/HEAD 语义只有 tree 一处实现 |
| 仓库发现/路径 | ✅ 调 `vcs.find_repo()`/`vcs.cwd`/`vcs.repo_dir` | ✅ `Ccode_vcs_repo::find_repo` | 仓库发现唯一实现 |

**调用链（最终代码）**：

```text
Ccode_vcs::cmd_add      → work.cmd_add      → vcs.find_repo()
                                            + vcs.tree.load_index + vcs.repo.add_path
                                            + vcs.status.save_add_index
Ccode_vcs::cmd_commit   → work.cmd_commit   → 停止守卫（CHERRY_PICK_HEAD/REBASE_HEAD）
                                            + vcs.commit.cmd_commit（含 MERGE_HEAD 守卫与 -a）
Ccode_vcs::cmd_checkout → work.cmd_checkout → 停止守卫（同型）
                                            + vcs.tree.cmd_checkout（含脏工作区/MERGE_HEAD 守卫）
```

**为什么不把 repo/tree/commit/status 搬进 work worker**：① `Ccode_vcs_repo` 已经拥有仓库发现/路径发布与 read-tree/ls-files 的路径解析，`add_path` 与它们共用同一套 `cwd/repo_root/repo_dir` 语义，拆开会形成路径真源分裂；② tree 的 index/物化被 status/diff/checkout/merge 十余条命令复用，commit payload 是 `.code` 的对外数据契约，只能有一个真源；③ 本轮是零漂移拆分，算法层移动只会增加风险、对行数无净收益。因此取舍是「入口归 work、算法留 repo/tree/commit/status」。

### 2.5 build 源列表 44 → 45

| 脚本 | P140 | P141 | 改动 |
| --- | --- | --- | --- |
| [build.ps1](../../ai/code-package/validation/build.ps1) | 44 源 | **45 源** | `$sources` 增加 `src\code\code_vcs_work.cpp`，位于 history 与 `code_vcs.cpp` 之间（[:62](../../ai/code-package/validation/build.ps1)） |
| [build_gen.ps1](../../ai/code-package/validation/build_gen.ps1) | 44 源 | **45 源** | 同一位置 +1（[:62](../../ai/code-package/validation/build_gen.ps1)） |

- 编译参数不变：`-std=c++11 -O1 -g0 -Wall -Wextra -Wno-unused-parameter`，`-DWINDOWS_OS=1 -DLINUX_OS=0`；验收仍是 **0 error / 0 warning**。
- `code_vcs_work.cpp` 只 include `code_vcs_work.h` 与 `code_vcs.h`（+ `<stdio.h>` 供冻结 printf），不引入新的传递依赖；`code_vcs_work.h` 只 include `object/object.h` + `<string>`/`<vector>`（沿用 P138/P139/P140 worker 风格）。

### 2.6 不变式（冻结面）

| 编号 | 不变式 | 违反后果 |
| --- | --- | --- |
| **I1** | add/commit/checkout 的 stdout 行、stderr 错误文本、退出码逐字节不变 | smoke 中 6 条直接断言 + 大量夹具断言失败 |
| **I2** | `.code/index` 字节、工作区文件字节、commit/reflog 字节不变（本轮不碰 repo/tree/commit/status 实现） | 数据格式/工作区漂移 |
| **I3** | `vcs help` **81 行**逐字节不变（含 add/commit/checkout 组 7 行） | help 冻结契约漂移 |
| **I4** | `run()` 分派、动作表、`vcs`=`BIT20`、`CODE_ACTION_COUNT` 零改动 | 冻结面漂移 |
| **I5** | `add_path`/`save_add_index`/`load_index`/`cmd_commit`/`cmd_checkout` 各只有一处实现；work worker 只调用 | 两个真源/行为分叉/调用面漂移 |
| **I6** | work worker 无状态：不新增字段/不新增 `sync_repo` 发布/不改 `my_init` 接线 | 仓库路径双真源 |

## 3. 行数预算

### 3.1 基线（P140 末实测）

- `src/code/code_vcs.cpp` **536 行**；`code_vcs.h` **439 行**；**36 个** vcs 文件 **21,305 行**；**17 个** worker；`run()` 33 条业务分派 + help。
- `vcs help` **81 行**（P141 快照中 cmd_help 仍在 [code_vcs.cpp:124-208](../../src/code/code_vcs.cpp)，行号恰未变）。

### 3.2 迁出量测算（P140 行号）

| 函数/代码块 | P140 行号 | 行数 | 迁入 |
| --- | --- | --- | --- |
| `cmd_add`（实体） | `code_vcs.cpp:258-309` | 52 | work worker，替换为 4 行委托 |
| `cmd_commit`（P117 守卫包装 + 5 行注释） | `:346-367` | 22 | work worker，替换为 4 行委托 |
| `cmd_checkout`（P117 守卫包装 + 2 行注释） | `:379-397` | 19 | work worker，替换为 4 行委托 |
| `add_path` 命令层薄委托（2 行注释 + 4 行体） | `:251-256` | 6 | **删除**（work 直接调 `vcs.repo.add_path`） |
| **迁出小计** | — | **99** | 实体 86 + 说明注释 9 + add_path 委托 4 |
| 块间空行归并 | `:257`/`:310`/`:368`/`:398` | 3 | — |
| 新增 P141 委托块 | — | **+15** | 1 行 P141 注释 + 3×4 行委托 + 2 行分隔空行 |
| **命令层净变化** | — | **−87**（−99 迁出 −3 空行 +15 委托块） | 536 → **449** |

> **不在迁出量内**：repo 的 `add_path` 实现、tree 的 `load_index`/`walk_add`/`add_file`/`cmd_checkout` 主体、status 的 `save_add_index`、commit 的 `cmd_commit` 主体、merge 的两个停止守卫 helper 全部保持原位；命令层其余命令体（P141 落盘实测：`cmd_status`/`cmd_diff`/`cmd_merge`/`cmd_remote` 等均为薄委托，`cmd_help` 81 行）不在本轮写域。

### 3.3 落盘结果（最终代码实测，2026-12-01）

| 项 | P140 | P141 落盘 | 变化 |
| --- | --- | --- | --- |
| `code_vcs.cpp` | 536 | **449** | −87 |
| `code_vcs.h` | 439 | **450** | +11 |
| `code_vcs_work.h` | — | **53** | 新增 |
| `code_vcs_work.cpp` | — | **154** | 新增 |
| 新增合计 | — | **207** | 53 + 154 |
| vcs 文件数 / 总行数 | 36 / 21,305 | **38 / 21,436** | +2 文件 / +131 |
| worker 数 | 17 | **18** | +1 |
| build / build_gen 源 | 44 | **45** | +1 |
| `vcs help` 行数 | 81 | **81** | 0 |
| smoke 断言 | 617 | **617**（目标不变） | 0 |

> **行数预算结论**：`<450` 目标**达成**，实测 **449 行**（余量 1）。精确账：`536 − 99（86 行命令体 + add_path 委托 6 + 说明注释 7） − 3（块间空行归并） + 15（P141 注释 1 + 3 条委托 12 + 分隔空行 2） = 449`；若不留 P141 注释与多余空行，理论下限约 **446 行**。继续下探应迁 `help`（81 行 `printf`）或把 `cmd_log`/`cmd_rev_list`/`cmd_merge` 等既有委托以外的残余命令体收口（§7），但需先固化差分脚本。

## 4. 使用示例（行为不变）

> **口径**：§4 是三条命令的输出契约（字段/错误文本与 P140 实测行为一致，oid 为夹具值）；P141 拆分后必须逐字节一致——§5.2 的差分即为证据。

### 4.1 `add`：冲突态按路径解决

```text
# merge 冲突后：a.txt 与 b.txt 在 index 中都有 stage 1/2/3
> code_cli.exe vcs add a.txt
vcs_add_line <blob64> a.txt
vcs_add=ok added=1                       ← a.txt 写回 stage 0，b.txt 的 stage 1/2/3 保留（P114 语义）
> code_cli.exe vcs add b.txt
vcs_add_line <blob64> b.txt
vcs_add=ok added=1                       ← 最后一条冲突解决，index 回退 L1 文本（全 stage 0）
> code_cli.exe vcs ls-files --stage
vcs_ls_files_line 100644 <blob64> 0 a.txt
vcs_ls_files_line 100644 <blob64> 0 b.txt
vcs_ls_files=ok files=2
# 错误面
> （非仓库）vcs add a.txt                  → vcs_error: not a repository (no .code directory from <cwd>) exit=1
> vcs add nosuch.txt                      → vcs_error: path not found: nosuch.txt                     exit=1
> vcs add                                 → vcs_error: usage: add <path>...                           exit=1
```

### 4.2 `commit -a` 与停止守卫

```text
> code_cli.exe vcs commit -m "track all" -a
vcs_commit=ok sha=<64hex> tree=<64hex> parent=<64hex>
   ← -a 的「重扫工作区 → 覆盖 index 条目」在 Ccode_vcs_commit 内完成（P115，未迁）；
     命令层/工作区命令层只做 P117 停止守卫后转发，参数解析与输出行逐字节不变
# 停止守卫（P117 行为不变；MERGE_HEAD 守卫仍在 commit worker）
> （CHERRY_PICK_HEAD 存在）vcs commit -m x → vcs_error: cherry-pick in progress (use cherry-pick --continue or --abort) exit=1
> （REBASE_HEAD 存在）    vcs commit -m x → vcs_error: rebase in progress (use rebase --continue or --abort)           exit=1
> （MERGE_HEAD 存在）     vcs commit -m x → vcs_error: merge in progress (use merge --continue or --abort)             exit=1
> （缺 -m）              vcs commit      → vcs_error: usage: commit -m <message> [--author <name <email>>] [--date "<unix> <tz>"] [-a] exit=1
> （非仓库）              vcs commit -m x → vcs_error: not a repository (no .code directory from <cwd>)               exit=1
```

### 4.3 `checkout`：正常切换与三类守卫

```text
> code_cli.exe vcs checkout master
vcs_checkout=ok target=master mode=branch files=1
# 脏工作区（tree worker，P115）
> vcs checkout master                    → vcs_error: local changes would be overwritten     exit=1
# 进行中状态（守卫顺序：tree 的 MERGE_HEAD 守卫在转发之后；P117 两个守卫在 work worker 里先行）
> （MERGE_HEAD 存在）     vcs checkout master → vcs_error: merge in progress (use merge --abort)                        exit=1
> （CHERRY_PICK_HEAD 存在）vcs checkout master → vcs_error: cherry-pick in progress (use cherry-pick --continue or --abort) exit=1
> （REBASE_HEAD 存在）    vcs checkout master → vcs_error: rebase in progress (use rebase --continue or --abort)           exit=1
> vcs checkout                           → vcs_error: usage: checkout <branch|commit>           exit=1
```

## 5. 验证

### 5.1 官方门禁（Lead 回填）

| 门禁 | P140 冻结值 | P141 目标 | 实测 |
| --- | --- | --- | --- |
| [build.ps1](../../ai/code-package/validation/build.ps1) / [build_gen.ps1](../../ai/code-package/validation/build_gen.ps1) | 44 源 0 error / 0 warning | **45 源 0 error / 0 warning** | 实现轮 `build.ps1 -Out code_cli_p141.exe` → **`[build] ok`**、`build_gen.ps1` → **`[build_gen] ok`**（隔离 exe，未覆盖共享 `code_cli.exe`；证据 `E:\github\iwant_tmp\p141\build_p141.log`/`build_gen_p141.log`）；`<!-- LEAD: 共享位置复跑 -->` |
| [smoke.ps1](../../ai/code-package/validation/smoke.ps1) | **617/617** | **617/617 不变**（0 条新断言） | 实现轮 **`code-cli: pass=617 fail=0`**（CWD=仓库根，临时副本 `smoke_p141.ps1` 指向 P141 exe；`E:\github\iwant_tmp\p141\smoke_p141.log`）；`<!-- LEAD: 共享位置复跑 -->` |
| 旧/新差分 | — | **≥120 命令步 0 差异** | 实现轮 **`command steps=277 / state checks=20 / checks passed=297 / failed=0` PASS**（`E:\github\iwant_tmp\p141\diff\p141_diff_report.txt`）；`<!-- LEAD: 共享位置复跑 -->` |
| [roundtrip.ps1](../../ai/code-package/validation/roundtrip.ps1) / [vcs_oracle.ps1](../../ai/code-package/validation/vcs_oracle.ps1) / `action_diff.py` | `steps=7` / ok / 20/20/20 | 不变（拆分不碰 index/工作区字节、动作表零改动） | 实现轮 **`roundtrip=ok steps=7`**（`roundtrip_p141.log`）、**`vcs_oracle=ok objects=5 blob=ok tree=ok commit=ok`**（`vcs_oracle_p141.log`）；本文档轮 **`action_diff=ok actions=20 enum_bits=20 table_words=20`** |
| capability | 35/35/0/0 | **35/35/0/0**（note 追加，条目数不变） | 本文 §5.4 实测 |
| Linux 分支 | 0 error / 0 warning | 改动 TU 编译 0 warning | 实现轮 **`[linux] files=19 warnings=0 errors=0 PASS`**（`x86_64-linux-musl`，`code_vcs_work.cpp` 等 19 TU；`E:\github\iwant_tmp\p141\linux_p141.log`）；`<!-- LEAD: 官方复跑 -->` |

### 5.2 旧/新差分：≥120 命令步 0 差异（要求）

**方法**（沿用 P120/P135/P137/P138/P139/P140 的强冻结口径）：

1. 保留 P140 构建的 `code_cli.exe` 为旧 exe（隔离副本，不覆盖共享 `code_cli.exe`）；用 P141 源构建新 exe（`code_cli_p141.exe`），在 `E:\github\iwant_tmp\p141`（C: 盘紧张，不用 `%TEMP%`）建两套**固定绝对路径**夹具，快照-恢复后跑同一命令序列（**≥120 步**）；
2. 每步收集 stdout、stderr、退出码（比较前把世界路径归一化），判据为 **stdout/stderr 原始字节 SHA-256 + 长度 + 退出码全等**（differences=0）；另做整仓状态校验（相对路径 + 每文件 sha256），旧/新 exe 各跑一遍（快照恢复保证起点相同）；
3. 序列必须覆盖三条改动命令：`add`（多路径/目录递归/重复 add/空参数/不存在路径/非仓库/冲突态逐路径解决/最后一条回退 L1）、`commit`（`-m`/`-a`/`--author`/`--date`/缺 `-m`/非法选项/`MERGE_HEAD`·`CHERRY_PICK_HEAD`·`REBASE_HEAD` 三守卫拒绝且状态不变/提交后 `log`/`status` 观察）、`checkout`（分支切换/detached/脏工作区拒绝/`MERGE_HEAD`·`CHERRY_PICK_HEAD`·`REBASE_HEAD` 三守卫/非法 rev/非仓库），另加 `init`/`hash-object`/`write-tree`/`branch`/`merge`/`cherry-pick`/`rebase` 等夹具生成步（help 按契约排除，另行逐字节核对）。

**实现轮实测**：**`command steps=277 / state checks=20 / checks passed=297 / failed=0` PASS**（`E:\github\iwant_tmp\p141\diff\p141_diff_report.txt`，最终 log `diff_p141_final.log`；旧/新 exe 各跑一遍，快照-恢复后逐字节比对；脚本 `p141_diff.ps1` 在 `E:\github\iwant_tmp\p141\diff`）；交付 exe `code_cli_p141.exe` sha256=`022093777E7E432356BF5F6A81409B5540A3C6B9CAD93B684C3A38B194F45D8F`。覆盖边界：命令序列级 + 整仓状态级（phase A–I 覆盖 merge/cherry-pick/rebase 三守卫下的 commit/-a/checkout 拒绝、冲突态 add 逐路径解决、add/commit/checkout 全参数错误面），不含并发/崩溃窗口/Linux 运行。`<!-- LEAD: 共享位置复跑 -->`

### 5.3 既有 smoke 断言（与本轮直接相关的冻结面）

| `Check` 标签 | 行号 | 断言要点 |
| --- | --- | --- |
| `vcs add staged` | [smoke.ps1:1292](../../ai/code-package/validation/smoke.ps1) | `exit 0` + `vcs_add=ok added=2` |
| `vcs commit` | [:1298](../../ai/code-package/validation/smoke.ps1) | `exit 0` + 64 hex sha + `parent=none` |
| `vcs checkout switch` | [:1355](../../ai/code-package/validation/smoke.ps1) | `vcs_checkout=ok target=master mode=branch files=1` |
| `vcs checkout dirty reject` | [:1358](../../ai/code-package/validation/smoke.ps1) | `exit≠0` + `local changes would be overwritten` |
| `vcs commit merge guard` | [:1444](../../ai/code-package/validation/smoke.ps1) | `exit≠0` + `merge in progress (use merge --continue or --abort)` |
| `vcs checkout merge guard` | [:1446](../../ai/code-package/validation/smoke.ps1) | `exit≠0` + `merge in progress (use merge --abort)` |

- 本轮**不新增** `Check`（拆分轮不加断言，理由同 P120/P135/P137/P138/P139/P140：输出逐字节冻结，旧断言本身即证据）。

### 5.4 文档轮实测（2026-12-01）

- **最终代码只读核对（落盘后）**：[code_vcs_work.h](../../src/code/code_vcs_work.h) **53 行** / [code_vcs_work.cpp](../../src/code/code_vcs_work.cpp) **154 行**；`code_vcs.cpp` **536 → 449**、`code_vcs.h` **439 → 450**；38 个 vcs 文件 **21,436 行**；3 条薄委托锚点见 §2.3；`Ccode_vcs_work work;` 位于 [code_vcs.h:390](../../src/code/code_vcs.h)；build/build_gen 各 **45 源**；`vcs help` **81 行**；smoke 文件 **617 条 Check**。
- **capability.json**：`vcs-object-store` 的 `note` 末尾追加 `; P141 work worker`，条目 **35 不变**；`python -c "import json; json.load(...)"` 通过；`python ai\code-package\tools\capability_check.py` → **`capability=ok total=35 supported=35 partial=0 planned=0`**（§5.4 实测）。
- **README**：索引新增 `138` 行、文档计数 `01`–`137` → `01`–`138`（[README.md:2](README.md)、索引行）。
- **doc_links**：**`doc_links=ok files=143 links=3538`**（本文写出后实测，无 broken；Lead 集成后复跑）。
- **实现轮证据**：`E:\github\iwant_tmp\p141\p141_evidence.txt`（实现轮汇总：文件/接线/行数/编译/差分/smoke/其余门禁/耦合点）与同目录 `build_p141.log` / `build_gen_p141.log` / `smoke_p141.log` / `linux_p141.log` / `roundtrip_p141.log` / `vcs_oracle_p141.log` / `diff\p141_diff_report.txt`（最终 log `diff\p141_final.log`）。
- **未做**：未改任何 `src/`（只读核对）、未覆盖共享 `code_cli.exe`、未执行 git。

### 5.5 待 Lead 回填清单

1. 共享位置官方 `build.ps1`/`build_gen.ps1`（45 源 0/0）、`smoke.ps1`（pass=617 fail=0）、旧/新差分（≥120 步 0 差异）复跑；
2. `roundtrip.ps1`（`steps=7`）、`vcs_oracle.ps1`、`action_diff`（20/20/20）、`doc_links_check.py` 与 capability 集成后复查；README/DEVELOPER-GUIDE/AGENTS §5/104/131 的下一轮建议统一回填；commit 信息（一行英文 ≤72 字符）与 tag（`code-package-p141`）由 Lead/用户决定。

## 6. 限制（如实，按最终代码核对）

1. **零漂移，无新 add/commit/checkout 能力**：add 仍无 `--all`/`-u`/`--force`/`--dry-run`、无 pathspec magic/排除、无 `--chmod`；commit 仍无编辑器/模板/`--amend`；checkout 仍无 `--ours/--theirs`/`-b`；全部与 P109/P117 一致，P141 未改。
2. **help/run 分发仍在命令层**：`cmd_help` 81 行 `printf` 未迁；`run()` 33 条分派与 help 别名仍在 `Ccode_vcs::run`；命令层仍有 `cmd_status`/`cmd_diff`/`cmd_merge`/`cmd_remote` 等大量"方法体只有一行转发"的委托——这是 §7 与 P142 的目标。
3. **commit/checkout 的核心仍在 P115 worker**：`-a` 重扫工作区、tree 构建、commit payload、ref/reflog 写、`MERGE_HEAD` 守卫都在 `Ccode_vcs_commit`；checkout 的脏工作区/MERGE_HEAD 守卫与 tree/index/工作区/HEAD 写都在 `Ccode_vcs_tree`；work worker 只拥有命令层的两个 P117 停止守卫，因此**不能**在不改 P115 worker 的前提下加新提交/切换语义。
4. **P117 停止标志是文件存在性检查**：`code_vcs_cherry_pick_in_progress`/`code_vcs_rebase_in_progress` 只看 `CHERRY_PICK_HEAD`/`REBASE_HEAD` 是否存在，不校验内容；work worker 原样调用，未增强（与 P117 一致）。
5. **add 的写序沿 P114**：先逐参数 staging 到 `changes` → `save_add_index` 写 index（冲突态保留其它 stage）→ 最后打印 `vcs_add_line`；失败路径不回滚已写的 index 条目；`add` 不自动扫描工作区（无 `-u` 语义）。
6. **work worker 无状态但依赖命令对象**：不持字段/指针，方法以 `Ccode_vcs &vcs` 取上下文，因此**不自包含、不能独立库化**；`my_init`/`sync_repo` 未新增发布点（后续若需要缓存，必须重新设计发布）。
7. **build 源列表仍双份维护，差分/单测未固化**：`build.ps1`/`build_gen.ps1` 各自 45 源，`sources.ps1` 仍未落地；≥120 步差分仍靠实现轮/Lead 自建夹具，未固化为 `vcs_split_diff.ps1`；`CODE_VCS_WORK_TEST` guarded main 只有 `WHERE_I` 占位，无 worker 级单测。
8. **平台/并发边界与 doc 同步范围**：Windows 实测、Linux 只编译；长路径/UNC/非 ACP 字符限制沿 AGENTS §8；差分覆盖命令序列级，不覆盖并发、崩溃窗口、Linux 运行；本文只改 README 索引/计数、capability note 与本文，DEVELOPER-GUIDE/AGENTS §5/104 §7/137 §7 由 Lead 集成回填。

## 7. P142 建议

1. **git index stat 回写（最高价值/连续性）**：P135–P141 连续多轮列出。当前 `.code/index` 是文本 L1，`add` 每次重扫工作区、`status` 无 stat cache；下一步做 DIRC v2 写侧 + stat cache（mtime/size/ino）+ `add` 增量刷新 + `status` 走缓存，直接降低大仓库 `add/status/commit` 的 O(工作区) 扫描。落点建议：`Ccode_vcs_index` 扩写侧（新增 `save_index_v2`/`refresh`），或按 P120 §4 再拆 index 写 worker；**注意**：index 字节格式变化会影响 add/status/checkout 的差分口径，需新 smoke 断言。
2. **help 数据驱动 + 命令层继续下降**：把 `cmd_help` 的 81 行 `printf` 迁到 `knowledge/help_text.kdb` / `code_v3_help_text.sql`（P74 已有数据通道），C++ 只按数据打印、逐字节核对冻结文本；同时把 `cmd_status`/`cmd_diff`/`cmd_merge`/`cmd_remote` 等只剩一行转发的委托按"命令入口 worker"分组合并（如 work 与 history 可合并为 `Ccode_vcs_command`），命令层可到约 **420 行**。help 迁移必须保持 81 行逐字节一致。
3. **submodule/gitlink 起步**：index 160000 模式 + 嵌套 `.code`/`.git` 发现（扩展 P135 的 `find_index_repo`）；P134 矩阵列为 P2。P135 已把仓库发现收口进 repo worker，边际成本最低的下一块。
4. **SHA-1 全链路**：当前对象库固定 SHA-256（[code_vcs_pack.h](../../src/code/code_vcs_pack.h) 注释明示与 git 差异），互操作靠 `import-git`/`export-git` 翻译；建议评估 `--object-format=sha1` 仓库的原生读写（loose/pack 双格式）或至少 sha1 原生仓库的 clone/fetch/push 方案，避免每次互操作全量翻译。
5. **工作区命令增量轮（可选）**：`add --all/-u`、`rm`（index 删除）、`checkout --ours/--theirs`、`commit --amend`/编辑器；**必须新 smoke 断言 + 差分口径更新**，不能再按「零漂移」处理；届时 work worker 才真正拥有工作区语义。
6. **工程化 + 遗留（可选）**：抽 `sources.ps1` 消除双份源列表；把旧/新差分固化为 `vcs_split_diff.ps1`（旧 exe 缺失时 skipped）并纳入 `tools_check`；给 work worker 加 `CODE_VCS_WORK_TEST` 单测；把 P117 停止守卫的探测统一到一个 worker helper（当前 commit/checkout/reset 三处各自调用）。

## 8. 版本

| 项 | 值 |
| --- | --- |
| 轮次 | **P141**（`Ccode_vcs_work` worker 拆分：add 命令体 + commit/checkout P117 停止守卫迁入；命令层 3 条一行薄委托；删除只服务 add 的 add_path 委托；输出/help/退出码/`.code` 字节全冻结；build 44→45；`code_vcs.cpp` 536→**449**，目标 <450 达成） |
| 实现提交 | `<!-- LEAD: 回填 commit（一行英文 ≤72 字符；实现轮未提交） -->` |
| tag | `<!-- LEAD: code-package-p141（是否推送由 Lead/用户决定） -->` |
| 修改（实现，写域外） | 新增 [code_vcs_work.h](../../src/code/code_vcs_work.h) **53 行** / [code_vcs_work.cpp](../../src/code/code_vcs_work.cpp) **154 行**（207 行）；[code_vcs.cpp](../../src/code/code_vcs.cpp) **536 → 449**；[code_vcs.h](../../src/code/code_vcs.h) **439 → 450**；[build.ps1](../../ai/code-package/validation/build.ps1)/[build_gen.ps1](../../ai/code-package/validation/build_gen.ps1)（44→45 源）；38 个 vcs 文件 21,305 → **21,436** 行 |
| 实现轮验证 | 旧/新差分 **`command steps=277 / state checks=20 / checks passed=297 / failed=0` PASS**（`p141_diff_report.txt`）；build/build_gen **`[build] ok` / `[build_gen] ok` 0 error / 0 warning**（45 源，隔离 exe）；smoke **`pass=617 fail=0`**（`smoke_p141.log`）；Linux **19 TU `warnings=0 errors=0 PASS`**；交付 exe `code_cli_p141.exe` sha256=`022093777E7E432356BF5F6A81409B5540A3C6B9CAD93B684C3A38B194F45D8F`；证据汇总 `E:\github\iwant_tmp\p141\p141_evidence.txt` |
| 修改（本文写域） | [capability.json](../../ai/code-package/validation/capability.json)：`vcs-object-store` note 追加 `; P141 work worker`（条目 **35 不变**）；[README.md](README.md)：索引加本文、计数 01–138；新增本文 `doc/code-database/138-p141-work-worker.md` |
| capability_check | **`capability=ok total=35 supported=35 partial=0 planned=0`**（本文档轮实测，2026-12-01） |
| build / build_gen | 实现轮 **`[build] ok` / `[build_gen] ok`（45 源 0 error / 0 warning，隔离 exe `code_cli_p141.exe`/`code_cli_gen.exe`，共享 `code_cli.exe` 未覆盖）**；`<!-- LEAD: 共享位置复跑 -->` |
| smoke | 实现轮 **`pass=617 fail=0`**（CWD=仓库根，临时副本指向 P141 exe；`E:\github\iwant_tmp\p141\smoke_p141.log`）；`<!-- LEAD: 共享位置复跑 -->` |
| 旧/新差分 | 实现轮 **277 命令步 + 20 状态检查（297/297 通过）0 差异**（`p141_diff_report.txt`）；`<!-- LEAD: 共享位置复跑 -->` |
| roundtrip / oracle / action_diff | 实现轮 **`roundtrip=ok steps=7`** / **`vcs_oracle=ok objects=5 blob=ok tree=ok commit=ok`**；本文档轮 **`action_diff=ok actions=20 enum_bits=20 table_words=20`**（证据见 §5.4） |
| Linux 分支 / 平台 | 实现轮 **`[linux] files=19 warnings=0 errors=0 PASS`**（`E:\github\iwant_tmp\p141\linux_p141.log`）；`<!-- LEAD: 官方复跑 -->`；Windows 实测、C++11、Zig clang 构建（AGENTS §5） |

## 附录 A：P141 契约速查

| 面 | 契约 |
| --- | --- |
| 新类 | `Ccode_vcs_work`（派生 `Object`，**无状态**；不实现 `deal_cmd`、不进动作表） |
| 新文件 | [src/code/code_vcs_work.h](../../src/code/code_vcs_work.h)（**53 行**）+ [code_vcs_work.cpp](../../src/code/code_vcs_work.cpp)（**154 行**）= 207 行；build 第 45 个源，位于 history 与 `code_vcs.cpp` 之间 |
| 迁入实体 | `cmd_add`（P140 `code_vcs.cpp:258-309`，52 行）、`cmd_commit` 守卫包装（`:351-367`，17 行）、`cmd_checkout` 守卫包装（`:381-397`，17 行）= **86 行** + 注释 7 行/空行随迁 |
| 删除 | `Ccode_vcs::add_path` 命令层委托（4 行 + 注释 2 行）与 [code_vcs.h:431](../../src/code/code_vcs.h)（P140 版本行号）声明（work 直接调 `vcs.repo.add_path`） |
| 命令层 | 3 条一行式薄委托（[code_vcs.cpp:252-265](../../src/code/code_vcs.cpp)）；`run()`/help/`my_init`/`sync_repo` 零改动 |
| 输出 | 零新增/零改动（`vcs_add_line=`/`vcs_add=ok`/`vcs_commit=ok`/`vcs_checkout=ok`/`vcs_error:`）；`vcs help` **81 行** |
| 文件格式/动作 | `.code/index`、工作区、commit/reflog 字节全部冻结（本轮不碰 repo/tree/commit/status 实现）；`vcs`=`BIT20`，动作表/`CODE_ACTION_COUNT`/`deal_cmd` 零改动 |
| 构建 | build/build_gen 各 44 → 45 源；验收 0 error / 0 warning |
| 回归 | smoke **617/617 不变**；旧/新差分 **≥120 步 0 差异**（实现轮与 Lead 复跑） |
| 规模 | `code_vcs.cpp` 536→**449**；`code_vcs.h` 439→**450**；38 vcs 文件 **21,436** 行；worker 18；目标 <450 达成 |
| capability | 条目 35 不变；`vcs-object-store` note 追加 `; P141 work worker` |

## 附录 B：迁移对照（P140 行号 → P141 归属）

| P140 位置（`code_vcs.cpp`） | P141 归属（落盘锚点） | 命令层保留（落盘锚点） |
| --- | --- | --- |
| `cmd_add` 实体 `:258-309`（52 行） | `Ccode_vcs_work::cmd_add`（[code_vcs_work.cpp:43-94](../../src/code/code_vcs_work.cpp)） | 4 行委托 [code_vcs.cpp:252-255](../../src/code/code_vcs.cpp) |
| `cmd_commit` 守卫包装 `:351-367`（17 行） | `Ccode_vcs_work::cmd_commit`（[code_vcs_work.cpp:100-116](../../src/code/code_vcs_work.cpp)） | 4 行委托 [code_vcs.cpp:257-260](../../src/code/code_vcs.cpp) |
| `cmd_checkout` 守卫包装 `:381-397`（17 行） | `Ccode_vcs_work::cmd_checkout`（[code_vcs_work.cpp:121-137](../../src/code/code_vcs_work.cpp)） | 4 行委托 [code_vcs.cpp:262-265](../../src/code/code_vcs.cpp) |
| `add_path` 委托 `:253-256`（4 行） | 删除；work 直接调用 `Ccode_vcs_repo::add_path(..., vcs)`（[code_vcs_work.cpp:82](../../src/code/code_vcs_work.cpp)） | 无（公开面收缩，调用者为 0） |
| `run()` 分派 `:86`/`:87`/`:93`；`cmd_help` `:124-208`；`my_init` `:5-39`、`sync_repo` `:53-56` | 命令层不动（`vcs help` 81 行冻结；work worker 无状态，无发布点） | 是 |
| `repo.add_path`、`tree.load_index`/`walk_add`/`add_file`/`cmd_checkout`、`status.save_add_index`、`commit.cmd_commit`、`code_vcs_merge.h` 的两个停止守卫 | 不动（work worker 只调用） | — |
