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


## 5. 第 2 轮：normalize / join / relative

新增三个静态 API（`src/path/path_parse.cpp`，本轮 +约 200 行）：

| API | 语义 | 与参照库的关系 |
| --- | --- | --- |
| `normalize(path, flavor, keep_trailing)` | 合法化：折叠重复分隔符、解析 `.`/`..`、Windows 根上 `..` 夹紧、UNC/扩展前缀保留、POSIX `//` 根保留 | 与 `ntpath.normpath` / `posixpath.normpath` 逐项相同（除下方已声明的差异） |
| `join(base, ref, flavor)` | 纯拼接：不解析点段、不折叠分隔符；ref 绝对则返回 ref；Windows rooted ref 继承 base 盘符 | 与 `ntpath.join` / `posixpath.join` 逐项相同 |
| `relative(target, base, flavor)` | 计算 base→target 的相对路径；同位置返回 `.`；盘符/UNC 不同返回 target 规范化结果 | 与 `ntpath.relpath` / `posixpath.relpath` 逐项相同 |

关键契约（有意选择，写死为测试）：
1. **join 不 normalize**：`ntpath.join("C:\\a", "..\\b")` 是 `C:\\a\\..\\b`，
   `join` 必须原样拼接；需要规范化时显式再调 `normalize`（避免“隐式规范化”造成的两套语义）；
2. **normalize 保留 Windows 分隔符风格之外的规范形态**：Windows 输出统一 `\\`，POSIX 只认 `/`；
3. **POSIX 双斜杠根**：`normalize("//a/../b") == "//b"`（`posixpath` 同）；
4. **Windows 扩展 UNC**：`\\?\UNC\server\share\a\..\b` → `\\?\UNC\server\share\b`，
   前缀与 UNC 结构原样保留；普通 UNC 根同 `ntpath`；
5. **相对路径的 `..` 不夹紧**：`normalize("a/../..") == ".."`，绝对路径才在根处夹紧。

对照验证：Windows 15 例 norm + 8 例 join + 4 例 relpath 与 `ntpath` 相等；
POSIX 13 例 norm + 6 例 join + 4 例 relpath 与 `posixpath` 相等。

```text
[build] 0 warning
SMOKE pass=196 fail=0
```


## 6. 第 3 轮：Windows 专项

新增 Windows 分类 API（`src/path/path_parse.cpp`）：

| API | 语义 | 契约 |
| --- | --- | --- |
| `has_drive` / `drive` | 盘符分类；**UNC 的 server/share 按 `ntpath.splitdrive` 视为 drive**（`\\server\share`） | POSIX 返回 false/空 |
| `is_rooted` | 无盘符、无 UNC 的“根相对”路径（`\x`） | `C:\x` 返回 false |
| `is_unc` / `is_extended` / `is_device` | UNC、`\\?\` 长路径前缀、`\\.\` 设备前缀（三者互斥判定） | 设备路径不算 extended |
| `is_drive_relative` | 盘符相对（`C:a`、`C:a\b`） | `C:\a` 返回 false |
| `win_normcase` | `ntpath.normcase` 等价：`/`→`\`、ASCII 小写 | 与 `ntpath.normcase` 逐项相等 |
| `equal(a,b)` | Windows 大小写不敏感 + 规范化比较；POSIX 精确比较 | `C:\A\B == c:/a/b`，`C:\a ≠ D:\a` |
| `win_trim_trailing` | Win32 组件尾点/尾空格清理；**`\\?\` 与 `\\.\` 前缀绕过清理** | 显式契约（Win32 文档语义，`ntpath` 无对应函数） |

本轮修掉的实现缺陷：`is_extended` 原先把 `\\.\` 设备前缀也当成扩展前缀，导致语义混淆；
现在 `is_extended` 只认 `\\?\`，`is_device` 单独认 `\\.\`，`win_trim_trailing` 对两者都跳过。

验证：Windows 分类 33 项契约断言 + `normcase` 与 `ntpath.normcase` 3 例对照 + `equal` 6 例。

```text
[build] 0 warning
SMOKE pass=248 fail=0   (本轮)
```


## 7. 第 4 轮：POSIX 专项 + 组件级 API

### 7.1 新增组件级 API

| API | 语义 | 契约 |
| --- | --- | --- |
| `component_count(path, flavor)` | 根之后的有效组件数（跳过空组件与 `.`，保留 `..`） | `/` → 0；`a//b/` → 2 |
| `component_at(path, index, flavor)` | 取第 index 个组件；越界返回空串（负索引也返回空） | `/a/b/c[2]` → `c` |
| `parent(path, flavor)` | dirname 语义，但根自包含（`/`→`/`，`//`→`//`） | 空路径返回空 |
| `ancestors(path, flavor)` | 从直接父到根的祖先链（含根）；相对路径在空 dirname 前停止；带 256 层保护 | `/a/b/c` → `/a/b`、`/a`、`/` |

本轮修掉 `dirname("//")` 的边界：POSIX 下 `//` 是特殊根，dirname 必须返回 `//` 而不是 `/`。

### 7.2 POSIX 专项验证

- 空组件：`/a//b/./c` → `["a","b","c"]`、`a//b` → `["a","b"]`；
- 根上 `..` 夹紧：`/..`、`/../..`、`/a/../../b` 与 `posixpath.normpath` 相等；
- `//` 根：`normalize("//..")` 与 `posixpath` 相等；`parent("//") == "//"`；
- **反斜杠字面量**：POSIX 下 `a\\b` 是一个组件（不是两个），`normalize` 不转换；
  验证：`components("a\\b","posix") == ["a\\b"]`、`component_count == 1`；
- 大小写与尾斜杠：`equal("/a/","/a")` 为 0（POSIX 精确比较，不做规范化折叠）。

```text
[build] 0 warning
SMOKE pass=286 fail=0
```
矩阵：40/87 done。


## 8. 第 5 轮：URL/URI 路径桥（复用 `src/uri`）

新增 `src/path/path_url.h/.cpp`（`CpathUrl` worker）。**RFC 3986 解析与百分号编解码不重写**，
直接复用 `Curi`（`uri.h:22-100`）与 `CuriCodec`（`uri_codec.h:48-66`）；本 worker 只做
“URI path 组件 ↔ Windows/POSIX 文件系统路径”的语义映射。

| API | 语义 | 验证 |
| --- | --- | --- |
| `scheme_of/authority_of/path_of(url, decoded)` | 返回 Curi 解析出的组件；`decoded=true` 时对 path 做百分号解码 | 与 `urllib.parse.urlsplit` + `unquote` 相等 |
| `strip_query_fragment(url)` | 去掉 query/fragment，保留 `scheme://authority/path` | 与 `urlunsplit((scheme,netloc,path,"",""))` 相等 |
| `url_path_to_fs_path(url_path, windows)` | URL path 组件 → 文件路径：`/C:/a`→`C:\\a`、`//server/share/x`→`\\server\\share\\x`、POSIX 原样 | Windows/ POSIX 契约表 |
| `fs_path_to_url_path(fs_path, windows)` | 文件路径 → URL path 组件（含百分号编码）；Windows 盘符加前导 `/`、UNC 为 `//server/share/...` | 与 `urllib.parse.quote(decoded, safe="/:@!$&'()*+,;=")` 相等 |
| `file_url_to_fs_path(url, windows)` | `file:` URL → 文件路径：`file:///C:/a%20b`→`C:\\a b`、`file://server/share/x`→`\\server\\share\\x`、POSIX `file:///a%20b`→`/a b` | 契约表 + 往返 |
| `fs_path_to_file_url(fs_path, windows)` | 文件路径 → `file:` URL；UNC 主机放在 authority，盘符在 path 里 | 往返测试 |
| `resolve(base, ref)` | RFC 3986 §5 引用解析，直接调用 `Curi::resolve` | 与 `urllib.parse.urljoin` 14 个 §5.4 用例逐项相等 |

设计要点：
- `path_of` 默认返回 **未解码** 的 path（与 `Curi` 一致：保留原始拼写），解码是显式选项；
- `file:` URL 的 host 在 Windows 下映射为 UNC（`file://server/share/x` → `\\server\\share\\x`），
  `localhost` 视为本机；
- 编码统一用 `UriPart::path`，与 Python `quote` 的 RFC 3986 pchar 安全集合一致。

```text
[build] 0 warning
SMOKE pass=316 fail=0
```
矩阵：52/87 done。


## 9. 第 6 轮：FTP / HTTP 路径与编码斜杠策略

新增（仍复用 `src/uri` 的 `Curi::remove_dot_segments` 与 `CuriCodec`）：

| API | 语义 | 契约/验证 |
| --- | --- | --- |
| `ftp_path_of(url)` | 取 FTP URL 的 path，并剥离 RFC 1738 `;type=a|i|d` 后缀 | `ftp://host/pub/x;type=i` → `/pub/x` |
| `ftp_is_absolute` | FTP path 以 `/` 开头 | `pub` → false |
| `ftp_normalize` | RFC 点段 + **折叠重复斜杠** + 保留尾斜杠 | `//pub//a` → `/pub/a`；`/pub/./a/../b` → `/pub/b` |
| `ftp_parent` | CDUP 语义：返回所在目录（带尾 `/`）；相对路径返回父目录但不加 `/` | `/a/b` → `/a/`；`/a/b/` → `/a/`；`a/b` → `a` |
| `http_path_of` | HTTP URL 原始 path（不规范化；Curi 保留原拼写） | `http://h/a/../b?x` → `/a/../b` |
| `http_normalize_path` | RFC 3986 §5.2.4 `remove_dot_segments`，**保留空段 `//`**（与 FTP 折叠策略相反） | `"/a//b"` 保持 `"/a//b"`；`""` → `"/"` |
| `url_with_query` | 返回 `path?query`（无 query 时只有 path） | `http://h/a?x=1#f` → `/a?x=1` |
| `url_path_to_fs_path_ex(..., keep_encoded_slash)` | 编码斜杠策略：`%2F` 保持字面量文本，不变成分隔符 | `"/C:/a%2Fb"` keep → `C:\\a%2Fb`；默认 → `C:\\a\\b` |

设计决策：
- FTP 与 HTTP 的规范化**故意不同**：FTP 折叠重复斜杠（服务器惯例），HTTP 严格 keep empty segments（RFC 3986）；
- `ftp_parent` 采用 CDUP 语义（尾斜杠目录的父目录是上一级），与 `dirname` 的词法切分区分；
- `%2F` 默认仍按“URL 解码后作路径”处理（与旧 URL 语义一致），需要保留字面量时显式用 `_ex(keep=true)`。

```text
[build] 0 warning
SMOKE pass=350 fail=0
```
矩阵：59/87 done。


## 10. 第 7 轮：文件系统解析（CpathFs）

新增 `src/path/path_fs.h/.cpp`（约 430 行）：纯词法在 `CpathParse`，**所有 OS 调用集中在这里**。

| API | Windows 实现 | POSIX 实现 | 契约/验证 |
| --- | --- | --- | --- |
| `getcwd` / `home_dir` / `temp_dir` | `GetCurrentDirectoryW` / `USERPROFILE`、`HOME` / `GetTempPathW` | `getcwd` / `HOME` / `TMPDIR`、`/tmp` | 与 `os.getcwd`、`os.path.expanduser("~")`、`tempfile.gettempdir` 对照 |
| `absolute` | 词法：cwd + normalize，不查文件系统 | 同左 | 与 `os.path.abspath` 对照（含 `.`、`..`、不存在路径） |
| `canonical` | 存在路径：`GetFinalPathNameByHandleW`（解析链接、去 `\\?\` 前缀）；不存在：`GetFullPathNameW` | `realpath()`，失败回退词法绝对化 | 存在与不存在两类与 `os.path.realpath`/`abspath(normpath)` 对照 |
| `exists/is_file/is_dir` | `GetFileAttributesW` | `stat` | 文件/目录/缺失 6 例 |
| `expand_user` | `~`/`~/x` → `USERPROFILE`；`~user` 留原样 | `HOME` | 与 `os.path.expanduser` 对照 |
| `expand_env` | `%VAR%` 与 `$VAR`/`${VAR}`；未定义变量**原样保留** | `$VAR`/`${VAR}` | 设置/缺失变量各 1 例 |
| `expand` | `~` + 环境变量 + normalize | 同左 | 与 `normpath(expanduser(...))` 对照 |
| `is_within` | 双方 canonical → 大小写不敏感 + **组件边界**前缀 | 双方 canonical → 精确前缀 | 子文件/子目录/相等/反向/假边界 5 例 |
| `is_same` | canonical + 大小写不敏感比较 | canonical 精确比较 | `sub/../a.txt` 与 `a.txt` 判同 |

实现要点：
- UTF-8 ↔ UTF-16 转换是本地 helper（不依赖完整 Object 的 `s_ws/ws_s`，保证 validation stub 可编译）；
- `canonical` 对不存在的路径不报错，而是给出“绝对化后的规范路径”（与 `os.path.abspath(normpath)` 同类语义）；
- `is_within` 的边界判断防止 `C:\\foo` 误判包含 `C:\\foobar`。

```text
[build] 0 warning
SMOKE pass=377 fail=0
```
矩阵：67/87 done。


## 11. 第 8 轮：通配匹配 + 旧 `Cpath::list` 三处缺陷修复

### 11.1 新增 `CpathMatch`

| API | 语义 | 验证 |
| --- | --- | --- |
| `match(pattern, text, ci)` | `*`/`?` 单字符串匹配（无分隔符语义） | 与 Python `fnmatch.fnmatchcase` 逐例相等 |
| `match_path(pattern, path, windows, ci)` | 组件感知匹配；`**` 跨零到多个组件 | 契约表：`src/**/*.cpp`、`**/*.txt`、`a/**/b`、`a/*` 不跨层、盘符/大小写 |
| `has_extension(path, exts)` | 扩展名集合过滤（`,`/`;`/空格分隔，大小写不敏感） | `.txt,.md`、`txt;md`、无扩展、大写 5 例 |
| `filter(paths, pattern, ...)` | 批量匹配（供 list/glob 复用） | 由 match_path 组合 |

### 11.2 旧 `Cpath` 修复（`src/path/path.cpp` 重写）

| 缺陷 | 修复 |
| --- | --- |
| `term` 必须非空（`if (!term) return -1`） | `term` 可为 `nullptr`/空串 → 匹配所有；`list(string*/wstring*/char*)` 同步放开 |
| 递归判断用 `strcmp((char*)".", ...)`、目录项未跳过 | 统一先跳过 `.`/`..`，再按文件属性递归/收集 |
| Windows 分支 `MAX_PATH`+`StringCchLength` 限制、`TCHAR` 重复声明 | 改用 `std::wstring` + `FindFirstFileW` 动态路径；验证构建显式 `-DUNICODE` |
| `my_clear` 用 `delete[] DIR_T*` 释放 `new char[]` 缓冲（类型不匹配 UB） | 改为 `this->delete_allot((void**)&i)`，与 `allot` 成对 |
| 目录不进入 `name_list`（旧行为） | 保留旧行为：目录只遍历不收集，文件按 `term` 子串过滤后进 `name_list` |

验证工程把**真实 `src/path/path.cpp`** 接入构建（新增最小 `stub/os/os.h` 绕开 MySQL 依赖）：
`list` 用临时目录 fixture 对照文件集合（含隐藏文件、`term` 子串、递归）3 例；`match`/`matchpath`/`hasext`
共 24 例。

```text
[build] 0 warning
SMOKE pass=402 fail=0
```
矩阵：75/87 done。


## 12. 第 9 轮：Cpath 动作表 + CLI + 静态检查

### 12.1 动作表（`src/path/path_action.h/.i`）

- 36 个动作位，全部是 `ACTION_T` 的单 `BITn`（`1ull << 0..35`），符合仓库新动作规范；
- 46 个命令词（含别名：`norm/normalize`、`abs/absolute`、`realpath/canonical`、`isfile/is-file`、
  `isdir/is-dir`、`urlparse/url-parse`、`-h/--help/help`），全表以锚点行收尾，
  `PATH_ACTION_COUNT` 含锚点；
- `Cpath` 覆盖六步协议：`deal_cmd` → `get_action` → `set_action_parameter` → `do_action`；
  参数槽：`s_arg2`（主路径）、`s_arg3`（第二参数）、`--windows/--posix/--ci` 开关；
- `do_action` 把 35 个纯函数/URL/文件系统动作映射成命令输出（全部走 §2-§11 的真实实现）。

### 12.2 独立 CLI（`path_cli.exe`）

```text
path_cli normalize "C:/a/../b"
path_cli join "C:\a" "b" --windows
path_cli url-to-path "file:///C:/a%20b/c.txt"
path_cli match-path "src/**/*.cpp" "src/a/b/c.cpp"
path_cli list <dir> [term] [1]
```

验证工程同时构建 `path_test.exe`（harness）与 `path_cli.exe`（独立入口），
两者共用同一组真实 `src/path` + `src/uri` 翻译单元（0 warning）。

### 12.3 `actions_check.py` 静态检查

检查项：BITn 唯一且在 0..63、命令词唯一/字符合法、每行 HELP 宏存在、动作枚举全覆盖、
关系全为 `equal`、锚点唯一且位于末尾、`PATH_ACTION_COUNT` 存在。

```text
actions_check=ok actions=36 words=46 errors=0
[build] 0 warning
SMOKE pass=414 fail=0
```
矩阵：83/87 done。


## 13. 十轮总表与终态（第 10 轮收口）

| 轮 | 主题 | 关键交付 |
| --- | --- | --- |
| 1 | 基础解析 + 验证工程 | `CpathParse` detect/abs/split/root/components/dirname/basename/ext/stem；path_test + smoke 骨架 |
| 2 | normalize/join/relative | 与 `ntpath`/`posixpath` 逐项相等；join 纯拼接契约 |
| 3 | Windows 专项 | drive/UNC/扩展/设备/normcase/equal/尾点尾空格 trim |
| 4 | POSIX 专项 + 组件 API | `//` 根、根上 `..`、反斜杠字面量、component_count/at/parent/ancestors |
| 5 | URL/URI 桥 | `CpathUrl` + 复用 `Curi`/`CuriCodec`；file URL、百分号、`Curi::resolve` 与 `urljoin` 相等 |
| 6 | FTP/HTTP 路径 | FTP 折叠斜杠 vs HTTP 保留空段；`%2F` 策略；`;type=` 剥离 |
| 7 | 文件系统解析 | `CpathFs`：canonical/absolute/expand/env/within/same（含临时目录 fixture 验证） |
| 8 | 通配匹配 + 旧 Cpath 修复 | `CpathMatch`（*/?/**）；list 的 term/递归/MAX_PATH/内存释放四处修复，真实 path.cpp 接入验证 |
| 9 | 动作表 + CLI | 36 动作位 / 46 命令词 / 六步 deal_cmd / path_cli.exe / actions_check.py |
| 10 | 收口 | 全量 smoke 414、矩阵 87/87、文档索引、AGENTS 门禁、提交推送 |

### 终态验证

```text
[build] ok: ai/path-class/validation/path_test.exe   # 0 warning
[build] ok: ai/path-class/validation/path_cli.exe    # 0 warning
SMOKE pass=414 fail=0
actions_check=ok actions=36 words=46 errors=0
```

矩阵：**87/87 done**（`ai/path-class/path_matrix.json`）。

### 总体限制

- POSIX 分支未在本机运行（Windows 环境），只做编译级保障；
- `canonical` 对缺失路径不报错（返回绝对化规范路径）；
- `ftp_parent` 为 CDUP 语义；`%2F` 默认解码为分隔符，可显式保留；
- 旧 `Cpath::list` 的 `term` 是子串过滤（兼容旧行为），目录只遍历不收集；
- CLI 输出 UTF-8 窄字符，非 ASCII 路径的终端显示依赖代码页。

> 循环目标达成条件（矩阵全部 done + 每轮 0 warning/测试/文档/commit/push）已满足，停止循环。

## 4. 后续

全部轮次完成（见 §13 终态）。

## 14. Cpath 运算符重载（纯路径运算）

设计原则：**运算符只做路径文本运算，不触碰文件系统**（创建/删除/重命名请用 `CpathFs` 动作或 CLI）。
左操作数是“原路径”，右操作数是“修改后路径/分量”。

| 运算符 | 语义 | 示例 |
| --- | --- | --- |
| `Cpath + Cpath/string/char*` | **创建**：左侧原路径与右侧路径文本按纯拼接规则合并（`CpathParse::join`，不解析 `..`） | `"C:\\a" + "b"` → `C:\\a\\b`；`"" + "x"` → `x` |
| `+=` | 就地创建（路径文本被替换为合并结果） | `a += "sub"` |
| `Cpath - Cpath/string/char*` | **删除**：从左侧路径末尾删除与右侧匹配的**尾部分量序列**；不匹配则原样返回（幂等） | `"C:\\a\\sub" - "sub"` → `C:\\a`；`"C:\\a\\b\\c" - "b\\c"` → `C:\\a` |
| `-=` | 就地删除 | `a -= "sub"` |
| `= path_text` | **修改**：用右侧路径文本替换左侧（路径字符串修改，不做 rename） | `a = "C:\\new"` |
| `= const Cpath&` | 拷贝赋值：只复制路径文本与规则标志，**不复制 name_list 列表分配**（避免双释放） | `a = b` |
| `path_text()` | 返回当前路径文本（等价 `s_url`） | |

实现要点：
- 运算复用 `CpathParse::split/join/equal/separator`，因此 Windows/POSIX 分隔符、盘符/UNC 根、
  `AUTO` 探测与既有解析层完全一致；`win_rules/posix_rules/ci_rules` 会从左侧对象继承；
- `-` 的尾匹配在 Windows 下大小写不敏感（`win_normcase`），POSIX 精确；
- 拷贝构造/赋值不复制 `name_list`（该列表持有 `allot` 分配的缓冲区），避免隐式拷贝导致的双重释放；
- 运算符返回 `Cpath` 值对象，链式 `a + b + c` 天然可用。

smoke 覆盖 16 例：`+`（6 种盘符/POSIX/空路径/占位规则 + 链式）、`-`（Windows/POSIX/不匹配）、
`=`（文本替换与拷贝赋值）。

```text
[build] 0 warning
SMOKE pass=506 fail=0
```
