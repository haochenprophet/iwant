# 04 超级 libc 覆盖矩阵（WIP，R3 生成）

> 生成器：`ai/libc-class/tools/gen_libc_registry.py` + `gen_libc_report.py`；数据：[`data/libc_matrix.json`](data/libc_matrix.json) 与 [`ai/libc-class/libc_matrix.json`](../../ai/libc-class/libc_matrix.json)。
> 口径：7 个 wrapper 包的全部 `static *_c` 方法逐方法统计；一个方法可对应一个 C 名/别名（math 的 f/l 方法名单独成别名）。

## 1. 总计

| 指标 | 数值 |
| --- | ---: |
| wrapper 方法数 | 392 |
| 可链接（有 `C<Class>::<name>_c` 定义） | 392 |
| 自动绑定 thunk（生成） | 212 |
| 手写 native 方法登记 | 60（native 签名 75；strtol 族/abs 含重载） |
| 仅描述（descriptor, thunk=nullptr） | 120 |
| 可调用签名（auto + native） | **287**（212 auto + 75 native） |
| 唯一重名 | `abs`（cstdlib int + math real；native 处理） |

目标（R3–R8）：≥200 可调用签名、348/348 方法可 `describe`、全部 f/l 方法名可按别名解析（已实现：auto 中包含 math f/l 变体）。R4 新增 `printf` 引擎与 `sprintf/snprintf/asprintf/format` 适配绑定；R7 补全 math f/l 并加 CLI；R8 加 fuzz/bench。

## 2. 按包

| 包 | 方法 | 自动 | 手写 | 仅描述 | 说明 |
| --- | ---: | ---: | ---: | ---: | --- |
| cstdio | 89 | 0 | 25 | 64 | stdio 流/格式化/句柄；R5 接入核心子集，其余描述待 native |
| cstdlib | 38 | 9 | 13 | 16 | malloc/calloc/realloc/free、strtol 族 native；qsort/bsearch/div/exit 等留描述/策略 |
| ctime | 10 | 2 | 3 | 5 | clock/difftime auto；time/strftime/gmtime 等指针/结构体留 native R5 |
| ctype | 32 | 32 | 0 | 0 | 窄/宽分类与转换全 auto（含 wctype/wctrans/tow*） |
| string | 22 | 5 | 15 | 2 | 纯比较/长度 auto；拷贝与查找 native；strtok/strxfrm 等留描述 |
| wchar | 20 | 0 | 0 | 20 | 宽字符串/IO 暂为描述；R5+ 评估 UTF-8/wide 适配 |
| math | 181 | 164 | 4 | 13 | 全部标量方法 auto（含 fpclassify/signbit 取宽重载、f/l 别名）；out-param 与 abs 手写/描述 |

## 3. 自动绑定规则

- 参数仅允许标量（int/uint/long/long long/size_t/double/float/long double/wint_t/wctype_t/wctrans_t/time_t/clock_t）与 `const char*`；返回值仅允许标量或 `void`；排除变参、指针出参、结构体、回调、FILE*。
- 同类型空间重载去重：`float/double/long double` 都映射 `libc_real`，`fpclassify/signbit` 仅保留 `long double` 重载（宽化安全），窄重载降为描述；`abs` 由 native 处理。
- `NO_AUTO`（进程/退出/环境/危险 I/O/不安全函数）永不自动绑定；必须 native + 策略或保持描述。
- 链接性检查允许 `C:: method` 空白；R3 修复 6 个缺 `C::` 的 math 文件后 linkable=348/348。

## 4. 仅描述（descriptor）原因分布

| 原因 | 数量 |
| --- | ---: |
| pointer/struct/callback parameter | 72 |
| no-auto | 28 |
| variadic | 10 |
| pointer/struct return | 6 |
| duplicate (narrower width) | 4 |

## 5. 主要手写签名（R3）

- 字符串/内存：`strlen`、`memcpy`、`memmove`、`memset`、`memcmp`、`memchr`、`strcpy`、`strncpy`、`strcat`、`strncat`、`strchr`、`strrchr`、`strstr`、`strpbrk`、`strerror`。
- 转换：`strtol/strtoul/strtoll/strtoull/strtod/strtof/strtold`（endptr→`outputs[0]`；strtol 族带 base 重载）。
- 资源：`malloc/calloc/realloc/free`（内存句柄）、`fopen/fclose`（FILE 句柄）；`ClibcHandles` 防复用/析构清理。
- 样例保留：`printf`（R4 已替换为 `ClibcFormat` 引擎）、`sprintf/snprintf/asprintf/format`（适配返回字符串）、`abs` int/real。

## 6. 未覆盖/后续

- R4：`ClibcFormat` 完整 printf（`*`/位置/长度/`%a`/`%n` 策略/预算/截断）与 `ClibcScan`（sscanf 核心 + 差分）已实现；`printf/sprintf/snprintf/asprintf/format` 已接引擎。
- R5：FILE 读取/写入/定位/行 I/O、内存句柄 `memcpy` 重载、`remove/rename`、`getenv`、time 格式化。
- R5+：wchar 宽字符适配、qsort/bsearch 回调、div/struct 返回、locale/环境/进程策略。
- 全部 descriptor 保持 `describe/list` 可自省；`find` 不会解析到未绑定签名。
