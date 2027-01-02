# 超级 libc 10 轮战役进度（2027-01-01 起）

目标：把 `src/libc` 建成 iwant 风格的超级 libc 类库，并实现解释级 libc（符号扫描/表达式/脚本 VM/安全策略）；同时审计优化其他包共享；全门禁验证后逐轮提交推送。

| 轮 | 主题 | 状态 |
| --- | --- | --- |
| R1 | 学习与基线：libc++/glibc 学习、wrapper 审计、Linux 门禁、`Cabs`/math 装载修复、架构文档 | done |
| R2 | 值/签名/注册表核心 + `Cexpr_value` 共享扩展 | done |
| R3 | 资源句柄 + 生成 thunk/矩阵 + 核心覆盖 | done |
| R4 | printf/scanf 引擎与差分 | done |
| R5 | stdio/内存资源操作与安全策略 | done |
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

## R3（done）
- 生成器 `tools/gen_libc_registry.py` + `gen_libc_report.py`：348 方法 catalog（全部可链接）、172 auto thunk、35 native 签名（34 方法，strtol 族重载）、142 descriptor；`libc_auto.cpp` + `libc_matrix.json` + `doc/04`；覆盖 207 可调用签名。
- 新 native：`memset/memmove/memcmp/memchr/strcpy/strncpy/strcat/strncat/strchr/strrchr/strstr/strpbrk/strerror`；`strtol/strtoul/strtoll/strtoull/strtod/strtof/strtold`（endptr→outputs[0]）；`malloc/calloc/realloc/free`（内存句柄）、`fopen/fclose`（FILE 句柄）；`ClibcHandles` remove/replace_memory；errno 在 C 调用后立即捕获（`err_captured`）。
- 其他包 P0/P1 修复（W1–W6/W9/W10/W13/W14）：6 个 math 类 18 个缺 `C::` 定义、`nanl` 返回类型、fpclassify/signbit 重载、math 头自足 + sha typedef + sum 去 file 依赖、`getdelim/getline` 内存安全、`gets` 安全有界/失败、`g_abs/g_exit` 重名、表达式 hex 解析、coercion 一致性、wrapper 测试 main/头路径、coverage 计数；math loader 与 Cmath/Ccmath 64 对象幂等。
- 验证：`LIBC_SUITE pass=175 fail=0`（normal / ASan+UBSan / `_GLIBCXX_DEBUG` 三模式均通过；7 包全量编译链接）；生成器 `--check` 纳入 `libc_check.py`；`doc/04` 生成；`doc/06` 台账；`object-expression` 独立门禁 `EXPR 25/0`。
- 提交：`Generate libc wrapper registry and fix wrapper defects`（R3）；R4 printf/scanf。

## R4（done）
- `ClibcFormat`（`libc_format.h/.cpp`）：完整 flags/宽度/精度/`*`/位置 `N$`/长度 `hh h l ll j z t L`/转换 `d i u o x X f F e E g G a A c s p %`；整数范围检查/无符号取模；`%n` 默认拒绝、允许时仅记录计数；`max_output`/`max_field` 预算；无静默截断；`printf` 改引擎并检查 `fwrite` 结果；`sprintf/snprintf/asprintf/format` 适配返回字符串。
- `ClibcScan`（`libc_scan.h/.cpp`）：空白/字面量/`%%`/`%*` 抑制/宽度/长度/`d i u o x X f e E g G a A c s [...] n p`；类型化 `values` + `%n` counts + `eof`/`matched`/`consumed`；默认宽度与上限；范围检查；单步原生 sscanf 保持 base/浮点规则。
- 测试：`libc_suite` 180/0；`libc_format_test` 54/0；修复 ASan EINVAL endptr 越界（范围校验）与 errno 捕获（`err_captured`）；生成器 catalog 更新为 350 签名 / 211 bound（native 39）。
- 提交：`Add typed libc printf and scanf engines`（R4）；R5 stdio/resources。

## R5（done）
- FILE 句柄：`fopen/fclose/fgetc/fputc/ungetc/fgets/fputs/fread`（3 重载）/`fwrite`（2 重载）/`fflush/fseek/ftell/rewind/feof/ferror/clearerr/fileno/fprintf/tmpfile`；无效句柄 EBADF；`fgets` EOF 返回 void；`fread` 64MiB 上限；`fprintf` 走格式引擎并校验短写。
- 内存句柄重载：`memcpy/memmove/memset`（handle dest + bytes/string/handle src）、`memcmp`、`memchr`、`strlen(handle)`；范围/无效句柄检查。
- 路径/环境/时间：`remove/rename`（fs_write 标记）、`getenv`、`time`、`ctime`、`strftime`（缓冲自适应，防截断）。
- Catalog：native 74 签名、手动方法 60、auto 172、descriptor 116、registry 362、可调用 246；`doc/04` 重新生成。
- 测试：`libc_suite` 扩展（FILE/内存句柄/时间/环境/错误/句柄清理）；`libc_format_test` 54/0 保留；normal/ASan/debug 结果见最终提交说明。
- 提交：`Add file handle IO and memory handle libc bindings`（R5）；R6 解释级。

## R6（done）
- `libc_policy.h/.cpp`：能力位策略；安全默认拒绝 fs-read/fs-write/process/env/unsafe；名称开关/all/default；`fopen` 写模式模式检查。
- `libc_scanner.h/.cpp`：`code`/`raw`/`strings` 三模式；整词边界；trie 最长匹配；`call`/`callable`/headers/packages；require_call/include_descriptors/max_matches；text/JSON。
- `libc_interp.h/.cpp`：直线脚本（分号/换行；括号与块注释内换行不切分）、`let`/赋值/`print`/表达式；C 风格表达式（+-*/%、比较、&&/||/!、字符串/bytes 拼接、整数溢出与除零检查）；嵌套调用；内建 `bytes/bytes_hex/hex/len/type/int/uint/real/str/bool`；策略强制执行；预算（steps/depth/output/variables/value_bytes）；`line:col` 错误与 trace；`printf` 输出捕获；`fread(stream,count)` 便捷重载。
- 测试：`libc_suite` 330/0（R6 策略/扫描/解释器/错误/预算/文件往返/句柄清理）；`libc_format_test` 54/0；normal/ASan/debug 见提交。
- Catalog：native 75 签名、registry 363、可调用 247；`doc/03` 新文档。
- 提交：`Add libc policy scanner and script interpreter`（R6）；R7 CLI。

## R7（done）
- CLI：`libc_action.h/.i`（9 动作/12 词 + 锚点，`LIBC_ACTION_COUNT` 由表长度计算）；`libc_cli.cpp` 实现 `Clibc::deal_cmd`：help/list/describe/resolve/call/exec/scan/check/policy；类型化参数、`--json`、策略开关、退出码 0/1/2；`LIBC_CLI_TEST=1` 独立可执行；`cli_smoke.py` 45 断言。
- math：22 个仅 double 类补 44 个 f/l 方法（`acosf/acosl` 等）；catalog 392 方法（全可链接）、212 auto、60 manual、120 descriptor、75 native、407 签名、287 可调用。
- 构建：`src/libc/Makefile`、`src/wchar/Makefile`；`libc_check.py` 增加 CLI 构建与 smoke；`build.ps1`/`object-expression` 源列表同步。
- 解释器：`ClibcInterpResult.print_output` 分离 print 输出，避免 CLI 与 `printf` stdout 重复；CLI uint 文本不带 `u` 后缀。
- 文档：`05-cli-and-tooling.md`；`02/06/README/04/libc_coverage` 同步；Makefile 54→56、catalog 计数更新。
- 验证：suite R7 math 20 断言（总数见输出）；`LIBC_FORMAT_SCAN 54/0`；`LIBC_CLI 45/0`；normal/ASan/debug 计划见 R7 提交说明。
- 提交：`Add libc CLI action table and math f/l wrappers`（R7）；R8 加固/性能。

## R8（done）
- 差分 fuzz：`libc_fuzz_test.cpp`（2500 format + 1200 scan；`LIBC_FUZZ pass=3700 fail=0`）；normal/ASan/debug 三种构建均跑。
- CLI fuzz：`fuzz_check.py`（随机算术脚本对照 Python、随机 scan/check JSON、畸形脚本、策略默认拒绝、allow-env、随机 call/resolve）；`LIBC_FUZZ_CLI pass/0`。
- 微基准：`libc bench [--iters N] [--json]`（find/invoke/format/scan/interp；校验和 iters*2996；ops/s 见运行输出）；`bench.py` 校验；CLI action 表 13 行（469 action rows）。
- 门禁：`libc_check.py` normal 串起 suite/format/fuzz/CLI/cli_smoke/fuzz_check/bench；`--asan`/`--debug` 跑 suite/format/fuzz。
- 文档：`05` 增补 bench/fuzz；`06` R8；`ai/kb/48-super-libc.md`；`AGENTS`/`ai/kb/README` 增补 libc 行与门禁；R9 收尾。
- 提交：`Add libc fuzz tests benchmarks and integration`（R8）；R9 文档/全门禁。

## R9（done）
- 文档/报告：新增 `doc/libc-class/07-final-report.md`；`01/02/05/06/README`、`ai/kb/48-super-libc.md`、`AGENTS`/`ai/kb/README`、`ai/libc-class/README` 最终同步；全库计数 103 包 / 7412 文件 / 274,763 行 / 469 action rows / 261 文档；VS 7667/7510；Makefile 56。
- 修复：差分 fuzz 测试 `random_string` alphabet 越界（ASan 发现；修复后 ASan fuzz 3700/0）；`libc_action.i` 按仓库风格补 `//end:0 is the table end anchor`、全零锚点与表长度 `LIBC_ACTION_COUNT`（`action_table_style` 16 表 0 error/0 warning）；fuzz_check 采用 C 取模语义并修正策略错误匹配。
- R8 ASan 结果：suite 345/0、format 54/0 通过，fuzz 因测试自身越界失败；修复后 ASan fuzz 3700/0。R8 debug：suite 345/0、format 54/0、fuzz 3700/0 全通过。
- 门禁：`object-expression` EXPR 25/0；tree actions/cli/demo/payload/generic/robustness/hardening/examples、file check 见 R9/R10 输出；静态门禁 codebase/VS/tree_matrix/objective/portability/keyword/file_action/kb/command/hygiene。
- 提交：`Update super-libc docs and validation follow-ups`（R9）；R10 最终复跑/推送。

## R10（done）
- 最终复核（2026-01-01 会话尾）：
  - ASan 组件复跑：suite 345/0、format 54/0、fuzz 3700/0（修复 fuzz 测试越界后）；debug 345/54/3700。
  - CLI 最终重建：`LIBC_CLI 45/0`、`LIBC_FUZZ_CLI 272/0`、`LIBC_BENCH PASS`（checksum 14,980,000）。
  - 回归：EXPR 25/0；tree smoke/bench PASS、actions_check ok、cli_smoke PASS、demo/payload/generic/robustness/hardening/examples PASS；file tree 225/0、legacy 63/0；codebase/VS/tree_matrix/objective/portability/keyword/file_action/action_style/kb/command/hygiene 静态门禁通过。
- 推送：R1–R7 已在 origin/master（45366c61）；R8–R10 本地提交（724edd05、03d59d66、R10 本提交）；R8 起 3 次推送失败（GnuTLS/超时/GnuTLS），按仓库规则停止重试并报告。
- 文档：`07-final-report.md`、本 PROGRESS 与 KB48 最终状态同步；无未提交/未跟踪交付物。

---

## R11（2026-01-02）函数名关联与运行时 API + 查找优化

**任务**：继续优化一轮 libc；提出并落地“除 class name 外，用 function name 关联 CLI/解释器脚本，让外部脚本或 CLI 字串调用编译期运行时的内部 lib 或函数（类似 Python/PHP API）”；启动 5 轮思考，完善思维库，提交与推算。

- 设计/思考：`ai/libc-class/thinking/00-five-round-thinking.md`（五轮：建模→架构→安全/边界→实现/测量→复盘/思维库/推算）；`doc/libc-class/08-function-name-runtime-api.md`；`ai/kb/50-function-name-runtime-api.md`。
- 新增 `src/libc/libc_function.h/.cpp`：`ClibcFunctionHub`（global/import/attach/add/add_raw/bind_object/list/all/has/import；`ClibcRuntimeAdapter` + ex_func/action 适配器）；`src/libc/libc_runtime.cpp`：6 builtins（`libc_version/libc_echo/libc_add/libc_upper/libc_functions/libc_call`）+ `LIBC_REGISTER_FUNCTION`/`LIBC_REGISTER_VARIADIC_FUNCTION`。
- `Clibc`：`functions_` 成员 + `functions()`；构造 `import(global())+attach(&registry)`；`LibcContext` 增加 `registry/user`；`LibcSignature` 末尾 `user`（生成器/native/测试初始化同步）。
- CLI：action `functions [--json]`；action 未命中时按函数名直呼（`libc abs --int -7`、`libc libc_add --int 2 --int 3`）；`call/describe/resolve/list runtime/exec` 自动覆盖运行时函数；未知命令消息改 `unknown libc command or function`（仍 rc2）。
- 脚本：运行时函数与 libc 同构；`libc_call("name", ...)` 动态按名调用（危险 flags 拒绝 EPERM，递归 ≤16 EOVERFLOW）；`libc_functions()` 反射；`bind_object` 函数默认 `io|unsafe`，脚本需 `--allow-unsafe`。
- Object 桥：`bind_object(obj, prefix="")` 默认 `<alias>_`，ex_func（0/1 字符串）与 action 表（argv=class/action/args）暴露为函数；扩展 `ai/cstdio-class/validation/stub/object/object.h`/`stub_impl.cpp` 以镜像 `MyFunc/Cmyfunc/ex_func/action_table`（libc 门禁仍用最小 Object stub）。
- 性能：`ClibcRegistry` alias 哈希索引（find/find_all）；`ClibcHandles` 二分查找；bench 增 `handle_lookup_ops_per_sec`（checksum 2997）。
- 门禁：`LIBC_SUITE pass=382 fail=0`（R10 334 + R11 48）；format/scan 54；fuzz 3700；CLI smoke/fuzz/bench 见 `04/08` 与门禁日志；`--asan`/`--debug` 全绿；object-expression 25/0。
- 实测性能（`bench --iters 5000`，Linux x64 容器）：find **13,496,078 ops/s**（R8 ~263k → ~51×）、invoke **3,254,115**（R8 ~266k → ~12×）、format 396k、scan 413k、interp 107k、handle_lookup **44,089,767**（新增，256 活跃句柄）；checksum=14,985,000（5000×2997）；`LIBC_BENCH PASS`。
- 全量结果：`LIBC_SUITE 382/0`、`LIBC_FORMAT_SCAN 54/0`、`LIBC_FUZZ 3700/0`、`LIBC_CLI 61/0`、`LIBC_FUZZ_CLI 287/0`、`LIBC_BENCH PASS`；`--asan`：`LIBC_SUITE 382/0`、`LIBC_FORMAT_SCAN 54/0`、`LIBC_FUZZ 3700/0`、`libc validation: PASS`；`--debug`：`LIBC_SUITE 382/0`、`LIBC_FORMAT_SCAN 54/0`、`LIBC_FUZZ 3700/0`、`libc validation: PASS`；`object-expression`：`EXPR pass=25 fail=0` / PASS。
- 限制/推算：见 `08` §7 与思考轮 5；R12 候选：常驻 JSON-RPC/stdio 服务、更多包 bind_object 示例、并发注册锁、dlopen ABI、Windows 实机。
