# demo —— 可直接运行的 file-class 自测包

> 这里的 `file.exe` **由真实 `src/file/*.cpp` 编译**（`file.cpp` + 5 个新 worker + `myMemory.cpp`）。
> 旧依赖（`Cpath`、`Creplace`、`Cinsert`、`Ccrc`、`Cmd5`、`Ctext_line`）在编译时用最小桩替换，
> 所以 `list/find/replace/insert/crc/md5/different` 这类**旧命令**只能验证派发，不能验证真实行为；
> 新增的 29 条命令与 12 处修复都是真实代码在跑。

## 文件

| 文件 | 说明 |
| --- | --- |
| `file.exe` | 真实 `src/file` 代码编译产物（C++11，clang/libc++，0 warning） |
| `test_file.bat` | 39 项端到端自测（8 组），带 PASS/FAIL 统计与退出码 |
| `README.md` | 本文件 |

## 怎么跑

双击 `test_file.bat`（结束时按任意键关闭），或在命令行：

```bat
cd /d E:\github\iwant\doc\file\file-class\demo
test_file.bat            :: 跑全部 39 项，结束暂停
test_file.bat nopause    :: 跑全部 39 项，不暂停（适合脚本/CI）
test_file.bat struct     :: 打印 72 条动作的命令表
```

退出码：`0` 全部通过；`1` 有失败。脚本会在 `demo\work\` 里建临时文件，结束后自动删除。

## 它测了什么（39 项）

| 组 | 覆盖 |
| --- | --- |
| 1 | `write`（原子写）、`append`、`cat` 区间 `2 3 → cde` |
| 2 | `head/tail` 行数、`wc` 行/词/字节、`od` 十六进制 |
| 3 | `grep` 命中行号、未命中退出码 1 |
| 4 | `stat` 类型/大小、`type`、`chmod` 非法模式被拒、`truncate` 负数被拒/正常截断 |
| 5 | `sha256` 标准向量、`verify`、`checksum` 64 位、`cmp` 相同/不同 |
| 6 | `mkdir -p`、`walk`、`glob`、`du` |
| 7 | `normalize`、`basename`、`dirname`、`ext`、`join`、`realpath`、`temp` |
| 8 | `swap` 负 size、`merge`（空格文件名 / `&` 文件名）、`touch` |

## 退出码说明（cmd 视角）

- 成功：`0`。
- 新命令失败：`1`（例如 `grep` 未命中、`verify` 不匹配、参数非法、文件不存在）。
- 旧的 43 条命令保留原语义：`exist` 存在返回 `1`、`size` 返回**字节数**、`walk/glob` 返回**条目数**——这些是 `set_main_ret(结果值)` 的既有行为，没有改。
- 程序出口已把内部负值（`-1`）映射为 `1`，因为 cmd 的 `if errorlevel` 按有符号比较，`-1` 检测不到。

## 不能从这里得出的结论

1. `list/find/fr/replace/insert/crc/md5/different` 的真实行为（被桩替换）。
2. Linux 运行行为（POSIX 分支只做过 `x86_64-linux-musl` 交叉编译，6/6 通过）。
3. 真实工程构建（`winIwant` 那套需要 VS2022 + Windows SDK + mysql，本机没有 SDK）。

## 重新构建

```powershell
# 需要 Python + 网络首次安装 ziglang（约 100 MB）
powershell -File E:\github\iwant\ai\file-class\validation\build.ps1
Copy-Item E:\github\iwant\ai\file-class\validation\file_class_test.exe .\file.exe -Force
```

更完整的说明见 [`../../../../ai/file-class/validation/README.md`](../../../../ai/file-class/validation/README.md) 与
[`../11-implementation-log.md`](../11-implementation-log.md)。
