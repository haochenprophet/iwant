# 01 Object 类库：从“万能基类”到可增广的时空对象

> 学习口径：逐行核对当前 `src/object`（`object.h` 约 600 行、`object.cpp` 约 2200 行）与 `uuid/data/relation/ex_func/global` 依赖；历史基线见 `ai/kb/16-object.md`、`ai/kb/src-study/01-core-object-model.md`、`doc/file/file-class/14-object-universe-origin.md`。
> 本轮（object-R1）在 R1 审计基础上增强并修复：统一 `add`/`remove`、函数库 alias/order、name/where/uuid 时空定位、环保护分派、排序、Otime/动作表缺陷；细节与测试见 [`02-object-add-and-space-time.md`](02-object-add-and-space-time.md)。

## 1. Object 给了任何类什么

`class X : public Object` 一次继承五组基础能力：

| 能力组 | 字段/方法 | 说明 |
| --- | --- | --- |
| 身份 | `id`、`uuid`、`name`、`alias`、`symbol`、`package`、`description` | 四层身份：进程序号/跨进程存在/个体名/角色名 |
| 时空 | `Otime`（start/at/end、tm、clock）、`Ocoord`（x/y/z）、`Orange`（range_*）、`locate_value`、`row/column/line` | 何时、何地、覆盖范围、文本位置 |
| 组合 | `family`（我持有的）、`exist_family`（我在谁那里）、`my_mem`/`exist_list`、`l_relation`、`obj_track` | 组成、引用、语义关系、内存账本 |
| 动态函数库 | `ex_func`（`Cmyfunc`）、`execute(...)`、`add_ex_func`/`add`/`remove_ex_func`/`find_ex_func` | 向任意对象注入 func 并调度 |
| 调度/协议 | `Action`/`action_table`、`deal_cmd`/`dispatch_cmd`、`runme`/`dispatch_runme`、`transfer`、`deal_action`、`payload`/`load_row`/`load_family` | 命令、动作、文本分派、持久化重建 |

此外 60+ 虚函数（`get_class/where/who/when/how/get/display/different/task/transaction/...`）是可覆盖的“询问接口”，默认多返回 -1/0；派生类只实现有意义的少数。`Object::runme` 用 40+ `strcmp` 把词映射到虚函数，`dispatch_runme` 再沿 family 递归转发。

## 2. 四重身份与时空坐标

### 2.1 身份层

| 层 | 来源 | 唯一性 | 用途 |
| --- | --- | --- | --- |
| 地址 `this` / `where()` | 进程内存 | 仅存活期 | 空间身份；虚函数可代理（`CproxyNode` 测试） |
| `id` | 原子全局序号（`object.cpp:91` 附近） | 进程内唯一，重启归零 | 进程内序号、排序键 |
| `uuid` | `Ouuid`（GUID：Linux `uuid_generate` / Win `CoCreateGuid`；32 位十六进制） | 跨进程/重建稳定 | 持久身份、`operator==(Object*)`、`load_row` |
| `name` | 构造 `"Object"+id`；派生 `my_init` 常改为类名；`load_row` 可恢复 | 不保证唯一（同类多实例同名） | 个体称呼、`isMe`、命令/定位 |
| `alias` | 构造为 `"Object"`；派生设为角色词（`file`/`code`/...） | 类级共享 | “一个词代表一类对象”；`isMe` |

- `isMe(char*/string*/string/int)` 匹配 name/alias/id，返回匹配长度（>0 为真）。
- `operator==(Object*)` 用 uuid；`== "name"`/`== id` 走 `isMe`。
- `who()` 打印身份并返回 this；`when()` 返回 `&start_time`；`get_class()` 返回 this。
- `myName()` 打印 `name/alias/id/uuid/at:<where>`。
- R1 新增 `where_text()`：一行 `name=... alias=... id=... uuid=... where=0x... self=0x... coord=(x,y,z) time=[start,at,end]`，把身份与时空坐标统一成可日志/可解析的定位行。

### 2.2 时空字段

- `Otime`：`start_time`（记忆起点）、`at_time`（当前）、`end_time`（终点）；`tm_start/tm_at/tm_end`；`start_clock/at_clock/end_clock`。R1 用自有 `tm_*_buf` + `localtime_r`/`localtime_s` 修复历史上三指针指向同一 `localtime` 静态结构体的别名缺陷。
- `Ocoord x/y/z`、`Orange range_start/range_amount/range_end`、`locate_value`：空间/范围/定位值；R1 把字段 `locate` 改名 `locate_value`，避免与定位方法 `locate()` 冲突（仓库内无外部引用）。
- R1 新增：`set_time_window(start,at,end)`、`touch_time([at])`、`in_time(t)`；`load_row` 恢复时间字段时同步刷新 tm 缓冲。
- 设计结论：**name/alias 是称呼，id 是进程序号，uuid 是跨进程存在，where 是空间身份，Otime/Ocoord 是时空坐标**；定位器把这些层组合成可查询的“时空地址”。

## 3. add：动态类库的写入原语

### 3.1 族谱

| 入口 | 目标容器 | 方向/语义 |
| --- | --- | --- |
| `addMe(Object*)` / `add(Object*)` | `family` | 双向：`this->family += o` 且 `o->exist_family += this`；指针去重；允许 `addMe(this)` 自引用 |
| `add(Object*, Orelation*)` / `add_relation` | `l_relation`（`ObjectRelation*`） | 语义关系（类型+参数），不进入 family 分派 |
| `add(fun_name, MyFunc[, alias[, order]])` / `add_ex_func` | `ex_func`（`Cmyfunc`） | 私有函数库；同名同 alias 幂等替换；支持别名与调度 order |
| `add_memory(Object*)` | `my_mem` | 内存/对象持有账本，反向 `exist_list` |
| `add_tag_rule(...)` | `l_tag_rule` | 模板替换规则 |
| `add_global_objects(p)` | family（批量） | 调用生成代码 `add_objects(p)` 挂载全局包主对象 |

### 3.2 拆除

- `remove(Object*)`（R1）返回 1/0；`removeMe(void*)`（R1 修复）同时清理目标的 `exist_family`；`remove_exist_family()` 由子对象发起从所有父拆除；`clear_family()`（R1）对存活子对象做对称拆除。
- 析构仍只 `family.clear()`（不反拆）：作者历史踩过父/子析构顺序导致的 UAF，本库明确“family 只存引用、不拥有生命周期”，调用方负责显式拆除。`clear_family()` 也只应在子对象仍存活时使用。

### 3.3 函数库

- `Cmyfunc{name, alias, p_func, priority(运行计数), order(调度次序)}`。
- 构造默认注册 `objec_func`（历史拼写，R1 增加正确别名 `object_func`）与 `runcmd`。
- `execute(fun_name, p, new_thread)`：收集全部匹配（name/alias），按 `order` 降序稳定排序后依次执行，返回最后一个返回值；未命中 -1。`new_thread=true` 时 `std::thread(...).detach()`。
- R1 提供 `find_ex_func`、`remove_ex_func`、`ex_func_count`，并让 `add`/`add_ex_func` 做参数校验与幂等替换。

### 3.4 生成链

`template/temp_def.h` 的 `ADD_ME_TEMP` 生成 `p->addMe(g_<tag>.where())`；`global/g_code.i` 声明/定义 68 个包主实例，`src/global/g_code_func.i` 的 `add_objects(p)` 批量挂载；`Object::add_global_objects(p)` 调用它；`ai/tools/code_macro_gen.py`/`Ccode` 生成新包时追加同类行。`addMe` 去重使重复装配幂等。

## 4. 家族图、寻址与分派

- `family` 是“我持有的对象的引用表”，`exist_family` 是反向账本；`my_family`/`sort_family` 显示，`execute(Object*, obj_name, fun_name, p)` 在 `o->family` 一层按 `isMe` 找执行者。
- `dispatch_cmd`：`argv[1]=="runme"` 走 `dispatch_runme`；`isMe(argv[1])` 交 `deal_cmd`；否则递归 family。
- `dispatch_runme`：`this->runme(word,p)`，返回 -1 表示未处理→继续 family；空家族 -2；命中返回值。`runme` 内置 40+ 词到虚函数（`who/execute/system/...`）。
- R1：两者加 visited + 深度 128；`dispatch_runme` 子分支 -2 继续；`dispatch_cmd` 子对象成功返回 0（历史恒返 -1 缺陷修复）。
- `get_action`：从 `action_table` 按词查位；R1 修复 `char*` 重载自增 `action_table` 指针导致表破坏的问题，并补 null 保护。
- `sort_family`：R1 改为按 `id` 升序真正排序并保持显示；新增 `sort_family_by(cmp)` 支持调用方比较器。

## 5. 动作与命令

- 动作用位掩码 `ACTION_T`；表 `Action[]` 以全零行锚点；`set_action` 绑定；`get_action` 名称→位；`deal_action` 按 `EatcionRelation` 操作后 `do_action`。
- 仓库动作表实际只使用 `equal`、`bit_and`、`none`；`and_/or_/not_/bit_or/bit_not/not_and/not_or` 的历史语义仍保留、未改（记录在限制中）。
- `deal_cmd(argc,argv)`（基类）打印参数；包命令对象覆盖实现六步（校验→存 cmd→silent→取 action→设参→do_action）。

## 6. 持久化/重建

- `payload()`：坐标/时间/action → JSON（`object_payload.h`）；`load_row(class_name,name,uuid,action,payload)` 经 `class_map` 工厂重建并恢复 name/uuid/action/时空字段（R1 同步刷新 tm）；`load_family` 按 uuid 重建 family 顺序；`object_export.h`/`object_snapshot.h`/`object_rows_text.h` 提供导出/快照/行文本（header-only，可离线测试）。

## 7. 历史基线与本轮状态

| 历史结论（14/KB16） | R1 现状 |
| --- | --- |
| `removeMe` 不对称 | 已修：同步 `exist_family`；测试 `removeMe reverse cleanup` |
| `sort_family` 只打印不排序 | 已修：按 id 排序；`sort_family_by` |
| `dispatch_runme`/`dispatch_cmd` 无环/深度保护 | 已修：visited+128；测试 cycle |
| `dispatch_cmd` 恒返 -1 | 已修：子命中返回 0 |
| `get_action` 自增表指针 | 已修 |
| `Otime` `localtime` 三别名 | 已修：自有 tm 缓冲 |
| `addMe` 不去重（文档旧说法） | 代码实际已指针去重（R1 测试确认） |
| 无统一 `add`/无函数库删除/别名/顺序 | 已新增 |
| 无 name/where/uuid 定位器 | 已新增 `locate_*`、`locate`、`locate_at_time`、`where_text` |
| `is_action` 逻辑关系语义 | 未改（仅记录） |
| 析构反拆、复制控制、线程安全 | 仍未做（限制） |

## 8. 已知限制（保留）

1. family/exist_family 不拥有生命周期；析构不反拆；父子析构顺序仍需调用方保证。
2. 非线程安全：family/ex_func/action 无锁；`object_id` 已原子。
3. `is_action` 的 `and_/or_/not_/bit_or/bit_not` 语义可疑；推荐 `equal`/`bit_and`。
4. `Otime` 增加 3×`struct tm` 体积；`Object` 复制仍不安全（未禁拷贝，避免破坏现有编译）。
5. `locate` 对共享 alias/同名 name 返回 DFS 首个；uuid 最可靠；`locate_at_time` 对默认对象是创建时刻点窗。
6. `runme` 是 40+ `strcmp` 线性分派；family 遍历 O(n)，无索引/缓存。
7. 空间坐标 `Ocoord`/`Orange` 仅记录与输出，`locate` 未实现坐标范围查询；跨进程靠 uuid+持久化字段。
8. 文本 `where` 是进程内指针，`where_text` 中的地址不能跨进程复用。
