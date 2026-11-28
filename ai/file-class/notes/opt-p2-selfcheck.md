# P2 自检报告（opt-02-metadata-path.md，O-061…O-120）

自检对象：`ai/file-class/drafts/opt-02-metadata-path.md`（唯一交付文件，未改动 `src/`、`doc/`）。
自检时间：2026-11-28。校验方式：PowerShell 逐行解析（字段前缀匹配 + 正则计数），不依赖人工目测。

## 1. 硬指标

| 指标 | 要求 | 实测 | 结论 |
| --- | --- | --- | --- |
| `### O-` 条目数 | 恰好 60 | 60 | 通过 |
| 编号 | O-061…O-120 连续无空号 | O-061…O-120 全连续 | 通过 |
| 字段数/顺序 | 目标/层次/现状/建议/方案/收益/风险/参考，一个不少、顺序固定 | 60/60 均为该序列 | 通过 |
| 标题长度 | ≤30 字 | 最大 29 | 通过 |
| 现状长度 | ≤144 字 | 最大 144 | 通过 |
| 建议长度 | ≤144 字 | 最大 144 | 通过 |
| 方案行数 | 3–10 行 | 60/60 均为 3 行（接口/平台分支/迁移） | 通过 |
| 优先级 | P0≤10、P1≤22、其余 P2 | P0=8、P1=22、P2=30（合计 60） | 通过 |
| 风险取值 | 低/中/高 | 仅出现低/中/高 | 通过 |
| 标题唯一 | 同函数多条可区分 | 60 个标题互不相同 | 通过 |
| 目标带行号 | 每条 `符号 — src/…:行号` | 60/60 命中 `:\d+` | 通过 |
| 文献引用 | ≥20 条带 [Sxx] 且 ≥8 个不同 ID | 60/60 条带引用，出现 135 次，10 个不同 ID | 通过 |
| 文末 | 不写总结段 | 无“总结/小结/结论”标题 | 通过 |
| 文首 | 6–10 行导语 + P0 清单 | 导语 8 行 + P0 清单 8 条 | 通过 |

引用到的文献 ID：S01、S02、S03、S15、S16、S36、S37、S38、S39、S40（10 个，均在 `_brief.md` 第 3 节允许表内，未新增编号）。

## 2. 优先级清单

P0（8 条，≤10）：
- O-061 is_exist：用 stat 判存在
- O-062 is_exist：特殊文件的打开副作用
- O-064 is_exist：判存在到操作的 TOCTOU
- O-077 list：d_type 位测试误判
- O-080 list(Win)：MAX_PATH 与栈缓冲
- O-082 list(Win)：重解析点环
- O-088 list：term 空指针入口防护
- O-103 s_ws/ws_s：逐字节伪编码转换

P1（22 条，≤22）：O-063、O-065、O-067、O-070、O-071、O-073、O-074、O-078、O-081、O-083、O-086、O-087、O-091、O-093、O-095、O-098、O-099、O-100、O-102、O-106、O-109、O-110。
P2：其余 30 条（O-066、O-068、O-069、O-072、O-075、O-076、O-079、O-084、O-085、O-089、O-090、O-092、O-094、O-096、O-097、O-101、O-104、O-105、O-107、O-108、O-111、O-112、O-113、O-114、O-115、O-116、O-117、O-118、O-119、O-120）。

## 3. 任务书指定覆盖项的落点

| 必覆盖主题 | 条目 |
| --- | --- |
| is_exist 语义（目录/链接/权限不足） | O-061（目录与权限四态）、O-062（特殊文件）、O-063（链接/断链） |
| TOCTOU | O-064（另 O-108 的 root 校验、O-061 的 not-authoritative 说明） |
| rm/rn 跨设备与只读 | O-070（EXDEV）、O-068（只读属性）、O-067（errno 分类）、O-071（覆盖语义） |
| create 的权限 | O-073（mode/umask/EXCL）、O-074（失败与句柄）、O-075（父目录）、O-076（保留名）、O-106（非法字符）、O-107（ADS） |
| Cpath 递归与符号链接环 | O-082（Win 重解析点环）、O-079（遍历实现）、O-063/O-115（链接判定）、O-077（DT_LNK/UNKNOWN） |
| term 通配 | O-087（glob 统一）、O-081（FindFirstFile 语义） |
| 排序与稳定输出 | O-086 |
| 路径规范化与 `..` | O-095、O-096、O-072、O-108 |
| 分隔符混用 | O-098、O-091、O-097 |
| 盘符/UNC/`\\?\` 长路径/MAX_PATH | O-099（盘符与 UNC）、O-100（`\\?\` 策略）、O-080（MAX_PATH 栈缓冲）、O-066 |
| 保留名与 8.3 | O-076（保留设备名）、O-101（8.3 短名） |
| 大小写不敏感冲突 | O-102（另 O-086/O-108 引用同一 CasePolicy） |
| Unicode（UTF-8/UTF-16、BOM、NFC/NFD） | O-103（UTF-8↔UTF-16）、O-104（argv 编码 + BOM）、O-105（NFC/NFD） |
| 非法字符 | O-106 |
| 路径拼接与穿越防护 | O-091（拼接）、O-108（穿越，CWE-22）、O-092（分配/截断） |
| 列表输出 UX（对齐/单位/树形/JSON） | O-116（对齐/单位/列头）、O-117（树形/JSON）、O-118（缓冲/flush）、O-094（编码）、O-090（职责分离） |
| stat/lstat/fstat、类型、时间戳、权限、属主、硬软链接、junction、ADS | O-109（FileStat/stat_path）、O-110（EntryKind）、O-111（时间戳）、O-112（mode/ACL）、O-113（属主）、O-114（nlink）、O-115（junction/readlink）、O-107（ADS）、O-062/O-068（类型/属性在 rm/exist 上的用法） |
| 目录枚举 | O-077/O-078/O-079（Linux）、O-080/O-081/O-082/O-083/O-084/O-101（Windows）、O-085/O-089/O-090（选项与结果模型） |

## 4. 事实核对记录（写作时逐条回读源码确认）

- `Cfile::is_exist`：`file.cpp:44-55` 用 `fstream::in` + `fs.good()`；`file.cpp:57-61` 空名返回 -1。目录判定跨平台不一致的结论基于 libstdc++ 以 `fopen` 实现 open（目录可 fopen 成功）与 MSVC 走 `CreateFile`（目录需 `FILE_FLAG_BACKUP_SEMANTICS`）。FIFO 阻塞亦是 `open(O_RDONLY)` 语义。
- `Cfile::create`：`file.cpp:398`、`404` 均为 `in|out|trunc`，无失败检查、无 close；`~Cfile`（`file.cpp:41`）只 `close()`。
- `Cfile::rm/rn`：`file.cpp:414`（remove）、`file.cpp:427`（rename）；`rn` 的 newname 缺省落 `s_output_fname`（`file.cpp:425`），构造默认 `"out_file"`（`file.cpp:24`），CLI 下 `rn` 分支无 argv[3] 时置为 `CFILE_FILE_OUT`=`"cfile.out"`（`file.h:8`、`file.cpp:722-723`）。
- `Cfile::find/list/find_relpace`：`file.cpp:315-337`；`do_action` 传 `cmd.argv[2]`/`argv[3]`（`file.cpp:662-664`）；`func` 用 `cmd.argv[4]`/`argv[5]`（`file.cpp:376`、`380`）且未判长度。
- `Cpath::list`(Linux)：`path.cpp:43-86`，`d_type & DT_DIR` 在 59 行，`strstr` 在 77 行，递归返回值丢弃在 71 行，`s_dir` 拼接在 66 行。
- `Cpath::list`(Win)：`path.cpp:110-180`，`StringCchLength` 在 122 行（HRESULT 未检查），`szDir[MAX_PATH]` 在 116 行，`FindFirstFile` 在 140 行，`FILE_ATTRIBUTE_DIRECTORY` 在 147 行，`_tcsstr` 在 169 行，`FindClose` 在 178 行。
- `Cpath::push_back`：Linux `path.cpp:23-41`（`sprintf` 在 36），Windows `path.cpp:91-108`（`_stprintf` 在 103），`allot((int)size, ...)` 在 34/101。
- `Cpath` 重载与状态：`path.h:17-29`；`list(string*,string*)` 在 183-196（`term->empty()` 于 185），`list(char*,char*)` 在 213-221（`!term` 检查于 215），`list_s` 在 224-227，`execute` 在 274-286（`break` 于 283），`my_clear` 在 260-272。
- `Object::s_ws/ws_s/wc_s`：`object.cpp:1600-1617`，均为 `basic_string(begin, end)` 逐字节扩展/截断。
- `Object::is_path`：`object.cpp:1575-1584`；`is_definable` 在 1586-1598。
- `Object::execute(void*)` → `func(p)`：`object.cpp:490-493`，故 `Cpath::execute` 的回调落在 `Cfile::func`。
- `DIR_T`：`os.h:10-14`（Windows `TCHAR`）、`os.h:25-29`（Linux `char`）。
- Windows 构建：`winIwant/file/file/file.vcxproj:34`（`CharacterSet=Unicode`）、`:108`/`:124`（`/D WINDOWS_OS=1 /D FILE_TEST=1`）。
- `doc/directory/windows-HowtoEnumerateDirectoriesAndFiles.txt:66` 明确“应先枚举目录再逐个捕获单点拒绝异常”，用作 O-083 的工程依据。
- `doc/file/file.txt` 用作能力矩阵对照（`stat/lstat/is_dir/is_file/is_link/readlink/filemtime/fileperms/fileowner/chown/mkdir/rmdir/umask/touch` 在本包均缺失）。

## 5. 不确定项（已按 brief 第 6 节红线降级或标注“需实测”）

1. `Cfile::compare` 中“两个都不存在文件被判相等”的推演依据 `f_size` 返回 `(size_t)-1` 后 `left.size==right.size==0`、逐字节循环零次——逻辑可复核，但未在真机执行；因此 O-120 定为 P2，且方案只做元数据门禁、不改 `f_size` 语义（语义归 P1）。
2. Windows CRT `rename` 对“目标已存在”的覆盖行为随实现/目标类型（文件 vs 目录）而异，未在本机核对；O-071 已改写为“POSIX `rename` 会静默覆盖”，Windows 侧只作为需实测项。
3. `StringCchLength` 在超长入参失败路径上 `*pcchLength` 是否被置 0 未逐版核对；O-080 的表述对两种情形都成立（“未检查 HRESULT + 栈缓冲”）。
4. `FindFirstFile` 的通配细节（`*.htm` 连带匹配近似扩展名、8.3 短名参与匹配）引自 MS 命名规范文档的一般性提示，未逐 pattern 实测；O-081 的结论只依赖“系统通配语义 ≠ `strstr` 子串”，属稳妥表述。
5. macOS/APFS 的 NFC/NFD 存名行为仅按公开资料推断，O-105 明确标注“需实测”，风险定“高”并降为 P2。
6. 长路径项（O-100）未核验工程是否存在自定义 manifest；现状只陈述“默认 manifest 未声明 longPathAware”，方案本身不依赖该前提（统一 `ToExtended()` 即可）。
7. `Cfile::is_exist` 对 FIFO 的阻塞行为依赖 `open` 的阻塞语义与调用上下文（无 `O_NONBLOCK` 且无写端），属 POSIX 定义行为，未在本仓库实测。

## 6. 边界与避让说明

- 未涉及：`fsync`/`fdatasync`/目录 fsync、temp+rename 崩溃一致性协议、日志/WAL（P3）；差异/匹配算法（KMP/BM/滚动哈希）与吞吐基准（P4）；`FileAtcion` 值域/`BITn`、动作表、`deal_cmd` 返回值与退出码、`silent`/`-q`/`-v` 的全局拼写（P5）。
- 主动避让 P1：`f_read/f_write/f_append/f_size/cat/cut/copy/f_find` 的短读、二进制安全、大文件、部分写等未展开；O-120 只在入口做 `stat` 门禁并显式声明 `f_size` 的 `size_t` 哨兵归 P1。
- 主动避让 P3：O-070 的 EXDEV 回退只写“复制+删源+失败清理”，明确“不在此承诺崩溃一致性”；O-071 只定义覆盖语义（RENAME_NOREPLACE），不涉及原子替换协议。
- 与 P2 内部不重复：同一函数多条时以“标题 + 目标行号 + 关注点”三重区分（如 `is_exist` 6 条分别落 44/50/57 行与不同语义；`Cpath::list` 多条按 Linux/Win 与输出/选项/匹配切分），每条方案指向不同接口或不同平台分支。

## 7. 复现自检的命令

```powershell
$p='ai/file-class/drafts/opt-02-metadata-path.md'
$lines=[System.IO.File]::ReadAllLines($p,[System.Text.Encoding]::UTF8)
# 1) 条目数（期望 60）
($lines | Where-Object { $_ -match '^### O-' }).Count
# 2) 字段行数（期望 480 = 60×8；字段顺序用逐条前缀序列断言）
($lines | Where-Object { $_ -match '^- (目标|层次|现状|建议|方案|收益|风险|参考):' }).Count
# 3) 优先级（期望 P0=8、P1=22、P2=30）
$r=@(); foreach($l in $lines){ if($l -match '^- 风险: (.+) · (P\d)$'){ $r += $matches[2] } }
($r | Where-Object { $_ -eq 'P0' }).Count; ($r | Where-Object { $_ -eq 'P1' }).Count; ($r | Where-Object { $_ -eq 'P2' }).Count
# 4) 引用（期望 10 个不同 ID，60 条全部带引用）
([regex]::Matches(($lines -join "`n"),'\[S(\d{2})\]') | ForEach-Object { $_.Groups[1].Value } | Sort-Object -Unique) -join ','
```

最终校验结果（2026-11-28，写入 notes 前最后一次运行）：
- `O_heads=60`、`field_lines=480`、`targets_total=60 with_lineno=60`、`risk_parse_ok=60`、`distinct_risk=低,高,中`
- `P0=8 P1=22 P2=30`、`title_max=29`、`max_现状/建议_len=144`、`方案 3 行 ×60`
- `items_with_citation=60`、`cite_occurrences=135`、`distinct_ids=10`（S01,S02,S03,S15,S16,S36,S37,S38,S39,S40）
- 文件属性：`opt-02-metadata-path.md` 62335 bytes、SHA256 前缀 `A32066BCA44D1A42`、无 BOM；`opt-p2-selfcheck.md` 约 10.6 KB。
