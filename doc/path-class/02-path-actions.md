# 02 — path 路径动作（增/删/查/改/show）10 轮循环

> 目标：在已有纯路径类库之上，补齐**所有操作系统文件路径相关 action**：查（stat/属性/类型/大小/
> 时间/卷/磁盘余量/show）、增（mkdir/mkdirs/touch/create-empty）、删（remove-file/remove-dir/
> remove-tree 安全递归）、改（rename/move/属性/时间/link）、find/glob/tree/du。
> 每轮 0 warning + smoke（Python `os/pathlib/shutil` 对照）+ 文档 + commit/push。
> 能力矩阵：`ai/path-class/path_action_matrix.json`（50 项 / 8 轮）。

## 1. 设计与安全原则

1. **破坏性动作默认安全**：删除拒绝卷根/盘符根/空路径；递归删除限制深度（128）且**不跟随**符号链接/联接点；
2. **动作走 Cpath 动作表**：新增位 `1ull << 36..`，命令词小写连字符，HELP 宏必填；
3. **输出稳定机器行**：`key=value` 形式便于 CLI 与测试解析（show/stat）；
4. **错误契约**：`<0` 失败并在 stdout 打印 `error=...`，`==0` 成功，退出码由 `main_return_value` 映射（负→1）；
5. **平台分支**：Windows 用 Win32 API（UTF-8↔UTF-16），POSIX 用 `lstat/statvfs/readlink` 分支。

## 2. 第 11 轮：查/展示（query & show）

新增 `CpathInfo` 与 `CpathFs` 查询 API：

| API | 语义 | Windows 实现 | POSIX 实现 |
| --- | --- | --- | --- |
| `CpathFs::info(path, out)` | exists/type/size/mtime/atime/ctime/attributes/readonly/hidden/system/link | `GetFileAttributesW` + `GetFileInformationByHandle` | `lstat` |
| `type_name(info)` | `file|dir|link|missing|other` | 同左 | 同左 |
| `is_link(path)` | 是否重解析点/符号链接 | `FILE_ATTRIBUTE_REPARSE_POINT` | `S_ISLNK` |
| `readlink(path, out)` | 解析后的链接目标；非链接返回 -1 + `not a link` | 对普通句柄取 `GetFinalPathNameByHandleW`（解析后路径） | `readlink()` |
| `volume_root(path)` | 卷根：`C:\`、`\\server\share\`、POSIX `/` | 词法（绝对化 + split，不依赖 `GetVolumePathNameW`） | `/` |
| `disk_free(path)` | 卷可用字节 | `GetDiskFreeSpaceExW` | `statvfs` |

新增动作（`1ull << 36..46`）：`stat`、`size`、`mtime`、`atime`、`type`、`attrs`、`show`、
`volume`、`disk-free`、`is-link`、`readlink`；`show` 额外输出 `path/absolute/canonical/url/volume`。

验证（临时目录 fixture）：
- `stat` 的 type/size/mtime 与 `os.stat` 逐项相等；`type` 的 file/dir/missing 三态；
- `show` 的 absolute 与 `os.path.abspath` 相等、url 以 `file://` 开头、volume 非空；
- `volume` 与 `os.path.splitdrive(abspath)[0] + "\\"` 相等；`disk-free` 与 `shutil.disk_usage().free`
  误差 ≤ max(64 MiB, 1%)；
- `is-link` 普通文件为 0；`readlink` 非链接退出码 1 且含 `not a link`；
- CLI：`path_cli stat <file>` 输出含 `type=file`。

本轮修掉的两个实现缺陷：
1. `GetVolumePathNameW` 返回字符串在验证环境的窄化结果只剩盘符首字母 → 改为**词法推导卷根**
   （绝对化 + split 盘的 drive/UNC），行为更稳定且对不存在路径也可用；
2. `is_link` 局部变量遮蔽同名方法导致编译失败（`info(path, info)`）→ 改名 `st` 并显式
   `CpathFs::info`。

```text
[build] 0 warning
SMOKE pass=433 fail=0
actions_check=ok actions=47 words=57 errors=0
```
矩阵：阶段 2 **9/50 done**（本轮 9 项）。
