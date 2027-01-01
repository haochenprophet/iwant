# 45 Visual Studio 工程同步（winIwant）

> 文档：[doc/winIwant/01-vs-project-sync.md](../doc/winIwant/01-vs-project-sync.md)
> 工具：`ai/tools/vs_project_sync.py`；门禁：`python ai/tools/vs_project_sync.py --check`
> 目标：Windows VS IDE 打开 `winIwant/winIwant.sln` 或 `winIwant/winIwant-vs2022.sln` 后，
> filters 与仓库文件夹一一对应，`src/` 全部文件在工程内且跨系统编译安全。

## 1. 项目与文件同步

- 主工程（`winIwant.vcxproj` 与字节一致的 `winIwant-vs2022.vcxproj`）：`src/` 6,270 → 6,908 → **7,505** 条目；
  总条目 6,427 → 7,065 → **7,662**；`ClCompile` 3,682 / `ClInclude` 3,880 / `None` 95 / `Text` 1 / `Library` 4。
  （keywords 新增 263 类 / 526 条目；2026-12-22 `src/tree` 算法库新增 16 文件（8 `.cpp` + 8 `.h`），2026-12-27 RB tree 再增 2 文件，B-tree 再增 2 文件，B+ tree 再增 2 文件，Treap 再增 2 文件，Splay 再增 2 文件，LCA 再增 2 文件，HLD 再增 2 文件，LCT 再增 2 文件，codec 再增 2 文件，CLI 动作表新增 `tree_action.h`/`tree_action.i` 2 个条目，RMQ/同构/点分治新增 3 对 `.h/.cpp`，左偏堆/斜堆新增 2 对 `.h/.cpp`，2026-12-29 通用负载 `tree_payload.h/.cpp` 与泛化算法 `tree_generic.h/.cpp` 各再增 1 对；file filters 保持 720 / 52。）
- 上一轮补 638 个 `src/` 文件：`keywords` 300、`cstdio` 78、`code` 77、`wchar` 45、`iwant` 28、`algorithm` 18、
  `file` 10、`http` 11、`path` 10、`object` 8、`ftp` 7、`smtp` 7、`uri` 7、`libc` 6、`socket` 6、`string` 6、
  `cstdlib` 4、`relation` 4、`global` 3、`ctime` 2、`rocket` 1；含 `.cpp`/`.h`/`.i`/`.inc`/`Makefile`。
- `winIwant/file/file/file.vcxproj` 源列表保持 `Cfile` 独立依赖快照；`.filters` 条目 **720** 条 / 52 filter。

## 2. filters 与文件夹一一对应

filter 名 = 文件所在文件夹的仓库相对路径（`\` 分隔），每个条目放入其文件夹对应 filter：

- 主工程 **112** 个 filter：`root`（README）、`doc`（think.txt）、`src`（src/Makefile）、
  `src\<pkg>` ×103、`winIwant\...` ×6（mysql-connector-c++ include/devapi/lib64、mysql-connector-c lib、
  openssl include/lib）；filter 定义 109 → 112（上一轮 107 → 109 为补 libc/wchar）。
- `file` 工程 **52** 个 filter：全部 `src\<pkg>`（其源列表内 52 个包）。
- 修正旧 filter 错位：`file` 工程 `keyword`→`src\keywords`、`temp`→`src\template`、`sys`→`src\system`、
  `syntak`→`src\syntax`、`url`→`src\uri`、`mysql`→`src\my_sql`；主工程旧 `include\mysql`/`openssl\include`/
  `lib`/`openssl\libary` 等改为真实目录 filter。
- `filters` 由工程条目确定性重建；写回保留 BOM/CRLF/末尾换行；主工程两份变体字节一致。

## 3. VS 编译安全推演与修复（Ubuntu 端，无 MSVC）

### 3.1 工程配置

- x64 Debug/Release 增加 `/D _WIN32_WINNT=0x0601 /D WINVER=0x0601 /D NOMINMAX`，使
  `GetFinalPathNameByHandleW`/`CreateSymbolicLinkW`/`GetTickCount64` 等 Vista+ API 可见，并防 `windows.h`
  `min/max` 宏污染。
- 修正 Release|x64 `/I "..\..\operator"` 为 `/I "..\..\src\operator"`；Debug|x64 硬编码 `C:\OpenPower\...`
  include 改为相对路径，Release|x64 补同样 mysql-connector-c++ include 路径。
- 大小写不敏感重复 object 名冲突（MSVC 会产生 MSB8027/LNK4042 或覆盖目标文件）已用 `<ObjectFileName>` 消解：
  上一轮 9 项（`algorithm\bits`、`cstdlib\abs`、`cstdlib\exit`、`keywords\NaN/add/into/lock/loop/out`）；
  本轮 6 项中 3 组已改名为 `_2` 文件消除（2026-12-31：`k_Class_2`/`k_FALSE_2`/`k_TRUE_2`），其余保留；`vs_project_sync.py --check` 会拒绝未消解重名。另已修复 `repo_rel`/`disk_src_files` 在 Windows 返回反斜杠导致全量误报的缺陷。
- 库依赖核对：Winsock（socket.h pragma ws2_32）、SChannel/Crypt32（socket_tls.cpp pragma secur32/crypt32）、
  `AdvApi32/User32/Mswsock` 已链接；x64 Link 增加 `AdditionalDependencies` 显式链接 `$(ProjectDir)..\mysql-connector-c\lib\libmysql.lib`
  与 `Ole32.lib`（uuid.cpp 的 CoCreateGuid）；无其它新增库需求。`file` 工程 x64 配置也补
  `_WIN32_WINNT`/`WINVER`/`NOMINMAX` 与 `Ole32.lib`（其源列表含 `uuid.cpp`/`socket.cpp`），
  `MYSQL_LIB_SUPPORT=0` 保持不变。Win32 Debug/Release 配置同步修正（`..\..\src`、`_WIN32_WINNT`/
  `NOMINMAX`/x86 OpenSSL include/`Ole32`/Winsock；因仓库只有 x64 MySQL 库，Win32 显式
  `MYSQL_LIB_SUPPORT=0`，x64 正常链接 `libmysql`）。

### 3.2 头文件与符号冲突

- 清零 17 组重复 include guard：新 `keywords/*.h` 改 `KEYWORDS_*_H`；`cstdlib/abs.h`→`CSTDLIB_ABS_H`；
  `algorithm/bits.h`→`ALGORITHM_BITS_H`；`ctime/ctime_g_code.h`→`CTIME_G_CODE_H`；
  `iwant/iwant_task.h`→`IWANT_IWANT_TASK_H`。
- 同命名空间同名类冲突：`cstdlib/abs` 的 `Cabs` 从 `n_abs` 移到 `n_cstdlib_abs`（避让 `math/abs` 的
  `n_abs::Cabs`）；`algorithm/bits` 的 `Cbits` 从 `n_bits` 移到 `n_algorithm_bits`（避让 `bit/bits` 的
  `n_bits::Cbits`）。保留类名 `Cabs`/`Cbits`，`algorithm` harness/matrix、`cstdlib_g_code.i` 不变。
- 扫描结果：重复 guard 0、同 namespace::class 重复 0；不同命名空间同名类为既有 `Cfunction` 与上述 `Cabs`/`Cbits`。

### 3.3 源文件修正

- `src/path/path_fs.cpp`：POSIX 分支补 `<dirent.h>`/`<fcntl.h>`/`<errno.h>`/`<stdio.h>`；
  `::getcwd`/`::readlink` 避免成员名遮蔽；`unix` 参数改名 `unix_seconds`。
- `src/cstdio/fwide.cpp`：Windows 分支不依赖 MSVCRT `fwide`（返回 `mode`）；`swscanf.cpp`/`vswscanf.cpp`
  Windows 分支改调 `Cfwide::fwide_c`。
- `src/code/code_vcs_gitfmt.cpp`：`_fileno`/`fileno` 通过 `CODE_VCS_GITFMT_FILENO` 平台映射。
- `src/relation/relation_row.h` 补 `<string.h>`；`src/global/g_code.h` 改包含 `object/object.h`；
  `src/cstdlib/cstdlib_g_code.h` 改包含 `cstdlib_all_h_include.h`（原 `"all_h_include.h"` 在聚合头编译中
  找不到）；318 个新增 `.h` 均可独立语法编译。

### 3.4 验证与边界

- 295 个新增 `.cpp` + 318 个新增 `.h`：Linux `g++ -std=gnu++11 -fsyntax-only` 全过；Windows 模拟（自建 `windows.h`/winsock/
  schannel/CRT 声明桩 + `WINDOWS_OS=1` + `_WIN32_WINNT=0x0601` + `NOMINMAX`）`-fsyntax-only` 全过；
  `-c` 目标文件符号审计：295 objects / 2,452 强符号 / 重复强符号 0；`nm -u` 确认 Windows 分支未引入
  POSIX-only 未定义调用。
- `object.cpp` 经 `global/g_code.i` → `all_h_include.h`（临时把反斜杠 include 转 `/`）在 Linux 语义下编译通过，
  聚合头未被本轮 guard/class/include 修正破坏。
- `python ai/tools/vs_project_sync.py --check` → `vs_project_sync=ok projects=3`；XML 全部可解析；门禁同时
  检查重复 include guard、同 namespace::class 重复声明与重复 object 文件名。
- 边界：非 MSVC 实机编译；需在 Windows 用 `Debug|x64` / `Release|x64` 实编确认。Win32 配置已修正但无 32 位
  MySQL 库（`MYSQL_LIB_SUPPORT=0`）；`file.sln` 仍为独立测试工程（缺 HTTP/FTP/SMTP worker）。真实 `Object::set_main_ret` 已改为 `int`
  修复 `path.cpp` 的 68 处 `return set_main_ret(...)`；详见 `doc/portability/01-64bit-audit.md`。
