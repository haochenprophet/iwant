# Object class — 进度

## object-R1（2026-01-02）
- 学习：逐行核对 object.h/.cpp（约 600/2200 行）、object_expr、uuid/data/relation/ex_func/global；形成 `notes/00-object-study.md`、`doc/object-class/01-object-library.md`。
- 增强：
  - 统一 `add` 家族：`add(Object*)`（链式）、`add(Object*,Orelation*)`、`add(fun_name,MyFunc[,alias[,order]])`、`remove(Object*)`、`clear_family`、`remove_ex_func`/`find_ex_func`/`ex_func_count`；`add_ex_func` alias/order/幂等替换；`execute` 按 order 降序稳定执行；`objec_func` 兼容 + `object_func` 正确别名。
  - 时空定位：`locate_by_name/alias/uuid/id/where`、`locate(key)`（uuid→name→alias→id→where）、`locate_at_time`、`where_text`、`in_time`、`set_time_window`、`touch_time`；`Otime` 自有 tm 缓冲（修 localtime 别名）；字段 `locate`→`locate_value`。
  - 缺陷修复：`removeMe` 对称、`dispatch_runme`/`dispatch_cmd` visited+深度 128、`dispatch_cmd` 子命中返回 0、`sort_family` 真排序 + `sort_family_by`、`get_action` 不再移动表指针、`set_time`/`is_path`/`is_identifier`/`is_definable` 空指针、`object_id` 原子、`load_row` 刷新 tm。
- 门禁：`OBJECT_CORE pass=134 fail=0`（normal/`--asan`/`--debug`）；`object.cpp` 单独 `-Werror` 零告警；`object_matrix` 校验 24/129/134/10/7；共享回归：`EXPR pass=25 fail=0`、libc normal PASS（7 包 392 方法 + suite/format/fuzz/CLI/bench）、tree smoke PASS、file tree 225/0。
- 文档：`doc/object-class/{README,01,02,04}.md`；`ai/kb/49-object-dynamic-extension.md`；AGENTS/KB 索引/历史基线注记；全库计数/快照同步。
- 限制：family 生命周期、容器无锁、`is_action` 逻辑关系、Otime 体积、未禁拷贝、坐标范围查询、Windows 实机未测。
- 提交：见 git log（`Add object dynamic extension and space-time locator` 等）。
