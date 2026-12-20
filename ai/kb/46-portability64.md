# 46 全库 64 位 / 32 位可移植性审计

> 文档：[doc/portability/01-64bit-audit.md](../doc/portability/01-64bit-audit.md)
> 工具/门禁：`python ai/tools/portability64_audit.py --check`
> 目标：Windows x64（LLP64）、Linux x64（LP64）行为正确；兼顾 Win32（ILP32）与 Linux i686（LFS/time64）。

## 1. 审计结论

`portability64: errors=0 warnings=1 status=pass`。唯一 warning：`CuriQuery::get` 返回
`(int)values.size()`（返回类型即 `int`，查询参数数量有限，保留）。

## 2. 关键修复

| 类别 | 位置 | 修复 |
| --- | --- | --- |
| 文件偏移 | `src/file/fileAllot.cpp` | `fseek/ftell` → `_fseeki64/_ftelli64`、`fseeko/ftello`；错误/溢出检查 |
| 文件大小/读取 | `src/file/file.cpp` | `tellg<0`、`off>SIZE_MAX`、`len+1` 溢出、`size` 返回值饱和、head/tail 改 `.ull`/`strtoull` |
| 目录用量 | `src/file/fileMeta.cpp` | `du` 累加器改 `unsigned long long` |
| 内存范围 | `src/memory/myMemory.cpp` | `(size_t)(end-start)`；`set_addr(char*, size_t, int)` |
| 显示格式 | `src/output/display.cpp` | 偏移 `%08llX`；无符号十进制 `%hhu/%hu/%u/%llu` |
| CLI 偏移 | `src/algorithm/insert.cpp` | `strtoll/strtoull`+`ERANGE`、`argc<7`、行号≥1、指针下界/上界校验 |
| SQL LIMIT | `src/keywords/keyword_sql.cpp` | `long long` + `strtoll`，拒绝负值/溢出，64 位比较 |
| JSON 64 位整数 | `src/object/object_json.h`、`object_payload.h` | `JsonValue` 增加精确 `is_uint/u`；`ACTION_T` 不再经 `double` 丢位 |
| 数据库 BIGINT | `src/my_sql/my_sql.cpp`、`src/stock/stock_db.cpp` | `long long` id/count、`strtoll`、`%lld`；`fwrite` 二进制安全输出 |
| 动作位 | `src/bit/bits_def.h`、`src/object/object.cpp`、`src/code/code_actiongen.cpp` | BIT31..63 改 `1ULL<<n`；`action_help` `%llu`；生成枚举底层 ULL、bit 解析/校验 |
| pack 校验 | `src/code/code_vcs_pack.cpp` | 先校验 pack 尺寸，再避免 `offset+header` 溢出 |
| 时间戳 | `src/path/path_fs.cpp`、`src/path/path.cpp` | FILETIME 有符号转换；`strtoll` 范围 0..253402300799 |
| 端口地址 | `src/hardware/io.cpp` | 64 位 `address` 限制 0..0xFFFF 后再转换 |
| 类型识别 | `src/data/data.cpp` | `unsigned int *` token 修正 |
| ABI 一致性 | `src/object/object.h` | `set_main_ret` 由 `void` 改 `int`（`path.cpp` 68 处 `return set_main_ret`，真实头下才暴露） |
| 聚合头 | `src/all/all_h_include.h` | 反斜杠 include 改 `/`、移除自包含，POSIX 可直接编译 |
| 32 位 LFS | 54 个 `src/**/Makefile` | 增加 `-D_FILE_OFFSET_BITS=64 -D_TIME_BITS=64` |
| VS Win32/x64 | `winIwant/winIwant/winIwant*.vcxproj`、`file.vcxproj` | Win32 补宏/相对 include/`MYSQL_LIB_SUPPORT=0`/`Ole32`；x64 第三方库加平台条件；新增 6 个关键字 `.obj` 重名映射 |

## 3. 验证

- `portability64_audit.py --check` 硬规则全部通过：0 遗留 `fseek/ftell`、0 有符号高位移宏、0 指针差截断、
  54/54 Makefile LFS/time64、聚合头可 POSIX 包含、Win32/x64 配置、payload/SQL 64 位整数。
- 32 位：`g++ -m32 -std=gnu++11 -fsyntax-only -D_FILE_OFFSET_BITS=64 -D_TIME_BITS=64` 真实框架头下，25 个
  已跟踪修改源（file/path/memory/display/http/insert/my_sql/stock/hardware/data/code/object/keywords）全部通过。
- 64 位：288 个改动/新增 `.cpp` 在真实头下通过；全部 `src/keywords/*.cpp`（662 类 + 12 引擎）逐个通过。
- 门禁：`vs_project_sync=ok`、`keyword_matrix=pass`、`codebase_survey=ok`、`check_hygiene=clean`。

## 4. 边界

- 无 MSVC：Win32/x64 为静态推演，需 Windows 实编确认。
- Win32 无 32 位 MySQL 客户端库，`MYSQL_LIB_SUPPORT=0`；x64 保留完整 MySQL。
- 根 `src/Makefile` 为历史子集构建且缺 MySQL 开发库，Linux 全库链接未在本机执行；包级 stub 验证为准。
- `winIwant/file/file.sln` 仍是独立依赖快照，不含 HTTP/FTP/SMTP worker，不能当全库工程。
- 历史 `include/` 平铺副本与 x86 专用 `Cio` 不在本次全平台保证内。
