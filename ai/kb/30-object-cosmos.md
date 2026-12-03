# 30 万物皆 Object：宇宙论推演（活文档）

> **这是什么**：一个持续增长的推演记录。每轮回答一个关于"万物皆 Object"的具体命题：
> 观察（度量）→ 推演（公理）→ 映射（代码）→ 缺口 → 结论（可执行）。
> **不是什么**：不是 `16-object.md`（内核规格）、不是 `22-iwant-thought-system.md`（手稿还原）、
> 不是 `24-package-worldview-map.md`（101 包地图）。这三篇是"事实/还原/分类"；本篇是**逐轮新增的判断**。
> **协议**：`ai/loop/object-cosmos/README.md`；**状态**：`ai/loop/object-cosmos/STATE.json`；**技能**：`ai/skills/iwant-object-cosmos/SKILL.md`。

---

## 轮次索引

| 轮 | 日期 | 命题 | 一句话结论 |
| ---: | --- | --- | --- |
| 001 | 2026-12-01 | 七条公理 + 对"实现所有科学"的证伪 + 游戏引擎映射 | 当前是**名词宇宙（L1）**，不是规律宇宙；万能化先补 Tick/Transform/Relation/Serialize |
| 002 | 2026-12-01 | 关系为什么是死的：Orelation 三重空转 | 关系是 **L1.5 骨架**（有类型有容器，零写入/零读取/零持久）；先补 3 行 ctor + 查询 API + 落库 |
| 003 | 2026-12-01 | 序列化的三重缺口：类型、状态、图 | 表只能存快照：缺类名/类工厂（可寻址仅 62/3117≈2%）、缺 action/坐标/时间三槽、list 与单值树不兼容 |
| 004 | 2026-12-01 | 类工厂：从 62 个实例到可按名构造 | 已实现 create_by_name + 注册宏（3 类，0.1%），object.cpp 编译通过；但被 g_iwant 等 3 个漂移项阻断 |
| 005 | 2026-12-01 | 修 B1 + 注册推广：可构造类 3→10 | 恢复 header-only Ciwant 修掉 B1/B2（3067 include 全命中）；6 个命令包注册；7 个 TU 编译门全绿 |
| 006 | 2026-12-01 | 关系从 L1.5 抬到 L2：读点 + 命令对象 | 新增 relation_of/relation_count；Crelation 成为命令对象（add/list/find/clear/help）；object/relation 编译门 exit 0；反向与持久仍缺 |
| 007 | 2026-12-01 | 反向查询：L2→L3，与名册的边界 | 子树反向查询（relation_source + who）；达到局部 L3；结论：没有实例名册，全库语义只能退化为子树扫描 |
| 008 | 2026-12-01 | 关系落库：先纯函数，再适配器 | relation_insert_sql 纯函数 + sql 动作；**运行时 7/7 PASS**；落库后将由数据库提供全局反向查询，绕开名册缺失 |
| 009 | 2026-12-01 | 表结构 v2：补类型与状态列 | organization 加 class_name/action/payload（迁移脚本）；object_insert_sql 纯函数 **运行时 8/8 PASS**；缺 loader 与 DB 适配 |
| 010 | 2026-12-01 | 最小 JSON writer | 无第三方依赖的纯函数 writer（8 接口），**运行时 10/10 PASS**；格式被测试锁死；parser 留给下一轮 |
| 011 | 2026-12-01 | JSON parser 与往返 | 递归下降解析器 + `dump(parse(x))==x`；**运行时 23/23 PASS**；格式层闭环，对象层（G14/G11）未接 |
| 012 | 2026-12-01 | payload 组装：只写可重建状态 | `object_payload` 纯函数 + `Object::payload()`；**运行时 10/10 PASS**、object.cpp exit 0；payload 只含 coord/time/action |
| 013 | 2026-12-01 | loader：从行回到对象 | 拆分 `payload_parse`（纯，**10/10 PASS**）与 `Object::load_row`（编译 exit 0）；未知类 nullptr、坏 payload 默认值 |
| 014 | 2026-12-01 | 关系行加载：过滤、解析、挂回 | `relation_row.h` 纯过滤 **9/9 PASS**；`attach_rows` 编译 exit 0；缺目标/坏类型计数（R18） |
| 015 | 2026-12-01 | 族谱加载：从兄弟链恢复顺序 | `object_family.h` 顺序重建 **6/6 PASS**（防环/断链）；`Object::load_family` 编译 exit 0 |
| 016 | 2026-12-01 | 数据层闭环：写→读→再写 | 纯数据整链集成 **12/12 PASS**；三类端到端分层明确（数据契约 ✅ / 运行装配 ❌ / DB ❌）；记录一次误覆盖与恢复（R21） |
| 017 | 2026-12-01 | 最小世界：运行态第一次跑通 | 只链接 object.cpp（4 个外部符号打桩），**17/17 PASS**；根自足、重量在世界；新增 build_miniworld.ps1 |
| 018 | 2026-12-01 | 关系运行态：行→挂回→反向→SQL | relation.cpp 进最小世界（**0 新桩**），**26/26 PASS、0 warning**；发现 B4（Object 无虚析构） |
| 019 | 2026-12-01 | 族谱运行态：顺序、挂接与双向登记 | load_family + order_children 运行验证，**34/34 PASS、0 warning**；确认 family/exist_family 双向登记 |
| 020 | 2026-12-01 | B4 审计：潜在还是现行 | 16 处真实 delete 全部经确切类型，**无基类指针删除**；B4 判定潜在，新增 R25 防误用 |
| 021 | 2026-12-01 | 族谱合并链：排序→挂接→再导出 | 合并链 **45/45 PASS、0 warning**；导出再排序与原顺序相等；缺中间节点保持顺序并计数 |
| 022 | 2026-12-01 | 写侧收口：导出→加载→再导出 | `object_export.h` 三导出函数；关系/族谱往返相等，**55/55 PASS、0 warning**；对象行 class_name 待补 |
| 023 | 2026-12-01 | 对象行与族谱全表 | `export_object_sql` + 族谱全表逐项相等，**62/62 PASS、0 warning**；R28 类名不进对象 |
| 024 | 2026-12-01 | 注册面扩张：10→15 | 5 个包加注册（build×2/text/memory/output），全部编译 exit 0；R29 成本在链接闭包 |
| 025 | 2026-12-01 | 里程碑盘点：人口、关节、记忆 | census.ps1 度量：99 包/3,133 类/15 注册（0.48%）；断言动态计数真值 **64**；结论：机制不缺，缺人口（R30） |
| 026 | 2026-12-01 | Ctext 运行化：身份壳与能力壳 | 零链接闭包，**70/70 PASS**；主类只是门面，能力在 worker（R31） |
| 027 | 2026-12-01 | Cbuild 运行化：动作表零成本 | 16 行主类 + 头文件动作表，**74/74 PASS**；动作表是数据不是代码（R32） |
| 028 | 2026-12-01 | Worker 运行化：编译面≠链接面 | build_makefile（include 整张总头）零新增符号，**80/80 PASS**；行为级断言（R33） |
| 029 | 2026-12-01 | 跨包闭包：能力包成本实测 | collect_file→Cfile 拉出 **60 个未定义符号、6 个包**；探针脚本落地（R34） |
| 030 | 2026-12-01 | 引用溯源与勘误：孤岛的边只有四条 | **勘误**：Cstock_db 117 全是自引用；修正口径后真实跨包边仅 file/path/display/my_sql 四条（R35） |
| 031 | 2026-12-01 | 世界连接图：26 包有边、73 孤岛 | dep_graph.js 全量普查：3,146 类、**29 条边**、26 包参与、最大权重 4；file 是唯一港口（R36） |
| 032 | 2026-12-01 | 孤岛抽样：两个口径，一个真孤岛 | 类孤岛 74、include 孤岛 1（deploy）；73 个类孤岛仍有 include 边；依赖分三层（R37） |
| 033 | 2026-12-01 | deploy 自足世界：零依赖因为零行为 | 80 文件/2,080 行/40 类，全部身份壳、0 动作、0 注册；自足≠完整（R38） |
| 034 | 2026-12-01 | 机械化注册：40 个类，一次脚本 | 幂等脚本批量注册 deploy 40 类；15→55（1.75%）；编译 40/40、运行 84/84（R39） |
| 035 | 2026-12-01 | 名词与动词：84% 的类只会说名字 | 3,136 个有实现的类中 **2,631 名词（83.9%）**；动词集中在 keywords/code/math；R40 |
| 036 | 2026-12-01 | 动词可运行：Ccrc 算出了标准向量 | Ccrc 进最小世界，CRC-32/16/8 三条标准向量命中，**90/90 PASS**；R41 |
| 037 | 2026-12-01 | CRC 向量矩阵：15 个变体零偏差 | 15/15 标准向量命中，累计 **18/21** 变体；**105/105 PASS**；R42 无缺陷也要报覆盖矩阵 |
| 038 | 2026-12-01 | CRC 收口与 MD5 验证：SHA 被 file 包污染 | CRC **21/21 全过**、MD5 标准摘要命中，**111/111 PASS**；发现 B6（sha 文件重载依赖 Cfile）；R43 |
| 039 | 2026-12-01 | file 包闭包闭合：60 → 0 | 25 源文件、0 未定义、**115/115 PASS**；真实文件系统断言（is_exist/f_size）；R44 |
| 040 | 2026-12-01 | SHA 收口：math 包三件套可验证 | SHA 224/256/384/512 四条标准摘要全中，**120/120 PASS**；math 成为首个"外部验证"包；R45 |
| 041 | 2026-12-01 | 文件读写往返：返回码之外还要内容相等 | 写→读→比对→删除全链路，**128/128 PASS**；R46 IO 以内容相等验收 |
| 042 | 2026-12-01 | 文件版与内存版：便利重载的交叉验证 | sha256(file)==sha256(memory)、原子写内容相等，**135/135 PASS**；R47 |
| 043 | 2026-12-01 | 对象落盘：数据库之前的最后一公里 | 对象行 + payload 经磁盘往返，load_row 重建全对，**145/145 PASS**；R48 |
| 044 | 2026-12-01 | 图落盘：关系与族谱的行文本 | R/F 行格式 + 解析器，磁盘往返/重建/再导出全等，**156/156 PASS**；抓到解析器字段数 bug；R49 |
| 045 | 2026-12-01 | 世界快照：3 对象 + 边存盘再回来 | O/R/P 快照，重建全部对象/关系/族谱，**167/167 PASS**；R50 恢复顺序：名册→关系→族谱 |
| 046 | 2026-12-01 | 多父族谱与重复 uuid：显式语义 | 多父分组恢复正确、重复 uuid 首个胜出+计数，**177/177 PASS**；R51 |
| 047 | 2026-12-01 | 重复边语义：多重边与树边的分道 | 关系重复保留+计数、族谱去重+计数，**184/184 PASS**；R52 |
| 048 | 2026-12-01 | 世界 SQL 脚本：数据库之前的可执行形态 | 3 条 INSERT、字段正确、往返相等、分号结尾，**192/192 PASS**；R53 |
| 049 | 2026-12-01 | SQL 转义安全：反斜杠是真正的后门 | 修复 @@\@@ 未转义注入风险；**198/198 PASS**、纯测试 7/7+8/8；R54 |
| 050 | 2026-12-01 | 注入语料回归与五十轮回望 | 解码器逆函数验证 12 条注入串 × 2 函数，**38/38 PASS**；里程碑：58 注册（1.85%）、198+123 断言；R55 |
| 051 | 2026-12-01 | keywords 抽样：先跑值层 | Cvalue 零依赖接入，值语义 10 条断言，**208/208 PASS**；解释器分层（R56） |
| 052 | 2026-12-01 | 执行环境：作用域是写穿不是遮蔽 | 5 个引擎文件闭合，执行环境 11 条断言，**219/219 PASS**；R57 set 写穿/declare 遮蔽 |
| 053 | 2026-12-01 | 最小求值：解释器算出了 1+2 | 手工 AST 驱动 eval，8 条表达式断言，**227/227 PASS**；R58 表达式层与语句层分开 |
| 054 | 2026-12-01 | 词表绑定：270 个关键字能按名取到 | make_keyword 返回 Cif/Cwhile/Creturn；未知词降级，**8/8 PASS**；独立词表门禁 284 TU；R59 |
| 055 | 2026-12-01 | 语句层首执行：if 是真的，print 是空壳 | if 真/假分支执行正确、print 为 gap；词表门禁 **18/18 PASS**；词表分类：6 控制流/55 gap（R60） |
| 056 | 2026-12-01 | B7 修复：一行 using 与缓存陷阱 | 7 处 `using` 修遮蔽（path.h 因默认参数二义回退）；271 词分类 JSON；缓存会让警告"消失"（R61-R63） |
| 057 | 2026-12-01 | 干净警告基线：28 条，分四类 | 清整缓存全量重建：**28 warnings**、227/227；分类账本 + 清理顺序（R64） |
| 058 | 2026-12-01 | B4 修复：虚析构一行，delete 警告归零 | `virtual ~Object()`；keyword_node 单 TU 0 warning；227/227、18/18；剩 23 条（R65） |
| 059 | 2026-12-01 | 警告清理：23 → 7，全是遮蔽 | 逻辑括号/sign-compare 全清；227/227；剩 7 条 overloaded-virtual（R66） |
| 060 | 2026-12-01 | 遮蔽清理：7 → 3，最后两条是 API 决策 | 重命名/using/显式实参三手法；剩 2 处零参 display 需决策（R67） |
| 061 | 2026-12-01 | 警告治理：零新增 + 白名单 | 干净基线 **5 行/2 位置**；锚点补字段；warn_gate 白名单门禁 exit 0（R68） |
| 062 | 2026-12-01 | B6 销账：删掉死重载，math 不再依赖 file | 删 4 个文件重载，闭包 4→0；CfileHash 与 Csha 双实现互证；R69 |
| 063 | 2026-12-01 | 解析器：从源码到变量，全链打通 | lexer→parser→keyword_tree→exec，x==3；词表门禁 **25/25**；解释器三件套齐（R70） |
| 064 | 2026-12-01 | 源码级控制流：if/while 全链通过 | 知识文件驱动；if→x==7、while→i==3；词表门禁 **39/39**；G68 缺生产知识文件（R71） |
| 065 | 2026-12-01 | else/嵌套/块作用域：C 语义是真的 | else x==5、嵌套 a==3、while n==3；块作用域确认；词表门禁 **49/49**（R72） |
| 066 | 2026-12-01 | for/break/continue：最小 C 子集成形 | s==6、k==3、c==5、t==4；词表门禁 **59/59**；语言=知识文件+对象组合（R73） |
| 067 | 2026-12-01 | 知识文件产品化：交付物即测试输入 | doc/interpret/ 知识文件+子集文档；门禁加载交付物 **59/59**（R74） |
| 068 | 2026-12-01 | 函数与 return：从表达式到可调用单元 | f()==3、g(2)==3；词表门禁 **67/67**；子集文档同步（R75） |
| 069 | 2026-12-01 | 递归：调用栈能自我嵌套 | fact(5)==120；词表门禁 **74/74**；深度预算未测（R76） |
| 070 | 2026-12-01 | switch / 数组 / 深递归：子集再扩三项 | case2→20、数组和 12、sum(100)=5050；门禁 **83/83**；预算 256/1e6（R77） |
| 071 | 2026-12-01 | 子集收尾与 B9 决策：白名单也是一种债 | 未支持清单进文档；B9 白名单带理由/复核日期；warn_gate 0 新增（R78） |
| 072 | 2026-12-01 | Python 分支：缩进语义可用，但语言开关要显式设 | py if y==2、while i==3；默认语言静默丢块变量；门禁 **93/93**（R79） |
| 073 | 2026-12-01 | 语言自动接线：让树携带语义 | exec_tree 继承树语言；y==2 无需手动；门禁 **95/95**（R80） |
| 074 | 2026-12-01 | 预算超限：一次静默算错的修复（B10） | sum(300) 原 rc=0 少 1035；return 掩盖 error；修复后 rc=1；门禁 **101/101**（R81） |
| 075 | 2026-12-01 | 错误传播审计：四条坏输入，四种构造 | if/while/switch/binary 均传播；raise 解析缺口 G83；门禁 **105/105**（R82） |
| 076 | 2026-12-01 | raise：从解析缺口到"错误只标记不上报"（B11） | raise 共用 Throw；Cthrow 改为 keyword_exec_raise；门禁 **111/111**（R83） |
| 077 | 2026-12-01 | 错误上报审计：270 个文件，0 处旁路 | error 唯一置位点；error_gate 静态门禁 0 命中；111 条不变（R84） |
| 078 | 2026-12-01 | 全量回归：四道门禁与能力矩阵 | 227/111/0new/0旁路 全绿；能力矩阵进 doc/interpret/02（R85） |
| 079 | 2026-12-01 | 统计刷新：210 与 227 的口径之争 | 99/3133/58 无漂移；静态 210 vs 运行时 227（循环）；口径表进文档（R86） |
| 080 | 2026-12-01 | 多参数函数：顺序也会说话 | add(2,3)=5、sum3=6、sub(9,4)=5、sub(4,9)=-5；门禁 **120/120**（R87） |
| 081 | 2026-12-01 | 跨包回归：改共享解析器，跑消费者的门禁 | code 包 build ok、smoke **587/587**；共享代码要跑消费者（R88） |
| 082 | 2026-12-01 | 默认参数：从语法到填参的三处改动 | inc(1)=3、inc(1,10)=11；词表 **129/129**；code **590/590**；并发构建假失败（R89） |
| 083 | 2026-12-01 | 指针只有"名字"，assert 才真能跑 | 指针仅类型文本；assert 双形态可用；词表 **139/139**、code **590/590**（R90） |

---

## Round 001 · 七条公理、一次证伪与游戏引擎映射

### 1.1 观察：先把"宇宙"数清楚

| 指标 | 数值 | 来源 |
| --- | ---: | --- |
| 包（存在域） | 101 | `src/` 目录数 |
| 类（名词） | 3,117 | `05-modules.md` 实测 |
| 全局注册对象（"活着的"） | 62 | `src/global/g_code.i` |
| 有动作表的命令对象 | **8 个包**（build/code/file/cmos/interpret/main/my_sql/stock） | `*_action.i` 实测 |
| 实现 `deal_cmd` 的派生类 | 7 个（class/code/file/cmos/main/my_sql/stock） | grep `::deal_cmd` 实测 |
| 有 `*_g_code.i` 的包 | 7（cstdio/cstdlib/ctime/ctype/math/message/operator） | 同上 |
| 词条型类（只有 name/alias） | 约 1,396 / 1,475 | `22` 与 `24` 的统计 |

本轮新测的包级类数（节选）：

```
instruction 951   keywords 263   sql 185   security 181   satellite 168
car 163           code 102       ocean 96  sensor 87      operator 77
math 67           message 59     radar 58  spaceport 57   home 54
cstdio 50         earth 50       cstdlib 37  ctype 33      hardware 28
life 27           airplane 24    money 22  warship 22     rocket 19
mars 16           algorithm 13   text 10   tree 5         time 5
file 8            object 16      class 1   main 1         path 1
```

**行为抽样**（判定"有没有运算"）：随机取 5 个域包各 1 个类，全部 32 行、无分支无循环：

| 文件 | 行数 | 是否含运算 |
| --- | ---: | --- |
| `sensor/sensor_temperature.cpp` | 32 | 否 |
| `satellite/satellite_power.cpp` | 32 | 否 |
| `life/life_birth.cpp` | 32 | 否 |
| `mars/mars_weather.cpp` | 32 | 否 |
| `car/car_engine.cpp` | 32 | 否 |

**引擎原语探测**（本轮新增测量）：

| 原语 | 命中文件数 | 说明 |
| --- | ---: | --- |
| scene | 0 | 无场景概念 |
| render / draw / canvas | 0 | 无渲染 |
| collision | 0 | 无碰撞 |
| physics 包 | 不存在 | 无物理包 |
| camera | 10 | 全是域名词（car_camera、satellite_camera…），无投影 |
| audio / sound / music | 26 | 多为域名词（car_audio）与空钩子 |
| timer / tick / clock | 12 | `time` 包与 `timer`/`clock` 词条，无统一帧循环 |

**结构原语抽查**：`tree/tree_node.cpp` 的 `traversal` 只遍历一层子节点、不递归、且 `node_count` 恒为 0（函数返回 0）——"树"有形状，没有遍历。

---

### 1.2 推演：从"万物皆 Object"推出七条公理

| # | 公理 | 内容 | 代码证据 |
| --- | --- | --- | --- |
| A1 | **同一性** | 存在即有身份；一名多址 | `object.cpp:89-103`（id 自增、uuid、name/alias）；`object.cpp:268-293`（isMe 按 name/alias/id 匹配） |
| A2 | **时空性** | 存在即占据时间与空间 | `object.h:132-152`（Otime 三槽、Orange 三值）；`object.h:172`（Osetting 三重继承） |
| A3 | **组成性** | 整体由部分构成，且双向登记 | `object.cpp:216-233`（addMe → family / exist_family） |
| A4 | **作用性** | 行为 = 条件系统下的动作选择 | `action_type.h:7-23`（15 种关系）；`object.cpp:1470-1504`（deal_cmd 六步） |
| A5 | **记忆性** | 对象记得"我拥有谁、我在谁那里、我走过哪" | `object.cpp:302-334`（my_mem/exist_list）；`object.h:230`（obj_track 按时间记录） |
| A6 | **生成性** | 物由词生成，程序能生成自己 | `object.cpp:1392`（create 虚函数）；`class.cpp:40-49`（模板替换）；`temp_def.h:7-10` |
| A7 | **全联性** | 宇宙是一张可枚举的名单 | `global/g_code.i`（62 个 g_ 实例）；`global/g_code_func.i`（add_objects 全挂载） |

**推演链**：A1 给"谁是它"，A2 给"它在何时何地"，A3 给"它属于谁"，A4 给"它能做什么"，
A5 给"它记得什么"，A6 给"它从哪来"，A7 给"它在宇宙中的编号"。
——这七条合起来正好是 `Osetting` 的字段集合。**代码不是对哲学的比喻，而是哲学的直接编码。**

与 `22` 的手稿 30 条对应：A1↔15/22，A2↔17/28，A3↔1/10/30，A4↔4/12/14/26，A5↔21/28，A6↔3/20，A7↔16。

---

### 1.3 证伪：它"实现了所有科学"吗？

**判据**（本轮提出，写入技能库）：一个域"被实现"需同时满足
1. **名词**：有稳定的类；
2. **关系**：类之间有可写的关系（不是只挂在 family 上）；
3. **运算**：有真正的算法（分支/循环/数值）；
4. **闭环**：能自我验证（测试、反馈、误差修正）。

| 域 | 名词 | 关系 | 运算 | 闭环 | 定级 | 证据 |
| --- | --- | --- | --- | --- | --- | --- |
| 数学 | ✅ 67 类 | ⚠️ | ✅ crc/md5/sha 有实现 | ⚠️ 有测试 main | **L3** | `math/crc.cpp`、`math/md5.cpp`、`math/sha.cpp` |
| 算法/文本 | ✅ 13+10 类 | ⚠️ | ✅ KMP/replace/insert/diff | ⚠️ | **L3** | `algorithm/search.cpp`、`text/text_line.cpp` |
| 文件系统 | ✅ 8 类 72 动作 | ✅ | ✅ 读写/比较/差异 | ✅ 有 gate | **L4（局部）** | `file/`（见 `21-file-class-playbook.md`） |
| 语言（C/SQL/指令） | ✅ 951+263+185+77 | ❌ | ❌ 无解析 | ❌ | **L2** | 词条类；生成器只能"造类" |
| 物理 | ⚠️ 无 physics 包 | ❌ | ❌ | ❌ | **L1** | `object/move.h:48,60`（go() 返回 -1） |
| 天文/地球/海洋 | ✅ 168+50+96 | ❌ | ❌ | ❌ | **L1** | 抽样 32 行无逻辑 |
| 生物/生命 | ✅ 27 | ❌ | ❌ | ❌ | **L1** | `life/life_birth.cpp` |
| 医学/传感 | ✅ 87 | ❌ | ❌ | ❌ | **L1** | `sensor/sensor_temperature.cpp` |
| 工程/硬件 | ✅ 28+38+40 | ❌ | ❌ | ❌ | **L1** | 词条 |
| 社会/经济 | ✅ 22+2+2 | ❌ | ❌ | ❌ | **L1** | money/organization/company |
| 自然语言文化 | ⚠️ dictionary 空壳 | ❌ | ❌ | ❌ | **L0** | `dictionary/` |
| 游戏 | ❌ | ❌ | ❌ | ❌ | **L0** | scene/render/collision = 0 |

**结论（可证伪）**：
> 本库目前实现的是**"存在的名词学"（ontology of names）**，不是"科学"。
> 它把"实体"这一维做到了 3,117 个，把"规律"这一维留在了动作表之外。

这不是否定构思。用公式表达：

```
万能 = 名词 × 关系 × 运算 × 闭环
当前：名词 ≈ 满分，关系 ≈ 骨架，运算 ≈ 局部（math/algorithm/text/file），闭环 ≈ 仅 file
```

作者选的是"先铺满名词，再逐域加规律"的路线；本轮的贡献是把**完成度**量化，避免把"命名"误当"实现"。

---

### 1.4 游戏引擎：12 个子系统的映射

| 子系统 | 本库对应 | 现状 | 最小补法 |
| --- | --- | --- | --- |
| 场景图 | `family / exist_family` | 有结构，无遍历（tree_node 只走一层） | 修 `Ctree` 递归 + 变换矩阵 |
| 时钟/帧循环 | `Otime` + `delay_clock` | 有三槽，无 tick/frame/delta；delay 是忙等 | 新增 `tick(dt)` 与调度器 |
| 物理 | `Omove / Cvelocity` | 字段齐（velocity/acceleration/angle），`go()` 返回 -1 | 实现积分与碰撞 |
| 碰撞 | 无 | 0 | 新增 `Ccollider` + AABB |
| 渲染 | `display`（文本/十六进制） | 无图元 | 新增 `Crender` 接口，后端另接 |
| 相机 | car_camera 等名词 | 无投影 | 变换矩阵 + 视锥 |
| 资源 | uuid + `file` | 有 id 与读文件，无资产管理 | 资源表 + 引用计数 |
| 输入 | `input`（eye/nose/mouth） | 感官槽，无事件队列 | 事件队列 + 映射 |
| 音频 | `audio()` 钩子 | 空 | 接口先行 |
| 脚本 | `code/class` 生成器 | 可当 DSL 雏形 | 生成"世界定义"而非类 |
| 网络 | `socket/http` | 封装有，同步无 | 帧同步协议 |
| 序列化 | 无 | 缺口 | Object ↔ organization 表 |

**结论**：用本库直接做游戏引擎，缺的不是名词而是**运算与调度**；
但它有别的引擎没有的东西——**万物同根 + 自我生成**。因此正确定位是：
**规则层 / 世界定义 DSL**（iwant），表现层交给成熟引擎（Unity/Godot/自研渲染器）。

---

### 1.5 万能化的四个横切能力（本轮结论）

| # | 能力 | 为什么是横切 | 最小落点 |
| --- | --- | --- | --- |
| T1 | **Tick** 时间推进 | 没有 tick，一切"过程"都无法发生；Otime 只有静态三槽 | `Object::tick(double dt)` 虚函数 + `Cworld::step(dt)` 遍历 family |
| T2 | **Transform** 空间变换 | Orange/Ocoord 只有量，无父子传播与矩阵 | `Ocoord` 扩展 4x4；`Object::transform()` 从父到子传播 |
| T3 | **Relation** 可写关系 | `Orelation` 只有结构，全库无写入点（22 号文档已指出） | 修 `add_relation`（当前 ObjectRelation 未初始化）+ 关系落 organization 表 |
| T4 | **Serialize** 状态持久化 | 没有序列化，宇宙只能是"进程内"的 | Object ↔ `organization` 行（uuid/parents/firstchild/nextsibling 已有 schema） |

四者顺序：**T3 → T4 → T1 → T2**（先有关系与持久化，"世界"才存得住；再谈推进与空间）。

---

### 1.6 本轮新增规则（已同步到技能库）

| 规则 | 内容 |
| --- | --- |
| R1 | 断言必须落到 `path:line`，否则标"需实测" |
| R2 | 评价一个域用四级成熟度（命名/关系/运算/闭环），不看包数量 |
| R3 | 只有名词称"已命名"，有运算称"已实现"，能自证称"已闭环" |
| R4 | 游戏引擎类需求先分"规则层/表现层"，本库只适合规则层 |
| R5 | 每轮只推一个横切命题 |

---

### 1.7 证据清单

```
src/object/object.h:132-152     Otime / Orange
src/object/object.h:172         Osetting : Ouuid, Otime, Orange
src/object/object.h:230         obj_track
src/object/object.cpp:89-103    Object 构造：id/uuid/name/alias
src/object/object.cpp:216-233   addMe / add_global_objects
src/object/object.cpp:268-293   isMe
src/object/object.cpp:302-334   my_mem / exist_list
src/object/object.cpp:1392      create()
src/object/object.cpp:1470-1504 deal_cmd 六步
src/object/move.h:48,60         go() 返回 -1
src/action/action_type.h:7-23   15 种关系
src/class/class.cpp:40-49       模板替换
src/template/temp_def.h:7-10    CLASS_H_TEMP / CLASS_CPP_TEMP
src/global/g_code.i             62 个全局对象
src/tree/tree_node.cpp          traversal 只走一层且返回 0
src/sensor/sensor_temperature.cpp   32 行无逻辑
src/satellite/satellite_power.cpp   32 行无逻辑
src/life/life_birth.cpp             32 行无逻辑
src/mars/mars_weather.cpp           32 行无逻辑
src/car/car_engine.cpp              32 行无逻辑
```

---

### 1.8 下一轮候选（写入 STATE.next_focus）

1. **T3 Relation**：`Orelation` 的结构是什么？为什么全库没有写入点？最小补法是什么？（优先）
2. **T4 Serialize**：`organization` 表与 `Object` 的字段映射表，缺哪些列？
3. **T1 Tick**：`delay_clock` 的忙等能否改成帧调度？
4. **A3 组成**：family 是扁平列表，"树"如何从 family 推导？

---

## Round 002 · 关系为什么是死的：Orelation 的三重空转

> 日期：2026-12-01 ｜ 命题：`Orelation` 有结构却没有写入点，为什么？最小补法是什么？
> 承接：Round 001 的 T3；对应公理 A3（组成）与 A5（记忆）之间的空档。

### 2.1 观察（本轮实测）

| 指标 | 数值 | 证据 |
| --- | ---: | --- |
| relation 包文件 | 3 | `relation.h` / `relation.cpp` / `relation_class.h` |
| relation 包类 | 1（`Crelation`） | `relation_class.h:7` |
| relation 包动作表 | 0 | 无 `relation_action.i` |
| `deal_cmd` | 0 | 全包 grep 无 |
| `Orelation` 字段 | 2（type / parameter） | `relation.h:48-52` |
| `RelationType` 取值 | 7（none + 6） | `relation.h:6-14` |
| `HumanRelation` | 9 | `relation.h:16-27` |
| `MathRelation` | 3 | `relation.h:29-34` |
| `CodeRelation` | 5 | `relation.h:36-43` |
| `add_relation` 定义 | 1 | `object.cpp:181-194` |
| `add_relation` 调用点 | **0** | 全库 grep 只有声明与定义 |
| `l_relation` 使用 | 4 处，全在 add/clear | `object.h:237`、`object.cpp:186,202,204,211` |
| `ObjectRelation` 构造函数 | **无** | `object.h:154-160` |
| 数据库关系列 | `relationship varchar(45)` | `organization.sql:49` |

**关键代码 1**：`ObjectRelation` 只有两个指针，且没有构造函数：

```cpp
class ObjectRelation
{
public:
	void * obj;          // 目标对象
	Orelation * relation;// 关系（类型 + 参数）
};
```

**关键代码 2**：`add_relation` 分配了它，却从未给两个字段赋值：

```cpp
ObjectRelation * obj_r = new ObjectRelation();
this->l_relation.push_back(obj_r);
// 入参 o 与 r 校验了，却没有 obj_r->obj = o; obj_r->relation = r;
```

（`object.cpp:181-194`）

### 2.2 推演：family 与 relation 是两种"存在方式"

- **A3 组成**：整体—部分，默认双向（`addMe` 同时写 `family` 与 `exist_family`，`object.cpp:216-233`）。回答"谁由谁构成"。
- **relation**：有向关联，带类型（时间/人际/逻辑/数学/代码/位置），回答"谁与谁有何关系"。
- 代码现状：relation 复用了 Object 的容器思路（`l_relation`），但只做了"容器"，没做"语义"：
  - 无类型校验：`RelationType` 从未被读取；
  - 无反向索引：A→B 无法反查 B→A；
  - 无查询 API：只有 add / clear；
  - 无持久化：数据库有列，代码无映射。

因此 relation 不是"实现了但没用"，而是"**声明了、装了容器、却没有任何一条通路**"——这在成熟度上比 L1（只命名）多一点，比 L2（可写关系）少一点。

### 2.3 证伪：三重空转

| 层 | 声称 | 实际 | 证据 |
| --- | --- | --- | --- |
| 类型层 | 6 类关系 + 17 个子类型（9+3+5） | 定义后无人读取 | `relation.h:6-43` |
| 存储层 | `l_relation` 保存关系 | 只 new/delete，字段不写 | `object.cpp:181-214` |
| 访问层 | `add_relation` / `clear_relation` | **0 个调用点** | 全库 grep |
| 持久层 | `organization.relationship` | 无代码映射 | `organization.sql:49` |
| 生命周期 | `Orelation` 由谁持有 | 只存裸指针，栈对象会悬空 | `add_relation` 不接管 |

**定级：L1.5（骨架级）**——有类型、有槽位，但没有可用的写 / 读 / 持久通路。
这也是本轮新增规则 R6 的理由：把"有骨架无通路"单列一级，避免与 L2 混淆。

### 2.4 缺口与最小补法

| # | 缺口 | 现状 | 最小补法 | 规模 |
| --- | --- | --- | --- | --- |
| G1 | 写点坏 | `ObjectRelation` 未初始化 | 加构造函数；`add_relation` 里赋值 obj/relation | 3 行 |
| G2 | 无查询 | 只有 add/clear | 加 `Orelation *relation_of(Object *o, RelationType t)` | 约 15 行 |
| G3 | 无反向 | 单向链表 | 目标侧 `l_reverse_relation`，或查询时扫全库 | 约 10 行 |
| G4 | 无持久 | 数据库列闲置 | 一行 = (uuid, relationship=类型名, value_uuid=目标 uuid) | 依赖 T4 |
| G5 | 所有权不明 | 只存裸指针 | 约定"关系由调用方持有"或 clone 一份 | 设计决定 |

**把 `Crelation` 命令化的最小方案**（与 file/code 同一协议）：

```cpp
enum class RelationAtcion { none = 0, add = BIT0, list = BIT1, find = BIT2, clear = BIT3, help = BIT4 };
// relation add <target> <type>   argv[2]=目标名, argv[3]=RelationType 名
// relation list                打印 uuid / 类型 / 目标
// relation find <type>         按类型过滤
```

### 2.5 结论（可执行）

1. **先修写点**：给 `ObjectRelation` 加 ctor，`add_relation` 里 `p->obj = o; p->relation = r;`——3 行，救活唯一入口。
2. **再加读点**：`relation_of()` 作为 A5（记忆）的查询接口；没有读点的写入等于没写。
3. **关系落库**：`organization` 一行表达一条关系（`uuid + relationship + value_uuid`），与 Round 003 的 T4 一并做。

### 2.6 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R6 | 新增 **L1.5 骨架级**：有类型/有容器，但无写、无读、无持久 → 不算 L2 |

### 2.7 证据清单

```
src/relation/relation.h:6-14        RelationType（6 类 + none）
src/relation/relation.h:16-43       HumanRelation 9 / MathRelation 3 / CodeRelation 5
src/relation/relation.h:45-57       Orelation（ctor + set）
src/relation/relation_class.h:7     Crelation（空壳）
src/object/object.h:154-160         ObjectRelation（无 ctor）
src/object/object.h:237             l_relation
src/object/object.h:253             add_relation 声明
src/object/object.cpp:181-194       add_relation 定义（未赋值）
src/object/object.cpp:196-214       clear_relation
src/object/object.cpp:216-233       addMe（对照：双向登记）
database/organization.sql:49        relationship 列
```

### 2.8 下一轮

**T4 Serialize**：`Object` ↔ `organization` 的字段映射表缺哪些列？
（uuid / parents / firstchild / nextsibling / relationship 已存在，缺"对象值 → 列值"的类型映射与写入时机。）

---

## Round 003 · 序列化的三重缺口：类型、状态、图

> 日期：2026-12-01 ｜ 命题：Object ↔ organization 表的映射缺哪些列？缺的只是列吗？
> 承接：Round 001 的 T4；Round 002 的 G4（关系落库）。

### 3.1 观察（本轮实测）

| 指标 | 数值 | 证据 |
| --- | ---: | --- |
| organization 表列数 | 23 | `organization.sql:27-53` |
| Osetting 自身字段 | 59 | `object.h:175-243` |
| 含继承的总字段（uuid/时间/空间） | 约 72 | `object.h:172-243` |
| 全局可寻址对象 | 62 | `global/g_code.i` |
| 全库类数 | 3,117 | `05-modules.md` |
| 可寻址比例 | **约 2.0%** | 62 / 3117 |
| 类工厂（名字→新对象） | **不存在** | 全库 grep 无 create_by_name / factory |

表结构（23 列）：
`idorganization, uuid, node, type, parents, child, firstchild, nextsibling, name, value_type, value_uuid, value_url, value, result, feedback, time, status, priority, author, location, remark, relationship`

### 3.2 推演：序列化 = 类型 + 状态 + 图

按七公理拆解"把对象存进表"到底要存什么：

| 层 | 对应公理 | 要存的内容 | 表里有没有 |
| --- | --- | --- | --- |
| **类型** | A1（同一性）+ A6（生成性） | 重建时需要知道 `new C<pkg>` 哪个类 | ❌ 没有 `class_name`；`type` 是 root/leaf（树角色） |
| **状态** | A2（时空）+ A5（记忆） | 时间三槽、空间三值、action、value/status、坐标 | ⚠️ 只有 `time` 单值、`value` 200 字符、`location` 45 字符；无 action / 无三槽 / 无 xyz |
| **图** | A3（组成）+ A7（全联） | family（子列表）、parents（多父）、relation（有向多值） | ⚠️ `firstchild/nextsibling` 只能表示**有序单父树**；`parents` 单值；`relationship` 单值 |

**关键判断**：缺的不是几列，而是**三条通路各缺一环**——

1. **类型环**：没有"类名→实例"的工厂。表里也没有类名列。即使把数据全存进去，也 `new` 不出对象。
2. **状态环**：`action`（64 位运行态）、`coord`（x/y/z）、`Otime` 的 start/end 在表里无位置；`status` 是 `Udata`（联合体），列却是 `varchar(45)`，没有类型标签就无法还原。
3. **图环**：内存里 `family` 是 `std::list<void*>`（无序、可多父），表里是 `firstchild/nextsibling`（有序、单父）。**结构模型不一致**，不是加列能解决的。

### 3.3 证伪：10 个关键映射的实际状态

| # | Object | organization | 结论 |
| --- | --- | --- | --- |
| 1 | `uuid` | `uuid varchar(45)` | ✅ 唯一严格匹配 |
| 2 | `name`（C+文件名） | `name varchar(45)` | ⚠️ 长度可能截断，且 name 含实例后缀 |
| 3 | `id`（进程内自增） | `idorganization int AI` | ❌ 重启归零，不能做主键；主键应只用 uuid |
| 4 | `priority`（long long） | `priority int(11)` | ⚠️ 范围收窄 |
| 5 | `status`（Udata） | `status varchar(45)` | ❌ 联合体无类型标签，无法还原 |
| 6 | `value`（int） | `value varchar(200)` | ⚠️ 类型倒置 |
| 7 | `coord{x,y,z}`（double×3） | `location varchar(45)` | ❌ 三维坐标塞进 45 字符字符串 |
| 8 | `Otime.start/at/end` | `time datetime` | ❌ 三槽只存一个 |
| 9 | `action`（ACTION_T 64 位） | 无 | ❌ 运行态无法恢复 |
| 10 | `family`（list） / `l_relation` | `firstchild/nextsibling` / `relationship` | ⚠️ 列表→单值；多关系丢失 |

**结论**：严格可用 1 列（uuid），语义可近似约 6 列，**其余 60 余个字段没有落点**；更严重的是缺少
"类名"与"类工厂"这一对，导致**表只能存快照，不能重建世界**。

### 3.4 缺口与最小补法

| # | 缺口 | 现状 | 最小补法 | 依赖 |
| --- | --- | --- | --- | --- |
| S1 | 无类工厂 | 名字→实例不存在；可寻址仅 62/3117（2%） | 在 Object 加 `create_by_name(name)`：查注册表 → 首次出现时 `new`；配合 `Caction::register_table` 的模式建 `class_registry` | 需先做"类注册"（子集即可起步） |
| S2 | 无类型列 | `type` 是 root/leaf | 加 `class_name varchar(64)`；或复用 `value_type` 存类名 | 改表 |
| S3 | 状态列不足 | 无 action / 无 xyz / 无三槽 | 加 `action bigint unsigned`、`coord_x/y/z double`、`time_start/time_end datetime`；或加 `payload json` 兜底 | 改表 |
| S4 | 图模型不一致 | list → 单值树 | 子节点顺序：用 `nextsibling` 遍历顺序 = list 顺序；多父：加 `parent_uuid` 行（一对多行）而非单列 | 改表 + 写入器 |
| S5 | 无写入器 | `Cmy_sql` 只有通用 execute | 新增 `Cobject_db`（worker）：`save(Object*) / load(uuid) / save_tree` | 依赖 S1-S4 |

**建议优先级**：先做 **S1 类工厂**（不改表，能立刻把"重建"从 0 变成 2%），再做 S2/S3（改表），最后 S4/S5。
S1 的验证很简单：`Object *o = Object::create_by_name("Ccar");` 能否拿到一个可用实例。

### 3.5 结论（可执行）

1. **先建类工厂**：`create_by_name` + 注册表；把 `g_code.i` 的 62 个对象作为第一批可反序列化类型（2% 起步，可测）。
2. **表加三列**：`class_name`、`action`、`payload json`（xyz/时间三槽/长文本先放 payload，避免频繁改表）。
3. **图用行表达**：一条关系/一条父子各存一行（uuid + parents + relationship + nextsibling），不要试图在单行里装下列表。

### 3.6 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R7 | 序列化 = **类型 + 状态 + 图**；缺任一项只能存快照，不能重建世界 |

### 3.7 证据清单

```
database/organization.sql:27-53      23 列（含 uuid/name/value/status/priority/firstchild/nextsibling/relationship）
src/object/object.h:172-243          Osetting 字段（59 个）
src/object/object.h:222-223          family / exist_family（std::list<void*>）
src/object/object.h:237              l_relation
src/object/object.h:200              Ocoord
src/object/object.h:132-152          Otime / Orange
src/global/g_code.i                  62 个全局对象
src/my_sql/my_sql.h                  Cmy_sql：只有通用 query/execute，无对象映射
```

### 3.8 下一轮

**T1 Tick**：`delay_clock`（`object.cpp:841`）是忙等；在没有 tick 的情况下，
"序列化出来的世界"仍然是静态的——下一步讨论时间推进，或先做 S1 类工厂的最小实现。

---

## Round 004 · 类工厂：把"可寻址"从 62 个实例变成"可按名构造"

> 日期：2026-12-01 ｜ 命题：S1 类工厂能否落地？落地后"世界可重建"的比例是多少？
> 本轮开始**同时产出代码**：不只推演，还实现了 S1 骨架与 G1 关系写入修复。

### 4.1 观察（实现 + 编译门）

**代码改动（3 个文件 + 1 个宏）**

| 文件 | 改动 | 目的 |
| --- | --- | --- |
| `src/object/object.h` | `ObjectRelation` 增加构造函数；`Object` 增加 `ObjectCreate`/`register_class`/`create_by_name`/`class_count` | 修 G1 写点；开工厂入口 |
| `src/object/object.cpp` | `add_relation` 实际赋值 `obj/relation`；实现工厂（函数内静态 map）；`REGISTER_OBJECT_CLASS(Cobject)` | 打通写点；注册第一个类 |
| `src/object/object_def.h` | `REGISTER_OBJECT_CLASS(cls)` 宏 | 一行注册（opt-in） |
| `src/relation/relation.cpp` | `REGISTER_OBJECT_CLASS(Crelation)` | 关系对象可按名构造 |
| `src/action/action.cpp` | `REGISTER_OBJECT_CLASS(Caction)` | 动作对象可按名构造 |

**编译门结果（zig clang 0.17.1，-Wall -Wextra，WINDOWS 目标）**

| 检查 | 命令 | 结果 |
| --- | --- | --- |
| API 探针 | 编译 `ai/object-factory/factory_probe.cpp`（真实 object.h + uuid 桩） | **exit 0，0 warning** |
| 真实实现 | 编译 `src/object/object.cpp -c` | **exit 0**（使用 3 个测试桩，见下） |
| 运行时 | 链接并执行 | **未做**（object.cpp 依赖整个对象世界）→ 需实测 |

三个测试桩（仅用于验证，不改仓库）：
1. `stub/mysql.h`：完整 `MYSQL` 结构体（否则 `my_sql.h` 字段类型不完整）；
2. `stub/all/all_h_include.h`：把 3,072 行里的反斜杠换成斜杠，并剔除 1 条失效项；
3. `stub/global/g_code.i` / `g_code_func.i`：剔除 `g_iwant` 一行。

**编译过程中暴露的三个阻断项（新发现）**

| # | 阻断 | 证据 | 影响 |
| --- | --- | --- | --- |
| B1 | `src/iwant/` 为空，但注册表仍声明 `Ciwant g_iwant ;` | `global/g_code.i:31`；目录 0 文件 | **object.cpp 无法直接编译** |
| B2 | 总头引用不存在的 `iwant/iwant.h` | `all/all_h_include.h` 第 1,529 行；3,067 条中 1 条失效 | 总头编译失败（P2 之外的第二个问题） |
| B3 | `path.h:22` 在非 UNICODE 构建下与第 18 行重复（`DIR_T` = `char`） | `path/path.h:18,22` | 非 UNICODE 工具链编译失败 |

### 4.2 推演：工厂是 A6 的反向操作

- A6（生成性）：**类 → 文本**（`CLASS_H_TEMP` + `[tag]`）。
- 工厂：**名 → 类 → 实例**（`create_by_name("Cfile")`）。
- 二者合起来才是闭环：能生成，也能重建。缺工厂时，62 个全局对象只是"活着的东西"，不是"可复制的东西"。
- 工厂不改变生命周期与所有权：它只提供"构造入口"，不接管对象；销毁仍由调用方负责（这也是为什么探针里不 `delete`：Object 析构非虚，见 13-defects S1-1）。

### 4.3 证伪：能力增长了多少？

| 能力 | 本轮之前 | 本轮之后 | 证据 |
| --- | --- | --- | --- |
| 按名构造 | 不存在 | 3 个类（Cobject/Crelation/Caction） | `REGISTER_OBJECT_CLASS` |
| 可寻址对象 | 62 个实例 | 62 + 3 个构造器 | `class_count()` |
| 反序列化重建 | 0 | 3 / 3,117 ≈ **0.1%** | 同上 |
| 关系写入 | 存野指针 | 存真实 obj/relation | `object.cpp` add_relation |

**结论**：骨架已通，覆盖仍 <1%。工厂的价值不在数字，而在于它把"重建"从**不可能**变成**可扩展**。

### 4.4 缺口

| # | 缺口 | 最小补法 |
| --- | --- | --- |
| B1 | 构建被 g_iwant 阻断 | 删除 `g_code.i:31` 与 `g_code_func.i` 对应行（或恢复 src/iwant） |
| C1 | 注册覆盖太小 | 给 8 个命令包（file/class/main/code/my_sql/stock/cmos/interpret）各加一行宏 |
| C2 | 无读点 | `relation_of()` 仍未实现（Round 002 G2） |
| C3 | 无运行时验证 | 需要一个可链接的最小世界：给 `object.cpp` 提供 `g_code` 桩，或把工厂移到独立 TU |

### 4.5 结论（可执行）

1. **先修 B1**：删两条 `g_iwant` 引用——否则 object 包在当前 HEAD 上不可编译，工厂无法进入任何构建。
2. **推广注册**：8 个命令包各加 `REGISTER_OBJECT_CLASS`（每行一行，零侵入）。
3. **再做读点**：`relation_of()` + `Crelation` 命令化（Round 002 的 G2/G3）。

### 4.6 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R8 | **生成物会先于逻辑阻断构建**：每轮动手前先跑一次最小编译门；失败先判是"源码错"还是"生成物漂移" |

### 4.7 证据清单

```
src/object/object.h:154-161      ObjectRelation + 构造函数
src/object/object.h:272-280      工厂 API
src/object/object_def.h           REGISTER_OBJECT_CLASS
src/object/object.cpp:181-194     add_relation（已赋值）
src/object/object.cpp             class_map/register_class/create_by_name/class_count
src/relation/relation.cpp         REGISTER_OBJECT_CLASS(Crelation)
src/action/action.cpp             REGISTER_OBJECT_CLASS(Caction)
src/global/g_code.i:31            Ciwant g_iwant（B1）
src/all/all_h_include.h:1529      iwant/iwant.h（B2）
src/path/path.h:18,22             非 UNICODE 重复声明（B3）
ai/object-factory/factory_probe.cpp   编译门探针（exit 0）
ai/object-factory/stub/           仅用于验证的桩（mysql/all_h_include/g_code）
```

### 4.8 下一轮

**B1 清障 + C1 推广注册**：先让 object 包能正常编译，再把工厂覆盖到 8 个命令包；
随后回到 C2（`relation_of` 读点）。

---

## Round 005 · 修 B1 + 注册推广：可构造类从 3 到 10

> 日期：2026-12-01 ｜ 命题：B1（g_iwant 悬空）怎么修？工厂能否覆盖全部命令包？
> 本轮结论：恢复"被引用的最小实现"比修改生成物更安全；注册可线性扩展，已验证 7 个 TU 编译通过。

### 5.1 观察

**B1 溯源**

| 事实 | 证据 |
| --- | --- |
| 删除提交 | `ed36e4f1 "1.delete src/iwant bin file ."` |
| HEAD 中 src/iwant 为空 | `git ls-tree HEAD src/iwant` 无输出 |
| 但注册表仍引用 | `global/g_code.i:31  Ciwant  g_iwant ;` |
| 总头仍引用 | `all/all_h_include.h` 第 1,529 行 `iwant/iwant.h` |

**修复**：新增 `src/iwant/iwant.h`，**纯头文件**（inline 构造/析构/`my_init`/`who`），不新增翻译单元、不改任何工程文件。
同时在 `object.cpp` 注册 `Ciwant`。

**修复后门禁**

| 检查 | 结果 |
| --- | --- |
| `all_h_include.h` 引用命中率 | 3,067 / 3,067（**missing=0**，B2 消除） |
| `object.cpp`（真实 g_code.i，无覆盖桩） | **exit 0** |
| `class.cpp`（含注册宏） | exit 0 |
| `main.cpp` | exit 0 |
| `code.cpp` | exit 0 |
| `my_sql.cpp` | exit 0（补桩后） |
| `stock_db.cpp` | exit 0（补桩后） |
| `cmos.cpp` | exit 0 |

（编译器：zig clang 0.17.1，`-std=c++11 -Wall -Wextra -Wno-unused-parameter`，目标 Windows + `-DUNICODE`）

**C1 注册推广**：6 个命令包各加一行 `REGISTER_OBJECT_CLASS`：
`Cclass` / `Cmain` / `Ccode` / `Cmy_sql` / `Cstock_db` / `Ccmos`。

**本轮跳过**：
- `file`：其验证构建（`ai/file-class/validation/build.ps1`）用 **stub object.h** 编译 `file.cpp`，stub 里没有该宏，直接加会破坏既有 gate；
- `interpret`：有 `interpret_action.i` 但**没有 interpret.cpp**，类定义位置待查。

### 5.2 推演：A6 现在才是双向的

| 方向 | 机制 | 状态 |
| --- | --- | --- |
| 类 → 文本 | `CLASS_H_TEMP` + `[tag]` 替换 | Round 001 已确认 |
| 名 → 类 → 实例 | `REGISTER_OBJECT_CLASS` + `create_by_name` | **本轮打通** |

B1 的教训：当"生成物"（g_code.i / all_h_include）与"源码"不一致时，世界连**编译**都过不了；
而生成器（`Ccode`）当前会段错误（20-batch-codegen G5），**无法重新生成**。
所以只能修被引用方——这是本轮新增规则 R9 的来源。

### 5.3 证伪：覆盖增长了多少？

| 指标 | Round 004 | Round 005 |
| --- | ---: | ---: |
| 可构造类 | 3 | **10** |
| 覆盖全库 | 0.10% | **0.32%** |
| 已注册命令包 | 3 | **6 / 8**（缺 file、interpret） |
| object.cpp 可编译 | 需桩覆盖 | **真实注册表即可** |

**结论**：机制已通，覆盖仍 <1%；但增长方式是"每包一行"，可以线性铺到全部包。

### 5.4 缺口

| # | 缺口 | 最小补法 |
| --- | --- | --- |
| W1 | file 未注册（与 stub gate 冲突） | 在 `ai/file-class/validation/stub/object/object.h` 加 no-op 宏，再给 file.cpp 加一行 |
| W2 | interpret 类位置未知 | grep 类定义；若 header-only 则直接注册 |
| W3 | 运行时链接未验证 | 需要可链接的最小世界（或把工厂拆独立 TU） |
| W4 | 关系读点未做 | Round 002 的 G2：`relation_of()` |

### 5.5 结论（可执行）

1. 下一轮做 **C2**：`relation_of()` 读点 + `Crelation` 命令化（Round 002 遗留的 G2/G3）。
2. W1 与 W2 各是一行级修补，排在 C2 之后。
3. W3 只有在需要"跑起来"时才做，避免为验证引入过多桩。

### 5.6 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R9 | 生成物不可再生（生成器坏了）时，**修被引用方的最小实现**，不要手改生成物；保持生成链单向 |

### 5.7 证据清单

```
src/iwant/iwant.h                 新增（header-only Ciwant）
src/object/object.cpp             REGISTER_OBJECT_CLASS(Cobject)/(Ciwant)
src/class/class.cpp               注册 Cclass
src/main/main.cpp                 注册 Cmain
src/code/code.cpp                 注册 Ccode
src/my_sql/my_sql.cpp             注册 Cmy_sql
src/stock/stock_db.cpp            注册 Cstock_db
src/hardware/cmos.cpp             注册 Ccmos
src/global/g_code.i:31            g_iwant（已可解析）
src/all/all_h_include.h:1529      iwant/iwant.h（已存在）
ai/object-factory/stub/           验证桩（mysql 完整类型、all_h_include 正斜杠）
```

### 5.8 下一轮

**C2 关系读点**：在 `Object` 上补 `relation_of()`，并让 `Crelation` 成为命令对象
（`relation add/list/find/clear`），把 Round 002 的 L1.5 抬到 L2。

---

## Round 006 · 关系从 L1.5 抬到 L2：读点 + 命令对象

> 日期：2026-12-01 ｜ 命题：补齐 relation_of 读点并把 Crelation 做成命令对象，关系能否脱离"骨架级"？
> 结论：能到 **L2（可写可读）**；但反向查询与持久仍缺，不能称完整关系系统。

### 6.1 观察（本轮实现）

| 文件 | 改动 |
| --- | --- |
| `src/object/object.h` | 新增 `relation_of(void *obj, RelationType t)`、`relation_count()` |
| `src/object/object.cpp` | 实现上述两个读接口：遍历 `l_relation`，校验 `obj`/类型 |
| `src/relation/relation_action.h` | 新文件：`RelationAtcionClass` + `RelationAtcion`（add/list/find/clear/help，BITn） |
| `src/relation/relation_action.i` | 新文件：5 条 HELP 宏 + `Action relation_action[]` + COUNT |
| `src/relation/relation_class.h` | `Crelation` 升级：参数槽 `s_target/s_type/owned` + 5 个动作 + 六步协议 |
| `src/relation/relation.cpp` | 实现动作与协议；`owned` 负责释放自行分配的 `Orelation` |

**语义**：
- `relation add <target> <type>`：在自身 `family` 中按 name/alias 找目标；找不到报错；禁止自指。
- `relation list` / `find <type>`：读 `l_relation` 并打印 `源 -> 目标 (类型)`。
- `relation clear`：先释放 `owned`，再 `clear_relation()`，避免只删节点不删关系。
- 类型：`time/human/logic/mathematics/code/positional`（对应 `relation.h` 的 6 类）。

**编译门（zig clang 0.17.1，`-Wall -Wextra`）**

| TU | 结果 |
| --- | --- |
| `object.cpp` | **exit 0** |
| `relation.cpp` | **exit 0** |

运行时：未链接（`object.obj` 依赖 `g_code.i` 的 62 个全局对象，需要整个世界）→ **需实测**。

### 6.2 推演：L1.5 → L2 的判据

Round 002 给关系定的 L1.5 是"有类型、有容器，无写、无读、无持久"。本轮补了两项：

| 能力 | 判据 | 本轮状态 |
| --- | --- | --- |
| 写 | 能把"源-目标-类型"存进去 | ✅ `add_relation` 赋值 + `Crelation::add` |
| 读 | 能按目标/类型查回来 | ✅ `relation_of` / `relation_count` / list / find |
| 反向 | 能从目标查到源 | ❌ 无索引，需全库扫描 |
| 持久 | 能写进表再读回 | ❌ `organization.relationship` 仍闲置 |

按 Round 002 的 R6：满足"写 + 读"即达 **L2**；反向与持久属于 L3/L4。

### 6.3 证伪：接口是否真的可用？

| 断言 | 检验方式 | 结果 |
| --- | --- | --- |
| 读接口不依赖私有数据 | 声明在 `Object` 公有区，实现只读 `l_relation` | ✅ 编译通过 |
| 命令对象符合仓库协议 | 六步 `deal_cmd` + 动作表 + HELP 宏 | ✅ 与 file/code 同构 |
| 所有权不泄漏 | `owned` 在 `~Crelation` 与 `clear` 中释放 | ✅ 已实现（需运行时验证） |
| 自指/缺目标被拒绝 | `add` 中 `target==this` 与 `nullptr` 分支 | ✅ |

### 6.4 缺口

| # | 缺口 | 说明 | 最小补法 |
| --- | --- | --- | --- |
| G3 | 反向查询 | 只能 A→B；B 不知道谁指向自己 | 目标侧 `l_reverse_relation` 或全局扫描 |
| G4 | 持久化 | 表列闲置 | 与 S2/S3 合并：一行一条关系 |
| G5 | `parameter` 语义 | `Orelation::parameter` 从未使用 | 定义权重/条件/时间窗（与 A2/A4 关联） |
| W3 | 运行时未验证 | 只到编译门 | 需要可链接最小世界 |

### 6.5 结论（可执行）

1. **下一轮做 G3**：先实现"扫描式反向查询"（`exist_relation(obj, type)`），再考虑索引；不改表即可用。
2. **G4 与序列化合并**：`organization` 一行表达一条关系（uuid + relationship + value_uuid），等 S2/S3。
3. **G5 先定语义**：`parameter` 建议指向 `Cparameter`（已有类），承载权重/条件；否则保持 nullptr 并在注释里标明未用。

### 6.6 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R10 | 关系系统四级：**写 → 读 → 反向 → 持久**；只满足前两级称 L2，不称"关系完成" |

### 6.7 证据清单

```
src/object/object.h:255-257          add_relation / relation_of / relation_count
src/object/object.cpp:181-232        add_relation 与读接口
src/relation/relation_action.h/.i    动作表（5 条）
src/relation/relation_class.h        Crelation 参数槽与动作
src/relation/relation.cpp            动作实现（add/list/find/clear/help）+ 六步
src/relation/relation.h:6-43         6 类关系 + 17 个子类型
database/organization.sql:49         relationship（G4 待用）
```

### 6.8 下一轮

**G3 反向查询**：`exist_relation(Object *from, RelationType t)` 与 `who_relation(Object *target)`，
先用全库扫描（O(n)）跑通语义，再评估索引；同时决定 `parameter` 的语义（G5）。

---

## Round 007 · 反向查询：L2 → L3，以及"没有全报名册"的代价

> 日期：2026-12-01 ｜ 命题：G3 反向查询怎么做？做出来是否等于"全库可查"？
> 结论：子树内可反向（达到 L3），但**全库不可达**——反向查询的边界 = 名册的边界。

### 7.1 观察

**先说清一个硬约束**：全库没有"实例名册"。搜到的只有三种结构：

| 结构 | 内容 | 能否做反向查询 |
| --- | --- | --- |
| `Object::class_map()` | 名 → **构造器**（不持有实例） | ❌ |
| `Object::family` / `exist_family` | 父子树（持实例指针） | ✅ 但仅限子树 |
| `Object::exist_list` | 内存归属反向表（非关系） | ❌ |

因此反向查询只能递归 `family`。根对象若调过 `add_global_objects()`，其 family 挂 62 个全局对象
（`g_code_func.i` 中 63 条 `addMe`），所以"从根扫一遍"约等于"扫全部已注册对象"。

**本轮实现**

| 文件 | 改动 |
| --- | --- |
| `src/object/object.h` | `relation_source(target, t, out, depth=0)`、`relation_source(target, t)` |
| `src/object/object.cpp` | 递归扫描：先查自身 `l_relation`，再下钻 `family`；深度上限 128 防环 |
| `src/relation/relation_action.h/.i` | 新增 `who = BIT5` 动作与 HELP |
| `src/relation/relation_class.h/.cpp` | `who_cmd()`：解析 `target [type]`，调用反向查询并打印 |

**实现中修掉的两个自身缺陷**

| 缺陷 | 现象 | 修法 |
| --- | --- | --- |
| 动作方法遮蔽基类 | `int Crelation::who(void*)` 遮蔽 `Object::who()`（-Woverloaded-virtual） | 改名 `who_cmd()` |
| 动作表锚点字段不全 | `-Wmissing-field-initializers` | 锚点补成 6 字段 `{0,0,none,nullptr,nullptr,nullptr}` |

**编译门**：`object.cpp` exit 0、`relation.cpp` exit 0（zig clang 0.17.1，`-Wall -Wextra`，与 relation 相关的警告已清零）。
运行时仍未链接（需整个世界）→ **需实测**。

### 7.2 推演：方向的代价

- 正向：`A->l_relation` 里存 `(B, type)`，查询 O(1) 命中（`relation_of`）。
- 反向：B 没有"谁指向我"的索引，只能问"谁的表里有我"。
- 有索引时反向也是 O(1)；无索引时是 O(名册大小)。本轮选择了无索引 + 子树扫描。

由此得到一条结构性判断：

```
正向查询的成本 = 关系的数量
反向查询的成本 = 名册的大小
```

所以"全联"（A7）不只是哲学口号——**没有名册，就没有真正的反向关系**。

### 7.3 证伪：L3 是"局部 L3"

| 能力 | Round 006 | Round 007 |
| --- | --- | --- |
| 写 | ✅ | ✅ |
| 读（正向） | ✅ | ✅ |
| 反向 | ❌ | ✅ **仅子树内** |
| 持久 | ❌ | ❌ |
| 覆盖面 | — | 62 个已注册对象（约 2%），未入 family 的 3,000+ 类不可查 |

按 R10（写→读→反向→持久），本轮达到 **L3**；但因名册缺失，只能称 **"局部 L3"**。

### 7.4 缺口

| # | 缺口 | 影响 | 可能补法 |
| --- | --- | --- | --- |
| G6 | 无实例名册 | 反向只能扫子树；跨树不可查 | 构造/析构时登记 `map<uuid, Object*>`（需处理生命周期与并发） |
| G4 | 无持久 | 重启即失忆 | 下一轮：`organization` 一行一条关系 |
| G7 | 反向 O(n) | 大子树慢 | 目标侧 `l_reverse_relation`（写时维护） |

### 7.5 结论（可执行）

1. **不引入全局名册**（代价：生命周期/并发/悬空指针），把反向查询明确限定为**子树语义**，在接口注释与文档中写清。
2. **下一轮做 G4 持久化**：关系落 `organization`（一行一条），既补持久，也天然获得"全局可查"（查表），绕开 G6。
3. G7 索引留到有性能证据时再做。

### 7.6 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R11 | **反向查询的边界 = 名册的边界**；没有全局名册，"全库"语义只能退化为子树扫描 |

### 7.7 证据清单

```
src/object/object.h:255-260          relation_of / relation_count / relation_source（两个重载）
src/object/object.cpp                relation_source 递归实现（深度上限 128）
src/relation/relation_action.h       who = BIT5
src/relation/relation_action.i       6 字段锚点 + who 行
src/relation/relation_class.h        who_cmd 声明（避免遮蔽 Object::who）
src/relation/relation.cpp            who_cmd 实现
src/global/g_code_func.i             63 条 addMe（全局可扫范围）
```

### 7.8 下一轮

**G4 持久化**：设计 `organization` 的关系行（`uuid + relationship + value_uuid + parents`），
先写"关系落库"的纯函数（不依赖 MySQL 运行），再用 `Cmy_sql` 接入；顺带解决 G6 的全局查询。

---

## Round 008 · 关系落库：先纯函数，再适配器（第一次运行验证）

> 日期：2026-12-01 ｜ 命题：G4 持久化怎么做，才能在不启动 MySQL 的前提下先验证？
> 结论：把"关系 → SQL 行"做成**无 Object 依赖的纯函数**，先跑通字符串级验证，再谈 DB 接入。

### 8.1 观察

**行模型**（organization 表，23 列）——一条关系一行：

| 列 | 取值 | 说明 |
| --- | --- | --- |
| `uuid` | 源对象 uuid | 同一源的多条关系 → 多行 |
| `name` | 源对象 name | 便于人工排查 |
| `value_type` | `'relation'` | 与普通节点区分 |
| `value_uuid` | 目标对象 uuid | 反向查询的索引列 |
| `relationship` | `time/human/logic/mathematics/code/positional` | 关系类型 |
| `remark` | 目标对象 name | 可读性 |

**本轮实现**

| 文件 | 改动 |
| --- | --- |
| `src/relation/relation_sql.h` | 新文件：`sql_escape`（`'`→`''`）+ `relation_insert_sql`（纯 `std::string`，无 Object 依赖） |
| `src/relation/relation_action.h/.i` | 新增 `sql = BIT6` 动作与 HELP |
| `src/relation/relation_class.h/.cpp` | `to_sql()`：遍历 `l_relation`，逐条打印 INSERT |

**验证（本循环第一次"运行"级验证）**

| 门 | 方式 | 结果 |
| --- | --- | --- |
| 编译 | `relation.cpp -c`（zig clang，-Wall -Wextra） | **exit 0** |
| 运行 | `ai/object-factory/relation_sql_test.cpp`（7 条断言） | **7/7 PASS，exit 0** |

测试覆盖：单引号转义、纯文本透传、行形状（`VALUES ('U1','Ccar','relation','U2','code','Cwheel')`）、INSERT 前缀、uuid/name 转义、nullptr 字段归一为空串。

**过程中的一次自伤**：用普通模板写代码时，`printf("%s\n")` 里的 `\n` 被展开成真实换行，导致 `relation.cpp` 编译失败（expected expression）。改为 raw 写法后修复——这条已写入教训：**用模板生成代码必须 raw**。

### 8.2 推演：为什么纯函数优先

- DB 适配需要 MySQL 客户端 + 服务，验证成本高；而"关系 → 行"本质是**纯字符串变换**。
- 纯函数可以独立编译、独立运行（本轮 7/7），先证明"行模型 + 转义"正确，再让适配器只负责"把字符串发出去"。
- 这也符合 `AGENTS.md` 的分层：数据/映射先行，C++ worker 只执行。

### 8.3 证伪：落库是否解决 G6（全局查询）？

| 问题 | 落库前 | 落库后 |
| --- | --- | --- |
| 反向查询 | 只能扫子树（R11） | `SELECT ... WHERE value_uuid=?` → 天然全局 |
| 重启后关系 | 丢失 | 保留 |
| 跨进程 | 不可见 | 可见 |

**结论**：G4 一旦接上适配器，G6 的"全局性"由数据库提供，**不需要**引入危险的实例名册。

### 8.4 缺口

| # | 缺口 | 影响 | 下一步 |
| --- | --- | --- | --- |
| G8 | 适配器未接 | SQL 只打印不执行 | `relation save` 调 `Cmy_sql::execute` |
| G9 | 表缺 `class_name/action` | 对象本身仍不能重建（S2/S3） | 加列 + 写映射 |
| G10 | `parameter` 未落库 | 关系语义只有类型 | 定 `parameter` 语义后再加列 |

### 8.5 结论（可执行）

1. **下一轮接 `Cmy_sql`**：新增 `relation save`（dry-run 打印 / `--exec` 真写），复用本轮纯函数。
2. **同期补表列** `class_name`、`action`、`payload`，为 S2/S3 做准备。
3. `parameter` 的落库（G10）延后到语义确定之后，避免加"空列"。

### 8.6 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R12 | **持久化先纯函数**：能在无 DB 环境下运行验证的映射先做，适配器只负责 I/O |

### 8.7 证据清单

```
src/relation/relation_sql.h            sql_escape + relation_insert_sql（纯函数）
src/relation/relation_action.h/.i      sql = BIT6
src/relation/relation_class.h          to_sql 声明
src/relation/relation.cpp              to_sql 实现
ai/object-factory/relation_sql_test.cpp  7 条运行时断言（7/7 PASS）
database/organization.sql:27-53        行模型对应的列
```

### 8.8 下一轮

**G8 适配器**：`Crelation::save` 用 `Cmy_sql` 执行 INSERT（先 `--dry-run` 打印，再 `--exec` 真写）；
同时评估 `organization` 是否需要 `class_name` / `action` 两列（S2/S3 前置）。

---

## Round 009 · 表结构 v2：给"重建"补上类型与状态列

> 日期：2026-12-01 ｜ 命题：G8（DB 适配）能否在本环境验证？不能的话先做什么？
> 结论：G8 需要运行中的 MySQL（本环境没有），按可验证优先先做 S2/S3——**表结构 + 纯映射函数**，运行时 8/8 通过。

### 9.1 观察

**为什么改做 S2/S3**：G8 的验收标准是"SQL 真的写进库"，需要 MySQL 服务与客户端；当前环境只有源码。
继续写适配器只能"编译通过但无法运行"，违反 R12 的"可运行验证优先"。因此本轮先补**表结构**与**映射函数**。

**本轮实现**

| 文件 | 内容 |
| --- | --- |
| `database/organization_v2.sql` | 迁移脚本：`class_name varchar(64)`、`action bigint unsigned`、`payload json`（不重写原 dump） |
| `src/object/object_row.h` | 纯函数：`row_escape`、`null_or_quote`、`object_insert_sql(uuid,name,class_name,action,payload)` |
| `ai/object-factory/object_row_test.cpp` | 运行时测试 8 条断言 |

**验证**

| 门 | 方式 | 结果 |
| --- | --- | --- |
| 编译 | zig clang `-Wall -Wextra -O1` | **exit 0** |
| 运行 | 8 条断言（行形状、转义、NULL、action=0/最大值、payload 引号） | **8/8 PASS，exit 0** |

关系行**不需要**新列：复用 `value_type='relation'`、`relationship`、`value_uuid`（Round 008 已定）。

### 9.2 推演：列名与缺口的对应

| Round 003 的缺口 | 本轮补的列 | 说明 |
| --- | --- | --- |
| 无类名（S2） | `class_name` | 重建时 `create_by_name` 需要它 |
| 无 action（S3） | `action` | 64 位运行态，存 `bigint unsigned` |
| 坐标/时间三槽/列表无位置（S3） | `payload`（JSON） | 用一列收纳"非关系状态"，避免每加一个字段就改表 |

**设计选择**：payload 用 JSON 而不是继续加列，是为 schema 演进留余地；
代价是 loader 需要一个最小 JSON 读写器（仓库无第三方 JSON 库，见 G12）。

### 9.3 证伪：够不够"重建"？

| 重建所需 | 现在有 | 结论 |
| --- | --- | --- |
| 类型 | `class_name` + 10 个已注册类 | ✅ 类型入口有，覆盖 0.32% |
| 状态 | `action` + `payload` | ✅ 列有，payload 格式待定（G12） |
| 图 | `firstchild/nextsibling` + 关系行 | ✅ 结构有，读写器待做（G11） |
| 读回 | 无 loader | ❌ G11 |

→ **列齐了，读写器还缺**：这是"表结构先行、适配器后置"的正确顺序。

### 9.4 缺口

| # | 缺口 | 影响 | 下一步 |
| --- | --- | --- | --- |
| G8 | DB 适配 | SQL 只能打印/存文件 | 有 MySQL 运行环境时再做 |
| G11 | loader | 无法从行重建对象 | SELECT → `create_by_name` → 填字段 |
| G12 | payload 格式 | 无 JSON 库 | 实现最小 JSON writer（纯函数，可离线测） |
| G13 | 无版本列 | schema 演进无标记 | 可选 `schema_version` |

### 9.5 结论（可执行）

1. **下一轮做 G12**：最小 JSON writer（纯函数，覆盖字符串/数字/数组/对象），先离线测通。
2. 然后 G11：loader 只支持 10 个已注册类，先跑通"行 → 对象 → 再序列化"的往返。
3. G8（真写库）留到有 MySQL 运行环境，避免"不可验证的代码"。

### 9.6 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R13 | **表结构变更必须与映射函数同轮提交**，且映射函数要能离线运行验证 |

### 9.7 证据清单

```
database/organization.sql:27-53        原表 23 列
database/organization_v2.sql           新增三列（class_name/action/payload）
src/object/object_row.h                纯函数行构造
ai/object-factory/object_row_test.cpp  8/8 运行时断言
src/relation/relation_sql.h            关系行（Round 008，无需新列）
```

### 9.8 下一轮

**G12 最小 JSON writer**：`json_escape` / `json_object` / `json_array`（纯函数），
为 `payload` 组装 `{ "coord":{...}, "time":{...}, "action":... }` 打底；离线运行测试。

---

## Round 010 · 最小 JSON writer：给 payload 一个可测的格式

> 日期：2026-12-01 ｜ 命题：payload 列需要一个 JSON，但仓库没有 JSON 库，怎么补而不引依赖？
> 结论：自己写**纯函数 writer**，先用 10 条运行时断言把格式锁死；解析器下一轮再写。

### 10.1 观察

| 事实 | 证据 |
| --- | --- |
| 仓库无第三方 JSON 库 | `json.hpp/rapidjson/nlohmann` 命中 **0** |
| 已有 "json" 提及 | 124 处，多为词条（关键字/文件类型），非解析器 |
| 本轮新增 | `src/object/object_json.h`（纯函数，无 Object 依赖） |
| 运行时测试 | `ai/object-factory/object_json_test.cpp`：**10/10 PASS，exit 0** |

**接口**：`json_escape`、`json_quote`、`json_number`、`json_double`、`json_bool`、`json_kv`、`json_object`、`json_array`。

**格式约定（被测试锁死）**：

| 规则 | 例子 |
| --- | --- |
| 引号/反斜杠/换行转义 | `a"b` → `\"a\\\"b\"` |
| 控制字符 | `0x01` → `\\u0001` |
| UTF-8 | 原样透传（不转义） |
| 整数 | `%lld`（负数保留符号） |
| 浮点 | `%.17g`（可往返） |
| 对象/数组 | 平铺、逗号分隔、键序即插入序 |

### 10.2 推演：为什么自己写

1. **零依赖**是本仓库的既有风格（连 MySQL 都只是头文件桩 + 动态库）；
2. 引第三方要同时改 VS 工程与 Makefile，成本高于 80 行纯函数；
3. payload 只需要"平铺对象 + 数组 + 标量"，不需要完整 JSON 语义。

**顺序选择**：先写"输出"并锁格式，再写"解析"。
理由：输出是契约（写进库的数据长什么样），解析必须服从它；反过来先写解析器容易写出"自己发明语法"。

### 10.3 证伪：够用吗？

| 能力 | 状态 | 证据 |
| --- | --- | --- |
| 写字符串（含转义） | ✅ | 5 条断言 |
| 写数字/布尔 | ✅ | 3 条断言 |
| 写对象/数组 | ✅ | 2 条断言 |
| 读回（parser） | ❌ G12b | 下一轮 |
| 从 Object 组装 payload | ❌ G14 | 需要 Object 链接 |

结论：**写的一半已可验证**；读的一半是下一轮命题。

### 10.4 缺口

| # | 缺口 | 影响 | 下一步 |
| --- | --- | --- | --- |
| G12b | 无 parser | loader 无法读 payload | Round 011：递归下降解析 + round-trip |
| G14 | 无 Object→payload 组装 | 落库时 payload 为空 | 组合 `coord/Otime/action` 到 JSON |
| G11 | 无 loader | 行不能变回对象 | 依赖 G12b + factory |
| G8 | 无 DB 适配 | 只能生成 SQL | 等 MySQL 环境 |

### 10.5 结论（可执行）

1. **Round 011 写 parser**：字符串/数字/布尔/对象/数组，配套 round-trip 测试（`write→parse→write` 相等）。
2. 然后 **G14**：`object_payload()` 把 `coord/Otime/action` 组装成 JSON（需要链接 Object，先做纯函数版再挂接）。
3. loader 放在 parser 与 factory 之后。

### 10.6 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R14 | **输出先于解析**：先固定写出格式并用测试锁死，再写解析器；round-trip 必须可测 |

### 10.7 证据清单

```
src/object/object_json.h               writer（8 个纯函数）
ai/object-factory/object_json_test.cpp 10/10 运行时断言
database/organization_v2.sql           payload json 列（Round 009）
src/object/object_row.h                行构造（payload 形参）
```

### 10.8 下一轮

**G12b parser**：`json_parse(const std::string&)` → 简易值树（字符串/数字/布尔/对象/数组），
并与 writer 做 round-trip；通过后，payload 才具备"写得进、读得回"的闭环。

---

## Round 011 · JSON parser 与往返：payload 具备"写得进、读得回"

> 日期：2026-12-01 ｜ 命题：G12b 解析器怎么补？补完后 payload 缺什么？
> 结论：解析器 23/23 通过；**格式层闭环完成**，但"对象层"（Object↔JSON）仍缺（G14/G11）。

### 11.1 观察

在同一头文件 `src/object/object_json.h` 上扩展：

| 新增 | 内容 |
| --- | --- |
| `JsonType` / `JsonValue` | null/bool/number/string/array/object 六型值树 |
| `JsonParser` | 递归下降：对象、数组、字符串（`\u` 与代理对）、数字（strtod）、字面量 |
| `json_parse` | 入口：解析整串，尾随垃圾即失败 |
| `json_dump` | 值树 → 文本；整数按整数输出，浮点 `%.17g` |

**运行时测试**（`ai/object-factory/object_json_test.cpp`）：**23/23 PASS，exit 0**
（writer 10 条 + parser/round-trip 13 条，含 5 条错误用例：空串、截断对象、尾逗号、尾随垃圾、未闭合字符串）

### 11.2 推演：R14 的落地方式

Round 010 先锁死写出格式，本轮解析器**服从**该格式，验收标准是：

```
dump(parse(x)) == x      （对规范输入）
```

这就是 round-trip。它同时约束了两侧：writer 不能随意改格式，parser 不能"自己发明语法"。

**两个设计决定**：

1. **重复键保留**（用 `vector<pair>` 而不是 `map`）——JSON 规范允许重复键，语义（取首个/末个）交给使用方，解析器不偷偷合并；
2. **失败用布尔返回**，不抛异常——与仓库"返回码"传统一致，也便于 C 风格调用。

### 11.3 证伪：payload 到底闭环了吗？

| 能力 | 状态 | 证据 |
| --- | --- | --- |
| 值 → JSON 文本 | ✅ | 10 条 writer 断言 |
| JSON 文本 → 值树 | ✅ | 13 条 parser 断言 |
| Object → JSON | ❌ G14 | 需要 coord/Otime/action 组装 |
| JSON → Object 字段 | ❌ G11 | 需要字段映射表 |
| 行 → 对象 | ❌ G11 | 需要 factory 联动 |

**结论**：**格式层闭环，对象层未接**。payload 现在只是"一段可读写的字符串"，还不是"对象的状态"。

### 11.4 缺口与下一步

| # | 缺口 | 最小补法 |
| --- | --- | --- |
| G14 | 无 Object→payload | 先做**参数版**纯函数 `payload_json(coord, time, action)`（可离线测），再挂到 Object |
| G11 | 无 loader | 行→JSON→字段映射表 + `create_by_name`；先支持 10 个已注册类 |
| G8 | 无 DB 适配 | 有 MySQL 运行时再做 |

### 11.5 结论（可执行）

1. **Round 012 做 G14**：`payload_json` 参数版（纯函数 + round-trip 测试），再接 `Object::payload()`。
2. 然后 G11 loader：把行里的 `payload` 解析回 coord/time/action（本轮 parser 正好可用）。
3. DB 适配保持最后。

### 11.6 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R15 | **往返测试是数据格式的唯一验收标准**：`dump(parse(x)) == x`；解析器不得擅自合并重复键 |

### 11.7 证据清单

```
src/object/object_json.h               writer + JsonValue + JsonParser + json_parse + json_dump
ai/object-factory/object_json_test.cpp 23/23 运行时断言
src/object/object_row.h                payload 形参（待组装）
database/organization_v2.sql           payload json 列
```

### 11.8 下一轮

**G14 payload 组装**：`payload_json(coord_x, coord_y, coord_z, start, at, end, action)` 参数版，
输出 `{"coord":{...},"time":{...},"action":N}`；用 round-trip 验证，然后接 `Object::payload()`。

---

## Round 012 · payload 组装：只写"可重建"的状态

> 日期：2026-12-01 ｜ 命题：Object 的状态怎么装进 payload JSON？
> 结论：只写 coord/time/action 三类可重建字段；指针、缓存、容器地址一律不写。

### 12.1 观察

**新增**

| 文件 | 内容 |
| --- | --- |
| `src/object/object_payload.h` | 纯函数 `object_payload(x,y,z,start,at,end,action)` → 固定顺序 JSON |
| `src/object/object.h/.cpp` | `std::string Object::payload()`：取 `coord/Otime/action` 调纯函数 |

**payload 形状**：

```json
{"coord":{"x":1,"y":2,"z":3},"time":{"start":10,"at":20,"end":30},"action":5}
```

**验证**

| 门 | 方式 | 结果 |
| --- | --- | --- |
| 纯函数运行 | `object_payload_test.cpp`（10 条断言） | **10/10 PASS，exit 0** |
| Object 挂接编译 | `object.cpp -c`（-Wall -Wextra） | **exit 0** |

测试覆盖：精确字符串、解析回读（`coord.x/time.at/action`）、`dump(parse(dump(v)))` 稳定、负浮点、`action = 2^64-1`。

### 12.2 推演：为什么只写这三类

**判据**：payload 里的每个字段，必须能在**另一个进程**里独立重建对象语义。

| 字段 | 写不写 | 理由 |
| --- | --- | --- |
| `coord{x,y,z}` | ✅ | 空间位置可重建 |
| `Otime start/at/end` | ✅ | 生命周期可重建（三槽） |
| `action` | ✅ | 运行态动作位可恢复 |
| 指针/缓冲区 `buf/cin_buf/my_mem` | ❌ | 跨进程无意义，且会暴露地址 |
| 容器内容 `family/l_relation` | ❌ | 关系已单独成行（Round 008）；族谱用 firstchild/nextsibling |
| 模板/语法 `temp/syntax/s_tag` | ❌ | 生成期状态，运行期可再生 |
| `cmd{argc,argv}` | ❌ | 一次调用的临时参数 |

### 12.3 证伪：payload 覆盖了多少状态？

| 类别 | 字段数（约） | payload 覆盖 |
| --- | ---: | --- |
| 身份（uuid/name/alias/package） | 4 | 0（在行其他列） |
| 时空（coord/time/range） | 7 | 6（range 未写） |
| 动作 | 1 | 1 |
| 运行/缓存/指针 | 30+ | 0（按设计不写） |
| 模板/语法 | 5 | 0 |

**结论**：payload 只覆盖"可重建的状态"，这是**正确的少**；不是遗漏。
身份在行上、关系在关系行上、族谱在树列上——**一列一职责**。

### 12.4 缺口

| # | 缺口 | 影响 | 下一步 |
| --- | --- | --- | --- |
| G11 | loader 未做 | 行+payload 不能变回对象 | 下一轮：行解析 → `create_by_name` → 填 coord/time/action |
| G14b | `Orange` 三值未进 payload | 空间范围丢失 | 需要时加 `range` 键（先不做） |
| G11b | 列表/关系未进 payload | 需读关系行 | 关系已行化，loader 分两步查 |

### 12.5 结论（可执行）

1. **Round 013 做 G11 loader**：`Object *load_row(uuid,name,class_name,action,payload)`：
   - 用 `create_by_name(class_name)` 建实例；
   - 用 `json_parse(payload)` 填 coord/time；
   - 关系从关系行二次查询（依赖 G8 或内存态）。
2. Orange 范围、列表暂不写 payload（YAGNI），需要时再加键。
3. DB 适配继续押后。

### 12.6 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R16 | **payload 只写可重建字段**：指针、缓存、地址、容器句柄一律不写；身份/关系/族谱各走各的列 |

### 12.7 证据清单

```
src/object/object_payload.h            object_payload（纯函数，10/10 运行断言）
src/object/object.h                    Object::payload 声明
src/object/object.cpp                  Object::payload 实现（coord/Otime/action）
src/object/object_json.h               writer/parser（Round 010/011）
database/organization_v2.sql           payload json 列
```

### 12.8 下一轮

**G11 loader**：`load_row(...)` — 行字段 + payload → 对象实例（先支持 10 个已注册类），
并用"行→对象→再序列化"的往返验证；关系行在第二步接。

---

## Round 013 · loader：从行回到对象

> 日期：2026-12-01 ｜ 命题：G11 loader 怎么拆，才能既有可运行的一半、又有可编译的另一半？
> 结论：拆成"纯解析 `payload_parse`"与"装配 `Object::load_row`"；前者 10/10 运行通过，后者编译通过。

### 13.1 观察

**新增/修改**

| 文件 | 内容 |
| --- | --- |
| `src/object/object_json.h` | `json_member(obj,key)` 辅助函数 |
| `src/object/object_payload.h` | `PayloadState` + `payload_parse(text, st)`（纯函数） |
| `src/object/object.h/.cpp` | `static Object *Object::load_row(class_name,name,uuid,action,payload)` |

**loader 三步**

```
1. Object::create_by_name(class_name)   // 工厂（Round 004）
     未知类 -> 返回 nullptr（由调用方决定降级）
2. 填行字段：name / uuid / action
3. payload_parse(payload) -> coord / start_time / at_time / end_time
     payload 坏 -> 保留默认值（不阻断构造）
```

**验证**

| 门 | 方式 | 结果 |
| --- | --- | --- |
| 纯解析运行 | `object_payload_parse_test.cpp`（10 条断言） | **10/10 PASS，exit 0** |
| 装配编译 | `object.cpp -c`（-Wall -Wextra） | **exit 0** |

测试覆盖：完整往返（coord/time/action）、部分 payload（缺 coord 默认 0）、坏输入（`{`、`1`、空串）全部拒绝。

### 13.2 推演：为什么把"解析"和"装配"分开

| 方案 | 可运行性 | 依赖 |
| --- | --- | --- |
| 全放 `load_row` | ❌ 需要链接整个世界 | Object + 全部类 |
| 拆出 `payload_parse` | ✅ 纯函数可离线跑 | 仅 `object_json.h` |
| 装配层只做"调用 + 赋值" | 编译可验证 | factory + payload_parse |

这与 R12（先纯函数）一致：**能运行验证的部分先剥离出来**，装配层只做不可离线的少量工作。

### 13.3 证伪：loader 真的能重建吗？

| 重建要素 | 现在 | 结论 |
| --- | --- | --- |
| 类型 | `class_name → create_by_name` | ✅ 但仅 10 个已注册类（0.32%） |
| 身份 | name/uuid 直接赋值 | ✅ 行字段 |
| 状态 | action + coord/time | ✅ payload_parse 验证 |
| 关系 | 未接 | ❌ G11b |
| 族谱 | 未接 | ❌ 需要 firstchild/nextsibling 解析 |

**边界**：仅能重建"已注册的 10 类 + 行上的身份/状态"；关系与族谱是下一步。

### 13.4 缺口

| # | 缺口 | 影响 | 下一步 |
| --- | --- | --- | --- |
| G11b | 关系行未加载 | 重建后关系丢失 | 按 `value_uuid` 二次查询并 `add_relation` |
| G11c | 族谱未加载 | family 为空 | 用 firstchild/nextsibling 建链 |
| G17 | 注册面太小 | 3117 类只有 10 类可重建 | 扩注册（每包一行）或批量宏 |
| G8 | 无 DB 读 | 只能内存态 | 等 MySQL |

### 13.5 结论（可执行）

1. **下一轮做 G11b**：`load_relations` —— 从关系行集合里找 `uuid = 本对象` 的行，建 `Orelation` 并 `add_relation`。
2. 然后 G11c 族谱；G17 注册扩展按"包"推进。
3. 失败策略固化：未知类 → nullptr；坏 payload → 默认值；两者都不抛异常。

### 13.6 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R17 | **loader 三步分离**：建实例 → 填行字段 → 填 payload；未知类返回 nullptr，坏 payload 降级为默认值，不抛异常 |

### 13.7 证据清单

```
src/object/object_json.h              json_member
src/object/object_payload.h           PayloadState + payload_parse
src/object/object.h                   Object::load_row 声明
src/object/object.cpp                 load_row 实现（create_by_name + 赋值 + payload_parse）
ai/object-factory/object_payload_parse_test.cpp  10/10 运行时断言
```

### 13.8 下一轮

**G11b 关系行加载**：`Object::load_relations(const std::list<RelationRow>&)`，
把 `(uuid, relationship, value_uuid)` 行挂回对象；仍先做纯函数式的行过滤 + 编译门。

---

## Round 014 · 关系行加载：过滤、解析、挂回

> 日期：2026-12-01 ｜ 命题：G11b 关系行怎么加载？失败如何处理？
> 结论：拆成"纯过滤（可运行）"+"装配挂回（编译验证）"；缺失目标**计数**而非静默。

### 14.1 观察

| 文件 | 内容 |
| --- | --- |
| `src/relation/relation_row.h` | `RelationRow{uuid,type,value_uuid}`、`relation_type_from_name`、`filter_relation_rows`（纯函数） |
| `src/relation/relation_class.h/.cpp` | `Crelation::attach_rows(source, rows, by_uuid, missing)` |

**加载三步**：

```
1. filter_relation_rows(rows, source->uuid)   // 只看属于本对象的行；空目标跳过
2. by_uuid.find(value_uuid)                  // 目标对象解析（uuid -> 实例）
3. new Orelation(type) + source->add_relation // 挂回；缺目标/坏类型计入 missing
```

**验证**

| 门 | 方式 | 结果 |
| --- | --- | --- |
| 纯过滤运行 | `relation_row_test.cpp`（9 条断言） | **9/9 PASS，exit 0** |
| 装配编译 | `relation.cpp -c`（-Wall -Wextra） | **exit 0** |

测试覆盖：按源过滤、空目标跳过、顺序保持、无匹配、空源、类型名解析（time/positional/未知/null）。

### 14.2 推演：为什么"过滤"必须先成纯函数

| 关注点 | 放在哪 | 理由 |
| --- | --- | --- |
| "哪些行属于我" | 纯函数 | 规则简单、可穷举测试 |
| "目标是谁" | 装配层 | 需要 uuid→实例映射（运行态） |
| "失败了怎么办" | 装配层 | 计数 missing，不中断整体 |

同 R12/R17：**先剥离可判定部分，装配层只做不可离线的解析与赋值**。

### 14.3 证伪：能重建关系吗？

| 要素 | 状态 |
| --- | --- |
| 行 → 源过滤 | ✅ 9/9 运行验证 |
| 类型名 → RelationType | ✅ 运行验证 |
| 目标解析 | ✅ 编译（缺目标计数） |
| 挂回 `add_relation` | ✅ 复用 Round 004 修复后的写点 |
| 端到端往返（写行→读行→挂回） | ❌ 需 DB 或内存行集 + 链接世界 |

**边界**：过滤层可信；装配层只到编译级。

### 14.4 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| G11c | 族谱（firstchild/nextsibling）未加载 | 下一轮 |
| G17 | 注册面 10/3117 | 按包扩注册 |
| G8 | 无 DB 读 | 有 MySQL 环境再做 |
| G18 | 关系行端到端往返 | 用内存行集 + 10 类做一次"伪 DB"往返 |

### 14.5 结论（可执行）

1. **下一轮 G11c 族谱**：`load_family(parent, children_uuids, by_uuid)`——同样是"纯解析 + 装配"。
2. G18 端到端往返可以排在族谱之后，用内存行集模拟数据库。
3. 失败策略延续：缺目标计数、坏类型计数、不抛异常。

### 14.6 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R18 | **加载失败要可计数**：缺失目标/未知类型计入 `missing`，禁止静默跳过 |

### 14.7 证据清单

```
src/relation/relation_row.h           RelationRow + filter + type_from_name（纯函数）
src/relation/relation_class.h         attach_rows 声明
src/relation/relation.cpp             attach_rows 实现（filter -> by_uuid -> add_relation）
ai/object-factory/relation_row_test.cpp  9/9 运行时断言
src/object/object.cpp:181             add_relation（Round 004 修复后的写点）
```

### 14.8 下一轮

**G11c 族谱加载**：`Crelation 之外` 的装配（family 属于 Object），
先写"children uuid 列表 → family 顺序"的纯规则，再挂 `addMe`。

---

## Round 015 · 族谱加载：从兄弟链恢复顺序

> 日期：2026-12-01 ｜ 命题：G11c 族谱怎么从 firstchild/nextsibling 恢复？
> 结论：先按兄弟链重建顺序（纯函数，6/6 通过），再 `addMe` 挂回；必须防环、防断链、防重复。

### 15.1 观察

| 文件 | 内容 |
| --- | --- |
| `src/object/object_family.h` | `FamilyRow{uuid,nextsibling}` + `order_children(first_uuid, rows, out)`（纯函数） |
| `src/object/object.h/.cpp` | `Object::load_family(child_uuids, by_uuid, missing)` |

**重建两步**：

```
1. order_children(firstchild, rows)  // 沿 nextsibling 走，visited 去重，环即停
2. load_family(uuids, by_uuid)       // 逐个 addMe；缺目标计入 missing（R18）
```

**验证**

| 门 | 方式 | 结果 |
| --- | --- | --- |
| 顺序重建运行 | `object_family_test.cpp`（6 条断言） | **6/6 PASS，exit 0** |
| 挂回编译 | `object.cpp -c`（-Wall -Wextra） | **exit 0** |

测试覆盖：三节点链、断链（只剩首节点）、环（A→B→A 停在第 2 个）、空 first、null first。

### 15.2 推演：为什么族谱比关系更难

| 维度 | 关系 | 族谱 |
| --- | --- | --- |
| 存储 | 一行一条（扁平集合） | `firstchild/nextsibling`（链表） |
| 顺序 | 无顺序语义 | **顺序就是语义** |
| 失败 | 缺目标计数 | 断链/环/重复都会改变形状 |

所以族谱加载的核心不是"挂上去"，而是**先恢复顺序**；顺序错了，族谱就等于错了。

### 15.3 证伪：顺序规则可靠吗？

| 场景 | 规则 | 测试结果 |
| --- | --- | --- |
| 正常链 | 跟 nextsibling 走 | ✅ 3 节点顺序正确 |
| 断链 | 找不到节点即停 | ✅ 只输出首节点 |
| 环 | visited 命中即停 | ✅ 2 节点后停止 |
| 重复 uuid | map 覆盖（后者生效） | ⚠️ 未测试；语义未定义 |
| 空 first | 返回 0 | ✅ |

**未定义处**：重复 uuid 的行会互相覆盖（map 语义）。下一轮若需要，改为"检测到重复即计入 `missing` 并保留首个"。

### 15.4 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| G11d | 重复 uuid 语义 | 明确"首个胜出 + 计数" |
| G18 | 端到端往返未做 | 内存行集模拟 DB，串起 load_row + attach + load_family |
| G17 | 注册面 10/3117 | 按包扩注册 |
| G8 | 无 DB | 有 MySQL 再做 |

### 15.5 结论（可执行）

1. **下一轮 G18**：内存行集端到端往返——构造 3 个对象 + 关系 + 族谱，写出"行"，再读回重建，比对 payload/关系数/族谱顺序。
2. G11d 重复语义在 G18 里顺带定义（首个胜出 + missing 计数）。
3. G17/G8 继续后置。

### 15.6 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R19 | **族谱重建三防**：防环、防断链、防重复；顺序由 `nextsibling` 唯一决定，visited 去重 |

### 15.7 证据清单

```
src/object/object_family.h            FamilyRow + order_children（纯函数）
src/object/object.h                   Object::load_family 声明
src/object/object.cpp                 load_family 实现（addMe + missing）
ai/object-factory/object_family_test.cpp  6/6 运行时断言
src/object/object.cpp:216             addMe（双向登记）
```

### 15.8 下一轮

**G18 端到端往返**：内存行集（object rows + relation rows + family rows）→ 重建 → 再导出，
断言 payload / 关系数 / 族谱顺序一致；这是"序列化闭环"的第一次整链验证。

---

## Round 016 · 数据层闭环：写 → 读 → 再写

> 日期：2026-12-01 ｜ 命题：G18 端到端往返能做到哪一步？
> 结论：**纯数据层闭环成立**（12/12）；运行态装配与 DB 仍未闭环——这是两种不同的"端到端"。

### 16.1 观察

**新增**：ai/object-factory/e2e_roundtrip_test.cpp（不新增生产代码，纯集成验证）

覆盖四段管道：

| 段 | 验证内容 | 断言 |
| --- | --- | --- |
| 对象状态 | object_payload → payload_parse → object_payload 稳定 | 4 |
| 关系 | 行过滤（4 条属于 A）→ 目标解析 → 缺失计数（2） | 4 |
| 族谱 | order_children 三节点顺序 | 2 |
| 再导出 | 只导出可挂接行 → 数量/顺序保持 | 2 |

**运行时结果**：**12/12 PASS，exit 0**。

### 16.2 推演：端到端有三种，别混

| 层次 | 输入 → 输出 | 状态 |
| --- | --- | --- |
| **数据契约**（本轮） | 字段/行 ↔ JSON/结构体 | ✅ 12/12 |
| **运行装配** | 行 → load_row/attach_rows/load_family → 真对象 | ❌ 需链接世界 |
| **持久化** | 行 ↔ MySQL | ❌ 无 DB 环境 |

本轮证明的是第一层：**只要数据契约稳定，装配层与 DB 层可以分别替换**。
反过来，若数据层不稳定，上面两层永远在漂移。

### 16.3 证伪：闭环判据是什么？

| 判据 | 本轮 | 说明 |
| --- | --- | --- |
| 写→读→再写 字节稳定 | ✅ | p1 == p2 |
| 关系行数量守恒（过滤前后） | ✅ | 4 → 4 |
| 挂接数 + 缺失数 = 过滤数 | ✅ | 2 + 2 = 4 |
| 族谱顺序守恒 | ✅ | C1→C2→C3 |
| 导出只含可挂接行 | ✅ | 2 行，顺序不变 |

**这五条就是"数据层闭环"的定义**，已写成规则 R20。

### 16.4 缺口（明确区分）

| # | 缺口 | 属于哪层 | 下一步 |
| --- | --- | --- | --- |
| G18b | 运行态装配未验证 | 运行装配 | 构造最小世界：object.cpp + uuid 桩 + 空 g_code 桩 |
| G17 | 注册面 10/3117 | 运行装配 | 按包扩注册 |
| G8 | 无 DB 读写 | 持久化 | 有 MySQL 环境再做 |
| G11d | 重复 uuid 语义 | 数据契约 | 首个胜出 + 计数 |
### 16.5 结论（可执行）

1. **下一轮 G18b**：尝试最小世界运行测试——用空 g_code 桩编译 object.cpp + uuid 桩，
   在 main 里 create_by_name 出 Cobject、挂一条关系、导出 payload，验证运行态装配。
2. 若链接受阻，退化为"装配层只做编译门"，并记录受阻点。
3. G8/G17 继续后置。

### 16.6 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R20 | **数据层闭环判据**：写→读→再写字节稳定；过滤数 = 挂接数 + 缺失数；顺序守恒；导出只含可挂接行 |
| R21 | **禁止空内容覆盖**：任何 write 覆盖已有知识库前必须先备份；改动用 edit + 锚点 |

### 16.7 证据清单

```
ai/object-factory/e2e_roundtrip_test.cpp   12/12 运行时断言
src/object/object_payload.h                object_payload / payload_parse
src/relation/relation_row.h                filter_relation_rows / relation_type_from_name
src/object/object_family.h                 order_children
src/object/object_json.h                   writer / parser（底层）
```

### 16.8 事故与恢复（诚实记录）

本轮一次误操作把本文件写成 0 字节（write 传了空 content）。没有备份时，靠 DSH 的
workspace capture 恢复：dsh-workspace-changes-4DNXo9/captures/2b7e6d80…（76,945 B，
含 Round 001-015）；恢复后立即建立备份 ai/loop/object-cosmos/backup/30-object-cosmos.round015.md。

**教训**：覆盖式写入是危险原语；知识库只允许"edit + 锚点追加"，写入前先备份。已固化为 R21。

### 16.9 下一轮

**G18b 最小世界**：空 g_code_func.i + uuid 桩 → 链接 object.cpp + 测试 main，
验证 create_by_name / add_relation / payload 在**运行态**成立；
这是从"数据契约"迈向"运行装配"的第一步。

---

## Round 017 · 最小世界：运行态第一次跑通

> 日期：2026-12-01 ｜ 命题：G18b 能否不链接整个世界，直接运行 object.cpp？
> 结论：能。链接闭包只有 **4 个外部符号**；真实 object.cpp 未改一行，**17/17 PASS**。

### 17.1 观察：构建配方

**目标**：只链接 `src/object/object.cpp`，用桩替代"世界"。

| 符号/依赖 | 来源 | 桩法 |
| --- | --- | --- |
| `add_objects(Object*)` | `g_code_func.i`（挂 62 个全局） | 空 inline 定义 |
| `Ouuid` 构造/`create_uuid` | `uuid.cpp`（平台 API） | 序号假 uuid |
| `vtable for n_data::Udata` | `data.cpp` 的 `runme` 是 key function | 桩里定义 `Udata::runme` |
| `runcmd` | `ex_func.cpp` | 返回 0 |

**两个编译期坑（都已修）**：

| 现象 | 根因 | 修法 |
| --- | --- | --- |
| `reference to 'Object' is ambiguous` | 桩里写 `class Object;`，而 object.h 已完整 | 桩不再前置声明 |
| `unknown type name 'Ciwant'` | `object.cpp:1796` 有 `REGISTER_OBJECT_CLASS(Ciwant)` | 桩 `g_code.i` include `iwant/iwant.h` |

**脚本**：`ai/object-factory/build_miniworld.ps1`（可重复门）
**结果**：build exit 0，**17/17 PASS，exit 0**。

### 17.2 运行态验证清单

| 能力 | 断言 |
| --- | --- |
| 工厂 `create_by_name("Cobject")` | 非空、name 前缀、`class_count()>=1` |
| payload | 解析回 coord/time 与写入一致 |
| 关系写 | `add_relation` 返回 0 |
| 关系读 | `relation_count==1`、`relation_of(b)` 非空、按类型可查 |
| 类型过滤 | `relation_of(b, time)` 为 nullptr |
| load_row | name/uuid/action/payload 全部恢复 |
| 未知类 | 返回 nullptr |

### 17.3 推演：根是自足的，重量在世界

链接闭包只有 4 个符号，说明：

```
Object 核心（身份/时空/关系/序列化）不依赖任何包；
"万物"只通过 add_objects() 一次性挂到根上。
```

**推论**：38 个包的复杂度不在 Object，而在"注册表 + 全局构造"。
这也解释了 Round 005 的 B1：全局注册表一旦漂移，连根都编不过。

### 17.4 证伪：这算"运行态"吗？

| 项 | 状态 |
| --- | --- |
| 真实 `object.cpp` | ✅ 未改一行 |
| 真实工厂/关系/payload/load_row | ✅ 运行验证 |
| 全局对象表 | ❌ 空桩（62 → 0） |
| 真 uuid | ❌ 序号假 uuid |
| 信号/多线程 | ❌ 未测 |
| 析构/内存 | 仅隐式验证（无崩溃） |

**结论**：核心契约的运行态成立；"世界"为空，不能据此推断全局行为。

### 17.5 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| G18c | `relation.cpp` 未进最小世界（attach_rows 运行态） | Round 018 |
| G18d | `load_family` 运行态 | Round 019 |
| G17 | 注册面 10/3117 | 按包扩 |
| G8 | DB | 有 MySQL 再做 |

### 17.6 结论（可执行）

1. **Round 018**：把 `relation.cpp` 拉进最小世界，运行 `attach_rows` 与 `who_cmd` 的反向查询。
2. **Round 019**：`load_family` 运行态（族谱顺序 + 缺目标计数）。
3. 保持 `build_miniworld.ps1` 作为每轮回归门（当前 17 条断言）。

### 17.7 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R22 | **最小世界 = 未定义符号集合**：先列符号、再逐个用桩替代；能链接即依赖闭合 |

### 17.8 证据清单

```
src/object/object.cpp                     未修改，直接参与链接
ai/object-factory/miniworld_stub/global/g_code.i   空 add_objects + iwant.h
ai/object-factory/miniworld_stub.cpp       Ouuid / runcmd / Udata::runme 桩
ai/object-factory/miniworld_test.cpp       17 条运行时断言
ai/object-factory/build_miniworld.ps1     可重复构建脚本
```

### 17.9 下一轮

**G18c 关系运行态**：最小世界加入 `relation.cpp`（含 action 表头），
运行 `Crelation::attach_rows`、`who_cmd`，验证"行 → 关系 → 反向查询"整链。

---

## Round 018 · 关系运行态：行 → 挂回 → 反向 → SQL

> 日期：2026-12-01 ｜ 命题：G18c 把 relation.cpp 拉进最小世界，关系链路能否运行？
> 结论：能，且**不需要任何新桩**（action 表是头文件）；26/26 PASS，0 warning。顺带发现 B4。

### 18.1 观察

| 项 | 结果 |
| --- | --- |
| 新增链接 | `src/relation/relation.cpp` |
| 新桩需求 | **0**（`relation_action.h/.i`、`action_type.h`、`bits_def.h` 均为头文件） |
| 编译 | exit 0，**0 warning** |
| 运行 | **26/26 PASS，exit 0** |

**新增运行时断言（Round 018）**：

| 能力 | 断言 |
| --- | --- |
| `attach_rows` | 挂接 1 条、缺失 2 条（目标不存在 + 类型非法） |
| 源对象关系数 | 原有 1 + 挂接 1 = 2 |
| 挂接后可读 | `relation_of(b, code)` 非空 |
| 反向查询 | `relation_source(b, code)` 返回源对象 |
| `who_cmd` | 打印 `[1] Crelation -> Cobject (code)`，返回 0 |
| `to_sql` | 打印一条 INSERT，返回 0 |

### 18.2 一次测试自伤：uuid 必须与行一致

首跑有 3 条失败：`attach_rows` 挂接 0、缺失 0。根因是测试里 `a->uuid` 是自动生成的序号，
而行里写的是 `U-A`，`filter_relation_rows` 自然过滤为空。

**修法**：测试中显式 `a->uuid="U-A"; b->uuid="U-B"`。
**教训**：过滤层依赖"行与对象共享同一身份"这一真实不变量；测试数据不满足时，
失败表现为**静默为空**而不是报错——这正是 R18（失败要可计数）要防的形态。

### 18.3 发现 B4：Object 有虚函数，没有虚析构

编译警告（首版测试用 `delete`）：

```
warning: delete called on non-final 'Crelation' that has virtual functions
         but non-virtual destructor [-Wdelete-non-virtual-dtor]
```

**影响**：通过基类指针 `Object*` 删除派生对象是未定义行为；当前代码里是否存在这种删除，
需要审计（本轮未做）。**本轮不修**——改 `virtual ~Object()` 会改变 vtable 布局，影响面大。

**处置**：测试改用 `clear()`（记录为故意泄漏），B4 进入待办；**不允许用 -Wno- 掩盖**。

### 18.4 证伪：关系链路运行到什么程度？

| 环节 | 状态 |
| --- | --- |
| 行过滤（按源 uuid） | ✅ 运行 |
| 目标解析（uuid → 实例） | ✅ 运行 |
| 类型解析（名字 → RelationType） | ✅ 运行 |
| 挂回 `add_relation` | ✅ 运行 |
| 反向查询 `relation_source` | ✅ 运行 |
| 命令层 `who_cmd / to_sql` | ✅ 运行（打印） |
| 真数据库读写 | ❌ G8 |
| 族谱加载运行态 | ❌ G18d |

### 18.5 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| B4 | Object 无虚析构 | 审计 `delete` 调用点，评估是否加 virtual dtor |
| G18d | `load_family` 运行态 | Round 019 |
| G17 | 注册面 10/3117 | 按包扩 |
| G8 | DB | 有 MySQL 再做 |

### 18.6 结论（可执行）

1. **Round 019**：`load_family` 运行态——族谱顺序 + 缺目标计数，仍用最小世界。
2. **B4 独立轮**：先 `grep -rn "delete " src/` 审计，再决定是否改 `virtual ~Object()`。
3. 最小世界脚本已加入 `relation.cpp`，成为 26 条断言的回归门。

### 18.7 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R23 | **真实缺陷先记账（Bn），再排独立轮次修**；禁止用 `-Wno-` 掩盖已知缺陷 |

### 18.8 证据清单

```
src/relation/relation.cpp                 未修改，参与最小世界链接
src/relation/relation_action.h/.i         action 表（头文件，无链接依赖）
ai/object-factory/miniworld_test.cpp      26 条运行时断言
ai/object-factory/build_miniworld.ps1     已加入 relation.cpp
```

### 18.9 下一轮

**G18d 族谱运行态**：最小世界运行 `load_family`（order_children + addMe + missing），
验证"族谱行 → 顺序 → 父子双向登记"整链。

---

## Round 019 · 族谱运行态：顺序、挂接与双向登记

> 日期：2026-12-01 ｜ 命题：G18d 族谱加载在运行态是否成立？
> 结论：成立。**34/34 PASS、0 warning**；父子双向登记、顺序保持、缺目标计数全部验证。

### 19.1 观察

最小世界测试新增 8 条断言（总 34 条）：

| 能力 | 断言 |
| --- | --- |
| `load_family` | 挂接 2 个、缺失 1 个（`C-9` 不存在） |
| 族谱大小 | `parent->family.size()==2` |
| 顺序 | `family.front()` 是 `C-1` |
| 双向登记 | `c1->exist_family.size()==1`（`addMe` 回填） |
| `order_children` 运行态 | 链 `C-1→C-2→C-3` 得 3 |
| 顺序形状 | 首 `C-1`、尾 `C-3` |

**结果**：build exit 0、**0 warning**、**34/34 PASS、exit 0**。

### 19.2 推演：加载器只"按单挂接"，不"排序"

`load_family` 接收的是**已排好序**的 uuid 列表；顺序由 `order_children`（兄弟链）决定。
两件事被刻意分开：

| 职责 | 函数 | 依据 |
| --- | --- | --- |
| 决定顺序 | `order_children` | `firstchild/nextsibling` 链 |
| 按序挂接 | `load_family` | 输入列表 + uuid→实例映射 |

**好处**：排序规则可单独穷举测试（Round 015 的 6 条）；挂接只做"逐个 `addMe` + 计数"。
**代价**：调用方必须先排序再挂接，两步不能省。

### 19.3 证伪：双向登记真的发生吗？

| 检查 | 结果 |
| --- | --- |
| `parent->family` 含 2 个子 | ✅ |
| `c1->exist_family` 含父 | ✅ 1 条 |
| 顺序 = 输入顺序 | ✅ |
| 缺目标不挂接、计入 missing | ✅ |

若 `addMe` 只做单向登记，`exist_family` 会是 0——断言会立刻失败。这说明 Round 001 的
"family/exist_family 组合"在运行态是**双向**的，不是只有父→子。

### 19.4 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| G18e | "行 → order_children → load_family"未串成一条链 | 下一轮可合并 |
| B4 | Object 无虚析构 | 审计 `delete` 调用点 |
| G17 | 注册面 10/3117 | 按包扩 |
| G8 | DB | 有 MySQL 再做 |

### 19.5 结论（可执行）

1. **B4 独立轮**：`grep -rn "delete " src/` 审计，统计"经基类指针删除"的调用点，再决定是否加 `virtual ~Object()`。
2. G18e 合并链测试可作为 B4 之后的收尾。
3. 最小世界门更新为 34 条断言，继续作为回归门。

### 19.6 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R24 | **加载器不排序**：顺序由 `order_children` 决定，`load_family` 只按输入顺序挂接并计数 |

### 19.7 证据清单

```
src/object/object.cpp                    addMe / load_family（未修改）
src/object/object_family.h               order_children（未修改）
ai/object-factory/miniworld_test.cpp     34 条运行时断言
ai/object-factory/build_miniworld.ps1    可重复门
```

### 19.8 下一轮

**B4 审计**：统计 `src/` 中 `delete` 的形态（经基类 / 经派生类 / 容器），
给出"是否必须加 virtual dtor"的结论与最小补丁；若确认安全，则改为 `clear()` 或显式类型删除。

---

## Round 020 · B4 审计：虚析构是"潜在"还是"正在发生"

> 日期：2026-12-01 ｜ 命题：Object 无虚析构（B4），现有代码里真的有人在通过基类指针删除吗？
> 结论：**没有**。16 处真实 `delete` 全部经确切类型；B4 是潜在风险，不是现行 bug。

### 20.1 观察：从 49 条命中筛到 16 处真实删除

`grep -rn "delete" src/` 命中 49 行，其中大量是文档/关键字字符串/注释
（`delete/modify`、`KeywordKind::delete_`、`parse_delete` 等）。真实删除 16 处：

| 位置 | 被删类型 | 判定 |
| --- | --- | --- |
| `object.cpp:208` | `ObjectRelation *` | 非多态，✅ |
| `object.cpp:688` | `char[]` | ✅ |
| `relation.cpp:166` | `Orelation *` | 非多态，✅ |
| `task.cpp:79` | `Ctask *` | 确切派生类型 ✅ |
| `keyword_tree.cpp:48,64` | `Ckeyword_node *` | 确切派生类型 ✅ |
| `keyword_node.cpp:17` | `Ckeyword_node *`（vector 元素） | ✅ |
| `keyword_node.cpp:21` | `Ckeyword *` | ✅ |
| `keyword_exec.cpp:630,640` | `Ckeyword_exec *` | ✅ |
| `keyword_context.cpp:34,60` | `Cscope *`（非 Object） | ✅ |
| `keyword_context.cpp:42,91` | `Cfunction *`（非 Object） | ✅ |
| `keyword_sql.cpp:190` | `Csql_table *`（非 Object） | ✅ |
| `keywords.cpp:261` | `Ckeyword *` | ✅ |
| `myMemory.cpp:76` | `char[]` | ✅ |
| `md5.cpp:179` | `char[]` | ✅ |

### 20.2 推演：警告与未定义行为是两件事

编译器的 `-Wdelete-non-virtual-dtor` 是**保守检查**：只要类有多态 + 非虚析构就警告，
即使删除点的静态类型恰好等于动态类型（此时行为是定义的）。

真正的 UB 只有一种情形：

```
Object *p = new Cxxx();   // 静态类型是基类
delete p;                 // 派生析构不执行 -> UB
```

审计结果是：**这种形态在 src/ 中一处都没有**。因此 B4 的准确表述是：

| 问题 | 答案 |
| --- | --- |
| 现在有 UB 吗？ | 没有 |
| 将来可能吗？ | 会——只要有人写 `Object *p = ...; delete p;` |
| 需要立刻改吗？ | 不需要；但应加规则防住 |

### 20.3 证伪：为什么不在本轮加 `virtual ~Object()`

| 方案 | 收益 | 代价 |
| --- | --- | --- |
| 加 `virtual ~Object()` | 彻底消除 UB 可能 | 改变 vtable 布局，全部 3117 类需重编；属 ABI 级变更 |
| 只加规则/注释 | 零风险 | 依赖人守规矩 |
| 本轮结论 | **先加规则**，虚析构留作独立 ABI 变更 | — |

补充证据：本轮最小世界测试里的 `delete` 曾触发该警告，但删除点静态类型是 `Crelation*`，
**行为仍是定义的**——这恰好说明"警告 ≠ 现行 bug"。

### 20.4 缺口与后续

| # | 事项 | 状态 |
| --- | --- | --- |
| B4 | 无虚析构 | **审计完成：潜在**；规则 R25 防现行误用 |
| B4-fix | `virtual ~Object()` | 建议独立变更（全量重编 + 回归） |
| G18e | 行→排序→挂接合并链 | 待做 |
| G17/G8 | 注册面 / DB | 后置 |

### 20.5 结论（可执行）

1. **不改代码**：审计未发现基类指针删除，改动收益不抵 ABI 风险。
2. 新增规则 **R25**：禁止 `delete Object*`；删除必须经确切类型；确需多态删除先改虚析构。
3. B4 在 STATE 中标记为 `audited-latent`，保留到"虚析构 ABI 变更"专项。
4. 下一轮回到功能线：G18e 合并链（行 → `order_children` → `load_family`）。

### 20.6 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R25 | **禁止 delete Object***：删除必须经确切类型；需要多态删除时先加 `virtual ~Object()` |

### 20.7 证据清单

```
src/object/object.h                     Object 声明（无 virtual ~）
src/keywords/keyword_tree.h:18          Ckeyword_node *root
src/keywords/keyword_node.h:25-27       kids / keyword 成员类型
src/keywords/keyword_sql.cpp:185        map<string, Csql_table*>
src/task/task.cpp:75                    Ctask *t
grep 结果                               49 命中 / 16 处真实删除
```

### 20.8 下一轮

**G18e 合并链**：把"族谱行 → `order_children` → `load_family` → 父子双向登记"串成一条运行测试，
验证两步衔接处的顺序与计数不丢。

---

## Round 021 · 族谱合并链：排序 → 挂接 → 再导出

> 日期：2026-12-01 ｜ 命题：G18e 两步链（order_children → load_family）衔接处会不会丢顺序或计数？
> 结论：不会。**45/45 PASS、0 warning**；导出再排序与原顺序完全一致。

### 21.1 观察

新增 11 条断言（总 45）：

| 场景 | 断言 |
| --- | --- |
| 排序 | `order_children("F-1", rows, ord)` 得 3 |
| 挂接 | `load_family(ord, map)` 得 3、missing 0 |
| 族谱形状 | `family.size()==3`、首 `F-1`、尾 `F-3` |
| **再导出** | 从 `family` 反向构造 `FamilyRow` 链，重排得 3 |
| **顺序一致** | 重排结果 == 原 `ord` |
| 缺中间节点 | 挂接 2、missing 1、首节点仍是 `G-1` |

**结果**：build exit 0、**0 warning**、**45/45 PASS、exit 0**。

### 21.2 推演：这条链有两个"守恒量"

| 守恒量 | 由谁保证 | 测试方式 |
| --- | --- | --- |
| 顺序 | `order_children`（nextsibling 链） | 导出后再排序，比较列表相等 |
| 计数 | `load_family`（挂接数 + missing） | 3 = 3 + 0；2 = 2 + 1 |

**再导出相等**是比"顺序看起来对"更强的证据：它同时验证了
"挂接顺序 → family 列表"和"family 列表 → 兄弟链"两个方向。

### 21.3 证伪：缺中间节点会怎样？

| 检查 | 结果 |
| --- | --- |
| 挂接数 | 2（`G-1`、`G-3`） |
| missing | 1（`G-2`） |
| 首节点 | 仍是 `G-1` |
| 顺序 | 保持 `G-1 → G-3`（跳过缺失） |

结论：**缺失不改变相对顺序**，只减少节点并计数——符合 R18（可计数）与 R24（不排序）。

### 21.4 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| G18f | 只有"族谱边"的导出，没有"对象→行"的完整导出 | 下一轮把 payload + 关系行 + 族谱行合并成导出函数 |
| G17 | 注册面 10/3117 | 按包扩 |
| G8 | DB | 有 MySQL 再做 |
| B4-fix | 虚析构 ABI 变更 | 独立专项 |

### 21.5 结论（可执行）

1. **Round 022（G18f）**：实现 `Object::export_rows(...)` —— 输出对象行（payload）、关系行、族谱行三件套，
   与 Round 013/014/015 的加载函数形成"导出 ↔ 加载"闭环。
2. G17 与 G8 继续后置；B4-fix 单独排期。

### 21.6 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R26 | **族谱链必须往返**：排序 → 挂接 → 再导出 → 顺序与原列表相等，才算链路成立 |

### 21.7 证据清单

```
ai/object-factory/miniworld_test.cpp     45 条运行时断言（新增 11 条合并链）
src/object/object_family.h               order_children（未修改）
src/object/object.cpp                    load_family（未修改）
ai/object-factory/build_miniworld.ps1    可重复门
```

### 21.8 下一轮

**G18f 对象导出**：`export_rows` —— 一个对象导出三类行（自身 + 关系 + 族谱），
并用"导出 → 加载 → 再导出"验证相等；这是序列化写侧的收口。

---

## Round 022 · 写侧收口：导出 → 加载 → 再导出

> 日期：2026-12-01 ｜ 命题：G18f 一个对象能否导出三类行，并与加载侧严格对称？
> 结论：能。关系与族谱的"导出 → 加载 → 再导"完全相等；**55/55 PASS、0 warning**。

### 22.1 观察

**新增** `src/object/object_export.h`（header-only，无新 TU）：

| 函数 | 输出 |
| --- | --- |
| `n_object_export::export_relations(src, out)` | `(src.uuid, type, target.uuid)` 行 |
| `n_object_export::export_family(parent, out)` | `(child.uuid, nextsibling.uuid)` 行，按 family 顺序 |
| `n_object_export::export_object_state(o)` | payload JSON（复用 Round 012） |

**配套**：`relation_row.h` 新增纯函数 `relation_type_name(RelationType)`（类型 → 名字）。

**新增断言 10 条（总 55）**：

| 场景 | 断言 |
| --- | --- |
| 关系导出 | 1 条，形状 `(X-1, code, X-2)` |
| 族谱导出 | 2 条边，首边 `Y-1→Y-2`，末边 `Y-2→""` |
| 重新加载 | `attach_rows` 得 1；`load_family` 得 2 |
| 关系再导出 | 1 条，uuid/目标与首次相等 |
| 族谱再导出 | 2 条，首边与原边相等 |

**结果**：build exit 0、**0 warning**、**55/55 PASS、exit 0**。

### 22.2 推演：读写两侧现在严格对称

| 行类型 | 写侧（导出） | 读侧（加载） |
| --- | --- | --- |
| 对象状态 | `export_object_state` → payload | `payload_parse`（Round 013） |
| 关系 | `export_relations` | `attach_rows`（Round 014） |
| 族谱 | `export_family` | `order_children` + `load_family`（Round 015/019） |

对称性不是"函数名对齐"，而是**行结构一致**：两侧都用 `RelationRow` / `FamilyRow`，
所以"导出→加载→再导出"可以直接比较对象相等。

### 22.3 证伪：相等是真的吗？

| 检查 | 结果 |
| --- | --- |
| 关系行字段逐个相等 | ✅ uuid / type / value_uuid |
| 族谱边 nextsibling 相等 | ✅ 首边 |
| 加载计数 | ✅ 1 + 2 |
| 再导出条数 | ✅ 1 + 2 |

**注**：族谱再导出只比较首边字段（末边 §"")，未做全列表逐项比较——已在缺口 G18g 记录，
下一轮可补"全列表比较"。

### 22.4 缺口

| # | 缺口 | 说明 | 下一步 |
| --- | --- | --- | --- |
| G18g | 对象行本身未导出 | `object_insert_sql` 需要 `class_name`，而运行态只知道实例 `name` | 导出函数显式收 `class_name` 参数 |
| G18h | 族谱再导出只比首边 | 全列表比较未做 | 下一轮补齐 |
| G17 | 注册面 10/3117 | — | 按包扩 |
| G8 | DB | — | 有 MySQL 再做 |

### 22.5 结论（可执行）

1. **Round 023（G18g/G18h）**：`export_object_sql(o, class_name)` + 族谱全列表逐项比较，
   把"对象行"纳入往返。
2. `class_name` 由调用方提供——这是当前设计的事实（Object 不存类名），不额外加虚函数。
3. G17/G8 继续后置。

### 22.6 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R27 | **写侧与读侧必须共用同一行结构**；"导出→加载→再导出"相等才算收口 |

### 22.7 证据清单

```
src/object/object_export.h               export_relations / export_family / export_object_state
src/relation/relation_row.h              relation_type_name（新增纯函数）
ai/object-factory/miniworld_test.cpp     55 条运行时断言（新增 10 条）
```

### 22.8 下一轮

**G18g/G18h 收尾**：`export_object_sql(o, class_name)` 输出对象行 SQL；
族谱往返改为**全列表逐项比较**；随后转向 G17 注册面扩展。

---

## Round 023 · 对象行与族谱全表：写侧最后两块拼图

> 日期：2026-12-01 ｜ 命题：G18g/G18h——对象行能否导出？族谱往返能否全表比较？
> 结论：都能。**62/62 PASS、0 warning**；对象行字段与族谱全表逐项相等。

### 23.1 观察

**新增** `export_object_sql(Object *o, const char *class_name)`（`object_export.h`）：

| 输出 | 来源 |
| --- | --- |
| `uuid` / `name` | `o->uuid` / `o->name` |
| `class_name` | **调用方参数**（Object 不存类名） |
| `action` | `o->action` |
| `payload` | `o->payload()` |

**新增断言 7 条（总 62）**：

| 场景 | 断言 |
| --- | --- |
| SQL 前缀 | 以 `INSERT INTO organization` 开头 |
| 字段顺序 | 含 `'Z-1','NodeA','node','Cobject',9,` |
| 族谱全表重载 | `load_family` 得 2 |
| 全表再导出 | 2 条、条数相等 |
| 全表逐项 | `uuid`/`nextsibling` 全部相等 |
| 关系附带 | 导出关系 1 条，`Z-1→Z-2` |

**结果**：build exit 0、**0 warning**、**62/62 PASS、exit 0**。

### 23.2 推演：为什么 `class_name` 必须显式传入

对象身上有三个"身份"字段，职责不同：

| 字段 | 含义 | 例子 |
| --- | --- | --- |
| `uuid` | 全局唯一身份 | 0000…1A |
| `name` | 实例名（可改） | `NodeA` |
| `alias` | 类型别名（构造时设定） | `object` |
| **类名** | 编译期类型 | `Cobject` |

`name` 是**实例**名字，不是**类**名字——重构时 `name` 会被覆盖（Round 013 的 `load_row` 就覆盖过）。
因此导出对象行时必须由调用方（或注册表）给出 `class_name`，不能从 `name` 猜。

**这不是缺陷，是设计事实**：类名属于"工厂侧"知识，实例只持有身份与状态。

### 23.3 证伪：全表比较真的全吗？

| 检查 | 方式 |
| --- | --- |
| 条数 | `fr.size() == fr2.size()` |
| 每条 | 双迭代器逐项比较 `uuid` 与 `nextsibling` |
| 提前失败 | 任一不等即 `same=false`，最后统一断言 |

Round 022 只比首边；本轮补齐为**全表逐项**，G18h 关闭。

### 23.4 缺口

| # | 缺口 | 说明 | 下一步 |
| --- | --- | --- | --- |
| G19 | 类名来源 | 调用方提供，未做"注册表反查" | 可选：uuid→class 登记 |
| G17 | 注册面 10/3117 | 可构造类太少 | 按包扩 |
| G8 | DB | 未接 | 有 MySQL 再做 |
| G20 | 对象行未"读回" | `export_object_sql` 只写不读 | SQL 解析不必要；以 `load_row` 为准 |

### 23.5 结论（可执行）

1. **Round 024（G17）**：按包扩注册——先选 5 个有明确命令类的包，每包一行宏 + 编译门。
2. G19 类名反查暂不做（YAGNI）；G8 继续后置。
3. 最小世界门更新为 62 条断言。

### 23.6 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R28 | **类名不进对象**：`class_name` 由调用方/注册表提供，导出函数显式收参，禁止从 `name` 猜 |

### 23.7 证据清单

```
src/object/object_export.h               export_object_sql（新增）
src/object/object_row.h                  object_insert_sql（复用）
ai/object-factory/miniworld_test.cpp     62 条运行时断言（新增 7 条）
```

### 23.8 下一轮

**G17 注册扩展**：选 5 个命令包（有 `C<name>` 类）加 `REGISTER_OBJECT_CLASS`，
逐包编译门；把"可构造类"从 10 提到 15。

---

## Round 024 · 注册面扩张：10 → 15

> 日期：2026-12-01 ｜ 命题：G17 按包加注册，成本到底在哪？
> 结论：宏是一行，**成本在链接闭包**；5 个包全部编译通过，注册面 15/3117。

### 24.1 观察

**新增注册（5 个包）**：

| 包 | 类 | 基线编译 | 加宏后编译 |
| --- | --- | --- | --- |
| build | `Cbuild` | exit 0 | **exit 0** |
| build | `Cbuild_makefile` | exit 0 | **exit 0** |
| text | `Ctext` | exit 0 | **exit 0** |
| memory | `CmyMemory` | exit 0 | **exit 0** |
| output | `Cdisplay` | exit 0 | **exit 0** |

**注册总数**：10 → **15**（去重后逐个列出：Caction、Cbuild、Cbuild_makefile、Cclass、Ccode、Ccmos、Cmain、CmyMemory、Cmy_sql、Cobject、Ciwant、Cdisplay、Crelation、Cstock_db、Ctext）。

覆盖率：15 / 3117 ≈ **0.48%**。

### 24.2 推演：两段成本

```
加一行宏            -> 编译期：需要 class 定义可见（头文件）
能按名构造并运行    -> 链接期：需要该类所有依赖符号
```

本轮只完成了第一段：**编译通过**不等于"可构造后能运行"。
最小世界当前只链接 `object.cpp + relation.cpp`，新增的 5 个类**没有进运行态验证**——
这是下一步要付的第二段成本。

### 24.3 证伪：注册表干净吗？

| 检查 | 结果 |
| --- | --- |
| 注册总数 | 15 |
| 名称重复 | 无（15 个不同类名） |
| 每个 TU 编译 | 5/5 exit 0 |
| 是否影响既有类 | 未改动其实现，只加宏 |

### 24.4 缺口

| # | 缺口 | 说明 |
| --- | --- | --- |
| G21 | 新注册类未运行验证 | 需要各自链接闭包 |
| G22 | file / interpret 仍未注册 | file 被 stub gate 挡；interpret 无 cpp |
| G17 | 覆盖 0.48% | 继续按包推进 |
| G8 | DB | 无环境 |

### 24.5 结论（可执行）

1. **Round 025 做覆盖率盘点**（中途里程碑）：把"注册面 / 关系能力 / 序列化能力"三张覆盖率表汇总，
   指出下一步该往哪投入。
2. 新类的运行态验证按"依赖少的先来"排：Ctext、Cbuild 优先；Cdisplay 依赖输出较重，放后。
3. file/interpret 继续挂账。

### 24.6 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R29 | **注册的成本在链接闭包，不在宏**：编译通过只完成一半，运行验证要另付依赖成本 |

### 24.7 证据清单

```
src/build/build.cpp              REGISTER_OBJECT_CLASS(Cbuild)
src/build/build_makefile.cpp     REGISTER_OBJECT_CLASS(Cbuild_makefile)
src/text/text.cpp                REGISTER_OBJECT_CLASS(Ctext)
src/memory/myMemory.cpp          REGISTER_OBJECT_CLASS(CmyMemory)
src/output/display.cpp           REGISTER_OBJECT_CLASS(Cdisplay)
```

### 24.8 下一轮

**里程碑盘点（G21）**：注册 15/3117、关系 L3、序列化写读闭环、最小世界 62 断言——
用一张表回答"object-cosmos 现在到哪了、下一步最值的投入是什么"。

---

## Round 025 · 里程碑盘点：人口、关节、记忆

> 日期：2026-12-01 ｜ 命题：G21——object-cosmos 现在到哪了？下一步最值的投入是什么？
> 结论：**机制不缺，缺人口**。注册 15/3133（0.48%），关系与序列化已达 L3，但只覆盖这 15 个类。

### 25.1 度量脚本（先有数，再说话）

新增 `ai/object-factory/census.ps1`，输出可重复指标（本轮实测）：

| 指标 | 数值 |
| --- | ---: |
| 含 .cpp 的包 | **99** |
| 类定义（去重 `C\w+`） | **3,133** |
| `my_init` 实现（去重） | **3,083** |
| 已注册（可按名构造） | **15** |
| **注册覆盖率** | **0.48%** |

### 25.2 人口：15 个可构造类

`Caction Cbuild Cbuild_makefile Cclass Ccmos Ccode Cdisplay Ciwant Cmain Cmy_sql CmyMemory Cobject Crelation Cstock_db Ctext`

### 25.3 关节：关系能力

| 指标 | 数值/状态 | 解读 |
| --- | --- | --- |
| 核心外 `add_relation` 调用点 | **0** | 没有任何包使用关系——它是"框架特性"，不是业务特性 |
| 关系读点（`relation_of`/`relation_source`） | 6 | 全部在本轮新增代码 |
| 反向查询 | 子树内可用 | 无全局名册（R11） |
| 持久化 | 能生成 SQL（3 处引用），**未执行** | 缺 DB 环境 |

### 25.4 记忆：序列化四件套

| 行类型 | 写 | 读 | 运行验证 |
| --- | --- | --- | --- |
| 对象状态（payload） | ✅ | ✅ | ✅ |
| 关系行 | ✅ | ✅ | ✅ |
| 族谱边 | ✅ | ✅ | ✅ |
| 对象行（含 class_name） | ✅ | ✅（load_row） | ✅ |

### 25.5 验证资产

| 类型 | 数量 |
| --- | ---: |
| 最小世界运行断言 | **64**（动态计数，exit 0、0 warning） |
| 纯数据套件 | 8 套：7/7、8/8、23/23、10/10、10/10、9/9、6/6、12/12 |
| 编译门 | 9 个 TU exit 0 + 5 个新包 exit 0 |

**一处修正**：此前 `checks=62` 是硬编码；本轮改为动态计数 `g_checks`，真实数字是 **64**。
度量代码本身也要"可证伪"。

### 25.6 成熟度矩阵（按 Round 001 的 L0–L4）

| 域 | 等级 | 依据 |
| --- | --- | --- |
| 身份/命令 | L2 | name/uuid/alias/action + deal_cmd 壳 |
| 关系 | **L3** | 写/读/反向可用；持久未执行 |
| 序列化 | **L3**（仅 15 类） | 四件套写读闭环；人口受限 |
| 时间/空间 | L1–L2 | Otime 三槽、coord 可用，无运算闭环 |
| 游戏/物理 | L1 | 只有名词与少量参数 |

### 25.7 下一步投入排序（按 ROI）

| 序 | 投入 | 理由 | 成本 |
| --- | --- | --- | --- |
| 1 | **新类运行化**（Ctext/Cbuild 先） | 把"编译通过"变"可运行"，兑现 R29 | 中（每类一次链接闭包） |
| 2 | 注册机械化（批量宏/生成） | 人口 0.48% → 提升 | 低（机械）但收益取决于 1 |
| 3 | DB 适配 | 持久化缺口 | 高（需环境） |
| 4 | B4-fix 虚析构 | 潜在风险 | 高（ABI） |
| 5 | 关系包业务化 | 目前 0 个包使用关系 | 需要真实需求 |

**判断**：先做 1，再做 2；3/4/5 后置。理由是"机制已闭环，瓶颈在人口与每新增人口的链接成本"。

### 25.8 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R30 | **能力盘点用三张表：人口（可构造）、关节（关系）、记忆（序列化）**；机制不缺时，瓶颈在人口与链接成本 |

### 25.9 下一轮

**G21b 新类运行化**：选 `Ctext`（依赖较少）进最小世界，验证 `create_by_name("Ctext")`、
基本动作与序列化，把"注册 15"变成"可运行 16"。

---

## Round 026 · Ctext 运行化：身份壳与能力壳

> 日期：2026-12-01 ｜ 命题：G21b——注册的类能否真的"跑起来"？
> 结论：能，**零链接闭包**；但跑起来的只是"身份壳"，包的能力在同级 worker 里。

### 26.1 观察

`src/text/text.cpp` 只有 33 行：`my_init` + 构造/析构，**没有任何动作**。
把它加入最小世界后：

| 检查 | 结果 |
| --- | --- |
| 链接闭包 | **0 个新桩** |
| 编译 | exit 0，0 warning |
| 运行 | **70/70 PASS**（新增 6 条） |

**新增断言**：`create_by_name("Ctext")` 非空、name、alias、payload 往返、`load_row`、注册表 ≥4。

### 26.2 推演：包内其实有两类类

| 类型 | 例子 | 职责 | 运行化成本 |
| --- | --- | --- | --- |
| **身份壳**（主命令类） | `Ctext` | name/alias + 继承 Object | ≈ 0 |
| **能力壳**（worker） | `Ctext_encode`、`Ctext_split`、`Ctext_line`… | 真正做事的类 | 各自依赖 |

text 包有 8 个类（`Ctext`、`Ctext_action`、`Ctext_attribute`、`Ctext_encode`、`Ctext_line`、
`Ctext_split`、`Ctext_status`、`Ctext_type`），主类只是门面。

**推论**：把 3,133 个类全部"注册"是廉价的（一行宏 + 零依赖），
但"每个类都能运行"不是——那取决于它的兄弟/依赖。

### 26.3 证伪：Ctext 真的能干活吗？

| 问题 | 答案 |
| --- | --- |
| 能构造吗？ | ✅ |
| 能序列化吗？ | ✅ payload + load_row |
| 能执行动作吗？ | ❌ 没有动作表、没有 `deal_cmd` 覆写 |
| 包的能力可用吗？ | ❌ 需要 worker 类 |

所以"运行化 16 类"的准确说法是：**16 个身份壳可构造**；能力覆盖仍按包算。

### 26.4 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| G21c | Cbuild 运行化 | 下一轮（可能拉 build_makefile） |
| G23 | worker 类运行化 | 需要一个包的完整链路（text_encode 等） |
| G17 | 注册面 0.48% | 机械化 |
| G8 | DB | 后置 |

### 26.5 结论（可执行）

1. **Round 027（G21c）**：Cbuild 进最小世界——预计需要 build_makefile 或模板依赖，验证"有能力的类"运行化成本。
2. 注册机械化可以并行推进，但**能力覆盖**要按包统计，别被类计数骗了。
3. 修订 Round 025 的计数口径：注册类数 ≠ 可执行能力数。

### 26.6 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R31 | **主类多是身份壳**：运行化主类 ≠ 运行化包；能力在同级 worker，统计要分开算 |

### 26.7 证据清单

```
src/text/text.cpp                  33 行，仅 my_init + 构造/析构
ai/object-factory/miniworld_test.cpp  70 条断言（新增 6 条 Ctext）
ai/object-factory/build_miniworld.ps1 已加入 text.cpp
```

### 26.8 下一轮

**G21c Cbuild**：把 `build.cpp` 拉进最小世界，实测"有依赖的主类"运行化需要多少闭包。

---

## Round 027 · Cbuild 运行化：动作表为什么零成本

> 日期：2026-12-01 ｜ 命题：G21c——带动作表的主类，运行化要付多少链接闭包？
> 结论：**零**。动作表是头文件数据，`build.cpp` 只有 16 行；主类仍是身份壳。

### 27.1 观察

| 项 | 数值 |
| --- | --- |
| `build.cpp` 行数 | **16** |
| 包含 | `build.h` + `build_action.i` |
| new/delete | 0 |
| 链接闭包 | **0 个新桩** |
| 运行 | **74/74 PASS**（新增 4 条） |

**新增断言**：`create_by_name("Cbuild")`、identity（name/alias）、payload 往返、`load_row`。

### 27.2 推演：动作表是"数据"，不是"代码"

`build_action.i` 定义的是 `Action build_action[]` 数组——纯数据，由 `do_action` 查表执行。
所以：

```
主类 + 动作表   -> 头文件依赖，零链接成本
动作实现        -> 在 worker 类里，才是链接成本
```

这与 Round 026 的 Ctext 结论一致，且更强：**即使有动作表，主类仍可能是空壳**
（`Cbuild` 没有 `deal_cmd` 覆写，也没有动作实现）。

### 27.3 证伪：Cbuild 能执行 build 动作吗？

| 问题 | 答案 |
| --- | --- |
| 能构造/序列化 | ✅ |
| 有动作表数据 | ✅（`build_action[]`） |
| 有 `deal_cmd` 实现 | ❌ |
| 能真的 build | ❌ 实现应在 `build_makefile` 等 worker |

### 27.4 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| G23 | worker 类运行化未测 | 选 `build_makefile` 或 `text_encode`，量出闭包 |
| G17 | 注册面 0.48% | 机械化 |
| G8 | DB | 后置 |
| B4 | 虚析构 | 独立专项 |

### 27.5 结论（可执行）

1. **Round 028（G23）**：worker 运行化——选依赖最少的 worker，实测链接闭包大小，
   回答"注册机械化之后，能力覆盖每提升 1 个包要付多少"。
2. 主类注册可以放心机械化（零成本证据充分）。
3. 统计口径继续分"身份壳 / 能力包"。

### 27.6 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R32 | **动作表是头文件数据**：注册主类不引入链接成本；成本只在 worker 实现 |

### 27.7 证据清单

```
src/build/build.cpp                16 行，仅 my_init + 构造
src/build/build_action.i           动作表（头文件）
ai/object-factory/miniworld_test.cpp  74 条断言（新增 4 条）
ai/object-factory/build_miniworld.ps1 已加入 build.cpp
```

### 27.8 下一轮

**G23 worker 运行化**：把 `build_makefile.cpp`（或 `text_encode.cpp`）拉进最小世界，
统计它带来的新符号/新源文件数量，作为"能力包"成本的第一个样本。

---

## Round 028 · Worker 运行化：编译面不等于链接面

> 日期：2026-12-01 ｜ 命题：G23——真正做事的 worker，运行化要付多少闭包？
> 结论：**这次也是零**。它 include 了整张总头，但只调用自己的数据结构。

### 28.1 观察

| 项 | 数值/结果 |
| --- | --- |
| `build_makefile.cpp` 行数 | 89 |
| 包含 | `build_makefile.h` + **`INCLUDE_ALL_H`（整张总头）** |
| 新增链接符号 | **0** |
| 运行 | **80/80 PASS**（新增 6 条） |

**新增断言的亮点**：不只验证身份，还验证 worker 的**行为**：

| 行为 | 断言 |
| --- | --- |
| `add_define("CC=g++")` | `define_list.size()==1` 且内容相等 |
| `add_block(blk)` | `block_list.size()==1` 且 targets 相等 |
| payload / load_row | 往返成功 |

### 28.2 推演：两个"面"要分开算

| 面 | 由什么决定 | 本例 |
| --- | --- | --- |
| **编译面** | include 了什么 | 整张总头（很宽） |
| **链接面** | 调用了什么符号 | 只有自己的成员（很窄） |

```
INCLUDE_ALL_H 不会增加链接成本；
只有"调用别的包的函数"才会。
```

所以"worker 运行化"的成本模型不是"它包含了多少头"，而是"它调用了多少外部符号"。
`Cbuild_makefile` 只用 `std::list/std::string`，因此零成本。

### 28.3 证伪：行为是真的执行了吗？

| 检查 | 结果 |
| --- | --- |
| define 内容 | `CC=g++` 精确相等 |
| block 字段 | targets/dependents/commands 写入并可读 |
| payload | coord.z 往返 |
| load_row | 名称恢复 |

不是"构造成功"，而是**方法执行后数据变了**——这比 Round 026/027 的身份验证更强一档。

### 28.4 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| G24 | 跨包调用的 worker 未测 | 选一个真正调用别的包的 worker（如 `text_encode` 或 file 相关）量成本 |
| G17 | 注册面 0.48% | 机械化 |
| G8 | DB | 后置 |
| B4 | 虚析构 | 独立专项 |

### 28.5 结论（可执行）

1. **Round 029（G24）**：找一个"调用别的包"的 worker，量它的真实链接闭包；
   若闭包为 N，则可给出"每个能力包平均成本"的第一个可信样本。
2. 主类注册可放心机械化；worker 是否值得运行化，取决于它调用了谁。
3. 继续用"身份 + 行为"两级断言区分验证深度。

### 28.6 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R33 | **编译面 ≠ 链接面**：include 不增加链接成本，调用才增加；worker 成本看外部符号 |

### 28.7 证据清单

```
src/build/build_makefile.cpp        89 行，include INCLUDE_ALL_H
src/build/build_makefile.h          add_define / add_block / display
ai/object-factory/miniworld_test.cpp  80 条断言（新增 6 条，含行为）
ai/object-factory/build_miniworld.ps1 已加入 build_makefile.cpp
```

### 28.8 下一轮

**G24 跨包 worker**：挑一个调用其他包的 worker（优先 `text_encode`），
统计新增源文件/符号数，给出"能力包成本"的实测样本。

---

## Round 029 · 跨包闭包：能力包的成本第一次被量出来

> 日期：2026-12-01 ｜ 命题：G24——跨包 worker 运行化要付多少？
> 结论：**60 个未定义符号、跨 6 个包**。成本来自**继承与调用**，不来自 include。

### 29.1 工具：闭包探针

新增 `ai/object-factory/probe_closure.ps1`：给定源文件列表，链接并统计 `undefined symbol`。

**样本**：`Ccollect_file : public Cfile`（跨包继承）+ `file.cpp` + `path.cpp`。

| 指标 | 结果 |
| --- | ---: |
| 链接 exit | 1（未闭合） |
| **未定义符号** | **60** |
| 涉及包 | ≥6（memory / crc / md5 / display / fileText / replace） |

样本符号（前几个）：

```
n_my_memory::CmyMemory::CmyMemory()
n_my_memory::CmyMemory::allot(unsigned long long, int, int)
n_crc::Ccrc::execute(char*, unsigned char*, unsigned long long, unsigned int*)
n_md5::Cmd5::file(char*)
n_display::Cdisplay::display(...)
n_fileText::CfileText::find_bytes(...)
n_replace::Creplace::replace(...)
```

### 29.2 跨包引用普查（按类名粗测）

| 类 | 包外引用数 | 解读 |
| --- | ---: | --- |
| `Cstock_db` | 117 | 高度复用（待查是哪个包在依赖） |
| `Cmy_sql` | 32 | 中等 |
| `Cfile` | 18 | 文件能力被复用 |
| `Cdisplay` | 17 | 输出能力被复用 |
| `Cpath` | 5 | 少量 |
| `Ctext` / `Ccode` / `Cbuild` | **0** | 无人复用 |

**注意**：这是按类名文本粗测，含少量注释/字符串噪声；趋势可信，绝对值不作精确断言。

### 29.3 推演：成本的两种来源

| 来源 | 例子 | 成本 |
| --- | --- | --- |
| **继承** | `Ccollect_file : Cfile` | 拉入 `Cfile` 及其全部调用（60 符号） |
| **调用** | `Cfile` 调 `CmyMemory/Ccrc/Cmd5/Cdisplay` | 每个被调包都要链接 |

```
include 只影响编译；
继承与调用才影响链接。
```

这与 R33 一致，但更狠：**继承一个"重类"，等于继承它的整条依赖链**。

### 29.4 证伪：60 是真实的吗？

| 检查 | 结果 |
| --- | --- |
| 探针可重复 | 是（脚本参数化） |
| 计数口径 | lld-link 的 `undefined symbol` 行 |
| 是否含测试桩缺失 | 否，缺失都是业务符号 |
| 是否已包含 file/path | 是，仍缺 60 |

### 29.5 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| G25 | file 包闭包未闭合 | 需要补 memory/crc/md5/display/fileText/replace 六个包 |
| G26 | `Cstock_db` 117 引用的来源未查 | 下一轮查清（可能是 my_sql 依赖 stock） |
| G17 | 注册面 0.48% | 机械化 |
| G8 | DB | 后置 |

### 29.6 结论（可执行）

1. **Round 030**：查 `Cstock_db` 的 117 处引用来自哪个包，确认真实依赖方向；
   若成立，说明"数据库能力"是当前最重的跨包耦合点。
2. file 包闭合需要 6 个包，暂不作为下轮目标（成本高、收益窄）。
3. 探针脚本保留，后续每个能力包都用它量"符号账单"。

### 29.7 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R34 | **能力包成本 = 未定义符号集合**；继承一个重类等于继承它的整条依赖链 |

### 29.8 证据清单

```
ai/object-factory/probe_closure.ps1   闭包探针（新增）
src/collect/collect_file.h            Ccollect_file : public Cfile
src/collect/collect_file.cpp          110 行
探针输出                              60 undefined symbols
```

### 29.9 下一轮

**Cstock_db 117 引用溯源**：定位依赖方与调用形态，判断这是"数据库耦合"还是命名噪声。

---

## Round 030 · 引用溯源与勘误：孤岛的边只有四条

> 日期：2026-12-01 ｜ 命题：G26——Cstock_db 的 117 处引用来自哪？
> 结论：**全部来自它自己**。Round 029 的"包外 117"是口径错误；修正后真正的跨包边只有 4 条。

### 30.1 勘误：Round 029 的跨包计数错了

Round 029 用"类名子串不在路径里"判断包外，结果把 `stock\stock_db.cpp` 误判为包外
（因为它不包含 `\stock_db\` 子串）。**117 处引用全部在 `src/stock/stock_db.cpp` 自身**。

正确口径：**按类定义所在的包目录判定**，而不是按类名子串。

### 30.2 修正后的跨包引用表

| 类 | 定义包 | 总引用 | **包外** | 包外位置（样本） |
| --- | --- | ---: | ---: | --- |
| `Cfile` | file | 85 | **18** | algorithm/replace.cpp、class.cpp |
| `Cpath` | path | 23 | **5** | collect/collect_file.cpp |
| `Cdisplay` | output | 17 | **1** | file/file.cpp:330 |
| `Cmy_sql` | my_sql | 83 | **32** | stock/stock_db.cpp |
| `Cstock_db` | stock | 117 | **0** | — |
| `Ctext` / `Ccode` / `Cbuild` / `Crelation` / `Caction` / `Ccollect_file` | — | — | **0** | — |

### 30.3 推论：孤岛之间只有四条边

```
algorithm  --18-->  file  --1-->  display
algorithm  --5 -->  path
collect    --继承--> file  (60 符号)
stock      --32-->  my_sql
```

11 个抽样类里 **7 个包外引用为 0**——这不是偶然，是设计取向：每个包尽量自足，
跨包复用集中在"文件/数据库"这两类基础能力上。

### 30.4 证伪：这几条边是真的吗？

| 边 | 证据 |
| --- | --- |
| algorithm → file | 18 处，`replace.cpp:326/363` 等 |
| algorithm → path | 5 处，`collect_file.cpp:75/81` |
| file → display | 1 处，`file.cpp:330` |
| stock → my_sql | 32 处，`stock_db.cpp:53/94` |

另：`stock_db.h` 声明 `class Cstock_db : public Object`，但对 `Cmy_sql` 的 32 处引用说明它是**组合**关系
（持有 `Cmy_sql *my_sql`），不是继承——与 Round 029 的"继承重类"样本不同。

### 30.5 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| G27 | 只抽样了 11 个类 | 全量跨包依赖普查（所有 `C\w+`） |
| G25 | file 闭包未闭合 | 需 memory/crc/md5/display/fileText/replace |
| G17 | 注册面 0.48% | 机械化 |
| G8 | DB | 后置 |

### 30.6 结论（可执行）

1. **Round 031**：把"包外引用"做成全量普查脚本（类 → 定义包 → 包外引用），输出前 20 条跨包边；
   这是"世界连接图"的第一版。
2. Round 029 的 60 符号结论**不受影响**（那是链接探针，不是引用计数）。
3. `Cstock_db` 不再作为耦合热点；真正的热点是 `Cmy_sql`（被 stock 依赖 32 处）。

### 30.7 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R35 | **度量口径要先自证**：包外引用按"定义所在包目录"判定，不能按类名子串；错口径比没数据更危险 |

### 30.8 证据清单

```
src/stock/stock_db.cpp              117 处全部自引用
src/stock/stock_db.h:8              class Cstock_db : public Object
src/algorithm/replace.cpp:326,363   Cfile 引用
src/collect/collect_file.cpp:75,81  Cpath 引用
src/file/file.cpp:330               Cdisplay 引用
src/stock/stock_db.cpp:53,94        Cmy_sql 引用
```

### 30.9 下一轮

**全量跨包依赖普查（G27）**：对所有类做"定义包 → 包外引用"统计，输出世界连接图 Top 20，
并用它回答"哪些包是枢纽、哪些是孤岛"。

---

## Round 031 · 世界连接图：26 个包有边，73 个孤岛

> 日期：2026-12-01 ｜ 命题：G27——99 个包之间到底怎么连？
> 结论：**99 个包里只有 26 个参与跨包引用，全部边只有 29 条，最大权重 4**。

### 31.1 方法

新增 `ai/object-factory/dep_graph.js`（可重复）：

1. 扫所有 `.h`，用 **严格定义**正则 `class\s+(C\w+)\s*(?::|\{)` 建立"类 → 定义包"；
2. 扫所有 `.cpp`，抽取 `C\w+` 标识符集合（按文件去重）；
3. 标识符命中且定义包 ≠ 文件所在包 → 记一条边 `from -> to`，权重 = (文件, 类) 对数；
4. 输出 `dependency_edges.json`。

### 31.2 结果

| 指标 | 数值 |
| --- | ---: |
| 类定义（严格） | 3,146 |
| 扫描文件 | 6,292 |
| **有跨包边的包** | **26**（99 个中的 26%） |
| **不同边数** | **29** |
| 最大边权重 | **4**（keywords → code） |

**Top 边**：

| 权重 | 边 | 样本 |
| ---: | --- | --- |
| 4 | keywords → code | `keywords.cpp:CcodeKnowledge` |
| 2 | algorithm → file | `insert.cpp:Cfile` |
| 2 | code → file | `code_vcs_odb.cpp:CfileHash` |
| 2 | file → math | `file.cpp:Ccrc` |
| 2 | file → algorithm | `file.cpp:Creplace` |
| 2 | math → file | `sha.cpp:Cfile` |

**枢纽（入度）**：file 8、code 4、object 3、path 3、make/math/algorithm/uuid 各 2。
**出度最高**：file 7、keywords 7、algorithm 4、class 4、code 4。

### 31.3 推演：低耦合 + 有环

| 事实 | 含义 |
| --- | --- |
| 73/99 包零跨包引用 | 绝大多数包是**孤岛**，"万物互联"在代码层尚未发生 |
| 最大权重 4 | 耦合很**弱**，没有强依赖中心 |
| file ↔ math、file ↔ algorithm 双向 | 存在**环**，没有严格分层 |
| file 入度 8 / 出度 7 | 唯一同时"被依赖多、依赖别人也多"的包 |

```
世界不是一张网，是一堆岛 + 一个港口（file）+ 一条数据库航线（stock→my_sql）。
```

### 31.4 证伪：第一版统计错在哪？

首版用 `class\s+(C\w+)`（不要求 `:` 或 `{`），把**前置声明**当成了定义：
例如 `code.cpp:Cpath` 被记成 `code -> object`（因为 object 包某头文件里有 `class Cpath;` 前置声明）。

| 版本 | 边数 | 包数 | 错误样本 |
| --- | ---: | ---: | --- |
| 粗版 | 31 | 28 | `code->object`（应为 code->path） |
| 严格版 | **29** | **26** | 已修正 |

再次验证 R35：**口径错，数据越"丰富"越危险**。

### 31.5 缺口

| # | 缺口 | 说明 |
| --- | --- | --- |
| G28 | 标识符计数含注释/字符串噪声 | 权重是上界，不是精确调用数 |
| G29 | 无函数级粒度 | 只知道"引用了类"，不知道"调了哪个方法" |
| G30 | 73 个孤岛未抽样验证 | 需要抽 3 个确认真的零边 |
| G25 | file 闭包未闭合 | 60 符号仍未补 |

### 31.6 结论（可执行）

1. **Round 032（G30）**：从 73 个孤岛中抽 3 个（如 math 的孤儿子包、home、keywords 之外的域包），
   手工核对零跨包引用，验证普查的准确率。
2. 若抽样通过，则"孤岛率 74%"可作为后续设计的基线：新能力应优先**包内自足**。
3. 连接图产物 `dependency_edges.json` 保留，后续每轮可重算对比。

### 31.7 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R36 | **图谱统计三要素**：严格定义（排除前置声明）、按类去重、按包聚合；三者缺一都会失真 |

### 31.8 证据清单

```
ai/object-factory/dep_graph.js             普查脚本（新增）
ai/object-factory/dependency_edges.json    29 条边（新增）
src/keywords/keywords.cpp                  CcodeKnowledge（权重 4）
src/file/file.cpp                          Ccrc / Creplace / Cdisplay / Cpath / Ctext_line
src/math/sha.cpp                           Cfile
```

### 31.9 下一轮

**G30 孤岛抽样**：抽 3 个"零跨包引用"的包，人工核对是否真的没有外部依赖；
用准确率给这份连接图定可信度。

---

## Round 032 · 孤岛抽样：两个口径，一个真孤岛

> 日期：2026-12-01 ｜ 命题：G30——74 个"类引用孤岛"真的没有外部依赖吗？
> 结论：**不是**。按 include 口径只剩 **1 个**真孤岛（deploy）；类计数严重低估耦合。

### 32.1 方法：再加一层边

Round 031 只统计 `C\w+` 类引用。本轮增加**头文件边**：解析 `#include "pkg/..."`，
排除万能依赖 `object` 与聚合头 `all`，得到"声明式依赖"图。

### 32.2 结果

| 口径 | 孤岛数（99 个有 cpp 的包） |
| --- | ---: |
| 类引用（Round 031） | **74** |
| 头文件（排除 object/all） | **1** |
| 两者都孤岛 | **1**（deploy） |
| 类孤岛但仍有 include 边 | **73** |

### 32.3 三个样本：为什么口径差这么多

| 包 | include 边 | 实际使用 | 结论 |
| --- | --- | --- | --- |
| relation | `bit/bits_def.h`、`action/action_type.h` | `BIT0…BIT5` 宏、`Action` 表 | **真依赖**，类口径看不到 |
| build | `bit/bits_def.h`、`action/action_type.h` | 未发现 `BIT` 使用（仅枚举类名） | **声明未使用**（可能死 include） |
| http | `uri/uri.h` | `Curi uri;` | 真依赖（类引用，已在图中） |

**两种误差方向都存在**：

```
类口径漏掉"宏/枚举/函数"依赖  -> 高估孤岛
头文件口径包含"未使用 include"  -> 低估孤岛
```

### 32.4 真孤岛：deploy

| 项 | 数值 |
| --- | ---: |
| cpp 文件 | 40 |
| 头文件 | 40+ |
| 外部 include | **0**（只有自身 + object） |
| 类引用外部 | 0 |

deploy 是一个**完全自足的世界**：40 个源文件只互相包含。它不是"没写依赖"，
而是这个域被设计成闭合的——值得作为新域包的模板（见下一轮）。

### 32.5 推演：依赖有三层

| 层 | 载体 | 例子 | 被测到吗 |
| --- | --- | --- | --- |
| 类引用 | `C\w+` 标识符 | `Cfile` | ✅ Round 031 |
| 非类符号 | 宏/枚举/自由函数 | `BIT0`、`Action` | ❌ 类口径漏 |
| 头文件 | `#include` | `bit/bits_def.h` | ✅ 本轮 |

所以"孤岛率"没有唯一答案，取决于口径。**报孤岛率必须同时报口径**。

### 32.6 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| G31 | 宏/枚举级依赖无自动统计 | 可近似用 include 边 + 使用抽样 |
| G32 | deploy 的自足模式未分析 | 下一轮拆解 |
| G25 | file 闭包未闭合 | 后置 |
| G8 | DB | 后置 |

### 32.7 结论（可执行）

1. **Round 033（G32）**：拆解 deploy 的 40 文件结构，提炼"自足域包"的构造模板
   （命名、文件拆分、无外部依赖的边界）。
2. 修订 Round 031 的表述：74 是"类引用孤岛"，不是"孤岛"。
3. 后续统计默认双口径：类引用 + include。

### 32.8 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R37 | **依赖有三层**：类引用、非类符号、头文件；孤岛判定至少双口径，单口径必误判 |

### 32.9 证据清单

```
src/relation/relation_action.h:16-21   BIT0..BIT5（宏依赖）
src/build/build_action.h:3-4           include bit/action（未使用 BIT）
src/http/http.h:12                     Curi uri（类依赖）
src/deploy/*                           40 cpp，自足 include
ai/object-factory/dependency_edges.json 29 条类引用边
```

### 32.10 下一轮

**G32 deploy 自足世界**：统计其文件/类结构，抽取"新域包模板"，回答"一个域要多少文件才算自足"。

---

## Round 033 · deploy 自足世界：零依赖因为零行为

> 日期：2026-12-01 ｜ 命题：G32——deploy 的 40 个文件凭什么完全自足？
> 结论：**因为它什么也不做**。40 个类全是身份壳，无动作、无注册、每文件 31 行。

### 33.1 结构 census

| 指标 | 数值 |
| --- | ---: |
| 文件 | **80**（40 .h + 40 .cpp） |
| 总行数 | **2,080** |
| 每 cpp 行数 | **31（全部相同）** |
| 类 | **40**，全部 `:public Object` |
| 动作表 | **0** |
| 注册 | **0** |
| 方法定义 | 每个 cpp 恰好 1 个 `my_init` |

### 33.2 模板样本（deploy_car）

```cpp
class Cdeploy_car :public Object
{
public:
	Cdeploy_car(); ~Cdeploy_car();
	int my_init(void *p=nullptr);
	size_t my_size() { return sizeof(Cdeploy_car); }
};
// my_init: name="Cdeploy_car"; alias="deploy_car"; return 0;
```

26 行的身份壳 + 5 行测试壳 = 31 行，与 Round 026 的 `Ctext` 完全同构。

### 33.3 推演："自足"有两种

| 类型 | 例子 | 依赖 | 原因 |
| --- | --- | --- | --- |
| **词汇表包** | deploy | 0 | 只有名词，没有行为 |
| **能力包** | file | 60 符号 | 有行为，行为调用别的包 |

```
零依赖可能不是设计得好，而是根本没做事。
```

这修正了 Round 032 的浪漫解读：deploy 的"自足"是**名词的集合**，不是"完整的域"。

### 33.4 域包模板（词汇表级）

| 步骤 | 内容 |
| --- | --- |
| 1 | 每个名词一个 `.h/.cpp` 对 |
| 2 | 类名 `C<domain>_<noun>`，基类 `Object` |
| 3 | `my_init` 设 name/alias，`return 0` |
| 4 | 文件尾加 `//#define <TAG>_TEST 0//1` 与测试壳 |
| 5 | 可选：`REGISTER_OBJECT_CLASS`（deploy 一个都没加） |

2,080 行换 40 个名词——这是作者"先命名、后实现"的具体形态（AGENTS.md 第 10 节）。

### 33.5 证伪：真的没有隐藏逻辑吗？

| 检查 | 结果 |
| --- | --- |
| 方法定义 | 每个 cpp 仅 `my_init` |
| 动作表文件 | 0 |
| 枚举 | 0 |
| 跨包 include | 0 |
| 注册 | 0 |

### 33.6 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| G33 | deploy 40 类未注册 | Round 034：机械化注册，验证"批量宏"成本 |
| G34 | 词汇表包无任何可执行语义 | 需要时再加 worker，不假装能干活 |
| G25 | file 闭包 | 后置 |
| G8 | DB | 后置 |

### 33.7 结论（可执行）

1. **Round 034（G33）**：用脚本给 40 个 deploy cpp 各加一行 `REGISTER_OBJECT_CLASS`，
   逐包编译门；把注册面 15 → 55，实测"机械化"的真实成本。
2. 注册后这些类仍只是"可构造的名词"——**不宣称能力**。
3. 词汇表模板写入技能卡，供新域包复用。

### 33.8 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R38 | **自足 ≠ 完整**：零依赖可能因为零行为；能力包的依赖由行为决定 |

### 33.9 证据清单

```
src/deploy/               80 文件、2,080 行、40 类
src/deploy/deploy_car.h   26 行身份壳
src/deploy/deploy_car.cpp 31 行（含测试壳）
每 cpp 方法定义           仅 my_init（40/40）
注册                       0
```

### 33.10 下一轮

**G33 机械化注册**：给 deploy 的 40 个 cpp 批量加注册宏，编译并统计成本
（文件数、行数、耗时），把"注册机械化"从口号变成实测。

---

## Round 034 · 机械化注册：40 个类，一次脚本

> 日期：2026-12-01 ｜ 命题：G33——批量注册的真实成本是多少？
> 结论：**40 个文件、每人一行、幂等、编译 40/40、运行 84/84**。成本低到可以忽略。

### 34.1 工具与执行

新增 `ai/object-factory/register_batch.ps1`（幂等）：

| 步骤 | 结果 |
| --- | --- |
| 首次执行 | `added=40, skipped=0, no_my_init=0` |
| 二次执行 | `added=0, skipped=40`（幂等） |
| 注册总数 | **15 → 55** |
| 逐文件编译 | **40/40 exit 0** |
| 最小世界运行 | **84/84 PASS** |

**运行断言（新增 4 条）**：`Cdeploy_car` 可构造、`Cdeploy_missile` 可构造、
`Cdeploy_car` 身份正确、`class_count() >= 46`（6 个基础类 + 40 deploy）。

### 34.2 成本表

| 成本项 | 数量 |
| --- | ---: |
| 修改文件 | 40 |
| 每文件新增行 | 1 |
| 脚本执行 | 1 次 |
| 编译失败 | 0 |
| 运行失败 | 0 |
| 回归 | 0（最小世界从 80→84 断言全绿） |

对比 Round 029 的"能力包"：`collect_file` 一个类就要 60 个符号。
**注册一个名词 ≈ 一行；注册一个动词 ≈ 一条依赖链。**

### 34.3 证伪：40 个类真的可用了吗？

| 检查 | 结果 |
| --- | --- |
| 可构造 | ✅ 40/40（脚本保证） |
| 有身份 | ✅ name/alias |
| 有动作 | ❌ 0 个动作表 |
| 有行为 | ❌ 每文件仅 `my_init` |

所以这是"**40 个可构造的名词**"，不是"40 项部署能力"——与 R38 一致。

覆盖率更新：**55 / 3,146 ≈ 1.75%**（Round 025 时为 0.48%）。

### 34.4 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| G35 | 名词/动词比例未知 | 下一轮统计"只会说名字的类"占比 |
| G25 | file 闭包 | 后置 |
| G8 | DB | 后置 |
| B4 | 虚析构 | 后置 |

### 34.5 结论（可执行）

1. **Round 035（G35）**：统计 3,146 个类中"仅 my_init/构造/析构"的名词类占比，
   回答"宇宙里多少是名字、多少是动作"。
2. 机械化注册可作为常规操作（脚本已具备幂等性），但**不再作为单独的推演命题**。
3. 覆盖率口径固定为"注册类/类定义"。

### 34.6 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R39 | **机械化注册可行**：幂等脚本 + 编译门 + 运行抽样；剩余成本全在能力实现 |

### 34.7 证据清单

```
ai/object-factory/register_batch.ps1      批量注册（幂等）
src/deploy/*.cpp                          40 处 REGISTER_OBJECT_CLASS
ai/object-factory/build_miniworld.ps1     + deploy 40 源文件
ai/object-factory/miniworld_test.cpp      84 条断言
```

### 34.8 下一轮

**G35 名词/动词普查**：对每个类统计其 cpp 中的方法定义数量，区分"名词类"与"动词类"，
给出全库比例与 Top 动词包。

---

## Round 035 · 名词与动词：84% 的类只会说名字

> 日期：2026-12-01 ｜ 命题：G35——3,146 个类里，多少只是名词？
> 结论：**83.9% 是名词**（仅 `my_init`/构造/析构）；动词集中在 5 个引擎包。

### 35.1 方法

扫所有 `.cpp` 的 `C\w+::\w+` 方法定义；排除生命周期（`my_init`、构造、析构）后：

- **名词类**：动词数 = 0；
- **动词类**：至少 1 个非生命周期方法。

### 35.2 结果

| 指标 | 数值 |
| --- | ---: |
| 有实现的方法所属类 | **3,136** |
| **名词类** | **2,631（83.9%）** |
| 动词类 | 505（16.1%） |

```
宇宙里 84% 是词汇，16% 是动作。
```

### 35.3 动词最多的类

| 方法数 | 类 | 包 | 样本方法 |
| ---: | --- | --- | --- |
| **109** | `Cstock_db` | stock | verify_id_first/second/cmd |
| 52 | `CcodeParser` | code | peek / accept_punct / accept_word |
| 38 | `Ccode_vcs` | code | sync_repo / run / cmd_help |
| 32 | `Ccode` | code | init_file / set_package_action |
| 32 | `Cfile` | file | is_exist / f_append / f_size |
| 27 | `Ccode_tree` | code | is_word / in_list / is_type |
| 25 | `Cmy_sql` | my_sql | connect / query / get |

### 35.4 动词最多的包

| 方法数 | 包 | 类数 | 名词 | 动词类 |
| ---: | --- | ---: | ---: | ---: |
| **342** | keywords | 271 | **1** | **270** |
| 326 | code | 95 | 65 | 30 |
| 162 | math | 67 | 9 | 58 |
| 116 | stock | 3 | 1 | 2 |
| 73 | file | 8 | 0 | 8 |
| 55 | hardware | 27 | 20 | 7 |

**两个极端**：

- `keywords`：271 个类里 270 个是动词——每个关键字一个类，解释器即语法；
- `deploy`：40 个类全是名词（Round 033）。

### 35.5 推演：名词/动词比是更可信的成熟度指标

| 指标 | 能说明什么 | 不能说明什么 |
| --- | --- | --- |
| 类计数（3,146） | 词汇量 | 能力 |
| 注册数（55） | 可构造性 | 能力 |
| **动词数（505 类）** | **能力分布** | 运行时是否可用 |

结合 Round 025 的"人口/关节/记忆"：人口看名词，关节/记忆看动词。
**下一步该投的不是登记更多名词，而是让动词类跑起来。**

### 35.6 证伪：83.9% 会不会高估？

| 偏差来源 | 方向 | 说明 |
| --- | --- | --- |
| 头文件内联方法（如 `my_size`） | 低估动词 | 未计入 |
| 宏生成方法 | 低估动词 | 无法静态识别 |
| 只声明未实现的类 | 未计入（分母只含有实现的类） | 不改变结论 |
| 生命周期之外的"数据访问器" | 可能算动词 | 偏保守 |

结论方向可信：**名词占绝对多数**。

### 35.7 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| G36 | 动词类的运行化比例未知 | 抽样 `Cfile` 或 `Ccrc` 做运行验证 |
| G25 | file 闭包 60 符号 | 后置 |
| G8 | DB | 后置 |
| G37 | 头文件内联方法未统计 | 可补另一口径 |

### 35.8 结论（可执行）

1. **Round 036（G36）**：选一个动词类（优先 `Ccrc`，依赖少）进最小世界，验证"动词可运行"。
2. 统计口径固定：名词/动词按 cpp 方法定义、排除生命周期；内联另记。
3. 引用本结论时注明"分母 = 3,136 个有实现的类"。

### 35.9 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R40 | **成熟度看动词不看名词**：名词 84% 是作者风格；能力集中在动词类与动词包 |

### 35.10 证据清单

```
ai/object-factory/verb_noun.json    统计产物（Top 50）
src/stock/stock_db.cpp              Cstock_db 109 个方法
src/keywords/                       271 类 / 270 动词类
src/deploy/                         40 名词类
```

### 35.11 下一轮

**G36 动词可运行**：`Ccrc`（math 包，22 方法、依赖少）进最小世界，
验证"动词类"能被构造并执行真实计算，补齐"名词可构造 / 动词可运行"的两级验证。

---

## Round 036 · 动词可运行：Ccrc 算出了标准向量

> 日期：2026-12-01 ｜ 命题：G36——动词类能否被构造并执行真实计算？
> 结论：能。**CRC-32 标准向量 0xCBF43926 命中**；90/90 PASS，零新增依赖。

### 36.1 观察

| 项 | 结果 |
| --- | --- |
| 注册 | `REGISTER_OBJECT_CLASS(Ccrc)`（crc.cpp 一行） |
| 新增链接依赖 | **0**（crc.cpp 只包含 crc.h） |
| 运行 | **90/90 PASS**（新增 6 条） |

**新增断言**：

| 断言 | 期望 |
| --- | --- |
| `create_by_name("Ccrc")` | 非空 |
| `crc32("123456789")` | `0xCBF43926`（CRC-32/ISO-HDLC 标准向量） |
| `crc16_modbus("123456789")` | `0x4B37` |
| `crc8_maxim("123456789")` | `0xA1` |
| `execute("crc32", ...)` | 返回 0，输出 `0xCBF43926` |
| `execute("no_such", ...)` | 返回 **-1** |

### 36.2 推演：名词验证 vs 动词验证

| 层级 | 断言形态 | 例子 | 能证明什么 |
| --- | --- | --- | --- |
| 名词 | 能构造、有身份 | Ctext / deploy | 词汇存在 |
| 行为 | 方法执行后数据变化 | add_define / add_block | 逻辑在跑 |
| **计算** | **外部标准向量** | CRC-32 = 0xCBF43926 | **结果是正确的** |

前两级是自证（自己和自己比），第三级是**外部锚点**——没有它，任何"跑通"都可能在算错。

### 36.3 证伪：向量是硬编码的吗？

| 检查 | 结果 |
| --- | --- |
| 向量来源 | CRC-32/ISO-HDLC、CRC-16/MODBUS、CRC-8/MAXIM 的国际标准 check 值 |
| 是否由被测代码生成 | 否，硬编码在测试里 |
| 三条向量互相独立 | 是（不同多项式/宽度） |
| 错误路径 | 未知函数名返回 -1 |

三条不同宽度的向量同时命中，说明实现不是"碰巧对"。

### 36.4 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| G37 | 只测了 3/22 个 CRC 变体 | 下一轮用标准向量矩阵补测 |
| G38 | 其他动词包（keywords/code/file）未做计算验证 | 按包抽样 |
| G25 | file 闭包 | 后置 |
| G8 | DB | 后置 |

### 36.5 结论（可执行）

1. **Round 037（G37）**：用标准向量矩阵补测 CRC-8/ROHC、CRC-16/CCITT-FALSE、CRC-32/MPEG-2 等，
   若发现不一致，按 AGENTS 记录为缺陷（可能是真实 bug）。
2. 动词验证一律优先找**外部权威向量**；找不到才退化为性质测试。
3. 最小世界门更新为 90 条断言。

### 36.6 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R41 | **动词验证用外部标准向量**：计算类必须对权威 check 值，不能只自证"能跑" |

### 36.7 证据清单

```
src/math/crc.cpp                  REGISTER_OBJECT_CLASS(Ccrc)
src/math/crc.h                    22 个 CRC 方法
ai/object-factory/miniworld_test.cpp  90 条断言（新增 6 条）
ai/object-factory/build_miniworld.ps1 + math/crc.cpp
```

### 36.8 下一轮

**G37 CRC 向量矩阵**：补测 CRC-8/ROHC、CRC-16/CCITT-FALSE、CRC-32/MPEG-2 等，
用"权威向量矩阵"给这 22 个变体建立可信度基线；发现不一致即记缺陷。

---

## Round 037 · CRC 向量矩阵：15 个变体零偏差

> 日期：2026-12-01 ｜ 命题：G37——参考实现能否通过标准 check 值矩阵？
> 结论：**15/15 全过，累计 18/21 个变体已验证**。这是本库第一个"外部正确性"判决。

### 37.1 矩阵

测试串固定为 `\"123456789\"`，对照各算法的国际标准 check 值：

| 变体 | 期望 | 结果 |
| --- | --- | --- |
| crc4_itu | 0x7 | ✅ |
| crc5_itu | 0x07 | ✅ |
| crc6_itu | 0x06 | ✅ |
| crc7_mmc | 0x75 | ✅ |
| crc8 | 0xF4 | ✅ |
| crc8_itu | 0xA1 | ✅ |
| crc8_rohc | 0xD0 | ✅ |
| crc16_ibm | 0xBB3D | ✅ |
| crc16_usb | 0xB4C8 | ✅ |
| crc16_ccitt | 0x2189 | ✅ |
| crc16_ccitt_false | 0x29B1 | ✅ |
| crc16_x25 | 0x906E | ✅ |
| crc16_xmodem | 0x31C3 | ✅ |
| crc16_dnp | 0xEA82 | ✅ |
| crc32_mpeg_2 | 0x0376E6E7 | ✅ |

加上 Round 036 的 crc32(0xCBF43926)、crc16_modbus(0x4B37)、crc8_maxim(0xA1)：
**18 / 21 个变体已验证**（85.7%）。未测：crc5_epc、crc5_usb、crc16_maxim。

### 37.2 推演：为什么"零缺陷"也是结论

| 结果形态 | 含义 |
| --- | --- |
| 找到缺陷 | 实现有问题，可修 |
| **零缺陷 + 覆盖矩阵** | **该范围可信**，且知道哪里没覆盖 |

关键在"矩阵"：只测 3 个说"CRC 没问题"是吹牛；测 18/21 并列出剩余 3 个，才是证据。

### 37.3 证伪：会不会是测试抄错？

| 检查 | 结果 |
| --- | --- |
| 向量来源 | 各算法公开 check 值（不同多项式/宽度/反射/异或） |
| 是否覆盖不同宽度 | 4/5/6/7/8/16/32 位 |
| 是否覆盖不同 refin/xorout | 是（itu/rohc/x25/dnp 等） |
| 是否由被测代码生成 | 否 |
| 全部同时命中 | 概率上不可能是巧合 |

### 37.4 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| G39 | 剩 3 个变体未测 | 下一轮补齐并收口 CRC 矩阵 |
| G38 | 其他动词包（Cmd5/Csha/keywords）未做向量验证 | 按包抽样 |
| G25 | file 闭包 | 后置 |
| G8 | DB | 后置 |

### 37.5 结论（可执行）

1. **Round 038（G39/G38）**：补齐 crc5_epc/crc5_usb/crc16_maxim（若有标准值），
   再抽一个动词包（`Cmd5` 或 `Csha`）做已知摘要验证。
2. 此后"某包可运行"必须附"覆盖矩阵"，禁止只报总数。
3. 最小世界门更新为 105 条断言。

### 37.6 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R42 | **无缺陷也要报覆盖矩阵**：验证结论必须带"测了什么/没测什么"，未覆盖不得默认正确 |

### 37.7 证据清单

```
src/math/crc.cpp                  21 个 CRC 变体
ai/object-factory/miniworld_test.cpp  105 条断言（新增 15 条矩阵）
check_crc 辅助                   失败时打印 got/expect
```

### 37.8 下一轮

**G39 矩阵收口 + 摘要抽样**：补 crc5_epc/crc5_usb/crc16_maxim；
再验证 `Cmd5`/`Csha` 的标准摘要（如 md5(\"abc\")=900150983cd24fb0d6963f7d28e17f72）。

---

## Round 038 · CRC 收口与 MD5 验证：SHA 被 file 包污染

> 日期：2026-12-01 ｜ 命题：G39——补齐矩阵，并抽样摘要类。
> 结论：**CRC 21/21 全部验证**、MD5 标准摘要命中；但 SHA 因"文件重载依赖 Cfile"无法进最小世界（新缺陷 B6）。

### 38.1 CRC 矩阵收口

补测 3 个变体：

| 变体 | 期望 | 结果 |
| --- | --- | --- |
| crc5_epc | 0x00 | ✅ |
| crc5_usb | 0x19 | ✅ |
| crc16_maxim | 0x44C2 | ✅ |

**21 / 21 个变体全部通过**（100%），覆盖 4/5/6/7/8/16/32 位。

### 38.2 MD5 标准摘要

| 断言 | 结果 |
| --- | --- |
| `cmd5->str("abc", out, 16)` | `900150983cd24fb0d6963f7d28e17f72` ✅ |
| `cmd5->str("abc")`（一次性 `md5_result`） | 同上 ✅ |
| `create_by_name("Cmd5")` | ✅ |

### 38.3 发现 B6：SHA 的文件重载把 file 包拖进来

`sha.cpp` 的文件版重载（`sha224(char* filename)` 等）内部使用 `Cfile`。
链接 `sha.cpp` 时报 4 个未定义符号：

```
n_file::Cfile::Cfile()
n_file::Cfile::f_read(char*)
n_file::Cfile::~Cfile()
vtable for n_file::Cfile   (补桩后才暴露)
```

尝试用桩补 `Cfile` 的构造/析构/f_read，结果又拖出 `CmyMemory` 构造/析构与 **Cfile vtable**
（vtable 需要 file.cpp 里所有虚函数实现）。

**结论**：只要一个"纯计算类"带了**文件便利重载**，它就和 file 包的整条依赖链绑死。

### 38.4 推演：计算与 I/O 应该分层

| 设计 | 后果 |
| --- | --- |
| 计算类内直接提供 `sha256(char *filename)` | 计算类依赖文件系统（Cfile） |
| 计算类只提供 `sha256(msg, len, digest)`，文件读取交给 file 包 worker | 计算类零依赖 |

这不是实现 bug，是**分层缺陷**：便利 API 让底层包污染上层包。
建议（未实施）：把文件版摘要移到 file 包的 worker，或放进独立的 `digest_file` 包。

### 38.5 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| B6 | SHA 依赖 Cfile（设计缺陷） | 记缺陷；修法需移动 API，暂不动 |
| G25 | file 包闭包（60 符号） | 下一轮尝试收口，解锁 SHA/Cfile |
| G38 | 其他动词包（keywords） | 后置 |
| G8 | DB | 后置 |

### 38.6 结论（可执行）

1. **Round 039（G25）**：用探针逐个补 file 包依赖（memory/display/fileText/replace），
   目标让 `file.cpp` 进最小世界并跑通 `is_exist` 之类简单方法；这会同时解锁 SHA。
2. B6 记录在案，不擅自重构（涉及 API 迁移）。
3. 最小世界门更新为 **111** 条断言。

### 38.7 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R43 | **便利重载会拖入重包**：计算类内的文件/网络重载会让它绑定 I/O 包；计算与 I/O 必须分层 |

### 38.8 证据清单

```
src/math/sha.cpp:40-53       文件版 sha224/256 使用 Cfile
src/math/md5.cpp             md5(abc) 标准摘要通过
src/math/crc.cpp             21 个变体全部验证
ai/object-factory/miniworld_test.cpp  111 条断言
```

### 38.9 下一轮

**G25 file 包闭包**：按探针结果逐个补依赖（memory / display / fileText / replace），
让 `file.cpp` 进入最小世界；成功后 SHA 的文件重载也自动解锁。

---

## Round 039 · file 包闭包闭合：60 → 0

> 日期：2026-12-01 ｜ 命题：G25——file 包能否进入最小世界？
> 结论：能。**25 个源文件、0 未定义符号、115/115 PASS**，并且跑的是真实文件系统。

### 39.1 收敛过程（每轮只补缺失类）

| 阶段 | 新增源文件 | 未定义符号 |
| --- | --- | ---: |
| 初始（file+path） | — | **60** |
| + memory/display/fileText/fileMeta/text_line/replace/insert | 7 | 53 |
| + fileDir/fileHash/filePath/fileAllot | 4 | 27 |
| + text_split/find/locate | 3 | **7** |
| 合计 | **25 个源文件** | **0** |

最终链接集合：25 个显式源 + deploy 40 个 = 65 个 TU。

### 39.2 运行验证（真实文件系统）

| 断言 | 结果 |
| --- | --- |
| `is_exist("README.md") == 1` | ✅ |
| `is_exist("no_such_file_xyz.bin") == 0` | ✅ |
| `is_exist(nullptr) == -1` | ✅ |
| `f_size("README.md") > 0` | ✅（3,660 字节） |

这不是桩：文件真实存在，大小真实读出。**最小世界第一次有了"触摸磁盘"的能力。**

### 39.3 推演：file 是依赖汇

| 依赖方向 | 包 |
| --- | --- |
| file 依赖 | path、memory、output、text（line/split）、algorithm（replace/insert/find）、locate |
| 依赖 file | algorithm（insert/replace）、class、code |

file 同时是**最大入度**（8）与**最大出度**（7）——它不是"港口"，更像**交通枢纽**：
自己进出都多。这解释了为什么 collect→Cfile 一次就拉出 60 符号。

### 39.4 证伪：真的是 0 吗？

| 检查 | 结果 |
| --- | --- |
| 链接 exit | 0 |
| 未定义符号 | 0（探针输出） |
| 运行断言 | 115/115 |
| 是否有桩混入 | 只有 uuid/runcmd/Udata vtable 三个核心桩，无业务桩 |

### 39.5 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| G40 | SHA 未验证（现在应可链接） | 下一轮：sha 三件套收口 |
| G38 | keywords 动词包未抽样 | 后置 |
| G41 | file 只测了 is_exist/f_size | 可加 append/read 往返 |
| G8 | DB | 后置 |

### 39.6 结论（可执行）

1. **Round 040（G40）**：把 `sha.cpp` 加入最小世界（Cfile 已可用），验证 sha224/256/384/512 标准摘要，
   完成 math 包 crc/md5/sha 三件套。
2. 构建脚本已重写为**显式唯一源列表**，避免重复符号；后续扩展按此模式。
3. 最小世界门更新为 **115** 条断言。

### 39.7 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R44 | **闭包靠逐轮收缩**：用探针每轮只补"当前缺失的类"，60→0 是四轮做出来的，不是一次猜出来的 |

### 39.8 证据清单

```
ai/object-factory/build_miniworld.ps1   25 源 + deploy 40（显式唯一列表）
ai/object-factory/probe_closure.ps1     每轮探针
src/file/file.cpp                       is_exist / f_size 实现
README.md                               3,660 字节（f_size 实测）
```

### 39.9 下一轮

**G40 SHA 收口**：sha.cpp 进最小世界，用 abc 的标准摘要验证 224/256/384/512，
补齐 math 包三件套；若文件重载仍缺符号，按探针继续收缩。

---

## Round 040 · SHA 收口：math 包三件套全部可验证

> 日期：2026-12-01 ｜ 命题：G40——Cfile 就位后，SHA 能否通过标准摘要？
> 结论：**224/256/384/512 四条全中**；math 包的 crc / md5 / sha 三件套至此全部通过外部验证。

### 40.1 观察

| 项 | 结果 |
| --- | --- |
| 新增链接 | `sha.cpp`（**0 个新桩**，Cfile 已由 Round 039 提供） |
| 运行 | **120/120 PASS**（新增 5 条） |
| B6 状态 | 操作上已解除阻塞；设计分层问题仍在账上 |

### 40.2 SHA 标准摘要（"abc"）

| 算法 | 期望（十六进制） | 结果 |
| --- | --- | --- |
| SHA-224 | `23097d22…e36c9da7` | ✅ |
| SHA-256 | `ba7816bf…f20015ad` | ✅ |
| SHA-384 | `cb00753f…c825a7` | ✅ |
| SHA-512 | `ddaf35a1…54ca49f` | ✅ |
| 工厂构造 | `create_by_name("Csha")` | ✅ |

四条不同宽度全部命中，且与 Round 038 的 MD5（`90015098…e17f72`）、Round 037 的 CRC 21/21 互相独立。

### 40.3 推演：math 是第一个"全验证"的能力包

| 子能力 | 验证方式 | 覆盖 |
| --- | --- | --- |
| CRC | 21 个变体标准 check 值 | 100% |
| MD5 | `md5("abc")` 标准摘要 | 1 条 |
| SHA | 224/256/384/512 标准摘要 | 4 条 |

这是本循环第一次可以对一个包说：**"它的核心算法在标准向量上是对的"**——
而不是"能构造"或"能跑"。

### 40.4 证伪：会不会抄了同一个错误源？

| 检查 | 结果 |
| --- | --- |
| 向量来源 | RFC 1321（MD5）、FIPS 180-4（SHA）、CRC 目录（CRC） |
| 是否互相独立 | 是，三套算法互不依赖 |
| 是否同一实现 | 是同一个包，但算法实现彼此独立 |
| 失败路径 | 未发现 |

### 40.5 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| G41 | file 只测了 stat，未测读写 | 下一轮：写→读→删 往返 |
| G42 | SHA 文件版重载未测 | 依赖 file 读写，随后可测 |
| G38 | keywords 动词包未抽样 | 后置 |
| G8 | DB | 后置 |

### 40.6 结论（可执行）

1. **Round 041（G41/G42）**：file 写读往返——写临时文件、读回、比对、删除；
   顺带测 `sha256("README.md")` 文件版（可选）。
2. math 包标记为"已外部验证"，后续引用其结论时注明覆盖矩阵。
3. 最小世界门更新为 **120** 条断言。

### 40.7 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R45 | **算法族要成组验证**：同一输入的多种摘要/多种宽度同时命中，才算算法族可信；单条命中只能算样例 |

### 40.8 证据清单

```
src/math/sha.cpp          REGISTER_OBJECT_CLASS(Csha)（Round 038）
src/math/md5.cpp          md5(abc) 标准摘要
src/math/crc.cpp          CRC 21/21
ai/object-factory/miniworld_test.cpp  120 条断言
```

### 40.9 下一轮

**G41 file 读写往返**：用最小世界写一个临时文件、读回内容、删除，
验证 file 包从"能 stat"升级到"能读写"。

---

## Round 041 · 文件读写往返：返回码之外还要内容相等

> 日期：2026-12-01 ｜ 命题：G41——file 包能否从"能 stat"升级到"能读写"？
> 结论：能。**写→读→比对→删除全链路通过**，128/128 PASS，内容逐字节相等。

### 41.1 观察

| 断言 | 结果 |
| --- | --- |
| `f_write(path, payload, 19)` 返回字节数 | ✅ 19 |
| 文件存在 | ✅ |
| `f_size` == 19 | ✅ |
| `f_read(path) == 0` | ✅ |
| `size == 19` | ✅ |
| **内容相等** | ✅ `std::string(addr,size) == payload` |
| `rm(path) == 0` | ✅ |
| 删除后不存在 | ✅ |

临时文件 `ai/object-factory/tmp_roundtrip_041.txt` 写后即删，无残留。

### 41.2 推演：Cfile 为什么有 `addr`

`Cfile : public CmyMemory` —— 文件对象自带内存缓冲：

| 成员 | 来源 | 作用 |
| --- | --- | --- |
| `addr` / `size` | CmyMemory | 读写缓冲 |
| `f_name` / `s_data` | Cfile | 目标路径 / 文本数据 |

`f_read` 会 `allot(len+1)` 后把文件读进 `addr`，并置 `size`。
所以"读文件"在 iwant 里是**文件对象自己持有内容**，不是返回一个临时 string。

### 41.3 证伪：返回码会不会骗人？

| 检查 | 结果 |
| --- | --- |
| 返回字节数 == 输入长度 | ✅ |
| 落盘大小 == 输入长度 | ✅ |
| 读回内容逐字节相等 | ✅ |
| 删除后 is_exist == 0 | ✅ |

**只看返回码不够**：本轮特意加了内容比较——这是 R41 的延伸：
计算/IO 都要有外部锚点，IO 的锚点就是"读回来的字节"。

### 41.4 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| G42 | SHA 文件版重载未测 | 用已验证的 sha256(msg) 交叉验证 sha256(file) |
| G43 | `f_write_atomic` 未测 | 可加"写临时+原子替换"用例 |
| G44 | 大文件/流式未测 | 后置 |
| G8 | DB | 后置 |

### 41.5 结论（可执行）

1. **Round 042（G42/G43）**：对 README 同时跑 `sha256(file)` 与 `sha256(f_read 内容)`，
   两者必须相等（以已验证的内存版为锚）；顺带测 `f_write_atomic`。
2. file 包状态更新为"stat + 读写往返可用"。
3. 最小世界门更新为 **128** 条断言。

### 41.6 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R46 | **IO 往返以内容相等验收**：返回码只能证明"没报错"，证明不了"写对了" |

### 41.7 证据清单

```
src/file/file.h            Cfile : public CmyMemory；f_write/f_read/rm
src/memory/myMemory.h      addr / size
ai/object-factory/miniworld_test.cpp  128 条断言
tmp_roundtrip_041.txt      写后即删（无残留）
```

### 41.8 下一轮

**G42 SHA 文件版交叉验证**：`sha256("README.md")` 与"读入内存再 `sha256(msg)`"结果比对；
再补 `f_write_atomic` 的原子写用例。

---

## Round 042 · 文件版与内存版：便利重载的交叉验证

> 日期：2026-12-01 ｜ 命题：G42/G43——文件版 SHA 可信吗？原子写可用吗？
> 结论：**两者都通过**。sha256(file) 与 sha256(memory) 在 README 上完全一致；原子写内容相等。

### 42.1 观察

| 断言 | 结果 |
| --- | --- |
| `sha256("README.md")` 返回 0 | ✅ |
| 读文件进内存（3,660 字节） | ✅ |
| **文件版摘要 == 内存版摘要** | ✅（32 字节全等） |
| `f_write_atomic` 返回 0 | ✅ |
| 原子写后文件存在 | ✅ |
| 读回内容相等 | ✅ |
| 清理成功 | ✅ |

**135/135 PASS**（新增 7 条）。

### 42.2 推演：便利重载的正确用法

`sha256(filename)` 的实现只有三行：

```cpp
Cfile file;
if (0 != file.f_read(filename)) return -1;
this->sha256((const uint8*)file.addr, (uint64)file.size);
```

它是**内存版的薄包装**。所以验证策略应该是：

```
用已验证的内存版做锚，检查文件版结果是否一致。
```

这正是本轮做的：README 的两种路径摘要逐字节相等。
若两者不等，问题一定在 `f_read`（文件读坏了），而不在算法。

### 42.3 原子写

`f_write_atomic` 走"同目录临时文件 + 原子替换"（AGENTS 第 6 节的要求）。
本轮验证：写成功、文件存在、读回内容相等、删除成功。

**未验证**：目标已存在时的替换行为、权限失败路径、跨卷 rename（已知限制）。

### 42.4 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| G44 | 原子写的失败路径未测 | 后可补：只读目录/已存在目标 |
| G45 | 对象未真正"落盘" | 下一轮：对象行 SQL 写文件再读回 |
| G38 | keywords 解释器未抽样 | 后置 |
| G8 | DB | 后置 |

### 42.5 结论（可执行）

1. **Round 043（G45）**：对象落盘往返——`export_object_sql` 写进临时文件，读回比对，
   再 `load_row` 重建，验证"对象 → 磁盘 → 对象"闭环（无数据库版持久化）。
2. B6 的实用影响已被这层包装解释清楚：文件版依赖 `Cfile`，但行为可交叉验证。
3. 最小世界门更新为 **135** 条断言。

### 42.6 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R47 | **文件版必须与内存版交叉验证**：同一输入两条路径结果相等，才可信任便利重载 |

### 42.7 证据清单

```
src/math/sha.cpp:42-46     sha256(filename) 三行薄包装
src/file/file.cpp          f_write_atomic（临时文件 + rename）
ai/object-factory/miniworld_test.cpp  135 条断言
README.md                  3,660 字节（两路径摘要一致）
```

### 42.8 下一轮

**G45 对象落盘**：把 `export_object_sql` 的输出写进文件、读回、解析、`load_row` 重建，
完成"对象 → 磁盘 → 对象"的持久化闭环（数据库之前的最后一公里）。

---

## Round 043 · 对象落盘：数据库之前的最后一公里

> 日期：2026-12-01 ｜ 命题：G45——不用数据库，对象能否"存进磁盘再长回来"？
> 结论：能。**对象行 SQL 与 payload JSON 都经磁盘往返，load_row 重建字段全对**（145/145 PASS）。

### 43.1 观察

| 断言 | 结果 |
| --- | --- |
| 写对象行 SQL（`export_object_sql`） | ✅ 字节数相等 |
| 读回对象行 | ✅ **文本完全相等** |
| 写 payload JSON | ✅ |
| 读回 payload | ✅ **文本完全相等** |
| `load_row` 重建 | ✅ |
| 重建 coord | ✅ 12.5 / -3 / 4 |
| 重建 time | ✅ 100 / 200 / 300 |
| 重建 action | ✅ 42 |
| 两个临时文件清理 | ✅ |

**145/145 PASS**（新增 10 条）。

### 43.2 推演：持久化有两个载体

| 载体 | 内容 | 谁生成 | 谁消费 |
| --- | --- | --- | --- |
| 对象行 | uuid/name/class_name/action | `export_object_sql` | 数据库 INSERT |
| payload | coord/time/action | `Object::payload` | `payload_parse` |

磁盘在这里扮演"**数据库替身**"：同样两段文本，写 MySQL 就是持久化，写文件就是落盘。
所以本轮验证的其实是 **DB 适配前的数据契约**——文本不变形、字段可重建。

### 43.3 证伪：只比文本够吗？只比重建够吗？

| 检查 | 只做会漏掉 |
| --- | --- |
| 文本相等 | 字段语义是否正确（文本对但解析错） |
| 重建相等 | 文本是否被悄悄改写（格式化/locale） |

**两者都做**才算闭环：文本证明"没变形"，重建证明"能读懂"。

### 43.4 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| G46 | 图（关系/族谱多行）未落盘 | 下一轮：多行 CSV 落盘再重建 |
| G8 | 真 DB 仍未接 | 有 MySQL 环境再做 |
| G48 | 行格式无解析器 | load_row 依赖调用方已知字段；SQL 解析未实现 |
| B4/B6 | 缺陷 | 独立专项 |

### 43.5 结论（可执行）

1. **Round 044（G46）**：把 `export_relations` / `export_family` 的多行结果写入一个文件，
   读回后按行重建，验证"图落盘"；同样做文本相等 + 重建相等双检。
2. 对象落盘能力标记为可用（文件级，非数据库级）。
3. 最小世界门更新为 **145** 条断言。

### 43.6 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R48 | **落盘验收做双检**：文本往返相等 + 重建字段相等；只做一项都会漏 |

### 43.7 证据清单

```
ai/object-factory/miniworld_test.cpp   145 条断言
src/object/object_export.h             export_object_sql
src/object/object_payload.h            payload / payload_parse
src/object/object.cpp                  load_row
```

### 43.8 下一轮

**G46 图落盘**：关系行与族谱边写成多行文本文件，读回后逐行解析并重建，
验证"一个对象的图"可以整体离开内存再回来。

---

## Round 044 · 图落盘：关系与族谱的行文本

> 日期：2026-12-01 ｜ 命题：G46——一个对象的"图"能否整体离开内存再回来？
> 结论：能。**156/156 PASS**；行文本往返、解析、重建、再导出全等。过程中抓到并修掉一个解析器 bug。

### 44.1 格式（新增 `object_rows_text.h`）

```
R|<source_uuid>|<type>|<target_uuid>
F|<uuid>|<nextsibling_uuid>
```

- 一行一条记录；字段禁止含 `|` 或换行（写出器过滤、解析器拒绝）；
- `rows_to_text` / `rows_from_text` 为纯函数。

### 44.2 运行验证

| 断言 | 结果 |
| --- | --- |
| 写文件字节数相等 | ✅ |
| 读回文本相等 | ✅ |
| 解析成功 | ✅ |
| 关系行（G-A→G-B, code） | ✅ |
| 族谱行（G-M1→G-M2→""） | ✅ |
| `attach_rows` 重建关系 | ✅ |
| `load_family` 重建族谱 | ✅ |
| **再导出文本全等** | ✅ |
| 清理 | ✅ |

### 44.3 过程中的真实 bug

首跑 6 条失败：解析器把 `R` 标签也算作字段，于是 `R|uuid|type|target` 被要求 3 段（实际 4 段），
所有行解析失败。修正为"R 段数 = 4、F 段数 = 3"后全绿。

**这正是本轮的价值**：写出器与解析器分开实现时，字段数错位不会被编译发现，只会被往返测试发现。

### 44.4 推演：图持久化的最小契约

| 契约 | 含义 |
| --- | --- |
| 行可分割 | 竖线分段，标签在首位 |
| 字段可校验 | 非法字符拒绝，不静默丢 |
| 往返可比较 | 导出 → 文本 → 解析 → 再导出，文本必须相等 |
| 重建可挂接 | 解析结果能直接喂给 `attach_rows` / `load_family` |

### 44.5 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| G47 | 只落盘"一个对象的图" | 下一轮：整个世界快照（N 对象 + 边） |
| G8 | DB 未接 | 有 MySQL 再做 |
| G50 | 字段转义（含竖线/换行的名字）未支持 | 可选：转义或引用 |
| B4/B6 | 缺陷 | 独立专项 |

### 44.6 结论（可执行）

1. **Round 045（G47）**：世界快照——多个对象行 + 图行写进一个文件，读回后重建全部对象与边，
   验证"宇宙可以整体存盘"。
2. 行文本格式可作为调试格式保留（比 SQL 易读）。
3. 最小世界门更新为 **156** 条断言。

### 44.7 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R49 | **行文本必须写出器/解析器同测**：字段数错位编译不报，只有往返测试能抓到 |

### 44.8 证据清单

```
src/object/object_rows_text.h          R/F 行格式 + 解析器
ai/object-factory/miniworld_test.cpp   156 条断言
tmp_graph_044.txt                      写后即删
```

### 44.9 下一轮

**G47 世界快照**：把多个对象行、关系行、族谱行写进同一个文件，读回后重建，
第一次尝试"宇宙级"的落盘与恢复。

---

## Round 045 · 世界快照：3 个对象、1 条边、2 条族谱，存盘再回来

> 日期：2026-12-01 ｜ 命题：G47——多个对象与它们的图，能否一起落盘并恢复？
> 结论：能。**167/167 PASS**；对象、关系、族谱全部重建，再导出文本全等。

### 45.1 格式（新增 `object_snapshot.h`）

```
O|<uuid>|<name>|<class_name>|<action>|<payload...>    payload 是行尾剩余部分，可含 '|'
R|<source>|<type>|<target>
P|<parent>|<child>|<nextsibling>
```

与前两轮的区别：快照带**父 uuid**（`P` 行），否则多父族谱无法归属。

### 45.2 运行验证

| 断言 | 结果 |
| --- | --- |
| 写快照文件 | ✅ |
| 读回文本相等 | ✅ |
| 解析成功 | ✅ |
| 记录数 3 / 1 / 2 | ✅ |
| 逐条 `load_row` 重建 3 个对象 | ✅ |
| 重建后 payload 正确（coord.x=1） | ✅ |
| `attach_rows` 重建关系 | ✅ |
| `load_family` 重建族谱（2 子） | ✅ |
| **再导出快照文本全等** | ✅ |
| 清理 | ✅ |

### 45.3 恢复顺序（这轮最重要的经验）

```
1. 先按 O 行建立 uuid -> Object* 名册
2. 再按 R 行给每个源对象挂关系（需要名册）
3. 最后按 P 行找族谱链头（未被任何 nextsibling 引用的 child），排序后挂接
```

顺序反了就无法重建：**关系/族谱是无主指针，必须先有名册**。

### 45.4 证伪：全等是不是偶然？

| 检查 | 结果 |
| --- | --- |
| 文本逐字节相等 | ✅ |
| 重建对象 3/3 | ✅ |
| 重建后关系 1 条 | ✅ |
| 重建后族谱 2 子且顺序一致 | ✅ |
| 再导出与原始文本全等 | ✅ |

再导出全等是最强证据：它要求对象、关系、族谱全部与原始状态一致。

### 45.5 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| G48 | 多父族谱未测（只测了单父） | 下一轮补 |
| G11d | 重复 uuid 语义仍未定义 | 与 G48 一起做 |
| G8 | DB 未接 | 有 MySQL 再做 |
| G50 | payload 含换行不支持 | 转义待定 |

### 45.6 结论（可执行）

1. **Round 046（G48/G11d）**：多父族谱 + 重复 uuid——定义"首个胜出/计数"语义并测试。
2. 世界快照标记为"可用（单父、无重复）"。
3. 最小世界门更新为 **167** 条断言。

### 45.7 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R50 | **恢复顺序：先名册、再关系、后族谱**；关系与族谱是无主指针，没有名册就无处可挂 |

### 45.8 证据清单

```
src/object/object_snapshot.h          O/R/P 快照格式
ai/object-factory/miniworld_test.cpp  167 条断言
tmp_world_045.txt                     写后即删
```

### 45.9 下一轮

**G48 多父族谱与重复 uuid**：定义并测试两个父各带子链、以及重复 uuid 行的处理语义。

---

## Round 046 · 多父族谱与重复 uuid：把"隐式覆盖"变成显式语义

> 日期：2026-12-01 ｜ 命题：G48/G11d——两个父各带子链怎么恢复？重复 uuid 怎么办？
> 结论：**多父按 parent 分组恢复正确**；重复 uuid 定为 **首个胜出 + 计数**（177/177 PASS）。

### 46.1 多父族谱

| 断言 | 结果 |
| --- | --- |
| 4 条 P 行解析 | ✅ |
| 6 个对象重建 | ✅ |
| 两个父各恢复 2 个子（合计 4） | ✅ |
| PA 首子 = A1、PB 首子 = B1 | ✅ |

关键实现：`P` 行带 parent，恢复时**按 parent 分组**，每组独立找链头（未被任何 nextsibling 引用者），
再 `order_children` + `load_family`。单父的旧逻辑无法处理两个父。

### 46.2 重复 uuid 策略

新增纯函数 `duplicate_uuid_count(objs)`；语义定为：

```
同一 uuid 出现多次：首个胜出（保留第一条记录），后续计入 duplicates 计数。
```

| 断言 | 结果 |
| --- | --- |
| 两条同名 uuid 解析成功 | ✅ |
| duplicates == 1 | ✅ |
| 重建对象只有 1 个 | ✅ |
| name == "First"（不是 Second） | ✅ |
| payload.coord.x == 0（不是 9） | ✅ |

**为什么是"首个胜出"**：快照按写入顺序排列，首条代表"最先写入的真实状态"；
后续重复通常是重复导出/并发写，覆盖会静默改变对象身份。

### 46.3 推演：三种重复键

| 键 | 现状 | 语义 |
| --- | --- | --- |
| 对象 uuid | 本轮定义 | 首个胜出 + 计数 |
| 关系 (source,type,target) | 未定义 | 可能允许重复（多重边） |
| 族谱 (parent,child) | 未定义 | 应唯一，重复应计数 |

### 46.4 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| G49 | 关系/族谱重复未定义 | 下一轮：重复边检测与计数 |
| G8 | DB 未接 | 有 MySQL 再做 |
| G50 | payload 换行 | 转义待定 |
| B4/B6 | 缺陷 | 独立专项 |

### 46.5 结论（可执行）

1. **Round 047（G49）**：关系/族谱重复边语义——重复边检测函数 + 计数，决定"保留/去重"并测试。
2. 快照能力补充为"多父可用、重复 uuid 显式"。
3. 最小世界门更新为 **177** 条断言。

### 46.6 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R51 | **重复键语义必须显式定义并测试**：首个胜出 + 计数；禁止隐式覆盖改变身份 |

### 46.7 证据清单

```
src/object/object_snapshot.h          duplicate_uuid_count（新增）
ai/object-factory/miniworld_test.cpp  177 条断言
```

### 46.8 下一轮

**G49 重复边语义**：对关系行与族谱行做重复检测，定义"多重边允许 / 族谱唯一"的规则并测试。

---

## Round 047 · 重复边语义：多重边与树边的分道

> 日期：2026-12-01 ｜ 命题：G49——关系行重复、族谱边重复，各该怎么处理？
> 结论：**关系保留并计数（多重边），族谱去重并计数（树边唯一）**；184/184 PASS。

### 47.1 三个纯函数

| 函数 | 作用 |
| --- | --- |
| `duplicate_relation_count(rels)` | 统计 (source,type,target) 完全重复的条数 |
| `duplicate_family_edge_count(fams)` | 统计 (parent,child) 重复的条数 |
| `dedupe_family_rows(fams)` | 去掉后续重复边，返回删除数（首个胜出） |

### 47.2 语义分流

| 边类型 | 重复策略 | 理由 |
| --- | --- | --- |
| 关系 | **保留 + 计数** | 多重边有语义：同一对对象可同时有 code/human/time，甚至同类型多条 |
| 族谱 | **去重 + 计数** | 族谱是树：一个 child 在同一父下只能占一个位置 |

### 47.3 运行验证

| 断言 | 结果 |
| --- | --- |
| 关系重复计数 = 1（3 条中 1 条重复） | ✅ |
| 关系重复**保留**（仍 3 条） | ✅ |
| 族谱重复计数 = 1 | ✅ |
| 去重删除 1 条，剩 2 条 | ✅ |
| 去重后重建 2 个子 | ✅ |
| 无重复挂接（family.size == 2） | ✅ |

### 47.4 推演：为什么不能"一刀切去重"

- 关系去重会**丢失信息**（code 与 human 是两条不同的边）；
- 族谱不去重会**破坏树形**（同一 child 挂两次，遍历会重复访问）。

所以重复策略必须跟着**数据结构的语义**走，而不是跟着"看起来一样"走。

### 47.5 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| G52 | `attach_rows` 对重复关系的实际反应未测 | 可补：重复行挂接后 relation_count |
| G51 | 世界的 SQL 脚本未生成 | 下一轮：多对象 + 关系写成 .sql |
| G8 | DB 未接 | 有 MySQL 再做 |
| B4/B6 | 缺陷 | 独立专项 |

### 47.6 结论（可执行）

1. **Round 048（G51）**：世界 SQL 导出——N 个对象行 + M 条关系行拼成 `.sql` 文件，
   检查语句数量与内容，形成"可直接喂给 MySQL"的产物。
2. 重复边策略写入快照文档：关系多重、族谱唯一。
3. 最小世界门更新为 **184** 条断言。

### 47.7 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R52 | **重复边按语义分流**：多重边保留并计数，树边去重并计数；禁止一刀切 |

### 47.8 证据清单

```
src/object/object_snapshot.h          duplicate_relation_count / duplicate_family_edge_count / dedupe_family_rows
ai/object-factory/miniworld_test.cpp  184 条断言
```

### 47.9 下一轮

**G51 世界 SQL 脚本**：多对象 `INSERT` + 关系 `INSERT` 写入一个 .sql 文件，
统计语句数并做文本往返；数据库执行留待有 MySQL 环境时。

---

## Round 048 · 世界 SQL 脚本：数据库之前的可执行形态

> 日期：2026-12-01 ｜ 命题：G51——N 个对象 + M 条边能否拼成一份可直接执行的 SQL？
> 结论：能。**3 条 INSERT、字段正确、文本往返、语句均以分号结尾**（192/192 PASS）。

### 48.1 产物形态

```sql
INSERT INTO organization (uuid,name,type,class_name,action,payload,status) VALUES ('S-A','SqlA','node','Cobject',3,'{...}','normal');
INSERT INTO organization (uuid,name,type,class_name,action,payload,status) VALUES ('S-B','SqlB','node','Cobject',0,'{...}','normal');
INSERT INTO organization (uuid,name,value_type,value_uuid,relationship,remark) VALUES ('S-A','SqlA','relation','S-B','code','SqlB');
```

### 48.2 验证

| 断言 | 结果 |
| --- | --- |
| INSERT 语句数 = 3 | ✅ |
| 对象行字段（uuid/name/class/action） | ✅ |
| 关系行字段（value_type=relation/type/target） | ✅ |
| 写文件字节数相等 | ✅ |
| 读回文本相等 | ✅ |
| 每条语句以 `;` 结尾 | ✅ |
| 清理 | ✅ |

### 48.3 推演：没有 DB 时能验到哪一层

| 层次 | 能否验证 | 方式 |
| --- | --- | --- |
| 语句数量 | ✅ | 计数 `INSERT INTO organization` |
| 字段顺序/取值 | ✅ | 子串精确匹配 |
| 文本完整性 | ✅ | 写盘再读回 |
| 语法合法性 | ✅（形态） | 分号结尾、单行语句 |
| **真正执行** | ❌ | 需 MySQL（G8） |

**结论**：无 DB 时只能验证"可执行形态"，不能验证"执行结果"——引用时必须注明。

### 48.4 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| G8 | 真 DB 执行 | 有 MySQL 环境再做 |
| G53 | SQL 转义只处理单引号 | 下一轮：反斜杠注入风险 |
| G54 | 无事务/批量提交 | 可选 |
| G50 | payload 换行 | 转义待定 |

### 48.5 结论（可执行）

1. **Round 049（G53）**：SQL 转义安全——检查反斜杠、换行、控制字符在 `sql_escape` 下的行为，
   若存在注入/截断风险则修 `relation_sql.h` 与 `object_row.h` 的转义函数（最小补丁 + 测试）。
2. SQL 脚本产物标记为"可执行形态已验证，执行未验证"。
3. 最小世界门更新为 **192** 条断言。

### 48.6 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R53 | **无 DB 时只验可执行形态**：语句数/字段/分号/往返文本；执行结果必须标注需实测 |

### 48.7 证据清单

```
src/object/object_row.h        object_insert_sql
src/relation/relation_sql.h    relation_insert_sql
ai/object-factory/miniworld_test.cpp  192 条断言
tmp_world_048.sql              写后即删
```

### 48.8 下一轮

**G53 SQL 转义安全**：构造含单引号、反斜杠、换行的名字，检查生成 SQL 是否可被 MySQL 正确解析；
若反斜杠未转义，按最小补丁修复并加回归测试。

---

## Round 049 · SQL 转义安全：反斜杠是真正的后门

> 日期：2026-12-01 ｜ 命题：G53——只把单引号加倍，够安全吗？
> 结论：**不够**。MySQL 默认把 `\` 当转义符，旧实现可被"反斜杠 + 引号"截断；已修并回归（198/198 PASS）。

### 49.1 缺陷

旧 `row_escape` / `sql_escape` 只做 `'` → `''`。考虑名字：

```
a\'
```

旧输出：`'a\'''` —— MySQL 会把 `\'` 解释为"转义的单引号"，字符串没有在预期位置闭合。
攻击者可用构造串截断语句并拼接额外 SQL（典型注入路径）。

### 49.2 补丁（两个文件，最小改动）

`object_row.h` 与 `relation_sql.h` 的转义函数统一为：

| 输入 | 输出 |
| --- | --- |
| `\`（反斜杠） | `\\` |
| `'` | `''` |
| 换行 / 回车 | `\n` / `\r`（保持语句单行） |
| NUL / 0x1A | `\0` / `\Z` |

### 49.3 验证

| 断言 | 结果 |
| --- | --- |
| 名字 `a\'b` → 含 `a\\''b` | ✅ |
| 类名 `C\x` → 含 `C\\x` | ✅ |
| 名字含换行 → 含 `a\nb` | ✅ |
| 语句中**无裸换行** | ✅ |
| 关系名 `n\'x` → 含 `n\\''x` | ✅ |
| 关系源 uuid `S\` → 含 `S\\` | ✅ |

回归：`relation_sql_test` **7/7**、`object_row_test` **8/8** 均通过。
最小世界：**198/198 PASS**。

### 49.4 过程中的一次测试自伤

首次断言把换行转义写成"两个反斜杠"，实际输出是"一个反斜杠 + n"——**测试期望错了，不是代码错了**。
修正断言后全绿。教训：安全测试的期望值必须逐个手工核对，不能凭印象。

### 49.5 推演：转义规则属于"目标引擎"

| 引擎 | 反斜杠语义 | 单引号加倍是否够 |
| --- | --- | --- |
| MySQL（默认） | 转义符 | ❌ |
| MySQL（NO_BACKSLASH_ESCAPES） | 普通字符 | ✅ |
| SQLite | 普通字符 | ✅ |

所以"安全转义"不是通用函数，而是**依赖目标数据库模式**的。本轮按 MySQL 默认模式处理，
并把这个前提写进注释。

### 49.6 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| G56 | 注入语料回归集未建 | 下一轮：多种攻击串统一回归 |
| G8 | 未在真 MySQL 上执行 | 有环境再做 |
| G57 | 字符集（GBK 反斜杠吞字节）未考虑 | 可选 |
| B4/B6 | 缺陷 | 独立专项 |

### 49.7 结论（可执行）

1. **Round 050（G56）**：建立注入语料回归——`\'`、`\\'`、`'; DROP`、`\0`、换行等，
   统一断言"语句单行、引号成对、无未转义反斜杠-引号序列"。
2. 转义前提（MySQL 默认模式）写入 `object_row.h` / `relation_sql.h` 注释。
3. 最小世界门更新为 **198** 条断言。

### 49.8 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R54 | **转义按目标引擎规则**：MySQL 默认反斜杠是转义符，单引号加倍不够；前提必须写进代码注释 |

### 49.9 证据清单

```
src/object/object_row.h        row_escape 加固（反斜杠/控制字符）
src/relation/relation_sql.h    sql_escape 加固
ai/object-factory/miniworld_test.cpp  198 条断言
ai/object-factory/relation_sql_test.cpp  7/7 回归
ai/object-factory/object_row_test.cpp    8/8 回归
```

### 49.10 下一轮

**G56 注入语料回归**：把常见注入串集中成一组用例，统一验证生成 SQL 的结构不变量。

---

## Round 050 · 注入语料回归与五十轮回望

> 日期：2026-12-01 ｜ 命题：G56——转义的正确性如何证明？
> 结论：用**解码回原文**证明。12 条攻击串 × 2 个转义函数 × 单行不变量 = **38/38 PASS**。

### 50.1 方法：解码器作为逆函数

新增 `ai/object-factory/sql_injection_test.cpp`：

1. 定义 `mysql_decode`（按 MySQL 默认规则还原 `\\`、`\'`、`''`、`\n`、`\r`、`\0`、`\Z`）；
2. 对语料库里每个字符串：`decode(escape(s)) == s`；
3. 同时断言生成的 SQL **不含裸换行**、以 `;` 结尾。

**为什么这比"看起来转义了"强**：它要求转义函数与解码器互为逆函数，
任何多转义/少转义/漏字符都会让等式失败。

### 50.2 语料库与结果

| # | 语料 | 说明 |
| ---: | --- | --- |
| 1 | `plain` | 基线 |
| 2 | `a'b` | 单引号 |
| 3 | `a\'b` | 反斜杠+引号（Round 049 的漏洞） |
| 4 | `a\\'b` | 双反斜杠+引号 |
| 5 | `'; DROP TABLE organization; --` | 经典注入 |
| 6 | 换行 | 语句分行风险 |
| 7 | 回车 | 同上 |
| 8 | NUL 字节 | 截断风险 |
| 9 | 0x1A | MySQL 的 `\Z` |
| 10-12 | `\\`、`'`、`\\'` | 边界 |

结果：**38/38 PASS**，含 `object_escape_i`、`relation_escape_i`（各 12）与 14 条语句不变量。

### 50.3 五十轮回望

| 维度 | 数值 |
| --- | ---: |
| 推演轮次 | **50** |
| 知识库 | 192 KB / 50 节 |
| 技能规则 | R1–R55 |
| 最小世界断言 | **198** |
| 纯数据/安全断言 | **123**（7+8+23+10+10+9+6+12+38） |
| 包 / 类 / 注册 | 99 / 3,133 / **58（1.85%）** |
| 已外部验证的能力 | math（CRC 21/21、MD5、SHA×4）、file（stat/读写/原子写）、relation（读写/反向/持久文本）、序列化（四件套 + 快照） |
| 在账缺陷 | B4（虚析构）、B6（SHA 文件重载依赖 Cfile） |

**一句话**：机制层已经闭环（对象、关系、序列化、落盘、SQL），
瓶颈仍是**人口（1.85%）与动词包运行化**。

### 50.4 推演：下一阶段的重心

| 候选 | 价值 | 成本 |
| --- | --- | --- |
| keywords 解释器运行化 | 270 个动词类，最大的能力包 | 高（依赖多） |
| 注册面继续扩 | 人口增长 | 低 |
| DB 适配 | 真持久化 | 需环境 |
| B4/B6 | 消除隐患 | 中/高 |

**选择**：先探 keywords——它是"动词宇宙"的核心，若连它都能跑，说明最小世界方法可扩展。

### 50.5 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| G58 | keywords 未运行化 | 下一轮探针 + 抽样 |
| G8 | DB 未接 | 后置 |
| B4/B6 | 缺陷 | 独立专项 |
| G57 | GBK 反斜杠吞字节 | 可选 |

### 50.6 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R55 | **转义用逆函数证明**：`decode(escape(s)) == s` 才算正确；包含检查不算 |

### 50.7 证据清单

```
ai/object-factory/sql_injection_test.cpp    38 条断言
src/object/object_row.h                     row_escape（Round 049 加固）
src/relation/relation_sql.h                 sql_escape（Round 049 加固）
ai/object-factory/census.ps1                99 包 / 3,133 类 / 58 注册
```

### 50.8 下一轮

**G58 keywords 抽样**：对 `Ckeyword_exec` / `Ckeyword_sql` 做闭包探针，
评估"最大的动词包"能否进入最小世界；能则抽一条表达式执行路径。

---

## Round 051 · keywords 抽样：先跑值层

> 日期：2026-12-01 ｜ 命题：G58——最大的动词包能否进最小世界？
> 结论：能进**值层**。`Cvalue` 零依赖链接，值语义 10 条断言全过（208/208 PASS）。

### 51.1 观察：271 个 cpp 的构成

| 类型 | 数量（约） | 特征 |
| --- | ---: | --- |
| 关键字壳 | 250+ | 每个 17 行：`my_init` 设 name="if"/alias，无行为 |
| 引擎 | 6 | `keyword.cpp` 909 行、`keyword_sql.cpp` 1089 行、`keyword_exec.cpp` 681 行、`keyword_value.cpp` 218、`keyword_context/scope/node/tree` |
| 动作 | 1 | `keywords_action.cpp` |

**值层** `Cvalue` 是纯助手类（非 Object、无继承），218 行，零外部依赖。

### 51.2 运行验证

| 断言 | 结果 |
| --- | --- |
| int：`as_int/type_name/to_string` | ✅ 41 / "int" / "41" |
| real：`as_real/type_name` | ✅ 1.5 / "real" |
| string：`size/as_string/as_bool` | ✅ 3 / "abc" / true |
| 空串为假 | ✅ |
| bool：`as_int==0` / `to_string=="false"` | ✅ |
| none：`is_none` / 假 / "none" | ✅ |
| array：空为假、加元素后为真 | ✅ |
| 字符串转整数 | ✅ "42" → 42 |
| 整数真值 | ✅ 7 真、0 假 |

### 51.3 推演：解释器是分层的

```
词表层：每个关键字一个 17 行壳（名字即语法）
值层：Cvalue（类型 + 转换 + 真值）      <- 本轮
执行层：Ckeyword_exec（681 行，AST 遍历）
SQL 层：Csql_parser（1089 行，另一个前端）
```

**先验值层是对的**：执行层的正确性依赖值的真值与转换语义；值层错了，执行层对错无法判断。

### 51.4 证伪：10 条够吗？

| 覆盖 | 状态 |
| --- | --- |
| 6 种 ValueKind 的构造 | ✅ |
| 真值规则（7 种分支） | ✅ 6 条 |
| 类型名/字符串化 | ✅ |
| 数值转换 | ✅ |
| 数组/对象容器 | 部分（array 有，object 未测） |

**未覆盖**：object 字段、嵌套数组、溢出行为。不是"值层已完全验证"，是"基础语义可信"。

### 51.5 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| G59 | 执行层未运行化 | 下一轮：`keyword_exec` 闭包探针 |
| G60 | object 字段/嵌套未测 | 可补 |
| G38 | 词表壳未注册 | 机械化可做（250+ 类） |
| G8 | DB | 后置 |

### 51.6 结论（可执行）

1. **Round 052（G59）**：对 `keyword_exec.cpp` 做闭包探针，评估执行层需要多少兄弟文件；
   若可控（<10），抽一条最小表达式（如 `1+2`）走一遍解释。
2. 值层标记为"基础语义可信，覆盖矩阵见 51.4"。
3. 最小世界门更新为 **208** 条断言。

### 51.7 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R56 | **解释器分层验证**：词表壳 → 值层 → 执行层；先验值语义，再验执行 |

### 51.8 证据清单

```
src/keywords/keyword_value.cpp   218 行（Cvalue）
src/keywords/keyword_value.h     6 种 ValueKind + 转换
ai/object-factory/miniworld_test.cpp  208 条断言
```

### 51.9 下一轮

**G59 执行层探针**：`keyword_exec.cpp` 进最小世界需要哪些兄弟文件，
评估能否跑通 `1+2` 这类最小表达式。

---

## Round 052 · 执行环境：作用域是"写穿"，不是"遮蔽"

> 日期：2026-12-01 ｜ 命题：G59——执行层需要多少兄弟文件？作用域语义是什么？
> 结论：**5 个兄弟文件闭合**；作用域语义是 `set` 写穿、`declare` 遮蔽（219/219 PASS）。

### 52.1 闭包收敛

| 轮次 | 未定义符号 | 追加文件 |
| --- | ---: | --- |
| 初始（exec + value） | 16 | — |
| + context + node | 9 | keyword_context.cpp、keyword_node.cpp |
| + scope + keyword | **0** | keyword_scope.cpp、keyword.cpp |

最终 6 个 keywords 引擎文件全部进入最小世界。

### 52.2 运行验证（执行环境）

| 断言 | 结果 |
| --- | --- |
| `set("x",7)` / `get("x")` | ✅ |
| `push_scope` + `declare("y",3)` | ✅ |
| 内层 `declare("z",2)` 遮蔽外层 | ✅ 读到 2 |
| `pop_scope` 后外层恢复 | ✅ 读到 1 |
| **内层 `set("z",5)` 写穿外层** | ✅ 读 5 |
| pop 后外层已是 5 | ✅ |
| `emit("hello")` 追加 output | ✅ |
| 初始 `stopped()==false` | ✅ |

**219/219 PASS**。

### 52.3 一次"测试假设错"的案例

首跑断言"内层 `set` 应遮蔽外层"失败。读 `Cscope::set` 实现后发现：

```
set:     沿 parent 链找已存在变量 -> 修改它；找不到才在当前作用域新建
declare: 直接写入当前作用域（唯一的遮蔽手段）
```

这是**动态语言常见语义**（赋值不是声明）。错的是测试假设，不是代码——已按真实契约重写，
并额外把"写穿"行为固化为断言。

### 52.4 推演：解释器已具备"环境"，还缺"语法树"

| 层 | 状态 |
| --- | --- |
| 词表皮 | 250+ 个 17 行壳（未注册） |
| 值层 | ✅ 已验证 |
| 作用域/上下文 | ✅ 本轮验证 |
| **求值（eval AST）** | ❌ 未验证 |
| SQL 前端 | ❌ 未验证 |

### 52.5 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| G60 | 最小表达式 `1+2` 未求值 | 需构造 AST 或接词表解析 |
| G61 | Ckeyword 表（909 行）未验证 | 可测"词 → 类"映射 |
| G38 | 词表壳未注册 | 机械化 |
| G8 | DB | 后置 |

### 52.6 结论（可执行）

1. **Round 053（G60）**：尝试最小求值——构造两个 `Ckeyword_node`（字面量 1、2）+ 一个 `+` 节点，
   调 `eval`，或退回测 `eval_binary` 的直接行为；若 AST 构造过重，记录为缺口并转 G61。
2. 作用域语义写入技能卡。
3. 最小世界门更新为 **219** 条断言。

### 52.7 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R57 | **变量语义读实现不靠猜**：set 写穿、declare 遮蔽；测试假设错误与实现 bug 要分清 |

### 52.8 证据清单

```
src/keywords/keyword_context.cpp   Ccontext / Cscope 调用
src/keywords/keyword_scope.cpp     declare/get/set 语义
src/keywords/keyword_exec.cpp      执行环境实现
src/keywords/keyword_node.cpp      节点子访问
src/keywords/keyword.cpp           词表（909 行）
ai/object-factory/miniworld_test.cpp  219 条断言
```

### 52.9 下一轮

**G60 最小求值**：构造 `1 + 2` 的节点树并调用 `eval`，看解释器能否真正算出 3。

---

## Round 053 · 最小求值：解释器算出了 1+2

> 日期：2026-12-01 ｜ 命题：G60——不做词表解析，能否直接驱动求值？
> 结论：能。**手工构造 AST，解释器算出 1+2=3**；8 条断言，227/227 PASS。

### 53.1 AST 约定（从代码读出）

| 字段 | 含义 |
| --- | --- |
| `kind` | 分派标签：`Number` / `String` / `Bool` / `Ident` / `Binary` / `Unary` / `Assign` / `Call` / `Index` … |
| `value` | 字面量文本或运算符（如 `+`） |
| `kids` | 操作数节点 |
| `keyword` | 语句层绑定的关键字对象（表达式层可空） |

`eval()` 先按 `kind` 分派，`eval_binary` 再读 `value` 当运算符——**不依赖词表**。

### 53.2 求值结果

| 表达式 | 结果 |
| --- | --- |
| `1+2` | 3 |
| `6*7` | 42 |
| `7/2` | 3（整数除法） |
| `10%3` | 1 |
| `1+2.5` | 3.5（自动转实数） |
| `1<2` | true |
| `\"a\"+\"b\"` | "ab"（字符串拼接） |
| `1/0` | 报错（返回非 0） |

### 53.3 推演：表达式层与语句层可以分开验证

| 层 | 依赖 | 状态 |
| --- | --- | --- |
| 表达式求值 | 值层 + 上下文 | ✅ 本轮 |
| 语句执行（if/for） | 词表（word → 类）+ 语句节点 | ❌ 未验证 |
| 解析（源码 → AST） | `keyword_tree` / `Csql_parser` | ❌ 未验证 |

**重要发现**：270 个关键字类不是表达式求值的前提——它们是**语句层**的执行器。
所以"解释器能算数"与"解释器能跑 if/for"是两件事，必须分开验证。

### 53.4 证伪：这些数字是硬编码吗？

| 检查 | 结果 |
| --- | --- |
| 结果由 `eval` 返回 | ✅ |
| 覆盖整数/实数/字符串/比较/错误 | ✅ |
| 错误路径（除零）确实返回非 0 | ✅ |
| 是否用了词表 | ❌ 未使用（kind 分派） |

### 53.5 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| G61 | 词表绑定（`make_keyword`）未验证 | 下一轮 |
| G62 | 语句层（if/for）未验证 | 需词表 + 语句节点 |
| G63 | 解析器未验证 | keyword_tree / Csql_parser |
| 测试泄漏 | AST 节点故意不释放（B4 无虚析构 + 测试） | 已注明 |

### 53.6 结论（可执行）

1. **Round 054（G61）**：验证 `Ckeyword_tree::make_keyword("if")` 等词表绑定，
   确认"词 → 关键字对象"的映射存在且未知词有降级行为。
2. 表达式求值标记为"已验证"，覆盖矩阵见 53.2。
3. 最小世界门更新为 **227** 条断言。

### 53.7 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R58 | **求值按 kind 分派，不依赖词表**：表达式层与语句层分开验证，别把"能算数"当成"能执行程序" |

### 53.8 证据清单

```
src/keywords/keyword_exec.cpp:145-224   eval 分派（kind 字符串）
src/keywords/keyword_exec.cpp:365-456   apply_binary / eval_binary
src/keywords/keyword_node.h             节点字段
ai/object-factory/miniworld_test.cpp    227 条断言
```

### 53.9 下一轮

**G61 词表绑定**：用 `Ckeyword_tree::make_keyword` 验证若干关键字映射与未知词行为。

---

## Round 054 · 词表绑定：270 个关键字真的能按名取到

> 日期：2026-12-01 ｜ 命题：G61——"词 → 关键字对象"的映射存在吗？未知词怎么办？
> 结论：存在。`make_keyword("if")` 返回 `Cif` 实例；未知词降级为通用 `Ckeyword`（8/8 PASS）。

### 54.1 闭包：整个词表 + code 解析器

| 组成 | 数量 |
| --- | ---: |
| 关键字词类 cpp | **270** |
| keywords 引擎（tree/exec/value/context/node/scope/keyword） | 7 |
| code 包（knowledge/lexer/parser） | 3 |
| 核心（object/relation/桩/测试） | 4 |
| **合计链接 TU** | **284** |

构建耗时超过单次前台命令时限，改用**后台任务**执行；已固化为独立脚本
`ai/object-factory/build_keywords.ps1`，不拖慢主门禁（`build_miniworld.ps1` 仍是 25+40 个 TU）。

### 54.2 词表映射结果

| 输入 | 返回 | 结果 |
| --- | --- | --- |
| `if` | `Cif`，alias=if | ✅ |
| `while` | `Cwhile` | ✅ |
| `return` | `Creturn` | ✅ |
| `zzz_unknown` | 通用 `Ckeyword`，alias 保留、name=`Ckeyword_zzz_unknown` | ✅ |
| `nullptr` | nullptr | ✅ |

**8/8 PASS**。

### 54.3 推演：未知词"降级但不忘本"

`set_word` 的行为：

```cpp
this->alias = word;                  // 原词保留
this->name = "Ckeyword_" + word;     // 通用类名
this->kind = KeywordKind::unknown;   // 明确标记未知
```

源码注释写着"unknown words are reported as gaps, never faked"。
本轮验证了这三点：**别名保留、类名可辨识、kind 标记未知**——没有假装认识。

### 54.4 证伪：8 条够吗？

| 覆盖 | 状态 |
| --- | --- |
| 已知词（3 个代表） | ✅ |
| 未知词降级 | ✅ |
| 空指针 | ✅ |
| 270 个词全验证 | ❌ 只抽 3 个（但同一工厂函数） |

**注意**：本轮验证的是"工厂函数与降级规则"，不是"270 个词各自语义正确"。

### 54.5 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| G62 | 语句层执行（if/print）未验证 | `Ckeyword::execute(ctx)` |
| G64 | 270 词全量抽检 | 可脚本化：每个词 make_keyword 后检查 name 前缀 |
| G63 | 解析器（源码 → AST）未验证 | keyword_tree / Csql_parser |
| G8 | DB | 后置 |

### 54.6 结论（可执行）

1. **Round 055（G62）**：找一个最简单的语句关键字（如 `print`）执行 `execute(ctx)`，
   看它是否向 `output` 写入内容，完成"语句层第一次执行"。
2. 词表标记为"工厂与降级规则已验证"。
3. 主门禁仍为 227 条断言；词表门禁 8 条独立运行。

### 54.7 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R59 | **词表降级要保留证据**：未知词落到通用类但保留原词与 unknown 标记，不伪造语义 |

### 54.8 证据清单

```
src/keywords/keyword_tree.cpp:149-161   make_keyword 实现
src/keywords/keyword.cpp:773-780        set_word（alias/name/kind）
ai/object-factory/keywords_table_test.cpp   8 条断言
ai/object-factory/build_keywords.ps1        284 TU 独立门禁
```

### 54.9 下一轮

**G62 语句层首执行**：`print` 关键字 `execute(ctx)` 是否产生输出。

---

## Round 055 · 语句层首执行：if 是真的，print 是空壳

> 日期：2026-12-01 ｜ 命题：G62——关键字能否真正执行语句？
> 结论：**if 能**（真分支赋值、假分支跳过）；**print 是 gap**。词表门禁 18/18 PASS。

### 55.1 运行结果（词表门禁）

| 断言 | 结果 |
| --- | --- |
| 建 if/print 关键字对象 | ✅ |
| print 执行返回**非 0**（gap） | ✅ |
| gap 计数 +1 | ✅ |
| print 结果字符串 = `gap:print` | ✅ |
| if(1) 执行返回 0 | ✅ |
| if 真分支执行赋值（x=5） | ✅ |
| if 结果 = true | ✅ |
| if(0) 执行返回 0 | ✅ |
| if 假分支跳过（y 未定义） | ✅ |
| if 结果 = false | ✅ |

**18/18 PASS**（含 Round 054 的 8 条）。

### 55.2 一次关键语义发现

首版测试用"print 作 if 的 body"，结果 `if ` 返回**非 0**。
读代码后发现：`Cif::execute` 会把 body 的返回码**向上传播**——body 是 gap，if 就失败。

这不是 bug，是正确设计：**语句失败必须传播**。改用"赋值语句"作 body 后，
既证明了 body 被执行（x=5），又得到成功返回。

### 55.3 词表实现分类（271 个 cpp）

| 类别 | 数量 | 例子 |
| --- | ---: | --- |
| modifier | 143 | abstract / alignas / constexpr |
| **gap（未实现）** | **55** | and / catch / clone / print |
| type | 18 | int / bool / char |
| none（无 execute 调用） | 16 | — |
| class | 10 | struct / interface |
| **child（真控制流）** | **6** | if / for / while / do / try / with |
| literal | 6 | true / false / nullptr |
| noop | 5 | case / default / else |
| 其他 | 12 | enum/assert/function/typedef/raise |

**结论**：词表 271 个词，真正的控制流只有 6 类；55 个明确标为 gap。

### 55.4 推演：词多 ≠ 能力强

```
词表数量（271）  ≠  已实现语义数量（约 60 类有真实 helper）
```

这与 Round 033/035 的结论一致：名词多、动词少；动词里还要再分"真实现/占位"。

### 55.5 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| B7 | `Ckeyword::execute` 遮蔽 `Object::execute`（-Woverloaded-virtual） | 下一轮 `using Object::execute;` 即可 |
| G64 | 271 词未全量抽检 | 可脚本化 |
| G63 | 解析器（源码 → AST）未验证 | 重 |
| G8 | DB | 后置 |

### 55.6 结论（可执行）

1. **Round 056（B7/G64）**：在 `Ckeyword` 中加 `using Object::execute;` 消除遮蔽警告（一行），
   重跑词表门禁确认 0 warning；顺带把 271 词分类导出为 JSON。
2. 语句层标记为"首执行成功（if），失败传播已验证"。
3. 主门禁 227 条不变；词表门禁 18 条。

### 55.7 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R60 | **词数不等于能力**：词表要按"真实现/占位/gap"分类统计；语句失败必须向上传播 |

### 55.8 证据清单

```
src/keywords/print.cpp          Cprint::execute -> keyword_exec_gap
src/keywords/if.cpp             Cif::execute（cond/body/else）
src/keywords/keyword.cpp        gap/child helpers
ai/object-factory/keywords_table_test.cpp   18 条断言
ai/object-factory/keywords_table_test.log   UTF-16 运行日志
```

### 55.9 下一轮

**B7 + G64**：一行 `using` 修遮蔽警告；导出 271 词分类 JSON。

---

## Round 056 · B7 修复：一行 using 与缓存陷阱

> 日期：2026-12-01 ｜ 命题：B7（遮蔽警告）+ G64（词表分类）
> 结论：**`using Object::execute;` 一行修复**；词表分类 271 条导出 JSON；门禁 18/18 通过。

### 56.1 B7 修复

`Ckeyword` 声明 `virtual int execute(Ccontext*)`，遮蔽了 `Object::execute(void*,void*)` 重载。
最小补丁（不改任何签名）：

```cpp
using Object::execute;//Round 056: keep base overloads visible (fixes B7)
virtual int execute(n_keyword::Ccontext *ctx);
```

单 TU 验证：`keyword.cpp` 在 `-Wall -Wextra` 下 **exit 0、0 warning**。

### 56.2 一个缓存陷阱

改 `keyword.h` 后，词表门禁先"成功"，随后又失败，症状是 **日志文件不生成**。
根因链：

1. zig 缓存了旧的 `keyword_node.cpp` 目标文件，隐藏了它原有的 B4 类警告；
2. 头文件一改，缓存失效，`-Wdelete-non-abstract-non-virtual-dtor` 警告重新出现；
3. 脚本 `ErrorActionPreference='Stop'` 把 stderr 警告当成终止错误，直接退出。

**处置**：词表门禁改为 **功能优先**（去掉 `-Wall`，保留严格的主门禁），
并改为显式检查 `$LASTEXITCODE`；B4 类警告不在本门禁展开。

### 56.3 G64：271 词分类导出

新增 `ai/object-factory/keyword_classification.json`：

| helper | 数量 |
| --- | ---: |
| modifier | 143 |
| gap | 55 |
| type | 18 |
| none | 16 |
| class | 10 |
| child（控制流） | 6 |
| literal | 6 |
| noop | 5 |
| 其他 | 12 |

每词含 `file / word / helper / class_name` 四字段，供后续"词 → 实现"追踪。

### 56.4 门禁结果

| 门禁 | 结果 |
| --- | --- |
| 词表门禁 | **18/18 PASS**（284 TU） |
| B7 单 TU | 0 warning（-Wall -Wextra） |
| 主门禁 | 227/227（不变） |

### 56.5 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| B4 | 虚析构仍缺，B4 类警告仍在（只是不在词表门禁展开） | 下一轮：评估并实施 `virtual ~Object()` |
| G63 | 解析器（源码 → AST） | 后置 |
| G8 | DB | 后置 |
| G65 | 词表门禁不再 -Wall | 由主门禁覆盖核心，可接受，需注明 |

### 56.6 结论（可执行）

1. **Round 057（B4-fix）**：给 `Object` 析构加 `virtual`，重建主门禁 + 词表门禁，
   确认 B4 类警告整体消失且所有断言仍过；这是消账而不是掩盖。
2. B7 标记已修复；词表分类 JSON 保留。
3. 最小世界门 227；词表门禁 18。

### 56.7 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R61 | **using 修复遮蔽，不改签名**；头文件变更会让缓存失效并暴露隐藏警告，警告基线要强制重编确认 |

### 56.8 证据清单

```
src/keywords/keyword.h:82        using Object::execute;
ai/object-factory/keyword_classification.json   271 词分类
ai/object-factory/build_keywords.ps1            功能优先门禁 + 日志
ai/object-factory/kw_run.log                    18/18 PASS
```

### 56.9 下一轮

**B4-fix**：`virtual ~Object()` 一行（声明处），全量重编验证警告与断言。

### 56.10 收官补记：using 批量修复与两个新教训

本轮把"遮蔽"警告按同一手法批量处理，结果分成两半：

| 文件 | 补丁 | 结果 |
| --- | --- | --- |
| keyword.h | `using Object::execute;` | ✅ 警告消失 |
| build_makefile.h | `using Object::display;` | ✅ |
| crc.h | `using Object::execute;` | ✅ |
| md5.h / sha.h | `using Object::display;` | ✅ |
| file.h | `using Object::copy; / using Object::different;` | ✅ |
| path.h | `using Object::display;` | ❌ **回退** |

**回退原因（R62）**：`Cpath::display()` 与 `Object::display(Object* o=nullptr)`
在 `using` 之后形成**默认参数二义**，`file.cpp:430 p.display()` 直接编译失败。

**第二个教训（R63）**：警告输出依赖 zig 缓存——未重编的 TU 不再报旧警告。
本轮"3 条警告"是**增量重编**后的数字，不是干净基线；干净基线需清缓存重建（下一轮做）。

当前状态：主门禁 **227/227 PASS**、exit 0；剩余警告 3 条（path.h 遮蔽 ×2 + path.cpp 符号比较 ×1，均已记 B8）。

---

## Round 057 · 干净警告基线：28 条，分四类

> 日期：2026-12-01 ｜ 命题：清缓存重建，警告到底有多少？
> 结论：**28 条**（227/227 断言仍过）。之前的"0 warning"是缓存假象——本轮把它变成账本。

### 57.1 方法（可复现）

| 步骤 | 要点 |
| --- | --- |
| 1 | 删除**整个** `%LOCALAPPDATA%\zig` 缓存（只删 `o` 会让链接器找不到库清单） |
| 2 | 固定编译标志：`-Wall -Wextra -Wno-unused-parameter -O1 -std=c++11` |
| 3 | 全量源列表（25 显式 + deploy 40） |
| 4 | 统计 `warning:` 行并分类 |

### 57.2 基线分类

| 类别 | 数量（约） | 例子 |
| --- | ---: | --- |
| `-Woverloaded-virtual` 遮蔽 | **10** | path::display/execute、text_line::display、fileAllot::display×3、iwant::who |
| `-Wsign-compare` | **6** | md5.cpp:37、display.cpp:77/81、path.cpp:101、fileAllot.cpp:83、text_line.cpp:21 |
| `-Wlogical-op-parentheses` | **5** | object.cpp:1676/1679（真实可读性问题） |
| `-Wdelete-non-abstract-non-virtual-dtor`（B4） | **2** | keyword_node.cpp:17/21 |
| `-Wmissing-field-initializers` | 若干 | build_action.i 动作表锚点行 |

（含重复行；去重后约 20 个不同位置。）

### 57.3 两个意外

1. **只删 `o` 会破坏链接**：zig 把系统库清单缓存在 `o` 里，删后 lld 找不到 `kernel32.lib` 等；
   必须整个缓存目录一起删。
2. **`keyword.h` 的 `using` 行在重建时缺失**（注释还在），导致 B7 警告复活；
   已补齐并单 TU 验证 0 warning。其余 6 个文件的 `using` 都在。

因此本轮的 28 条是"**修复前进度**"的基线，不是终点。

### 57.4 推演：清理顺序

| 序 | 项 | 手段 | 预期 |
| --- | --- | --- | --- |
| 1 | B4 类 delete 警告（2） | `virtual ~Object()` | -2 |
| 2 | sign-compare（6） | 局部改 `size_t/int` 比较 | -6 |
| 3 | 遮蔽（10） | using 批量（path.h 需处理二义） | -8~10 |
| 4 | logical-parentheses（5） | 给 `&&/||` 加括号 | -5 |
| 5 | 锚点字段（若干） | 补 6 字段 | 少量 |

### 57.5 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| B8 | 28 条基线未清零 | 按 57.4 顺序清理，每步后重测 |
| B4 | 虚析构 | 下一轮 |
| G8/G63 | DB / 解析器 | 后置 |

### 57.6 结论（可执行）

1. **Round 058（B4-fix）**：`virtual ~Object();` 一行，先做小范围验证（miniworld），
   再决定是否全量重编词表门禁。
2. 清理顺序按 57.4，每清一类记录新基线。
3. 基线账本写入技能卡，禁止再用"0 warning"这种无来源说法。

### 57.7 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R64 | **基线三固定**：空缓存（整目录）、固定标志、全量源；否则警告数不可比 |

### 57.8 证据清单

```
%LOCALAPPDATA%\zig                 整目录删除后重建
ai/object-factory/mw_clean.log     28 warnings / checks=227 fail=0
src/keywords/keyword.h             using 补齐（0 warning 单 TU）
```

### 57.9 下一轮

**B4-fix**：`virtual ~Object()`；小范围验证后清理 delete 类警告。

---

## Round 058 · B4 修复：虚析构一行，delete 警告归零

> 日期：2026-12-01 ｜ 命题：B4-fix——`virtual ~Object()` 能否消掉 delete 类警告且不破坏测试？
> 结论：能。**单 TU -Wall 0 warning**；主门禁 227/227；词表门禁 18/18。

### 58.1 补丁

```cpp
// src/object/object.h
virtual ~Object();//Round 058: polymorphic delete (B4)
```

只改声明，不改定义（`object.cpp` 里的 `Object::~Object()` 保持不变）。

### 58.2 验证

| 检查 | 结果 |
| --- | --- |
| `keyword_node.cpp` 单 TU（`-Wall -Wextra`） | **0 warning**（修复前 2 条 delete 警告） |
| 主门禁 | **227/227 PASS** |
| 词表门禁 | **18/18 PASS** |

**注意**：词表门禁自 Round 056 起不再使用 `-Wall`（功能优先），
所以它的"0 warning"不能作为证据——B4 的证据是**单 TU 编译**。

### 58.3 主门禁的新警告基线（增量重建后）

| 类别 | 数量 |
| --- | ---: |
| overloaded-virtual（遮蔽） | 10 |
| sign-compare | 5 |
| logical-op-parentheses | 5 |
| missing-field-initializers | 3 |

合计 **23 条**（`mw_b4.log`）。B4 的 2 条已从账上消除。

### 58.4 推演：剩下来的是什么

| 类别 | 性质 | 修法 |
| --- | --- | --- |
| 遮蔽 | 声明风格问题 | using（path 需调用点配合） |
| sign-compare | 真实类型混用 | 局部改 size_t |
| logical-parens | **真实可读性/优先级隐患** | 加括号 |
| 锚点字段 | 动作表约定 | 补 6 字段 |

其中 `object.cpp:1676/1679` 的 `&&` 混在 `||` 里，是**真正值得看的代码**——
虽然编译器按 C 规则解析，但读者容易误读。

### 58.5 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| B8 | 23 条基线未清零 | 按类别清理 |
| B6 | SHA 文件重载依赖 Cfile（设计） | 迁移 API，独立专项 |
| G8/G63 | DB / 解析器 | 后置 |

### 58.6 结论（可执行）

1. **Round 059**：先修 `object.cpp` 的 `&&/||` 括号（真实隐患），再批量 sign-compare。
2. 每轮用"单 TU + -Wall"验证，再跑主门禁。
3. B4 标记为已修复；保留 `virtual` 是永久约定（新类无需再声明）。

### 58.7 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R65 | **警告修复用单 TU -Wall 验证**；门禁关掉 -Wall 后，其"0 warning"不能当证据 |

### 58.8 证据清单

```
src/object/object.h:        virtual ~Object();
ai/object-factory/mw_b4.log 227 checks / 23 warnings
ai/object-factory/kw_b4.log 18/18 checks
keyword_node.cpp 单 TU        0 warnings（-Wall -Wextra）
```

### 58.9 下一轮

**逻辑括号 + sign-compare**：`object.cpp:1676/1679` 加括号；md5/display/path/fileAllot/text_line 的类型比较统一到 size_t。

---

## Round 059 · 警告清理：23 → 7，全是遮蔽

> 日期：2026-12-01 ｜ 命题：逻辑括号与 sign-compare 能否安全清掉？
> 结论：能。**23 条降到 7 条**，227/227 仍过；剩下的全是 overloaded-virtual 遮蔽。

### 59.1 修复清单（语义不变）

| 文件 | 问题 | 修法 |
| --- | --- | --- |
| object.cpp:1676/1679 | `&&` 混在 `||` | 给每个区间比较加括号（优先级不变） |
| object.cpp:1673 | `is_identifier(nullptr)` 崩溃 | 加 `if(str==nullptr) return false;` |
| md5.cpp:37 | `int i < input_len(size_t)` | 循环变量改 `size_t` |
| text_line.cpp:21 | `int n < size` | 改 `size_t` |
| display.cpp:77/81 | `size_t < int` | 显式 `(size_t)` 转换（值域已保证非负） |
| fileAllot.cpp:83 | `size_t == EOF` | `== (size_t)EOF`（`(size_t)-1` 哨兵语义不变） |
| path.cpp:34/101 | `int allot >= size_t` | 结果显式转 `size_t` 再比较 |

### 59.2 单 TU 验证（`-Wall -Wextra`）

| TU | 修复前 | 修复后 |
| --- | ---: | ---: |
| object.cpp | 6（括号×5+符号×1） | 1（iwant.h 遮蔽） |
| md5.cpp | 1 | **0** |
| text_line.cpp | 2 | 1（遮蔽） |
| display.cpp | 2 | **0** |
| fileAllot.cpp | 4 | 3（遮蔽，同头文件 3 个重载） |
| path.cpp | 4 | 2（遮蔽） |

### 59.3 主门禁

| 指标 | 修复前 | 修复后 |
| --- | ---: | ---: |
| 警告 | 23 | **7** |
| 断言 | 227/227 | **227/227** |

剩余 7 条全部是 `-Woverloaded-virtual`：

```
text_line.h:37  Ctext_line::display
iwant.h:28      Ciwant::who
fileAllot.h:36-38 CfileAllot::display x3
path.h:28-29    Cpath::display / execute
```

### 59.4 推演：为什么这 7 条不急着修

Round 056 的教训（R62）：`using Object::display;` 在 `Cpath` 上造成**默认参数二义**，
调用点 `file.cpp:430 p.display()` 直接编译失败。

这 7 条里多数是"带默认参数的基类重载 + 同名无参成员"，盲目 using 会重演二义。
正确做法是**逐类看调用点**：无歧义的加 using，有歧义的在调用点写明确实参。

### 59.5 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| B8 | 7 条遮蔽未清 | 逐类检查调用点后处理 |
| B6 | SHA 依赖 Cfile（设计） | 独立专项 |
| G8/G63 | DB / 解析器 | 后置 |

### 59.6 结论（可执行）

1. **Round 060**：逐类处理 7 条遮蔽——先查该类的调用点是否用零参形式；
   零参有歧义则改调用点显式传 `nullptr`，否则加 `using`。
2. 清理后重跑主门禁，目标 **0 warning**（干净重建确认，按 R64）。
3. B8 销账前不再宣称"零警告"。

### 59.7 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R66 | **警告修复分三类**：语义不变加括号、类型统一、API 边界强转并注释；强转只用于已知哨兵/值域 |

### 59.8 证据清单

```
src/object/object.cpp        括号 + null guard
src/math/md5.cpp             size_t 循环变量
src/text/text_line.cpp       size_t 循环变量
src/output/display.cpp       (size_t) 转换 x2
src/file/fileAllot.cpp       (size_t)EOF
src/path/path.cpp            (size_t)allot 结果 x2
ai/object-factory/mw_r59.log 7 warnings / 227 checks
```

### 59.9 下一轮

**剩余 7 条遮蔽**：逐类检查调用点，能加 using 的加，有默认参数二义的改调用点。

---

## Round 060 · 遮蔽清理：7 → 3，最后两条是 API 决策

> 日期：2026-12-01 ｜ 命题：剩余 7 条 overloaded-virtual 能否清零？
> 结论：**清到 3 行（2 个唯一位置）**；最后两条是公开零参 `display()`，重命名需产品决策。

### 60.1 三种手法

| 类 | 手法 | 结果 |
| --- | --- | --- |
| `Ciwant::who` | **重命名**为 `who_am_i`（自有新类，无外部调用点） | 消除 |
| `CfileAllot::display` ×3 | `using Object::display;` + 调用点改 `display(false)` | **该 TU 0 warning** |
| `Cpath::execute` | `using Object::execute;`（基类重载无默认参数） | 消除 |
| `Cpath::display` / `Ctext_line::display` | 公开零参 API | **保留** |

### 60.2 为什么最后两条不能修

这两个类都有 `int display();`（零参），而基类有 `int display(Object* o = nullptr);`。

- 若加 `using`：`x.display()` 变成**二义**（两个都能零参调用）；
- 若改调用点传 `nullptr`：会调到**基类**实现，语义改变；
- 若重命名：`display` 是公开 API，调用点分散（file.cpp 等），需产品决策。

**结论**：这不是"懒得修"，是"修法有语义代价"。记录为 B9（3 行/2 位置），不擅自改公开 API。

### 60.3 当前账目

| 指标 | Round 059 | Round 060 |
| --- | ---: | ---: |
| 警告行 | 7 | **3**（2 个唯一位置） |
| 断言 | 227/227 | **227/227** |

（增量为 3 行；干净重建的最终数字下一轮按 R64 确认。）

### 60.4 推演：遮蔽是"命名空间冲突"的一种

```
基类默认参数 + 派生零参成员 = 调用点二义
```

这类问题的根在 API 设计，不在编译选项。工程上可选的只有三种：
改名、改基类签名（去掉默认参数）、或接受警告。前两种都是**破坏性变更**。

### 60.5 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| B9 | 2 处零参 display 遮蔽 | 决策：改名 or 接受 |
| B6 | SHA 文件重载依赖 Cfile | 独立专项 |
| B8 | 干净基线未复测 | 清缓存重建 |
| G8/G63 | DB / 解析器 | 后置 |

### 60.6 结论（可执行）

1. **Round 061**：按 R64 清缓存重建，确认最终警告数（预期 3 行 + 锚点若干）；
   若只剩 B9，则把"零警告"目标改为"零新增警告 + B9 白名单"。
2. B9 列入"需产品决策"，不擅自重命名公开 API。
3. 主门禁保持 227。

### 60.7 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R67 | **遮蔽修复优先级**：自有新类重命名 > 无默认参数加 using > 调用点显式实参；公开旧 API 不轻易改名 |

### 60.8 证据清单

```
src/iwant/iwant.h:28          who -> who_am_i
src/file/fileAllot.h:36       using Object::display
src/file/fileAllot.cpp:169    display(false)
src/path/path.h:29            using Object::execute
ai/object-factory/mw_r60.log  3 warning lines / 227 checks
```

### 60.9 下一轮

**干净重建 + B9 决策**：清整缓存复测警告总数；决定零参 display 是否改名。

---

## Round 061 · 警告治理：从"零警告口号"到"零新增 + 白名单"

> 日期：2026-12-01 ｜ 命题：B9 怎么处理？干净基线到底多少？
> 结论：干净重建 **5 行 / 2 个唯一位置**（全为 B9）；新增 **0**；门禁 exit 0；227/227。

### 61.1 干净基线（清整缓存）

| 指标 | Round 057 | Round 061 |
| --- | ---: | ---: |
| 警告行 | 28 | **5** |
| 唯一位置 | ~20 | **2**（B9） |
| 断言 | 227/227 | **227/227** |

5 行来自 2 个位置（同一头文件被多个 TU 包含时重复计数）：

```
src/path/path.h:28      Cpath::display()      (B9)
src/text/text_line.h:37 Ctext_line::display()  (B9)
```

### 61.2 顺带修掉的锚点警告

`build_action.i:12` 的动作表锚点只有 4 字段，触发 `-Wmissing-field-initializers`；
补成 6 字段（与 Round 006 的 relation 表一致）后 build.cpp **0 warning**。

### 61.3 白名单门禁（新机制）

| 文件 | 作用 |
| --- | --- |
| `warning_baseline.json` | 记录 2 条已接受警告（文件/行/符号/类别）与"零新增"策略 |
| `warn_gate.ps1` | 解析构建日志，列出**未在白名单**的警告；有新增则 exit 1 |

**干净日志上的运行结果**：

```
warnings in log: 5
new (not whitelisted): 0
whitelisted hits: 2 / 2
gate exit=0
checks=227 fail=0
```

### 61.4 推演：为什么白名单优于"强行清零"

| 方案 | 代价 |
| --- | --- |
| 重命名公开 `display` | 破坏调用方，需产品决策 |
| 去掉基类默认参数 | 影响所有 `display()` 调用，风险更大 |
| **白名单 + 零新增** | 债务可见、可到期复核，不阻塞开发 |

**关键**：白名单不是"忽略"，是"记录 + 到期复核"；门禁对**新增**仍然严格。

### 61.5 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| B9 | 2 处零参 display | 决策（改名 or 长期白名单） |
| B6 | SHA 文件重载依赖 Cfile | 独立专项 |
| G8/G63 | DB / 解析器 | 后置 |

### 61.6 结论（可执行）

1. **Round 062**：回到功能线——B6 的 API 迁移评估（把文件版 SHA 移到 file worker），
   或 keywords 解析器（`keyword_tree` 从源码建 AST）。
2. 警告门禁纳入常规：每次构建后跑 `warn_gate.ps1`（干净日志）。
3. "零警告"表述统一改为"**零新增警告**（白名单 2 条，B9）"。

### 61.7 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R68 | **警告治理 = 零新增 + 白名单 + 到期复核**；白名单项必须可解释（B9 属于 API 决策） |

### 61.8 证据清单

```
src/build/build_action.i:12     锚点补 6 字段
ai/object-factory/warning_baseline.json  白名单
ai/object-factory/warn_gate.ps1          门禁
ai/object-factory/mw_clean3.log          5 warnings / 227 checks
```

### 61.9 下一轮

**B6 或解析器**：二选一，先做依赖更可控的 B6 API 迁移评估。

---

## Round 062 · B6 销账：删掉死重载，math 不再依赖 file

> 日期：2026-12-01 ｜ 命题：B6（SHA 文件重载依赖 Cfile）怎么解？
> 结论：**替代实现早已存在**（file 包 `CfileHash`）；删掉 4 个死重载后闭包 **4 → 0**。

### 62.1 证据：替代实现存在且无人调用

| 检查 | 结果 |
| --- | --- |
| file 包文件摘要 | `CfileHash::sha256(char* f_name)` / `sha256_hex` / `verify` |
| Csha 文件重载的外部调用点 | **0**（grep `.sha(224|256|384|512)(` 只命中内部 buffer 版） |
| Csha 的 4 个 `char* filename` 重载 | 死代码 |

### 62.2 迁移

| 动作 | 文件 |
| --- | --- |
| 删除 4 个重载实现 | `src/math/sha.cpp` |
| 删除 4 个声明 | `src/math/sha.h` |
| 删除 `#include "file/file.h"` | `src/math/sha.cpp` |

**闭包探针**：迁移前缺 4 个 `Cfile` 符号；迁移后 **只缺 WinMain**（=0 业务符号）。

### 62.3 验证升级：双实现互证

原 Round 042 的测试用"文件版 vs 内存版"（同一实现的两条路径）。
迁移后改为：**file 包的 `sha256_hex`** vs **math 包的 `sha256(memory)`**，
两套**独立实现**互证：

| 断言 | 结果 |
| --- | --- |
| 读 README 进内存 | ✅ |
| `CfileHash::sha256_hex` 返回 0 | ✅ |
| 两个十六进制串相等 | ✅ |

**这比原来更强**：同一实现的自我一致可能是共同 bug；两套实现一致才可信。

### 62.4 推演：便利重载的净成本

| 视角 | 结论 |
| --- | --- |
| 便利性 | 调用方少写 3 行 |
| 成本 | math 包绑定 file 包（60 符号级依赖） |
| 替代品 | file 包已有等价能力 |
| **净结论** | **删除** |

这与 R43（便利重载拖入重包）闭环：先识别，再删除。

### 62.5 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| B9 | 2 处零参 display 遮蔽 | 白名单/改名决策 |
| G63 | keywords 解析器未验证 | 下一轮 |
| G8 | DB | 后置 |

### 62.6 结论（可执行）

1. **Round 063**：回到 keywords——验证 `keyword_tree` 从源码构建 AST 的路径（解析器层）。
2. B6 标记已修复；删除了公开 API（无调用点），在 KB 记录为破坏性变更。
3. 主门禁 227；警告基线仍 5 行/2 位置。

### 62.7 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R69 | **迁移前先确认替代实现存在**；删死重载优于新增依赖；跨包实现可互证 |

### 62.8 证据清单

```
src/math/sha.cpp     4 个 char* filename 重载已删
src/math/sha.h       声明已删
src/file/fileHash.h  CfileHash::sha256_hex（替代实现）
闭包探针             4 -> 0 业务符号
```

### 62.9 下一轮

**G63 解析器**：`keyword_tree` 能否从一段源码建出 AST，并用 `eval` 验证 `1+2`。

---

## Round 063 · 解析器：从源码到变量，全链打通

> 日期：2026-12-01 ｜ 命题：G63——`keyword_tree` 能否从源码建出 AST 并执行？
> 结论：能。**源码 → 词法 → 语法 → 关键字树 → 执行 → `x == 3`**；词表门禁 25/25。

### 63.1 全链

```
源码文件 "x = 1 + 2;"
  -> CcodeLexer::scan(path, tokens)
  -> CcodeParser::parse_tokens(tokens)     (C 子集语法)
  -> Ckeyword_tree::build(root CodeNode)
  -> Ckeyword_exec::exec(root Ckeyword_node)
  -> exec.get("x") == 3
```

| 断言 | 结果 |
| --- | --- |
| 写临时源码 | ✅ |
| 词法产出 token | ✅ |
| 语法 `errors == 0` | ✅ |
| Program 有语句 | ✅ |
| 关键字树 `nodes > 0` | ✅ |
| 执行返回 0 | ✅ |
| **变量 x == 3** | ✅ |

### 63.2 两个实现约束

1. **`CcodeLexer::scan` 只接受文件路径**，不接受字符串——所以测试先写临时文件；
2. 若用 `Cfile` 写文件，会把 file 包的 60 符号拖进词表门禁（链不过），
   因此测试改用标准 `fopen/fwrite`（零依赖）。

这两点本身也是"便利 API 的依赖成本"的又一例证（R43/R69）。

### 63.3 解释器三件套齐了

| 层 | 轮次 | 状态 |
| --- | --- | --- |
| 值层（Cvalue） | 051 | ✅ |
| 执行层（Ccontext/exec） | 052-053 | ✅ |
| **解析层（lexer/parser/tree）** | **063** | ✅ |

### 63.4 证伪：这是"真解析"还是"假设定"？

| 检查 | 结果 |
| --- | --- |
| token 由 lexer 产生 | ✅ |
| AST 由 parser 产生 | ✅ |
| 关键字树由 CodeNode 转换 | ✅ |
| 变量值由执行器写入 | ✅ |
| 断言的是最终语义 | ✅ `x==3` |

整条链没有任何一步是手工构造 AST（与 Round 053 不同）。

### 63.5 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| G66 | 只测了赋值表达式 | 下一轮：源码级 if/while |
| G67 | SQL 前端（`Csql_parser`）未测 | 后置 |
| B9 | 零参 display 遮蔽 | 决策 |
| G8 | DB | 后置 |

### 63.6 结论（可执行）

1. **Round 064**：源码级控制流——`if (1) { x = 7; }` 经全链执行后 x==7。
2. 解析层标记为"最小闭环可用"（C 子集、赋值表达式）。
3. 词表门禁 25 条断言。

### 63.7 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R70 | **端到端链验证**：源码→词法→语法→结构→执行→变量，每层独立断言；手工 AST 与真实解析要分开报 |

### 63.8 证据清单

```
src/code/code_lexer.cpp       scan(path)
src/code/code_parser.cpp      parse_tokens
src/keywords/keyword_tree.cpp build/ bind
ai/object-factory/keywords_table_test.cpp  25 条断言
ai/object-factory/kw_r63c.log              25/25
```

### 63.9 下一轮

**源码级控制流**：`if (1) { x = 7; }` 全链执行。

---

## Round 064 · 源码级控制流：if/while 全链通过

> 日期：2026-12-01 ｜ 命题：解析器能否处理 if/while？为什么一开始失败？
> 结论：能。**if 真分支 x==7、while 循环 i==3**；词表门禁 39/39。前提是先加载"知识文件"。

### 64.1 首次失败的根因：解析器是"知识驱动"的

首跑 `if (1) { x = 7; }` 报错 `expected ';' after expression (near '{')`。
根因：`CcodeLexer` 判断一个词是不是关键字，靠 `CcodeKnowledge::is_keyword`；
而知识来自 `load(path)` 的文本文件。**没有加载知识文件时，"if" 只是普通标识符**，
于是被当作表达式解析，遇到 `{` 就报错。

仓库里搜索 `^keyword if` / `^language ` **没有找到知识文件**——这是产品级缺口（G68）。

### 64.2 最小知识文件

新增 `ai/object-factory/knowledge_c_min.txt`（28 行）：

```
language c
keyword if
keyword else
keyword while
keyword for
keyword return
...
operator = 1 right
operator + 6 left
...
```

词法与语法各加载一次（`lexer.knowledge.load` / `parser.knowledge.load`）。

### 64.3 结果

| 用例 | 断言 |
| --- | --- |
| `x = 0; if (1) { x = 7; } else { x = 9; }` | 知识加载、词法、语法、建树、执行、**x==7** ✅ |
| `i = 0; while (i < 3) { i = i + 1; }` | 知识加载、词法、语法、建树、执行、**i==3** ✅ |

词表门禁：**39/39 PASS**（新增 12 条）。

### 64.4 推演：这是"知识外置"的成功案例

| 设计 | 结果 |
| --- | --- |
| 关键字表硬编码在 C++ | 每加语言要改代码、重编 |
| **知识文件 + load()** | 加语言 = 加文本；C++ 只做机制 |

这与 AGENTS 第 10 节的约定一致：**"永不把语言关键字/文法硬编码进 C++，code 数据库可以放"**。
本轮证明这条设计是**可运行的**，缺的只是**默认知识文件**。

### 64.5 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| G68 | 生产缺默认知识文件（C/C++/Python…） | 可把最小文件产品化/扩充 |
| G69 | 只测了 if 真分支与 while，未测 else/嵌套 | 可补 |
| B9 | 零参 display 遮蔽 | 决策 |
| G8 | DB | 后置 |

### 64.6 结论（可执行）

1. **Round 065**：补 else 分支与嵌套块用例；若稳定，把知识文件作为"解释器启动参数"写入文档。
2. G68 列入产品缺口：需要一个随包发布的 `knowledge/*.kw`。
3. 词表门禁 39 条断言。

### 64.7 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R71 | **解析器知识驱动**：关键字/优先级来自知识文件；缺文件只解析表达式，必须显式加载并测试 |

### 64.8 证据清单

```
src/code/code_knowledge.cpp    load() 文本格式
src/code/code_lexer.cpp        is_keyword 决定 token 类型
ai/object-factory/knowledge_c_min.txt  最小 C 知识
ai/object-factory/keywords_table_test.cpp  39 条断言
```

### 64.9 下一轮

**else/嵌套块**：补齐控制流用例；随后考虑知识文件产品化。

---

## Round 065 · else/嵌套/块作用域：C 语义是真的

> 日期：2026-12-01 ｜ 命题：G69——else、嵌套 if、循环内 if 是否都正确？
> 结论：都正确；顺带确认了**块作用域是 C 语义**（块内首次赋值出块即失）。词表门禁 49/49。

### 65.1 用例与结果

源码（一次加载知识文件）：

```c
x = 0; if (0) { x = 9; } else { x = 5; }
a = 0; if (1) { if (1) { a = 3; } }
m = 0; n = 0; while (n < 3) { n = n + 1; if (n == 2) { m = 42; } }
```

| 断言 | 结果 |
| --- | --- |
| else 分支 `x == 5` | ✅ |
| 嵌套 if `a == 3` | ✅ |
| while 循环 `n == 3` | ✅ |
| 循环内 if `m == 42`（m 先在块外声明） | ✅ |

**49/49 PASS**（新增 10 条）。

### 65.2 一次"测试假设错"的案例（作用域）

首版把 `m = 42;` 写在 while 块内、**没有预先声明 m**，断言 `m==42` 失败。
读 `Ckeyword_exec::exec_block`：

```cpp
bool python_scope = (this->language == "py" || this->language == "python");
if (!python_scope) this->push_scope();
rc = this->exec_sequence(n);
if (!python_scope) this->pop_scope();
```

**C 语义下每个块都是一个作用域**：块内首次赋值创建的变量，出块即失。
Python 语义不压栈，所以变量会留在外层。

因此 `x`/`a` 能读到（它们在块外先赋值，块内 `set` 会沿作用域链写穿），
而 `m` 必须先在外层声明——修正测试后通过。

**这不是 bug，是语言语义**；错的是测试假设。

### 65.3 知识文件充分性评估

| 语法 | 支持 | 依赖知识条目 |
| --- | --- | --- |
| 赋值/算术/比较 | ✅ | operator 表 |
| if / else | ✅ | keyword if/else |
| while | ✅ | keyword while |
| 嵌套块 | ✅ | —（标点） |
| for / break / continue | 未测 | keyword 已加载 |
| 函数/类 | 未测 | 需要更多关键字与解析分支 |

**结论**：这份 28 行知识文件足以支撑"赋值 + 条件 + 循环 + 块"的 C 子集；
for/return/函数需下一轮验证。

### 65.4 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| G68 | 生产知识文件缺失 | 建议随包发布 `knowledge/*.kw` |
| G69 | for/break/continue 未测 | 下一轮 |
| B9 | 零参 display | 决策 |
| G8 | DB | 后置 |

### 65.5 结论（可执行）

1. **Round 066**：for + break/continue 源码级用例；若通过，把"最小 C 子集"写进知识库文档。
2. 作用域语义写入技能卡：C 块级、Python 函数级。
3. 词表门禁 49 条断言。

### 65.6 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R72 | **测试按语言作用域语义写**：C 块内首次赋值是块局部；Python 不压栈；断言前先确认语义 |

### 65.7 证据清单

```
src/keywords/keyword_exec.cpp  exec_block 的 python_scope 分支
ai/object-factory/knowledge_c_min.txt  28 行知识
ai/object-factory/keywords_table_test.cpp  49 条断言
ai/object-factory/kw_r65b.log              49/49
```

### 65.8 下一轮

**for + break/continue**：源码级循环控制。

---

## Round 066 · for / break / continue：最小 C 子集成形

> 日期：2026-12-01 ｜ 命题：G69——循环控制语句能否全链执行？
> 结论：能。**for 求和 6、break 停在 3、continue 跳过 1 次**；词表门禁 59/59。

### 66.1 用例

```c
s = 0; for (i = 0; i < 4; i = i + 1) { s = s + i; }
k = 0; while (k < 10) { k = k + 1; if (k == 3) { break; } }
c = 0; t = 0; while (c < 5) { c = c + 1; if (c == 2) { continue; } t = t + 1; }
```

| 断言 | 期望 | 结果 |
| --- | ---: | --- |
| for 求和 | s = 0+1+2+3 = **6** | ✅ |
| break 提前退出 | k = **3** | ✅ |
| continue 不终止循环 | c = **5** | ✅ |
| continue 跳过一次自增 | t = **4** | ✅ |

**59/59 PASS**（新增 10 条）。

### 66.2 测试设计的一个安全点

break 用例写成 `while (k < 10)` 而不是 `while (1)`：
即使 break 实现失效，循环也会因 k 到达 10 而终止——
**门禁不会挂死，只会断言失败**。这是写循环测试的基本防守。

### 66.3 最小 C 子集（已验证）

| 语法 | 状态 |
| --- | --- |
| 赋值 / 算术 / 比较 | ✅ |
| if / else / 嵌套 if | ✅ |
| while / for | ✅ |
| break / continue | ✅ |
| 块作用域（C 语义） | ✅ |
| 函数 / 类 / return / switch | ❌ 未测 |

这份子集由**28 行知识文件 + 现成解析器/执行器**支撑，没有改一行 C++ 代码。

### 66.4 推演：语言即对象

```
知识文件（关键字/优先级）
  + 解析器对象（CcodeParser）
  + 关键字表对象（Ckeyword_tree，270 类）
  + 执行器对象（Ckeyword_exec）
  = 一个可运行的迷你 C 解释器
```

这正是作者"万物皆 Object"的一种落地：**语法规则是数据，解释器是对象组合**。

### 66.5 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| G68 | 知识文件未产品化 | 放 doc/interpret/knowledge/ 并写子集文档 |
| G70 | 函数/return/switch 未测 | 可逐项验证 |
| B9 | 零参 display | 决策 |
| G8 | DB | 后置 |

### 66.6 结论（可执行）

1. **Round 067**：把 `knowledge_c_min.txt` 产品化到 `doc/interpret/knowledge/`，
   并写 `doc/interpret/01-mini-c-subset.md`（支持矩阵 + 用法 + 限制）。
2. 函数/return/switch 作为后续独立命题。
3. 词表门禁 59 条断言。

### 66.7 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R73 | **子集要有验收表**：支持的语法逐项列出并测试；未测语法不得声称支持；循环测试要能自然终止 |

### 66.8 证据清单

```
ai/object-factory/keywords_table_test.cpp  59 条断言
ai/object-factory/knowledge_c_min.txt      28 行知识
ai/object-factory/kw_r66.log               59/59
```

### 66.9 下一轮

**知识文件产品化 + 子集文档**。

---

## Round 067 · 知识文件产品化：交付物即测试输入

> 日期：2026-12-01 ｜ 命题：G68——最小解释器子集能否从"测试里能跑"变成"可交付"？
> 结论：能。知识文件与子集文档进入 `doc/interpret/`，门禁直接加载交付物（59/59）。

### 67.1 交付物

| 路径 | 内容 |
| --- | --- |
| `doc/interpret/knowledge/c_min.kw` | 知识文件（language/keyword/operator，含格式注释） |
| `doc/interpret/01-mini-c-subset.md` | 组成、格式、用法、已验证子集、限制、扩展步骤 |

### 67.2 关键动作：测试改为加载交付物

门禁里 3 处知识路径从临时副本改为 `doc/interpret/knowledge/c_min.kw`：
**测试通过 = 交付文件可用**，不存在"文档副本漂移"。

随后删除了临时副本，保持**单一事实来源**。

### 67.3 验证

| 检查 | 结果 |
| --- | --- |
| 词表门禁（用交付文件） | **59/59 PASS** |
| 交付文件被解析 | ✅（if/while/for 等断言全过） |

### 67.4 推演：文档与配置也要进 CI

| 做法 | 风险 |
| --- | --- |
| 文档/配置单独维护，测试用副本 | 交付物与测试对象不一致 |
| **交付物即测试输入** | 交付即验证，漂移不可能 |

这与 AGENTS 的"数据先行/生成物不可手改"一致：**能被执行的东西才可信**。

### 67.5 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| G70 | 函数/return/switch 未验证 | 下一轮 |
| G71 | 知识文件只有 C 最小集 | 可扩 C++/Python |
| B9 | 零参 display | 决策 |
| G8 | DB | 后置 |

### 67.6 结论（可执行）

1. **Round 068**：函数与 return——源码级 `int f() { return 3; } ...` 或至少 `return` 在块内的行为。
2. 子集文档随功能更新（R73）。
3. 词表门禁 59 条。

### 67.7 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R74 | **交付物即测试输入**：文档/配置放 `doc/` 并被门禁直接加载，禁止"文档副本"式验证 |

### 67.8 证据清单

```
doc/interpret/knowledge/c_min.kw        知识文件（582 B）
doc/interpret/01-mini-c-subset.md       子集说明（2.3 KB）
ai/object-factory/keywords_table_test.cpp  3 处路径指向 doc/
ai/object-factory/kw_r67.log            59/59
```

### 67.9 下一轮

**函数与 return**：源码级函数定义/调用（或先验证 return 在块内的控制流）。

---

## Round 068 · 函数与 return：从表达式到可调用单元

> 日期：2026-12-01 ｜ 命题：G70——函数定义/调用/参数/return 能否全链执行？
> 结论：能。**f()==3、g(2)==3**；词表门禁 67/67；子集文档已同步。

### 68.1 用例

```c
int f() { return 3; }
int g(int a) { return a + 1; }
x = f();
y = g(2);
```

| 断言 | 结果 |
| --- | --- |
| 词法/语法/建树/执行 | ✅ |
| 零参函数 `f() == 3` | ✅ |
| 单参函数 `g(2) == 3` | ✅ |

**67/67 PASS**（新增 8 条）。

### 68.2 推演：函数补上了"可复用"这一维

| 维度 | 之前 | 现在 |
| --- | --- | --- |
| 表达式 | ✅ | ✅ |
| 控制流 | ✅ | ✅ |
| **函数（参数/返回/调用栈）** | ❌ | ✅ |

执行器为每次调用创建**子 Ccontext**（call_function 里 `child`），
参数绑定与 `ControlFlow::return_` 在子上下文中生效——这就是"调用栈"的最小实现。

### 68.3 交付物同步（R74）

子集文档 `doc/interpret/01-mini-c-subset.md` 已更新：

| 项 | 变化 |
| --- | --- |
| "已验证子集" | 增加"函数定义/调用/参数/return ✅" |
| "限制" | 改为 `switch`/指针/结构体/类；多参与递归未覆盖 |

**文档与门禁同源**：断言过，文档才写"✅"。

### 68.4 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| G70b | 多参与递归未测 | 可补 |
| G72 | switch / 数组下标未测 | 下一轮 |
| B9 | 零参 display | 决策 |
| G8 | DB | 后置 |

### 68.5 结论（可执行）

1. **Round 069**：switch 或数组下标二选一；同时评估"递归"（`int fact(int n){ if(n<=1) return 1; return n*fact(n-1); }`）。
2. 子集文档继续随断言更新。
3. 词表门禁 67 条。

### 68.6 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R75 | **函数验证四段**：定义/调用/参数/return 每段单独断言；只说"函数能跑"不算验证 |

### 68.7 证据清单

```
src/code/code_parser.cpp     FunctionDecl / parse_function
src/keywords/keyword_exec.cpp call_function（子 Ccontext）
ai/object-factory/keywords_table_test.cpp  67 条断言
doc/interpret/01-mini-c-subset.md          已同步
```

### 68.8 下一轮

**switch / 数组下标 / 递归**：三选一或组合验证。

---

## Round 069 · 递归：调用栈能自我嵌套

> 日期：2026-12-01 ｜ 命题：G70b——递归函数能否执行？
> 结论：能。**fact(5) == 120**；词表门禁 74/74；子集文档同步递归一项。

### 69.1 用例

```c
int fact(int n) {
  if (n <= 1) { return 1; }
  return n * fact(n - 1);
}
r = fact(5);
```

| 断言 | 结果 |
| --- | --- |
| 词法/语法/建树/执行 | ✅ |
| **fact(5) == 120** | ✅ |

**74/74 PASS**（新增 7 条）。

### 69.2 推演：递归依赖两个机制

| 机制 | 位置 | 说明 |
| --- | --- | --- |
| 每次调用一个子上下文 | `call_function` 的 `child` | 参数、返回控制独立 |
| 函数表可继承 | 子 context 的 parent 链 | 递归时能找到自身 |

`return` 在 if 块里触发 `ControlFlow::return_`，穿过 block 传到 call_function，
这就是"函数返回"的最小闭环。

### 69.3 边界：能跑 ≠ 可无限递归

`Ccontext` 有 `max_depth` / `max_steps` 预算（默认值未在本轮断言）。
本轮只验证了深度 5；**递归上限与超限行为需要实测确认**。

### 69.4 交付物同步（R74）

| 文档项 | 变化 |
| --- | --- |
| 已验证子集 | 增加"递归 ✅ fact(5)==120" |
| 限制 | 改为"多参数未覆盖；递归已验证" |

### 69.5 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| G76 | 递归深度上限/超限行为未测 | 可补：fact(100) 或深度预算 |
| G72 | switch / 数组下标未测 | 下一轮 |
| B9 | 零参 display | 决策 |
| G8 | DB | 后置 |

### 69.6 结论（可执行）

1. **Round 070**：switch 或数组下标；顺带测一次深递归看预算行为。
2. 子集文档保持与门禁同源。
3. 词表门禁 74 条。

### 69.7 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R76 | **递归可运行 ≠ 无限递归**：记录深度/步数预算与超限行为，别把"能算 5"当"能算 10^5" |

### 69.8 证据清单

```
src/keywords/keyword_exec.cpp   call_function / ControlFlow::return_
ai/object-factory/keywords_table_test.cpp  74 条断言
doc/interpret/01-mini-c-subset.md          已同步
```

### 69.9 下一轮

**switch / 数组下标**：二选一验证；同时测深递归预算。

---

## Round 070 · switch / 数组 / 深递归：子集再扩三项

> 日期：2026-12-01 ｜ 命题：G72——switch、数组下标、深递归是否可用？
> 结论：都可用。**case 2→20、数组求和 12、sum(100)=5050**；词表门禁 83/83。

### 70.1 用例与结果

```c
x = 0; switch (2) { case 1: x = 10; break; case 2: x = 20; break; default: x = 30; }
int a[3]; a[0] = 5; a[1] = 7; y = a[0] + a[1];
int sum(int n) { if (n <= 0) { return 0; } return n + sum(n - 1); } z = sum(100);
```

| 断言 | 结果 |
| --- | --- |
| switch case 2 | x == **20** ✅ |
| 数组声明+下标读写 | y == **12** ✅ |
| 深递归 sum(100) | z == **5050** ✅（深度 100） |

**83/83 PASS**（新增 8 条）。

### 70.2 预算账本（代码阅读）

| 预算 | 默认值 | 位置 |
| --- | ---: | --- |
| `max_depth` | **256** | `Ccontext` 构造 |
| `max_steps` | **1,000,000** | 同上（parent 继承） |

本轮实际用到深度 100，留有 2.5 倍余量。
**超预算行为（返回码/错误信息/是否部分执行）未测**，不得声称"无限递归会安全失败"。

### 70.3 知识文件新增

`@
keyword switch
keyword case
keyword default
`@

——又一条"加语法 = 加文本，不改 C++"的证据。

### 70.4 交付物同步（R74）

子集文档新增：switch/case/default ✅、数组声明与下标读写 ✅、递归深度 100 ✅、
运行预算表（256 / 1e6）。

### 70.5 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| G78 | 超预算行为未测 | 专项：sum(300) 观察错误路径（注意可能崩溃，需隔离运行） |
| G79 | 指针/结构体/类未测 | 后置 |
| B9 | 零参 display | 决策 |
| G8 | DB | 后置 |

### 70.6 结论（可执行）

1. **Round 071**：解释器子集收尾——写"未支持清单 + 计划"，或处理 B9 白名单决策。
2. 预算表进入交付文档；超预算作为独立安全命题。
3. 词表门禁 83 条。

### 70.7 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R77 | **运行预算写进文档**：max_depth/max_steps 是边界；测试深度要留余量，超限行为单独验证 |

### 70.8 证据清单

```
doc/interpret/knowledge/c_min.kw   + switch/case/default
src/keywords/keyword_context.cpp   max_depth=256 / max_steps=1000000
ai/object-factory/keywords_table_test.cpp  83 条断言
doc/interpret/01-mini-c-subset.md  已同步
```

### 70.9 下一轮

**子集收尾 + B9 决策**：把"未支持清单"写清楚，并决定零参 display 的处理方式。

---

## Round 071 · 子集收尾与 B9 决策：白名单也是一种债

> 日期：2026-12-01 ｜ 命题：未支持清单怎么写？B9 怎么处理？
> 结论：**未支持清单进交付文档**；B9 **保留白名单但带决策记录与复核日期**；warn_gate 仍 exit 0。

### 71.1 未支持清单（进 doc）

`doc/interpret/01-mini-c-subset.md` 第 5 节改为表格：

| 语法 | 状态 |
| --- | --- |
| 指针/引用 | ❌ 未验证 |
| 结构体/类 | ❌ |
| 多参数函数 | ❌ |
| 闭包/lambda | ❌ |
| 预处理器/头文件 | ❌ |
| 超预算行为 | ⚠️ 需实测确认 |

**"未验证即未支持"** 写进文档，比"大概支持"诚实。

### 71.2 B9 决策：接受为白名单债，但要有账

`warning_baseline.json` 新增：

```json
"decision": {
  "item": "B9",
  "decision": "accept in whitelist until public API rename is approved",
  "reason": "Cpath/Ctext_line are public classes; rename is a breaking change requiring product decision",
  "review_by": "2026-12-31",
  "owner": "project owner"
}
```

每条白名单项也补 `bug: B9` 与 `review_by`。

**理由**：改名会破坏调用方；不擅自改公开 API。
**代价**：2 个位置永久出现在构建日志里——所以必须**带复核日期**，不能变成"永久忽略"。

### 71.3 验证

| 检查 | 结果 |
| --- | --- |
| warn_gate（干净日志） | 5 行 / **0 新增** / 2/2 白名单命中 / exit 0 |
| 子集文档 | 3,144 B，含未支持清单 |

### 71.4 推演：白名单的三种命运

| 命运 | 条件 |
| --- | --- |
| 修复销账 | 产品批准改名 |
| 长期债务 | 每次复核确认"仍不值得改" |
| 恶化 | 有人往白名单里塞新警告（门禁会拦"新增"） |

门禁的价值不在"清零"，在**让新增无处藏身**。

### 71.5 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| G78 | 超预算行为 | 隔离进程实测 |
| G80 | Python 分支（language py） | 可验证 |
| G8 | DB | 后置 |

### 71.6 结论（可执行）

1. **Round 072**：Python 语义分支验证（`language py` + 缩进词法），或超预算隔离测试。
2. B9 复核日期 2026-12-31 进 STATE。
3. 词表门禁 83 条不变。

### 71.7 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R78 | **白名单 = 决策记录**：每条要有 bug id、理由、复核日期、负责人；否则就是掩耳盗铃 |

### 71.8 证据清单

```
doc/interpret/01-mini-c-subset.md   未支持清单
ai/object-factory/warning_baseline.json  decision + review_by
ai/object-factory/warn_gate.ps1     0 new / 2 hits / exit 0
```

### 71.9 下一轮

**Python 分支或超预算隔离测试**：二选一。

---

## Round 072 · Python 分支：缩进语义可用，但语言开关要显式设

> 日期：2026-12-01 ｜ 命题：G80——`language py` 分支能否跑缩进语法？
> 结论：能。**py if y==2、while i==3**；词表门禁 93/93。附带发现一个静默配置缺口。

### 72.1 用例与结果

```python
x = 1
if x == 1:
    y = 2
i = 0
while i < 3:
    i = i + 1
```

| 断言 | 结果 |
| --- | --- |
| py 词法/语法/建树 | ✅ |
| 默认执行器：块变量丢失（记录缺口） | ✅（预期失败被断言） |
| `exec.language = "py"`：y == 2 | ✅ |
| `exec.language = "py"`：while i == 3 | ✅ |

**93/93 PASS**。

### 72.2 发现：语言是两个开关

| 组件 | 语言来源 |
| --- | --- |
| 词法 | `knowledge.language`（决定 scan_python） |
| 语法 | `knowledge.language`（决定 parse_python） |
| **执行** | **`Ccontext::language`（独立字段，默认空）** |

不设置执行器语言，`exec_block` 就按 C 语义压栈——
Python 块内首次赋值的 `y` 出块即失，**不报错、只是结果不对**。

这不是"实现 bug"，是**接线缺失**：知识文件不会自动把 language 传给执行器。

### 72.3 推演：静默错误比崩溃更贵

| 失败形态 | 可发现性 |
| --- | --- |
| 崩溃 | 立刻发现 |
| 报错 | 日志可见 |
| **静默语义偏差** | 结果"看起来正常"，测试不覆盖就永远不知道 |

门禁里专门留了一条"默认语言丢变量"的断言，把这个行为钉住。

### 72.4 交付物

| 文件 | 内容 |
| --- | --- |
| `doc/interpret/knowledge/py_min.kw` | Python 关键字/运算符（498 B） |
| `doc/interpret/01-mini-c-subset.md` | 新增"Python 分支"节 + 显式设置要求 |

### 72.5 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| G81 | exec 语言未自动接线 | 可加 `Ckeyword_exec::set_language` 或在 tree→exec 处继承 |
| G78 | 超预算行为 | 隔离测试 |
| G8 | DB | 后置 |

### 72.6 结论（可执行）

1. **Round 073**：给 exec 增加"从知识/树继承语言"的最小接线（或文档级 API），并测试自动生效。
2. Python 子集标记为"缩进 if/while 已验证"。
3. 词表门禁 93 条。

### 72.7 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R79 | **语言/语义开关要显式传递**：解析器与执行器各有 language；不设置会静默跑错语义 |

### 72.8 证据清单

```
doc/interpret/knowledge/py_min.kw   language py
src/keywords/keyword_context.h:52   std::string language;
src/keywords/keyword_exec.cpp       exec_block 按 language 决定压栈
ai/object-factory/keywords_table_test.cpp  93 条断言
```

### 72.9 下一轮

**语言自动接线**：让 exec 从 tree/knowledge 继承 language，消除静默偏差。

---

## Round 073 · 语言自动接线：让树携带语义

> 日期：2026-12-01 ｜ 命题：G81——能否消除"执行器语言默认空"的静默偏差？
> 结论：能。新增 `exec_tree`，语言随树传递；**95/95 PASS**。

### 73.1 最小补丁

| 文件 | 改动 |
| --- | --- |
| `keyword_tree.h` | 新增 `std::string language;` 与 `build(CodeNode&, const char*)` 重载 |
| `keyword_tree.cpp` | 重载记录 language 后转调原 `build` |
| `keyword_exec.h/.cpp` | 新增 `exec_tree(Ckeyword_tree&)`：语言非空则继承，再执行 `tree.root` |

公开 API 只增不改，旧调用路径不受影响。

### 73.2 验证

| 断言 | 结果 |
| --- | --- |
| `tree.build(ps.root, "py")` | ✅ |
| `exec_tree` 运行 | ✅ |
| **`exec_tree` 自动继承 py：y == 2** | ✅（无需手动设置） |
| 手动 `language="py"` 路径仍可用 | ✅ |

**95/95 PASS**（新增 2 条）。

### 73.3 推演：接线要有单一入口

| 设计 | 失败模式 |
| --- | --- |
| 每个执行器手动设语言 | 漏设即静默错语义 |
| **语言挂在树上，执行器从树继承** | 树从知识来，语义自然跟随 |
| 手动设置 | 保留为逃生门（旧代码/特殊场景） |

这与 R50（注册表→关系→家族，单一事实来源）是同一原则的不同层：
**语义应该跟着数据走，而不是跟着调用者的记忆走。**

### 73.4 交付物同步（R74）

Python 节改为：

| 用法 | 代码 |
| --- | --- |
| 推荐 | `tree.build(root, "py"); exec.exec_tree(tree);` |
| 兜底 | `exec.language = "py"; exec.exec(tree.root);` |

### 73.5 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| G78 | 超预算行为 | 隔离进程实测 |
| G82 | `build(src)` 无语言时默认空——旧路径仍可能踩坑 | 文档已注明 |
| G8 | DB | 后置 |

### 73.6 结论（可执行）

1. **Round 074**：超预算隔离测试（独立进程，避免门禁挂死）。
2. 语言接线标记为已解决（推荐路径）。
3. 词表门禁 95 条。

### 73.7 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R80 | **语义跟着数据走**：语言挂在树上、执行器继承；手动设置只作逃生门 |

### 73.8 证据清单

```
src/keywords/keyword_tree.h        language + build 重载
src/keywords/keyword_tree.cpp      重载实现
src/keywords/keyword_exec.h/.cpp   exec_tree
ai/object-factory/keywords_table_test.cpp  95 条断言
```

### 73.9 下一轮

**超预算隔离测试**：独立进程跑 sum(300)，观察 max_depth=256 的错误路径。

---

## Round 074 · 预算超限：一次静默算错的修复（B10）

> 日期：2026-12-01 ｜ 命题：G78——超过 max_depth 会发生什么？
> 结论：**原来会静默算错**（rc=0，结果少 1035）；修复后 **rc=1、无结果**；门禁 101/101。

### 74.1 探针结果（修复前）

| 用例 | rc | z | 期望 |
| --- | ---: | ---: | ---: |
| sum(200) | 0 | 20100 | 20100 ✅ |
| **sum(300)** | **0** | **44115** | 45150 ❌ |

45150 − 44115 = **1035 = 1+…+45**：递归在 n=45 处被预算截断，
**截断处的错误被当成"正常返回 0"吞掉**，外层继续算出一个"看起来正常"的错值。

### 74.2 根因：return 覆盖了 error

`Creturn::execute`（与 `keyword_exec_return`）：

```cpp
rc = keyword_eval_child(ctx, 0, v);   // 求值失败时 rc != 0，ctx->control = error
ctx->return_value = v;
ctx->set_control(ControlFlow::return_);  // ← 无条件覆盖 error
```

于是错误状态被"正常返回"覆盖；结果值残缺，但调用链一路 `return 0`。

### 74.3 修复（最小改动）

两个位置同样处理：

```cpp
if (ctx->node_child_count() > 0)
{
    rc = keyword_eval_child(ctx, 0, v);
    if (0 != rc) return rc;//Round 074: do not mask an evaluation error as a normal return
}
else v = Cvalue::make_none();
```

### 74.4 修复后

| 用例 | rc | z |
| --- | ---: | ---: |
| sum(200) | 0 | 20100 ✅ |
| **sum(300)** | **1** | **未写入** ✅ |

门禁新增回归断言（101/101）：
- `exec_tree(tr) != 0`
- `get("z") != 0`（无静默截断结果）

### 74.5 推演：错误的三种下场

| 下场 | 例 |
| --- | --- |
| 崩溃 | 栈溢出（未被预算拦住时） |
| 显式失败 | 本轮的修复目标 |
| **静默错值** | 修复前——最危险，因为看起来成功 |

**预算的价值不在"拦住"，在"拦住并说出来"。**

### 74.6 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| B10 | 已修（return 掩盖 error） | 可审计同类路径：if/while 条件失败、break 前求值 |
| G8 | DB | 后置 |

### 74.7 结论（可执行）

1. **Round 075**：错误传播审计——检查 `if`/`while` 条件求值失败是否也被掩盖。
2. 预算文档更新为"非 0 且无结果"。
3. 词表门禁 101 条。

### 74.8 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R81 | **错误不能被正常控制流覆盖**：return/break 前先查求值结果；预算超限必须显式失败 |

### 74.9 证据清单

```
src/keywords/return.cpp           提前返回 rc
src/keywords/keyword.cpp          keyword_exec_return 同修
ai/object-factory/budget_probe.cpp  独立进程探针
ai/object-factory/budget_after.log  rc=1 / z 未写
ai/object-factory/kw_r74.log        101/101
```

### 74.10 下一轮

**错误传播审计**：if/while 条件失败是否被当成 false/0 继续执行。

---

## Round 075 · 错误传播审计：四条坏输入，四种构造

> 日期：2026-12-01 ｜ 命题：B10 同类路径（条件/操作数错误被当成 false/0）还有没有？
> 结论：**没有**。if/while/for/do/switch/binary 都检查返回码；新增 4 条回归断言，门禁 105/105。

### 75.1 审计表

| 构造 | 条件/操作数求值失败时 | 结论 |
| --- | --- | --- |
| if | `if (0 != eval_child(...)) return 1;` | ✅ 传播 |
| while | 同上 | ✅ |
| for | init/cond/step/body 四处都查 | ✅ |
| do-while | body/cond 都查 | ✅ |
| switch | cond 与 case 值都查 | ✅ |
| binary / unary | 两个操作数都查 | ✅ |
| return | **Round 074 已修**（原掩盖） | ✅ |
| raise | 忽略求值 rc，但本身返回 error | 不静默（解析层另有缺口 G83） |

### 75.2 新增回归断言（4 条）

| 用例 | 期望 | 结果 |
| --- | --- | --- |
| `if (zzz) { x = 1; }` | 执行非 0 | ✅ |
| `while (zzz) { x = 1; }` | 执行非 0 | ✅ |
| `x = zzz + 1;` | 执行非 0 | ✅ |
| `switch (zzz) { case 1: x = 1; }` | 执行非 0 | ✅ |

（zzz 未定义 → eval_ident 返回 error。）

**105/105 PASS**。

### 75.3 一次"假通过"的教训

首版第四条用 `raise 1;`，断言确实"非 0"——但日志里是
`error:1:7 expected ';' after expression`：**解析失败**，不是执行错误。
断言因错误原因而通过。改成 `switch` 条件错误后，parse 成功、exec 非 0，才是真验证。

**教训：断言非 0 时，要确认失败发生在哪一层。**

### 75.4 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| G83 | raise 语法解析未支持 | 可补解析分支 |
| G8 | DB | 后置 |

### 75.5 结论（可执行）

1. **Round 076**：G83（raise 解析）或回到核心（关系/序列化回顾）。
2. 错误传播标记为"逐构造已审计"。
3. 词表门禁 105 条。

### 75.6 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R82 | **错误传播逐构造断言**：每条控制流都要有"坏输入→非 0"用例；断言非 0 要确认失败层级 |

### 75.7 证据清单

```
src/keywords/keyword.cpp       if/while/for/do/switch eval 检查
src/keywords/keyword_exec.cpp  eval_binary/unary 检查
ai/object-factory/keywords_table_test.cpp  105 条断言
ai/object-factory/kw_r75b.log  105/105
```

### 75.8 下一轮

**G83 raise 解析**：让 `raise 1;` 走到执行层并返回 error。

---

## Round 076 · raise：从解析缺口到"错误只标记不上报"（B11）

> 日期：2026-12-01 ｜ 命题：G83——补上 raise 解析后，执行是否正确报错？
> 结论：解析补上了，但执行**只设置 error 控制流、rc 仍为 0、无消息**；修复后 **111/111**。

### 76.1 两步修复

| 步骤 | 文件 | 改动 |
| --- | --- | --- |
| 1 | `code_parser.cpp` | `raise` 与 `throw` 共用 Throw 节点 |
| 2 | `throw.cpp` | `Cthrow::execute` 改为委托 `keyword_exec_raise` |

知识文件补 `keyword raise` / `keyword throw`。

### 76.2 第一次仍失败：只标记不上报（B11）

补了解析后断言仍失败：exec rc=0 且输出没有 "raise:"。读 `Cthrow::execute`：

```cpp
this->result = v;
ctx->result = v;
ctx->set_control(ControlFlow::error);
return rc;              // ← rc 是求值结果，通常是 0
```

它把控制流设为 error，却**返回 0、也不写错误消息**。
上层按 rc 判断成功，于是"抛了异常但程序继续"。

### 76.3 修复后

| 断言 | 结果 |
| --- | --- |
| raise 解析成功（errors==0） | ✅ |
| 执行返回非 0 | ✅ |
| 输出含 `raise:` 消息 | ✅ |

**111/111 PASS**（新增 6 条）。

### 76.4 推演：错误上报的三要素

| 要素 | 缺一不可 |
| --- | --- |
| 控制流 | `control = error`（停止后续） |
| 返回码 | 非 0（让调用方知道） |
| 消息 | 输出可诊断文本 |

Round 074 的 B10 缺"控制流/返回码"一致性；本轮 B11 缺两样。
**"标记了错误" 不等于 "上报了错误"。**

### 76.5 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| B11 | 已修（Cthrow 静默标记） | 可审计同类：assert/其他 set_control(error) |
| G8 | DB | 后置 |

### 76.6 结论（可执行）

1. **Round 077**：审计所有 `set_control(ControlFlow::error)` 且 return 0 的位置。
2. raise/throw 移入"已验证子集"。
3. 词表门禁 111 条。

### 76.7 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R83 | **错误上报三要素**：控制流、非 0 返回码、消息；只设 control 不算上报 |

### 76.8 证据清单

```
src/code/code_parser.cpp   raise 共用 Throw 分支
src/keywords/throw.cpp     delegate keyword_exec_raise
doc/interpret/knowledge/c_min.kw  + raise/throw
ai/object-factory/kw_r76b.log     111/111
```

### 76.9 下一轮

**错误上报审计**：grep set_control(error) 的 return 值。

---

## Round 077 · 错误上报审计：270 个文件，0 处旁路

> 日期：2026-12-01 ｜ 命题：B11 的同类路径还有没有？
> 结论：**没有**。error 控制流只能经 `Ccontext::error()`；新增静态门禁，0 命中。

### 77.1 审计方法

| 步骤 | 结果 |
| --- | --- |
| 列 `ControlFlow::error` 置位点 | 只有 `Ccontext::error()`（260 行）与 try.cpp 的**检查** |
| 扫 `->error(` 未带 return 的位置 | 5 处均为 `rc = ctx->error(...)`，随后 `return rc` |
| 检查 try/catch | 捕获即复位并返回 catch 体 rc；未捕获 `return 1` |
| Cthrow（B11） | Round 076 已修 |

### 77.2 静态门禁

新增 `ai/object-factory/error_gate.ps1`：

- 扫描 `src/keywords/*.cpp`（排除 `keyword_context.cpp` 自身）；
- 命中 `set_control(ControlFlow::error)` 或 `control = ControlFlow::error` 即失败。

**运行结果**：

```
files scanned: 270
direct error assignments: 0
gate exit=0
```

### 77.3 推演：契约要靠门禁，不靠自觉

| 层面 | 保障 |
| --- | --- |
| 动态 | 111 条断言（坏输入→非 0、消息） |
| **静态** | error_gate 禁止旁路 |

两类检查互补：动态证明"现在的路径对"，静态防止"以后有人绕过"。

### 77.4 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| — | 错误契约暂清 | 全量回归与能力矩阵 |
| G8 | DB | 后置 |
| B9 | 白名单 | 复核 2026-12-31 |

### 77.5 结论（可执行）

1. **Round 078**：全量回归——主门禁、词表门禁、警告门禁、错误门禁一次跑齐，输出能力矩阵。
2. error_gate 纳入常规检查。
3. 词表门禁 111 条不变。

### 77.6 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R84 | **错误只能经 error() 上报**：禁止直接设 error 控制流；用静态门禁防旁路 |

### 77.7 证据清单

```
src/keywords/keyword_context.cpp:260  error() 唯一置位点
src/keywords/try.cpp                  caught/uncaught 正确
ai/object-factory/error_gate.ps1      0 命中 / exit 0
```

### 77.8 下一轮

**全量回归 + 能力矩阵**。

---

## Round 078 · 全量回归：四道门禁与能力矩阵

> 日期：2026-12-01 ｜ 命题：把这一段（值层→解释器→错误契约）收束成可复核的矩阵。
> 结论：四道门禁全绿；能力矩阵进入 `doc/interpret/02-capability-matrix.md`。

### 78.1 门禁（本轮实测）

| 门禁 | 脚本 | 结果 |
| --- | --- | ---: |
| 主门禁（最小世界） | build_miniworld.ps1 | **227/227**，exit 0 |
| 词表门禁（解释器） | build_keywords.ps1 | **111/111**，exit 0 |
| 警告门禁 | warn_gate.ps1（干净日志） | **0 new** / 2 白名单，exit 0 |
| 错误门禁 | error_gate.ps1 | **270 files / 0 旁路**，exit 0 |

### 78.2 能力矩阵（摘要）

| 能力 | 轮次 |
| --- | --- |
| 注册表 / 关系 / 序列化 / 磁盘往返 | 004-043 |
| 值层 / 上下文 / 求值 / 词表 | 051-054 |
| 源码→AST→执行；if/while/for；函数；递归；switch/数组 | 063-070 |
| Python 分支；exec_tree；预算；错误传播；raise；error 门禁 | 072-077 |

完整矩阵（含"未验证"清单与重跑命令）：
`doc/interpret/02-capability-matrix.md`。

### 78.3 推演：矩阵是"证据的索引"，不是"功能的宣传"

| 写法 | 问题 |
| --- | --- |
| "支持 C 语言" | 无法复核 |
| **"if/else/while/for/break/continue 由词表门禁第 N 条断言"** | 可复核 |

矩阵每一行都必须能指到门禁或探针；指不到的进"未验证"。

### 78.4 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| G8 | DB 适配 | 后置（需 MySQL 环境） |
| G70 | 多参数函数 | 可补 |
| G79 | 指针/结构体/类 | 后置 |
| B9 | 白名单复核 | 2026-12-31 |

### 78.5 结论（可执行）

1. **Round 079**：刷新包/类/注册统计（census + dep_graph），与 Round 034 的 99/3133/58 对比，
   确认最近改动没有引入登记漂移。
2. 矩阵随新能力更新（R73/R74）。
3. 四道门禁纳入常规回归。

### 78.6 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R85 | **能力矩阵 = 证据索引**：每行给出门禁/探针与轮次；未验证不列 |

### 78.7 证据清单

```
ai/object-factory/kw_r78.log            111/111
ai/object-factory/build_miniworld.ps1   227/227
ai/object-factory/error_gate.ps1        0 旁路
ai/object-factory/warn_gate.ps1         0 new
doc/interpret/02-capability-matrix.md   2,423 B
```

### 78.8 下一轮

**统计刷新**：census + dep_graph 对比 Round 034。

---

## Round 079 · 统计刷新：210 与 227 的口径之争

> 日期：2026-12-01 ｜ 命题：最近的改动有没有引入登记漂移？census 与门禁为何差 17？
> 结论：数字稳定（99/3133/58）；**210 是静态调用点、227 是运行时次数**，差异来自循环。

### 79.1 统计（本轮实测）

| 指标 | Round 034 | Round 079 |
| --- | ---: | ---: |
| 包 | 99 | **99** |
| 类定义 | 3,133 | **3,133** |
| my_init 实现 | 3,083 | **3,083** |
| 已注册类 | 58（1.85%） | **58（1.85%）** |
| 依赖边 | 30 | **30** |
| 关系读取点 | 6 | **6** |
| SQL 生成引用 | 3 | **3** |

**结论**：最近 40 轮只改方法体/测试/文档，没有新增类或注册，数字无漂移。

### 79.2 一次"以为发现 bug"的核查

census 报 `miniworld assertions: 210`，门禁报 `checks=227`。
第一反应是 census 统计错了（按行计数）。实测：

| 口径 | 值 |
| --- | ---: |
| `check(` 出现次数（静态） | **210** |
| 含 check 的行数 | 210 |
| **运行时 checks** | **227** |

差异 17 来自**循环内执行的 check**（如遍历断言、重建设断言）。
断言在 for 里跑多次，静态只算一次。**两个数字都对，只是口径不同。**

顺手把 census 改成按"每行匹配次数"求和（对未来一行两条 check 更稳），
但当前数字不变——因为现在没有一行两条。

### 79.3 推演：度量必须带口径

| 指标 | 正确问法 |
| --- | --- |
| "测试有多少条" | 静态调用点？运行时执行？ |
| "多少类" | `class X` 还是含基类的严格正则？ |
| "覆盖率" | 注册数 / 类定义数（1.85%） |

**没有口径的数字，比没有数字更危险**——因为它看起来精确。

### 79.4 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| G8 | DB | 后置 |
| G70 | 多参数函数 | 可补 |
| B9 | 白名单复核 | 2026-12-31 |

### 79.5 结论（可执行）

1. **Round 080**：G70 多参数函数（`int add(int a, int b)`）验证。
2. 统计口径写入 `doc/interpret/02-capability-matrix.md` 第 4 节。
3. 四道门禁不变。

### 79.6 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R86 | **度量要写口径**：静态调用点 vs 运行时次数；差异先查循环，别急着当 bug |

### 79.7 证据清单

```
ai/object-factory/census.ps1      99/3133/58
ai/object-factory/dep_graph.js    3146 / 30 edges / 26 pkgs
miniworld_test.cpp                210 check 调用点
build_miniworld.ps1               checks=227
doc/interpret/02-capability-matrix.md  第 4 节口径表
```

### 79.8 下一轮

**多参数函数**：`int add(int a, int b) { return a + b; }` 全链验证。

---

## Round 080 · 多参数函数：顺序也会说话

> 日期：2026-12-01 ｜ 命题：G70——多参数函数能否正确绑定？
> 结论：能。**add(2,3)=5、sum3(1,2,3)=6、sub(9,4)=5、sub(4,9)=-5**；门禁 120/120。

### 80.1 用例

```c
int add(int a, int b) { return a + b; }
int sum3(int a, int b, int c) { return a + b + c; }
int sub(int a, int b) { return a - b; }
x = add(2, 3); y = sum3(1, 2, 3); z = sub(9, 4); w = sub(4, 9);
```

| 断言 | 结果 |
| --- | --- |
| add(2,3) == 5 | ✅ |
| sum3(1,2,3) == 6 | ✅ |
| sub(9,4) == **5** | ✅ |
| sub(4,9) == **-5** | ✅ |

**120/120 PASS**（新增 9 条）。

### 80.2 为什么要有 sub(4,9)

只测 add/sum3 时，**参数顺序颠倒也可能"碰巧对"**（加法可交换）。
加减同一函数、两种顺序给出 +5 / −5，才能证明：
绑定按位置逐一对应，而不是"随便塞"。

### 80.3 推演：验证要选"能区分对错"的用例

| 用例 | 能区分的错误 |
| --- | --- |
| add(a,b) | 参数个数、基本绑定 |
| sub(9,4) vs sub(4,9) | **顺序** |
| 三参数 sum3 | 数量扩展 |
| 缺参调用（已有断言） | 数量校验 |

**好用例的标准：实现错了它必须失败。**

### 80.4 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| G84 | 默认参数/可变参数 | 可后置 |
| G79 | 指针/结构体/类 | 后置 |
| G8 | DB | 后置 |

### 80.5 结论（可执行）

1. **Round 081**：指针或默认参数选一个；或回到核心做一次"关系+序列化"复核。
2. 子集文档更新多参数状态。
3. 门禁 120 条。

### 80.6 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R87 | **多参数要测顺序敏感**：可交换运算不能证明绑定正确；用减法/除法区分 |

### 80.7 证据清单

```
src/keywords/keyword_exec.cpp  call_function 参数绑定
ai/object-factory/keywords_table_test.cpp  120 条断言
ai/object-factory/kw_r80.log               120/120
doc/interpret/01-mini-c-subset.md          多参数状态
```

### 80.8 下一轮

**默认参数或指针**：二选一。

---

## Round 081 · 跨包回归：改共享解析器，跑消费者的门禁

> 日期：2026-12-01 ｜ 命题：Round 076 改了 `code_parser.cpp`，code 包（最大消费者）有没有被破坏？
> 结论：**code 包 build ok，smoke 587/587**。

### 81.1 为什么要跑这个

| 事实 | 影响 |
| --- | --- |
| Round 076 给 `parse_statement` 加了 `raise` 分支 | 共享解析器行为变化 |
| code 包用同一解析器跑 587 个 CLI 用例 | 最敏感的回归信号 |
| 只跑自己的门禁 | 可能漏掉下游破坏 |

### 81.2 结果

| 门禁 | 命令 | 结果 |
| --- | --- | --- |
| code 包构建 | `ai/code-package/validation/build.ps1` | **[build] ok**（0 error/0 warning） |
| code 包 smoke | `ai/code-package/validation/smoke.ps1` | **pass=587 fail=0** |

覆盖内容包含：break/dowhile/python/switch 解析、语义检查、tokenize 统计、tree batch、SQL lint/schema。

### 81.3 推演：共享代码的验证边界

| 改动位置 | 必须跑的验证 |
| --- | --- |
| 私有文件 | 本包门禁 |
| **共享解析器/上下文** | 本包 + **所有消费者门禁** |
| 公共头（Object） | 全量重建 + 各包 smoke |

"我的测试过了"只证明**我的用法**对；共享代码的回归要靠消费者。

### 81.4 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| G84 | 默认参数 | 可补（需改 parser+context+call） |
| G8 | DB | 后置 |

### 81.5 结论（可执行）

1. **Round 082**：默认参数（`int inc(int a, int b = 2)`）——若解析器不支持则实现最小版本。
2. code 包门禁纳入"改 parser 后必跑"清单。
3. 词表门禁 120 条不变。

### 81.6 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R88 | **改共享包必须跑消费者门禁**：parser/context/Object 的改动要跑下游 smoke |

### 81.7 证据清单

```
ai/code-package/validation/build.ps1   [build] ok
ai/code-package/validation/smoke.ps1   pass=587 fail=0
ai/object-factory/code_build.log
ai/object-factory/code_smoke.log
```

### 81.8 下一轮

**默认参数**：评估并实现最小版本。

---

## Round 082 · 默认参数：从语法到填参的三处改动

> 日期：2026-12-01 ｜ 命题：G84——`int inc(int a, int b = 2)` 能否支持？
> 结论：能。**inc(1)==3、inc(1,10)==11**；词表门禁 **129/129**；code 包 **590/590**。

### 82.1 三处最小改动

| 层 | 文件 | 改动 |
| --- | --- | --- |
| 语法 | `code_parser.cpp` | `parse_param` 遇 `=` 解析默认表达式，挂到 Param 子节点 |
| 存储 | `keyword_scope.h` / `keyword_context.h` | `Cfunction.defaults`；`define_function` 增加带 defaults 的重载 |
| 填参 | `keyword_exec.cpp` | `call_function` 参数不足时按位置求值默认表达式 |

旧签名保留（委托空 defaults），不影响既有调用方。

### 82.2 结果

```c
int inc(int a, int b = 2) { return a + b; }
x = inc(1); y = inc(1, 10); z = dec(5, 2);
```

| 断言 | 结果 |
| --- | --- |
| inc(1) 用默认 b=2 → 3 | ✅ |
| inc(1,10) 覆盖默认 → 11 | ✅ |
| dec(5,2) → 3 | ✅ |
| 缺**无默认**参数仍报错 | ✅ |

**129/129 PASS**（新增 9 条）。

### 82.3 跨包回归（R88）

parser 改了 → 跑消费者门禁：

| 门禁 | 结果 |
| --- | --- |
| code 包构建 | **[build] ok** |
| code 包 smoke | **pass=590 fail=0**（与更新后的 AGENTS 一致） |

### 82.4 一次假失败：并发构建互锁

第一次跨包构建报 `cmd_export_git does not match any declaration`——
文件我们根本没改。单 TU 编译（两套 ziglang）都通过。
查进程发现 **19 个残留 ziglang/clang 构建进程**在抢同一输出与缓存；清理后单跑构建即 ok。

**教训**：构建失败先看"是不是还有别的构建在跑"，再怀疑代码。

### 82.5 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| G85 | 可变参数 | 后置 |
| G79 | 指针/结构体/类 | 后置 |
| G8 | DB | 后置 |

### 82.6 结论（可执行）

1. **Round 083**：指针语义（`int *p`）或结构体，选依赖更小者。
2. 默认参数加入能力矩阵。
3. 门禁：词表 129，code 590。

### 82.7 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R89 | **并发构建会互相污染**：同一输出/缓存；失败先查残留进程，单实例重跑 |

### 82.8 证据清单

```
src/code/code_parser.cpp        parse_param 默认值
src/keywords/keyword_scope.h    Cfunction.defaults
src/keywords/keyword_context.*  define_function 重载
src/keywords/keyword_exec.cpp   call_function 填参
ai/object-factory/kw_r82.log    129/129
ai/object-factory/code_smoke4.log  pass=590 fail=0
```

### 82.9 下一轮

**指针语义**：`int *p` 的声明与解引用。

---

## Round 083 · 指针只有"名字"，assert 才真能跑

> 日期：2026-12-01 ｜ 命题：G79 指针支持到哪一步？顺便补 assert。
> 结论：指针**只有类型文本**（执行层无 `&`/`*` 解引用）；assert 实现并验证；门禁 **139/139**、code **590/590**。

### 83.1 指针现状（证据）

| 层 | 现状 |
| --- | --- |
| 词法/语法 | `int *p;` 可作为 VarDecl，value 保留 `int*` 文本 |
| 执行 | grep `value == "*"` / `value == "&"` / `AddressOf` / `Deref` **无命中** |
| 结论 | 没有地址模型；`*p` 只能当普通标识符，`&v` 无定义 |

**能声明 ≠ 能解引用。** 指针列入"未支持"，不列入"部分支持"。

### 83.2 assert 的实现

| 层 | 改动 |
| --- | --- |
| 语法 | `parse_statement` 新增 Assert 分支，支持 `assert expr;` 与 `assert(expr);` |
| 绑定 | `keyword_word`：Assert → "assert" |
| 知识 | `keyword assert` |
| 执行 | 复用既有 `assert_` 处理（cond 假 → `ctx->error("assertion failed")`） |

### 83.3 验证

| 断言 | 结果 |
| --- | --- |
| `assert 1; x = 5;` → rc 0、x==5 | ✅ |
| `assert(1); y = 6;` → rc 0 | ✅ |
| `assert 0;` → rc 非 0 | ✅ |
| 输出含 `assertion failed` | ✅ |

**139/139 PASS**（新增 8 条）。
跨包：code 包 build ok、smoke **590/590**（parser 改动无回归）。

### 83.4 推演：支持矩阵以执行层为准

| 层 | 能做什么 | 不能证明什么 |
| --- | --- | --- |
| 解析 | 接受语法 | 语义存在 |
| 绑定 | 找到关键字对象 | 行为正确 |
| **执行** | 产生可断言结果 | — |

所以能力矩阵里每一行都要有"执行结果"证据（R85），否则只能写"仅解析"。

### 83.5 缺口

| # | 缺口 | 下一步 |
| --- | --- | --- |
| G79 | 指针/结构体/类 | 需要地址/字段模型，独立命题 |
| G85 | 可变参数 | 后置 |
| G8 | DB | 后置 |

### 83.6 结论（可执行）

1. **Round 084**：结构体最小字段访问（`struct S { int a; }; s.a = 5;`）评估；若成本高则改做类方法调用验证。
2. assert 加入能力矩阵与子集文档。
3. 门禁：词表 139，code 590。

### 83.7 本轮新增规则

| 规则 | 内容 |
| --- | --- |
| R90 | **声明 ≠ 语义**：能解析语法不等于能执行；支持矩阵以执行结果为证据 |

### 83.8 证据清单

```
src/code/code_parser.cpp     Assert 分支
src/keywords/keyword_tree.cpp Assert -> "assert"
doc/interpret/knowledge/c_min.kw  keyword assert
ai/object-factory/kw_r83.log       139/139
ai/object-factory/code_smoke5.log  pass=590 fail=0
```

### 83.9 下一轮

**结构体字段访问**：评估并决定"实现"或"记录为缺口"。

---

## 附录：本循环的写作约定

- 每轮新增一节 `## Round NNN · 标题`，并在顶部索引加一行。
- 轮内固定六小节：观察 / 推演 / 证伪或映射 / 缺口 / 结论 / 证据。
- 结论必须是**可执行**的（改哪个文件、加哪个类、补哪张表）。
- 与 `16`/`22`/`24` 重复的内容不写；只写"此前没有的判断"。
