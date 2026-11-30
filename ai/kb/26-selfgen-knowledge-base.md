# 26 自我代码生成（Self-generation）：知识库 + 闭环 + 落地

> 承接 `ai/kb/25-code-database-kb.md`（code 库 + code 包）。
> 最终产品：`doc/code-database/05-selfgen-closed-loop.md`、`06-selfgen-landing-plan.md`、
> `code_v3_selfgen.sql`、`prototype/selfgen.py`（**已跑通**）。
> 目标：数据库存语言/范式/模式/API/需求/配方 → code 包读库生成代码 → 验证 → 回流知识 → 自举。

## 0. 一句话结论

自代码生成不是"让 AI 猜代码"，而是**四条件闭环**：知识可执行、产物可验证、失败可诊断、成功可累积。
本次已把四条件落成 **55 → 61 表 schema、G0–G4 分级、九步状态机、10 小时计划**，并用 G1 原型
（知识 JSON → iwant 命令代码 → 结构校验 → C++11 编译 PASS）证明数据/模板层可行。

## 1. 能力分级与现状

| 级别 | 名称 | 现状 |
| --- | --- | --- |
| G0 | `[tag]` 模板填空（`Cclass`/`Ccode`） | ✅ 仓库已有 |
| G1 | 知识驱动组件生成（worker + 动作表 + 派发 + 校验 + 编译） | ✅ **原型跑通**（upper/lower demo） |
| G2 | 需求→蓝图→配方→IR→多文件→验证/修复 | 🟡 设计完成，H5–H7 |
| G3 | 成功/失败回流（`recipe_stat`/`knowledge_delta`） | 🟡 表就绪，H8 |
| G4 | 自举（重新生成 code 包/DDL 并编译） | 🟡 B1–B4 方案，H9 |

## 2. 新增知识模型 v3（28 表，总 61）

| 组 | 表 | 作用 |
| --- | --- | --- |
| 范式（3） | `paradigm/paradigm_feature/lang_paradigm` | 范式、特征、语言支持度 |
| 模式/惯例（6） | `pattern/pattern_role/pattern_impl/idiom/idiom_example` | 设计模式角色/骨架、惯用法正反例 |
| API/库（5） | `library/api_symbol/api_signature/api_example/api_map` | 可调用符号、签名、样例、跨语言映射 |
| 需求/验收（4） | `requirement/requirement_item/acceptance_criterion/spec_constraint` | 可执行验收判据与约束 |
| 蓝图/配方（6） | `blueprint/blueprint_module/recipe/recipe_step/step_binding/recipe_stat` | 生成单元与可复用步骤 |
| 轨迹/学习（5） | `generation_run/gen_artifact/gen_diagnostic/gen_feedback/knowledge_delta` | 回放、修复、学习、审批 |

DDL：`doc/code-database/code_v3_selfgen.sql`（前置 `code_v2.sql`）。

## 3. 九步闭环（状态机）

```
DRAFT→PLANNED→EMITTED→VERIFIED→ACCEPTED→LEARNED
            ↘ repair(≤3) ↖ fail
```

| 步骤 | 读 | 写 |
| --- | --- | --- |
| ingest | requirement/spec_constraint | generation_run |
| scope | lang_capability/language_version | — |
| plan | blueprint/recipe/recipe_step | run.recipe_id |
| bind | step_binding/pattern_impl/idiom/api_* | — |
| emit | code_template/gen_rule | gen_artifact |
| verify | acceptance_criterion/verify_suite | gen_diagnostic |
| repair | gen_diagnostic(mapped_step) | run.attempts |
| accept | — | gen_artifact.accepted |
| learn | gen_feedback | recipe_stat/knowledge_delta(candidate) |

**安全**：`knowledge_delta` 自动只写 candidate；批准后才进检索；生成代码默认只编译不执行。

## 4. G1 原型（可运行证据）

```powershell
python doc\code-database\prototype\selfgen.py `
  --spec doc\code-database\prototype\specs\file_upper_demo.json `
  --out $env:TEMP\selfgen\upper --check --compile
# STRUCT PASS package=file command=upper_demo action=73 class=CfileUpperDemo
# COMPILE PASS file_upper_demo.h (stub Object, C++11)
```

产物：`worker.h/.cpp`、`patch_enum/table/help/dispatch/params.txt`、`manifest.json`（sha256 + 校验）。
G1 只生成骨架与接线，方法体 `TODO(gen)`；语义实现属于 G2。

## 5. 自举（G4）路径

| 阶段 | 内容 | 判据 |
| --- | --- | --- |
| B0 | 建库（v2+v3） | 61 表、种子齐全 |
| B1 | 从 `ast_type` 生成 66 个 `code_*` 词条类 | 编译 0 error，diff 可控 |
| B2 | 用 recipe 生成新命令 | G1 已验证 |
| B3 | 生成动作表/DDL 自身 | 重建成功 |
| B4 | 全量重建 + 72 条 file 命令回归 | 全绿、哈希稳定 |

## 6. 10 小时落地（摘要）

H1 建库 → H2 知识导入 → H3 `CcodeStore` → H4 G1 生产线化 → H5 G2 Python 最小闭环
→ H6 验证层 → H7 修复环 → H8 学习回流 → H9 自举 B1 → H10 20 任务验收。
详见 `doc/code-database/06-selfgen-landing-plan.md`。

## 7. 闭环判据

| 指标 | 目标 |
| --- | --- |
| 20 任务成功率 | ≥80% |
| 一次通过率 | ≥50% |
| 平均修复轮数 | ≤2 |
| C++ 生成编译率 | ≥90% |
| 配方复用率 | ≥60% |
| 自举 B1 | 编译 0 error |
| 同 spec 两次生成哈希 | 一致 |

## 8. 诚实边界

- 原型是 **G1**：生成骨架/接线，不生成语义实现；G2 需要 IR/模板/API 知识才成立。
- 本机无 MySQL，`code_v2/v3` DDL 未实际执行；需在你的 MySQL 8 上跑一遍。
- 16 语言全量词表/语法数据不在本次范围；10 小时计划只覆盖"够 20 任务"的闭集。
- "自我生成"不等于"自我进化"：自动学习默认只进 candidate，必须人工审批。

## 9. 相关文件

| 内容 | 路径 |
| --- | --- |
| 闭环设计 | `doc/code-database/05-selfgen-closed-loop.md` |
| 10 小时计划 | `doc/code-database/06-selfgen-landing-plan.md` |
| v3 DDL | `doc/code-database/code_v3_selfgen.sql` |
| G1 原型 | `doc/code-database/prototype/selfgen.py`、`knowledge.json`、`specs/` |
| 前置设计 | `doc/code-database/02-database-design.md`、`code_v2.sql` |
| 技能卡 | `ai/skills/iwant-code-database/SKILL.md` |
