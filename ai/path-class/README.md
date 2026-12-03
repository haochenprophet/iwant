# path-class：把计算机体系里的“路径”做成一个类库

> 目标：在保留旧 `Cpath` 接口（`src/file` 等包仍在使用 `list/list_s/execute`）的前提下，
> 把路径能力补成完整类库——Windows 路径、POSIX 路径、UNC/扩展长度、URL/URI 路径、
> FTP 路径、文件系统解析、通配匹配——并用 `ai/path-class/validation` 与 Python
> `ntpath`/`posixpath` 做双参照验证。

## 1. 现状（侦察结论）

| 组件 | 事实 | 位置 |
| --- | --- | --- |
| `Cpath` | 309 行，只做目录枚举；`list` 的 `term` 必须非空、递归判断用单字符比较、Windows 分支依赖 `MAX_PATH`、没有动作表/CLI | `src/path/path.cpp` |
| `Curi` | 完整的 RFC 3986 解析器：scheme/userinfo/host/port/path/query/fragment + 空组件标志 + resolve/normalize | `src/uri/uri.h:22-100` |
| `CuriCodec` | path/query/fragment/userinfo/host/form 的百分号编解码、校验、`split_query`/`build_query` | `src/uri/uri_codec.h:25-67` |
| `CuriQuery` | query 的 parse/get/set/remove | `src/uri/uri_query.h:15-30` |
| `Curl` | 兼容旧代码的 `Curi` 子类（RFC 3986 后 URL/URI 已合并） | `src/uri/url.h:12-23` |

## 2. 设计原则

1. **旧接口不动**：`Cpath::list/push_back/list_s/execute` 的行为与签名保持，`Cfile` 不受影响；
2. **纯函数 worker**：路径字符串解析/规范化/转换做成无 I/O 的静态函数 worker（`CpathParse`、
   `CpathUrl`、`CpathMatch`），可离线测试；
3. **文件系统 worker 单列**：`CpathFs`（canonical/expand/is_within/is_same）依赖 OS 调用，单独测试；
4. **URL 一侧复用 `src/uri`**：不重写 RFC 3986，`CpathUrl` 只做“URL path ↔ 文件系统路径”的桥；
5. **双参照验证**：Windows 用例用 Python `ntpath`、POSIX 用例用 `posixpath` 生成期望值，
   URL 用例用 Python `urllib.parse` 生成；
6. **CLI 走动作表**：`Cpath` 新增 `path_action.h/.i` 与 `deal_cmd/do_action`，
   `path_cli.exe` 为独立可执行验证入口。

## 3. 目录与轮次

| 轮次 | 交付 |
| --- | --- |
| 1 | 矩阵 + 验证工程骨架 + `CpathParse` 基础解析 |
| 2 | normalize/join/relative（点段、双分隔、尾分隔、drive/UNC 夹紧） |
| 3 | Windows 专项（drive-relative、rooted、UNC、`\\?\`、设备路径、大小写） |
| 4 | POSIX 专项（`//`、根上 `..`、空组件、`\` 字面量） |
| 5 | URL/URI 路径（编解码、file URL、Curi resolve 集成） |
| 6 | FTP / HTTP 路径互转 |
| 7 | 文件系统解析（canonical、`~`/env、is_within/is_same） |
| 8 | 通配匹配 + 旧 `Cpath::list` 缺陷修复 |
| 9 | `Cpath` 动作表 + CLI + help/错误码 + actions_check |
| 10 | 收口：全量 smoke、矩阵 100%、文档、gate、commit/push |

矩阵：`ai/path-class/path_matrix.json`（`status=done` 必须有 smoke 断言支撑）。

## 4. 验证

```powershell
powershell -File ai/path-class/validation/build.ps1   # 0 warning
python ai/path-class/validation/smoke.py              # pass/fail 汇总
```

对照基准：Windows → `ntpath`，POSIX → `posixpath`，URL → `urllib.parse`；
差异处必须显式写入文档（实现选择 vs 参照库行为）。

## 5. 终态（10 轮循环完成）

| 指标 | 结果 |
| --- | --- |
| 能力矩阵 | 阶段 1 **87/87** + 阶段 2 **50/50**（`path_matrix.json` / `path_action_matrix.json`） |
| 编译 | `path_test.exe` / `path_cli.exe` 双目标 **0 warning** |
| 行为 | `SMOKE pass=492 fail=0` |
| 静态检查 | `actions_check=ok actions=64 words=81` |
| 交付 | `src/path/path.cpp` + `path_action.h/.i` + `path_parse` + `path_url` + `path_fs` + `path_match`；文档 `doc/path-class/` |
| 提交 | 10 轮（`5c068feb` … 收口提交），全部推送 |

## 6. 阶段 2（路径增删改查/show）

2026-12-04 补完：`stat/size/mtime/atime/type/attrs/show/volume/disk-free/is-link/readlink`、
`mkdir/mkdirs/touch/create-empty/temp-path`、`remove-file/remove-dir/remove-tree`（安全递归）、
`rename/move/set-readonly/set-hidden/set-times/symlink`、`find/glob/tree/du/list-detail`。
`ACTION_T` 64 位全部用满；`path_action_matrix.json` 50/50；smoke 492/492。
