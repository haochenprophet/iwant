# object-class — iwant Object 类库

> 主题：`Object` 是 iwant 的“类库的类库”。任何类 `public Object` 即获得身份、时空、家族、动态函数库、动作/命令/分派协议；通过 `add` 家族把其他类与 func 动态挂入类库；`name` / `where` / `uuid` 在时空内定位对象。
> 本轮（object-R1，2026-01-02）完成学习、审计、增强与 Linux 真源码门禁；实现见 `src/object/object.h`、`src/object/object.cpp`；工作区见 [`ai/object-class/`](../../ai/object-class/README.md)。

## 文档地图

| 文件 | 内容 |
| --- | --- |
| [`01-object-library.md`](01-object-library.md) | Object 类库学习与架构：四重身份、add 原语、family/relation/ex_func、dispatch/action、时空字段、生成链 add_objects、历史缺陷与现状 |
| [`02-object-add-and-space-time.md`](02-object-add-and-space-time.md) | 本轮增强 API 参考：统一 add/remove、函数库 alias/order/remove/find、`.where`/name/uuid/id 定位、时间窗定位、环保护分派、排序、修复清单、测试与限制 |
| [`04-validation.md`](04-validation.md) | 门禁与证据：`object_core_test` 134 断言、ASan/debug、共享回归（libc/expr/tree/file） |

## 快速验证

```bash
python3 ai/object-class/validation/check.py           # 真实 object.cpp + stubs；OBJECT_CORE pass=134
python3 ai/object-class/validation/check.py --asan    # ASan/UBSan
python3 ai/object-class/validation/check.py --debug   # _GLIBCXX_DEBUG
python3 ai/object-class/tools/object_matrix.py --check
python3 ai/object-expression/validation/check.py      # 共享表达式层
```

## 当前状态（object-R1）

- 身份：`id`（原子序号）、`name`（个体名）、`alias`（角色名）、`uuid`（跨进程存在）、`where()`（空间身份，可代理）、`where_text()`（一行时空定位）。
- 动态增强：`add(Object*)`、`add(Object*,Orelation*)`、`add(fun_name,MyFunc[,alias[,order]])`、`addMe`、`add_relation`、`add_ex_func`、`add_memory`、`add_tag_rule`、`add_global_objects`。
- 拆除：`remove(Object*)`、`removeMe`（R1 对称修复）、`clear_family`、`remove_exist_family`、`remove_ex_func`。
- 定位：`locate_by_name/alias/uuid/id/where`、`locate(key)`（uuid→name→alias→id→where）、`locate_at_time(key,when)`、`in_time`、`set_time_window`、`touch_time`。
- 分派：`dispatch_runme`/`dispatch_cmd` visited+depth(128) 保护；`dispatch_cmd` 子命中返回 0；`get_action` 不再移动表指针；`sort_family` 真排序 + `sort_family_by`。
- 门禁：`OBJECT_CORE pass=134 fail=0`；ASan/UBSan、`_GLIBCXX_DEBUG`、`object.cpp` 单独 `-Werror` 零告警；共享回归见 [`04-validation.md`](04-validation.md)。

## 已知限制

- family/exist_family 是裸引用，不拥有生命周期；析构不自动反向拆除；请用 `clear_family()` / `remove_exist_family()`。
- 容器非线程安全；`object_id` 已原子。
- `is_action` 的 `and_/or_/not_/bit_or/bit_not` 沿历史语义，仓库只用 `equal`/`bit_and`/`none`。
- `Otime` 增加 3×`struct tm` 体积；`Object` 未禁拷贝（避免破坏现有编译）。
- 空间坐标（`Ocoord`/`Orange`）有记录与 `where_text` 输出，但 `locate` 未做坐标范围查询；跨进程定位靠 uuid。

## 历史基线

- [`ai/kb/16-object.md`](../../ai/kb/16-object.md)（Object 规格书）
- [`ai/kb/src-study/01-core-object-model.md`](../../ai/kb/src-study/01-core-object-model.md)（全库深读 Object 章）
- [`doc/file/file-class/14-object-universe-origin.md`](../file/file-class/14-object-universe-origin.md)（作者思维起点；部分“未做/缺陷”已在 object-R1 修复，见 02 状态表）
- [`ai/kb/49-object-dynamic-extension.md`](../../ai/kb/49-object-dynamic-extension.md)（本轮知识库浓缩）
