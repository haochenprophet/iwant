# 05 自我代码生成闭环：从知识库到可验证代码

> 目标：**数据库存语言/范式/模式/API/需求/配方，code 包读库生成代码，生成结果验证后回流知识库。**
> 已跑通的 G1 原型：[`prototype/selfgen.py`](prototype/selfgen.py)（知识 JSON → iwant 命令代码 → 结构校验 → C++11 编译 PASS）。
> 前置：`02-database-design.md`（33 表）、`code_v2.sql`；本闭环新增 28 表：`code_v3_selfgen.sql`。

## 1. "自我代码生成"的准确定义

不是"AI 凭空写代码"，而是**可验证、可回放、可累积的知识驱动生成**：

```
知识库（语言/范式/模式/API/配方/模板）
   ↓ 检索 + 绑定
需求 → 计划（blueprint + recipe）→ 生成（IR/模板）→ 验证（编译/测试）
   ↓ 失败：诊断 → 修复（≤3 轮）         ↓ 成功
   └────────────── 回流：配方统计 / 新配方 / 诊断规则 ──────────────┘
   ↓
自举：用生成器重新生成 code 包自身（词条类/动作表/注册表）并编译通过
```

闭环成立的四个必要条件（缺一不可）：

1. **知识可执行**：每条知识（关键字/模式/配方/API）都有稳定 id 与结构化字段，能被程序查询。
2. **生成可验证**：产物必须过语法/编译/测试，不靠"看起来对"。
3. **失败可诊断**：验证错误能映射回具体的 recipe_step / 模板 / 约束。
4. **成功可累积**：验证过的生成记录（配方+绑定+产物哈希）入库，下次可复用；失败也入库成规则。

## 2. 能力分级 G0–G4

| 级别 | 名称 | 输入 | 输出 | 现状 |
| --- | --- | --- | --- | --- |
| G0 | 模板填空 | `[tag]` + 类名 | `.h/.cpp` 骨架（`Cclass`/`Ccode`） | ✅ 仓库已有 |
| G1 | 知识驱动组件生成 | 组件 spec + 包知识 JSON | worker + 动作表/派发补丁 + 校验 + 编译 | ✅ **本次原型跑通** |
| G2 | 需求驱动模块生成 | 自然语言/结构化需求 | blueprint → recipe → IR → 多文件模块 → 编译/测试 | 🟡 设计完成（06 计划） |
| G3 | 反馈学习 | G2 的成功/失败轨迹 | 新 recipe / 诊断规则 / 参数先验 | 🟡 表与流程就绪 |
| G4 | 自举 | 数据库中的自身模型 | 重新生成 code 包与 DDL，编译通过且 diff 可控 | 🟡 分步方案 |

G1 原型证据（本机实测）：

```
$ python doc/code-database/prototype/selfgen.py --spec .../file_upper_demo.json --check --compile
STRUCT PASS package=file command=upper_demo action=73 class=CfileUpperDemo
COMPILE PASS file_upper_demo.h (stub Object, C++11)
```

产物：`worker.h/.cpp`、`patch_enum.txt`、`patch_table.txt`、`patch_help.txt`、`patch_dispatch.txt`、
`patch_params.txt`、`manifest.json`（含每个文件 sha256、action 值、校验结果）。

## 3. 知识模型 v3（在 33 表上新增 28 表）

### 3.1 语言/范式/模式（8）

| 表 | 关键列 | 回答什么 |
| --- | --- | --- |
| `paradigm` | `name, kind(oop/functional/procedural/declarative/concurrent)` | 世界有哪些编程范式 |
| `paradigm_feature` | `paradigm_id, name, description` | 范式包含哪些特征（封装/继承/高阶函数/惰性…） |
| `lang_paradigm` | `language_id, paradigm_id, support(full/partial/emulated)` | 哪门语言支持哪个范式、支持到什么程度 |
| `pattern` | `name, category(creational/structural/behavioral/idiom), intent, forces` | 设计模式/惯用法（意图与约束） |
| `pattern_role` | `pattern_id, role_name, role_kind(type/function/module), cardinality` | 模式里的角色与数量 |
| `pattern_impl` | `pattern_id, language_version_id, skeleton_template, notes, confidence` | 某语言下的模式骨架 |
| `idiom` | `name, language_version_id, before_form, after_form, rationale` | 语言惯用法（如 Python 推导式、Go error 检查） |
| `idiom_example` | `idiom_id, before_code, after_code, source_url` | 惯用法的正反例 |

### 3.2 API/库知识（5）

| 表 | 关键列 | 用途 |
| --- | --- | --- |
| `library` | `name, language_version_id, kind(std/core/third-party), version` | 库 |
| `api_symbol` | `library_id, name, kind(class/function/macro/type), namespace, since_version` | 可调用的符号 |
| `api_signature` | `symbol_id, params(JSON), returns, template_params, throws` | 签名（生成调用代码的依据） |
| `api_example` | `symbol_id, code, language_version_id, verified` | 调用样例（可做 few-shot/模板） |
| `api_map` | `src_symbol_id, dst_symbol_id, mapping_kind, confidence` | 跨语言等价 API（`std::vector` ↔ `[]T`） |

### 3.3 需求/规格（4）

| 表 | 关键列 | 用途 |
| --- | --- | --- |
| `requirement` | `title, text, language_version_id, project_id, priority, status` | 一条需求 |
| `requirement_item` | `requirement_id, seq, kind(function/performance/interface/quality), text` | 可验收条目 |
| `acceptance_criterion` | `item_id, kind(compile/run/output/static), expr, expected` | 验收判据（必须可执行） |
| `spec_constraint` | `requirement_id, name, kind(api/perf/security/style), expr` | 约束（不许用 X、必须用 Y） |

### 3.4 蓝图/配方（2 + 4）

| 表 | 关键列 | 用途 |
| --- | --- | --- |
| `blueprint` | `name, kind(cli-command/worker/module/project), language_version_id, description` | 模块蓝图（生成的最小单元模板） |
| `blueprint_module` | `blueprint_id, seq, module_name, artifact_kind(header/source/table/registration), required` | 蓝图包含哪些产物 |
| `recipe` | `name, blueprint_id, src_lang_version_id, dst_lang_version_id, success_count, fail_count, status` | 一条可复用生成配方 |
| `recipe_step` | `recipe_id, seq, step_kind(collect/bind/emit/verify), template_id, condition` | 配方步骤 |
| `step_binding` | `recipe_step_id, name, value, source(table/column/const/param)` | 步骤参数绑定（角色→知识） |
| `recipe_stat` | `recipe_id, success, fail, avg_ms, last_used_at, confidence` | 配方统计（G3 学习依据） |

### 3.5 生成轨迹/反馈（5）

| 表 | 关键列 | 用途 |
| --- | --- | --- |
| `generation_run` | `requirement_id, recipe_id, status, started_at, ended_at, attempts` | 一次生成任务 |
| `gen_artifact` | `run_id, path, sha256, kind, accepted` | 产物 |
| `gen_diagnostic` | `run_id, artifact_id, stage(syntax/compile/test), line, code, message, mapped_step_id` | 诊断（可映射回步骤） |
| `gen_feedback` | `run_id, signal(success/fail/human), score, comment` | 反馈 |
| `knowledge_delta` | `run_id, table_name, row_json, status(candidate/approved/rejected)` | 知识增量（G3 学习产物，需审批） |

**总量**：33（v2）+ 28（v3）= **61 表**。完整 DDL：`code_v3_selfgen.sql`。

## 4. 生成流水线（九步状态机）

```
DRAFT ──ingest──► PLANNED ──bind──► EMITTED ──verify──► VERIFIED ──accept──► ACCEPTED ──learn──► LEARNED
                    │                   │                    │
                    │                   └──repair(≤3)◄──────┤ fail
                    └──────────► FAILED ◄──────────────────┘
```

| # | 步骤 | 读表 | 写表 | 算法要点 |
| ---: | --- | --- | --- | --- |
| 1 | ingest | `requirement/requirement_item/spec_constraint` | `generation_run` | 解析需求，抽取语言/目标包/验收判据 |
| 2 | scope | `language_version/lang_capability/file_ext/project` | — | 选版本；能力不足 → 拒绝并说明缺哪级 |
| 3 | plan | `blueprint/blueprint_module/recipe/recipe_step` | `generation_run.recipe_id` | 选蓝图与配方；步骤排序；冲突检测 |
| 4 | bind | `step_binding/pattern_impl/idiom/api_symbol/api_signature` | — | 角色→知识行绑定；缺绑定 → 报缺口 |
| 5 | emit | `code_template/gen_rule/ast_type/token` | `gen_artifact` | 模板/IR 生成文件；确定性格式（import 排序、换行） |
| 6 | verify | `acceptance_criterion/verify_suite` | `gen_diagnostic` | 语法→编译→测试→输出比对；每级失败即停 |
| 7 | repair | `gen_diagnostic/mapped_step` | `generation_run.attempts` | 诊断→步骤→换模板/换绑定/调参；最多 3 轮 |
| 8 | accept | — | `gen_artifact.accepted` | 全部验收判据通过；产物哈希入库 |
| 9 | learn | `recipe_stat/gen_feedback` | `recipe_stat/knowledge_delta` | 更新置信度；新配方进 candidate（默认不自动生效） |

**硬规则**：

- 生成器**不执行**生成代码去"看效果"，除非 `verify_suite.sandbox` 明确允许；默认只编译不运行。
- 任何"知识增量"必须 `approved` 状态才进入检索；自动只写 `candidate`。
- 同一 `generation_run` 的产物/诊断/反馈必须可在 `run_id` 下完整回放。

## 5. 自举（G4）四步

| 阶段 | 做什么 | 验证 |
| --- | --- | --- |
| B0 | 手工建 `code_v2/v3` 库 + 种子（当前） | 表数/种子数校验 |
| B1 | 从 `ast_type/token` 生成 `src/code/code_*.{h,cpp}` 词条类 | 生成物编译；与仓库现有 66 类 diff 可控 |
| B2 | 用 recipe `iwant-add-command` 生成新命令（worker+动作表+派发） | G1 原型已验证（upper/lower demo） |
| B3 | 用模板生成 `code_action.h/.i` 与 DDL 本身（`schema_meta` 驱动） | 重新建库成功；diff 为空 |
| B4 | 全量重建：生成器→生成 code 包→编译→跑 72 条 file 命令回归 | 全绿 + 产物哈希稳定 |

## 6. 闭环判据（可度量）

| 指标 | 目标 | 测量方式 |
| --- | --- | --- |
| 生成任务成功率 | ≥80%（20 任务集） | `generation_run.status=accepted` |
| 一次通过率 | ≥50% | `attempts=1` |
| 平均修复轮数 | ≤2 | `attempts` 均值 |
| 生成代码编译率 | ≥90% | `verify` 阶段 syntax/compile |
| 配方复用率 | ≥60% | 二次同类任务命中已有 recipe |
| 自举一致性 | diff=0 或白名单 | B1/B4 产物哈希对比 |
| 知识增量质量 | 人工审批通过率 ≥70% | `knowledge_delta` 统计 |

## 7. 与作者思维体系的对应

| 手稿/README（`ai/kb/22`） | 本闭环 |
| --- | --- |
| 词法优先：先命名后实现 | `language/token/ast_type` 先入库，生成器后消费 |
| 全联→机联→条件系统 | `requirement→blueprint→recipe` 是"条件化的机联"；`knowledge_delta` 回到全联 |
| 返回记忆量 | `generation_run/gen_artifact/gen_diagnostic` 是"记忆量" |
| 时序思维空间 | `run.started_at/ended_at`、`debug_event.seq` 形成可回放时间轴 |
| 群结构×群联 | `recipe × step_binding`：结构乘绑定 = 生成效果 |
| 自举（无枪无炮，自造自身） | B1–B4：生成器生成自身并编译 |

## 8. 原型使用（G1，已可运行）

```powershell
cd E:\github\iwant
python doc\code-database\prototype\selfgen.py `
  --spec doc\code-database\prototype\specs\file_upper_demo.json `
  --out $env:TEMP\selfgen\upper --check --compile
# 期望：STRUCT PASS ... / COMPILE PASS ...
```

- `knowledge.json`：包知识（namespace/command class/动作枚举/动作数/动作表）——`code_v2` 数据库的最小 JSON 镜像。
- `specs/*.json`：组件需求（command/class/method/arg/help/worker_header）。
- 产物含 `patch_*.txt`：枚举、动作表、HELP、`do_action` 分支、参数说明——可人工合入真实包。
- **注意**：G1 只生成骨架与接线，方法体是 `TODO(gen)`；语义实现属于 G2（IR/模板/API 知识）。

## 9. 安全与纪律

- 生成产物先写临时目录，校验/编译通过才允许合入；`--out` 不允许指向 `src/` 根（由脚本约束）。
- 生成代码默认不执行；验证仅编译/静态检查；运行类验证必须 sandbox + 超时 + 输出上限。
- 配方/模板变更必须走 `knowledge_delta(candidate→approved)`，不允许学习循环直接改生产知识。
- 生成器与数据库连接串不入库明文；沿用 `AGENTS.md` 安全规则。
- 所有生成记录保留 `run_id` 与产物哈希，可回滚、可审计。
