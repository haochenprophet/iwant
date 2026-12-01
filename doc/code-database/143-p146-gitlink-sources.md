# 143 — P146：gitlink 识别/导出保留 + sources.ps1 源清单单份化

> **轮次**：P146（goal 第 41 轮）｜**写域**：本文、capability note、README 索引｜**状态**：工程化 + 能力增量轮——
> P145 的一键门禁 `gate.ps1` 把日常验证收成单入口，但 **gitlink（git tree 模式 `160000`）仍无识别路径**：
> `import-git` 因「tree references missing object」直接失败，`export-git --worktree` 遇到 160000 条目直接拒绝；
> 同时 `build.ps1` / `build_gen.ps1` 各自维护一份**完全相同的 46 条源清单**，每加一个 `.cpp` 都要改两处。
> P146 做两件事：**gitlink 限定为「元数据条目」的识别/保留/跳过**，以及 **`sources.ps1` 单份源清单**。
> **依据**：P145 限制 #1 与 P146 建议 #1/#3（[142 §5 #1、§6 #1/#3](142-p145-gate-gitlink.md)）；
> P144 的 P145 建议 #4「抽 sources.ps1 消除双份 46 源」（[141 §6 #4](141-p144-export-stat.md)）。
> **口径**：§1 基线为 2026-12-01 P145 集成后代码的只读实测（**§1.2 行号为 P145 基线快照**，实现落盘后文件行号会
> 整体移动）；§2 为实现契约，行号以 P146 落盘代码为准（§2.7），未落盘前不引用具体行号；官方门禁由 Lead 回填。
> **输出契约**：P0–P145 冻结的 stdout/stderr、退出码、oid、容器字节不变；`export-git` 成功行与 help 行数不变；
> `--worktree` 由「遇到 gitlink 拒绝」变为「跳过 gitlink 继续导出」；build 源 **46 条不变**（清单来源改为单份）；
> smoke **621→623**；capability **35 条不变**（只追加 note）；新增本文。

## 0. 结论摘要

1. **gitlink 是什么**：git tree entry 的模式 `160000` 指向**另一个仓库里的一个 commit**（submodule 的 gitlink），
   该 commit 对象**不在父仓库对象库**里；父仓库只用 `.gitmodules` 记录子模块的 URL/路径。它和普通文件/符号链接
   （`100644`/`100755`/`120000`）的本质区别是：**没有可直接读写的 blob payload**，父仓库只存「模式 + 名字 + 20 字节 oid」。
2. **P145 后的三个缺口**：(a) `import-git` 的预校验要求 tree 的每个 entry 对象都在导入的 pack 里
   （[code_vcs_gitpack.cpp:1461-1468](../../src/code/code_vcs_gitpack.cpp)），gitlink 的 commit 天然缺席 →
   `invalid git pack: tree <sha> references missing object <sha1>`；(b) 翻译遍历同样要求对象存在
   （[:1883-1887](../../src/code/code_vcs_gitpack.cpp)），即使跳过预校验也走不通；(c) `export-git --worktree`
   对非 `100644/100755` 条目直接拒绝（[:2853-2858](../../src/code/code_vcs_gitpack.cpp)）：`160000` 条目会让整次导出失败。
3. **export 的 tree/index 侧其实已认识 160000**：模式→对象类型映射接受 `160000`→commit
   （[:2146-2155](../../src/code/code_vcs_gitpack.cpp)），索引模式映射 `160000`→`0160000`
   （[:2690-2697](../../src/code/code_vcs_gitpack.cpp)），`collect_tree` 把 symlink/gitlink 保留为索引条目
   （[:2699-2773](../../src/code/code_vcs_gitpack.cpp)），索引读侧 `is_valid_mode` 接受 `0160000`
   （[code_vcs_index.cpp:100-103](../../src/code/code_vcs_index.cpp)）。缺的是**把 gitlink 合法地放进 `.code` 的入口**、
   **保留映射的往返通道**与 **`--worktree` 的跳过语义**——P146 补齐这三处，不新增模式、不改容器格式。
4. **本轮 gitlink 语义**（契约级）：
   - `import-git`：tree 中 `160000` 条目**只保留元数据**（mode/name/oid；32 字节占位 = SHA-1 40 hex + 24 个 `0`），
     不要求子仓库 commit 在 pack 内，不递归、不入对象库/`import.map`、不增加 objects/trees 计数；其余条目行为不变；
   - `export-git`：HEAD tree 中的 `160000` 条目**原样保留**（tree entry 模式文本与 20 字节 SHA-1 不变，索引写 `0160000`）；
     占位尾部 24 hex 非零则 fail-closed；
   - `--worktree`：gitlink 条目**跳过、不物化**（不建目录/空文件、不报错，索引 stat 保持全零），普通文件照常物化并取真实 stat，
     index 仍包含 gitlink 条目；
   - 不递归 submodule、不读/写 `.gitmodules`、不实现 `git submodule` 语义（§5）。
5. **`sources.ps1`**：把 `build.ps1`/`build_gen.ps1` 里重复的 46 条源清单抽成**单份**
   [sources.ps1](../../ai/code-package/validation/sources.ps1)，两个脚本 `dot-source` 后共用；`$root`/`$here` 约定与
   编译参数也一并收拢；**build 源数仍 46**，编译命令与产物不变。
6. **回归**：smoke **+2 条断言（621→623）**——真实 git CLI 夹具 + 手工 32 字节 DIRC，覆盖 index 显示、import 保留、
   export tree/index 保留与 `--worktree` 跳过；无 git 时 skip-as-pass 保持 623；build/build_gen 0/0；help 行数与命令集合
   不变；capability 35/35/0/0；`git ls-files -s` / `git fsck` 对拍通过（§4）。
7. **限制先写**：gitlink 只是元数据，子模块内容不可读；`checkout` 对含 gitlink 的 tree 失败（占位无 blob）；不递归；
   无 `.gitmodules`；`--worktree` 导出后工作区里没有子模块目录，`git status` 会显示 ` D sub`（§5 #4）；`gc` 对占位对象
   告警但不丢数据（§5 #5）；SHA-1 全链路仍缺（§6）。

## 1. 背景

### 1.1 gitlink 的数据形态与「对象缺席」本质

git 的 tree 条目是 `<mode> <name>\0<20 字节 oid>`；`mode=160000`（git index 里记作 `0160000`）表示
「这是一棵子树，但它属于另一个仓库」，oid 是**子仓库里某个 commit 的 SHA-1**。父仓库对象库里**没有**这个 commit 的
payload，所以任何「递归翻译对象」的路径都会在它上面断掉。git 自己的处理：

- `git ls-files --stage` 把它显示为 `160000 <oid> 0 <path>`（没有 blob 可读）；
- `git fsck` 把它当作合法 tree entry，**不会**因为父仓库缺少该 commit 而报错；
- `git status` 把「目录不是仓库/不存在」与「子模块有改动」区分开，本仓库 P146 不做这部分语义（§5）。

### 1.2 P145 后的实际缺口（逐条可复现）

| # | 缺口 | 代码/证据 | 当前表现 |
| --- | --- | --- | --- |
| 1 | `import-git` 预校验要求 tree 的每个 entry 对象都在 pack 内 | [code_vcs_gitpack.cpp:1461-1468](../../src/code/code_vcs_gitpack.cpp) | 含 gitlink 的 git 仓库导入失败：`invalid git pack: tree <sha> references missing object <sha1>` |
| 2 | 翻译遍历对每个 tree entry 递归 `translate_object`，对象不存在即失败 | [:1883-1887](../../src/code/code_vcs_gitpack.cpp)、[:1903-1916](../../src/code/code_vcs_gitpack.cpp) | 同上，无绕过路径 |
| 3 | `export-git --worktree` 只接受 `100644/100755` | [:2833-2871](../../src/code/code_vcs_gitpack.cpp) | 含 `160000` 条目的 HEAD tree 导出失败：`work tree export supports regular files only: <path> (160000)` |
| 4 | `.code` 内没有合法入口产生 `160000` tree entry | import 是唯一 git→`.code` 入口，缺口 #1 堵死 | 即使手工构造，`export` 的树翻译仍要求目标对象可翻译（[:2476-2510](../../src/code/code_vcs_gitpack.cpp)） |
| 5 | gitlink 无 `--worktree` 语义 | 拒绝而非跳过（缺口 #3） | 一个 gitlink 条目会拖垮整次导出，普通文件也拿不到 |

同时，**index/tree 识别链路的底子已存在**（P112/P127/P128 打下的）：

- tree 模式→对象类型：`160000`→commit（[:2146-2155](../../src/code/code_vcs_gitpack.cpp)）；
- 索引模式：`160000`→`0160000`（[:2690-2697](../../src/code/code_vcs_gitpack.cpp)），`collect_tree` 不把 gitlink 当目录递归
  （[:2731-2773](../../src/code/code_vcs_gitpack.cpp)）；
- 索引读写：`code_vcs_index_mode_valid` 接受 `0100644/0100755/0120000/0160000`
  （[code_vcs_index.cpp:100-103](../../src/code/code_vcs_index.cpp)）；`read-tree`/`ls-files` 以 `%o` 打印模式
  （[code_vcs_repo.cpp:237-289](../../src/code/code_vcs_repo.cpp)）。

P146 因此**不新增模式、不改 DIRC/tree 布局**，只补「入口 + 往返映射 + 跳过语义 + 断言」。

**P145 基线实测（2026-12-01，git 2.45.2 造夹具）**：

```powershell
git init -q gitlink-repo; cd gitlink-repo; "one" > a.txt; git add a.txt
git update-index --add --cacheinfo 160000 1111111111111111111111111111111111111111 sub
git commit -qm "with gitlink"; git repack -adq        # import-git 只读 pack，须先打包
git ls-files -s                                        # 160000 1111... 0  sub
git fsck --strict                                      # exit 0（git 认为 gitlink 合法）
code_cli.exe vcs import-git <repo>                     # exit 1
# vcs_error: invalid git pack: tree b8603bb... references missing object 111111...
```

同一夹具上 `git status --porcelain` 输出 ` D sub`（工作区没有该路径）——这是 §5.4 的实测依据：
P146 的 `--worktree` 跳过 gitlink 后，导出仓库的 status 也不会干净，本文不把 status 当验收项。

### 1.3 build/build_gen 的双份源清单

`build.ps1` 与 `build_gen.ps1` 是同一套 Zig C++ 编译壳的两个变体（后者额外 `-DCODE_ACTION_USE_GEN=1` 并加
`-I genDir`）。两者的源清单**逐字相同**：

| 文件 | P145 基线（双份） | P146 后（单份） |
| --- | --- | --- |
| [build.ps1](../../ai/code-package/validation/build.ps1) | 内联源清单 [:18-65](../../ai/code-package/validation/build.ps1)、参数 [:67-76](../../ai/code-package/validation/build.ps1) | dot-source [:9](../../ai/code-package/validation/build.ps1)、参数组装 [:19-24](../../ai/code-package/validation/build.ps1)（28 行） |
| [build_gen.ps1](../../ai/code-package/validation/build_gen.ps1) | 内联源清单 [:18-65](../../ai/code-package/validation/build_gen.ps1)、参数 [:67-78](../../ai/code-package/validation/build_gen.ps1) | dot-source [:5](../../ai/code-package/validation/build_gen.ps1)、参数组装 [:19-25](../../ai/code-package/validation/build_gen.ps1)（29 行） |

P144/P145 每加一个源都要同步改两处；漏一处的结果不是编译错误，而是**两个产物源集合不同**（差分/门禁假绿或假红）。
P145 的 P146 建议 #3 明确要求抽单份清单（[142 §6 #3](142-p145-gate-gitlink.md)）。P146 落盘
[sources.ps1](../../ai/code-package/validation/sources.ps1) 后，两个脚本改为 dot-source（§2.5），双份清单消失。

### 1.4 本轮范围与非目标

| 做（P146 实现域） | 不做（P147+） |
| --- | --- |
| `import-git` 识别 `160000`：不要求子仓库对象、保留元数据、往返映射 | 递归 submodule（嵌套 `.git`/`.code` 发现、递归导入导出） |
| `export-git` 的 tree/index 原样保留 `160000`/`0160000` | `.gitmodules` 读/写/校验、submodule URL 映射 |
| `--worktree` 跳过 gitlink 条目、不物化；其余文件与真实 stat 行为不变 | `git submodule` 语义（status/diff/add/update）、gitlink 的工作区呈现 |
| `sources.ps1` 单份 46 源清单，两个构建脚本 dot-source | 原生 SHA-1 `.code` 仓储（全链路仍走 SHA-256↔SHA-1 翻译） |
| smoke +2（621→623）覆盖上述语义 | 跨版本 `diff.ps1 -Old` 基线固化、gate 一键含 diff |

## 2. 设计

<!-- P146-FACT: 本节按 gitlink-worker 落盘代码校准（import 映射方案、export 保留点、skip 判定、sources.ps1 结构、行号）。 -->

### 2.1 gitlink 数据模型（元数据条目 + 占位编码）

P146 把 gitlink 当作**元数据条目**而非对象，关键是 32 字节 `.code` tree oid 的编码：

| 位置 | 编码 | 说明 |
| --- | --- | --- |
| `.code` tree entry（32 字节 oid） | **git 20 字节 SHA-1 左对齐 + 12 个零字节**（hex 即 `<sha1 40 hex>` + `"0"×24`） | 占位编码：子仓库 commit 不在父仓库 pack/`.code` 对象库，没有内容地址；占位是**确定性、无状态、可逆**的，重复 import 结果稳定 |
| `.git` tree entry（20 字节 oid） | 原始 gitlink SHA-1 | export 时由占位编码的前 40 hex 还原 |
| `.git/index` 条目 | `mode=0160000` + 20 字节 SHA-1 | DIRC v2 原生支持，不新增字段 |
| `.code/import.map` | **不写入 gitlink** | 映射只记录真实导入对象（sha1↔sha256）；gitlink 没有对象可映射 |
| `.code` 对象库 | **不写入** | 不产生占位对象文件；gitlink 不是内容地址，不参与 gc/repack 的对象集合 |

编码的**唯一性判据**：还原时要求 64 hex 的**后 24 个 hex 全为 `0`**；否则 fail-closed（§2.3），不会把普通
SHA-256 oid 误当 gitlink。占位与真实 SHA-256 的理论碰撞概率为 2^-96，且只对 mode=160000 的条目解释，不影响其他条目。

### 2.2 import-git：识别与保留

1. **预校验分流**：`validate_object` 的 tree 分支对 `mode=="160000"` 的条目跳过「被引用对象必须在导入 pack 内」检查
   （其余模式保持 P126 的严格校验，`tree <sha> references missing object <sha1>` 仍然对普通条目生效）。
2. **翻译分流**：`translate_object` 的 tree 分支遇到 `160000` **不递归**目标对象，直接把 20 字节 SHA-1 按 §2.1 编码成
   32 字节写进 `.code` tree；gitlink 目标不写入对象库、不写入 `import.map`。
3. **计数口径不变**：`vcs_import_git=ok objects=N trees=T commits=C tags=G refs=R map=<path>` 的 `objects/trees` 仍是
   「导入 pack 对象数」，gitlink 不计入；refs/HEAD 导入行为不变（gitlink 不产生 ref）。
4. **确定性**：同一 git 仓库重复 import，父 tree 的占位字节与首次一致（占位只由 SHA-1 决定），不依赖时间/映射文件。
5. **其余条目逐字节不变**：blob payload 原样、tree 的 mode 文本/name 保留、commit/tag 的 oid 重写逻辑不变。

### 2.3 export-git：tree/index 原样保留 `160000`

1. **先于对象查找识别**：native tree 翻译时遇到 `mode=="160000"`，不走 `export_object` 的对象翻译/类型校验，
   直接从 32 字节 oid 取**前 40 hex**还原 SHA-1；**后 24 hex 必须全为零**，否则 fail-closed：
   `vcs_error: export git: invalid gitlink object name: <64 hex>`（阻止把普通对象 oid 误判成 gitlink）。
2. **tree payload**：写回 `160000 <name>\0<20 字节 SHA-1>`，与导入前的 git tree 逐字节一致。
3. **index**：`collect_tree` 仍把 gitlink 当索引条目（`index_mode=0160000`）、不当目录递归；DIRC v2 写出
   `0160000 + 20 字节 SHA-1`，stat 区按 P144 策略（无 `--worktree`/`--no-stat` 全零；`--worktree` 下 gitlink 无文件可
   stat → 全零）。
4. **成功行不变**：`vcs_export_git=ok objects=N refs=R head=<oid40> index=1 worktree=W packed_refs=P stat=real|zero`
   ——不新增字段，`objects` 计数不含 gitlink（它不是翻译对象）。
5. **失败原子性不变**：翻译/校验阶段失败不写 `.git` 任何字节；物化阶段失败可能留下部分工作区文件（P128 语义）。

### 2.4 `--worktree`：跳过 gitlink，不物化

1. **预检查**：`160000` 条目不再触发「work tree export supports regular files only」；**`120000`（符号链接）仍按
   P128 fail-closed**，这两类模式在 P146 里语义不同（gitlink 跳过、symlink 拒绝）。
2. **物化循环**：遇到 gitlink 条目 `continue`——不建目录、不写空文件、不取 stat；普通文件照常
   「临时文件 + 原子 rename（+ POSIX 100755 chmod）」并取真实 stat。
3. **index 仍包含 gitlink 条目**（索引描述 tree 而非工作区文件集合）：导出后 `git ls-files -s` 可见
   `160000 <oid> 0 <path>`，工作区没有该路径。
4. **成功行判定不变**：`worktree=1`、`stat=real` 只要物化了至少一个普通文件且未 `--no-stat`；全 gitlink 的 tree
   （无普通文件）`--worktree` 也成功（worktree=1，无文件可物化，stat 仍 `real` 的判定以实际实现为准）。
5. **既有 P128/P144 行为**：gitlink 以外的文件物化、stat 采集、`--no-stat` 零 stat 字节兼容路径全部不变。

### 2.5 `sources.ps1`：单份源清单与 dot-source

新文件 [sources.ps1](../../ai/code-package/validation/sources.ps1)（85 行）结构：

| 行 | 内容 | 说明 |
| --- | --- | --- |
| [:1-6](../../ai/code-package/validation/sources.ps1) | 头注释 | 说明两个构建脚本都 dot-source 本文件；用法 `. (Join-Path $PSScriptRoot 'sources.ps1')` |
| [:11-12](../../ai/code-package/validation/sources.ps1) | `$root` / `$here` | `$root=(Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path`（仓库根），`$here=$PSScriptRoot`；不再硬编码 `E:\github\iwant` |
| [:16-63](../../ai/code-package/validation/sources.ps1) | `$sources` | **46 条**翻译单元：2 个验证壳（`stub_impl.cpp`/`harness_main.cpp`）+ `myMemory.cpp` + file 包 6 个 + `src/code` 37 个 |
| [:65-69](../../ai/code-package/validation/sources.ps1) | 数量守卫 | `if ($sources.Count -ne 46) { throw ('sources.ps1: expected 46 translation units, found ' + ...) }`：增删源却忘改清单时 fail-fast，而不是静默编译出不同产物 |
| [:71-77](../../ai/code-package/validation/sources.ps1) | `$commonFlags` | 两个构建共用的编译参数（`c++ -std=c++11 -O1 -g0 -Wall -Wextra -Wno-unused-parameter` + 平台/测试宏） |
| [:79-85](../../ai/code-package/validation/sources.ps1) | `$commonIncludes` | 4 个公共 `-I`：`stub`、`src`、`src\file`、`src\code` |

两个构建脚本在 dot-source 后只保留各自的差异：

```powershell
# build.ps1（28 行）：[:9] dot-source；[:19-24] 参数组装
. (Join-Path $PSScriptRoot 'sources.ps1')          # 载入 $root/$here/$sources/$commonFlags/$commonIncludes
$arguments = @($commonFlags)
foreach ($include in $commonIncludes) { $arguments += @('-I', $include) }
$arguments += @('-o', (Join-Path $here $Out))
$arguments += $sources
# build_gen.ps1（29 行）：[:5] dot-source；[:19-25] 参数组装
$arguments = @($commonFlags) + @('-DCODE_ACTION_USE_GEN=1') + @('-I', $genDir)   # 仅这两处差异
```

**数量不变式**：清单仍是 46 条（新增 `sources.ps1` 本身不是 `.cpp`，不进清单），源顺序与原清单一致 →
参数顺序 `flags → includes → -o → sources` 与 P145 等价，产物不变。新增 `.cpp` 只改 `sources.ps1` 一处；
`gate.ps1` 的 `build`/`build_gen` 阶段无需改动。

### 2.6 smoke +2 断言（621→623）

smoke.ps1 末尾新增一段（[:1972-2063](../../ai/code-package/validation/smoke.ps1)），用**真实 git CLI 夹具 + 手工构造的
DIRC 索引**，落成两条 `Check`（[:2062-2063](../../ai/code-package/validation/smoke.ps1)）：

1. **`vcs ls-files gitlink stage`**（[:2062](../../ai/code-package/validation/smoke.ps1)）：
   - 真实 git index：`git update-index --add --cacheinfo "160000,<40 hex>,sub"` + `write-tree` + `commit-tree` +
     `update-ref` + `repack -adq`（[:1988-2000](../../ai/code-package/validation/smoke.ps1)）后，
     `vcs ls-files --stage` 必须输出 `vcs_ls_files_line 160000 1111... 0 sub`（20 字节 SHA-1 路径，[:2002](../../ai/code-package/validation/smoke.ps1)）；
   - 原生 `.code` DIRC v2：手工写一个 32 字节 oid、mode `0160000`（stat 第 6 字 `0x0000e000`）的索引，
     oid = `SHA-1 字节 + 12 个零字节`，trailer 用 SHA-256 自校验（[:2003-2023](../../ai/code-package/validation/smoke.ps1)）；
     `vcs ls-files --stage` 必须输出 `vcs_ls_files_line 160000 1111...0{24} 0 sub`（64 hex 占位路径，[:2023](../../ai/code-package/validation/smoke.ps1)）。
2. **`vcs export-git gitlink preserve`**（[:2063](../../ai/code-package/validation/smoke.ps1)）：
   `vcs import-git .`（`objects=3 trees=1 commits=1`，[:2029-2030](../../ai/code-package/validation/smoke.ps1)）→
   默认 `export-git out1.git`（`worktree=0`）→ `export-git out2.git --worktree`（`worktree=1`）；随后用 git 交叉验证：
   - `git ls-tree -r HEAD` 含 `160000 commit <oid>\tsub`（[:2041](../../ai/code-package/validation/smoke.ps1)）；
   - `git ls-files --stage` 含 `160000 <oid> 0\tsub`（[:2042](../../ai/code-package/validation/smoke.ps1)）；
   - `git fsck --strict` exit 0（[:2043-2044](../../ai/code-package/validation/smoke.ps1)）；
   - `--worktree` 导出侧 `a.txt` 存在、`sub` **不存在**（[:2050](../../ai/code-package/validation/smoke.ps1)），
     且 out2 的 git index 与 `vcs ls-files --stage` 仍含 `160000` 条目（[:2051-2054](../../ai/code-package/validation/smoke.ps1)）。

**无 git 时**：两条 `Check` 仍计 **pass**、detail 为 `git not found (skipped)`（oracle 惯例，
[:1975-1981](../../ai/code-package/validation/smoke.ps1)），默认门禁在无 git 环境仍是 **623/623**；git 对拍放到
§4.3 的 Lead/vcs_oracle 层。两条断言加入后 smoke 计数 **621→623**，既有 621 条零回归。

### 2.7 实现落点（P146 落盘代码行号）

| 文件 | 改动 | 职责 |
| --- | --- | --- |
| [code_vcs_gitpack.cpp](../../src/code/code_vcs_gitpack.cpp) | 4,005→**4,115** 行：占位编码 [:1440-1448](../../src/code/code_vcs_gitpack.cpp)、逆编码 [:1452-1464](../../src/code/code_vcs_gitpack.cpp)；import 预校验跳过 gitlink [:1497-1507](../../src/code/code_vcs_gitpack.cpp)（`continue` 在 1501）；import tree 翻译写占位 [:1944-1967](../../src/code/code_vcs_gitpack.cpp)；export tree 逆映射 [:2544-2568](../../src/code/code_vcs_gitpack.cpp)；索引 mode `0160000` [:2778-2785](../../src/code/code_vcs_gitpack.cpp)；collect_tree 恢复 SHA-1 [:2852-2864](../../src/code/code_vcs_gitpack.cpp)；`--worktree` 预检查放行 gitlink [:2957-2958](../../src/code/code_vcs_gitpack.cpp)；物化跳过 [:3114-3116](../../src/code/code_vcs_gitpack.cpp) | gitlink 识别/保留/跳过 |
| [code_vcs_gitpack.h](../../src/code/code_vcs_gitpack.h) | 162→**182** 行：import 契约 [:48-54](../../src/code/code_vcs_gitpack.h)、[:83-84](../../src/code/code_vcs_gitpack.h)；export 契约 [:92-95](../../src/code/code_vcs_gitpack.h)、[:131-133](../../src/code/code_vcs_gitpack.h)；P146 限制 [:156-162](../../src/code/code_vcs_gitpack.h) | 契约文档 |
| [sources.ps1](../../ai/code-package/validation/sources.ps1) | 新增 **85 行**单份清单（§2.5） | 构建清单 |
| [build.ps1](../../ai/code-package/validation/build.ps1) | 80→**28 行**；dot-source [:9](../../ai/code-package/validation/build.ps1)、参数组装 [:19-24](../../ai/code-package/validation/build.ps1) | 构建入口 |
| [build_gen.ps1](../../ai/code-package/validation/build_gen.ps1) | 82→**29 行**；dot-source [:5](../../ai/code-package/validation/build_gen.ps1)、参数组装 [:19-25](../../ai/code-package/validation/build_gen.ps1) | 生成表变体 |
| [smoke.ps1](../../ai/code-package/validation/smoke.ps1) | 1,974→**2,068 行**；P146 断言段 [:1972-2063](../../ai/code-package/validation/smoke.ps1)，两条 `Check` [:2062-2063](../../ai/code-package/validation/smoke.ps1)；621→**623** | 回归门禁 |

`code_vcs.h`/动作表/help 表/index 读写/gc 均无接口变化；build 源 **46 条不变**（不新增 `.cpp`）。
对象写入顺序与原子性不变：占位不产生对象文件，export 的翻译阶段仍然全量校验后才写第一个 `.git` 字节。

### 2.8 输出契约与错误面

| 场景 | 输出 | 依据 |
| --- | --- | --- |
| import 成功（含 gitlink） | `vcs_import_git=ok objects=N trees=T commits=C tags=G refs=R map=<path>`（gitlink 不计入计数） | 行格式不变 |
| import 坏 gitlink 名（防御路径，git tree 中 40 hex 非法时） | `vcs_error: invalid gitlink object name <sha1> in tree <sha1>` | [:1956-1957](../../src/code/code_vcs_gitpack.cpp) |
| export 树翻译坏占位（尾部 24 hex 非零） | `vcs_error: export git: invalid gitlink object name <64 hex> in tree <64 hex>` | [:2556-2558](../../src/code/code_vcs_gitpack.cpp) |
| export collect_tree 坏占位 | `vcs_error: export git: invalid gitlink object name for <path>` | [:2858-2859](../../src/code/code_vcs_gitpack.cpp) |
| export 成功（默认/`--worktree`） | `vcs_export_git=ok objects=N refs=R head=<oid40> index=1 worktree=W packed_refs=P stat=real|zero`（字段与顺序不变） | [:145-148](../../src/code/code_vcs_gitpack.h) |
| `--worktree` 遇 symlink（120000，P128 语义不变） | `vcs_error: export git: work tree export supports regular files only: <path> (120000)` | [:2960-2962](../../src/code/code_vcs_gitpack.cpp) |

gitlink 相关错误文本都是**新增的 fail-closed 路径**，只在 mode=160000 的占位损坏时触发；既有错误文本与退出码不变。

### 2.9 兼容性

- **既有输出**：P127/P128/P144 的 `vcs_export_git=ok ...` 字段与顺序不变；`import-git` 成功行不变；错误文本旧的保持，
  新增 gitlink 相关错误（若实现新增）以 `vcs_error:`/`invalid git pack:` 前缀 + exit 1 为准，不逐字冻结。
- **容器/对象**：不新增对象类型、不改 DIRC v2/tree payload 布局，非 gitlink 条目的字节路径不变。
- **构建**：build/build_gen 源仍 46 条；`sources.ps1` 本身不是 `.cpp`，不进清单。
- **门禁**：`gate.ps1` 阶段与输出不变；`tools_check`/help 一致性不受影响（help 行数不变）。

## 3. 使用示例

### 3.0 夹具：含 gitlink 的 git 仓库

`import-git` 只读 `.git/objects/pack`（P126 约定，loose 对象被忽略），所以夹具必须先打包：

```powershell
$root = 'E:\p146scratch'; $repo = Join-Path $root 'gitlink-repo'
git init -q $repo; cd $repo; "one" > a.txt; git add a.txt
# 不需要真的子模块：直接登记一个 160000 index 条目，commit 出带 gitlink 的 tree
git update-index --add --cacheinfo 160000 1111111111111111111111111111111111111111 sub
git commit -qm "with gitlink"
git repack -adq
git ls-files -s
# 160000 1111111111111111111111111111111111111111 0	sub
git fsck --strict        # exit 0：git 自身接受该 gitlink
```

### 3.1 git → `.code`：`vcs import-git`

```powershell
cd E:\p146scratch\gitlink-repo       # git 工作树根；没有 .code 时 import 会在工作树旁创建 .code
$CLI = 'E:\github\iwant\ai\code-package\validation\code_cli.exe'
& $CLI vcs import-git .
# 预期（P146 后）：vcs_import_git=ok objects=3 trees=1 commits=1 tags=0 refs=1 map=<...>\gitlink-repo\.code\import.map
# gitlink 的 sub 条目只保留元数据：不增加 objects/trees 计数、不导入子仓库 commit、不写 import.map
& $CLI vcs rev-parse HEAD              # 父仓库 commit 可解析
```

### 3.2 `.code` → git：`export-git` 保留 `160000` + git 对拍

```powershell
& $CLI vcs export-git out.git
# 预期：vcs_export_git=ok objects=3 refs=1 head=<40 hex> index=1 worktree=0 packed_refs=0 stat=zero
git -C out.git ls-files -s
# 预期含：160000 1111111111111111111111111111111111111111 0	sub
#         100644 <40 hex> 0	a.txt
git -C out.git fsck --strict           # exit 0（tree/index 中的 160000 合法）
```

### 3.3 `--worktree`：普通文件物化、gitlink 跳过

```powershell
& $CLI vcs export-git out-wt.git --worktree
# 预期：... index=1 worktree=1 packed_refs=0 stat=real
Test-Path out-wt.git\a.txt             # True：普通文件被物化
Test-Path out-wt.git\sub               # False：gitlink 不物化（不建目录/空文件）
git -C out-wt.git ls-files -s          # 仍含 160000 ... sub 条目（index 描述 tree，不是工作区）
git -C out-wt.git status --porcelain   # 预期 " D sub"：git 对缺失 gitlink 的呈现（§5.4，不作为验收）
```

### 3.4 `sources.ps1`：日常构建无需改两处

```powershell
powershell -File ai/code-package/validation/build.ps1        # code_cli.exe
powershell -File ai/code-package/validation/build_gen.ps1    # code_cli_gen.exe（生成动作表变体）
# 脚本内部只做两行 dot-source / 参数组装（§2.5）：
#   . (Join-Path $PSScriptRoot 'sources.ps1')
#   $arguments = @($commonFlags) + ... + $sources
# 新增一个 .cpp 时只改 sources.ps1 的清单（数量守卫会检查 46 条），build.ps1/build_gen.ps1 不再各改一份
```

## 4. 验证

### 4.1 官方门禁（Lead 在共享位置回填）

<!-- LEAD: P146 共享位置复跑（2026-12-01，Lead 回填）：
- build.ps1 / build_gen.ps1：46 源 0 error / 0 warning（源清单来自 sources.ps1）
- smoke.ps1：code-cli: pass=623 fail=0（621 + 2 条 P146 断言）
- tools_check.py：tools_check=ok checkers=17 failed=0；help_consistency_check.py：commands=34；help 行数不变
- capability_check.py：capability=ok total=35 supported=35 partial=0 planned=0
- git 对拍：import 前后/export 后 `git ls-files -s` 的 160000 行、`git fsck` exit 0、worktree 跳过路径
- gate.ps1：gate=ok tests=623；diff.ps1：new-vs-new diff=ok steps=224
-->

### 4.2 2 条新增 smoke 断言（621→623）

1. **`vcs ls-files gitlink stage`**（[smoke.ps1:2062](../../ai/code-package/validation/smoke.ps1)）：同一 Check 覆盖两种 oid 宽度——
   真实 git index（20 字节 SHA-1）经 `vcs ls-files --stage` 输出 `vcs_ls_files_line 160000 1111… 0 sub`；
   手工构造的原生 `.code` DIRC v2（32 字节占位 oid = `40hex + 24 个 0`、mode `0160000`、SHA-256 trailer）输出
   `vcs_ls_files_line 160000 1111…0{24} 0 sub`。夹具与索引构造见 [:1988-2023](../../ai/code-package/validation/smoke.ps1)。
2. **`vcs export-git gitlink preserve`**（[smoke.ps1:2063](../../ai/code-package/validation/smoke.ps1)）：
   真实 git 夹具 → `vcs import-git .`（`objects=3 trees=1 commits=1`，不再报 missing object）→
   默认 `export-git out1.git` + `--worktree` 的 `out2.git`；随后 git 交叉验证：
   `git ls-tree -r HEAD` 有 `160000 commit 1111…\tsub`、`git ls-files --stage` 有 `160000 1111… 0\tsub`、
   `git fsck --strict` exit 0；`--worktree` 后 `a.txt` 在、`sub` 不存在，而 out2 的 git index 与
   `vcs ls-files --stage` 仍显示 160000 条目（[:2027-2058](../../ai/code-package/validation/smoke.ps1)）。
3. **无 git 时**：两条 Check 仍计 pass，detail=`git not found (skipped)`（[:1975-1981](../../ai/code-package/validation/smoke.ps1)）；
   全文 `Check '` 静态计数 = **623**（621 + 2）。

`<!-- LEAD: 官方 smoke 复跑确认 pass=623 fail=0 -->`

### 4.3 git 2.45.2 对拍方法（本机 `git version 2.45.2.windows.1`）

```powershell
# A. index/tree 元数据保留（不依赖工作区）
git -C out.git ls-files -s
# 预期含：160000 1111111111111111111111111111111111111111 0	sub（与夹具原值逐字节相同）
git -C out.git fsck --strict              # 预期 exit 0
git -C out.git cat-file -p HEAD^{tree}    # 原始 tree payload：160000 + name + 20B oid
# B. --worktree 跳过 gitlink
Test-Path out-wt.git\sub                  # 预期 False
git -C out-wt.git ls-files -s             # 仍含 160000 条目（与 A 相同）
# C. 已知限制：工作区缺 gitlink 路径时 git 自身把 status 显示为删除，不作验收判据
git -C out-wt.git status --porcelain      # 预期 " D sub"（§5.4）
```

对拍口径：**元数据（tree/index 的 mode+oid）逐字节一致 + `git fsck` 接受**是硬判据；`git status` 干净**不是**
P146 的验收项。无 git CLI 的环境：`vcs` 侧导出不受影响，git 对拍跳过（本机有 git 2.45.2）。

### 4.4 文档轮只读实测（2026-12-01，本文写域内）

| 项 | 实测 | 来源 |
| --- | --- | --- |
| `sources.ps1` | **85 行**：`$sources` 46 条（[:16-63](../../ai/code-package/validation/sources.ps1)）、数量守卫（[:65-69](../../ai/code-package/validation/sources.ps1)）、`$commonFlags`（[:71-77](../../ai/code-package/validation/sources.ps1)）、`$commonIncludes`（[:79-85](../../ai/code-package/validation/sources.ps1)） | 本文只读复核 |
| `build.ps1` / `build_gen.ps1` | **28 / 29 行**；dot-source 分别在 [:9](../../ai/code-package/validation/build.ps1) / [:5](../../ai/code-package/validation/build_gen.ps1)，参数组装 [:19-24](../../ai/code-package/validation/build.ps1) / [:19-25](../../ai/code-package/validation/build_gen.ps1)；源仍 46 条 | 本文只读复核 |
| capability/README | `capability=ok total=35 supported=35 partial=0 planned=0`（note 追加 `; P146 gitlink/sources`，条目 35 不变，`json.load` 通过）；README 计数 `01`–`143`、索引加本文 | 本文档轮实测 |
| smoke/help | smoke **2,068 行 / 623 条 `Check`**（621+2，[:2062-2063](../../ai/code-package/validation/smoke.ps1)）；`vcs help` **82 行**不变（[code_vcs_help.cpp](../../src/code/code_vcs_help.cpp) 仍 111 行）；`help_consistency` 目标 `commands=34` | 全文/表计数 + 本文档轮实测 |
| 实现轮自测（worker 报告，待 Lead 官方门禁复跑） | build/build_gen 各 46 源 **0 error / 0 warning**；`code-cli: pass=623 fail=0`；`diff.ps1 -Old`（P145 exe→P146）`diff=ok steps=224` 无 mismatch；导出仓库 `git ls-files --stage`/`git fsck --strict` 通过，嵌套路径 gitlink 也保留 | `<!-- LEAD: 官方复跑确认 -->` |

### 4.5 待 Lead 回填清单

1. 官方 `build.ps1`/`build_gen.ps1`（46 源 0/0）、`smoke.ps1`（**pass=623 fail=0**）、`help_consistency`（commands=34）、
   `tools_check`（checkers=17）、`capability_check`（35/35/0/0）；`gate.ps1`（gate=ok tests=623）与 `diff.ps1`（new-vs-new steps=224）；
2. git 对拍：`git ls-files -s` 的 `160000` 行、`git fsck` 0 错、`--worktree` 后 gitlink 路径不存在而 index 仍含条目；
3. commit 与 tag（§7 占位）。

## 5. 限制（如实）

1. **gitlink 仅元数据**：父仓库只保存 mode/name/oid，子模块的 commit/文件内容不可读——`vcs cat-file` 无对象可读；
   `vcs checkout` 到含 gitlink 的 tree 会因占位 oid 没有 blob 而失败（实测 `checkout imported/master` 失败，起步轮不修）；
   `--worktree` 不创建子模块目录。P146 不改变「对象不可得」这一本质。
2. **不递归 submodule**：不发现/不导入/不导出嵌套 `.code`/`.git`；`import-git` 只处理父仓库 pack 内的对象，
   gitlink 指向的历史不进入 `.code`；导出也不做递归 checkout。
3. **无 `.gitmodules`**：不读、不写、不校验 `.gitmodules`；没有 URL/分支/路径映射，也没有 `git submodule` 的
   init/update/status 语义。`.gitmodules` 若作为普通文件存在于父仓库，会像普通 blob 一样被导入导出（它只是普通文件）。
4. **`git status` 的呈现不在本轮承诺内**：`--worktree` 跳过 gitlink 后工作区没有该路径，本机 git 2.45.2 实测
   `git status --porcelain` 输出 ` D sub`（若手工建同名空目录则 status 干净，但 P146 不建目录）；因此验收用
   `git ls-files -s`（index 含 `160000` 条目）与 `git fsck`（exit 0），**不用 status 干净**作为判据。
5. **占位编码不是内容地址 → gc 会告警**：`.code` tree 里 mode=160000 的 32 字节 oid 是「SHA-1 左对齐 + 12 个零」占位，
   对象库里没有对应对象；实测 `vcs gc` 打印 `vcs_warn: missing object referenced by the repository: <64 hex>`，
   但 **exit 0、reachable=3 pruned=0**（不丢数据），`vcs verify` 也 ok。占位理论碰撞概率 2^-96，且只在 mode=160000
   的条目上解释（§2.1）；P146 未改 gc/repack 的树遍历以静默跳过占位。
6. **不实现 gitlink 的写侧语义**：`add` 不能把工作区子目录登记成 gitlink（无 `update-index --cacheinfo` 等价命令），
   merge/status/diff 也不对 gitlink 做三态/冲突处理；P146 只覆盖 import 保留 + export 保留 + `ls-files` 显示。
7. **SHA-1 全链路仍缺**：`.code` 原生是 SHA-256 对象库，import/export 全量翻译；gitlink 的往返同样依赖翻译层，
   不具备原生存放 SHA-1 oid 的能力（§6 #3）。
8. **smoke 的 gitlink 两条断言依赖 git CLI**：有 git 时跑真实 git 夹具；无 git 时 skip-as-pass（detail 记
   `git not found (skipped)`）保持 623/623，但该环境不会真正验证 git 侧行为——完整对拍需 git 2.45+（§4.3）。
9. **Windows/PowerShell 构建链**：`sources.ps1` 为 PowerShell 5.1 语法，只被两个构建脚本 dot-source；
   POSIX 分支仍只编译不运行；临时文件/构建产物遵循仓库既有约定（不清理他人文件）。
10. **help 未新增 gitlink 专条**：help 行数/命令集合不变（82 行）；gitlink 语义写在本文与源码契约注释里，
    用户可见帮助未展开（P147 可选）。

## 6. P147 建议

1. **submodule 递归（连续性最高）**：在 P146 元数据基础上做「嵌套仓库发现 + 递归 import/export + `--recurse` 选项」，
   并明确递归深度上限、循环防护与失败原子性；这一步才真正获得子模块文件内容而不只是 gitlink 指针。
2. **`gate.ps1` 的 `-Old` 基线与跨版本差分**：P146 后 build/smoke 产物再次变化，需把「上一轮 exe 归档 + 基线路径约定」
   固化进 gate/diff（例如 `-Old` 默认取 `code_cli_p<轮次>.exe`），否则跨版本差分仍只能人工挑白名单。
3. **SHA-1 全链路**：评估 `.code` 原生 SHA-1 loose/pack 读写或双哈希索引，让 import/export 不再全量翻译；
   gitlink 的 oid 可直接原生存放，映射文件/占位编码可以退役。
4. **`.gitmodules` 只读展示**：`vcs` 增加读取 `.gitmodules` 的查询/校验（路径、URL、分支），为 submodule 递归与
   `git submodule` 语义铺路；本轮只确保它不被特殊对待。
5. **gitlink 写侧与工作区语义**：`update-index --cacheinfo` 等价入口、gitlink 的 status/diff 三态、merge 冲突处理、
   `--worktree` 对 gitlink 目录的占位策略（空目录/不建）需要单独设计。
6. **smoke 的 git 依赖策略**：若 P147 加入真实 git 夹具，需明确「无 git 时 skipped 但仍计数」的稳定口径，
   避免 smoke 计数随环境漂移（P144/P146 均把 git 对拍放 Lead 门禁，不进 smoke 计数）。

## 7. 版本

| 项 | 值 |
| --- | --- |
| 轮次 | **P146**（gitlink `160000` 识别/导出保留 + `--worktree` 跳过不物化；`sources.ps1` 单份 46 源清单；build 源数不变；smoke 621→623；help/capability 条目数不变） |
| 实现提交 | `<!-- LEAD: 回填 commit（一行英文 ≤72 字符） -->` |
| tag | `<!-- LEAD: code-package-p146（是否推送由 Lead/用户决定） -->` |
| 实现（写域外） | [code_vcs_gitpack.cpp](../../src/code/code_vcs_gitpack.cpp) / [code_vcs_gitpack.h](../../src/code/code_vcs_gitpack.h)（gitlink 识别/保留/跳过）；[build.ps1](../../ai/code-package/validation/build.ps1) / [build_gen.ps1](../../ai/code-package/validation/build_gen.ps1)（dot-source）；新增 [sources.ps1](../../ai/code-package/validation/sources.ps1)；[smoke.ps1](../../ai/code-package/validation/smoke.ps1)（+2 → 623） |
| 修改（本文写域） | [capability.json](../../ai/code-package/validation/capability.json)：`vcs-object-store` note 追加 `; P146 gitlink/sources`（条目 **35 不变**）；[README.md](README.md)：索引加本文、计数 `01`–`143`；新增本文 |
| 门禁目标 | `<!-- LEAD: 回填实测 -->` build 46 源 0/0；smoke **623/623**；help 行数不变；capability 35/35/0/0；git ls-files/fsck 对拍；doc_links 0 broken |
| 版本占位 | `<!-- LEAD: commit/tag；gitlink 成功/失败文本最终版；build 0/0 实测 -->` |
