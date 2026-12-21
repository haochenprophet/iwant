---
name: iwant-tree
description: 树知识技能：在 iwant 中把任意对象/系统/源码/文档建成树，使用与扩展 src/tree 通用树类库，构建 23 个语言 profile + generic 的 code tree 供未来解释器执行，并处理 4D 时空/Object/世界模型、树图语义与树相关文档/验证。含五步建树法、API/命令、旧坑与当前边界。
---

# iwant 树知识技能（Tree Theory / src/tree / 任意语言 Code Tree）

## 何时用我

- 要把一个对象、系统、目录、源码、硬件域、知识大纲、时间线或“世界”表达成树；
- 要读/改/扩展 `src/tree`（`Ctree`、`tree_node`、builder、`tree_db`、`tree_languages.kdb`）；
- 要构建任意语言 code tree、评估是否够解释器使用、或对接旧 `Ccode_tree`/`code_tree/1`；
- 要做 4D 时空/Object/ObjectTree/WorldTree 建模、`snapshot_at` 时间切片；
- 要写/审 `doc/tree/01–03`、`ai/kb/47-tree-knowledge.md`、本技能或相关测试；
- 要判断某段树代码是真实实现、旧桩、被 oracle 锁定的兼容件，还是概念映射。

配套：理论 [doc/tree/01-tree-theory.md](../../../doc/tree/01-tree-theory.md)；全仓盘点 [doc/tree/02-tree-code-inventory.md](../../../doc/tree/02-tree-code-inventory.md)；API/验证/边界 [doc/tree/03-tree-class-library.md](../../../doc/tree/03-tree-class-library.md)；KB [ai/kb/47-tree-knowledge.md](../../kb/47-tree-knowledge.md)；目录 [doc/tree/README.md](../../../doc/tree/README.md)。

## 核心模型与规则

1. **树是关系形状，不是对象本身**。`Ctree`/`tree_node` 只负责根/父子/顺序/角色/属性/span/时空元数据；`Object` 是节点载荷（`node->object` 非拥有，`object_uuid` 关联；树不 delete Object）。
2. **默认严格树**：单亲、有序、无环。`add_sub_node()`/`can_add_child()` 拒绝自环与祖先环；`validate(&err)` 检查空子节点、父子指针一致、根无父/重复根、祖先/环（有 `tokens` 时还校验 token 区间与 `offset/length` 一致）。多父/共享/环用 `ObjectRef`、`l_relation`、图/森林表达，不要强行单亲。
3. **节点字段**：`kind`、`name`、`value`、`type_name`、`role`、`attrs`；源码节点另有 `line/col/end_line/end_col/offset/length` 与 `token_begin/token_end`；4D 节点有 `x/y/z`、`start_time/at_time/end_time`、`object/object_uuid`。
4. **角色比子序号更稳**：优先用 `role`（`root/declaration/method/condition/body/param/member/arg/value/branch/clause/family/relation/snapshot/time_point/object/domain` 等）和 `attrs` 表达语义；不要假设“第 N 个 child 一定是某物”。
5. **四维 = 3D 空间 + 时间，离散快照**：`snapshot_at(t)` 按 `start_time/end_time` 取活跃节点（`at_time` 仅存储）；`ObjectTree` 是对象家族/关系快照，`WorldTree` 是多时刻快照；**没有**物理引擎/速度/变换传播/渲染。
6. **代码树分层**：`Ctree`（通用容器）+ profile（词法/结构）+ `tokens`/`diagnostics` + 节点 `kind/role/span/token range` + 表达式子树。`generic` 是未知语言的安全回退：只出 token/statement/block，不猜声明，并写 `unknown-language` 诊断。
7. **两套 JSON 不要混**：新 `tree/1`（`Ctree::to_json/from_json`，含 tokens/diagnostics/source/4D）与旧 `code_tree/1`（`Ccode_tree`，扁平 `nodes[parent,kids]`；`Ctree::to_legacy_json()`/`from_json` 兼容）。旧工具（`tree_import.py` 等）严格校验 `code_tree/1`，不要改旧契约。
8. **数据优先**：语言 profile 在 `ai/tree-class/knowledge/tree_languages.kdb`，由 `ai/tree-class/tools/tree_languages_check.py --write` 生成；不要在 C++ 硬编码语言词表/块配对；改后必须 `--check`。
9. **返回码/所有权**：新 API `0` 成功、`<0` 失败；计数用 `node_count()`/`out.attrs`。`create_root/create_node/adopt` 由 `owned_nodes` 管理；旧 `add()`/`+=` 仍是调用方所有权。`Ctree` 旧 API（`traversal`/`walk`/`Ctree_func`）保留兼容。
10. **状态标签**：`已实现（本轮 tree-upgrade，基线 f04597da）/ 旧桩 / 未改契约 / 概念映射` 四态必须分清；不要把“可表达”写成“已实现算法”。

## 给新问题建树的五步法

1. **判定形状**：能否单亲、无环、有序？
   - 不能（多父/共享/环）→ 森林/`ObjectRef`/关系/`src/algorithm/graph`；不要伪造单亲。
   - 能 → 选树类型：结构（file/source/hardware）→ 功能（code/expression/decision）→ 时间（time/world）→ 知识（spec/outline/paths）→ 对象（ObjectTree）。
2. **选择入口**：
   - 文件/源码 → `build_file_tree` / `build_source_tree` / `build_code_tree`。
   - 声明式领域/硬件 → `CtreeSpec` + `build_power_tree/clock_tree/reset_tree/voltage_tree` / `build_from_spec`。
   - 大纲/路径 → `build_from_outline` / `build_from_paths`。
   - Object → `build_object_tree`；时间 → `build_timeline_tree`；世界 → `build_world_tree`。
   - 都没有 → 先 `CtreeSpec`，再考虑新 `Ctree_*_builder : Object`（见 03 §9）。
3. **定节点模式**：写清 `kind`、`name/value/type_name`、`role`、`attrs`、span/token、4D/object；先写不变量（单根/森林、父子、顺序、深度、payload）。
4. **构建并验证**：`build_*` → `validate(&err)` → `to_json` 往返 → 检查 `diagnostics`；需要旧工具时 `to_legacy_json()`；需要时间片时 `snapshot_at`；需要存储时 `Ctree_db`。
5. **查询/持久化/解释**：`find*`/`node_at_path`/`path_of`/`source_slice`；`tree_db`；`to_text/to_dot`；未来解释器按 `kind/role/children` + `tokens` 消费；写文档/KB/技能并跑验证。

**反例**：把 AVL/B 树/线段树/Fenwick/并查集塞进 `Ctree` 节点 API；把 DAG 硬转成树；把 `generic` 当可执行；把 `to_legacy_json` 当新 schema；把 `Ctimetree`/硬件旧树当已实现。

## Code Tree 任意语言：流程与 API

### 流程

```text
source/path
  → 选语言：显式 lang/别名 > 扩展名 > shebang/内容(#!/usr/bin/env python3、#!/bin/bash、<?php) > generic
  → 加载 profile（ai/tree-class/knowledge/tree_languages.kdb；缺失→generic + profile-data-missing）
  → ctree_code_tokenize：注释/字符串/前缀/indent/dedent/newline/错误 → CtreeToken（含 line/col/end_line/end_col/offset/length）
  → 按 family 解析结构：brace / indent / end / shell / objc / statement；generic 只出 token/block/statement
  → 生成 Ctree（CodeTree）：kind/name/value/type/role/attrs + span + token_begin/end + 表达式子树
  → 校验：root=Module、token 单调、span 与 token 一致、validate=0、无 error 诊断
  → 使用：find/path/source_slice/token_text；to_json(tree/1)；to_legacy_json(code_tree/1) 兼容旧工具
  → 未来解释器：按 kind/role/children + tokens/source 执行；当前未接 Ckeyword_exec
```

### API 示例（C++；当前无独立 CLI/action）

```cpp
#include "tree/tree.h"
#include "time/timeline.h"

Ctree t;
int rc = t.build_code_tree("ai/tree-class/validation/samples/sample.py"); // 自动识别 py
// 或文本：
// rc = t.build_code_text("x = 1 + 2 * 3\n", "py");
tree_node *fn = t.find("Function", "add");
std::string text = t.source_slice(fn);            // 节点原文
std::string tok0 = t.token_text(0, 0);            // 闭区间 token 原文
std::string json = t.to_json(true, true, true);   // tree/1：含 source/tokens/diagnostics
std::string legacy = t.to_legacy_json();          // code_tree/1
Ctree bridged;
Ctree_code_builder cb;
cb.build_from_code_tree_json(bridged, legacy);    // 旧 code_tree/1 → Ctree
```

`Ctree_code_builder` 进阶：`load_profiles(path="")`、`languages()`、`supports(lang)`、`detect_language(path, content, explicit)`、`tokenize_text/tokenize_file`、`build/build_text/build_tokens`、`build_from_code_tree_json`。环境：`IWANT_TREE_PROFILE`（kdb 路径）、`IWANT_TREE_HOME`（仓库根）；默认在仓库相对路径/编译源路径查找 `tree_languages.kdb`。

### 23 profile / 6 族（数据在 kdb）

- 23：`c cpp java php py js ts cs go rs objc swift kotlin ruby perl lua sh scala dart r matlab groovy sql`。
- 族：`brace`、`indent`（Python）、`end`（Ruby/Lua/MATLAB）、`shell`、`objc`、`statement`（SQL）。
- 节点 kinds：`Module` 根 + 类/结构/接口/枚举/命名空间/函数/构造/析构/参数/变量/导入/注解/docstring/注释/预处理/控制流/Block/Statement/Label/Clause/Column/CaseItem；表达式 `Assign/Binary/Unary/Call/Member/Index/Ternary/Literal/Identifier/Paren/Array/Map/Property/Postfix/Sequence/Raw/Unknown`。
- 能力证据：24 样本、23 profile + unknown；`cpp/py/js/ruby/lua/java` 的 `x = 1 + 2 * 3` 经树求值 = 7；`(1+2)*3` = 9（验证脚本内 `eval_expr`，非生产解释器）。
- 边界：启发式非完整语法；宏/模板/heredoc/Ruby `{}` block/Rust struct literal/C++ direct-init 等可降级；无类型/语义分析；`generic` 不可执行。

### Profile 数据维护

```bash
python3 ai/tree-class/tools/tree_languages_check.py --check   # 必须 ok
python3 ai/tree-class/tools/tree_languages_check.py --write   # 改生成器后重写 kdb
```

改语言：在 `tree_languages_check.py` 的 `PROFILES` 加 `P(...)`（family/扩展/注释/字符串/词表/blockpair/branch）→ `--write` → `--check` → 跑 smoke；新语法族需在 `tree_code.cpp` 加 family 解析并接入分派。不要在 kdb 手改。

## 4D / Object / Time / World 方法

| 目标 | API | 要点 |
| --- | --- | --- |
| 单树时间片 | `t.snapshot_at(ts, out)` | `start/end` 活跃判定；恒在=0/0；`snapshot_container=1`；`attrs.snapshot_time` |
| 对象家族/关系树 | `t.build_object_tree(&root, opt)` | `family` 保序（`family_index`）；`l_relation`→`Relation`（`include_relations=true`）；环/共享→`ObjectRef`；4D/object 元数据 |
| 时间线 | `t.build_timeline_tree(&timeline)` | `Ctimeline` 的 `origin` + `TimePoint*` 按 `timer` 排序 → `TimeTree`；`object_list`→`ObjectRef` |
| 世界树 | `t.build_world_tree({&s1,&s2}, {t1,t2})` | `WorldTree`→`Snapshot(t=…)`→克隆快照；记录起止时间 |
| 存储 | `n_tree_db::Ctree_db` | `put/get/has/remove/ids/count/save/load`；`tree_db/1`；`put` 自增 version；`get` 重建含 tokens/diagnostics |

```cpp
Ctree object_tree;
CtreeBuildOptions opt;
opt.include_relations = true;          // 默认 false
object_tree.build_object_tree(&root_obj, opt);
Ctree slice;
object_tree.snapshot_at(1500, slice);

Ctree time_tree;
time_tree.build_timeline_tree(&timeline);
Ctree world;
world.build_world_tree({&tree_t1, &tree_t2}, {1000, 2000});
```

**边界**：`at_time` 仅存储不参与 `snapshot_at`；无速度/加速度/连续积分/矩阵变换传播/碰撞/3D 渲染；无跨快照对象对齐（仅 uuid）；无事件溯源/增量 diff；`TimeTree` 是时间线不是系统发育树；旧 `Ctimetree` 仍空壳。

## 验证命令

```bash
python3 ai/tree-class/validation/smoke.py
# 一份命令依次跑：tree_languages_check → build.py(-Werror) → 476 断言 → real_headers
# 期望：tree_languages: ok profiles=23 keyword_languages=22 keyword_files=22 kdb_bytes=15056
#       build ok (15 sources) → TREE pass=476 fail=0 → real_headers=ok files=13 → PASS

python3 ai/tree-class/tools/tree_languages_check.py --check
# 期望：tree_languages: ok profiles=23 keyword_languages=22 keyword_files=22 kdb_bytes=15056

wc -l src/tree/*                       # 2026-12-22 00:10 快照 11,226（13 cpp + 12 h + Makefile；引用时注明日期）
git status --porcelain=v1 -uall -- src/tree ai/tree-class
python3 ai/tree-class/validation/build.py --out /tmp/iwant_tree_validation/tree_test

# 改到仓库公共契约/索引时：
python3 ai/tools/check_hygiene.py
python3 ai/tools/codebase_survey.py --check
python3 ai/tools/vs_project_sync.py --check
python3 ai/tools/portability64_audit.py --check
```

验证是**本轮实现 + 迷你 Object/time 桩**：`smoke.py` 内先语言数据门禁，再构建（`-Werror`）+ 476 断言 + 真实头 `-fsyntax-only`；未做 MSVC/Windows 实编、未跑原 PowerShell 全量套件、未接生产解释器。VS 已同步（winIWant 两个全量工程 `added=17`，`vs_project_sync=ok projects=3`）；`codebase_survey.py` 已刷新（`packages=103 files=7357 actions=419`）；最终门禁复跑结果见 `doc/tree/02` §6/§03 §7。

## 常见坑（旧坑 vs 当前边界）

### 旧坑（HEAD `f04597da`；本轮已修，仍需测试锁定）

- 旧 `src/tree` 8 文件 310 行（`git show` 实测；旧摘要 318 行为另一口径，见 02）；`tree_node::traversal` 只访问一层且返回 0；`Ctree::traversal` 恒 0（新实现已迭代+seen+返回计数）。
- 旧 `TREE_TEST` 栈树守卫已恢复（`src/tree/tree.cpp`）；等价旧行为由 `harness_main.cpp::test_legacy_nodes` 覆盖（栈节点 `+=`、计数、validate）。
- 旧版无环检测/所有权；栈/堆节点混合易悬挂（新实现 `can_add_child`、`owned_nodes`、`create/adopt`、`unlink_root`）。
- `Ctree_db` 空壳；`Ctimetree` 空壳；`src/hardware/*_tree` 与领域 `*_tree` 空壳；`Ccode_tree` 启发式且默认未知扩展为 cpp（旧；新 builder 未知→generic）。
- 旧 `Ccode_tree` JSON 控制字符未转义（旧类未改；新 `tree/1` 已补 `\u00XX`）。

### 当前边界/坑（本轮实现）

- **不是完整 parser**：宏、模板、heredoc、Ruby block braces、Rust struct literal、C++ direct-init/函数指针、复杂类型/语义可能降级为 `Statement`/`Block`/`Raw`；不保证全语言所有节点。
- **generic 不可执行**：未知语言不猜 Class/Function/Variable/Import；不要把 generic 树当解释器输入。
- **profile 依赖**：脱离仓库运行可能 `profile-data-missing`；可用 `IWANT_TREE_PROFILE`/`IWANT_TREE_HOME` 指定；`tree_languages.kdb` 不手改。
- **无 CLI/action**：`src/tree` 通过 C++ API/验证 harness 用；旧 `code tree` 命令仍走 `Ccode_tree`/`code_tree/1`；不要假设有新命令。
- **`validate` 不是语义校验**：只查空子、父子指针、根无父/重复根、祖先/环及 token/span 一致性；多父/DAG/共享要用 `ObjectRef`/关系/图；`add_sub_node` 会从旧父重挂。
- **`snapshot_at`**：只用 `start/end`；`at_time` 不参与；无插值；不活跃容器保留；对象指针非拥有。
- **`tree/1` vs `code_tree/1`**：旧 `tree_import.py` 等严格校验 `code_tree/1`；`to_legacy_json()` 是兼容层；不要静默切换旧工具。
- **`to_json` 递归**：正常 builder 有 `max_depth`/`max_nodes`；`from_json` 限 4096 层；恶意超深树需先验/截断。
- **`Ctree` 无跨快照/物理**：无速度/加速度/变换传播/3D/圆形布局；`TimeTree` 非生命树；域树非电气/时序求解器。
- **旧组件未改**：`Ccode_tree`/`Ccode_vcs_tree`（oracle 锁定）/`Ckeyword_tree`/`CcodeParser`/`Ckeyword_exec` 保持原契约；解释器桥是未来工作。
- **验证边界**：stub Object/time；真实头仅 `-fsyntax-only`；Windows/MSVC 与全库链接未验证；`Ctree_func::runme` 默认仍打印 node_id；`codebase_survey.py --check` 待文档完成后统一刷新；VS 已同步但未在本轮实编。
- **所有权**：`create_*`/`adopt` 节点由 `Ctree` 释放；旧 `add()`/`+=` 调用方所有；`remove_node(destroy=false)` 需调用方处理；`object` 非拥有。
- **数据/生成**：改 profile 必须 `--write` + `--check`；每新增 `src/tree` 源文件要考虑 VS 同步/验证（当前仅做 stub + 真实头检查）。

## 文件索引

| 路径 | 内容 |
| --- | --- |
| `src/tree/tree.h` / `tree.cpp` | `Ctree` 核心 + 伞形 include（含所有 builder 头） |
| `src/tree/tree_node.h/.cpp` | 通用 `tree_node` + 旧 `Ctree_node` |
| `src/tree/tree_spec.h/.cpp` | `CtreeCategory`/`CtreeToken`/`CtreeDiagnostic`/`CtreeBuildOptions`/`CtreeSpec` + 解析校验 |
| `src/tree/tree_build.cpp` | 16 个 `Ctree::build_*` |
| `src/tree/tree_code*.{h,cpp}` | `Ctree_code_builder`、profile、tokenizer、表达式/结构树、legacy 桥 |
| `src/tree/tree_file.h/.cpp` | `FileTree`/`SourceTree` |
| `src/tree/tree_knowledge.h/.cpp` | `KnowledgeTree`（spec/outline/paths） |
| `src/tree/tree_domain.h/.cpp` | `PowerTree`/`ClockTree`/`ResetTree`/`VoltageTree`/`DomainTree` |
| `src/tree/tree_object.h/.cpp` | `ObjectTree` + `TimeTree`/`WorldTree` |
| `src/tree/tree_db.h/.cpp` | `Ctree_db` + `tree_db/1` |
| `ai/tree-class/knowledge/tree_languages.kdb` | 23 语言 profile（数据源，生成物） |
| `ai/tree-class/tools/tree_languages_check.py` | `--write` / `--check` |
| `ai/tree-class/validation/harness_main.cpp` | 476 断言行为验证（含表达式求值） |
| `ai/tree-class/validation/smoke.py` / `build.py` | 构建 + harness + 真实头检查 |
| `ai/tree-class/validation/samples/` | 24 多语言样本（23 profile + unknown） |
| `doc/tree/01-tree-theory.md` | 九图 + 本体 + 4D + CS 理论 + 五步法 |
| `doc/tree/02-tree-code-inventory.md` | 全仓树代码/旧桩/旧缺陷/未改契约 |
| `doc/tree/03-tree-class-library.md` | API/用法/验证/边界/扩展 |
| `ai/kb/47-tree-knowledge.md` | 事实层 KB + 速查 |
| `ai/kb/24-package-worldview-map.md`、`30-object-cosmos.md` | 太极/位掩码、Object 7 公理/缺口（历史背景） |
| `src/code/code_tree.*`、`code_vcs_tree.*`、`src/keywords/keyword_tree.*`、`src/time/*`、`src/object/object.h` | 旧/相邻树与对象/时间模型（改前先读 02） |
