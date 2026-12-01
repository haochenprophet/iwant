# 144 — P147：submodule 元数据（`.gitmodules` 只读解析）+ gitlink 语义

> **轮次**：P147（goal 第 42 轮）｜**写域**：本文、capability note、README 索引｜**状态**：能力增量轮。
> P146 让 gitlink（tree 模式 `160000`）在 `import-git`/`export-git --worktree` 里**只保留元数据、不物化**，
> 但指针仍是「哑」的：`.gitmodules` 只作为普通 blob 搬运、没有解析/展示；`vcs status --porcelain` 把
> 「工作区没有 gitlink 路径」当成**删除**（`_D sub`）；`vcs checkout` 碰到含 gitlink 的树在 **dirty 守卫**
> 或**占位 blob 读取**处失败。P147 补三件事：**`.gitmodules` 只读解析命令**、**gitlink 的 status 显示**、
> **checkout 跳过语义**。**依据**：P146 限制 #1/#3/#4/#6 与 P147 建议 #4/#5/#7（[143 §5、§6](143-p146-gitlink-sources.md)）。
> **口径**：§1 为 P146 基线只读实测（共享 `code_cli.exe`，2026-12-01）；§2 以 P147 落盘代码为准（§2.6）；
> §4.1 官方门禁由 Lead 回填。**输出契约**：P0–P146 冻结的 stdout/stderr、退出码、oid、容器字节不变；
> `vcs help` **82→83 行**、分派命令 **34→35**（新增 `vcs submodule`）；build 源 **46→47**；smoke **623→625**；
> capability **35 条不变**（只追加 note）；文档计数 `01`–`144`。

## 0. 结论摘要

1. **分工**：gitlink 是 tree/index 里 mode `160000` 的条目（oid 指向子仓库某 commit，父仓库对象库没有它）；
   `.gitmodules` 是父仓库普通文件，用 git config ini 形态记录 `name → path/url[/branch]`。子模块内容不可得，
   但**已登记的元数据**可读——P147 只做后者。
2. **P146 后的三个缺口**（§1.2 实测）：`.gitmodules` 无解析/展示入口（`vcs help` 82 行/34 命令无 submodule）；
   status 对已导入但未物化的 gitlink 输出 `_D sub`（假删除，`unstaged=1`）；checkout 对含 gitlink 的树失败
   （有 index 时 `local changes would be overwritten`，HEAD 未解析时 `object not found: <64 hex>`）。
3. **新命令 `vcs submodule`**（无子命令；带参数 → `vcs_error: usage: submodule`，exit 1）：`find_index_repo`
   （接受 `.git`/`.code` 工作区）定位 `<repo_root>/.gitmodules`，**只读**解析 `[submodule "<name>"]` 的
   `path`/`url`，按 **path 升序**输出 `vcs_submodule_line <name> <path> <url>` + `vcs_submodule=ok count=N`；
   无文件 → `count=0`、exit 0；坏格式 → `vcs_error: invalid .gitmodules: <detail>`、exit 1（无半截列表）。
4. **status/checkout**：index 中 mode `160000`（DIRC）或占位 oid 的路径不再与工作区 blob 对拍——未物化 →
   `_M <path>`（`staged=0 unstaged=1`）；已有同名**目录** → 视为存在且干净（内容不报 `??`）；普通文件 → `_M`
   （冲突）。checkout 跳过 gitlink（不读 blob/不建目录/不报错，dirty 与删除面也跳过）；成功行
   `vcs_checkout=ok ... files=N` 不变，**N 为 flatten 后条目总数，含 gitlink**；`reset --hard`/`clone` 自动同样跳过。
   有意不复刻 git 的 ` D`/子模块 dirty 语义（§5 #3）。
5. **计数与限制**：`vcs help` 82→**83** 行、`help_consistency=ok commands=**35**`；`sources.ps1` 46→**47**
   （新增 `code_vcs_submodule.cpp`，守卫 47）；smoke 623→**625**（`vcs submodule list`、`vcs checkout skips gitlink`）；
   capability 35/35/0/0 不变；smoke 支持 `$env:CODE_CLI_EXE` 覆盖。**限制先写**：不递归、无
   `git submodule init/update`、`.gitmodules` 只读且只解析 `path`/`url`、status `_M` 是简化显示、checkout
   跳过非完整语义、文本 index 丢失 `160000` 模式字、`gc` 占位告警仍在、SHA-1 全链路仍缺（§5）。

## 1. 背景

### 1.1 gitlink、`.gitmodules` 与「对象缺席」的分工

git submodule 由两份元数据组成：

- **gitlink**（tree entry mode `160000`，index 记 `0160000`）：父仓库树里只有 20 字节 SHA-1，指向子仓库某 commit；
  该 commit **不在父仓库对象库**，父仓库不能 `cat-file`、不能哈希/递归它（[143 §1.1](143-p146-gitlink-sources.md)）。
- **`.gitmodules`**：普通文件（普通 blob），git config 的 ini 子集（`[submodule "sub"]` 段 + `path`/`url` 键，
  `branch`/`ignore`/`update` 可选）；git 用 `git config -f .gitmodules --list` 展开成 `submodule.sub.path=...` 行。
  `path` 与 gitlink 条目名字对应，`url` 是子仓库来源。

P146 的产出因此是「**指针可搬运，内容不可得**」；`.gitmodules` 只按普通 blob 被导入/导出（§1.2 的 `import.map` 行）。
P147 补的是「**登记信息可读**」，不改变「对象缺席」本质。

### 1.2 P146 后的实际缺口（逐条可复现）

**夹具**（git 2.45.2，2026-12-01 实测）：`git init` 的仓库含 `a.txt`、`unrelated.txt`、`.gitmodules`
（`sub → https://example.com/sub.git`、`branch = main`）以及 `git update-index --add --cacheinfo 160000
1111111111111111111111111111111111111111 sub` 造出的 gitlink；提交后 `git repack -adq`（import-git 只读 pack）。

| # | 缺口 | 实测（P146 共享 `code_cli.exe`） | 影响 |
| --- | --- | --- | --- |
| 1 | `.gitmodules` 无解析/展示 | `vcs import-git .` 后 `import.map` 里 `.gitmodules` 只是普通 blob 行（`7e61b3a3... → cdc68203...`）；`vcs help` **82 行 / 34 条命令**无 submodule 入口 | 只能手工 `cat-file`/grep，看不到 name/path/url 三元组 |
| 2 | status 假删除 | `reset --mixed HEAD` 后 `.code/index` 含占位行 `1111...` + 24 个 `0`；`vcs status --porcelain` → `vcs_status_line _D sub`，`staged=0 unstaged=1` | 已导入仓库永远「不干净」，无法区分「未物化」与「被删」 |
| 3 | checkout 不可用（两条路径） | 有 index 时：`vcs checkout imported/master` → `vcs_error: local changes would be overwritten`（dirty 守卫把「index 有 gitlink、工作区无该路径」算未暂存改动）；HEAD 未解析时（先 `vcs init .` 再 import）：`vcs_error: object not found: <64 hex>` | 含子模块的仓库切不了分支/回退 |
| 4 | `gc` 占位告警（P146 已知） | `vcs gc --dry-run` → `vcs_gc=ok reachable=5 pruned=0 dry_run=1`，stderr `vcs_warn: missing object referenced by the repository: 1111...0{24}` | 不丢数据但噪音常驻；P147 不修（§5 #6） |

**git 侧对拍参照**（同一夹具）：`git submodule status` → `-1111111111111111111111111111111111111111 sub`（`-` 表示
未初始化），`git status --porcelain` → ` D sub`，`git fsck --strict` exit 0，`git ls-files -s` 含
`160000 1111... 0\tsub`。P147 验收用 `git ls-files -s` / `git fsck` / `git submodule status` 作参照，
**不**要求 `vcs status` 与 git status 逐字一致（§5 #3）。

### 1.3 本轮范围与非目标

| 做（P147 实现域） | 不做（P148+） |
| --- | --- |
| 新增 `vcs submodule`：只读解析工作区 `.gitmodules`（`[submodule]` 的 `path`/`url`）并输出三元组 | `.gitmodules` 写侧/归属校验 |
| `vcs status --porcelain` 对 index `160000` 条目显示 `_M <path>`（未物化/类型冲突） | git 完整子模块状态（dirty、`-`/`+`/`U` 前缀、oid 列） |
| `vcs checkout` 对 gitlink 跳过（不物化/不报错；`files=` 含该条目） | `git submodule init/update/sync/add/absorb`、网络、子模块工作区 `.git` |
| 新源 `code_vcs_submodule.cpp`（sources 46→47）、help 82→83（34→35 命令）、smoke +2（623→625） | 递归 submodule、嵌套 `.code`/`.git` 发现 |
| `.gitmodules` 仍作为普通 blob 参与 import/export（不改 P146 契约） | 原生 SHA-1 `.code` 仓储/双哈希索引 |

## 2. 设计

契约以 P147 落盘代码为准：入口/解析 §2.1–§2.2，status §2.3，checkout §2.4，计数 §2.5，落点 §2.6，输出/错误 §2.7。

### 2.1 命令入口与数据流

`vcs submodule` 是 `Ccode_vcs::run()` 新增的第 35 条分派分支（`cmd == "submodule"`，
[code_vcs.cpp:115](../../src/code/code_vcs.cpp)），由新 worker `Ccode_vcs_submodule` 实现，命令对象只留一层转调
（[code_vcs.cpp:364-369](../../src/code/code_vcs.cpp)）：

```
code_cli.exe vcs submodule → run() → cmd_submodule ~delegate~► Ccode_vcs_submodule::cmd_submodule
  → <repo_root>/.gitmodules（工作区文件，只读；[submodule "<name>"] + path/url，其它键忽略）
  → vcs_submodule_line <name> <path> <url>（每段一行，按 path 升序）+ vcs_submodule=ok count=N
```

- 数据源是**工作区** `.gitmodules`（不读 HEAD tree blob、不读 `import.map`、不联网、不写文件）；纯 `.code` 仓储
  无该文件则 `count=0`（§5 #8）。仓储定位复用 `find_index_repo`
  （[code_vcs_submodule.cpp:372](../../src/code/code_vcs_submodule.cpp)），**接受 `.git`/`.code` 工作区**（与
  read-tree/ls-files 一致，可从子目录向上找 root）；找不到 → `vcs_error: not a repository (no .git or .code directory from <cwd>)`。
- `args.size() > 1` → `vcs_error: usage: submodule`，exit 1（[code_vcs_submodule.cpp:364-368](../../src/code/code_vcs_submodule.cpp)）。

### 2.2 `.gitmodules` 只读解析契约

解析器（[code_vcs_submodule.cpp:161-309](../../src/code/code_vcs_submodule.cpp)）按行扫描（行号从首行起算，
BOM 跳过、`\r\n` 兼容、文件上限 4 MiB）：

| 行形态 | 处理 |
| --- | --- |
| 空行、`#`/`;` 注释（整行或行尾；引号内不剥） | 跳过 |
| `[submodule "<name>"]`（关键字大小写不敏感，name 非空、可含空格，段头后可有注释） | 开启新条目；引号/括号不完整、name 空或含 `"` → 坏格式 |
| `path = <v>` / `path=<v>`（键大小写不敏感，值 trim；可为带转义的完整引号串） | 记入当前条目；段内重复 → 坏格式 |
| `url = <v>` | 记入当前条目；值含控制字符/超长 → 坏格式 |
| 其它键（`branch`/`ignore`/`update`/`shallow`…） | 忽略（只输出 name/path/url，§5 #2） |
| 其它段（如 `[core]`）、段外的键 | 坏格式（`not a submodule section` / `key outside a submodule section`） |
| 段内缺 `path`/`url`；跨段重复 name/path | 坏格式（`submodule <name> has no path/url`、`duplicate submodule name/path`） |

坏格式统一 `vcs_error: invalid .gitmodules: <detail>` + exit 1，**不输出任何** `vcs_submodule_line`（fail-fast；
detail 形如 `line 2: invalid submodule path: /abs`、`submodule alpha has no url`、`duplicate submodule name: x`）。
path 校验复用 `code_vcs_path_split`（绝对路径、`..`、空组件、超长都拒绝）。输出每条
`vcs_submodule_line <name> <path> <url>`，**按 path 升序**（path 相同再按 name，与 `git submodule status` 的 path
顺序一致），末行 `vcs_submodule=ok count=N`；字段单空格分隔，name/path/url 含空格时该行有歧义（§5 #2）。
`.gitmodules` 不存在 → 只有 `count=0`、exit 0；读失败 → `vcs_error: can not read .gitmodules: <path>`、exit 1。

### 2.3 `status --porcelain` 的 gitlink 显示

P147 在 `Ccode_vcs_status::status_porcelain()`（[code_vcs_status.cpp:194](../../src/code/code_vcs_status.cpp)）
的三路比较（HEAD tree / index / work tree）里对 gitlink 路径做特判：

1. **识别**（[code_vcs_status.cpp:214-231](../../src/code/code_vcs_status.cpp)）：二进制 DIRC 索引看
   `mode == 0160000`；原生 L1 文本 index 没有模式字，按 P146 占位编码识别（`code_vcs_is_gitlink_oid`：64 hex 且
   后 24 个 hex 全 `0`，[code_vcs_submodule.cpp:318-328](../../src/code/code_vcs_submodule.cpp)）。
2. **剥离子模块内容**（[code_vcs_status.cpp:43-75](../../src/code/code_vcs_status.cpp)）：工作区遍历结果中位于 gitlink
   路径之下的文件全部丢弃，不再报 `?? <sub>/<file>`（子模块目录是超项目的一个条目，不递归）。
3. **显示**（[code_vcs_status.cpp:276-292](../../src/code/code_vcs_status.cpp)）：X 列仍按 HEAD tree vs index 的 oid 比较
   （相等 `_`、新增 `A`、改动 `M`、删除 `D`）；Y 列：**未物化 → `M`**（输出 `vcs_status_line _M <path>`，计入
   `unstaged`，**不再** `_D`）；**工作区已有同名目录 → 视为存在且干净**（无行）；**路径是普通文件 → `M`**
   （类型冲突）。普通文件 XY 与 P108/P114 完全一致。

已知简化：git 对「缺 gitlink 目录」打 ` D`、对初始化子模块会比较子仓库 HEAD；P147 一律「未物化 → `_M`」，
刻意不同（否则每次 checkout 跳过 gitlink 后都显得脏，§5 #4）。

### 2.4 `checkout` 的 gitlink 跳过语义

`Ccode_vcs_tree::cmd_checkout` 链路（P109/P141）在 P147 增加 gitlink 豁免：

1. **dirty 守卫**（[code_vcs_tree.cpp:575-641](../../src/code/code_vcs_tree.cpp)）：三段比较（HEAD vs index、index vs
   work tree、untracked 覆盖 target）都跳过 gitlink——「index 有 gitlink、工作区无该路径」不再算 `dirty`；
   普通文件脏判定不变（本地改动仍拒绝）。
2. **物化**（[code_vcs_tree.cpp:695-731](../../src/code/code_vcs_tree.cpp)）：遇 `code_vcs_is_gitlink_oid` 的条目
   `continue`——不 `read_blob_payload`（占位 oid 没有对象，P146 限制 #1 的失败点）、不建文件/目录、不取 stat；
   普通文件仍「临时文件 + 原子 rename（+ POSIX 100755 chmod）」。
3. **删除面**：`old_files` 中已不在目标树的 gitlink 不删除（工作区本来没有该路径；不碰用户同名文件/目录）。
4. **index 写回**：目标树的 gitlink 条目仍写入 index（L1 文本写 `<64hex 占位> <path>`，
   [code_vcs_tree.cpp:730](../../src/code/code_vcs_tree.cpp)），status 由 §2.3 规则显示。
5. **输出**：`vcs_checkout=ok target=... mode=... files=N` 不变，**N 为 flatten 后 tree 条目总数（含 gitlink）**，
   退出码 0；HEAD/ref 最后原子更新。`reset --hard`/`clone` 复用 `materialize_files`，自动同样跳过（无新增输出）。

### 2.5 help / sources / smoke 的计数变化

| 项 | P146 | P147 | 落点 |
| --- | --- | --- | --- |
| `vcs help` 行数 | 82 | **83**（`  submodule               list .gitmodules entries: vcs_submodule_line <name> <path> <url>`） | [code_vcs_help.cpp:92](../../src/code/code_vcs_help.cpp) |
| 分派命令数 | 34 | **35** | [code_vcs.cpp:115](../../src/code/code_vcs.cpp) |
| build 源 | 46 | **47**（+`code_vcs_submodule.cpp`；守卫 `-ne 47`） | [sources.ps1:61](../../ai/code-package/validation/sources.ps1)、[:68](../../ai/code-package/validation/sources.ps1) |
| smoke 断言 | 623 | **625**（+2） | [smoke.ps1:2143-2144](../../ai/code-package/validation/smoke.ps1) |
| capability 条目 | 35 | **35 不变**（note 追加 `; P147 submodule metadata`） | [capability.json](../../ai/code-package/validation/capability.json) |

smoke 另有辅助改动：第 3 行支持 `$env:CODE_CLI_EXE` 覆盖被测 exe（默认仍是同目录 `code_cli.exe`），用于实现轮
不覆盖共享产物的独立验证，gate 流程不变（[smoke.ps1:3](../../ai/code-package/validation/smoke.ps1)）。

### 2.6 实现落点（P147 落盘代码行号）

| 文件 | 改动 | 职责 |
| --- | --- | --- |
| [code_vcs_submodule.cpp](../../src/code/code_vcs_submodule.cpp)（**新增 419 行**） | ini 解析 [:30-312](../../src/code/code_vcs_submodule.cpp)、占位判定 [:316-328](../../src/code/code_vcs_submodule.cpp)、`cmd_submodule` [:351-402](../../src/code/code_vcs_submodule.cpp) | submodule worker |
| [code_vcs_submodule.h](../../src/code/code_vcs_submodule.h)（**新增 62 行**） | 4 MiB 上限 [:9](../../src/code/code_vcs_submodule.h)、helper 声明 [:22](../../src/code/code_vcs_submodule.h)、类契约 [:24-57](../../src/code/code_vcs_submodule.h) | 契约 |
| [code_vcs.cpp](../../src/code/code_vcs.cpp)（375→**385 行**） | `submodule.odb` 接线 [:37](../../src/code/code_vcs.cpp)、分派 [:115](../../src/code/code_vcs.cpp)、转调 [:364-369](../../src/code/code_vcs.cpp) | 命令分派 |
| [code_vcs.h](../../src/code/code_vcs.h) | include [:23](../../src/code/code_vcs.h)、成员 [:416](../../src/code/code_vcs.h)、声明 [:458](../../src/code/code_vcs.h)、契约注释 [:361-377](../../src/code/code_vcs.h)（含文本 index 100644/write-tree 限制） | 接线 |
| [code_vcs_help.cpp](../../src/code/code_vcs_help.cpp) | +1 行（82→83）[:92](../../src/code/code_vcs_help.cpp) | 帮助 |
| [code_vcs_status.cpp](../../src/code/code_vcs_status.cpp)（347→**447 行**） | 模式表 [:24-41](../../src/code/code_vcs_status.cpp)、子模块文件剥离 [:43-75](../../src/code/code_vcs_status.cpp)、规则注释 [:186-193](../../src/code/code_vcs_status.cpp)、显示 [:276-292](../../src/code/code_vcs_status.cpp) | status 语义 |
| [code_vcs_tree.cpp](../../src/code/code_vcs_tree.cpp)（747→**813 行**） | 模式表 [:21-38](../../src/code/code_vcs_tree.cpp)、dirty 豁免 [:575-641](../../src/code/code_vcs_tree.cpp)、物化/删除豁免 [:695-731](../../src/code/code_vcs_tree.cpp)、checkout 注释 [:733-737](../../src/code/code_vcs_tree.cpp) | checkout 语义 |
| [sources.ps1](../../ai/code-package/validation/sources.ps1)（46→47） | 清单 +1 [:61](../../ai/code-package/validation/sources.ps1)、守卫 [:68](../../ai/code-package/validation/sources.ps1)、注释 38 个 code 源/47 TU [:14-15](../../ai/code-package/validation/sources.ps1) | 构建清单 |
| [smoke.ps1](../../ai/code-package/validation/smoke.ps1)（2,068→**2,149 行**） | P147 段 [:2065-2144](../../ai/code-package/validation/smoke.ps1)、两条 `Check` [:2143-2144](../../ai/code-package/validation/smoke.ps1) | 回归门禁 |

`code_vcs_submodule.cpp` 计入源清单后两个构建脚本仍共用 47 源清单；`.code` 容器格式、动作表、`vcs help` 其它
82 行、P146 的 import/export 契约均不变。

### 2.7 输出契约与错误面

| 场景 | 输出 | 退出码 |
| --- | --- | --- |
| `vcs submodule` 成功 | 每段 `vcs_submodule_line <name> <path> <url>`（path 升序），末行 `vcs_submodule=ok count=N` | 0 |
| `.gitmodules` 不存在 | `vcs_submodule=ok count=0` | 0 |
| 格式坏 / 读失败 | `vcs_error: invalid .gitmodules: <detail>` / `vcs_error: can not read .gitmodules: <path>`（无 `vcs_submodule_line`） | 1 |
| 带参数 / 非工作区 | `vcs_error: usage: submodule` / `vcs_error: not a repository (no .git or .code directory from <cwd>)` | 1 |
| status 未物化 gitlink | `vcs_status_line _M <path>`（`unstaged` +1，不再 `_D`）；已存在目录则不输出该路径（内容不递归） | 0 |
| checkout 含 gitlink 的树 | `vcs_checkout=ok target=... mode=... files=N`（N 含 gitlink 条目） | 0 |
| 既有命令（P0–P146） | 逐字节不变 | 不变 |

gitlink 相关错误文本都是**新增 fail-closed 路径**，只在 `.gitmodules` 坏格式/读失败时触发；既有错误文本与退出码
不变。status 的 gitlink 行是**新增行为**，只影响 index 为 `160000` 的路径；普通路径的 XY、`??`、`conflicts`
语义与 P108/P114 一致。

## 3. 使用示例

### 3.0 夹具：含 `.gitmodules` 与 gitlink 的 git 仓库

```powershell
$repo = 'E:\p147scratch\p147src'; git init -q $repo; cd $repo
"one" > a.txt; "plain" > unrelated.txt
@"
[submodule "sub"]
`tpath = sub
`turl = https://example.com/sub.git
"@ | Set-Content .gitmodules -NoNewline
git add a.txt unrelated.txt .gitmodules
git update-index --add --cacheinfo 160000 1111111111111111111111111111111111111111 sub
git -c user.email=a@b -c user.name=t commit -qm "gitlink"; git repack -adq
git ls-files -s; git fsck --strict; git submodule status   # 160000 ... sub；exit 0；-1111... sub
```

### 3.1 `vcs submodule`：列表（按 path 排序）与坏格式

```powershell
$CLI = 'E:\github\iwant\ai\code-package\validation\code_cli.exe'
cd $repo                                    # 普通 git 工作区即可（不要求 .code）
& $CLI vcs submodule
# 实测（两条登记项故意反序写入）：
# vcs_submodule_line alpha libs/alpha https://example.com/alpha.git
# vcs_submodule_line beta tools/beta ../beta.git
# vcs_submodule=ok count=2        ← 顺序 = path 升序；branch 等额外键不输出
[IO.File]::WriteAllText("$pwd\.gitmodules", "[submodule `"alpha`"]`n`tpath = libs/alpha`n")
& $CLI vcs submodule        # vcs_error: invalid .gitmodules: submodule alpha has no url，exit 1
Remove-Item .gitmodules; & $CLI vcs submodule   # vcs_submodule=ok count=0，exit 0
& $CLI vcs submodule extra  # vcs_error: usage: submodule，exit 1
cd E:\p147scratch\p147empty # 无 .git/.code 的目录
& $CLI vcs submodule        # vcs_error: not a repository (no .git or .code directory from <cwd>)，exit 1
```

### 3.2 `vcs status --porcelain`：gitlink 显示 `_M`

```powershell
cd $repo
& $CLI vcs import-git .          # vcs_import_git=ok objects=5 trees=1 commits=1 ...（gitlink 不计入）
& $CLI vcs reset --mixed HEAD     # index 写入含占位 oid 的 gitlink
& $CLI vcs status --porcelain     # 实测：vcs_status_line _M sub；staged=0 unstaged=1
                                  # 对比 P146：vcs_status_line _D sub（假删除）
New-Item -ItemType Directory sub | Out-Null; "x" > sub\inner.txt
& $CLI vcs status --porcelain     # 目录已存在：干净（不输出 sub 行、不递归 sub\inner.txt）
```

注：`walk_worktree` 会把工作区 `.git` 当作普通目录扫入，所以 `untracked` 含 `.git` 内文件（P146 既有行为）；
smoke 在断言前删除 `.git`，因此那里是 `untracked=0`。

### 3.3 `vcs checkout`：gitlink 跳过、普通文件照常物化

```powershell
& $CLI vcs checkout imported/master
# 实测：vcs_checkout=ok target=imported/master mode=branch files=4
#   files=4 = flatten 后 4 个 tree 条目（a.txt/unrelated.txt/.gitmodules/sub），sub 算 1 条但不物化
Test-Path sub; Test-Path a.txt      # False；True（不建目录，普通文件物化）
& $CLI vcs ls-files --stage         # L1 文本 index 无 mode 字：vcs_ls_files_line 100644 <64hex 占位> 0 sub
& $CLI vcs export-git out.git --worktree   # 导出侧与 P146 相同：普通文件物化、gitlink 跳过
git -C out.git ls-files -s; git -C out.git submodule status   # 160000 1111... 0 sub；-1111... sub
git -C out.git fsck --strict        # exit 0；git status --porcelain 为 " D sub"（git 呈现，不作验收判据）
```

## 4. 验证

### 4.1 官方门禁（实现轮自测 + Lead 共享位置回填）

<!-- LEAD: P147 共享位置最终复跑（2026-12-01，Lead 回填）：
- build/build_gen：47 源 0/0；smoke：pass=625 fail=0；tools_check=ok checkers=17；help_consistency=ok commands=35
- capability_check：capability=ok total=35 supported=35 partial=0 planned=0；gate=ok tests=625
- diff.ps1 new-vs-new diff=ok steps=...；doc_links=ok；commit/tag 见 §7
-->

实现轮自测口径（worker 用 `build.ps1 -Out code_cli_p147.exe` 构建，**未覆盖**共享 `code_cli.exe`，后者时间戳
仍 19:31:31）：`build.ps1`/`build_gen.ps1` **47 源 0 error / 0 warning**（`[build] ok`/`[build_gen] ok`）；
smoke（`$env:CODE_CLI_EXE=code_cli_p147.exe`）`code-cli: pass=625 fail=0`；`gate=ok tests=625`；
`help_consistency=ok commands=35`；`tools_check=ok checkers=17`；git 对拍见 §4.3。

### 4.2 2 条新增 smoke 断言（623→625）

两条 `Check` 在 [smoke.ps1:2143-2144](../../ai/code-package/validation/smoke.ps1)，P147 段
[:2065-2144](../../ai/code-package/validation/smoke.ps1)：① **`vcs submodule list`**（无 git 也真跑）：无
`.gitmodules` → `count=0`；手写两条（beta 在前、alpha 在后）→ 两行 + `count=2` 且按 path 排序；坏格式（缺 url）→
exit 1 + `...has no url`；git 可用时用 `git config -f .gitmodules --get-regexp` 对拍 name/path/url。
② **`vcs checkout skips gitlink`**（需 git）：真实 git 仓库 + `update-index --add --cacheinfo 160000,...,sub` +
手写 `.gitmodules` → `vcs init .` → `vcs import-git .` → 删除工作区 `a.txt/.gitmodules/.git` →
`vcs checkout imported/master`：exit 0、`files=3`、`sub` 不存在、`a.txt`/`.gitmodules` 已物化；
`vcs status --porcelain` → `_M sub` 且 `staged=0 unstaged=1 untracked=0`；无 git 时 skip-as-pass
（detail=`git not found (skipped)`），任何环境都稳定 625。

### 4.3 `git` 对拍（本机 git 2.45.2）

```powershell
git -C out.git ls-files -s         # 160000 1111... 0\tsub 与夹具逐字节相同
git -C out.git fsck --strict       # exit 0
git -C out.git config -f .gitmodules --list   # submodule.sub.path/url/branch
git -C out.git submodule status    # -1111... sub（未初始化；与 P147 清单同源）
```

对拍口径：**tree/index 的 mode+oid、`.gitmodules` 的 name/path/url 逐字节一致 + `git fsck` 接受 +
`git submodule status` 的 `<oid> <path>` 一致**是硬判据；`vcs status` 的 XY、`git status` 干净**不是** P147
验收项（简化语义，§5 #4）。

### 4.4 文档轮只读实测（2026-12-01，本文写域内）

| 项 | 实测 | 来源 |
| --- | --- | --- |
| 命令/解析 | 普通 git 工作区输出按 path 排序的 `vcs_submodule_line`（count=2/1/0 与坏格式错误面）；空目录报 `not a repository (...no .git or .code...)` | `code_cli_p147.exe` 实测（§3） |
| status/checkout | import + `reset --mixed` → `_M sub`；`checkout` → `files=4`、`sub` 不存在、普通文件物化；`mkdir sub` 后干净；`sub` 为普通文件 → `_M` | 同上 |
| 计数 | `vcs help` **83 行**、`help_consistency=ok commands=35`、smoke **625** `Check '`、sources **47** | 文本计数 |
| smoke（独立 exe） | `CODE_CLI_EXE=code_cli_p147.exe` → `code-cli: pass=625 fail=0` | 本文档轮独立复跑 |
| capability/README | note 追加 `; P147 submodule metadata` 后 `json.load` 通过、`capability=ok total=35 supported=35 partial=0 planned=0`；README 计数 `01`–`144`、索引加本文 | 本文档轮实测 |
| 静态门禁 | `tools_check=ok checkers=17 failed=0 skipped=0`；`doc_links=ok files=149 links=3788` | 本文档轮实测 |

<!-- LEAD: 文档轮最终复跑（doc_links/tools_check/help_consistency）回填 -->

## 5. 限制（如实）

1. **不递归、无生命周期**：只读工作区 `.gitmodules` 的登记项，不进入子仓库、不发现嵌套 `.code`/`.git`、不递归
   import/export（gitlink 指向的 commit/文件内容仍不可得，P146 本质不变）；不实现 `git submodule` 的
   `init`/`update`/`sync`/`add`/`absorb`/`foreach`/`deinit`，不联网、不写 `.git/config` 的
   `submodule.<name>.url`、不创建子模块工作区与 `.git`——只是**只读列表**。
2. **`.gitmodules` 只读、语法子集**：只解析 `[submodule "<name>"]` 的 `path`/`url`；`branch`/`ignore`/`update`
   等键不输出；不解析 `include.path`、不报告 oid 与 `-`/`+`/`U` 前缀；name/path/url 含空格时空格分隔有歧义；
   非常规写法（其它段、段外键、缺 `=`/空值等）fail-fast 判坏格式。
3. **status 是简化显示**：未物化的 gitlink 一律 `_M`（git 打 ` D`）；目录存在即视为干净、不比较子模块 HEAD、
   不识别 dirty/未初始化；与 git status / `git submodule status` 的完整语义不同（§4.3 已注明不作判据）。
4. **checkout 的「跳过」不是完整子模块语义**：不物化 gitlink（不建目录/空文件/`.git`），工作区没有子模块路径；
   导出仓库 `git status` 仍显示 ` D sub`；`files=` 仍把 gitlink 算一条；checkout 写回的 **L1 文本 index 没有
   mode 字**，`vcs ls-files --stage` 显示 `100644 <64hex 占位>`，随后 `write-tree` 也会把该占位行写成 `100644`
   树条目（树写入层没有 mode 模型；只有 DIRC 索引保留真正的 `0160000`）。
5. **`.gitmodules` 与 gitlink 不做归属/映射校验**：不核对 index/HEAD 是否真有对应 `160000` 条目、不核对
   name/path 是否与 gitlink 一致；清单可以列出没有对应 gitlink 的登记项。
6. **占位与 `gc`**：gitlink 的 32 字节占位不是内容地址，`vcs gc` 仍打印
   `vcs_warn: missing object referenced by the repository: <64 hex>`（exit 0、不丢数据）；`vcs cat-file` 无对象可读。
7. **`add`/未跟踪嵌套仓库未收口**：`vcs add` 遇到含 `.git` 的子模块目录仍按普通目录递归（会采集子模块工作区
   文件）；未跟踪的嵌套仓库目录仍展开成 `?? <sub>/<file>`（没有「未跟踪子模块目录 → `?? <dir>`」聚合）。
8. **数据源是工作区文件**：纯 `.code` 仓储/未物化 `.gitmodules` 的工作区只能 `count=0`；P147 不从 HEAD tree 的
   blob 解析（那需要先按 tree 路径读 `.gitmodules` blob）。
9. **SHA-1 全链路仍缺**：`.code` 原生 SHA-256，gitlink 往返仍靠 P146 的 40→64 hex 占位翻译，不具备原生存放
   SHA-1 oid 的能力（§6 #3）。工具链仍 Windows/PowerShell（`sources.ps1` 47 源守卫），POSIX 分支只编译不运行。

## 6. P148 建议

1. **递归 submodule（连续性最高）**：在 P147 元数据之上做「嵌套仓库发现 + 递归 import/export + `--recurse`」，
   明确深度上限、循环防护与失败原子性；这一步才真正获得子模块文件内容。
2. **`gate.ps1` 的 `-Old` 基线与跨版本差分**：把「上一轮 exe 归档 + 基线路径约定」固化进 gate/diff（如 `-Old`
   默认取 `code_cli_p<轮次>.exe`），否则跨版本差分仍只能人工挑白名单。
3. **SHA-1 全链路**：评估 `.code` 原生 SHA-1 loose/pack 读写或双哈希索引，让 gitlink oid 原生存放、占位编码退役。
4. **`.gitmodules` 读侧增强**：从 HEAD tree/blob 读取（不依赖工作区物化）、输出 `branch`、做重复 name/path 与
   gitlink 归属校验，并与 gitlink join 出 `name/path/url/oid` 四元组（`-`/` ` 前缀语义）。
5. **gitlink 写侧**：`update-index --cacheinfo` 等价入口、`add` 识别子目录为 gitlink、status/diff 的 dirty 子模块
   判定、merge 冲突对 gitlink 的处理；以及 `.gitmodules` 的写侧生成/校验。
6. **gc/checkout 的占位感知收尾**：`gc` 树遍历跳过 160000 占位（消除 `missing object` 告警）；checkout 可选
   「建空目录」策略（P146 §5 #4 实测建同名空目录后 git status 干净）；文本 index 保留 mode 字。
7. **smoke 的 git 依赖策略**：继续把真实 git 对拍放进 `vcs_oracle.ps1` 式独立 oracle，避免 smoke 过度依赖 git CLI。

## 7. 版本

| 项 | 值 |
| --- | --- |
| 轮次 | **P147**（`.gitmodules` 只读解析 `vcs submodule` + gitlink status `_M` + checkout 跳过；help 82→83 / 命令 34→35；sources 46→47；smoke 623→625；capability 35 不变） |
| 实现提交 | `<!-- LEAD: 回填 commit（一行英文 ≤72 字符） -->` |
| tag | `<!-- LEAD: code-package-p147（是否推送由 Lead/用户决定） -->` |
| 实现（写域外） | 新增 [code_vcs_submodule.cpp](../../src/code/code_vcs_submodule.cpp)/[.h](../../src/code/code_vcs_submodule.h)；[code_vcs.h](../../src/code/code_vcs.h)/[code_vcs.cpp](../../src/code/code_vcs.cpp)（分派/转调）；[code_vcs_help.cpp](../../src/code/code_vcs_help.cpp)（+1 行）；[code_vcs_status.cpp](../../src/code/code_vcs_status.cpp)（`_M`）；[code_vcs_tree.cpp](../../src/code/code_vcs_tree.cpp)（checkout 跳过）；[sources.ps1](../../ai/code-package/validation/sources.ps1)（47）；[smoke.ps1](../../ai/code-package/validation/smoke.ps1)（+2 → 625，可选 `CODE_CLI_EXE`） |
| 修改（本文写域） | [capability.json](../../ai/code-package/validation/capability.json)：`vcs-object-store` note 追加 `; P147 submodule metadata`（条目 **35 不变**）；[README.md](README.md)：索引加本文、计数 `01`–`144`；新增本文 |
| 门禁（实现轮自测） | `build.ps1 -Out code_cli_p147.exe`/`build_gen.ps1` 47 源 0/0（共享 exe 未被覆盖）；smoke **625/625**；help 35 命令；capability 35/35/0/0；`<!-- LEAD: 共享位置官方复跑回填 -->` |
| 版本占位 | `<!-- LEAD: commit/tag（成功行/错误文本已冻结：`vcs_submodule_line <name> <path> <url>`、`vcs_submodule=ok count=N`、`vcs_error: invalid .gitmodules: <detail>`、`vcs_error: usage: submodule`、`vcs_status_line _M <path>`、`vcs_checkout=ok ... files=N`（N 含 gitlink）） -->` |
