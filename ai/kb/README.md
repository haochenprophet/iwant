# iwant 知识库（KB）

> 本目录是**代码事实层**知识库：由对 `E:\github\iwant` 全量源码 + 文档的实测扫描得出，供后续会话直接作为上下文使用。
> 生成时间：2026-11-12　扫描范围：`src/`(6201 个 .h/.cpp)、`doc/`、`batch/`、`database/`、`winIwant/`、`website/`、根目录文档。
> 姊妹产物：`ai/skills/iwant/SKILL.md`（可加载的技能卡）；`ai/modules/`、`ai/callgraph/`、`ai/shards/`（早前由豆包生成的逐模块机械分析，见文末说明）。

## 一句话结论

**iwant 不是一个业务系统，而是一个"C++ 万有对象框架 + 自我代码生成器"**：把 C++ 语言要素、libc 函数、x86 指令、SQL 关键字、以及现实世界实体（汽车、卫星、港口、家庭……）统一建模为继承自 `Object` 的类（实测 3117 个类声明），再提供一套模板替换 + action 位掩码 + 家族注册机制，让程序能够**生成自己的源码骨架并装配自己的全局对象宇宙**。

## 关键数字（实测，非估算）

| 指标 | 数值 | 来源 |
| --- | ---: | --- |
| 仓库文件总数 | 21,304 | `Get-ChildItem -Recurse` |
| 仓库体积（不含 .git） | ≈14.9 GB | 主要是 `winIwant/x64/**/*.obj` 编译产物 |
| `src/` 源文件 | 6,201（3115 .h + 3086 .cpp） | 实测 |
| `src/` 代码行 | 122,667（51,230 行 .h + 71,437 行 .cpp） | 实测 |
| 类声明（`src/**/*.h`） | 3,117 | 实测 |
| `src/` 顶层包目录 | 101 | 实测 |
| `include/` 扁平头文件镜像 | 3,068 个 .h | 实测（**已过期**，见 10-pitfalls） |
| `ai/` 豆包分析产物 | 456 个文件 | 实测 |

## 导航

| 文件 | 内容 | 什么时候看 |
| --- | --- | --- |
| [00-readme.md](00-readme.md) | **README 逐节解读**：8 条 coding rule 的代码落点、构建修正、5 处文档偏差 | 第一次读、或按 README 做事前 |
| [readme-map.json](readme-map.json) | README 声明 → 证据 → 状态（机器可读） | 程序化核对 |
| [01-overview.md](01-overview.md) | 项目本质、设计哲学、目录职责、规模 | 第一次接触 |
| [02-architecture.md](02-architecture.md) | 四层架构、依赖方向、全局注册链 | 想理解"整体怎么转" |
| [03-object-model.md](03-object-model.md) | `Object` 内核：字段、虚函数合同、action 表、家族、内存、tag 模板 | 要改核心 / 写新类 |
| [04-codegen.md](04-codegen.md) | 代码生成流水线：模板、`code` 命令、`g_code` 注册、`all_h_include` | 要新增包 / 批量造类 |
| [05-modules.md](05-modules.md) | 101 个包的逐一说明 + 实测规模表 | 找"某功能在哪个包" |
| [06-build-run.md](06-build-run.md) | Linux/Windows 构建、CLI 用法、单类测试 | 要编译或跑起来 |
| [07-data-model.md](07-data-model.md) | MySQL 组织树、`Cmy_sql`、UUID、SQL 对象化 | 涉及存储 |
| [08-conventions.md](08-conventions.md) | README 八条编码规则 + 实证解读 + 新增包清单 | 提交代码前必读 |
| [09-glossary.md](09-glossary.md) | 术语/命名/前缀表 | 看到 `Oxxx`/`Cxxx`/`n_xxx` 搞不清时 |
| [10-pitfalls.md](10-pitfalls.md) | 12 个已证实的坑（含构建、编码、过期目录） | 排障 |
| [11-open-questions.md](11-open-questions.md) | 存疑点与需作者确认的设计 | 深挖前先看 |
| [12-repo-map.md](12-repo-map.md) | 入口文件坐标、关键文件路径索引 | 需要精确跳转 |
| [16-object.md](16-object.md) | **Object 内核规格书**：继承链、生命周期、字段地图、70 个虚函数合同、四张表一致性、动作/执行/内存/模板/信号 | 要改内核或写新对象 |
| [17-object-style.md](17-object-style.md) | **代码风格约束**：10 条必做 / 10 条禁止 / 10 条建议 + 类骨架模板 + 评审清单 + grep 体检 | 提交代码前必读 |
| [18-file-package.md](18-file-package.md) | **file 包解剖（历史基线）**：package→namespace→class→command→action 五层、43 条动作全表、参数槽映射、worker 分层；2026-11-28 已扩到 72 动作，最新见 21 | 学五层范式（注意数字已过期） |
| [19-package-constraints.md](19-package-constraints.md) | **包级约束**：P1-P14 必做 / Q1-Q10 禁止 / R1-R6 建议 + 包骨架 + 9 步 + CI 检查 | 建包/评审包前必读 |
| [file-actions.json](file-actions.json) | file 包 43 条动作的机器可读表（enum/命令词/help/argv） | 工具化/比对 |
| [20-batch-codegen.md](20-batch-codegen.md) | **batch→code→模板 生成机制全解**：两种方言、八步链路、三个模板、脚本家族、12 组实测、G1-G10 缺陷 | 要生成类/改生成器 |
| [21-file-class-playbook.md](21-file-class-playbook.md) | **file 包 2026-11-28 会话全记录与规程**：29 条新命令、72 动作、8 类、三轮 40 项修复、验证门禁、文档生成链、DSH 技能/提交/推送规则 | 接手 file 包、复跑验证、写新命令前必读 |
| [22-iwant-thought-system.md](22-iwant-thought-system.md) | **作者思维体系还原**：手稿 30 条理论 + 五层骨架（存在/关系/时序/群/决策/自举）+ 公式→代码映射 + 作者九大思维特征 + 理论↔代码断层 | 想"彻底理解这份代码为什么这样写" |
| [23-thinking-code-blueprint.md](23-thinking-code-blueprint.md) | **让 C++ 代码具有思维**：九要素模型、八步思维闭环、`src/think/` 类与动作表骨架、阻碍/群效/反馈/收敛算法、P0–P4 路线、10 条验收测试 | 要实现"会思考的代码" |
| [24-package-worldview-map.md](24-package-worldview-map.md) | **101 包世界观地图**：造物/语词/语法/器官/名册五界、词→类→世界三条生成链、未闭合处、新增域包六步 | 找包、建包、理解分类法 |
| [25-code-database-kb.md](25-code-database-kb.md) | **code 数据库 + code 包**：`code.sql` 7 表现状、33 表 v2、16 语言/8 阶段流水线、code 包引擎化、P0–P8、DDL 与迁移；最终产品在 `doc/code-database/` | 做多语言识别/转换/生成/验证/调试 |
| [26-selfgen-knowledge-base.md](26-selfgen-knowledge-base.md) | **自我代码生成**：G0–G4 分级、9 步生成闭环、v3 28 表（范式/模式/API/需求/配方/轨迹）、自举 B0–B4、10 小时计划、G1 原型证据 | 实现"知识库→代码"闭环 |
| [27-coding-mastery.md](27-coding-mastery.md) | **编程语言能力底座**：编译全链路、数据结构/树/图/线代/离散、C++11–26 与 STL、语言思维、能力自评、red-arrows 18 资源；可执行 demo（18 项 PASS） | 写/审 C++、算法选型、代码生成设计 |
| [32-uri-rfc3986.md](32-uri-rfc3986.md) | **URI / RFC 3986 知识库**：`Curi` 模型、parse/normalize/resolve、百分号编码、query、9 动作、40 条 §5.4 向量、安全偏差 | 改 URL / 做 URL 安全评审 |
| [33-socket-net-stack.md](33-socket-net-stack.md) | **socket + HTTP/FTP/SMTP 技术栈**：`CnetStream` 契约、SChannel/OpenSSL、协议 framing、CLI、36 项 smoke、已知限制 | 改网络包 / 排 TLS/协议故障 |
| [34-repo-maintenance.md](34-repo-maintenance.md) | **仓库维护规则（AI 自主执行）**：五条第一性原理、30 秒巡检、入库/忽略判定树、提交五步、门禁顺序、分支/标签/推送、安全红线、报告格式、维护日志模板 | 每次仓库维护/多 agent 协作前必读 |
| [35-accumulation-thinking.md](35-accumulation-thinking.md) | **时空积分思维（第一性原理）**：大系统 = 时间线×空间内正确数据/算法/功能/动作增量的积分；七步法、正确性过滤器、账本/停止条件、iwant 实证与反模式 | 规划大改造/循环任务/复盘 |
| [36-code-comprehension-map.md](36-code-comprehension-map.md) | **全代码理解地图**：101 包/6357 文件/419 动作行/2735 类的空间地图，186 tags 的时间地图，235 篇 doc/验证工程的证据地图，包解剖七件套、30 分钟读包 SOP、理解矩阵与陷阱 | 读懂全部代码/接手陌生包 |
| [37-spec-library.md](37-spec-library.md) | **SPEC 知识库**：抓取 red-arrows.cn 46 个规格条目（11 个文件/8 PDF 已学习，33 个已知项跳过、2 个死链），含 IPMI/UEFI/LPC/GIC/NCSI/BCM2835/PCIe4/SMBus 的章节与 iwant 包映射、检索命令与限制 | 做硬件/固件/带外管理任务前 |
| [38-spec-deep-reading.md](38-spec-deep-reading.md) | **SPEC 逐章精读索引与验收**：LPC/NCSI/BCM2835/PCIe4/SMBus 已 486 页/43 章全覆盖（笔记 `ai/kb/spec-notes/`），IPMI/UEFI/GIC 与既有本地规格书排期；含精读口径、验收命令与限制 | 查规格细节/引用条文前 |
| [40-iwant-selfgen.md](40-iwant-selfgen.md) | **batch × code class 自动生成代码**：legacy `code class/main` 清单与 `code.exe` 实测、Ccode 现代流水线（lexer→parser→semantic→IR→gen→verify→repair/selfhost/actiongen）、`iwant.bat` + `iwant_selfgen.py` 三阶段自迭代（16/32/33 断言）、L0–L4 能力分层与 P1–P5 自我迭代强化方案、护栏与局限 | 做代码生成/自举/自迭代前 |
| [41-codegen-macros.md](41-codegen-macros.md) | **batch × code class × GLOBAL_* 宏彻底整理**：67 份清单/1559 类盘点、`code.exe` 统一调度（`class`→Cclass、`main`→Cmain、`code`→Ccode）、Cclass 真实模板逻辑与未实现的 member/func/base 扩展点、GLOBAL_* 公式与 11 个 g_code 家族、新增 `code_generate.h` 宏族 + `code_macro_gen.py`（13 文件/8 断言） | 改生成器/扩展模板前 |
| [42-src-deep-study.md](42-src-deep-study.md) | **全库深读总纲**：103 包/6520 文件/214k 行/2812 类实测；内核六步与两条注册链 17 条缺陷、生成链真实归属、网络 5 包、硬件/数据真实后端、10 工程 1774 断言全绿；分域报告 `ai/kb/src-study/01–05`；对自迭代的结论与 P3–P5 计划 | 想真正理解全库/做生成器扩展前 |
| [43-algorithm-library.md](43-algorithm-library.md) | **algorithm 通用算法库扩展**：9 域/87 静态方法/84 断言全绿（排序、位、数论、统计、字符串、DP、图、线代、AI/ML 基础）；矩阵 `ai/algorithm-class/algorithm_matrix.json`；文档 `doc/algorithm-class/01-general-algorithm-library.md`；时空积分入账方法与局限 | 给上层包选算法/扩展算法库前 |
| [44-keyword-language-package.md](44-keyword-language-package.md) | **多语言关键字包**：原 10 语言 399 类基础上新增 Objective-C/Swift/Kotlin/Ruby/Perl/Lua/Shell/Scala/Dart/R/MATLAB/Groovy 12 语言 263 类，共 22 语言 1,412 条规范关键字（564 唯一）/ 662 词条类 / 22 份知识文件；覆盖矩阵 `ai/interpret/keyword_matrix.json`；生成器 `ai/interpret/tools/gen_keyword_languages.py` | 扩展/校验多语言关键字包前 |
| [45-vs-project-sync.md](45-vs-project-sync.md) | **Visual Studio 工程同步 + 编译安全**：`winIwant` 主工程 7,513 `src/` 文件 / 7,670 条目，filters 改为**仓库文件夹镜像**（112 filter）；修 17 组重复 guard、`n_abs::Cabs`/`n_bits::Cbits` 同命名空间冲突、15 组大小写不敏感 `.obj` 重名；`_WIN32_WINNT`/`NOMINMAX`/相对 include/Win32+MySQL 边界；工具/门禁 `ai/tools/vs_project_sync.py`；文档 `doc/winIwant/01-vs-project-sync.md` | 新增/删除源文件后同步 VS 工程、Windows VS IDE 开发前 |
| [46-portability64.md](46-portability64.md) | **64 位 / 32 位可移植性审计**：Windows x64 LLP64 / Linux x64 LP64 / Win32 / Linux i686；文件偏移与大小、`size_t`/`long` 格式、JSON 64 位整数、SQL `LIMIT`、`BIGINT` id、位宏、端口地址、`set_main_ret` ABI；56 个 Makefile LFS/time64、`all_h_include` POSIX 化、VS Win32/x64 配置；门禁 `ai/tools/portability64_audit.py`；文档 `doc/portability/01-64bit-audit.md` | 改文件/网络/时间/数据库/代码生成/构建配置前 |
| [47-tree-algorithm-library.md](47-tree-algorithm-library.md) | **Tree 通用数据结构与底层算法库**：`Ctree`/`tree_node` 核心（所有权/深拷贝/迭代遍历/防环）；`Ctree_algo` 36 个通用算法（遍历/度量/LCA/直径/中心/树 DP/二叉树判定/环检测）；BST/AVL/红黑树/B 树/B+ 树/Treap/Splay/二叉堆/Trie/线段树/Fenwick/并查集 12 个专用结构 + `Ctree_lca`/`Ctree_hld`/`Ctree_lct`/`Ctree_codec`/`Ctree_db`/`Ctree_map`+`Ctree_payload_map`/`Ctree_rmq`/`Ctree_iso`/`Ctree_centroid`/`Ctree_leftist`/`Ctree_skew` + `Ctree` CLI 命令面（33 actions）；验证 `ai/tree-class/validation/smoke.py`（68,077 断言 + 真实头 + ASan/UBSan）、`actions_check.py`、`cli_smoke.py`（393 CLI 检查）、`fuzz.py`（12 组；普通 28,260 / ASan 7,644 checks，长跑 58,730/14,208）、`payload_fuzz_check.py`（普通 95,520 / ASan 15,234）、`bench.py`（219 检查，含 payload/map/generic/codec v2 新基准，n=50k 约 2.5–2.7s（G19 实测 2490ms））、`hardening_check.py`（29 文件（全部 cpp）严格告警零告警 + Windows 分支语法检查）；通用负载 `tree_payload`（`payload_check.py`，710 检查（含 G6 payload codec）；G2 接入 `tree_node`/`Ctree`；`generic_check.py`，925 检查；G3–G12 泛化算法/codec v2/DB v2/泛化有序映射（遍历/transform/相等/谓词/同构/哈希/路径聚合/加权 DP/HLD/LCT 投影/AVL 映射与 payload 键/迭代器与范围查询/值变换·剪枝提升·zip·比较·规范哈希/Udata 32 类型·Object* 共享所有权与 visitor））；`doc/tree/04-validation-and-fuzz.md`、`doc/tree/05-coverage-matrix.md`（能力覆盖矩阵，`ai/tree-class/tools/tree_matrix.py --check` 校验）；可运行演示 `doc/tree/demo/run_demo.sh` + `expected_output.txt`（`demo_check.py` 校验）；总审计 `doc/tree/06-audit-report.md`（`objective_check.py` 校验）；通用负载/算法泛化 `doc/tree/07-generic-payload.md`（`tree_payload`、`Udata`/`void*`/custom ops）、`doc/tree/08-error-audit-and-optimization.md`（O1–O20 错误检查与优化）；文档 `doc/tree/01-tree-algorithm-library.md` | 建/用/扩展通用树或树算法前 |
| [48-super-libc.md](48-super-libc.md) | **超级 libc 类库（R1–R10）**：7 个 wrapper 包 → 类型化值/句柄/注册表（392 方法/407 签名/287 可调用）；`ClibcFormat`/`ClibcScan` 引擎；策略/扫描器/直线脚本解释器；CLI/action 表；W1–W19 审计修复（getdelim/gets/g_abs/nanl/math f/l 等）与门禁/fuzz/bench | 改 libc、写脚本/CLI、扩展 wrapper 或做 libc 审计前 |
| [49-object-dynamic-extension.md](49-object-dynamic-extension.md) | **Object 类库动态增强与时空定位（object-R1）**：四层身份（name/alias/where/uuid/id）、`add` 统一原语（类/关系/func/内存/规则）、`add_objects` 生成链、`removeMe` 对称、`dispatch_*` 环保护、`sort_family`、`get_action` 修复、`locate_*`/`locate_at_time`/`where_text`、`Otime` 时窗；门禁 `ai/object-class/validation/check.py`（134 断言）与 `object_matrix.py`；限制如实记录 | 改 Object 基类、动态挂载类/func、做时空定位或审计家族/分派前 |
| [50-function-name-runtime-api.md](50-function-name-runtime-api.md) | **函数名关联与运行时 API（libc-R11）**：`ClibcFunctionHub`、6 个 builtins、CLI `functions`/直接函数名、脚本/`libc_call` 动态按名调用、`bind_object` 把 ex_func/action 暴露为函数名、安全策略与递归上限；性能 alias 索引/句柄二分；门禁 `ai/libc-class/validation/libc_check.py`（suite 382/0） | 需要从 CLI/脚本按函数名调用运行时函数、做运行时扩展或审计 libc 新入口时 |
| [codegen-catalog.json](codegen-catalog.json) | 生成机制机器可读目录（方言/命令/模板/脚本统计/实测结果） | 工具化/比对 |
| [13-defects.md](13-defects.md) | **C++ 缺陷审计**：35 个问题（10 严重/12 逻辑/6 资源并发/7 设计），带行号与修复建议 | 要修 bug、做代码评审 |
| [14-cli-roadmap.md](14-cli-roadmap.md) | **CLI 化路线图**：现状体检、5 项能力目标、10 个维度差距、分阶段计划与验收 | 要把它做成命令行工具 |
| [15-cli-construction.md](15-cli-construction.md) | **按 Cfile 协议实现 class/command/action 的 CLI**：七件套协议、四个命令对象、用法与自检 | 要动手写 CLI 代码 |
| [graph.json](graph.json) | 包→职责、注册关系、依赖图（机器可读） | 程序化使用 |
| [codebase-map.json](codebase-map.json) | 全库规模机器可读快照（包名/文件/行/类/动作表/文档/技能/验证工程/tag），由 `ai/tools/codebase_survey.py` 生成 | 需要精确数字或程序化核对 |

## 按目标的阅读路径

- **只想搞懂它是什么**：01 → 02 → 09
- **要加一个新类/新包**：03 → 04 → 08 → 12
- **要做仓库维护/清理/多 agent 协作**：34 → 08 → 13
- **要编译/跑 CLI**：06 → 10
- **要碰数据库**：07 → 03（`Osetting` 字段含义）
- **要排查"某类为什么没被创建"**：02（注册链）→ 04 → 10
- **想读懂全部代码/建立全库心智模型**：36 → 35 → 技能 `ai/skills/iwant-code-comprehension` 与 `iwant-accumulation-thinking`
- **做硬件/固件/带外管理任务**：37 → 技能 `ai/skills/iwant-spec-library` → `E:\spec\catalog.json`/`learn.json`

## 与 `ai/` 既有豆包产物的关系

`ai/` 下已有豆包生成的分析资产（`git status` 显示为未跟踪 `?? ai/`，非上游代码）：

| 产物 | 性质 | 本 KB 如何对待 |
| --- | --- | --- |
| `ai/code-tree.md`（1.3 MB，25,858 行） | 逐文件列出类/方法/宏/成员 | 作为**索引用**，结论以本 KB 实测为准 |
| `ai/modules/*.md`（110 个） | 逐包机械统计 + 声明列表 | 查"某个类在哪个文件"很快；不含设计解读 |
| `ai/callgraph/`、`ai/shards/` | 调用图/functions.json/分片原始 JSON | 需要跨文件调用关系时查 `ai/callgraph/functions.json` |
| `ai/scripts/*.py` | 分析脚本（`cpp_analyzer.py` 等） | 可复跑；本 KB 未依赖它们 |

## 活文档（持续增长）

| 文件 | 内容 | 说明 |
| --- | --- | --- |
| [30-object-cosmos.md](30-object-cosmos.md) | **万物皆 Object 推演**：七条公理、L0-L4 成熟度、逐轮证伪、游戏引擎映射 | 定时任务每轮追加；协议见 `ai/loop/object-cosmos/` |

**差异说明**：豆包版口径为"6201 文件 / 155,983 行 / 3,125 类"，本 KB 实测为"6201 文件 / 122,667 行 / 3,117 类"。行数差异来自统计口径（是否计入空行/注释、是否把 `include/` 镜像计入）。以本 KB 为准。
