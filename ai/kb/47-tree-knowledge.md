# 47 树知识库：九图、通用树本体、四维世界与任意语言代码树

> 理论文档：[doc/tree/01-tree-theory.md](../../doc/tree/01-tree-theory.md)（九图逐一解析 + 本体 + 4D + CS 树理论）
> 全仓盘点：[doc/tree/02-tree-code-inventory.md](../../doc/tree/02-tree-code-inventory.md)；类库 API/验证/边界：[doc/tree/03-tree-class-library.md](../../doc/tree/03-tree-class-library.md)
> 目录/复跑：[doc/tree/README.md](../../doc/tree/README.md)；技能卡：[ai/skills/iwant-tree/SKILL.md](../skills/iwant-tree/SKILL.md)
> 数据：[ai/tree-class/knowledge/tree_languages.kdb](../tree-class/knowledge/tree_languages.kdb)（23 profiles，生成器 `ai/tree-class/tools/tree_languages_check.py`）
> 验证：[ai/tree-class/validation/](../tree-class/validation/)（`smoke.py` = 构建 + 476 断言 + 真实头 `-fsyntax-only`）
> 快照：2026-12-22 00:10 CST；基线 commit `f04597da`；**当前 `src/tree` 实现为本轮 tree-upgrade（与文档同批提交）**。

## 0. 状态框与一页结论

| 项 | 状态（2026-12-22 快照） |
| --- | --- |
| 基线 `f04597da` 的 `src/tree` | 旧桩：8 文件 310 行（`git show` 实测；旧摘要 318 行为另一口径，见 02）；`tree_node::traversal` 只走一层且返回 0；无环检测/所有权；`Ctree_db` 空壳 |
| 当前 `src/tree`（本轮实现） | 通用树类库：13 `.cpp` + 12 `.h` + `Makefile`；`wc -l src/tree/*` = **11,226 行**（含 Makefile）；代码与文档同批提交，以复跑为准；旧 `TREE_TEST` 栈树守卫已恢复 |
| 核心能力 | `Ctree` 森林/所有权/遍历/查询/校验/JSON/legacy；6 个 builder 类（file/source、code、knowledge、domain、object、time）；`CtreeSpec`；`Ctree_db` |
| 代码树 | 23 个数据驱动 profile（22 关键字语言 + SQL）+ generic；token/span/token 区间/role/诊断/表达式树；未知语言不猜声明 |
| 验证 | `python3 ai/tree-class/validation/smoke.py` 依次：`tree_languages_check.py --check` → `build.py`（`-Werror`）→ 476 断言 harness → 真实头 `-fsyntax-only`；实测 `tree_languages: ok profiles=23 keyword_languages=22 keyword_files=22 kdb_bytes=15056`、`TREE pass=476 fail=0`、`real_headers=ok files=13`、`tree validation: PASS` |
| Profile 数据 | `tree_languages_check.py --check` → `profiles=23 keyword_languages=22 keyword_files=22 kdb_bytes=15056` |
| 未改旧组件 | `Ccode_tree`（`code_tree/1`）、`Ccode_vcs_tree`（Git tree）、`Ckeyword_tree`、`CcodeParser`/`Ckeyword_exec` 均未改；`Ctimetree`、`src/hardware/*_tree` 等领域占位类仍空壳 |
| VS / 公共门禁 | VS 已同步（winIWant 两个全量工程 `added=17`，`vs_project_sync=ok projects=3`）；`codebase_survey.py --check` 待文档写完统一刷新 |
| 未做 | 连续物理引擎/速度/变换传播；完整语法 parser；`Ctree`→`Ckeyword_exec` 全量解释器桥；MSVC/Windows 实编；原 PowerShell 全量套件 |

**一句话**：树是“关系形状”；`Object` 是节点载荷；3D 空间 + 时间使树成为**快照/过程**；`src/tree` 把“任何事物可以成树”落成同一 `Ctree`/`tree_node` 模型 + 数据驱动 builder；代码树已覆盖 23 语言 + generic，但仍是启发式结构/表达式树，不是完整编译器。

关键计数（`wc` 快照，2026-12-22 00:10）：

| 指标 | 数值 | 备注 |
| --- | ---: | --- |
| `src/tree`（本轮实现） | 26 项 / 11,226 行 | 13 `.cpp` + 12 `.h` + `Makefile`；`.cpp` 合计 10,365 行 |
| `src/tree`（HEAD `f04597da`） | 8 文件 / 310 行 | `git show` 实测；旧桩（旧摘要 318 行口径差异见 02） |
| `src/**/*tree*`（快照） | 57 文件 / 14,571 行 | 含旧 `Ccode_tree`/VCS/keyword/time/领域占位 |
| 语言 profile / 关键字语言 / 样本 | 23 / 22 / 24 | 22 关键字语言 + SQL；24 样本 = 23 语言样本 + unknown |
| 验证断言 | 476 | 10 组：旧 API、通用、Spec、知识/域、文件/源码、Object/4D、time/world、DB、表达式、代码样本/鲁棒性 |

## 1. 图片解读（9 张）

完整逐图“视觉→抽象→映射→边界”见 [01-tree-theory.md §1](../../doc/tree/01-tree-theory.md)。

| 图像 | 视觉要点 | 树概念 | iwant 映射 |
| --- | --- | --- | --- |
| [single-tree.png](../../doc/tree/single-tree.png) | 单干多枝叶片剪影 | 有根 n 叉树原型 | `Ctree`/`tree_node`；任意 builder 的基础形状 |
| [multi-tree.jpg](../../doc/tree/multi-tree.jpg) | 36 个不同树形剪影 | 一树多形/形态参数 | 同模型 + 不同 `kind`/profile/视图；非 36 个内置布局 |
| [multi-tree-2.png](../../doc/tree/multi-tree-2.png) | 12 种树形、方块盒子层级 | 异构节点/包含层级 | `FileTree`/`KnowledgeTree`/`CtreeSpec`；节点 glyph 由上层渲染 |
| [tree-with-roots.png](../../doc/tree/tree-with-roots.png) | 树冠 + 地下根系 | 根/祖先/来源/依赖方向 | `SourceTree`、`ObjectTree`、`KnowledgeTree`；`root()`/`path()`；无根因求解 |
| [3d-tree.jpg](../../doc/tree/3d-tree.jpg) | 3D 多干树、垂根、空间 | 空间嵌入/共享根 | `ObjectTree`/`WorldTree`；`x/y/z`；多父/环→`ObjectRef`；无 3D 变换/物理 |
| [taiji-tree.jpg](../../doc/tree/taiji-tree.jpg) | 太极→阴阳→四象→八卦；15 节点/8 叶；二进制 000..111 / 十进制 0..7 | 完全二叉树/位状态展开 | `CtreeSpec`/`DecisionTree`/`CustomTree` 可表达；与 `BITn`/`ACTION_T` 位掩码同构；无太极专用 builder |
| [ai-tree.jpg](../../doc/tree/ai-tree.jpg) | 根 X→r0；边 t0..t5；叶 s2/s3/s4；粉色选中路径 X→r0→r1→s4 | 状态转移/决策树/轨迹 | `DecisionTree` 名称/`CtreeSpec`；表达式/控制树 `role`；无策略/概率求解器 |
| [e-tree.jpg](../../doc/tree/e-tree.jpg) | 玻璃盒中发光树，根部电路板，能量枝/节点 | 4D 盒中的能量/电路树 | `PowerTree`/`ClockTree`/`ResetTree`/`VoltageTree`（声明式+数值告警）；`WorldTree`/`snapshot_at`；非电气求解器 |
| [doc/timetree.jpg](../../doc/timetree.jpg) | 圆形系统发育树；中心 Origin of life；环 0/10/100/500/4000 Myr；绝灭标记 | 时间之树/生命树 | `TimeTree`（`Ctimeline`/`TimePoint`）、`WorldTree`、`snapshot_at`；无系统发育/径向布局/连续时间 |

**逐图结论**：九图都落在 `Ctree` 同一模型，但语义落点不同：single/multi 是本体与多形；roots/3d 是方向与空间；taiji/ai 是状态/决策；e-tree 是硬件域 + 四维盒；timetree 是时间轴。图的“视觉细节”（glyph、配色、3D 渲染、圆形布局）不等于库能力。

## 2. 树本体与分类

### 2.1 定义与不变量

```text
Tree = (V, E, root, order, kind, label, payload, attrs, span, space, time)
Node = (kind, name, value, type_name, role, attrs, parent, ordered children,
        line/col/end_line/end_col/offset/length, token_begin/token_end,
        object/object_uuid, x/y/z, start/at/end)
Forest = 多个 root（Ctree::list）
```

- **单亲、有序、无环**：`tree_node::add_sub_node()`/`can_add_child()` 拒绝自环与祖先环；`Ctree::validate()` 检查空子节点、父子指针一致、根无父/重复根、祖先/环，有 `tokens` 时校验 token 区间与 `offset/length` 一致；遍历带 `seen`。
- **节点 ≠ 对象**：节点是关系位置；`object` 非拥有；`object_uuid` 是关联键；对象生命周期由调用方管。同对象可在多处出现；树是投影。
- **树 ≠ 图**：多父/共享/环用 `ObjectRef`（对象树）或关系/图（`Object::l_relation`、`src/algorithm/graph`）表达；不要谓词化伪造单亲。
- **角色**：`role` 表达相对父的边语义（`root/declaration/method/condition/body/param/member/arg/value/branch/clause/family/relation/snapshot/time_point/object/domain` 等）；比“只靠子序号”更适合未来解释器。

### 2.2 分类与 builder 对应

| 类别 | 例子 | iwant 产物/入口 | 状态 |
| --- | --- | --- | --- |
| 结构树 | 文件/源码/硬件/领域 | `FileTree`/`SourceTree`/`PowerTree`/`ClockTree`/`ResetTree`/`VoltageTree` | 已实现（结构/元数据；硬件非求解器） |
| 功能树 | 代码/表达式/控制/依赖/决策 | `CodeTree`；表达式树；`DecisionTree`/`DependencyTree` 仅名称/可表达 | 代码/表达式已实现；行为树/依赖推断未实现 |
| 时间树 | 时间线/世界/系统发育 | `TimeTree`（`Ctimeline`/`TimePoint`）、`WorldTree`、`snapshot_at` | 已实现离散时间线/快照；无系统发育/连续物理 |
| 知识/语义树 | KB/大纲/路径/概念 | `KnowledgeTree`（`CtreeSpec`/outline/paths） | 已实现结构；无推理/检索 |
| 对象树 | Object family/relations/4D | `ObjectTree`（`Ctree_object_builder`） | 已实现快照；`ObjectRef` 处理环/共享 |
| 形式/算法树 | 完全二叉树/BST/AVL/RB/B/堆/Trie/线段树/Fenwick/并查集/Merkle/Git tree | `CtreeSpec` 可表达；专门算法见 `src/algorithm`/demo；Git tree 见 `Ccode_vcs_tree` | 见 §4；不在通用 `Ctree` 内 |
| 呈现树 | JSON/text/DOT/legacy/二维/三维/圆形 | `tree/1`、`code_tree/1`、`to_text`/`to_dot`、`tree_db/1` | 文本/JSON 已实现；3D/圆形布局未实现 |

### 2.3 n 种 knowledge tree

`Ctree_knowledge_builder` 支持四类输入（输出统一 `KnowledgeTree`/任意 `kind`）：

1. `CtreeSpec`（`tree`/`attr`/`node`；节点可带 `kind/name/value/parent`、4D、`object_uuid`、任意 attrs）。
2. `build_from_outline`：Markdown `#` 标题、`-/*/+` 列表、`1.`/`1)`、`[Kind] label`、`label: value` / `label = value`、`---` 分隔。
3. `build_from_paths`：`a/b/c=value`；重复前缀合并，叶带 value。
4. `ctree_spec_parse_text` + `ctree_spec_validate`：校验重复 id、缺失 parent、自环、按 id/name 的环。

## 3. 四维时空 + Object + 世界模型

### 3.1 映射

| 维度/语义 | Object/旧模型 | 树模型 |
| --- | --- | --- |
| 空间 | `Object::coord`（`Ocoord{x,y,z}`）、`Orange` | `tree_node::x/y/z` + attrs |
| 时间 | `Object::Otime`（`start/at/end`）、`TimePoint`/`Ctimeline` | `tree_node::start_time/at_time/end_time`；`TimeTree`/`WorldTree` |
| 对象 | `Object`（name/alias/uuid/action/priority/count/family） | `node->object`（非拥有）、`object_uuid`、attrs `object_*`/`action` |
| 组成 | `Object::family`（保序） | 子节点 + `family_index`；`role=family/root` |
| 关系 | `Object::l_relation` + `Orelation{type,parameter}` | `Relation` 叶（`relation_type/name`、target uuid/name/alias、目标 4D）；`include_relations` 默认关 |
| 环/共享 | `Object::family` 可成图/环 | `ObjectRef` 叶（`cycle=1`、`role=object_ref`），单亲树表达 DAG/环 |
| 时间线 | `Ctimeline`（`origin`+`time_point_list`）、`TimePoint` | `TimeTree`：排序 `TimePoint` 节点 + `ObjectRef` 叶 |
| 多时刻世界 | 多个快照/`Object::obj_track`（旧） | `WorldTree`：`Snapshot(t=…)` + 克隆对象树 |
| 时间切片 | — | `Ctree::snapshot_at(t)` |

### 3.2 `Ctree::snapshot_at(t)` 语义

- `start_time==0 && end_time==0` → 恒在；否则活跃区间 `[start_time, end_time]`。
- 不活跃但含活跃后代的祖先保留，标 `attrs["snapshot_container"]="1"`；否则剪枝。
- `out.attrs["snapshot_time"]` 写入 `t`；返回 0。
- **`at_time` 只存储/序列化，不参与活跃判定**；无插值/速度/加速度/事件触发。

### 3.3 时间树 / 世界树

- `build_timeline_tree(out, Ctimeline*)`：`TimeTree` 根；`TimePoint` 按 `timer` 稳定排序，名称 `@<timer>`，`role=time_point`，attrs `timer/status/time_scale/clock_*/object_count`；`object_list` → `ObjectRef`（4D）；根 attrs `origin_timer/time_point_count/object_refs/start_time/end_time`。
- `build_world_tree(out, snapshots, times)`：`WorldTree` 根；`Snapshot(t=<t>)`（`role=snapshot`，attrs `index/time/snapshot_kind/snapshot_name/language`）克隆各快照根；根 attrs `snapshot_count/copied_roots/start_time/end_time`。
- 世界 = 不断变化运动的无数 Object 与 ObjectTree 的**离散快照 + 时间线**表达；变化由调用方在快照间决定。

### 3.4 边界

| 能力 | 现状 |
| --- | --- |
| `(x,y,z)` / 三时间槽 / 对象引用 / 4D JSON | 已实现 |
| `snapshot_at` / `ObjectTree` / `TimeTree` / `WorldTree` | 已实现（离散） |
| 连续物理、速度/加速度、tick 循环 | **未实现** |
| 空间变换传播、场景图、相机/投影、碰撞 | **未实现** |
| 跨快照对象同一性消解 | 仅 `uuid` 关联 |
| 事件溯源/增量 diff/版本合并 | 未实现；`tree_db` 仅整树版本自增 |
| 系统发育/生命树算法 | **未实现**；旧 `Ctimetree` 仍空壳；`Ctree_time_builder` 是时间线/快照，不是进化树 |
| 实时仿真/多线程世界 | 未实现 |

## 4. 计算机树理论速查

### 4.1 基础/算法树

| 结构 | 不变量/操作 | 复杂度 | iwant 落点 | 状态 |
| --- | --- | --- | --- | --- |
| 有根/有序/n 叉/森林 | 父唯一、子有序、无环；4 种遍历 | O(n) | `Ctree`/`tree_node`；`preorder/postorder/breadth_first/walk` | 已实现 |
| 二叉树/完全/满 | ≤2 子；2^h-1 | O(n) | 通用节点可表达；`CtreeSpec`；太极图 | 通用表达；无专用堆式布局 |
| Trie/基数树 | 前缀共享；O(L) | O(L) | 无 Trie；profile 词表是 `std::set` | 未实现 |
| BST / AVL / RB / B / B+ | 有序/平衡/多路；log | O(log n)/O(log_B n) | `std::map`（RB）；`trees_demo` AVL；无 B/B+ | 不在 `src/tree` |
| 堆/优先队列 | 完全树+堆序 | O(log n) | `Csort::heap`；无 `src/tree` 容器 | 排序算法 |
| Huffman | 前缀码、贪心 | O(n log n) | 无 | 未实现 |
| 线段树 / Fenwick | 区间/前缀 lowbit | O(log n) | `trees_demo.cpp` 演示；非节点树 | demo |
| 并查集 | 父森林+路径压缩/按秩 | α(n) | `algorithm/graph.cpp` Kruskal；demo | 图算法内部 |
| 树 DP/LCA/树哈希/同构 | 子树合并/倍增/哈希 | O(n)/O(n log n) | `doc/coding-mastery/02` 理论 | 未入通用库 |
| Merkle/哈希树 | 内容寻址、规范排序 | O(n) | Git tree 实例 `Ccode_vcs_tree`；无通用 hash API | 仅 Git tree |

### 4.2 语言/编译树

| 结构 | iwant 落点 | 状态 |
| --- | --- | --- |
| 解析树/CST | `CcodeParser`（旧，C-like/Python 子集）；`Ctree_code_builder` 结构 + token/span；`Ccode_tree` 大纲 | 部分；非全语法 CST |
| AST | `Ckeyword_tree`（`CodeNode`→`Ckeyword_node`）；`CcodeParser`；新树未接 `Ckeyword_exec` | 旧路径保留 |
| IR | `src/code` 旧流水线；`src/tree` 无 IR | 不属树库 |
| 表达式树 | `Ctree_code_builder`：`Assign/Binary/Unary/Call/Member/Index/Ternary/Literal/Identifier/Paren/Array/Map/Property/Postfix/Sequence/Raw/Unknown`；`attrs.operator`；`role`；验证内 `eval_expr` | 已实现（启发式） |
| DOM/JSON/配置树 | `object_json` 值树；`tree/1` 往返；无 XML DOM | 部分（JSON 往返） |
| 决策树 | `CtreeCategory::decision`/`DecisionTree` 名称；`CtreeSpec`；`ai-tree` 概念 | 结构可表达；无策略求解 |
| 行为树 | 仓库无行为树引擎；`src/plan` 等旧壳 | 未实现 |
| 依赖/调用树 | `CtreeCategory::dependency`；`Object::family`/`l_relation`→`ObjectTree`/`Relation`；图算法 `src/algorithm/graph` | 可表达；无自动调用图 builder |
| Git tree/Merkle | `Ccode_vcs_tree`：`build_files_tree`/`write_tree_node`/`write_index_tree`/`walk_worktree`/`cmd_checkout` | 已实现，oracle 锁定 |
| 代码大纲树 | 旧 `Ccode_tree`（扁平 `CodeTreeItem`、`code_tree/1`、8 profile、`tree`/`tree_find` 动作） | 保留未改 |

### 4.3 系统/领域树

- 文件/源码：`Ctree_file_builder`（排序、symlink 不跟、`max_depth=128`、元数据、`language`、忽略目录）。
- 知识：`Ctree_knowledge_builder`（spec/outline/paths；无推理）。
- 对象/时间/世界：`Ctree_object_builder`、`Ctree_time_builder`、`snapshot_at`。
- 硬件域：`Ctree_domain_builder`（power/clock/reset/voltage，数值告警；非求解器）；旧 `src/hardware/*_tree` 仍是空壳。
- 场景图：无 transform/矩阵/渲染；`x/y/z` 仅数据。
- 组织/知识持久化：`database/organization.sql` 的 `parents/firstchild/nextsibling`；`object_family.h` 兄弟链；与 `src/tree` 未统一。

**API 对应**：形状 `Ctree`；节点/边 `tree_node`（`role`/`attrs`/`sub_node`）；声明 `CtreeSpec`；遍历 `preorder/postorder/BFS/walk`（旧 `Ctree_func`，无独立 Visitor 类）；序列化 `tree/1` / `code_tree/1` / `tree_db/1`；4D `x/y/z/start/at/end` + `snapshot_at`。

## 5. 仓库树代码清单摘要

完整逐文件表、旧缺陷清单与未改契约见 [doc/tree/02-tree-code-inventory.md](../../doc/tree/02-tree-code-inventory.md)。
> 口径：02 为 2026-12-22 00:08 盘点快照；其后 `TREE_TEST` 守卫恢复、VS 同步（added=17）、行数微调已收口，本表按 00:10 快照更新；以 02 最新修订为准。

| 组件 | 当前实现 | 行数快照 | 状态 |
| --- | --- | ---: | --- |
| `src/tree`（本轮实现） | `tree_spec/node/func/tree/build/code[_profile,_lexer]/file/knowledge/domain/object/db` | 11,226（含 Makefile） | 新通用库；验证通过；VS 已同步 |
| `src/tree`（HEAD `f04597da`） | `Ctree`/`tree_node`/`Ctree_func`/`Ctree_db` 雏形 | 310（8 文件） | 旧桩；已被本轮实现替换（旧 API 兼容） |
| `src/code/code_tree.*` | `Ccode_tree` 扁平大纲、8 profile、`code_tree/1`、`tree`/`tree_find` | 1,406+87 | **未改**；与 `CcodeParser` 独立；旧 JSON 转义未改 |
| `src/code/code_vcs_tree.*` | Git tree/index/worktree、checkout | 903+101 | **未改**；oracle 锁定 |
| `src/keywords/keyword_tree.*` + `keyword_node.*` | `CcodeParser` AST → `Ckeyword_node`；解释器 | 178+40（+ node） | **未改**；`Ckeyword_exec` 仍消费它 |
| `src/time/timetree.*` | `Ctimetree` | 31+19 | **仍空壳**；新时间能力在 `src/tree` |
| `src/time/timeline.*` + `timepoint.*` | `Ctimeline`/`TimePoint` | 45+27、104+94 | 旧时间模型；被 `Ctree_time_builder` 消费 |
| 领域 `*_tree`（power/clock/reset/voltage + car/home/deploy/materiel/ocean/satellite/security/spaceport） | 12 个占位类 | 24 文件 601 | **仍空壳**；新 domain builder 承接概念 |
| `src/object` family/relation + `database/organization.sql` | `Object::family`/`l_relation`、`parents/firstchild/nextsibling` | — | 旧对象/持久化；新 `ObjectTree` 读 live 对象 |
| `src/algorithm/graph.*`、`doc/coding-mastery/demo/trees_demo.cpp` | 图算法；AVL/线段树/Fenwick/Pratt/图（18 断言） | — | 理论/算法底座；不属 `src/tree` |

**旧缺陷 → 修复（摘要）**：`tree_node::traversal` 单层恒 0 → 迭代+seen+返回计数；无环检测 → `can_add_child`/`add_sub_node` 拒绝自环/祖先；无所有权 → `owned_nodes` + `create/adopt/remove/unlink_root`；`Ctree_db` 空壳 → `tree_db/1` 内存/文件；旧 `Ctimetree` 保留空壳，新 `TimeTree`/`WorldTree` 提供时间/世界结构；旧 `Ccode_tree` JSON 控制字符问题未改，新 `tree/1` 已补 `\u00XX`；旧 `TREE_TEST` 栈树守卫已恢复（`src/tree/tree.cpp`），等价旧行为由 `harness_main.cpp::test_legacy_nodes` 覆盖。

## 6. `src/tree` 类库速查与示例

### 6.1 文件与职责

| 文件 | 职责 |
| --- | --- |
| `tree_spec.h/.cpp` | `CtreeCategory`、`CtreeToken`/`CtreeDiagnostic`、`CtreeBuildOptions`、`CtreeSpec(Node)`、spec 文本解析/校验 |
| `tree_node.h/.cpp` | 通用节点（兼容旧字段 + `kind/name/value/type_name/role/attrs/parent/token/span/object/4D`） |
| `tree_func.h/.cpp` | 旧 `Ctree_func` 回调（默认仍打印 node_id） |
| `tree.h/.cpp` | `Ctree`：构建/所有权/遍历/查询/校验/4D 快照/克隆/合并/JSON/legacy/文本/DOT |
| `tree_build.cpp` | 16 个 `Ctree::build_*` 便捷入口（委托各 builder） |
| `tree_code_profile.h/.cpp` + `tree_code_lexer.h/.cpp` | profile 加载 + tokenizer |
| `tree_code.h/.cpp` | `Ctree_code_builder`：结构/表达式树、API、legacy 桥 |
| `tree_file.h/.cpp` | FileTree/SourceTree |
| `tree_knowledge.h/.cpp` | KnowledgeTree（spec/outline/paths） |
| `tree_domain.h/.cpp` | Power/Clock/Reset/Voltage/DomainTree（属性告警） |
| `tree_object.h/.cpp` | ObjectTree + TimeTree/WorldTree |
| `tree_db.h/.cpp` | `Ctree_db` + `tree_db/1` |

### 6.2 关键 API

- 生命周期：`create_root(kind,name,value)`、`create_node(parent,kind,name,value)`、`adopt(node,parent)`、`add(node)`（旧，调用方所有权）、`remove_node`/`unlink_root`、`clear`。
- 遍历/查询：`preorder/postorder/breadth_first`、`walk`、`traversal`（旧，返回访问数）、`find/find_all/find_contains/find_attr/find_by_id/find_by_uuid`、`node_at_path`、`path_of`、`source_slice`、`token_text`。
- 校验/复制：`validate(&err)`、`clone`、`merge`、`sort_children`。
- 序列化：`to_json(pretty, include_source, include_tokens)`（`tree/1`）、`from_json`（`tree/1` 或 `code_tree/1`；递归深度上限 4096）、`save_json/load_json`、`to_legacy_json`（`code_tree/1`）、`to_text`、`to_dot`。
- 4D：`snapshot_at(t, out)`；`tree_node` 的 `x/y/z/start_time/at_time/end_time/object/object_uuid`。
- 返回码：新 API `0` 成功、`<0` 失败；计数走 `node_count()`/`out.attrs`；旧 `traversal`/`walk` 保留计数返回。

### 6.3 示例

```cpp
// 泛型树
Ctree t("KnowledgeTree", "demo");
tree_node *r = t.create_root("Root", "r");
tree_node *a = t.create_node(r, "Topic", "tree");
a->set_attr("owner", "kb");
a->set_time(10, 20, 30);
a->set_space(1.5, 2.5, 3.5);
if (t.validate(&err) != 0) { /* 处理 err */ }
std::string json = t.to_json(true, true, true);   // tree/1
std::string legacy = t.to_legacy_json();          // code_tree/1（兼容旧工具）
```

```cpp
// 文件/源码树
Ctree ft;
ft.build_file_tree("src/tree");                   // FileTree
ft.build_source_tree("src/tree");                 // SourceTree（只看源码/文档）
// 代码树（路径或文本；语言自动识别；未知→generic）
Ctree ct;
ct.build_code_tree("ai/tree-class/validation/samples/sample.py");
ct.build_code_text("x = 1 + 2 * 3\n", "py");
tree_node *x = ct.find("Variable", "x");
std::string src = ct.source_slice(x);             // 节点原文
// 知识树（大纲/路径）
Ctree kt;
kt.build_from_outline("# World\n## Physics\n- [Law] Newton: F=ma\n");
kt.build_from_paths({"ai/kb/47-tree=Tree KB", "ai/kb/48=Code KB"});
```

```cpp
// 领域树（power/clock/reset/voltage）
CtreeSpec sp;
std::string err;
ctree_spec_parse_text("tree PowerTree board\nnode vsys kind=PowerSource voltage_mv=5000\n"
                      "node vdd parent=vsys kind=PowerRail voltage_mv=900\n", sp, &err);
Ctree pt; pt.build_power_tree(sp);                // 非法数值→diagnostics warning
// 对象树 + 时间/世界
Ctree ot; ot.build_object_tree(root_object);      // family/l_relation/ObjectRef/4D
Ctree tt; tt.build_timeline_tree(&timeline);      // TimeTree
Ctree wt; wt.build_world_tree({&snap1, &snap2}, {1000, 2000}); // WorldTree
Ctree slice; tt.snapshot_at(1500, slice);
// 存储
n_tree_db::Ctree_db db; db.put("tree-1", ct); db.save("trees.json");
```

> 完整可运行示例见 `ai/tree-class/validation/harness_main.cpp`；注意 `src/tree` 目前无独立 CLI/action，上述为 C++ API（旧 `code tree` 命令仍走 `Ccode_tree`）。

## 7. 任意语言 Code Tree：23 profiles + generic

- **数据**：`ai/tree-class/knowledge/tree_languages.kdb`（436 行，`kdb_bytes=15056`）；生成/校验：`ai/tree-class/tools/tree_languages_check.py --write|--check`；不手改。
- **23 profile**：`c cpp java php py js ts cs go rs objc swift kotlin ruby perl lua sh scala dart r matlab groovy sql`（22 关键字语言 + SQL）。
- **6 族**：`brace`（C/C++/Java/C#/JS/TS/PHP/Go/Rust/Swift/Kotlin/Scala/Dart/Groovy/R/Perl）、`indent`（Python）、`end`（Ruby/Lua/MATLAB）、`shell`（sh/bash/zsh）、`objc`、`statement`（SQL）。
- **选语言**：显式语言/别名 > 扩展名 > shebang/内容提示（`#!/usr/bin/env python3`、`#!/bin/bash`、`<?php` 等）> `generic`。
- **tokenizer**：注释（slash/star/hash/dash/percent/ruby_begin）、字符串（double/single/backtick/triple/lua_long/objc_at）、前缀（`@/$/#`）、`indent/dedent/newline`；token 带 `line/col/end_line/end_col/offset/length`；诊断：`unterminated-string`、`unterminated-comment`、`bad-indent`、`unmatched-block-close`、`unclosed-block`、`unknown-language`、`profile-data-missing`、`io-error`。
- **节点**：`Module` 根；`Class/Struct/Interface/Trait/Protocol/Enum/Namespace/Module/Impl/Object/Extension/Actor/Record/Mixin/ClassDef/Implementation`、`Function/Method`、`Constructor/Destructor`、`Parameter`、`Variable`、`Import`、`Annotation`、`Docstring`、`Comment`、`Preprocessor`、控制流（`If/Else/Elif/For/While/Do/Switch/Case/Default/Try/Catch/Finally/With/Match/When/Return/Throw/Break/Continue/Pass/Assert/Yield/...`）、`Block`、`Statement`、`Label`、`Clause`、`Column`、`CaseItem`；表达式 `Assign/Binary/Unary/Postfix/Call/Member/Index/Paren/Ternary/Array/Map/Property/Sequence/Raw/Literal/Identifier/Unknown`。
- **表达式**：Pratt 解析；`attrs.operator`；`role`（`condition/body/param/arg/callee/member/object/value/operand/...`）；无法解析部分降级 `Raw` 不丢 token。
- **`generic` 回退**：未知扩展/语言只出 token/`Statement`/`Block`/`Sequence`/`Identifier`/`Literal` 等；**不猜** `Class/Function/Variable/Import`；写 `unknown-language` 诊断，`attrs.unknown_language=1`。
- **解释器就绪**：验证内 `eval_expr` 对 `cpp/py/js/ruby/lua/java` 的 `x = 1 + 2 * 3` 从树求值 `7`；`(1 + 2) * 3` 求值 `9`。这是“树足以驱动求值”的证明，不是生产解释器。
- **与旧解释器**：`CcodeParser`/`Ckeyword_tree`/`Ckeyword_exec` **未改**；新树→解释器的全量桥未接；旧 `code_tree/1` 可用 `from_json`/`Ctree_code_builder::build_from_code_tree_json` 消费；`to_legacy_json()` 反向输出兼容 `code_tree/1`。
- **边界**：启发式非完整语法；宏、模板、heredoc、Ruby `{}` block、Rust struct literal、C++ direct-init/函数指针等可能降级；无类型/语义分析；`generic` 不可执行。

## 8. 验证证据

```text
$ python3 ai/tree-class/validation/smoke.py
tree_languages: ok profiles=23 keyword_languages=22 keyword_files=22 kdb_bytes=15056
building: /tmp/iwant_tree_validation/tree_test
tree validation: build ok (15 sources)
running: /tmp/iwant_tree_validation/tree_test .../ai/tree-class/validation/samples
TREE pass=476 fail=0
real_headers=ok files=13
tree validation: PASS

$ python3 ai/tree-class/tools/tree_languages_check.py --check
tree_languages: ok profiles=23 keyword_languages=22 keyword_files=22 kdb_bytes=15056
```

- 顺序：`smoke.py` 先跑 `tree_languages_check.py --check`（数据门禁），再 `build.py`（`ai/tree-class/validation/stub` 的 Object/time 桩 + 13 个 `src/tree/*.cpp` + harness + stub，`-Wall -Wextra -Werror`；输出 15 sources），再运行 harness，最后真实头 `-fsyntax-only`。
- 真实头：`-fsyntax-only` 检查 13 个 `.cpp`（shadow include 根排除 `src/debug`，避免遮蔽系统 `<debug/debug.h>`）。
- 24 样本、23 profile + unknown；每样本断言 build/kind/language/root/tokens/nodes/validate/source/tokens-span 不变量。
- 工程：VS 已同步（winIWant 两个全量工程 `added=17`，`vs_project_sync=ok projects=3`）；`codebase_survey.py --check` 待文档全部写完后由 lead 统一刷新。
- 未做/待：MSVC/Windows 实编；原 PowerShell 全量套件（`code`/`keywords` 等）；真实 `CcodeParser`→`Ctree`→`Ckeyword_exec` 全链；3D/物理/布局；`TREE_TEST=1` 旧 main 未单独编译运行。

## 9. 已知边界（先声明再使用）

1. **启发式 code tree**：不是完整 parser/CST/AST；复杂语法降级；无类型/作用域/语义分析；不保证所有语言的全量节点。
2. **`generic` 不伪装**：未知语言不猜声明，只出 token/block/statement 骨架；`profile-data-missing` 时退化并告警。
3. **profile 数据依赖**：默认从仓库 `ai/tree-class/knowledge/tree_languages.kdb` 查找（`IWANT_TREE_PROFILE`/`IWANT_TREE_HOME`/相对路径/编译源路径）；脱离仓库且无数据时退化 generic。
4. **无独立 CLI**：`src/tree` 通过 C++ API / 验证 harness 使用；旧 `code tree` 命令仍走 `Ccode_tree`；`tree`/`tree_find` 动作未切到新库。
5. **4D 是离散模型**：无物理引擎/速度/加速度/变换传播/渲染；`snapshot_at` 只用 `start/end`，`at_time` 仅存储；对象指针非拥有；跨快照仅 uuid 关联。
6. **域树是声明式**：power/clock/reset/voltage 只做结构与数值告警；非电气/时序/时钟树综合/功耗求解器；旧 `src/hardware/*_tree` 仍空壳。
7. **时间树非生命树**：`TimeTree`/`WorldTree` 是时间线/快照；无系统发育、绝灭、径向布局；旧 `Ctimetree` 仍空壳。
8. **严格树**：单亲/无环；多父/共享/环用 `ObjectRef`/关系/图；`validate()` 是结构校验（空子、父子指针、根无父/重复根、祖先/环、有 tokens 时的 token/span 一致），不是语义/DAG 校验；`tree_node::add_sub_node` 会从旧父重挂并拒绝自环/祖先。
9. **序列化限制**：`to_json` 递归（正常 builder 受 `max_depth`/`max_nodes` 限制；`from_json` 深度上限 4096）；`tree/1` 与旧 `code_tree/1` 是两套；旧 `Ccode_tree` 的 JSON 控制字符转义未改。
10. **验证桩边界**：行为测试用迷你 Object/time 桩；真实头仅语法检查；Windows/MSVC、全库链接、原套件未在本轮验证。
11. **数据驱动**：语言词表/块配对/扩展名在 `tree_languages.kdb`；C++ 只保留 tokenizer/启发式与 generic；新增语言改生成器并 `--write`/`--check`。

## 10. 索引

| 需要 | 去读 |
| --- | --- |
| 九图理论/4D/CS 树理论 | [doc/tree/01-tree-theory.md](../../doc/tree/01-tree-theory.md) |
| 全仓树代码/旧缺陷/未改契约 | [doc/tree/02-tree-code-inventory.md](../../doc/tree/02-tree-code-inventory.md) |
| `src/tree` API/验证/边界/扩展 | [doc/tree/03-tree-class-library.md](../../doc/tree/03-tree-class-library.md) |
| 目录/复跑 | [doc/tree/README.md](../../doc/tree/README.md) |
| 技能卡（何时用/五步法/流程/坑） | [ai/skills/iwant-tree/SKILL.md](../skills/iwant-tree/SKILL.md) |
| 语言 profile 数据 | [ai/tree-class/knowledge/tree_languages.kdb](../tree-class/knowledge/tree_languages.kdb) |
| 验证 harness | [ai/tree-class/validation/harness_main.cpp](../tree-class/validation/harness_main.cpp) |
| 生成/校验器 | [ai/tree-class/tools/tree_languages_check.py](../tree-class/tools/tree_languages_check.py) |
| 旧树/对象/时间/硬件背景 | `src/code/code_tree.*`、`src/code/code_vcs_tree.*`、`src/keywords/keyword_tree.*`、`src/time/timetree.*`、`src/object/object.h`、`src/hardware/*_tree.*`、`ai/kb/24-*`/`30-*`、`doc/coding-mastery/02-dsa-trees-graph-math.md` |
