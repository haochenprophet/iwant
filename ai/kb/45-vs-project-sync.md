# 45 Visual Studio 工程同步（winIwant）

> 文档：[doc/winIwant/01-vs-project-sync.md](../doc/winIwant/01-vs-project-sync.md)
> 工具：`ai/tools/vs_project_sync.py`；门禁：`python ai/tools/vs_project_sync.py --check`
> 目标：Windows VS IDE 打开 `winIwant/winIwant.sln` 或 `winIwant/winIwant-vs2022.sln` 能看到 `src/` 全部源文件。

## 1. 问题

多轮开发后，`winIwant/winIwant/winIwant.vcxproj`（及字节一致的 `winIwant-vs2022.vcxproj`）只收录了
6,270 个 `src/` 条目，缺 638 个近期新增/遗留文件（`keywords` 300、`cstdio` 78、`code` 77、`wchar` 45、
`iwant` 27、`algorithm` 18、`file`/`http`/`path` 各 10 等）；`.filters` 还缺 `object_expr.cpp` 及
`libc`/`wchar` filter 定义。`winIwant/file/file/file.vcxproj` 的 `.filters` 缺 11 条新 file 条目。

## 2. 结果

- 主工程 `src/` 条目 6,270 → **6,908**（`ClCompile` 3,383 / `ClInclude` 3,583 / `None` 94，另有
  `Text` 1 / `Library` 4；总计 7,065）；`filters` 同步到 7,065 条，新增 `libc`、`wchar` filter。
- 主工程现有 38 个 `.i` 动作表（本次补 17 个）、54 个 `Makefile`（本次补 7 个）、
  `keywords_factory.inc`（`ClInclude`）；并补齐 `file` 工程缺的 11 条 filters。
- `winIwant.vcxproj` 与 `winIwant-vs2022.vcxproj`（及 filters）保持字节一致；两个 `.sln` 不需要改
  （sln 只引用工程 GUID，不枚举源文件）。
- `winIwant/file/file.sln` 是 `FILE_TEST=1` 的 Cfile 独立工程，源列表保持其依赖快照；本次保证
  `src/file` 全覆盖并修正 filters，不并入全库。
- 新增 `ai/tools/vs_project_sync.py`：幂等补条目；`--check` 校验源文件全覆盖、item 类型、
  filters 双向一致、filter 定义、重复项、XML 可解析及两个主工程变体一致。

## 3. 验证

本机（Linux，无 MSVC）实测：

```text
python ai/tools/vs_project_sync.py --check
vs_project winIwant/winIwant/winIwant.vcxproj: items=7065 src=6908
vs_project winIwant/winIwant/winIwant-vs2022.vcxproj: items=7065 src=6908
vs_project winIwant/file/file/file.vcxproj: items=720 src_file=17
vs_project_sync=ok projects=3
```

并已用 `xml.etree.ElementTree` 解析全部 5 个工程/filters 文件；Windows MSVC 实际编译需在 Windows
打开解决方案验证（本环境无 VS/MSVC）。后续新增/删除 `src/` 文件后先跑同步器再提交工程文件。
