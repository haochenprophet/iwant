# 135 — P138：Ccode_vcs_object worker 拆分

> **轮次**：P138（goal 第 33 轮）｜**写域**：本文、capability note、README 索引｜**状态**：**严格零漂移结构拆分**——把 `hash-object`/`cat-file`/`write-tree` 三条对象读写命令体从命令层收进 `Ccode_vcs_object`（第 15 个 vcs worker），输出/退出码/help/`.code` 字节全部冻结，**不新增任何解析或命令能力**。
> **依据**：P137 的下一轮建议 [134 §7 #6](134-p137-rev-worker.md)（`cat-file`/`hash-object` 再拆一个对象 worker 让命令层靠近 1,100 行）、P107 的 worker 目标 [104 §5.2](104-p107-code-folder-audit.md)、P120 的 worker 拆分先例 [117](117-p120-status-diff-workers.md)。
> **口径**：§1 的「P137 末现状」是 **2026-12-01 15:43 P137 最终代码**的只读实测；§2/§3.3 的 P138 快照是 **object-worker 落盘后最终代码**的只读核对（`code_vcs.cpp` **1,102** / `code_vcs.h` **413** / `code_vcs_object.h` **55** / `code_vcs_object.cpp` **226**；`vcs help` 仍 **81** 行）；§4 示例是 P137 共享 `code_cli.exe` 的实测行为，P138 拆分后必须逐字节一致；官方门禁数字由 Lead 回填（`<!-- LEAD: ... -->`）。

## 0. 结论摘要

1. **P138 = 把「对象读写的三条命令体」从命令层收进独立 worker**：新增 `Ccode_vcs_object`（[code_vcs_object.h](../../src/code/code_vcs_object.h) / [code_vcs_object.cpp](../../src/code/code_vcs_object.cpp)），命令对象保留 **3 条一行式薄委托**（`cmd_hash_object`/`cmd_cat_file`/`cmd_write_tree`），`run()` 分派、help、输出、退出码、`.code` 字节全部不变。
2. **迁出量是纯粹的「整段搬移」**：`hash-object` **59 行**、`cat-file` **81 行**、`write-tree` **19 行** = **159 行实体**，全部原样迁入对象 worker；命令层顶部仅供 `cat-file -p` 使用的 **11 行 OS include 块**（`windows.h`/`fcntl.h`/`io.h`/`dirent.h`/`unistd.h` 等）随迁删除，`code_vcs.cpp` 净减 **156 行**。
3. **调用链（最终代码）**：`Ccode_vcs::cmd_hash_object → object.cmd_hash_object`、`cmd_cat_file → object.cmd_cat_file`、`cmd_write_tree → object.cmd_write_tree`；对象 worker 用 `Ccode_vcs &vcs` 取 `vcs.odb`/`vcs.refs`/`vcs.tree`/`vcs.cwd`，**不复制**任何 odb/refs/tree 实现。
4. **零行为漂移**：`vcs_hash=`/`vcs_type=`/`vcs_cat=`/`vcs_write_tree=` 行、`vcs_error:` 文本、退出码、`cat-file -p` 的二进制 payload 字节全部冻结；`vcs help` **81 行**不变；`smoke` **617 条断言**不变（本轮 0 条新断言）。
5. **规模**：`code_vcs.cpp` **1,258 → 1,102**（−156）；`code_vcs.h` **402 → 413**（+11）；新增 [code_vcs_object.h](../../src/code/code_vcs_object.h) **55 行** + [code_vcs_object.cpp](../../src/code/code_vcs_object.cpp) **226 行** = **281 行**；32 个 vcs 文件 **20,902 → 21,038 行**（+136）；worker **14 → 15**；build/build_gen 源列表 **41 → 42**。
6. **行数目标 <1,050 未达成（如实）**：实测 **1,102**（超 **52** 行）。根因是「只迁 3 条对象命令」的契约上限：迁出 159 行实体 + 11 行 OS include、回填 14 行委托/注释后净 −156；只迁这三条命令时命令层极限就在 **约 1,102 行**。继续下降必须再拆 `add`/`branch`/`tag`/`reflog`/`reset`/`pack-refs` 等命令体（§7 #6）。
7. **依赖方向不变**：对象 worker **无状态**——不持 `cwd/repo_root/repo_dir` 字段、不持 sibling 指针，因此 [code_vcs.cpp:7-41](../../src/code/code_vcs.cpp) 的 `my_init` 接线清单与 [:55-58](../../src/code/code_vcs.cpp) 的 `sync_repo` 发布清单都**不需要改**（与 P137 rev worker 同风格，区别于 P135 repo worker 的字段镜像）。
8. **pack 回退归属 odb**：`cat-file` 只调 `vcs.odb.read_object(sha, blob)`（[code_vcs_odb.cpp:1047-1068](../../src/code/code_vcs_odb.cpp)），loose 优先、P121 `objects.pack` 回退仍在 odb 内部；对象 worker 不直接碰 pack 容器，也不新增自己的对象读取路径。
9. **限制（先写）**：help 与全部输出行未迁；三个对象命令仍是 git 子集（无 `--stdin`/`--batch`/`-s`/`-e`、无过滤/CRLF 转换）；`add`/`branch`/`tag`/`reflog`/`reset`/`pack-refs` 仍在命令层；对象 worker 不自包含；build 源列表仍双份维护；差分/单测未固化。
10. **P139 建议**：index stat 回写（DIRC v2 写侧/refresh）、submodule/gitlink 起步、SHA-1 全链路；另建议对象命令行为增量轮（`cat-file -s/-e`、`hash-object --stdin`、短 oid）、help 数据驱动、命令层继续收口。

## 1. 背景

### 1.1 P137 之后的规模（只读基线）

| 面 | P137 末现状 | 证据 |
| --- | --- | --- |
| 文件/行数 | `src/code` 下 **30 个** vcs 文件 **20,902 行**；`code_vcs.cpp` **1,258**、`code_vcs.h` **402** | 本文实测（2026-12-01 15:43 最终代码，`.h/.cpp` 逐文件按行计数求和） |
| worker | **14 个值成员**：`repo`/`odb`/`refs`/`index`/`tree`/`commit`/`rev`/`merge`/`remote`/`gc`/`status`/`diff`/`pack`/`gitpack` | [code_vcs.h:334-347](../../src/code/code_vcs.h)（P137 快照；P138 后 15 个在 `:344-357`） |
| 分派 | `run()` **33 条业务子命令 + help 别名**（`help`/`-h`/`--help`/`/?`） | [code_vcs.cpp:72-137](../../src/code/code_vcs.cpp)（P137 快照；P138 后 `:60-125`） |
| help | `vcs help` **81 行**（对象组 4 行：hash-object/cat-file×2/write-tree） | [code_vcs.cpp:138-225](../../src/code/code_vcs.cpp)（P137 快照；P138 后 `:126-213`） |
| 门禁 | build 41 源 **0 error / 0 warning**、smoke **617/617** | [134](134-p137-rev-worker.md) §5 |

> P138 落盘后：**32 个** vcs 文件 / **21,038 行**、**15 个** worker（`object` 在 [code_vcs.h:351](../../src/code/code_vcs.h)）、`code_vcs.cpp` **1,102** / `code_vcs.h` **413**（§3.3）。

### 1.2 混编现状：对象读写仍全在命令层

P111 起对象字节/oid 的**实现**在 `Ccode_vcs_odb`，`write-tree` 的**建树实体**在 P115 的 `Ccode_vcs_tree`，名称**解析**在 `Ccode_vcs_refs`；但三条对象**命令体**（参数解析 + 仓库守卫 + 输出）一直留在 `Ccode_vcs`。本轮要收口的就是这三段命令层入口：

| # | 职责 | P137 位置 | 行数 | 现状 |
| --- | --- | --- | --- | --- |
| 1 | `hash-object [-w] <file>` 参数解析、整文件 blob 构建/hash、`-w` 入库、`vcs_hash=` | `Ccode_vcs::cmd_hash_object` [code_vcs.cpp:245-303](../../src/code/code_vcs.cpp) | 59 | 命令层实体（本轮迁入 object worker） |
| 2 | `cat-file -t|-p <rev>` 参数解析、名称解析、对象读取、类型/payload 输出 | `Ccode_vcs::cmd_cat_file` [code_vcs.cpp:305-385](../../src/code/code_vcs.cpp) | 81 | 命令层实体（本轮迁入；含 `-p` 的 Windows 二进制 stdout + `<fcntl.h>`/`<io.h>`） |
| 3 | `write-tree` 参数检查、仓库守卫、`write_index_tree` 调用、`vcs_write_tree=` | `Ccode_vcs::cmd_write_tree` [code_vcs.cpp:454-472](../../src/code/code_vcs.cpp) | 19 | 命令层实体（本轮迁入） |
| 4 | blob 构建/hash/存储 | `Ccode_vcs_odb::read_file/build_blob/hash_blob/store_object` [code_vcs_odb.cpp:824](../../src/code/code_vcs_odb.cpp)/[:902](../../src/code/code_vcs_odb.cpp)/[:907](../../src/code/code_vcs_odb.cpp)/[:993](../../src/code/code_vcs_odb.cpp) | — | 保持 odb worker（不迁） |
| 5 | 对象读取 + pack 回退 | `Ccode_vcs_odb::read_object` [code_vcs_odb.cpp:1047-1068](../../src/code/code_vcs_odb.cpp) | 22 | 保持 odb worker（loose 优先、pack 回退） |
| 6 | 名称→oid 语法 | `Ccode_vcs_refs::resolve_rev` [code_vcs_refs.cpp:540-583](../../src/code/code_vcs_refs.cpp) | 44 | 保持 refs worker；`cat-file` 调用它 |
| 7 | index → tree 对象 | `Ccode_vcs_tree::write_index_tree` [code_vcs_tree.h:86](../../src/code/code_vcs_tree.h) | — | 保持 tree worker |

**结论**：`Ccode_vcs_object` 能独立拥有的是 #1–#3（三段命令体，含 `cat-file -p` 的平台细节），#4–#7 继续由 odb/refs/tree 实现；`read-tree`/`ls-files`（repo，P135）、`rev-parse`/`log`/`rev-list`（rev/commit，P137）、pack 组（P121+）此前已拆走，命令层只剩本轮三条对象命令。这是「对象命令入口层 worker」，不是「对象存储算法 worker」，也是本轮行数收益 156 行的来源。

### 1.3 为什么现在做

1. **连续两轮的下一轮建议**：P136 §6 #1 与 P137 §7 #6 连续把「对象命令继续收口」列为命令层下降的主要手段（`cat-file` 约 81 行、`hash-object` 约 59 行）；P107 的 worker 目标里 `Ccode_vcs_object` 本来就是规划项。
2. **边界天然稳定**：三条命令在命令层各只有 1 个调用点（`run()` 分派），把函数体搬走 + 命令层留同名一行委托，**全部调用点零改动**，这是差分能做到 0 差异的结构前提（与 P135/P137 相同）。
3. **为对象行为增量轮铺路**：`cat-file -s/-e`、`hash-object --stdin`、短 oid 唯一前缀、`--batch-check` 等能力都需要一个独立对象命令入口；P138 先把入口抽出，P139 起才能在独立文件里加能力而不动命令层。

### 1.4 本轮范围与非目标

| 做（P138，契约） | 不做（P139+，见 §5/§7） |
| --- | --- |
| 新增 `Ccode_vcs_object`（第 15 个 worker）与 `code_vcs_object.{h,cpp}` | 新增对象命令能力：`-s`/`-e`/`--batch`/`--stdin`/短 oid/过滤器 |
| 迁入三条命令实体；命令层 3 条一行式薄委托 | 把 odb/refs/tree 的实现或 pack 容器再迁出（会形成双份/空壳） |
| 命令层 OS include 块随 `_setmode` 迁出并删除 | help 迁出/数据驱动（`vcs help` 81 行冻结） |
| build/build_gen 源列表 41 → 42 | `add`/`branch`/`tag`/`reflog`/`reset`/`pack-refs` 继续拆 worker |
| 输出/退出码/help/`.code` 字节全部冻结；旧/新差分 ≥120 步 0 差异 | smoke 新增断言（拆分轮 0 条，沿用 617） |
| 本文 + capability note（条目 35 不变）+ README 索引 01–135 | README 其它计数/DEVELOPER-GUIDE/AGENTS §5/104/131 等写域外文档（Lead 集成回填） |

## 2. 设计

### 2.1 文件布局与类图（P138 落盘后）

```text
src/code/
  code_vcs.h/.cpp        命令层（413 / 1,102 行）：run/help + 剩余命令体 + 3 条对象薄委托
  code_vcs_object.h/.cpp 新增（build 第 42 源，rev 与 code_vcs 之间）：Ccode_vcs_object（55/226 行）
                         = hash-object/cat-file/write-tree 实体迁入；**无状态**
  code_vcs_rev.h/.cpp    P137（不变：rev-parse 实体 + log/rev-list 入口转调）
  code_vcs_odb.h/.cpp    对象字节/oid/loose 文件 + P121 pack 回退（不变）
  code_vcs_refs.h/.cpp   refs/HEAD/reflog + resolve_rev（不变）
  code_vcs_tree.h/.cpp   tree 对象 + index/工作区（write_index_tree 不变）
  repo/index/commit/merge/remote/gc/status/diff/pack/gitpack   P111–P137，本轮不动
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
 │    ├─ 值成员 Ccode_vcs_rev       rev;       P137（版本解析/历史入口）
 │    ├─ 值成员 Ccode_vcs_object    object;    ★ P138 新增（第 15 个，无状态）
 │    ├─ 值成员 Ccode_vcs_merge     merge;     merge/cherry-pick/rebase
 │    ├─ 值成员 Ccode_vcs_remote    remote;    本地路径远端
 │    ├─ 值成员 Ccode_vcs_gc        gc;        可达性清理
 │    ├─ 值成员 Ccode_vcs_status    status;    status + merge stage
 │    ├─ 值成员 Ccode_vcs_diff      diff;      行 diff
 │    ├─ 值成员 Ccode_vcs_pack      pack;      pack 容器
 │    └─ 值成员 Ccode_vcs_gitpack   gitpack;   git pack 导入/导出
 └─ Ccode_vcs_object               对象读写命令入口 worker（不实现 deal_cmd、不进动作表）
```

- **组合而非继承**：`Ccode_vcs_object` 直接派生 `Object`；命令对象值成员持有，沿用 P111–P137 接线。
- **无状态**：对象 worker 没有 `cwd/repo_root/repo_dir` 字段，也没有 sibling 指针；`my_init` 只设 `name="Ccode_vcs_object"`/`alias="code_vcs_object"`（[object.cpp:29-35](../../src/code/code_vcs_object.cpp)），因此 [code_vcs.cpp:7-41](../../src/code/code_vcs.cpp) 的 `my_init` 接线清单与 [:55-58](../../src/code/code_vcs.cpp) 的 `sync_repo` 发布清单**都未改**。
- **worker 里仍有 `printf`/`fprintf`**：四条冻结输出行在对象 worker 内打印（整段命令体搬移），与 P115–P137 的「整段搬移、输出逐字节冻结」取舍一致。

### 2.2 Ccode_vcs_object 方法清单（3 条业务方法 + 4 条生命周期方法）

[code_vcs_object.h](../../src/code/code_vcs_object.h) 只 **forward declare `class Ccode_vcs;`**（[object.h:10](../../src/code/code_vcs_object.h)），public 面按落盘顺序如下：

| # | 成员（签名） | 类型 | 来源/职责 |
| --- | --- | --- | --- |
| 1 | `Ccode_vcs_object();` / `~Ccode_vcs_object();` | 构造/析构 | ctor 调 `my_init()`，dtor 空实现（[object.cpp:20-27](../../src/code/code_vcs_object.cpp)） |
| 2 | `int my_init(void *p = nullptr);` / `size_t my_size() { return sizeof(Ccode_vcs_object); }` | 生命周期 | name/alias 赋值（[object.cpp:29-35](../../src/code/code_vcs_object.cpp)）；`my_size` 内联（[object.h:45](../../src/code/code_vcs_object.h)） |
| 3 | `int cmd_hash_object(std::vector<std::string> &args, Ccode_vcs &vcs);` | 命令体 | `hash-object [-w] <file>`；P137 `code_vcs.cpp:245-303` 的 59 行实体整体迁入（[object.cpp:41-99](../../src/code/code_vcs_object.cpp)） |
| 4 | `int cmd_cat_file(std::vector<std::string> &args, Ccode_vcs &vcs);` | 命令体 | `cat-file -t|-p <rev>`；P137 `code_vcs.cpp:305-385` 的 81 行实体整体迁入（[object.cpp:106-186](../../src/code/code_vcs_object.cpp)） |
| 5 | `int cmd_write_tree(std::vector<std::string> &args, Ccode_vcs &vcs);` | 命令体 | `write-tree`；P137 `code_vcs.cpp:454-472` 的 19 行实体整体迁入（[object.cpp:191-209](../../src/code/code_vcs_object.cpp)） |

> **落盘锚点**：`code_vcs_object.h` class 在 `:39`，ctor/dtor/my_init/my_size `:42-45`，3 条命令 `:47-49`，`missing behavior` 契约注释 `:34-38`；`code_vcs_object.cpp` 文件头契约 `:12-16`，函数锚点见上表；guarded main `CODE_VCS_OBJECT_TEST` `:213-226`（沿用包内 `//#define ... 0//1` 约定）；计数口径：**3 条业务方法 + 4 条生命周期方法 = 7 条 public 成员**；头文件无私有方法、无字段。`Ccode_vcs &vcs` 参数与该 worker 的调用方式（从命令对象取 `cwd/odb/refs/tree`）一致，与 P115–P137 的 `cmd_*(args, vcs)` 风格相同。

### 2.3 命令层薄委托（3 条）与 OS include 迁出

```cpp
//code_vcs.cpp —— P138 后（落盘原文；cmd_hash_object 保留 3 行 P138 说明注释，此处省略）
int Ccode_vcs::cmd_hash_object(std::vector<std::string> &args)
{
	return this->object.cmd_hash_object(args, *this);
}
int Ccode_vcs::cmd_cat_file(std::vector<std::string> &args)
{
	return this->object.cmd_cat_file(args, *this);
}
int Ccode_vcs::cmd_write_tree(std::vector<std::string> &args)
{
	return this->object.cmd_write_tree(args, *this);
}
```

**落盘锚点**：`cmd_hash_object` [code_vcs.cpp:236-239](../../src/code/code_vcs.cpp)（含 3 行 P138 注释在其前 `:233-235`）、`cmd_cat_file` [:241-244](../../src/code/code_vcs.cpp)、`cmd_write_tree` [:313-316](../../src/code/code_vcs.cpp)；成员 `Ccode_vcs_object object;` 在 [code_vcs.h:351](../../src/code/code_vcs.h)（rev 之后、merge 之前）；[code_vcs.h:315-323](../../src/code/code_vcs.h) 新增 P138 契约段，[:368](../../src/code/code_vcs.h)/[:369](../../src/code/code_vcs.h)/[:372](../../src/code/code_vcs.h) 的声明带 `(thin: Ccode_vcs_object)` 注释；[code_vcs.h:12](../../src/code/code_vcs.h) 新增 include。

**OS include 迁出**：P137 的 [code_vcs.cpp:7-17](../../src/code/code_vcs.cpp) 是 11 行平台 include 块（`#if WINDOWS_OS` 的 `windows.h`/`fcntl.h`/`io.h`，`#else` 的 `dirent.h`/`errno.h`/`sys/stat.h`/`sys/types.h`/`unistd.h`）。其中 `fcntl.h`/`io.h` 唯一用途是 `cat-file -p` 的 `_setmode(_fileno(stdout), _O_BINARY)`（P137 [code_vcs.cpp:362-369](../../src/code/code_vcs.cpp)）；三条命令体迁走后该块在命令层不再被引用，**整块删除**，`code_vcs.cpp` 顶部只剩 `stdio.h`/`stdlib.h`/`string.h`（[code_vcs.cpp:3-5](../../src/code/code_vcs.cpp)），OS include 跟到对象 worker（[object.cpp:7-10](../../src/code/code_vcs_object.cpp)）。

**为什么不删命令层入口**：`run()` 对三条命令的分派（[code_vcs.cpp:83](../../src/code/code_vcs.cpp)/[:84](../../src/code/code_vcs.cpp)/[:87](../../src/code/code_vcs.cpp)）零改动；`Ccode_vcs` 的 public 声明是插件/外部调用面，保留入口才能做到「调用点零改动、差分 0 差异」（与 P135/P137 同一理由）。

### 2.4 与 odb/repo/tree/refs 的职责边界

| 能力 | `Ccode_vcs_object`（P138 新增） | odb / repo / refs / tree（不变） | 说明 |
| --- | --- | --- | --- |
| `hash-object` 参数/`-w`/输出 | ✅ 实体（59 行） | — | 原样搬移，错误文本不变 |
| 整文件读取、blob 构建/hash、对象写入 | — | ✅ `Ccode_vcs_odb::read_file/build_blob/hash_blob/store_object` | 对象字节格式/layout 仍只有 odb 一处实现 |
| `hash-object -w` 的仓库守卫 | ✅ 调 `vcs.find_repo()` | ✅ `Ccode_vcs_repo::find_repo`（P135） | 仓库发现唯一实现 |
| `cat-file` 参数/名称解析分支/输出 | ✅ 实体（81 行） | — | 完整 64 hex 走 `code_vcs_is_sha`/`code_vcs_lower`；其余走 `vcs.refs.resolve_rev` |
| `cat-file` 对象读取 + pack 回退 | ✅ 只调 `vcs.odb.read_object` | ✅ 22 行 `read_object`：loose 文件优先，失败后 `code_vcs_pack_read_object`，仍失败才 `object not found: <sha>` | **pack 回退归属 odb**，对象 worker 不碰 pack 容器 |
| `write-tree` 参数/仓库守卫/输出 | ✅ 实体（19 行） | — | — |
| index → tree 对象（含嵌套目录） | — | ✅ `Ccode_vcs_tree::write_index_tree` | 建树算法仍只有 tree worker 一处实现 |
| 错误文本/退出码 | 原样打印 | 原样打印 | 拆分不改任何一行文本 |

**调用链（最终代码）**：

```text
Ccode_vcs::cmd_hash_object → object.cmd_hash_object → odb.read_file/build_blob/hash_blob[/store_object]
Ccode_vcs::cmd_cat_file    → object.cmd_cat_file    → refs.resolve_rev（非 64hex）→ odb.read_object（pack 回退）→ stdout/stderr
Ccode_vcs::cmd_write_tree  → object.cmd_write_tree  → tree.write_index_tree
```

**为什么不把 odb/refs/tree 也搬进对象 worker**：① 这些实现被 `add`/`commit`/`merge`/`remote`/`gc`/`pack` 等十余条命令复用，迁移会牵动整个引擎；② 对象格式（`"<type> <size>\0<payload>"`、SHA-256 oid、loose 路径）是 `.code` 的对外数据契约，只能有一个真源；③ 本轮是零漂移拆分，算法层移动只会增加风险、对行数无净收益。因此 P138 的取舍是「入口归 object、算法留 odb/refs/tree」。

### 2.5 build 源列表 41 → 42

| 脚本 | P137 | P138 | 改动 |
| --- | --- | --- | --- |
| [build.ps1](../../ai/code-package/validation/build.ps1) | 41 源 | **42 源** | `$sources` 增加 `src\code\code_vcs_object.cpp`，位于 `code_vcs_rev.cpp` 与 `code_vcs.cpp` 之间（[:59](../../ai/code-package/validation/build.ps1)） |
| [build_gen.ps1](../../ai/code-package/validation/build_gen.ps1) | 41 源 | **42 源** | 同一位置 +1（[:59](../../ai/code-package/validation/build_gen.ps1)） |

- 编译参数不变：`-std=c++11 -O1 -g0 -Wall -Wextra -Wno-unused-parameter`，`-DWINDOWS_OS=1 -DLINUX_OS=0`；验收仍是 **0 error / 0 warning**；两份脚本 `$sources` 的 `(Join-Path $root 'src\...)` 行均 = **42**（P137 为 41）。
- `code_vcs_object.cpp` 只 include `code_vcs_object.h` 与 `code_vcs.h`（[object.cpp:1-2](../../src/code/code_vcs_object.cpp)），不引入新的传递依赖；`code_vcs_object.h` 只 include `object/object.h` + `<string>`/`<vector>`（[object.h:4-6](../../src/code/code_vcs_object.h)）。

### 2.6 不变式（冻结面）

| 编号 | 不变式 | 违反后果 |
| --- | --- | --- |
| **I1** | 三条命令（`hash-object`/`cat-file`/`write-tree`）的 stdout 行、stderr 错误文本、退出码逐字节不变 | 617 条 smoke 中 5 条直接断言 + 大量夹具断言失败 |
| **I2** | `cat-file -p` 的 payload 原始字节与 Windows 二进制模式不变 | 二进制对象内容被 CRLF 破坏 |
| **I3** | `vcs help` **81 行**逐字节不变（对象组 4 行仍在命令层） | help 冻结契约漂移 |
| **I4** | `run()` 分派、动作表、`vcs`=`BIT20`、`CODE_ACTION_COUNT` 零改动 | 冻结面漂移 |
| **I5** | `.code/` 布局、对象字节、oid、refs/reflog 字节全部不变（本轮不碰 odb/refs/tree 实现） | 数据格式漂移 |
| **I6** | 对象字节/oid 只有 odb 一处实现、建树只有 tree worker 一处实现、名称解析只有 refs worker 一处实现；对象 worker 只调用 | 两个真源/行为分叉 |
| **I7** | 对象 worker 无状态：不新增字段/不新增 `sync_repo` 发布/不改 `my_init` 接线 | 仓库路径双真源 |

## 3. 行数预算

### 3.1 基线（P137 末实测）

- `src/code/code_vcs.cpp` **1,258 行**；`code_vcs.h` **402 行**；**30 个** vcs 文件 **20,902 行**；**14 个** worker；`run()` 33 条业务分派 + help。
- `vcs help` **81 行**；对象组 4 行在 [code_vcs.cpp:144-146](../../src/code/code_vcs.cpp)/[:154](../../src/code/code_vcs.cpp)（P137 快照）。

### 3.2 迁出量测算（P137 行号）

| 函数/代码块 | P137 行号 | 行数 | 迁入 |
| --- | --- | --- | --- |
| `cmd_hash_object`（实体） | `code_vcs.cpp:245-303` | 59 | 对象 worker，替换为 3 行注释 + 4 行委托 |
| `cmd_cat_file`（实体） | `code_vcs.cpp:305-385` | 81 | 对象 worker，替换为 4 行委托 |
| `cmd_write_tree`（实体） | `code_vcs.cpp:454-472` | 19 | 对象 worker，替换为 4 行委托 |
| 命令层 OS include 块 | `code_vcs.cpp:7-17` | 11 | 删除（`<fcntl.h>`/`<io.h>` 跟到对象 worker） |
| **命令层净变化** | — | **159 + 11 → 14** | 理论 −156（实测 −156） |

> **不在迁出量内**：odb 的 `read_file/build_blob/hash_blob/store_object/read_object`（约 120 行相关实现）、refs 的 `resolve_rev`（44 行）、tree 的 `write_index_tree`（建树实现）全部保持原位；命令层其余大命令体（`add` 约 52、`branch` 约 91、`tag` 约 147、`reflog` 约 139、`reset` 约 93、`pack-refs` 约 54）不在本轮写域。

### 3.3 落盘结果（最终代码实测，2026-12-01 15:58）

| 项 | P137 | P138 落盘 | 变化 |
| --- | --- | --- | --- |
| `code_vcs.cpp` | 1,258 | **1,102** | **−156** |
| `code_vcs.h` | 402 | **413** | +11（include/成员/P138 契约注释/委托注释） |
| `code_vcs_object.h` | — | **55** | 新增 |
| `code_vcs_object.cpp` | — | **226** | 新增 |
| 新增合计 | — | **281** | 55 + 226 |
| vcs 文件数 / 总行数 | 30 / 20,902 | **32 / 21,038** | +2 文件 / **+136 行** |
| worker 数 | 14 | **15** | +1 |
| build / build_gen 源 | 41 | **42** | +1 |
| `vcs help` 行数 | 81 | **81** | 0 |
| smoke 断言 | 617 | **617**（目标不变） | 0 |

> **行数预算结论（如实）**：`<1,050` 目标**未达成**，实测 **1,102 行（+52）**。精确账：`1,258 − 160（3 条命令体 159 + 命令间空行 1）− 12（OS include 11 + 其后空行 1）+ 16（3 行 P138 注释 + 13 行委托/空行）= 1,102`；即使不留 P138 注释，理论下限也约 **1,098 行**。因此 <1,050 在本轮契约下不可达，需再迁 **≥48–52 行**命令体（`add`/`branch`/`tag`/`reflog`/`reset`/`pack-refs` 任一组）。P138 选择**不扩范围**，以「零漂移 + 边界清晰」优先（与 P137 未达 <1,100 同一处理方式）。

## 4. 使用示例（行为不变）

> **口径**：§4 是三条命令的输出契约（字段/错误文本与 P136/P137 实测行为一致，oid 为夹具值）；P138 拆分后必须逐字节一致——§5.2 的 **147 命令步差分**（stdout/stderr 原始字节 + 退出码全等）即为证据。

### 4.1 `hash-object`：不进仓库也能算 oid，`-w` 才要求仓库

```text
> code_cli.exe vcs hash-object a.txt
vcs_hash=ok sha256=<64hex> stored=0          ← 无 -w：只算 oid，不要求 .code 仓库
> code_cli.exe vcs hash-object -w a.txt       （.code 仓库内）
vcs_hash=ok sha256=<64hex> stored=1          ← 对象写入 .code/objects/<sha[0:2]>/<sha[2:]>
> code_cli.exe vcs hash-object -w a.txt       （非仓库目录）
vcs_error: not a repository (no .code directory from <cwd>)   exit=1
```

### 4.2 `cat-file`：类型与 payload 原样输出（含 pack 回退）

```text
> code_cli.exe vcs cat-file -t <blob-oid>    → vcs_type=blob                  exit=0
> code_cli.exe vcs cat-file -t HEAD          → vcs_type=commit               （经 refs.resolve_rev）
> code_cli.exe vcs cat-file -p refs/heads/master
<commit payload 原文>                                   ← stdout 原始字节（Windows 二进制模式）
vcs_cat=ok type=commit size=<n>                        ← 该行在 stderr
# pack 回退：objects.pack --prune 后再 cat-file 同一 oid（P121 起 loose 优先、pack 兜底）
> code_cli.exe vcs cat-file -t <tree-oid>    → vcs_type=tree
> code_cli.exe vcs verify --pack              （夹具：pack 校验通过）
```

### 4.3 `write-tree`：index → 树对象（嵌套目录）

```text
# 夹具：a.txt + sub/b.txt 已 add（vcs_add=ok added=2）
> code_cli.exe vcs write-tree
vcs_write_tree=ok tree=<64hex> entries=2
# 树对象 oid 与 git sha256 对象 id 对拍一致（vcs_oracle.ps1；对象字节本轮未改）
```

### 4.4 错误面与 help（81 行不变）

```text
# 缺参 / 未知选项 / 读文件失败 / 截断
> code_cli.exe vcs hash-object              → vcs_error: usage: hash-object [-w] <file>        exit=1
> code_cli.exe vcs hash-object --bad a.txt  → vcs_error: unknown option: --bad                  exit=1
> code_cli.exe vcs cat-file -t              → vcs_error: usage: cat-file -t|-p <sha>            exit=1
> code_cli.exe vcs cat-file -t <missing>    → vcs_error: object not found: <64hex>              exit=1
> code_cli.exe vcs write-tree extra         → vcs_error: usage: write-tree                      exit=1
# help 对象组 4 行（P138 后仍 81 行）
  hash-object [-w] <file> hash a blob, -w stores it in .code/objects
  cat-file -t <sha>       print object type
  cat-file -p <sha>       print object payload to stdout (meta goes to stderr)
  write-tree              build and write tree objects from the index
```

## 5. 验证

### 5.1 官方门禁（Lead 回填）

| 门禁 | P137 冻结值 | P138 目标 | 实测 |
| --- | --- | --- | --- |
| [build.ps1](../../ai/code-package/validation/build.ps1) / [build_gen.ps1](../../ai/code-package/validation/build_gen.ps1) | 41 源 0 error / 0 warning | **42 源 0 error / 0 warning** | 实现轮自测 **exit 0 / warnings=0 / errors=0（42 源）**（`code_cli_p138.exe`、`code_cli_gen.exe` 隔离输出，共享 exe 哈希未变；日志 `E:\github\iwant_tmp\p138\build*_p138.log`）；共享位置 `<!-- LEAD: 复跑 -->` |
| [smoke.ps1](../../ai/code-package/validation/smoke.ps1) | **617/617** | **617/617 不变**（0 条新断言） | 实现轮临时包装指向真实 smoke.ps1：**`code-cli: pass=617 fail=0`**（`E:\github\iwant_tmp\p138\smoke_p138.log`）；共享位置 `<!-- LEAD: 复跑 -->` |
| 旧/新差分 | — | **≥120 命令步 0 差异** | 实现轮 `diff.ps1`：**`[diff] steps=147 diffs=0` PASS**（`E:\github\iwant_tmp\p138\diff_p138.log`；覆盖 hash-object `-w`/不带 `-w`、cat-file `-t`/`-p` × blob/tree/commit/tag、pack 回退、错误路径、write-tree 嵌套目录） |
| [roundtrip.ps1](../../ai/code-package/validation/roundtrip.ps1) / [vcs_oracle.ps1](../../ai/code-package/validation/vcs_oracle.ps1) / `action_diff.py` | `steps=7` / ok / 20/20/20 | 不变（拆分不碰对象字节、动作表零改动） | `<!-- LEAD: 回填 -->` |
| capability | 35/35/0/0 | **35/35/0/0**（note 追加，条目数不变） | 本文 §5.4 实测 |
| Linux 分支 | 0 error / 0 warning | 改动 TU 编译 0 warning | 实现轮 **16 个 `code_vcs*.cpp`：`files=16 warnings=0 errors=0` PASS**（`x86_64-linux-musl -DWINDOWS_OS=0 -DLINUX_OS=1`，`E:\github\iwant_tmp\p138\linux_p138.log`）；`<!-- LEAD: 官方复跑 -->` |

### 5.2 旧/新差分：≥120 命令步 0 差异（要求）

**方法**（沿用 P120/P135/P137 的强冻结口径）：

1. 保留 P137 构建的 `code_cli.exe` 为 `code_cli_old.exe`（隔离副本，不覆盖共享 `code_cli.exe`）；用 P138 源构建新 exe，在 `E:\github\iwant_tmp\p138`（C: 盘紧张，不用 `%TEMP%`）建两套**固定绝对路径**夹具，快照-恢复后跑同一命令序列（**≥120 步**）；
2. 每步收集 stdout、stderr、退出码，判据为 **stdout/stderr 原始字节 SHA-256 + 长度 + 退出码全等**（differences=0）；旧/新 exe 各跑一遍（快照恢复保证起点相同），不做 `.code/` 文件字节 diff 与双跑自检；
3. 序列必须覆盖三条改动命令：`hash-object`（`-w`/`--write`/不带 `-w`、非仓库 `-w`、读失败、超限、重复参数）、`cat-file`（`-t`/`-p` × blob/tree/commit/tag、HEAD/分支/tag 全名、完整 64hex、大小写、pack 回退、`object not found`、缺参/未知选项）、`write-tree`（空 index、单文件、嵌套目录、参数多余、非仓库）；另加 `add`/`commit`/`pack`/`verify`/`gc` 等夹具生成步（help 按契约排除，另行逐字节核对）。

**实现轮实测（E:\github\iwant_tmp\p138）**：`diff.ps1` **matrix steps=147 / diffs=0 / PASS**（`diff_p138.log`；覆盖 hash-object 19 类、cat-file 18 类、write-tree 9 类、pack 回退 6 类与 status/log/rev-parse/branch sanity；共享 `code_cli.exe` 未覆盖）；`vcs help` 旧/新输出另行实测逐字节一致。覆盖边界：命令序列级，不含并发/崩溃窗口/Linux 运行。

### 5.3 既有 smoke 断言（与本轮直接相关的冻结面）

| `Check` 标签 | 行号 | 断言要点 |
| --- | --- | --- |
| `vcs hash-object` | [smoke.ps1:1268](../../ai/code-package/validation/smoke.ps1) | `exit 0` + `sha256=<64hex>` + `stored=1`（[:1265](../../ai/code-package/validation/smoke.ps1) 先 `hash-object -w a.txt`） |
| `vcs cat-file type` | [:1270](../../ai/code-package/validation/smoke.ps1) | `cat-file -t <sha>` → `vcs_type=blob` |
| `vcs write-tree` | [:1294](../../ai/code-package/validation/smoke.ps1) | `vcs_write_tree=ok tree=<64hex> entries=2`（[:1293](../../ai/code-package/validation/smoke.ps1)） |
| `vcs cat-file from pack` | [:1618](../../ai/code-package/validation/smoke.ps1) | `pack --prune` 后 `cat-file -t <head>` → `vcs_type=commit`（pack 回退） |
| `vcs cat-file packed v2` | [:1679](../../ai/code-package/validation/smoke.ps1) | repack 后同一断言（[:1678](../../ai/code-package/validation/smoke.ps1)） |

- 另有 `hash-object -w` 作为夹具出现在 [smoke.ps1:1597](../../ai/code-package/validation/smoke.ps1)（gc 前造孤儿对象）与 [:1685](../../ai/code-package/validation/smoke.ps1)（repack 前造对象）；三条命令被 600 余条断言间接覆盖（`add`/`commit`/`pack` 都用到它们）。
- 本轮**不新增** `Check`（拆分轮不加断言，理由同 P120/P135/P137：输出逐字节冻结，旧断言本身即证据）。

### 5.4 文档轮实测（2026-12-01）

- **最终代码只读核对（16:07 最终落盘后）**：[code_vcs_object.h](../../src/code/code_vcs_object.h) **55 行** / [code_vcs_object.cpp](../../src/code/code_vcs_object.cpp) **226 行**；`code_vcs.cpp` **1,258 → 1,102**（−156）、`code_vcs.h` **402 → 413**（+11）；32 个 vcs 文件 **21,038 行**（+136）；3 条薄委托锚点见 §2.3；`Ccode_vcs_object object;` 位于 [code_vcs.h:351](../../src/code/code_vcs.h)；build/build_gen 各 **42 源**（§2.5）；`vcs help` **81 行**（源内 `printf` 计数 81，[code_vcs.cpp:126-213](../../src/code/code_vcs.cpp)）；smoke 文件 **617 条 Check**（[smoke.ps1](../../ai/code-package/validation/smoke.ps1)）；实现轮自测见 §5.1/§5.2。
- **capability.json**：`vcs-object-store` 的 `note` 末尾追加 `; P138 object worker`，条目 **35 不变**；`python -c "import json; json.load(...)"` 通过；`python ai\code-package\tools\capability_check.py` → **`capability=ok total=35 supported=35 partial=0 planned=0`**（§5.4 实测）。
- **doc_links**：**`doc_links=ok files=140 links=3286`**（本文写出后实测，无 broken；Lead 集成后复跑）。
- **README**：索引新增 `135` 行、文档计数 `01`–`134` → `01`–`135`（[README.md:2](../../doc/code-database/README.md)、[:102](../../doc/code-database/README.md)）。
- **未做**：未改任何 `src/`（只读核对）、未覆盖共享 `code_cli.exe`、未执行 git。

### 5.5 待 Lead 回填清单

1. 共享位置官方 `build.ps1` / `build_gen.ps1` 复跑（**42 源 0 error / 0 warning**，实现轮已自测）；共享位置官方 `smoke.ps1` 复跑（**pass=617 fail=0**，本轮 0 条新断言）；
2. 旧/新差分已由实现轮跑 **147 命令步 0 差异**；Lead 可用共享位置复跑（判据不变：≥120 步 0 差异）；
3. `roundtrip.ps1`（`steps=7`）、`vcs_oracle.ps1`、`action_diff`（20/20/20）、`doc_links_check.py` 与 capability 集成后复查；README（已更新索引 135 与 01–135）/ DEVELOPER-GUIDE / AGENTS §5 / 104/131 的下一轮建议统一回填；commit 信息（一行英文 ≤72 字符）与 tag（`code-package-p138`）由 Lead/用户决定。

## 6. 限制（如实，按最终代码核对）

1. **零漂移，无新对象能力**：`hash-object` 无 `--stdin`/过滤器/`--literally`，只把**整文件**作为一个 blob；`cat-file` 只支持 `-t`/`-p` 单对象，无 `-s`/`-e`/`--batch`/`--batch-check`/`--pretty`；`write-tree` 只读原生文本 `.code/index`；全部与 P137 一致，P138 未改。
2. **help 与输出未迁**：`cmd_help` 81 行 `printf` 仍在命令层（对象组 4 行未动）；`vcs_hash=`/`vcs_type=`/`vcs_cat=`/`vcs_write_tree=` 行在对象 worker 内打印——「命令体搬移、输出随体」策略换来逐字节冻结，但输出文本仍分散在 worker。
3. **pack 回退归属 odb**：`cat-file` 不直接读 `objects.pack`，pack 容器解析/校验/回退全部在 `Ccode_vcs_odb::read_object`（[code_vcs_odb.cpp:1047-1068](../../src/code/code_vcs_odb.cpp)）；因此对象 worker 不感知存储形态，但也无法单独优化「pack-only 对象」的读取路径。
4. **行数目标 <1,050 未达成**：实测 **1,102**（+52）。根因见 §3.3：只迁 3 条命令时命令层理论下限约 1,098–1,102；继续下降需拆 `add`/`branch`/`tag`/`reflog`/`reset`/`pack-refs` 等大命令体（§7 #6）。
5. **对象 worker 无状态但依赖命令对象**：它不持字段/指针，方法以 `Ccode_vcs &vcs` 参数取 `cwd/odb/refs/tree`，因此 **不自包含、不能独立库化**；`my_init`/`sync_repo` 未新增发布点（后续若对象 worker 需要缓存状态，必须重新设计发布）。
6. **build 源列表仍双份维护，差分/单测未固化**：`build.ps1`/`build_gen.ps1` 各自 42 源，`sources.ps1` 仍未落地；≥120 步差分仍靠实现轮/Lead 自建夹具，未固化为 `ai/code-package/validation/vcs_split_diff.ps1`；`CODE_VCS_OBJECT_TEST` guarded main 只有 `WHERE_I` 占位，无 worker 级单测。
7. **平台/并发边界与 doc 同步范围**：Windows 实测、Linux 只编译；`cat-file -p` 的二进制模式只在 Windows 需要（POSIX 无 CRLF 转换）；长路径/UNC/非 ACP 字符限制沿 AGENTS §8；差分覆盖命令序列级，不覆盖并发、崩溃窗口、Linux 运行。
8. **本文只改 README 索引/计数、capability note 与本文**；DEVELOPER-GUIDE、AGENTS §5、104 §7、131 §4 的下一轮建议由 Lead 集成回填。

## 7. P139 建议

1. **git index stat 回写（最高价值/连续性）**：P135 §7 #1、P136 §6 #1、P137 §7 #1 连续三轮列出。当前 `.code/index` 是文本 L1，`add` 每次重扫工作区，`status` 无 stat cache；下一步做 DIRC v2 写侧 + stat cache（mtime/size/ino）+ `add` 增量刷新 + `status` 走缓存，直接降低大仓库 `add/status/commit` 的 O(工作区) 扫描。落点建议：`Ccode_vcs_index` 扩写侧（新增 `save_index_v2`/`refresh`），或按 P120 §4 再拆 index 写 worker。
2. **submodule/gitlink 起步**：index 160000 模式 + 嵌套 `.code`/`.git` 发现（扩展 P135 的 `find_index_repo`）；P134 矩阵列为 P2。P135 已把仓库发现收口进 repo worker，边际成本最低的下一块。
3. **SHA-1 全链路**：当前对象库固定 SHA-256（[code_vcs_pack.h](../../src/code/code_vcs_pack.h) 注释明示与 git 差异），互操作靠 `import-git`/`export-git` 翻译；建议评估 `--object-format=sha1` 仓库的原生读写（loose/pack 双格式）或至少 sha1 原生仓库的 clone/fetch/push 方案，避免每次互操作全量翻译。
4. **对象命令行为增量轮**：`cat-file -s`（size）/`-e`（exists）/`--batch-check`、`hash-object --stdin`/`--no-filters`/`-t <type>`、短 oid 唯一前缀（4–63 hex，歧义错误文本与 objects 目录扫描成本）、`--allowed`/`--literally` 取舍。**必须新 smoke 断言 + 差分口径更新**，不能再按「零漂移」处理；届时对象 worker 才真正拥有对象命令语义。
5. **help 数据驱动**：把 `cmd_help` 的 81 行 `printf` 迁到 `help_text.kdb` 模式（P74/P75 已有 `help_text.kdb` + `help_text_check.py` 先例），vcs 子命令帮助按 topic 数据化；迁移时保持逐字节一致（81 行），smoke 用前缀匹配已兼容。
6. **命令层继续收口 → 1,050 以下**：按体量优先拆 `tag`（约 147 行）/`reflog`（约 139 行）/`reset`（约 93 行）/`branch`（约 91 行）为 `Ccode_vcs_tag`/`Ccode_vcs_reflog`/`Ccode_vcs_reset`/`Ccode_vcs_branch`，或把 `add`（约 52 行）与对象命令合并成「工作区→对象」worker；每轮必须保持输出冻结，并预留 `pack-refs`（约 54 行）作收尾。
7. **工程化 + 遗留（可选）**：`build.ps1`/`build_gen.ps1` 的重复源列表抽 `sources.ps1`；把旧/新差分固化为 `vcs_split_diff.ps1`（旧 exe 缺失时 skipped）并纳入 `tools_check`；给对象 worker 加 `CODE_VCS_OBJECT_TEST` 单测；`push` 增量折叠（跳过远端 pack 已有对象）、`reflog expire`、远端锁/CAS。

## 8. 版本

| 项 | 值 |
| --- | --- |
| 轮次 | **P138**（`Ccode_vcs_object` worker 拆分：hash-object/cat-file/write-tree 实体迁入；命令层 3 条一行薄委托 + OS include 块删除；输出/help/退出码/`.code` 字节全冻结；build 41→42；`code_vcs.cpp` 1,258→**1,102**，目标 <1,050 未达成（+52，原因见 §3.3）） |
| 实现提交 | `<!-- LEAD: 回填 commit（一行英文 ≤72 字符；实现轮未提交） -->` |
| tag | `<!-- LEAD: code-package-p138（是否推送由 Lead/用户决定） -->` |
| 修改（实现，写域外） | 新增 [code_vcs_object.h](../../src/code/code_vcs_object.h) **55 行** / [code_vcs_object.cpp](../../src/code/code_vcs_object.cpp) **226 行**（281 行）；[code_vcs.cpp](../../src/code/code_vcs.cpp) **1,258 → 1,102**（−156）；[code_vcs.h](../../src/code/code_vcs.h) **402 → 413**（+11）；[build.ps1](../../ai/code-package/validation/build.ps1)/[build_gen.ps1](../../ai/code-package/validation/build_gen.ps1)（41→42 源）；32 个 vcs 文件 20,902 → **21,038** 行（+136） |
| 实现轮验证 | `diff.ps1` **steps=147 / diffs=0 / PASS**（`E:\github\iwant_tmp\p138\diff_p138.log`）；`smoke` **pass=617 fail=0**（临时包装，共享 exe 未覆盖）；build/build_gen **exit 0 / warnings=0 / errors=0（42 源）**；Linux 16 个 `code_vcs*.cpp` **0 warning（files=16 warnings=0 errors=0）** |
| 修改（本文写域） | [capability.json](../../ai/code-package/validation/capability.json)：`vcs-object-store` note 追加 `; P138 object worker`（条目 **35 不变**）；[README.md](../../doc/code-database/README.md)：索引加本文、计数 01–135；新增本文 `doc/code-database/135-p138-object-worker.md` |
| capability_check | **`capability=ok total=35 supported=35 partial=0 planned=0`**（本文档轮实测，2026-12-01） |
| doc_links_check | **`doc_links=ok files=140 links=3286`**（本文写出后实测，无 broken；Lead 集成后复跑） |
| build / build_gen | 实现轮 **exit 0 / warnings=0 / errors=0（42 源，隔离 exe）**；共享位置 `<!-- LEAD: 复跑 -->` |
| smoke | 实现轮 **pass=617 fail=0**（临时包装指向真实 smoke.ps1，共享 exe 未覆盖）；共享位置 `<!-- LEAD: 复跑 -->` |
| 旧/新差分 | 实现轮 **147 命令步 0 差异**（`diff.ps1`，日志 `E:\github\iwant_tmp\p138\diff_p138.log`）；`<!-- LEAD: 共享位置复跑 -->` |
| roundtrip / oracle / action_diff | `<!-- LEAD: 回填 -->` |
| Linux 分支 / 平台 | 实现轮 **16 个 `code_vcs*.cpp` 0 error / 0 warning**（`x86_64-linux-musl`，`E:\github\iwant_tmp\p138\linux_p138.log`）；Windows 实测、C++11、Zig clang 构建（AGENTS §5）；`<!-- LEAD: 官方复跑 -->` |

## 附录 A：P138 契约速查

| 面 | 契约 |
| --- | --- |
| 新类 | `Ccode_vcs_object`（派生 `Object`，**无状态**；不实现 `deal_cmd`、不进动作表） |
| 新文件 | [src/code/code_vcs_object.h](../../src/code/code_vcs_object.h)（**55 行**）+ [code_vcs_object.cpp](../../src/code/code_vcs_object.cpp)（**226 行**）= 281 行；build 第 42 个源，位于 rev 与 `code_vcs.cpp` 之间 |
| 迁入实体 | `cmd_hash_object`（P137 `code_vcs.cpp:245-303`，59 行）、`cmd_cat_file`（:305-385，81 行）、`cmd_write_tree`（:454-472，19 行）= **159 行**；OS include 块 11 行随迁删除 |
| 命令层 | 3 条一行式薄委托（[code_vcs.cpp:236-239](../../src/code/code_vcs.cpp) / [:241-244](../../src/code/code_vcs.cpp) / [:313-316](../../src/code/code_vcs.cpp)）；`run()`/help/`my_init`/`sync_repo` 零改动 |
| 对象读取 | `vcs.odb.read_object`：loose 文件优先 → P121 `objects.pack` 回退 → `object not found: <sha>`；对象 worker 不碰 pack 容器 |
| 名称解析 | 完整 64 hex 走 `code_vcs_is_sha`/`code_vcs_lower`；其余走 `Ccode_vcs_refs::resolve_rev`（语法仍归 refs worker） |
| 输出 | 零新增/零改动（`vcs_hash=`/`vcs_type=`/`vcs_cat=`/`vcs_write_tree=`/`vcs_error:`/退出码）；`cat-file -p` payload 原始字节 + Windows `_O_BINARY`；`vcs help` **81 行** |
| 文件格式/动作 | `.code/` 布局、对象字节、oid、refs/reflog 字节全部冻结（本轮不碰 odb/refs/tree 实现）；`vcs`=`BIT20`，动作表/`CODE_ACTION_COUNT`/`deal_cmd` 零改动 |
| 构建 | build/build_gen 各 41 → 42 源；验收 0 error / 0 warning |
| 回归 | smoke **617/617 不变**；旧/新差分 **≥120 步 0 差异**（实现轮与 Lead 复跑） |
| 规模 | `code_vcs.cpp` 1,258→**1,102**；`code_vcs.h` 402→**413**；32 vcs 文件 **21,038** 行；worker 15；目标 <1,050 未达成（+52） |
| capability | 条目 35 不变；`vcs-object-store` note 追加 `; P138 object worker` |

## 附录 B：迁移对照（P137 行号 → P138 归属）

| P137 位置（`code_vcs.cpp`） | P138 归属（落盘锚点） | 命令层保留（落盘锚点） |
| --- | --- | --- |
| `cmd_hash_object` 实体 `:245-303`（59 行） | `Ccode_vcs_object::cmd_hash_object`（[object.cpp:41-99](../../src/code/code_vcs_object.cpp)） | 3 行注释 + 4 行委托 `code_vcs.cpp:233-239` |
| `cmd_cat_file` 实体 `:305-385`（81 行） | `Ccode_vcs_object::cmd_cat_file`（[object.cpp:106-186](../../src/code/code_vcs_object.cpp)） | 4 行委托 `code_vcs.cpp:241-244` |
| `cmd_write_tree` 实体 `:454-472`（19 行） | `Ccode_vcs_object::cmd_write_tree`（[object.cpp:191-209](../../src/code/code_vcs_object.cpp)） | 4 行委托 `code_vcs.cpp:313-316` |
| OS include 块 `:7-17`（11 行，`_setmode` 唯一使用者） | `code_vcs_object.cpp:7-10`（`<fcntl.h>`/`<io.h>`） | 删除；命令层仅剩 `stdio.h`/`stdlib.h`/`string.h`（`code_vcs.cpp:3-5`） |
| `cat-file` 的 `refs.resolve_rev` 调用 `:346` | 仍在对象 worker 内调用 `vcs.refs.resolve_rev`（[object.cpp:147](../../src/code/code_vcs_object.cpp)），语法归 refs worker（`refs.cpp:540-583`，不变） | — |
| `cat-file` 的 `odb.read_object` 调用 `:351` | 仍在对象 worker 内调用 `vcs.odb.read_object`（[object.cpp:152](../../src/code/code_vcs_object.cpp)），pack 回退在 odb（`odb.cpp:1047-1068`，不变） | — |
| `run()` 分派 `:95/:96/:99` | 命令层不动（分派到同名 `cmd_*`；P138 后 `:83/:84/:87`） | 是 |
| `cmd_help` 对象组 4 行 `:144-146/:154`、`my_init` `:19-53`、`sync_repo` `:67-70` | 命令层不动（`vcs help` 81 行冻结；对象 worker 无状态，无发布点） | 是 |
| `Ccode_vcs_tree::write_index_tree`、`Ccode_vcs_odb::read_file/build_blob/hash_blob/store_object` | 不动（对象 worker 只调用；`add`/`commit`/`merge`/`pack` 等仍直接使用） | — |
