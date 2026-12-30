# 21 file 包会话全记录与可复用规程（2026-11-28）

> 性质：**过程沉淀**。本次会话从"读懂 `src/file`"一路做到"实现 29 条命令 + 三轮缺陷/安全修复 + 文档/测试/提交"。
> 本文把过程、事实、根因、验证方法固化成可复用规程；**当前代码事实以此文与 `doc/file/file-class/12-cli-reference.md` 为准**。
> 历史基线：`ai/kb/18-file-package.md`（43 条动作时代的解剖，仍可看五层结构，但数字已过期）。
> 自动约束：仓库根 `AGENTS.md`（DSH 每个会话自动加载）；技能卡：`ai/skills/iwant-file-class/SKILL.md`。
> 思维体系与"会思考的代码"：`ai/kb/22-iwant-thought-system.md`、`ai/kb/23-thinking-code-blueprint.md`、`ai/kb/24-package-worldview-map.md`。

## 0. 一页速览

| 项 | 值 |
| --- | --- |
| 起点 | `src/file`：7 文件 / 1,370 行 / 3 类 / 43 动作 |
| 终点（2026-12-30 File Tree 后） | **19 文件 / 9 类 / 73 动作**；`file.cpp` 1,313 行；6 个 worker 共 5,989 行（`fileTree.cpp` 4,479 行） |
| 新增命令 | 30 条：29 条（write/append/truncate/touch/stat/type/times/chmod/du/head/tail/wc/od/grep/mkdir/rmdir/walk/tree/glob/sha256/verify/cmp/realpath/normalize/basename/dirname/ext/join/temp）+ `ftree`（File Tree 子系统） |
| 修复 | 12 处既有缺陷 + 17 项 C++ 边界 + 11 项安全 = **40 项** |
| 验证 | 编译 0 warning；smoke 60/60；security 12/12；bat 39/39；Linux-musl 6/6；Linux File Tree 门禁 API 179 + CLI 166（normal/ASan/_GLIBCXX_DEBUG） |
| 交付物 | `doc/file/file-class/01–13`；`data/` 机器可读；`demo/` 可运行；`refsrc/` 参考实现 |
| Git | 基线 tag `file-class-baseline` → `03f4828c`；提交 `4f44f0a3`、`df194d9f` |

## 1. 会话时间线（逐阶段）

| # | 阶段 | 关键动作 | 产出 | 教训 |
| ---: | --- | --- | --- | --- |
| 1 | 摸底 | 读 `src/file` + `object/` 内核 + `action/` 表机制 | 事实基线（行号级） | 框架有两套派发：`Object::deal_action` 与 `Cfile::do_action`，后者是 if 链 |
| 2 | 知识库 | 8 个子智能体并行写草稿（框架/API/CLI/风格/缺陷/文献/5 区优化） | `doc/01–07` | 先写 `_brief.md` 固定事实与模板，避免各写各的 |
| 3 | 300 条优化 | 5 区 ×60 条，脚本校验编号/字段/引用/近似重复 | `07-optimizations/` + CSV/JSON | 编号是契约；跨区 8 组"同根因"只实施一次 |
| 4 | 参考实现 | `refsrc/` 2137 行 C++17（RAII/原子写/SHA-256/Myers/BITn 表） | `09` + 44 项测试 | 用 Zig 自带 clang 绕过"无 Windows SDK" |
| 5 | 命令目录 | 43→124 条命令设计（14 族），发现 64 位动作位不够 | `10` + `commands.json` | 命令身份必须与 `ACTION_T` 位掩码解耦 |
| 6 | 落地实现 | 5 个 worker + 29 命令 + 12 处修复 | `src/file` 17 文件 | 严格照抄现有风格（Tab/`this->`/`#if`/`.i` 表） |
| 7 | 验证壳 | 最小 `Object` 桩 + Zig 编译真实 `src/file` | `ai/file-class/validation/` | 桩会**掩盖**头文件缺失（`<vector>`），必须单独审 |
| 8 | 第二轮审查 | 默认参数、`size_t -1`、32 位 `long`、junction 递归、1 MiB 栈缓冲 | 17 项修复 | "能跑"≠"无 bug"；默认值只在"未提供"时生效 |
| 9 | 安全审计 | 缺失文件误判、临时文件抢占、写返回值、无界内存 | 11 项修复 | 可预测临时名 + 非独占创建 = 抢占漏洞 |
| 10 | CLI 文档 | 72 条逐条帮助 + 动作表自动生成 | `12` | 文档表格由 `gen_cli_tables.py` 生成，不手抄 |
| 11 | 测试包 | `demo/file.exe` + `test_file.bat`（39 项） | `demo/` | cmd 的 `errorlevel` 按有符号比较：-1 检测不到 → 出口映射为 1 |
| 12 | 固化 | 提交规范、`AGENTS.md`、本 playbook | 永久约束 | 一行英文提交、3 次推送上限、AI 产物放 `ai/` |

## 2. 当前代码事实

| 事实 | 值 | 位置 |
| --- | --- | --- |
| 源文件 | 17（7 旧 + 10 新） | `src/file/` |
| 类 | 8：`Cfile` `CfileAllot` `CfileMem` `CfileMeta` `CfileText` `CfileDir` `CfileHash` `CfilePath` | — |
| 动作 | 73 条 + 锚点 = 74 行；枚举 74（`none` + 73）；**顺序值，非 BITn** | `file_action.h` / `.i` |
| `Cfile` 成员 | 17 个公有字段、55 个声明、52 个逻辑函数（+2 构造 +1 析构） | `file.h` |
| 参数槽 | `f_name`、`s_output_fname`、`s_term`、`s_data`、`s_offset`、`s_size`、`s_time`、`recursive`、`swap_start/size`、`display_type` | `file.h` |
| 新 worker | Meta 30+382、Text 33+364、Dir 28+255、Hash 23+225、Path 27+253（按当前文件行数会有±数行漂移） | `file*.{h,cpp}` |
| 命令表 | 73 条动作全表（43 旧 + 30 新）；`data/actions.json` 已导出 73 条（HELP 从 `file_action.h` 读取）；`tree` 选项与 `ftree` 子命令见 `doc/.../15-file-tree.md` | — |

## 3. 五层框架与本包映射

```
src/file/                          package（目录 = alias = MK_TAG）
  file.h/.cpp                      namespace n_file + class Cfile（唯一命令对象）
  file_action.h / file_action.i    command（枚举）+ action（HELP 宏 + 表 + 锚点 + COUNT）
  fileMeta/Text/Dir/Hash/Path.*    worker（能力实现，不注册动作）
  fileAllot.*                      worker + POD（历史遗留，Cfile 未引用）
```

包内三角色：命令对象 `Cfile`、worker（5 个新类 + `CfileAllot`）、POD（`CfileMem`）。

## 4. 三轮审计：40 项问题与根因分类

### 4.1 第一轮：既有缺陷 12 项

| 类别 | 例子 | 修法 |
| --- | --- | --- |
| 区间/长度语义 | `cat` end 少加 start、`f_size` 少 1、`f_read` 短读按 `len` 记账 | 统一 `start/size` 语义；`gcount` 为准 |
| 失败被当成功 | `f_append`/`create` 不查流状态、`cut` 忽略读失败 | 每个失败路径返回 -1 并打印 |
| 越界/溢出 | `swap` 负 size、`checksum` int 溢出、`is_exist_func` `*(cp-1)` | 先用 `size_t` 归一；64 位累加；边界判断 |
| 命令注入/数据丢失 | `merge` 用 `system()` 且先截断输出 | 去 shell；临时文件 + rename |
| 空指针/二进制 | `different` 打印成员指针、`f_find` 用 `strstr` | 打印入参；`memchr+memcmp` |

### 4.2 第二轮：C++/平台边界 17 项

| 类别 | 具体坑 | 规则 |
| --- | --- | --- |
| 默认参数 | `size_t length=-1` 实为 `SIZE_MAX`；`head 0` 被当默认 10 | 默认只在省略时生效；显式 0 保留 |
| 宽度 | Windows `long` 32 位：`cut/swap/cat` 大参数截断成负数 | 偏移/长度一律 `size_t`；`_fseeki64`/`fseeko` |
| 栈 | `merge` 的 1 MiB 栈缓冲 | 分块 ≤64 KiB |
| 头文件 | `fileText.h` 用 `vector/FILE*` 未 include（桩恰好有 → 掩盖） | 头文件自足 |
| 目录 | junction 是 `DIRECTORY|REPARSE_POINT`，递归成环 | 不跟入 + 深度 128 |
| 原子写 | 先 `fopen("wb")` 截断，输出=输入时数据丢 | 临时文件 + rename |
| 校验 | `verify` 短摘要越界读；`normalize` 段数静默丢弃 | 长度/段数/缓冲区显式校验 |

### 4.3 第三轮：安全 11 项

| 类别 | 具体坑 | 规则 |
| --- | --- | --- |
| 缺失文件误判 | `compare/different` 两个都不存在 → `==` 退出 0 | 先查 `f_size==-1` / `addr==nullptr` |
| 临时文件抢占 | 可预测 `<target>.tmp.<pid>` + `fopen` 跟随链接 | `O_EXCL`/`CREATE_NEW`，冲突重试 |
| 写结果 | `cut` 不查 `fwrite` | 短写即失败 |
| 整数/时间 | `times` FILETIME 溢出、`truncate >2^63-1` | 范围校验（CLI + worker 双保险） |
| 内存 | `grep` 无换行大文件按整行缓冲 | 单行 1 MiB 上限 + `...` |
| 缓冲区 | `normalize` 拼接无边界检查 | 每次拼接前检查剩余空间 |

## 5. 安全与健壮性检查清单（改代码前逐条对照）

- [ ] 偏移/长度是 `size_t`，没有经过 `long`/`int` 中转
- [ ] 数字参数用 `strtoll/strtoull` + `endptr` + 范围检查；负数/超大值有明确错误
- [ ] 临时文件同目录独占创建；失败清理；`fflush → fsync/_commit → rename`
- [ ] `fwrite/fclose/fflush` 返回值检查；短写=失败
- [ ] 缺失/不可读文件是错误，不能当空文件
- [ ] 没有 `system()/popen()`；外部输入不拼命令
- [ ] 递归有深度上限；不跟 junction/符号链接目录
- [ ] 固定缓冲用 `snprintf` 并检查返回值；路径长度有上限
- [ ] 内存有上限（行缓冲 1 MiB；分块 64 KiB–1 MiB）
- [ ] 默认参数不吞掉显式 0；`silent` 只抑制诊断不抑制数据
- [ ] 退出码：新命令 0/1；旧命令结果值语义保持并在文档标注
- [ ] 平台差异（`chmod`、junction、`time_t`）有明确行为或 `unsupported`

## 6. 验证配方（唯一可信口径）

```powershell
# 1) 编译真实 src/file（桩见 ai/file-class/validation/stub）
powershell -File ai/file-class/validation/build.ps1       # 0 warning
# 2) 行为
powershell -File ai/file-class/validation/smoke.ps1       # 60/60
powershell -File ai/file-class/validation/security.ps1    # 12/12
cmd /c "doc/file/file-class/demo/test_file.bat nopause"   # 39/39
# 3) 静态一致性
python ai/file-class/tools/file_action_check.py           # errors=0
python ai/file-class/tools/action_table_style.py          # 9 张表 errors=0（表内无 #：HELP 宏在 _action.h；锚点/6 字段/word 不重复）
python ai/file-class/tools/kb_check.py check              # errors=0
python ai/file-class/tools/command_catalog.py check       # errors=0
# 4) POSIX 分支
python -m ziglang c++ -target x86_64-linux-musl -std=c++11 -c -DWINDOWS_OS=0 -DLINUX_OS=1 `
  -I ai/file-class/validation/stub -I src -I src/file -o $env:TEMP\f.o src/file/file.cpp
```

桩边界：demo/验证构建里 `list/find/fr/replace/insert/crc/md5/different` 只验证派发；不要对外宣称它们可用。

## 7. 文档与数据生成链

| 产物 | 生成方式 | 规则 |
| --- | --- | --- |
| `doc/file/file-class/07-optimizations/` | 草稿提升 + `kb_check.py all` 导出 | 300 条编号不可重排；跨区 8 组只实施一次 |
| `data/optimizations.csv/json` | `kb_check.py` 从 07 文档解析生成 | 不手改 |
| `data/actions.json` | `kb_check.py actions` 解析 `file_action.i` 行 + `file_action.h` HELP，导出 73 条 | 全表见 12 附录 A |
| `data/commands.json/csv`、`commands-help.txt` | `command_catalog.py all` 解析 `12` 的 14 张表 | 改命令先改 12 的表 |
| `12` 附录 A 73 条 | `gen_cli_tables.py` 需改读 `file_action.h`（旧脚本从 `.i` 读 HELP 已过期）；当前表手工同步 | 改动作表后重跑/复核 |
| 01–06、08–11 | 草稿经 `promote.py` 加抬头 | 草稿在 `ai/file-class/drafts/` |

## 8. DSH 智能体与技能

- 预设 `file-class` 已安装（bundle：`ai/file-class/agent/`，`customSkillDirs` → `ai/skills`）。
- 技能卡：`ai/skills/iwant-file-class/SKILL.md`（事实卡 + 行动规程 + 文档索引）。
- 永久约束：仓库根 `AGENTS.md`（本会话新建，DSH 自动加载；开机承诺 0 warning/60/12/39 等门禁）。
- 新会话正确姿势：先读 `AGENTS.md` → `ai/kb/21`（本文）→ `doc/file/file-class/12`。

## 9. Git 与网络

- 基线：`git tag file-class-baseline 03f4828c`（原代码），本次实现提交 `4f44f0a3`。
- 提交信息：一行英文 `Add|Update|Fix` + 具体 class/file/function，≤72；规范 `doc/file/file-class/13-commit-convention.md`。
- 国内 GitHub 不稳定：**最多重试 3 次**，失败则保留本地、报告并等待。
- `.gitignore` 排除：`ai/file-class/tools/deps/`（≈363 MB）、`artifacts/`、`*.exe/*.pdb/*.o`。

## 10. 已知限制（不要静默"修掉"）

| 限制 | 说明 |
| --- | --- |
| 输出符号链接 | `cut/copy/merge/swap` 目标会跟随链接（与 POSIX 工具一致）；高安全用 `write` |
| UNC | `normalize` 把 `\\server\share` 归一成单分隔符 |
| 窄字符 | 新命令用 ANSI Win32；`\\?\` 长路径/非 ACP 字符可能失败（会报错） |
| TOCTOU | `is_exist`/`stat` 与后续操作之间仍有窗口 |
| 跨卷 rename | 失败返回 1，无复制+删除回退 |
| 旧命令结果值 | `size/cut/walk/glob` 退出码是结果值，>255 取模 |
| 桩命令 | demo 构建中 8 组旧模块仅验证派发 |

## 11. 继续开发（剩余 95 条命令）

1. 在 `10-command-catalog.md` 选 P1 条目（如 `sort/uniq/split/sha1/lock`），先确认对应优化条目状态。
2. 先修依赖条目（例：`sha256` 依赖流式；`grep` 依赖 memmem），再加命令。
3. 新命令实现落点：worker 方法 + `Cfile` 参数槽 + 动作表 + HELP 宏 + `do_action` 分支。
4. 每个命令补 6 场景（正常/缺参/不存在/无权限/超长路径/并发）+ 黄金输出。
5. 跑 §6 全部门禁；更新 `12` 的命令表（然后重跑 `gen_cli_tables.py`）与 `11` 的实现记录。
6. 提交：`Add <command> command for Cfile` 这类一行英文；推送按 3 次规则。

## 12. 文件坐标速查

| 内容 | 路径 |
| --- | --- |
| 永久约束 | `AGENTS.md` |
| 本文 | `ai/kb/21-file-class-playbook.md` |
| 技能卡 | `ai/skills/iwant-file-class/SKILL.md` |
| 框架/API/CLI/风格/缺陷/文献 | `doc/file/file-class/01–06` |
| 300 条优化 / 路线图 / 参考实现 | `doc/file/file-class/07 / 08 / 09 + refsrc/` |
| 124 条命令目录 / 实现记录 / CLI 帮助 / 提交规范 | `doc/file/file-class/10 / 11 / 12 / 13` |
| 验证壳 / 测试 | `ai/file-class/validation/` |
| 可运行 demo | `doc/file/file-class/demo/` |
| 工作区（草稿/自检/工具） | `ai/file-class/` |

## File Tree 扩展（2026-12-30 R1）

- 新增 `CfileTree`（`src/file/fileTree.h/.cpp`，299 + 4,479 行）与 `ftree` 动作；`tree` 无选项保持旧输出，新增 `--depth/--limit/--follow/--no-hidden/--attrs/--json/--sort`；`ftree` 提供 `tree/stat/find/lca/hash/check/mkdir/touch/remove/rename/chmod/times`。
- 以 `src/tree` 为容器与算法库：`Ctree` 所有权、`tree_node` 父子/标签、`Ctree_algo` 遍历/LCA/距离、`Ctree_generic` 快照哈希/相等、`tree_payload` owned custom metadata（`filetree.meta.v1`）。
- 验证门禁：`python3 ai/file-class/validation/file_tree_check.py [--asan|--debug]`（Linux，API 179 + CLI/差分 166）；`build.ps1` 已把 `fileTree.cpp` 与 `src/tree/*.cpp` 纳入验证壳，`tree_main.cpp` 提供 `--api-selftest`。
- 安全：默认不跟随链接；`--follow` 用 dev/ino 防环；`max_entries`/深度硬上限；操作拒绝 `..`/绝对路径/根/符号链接中间件；递归删除不跟随链接。
- 限制：Windows 未实跑；TOCTOU 窗口沿用 OS 路径调用；非 UTF-8 名称 JSON 转义；详见 `doc/file/file-class/15-file-tree.md` §6。
