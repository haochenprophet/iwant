# 22 iwant 思维体系：从手稿到代码的完整还原

> 证据说明
> - **手稿**：`doc/treatise/ai-treatise.7z` 内 27 页手写笔记（本次已解压逐页读；日期可见 2024.12.6 / 2025.4.18 / 2025.6.28）。引用格式 `IMG_41xx`。
> - **代码**：以 `path:line` 引用；行号会随代码漂移，以当前代码为准。
> - 手稿字迹潦草处已标注「辨读存疑」；手稿与代码之间没有作者写下的对照材料，凡对应关系为语义推定者标 **【推测】**。
> - 结论一句话：**作者不是在"写一个 C++ 框架"，而是把一套关于"思维如何存在、如何运算"的理论，逐词映射成 C++ 对象模型。代码是这套理论的"可执行原型"：词法与骨架先行，推理引擎滞后。**

---

## 1. 手稿 30 条理论（原文纲目 + 代码落点）

`IMG_4102` 是一页编号目录，标题为「理论体系：思维时空 顶层理论」。以下按原编号整理，并把另两页（`IMG_4112–4128`）展开的公式/定义并入对应条目。

| # | 原文纲目（辨读） | 核心含义 | 代码落点 |
| ---: | --- | --- | --- |
| 1 | 思维时空无限理论 | 思维空间是无限单位构成的无限体 | `Object`/`family` 扁平全联；`object.cpp:216-233` |
| 2 | 思维向量基本单位理论 | 思维的最小单位是可运算的"向量" | `ActionInfo.step`、`Otime` 三槽、`Cparameter` |
| 3 | 现实中抽象逻辑理论 | 从现实实体抽掉具体色彩，只留一般关系 | `[tag]` 模板替换：`src/class/class.cpp:40-49`、`temp_def.h:7-10` |
| 4 | 条件自选选择运算法则（自然态?） | 在条件系统中自选路径 | `Action::t` + `EatcionRelation` 位/关系判定【推测】 |
| 5 | 盲区思维理论 | 任何思维都有照不到的暗处 | 61 个虚函数大量空实现（`object.cpp:1020-1236` 全 return -1） |
| 6 | 零思维理论 | 只有形式、内容趋于 0 的抽象态 | `ACTION_T action=0`（none）、`execute()` 空实现 |
| 7 | 超算关系体系 | 超出常规规模的关系集合 | `Ctree` 的 `list<void*>` 全联节点；未实现遍历 |
| 8 | 人的自我意识·行动·反馈理论 | 意识—行动—反馈闭环 | `feedback()` 仅声明空钩子（`object.cpp:1135-1141`） |
| 9 | 心理思维状态理论 | 心理状态可被记录/比较 | `Udata status`、`main_return_value` |
| 10 | 全联算法理论 | 全部对象在一张关系网中运算 | `family`/`exist_family` 双向登记（`object.h:222-223`） |
| 11 | 大脑分时·分态理论 | 同一主体在不同时段处于不同态 | `TimelineStatus{now,past,future}`、`obj_track`（`object.h:230`） |
| 12 | 逻辑 | 思维与对象的推理规则 | 15 种 `EatcionRelation`（`action_type.h:7-23`） |
| 13 | 具体得全联中特殊条件理论 | 全局关系中截取局部条件 | 条件系统 = 全联的子集（`IMG_4110`） |
| 14 | 全联性·综合结果决策理论 | 多因素综合后决策 | `deal_cmd` 六步（`object.cpp:1470-1504`） |
| 15 | 单色调（抽象中思维）彩色思维理论 | 单一符号承载多义 | 一词一类、`name/alias` 双名寻址 |
| 16 | 无限推比出的熵理论 | 无限组合中的无序度 | `ACTION_T` 64 位组合空间【推测】 |
| 17 | 时序思维空间 | 时间×空间中的思维 | `Otime`+`Orange` 双三槽（`object.h:132-152`） |
| 18 | 成功瞬间向量算法 | 成功时刻的方向/增量 | 动作返回值/轨迹记录【推测】 |
| 19 | 实体关系实现通信理论 | 关系即通信通道 | `Orelation{type,parameter}`（`relation.h:45-55`） |
| 20 | 思维创造性发现即全联中发明 | 创造=在全联中组合出新关系 | 模板+生成器组合既有类 |
| 21 | 机联：有机（时序性·逻辑性·目的性）联系 | 有生命的联系，非机械连接 | `RelationType{time,logic}`；目的性落到 `priority`/`goal` 缺位 |
| 22 | 知识体：物质体 | 知识是物质属性的内化 | 对象同时持符号（name/uuid）与地址（`udata`/`my_mem`） |
| 23 | 思维映射理论 | 以符号映射对象的时空与状态 | `who/where/when/how/func` 五问虚接口（`object.h:372-379`） |
| 24 | 思维区域限定和收敛性理论 | 思维有界且应收敛 | 128 深度上限、0 锚行、三态返回、`CFILE_*_MAX` |
| 25 | 实现思维目标的最优化算法＝时间成本，和目标的正反馈到人的行动 | 目标→最少步/最少时间→反馈行动 | 无优化器；动作表线性扫描（`object.cpp:886-897`） |
| 26 | 条件系统理论 | 有限规则从全联中截取机联 | `Action` 表 + `is_action` |
| 27 | 对抗性互动条件系统思维 | 目标与阻碍的对抗 | `block/stratagem/plan` 空壳；无对抗求解器 |
| 28 | 人记忆的环境关系 | 记忆连同环境一起存 | `obj_track` 以时间为键记录对象时空轨迹（`object.h:230`） |
| 29 | 能力/能知思维（辨读存疑） | 主体能力决定可知范围 | `func()`/`MyFunc` 统一可调用能力 |
| 30 | 群、有机群、群逻辑、群属性 | 群体的结构、联系、逻辑与属性 | `family`/`exist_family`；`HumanRelation`（`relation.h:15-26`） |

补充纲目（`IMG_4111–4128` 展开，未进 30 条目录）：

| 主题 | 原文要点 | 证据 |
| --- | --- | --- |
| 阻碍算法 | 实现目标的算法=进程算法；阻碍=阻拦算法；`f(n+1)=f(n)+f(n')` | `IMG_4112` |
| 关键步/参照量 | 起决定作用的是关键步；量度阻碍的是参照量（路程/重量/时间/金钱） | `IMG_4113–4114` |
| 结构改写 | 组合爆炸时改结构：树形/非线性/"升维以降维" | `IMG_4114` |
| 群结构公式 | 群结构 `f` × 群联 `L` = 群效；有群作用域/值域 | `IMG_4118` |
| 决策公式 | `(N/N-J)` 感觉环境→决策信息→决策评析→决策行动→返回记忆量 | `IMG_4128` |
| 记忆两面 | 物理面（形状/大小/动静/颜色）与思维面（意义/作用/地位） | `IMG_4121` |
| 记忆选择/模糊 | 只记重点、只记大体形态 | `IMG_4121` |
| 个体/群体时序 | 个体时序与群体时序是同一时钟的两个尺度 | `IMG_4120` |
| 抽象符号 | 用一个符号表示客观，抛开具体色彩，只留一般关系 | `IMG_4120` |
| 控制即结构 | 控制是系统性结构，尤其群体控制 | `IMG_4123` |
| 人是时空中的人 | 对象必须同时携带身份/时间/空间 | `IMG_4123` |

---

## 2. 五层理论骨架

### 2.1 存在论（Ontology）：万物皆思维单位

- 思维空间 = 无限个思维单位构成的无限体；思维单位 = 现实实体的抽象表示（`IMG_4104`）。
- 代码：`class Object : public Osetting` 是唯一根（`src/object/object.h:246`）；`Osetting` 三重继承 `Ouuid`、`Otime`、`Orange`（`object.h:172`）；构造即自赋 `id/uuid/name/alias`（`object.cpp:89-103`）。
- **作者用"类"表达"存在"**：每个名词（行星、军舰、关键字、汇编指令、函数）都先成为一个类，再谈行为。全库 3,117 个类、1,475 个词条类中约 1,396 个只有 `name/alias`（词条先行）。

### 2.2 关系论（Relation）：全联 → 机联 → 条件

- 全联：一切实体与关系在同一张网里（`IMG_4105`）。代码 = `family`/`exist_family` 双向登记 + 全局注册表（`object.cpp:216-233`、`global/g_code_func.i:3-69`）。
- 机联：带时序性、逻辑性、目的性的有机联系（`IMG_4102` 第 21 条）。代码 = `RelationType{time,logic,...}`（`relation.h:7`）、`Orelation{type,parameter}`（`relation.h:45-55`）。
- 条件系统：机联在特定范围内的子集（`IMG_4110`：`∞≤∞`）。代码 = `Action` 表 + 15 种 `EatcionRelation` + `is_action`（`action_type.h:7-23`、`object.cpp:866-897`）。
- 三种关系层次在代码里**没有连起来**：`relation` 无人写入、`deal_action` 无活调用点、动作表只用 `equal`。这是"理论先行、引擎滞后"的最明显断层。

### 2.3 时序论（Time）：三槽、41 尺度、6 方向

- 每个对象出生即带时间区间：起/中/止三槽（`Otime`，`object.h:132-144`）；出生时三点重合（`object.cpp:75-87`）——过去/未来是待填充的潜在位。
- 时间点有 41 档尺度（普朗克时间→银河年，含"候/旬/节气"）与 6 个方向（zero/start/past/origin/now/future）（`timepoint.h:9-63`）。
- 时间轴三层：`Ctimeline`（原点+时间点）→ `TimePoint`（对象集合）→ 对象；`obj_track` 以时间为键记录对象状态轨迹（`object.h:230`）。
- **个体时序 = 对象自己的轨迹；群体时序 = family 链上的轮询节拍**（`IMG_4120`；`dispatch_cmd` 沿 family 递归，`object.cpp:1437-1467`）。

### 2.4 群论（Group）：结构 × 联系 = 群效

- 群 = 整体/部分按方式构成的组合，有"群环境"（`IMG_4104`）；群逻辑 = 内在/外在、整体/部分的时空或约束关系。
- 公式：群结构 `f` × 群联 `L` = 群效，且有作用域/值域（`IMG_4118`）。
- 代码：`family`（我属于谁）+ `exist_family`（谁属于我）双向表；`addMe` 同时登记双方（`object.cpp:216-223`）；`HumanRelation` 提供 family/organize/community/enemy 等人伦关系（`relation.h:15-26`）。
- 现状：群表存在，但"乘积"没有实现；域包（mars/ocean/warship）大多没有 `*_g_code_func.i`，即没有真正入网。

### 2.5 决策论（Decision）：六步 = 一次完整的思维闭环

`IMG_4128` 的公式：

```
(N/N-J) 感觉/感官环境 ～ 决策信息 ＋ 决策评析 ～ 决策行动 ～ 返回记忆量
```

代码里的 `deal_cmd` 六步（`object.cpp:1470-1504`，`src/file/file.cpp:1227-1262` 逐字复刻）：

1. 检查输入（感官输入）
2. 保存 cmd（记忆）
3. 读 silent（状态/抑制）
4. `get_action`（识别）
5. `set_action_parameter`（解析/绑定）
6. `do_action`（行动）+ `main_return_value`（返回记忆量 → 进程退出码）

**这是整套思维体系唯一被完整实现的闭环**，也是理解作者的关键：他把"一次命令执行"当成"一次思维决策"来建模。

### 2.6 自举论（Self-generation）：无枪无炮，自造自身

- `README.md:25-26`、`doc/think.txt:20-21`：Self-creation、Self-renewal、creating classes、creating source code、creating Makefiles。
- 代码：`[tag]` 模板 + `Cclass::create()` 生成 `.h/.cpp`（`class.cpp:40-49`、`temp_def.h:7-10`）；`Ccode` 扫描目录生成 `g_code.i` 与 `addMe` 行（`code.cpp:61-91`）；`object.cpp:2` 包含自己生成的 `g_code.i` —— **产物里住着生成器**（衔尾蛇）。
- 语言对象化是同一逻辑：262 个关键字、951 条指令、77 个运算符、C 库函数、SQL 关键字全部变成 `Object` 子类，等待"解释器/生成器"消费。
- 这是"让代码有思维"的原型机制：**代码不只是被写出来的，它可以生成、注册、寻址、调用自身。**

---

## 3. 关键公式 → 代码映射

| 理论公式/命题 | 代码实现 | 完成度 |
| --- | --- | :---: |
| 思维单位 = 抽象实体 | `Object` + `name/alias/id/uuid` | ✅ |
| 对象 = 身份+时间+空间 | `Osetting : Ouuid, Otime, Orange` | ✅ |
| 全联 = 所有对象一张网 | `family/exist_family` + 全局 62 对象 | 🟡 表在，网稀疏 |
| 机联 = 时序+逻辑+目的 | `RelationType{time,logic}`；目的性无字段 | 🟡 |
| 条件系统 = 全联子集 | `Action` 表 + 15 关系 + `is_action` | 🟡 仅 equal 在用 |
| 决策 = 六步闭环 | `deal_cmd` 六步 | ✅（骨架） |
| 返回记忆量 | `main_return_value` → 退出码 | ✅ |
| 时序 = 时间键轨迹 | `Otime`、`obj_track`、`Ctimeline` | 🟡 `Ctimetree` 空壳 |
| 群效 = 结构×联系 | `family` + `relation` 分离 | ❌ 无乘积 |
| 阻碍/关键步/最优化 | 无优化器，线性遍历 | ❌ |
| 反馈闭环 | `feedback()` 空实现 | ❌ |
| 记忆选择性/模糊性 | 只留小槽位（`s_offset/s_size/s_time`） | 🟡 无衰减/淘汰 |
| 自举生成 | `[tag]` 模板 + `g_code` 注册 | ✅ |
| 收敛/有限性 | 128 深度上限、0 锚行、三态返回 | ✅ |

---

## 4. 作者思维特征（从手稿与代码反推）

1. **词法优先**：先命名万物，再实现行为。1,475 个词条类、951 条指令类没有操作码、`Ctimetree` 空壳、`execute/feedback` 空实现——都是"先占位"。
2. **一元本体**：万物一个根 `Object`；部件不继承母体（`car_battery : public Object` 而不是 `car`），层级靠组合与命名前缀，不靠继承树。
3. **时空是行李**：对象出生即携带身份/时间/空间三件套；"人是时空中的人"（`IMG_4123`）。
4. **关系先于分类**：用 `family`/`relation` 表达世界，而不是用继承体系分类世界。
5. **时序与因果**：时间有方向、有尺度、可记录轨迹；记忆带环境（"复现彼时的环境信息"）。
6. **收敛与有限性**：41 档时间尺度、6 个方向、128 深度上限、0 锚行、三态返回——处处设界，防止无限。
7. **对抗/阻碍/最优化**：目标—阻碍—反馈三角；关键步、参照量、最少步。这是他的"算法美学"。
8. **反身自举**：生成器生成自己；`object.cpp` 包含自己生成的注册表——系统能观察并改写自身。
9. **诗性自述即规格**：`doc/think.txt` 与 README 的"我是时间/我是空间/无枪无炮"不是文学装饰，而是字段与机制的隐喻式规格说明。

---

## 5. 理论与代码的偏差（必须诚实记录）

| 断层 | 证据 | 影响 |
| --- | --- | --- |
| 关系引擎空转 | `add_relation` 建节点不写关系（`object.cpp:181-194`）；`deal_action` 唯一调用点被注释（`stock_db.cpp:1061`） | "机联/条件系统"只有声明 |
| 反馈未闭环 | `feedback()` 直接 `return -1`（`object.cpp:1135-1141`） | 决策第 7 步缺失 |
| 树遍历不递归 | `tree_node.cpp:21-33` 只处理自身与直接子节点，`node_count` 恒 0 | "全联树"没走通 |
| 时间树空壳 | `Ctimetree` 无树结构；`Ctimeline` 只在 file 之外少量使用 | "时序思维空间"未落地 |
| 词条无行为 | 1,396/1,475 词条类只有 `name/alias` | 解释器/生成器未消费 |
| 60 字段大半未接线 | `Osetting` 60 成员，`obj_track`/`l_relation`/`action_info` 等无写入 | 思维位置预留 ≠ 能力 |
| 六步多版本漂移 | 通用版无人调用；7 个包手抄变体（file/cmos/main/stock/my_sql/code/class） | 协议统一但实现分叉 |
| 动作位语义混用 | `ACTION_T` 注释同时允许"位"与"序号"；stock 表 BITn 与序号混编 | 位组合会误命中 |

---

## 6. 如何用这份理解

- **理解代码为什么长这样**：先读本文 §1–§2，再看 `doc/file/file-class/01-five-layer-framework.md` 与 `ai/kb/18-file-package.md`。
- **接着实现"会思考的代码"**：见 `ai/kb/23-thinking-code-blueprint.md`——把本文的公式变成可运行设计。
- **理解包的分类法**：见 `ai/kb/24-package-worldview-map.md`。
- **复现本次分析**：手稿在 `doc/treatise/ai-treatise.7z`；`doc/think.txt`、`doc/tree/taiji-tree.jpg`、`doc/timetree.jpg` 是三个关键图示。

---

## 7. 证据与不确定性

- 手稿 27 页全部读过；字迹辨读存疑条目：第 4、7、24、29 条（`IMG_4102`），`IMG_4121–4123` 约三成连笔字未能逐字确认。引用只保证**结构与关键词**可靠，原字需作者校订。
- 页码顺序与文件编号不一致（`IMG_4107` 标 p.22、`IMG_4106` 标 p.23），本文按内容归类，不按文件顺序。
- 手稿与代码之间**没有作者写下的对照材料**；本文所有"理论→代码"映射均为语义推定，已逐条标注【推测】的条目请视为待作者确认。
- 本文只覆盖 `ai-treatise.7z` 中的 27 张手稿；`doc/treatise/` 还有若干 JPG 与 `ai-treatise.7z` 外的材料未逐页纳入（见 `IMG_4102–4128` 为本次范围）。


---

## 附：可调用性分层（R11 补充，2026-01-02）

> 关联：`doc/think.txt` 的 “code tree: main/package/class/function/command/action” 与 “I know anywhere, I can find anywhere, I arrive at any time any space”；Object-R1（对象按 name/where/uuid 定位）与 libc-R11（函数按 function name 定位/调用）把“名字—时空—调用”闭环。

```
对象层  name / where / uuid / id              → locate / where_text
组合层  add / family / relation / ex_func / action
调用层  class name (command) → action word     → dispatch_cmd / deal_cmd
        function name (libc/runtime/ex_func/action bridge) → typed call
        动态 name 数据 (libc_call)             → 二次分派
反射层  functions / list / describe / resolve / where_text / libc_functions
```

设计规则（新增）：
1. 任何“可调用物”尽量落入同一个类型化注册表（`ClibcRegistry`），用 flags/签名/策略统一治理，不另造平行 VM；
2. 命名入口分层：class name 保兼容，function name 做运行时 API；动作词优先、函数名 fallback；
3. 默认安全：绑定类功能默认 `unsafe`，动态按名调用拒绝危险内层并限深；反射可发现、策略可解释；
4. 名字即接口：`functions`/`list`/`describe`/`resolve` 与 `where_text` 一样，是“可定位/可解释”的一等能力。
