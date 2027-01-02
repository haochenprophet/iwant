# 01 · iwant 内核层：Object 对象模型源码研究

> **2026-01-02 object-R1 更新**：本文为历史基线/思维起点；其中 `removeMe` 不对称、`dispatch_runme`/`dispatch_cmd` 无环保护、`get_action` 自增表指针、`sort_family` 不排序、`Otime` localtime 三别名、`dispatch_cmd` 恒返 -1 等已在 object-R1 修复；同时新增统一 `add`/`remove`、函数库 alias/order、`name`/`where`/`uuid`/`id` 时空定位（`locate_*`、`locate_at_time`、`where_text`）。最新 API/状态见 `doc/object-class/01-object-library.md`、`02-object-add-and-space-time.md`、`04-validation.md` 与 `ai/kb/49-object-dynamic-extension.md`。

> 范围：`src/object`、`src/action`、`src/bit`、`src/data`、`src/command`、`src/global`、`src/uuid`、`src/time`、`src/relation`、`src/os`、`src/memory`、`src/register`、`src/status`、`src/error`。
> 证据口径：每条结论给 `path:line`；未实测的标 **未确认**。行号基于 2026-12-10 本地工作树（HEAD `f9eeae5`，另有未提交改动 `src/class/*`、`src/template/temp_def.h`，并行编辑可能使行号漂移）。

## 0. 范围校正与实测统计

任务清单与仓库实际不一致的两项（照实记录）：

- 不存在 `src/move/`：`Omove/Cvelocity/Cmove` 在 `src/object/move.h:5-64`、`src/object/move.cpp`、`src/object/move_class.h`，命名空间 `n_move`。
- 不存在 `src/command/action_type.h`：`ACTION_T / ActionInfo / Action` 在 `src/action/action_type.h:4-45`；`src/command/` 只有 4 个 func 型命令对象（run/exec/exit/esc），没有 `action_type.h`。

内核层实测（字节级 LF 计数 + `Get-Content` 双法交叉核对，结果一致，2026-12-10）：**14 个目录 / 69 个文件 / 7977 行**。全仓 `src` 共 6558 个 `.h/.cpp/.i`、215941 行；内核层只占 3.7% 行数，却承载 2812 个直接派生类。

| 目录 | 文件 | 行数 | 目录 | 文件 | 行数 |
| --- | --- | --- | --- | --- | --- |
| src/object | 15 | 3966 | src/global | 6 | 238 |
| src/data | 3 | 1690 | src/uuid | 3 | 122 |
| src/relation | 7 | 579 | src/os | 2 | 94 |
| src/time | 9 | 453 | src/memory | 2 | 146 |
| src/bit | 3 | 301 | src/register | 2 | 49 |
| src/action | 3 | 78 | src/status | 2 | 50 |
| src/command | 10 | 162 | src/error | 2 | 49 |
| 合计 | 69 | 7977 | - | - | - |

结构性计数（实测脚本，`class C\w+ : public ...` 与 `REGISTER_OBJECT_CLASS(` 正则统计）：类声明（`class C\w+ :`）3223 处；其中直接 `: public Object` 2812 处、`: public C...` 149 处（两类正则计数，非互斥完备划分）；`REGISTER_OBJECT_CLASS` 仅 62 处；`src/*/*_action.i` 动作表 14 张；实现 `deal_cmd(int,char*[])` 的命令对象 14 个。`src/object` 单目录 3966 行中，`object.cpp` 1810 行与 `object.h` 562 行合计约 60%。

## 1. 架构分层图（文字）

```
L5 持久化/文本层（header-only，均不依赖 Object）
   object_json.h / object_payload.h / object_row.h / object_rows_text.h
   object_snapshot.h / object_export.h / object_family.h
        ^ object.cpp:2-3 直接 include payload/family；其余被包/工具引用
L4 全局装配层
   g_code.i（62 个本地实例 + 6 个 extern 包主）-> g_code_func.i（add_objects 名单）
   Object::add_global_objects()  object.cpp:286-294
        ^ 仅 object.cpp:4 include（`#include "global/g_code.i"`）
L3 命令协议层
   dispatch_cmd -> deal_cmd(6步) -> get_action -> do_action -> worker
   Action[] 表 / ACTION_T / EatcionRelation / action_help / deal_action / runme
        ^
L2 内核对象层
   object.h: Object : Osetting : {Ouuid, Otime, Orange}
   Cparameter / Cmyfunc / CtagItem / Ccmd / ObjectRelation / Otimeline / Ocoord
        ^
L1 对象无关件（可单独编译）
   uuid.h(Ouuid) time/(TimePoint,Ctimer) data.h(Udata) move.h(Omove) relation.h(Orelation)
   input.h(Oinput) bit/bits_def.h action/action_type.h ex_func.h template/temp_def.h
        ^
L0 平台层
   os.h: WINDOWS_OS/LINUX_OS 分支、DIR_T/FILE_T、winsock、mysql 头
   uuid.cpp: CoCreateGuid / uuid_generate
```

关键依赖方向（实测，非推测）：**L1 头不含 `object.h`，L2 的类包装头才含**——`uuid/uuid.h:1-45` 无 Object 依赖，`uuid/uuid_class.h:4` 才 include `object/object.h`；`data/data.h:7` 只 include `object/object_def.h`，`data/data_class.h:4` 才 include `object.h`；`move.h:3-4` 只依赖 data/bits，`move_class.h:4` 依赖 object。反向地，`object.h:20-30` include 了全部 L1 头（`template/temp_def.h`、`syntax/syntax_def.h`、`ex_func/ex_func.h`、`uuid/uuid.h`、`bit/bits_def.h`、`action/action_type.h`、`data/data.h`、`input/input.h`、`move.h`、`relation/relation.h`、`object_expr.h`）。**编译期真正的反向耦合在 `object.cpp:4`**：`global/g_code.i:3` include `all/all_h_include.h`，把全部包的头拉进内核 TU，因此内核编译的先决条件是所有包的头都能编过。

## 2. 核心类职责表

| 类 | 定义 | 职责与关键行为 |
| --- | --- | --- |
| `Ouuid` | `uuid/uuid.h:31-44` | 每个实例在构造时生成 uuid（`uuid.cpp:14-17`），基类被 `Osetting` 继承，故**每个 Object 出生即有 uuid** |
| `Otime` | `object.h:133-145` | start/at/end 的 `time_t`+`clock_t`+`tm*`；构造时取 now（`object.cpp:77-89`） |
| `Orange` | `object.h:147-153` | 空间范围三元组 `range_start/range_amount/range_end`，类型 `Udata` |
| `Osetting` | `object.h:175-247` | 对象全部状态字段的集合体（身份/时空/动作/状态/家族/关系/缓冲/模板/命令），见 §4 |
| `Object` | `object.h:249-551` | 唯一根类；字段密集（见 §4）、50+ 个虚函数（`object.h:396-455`）、14 个 `execute` 重载（`object.h:319-332`）、全套运算符重载（`object.h:457-527`） |
| `Cparameter` | `object.h:55-66` | in/out 缓冲 + `stack<void*> s` 参数栈（给 `ObjectFunc` 用） |
| `Cmyfunc` | `object.h:92-104` | extern 函数登记项：name/alias/`MyFunc`/priority；`runMe` 可开线程（`object.cpp:58-67`） |
| `CtagItem` | `object.h:78-90` | tag/temp/replace 三元组 + status（`l_tag_rule` 的元素，见 §5） |
| `Ccmd` | `object.h:123-131` | 最近一次命令行 `argc/argv` 的存档 |
| `ObjectRelation` | `object.h:155-163` | 关系边：目标对象指针 + `Orelation*`，堆分配于 `add_relation`（`object.cpp:183-196`） |
| `Otimeline` | `object.h:115-121` | now/past/future 状态 + `multimap<void*,void*>` 时间轨（仅类型，未接线） |
| `Action` | `action/action_type.h:36-45` | 动作表行：`action_class/t(ACTION_T)/r(EatcionRelation)/action(void*)/name/help` |
| `ActionInfo` | `action/action_type.h:25-34` | 复合动作行：step/action/action_t/time/location/executor（仅 stock_db 使用） |
| `Udata` | `data/data.h:97-…` | 33 种类型的运行时 tagged union（`u_data` 定义在 `data.h:17-51`），set/get/cmp/and_/or_ 全类型重载 |
| `Orelation` | `relation/relation.h:45-55` | 关系类型 `RelationType`(time/human/logic/mathematics/code/positional)+参数指针 |
| `Omove` / `Cvelocity` | `object/move.h:35-61` | 运动状态（MoveStatus/MoveDirection 位组合）与速度模板，`go()` 返回 -1 占位 |

包主类（每个包一个，名字与 alias 在 `my_init` 里固定，`REGISTER_OBJECT_CLASS` 视情况注册）：`Caction`(`action.cpp:3-14`)、`Crelation`(`relation.cpp:7-28`)、`CmyMemory`(`myMemory.cpp:3-11`)、`Cobject/Ciwant`(`object.cpp:1801-1802`)、`Ccommand`(`command.cpp:2-7`)、`Cregister/Cstatus/Cerror`（仅 `my_init` 设 name/alias）、`Ctimer/Ctimeline/Ctimetree`、`Cos`（Windows 下构造即 `WSAStartup`，`os.cpp:7-44`）、`Cuuid`。

## 3. 调用链：入口 → dispatch → deal_cmd → action → worker

### 3.1 两种入口形态

- **分发式**：`prog <class> <action> ...`。`dispatch_cmd` 约定 `argv[1]=类名`（`object.cpp:1551` 注释），命中 `isMe(argv[1])` 后把参数前移一位：`deal_cmd(argc-1, &argv[1])`（`object.cpp:1557-1563`）。全仓唯一调用点是 `Ccode` 的测试 `main`（`code.cpp:971-973`），**生产入口未接线，未确认是否有其它 main 使用**。
- **直接式**：各包测试 main 直接 `对象.deal_cmd(argc, argv)`，此时期望 `argv[1]=动作名`（`file.cpp:1270-1279`、`relation.cpp:280-286`）。

`dispatch_cmd` 还有一条"魔法旁路"：`argc>2 && argv[1]=="runme"` 时走 `dispatch_runme(argv[2], &this->cmd)`（`object.cpp:1555`）。`dispatch_runme` 先在自身 `runme()` 里做近 40 个 `strcmp` 名分派（`object.cpp:1454-1503`），未命中则深度优先递归 `family`（`object.cpp:1427-1447`），**无环检测、无深度上限**（对照：`relation_source` 有 128 上限，`object.cpp:239`）。

### 3.2 六步 `deal_cmd` 契约（基准实现 `object.cpp:1584-1618`）

| 步 | 动作 | 基准行 | 失败语义 |
| --- | --- | --- | --- |
| 1 | `argc < min_input` → `action_help` | 1589-1593 | 返回 -1 |
| 2 | 存档 `this->cmd = {argc, argv}` | 1596-1597 | - |
| 3 | `get_cmd(argc,argv,"silent")>0` → `silent=1` | 1600 | - |
| 4 | `get_action(action,action_count,argv[1])`；未命中则 `atoll(argv[1])` 当数字码；仍为 0 则 -1 | 1603-1605 | 返回 -1 |
| 5 | `set_action_parameter(argc,argv)`（虚函数，子类解析参数） | 1608-1612 | 失败→help+-1 |
| 6 | `do_action(action)` | 1615 | 返回值被忽略 |

同一契约在 `Cfile::deal_cmd` 逐字重写（`file.cpp:1227-1262`），并在第 4 步加了"未知动作"提示（`file.cpp:1248-1253`）。14 个实现中只有 `file.cpp:1231-1258` 与 `hardware/cmos.cpp:212` 保留 `//step1..//step6` 注释；扫描 14 个实现（取 `deal_cmd` 起始后 45 行窗口）：8 个调用 `set_action_parameter`（file/ftp/http/cmos/path/relation/smtp/uri），6 个不走该步（class/code/keywords/main/my_sql/stock_db，各自内联解析，例如 `code.cpp:691-707` 先处理 help 再查表，`main.cpp:68-90` 只有 5 步，`stock_db.cpp:1092-1121` 在第 4 步 get_action 之后直接建 MySQL 连接、没有参数解析步）。

### 3.3 动作表、锚点与 ACTION_T 的三种实际约定

锚点契约：每张表最后一行为 `{0,0,EatcionRelation::none,nullptr,nullptr,nullptr}`（`file_action.i:103-105`、`main_action.i:11-12`、`relation_action.i:17-18`），数量用 `#define XXX_ACTION_COUNT (sizeof(tab)/sizeof(Action))`（`file_action.i:107`）——**COUNT 含锚点行**。判定函数 `is_action_end` 检查三字段全零/空：`t==0 && action_class==0 && name==nullptr`（`object.cpp:1029-1033`）；但 `deal_action` 的循环只判 `a[i].t==0`（`object.cpp:1004`），两处口径不一致（见 §8）。

`ACTION_T` 是 `unsigned long long`（`action_type.h:4`），配 `EatcionRelation` 的 15 个枚举值（`none` + 14 种算子，`action_type.h:7-23`），由 `Object::is_action` 穷举实现（`object.cpp:980-998`）。仓库里同时存在三种用法：

| 约定 | 证据 | 匹配方式 |
| --- | --- | --- |
| 顺序码 | `file_action.h:30-105` 的 `FileAtcion` 未显式赋值（none=0,read=1,…），表行 `r=equal`（`file_action.i:9`） | 相等 |
| 位值 + 相等 | `relation_action.h:14-23` 用 BIT0..BIT6，但表行仍是 `equal`（`relation_action.i:9-15`） | 相等（位值只当编号） |
| 位掩码 | `code_action.h:13-34` 用 BIT0..BIT20；`Ccode` 用 `this->action & (ACTION_T)CodeAtcion::set_package`（`code.cpp:66`），表行 `r=bit_and`（见 `main_action.i:9` 同款） | 按位与 |

实际查表走非破坏性重载 `get_action(Action*,count,name)`（`object.cpp:1048-1056`，调用如 `file.cpp:1246`、`code.cpp:707`）。另两个重载 `get_action(char* name)`/`get_action(char*,ACTION_T*)` 会边找边 `this->action_table++`（`object.cpp:1065`、`object.cpp:1092`），**永久移动对象持有的表指针**——真正的表指针 `action_table` 只在 `set_action` 里赋值（`object.cpp:966-972`），而全仓无调用者，故这两个重载暂时无人踩雷。

### 3.4 通用 action 路径（设计存在、基本未用）

`deal_action(Action*,count,Object*)`（`object.cpp:1000-1011`）按 `is_action(action, row.t, row.r)` 命中后调用 `row.action` 指针；`Action::action` 可指向 `ActionInfo`（`action_type.h:42`）。但 file/main/relation 三张表的该字段恒为 `nullptr`（`file_action.i:9-104`、`main_action.i:9-12`、`relation_action.i:9-15`），命中也会 `continue`。真正使用 `deal_action`+`ActionInfo` 的只有 `Cstock_db::action_cmd`（`stock_db.cpp:1085-1089`），其 5 张 `ActionInfo` 子表独立写在 `stock_db_action.i:7,14,20,27,117`。结论：**表驱动的"行级 worker 指针"是半成品，主流程是"动作码 → `do_action` 里手写 if 链"**。

### 3.5 action → worker 与返回契约

`Cfile::do_action(void*)` 是数十个 `if (this->action == ...)` 的分派（`file.cpp:794-…`），每个动作里**局部队列化 worker**：`CfileMeta m; m.stat(...)`、`CfileText t; t.head(...)`（`file.cpp:825-839`）。worker 自己没有 action 表（全仓 14 张表都不在 worker 的 cpp 里），符合 AGENTS.md "一个包只有一个 `deal_cmd` 实现者"。`Crelation::do_action` 是更小的同类结构（`relation.cpp:251-261`）。
返回契约：动作结果写 `main_return_value`（`set_main_ret`，`object.h:317`；默认 -1 表示"什么都没做"，`object.cpp:125`）；`Cfile` 的测试 main 把 `<0` 映射为进程退出码 1（`file.cpp:1276-1278`）。

## 4. 数据/内存模型

- **组合式继承**：`Object : public Osetting : public Ouuid, Otime, Orange`（`object.h:249`、`object.h:175`）——身份、时间、空间以**基类**注入，其余能力以字段/指针注入；"部件派生 Object" 的扁平组合在包内另走 `family`。
- **身份**：`long id` 由全局 `object_id` 自增（`object.cpp:91-94`，进程内唯一）；裸 `Object` 的 name 会拼接 id 保证唯一（`object.cpp:101-106`）；`isMe` 命中 name/alias 时**返回名字长度**（`object.cpp:329-354`），0 表示未命中；现有调用点只把非 0 当布尔用（`object.cpp:525`、`1557`，`operator==` 也是 `0 != isMe`），长度本身未被当作"匹配强度"排序。
- **家族双账本**：`family`（我持有的）与 `exist_family`（我在谁那里）互为反指，`addMe` 指针去重后双向登记（`object.cpp:272-284`）；`removeMe` 只删 `family`（`object.cpp:296-299`），`remove_exist_family` 反向清账（`object.cpp:301-313`）；`sort_family` 名为排序、实际只打印（`object.cpp:315-327`）。`family` 是 `std::list<void*>`，无索引、无父指针，查找靠递归 `isMe`，`execute` 遍历家族时同样 O(n)（`object.cpp:512-541`）。
- **关系**：边对象 `ObjectRelation` 堆分配，由源对象 `l_relation` 持有并在 `clear_relation` 中 `delete`（`object.cpp:183-216`）；`Orelation` 本体由 `Crelation::owned` 持有（`relation_class.h:16-17`、`relation.cpp:100-106`），所以一条边被两端分别持有、生命周期不同。
- **借还内存**：`add_memory/clear_my_memory` 维护 `my_mem` ↔ `exist_list` 的反向登记（`object.cpp:363-396`）；`allot/delete_allot` 用 `new char[]/delete[]` 管理 `buf/cin_buf`（`object.cpp:628-703`）。**析构只清容器、不 delete 家族成员/被记忆对象**（`object.cpp:138-159`），所有权始终在外部；全程裸指针，无智能指针。
- **静态/全局**：`object_id`、`object_global`（`object.cpp:1368`）、以及 `g_code.i` 的 62 个包主实例都落在 `object.cpp` 这一个 TU 里（另 6 个 C 库包主由各自 TU 定义），静态初始化在 main 前跑完每个包主的构造（如 `Ctimer` 取时间、`Cos` 起 winsock）。`object_global` 只被 `signal_handler` 用来打印位置（`object.cpp:1369-1389`），**从未 `add_global_objects`，家族为空**；`rejoin_signal` 只 `OUT_LINE_N` 后返回 -1（`object.cpp:1397-1401`）。
- **对象体积**：`sizeof(Object)` **未确认/未实测**。静态看 `Osetting` 字段含 15 个 `string/wstring`（`object.h:205-215,242-246`）、13 个 `std::list`（`object.h:225-240`）、2 个 `Udata` + 内嵌 `Otime/Orange/Ocoord/Ccmd` 及 `vptr`，单个对象开销偏大；包类又各自加 `string`/缓冲，建议后续用编译期 `sizeof` 实测后再谈"AoS 世界"的内存账。

## 5. 模板替换机制（为代码生成服务）

核心是"字段里的字符串模板 + 三元组替换"：

- 数据：`string syntax / temp / s_tag / s_rep / upper_str`，`list<CtagItem> l_tag_rule`（`object.h:211-215`、`object.h:229`）；默认 `s_tag="[tag]"`（`object.cpp:104`）。
- 引擎：`s_replace(base,tag,rep)` 循环 `find` 并把游标推进 `rep` 长度，直到 `npos`（`object.cpp:734-754`）；`toupper_replace` 先把 tag/rep 转大写再替换（`object.cpp:767-777`）；`replace_temp(upper_s)` = 可选大写版 + 用 `s_tag→s_rep` 替换 `this->temp`（`object.cpp:784-799`）；`tag_temp(value,upper_s)` = `my_init()` → `s_rep=value` → `replace_temp`（`object.cpp:801-808`）。
- 占位约定：`[tag]` 小写名、`[TAG]` 大写名（`temp_def.h` 中 `CLASS_H_TEMP/CLASS_CPP_TEMP/MAIN_TEMP` 全文如此），`upper_s=1` 时同时替换大写形态（`object.cpp:797`）。
- 模板常量：`temp_def.h:6-19` 定义 `MAIN_TEMP`、`CLASS_H_TEMP`、`CLASS_CPP_TEMP`、`CLASS_H_TEMP_SPEC`、`GLOBAL_CLASS_TEMP`（`\tC[tag] g_[tag];`）、`ADD_ME_TEMP`（`\tp->addMe(g_[tag].where());`）等。
- 消费者（代码生成）：`Cclass::create` 先 `is_definable` 校验再 `replace_temp(1)` 并替换 `cpp_temp`（`class.cpp:173-181`）；`Ccode::create_action` 用 `GLOBAL_CLASS_TEMP`/`ADD_ME_TEMP` 生成全局实例行与 addMe 行（`code.cpp:75-107`），它同时把输出目标设为 `g_code.h/g_code.i/g_code_func.i`（`code.cpp:58-71`）——即"全局装配层由 Ccode 工具写、由内核 TU 编译"的闭环；`Cmain::create_main_cmd` 用 `tag_temp(str_tag)` 生成 main 骨架（`main.cpp:30-59`）。批量生成器另有 `ai/tools/code_macro_gen.py`，本次未深读。
- **未接线**：`add_tag_rule`×3 / `my_tag_rule` / `l_tag_rule` 全仓只有定义与打印，无任何调用者（`object.cpp:810-840` 之外的 grep 为 0），即"多规则模板"是空壳。

## 6. 对象注册链（两条，方向相反）

1. **类工厂（名字 → 新实例）**：`class_map()` 用函数内 `static std::map`（规避静态初始化顺序，`object.cpp:1775-1779`）；`REGISTER_OBJECT_CLASS(cls)` 展开为静态函数 + 静态变量在 main 前注册（`object_def.h:25-27`）；`create_by_name/class_count` 查询（`object.cpp:1788-1799`）。实测仅 62 处注册 vs 2812 个直接派生类 → `load_row`（`object.cpp:879-902`）只能重建这 62 类，其余类需手工 `new`。
2. **全局家族（对象 → 世界）**：`g_code.i:13-75` 定义 62 个包主实例，另 6 个 C 库包主用 `extern` 声明、由各自 TU 定义（`g_code.i:6-11`）；`g_code_func.i:3-84` 的 `add_objects(p)` 对 68 个主实例逐个 `p->addMe(g_x.where())`（operator 一行被注释，`g_code_func.i:47` / `g_code.i:49`）。`addMe` 的指针去重使人可重复调用（`object.cpp:275-278`、`g_code_func.i:75-76` 注释）。末尾对 6 个 C 库包递归 `add_global_objects(p)`（`g_code_func.i:77-82`），把 cstdio/cstdlib/ctime/ctype/string/wchar 的子对象挂进来。`Object::add_global_objects()` 的入口即 `include g_code.i` 后调用 `add_objects(this)`（`object.cpp:286-294`）。

**跨包依赖方向**：类包装头 → `object/object.h`（单向）；`object.h` → L1 无 Object 依赖的 POD 头（单向）；`object.cpp` → `global/g_code.i` → `all/all_h_include.h` → **所有包**（编译期反向耦合）。因此"内核"在头文件层面是干净的下层，在 `object.cpp` 这一个 TU 里却是全仓的汇聚点。

## 7. 扩展点（按可用度排序）

1. **覆盖虚函数**：`deal_cmd`×2、`do_action`、`set_action_parameter`、`runme/transfer`、`func/execute`、`display/help`，以及 50+ 语义槽（`past/future/condition/depend/secure/message/feedback/…`，`object.h:396-455`）；默认实现多为 `-1/0` 占位（`object.cpp:1134-1343`）。
2. **extern 函数表**：`add_ex_func(name, MyFunc)`（`object.cpp:356-361`）+ `execute(fun_name,p,new_thread)`（`object.cpp:612-626`）；`new_thread` 走 `std::thread().detach()`（`object.cpp:58-67`）。构造函数自带 `objec_func`（源码拼写如此，`object.cpp:107`）与 `runcmd`（`ex_func.cpp:17-20`）。
3. **家族组合**：`addMe` + `family` 遍历，是"分发树"的唯一结构（`object.cpp:272-284`、`1551-1581`）。
4. **动作表**：新增一张 `XXX_action.i` + `Action` 行 + 锚点 + COUNT 宏 + `do_action` 分支；可复用 `EatcionRelation` 做掩码匹配（`action_type.h:7-23`）。
5. **表达式调用协议**：`parse/eval_call_expression`（`object_expr.cpp:366-384`）→ `eval_node` 先问 `self`、再按 alias 两轮扫描 family（`object_expr.cpp:328-353`）→ 虚函数 `can_call_expression`/`invoke_call_expression`（默认 false/ENOSYS，`object_expr.cpp:386-402`；实现样例 `libc/libc.cpp:229-237`）。
6. **模板/代码生成**：`temp` + `replace_temp` + `temp_def.h` 宏（见 §5）。
7. **序列化/重建**：`payload()`→JSON（`object.cpp:852-857`、`object_payload.h:77-97`）；`load_row`/`load_family`（`object.cpp:859-902`）；行文本（`object_rows_text.h:27-93`）、快照（`object_snapshot.h:50-195`）、导出（`object_export.h:22-73`）、兄弟序重建（`object_family.h:26-50`）——全是 header-only、无 Object 依赖，可离线单测。
8. **包级全局递归**：覆盖 `add_global_objects(Object*)` 把包内子对象挂进世界（样例 `cstdio.cpp:21-23`、`cmath.cpp:19-21`、`message.cpp:21-23`）。

## 8. 已知缺口与"词条类"

**词条类（只有名字/别名，无行为）**：`Cstatus`/`Cerror`/`Cregister`（`status.cpp:2-7`、`error.cpp:2-7`、`register.cpp:2-7`）、`Ccommand`（`command.cpp:2-7`）、`Cglobal_code`（`global_code.cpp:2-12`）、`Caction`（`action.cpp:4-14` 除 my_init 外无成员函数）、`Cdata`、`Cuuid`、`Cbits`。time 包 4 个类里 `Ctimetree` 只有 ctor/dtor（`timetree.cpp:1-17`），其余有少量实现（`timer.cpp:12-60` 是 C 时间库包装、`timepoint.cpp:24-60` 有 `now/adjust_status`、`timeline.cpp:20-31` 有 `add/adjust_status`），但只有 `Ctimer` 在 `g_code.i:71` 有实例，`Ctimeline/Ctimetree/Ctimepoint` 未挂载。status/error/command/global_code 连实例都没有（`g_code.i:13-75` 无对应行），这些词条类没有任何行为被调用。

| 缺口/瑕疵 | 证据 | 影响 |
| --- | --- | --- |
| `Osetting::action_info` 从未初始化/赋值 | 声明仅 `object.h:186` 一处，全仓无赋值；构造函数 `object.cpp:92-136` 未设 | 读取即未定义值；`ActionInfo` 主链未接 |
| `get_action(char* name)` 系列会自增 `this->action_table` | `object.cpp:1065`、`object.cpp:1092` | 表指针永久偏移；无人调用故未爆 |
| `action_table/count_of_action_table/set_action` 死脚手架 | `object.cpp:966-978`；全仓无 `set_action(` 调用 | 对象从不持有自己的表；查表靠传参 |
| 行级 `Action::action` 恒为 nullptr，`deal_action` 空转 | `file_action.i:9-104`；`object.cpp:1006` | 通用动作执行路径只有 stock_db 用 |
| `deal_action` 只按 `t==0` 停，`is_action_end` 按三字段 | `object.cpp:1004` vs `1029-1033` | 非规范锚点行行为不一致 |
| `dispatch_cmd` 委托成功后仍返回 -1 | `object.cpp:1570-1581` | 调用方无法用返回值判断成功；`code.cpp:973` 直接忽略 |
| `dispatch_runme` 家族递归无深度/环保护 | `object.cpp:1427-1447` | 家族成环即栈溢出风险（需实测构造） |
| `sort_family` 不排序只打印 | `object.cpp:315-327` | 名称与行为不符 |
| `l_tag_rule` 机制未接线 | `object.cpp:810-840`；无调用者 | "多标签规则"是空壳 |
| `object_global` 从未装配、`rejoin_signal` 只打印 | `object.cpp:1368-1401` | 全局信号处理只打印位置，`SIGINT` 分支为空 |
| math/message 的 `add_global_objects` 不可达 | `cmath.cpp:19-21`、`message.cpp:21-23`；`g_code_func.i:77-82` 只调 6 个 C 库包；`message` 连 `g_message` 都没有 | 两包子对象永远进不了家族 |
| time/move/command/global_code 的多数类未挂入 `g_code.i` | `g_code.i:13-75` 只有 `Ctimer` 与 run/exec/exit/esc 四个命令对象；无 `g_move/g_timeline/g_timetree/g_timepoint/g_command/g_global_code` | 这些类只能手写 `new`，世界家族里看不到它们 |
| 只有 62/2812 类可按名字构造 | `object_def.h:25-27`、`object.cpp:1775-1799` | 持久化重建覆盖极窄 |
| 家族/关系查找 O(n) 且递归 | `object.cpp:512-541`、`237-262` | 世界变大后性能问题（需实测） |
| 编码不统一 | 内核层唯一非 UTF-8 文件 `src/time/timepoint.h`（GBK/含非 UTF-8 字节，已用 CP936 解码验证） | 工具链按 UTF-8 读取会失败 |
| 既有 kb 行号漂移 | `ai/kb/03-object-model.md:3` 称 `object.cpp` 1666 行、`:107` 称六步在 `object.cpp:1470`、`:95-105` 的锚点行只有 5 字段 | 实际 1810 行、`object.cpp:1584`、现为 6 字段；引用旧 kb 会指错 |

## 9. 验证方式

本次已执行（只读，未改 `src` 任何文件）：

- `python ai/file-class/tools/file_action_check.py` → `enum values: 73 (none + 72) / table rows: 72 / impl references: 72 / summary: errors=0`（验证"表↔枚举↔do_action"三方一致，锚点不计行）。
- `python ai/file-class/tools/command_catalog.py check` → `summary: errors=0`（命令目录一致）。
- `python ai/tools/codebase_survey.py --check` → `codebase-map stale: run python ai/tools/codebase_survey.py`，exit 1（**既有缺口**，非本次引入；说明 `ai/kb/codebase-map.json` 落后于最新提交）。
- `python ai/tools/check_hygiene.py` → `hygiene: scanned=8226 errors=3`，3 个 H02 尾随空格全在 `src/class/class.cpp:353/358/361`（**既有缺口**，本次分析未触碰 src；本文 md 自检 0 尾随空格/0 tab）。
- 行数/结构统计：字节级 LF 计数（`ReadAllBytes` 统计 `0x0A`）为主，`Get-Content` 结果交叉核对；类/注册/表数量用正则在 `src/**/*.h|*.cpp|*.i` 上统计（见 §0 数字）。**方法学提醒**：本机是 PowerShell 5.1，`Get-Content` 默认按 ANSI/GBK 解码，读 UTF-8 中文文件会错误合并行（本文 md 即被测出 134 vs 202 行），统计时须按字节计数或 `-Encoding UTF8`。

建议但本次未执行（**未确认**，需编译/运行）：

- 内核 TU 编译冒烟：按 AGENTS.md §5 的 zig clang 命令（`-target x86_64-linux-musl -std=c++11 -DWINDOWS_OS=0 -DLINUX_OS=1 -I src ...`）编译 `src/file/file.cpp`，可连带验证 `object.h`/`action_type.h`/六步链的 POSIX 分支。
- 为本文的可测断言补最小单测：`isMe` 返回长度语义、`get_action` 非破坏性重载、`is_action` 的 15 种算子、`s_replace/replace_temp` 边界（empty/重复 tag）、`is_identifier`/`is_definable` 边界、锚点判定三口径差异、`sizeof(Object)`。
- 运行期验证 `dispatch_runme` 的环风险：构造 A.addMe(B)、B.addMe(A) 后调 `dispatch_runme("nonexistent")`，观察是否栈溢出（需先有可运行 main 与 stub 边界）。
