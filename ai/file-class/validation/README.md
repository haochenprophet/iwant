# validation —— 真实 `src/file` 的可编译验证壳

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
| `build.ps1` | 用 Zig 自带 clang/libc++ 编译 `src/file/*.cpp` + `src/memory/myMemory.cpp` + 桩 |
| `smoke.ps1` | 60 项端到端断言（真实 CLI 行为，含第二轮边界回归 + 第三轮安全回归） |
| `security.ps1` | 12 项安全回归（缺失文件、巨大偏移、时间溢出、超长路径、grep 内存上限、临时文件残留） |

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
- 一致性：`python ai/file-class/tools/file_action_check.py` → 73 枚举 / 72 表行 / 72 派发引用，`errors=0`。

## 桩的边界（哪些结论不能从这里得出）

1. `list`/`find`/`fr`/`replace`/`insert`/`crc`/`md5`/`different` 仍走旧实现，但依赖被桩替换 → 只验证"派发正确"，不验证这些旧功能的真实行为。
2. 桩 `Cpath` 不做真实目录枚举，`list` 只输出 `stub:Cpath::list(...)`。
3. 只在 Windows 上编译运行；`#if LINUX_OS` 分支已用 `x86_64-linux-musl` 交叉**编译** 6/6 通过（仅类型/头文件检查，未运行）。
4. 没有链接 `object/object.cpp` 的真实实现（它依赖 3000+ 头文件与 mysql），因此 `Object` 的家族树、信号、`dispatch_cmd` 未覆盖。
5. 与产品构建的差异：产品用 MSVC（`winIwant/file/file.vcxproj`，Unicode 字符集）或 g++ `gnu++11`；桩构建用 clang `c++11` + ANSI Win32 API。
