# 132 — P135：Ccode_vcs_repo worker 拆分

> 轮次：P135（goal 第 30 轮）｜写域：本文、capability note｜状态：按 P134 冻结基线（smoke 613/613、build 39 源、roundtrip=7）把「仓库层」从命令对象拆出
> 依据：P134 能力矩阵 [131](131-p134-vcs-git-matrix.md)、P107 worker 排程 [104](104-p107-code-folder-audit.md) §5.2、P120 拆分方法 [117](117-p120-status-diff-workers.md) §2/§4。
> 快照口径：§1/§3 的 P134 末基线（2026-12-01 13:36 落盘）为只读实测；§2 方法清单为实现轮定稿接口（落盘后以 `src/code/code_vcs_repo.h` 为准）；官方门禁数字由 Lead 集成时回填（`<!-- LEAD: ... -->`）。

## 0. 结论摘要

1. P135 是**纯结构拆分轮**：新增 `Ccode_vcs_repo`（第 13 个 `Ccode_vcs*` worker，`src/code/code_vcs_repo.h/.cpp`），把 P106–P134 一直混在命令层的「仓库层」搬出：仓库向上发现（`find_repo`/`find_index_repo`）、路径发布（`sync_repo`）、`init` 骨架、`read-tree`/`ls-files` 的 index 读取、`add` 的单路径守卫（`add_path`）。
2. 命令对象只留**一行式薄委托**；`run()` 的 33 条业务分派、`vcs help` 79 行、动作表（`vcs` 仍 `BIT20`）、`vcs_*` 输出行、退出码、`.code/` 文件字节与对象 oid **全部冻结**。
3. 行数预算：P134 末 `code_vcs.cpp` **1,536 行** → 目标 **<1,300 行**；迁出函数体 7 段共 **303 行**，扣除 7 条委托与接线回填，预计 **≈1,27x 行**（§3）。
4. build/build_gen 源列表 **39 → 40**（两份脚本各 +1 个 `code_vcs_repo.cpp`）。
5. 门禁（Lead 回填）：build **0 error / 0 warning（40 源）**、smoke **613/613 不变**（本轮 0 条新断言）、旧/新 exe 差分 **≥100 步 0 差异**（help 不排除）、`vcs_oracle.ps1`/`action_diff` 不变。
6. 未做：worker 与命令对象之间的反向引用未打破、`vcs help` 未迁、远程写侧 packed / status·diff 再收口 / submodule 顺延 P136（§6/§7）。

## 1. 背景

### 1.1 P134 之后的规模（只读基线）

| 面 | P134 末现状 | 证据 |
| --- | --- | --- |
| 文件/行数 | `src/code` 下 **26 个** vcs 文件 **20,310 行**；`code_vcs.cpp` **1,536**、`code_vcs.h` **364** | 本文实测（2026-12-01 14:2x，`ReadAllLines().Count`） |
| worker | **12 个值成员**：`odb`/`refs`/`index`/`tree`/`commit`/`merge`/`remote`/`gc`/`status`/`diff`/`pack`/`gitpack` | [code_vcs.h:298-309](../../src/code/code_vcs.h) |
| 分派 | `run()` **33 条业务子命令 + help 别名**（`help`/`-h`/`--help`/`/?`） | [code_vcs.cpp:124-157](../../src/code/code_vcs.cpp) |
| help | `vcs help` **79 行**，其中 init 2 行、read-tree 1 行、ls-files 1 行 | [code_vcs.cpp:172-173](../../src/code/code_vcs.cpp)、[:212-213](../../src/code/code_vcs.cpp) |
| 动作 | `vcs` = `BIT20`；`CODE_ACTION_COUNT` 由动作表推导（本轮不动） | [code_action.i](../../src/code/code_action.i)、[code.h](../../src/code/code.h) |
| 门禁 | build 39 源 **0 error/0 warning**、smoke **613/613**、`roundtrip=ok steps=7` | [131](131-p134-vcs-git-matrix.md) §5 |

### 1.2 混在命令层的四类仓库层职责

P106 起 `code_vcs.cpp` 同时承担「CLI 命令层」与「仓库层」两个角色。到 P134 末仍未迁出的仓库层代码共 7 段 **303 行**：

| # | 职责 | 函数（P134 行号） | 行数 | 说明 |
| --- | --- | --- | --- | --- |
| 1 | 仓库发现（`.code` 专用） | `find_repo` [:252-275](../../src/code/code_vcs.cpp) | 24 | 从 cwd 逐级向上，命中 `<dir>/.code` 即发布 repo_root/repo_dir；深度上限 `CODE_VCS_MAX_DEPTH`=128 |
| 2 | 仓库发现（`.git` 或 `.code`） | `find_index_repo` [:277-305](../../src/code/code_vcs.cpp) | 29 | `read-tree`/`ls-files` 专用的 index-aware 发现器，允许普通 git 仓库 |
| 3 | 路径发布 | `sync_repo` [:66-100](../../src/code/code_vcs.cpp) | 35 | 把 `cwd`/`repo_root`/`repo_dir` 发布给 12 个 worker；`my_init`/`run`/`find_repo`/`find_index_repo`/`cmd_init` 均调用 |
| 4 | `init` 骨架 | `cmd_init` [:307-345](../../src/code/code_vcs.cpp) | 39 | 解析 `--bare [dir]`、相对转绝对 + 规范化、调用 `code_vcs_init_bare_repo`（定义在 remote.cpp）、输出 `vcs_init=ok` |
| 5 | `read-tree`（index 只读） | `cmd_read_tree` [:1084-1149](../../src/code/code_vcs.cpp) | 66 | `--index` 显式路径或默认索引（`.git/index` → `.code/index`），交给 `Ccode_vcs_index::read_index` |
| 6 | `ls-files`（index 只读） | `cmd_ls_files` [:1151-1199](../../src/code/code_vcs.cpp) | 49 | 默认索引逐行输出 `vcs_ls_files_line`（`--stage` 增 stage 列） |
| 7 | `add` 单路径守卫 | `add_path` [:515-575](../../src/code/code_vcs.cpp) | 61 | 绝对化/规范化、存在性、符号链接/仓库内部路径拒绝、逐段 symlink 检查，再委托 `tree.walk_add`/`tree.add_file` |

这 7 段都不承载「命令语义」：不决定输出格式之外的业务、不改变写序（唯一写路径是 `init` 建骨架），因此是命令层里风险最低、边界最清晰的一块。`cmd_add` 的循环、`cmd_write_tree` 等其余命令体仍在命令层（§5 非目标）。

### 1.3 排程依据

1. **P107 审计就已排定**：[104 §5.2](104-p107-code-folder-audit.md) 的 10 个 `CcodeVcs*` worker 目标里列了 `CcodeVcsRepo`/`code_vcs_repo.*`（职责：仓库发现/init/路径；`find_repo()` 从命令对象迁出）；P107 审计表第 1 行给出 120 行规划。
2. **连续三轮的下一轮建议**：[117 §5 #18](117-p120-status-diff-workers.md) 指出 status/diff worker 仍以 `Ccode_vcs &vcs` 为上下文、要库化必须先抽 `Ccode_vcs_repo`/`Ccode_vcs_util`；§6 #5 把它列为 P121+ 建议，P120–P133 每轮顺延。
3. **规模仍超阈值**：P134 末命令层 1,536 行是 [104 §5.2](104-p107-code-folder-audit.md) 的 >800 行触发阈值的 **1.9 倍**；Odb/Refs/Tree/Commit/Merge/Remote/Gc/Status/Diff/Pack/Gitpack 已拆出后，Repo 是最后一块「只做路径/骨架/发现」的代码。
4. **调用点稳定，适合薄委托**：`find_repo()` 有 **12 处**命令层调用 + 9 个 worker 经 `vcs.find_repo()` 反向调用（19 处）与 `vcs.sync_repo()`（2 处）；`find_index_repo()` 命令层 2 处；`sync_repo()` 命令层 5 处；`add_path()` 1 处（`cmd_add`）。把函数体搬走、命令层保留同名一行委托，可以做到**全部调用点零改动**，这是本轮差分能 0 差异的结构前提。

### 1.4 本轮范围与非目标

| 做（P135，契约） | 不做（P136+，见 §6/§7） |
| --- | --- |
| 新增 `Ccode_vcs_repo`（第 13 个 worker）与 `code_vcs_repo.{h,cpp}` | 远程写侧 packed（push 新对象仍写 loose） |
| 7 段仓库层函数体迁入 worker；命令层改一行委托 | `Ccode_vcs_rev`/`Ccode_vcs_walk`/`Ccode_vcs_util` worker |
| `my_init` 接线 + `sync_repo` 增加 repo 自身发布 | index 写侧 worker（DIRC v2 写/stat cache/add stage 收口） |
| build/build_gen 源列表 39 → 40 | 网络协议（https/ssh）、submodule/gitlink、notes/bisect/worktree |
| 输出/退出码/help/`.code` 字节/对象 oid 全部冻结；旧/新差分 ≥100 步 0 差异 | help 迁移/数据驱动、`actions.kdb`、`CODE_ACTION_COUNT` 改动 |
| 本文 + capability note（条目 35 不变） | README/DEVELOPER-GUIDE/AGENTS §5/104 等写域外文档（Lead 集成回填） |

---

## 2. 设计

### 2.1 文件布局与类图（P135 落盘后）

**目录/文件布局**（`src/code/`，只列新增与改动）：

```text
src/code/
  code_vcs.h/.cpp            命令层：run/help + 剩余子命令体 + 7 条一行式薄委托
                             （sync_repo/find_repo/find_index_repo/cmd_init/cmd_read_tree/
                               cmd_ls_files/add_path）
  code_vcs_repo.h/.cpp       新增（build 第 40 个源）：Ccode_vcs_repo
                             = sync_repo（发布 cwd/repo_root/repo_dir）
                             + find_repo / find_index_repo（向上发现，128 深度上限）
                             + cmd_init（--bare/dir，code_vcs_init_bare_repo）
                             + cmd_read_tree / cmd_ls_files（Ccode_vcs_index 只读）
                             + add_path（add 的单路径守卫）
                             （头文件只 forward declare `class Ccode_vcs;`，public 面 = 3 个路径字段 + 11 条方法）
  code_vcs_odb.h/.cpp        对象库（P111，不变）
  code_vcs_refs.h/.cpp       引用层 refs/HEAD/reflog（P111，不变）
  code_vcs_index.h/.cpp      index 编解码（P112，不变，读侧被 repo worker 复用）
  code_vcs_tree.h/.cpp       tree/index 文本/工作区物化/checkout（P115，不变）
  code_vcs_commit.h/.cpp     commit/ident/父链/历史（P115，不变）
  code_vcs_merge.h/.cpp      merge/cherry-pick/rebase 引擎（P116/P117，不变）
  code_vcs_remote.h/.cpp     远程协议（P118，不变；init 骨架的 free function 仍在此）
  code_vcs_gc.h/.cpp         可达性/loose 清理（P119，不变）
  code_vcs_status.h/.cpp     status + merge stage 状态（P120，不变）
  code_vcs_diff.h/.cpp       行 diff（P120，不变）
  code_vcs_pack.h/.cpp       pack 容器（P121/P123/P124，不变）
  code_vcs_gitpack.h/.cpp    git pack 导入/导出（P126/P127，不变）
```

**类图（文字版）**：

```text
Object（src/object/object.h，唯一根）
 ├─ Ccode_vcs                    命令层（run() 分派 + help + 剩余子命令体 + 7 条薄委托）
 │    ├─ 值成员 Ccode_vcs_odb      odb;       对象库
 │    ├─ 值成员 Ccode_vcs_refs     refs;      refs/HEAD/reflog
 │    ├─ 值成员 Ccode_vcs_index    index;     index 编解码（只读）
 │    ├─ 值成员 Ccode_vcs_tree     tree;      树构建/物化/checkout
 │    ├─ 值成员 Ccode_vcs_commit   commit;    身份/父链/log
 │    ├─ 值成员 Ccode_vcs_merge    merge;     merge/cherry-pick/rebase
 │    ├─ 值成员 Ccode_vcs_remote   remote;    本地路径远端协议
 │    ├─ 值成员 Ccode_vcs_gc       gc;        可达性 + loose 清理
 │    ├─ 值成员 Ccode_vcs_status   status;    status + merge stage 状态
 │    ├─ 值成员 Ccode_vcs_diff     diff;      行 diff
 │    ├─ 值成员 Ccode_vcs_pack     pack;      pack 容器
 │    ├─ 值成员 Ccode_vcs_gitpack  gitpack;   git pack 导入/导出
 │    └─ 值成员 Ccode_vcs_repo     repo;      P135 新增（第 13 个）
 └─ Ccode_vcs_repo                仓库层 worker（不实现 deal_cmd、不进动作表、不实现命令分派）
```

- **组合而非继承**：`Ccode_vcs_repo` 直接派生 `Object`；命令对象以**值成员**持有，沿用 P111–P133 的接线方式。
- **不实现 `deal_cmd`、不进动作表**：`vcs` 仍是 `BIT20` 的单一动作，`run()` 的 33 条分派继续在命令层；repo worker 只提供服务方法。
- **worker 不携带输出格式**：`vcs_*` 输出行仍由 worker 方法内的 `printf` 产生（与 P115/P120 的「整体搬移命令体」取舍一致，§6 #4）——保证逐字节冻结。

### 2.2 Ccode_vcs_repo 方法清单（11 条方法 + 3 个路径字段 = 14 条 public 成员）

`code_vcs_repo.h` 只 **forward declare `class Ccode_vcs;`**（不 include `code_vcs.h`，避免头文件环依赖），public 面按落盘顺序如下：

| # | 成员（签名） | 类型 | 来源/职责 |
| --- | --- | --- | --- |
| 1 | `std::string cwd` | 字段 | 进程工作目录（由 `sync_repo` 发布） |
| 2 | `std::string repo_root` | 字段 | 含 `.code` 的工作区根（发现结果） |
| 3 | `std::string repo_dir` | 字段 | `<repo_root>/.code`（发现/初始化结果） |
| 4 | `Ccode_vcs_repo();` | 构造 | 调用 `my_init()` |
| 5 | `~Ccode_vcs_repo();` | 析构 | 空实现（无资源） |
| 6 | `int my_init(void *p = nullptr);` | 生命周期 | `name="Ccode_vcs_repo"`、`alias="code_vcs_repo"`；清空三个路径字段 |
| 7 | `size_t my_size() { return sizeof(Ccode_vcs_repo); }` | 生命周期 | 内联 |
| 8 | `bool find_repo(Ccode_vcs &vcs);` | 发现 | `.code` 专用向上发现（原 [:252-275](../../src/code/code_vcs.cpp)，24 行） |
| 9 | `bool find_index_repo(Ccode_vcs &vcs);` | 发现 | `.git` 或 `.code` 向上发现（原 [:277-305](../../src/code/code_vcs.cpp)，29 行） |
| 10 | `void sync_repo(Ccode_vcs &vcs);` | 发布 | `cwd/repo_root/repo_dir` 发布给 12 个 worker（原 [:66-100](../../src/code/code_vcs.cpp)，35 行） |
| 11 | `int cmd_init(std::vector<std::string> &args, Ccode_vcs &vcs);` | 命令体 | `init [--bare] [dir]`（原 [:307-345](../../src/code/code_vcs.cpp)，39 行） |
| 12 | `int cmd_read_tree(std::vector<std::string> &args, Ccode_vcs &vcs);` | 命令体 | `read-tree [--index <path>]`（原 [:1084-1149](../../src/code/code_vcs.cpp)，66 行） |
| 13 | `int cmd_ls_files(std::vector<std::string> &args, Ccode_vcs &vcs);` | 命令体 | `ls-files [--stage]`（原 [:1151-1199](../../src/code/code_vcs.cpp)，49 行） |
| 14 | `int add_path(const std::string &arg, std::map<std::string, std::string> &changes, Ccode_vcs &vcs);` | 命令体辅助 | `add` 的单路径守卫（原 [:515-575](../../src/code/code_vcs.cpp)，61 行） |

> 计数口径：**11 条方法**（4 条生命周期 + 7 条业务方法）+ **3 个路径字段** = 14 条 public 成员；头文件无私有方法，7 条业务方法整体迁入、命令层各留 1 行委托（§2.3）。**`Ccode_vcs &vcs` 参数**是该 worker 与既有 9 个命令体 worker（`cmd_*(args, vcs)` 的 commit/merge/remote/gc/status/diff/pack/gitpack/tree）一致的上下文入口方式（§2.4）。`code_vcs_init_bare_repo`（remote 所有权）与 `code_vcs_path_split`（tree 所有权）按「原位复用」调用，不随 init 迁入（§2.4）。

### 2.3 薄委托（命令对象保留的入口）

命令层保留 7 个同名入口，全部为**一行式委托**，调用点语义与 P134 完全一致：

```cpp
//code_vcs.cpp —— P135 后（示意，签名以落盘为准）
void Ccode_vcs::sync_repo()                       { this->repo.sync_repo(*this); }
bool Ccode_vcs::find_repo()                       { return this->repo.find_repo(*this); }
bool Ccode_vcs::find_index_repo()                 { return this->repo.find_index_repo(*this); }
int  Ccode_vcs::cmd_init(std::vector<std::string> &a)      { return this->repo.cmd_init(a, *this); }
int  Ccode_vcs::cmd_read_tree(std::vector<std::string> &a) { return this->repo.cmd_read_tree(a, *this); }
int  Ccode_vcs::cmd_ls_files(std::vector<std::string> &a)  { return this->repo.cmd_ls_files(a, *this); }
int  Ccode_vcs::add_path(const std::string &arg, std::map<std::string, std::string> &c)
                                                   { return this->repo.add_path(arg, c, *this); }
```

**为什么不删掉命令层入口**：

1. `code_vcs.cpp` 内 **12 处** `this->find_repo()`（hash-object/cat-file/rev-parse/add/write-tree/branch/tag/commit/checkout/reflog/reset/push）与 2 处 `this->find_index_repo()` 零改动；
2. **9 个既有 worker**（commit/diff/gitpack/gc/merge/pack/remote/status/tree）持有 `Ccode_vcs &vcs` 并调用 `vcs.find_repo()`（19 处）/`vcs.sync_repo()`（2 处，gitpack/remote），删入口会波及整条 worker 链；
3. `run()` 的 33 条分派与 `my_init` 的 5 处 `sync_repo` 调用不变，保证差分 0 差异。

### 2.4 依赖方向与接线

- **接线**：`Ccode_vcs` 以值成员 `repo` 持有（构造时 `my_init` 复位 name/alias/三路径）；`sync_repo()` 把命令对象的 `cwd/repo_root/repo_dir` 同步到 `repo` 的三个字段，然后逐个发布给 12 个既有 worker；`add_path` 需要的 `tree` 等子 worker 由方法参数 `Ccode_vcs &vcs` 取得，命令层不为 repo 单独接指针。
- **依赖方向**：命令层 → repo worker（值成员组合）。但 repo worker 的 7 条业务方法以 `Ccode_vcs &vcs` 为参数，**反向引用命令对象**再取其余子 worker；对象图存在双向边，不是纯 DAG（§6 #1）。
- **与 `Ccode_vcs_remote` 的边界**：`init --bare` 骨架函数 `code_vcs_init_bare_repo` **所有权仍在 P118 的 remote worker**（声明 [code_vcs_remote.h:47](../../src/code/code_vcs_remote.h)、定义 [code_vcs_remote.cpp:343](../../src/code/code_vcs_remote.cpp)，被 `push` 的自动 init 复用 [remote.cpp:1315](../../src/code/code_vcs_remote.cpp)、[:1558](../../src/code/code_vcs_remote.cpp)）；`Ccode_vcs_repo::cmd_init` 只 include `code_vcs_remote.h` 直接调用该自由函数，**不把 remote worker 变成 repo 的值成员、本轮不改 remote 文件**。同理 `code_vcs_path_split`（tree 所有权）等 free helper 原位复用。
- **发布顺序**：`sync_repo` 先更新 repo 自身路径，再逐个发布 12 个 worker 的 `cwd/repo_root/repo_dir`——与 P134 的发布清单逐项一致（新增的 repo 自身发布是唯一增量，不改变任何既有字段）。

### 2.5 build 源列表 39 → 40

| 脚本 | P134 | P135 | 改动 |
| --- | --- | --- | --- |
| [build.ps1](../../ai/code-package/validation/build.ps1) | 39 源 | **40 源** | `$sources` 增加 `src\code\code_vcs_repo.cpp`（与 `code_vcs.cpp` 相邻） |
| [build_gen.ps1](../../ai/code-package/validation/build_gen.ps1) | 39 源 | **40 源** | 同一份源列表同样 +1（两份列表尚未抽公共 `sources.ps1`，见 §6 #7） |

- 编译参数不变：`-std=c++11 -O1 -g0 -Wall -Wextra -Wno-unused-parameter`，`-DWINDOWS_OS=1 -DLINUX_OS=0`；验收标准仍是 **0 error / 0 warning**。
- 源数核对：直接数两份脚本 `$sources` 数组里的 `(Join-Path ...)` 行 = **40**（P134 为 39）；`code_vcs_repo.cpp` 只出现在 `src\code\*.cpp` 源列表里，不新增 include/目录/链接项。

### 2.6 不变式（冻结面）

| 面 | 冻结内容 |
| --- | --- |
| stdout | `vcs_*` 全部输出行（P106–P134 的 613 条 smoke 断言逐字节/正则契约）；本轮**零新增/零改动** |
| 退出码 | 成功 0 / 失败 1；错误行前缀 `vcs_error: ` 照旧（[code_vcs_odb.h:65](../../src/code/code_vcs_odb.h)） |
| help | `vcs help` **79 行**逐字节（init 2 行、read-tree 1 行、ls-files 1 行仍在） |
| `.code/` 布局 | `objects/`、`refs/`、`HEAD`、`index`（文本 L1 / DIRC v2）、`logs/`、`packed-refs`、`MERGE_*`/`CHERRY_PICK_*`/`REBASE_*` 字节格式不变 |
| 对象模型 | SHA-256 envelope、tree/commit/tag payload 字节与 oid 不变（拆分不触碰 odb） |
| 动作 | `vcs`=`BIT20`、动作表/`CODE_ACTION_COUNT`/`deal_cmd` 零改动 |
| 平台 | Windows 分支实测；Linux 分支只编译（`-DWINDOWS_OS=0 -DLINUX_OS=1`）不运行；长路径/UNC/非 ACP 限制沿旧 |

---

## 3. 行数预算

### 3.1 基线（P134 末实测）

- `src/code/code_vcs.cpp` **1,536 行**；`code_vcs.h` **364 行**；26 个 vcs 文件 **20,310 行**；12 个 worker；33 条业务分派 + help；`vcs help` 79 行。

### 3.2 迁出量逐段测算（P134 行号）

| 函数 | P134 行号 | 行数 | 迁入 |
| --- | --- | --- | --- |
| `sync_repo` | :66-100 | 35 | §2.2 #10 |
| `find_repo` | :252-275 | 24 | §2.2 #8 |
| `find_index_repo` | :277-305 | 29 | §2.2 #9 |
| `cmd_init` | :307-345 | 39 | §2.2 #11 |
| `add_path` | :515-575 | 61 | §2.2 #14 |
| `cmd_read_tree` | :1084-1149 | 66 | §2.2 #12 |
| `cmd_ls_files` | :1151-1199 | 49 | §2.2 #13 |
| **合计** | — | **303** | — |

### 3.3 预算表

| 项 | 行数 |
| --- | --- |
| P134 末 `code_vcs.cpp` | 1,536 |
| 迁出 7 段函数体 | **−303** |
| 7 条薄委托回填（约 5 行/条） | +35 |
| `#include "code_vcs_repo.h"` + 值成员 + `my_init`/`sync_repo` 接线 | +5~10 |
| **预计落盘** | **≈1,27x（<1,300 目标达成）** |
| [104 §5.2](104-p107-code-folder-audit.md) 长期目标（run+help 150–200 行） | 未达，顺延 P136+ |
| 新增 `code_vcs_repo.{h,cpp}` | `<!-- LEAD: 回填 repo.h/repo.cpp 行数 -->` |
| `code_vcs.h` | 364 → `<!-- LEAD: 回填最终行数（预计 ±10，含 include/成员/注释） -->` |

> `<!-- LEAD: 回填 code_vcs.cpp 最终行数（目标 <1,300）、code_vcs.h 行数、28 个 vcs 文件总行数 -->`

---

## 4. 使用示例（行为不变）

以下命令与输出用 **P134 末共享 `code_cli.exe`** 实测（2026-12-01 14:2x，`E:\github\iwant_tmp\p135doc\ex3`；示例中的 `D:\tmp\...` 只是路径示意，**输出行文本**为逐字实测），P135 拆分后必须逐字节一致（§5.2 差分判据）。

### 4.1 `init`（普通工作区仓库）

```text
D:\tmp\repo>code_cli.exe vcs init .
vcs_init=ok repo=D:\tmp\repo            ← 输出：仓库根绝对路径
```

- `init` 幂等：对已初始化目录再跑一次，输出相同、`.code` 骨架不重写（[remote.cpp:343-382](../../src/code/code_vcs_remote.cpp) 的 `if (!code_vcs_file_exists(head))` 保护）。
- `[dir]` 省略时用 `this->cwd`；相对路径先 `code_vcs_join(cwd, dir)` 再 `code_vcs_normalize`（[code_vcs.cpp:329-331](../../src/code/code_vcs.cpp) 迁移前实现）。

### 4.2 `init --bare`（远端骨架）

```text
D:\tmp>code_cli.exe vcs init --bare bare.git
vcs_init=ok repo=D:\tmp\bare.git bare=1
```

骨架与工作区仓库同布局（`--bare` 只表示「不打算放工作区」）：`bare.git/.code/` 下有 `objects/`、`refs/heads/`、`HEAD`、`index`（空）。`push` 到不存在的远端路径时会先自动 `init --bare`（[remote.cpp:1315](../../src/code/code_vcs_remote.cpp)），复用同一骨架函数。

### 4.3 子目录发现（`find_repo` vs `find_index_repo`）

在仓库根建 `sub/deep`，从 `sub/deep` 执行（cwd 在子目录，命令仍作用于仓库根）：

```text
D:\tmp\repo\sub\deep>code_cli.exe vcs status
vcs_status=ok untracked=0 modified=0
D:\tmp\repo\sub\deep>code_cli.exe vcs read-tree
vcs_read_tree=ok entries=1 source=text
D:\tmp\repo\sub\deep>code_cli.exe vcs ls-files
vcs_ls_files_line 100644 <64hex> a.txt
vcs_ls_files=ok files=1
```

- 普通命令走 `find_repo`：只认 `.code`；`read-tree`/`ls-files` 走 `find_index_repo`：`.git` 或 `.code` 都算仓库根（[code_vcs.h:353-354](../../src/code/code_vcs.h)）。
- 向上遍历深度上限 `CODE_VCS_MAX_DEPTH`=128；到根仍无仓库时报 `vcs_error: not a repository (no .git or .code directory from <cwd>)`。

### 4.4 `read-tree`

```text
D:\tmp\repo>code_cli.exe vcs read-tree
vcs_read_tree=ok entries=1 source=text        ← 默认索引：.git/index 优先，回退 .code/index；文本 L1 → source=text
D:\tmp\repo>code_cli.exe vcs read-tree --index .git/index
vcs_read_tree=ok entries=N source=git         ← 显式 DIRC v2/v3（sha1/sha256 自动判）→ source=git
```

错误面（退出 1、stdout 为空、错误在 stderr）：

```text
vcs_error: invalid index: bad magic: not DIRC (and not a text L1 index)
vcs_error: invalid index: can not read file: <abs>\no_such_index
vcs_error: not a repository (no .git or .code directory from <cwd>)
```

### 4.5 `ls-files` / `--stage`

```text
D:\tmp\repo>code_cli.exe vcs ls-files
vcs_ls_files_line 100644 <64hex> a.txt
vcs_ls_files=ok files=1
D:\tmp\repo>code_cli.exe vcs ls-files --stage
vcs_ls_files_line 100644 <64hex> 0 a.txt     ← 第 3 列是 merge stage（0=正常，1/2/3=冲突态）
vcs_ls_files=ok files=1
```

- `--stage` 之外的参数一律 `vcs_error: unknown option:` + `usage: ls-files [--stage]`（[code_vcs.cpp:1162-1170](../../src/code/code_vcs.cpp) 迁移前实现）。

### 4.6 `vcs help` 中与本轮相关的 4 行（冻结）

```text
  init [dir]              create the .code repository skeleton
  init --bare [dir]       create the .code skeleton without a work tree (remote side)
  read-tree [--index <path>]  read a git index (v2/v3) or the text .code/index, print the entry count
  ls-files [--stage]      list index entries as mode oid [stage] path
```

> 这 4 行仍由命令层 `cmd_help()` 输出，**不随仓库层迁入 worker**（§6 #3）；这是「help 未迁」的显式取舍，换来 `vcs help` 79 行逐字节冻结、差分无需排除 help 步。

---

## 5. 验证

### 5.1 官方门禁（Lead 回填）

| 门禁 | P134 冻结值 | P135 期望 | 实测 |
| --- | --- | --- | --- |
| [build.ps1](../../ai/code-package/validation/build.ps1) | 39 源 0 error / 0 warning | **40 源 0 error / 0 warning** | `<!-- LEAD: build 结果（40 源） -->` |
| [build_gen.ps1](../../ai/code-package/validation/build_gen.ps1) | 39 源 0 error / 0 warning | **40 源 0 error / 0 warning** | `<!-- LEAD: build_gen 结果（40 源） -->` |
| [smoke.ps1](../../ai/code-package/validation/smoke.ps1) | **613/613** | **613/613 不变**（0 条新断言） | `<!-- LEAD: pass=613 fail=0 -->` |
| [roundtrip.ps1](../../ai/code-package/validation/roundtrip.ps1) | `roundtrip=ok steps=7` | 不变 | `<!-- LEAD: roundtrip 结果 -->` |
| [vcs_oracle.ps1](../../ai/code-package/validation/vcs_oracle.ps1) | ok | 不变（拆分不碰对象字节） | `<!-- LEAD: oracle 结果 -->` |
| `action_diff.py` | 20/20/20 | 不变（动作表零改动） | `<!-- LEAD: action_diff 结果 -->` |
| capability | 35/35/0/0 | **35/35/0/0**（note 追加，条目数不变） | 本文 §5.4 已实测 |
| Linux 分支 | 编译 0 warning | 改动 `.cpp` 编译 0 warning | `<!-- LEAD: Linux 编译结果 -->` |

### 5.2 旧/新差分：≥100 步 0 差异

**方法**（沿用 P120 的强冻结口径，[117 §4.3](117-p120-status-diff-workers.md)）：

1. 保留 P134 构建的 `code_cli.exe` 为 `code_cli_old.exe`（实现轮隔离副本，不覆盖共享 `code_cli.exe`）；
2. 用 P135 源构建新 exe，在 `%TEMP%` 建两个独立仓库，跑**同一命令序列（≥100 步）**；
3. 每步收集 stdout、stderr、退出码、新生成 64-hex oid 与 `.code/` 文件字节，逐字节 diff；
4. 判据：**differences=0**；**不排除 `vcs help` 步**（本轮 help 零改动）；
5. 覆盖：`init`/`init --bare`/子目录发现/`read-tree`（默认、`--index`、坏 index、缺文件）/`ls-files`（默认、`--stage`、冲突态 stage）/`add`（文件、目录、不存在路径、符号链接、仓库内部路径）/其余 P106–P134 子命令序列。

**实现轮自测**：`<!-- LEAD: split6-worker 旧/新差分命令步数与 differences（预期 ≥100 步、0 差异） -->`

**覆盖边界（如实）**：差分只证明命令序列级行为一致，不覆盖并发（同 ref 两进程）、崩溃窗口、平台差异（Linux 未运行）、交互式输入（无）。

### 5.3 既有 smoke 断言（与本轮直接相关的冻结面）

| `Check` 标签 | 行号 | 断言要点 |
| --- | --- | --- |
| `vcs init` | [smoke.ps1:1263](../../ai/code-package/validation/smoke.ps1) | `vcs_init=ok repo=` |
| `vcs init bare` | [:1558](../../ai/code-package/validation/smoke.ps1) | `vcs_init=ok .*bare=1` |
| `vcs read-tree text` | [:1411](../../ai/code-package/validation/smoke.ps1) | `vcs_read_tree=ok entries=1 source=text` |
| `vcs ls-files stage` | [:1413](../../ai/code-package/validation/smoke.ps1) | `vcs_ls_files_line 100644 <64hex> 0 a.txt` + `files=1` |
| `vcs read-tree corrupt` | [:1417](../../ai/code-package/validation/smoke.ps1) | 非 0 + `vcs_error: invalid index` |
| `vcs read-tree missing` | [:1419](../../ai/code-package/validation/smoke.ps1) | 非 0 |
| `vcs conflict stages` | [:1442](../../ai/code-package/validation/smoke.ps1) | `ls-files --stage` 输出 stage 1/2/3 三行 |

- 另外 `status`/`add`/`commit`/`log`/`checkout`/`merge`/`push`/`fetch`/`clone`/`reset`/`gc` 等 **600 余条断言**全部间接依赖 `find_repo`/`sync_repo`/`add_path` 的行为，是拆分正确性最强的回归证据。
- 本轮**不新增** `Check`（拆分轮不加断言的理由同 P120：输出逐字节冻结，旧断言本身即证据）。

### 5.4 文档轮实测（2026-12-01）

- **capability.json**：`vcs-object-store` 的 `note` 末尾追加 `; P135 repo worker`，条目 **35 不变**；
  `python -c "import json; json.load(...)"` 通过（`items=35`）；`python ai\code-package\tools\capability_check.py`
  → **`capability=ok total=35 supported=35 partial=0 planned=0`**（本文档轮实测，2026-12-01）。
- **doc_links**：`python ai\code-package\tools\doc_links_check.py` → **`doc_links=ok files=137 links=2985`**（本文写出后实测，无 broken；Lead 集成后复跑）。
- **只读基线**：26 个 vcs 文件 20,310 行、`code_vcs.cpp` 1,536、`code_vcs.h` 364、12 worker、33 业务分派、help 79 行、smoke `Check` 613、build 39 源（§1.1）。
- **未做**：未改任何 `src/`、未覆盖共享 `code_cli.exe`、不执行 git。

### 5.5 待 Lead 回填清单

1. build/build_gen **40 源 0 error / 0 warning** 官方结果；
2. smoke **613/613**（本轮 0 条新断言）；
3. 旧/新 exe 差分官方结果（命令步数 ≥100、`differences=0`、help 不排除）；
4. `code_vcs.cpp`/`code_vcs.h`/`code_vcs_repo.{h,cpp}` 最终行数（§3.3）；
5. `Ccode_vcs_repo` 落盘 `.h` 与 §2.2 的 14 条 public 成员（3 字段 + 11 方法）逐条核对（签名/顺序微调以代码为准）；
6. `action_diff` 20/20/20、`vcs_oracle.ps1`、`roundtrip.ps1`、Linux 分支编译结果；
7. `doc_links` broken=0 与 capability note 集成后复查（35/35/0/0）；
8. README/DEVELOPER-GUIDE/AGENTS §5/104/131 §5 的 smoke 613、文档索引 01–132、下一轮建议统一回填；
9. commit 信息（一行英文 ≤72 字符）与 tag（`code-package-p135`，是否推送由 Lead/用户决定）。

---

## 6. 限制（如实）

1. **worker 反向引用命令对象（本轮未打破）**：7 条迁出方法都以 `Ccode_vcs &vcs` 为参数取 `cwd`/`repo_root`/子 worker；同时既有 worker 仍以 `Ccode_vcs &vcs` 为上下文调用 `vcs.find_repo()`（grep 19 处）与 `vcs.sync_repo()`（2 处）。因此 `Ccode_vcs_repo` **不是可独立复用的自包含组件**，对象图命令对象 ↔ worker 仍有双向边；真正库化需要纯接口（路径/回调）而非命令对象参数，顺延 P136+（[117 §5 #18](117-p120-status-diff-workers.md)）。
2. **plugin/worker 反向引用**：`Ccode`（命令对象/插件入口）每次 `vcs` 动作构造 `Ccode_vcs`（[code.cpp:654-659](../../src/code/code.cpp)），`Ccode_vcs` 再组合 13 个 worker；worker 又回调 `Ccode_vcs`。本轮只搬函数体，不调整这条既有装配链；动作表、`deal_cmd`、`REGISTER_OBJECT_CLASS(Ccode)` 均未动。
3. **help 未迁**：`vcs help` 79 行仍在 `Ccode_vcs::cmd_help()`（含 init 2 行/read-tree 1 行/ls-files 1 行）。取舍：help 与业务同文件的历史问题未解，但换来 help 逐字节冻结；help 数据驱动（`help_text.kdb` 模式）与迁移顺延。
4. **worker 里仍有 `printf`**：为逐字节冻结，搬移的是**整个命令体**（含输出行），不是「内核 + 命令层保留全部输出」；这与 P115/P120 的取舍一致，worker 因此不是纯计算层。
5. **`sync_repo` 仍是手工逐 worker 发布**：新增 worker 必须同时改 `my_init` 与 `sync_repo` 两处；没有注册表/自动发现，漏一处即路径为空（现有 13 个 worker 靠人工核对）。抽象注册表顺延。
6. **行数仍超长期阈值**：预计落盘 ≈1,27x 行，达成本轮 <1,300 预算，但离 [104 §5.2](104-p107-code-folder-audit.md) 的「run+help ≈150–200 行」仍远；`run()` 参数解析、`cmd_add` 等命令体、`rev-list`/`rev` worker 顺延 P136+。
7. **两份 build 源列表未抽公共文件**：`build.ps1`/`build_gen.ps1` 各自 40 源，重复维护；P107/P120 建议的 `sources.ps1` 仍未落地。
8. **差分/单测固化仍未落地**：旧/新差分脚本仍停留在 `%TEMP%`，未固化为 `ai/code-package/validation/vcs_split_diff.ps1`（P115/P120 §6 连续建议）；worker 单测（`CODE_VCS_REPO_TEST` guarded main）未加。
9. **平台边界沿旧**：Windows 分支实测、Linux 只编译；长路径（未用 `\\?\`）、非 ACP 字符、UNC 路径在部分操作可能失败（沿 AGENTS §8）。
10. **写域外文档未同步**：README/DEVELOPER-GUIDE/AGENTS §5/104/131 的 613、文档索引 01–132 由 Lead 集成时统一回填。

---

## 7. P136 建议

1. **远程写侧 packed（最高优先）**：P132 已让 fetch/clone 直读远端 `objects.pack`、P133 补上 lease 守卫，但 push 新对象**仍写 loose**（[remote.cpp:43-47](../../src/code/code_vcs_remote.cpp) 注释明示）；131 §4 未实现清单把「远程写侧 packed」列为 P2。可复用 `Ccode_vcs_pack` 写侧增量 append + 远端 `objects.pack.idx` 重写，保持 oid 不变。
2. **status/diff 再收口**：把 `run()` 的参数解析、`cmd_rev_list`/名称解析（`Ccode_vcs_rev`/`Ccode_vcs_walk`）、以及 status/diff worker 内剩余输出行继续收口；对齐 104 §5.2 的 10 worker 目标（现状还差 Rev/Walk/Util）。
3. **submodule/gitlink**：index 160000 模式 + 嵌套 `.code`/`.git` 发现（扩展 `find_index_repo`）；131 §4 列为 P2，本轮 repo worker 抽出后 `find_index_repo` 有了单一落点，边际成本更低。
4. **工程化**：把 `build.ps1`/`build_gen.ps1` 的重复源列表抽成 `sources.ps1`（[117 §6 #5](117-p120-status-diff-workers.md)）；把旧/新差分固化为 `vcs_split_diff.ps1`（旧 exe 缺失时 skipped），纳入 `tools_check`。
5. **可选**：`Ccode_vcs_util`（hex/原子写/临时文件/错误行 free function）从 odb 头与命令层抽出；help 数据驱动迁移（复用 `help_text.kdb` 模式）。
6. **不建议**本轮顺带做：网络协议（https/ssh）与 SHA-1 全链路——传输层/认证与固定 SHA-256 对象库是独立工程（131 §4 P1/P3）。

---

## 8. 版本

| 项 | 值 |
| --- | --- |
| 轮次 | **P135**（`Ccode_vcs_repo` worker 拆分：新增第 13 个 vcs worker，迁出 sync_repo/find_repo/find_index_repo/cmd_init/cmd_read_tree/cmd_ls_files/add_path 共 7 段 303 行；命令层一行薄委托；输出/help/退出码/`.code` 字节全冻结；build 39→40；目标 code_vcs.cpp <1,300） |
| 实现提交 | `<!-- LEAD: 回填 commit（一行英文 ≤72 字符） -->` |
| tag | `<!-- LEAD: code-package-p135（是否推送由 Lead/用户决定） -->` |
| 修改（实现，写域外） | `src/code/code_vcs_repo.h/.cpp`（新增）、[code_vcs.cpp](../../src/code/code_vcs.cpp)（1,536 → `<!-- LEAD -->`，7 条委托）、[code_vcs.h](../../src/code/code_vcs.h)（364 → `<!-- LEAD -->`）、[build.ps1](../../ai/code-package/validation/build.ps1)/[build_gen.ps1](../../ai/code-package/validation/build_gen.ps1)（39→40 源） |
| 修改（本文写域） | [capability.json](../../ai/code-package/validation/capability.json)：`vcs-object-store` note 追加 `; P135 repo worker`（条目 **35 不变**） |
| 新增（文档，写域） | `doc/code-database/132-p135-repo-worker.md`（本文） |
| capability_check | **`capability=ok total=35 supported=35 partial=0 planned=0`**（本文档轮实测，2026-12-01） |
| doc_links_check | `doc_links=ok files=137 links=2985`（本文写出后实测，无 broken；Lead 集成后复跑） |
| build | `<!-- LEAD: 0 error / 0 warning（40 源） -->` |
| build_gen | `<!-- LEAD: 0 error / 0 warning（40 源） -->` |
| smoke | `<!-- LEAD: pass=613 fail=0 -->` |
| 旧/新差分 | `<!-- LEAD: ≥100 命令步 0 差异（help 不排除） -->` |
| roundtrip / oracle / action_diff | `<!-- LEAD: roundtrip=ok steps=7 / vcs_oracle=ok / action_diff 20/20/20 -->` |
| Linux 分支 | `<!-- LEAD: 改动 .cpp 编译 0 warning（x86_64-linux-musl，只编译不运行） -->` |
| 平台 / C++ 标准 | Windows 实测、Linux 只编译；C++11；Zig clang 构建（AGENTS §5） |

---

## 附录 A：P135 契约速查

| 面 | 契约 |
| --- | --- |
| 新类 | `Ccode_vcs_repo`（派生 `Object`，不实现 `deal_cmd`、不进动作表） |
| 新文件 | `src/code/code_vcs_repo.h` + `code_vcs_repo.cpp`（build 第 40 个源） |
| 迁出 | `sync_repo`/`find_repo`/`find_index_repo`/`cmd_init`/`cmd_read_tree`/`cmd_ls_files`/`add_path`（7 段 303 行） |
| 命令层 | 7 个同名一行式薄委托；`run()`/help/`cmd_add` 循环等其余命令体不动 |
| 输出 | 零新增/零改动（`vcs_*` 行、`vcs_error:` 行、退出码、`vcs help` 79 行） |
| 文件格式 | `.code/` 布局、对象字节、oid 全部冻结 |
| 动作 | `vcs`=`BIT20`；`CODE_ACTION_COUNT`/动作表/`deal_cmd` 零改动 |
| 构建 | build/build_gen 各 39 → 40 源；0 error / 0 warning |
| 回归 | smoke 613/613 不变；旧/新差分 ≥100 步 0 差异（help 不排除） |
| capability | 条目 35 不变；`vcs-object-store` note 追加 `; P135 repo worker` |

## 附录 B：迁移对照（P134 行号 → P135 归属）

| P134 位置（`code_vcs.cpp`） | P135 归属 | 命令层保留 |
| --- | --- | --- |
| `my_init` 中的 repo 接线（[:19-53](../../src/code/code_vcs.cpp)） | 命令层 `my_init` 仍调 `sync_repo()`；repo worker 的 `my_init` 初始化自身 name/alias/路径 | 是（接线） |
| `sync_repo` [:66-100](../../src/code/code_vcs.cpp) | `Ccode_vcs_repo::sync_repo`（§2.2 #10） | 一行委托 |
| `find_repo` [:252-275](../../src/code/code_vcs.cpp) | `Ccode_vcs_repo::find_repo`（§2.2 #8） | 一行委托 |
| `find_index_repo` [:277-305](../../src/code/code_vcs.cpp) | `Ccode_vcs_repo::find_index_repo`（§2.2 #9） | 一行委托 |
| `cmd_init` [:307-345](../../src/code/code_vcs.cpp) | `Ccode_vcs_repo::cmd_init`（§2.2 #11） | 一行委托 |
| `add_path` [:515-575](../../src/code/code_vcs.cpp) | `Ccode_vcs_repo::add_path`（§2.2 #14） | 一行委托 |
| `cmd_read_tree` [:1084-1149](../../src/code/code_vcs.cpp) | `Ccode_vcs_repo::cmd_read_tree`（§2.2 #12） | 一行委托 |
| `cmd_ls_files` [:1151-1199](../../src/code/code_vcs.cpp) | `Ccode_vcs_repo::cmd_ls_files`（§2.2 #13） | 一行委托 |
| `run()` 分派 [:102-166](../../src/code/code_vcs.cpp)、`cmd_help` [:168-250](../../src/code/code_vcs.cpp) | 命令层不动 | — |
| `Ccode_vcs_index::read_index`（P112）、`Ccode_vcs_tree::walk_add/add_file/rel_from_root`（P115）、`code_vcs_init_bare_repo`（P118，remote.cpp） | 被 repo worker 调用（只读复用，不改实现） | — |
