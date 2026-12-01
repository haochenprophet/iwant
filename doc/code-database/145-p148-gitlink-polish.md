# 145 — P148：gitlink 收口（add 跳过子模块 + ls-files 模式合成）与注释/门禁基线同步

> **轮次**：P148（goal 第 43 轮）｜**写域**：本文、capability note、README 索引｜**状态**：收口轮（补 P147 遗留）。
> P147 已让 gitlink 在 `import-git`/`export-git --worktree` 保留、`status` 显示 `_M`、`checkout` 跳过，
> 但三处遗留仍在：`add` 会递归暂存子模块目录内部文件；原生文本 L1 index 没有 mode 字，`ls-files` 把 gitlink 占位
> oid 显示成 `100644`；P147 新增第 47 个源后构建/契约注释没有同步。P148 只做收口：**add 按 index 登记静默剪枝**、
> **文本 index 解析层把占位 oid 合成 `0160000`**、**注释同步**、**smoke +2 → 627**。
> **依据**：P147 限制 #4/#7 与建议 #4（[144 §5 #4、§5 #7、§6 #4](144-p147-submodule-gitlink.md)）。
> **口径**：§1 为 P147 基线只读实测（共享 `code_cli.exe`，2026-12-01）；§2 以 P148 落盘代码为准（隔离
> `code_cli_p148.exe` 只读实测）。**输出契约**：P0–P147 冻结的 stdout/stderr、退出码、oid、容器字节不变；
> `vcs help` **83 行/35 命令不变**；build 源 **47 不变**；smoke **625→627**；capability **35 条不变**（只追加 note）；
> 文档计数 `01`–`145`。

## 0. 结论摘要

1. **add 的遍历规则（落盘实现）**：`add` 的目录遍历读取 `<repo>/.code/index` 的 stage 0 条目，把 **gitlink 目录路径**
   （DIRC `0160000` 或 P146 占位 oid，复用 `code_vcs_is_gitlink_oid`）收成集合，然后两处静默跳过（no-op，不报错、
   不递归、不读文件、不写 `changes`/index）：① 显式目标恰好是该 gitlink 目录（`add sub` → `added=0`、exit 0）；
   ② `walk_add`/`add .` 遍历到该目录时整棵剪枝。普通文件、符号链接、越界、`.code` 内部、缺失路径处理与 P147 一致。
   **未剪枝**：未登记为 gitlink 的嵌套仓库目录（如 `sub/.git` 仍在 index 外）仍被递归；`add sub/inner.txt` 这种
   gitlink 之下的**显式文件**目标仍会被暂存（§5 #3，如实记录，本轮不补）。
2. **ls-files 的模式合成（落盘实现）**：判定放在**文本 index 解析层**
   （`Ccode_vcs_index::read_text_index`，[code_vcs_index.cpp:860-914](../../src/code/code_vcs_index.cpp)）：
   64 hex 且末 24 位全 `0` 的占位 oid 直接置 `mode=0160000`（[:906-908](../../src/code/code_vcs_index.cpp)），
   于是 `ls-files`/`ls-files --stage` 的占位行从 `100644` 显示为 `160000`。**所有 text index 读者看到一致 mode**，
   但可见输出只有 `ls-files` 变：`read-tree` 只打印条目数、`status` 的 P147 gitlink 规则不变、`write-tree` 仍硬编码
   `100644`（[code_vcs_tree.cpp:403](../../src/code/code_vcs_tree.cpp)）。DIRC index 原本就是 `0160000`。
3. **注释/基线同步**：`build.ps1:3`/`build_gen.ps1:2` 的 “the 46 sources” 改为 **47**；`code_vcs_status.h` 的
   “no submodule status” 改述为「porcelain 报 `0160000` gitlink；递归子模块状态/legacy `--short` 的 gitlink 处理仍
   未实现」；`code_vcs.h:374-379` 与 `code_vcs_index.h:66-69` 由 polish-worker 补「ls-files 合成 160000、write-tree
   仍 100644」的新结论（已同步落盘）。
4. **门禁**：smoke **625→627**（`vcs add skips gitlink`、`vcs ls-files placeholder stage` 两条 Check，均不依赖 git）；
   build/build_gen 仍 **47 源 0/0**；`vcs help` **83 行/35 命令**不变；capability **35/35/0/0**（只追加 note）；
   README 文档计数 `01`–`145`。
5. **限制先写**：不放宽 `checkout`/`status` 的 P147 语义；不解引用子模块；`add` 只跳过、不登记 gitlink（仍无
   `update-index --cacheinfo` 等价入口），且只对 index 已登记的目录生效；`ls-files` 的 `160000` 来自解析层合成，
   文本 index 字节与 `write-tree` 仍是 `100644`；占位 oid 非内容地址、SHA-1 全链路仍缺（§5）。
6. **文档落点**：新增本文；[capability.json](../../ai/code-package/validation/capability.json) 的 `vcs-object-store`
   note 追加 `; P148 gitlink polish`（条目数 **35 不变**）；[README.md](README.md) 索引加本文、文档计数改 `01`–`145`。

## 1. 背景

### 1.1 P147 已收口什么、还欠什么

P147 把 gitlink（git tree/index 模式 `160000`）从「哑元数据」推进到「可展示、可跳过」：`import-git` 保留占位、
`export-git`/`--worktree` 原样保留并跳过物化、`vcs submodule` 只读列出 `.gitmodules`、`status --porcelain` 显示
`_M <path>`、`checkout`/`reset --hard`/`clone` 不物化 gitlink（[144 §0](144-p147-submodule-gitlink.md)）。
但 P147 的限制留下三处收口工作：**`add` 对子模块目录仍按普通目录递归**（144 §5 #7）、**文本 L1 index 无 mode 字
导致 `ls-files` 把占位行当 `100644`**（144 §5 #4）、**P147 新增源后构建/契约注释没有同步**（§1.2 #3）。
P148 正是这三件小事，只改遍历/解析/注释，不动任何 gitlink 存储或语义模型。

### 1.2 三处遗留（P147 基线只读实测）

夹具（共享 `code_cli.exe`，2026-12-01，E: 临时目录）：`vcs init .` 后分别构造「`sub/` 内有 `.git/config`」与
「`.code/index` 已有一行占位 gitlink `<40 hex> + 24 个 0> sub`」两种仓库；文本 index 用 `<64 hex 占位> sub` 直接写出。

| # | 遗留 | 实测（P147 基线） | 影响 |
| --- | --- | --- | --- |
| 1 | `add` 递归子模块目录 | `vcs add sub`（`sub/.git/config` + `sub/a.txt`）→ 两条 `vcs_add_line sub/.git/config`、`sub/a.txt`，`added=2`；index 已有占位 `sub` 时 `vcs add sub` → 追加 `vcs_add_line ... sub/inner.txt`（`added=1`） | 子模块内部文件进入父仓库 index，与「gitlink 是一个条目」冲突 |
| 2 | 文本 index 显示 `100644` | `vcs ls-files --stage` → `vcs_ls_files_line 100644 1111…0{24} 0 sub`；普通 `ls-files` 同；`read-tree` 仍 `entries=1 source=text` | 无法从 `ls-files` 区分 gitlink；与 DIRC 的 `160000` 不一致 |
| 3 | 源数/契约注释过时 | 当时 [build.ps1:3-4](../../ai/code-package/validation/build.ps1)、[build_gen.ps1:2-3](../../ai/code-package/validation/build_gen.ps1) 仍写 “the 46 sources”，而 [sources.ps1:68-69](../../ai/code-package/validation/sources.ps1) 是 **47**；[code_vcs.h](../../src/code/code_vcs.h) 的 P147 契约段写 “ls-files … shows 100644 too”；[code_vcs_status.h](../../src/code/code_vcs_status.h) 的 P147 注释写 “no submodule status”（P147 已有 `_M` 规则） | 注释与源码契约误导后续轮；源数注释漏改不是编译错误，而是人读到的错误事实 |

### 1.3 本轮范围与非目标

| 做（P148 收口域） | 不做（P149+） |
| --- | --- |
| `add` 按 index 登记 gitlink 目录静默剪枝，`added` 不计、不报错 | 未登记嵌套仓库的 `.git`/`.code` 标记检测；gitlink 之下显式文件目标 |
| `read_text_index` 把占位 oid 的 mode 置 `0160000`（`ls-files` 显示 `160000`） | `read-tree`/`status`/`write-tree` 的 gitlink 语义变化；文本 index 写 mode 字 |
| 构建注释 46→47；status/index/`code_vcs.h` 契约注释同步 | `add` 登记/写 160000 条目（`update-index --cacheinfo` 等价入口） |
| smoke +2（625→627）、capability note、README 计数 | 完整 `git submodule status`、checkout 语义放宽、递归 submodule |
| 纯遍历/解析/注释层收口，不新增源、不改 help | 原生 SHA-1 `.code` 仓储/双哈希索引 |

## 2. 设计

契约以 P148 落盘代码为准：add 剪枝 §2.1，ls-files 合成 §2.2，注释同步 §2.3，计数基线 §2.4，
落点 §2.5，输出/错误面 §2.6。

### 2.1 `add`：按 index 登记的 gitlink 目录静默跳过

入口链路不变：`Ccode_vcs_work::cmd_add`（[code_vcs_work.cpp:43-94](../../src/code/code_vcs_work.cpp)）先
`load_index`（[:79](../../src/code/code_vcs_work.cpp)）再逐个调用 `add_path`（[:82](../../src/code/code_vcs_work.cpp)）；
目录进 `Ccode_vcs_tree::walk_add`，文件进 `add_file`。P148 在 `walk_add` 一侧**自己**读取 gitlink 集合，不扩展
`cmd_add`/`add_path` 的签名：

- **集合来源**：新增 static helper `code_vcs_tree_load_add_gitlinks`
  （[code_vcs_tree.cpp:40-64](../../src/code/code_vcs_tree.cpp)），读 `<repo>/.code/index` 的 stage 0 条目，条件是
  `mode == 0160000` **或** `code_vcs_is_gitlink_oid(oid)`（P146 占位），path→oid 收进 map；缺 index 为空集，读坏
  → 既有 `invalid index` 错误、exit 1。每次 `walk_add` 读一次，递归中不再读。
- **两处判定**：`walk_add` 入口若 `rel` 非空且命中集合 → `return 0`（[tree.cpp:543-557](../../src/code/code_vcs_tree.cpp)）；
  递归 helper `code_vcs_tree_walk_add` 遍历到集合中的子目录时 `continue`，整棵子树不 list/不哈希
  （[:501-541](../../src/code/code_vcs_tree.cpp)）。
- **行为**：`vcs add sub` → `vcs_add=ok added=0`、无 `vcs_add_line`、exit 0；`vcs add .` 只暂存普通文件，
  已登记 gitlink 目录里的内容不进 index。跳过路径不进入 `changes`，因此 `save_add_index` 不改写 index；index
  原本没有该 gitlink 条目时 P148 **也不会创建** 160000 条目。
- **错误面**：无新增错误文本/退出码。根 `.code` 跳过（[tree.cpp:527](../../src/code/code_vcs_tree.cpp)）、符号链接、
  越界、`.code` 内部、缺失路径（`cmd_add` 预检，[work.cpp:72-76](../../src/code/code_vcs_work.cpp)）全部按 P147 不变。
- **未覆盖（§5 #3）**：未登记为 gitlink 的 `sub/.git` 目录仍被递归暂存；`add sub/inner.txt`（显式文件目标）不经
  `walk_add`，仍由 `add_file` 暂存——本轮如实保留 P147 行为，不新增 `.git` 标记扫描/前缀拦截。

### 2.2 `ls-files`：文本 index 解析层合成 `160000`

P148 改的是**解析器**而不是打印循环：`Ccode_vcs_index::read_text_index`
（[code_vcs_index.cpp:860-914](../../src/code/code_vcs_index.cpp)）在构造每个文本条目时：

```text
entry.oid = <64 hex>;                                  // 文本 L1 一行 "<oid> <path>"
entry.mode = code_vcs_is_gitlink_oid(entry.oid) ? 0160000u : 0100644u;   // P148 display mode
entry.stage = 0;
```

- **判据复用**：占位判定即 P146/P147 的 `code_vcs_is_gitlink_oid`（64 hex 且末 24 位全 `0`，
  [code_vcs_submodule.cpp:318-328](../../src/code/code_vcs_submodule.cpp)；声明
  [code_vcs_submodule.h:22](../../src/code/code_vcs_submodule.h)），`code_vcs_index.cpp:2` 包含该头文件。
- **所有 text index 读者一致**：`read_index` 之后 `ls-files`/`ls-files --stage` 用 `entries[k].mode` 打印，
  占位行显示 `160000`（`%o` 输出不带前导 0）；`read-tree` 只打印条目数（[code_vcs_repo.cpp:237](../../src/code/code_vcs_repo.cpp)）；
  `status --porcelain` 的 P147 规则同时接受 DIRC mode/占位 oid，输出不变（[code_vcs_status.cpp:186-292](../../src/code/code_vcs_status.cpp)）；
  `write-tree` 对 index 条目硬编码 `100644`（[code_vcs_tree.cpp:403](../../src/code/code_vcs_tree.cpp)），仍不写 160000。
- **DIRC 不变**：二进制 index 的 mode 来自 mode 字（[code_vcs_index.cpp:540](../../src/code/code_vcs_index.cpp)），
  本来就有 `0160000`；普通文本 oid 不是占位形状，仍 `100644`——既有 smoke 断言零回归。
- **性质**：`.code/index` 字节不写、不变；只是解析结果多了一个 display mode。理论误判仅当真实 SHA-256 内容 oid 恰好
  末 96 位为 `0`（2^-96），且只影响 `ls-files` 一行 mode（§5 #5）。

### 2.3 注释与门禁基线同步

| 文件:行 | P147 基线 | P148 同步（落盘实现） |
| --- | --- | --- |
| [build.ps1:3](../../ai/code-package/validation/build.ps1) / [build_gen.ps1:2](../../ai/code-package/validation/build_gen.ps1) | “P146: the 46 sources …” | “P147: the **47 sources** …”（源数归 P147；`sources.ps1:68` 守卫 47） |
| [code_vcs_status.h:40-49](../../src/code/code_vcs_status.h) | “no … submodule status” | 明确 porcelain 对 `0160000` gitlink 报 `_M`（P147）；递归子模块状态与 legacy `--short` 的 gitlink 处理仍未实现 |
| [code_vcs.h:374-379](../../src/code/code_vcs.h) | “write-tree as a 100644 …（ls-files … shows 100644 too）; only a DIRC index keeps the real 0160000 mode word” | polish-worker 已补：文本 index 无 mode 字、`write-tree` 仍 `100644`、**`ls-files` 解析层合成 `160000`**（已同步落盘） |
| [code_vcs_index.h:66-69](../../src/code/code_vcs_index.h) | “text entries … mode=0100644 and stage=0” | polish-worker 已补：text 条目 `stage=0`，reader 合成 mode——占位 oid 为 `0160000`，其余 `0100644`（已同步落盘） |

不需要改：`sources.ps1` 的 47 条清单/`38` 个 code 源/`47` TU 注释已准确（[:3](../../ai/code-package/validation/sources.ps1)、
[:14-15](../../ai/code-package/validation/sources.ps1)、[:68-69](../../ai/code-package/validation/sources.ps1)）。

### 2.4 smoke +2 与计数基线（625→627）

P148 段位于 P147 两条 Check 之后（[smoke.ps1:2146-2205](../../ai/code-package/validation/smoke.ps1)），两条 Check 在
[:2204-2205](../../ai/code-package/validation/smoke.ps1)，**均不需要 git**：

1. `vcs add skips gitlink`（夹具 A：手工 DIRC v2 `.code/index`，mode `0160000` + 32 字节占位 oid + SHA-256 trailer；
   工作区 `sub/inner.txt` 与 `keep.txt`）：`vcs add .` → exit 0、`added=1`、只有 `keep.txt` 行、不含 `sub/inner`；
   `vcs add sub` → exit 0、`added=0`、无 `vcs_add_line`；`ls-files --stage` 仍只有 `160000 … 0 sub`。
2. `vcs ls-files placeholder stage`（夹具 B：文本 L1 index 占位行）：`ls-files --stage` →
   `vcs_ls_files_line 160000 <64 hex 占位> 0 sub`；普通 `ls-files` 同 mode；`files=1`。

计数基线：`vcs help` **83 行**（help 数据表不变）/命令 **35**；build 源 **47**（`sources.ps1:68` 守卫）；
smoke `Check '` 全文 **625→627**；capability **35 条不变**（只追加 note）；README 文档计数 `01`–`145`。

### 2.5 实现落点（P148 落盘代码）

| 文件 | 改动 | 职责 |
| --- | --- | --- |
| [code_vcs_tree.cpp](../../src/code/code_vcs_tree.cpp) | gitlink 集合 helper [:40-64](../../src/code/code_vcs_tree.cpp)、递归剪枝 [:501-541](../../src/code/code_vcs_tree.cpp)、`walk_add` 入口 [:543-557](../../src/code/code_vcs_tree.cpp) | add 遍历 |
| [code_vcs_index.cpp](../../src/code/code_vcs_index.cpp) | 头文件 include [:2](../../src/code/code_vcs_index.cpp)、`read_text_index` 的 mode 合成 [:860-914](../../src/code/code_vcs_index.cpp)（关键行 [:906-908](../../src/code/code_vcs_index.cpp)） | 文本 index 解析 |
| [code_vcs_status.h](../../src/code/code_vcs_status.h) | missing behavior 注释更新 [:40-49](../../src/code/code_vcs_status.h) | 契约注释 |
| [build.ps1](../../ai/code-package/validation/build.ps1) / [build_gen.ps1](../../ai/code-package/validation/build_gen.ps1) | 注释 46→47（[:3](../../ai/code-package/validation/build.ps1) / [:2](../../ai/code-package/validation/build_gen.ps1)） | 构建注释 |
| [code_vcs.h](../../src/code/code_vcs.h) / [code_vcs_index.h](../../src/code/code_vcs_index.h) | P147 结论/文本 layout 注释同步（§2.3，polish-worker） | 契约注释 |
| [smoke.ps1](../../ai/code-package/validation/smoke.ps1) | P148 段 [:2146-2205](../../ai/code-package/validation/smoke.ps1)，两条 Check [:2204-2205](../../ai/code-package/validation/smoke.ps1) | 回归门禁 |

`code_vcs_work.cpp`/`code_vcs_repo.cpp`/`code_vcs_tree.h` **签名不变**（无新增参数）；不新增 `.cpp`/`.h`，build 源
**47 不变**；help 数据表、动作表、`.code` 容器格式、P146/P147 的 import/export/status/checkout 契约均不变。

### 2.6 输出契约与错误面

| 场景 | 输出 | 退出码 |
| --- | --- | --- |
| `add <index 登记的 gitlink 目录>` | 无 `vcs_add_line`；`vcs_add=ok added=N`（N 不含跳过项，可为 `0`） | 0 |
| `add .` 遍历遇 index gitlink 目录 | 该子树静默剪枝；其余文件按 P147 输出 | 0 |
| `add <普通文件/目录>` / 既有 gitlink 之外 | P147 输出逐字节不变 | 0 |
| `add` 缺失路径/符号链接/越界/`.code` 内部 | 既有 `vcs_error: …` 文本与 exit 1 不变 | 1 |
| `ls-files` / `ls-files --stage`（文本 index 占位 oid） | mode 列 `160000`（`--stage` 含 stage `0`；普通形态同 mode 列） | 0 |
| `ls-files`（DIRC `0160000`） | 原样 `160000`，字节不变 | 0 |
| `read-tree` / `status --porcelain` / `write-tree` | 各自 P147 输出不变（`read-tree` 仍 `entries=N source=…`；status 仍 `_M` 规则；write-tree 仍 `100644`） | 0 / 不变 |

gitlink 剪枝是**静默成功路径**，不引入 `vcs_error`；`ls-files` 只改 mode 列，行数/oid/path/stage 顺序不变；
既有错误文本与退出码全部冻结。

## 3. 使用示例

### 3.0 夹具：`.code` 仓库 + 文本 index 占位行 + 子模块目录

```powershell
$CLI = 'E:\github\iwant\ai\code-package\validation\code_cli_p148.exe'
$repo = 'E:\p148scratch\doc72\idxfix'
New-Item -ItemType Directory -Force $repo | Out-Null; Set-Location $repo
& $CLI vcs init .
$oid = ('1' * 40) + ('0' * 24)                 # P146 占位：40 hex SHA-1 + 24 个 0
[IO.File]::WriteAllText("$pwd\.code\index", "$oid sub`n")
New-Item -ItemType Directory -Force sub | Out-Null
'inner' > sub\inner.txt
& $CLI vcs ls-files --stage                     # P148 后：mode 160000
```

### 3.1 `add` 跳过 index 登记的 gitlink 目录

```powershell
& $CLI vcs add sub
# P148 后：vcs_add=ok added=0（无 vcs_add_line；P147 基线为 added=1 + sub/inner.txt）
& $CLI vcs add .
# P148 后：只有普通文件产生 vcs_add_line；sub 子树跳过；vcs_add=ok added=N
& $CLI vcs add sub\inner.txt
# 限制（§5 #3）：显式文件目标不经遍历剪枝，仍 vcs_add_line <oid> sub/inner.txt、added=1
```

### 3.2 `ls-files`：文本 index 的 `160000` 显示

```powershell
& $CLI vcs ls-files --stage
# P148 后：vcs_ls_files_line 160000 1111…1111000000000000000000000000 0 sub
#          vcs_ls_files=ok files=1
& $CLI vcs ls-files
# P148 后：vcs_ls_files_line 160000 1111…1111000000000000000000000000 sub
& $CLI vcs read-tree
# 不变：vcs_read_tree=ok entries=1 source=text（read-tree 不暴露 mode）
```

DIRC 对照（P147 已有夹具）：真实 git 仓库 + `cacheinfo 160000` → `vcs import-git .` → `reset --mixed HEAD` 后
`ls-files --stage` 本来就是 `vcs_ls_files_line 160000 <40 hex> 0 sub`，P148 不改这条路径。

### 3.3 git 对拍

```powershell
git -C out.git ls-files -s        # 160000 <40 hex> 0\tsub；与 vcs 的 DIRC 显示一致
git -C out.git fsck --strict      # exit 0：git 接受该 gitlink
git -C out.git cat-file -p HEAD^{tree}   # tree payload 的 160000 + 20B SHA-1 与 vcs 导出逐字节一致
```

对拍口径与 P146/P147 相同：**DIRC/文本 index 的 mode+oid+path、`git ls-files -s`、`git fsck --strict` 是硬判据**；
`vcs status` 与 `git status` 的逐字一致**不是** P148 验收项（§5 #1）。

### 3.4 回归用例清单（P148 验收口径）

| # | 场景 | P147 基线 | P148 期望 |
| --- | --- | --- | --- |
| 1 | `add sub`（index 占位 gitlink） | 追加 `sub/inner.txt`，`added=1` | `added=0`，无 `vcs_add_line sub/…` |
| 2 | `add .`（index gitlink + `sub/inner.txt` + `keep.txt`） | 递归暂存 `sub/inner.txt` | 只暂存 `keep.txt`，index 无 `inner` |
| 3 | `add sub/inner.txt`（显式文件） | `added=1` | **不变**（限制，§5 #3） |
| 4 | `add a.txt` / 普通目录 | P147 输出 | 不变（剪枝不误伤普通文件） |
| 5 | `ls-files --stage`（文本 index 占位行） | `100644 … 0 sub` | `160000 … 0 sub` |
| 6 | `ls-files --stage`（DIRC `0160000`） | `160000 <40 hex> 0 sub` | 不变 |
| 7 | `read-tree` / `status --porcelain` / `write-tree` | P147 输出 | 不变（write-tree 仍 `100644`） |

## 4. 验证

### 4.1 官方门禁（实现轮自测 + Lead 共享位置回填）

<!-- LEAD: P148 共享位置最终复跑（2026-12-01，Lead 回填）：
- build/build_gen：47 源 0/0；smoke：pass=627 fail=0；tools_check=ok checkers=17；help_consistency=ok commands=35；capability 35/35/0/0；gate=ok tests=627；diff.ps1 new-vs-new diff=ok steps=...；doc_links=ok；commit/tag 见 §7
-->

实现轮自测口径（隔离 exe，不覆盖共享 `code_cli.exe`）：`build.ps1 -Out code_cli_p148.exe`/`build_gen.ps1` 47 源
**0/0**；`smoke.ps1`（`$env:CODE_CLI_EXE=code_cli_p148.exe`）**pass=627 fail=0**；`vcs help` 83/35 不变；
git 对拍见 §4.3；官方共享位置复跑由 Lead 回填。

### 4.2 2 条新增 smoke 断言（625→627）

两条 Check 的夹具与断言见 §2.4：① `vcs add skips gitlink` 用 DIRC `0160000` 夹具，证明 `add .` 不递归、`add sub`
静默成功（`added=0`）且 index 无子模块文件；② `vcs ls-files placeholder stage` 用文本 L1 占位夹具，证明
`--stage` 与普通形态都显示 `160000`。两条均不依赖 git，全文 `Check '` 静态计数 = **627**（625+2），既有 625 条零回归；
本文档轮以隔离 exe 复跑确认 `pass=627 fail=0`。

### 4.3 git 对拍方法

```powershell
git -C out.git ls-files -s            # 含 160000 <sha1> 0\tsub
git -C out.git fsck --strict          # exit 0
git -C out.git cat-file -p HEAD^{tree}  # 160000 + name + 20B SHA-1
```

硬判据：**gitlink 的 mode/oid/path 与 git 输出一致 + `git fsck` 接受 + 既有 P147 输出零回归**；`git status` 的
` D sub` 呈现仍不作验收（§5 #1）。无 git CLI 时只跳过本节，§3/§4.2 的纯 `.code` 夹具照常执行。

### 4.4 文档轮只读实测（2026-12-01，本文写域内）

| 项 | 实测 | 来源 |
| --- | --- | --- |
| P148 隔离 exe 行为 | `add sub` → `added=0`；`add .` 只暂存普通文件；`add sub/inner.txt` → `added=1`（限制）；`ls-files --stage` → `160000 … 0 sub`；`write-tree` → `cat-file -p` 仍 `100644`；`add sub`（无 index gitlink 的 `sub/.git`）→ `added=2`（P147 行为） | `code_cli_p148.exe` 只读实测（E: 夹具） |
| 计数基线 | smoke **627** 条 `Check '`（P148 段 [:2146-2205](../../ai/code-package/validation/smoke.ps1)）；`vcs help` **83 行**/命令 **35**；sources **47**；build 注释已 47 | 全文/表计数 |
| capability/README（本文写域） | `json.load` 通过（items=35）；`capability=ok total=35 supported=35 partial=0 planned=0`；README 计数 `01`–`145`、索引含本文 | 本文档轮实测 |
| smoke 隔离复跑 | `CODE_CLI_EXE=code_cli_p148.exe`、`$env:TEMP` 指向 E: → `code-cli: pass=627 fail=0`（含 P148 两条 Check） | 本文档轮实测 |
| doc_links / tools_check | `doc_links=ok files=150 links=3857`；`tools_check=ok checkers=17 failed=0 skipped=0`；`help_consistency=ok commands=35` | 本文档轮实测 |

### 4.5 门禁命令序列（共享位置）

```powershell
powershell -File ai/code-package/validation/build.ps1; powershell -File ai/code-package/validation/build_gen.ps1  # 47 源 0/0
powershell -File ai/code-package/validation/smoke.ps1        # code-cli: pass=627 fail=0
powershell -File ai/code-package/validation/gate.ps1         # gate=ok tests=627
python ai/code-package/tools/capability_check.py             # 35/35/0/0
python ai/code-package/tools/help_consistency_check.py       # commands=35
python ai/code-package/tools/tools_check.py                  # checkers=17
powershell -File ai/code-package/validation/diff.ps1 -Old <P147 exe>   # diff=ok
```

`gate.ps1` 默认不跑 diff（需显式 `-Old`）；P148 未新增源/命令，`help_consistency`（35）与 tools 数量（17）不变，
`diff.ps1` 只用于证明既有 P0–P147 行为零漂移。

## 5. 限制（如实）

1. **不放宽 checkout/status 语义**：P147 规则原样保留——未物化 gitlink 仍 `_M`（git 是 ` D`），目录存在即视为干净、
   不比较子模块 HEAD/dirty；`checkout`/`reset --hard`/`clone` 仍跳过 gitlink（[144 §5 #3/#4](144-p147-submodule-gitlink.md)）。
2. **不解引用子模块**：gitlink 指向的 commit/文件内容仍不可得（父仓库对象库没有它）；不递归 import/export、
   不写 `.gitmodules`、不实现 `git submodule init/update/sync/add/absorb`，不联网、不建子模块工作区。
3. **`add` 的剪枝边界**：只认 `<repo>/.code/index` stage 0 登记的 gitlink **目录**。未登记为 gitlink 的 `sub/.git`
   目录仍按普通目录递归暂存（P147 行为）；`add sub/inner.txt` 这种显式文件目标不经 `walk_add`，仍会暂存并追加
   `vcs_add_line`；`add` 不会创建 160000 条目（无 `update-index --cacheinfo` 等价入口）。
4. **`ls-files` 的 `160000` 来自解析层**：文本 `.code/index` 字节不变（仍 `<64 hex> <path>`、无 mode 字）；
   只有 `read_text_index` 的解析结果变。`write-tree` 仍硬编码 `100644`，`read-tree` 只打计数，`status` 的
   gitlink 规则未改；DIRC index 的 `0160000` 仍由二进制 mode 字提供。
5. **占位 oid 仍非内容地址**：`vcs cat-file` 无对象可读、`vcs gc` 仍可能打印 `vcs_warn: missing object …`（exit 0、
   不丢数据）；显示启发式仅当 mode 原本 `0100644` 且末 96 位为 `0` 时命中，理论误判 2^-96（只影响一行显示）。
6. **嵌套发现没有扩展**：P148 不扫 `.git`/`.code` 标记、不递归发现嵌套仓库、不解析 junction/重解析点；符号链接仍按
   既有规则报错；不读 `.gitmodules` 做 name/path/oid 归属校验。
7. **SHA-1 全链路仍缺**：`.code` 原生 SHA-256，gitlink 往返仍靠 P146 占位翻译；工具链仍 Windows/PowerShell
   （47 源守卫），POSIX 分支只编译不运行。
8. **smoke 环境**：新增两条不依赖 git，任何环境稳定 **627**；`vcs help` 不新增行（仍 83 行），`add` 剪枝与
   `ls-files` 合成只写在本文与源码契约注释里。
9. **历史文档不回改**：P147 文档 §3.3 的 `vcs_ls_files_line 100644 … 0 sub` 是当时实测；P148 后同一命令输出
   `160000`，P147 文档作为历史记录保留，以本文与 P148 落盘代码为准。

## 6. P149 建议

1. **递归 submodule（连续性最高）**：在 P147 元数据 + P148 剪枝之上做「嵌套仓库发现 + 递归 import/export +
   `--recurse`」，明确深度上限、循环防护与失败原子性；这才是真正获得子模块文件内容的一步。
2. **`gate.ps1 -Old` 基线与跨版本差分**：把「上一轮 exe 归档 + 基线路径约定」固化进 gate/diff（例如默认取
   `code_cli_p<轮次>.exe`），否则每轮 diff 仍只能人工挑白名单（P147 建议 #2 延续）。
3. **SHA-1 全链路**：评估 `.code` 原生 SHA-1 loose/pack 读写或双哈希索引，让 gitlink 的 oid 原生存放、
   P146 占位编码退役（P147 建议 #3 延续）。
4. **submodule 完整语义**：`add` 的显式 gitlink 登记（`update-index --cacheinfo` 等价）、未登记嵌套仓库的 `.git`
   标记检测、gitlink 之下显式文件目标的拦截、status 的 dirty/oid 列、checkout 空目录策略、merge/diff 三态。
5. **gc/checkout 占位收尾 + smoke oracle**：`gc` 树遍历跳过 160000 占位（消除 `missing object` 告警）；真实 git
   对拍放进 `vcs_oracle.ps1` 式独立 oracle，避免 smoke 过度依赖 git CLI。
6. **注释/计数生成化**：本轮暴露的「源数注释 46/47 不一致」可用检查器根治——从 `sources.ps1` 派生构建脚本注释，
   或在 `tools_check` 加一条「注释里的源数 = 清单长度」静态检查。

## 7. 版本

| 项 | 值 |
| --- | --- |
| 轮次 | **P148**（`add` 按 index 登记剪枝 gitlink + 文本 index 解析层合成 `160000` + build/契约注释同步；help 83 行/35 命令、sources 47 不变；smoke 625→627；capability 35 不变） |
| 实现提交 | `<!-- LEAD: 回填 commit（一行英文 ≤72 字符） -->` |
| tag | `<!-- LEAD: code-package-p148（是否推送由 Lead/用户决定） -->` |
| 实现（写域外） | [code_vcs_tree.cpp](../../src/code/code_vcs_tree.cpp)（gitlink 集合 + 递归剪枝）；[code_vcs_index.cpp](../../src/code/code_vcs_index.cpp)（`read_text_index` mode 合成）；[code_vcs_status.h](../../src/code/code_vcs_status.h)（注释）；[code_vcs.h](../../src/code/code_vcs.h)/[code_vcs_index.h](../../src/code/code_vcs_index.h)（polish-worker 注释）；[build.ps1](../../ai/code-package/validation/build.ps1)/[build_gen.ps1](../../ai/code-package/validation/build_gen.ps1)（46→47）；[smoke.ps1](../../ai/code-package/validation/smoke.ps1)（+2 → 627） |
| 修改（本文写域） | [capability.json](../../ai/code-package/validation/capability.json)：`vcs-object-store` note 追加 `; P148 gitlink polish`（条目 **35 不变**）；[README.md](README.md)：索引加本文、计数 `01`–`145`；新增本文 |
| 门禁（实现轮自测） | `<!-- LEAD: 回填 -->` build 47 源 0/0；smoke **627/627**；help 83/35；capability 35/35/0/0；git 对拍（§4.3）；`gate=ok tests=627` |
| 版本占位 | `<!-- LEAD: commit/tag（输出/错误文本已冻结：`add` 剪枝不产生 `vcs_add_line`、`vcs_add=ok added=N`；`ls-files` 文本 index 占位行 mode 显示 `160000`；无新增错误文本/退出码） -->` |
