# 超级 libc 10 轮战役进度（2027-01-01 起）

目标：把 `src/libc` 建成 iwant 风格的超级 libc 类库，并实现解释级 libc（符号扫描/表达式/脚本 VM/安全策略）；同时审计优化其他包共享；全门禁验证后逐轮提交推送。

| 轮 | 主题 | 状态 |
| --- | --- | --- |
| R1 | 学习与基线：libc++/glibc 学习、wrapper 审计、Linux 门禁、`Cabs`/math 装载修复、架构文档 | done |
| R2 | 值/签名/注册表核心 + `Cexpr_value` 共享扩展 | done |
| R3 | 资源句柄 + 生成 thunk/矩阵 + 核心覆盖 | pending |
| R4 | printf/scanf 引擎与差分 | pending |
| R5 | stdio/内存资源操作与安全策略 | pending |
| R6 | 解释级 I：扫描器/表达式/脚本 VM/预算 | pending |
| R7 | 解释级 II + CLI + 其他包优化共享 + 文档数据 | pending |
| R8 | fuzz/ASan/debug/bench 与修复 | pending |
| R9 | 文档/KB/矩阵/全仓库门禁/审计报告 | pending |
| R10 | 最终复跑、提交推送、远端核对、目标关闭 | pending |

## R1（done）
- 学习：`notes/00-study-lessons.md`（libc++/glibc 设计、ABI/hardening/对象模型/边界语义、iwant 映射、10 轮计划）；`doc/libc-class/01-super-libc-architecture.md` 初稿。
- 审计：343 个 static `_c` 方法 / 281 条目 / 270 可调用条目（269 别名）/ 339 个不同 C 名；11 非可调用；`abs` 唯一重名；math 60 可调用 + 7 非可调用；发现并修复 `Cabs` 浮点截断（`abs(-2.5)==2.0`）。
- 修复/共享：`src/math/abs.cpp` 用 `std::fabs`；`Cmath::add_global_objects` + `global/g_code_func.i` 接入 math loader（64 对象，幂等）；`Cmath` 探针 `CMATH_LOADER pass=1`；Linux 门禁 `libc_check.py` 建立。
- 指标：`src/libc` 5 样本基线 6/6；coverage 数据校正（math 60 callable 等）；R1 提交 `Fix math abs overloads and add libc study baseline`。

## R2（done）
- 核心：`libc_registry.h/.cpp` 重写为标签值（+bool/handle）+ `LibcSignature/Param`（header/package/category/flags/ret_type/params/variadic/thunk）+ `LibcResult.outputs` + `LibcContext`；`ClibcRegistry` 重载评分、find/find_all/invoke、describe/list（文本+JSON）、signature_text；`ClibcHandles`（FILE*/内存/外部/释放/防复用/析构清理）；`Clibc` 表达式双向转换；`libc_native.cpp` sample/errno/flags；`libc_auto.cpp` 预留生成入口。
- 共享：`Cexpr_value` 增加 uint/bytes/handle、`typeName()`；`Cexpr_result` 增加 `outputs`；`Clibc` 转换与表达式测试。
- 验证：`LIBC_SUITE pass=73 fail=0`（值/句柄/注册表/重载/errno/describe/list/表达式/wrapper 修复）+ `CMATH_LOADER 1/0`；旧 harness 6/6。
- 指标：`src/libc` 5 文件 → 9 文件（core）；R2 提交 `Add typed libc registry values and resource handles`。
