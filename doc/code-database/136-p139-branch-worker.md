# 136 — P139：Ccode_vcs_branch worker 拆分

> **轮次**：P139（goal 第 34 轮）｜**写域**：本文、capability note、README 索引｜**状态**：**严格零漂移结构拆分**——把 `branch`/`tag`/`pack-refs` 三条引用命名空间命令体（含 `-d`/`-D` 删除与 annotated tag 对象构建）从命令层收进 `Ccode_vcs_branch`（第 16 个 vcs worker），输出/退出码/help/`.code` 字节全部冻结，**不新增任何解析或命令能力**。
> **依据**：P138 的下一轮建议 [135 §7 #6](135-p138-object-worker.md)（按体量拆 `tag`/`reflog`/`reset`/`branch`）、P137 的 worker 目标 [134 §7 #6](134-p137-rev-worker.md)（`Ccode_vcs_branch`/`Ccode_vcs_reflog`）、P120 的 worker 拆分先例 [117](117-p120-status-diff-workers.md)、P107 的 10 worker 目标 [104 §5.2](104-p107-code-folder-audit.md)。
> **口径**：§1 的「P138 末现状」是 **2026-12-01 15:58 P138 最终代码**的只读实测；§2/§3.3 的 P139 快照是 **branch-worker 落盘后最终代码**的只读核对（`code_vcs.cpp` **765** / `code_vcs.h` **426** / `code_vcs_branch.h` **56** / `code_vcs_branch.cpp` **402**；`vcs help` 仍 **81** 行）；§4 示例是 P138 共享 `code_cli.exe` 的实测行为，P139 拆分后必须逐字节一致；官方门禁数字由 Lead 回填（`<!-- LEAD: ... -->`）。

## 0. 结论摘要

1. **P139 = 把「分支/标签/引用打包三条命令体」从命令层收进独立 worker**：新增 `Ccode_vcs_branch`（[code_vcs_branch.h](../../src/code/code_vcs_branch.h) / [code_vcs_branch.cpp](../../src/code/code_vcs_branch.cpp)），命令对象保留 **3 条一行式薄委托**（`cmd_branch`/`cmd_tag`/`cmd_pack_refs`），`run()` 分派、help、输出、退出码、`.code` 字节全部不变。
2. **迁出量是「整段搬移 + helper 随迁」**：`cmd_branch` **87 行**、`code_vcs_branch_delete` **53 行**、`cmd_tag` **141 行**、`code_vcs_tag_delete` **19 行**、`cmd_pack_refs` **30 行** = **330 行实体**（另有 **19 行** P129/P131 说明注释）；两个只被这组命令使用的 `static` 删除 helper 一并迁入。
3. **调用链（最终代码）**：`Ccode_vcs::cmd_branch → branch.cmd_branch`、`cmd_tag → branch.cmd_tag`、`cmd_pack_refs → branch.cmd_pack_refs`；worker 以 `Ccode_vcs &vcs` 取 `vcs.refs`/`vcs.commit`/`vcs.odb` 与 `vcs.find_repo()`/`vcs.cwd`，**不复制**任何 refs/commit/odb 实现。
4. **零行为漂移**：`vcs_branch_line=`/`vcs_branch=`/`vcs_branch_delete=`/`vcs_tag_line=`/`vcs_tag=`/`vcs_tag_delete=`/`vcs_pack_refs=` 行、`vcs_error:`/`vcs_warn:` 文本、退出码全部冻结；`vcs help` **81 行**不变；smoke **617 条断言**不变（本轮 0 条新断言）。
5. **规模**：`code_vcs.cpp` **1,102 → 765**（−337）；`code_vcs.h` **413 → 426**（+13）；新增 [code_vcs_branch.h](../../src/code/code_vcs_branch.h) **56 行** + [code_vcs_branch.cpp](../../src/code/code_vcs_branch.cpp) **402 行** = **458 行**；32 个 vcs 文件 **21,038 → 21,172 行**（+134）；worker **15 → 16**；build/build_gen 源列表 **42 → 43**。
6. **行数目标 <900 达成**：实测 **765**（余量 **135**）。精确账：`1,102 − 350（330 行实体 + 19 行说明注释 + 1 处函数间空行） + 16（3 条委托 12 行 + 4 行 P139 注释） − 3（空行归并） = 765`；相对 P138 直降 **337 行**，是 P120 以来单轮最大降幅之一。
7. **依赖方向不变**：branch worker **无状态**——不持 `cwd/repo_root/repo_dir` 字段、不持 sibling 指针，因此 [code_vcs.cpp:5-39](../../src/code/code_vcs.cpp) 的 `my_init` 接线清单与 [:53-56](../../src/code/code_vcs.cpp) 的 `sync_repo` 发布清单都**不需要改**（与 P137 rev、P138 object 同风格）。
8. **pack-refs 执行归属 refs**：branch worker 只做参数解析（`--prune`）、仓库守卫与 `vcs_pack_refs=` 输出；`.code/packed-refs` 的格式/校验/临时文件+原子重命名/loose prune 仍只有 `Ccode_vcs_refs::pack_refs` 一处实现（P129），worker 不新增第二份写侧。
9. **限制（先写）**：help 未迁；`add`/`reflog`/`reset` 仍在命令层；branch/tag 仍是 git 子集（无 rename/`--contains`/`-a`/`-s` 等）；worker 不自包含；build 源列表双份维护；差分/单测未固化。
10. **P140 建议**：index stat 回写（DIRC v2 写侧/refresh）、reflog/reset 拆 worker、submodule/gitlink、SHA-1 全链路；工程化补差分固化与 worker 单测。

## 1. 背景

### 1.1 P138 之后的规模（只读基线）

| 面 | P138 末现状 | 证据 |
| --- | --- | --- |
| 文件/行数 | `src/code` 下 **32 个** vcs 文件 **21,038 行**；`code_vcs.cpp` **1,102**、`code_vcs.h` **413** | 本文实测（2026-12-01 15:58 最终代码，`.h/.cpp` 逐文件行计数求和） |
| worker | **15 个值成员**：`repo`/`odb`/`refs`/`index`/`tree`/`commit`/`rev`/`object`/`merge`/`remote`/`gc`/`status`/`diff`/`pack`/`gitpack` | [code_vcs.h:344-358](../../src/code/code_vcs.h) |
| 分派 | `run()` **33 条业务子命令 + help 别名**（`help`/`-h`/`--help`/`/?`） | P138 快照 `code_vcs.cpp:82-115` |
| help | `vcs help` **81 行**（branch 2 + tag 2 + pack-refs 1 = 5 行属本轮命令组） | P138 快照 `code_vcs.cpp:126-210`（组行 `:147-150`/`:202`） |
| 门禁 | build 42 源 **0 error / 0 warning**、smoke **617/617** | [135](135-p138-object-worker.md) §5 |

> P139 落盘后：**34 个** vcs 文件 / **21,172 行**、**16 个** worker（`branch` 在 [code_vcs.h:364](../../src/code/code_vcs.h)）、`code_vcs.cpp` **765** / `code_vcs.h` **426**（§3.3）。

### 1.2 混编现状：引用命名空间命令组仍在命令层

P109 起 branch/tag 的**实现内核**已分居 refs（`create_ref_locked`/`resolve_commit`/`list_refs`/`peel_tag`）与 commit（`collect_ancestors`/`read_ident`）；P129/P131 的 packed-refs 写侧/删除也在 refs worker。但三条**命令体**（参数解析 + 仓库守卫 + 输出）一直留在 `Ccode_vcs`。本轮要收口的就是这五段命令层入口：

| # | 职责 | P138 位置 | 行数 | 现状 |
| --- | --- | --- | --- | --- |
| 1 | `branch [<name> [<rev>]]` 列表/创建（`-d`/`-D` 解析）、`vcs_branch_line=`/`vcs_branch=` 输出 | `Ccode_vcs::cmd_branch` [code_vcs.cpp:423-509](../../src/code/code_vcs.cpp) | 87 | 命令层实体（本轮迁入） |
| 2 | branch `-d`/`-D` 删除实体（HEAD 保护 + merged 判定） | `static code_vcs_branch_delete` [code_vcs.cpp:342-394](../../src/code/code_vcs.cpp) | 53 | 命令层 static（本轮随迁） |
| 3 | `tag [<name> [<rev>]] [-m <msg>]` 列表/创建（annotated tag object 构建） | `Ccode_vcs::cmd_tag` [code_vcs.cpp:514-654](../../src/code/code_vcs.cpp) | 141 | 命令层实体（本轮迁入） |
| 4 | tag `-d` 删除实体 | `static code_vcs_tag_delete` [code_vcs.cpp:400-418](../../src/code/code_vcs.cpp) | 19 | 命令层 static（本轮随迁） |
| 5 | `pack-refs [--prune]` 参数/仓库守卫/输出 | `Ccode_vcs::cmd_pack_refs` [code_vcs.cpp:1042-1071](../../src/code/code_vcs.cpp) | 30 | 命令层入口（本轮迁入） |
| 6 | refs 写内核：`create_ref_locked`/`delete_ref`/`pack_refs`/`peel_tag`/`list_refs` | [refs.cpp:950-1021](../../src/code/code_vcs_refs.cpp) 等 | — | 保持 refs worker（不迁） |
| 7 | commit 祖先集/身份读取 + annotated tag 对象写入 | `Ccode_vcs_commit::collect_ancestors`/`read_ident`；`Ccode_vcs_odb::write_object` | — | 保持 commit/odb worker |

**结论**：`Ccode_vcs_branch` 能独立拥有的是 #1–#5（三条命令体 + 两个只服务这组命令的 `static` helper），#6–#7 继续由 refs/commit/odb 实现。这是「引用命名空间命令入口层 worker」，不是「refs 存储算法 worker」。

### 1.3 为什么现在做

1. **连续两轮的下一轮建议**：P137 §7 #6 点名 `tag`/`reflog`/`reset`/`branch`，P138 §7 #6 再次把 `tag`（约 147 行）/`branch`（约 91 行）列为命令层下降首选；P107 的 worker 目标里 `Ccode_vcs_branch`/`Ccode_vcs_reflog` 本来就是规划项。
2. **边界天然稳定**：branch/tag/pack-refs 各有 1 个 `run()` 调用点 + 2 个仅本组使用的 `static` helper，把函数体搬走 + 命令层留同名一行委托，**全部调用点零改动**，这是差分能做到 0 差异的结构前提（与 P135/P137/P138 相同）。
3. **降幅足够跨过门槛 / 为增量铺路**：1,102 行时目标 <900 需要迁 ≥202 行，本组 349 行是命令层最大的**成组**可迁块，一次达成并为 P140 的 reflog/reset 留空间；branch rename（`-m`）、tag `-a`/`-s`、branch `--contains`、pack-refs `--all` 等增量能力也都需要独立入口。

### 1.4 本轮范围与非目标

| 做（P139，契约） | 不做（P140+，见 §6/§7） |
| --- | --- |
| 新增 `Ccode_vcs_branch`（第 16 个 worker）与 `code_vcs_branch.{h,cpp}` | 新 branch/tag 能力：rename、`-a`/`-s`、`--contains`/`--merged`、`--show-current`、tag 过滤/格式化 |
| 迁入 3 条命令 + 2 个 static helper；命令层 3 条一行式薄委托 | 迁 `add`/`reflog`/`reset`/help（仍在命令层） |
| build/build_gen 源列表 42 → 43 | 把 refs 写内核/commit/odb 搬进 branch worker（会形成双份实现） |
| 输出/退出码/help/`.code` 字节全部冻结；旧/新差分 ≥120 步 0 差异 | smoke 新增断言（拆分轮 0 条，沿用 617） |
| 本文 + capability note（条目 35 不变）+ README 索引 01–136 | README 其它计数/DEVELOPER-GUIDE/AGENTS §5/104/131 等写域外文档（Lead 集成回填） |

## 2. 设计

### 2.1 文件布局与类图（P139 落盘后）

```text
src/code/
  code_vcs.h/.cpp         命令层（426 / 765 行）：run/help + 剩余命令体 + 3 条引用命令薄委托
  code_vcs_branch.h/.cpp  新增（build 第 43 源，object 与 code_vcs 之间）：Ccode_vcs_branch（56/402 行）
                          = branch/tag/pack-refs 实体 + 两个 static 删除 helper；**无状态**
  code_vcs_object.h/.cpp  P138（不变：hash-object/cat-file/write-tree）
  code_vcs_refs.h/.cpp    refs/HEAD/reflog/packed-refs（分支标签的写内核与解析归它，不变）
  repo/index/tree/rev/merge/remote/gc/status/diff/pack/gitpack   P111–P138，本轮不动
```

```text
Object（src/object/object.h，唯一根）
 ├─ Ccode_vcs                      命令层（run() 分派 + help + 剩余命令体 + 3 条薄委托）
 │    ├─ 值成员 repo/odb/refs/index/tree/commit/rev/object/merge/remote/gc/status/diff/pack/gitpack（P111–P138）
 │    └─ 值成员 Ccode_vcs_branch    branch;   ★ P139 新增（第 16 个，无状态）
 └─ Ccode_vcs_branch               引用命名空间命令入口 worker（不实现 deal_cmd、不进动作表）
```

- **组合而非继承**：`Ccode_vcs_branch` 直接派生 `Object`；命令对象值成员持有，沿用 P111–P138 接线。
- **无状态**：branch worker 没有 `cwd/repo_root/repo_dir` 字段，也没有 sibling 指针；`my_init` 只设 `name="Ccode_vcs_branch"`/`alias="code_vcs_branch"`（[branch.cpp:25-31](../../src/code/code_vcs_branch.cpp)），因此命令层 `my_init` 接线与 `sync_repo` 发布清单**都未改**。
- **worker 里仍有 `printf`**：冻结输出行在 branch worker 内打印（整段命令体搬移），与 P115–P138 的「整段搬移、输出逐字节冻结」取舍一致。

### 2.2 Ccode_vcs_branch 方法清单（3 条业务方法 + 2 个 static helper + 4 条生命周期方法）

[code_vcs_branch.h](../../src/code/code_vcs_branch.h) 只 **forward declare `class Ccode_vcs;`**，public 面按落盘顺序如下：

| # | 成员（签名） | 类型 | 来源/职责 |
| --- | --- | --- | --- |
| 1 | ctor/dtor + `int my_init(void *p = nullptr);` / `size_t my_size() { return sizeof(Ccode_vcs_branch); }` | 生命周期 | ctor 调 `my_init()`，dtor 空实现；name/alias 赋值；`my_size` 内联 |
| 2 | `int cmd_branch(std::vector<std::string> &args, Ccode_vcs &vcs);` | 命令体 | branch 列表/创建/删除；P138 `code_vcs.cpp:423-509` 的 87 行实体整体迁入（[branch.cpp:120-206](../../src/code/code_vcs_branch.cpp)） |
| 3 | `int cmd_tag(std::vector<std::string> &args, Ccode_vcs &vcs);` | 命令体 | tag 列表/轻量/annotated/删除；P138 `:514-654` 的 141 行实体整体迁入（[branch.cpp:211-351](../../src/code/code_vcs_branch.cpp)） |
| 4 | `int cmd_pack_refs(std::vector<std::string> &args, Ccode_vcs &vcs);` | 命令体 | pack-refs `[--prune]`；P138 `:1042-1071` 的 30 行实体整体迁入（[branch.cpp:356-385](../../src/code/code_vcs_branch.cpp)） |

> **落盘锚点**：`code_vcs_branch.h` class 在 :40，ctor/dtor/my_init/my_size 在 :43-46，3 条命令在 :48-50；`code_vcs_branch.cpp` 文件头契约 [code_vcs_branch.cpp:7-12](../../src/code/code_vcs_branch.cpp)，两个 `static` 删除 helper 在 [branch.cpp:39-91](../../src/code/code_vcs_branch.cpp) / [branch.cpp:97-115](../../src/code/code_vcs_branch.cpp)（`code_vcs_branch_delete` 53 行 / `code_vcs_tag_delete` 19 行，保持 `static`，仅本 TU 可见）；guarded main `CODE_VCS_BRANCH_TEST` 在 [code_vcs_branch.cpp:389-402](../../src/code/code_vcs_branch.cpp)（沿用包内 `//#define ... 0//1` 约定）；计数口径：**3 条业务方法 + 4 条生命周期方法 = 7 条 public 成员**；头文件无私有方法、无字段。

### 2.3 命令层薄委托（3 条）与 delete helper 迁出

```cpp
//code_vcs.cpp —— P139 后（落盘原文；P139 说明注释与函数间空行此处省略）
int Ccode_vcs::cmd_branch(std::vector<std::string> &args)
{
	return this->branch.cmd_branch(args, *this);
}
int Ccode_vcs::cmd_tag(std::vector<std::string> &args)
{
	return this->branch.cmd_tag(args, *this);
}
int Ccode_vcs::cmd_pack_refs(std::vector<std::string> &args)
{
	return this->branch.cmd_pack_refs(args, *this);
}
```

**落盘锚点**：`cmd_branch` [code_vcs.cpp:336-339](../../src/code/code_vcs.cpp)（说明注释 :334-335）、`cmd_tag` [code_vcs.cpp:341-344](../../src/code/code_vcs.cpp)、`cmd_pack_refs` [code_vcs.cpp:731-734](../../src/code/code_vcs.cpp)（说明注释 :729-730）；成员 `Ccode_vcs_branch branch;` 在 [code_vcs.h:364](../../src/code/code_vcs.h)（object 之后、merge 之前）；[code_vcs.h:13](../../src/code/code_vcs.h) 新增 include，[code_vcs.h:325-335](../../src/code/code_vcs.h) 新增 P139 契约段，[code_vcs.h:391](../../src/code/code_vcs.h)/[:392](../../src/code/code_vcs.h)/[:410](../../src/code/code_vcs.h) 的声明带 `(thin: Ccode_vcs_branch)` 注释。

**delete helper 迁出**：`code_vcs_branch_delete`/`code_vcs_tag_delete` 在 P138 是 `code_vcs.cpp:342-418` 的两个 `static int`，只被 `cmd_branch`/`cmd_tag` 的删除模式调用（§1.2 #2/#4）；本轮整体搬到 branch worker 并保持 `static`，命令层不再有删除实体。

**命令层 include 收缩**：P138 的 `code_vcs.cpp` 顶部是 `stdio.h`/`stdlib.h`/`string.h` 三行（P138 快照 `code_vcs.cpp:3-5`）；`branch` 列表用的 `strlen`、`tag` 用的字符串工具随命令体迁走后，命令层只剩 `#include <stdio.h>` 一行（[code_vcs.cpp:3](../../src/code/code_vcs.cpp)），不引入新依赖。

**为什么不删命令层入口**：`run()` 对三条命令的分派（[code_vcs.cpp:91](../../src/code/code_vcs.cpp)/[:92](../../src/code/code_vcs.cpp)/[:110](../../src/code/code_vcs.cpp)）零改动；`Ccode_vcs` 的 public 声明是插件/外部调用面，保留入口才能做到「调用点零改动、差分 0 差异」（与 P135/P137/P138 同一理由）。

### 2.4 与 refs/commit/odb/repo 的职责边界

| 能力 | `Ccode_vcs_branch`（P139 新增） | refs/commit/odb/repo（不变） | 说明 |
| --- | --- | --- | --- |
| branch 列表/创建/删除参数与输出 | ✅ 实体 | — | 原样搬移，错误文本不变 |
| branch `-d` merged 判定 | ✅ 调 `vcs.commit.collect_ancestors` | ✅ 祖先集 walk | 祖先集只有 commit worker 一处实现 |
| tag 列表（含 peel，调 `vcs.refs.peel_tag`）/轻量创建/删除 | ✅ 实体 | ✅ `peel_tag` | 原样搬移 |
| annotated tag 对象构建 | ✅ 拼 payload + `vcs.commit.read_ident` | ✅ `odb.write_object` 写对象 | oid/loose 字节仍只有 odb 一处实现；`object=` 输出不变 |
| refs 写（create/delete/list） | ✅ 只调用 | ✅ `create_ref_locked`/`delete_ref`/`list_refs` | 锁+重命名+reflog 只有 refs 一处实现 |
| pack-refs 写侧 | ✅ 参数/守卫/输出 | ✅ `Ccode_vcs_refs::pack_refs`（格式、原子重命名、`--prune`） | **pack-refs 执行归属 refs** |
| 仓库发现 | ✅ 调 `vcs.find_repo()` | ✅ `Ccode_vcs_repo::find_repo` | 仓库发现唯一实现 |
| 错误文本/退出码 | 原样打印 | 原样打印 | 拆分不改任何一行文本 |

**调用链（最终代码）**：

```text
Ccode_vcs::cmd_branch     → branch.cmd_branch     → vcs.refs.read_head/list_refs/create_ref_locked；-d: vcs.commit.collect_ancestors + vcs.refs.delete_ref
Ccode_vcs::cmd_tag        → branch.cmd_tag        → refs.list_refs/peel_tag/resolve_commit/create_ref_locked；annotated: commit.read_ident + odb.write_object；-d: refs.delete_ref
Ccode_vcs::cmd_pack_refs  → branch.cmd_pack_refs  → refs.pack_refs（.code/packed-refs 写侧）
```

**为什么不把 refs/commit/odb 搬进 branch worker**：① 这些实现被 `checkout`/`commit`/`merge`/`remote`/`gc`/`import-git` 等十余条命令复用；② refs 的锁+原子重命名、packed-refs 格式是 `.code` 的对外数据契约，只能有一个真源；③ 本轮是零漂移拆分，算法层移动只会增加风险、对行数无净收益。因此取舍是「入口归 branch、存储算法留 refs/commit/odb」。

### 2.5 build 源列表 42 → 43

| 脚本 | P138 | P139 | 改动 |
| --- | --- | --- | --- |
| [build.ps1](../../ai/code-package/validation/build.ps1) | 42 源 | **43 源** | `$sources` 增加 `src\code\code_vcs_branch.cpp`，位于 object 与 `code_vcs.cpp` 之间（[:60](../../ai/code-package/validation/build.ps1)） |
| [build_gen.ps1](../../ai/code-package/validation/build_gen.ps1) | 42 源 | **43 源** | 同一位置 +1（[:60](../../ai/code-package/validation/build_gen.ps1)） |

- 编译参数不变：`-std=c++11 -O1 -g0 -Wall -Wextra -Wno-unused-parameter`，`-DWINDOWS_OS=1 -DLINUX_OS=0`；验收仍是 **0 error / 0 warning**。
- `code_vcs_branch.cpp` 只 include `code_vcs_branch.h` 与 `code_vcs.h`，不引入新的传递依赖；`code_vcs_branch.h` 只 include `object/object.h` + `<string>`/`<vector>`（沿用 P138 object worker 风格）。

### 2.6 不变式（冻结面）

| 编号 | 不变式 | 违反后果 |
| --- | --- | --- |
| **I1** | branch/tag/pack-refs 的 stdout 行、stderr 错误/警告文本、退出码逐字节不变 | smoke 中 12 条直接断言 + 大量夹具断言失败 |
| **I2** | `.code/packed-refs` 字节、`refs/heads|tags` loose 字节、reflog 字节不变（本轮不碰 refs 实现） | 数据格式漂移 |
| **I3** | `vcs help` **81 行**逐字节不变（branch/tag/pack-refs 组 5 行仍在命令层） | help 冻结契约漂移 |
| **I4** | `run()` 分派、动作表、`vcs`=`BIT20`、`CODE_ACTION_COUNT` 零改动 | 冻结面漂移 |
| **I5** | refs/commit/odb 实现各只有一处；branch worker 只调用；两个 static helper 保持 `static` 不导出新符号 | 两个真源/行为分叉/调用面漂移 |
| **I6** | branch worker 无状态：不新增字段/不新增 `sync_repo` 发布/不改 `my_init` 接线 | 仓库路径双真源 |

## 3. 行数预算

### 3.1 基线（P138 末实测）

- `src/code/code_vcs.cpp` **1,102 行**；`code_vcs.h` **413 行**；**32 个** vcs 文件 **21,038 行**；**15 个** worker；`run()` 33 条业务分派 + help。
- `vcs help` **81 行**（P138 快照中 branch/tag/pack-refs 组 5 行在 `code_vcs.cpp:147-150`/`:202`）。

### 3.2 迁出量测算（P138 行号）

| 函数/代码块 | P138 行号 | 行数 | 迁入 |
| --- | --- | --- | --- |
| `cmd_branch`（实体） | `code_vcs.cpp:423-509` | 87 | branch worker，替换为 4 行委托 |
| `code_vcs_branch_delete`（static 实体） | `:342-394` | 53 | branch worker（保持 `static`） |
| `cmd_tag`（实体） | `:514-654` | 141 | branch worker，替换为 4 行委托 |
| `code_vcs_tag_delete`（static 实体） | `:400-418` | 19 | branch worker（保持 `static`） |
| `cmd_pack_refs`（实体） | `:1042-1071` | 30 | branch worker，替换为 4 行委托 |
| 说明注释（P129/P131，随体迁走） | `:336-341`/`:396-399`/`:420-422`/`:511-513`/`:1039-1041` | 19 | branch worker |
| **命令层净变化** | — | **330 实体 + 19 注释 → 12 行委托 + 4 行注释** | −350 + 16 − 3 = **−337** |

> **不在迁出量内**：refs 的 `create_ref_locked/delete_ref/pack_refs/peel_tag/list_refs`（约 300+ 行相关实现）、commit 的 `collect_ancestors/read_ident`、odb 的 `write_object` 全部保持原位；命令层其余大命令体（`reflog` 约 139、`reset` 约 93、`add` 约 53）不在本轮写域。

### 3.3 落盘结果（最终代码实测，2026-12-01 16:26）

| 项 | P138 | P139 落盘 | 变化 |
| --- | --- | --- | --- |
| `code_vcs.cpp` | 1,102 | **765** | −337 |
| `code_vcs.h` | 413 | **426** | +13 |
| `code_vcs_branch.h` | — | **56** | 新增 |
| `code_vcs_branch.cpp` | — | **402** | 新增 |
| 新增合计 | — | **458** | 56 + 402 |
| vcs 文件数 / 总行数 | 32 / 21,038 | **34 / 21,172** | +2 文件 / +134 |
| worker 数 | 15 | **16** | +1 |
| build / build_gen 源 | 42 | **43** | +1 |
| `vcs help` 行数 | 81 | **81** | 0 |
| smoke 断言 | 617 | **617**（目标不变） | 0 |

> **行数预算结论**：`<900` 目标**达成**，实测 **765 行**（余量 135）。精确账：`1,102 − 350（实体 330 + 注释 19 + 1 处函数间空行） + 16（3 条委托 12 行 + 4 行 P139 注释） − 3（空行归并） = 765`；若不留 P139 注释，理论下限约 **760 行**。继续下探应迁 `reflog`/`reset`/`add`（§7），但需先固化差分脚本。

## 4. 使用示例（行为不变）

> **口径**：§4 是三条命令的输出契约（字段/错误文本与 P138 实测行为一致，oid 为夹具值）；P139 拆分后必须逐字节一致——§5.2 的差分即为证据。

### 4.1 `branch`：创建/列表/删除

```text
> code_cli.exe vcs branch
vcs_branch_line master <64hex> *          ← 当前分支带 " *" 后缀
vcs_branch=ok branches=1
> code_cli.exe vcs branch dev
vcs_branch=ok name=dev sha=<64hex>        ← 在 <rev>（默认 HEAD）创建 refs/heads/dev
> code_cli.exe vcs branch -d dev
vcs_branch_delete=ok name=dev
# 保护与错误面
> code_cli.exe vcs branch -d unmerged     → vcs_error: branch not fully merged: unmerged
                                            vcs_warn: use -D to force delete: unmerged   exit=1
> code_cli.exe vcs branch -D unmerged     → vcs_branch_delete=ok name=unmerged          exit=0
> code_cli.exe vcs branch -d master       → vcs_error: can not delete the checked out branch  exit=1
> code_cli.exe vcs branch --bad           → vcs_error: unknown option: --bad             exit=1
> （非仓库）branch                        → vcs_error: not a repository (no .code directory from <cwd>) exit=1
```

### 4.2 `tag`：轻量/annotated/删除

```text
> code_cli.exe vcs tag v1
vcs_tag=ok name=v1 sha=<commit-oid>       ← 轻量 tag：ref 直接指向 commit
> code_cli.exe vcs tag v2 -m release
vcs_tag=ok name=v2 sha=<tag-oid> object=<commit-oid>   ← annotated：写 git 格式 tag 对象
> code_cli.exe vcs tag                     ← 列表（annotated 被 peel 到 commit）
vcs_tag_line v1 <commit-oid>
vcs_tag_line v2 <commit-oid>
vcs_tag=ok tags=2
> code_cli.exe vcs tag -d v2
vcs_tag_delete=ok name=v2                 ← loose + packed-refs 双删，tag 对象保留
# 错误面
> vcs tag v1（已存在）                    → vcs_error: tag already exists: v1           exit=1
> vcs tag -d v2 -m x                      → vcs_error: usage: tag -d <name>             exit=1
> vcs tag -d missing                      → vcs_error: tag not found: missing          exit=1
```

### 4.3 `pack-refs`：行为不变（loose 优先、packed 回退）

```text
> code_cli.exe vcs pack-refs
vcs_pack_refs=ok refs=2 pruned=0
# .code/packed-refs：头部 "# pack-refs with: peeled fully-peeled sorted"，随后
#   "<64hex> refs/heads/master"、...、"<tag-oid> refs/tags/v2"、"^<commit-oid>"
> code_cli.exe vcs pack-refs --prune
vcs_pack_refs=ok refs=2 pruned=1          ← loose ref 被移除，空目录清理
> code_cli.exe vcs rev-parse master        ← 打包后仍可解析（loose 优先、packed 回退）
vcs_rev=<64hex>
# 错误面
> （空仓库）vcs pack-refs                 → vcs_error: no refs to pack               exit=1
> vcs pack-refs --bad                     → vcs_error: unknown option: --bad         exit=1
```

### 4.4 `help`（81 行不变）

```text
  branch [<name> [<rev>]] list branches, or create refs/heads/<name> at <rev> (default HEAD)
  branch -d|-D <name>     delete a branch: -d refuses unmerged and both refuse the checked out branch
  tag [<name> [<rev>]] [-m <msg>]  list tags, or create a lightweight/annotated tag
  tag -d <name>           delete a lightweight or annotated tag (loose + packed-refs)
  pack-refs [--prune]     write .code/packed-refs from refs/heads + refs/tags; --prune drops the packed loose refs
```

## 5. 验证

### 5.1 官方门禁（Lead 回填）

| 门禁 | P138 冻结值 | P139 目标 | 实测 |
| --- | --- | --- | --- |
| [build.ps1](../../ai/code-package/validation/build.ps1) / [build_gen.ps1](../../ai/code-package/validation/build_gen.ps1) | 42 源 0 error / 0 warning | **43 源 0 error / 0 warning** | 实现轮终跑 **exit 0 / warnings=0 / errors=0（43 源，隔离 exe `code_cli_p139.exe`）**（`E:\github\iwant_tmp\p139\build_p139_final.log`、`build_gen_p139_final.log`）；`<!-- LEAD: 共享位置复跑 -->` |
| [smoke.ps1](../../ai/code-package/validation/smoke.ps1) | **617/617** | **617/617 不变**（0 条新断言） | 实现轮 **`code-cli: pass=617 fail=0`**（CWD=仓库根，临时副本指向 P139 exe，`E:\github\iwant_tmp\p139\smoke_p139_official.log`）；`<!-- LEAD: 共享位置复跑 -->` |
| 旧/新差分 | — | **≥120 命令步 0 差异** | 实现轮终跑 **`steps=163 / diffs=0 / help_checks=3 / help_diffs=0` PASS**（`E:\github\iwant_tmp\p139\diff_p139_final.log`）；`<!-- LEAD: 共享位置复跑 -->` |
| [roundtrip.ps1](../../ai/code-package/validation/roundtrip.ps1) / [vcs_oracle.ps1](../../ai/code-package/validation/vcs_oracle.ps1) / `action_diff.py` | `steps=7` / ok / 20/20/20 | 不变（拆分不碰 refs 字节、动作表零改动） | `<!-- LEAD: 回填 -->` |
| capability | 35/35/0/0 | **35/35/0/0**（note 追加，条目数不变） | 本文 §5.4 实测 |
| Linux 分支 | 0 error / 0 warning | 改动 TU 编译 0 warning | 实现轮 **`files=17 warnings=0 errors=0` PASS**（`E:\github\iwant_tmp\p139\linux_p139.log`）；`<!-- LEAD: 官方复跑 -->` |

### 5.2 旧/新差分：≥120 命令步 0 差异（要求）

**方法**（沿用 P120/P135/P137/P138 的强冻结口径）：

1. 保留 P138 构建的 `code_cli.exe` 为旧 exe（隔离副本，不覆盖共享 `code_cli.exe`）；用 P139 源构建新 exe，在 `E:\github\iwant_tmp\p139`（C: 盘紧张，不用 `%TEMP%`）建两套**固定绝对路径**夹具，快照-恢复后跑同一命令序列（**≥120 步**）；
2. 每步收集 stdout、stderr、退出码，判据为 **stdout/stderr 原始字节 SHA-256 + 长度 + 退出码全等**（differences=0）；旧/新 exe 各跑一遍（快照恢复保证起点相同），不做 `.code/` 文件字节 diff 与双跑自检；实现轮终跑 `transcript_base.txt` 与 `transcript_new.txt` 同为 **63,741 字节**；
3. 序列必须覆盖三条改动命令：`branch`（列表/创建/`-d`/`-D`/当前分支保护/未合并保护/无效名/已存在/缺参/未知选项/非仓库）、`tag`（轻量/annotated/列表/peel/`-d`/`-m` 缺失/已存在/无效名/缺参/非仓库）、`pack-refs`（正常/`--prune`/空仓库/未知选项/多余参数），另加 `init`/`add`/`commit`/`checkout`/`rev-parse` 等夹具生成步（help 按契约排除，另行逐字节核对）。

**实现轮实测**：**`steps=163 / diffs=0 / help_checks=3 / help_diffs=0` PASS**（`E:\github\iwant_tmp\p139\diff_p139_final.log`）。覆盖边界：命令序列级，不含并发/崩溃窗口/Linux 运行。

### 5.3 既有 smoke 断言（与本轮直接相关的冻结面）

| `Check` 标签 | 行号 | 断言要点 |
| --- | --- | --- |
| `vcs branch list` | [smoke.ps1:1346](../../ai/code-package/validation/smoke.ps1) | `exit 0` + `vcs_branch_line master <64hex> *` + `vcs_branch=ok branches=1` |
| `vcs branch create` | [:1348](../../ai/code-package/validation/smoke.ps1) | `vcs_branch=ok name=dev sha=<64hex>` |
| `vcs tag lightweight` | [:1350](../../ai/code-package/validation/smoke.ps1) | `vcs_tag=ok name=v1 sha=<64hex>` |
| `vcs tag annotated` | [:1352](../../ai/code-package/validation/smoke.ps1) | `vcs_tag=ok name=v2 sha=<64hex> object=<64hex>` |
| `vcs pack-refs` | [:1759](../../ai/code-package/validation/smoke.ps1) | `vcs_pack_refs=ok refs=` + packed-refs 存在且含 `refs/heads/master` |
| `vcs pack-refs prune` | [:1762](../../ai/code-package/validation/smoke.ps1) | `pruned=[1-9]` + loose master 已删除 |
| `vcs pack-refs resolve` | [:1764](../../ai/code-package/validation/smoke.ps1) | 打包后 `vcs_rev=<64hex>` |
| `vcs pack-refs no refs` | [:1770](../../ai/code-package/validation/smoke.ps1) | 空仓库 `exit≠0` + `no refs to pack` |
| `vcs branch delete` | [:1823](../../ai/code-package/validation/smoke.ps1) | `vcs_branch_delete=ok name=merged` |
| `vcs branch delete current` | [:1825](../../ai/code-package/validation/smoke.ps1) | 删除当前分支 `exit≠0` |
| `vcs branch force delete` | [:1829](../../ai/code-package/validation/smoke.ps1) | `-d` 拒绝未合并 + `-D` 成功 |
| `vcs tag delete` | [:1832](../../ai/code-package/validation/smoke.ps1) | `vcs_tag_delete=ok name=vdel` + 列表不再含 `vdel` |

- 本轮**不新增** `Check`（拆分轮不加断言，理由同 P120/P135/P137/P138：输出逐字节冻结，旧断言本身即证据）。

### 5.4 文档轮实测（2026-12-01）

- **最终代码只读核对（落盘后）**：[code_vcs_branch.h](../../src/code/code_vcs_branch.h) **56 行** / [code_vcs_branch.cpp](../../src/code/code_vcs_branch.cpp) **402 行**；`code_vcs.cpp` **1,102 → 765**、`code_vcs.h` **413 → 426**；34 个 vcs 文件 **21,172 行**；3 条薄委托锚点见 §2.3；`Ccode_vcs_branch branch;` 位于 [code_vcs.h:364](../../src/code/code_vcs.h)；build/build_gen 各 **43 源**；`vcs help` **81 行**（源内 `cmd_help` 的 `printf` 计数 81，[code_vcs.cpp:124-208](../../src/code/code_vcs.cpp)）；smoke 文件 **617 条 Check**。
- **capability.json**：`vcs-object-store` 的 `note` 末尾追加 `; P139 branch worker`，条目 **35 不变**；`python -c "import json; json.load(...)"` 通过；`python ai\code-package\tools\capability_check.py` → **`capability=ok total=35 supported=35 partial=0 planned=0`**（§5.4 实测）。
- **doc_links**：**`doc_links=ok files=141 links=3379`**（本文写出后实测，无 broken；Lead 集成后复跑）。
- **README**：索引新增 `136` 行、文档计数 `01`–`135` → `01`–`136`（[README.md:2](../../doc/code-database/README.md)、[:103](../../doc/code-database/README.md)）。
- **未做**：未改任何 `src/`（只读核对）、未覆盖共享 `code_cli.exe`、未执行 git。

### 5.5 待 Lead 回填清单

1. 共享位置官方 `build.ps1` / `build_gen.ps1` 复跑（**43 源 0 error / 0 warning**）；
2. 共享位置官方 `smoke.ps1` 复跑（**pass=617 fail=0**，本轮 0 条新断言）；
3. 旧/新差分已由实现轮跑 ≥120 命令步 0 差异；Lead 可用共享位置复跑（判据不变：≥120 步 0 差异）；
4. `roundtrip.ps1`（`steps=7`）、`vcs_oracle.ps1`、`action_diff`（20/20/20）、`doc_links_check.py` 与 capability 集成后复查；README/DEVELOPER-GUIDE/AGENTS §5/104/131 的下一轮建议统一回填；commit 信息（一行英文 ≤72 字符）与 tag（`code-package-p139`）由 Lead/用户决定。

## 6. 限制（如实，按最终代码核对）

1. **零漂移，无新 branch/tag 能力**：branch 无 rename（`-m`）、`--show-current`、`--contains`/`--merged`/`--no-merged`、`-r`/`-a`、`--set-upstream`；tag 无 `-a`/`-s`/`-f`/`-l` 过滤、`--format`、`--contains`；pack-refs 无 `--all`；全部与 P138 一致，P139 未改。
2. **help/add/reflog/reset 仍在命令层**：`cmd_help` 81 行 `printf` 未迁（branch/tag/pack-refs 组 5 行不动）；`add`（约 53 行）、`reflog`（约 139 行）、`reset`（约 93 行）命令体仍是命令层实体——这是 §7 与 P140 的目标。
3. **pack-refs 执行归属 refs**：branch worker 只解析 `--prune`、守卫仓库、打印 `vcs_pack_refs=`；`.code/packed-refs` 的格式/校验/临时文件+原子重命名/prune 全在 `Ccode_vcs_refs::pack_refs`（[refs.cpp:950-1021](../../src/code/code_vcs_refs.cpp)），worker 不感知 packed 存储细节，也无法单独优化它。
4. **删除语义沿 P131**：branch `-d` 拒绝未合并（`-D` 跳过）且始终拒绝当前分支；tag `-d` 只删 ref、tag 对象保留；删除不写 HEAD reflog；packed-refs 删除无跨进程锁（与 P129/P131 一致）。
5. **branch worker 无状态但依赖命令对象**：不持字段/指针，方法以 `Ccode_vcs &vcs` 取上下文，因此**不自包含、不能独立库化**；`my_init`/`sync_repo` 未新增发布点（后续若需要缓存，必须重新设计发布）。
6. **build 源列表仍双份维护，差分/单测未固化**：`build.ps1`/`build_gen.ps1` 各自 43 源，`sources.ps1` 仍未落地；≥120 步差分仍靠实现轮/Lead 自建夹具，未固化为 `vcs_split_diff.ps1`；`CODE_VCS_BRANCH_TEST` guarded main 只有 `WHERE_I` 占位，无 worker 级单测。
7. **平台/并发边界与 doc 同步范围**：Windows 实测、Linux 只编译；长路径/UNC/非 ACP 字符限制沿 AGENTS §8；差分覆盖命令序列级，不覆盖并发、崩溃窗口、Linux 运行；本文只改 README 索引/计数、capability note 与本文，DEVELOPER-GUIDE/AGENTS §5/104 §7/131 §4 由 Lead 集成回填。

## 7. P140 建议

1. **git index stat 回写（最高价值/连续性）**：P135–P139 连续多轮列出。当前 `.code/index` 是文本 L1，`add` 每次重扫工作区，`status` 无 stat cache；下一步做 DIRC v2 写侧 + stat cache（mtime/size/ino）+ `add` 增量刷新 + `status` 走缓存，直接降低大仓库 `add/status/commit` 的 O(工作区) 扫描。落点建议：`Ccode_vcs_index` 扩写侧（新增 `save_index_v2`/`refresh`），或按 P120 §4 再拆 index 写 worker。
2. **reflog/reset 拆分（命令层继续收口）**：按体量把 `reflog`（约 139 行）与 `reset`（约 93 行）迁入 `Ccode_vcs_reflog`/`Ccode_vcs_reset`（或合成一个历史状态 worker）；P139 后命令层 **765 行**，再迁这两块可到约 540–560 行，是 <900 之后的自然下一步。
3. **submodule/gitlink 起步**：index 160000 模式 + 嵌套 `.code`/`.git` 发现（扩展 P135 的 `find_index_repo`）；P134 矩阵列为 P2。P135 已把仓库发现收口进 repo worker，边际成本最低的下一块。
4. **SHA-1 全链路**：当前对象库固定 SHA-256（[code_vcs_pack.h](../../src/code/code_vcs_pack.h) 注释明示与 git 差异），互操作靠 `import-git`/`export-git` 翻译；建议评估 `--object-format=sha1` 仓库的原生读写（loose/pack 双格式）或至少 sha1 原生仓库的 clone/fetch/push 方案，避免每次互操作全量翻译。
5. **branch/tag 行为增量轮（可选）**：branch `-m`/`-vv`/`--show-current`/`--contains`、tag `-a`/`-s`/`-f`/`-l`、pack-refs `--all`；**必须新 smoke 断言 + 差分口径更新**，不能再按「零漂移」处理；届时 branch worker 才真正拥有 ref 命令语义。
6. **工程化 + 遗留（可选）**：抽 `sources.ps1` 消除双份源列表；把旧/新差分固化为 `vcs_split_diff.ps1`（旧 exe 缺失时 skipped）并纳入 `tools_check`；给 branch worker 加 `CODE_VCS_BRANCH_TEST` 单测；help 文本数据化（81 行迁移并保持逐字节一致）。

## 8. 版本

| 项 | 值 |
| --- | --- |
| 轮次 | **P139**（`Ccode_vcs_branch` worker 拆分：branch/tag/pack-refs 实体迁入 + 2 个 static helper 随迁；命令层 3 条一行薄委托；输出/help/退出码/`.code` 字节全冻结；build 42→43；`code_vcs.cpp` 1,102→**765**，目标 <900 达成） |
| 实现提交 | `<!-- LEAD: 回填 commit（一行英文 ≤72 字符；实现轮未提交） -->` |
| tag | `<!-- LEAD: code-package-p139（是否推送由 Lead/用户决定） -->` |
| 修改（实现，写域外） | 新增 [code_vcs_branch.h](../../src/code/code_vcs_branch.h) **56 行** / [code_vcs_branch.cpp](../../src/code/code_vcs_branch.cpp) **402 行**（458 行）；[code_vcs.cpp](../../src/code/code_vcs.cpp) **1,102 → 765**；[code_vcs.h](../../src/code/code_vcs.h) **413 → 426**；[build.ps1](../../ai/code-package/validation/build.ps1)/[build_gen.ps1](../../ai/code-package/validation/build_gen.ps1)（42→43 源）；34 个 vcs 文件 21,038 → **21,172** 行 |
| 实现轮验证 | `diff.ps1` **steps=163 / diffs=0 / help_checks=3 / help_diffs=0 PASS**（`diff_p139_final.log`）；build/build_gen **exit 0 / 0 warning（43 源）**（`build_p139_final.log`、`build_gen_p139_final.log`）；Linux **files=17 warnings=0 errors=0 PASS**（`linux_p139.log`）；smoke **pass=617 fail=0**（`smoke_p139_official.log`） |
| 修改（本文写域） | [capability.json](../../ai/code-package/validation/capability.json)：`vcs-object-store` note 追加 `; P139 branch worker`（条目 **35 不变**）；[README.md](../../doc/code-database/README.md)：索引加本文、计数 01–136；新增本文 `doc/code-database/136-p139-branch-worker.md` |
| capability_check | **`capability=ok total=35 supported=35 partial=0 planned=0`**（本文档轮实测，2026-12-01） |
| doc_links_check | **`doc_links=ok files=141 links=3379`**（本文写出后实测，无 broken；Lead 集成后复跑） |
| build / build_gen | 实现轮 **exit 0 / warnings=0 / errors=0（43 源，隔离 exe）**（`build_p139_final.log`、`build_gen_p139_final.log`）；共享位置 `<!-- LEAD: 复跑 -->` |
| smoke | 实现轮 **`pass=617 fail=0`**（CWD=仓库根，临时副本指向 P139 exe，共享 exe 未覆盖；`smoke_p139_official.log`）；共享位置 `<!-- LEAD: 复跑 -->` |
| 旧/新差分 | 实现轮终跑 **163 命令步 0 差异**（`diff_p139_final.log`）；`<!-- LEAD: 共享位置复跑 -->` |
| roundtrip / oracle / action_diff | `<!-- LEAD: 回填 -->` |
| Linux 分支 / 平台 | 实现轮 **17 个 `code_vcs*.cpp`：`files=17 warnings=0 errors=0` PASS**（`x86_64-linux-musl`，`E:\github\iwant_tmp\p139\linux_p139.log`）；Windows 实测、C++11、Zig clang 构建（AGENTS §5） |

## 附录 A：P139 契约速查

| 面 | 契约 |
| --- | --- |
| 新类 | `Ccode_vcs_branch`（派生 `Object`，**无状态**；不实现 `deal_cmd`、不进动作表） |
| 新文件 | [src/code/code_vcs_branch.h](../../src/code/code_vcs_branch.h)（**56 行**）+ [code_vcs_branch.cpp](../../src/code/code_vcs_branch.cpp)（**402 行**）= 458 行；build 第 43 个源，位于 object 与 `code_vcs.cpp` 之间 |
| 迁入实体 | `cmd_branch`（P138 `code_vcs.cpp:423-509`，87 行）、`code_vcs_branch_delete`（`:342-394`，53 行）、`cmd_tag`（`:514-654`，141 行）、`code_vcs_tag_delete`（`:400-418`，19 行）、`cmd_pack_refs`（`:1042-1071`，30 行）= **330 行** + 19 行说明注释；2 个 static helper 保持 `static` |
| 命令层 | 3 条一行式薄委托（[code_vcs.cpp:336-339](../../src/code/code_vcs.cpp)/[:341-344](../../src/code/code_vcs.cpp)/[:731-734](../../src/code/code_vcs.cpp)）；`run()`/help/`my_init`/`sync_repo` 零改动 |
| pack-refs | 入口归 branch worker；写侧（packed-refs 格式/原子重命名/`--prune`）归 `Ccode_vcs_refs::pack_refs`（[refs.cpp:950-1021](../../src/code/code_vcs_refs.cpp)），行为字节不变 |
| 输出 | 零新增/零改动（`vcs_branch_line=`/`vcs_branch=`/`vcs_branch_delete=`/`vcs_tag_line=`/`vcs_tag=`/`vcs_tag_delete=`/`vcs_pack_refs=`/`vcs_error:`/`vcs_warn:`）；`vcs help` **81 行** |
| 文件格式/动作 | `.code/` 布局、refs/packed-refs/reflog 字节全部冻结（本轮不碰 refs/commit/odb 实现）；`vcs`=`BIT20`，动作表/`CODE_ACTION_COUNT`/`deal_cmd` 零改动 |
| 构建 | build/build_gen 各 42 → 43 源；验收 0 error / 0 warning |
| 回归 | smoke **617/617 不变**；旧/新差分 **≥120 步 0 差异**（实现轮与 Lead 复跑） |
| 规模 | `code_vcs.cpp` 1,102→**765**；`code_vcs.h` 413→**426**；34 vcs 文件 **21,172** 行；worker 16；目标 <900 达成 |
| capability | 条目 35 不变；`vcs-object-store` note 追加 `; P139 branch worker` |

## 附录 B：迁移对照（P138 行号 → P139 归属）

| P138 位置（`code_vcs.cpp`） | P139 归属（落盘锚点） | 命令层保留（落盘锚点） |
| --- | --- | --- |
| `code_vcs_branch_delete`/`code_vcs_tag_delete` `static` `:342-394`/`:400-418`（53/19 行） | `Ccode_vcs_branch` 同名 helper（[code_vcs_branch.cpp:39-91](../../src/code/code_vcs_branch.cpp)/[:97-115](../../src/code/code_vcs_branch.cpp)） | 删除（`static`，仅 worker 内可见） |
| `cmd_branch` 实体 `:423-509`（87 行） | `Ccode_vcs_branch::cmd_branch`（[code_vcs_branch.cpp:120-206](../../src/code/code_vcs_branch.cpp)） | 4 行委托 [code_vcs.cpp:336-339](../../src/code/code_vcs.cpp)（说明注释 :334-335） |
| `cmd_tag` 实体 `:514-654`（141 行） | `Ccode_vcs_branch::cmd_tag`（[code_vcs_branch.cpp:211-351](../../src/code/code_vcs_branch.cpp)） | 4 行委托 [code_vcs.cpp:341-344](../../src/code/code_vcs.cpp) |
| `cmd_pack_refs` 实体 `:1042-1071`（30 行） | `Ccode_vcs_branch::cmd_pack_refs`（[code_vcs_branch.cpp:356-385](../../src/code/code_vcs_branch.cpp)） | 4 行委托 [code_vcs.cpp:731-734](../../src/code/code_vcs.cpp)（说明注释 :729-730） |
| `run()` 分派 `:93`/`:94`/`:112`；`cmd_help` 组 `:147-150`/`:202`；`my_init` `:7-41`、`sync_repo` `:55-58` | 命令层不动（`vcs help` 81 行冻结；branch worker 无状态，无发布点） | 是 |
| `refs.create_ref_locked/delete_ref/pack_refs/peel_tag/list_refs`、`commit.collect_ancestors/read_ident`、`odb.write_object` | 不动（branch worker 只调用） | — |
