# Object 类库学习笔记（2026-01-02，R1）

> 依据当前源码逐行核对：`src/object/object.h`、`object.cpp`、`object_expr.cpp`、`src/uuid`、`src/data`、`src/relation`、`src/ex_func`、`src/global`。
> 历史基线：`ai/kb/16-object.md`、`ai/kb/src-study/01-core-object-model.md`、`doc/file/file-class/14-object-universe-origin.md`（其中部分“缺陷/未做”已在 R1 修复，见 §7）。
> 本轮交付：`doc/object-class/01-object-library.md`（架构/学习）、`02-object-add-and-space-time.md`（新增 API 与验证）、`ai/object-class/validation/`（Linux 真实 object.cpp 门禁）。

## 1. 为什么 Object 是“类库的类库”

任何类只要 `public Object`，就同时继承了五组能力，不需要重复实现：

| 组 | 字段/方法 | 作用 |
| --- | --- | --- |
| 存在/身份 | `id`、`uuid`、`name`、`alias`、`symbol`、`package`、`description` | 我是谁、在哪个进程/世界/角色里 |
| 时空 | `Otime`（start/at/end、tm、clock）、`Ocoord`（x/y/z）、`Orange`（range_start/amount/end）、`locate_value` | 我何时、何地、覆盖什么范围 |
| 组合 | `family`（我持有的）、`exist_family`（我在谁那里）、`my_mem`/`exist_list`、`l_relation`、`obj_track` | 我与谁组成/关联 |
| 动态函数库 | `ex_func`（`Cmyfunc` 列表）、`execute(...)`、`add_ex_func`、`add`、`remove_ex_func` | 给任意对象注入可执行 func |
| 调度/协议 | `Action`/`action_table`、`deal_cmd`/`dispatch_cmd`、`runme`/`dispatch_runme`、`transfer`、`deal_action`、`load_row`/`payload` | 命令、动作、文本分派、持久化重建 |

`Object` 自身有 60+ 虚函数（`runme` 用 40+ 个 `strcmp` 把词映射到虚函数），派生类只覆盖需要的少数；默认实现多数返回 -1，形成“可被询问但不强制实现”的协议。

## 2. 身份四层（name / where / uuid / id）

源码事实（R1 后）：

- **构造**（`object.cpp:122`）：`id = atomic fetch_add(1)+1`（线程安全自增），`name = "Object" + id`，`alias = symbol = "Object"`，`uuid` 由基类 `Ouuid` 构造时生成（`src/uuid/uuid.cpp`，Linux `uuid_generate`，Windows `CoCreateGuid`，格式 `UUID_FORMAT` 32 位十六进制）。
- **name**：实例名，构造时唯一；`load_row`（`object.cpp:1255`）可恢复/改写。派生类 `my_init` 常把 name 改成类名（如 `Cfile` 的 `"Cfile"`），导致**同类多实例 name 相同**——name 是“称呼”，不保证唯一。
- **alias**：角色/词名（`file`、`code`、`Object`），同类共享；`isMe` 同时认 name 与 alias（`object.cpp:462-486`），所以“一个词可以代表一类对象”。
- **id**：进程内创建序号（重启归零），`my_id()`；不能作持久身份。
- **uuid**：GUID 字符串，跨进程/重建稳定，`my_uuid()`；`operator==(Object*)` 用 uuid 判等（`object.h`），`load_row` 恢复；持久身份用 uuid。
- **where()**：虚函数，默认返回 `this`（`object.cpp:1488`）；代理对象可覆盖为被代理者（测试 `CproxyNode`）。`who()` 打印身份并返回 `this`；`when()` 返回 `&start_time`；`get_class()` 返回 `this`。
- **where_text()**（R1，`object.cpp:1178`）：一行输出 `name/alias/id/uuid/where=0x.../self=0x.../coord/time`，把四层身份与时空坐标串起来，便于日志与定位。

## 3. add：动态类库的写入原语

### 3.1 已有 + R1 统一入口

| API | 行为 | 方向 |
| --- | --- | --- |
| `addMe(Object*)`（`object.cpp:305`） | 指针去重；`this->family += o` 且 `o->exist_family += this`；`addMe(this)` 允许自引用 | 双向 |
| `add(Object*)`（R1，`:352`） | `addMe` 的链式别名，返回 `this`；`a + b + c` 可用 | 双向 |
| `add(Object*, Orelation*)`（`:358`） | `add_relation` 别名；关系存 `l_relation` | 单侧语义关系 |
| `add(fun_name, MyFunc[, alias[, order]])`（`:363`） | `add_ex_func` 别名：函数库 `ex_func` | 私有函数表 |
| `add_ex_func(...)`（`:489`） | 同名同 alias 幂等替换；否则追加；保存 `alias`、`order` | 私有函数表 |
| `removeMe(void*)`（`:329`） | 从 `family` 删除并**同步清理**对方 `exist_family`（R1 修复对称性） | 双向 |
| `remove(Object*)`（`:338`） | 返回是否删到（1/0） | 双向 |
| `clear_family()`（`:368`） | 对存活子对象做对称拆除，返回条数（析构仍用 `family.clear()` 以避免悬垂子指针 UAF） | 双向 |
| `remove_exist_family()`（`:383`） | 子对象发起：从所有父对象移除自己 | 双向 |
| `remove_ex_func(name[,alias])`（`:508/:525`） | 删除匹配 handler，返回条数 | 私有函数表 |
| `find_ex_func(name[,alias])`（`:542`） | 查询 handler 指针；`ex_func_count()` | 私有函数表 |
| `op+ / op-`（`object.h`） | R1 改为返回 `Object&`，可链式 | 糖 |

合计 `add` 写入口径：**类（family）**、**关系（l_relation）**、**函数（ex_func）**、**内存（my_mem）**、**规则（l_tag_rule）** 各自有 add；R1 把前三种统一为 `add` 重载并保留旧名兼容。

### 3.2 动态函数库语义

- `Cmyfunc{name, alias, p_func, priority(运行计数), order(调度次序)}`；`execute(fun_name, p, new_thread)` 收集所有 `isMe` 匹配项，按 `order` 降序稳定排序后**全部执行**，返回最后一个返回值（历史“全跑”契约保留）；未命中 -1。
- 默认构造注册 `objec_func`（历史拼写；R1 增加正确别名 `object_func`）与 `runcmd`；`execute("object_func")` 与 `execute("objec_func")` 等价。
- 线程：`new_thread=true` 时 `std::thread(func,p).detach()`；无线程池/背压（见 §8 限制）。

### 3.3 add_objects / 全局世界

- 生成代码：`template/temp_def.h` 的 `ADD_ME_TEMP` → `p->addMe(g_[tag].where())`；`global/g_code.i` 定义包主实例，`g_code_func.i` 的 `add_objects(p)` 批量挂载；`Object::add_global_objects(p)` 调用它（`object.cpp`）。
- 生成链使“世界”= 根对象 + 68 个包主对象 + 各包子对象；`addMe` 指针去重使重复装配幂等。

## 4. 家族图、寻址与分派

- `family`/`exist_family` 是引用账本，不拥有生命周期。历史不对称（`removeMe` 只删正向）已在 R1 修复；`remove_exist_family` 适配新语义。
- **执行**：`execute(Object *o, obj_name, fun_name, p, new_thread)` 在 `o->family` 一层内按 `isMe` 找人执行；`obj_name` 为空时对所有子对象执行 `fun_name`；失败回退 `runcmd`（需注意）。
- **文本分派**：`runme` 把 `"who"/"execute"/"system"/...` 映射到虚函数；`dispatch_runme` 沿 family 深度优先搜索（返回 -1 继续、-2 空、>=0 命中）。
- **命令分派**：`dispatch_cmd`：`argv[1]=="runme"` 走 `dispatch_runme`；`isMe(argv[1])` 交给 `deal_cmd`；否则递归 family。
- R1 修复：
  - 两者都加 **visited 集合 + 深度 128 上限**（self/环不再栈溢出）；
  - `dispatch_runme` 子分支返回 -2 时继续搜索（不再提前返回 -2）；
  - `dispatch_cmd` 子对象成功时返回 0（修复历史“恒返 -1”）。
- `runme` 的返回 -1 有“继续搜索”含义（历史契约），返回 -1 的实现可能触发整树搜索；R1 保持该契约，仅加保护。

## 5. 动作、命令与动作关系

- `Action{table, t, relation, action, name, help}`，全零行锚点；`set_action` 存表；`get_action` 按词找位；`deal_action` 按关系执行 `do_action`。
- R1 修复 `get_action(char*)` 与 `get_action(char*, ACTION_T*)` **自增 `action_table` 指针**的缺陷（改为局部扫描，表指针不变）；补充 null 保护。
- 关系语义：`equal`、`bit_and` 可靠；`and_/or_/not_/bit_or/bit_not/not_and/not_or` 历史语义可疑（`ai/kb/16-object.md` 已记为缺陷），仓库动作表实际只用 `equal`/`bit_and`/`none`；R1 不改语义，只记录。
- `is_action_end` 判 `t==0 && action_class==0 && name==nullptr`（锚点）；`deal_cmd` 六步：校验→保存 cmd→silent→取 action→设参→do_action。

## 6. 时空字段与定位

- `Otime`：构造记录 `start=at=end=now`、`tm_*` 与 `clock`；历史 `localtime` 三次返回同一静态结构体导致 `tm_start/tm_at/tm_end` **互为别名**；R1 改为自有 `tm_*_buf` + `localtime_r`/`localtime_s`，指针指向各自缓冲区；`set_time` 增加 null 守卫；`set_time_window(start,at,end)`、`touch_time(now)`、`in_time(t)` 提供时间窗语义。
- `Ocoord{x,y,z}`、`Orange{range_start,range_amount,range_end}`、`locate_value`（R1 由字段 `locate` 改名，避免与定位方法 `locate()` 冲突；仓库内无外部引用）。
- **定位器（R1）**：`locate_by_name/alias/uuid/id/where` + `locate(key)` + `locate_at_time(key, t)`：
  - 以 `this` 为根，对 family 深度优先；visited 防环、深度上限 128；
  - `locate(key)` 优先级：**uuid → name → alias → id → where**（`0x...`/`where=0x...`/`where:0x...`/`@0x...`）；
  - `where` 匹配调用虚 `where()`，支持代理；
  - `locate_at_time` 在命中后再用 `in_time(t)` 过滤；`where_text()` 提供一行时空定位文本。
- 设计结论：name/alias 是“称呼”，id 是进程序号，uuid 是跨进程存在，where 是空间身份；`locate` 是“在这些层里找对象”的统一入口，时间过滤把定位从空间扩展到时空窗。

## 7. 本轮修复/增强清单（对应测试）

| 项 | R1 状态 | 证据 |
| --- | --- | --- |
| 统一 `add`/`remove`/`clear_family`/`remove_ex_func`/`find_ex_func` | done | `object_core_test` add/family/ex_func 段 |
| `add_ex_func` alias/order/幂等替换/优先级执行 | done | `execute` 顺序、替换、删除测试 |
| `objec_func` 拼写兼容 + `object_func` 正确别名 | done | `ext historical typo alias` |
| `removeMe` 对称（同步 `exist_family`） | fixed | `removeMe reverse cleanup`、`operator- symmetric` |
| `dispatch_runme`/`dispatch_cmd` 环/深度保护；`dispatch_cmd` 返回值 | fixed | `dispatch cycle`、`runme cycle`、`dispatch child` |
| `sort_family` 真排序 + `sort_family_by` 比较器 | fixed | `sort_family default id order`、`sort_family_by name order` |
| `get_action` 不再移动 `action_table`；null 保护 | fixed | `action table pointer stable` |
| `Otime` tm 别名、`set_time` 空指针 | fixed | `identity Otime owned tm`、`time set_time null` |
| `is_path`/`is_identifier`/`is_definable` 空指针 | fixed | `identity null guards` |
| `object_id` 原子自增 | fixed | `identity id`（并发测试未做，代码审计） |
| `load_row` 刷新 tm 缓冲 | fixed | `factory load_row` |
| name/where/uuid/id/时间窗定位 | new | `locate*`、`time locate*` 段 |
| `is_action` 逻辑关系语义 | open | §5；仓库未使用 |
| 析构反向拆除、复制控制、family 锁 | open | §8 |

## 8. 限制与风险（如实记录）

1. `family`/`exist_family` 是裸引用，不拥有生命周期；父对象先析构或子对象先 delete 仍可能悬垂；使用 `clear_family()`/`remove_exist_family()` 显式拆除，析构不自动反拆（作者历史注释 `// error exception !!` 的 UAF 风险仍在）。
2. 非线程安全：family/ex_func/action 无锁；`object_id` 已原子，但容器并发读写仍需调用方同步。
3. `add_ex_func` 同名同 alias 替换、不同 alias 并存；`execute` 全跑并由 order 决定顺序；没有单次最优/短路选择器（按需另加 `execute_first`）。
4. `dispatch_runme` 返回 -1 的实现会触发继续搜索（历史契约），不能区分“未找到”与“找到但返回 -1”。
5. `locate` 对共享 alias/同名 name 返回 DFS 首个；uuid 精确匹配最可靠；`locate_at_time` 对默认对象（start=at=end=创建时刻）是点时间窗。
6. `Otime` 增大对象体积（3×`struct tm`）；`Object` 复制语义仍不安全（未禁拷贝，避免破坏现有编译）。
7. `runme` 大量 `strcmp`、family 遍历 O(n)、无索引；更大世界可考虑 hash 索引（本轮不做，避免侵入）。
8. 空间坐标 `Ocoord`/`Orange` 已有字段与文本输出，但 `locate` 未做坐标范围查询；`where` 仍是进程内指针，跨进程定位靠 uuid + 持久化字段。

## 9. 验证

- `python3 ai/object-class/validation/check.py`：真实 `object.cpp`/`object_expr.cpp`/`data.cpp` + 最小 `global/g_code.i`/`uuid` 桩；`OBJECT_CORE pass=134 fail=0`；`object.cpp` 单独 `-Werror` 零告警；`--asan`、`--debug` 见 PROGRESS。
- 共享回归：`ai/object-expression/validation/check.py`（EXPR 25/0）、`ai/libc-class/validation/libc_check.py`（clibc 编译 7 包 + suite）、`ai/tree-class/validation/smoke.py`、`ai/file-class/validation/file_tree_check.py` 等（见 R1 提交说明/PROGRESS）。
