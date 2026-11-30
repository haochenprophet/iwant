# 104 P107：`src/code` 全量代码评估与重构策略

> **轮次**：P107（审计 + 策略轮；代码实现由 P107 实现轮/子智能体执行，本文只给口径与排程）。
> **任务**：用户明确要求「code 文件夹里代码全部评估进行修改和开发」；本文先做全量只读评估，
> 再给可执行的修改/开发策略（含重构、合并、删除空壳类的收益与风险）。
> **写域**：严格只新增本文；不改 `src/`、不改其它 doc/SQL/工具、不 git。
> **证据**：2026-12-01 00:20–00:45（Asia/Shanghai）本机只读实测，Windows + Python 3.12；
> 门禁基线为实测（§0 第 8 条）。运行 `smoke.ps1`/`tools_check.py` 只重建 gitignored 的
> `code_cli_gen.exe`/`gen_table/` 构建产物，未改任何源文件与文档。
> **快照**：本文为 **00:45 快照**；00:47 起 P107 实现轮已并行改动 `src/code/code_vcs.*`
> （1,221→2,488 行等，见 §1.5），实现轮数字以重测为准。

---

## 0. 结论摘要（先看这一段）

1. **规模**：`src/code/` 共 **168 个文件、13,041 行** = 83 `.cpp` + 83 `.h` + `code_action.i` + `Makefile`
   （无子目录）。按行数：真实实现 **9,684 行（74.2%）**、动作表宿主 83 行、动作表/构建 74 行、
   空壳 **3,200 行（24.5%）**。
2. **类**：全包 **83 个类** = **18 个有逻辑的真实类**（`Ccode` + 15 个引擎 + `Ccode_tree` + `Ccode_vcs`）
   + **1 个动作表宿主**（`Ccode_action`，只有枚举有用）+ **64 个空壳类**
   （`Ccode_<verb>`，每个只有 `my_init` 设 `name/alias`）。
3. **空壳是机械复制**：64 个壳的 `.cpp` 为同一模板 **31 行**、`.h` **19 行**；
   类名/define 归一化后 63 个哈希同构，唯一差异是 `code_class.cpp` 的 `char* argv[]` 少一个空格。
   **壳类在自身 `.cpp/.h` 之外零引用**（全 `src/` 类名扫描 0 命中），没有任何 `Ccode_xxx` 实例化、
   注册或 action 行。
4. **门禁编译面**：`ai/code-package/validation/build.ps1` 与 `build_gen.ps1` 只编译 **18 个 code 源文件**
   （`code.cpp` + 17 个引擎 worker），**不编译 64 个壳**；64 个壳只被
   旧 Windows 工程（`winIwant/winIwant/winIwant.vcxproj` 与 `winIwant-vs2022.vcxproj` 各 **132 条**
   `code_*` 条目、`winIwant/file/file/file.vcxproj` **64 条**壳 `.cpp`）、
   根 `src/Makefile` 通配 `code/*.cpp`（[src/Makefile:6](../../src/Makefile)）和
   `all/all_h_include.h`（[all_h_include.h:211-277](../../src/all/all_h_include.h)）收录，
   即**壳只保“名字册”，不参与 code 包门禁构建/回归**（仅随全仓库旧 Windows 工程/Linux 全量构建一起编译）。
5. **git 52 命令对接**（口径 = [103-p106-git-vcs-map.md](103-p106-git-vcs-map.md) §2.3/§2.4/§9.2）：
   **5 条已实现**（init/hash-object/cat-file/rev-parse/status，P106 R1）；**19 条有壳类**但命令未实现；
   **28 条命令级缺失**（无成熟对应类；`grep`/`ls-files`/`ls-tree` 有部分可复用类或 worker）。
   合计 **5+19+28 = 52**（§4.5 自洽校验）。
   另有 **12 项可复用引擎能力**（目录遍历、SHA-256、原子写、文本 diff、AST、子进程、JSON、SQL…）。
6. **处置建议（不盲目删壳）**：64 个壳分四类 —— **V（VCS 语义层）20 个**、**M（编辑类合并）6 个**、
   **D（冗余/已被真实类替代，建议删）8 个**、**K（语言/结构占位，保留并标注缺失）30 个**
   （§3.1–§3.6）。P107 **不删除任何壳**，先做引擎拆分 + P0 链；删除/合并放在 P114 由 Lead/用户确认后统一执行。
7. **P107 主攻**：把 `Ccode_vcs` 拆成 **10 个 worker**（103 §9.4.4 的 9 个 + 最小 `vcsWalk`；
   审计快照 1,221 行，实现轮已并发扩到 2,488 行 → 拆分更紧迫，见 §1.5），
   补齐 **P0 链 8/8**（add/commit/log），落地 tree/commit 对象、index v2、refs 原子写、stored-zlib 可选；
   **不新增动作行**（`vcs` 子命令路由，动作表保持 20 行/`CODE_ACTION_COUNT`=21）。
8. **基线数字（本机实测）**：smoke **505/505**、`action_diff=20/20/20`、capability **35（35/0/0）**、
   `tools_check=16/16`、`doc_links=108/722`（本文加入前）。⚠️ 文档里 489/497/498/499/19 行/32 条等旧口径
   均已漂移（§2.6、§5.8）。
9. **并发快照（必读）**：本文是 **00:45 快照**；审计期间 P107 实现已并行启动 —— 00:40/00:47
   `code_vcs.h` 65→149 行、`code_vcs.cpp` 1,221→2,488 行，另有 `vcs_oracle.ps1` 新增、`code_cli` 重建。
   因此 §2/§4.1 的**行号与 `code_vcs` 行数仅供审计对照**，实现轮必须以自身重测数字回填；
   128 个空壳文件与 52 命令映射不受影响（详见 §1.5）。

---

## 1. 目标与范围

### 1.1 目标（对应用户要求）

用户原话：「code 文件夹里代码全部评估进行修改和开发」。本文按任务书拆成 5 项可核对目标：

| # | 目标 | 本文落点 |
| --- | --- | --- |
| 1 | 只读盘点 `src/code/` 全部文件，分「真实实现 / 空壳 / 动作表·头·知识·样例」 | §2 |
| 2 | 64 个空壳逐个给语义、现状、建议（语义层 / 合并 / 保留占位） | §3 |
| 3 | 引用 103 的 52 命令映射，列「可复用 / 壳需实现 / 缺失需新增」三表并标 P107–P114 | §4 |
| 4 | 修改与开发策略：重构/合并/删除的收益与风险、`Ccode_vcs` 引擎 + worker 拆分、P0 优先、风格与构建同步 | §5 |
| 5 | 风险清单、版本占位、下一轮（P108）建议 | §6–§8 |

### 1.2 写域与只读边界

- **只新增**：`doc/code-database/104-p107-code-folder-audit.md`（本文）。
- **不改**：`src/` 任何文件、`code_action.*`、`ai/code-package/validation/*`、`doc/code-database/*.sql`、
  `README.md`/`AGENTS.md`/其它 doc、工具脚本；**不 git**（不 add/commit/tag/push）。
- **只读执行**：`package_class_audit.py`、`action_diff.py`、`capability_check.py`、`doc_links_check.py`、
  `tools_check.py`、`smoke.ps1`（只重建 gitignored 产物）；未运行 `build.ps1`，避免覆盖构建产物。

### 1.3 口径与证据级别

| 级别 | 含义 | 本文用法 |
| --- | --- | --- |
| 代码 | 逐文件实测行数/类名/引用/编译列表 | 行内 `path:line` 引用，**唯一权威** |
| 实测 | 本机命令输出（§9 证据索引） | smoke/静态门禁数字 |
| 文档 | 103 的 52 命令矩阵、103 §9.4 引擎复核、`ai/kb/29` 复用策略 | 作为排程与语义依据，冲突时以代码为准 |
| 需实测 | 无直接证据（构建重跑、oracle、跨平台） | 标「需实测确认」，实现轮补 |

### 1.4 非目标（避免误承诺）

- 本文**不实现**任何 git/vcs 功能、不改 `src/code` 的代码；§5 是可执行方案，不是改动本身。
- 不评估 `src/code` 之外包的代码质量（仅引用其可复用 API）。
- 不改 103 的 52 条矩阵或优先级；只在 §4.5 把「命令 → 轮次」排程细化到 P107–P114。
- 不承诺 git 完全兼容（`.code` 布局、SHA-256、无 packfile 等边界见 103 §3/§9.3）。

### 1.5 并发快照与实现轮口径（重要）

- **审计窗口**：00:20–00:45。§2 的 168 文件/13,041 行、§2.3 的 19 类行数、§4.1 的 `code_vcs.cpp` 行号，
  均为该窗口实测。
- **并发改动实测**（本机 `lastwrite`，00:52 复核）：`src/code/code_vcs.cpp` 1,221→**2,488 行**（00:47）、
  `code_vcs.h` 65→**149 行**（00:40）、`ai/code-package/validation/vcs_oracle.ps1` 新增（00:51）、
  `code_cli.exe` 重建（00:48）；`src/code` 合计 13,041→**14,392 行**，文件数仍 **168**。
- **结论**：审计账目**不回填**实现轮改动；P107 实现轮/Lead 集成需以**自身重测**为准（§7 回填）。
  128 个空壳文件（64 对）、动作表 20 行、52 命令映射不受并发改动影响，仍按本文执行。

---

## 2. 全量盘点（审计快照 00:45：168 文件 / 13,041 行 / 83 类）

### 2.1 文件与行数统计

| 类别 | `.h` | `.cpp` | 其它 | 文件数 | 行数 | 占比 |
| --- | --- | --- | --- | --- | --- | --- |
| 真实实现（18 个有逻辑类） | 18 | 18 | 0 | 36 | **9,684** | 74.2% |
| 动作表宿主 `Ccode_action` | 1 | 1 | 0 | 2 | 83 | 0.6% |
| 动作表 + 构建 | 0 | 0 | 2（`code_action.i`/`Makefile`） | 2 | 74 | 0.6% |
| **空壳类 `Ccode_<verb>`** | 64 | 64 | 0 | **128** | **3,200** | 24.5% |
| **合计** | **83** | **83** | 2 | **168** | **13,041** | 100% |

- 壳文件行数**完全一致**：`.cpp` 31 行 × 64 = 1,984 行；`.h` 19 行 × 64 = 1,216 行。
- 真实实现里 `code_action.cpp`（31 行）只是动作类骨架，故「有逻辑」按 18 类、9,684 行计。

**最大 10 个文件**（拆分/维护重点，>800 行阈值 4 个）：

| 文件 | 行数 | 说明 |
| --- | --- | --- |
| [code_tree.cpp](../../src/code/code_tree.cpp) | 1,405 | AST 树（8 语言）＋ JSON；超 800 行 |
| [code_parser.cpp](../../src/code/code_parser.cpp) | 1,331 | C-like + Python 解析器；超 800 行 |
| [code_vcs.cpp](../../src/code/code_vcs.cpp) | 1,221（审计快照） | vcs 引擎；**P107 必拆**（103 §9.4.4）；实现轮已并发扩到 2,488 行（§1.5） |
| [code.cpp](../../src/code/code.cpp) | 976 | 命令对象/动作分发/help/生成器 |
| [code_gen.cpp](../../src/code/code_gen.cpp) | 506 | 代码生成（cpp/py） |
| [code_optimize.cpp](../../src/code/code_optimize.cpp) | 490 | 规则优化链 |
| [code_lexer.cpp](../../src/code/code_lexer.cpp) | 472 | 词法（C-like + Python 缩进） |
| [code_store.cpp](../../src/code/code_store.cpp) | 369 | KDB/JSON/SQL 源抽象 |
| [code_actiongen.cpp](../../src/code/code_actiongen.cpp) | 319 | 动作表自举生成 |
| [code_semantic.cpp](../../src/code/code_semantic.cpp) | 313 | 语义检查 |

### 2.2 四类内容清单

| 类别 | 内容 | 位置/证据 |
| --- | --- | --- |
| **真实实现** | 18 个有逻辑类 + 1 个动作表宿主，19 个 `.cpp` / 19 个 `.h` | `src/code/*.cpp`（除 64 壳）；`build.ps1` 编译其中 18 源 |
| **空壳类** | 64 个 `Ccode_<verb>`；每个 31 行 `.cpp` + 19 行 `.h`，仅 `name/alias` | §3 全表；样例 [code_add.cpp:1-31](../../src/code/code_add.cpp)、[code_add.h:1-19](../../src/code/code_add.h) |
| **动作表/头** | `code_action.h`（枚举 BIT0–BIT20）、`code_action.i`（20 行 + 全 0 锚点，`CODE_ACTION_COUNT`=21）、`code_action.cpp`（宿主类） | [code_action.h:13-35](../../src/code/code_action.h)、[code_action.i:6-51](../../src/code/code_action.i) |
| **知识/测试样例（包外）** | 知识 6 个 `.kdb`（cpp/py/java/php/lang_profile/help_text）+ 样例 39 个（301 行）+ 验证脚本；`src/code` 内**无** `.kdb`/样例 | `ai/code-package/validation/knowledge/`、`.../samples/`；默认路径 `knowledge/help_text.kdb`（[code.h:49-50](../../src/code/code.h)） |

### 2.3 非空壳类 ↔ 文件表（19 个）

| 类 | 文件（`.h`/`.cpp` 行数） | 职责 | CLI 动作 | 状态 |
| --- | --- | --- | --- | --- |
| `Ccode` | `code.h` 116 / `code.cpp` 976 | 命令对象；唯一 `deal_cmd`；动作分发、help、legacy 生成器 | 全部命令入口 | 真实 |
| `Ccode_action` | `code_action.h` 52 / `.cpp` 31 | 动作枚举宿主（`CodeAtcionClass`/`CodeAtcion`） | 无（被 `code.cpp` 当参数表用） | 半实现：仅枚举有用 |
| `CcodeKnowledge` | `code_knowledge.h` 39 / `.cpp` 114 | KDB 知识（language/version/keyword/operator） | `lang` | 真实 |
| `CcodeLexer` | 52 / 472 | 词法（C-like + Python indent/dedent） | `tokenize`/`scan` | 真实 |
| `CcodeParser` | 95 / 1,331 | AST（声明/语句/表达式/类/枚举/typedef/Python） | `parse`/`check`/`gen` | 真实 |
| `CcodeStore` | 34 / 369 | 知识源抽象（kdb/JSON；SQL 规划） | `store` | 真实 |
| `CcodeSemantic` | 40 / 313 | 两遍语义检查（符号/重复/arity/类型） | `check` | 真实 |
| `CcodeIR` | 32 / 111 | AST → 规范化 IR 行 | `ir` | 真实 |
| `CcodeGen` | 40 / 506 | AST → cpp/py 源码（style A/B） | `gen` | 真实 |
| `CcodeProc` | 24 / 148 | 无 shell 子进程（超时/输出捕获） | `verify`/`repair` 内核 | 真实 |
| `CcodeVerify` | 33 / 165 | 生成→语义门禁→外部编译→结构化结果 | `verify` | 真实 |
| `CcodeDebug` | 35 / 178 | 六阶段 trace/计时 | `debug` | 真实 |
| `CcodeSelfGen` | 36 / 218 | 词表→`Ccode_<word>` 类生成+编译 | `selfhost` | 真实 |
| `CcodeActionGen` | 45 / 319 | actions.kdb→动作表生成（B3/B4） | `actiongen` | 真实 |
| `CcodeRepair` | 33 / 168 | A/B 生成风格重试（≤2 次） | `repair` | 真实 |
| `CcodeScan` | 50 / 265 | 目录递归扫描 + 词法/解析统计 | `scan` | 真实 |
| `CcodeOptimize` | 59 / 490 | 规则链优化 + 范围过滤 + 统计 | `opt` | 真实 |
| `Ccode_tree` | 87 / 1,405 | **AST 树**（不是 git 目录树）；JSON/`tree_find` | `tree`/`tree_find` | 真实；命名与 `CcodeVcs*` 风格不一致（§5.6） |
| `Ccode_vcs` | `code_vcs.h` 65 / `.cpp` 1,221（**审计快照**；00:40/00:47 实现轮已扩到 149/2,488，见 §1.5） | git-like 内容寻址对象库（R1：6 子命令） | `vcs` | 真实；P107 拆分中 |

### 2.4 超长文件与拆分候选

| 文件 | 行数 | 结论 |
| --- | --- | --- |
| `code_vcs.cpp` | 1,221 | **P107 必拆 10 worker**（103 §9.4.4 触发点：>800 行且 6 个 `cmd_*`） |
| `code_tree.cpp` | 1,405 | P114 候选（按语言 profile/JSON 拆）；非 P107 范围 |
| `code_parser.cpp` | 1,331 | P114 候选（C-like/Python 可拆两个文件）；非 P107 范围 |
| `code.cpp` | 976 | 保持（命令对象职责集中，拆分会动 `deal_cmd` 契约） |

### 2.5 空壳类证据（为什么说“死代码”） 

1. **同构**：64 个 `.cpp` 归一化类名/define 后 63 个哈希相同；仅 [code_class.cpp:27](../../src/code/code_class.cpp)
   的 `char* argv[]` 与其余 `char *argv[]` 不同（风格偏差 1 处）。
2. **零引用**：全 `src/` 按 `\bCcode_<verb>\b` 扫描，除壳自身 `.h/.cpp` 外 **0 处**引用；
   无实例化、无 `add_objects` 注册、无 action 表行。
3. **编译面**：`build.ps1`（18 个 code 源，[build.ps1](../../ai/code-package/validation/build.ps1)）
   与 `build_gen.ps1` 均不含壳；壳只出现在 3 个旧 VS 工程（`winIwant/winIwant/winIwant.vcxproj`
   与 `winIwant-vs2022.vcxproj` 各 132 条 `code_*` 条目、`winIwant/file/file/file.vcxproj` 64 条壳 `.cpp`）、
   根 `src/Makefile:6` 通配、[all_h_include.h:211-277](../../src/all/all_h_include.h)
   （`code.h` + `code_action.h` + 64 壳 + `code_tree.h` 共 67 行 include）。
4. **命名冲突**：`Ccode_check` 与动作 `check` 同名（动作已由 `CcodeSemantic` 实现）；
   `Ccode_create` 与 legacy `create_*` 动作同名；字符串前缀上 `Ccode_check` 是 `Ccode_checksum` 的前缀，
   用文本 grep 统计易误命中（本文按词边界扫描）。
   另：[smoke.ps1:213](../../ai/code-package/validation/smoke.ps1) 的 `code_class.cpp` 是 `selfhost`
   **生成的临时产物**路径，不是对壳源码的引用，统计时勿混算。

### 2.6 与历史口径的差异（同步债务）

| 文档 | 旧口径 | 实测（本文） | 处理 |
| --- | --- | --- | --- |
| [01-audit-and-vision.md:26](01-audit-and-vision.md) | 136 文件、66 个词条类、只有 `code.cpp` 有真实逻辑（274 行） | 168 文件、64 空壳、18 个真实类、9,684 行实现 | P114 归档同步 |
| [03-code-package-optimization.md:142](03-code-package-optimization.md) | 「不要继续当空壳：删除并合并到 `Ccode_node`」 | P106 起策略改为「壳=语义单元/worker」，见 [29-git-internals-kb.md:467-513](../../ai/kb/29-git-internals-kb.md) | 以 103/29 为准 |
| [103-p106-git-vcs-map.md:97](103-p106-git-vcs-map.md) | 64 空壳、66 `Ccode_*` 头、P106 后 67 | 一致 | — |
| [DEVELOPER-GUIDE.md:14](DEVELOPER-GUIDE.md) 等 | 「489 项回归」「17 条命令」「19 行动作」「capability 32」 | 505 断言、20 动作、35 能力 | §5.8 列清单，P114 修 |
| `ai/code-package/validation/actions.kdb:1` | 注释「15 actions」 | 实际 20 行 action | P107 顺手改注释（属实现轮写域） |

---

## 3. 64 个空壳类逐个评估

### 3.1 处置分类定义

| 代号 | 处置 | 含义 | 是否动文件 |
| --- | --- | --- | --- |
| **V** | 实现为 `Ccode_vcs` 的语义单元 | 壳升级为 L1 worker：加语义方法、不实现 `deal_cmd`、不打印 CLI 行；输出归 `Ccode_vcs` | 保留文件，加分方法（按轮） |
| **M** | 合并 | 同类多壳合并为 1 个新类（如编辑器族 → `Ccode_edit`）或并入既有引擎 | P114 删壳，新建/并入 1 个类 |
| **D** | 删除 | 已被真实类/动作完整替代，或与动作同名误导 | P114 删 `.h/.cpp` + 3 处名册 |
| **K** | 保留占位并标注缺失 | 作者「先命名后实现」风格；按 AGENTS §10 在类注释写明缺失行为 | 保留文件，仅加注释 |

| 代号 | 个数 | 行数 | 代表 |
| --- | --- | --- | --- |
| V | **20** | 1,000 | `Ccode_add`、`Ccode_commit`、`Ccode_diff`、`Ccode_patch` |
| M | **6** | 300 | `Ccode_copy`、`Ccode_cut`、`Ccode_paste` |
| D | **8** | 400 | `Ccode_check`、`Ccode_create`、`Ccode_token` |
| K | **30** | 1,500 | `Ccode_class`、`Ccode_function`、`Ccode_template` |
| 合计 | **64** | 3,200 | — |

### 3.2 VCS 语义层壳（20 个）

> 现状统一为：**仅** `name/alias` + `my_size`（31 行 `.cpp` / 19 行 `.h`），无方法、无 action、无 CLI。
> 建议统一为：**实现为 `Ccode_vcs` 的语义单元**（L1 worker），轮次见列。

| 文件 | 类 | 语义（动词） | git/能力映射 | 处置 | 轮次 |
| --- | --- | --- | --- | --- | --- |
| `code_add` | `Ccode_add` | 暂存：工作区→index（pathspec/mode/stage） | `git add`、`update-index` | V | P107 |
| `code_checksum` | `Ccode_checksum` | 对象摘要：`blob <size>\0`+内容→SHA-256；`-w` 落库 | `git hash-object` | V | 已实现（`cmd_hash_object`）；壳作语义标签 |
| `code_clone` | `Ccode_clone` | init+fetch+checkout 三合一 | `git clone` | V | P111 |
| `code_commit` | `Ccode_commit` | index→tree→commit→HEAD 前移；commit 对象构造/解析 | `git commit`、`commit-tree` | V | P107 |
| `code_delete` | `Ccode_delete` | 未跟踪文件清理（dry-run 先行） | `git clean` | V | P110 |
| `code_diff` | `Ccode_diff` | 三源 diff（HEAD↔index↔worktree），unified 文本 | `git diff` | V | P108 |
| `code_fetch` | `Ccode_fetch` | 远端 objects/refs 增量复制（本地路径协议） | `git fetch`、`fetch-pack` | V | P111 |
| `code_file` | `Ccode_file` | 读对象/类型/尺寸/渲染；列 index 已跟踪文件 | `git cat-file`、`ls-files` | V | cat-file 已实现；ls-files P109 |
| `code_find` | `Ccode_find` | 文本 grep + 词法 token 过滤 | `git grep` | V | P112 |
| `code_init` | `Ccode_init` | 仓库骨架/幂等/默认分支/布局选择 | `git init` | V | 已实现（`cmd_init`）；壳作语义标签 |
| `code_merge` | `Ccode_merge` | 3-way merge-base、冲突 stage 1/2/3 | `git merge` | V | P110 |
| `code_move` | `Ccode_move` | index 换路径 + 工作区重命名 | `git mv` | V | P110 |
| `code_patch` | `Ccode_patch` | 补丁解析/匹配/写入；apply+commit；commit→文本 | `apply`/`am`/`format-patch` | V | P113 |
| `code_pull` | `Ccode_pull` | fetch + fast-forward 合并 | `git pull` | V | P111 |
| `code_push` | `Ccode_push` | ref+object 复制；非 ff 拒绝 | `git push`、`send-pack` | V | P111 |
| `code_remove` | `Ccode_remove` | index 删 + 工作区删 | `git rm` | V | P110 |
| `code_revert` | `Ccode_revert` | 反向重放（`cherry-pick` 的逆；`revert` 本身不在 52 条内） | `git cherry-pick` 反向 | V | P113 |
| `code_select` | `Ccode_select` | HEAD 符号引用切换、detached 判定 | `git switch`、`checkout` 部分 | V | P109 |
| `code_tag` | `Ccode_tag` | `refs/tags/*`；轻量 + 附注 tag 对象 | `git tag` | V | P109 |
| `code_update` | `Ccode_update` | index/ref 写入底层（plumbing 面） | `update-index`、`update-ref` | V | P107 |

### 3.3 编辑类壳（6 个，无 git 映射）

| 文件 | 类 | 语义（动词） | 与真实实现的关系 | 处置 | 轮次 |
| --- | --- | --- | --- | --- | --- |
| `code_comment` | `Ccode_comment` | 注释/取消注释 | 无 CLI 命令；编辑能力未建模 | M | P114 |
| `code_copy` | `Ccode_copy` | 复制块 | 无 | M | P114 |
| `code_cut` | `Ccode_cut` | 剪切块 | 无 | M | P114 |
| `code_insert` | `Ccode_insert` | 插入块 | 无 | M | P114 |
| `code_paste` | `Ccode_paste` | 粘贴块 | 无 | M | P114 |
| `code_replace` | `Ccode_replace` | 查找替换 | 无（file 包有 `replace` 动作，但语义不同） | M | P114 |

### 3.4 冗余/已被真实类替代的壳（8 个，建议删除）

| 文件 | 类 | 语义（动词） | 现实替代 | 处置 | 轮次 |
| --- | --- | --- | --- | --- | --- |
| `code_check` | `Ccode_check` | 语法/语义检查 | 动作 `check` 已由 `CcodeSemantic` 实现；**与动作同名易误导** | D | P114 |
| `code_command` | `Ccode_command` | 命令对象/分发 | `Ccode` 是唯一命令对象（唯一 `deal_cmd`） | D | P114 |
| `code_create` | `Ccode_create` | 类/文件生成 | legacy `create_h/create_c/create_func` 已由 `Ccode::create_cmd` 实现 | D | P114 |
| `code_expression` | `Ccode_expression` | 表达式/AST 节点 | `CcodeParser::parse_expression`（Binary/Unary/Index/Call） | D | P114 |
| `code_keyword` | `Ccode_keyword` | 关键字表 | `CcodeKnowledge::keywords` | D | P114 |
| `code_operator` | `Ccode_operator` | 运算符表 | `CcodeKnowledge::op_prec/op_assoc` | D | P114 |
| `code_run` | `Ccode_run` | 运行/编译子进程 | `CcodeProc::run`（无 shell、超时） | D | P114 |
| `code_token` | `Ccode_token` | 词法单元 | `CcodeLexer` + `CodeToken` | D | P114 |

### 3.5 语言/结构/构建占位壳（30 个，建议保留并标注缺失）

> 处置统一为 **K**：保留文件（作者「先命名后实现」风格 + `selfhost` B1 生成物对照），
> 但按 [AGENTS.md](../../AGENTS.md) §10 在类注释写明「缺什么行为/未接哪些 action」，不得再增长出
> 无说明的空壳。轮次统一 **P114**（批量补注释），不参与 CLI。

| 文件 | 类 | 语义（动词） | 与真实实现的关系 | 处置 |
| --- | --- | --- | --- | --- |
| `code_build` | `Ccode_build` | 构建动作（build 脚本封装） | 未建模；未来 `code build` 待设计 | K |
| `code_class` | `Ccode_class` | 类声明 | `CcodeParser::parse_class`/tree `Class` 已覆盖 | K |
| `code_data_type` | `Ccode_data_type` | 类型声明 | `CcodeParser::is_type_word/parse_decl_type` 部分覆盖 | K |
| `code_db` | `Ccode_db` | 数据库存取 | `CcodeStore`（kdb/JSON/SQL 规划）部分覆盖 | K |
| `code_define` | `Ccode_define` | 宏/预处理定义 | lexer 无预处理，未支持 | K |
| `code_error` | `Ccode_error` | 错误/诊断 | parser/semantic 已有错误输出，无独立类 | K |
| `code_event` | `Ccode_event` | 事件（调试/生成） | `CcodeDebug::trace` 部分对应 | K |
| `code_exception` | `Ccode_exception` | 异常（try/catch） | 解析器不支持，未实现 | K |
| `code_feedback` | `Ccode_feedback` | 反馈闭环 | 对应 `ai/kb/22` 思维体系，未实现 | K |
| `code_fork` | `Ccode_fork` | 分叉/克隆扩展 | 52 条外观察项；vcs 扩展候选 | K |
| `code_function` | `Ccode_function` | 函数声明 | parser/tree/semantic 已覆盖 | K |
| `code_import` | `Ccode_import` | 导入（py/JS import） | tree `Import` 节点部分覆盖；`fast-import` 为扩展 | K |
| `code_include` | `Ccode_include` | 预处理包含 | 不支持 | K |
| `code_info` | `Ccode_info` | 信息查询/汇总 | `store summary`/`help` 部分对应 | K |
| `code_library` | `Ccode_library` | 库/依赖 | 未建模 | K |
| `code_macro` | `Ccode_macro` | 宏（同 define） | 不支持 | K |
| `code_main` | `Ccode_main` | 入口 main | parser 当普通函数，无特殊语义 | K |
| `code_makefile` | `Ccode_makefile` | Makefile 生成/解析 | 未建模（与 build 同族） | K |
| `code_method` | `Ccode_method` | 方法/成员函数 | parser 类成员覆盖 | K |
| `code_namespace` | `Ccode_namespace` | 命名空间 | parser/tree 部分覆盖 | K |
| `code_package` | `Ccode_package` | 包/自生成 package 参数 | `Ccode::package` 已用于 legacy 生成，无独立类语义 | K |
| `code_property` | `Ccode_property` | 属性/成员 | tree `Variable` 部分覆盖 | K |
| `code_result` | `Ccode_result` | 结果/返回码 | 返回码三态约定在框架层，无独立语义 | K |
| `code_return` | `Ccode_return` | `return` 语句 | parser `Return` 已覆盖 | K |
| `code_setting` | `Ccode_setting` | 配置 | vcs `config`（`user.name/email`）扩展候选 | K |
| `code_static` | `Ccode_static` | static 修饰 | lexer/tree modifier 部分覆盖 | K |
| `code_struct` | `Ccode_struct` | 结构体 | P97/P103 部分支持（pointer/struct/typedef），语义未建模 | K |
| `code_syntax` | `Ccode_syntax` | 语法 | `CcodeParser` 本身 | K |
| `code_template` | `Ccode_template` | 生成模板 | `Ccode` 的 `[tag]` 模板与 `CcodeGen` 部分实现；模板入库未做 | K |
| `code_value` | `Ccode_value` | 值/字面量 | lexer number/string 覆盖 | K |

### 3.6 汇总：删除/合并的收益与风险

| 操作 | 涉及 | 收益 | 风险 | 建议时点 |
| --- | --- | --- | --- | --- |
| 删 D（8 个） | 8 对 `.h/.cpp` = 400 行 | 名册/文档/心智负担下降；消除 `check`/`create` 同名误导；VS 工程少 16 条、`all_h_include.h` 少 8 行 | 触碰名册（all_h_include 211-277、3 个 vcxproj 分别 132/132/64 条、根 Makefile 通配自动）；与「先命名」风格/selfhost 对照物冲突；旧 Windows 工程若不同步会编译失败 | **P114**，需 Lead/用户确认 |
| 合并 M（6 个） | 6 对 → 1 个新 `Ccode_edit`（约 120 行） | 编辑族从 6 个空壳收敛为 1 个有语义的类；-300 行 +120 行 | 新类命名/归属需设计；壳命名（copy/cut/paste）是作者词表资产 | **P114**，先设计再执行 |
| V 升级（20 个） | 按轮加方法，不删文件 | 每个 git 子命令有唯一语义归属；`Ccode_vcs` 不再无限膨胀 | 忘记「不打印 CLI/不实现 deal_cmd」会污染输出契约 | P107–P113 按 §4.5 |
| K 保留（30 个） | 只加注释 | 0 构建风险；保留词表与 selfhost 对照 | 继续存在 1,500 行无行为代码；注释不写=违反 AGENTS §10 | P114 批量 |

> **净收益估算（若 D+M 全部执行）**：删除 D 组 8 对 + M 组 6 对空壳（14 对 = 700 行），
> 新建 `Ccode_edit` 1 对约 120 行 → **净 -580 行**；`all_h_include.h` 67→**54** 行，
> 两个 winIwant 工程 132→**106** 条、file 工程 64→**50** 条。
> **风险等级：中**（构建名册 3 处 + 归档数字 8+ 处必须同步，见 §5.8）。
> **P107 明确不做删除**：先把 V 组语义层和引擎拆分做出来，删除动作留到 P114 有回归基线后执行。

---

## 4. 与 git 52 命令的映射（引用 103）

> 口径来源：[103-p106-git-vcs-map.md](103-p106-git-vcs-map.md) §2.3 porcelain（37）、§2.4 plumbing（15）、
> §2.5 统计、§9.2 校正（P0 8/P1 18/P2 16/P3 10）、§9.5.3 每轮验收。
> 本文只做「按当前代码现实」的三分与轮次细化，不改 103 的优先级定义。

### 4.1 表 A：已有真实实现可复用（5 条命令）

> 行号为 **00:45 审计快照**（`code_vcs.cpp` 此后被实现轮改动，以函数名为准；见 §1.5）。

| git 命令 | `vcs` 子命令 | 现状实现（证据） | 已知边界（103 §9.4.3） | P107 动作 |
| --- | --- | --- | --- | --- |
| `init` | `vcs init [dir]` | `Ccode_vcs::cmd_init`（[code_vcs.cpp:582-632](../../src/code/code_vcs.cpp)） | 幂等；只建骨架（objects/refs/HEAD/index）；无 config | P107：`.code/config`（object_format/storage）+ refs 原子化后 init 仍返回 0 |
| `hash-object` | `vcs hash-object [-w] <file>` | `cmd_hash_object`（:848-906）+ `build_blob`（:684-699）/`hash_blob`（:701-757） | 64 MiB 单文件、走临时文件哈希、仅 blob | P107：内存 `Csha`、stored-zlib 可选、`-t` 类型扩展 |
| `cat-file` | `vcs cat-file -t\|-p <sha>` | `cmd_cat_file`（:908-975） | 仅 blob；无 `-s/-e/batch` | P107：扩 tree/commit/tag 渲染；P109 扩 `-s/-e` |
| `rev-parse` | `vcs rev-parse <rev>` | `cmd_rev_parse`（:1030-1054）/`resolve_rev`（:981-1028） | HEAD/`refs/heads/*`/64 hex；无短前缀/`^~`/tag 回退 | P107：HEAD deref 到分支 ref；P108 短前缀 |
| `status` | `vcs status [--short]` | `cmd_status`（:1174-1206）/`walk_status`（:1103-1172）/`load_index`（:1056-1101） | index×worktree 两态；无 HEAD 侧 | P107：保持两态 + index v2 读；P108 三态 XY（**输出行必须向后兼容**，§6 风险 2） |

### 4.2 表 B：壳类需实现（19 条命令）

> 「有壳」= 已有空壳类可承接语义，但命令未实现（命令级 0 输出/0 断言）；处置一律 V。
> 注：`init`/`hash-object`/`cat-file` 虽同样有壳（`Ccode_init`/`Ccode_checksum`/`Ccode_file`），
> 但命令已实现，归入表 A，不重复计数。

| git 命令 | 优先级 | 对应壳 | 引擎落点（§5.2 worker） | 轮次 | 最小验收（103 §9.5.3） |
| --- | --- | --- | --- | --- | --- |
| `add` | P0 | `Ccode_add` | `vcsIndex` + `vcsStatus` | **P107** | index v2 写入；status 显示已暂存 |
| `commit` | P0 | `Ccode_commit` | `vcsTree`/`vcsCommit`/`vcsRefs` | **P107** | `vcs_commit=ok sha=<64hex> tree=<64hex>`；HEAD 前移 |
| `commit-tree` | P1 | `Ccode_commit` | `vcsCommit` | **P107** | `cat-file -p` 往返；字段顺序固定 |
| `update-index` | P1 | `Ccode_update` | `vcsIndex` | **P107** | 写 index 后 `ls-files` 可见 |
| `diff` | P1 | `Ccode_diff` | `vcsDiff`（P108 新增） | P108 | diff 行数/`--staged` 区分 |
| `tag` | P1 | `Ccode_tag` | `vcsRefs`/`vcsOdb` | P109 | 轻量+附注 tag；`cat-file -t tag` |
| `switch` | P1 | `Ccode_select` | `vcsRefs` | P109 | HEAD 符号引用切换 |
| `merge` | P2 | `Ccode_merge` | `vcsMerge`（P110 新增） | P110 | 冲突 stage 1/2/3；冲突退出 1 |
| `rm` | P2 | `Ccode_remove` | `vcsIndex` + file 包 | P110 | index+工作区删；status `D` |
| `mv` | P2 | `Ccode_move` | `vcsIndex` + file 包 | P110 | index 换路径；status `R` |
| `clean` | P2 | `Ccode_delete` | `vcsStatus` + file 包 | P110 | dry-run 先行 |
| `fetch` | P3 | `Ccode_fetch` | `vcsOdb`/`vcsRefs` | P111 | 远端 refs/objects 可见 |
| `pull` | P3 | `Ccode_pull` | `vcsOdb`/`vcsRefs` | P111 | fast-forward |
| `push` | P3 | `Ccode_push` | `vcsOdb`/`vcsRefs` | P111 | 非 ff 拒绝 |
| `send-pack` | P3 | `Ccode_push` | `vcsOdb`/`vcsRefs` | P111 | 对象复制到远端 `.code` |
| `clone` | P3 | `Ccode_clone` | `vcsRepo`/`vcsOdb`/`vcsIndex` | P111 | clone 后 log 一致 |
| `apply` | P2 | `Ccode_patch` | `vcsDiff` | P113 | 补丁正/负例 |
| `am` | P2 | `Ccode_patch` | `vcsDiff`/`vcsCommit` | P113 | apply + commit（消息取补丁头） |
| `format-patch` | P2 | `Ccode_patch` | `vcsDiff`/`vcsCommit` | P113 | 与 apply 互逆 |

### 4.3 表 C：缺失需新增（28 条命令，无成熟对应类；`grep`/`ls-files`/`ls-tree` 仅部分复用）

| git 命令 | 优先级 | 新增落点 | 复用线索 | 轮次 |
| --- | --- | --- | --- | --- |
| `log` | P0 | `vcsWalk`（10th worker，最小实现） | commit 父链 + 身份/时间 | **P107** |
| `update-ref` | P1 | `vcsRefs` | R1 已有只读 `resolve_rev` | **P107** |
| `rev-list` | P1 | `vcsWalk` | `log` 的计算内核（父链/拓扑/`--count`） | P108 |
| `branch` | P1 | `vcsRefs` | `refs/heads/*` 增删列 | P109 |
| `checkout` | P1 | `vcsRepo`/`vcsTree`/`vcsIndex` | tree→index→工作区原子写 | P109 |
| `reset` | P1 | `vcsRefs`/`vcsIndex` | HEAD/index/工作区三档 | P109 |
| `restore` | P1 | `vcsIndex` | index/HEAD blob 覆盖工作区 | P109 |
| `show` | P1 | `vcsOdb`/`vcsCommit`/`vcsTree` | cat-file commit + tree 列表 + diff | P109 |
| `ls-files` | P1 | `vcsIndex` + `CcodeScan` | 读 index 列已跟踪文件 | P109 |
| `ls-tree` | P1 | `vcsTree`（**不是** `Ccode_tree`） | 目录树对象；输出前缀 `vcs_tree=` | P109 |
| `write-tree` | P1 | `vcsTree` | index→tree 递归 hash | P109 |
| `read-tree` | P1 | `vcsTree`/`vcsIndex` | tree→index（checkout 内核） | P109 |
| `symbolic-ref` | P1 | `vcsRefs` | HEAD 读写（R1 已只读解析） | P109 |
| `for-each-ref` | P1 | `vcsRefs` | ref 遍历（branch/tag 列表面） | P109 |
| `stash` | P2 | `vcsRefs` | `refs/stash` + 工作区回退/恢复 | P113 |
| `archive` | P2 | `vcsTree`/`vcsRepo` | tree 遍历 + 目录副本（无压缩） | P112 |
| `gc` | P2 | `vcsOdb` | 不可达对象清理 + `count-objects`（**不 repack**） | P112 |
| `reflog` | P2 | `vcsRefs` | `.code/logs/*` append-only（103 §9.3.5 格式） | P112 |
| `describe` | P2 | `vcsRefs`/`vcsWalk` | 最近可达 tag 距离 | P113 |
| `cherry-pick` | P2 | `vcsDiff`/`vcsCommit` | 单提交重放 + `CHERRY_PICK_HEAD` | P113 |
| `rebase` | P2 | `vcsCommit`/`vcsWalk` | commit 重放（无冲突快路径优先） | P113 |
| `bisect` | P2 | `vcsRefs`/`vcsWalk` | `refs/bisect/*`；run 退出码 125 约定 | P113 |
| `worktree` | P2 | `vcsRepo`/`vcsRefs` | `.code/worktrees/` 登记 | P113 |
| `remote` | P3 | `vcsRepo` | `.code/config` 的 `remote.<name>.url` | P111 |
| `fetch-pack` | P3 | `vcsOdb`/`vcsRefs` | 本地路径协议数据面 | P111 |
| `verify-pack` | P3 | —（占位） | **P3 占位/不做**（packfile 推迟，103 §9.3.9），仅 help 声明 | **P114** |
| `blame` | P3 | `vcsDiff`/`vcsWalk` | 反向 log + 行级 diff 归属 | P112 |
| `grep` | P3 | file 包 + `CcodeLexer`/`CcodeScan` | `CfileText::grep` + 词法过滤；`scan` 列文件 | P112 |

### 4.4 可复用的现有引擎能力（非命令，12 项）

| # | 能力 | 证据 | 可服务命令 |
| --- | --- | --- | --- |
| 1 | 目录遍历（跳 symlink/reparse、深度 128） | `walk_status` [code_vcs.cpp:1103-1172](../../src/code/code_vcs.cpp)、`CcodeScan::walk` | status/add/clean/archive/grep |
| 2 | SHA-256 摘要 | `CfileHash::sha256_hex`（[code_vcs.cpp:744](../../src/code/code_vcs.cpp)） | hash-object/tree/commit/index |
| 3 | 原子写（同目录 temp+rename） | `code_vcs_open_temp`（:367）/`store_object`（:771）；`Cfile::f_write_atomic` | objects/refs/index/checkout |
| 4 | 仓库发现 + 路径归一化 | `find_repo`（:551）、`code_vcs_normalize`（:55） | 全部子命令 |
| 5 | 文本 diff | `Cfile::different` | diff/blame/patch |
| 6 | 词法/语法/AST | `CcodeLexer`/`CcodeParser`/`Ccode_tree`（`code_tree/1` JSON） | diff `--opt`/AST 快照/grep `--kind` |
| 7 | KDB/JSON 知识 | `CcodeKnowledge`/`CcodeStore` | 语言配置/help/config 键 |
| 8 | 无 shell 子进程（超时/捕获） | `CcodeProc::run`（[code_proc.h:9-19](../../src/code/code_proc.h)） | verify 门禁/oracle 调用 |
| 9 | JSON 导出 | `Ccode_tree::to_json`、`CcodeStore::export_json` | `--json` 输出（P2 规划） |
| 10 | SQL 落库基线 | `CcodeStore` + `doc/code-database/code_v2.sql` 68 表 | `vcs export-db`（P2 可选，103 §4.6.1） |
| 11 | 数据驱动 help | `Ccode::intel_help`（[code.cpp:816-880](../../src/code/code.cpp)） | `vcs help` 主题扩展（**P114 前不动**，见 §6 风险 14） |
| 12 | 目录扫描统计 | `CcodeScan`（[code_scan.h:12-45](../../src/code/code_scan.h)） | ls-files/grep/性能对照 |

### 4.5 轮次分布与 52 条自洽校验

| 轮次 | 内容 | 新增命令数 | 累计已实现/52 | 验收（摘要，详见 §5.5/§8） |
| --- | --- | --- | --- | --- |
| P106（已完成） | R1 引擎 + 6 子命令 | 5（+help） | 5 | 505/505（本机实测） |
| **P107 = R2** | P0 链补全 + 引擎拆分（add/commit/log + commit-tree/update-index/update-ref） | 6 | 11 | 见 §5.5 |
| P108 = R3 | diff + status 三态 + rev-list | 2 | 13 | diff/status/rev-list 断言 |
| P109 = R4 | branch/tag/checkout/switch/reset/restore/show + 6 条 plumbing | 13 | 26 | refs/tree/index 闭环 |
| P110 = R5 | merge + rm/mv/clean | 4 | 30 | 冲突 stage 1/2/3 |
| P111 = R6 | remote/fetch/pull/push/clone + fetch-pack/send-pack | 7 | 37 | 本地路径协议 + 非 ff 拒绝 |
| P112 = R7 | archive/gc/reflog/blame/grep | 5 | 42 | 行格式/计数/负结果 |
| P113 = R8 | stash/apply/am/format-patch/describe/cherry-pick/rebase/bisect/worktree | 9 | 51 | 每命令一条正向断言 |
| P114 | verify-pack（占位/不做）+ 壳清理 + 归档同步 + 回归 | 1（声明） | 52 | help 标注 not implemented |

**自洽校验**：P107–P113 实际实现 **46** 条 + P114 声明占位 **1** 条 + P106 已实现 **5** 条 = **52**；
与 103 §2.5 的「P0 8 / P1 18 / P2 16 / P3 10」合计一致（8+18+16+10=52）。表 A/B/C 分配：
**A=5、B=19、C=28**，5+19+28=52。

---

## 5. 修改与开发策略（用户已授权改全部文件）

### 5.1 总原则（6 条）

1. **P0 链优先**：先让 `init→hash-object→cat-file→rev-parse→status→add→commit→log` 8/8 自用闭环，
   再按 103 优先级补 P1→P3；**不为 P2/P3 提前造轮子**。
2. **不新增动作行**：P107–P113 全部走 `vcs <subcommand>` 路由（`run()` 内 if/else），
   `code_action.h/.i`、`actions.kdb`、`CODE_ACTION_COUNT` 保持 20/21；
   动作表只在未来出现「新的顶层命令族」时才加（且必须 5 处同步，§6 风险 1）。
3. **语义层与引擎分离**：`Ccode_vcs` 只做子命令路由 + 输出；引擎能力进 `CcodeVcs*` worker；
   壳类只承接“一个/一族子命令的语义”，不打印 CLI 行、不实现 `deal_cmd`、不进动作表。
4. **输出/退出码契约冻结**：`vcs_<cmd>=ok`/`vcs_<noun>_line`/`vcs_error:` + 退出 0/1 不变；
   任何新增行只能**追加**，不能改旧行格式（否则 smoke 旧断言失效）。
5. **先测量再改**：每轮实现前重跑 build/smoke 基线，实现后新增断言只增不减，数字回填文档。
6. **删除/合并后置**：P107–P113 只做 V 组语义层；D/M 组删除合并统一 P114，需 Lead/用户确认后
   一次性执行 3 处名册同步（§5.4）。

### 5.2 `Ccode_vcs` 引擎 + worker 拆分（P107 必做）

**触发点**：[code_vcs.cpp](../../src/code/code_vcs.cpp) **1,221 行 > 800 阈值**且 6 个 `cmd_*`（103 §9.4.4；
审计后实现轮已扩到 **2,488 行**，§1.5 → 拆分应尽快，且先拆再继续加功能）。
**目标结构**：`Ccode_vcs` 只留 `run()` + `cmd_help()` + 共享上下文字段（约 150–200 行）；
10 个 worker 全部 `: public Object`、单类单文件、无 `deal_cmd`、无 action。

| # | worker（类） | 建议文件 | 职责 | 依赖 | 预估行 | 轮次 |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | `CcodeVcsRepo` | `code_vcs_repo.cpp` | 仓库发现/init/路径归一化/`.code/config` | Util | 120 | P107 |
| 2 | `CcodeVcsOdb` | `code_vcs_odb.cpp` | loose 对象读/写/哈希/压缩外壳（raw/stored-zlib） | Util/Hash | 180 | P107 |
| 3 | `CcodeVcsRefs` | `code_vcs_refs.cpp` | refs/HEAD 读写、lock+CAS+rename、reflog 预留 | Util | 180 | P107 |
| 4 | `CcodeVcsIndex` | `code_vcs_index.cpp` | index L1 文本（debug）/L2 v2 codec + `index.lock` | Util | 200 | P107 |
| 5 | `CcodeVcsTree` | `code_vcs_tree.cpp` | git tree 序列化/`base_name_compare` 排序/解析 | Odb | 160 | P107 |
| 6 | `CcodeVcsCommit` | `code_vcs_commit.cpp` | commit/tag 对象构建/解析、ident/时间 | Odb | 160 | P107 |
| 7 | `CcodeVcsStatus` | `code_vcs_status.cpp` | 工作区遍历/两态（P107）→XY 三态（P108） | Index | 180 | P107 |
| 8 | `CcodeVcsRev` | `code_vcs_rev.cpp` | 名称→oid、短前缀、`^~`、tag 回退 | Refs | 120 | P107 |
| 9 | `CcodeVcsUtil` | `code_vcs_util.cpp` | hex/原子写/路径校验/`vcs_error:` | — | 150 | P107 |
| 10 | `CcodeVcsWalk` | `code_vcs_walk.cpp` | 父链遍历/拓扑序/`--count`（log 最小实现） | Commit | 100 | P107（完整 P108） |

- **命名决策**：类用 `CcodeVcs*`（CamelCase，对齐 `CcodeKnowledge`）；文件沿用包内 snake_case
  `code_vcs_*.cpp`。现包内 `Ccode_tree`/`Ccode_vcs` 是下划线命名，与 AGENTS §2 的
  `CfileMeta` worker 命名不一致，**P114 统一**（改名成本：`code.cpp`/`code.h`/两个头/文档引用，见 §5.6）。
- **构建同步**：`build.ps1` 源列表 18→28 个 code 源；`build_gen.ps1` 同步（两份列表目前**手工重复**，
  建议抽 `sources.ps1` 共享，避免再次漂移）。
- **不改变契约**：拆分前后 `vcs_*` 输出、退出码、`main_return_value` 语义完全一致；
  现有 7 条 vcs smoke 断言（[smoke.ps1:1258-1278](../../ai/code-package/validation/smoke.ps1)）必须保持绿。
- **单测**：103 §9.5.2 的 4 个 SHA-256 向量（空 blob/tree/commit/`hello\n`）写进
  `CODE_VCS_TEST` guarded main 或 smoke 断言；当前 [code_vcs.cpp:1208-1221](../../src/code/code_vcs.cpp)
  只有空 guarded main。

### 5.3 壳类升级路线（L0 → L1 → L2）

与 [29-git-internals-kb.md:467-513](../../ai/kb/29-git-internals-kb.md) 一致，本文固定为三条规则：

| 级别 | 壳类角色 | 做法 | 约束 |
| --- | --- | --- | --- |
| **L0**（现状） | 词汇表/语义单元 | 保持 `my_init`；命令由 `Ccode_vcs` 实现 | 不给 64 壳各加 action |
| **L1**（P107 起，每轮解冻 1–5 个） | 子命令语义 worker | 每个成熟子命令把语义抽到对应壳，如 `Ccode_add::stage(...)`、`Ccode_commit::make_commit(...)` | 返回 -1/0/1；**不打印 CLI 行**；不实现 `deal_cmd` |
| **L2**（P109 起） | 命令面 worker + 引擎 worker 分层 | 壳承接“一族子命令”的完整语义，引擎按 §5.2 承担可复用能力 | 一个子命令只归一个壳；`Ccode_vcs` 与壳禁止同时实现同一语义 |

**P107 解冻清单（只升 5 个，其余保持 L0）**：
`Ccode_add`（stage/add pathspec）、`Ccode_commit`（commit/commit-tree）、`Ccode_update`（update-index/update-ref）、
`Ccode_checksum`（hash-object 语义标签）、`Ccode_file`（cat-file 语义标签）。
其中后两个命令已实现，升级只是把语义从 `Ccode_vcs` 归位，**不改变行为**。

**壳 ↔ 子命令 ↔ 引擎归属**（与 103/29 对齐）：add/update-index/ls-files→`Ccode_add`/`Ccode_file`+`vcsIndex`；
commit/commit-tree→`Ccode_commit`+`vcsTree/Commit/Refs`；hash-object→`Ccode_checksum`+`vcsOdb`；
cat-file→`Ccode_file`+`vcsOdb`；log/rev-list/show→`vcsWalk`（无壳）；diff→`Ccode_diff`+`vcsDiff`；
branch/tag→`Ccode_tag`+`vcsRefs`；switch→`Ccode_select`+`vcsRefs`；rm/mv/clean→`Ccode_remove/Move/Delete`+`vcsIndex`；
merge→`Ccode_merge`+`vcsMerge`；remote 族→`Ccode_push/pull/fetch/clone`+`vcsOdb/Refs`；
apply 族→`Ccode_patch`+`vcsDiff`；grep→`Ccode_find`+file 包；config→`Ccode_setting`+`vcsRepo`。

### 5.4 删除/合并策略与收益风险

见 §3.6 汇总。补充执行口径：

- **D 组删除**（P114）：删 8 对文件后必须同步 ——
  ① [all_h_include.h:211-277](../../src/all/all_h_include.h) 删 8 行；
  ② `winIwant/winIwant/winIwant.vcxproj` 与 `winIwant-vs2022.vcxproj` 各删 16 条（`ClCompile`+`ClInclude`），
  `winIwant/file/file/file.vcxproj` 删 8 条 `ClCompile`；
  ③ 根 `src/Makefile:6` 通配自动生效，无需改；
  ④ 文档数字：01/103/README/DEVELOPER-GUIDE/AGENTS/kb25/SKILL（§5.8）；
  ⑤ 回归：build/build_gen/smoke/tools_check 全绿。
- **M 组合并**（P114）：先设计 `Ccode_edit`（copy/cut/paste/insert/replace/comment 六方法），
  再加 1 对文件并删 6 对；同步名册同上；**不新增 action**（编辑能力暂不进 CLI）。
- **不建议删 V 组**：它们是 git 子命令的唯一语义归属，删了会逼 `Ccode_vcs` 继续膨胀。
- **不建议删 K 组**：作者词表资产 + `selfhost` B1 对照物；按 AGENTS §10 加缺失注释即可。
- **若用户坚持“全部删壳”**：一次性删除 32 对（V+M+D）会波及 §4.2 全部命令的语义层设计，
  且与 103/29 已定策略冲突 —— 需先解冻 103 策略并重写排程，**不推荐**。

### 5.5 P107 任务分解（建议拆 3 个子任务 + Lead 集成）

| 子任务 | 内容 | 写域 | 验收 |
| --- | --- | --- | --- |
| **P107a 引擎**（必做） | 按 §5.2 拆 10 worker；tree/commit/tag 对象；index v2 codec；refs 原子写；stored-zlib 可选；4 个单测向量 | `src/code/code_vcs*.cpp/.h`、build.ps1/build_gen.ps1 源列表 | build 0 warning；smoke 505 保持；`vcs` 6 子命令输出不变 |
| **P107b 命令面**（P0 链） | `add`/`commit`/`log` + plumbing `commit-tree`/`update-index`/`update-ref`；`.code/config`；HEAD deref | `code_vcs*.cpp`、`code.cpp`（无动作表改动）、smoke.ps1 追加断言 | `vcs_commit=ok sha=<64hex> tree=<64hex>`；两次 commit 幂等；`log --oneline` 链正确；ref 文件单行；`cat-file -p tree/commit` 往返；oracle 见下 |
| **P107c 壳升级 + 文档** | L1：`Ccode_add`/`Ccode_commit`/`Ccode_update`（+2 个标签）；capability 增补；版本回填 | 5 个壳 `.h/.cpp`、`capability.json`、本文回填 | 壳方法被 `Ccode_vcs` 唯一调用；无 CLI 输出；capability ≥37；tools_check 16/16 |
| Lead 集成 | build/build_gen/smoke/action_diff/capability/tools_check/doc_links + commit + tag | 全仓 | commit 一行英文 ≤72；`code-package-p107` |

**P107 oracle（103 §9.5.1/§9.5.2）**：有 git 才跑；`git init --object-format=sha256` +
`git hash-object -t tree|commit --stdin` 复算 tree/commit oid（4 个已实测向量）；
`-c core.autocrlf=false -c core.filemode=false`；无 git 输出 `oracle=skipped`（不算失败）。
**P107 需实测确认**：stored-zlib（SHA-256 仓）能否被 git 读；stat 全零 index 的性能/回写；
Windows `MoveFileExW` 覆盖 rename；`build.ps1` 在 P107 变更后仍 0 warning。

### 5.6 代码风格硬约束（新增/修改代码必须遵守）

| # | 约束 | 检查方式 |
| --- | --- | --- |
| 1 | Tab 缩进、Allman 花括号、成员访问 `this->` | 人工/`format_consistency.py` 类工具 |
| 2 | 返回码三态：`<0` 失败/参数 IO，`0` 成功，`>0` 结果/失败；**不得把摘要/字节数当状态码** | 人工 + 断言 |
| 3 | 平台分支 `#if WINDOWS_OS` / `#if LINUX_OS`，禁止 `#ifdef` | `package_class_audit.py`（`ifdef=0`） |
| 4 | 头文件自足（`<string>/<vector>/<stdio.h>…` 用啥包含啥） | 换编译器编译 |
| 5 | 每个 `.cpp` 末 `#ifndef CODE_X_TEST / #define … 0//1 / #endif` + guarded `main` | 壳模板/引擎均已有 |
| 6 | 新 worker 派生 `Object`、单类单文件、**不实现 `deal_cmd`**、不进动作表 | 评审 |
| 7 | 命名：类 `CcodeVcs*`；文件包内 snake_case `code_vcs_*.cpp`；旧 `Ccode_tree`/`Ccode_vcs` 命名偏差 **P114** 统一 | 本文 §5.2/§5.6 |
| 8 | 原子写/读取上限/路径校验/深度 128/不跟随 symlink（AGENTS §6） | 评审 + 安全断言 |
| 9 | 不 `system()/popen()`；外部命令走 `CcodeProc` | 评审 |
| 10 | 每轮新增 smoke 断言只增不减；数字回填本文 §7 与 103 §7 | 门禁 |

### 5.7 构建脚本与门禁同步（P107 每轮）

| 项 | 现状 | P107 动作 |
| --- | --- | --- |
| `build.ps1` | 18 个 code 源，无壳；[build.ps1](../../ai/code-package/validation/build.ps1) | +10 worker（18→28）；仍不含壳 |
| `build_gen.ps1` | 同上（手工重复源列表） | 同步 +10；建议抽公共 `sources.ps1`（可选） |
| 动作表 | 20 行 + 锚点，`CODE_ACTION_COUNT`=21；`action_diff=20/20/20` | **不改** |
| `actions.kdb` | 20 行 action；首行注释仍写「15 actions」 | 顺手改注释（实现轮写域） |
| `smoke.ps1` | 505 断言；vcs 7 条（:1258-1278） | 追加 add/commit/log 正负例（预计 +8~12，目标 ≥513） |
| `capability.json` | 35 条（35/0/0）；`vcs-object-store` [:39](../../ai/code-package/validation/capability.json) | 新增 `vcs-commit`/`vcs-add`/`vcs-log`（sample 指向 `src/code/code_vcs.cpp`，smoke 标签必须与断言字符串一致） |
| `tools_check.py` | 16 checkers 全过 | 不改；新增检查器才改（+smoke/doc 数字） |
| `doc_links_check.py` | 108 文件/722 链接 | 本文加入后 109/≈740，必须 ok |
| Linux/POSIX | 只编译未运行 | P107 起至少在 CI/本机 `-DLINUX_OS=1` 编译通过 |

### 5.8 文档与数据同步清单（P114 集中修，逐条可核对）

| # | 文件 | 现状（陈旧） | 应改为 |
| --- | --- | --- | --- |
| 1 | [DEVELOPER-GUIDE.md:14](DEVELOPER-GUIDE.md) | 「跑 489 项行为回归」 | 505（P107 后回填新值） |
| 2 | [DEVELOPER-GUIDE.md:64](DEVELOPER-GUIDE.md) | 「BIT0–BIT19，19 行」 | BIT0–BIT20，20 行（+vcs） |
| 3 | [DEVELOPER-GUIDE.md:69](DEVELOPER-GUIDE.md) | 「命令表 17 条」 | 20 条 |
| 4 | [DEVELOPER-GUIDE.md:93](DEVELOPER-GUIDE.md) | 「capability 32 条」 | 35（P107 后 ≥37） |
| 5 | [DEVELOPER-GUIDE.md:104](DEVELOPER-GUIDE.md) | 「actions.kdb 19 动作」 | 20 |
| 6 | [DEVELOPER-GUIDE.md:139](DEVELOPER-GUIDE.md) | 「505/505（pass=497 fail=0）」自相矛盾 | 505/505（pass=505 fail=0） |
| 7 | [DEVELOPER-GUIDE.md:143](DEVELOPER-GUIDE.md) | 「total=32 / 19/19/19」 | 35 / 20/20/20 |
| 8 | [103-p106-git-vcs-map.md:654](103-p106-git-vcs-map.md) | 版本占位 `498→499`（R1 前口径） | 实测 505，P107 目标 ≥513 |
| 9 | [README.md](README.md) | 索引止于 103 | 加 104 行；更新交付状态行 |
| 10 | [01-audit-and-vision.md:26](01-audit-and-vision.md) | 136 文件/66 词条类/274 行真实逻辑 | 168 文件/64 空壳/18 真实类/9,684 行 |
| 11 | [AGENTS.md](../../AGENTS.md) §5 | code 包门禁未列 build 数字 | 补 P107 基线（可选，Lead 定） |
| 12 | `ai/kb/25`、`ai/skills/iwant-code-database/SKILL.md` | 数字/阶段陈旧 | 与 104 同步 |

---

## 6. 风险清单

| # | 风险 | 证据/现状 | 影响 | 缓解 | 触发轮 |
| --- | --- | --- | --- | --- | --- |
| 1 | 动作表增加引发 5 处不同步 | 103 §4.5 配方：`code_action.h`+`.i`+`actions.kdb`+`CODE_ACTION_COUNT`+`action_diff`；`actions.kdb:1` 注释已漂移（15 vs 20） | 编译/静态门禁失败或动作错位 | P107–P113 **不加动作行**；若必须加，按 103 §4.5 五处一次改并跑 `build_gen.ps1`+`action_diff.py` | 未来 |
| 2 | smoke 断言基线变化 | 现 505；`vcs_status=ok untracked=N modified=N` 旧断言（[smoke.ps1:1278](../../ai/code-package/validation/smoke.ps1)）；P108 三态会改输出 | 旧断言失败 | **冻结旧行格式，新信息只追加**（如 `vcs_status_xy ...`）；每轮先跑基线再改 | P108 |
| 3 | tree 命名冲突 | `Ccode_tree` 是 AST（1,405 行），git 目录树必须叫 `CcodeVcsTree`；`ls-tree`/`write-tree` 输出前缀 `vcs_tree=` | 误把 AST 当 git tree；输出歧义 | 103 §2.4/§4.9 已声明；评审红线 | P107 起 |
| 4 | SQL/规范化门禁兼容 | 现有 11 个 SQL、`sql_lint`/`sql_schema_check`（68 表）/`sqlite_sim` 全绿；`code_v3_vcs.sql` 是 P2 可选项（103 §4.6.1） | 新表破坏 schema/索引/模拟器 | P2 再立；沿用 `code_v3_*` 模式 + `schema_meta` 升级行 + 4 表；跑三件套 | P110+ |
| 5 | `Ccode_vcs` 拆分回归 | 1,221 行 → 10 文件；输出契约 7 条 vcs 断言 | 行为漂移/构建漏文件 | 拆分只挪内部结构；`build.ps1`/`build_gen.ps1` 同步；smoke 505 必须保持 | P107 |
| 6 | 性能（大文件/递归） | 单文件 64 MiB 全量读内存（[code_vcs.cpp:22](../../src/code/code_vcs.cpp)）；status 对每个文件全量 hash（无 stat cache）；深度 128 | 大仓 status 慢/内存峰值 | index v2 stat cache（P107）；大对象流式化（P112 前）；benchmark 需实测 | P107/P112 |
| 7 | Windows 路径 | 窄字符 API；`.code` 隐藏目录；`rename` 覆盖需 `MoveFileExW`；>260 长路径会失败；CRLF 影响 blob 哈希 | 平台行为不一致 | 路径上限 4,096/组件 255；明确报错而非静默截断；oracle 统一 `autocrlf=false`；长路径按 103 §4.8 记录限制 | P107 起 |
| 8 | 壳删除的构建面 | `all_h_include.h:211-277`、3 个 vcxproj（132/132/64 条）、根 Makefile 通配、selfhost 对照、8+ 处文档数字 | 旧 Windows 工程编译失败/归档不一致 | P114 一次性执行 + 全门禁回归；P107 不删 | P114 |
| 9 | 壳命名冲突/前缀误匹配 | `Ccode_check` vs 动作 `check`；`Ccode_create` vs legacy 动作；`Ccode_check` 是 `Ccode_checksum` 前缀 | 统计/文档误报 | 本文按词边界扫描；P114 删 D 组消除同名 | P114 |
| 10 | capability 判据弱耦合 | `supported` = sample 存在 + smoke 标签字符串匹配；重命名断言会静默失效（100-p103-freeze 债务 5） | 能力矩阵虚高 | 新增项：sample 指向真实源文件 + smoke 标签用新断言原文；P114 加指纹（可选） | 每轮 |
| 11 | 归档数字漂移已发生 | 489/497/498/499/19 行/32 条/17 条等多处陈旧（§2.6、§5.8） | 文档不可信 | P107 只回填本文 §7；P114 清单化同步 12 处 | P114 |
| 12 | P107 范围过载 | 引擎 10 worker + 6 命令 + 壳升级 + 文档 | 单轮做不完/质量下降 | 拆 P107a/b/c（§5.5）；a 必做、b 可顺延 1 条、c 只升 5 壳 | P107 |
| 13 | `.code` 与 git 不互通 | raw 存储/SHA-256/无 packfile（103 §9.3.7–9.3.9） | 用户误以为可直接 `git` 打开 | `vcs help` 声明差异（103 §4.9）；stored-zlib 可选；不承诺 `.git` 互读 | P107 起 |
| 14 | 数据驱动 help 四处同步 | help 主题白名单：C++ `code_is_data_help_topic`、kdb、SQL、`help_text_check.py TOPICS`（100-p103-freeze 债务 6） | 新增 `vcs` 主题要改 4 处 | P113 前 `vcs help` 保持内置（`Ccode_vcs::cmd_help`），不进数据文件 | P114 |
| 15 | 未实测项被当结论 | build.ps1 本审计轮未重跑；oracle 依赖本机 git；stored-zlib+SHA-256 组合未验证 | 结论偏差 | 本文标「需实测确认」；实现轮必须贴实测输出 | P107 |

---

## 7. 版本占位（Lead 回填）

| 项 | 值 |
| --- | --- |
| 轮次 | **P107**（审计/策略轮；本文只读，实现由 P107 实现轮执行） |
| 文档 | `doc/code-database/104-p107-code-folder-audit.md`（**只新增**，不改其它文件） |
| 审计基线（00:45 快照） | 168 文件/13,041 行；83 类 = 18 真实 + 1 动作宿主 + 64 空壳；空壳 3,200 行（24.5%）；00:47 后 `code_vcs.*` 已被实现轮并发改动（§1.5），实现轮以重测为准 |
| 52 命令分布 | 已实现 5 + 有壳 19 + 缺失 28 = 52；P107 计划补 6（add/commit/log/commit-tree/update-index/update-ref） |
| 动作 | **20 行**（`CODE_ACTION_COUNT`=21）；P107 不新增动作 |
| smoke | **505/505**（2026-12-01 本机实测）；P107 目标 ≥513（只增不减） |
| action_diff | `20/20/20`（实测） |
| capability | **35（35 supported / 0 partial / 0 planned）**；P107 目标 37–38 |
| 静态门禁 | `tools_check=ok checkers=16 failed=0 skipped=0`；`doc_links=ok files=108 links=722`（本文加入前） |
| 构建 | 本审计轮**未重跑** `build.ps1`（避免覆盖产物）；`build.log` 上次 ok；实现轮实测 `0 warning`（回填） |
| 实现轮断言 | `pass=______ fail=0`（Lead 实测回填） |
| commit | `______`（一行英文，≤72 字符；审计轮无 commit） |
| tag | `code-package-p107`（Lead 决定是否推送） |
| 实测时间/环境 | 2026-12-01 00:20–00:45（Asia/Shanghai），Windows + Python 3.12 |

---

## 8. 下一轮（P108）建议

1. **status 三态 XY**：HEAD↔index↔worktree 三列；新增 `vcs_status_xy <XY> <path>` 行，
   **保留** `vcs_status=ok untracked=N modified=N` 旧行与旧断言（风险 2）。
2. **diff**：文本 unified diff 复用 `Cfile::different`；`--staged` 区分 index/HEAD；行数/负结果断言；
   可选 `--opt` = 先 `CcodeOptimize` 归一化再 diff（103 §4.6）。
3. **rev-list**：`vcsWalk` 完整化（父链/`--count`/拓扑序），作为 `log`/`branch` 的内核。
4. **引擎**：新增 `CcodeVcsDiff`（第 11 个 worker）；`Ccode_diff` 升 L1；`CcodeVcsWalk` 补 `--count`。
5. **oracle 三件套**：`git status --porcelain` 集合对比（简单用例）、`git diff` 行数、
   `git log --format=%H` 顺序；无 git 时 skipped。
6. **门禁增量**：smoke 由 513 起只增（预计 +6~10）；capability 增 `vcs-diff`/`vcs-status-three-state`
   （sample 指向 `src/code/code_vcs.cpp`，smoke 标签同步）；`action_diff` 保持 20/20/20。
7. **文档**：P108 新文档编号按 Lead 排；103 §7 记录过「编号 102→103、md 104→105」的改号历史，
   本文占用 104 后，105 归属需 Lead 确认；同时回填本文 §7 与 103 §7 的旧口径（498→实测值）。
8. **不建议 P108 做**：merge/远程/长尾；把 64 壳升级当主线；任何动作表改动。

---

## 9. 证据索引（只读实测，2026-12-01）

| # | 证据 | 输出/事实 |
| --- | --- | --- |
| 1 | 文件统计 | 审计快照：`src/code` 递归 168 文件 = 83 `.cpp` + 83 `.h` + `code_action.i` + `Makefile`（无子目录） |
| 2 | 行数（Python `splitlines`，00:45 快照） | 真实 cpp 8,800 + 真实 h 967 + 壳 cpp 1,984 + 壳 h 1,216 + 动作表 53 + Makefile 21 = **13,041** |
| 3 | 类名扫描 | 83 个 `class C…`；64 个壳类；非壳 19 个（§2.3） |
| 4 | 壳模板 | 64 个 `.cpp` 归一化后 63 同构；`code_class.cpp:27` 唯一空格差异 |
| 5 | 壳引用 | 全 `src/` 按词边界 0 处非自身引用 |
| 6 | 构建列表 | `build.ps1` 18 个 code 源（`code.cpp` + 17 引擎），无壳；`build_gen.ps1` 同 |
| 7 | 名册 | `all_h_include.h:211-277`（code.h + 66 行 code_*）；3 个 vcxproj（132/132/64 条）；根 `src/Makefile:6` |
| 8 | `package_class_audit.py` | 全仓 `ok packages=100 files=6241 classes=3119 issues=2509`；**code 包 83 h / 83 cpp / 83 classes / issues=0**（guard/test/ifdef/space_indent 全 0） |
| 9 | `action_diff.py` | `action_diff=ok actions=20 enum_bits=20 table_words=20` |
| 10 | `capability_check.py` | `capability=ok total=35 supported=35 partial=0 planned=0` |
| 11 | `doc_links_check.py` | `doc_links=ok files=108 links=722`（本文加入前；加入后 109/777） |
| 12 | `tools_check.py` | `tools_check=ok checkers=16 failed=0 skipped=0`（16 项逐条 ok） |
| 13 | `smoke.ps1` | `code-cli: pass=505 fail=0`（exit 0）；vcs 断言 7 条（:1258-1278） |
| 14 | `actions.kdb` | 20 行 action（BIT0–BIT20）；首行注释「15 actions」已陈旧 |
| 15 | `capability.json:39` | `vcs-object-store` supported（P106） |
| 16 | SQL 门禁 | `sql_lint=ok files=11 statements=145 warnings=0`；`sql_schema_check=ok tables=68 refs=91 skipped=0` |
| 17 | R1 子命令 | `run`/`cmd_help`/`cmd_init`/`cmd_hash_object`/`cmd_cat_file`/`cmd_rev_parse`/`cmd_status`（§4.1 行号） |
| 18 | 103 依据 | §2.3/§2.4 52 命令；§2.5 统计；§4.6 复用；§9.4 原型复核（3 处必改 + 9 worker）；§9.5 排程/验收/向量 |
| 19 | kb29 依据 | [29-git-internals-kb.md:467-534](../../ai/kb/29-git-internals-kb.md) L0/L1/L2 复用策略与壳↔子命令映射 |
| 20 | 并发改动（00:52 复核） | `src/code/code_vcs.cpp` 1,221→2,488 行（00:47）、`code_vcs.h` 65→149 行（00:40）、`vcs_oracle.ps1` 新增（00:51）、`code_cli` 重建（00:48）；`src/code` 合计 13,041→14,392 行，文件数 168 不变 |
