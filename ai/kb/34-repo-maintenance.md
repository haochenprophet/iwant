# 34 仓库维护规则（AI 自主执行版）

> 适用对象：在本仓库（`E:\github\iwant`）上工作的 AI 代理，以及按同一套规则做事的人。
> 配套工具：`ai/tools/check_hygiene.py`（卫生门禁）、`.github/workflows/ci.yml`（CI）、`AGENTS.md` §5/§7（命令与提交）。
> 本文只写"怎么判断、怎么动手、什么时候必须停"，不重复 `AGENTS.md` 的编码规范。

## 0. 一句话目标

**让仓库始终处在"新克隆可构建、任何改动可回滚、当前状态可用一句话说明"的状态。做不到，就停下来报告，不要赌。**

## 1. 五条第一性原理

| # | 原理 | 落到操作上 |
| --- | --- | --- |
| P1 | **最小充分变更** | 一个 diff 能一句话说清；能只改 1 行不改 10 行；格式化与语义改动分开提交 |
| P2 | **证据优先** | 结论必须带命令输出或 `path:line`；不写"应该可以"；跑不了就写"需实测确认" |
| P3 | **可逆性分级** | 读取 < 新建 < 修改 < 删除 < 历史重写；每升一级，要求更多证据/确认 |
| P4 | **单一事实源** | 动作表是命令词的唯一来源，`gate_last.txt` 是数字的唯一来源，`.gitattributes` 是换行的唯一来源 |
| P5 | **幂等** | 巡检、格式化、生成脚本连跑两次结果一致；不一致先修脚本再改仓库 |

## 2. 每次会话的固定巡检（30 秒）

```powershell
git status -sb                                  # 分支、ahead/behind、脏文件
git log -3 --format='%h %ad %s' --date=format:'%m-%d %H:%M'
git status --porcelain=v1 -uall | Measure-Object -Line
git diff --check                                # 空白
python ai/tools/check_hygiene.py                # H01..H08
```

判据（任一命中即为"状态异常"，按 §13 决策树处理）：

| 信号 | 含义 | 级别 |
| --- | --- | --- |
| `UU/AA/DD` 冲突、`MERGE_HEAD` 存在 | 合并/变基未完成 | P0 |
| `?? src/...` | 有源码没入库，克隆必坏 | P0 |
| `git diff --check` 有真实尾随空格 | 新增行带脏字符 | P2 |
| 混合换行（同一文件 CRLF+LF） | 编辑器/脚本写坏 | P2 |
| 根目录 `*g_code.*`、`.code/`、`*.TMP`、`*~` | 测试/编辑器残留 | P1 |
| 未跟踪 >5 MiB 文件 | 可能是误放大二进制 | P1 |
| `ahead N` 长期不推 | 本地有未备份提交 | P1 |
| 暂存区有非本次文件 | 可能误 `git add` | P1 |

## 3. 三态模型：什么算"异常"

- **clean**：`git status` 无输出。
- **modified**：已跟踪文件被改——是工作，不是异常；异常的是"改了但不属于本轮主题"。
- **untracked**：新文件——是工作还是垃圾，用 §4 判定。

异常 = 上述任一信号 + 无法用一句话解释"它为什么在这里、下一步谁处理"。

## 4. 入库 / 忽略 判定

**必须入库**：`src/**` 源码与头文件、`ai/**/validation/` 门禁脚本与夹具、`ai/**/tools/` 工具、`ai/kb/` 知识库、`doc/**` 文本文档、`database/` schema、`.github/**`、根目录 `.gitignore/.gitattributes`。

**必须忽略**（已在 `.gitignore`，新增同类要补规则）：构建产物（`*.exe *.pdb *.o *.obj *.lib *.dll`）、临时（`*.TMP *~ *.orig *.rej *.bak`）、生成物（`*g_code.*` 非模板目录、`gen_table/`）、`deps/`、`artifacts/`、`__pycache__/`。

**按情况**：二进制文档/PDF/音频/压缩包 >5 MiB——默认不入库；确有价值走 LFS 或外部链接，并在 `doc/` 写来源。

目录约定（新工作按此落位）：

| 目录 | 只放什么 | 不放什么 |
| --- | --- | --- |
| `src/<pkg>/` | 产品源码、动作表、该包头文件 | 测试产物、日志、临时脚本 |
| `ai/<area>/validation/` | 可复跑的门禁（build/smoke/check）与夹具 | 运行产物（应进 `artifacts/`） |
| `ai/<area>/artifacts/` | 运行输出、日志、快照（**整目录忽略**） | 源码、文档 |
| `ai/kb/` | 知识库文档与机器可读数据 | 一次性草稿 |
| `ai/tools/` | 跨 area 的通用工具（如 `check_hygiene.py`） | 某包的私有脚本 |
| `doc/` | 交付文档（文本优先） | 生成物、临时文件 |
| 仓库根 | 只放项目级配置 | 任何测试输出 |

**判定树**：新文件 → 是源码/脚本/文档？→ 入库；是产物/日志/缓存？→ 删除并确认 ignore 命中；拿不准？→ 放 `ai/<area>/artifacts/` 并在报告里列为待定。

## 5. 提交规则

一主题一提交。提交前五步：

1. `git status --porcelain -uall` 重新读一遍（并发环境下状态可能已变）；
2. `git add -- <显式路径>`，**禁止 `git add -A`**；
3. `git diff --cached --name-status` 逐行确认，出现不属于本主题的文件就 `git restore --staged`；
4. `git diff --cached --check` 必须为空；
5. 跑对应门禁（§6），把输出粘进报告。

消息：一行英文，动词开头（`Add|Update|Fix|Remove|Refactor`），≤72 字符，具体到类/文件/动作，不加 body、不加 emoji、不加 `feat:` 前缀。

禁止：提交二进制/产物；提交半成品让别人"接着编"；把别人的在途改动顺手带上；为了"干净"去 `git checkout --` 或 `git clean` 别人的文件。

## 6. 门禁（顺序固定，失败即停）

```text
静态检查 → 编译（0 warning）→ 行为（smoke/security/demo）→ 跨平台编译 → 卫生
```

- 静态：`action_table_style.py`、`file_action_check.py`、`kb_check.py`、`command_catalog.py`、`check_hygiene.py`
- 编译：`ai/file-class/validation/build.ps1`、`ai/code-package/validation/build.ps1`、`ai/net-class/validation/build.ps1`
- 行为：对应 `smoke.ps1` / `smoke.py` / `security.ps1` / `demo/test_file.bat`
- 跨平台：`zig c++ -target x86_64-linux-musl ...`（file、net）
- 卫生：`python ai/tools/check_hygiene.py`

新增一个包时，必须同时补齐五件套：动作表（`.i`）+ 帮助宏（`_action.h`）+ `validation/` 门禁 + `AGENTS.md` §5 一行 + CI 一个 step。少一件视为未完成。

## 7. 分支、标签、推送

- 小修可直推 `master`；功能/重构用 `round/<name>` 分支，CI 绿后合并。
- 每轮绿灯打 tag：`<area>-p<NNN>`（如 `code-package-p164`）或 `repo-hygiene-YYYY-MM-DD`。
- 推送失败重试 ≤3 次；仍失败则保留本地提交并报告"ahead N, 未推送"，不要 force-push。

## 8. 安全红线（硬停，先问）

- 不删 `.git/`、不删用户文档、不动 `C:\Windows` 等系统目录；
- 不 `git reset --hard`、不 `git clean -xdf`、不 `push --force`、不重写已推送历史；
- 删除任何东西前：打印绝对路径清单，确认在仓库内、且是 untracked/ignored/可再生；
- 任何不可逆操作（删分支、删 tag、清空目录、改写历史）必须得到用户明确同意。

## 9. 空白、换行、编码

- 仓库用 `.gitattributes` 的 `* -text` **逐字节保存**，不做 EOL 转换；新文件跟随同目录多数派（`src/code` 多为 CRLF，`src/file` 多为 LF）。
- 本地配置 `core.whitespace=cr-at-eol`，否则 CRLF 会被 `git diff --check` 误报为尾随空格。
- 只对**新增行**清尾随空格；整文件重排单独提交，不混进功能提交。
- 同一文件不允许 CRLF/LF 混存；`check_hygiene.py` 的 H01 会拦。

## 10. 大文件与历史

- 新二进制 >5 MiB：默认不入库；确需入库走 LFS，并在 `doc/` 记来源与校验和。
- 已进历史的大文件：不擅自重写历史；先报告体积清单，由用户决定是否 `filter-repo`。
- 定期 `git count-objects -vH` 观察 `.git` 体积；异常增长先查大对象再谈 gc。

## 11. 文档与数字

- 文档里的数字必须来自命令输出或 `gate_last.txt`，不手抄；
- 行为变了（命令词、退出码、帮助文本、动作位），同一次提交内更新对应文档（`doc/**`、`ai/kb/**`）；
- 文档与代码冲突时以代码为准，并在报告中标注冲突点。

## 12. 报告格式（每次维护固定五段）

1. **总览**：分支/HEAD/ahead/脏文件数/冲突数；
2. **变更**：本轮改了什么（文件 + 行数 + 提交号）；
3. **门禁**：每条命令的结果（数字，不写"通过"）；
4. **风险**：P0–P3，每条带证据与建议动作；
5. **下一步**：最多 3 条可执行建议。

## 13. 决策树

```text
发现异常
├─ 冲突/未完成合并？        → 停止改动，先解决或报告（P0）
├─ 未跟踪源码？            → git add + 提交（P0）
├─ 是产物/临时/日志？      → 删除，并确认 ignore 命中（P1）
├─ 是别人的在途改动？      → 不动，写入报告（P1）
├─ 只是格式/空白？        → 只改新增行；批量重排单独提交（P2）
├─ 大二进制？              → 报告体积与来源，等确认（P1）
└─ 拿不准？                → 停止，向用户提问
```

## 14. 自动化清单

| 工具 | 作用 | 触发 |
| --- | --- | --- |
| `ai/tools/check_hygiene.py` | H01 混合换行 / H02 新增行空白 / H03 未跟踪源码 / H04 残留 / H05 `.gitattributes` / H06 `core.whitespace` / H07 大文件 / H08 暂存残留 | 每次会话 + CI |
| `.github/workflows/ci.yml` | Windows 三门禁 + 静态检查；Ubuntu POSIX 编译 | push / PR |
| `ai/file-class/tools/action_table_style.py` | 动作表 13 张表结构/对齐/锚点/word 唯一 | 改表后 |
| `ai/code-package/validation/code_test.ps1` | code.cpp 30 用例 | 改 code 包后 |

可选：`.git/hooks/pre-commit` 跑 `check_hygiene.py --strict` 与动作表检查（<2 秒）。

## 15. 维护日志模板

```markdown
## YYYY-MM-DD 仓库维护
- 动作：<入库 N 文件 / 清 M 个残留 / 修 K 处格式>
- 提交：<hash> <message>（ahead N）
- 门禁：hygiene errors=0；build ok；smoke pass=X fail=0
- 风险：<P 级 + 证据>
- 回滚：git revert <hash> / 删除 <path>
```

## 16. 与其他文档的关系

| 文档 | 分工 |
| --- | --- |
| `AGENTS.md` | 硬性编码规范、门禁命令清单、提交/推送规则 |
| 本文 | 判断与流程：什么算异常、什么该入库、何时停 |
| `ai/kb/08-conventions.md` | 包级命名/布局约定 |
| `ai/kb/17-object-style.md` | 类级代码风格 |
| `doc/file/file-class/13-commit-convention.md` | 提交信息细则 |

**冲突处理**：`AGENTS.md` 与本文冲突时以 `AGENTS.md` 为准；两者都与代码冲突时以代码为准，并在报告中记录。
