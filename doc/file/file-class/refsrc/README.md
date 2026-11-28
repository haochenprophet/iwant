# refsrc —— file-class 优化的可编译参考实现

> 一句话：把 `src/file` 里最要紧的改造（RAII 句柄、显式错误、流式 I/O、原子替换、BITn 命令表、真实退出码）
> 写成一个能编译、能测试、能对照的最小实现，用来验证 `doc/file/file-class/07-optimizations/` 的方案不是纸上谈兵。

## 1. 文件

| 文件 | 行数 | 角色 |
| --- | ---: | --- |
| `fs_core.h` / `fs_core.cpp` | 166 / 709 | `Status`/`Result`、`FileHandle`（move-only）、`ByteRange`、`read_all`/`write_file`/`write_atomic`/`copy_file`/`same_content`、`file_info`/`link_info`/`path_exists`、路径工具、`sync_directory`/`replace_file`；Win32 与 POSIX 双分支 |
| `fs_hash.h` / `fs_hash.cpp` | 39 / 208 | 流式 CRC32C（Castagnoli）与 SHA-256（FIPS 180-4），`hash_file` 分块读取 |
| `fs_text.h` / `fs_text.cpp` | 35 / 195 | 行切分、二进制安全的 `find_bytes`（`memchr`+`memcmp`）、Myers O(ND) 行级差分 |
| `file2_action.h` / `.i` | 41 / 48 | `FileAction`（全部 `BITn`）+ 17 行命令表（名称/别名/usage/help） |
| `file2.h` / `file2.cpp` | 66 / 621 | `Cfile2`：`deal_cmd`/`run`/`parse_options`/`execute`；退出码 0/1/2/3/4 |
| `main.cpp` | 9 | `return app.deal_cmd(argc, argv);` |
| `tests/smoke.ps1` | 170 | 44 项端到端断言（含 SHA-256/CRC32C 已知向量、原子写残留检查） |
| `Makefile` | 17 | POSIX 构建（`g++ -std=c++17`） |
| `build_msvc.bat` | 17 | 原始 MSVC 构建脚本（需 Windows SDK；本机缺 SDK 未能使用） |

合计 2137 行（不含测试脚本）。

## 2. 命令

```
read|cat <file> [--offset N] [--length N] [--hex] [--json]
cut <source> <output> [--offset N] [--length N]
copy|cp <src> <dst> [--no-atomic]
create|touch <file>
remove|rm <file>        delete|del <file>      (同 remove)
rename|mv <old> <new>
exist|ex <path>                                (存在 0 / 不存在 2)
size|sz <file> [--json]
hash|digest <file> [--algo sha256|crc32c] [--json]
compare|fc <left> <right> [--json]             (相等 0 / 不同 4)
diff|different <left> <right> [--max-edits N] [--out FILE] [--json]
search|find <file> <needle> [--json]           (命中 0 / 未命中 2)
list|ls [dir] [--json]
merge <output> <input> [input ...]             (无 shell，原子替换)
help [command]        version
```

全局选项：`--json`、`--dry-run/-n`、`--quiet/-q`、`--verbose/-v`、`-h/--help`、`-V/--version`。
退出码：`0` 成功、`1` 用法错误、`2` 不存在、`3` I/O 错误、`4` 比较结果不同。

## 3. 构建与测试

### 3.1 本机验证用的方式（Zig 自带 C++ 工具链；本机无 Windows SDK）

```powershell
# 一次性准备（已安装则跳过）
python -m pip install --target E:\github\iwant\ai\file-class\tools\deps -i https://pypi.tuna.tsinghua.edu.cn/simple ziglang

$env:PYTHONPATH='E:\github\iwant\ai\file-class\tools\deps'
cd doc\file\file-class\refsrc
python -m ziglang c++ -std=c++17 -O2 -Wall -Wextra -o file2.exe fs_core.cpp fs_hash.cpp fs_text.cpp file2.cpp main.cpp

# 冒烟测试
powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\smoke.ps1
```

实测：编译 0 error / 0 warning；44/44 断言通过。

### 3.2 Linux / macOS

```bash
make            # g++ -std=c++17；g++ < 9 需加 LDLIBS=-lstdc++fs
./file2 --help
```

交叉编译验证（仅编译，不运行）：

```bash
python -m ziglang c++ -target x86_64-linux-musl -std=c++17 -c fs_core.cpp -o fs_core.linux.o
# 5 个编译单元全部通过
```

### 3.3 MSVC（需已安装 Windows SDK）

```bat
build_msvc.bat
```

## 4. 设计不变量（改动时不要破坏）

1. **所有 I/O 走 `FileHandle`**，不得出现裸 `FILE*`/`open`；句柄析构必关，禁止拷贝。
2. **失败必须返回 `Status`**，不得用 `-1`/`0` 兼作"结果值"；库层禁止 `printf`/`cout`。
3. **写文件默认原子**（`write_atomic`/`CopyOptions.atomic=true`）；非原子路径必须显式 `--no-atomic`。
4. **区间统一 `ByteRange` 并 `clamp_range`**；任何 `offset+length` 计算前先裁剪。
5. **哈希流式**：不得把整个文件读进内存再算；分块默认 1 MiB。
6. **查找用 `find_bytes`**：不得假设数据以 `'\0'` 结尾。
7. **动作值 `BITn`**，命令表是唯一派发来源；新增命令只改 `.i` 与 `execute` 的一个 case。
8. **退出码契约**：0/1/2/3/4，`main` 直接返回 `deal_cmd`。

## 5. 已知局限

- 只实现 15 个动作 / 17 个命令词（`Cfile` 43 条）；`replace`/`insert`/`swap`/`find_relpace` 未移植。
- 目录操作仅一级（`std::filesystem`），无递归、无通配；`Cpath` 的 `term` 语义未覆盖。
- 没有 `Object` 基类，因此没有 `my_init`/`action` 位掩码/家族树；这是刻意的（避免把框架债带进样板）。
- POSIX 分支只做过编译验证，未在 Linux 上运行测试。
- `copy` 仍是 1 MiB 缓冲循环，未用 `copy_file_range`/`CopyFileEx`（`O-220`/`O-221` 待做）。
- 差分不输出上下文合并，只有 `-`/`+`/`= ` 三类行；编辑距离上限默认 1024。

## 6. 与文档的对应关系

- 为什么这样改：`../07-optimizations/`（每条含目标、现状证据、方案、收益）。
- 改哪些、什么顺序：`../08-optimization-roadmap.md`。
- 怎么验证：`../09-reference-implementation.md` §4（实测记录）与本文件 §3。
- 缺陷证据：`../05-walkthrough-and-defects.md`。
