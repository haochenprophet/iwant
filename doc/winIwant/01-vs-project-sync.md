# 01 Visual Studio 工程同步（winIwant）

> 日期：2026-12-21　范围：`winIwant/` 下的 3 个 `.vcxproj` 与对应 `.filters`。
> 工具：`ai/tools/vs_project_sync.py`（`--check` 门禁）；知识库摘要：`ai/kb/45-vs-project-sync.md`。
> 目标：在 Windows 上用 Visual Studio IDE 打开解决方案，Solution Explorer 的 filters 与仓库文件夹一一对应，
> 且 `src/` 全部源文件都在工程内并可编译。

## 1. 解决方案与工程

| 解决方案 | 工程 | 用途 |
| --- | --- | --- |
| `winIwant/winIwant.sln` | `winIwant/winIwant/winIwant.vcxproj` | 全代码库工程（v143） |
| `winIwant/winIwant-vs2022.sln` | `winIwant/winIwant/winIwant-vs2022.vcxproj` | 全代码库工程（VS2022 入口，与 `winIwant.vcxproj` 字节一致） |
| `winIwant/file/file.sln` | `winIwant/file/file/file.vcxproj` | `Cfile` 独立测试工程（`FILE_TEST=1` / `MYSQL_LIB_SUPPORT=0`；源列表为 file 依赖快照） |

`.sln` 不枚举源文件；源文件清单只存在 `.vcxproj` 与 `.vcxproj.filters` 中。两个主 `.sln` 仍指向原工程 GUID，无需改动。

## 2. 源文件与 filters（与文件夹一一对应）

初始基线：主工程 `src/` 6,270 条、总条目 6,427、filters 107；`file` 工程 720 条、filters 709。
上一轮补齐 VS 条目并把 filters 改为文件夹镜像（6,908 / 7,065 / 112）；keywords 新增 263 个词条类
（526 个 `.cpp`/`.h` 条目）后同步为 7,434 / 7,591；`src/tree` 算法库新增 16 个文件（8 `.cpp` + 8 `.h`）后同步为 7,450 / 7,607；2026-12-27 RB tree 再增 2 文件，B-tree 再增 2 文件，B+ tree 再增 2 文件，Treap 再增 2 文件，Splay 再增 2 文件，LCA 再增 2 文件，HLD 再增 2 文件，LCT 再增 2 文件，codec 再增 2 文件，CLI 动作表新增 2 文件（`tree_action.h/.i`），RMQ/同构/点分治新增 6 文件，左偏堆/斜堆新增 4 文件；2026-12-29 通用负载 `tree_payload.h/.cpp` 与泛化算法 `tree_generic.h/.cpp` 各新增 2 文件（共 4 文件）
后同步。当前状态（2026-12-29）：

| 项目 | 初始 | 上一轮 | 本轮（当前） |
| --- | ---: | ---: | ---: |
| 主工程 `src/` 条目 | 6,270 | 6,908 | **7,494** |
| 主工程总条目（含 openssl/mysql/README/库） | 6,427 | 7,065 | **7,651** |
| 主工程 `ClCompile` | 3,088 | 3,383 | **3,676** |
| 主工程 `ClInclude` | 3,264 | 3,583 | **3,875** |
| 主工程 `None` | 70 | 94 | **95** |
| 主工程 filters 条目 / filter 定义 | 6,426 / 107 | 7,065 / 112 | **7,637 / 112** |
| `file` 工程条目 / filters / filter 定义 | 720 / 709 / 52 | 720 / 720 / 52 | **720 / 720 / 52** |

主工程 7,494 个 `src/` 条目：`ClCompile` 3,676 / `ClInclude` 3,875 / `None` 95（另含 `Text` 1 / `Library` 4 等）；
`ClInclude` 3,607 个 `.h` + 263 个 keywords 头 + 1 个 `keywords_factory.inc` = 3,870；
`None` 39 个 `.i` + 54 个 `Makefile` + 1 个 `instruction/t.php` + 1 个 `README` = 95。

上一轮补齐的 638 个 `src/` 条目按包分布（含 `.h`/`.cpp`/`.i`/`.inc`/`Makefile`）：

本次新增 638 个 `src/` 条目按包分布（含 `.h`/`.cpp`/`.i`/`.inc`/`Makefile`）：

| 包 | 数量 | 包 | 数量 | 包 | 数量 |
| --- | ---: | --- | ---: | --- | ---: |
| keywords | 300（本轮再 +526） | cstdio | 78 | code | 77 |
| wchar | 45 | iwant | 28 | algorithm | 18 |
| file | 10 | http | 11 | path | 10 |
| object | 8 | ftp | 7 | libc | 6 |
| smtp | 7 | socket | 6 | uri | 7 |
| string | 6 | cstdlib | 4 | relation | 4 |
| global | 3 | ctime | 2 | rocket | 1 |

**filters 规则**：filter 名 = 文件所在文件夹的仓库相对路径（`\` 分隔），文件放入其所在文件夹的 filter：

- `src/<pkg>/...` → `src\<pkg>`（103 个包）；`src/Makefile` → `src`
- `winIwant/mysql-connector-c++/include`、`...\include\devapi`、`...\lib64\vs14` → 对应 `winIwant\...` filter
- `winIwant/mysql-connector-c/lib`、`winIwant/openssl-3.2.1/openssl-3/x64/include/openssl`、`...\x64\lib` → 对应 filter
- `README.md` → `root`；`doc/think.txt` → `doc`
- 主工程 112 个 filter：`root`、`doc`、`src`、`src\<pkg>`（103）、`winIwant\...`（6）
- `file` 工程 52 个 filter：全部为 `src\<pkg>`（其源列表内的 52 个包）

所有 7,651 个主工程条目和 783 个 file 工程条目都在 filters 中且 filter 正确；无多余/缺失 filter 定义。
`keywords_factory.inc` 归类为 `ClInclude`；`.i`、`Makefile`、`.php` 归类为 `None`。

## 3. VS 编译安全修正（Ubuntu 端静态推演）

本机为 Ubuntu，无 MSVC/VS；除同步外，本次对“新导入 VS 工程的文件”做了跨系统编译推演并修正了会阻断
Windows 构建的问题（全部改动保持代码库风格、最小 diff）：

### 3.1 工程配置（`winIwant.vcxproj` 与 `winIwant-vs2022.vcxproj` 同步）

- x64 Debug/Release 增加 `/D _WIN32_WINNT=0x0601 /D WINVER=0x0601 /D NOMINMAX`，保证
  `GetFinalPathNameByHandleW`/`CreateSymbolicLinkW`/`GetTickCount64` 等 Vista+ API 有声明，并避免
  `windows.h` 的 `min/max` 宏破坏标准库调用。
- Release|x64 的 `/I "..\..\operator"` 拼写错误改为 `/I "..\..\src\operator"`。
- Debug|x64 的硬编码 `C:\OpenPower\Github\...` include 路径改为工程相对路径
  `..\mysql-connector-c++\include;..\mysql-connector-c++\include\devapi`，并给 Release|x64 补齐同样路径。
- **Win32（x86）配置**：Debug|Win32 原 `/I "../src"` 为错误相对路径、Release|Win32 无任何编译选项。
  现两配置统一使用 `..\..\src`、`_WIN32_WINNT=0x0601`/`WINVER`/`NOMINMAX`、x86 OpenSSL include、
  `MYSQL_LIB_SUPPORT=0`、`Ole32.lib` 与 Winsock/Mswsock/AdvApi32/User32；x64 专用第三方库
  （`mysqlcppconn2-static`/`libmysql`/x64 OpenSSL）加 `Condition="'$(Platform)'=='x64'"`。
  仓库只提供 x64 MySQL 客户端库，因此 Win32 关闭 MySQL；x64 保持完整 MySQL。`file` 工程 Win32 也补
  `FILE_TEST=1`/`WINDOWS_OS=1`/include/`Ole32.lib`。
- **重复目标文件名**：Windows 目标文件名大小写不敏感，新增文件会产生同名 `.obj` 冲突。已为冲突项设置
  `<ObjectFileName>`（`k_Class/k_FALSE/k_TRUE` 3 组已于 2026-12-31 改名为 `_2` 文件消除，其余保留）：上一轮 9 项（`algorithm\bits.cpp`→`$(IntDir)algorithm_bits.obj`、`cstdlib\abs.cpp`→
  `$(IntDir)cstdlib_abs.obj`、`cstdlib\exit.cpp`→`$(IntDir)cstdlib_exit.obj`、`keywords\NaN.cpp`→
  `$(IntDir)keywords_NaN.obj`、`keywords\add.cpp`→`$(IntDir)keywords_add.obj`、`keywords\into.cpp`→
  `$(IntDir)keywords_into.obj`、`keywords\lock.cpp`→`$(IntDir)keywords_lock.obj`、`keywords\loop.cpp`→
  `$(IntDir)keywords_loop.obj`、`keywords\out.cpp`→`$(IntDir)keywords_out.obj`。
  `vs_project_sync.py --check` 现在会检测并拒绝未消解的重复 object 名。
- 系统库依赖核对：Winsock（`socket.h` 已 `#pragma comment(lib,"ws2_32.lib")`）、SChannel/Crypt32
  （`socket_tls.cpp` 已 `#pragma comment(lib,"secur32.lib")`/`"crypt32.lib"`）、`AdvApi32/User32/Mswsock`
  （工程已链接）；另在 x64 Link 配置补 `AdditionalDependencies` 显式链接
  `$(ProjectDir)..\mysql-connector-c\lib\libmysql.lib`（`my_sql`/`os.h` 的 C API）与 `Ole32.lib`（`uuid.cpp` 的
  `CoCreateGuid`，原本 `<Library>` 列表未覆盖系统库），无其它新增库需求。
- `file` 工程 x64 配置同样补 `_WIN32_WINNT=0x0601` / `WINVER` / `NOMINMAX` 与 `Ole32.lib`
  （其源列表含 `uuid.cpp` 与 `socket.cpp`）；`file` 专用 `MYSQL_LIB_SUPPORT=0` 保持不变。

### 3.2 头文件/符号冲突（会引发 MSVC 编译或 LNK2005/LNK4049）

- **重复 include guard**：清零 17 组冲突（keyword 类与既有 `instruction/math/bit/template` 等同名 guard；
  以及 `cstdlib/abs.h`、`algorithm/bits.h`、`ctime/ctime_g_code.h`、`iwant/iwant_task.h`）。新 guard 使用
  `KEYWORDS_*_H`、`CSTDLIB_ABS_H`、`ALGORITHM_BITS_H`、`CTIME_G_CODE_H`、`IWANT_IWANT_TASK_H`。
- **同命名空间同名类**：`cstdlib/abs.h` 的 `Cabs` 从 `n_abs` 移到 `n_cstdlib_abs`（避免与 `math/abs.h`
  的 `n_abs::Cabs` 重复符号）；`algorithm/bits.h` 的 `Cbits` 从 `n_bits` 移到 `n_algorithm_bits`
  （避免与 `bit/bits.h` 的 `n_bits::Cbits` 冲突）。类名保持 `Cabs`/`Cbits`，`algorithm` 验证 harness 与
  `algorithm_matrix.py` 不需要改；`cstdlib_g_code.i` 无需改。
- 检查结果：`src/**/*.h` 中重复 guard 0 组、同 `namespace::class` 重复 0 组；不同命名空间的同名类仅剩
  既有 `Cfunction` 以及上次用命名空间隔离的 `Cabs`/`Cbits`。本轮新增 263 个 keyword 类：`K_CLASS_H_2`/
  `K_FALSE_H_2`/`K_TRUE_H_2` 等 guard 经全库去重；`k_Class/k_FALSE/k_TRUE` 已改名为 `k_Class_2/k_FALSE_2/k_TRUE_2`（大小写不敏感文件系统安全）；`@available`/`#available`、`protocol`/`Protocol`、
  `begin`/`BEGIN` 等得到独立文件与类。

### 3.3 源文件跨系统修正（最小修复）

- `src/path/path_fs.cpp`：POSIX 分支补 `<dirent.h>`、`<fcntl.h>`、`<errno.h>`、`<stdio.h>`；
  `getcwd`/`readlink` 改为 `::getcwd`/`::readlink`（避免被同名成员函数遮蔽）；Windows 分支参数
  `unix` 改为 `unix_seconds`（避免 GCC `unix` 宏冲突）。现在 Linux g++ 与 Windows 模拟均可编译。
- `src/cstdio/fwide.cpp`：MSVCRT 无标准 `fwide` 实现；Windows 分支返回 `mode` 并避免依赖该符号；
  `swscanf.cpp`/`vswscanf.cpp` 的 Windows 分支改调 `Cfwide::fwide_c`，不再直接引用 `fwide`。
- `src/code/code_vcs_gitfmt.cpp`：用 `CODE_VCS_GITFMT_FILENO` 映射 `_fileno`/`fileno`，避免 Windows 下
  `fileno` 兼容性问题。
- `src/relation/relation_row.h`：补 `<string.h>`（`strcmp` 自足）；`src/global/g_code.h`：改为包含
  `object/object.h`，不再依赖带反斜杠 include 的 `all_h_include.h`；`src/cstdlib/cstdlib_g_code.h`：
  错误包含 `"all_h_include.h"` 改为 `"cstdlib_all_h_include.h"`（与其他包 `*_g_code.h` 一致，否则
  `object.cpp` 的头文件聚合编译会找不到该头）。全部 318 个新增 `.h` 现可独立编译。
- `src/libc/libc.cpp` 仍使用 `math/abs.h` 的 `Cabs`；`cstdlib/abs` 改名后两者独立。

### 3.4 验证方法与结果

- **Linux 语法推演**：295 个新增 `.cpp` 全部用 `g++ -std=gnu++11 -DLINUX_OS=1 -DWINDOWS_OS=0 -fsyntax-only`
  通过（含修复后的 `path_fs.cpp`）。
- **Windows 语法推演**：在 `/tmp` 构造最小 Windows/MSVC API 桩（`windows.h`/`winsock2.h`/`ws2tcpip.h`/
  `io.h`/`direct.h`/`schannel.h`/`security.h`/`sspi.h` + `_fseeki64`/`gmtime_s`/`_stat64` 等 CRT 声明），
  以 `-DWINDOWS_OS=1 -DLINUX_OS=0 -D_WIN32 -D_WIN64 -D_WIN32_WINNT=0x0601 -DNOMINMAX` 对全部 295 个新增
  `.cpp` 做 `-fsyntax-only`，全部通过。
- **头文件自足性**：318 个新增 `.h` 逐个用 `g++ -x c++ -fsyntax-only` 检查通过（修复 `relation_row.h` /
  `global/g_code.h` / `cstdlib_g_code.h` 后）。`all/all_h_include.h` 已永久改为 `/` include 并移除自包含；
  `src/object/object.cpp`（全量 3,069 个 include）在 Linux 真实 `object.h` 下直接编译通过。
- **真实头 vs stub 差异复盘**：`path.cpp` 有 68 处 `return this->set_main_ret(...)`，stub 的 `set_main_ret`
  返回 `int` 而真实 `object.h` 为 `void`，会产生真实 MSVC 编译错误。本轮将真实 `Object::set_main_ret`
  改为 `int` 并用真实 `object.h` 重编本轮修改源文件；详见 `doc/portability/01-64bit-audit.md`。
- **符号/链接推演**：将 295 个新增 `.cpp` 以同一 Windows 配置编译为 295 个 `.o`，`nm -g --defined-only`
  汇总 2,452 个强符号，**重复强符号 0**；`nm -u` 核对未定义符号，Windows 分支未出现 POSIX-only 调用
  （`open/readlink/fork/...`），外部依赖均可由 CRT/Kernel32/Ws2_32/Ole32/Secur32/Crypt32/libmysql 提供。
- **工程门禁**：`python ai/tools/vs_project_sync.py --check` 通过（3 工程、filters 与文件夹一一对应、
  object 名唯一、2 个主工程变体字节一致）；XML 用 `xml.etree.ElementTree` 校验通过。
- **边界**：以上是 Ubuntu 端的跨系统语法/API/符号推演，**不是 MSVC 实机编译**；Windows 上仍需打开
  `winIwant/winIwant-vs2022.sln`（或 `winIwant.sln`）选择 `Debug|x64` / `Release|x64` 实编验证。
  Win32 配置已补宏/include/系统库，但仓库无 32 位 MySQL 客户端库，故 Win32 使用 `MYSQL_LIB_SUPPORT=0`；
  x64 保留完整 MySQL。`winIwant/file/file.sln` 仍为 `Cfile` 独立测试工程（源列表为其依赖快照），
  未包含 HTTP/FTP/SMTP worker，不能当作全库工程使用。

## 4. 同步工具

```bash
python ai/tools/vs_project_sync.py          # 补缺少源文件 + 按文件夹重建 filters
python ai/tools/vs_project_sync.py --check  # 门禁：缺文件/错 filter/重复 object 名/XML 错误均返回 1
```

规则：

- 主工程：`src/` 下所有文件必须出现，`.cpp`→`ClCompile`，`.h`/`.inc`→`ClInclude`，`.i`/`Makefile`/其他→`None`；
  保留 openssl/mysql/README/doc/Library 外部条目。
- filters 由工程条目确定性重建：每个条目放进其所在仓库文件夹对应的 filter；不得有多余/缺失/错位条目或未使用 filter 定义。
- `file` 工程：`src/file` 全部文件必须出现，filters 同规则。
- 重复 object 名检测：`ClCompile` 的 `ObjectFileName` 必须能产生唯一目标文件名（大小写不敏感）。
- 编译碰撞检测：`src/**/*.h` 不得有重复 include guard，也不得有同 `namespace::class` 重复声明。
- 写回保留 BOM、CRLF 和末尾换行风格；两个主工程变体必须字节一致。
