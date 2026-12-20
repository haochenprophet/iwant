# 01 Visual Studio 工程同步（winIwant）

> 日期：2026-12-20　范围：`winIwant/` 下的 3 个 `.vcxproj` 与对应 `.filters`。
> 工具：`ai/tools/vs_project_sync.py`（`--check` 门禁）；机器数据见 `ai/kb/45-vs-project-sync.md`。
> 目标：在 Windows 上用 Visual Studio IDE 打开解决方案即可看到并开发 `src/` 下的全部源文件。

## 1. 解决方案与工程

| 解决方案 | 工程 | 用途 |
| --- | --- | --- |
| `winIwant/winIwant.sln` | `winIwant/winIwant/winIwant.vcxproj` | 全代码库工程（VS2015+ 格式，v143） |
| `winIwant/winIwant-vs2022.sln` | `winIwant/winIwant/winIwant-vs2022.vcxproj` | 全代码库工程（VS2022 入口，与 `winIwant.vcxproj` 字节一致） |
| `winIwant/file/file.sln` | `winIwant/file/file/file.vcxproj` | `Cfile` 独立测试工程（`FILE_TEST=1` / `MYSQL_LIB_SUPPORT=0`；源列表只含 `src/file` 及其依赖快照） |

`.sln` 不枚举源文件；源文件清单只存在 `.vcxproj` 与 `.vcxproj.filters` 中。本次更新的是工程文件；
两个 `.sln` 仍指向原工程 GUID，无需改动。

## 2. 本次补齐结果

同步前 `winIwant.vcxproj` 只有 6,270 个 `src/` 条目，缺少最近多轮新增的 638 个源文件，`filters` 也缺少
`object_expr.cpp` 等条目；`file` 工程的 `filters` 缺少 11 条新文件条目。同步后：

| 项目 | 同步前 | 同步后 |
| --- | ---: | ---: |
| 主工程 `src/` 条目 | 6,270 | **6,908** |
| 主工程总条目（含 openssl/mysql/README/库） | 6,427 | **7,065** |
| 主工程 `ClCompile` | 3,088 | **3,383** |
| 主工程 `ClInclude` | 3,264 | **3,583** |
| 主工程 `None`（`.i`/Makefile/`.php`/README） | 70 | **94** |
| 主工程 `Text` / `Library` | 1 / 4 | 1 / 4 |
| `file` 工程条目 | 720 | 720（源文件无缺，补 filters） |

主工程 6,908 个 `src/` 条目构成：

- `ClCompile`：3,382 个 `.cpp`（另含 `openssl applink.c`，合计 3,383）
- `ClInclude`：3,432 个 `.h` + 1 个 `keywords_factory.inc`
- `None`：38 个 `.i` 动作表 + 54 个 `Makefile` + 1 个 `instruction/t.php`

本次新增的 638 个 `src/` 条目按包分布（含 `.h`/`.cpp`/`.i`/`.inc`/`Makefile`）：

| 包 | 数量 | 包 | 数量 | 包 | 数量 |
| --- | ---: | --- | ---: | --- | ---: |
| keywords | 300 | cstdio | 78 | code | 77 |
| wchar | 45 | iwant | 28 | algorithm | 18 |
| file | 10 | http | 11 | path | 10 |
| object | 8 | ftp | 7 | libc | 6 |
| smtp | 7 | socket | 6 | uri | 7 |
| string | 6 | cstdlib | 4 | relation | 4 |
| global | 3 | ctime | 2 | rocket | 1 |

同时补齐：

- 主工程 `filters`：639 条缺失条目（638 个新源文件 + 原缺的 `object/object_expr.cpp`），新增
  `libc`、`wchar` 两个 filter 定义；全部 `src/` 条目均有 package filter。
- `file` 工程 `filters`：11 条缺失条目（5 个新 file worker `.cpp`、5 个 `.h`、`object_expr.cpp`）。
- `winIwant.vcxproj` 与 `winIwant-vs2022.vcxproj`（及对应 filters）保持字节一致。

## 3. 同步工具

`ai/tools/vs_project_sync.py` 是幂等的同步器/门禁：

```bash
python ai/tools/vs_project_sync.py          # 补缺少的源文件与 filter 条目
python ai/tools/vs_project_sync.py --check  # 门禁：缺失/重复/类型错误/XML 错误均返回 1
```

规则：

- 两个主工程：`src/` 下所有文件必须出现；`.cpp`→`ClCompile`，`.h`/`.hpp`/`.inc`→`ClInclude`，
  `.i`/`Makefile`/其他→`None`；保留 openssl/mysql/README/doc/Library 等外部条目。
- 主工程 filters：每个工程条目必须有 filter 条目；`src/` 条目必须有 package filter；使用到的 filter 必须定义；
  `filters` 与工程条目集合双向一致。
- `file` 工程：`src/file` 下所有文件必须出现；其 filters 必须与工程条目一致。
- 写回时保留原文件的 BOM、CRLF 和末尾换行风格。

## 4. 验证与边界

本机（Linux，无 MSVC/VS）已执行并通过：

```text
python ai/tools/vs_project_sync.py --check
vs_project winIwant/winIwant/winIwant.vcxproj: items=7065 src=6908
vs_project winIwant/winIwant/winIwant-vs2022.vcxproj: items=7065 src=6908
vs_project winIwant/file/file/file.vcxproj: items=720 src_file=17
vs_project_sync=ok projects=3
```

并用 `xml.etree.ElementTree` 校验了 5 个工程/filters 文件可解析，确认 `winIwant.vcxproj` 与
`winIwant-vs2022.vcxproj`、两份 filters 字节一致。**Windows 上的 MSVC 实际编译未在本环境执行**，
需在 Windows 打开 `winIwant/winIwant-vs2022.sln` 或 `winIwant/winIwant.sln` 验证构建。

边界：`winIwant/file/file.sln` 是 2024 年加入的 `Cfile` 独立测试工程，其源列表保持当时的依赖快照
（不等同于全代码库工程）；本次只补齐其 `filters` 与 `src/file` 覆盖，不把全库 6,908 个文件并入它。
若以后需要它也具备完整库开发能力，可再单独调整其配置与依赖。
