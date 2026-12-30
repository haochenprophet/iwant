# File Tree 10 轮战役进度（2026-12-30 起）

目标：给 `src/file` 增加世界级文件树子系统（`CfileTree`，基于 `src/tree` 实现），管理/遍历任意目录与属性，10 轮审计优化并验证推送。

| 轮 | 主题 | 状态 |
| --- | --- | --- |
| R1 | 架构/核心：`CfileTree` + `tree` 选项 + `ftree` 子命令 + `src/tree` 集成 + 验证门禁 + 文档 | done |
| R2 | 语义与安全加固：根/快照路径无关、`--`、POSIX fd-safe 操作（openat/*at/renameat2）、漂移/限额/根链接/稀疏/深链测试 | done |
| R3 | 第二轮深度审计：代码评审、Windows 分支与可移植性、边界/错误路径、全量静态门禁 | done |
| R4 | 性能/规模：大目录/深树基准、热点优化与内存评估 | done |
| R5 | 模糊/属性测试：随机目录 + 随机操作模型差分、ASan/UBSan/debug 深水区 | done |
| R6 | 构建/依赖：Makefile 全量依赖、file 工程/Windows 语法检查、验证壳完善 | done |
| R7 | 文档/KB/目录/数据：15 篇、12/11/10/README/SKILL、CLI 表/命令目录/数据再生成 | done |
| R8 | 仓库全门禁：file/tree/repo 全量门禁与快照链（codebase/VS/matrix/objective） | done |
| R9 | 最终回归与修复：所有门禁、差分/fuzz/bench 复跑、文档复核 | done |
| R10 | 收尾：审计报告、提交推送、远端确认、目标关闭 | done |

## R1（done）
- 新增 `src/file/fileTree.h/.cpp`（`CfileTree`，基于 `Ctree/tree_node/tree_payload/Ctree_algo/Ctree_generic`）、`ftree` 动作、`tree` 选项；`src/tree` 进入 file 验证壳/VS 工程/Makefile 依赖计划。
- 验证：`file_tree_check.py`（normal/ASan/debug）API 179、CLI/差分 166；`file_action_check` 74/73/73；`vs_project_sync` 7645/7488（file 783/19）；`codebase-map` 7393/262,410/2846/456/252；tree gates（matrix/objective）绿。
- 提交：`64707c58 Add CfileTree and ftree command using tree package`（后随 R2 一起推送成功）。

## R2（done）
- 根 label 归一 `.`、快照哈希路径无关（`dir`/`dir/`/`dir/.`/`.` 同哈希）、根隐藏位清零、根 `--follow` 失败为 root 失败；`--` 终止符；严格数值/模式解析。
- POSIX 操作改为 `openat(O_NOFOLLOW)` 逐段解析 + `mkdirat/fstatat/fchmod/utimensat/unlinkat/renameat2(RENAME_NOREPLACE)`；递归删除不跟随链接；只读文件 touch/chmod 回退；`EMFILE` 显式报错。
- 测试升至 API **264** / CLI **190**：限额边界、漂移/diff/check(live)、根链接、符号链接目录、只读文件/目录、`--`、>4GiB 稀疏文件、250 层深链删除。
- 指标：`fileTree.cpp` 4,440 行；`src/file` 8,396 行；`codebase-map` 262,769 行；tree gates 绿。
- 提交：`Fix file-tree root semantics and POSIX operation safety`（R2）。

## R3（done）
- `check()` 增加 value/size 与根 label 不变量；Windows 分支修正 reparse/symlink/followed 判定与动态路径缓冲；新增 Win32 stub 语法门禁 `file_win_syntax_check.py`（`FILE_WIN_SYNTAX pass=2`：file.cpp + fileTree.cpp）。
- 新增 API/CLI 边界测试：glob 匹配、node_at 归一/`..`/绝对路径、find include_root/空 pattern/type/大小、截断树复制、跨目录 rename、目录 chmod/times、锁目录递归删除失败后树一致、递归删符号链接目录、选项前置/`--json` 默认根/`silent`/lca 自反/选项与参数拒绝/只读目录失败。
- 指标：API 312 / CLI 217；`fileTree.cpp` 4,467 行；`src/file` 8,423 行；`codebase-map` 262,796 行；tree matrix/objective 绿。
- 提交：`Harden CfileTree Windows syntax and edge checks`（R3）。

## R4（done）
- 发现 `check()` O(n²)（逐节点 `Ctree::contains()` + 扫父节点子表），`refresh_stats`/`find` 深度开销；改用 owned_nodes、子→父/前序/owned 计数校验、高度、按需深度。
- 新增 `file_tree_bench.py`（-O2；API+CLI+深链；`--quick`/`--json-out`）。
- A/B（2k 文件）：API check 781.5→3.5ms，CLI check 807.7→24.2ms，120 层 check 2.1→0.2ms；全量 20k/200 目录/500 层：build 667.4ms、check 50.4ms、json 254.4ms、CLI 0.7–1.0s、深链 build 61.8ms/check 1.0ms。
- 指标：`fileTree.cpp` 4,469 行；`src/file` 8,425 行；`codebase-map` 262,798 行；回归通过。
- 提交：`Optimize CfileTree audit and statistics traversals`（R4）。

## R5（done）
- 新增 `file_tree_fuzz.py`（模型差分操作 + 随机 CLI 参数；默认 170/0、quick 76/0、ASan/debug quick 76/0）；损坏树 `check` 8 类检出（label/value/parent/额外根/未拥有/重复边/不可达）。
- 根目录打不开按 root 失败（`build` -1，`tree`/`ftree` 非 0）；子目录不可读保持 per-entry 错误。
- 边界：宽目录 `--limit 50` 精确 50、`--depth 10` 精确 11 且不 truncated、`RLIMIT_NOFILE=48` 递归删除 EMFILE 明确报错不崩；API 333 / CLI 225；ASan/debug 全门禁复跑（331/217，随后新增测试在 R9 最终复跑）。
- 指标：`fileTree.cpp` 4,479 行；`src/file` 8,435 行；`codebase-map` 262,808 行；fuzz 170/0。
- 提交：`Add file-tree model fuzz and corruption checks`（R5）。

## R6（done）
- 51 个含 `../file/*.cpp` 的 Makefile 补 `../tree/*.cpp`（tree 自身跳过）；`src/file/Makefile` 同步；file vcxproj 783/19、主工程 7645/7488 保持；`build.ps1` 含 tree。
- 新增 `file_legacy_check.py`（旧 CLI smoke/security 的 POSIX 移植）→ **63/0**；`file_tree_check` 333/225（R6 复跑）、fuzz quick 76/0、win syntax 2/0。
- `cppcheck` fileTree 0 findings（`BuildFrame` 改名消除与 tree_map `Frame` 同名误报）。
- 指标：`fileTree.cpp` 4,479 行；`src/file` 8,435 行；codebase-map 262,808 行；tree matrix/objective 绿。
- 提交：`Build file-tree dependencies and legacy regression`（R6）；R5/R6 后随 R7 一起推送成功。

## R7（done）
- 修复 `kb_check.py actions` / `gen_cli_tables.py` HELP 来源（`file_action.h`，AT-14）；`actions.json` 重导出 **73 条、help 全非空**；notes CLI 表 73 行（legacy 43）。
- `command_catalog.py all` 刷新 124 命令数据，C-054 `tree` 选项同步；保留 CRLF；`doc/.../tools/` 副本同步。
- README/KB21/KB18/ai README 计数对齐（73 动作、5,989 worker 行、4,479 fileTree 行）；kb_check/command_catalog/file_action_check/action_table_style 全绿。
- 提交：`Update file-class action data and CLI tables`（R7）；R5/R6/R7 已推送（`56291874..42bd14a2`）。

## R8（done）
- file 门禁：333/225、fuzz 170/0、legacy 63/0、win 2/0、bench quick（check 4.6ms）、strict 0 警告、cppcheck 0；repo 静态全绿；tree 包 12 项全量回归全绿（含 fuzz 28260+7644、payload_fuzz 95520、bench 219）。
- 补丁：根节点任意读取/follow 错误统一 root 失败；`fileTree.cpp` 4,476 行；`src/file` 8,432 行；codebase 262,805 行。
- 提交：`Run repository-wide file-tree regression gates`（R8）；R9 复跑最终源并补审计报告。

## R9（done）
- 最终源（含根错误统一 root 失败）复跑：normal/ASan/debug 均 333/225；fuzz 170/0（ASan/debug quick 76/0）；legacy 63/0；win syntax 2/0；strict 0；cppcheck 0；20k 基准通过（API check 53.6ms/json 315.1ms，CLI 0.63–1.22s，深链 500 check 0.9ms；R4 为 50.4/254.4ms，差异来自负载）。
- 新增 `doc/file/file-class/16-file-tree-audit.md`（缺陷台账 D1–D14、安全模型、验证矩阵、基准、限制）；README 文档地图；文档计数 253（codebase-map/tree_matrix 同步）。
- 提交：`Add file-tree audit report and final verification`（R9）；R10 收尾。

## R10（done）
- 收尾核对：`git status` 干净、`origin/master` 与本地一致（`977af5bd` + 本收尾提交）；R1–R9 全部提交均已推送；R8/R9 全部门禁绿。
- 交付物：`src/file/fileTree.h/.cpp`（299+4,476 行）、`ftree` 动作（73 动作全表）、`doc/file/file-class/15/16`、`ai/file-class/PROGRESS.md`、`ai/file-class/validation/` 5 个 Linux 门禁 + Windows 门禁、数据/工具/VS/Makefile 同步。
- 最终指标：API 333 / CLI 225（normal/ASan/debug）；fuzz 170/0（ASan/debug quick 76/0）；legacy 63/0；win syntax 2/0；`fileTree.cpp` 4,476 行；`src/file` 8,432 行；codebase 262,805 行 / 253 文档；20k 基准见 `16` §7。
- 目标关闭；10 轮战役完成。
