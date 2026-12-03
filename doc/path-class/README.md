# path-class：路径类库（10 轮循环交付）

> 目标：把计算机体系里的“路径”做成一个完整类库——Windows 路径、POSIX 路径、UNC/扩展长度、
> URL/URI 路径、FTP/HTTP 路径、文件系统解析、通配匹配——并保持旧 `Cpath` 接口兼容。
> 验证口径：`ai/path-class/validation` 用 Python `ntpath`/`posixpath`/`urllib.parse`
> 与 RFC 3986 参考算法做双参照。

## 1. 文档

| 文档 | 内容 |
| --- | --- |
| [01-path-library.md](01-path-library.md) | 架构决策 + 10 轮实现与验证记录（含每轮契约/缺陷/限制） |
| [02-path-actions.md](02-path-actions.md) | 阶段 2：路径 CRUD/show 动作（64 动作位/81 命令词，50/50 矩阵，含安全原则与逐轮验证） |

## 2. 代码结构（`src/path/`）

| 文件 | 作用 |
| --- | --- |
| `path.cpp/.h` | 旧 `Cpath`（目录枚举、兼容接口）+ 六步 `deal_cmd` + BITn 动作表 |
| `path_action.h/.i` | 36 个动作位 / 46 个命令词 / 锚点 / `PATH_ACTION_COUNT` |
| `path_parse.h/.cpp` | 纯词法：detect/absolute/split/root/components/dirname/basename/ext/stem/normalize/join/relative/组件级 API/Windows 分类 |
| `path_url.h/.cpp` | URL/URI 桥：复用 `src/uri` 的 `Curi`+`CuriCodec`；file URL、path 组件、FTP/HTTP 语义、编码斜杠策略、RFC 3986 resolve |
| `path_fs.h/.cpp` | 文件系统解析：getcwd/home/temp、absolute/canonical、exists/is_file/is_dir、`~`/env 展开、is_within/is_same |
| `path_match.h/.cpp` | 通配匹配：`*`/`?`/`**`、扩展名集合、批量过滤 |

## 3. 验证

```powershell
powershell -File ai/path-class/validation/build.ps1   # path_test.exe + path_cli.exe, 0 warning
python ai/path-class/validation/smoke.py              # SMOKE pass=492 fail=0
python ai/path-class/validation/actions_check.py      # actions_check=ok actions=64 words=81
```

矩阵：阶段 1 `path_matrix.json` **87/87 done**；阶段 2 `path_action_matrix.json` **50/50 done**。

阶段 2 动作：查询/展示（stat/show/属性/卷/磁盘/链接）、增（mkdir/mkdirs/touch/create-empty/temp-path）、
删（remove-file/remove-dir/remove-tree 安全递归）、改（rename/属性/时间/symlink）、
查找（find/glob/tree/du/list-detail）；全部 64 个 ACTION_T 位已用满。

## 4. 已知限制（如实）

- Windows 验证是真实 Win32 行为（UTF-8↔UTF-16、GetFinalPathNameByHandleW、FindFirstFileW）；
  POSIX 分支只保证编译语义（本机是 Windows，POSIX 运行未实测）；
- `canonical` 对不存在的路径返回“绝对化后的规范路径”，不报错（与 `os.path.abspath(normpath)` 同类）；
- `ftp_parent` 采用 CDUP 语义（`/a/b/` 的父目录是 `/a/`），与 POSIX `dirname` 的词法切分不同；
- `%2F` 默认按“解码后作路径”处理，需要保留字面量时用 `url_path_to_fs_path_ex(keep=true)`；
- `Cpath::list` 的 `term` 是子串过滤（旧语义），不是 glob；目录只遍历不进入 `name_list`；
- CLI 输出是 UTF-8 窄字符；非 ASCII 路径在 Windows 控制台代码页下的显示由终端决定。
