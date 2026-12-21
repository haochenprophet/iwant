# doc/tree — 树理论、全仓树代码与通用树类库

> 状态（2026-12-22）：`src/tree` 新实现为本轮 tree-upgrade（基线 commit `f04597da`，代码与文档同批提交）。
> 本文是 `doc/tree/` 的目录索引、阅读顺序与复跑命令；理论/本体/四维模型见 `01-tree-theory.md`，全仓树代码盘点见 `02-tree-code-inventory.md`，类库 API/验证/边界见 `03-tree-class-library.md`。
> 知识库与技能卡：`ai/kb/47-tree-knowledge.md`、`ai/skills/iwant-tree/SKILL.md`。

## 目录

| 文件 | 内容 | 什么时候读 |
| --- | --- | --- |
| [01-tree-theory.md](01-tree-theory.md) | 9 张图逐一解析（`doc/tree/*` 8 张 + `doc/timetree.jpg`）；通用树本体；四维时空 / Object / 世界模型；CS 树理论；问题→树五步法；仓库树代码谱系与旧缺陷修复摘要 | 第一次理解“为什么任何事物可以成树”、写文档/设计/评审前 |
| [02-tree-code-inventory.md](02-tree-code-inventory.md) | 全仓 C++ 树代码逐文件盘点（00:08 快照）：`src/tree` 旧桩 vs 新库、`Ccode_tree`/`Ccode_vcs_tree`/`Ckeyword_tree`、`Ctimetree`/`Ctimeline`/`TimePoint`、hardware/domain 占位类、object family/relation、算法 demo、旧缺陷与未改契约 | 改/删/复用任何树相关代码前；审计“哪些是真实实现、哪些是占位” |
| [03-tree-class-library.md](03-tree-class-library.md) | `src/tree` 文件结构、核心模型、16 个 `build_*` 入口、各 builder 用法、23+generic code tree、4D/Object/World、验证与门禁、边界清单、扩展指南 | 使用/扩展 `src/tree`；接 code tree；加语言/加树类型前 |
| [single-tree.png](single-tree.png) | 单棵通用树剪影 | 看“树原型” |
| [multi-tree.jpg](multi-tree.jpg) | 36 种树形剪影（一树多形） | 看“形态参数化” |
| [multi-tree-2.png](multi-tree-2.png) | 12 种异构树形/方块层级 | 看“节点 glyph/包含层级” |
| [tree-with-roots.png](tree-with-roots.png) | 树冠 + 根系 | 看“根/祖先/来源方向” |
| [3d-tree.jpg](3d-tree.jpg) | 3D 渲染多干树/垂根 | 看“空间嵌入/共享根” |
| [taiji-tree.jpg](taiji-tree.jpg) | 太极→阴阳→四象→八卦；二进制/十进制 0..7 | 看“完全二叉树 + 位/状态” |
| [ai-tree.jpg](ai-tree.jpg) | 状态/转移树 + 粉色选中路径 | 看“决策/状态转移树” |
| [e-tree.jpg](e-tree.jpg) | 玻璃盒中的能量/电路树，根部电路板 | 看“四维盒中的硬件/能量树” |
| [../timetree.jpg](../timetree.jpg) | 圆形系统发育树；时间环 4000 Myr；根=起源，叶=现存类群 | 看“时间之树/生命树” |

### 配套入口（目录外）

| 路径 | 内容 |
| --- | --- |
| [`ai/kb/47-tree-knowledge.md`](../../ai/kb/47-tree-knowledge.md) | 事实层 KB：状态框、9 图速查、本体/4D/CS 速查、仓库树代码摘要、API/示例、验证证据、边界 |
| [`ai/skills/iwant-tree/SKILL.md`](../../ai/skills/iwant-tree/SKILL.md) | 可加载技能卡：何时用、核心模型、五步法、code tree 流程/API、4D 方法、验证、常见坑、文件索引 |
| [`ai/tree-class/validation/`](../../ai/tree-class/validation/) | `smoke.py`、`build.py`、`harness_main.cpp`（476 断言）、`stub/`、`samples/`（24 份样本） |
| [`ai/tree-class/knowledge/tree_languages.kdb`](../../ai/tree-class/knowledge/tree_languages.kdb) | 23 语言 profile 数据（生成物，勿手改） |
| [`ai/tree-class/tools/tree_languages_check.py`](../../ai/tree-class/tools/tree_languages_check.py) | `--check` 校验 / `--write` 重新生成 profile 表 |

## 阅读顺序（按目标）

| 目标 | 路径 |
| --- | --- |
| 只想知道“树理论/图片讲什么” | 01 §1（九图）→ 01 §2–§3（本体/4D）→ 01 §0 结论 |
| 想知道全仓有哪些树代码、哪些是占位 | 02 → 01 §6（谱系摘要）→ 47 §5 |
| 要用/改 `src/tree` | 03 → 47 §2/§6/§8 → 技能 `iwant-tree` → 01 §4（CS 理论） |
| 要接任意语言 code tree / 未来解释器 | 03 §5 → 01 §4.2 → 技能 `iwant-tree` → `ai/tree-class/knowledge/tree_languages.kdb` |
| 要做 4D / Object / 世界树 | 01 §3 → 03 §6 → 47 §3 → 技能 `iwant-tree` 的 4D 方法 |
| 要建新的领域树（power/clock/reset/voltage/知识树） | 01 §1.8/§5 → 03 §4 → `CtreeSpec` + domain/knowledge builder |
| 接手验证/回归 | 03 §7/§8 → 本页“复跑命令” → 47 §7 |
| 排查旧代码/旧缺陷 | 02 → 01 §6 → `git show f04597da:src/tree/...` |

## 复跑命令（只读；不修改代码）

```bash
# 1) 一份命令：语言数据门禁 → 构建(-Werror) → 476 断言 harness → 真实头 -fsyntax-only
python3 ai/tree-class/validation/smoke.py
# 期望输出：
#   tree_languages: ok profiles=23 keyword_languages=22 keyword_files=22 kdb_bytes=15056
#   tree validation: build ok (15 sources)
#   TREE pass=476 fail=0
#   real_headers=ok files=13
#   tree validation: PASS

# 2) 单独跑语言 profile 数据校验（smoke 已包含；当前实测）
python3 ai/tree-class/tools/tree_languages_check.py --check
#   tree_languages: ok profiles=23 keyword_languages=22 keyword_files=22 kdb_bytes=15056

# 3) 只重编验证二进制（不跑 harness）
python3 ai/tree-class/validation/build.py --out /tmp/iwant_tree_validation/tree_test

# 4) 快照口径（行数以复跑为准，引用时注明快照日期）
wc -l src/tree/*
git status --porcelain=v1 -uall -- src/tree ai/tree-class
git log -1 --oneline                         # 基线：f04597da

# 5) 改 profile 表后重新生成 kdb（会写文件，仅在开发时执行）
python3 ai/tree-class/tools/tree_languages_check.py --write
```

改到仓库公共契约/索引时再按需跑（本轮文档未改这些目标之外的代码/数据）：

```bash
python3 ai/tools/check_hygiene.py
python3 ai/tools/codebase_survey.py --check
python3 ai/tools/vs_project_sync.py --check
python3 ai/tools/portability64_audit.py --check
```

## 状态与边界（先看再引用）

- **基线 vs 本轮实现**：HEAD `f04597da` 的 `src/tree` 是旧桩（8 文件 310 行；旧摘要 318 行为另一口径，见 02）；当前实现为本轮 tree-upgrade（13 `.cpp` + 12 `.h` + `Makefile`，`wc -l src/tree/*` 在 2026-12-22 00:10 快照为 11,226 行；代码与文档同批提交）。行数以复跑为准；用文件/函数/命令与快照日期。
- **旧兼容守卫**：旧 `TREE_TEST` 栈树守卫已在 `src/tree/tree.cpp` 恢复；其等价旧行为由 `ai/tree-class/validation/harness_main.cpp::test_legacy_nodes` 覆盖。
- **口径先后**：02 为 00:08 盘点快照；其后 `TREE_TEST` 恢复、VS 同步、行数微调已收口，最终状态以本页/01/03/47（00:10 快照）为准；02 更新后以 02 为准。
- **未改的旧组件**：`Ccode_tree`（`code_tree/1`、8 语言启发式、`tree`/`tree_find` 命令动作）、`Ccode_vcs_tree`（Git tree，oracle 锁定）、`Ckeyword_tree`、`CcodeParser`/`Ckeyword_exec`；`Ctimetree` 与 `src/hardware/*_tree` 等 12 个领域类仍是空壳。详见 02。
- **验证边界**：`smoke.py` 依次跑语言数据门禁、`build.py`、476 断言、真实头 `-fsyntax-only`；行为测试用 `ai/tree-class/validation/stub` 的 Object/time 迷你桩；未做 MSVC/Windows 实编，未跑原 PowerShell 全量套件；生产解释器桥、连续物理/3D、完整语法 parser 未实现。
- **工程门禁**：VS 已同步（winIWant 两个全量工程 `added=17`，`vs_project_sync=ok projects=3`）；`codebase_survey.py` 已刷新（`packages=103 files=7357 actions=419`）；最终 `smoke.py` / `tree_languages_check.py --check` / `vs_project_sync.py --check` / `codebase_survey.py --check` / `check_hygiene.py` 复跑结果见 `02` §6 与 `03` §7。
- **数据优先**：语言词表/扩展名/块配对在 `ai/tree-class/knowledge/tree_languages.kdb`，由 `tree_languages_check.py --write` 生成；不要手改，也不要让 `src/tree` 硬编码语言关键字。
- **不夸大**：`generic` 未知语言只出 token/statement/block 骨架并写 `unknown-language` 诊断，不猜声明；`domain` builder 做结构与数值告警，不是电气/时序求解器；`TimeTree`/`WorldTree` 是离散时间线/快照，不是系统发育或物理仿真；`Ctree` 没有独立 CLI/action，当前通过 C++ API / 验证 harness 使用，旧 `code tree` CLI 仍走 `Ccode_tree`。
