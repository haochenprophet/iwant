# 01 全库 64 位 / 32 位操作系统适配审计

> 日期：2026-12-21　范围：`src/` 全部源文件 + `src/**/Makefile` + `winIwant` 工程配置。
> 审计工具：`ai/tools/portability64_audit.py`（`--check` 门禁）；知识库摘要：`ai/kb/46-portability64.md`。
> 目标：Windows（LLP64）与 Linux（LP64）64 位下行为正确，并兼顾 Win32 / Linux i686 32 位源码兼容。

## 1. 结论

- 自动审计：`portability64: errors=0 warnings=1 status=pass`；唯一 warning 是 `CuriQuery::get`
  返回计数 `(int)values.size()`（API 返回 `int`，查询键值对数量受输入长度约束）。
- 正确性修复：文件大小/偏移（>2 GiB、>4 GiB）、`size_t`/`long` 格式、JSON 64 位整数、SQL `LIMIT`、
  数据库 `BIGINT` id、VLA/位宏、端口地址截断、`set_main_ret` 返回类型不一致等共 20+ 处。
- 平台配置：Linux 全部 54 个 Makefile 增加 `-D_FILE_OFFSET_BITS=64 -D_TIME_BITS=64`；
  `all_h_include.h` 改为 POSIX 可解析的 `/` include；VS 主工程 Win32/x64 配置与 x64 第三方库条件化。
- 验证边界：本机无 MSVC，Windows 结论来自源码推演 + 桩编译；Linux 侧用 g++ 做了 64 位和 32 位
  `-m32 -fsyntax-only` 实测；全库 Linux 可执行文件构建仍依赖 MySQL 客户端开发库与 x86 硬件 I/O 环境。

## 2. 平台模型与重点

| 目标 | `long` | 指针/`size_t` | 风险点 |
| --- | ---: | ---: | --- |
| Windows x64（LLP64） | 32 | 64 | `ftell`/`fseek`、`unsigned long` 格式、`long` 大小/偏移、`atoi/atol` |
| Linux x64（LP64） | 64 | 64 | 与 Win64 行为不一致的 `long`/`%ld`、32 位截断假设 |
| Windows x86（ILP32） | 32 | 32 | x64 库、`size_t` 溢出、缺少 LFS 等价宏 |
| Linux i686（ILP32） | 32 | 32 | 缺 `_FILE_OFFSET_BITS=64`/`_TIME_BITS=64` 时 `off_t`/`time_t` 只有 32 位 |

审计分三层：
1. 自动硬规则：`ai/tools/portability64_audit.py`（seek API、位宏、指针差、LFS 标志、聚合头、工程配置、
   payload/SQL 64 位整数、历史宽度告警）；
2. 人工逐包审查（IO/网络、code/algorithm/object、硬件/构建/剩余包三组独立复核）；
3. 编译器实测：64 位 g++、32 位 `-m32` 语法/目标文件检查、聚合头 `object.cpp` 编译。

## 3. 已修复的确认缺陷

### 3.1 文件大小 / 偏移（64 位核心）

| 位置 | 问题 | 修复 |
| --- | --- | --- |
| `src/file/fileAllot.cpp` `fsize` / `allot` | `fseek`/`ftell` 返回 32 位 `long`；Windows x64 与 32 位 Linux 上 >2 GiB 文件长度错误 | `_fseeki64`/`_ftelli64`（Windows）与 `fseeko`/`ftello`（POSIX）；检查 seek/tell 返回值与 `file_size+1` 溢出 |
| `src/file/file.cpp` `f_size` / `f_read` | `tellg()` 失败转成超大 `size_t`；`len+1` 溢出；32 位目标 >4 GiB 静默截断 | 检查 `streamoff<0`、`off>SIZE_MAX`、`len==SIZE_MAX`；`f_size` 错误返回 `(size_t)-1` |
| `src/file/file.cpp` `size` 动作 | `(int)f_size()` 在 2~4 GiB 变负导致退出失败，≥4 GiB 回绕 | 错误返回 -1；>INT_MAX 饱和到 `INT_MAX`，保留小文件 legacy 返回 |
| `src/file/file.cpp` `head`/`tail` | `range_amount.data.l` 与 `strtol` 在 Win64 把行数截为 32 位 | 改用 `.ull`/`strtoull` 并校验 `ERANGE`/`SIZE_MAX` |
| `src/file/fileMeta.cpp` `du`/`scan_du` | 32 位 `size_t` 累加 >4 GiB 目录回绕 | 累加器/API 改为 `unsigned long long`（`%llu`） |
| `src/memory/myMemory.cpp` `set_addr` | `(int)(end-start)` 把 64 位指针差截成 `int` | 改 `(size_t)(end-start)`；`set_addr(char*, size_t, int)` |
| `src/output/display.cpp` | `offset` 以 `unsigned long` 打印，Win64 >4 GiB 截断；十进制把无符号值按有符号打印 | `%08llX` + `unsigned long long`；十进制改 `%hhu/%hu/%u/%llu` |

### 3.2 数值解析 / 64 位整数

| 位置 | 问题 | 修复 |
| --- | --- | --- |
| `src/algorithm/insert.cpp` CLI | `atol(argv[5])` 截断偏移/行号、接受负数；`argc<6` 仍访问 `argv[6]`；指针参数可越界 | `strtoll`/`strtoull` + `endptr`/`ERANGE`；`argc<7`；行号 ≥1；`insert_offset` 必须在 `[source_start, source_end]`，offset 重载先校验再算指针 |
| `src/keywords/keyword_sql.cpp` `LIMIT` | `(int)strtol` 无校验：`4294967296` 变 0 行、`2147483648` 变负数当无限制；LP64/LLP64 行为不同 | `long long` + `strtoll` + `endptr`/`ERANGE`/负数拒绝；比较改用 64 位 |
| `src/object/object_json.h` / `object_payload.h` | `ACTION_T` 经 `double` 往返，>2^53 丢位（`UINT64_MAX`→0） | JSON 数字增加 `is_uint/u` 精确整数通道（`strtoull`），payload 与 `json_dump` 使用；`load_row` 行为保持 |
| `src/my_sql/my_sql.cpp` / `src/stock/stock_db.cpp` | 表 `id BIGINT`，但 `atoi`/`int count`/`%d` 在 >2^31 后错乱；`%.*s` 截断 LONGBLOB | `long long id`/`verify_count`、`strtoll`、`%lld`；输出改 `fwrite`/`fputs`（二进制安全，NULL 显式打印） |
| `src/object/object.cpp` `action_help` | 64 位 `ACTION_T` 以 `%d` 打印，高 32 位动作掩码截断 | `%llu` + `unsigned long long` |
| `src/bit/bits_def.h` | `BIT31` 有符号移位溢出；`BIT32..63` 移位位数 ≥ 宽度（UB/折叠） | `BIT31..BIT63` 统一 `1ULL<<n` |
| `src/code/code_actiongen.cpp` | `BIT` 解析用 `atoi`；生成枚举底层类型为 `int`，BIT32+ 编译失败；`static_assert` 截 32 位 | `strtol` + 0..63；`enum class ... : unsigned long long`；`(ACTION_T)` 64 位比较 |
| `src/code/code_vcs_pack.cpp` | pack index/lookup 的 `offset+header > size-trailer` 可溢出 | 先校验 pack 最小尺寸，再比较 `offset > limit` 与 `header > limit-offset` |
| `src/code/code.cpp` `--style`、`src/code/code_vcs_gitfmt.cpp` `--max-count` | 缺 `endptr`/`errno`/范围；`strtol`→`int` 在 LP64 与 LLP64 结果不同 | `strtol`/`strtoull` + 完整校验并拒绝非法值 |
| `src/http/http_message.cpp` `content_length` | `strtoll` 溢出（`ERANGE`）仍接受 `LLONG_MAX` | 加 `errno==ERANGE` 拒绝 |

### 3.3 指针、平台 ABI 与硬件地址

- `src/path/path_fs.cpp` `path_fs_filetime_unix`：先减后转有符号导致 1970 前时间下溢为未来时间；
  改有符号减/除，并在 `set_times`/`path.cpp` 统一校验 `0..253402300799` 与 `strtoll`。
- `src/hardware/io.cpp`：`hw_reg->address` 是 64 位 `long long`，却静默截成 `unsigned short` 端口；
  8 个读写入口增加 `0..0xFFFF` 校验，越界返回 -1。
- `src/data/data.cpp`：`unsigned int *` 类型 token 误写成 `unsigned short *`，导致类型识别错误；修正。
- `src/object/object.h`：`set_main_ret` 声明为 `void`，但 `src/path/path.cpp` 有 68 处
  `return this->set_main_ret(...)`，且各验证 stub 均返回 `int`。**这是阻断主工程编译的真实错误**；
  将真实 `Object::set_main_ret` 改为 `int`（返回 `ret`），与 path CLI 和全部 stub 一致。
- `src/object/object.cpp`/`object_expr.cpp` 等在真实 `object.h` 下重新编译验证通过（此前 stub 与真实头
  签名差异会掩盖该类问题）。

### 3.4 32 位与构建配置

- 54 个 `src/**/Makefile` 增加 `-D_FILE_OFFSET_BITS=64 -D_TIME_BITS=64`，使 32 位 glibc 下
  `off_t`/`stat::st_size`/`time_t` 为 64 位；32 位 Windows 走 `_fseeki64`/`_stat64`/Win32 64 位文件 API。
- `src/all/all_h_include.h`：3,069 条反斜杠 include 改 `/`，移除自包含；POSIX 编译器可直接编译
  `src/object/object.cpp`；Windows/MSVC 同样接受 `/`。
- `winIwant/winIwant/winIwant*.vcxproj`：
  - Win32 Debug/Release 修正为仓库相对 `..\..\src`、补 `_WIN32_WINNT=0x0601/WINVER/NOMINMAX`、
    x86 OpenSSL include、`MYSQL_LIB_SUPPORT=0`、`Ole32.lib`、Winsock/Mswsock/AdvApi32/User32；
  - x64 专用第三方库（`mysqlcppconn2-static`/`libmysql`/x64 OpenSSL）加
    `Condition="'$(Platform)'=='x64'"`，避免 Win32 链接 x64 库；
  - 新增 6 个关键字文件大小写冲突 `.obj` 的 `<ObjectFileName>`；`vs_project_sync` 重新同步 526 个新文件。
- `winIwant/file/file/file.vcxproj`：Win32 Debug/Release 补 `FILE_TEST=1`/`WINDOWS_OS=1`/include/`Ole32.lib`。
- **Win32 MySQL 边界**：仓库只有 x64 的 `libmysql.lib`/`libmysql.dll`/`mysqlcppconn2*`，没有 32 位客户端库；
  Win32 配置因此显式 `MYSQL_LIB_SUPPORT=0`（编译通过、MySQL 功能关闭），x64 保留完整 MySQL。
- **Linux 全库链接边界**：根 `src/Makefile` 是历史子集构建（缺核心包/主入口且依赖 `/usr/lib/mysql`），
  本机无 MySQL 开发库，无法做全库 Linux 链接；本次保证源码/聚合头/32 位语法和 LFS 标志正确，
  软件包级验证仍走 `ai/*/validation` 的 stub 构建。x86 硬件端口包需 x86 平台 `<sys/io.h>`。

## 4. 验证证据

```text
python ai/tools/portability64_audit.py --check
  check 64-bit seek: 0
  check 64-bit BIT macros: 0
  check pointer diff casts: 0
  check Linux LFS Makefiles: 54
  check aggregate header: 1
  check Win32/x64 project config: 0
  check payload/SQL 64-bit ints: 0
  check set_main_ret ABI: 1
  check legacy-width notes: 1
  WARN src/uri/uri_query.cpp:40: size() narrowed to int
  portability64: errors=0 warnings=1 status=pass
```

- `src/object/object.cpp`（含 `global/g_code.i` → `all_h_include.h` 全量 include）在 Linux 64 位真实头下
  `-fsyntax-only` 通过，`-m32 -fsyntax-only` 也通过。
- 288 个本轮改动/新增 `.cpp`（25 个已跟踪修改源 + 263 个新 keyword 类）在 Linux 64 位真实框架头下
  `-fsyntax-only` 全部通过；25 个已跟踪修改源另在 Linux 32 位
  （`-m32 -D_FILE_OFFSET_BITS=64 -D_TIME_BITS=64`）真实头下全部通过。
- 全部 `src/keywords/*.cpp`（662 个词条类 + 12 个引擎/核心文件）在真实 `object.h` 下逐个编译通过；
  `keyword_matrix --check` 通过。
- 工程门禁：`vs_project_sync=ok projects=3`（主工程 7,591 条目 / 7,434 `src/` 文件 / 112 filters；
  `file` 工程 720 条目 / 52 filters）。
- 符号/链接推演（上一轮 295 个新增 `.cpp`）：2,452 强符号、重复强符号 0；本轮复核了 Windows 桩与真实头差异，
  修正了 `set_main_ret` 这一类 stub 掩盖问题。

## 5. 已知边界

- 无 Windows/MSVC 实机：Win32/x64 结论为静态推演与桩编译，仍需在 Windows VS 选择 `Debug|x64` /
  `Release|x64`（或 Win32 无 MySQL 配置）实编确认。
- Win32 无 32 位 MySQL C 客户端库；如要 Win32 + MySQL，需补 x86 `libmysql.lib`/`dll` 并移除
  `MYSQL_LIB_SUPPORT=0`。
- `winIwant/file/file.sln` 仍是 `Cfile` 独立依赖快照；其源列表未包含 HTTP/FTP/SMTP 的 worker 实现，
  不能作为全库工程使用。
- 历史 `include/` 平铺副本未纳入构建路径，未随 `src/all/all_h_include.h` 重写；新构建请使用 `src/`。
- 硬件端口 `Cio`/`CioHwRw` 使用 x86 `in/out` 指令与 `<sys/io.h>`，仅支持 x86/x86_64 目标。
- `src/libc/libc.cpp` 的 `%ld`/`%lu` 按宿主 C `long` 宽度输出（Win64 32 位、Linux x64 64 位），属
  解释器既有语义；需要跨平台确定的程序应使用 `%lld`/`%llu`。
