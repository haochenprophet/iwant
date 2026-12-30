# ai/ —— iwant 项目的分析与知识资产

| 子目录 | 内容 | 状态 |
| --- | --- | --- |
| [`kb/`](kb/README.md) | **本项目知识库**（00–33 共 34 篇 + 机器可读 JSON，含缺陷审计、file 包规程、作者思维体系与思维引擎蓝图、code 数据库与自我代码生成、编程语言能力底座、URI/RFC 3986、socket/HTTP/FTP/SMTP 技术栈）：项目本质、架构、Object 内核、代码生成、101 包地图、构建、存储、约定、术语、坑、存疑、坐标、file 包 playbook、思维体系、会思考的代码、世界观地图、多语言 code DB、自生成闭环、编译/数据结构/C++ 标准、网络协议栈 | 2026-12-02 更新 |
| [`knowledge-base/`](knowledge-base/README.md) | **外部学习笔记知识库**：CSDN「斑马819」46 篇嵌入式/Linux 笔记（Linux 基础、C 语言、数据结构、Linux 系统编程、8051、i.MX6ULL 裸机），6 个系列导读 + 全文章索引 + 57 主题索引 + 可复现采集脚本 | 2026-11-19 抓取归档 |
| [`plans/`](plans/language-support-plan.md) | **多语言支持评估与可执行 coding 计划**（C/C++/SQL/解释器语言）：现状证据、库选型、目标架构、9 类改造、P0–P6 排期、59 条任务台账（`language-support-tasks.csv`） | 2026-11-17 |
| [`loop/`](loop/object-cosmos/README.md) | **持续推演循环**：`object-cosmos` 的协议与状态机（每轮五步、追加规则、质量门槛、STATE.json） | 2026-12-01 启动 |
| [`file-class/`](file-class/_brief.md) | **`src/file` 模块级纵深工作区**：写作契约、11 篇草稿（五层框架/API/CLI/风格/缺陷/文献 + 300 条优化五分区）、8 份子任务自检、校验与提升脚本、构建产物 | 2026-11-28（定稿在 `doc/file/file-class/`） |
| [`tree-class/`](tree-class/README.md) | **`src/tree` 底层数据结构/算法验证工作区**：68,077 断言 harness + 393 CLI 检查 + 确定性 fuzz（12 组 28,260/7,644，长跑 58,730/14,208 + payload 专项 95,520/15,234）+ bench 219（n=50k≈2.49s，含 payload/map/generic/codec v2 五组）+ hardening 29 文件 + 可运行示例 28 检查 + 通用负载 `tree_payload`（710 检查）+ 泛化算法 `Ctree_generic`（925 检查，含 codec v2/DB v2/`Ctree_map`+`Ctree_payload_map` 迭代器/范围/高级键/`map_values`/`prune_clone`/`zip_values`/`compare`/`canonical_hash`/Udata 32 类型 conformance/Object* 共享所有权与 `walk_objects`）+ 节点/Ctree 集成 + build/smoke（通用树算法 + 全部专用结构 + Ctree CLI/动作表 + RMQ/同构/点分治/可合并堆）；G1–G16 已落地，G20 收尾 | 2026-12-30 |
| [`skills/iwant/SKILL.md`](skills/iwant/SKILL.md) | **可加载技能卡**：代码事实向的规程（内核/生成器/101 包/14 坑） | 同上 |
| [`skills/iwant-readme/SKILL.md`](skills/iwant-readme/SKILL.md) | **可加载技能卡**：按 README 八条 coding rule 的可执行版本 + 构建修正 + 文档偏差 | 2026-11-14 |
| [`skills/iwant-package/SKILL.md`](skills/iwant-package/SKILL.md) | **可加载技能卡**：package→namespace→class→command→action 五层建包规程（范本 src/file） | 2026-11-16 |
| [`skills/iwant-codegen/SKILL.md`](skills/iwant-codegen/SKILL.md) | **可加载技能卡**：用 code 生成类骨架的可执行规程（命令、批量、验证、10 个坑） | 2026-11-16 |
| [`skills/iwant-file-class/SKILL.md`](skills/iwant-file-class/SKILL.md) | **可加载技能卡**：`src/file` 的事实卡与行动规程（Cfile 全 API、43 条动作、CLI 链路、40 条缺陷、300 条优化编号表、参考实现位置） | 2026-11-28 |
| [`skills/iwant-uri/SKILL.md`](skills/iwant-uri/SKILL.md) | **可加载技能卡**：RFC 3986 / `src/uri`（Curi 模型、parse/normalize/resolve、百分号编码、9 动作、40 条向量、安全偏差） | 2026-12-02 |
| [`skills/iwant-net-stack/SKILL.md`](skills/iwant-net-stack/SKILL.md) | **可加载技能卡**：socket + HTTP(S)/FTP/SMTP（CnetStream 契约、SChannel/OpenSSL、协议 framing、36 项 smoke、限制与排障） | 2026-12-02 |
| [`skills/iwant-object-cosmos/SKILL.md`](skills/iwant-object-cosmos/SKILL.md) | **可加载技能卡**：万物皆 Object 推演循环（七公理、L0-L4 判据、每轮五步与追加格式、当前进度） | 2026-12-01 |
| `code-tree.md` | 豆包生成的逐文件清单（1.3 MB / 25,858 行） | 2026-10-09 |
| `modules/*.md` | 豆包生成的逐包机械分析（110 篇） | 2026-10-09 |
| `callgraph/` | 调用图与 `functions.json`（4.3 MB）+ HTML 可视化 | 2026-10-09 |
| `shards/*.json` | 分析中间分片（9 个，共 ~8 MB） | 2026-10-09 |
| `scripts/*.py` | 分析脚本（`cpp_analyzer.py`、`callgraph_build.py`、`merge_tree.py`…） | 可复跑 |

## 怎么用

- **新人/新会话**：先读 [`kb/README.md`](kb/README.md)，它有一句话结论、关键数字和阅读路径。
- **写代码前**：读 [`kb/08-conventions.md`](kb/08-conventions.md) 与 [`kb/10-pitfalls.md`](kb/10-pitfalls.md)。
- **找某个类在哪**：`kb/05-modules.md` 定位包 → `modules/<pkg>.md` 定位文件。
- **加载为上下文**：用 skill `iwant`（配置指向 `ai/skills/iwant`）。

## 关系说明

`kb/` 是**结论层**（人读、经过实测核对），`code-tree.md`/`modules/`/`callgraph/` 是**索引层**（机器产出、覆盖全但无设计解读）。两者口径差异（行数 122,667 vs 155,983）在 `kb/README.md` 末尾有说明，以 `kb/` 为准。

`kb/` 讲的是**这个 iwant 仓库自己**；`knowledge-base/` 是**外部学习资料**（别处博客的嵌入式/Linux 笔记），与本项目的代码无关，只是同样放在 `ai/` 下便于集中查阅。

## 注意

`ai/` 目前**未被 git 跟踪**（`git status` 显示 `?? ai/`）。需要长期保留请提交：

```bash
git add ai/ && git commit -m "Add iwant knowledge base and skill"
```
