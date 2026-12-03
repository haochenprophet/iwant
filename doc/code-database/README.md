# code 数据库 + C++ code 包：多语言代码智能总方案
> **交付状态（P170，网络功能收口）**：code 包 **638/638** 断言、编译 0 warning（64 源，含 uri/socket/http/ftp 16 单元）；新增 `vcs export-bundle` 与 `vcs clone http(s)://|ftp://`（bundle+MANIFEST 协议，复用本地 clone 协议与 uri-coding 的网络包）；P167 增加 `--insecure`/`--user`/`--password`（https 自签名与 ftp 凭据）；P168 增加网络 `vcs fetch`（bundle 下载 + 共享 fetch_import 内核）；P169 增加网络 `vcs push`（bundle 读-改-写 + http PUT/ftp STOR，含 Basic 认证/只读/非快进错误面）；P170 完成网络 `push --all/--tags` 并收口（transport 66/66，明确不支持项见 167）；capability **35 条（35 supported / 0 partial / 0 planned）**，`vcs_commands` 35 条并自动校验；文档 `01`–`174`；file 包 60/12/39 无回归。一页交付清单见 [39-p37-delivery-archive.md](39-p37-delivery-archive.md)，入门见 [DEVELOPER-GUIDE.md](DEVELOPER-GUIDE.md)。


> 目标：把 `database/code.sql`（MySQL 的 `code` 库）与 `src/code`（C++ 包）管理起来，
> 以 **database + package** 模式实现主流编程语言的**语法/语义识别、转换、生成、功能验证、调试**。
> 交付：现状审计、数据库设计（含可执行 DDL）、code 包全面优化、多语言流水线、知识库与技能卡。

## 文档地图

| 文档 | 内容 | 面向 |
| --- | --- | --- |
| [DEVELOPER-GUIDE.md](DEVELOPER-GUIDE.md) | **开发者手册**：快速开始、架构、17 条命令表、知识格式、扩展配方、测试门禁、坑位清单、阶段索引、路线图 | 第一次接触代码 |
| [52-cli-cheatsheet.md](52-cli-cheatsheet.md) | **CLI 速查**：17 条命令可直接粘贴的用法、环境变量、退出码、常见错误 | 日常使用 |
| [01-audit-and-vision.md](01-audit-and-vision.md) | **现状审计**：`code.sql` 7 表逐表解读、`src/code` 136 文件/66 空类/4 动作、`my_sql`/`stock_db` 范式、目标架构 | 先看 |
| [02-database-design.md](02-database-design.md) | **数据库设计 v2**：33 张表（语言/词法/语法/AST/语义/IR/转换/模板/验证/调试）、ER、关键查询、迁移、索引与治理 | DBA/后端 |
| [code_v2.sql](code_v2.sql) | **可执行 DDL**：MySQL 8.0，建库建表 + 16 语言种子 + 词法/IR 种子 | 直接执行 |
| [03-code-package-optimization.md](03-code-package-optimization.md) | **code 包全面优化**：从“脚手架”升级为“代码智能引擎”，类/worker/动作表/参数槽/DB 访问/分阶段 | C++ 开发 |
| [04-multilang-pipeline.md](04-multilang-pipeline.md) | **多语言流水线**：16 语言能力矩阵、8 阶段契约、转换/生成/验证/调试协议、能力分级 L0–L5 | 架构/算法 |
| [05-selfgen-closed-loop.md](05-selfgen-closed-loop.md) | **自我代码生成闭环**：G0–G4 分级、v3 新增 28 表（范式/模式/API/需求/配方/轨迹）、九步状态机、自举 B0–B4、闭环指标与安全规则 | 架构/评审 |
| [06-selfgen-landing-plan.md](06-selfgen-landing-plan.md) | **10 小时落地方案**：H1–H10、20 任务验收集、指标、风险、回滚、两周扩展 | 执行 |
| [07-code-package-implementation.md](07-code-package-implementation.md) | **P0–P2 实现记录**：`Ccode` 新增 lang/tokenize/parse 动作、3 个 worker（知识/词法/语法）、CLI 实测与 22/22 断言；旧生成命令不变 | 看当前实现进度 |
| [08-p3-code-store.md](08-p3-code-store.md) | **P3 实现**：`CcodeStore` 知识源抽象、校验、确定性导出、store 命令；35/35 断言 | 看知识源层 |
| [09-p4-code-semantic.md](09-p4-code-semantic.md) | **P4 实现**：`CcodeSemantic` 两遍检查（重复/未声明/类型不匹配）、check 命令；45/45 断言 | 看语义层 |
| [10-p5-ir-and-codegen.md](10-p5-ir-and-codegen.md) | **P5 实现**：`CcodeIR`（AST→IR）、`CcodeGen`（cpp/py 生成 + 编译验证）；66/66 断言 | 看生成层 |
| [11-p6-verify.md](11-p6-verify.md) | **P6 实现**：`CcodeProc`（无 shell 进程/超时）+ `CcodeVerify`（语义门禁+外部编译）；75/75 断言 | 看验证层 |
| [12-p7-debug-trace.md](12-p7-debug-trace.md) | **P7 实现**：`CcodeDebug` 六阶段 trace（lex/parse/semantic/ir/gen/verify），fail-fast + 可选 trace 文件；90/90 断言 | 看可观测性 |
| [13-p8-selfhost.md](13-p8-selfhost.md) | **P8 实现（自举 B1）**：`CcodeSelfGen` 从词表生成 `Ccode_<word>` 类并逐个编译；103/103 断言 | 看自举能力 |
| [14-p9-repair-loop.md](14-p9-repair-loop.md) | **P9 实现**：`CcodeRepair` 两风格重试（A 全括号/B 最小括号），attempts 可审计；112/112 断言 | 看修复环 |
| [15-p10-actiongen.md](15-p10-actiongen.md) | **P10 实现（自举 B3）**：`CcodeActionGen` 从 actions.kdb 生成动作表并编译校验；127/127 断言 | 看动作表自举 |
| [16-p11-kdb-sql-sync.md](16-p11-kdb-sql-sync.md) | **P11 实现**：`.kdb` ↔ `code_v2.sql` 离线互转与往返校验（Python 7 单测 + smoke 128/128） | 看知识入库路径 |
| [17-final-regression.md](17-final-regression.md) | **P12 阶段发布**：file/code/静态检查全量回归证据表；128/128 | 看整体验证 |
| [18-p13-parser-functions.md](18-p13-parser-functions.md) | **P13 实现**：函数定义/调用/数组（AST/语义 arity/IR/生成）；150/150 断言 | 看语言子集扩展 |
| [19-p14-scan.md](19-p14-scan.md) | **P14 实现**：`CcodeScan` 目录递归扫描 + 每文件统计 + 清单；158/158 断言 | 看项目级扫描 |
| [20-p15-b4-action-table.md](20-p15-b4-action-table.md) | **P15 实现（B4 可行性）**：生成动作表编译进真实 Ccode（条件包含 + static_assert + 差异报告）；163/163 断言 | 看自举收尾 |
| [21-p16-json-store.md](21-p16-json-store.md) | **P16 实现**：`CcodeStore` JSON 导入/导出（最小解析器、BOM 兼容）；177/177 断言 | 看知识格式互通 |
| [22-p17-format-consistency.md](22-p17-format-consistency.md) | **P17 实现**：kdb ↔ JSON ↔ SQL 三格式一致性链路与差异检测；182/182 断言 | 看格式互通验证 |
| [23-p18-regression-2.md](23-p18-regression-2.md) | **P18 第二轮全量回归**：P12 vs P18 证据表（128→182）、兼容性与限制 | 看整体验证 |
| [24-p20-python-knowledge.md](24-p20-python-knowledge.md) | **P20 实现**：Python 知识库/`#` 注释词法/扫描样例；194/194 断言 | 看语言扩展 |
| [25-p21-lvalue-assign.md](25-p21-lvalue-assign.md) | **P21 实现**：左值赋值（`arr[0]=`）、统一 Assign AST、`assign_function` 诊断；209/209 断言 | 看语法扩展 |
| [26-p22-for-loop.md](26-p22-for-loop.md) | **P22 实现**：C-like `for` 循环（parse/IR/gen cpp/py/verify）；222/222 断言 | 看循环支持 |
| [27-p23-final-release.md](27-p23-final-release.md) | **P23 最终回归发布**：P18 vs P23 证据表（182→222）、阶段总表、限制与后续 | 看发布状态 |
| [28-p24-break-continue.md](28-p24-break-continue.md) | **P24 实现**：`break`/`continue`（AST/IR/C++/Python/verify）；238/238 断言 | 看循环控制 |
| [29-p26-regression-3.md](29-p26-regression-3.md) | **P26 第三轮回归发布**：P23 vs P26 证据表、P0–P25 总表、交付物与维护路线 | 看发布基线 |
| [30-p27-doc-links.md](30-p27-doc-links.md) | **P27 实现**：文档链接一致性检查工具 + smoke 门禁（239/239） | 看文档质量门禁 |
| [31-p28-dowhile.md](31-p28-dowhile.md) | **P28 实现**：`do-while`（AST/IR/C++/Python/verify）；252/252 断言 | 看循环补全 |
| [32-p29-final-delivery.md](32-p29-final-delivery.md) | **P29 最终交付总结**：P26 vs P29 证据表、P0–P28 总表、增长曲线、交付物、限制与维护路线 | 看最终基线 |
| [33-p30-capability-matrix.md](33-p30-capability-matrix.md) | **P30 实现**：语言能力矩阵（capability.json）+ 校验工具 + smoke 门禁（254/254） | 看能力边界 |
| [34-p31-python-indent-design.md](34-p31-python-indent-design.md) | **P31 设计**：Python 缩进语法预研（indent/dedent/newline、块栈、语义/生成、风险与回滚） | 看下一阶段设计 |
| [35-p32-python-indent-lexer.md](35-p32-python-indent-lexer.md) | **P32 实现**：Python 缩进词法（indent/dedent/newline + 混用/不一致诊断）；259/259 断言 | 看 Python 词法 |
| [36-p33-python-parser.md](36-p33-python-parser.md) | **P33 实现**：Python 缩进语法解析（def/if/elif/while/for-in/return/赋值/IR）；271/271 断言 | 看 Python 解析 |
| [37-p34-python-semantic-gen.md](37-p34-python-semantic-gen.md) | **P34 实现**：Python 语义/生成/verify 闭环 + 能力矩阵升级；280/280 断言 | 看 Python 闭环 |
| [38-p35-regression-5.md](38-p35-regression-5.md) | **P35 第五轮回归**：双语言能力矩阵、P29→P35 证据表、交付物与收尾计划；280/280 | 看双语言基线 |
| [39-p37-delivery-archive.md](39-p37-delivery-archive.md) | **P37 交付归档**：一页总览、版本标签、最终门禁、增长曲线、限制、复现步骤 | 看交付状态 |
| [40-p38-inline-suite.md](40-p38-inline-suite.md) | **P38 维护增强**：Python 行内 suite（`if x: stmt`）；284/284 断言 | 看行内语句 |
| [41-p39-multiline-parens.md](41-p39-multiline-parens.md) | **P39 维护增强**：Python 多行括号表达式 + 尾逗号 + 未闭合诊断；289/289 断言 | 看跨行表达式 |
| [42-p40-switch.md](42-p40-switch.md) | **P40 维护增强**：C-like `switch/case/default`（C++ 生成、Python 明确拒绝）；303/303 断言 | 看分支语句 |
| [43-p41-regression-6.md](43-p41-regression-6.md) | **P41 第六轮回归**：P35→P41 证据表（280→303）、维护期新增、双语言能力、限制 | 看维护期基线 |
| [44-p43-gen-style.md](44-p43-gen-style.md) | **P43 维护增强**：`gen ... [style 0|1]` 暴露 A/B 生成风格；308/308 断言 | 看生成风格 |
| [45-p44-tokenize-stats.md](45-p44-tokenize-stats.md) | **P44 维护增强**：tokenize 分类统计（含 Python indent/dedent/newline）；314/314 断言 | 看词法统计 |
| `46`–`94` | **P45–P97 维护轮**：第七–十二轮回归、优化器/opt 链路、tree/tree_find/tree_flow、批量 profile、help 数据驱动、SQL lint/schema/sqlite、tools_check/mysql_smoke、类成员与指针解析（按阶段查阅） | 看演进过程 |
| [95-p98-archive-close.md](95-p98-archive-close.md) | **P98 收尾归档**：SQL 5 类查询覆盖（`name`/`top`）、交付清单、最终门禁、已知限制与 P99+ 路线 | 看最终交付 |
| [96-p99-tools-discovery.md](96-p99-tools-discovery.md) | **P99 实现**：tools_check 动态发现（16 项 checkers）与 --list | 看动态门禁 |
| [97-p100-milestone.md](97-p100-milestone.md) | **P100 里程碑**：P0–P99 总览、100 轮计划核对、交付清单、债务与 P101+ 路线 | 看里程碑 |
| [98-p101-maintenance.md](98-p101-maintenance.md) | **P101 维护轮**：清理 X/占位、`tools_check --list` 门禁、第十四轮回归 | 看维护记录 |
| [99-p102-enum-decl.md](99-p102-enum-decl.md) | **P102 实现**：parser/tree enum 声明（EnumDecl/EnumItem、kind=Enum） | 看 enum 解析 |
| [100-p103-freeze.md](100-p103-freeze.md) | **P103 冻结审计**：typedef 声明（TypedefDecl/kind=Type）+ 最终归档；497/497 断言 | 看冻结归档 |
| [101-p104-delivery-close.md](101-p104-delivery-close.md) | **P104 交付收尾**：P0–P103 总结、冻结声明、债务与维护入口；497/497 断言 | 看交付收尾 |
| [102-p105-mysql-connected.md](102-p105-mysql-connected.md) | **P105 实现**：本机 MySQL 8 连通（隔离库运行 10 文件/68 表）+ 3 处 smoke 修复 + schema 索引兼容；498/498 断言 | 看 MySQL 连通 |
| [103-p106-git-vcs-map.md](103-p106-git-vcs-map.md) | **P106 实现**：git↔code 命令映射（52 命令）+ Ccode_vcs 对象存储引擎（vcs=BIT20） | 看 git 映射/vcs |
| [104-p107-code-folder-audit.md](104-p107-code-folder-audit.md) | **P107 实现**：tree/commit/add/commit/log + refs 原子写 + git oracle + src/code 全量评估；511/511 断言 | 看提交链/评估 |
| [105-p108-status-diff-revlist.md](105-p108-status-diff-revlist.md) | **P108 实现**：status 三态 XY + diff/--cached + rev-list；517/517 断言 | 看三态/diff |
| [106-p109-branch-tag-checkout.md](106-p109-branch-tag-checkout.md) | **P109 实现**：branch/tag（轻量+annotated）/checkout 分支与 detached；523/523 断言 | 看分支/标签 |
| [107-p110-merge.md](107-p110-merge.md) | **P110 实现**：merge（fast-forward/up-to-date/三路合并+冲突拒绝），merge commit 与 git 2.45.2 对拍一致；529/529 断言 | 看合并 |
| [108-p111-engine-split.md](108-p111-engine-split.md) | **P111 重构**：code_vcs 拆出 Odb/Refs worker（4,476→2,681 行，行为零漂移）；529/529 断言 | 看引擎拆分 |
| [109-p112-index-v2.md](109-p112-index-v2.md) | **P112 实现**：Ccode_vcs_index 读取 git DIRC v2/v3（SHA-1/256 自适应）+ read-tree/ls-files；533/533 断言 | 看 index 读取 |
| [110-p113-diff3-conflict.md](110-p113-diff3-conflict.md) | **P113 实现**：merge 冲突标记 + index stage 1/2/3 + merge --abort/--no-markers；539/539 断言 | 看冲突处理 |
| [111-p114-merge-continue.md](111-p114-merge-continue.md) | **P114 实现**：merge --continue（双父 commit）+ status 冲突码 UU/AA/DU/UD；543/543 断言 | 看合并收尾 |
| [112-p115-tree-commit-split.md](112-p115-tree-commit-split.md) | **P115 重构**：拆出 tree/commit worker（3,804→2,727 行）+ commit/checkout merge 守卫；545/545 断言 | 看第三阶段拆分 |
| [113-p116-merge-worker-diff3.md](113-p116-merge-worker-diff3.md) | **P116 重构/实现**：merge worker 拆分（2,727→1,367 行）+ diff3 冲突段（VCS_MERGE_CONFLICT_STYLE）；549/549 断言 | 看 merge 拆分 |
| [114-p117-cherry-pick-rebase.md](114-p117-cherry-pick-rebase.md) | **P117 实现**：cherry-pick（含 continue/abort/--no-commit）+ rebase 线性起步（abort/continue）；556/556 断言 | 看 pick/rebase |
| [115-p118-remote-push-fetch.md](115-p118-remote-push-fetch.md) | **P118 实现**：remote add/list/remove + push/fetch/clone（本地路径协议、对象复制、ref 原子写）；562/562 断言 | 看远程协作 |
| [116-p119-reflog-reset-gc.md](116-p119-reflog-reset-gc.md) | **P119 实现**：reflog 读取 + reset 三模式 + gc 可达性清理；568/568 断言 | 看历史恢复/清理 |
| [117-p120-status-diff-workers.md](117-p120-status-diff-workers.md) | **P120 重构**：status/diff 抽 worker（code_vcs.cpp 1,715→1,297 行，230 命令步差分 0）；568/568 断言 | 看状态/差异拆分 |
| [118-p121-pack-verify.md](118-p121-pack-verify.md) | **P121 实现**：VSPK/VSPI 容器 + pack/unpack/verify（loose 优先 pack 回退）；573/573 断言 | 看对象容器 |
| [119-p122-remote-refspec-gc-pack.md](119-p122-remote-refspec-gc-pack.md) | **P122 实现**：push --all/--tags + fetch --tags/--prune + gc --pack（追加式打包）；579/579 断言 | 看远程增强/打包清理 |
| [120-p123-repack-compression.md](120-p123-repack-compression.md) | **P123 实现**：repack（只保留可达对象）+ VSPK v2 zlib stored-block 压缩（v1 兼容读）；587/587 断言 | 看重打包/压缩 |
| [121-p124-deflate.md](121-p124-deflate.md) | **P124 实现**：RFC1951 固定/动态 inflate + fixed Huffman deflate，VSPK v3 真实 zlib 流（压缩率 3.31×）；587/587 断言 | 看压缩实现 |
| [122-p125-gate-recovery.md](122-p125-gate-recovery.md) | **P125 修复**：验证 harness 补 `REGISTER_OBJECT_CLASS` no-op 宏，恢复 build 0/0 与 smoke 587/587 | 看门禁恢复 |
| [123-p126-gitpack-import.md](123-p126-gitpack-import.md) | **P126 实现**：git SHA-1 pack/idx v2 只读导入 + OFS/REF_DELTA + 引用 20B→32B 翻译映射；587/587 断言 | 看 git 导入 |
| [124-p127-export-git.md](124-p127-export-git.md) | **P127 实现**：export-git 反向导出（SHA-256→SHA-1、标准 .git 仓库）+ packed-refs 读取；590/590 断言 | 看反向导出 |
| [125-p128-git-index-export.md](125-p128-git-index-export.md) | **P128 实现**：export-git 写 `.git/index`（DIRC v2/SHA-1）+ `--worktree` 物化 + `--packed-refs`；594/594 断言 | 看 index 导出 |
| [126-p129-pack-refs.md](126-p129-pack-refs.md) | **P129 实现**：`.code` packed-refs 写侧 + `--prune` + 读取合并（loose 优先）；598/598 断言 | 看 refs 打包 |
| [127-p130-remote-packed-refs.md](127-p130-remote-packed-refs.md) | **P130 修复**：remote 读 ref 统一走 loose+packed 合并（push non-ff 不再绕过）；601/601 断言 | 看远程 refs 统一 |
| [128-p131-ref-delete.md](128-p131-ref-delete.md) | **P131 实现**：branch -d/-D、tag -d（loose+packed 双删、当前/未合并保护）；605/605 断言 | 看 ref 删除 |
| [129-p132-fetch-prune-packed-objects.md](129-p132-fetch-prune-packed-objects.md) | **P132 实现**：fetch --prune 接入 delete_ref + packed-only 远端对象读取（push/fetch/clone）；610/610 断言 | 看 prune/packed 远端 |
| [130-p133-force-with-lease.md](130-p133-force-with-lease.md) | **P133 实现**：push --force-with-lease（lease 匹配才覆盖）+ round-trip 固化脚本；613/613 断言 | 看强制推送/往返 |
| [131-p134-vcs-git-matrix.md](131-p134-vcs-git-matrix.md) | **P134 总览**：vcs 命令 × git 能力矩阵（37 命令 status/文档/限制）+ 未实现清单；613/613 断言 | 看能力总览 |
| [132-p135-repo-worker.md](132-p135-repo-worker.md) | **P135 重构**：抽 `Ccode_vcs_repo` worker（code_vcs.cpp 1,536→1,274 行，288 命令步差分 0）；613/613 断言 | 看仓库层拆分 |
| [133-p136-remote-packed-write.md](133-p136-remote-packed-write.md) | **P136 实现**：push 写侧把新对象折叠进远端 `objects.pack`（原子重写、清 loose、`packed=P`）；617/617 断言 | 看远端打包写 |
| [134-p137-rev-worker.md](134-p137-rev-worker.md) | **P137 重构**：抽 `Ccode_vcs_rev` worker（rev-parse 实体迁入、log/rev-list 以一层转调收口，code_vcs.cpp 1,276→1,258 行，行为零漂移）；617/617 断言 | 看版本解析/历史层拆分 |
| [135-p138-object-worker.md](135-p138-object-worker.md) | **P138 重构**：抽 `Ccode_vcs_object` worker（hash-object/cat-file/write-tree 实体迁入 + OS include 随迁，code_vcs.cpp 1,258→1,102 行，行为零漂移）；617/617 断言 | 看对象读写拆分 |
| [136-p139-branch-worker.md](136-p139-branch-worker.md) | **P139 重构**：抽 `Ccode_vcs_branch` worker（branch/tag/pack-refs 实体迁入 + 2 个 static helper 随迁，code_vcs.cpp 1,102→765 行，行为零漂移）；617/617 断言 | 看分支/标签/引用命令拆分 |
| [137-p140-history-worker.md](137-p140-history-worker.md) | **P140 重构**：抽 `Ccode_vcs_history` worker（reflog/reset 实体迁入 + reflog 去重 static helper 随迁，code_vcs.cpp 765→536 行，行为零漂移）；617/617 断言 | 看历史状态命令拆分 |
| [138-p141-work-worker.md](138-p141-work-worker.md) | **P141 重构**：抽 `Ccode_vcs_work` worker（add 命令体 + commit/checkout 的 P117 停止守卫迁入，删除只服务 add 的 add_path 委托，code_vcs.cpp 536→449 行，行为零漂移）；617/617 断言 | 看 add/commit/checkout 命令拆分 |
| [139-p142-help-data-diff.md](139-p142-help-data-diff.md) | **P142 重构**：help 文本抽数据表（code_vcs.cpp 449→327 行，`vcs help` 逐字节不变）；617/617 断言 | 看 help 数据化 |
| [140-p143-diff-gate-help-check.md](140-p143-diff-gate-help-check.md) | **P143 门禁**：diff.ps1 固化（7 个沙箱仓库 224 步旧/新差分 + 状态哈希）+ help↔分派一致性检查器入库；smoke 617→619、tools_check 16→17 | 看差分/help 门禁 |
| [141-p144-export-stat.md](141-p144-export-stat.md) | **P144 实现**：export-git `--worktree` 写真实 DIRC v2 index stat、新增 `--no-stat` 保留零 stat（字节兼容），成功行追加 `stat=real|zero`；help 81→82、smoke 619→621 | 看 index stat 策略 |
| [142-p145-gate-gitlink.md](142-p145-gate-gitlink.md) | **P145 工程化**：一键门禁 `gate.ps1`（build→smoke→tools→help→diff 可选），实测 `gate=ok tests=621`；gitlink 顺延 P146 | 看一键门禁 |
| [143-p146-gitlink-sources.md](143-p146-gitlink-sources.md) | **P146 实现**：gitlink 160000 识别/导出保留（`--worktree` 跳过不物化）+ `sources.ps1` 源清单单份化；smoke 621→623 | 看 gitlink/源清单 |
| [144-p147-submodule-gitlink.md](144-p147-submodule-gitlink.md) | **P147 实现**：`.gitmodules` 只读解析（`vcs submodule` 列 name/path/url）+ gitlink 的 status 显示与 checkout 跳过语义；help 34→35、sources 46→47、smoke 623→625 | 看子模块元数据/gitlink 语义 |
| [145-p148-gitlink-polish.md](145-p148-gitlink-polish.md) | **P148 收口**：`add` 按 index 登记静默剪枝 gitlink 目录 + 文本 index 解析层合成 `160000`（`ls-files` 显示）+ build/源码注释同步；help 83 行/35 命令、sources 47 不变、smoke 625→627 | 看 gitlink 收口 |
| [146-p149-gate-baseline.md](146-p149-gate-baseline.md) | **P149 工程化**：`gate.ps1 -WithDiff` 自动基线 + status 注释收口 + smoke 627 | 看门禁基线 |
| [147-p150-gate-assert.md](147-p150-gate-assert.md) | **P150 工程化**：`gate script exists` 断言落地（628/628）+ 能力总表口径说明 | 看门禁断言 |
| [148-p151-gate-report.md](148-p151-gate-report.md) | **P151 工程化**：`gate.ps1` 成功后写 `gate_last.txt` 报告；628/628 断言 | 看门禁报告 |
| [149-p152-gitlink-prefix.md](149-p152-gitlink-prefix.md) | **P152 实现**：`add_file` 对已登记 gitlink 路径前缀守门 + gate 报告 commit/ms；628/628 断言 | 看前缀守门 |
| [150-p153-prefix-assert.md](150-p153-prefix-assert.md) | **P153 测试**：gitlink add 前缀 smoke 断言落地（629/629） | 看前缀断言 |
| [151-p154-nested-repo.md](151-p154-nested-repo.md) | **P154 实现**：add 跳过未登记嵌套仓库目录（`.git`/`.code`）+ smoke 630 | 看嵌套仓库检测 |
| [152-p155-bare-repo.md](152-p155-bare-repo.md) | **P155 实现**：add 识别 bare 仓库布局（HEAD+objects+refs）+ smoke 631 | 看 bare 检测 |
| [153-p156-capability-commands.md](153-p156-capability-commands.md) | **P156 数据**：capability 增 `vcs_commands`（34 命令）结构化字段，检查器全绿 | 看能力结构化 |
| [154-p157-capability-commands-check.md](154-p157-capability-commands-check.md) | **P157 门禁**：`capability_commands_check` 双向校验分派表与 `vcs_commands`（checkers 18）；smoke 632 | 看命令表校验 |
| [155-p158-note-slimming.md](155-p158-note-slimming.md) | **P158 收口**：capability note 瘦身 + `validation/baseline/` 门禁基线目录约定 | 看数据瘦身 |
| [156-p159-baseline-archive.md](156-p159-baseline-archive.md) | **P159 工程化**：`gate.ps1 -ArchiveBaseline` 自动归档 + 归档基线 diff=ok steps=224 | 看基线归档 |
| [157-p160-gate-flow.md](157-p160-gate-flow.md) | **P160 工程化**：AGENTS 门禁回归流程（归档→下轮 WithDiff）+ smoke 633 | 看门禁流程 |
| [158-p161-consistency.md](158-p161-consistency.md) | **P161 收尾**：全 checkers 一致性核对 + capability `doc_refs` 补链 + planned 项原因表 | 看一致性核对 |
| [159-p162-final-report.md](159-p162-final-report.md) | **P162 收尾**：全门禁复跑（gate=ok tests=633、diff=ok 224）+ 目标进度报告与交接清单 | 看最终报告 |
| [160-p163-final.md](160-p163-final.md) | **P163 收口**：60 轮最终门禁与交付总览、未实现项归属、后续接手方式 | 看收口声明 |
| [161-p164-remote-url.md](161-p164-remote-url.md) | **P164 实现**：远程 URL 方案层（`file://` 支持、网络协议明确拒绝）+ smoke 635 | 看 URL 方案层 |
| [162-p165-file-url-e2e.md](162-p165-file-url-e2e.md) | **P165 验证**：`file://` 远端 push/clone 全链路 e2e + smoke 637 | 看 file URL e2e |
| [163-p166-http-ftp-clone.md](163-p166-http-ftp-clone.md) | **P166 实现**：`export-bundle` + http(s)/ftp clone（复用 uri-coding 网络包），64 源；smoke 638 | 看网络 clone |
| [164-p167-clone-options.md](164-p167-clone-options.md) | **P167 实现**：clone `--insecure`/`--user`/`--password`，https 自签名与 ftp 凭据；transport 29/29 | 看 clone 选项 |
| [165-p168-network-fetch.md](165-p168-network-fetch.md) | **P168 实现**：网络 fetch（bundle → fetch_import 共享内核），http(s)/ftp + 选项；transport 41/41 | 看网络 fetch |
| [166-p169-network-push.md](166-p169-network-push.md) | **P169 实现**：网络 push（http PUT / ftp STOR，bundle 读-改-写，Basic 认证/只读/非快进错误面）；transport 56/56 | 看网络 push |
| [167-p170-network-multi-push.md](167-p170-network-multi-push.md) | **P170 实现**：网络 push `--all`/`--tags`（逐 ref 准备 + 一次上传）+ 网络功能支持矩阵与收口判定；transport 66/66 | 看网络收口 |
| [168-p171-standalone-exe.md](168-p171-standalone-exe.md) | **P171 工具**：独立 `code_vcs.exe`（build_vcs.ps1 + vcs_main.cpp），本机已构建并实测 init/commit/branch/log/clone | 试验 exe |
| [169-p172-gitfmt.md](169-p172-gitfmt.md) | **P172 实现**：vcs git 风格输出打印层（第 1 批 init/add/commit/status/diff），matrix 5/33，smoke 641 | 看 git 格式层 |
| [170-p173-gitfmt-log.md](170-p173-gitfmt-log.md) | **P173 实现**：git 风格第 2 批 log/branch/tag/rev-list，gitfmt 9/33，smoke 641 | 看 log/branch 格式 |
| [171-p174-gitfmt-merge.md](171-p174-gitfmt-merge.md) | **P174 实现**：git 风格第 3 批 checkout/merge/cherry-pick/rebase，gitfmt 13/33，smoke 641 | 看 merge/checkout 格式 |
| [172-p175-gitfmt-remote.md](172-p175-gitfmt-remote.md) | **P175 实现**：git 风格第 4 批 remote/fetch/push/clone/reflog/reset，gitfmt 19/33，smoke 641 | 看网络命令格式 |
| [173-p176-gitfmt-plumbing.md](173-p176-gitfmt-plumbing.md) | **P176 实现**：git 风格第 5 批 hash-object/cat-file/rev-parse/ls-files/read-tree/write-tree，gitfmt 25/33，smoke 641 | 看底层对象命令格式 |
| [174-p177-gitfmt-final.md](174-p177-gitfmt-final.md) | **P177 收口**：git 风格第 6 批（维护/子模块/help）+ 矩阵 33/33 全部匹配报告，smoke 641 | 看总报告 |
| [code_v3_selfgen.sql](code_v3_selfgen.sql) | **v3 可执行 DDL**：28 表 + 范式/模式/惯用法/API/需求/蓝图/配方种子（总计 61 表） | DBA |
| [prototype/selfgen.py](prototype/selfgen.py) | **G1 可运行原型**：知识 JSON → iwant 命令代码 → 结构校验 → C++11 编译（已 PASS） | 动手验证 |
| `ai/kb/25-code-database-kb.md` | 知识库条目：事实、决策、路线图、查询速查 | 会话上下文 |
| `ai/kb/26-selfgen-knowledge-base.md` | 知识库条目：自生成分级/闭环/10 小时计划/G1 证据 | 会话上下文 |

## 一句话架构

```
MySQL `code` 库（语言/词法/语法/AST/语义/IR/模板/验证/调试 33 表）
        ↑↓ Cmy_sql（既有包）
CcodeStore（数据库访问 worker） → CcodeParser/CLexer/CSemantic/CIR/...
        ↑↓ Action 表 + deal_cmd 六步
命令行：code <project|file> <action> → 识别/转换/生成/验证/调试
        ↓
产物：AST JSON、IR、目标语言源码、验证报告、调试事件
```

**原则**：数据库是唯一事实源（语言、词法、语法、模板、规则都可数据驱动），C++ 包只是执行器；
新增一门语言 = 插数据 + 一个适配器类，不改主流程。
