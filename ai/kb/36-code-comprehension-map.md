# 36 全代码理解地图：iwant 的空间、时间与证据

> 性质：理解型 KB（地图层）。配套技能：`ai/skills/iwant-code-comprehension/SKILL.md`；
> 方法论：`ai/kb/35-accumulation-thinking.md`；机器数据：`ai/kb/codebase-map.json`
> 由 `python ai/tools/codebase_survey.py` 生成（勿手改 JSON）。
> 基线：以 `git rev-parse --short HEAD` 为准；规模数字随时增长，精确值看 JSON（由脚本生成，不含易变字段）。

## 0. 快速事实（生成于 `codebase-map.json`）

| 指标 | 数值 | 口径 |
| --- | ---: | --- |
| `src/` 顶层包目录 | **101** | 每目录一个 namespace |
| `.cpp/.h` 文件 | **6357** | 排除 x64/Debug/Release/ipch 等产物目录 |
| 代码行 | **207,729** | `.cpp + .h` 物理行 |
| `class Cxxx : public Object` 声明 | **2735** | 头文件文本匹配；含 `Osetting` 派生 |
| `*_action.i` 动作表 | **14 张** | 含锚点行 |
| 动作表行（含锚点） | **419** | 统计所有 Action 行 |
| `deal_cmd` 覆盖 | **16** | 命令入口自定义实现 |
| `do_action` 覆盖 | **14** | 动作分派自定义实现 |
| `doc/` markdown | **235** 篇 / 39 个主题目录 | `doc/**/*.md` |
| `ai/kb` `.md` | **38**（本文件后） | 00–36 + README |
| `ai/skills` 技能 | **13** | 每目录一张 SKILL.md |
| 验证工程 `build.ps1` | **5** 个 | file-class/code-package/net-class/path-class/interpret |
| git tag | **186** | 里程碑与循环快照 |

刷新命令：

```powershell
python ai/tools/codebase_survey.py          # 重新生成 JSON
python ai/tools/codebase_survey.py --check  # 校验是否过期
```

## 1. 顶层目录职责

| 目录/文件 | 职责 | 注意 |
| --- | --- | --- |
| `src/` | 唯一有效源码根，101 包 | **不要**改 `include/`（过期镜像） |
| `ai/` | KB、技能、验证工程、工具、历史分析产物 | 生成/分析物放这里 |
| `doc/` | 39 个主题域文档（file/path-class/code-database/net-class/coding-mastery/…） | 交付文档放这里 |
| `batch/` | 批量生成/构建脚本（`*.bat/*.sh`） | 与 `src/code` 生成器配合 |
| `database/` | SQL 表结构（organization 等） | 存储层真相 |
| `winIwant/` | VS 解决方案与产物 | 产物不入库 |
| `website/` | 站点资源 | 与构建无关 |
| `README.md` | 作者宣言 + 8 条编码规则 + 构建说明 | 已知 5 处与现状偏差 |
| `AGENTS.md` | AI 工作规则、门禁、提交/推送规则 | 会话自动加载 |

## 2. 空间地图：包的五个世界

来自 `ai/kb/24-package-worldview-map.md` 的五界分类（101 包）：

| 世界 | 代表包 | 作用 |
| --- | --- | --- |
| 造物（现实实体） | car、airplane、rocket、satellite、warship、mars、earth、star_sign、money、company… | 词条/模型为主，业务闭环少 |
| 语词（语言要素） | const、keyword、syntax、grammar、comment、tag、instruction、symbol… | 语言/语法建模 |
| 语法/命令（动作机制） | action、class、command、main、code、build、make、makefile、template… | 代码生成与命令框架 |
| 器官（系统能力） | file、path、uri、socket、http、ftp、smtp、net、os、sys、timer、exec… | 真实可运行能力的主要落点 |
| 名册（数据/知识） | database、sql、my_sql、stock_db、dictionary、knowledge… | 存储与知识 |

依赖方向（读代码时从下往上）：

```text
L0 内核      object / action / bit / data / template / syntax / uuid / time / move / relation / os
L1 语言镜像  cstdio / cstdlib / ctime / ctype / math / func / ex_func / string …
L2 系统能力  file / path / uri / socket / http / ftp / smtp / net / sys / exec / timer
L3 生成与元  class / code / main / make / build / batch / actiongen
L4 数据/域   database / sql / my_sql / stock_db / car / rocket / …
```

上层依赖下层；反向引用（域包调用生成器）要显式记录。

## 3. 包解剖七件套（读任何包的固定骨架）

```text
src/<pkg>/
  <pkg>.h / <pkg>.cpp      # 命令对象 C<pkg>（唯一 deal_cmd）
  <pkg>_action.h / .i      # 动作枚举 + Action[] + HELP + COUNT
  <worker>.h / .cpp        # worker/POD（无动作）
  Makefile（可选）
  .cpp 末尾 #if <PKG>_TEST 自测 main
```

命令控制流（唯一闭环）：

```text
入口 main / harness
  → dispatch_cmd / deal_cmd
    → isMe(argv[1]) 命中命令对象
      → deal_cmd 六步：数量 → cmd → silent → get_action → set_action_parameter → do_action
        → do_action 分派（查表或 if 链）
          → worker / OS / 网络 / 存储
```

## 4. 时间地图

| 层 | 证据 | 例子 |
| --- | --- | --- |
| 提交 | `git log --oneline` | 每轮一个原子 commit |
| 里程碑 tag | `git tag --list`（186 个） | `file-class-baseline`、`code-package-p172`… |
| 轮次编号 | KB/doc 的 P0–P177、阶段 1/2、第 N 轮 | code 包、path 类库 |
| 循环日志 | `ai/loop/` | object-cosmos 逐轮备份 |
| 基线文档 | `ai/kb/18`（历史基线）vs `21`（最新） | 数字过期要交叉核对 |

读历史的目的：判断"这个能力是哪次积分来的、修过哪些缺陷、现在是否仍成立"。

## 5. 证据地图（谁说了算）

| 证据 | 可信度 | 位置 |
| --- | --- | --- |
| 源码 + 验证工程 | 最高 | `src/` + `ai/*/validation` |
| smoke/矩阵 JSON | 高 | `ai/*/validation/smoke.py`、`*_matrix.json` |
| KB | 中 | `ai/kb`（含本文；数字以 codebase-map.json 为准） |
| doc | 中 | `doc/**`（设计意图与历史） |
| 根 README | 低（已知 5 处偏差） | 宣言，不等于现状 |

### 验证矩阵（可复跑规格）

| 工程 | 构建 | 行为断言 | 说明 |
| --- | --- | --- | --- |
| `ai/file-class/validation` | `build.ps1` | smoke 60 / security 12 / demo 39 | file 包真实源码 + 最小 Object 桩 |
| `ai/code-package/validation` | `build.ps1`/`build_vcs.ps1`/`build_gen.ps1` | smoke 641 / diff 224 / transport 66 / gitfmt 33 矩阵 | code 包与 vcs 全链路 |
| `ai/net-class/validation` | `build.ps1`/`linux.ps1` | smoke 36 + actions_check | uri/socket/http/ftp/smtp |
| `ai/path-class/validation` | `build.ps1` | smoke 492 + actions_check 64 动作 | path 两阶段 |
| `ai/interpret/validation` | `build.ps1` | 以该目录 README/脚本为准 | 解释器验证 |

**stub 边界**：验证工程用最小 `Object` 桩，不等于完整对象宇宙；结论要注明"stub 验证"还是"全量工程"。
尚未验证的分支（如 path 的 POSIX 运行、symlink 权限等）必须在文档里标出。

## 6. 阅读路线

| 目的 | 路线 |
| --- | --- |
| 第一次接触 | `AGENTS.md` → `ai/kb/README.md` → `00-readme` → `01-overview` → `02-architecture` → `03-object-model` → `12-repo-map` |
| 找包/职责 | `05-modules` → `24-package-worldview-map` → `ai/modules/<pkg>.md` |
| 改对象内核 | `03-object-model` / `16-object` / `17-object-style` → `src/object` |
| 改生成器 | `04-codegen` / `20-batch-codegen` → `src/code` + `batch/` |
| 改 file 包 | `21-file-class-playbook` → `doc/file/file-class/` → `ai/file-class/validation` |
| 改 path 类库 | `doc/path-class/` → `ai/path-class/` → `ai/path-class/validation` |
| 改 code/数据库 | `25-code-database-kb` → `doc/code-database/` → `src/code` |
| 改网络 | `32-uri` / `33-socket-net-stack` → `doc/net-class/` → `ai/net-class/validation` |
| 接维护任务 | `34-repo-maintenance` → `AGENTS.md` |

## 7. 30 分钟读懂任一包（SOP）

1. 目录 + `<pkg>.h`：类、成员、覆盖的虚函数；
2. `<pkg>_action.h/.i`：动作全集与命令词；
3. `deal_cmd` / `do_action` / `set_action_parameter`：命令语义与错误路径；
4. 选一条命令追到 worker/OS/网络/存储；
5. 跑该包验证工程（build + smoke）确认行为；
6. 填理解矩阵（见 §8），未实测项写"需实测确认"；
7. 写 10 行结论：真实能力 / 词条占位 / 缺口 / 证据行号。

## 8. 理解矩阵（跨会话账本）

| 子系统 | 空间 | 入口 | 控制流 | 数据流 | 测试 | 文档 | 缺口 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| object 内核 | ✅ | ✅ | ✅ | ⚠️ | ⚠️ | ✅ | 家族无环检测、relation 二级语义 |
| action/表机制 | ✅ | ✅ | ✅ | ✅ | ⚠️ | ✅ | 位宽 64 已满 |
| code 生成器 | ✅ | ✅ | ⚠️ | ⚠️ | ✅ | ✅ | 生成物一致性 |
| file 包 | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | TOCTOU、退出码残留 |
| path 类库 | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | POSIX 运行未测 |
| code 数据库 | ✅ | ✅ | ⚠️ | ⚠️ | ✅ | ✅ | 多语言流水线完整度 |
| 网络包 | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | TLS/协议边界 |

状态：✅ 已核到代码/测试；⚠️ 有文档未实测；❌ 未知。**矩阵只增不减**，每次理解都更新证据列。

## 9. 常见陷阱

1. 动作行数含锚点 → 能力数要减 1；
2. 词条类（只有 `my_init`）不等于能力；
3. 死代码：`Object::deal_action` 在 file 包是死派发；`Ctimeline/Ctimetree` 是模型占位；
4. 文档数字过期（`ai/kb/README.md` 的 6201 文件/3117 类 vs 当前 survey 6357/2735，口径不同，以 JSON 为准）；
5. `include/` 是过期镜像，不参与编译；
6. `.ps1/.md` 多为 CRLF，C++ 有 LF；跨编码编辑会破坏解析；
7. 验证工程是 stub 边界，别把 stub 行为当全量结论；
8. 返回码混用（结果值当状态码）是历史遗留，新代码用三态契约。

## 10. 维护协议

1. 代码增量落地后：`python ai/tools/codebase_survey.py` 刷新 `codebase-map.json`；
2. 提交前：`python ai/tools/codebase_survey.py --check`（防过期）、`python ai/tools/check_hygiene.py`；
3. KB/技能/索引同轮更新（本文的地图数字只引用 JSON，不在正文硬编码唯一副本）；
4. 新子系统理解完成后：更新 §8 矩阵 + 对应 skill 的路由表；
5. 重大里程碑：更新 KB README 导航与 AGENTS 的“真相来源”表。
