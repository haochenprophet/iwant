# path-class 01 — 路径类库设计与第 1 轮实现

> 循环目标：在 `src/path` 建成覆盖 Windows/POSIX/URL/URI/FTP/文件系统的路径类库，
> 保持旧 `Cpath` 接口兼容，并用 `ai/path-class/validation` 做双参照验证。
> 本文按轮次增量更新；矩阵见 `ai/path-class/path_matrix.json`。

## 1. 架构决策

| 决策 | 理由 |
| --- | --- |
| 旧 `Cpath` 的 `list/list_s/execute/push_back` 保留 | `src/file`、`src/code` 等包仍依赖这些接口，不能破坏 |
| 新增纯函数 worker：`CpathParse`（解析）、`CpathUrl`（URL↔路径）、`CpathMatch`（匹配） | 纯文本、无 I/O、可离线测试；与文件系统解析解耦 |
| 文件系统 worker：`CpathFs`（canonical/expand/is_within） | OS 调用集中在一处，便于平台分支与权限测试 |
| URL/URI 复用 `src/uri` | `Curi` 已是完整 RFC 3986 解析器（`uri.h:22-100`），`CuriCodec` 提供 path/query 编解码（`uri_codec.h:25-67`），路径库只做桥接 |
| `Cpath` 增加动作表 + `deal_cmd/do_action` | 与 file/uri 包同构的 CLI 形态，可独立 `path_cli.exe` 验证 |

## 2. 第 1 轮：`CpathParse` 基础解析

新增 `src/path/path_parse.h/.cpp`（`path_parse.cpp` 约 470 行）：

| API | 语义 | 验证 |
| --- | --- | --- |
| `detect(path)` | 自动判定 windows/posix（drive、`\\` 前缀、反斜杠） | smoke：10 个用例 |
| `is_url(path)` | scheme 语法判定（RFC 3986）；单字母 scheme 视为 Windows 盘符，不算 URL（`C:\\a` → false） | smoke：9 个用例 |
| `is_absolute/is_relative` | Windows：drive+分隔符 / rooted `\x` / UNC；POSIX：`/` | 与 `ntpath.isabs`/`posixpath.isabs` 对照 20 例 |
| `split(path, parts)` | root/drive/unc/extended/absolute/comps/base/ext | smoke 字段断言 |
| `root(path)` | `C:\`、`\\server\share\`、`\\?\C:\`、`/`、`//` | smoke 8 例 |
| `components(path)` | 根之后的组件（跳过空组件与 `.`，保留 `..`） | smoke 7 例 |
| `dirname/basename/ext/stem` | 与 ntpath/posixpath 同形的词法切分 | 与 `ntpath.dirname/basename/splitext`、`posixpath.*` 对照 60 例 |
| `to_separator(path, sep, flavor)` | 两类分隔符统一（Windows）；POSIX 下反斜杠是字面量 | smoke 3 例 |

实现细节（与参照库对齐的关键点）：
- Windows `dirname` 保留原字符串的分隔符风格（`C:/a\b.txt` 的 dirname 是 `C:/a`，与 `ntpath` 一致），
  只在 `root()` 输出里规范化为反斜杠；
- UNC 根 `\\server\share` 的 `basename` 为空、`dirname` 为自身（与 `ntpath` 的 UNC 根语义一致）；
- 扩展长度前缀 `\\?\`、设备前缀 `\\.\` 被识别为 `extended` 标志并保留在 root 中；
- POSIX `//` 被视为特殊根（与 `posixpath` 一致），组件切分跳过空组件与 `.`。

## 3. 验证结果（第 1 轮）

```text
[build] ok: ai/path-class/validation/path_test.exe   # 0 warning
SMOKE pass=137 fail=0
```

- Windows 用例 11 条路径 × 5 项（abs/dirname/basename/ext/stem）与 `ntpath` 逐项相等；
- POSIX 用例 9 条路径 × 5 项与 `posixpath` 逐项相等；
- detect/root/components/split/separator 为显式契约表（文档即契约）。

## 4. 后续

轮 2 起按矩阵推进：normalize/join/relative → Windows 专项 → POSIX 专项 → URL/URI → FTP/HTTP
→ 文件系统解析 → 通配匹配与旧 `Cpath` 修复 → 动作表/CLI → 全量收口。
