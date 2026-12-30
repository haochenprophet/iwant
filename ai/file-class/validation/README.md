# validation —— 真实 `src/file` 的可编译验证壳

> **File Tree（2026-12-30）**：新增 `fileTree.cpp` 与 `src/tree` 依赖，验证壳的共享桩升级为 file+tree 超集；
> Linux 主门禁 `python3 ai/file-class/validation/file_tree_check.py`（`--asan` / `--debug` / `--quick` / `--skip-build --exe`）：
> API `TREE_FILE_API pass=333 fail=0`，CLI/差分 `TREE_FILE_CHECK pass=225 fail=0`；模型 fuzz 170/0（quick 76/0，ASan/debug 76/0）；旧命令回归 `FILE_LEGACY pass=63 fail=0`；Windows 分支语法门禁 `FILE_WIN_SYNTAX pass=2 fail=0`。Windows `build.ps1` 同步生成
> `file_class_test.exe` 与 `file_tree_test.exe`（含 `tree_main.cpp`），Windows 分支未在本 Linux 会话实跑。

> 目的：在没有完整 iwant 构建环境（缺 Windows SDK、缺 Linux 工具链、`object/` 依赖 mysql/openssl 等重包）
> 的机器上，**直接编译并运行真实的 `Cfile::deal_cmd`**，验证 2026-11-28 新增的 29 条命令与 12 处修复。
>
> 这里只有"桩"和测试，**不是产品代码**；产品代码在 `src/file/`。

## 组成

| 文件 | 作用 |
| --- | --- |
| `stub/object/object.h` | 最小 `Object`/`Ccmd`/`Udata`（够 `file.cpp` 与 worker 编译） |
| `stub/output/display.h`、`stub/algorithm/*`、`stub/math/*`、`stub/path/path.h`、`stub/text/text_line.h` | 被 `file.cpp` 引用的旧依赖的桩声明 |
| `stub_impl.cpp` | 桩实现：`Object` 的动作表查找/帮助/`get_cmd`、`Cdisplay`、`Cpath`、`Ctext_line`、`Creplace`、`Cinsert`、`Ccrc`、`Cmd5` |
| `harness_main.cpp` | `Cfile f; f.deal_cmd(argc,argv); return f.main_return_value;` |
| `build.ps1` | 用 Zig 自带 clang/libc++ 编译 `src/file/*.cpp` + `src/tree/*.cpp` + `src/memory/myMemory.cpp` + 共享桩；产出 `file_class_test.exe` 与 `file_tree_test.exe` |
| `smoke.ps1` | 60 项端到端断言（真实 CLI 行为，含第二轮边界回归 + 第三轮安全回归） |
| `security.ps1` | 12 项安全回归（缺失文件、巨大偏移、时间溢出、超长路径、grep 内存上限、临时文件残留） |
| `tree_main.cpp` | File Tree 验证入口：`--api-selftest <dir>` 跑 `CfileTree` API 自测；否则调用真实 `Cfile::deal_cmd` |
| `file_tree_check.py` | **File Tree 主门禁（Linux）**：编译 `tree_main.cpp` + `src/file` + `src/tree`，跑 API + CLI + Python 差分 + 特殊名称/深链/不可读/符号链接/管理操作；支持 `--asan`、`--debug` |
| `file_win_syntax_check.py` | **Windows 分支语法门禁（Linux 宿主）**：用最小 Win32 stub 头 + `WINDOWS_OS=1` 编译 `fileTree.cpp`/`file.cpp`（仅语法/类型检查，不运行 Windows 二进制） |
| `file_tree_bench.py` | **File Tree 性能基准**：`-O2` 构建；2k/20k 文件树与 120/500 层深链；API build/hash/find/copy/check/render/json/stats 与 CLI 计时；`--quick`、`--json-out` |
| `file_tree_fuzz.py` | **File Tree 模型差分 fuzz**：随机树 + 随机管理操作/符号链接越权/`check --live`/JSON 对照 + 随机 CLI 参数；`--quick`、`--asan`、`--debug`、`--seed` |
| `file_legacy_check.py` | **旧 file 命令 POSIX 回归**：`smoke.ps1`/`security.ps1` 断言的 Linux 移植（63 项），确认 File Tree 改动不回归旧 CLI |

## 构建与运行

```powershell
cd ai\file-class\validation
powershell -NoProfile -ExecutionPolicy Bypass -File .\build.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File .\smoke.ps1
```

首次构建会通过 pip 把 `ziglang` 装到 `ai/file-class/tools/deps`（约 100 MB，仅验证用，可随时删除）。

## 实测结果（2026-11-28）

- 编译：`-std=c++11 -Wall -Wextra`，**0 warning**，产物 `file_class_test.exe`。
- 行为：**60 PASS / 0 FAIL**（含第三轮安全回归：缺失文件 `compare/different` 返回错误、`cut/swap/cat` 巨大偏移被拒、`times` 超范围被拒、`normalize` 300 段被拒；以及第二轮回归：`merge` 输出=输入不丢数据、`chmod` 非法模式被拒、`head/tail 0` 为空、`glob` 默认 `*`、`list/du` 默认 `.`、junction 目录不递归）。
- 可直接运行的成品包（`file.exe` + `test_file.bat` 39 项）：`doc/file/file-class/demo/`。
- 一致性：`python ai/file-class/tools/file_action_check.py` → 74 枚举 / 73 表行 / 73 派发引用，`errors=0`。

## 桩的边界（哪些结论不能从这里得出）

1. `list`/`find`/`fr`/`replace`/`insert`/`crc`/`md5`/`different` 仍走旧实现，但依赖被桩替换 → 只验证"派发正确"，不验证这些旧功能的真实行为。
2. 桩 `Cpath` 不做真实目录枚举，`list` 只输出 `stub:Cpath::list(...)`。
3. `build.ps1`/`smoke.ps1`/`security.ps1` 以 Windows 为目标（本会话无法执行）；File Tree 的 Linux 验证见 `file_tree_check.py`（真实 `src/file` + `src/tree`，normal/ASan/`_GLIBCXX_DEBUG` 全绿）。
4. 没有链接 `object/object.cpp` 的真实实现（它依赖 3000+ 头文件与 mysql），因此 `Object` 的家族树、信号、`dispatch_cmd` 未覆盖。
5. 与产品构建的差异：产品用 MSVC（`winIwant/file/file.vcxproj`，Unicode 字符集）或 g++ `gnu++11`；桩构建用 clang `c++11` + ANSI Win32 API。
