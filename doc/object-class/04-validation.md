# 04 Object 类库验证记录（object-R1）

> 门禁脚本：`ai/object-class/validation/check.py`；测试：`ai/object-class/validation/object_core_test.cpp`；矩阵：`ai/object-class/tools/object_matrix.py`。
> 桩边界：`stub/global/g_code.i`（替代拉全包头部的 `global/g_code.i`，仅提供 `add_objects` 与 `Ciwant`）+ `stub/uuid/uuid.h`（确定性 GUID，避免 libuuid 依赖）；真实源码为 `src/object/object.cpp`、`src/object/object_expr.cpp`、`src/data/data.cpp`；shadow include root 排除 `debug`（与 libc 门禁同因：`src/debug/debug.h` 会截获系统 `<debug/...>`）与 `uuid`（让 stub 生效）。

## 1. 本轮（object-R1）结果

| 项 | 命令 | 结果 |
| --- | --- | --- |
| 正常构建+运行 | `python3 ai/object-class/validation/check.py` | `OBJECT_CORE pass=134 fail=0`；`object.cpp strict warnings: ok` |
| ASan/UBSan | `check.py --asan` | `OBJECT_CORE pass=134 fail=0`；`object.cpp strict warnings: ok` |
| `_GLIBCXX_DEBUG` | `check.py --debug` | `OBJECT_CORE pass=134 fail=0`；`object.cpp strict warnings: ok` |
| Matrix | `python3 ai/object-class/tools/object_matrix.py --check` | `capabilities=24 test_refs=129 assertions=134 fixed=10 limits=7 errors=0` |
| 共享表达式层 | `python3 ai/object-expression/validation/check.py` | `EXPR pass=25 fail=0`；`object-expression validation: PASS` |
| libc 全包编译/链接 | `python3 ai/libc-class/validation/libc_check.py`（normal） | 7 wrapper 包（392 方法）+ libc；`LIBC_BENCH PASS`、`libc validation: PASS`（suite/format/fuzz/CLI 全绿） |
| tree/file 回归 | `ai/tree-class/validation/smoke.py`、`ai/file-class/validation/file_tree_check.py` | `tree validation: PASS`；`TREE_FILE_CHECK pass=225 fail=0` |

## 2. 断言分组

| 组 | 断言数（约） | 覆盖 |
| --- | ---: | --- |
| identity | 25 | id/name/alias/uuid/where/who/when、operator==、where_text、Otime tm、空指针/路径 |
| family add/remove | 20 | add/幂等/自引用、operator+/-、remove/removeMe 对称、remove_exist_family、clear_family、relation、add_global_objects |
| ex_func | 17 | 默认函数、正确/历史别名、add/alias/替换/order/同序稳定/运行计数、remove/find/count |
| locator | 24 | name/alias/uuid/id/where、深度、uuid 优先、环、代理 where、where=`/@/0x`、where_text |
| space-time | 17 | 默认/设置/非法窗、in_time、touch、set_time、cmp_time、locate_at_time（key/uuid/边界/移动/默认） |
| sort/action | 15 | sort_family id、sort_family_by、null、反向账本、get_action 指针稳定/null/关系/clear |
| dispatch/factory | 16 | dispatch child/root/missing/短参数/环/自环、runme 叶/家族/未命中/环、工厂/load_row/load_family/payload |
| 合计 | **134** | `OBJECT_CORE pass=134 fail=0` |

## 3. 复现

```bash
python3 ai/object-class/validation/check.py
python3 ai/object-class/validation/check.py --asan
python3 ai/object-class/validation/check.py --debug
python3 ai/object-class/tools/object_matrix.py --check
python3 ai/object-expression/validation/check.py
python3 ai/libc-class/validation/libc_check.py
python3 ai/tree-class/validation/smoke.py
python3 ai/file-class/validation/file_tree_check.py
python3 ai/tools/check_hygiene.py
python3 ai/tools/codebase_survey.py --check
python3 ai/tools/vs_project_sync.py --check
python3 ai/tree-class/tools/tree_matrix.py --check
python3 ai/tree-class/tools/objective_check.py
```

## 4. 残余风险

- 桩边界：未实机 Windows/`localtime_s` 分支（仅语法/代码审查）；未覆盖所有 3117 派生类，仅通过 libc（7 包 392 wrapper）、tree、file 等大包编译回归。
- 并发：`object_id` 已原子，但 family/ex_func 容器无锁；未做并发压测。
- 生命周期：析构不反拆；测试均显式拆除或栈对象顺序安全。
- 坐标范围查询未实现；`is_action` 逻辑关系语义未改。
