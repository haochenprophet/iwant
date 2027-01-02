# 02 Object-R1：动态 add 扩展与 name/where/uuid 时空定位

> 实装：`src/object/object.h`、`src/object/object.cpp`；测试：`ai/object-class/validation/object_core_test.cpp`；门禁：`python3 ai/object-class/validation/check.py`（`--asan`/`--debug`）；矩阵：`ai/object-class/object_matrix.json` + `ai/object-class/tools/object_matrix.py --check`。
> 本文所有行号以 object-R1 提交时为准。

## 1. 为什么做这一轮

`Object` 是 103 包/3117 类的共同基类，历史审计（`ai/kb/16-object.md`、`14-object-universe-origin.md`）已指出：
- `add` 家族分散（`addMe`/`add_ex_func`/`add_relation`/`add_memory`），缺少统一入口与函数库管理；
- `name`/`where`/`uuid`/`id` 四层身份没有统一查询入口，时空字段（`Otime`/`Ocoord`）只存不查；
- `removeMe` 不对称、`dispatch_*` 无环保护、`dispatch_cmd` 恒返 -1、`get_action` 破坏表指针、`sort_family` 不排序、`Otime` tm 别名等真实缺陷。

本轮（object-R1）目标：**让 `add` 真正成为类库动态增强的统一原语，让 name/where/uuid 成为时空定位键，并修复上述缺陷**。保持现有包/生成代码兼容。

## 2. 新增/增强 API 速查

### 2.1 动态增强（add / remove）

| API | 签名/位置 | 行为 |
| --- | --- | --- |
| `add(Object*)` | `Object *add(Object *o)`；`object.cpp:352` | `addMe` 别名，返回 `this` 支持 `a + b + c` 链式；指针去重；`add(this)` 自引用 |
| `add(Object*, Orelation*)` | `int add(Object *o, Orelation *r)`；`:358` | `add_relation` 别名；0 成功/-1 失败 |
| `add(fun_name, MyFunc[, alias[, order]])` | `bool add(const string&, MyFunc, const string& alias="", long long order=0)`；`:363` | `add_ex_func` 别名；空名/空 func 返回 false |
| `add_ex_func(...)` | `:489` | 同名同 alias **幂等替换**（更新 func/order），否则追加；默认 alias=name；`order` 越大越先执行 |
| `remove(Object*)` | `int remove(Object *o)`；`:338` | 对称拆除，返回是否删到（1/0） |
| `removeMe(void*)` | `:329` | 从 family 删除并同步清理 `o->exist_family` |
| `clear_family()` | `int clear_family()`；`:368` | 拆除全部子引用（存活子对象），返回条数；析构仍不自动反拆 |
| `remove_exist_family()` | `:383` | 子对象从所有父移除自己；适配 R1 对称 `removeMe` |
| `remove_ex_func(name[,alias])` | `:508/:525` | 删除匹配 handler；单参按 name 或 alias，双参按 name+alias；返回条数 |
| `find_ex_func(name[,alias])` | `:542` | 返回 handler 指针；`ex_func_count()`；`my_ex_func()` 打印 alias/order/run |
| `operator+ / operator-` | `object.h` | 返回 `Object&` 可链式；`-` 走对称 `removeMe` |

默认构造仍注册 `objec_func`（历史拼写）与 `runcmd`；R1 为 `object_func` 增加正确别名：`execute("objec_func")` 与 `execute("object_func")` 等价。

### 2.2 函数库调度（execute）

- 收集所有 `isMe(name)` 的 `Cmyfunc`（name 或 alias 匹配）；
- 按 `order` 降序 **稳定排序**（同 order 保持添加顺序）；
- 依次 `runMe(p, new_thread)`；返回最后一个返回值；无匹配 -1；
- `Cmyfunc::priority` 作为运行计数继续递增（兼容旧语义）；`order` 是独立的调度键。

```cpp
Object o;
o.add("low",  fn_low,  "l", 0);
o.add("high", fn_high, "h", 10);
o.execute("low", nullptr);      // 依次 high -> low，返回 low 的返回值
o.remove_ex_func("h");          // 只删 high
```

### 2.3 时空定位（name / where / uuid / id）

| API | 位置 | 语义 |
| --- | --- | --- |
| `locate_by_name(name, max_depth=128)` | `:1106` | 从 `this` 起 DFS family，name 精确匹配；深度上限；visited 防环 |
| `locate_by_alias(alias, max_depth=128)` | `:1111` | alias 匹配（共享 alias 返回 DFS 首个） |
| `locate_by_uuid(uuid, max_depth=128)` | `:1116` | uuid 精确匹配（跨进程身份） |
| `locate_by_id(id, max_depth=128)` | `:1121` | 进程内 id |
| `locate_by_where(where, max_depth=128)` | `:1126` | 匹配 `op->where() == where`；虚函数可代理 |
| `locate(key, max_depth=128)` | `:1168` | 统一入口，优先级 **uuid → name → alias → id → where**；where 支持 `0x...`、`where=0x...`、`where:0x...`、`@0x...` |
| `locate_at_time(key, when, max_depth=128)` | `:1173` | 在 `locate` 基础上过滤 `in_time(when)`（时空窗定位） |
| `where_text()` | `:1178` | 一行：`name=... alias=... id=... uuid=... where=0x... self=0x... coord=(...) time=[...]` |
| `in_time(t)` | `:1193` | `start_time <= t <= end_time`；起止倒置返回 0 |
| `set_time_window(start, at, end)` | `:1199` | 校验 start<=end；更新时间与 `tm_*_buf`；返回 0/-1 |
| `touch_time([at])` | `:1217` | 更新 `at_time`/`at_clock`/`tm_at`；at=0 取当前时间 |

语义要点：
1. **name/alias 是称呼，不保证唯一**：派生类 `my_init` 常把同类实例设成同名（`Cfile`），`locate_by_name` 返回 DFS 首个；需要唯一时用 `uuid`/`id`。
2. **where 是空间身份**：默认 `where()==this`；代理对象覆盖 `where()` 后，`locate_by_where(target)` 能找到代理。
3. **locate 优先级**：`locate(nb.uuid)` 即使另有对象把 name 改成同一串，也先命中 uuid（测试 `locate uuid precedence`）。
4. **环安全**：`root→a→b→root` 的环、`addMe(this)` 自引用都能安全定位/分派（visited + 深度 128）。
5. **深度**：路径 root(0)→a(1)→b(2)→c(3) 在 `max_depth=2` 时找不到 c，`max_depth=3` 可找到（测试 `locate name depth cap`）。
6. **时间窗**：默认对象 `start=at=end=创建时刻`（点窗）；`set_time_window` 后可查区间；`locate_at_time` 对命中节点再过滤时间。

```cpp
root.add(&a); a.add(&b); root.add(&c);
root.locate_by_name("b");          // == &b（或 DFS 首个同名）
root.locate_by_uuid(b.uuid);       // == &b
root.locate(ptr_key(&c));          // == &c（where 定位）
a.set_time_window(100, 150, 200);
root.locate_at_time("a", 150);     // == &a
root.locate("where=" + ptr_key(&c));// == &c
```

### 2.4 分派/排序/动作修复

| 修改 | 位置 | 说明 |
| --- | --- | --- |
| `dispatch_runme` 环/深度保护 | `:1815`（guard）、`:1841`（入口） | visited + 128；子分支返回 -1/-2 时继续；叶子无家族返回 -2；命中返回 runme 返回值 |
| `dispatch_cmd` 环/深度保护 + 返回值 | `:1951`（guard）、`:1982`（入口） | 子对象命中返回 0（修复恒返 -1）；未知返回 -1；argc<2 返回 1 |
| `sort_family` / `sort_family_by` | `:407`、`:434` | 按 id 升序 / 调用方 `bool(Object&,Object&)` 比较器；稳定排序；返回数量；`exist_family` 不变 |
| `get_action(char*)` 等 | `:1428`、`:1439` | 不再自增 `action_table`；null 保护；表指针保持不变 |
| `set_time` | `:1240` 附近 | t==nullptr 返回 -1；原有字段/范围校验保留 |
| `is_path`/`is_identifier`/`is_definable` | `:1690` 附近 | null 安全 |
| `object_id` | `:91` 附近 | `std::atomic<long>` fetch_add；名称用同一 new_id |
| `load_row` | `:1255` | 解析 payload 后调用 `set_time_window` 刷新 tm；start>end 回退直接赋值 |
| `Otime` | `:101` | `tm_*_buf` 自有存储 + `localtime_r`/`localtime_s`；`tm_start/tm_at/tm_end` 不再互为别名 |
| `locate` 字段改名 | `object.h` | `long locate` → `long locate_value`（避免与方法 `locate()` 冲突；仓库内无外部引用） |
| `add_global_objects` | 不变 | 仍调用生成代码 `add_objects`；门禁桩验证安全 |

## 3. 兼容性说明

- 保留 `addMe`、`add_ex_func`、`add_relation`、`add_memory`、`add_tag_rule`、`removeMe`、`remove_exist_family`、`sort_family(void*)`、`dispatch_*`、`execute` 等旧签名与语义。
- `add_ex_func` 由 2 参扩展为带默认参数（alias、order），原有 2 参调用源码兼容；同名同 alias 现在幂等替换（此前会重复追加）。若需要多 handler 同名并存，给不同 alias（如 `add("f", fn, "a1")`、`add("f", fn2, "a2")`）。
- `execute` 仍“全部执行”，但顺序改由 `order` 决定（默认 0 时保持添加顺序）；返回最后一个返回值。
- `operator+`/`-` 返回 `Object&`（原 void）；语句用法 `a + b;` 不变，新增链式 `a + b + c`。
- 默认对象 `name` 仍是 `"Object"+id`，`alias/symbol` 仍为 `"Object"`（历史行为；派生类 `my_init` 覆盖）。
- `sort_family(void*)` 不再把 `p` 当函数指针（历史注释与实现不符，且全库无调用点）；需要比较器用 `sort_family_by(cmp)`。
- 未改：`is_action` 的逻辑关系位、析构反向拆除、拷贝控制、线程安全、`runme` 的 -1 继续搜索契约。

## 4. 测试与门禁

`ai/object-class/validation/object_core_test.cpp`：**134 断言**，覆盖：

- 身份：id/name/alias/uuid/where/who/when/where_text、`isMe`/`operator==`、空指针与路径/标识符判断、Otime 自有 tm。
- 家族：add/幂等/自引用/operator+/-、remove/removeMe 对称、remove_exist_family、clear_family、relation add/clear。
- 函数库：add/alias/幂等替换/order 排序/同序稳定/运行计数、默认 `objec_func`/`object_func`/`runcmd`、remove/find/count。
- 定位：name/alias/uuid/id/where、深度上限、uuid 优先、环安全、代理 where、`where=`/`@`/`0x` 形式、where_text。
- 时空：Otime 时间窗、in_time、touch_time、set_time 空指针与字段、locate_at_time、默认点窗。
- 分派：dispatch_cmd 子命中/根/未知/短参数/环/自环；dispatch_runme 叶/家族/未命中/环/自环；sort_family/sort_family_by；动作表指针稳定；工厂/load_row/load_family/payload。

门禁：`python3 ai/object-class/validation/check.py`（normal/`--asan`/`--debug`；`object.cpp` 单独 `-Werror` 零告警；Linux stub 边界见脚本注释）。矩阵：`python3 ai/object-class/tools/object_matrix.py --check`。共享回归见 [`04-validation.md`](04-validation.md)。

## 5. 限制与后续

- `family`/`exist_family` 不拥有生命周期，析构不反拆；`clear_family()` 仅用于存活子对象。
- 非线程安全；`object_id` 原子但容器无锁。
- `is_action` 的 `and_/or_/not_/bit_or/bit_not/not_and/not_or` 未改语义。
- 空间坐标 `Ocoord`/`Orange` 未做范围查询；`where` 指针不能跨进程。
- 未做 family 索引/缓存；`runme` 仍是 40+ `strcmp`。
- 后续可选：`execute_first`（优先级选一个）、family 哈希索引、`locate` 坐标查询、`is_action` 语义清理、Object 拷贝禁用（需全库编译验证）、析构安全反拆（需生命周期协议）。
