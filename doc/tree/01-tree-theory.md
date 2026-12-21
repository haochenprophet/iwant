# 01 树理论：九图解析、通用树本体、四维时空世界与计算机树体系

> 状态（2026-12-22）：**理论/知识文档**。实现对照基于本轮 tree-upgrade（基线 commit `f04597da`；代码与文档同批提交）。
> 图源：`doc/tree/` 下 8 张图 + `doc/timetree.jpg`，共 9 张；本文逐张解析。
> 配套：全仓树代码清单 [02-tree-code-inventory.md](02-tree-code-inventory.md)；类库 API/用法/验证/边界 [03-tree-class-library.md](03-tree-class-library.md)；知识库 `ai/kb/47-tree-knowledge.md`；技能卡 `ai/skills/iwant-tree/SKILL.md`。
> 计数口径：`wc -l src/tree/*` = **11,226 行**（13 个 `.cpp` + 12 个 `.h` + `Makefile`，2026-12-22 00:10 快照；代码与文档同批提交，行数以复跑为准）。旧桩为 HEAD `f04597da` 的 8 文件 310 行（`git show` 实测；旧摘要 318 行为另一口径，差异由 02 记录）。
> 验证实测：`python3 ai/tree-class/validation/smoke.py` 依次跑 `tree_languages_check.py --check` → `build.py`（`-Werror`）→ 476 断言 harness → 真实头语法检查；实测 `tree_languages: ok profiles=23 keyword_languages=22 keyword_files=22 kdb_bytes=15056`、`TREE pass=476 fail=0`、`real_headers=ok files=13`。

## 0. 一页结论

1. **任何事物都可以构建为 tree**：树是“关系形状”，不是某一类对象。只要能把问题表达为“根—分支—叶”的单亲层级（或显式森林），就能用同一套 `Ctree`/`tree_node` 承载；对象、源码、文件、电源、时钟、复位、电压、知识、时间乃至“世界”只是不同的 **载荷、元数据与构建器**。
2. **九张图给出九种视角，不是九套数据结构**：单棵通用树（single-tree）、多形态树（multi-tree / multi-tree-2）、树冠+根系（tree-with-roots）、三维树（3d-tree）、二进制状态树（taiji-tree）、状态/转移树（ai-tree）、四维盒中的能量/电路树（e-tree）、时间之树（timetree）——都能落到同一个 `tree/1` 模型上。
3. **四维 = 3 维空间 + 1 维时间**：`tree_node` 携带 `x/y/z`、`start_time/at_time/end_time`、`object/object_uuid`；`Object` 是节点载荷，`ObjectTree` 是对象家族/关系在某一时刻的快照，`WorldTree` 是多时刻快照的集合；`Ctree::snapshot_at(t)` 做单树时间切片。
4. **世界模型是离散快照，不是连续物理引擎**：`Ctree_object_builder`、`Ctree_time_builder`、`snapshot_at`、`tree_db` 支持“运动中的无数 Object 与 ObjectTree”的**结构/时间表达**；没有速度/加速度、连续积分、碰撞、矩阵变换传播，也没有实时仿真循环。
5. **计算机树理论分工明确**：`src/tree` 负责“形状 + 构建 + 遍历 + 校验 + 序列化 + 4D 元数据”；AVL/BST/红黑树/B 树/堆/线段树/Fenwick/并查集/图算法属于专门结构或 `src/algorithm`；解析树/CST/AST/IR 由 `Ctree_code_builder` 与既有 `CcodeParser`/`Ckeyword_tree` 分担；Merkle/Git tree 由 `Ccode_vcs_tree` 承担；决策/行为/场景图/纯依赖树目前是概念映射或需后续扩展。
6. **任意语言代码树已有可运行的最小实现**：23 个数据驱动语言 profile（22 个关键字语言 + SQL）+ generic 回退；token/span/token 区间/role/诊断/表达式树齐备；对 `cpp/py/js/ruby/lua/java` 的 `x = 1 + 2 * 3` 可在验证脚本内从树求值得到 `7`。**它不是完整编译器前端，也还没有接上 `Ckeyword_exec`**。

---

## 1. 九图逐一解析

每张图按四层解读：**视觉要素 → 抽象树结构 → iwant 映射 → 边界（不宣称）**。图片均使用相对路径链接。

### 1.1 [single-tree.png](single-tree.png) — 单棵通用树（原型）

- **视觉要素**：单根树干从底部升起，向上分出多级枝干，最外层密布叶片；无文字、无坐标、无根系，黑色剪影位于白底。
- **抽象树结构**：这是最纯粹的**有根树**：一个 root，任意分支（n-ary），叶节点位于末端；隐含“单亲、无环、连通、有序（左到右）”。
- **iwant 映射**：
  - 模型：`Ctree`（根集合 `list`、`owned_nodes`）+ `tree_node`（`kind/name/value/type_name/role/attrs`、`parent`/`sub_node`）。
  - 构建：`Ctree::create_root()` / `create_node()` / `adopt()`；或用 `CtreeSpec` 声明 `tree`/`node`。
  - 遍历：`preorder()` / `postorder()` / `breadth_first()` / `walk()`；旧 `Ctree_func` 回调保留。
  - 校验：`validate()`（父子指针、根无父/重复根、祖先/环；有 tokens 时校验 token 区间与 span 一致）；`tree/1` JSON、`to_text()`、`to_dot()`。
- **边界**：图只表达拓扑，不表达 kind/label/time；iwant 的节点是有序、带类型与属性的；`to_dot`/`to_text` 是文本/Graphviz 输出，不是图像渲染器。

### 1.2 [multi-tree.jpg](multi-tree.jpg) — 36 种树形：一树多形

- **视觉要素**：6×6 共 36 个黑色树形剪影（约 474×505 px）：圆冠、柱状、伞形、垂枝、细高、灌木、稀疏、团簇等；全部无标注、无地面。
- **抽象树结构**：**同一棵树本体，多种形态参数**。轮廓变化对应枝干数量、分叉角度、树冠密度、叶形；拓扑仍是“根—枝—叶”。
- **iwant 映射**：
  - 同一 `Ctree` 模型通过 `kind`/`attrs`/`role`/profile 表达不同形态：文件树、源码树、代码树、知识树、域树、对象树都共享核心字段。
  - 多语言 profile 是“形态参数”的典型：23 个 profile 描述不同语言的词法/块结构，节点 kinds/role 不同，但 `Ctree`/`tree/1` 统一。
  - 多视图：同一棵树可输出 `tree/1`（含 tokens/diagnostics）、`to_legacy_json()`（`code_tree/1`）、`to_text()`、`to_dot()`、`tree_db/1`。
- **边界**：图形学/布局参数化未实现；“不同树形”是概念上的参数化，不是内置的 36 种视觉模板。

### 1.3 [multi-tree-2.png](multi-tree-2.png) — 12 种异构表达：方块层级与节点形态

- **视觉要素**：3×4 共 12 个图标：圆冠树、枝+叶、点阵树冠、密叶树、螺旋/圆点枝、小树苗、云冠+根、**方块盒子堆叠的层级图**、圆簇树冠、松树+根、云冠、多干树；含圆盆、山坡、根系等不同“底座”。
- **抽象树结构**：不仅树冠形状不同，**节点图形与层级画法也不同**：圆点、方块、方形盒子嵌套、根系、松针；右下的方块树把“包含/上下级”画成**盒子嵌套**，本质是另一种层级树视图。
- **iwant 映射**：
  - 节点形态 → `kind` + `attrs`（如 `File`/`Directory`/`Class`/`Function`/`Object`/`PowerRail`）；`CtreeSpec` 允许任意 `kind` 与 `attrs`。
  - 方块层级 → `FileTree`、`KnowledgeTree`、组织/依赖表达；`build_from_paths()`、`build_from_outline()`、`build_from_spec()`。
  - 根系/底座 → `SourceTree` 以根路径为 root；`ObjectTree` 以根 Object 为 root；`TimeTree` 以 timeline origin 为 root。
- **边界**：节点 glyph、图标、颜色、布局不是库的职责；`Ctree` 只存语义字段与 `attrs`，显示层可自行映射。

### 1.4 [tree-with-roots.png](tree-with-roots.png) — 树冠 + 根系：根、祖先、来源

- **视觉要素**：上方绿色树冠有大量枝叶；中部棕色主干；下方棕色根系向四周和下方分叉，越往末端越细；地上/地下共享同一树干。
- **抽象树结构**：**一棵树的两个方向**：从根向上是“来源 → 后代/产出”，从叶向下是“路径 → 根/祖先/依赖/基础”。根不只是入口，也是“来源/地基/被依赖者”。
- **iwant 映射**：
  - `tree_node::root()`、`depth()`、`path()`、`Ctree::path_of()`、`node_at_path()` 表达“到根的路径”与“根—叶”方向。
  - `SourceTree`：以目录/文件系统根为 root，文件为叶；文件带 `language`/`ext`/`size`/`mtime`/`mode`/`rel_path`。
  - `ObjectTree`：根 Object 为 root；`family` 是向下分支；`Relation` 叶节点记录 `l_relation` 目标；循环/共享子节点转成 `ObjectRef`。
  - `CtreeCategory` 中的 `dependency` 概念对应“依赖/根因方向”；但当前没有自动调用图/依赖推断 builder。
  - 知识树：`build_from_paths(["a/b/c=value"])` 以路径根为 root，重复前缀合并。
- **边界**：没有“根因分析”或“依赖求解器”；“根系”只是方向/语义隐喻。多父/共享不是严格树，应使用 `ObjectRef` 或图结构。

### 1.5 [3d-tree.jpg](3d-tree.jpg) — 三维树、垂根与空间嵌入

- **视觉要素**：深色背景中的 3D 渲染树：粗壮多干树干、层叠树冠、垂落气生根、带透视和明暗；不是平面剪影。
- **抽象树结构**：树被**嵌入 3 维空间**；多干/垂根暗示共享根、多重连接、非规则分叉；同一拓扑可占用 `(x,y,z)` 坐标。
- **iwant 映射**：
  - 节点空间：`tree_node::x/y/z`；`Ctree_object_builder` 从 `Object::coord` 写入，同时写 `x/y/z` 属性。
  - 空间下对象集合：`Ctree_object_builder`（`ObjectTree`）、`Ctree_time_builder`（`WorldTree`）、`Ctree::snapshot_at()`。
  - 多父/共享/环：`ot_add_object` 用 `visited` 检测，重复或回边生成 `ObjectRef` 叶节点（`cycle=1`、`role=object_ref`），保证“单亲树可表达 DAG/环”。
  - 森林：`Ctree::list` 支持多个根；`Ctree::adopt()`/`add()` 管理。
- **边界**：没有 3D 场景图、相机/投影、坐标变换传播、碰撞/物理；`x/y/z` 只是数据字段，`to_dot()` 是 2D 文本图；没有多父树的原生边表（多父用 `ObjectRef`/关系/图表达）。

### 1.6 [taiji-tree.jpg](taiji-tree.jpg) — 完全二叉树、二进制与状态展开

- **视觉要素**：自底向上：根“太极”→ 阴/阳（2）→ 四象（4）→ 八卦（8）；共 15 个节点、8 个叶；每层节点带“二进制/十进制”标注，叶节点从 `000`/`0` 到 `111`/`7`；红/黑边区分阴阳，箭头向上。
- **抽象树结构**：**满/完全二叉树**（高度 3，节点数 1+2+4+8=15），路径上的 0/1 组合编码叶子：深度=位数，左/右=0/1，叶=3 位二进制数。这是“状态展开树/位掩码树”的直观模型，与中国传统“太极→阴阳→四象→八卦”的二分生成同构。
- **iwant 映射**：
  - 结构：用 `Ctree` + `CtreeSpec` 可声明为 `DecisionTree`/`CustomTree`；每个内部节点恰有 2 个子，`child(0)`/`child(1)`；`depth()`、`path()`、`node_at_path()` 可定位二进制路径。
  - 状态/位语义：`src/bit` 的 `BITn`、`ACTION_T` 位掩码概念与之同构；`ai/kb/24-package-worldview-map.md` 用此图解释位掩码。
  - `CtreeCategory` 中有 `decision`/`custom`，但没有“太极专用 builder”，也没有内置位编码/二进制索引算法；可以用数据/自定义代码构造。
- **边界**：这是**形式/状态树**，不是决策策略引擎；没有概率、权重、异或/阴阳语义的自动计算；图本身是“完全二叉树 + 二进制标签”的示意，不应说成已有“太极树算法”。

### 1.7 [ai-tree.jpg](ai-tree.jpg) — 状态/转移树与选中路径

- **视觉要素**：根 `X` 在顶部；边 `t0^ψ` 指向 `r0^θ`；`r0` 分叉：左经 `t1^ψ` 到 `r1^θ`，右经 `t2^ψ`/`t5^ψ` 到叶 `s2^φ`；`r1` 再经 `t3^ψ` 到 `s3^φ`、经 `t4^ψ` 到 `s4^φ`；粉色高亮从 `X` 经 `t0→r0→t1→r1→t4` 到 `s4`；其余边为黑色。
- **抽象树结构**：**状态转移/决策树**：节点=状态（`r` 内部状态、`s` 终态/叶），边=转移（`t`，带标签/参数/权重），高亮路径=被选中的轨迹/策略/证据链；根=初始状态。
- **iwant 映射**：
  - 决策/状态树：`CtreeCategory::decision`/`DecisionTree` 名称；`tree_node` 节点可表示状态，`role` 可标 `condition`/`branch`/`body`/`transition`；边标签/概率/奖励放 `attrs` 或 `type_name`。
  - 轨迹/路径：`Ctree::path_of()`、`node_at_path()`、`find()`；高亮不作为库内建状态，但可用 `attrs` 标记（如 `selected=1`）或由上层根据策略选择路径。
  - 表达式/控制树（同构的“选择”机制）：`Ctree_code_builder` 生成 `If/Else`、`Binary`、`Assign`、`Ternary` 等节点，`role` 标 `condition`/`branch`/`value`/`operand`；验证内 `eval_expr` 可从 `Variable x` 的表达式子树求出 `1+2*3=7`。
  - 与时间/对象模型的关系：可把状态节点绑定到 `Object`（`object/object_uuid`），用 `snapshot_at(t)` 观察某一时刻状态；用 `WorldTree` 记录多时刻轨迹。
- **边界**：没有策略求解、概率传播、强化学习、路径高亮渲染、`src/plan` 旧壳仍只是名义概念；`ai-tree` 目前主要是“状态/转移树”的建模与表达，不是可执行策略引擎。

### 1.8 [e-tree.jpg](e-tree.jpg) — 3D 玻璃盒中的能量/电路树（四维世界树意象）

- **视觉要素**：透明玻璃立方体置于电路板上；盒内一棵发光树：根部扎在电路板/基板，主干向上分叉成多色光枝，枝上散布亮点/节点；背景为暖暗色桌面；立方体边缘高亮，呈三维容器感。
- **抽象树结构**：**嵌入 3D 空间（并隐含时间/演化）的能量/电路树**：根=电路板/电源/地/基础；枝=供电/时钟/复位/信号路径；亮点=负载/节点；盒=时空容器/世界边界；树在空间中占据位置。
- **iwant 映射**：
  - 能量/电路/硬件树：`Ctree_domain_builder` 构建 `PowerTree`/`ClockTree`/`ResetTree`/`VoltageTree`（以及 generic `DomainTree`）；入口 `build_power_tree`/`build_clock_tree`/`build_reset_tree`/`build_voltage_tree`/`build_from_spec`。
  - 声明式 spec：`CtreeSpec` 的 `tree`/`attr`/`node` 语法，节点可带 `x/y/z/start/at/end` 与任意属性；域 builder 对数值属性做基本校验（如 `voltage_mv`、`current_ma`、`power_mw`、`frequency_hz`、`period_ns`、`phase_deg`、`duty_pct`、`polarity`、`sequence`、`nominal_mv`/`min_mv`/`max_mv`），非法时写 `warning` 诊断但不使构建失败。
  - 4D 盒/世界：`Ctree_object_builder`/`Ctree_time_builder` 把对象、坐标、时间范围与多时刻快照装入 `WorldTree`；`Ctree::snapshot_at(t)` 取时间片。
  - 旧 `src/hardware/*_tree.*`（power/clock/reset/voltage）仍是空壳；新库以 `src/tree` 的通用 domain builder 承接其概念，**未修改硬件包**。
- **边界**：**不是电气/时序求解器**：不做压降/功耗/时钟树综合/时序分析/复位释放仿真；没有玻璃盒、3D 渲染、空间变换传播；`x/y/z` 是数据字段。域树的数值与结构可作为输入的声明化建模，不等同于物理正确性。

### 1.9 [doc/timetree.jpg](../timetree.jpg) — 圆形系统发育树：时间之树

- **视觉要素**：圆形“生命之树”；中心为“Origin of life”；同心圆刻度标注 `0/10/100/500/4000`（Million years ago）；分支从中心向外放射，形成多个门类/颜色带；外圈为物种/类群，末端有叶（包括小型动物剪影）；部分位置有绝灭标记（X/叉号）。
- **抽象树结构**：**时间之树**：根=生命起源；分支=演化/分化（祖先→后代）；叶=现存类群；时间=径向距离/环；绝灭=分支终止/标记；外圈=当下。它是“树 + 时间轴”的融合：结构是树，时间既是节点属性也是布局轴。
- **iwant 映射**：
  - `Ctree_time_builder::build_timeline(out, Ctimeline*)`：`Ctimeline::origin` 为根时间点，`TimePoint*` 按 `timer` 稳定排序生成 `TimePoint` 节点（`@<timer>`，`role=time_point`，attrs `timer/status/time_scale/clock_*/object_count`），其 `object_list` 成员成为 `ObjectRef` 叶（含 4D 字段）。
  - `Ctree_time_builder::build_world(out, snapshots, times)`：`WorldTree` → `Snapshot(t=...)` → 克隆各时刻对象树；`out.attrs` 记录 `snapshot_count`/`copied_roots`/`start_time`/`end_time`。
  - `Ctree::snapshot_at(t)`：单树时间切片；`start_time==0 && end_time==0` 视为恒在，不活跃但含活跃后代的祖先保留并标 `snapshot_container=1`，输出 `attrs["snapshot_time"]`。
  - 时间模型：`src/time/` 的 `Ctimeline`、`TimePoint`（`timer`/`clock_*`/`Etime_orientation`/`Etime_scale`/`object_list`）与 `Object::Otime`（`start_time/at_time/end_time`）被映射到树节点；`Object::obj_track` 是旧的“时间轨迹”容器，尚未接入新树。
  - README 链接的 `doc/timetree.jpg` 与旧 `Ctimetree`（`src/time/timetree.h/.cpp`）是设计愿景；旧 `Ctimetree` 仍是空壳，新库用 `Ctree_time_builder` 提供**时间树/世界树能力**，但不实现系统发育算法。
- **边界**：没有系统发育推断、物种树/基因树算法、绝灭建模、圆形/径向布局、地质年代换算、时间环渲染；`TimeTree` 是“时间点—对象”的时间线，不是“物种进化树”；`WorldTree` 是离散快照集合，不是连续时间演化；`at_time` 存在但 `snapshot_at` 活跃判定只用 `start_time`/`end_time`（详见 §3）。

### 1.10 九图—树类型—实现映射总表

| 图像 | 视觉关键词 | 抽象树类型 | iwant 映射（builder/kind） | 关键字段/边界 |
| --- | --- | --- | --- | --- |
| [single-tree.png](single-tree.png) | 单干、多枝、叶 | 有根 n 叉树原型 | `Ctree`/`tree_node`；任意 builder | `kind/name/role/attrs`；无渲染 |
| [multi-tree.jpg](multi-tree.jpg) | 36 种轮廓 | 一树多形/形态参数 | 同模型多 kind/profile/序列化 | 非 36 个内置布局 |
| [multi-tree-2.png](multi-tree-2.png) | 12 种树形、方块层级 | 异构节点/包含层级 | `FileTree`/`KnowledgeTree`/`CtreeSpec` | 节点 glyph 由上层决定 |
| [tree-with-roots.png](tree-with-roots.png) | 树冠+根系 | 根/祖先/来源方向 | `SourceTree`、`ObjectTree`、`KnowledgeTree` | `root()/path()`；无根因求解 |
| [3d-tree.jpg](3d-tree.jpg) | 3D 多干、垂根 | 空间嵌入/共享根 | `ObjectTree`/`WorldTree`；`x/y/z` | 无 3D 变换/物理 |
| [taiji-tree.jpg](taiji-tree.jpg) | 1→2→4→8、二进制/十进制 | 完全二叉树/状态展开 | `CtreeSpec`/`DecisionTree`/`CustomTree` | 无太极专用 builder/位算法 |
| [ai-tree.jpg](ai-tree.jpg) | 状态/转移/高亮路径 | 状态转移/决策树 | `DecisionTree` 名称、`CtreeSpec`、表达式/控制树 | 无策略/概率求解器 |
| [e-tree.jpg](e-tree.jpg) | 玻璃盒、电路板、发光树 | 4D 盒中的能量/电路树 | `PowerTree`/`ClockTree`/`ResetTree`/`VoltageTree`；`WorldTree` | 仅结构+数值告警，非电气求解 |
| [doc/timetree.jpg](../timetree.jpg) | 圆形系统发育树、4000 Myr 环 | 时间之树/生命树 | `TimeTree`（`Ctimeline`/`TimePoint`）、`WorldTree`、`snapshot_at` | 无系统发育/径向布局/连续时间 |

### 1.11 图 → 用户要求的树种类对照

| 用户目标树 | iwant 产物 | 入口/API | 当前状态 |
| --- | --- | --- | --- |
| **source tree** | `SourceTree` | `Ctree::build_source_tree` / `Ctree_file_builder::build_source_tree` | 已实现（本轮）；识别源码扩展名 + 常见数据/文档；忽略 `.git` 等目录 |
| **file tree** | `FileTree` | `Ctree::build_file_tree` / `build_file_tree` | 已实现；目录优先排序、符号链接不跟、`max_depth=128`、文件元数据 |
| **code tree** | `CodeTree` | `Ctree::build_code_tree` / `build_code_text` / `Ctree_code_builder` | 已实现（启发式）；23 profile + generic；token/span/role/表达式树 |
| **power tree** | `PowerTree` | `build_power_tree` / `Ctree_domain_builder` | 声明式结构 + 属性校验；非电气求解 |
| **clock tree** | `ClockTree` | `build_clock_tree` | 同上；`frequency_hz/period_ns/phase_deg/duty_pct` 数值告警 |
| **reset tree** | `ResetTree` | `build_reset_tree` | 同上；`polarity/sequence/assert_ms/deassert_ms` 校验 |
| **voltage tree** | `VoltageTree` | `build_voltage_tree` | 同上；`nominal_mv/min_mv/max_mv/ripple_mv` 与 `min<=max` 告警 |
| **n 种 knowledge tree** | `KnowledgeTree` + 任意 `kind` | `build_knowledge_tree(CtreeSpec)`、`build_from_outline`、`build_from_paths` | 已实现；spec/outline/paths/spec 文本均可；无推理/检索算法 |
| **object tree** | `ObjectTree` | `Ctree::build_object_tree` / `Ctree_object_builder` | 已实现；`family`、`l_relation`、4D 字段、`ObjectRef`、`max_depth/max_nodes` |
| **time tree** | `TimeTree` | `build_timeline_tree` / `Ctree_time_builder` | 已实现；`Ctimeline`/`TimePoint` 排序与对象引用 |
| **world tree** | `WorldTree` | `build_world_tree` | 已实现；多快照克隆 + 时间范围；配合 `snapshot_at` |

> 说明：`CtreeCategory` 还列有 `data`/`dependency`/`decision`/`custom`，但目前没有为它们单独命名 builder；可用 `CtreeSpec`/`build_from_spec` 或后续扩展实现。`CtreeCategory` 是 `tree_spec.h` 中的枚举/名称映射，实际 `Ctree` 用 `kind` 字符串（如 `CodeTree`、`PowerTree`）区分。

---

## 2. 任何事物都可成树：通用本体

### 2.1 形式定义

```text
Tree  = (V, E, root, order, kind, label, payload, attrs, span, space, time)
Node  = (id, kind, name, value, type_name, role, attrs,
         parent, ordered children, source span/token range,
         object/object_uuid, x,y,z, start/at/end)
Edge  = parent -> child（由父节点 sub_node 顺序与 child.role 决定）
Forest= 多个 root（Ctree::list）
```

- **根/节点/边/叶/森林**：根无父；非根恰有一个父；子节点有序；叶无子；森林是多根集合。`Ctree` 同时支持单根树与多根森林。
- **不变量**：自环/祖先环被 `tree_node::add_sub_node()`/`can_add_child()` 拒绝；`Ctree::validate()` 检查空子节点、父子指针一致、根无父/重复根、祖先/环，并在存在 `tokens` 时校验 token 区间与 `offset/length` 一致；遍历带 `seen` 集合，容忍脏数据不成环。
- **节点 ≠ 对象**：节点是关系中的“位置/角色”，`tree_node::object` 是非拥有 `Object*`，`object_uuid` 是关联键；同一对象可在多个位置/树出现；树是对象世界的投影。对象生命周期由调用方管理，树不 delete `Object`。
- **树 ≠ 图**：树要求单亲/无环/连通；多父、共享、环用森林、`ObjectRef` 叶或图（`src/algorithm/graph`、`Object::l_relation`）表达。

### 2.2 `tree_node` 与 `Ctree` 的字段

`tree_node`（`src/tree/tree_node.h`）：

| 字段 | 含义 |
| --- | --- |
| `node_id`（旧） | 全局递增节点号（兼容旧 API） |
| `kind` | 节点类别：`Root`/`File`/`Directory`/`Module`/`Class`/`Function`/`Variable`/`Object`/`PowerRail`/`TimePoint`/`Snapshot`/… |
| `name`/`value`/`type_name` | 标签、值/签名/原文、声明类型/关键字 |
| `role` | 相对父节点的角色：`root`/`declaration`/`method`/`condition`/`body`/`param`/`member`/`arg`/`value`/`branch`/`clause`/`family`/`relation`/`snapshot`/`time_point`/`object`/`domain` 等 |
| `attrs` | 任意 `string→string` 属性（modifiers/bases/operator/文件元数据/领域数值/object 元数据…） |
| `parent`、`sub_node` | 单亲、有序 children（旧类型 `std::list<void*>` 保留） |
| `line/col/end_line/end_col/offset/length` | 1 起始行列 + 源码字节区间 |
| `token_begin/token_end` | `Ctree::tokens` 中闭区间下标（无则 -1） |
| `uuid`/`object_uuid`/`object` | 节点身份与 Object 引用（非拥有） |
| `x/y/z`、`start_time/at_time/end_time` | 四维时空载荷 |

`Ctree`（`src/tree/tree.h`）：

- 元数据：`kind`、`name`/`alias`、`language`、`source_path`、`source_text`、`attrs`、`tokens`、`diagnostics`、`owned_nodes`、`list`（根）。
- 生命周期：`create_root`/`create_node`/`adopt`（由 `owned_nodes` 释放）；旧 `add`/`+=` 保持调用方所有权；`remove_node`/`remove_root`/`unlink_root`。
- 遍历/查询：`preorder`/`postorder`/`breadth_first`/`walk`；`find`/`find_all`/`find_contains`/`find_attr`/`find_by_id`/`find_by_uuid`/`node_at_path`/`path_of`/`source_slice`/`token_text`。
- 结构：`clone`/`clone_node`/`merge`/`sort_children`/`validate`。
- 序列化：`to_json`/`from_json`（`tree/1`，兼容 `code_tree/1`）、`to_legacy_json`、`to_text`、`to_dot`、`save_json`/`load_json`。
- 四维：`snapshot_at`。
- 构建便捷入口（16 个 `build_*`，见 §1.11 与 03）。

### 2.3 n 种 knowledge tree

“知识树”不是单一结构；`Ctree_knowledge_builder` 支持多种**输入形态**，输出统一 `KnowledgeTree`：

1. **声明式 spec**：`CtreeSpec`（`tree`/`attr`/`node`，节点可带 `kind/name/value/parent`、4D、object_uuid、任意 attrs）；适合任意领域/概念树。
2. **Markdown/缩进大纲**：`build_from_outline()`；`#` 标题、`-/*/+` 列表、`1.`/`1)` 编号、`[Kind] label`、`label: value` / `label = value`、`---` 分隔符。
3. **路径列表**：`build_from_paths(["/a/b/c=value", ...])`；重复前缀合并，叶带值。
4. **spec 文本**：`ctree_spec_parse_text()` 直接解析上述 `tree/attr/node` 文本；`ctree_spec_validate()` 校验重复 id、缺失 parent、自环、按 id/name 的环。
5. **代码/领域/对象/时间树**：它们也携带知识（结构知识/元数据），但不能替代推理或语义检索。

---

## 3. 四维时空、Object 与世界演化模型

### 3.1 四维坐标与对象

```text
W(t) = ( O(t), R(t), F(t), T(t) )
O(t)  : 时刻 t 的对象（Object：身份/时空/状态/行为）
R(t)  : 对象间关系（family 组成、l_relation 有向关系、ObjectRef 引用）
F(t)  : 对象树/森林（ObjectTree）
T(t)  : 时间容器（Ctimeline/TimePoint 或 WorldTree 快照序列）
```

- **空间**：`(x, y, z)`；来源 `Object::coord`（`Ocoord{x,y,z}`），写入 `tree_node::x/y/z` 与同名 `attrs`；文件/代码节点无空间坐标默认 0。
- **时间**：`Object::Otime` 三槽 `start_time/at_time/end_time` 写入 `tree_node::start_time/at_time/end_time`；`TimePoint` 另有 `timer`/`clock_*`/`Etime_orientation`/`Etime_scale`；`Ctimeline` 持有 `origin` 与 `time_point_list`。
- **对象**：`node->object` 非拥有指针；`object_uuid` 关联；`attrs` 记录 `object_uuid/object_id/object_name/object_alias/object_package/object_description/action/priority/count/family_count` 等。
- **关系**：`Object::family` 展开为子节点（保序，`family_index`）；`Object::l_relation` 在 `include_relations=true` 时展开为 `Relation` 叶（`relation_type/relation_name/parameter_present/target_uuid/target_name/target_alias`，目标对象 4D 信息）；不递归目标，避免图爆炸。
- **环/共享**：`Ctree_object_builder` 的 `visited` 集合遇到已访问对象时输出 `ObjectRef`（`role=object_ref`、`attrs.cycle=1` 或重复），使单亲树可表达 DAG/环；不丢对象、不无限递归。

### 3.2 时间切片：`snapshot_at(t)`

- 语义（`tree.cpp`）：节点若 `start_time==0 && end_time==0` 视为**恒在**；否则 `t < start_time` 或 `t > end_time` 为不活跃。
- 活跃节点保留；不活跃但存在活跃后代的祖先保留，并标 `attrs["snapshot_container"]="1"`；完全无活跃节点（自身及后代）的枝被剪掉。
- 输出 `out.attrs["snapshot_time"] = std::to_string(t)`；返回 `0`。
- **注意**：`at_time` 字段被存储/序列化，但当前活跃判定只使用 `start_time`/`end_time`；没有插值、速度、加速度、事件触发、连续时间。

### 3.3 时间树：`Ctree_time_builder::build_timeline`

- 输入 `Ctimeline*`：`origin`、`time_point_list`。
- 结果：`TimeTree` 根；按 `timer` 稳定排序生成 `TimePoint` 节点（名称 `@<timer>`，`role=time_point`，`type_name=timepoint`）；每个 `TimePoint` 的 `object_list` 成员生成 `ObjectRef` 叶（`role=object`，带 4D 字段与 `action` 等 attrs）。
- attrs：根 `origin_timer/time_point_count/origin_status/origin_scale/object_refs/start_time/end_time`；TimePoint `timer/status/time_scale/clock_start/clock_end/clock_now/object_count`。
- `TimePoint::status` 映射：`zero/start/past/origin/now/future`（真实 `Etime_orientation`）。
- **不是**系统发育树/谱系推断；只是“时间点—对象”的时间线。

### 3.4 世界树：`build_world_tree` 与多快照

- 输入：`std::vector<Ctree*> snapshots` + `times`（缺省用索引）。
- 结果：`WorldTree` 根；每个快照生成 `Snapshot(t=<t>)` 子节点（`role=snapshot`，attrs `index/time/snapshot_kind/snapshot_name/language`）；克隆快照的根树到 Snapshot 下；根 attrs `snapshot_count/copied_roots/start_time/end_time`，根 `start_time/at_time/end_time` 设为起止。
- 组合方式：`snapshot_at(t)` 做单树切片 → 多个切片/对象树组成 `WorldTree`；`tree_db` 可存任意时刻树（`tree_db/1`）。
- 表达“世界 = 不断更新/变化/运动的无数 Object 和 ObjectTree”：**离散快照序列 + 时间线 + 对象树**；更新语义由调用方在构建快照时决定（本库不自动推断变化事件）。

### 3.5 4D 模型边界（必须如实说明）

| 能力 | 现状 |
| --- | --- |
| 存储 `(x,y,z)` 与 `start/at/end` | 已实现（`tree_node` 字段、JSON、clone/snapshot） |
| 时间切片 | 已实现（`snapshot_at`，按 `start/end`） |
| 对象家族/关系 → `ObjectTree` | 已实现（`Ctree_object_builder`；`ObjectRef` 处理环/共享） |
| 时间线/多快照 | 已实现（`Ctree_time_builder`；`TimeTree`/`WorldTree`） |
| 连续时间/速度/加速度/运动积分 | **未实现**；无物理引擎 |
| 空间变换传播（父子矩阵、场景图） | **未实现**；无 `transform()`/相机/投影 |
| 碰撞/动力学/约束求解 | **未实现** |
| 跨快照对象同一性消解 | 仅用 `uuid`/`object_uuid` 关联；不自动对齐/合并 |
| 事件溯源/增量 diff/版本合并 | 未实现；`tree_db` 只按 id 存整树版本（自增 version） |
| 实时世界循环/tick | 未实现；`Object::obj_track` 未接入新树 |
| 真正的 `Ctimetree` 演化树 | 旧 `src/time/timetree.*` 仍是空壳；新 `Ctree_time_builder` 是时间线/世界快照，非系统发育/演化算法 |

---

## 4. 计算机体系树理论（iwant 定制）

### 4.1 基础与算法树

| 结构 | 不变量/操作 | 复杂度 | iwant 落点/API | 状态 |
| --- | --- | --- | --- | --- |
| 有根树/n 叉树/森林 | 父唯一、子有序、无环；前/中/后/层遍历 | O(n) | `Ctree`、`tree_node`、`preorder/postorder/breadth_first/walk` | 已实现（`src/tree`） |
| 二叉树/完全二叉树/满二叉树 | ≤2 子；完全/满节点数关系 | O(n) | 通用 `tree_node` 可表达；`CtreeSpec`；太极图 | 仅通用表达；无专用二叉索引/堆布局 builder |
| Trie/基数树 | 前缀共享；插入/查询 O(L) | O(L) | 无 Trie 容器；语言 profile 词表用 `std::set`；`Ctree` 可手工表达 | **未实现** |
| BST | 左<根<右；查找/插入/删除 | 平均 O(log n)，最坏 O(n) | 无专门 BST；`std::map` 是红黑树实现 | 不在 `src/tree` |
| AVL | 平衡因子 ∈{-1,0,1}；旋转 | O(log n) | `doc/coding-mastery/demo/trees_demo.cpp` 有 AVL 演示（18 断言） | 教学/验证 demo；不在 `src/tree` |
| 红黑树 | 黑高平衡/根黑/红不相邻 | O(log n) | C++ `std::map`/`std::set` 底层；无自研实现 | 间接使用 |
| B 树/B+ 树 | 多路平衡、节点满载、磁盘索引 | O(log_B n) | 仓库无实现；`tree_db` 是 JSON 内存/文件存储 | **未实现** |
| 堆/优先队列 | 完全二叉树+堆序 | push/pop O(log n) | `Csort::heap`（堆排序）；无 `src/tree` 堆容器 | 仅排序算法 |
| Huffman 树 | 前缀码、贪心合并 | O(n log n) | 仓库无实现；可用通用节点 + 未来算法 | **未实现** |
| 线段树 | 区间合并、点改/区间查 | O(log n) | `trees_demo.cpp` 有演示；不在 `src/tree`/`src/algorithm` | demo |
| Fenwick/树状数组 | lowbit 分段、前缀和 | O(log n) | `trees_demo.cpp` 有演示；非节点树 | demo |
| 并查集 | 父森林 + 路径压缩/按秩 | α(n) | `src/algorithm/graph.cpp` Kruskal 使用；`trees_demo` | 图算法内部 |
| 树 DP/LCA/树哈希/同构 | 子树合并、倍增、括号序列/质数哈希 | O(n)/O(n log n) | `doc/coding-mastery/02-dsa-trees-graph-math.md` 有理论清单；`src/tree` 无通用 LCA/树哈希 | 理论/未来 |
| Merkle 树/哈希树 | 内容寻址、规范排序、父子哈希 | O(n) | 无通用 Merkle API；Git tree 见 `Ccode_vcs_tree` | 仅 Git tree 实例 |

### 4.2 语言与编译树

| 结构 | 不变量/操作 | iwant 落点/API | 状态/边界 |
| --- | --- | --- | --- |
| 解析树/CST | 文法派生、有序、覆盖源码、span | 旧 `CcodeParser`（C-like 子集 + Python 子集，`CodeNode`）；`Ctree_code_builder` 产生结构树 + token/span；`Ccode_tree` 是扁平大纲 | 部分；**不是**全语法 CST；`CcodeParser` 未改 |
| AST | 语法树+语义/绑定；可遍历执行 | `Ckeyword_tree`（`CodeNode`→`Ckeyword_node`，绑定关键字对象）；`CcodeParser`；新 `Ctree` 尚无全量 AST 桥 | 解释器路径保留；新树→解释器未接 |
| IR | 三地址/SSA/图；优化与生成 | `src/code` 有 IR 相关代码（旧流水线）；`src/tree` 无 IR | 不属于树库 |
| 表达式树 | 优先级/结合性；求值 | `Ctree_code_builder` 的 Pratt 表达式节点：`Assign/Binary/Unary/Call/Member/Index/Ternary/Literal/Identifier/Paren/Array/Map/Property/Postfix/Sequence/Raw/Unknown`；`attrs.operator`；`role`；验证内 `eval_expr` 对 6 语言求值 | 已实现（启发式表达式解析）；不保证全语法 |
| DOM/JSON/配置树 | 包含/字段顺序/往返 | `object_json` 是 JSON 值树；`Ctree::to_json/from_json` 是 `tree/1` 树文档；无 XML DOM 库 | 部分（JSON 往返已实现） |
| 决策树 | 状态/条件/分支/叶；策略/搜索 | `ai-tree.jpg` 概念；`CtreeCategory::decision`/`DecisionTree` 名称；`CtreeSpec` 可表达；无专用决策/策略 builder | 概念/结构表达；非策略引擎 |
| 行为树 | 选择/序列/条件/动作节点，执行状态 | 仓库无行为树实现；`src/plan`/`src/block` 等旧壳 | **未实现** |
| 依赖/调用树 | 多父/DAG、环检测、拓扑 | `CtreeCategory::dependency`；`Object::family`/`l_relation` 可产 `ObjectTree`/`Relation`；图算法在 `src/algorithm/graph.*`（BFS/DFS/Dijkstra/拓扑/components/cycle/Kruskal） | 概念/对象关系可表达；无自动调用图/Call Graph builder |
| Git tree/Merkle | 内容哈希、目录树、index/worktree、排序 | `Ccode_vcs_tree`（`code_vcs_tree_entry/node`、`build_files_tree`、`write_tree_node`、`write_index_tree`、`walk_worktree`、`cmd_checkout`） | 已实现且被 Git oracle 锁定；**不是** `src/tree` 通用 API |
| 代码大纲树 | 类/函数/变量/参数/控制/注释/导入 | 旧 `Ccode_tree`（`CodeTreeItem` 扁平数组、`code_tree/1`、8 硬编码 profile、启发式）；`Ccode_tree` 命令动作 `tree`/`tree_find` | 保留未改；新 `CodeTree` 是另一套 `tree/1` |

### 4.3 系统与领域树

| 结构 | iwant 落点 | 状态/边界 |
| --- | --- | --- |
| 文件/目录树 | `Ctree_file_builder`：`FileTree`；目录优先、字节序、符号链接、`max_depth=128`、元数据 | 已实现；POSIX/Windows 分支代码存在，MSVC 未实编 |
| 源码树 | `Ctree_file_builder`：`SourceTree`；源码扩展名 + 文档/数据扩展；忽略 `.git` 等；`language`/`source_files` | 已实现 |
| 知识/语义树 | `Ctree_knowledge_builder`：spec/outline/paths；`KnowledgeTree`/任意 kind | 已实现结构；无推理/本体检索 |
| 对象树 | `Ctree_object_builder`：`ObjectTree`；`family`/`l_relation`/4D/`ObjectRef` | 已实现快照；对象生命周期由调用方 |
| 时间/世界树 | `Ctree_time_builder`：`TimeTree`/`WorldTree`；`snapshot_at`；`tree_db` | 离散快照；无连续物理 |
| 电源/时钟/复位/电压树 | `Ctree_domain_builder`：`PowerTree`/`ClockTree`/`ResetTree`/`VoltageTree`；属性校验 | 声明式建模+告警；无电气/时序求解；旧 `src/hardware/*_tree` 仍空壳 |
| 场景图 | `x/y/z` 字段；矩阵/变换传播未实现；无渲染 | **未实现** |
| 组织/知识树数据模型 | `database/organization.sql` 的 `parents/firstchild/nextsibling`；`Object::family` 兄弟链（`object_family.h`） | 旧持久化/加载模型；与 `src/tree` 尚未统一 |

### 4.4 本库 API 与树操作对应

| 树操作 | API |
| --- | --- |
| 声明/构建 | `CtreeSpec` + `build_from_spec`；`build_*`；各 `Ctree_*_builder` |
| 节点/边/顺序 | `create_root/create_node/adopt`；`tree_node::add_sub_node/remove_child/detach`；`role`；`sub_node` 顺序；`sort_children` |
| 遍历/访问者 | `preorder/postorder/breadth_first`；`walk(Ctree_func*, order)`；旧 `Ctree_func::runme`（无独立 Visitor 类） |
| 查询/路径/切片 | `find*`、`find_by_id/uuid`、`path_of`、`node_at_path`、`source_slice`、`token_text` |
| 校验 | `validate(&err)`（结构校验，不是语义校验） |
| 序列化 | `tree/1`（`to_json/from_json`）、`code_tree/1`（`to_legacy_json`）、`to_text`、`to_dot`、`tree_db/1` |
| 复制/合并 | `clone`、`clone_node`、`merge`、拷贝构造/赋值 |
| 4D | `snapshot_at`；节点 `x/y/z/start/at/end`；`ObjectTree`/`TimeTree`/`WorldTree` |

---

## 5. 从问题到树：五步法与选型

### 5.1 五步法

1. **判定形状**：问题能否表示为“单亲、无环、有序”的层级？
   - 不能（多父/共享/环）→ 森林、`ObjectRef`、关系图/`src/algorithm/graph`；不要强行塞进树。
   - 能 → 选择树类型（见 5.2）。
2. **选择入口**：
   - 有文件/源码 → `build_file_tree`/`build_source_tree`/`build_code_tree`。
   - 有声明式结构（硬件/领域/概念）→ `CtreeSpec` + `build_power_tree`/`clock_tree`/`reset_tree`/`voltage_tree`/`build_from_spec`。
   - 有文本大纲/路径 → `build_from_outline`/`build_from_paths`。
   - 有 `Object` 家族/关系 → `build_object_tree`。
   - 有 `Ctimeline`/多快照 → `build_timeline_tree`/`build_world_tree` + `snapshot_at`。
   - 都没有 → 先用 `CtreeSpec`，或新增 `Ctree_*_builder : Object`（见 03 §9）。
3. **设计节点模式**：`kind`、`name/value/type_name`、`role`、`attrs`、`span/token`、`object/time/space`；先写不变量。
4. **构建并校验**：`build_*` → `validate(&err)` → `to_json` 往返 → 必要时 `to_legacy_json`/`snapshot_at`/`tree_db`；诊断 `diagnostics` 必须检查（错误/警告）。
5. **查询/持久化/解释**：`find*`/`node_at_path`/`path_of`/`source_slice`；`tree_db`；`to_text/to_dot`；未来解释器按 `kind/role/children` 与 `tokens` 消费。

### 5.2 选型速查

| 问题形态 | 首选 | 说明 |
| --- | --- | --- |
| 目录/文件/源码结构 | `FileTree`/`SourceTree` | 元数据、忽略规则、语言标注；不解析内容 |
| 多语言源码结构 | `CodeTree` | profile 数据驱动；启发式；generic 不猜声明 |
| 需要严格语法/执行 | `CcodeParser`+`Ckeyword_tree`（旧）或未来 AST 桥 | `src/tree` 不是完整 parser |
| 硬件供电/时钟/复位/电压 | `PowerTree`/`ClockTree`/`ResetTree`/`VoltageTree` | 声明式 + 数值告警；非求解器 |
| 概念/知识/文档层级 | `KnowledgeTree`（spec/outline/paths） | 任意 kind/attrs；可带 4D/object |
| 对象家族/关系 | `ObjectTree` | `family`/`l_relation`/`ObjectRef`/4D |
| 时间线/多时刻世界 | `TimeTree`/`WorldTree` + `snapshot_at` | 离散快照；无物理引擎 |
| 多父/共享/环 | `ObjectRef`/关系图/`algorithm/graph` | 树是投影；不要伪造单亲 |
| 需要 O(log n) 有序/区间/前缀 | BST/AVL/RB/B/堆/线段树/Fenwick/Trie | 专门不变量，不属于通用树；见 §4 与 `src/algorithm` |

---

## 6. 仓库树代码谱系与旧缺陷修复（摘要）

完整逐文件盘点见 [02-tree-code-inventory.md](02-tree-code-inventory.md)，API/验证/边界见 [03-tree-class-library.md](03-tree-class-library.md)。

| 代码 | 角色 | 状态 |
| --- | --- | --- |
| 旧 `src/tree`（HEAD `f04597da`，8 文件 310 行；旧摘要 318 行为另一口径，见 02） | `Ctree`/`tree_node`/`Ctree_func`/`Ctree_db` 雏形 | **旧桩**：`tree_node::traversal` 只走一层且返回 0；无环检测；无所有权；`Ctree_db` 空壳 |
| 新 `src/tree`（本轮 tree-upgrade，13 `.cpp` + 12 `.h` + `Makefile`） | 通用树库：`tree_spec/node/func/tree/build/code[_profile,_lexer]/file/knowledge/domain/object/db` | 已实现并验证；旧 `Ctree`/`tree_node`/`Ctree_func` API 兼容 |
| `src/time/timetree.*` | `Ctimetree` | **仍空壳**；新 `Ctree_time_builder` 提供 `TimeTree`/`WorldTree`，不改旧类 |
| `src/time/timeline.*` + `timepoint.*` | `Ctimeline`/`TimePoint` | 旧时间模型，被 `Ctree_time_builder` 消费 |
| `src/code/code_tree.*`（1,406+87 行） | 旧 `Ccode_tree` 扁平大纲树；`code_tree/1`；8 硬编码 profile；`tree`/`tree_find` 命令动作 | **未改**；仍与 `CcodeParser` 独立；旧 JSON 转义未改 |
| `src/code/code_vcs_tree.*`（903+101 行） | Git tree/index/worktree、`build_files_tree`/`write_tree_node`/`cmd_checkout` | **未改**；Git oracle 锁定 |
| `src/keywords/keyword_tree.*` + `keyword_node.*` | `Ckeyword_tree`：`CodeNode` → `Ckeyword_node`；解释器 AST | **未改**；`Ckeyword_exec` 仍消费它 |
| `src/hardware/{power,clock,reset,voltage}_tree.*`、`src/{car,home,deploy,materiel,ocean,satellite,security,spaceport}/*_tree.*` | 12 个领域占位类（24 文件 601 行 `wc` 快照） | **仍空壳**；新 domain builder 在 `src/tree` 提供同概念结构能力 |
| `src/object` family/relation + `database/organization.sql` | `Object::family`、`l_relation`、`parents/firstchild/nextsibling` | 旧对象/持久化模型；新 `ObjectTree` 读取 live `Object` 家族/关系，不改旧持久化 |
| `src/algorithm/graph.*`、`doc/coding-mastery/demo/trees_demo.cpp` | 图算法；AVL/线段树/Fenwick/Pratt/图 18 断言 | 树理论/算法底座；不属 `src/tree` |

**旧缺陷 → 新实现（摘要）**：
- 旧 `tree_node::traversal` 单层且恒 0 → 新迭代遍历 + `seen` + 返回访问数；harness `legacy` 断言 `tree_node::traversal recurses`、`Ctree::traversal returns count`。
- 旧 `TREE_TEST` 的栈树守卫已在新 `src/tree/tree.cpp` 恢复；其等价旧行为由 `ai/tree-class/validation/harness_main.cpp::test_legacy_nodes` 覆盖（栈节点 + `+=` + 计数 + validate）。
- 旧无环检测 → `tree_node::can_add_child`/`add_sub_node` 拒绝自环/祖先环；harness `generic: cycle rejected`。
- 旧所有权混乱/析构不释放 → `owned_nodes`；`create_root/create_node/adopt` 拥有，旧 `add` 保持调用方所有权；`unlink_root`/`remove_node`。
- 旧 `Ctree_db` 空壳 → 内存 map + `tree_db/1`、版本自增、`save/load`。
- 旧 `Ctimetree` 空壳 → 仍保留；新库以 `TimeTree`/`WorldTree` 实现时间/世界结构（不是系统发育树）。
- 旧 `Ccode_tree` JSON 控制字符转义漏洞 → 旧类未改；新 `tree/1` 已补 `\u00XX`（`tree_json_escape`）。

---

## 7. 验证与可核验清单（2026-12-22 快照）

```bash
python3 ai/tree-class/validation/smoke.py
# tree_languages: ok profiles=23 keyword_languages=22 keyword_files=22 kdb_bytes=15056
# building: /tmp/iwant_tree_validation/tree_test
# tree validation: build ok (15 sources)
# running: /tmp/iwant_tree_validation/tree_test .../ai/tree-class/validation/samples
# TREE pass=476 fail=0
# real_headers=ok files=13
# tree validation: PASS

python3 ai/tree-class/tools/tree_languages_check.py --check
# tree_languages: ok profiles=23 keyword_languages=22 keyword_files=22 kdb_bytes=15056

wc -l src/tree/*        # 2026-12-22 00:10 快照：11226 total（13 cpp + 12 h + Makefile）
```

- `smoke.py` 已把语言数据门禁并入：先 `tree_languages_check.py --check`，再 `build.py`（迷你 Object/time 桩 + 全部 `src/tree/*.cpp`，`-Wall -Wextra -Werror`），再运行 476 断言 harness，最后用真实头做 `-fsyntax-only`（13 个 `.cpp`）。
- 476 断言覆盖：旧 API、通用核心、Spec、知识/域树、文件/源码树、Object/4D、time/world、`tree_db`、表达式求值就绪、23 profile + unknown 样本、span/token 不变量、legacy 桥。
- 24 份样本：`ai/tree-class/validation/samples/`（23 个语言 profile 各 1 份，含 `sample_matlab.mlx`、`sample_objc.m`；外加 `sample_unknown.xyz` 1 份）。
- 表达式求值演示：`cpp/py/js/ruby/lua/java` 的 `x = 1 + 2 * 3` 从 `Variable`→表达式子树求值 `7`；`(1 + 2) * 3` 求值 `9`；仅验证脚本内 `eval_expr`，不是生产解释器。
- VS 工程已由 lead 同步：winIWant 两个全量工程 `added=17`，`vs_project_sync=ok projects=3`。
- 待/未做：Windows/MSVC 未实编；原 PowerShell 全量套件未重跑；真实 `CcodeParser`/`Ckeyword_tree`→新树的生产解释器桥、3D/物理仿真未做；`TREE_TEST=1` 的旧 main 未单独编译运行（源码守卫已恢复，等价场景由 harness 覆盖）。

---

## 8. 相关文档

- [README.md](README.md) — 本目录索引、阅读顺序、复跑命令。
- [02-tree-code-inventory.md](02-tree-code-inventory.md) — 全仓 C++ 树代码逐文件盘点（含 HEAD 旧桩、旧缺陷与未改契约）。
- [03-tree-class-library.md](03-tree-class-library.md) — `src/tree` 模型、API、builder、验证、边界、扩展指南。
- `ai/kb/47-tree-knowledge.md` — 知识库速查（状态框、图片速查、CS 速查、API/示例、验证、边界）。
- `ai/skills/iwant-tree/SKILL.md` — 可加载技能卡（五步法、code tree 流程、常见坑）。
- 数据：`ai/tree-class/knowledge/tree_languages.kdb`（23 profiles）；验证：`ai/tree-class/validation/`；生成/校验器：`ai/tree-class/tools/tree_languages_check.py`。
- 旧理论与资产：`ai/kb/22-iwant-thought-system.md`、`23-thinking-code-blueprint.md`、`24-package-worldview-map.md`、`27-coding-mastery.md`、`30-object-cosmos.md`；`doc/coding-mastery/02-dsa-trees-graph-math.md`、`demo/trees_demo.cpp`。
