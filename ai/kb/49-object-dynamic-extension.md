# 49 Object 类库动态增强与时空定位（object-R1）

> 2026-01-02 一轮对象类库学习/增强；实现 `src/object/object.h/.cpp`；文档 `doc/object-class/01-object-library.md`、`02-object-add-and-space-time.md`、`04-validation.md`；门禁 `python3 ai/object-class/validation/check.py`（`OBJECT_CORE 134/0`，`--asan`/`--debug`）；矩阵 `ai/object-class/tools/object_matrix.py --check`。
> 历史基线：`ai/kb/16-object.md`、`ai/kb/src-study/01-core-object-model.md`、`doc/file/file-class/14-object-universe-origin.md`；本轮修复了其中多项“未做/缺陷”。

## 1. 一句话模型

`Object` 给所有类五组能力：**身份**（name/alias/where/uuid/id）、**时空**（Otime/Ocoord/Orange）、**组合**（family/exist_family/l_relation/my_mem）、**动态函数库**（ex_func/execute/add）和**调度协议**（action/deal_cmd/dispatch/runme/payload）。`add` 是“类库动态增强”的写入原语：加对象（family）、加关系（l_relation）、加函数（ex_func）、加内存（my_mem）、加规则（l_tag_rule），批量世界由 `add_objects` 生成链完成。`name`/`where`/`uuid`/`id` 是四层身份，`locate*` + `locate_at_time` 把身份与 `Otime`/`Ocoord` 组合成时空定位。

## 2. 新增/修复（本轮）

### 2.1 统一 add/remove（`src/object/object.cpp:329-560`）

- `add(Object*)`（返回 this，链式）、`add(Object*, Orelation*)`、`add(fun_name, MyFunc[, alias[, order]])`、`addMe`/`add_relation`/`add_ex_func`/`add_memory`/`add_tag_rule`/`add_global_objects`。
- `remove(Object*)`、对称 `removeMe`、`clear_family`、`remove_exist_family`、`remove_ex_func`、`find_ex_func`、`ex_func_count`。
- `add_ex_func`：同名同 alias 幂等替换；保存 alias 与 order；`execute` 按 order 降序稳定执行全部匹配（返回最后结果）；`priority` 继续作运行计数。
- 默认 `objec_func`（历史拼写）增加 `object_func` 别名；`runcmd` 保留。

### 2.2 时空定位（`:1050-1235`）

- `locate_by_name/alias/uuid/id/where`、`locate(key)`（优先级 uuid→name→alias→id→where：`0x...`/`where=0x...`/`where:0x...`/`@0x...`）、`locate_at_time(key, when)`；
- DFS family + visited 防环 + 深度 128；`where` 匹配虚 `where()`（支持代理）；`where_text()` 输出 name/alias/id/uuid/where/self/coord/time；
- `Otime` 自有 `tm_*_buf`（`localtime_r`/`localtime_s`）、`set_time_window`、`touch_time`、`in_time`；`load_row` 刷新 tm；字段 `locate` 改名 `locate_value` 以免与方法冲突。

### 2.3 缺陷修复

| 缺陷 | 状态 | 测试 |
| --- | --- | --- |
| `dispatch_cmd` 子命中恒返 -1 | fixed | `dispatch child` |
| `removeMe` 不对称（exist_family 残留） | fixed | `removeMe reverse cleanup` |
| `dispatch_runme`/`dispatch_cmd` 环/深无保护 | fixed | `runme cycle`、`dispatch cycle` |
| `Otime` 三指针同指 localtime 静态体 | fixed | `identity Otime owned tm` |
| `get_action` 自增 action_table 指针 | fixed | `action table pointer stable` |
| `sort_family` 不排序 | fixed + `sort_family_by` | `sort_family_by name order` |
| `set_time`/`is_path`/`is_identifier`/`is_definable` 空指针 | fixed | `identity null guards`、`time set_time null` |
| `object_id` 非原子 | fixed（atomic） | `identity id`（并发压测未做） |
| `load_row` 不刷 tm | fixed | `factory load_row payload` |
| `is_action` and_/or_/not_/bit_* 语义 | open（仓库只用 equal/bit_and/none） | — |
| 析构反拆、复制控制、容器锁 | open | — |

## 3. 门禁与证据

```bash
python3 ai/object-class/validation/check.py           # OBJECT_CORE pass=134 fail=0
python3 ai/object-class/validation/check.py --asan    # ASan/UBSan
python3 ai/object-class/validation/check.py --debug   # _GLIBCXX_DEBUG
python3 ai/object-class/tools/object_matrix.py --check
python3 ai/object-expression/validation/check.py      # EXPR 25/0
python3 ai/libc-class/validation/libc_check.py        # 7 wrapper packages + libc (object.h included)
python3 ai/tree-class/validation/smoke.py
python3 ai/file-class/validation/file_tree_check.py
```

- 测试 134 断言 / 24 能力 / 10 修复 / 7 限制；`object.cpp` 单独 `-Werror` 零告警；ASan/debug 结果见 `doc/object-class/04-validation.md` 与 PROGRESS。
- 桩边界：`stub/global/g_code.i` + 确定性 uuid；shadow 排除 `debug`/`uuid`。

## 4. 限制（不可忽略）

1. family/exist_family 只存引用，不拥有生命周期；析构不反拆；用 `clear_family()`/`remove_exist_family()` 显式拆除。
2. 容器非线程安全；`object_id` 已原子，但 family/ex_func/action 无锁。
3. `is_action` 的 `and_/or_/not_/bit_or/bit_not/not_and/not_or` 保持历史语义。
4. `Otime` 增加 3×`struct tm`；`Object` 未禁拷贝。
5. `locate` 共享 alias/同名 name 返回 DFS 首个；uuid 最可靠；空间坐标未做范围查询。
6. `runme` 40+ strcmp、family O(n)；`where` 指针不跨进程。
7. Windows `localtime_s` 分支仅语法审查，未实机。

## 5. 经验

- 先列“历史结论 vs 当前代码”对照表，能迅速发现文档过期与真实缺陷（如文档称 addMe 不去重但代码已去重；removeMe/dispatch/sort 确实未修）。
- 家族是图不是树：任何递归（dispatch/locate/relation_source）都必须 visited+深度；本轮统一为 128。
- 身份要分层设计：name/alias 是称呼（可重复）、id 是进程序号、uuid 是跨进程存在、where 是空间指针；定位器必须明确优先级与歧义策略。
- 动态函数库要同时提供“写入/替换/删除/查询/排序/运行计数”，否则只能追加无法治理；`order` 与运行计数 `priority` 分离避免调度被调用次数污染。
- 给核心类做 Linux 真源码门禁是可行的：只需替换 `global/g_code.i` + uuid 两个边界，即可编译真实 `object.cpp` 并覆盖 134 断言。
