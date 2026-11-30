# 06 自我代码生成：10 小时落地方案

> 对应闭环：[`05-selfgen-closed-loop.md`](05-selfgen-closed-loop.md)；知识库：`code_v2.sql` + `code_v3_selfgen.sql`。
> 现实约束：本机无 MySQL 客户端、无 g++/MSVC SDK，只有 Zig clang + Python；因此 10 小时的目标是
> **把 G1 生产关系化 + 跑通 G2 最小闭环 + 设计验证 G4 自举**，不是"10 小时造出完整多语言编译器"。

## 0. 10 小时的目标与边界

**10 小时结束时必须能演示**：

1. 一条需求（JSON）→ 从知识库选配方 → 生成 iwant 风格组件（worker + 动作表 + 派发补丁）→ 结构校验 + C++11 编译通过（G1 生产线化）。
2. 同样流程生成一个 **Python 函数**（跨语言最小样例），用 `python -m py_compile` 验证（G2 最小闭环）。
3. 一次**失败→诊断→修复→通过**的完整记录（`generation_run/gen_diagnostic` 可回放）。
4. 自举 B1：从 `ast_type` 生成 10 个 `code_*` 词条类，编译通过，与仓库版本 diff 可控。

**明确不在 10 小时内**：完整 C++/Rust 语义、全 16 语言、DAP 调试、MySQL 全量迁移执行（需你的 MySQL 实例）。

## 1. 前置检查（H0，30 分钟）

| 项 | 检查 | 不满足时 |
| --- | --- | --- |
| MySQL 8.0+ | `mysql --version` 且能登录 | 先用 SQLite/Python 内存版知识镜像跑 G1/G2；DDL 延后 |
| 编译链 | `python -m ziglang c++ --version`（或 g++/clang++） | 用 Zig；验证脚本已支持 |
| Python | 3.10+ | 升级；prototype 只用标准库 |
| 运行验证器 | `python`/`node` 至少一个 | G2 只做 py_compile；其余跳过并标 skip |
| 仓库 | `git status` 干净 / 新分支 `feature/selfgen` | 先切分支，禁止在 master 直接试验 |

## 2. 十小时任务表（每小时一个可验收块）

| 小时 | 任务 | 产出文件 | 验收门（必须贴证据） |
| --- | --- | --- | --- |
| H1 | **库落地**：执行 `code_v2.sql`+`code_v3_selfgen.sql`+迁移；统计表/种子 | `doc/code-database/*.sql`（已有） | 表数=61；language=16；token_type=10；插入 1 条 requirement |
| H2 | **知识导入**：C++/Python 词表各 ≥200 条；4 个 pattern、6 个 idiom、5 个 API | 导入脚本 `tools/import_knowledge.py` | 查询能按语言/优先级列词法；pattern/idiom 可检索 |
| H3 | **CcodeStore**：连接/查询/事务（或 JSON 镜像先行） | `src/code/code_store.{h,cpp}` | `code lang cpp` 打印能力矩阵；断库报错可读 |
| H4 | **G1 生产线化**：把 `prototype/selfgen.py` 接入 C++ 动作 `code gen`（Python 可先做后台） | `selfgen.py` 增强 + `code gen` 设计 | 2 个 spec 生成+编译 PASS（已有基础） |
| H5 | **G2 最小闭环**：需求 JSON → recipe（Python 函数）→ 生成 → `py_compile` | `specs/py_*.json`、`recipes` 数据 | 1 个 Python 函数端到端通过 |
| H6 | **验证层**：语法/编译/输出三类检查器；错误结构化 | `verify_*.py` 或 C++ `CcodeVerify` | 正例 PASS、反例 FAIL 且诊断含行号 |
| H7 | **修复环**：诊断→步骤→换模板/绑定；≤3 轮 | repair 逻辑 + `gen_diagnostic.mapped_step_id` | 人为造 1 个失败，2 轮内自动修复 |
| H8 | **LEARN 回流**：成功写 `recipe_stat`；新配方进 `knowledge_delta(candidate)` | 写库/JSON 记录 | 二次同类任务命中已有 recipe；统计可见 |
| H9 | **自举 B1**：从 `ast_type` 生成 10 个 `code_*` 类并编译 | 生成目录 + 编译日志 | 编译 0 error；与仓库 diff 有清单 |
| H10 | **验收与文档**：20 任务集跑分、指标表、录屏/日志、提交 | `report.md` + commit | 成功率/编译率/修复轮数达标；文档更新 |

> 若 H1 因无 MySQL 阻塞：把 H1 改为"JSON 知识镜像 + SQLite 适配器"，DDL 保留待执行；其余小时不变。

## 3. 20 任务验收集（G1/G2）

| # | 任务 | 类型 | 通过判据 |
| ---: | --- | --- | --- |
| 1–6 | 给 file 包加 6 条命令（upper/lower/reverse/wordcount/sha1/head2） | G1 C++ | 结构校验 + 编译 PASS |
| 7–10 | 给 text 包加 4 条命令 | G1 C++ | 同上 |
| 11–14 | 生成 4 个 Python 函数（read/write/hash/grep 封装） | G2 Python | `py_compile` + 输出比对 |
| 15–17 | 生成 3 个 Go 函数 | G2 Go | `go vet`/`go build`（有 Go 时） |
| 18 | 需求含歧义 → 应拒绝并说明缺什么 | 负例 | 返回 rejects + 原因 |
| 19 | 注入不可用 API → 修复环换绑定 | 修复 | ≤3 轮通过 |
| 20 | 自动生成的知识增量未经审批 → 不生效 | 安全负例 | 检索仍用旧配方 |

## 4. 指标（H10 统计）

| 指标 | 目标 | 实测（H10 填） |
| --- | --- | --- |
| 20 任务成功率 | ≥80% | |
| 一次通过率 | ≥50% | |
| 平均修复轮数 | ≤2 | |
| C++ 生成编译率 | ≥90% | |
| Python 生成编译率 | ≥80% | |
| 配方复用率 | ≥60% | |
| 自举 B1 编译 | 0 error | |
| 生成物哈希稳定（同 spec 两次） | 完全一致 | |

## 5. 角色与协作（最小配置）

- **实现者 1 人**：DDL/知识导入/C++ worker/Python 原型。
- **评审者 1 人**（可同人不同时段）：每 H 结束看证据；重点审"生成的知识是否被误当事实"。
- **数据 owner**：pattern/idiom/API 每条必须有来源（标准/官方文档 URL），禁止编造。

## 6. 风险与对策

| 风险 | 概率 | 对策 |
| --- | --- | --- |
| 无 MySQL 实例，H1 卡住 | 高 | JSON 镜像先跑；DDL 单独验证 |
| 知识数据量爆炸（词表/语法数千行） | 高 | 只导"够 20 任务"的闭集；全量后补 |
| 生成代码"能编译但不对" | 高 | 每任务必须带验收判据（输出/行为），不只编译 |
| 修复环越改越乱 | 中 | ≤3 轮；每轮只改一个变量；失败即停并记录 |
| 学习回路污染知识 | 中 | candidate→approved 审批；生成知识不进生产检索 |
| 自举 diff 巨大 | 中 | B1 先 10 个类；diff 逐条审；不追求一次全量 |

## 7. 两周扩展（10 小时后）

| 周 | 目标 |
| --- | --- |
| 第 1 周 | H1–H10 完成；G2 覆盖 Python/Go；知识导入 C++/Python 词表全量 |
| 第 2 周 | G3 学习闭环（配方置信度/诊断规则）；G4 B2–B4；接入 CI；性能（生成 <10s/任务） |

## 8. 回滚与安全

- 实验在 `feature/selfgen` 分支；生成物只进临时目录；合入前逐文件 diff。
- 知识变更走 `knowledge_delta`；生产知识只读，除非审批。
- 生成器不执行未验证代码；验证执行一律 sandbox + 超时（≤30s）+ 输出上限 1 MB。
- 任何自动化"自我修改"必须保留一键回滚（git tag + 产物备份）。

## 9. 现在就能做的第一步（H1 缩水版）

```powershell
# 有 MySQL：
mysql -uroot -p < doc\code-database\code_v2.sql
mysql -uroot -p < doc\code-database\code_v3_selfgen.sql
mysql -uroot -p code -e "SELECT COUNT(*) FROM information_schema.tables WHERE table_schema='code';"  # 61

# 无 MySQL：先跑 G1 原型（已完成）
python doc\code-database\prototype\selfgen.py `
  --spec doc\code-database\prototype\specs\file_upper_demo.json `
  --out $env:TEMP\selfgen\upper --check --compile
```

H10 的"完成"标准：上面 20 任务集跑分表 + `generation_run` 回放 + 自举 B1 编译日志，三者齐全。
