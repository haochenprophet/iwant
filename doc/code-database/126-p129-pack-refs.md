# 126 P129：`.code/packed-refs` 写侧（`vcs pack-refs` + loose 优先读合并）

> **轮次**：P129 = P128（[125-p128-git-index-export.md](125-p128-git-index-export.md)）之后的续轮。
> P128 已经让 `export-git --packed-refs` 把 refs 写进**目标 git 仓库**的 `.git/packed-refs`，
> 但 `.code` 仓库**自己的 refs 仍然是每分支/标签一个 loose 文件**：没有 `.code/packed-refs` 写侧，
> 也没有读侧（P127 曾设计读侧，但 [124 附录 D](124-p127-export-git.md) 明确列为「未实现」）。
> 本轮补齐两端：**`vcs pack-refs [--prune]` 把 refs/heads + refs/tags 排序折叠成单文件**，
> **所有 refs 读取 API 改成 packed 先读、loose 覆盖（loose 优先）**，`--prune` 删除已折叠的 loose ref
> 文件与空目录。目标：refs 形态收敛后，P0–P128 的全部 `vcs_*` 输出、退出码、对象 oid 与工作区行为**不变**，
> 且 **gc/repack 的可达性根不会因 packed 而丢失**（否则 prune 后 gc 会删活对象）。
> **任务**：`.code` refs 写侧补完（P128 §6 #1 的建议原文，[125 §6 :870-875](125-p128-git-index-export.md)），
> 对齐 [ai/kb/29-git-internals-kb.md:241-274](../../ai/kb/29-git-internals-kb.md) 的 packed-refs 格式与
> 「loose 缺失时回退、loose 优先」解析顺序。
> **写域**：本文只新增本文件；[capability.json](../../ai/code-package/validation/capability.json) 只在
> `vcs-object-store` 的 note 末尾追加 `; P129 pack-refs`（条目数 **35 不变**）。
> `src/code/code_vcs_refs.*`、`code_vcs.cpp`、`code_vcs.h`、[smoke.ps1](../../ai/code-package/validation/smoke.ps1)、
> [build.ps1](../../ai/code-package/validation/build.ps1) 由 P129 实现轮与 Lead 持有，本文只读校准；
> **不执行任何 git 写操作**。
> **口径**：本文是**设计/契约文档**（P129 实现落盘前的合同），§2 的代码行号基于 2026-12-01 P128 末基线
> （`code_vcs_refs.cpp` **658** 行、`code_vcs_refs.h` **71** 行、`code_vcs.cpp` **1,365** 行、
> `code_vcs.h` **303** 行、help **71** 行、smoke **594** 条、build **39 源**、capability **35/35/0/0**）。
> P129 落盘后 refs/command 行号会移动，**以最终代码为准**；实现轮实测、官方 build/build_gen/smoke、
> 往返对拍全部用 `<!-- LEAD: ... -->` 标出（§4/§7/附录 D），由 Lead 回填并校正。
> **输出契约**：P0–P128 冻结的全部 `vcs_*` stdout/stderr、退出码、对象 oid、VSPK/VSPI 容器字节与
> `help` 既有行**全部不变**；新增 `pack-refs` 子命令（输出行见 §2.7）；help 由 **71 → 73 行**
> （pack-refs 2 行说明）；新增 **3 条 smoke 断言**（594 → **597**）、build **39 源不变**（不新增 `.cpp`）、
> capability **35 条不变**。

---

## 0. 结论摘要

1. **一个命令、两个形态**：`vcs pack-refs [--prune]` 把 `refs/heads/*` + `refs/tags/*` 排序写进
   `<repo>/.code/packed-refs`；不带 `--prune` 只写 packed 文件（loose 保持原样），带 `--prune` 再删除
   「值已被 packed 覆盖」的 loose ref 文件与空目录。**HEAD 永不进 packed**（符号引用始终 loose）。
2. **格式对齐 git，对象名保持 SHA-256**：首行 `# pack-refs with: <traits>`，随后
   `<64 hex oid> <refname>` 每行一条，annotated tag 后跟**尽力**的 `^<64 hex peeled>` 行；
   ref 行按 refname 无符号字节序排序（`refs/heads/*` 天然在 `refs/tags/*` 之前），`^` 行紧跟其 tag 行、
   不参与排序（§2.3）。`.git/packed-refs` 的对象名是 40 hex SHA-1（P128），`.code/packed-refs` 是 64 hex
   SHA-256——**文件同格式、不同对象宽度**，两者不可互换。
3. **诚实的 header trait**：`sorted` 恒定；`^` peel 行是「尽力」而非必需，所以
   `peeled` 只在至少写出一条 peel 行时声明，`fully-peeled` 只在**所有 annotated tag 都 peel 成功**时声明；
   peel 失败（对象缺失/超深/成环）→ `vcs_warn` + 该 tag 只有 ref 行 + header 降级，**命令不失败**（§2.3.2）。
4. **原子写复用既有内核**：整份文本先在内存构造（读/排序/peel/校验全部完成后才写），再走
   [`code_vcs_write_file_locked`](../../src/code/code_vcs_odb.cpp)（同目录 `<path>.lock` 独占创建 +
   write + fsync + rename，[code_vcs_odb.cpp:429-461](../../src/code/code_vcs_odb.cpp)）；任何失败旧
   `packed-refs` 与全部 loose ref 保持原样。**loose 删除发生在 packed rename 成功之后**，所以任何时刻
   「packed 或 loose 至少一侧完整」，崩溃可重跑收敛（§2.4）。
5. **`--prune` 双重保护**：删除每个 loose ref 前重读其值并与写入 packed 的值比对，值不同（并发更新）→
   `vcs_warn` 保留不删；删除后自底向上删空目录，**停在 `.code/refs`**（只删其下空目录，不删 refs 本身）。
   `.lock` 文件与 `.code/logs/**`（reflog）不在 prune 范围（§2.4.3）。
6. **读侧合并、loose 优先**：`resolve_rev` / `read_head` / `ref_exists` / `list_refs` /
   `resolve_checkout_target` 全部改成「loose 文件优先，缺失回退 packed」（顺序与 git、
   与 [kb29 :258-274](../../ai/kb/29-git-internals-kb.md)、P126 读 `.git/packed-refs` 一致）；
   **坏 packed 行 fail-closed**（报错退出 1），不静默忽略（§2.5）。
7. **关键安全不变式（gc 安全）**：gc/repack 的可达性根来自 `list_refs("refs/heads|tags|remotes")`、
   `read_head` 与 reflogs（[code_vcs_gc.cpp:96-113](../../src/code/code_vcs_gc.cpp)、
   [:378-395](../../src/code/code_vcs_gc.cpp)）。**只有读侧合并落地，`pack-refs --prune` 后 gc 才会继续把
   packed refs 当根**；否则 prune 掉 loose ref 后 gc 会把活对象判为 unreachable 并删除（§2.9 I2）。
8. **写侧行为不变**：`update_ref_atomic`/`create_ref_locked` 仍只写 loose（父目录自动创建），packed 中
   允许保留过期值；任何一次 `commit/branch/tag/checkout/merge` 之后 loose 覆盖 packed，语义正确，
   下次 `pack-refs` 重新折叠（与 git 的 files backend 一致，§2.4.4）。
9. **受益面是全读链路**：`branch`/`tag` 列表、`rev-parse`/`log`/`rev-list`/`commit`、`checkout`/`reset`/
   `merge`/`cherry-pick`/`rebase`、`fetch`/`clone`、`export-git`、`status`、`gc`/`repack` 全部经
   refs API 自动看到 packed（逐站点清单 §2.6）。P128 的 `export-git` 在 `.code` refs 被折叠后仍能导出
   同样的 refs 集合。**例外**：`push` 读远端旧值仍走 `remote.cpp` 的 loose-only 文件读
   （[remote.cpp:1123](../../src/code/code_vcs_remote.cpp)、[:1198](../../src/code/code_vcs_remote.cpp)），
   推到 packed 远端会绕过 non-ff 保护——列入已知缺口（§5 #12 / §6 #5）。
10. **输出契约**：成功单行 `vcs_pack_refs=ok refs=N peeled=P pruned=R`（N = 写入 packed 的 ref 数、
    P = `^` 行数、R = 删除的 loose ref 文件数，不带 `--prune` 时 R=0）；错误 `vcs_error: <detail>` + exit 1；
    `--prune` 的单条删除失败只 `vcs_warn` 并继续（packed 已完整），exit 0（§2.7）。
11. **兼容性**：P128 末 smoke **594** → **597**（+3 条断言）；build **39 源不变**（读/写都在
    `code_vcs_refs.cpp`，命令层 `code_vcs.cpp` 只加 dispatch + 薄包装 + help）；help **71 → 73**；
    capability **35 条**只改 note；对象库/HEAD/index/worktree/logs 均不被 `pack-refs` 写入（只读对象库）。
12. **与 git `pack-refs` 的差异（先写在前面）**：无 `--all`（本引擎只建模 heads/tags，remotes/imported
    永不折叠）；对象名 64 hex 而非 40 hex；peel 尽力而非必需；**不写 reflog**；`--prune` 保留 reflog；
    无 ref 删除/改名语义（packed 中已不存在的 ref 无法通过本命令删除）；不校验 ref 指向的对象是否存在；
    无 `--dry-run`；不能当 git 兼容仓库文件使用（git 侧 packed-refs 仍由 P128 export-git 写，§5）。
13. **限制**：无 peeled 信息不写 peel 行；无缓存（每次查询读一次 packed 文件，refs 极多时 O(file)）；
    prune 有 read-check-delete 的 TOCTOU 残余窗口；无跨进程锁协议；refs/remotes/**、refs/imported/** 不折叠；
    空仓库写「仅 header」文件；读侧接受任意合法 `refs/*` 名称但写侧只产 heads/tags；
    **push 的远端旧值读取仍 loose-only**（§5 #12）；远端对象传输仍需先 unpack（§5 #11）。
14. **P130 建议**：pack-refs ↔ export-git `--packed-refs` ↔ git 2.45 sha256 的 **round-trip 固化**、
    **git index stat 回写**（P128 index stat 全零的遗留）、**SHA-1 全链路**（原生 object-format=sha1）、
    **submodule/gitlink**；外加 ref 删除/改名、`pack-refs --dry-run`、reflog expire（§6）。

---

## 1. 背景

### 1.1 P128 只给导出的 git 仓库写了 packed-refs，`.code` 自己仍是全 loose

P128 的 `--packed-refs` 写的是**导出目标**的 `<dir>/.git/packed-refs`：
`code_vcs_gitpack_export_write_packed_refs`（[code_vcs_gitpack.cpp:2990-3034](../../src/code/code_vcs_gitpack.cpp)）
构造 `# pack-refs with: peeled fully-peeled sorted\n` + heads/tags 排序行（SHA-1 40 hex）+
annotated tag 的 `^<40 hex peeled>` 行。`.code` 仓库自己的 refs 完全没有 packed 形态：

- 布局只有 loose 文件：`<repo>/.code/refs/heads/<name>`、`refs/tags/<name>`，路径由
  [`Ccode_vcs_refs::ref_path`](../../src/code/code_vcs_refs.cpp)（[:75-78](../../src/code/code_vcs_refs.cpp)）
  直接拼出；
- 读只有 loose 遍历：[`list_refs`](../../src/code/code_vcs_refs.cpp)（[:471-478](../../src/code/code_vcs_refs.cpp)）
  → [`walk_refs`](../../src/code/code_vcs_refs.cpp)（[:480-534](../../src/code/code_vcs_refs.cpp)），
  [`resolve_rev`](../../src/code/code_vcs_refs.cpp)（[:80-127](../../src/code/code_vcs_refs.cpp)）与
  [`read_head`](../../src/code/code_vcs_refs.cpp)（[:129-175](../../src/code/code_vcs_refs.cpp)）只读 loose 文件，
  [`ref_exists`](../../src/code/code_vcs_refs.cpp)（[:394-398](../../src/code/code_vcs_refs.cpp)）只 stat loose；
- 头文件明写缺口：[code_vcs_refs.h:28-35](../../src/code/code_vcs_refs.h)
  `missing behavior: packed-refs, ref delete/rename and remote refs are not here`；
  [code_vcs.h:221-231](../../src/code/code_vcs.h) 的 `Not implemented` 段也写着
  `packed-refs of the .code repository (only export-git writes git packed-refs)`（[:224](../../src/code/code_vcs.h)）。

两条交叉证据：

1. [125-p128-git-index-export.md §5 #4](125-p128-git-index-export.md)（:837-839）把
   `--packed-refs` 的适用范围限定在导出目标，并预告 P129 补 `.code` 侧；
   [125 §6 #1](125-p128-git-index-export.md)（:870-875）就是本轮入口：
   「新增 `vcs pack-refs [--all]`（或 `gc`/`repack` 末尾）把 loose refs 排序合并进 `.code/packed-refs`：
   原子整份重写、annotated tag 保留 `^` peel 行、loose 删除、崩溃后 loose/packed 至少一侧可读；
   与 `update_ref_atomic` 的 lock/rename 语义对齐」。
2. P127 设计稿 §2.7.1 确实设计过 `.code/packed-refs` **读侧**
   （[124-p127-export-git.md:318-352](124-p127-export-git.md)），但 P127 最终交付的附录 D
   （[124 附录 D :935-940](124-p127-export-git.md)）明确：「未实现（本文 §2 相关段落属设计建议，
   非当前行为）：`.code/packed-refs` 读侧、…」。因此 P129 **同时**补读侧与写侧，
   而不是像 [kb29 :241-274](../../ai/kb/29-git-internals-kb.md) 早期规划那样只做「loose 缺失时回退」的读。

### 1.2 为什么要 packed-refs（成本、形态与「读侧才是本体」）

git 在 `gc`/`pack-refs --all` 后把 `refs/heads/*`、`refs/tags/*` 折叠进 `.git/packed-refs`：
loose 是「一个 ref 一个文件 + 多层目录」，refs 多时目录遍历、stat、inode 成本随 ref 数线性增长；
packed 是「一个排序文件 + 二分/线性读」。`.code` 侧同样如此，但**本轮的难点不在写文件**：

- `.code` 的 refs 读者遍布命令层与 worker：branch/tag 列表、`rev-parse`、`log`/`rev-list`、
  `commit`、`checkout`、`reset`、`merge`/`cherry-pick`/`rebase`、`fetch`/`push`/`clone`、
  `export-git`、`status`（`head_tree_files`）、以及最危险的 **`gc`/`repack` 可达性遍历**；
- 只要有一个读站点漏掉 packed 合并，`pack-refs --prune` 之后该功能就会「ref 不存在」；
- 更糟的是 gc：它把 ref 值当可达性根（[code_vcs_gc.cpp:96-113](../../src/code/code_vcs_gc.cpp)、
  [:378-395](../../src/code/code_vcs_gc.cpp)）。若 prune 删掉 loose、gc 又看不见 packed refs，
  gc 会把这些 ref 指向的对象判为 unreachable 并**物理删除**——这是本轮必须用读侧合并堵住的数据安全缺口。

因此 P129 的交付物是「**写侧命令 + 全读站点合并**」两件事，写侧只是入口。

### 1.3 P128 末基线的 refs 读写路径（逐函数）

| 角色 | 位置（P128 末基线） | 现状 | P129 影响 |
| --- | --- | --- | --- |
| ref 路径 | [refs.cpp:75-78](../../src/code/code_vcs_refs.cpp) `ref_path` | `<repo>/.code/<ref>` | 不变（packed 文件也走 `<repo>/.code/packed-refs`） |
| 解析 rev | [refs.cpp:80-127](../../src/code/code_vcs_refs.cpp) `resolve_rev` | HEAD 符号→loose；`refs/...`/短名→loose 文件读 | **改**：loose 缺失回退 packed |
| 读 HEAD | [refs.cpp:129-175](../../src/code/code_vcs_refs.cpp) `read_head` | 符号目标 loose；文件缺失=unborn（[:153](../../src/code/code_vcs_refs.cpp)） | **改**：符号目标 loose→packed 回退；都没有才 unborn |
| reflog 写 | [refs.cpp:177-216](../../src/code/code_vcs_refs.cpp) `append_reflog` | 追加 `<old> <new> <ident>[\t<msg>]` | 不变（pack-refs 不写 reflog） |
| reflog 读 | [refs.cpp:233-314](../../src/code/code_vcs_refs.cpp) `read_reflog` | 解析行、坏行 warn 跳过 | 不变 |
| ref 原子更新 | [refs.cpp:316-392](../../src/code/code_vcs_refs.cpp) `update_ref_atomic` | `.lock` 独占 + reflog 先写 + rename（[:349-390](../../src/code/code_vcs_refs.cpp)） | 不变（仍写 loose） |
| ref 存在 | [refs.cpp:394-398](../../src/code/code_vcs_refs.cpp) `ref_exists` | 只 stat loose | **改**：loose || packed |
| ref 创建 | [refs.cpp:400-423](../../src/code/code_vcs_refs.cpp) `create_ref_locked` | 原子写 loose | 不变 |
| HEAD 写 | [refs.cpp:425-428](../../src/code/code_vcs_refs.cpp) `write_head_atomic` | 原子写 HEAD | 不变 |
| 解析 commit | [refs.cpp:430-469](../../src/code/code_vcs_refs.cpp) `resolve_commit` | `read_head`/`resolve_rev` + obj | 继承合并读 |
| ref 列表 | [refs.cpp:471-478](../../src/code/code_vcs_refs.cpp) `list_refs` → [walk_refs:480-534](../../src/code/code_vcs_refs.cpp) | 只遍历 loose 目录 | **改**：先填 packed，再 loose 覆盖 |
| tag peel | [refs.cpp:536-563](../../src/code/code_vcs_refs.cpp) `peel_tag` | tag 链解到首个非 tag，深度上限 32（[:542](../../src/code/code_vcs_refs.cpp)） | 复用（写 packed 的 `^` 行） |
| 三区文件表 | [refs.cpp:565-588](../../src/code/code_vcs_refs.cpp) `head_tree_files` | `read_head` → commit tree | 继承合并读 |
| checkout 目标 | [refs.cpp:590-641](../../src/code/code_vcs_refs.cpp) `resolve_checkout_target` | 只 stat/读 loose（[:617](../../src/code/code_vcs_refs.cpp)、[:622](../../src/code/code_vcs_refs.cpp)） | **改**：loose→packed 回退 |
| 单文件原子写 | [odb.cpp:429-461](../../src/code/code_vcs_odb.cpp) `code_vcs_write_file_locked` | `.lock` 独占 + fsync + rename | 复用（写 packed-refs） |
| 可达性根 | [gc.cpp:96-113](../../src/code/code_vcs_gc.cpp)（heads/tags/remotes）、[:378-395](../../src/code/code_vcs_gc.cpp)（HEAD + reflogs） | 全部经 refs API | 继承合并读（**安全关键**） |
| git 侧 packed 读 | [gitpack.cpp:1625-1688](../../src/code/code_vcs_gitpack.cpp) `read_packed_refs`、[:1719-1742](../../src/code/code_vcs_gitpack.cpp) `collect_refs` | `#`/`^` 跳过、loose 覆盖 packed | 只读参考（`^` 语义、容错风格） |
| git 侧 packed 写 | [gitpack.cpp:2990-3034](../../src/code/code_vcs_gitpack.cpp) | header + 排序 + `^` peel | 对照物（P129 写 `.code` 侧） |

### 1.4 本轮范围与非目标

| 类别 | 内容 |
| --- | --- |
| **读（`.code` refs）** | 新增 `.code/packed-refs` 解析；`resolve_rev`/`read_head`/`ref_exists`/`list_refs`/`resolve_checkout_target` 合并 packed（**loose 优先**）；`refs/remotes/**`、`refs/imported/**` 若出现在 packed 文件中也按合法 ref 读入 |
| **写（`.code` refs）** | 新增 `pack-refs [--prune]`：heads+tags 排序折叠、annotated tag 尽力 `^` peel、原子整份重写、可选 loose 删除 + 空目录清理、成功行与帮助 |
| **不做** | ref 删除/改名、`refs/remotes|imported|notes|replace` 折叠、`--all`、`--dry-run`、reflog 写入/expire、跨进程锁协议、packed 文件的对象存在性校验、`gc`/`repack` 自动调用 `pack-refs`、git 兼容 packed-refs 文件（git 侧已由 P128 写） |

---

## 2. 设计

### 2.1 文件布局与角色（P128 末基线 → P129 设计改动面）

| 文件 | P128 末（本文实测） | P129 设计 | 角色 |
| --- | --- | --- | --- |
| [code_vcs_refs.h](../../src/code/code_vcs_refs.h) | **71** | +3 个公开方法（`read_packed_refs`/`lookup_ref`/`pack_refs`）+ 契约注释 | packed 格式与合并读的归属层 |
| [code_vcs_refs.cpp](../../src/code/code_vcs_refs.cpp) | **658** | +packed 解析、合并读点、写侧算法、prune | P129 的读写主体（**不新增文件**） |
| [code_vcs.h](../../src/code/code_vcs.h) | **303** | 契约注释 + `cmd_pack_refs` 声明 | 命令对象 API |
| [code_vcs.cpp](../../src/code/code_vcs.cpp) | **1,365** | dispatch 1 行、`cmd_pack_refs` 薄包装、help +2 行 | 命令层（`pack-refs` 不是 action） |
| [smoke.ps1](../../ai/code-package/validation/smoke.ps1) | **594 条** | **+3 = 597** | 门禁断言（§4.2） |
| [build.ps1](../../ai/code-package/validation/build.ps1) | **39 源** | **39 源不变** | 不新增 `.cpp` |

分层沿用 P111/P115/P128 的口径：**格式、原子写、prune 全在 `Ccode_vcs_refs`（refs 层）**，
`Ccode_vcs::cmd_pack_refs` 只做参数解析、`find_repo`、调用 worker、打印成功行，
`Ccode_vcs::run` 只加一行分派（[code_vcs.cpp:102-165](../../src/code/code_vcs.cpp) 的
`repack`（[:153](../../src/code/code_vcs.cpp)）与 `import-git`（[:154](../../src/code/code_vcs.cpp)）之间）。

`Ccode_vcs_refs` 新增接口（设计契约）：

```cpp
//P129: .code packed-refs read side and the pack-refs write command.
//read: missing file is empty, a malformed line is a hard error (gc must not lose roots).
int read_packed_refs(std::map<std::string, std::string> &refs);
int lookup_ref(const std::string &ref_name, std::string &sha);//loose file first, then packed
//write: rebuild .code/packed-refs from the merged heads/tags view; --prune drops the packed loose refs
int pack_refs(bool prune, unsigned int &packed, unsigned int &peeled, unsigned int &pruned);
```

文件级私有 helper（实现细节，不对外）：`packed_refs_path()`、`read_packed_text()`、
`serialize_packed_refs(...)`、`prune_loose_refs(...)`、`remove_empty_ref_dirs(...)`。
不引入新的 `.h/.cpp`，build 源列表不变。

### 2.2 命令面：`pack-refs [--prune]`

```text
usage: pack-refs [--prune]
```

| 参数 | 语义 | 默认 |
| --- | --- | --- |
| （无） | 从合并视图（packed ∪ loose，loose 优先）重建 `.code/packed-refs`；**loose ref 全部保留** | — |
| `--prune` | 折叠成功后，删除值已被 packed 覆盖的 loose ref 文件（`refs/heads/**`、`refs/tags/**`）及其空父目录 | 关 |
| 其它 | `vcs_error: unknown option: <opt>` + `vcs_error: usage: pack-refs [--prune]`，exit 1 | — |

语义要点：

- **全量、幂等**：每次运行都重建整份 packed-refs（不在旧文件上追加），同一仓库连续运行两次输出文件
  **字节相同**、第二次 `pruned=0`；
- **空仓库**：写着「仅 header 行」的合法 packed-refs，输出 `refs=0 peeled=0 pruned=0`，exit 0
  （不因为没 refs 就跳过写文件；文件存在与内容是确定性的，便于测试）；
- **非仓库**：`vcs_error: not a repository (no .code directory from <cwd>)`，exit 1（既有口径）；
- **不带 `--prune` 的默认行为**与 git `git pack-refs`（不带 `--prune`）一致：只写 packed，不动 loose；
- **与 git 的 `--all` 差异**：git 默认只打包 `refs/tags/*`、`--all` 才带 branches；本引擎只建模
  heads/tags 两个可写命名空间，所以**没有 `--all`，恒定打包 heads+tags**（remotes/imported 留在 loose，§5）。

### 2.3 `.code/packed-refs` 文件格式（逐字节）

#### 2.3.1 布局与行语法

```text
# pack-refs with: <traits>                        ← 首行 header（可选，读侧跳过所有 '#' 行）
<64 hex sha256> refs/heads/<name>                 ← heads（refname 字节序）
<64 hex sha256> refs/heads/<name2>
<64 hex sha256> refs/tags/<lightweight-name>      ← 轻量 tag：直接指向 commit/tree/blob，无 '^' 行
<64 hex sha256> refs/tags/<annotated-name>        ← annotated tag：指向 tag 对象
^<64 hex sha256>                                  ← 紧跟其 tag 行：peel 到首个非 tag 对象（尽力）
```

| 要素 | 规则 |
| --- | --- |
| 路径 | `<repo>/.code/packed-refs`（`ref_path` 相对 `.code`；不经过 refs/ 子目录） |
| 编码/行尾 | UTF-8/原始字节；**LF**；文件以 `\n` 结尾；不写 CRLF（读侧容忍行尾 `\r`） |
| header | `# pack-refs with: <traits>`；traits 由 §2.3.2 动态选择；读侧忽略所有 `#` 开头行 |
| ref 行 | **恰好** `<oid> SP <refname>`；oid 为 **64 位小写 hex SHA-256**；refname 必须通过既有 `code_vcs_is_valid_ref_name`（[refs.cpp:29-46](../../src/code/code_vcs_refs.cpp)） |
| peel 行 | `^` + 64 位小写 hex；**紧跟**其所属 ref 行；只对 annotated tag（对象 type == `tag`）写 |
| 排序 | 全部 ref 行按 **refname 无符号字节序**（memcmp 语义，非 locale）全局排序；`refs/heads/` < `refs/tags/` 天然成立；`^` 行不参与排序 |
| 数量 | ref 行数 = heads + tags；同一文件内不允许重复 refname（重复 → 读侧错误，见 §2.5.3） |
| 大小上限 | 读侧整文件上限 `CODE_VCS_MAX_FILE` = 64 MiB（[odb.h:10](../../src/code/code_vcs_odb.h)）；单行 refname 上限 `CODE_VCS_MAX_REF` = 4096（[:14](../../src/code/code_vcs_odb.h)） |

空仓库示例（仅 header；`sorted` 恒在）：

```text
# pack-refs with: sorted
```

#### 2.3.2 header 的诚实 trait 决策

git 的 header trait 语义（`peeled` = 文件**可能**有 `^` 行；`fully-peeled` = 所有 tag ref 都有 `^` 行；
`sorted` = ref 行有序）。P129 的 peel 是「尽力」的（§2.3.3），所以 trait 必须按实际结果声明：

| 条件 | 写出的 header |
| --- | --- |
| 至少 1 个 tag ref 是 annotated tag，且**全部** annotated tag 都成功 peel（轻量 tag 不需要） | `# pack-refs with: peeled fully-peeled sorted` |
| 写了至少 1 条 `^` 行，但存在 peel 失败的 annotated tag | `# pack-refs with: peeled sorted` |
| 没有任何 `^` 行（无 tag / 全是轻量 tag / 全部 peel 失败） | `# pack-refs with: sorted` |

设计理由：peel 失败时若仍写 `fully-peeled`，就等于对 git 工具撒谎；`.code` 的读侧目前不消费 trait
（只跳过 `#` 行），但格式要对得上 git 语义，未来与 git 对拍/被 git 工具读取时不会误导。

#### 2.3.3 annotated tag 的「尽力」`^` 行

- **判定**：对每个 `refs/tags/*` 的 oid，用 `odb.read_object_any(oid, type, payload)`
  （[odb.h:120-121](../../src/code/code_vcs_odb.h)）读类型；`type == "tag"` 才尝试 peel；
- **peel**：复用 [`Ccode_vcs_refs::peel_tag`](../../src/code/code_vcs_refs.cpp)（[:536-563](../../src/code/code_vcs_refs.cpp)）：
  沿 tag payload 的 `object <64hex>` 递归解到**首个非 tag 对象**（tag→tag→…→commit/tree/blob 均可），
  深度上限 32（[:542](../../src/code/code_vcs_refs.cpp)），失败返回 1；
- **轻量 tag**（ref 直接指向 commit/tree/blob）：不写 `^` 行（与 git 一致，轻量 tag 没有 peel 对象）；
- **失败策略（尽力）**：tag 对象缺失/损坏/tag 链超深或成环 → `vcs_warn: can not peel tag: <ref>`，
  该 tag 只写 ref 行、header 按 §2.3.2 降级，**命令仍成功**。理由：`pack-refs` 的职责是收敛 ref 存储，
  不是 fsck；peel 只是给读者的优化信息。代价是「packed-refs 不能当作 tag 链完整性的证据」，写入 §5。
- **不做**：不 peel 到「必须是 commit」；tag 指向 blob/tree 时 `^` 行就是该 blob/tree 的 oid（git 语义如此）。

#### 2.3.4 与 git `pack-refs` 产物逐项对照

| 要素 | `.git/packed-refs`（git / P128 export-git） | `.code/packed-refs`（P129） | 说明 |
| --- | --- | --- | --- |
| header 行 | `# pack-refs with: peeled fully-peeled sorted` | 同格式，trait 动态（§2.3.2） | 读侧都只认 `#` 前缀 |
| ref 行对象名 | 40 hex SHA-1 | **64 hex SHA-256** | `.code` 对象格式是 SHA-256（P106 起） |
| peel 行对象名 | `^<40 hex>` | `^<64 hex>`，尽力 | 失败时缺行 + header 降级 |
| 排序 | refname 字节序 | 同 | 显式 memcmp 语义 |
| loose 优先 | 是（files backend） | 是（P129 读侧） | [kb29 :258-274](../../ai/kb/29-git-internals-kb.md) 的解析顺序 |
| `--all` | 默认只 tags，`--all` 含 branches | 无 `--all`，总是 heads+tags | 本引擎只建模两个命名空间 |
| `--prune` | 删已打包的 loose + 空父目录 | 同（删前比对值；停在 `.code/refs`） | §2.4.3 |
| 写锁 | `<path>.lock` 独占 + rename | 同（复用 `code_vcs_write_file_locked`） | 单文件原子 |
| reflog | 不写 | 不写 | §5 |
| 对象存在性 | 不校验 | 不校验（只校验格式） | §5 |

> **结论**：**文件格式同构、对象宽度不同**。`.code/packed-refs` 不是 `.git/packed-refs` 的替代物，
> 也不能被 git 直接读取使用；P126/P127/P128 的跨仓互操作仍走「翻译层 + 各自 packed-refs」两条独立路径。

### 2.4 写侧算法：`pack_refs(prune, packed, peeled, pruned)`

#### 2.4.1 阶段划分（先读后写、写前全部校验）

```text
cmd_pack_refs(args):
  解析 --prune；未知参数 → usage error(exit 1)
  find_repo() 失败 → not a repository(exit 1)
  → refs.pack_refs(prune, packed, peeled, pruned)
     1. 合并读：heads = list_refs("refs/heads")，tags = list_refs("refs/tags")
        （list_refs 内部 = packed 先填 + loose 覆盖，见 §2.5）
     2. peel：对每个 tags[i] 读对象类型；type=="tag" → peel_tag()；失败记 warn、不写 ^ 行
     3. header = 按 §2.3.2 选择 traits
        text = header
        for heads 顺序：text += oid + " " + refname + "\n"
        for tags 顺序： text += oid + " " + refname + "\n"；成功 peel → text += "^" + peeled + "\n"
        校验：总字节 ≤ 64 MiB；refname 合法；无重复
     4. 原子写：code_vcs_write_file_locked(<repo>/.code/packed-refs, text)
        失败 → vcs_error: can not write packed refs: <path>（旧 packed + 全部 loose 不动）exit 1
     5. prune（仅 --prune，且必须在 4 成功之后）：
        对 heads/tags 里每个 ref：loose 文件存在 → 重读、trim、与 packed 值比较
          相同 → remove(file)，pruned++
          不同 → warn "loose ref changed, kept: <ref>"（不删）
        → remove_empty_ref_dirs()：自底向上删空父目录，停在 <repo>/.code/refs
  → printf("vcs_pack_refs=ok refs=%u peeled=%u pruned=%u\n", packed, peeled, pruned)
```

关键顺序不变式：

1. **peel/序列化失败在前**：读对象库、peel、header、文本构造全部在第一个写字节之前完成；
   packed 文件不会被写成半截（单文件 `.lock`+rename 本身也是原子的）；
2. **loose 删除在 packed rename 之后**：先让新 packed 落盘，再删 loose；反过来会在崩溃窗口里丢 ref；
3. **prune 不参与 packed 内容**：prune 只是清理，失败不影响 packed 正确性；
4. **不写对象库/HEAD/logs/index/工作区**：pack_refs 只改 `.code/packed-refs` 与（可选）loose ref 文件。

#### 2.4.2 崩溃/中断矩阵（任何进度都可读、可重跑收敛）

| 崩溃点 | 磁盘状态 | 读取是否正确 | 重跑 |
| --- | --- | --- | --- |
| 阶段 1–3（读/peel/构造） | 无任何变化 | 是 | 幂等 |
| 阶段 4 写 `.lock` 中 | 旧 `.packed-refs` + 全部 loose；可能残留 `.lock` | 是（loose 权威） | `.lock` 需人工清理或实现「已存在则报 locked」 |
| 阶段 4 fsync 后、rename 前 | 同上 | 是 | 同上 |
| 阶段 4 rename 后、阶段 5 前 | **新 packed + 全部 loose**（同值，loose 优先=同值） | 是 | `--prune` 重跑会继续清理 |
| 阶段 5 prune 中 | 新 packed + 部分 loose（剩余同值） | 是 | 重跑收敛，`pruned` 为剩余数 |
| 阶段 5 删空目录中 | 同值/剩余目录 | 是 | 重跑继续清理 |

> 由于「loose 覆盖 packed 且值相同」，阶段 4 之后的中间态语义等价于已完成；不存在「ref 暂时消失」
> 或「指向旧值」的窗口。

#### 2.4.3 `--prune` 的删除规则与空目录清理

- **候选集合**：合并视图里的 `refs/heads/**` 与 `refs/tags/**`（writer 只产这两个命名空间）；
- **值比对保护**：删除前重新读 loose 文件并 `trim`，只有「等于本次写入 packed 的 oid」才删；
  不相等说明有并发更新（`commit`/`branch`/`tag`/`fetch` 写了新 loose 值）→ `vcs_warn` + **保留**；
- **`.lock` 不处理**：`walk_refs` 本来跳过 `.lock`（[refs.cpp:509](../../src/code/code_vcs_refs.cpp)），
  prune 同样只按精确 ref 路径操作；
- **空目录**：删除 ref 文件后，从其父目录开始自底向上尝试删除**空目录**，**停在 `<repo>/.code/refs`**
  （不删 `refs` 本身，也不删 `.code`）。例：删 `refs/heads/feature/x` 后依次删
  `refs/heads/feature`、`refs/heads`（若空），`refs` 保留。与 P122 fetch `--prune` 的
  `code_vcs_remote_remove_empty_parents`（[remote.cpp:623-636](../../src/code/code_vcs_remote.cpp)，
  「stop_dir 本身不删」）同一设计思路，但 refs 层需要自己的本地实现（该 helper 是 remote.cpp 文件内静态函数）；
- **不删 reflog**：`.code/logs/**` 保持（pack-refs 不是 ref 删除；reflog expire 是 P130 的事）；
- **不删非 heads/tags**：`refs/remotes/**`、`refs/imported/**` 的 loose 文件不动（§5）。

#### 2.4.4 与现有写路径的配合（packed 允许过期值）

`update_ref_atomic`/`create_ref_locked`（[refs.cpp:316-423](../../src/code/code_vcs_refs.cpp)）**不改**，
仍按 loose 写（父目录自动建）。于是：

- `pack-refs --prune` 后执行 `commit`/`branch`/`tag`/`merge` → 新 loose 值出现，packed 里的旧值被 **loose 覆盖**，
  读取正确（§2.5）；
- 下一次 `pack-refs` 以合并视图重建 packed，旧值被新值替换（**整份重写**，不会残留过期行）；
- `update_ref_atomic` 写 reflog 在 rename 之前（[:371-384](../../src/code/code_vcs_refs.cpp)），
  所以即使 packed/loose 的中间态，reflog 也保留 ref 历史（gc 的 reflog 根不受影响）。

### 2.5 读侧合并（loose 优先）

#### 2.5.1 新增方法

```cpp
//parse <repo>/.code/packed-refs; a missing file is an empty map (not an error),
//a malformed line is an error (return 1) so callers fail closed
int Ccode_vcs_refs::read_packed_refs(std::map<std::string, std::string> &refs);

//loose file first (existing behavior), fall back to packed when the loose file is missing
int Ccode_vcs_refs::lookup_ref(const std::string &ref_name, std::string &sha);
```

`lookup_ref` 是所有「单 ref 解析」的统一入口（`resolve_rev`、`read_head` 的符号目标、
`resolve_checkout_target` 都改用它），保证 **loose 优先** 顺序只实现一次。

#### 2.5.2 解析规则（读侧）

| 行 | 处理 |
| --- | --- |
| 空行 / 仅 `\r` | 跳过 |
| `#` 开头 | 跳过（header/trait；P129 不解释 trait，保留未来校验空间） |
| `^<64hex>` | 校验 64 hex；**必须紧跟一条 ref 行**（记录「上一条是 ref」状态）；否则 `invalid packed refs line` |
| `<oid> SP <refname>` | `oid` 必须 64 hex（大写统一 lower）；refname `trim` 后必须通过 `code_vcs_is_valid_ref_name`；重复 refname → 错误 |
| 其它 | `vcs_error: invalid packed refs line: <path>`，返回 1 |
| 文件不存在 | 空 map、返回 0（P0–P128 的仓库没有该文件，必须零影响） |
| 文件打不开/超 64 MiB | `can not read packed refs: <path>` / `packed refs too large (max 64 MiB): <path>`，返回 1 |

**fail-closed 的理由**：packed-refs 是唯一真相文件时，静默跳过坏行等于「ref 凭空消失」——轻则
`rev-parse` 报 unknown revision，重则 gc 把对象判为不可达而删除。所以读侧只把「文件不存在」视为空表、
把 `#`/`^` 行按注释/peel 语义处理，**其余无法解析的行一律报错**。`<oid> SP <refname>` 的 SP 分隔沿用
git 行格式（[kb29 :250-256](../../ai/kb/29-git-internals-kb.md)）。

#### 2.5.3 各读取 API 的合并语义

| API（P128 末位置） | P129 语义 | 调用者（§2.6） |
| --- | --- | --- |
| `resolve_rev`（[refs.cpp:80-127](../../src/code/code_vcs_refs.cpp)） | HEAD 符号目标：loose → packed；`refs/...`/短名：loose → packed；detached HEAD 直接返回 oid；都没有 → `-1` | rev-parse、resolve_commit、commit/log |
| `read_head`（[:129-175](../../src/code/code_vcs_refs.cpp)） | 符号 HEAD 的目标：loose 优先 → packed；两侧都无 → unborn（返回 0 + 空 sha）；detached（返回 1）不变 | branch/tag/commit/checkout/reset/merge/gc/export |
| `ref_exists`（[:394-398](../../src/code/code_vcs_refs.cpp)） | `loose || packed`（用于「已存在」判定：branch/tag 重名、fetch 冲突） | branch/tag/fetch/push |
| `list_refs`（[:471-478](../../src/code/code_vcs_refs.cpp)） | 先读 packed 填 map（只填 prefix 匹配的），再 `walk_refs` 遍历 loose 覆盖；目录不存在但 packed 有 → 也返回 packed | branch/tag 列表、gc、remote、export-git |
| `resolve_checkout_target`（[:590-641](../../src/code/code_vcs_refs.cpp)） | 短名 → `refs/heads/`：loose 优先 → packed；`code_vcs_file_exists` 检查改为「loose 或 packed 存在」 | checkout/reset/merge |
| `peel_tag`（[:536-563](../../src/code/code_vcs_refs.cpp)） | 不变（只读对象库） | tag 列表、export-git、pack-refs |
| `head_tree_files`/`resolve_commit` | 通过 `read_head`/`resolve_rev` 自动继承 | status/diff/commit/merge |

**不缓存**：每次 API 调用读一次 packed 文件（文件通常很小；repo 命令不是高频循环）。理由：
`.code` 的写路径（loose/rename）不经过缓存失效协议，缓存会引入陈旧状态；正确性优先于速度。
代价写入 §5（refs 极多时 O(file) per lookup）。

### 2.6 读站点清单（只有经 refs API 才自动受益）

| 命令/功能 | 代码位置 | 用到的 refs API | `pack-refs --prune` 后 |
| --- | --- | --- | --- |
| `branch` 列表/建分支 | [code_vcs.cpp:661-727](../../src/code/code_vcs.cpp)（list [:700](../../src/code/code_vcs.cpp)、exists [:719](../../src/code/code_vcs.cpp)、create [:724](../../src/code/code_vcs.cpp)） | list_refs/ref_exists/create_ref_locked | 列表与重名判定不变（packed 可见） |
| `tag` 列表/建 tag | [code_vcs.cpp:729-849](../../src/code/code_vcs.cpp)（list [:784](../../src/code/code_vcs.cpp)、peel [:790](../../src/code/code_vcs.cpp)、exists [:808](../../src/code/code_vcs.cpp)、create [:815](../../src/code/code_vcs.cpp)/[:845](../../src/code/code_vcs.cpp)） | list_refs/peel_tag/ref_exists | 列表 peel 结果不变（peel 读对象库） |
| `rev-parse` | [code_vcs.cpp:480-505](../../src/code/code_vcs.cpp)（[:497](../../src/code/code_vcs.cpp)） | resolve_rev | HEAD/短名/refs 全路径可解析 |
| `commit`/`log`/`rev-list` | [commit.cpp:297](../../src/code/code_vcs_commit.cpp)、[:334](../../src/code/code_vcs_commit.cpp)、[:363](../../src/code/code_vcs_commit.cpp)、[:453](../../src/code/code_vcs_commit.cpp) | read_head/update_ref_atomic/resolve_rev | commit 写 loose 覆盖 packed；log 读 packed |
| `checkout`/`reset` | [tree.cpp:701](../../src/code/code_vcs_tree.cpp)（checkout 目标）、[code_vcs.cpp:1215-1307](../../src/code/code_vcs.cpp)（reset） | resolve_checkout_target/read_head/update_ref_atomic | 分支可检出，HEAD 原子移动不变 |
| `merge`/`cherry-pick`/`rebase` | [merge.cpp:1198](../../src/code/code_vcs_merge.cpp)、[:1287](../../src/code/code_vcs_merge.cpp)、[:1323](../../src/code/code_vcs_merge.cpp)、[:1446-1452](../../src/code/code_vcs_merge.cpp)、[:1532](../../src/code/code_vcs_merge.cpp)、[:1674](../../src/code/code_vcs_merge.cpp)、[:1759](../../src/code/code_vcs_merge.cpp)、[:1863-1874](../../src/code/code_vcs_merge.cpp)、[:2035-2042](../../src/code/code_vcs_merge.cpp)、[:2151-2162](../../src/code/code_vcs_merge.cpp)、[:2265-2278](../../src/code/code_vcs_merge.cpp)、[:2491-2497](../../src/code/code_vcs_merge.cpp) | read_head/resolve_commit/update_ref_atomic | 分支 ref/reflog 行为不变 |
| `status`/`diff` | [status.cpp:147](../../src/code/code_vcs_status.cpp)（head_tree_files）、[diff.cpp:137](../../src/code/code_vcs_diff.cpp)（read_head） | head_tree_files/read_head | HEAD 树可解析 |
| `remote`/`fetch`/`push`/`clone` | [remote.cpp:903-904](../../src/code/code_vcs_remote.cpp)、[:918](../../src/code/code_vcs_remote.cpp)、[:923](../../src/code/code_vcs_remote.cpp)、[:951-953](../../src/code/code_vcs_remote.cpp)、[:974](../../src/code/code_vcs_remote.cpp)、[:1106](../../src/code/code_vcs_remote.cpp)、[:1192-1197](../../src/code/code_vcs_remote.cpp)、[:1327](../../src/code/code_vcs_remote.cpp) | list_refs/ref_exists/resolve_rev/update_ref_atomic | fetch/clone 读 refs 合并 packed；**push 的远端旧值读取仍走 loose-only 文件读**（[:1123](../../src/code/code_vcs_remote.cpp) `code_vcs_remote_read_ref`、[:1198](../../src/code/code_vcs_remote.cpp) `code_vcs_file_exists`）→ 推到 packed 远端会绕过 non-ff 保护（已知缺口，§5 #12 / §6 #5） |
| `export-git` | [gitpack.cpp:3625-3639](../../src/code/code_vcs_gitpack.cpp)（list_refs/read_head） | list_refs/read_head/peel_tag | `.code` refs 折叠后导出 refs 集合不变（§4.3 D） |
| `gc`/`repack` 可达性 | [gc.cpp:96-113](../../src/code/code_vcs_gc.cpp)、[:378-395](../../src/code/code_vcs_gc.cpp)、[:408-493](../../src/code/code_vcs_gc.cpp) | list_refs/read_head/read_reflog | **packed refs 仍是根**（§2.9 I2） |
| `reflog` | [code_vcs.cpp:1076-1214](../../src/code/code_vcs.cpp) | read_reflog（logs/**） | 不受影响（prune 不删 logs） |

> 注：`fetch`/`clone` 读远端仓库 heads/tags 用的是**远端实例**的 `Ccode_vcs_refs.list_refs`
> （[remote.cpp:900-904](../../src/code/code_vcs_remote.cpp)），因此 P129 的合并读让「远端 refs 已被
> `pack-refs` 折叠」的本地 `.code` 远端可被发现；但**对象传输仍只读 loose 对象**（P118/P122 的既有边界：
> packed 远端需先 `vcs unpack`，与 packed-refs 无关，见 §5 #11）。`push` 另有独立缺口：它读远端旧值走
> `code_vcs_remote_read_ref`（[:1123](../../src/code/code_vcs_remote.cpp)，仅 loose 文件）与
> `code_vcs_file_exists`（[:1198](../../src/code/code_vcs_remote.cpp)），**P129 的 refs 合并读覆盖不到
> 这两处**——推到 `.code` packed 远端时旧值被当成 `none`，non-fast-forward 检查被绕过（写入 §5 #12；
> P130 修复建议见 §6 #5）。这两处不在 P129 的 refs 层写域内（`remote.cpp` 不由本轮持有）。

### 2.7 输出契约与错误面

| 场景 | stdout | exit |
| --- | --- | --- |
| 正常（无 `--prune`） | `vcs_pack_refs=ok refs=N peeled=P pruned=0` | 0 |
| `--prune` 且有 loose 可删 | `vcs_pack_refs=ok refs=N peeled=P pruned=R`（R≥1） | 0 |
| 空仓库 | `vcs_pack_refs=ok refs=0 peeled=0 pruned=0` | 0 |
| 非仓库 | `vcs_error: not a repository (no .code directory from <cwd>)` | 1 |
| 未知参数/多余参数 | `vcs_error: unknown option: <opt>` + `vcs_error: usage: pack-refs [--prune]` | 1 |
| packed 文件不可读 | `vcs_error: can not read packed refs: <path>` | 1 |
| packed 行非法（含重复/坏 peel 位置） | `vcs_error: invalid packed refs line: <path>` | 1 |
| packed 文件超限 | `vcs_error: packed refs too large (max 64 MiB): <path>` | 1 |
| 写 packed 失败 | `vcs_error: can not write packed refs: <path>`（底层 lock/rename 错误行也会出现） | 1 |
| `--prune` 单条删除失败 | `vcs_warn: can not remove loose ref: <path>`（继续执行） | **0** |
| `--prune` 发现 loose 值已被并发改掉 | `vcs_warn: loose ref changed, kept: <ref>`（保留该 loose） | **0** |
| peel 失败（对象缺失/超深/环） | `vcs_warn: can not peel tag: <ref>`（不写 `^` 行，header 降级） | **0** |

字段口径：

| 字段 | 含义 |
| --- | --- |
| `refs=N` | 写入 packed 文件的 ref 行数（heads + tags；不含 `^` 行） |
| `peeled=P` | 写出的 `^<oid>` 行数（annotated tag 成功 peel 的数量） |
| `pruned=R` | `--prune` 实际删除的 loose ref 文件数；无 `--prune` 恒 0；删除失败/值变更不计入 |

**兼容性**：P0–P128 的仓库没有 `.code/packed-refs`，读侧全部走原 loose 逻辑，所以既有命令的
stdout/stderr/退出码零变化（新增内容只在写 packed 后才可能显现，属增量能力）；`vcs help` 新增 2 行
（§2.8）；`vcs_pack_refs=...` 是**新**输出行，不属于任何旧断言。

### 2.8 分派、help、常量与行数

- **分派**：`Ccode_vcs::run` 在 `repack`（[code_vcs.cpp:153](../../src/code/code_vcs.cpp)）之后、
  `import-git`（[:154](../../src/code/code_vcs.cpp)）之前加一行
  `else if (cmd == "pack-refs") ret = this->cmd_pack_refs(args);`；
- **命令层**：`Ccode_vcs::cmd_pack_refs`（薄包装，放在 `cmd_repack` 附近）只做参数解析、`find_repo`、
  调用 `refs.pack_refs(...)`、打印成功行；`pack-refs` **不是 action**，动作表/枚举不变
  （vcs 仍 `BIT20`、`CODE_ACTION_COUNT` 仍 21）；
- **help 从 71 行变 73 行**（[code_vcs.cpp:167-241](../../src/code/code_vcs.cpp) 的 printf 区，
  插在 `repack` 两行（[:232-233](../../src/code/code_vcs.cpp)）与 `import-git` 行（[:234](../../src/code/code_vcs.cpp)）之间）：

  ```text
    pack-refs [--prune]     fold refs/heads and refs/tags into .code/packed-refs (sorted, ^peeled tags)
                            --prune deletes the loose ref files that are now packed
  ```

- **build 39 源不变**：读写都加在既有 `code_vcs_refs.cpp`，命令层加在 `code_vcs.cpp`，不新增 TU
  （[build.ps1](../../ai/code-package/validation/build.ps1) 源列表 39 条不变）；
- **常量**：不新增全局常量；复用
  `CODE_VCS_MAX_FILE`（64 MiB，[odb.h:10](../../src/code/code_vcs_odb.h)）、
  `CODE_VCS_MAX_REF`（4096，[:14](../../src/code/code_vcs_odb.h)）、
  `CODE_VCS_MAX_DEPTH`（128，[:12](../../src/code/code_vcs_odb.h)）、
  peel 深度上限 32（`peel_tag` 内，[refs.cpp:542](../../src/code/code_vcs_refs.cpp)）；
- **行数**：`refs.cpp`/`refs.h`/`code_vcs.cpp`/`code_vcs.h` 的增长由实现轮回填
  `<!-- LEAD: refs.cpp 658→?、refs.h 71→?、code_vcs.cpp 1,365→?、code_vcs.h 303→? -->`；
  `code_vcs_index.*`/`code_vcs_tree.*`/`code_vcs_pack.*`/`code_vcs_gitpack.*` **不改**。

### 2.9 关键不变式（安全/正确性）

| 编号 | 不变式 | 违反后果 |
| --- | --- | --- |
| **I1** | **不丢 ref**：packed 内容从「packed ∪ loose」合并视图构建，prune 只删「值已被 packed 覆盖」的 loose | 某分支/标签凭空消失 |
| **I2** | **gc 安全**：可达性根（refs/HEAD/reflogs）全部经合并读；packed 文件坏 → fail-closed | `--prune` 后 gc/repack 删活对象（数据丢失） |
| **I3** | **单文件原子 + 先 packed 后 prune**：rename 成功后才删 loose；任何失败旧 packed 与全部 loose 保留 | 崩溃窗口丢 ref |
| **I4** | **loose 优先**：任何 loose 值（含并发新值）覆盖 packed 过期值；packed 允许过期 | 读到旧 oid / 覆盖新提交 |
| **I5** | **pack-refs 只动 refs 存储**：不写对象库、HEAD、logs、index、工作区 | 破坏对象内容寻址/三区状态 |
| **I6** | **幂等**：连续两次 pack-refs，第二次字节相同、`pruned=0` | 不可重放/难测试 |
| **I7** | **空仓库合法**：0 refs → 仅 header 的合法文件 | 空仓库命令失败 |

---

## 3. 使用示例

> **口径说明**：P129 实现尚未落盘（本文为设计/契约）；以下命令与输出按 §2 契约编写。
> 实现轮落盘后由 Lead 用实测输出校正 §3/§4（`<!-- LEAD: ... -->`）。

### 3.0 夹具

```powershell
mkdir E:\work\p129-a; cd E:\work\p129-a
code_cli.exe vcs init .
"one" > a.txt
code_cli.exe vcs add a.txt
code_cli.exe vcs commit -m "first"
"two" > b.txt
code_cli.exe vcs add b.txt
code_cli.exe vcs commit -m "second"
code_cli.exe vcs branch topic            # refs/heads/topic
code_cli.exe vcs tag v1                  # 轻量 tag -> commit
code_cli.exe vcs tag v2 -m "release v2"  # annotated tag -> tag 对象
```

合并视图：heads = `master`、`topic`；tags = `v1`（lightweight）、`v2`（annotated）。

### 3.1 第一次 `pack-refs`（不 prune）

```powershell
code_cli.exe vcs pack-refs
# 预期：vcs_pack_refs=ok refs=4 peeled=1 pruned=0
Get-Content .code\packed-refs
# 预期（逐字节：refname 字节序；^ 行紧跟 v2）：
# # pack-refs with: peeled fully-peeled sorted
# <64 hex master> refs/heads/master
# <64 hex topic>  refs/heads/topic
# <64 hex v1>     refs/tags/v1
# <64 hex v2 tag 对象> refs/tags/v2
# ^<64 hex v2 peel 到的 commit>
Test-Path .code\refs\heads\master          # True：未带 --prune，loose 保留
code_cli.exe vcs branch                    # 输出与 pack 前逐字节相同（master 带 " *"）
code_cli.exe vcs tag                       # vcs_tag_line v1 <peeled> / v2 <peeled> 不变
code_cli.exe vcs rev-parse HEAD            # 与 pack 前相同 oid
```

### 3.2 `pack-refs --prune`：loose 收敛成单文件

```powershell
code_cli.exe vcs pack-refs --prune
# 预期：vcs_pack_refs=ok refs=4 peeled=1 pruned=4
Test-Path .code\refs\heads\master          # False（已删）
Test-Path .code\refs\tags\v2               # False（已删）
Test-Path .code\refs                        # True（refs 目录本身保留）
Test-Path .code\refs\heads                  # False（空目录已清理；若仍有其它 loose 分支则保留）
code_cli.exe vcs branch                    # 仍列出 master/topic（读 packed）
code_cli.exe vcs tag                       # 仍列出 v1/v2（peel 读对象库）
code_cli.exe vcs rev-parse HEAD            # 仍成功：read_head 符号分支回退 packed
code_cli.exe vcs log                       # 历史输出不变
code_cli.exe vcs rev-list --max-count 2    # 仍从 packed 分支的 HEAD 走第一父链
```

### 3.3 幂等：第二次 `pack-refs` 与 loose 优先

```powershell
code_cli.exe vcs pack-refs --prune
# 预期：vcs_pack_refs=ok refs=4 peeled=1 pruned=0（已无 loose 可删）
Get-FileHash .code\packed-refs -Algorithm SHA256   # 与 3.2 后哈希相同

# loose 优先：packed 折叠后新提交 -> update_ref_atomic 写 loose master
"three" > c.txt
code_cli.exe vcs add c.txt
code_cli.exe vcs commit -m "third"
code_cli.exe vcs rev-parse master     # 新 commit oid（loose 覆盖 packed 旧值）
code_cli.exe vcs pack-refs --prune    # 再次折叠：refs=4，pruned=1
code_cli.exe vcs rev-parse master     # 仍为新 commit oid（packed 已更新）
```

### 3.4 与 P128 `export-git` 联动（`.code` 折叠后仍可导出）

```powershell
code_cli.exe vcs pack-refs --prune
code_cli.exe vcs export-git E:\work\p129-a-git --packed-refs
# 预期：vcs_export_git=ok objects=N refs=4 head=<40 hex> index=1 worktree=0 packed_refs=1
# （export 的 list_refs/read_head 读 .code packed-refs，refs 集合与 pack 之前相同）
Get-Content E:\work\p129-a-git\.git\packed-refs
# 预期：40 hex SHA-1 行（P128 口径），refname 顺序与 .code/packed-refs 一致，
#       annotated tag 后跟 ^<40 hex>
git -C E:\work\p129-a-git fsck --strict      # exit 0
git -C E:\work\p129-a-git show-ref           # master/topic/v1/v2
git -C E:\work\p129-a-git tag -l             # v1 v2
```

### 3.5 错误场景

```powershell
cd E:\
code_cli.exe vcs pack-refs
# vcs_error: not a repository (no .code directory from E:\)        exit 1

cd E:\work\p129-a
code_cli.exe vcs pack-refs --bogus
# vcs_error: unknown option: --bogus
# vcs_error: usage: pack-refs [--prune]                             exit 1

# 手工写坏 packed-refs（非法行）→ 所有 refs 读取 fail-closed：
"garbage-line" | Add-Content .code\packed-refs
code_cli.exe vcs rev-parse HEAD
# vcs_error: invalid packed refs line: .code\packed-refs             exit 1
code_cli.exe vcs pack-refs
# 同样报错（读合并失败即失败，不会拿坏文件重写覆盖）                   exit 1

# 空仓库：写「仅 header」的合法文件
mkdir E:\work\p129-empty; cd E:\work\p129-empty
code_cli.exe vcs init .; code_cli.exe vcs pack-refs
# 预期：vcs_pack_refs=ok refs=0 peeled=0 pruned=0
#       .code/packed-refs 内容 "# pack-refs with: sorted"（一行 + 换行）
```

---

## 4. 验证

### 4.1 官方门禁

| 门禁 | 期望 | 结果 |
| --- | --- | --- |
| [build.ps1](../../ai/code-package/validation/build.ps1) | **39 源不变**、0 error / 0 warning | `<!-- LEAD: build 0/0 -->` |
| [build_gen.ps1](../../ai/code-package/validation/build_gen.ps1) | `[build_gen] ok` | `<!-- LEAD: [build_gen] ok -->` |
| [smoke.ps1](../../ai/code-package/validation/smoke.ps1) | **pass=597 fail=0**（594 + 3 条 P129 断言） | `<!-- LEAD: smoke 597/597 -->` |
| `vcs help` | **73 行**（71 + pack-refs 2 行） | `<!-- LEAD: help 73 -->` |
| action_diff | 动作表/枚举不变（vcs=BIT20、`CODE_ACTION_COUNT`=21） | `<!-- LEAD: action_diff ok，表不变 -->` |
| capability | 35/35/0/0（只追加 note） | `capability=ok total=35 supported=35 partial=0 planned=0`（本文档轮实测，§4.4） |
| doc_links | `doc_links=ok`（本文写出后复跑） | `doc_links=ok files=131 links=2434`（本文档轮实测，2026-12-01） |
| POSIX 分支 | `-DWINDOWS_OS=0 -DLINUX_OS=1` 编译 0 error（只编译不运行） | `<!-- LEAD: POSIX 0 error -->` |
| [vcs_oracle.ps1](../../ai/code-package/validation/vcs_oracle.ps1) | 对象格式无回归（pack-refs 不碰对象库） | `<!-- LEAD: vcs_oracle=ok 或 skipped -->` |

### 4.2 3 条新增 smoke 断言（设计草案，实现轮落盘后按实际文本校正）

建议插在 P128 断言（[smoke.ps1:1733-1743](../../ai/code-package/validation/smoke.ps1)）之后：

1. **`vcs pack refs`**：在含 1 个分支 + 1 轻薄 tag + 1 annotated tag 的仓库执行 `vcs pack-refs`：
   退出 0、stdout 匹配 `vcs_pack_refs=ok refs=.*peeled=1 pruned=0`、`.code/packed-refs` 存在且首行以
   `# pack-refs with:` 开头、内容含 `refs/heads/master` 与 `^`。
2. **`vcs pack refs prune`**：执行 `vcs pack-refs --prune`：退出 0、`pruned=` 后数字 ≥1、
   `.code/refs/heads/master` 不存在、`.code/refs` 目录仍存在、且 `vcs rev-parse HEAD` 退出 0 并给 oid。
3. **`vcs pack refs loose wins`**：packed 折叠后写一个 loose ref（新建一次 commit 触发的
   `update_ref_atomic`，或手工写 `refs/heads/master` 为另一个存在的 commit），`vcs rev-parse master`
   返回 loose 值；删除 loose 文件后 `vcs rev-parse master` 回退到 packed 值——验证「loose 优先 + 回退」。
   `<!-- LEAD: 三条断言的最终标签/文本以 smoke.ps1 落盘为准（594+3=597） -->`

### 4.3 往返对拍方法

**A. 幂等/字节对拍（本地，无外部依赖）**

```powershell
code_cli.exe vcs pack-refs --prune
$h1 = (Get-FileHash .code\packed-refs -Algorithm SHA256).Hash
code_cli.exe vcs pack-refs --prune
$h2 = (Get-FileHash .code\packed-refs -Algorithm SHA256).Hash
# 期望：$h1 -eq $h2，第二次输出 pruned=0
```

**B. 读侧等价（pack 前/后输出逐字节一致）**

```powershell
# pack 前记录：
$before = @()
foreach ($c in @(@('branch'), @('tag'), @('rev-parse','HEAD'), @('reflog','--limit','3'))) {
  $before += (code_cli.exe vcs @c 2>&1 | Out-String)
}
code_cli.exe vcs pack-refs --prune
# pack 后重跑同一组命令；期望与 $before 逐字节一致（reflog 不受 pack-refs 影响）
```

**C. gc 安全（关键）**

```powershell
code_cli.exe vcs gc --dry-run
# 记下 reachable=N
code_cli.exe vcs pack-refs --prune
code_cli.exe vcs gc --dry-run
# 期望：reachable 与 pack 前相同（packed refs 仍是根）
code_cli.exe vcs gc --pack
code_cli.exe vcs verify --pack        # exit 0
code_cli.exe vcs log                  # 仍可从 packed 分支的 HEAD 走历史
```

**D. 与 P128 `.git/packed-refs` 对拍（需要 git 2.45.2）**

```powershell
code_cli.exe vcs export-git out --packed-refs
# refname 列顺序：两边都应是 refname 字节序，且集合相同；两边 peel 行都存在
# 区别仅对象宽度：.code 64 hex vs .git 40 hex
git -C out show-ref --head          # 无 fatal: not a git repository
git -C out fsck --strict            # exit 0
git -C out tag -l                   # v1 v2
git -C out rev-parse 'refs/tags/v2^{}'   # = .git/packed-refs 中 v2 的 ^ 行
```

**E. 手工 packed-refs 读取/错误矩阵**

```powershell
# 合法（64 hex）：手工写 .code/packed-refs 后 rev-parse/branch/tag 均可见；
# 非法：坏 hex、坏 refname、^ 行位置错误、重复 ref → 全部 vcs_error + exit 1（fail-closed）
```

**F. 空仓库/无 tag**

```powershell
# 空仓库 pack-refs → refs=0、仅 header 文件、gc --dry-run reachable=0、exit 0
# 只有轻量 tag：peeled=0、header=# pack-refs with: sorted
```

`<!-- LEAD: A–F 六组实测输出/结论；git 2.45.2.windows.1 对拍结果 -->`

### 4.4 文档轮证据（P128 末源码快照 + 可自查项，2026-12-01）

| 项 | 实测 | 来源 |
| --- | --- | --- |
| P128 末源码快照（本文档轮实测） | `code_vcs_refs.h` **71** / `code_vcs_refs.cpp` **658**；`code_vcs.h` **303** / `code_vcs.cpp` **1,365**；`code_vcs_gc.cpp` 510；`code_vcs_gitpack.cpp` 3,893（P128） | 逐文件 `(Get-Content).Length` 实测 |
| help 行数 | `vcs help` **71** 行（`cmd_help` printf，[code_vcs.cpp:167-241](../../src/code/code_vcs.cpp)） | 运行 `code_cli.exe vcs help` 计数 |
| smoke 断言 | **594** 条 `Check '...'`（P128 末基线） | 静态计数 |
| build 源 | **39 源**（不新增 `.cpp`） | [build.ps1](../../ai/code-package/validation/build.ps1) 源列表 |
| capability | `capability=ok total=35 supported=35 partial=0 planned=0`（本文追加 note 后实测） | 本文档轮（§4.1） |
| doc_links | 本文写出后复跑：`doc_links=ok files=131 links=2434`（实测） | 本文档轮实测 |
| 实现/自测证据 | 实现轮 `<!-- LEAD: 自测脚本 + PASS 数 + 对拍结论 -->` | — |

### 4.5 待 Lead 回填清单

1. `build.ps1` 0 error / 0 warning（39 源）与 `build_gen.ps1` 结果；
2. 官方 `smoke.ps1` 复跑确认 **pass=597 fail=0**，以及 3 条新断言的最终标签/文本；
3. `vcs help` 落盘行数确认 **73** 与 pack-refs 2 行文本；
4. `action_diff`（动作表/枚举不变）与 POSIX 分支编译结果；
5. §4.3 的 A–F 实测输出（尤其 C：`pack-refs --prune` 前后 `gc --dry-run` reachable 相同）；
6. 实现文件最终行数与本文 §2.1/§2.8 数字一致性；
7. `capability_check.py` / `doc_links_check.py` 最终输出；
8. commit message（一行英文 ≤72 字符）与 tag（`code-package-p129`，是否推送由 Lead 定）；
9. `doc/code-database/README.md` 的文档索引（01–125 → 01–126）由 Lead 收口（本文写域外）。

---

## 5. 限制（如实）

1. **无 peeled 信息时不写 peel 行**：`^` 行是尽力而为——tag 对象缺失/损坏、tag 链超过 32 层或成环时
   只写 ref 行并 `vcs_warn`，header 降级（`peeled sorted` / `sorted`）。因此 `.code/packed-refs`
   **不能当作 tag 链完整性的证据**；`vcs tag` 列表仍会 peel（损坏时该命令报 `can not peel tag`），
   `gc` 仍会把 tag 对象及其目标当可达（tag payload 的 `object` 链由 gc 自己走）。
2. **无 reflog 写**：`pack-refs` 不产生 reflog 行（与 git 一致）；`--prune` 也**不删除**既有
   `.code/logs/**`。因此「ref 折叠」后 `vcs reflog` 仍显示折叠前的历史（logs 是按 ref 名存的文本，
   与 ref 存储形态无关），reflog expire 不在本轮。
3. **跨 refs 命名空间只支持 heads/tags**：`.code/packed-refs` 只写 `refs/heads/**` 与 `refs/tags/**`；
   `refs/remotes/**`（P118 fetch 的 tracking refs）、`refs/imported/**`（P126 import-git）**不折叠**，
   `--prune` 不碰它们的 loose 文件与 reflog。读侧虽然接受任意合法 `refs/*` 名称（为未来扩展留余地），
   但本命令从不产出它们；也没有 git 的 `--all` 选项。
4. **无 ref 删除/改名**：P127/§1 列出的 `branch delete/rename`、`tag delete` 仍缺失；`pack-refs`
   只是「合并已有 ref」，不能删除 `packed-refs` 里的旧行（要删 ref 必须先有删除语义并同时清理 packed）。
5. **无并发锁协议**：`.lock` 只保护「同一时刻两个 `pack-refs` 写同一文件」；不按 git 的 ref 锁协议与
   其它 vcs 进程互斥。`--prune` 的「重读-比对-删除」把覆盖新值的风险降到警告级，但 **read-check-delete
   仍有 TOCTOU 窗口**：极端时序下可能删掉刚被并发改写为新值的 loose 文件（新值同时已写 reflog，
   gc 不会丢对象；但该 ref 的可读值会退回 packed 旧值直到下次写入）。此窗口不在本轮防护范围。
6. **读不缓存**：每次 `resolve_rev`/`ref_exists`/`list_refs`/`read_head` 都会读一次 packed 文件。
   refs 数量极大（数万级）时单次查询 O(文件大小)；`gc`/`export-git`/`branch` 列表本来就是 O(refs)，
   影响可接受，但高频小操作有额外 I/O。缓存会与 loose 写路径的失效协议耦合，本轮不做。
7. **packed 文件不校验对象存在性**：写入前不检查 oid 对应的对象文件存在（与 git 类似），也不校验
   tag 指向的提交/tree 是否完整；`gc` 遍历到 missing object 仍是 `warn` 不中断（[gc.cpp:153-155](../../src/code/code_vcs_gc.cpp)、
   [:174-180](../../src/code/code_vcs_gc.cpp)）。`pack-refs` 不是 fsck。
8. **不是 git 兼容文件**：对象名是 64 hex SHA-256，git 的 packed-refs 用 40 hex SHA-1（或 sha256 仓的
   64 hex，但 `.code` 的文件头 trait 与本引擎的 peel 策略是自述的）；`.code/packed-refs` 只属于 `.code`
   仓库。git 侧 packed-refs 仍由 P128 `export-git --packed-refs` 生成，两条路径不共享文件。
9. **无 `--dry-run`**：不能只报告「将写多少 ref / 将删多少 loose」；测试靠两次运行 + 文件哈希。
   （P130 建议补，§6。）
10. **空仓库写 header-only 文件**：`pack-refs` 在 0 refs 时仍会创建 `.code/packed-refs`（仅 header 行）；
    这与「无文件」在读侧等价（missing = empty），但会让 `ls .code` 多一个文件。
11. **远端对象传输仍只读 loose 对象**：P129 只解决「refs 被折叠的仓库仍可被读取」，不改变 P118/P122 的
    「packed 远端需先 `vcs unpack`」边界（远端对象库的 VSPK 与 packed-refs 无关）。
12. **push 的远端旧值读取绕过合并读（已知缺口）**：`push` 的两处远端旧值读取仍是直接文件读——
    `code_vcs_remote_read_ref`（[remote.cpp:1123](../../src/code/code_vcs_remote.cpp) 调用，函数本身只读 loose 文件）
    与 `code_vcs_file_exists(remote_code/ref_name)`（[:1198](../../src/code/code_vcs_remote.cpp)）。
    因此**推送到已被 `pack-refs --prune` 的 `.code` 远端时，旧值会被当成 `none`，non-fast-forward 检查被绕过**
    （标签覆盖检查同理）。P129 的 refs 层合并读覆盖不到 `remote.cpp` 私有 helper；修复需让这两处改走
    `Ccode_vcs_refs` 的合并读（P130 §6 #5）。在修复前，对 packed 远端应先 `vcs unpack` 且不要依赖 push 的
    non-ff 保护（或先手工把远端 refs 恢复为 loose）。
13. **不自动挂到 `gc`/`repack`**：`gc`/`repack` 不会顺带调用 `pack-refs`（P128 §6 #1 提过「或 gc/repack
    末尾」；本轮选择独立命令，避免改变既有的纯对象维护命令输出与副作用）。
14. **错误文本不冻结**：新增 `vcs_error: can not write packed refs: ...` / `invalid packed refs line: ...` /
    `vcs_warn: ...` 文本属于 P129 新面，**不属于** P106–P128 冻结行；判定以「`vcs_error:` 前缀 +
    exit 1（写入/读取失败）」或「`vcs_warn` + exit 0（peel/prune 降级）」为准。
15. **文档索引未同步**：`doc/code-database/README.md` 的「文档 01–N」由 Lead 收口时统一回填（本文写域外）；
    本文只保证自身相对链接有效。

---

## 6. P130 建议

1. **round-trip 固化**（本轮验证的下一步）：把 §4.3 的 A–F 写进
   [vcs_oracle.ps1](../../ai/code-package/validation/vcs_oracle.ps1) 或 smoke 的可跳过分支：
   `.code/pack-refs` ↔ `export-git --packed-refs` ↔ 真实 git 2.45.2（sha256 仓 `packed-refs` 逐字节对拍
   refname 列/peel 行存在性/header trait），并加「`pack-refs --prune` 后 gc reachable 不变」的回归断言
   （本轮只写进文档，未固化为门禁）。
2. **git index 回写 stat**：P128 的 `.git/index` stat 全零（每次 `git status` 全量重哈希，git 可能回写
   index 刷新 stat，仍待实测，[125 §4.3 B/§4.5](125-p128-git-index-export.md)）。下一步实现 index 的
   stat cache 回填 / `vcs update-index --refresh` 等价命令，并把「status 前后 index 是否变化」固化为实测断言。
3. **SHA-1 全链路**：让 vcs 引擎以 git 原生 object-format=sha1 直接读写 `.git` 仓库（SHA-1 对象/refs/
   packed-refs/index/pack），而不是「SHA-256 `.code` + P126/P127/P128 翻译层」；哈希宽度抽成参数
   （40/64 hex）后，P129 的 packed-refs 写出逻辑可直接复用（本身只依赖「hex 宽度」这一常量）。
4. **submodule / gitlink**：`160000` gitlink 的对象映射（import/export 不丢）、`.gitmodules`、嵌套仓库、
   递归物化；P128 的工作区物化已明确对 symlink/gitlink fail-closed（[125 §5 #3](125-p128-git-index-export.md)），
   submodule 需要单独的 index/工作区语义设计。
5. **remote push 旧值读取改走 refs API**：把 `code_vcs_remote_read_ref`
   （[remote.cpp:1123](../../src/code/code_vcs_remote.cpp) 一带）与 `code_vcs_file_exists`（[:1198](../../src/code/code_vcs_remote.cpp)）
   改为用远端 `Ccode_vcs_refs` 的合并读（`resolve_rev`/`lookup_ref`），消除「推到 packed 远端绕过
   non-fast-forward」的缺口（§5 #12）；顺手让 `remote`/`clone` 的远端 refs 读取统一走 refs 层。
6. **ref 删除/改名**：`branch -d/-m`、`tag -d` 与 `pack-refs` 天然配对：删除时同时删 loose、reflog 与
   packed 行（需要 packed 文件的「行级删除」或整份重写），补上 P127/§1 的既有缺口。
7. **`pack-refs --dry-run`**：只报告将写多少 ref/将删多少 loose，不落盘；便于 CI 与脚本预览。
8. **reflog expire**：`vcs reflog expire --expire=<time>` 清理旧 reflog 行并联动 gc 的可达性根，
   与 P119 的 reflog 读侧/reflog 根形成闭环。
9. **remote packed 对象**：让 fetch/push 能直接读远端 VSPK `objects.pack`（先在本地 unpack 或流式译码），
   消除「packed 远端需先 unpack」的边界（与 P129 的 packed-refs 读侧合起来才是完整的 packed 远端支持）。

---

## 7. 版本

| 项 | 值 |
| --- | --- |
| 轮次 | **P129**（`.code/packed-refs` 写侧 + 读侧合并：`pack-refs [--prune]` 排序折叠、annotated tag 尽力 `^` peel、原子整份重写、loose 删除 + 空目录清理；`resolve_rev`/`read_head`/`ref_exists`/`list_refs`/`resolve_checkout_target` loose 优先合并；无 ref 删除/改名、无 remotes 折叠、无 reflog 写/expire、无并发锁协议） |
| 实现提交 | `<!-- LEAD: 一行英文 ≤72 字符 + commit hash -->` |
| 新增（实现，写域外） | [code_vcs_refs.h](../../src/code/code_vcs_refs.h)（71→?：`read_packed_refs`/`lookup_ref`/`pack_refs` + 契约注释）+ [.cpp](../../src/code/code_vcs_refs.cpp)（658→?：packed 解析、合并读点、写侧算法、prune、空目录清理）；[code_vcs.h](../../src/code/code_vcs.h)（303→?：`cmd_pack_refs`）；[code_vcs.cpp](../../src/code/code_vcs.cpp)（1,365→?：dispatch、`cmd_pack_refs`、help 71→73）；[smoke.ps1](../../ai/code-package/validation/smoke.ps1)（594→597，+3 断言）。`code_vcs_index.*`/`code_vcs_tree.*`/`code_vcs_pack.*`/`code_vcs_gitpack.*`/`build.ps1` 不变 |
| 修改（本文写域） | [capability.json](../../ai/code-package/validation/capability.json)：`vcs-object-store` note 追加 `; P129 pack-refs`（条目 **35 不变**） |
| 新增（文档，写域） | `doc/code-database/126-p129-pack-refs.md`（本文） |
| capability_check | `capability=ok total=35 supported=35 partial=0 planned=0`（本文档轮实测，2026-12-01；Lead 集成后复查） |
| doc_links_check | `doc_links=ok files=131 links=2434`（本文写出后实测，2026-12-01） |
| build | `<!-- LEAD: build 39 源 0 error / 0 warning；build_gen ok -->` |
| smoke | `<!-- LEAD: pass=597 fail=0（594+3） -->` |
| help | `<!-- LEAD: 73 行（71+2） -->` |
| action_diff | `<!-- LEAD: 动作表/枚举不变（vcs=BIT20，CODE_ACTION_COUNT=21） -->` |
| 实测（往返对拍） | `<!-- LEAD: §4.3 A–F 结论（幂等哈希、读侧等价、gc reachable 不变、export-git 对拍、错误矩阵、空仓库） -->` |
| 规模基线（P128） | `code_vcs_refs.cpp` 658、`code_vcs_refs.h` 71、`code_vcs.cpp` 1,365、`code_vcs.h` 303；help 71；smoke 594；build 39 源；capability 35/35/0/0 |
| 规模（P129 落盘） | `<!-- LEAD: refs.cpp ? / refs.h ? / code_vcs.cpp ? / code_vcs.h ?；help 73；smoke 597；build 39 -->` |
| 实测时间/环境 | 2026-12-01（Asia/Shanghai）；Windows；git 2.45.2.windows.1；Zig clang（build 工具链） |
| commit（文档收口） | `<!-- LEAD: 一行英文 ≤72 字符 -->` |
| tag | `code-package-p129`（Lead 决定是否推送） |

---

## 附录 A：`.code/packed-refs` / 输出契约速查

```text
<repo>/.code/packed-refs（始终整份重建；LF；以 '\n' 结尾）
  # pack-refs with: <traits>          traits: sorted / peeled sorted / peeled fully-peeled sorted
  <64 hex sha256> refs/heads/<name>   refname 无符号字节序（heads 先于 tags）
  <64 hex sha256> refs/tags/<lightweight>     轻量 tag：无 ^ 行
  <64 hex sha256> refs/tags/<annotated>       annotated tag 对象
  ^<64 hex sha256>                           紧跟其 tag 行（peel 到首个非 tag；尽力）
  读：missing = empty；空行/#跳过；坏行/重复 ref/坏 ^ 位置 → vcs_error（fail-closed）
  读顺序：loose 文件优先 → packed 回退（HEAD 符号目标同样）
  写：只写 refs/heads/** + refs/tags/**；HEAD/reflog/remotes/imported 不动

命令
  usage: pack-refs [--prune]
  无 --prune：只写 packed（loose 保留）
  --prune   ：packed rename 成功后，删除值相同的 loose ref 文件 + 其空父目录（停在 .code/refs）

成功输出
  vcs_pack_refs=ok refs=N peeled=P pruned=R
  refs = packed ref 行数（heads+tags）；peeled = ^ 行数；pruned = 删除的 loose ref 文件数（无 --prune 恒 0）

关键不变量
  packed 从「packed ∪ loose（loose 优先）」构建 → 不丢 ref
  loose 删除在 packed rename 之后 → 任何崩溃点可读、可重跑
  gc/repack 可达性根经 list_refs/read_head → pack 后仍是根（否则数据丢失）
  连续两次 pack-refs：字节相同、第二次 pruned=0

与 git 对照
  .git/packed-refs：40 hex SHA-1，默认只 tags（--all 含 branches）      ← P128 export-git
  .code/packed-refs：64 hex SHA-256，恒定 heads+tags，无 --all          ← P129 pack-refs
```

## 附录 B：P129 错误/警告文本速查（实现口径，细节不逐字冻结）

```text
用法/仓库（前缀 vcs_error:）
  usage: pack-refs [--prune]
  unknown option: <opt>
  not a repository (no .code directory from <cwd>)

读 packed-refs
  can not read packed refs: <path>
  invalid packed refs line: <path>
  packed refs too large (max 64 MiB): <path>

写 packed-refs
  can not write packed refs: <path>
  （底层 code_vcs_write_file_locked 的 path locked / can not write lock file /
    can not rename lock file to: <path> 行同样会出现在 stderr）

降级（前缀 vcs_warn:，不改变退出码）
  can not peel tag: <ref>
  loose ref changed, kept: <ref>
  can not remove loose ref: <path>

兼容性
  上述均为 P129 新增面；P0–P128 既有错误文本与退出码不变，
  判定以「vcs_error + exit 1」或「vcs_warn + exit 0」为准。
```

## 附录 C：packed-refs 对拍脚本骨架（幂等 / 读侧等价 / gc 安全）

```python
# -*- coding: utf-8 -*-
# 用法：python p129_cross_check.py <code_cli> <repo_dir>
# 前置：<repo_dir> 是一个已 init 且至少有一个 commit 的 .code 仓库
import hashlib
import os
import subprocess
import sys

CLI, REPO = sys.argv[1], sys.argv[2]
PACKED = os.path.join(REPO, ".code", "packed-refs")

def run(*args, cwd=REPO):
    return subprocess.run([CLI, "vcs", *args], cwd=cwd, capture_output=True,
                          text=True, encoding="utf-8", errors="replace")

def digest(path):
    return hashlib.sha256(open(path, "rb").read()).hexdigest()

def snapshot():
    out = []
    for cmd in (("branch",), ("tag",), ("rev-parse", "HEAD"), ("reflog", "--limit", "3")):
        out.append(run(*cmd).stdout)
    return out

before = snapshot()
r = run("pack-refs", "--prune")
assert r.returncode == 0, r.stdout + r.stderr
assert "vcs_pack_refs=ok" in r.stdout and "pruned=" in r.stdout, r.stdout
h1 = digest(PACKED)
assert run("rev-parse", "HEAD").returncode == 0, "packed HEAD branch is not readable"
assert snapshot() == before, "read side changed after pack-refs --prune"
r = run("pack-refs", "--prune")
assert r.returncode == 0 and "pruned=0" in r.stdout, r.stdout
assert digest(PACKED) == h1, "pack-refs is not byte idempotent"
# gc 安全：packed refs 必须仍是可达性根（往返前后的 reachable 相同）
gc1 = run("gc", "--dry-run").stdout
assert run("pack-refs", "--prune").returncode == 0
gc2 = run("gc", "--dry-run").stdout
assert gc1 == gc2, (gc1, gc2)
print("p129 idempotent=ok read_side=ok gc_roots=ok")
```

> 说明：脚本片段用于说明对拍口径；实现轮落盘后以 §4.3 的 PowerShell 命令为准（本仓库门禁是 PowerShell）。

## 附录 D：P129 交付口径（实现轮落盘后由 Lead 校正）

> 说明：本文是 P129 的**设计/契约文档**，实现由 P129 实现轮落盘、Lead 集成；本附录记录
> 「设计契约 → 最终实现」的差异，作为 §2 各段的注脚。实现轮落盘后请按最终代码校正本文并回填
> §4/§7 的 `<!-- LEAD: ... -->`。

- **待校正清单**：
  1. 命令名/选项：`pack-refs [--prune]`（若实现采用 `--all` 或挂到 `gc`/`repack`，以最终代码为准）；
  2. 输出行字段/顺序：`vcs_pack_refs=ok refs=N peeled=P pruned=R`；
  3. header trait 的动态策略（§2.3.2）是否与最终实现一致；
  4. 读侧合并的 API 集合（`read_packed_refs`/`lookup_ref` 命名与位置）；
  5. 坏 packed 行是否 fail-closed、重复 ref 是否报错；
  6. `--prune` 删除失败/值变更的 warn + exit 0 语义；
  7. help 行数（71→73）与 smoke 断言条数（594→597）；
  8. 新增源码行数与 §2.1/§2.8 的数字；
  9. 自测证据（幂等/读侧等价/gc reachable/export-git 对拍/错误矩阵/空仓库）的实测结论。
- **实现轮自测证据**：`<!-- LEAD: 自测脚本路径 + PASS 数 + 对拍结论 -->`。
