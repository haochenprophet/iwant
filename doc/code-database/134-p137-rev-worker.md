# 134 — P137：Ccode_vcs_rev worker 拆分

> **轮次**：P137（goal 第 32 轮）｜**写域**：本文、capability note、README 索引｜**状态**：**严格零漂移结构拆分**——把 `rev-parse` 命令体、`log`/`rev-list` 的入口转调从命令层收进 `Ccode_vcs_rev`（第 14 个 vcs worker），输出/退出码/help/`.code` 字节全部冻结，**不新增任何解析或命令能力**。
> **依据**：P135 的下一轮建议 [132 §7 #2](132-p135-repo-worker.md)（`Ccode_vcs_rev`/`Ccode_vcs_walk` 收口）、P120 的 worker 排程 [117 §6 #5](117-p120-status-diff-workers.md)、P107 的 10 worker 目标 [104 §5.2](104-p107-code-folder-audit.md)（`CcodeVcsRev`：名称→oid/短前缀/`^~`/tag 回退，规划 120 行）。
> **口径**：§1/§3.1 的「P136 末现状」是 **2026-12-01 15:16 P136 最终代码**的只读实测；§2/§3.3 的 P137 快照是 **15:33–15:43 落盘后的最终代码只读核对**（rev 文件 15:43 注释定稿、行数不变；`code_vcs.cpp` **1,258** / `code_vcs.h` **402** / `code_vcs_rev.h` **47** / `code_vcs_rev.cpp` **89**；`vcs help` 仍 **81** 行）；§4 示例是 **P136 共享 `code_cli.exe`（15:21 构建，size 2,015,744）** 的实测行为，P137 拆分后必须逐字节一致；官方门禁数字由 Lead 回填（`<!-- LEAD: ... -->`）。

---

## 0. 结论摘要

1. **P137 = 把「版本解析/历史入口」从命令层收进独立 worker**：新增 `Ccode_vcs_rev`（`src/code/code_vcs_rev.h/.cpp`），命令对象保留 **3 条一行式薄委托**（`cmd_rev_parse`/`cmd_log`/`cmd_rev_list`），`run()` 分派、help、输出、退出码、`.code` 字节全部不变。
2. **实际迁出量比预期小**：P115 早已把 `log`/`rev-list` 的**遍历实体**（`Ccode_vcs_commit::cmd_log/cmd_rev_list`，合计 **136 行**）放进 commit worker，命令层只剩 `rev-parse` 实体 **25 行** + 两条 4 行转调。P137 迁走这 25 行（换成 6 行薄委托），`code_vcs.cpp` **1,276 → 1,258**（−18）。
3. **调用链（最终代码）**：`Ccode_vcs::cmd_rev_parse → rev.cmd_rev_parse`（实体迁入 rev worker）；`Ccode_vcs::cmd_log → rev.cmd_log → vcs.commit.cmd_log`；`cmd_rev_list` 同理经 rev 转 commit。**rev worker 不复制任何遍历/parse_commit 代码**。
4. **零行为漂移**：`vcs_rev=`/`vcs_log=`/`vcs_rev_list=`/`vcs_log=ok commits=N`/`vcs_rev_list=ok commits=N` 行、错误文本、退出码、`vcs help` **81 行** 全部冻结。resolver 仍是 `Ccode_vcs_refs::resolve_rev`，P137 **不新增** tag 短名回退、annotated tag peel、短 oid 唯一前缀、`--verify`、`--all/--format` 等能力（§5 限制）。
5. **规模**：`code_vcs.h` **394 → 402**（+8：include/成员/契约注释）；新增 [code_vcs_rev.h](../../src/code/code_vcs_rev.h) **47 行** + [code_vcs_rev.cpp](../../src/code/code_vcs_rev.cpp) **89 行** = **136 行**；30 个 vcs 文件 **20,776 → 20,902 行**（+126）；worker **13 → 14**；build/build_gen 源列表 **40 → 41**（`code_vcs_rev.cpp` 位于 `code_vcs_repo.cpp` 与 `code_vcs.cpp` 之间）。
6. **行数目标 <1,100 未达成**：实测 **1,258**（离目标 +158）。根因是目标按 P115 前的命令层规模估算；P115/P116 已把 log/rev-list 136 行与 merge 引擎移出，本轮可迁部分只剩 25 行。继续下降需要迁 `cat-file`/`hash-object`/`branch`/`tag`/`reflog` 等独立命令体（§3.3、§7 #6）。
7. **门禁目标（实现轮已自测，共享位置待 Lead 复跑）**：build/build_gen **41 源 0 error / 0 warning**；smoke **617/617 不变**（本轮 0 条新断言）；旧/新差分 **139 命令步 0 差异**；capability **35/35/0/0**（note 追加，条目数不变）。
8. **rev worker 无状态**：不持有 `cwd/repo_root/repo_dir` 字段、不持 sibling 指针，方法以 `Ccode_vcs &vcs` 取上下文（与 P135 repo worker 同风格），所以 `my_init` 接线与 `sync_repo` 发布清单**都不需要改**。
9. **限制（先写）**：help 与全部输出行未迁；log/rev-list 遍历仍在 commit worker（重叠面）；名称解析仍在 refs worker；无短 tag/短 oid/`^~`；`rev-parse` 对完整 64 hex **不做对象存在性校验**；rev worker 不自包含；build 源列表仍双份维护；差分/单测未固化。
10. **P138 建议**：index stat 回写（DIRC v2 写侧/refresh）、submodule/gitlink 起步、SHA-1 全链路、help 数据驱动；另建议行为增量轮补 tag 短名/短 oid/`^~`，并把 cat-file/hash-object 再拆一个 worker 让命令层靠近 1,100 行。

---

## 1. 背景

### 1.1 P136 之后的规模（只读基线）

| 面 | P136 末现状 | 证据 |
| --- | --- | --- |
| 文件/行数 | `src/code` 下 **28 个** vcs 文件 **20,776 行**；`code_vcs.cpp` **1,276**、`code_vcs.h` **394** | 本文实测（2026-12-01 15:16 最终代码，`.h/.cpp` 逐文件 `ReadAllLines().Count`） |
| worker | **13 个值成员**：`repo`/`odb`/`refs`/`index`/`tree`/`commit`/`merge`/`remote`/`gc`/`status`/`diff`/`pack`/`gitpack` | [code_vcs.h](../../src/code/code_vcs.h)（P136 快照；P137 后 14 个在 `:334-347`） |
| 分派 | `run()` **33 条业务子命令 + help 别名**（`help`/`-h`/`--help`/`/?`） | [code_vcs.cpp:94-132](../../src/code/code_vcs.cpp)（P136 快照） |
| help | `vcs help` **81 行**（rev 组 3 行：rev-parse/log/rev-list） | [code_vcs.cpp:147](../../src/code/code_vcs.cpp)、[:152](../../src/code/code_vcs.cpp)、[:158](../../src/code/code_vcs.cpp)（P136 快照） |
| 门禁 | build 40 源 **0 error/0 warning**、smoke **617/617** | [133](133-p136-remote-packed-write.md) §4 |

> P137 落盘后：**30 个** vcs 文件 / **20,902 行**、**14 个** worker（`rev` 在 [code_vcs.h:340](../../src/code/code_vcs.h)）、`code_vcs.cpp` **1,258** / `code_vcs.h` **402**（§3.3）。

### 1.2 混编现状：rev/log 分散在三个地方

P106 起 `rev-parse` 的**命令体**留在命令层，名称**解析**在 refs worker，`log`/`rev-list` 的**遍历实体**在 P115 拆出的 commit worker；命令层只剩两条转调。三段代码分属三个文件，是本轮要收口的「入口面」：

| # | 职责 | P136 位置 | 行数 | 现状 |
| --- | --- | --- | --- | --- |
| 1 | `rev-parse` 参数检查/仓库检查/输出 | `Ccode_vcs::cmd_rev_parse` [code_vcs.cpp:387-411](../../src/code/code_vcs.cpp) | 25 | 命令层实体（本轮迁入 rev worker） |
| 2 | `log` 命令层入口 | `Ccode_vcs::cmd_log` [code_vcs.cpp:853-856](../../src/code/code_vcs.cpp) | 4 | 仅 `return commit.cmd_log(args, *this)` |
| 3 | `rev-list` 命令层入口 | `Ccode_vcs::cmd_rev_list` [code_vcs.cpp:858-861](../../src/code/code_vcs.cpp) | 4 | 仅 `return commit.cmd_rev_list(args, *this)` |
| 4 | `log` 遍历实体 | `Ccode_vcs_commit::cmd_log` [code_vcs_commit.cpp:344-393](../../src/code/code_vcs_commit.cpp) | 50 | 第一父链遍历 + 输出 + 汇总 |
| 5 | `rev-list` 遍历实体 | `Ccode_vcs_commit::cmd_rev_list` [code_vcs_commit.cpp:395-480](../../src/code/code_vcs_commit.cpp) | 86 | `--max-count` 解析 + 第一父链 + 输出 |
| 6 | 父链遍历（merge/branch/remote 共用） | `collect_ancestors` [commit.cpp:123-165](../../src/code/code_vcs_commit.cpp)、`find_merge_base` [:170-211](../../src/code/code_vcs_commit.cpp) | 43 + 42 | 全父 BFS / 第一父 merge base |
| 7 | 名称→oid 解析 | `Ccode_vcs_refs::resolve_rev` [code_vcs_refs.cpp:540-583](../../src/code/code_vcs_refs.cpp) | 44 | HEAD/detached oid/64 hex/refs/.../短名→refs/heads/* |
| 8 | 命令层其它 resolver 调用点 | `cat-file` [:346](../../src/code/code_vcs.cpp)、`branch` [:674](../../src/code/code_vcs.cpp)、`tag` [:786](../../src/code/code_vcs.cpp)、`reset` [:1155](../../src/code/code_vcs.cpp)（`resolve_commit`） | — | 解析器被 5 处命令复用，不能随 rev 迁走 |

**结论**：`Ccode_vcs_rev` 能独立拥有的是 #1（命令体）+ #2/#3（入口转调），#4/#5 继续由 commit worker 实现，#7 继续由 refs worker 实现。这是「入口层 worker」而不是「遍历层 worker」，也是本轮行数收益只有 −18 的原因。

### 1.3 为什么现在做

1. **连续三轮的下一轮建议**：P120 §6 #5 把 `Ccode_vcs_rev`（`cmd_rev_list`/`cmd_log` 委托 + 名称解析）列为后续收口项；P135 §7 #2 在 repo worker 落地后再次点名；P136 的写侧收尾让「命令层只剩命令体」成为明确目标。
2. **调用点少、边界稳定**：`rev-parse` 在命令层只有 1 处调用（`run()` 分派），`log`/`rev-list` 各 1 处；把函数体搬走 + 命令层留同名一行委托，**全部调用点零改动**，这是差分能做到 0 差异的结构前提（与 P135 相同）。
3. **规模触发 + 为增量轮铺路**：`code_vcs.cpp` **1,276 行**仍是 [104 §5.2](104-p107-code-folder-audit.md) 的 800 行触发阈值的 **1.6 倍**；P111–P136 已拆出 13 个 worker，rev 是最后一块「纯入口转发」的代码。P107 规划 rev worker 要承担「名称→oid + 短前缀 + `^~` + tag 回退」，P137 先把入口抽出，P138 起才能在独立文件里加解析能力而不动命令层。

### 1.4 本轮范围与非目标

| 做（P137，契约） | 不做（P138+，见 §5/§7） |
| --- | --- |
| 新增 `Ccode_vcs_rev`（第 14 个 worker）与 `code_vcs_rev.{h,cpp}` | 新增 resolver：tag 短名回退/tag peel/短 oid 唯一前缀/`^~`/`--verify` |
| 迁入 `cmd_rev_parse` 实体；`cmd_log`/`cmd_rev_list` 经 rev 转调 commit | 把 log/rev-list 遍历实体从 commit worker 再迁出（会造成双份或空壳） |
| 命令层 3 条一行式薄委托；`my_init`/`sync_repo` 不改 | help 迁出/数据驱动（`vcs help` 81 行冻结） |
| build/build_gen 源列表 40 → 41 | `cat-file`/`hash-object`/`branch`/`tag`/`reflog` 继续拆 worker |
| 输出/退出码/help/`.code` 字节全部冻结；旧/新差分 ≥120 步 0 差异 | smoke 新增断言（拆分轮 0 条，沿用 617） |
| 本文 + capability note（条目 35 不变）+ README 索引 01–134 | README 其它计数/DEVELOPER-GUIDE/AGENTS §5/104/131 等写域外文档（Lead 集成回填） |

---

## 2. 设计

### 2.1 文件布局与类图（P137 落盘后）

```text
src/code/
  code_vcs.h/.cpp        命令层（402 / 1,258 行）：run/help + 剩余命令体 + 3 条薄委托
  code_vcs_rev.h/.cpp    新增（build 第 41 源，repo 与 code_vcs 之间）：Ccode_vcs_rev（47/89 行）
                         = rev-parse 实体迁入 + log/rev-list 薄转发 commit；**无状态**
  code_vcs_commit.h/.cpp commit/ident/父链/历史（P115，不变：log/rev-list 实体仍在此）
  code_vcs_refs.h/.cpp   refs/HEAD/reflog + 名称解析（P111，不变：resolve_rev 仍在此）
  code_vcs_repo.h/.cpp   仓库发现/init/路径（P135，不变）
  odb/index/tree/merge/remote/gc/status/diff/pack/gitpack   P111–P136，本轮不动
```

**类图（文字版）**：

```text
Object（src/object/object.h，唯一根）
 ├─ Ccode_vcs                      命令层（run() 分派 + help + 剩余命令体 + 3 条薄委托）
 │    ├─ 值成员 Ccode_vcs_repo      repo;      仓库层（P135）
 │    ├─ 值成员 Ccode_vcs_odb       odb;       对象库
 │    ├─ 值成员 Ccode_vcs_refs      refs;      refs/HEAD/解析
 │    ├─ 值成员 Ccode_vcs_index     index;     index 编解码
 │    ├─ 值成员 Ccode_vcs_tree      tree;      树/工作区
 │    ├─ 值成员 Ccode_vcs_commit    commit;    身份/父链/log/rev-list
 │    ├─ 值成员 Ccode_vcs_rev       rev;       ★ P137 新增（第 14 个，无状态）
 │    ├─ 值成员 Ccode_vcs_merge     merge;     merge/cherry-pick/rebase
 │    ├─ 值成员 Ccode_vcs_remote    remote;    本地路径远端
 │    ├─ 值成员 Ccode_vcs_gc        gc;        可达性清理
 │    ├─ 值成员 Ccode_vcs_status    status;    status + merge stage
 │    ├─ 值成员 Ccode_vcs_diff      diff;      行 diff
 │    ├─ 值成员 Ccode_vcs_pack      pack;      pack 容器
 │    └─ 值成员 Ccode_vcs_gitpack   gitpack;   git pack 导入/导出
 └─ Ccode_vcs_rev                  版本解析/历史入口 worker（不实现 deal_cmd、不进动作表）
```

- **组合而非继承**：`Ccode_vcs_rev` 直接派生 `Object`；命令对象值成员持有，沿用 P111–P136 接线。
- **无状态**：rev worker 没有 `cwd/repo_root/repo_dir` 字段，也没有 sibling 指针；`my_init` 只设 `name="Ccode_vcs_rev"`/`alias="code_vcs_rev"`，因此 [code_vcs.cpp:19-53](../../src/code/code_vcs.cpp) 的 `my_init` 接线清单与 `sync_repo` 发布清单**都未改**（与 P135 repo worker 的「字段镜像」不同，见 §5 #6）。
- **worker 里仍有 `printf`**：`vcs_rev=` 行在 rev worker 内打印（整段命令体搬移），与 P115/P120 的「整段搬移、输出逐字节冻结」取舍一致。

### 2.2 Ccode_vcs_rev 方法清单（3 条业务方法 + 4 条生命周期方法）

`code_vcs_rev.h` 只 **forward declare `class Ccode_vcs;`**（[rev.h:10](../../src/code/code_vcs_rev.h)），public 面按落盘顺序如下：

| # | 成员（签名） | 类型 | 来源/职责 |
| --- | --- | --- | --- |
| 1 | `Ccode_vcs_rev();` / `~Ccode_vcs_rev();` | 构造/析构 | ctor 调 `my_init()`，dtor 空实现（[rev.cpp:13-20](../../src/code/code_vcs_rev.cpp)） |
| 2 | `int my_init(void *p = nullptr);` / `size_t my_size() { return sizeof(Ccode_vcs_rev); }` | 生命周期 | name/alias 赋值（[rev.cpp:22-28](../../src/code/code_vcs_rev.cpp)）；`my_size` 内联（[rev.h:37](../../src/code/code_vcs_rev.h)） |
| 3 | `int cmd_rev_parse(std::vector<std::string> &args, Ccode_vcs &vcs);` | 命令体 | `rev-parse <rev>`；P136 `code_vcs.cpp:387-411` 的 25 行实体整体迁入（[rev.cpp:34-58](../../src/code/code_vcs_rev.cpp)） |
| 4 | `int cmd_log(std::vector<std::string> &args, Ccode_vcs &vcs);` | 转调 | `return vcs.commit.cmd_log(args, vcs);`（[rev.cpp:62-65](../../src/code/code_vcs_rev.cpp)） |
| 5 | `int cmd_rev_list(std::vector<std::string> &args, Ccode_vcs &vcs);` | 转调 | `return vcs.commit.cmd_rev_list(args, vcs);`（[rev.cpp:69-72](../../src/code/code_vcs_rev.cpp)） |

> **落盘锚点**：`code_vcs_rev.h` class 在 `:31`，ctor/dtor/my_init/my_size `:34-37`，3 条命令 `:39-41`，`missing behavior` 契约注释 `:26-30`；`code_vcs_rev.cpp` 文件头契约 `:6-9`，函数锚点见上表；guarded main `CODE_VCS_REV_TEST` `:76-89`（沿用包内 `//#define ... 0//1` 约定）。
> 计数口径：**3 条业务方法 + 4 条生命周期方法 = 7 条 public 成员**；头文件无私有方法、无字段。`Ccode_vcs &vcs` 参数与该 worker 的调用方式（从命令对象取 `cwd/repo_dir/refs/commit`）一致，与 P115–P136 的 `cmd_*(args, vcs)` 风格相同。

### 2.3 命令层薄委托（3 条，逐行落盘）

```cpp
//code_vcs.cpp —— P137 后（落盘原文；cmd_rev_parse 保留 2 行 P137 说明注释，此处省略）
int Ccode_vcs::cmd_rev_parse(std::vector<std::string> &args)
{
	return this->rev.cmd_rev_parse(args, *this);
}
int Ccode_vcs::cmd_log(std::vector<std::string> &args)
{
	return this->rev.cmd_log(args, *this);
}
int Ccode_vcs::cmd_rev_list(std::vector<std::string> &args)
{
	return this->rev.cmd_rev_list(args, *this);
}
```

**落盘锚点**：`cmd_rev_parse` [code_vcs.cpp:387-392](../../src/code/code_vcs.cpp)（含 2 行 P137 注释）、`cmd_log` [:835-838](../../src/code/code_vcs.cpp)、`cmd_rev_list` [:840-843](../../src/code/code_vcs.cpp)；成员 `Ccode_vcs_rev rev;` 在 [code_vcs.h:340](../../src/code/code_vcs.h)（commit 之后、merge 之前）；[code_vcs.h:308-313](../../src/code/code_vcs.h) 新增 P137 契约段，[:359](../../src/code/code_vcs.h)/[:364](../../src/code/code_vcs.h)/[:366](../../src/code/code_vcs.h) 的声明带 `(thin: Ccode_vcs_rev ...)` 注释；[code_vcs.h:11](../../src/code/code_vcs.h) 新增 include。

**为什么不删命令层入口**：`run()` 对三条命令的分派（[code_vcs.cpp:97](../../src/code/code_vcs.cpp)/[:102](../../src/code/code_vcs.cpp)/[:104](../../src/code/code_vcs.cpp)）零改动；`Ccode_vcs` 的 public 声明是插件/外部调用面，保留入口才能做到「调用点零改动、差分 0 差异」（与 P135 §2.3 同一理由）。

### 2.4 与 Ccode_vcs_commit 的职责边界/委托

`log`/`rev-list` 是本轮最需要说清的「重叠面」：rev worker **不拥有**历史遍历，只拥有入口。最终边界如下：

| 能力 | `Ccode_vcs_rev`（P137 新增） | `Ccode_vcs_commit`（P115，不变） | 说明 |
| --- | --- | --- | --- |
| `rev-parse` 参数检查/`trim`/仓库检查/输出 | ✅ 实体（25 行迁入） | — | P136 `code_vcs.cpp:387-411` 原样搬移，错误文本不变 |
| 名称→oid 语法 | 调 `vcs.refs.resolve_rev` | — | 语法仍归 refs worker（§2.5） |
| `log` 入口/转调 | ✅ 4 行转发 | ✅ `cmd_log` 实体 50 行 | 命令层 → rev → commit 两层委托 |
| `rev-list` 入口/转调 | ✅ 4 行转发 | ✅ `cmd_rev_list` 实体 86 行（含 `--max-count` 解析） | 同上 |
| commit payload 解析 | — | ✅ `parse_commit`（委托 odb） | rev 不碰 commit 语法 |
| 父链遍历 / merge base | — | ✅ `collect_ancestors`/`find_merge_base`（85 行） | merge/branch/remote 仍调 commit worker |
| 身份/时间（author/committer） | — | ✅ `read_ident` | `commit` 专用 |
| 错误文本/退出码 | 原样打印 | 原样打印 | 拆分不改任何一行文本 |

**调用链（最终代码）**：

```text
Ccode_vcs::cmd_rev_parse  →  rev.cmd_rev_parse   →  refs.resolve_rev（语法）
Ccode_vcs::cmd_log        →  rev.cmd_log         →  commit.cmd_log（第一父链 + 输出）
Ccode_vcs::cmd_rev_list   →  rev.cmd_rev_list    →  commit.cmd_rev_list（--max-count + 输出）
```

**为什么不让 rev worker 重写遍历**：① `log`/`rev-list` 的遍历与 `--max-count`/环检测/输出已由 P115 在 commit worker 内实现并被 6 条 smoke 断言覆盖；② 复制一份会形成两个真源（违反 AGENTS §10「单一实现」倾向）；③ 把 136 行遍历迁入 rev 再让 commit 转发，只是交换文件归属、对行数无净收益，且会破坏 commit worker 的自包含性。因此 P137 的取舍是「入口归 rev、算法留 commit」。

### 2.5 名称解析归属（仍在 refs worker）

`rev-parse` 的语法没有随命令体迁入 rev worker，仍是 [Ccode_vcs_refs::resolve_rev](../../src/code/code_vcs_refs.cpp)：

| 输入形态 | 行为（P136 = P137） |
| --- | --- |
| `HEAD`（attached/detached） | attached 读 `.code/HEAD` 的 `ref:` 再经 loose+packed 合并读值；detached 直接返回 64 hex |
| 完整 64 hex | `code_vcs_is_sha` 通过即返回（**不校验对象是否存在**） |
| `refs/...` 全名 | loose 优先、packed-refs 兜底 |
| 不含 `/` 的短名 | 仅按 `refs/heads/<name>` 解析（**不含 refs/tags 回退**） |
| 含 `/` 且非 `refs/` 前缀 | 失败 `unknown revision` |
| 其它 | 失败 `unknown revision: <rev>` |

**影响面**：`resolve_rev` 被 `cat-file`（[code_vcs.cpp:346](../../src/code/code_vcs.cpp)）与 `rev-parse`（[:404](../../src/code/code_vcs.cpp) 拆分前）共用，`resolve_commit` 被 `branch`/`tag`/`reset` 复用，`resolve_checkout_target` 被 checkout 复用；把它迁入 rev worker 会牵动 5 处命令，**不在零漂移轮范围**。P137 只在 rev worker 内调用同一解析器，保证 `rev-parse` 与 `cat-file` 的解析结果永远一致。

### 2.6 build 源列表 40 → 41

| 脚本 | P136 | P137 | 改动 |
| --- | --- | --- | --- |
| [build.ps1](../../ai/code-package/validation/build.ps1) | 40 源 | **41 源** | `$sources` 增加 `src\code\code_vcs_rev.cpp`，位于 `code_vcs_repo.cpp` 与 `code_vcs.cpp` 之间（[:58](../../ai/code-package/validation/build.ps1)） |
| [build_gen.ps1](../../ai/code-package/validation/build_gen.ps1) | 40 源 | **41 源** | 同一位置 +1（[:58](../../ai/code-package/validation/build_gen.ps1)） |

- 编译参数不变：`-std=c++11 -O1 -g0 -Wall -Wextra -Wno-unused-parameter`，`-DWINDOWS_OS=1 -DLINUX_OS=0`；验收仍是 **0 error / 0 warning**。
- 源数核对：数两份脚本 `$sources` 数组里的 `(Join-Path $root 'src\...)` 行 = **41**（P136 为 40）；新文件只进源列表，不新增 include 目录/链接项。
- `code_vcs_rev.cpp` 只 include `code_vcs_rev.h` 与 `code_vcs.h`（[rev.cpp:1-2](../../src/code/code_vcs_rev.cpp)），不引入新的传递依赖。

### 2.7 不变式（冻结面）

| 编号 | 不变式 | 违反后果 |
| --- | --- | --- |
| **I1** | 三条命令（`rev-parse`/`log`/`rev-list`）的 stdout 行、stderr 错误文本、退出码逐字节不变 | 617 条 smoke 中 8 条直接断言 + 大量夹具断言失败 |
| **I2** | `vcs help` **81 行**逐字节不变（rev 组 3 行仍在命令层） | help 冻结契约漂移 |
| **I3** | `run()` 分派、动作表、`vcs`=`BIT20`、`CODE_ACTION_COUNT` 零改动 | 冻结面漂移 |
| **I4** | `.code/` 布局、对象字节、oid、refs/reflog 字节全部不变（本轮不碰 odb/refs/commit 实现） | 数据格式漂移 |
| **I5** | `log`/`rev-list` 的遍历只有一份（commit worker），rev worker 只转调 | 两个真源/行为分叉 |
| **I6** | `rev-parse` 的解析语法只有一份（refs worker `resolve_rev`），rev worker 不复制 | 解析结果与 cat-file 分叉 |
| **I7** | rev worker 无状态：不新增字段/不新增 `sync_repo` 发布/不改 `my_init` 接线 | 仓库路径双真源 |

---

## 3. 行数预算

### 3.1 基线（P136 末实测）

- `src/code/code_vcs.cpp` **1,276 行**；`code_vcs.h` **394 行**；**28 个** vcs 文件 **20,776 行**；**13 个** worker；`run()` 33 条业务分派 + help。
- `vcs help` **81 行**；rev 组 3 行在 [code_vcs.cpp:147](../../src/code/code_vcs.cpp)/[:152](../../src/code/code_vcs.cpp)/[:158](../../src/code/code_vcs.cpp)。

### 3.2 迁出量测算（P136 行号）

| 函数 | P136 行号 | 行数 | 迁入 |
| --- | --- | --- | --- |
| `cmd_rev_parse`（实体） | `code_vcs.cpp:387-411` | 25 | rev worker，替换为 6 行薄委托（含 2 行注释） |
| `cmd_log`（命令层转调） | `code_vcs.cpp:853-856` | 4 | 改为 `rev.cmd_log`（4 行不变） |
| `cmd_rev_list`（命令层转调） | `code_vcs.cpp:858-861` | 4 | 改为 `rev.cmd_rev_list`（4 行不变） |
| **命令层净变化** | — | **25 → 6** | 理论 −19（实测 −18，另有 1 行注释/空行回填） |

> **不在迁出量内**：`log`/`rev-list` 遍历实体（`commit.cpp:344-480`，136 行）与 `collect_ancestors`/`find_merge_base`（85 行）保持原位；名称解析（`refs.cpp:540-583`，44 行）保持原位。这是 P137 行数收益有限的直接原因。

### 3.3 落盘结果（最终代码实测，2026-12-01 15:33）

| 项 | P136 | P137 落盘 | 变化 |
| --- | --- | --- | --- |
| `code_vcs.cpp` | 1,276 | **1,258** | **−18** |
| `code_vcs.h` | 394 | **402** | +8（include/成员/P137 契约注释/委托注释） |
| `code_vcs_rev.h` | — | **47** | 新增 |
| `code_vcs_rev.cpp` | — | **89** | 新增 |
| 新增合计 | — | **136** | 47 + 89 |
| vcs 文件数 / 总行数 | 28 / 20,776 | **30 / 20,902** | +2 文件 / **+126 行** |
| worker 数 | 13 | **14** | +1 |
| build / build_gen 源 | 40 | **41** | +1 |
| `vcs help` 行数 | 81 | **81** | 0 |
| smoke 断言 | 617 | **617**（目标不变） | 0 |

> **行数预算结论（如实）**：Lead 的 `<1,100` 目标**未达成**，实测 **1,258 行（+158）**。原因：该目标按 P115 拆分**前**的命令层规模估算；P115 已把 `log`/`rev-list` 136 行遍历实体移入 commit worker，本轮可迁的命令层实体只剩 `rev-parse` 25 行。按当前结构，即使把 `cat-file`（约 81 行）与 `hash-object`（约 59 行）再拆一个 worker，命令层也只能到约 1,118 行；继续到 1,100 以下必须再迁 `branch`/`tag`/`reflog` 等大命令体（§7 #6）。P137 选择**不扩范围**，以「零漂移 + 边界清晰」优先。

---

## 4. 使用示例（行为不变）

> **口径**：P136 共享 `code_cli.exe`（15:21 构建）在 `E:\github\iwant_tmp\p137doc` 临时仓库实测（2026-12-01 15:3x，固定 `VCS_AUTHOR_*`）；P137 拆分后必须逐字节一致（§5.2）。oid 为夹具值，格式/字段不变。

### 4.1 `rev-parse` 分支短名与完整 64 hex

```text
> code_cli.exe vcs rev-parse master     → vcs_rev=<64hex>    （短名按 refs/heads/master 解析）
> code_cli.exe vcs rev-parse HEAD       → vcs_rev=<64hex>    （attached HEAD 再解引用到分支）
> code_cli.exe vcs rev-parse <64hex>    → vcs_rev=<64hex>    （原样回显，不校验对象存在）
> code_cli.exe vcs rev-parse 0000…0000  → vcs_rev=0000…0000   exit=0：无存在性校验（限制）
```

### 4.2 `rev-parse` tag：全名可用、短名不可用

```text
> code_cli.exe vcs tag v1              → vcs_tag=ok name=v1 sha=<64hex>
> code_cli.exe vcs rev-parse refs/tags/v1 → vcs_rev=<64hex>            （轻量 tag → commit oid）
> code_cli.exe vcs tag v2 -m 'annotated'  → vcs_tag=ok name=v2 sha=<tag-object> object=<commit>
> code_cli.exe vcs rev-parse refs/tags/v2 → vcs_rev=<tag-object>        （不 peel，输出 tag 对象）
> code_cli.exe vcs rev-parse v1        → vcs_error: unknown revision: v1   exit=1（短 tag 名限制）
```

### 4.3 `rev-parse` 短 oid 不支持

```text
> code_cli.exe vcs rev-parse <前12位oid> → vcs_error: unknown revision: <12hex>   exit=1
```

### 4.4 `rev-list` 计数

```text
# 夹具：2 个 commit（c1 根、c2=HEAD）
> code_cli.exe vcs rev-list                → vcs_rev_list_line <c2> / <c1>；vcs_rev_list=ok commits=2
> code_cli.exe vcs rev-list --max-count 1  → vcs_rev_list_line <c2>；vcs_rev_list=ok commits=1
> code_cli.exe vcs rev-list --max-count 0  → vcs_rev_list=ok commits=0
```

### 4.5 `log`：多 commit 与 merge

```text
# 夹具：c1 → master-2；feat 分支 → feat-2；master merge feat（三路合并）
> code_cli.exe vcs merge feat -m 'merge feat'
vcs_merge=ok type=merge from=<master-2> to=<feat-2> commit=<merge-commit> files=3
> code_cli.exe vcs log
vcs_log sha=<merge-commit> tree=<tree> parents=2 author=doc <doc@example.com> date=1700000000 subject=merge feat
vcs_log sha=<master-2>     tree=<tree> parents=1 …
vcs_log sha=<c1>           tree=<tree> parents=0 …
vcs_log=ok commits=3                            ← 只走第一父：feat-2 不在列表里（限制）
```

### 4.6 错误面与 help（81 行不变）

```text
# 空仓库 / 非仓库 / 缺参
> code_cli.exe vcs rev-parse HEAD   → vcs_error: unknown revision: HEAD                    exit=1
> code_cli.exe vcs rev-parse HEAD   → vcs_error: not a repository (no .code directory from <cwd>)  exit=1
> code_cli.exe vcs rev-parse        → vcs_error: usage: rev-parse <rev>                   exit=1
# help rev 组 3 行（P137 后仍 81 行）
  rev-parse <rev>         resolve HEAD | refs/heads/<name> | <name>
  rev-list [--max-count N] walk first-parent commit history from HEAD
  log                     walk the commit history from HEAD
```

---

## 5. 验证

### 5.1 官方门禁（Lead 回填）

| 门禁 | P136 冻结值 | P137 目标 | 实测 |
| --- | --- | --- | --- |
| [build.ps1](../../ai/code-package/validation/build.ps1) | 40 源 0 error / 0 warning | **41 源 0 error / 0 warning** | 实现轮自测 **exit 0 / warnings=0 / errors=0**（真实脚本 `-Out code_cli_p137.exe`，未覆盖共享 exe）；共享位置 `<!-- LEAD: 复跑 -->` |
| [build_gen.ps1](../../ai/code-package/validation/build_gen.ps1) | 40 源 0 error / 0 warning | **41 源 0 error / 0 warning** | 实现轮自测 **exit 0 / warnings=0 / errors=0**（生成动作表变体）；共享位置 `<!-- LEAD: 复跑 -->` |
| [smoke.ps1](../../ai/code-package/validation/smoke.ps1) | **617/617** | **617/617 不变**（0 条新断言） | 实现轮临时包装指向真实 smoke.ps1：**pass=617 fail=0**（共享 `code_cli.exe` 未覆盖，时间戳仍 15:21:21）；共享位置 `<!-- LEAD: 复跑 -->` |
| 旧/新差分 | — | **≥120 命令步 0 差异** | 实现轮 `diff.ps1`：**139 命令步 diffs=0**（`E:\github\iwant_tmp\p137\diff_p137.log`） |
| [roundtrip.ps1](../../ai/code-package/validation/roundtrip.ps1) | `roundtrip=ok steps=7` | 不变 | `<!-- LEAD: 回填 -->` |
| [vcs_oracle.ps1](../../ai/code-package/validation/vcs_oracle.ps1) | ok | 不变（拆分不碰对象字节） | `<!-- LEAD: 回填 -->` |
| `action_diff.py` | 20/20/20 | 不变（动作表零改动） | `<!-- LEAD: 回填 -->` |
| capability | 35/35/0/0 | **35/35/0/0**（note 追加，条目数不变） | 本文 §5.4 实测 |
| Linux 分支 | 0 error / 0 warning | 改动 TU 编译 0 warning | 实现轮 **15 个 `code_vcs*.cpp` 0 error / 0 warning**（`x86_64-linux-musl -DWINDOWS_OS=0 -DLINUX_OS=1`，含新文件与 `code_vcs.cpp`）；`<!-- LEAD: 官方复跑 -->` |

### 5.2 旧/新差分：≥120 命令步 0 差异（要求）

**方法**（沿用 P120/P135 的强冻结口径）：

1. 保留 P136 构建的 `code_cli.exe` 为 `code_cli_old.exe`（隔离副本，不覆盖共享 `code_cli.exe`）；用 P137 源构建新 exe，在 `E:\github\iwant_tmp\p137doc`（C: 盘紧张，不用 `%TEMP%`）建两套**固定绝对路径**夹具，跑同一命令序列（**≥120 步**）；
2. 每步收集 stdout、stderr、退出码、新生成 64-hex oid 与 `.code/` 文件字节，逐字节 diff，判据是**完全一致**（differences=0）；旧 exe 连跑两次做确定性自检；
3. 序列必须覆盖三条改动命令：`rev-parse`（HEAD/分支/完整 oid/tag 全名/未知 rev/缺参）、`log`（1/2 commit、merge 后 parents=2、空仓库）、`rev-list`（默认、`--max-count 0/1/N`、非法值）；另加 `commit`/`merge`/`branch`/`tag`/`checkout`/`status`/`diff`/`pack` 等夹具生成步与 help 步（预期同样 0 差异）。

**实现轮实测（E:\github\iwant_tmp\p137）**：`diff.ps1` 用旧/新 exe 同路径快照-恢复对拍，**139 命令步 0 差异**（`[diff] steps=139 diffs=0`），覆盖 `rev-parse` 分支/tag 全名/短 oid/大小写/packed-refs/detached/unborn/无仓库；`rev-list` 0/1/2/3/5/100、`--max-count` 两种写法/非法值/巨值/重复；`log` 多 commit/merge 双父/错误路径。旧/新 exe 均为隔离构建，共享 `code_cli.exe` 未覆盖（`<!-- LEAD: 共享位置复跑 139 步并补 help 步 -->`）。覆盖边界：命令序列级，不含并发/崩溃窗口/Linux 运行。

### 5.3 既有 smoke 断言（与本轮直接相关的冻结面）

| `Check` 标签 | 行号 | 断言要点 |
| --- | --- | --- |
| `vcs rev-parse unborn` | [smoke.ps1:1272](../../ai/code-package/validation/smoke.ps1) | 非 0 + `vcs_error: unknown revision: HEAD` |
| `vcs rev-parse head` | [:1276](../../ai/code-package/validation/smoke.ps1) | 手写 `refs/heads/master` 后 `vcs_rev=<sha>` |
| `vcs rev-parse commit` | [:1300](../../ai/code-package/validation/smoke.ps1) | commit 后 `vcs_rev=<commit-sha>` |
| `vcs log commits=1` | [:1302](../../ai/code-package/validation/smoke.ps1) | `vcs_log=ok commits=1` + `subject=smoke first` |
| `vcs rev-list` | [:1329](../../ai/code-package/validation/smoke.ps1) | `vcs_rev_list=ok commits=1` |
| `vcs rev-list max-count` | [:1331](../../ai/code-package/validation/smoke.ps1) | `--max-count 0` → `commits=0` |
| `vcs merge parents` | [:1380](../../ai/code-package/validation/smoke.ps1) | `vcs_log=ok commits=3` + `parents=2` |
| `vcs merge continue parents` | [:1460](../../ai/code-package/validation/smoke.ps1) | 冲突解决后 `parents=2` + `commits=3` |

- 另有 **13 处** `rev-parse HEAD` 作为夹具读取当前 oid（[smoke.ps1:1509](../../ai/code-package/validation/smoke.ps1)、[:1530](../../ai/code-package/validation/smoke.ps1)、[:1556](../../ai/code-package/validation/smoke.ps1)、[:1569](../../ai/code-package/validation/smoke.ps1)、[:1584](../../ai/code-package/validation/smoke.ps1)、[:1587](../../ai/code-package/validation/smoke.ps1)、[:1614](../../ai/code-package/validation/smoke.ps1)、[:1659](../../ai/code-package/validation/smoke.ps1)、[:1674](../../ai/code-package/validation/smoke.ps1)、[:1763](../../ai/code-package/validation/smoke.ps1)、[:1785](../../ai/code-package/validation/smoke.ps1)、[:1791](../../ai/code-package/validation/smoke.ps1)、[:1857](../../ai/code-package/validation/smoke.ps1)），三条命令被 600 余条断言间接覆盖。
- 本轮**不新增** `Check`（拆分轮不加断言，理由同 P120/P135：输出逐字节冻结，旧断言本身即证据）。

### 5.4 文档轮实测（2026-12-01）

- **最终代码只读核对（15:33–15:43 落盘后）**：[code_vcs_rev.h](../../src/code/code_vcs_rev.h) **47 行** / [code_vcs_rev.cpp](../../src/code/code_vcs_rev.cpp) **89 行**；`code_vcs.cpp` **1,276 → 1,258**（−18）、`code_vcs.h` **394 → 402**（+8）；30 个 vcs 文件 **20,902 行**（+126）；3 条薄委托锚点见 §2.3；`Ccode_vcs_rev rev;` 位于 [code_vcs.h:340](../../src/code/code_vcs.h)；build/build_gen 各 **41 源**（§2.6）；`vcs help` **81 行**（源内 printf 计数 81，[code_vcs.cpp:138-222](../../src/code/code_vcs.cpp)）；smoke 文件 **617 条 Check**（[smoke.ps1](../../ai/code-package/validation/smoke.ps1)）；实现轮自测见 §5.1/§5.2（139 步 0 差异、41 源 0 warning、Linux 15 TU 0 warning，日志 `E:\github\iwant_tmp\p137\`）。
- **capability.json**：`vcs-object-store` 的 `note` 末尾追加 `; P137 rev worker`，条目 **35 不变**；`python -c "import json; json.load(...)"` 通过；`python ai\code-package\tools\capability_check.py` → **`capability=ok total=35 supported=35 partial=0 planned=0`**（§5.4 实测）。
- **doc_links**：`python ai\code-package\tools\doc_links_check.py` → **`doc_links=ok files=139 links=3183`**（本文写出后实测，无 broken；Lead 集成后复跑）。
- **README**：索引新增 `134` 行、文档计数 `01`–`133` → `01`–`134`（[README.md:2](../../doc/code-database/README.md)、[:101](../../doc/code-database/README.md)）。
- **未做**：未改任何 `src/`（只读核对）、未覆盖共享 `code_cli.exe`、未执行 git。

### 5.5 待 Lead 回填清单

1. 共享位置官方 `build.ps1` / `build_gen.ps1` 复跑（**41 源 0 error / 0 warning**，实现轮已自测）；共享位置官方 `smoke.ps1` 复跑（**pass=617 fail=0**，本轮 0 条新断言）；
2. 旧/新差分已由实现轮跑 **139 命令步 0 差异**；Lead 可用共享位置复跑并补 help 步（判据不变：≥120 步 0 差异）；
3. `roundtrip.ps1`（`steps=7`）、`vcs_oracle.ps1`、`action_diff`（20/20/20）、`doc_links_check.py` 与 capability 集成后复查；
4. README（已更新索引 134 与 01–134）/ DEVELOPER-GUIDE / AGENTS §5 / 104/131 的下一轮建议统一回填；commit 信息（一行英文 ≤72 字符）与 tag（`code-package-p137`，是否推送由 Lead/用户决定）。

---

## 6. 限制（如实，按最终代码核对）

1. **零漂移，无新解析能力**：轻量 tag 短名（`v1`）、12 位短 oid 仍不可解析，均报 `vcs_error: unknown revision: <rev>` + exit 1；`^`/`~`/range 不支持；annotated tag 经 `refs/tags/<name>` 解析后输出 **tag 对象 oid**，不 peel；完整 64 hex **不做对象存在性校验**（全零 oid 也返回 0）。这些与 P136 完全一致，P137 未改；补齐需行为增量轮 + 新 smoke 断言（§7 #5）。
2. **log/rev-list 遍历仍在 commit worker（重叠面）**：rev worker 只做 4 行转调，`cmd_log` 50 行 / `cmd_rev_list` 86 行、`--max-count` 解析、环检测、`vcs_log=`/`vcs_rev_list=` 输出全部留在 `Ccode_vcs_commit`；`collect_ancestors`/`find_merge_base` 仍被 merge/branch/remote 直接调用。因此「rev worker 拥有 revision 历史」只在入口层成立，算法层没有迁移。
3. **名称解析仍在 refs worker**：`Ccode_vcs_refs::resolve_rev`（44 行）未迁；`cat-file`（[code_vcs.cpp:346](../../src/code/code_vcs.cpp)）与 `rev-parse` 共用同一解析器，`branch`/`tag`/`reset` 用 `resolve_commit`、checkout 用 `resolve_checkout_target`；把解析迁入 rev 会牵动 5 处命令，非零漂移轮范围。
4. **help 与输出未迁**：`cmd_help` 81 行 `printf` 仍在命令层（rev 组 3 行未动）；`vcs_rev=` 行在 rev worker 内打印、`vcs_log`/`vcs_rev_list` 行在 commit worker 内打印——「命令体搬移、输出随体」策略换来逐字节冻结，但输出文本仍分散在 worker。
5. **行数目标 <1,100 未达成**：实测 **1,258**（+158）。根因见 §3.3：P115 已把 136 行 log/rev-list 遍历移入 commit worker，本轮可迁实体只剩 25 行；继续下降需拆 `cat-file`/`hash-object`/`branch`/`tag`/`reflog` 等（§7 #6）。
6. **rev worker 无状态但依赖命令对象**：它不持字段/指针，方法以 `Ccode_vcs &vcs` 参数取 `cwd/repo_dir/refs/commit`，因此 **不自包含、不能独立库化**；`my_init`/`sync_repo` 未新增发布点（这是优点也是限制：后续若 rev 需要缓存状态，必须重新设计发布）。
7. **build 源列表仍双份维护，差分/单测未固化**：`build.ps1`/`build_gen.ps1` 各自 41 源，`sources.ps1` 仍未落地；≥120 步差分仍靠实现轮/Lead 自建夹具，未固化为 `ai/code-package/validation/vcs_split_diff.ps1`；`CODE_VCS_REV_TEST` guarded main 只有 `WHERE_I` 占位，无 worker 级单测。
8. **平台/并发边界与 doc 同步范围**：Windows 实测、Linux 只编译；长路径/UNC/非 ACP 字符限制沿 AGENTS §8；差分覆盖命令序列级，不覆盖并发、崩溃窗口、Linux 运行。本文只改 README 索引/计数、capability note 与本文；DEVELOPER-GUIDE、AGENTS §5、104 §7、131 §4 的下一轮建议由 Lead 集成回填。

---

## 7. P138 建议

1. **git index stat 回写（最高价值/连续性）**：P135 §7 #1、P136 §6 #1 连续两轮列出。当前 `.code/index` 是文本 L1，`add` 每次重扫工作区，`status` 无 stat cache；下一步做 DIRC v2 写侧 + stat cache（mtime/size/ino）+ `add` 增量刷新 + `status` 走缓存，直接降低大仓库 `add/status/commit` 的 O(工作区) 扫描。落点建议：`Ccode_vcs_index` 扩写侧（新增 `save_index_v2`/`refresh`），或按 P120 §4 再拆 index 写 worker。
2. **submodule/gitlink 起步**：index 160000 模式 + 嵌套 `.code`/`.git` 发现（扩展 P135 的 `find_index_repo`）；P134 矩阵列为 P2。P135 已把仓库发现收口进 repo worker，边际成本最低的下一块。
3. **SHA-1 全链路**：当前对象库固定 SHA-256（[code_vcs_pack.h](../../src/code/code_vcs_pack.h) 注释明示与 git 差异），互操作靠 `import-git`/`export-git` 翻译；建议评估 `--object-format=sha1` 仓库的原生读写（loose/pack 双格式）或至少 sha1 原生仓库的 clone/fetch/push 方案，避免每次互操作全量翻译。
4. **help 数据驱动**：把 `cmd_help` 的 81 行 `printf` 迁到 `help_text.kdb` 模式（P74/P75 已有 `help_text.kdb` + `help_text_check.py` 先例），vcs 子命令帮助按 topic 数据化；迁移时保持逐字节一致（81 行），smoke 用前缀匹配已兼容。
5. **rev 解析能力补齐（行为增量轮）**：tag 短名回退（`refs/tags/<name>`，annotated tag 是否 peel 需定义）、唯一短 oid 前缀（4–63 hex，歧义错误文本、objects 目录扫描成本）、`^`/`~`、`rev-list --count/--all`、`log` 的 merge 全父/日期序。**必须新 smoke 断言 + 差分口径更新**，不能再按「零漂移」处理；届时 rev worker 才真正拥有解析入口（把 `resolve_rev` 从 refs 迁入或委托）。
6. **命令层继续收口 → 1,100 以下**：优先拆 `cat-file`（约 81 行）/`hash-object`（约 59 行）为 `Ccode_vcs_obj`（对象读写命令组），再到 1,118；若目标更激进，再拆 `branch`/`tag`/`reflog` 大命令体（`Ccode_vcs_branch`/`Ccode_vcs_reflog`），但每轮必须保持输出冻结。
7. **工程化 + P136 遗留（可选）**：`build.ps1`/`build_gen.ps1` 的重复源列表抽 `sources.ps1`；把旧/新差分固化为 `vcs_split_diff.ps1`（旧 exe 缺失时 skipped）并纳入 `tools_check`；给 rev worker 加 `CODE_VCS_REV_TEST` 单测。可选：`push` 增量折叠（跳过远端 pack 已有对象，消除每次 push 全量 loose 写删）、`reflog expire`、远端锁/CAS。

---

## 8. 版本

| 项 | 值 |
| --- | --- |
| 轮次 | **P137**（`Ccode_vcs_rev` worker 拆分：rev-parse 实体迁入、log/rev-list 以一层转调收口；命令层 3 条一行薄委托；输出/help/退出码/`.code` 字节全冻结；build 40→41；`code_vcs.cpp` 1,276→**1,258**，目标 <1,100 未达成（+158，原因见 §3.3）） |
| 实现提交 | `<!-- LEAD: 回填 commit（一行英文 ≤72 字符；实现轮未提交） -->` |
| tag | `<!-- LEAD: code-package-p137（是否推送由 Lead/用户决定） -->` |
| 修改（实现，写域外） | 新增 [code_vcs_rev.h](../../src/code/code_vcs_rev.h) **47 行** / [code_vcs_rev.cpp](../../src/code/code_vcs_rev.cpp) **89 行**（136 行）；[code_vcs.cpp](../../src/code/code_vcs.cpp) **1,276 → 1,258**（−18）；[code_vcs.h](../../src/code/code_vcs.h) **394 → 402**（+8）；[build.ps1](../../ai/code-package/validation/build.ps1)/[build_gen.ps1](../../ai/code-package/validation/build_gen.ps1)（40→41 源）；30 个 vcs 文件 20,776 → **20,902** 行（+126） |
| 实现轮验证 | `diff.ps1` **139 命令步 diffs=0**；`smoke` **617/0**（临时包装，共享 exe 未覆盖）；build/build_gen **0 warning / 0 error（41 源）**；Linux 15 个 `code_vcs*.cpp` **0 warning**（日志 `E:\github\iwant_tmp\p137\`） |
| 修改（本文写域） | [capability.json](../../ai/code-package/validation/capability.json)：`vcs-object-store` note 追加 `; P137 rev worker`（条目 **35 不变**）；[README.md](../../doc/code-database/README.md)：索引加本文、计数 01–134；新增本文 `doc/code-database/134-p137-rev-worker.md` |
| capability_check | **`capability=ok total=35 supported=35 partial=0 planned=0`**（本文档轮实测，2026-12-01） |
| doc_links_check | **`doc_links=ok files=139 links=3183`**（本文写出后实测，无 broken；Lead 集成后复跑） |
| build / build_gen | 实现轮 **exit 0 / warnings=0 / errors=0（41 源，-Out 隔离 exe）**；共享位置 `<!-- LEAD: 复跑 -->` |
| smoke | 实现轮 **pass=617 fail=0**（临时包装指向真实 smoke.ps1，共享 exe 未覆盖）；共享位置 `<!-- LEAD: 复跑 -->` |
| 旧/新差分 | 实现轮 **139 命令步 0 差异**（`diff.ps1`，日志 `E:\github\iwant_tmp\p137\diff_p137.log`）；`<!-- LEAD: 共享位置复跑 -->` |
| roundtrip / oracle / action_diff | `<!-- LEAD: 回填 -->` |
| Linux 分支 / 平台 | 实现轮 **15 个 `code_vcs*.cpp` 0 error / 0 warning**（`x86_64-linux-musl`）；Windows 实测、C++11、Zig clang 构建（AGENTS §5）；`<!-- LEAD: 官方复跑 -->` |

---

## 附录 A：P137 契约速查

| 面 | 契约 |
| --- | --- |
| 新类 | `Ccode_vcs_rev`（派生 `Object`，**无状态**；不实现 `deal_cmd`、不进动作表） |
| 新文件 | [src/code/code_vcs_rev.h](../../src/code/code_vcs_rev.h)（**47 行**）+ [code_vcs_rev.cpp](../../src/code/code_vcs_rev.cpp)（**89 行**）= 136 行；build 第 41 个源，位于 repo 与 `code_vcs.cpp` 之间 |
| 迁入/转调 | `cmd_rev_parse` 实体（P136 `code_vcs.cpp:387-411`，25 行）迁入；`cmd_log`/`cmd_rev_list` 各 4 行 → `vcs.commit.cmd_log/cmd_rev_list`（遍历实体留在 commit worker） |
| 命令层 | 3 条一行式薄委托（`code_vcs.cpp:387-392` / `:835-838` / `:840-843`）；`run()`/help/`my_init`/`sync_repo` 零改动 |
| 解析 | 仍为 `Ccode_vcs_refs::resolve_rev`；HEAD/refs/heads|tags 全名/分支短名/完整 64hex；**无** tag 短名/短 oid/peel/`^~`；完整 hex 不校验存在 |
| 输出 | 零新增/零改动（`vcs_rev=`/`vcs_log=`/`vcs_rev_list=`/`vcs_error:`/退出码）；`vcs help` **81 行** |
| 文件格式/动作 | `.code/` 布局、对象字节、oid、refs/reflog 字节全部冻结（本轮不碰 odb/refs/commit 实现）；`vcs`=`BIT20`，动作表/`CODE_ACTION_COUNT`/`deal_cmd` 零改动 |
| 构建 | build/build_gen 各 40 → 41 源；验收 0 error / 0 warning |
| 回归 | smoke **617/617 不变**；旧/新差分 **139 步 0 差异**（≥120 步要求；实现轮 `diff.ps1`） |
| 规模 | `code_vcs.cpp` 1,276→**1,258**；`code_vcs.h` 394→**402**；30 vcs 文件 **20,902** 行；worker 14；目标 <1,100 未达成（+158） |
| capability | 条目 35 不变；`vcs-object-store` note 追加 `; P137 rev worker` |

## 附录 B：迁移对照（P136 行号 → P137 归属）

| P136 位置（`code_vcs.cpp`） | P137 归属（落盘锚点） | 命令层保留（落盘锚点） |
| --- | --- | --- |
| `cmd_rev_parse` 实体 `:387-411`（25 行） | `Ccode_vcs_rev::cmd_rev_parse`（[rev.cpp:34-58](../../src/code/code_vcs_rev.cpp)） | 一行委托 + 2 行注释 `code_vcs.cpp:387-392` |
| `cmd_log` 转调 `:853-856` | `Ccode_vcs_rev::cmd_log`（[rev.cpp:62-65](../../src/code/code_vcs_rev.cpp)）→ `Ccode_vcs_commit::cmd_log`（commit.cpp:344-393，不变） | 一行委托 `code_vcs.cpp:835-838` |
| `cmd_rev_list` 转调 `:858-861` | `Ccode_vcs_rev::cmd_rev_list`（[rev.cpp:69-72](../../src/code/code_vcs_rev.cpp)）→ `Ccode_vcs_commit::cmd_rev_list`（commit.cpp:395-480，不变） | 一行委托 `code_vcs.cpp:840-843` |
| `resolve_rev` 调用 `:404` | 仍在 rev worker 内调用 `vcs.refs.resolve_rev`（[rev.cpp:51](../../src/code/code_vcs_rev.cpp)），语法归 refs worker（refs.cpp:540-583，不变） | — |
| `run()` 分派 `:97/:102/:104` | 命令层不动（分派到同名 `cmd_*`） | 是 |
| `cmd_help` rev 组 3 行 `:147/:152/:158`、`my_init` `:19-53`、`sync_repo` `:67-70` | 命令层不动（`vcs help` 81 行冻结；rev worker 无状态，无发布点） | 是 |
| `Ccode_vcs_commit::collect_ancestors/find_merge_base/parse_commit/read_ident`（commit.cpp） | 不动（merge/branch/remote 仍直接调用） | — |
