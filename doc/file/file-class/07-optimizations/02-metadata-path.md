# 优化方案 P2：元数据 / 目录 / 路径 / 名称（O-061…O-120）

<!-- 定稿文件。过程稿与自检记录见 ai/file-class/；机器可读版见 ../data/。 -->
> **定稿说明**：本文由 `ai/file-class/drafts/opt-02-metadata-path.md` 定稿提升，原始草稿、子任务自检记录与写作契约保留在 `ai/file-class/`（AI 工作区）。同目录 `data/optimizations.csv` / `data/optimizations.json` 是 300 条优化的机器可读版本。

本区覆盖 `src/file/` 及其协作层 `src/path/`（`Cpath`）、`src/os/os.h`（`DIR_T`）中"不碰数据内容、只碰名字与属性"的全部环节：`is_exist` 的存在性语义与 TOCTOU、`rm/rn/create` 的权限/跨设备/覆盖语义、`Cpath::list` 的双平台枚举与递归、`term` 通配与匹配、排序与稳定输出、路径规范化/分隔符/盘符/UNC/`\\?\` 长路径、保留名与 8.3、大小写、Unicode 编解码与规范化、非法字符与 ADS、路径拼接与穿越防护、`stat/lstat/fstat` 元数据能力，以及列表输出的对齐/单位/树形/JSON。
事实基线取自 `src/file/file.cpp`、`src/file/file.h`、`src/path/path.h`、`src/path/path.cpp`、`src/os/os.h`、`src/object/object.cpp`（`allot`/`s_ws`/`is_path`/`execute`）、`winIwant/file/file/file.vcxproj`（`/D WINDOWS_OS=1`、`CharacterSet=Unicode`）与 `doc/directory/windows-HowtoEnumerateDirectoriesAndFiles.txt`、`doc/file/file.txt`。
边界：崩溃一致性、`fsync`/原子写协议归 P3；差异/匹配算法与性能基准归 P4；动作表、`silent`、退出码等全局 CLI 设计归 P5。本区出现的 `std::filesystem`/`FileStat` 只作为元数据读取与路径规范化载体，不展开 I/O 实现。
P0 共 8 条（上限 10）、P1 共 22 条（上限 22）、其余 P2；每条"方案"给出可编译的接口签名或平台 API 组合。
条目编号与分组：O-061…O-066 存在性；O-067…O-072 删除与改名；O-073…O-076 创建；O-077…O-094 目录枚举与输出；O-095…O-098 路径规范化与分隔符；O-099…O-102 盘符/UNC/长路径/8.3/大小写；O-103…O-107 编码与名称合法性；O-108 穿越防护；O-109…O-115 `stat` 元数据能力；O-116…O-120 列表输出与入口门禁。
每条"方案"固定三行：第一行接口/结构签名，第二行平台分支与系统调用，第三行迁移顺序与调用点。
与相邻区的接口约定：大小/短读语义沿用 P1 的 `f_size`/`f_read` 结论不重复论证；原子写与 `fsync` 顺序不在本区出现；`term`/`--sort` 等开关的具体拼写以 P5 的全局 CLI 规范为准，本区只定义语义与默认值。

**P0 清单（8 条）**

- **O-061** `is_exist`：用 stat 判存在
- **O-062** `is_exist`：特殊文件的打开副作用
- **O-064** `is_exist`：判存在到操作的 TOCTOU
- **O-077** `list`：d_type 位测试误判
- **O-080** `list(Win)`：MAX_PATH 与栈缓冲
- **O-082** `list(Win)`：重解析点环
- **O-088** `list`：term 空指针入口防护
- **O-103** `s_ws/ws_s`：逐字节伪编码转换

### O-061 is_exist：用 stat 判存在
- 目标: `Cfile::is_exist` — `src/file/file.cpp:44`
- 层次: 元数据 / 存在性语义
- 现状: `fs.open(filename, in)` 成功即 `ret=1`（file.cpp:49-52），把"可读"当"存在"：目录在 Linux 上 fopen 成功、在 Windows 上失败；无读权限或被独占的文件一律报 0，与 ENOENT 混同。
- 建议: 改成只取属性的存在性查询，返回"存在/不存在/无权限/其他错误"四态。
- 方案: 定义 `enum class ExistsResult { no, yes, denied, error };`；
  Windows 用 `GetFileAttributesExW`（`ERROR_FILE_NOT_FOUND|ERROR_PATH_NOT_FOUND`→no，`ERROR_ACCESS_DENIED`→denied），POSIX 用 `stat`（跟随链接）（`ENOENT|ENOTDIR`→no、`EACCES`→denied、`ELOOP|ENAMETOOLONG`→error）；
  `int is_exist(char*)` 保留为 `ExistsResult::yes ? 1 : 0` 的兼容包装，`do_action`（file.cpp:652）改用四态。
- 收益: 判定不产生文件句柄、不更新 atime；目录/权限不足的结论跨平台一致；顺带消除 O-062/O-065 的假阴性来源。
- 风险: 中 · P0
- 参考: [S01] stat/lstat、EACCES；[S03] GetFileAttributesExW；[S02] path_resolution(7)

### O-062 is_exist：特殊文件的打开副作用
- 目标: `Cfile::is_exist` — `src/file/file.cpp:50`
- 层次: 元数据 / 文件类型
- 现状: `fs.open(filename, std::fstream::in)` 会真打开：对 FIFO 阻塞到有写端出现（永久挂起），对字符/块设备触发设备级副作用，对目录在 Linux 上返回成功（file.cpp:50-51）。
- 建议: 先取类型，再决定是否有必要打开；存在性判断不对非普通文件做 open。
- 方案: 先 `stat`/`lstat`，按 `S_ISREG/S_ISDIR/S_ISFIFO/S_ISSOCK/S_ISCHR/S_ISBLK` 分支；
  Windows 用 `GetFileAttributesW` 的 `FILE_ATTRIBUTE_DIRECTORY`，并用 `GetFileType` 识别设备；
  只有调用方显式要"可读"时才用 `faccessat(AT_EACCESS, R_OK)` 或 `open(O_NONBLOCK|O_PATH)`，绝不用阻塞式 open。
- 收益: `exist` 动作从"可能永久挂起"变为 O(1) 元数据查询；不再因探测而触碰设备。
- 风险: 低 · P0
- 参考: [S02] faccessat(2)、O_NONBLOCK、path_resolution(7)；[S16] 文件类型并非统一的字节流

### O-063 is_exist：符号链接与断链
- 目标: `Cfile::is_exist` — `src/file/file.cpp:57`
- 层次: 元数据 / 链接语义
- 现状: 无链接模式参数（file.h:30-31 只有两个 `is_exist`），fstream 自动跟随链接，断链报 0；无法区分"名字不存在"与"链接在而目标缺失"，无参版本空名返回 -1 又与 0 混用（file.cpp:59）。
- 建议: 增加 `SymlinkMode{Follow, NoFollow}`，默认 Follow 保持兼容，NoFollow 走 `lstat`。
- 方案: `int is_exist(const char* p, SymlinkMode m = SymlinkMode::Follow);` POSIX: `m==Follow ? stat : lstat`；
  Windows: `CreateFileW(w, 0, FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | (m==NoFollow ? FILE_FLAG_OPEN_REPARSE_POINT : 0), nullptr)`；
  把"链接在/目标在"两种命中分别映射到 `ExistsResult` 扩展位。
- 收益: 断链可诊断；`rm` 前能明确"删链接本身"还是"删目标"。
- 风险: 低 · P1
- 参考: [S01] lstat 与符号链接；[S02] symlink(7)；[S03] FILE_FLAG_OPEN_REPARSE_POINT

### O-064 is_exist：判存在到操作的 TOCTOU
- 目标: `Cfile::is_exist` — `src/file/file.cpp:44`
- 层次: 元数据 / 竞态
- 现状: 存在性判断与后续 `create`/`rm`/`rn`（file.cpp:393、408、422）是两次独立系统调用，中间可被删除或替换为符号链接，构成 CWE-362/367 的检查-使用窗口。
- 建议: 把"判存在"并入真正的操作，用一次原子系统调用给出 "created/existed/denied/error"。
- 方案: `enum class CreateOutcome { created, existed, denied, error };` POSIX `open(p, O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC, perm)`，`EEXIST`→existed；
  Windows `CreateFileW(..., CREATE_NEW, ...)`，`ERROR_FILE_EXISTS`→existed；
  需要"限制在 root 内"时用 `openat2(rootfd, rel, {.resolve=RESOLVE_BENEATH|RESOLVE_NO_SYMLINKS})`；`is_exist` 保留但文档标注 not-authoritative。
- 收益: 检查-使用窗口消失；exist→create 竞争从"可能覆盖"变为可判定的 existed。
- 风险: 中 · P0
- 参考: [S39] CWE-362/CWE-367；[S01] open/rename 的原子性；[S02] openat2(2)

### O-065 is_exist：Windows 独占共享假阴性
- 目标: `Cfile::is_exist` — `src/file/file.cpp:50`
- 层次: 元数据 / Windows 共享模式
- 现状: MSVC 的 `std::fstream` 最终走 `CreateFile`：他进程以 `FILE_SHARE_NONE` 打开时 open 必失败（file.cpp:50-51）→ 报"不存在"；`create` 未关闭的句柄（file.cpp:398）同样导致误判。
- 建议: 存在性查询与"能否写"探测分开，后者用宽容共享模式单独实现。
- 方案: 存在性用 `GetFileAttributesExW`（不受共享限制）；
  探测可写用 `CreateFileW(p, GENERIC_WRITE, FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr)`，`GetLastError()==ERROR_SHARING_VIOLATION` 单独报 `denied`；
  `create` 的句柄按 O-074 及时关闭。
- 收益: 独占文件不再被误报为不存在；探测语义可预期。
- 风险: 低 · P1
- 参考: [S03] CreateFileW 共享模式与 GetFileAttributesExW

### O-066 is_exist：Windows 窄字符路径
- 目标: `Cfile::is_exist` — `src/file/file.cpp:50`
- 层次: 元数据 / 路径编码
- 现状: 两个重载只吃 `char*`；Windows 构建为 `WINDOWS_OS=1`+`CharacterSet=Unicode`（`file.vcxproj:34,108`），CRT 按活动代码页转换，非 ACP 字符与超长路径直接失败 → 报"不存在"。
- 建议: 内部统一宽字符路径，`\\?\` 前缀在入口一次性加好；`char*` 只做适配层。
- 方案: `std::wstring to_wide(const char* utf8)` 用 `MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, ...)`；
  `std::wstring to_extended(std::wstring)` 绝对化后加 `\\?\` / `\\?\UNC\`；
  `is_exist` 内部只处理宽串，`#if LINUX_OS` 分支恒等变换；与 O-100 共用同一入口。
- 收益: 非 ACP 文件名与长路径可判定；编码失败显式暴露而不是变成"不存在"。
- 风险: 中 · P2
- 参考: [S03] `\\?\` 前缀、MAX_PATH、MultiByteToWideChar；[S36] `std::filesystem::u8path`

### O-067 rm：errno 分类与强制语义
- 目标: `Cfile::rm` — `src/file/file.cpp:414`
- 层次: 元数据 / 错误语义
- 现状: `remove()` 失败只打一行 `Error deleting file`（file.cpp:414-418），ENOENT/EACCES/EBUSY/EISDIR/EPERM 全塌成 -1，调用方无法区分"本来就没有"与"删不掉"。
- 建议: 按 errno/`GetLastError` 分类返回，`ENOENT` 可由 `--force` 归为成功。
- 方案: `enum class RmResult { ok, not_found, denied, directory, busy, error };` POSIX：`unlink` 捕获 `EISDIR/EPERM`，对目录改用 `rmdir` 捕获 `ENOTEMPTY`；
  Windows：`DeleteFileW` 与 `RemoveDirectoryW` 分开，映射 `ERROR_FILE_NOT_FOUND`/`ERROR_ACCESS_DENIED`/`ERROR_SHARING_VIOLATION`/`ERROR_DIR_NOT_EMPTY`；
  错误文本统一走 `strerror`/`FormatMessageW`。
- 收益: 脚本可据返回值分支；诊断能定位到具体原因。
- 风险: 低 · P1
- 参考: [S01] unlink/rmdir 的 errno；[S03] DeleteFileW、GetLastError

### O-068 rm：只读属性与目录删除
- 目标: `Cfile::rm` — `src/file/file.cpp:408`
- 层次: 元数据 / 文件属性
- 现状: NTFS 只读属性文件 `remove` 返回 EACCES，POSIX 无只读位阻碍但目录会 EISDIR；代码对两者都不处理，也从不读属性（全包无 `GetFileAttributesW`/`chmod`）。
- 建议: Windows 分支先清 `FILE_ATTRIBUTE_READONLY` 再删；目录必须走显式 rmdir 路径。
- 方案: `#if WINDOWS_OS`：`DWORD a = GetFileAttributesW(w); if (a & FILE_ATTRIBUTE_READONLY) SetFileAttributesW(w, a & ~FILE_ATTRIBUTE_READONLY);` 再 `DeleteFileW`；
  `a & FILE_ATTRIBUTE_DIRECTORY` 时返回 `directory` 并提示用递归删除（O-069）；
  POSIX：`unlink` + 对目录 `rmdir`。
- 收益: 只读文件从"必失败"变为可删；删除语义按类型显式化。
- 风险: 中 · P2
- 参考: [S03] FILE_ATTRIBUTE_READONLY、SetFileAttributesW；[S01] rmdir

### O-069 rm：递归删除与目录原语缺失
- 目标: `Cfile::rm` — `src/file/file.cpp:408`
- 层次: 元数据 / 目录生命周期
- 现状: 包内只有单文件 `remove`/`rename`，没有 `mkdir`/`rmdir`/`rm -r`；`Cpath` 只能枚举（path.cpp:43-180），`doc/file/file.txt` 对标的 `mkdir/rmdir/unlink` 全缺，删除一棵树无从下手。
- 建议: 新增 `rm_tree`：不跟随符号链接、自底向上、删除前按类型分流。
- 方案: POSIX 用 `nftw(path, cb, 64, FTW_DEPTH|FTW_PHYS)`，回调里 `S_ISDIR ? rmdir : unlink`；
  Windows 用 `FindFirstFileW` 收集后后序 `RemoveDirectoryW`/`DeleteFileW`；
  失败项累计到结果结构（O-093 的 `BatchResult`），`--force` 才清只读位（O-068）；重解析点默认不进入（O-082）。
- 收益: 补齐目录生命周期能力；删除语义与 `rm -rf` 对齐且可报告失败项。
- 风险: 高 · P2
- 参考: [S02] nftw(3)、unlinkat(2)；[S03] RemoveDirectoryW；[S16]

### O-070 rn：跨设备 EXDEV 回退
- 目标: `Cfile::rn` — `src/file/file.cpp:427`
- 层次: 元数据 / 重命名
- 现状: 直接 `rename()`：POSIX 跨挂载点返回 EXDEV、Windows CRT `rename` 不跨卷，两者都只打一行 `Error renaming file`（file.cpp:427-431）；`move/mv` 复用同一实现（file.cpp:651）。
- 建议: 捕获 EXDEV 后走"复制到目标 + 删源"的回退路径，失败时清理半成品。
- 方案: `if (0 != rename(o,n)) { if (errno == EXDEV) { if (!copy_file_to(n, o)) return -1; if (0 != unlink(o)) { unlink(n); return -1; } } else return -1; }`；
  Linux 复制用 `copy_file_range(2)`（或既有 `Cfile::copy`），Windows 用 `MoveFileExW(o, n, MOVEFILE_COPY_ALLOWED)`；
  跨设备路径不在此承诺崩溃一致性（属 P3）。
- 收益: 跨卷移动可用；失败可清理，不留半个文件。
- 风险: 中 · P1
- 参考: [S01] rename 的 EXDEV；[S02] rename(2)、copy_file_range(2)；[S03] MoveFileExW

### O-071 rn：覆盖语义与默认目标名
- 目标: `Cfile::rn` — `src/file/file.cpp:425`
- 层次: 元数据 / 名称冲突
- 现状: `newname` 为 nullptr 时落到 `s_output_fname`（file.cpp:425，构造默认 `"out_file"` 见 file.cpp:24）；POSIX `rename` 静默覆盖同名目标。
- 建议: 默认 no-replace，覆盖必须显式 `--force`；缺 `newname` 时直接报错。
- 方案: `enum class RenameMode { no_replace, replace };` POSIX `renameat2(AT_FDCWD,o,AT_FDCWD,n,RENAME_NOREPLACE)`（内核 <3.15 先 `fstatat` 判存在再 `link`+`unlink` 回退）；
  Windows `MoveFileExW` 不带 `MOVEFILE_REPLACE_EXISTING` 即 no-replace；
  `EEXIST`→`existed` 并提示用 `--force`。
- 收益: 默认路径不再静默覆盖；`existed` 可被脚本处理。
- 风险: 低 · P1
- 参考: [S02] renameat2(2) RENAME_NOREPLACE；[S03] MoveFileExW；[S39] CWE-377

### O-072 rn：相对路径基准不一致
- 目标: `Cfile::rn` — `src/file/file.cpp:424`
- 层次: 元数据 / 路径基准
- 现状: `oldname` 来自 `f_name`（argv[2]）、`newname` 来自 `s_output_fname`（argv[3]），两者都是原始相对串（file.cpp:424-425）；`..` 与不同相对前缀都按进程 CWD 解析，而用户按"相对 old 所在目录"理解。
- 建议: 把 `oldname` 绝对化，相对的 `newname` 一律相对 `oldname` 的父目录解析。
- 方案: `std::filesystem::path o = weakly_canonical(oldname);`（或 `realpath`/`GetFullPathNameW`）取 `o.parent_path()`，`newname` 为相对时 `n = base / newname`；
  两侧都过统一 `NormalizePath`（O-095）；
  执行前把最终绝对路径打印（受 `silent` 控制）。
- 收益: `rn ./a/b.txt c.txt` 落在 `./a/c.txt`，与直觉一致；日志路径可复现。
- 风险: 低 · P2
- 参考: [S01] 相对路径与 CWD；[S36] weakly_canonical

### O-073 create：权限位、umask 与独占
- 目标: `Cfile::create` — `src/file/file.cpp:398`
- 层次: 元数据 / 权限
- 现状: `ap_fs.open(name, in|out|trunc)`（file.cpp:398、404）无法指定模式位（C++ 流接口没有 mode 参数），实际权限只能落在实现的默认值（通常 0666 经 umask）；`trunc` 使"创建"清空已有文件；无 EXCL 语义。
- 建议: 用 `open`/`CreateFileW` 显式给模式位与独占标志，`create` 默认不截断已有文件。
- 方案: `enum class CreateMode { exclusive, truncate }; int create(const char* p, CreateMode m, uint32_t perm = 0600) const;` POSIX `open(p, O_WRONLY|O_CREAT|O_CLOEXEC|(m==exclusive?O_EXCL:O_TRUNC), perm)`；
  Windows `CreateFileW(w, GENERIC_WRITE, 0, &sa, m==exclusive?CREATE_NEW:CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr)`，需要权限控制时用自建 DACL 的 `SECURITY_ATTRIBUTES`；
  `umask` 仅 POSIX 生效，须写进帮助。
- 收益: 权限可预期、可审计；`create` 不再意外清空已有文件。
- 风险: 中 · P1
- 参考: [S01] open(2) mode 与 umask；[S03] CreateFileW 与安全属性；[S38] 句柄安全

### O-074 create：失败不可见与句柄泄漏
- 目标: `Cfile::create` — `src/file/file.cpp:398`
- 层次: 元数据 / 句柄生命周期
- 现状: `ap_fs.open(...)` 的返回值不检查，两个分支都 `return 0`（file.cpp:398-405）；句柄既不在此处关闭，也只由 `~Cfile` 的 `close()` 收尾（file.cpp:41），Windows 上会让后续 `rm`/`rn` 因共享冲突失败。
- 建议: `create` 使用局部 RAII 句柄，失败即返回错误码；`ap_fs` 只留给追加写。
- 方案: 引入 `class FileHandle { int fd_ = -1; /* 析构 close */ };`（Windows 存 `HANDLE`）；
  `FileHandle h = open_new(path, mode, perm); if (!h.valid()) return errno_to_code(errno);` 写完立即析构关闭；
  `this->ap_fs` 不再被 `create` 使用，并补 `errno`/`GetLastError` 诊断串。
- 收益: 失败可见；不留悬挂句柄，Windows 后续元数据操作不再被阻塞。
- 风险: 低 · P1
- 参考: [S37] RAII 与资源所有权；[S38] 资源泄漏；[S03] CreateFileW 共享

### O-075 create：父目录缺失与 mkdir 前置
- 目标: `Cfile::create` — `src/file/file.cpp:393`
- 层次: 元数据 / 目录依赖
- 现状: 父目录不存在时 open 返回 ENOENT/`ERROR_PATH_NOT_FOUND`，但 `create` 不检查（见 O-074），调用方只看到成功；包内也没有 `mkdir` 原语可先建目录。
- 建议: 区分"父目录缺失"并给出可选的 `--parents`。
- 方案: 失败后 `stat(parent)` 区分缺目录与其他；
  `--parents` 时逐段 `mkdir(0777)`（POSIX 用 `mkdirat` 逐级、Windows 用 `CreateDirectoryW`），`EEXIST`/`ERROR_ALREADY_EXISTS` 视为成功；
  默认不在 `create` 内建目录。
- 收益: 错误可定位到"缺目录"；`--parents` 一条命令建完整路径。
- 风险: 低 · P2
- 参考: [S01] ENOENT/EEXIST；[S02] mkdirat(2)

### O-076 create：Windows 保留设备名
- 目标: `Cfile::create` — `src/file/file.cpp:404`
- 层次: 元数据 / 名称合法性
- 现状: Windows 保留名（`CON/PRN/AUX/NUL/COM1-9/LPT1-9`，含带扩展名形式如 `CON.txt`）在任意目录下都被重定向到设备；`create("nul")` 看似成功，`rm("nul")` 永远成功，`is_exist("nul")` 恒真。
- 建议: 创建/删除/判存在前校验 basename 的保留名与尾随点/空格，命中即拒。
- 方案: Windows 分支取 `std::wstring base = p.filename().wstring();`，去掉尾随空格与 `.` 后大写比较保留名集合，命中返回 `EINVAL` 并说明原因；
  同时拒绝 `<>:"|?*`（O-106）；
  先用 `GetFullPathNameW` 取规范路径再校验，覆盖 `dir\CON` 变体。
- 收益: 不再出现"写入成功但写进了控制台/黑洞"的静默错误。
- 风险: 低 · P2
- 参考: [S03] 命名文件/保留设备名清单

### O-077 list：d_type 位测试误判
- 目标: `Cpath::list` — `src/path/path.cpp:59`
- 层次: 目录枚举 / 类型判定
- 现状: `d_type & DT_DIR`（path.cpp:59）是按位与而非相等：`DT_BLK=6`、`DT_SOCK=12` 与 4 有公共位，被当目录递归；`DT_UNKNOWN=0` 的真目录反被当文件收录（path.cpp:80）。
- 建议: 改 `switch(d_type)`，`DT_UNKNOWN` 时用 `fstatat` 兜底。
- 方案: 按 `d_type` 分派 `EntryKind`（O-110）；
  未知类型回退 `fstatat(dirfd(d), d_name, &st, AT_SYMLINK_NOFOLLOW)` 取 `S_ISDIR/S_ISREG/S_ISLNK`；
  `DT_LNK` 单独标记，是否递归由 `--follow` 决定（O-082/O-115）。
- 收益: 套接字/块设备不再触发无效 `opendir`；`DT_UNKNOWN` 文件系统（部分 NFS/XFS）枚举正确。
- 风险: 低 · P0
- 参考: [S02] readdir(3) 的 d_type、fstatat(2)；[S01] S_ISDIR

### O-078 list：opendir/readdir 错误丢弃
- 目标: `Cpath::list` — `src/path/path.cpp:53`
- 层次: 目录枚举 / 错误传播
- 现状: `opendir` 失败直接 `return -1`（path.cpp:53），递归处的返回值完全不看（path.cpp:71）；`while(readdir())` 不区分读完与出错（path.cpp:55），一个 EACCES 子目录让整棵子树静默为空。
- 建议: 递归结果汇总，`readdir` 后用 errno 区分 EOF 与错误。
- 方案: `errno = 0; while ((d = readdir(p))) {...} if (errno) { /* 记错误继续 */ }`；
  `list` 返回 `struct ListResult { std::vector<Entry> entries; size_t skipped; int first_errno; };`，`Cpath::execute`（path.cpp:274）据此汇总；
  `closedir` 返回值也检查；`--show-skipped` 打 stderr。
- 收益: 权限不足不再伪装成空目录；跳过量可度量。
- 风险: 低 · P1
- 参考: [S02] readdir(3) 的 errno 约定；[S01] EACCES；[S37] 错误必须被传播

### O-079 list：手写递归改 fts/nftw
- 目标: `Cpath::list` — `src/path/path.cpp:63`
- 层次: 目录枚举 / 遍历实现
- 现状: 递归自己拼 `s_dir` 再调 `list`（path.cpp:63-73），每层用绝对路径重新 `opendir`，路径长度与解析成本随深度呈 O(depth²)；没有深度、跨挂载点、物理/逻辑链接等选项。
- 建议: 换 `fts(3)`/`nftw(3)` 或 `std::filesystem::recursive_directory_iterator`，把遍历策略变成参数。
- 方案: `std::filesystem::recursive_directory_iterator it(root, std::filesystem::directory_options::skip_permission_denied);` 用 `it.depth()` 限深、`it.disable_recursion_pending()` 剪枝与跳过重解析点；
  或 `fts_open(..., FTS_PHYSICAL|FTS_XDEV|FTS_NOCHDIR)` + `FTS_D/FTS_DP` 后序；
  `Cpath` 只负责把 entry 转 `Entry`（O-117）。
- 收益: 拼接与解析成本从 O(depth²) 降到 O(depth)；跟随链接/跨挂载点/限深成为显式选项。
- 风险: 中 · P2
- 参考: [S02] fts(3)、nftw(3)；[S36] recursive_directory_iterator

### O-080 list(Win)：MAX_PATH 与栈缓冲
- 目标: `Cpath::list` — `src/path/path.cpp:122`
- 层次: 目录枚举 / 长路径
- 现状: `StringCchLength` 的 HRESULT 未检查（path.cpp:122），超长时 `length_of_arg` 不可用，随后按 MAX_PATH 截断（path.cpp:135）；`szDir[MAX_PATH]` 栈缓冲（path.cpp:116）排除了长路径。
- 建议: 放弃固定缓冲，改用 `std::wstring` + `FindFirstFileExW`，长路径由 `\\?\` 前缀支持。
- 方案: `std::wstring pat = to_extended(dir) + L"\\*";` `FindFirstFileExW(pat.c_str(), FindExInfoBasic, &ffd, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH)`；
  只检查 API 返回与 `GetLastError()`，不再做长度预判；
  需要显式拒绝超长时用 `PATHCCH_MAX_CCH` 常量判断。
- 收益: 支持 >260 字符路径；去掉未初始化读与静默截断。
- 风险: 中 · P0
- 参考: [S03] MAX_PATH、`\\?\`、FindFirstFileExW；[S38] 未初始化变量

### O-081 list(Win)：FindFirstFile 通配语义
- 目标: `Cpath::list` — `src/path/path.cpp:140`
- 层次: 目录枚举 / 模式匹配
- 现状: 把 `dir + "\*"` 交给 `FindFirstFile`（path.cpp:136-140），模式语义由系统决定：会命中 8.3 短名，`*.htm` 一类模式还会连带近似扩展名（MS 命名规范中明确提示），与本侧 `strstr` 子串分支（path.cpp:77）完全不同。
- 建议: 无条件枚举 `*`，再用自有 `MatchPattern` 过滤，两平台共用一套规则。
- 方案: `FindFirstFileExW(L"...\\*", FindExInfoBasic, ...)` 全量枚举；
  过滤交给 `MatchPattern(name, term)`（见 O-087，`fnmatch`/`PathMatchSpecW` 适配）；
  `term` 为空表示全匹配；Linux 分支同样调用 `MatchPattern` 替换 `strstr`；枚举与匹配两层分开后，`--contains` 可作为独立开关。
- 收益: `term` 结果跨平台一致；8.3 短名污染消除。
- 风险: 中 · P1
- 参考: [S03] FindFirstFile 通配与 8.3 名；[S01] fnmatch

### O-082 list(Win)：重解析点环
- 目标: `Cpath::list` — `src/path/path.cpp:147`
- 层次: 目录枚举 / 递归安全
- 现状: 只判 `FILE_ATTRIBUTE_DIRECTORY` 就递归（path.cpp:147-162），junction/目录符号链接指回祖先时无限递归，直到栈溢出或被 MAX_PATH 检查打断；没有任何 `(volume, file id)` 访问集。
- 建议: 默认不跟随重解析点；跟随模式用文件 ID 去环。
- 方案: `if (ffd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) { if (!opts.follow) continue; }`；
  跟随模式下 `CreateFileW(w, 0, share, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr)` + `GetFileInformationByHandle` 取 `dwVolumeSerialNumber`/`nFileIndexHigh`/`nFileIndexLow`，放入 `std::set` 命中即跳过并计入 `skipped`；
  配合 `--max-depth`。
- 收益: 递归终止性有保证；junction 环从"崩溃"变"跳过并报告"。
- 风险: 低 · P0
- 参考: [S03] FILE_ATTRIBUTE_REPARSE_POINT、GetFileInformationByHandle；[S02] symlink(7) 的环检测

### O-083 list(Win)：权限拒绝致空目录
- 目标: `Cpath::list` — `src/path/path.cpp:141`
- 层次: 目录枚举 / 权限
- 现状: `FindFirstFile` 失败直接 `return -1`（path.cpp:141），递归处不看返回值（path.cpp:158），一个不可读子目录让整棵子树消失且无任何提示。
- 建议: 单点失败不终止全局，按目录累计 `skipped` 并按需报告。
- 方案: `if (hFind == INVALID_HANDLE_VALUE) { DWORD e = GetLastError(); return ListResult{ {}, /*skipped*/ (e==ERROR_ACCESS_DENIED||e==ERROR_FILE_NOT_FOUND), e }; }`；
  递归处合并子结果；
  错误串 `FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM,...)`；与 `doc/directory/windows-HowtoEnumerateDirectoriesAndFiles.txt:66` 的做法一致（先枚举目录、逐项捕获单点拒绝）。
- 收益: 枚举完整性可度量；权限问题从"看不见"变"看得见"。
- 风险: 低 · P1
- 参考: [S03] FindFirstFile 错误码；项目资料 `doc/directory/windows-HowtoEnumerateDirectoriesAndFiles.txt:66`

### O-084 list(Win)：UTF-8 入参扩展
- 目标: `Cpath::list` — `src/path/path.cpp:188`
- 层次: 目录枚举 / 编码入口
- 现状: `list(char*,char*)` 用 `s_ws` 把 UTF-8 字节逐个塞进 `wstring`（path.cpp:188-190 → object.cpp:1607-1610），再交给 `FindFirstFileW`；任何非 ASCII 目录名都变乱码，枚举为空或错目录。
- 建议: 入口做真正的 UTF-8→UTF-16 转换，失败即报错。
- 方案: 由 `to_wide()`（O-066）承担转换：`MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), (int)s.size(), buf, n)`，`GetLastError()==ERROR_NO_UNICODE_TRANSLATION` 返回 `EINVAL`；
  `list(string*)` 不再调用 `s_ws`；
  输出反向转换后交给统一输出层（O-094）。
- 收益: 中文/日文/emoji 目录名可枚举；编码错误显式暴露。
- 风险: 中 · P2
- 参考: [S03] MultiByteToWideChar；[S36] `std::filesystem::u8path`

### O-085 list：深度、条目上限与取消
- 目标: `Cpath::list` — `src/path/path.cpp:71`
- 层次: 目录枚举 / 资源边界
- 现状: 两侧递归都没有深度上限、条目上限或取消钩子（path.cpp:71、158）；`name_list` 是 `std::list<DIR_T*>`（path.h:7）全量常驻，对 `/` 或 `C:\` 直接调用会耗尽内存。
- 建议: 增加 `--max-depth`、`--max-entries` 与可中断的枚举接口。
- 方案: `struct ListOptions { int max_depth = -1; size_t max_entries = SIZE_MAX; bool follow = false; SortKey sort = SortKey::name; bool reverse = false; ListFilter filter = ListFilter::all; std::function<bool()> cancelled; };`；
  超限置 `truncated=true` 并在输出末尾报告；
  遍历保持流式，不再全量物化后再渲染。
- 收益: 内存上限可预期；大目录可中断。
- 风险: 低 · P2
- 参考: [S37] 资源边界；[S40] 大目录下的确定性成本

### O-086 list：排序与稳定输出
- 目标: `Cpath::list` — `src/path/path.cpp:80`
- 层次: 目录枚举 / 输出稳定性
- 现状: 结果顺序完全由 `readdir`/`FindNextFile` 决定（path.cpp:80、173），同一目录两次运行可能不同序；`name_list` 是 `std::list`，无任何排序，`find`/`fr` 的处理顺序与日志不可复现。
- 建议: 枚举完成后按规范化键排序，默认 `name` 升序。
- 方案: `struct SortKey` 生成 `std::sort` 比较：`name` 用 `ComparePathKey(a,b)`（Windows `CompareStringOrdinal(...,TRUE)`、POSIX `strcmp`，见 O-102），`size`/`mtime` 用 `FileStat`（O-109）；
  `--sort=none|name|size|mtime` 与 `--reverse` 暴露给用户；
  `fr` 的写入顺序依赖排序结果，必须显式传给 `Cpath::execute`。
- 收益: 输出可 diff、可回归测试；`fr` 处理顺序确定。
- 风险: 低 · P1
- 参考: [S01] 目录顺序未定义；[S02] readdir(3)；[S36] directory_iterator 顺序未指定

### O-087 list：term 子串与通配混用
- 目标: `Cpath::list` — `src/path/path.cpp:77`
- 层次: 目录枚举 / 匹配语义
- 现状: Linux 用 `strstr(d_name, term)` 做子串匹配（path.cpp:77），Windows 先用系统通配再 `_tcsstr`（path.cpp:169），两边既不是 glob 也不一致：`*.txt` 在 Linux 分支永远匹配不到。
- 建议: 把 `term` 定义为 glob，两平台共用一套实现；子串匹配另立 `--contains`。
- 方案: `bool MatchPattern(std::string_view name, std::string_view glob)`：支持 `*` `?` `[a-z]` 与 `\` 转义；
  POSIX 薄封装 `fnmatch(pat, name, FNM_PERIOD)`，Windows 用 `PathMatchSpecW` 或同一份自实现（避免语义分叉）；
  `term` 为空 → 全匹配；`--contains` 走 `std::string::find`。
- 收益: `*.txt` 两平台都成立；语义有文档、可单测。
- 风险: 中 · P1
- 参考: [S01] fnmatch(3)；[S03] PathMatchSpecW；[S36]

### O-088 list：term 空指针入口防护
- 目标: `Cpath::list` — `src/path/path.cpp:215`
- 层次: 目录枚举 / 参数契约
- 现状: `Cfile::find` 先打印 `dir=%s\%s`（file.cpp:318）再调 `list`；argc==3 时 `term`＝`argv[3]`＝空指针（file.cpp:662），传空指针给 `%s` 是 UB，`list` 返回 -1 而 `find` 不看返回值。
- 建议: 明确 `term==nullptr` 合法语义（等于全匹配），并在 find/list 入口校验参数个数。
- 方案: `set_action_parameter` 的 find/list 分支加 `if (argc < 4) { this->action_help(file_action, FILE_ACTION_COUNT); return -1; }`（该分支现在为空，file.cpp:742-759 两份 find_replace 校验也重复）；
  `Cpath::list` 把 `nullptr` 规范成 `"*"`；
  file.cpp:318 的调试打印删除或受 `silent` 控制。
- 收益: 缺参不再 UB、不再静默失败；与 compare 分支（file.cpp:731-738）的校验风格一致。
- 风险: 低 · P0
- 参考: [S38] 空指针与未定义行为；[S37] 前置条件校验

### O-089 list：目录不入列表
- 目标: `Cpath::list` — `src/path/path.cpp:74`
- 层次: 目录枚举 / 结果模型
- 现状: 命中目录后无条件 `continue`（path.cpp:74、162），`name_list` 只收文件；`find` 因此永远搜不到目录名，也没有"只列目录"的开关。
- 建议: 结果模型区分 entry 类型，用过滤位决定收录范围。
- 方案: `enum class ListFilter : unsigned { files = 1, dirs = 2, links = 4, all = 7 };`；
  把 `continue` 改为 `if (!(opts.filter & bit_of(kind))) continue;`（`kind` 来自 O-110）；
  `--dirs-only` 只留 `dirs` 位；`Entry` 结构带上 `kind` 供树形/JSON 输出（O-117）。
- 收益: 目录/文件/链接可分别查询；树形输出有目录节点。
- 风险: 低 · P2
- 参考: [S36] directory_entry::status；[S03]

### O-090 list：display/filter 双语义
- 目标: `Cpath::list` — `src/path/path.cpp:57`
- 层次: 目录枚举 / 输出职责
- 现状: `display` 让遍历顺手打印（path.cpp:57、61、130、143），`to_list` 又决定是否入表；`display=1` 时同一项打两次，`find` 用 `list(...,0,1,1)` 后还手动 `p.display()`（file.cpp:319-320）。
- 建议: 枚举与呈现分离，`list` 只产数据，打印统一交给 display 层。
- 方案: 去掉 `list` 的 `display` 参数（`to_list` 改名 `collect`）；
  调用点 file.cpp:319、333、664 统一为 `Cpath p; p.collect(dir, term, opts); Render(p.entries(), render, out);`；
  `PATH_TEST` 的 `p.list(dir, term, 1)`（path.cpp:305）随之更新。
- 收益: 输出恰好一次、顺序确定；为 `--json`/`--tree` 留出渲染入口。
- 风险: 中 · P2
- 参考: [S37] 单一职责；[S36]

### O-091 push_back：分隔符与根目录拼接
- 目标: `Cpath::push_back` — `src/path/path.cpp:36`
- 层次: 路径 / 拼接
- 现状: 直接 `sprintf("%s/%s")`（path.cpp:36）与 `_stprintf(TEXT("%s\\%s"))`（path.cpp:103）无条件插一个分隔符：`dir_name` 为 `/`、`C:\`、`C:/`、`//server/share` 时都产出双分隔符路径。
- 建议: 统一 `JoinPath(dir, name)`，只负责"是否已有分隔符"，不做规范化。
- 方案: `std::string JoinPath(std::string_view d, std::string_view n)`：`d` 为空返回 `n`；
  `d.back()` 是 `/` 或 `\` 则直接连接；
  否则补一个内部规范分隔符（O-098）。Windows 更稳的是 `PathCchCombineEx`（内部处理盘符、UNC、`\\?\`）；`push_back` 只调用它并 `allot` 一次。
- 收益: 输出路径可直接粘回 shell 或再次喂给本程序；根目录与 UNC 不再出现双分隔符。
- 风险: 低 · P1
- 参考: [S03] PathCchCombineEx；[S36] `operator/`；[S01] 路径解析

### O-092 push_back：大小计算与分配失败
- 目标: `Cpath::push_back` — `src/path/path.cpp:34`
- 层次: 路径 / 内存
- 现状: `size` 先按字符数算再乘 `sizeof(DIR_T)`，最后 `allot((int)size, ...)` 强转 `int`（path.cpp:28-34、95-101）；`allot` 失败返回 0 时该项被静默丢弃，列表少项无提示。
- 建议: 用 `std::string`/`std::wstring` 持有条目，`name_list` 改 `std::vector<std::string>`，去掉手工分配。
- 方案: `std::vector<std::string> name_list;`（Windows 用 `std::vector<std::wstring>` 或统一 `std::filesystem::path`）；
  `push_back` 返回 `bool`；
  `my_clear()`（path.cpp:260-272）与其 `delete[]` 整体删除，析构自然释放；`allot` 的 `int` 截断路径随之消失。
- 收益: 消除 int 截断与手工 `delete[]` 配对风险；`name_list` 获得正确的拷贝/移动语义。
- 风险: 中 · P2
- 参考: [S37] 容器与所有权；[S38] 分配失败处理

### O-093 execute：首错即停无汇总
- 目标: `Cpath::execute` — `src/path/path.cpp:283`
- 层次: 目录枚举 / 批量执行
- 现状: `if (ret != 0) break;`（path.cpp:283）：`fr` 在第一个不可写文件上整体中止（`func` 对 read/cat 返回 `f_read` 错误码，file.cpp:385-388），其余文件静默跳过。
- 建议: 默认继续并汇总计数，`--fail-fast` 才中止。
- 方案: `struct BatchResult { size_t ok = 0, failed = 0, skipped = 0; int first_err = 0; };`；
  循环内 `if (r != 0) { ++failed; if (!first_err) first_err = r; if (opts.fail_fast) break; }`；
  `set_main_ret(failed ? first_err : 0)`；失败明细按文件写 stderr。
- 收益: 批量替换不再"改一半就停"；失败项可枚举。
- 风险: 低 · P1
- 参考: [S37] 错误处理策略；[S38] 部分失败

### O-094 display：跨平台输出编码
- 目标: `Cpath::display` — `src/path/path.cpp:239`
- 层次: 输出 / 编码
- 现状: Windows 用 `_tprintf`（path.cpp:239）宽字符输出，Linux 用 `std::cout`（path.cpp:243），`find` 又用 `printf`（file.cpp:318）；宽窄混排中文易乱码，且不分 stdout/stderr。
- 建议: 统一一个输出后端：内部一律 UTF-8，写控制台前转 UTF-16 或用 `WriteConsoleW`。
- 方案: `class Out { void line(std::string_view utf8); };` POSIX 用 `fwrite`/`write(1,...)`；
  Windows 用 `GetConsoleMode(GetStdHandle(STD_OUTPUT_HANDLE))` 判断是否控制台：是则 `MultiByteToWideChar(CP_UTF8)` + `WriteConsoleW`，重定向则写 UTF-8 字节；
  `Cpath::display`/`Cfile::find` 全部改用它，错误写 stderr。
- 收益: 中文路径在控制台与重定向两种场景都正确；stdout 可被工具解析。
- 风险: 中 · P2
- 参考: [S03] WriteConsoleW/GetConsoleMode；[S36]

### O-095 set_action_parameter：路径规范化
- 目标: `Cfile::set_action_parameter` — `src/file/file.cpp:674`
- 层次: 路径 / 规范化
- 现状: `this->f_name = argv[2]`（file.cpp:674）直接保存原始串，不绝对化、不折叠 `..`、不统一分隔符；`rn` 两个路径（file.cpp:424-425）与 `fr` 的 `dir` 各自按 CWD 解析，日志出现 `a/../b` 这类不可比对路径。
- 建议: 所有路径参数在入口过一次 `NormalizePath`（绝对化 + 折叠 `.`/`..`，不改大小写），原始串保留用于显示。
- 方案: `struct PathArg { std::filesystem::path norm; std::string raw; }; PathArg NormalizePath(std::string_view in);` POSIX 用 `weakly_canonical`（不要求存在）或 `realpath`（要求存在）；
  Windows `GetFullPathNameW` + `PathCchCanonicalizeEx(PATHCCH_ALLOW_LONG_PATHS)`；
  `file.h:14` 的 `string f_name` 保留为 `raw`；注意 `\\?\` 前缀下系统不再折叠 `..`（O-100），顺序必须"先折后加前缀"。
- 收益: 日志/输出路径唯一可复现；下游 `stat`/`rm` 收到绝对路径。
- 风险: 中 · P1
- 参考: [S36] weakly_canonical/lexically_normal；[S03] GetFullPathNameW、PATHCCH_ALLOW_LONG_PATHS

### O-096 is_path：路径分类缺失
- 目标: `Object::is_path` — `src/object/object.cpp:1575`
- 层次: 路径 / 分类
- 现状: 只做 `strstr(str,"/")`（Windows 加 `"\\"`，object.cpp:1575-1584）：`C:foo`、`\\?\C:\x`、`http://a/b` 都判为路径；`is_definable` 据此定类型（object.cpp:1586）。
- 建议: 提供显式路径分类判据，替掉"字符串包含分隔符"。
- 方案: `enum class PathKind { relative, absolute, drive_relative, unc, extended }; PathKind ClassifyPath(std::string_view s);` Windows 判 `X:\`/`X:`/`\\`/`\\?\`/`\\?\UNC\` 五种前缀，POSIX 只判前导 `/`；
  `is_path` 改为 `ClassifyPath(s) != PathKind::relative`；
  `is_definable` 用分类而非 `strrchr`；`http://` 这类非文件路径在调用层先用 scheme 排除。
- 收益: 相对/绝对/UNC/长路径在入口即正确分类；`\\?\` 不会被误当 UNC 共享名。
- 风险: 低 · P2
- 参考: [S01] 路径解析；[S03] 命名空间前缀；[S36]

### O-097 find：硬编码反斜杠打印
- 目标: `Cfile::find` — `src/file/file.cpp:318`
- 层次: 路径 / 输出
- 现状: `printf("dir=%s\\%s\n", dir, term)`（file.cpp:318）里的 `\\` 在 C 源码中只是一个反斜杠，Linux 上照样打成 `dir=src/file\*.txt`，与实际使用的 `/` 不一致；`term` 为空时还是 UB（O-088）。
- 建议: 删除调试打印，或改打规范化后的绝对搜索路径。
- 方案: 用 `NormalizePath`（O-095）+ `JoinPath`（O-091）生成绝对路径，输出格式 `search: <abs_dir> pattern=<glob>`，受 `silent` 控制；
  `find_relpace` 的同一行（file.cpp:332）同步修改；
  输出走统一后端（O-094）。
- 收益: 分隔符与实际遍历一致；日志路径可直接复制。
- 风险: 低 · P2
- 参考: [S03] 分隔符与规范化；[S01]

### O-098 list：分隔符混用
- 目标: `Cpath::list` — `src/path/path.cpp:66`
- 层次: 路径 / 分隔符
- 现状: 四种写法并存：Linux 递归拼 `"/"`（path.cpp:66）、Windows 拼 `"\\"`（path.cpp:153）、`push_back` 按平台选（path.cpp:36、103）、`find` 打印 `"\\"`（file.cpp:318）。
- 建议: 定一个内部规范分隔符（建议 `/`，与 `std::filesystem` 的 `operator/` 一致），只在面向 Windows 用户的输出边界换回 `\`。
- 方案: `constexpr char kSep = '/'; std::string ToNative(std::string_view);`；
  内部所有拼接（`list` 递归、`push_back`、`Cfile::find`、`find_relpace`）用 `kSep`；
  `display`/日志边界调 `ToNative`；Windows 的 `\\`、`\\?\` 前缀只在 `to_extended()`（O-100）里出现。
- 收益: 内部比较、去重、日志统一；用户侧仍见原生分隔符。
- 风险: 中 · P1
- 参考: [S36] generic format 与 `operator/`；[S03]

### O-099 盘符相对路径与 UNC 前缀
- 目标: `Cfile::list` — `src/file/file.cpp:324`
- 层次: 路径 / 盘符与 UNC
- 现状: `dir` 原样交给 `Cpath::list`（file.cpp:319）：`C:foo`（C 盘当前目录）与 `C:\foo` 被当同一写法；`\\server\share` 拼成 `\\server\share\x`，`\\?\UNC\s\sh` 需另一套规则。
- 建议: 入口统一绝对化；`X:` 相对形式要么解析并回显，要么直接拒绝。
- 方案: `if (ClassifyPath(s) == PathKind::drive_relative) { /* 用 GetFullPathNameW(L"X:foo") 解析并回显，或返回 EINVAL */ }`；
  UNC 统一用 `\\?\UNC\server\share\...`（`PathCchCanonicalizeEx(..., PATHCCH_ALLOW_LONG_PATHS)`）；
  POSIX 侧注意恰好两个前导 `/` 是实现定义，不能一律折成 `/`。
- 收益: 盘符相对路径不再隐藏歧义；UNC 与 `\\?\` 拼接规则唯一。
- 风险: 中 · P1
- 参考: [S03] 盘符相对路径、UNC、`\\?\UNC\`；[S01] 双前导斜杠的实现定义

### O-100 push_back：长路径统一策略
- 目标: `Cpath::push_back` — `src/path/path.cpp:103`
- 层次: 路径 / 长路径
- 现状: 全包没有 `\\?\` 处理：`push_back` 拼出的路径直接交给 `stat`/`fopen`/`FindFirstFile`，超 MAX_PATH 一律失败；`list` 还主动拒绝 `>MAX_PATH-3`（path.cpp:124）。
- 建议: 单一 `ToExtended()` 入口负责加前缀，所有系统调用都用它的结果；非 Windows 分支为空操作。
- 方案: `std::wstring ToExtended(const std::filesystem::path& p)`：先 `GetFullPathNameW` 绝对化与 `lexically_normal` 折叠（前缀路径下系统不再折叠 `.`/`..`、也不再裁剪尾随空格与点）；
  `\\` 开头 → `\\?\UNC\` + 去掉两个前导 `\`；
  否则 `\\?\` + 绝对路径；已是 `\\?\` 则原样返回；长度上界用 `PATHCCH_MAX_CCH`（32767）。
- 收益: >260 字符路径可枚举/可 stat；与 O-066/O-080 共用同一条策略，避免三处各自加前缀。
- 风险: 高 · P1
- 参考: [S03] 最大路径长度与 `\\?\` 语义；[S36] `std::filesystem::path`；[S38]

### O-101 list(Win)：8.3 短名污染
- 目标: `Cpath::list` — `src/path/path.cpp:113`
- 层次: 目录枚举 / 名称别名
- 现状: `WIN32_FIND_DATA` 的短名与短名匹配会参与枚举与 `term` 过滤（path.cpp:113、169），按长名写的模式可能命中短名，而 `push_back` 只保存 `cFileName`（path.cpp:173），结果与模式对不上。
- 建议: 关闭短名参与：用 `FindExInfoBasic` 枚举，只用长名做匹配键。
- 方案: `FindFirstFileExW(pattern, FindExInfoBasic, &ffd, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH)`（该信息级别不返回 `cAlternateFileName`，也更快）；
  `MatchPattern` 只作用于 `ffd.cFileName`；
  确需短名时另开 `--short-names` 走 `FindExInfoStandard`；8.3 生成属卷策略，程序不修改。
- 收益: 匹配结果与用户输入一致；枚举更快。
- 风险: 低 · P2
- 参考: [S03] FindExInfoBasic 与 cAlternateFileName

### O-102 list：大小写不敏感冲突
- 目标: `Cpath::list` — `src/path/path.cpp:77`
- 层次: 名称 / 大小写
- 现状: `strstr`/`_tcsstr` 大小写敏感（path.cpp:77、169），NTFS/APFS 不敏感：`*.TXT` 与 `*.txt` 结果不同；`A.txt`/`a.txt` 在 Windows 上是同一文件，`name_list` 去重却按字节比较。
- 建议: 匹配与去重的键由显式 `CasePolicy` 决定，Windows 默认不敏感、POSIX 默认敏感。
- 方案: `bool MatchPattern(std::string_view name, std::string_view glob, CasePolicy p);` Windows `CompareStringOrdinal(a, -1, b, -1, TRUE)`（ordinal 忽略大小写，不走 locale）；
  POSIX 默认 `strcmp`，`--ignore-case` 时 `strcasecmp`；
  `name_list` 去重与覆盖判定用同一键；文档写明采用 invariant 折叠，不处理 locale 特例。
- 收益: 匹配与文件系统语义一致；避免"以为改了 A.txt 其实动了 a.txt"。
- 风险: 中 · P1
- 参考: [S03] 字符串比较与大小写；[S01]

### O-103 s_ws/ws_s：逐字节伪编码转换
- 目标: `Object::s_ws` — `src/object/object.cpp:1607`
- 层次: 编码 / UTF-8↔UTF-16
- 现状: `wstring(sp->begin(), sp->end())`（object.cpp:1609）把 UTF-8 字节当 `wchar_t`；`ws_s`（object.cpp:1615）把 >0xFF 字符截成单字节；`list` 依赖它（path.cpp:188）。
- 建议: 用平台 API 做真正的 UTF-8↔UTF-16 转换，失败返回错误而非产出乱码。
- 方案: `std::wstring Utf8ToWide(std::string_view s);` 两次 `MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, ...)`（先取长度）；
  `std::string WideToUtf8(std::wstring_view);` 用 `WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, ...)`；
  C++20 下可用 `std::filesystem::path::u8string()/wstring()`；POSIX 上把 `s_ws`/`ws_s` 改为断言禁用，防止误用。
- 收益: 非 ASCII 路径正确；编码错误可检测；`s_ws` 隐含的 Latin-1 假设消失。
- 风险: 中 · P0
- 参考: [S03] MultiByteToWideChar/WideCharToMultiByte；[S36] `char8_t`/`u8string`；[S38] 有损转换

### O-104 deal_cmd：Windows argv 编码与 BOM
- 目标: `Cfile::deal_cmd` — `src/file/file.cpp:790`
- 层次: 编码 / 命令行入口
- 现状: `main(int argc, char* argv[])`（file.cpp:828）在 Windows 上拿到 ACP 编码的命令行，而构建是 Unicode；路径以 `char*` 流入（file.cpp:674），非 ACP 字符入口即丢失；UTF-8 BOM 会让首参打不开。
- 建议: Windows 改用 `wmain`/`GetCommandLineW` + `CommandLineToArgvW`，内部统一 UTF-8，解析前剥 BOM。
- 方案: `#if WINDOWS_OS` 提供 `int wmain(int argc, wchar_t** argv)` 或用 `CommandLineToArgvW(GetCommandLineW(), &n)`，逐参数 `WideToUtf8`（O-103）；
  参数/行首出现 `\xEF\xBB\xBF` 时跳过 3 字节；
  控制台输入用 `ReadConsoleW`；窄 `main` 保留为兼容入口。
- 收益: 用户输入的非 ACP 文件名可达；BOM 不再破坏首个参数。
- 风险: 中 · P2
- 参考: [S03] GetCommandLineW/CommandLineToArgvW、BOM；[S36]

### O-105 push_back：Unicode 规范化
- 目标: `Cpath::push_back` — `src/path/path.cpp:103`
- 层次: 编码 / 规范化形式
- 现状: 名称按原始字节保存与比较（path.cpp:103、file.cpp:318 的 `term`），无 NFC/NFD 统一：macOS 侧可能以 NFD 存名、Linux 字节透明、Windows 原样保留，同一视觉名的字节可能不同，匹配会假阴性（需实测）。
- 建议: 不隐式改名，但提供显式规范化选项，并让比较在统一形态下进行。
- 方案: `enum class NormForm { none, nfc, nfd };`；
  比较前对 `name` 与 `glob` 同时规范化：Windows `NormalizeString(NormalizationC/D, ...)`，Linux 可选 ICU `unorm2_normalize`（作为可选依赖）；
  默认 `none`，`--normalize=nfc` 开启；文档明确"规范化只影响比较，不改变落盘名"。
- 收益: 跨平台同名文件可匹配；不产生"看起来一样却打不开"的静默失败。
- 风险: 高 · P2
- 参考: [S36] Unicode 与 `u8path` 的编码责任；[S03] NormalizeString

### O-106 create：Windows 非法字符
- 目标: `Cfile::create` — `src/file/file.cpp:398`
- 层次: 名称 / 合法性
- 现状: 创建与重命名前不校验名称（file.cpp:398、427）：Windows 的 `<>:"|?*`、控制字符、结尾 `.`/空格都会被系统特殊处理（`a.` 落盘为 `a`，`a:b` 变成 ADS），POSIX 只禁 `/` 与 `\0`，而代码一套走两平台。
- 建议: 平台化校验函数，创建/重命名前统一调用。
- 方案: `#if WINDOWS_OS` `int InvalidNameReason(const std::wstring& name, std::string* why);`：逐字符查 `<>:"/\|?*` 与 `<0x20`，检查结尾 `.`/空格与保留名（O-076）；
  POSIX 只查 `/`（`std::string` 天然不含内嵌 `\0`）；
  命中返回 `EINVAL` 并输出原因；`--force` 不跳过校验。
- 收益: 不再"成功创建了另一个名字"；跨平台行为可预期。
- 风险: 低 · P1
- 参考: [S03] 命名约定与保留字符；[S01] `/` 与 NUL

### O-107 create：NTFS 备选数据流
- 目标: `Cfile::create` — `src/file/file.cpp:404`
- 层次: 元数据 / NTFS 流
- 现状: 路径里的 `:` 会被 Windows 当流名：`create("a.txt:secret")` 建的是 ADS，`is_exist` 能打开，但 `FindFirstFile`/`GetFileAttributesW` 看不到它，`rm` 删文件时流一并消失。
- 建议: 明确 ADS 策略：默认禁止（按非法字符拒绝），需要时提供显式 `--stream=name`。
- 方案: 默认把含 `:` 的路径（盘符后第 2 个字符位置除外）判为非法（O-106）；
  `--stream` 时用 `CreateFileW(L"file.txt:stream", ...)` 并记录；
  `list --streams` 用 `FindFirstStreamW`/`FindNextStreamW` 枚举；删除流用 `DeleteFileW(L"file.txt:stream")`；`is_exist` 四态里增加"只有流存在"的区分。
- 收益: 不产生"看不见的文件"；需要时能力显式可见。
- 风险: 中 · P2
- 参考: [S03] 文件流（ADS）、FindFirstStreamW

### O-108 find_relpace：路径穿越防护
- 目标: `Cfile::find_relpace` — `src/file/file.cpp:329`
- 层次: 路径 / 安全边界
- 现状: `dir` 直接来自 argv（file.cpp:662-664），`find_relpace` 枚举后把每个路径交给 `func`→`Creplace::replace`（file.cpp:376、380）原地写回；全程没有"目标仍在 `dir` 子树内"的校验（CWE-22）。
- 建议: 引入显式 root，写入前校验规范化后的目标仍在 root 之下；跟随链接时用 `RESOLVE_BENEATH` 语义。
- 方案: `rc = weakly_canonical(dir)`；
  对每个待写路径 `p = weakly_canonical(victim)`，`p.string().rfind(rc.string() + kSep, 0) != 0` 则跳过并报告；
  Linux 更严格：`openat2(rootfd, rel, {.resolve = RESOLVE_BENEATH | RESOLVE_NO_SYMLINKS})`；Windows 用 `PathCchCanonicalizeEx` 后做前缀比较（注意大小写，见 O-102）；`fr` 先 `--dry-run` 打印待改清单。
- 收益: 批量替换不会写到 root 之外；越界路径有报告而非静默修改。
- 风险: 高 · P2
- 参考: [S39] CWE-22；[S02] openat2(2)；[S03] 规范化与大小写

### O-109 Cpath：元数据 API 缺口
- 目标: `Cpath`（类接口）— `src/path/path.h:17`
- 层次: 元数据 / API 能力
- 现状: `Cpath` 只有 `push_back`/`list`/`display`/`execute`（path.h:17），没有 `stat`；`Cfile` 唯一大小来源是 `f_size`（file.cpp:96-112，`size_t` 返 -1 哨兵），时间/权限/属主全不可得。
- 建议: 增加统一 `FileStat` + 一次 `stat` 取全字段，供 `list -l`、`--newer`、类型判定共用。
- 方案: 定义 `struct FileStat { enum class Kind {file,dir,symlink,fifo,socket,chr,blk,other} kind; uint64_t size; int64_t mtime_ns, atime_ns, ctime_ns; uint32_t mode; uint32_t uid, gid, nlink, dev, ino; bool reparse; }; int stat_path(const char* p, FileStat& st, SymlinkMode m = SymlinkMode::Follow);`
  POSIX：`stat`/`lstat`（或 `fstatat(...,AT_SYMLINK_NOFOLLOW)`）；
  Windows：`GetFileAttributesExW` 取大小/时间/属性，`CreateFileW(...FILE_FLAG_BACKUP_SEMANTICS)`+`GetFileInformationByHandle` 取 `nFileIndex*`/`nNumberOfLinks`，属主走 `GetNamedSecurityInfoW`（O-113）。
- 收益: 时间戳/权限/属主/链接数一次可得；`list -l` 与筛选有数据源；`is_exist` 系列不再各自发明探测方式。
- 风险: 中 · P1
- 参考: [S01] stat/lstat；[S03] GetFileAttributesExW、GetFileInformationByHandle；[S02] fstatat(2)

### O-110 push_back：类型判定缺载体
- 目标: `Cpath::push_back` — `src/path/path.cpp:101`
- 层次: 元数据 / 类型
- 现状: `push_back(dir_t*, file_t*, int)`（path.cpp:101、path.h:17）只有名字没有类型，`name_list` 只能存字符串；类型在 `list` 里判过又丢，`Cfile` 没有 `is_dir/is_file`（file.h:30-31）。
- 建议: 条目结构携带 `EntryKind`，类型判定集中为一处。
- 方案: `enum class EntryKind { none, file, dir, symlink, junction, fifo, socket, chr, blk, other }; EntryKind ClassifyKind(const FileStat&, SymlinkMode);`（复用 O-109）；
  `push_back` 改收 `Entry`；
  `Cfile` 增加 `is_dir/is_file/is_link` 薄封装；`Cpath::list`、`Cfile::compare/different/read`、`rm_tree` 都改 `switch (kind)`；`list -l` 首字符 `d/-/l/j/p/s/c/b`。
- 收益: 类型分支集中一处；目录/特殊文件不再进文件读取路径。
- 风险: 低 · P1
- 参考: [S01] S_IS*；[S03] FILE_ATTRIBUTE_*；[S36] file_type()

### O-111 find：时间戳输出与筛选
- 目标: `Cfile::find` — `src/file/file.cpp:315`
- 层次: 元数据 / 时间
- 现状: `find`/`list` 不输出任何时间：Windows 侧 `WIN32_FIND_DATA` 的 `ftLastWriteTime` 取到了却没用到（path.cpp:113-167 只用了名字与 `nFileSize*`），Linux 侧根本没取；也没有"比某时间新"的过滤。
- 建议: `list -l` 输出 mtime，`find` 支持 `--newer FILE` 与时间窗。
- 方案: 由 `FileStat.mtime_ns`（O-109）提供；
  格式化用 `gmtime_r`/`FileTimeToSystemTime`，输出 RFC3339（本地时区标注偏移）；
  筛选 `struct TimeFilter { int64_t newer_than_ns, older_than_ns; };`，`--newer <file>` 以该文件 mtime 为基准；大目录逐项 `stat` 需批量化与限流，端到端时间受最慢一项支配（尾延迟）。
- 收益: 可按时间筛文件；`-l` 输出信息完整可审计。
- 风险: 中 · P2
- 参考: [S01] stat 的时间字段；[S03] FILETIME；[S40]

### O-112 display：权限位与 ACL
- 目标: `Cpath::display` — `src/path/path.cpp:248`
- 层次: 元数据 / 权限
- 现状: 不取权限：Linux 侧没 `stat` 就没有 mode，Windows 侧只有 `dwFileAttributes` 且只用了 DIRECTORY 位（path.cpp:147）；`list -l` 无法显示 `-rw-r--r--` 或属性字母，`create` 的权限也无从核对。
- 建议: `FileStat.mode` 渲染为 rwx 串，Windows 渲染属性字母串；ACL 摘要作为可选 `-Z`。
- 方案: POSIX：`st_mode` → 9 字符 rwx（含 setuid/setgid/sticky 的 s/S/t/T）；
  Windows：属性位映射 `R/H/S/A/D`，DACL 摘要用 `GetNamedSecurityInfoW(SE_FILE_OBJECT, DACL_SECURITY_INFORMATION)` + `GetEffectiveRightsFromAclW`；
  `list -l` 每行 `mode links owner size mtime name`；`--numeric` 时 owner 打 uid/gid。
- 收益: 权限可见；`create` 的权限可与 umask 对照验证。
- 风险: 中 · P2
- 参考: [S01] st_mode 与 umask；[S03] 文件属性与安全描述符

### O-113 list：属主与组
- 目标: `Cpath::list` — `src/path/path.cpp:165`
- 层次: 元数据 / 属主
- 现状: `filesize` 计算出来后只被注释掉的打印使用（path.cpp:165-167），属主与组完全没有采集；`doc/file/file.txt` 对标的 `fileowner/filegroup/chown/lchown` 在本包没有对应能力。
- 建议: `FileStat` 增加 uid/gid，`list -l` 显示名字而非数字，并提供缓存。
- 方案: POSIX：`getpwuid_r`/`getgrgid_r` 带本地缓存（避免每项触发 NSS/域查询）；
  Windows：`GetNamedSecurityInfoW(OWNER_SECURITY_INFORMATION|GROUP_SECURITY_INFORMATION)` + `LookupAccountSidW`；
  跨域/断网时查询可能超时，需一次性缓存 + `--numeric` 跳过解析。
- 收益: 属主可见；大目录下避免 NSS/域查询放大。
- 风险: 中 · P2
- 参考: [S01] st_uid/st_gid；[S03] LookupAccountSidW

### O-114 rm：硬链接计数与删除语义
- 目标: `Cfile::rm` — `src/file/file.cpp:414`
- 层次: 元数据 / 链接计数
- 现状: `remove()` 只返回成功/失败（file.cpp:414-418），`st_nlink` 不可得，无法提示"删除的只是 N 个硬链接之一"；Windows `DeleteFileW` 同理；`compare` 对同一 inode 的两个名字会做全量读。
- 建议: 暴露 `nlink` 与 `(dev,ino)`（Windows 用 `(volume, fileId)`），删除前提示链接数。
- 方案: `FileStat` 增 `nlink` 与 `(dev, ino)`（O-109）；`rm` 在 `nlink > 1` 时打印提示但照常删除；
  `compare` 入口先比 `(dev,ino)`，相等直接 0（省两次全量读）；
  Windows 用 `GetFileInformationByHandle` 的 `nNumberOfLinks`、`dwVolumeSerialNumber`、`nFileIndexHigh/Low`，枚举硬链接用 `FindFirstFileNameW`（需 `CreateFileW(FILE_FLAG_BACKUP_SEMANTICS)`）。
- 收益: 删除前可见硬链接数；同一 inode 的比较从 O(size) 降到 O(1)。
- 风险: 中 · P2
- 参考: [S01] st_nlink/st_ino；[S03] GetFileInformationByHandle、FindFirstFileNameW

### O-115 list：junction 与符号链接目标
- 目标: `Cpath::list` — `src/path/path.cpp:149`
- 层次: 元数据 / 链接类型
- 现状: Windows 把重解析点当普通目录打成 `<DIR>`（path.cpp:149），POSIX 只按 `DT_DIR`/`DT_LNK` 分开（path.cpp:59）；没有 `readlink`，看不到链接目标，也分不出 junction 与 symlink。
- 建议: 暴露链接类型与目标，`list -l` 输出 `name -> target`。
- 方案: POSIX：`readlinkat(fd, name, buf, size)`（不补 `\0`，按返回长度扩容重试）；
  Windows：`CreateFileW(..., FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_BACKUP_SEMANTICS, ...)` + `DeviceIoControl(FSCTL_GET_REPARSE_POINT)`，按 `IO_REPARSE_TAG_MOUNT_POINT`/`IO_REPARSE_TAG_SYMLINK` 区分 junction 与 symlink；
  `rm` 默认删链接本身（与 O-063 的 NoFollow 一致）。
- 收益: 链接指向可见；删除语义明确，不误删目标树。
- 风险: 中 · P2
- 参考: [S02] readlink(2)、symlink(7)；[S03] FSCTL_GET_REPARSE_POINT、IO_REPARSE_TAG_*

### O-116 display：列对齐、单位与列头
- 目标: `Cpath::display` — `src/path/path.cpp:253`
- 层次: 列表输出 / UX
- 现状: `display()` 逐条 `display(*it)`，每行一个裸路径（path.cpp:248-258）：无列头、大小与对齐；`push_back` 打印用 `printf`（path.cpp:38）而 Windows 用 `_tprintf`，格式两套。
- 建议: 定义 `-l` 长格式（mode/links/owner/size/mtime/name），大小加 human-readable 后缀并右对齐。
- 方案: `struct RenderOptions { bool long_format = false; bool human = false; bool no_header = false; bool si = false; };`；
  `HumanSize(uint64_t)` 输出 `1.5K/2.3M/4.0G`（1024 进制，`--si` 切 1000 进制）；
  按列计算最宽值后 `std::setw` 右对齐大小列、左对齐名字列；列头 `MODE LINKS OWNER SIZE TIME NAME`；纯名单输出保持一列。
- 收益: 输出可读、可按列 grep；两平台格式一致。
- 风险: 低 · P2
- 参考: [S03] 目录列举输出惯例；[S36]

### O-117 display：树形与 JSON 输出
- 目标: `Cpath::display` — `src/path/path.cpp:250`
- 层次: 列表输出 / 结构化
- 现状: `name_list` 只存拼接后的字符串（path.h:7、path.cpp:104），类型/大小/层级信息在 `push_back` 前就丢了，因此无法输出树形缩进或 JSON；`find`/`fr` 的机器消费只能解析行文本。
- 建议: 先物化 `Entry` 向量（含 depth/kind/size），再由 renderer 输出 plain/tree/json 三种。
- 方案: `struct Entry { std::string path, name; EntryKind kind; uint64_t size; int64_t mtime; int depth; }; enum class Render { plain, tree, json }; void RenderEntries(const std::vector<Entry>&, Render, std::ostream&);` 遍历时用 `it.depth()`/递归参数填 `depth`；
  `tree` 用 `│  ├─` 前缀；
  `json` 逐项 `{"path":...,"kind":"dir","size":...,"mtime":"..."}` 并对字符串做 JSON 转义；`--json` 时关闭其他输出。
- 收益: 下游可稳定解析；树形无需二次递归。
- 风险: 中 · P2
- 参考: [S36]；[S37] 输出与逻辑分离

### O-118 find：输出缓冲与逐行 flush
- 目标: `Cfile::find` — `src/file/file.cpp:315`
- 层次: 列表输出 / 吞吐
- 现状: 枚举路径的打印用 `std::endl`（path.cpp:57）或逐行 `printf`，`endl` 每行 flush 一次；`display()` 还会再遍历一遍（path.cpp:253）；大目录（10⁵ 项）下输出成为瓶颈。
- 建议: 用 `'\n'` 并关闭 `sync_with_stdio`，或累积缓冲后整块写出。
- 方案: `std::ios::sync_with_stdio(false);` 后不再用 `std::endl`；
  把输出累积到 `std::string`，每 64KB `fwrite`/`write(1, ...)` 一次；
  需要实时可见时用 `--flush` 恢复逐行；JSON 输出保持单流连续（O-117）。
- 收益: 大目录输出 syscall 次数从 O(n) 降到 O(n/64K)；`list`/`fr` 端到端时间可测下降。
- 风险: 低 · P2
- 参考: [S15] 系统调用与拷贝开销；[S37]

### O-119 list_s：成员态缓存与不可重入
- 目标: `Cpath::list_s` — `src/path/path.cpp:226`
- 层次: 路径 / API 状态
- 现状: `list_s`/`list_ws` 依赖成员 `s_url/s_term`（object.h:239-242）作隐式输入再转发（path.cpp:226-231），而 `list(char*,char*)` 会覆盖这些成员（path.cpp:217-218）；对象带隐藏状态。
- 建议: 去掉成员缓存，枚举函数改成纯函数；`list_s`/`list_ws` 收敛或标记废弃。
- 方案: 删除 `s_url/s_term/ws_url/ws_term` 的路径缓存用途；
  签名收敛为 `ListResult list(const std::filesystem::path& dir, const std::string& pattern, const ListOptions&);`；
  `list_s()` 保留无参重载时直接返回 -1 并在头部注释标 deprecated；`#if WINDOWS_OS` 的 `list(char*,char*)` 只做编码转换后转调。
- 收益: 对象无隐藏状态、可重入可并发；测试可直接构造参数。
- 风险: 低 · P2
- 参考: [S37] 无状态接口；[S38]

### O-120 compare：入口元数据前置校验
- 目标: `Cfile::compare` — `src/file/file.cpp:437`
- 层次: 元数据 / 前置条件
- 现状: 先 `f_size` 两次再构造两个 `Cfile` 读盘（file.cpp:437-443）：两个都不存在的文件各返回 `(size_t)-1`，大小"相等"后进入读盘，`size` 皆 0、循环零次 → 返回 0 误判相等。
- 建议: 比较前先 `stat` 两侧并校验 `kind==file`，把大小与 `(dev,ino)` 判定前置于读盘。
- 方案: `FileStat a, b; if (stat_path(l,a)!=0 || stat_path(r,b)!=0) return -1; if (a.kind != FileStat::Kind::file || b.kind != FileStat::Kind::file) return -1; if (a.size != b.size) return 1; if (a.dev==b.dev && a.ino==b.ino) return 0;`
  之后才进入读盘比较；
  `f_size` 的 `size_t` 哨兵问题归 P1 区处理，本条只做元数据门禁。
- 收益: 目录/特殊文件不再被当文件读；绝大多数不等文件在读盘前就返回。
- 风险: 低 · P2
- 参考: [S01] stat 与 S_ISREG；[S03] GetFileAttributesExW；[S16]
