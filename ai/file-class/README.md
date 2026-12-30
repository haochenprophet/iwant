# ai/file-class

> **File Tree（2026-12-31，10 轮完成）**：`src/file` 现为 19 文件 / 9 类 / 73 动作；新增 `CfileTree` + `ftree` 与 Linux 门禁（`validation/file_tree_check.py` 等 5 个）及 Windows stub 语法门禁；设计/限制/审计见 `doc/file/file-class/15-file-tree.md`、`16-file-tree-audit.md`、`PROGRESS.md`。 —— `src/file` 模块级纵深工作区

> 这是「file-class 智能体」在 2026-11-28 一轮工作中的 **AI 生成与工作空间**。
> 依据仓库约定（`ai/README.md`）：AI 的草稿、自检、脚本、构建产物放在 `ai/`；**最终交付在** [`doc/file/file-class/`](../../doc/file/file-class/README.md)。

## 目录

| 路径 | 内容 | 状态 |
| --- | --- | --- |
| [`_brief.md`](_brief.md) | 唯一事实基线与写作契约：已核实事实（含行号）、文献 ID 表 S01–S60、分区边界、条目模板、质量红线 | 定稿 || `drafts/` | 11 篇草稿：`01` 五层框架、`02` API 全参考、`03` CLI 机理、`04` 代码风格、`05` 缺陷 F-01..F-40、`06` 文献、`opt-01..05`（300 条优化） | 已提升到 `doc/` |
| `notes/` | 8 份子任务自检 + 文献核实记录 + 2 个可复跑校验脚本 | 过程证据 |
| `tools/kb_check.py` | 校验/导出工具：编号连续性、8 字段、优先级配额、引用完整性、近重复；导出 CSV/JSON/索引/动作表 | 可复跑 |
| `tools/command_catalog.py` | 命令目录校验/导出：124 条命令的编号连续、命令词/别名唯一、43 条旧词全覆盖；导出 `commands.json`/`.csv`/`--help` 草稿 | 可复跑 |
| `tools/promote.py` | 把 `drafts/` 定稿提升到 `doc/file/file-class/`（加定稿说明、保留 H1） | 可复跑 |
| `agent/` | DSH 智能体 `file-class` 的 bundle（`package.json` + `cordis.patch.yml`），已安装并激活 | 已安装 |
| `validation/` | Linux 验证壳：`file_tree_check.py`（API+CLI+差分，normal/ASan/debug）、`file_tree_fuzz.py`、`file_legacy_check.py`、`file_win_syntax_check.py`、`file_tree_bench.py`；Windows：`build.ps1`/`smoke.ps1`/`security.ps1` | 2026-12-31 |
| `artifacts/` | 参考实现构建产物：`file2.exe`（Windows，Zig/clang 构建）+ 5 个 `*.linux.o`（Linux-musl 交叉编译验证） | 证据 |

## 怎么复跑

```powershell
# 校验 300 条（0 error / 0 warning 为通过）
python ai/file-class/tools/kb_check.py check

# 重新生成 doc 侧数据、总索引、动作表
python ai/file-class/tools/kb_check.py all

# 重新把草稿提升到 doc（会覆盖 doc 侧 01–06 与 07-optimizations/01–05）
python ai/file-class/tools/promote.py
```

参考实现的编译/测试命令见 [`../../doc/file/file-class/refsrc/README.md`](../../doc/file/file-class/refsrc/README.md) §3。
注意：构建用的 Zig 工具链（约 363 MB）验证完已从本工作区删除，需要时按 README 的 pip 命令重装。

## 工作方式（可复用）

1. 先写 `_brief.md`：把「已核实事实 + 行号 + 文献契约 + 模板 + 边界」固化成唯一基线，避免多智能体各写各的。
2. 用共享任务板（`team_task_*`）切 8 个写作用域互斥的 task（KB×2、文献×1、优化×5），每个 task 声明 `write_scopes`，子智能体先 claim 再写。
3. 每个子任务必须交「自检报告」：条数、编号、字段、优先级、引用、抽查行号、不确定项。
4. 主智能体只做三件事：**校验**（脚本）、**去重/关联**（跨区 8 组）、**定稿**（提升 + 抬头 + 索引）。
5. 300 条编号是契约：`O-001`–`O-300` 全局唯一，不重排、不复用。

## 与既有资产的关系

- `ai/kb/`：项目级知识（12 篇）。本工作区与之冲突处一律以源码为准，并在 `01` 篇第 8 节记录了 `ai/kb/18-file-package.md`（尚未落地）与源码不符的两处描述（`Cfile` 未引用 `CfileAllot`）。
- `ai/skills/iwant-package/`：建包规范。本工作区产出的 `iwant-file-class` 技能卡是它在 `src/file` 上的事实版。
- `ai/skills/iwant-file-class/SKILL.md`：可加载技能卡，DSH 智能体 `file-class` 通过 `customSkillDirs` 指向 `ai/skills` 自动获得。
