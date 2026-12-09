---
name: iwant-code-comprehension
description: 系统理解 iwant 全仓库代码的技能：三张地图（空间/时间/证据）+ 包解剖七件套 + 能力端到端追踪 + 理解矩阵与 30 分钟读懂任一包的路由；给出真实规模数字、验证工程位置、阅读陷阱清单与可复跑的清点命令。配套知识库 ai/kb/35、36 与机器可读 ai/kb/codebase-map.json。
---

# iwant 全库代码理解技能

## 何时用我

- 要"搞懂这个项目到底是什么"或"读懂全部代码"；
- 接到一个陌生包/子系统，需要在 30 分钟内建立准确心智模型；
- 要判断一段能力是真实实现还是词条占位；
- 要扩包、改协议、做跨包重构，先做影响面分析；
- 要写代码理解报告/KB/技能，而不是零散笔记。

## 第一原则

> 理解代码 = 在空间（包/类/动作）× 时间（提交/轮次）× 证据（文档/测试/实测）上重建系统的积分历史。
> 不要"猜设计"，要"找证据"；每个结论必须能落到 `路径:行号` 或可复跑命令。

## 三张地图（先建立坐标）

### 1. 空间地图（规模来自 `ai/kb/codebase-map.json`）

| 维度 | 实测 | 说明 |
| --- | --- | --- |
| `src/` 包目录 | **101** | 每个目录 = 一个 namespace + `C<pkg>` 类 |
| `.cpp/.h` 文件 | **6357** | 约 **20.8 万行** |
| `Object` 派生类声明 | **2735** | `class Cxxx : public Object`（含 `Osetting` 派生） |
| 动作表 | **14 张**、**419 行**（含锚点） | `<pkg>_action.i`，`ACTION_T` 位掩码 |
| `deal_cmd` 覆盖 | **16** | 命令入口的自定义实现 |
| `do_action` 覆盖 | **14** | 动作分派的自定义实现 |
| 文档 | **235** 篇 md（`doc/`）、**36+** 篇 KB（`ai/kb/`）、**11+** 技能（`ai/skills/`） | 235 篇 doc 分布在 39 个主题目录 |

顶层目录职责（详见 `ai/kb/01-overview.md`、`12-repo-map.md`）：

| 目录 | 职责 |
| --- | --- |
| `src/` | 唯一有效源码根（`include/` 是过期镜像，不要改） |
| `ai/` | 分析资产、KB、技能、验证工程（`ai/*/validation`）、工具 |
| `doc/` | 23 个主题域文档（file/path-class/code-database/net-class/…） |
| `batch/` `database/` `winIwant/` `website/` | 批量脚本、SQL、VS 工程、站点 |
| `AGENTS.md` / `README.md` | 操作规则与作者宣言（两者冲突时以代码为准并报告） |

### 2. 时间地图

- `git tag` 共 **186** 个：`file-class-baseline`、`code-package-p172`…`p177` 等里程碑；
- 提交历史是"积分流水"：`git log --oneline -20`（见 codebase-map.json 的 recent_commits）；
- `ai/loop/` 保存了循环任务的逐轮产出（如 `object-cosmos`）；
- KB 文档里的 P0–P177、阶段 1/2、轮次编号就是时间轴标签。

### 3. 证据地图（谁说了算）

| 证据 | 可信度 | 用法 |
| --- | --- | --- |
| 源码 + 验证工程 | 最高 | 行为真相；`ai/*/validation` 是可复跑规格 |
| smoke/矩阵 JSON | 高 | 能力是否真的被验证 |
| KB / 技能 | 中 | 导航与结论汇总，可能与代码漂移 |
| doc/ | 中 | 设计意图与历史，需抽样核对 |
| 根 README | 低（已知 5 处偏差） | 设计宣言，不等于现状 |

## 包解剖七件套（读任一包的固定骨架）

```text
src/<pkg>/
  <pkg>.h / <pkg>.cpp        # 命令对象 C<pkg>（唯一实现 deal_cmd 的类）
  <pkg>_action.h / .i        # 动作枚举 + Action[] 表 + HELP 宏 + COUNT
  <worker>.h / .cpp          # worker/POD（不写动作，只被命令对象调用）
  Makefile（可选）           # 单包测试构建
  .cpp 末尾 #if <PKG>_TEST   # 独立自测 main
```

核对清单（顺序执行，缺一项就标"未验证"）：

1. 目录名 = namespace 后缀 = `alias`？
2. `C<pkg>::my_init` 是否设置 `name="C<pkg>"`、`alias="<pkg>"`？
3. 动作表是否有 `<pkg>_action.i` 唯一 TU、全零锚点、`<PKG>_ACTION_COUNT` 含锚点？
4. `deal_cmd` 是否走六步（数量→cmd→silent→get_action→set_action_parameter→do_action）？
5. `do_action` 分派是查表还是 if 链？覆盖了哪些动作、漏了哪些？
6. worker 与数据落点（文件/DB/URL/内存）分别是什么？
7. 验证工程在哪（`ai/<pkg>-class/validation` 或 `ai/file-class`）？smoke 断言多少？
8. 文档/KB 是否与代码一致？记录偏差。

## 追踪一条能力的端到端路径

固定链路：

```text
进程入口(main)
  → Object::dispatch_cmd（或直接 deal_cmd）
    → isMe(argv[1]) 命中命令对象
      → deal_cmd 六步
        → get_action 查 <pkg>_action.i
          → set_action_parameter 解析 argv
            → do_action 分派
              → worker 函数/系统调用
                → 数据落点（文件/DB/网络/内存）
```

三个已实测例子：

| 能力 | 链路 | 验证 |
| --- | --- | --- |
| `path_cli normalize` | `cli_main` → `Cpath::deal_cmd` → `do_action` → `CpathParse::normalize` | `ai/path-class/validation/smoke.py` |
| `code_cli vcs log` | `main`/harness → `Ccode::deal_cmd` → `do_action` → `vcs_cmd` → `Ccode_vcs` → `Ccode_vcs_gitfmt` | `smoke.ps1`、`gitfmt_smoke.py` |
| `file cat` | `Cfile::deal_cmd` → `do_action` → `Cfile::cat` → `f_read/display` | `ai/file-class/validation/smoke.ps1`、demo 39 项 |

## 阅读顺序（从宏观到微观）

1. **30 分钟建立全局**：`AGENTS.md` → `ai/kb/README.md` → `01-overview` → `02-architecture` → `03-object-model` → `12-repo-map`；
2. **找包/定界**：`ai/kb/05-modules.md`、`24-package-worldview-map.md`、`ai/modules/<pkg>.md`；
3. **读单包**：`src/<pkg>/` 七件套 + 验证工程 + 该包文档；
4. **读横切能力**：跨包时沿依赖方向读（对象→动作表→生成器→业务包）；
5. **读历史/缺陷**：`ai/kb/13-defects.md`、`10-pitfalls.md`、git log、`ai/loop/`；
6. **写理解报告**：事实/证据/控制流/数据流/风险/未验证/下一步（模板见下）。

## 30 分钟读懂任一包（操作步骤）

1. `python ai/tools/codebase_survey.py` 刷新全库规模（可选）；
2. 列目录 + 读 `<pkg>.h`（类声明、成员、虚函数覆盖）；
3. 读 `<pkg>_action.i` 与 `<pkg>_action.h`（动作全集、词、HELP）；
4. 读 `deal_cmd` / `do_action` / `set_action_parameter`（命令语义）；
5. 挑一条能力追到 worker/系统调用；
6. 跑该包验证工程（build + smoke）确认行为；
7. 用理解矩阵打分并写 10 行结论（哪里是真实实现、哪里是词条、缺口是什么）。

## 理解矩阵（跨会话账本）

对每个子系统填：

| 子系统 | 空间地图 | 入口/命令 | 控制流 | 数据流 | 测试 | 文档 | 缺口 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| object 内核 | ✅ | ✅ | ✅ | ⚠️ | ⚠️ | ✅ | 家族无环检测 |
| path 类库 | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | POSIX 运行未测 |
| code/db | ✅ | ✅ | ⚠️ | ⚠️ | ✅ | ✅ | … |

状态：✅ 已核到代码/测试；⚠️ 文档有但未实测；❌ 未知/缺口。未实测的结论必须写"需实测确认"。

## 快速路由表

| 我想知道 | 先读 | 再看 |
| --- | --- | --- |
| 项目是什么 | `ai/kb/01-overview.md` | 根 README、`24` |
| 对象模型/虚函数 | `ai/kb/03-object-model.md`、`16-object.md` | `src/object/object.h/.cpp` |
| 代码生成 | `ai/kb/04-codegen.md`、`20-batch-codegen.md` | `src/code`、`batch/` |
| 构建/运行 | `ai/kb/06-build-run.md` | `build.sh`、`src/Makefile`、`winIwant/` |
| 包在哪/职责 | `ai/kb/05-modules.md`、`24` | `ai/modules/<pkg>.md` |
| file 包 | `ai/kb/21`、`doc/file/file-class/` | `ai/file-class/validation` |
| path 类库 | `doc/path-class/`、`ai/path-class/` | `ai/path-class/validation` |
| code 数据库/code 包 | `ai/kb/25`、`doc/code-database/` | `src/code`、`ai/code-package/validation` |
| URI/网络 | `ai/kb/32`、`33`、`doc/net-class/` | `src/uri|socket|http|ftp|smtp`、`ai/net-class/validation` |
| 缺陷/坑 | `ai/kb/13`、`10` | 验证失败日志 |
| 维护规则 | `ai/kb/34`、`AGENTS.md` | `ai/tools/check_hygiene.py` |

## 可复跑清点命令

```powershell
python ai/tools/codebase_survey.py          # 重新生成 ai/kb/codebase-map.json
python ai/tools/codebase_survey.py --check  # 校验 map 是否过期

# 规模/结构
(Get-ChildItem src -Directory).Count
Get-ChildItem src -Recurse -File -Include *.cpp,*.h | Measure-Object
Get-ChildItem src -Recurse -Filter '*_action.i'
Select-String -Path src/**/*.cpp -Pattern '::deal_cmd\('

# 验证工程
Get-ChildItem ai -Recurse -Filter build.ps1
Get-ChildItem ai -Recurse -Filter smoke.py

# 历史
git tag --list | Measure-Object
git log --oneline -20
```

## 高发陷阱（读不到真相的原因）

1. **stub 边界**：`ai/*/validation` 用最小 `Object` 桩，不等于完整框架；结论要注明"stub 验证"还是"真实全量"；
2. **动作行数含锚点**：`*_ACTION_COUNT` 含全零锚点，统计动作数要减一；
3. **文档过期**：README 已知 5 处偏差；`include/` 是过期镜像；KB 数字也可能旧；
4. **词条类**：大量类只有 `my_init`（name/alias），没有业务实现——不要当能力；
5. **死代码**：`Object::deal_action` 在 file 包是死派发（action 列为空）；`Ctimeline/Ctimetree` 等是模型占位；
6. **返回码混用**：结果值（字节数/校验和）当状态码的旧代码仍在；
7. **显式证据缺失**：结论必须给 `path:line`；不确定就写"需实测确认"；
8. **CRLF/LF 与编码**：`.ps1/.md` 多为 CRLF，C++ 有些 LF；跨编码编辑会破坏构建/解析。

## 理解报告模板（输出用）

```text
## 结论（3 行）
## 空间：包/类/动作/文件坐标
## 时间：相关提交/tag/轮次
## 控制流：入口→...→落点（带行号）
## 数据流：数据从哪来到哪去
## 验证证据：可复跑命令 + 断言数
## 风险与缺口（含未实测项）
## 下一步（最小增量）
```

## 与 accumulation-thinking 的关系

- 本技能回答"**现在系统是什么**"（空间 × 证据）；
- `iwant-accumulation-thinking` 回答"**如何让系统变大且正确**"（时间 × 积分）；
- 两者共用一张账本：理解矩阵 → 能力矩阵 → 增量计划 → 验证 → 文档 → 提交。

## 配套资产

- KB：[ai/kb/35-accumulation-thinking.md](../kb/35-accumulation-thinking.md)、[ai/kb/36-code-comprehension-map.md](../kb/36-code-comprehension-map.md)
- 机器地图：[ai/kb/codebase-map.json](../kb/codebase-map.json)（由 `ai/tools/codebase_survey.py` 生成）
- 规则：`AGENTS.md`、`ai/kb/00-readme.md`、`ai/kb/34-repo-maintenance.md`
