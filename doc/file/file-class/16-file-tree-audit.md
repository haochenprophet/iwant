# 16 File Tree 审计报告（10 轮战役）

> 适用版本：2026-12-31。对象：`src/file` 新增的 `CfileTree` 文件树子系统与 `tree`/`ftree` CLI。
> 证据来源：本仓库实际编译运行的门禁（Linux/POSIX 实测）、`ai/file-class/PROGRESS.md` 逐轮记录、`doc/file/file-class/11-implementation-log.md`、`15-file-tree.md`。
> 环境：Linux x86_64（g++ 15，LP64），`/tmp` 为本地文件系统；Windows 分支仅做源码审查 + 最小 Win32 stub 语法检查，未在真实 Windows/MSVC 上运行（见 §10）。
> R9 最终复跑（根错误统一 root 失败后的源）：normal/ASan/`_GLIBCXX_DEBUG` 均 `333/225`，fuzz `170/0`（ASan/debug quick 各 `76/0`），legacy `63/0`，Win32 syntax `2/0`；bench 见 §7。

## 1. 结论摘要

- 交付：`CfileTree`（`src/file/fileTree.h` 299 行 / `fileTree.cpp` 4,476 行）基于 `src/tree` 的 `Ctree`/`tree_node`/`tree_payload`/`Ctree_algo`/`Ctree_generic` 实现；新增 `ftree` 动作（73 条动作全表，枚举 74 含 `none`）；`tree` 保持旧无选项输出契约并增加 File Tree 选项。
- 能力：任意目录构建（默认不跟随链接）、lstat/readlink/stat 全属性、确定性排序、隐藏过滤、限额与截断、错误收集、遍历/查询/LCA/距离/快照哈希/差异/漂移校验、`ftree` 查询与 `mkdir/touch/remove/rename/chmod/times` 管理操作。
- 安全：POSIX 管理操作改为 `openat(O_NOFOLLOW)` 逐段解析 + `*at`（含 Linux `renameat2(RENAME_NOREPLACE)`）；路径封闭（拒绝绝对路径/`..`/根/符号链接中间件）；递归删除不跟随链接；fd 耗尽显式报错；根节点任何读取/follow 错误按 root 失败。
- 验证：R9 最终源复跑 `TREE_FILE_API 333/0`、`TREE_FILE_CHECK 225/0`（normal、ASan/UBSan、`_GLIBCXX_DEBUG`）、`TREE_FILE_FUZZ 170/0`（ASan/debug quick 76/0）、`FILE_LEGACY 63/0`、`FILE_WIN_SYNTAX 2/0`；20k 文件/200 目录/500 层基准见 §7；仓库静态门禁与 `src/tree` 全量回归在 R8 全绿（§4）。
- 在已覆盖的范围内未发现未关闭缺陷；残留限制（Windows 未实机、TOCTOU 极小窗口、root 元数据入快照、非 UTF-8 名称等）在 §10 明确列出，不隐藏。

## 2. 交付物与架构

| 文件 | 行数 | 角色 |
| --- | ---: | --- |
| `src/file/fileTree.h` | 299 | `n_fileTree`：`FileTreeKind/Options/Meta/Error/Stats/Query/Change`、`CfileTree : public Object`（worker，无 `deal_cmd`） |
| `src/file/fileTree.cpp` | 4,476 | 平台采集、迭代建树、遍历/哈希/diff/check、管理操作、渲染与 CLI（`run_tree_cli`/`run_ftree_cli`） |
| `src/file/file_action.h/.i` | — | `ftree` 动作（枚举 74 = none + 73；表 73 行 + 锚点；`FILE_TREE_HELP`/`FILE_FTREE_HELP`） |
| `src/file/file.cpp` | 1,313 | `tree`/`ftree` 分发（`file.cpp:863-876`），树错误不再走统一失败前缀 |
| `ai/file-class/validation/` | — | `file_tree_check.py`、`file_win_syntax_check.py`、`file_tree_bench.py`、`file_tree_fuzz.py`、`file_legacy_check.py`、`tree_main.cpp` + 桩 |
| `doc/file/file-class/15-file-tree.md` | — | 设计/API/CLI/验证/限制 |
| `doc/file/file-class/16-file-tree-audit.md` | — | 本报告 |

关键实现位置（`src/file/fileTree.cpp`）：`build` :1420、`refresh_stats` :1689、`find` :1780、`snapshot_hash` :1845、`diff` :1868、`check` :1940、`to_json` :2469、`make_directory` :2990、`touch_file` :3121、`remove_path` :3255、`rename_path` :3317、`chmod_path` :3469、`set_times_path` :3589、`run_tree_cli` :4027、`run_ftree_cli` :4073。

**tree 包复用**：节点容器 `Ctree`；节点 `tree_node`（`type`=kind、`property`=mode、`value`=regular size）；自定义元数据通过自有 `tree_payload`（tag `filetree.meta.v1`，`ops.clone` 深拷贝）；`Ctree_algo`（preorder/height/LCA/distance/has_cycle）；`Ctree_generic`（自定义 `tree_traits` 的 `content_hash`/`equal` 实现快照哈希与相等）。未修改 `src/tree`。

## 3. 十轮战役记录

| 轮 | 主题 | 主要结果 | 提交 |
| --- | --- | --- | --- |
| R1 | 架构/核心 | `CfileTree` + `tree` 选项 + `ftree` + tree 集成 + 验证壳/文档/快照链 | `64707c58` |
| R2 | 语义与安全 | 根 label `.`、快照路径无关、`--`、POSIX fd-safe 操作（openat/*at/renameat2）、漂移/限额/根链接/稀疏/深链测试 | `80859c76` |
| R3 | 深度审计 | `check` 不变量、Windows reparse/follow/动态缓冲、Win32 stub 语法门禁、边界/锁目录/跨目录 rename 等测试 | `ec3138e8` |
| R4 | 性能/规模 | `check`/`refresh_stats`/`find`/LCA 复杂度修复（2k check 781.5→3.5ms）；`file_tree_bench.py` | `56291874` |
| R5 | fuzz/资源边界 | 模型差分操作 + 随机 CLI 参数 fuzz（170/0）；损坏树 8 类检出；不可读 root 失败；宽限/深限/EMFILE | `0c7b13df` |
| R6 | 构建依赖/旧命令回归 | 51 个 Makefile 补 `../tree/*.cpp`；旧 CLI POSIX 回归 63/0；cppcheck 0（`BuildFrame` 改名） | `f79d1c9d` |
| R7 | 数据/工具链 | HELP 导出修复（读 `file_action.h`）；73 条 `actions.json`；`cli-action-table.md`/`commands.*` 同步 C-054；文档计数对齐 | `42bd14a2` |
| R8 | 全仓库门禁 | file/repo 静态全绿；tree 包 12 项全量回归全绿；根节点任意错误统一 root 失败 | `d20d4d7b` |
| R9 | 最终验证/审计 | 最终源 normal/ASan/debug 复跑、fuzz、legacy、win syntax、20k 基准、本报告 | `977af5bd` |
| R10 | 收尾 | 远端核对、目标关闭、最终索引 | 本收尾提交 |

## 4. 验证矩阵

### 4.1 file-tree 门禁（R9 最终源）

| 门禁 | 命令 | 结果 |
| --- | --- | --- |
| API + CLI + Python 差分（normal） | `file_tree_check.py` | `TREE_FILE_API 333/0`；`TREE_FILE_CHECK 225/0` |
| ASan/UBSan | `file_tree_check.py --asan` | `333/0` + `225/0` |
| `_GLIBCXX_DEBUG` | `file_tree_check.py --debug` | `333/0` + `225/0` |
| 模型差分 + 随机 CLI fuzz | `file_tree_fuzz.py` | `170/0`（seed 20261230，ops=40，args=80）；quick 76/0；ASan/debug quick 76/0 |
| 旧 file 命令 POSIX 回归 | `file_legacy_check.py` | `63/0` |
| Windows 分支语法 | `file_win_syntax_check.py` | `2/0`（`file.cpp` + `fileTree.cpp`，Win32 stub） |
| 严格编译 | `g++ -fsyntax-only -Wall -Wextra -Werror -Wpedantic -Wconversion -Wsign-conversion -Wshadow` | 0 警告 |
| cppcheck | `--enable=warning,performance,portability` | `fileTree.cpp` 0 findings |
| 性能基准 | `file_tree_bench.py` | 见 §7 |

### 4.2 仓库静态（R8/R9）

`codebase-map=ok`（103 包 / 7,399 文件 / 263,786 行 / 2,846 类 / 456 动作行 / 256 文档）；`vs_project_sync=ok`（主工程 7,651 项 / 7,494 src；file 工程 783 项 / 19 src_file，含 61 个 tree 文件）；`portability64=pass`（errors=0，1 warning 在非 file 的 `src/uri`）；`keyword_matrix=pass`（22 语言 / 662 类）；`file_action_check` 74/73/73 errors=0；`action_table_style` tables=15 errors=0；`command_catalog` errors=0；`kb_check` errors=0；`tree_matrix=ok`；`objective_check=ok`（704/20）。

### 4.3 `src/tree` 全量回归（R8，未改 tree 源）

`TREE_ALGO 68077/0`（real_headers=29）、`actions_check 33/35`、`TREE_CLI 393/0`、`hardening_check ok`、`tree_demo 88/189`、`TREE_PAYLOAD 710/0`、`TREE_GENERIC 925/0`、`TREE_EXAMPLE 28/0`、`TREE_ROBUSTNESS 692/0`、`TREE_FUZZ normal 28260/0 + ASan 7644/0`、`TREE_PAYLOAD_FUZZ normal 95520/0`、`TREE_BENCH 219/0`（n=50k，2247ms）。

## 5. 缺陷与加固台账

| # | 问题 | 根因/修复 | 轮次与证据 |
| --- | --- | --- | --- |
| D1 | `dir`、`dir/`、`dir/.`、`.` 快照哈希不同 | 根 label 取决于拼写且隐藏位按 `.` 设置；根 label 归一 `.`、根隐藏位清零、快照跳过根 label，只比非根 name + 元数据 | R2；API `drift: hash path independent`、CLI `r2: hash path independent` |
| D2 | `--` 文档声称支持但被当未知选项 | `parse_cli` 增加 `end_options`，`--` 后全部作位置参数 | R2；CLI `r2: --` 用例 |
| D3 | `--follow` 悬空根链接返回 0/空树 | 根 follow 失败/任何根读取错误统一 root 失败（`build` -1） | R2/R8；`rootlink: dangling follow fails`、`err: unreadable root fails` |
| D4 | 管理操作路径解析 TOCTOU、可能经符号链接中间件 | POSIX 改 `open(root)` + `openat(O_NOFOLLOW|O_DIRECTORY)` 逐段 + `mkdirat/fstatat/fchmod/utimensat/unlinkat/renameat2(RENAME_NOREPLACE)`；递归删除 fd 遍历不跟随 | R2；`ops: symlink dir rejected`、`escape` fuzz 用例 |
| D5 | `check()` O(n²)（每节点 `Ctree::contains` + 扫父节点子表） | 改用 `owned_nodes` 查找；子→父/前序/owned 计数保证完整性；最大深度用 `height()-1`；`find` 按需取深度 | R4；2k check 781.5→3.5ms、20k check 50.4ms |
| D6 | 不可读 root 表现为“空树成功 + stderr 错误” | root opendir 失败即 root 失败；子目录保持 per-entry 错误 | R5；`err: unreadable root tree fails` |
| D7 | 损坏树 `check` 漏检 value/根 label/重复边/不可达 owned | 增加 value/size、根 label、owned 计数与 child 边/前序可达性校验 | R3/R5；`corrupt: detects value mismatch/extra root/duplicate edge/unreachable owned node` |
| D8 | Windows 分支 reparse/follow 判定不可靠、固定 1024 缓冲 | 打开前读原始属性判定 reparse/followed；`GetFinalPathNameByHandleA` 动态扩容至 32 KiB | R3；Win32 stub 语法门禁 2/0 |
| D9 | 旧命令可能被 file/树改动回归 | `smoke.ps1`/`security.ps1` 断言移植为 POSIX 回归（63 项） | R6；`FILE_LEGACY 63/0` |
| D10 | 动作数据 `actions.json` 停在 43 条且 help 全空 | `kb_check.py actions`/`gen_cli_tables.py` 从 `file_action.h` 读 HELP（AT-14），行号取 `.i`；重导出 73 条 | R7；`actions.json count=73 help_none=0` |
| D11 | `commands.*` 的 C-054 `tree` 行仍为旧选项 | `command_catalog.py all` 重生成；保留 CRLF | R7；`commands.json` diff 仅 C-054 |
| D12 | 52 个 file 相关 Makefile 无 `../tree/*.cpp`，链接会缺符号 | file 自身 + 50 个含 `../file/*.cpp` 的 Makefile 追加 tree；tree 自身跳过；保持各文件原始 EOL | R6；`updated 51 makefiles`，hygiene errors=0 |
| D13 | 局部 `Frame` 与 `tree_map.h` 内部 `Frame` 同名引发 cppcheck 误报 | 改名 `BuildFrame` | R6；cppcheck 0 findings |
| D14 | 旧 `truncate LLONG_MAX` 在 Linux 可建稀疏大文件、Windows NTFS 拒绝 | 旧行为，不改；POSIX 回归改测 `>LLONG_MAX` 拒绝，Windows `security.ps1` 继续覆盖 LLONG_MAX | R6；记录于 §10 |

## 6. 安全与边界模型

- **路径封闭**：所有管理操作接受相对 root 路径；拒绝空/绝对路径/`./`/`..`/根/`.`/`..` 组件/超长组件（>255）和总长（>4096）；POSIX 逐段 `openat(O_NOFOLLOW)` 拒绝中间符号链接；最终目标按 `fstatat(AT_SYMLINK_NOFOLLOW)` 判定，拒绝对符号链接/特殊文件做写类操作。
- **不跟随链接**：默认 lstat；`--follow` 时按 `(dev,ino)`（Windows 卷+文件 ID）做环检测，标记 cycle 不展开；递归删除始终不跟随链接；根 follow 失败为 root 失败。
- **覆盖保护**：`rename` 拒绝目标已存在（Linux `renameat2(RENAME_NOREPLACE)`；`fstatat` 回退在无 RENAME_NOREPLACE 文件系统上仍有极小竞态）；`remove` 非空目录需 `--recursive`；`remove` 拒绝 root；`mkdir` 已存在为错误（`--parents` 幂等）。
- **资源边界**：`max_depth`（默认无限，硬上限 4096；0=仅根）；`max_entries`（默认 1,000,000，硬上限 2,000,000）；宽目录 `--limit 50` 严格 50 节点；80 层树在 `RLIMIT_NOFILE=48` 下递归删除返回明确 EMFILE，不崩溃；`--depth 10` 不标 truncated。
- **错误模型**：root 读取/opendir/follow 错误 → build -1；子项 lstat/readlink/follow/opendir 错误 → 节点 `error` 标志 + `errors()`，不中断遍历；`check` 报 build errors/truncated/损坏；`ftree check` 失败退出 1；`--live` 重建比对。
- **输出**：`tree`/`ftree` 数据走 stdout、诊断走 stderr（`silent` 抑制）；JSON 正确转义控制字符/引号/反斜杠，非 UTF-8 字节转 `\u00XX`；行文本中换行名会拆行（JSON 无歧义，见 §10）。
- **TOCTOU 残留**：路径预检查（`relative_path`/`resolve_parent`）在 fd 解析前为快速失败；POSIX 实际操作为 fd 相对；`chmod` 对无法打开条目回退 `fchmodat` 仍有极小窗口；Windows 仍为路径 API。

## 7. 性能

A/B（2,000 文件 / 20 目录 / 120 层，`-O2`，同 fixture、同 `tree_main`，R3 基线 vs R4）：API `check` **781.5 → 3.5ms**（~223×）；CLI `ftree check` **807.7 → 24.2ms**（~33×）；120 层 check **2.1 → 0.2ms**；其他 build/hash/find/json 基本持平。

全量（20,000 文件 / 200 目录 / 500 层，`-O2`；R9 最终源实测；括号为 R4 同机较早一次）：

| 指标 | API | 指标 | API |
| --- | ---: | --- | ---: |
| build | 852.4 ms（667.4） | hash | 16.1 ms（15.5） |
| find (`*.dat`) | 6.6 ms（6.7） | copy | 58.1 ms（51.0） |
| check | 53.6 ms（50.4） | render_tree | 4.5 ms（3.9） |
| to_json（18.0 MB JSON） | 315.1 ms（254.4） | render_stats | 17.1 ms（14.4） |
| 深链 500 build | 64.8 ms（61.8） | 深链 500 check | 0.9 ms（1.0） |
| 深链 500 to_json | 76.6 ms（79.7） | CLI（含进程+建树） | 0.63–1.22 s |

说明：两次差异主要来自机器负载（R9 同时有 ASan/debug 编译/测试缓存压力）；`find`/`check` 为 R4 优化后；`check` 基线外推 20k 约 80s。基准脚本为 `ai/file-class/validation/file_tree_bench.py`（`--quick` 2k；默认 20k；`--json-out` 可存机器可读结果）。

## 8. 兼容性

- `file tree [dir]` 无选项输出保持旧形状（根路径行、两空格缩进、目录 `/`、链接 `@`，退出码=后代数，旧值不变）；新增选项/树语义见 `12-cli-reference.md`、`15-file-tree.md`。
- `tree` 错误从统一 `Error:command failed` 改为独立 stderr 诊断；旧命令均经 `file_legacy_check.py` 63 项回归。
- 73 条动作全表（43 旧 + 30 新）；`ftree` 与 `tree` 同表；`file_action_check` 74/73/73；`data/actions.json` 73 条、HELP 非空；`commands.*` C-054 同步。
- 构建：`src/file/Makefile` + 50 个相关包 Makefile 已含 `../tree/*.cpp`；VS file 工程含 61 个 tree 文件；`build.ps1` 源列表含 `fileTree.cpp` 与 tree。

## 9. 复现

```bash
# 主验证（Linux；normal / ASan / debug）
python3 ai/file-class/validation/file_tree_check.py
python3 ai/file-class/validation/file_tree_check.py --asan
python3 ai/file-class/validation/file_tree_check.py --debug
# fuzz / 旧命令回归 / Windows 分支语法 / 基准
python3 ai/file-class/validation/file_tree_fuzz.py
python3 ai/file-class/validation/file_tree_fuzz.py --quick --asan
python3 ai/file-class/validation/file_legacy_check.py
python3 ai/file-class/validation/file_win_syntax_check.py
python3 ai/file-class/validation/file_tree_bench.py
# 数据/工具/仓库门禁
python3 ai/file-class/tools/file_action_check.py
python3 ai/file-class/tools/action_table_style.py
python3 ai/file-class/tools/command_catalog.py check
python3 ai/file-class/tools/kb_check.py check
python3 ai/tools/codebase_survey.py --check
python3 ai/tools/vs_project_sync.py --check
python3 ai/tools/portability64_audit.py --check
python3 ai/tools/check_hygiene.py
python3 ai/tree-class/tools/tree_matrix.py --check
python3 ai/tree-class/tools/objective_check.py
```

## 10. 残留限制（明确保留，不静默“修复”）

1. **Windows 未实机**：Win32 分支经源码审查 + stub 语法门禁（`file.cpp`/`fileTree.cpp`），但未在真实 MSVC/Windows 运行；ANSI API 对 `\\?\` 长路径/非 ACP 字符的限制沿用仓库既有约定（会报错）。
2. **TOCTOU**：POSIX 管理操作已收敛到 fd/系统调用层；`chmod` 不可打开条目的 `fchmodat` 回退、`rename` 无 `RENAME_NOREPLACE` 时的 `fstatat` 回退、路径预检查与 fd 打开之间仍存在极小竞态；Windows 路径实现窗口更大。
3. **快照范围**：`snapshot_hash` 比较非根 name + 全部元数据（含根 size/mtime/dev/ino），不是纯内容哈希；同样内容但 root 目录 mtime 变化会导致哈希变化；根 label/hidden 已路径无关。
4. **删除非原子**：递归删除中途失败会留下部分删除状态（显式报错并重建树；不提供回滚）；EMFILE 时亦然。
5. **fd 深度**：递归删除每层持有一个目录 fd，极深目录受 `RLIMIT_NOFILE` 限制（已测 250 层；48 fd 限制下报错而非崩溃）。
6. **名称/输出**：非 UTF-8 名称 JSON 转义 `\u00XX`（字节非 Unicode 码点）；含换行的名称在 `tree`/`ftree` 行文本中会拆行（JSON 安全）；`glob` 仅支持 `*`/`?`，无字符类/转义；`ftree find` 空 pattern 匹配全部非根节点。
7. **树序列化**：`FileTreeMeta` 的 `tree_payload` 未实现 `to_text/from_text`，`tree-codec`/`tree-db` 不能直接持久化文件树（当前仅内存树 + JSON 渲染）。
8. **旧命令边界**：`truncate LLONG_MAX` 在 Linux 稀疏文件可成功、Windows NTFS 拒绝（旧行为，未改）；旧命令结果值作退出码等历史语义保持兼容。
9. **`tree` 退出码**：无选项仍按后代数退出（>255 由 shell 截断为 8 位），是 R1 保留的旧契约。

## 11. 结论

`CfileTree` 在覆盖范围内完成了“任意目录建树 + 属性/遍历/查询/快照/管理操作 + 安全边界 + CLI 兼容”的目标；10 轮中修复了路径相关哈希、`--`、TOCTOU、O(n²) 审计、不可读 root 假成功、损坏树漏检、Windows reparse、Makefile 依赖与动作 HELP 导出等实质问题，并以 normal/ASan/debug/fuzz/legacy/Win32-syntax/benchmark/全仓库门禁交叉验证。残留项均为明确的平台/契约限制（§10），无已知未关闭的功能缺陷。
