# 124 P127：git 反向导出 + packed-refs 读侧（.code SHA-256 → .git SHA-1 loose 对象）

> **轮次**：P127 = P126（[123-p126-gitpack-import.md](123-p126-gitpack-import.md)）之后的主线轮：
> 把 `.code` 的 **SHA-256** 历史**反向翻译**回真实 git 的 **SHA-1** 对象，以 zlib loose 对象 + loose refs
> 写进目标 `.git/`；同时补齐 `.code` 自己 refs 层的 **packed-refs 只读面**（loose 优先）。
> P126 是 git → `.code` 的只读导入，P127 是其镜像：`.code` → git 的导出；**源 `.code` 只读**，
> 只写命令行指定的目标 git 目录。
> **任务**：P126 只读导入让真实 git 历史进入 `.code`（[123 §0](123-p126-gitpack-import.md)），
> 但 `.code` 历史回到 git 需要重新做 32B→20B / 64 hex→40 hex 的反向翻译、SHA-1 计算与 zlib loose 写出，
> 这是 P126 的镜像问题（[123 §5 #1 / §6 #3](123-p126-gitpack-import.md)）。P127 落地
> `Ccode_vcs_gitpack::cmd_export_git` + `vcs export-git <git-dir> [--ref <ref>] [--dry-run]`，
> 并给 `Ccode_vcs_refs` 增加 `.code/packed-refs` 读侧（`refs/heads`、`refs/tags`、`refs/imported`、
> `refs/remotes` 合并，**loose 覆盖 packed**），让 import → export 的历史往返可被真实 git
> `git fsck`/对拍验证。
> **写域**：本文只新增本文件；[capability.json](../../ai/code-package/validation/capability.json)
> 只在 `vcs-object-store` 的 note 末尾追加 `; P127 export-git/packed-refs`（条目数 **35 不变**）。
> `src/code/code_vcs_gitpack.*`、`code_vcs_refs.*`、`code_vcs_pack.*`、`code_vcs.*`、
> [build.ps1](../../ai/code-package/validation/build.ps1)/[build_gen.ps1](../../ai/code-package/validation/build_gen.ps1)/
> [smoke.ps1](../../ai/code-package/validation/smoke.ps1) 由 P127 实现轮与 Lead 持有，本文只读校准
> （P126 源码快照 **2026-12-01 07:36–07:43**，逐文件行数见 §4.4）；**不执行任何 git 写操作**。
> **证据**：本文档轮可复核实测为 capability / doc_links 与源码行数（§4.4/§7）；P127 的端到端证据
> （`git fsck`、git 2.45.2 往返对拍、smoke/build 汇总）由 Lead 在实现落盘后回填，
> 全文以 `<!-- LEAD: ... -->` 标出（§4/§7）。
> **输出契约**：P0–P126 冻结的全部 `vcs_*` stdout/stderr、退出码、对象 oid、VSPK/VSPI 容器字节与
> `help` 既有行**全部不变**；本轮只**新增** 1 个子命令 `export-git`、1 行 help（67 → **68**）、
> 3 条 smoke 断言（587 → **590**）、capability 35 条不变。`vcs` 仍 `BIT20`、`CODE_ACTION_COUNT`=21、
> 64 个壳类保持空壳；build 源列表 **39 不变**（导出复用既有 `.cpp`，不新增源文件）。
> `.code/packed-refs` 读侧只在仓库存在该文件时生效——P0–P126 创建的 `.code` 都没有该文件，
> 因此既有命令输出不受影响（§2.7）。

---

## 0. 结论摘要

1. **反向翻译层成立**：新增 `vcs export-git <git-dir> [--ref <ref>] [--dry-run]`（在
   [code_vcs_gitpack.h](../../src/code/code_vcs_gitpack.h)/[.cpp](../../src/code/code_vcs_gitpack.cpp)
   的 `cmd_export_git` 内实现）。读侧只用 `.code` 的 objects（loose 优先、VSPK pack 回退，经
   [Ccode_vcs_odb::read_object](../../src/code/code_vcs_odb.cpp)、[:1047-1068](../../src/code/code_vcs_odb.cpp)）、
   refs/HEAD（[Ccode_vcs_refs](../../src/code/code_vcs_refs.h)）和可选的 `.code/import.map`；
   写侧只写目标 `<git-dir>` 下的 `.git` 骨架、loose 对象与 loose refs。**源 `.code` 一个字节都不改**。
2. **树/提交/标签反向平移**：blob payload 逐字节不变；tree 每条前缀 `<mode> <name>\0` 原样、对象名
   **32B → 20B**（每条 -12B）；commit 的 `tree `/`parent ` 行 **64 hex → 40 hex**（每个引用 -24B），
   author/committer/gpgsig/ message 原样；tag 的 `object ` 行 **64 hex → 40 hex**，tagger/message 原样；
   最后按 git 信封 `"<type> <decimal size>\0<payload>"` 重算 **SHA-1 对象名**（§2.4）。
3. **SHA-1 与 zlib 全部复用既有实现**：SHA-1 用 P126 worker 自带实现
   （[code_vcs_gitpack.cpp:341-456](../../src/code/code_vcs_gitpack.cpp)），不引入新哈希依赖；
   zlib 用 P124 编码器（`code_vcs_pack_zlib_encode`
   [:1025-1036](../../src/code/code_vcs_pack.cpp)，真实 deflate 更小则用 deflate，否则用 canonical
   stored 帧），以新增公开 `Ccode_vcs_pack::deflate_zlib` 包装（对照 P126 公开的 `inflate_zlib`
   [code_vcs_pack.h:160-169](../../src/code/code_vcs_pack.h)/[:1041-1055](../../src/code/code_vcs_pack.cpp)）；
   git loose 对象 = zlib(git 信封)，临时文件 + rename 写出，已存在同名对象跳过（内容寻址）。
4. **目标 `.git` 目录结构**：`objects/<2>/<38>`（fan 目录按对象创建）、`refs/heads/`、`refs/tags/`、
   `HEAD`、`config`（最小 `[core]` 段）。**不写** `index`、**不写** `objects/pack/*.pack|.idx`、
   **不写** `packed-refs`、不 checkout 工作树；既有 `HEAD`/`config`/refs **永不覆盖**（§2.3/§2.7）。
5. **refs 语义**：默认**镜像 `.code/refs/**` 的全部 ref**（含 P126 生成的 `refs/imported/*` 与兼容
   `refs/heads/imported/*`），ref 名逐字保留；`.code/HEAD` 决定目标 `.git/HEAD`（符号引用或 detached
   oid）。`--ref <ref>` 可重复，把导出缩到指定 ref 及其可达对象（§2.2/§2.7）。
6. **packed-refs 读侧 + loose 优先级**：`.code/packed-refs` 新增只读解析（`#` 头行与 `^` 剥离行跳过、
   64 hex 对象名、ref 名校验），`list_refs`/`resolve_rev`/`ref_exists`/`read_head` 合并 packed 后由
   loose 覆盖（**loose 优先**，与 git、与 P126 读 `.git/packed-refs` 的口径一致
   [:1576-1639](../../src/code/code_vcs_gitpack.cpp)）。目标 `.git` 已存在时，也按同一优先级读它的
   packed-refs + loose refs 做冲突预检（§2.7）。
7. **先校验、后落盘**：`.code` refs/HEAD/import.map 解析、`--ref` 解析、目标冲突预检、全量反向翻译
   （结构解析 + SHA-1 计算 + import.map 反向对照 + 依赖环检测）全部完成后，才写第一个字节；
   `--dry-run` 在写前返回。坏对象/坏 ref 在写之前失败，不留下半截 ref（§2.8）。
8. **写序与原子性边界**：校验通过后按「loose 对象 → config/HEAD → refs」写；refs 最后写，保证
   ref 永不指向缺失对象；对象内容寻址，中途失败可重跑补齐。若 ref 写一半失败，重跑幂等收敛（§2.8）。
9. **输出契约**：正常
   `vcs_export_git=ok objects=N trees=T commits=C tags=G refs=R dir=<git-dir>`；
   `--dry-run` 为 `vcs_export_git=ok objects=N trees=T commits=C tags=G refs=R dry_run=1`（不写文件）。
   失败统一 `vcs_error: ...` 退出 1；usage/未知选项/无 `.code`/未知 ref/目标冲突/坏对象都在写前失败（§2.9）。
10. **命令面最小增量**：vcs 子命令 31 → **32**（`export-git`），help printf 67 → **68** 行；
    动作表/枚举/`CODE_ACTION_COUNT`/壳类数量不变；build 源列表 **39** 不变；smoke 预计
    **587 + 3 = 590**。capability 35 条不变（只追加 note）。
11. **限制（先写在前面）**：单次全量导出（无增量/断点/选择性时间窗）、**无 delta 写出**、
    只写 **loose** 对象与 loose refs（无 git index、无 multi-pack-index/bitmap、无 `.git/packed-refs` 写）、
    SHA-1 仅作 git 兼容标识且**无碰撞防护**、无 submodule/gitlink、既有 `.git/HEAD`/`config`/冲突 ref
    不覆盖、无并发 git 锁。详见 §5。
12. **P128 建议**：packed-refs 写、git index 生成（DIRC v2）、sha1 仓库全链路（对象格式切换）、submodule
    （gitlink/`.gitmodules`）、delta/pack 写出、增量/选择性导出、`--force` 与 reflog、测试固化（§6）。

---

## 1. 背景

### 1.1 P126 之后：git → .code 有了，.code → git 还没有

P126 落地了只读导入翻译层：真实 git 仓库的 `.git/objects/pack/*.idx` + `*.pack`（SHA-1 + zlib +
OFS/REF delta）被解析、翻译成 `.code` 的 SHA-256 对象，写入 `.code/objects/<2>/<62>`、
`.code/import.map`、`.code/refs/imported/*` 与 `.code/imported/HEAD`，且**永不写 `.git`**
（[123 §0](123-p126-gitpack-import.md)）。导入后的历史可以被 `vcs log`/`cat-file`/`checkout` 等既有
命令消费，但方向是单向的：

| 方向 | 状态 | 关键缺口 |
| --- | --- | --- |
| git → `.code`（导入） | **P126 已实现**：pack/idx v2 + delta + 结构翻译 + refs | 只读 pack（须先 `git gc`）；不读 loose git 对象 |
| `.code` → git（导出） | **本轮（P127）设计面** | 需要反向翻译、SHA-1 计算、zlib loose 写出、git ref/HEAD/config 落地 |

P125 的验收建议里也明确把「反向导出到 git」列为 P127 候选（[122-p125-gate-recovery.md:389](122-p125-gate-recovery.md)
「不做（留 P127+）：写 pack / 推回 git」）。P127 先做**最小正确路径**：写 loose 对象 + loose refs，
让真实 git 能直接 `git fsck`/`git log` 读取；写 pack/delta 留 P128（§6）。

### 1.2 两个 oid 世界的反向方向

对象信封两边一致：`<type> <decimal size>\0<payload>`；不一致的是**对象名与 payload 内的引用宽度**。
P126 的映射（SHA-1 → SHA-256）与 P127 的反向映射（SHA-256 → SHA-1）是同一张表的两向：

| 对象 | `.code`（SHA-256 世界）payload | P127 反向后（git SHA-1 世界）payload | 长度变化 |
| --- | --- | --- | --- |
| blob | bytes（逐字节） | 原样 | 0 |
| tree | 每条 `<mode> <name>\0` + **32B raw oid** | 每条 `<mode> <name>\0` + **20B raw oid** | 每条 **-12B** |
| commit | `tree <64 hex>` / `parent <64 hex>` | `tree <40 hex>` / `parent <40 hex>` | 每个引用 **-24B** |
| tag | `object <64 hex>` + `type <name>` | `object <40 hex>` + `type <name>` | 首行 **-24B** |

反向翻译完成后按 git 信封重算 **SHA-1**（`SHA-1("<type> <size>\0<payload>")`）作为目标 git 对象名；
blob 的 payload 不变但对象名从 64 hex 变回 40 hex。只要 `.code` 对象来自 P126 的导入且
`.code/import.map` 完好，P127 反推出的 SHA-1 就应与原 git 仓库逐对象一致（§4.3 的往返对拍就是验证这一点）。

### 1.3 git 仓库常有 packed-refs，而 `.code` 的 refs 层只有 loose

`git gc`（以及 `git pack-refs --all`）会把 `refs/heads/*`、`refs/tags/*` 折叠进 `.git/packed-refs`，
loose ref 文件随之删除；读取时必须 **loose 优先、loose 缺失才回退 packed**
（[ai/kb/29-git-internals-kb.md:241-272](../../ai/kb/29-git-internals-kb.md)）。

- P126 的**读 git 侧**已经实现了这个语义：`packed-refs` 先读、loose 覆盖
  （[code_vcs_gitpack.cpp:1576-1639](../../src/code/code_vcs_gitpack.cpp)、
  [:1668-1693](../../src/code/code_vcs_gitpack.cpp)）。
- 但 `.code` **自己**的 refs 层从 P106 起就只读 loose 文件：
  「missing behavior: packed-refs … are not here」
  （[code_vcs_refs.h:35](../../src/code/code_vcs_refs.h)）；`list_refs` 只在 `.code/refs/<prefix>`
  目录存在时遍历 loose（[:471-478](../../src/code/code_vcs_refs.cpp)），`resolve_rev` 也只读
  `refs/...` 文件（[:80-127](../../src/code/code_vcs_refs.cpp)）。
- 影响：(a) 大量 ref 的 `.code` 仓库无法收敛成单文件（P126 的 `import.map` 只解决对象映射，不解决
  refs 数量）；(b) 导出/解析 ref 时需要与 git 一致的「packed 回退 + loose 优先」语义，
  否则导出会漏 ref。P127 把同一套语义补到 `.code` 侧，并作为 `export-git` 的 ref 读入口（§2.7）。

### 1.4 为什么本轮只写 loose 对象，不写 git pack

| 方案 | 优点 | 代价/风险 | 本轮取舍 |
| --- | --- | --- | --- |
| 写 **loose zlib 对象** + loose refs | 最小正确路径；git 直接可读；`git fsck` 可验证；失败重跑简单 | 对象多时文件多、无压缩率优化 | **采用** |
| 写 git `pack-<sha>.pack` + `.idx`（含 delta） | 紧凑、接近 `git gc` 产物 | 需要 idx v2 写侧、CRC32、delta 编码、pack 校验和；复杂度独立 | P128+（§6 #5） |
| 写 `.git/index` + 工作树 | `git status` 立即干净 | 需要 DIRC v2 写侧 + 工作树 materialize | P128（§6 #2） |

导出的目标不是「和 `git gc` 产物逐字节一样」，而是**生成一个真实 git 能读、能校验、能与原仓库对拍的
仓库**；先用 loose 把正确性钉住，压缩/打包是后续性能轮。

### 1.5 本轮范围与非目标

| 类别 | 内容 |
| --- | --- |
| **读（源 `.code`）** | `.code/objects/<2>/<62>`（loose 优先，[VSPK](../../src/code/code_vcs_pack.h) pack 回退）、`.code/refs/**`（loose + 新增 packed-refs 回退）、`.code/HEAD`、可选的 `.code/import.map` |
| **写（目标 git）** | `<git-dir>/objects/<2>/<38>`（zlib loose 对象）、`<git-dir>/refs/heads/**`、`refs/tags/**` 及镜像的其它 `refs/**`、`<git-dir>/HEAD`、`<git-dir>/config`；不覆盖既有文件 |
| **读（目标 git，预检）** | 既有 `<git-dir>/packed-refs` + `<git-dir>/refs/**`（loose 优先）与 `HEAD`，仅用于冲突预检/跳过 |
| **不做** | 写 git pack/delta/index/multi-pack-index/bitmap、写 `.git/packed-refs`、写 reflog、checkout 工作树、submodule/gitlink、`--force` 覆盖、远程协议（`send-pack`）、SHA-1 碰撞防护、并发 git 锁 |

---

## 2. 设计

### 2.1 文件布局与类图（P127 设计面；行数以最终落盘为准）

| 文件 | P126 基线 | P127 角色 | 行数（回填） |
| --- | --- | --- | --- |
| [code_vcs_gitpack.h](../../src/code/code_vcs_gitpack.h) | **94** | P127 契约注释 + `cmd_export_git` 声明（与 `cmd_import_git` 同 worker） | `<!-- LEAD: 落盘行数 -->` |
| [code_vcs_gitpack.cpp](../../src/code/code_vcs_gitpack.cpp) | **2,504** | 反向翻译（tree/commit/tag）、git loose/ref 写出、目标预检、`--ref`、`cmd_export_git`；复用本 TU 的 SHA-1/SHA-256 | `<!-- LEAD: 落盘行数 -->` |
| [code_vcs_refs.h](../../src/code/code_vcs_refs.h) | **71** | `read_packed_refs` 契约 + 合并语义注释 | `<!-- LEAD: 落盘行数 -->` |
| [code_vcs_refs.cpp](../../src/code/code_vcs_refs.cpp) | **658** | `.code/packed-refs` 读侧；`list_refs`/`resolve_rev`/`ref_exists`/`read_head` 合并 packed（loose 优先） | `<!-- LEAD: 落盘行数 -->` |
| [code_vcs_pack.h](../../src/code/code_vcs_pack.h) | **180** | 新增公开 `int deflate_zlib(const std::string &in, std::string &out, std::string &err)`（对照 P126 的 `inflate_zlib`） | `<!-- LEAD: 落盘行数 -->` |
| [code_vcs_pack.cpp](../../src/code/code_vcs_pack.cpp) | **2,972** | `deflate_zlib` 包装既有编码器 `code_vcs_pack_zlib_encode` | `<!-- LEAD: 落盘行数 -->` |
| [code_vcs.h](../../src/code/code_vcs.h) | **274** | P127 契约注释、`cmd_export_git` 声明 | `<!-- LEAD: 落盘行数 -->` |
| [code_vcs.cpp](../../src/code/code_vcs.cpp) | **1,352** | `run` 分派 `export-git` + help 一行 + 薄委托 | `<!-- LEAD: 落盘行数 -->` |
| [build.ps1](../../ai/code-package/validation/build.ps1) | **39 源** | **不变**（导出复用既有 `.cpp`，不新增源文件） | — |
| [smoke.ps1](../../ai/code-package/validation/smoke.ps1) | **587 条 Check** | +3 条 P127 断言 → **590** | `<!-- LEAD: 590 条 -->` |

与 P126 同构：`Ccode_vcs_gitpack` 仍是一个 `Object` 派生 worker，`cmd_export_git` 与
`cmd_import_git` 共享同一翻译单元里的 SHA-1/SHA-256/结构解析；命令对象
`Ccode_vcs::cmd_export_git` 只做参数转发。

### 2.2 命令面：`export-git <git-dir> [--ref <ref>] [--dry-run]`

```
usage: export-git [--ref <ref>] [--dry-run] <git-dir>
```

| 参数 | 语义 |
| --- | --- |
| `<git-dir>` | 目标 git 位置（工作树路径、`.git` 目录或裸仓库目录，解析见 §2.3）；不存在时由本命令创建骨架 |
| `--ref <ref>` | **可重复**。只导出指定 ref 及其可达对象。接受：完整 ref 名（`refs/heads/<b>`、`refs/tags/<t>`、`refs/imported/...`、`refs/remotes/...`）、无 `/` 的短名（等价 `refs/heads/<name>`，与 `resolve_rev` 一致）、`HEAD`（导出 `.code/HEAD` 指向的分支或 detached oid） |
| `--dry-run` | 完成 refs/HEAD/import.map 解析、目标预检与全量反向翻译（含 SHA-1 计算），**不写任何文件**；适合先确认 `.code` 历史能否被 git 接受 |

默认（无 `--ref`）：**镜像 `.code/refs/**` 下的全部 ref**（heads / tags / P126 的 imported / remotes /
其它合法命名空间），外加 `.code/HEAD`。理由：P126 导入后分支/标签分别落在 `refs/imported/<b>` 与
`refs/imported/tags/<t>`，兼容 ref 在 `refs/heads/imported/<b>`；只有镜像全部 ref，git 侧
`git rev-list --objects --all` 的可达对象集合才能与导入前的原仓库对齐（§4.3 #1）。

`--ref` 解析规则：

1. 完整 `refs/...` 名必须在 `.code` 的**合并视图**（packed + loose，loose 优先）中存在；
2. 无 `/` 的短名按 `refs/heads/<name>` 解析（若不存在再显式失败，不猜测其它命名空间）；
3. `HEAD` 单独处理：符号引用解析到 `refs/...`，detached 时取 `.code/HEAD` 的 64 hex；
4. 重复的 `--ref` 去重；任一 `--ref` 解析失败 → `unknown ref: <ref>`，写前 exit 1（§2.9）。

### 2.3 目标 `.git` 的定位与骨架

`<git-dir>` 的解析（与 P126 读 git 目录的规则对称，[import 侧 :2073-2103](../../src/code/code_vcs_gitpack.cpp)）：

| 情形 | 判定 | 结果 |
| --- | --- | --- |
| `<arg>/.git` 是目录 | 已有工作树仓库 | `git_dir = <arg>/.git`，工作树目标 `<arg>` |
| `<arg>/.git` 是文件/链接 | linked worktree 元数据 | `vcs_error: linked git work tree metadata is not supported: <path>` |
| `<arg>` 的 basename 是 `.git`，或 `<arg>` 下同时有 `HEAD` 与 `objects/` | 裸仓库 / 直接给 git 目录 | `git_dir = <arg>` |
| 其它（不存在或普通空目录） | 新建工作树 | `git_dir = <arg>/.git`，工作树目标 `<arg>` |

新建时的骨架（**只创建缺失项**，既有项一律不覆盖）：

```
<git-dir>/objects/                    fan 目录 <2>/<38> 按对象创建
<git-dir>/objects/pack/               空目录（git 惯例；本轮不写 pack）
<git-dir>/refs/heads/
<git-dir>/refs/tags/
<git-dir>/HEAD                        "ref: refs/heads/<branch>\n" 或 "<40 hex>\n"（detached）
<git-dir>/config                      [core] repositoryformatversion/filemode/bare/logallrefupdates
```

`.git/config` 最小内容（仅新建时写；`bare = true` 用于裸仓库目标，`logallrefupdates` 让后续 git
操作自己维护 reflog；本轮不写 `.git/logs/`）：

```ini
[core]
	repositoryformatversion = 0
	filemode = true
	bare = false
	logallrefupdates = true
```

**不写**：`<git-dir>/index`（P128 #2）、`<git-dir>/objects/pack/*`（P128 #5）、`<git-dir>/packed-refs`
（P128 #1）、工作树文件、`.git/logs/**`。因此导出完成后 `git status` 会把工作树文件显示为全部
untracked/deleted，用户需 `git reset --hard`/`git checkout -- .` 才得到干净工作树（§5 #3）。

### 2.4 反向翻译：tree 32B→20B / commit 64hex→40hex / tag / blob

反向翻译在 `Ccode_vcs_gitpack::translate_object_reverse` 内按 `.code` 对象类型分派（与 P126 的
`translate_object` 镜像，[:1799-1947](../../src/code/code_vcs_gitpack.cpp)）：

| `.code` 类型（信封 type） | payload 反向变换 | 变化 | 目标 git 对象名 |
| --- | --- | --- | --- |
| `blob` | **逐字节不变** | 0 | `SHA-1("blob <n>\0"+payload)` |
| `tree` | 逐条解析 `<mode> <name>\0<32B raw oid>`；mode 文本/name 原样，**32B → 映射后的 20B**；不重排（沿用 git 的 `base_name_compare` 顺序） | 每条 -12B | SHA-1 重算 |
| `commit` | 只在 header 段（第一个空行前）替换 `tree `（恰 1 行）与 `parent `（0..N 行）的 **64 hex → 40 hex**；以空格开头的续行（gpgsig）跳过；空行后的 message 不解析、原样保留 | 每引用 -24B | SHA-1 重算 |
| `tag` | 首行 `object <64 hex> → 40 hex`；`type <name>` 原样；tagger/message/签名原样 | -24B | SHA-1 重算 |

细节与校验：

- **tree 反向解析**：与 P126 的 `parse_tree`（[:525-583](../../src/code/code_vcs_gitpack.cpp)）同规则再反向：
  mode 只允许 `0-7` 文本、长度 1..6；name 非空、不含 `/`；`\0` 后必须**恰好剩 32B**（多一字节少一字节
  都判损坏）。解析后逐条查依赖映射，把 20B raw SHA-1 写回。
- **commit / tag 反向解析**：复用 P126 的 `parse_commit`（[:588-653](../../src/code/code_vcs_gitpack.cpp)）/
  `parse_tag`（[:655-716](../../src/code/code_vcs_gitpack.cpp)）的 span 结构（offset + 64 hex），把每个
  span 的 64 hex 换成 40 hex；其余字节按 span 顺序拼接（P126 `rewrite_oids`
  [:744-778](../../src/code/code_vcs_gitpack.cpp) 的反向）。大小写统一小写 hex。
- **依赖顺序**：commit 先解析并递归其 `tree` 与每个 `parent`；tag 先递归其 `object` 目标；tree 先递归
  每个子项；blob 为叶子。因此父对象写入时依赖的 20B SHA-1 已就绪；状态机
  `0 untranslated / 1 translating / 2 translated` 同时做依赖环检测（`object dependency cycle at <oid>`）。
- **对象名重算**：`<type> <新 payload 长度>\0<payload>` → SHA-1 → 40 hex（§2.5）。
- **结构校验**：payload ≤ 64 MiB（`CODE_VCS_MAX_FILE`，[code_vcs_odb.h:10](../../src/code/code_vcs_odb.h)）；
  tree 条目 mode/name 规则同 P126；未知 type 直接失败；`.code` 读出的对象字节必须重算 SHA-256
  等于请求的 oid（§2.5），防止手工破坏的 loose/pack 对象被静默导出。
- **gitlink（submodule）**：tree 里 mode `160000` 的条目指向另一个仓库的 commit，`.code` 对象库里
  没有对应对象 → 映射缺失 → 写前失败 `object not found: <oid>`。本轮**不支持** submodule（§5 #10、§6 #4）。

### 2.5 SHA-1 计算与 zlib loose 写出

**SHA-1**：直接复用 P126 worker 自带的实现（同一翻译单元，不新增依赖）：
`code_vcs_gitpack_sha1_init/update/block/final`（[code_vcs_gitpack.cpp:341-456](../../src/code/code_vcs_gitpack.cpp)），
对 git 信封 `"<type> <decimal size>\0<payload>"` 做一次哈希，输出 40 位小写 hex。P126 已用同一实现
校验 idx/pack 的 SHA-1 校验和，所以「对象名 = SHA-1(信封)」与真实 git 一致（§4.3 对拍）。

**输入对象名校验**：`.code` 对象读出后，用 P126 自带的 SHA-256 实现
（`code_vcs_gitpack_sha256_hex`，[:329-339](../../src/code/code_vcs_gitpack.cpp)）对本轮实际字节重算
64 hex，必须等于对象 oid；不等则 `corrupt object: <oid>`。这样 `import.map` 的「文件存在即信任」边界
（[123 §5 #12](123-p126-gitpack-import.md)）在导出侧被收紧。

**zlib loose 写出**：git loose 对象 = zlib（RFC1950）压缩后的 git 信封。复用 P124 编码器：

- [code_vcs_pack.cpp:1025-1036](../../src/code/code_vcs_pack.cpp) 的 `code_vcs_pack_zlib_encode` 先分别生成
  「真实 deflate（fixed Huffman + 贪心 LZ77，[:544-…](../../src/code/code_vcs_pack.cpp)）」与
  「canonical stored 帧（[:130-…](../../src/code/code_vcs_pack.cpp)）」，取更小者；
- P127 在 [code_vcs_pack.h](../../src/code/code_vcs_pack.h) 公开
  `int Ccode_vcs_pack::deflate_zlib(const std::string &in, std::string &out, std::string &err)` 包装它
  （对照 P126 公开 `inflate_zlib` 的做法；P126 那次是 pack.h **+12** / pack.cpp **+22** 行，本轮量级相当）；
- 输出要么是 `78 9C`（fixed Huffman）要么是 `78 01`（stored）；两者都是合法 RFC1950 流，真实 git 能
  inflate（§4.3 由 `git fsck` 验证）；压缩率不如 git 的 dynamic Huffman，属性能限制（§5 #2）。

**写出**：目标 `<git-dir>/objects/<sha1[0:2]>/<sha1[2:]>`，内容 = 上述 zlib 帧。写前已存在同名文件
则跳过（内容寻址：同名必同内容）；否则走「同目录临时文件 + rename」（与
[odb store_object :993-1045](../../src/code/code_vcs_odb.cpp) 同模式），写失败删临时文件并报错。

### 2.6 自底向上、`import.map` 反向对照与校验

- **import.map 反向表**：若 `.code/import.map` 存在（P126 格式：每行 `<40 hex sha1> <64 hex sha256>`，
  [解析 :1699-1747](../../src/code/code_vcs_gitpack.cpp)），构造 `sha256 → sha1` 反向表。
  反向表不是导出的必要条件（native `.code` 没导入过就没有 map），存在时用于：
  1. 校正/校验：对每个导出对象，若反向表有该 64 hex，则 P127 重算出的 SHA-1 **必须相等**，否则
     `export translation mismatch at <sha256>`（说明 `.code` 对象被改动、map 过期或翻译 bug）；
  2. 保证 import → export 的往返对象名与原 git 完全一致（SHA-1 逐对象对拍，§4.3）。
  反向表若出现两个 sha1 映射到同一个 sha256（理论上只有 SHA-256 碰撞），报
  `import map is not one-to-one: <sha256>`，不做静默覆盖。
- **native 对象**（无 map 命中）：直接使用重算的 SHA-1，不写 map、不修改 `.code`（P127 不维护导出映射）。
- **自底向上**：递归 `translate_object_reverse(sha256)`：先递归依赖、再拼 payload、再算 SHA-1、再记录
  `sha256 → sha1`；`state=1` 时再次进入即依赖环失败；深度由对象图自然限制（复用 P126 的环检测思路）。
- **缓存与上限**：校验阶段把反向翻译后的 git 信封（或 SHA-1 映射 + zlib 帧）留在内存，总字节
  复用 `CODE_VCS_GITPACK_MAX_TOTAL`（1 GiB）；单对象 ≤ 64 MiB；对象数上限复用
  `CODE_VCS_PACK_MAX_OBJECTS`（1,048,576，[code_vcs_pack.h:67](../../src/code/code_vcs_pack.h)）。
  超限 → `export too large`（§2.9）。读对象走 `Ccode_vcs_odb::read_object`（loose 优先、pack 回退，
  [:1047-1068](../../src/code/code_vcs_odb.cpp)），所以 `.code` 是否 `pack --prune` 过都能导出。

### 2.7 refs：选择、packed-refs 解析与 loose 优先级

#### 2.7.1 源 `.code` refs（新增 packed-refs 读侧）

`.code/packed-refs` 的格式与 git 相同（P127 **只读**，写侧是 P128 #1）：

```text
# pack-refs with: peeled fully-peeled sorted
<64 hex sha256> refs/heads/master
<64 hex sha256> refs/heads/topic
^<64 hex sha256>                          （annotated tag 的剥离目标；P127 读入后跳过）
```

新增 `Ccode_vcs_refs::read_packed_refs(std::map<std::string,std::string> &refs, std::string &err)`：

- 路径 `<repo>/.code/packed-refs`（经 `ref_path`，[refs.cpp:74-78](../../src/code/code_vcs_refs.cpp)）；
- 跳过空行与 `#` 头行；`^` 开头的剥离行跳过（导出只用 ref 直接值，不做 tag 剥离）；
- 每行 `<64 hex> <refname>`：对象名必须通过 `code_vcs_is_sha`（64 hex，`.code` 是 SHA-256）；
  ref 名必须通过 `code_vcs_is_valid_ref_name`；格式错误 → `invalid packed refs line: <path>` /
  `invalid packed refs object name: <path>`；
- 大小上限复用 `CODE_VCS_MAX_FILE`；文件不存在 → 0（不是错误）。

**合并语义（loose 优先）**，改四处读入口：

| 入口 | 现状 | P127 |
| --- | --- | --- |
| `list_refs(prefix, refs)`（[:471-478](../../src/code/code_vcs_refs.cpp)） | 只遍历 `.code/refs/<prefix>` loose；目录不存在直接返回 0 | 先装载 packed 中该 prefix 的条目，再 walk loose 覆盖（loose 优先）；loose 目录不存在也保留 packed 结果 |
| `walk_refs`（[:480-534](../../src/code/code_vcs_refs.cpp)） | 递归 loose 目录 | 不变（仍负责 loose 侧读取与覆盖），由 `list_refs` 合并 |
| `resolve_rev`（[:80-127](../../src/code/code_vcs_refs.cpp)） | 只读 `ref_path(rev)` 文件 | loose 文件不存在时回退 packed 合并视图；`HEAD` 符号引用同样走合并视图 |
| `ref_exists`（[:394-398](../../src/code/code_vcs_refs.cpp)）/ `read_head`（[:129-175](../../src/code/code_vcs_refs.cpp)） | 只看 loose 文件 | `ref_exists` 认 packed；`read_head` 的符号分支若 loose ref 文件缺失，先查 packed（仍缺失才是 unborn） |

写命令不受影响：`update_ref_atomic`/`create_ref_locked` 本来就写 loose 文件，loose 天然覆盖 packed；
P127 不改变写语义。**兼容性**：P0–P126 的仓库没有 `.code/packed-refs`，上述路径全部走原逻辑，
既有输出/退出码不变；`export-git` 是第一个显式消费 packed 视图的命令，`branch`/`tag`/`gc` 等在用户
手工放入 packed-refs 后也会看到（属新增能力，不是冻结输出变化）。

#### 2.7.2 目标 `.git` refs 预检（loose 优先）

目标 git 已存在时（例如向既有仓库导出），先做**只读冲突预检**，解析口径复用 P126 读
`.git/packed-refs` 的实现（[:1576-1639](../../src/code/code_vcs_gitpack.cpp)），再遍历
`<git-dir>/refs/**`，**loose 覆盖 packed**：

| 预检结果 | 动作 |
| --- | --- |
| 同名 ref 不存在 | 允许写（loose 文件） |
| 同名 ref 存在且值相同 | 跳过，不重写 |
| 同名 ref 存在且值不同 | **写前失败**：`existing git ref differs: <ref>`（本命令不覆盖既有历史；`--force` 是 P128） |
| 既有 `<git-dir>/HEAD` | 永不覆盖：值相同跳过，不同则 `vcs_warn("existing git HEAD kept: ...")` 继续（与 P126「既有 ref kept」策略一致，[123 §2.8](123-p126-gitpack-import.md)） |
| 既有 `<git-dir>/config` | 永不覆盖（缺 core 段时 git 自己也能工作；不修改用户配置） |

#### 2.7.3 ref 名映射与 HEAD

- **ref 名逐字保留**：`.code/refs/heads/<b>` → `<git-dir>/refs/heads/<b>`，
  `.code/refs/tags/<t>` → `<git-dir>/refs/tags/<t>`，P126 的 `refs/imported/<b>` 与
  `refs/heads/imported/<b>` 也按原名写到目标 git（git 接受任意合法 `refs/...` 名）。
  本命令**不做** `refs/imported/` ↔ `refs/heads/` 的改名还原；导入前后的 ref 名差异在 §5 #7 说明。
- **HEAD**：从 `.code/HEAD` 解析（[refs read_head :129-175](../../src/code/code_vcs_refs.cpp)）：
  - 符号引用且目标 ref 在导出集合内 → `<git-dir>/HEAD` = `ref: <refname>\n`（P126 新建的 `.code`
    的 HEAD 是 `ref: refs/imported/<branch>`，git 侧会写成同名字符引用）；
  - detached oid（64 hex）→ 翻译成 SHA-1 后写 `<40 hex>\n`；
  - 符号引用目标不在导出集合内 → 依次回退：导出集合里字典序第一个分支 → 第一个 ref 的目标 oid
    （detached）→ 无 ref 时报 `nothing to export: <repo>`。
  既有 `<git-dir>/HEAD` 永不覆盖（上表）。
- **写 refs**：`code_vcs_write_file_locked`（临时文件 + fsync + rename，与 P126 write_ref
  [:1953-1994](../../src/code/code_vcs_gitpack.cpp) 同一模式）写 `<sha1 40 hex>\n`；父目录缺失时创建；
  写失败 `can not write git ref: <ref>`。

### 2.8 写序、冲突预检与失败原子性

执行顺序（`--dry-run` 在 4 之后返回）：

1. **定位源**：`Ccode_vcs::find_repo()` 向上找 `.code`（[code_vcs.h:263](../../src/code/code_vcs.h)）；
   没有 → `not a repository (no .code directory from <cwd>)`。
2. **读源 refs**：`read_head` + 合并视图（packed + loose，loose 优先）；按 `--ref` 解析根集合；
   根集合为空 → `nothing to export`。校验：heads 必须指向 commit；tags 必须指向存在的对象；
   detached HEAD 的目标必须存在。
3. **目标预检**：按 §2.3 定位/判定目标 git 目录；既有 packed-refs/loose refs/HEAD/config 按 §2.7.2
   检查冲突；目标是 linked worktree（`.git` 为文件）→ 写前失败。
4. **全量反向翻译**：从根集合递归翻译所有可达对象（§2.4/§2.6）：结构解析、SHA-256 输入校验、
   SHA-1 计算、import.map 反向对照、依赖环检测、大小/数量上限。**任何失败都发生在第一个写操作之前**。
5. **写 loose 对象**：逐个写 `<git-dir>/objects/<2>/<38>`；已存在跳过（内容寻址）。
6. **写 config / HEAD**：仅创建缺失项（§2.3）；HEAD 按 §2.7.3 选择。
7. **写 refs**（最后）：loose ref 文件，内容为 40 hex + LF；冲突在步骤 3 已排除，写入失败立即报错。
8. **输出**：`vcs_export_git=ok ...`（§2.9）。

**原子性边界**（如实）：

- 校验全部在写前完成，坏 `.code`/坏 ref/目标冲突不会留下半截 ref；
- 步骤 5 中途失败（磁盘满/权限）→ 留下部分 loose 对象（内容寻址，无害；重跑补齐），refs/HEAD 未写；
- 步骤 7 中途失败 → 部分 ref 已写、部分未写；重跑时值相同的 ref 跳过、目标冲突预检仍成立，幂等收敛；
- 不提供跨文件事务；不检测并发 `git` 进程（§5 #12）。

### 2.9 输出契约与错误面

| 场景 | stdout | exit |
| --- | --- | --- |
| 正常导出 | `vcs_export_git=ok objects=N trees=T commits=C tags=G refs=R dir=<git-dir>`（一行） | 0 |
| `--dry-run` | `vcs_export_git=ok objects=N trees=T commits=C tags=G refs=R dry_run=1`（不写文件） | 0 |
| 参数错误 | `vcs_error: usage: export-git [--ref <ref>] [--dry-run] <git-dir>` / `vcs_error: unknown option: <opt>` | 1 |
| 无 `.code` | `vcs_error: not a repository (no .code directory from <cwd>)` | 1 |
| 未知 `--ref` | `vcs_error: unknown ref: <ref>` | 1 |
| 无可导出内容 | `vcs_error: nothing to export: <repo>` | 1 |
| 目标冲突 | `vcs_error: existing git ref differs: <ref>` | 1 |
| linked worktree | `vcs_error: linked git work tree metadata is not supported: <path>` | 1 |
| 坏对象 | `vcs_error: corrupt object: <oid>` / `vcs_error: object not found: <oid>` | 1 |
| 翻译对照失败 | `vcs_error: export translation mismatch at <sha256>: <detail>` | 1 |
| import.map 异常 | `vcs_error: import map is not one-to-one: <sha256>` / `vcs_error: invalid import map line in: <path>` | 1 |
| packed-refs 异常 | `vcs_error: invalid packed refs line: <path>` | 1 |
| 写失败 | `vcs_error: can not write git object: <path>` / `can not write git ref: <ref>` / `can not write git HEAD/config: <path>` | 1 |

计数口径：`objects` = 本次导出的唯一对象数（blob+tree+commit+tag）；`trees/commits/tags` = 目标 git
类型计数；`refs` = 实际导出（含已存在且同值跳过）的 ref 数；`dir` = 目标 git 目录绝对路径。
`<detail>` 文本类别见附录 B；细节文本不逐字冻结（新增文本，不属于 P106–P126 冻结行）。

### 2.10 分派、help、常量与行数预算

- **分派**：`Ccode_vcs::run` 增加 `else if (cmd == "export-git") ret = this->cmd_export_git(args);`
  （对照 import-git 在 [code_vcs.cpp:154](../../src/code/code_vcs.cpp)）；
  `cmd_export_git` 只做 `return this->gitpack.cmd_export_git(args, *this);`（对照
  [:1334-1337](../../src/code/code_vcs.cpp)）。
- **help**：`cmd_help` 增加一行（67 → **68** 行）：

  ```text
  export-git <git-dir> [--ref <ref>] [--dry-run]  write .code sha256 history as git sha1 loose objects
  ```

- **动作表/枚举不变**：`export-git` 是 vcs 子命令，不新增 action；`vcs` 仍 `BIT20`、
  `CODE_ACTION_COUNT`=21、64 个壳类空壳不变。
- **常量（复用为主，新增仅目录/路径类）**：

| 常量/值 | 来源 | 用途 |
| --- | --- | --- |
| `CODE_VCS_GITPACK_SHA1_SIZE/HEX` = 20/40 | [gitpack.cpp:19-20](../../src/code/code_vcs_gitpack.cpp) | git 对象名 |
| `CODE_VCS_GITPACK_SHA256_SIZE/HEX` = 32/64 | [:21-22](../../src/code/code_vcs_gitpack.cpp) | `.code` 对象名/输入校验 |
| `CODE_VCS_GITPACK_MAX_OBJECT` = 64 MiB | [:30](../../src/code/code_vcs_gitpack.cpp) | 单对象上限 |
| `CODE_VCS_GITPACK_MAX_TOTAL` = 1 GiB | [:31](../../src/code/code_vcs_gitpack.cpp) | 本次导出翻译缓存/解码总量 |
| `CODE_VCS_PACK_MAX_OBJECTS` = 1,048,576 | [pack.h:67](../../src/code/code_vcs_pack.h) | 对象数上限 |
| `CODE_VCS_MAX_DEPTH` = 128 | [odb.h:12](../../src/code/code_vcs_odb.h) | ref 目录/路径深度 |
| 新增 `CODE_VCS_GITPACK_EXPORTED_HEAD`/目录常量 | 设计面 | `HEAD`/`config`/`objects`/`refs` 相对路径 |
| 新增 `.git/config` 模板 | 设计面 | `[core]` 四行；只新建时写 |

- **行数预算（回填）**：不新增 `.cpp`，build 39 源不变；vcs 相关文件行数基线 **26 文件 / 17,685 行**
  （§4.4），P127 落盘后见 `<!-- LEAD: vcs 26 文件 / 行数 -->`。

---

## 3. 使用示例

> **口径说明**：P127 的实现（`cmd_export_git` / packed-refs 读侧）由实现轮落盘，本节命令与输出是
> **设计口径的预期值**（计数随夹具对象数而定）；端到端实测输出由 Lead 在实现落盘后按 §4.3 复跑回填
> （`<!-- LEAD: ... -->`）。P126 的导入命令已实测（[123 §3](123-p126-gitpack-import.md)），本节直接复用。

### 3.0 夹具

```powershell
# 夹具 A：native .code（未经 git 导入）+ 一个分支 + 两个标签
mkdir E:\work\p127-a; cd E:\work\p127-a
code_cli.exe vcs init .
"hello p127" > a.txt
code_cli.exe vcs add a.txt
code_cli.exe vcs commit -m "first commit"
code_cli.exe vcs branch topic
code_cli.exe vcs tag v1                    # 轻量标签 -> commit
code_cli.exe vcs tag v2 -m "release v2"    # annotated 标签 -> tag 对象

# 夹具 B：真实 git 仓库（P126 导入源）
git init E:\work\p127-b; cd E:\work\p127-b
git config user.name p127; git config user.email p127@example.com
"hello back" > a.txt; git add a.txt; git commit -m "first commit"
git branch topic
git tag v1; git tag -a v2 -m "release v2"
git gc --aggressive --prune=now
git pack-refs --all                        # 让 refs 进入 .git/packed-refs
```

### 3.1 从 native `.code` 导出到新 git 仓库（预期）

```powershell
cd E:\work\p127-a
code_cli.exe vcs export-git E:\work\p127-a-git
# 预期：vcs_export_git=ok objects=4 trees=1 commits=1 tags=1 refs=4 dir=E:\work\p127-a-git\.git
# （1 blob + 1 tree + 1 commit + 1 annotated tag；refs = master/topic/v1/v2）
```

预期写入内容：

```text
E:\work\p127-a-git\.git\objects\<2>\<38>         4 个 zlib loose 对象（git 信封压缩）
E:\work\p127-a-git\.git\refs\heads\master        40 hex
E:\work\p127-a-git\.git\refs\heads\topic         40 hex
E:\work\p127-a-git\.git\refs\tags\v1             40 hex（轻量 -> commit 的 SHA-1）
E:\work\p127-a-git\.git\refs\tags\v2             40 hex（annotated tag 对象的 SHA-1）
E:\work\p127-a-git\.git\HEAD                     "ref: refs/heads/master\n"
E:\work\p127-a-git\.git\config                   [core] repositoryformatversion/filemode/bare/logallrefupdates
```

预期 git 侧验证（`<!-- LEAD: 实测表达式/退出码 -->`）：

```powershell
git -C E:\work\p127-a-git fsck --full        # 预期 exit 0，无 error/missing
git -C E:\work\p127-a-git log --oneline      # 预期 "first commit"
git -C E:\work\p127-a-git status             # 预期：无 index，工作树文件显示 deleted/untracked（§5 #3）
```

### 3.2 从 P126 导入的 `.code` 导出回 git（往返，预期）

```powershell
cd E:\work\p127-b
code_cli.exe vcs import-git .                 # P126（已实测，见 123 §3.3）
# 预期（夹具 B 是 1 blob + 1 tree + 1 commit + 1 annotated tag）：
# vcs_import_git=ok objects=4 trees=1 commits=1 tags=1 refs=4 map=<repo>\.code\import.map

code_cli.exe vcs export-git E:\work\p127-b-git
# 预期：vcs_export_git=ok objects=4 trees=1 commits=1 tags=1 refs=6 dir=...
# 默认镜像 .code/refs/**：refs/heads/imported/{master,topic} + refs/imported/{master,topic}
# + refs/imported/tags/{v1,v2} 共 6 个 ref 按原名写到目标 git（§2.7.3）
git -C E:\work\p127-b-git fsck --full          # 预期 exit 0
```

往返对拍（§4.3）：导出的 `git rev-list --objects --all` 对象集合应与 `E:\work\p127-b` 一致
（对象名逐字相同，因为 import.map 反向对照保证 SHA-1 还原）；ref 名不还原（§5 #7），对拍按对象集合
与逐对象字节进行。

### 3.3 `--ref` 过滤（预期）

```powershell
cd E:\work\p127-a
code_cli.exe vcs export-git E:\work\p127-only-topic --ref refs/heads/topic
# 预期：vcs_export_git=ok objects=3 trees=1 commits=1 tags=0 refs=1 dir=E:\work\p127-only-topic\.git
# （只导出 topic 指向的 commit + 其 tree/blob）
code_cli.exe vcs export-git E:\work\p127-only-tag --ref refs/tags/v2
# 预期：导出 annotated tag v2 及其 target（objects=3 trees=1 commits=1 tags=1 refs=1）
code_cli.exe vcs export-git E:\work\p127-short --ref v2
# 预期：vcs_error: unknown ref: v2（短名只解析 refs/heads/<name>，标签须写 refs/tags/v2）
code_cli.exe vcs export-git E:\work\p127-bad --ref no-such-ref
# 预期：vcs_error: unknown ref: no-such-ref    exit 1
```

同名 ref 冲突（目标已有不同历史）预期：

```powershell
code_cli.exe vcs export-git E:\work\p127-existing   # 该目录 .git/refs/heads/master 已存在且值不同
# 预期：vcs_error: existing git ref differs: refs/heads/master    exit 1
# 且不写任何新对象（预检在写前，§2.8）
```

### 3.4 `--dry-run`（预期）

```powershell
cd E:\work\p127-a
code_cli.exe vcs export-git E:\work\p127-dry --dry-run
# 预期：vcs_export_git=ok objects=4 trees=1 commits=1 tags=1 refs=4 dry_run=1
# 预期：E:\work\p127-dry 不会被创建（一个文件都不写）
```

### 3.5 `.code/packed-refs` 读侧与 loose 优先级（预期）

P127 只读 `.code/packed-refs`（写侧 P128 #1）。手工放入后：

```powershell
cd E:\work\p127-a
@"
# pack-refs with: peeled fully-peeled sorted
$(Get-Content .code\refs\heads\master) refs/heads/master
"@ | Set-Content -Encoding ascii E:\work\p127-a\.code\packed-refs
Remove-Item .code\refs\heads\master          # 模拟 git pack-refs 后的 loose 删除
code_cli.exe vcs rev-parse master
# 预期：vcs_rev=<master 的 64 hex>（loose 缺失，回退 packed 合并视图）

# loose 覆盖 packed：loose 写成另一个 commit 的 oid
Set-Content -Encoding ascii .code\refs\heads\master (Get-Content .code\refs\heads\topic)
code_cli.exe vcs rev-parse master
# 预期：vcs_rev=<topic 的 64 hex>（loose 优先于 packed）
```

### 3.6 错误场景（预期）

```powershell
cd C:\empty-dir
code_cli.exe vcs export-git out
# vcs_error: not a repository (no .code directory from C:\empty-dir)        exit 1

cd E:\work\p127-a
code_cli.exe vcs export-git out --bogus
# vcs_error: unknown option: --bogus
# vcs_error: usage: export-git [--ref <ref>] [--dry-run] <git-dir>          exit 1

# 手工截断一个 .code loose 对象后导出
# vcs_error: corrupt object: <oid>                                           exit 1（写前失败）

# 目标 .git 是文件（linked worktree）
# vcs_error: linked git work tree metadata is not supported: <path>           exit 1
```

---

## 4. 验证

### 4.1 官方门禁（Lead 回填）

| 门禁 | 期望 | 结果 |
| --- | --- | --- |
| `build.ps1` | **39 源不变**（无新增 `.cpp`）、0 error / 0 warning | `<!-- LEAD: build 0 error / 0 warning，39 源 -->` |
| `build_gen.ps1` | `[build_gen] ok` | `<!-- LEAD: [build_gen] ok -->` |
| `smoke.ps1` | **pass=590 fail=0**（587 + 3 条 P127 断言） | `<!-- LEAD: pass=590 fail=0，P127 断言全绿 -->` |
| `vcs help` | **68 行**（67 + export-git 1 行） | `<!-- LEAD: vcs help 68 行 -->` |
| action_diff | 动作表/枚举不变（vcs=BIT20、CODE_ACTION_COUNT=21） | `<!-- LEAD: action_diff ok，表不变 -->` |
| capability | 35/35/0/0（只追加 note） | `capability=ok total=35 supported=35 partial=0 planned=0`（本文档轮实测，见 §7） |
| `doc_links_check.py` | `doc_links=ok`（本文含相对链接） | `doc_links=ok files=129 links=2090`（本文档轮写出后实测，2026-12-01） |
| git 2.45.2 `git fsck` / 往返对拍 | 导出仓库 `git fsck --full` 通过、对象名与原件一致 | `<!-- LEAD: git fsck exit 0；rev-list 对象集合相等；逐对象 cat-file 相等 -->` |
| POSIX 分支 | 只编译不运行（沿用既有边界） | `<!-- LEAD: POSIX compile -->` |

### 4.2 3 条新增 smoke 断言口径

P127 的 3 条断言应覆盖「能导出、能过滤、packed-refs 读侧」三个面（具体断言文本以
[smoke.ps1](../../ai/code-package/validation/smoke.ps1) 落盘为准）：

1. **导出成立**：native `.code` 仓库执行 `vcs export-git <tmp>\out`，退出 0 且输出匹配
   `vcs_export_git=ok objects=[0-9]+ trees=[0-9]+ commits=[0-9]+ tags=[0-9]+ refs=[0-9]+ dir=`，
   且 `<tmp>\out\.git\HEAD`、`<tmp>\out\.git\config`、`<tmp>\out\.git\refs\heads\<b>` 存在，
   `<tmp>\out\.git\objects\<2>\<38>` 至少有一个 loose 对象。
2. **`--ref` 过滤**：`vcs export-git out2 --ref refs/heads/<topic>` 输出 `refs=1`，目标只有
   `refs/heads/<topic>` 一个 ref，且 `refs/heads/master` 不存在；`--ref no-such-ref` 退出 1。
3. **`.code/packed-refs` 读侧 + loose 优先级**：手工写 `.code/packed-refs`（`refs/heads/master` →
   oidA）并删除对应 loose ref 后，`vcs rev-parse master` 返回 oidA；再写 loose `master` = oidB 后
   `vcs rev-parse master` 返回 oidB（loose 优先）。

`<!-- LEAD: 以上为断言口径；实际 3 条 Check 文本与 pass=590 以 smoke.ps1 落盘/复跑为准 -->`

### 4.3 git 2.45.2 `git fsck` / 往返对拍方法

本机 git 版本为 **2.45.2.windows.1**（P126 对拍同环境）。对拍分两组：

**A. native `.code` → git（无原 git 仓库可比，验证自洽）**

1. `vcs export-git <out>`；`git -C <out> fsck --full` 必须 exit 0 且无 `error:`/`missing`（允许无
   `dangling`，因为只导出可达对象）；
2. `git -C <out> log --oneline`、`git -C <out> cat-file -p <oid>` 可读；
3. `git -C <out> gc` 成功（证明 loose 对象可被 git 正常打包/压缩）；
4. 反向验证：对 `<out>` 执行 `git gc` 后 `vcs import-git <out>` 导入回 `.code`，新 `import.map`
   的 sha256 列应等于原 `.code` 的对象集合（32B/64 hex 往返是恒等变换）→ 双向闭环。

**B. git → `.code` → git（P126 导入后再导出，验证逐对象还原）**

1. 夹具 B 先 `git gc --aggressive --prune=now`（P126 只读 pack）+ `git pack-refs --all`（packed refs）；
2. `vcs import-git .`（P126）→ `vcs export-git <out>`（P127）；
3. **对象名逐字对拍**：`git -C E:\work\p127-b rev-list --objects --all | Sort-Object` 与
   `git -C <out> rev-list --objects --all | Sort-Object` 必须相等（导出的 SHA-1 通过 import.map 反向
   还原，逐对象一致）；
4. **逐对象字节**：对每个对象 `git cat-file -p <sha1>` 在两个仓库输出逐字节相同（blob 必然相同；
   tree/commit/tag 的 40 hex 引用与其余字节也必须相同）；
5. **refs 可达**：原仓库 heads/tags 的目标对象集合 ⊆ 导出仓库可达集合（ref 名不要求相同，§5 #7）；
6. **损坏矩阵**：截断/篡改 `.code` loose 对象、删除依赖对象、伪造 `.code/packed-refs` 行、
   目标 ref 冲突 → 全部 `vcs_error` + exit 1，且目标不出现悬空 ref；
7. `git fsck --full` 在两组都必须 exit 0。

```powershell
git --version                                   # git version 2.45.2.windows.1
git -C E:\work\p127-b-git fsck --full
git -C E:\work\p127-b rev-list --objects --all > $env:TEMP\p127-orig.txt
git -C E:\work\p127-b-git rev-list --objects --all > $env:TEMP\p127-exp.txt
Compare-Object (Get-Content $env:TEMP\p127-orig.txt) (Get-Content $env:TEMP\p127-exp.txt)  # 预期无输出
```

### 4.4 文档轮证据（P126 源码快照 + 可自查项，2026-12-01）

| 项 | 实测 | 来源 |
| --- | --- | --- |
| P126 源码快照 | `gitpack.h` **94 行** / `gitpack.cpp` **2,504 行**；`pack.h` 180 / `pack.cpp` 2,972；`refs.h` 71 / `refs.cpp` 658；`odb.h` 137 / `odb.cpp` 1,312；`gc.h` 63 / `gc.cpp` 510；`code_vcs.h` 274 / `code_vcs.cpp` 1,352 | 逐文件 `(Get-Content).Length` 实测（2026-12-01，07:36–07:43 落盘） |
| vcs 规模基线 | **26 文件 / 17,685 行**（与 [123 §4.4](123-p126-gitpack-import.md) 一致） | `Get-ChildItem src\code\code_vcs*` 逐文件计数 |
| build 源列表 | **39**（[build.ps1:14-54](../../ai/code-package/validation/build.ps1) 的 `$sources` 数组，export-git 不新增源文件） | 静态读取 |
| help 基线 | `cmd_help` printf **67 行**（[code_vcs.cpp:168-234](../../src/code/code_vcs.cpp)） | 静态计数 |
| smoke 基线 | **587 条** `Check '...'`（P126 基线；+3 后应为 590） | `Select-String "Check '"` 计数 |
| vcs 子命令基线 | **31** 个（`init` … `import-git`，[code_vcs.cpp:124-154](../../src/code/code_vcs.cpp)） | 静态计数 |
| P126 复用点 | SHA-1 [:341-456](../../src/code/code_vcs_gitpack.cpp)、SHA-256 [:329-339](../../src/code/code_vcs_gitpack.cpp)、tree/commit/tag 解析 [:525-716](../../src/code/code_vcs_gitpack.cpp)、refs 读 [:1576-1693](../../src/code/code_vcs_gitpack.cpp)、import.map [:1699-1769](../../src/code/code_vcs_gitpack.cpp)、翻译 [:1799-1947](../../src/code/code_vcs_gitpack.cpp)、git dir 解析 [:2073-2103](../../src/code/code_vcs_gitpack.cpp) | 只读源码 |
| capability | `capability=ok total=35 supported=35 partial=0 planned=0`（本文写 capability.json 后复跑） | 本文档轮实测（§7） |
| 端到端导出/`git fsck`/往返 | **待 P127 实现落盘后由 Lead 回填**（§4.1/§4.3） | — |

### 4.5 待 Lead 回填清单

1. `build.ps1` 0 error / 0 warning（39 源）与 `build_gen.ps1` 结果；
2. `smoke.ps1` **pass=590 fail=0** 及 3 条新增断言的文本/覆盖；
3. `vcs help` 落盘行数（应 **68**）与 export-git 行文本；
4. `action_diff` / POSIX 分支编译结果；
5. git 2.45.2 `git fsck --full` + 往返对拍（对象集合、逐对象字节、refs 可达、损坏矩阵）；
6. `capability_check.py` / `doc_links_check.py` 最终输出；
7. P127 实现文件最终行数与本文 §2.1/§7 数字一致性（若落盘后继续改，以最终代码为准）；
8. commit message（一行英文 ≤72 字符）与 tag（`code-package-p127`，是否推送由 Lead 定）；
9. `doc/code-database/README.md` 的文档索引（01–123 → 01–124）由 Lead 收口（本文写域外）。

---

## 5. 限制（如实）

1. **单次全量导出**：每次运行都从选定 refs 重新走完整对象图并重新翻译/写对象；没有导出映射表、
   断点续跑、`--since`/路径/时间窗选择性导出。已存在的同名 loose 对象会跳过（内容寻址），所以重跑
   不会重复压缩，但图遍历与 SHA-1 计算仍全量；对象数/字节超上限直接报错（§2.6）。
2. **无 delta 写出**：只写 loose 对象，不生成 `pack-<sha>.pack`、不写 idx、不做 OFS/REF delta；
   大量对象时目标 git 目录是海量小文件，仓库体积大于 `git gc` 产物。压缩用的 deflate 是 P124 的
   fixed Huffman + 贪心 LZ77（不是 git 的 dynamic Huffman），压缩率/速度**需实测确认**；
   导出后建议由用户执行 `git gc`/`git repack` 收纳（属 git 侧操作，不在本轮）。
3. **无 git index / 工作树**：不写 `<git-dir>/index`、不 checkout 工作树；导出后 `git status`
   会把工作树文件显示为 deleted/untracked，直到 `git reset --hard`/`git checkout -- .`。
   DIRC v2 写侧在 P128 #2。
4. **无 multi-pack / packed 目标**：不写 `objects/pack/*`、multi-pack-index、bitmap、commit-graph、
   alternates；也不写 `.git/packed-refs`（目标 refs 全是 loose，git 之后可自行 pack-refs）。
5. **SHA-1 只作兼容标识，不是安全边界**：SHA-1 存在已知碰撞（SHAttered）；本轮不实现 git 的
   SHA-1 碰撞检测（sha1dc）与「同 SHA-1 不同内容」防护。`.code` 的对象身份仍是 SHA-256；导出时
   用 SHA-256 重新校验源对象、用 import.map 反向对照 SHA-1，只能发现不一致，不能抵御恶意构造的
   SHA-1 碰撞。不可把本命令当作完整性/安全性证明。
6. **import.map 依赖**：只有 map 命中且一致的导入对象才能保证 SHA-1 与「某个原 git 仓库」逐字相同；
   native `.code` 对象得到的是新计算的 SHA-1（与任何既有 git 仓库无关）。map 被手工改坏/过期的对象
   会触发 `export translation mismatch`，不会静默导出错误对象。
7. **ref 名不还原**：ref 名逐字镜像 `.code`。P126 导入的仓库导出后，分支是
   `refs/heads/imported/<b>`、标签是 `refs/imported/tags/<t>`，不是原 git 的 `refs/heads/<b>`/
   `refs/tags/<t>`；对象级往返对拍不受影响（§4.3），ref 名还原/重命名策略留 P128。
8. **不做 tag 剥离**：annotated tag 导出为 tag 对象（ref 指向 tag oid），轻量标签指向 target；
   `.code/packed-refs` 的 `^` 剥离行读入后跳过；不写目标 `.git/packed-refs` 的 peel 行。
9. **既有目标不覆盖**：既有 `.git/HEAD`、`.git/config` 永不覆盖；既有同名但值不同的 ref 在写前
   失败（无 `--force`）；因此不能向已存在不同历史的 git 仓库「增量更新」同一分支。
10. **submodule / gitlink 不支持**：tree 里的 `160000` gitlink 指向的对象不在 `.code` 对象库中，
    导出在写前失败（`object not found`）；`.gitmodules`、嵌套仓库均不处理（P128 #4）。
11. **对象模型限制**：tree 的 mode 文本原样透传（`100644`/`100755`/`40000` 等）；
    `.code` 自身对 executable bit 的支持有限（AGENTS §8），若树里没有 `120000` symlink 语义，
    导出到 git 后同样没有；`160000` 之外的异常 mode 由结构校验拒绝。
12. **无并发/git 锁**：不创建 `.git/index.lock`、不与运行中的 git 进程互斥；导出期间用户/其它工具
    若同时写目标 git 仓库，可能互相覆盖（需实测确认风险）。导出不是原子事务（§2.8）。
13. **失败原子性边界**：校验在写前完成；对象写中途失败会留下部分 loose 对象（内容寻址、无引用、
    可重跑补齐）；ref 写中途失败可能部分 ref 已写，重跑幂等收敛。不提供回滚。
14. **平台边界**：Windows 分支实测、Linux 分支只编译（沿用既有）；长路径未用 `\\?\`、非 ACP 字符、
    UNC 路径可能失败；`.git` 为符号链接/链接工作树时明确拒绝。
15. **错误文本不冻结**：`vcs_error: ...` 的新增文本（附录 B 列出类别）不属于 P106–P126 冻结行；
    判定以「`vcs_error:` 前缀 + exit 1 + 写前失败」为准。
16. **文档索引未同步**：`doc/code-database/README.md` 的「文档 01–N」由 Lead 收口时统一回填
    （本文写域外）；本文只保证自身相对链接有效（§4.1）。

---

## 6. P128 建议

1. **`.code/packed-refs` 写侧**：`vcs pack-refs [--all]` 或 `gc`/`repack` 末尾把 loose refs 排序合并
   进 `.code/packed-refs`（原子整份重写，保留 `^` peel 行），loose 删除；写事务与 `update_ref_atomic`
   的 lock/rename 语义对齐，保证崩溃后 loose/packed 至少一侧可读。
2. **git index 生成**：按导出的 HEAD tree 写 `<git-dir>/index`（二进制 DIRC v2，复用 P112 读侧的
   字段模型与 P113 冲突 index 的写侧经验），可选 `--worktree` 同时 materialize 工作树，使导入/导出后
   `git status` 直接干净。
3. **sha1 仓库全链路**：让 vcs 引擎以 **git 原生 SHA-1 对象格式**直接读写一个 `.git` 仓库
   （而不是翻译层）——对象格式开关（`object-format=sha1`）、SHA-1 索引/refs/pack 读写、
   与现有 `.code` SHA-256 仓储的双向桥；这是「iwant 与 git 真正互通」的终局形态。
4. **submodule**：导出/导入 `160000` gitlink、`.gitmodules`、嵌套仓库的 commit 映射；`--ref` 的
   recursive 语义；submodule 目录的工作树 materialize。
5. **delta / pack 写出**：实现 git pack v2 写侧（含 OFS/REF delta、idx v2、CRC32、pack/index 双
   SHA-1 校验和）或至少 `git gc` 等价的紧凑输出；`--pack` 选项与解包后 `git fsck` 对拍。
6. **增量/选择性导出**：持久化导出映射（sha256→sha1，复用 `import.map` 扩展），已导出对象跳过；
   `--ref` 通配、`--since`、`--max-count`、浅导出；大仓库的流式写（当前 1 GiB 缓存上限）。
7. **覆盖策略与元数据**：`--force`（带旧值校验的原子 ref 更新）、导出后写 `.git/logs/` reflog、
   HEAD 切换、`--branch` 指定导出默认分支；并发 git 进程检测。
8. **测试固化**：把「tree/commit/tag 反向翻译、SHA-1 与 git 对拍、packed-refs 优先级、目标冲突」写成
   `CODE_VCS_GITPACK_TEST` guarded main 或 `ai/code-package/validation/` 脚本；`vcs_oracle.ps1` 增加
   「`.code` → export-git → `git fsck` → 往返」段（无 git 时 skipped）。

---

## 7. 版本

| 项 | 值 |
| --- | --- |
| 轮次 | **P127**（git 反向导出：`.code` SHA-256 → git SHA-1 loose 对象 + loose refs/HEAD/config；`.code/packed-refs` 只读侧 + loose 优先；无 delta/pack/index 写出、无 packed-refs 写、无 SHA-1 碰撞防护） |
| 新增（实现，写域外） | [code_vcs_gitpack.h](../../src/code/code_vcs_gitpack.h)/[.cpp](../../src/code/code_vcs_gitpack.cpp) 的 `cmd_export_git` + 反向翻译/git 写出；[code_vcs_refs.h](../../src/code/code_vcs_refs.h)/[.cpp](../../src/code/code_vcs_refs.cpp) 的 `.code/packed-refs` 读侧；[code_vcs_pack.h](../../src/code/code_vcs_pack.h)/[.cpp](../../src/code/code_vcs_pack.cpp) 公开 `deflate_zlib`；[code_vcs.h](../../src/code/code_vcs.h)/[.cpp](../../src/code/code_vcs.cpp) 分派/help/委托（均不新增源文件，build 39 源不变）`<!-- LEAD: 各文件行数落盘回填 -->` |
| 修改（本文写域） | [capability.json](../../ai/code-package/validation/capability.json)：`vcs-object-store` note 追加 `; P127 export-git/packed-refs`（条目 **35 不变**） |
| 新增（文档，写域） | `doc/code-database/124-p127-export-git.md`（本文） |
| capability_check | `capability=ok total=35 supported=35 partial=0 planned=0`（本文档轮实测，2026-12-01；Lead 集成后复查） |
| doc_links_check | `doc_links=ok files=129 links=2090`（本文档轮写出后实测，2026-12-01） |
| build（官方） | `<!-- LEAD: build/build_gen 0 error 0 warning，39 源 -->` |
| smoke | `<!-- LEAD: pass=590（587+3）fail=0 -->` |
| help | `<!-- LEAD: vcs help 68 行（67+1） -->` |
| action_diff | `<!-- LEAD: 动作表/枚举不变（vcs=BIT20，CODE_ACTION_COUNT=21） -->` |
| git fsck / 往返对拍 | `<!-- LEAD: git fsck --full exit 0；rev-list 对象集合相等；逐对象 cat-file 逐字节相等 -->` |
| 规模基线（P126，文档轮实测） | vcs **26 文件 / 17,685 行**；`gitpack.cpp` 2,504 / `pack.cpp` 2,972 / `code_vcs.cpp` 1,352；help printf 67；smoke 587 条；build 39 源 |
| 规模（P127 落盘后） | `<!-- LEAD: vcs 26 文件 / 行数；gitpack/refs/pack/code_vcs 增量 -->` |
| 文档轮端到端实测 | 本文只读 P126 源码快照并实测 capability/doc_links；P127 导出端到端由 Lead 回填（§4.3） |
| 实测时间/环境 | 2026-12-01（Asia/Shanghai）；Windows；git 2.45.2.windows.1（对拍由 Lead 回填）；Zig clang（build 工具链） |
| commit | `<!-- LEAD: 一行英文 ≤72 字符 -->` |
| tag | `code-package-p127`（Lead 决定是否推送） |

---

## 附录 A：git loose 对象 / SHA-1 / 反向翻译字节布局速查

```text
git 对象（SHA-1 世界）
  信封   "<type> <decimal payload size>\0<payload>"
  对象名 SHA-1(信封)                         40 位小写 hex
  loose  文件 <git-dir>/objects/<sha1[0:2]>/<sha1[2:]>，内容 = zlib(RFC1950, 信封)
          （git 可读 78 01 stored / 78 9C fixed Huffman；真实 git 常写 dynamic Huffman）
  tree 条目  "<mode> <name>\0<20B raw SHA-1>"（mode 原样文本：100644/100755/40000/160000）
  commit "tree <40 hex>\n" + "parent <40 hex>\n"... + "author ...\ncommitter ...\n\n<message>"
  tag     "object <40 hex>\n" + "type <type>\n" + "tag <name>\n" + "tagger ...\n\n<message>"

.code 对象（SHA-256 世界，P106 起）
  信封/对象名同构，oid = SHA-256(信封)，64 位小写 hex
  loose  文件 <repo>/.code/objects/<sha256[0:2]>/<sha256[2:]>（raw 信封，不压缩）
  tree 条目  "<mode> <name>\0<32B raw SHA-256>"（P126 导入后）
  commit tree/parent 行 64 hex；tag object 行 64 hex
  pack   .code/objects.pack + objects.pack.idx（VSPK v3，自研容器，非 git pack）

P127 反向翻译（逐对象、自底向上）
  blob   payload 不变                    -> SHA-1("blob <n>\0"+payload)
  tree   mode/name 原样，32B oid -> 20B   -> SHA-1 重算（每条 -12B）
  commit tree/parent 64hex -> 40hex      -> SHA-1 重算（每引用 -24B）
  tag    object 64hex -> 40hex           -> SHA-1 重算（-24B）
  其余字节（author/committer/gpgsig/message/tagger/签名/mode/name）逐字节原样

P127 写出的目标 git 目录
  <git-dir>/objects/<2>/<38>              zlib(信封)（fan 目录按对象创建）
  <git-dir>/refs/heads/**  refs/tags/**   loose ref："<40 hex>\n"
  <git-dir>/HEAD                          "ref: refs/heads/<b>\n" | "<40 hex>\n"
  <git-dir>/config                        [core] repositoryformatversion/filemode/bare/logallrefupdates
  不写：index、objects/pack/*、packed-refs、logs/**、工作树

.code/packed-refs（P127 只读；P128 写侧）
  # pack-refs with: peeled fully-peeled sorted
  <64 hex sha256> refs/heads/master         # 64 hex（SHA-256），不是 git 的 40 hex
  ^<64 hex sha256>                          # annotated tag 的 peel 行：读入后跳过
  解析顺序：loose ref 文件优先；loose 缺失才回退 packed（与 git / P126 读 .git 的语义一致）
```

## 附录 B：P127 错误文本速查（设计口径，细节不逐字冻结）

```text
usage/环境（前缀 vcs_error:）
  usage: export-git [--ref <ref>] [--dry-run] <git-dir>
  unknown option: <opt>
  not a repository (no .code directory from <cwd>)
  unknown ref: <ref>
  nothing to export: <repo>
  linked git work tree metadata is not supported: <path>
  existing git ref differs: <ref>
  can not create git directory: <path>
  can not write git HEAD/config: <path>

源对象/翻译
  corrupt object: <oid>                                   （信封/结构/长度错）
  object not found: <oid>                                 （依赖缺失；含 submodule gitlink）
  object dependency cycle at <oid>
  object too large: <oid>
  export too large: <detail>                              （总字节/对象数超上限）
  export translation mismatch at <sha256>: <detail>       （SHA-1 与 import.map 反向表不符）
  import map is not one-to-one: <sha256>
  invalid import map line in: <path>

packed-refs（.code 侧）
  invalid packed refs line: <path>
  invalid packed refs object name: <path>
  can not read packed refs: <path>
  packed refs too large: <path>

ref/写出
  can not write git object: <path>
  can not write git ref: <ref>
  can not write git HEAD: <path>
  can not write git config: <path>
  can not rename git object/ref into place: <path>

warn（不失败）
  existing git HEAD kept: <path>                          （既有 HEAD 不覆盖）
  loose ref overrides packed ref: <ref>                   （loose 优先，P127 可静默）
```

> 判定以「`vcs_error:` 前缀 + exit 1 + 写前失败」为准；warn 行不改变退出码。

## 附录 C：`git fsck` / 往返对拍脚本骨架

```python
# -*- coding: utf-8 -*-
# 用法：python p127_cross_check.py <git> <imported-code-repo> <exported-git-repo>
# 前置：p127-b 已 gc + pack-refs --all；已执行 vcs import-git . 与 vcs export-git <exported-git-repo>
import subprocess, sys

GIT, CODE_REPO, OUT_REPO = sys.argv[1], sys.argv[2], sys.argv[3]

def run(args, cwd=None, binary=False):
    return subprocess.run(args, cwd=cwd, capture_output=True, text=not binary, encoding=None if binary else "utf-8")

def git(repo, *args):
    return run(["git", "-C", repo, *args])

# 1) 目标 git 仓库自校验：fsck 必须 exit 0 且无 error/missing
r = git(OUT_REPO, "fsck", "--full")
assert r.returncode == 0, r.stderr.decode("utf-8", "replace")
assert b"error:" not in r.stderr and b"missing" not in r.stderr, r.stderr

# 2) 往返对象名逐字一致（P126 导入 + import.map 反向对照）
def objects(repo):
    out = git(repo, "rev-list", "--objects", "--all").stdout.decode("utf-8", "replace")
    return sorted(line.split()[0] for line in out.splitlines() if line.strip())

orig, exported = objects(CODE_REPO), objects(OUT_REPO)
assert orig == exported, (len(orig), len(exported))

# 3) 逐对象 payload 逐字节一致
for sha1 in orig:
    typ = git(CODE_REPO, "cat-file", "-t", sha1).stdout.decode().strip()
    a = git(CODE_REPO, "cat-file", "-p", sha1)
    b = git(OUT_REPO, "cat-file", "-p", sha1)
    assert a.stdout == b.stdout, (sha1, typ)
    assert a.returncode == 0 and b.returncode == 0, sha1

print("p127_cross_check=ok objects=%d fsck=ok" % len(orig))
```

> 说明：ref 名不要求一致（P126 导入后的 refs 在 `.code` 里是 `refs/imported/*` / 兼容
> `refs/heads/imported/*`，P127 逐字镜像，见 §5 #7）；对拍以「对象集合 + 逐对象字节 + fsck」为准。
> native `.code`（无 import.map）的往返验证见 §4.3 A 组：export → `git fsck` → `git gc` →
> `vcs import-git` → 新 map 的 sha256 列等于原 `.code` 对象集合。


## 附录 D：P127 交付口径校正（Lead 集成实测）

实现与本文 §2 描述存在以下差异，以本节为准：

- 已实现：`vcs export-git <dir> [--ref <ref>]`（`--ref` 单值）、目标目录必须不存在或为空、输出 `vcs_export_git=ok objects=N refs=R head=<oid40>`、SHA-256→SHA-1 翻译（blob/tree/commit/tag）、标准 `.git` 骨架与 loose 对象写出、`import-git` 读取 `.git/packed-refs`（含 `^peeled`，loose 优先）。
- 未实现（本文 §2 相关段落属设计建议，非当前行为）：`.code/packed-refs` 读侧、`--dry-run`、可重复 `--ref` 子集导出、输出中的 trees/commits/tags 字段、既有 `.git` 合并/冲突预检。
- 修复记录：`ae534ffb` 首版存在 ref 名双重前缀 bug（`refs/heads/refs/heads/<b>` + HEAD 选错），已由后续提交修复（`code_vcs_gitpack_export_shorten_refs()`）；实测 `git fsck --strict` 0 错误、`git branch -a` 正确列出 `master/feature`、HEAD 指向 `refs/heads/master`。
- 验证：build 0 error/0 warning；smoke 590/590；E2E export→`git fsck --strict` exit 0、`git log`/`git grep` 内容一致。
