# opt-p5 自检报告（O-241…O-300）

- 交付文件：`ai/file-class/drafts/opt-05-architecture-cli.md`（1195 行正文；69399 字节；49363 字符）
- 任务：task-8（优化 P5：架构/CLI/API/工程化 60 条），边界见 `ai/file-class/_brief.md` 第 4 节 P5。
- 编写依据：`_brief.md` 第 1 节事实基线 + 实读源码（`src/file/file.h`、`file.cpp`、`file_action.h`、`file_action.i`、`src/object/object.h`、`object.cpp:850-1009/1400-1516/1620-1657`、`src/memory/myMemory.h`、`src/main/main.cpp`、`main_action.i`、`src/file/Makefile`、`src/Makefile`、`winIwant/file/file/file.vcxproj`、`src/action/action.h`、`src/action/action_type.h`、`src/bit/bits_def.h`、`ai/skills/iwant-package/SKILL.md`、`ai/kb/08-conventions.md`）。

## 1. 条数与编号

| 检查 | 方法 | 结果 |
| --- | --- | --- |
| `### O-` 条数 | 全文行首匹配 | 60 |
| 编号区间 | 解析三位编号 | O-241…O-300 |
| 连续性 | `nums == range(241,301)` | 通过（无空号、无重复） |
| 字段齐全 | 每条匹配 `- 目标/层次/现状/建议/方案/收益/风险/参考` | 8 字段各 60 次 |
| 字段顺序 | 8 字段首次出现行号单调递增 | 60/60 通过 |
| 标题长度 | 标题正文 ≤30 字 | 60/60 通过 |
| 目标行号 | 每条 `目标` 含 `src/...:NNN` 或 `…:NNN` | 60/60 通过（唯一化，无重复目标串） |
| 文首导语 | 首条前非空非标题行 | 6 行（含 P0 清单，落在 6–10 行） |
| 文末 | 最后一条以 `参考` 结束 | 无总结段 |

## 2. 优先级分布

- P0 = 10：O-241、O-242、O-243、O-244、O-245、O-246、O-247、O-248、O-255、O-256。
- P1 = 22：O-249、O-250、O-251、O-252、O-253、O-254、O-257、O-258、O-259、O-271、O-272、O-273、O-274、O-275、O-276、O-283、O-284、O-285、O-289、O-292、O-295、O-296。
- P2 = 28：其余（O-260…O-270 中 11 条、O-277…O-282 共 6 条、O-286/287/288/290/291/293/294 共 7 条、O-297/298/299/300 共 4 条）。
- `风险` 取值分布：低/中/高；格式全部匹配 `^(低|中|高) · (P0|P1|P2)$`（校验零异常）。

## 3. 文献引用

- 含 `[Sxx]` 的条目：60/60（要求 ≥20）。
- 不同 ID 数：12（要求 ≥8），实际使用：S01、S02、S03、S04、S10、S16、S32、S35、S36、S37、S38、S40。
- 未使用 S39（路径穿越/TOCTOU 属 P2/P3 区）、S41+（文献作者新增）。
- 每个引用均给出该文献用于本条的具体理由（退出状态、errno、标准库、RAII、动态分析等），无堆砌。

## 4. 代码片段与可落地性

- 含 `cpp` 代码片段条目：49 条（要求 ≥20，即 ≥1/3）。
- 代码块总数 56：`cpp` 49、`make` 4、`cmake` 1、`bash` 1、`python` 1；单块最长 11 行（要求 ≤15）。
- 每条 `方案` 含 2–4 条编号步骤或函数表，附签名/伪代码/迁移顺序；迁移类条目给出"三步走"（先断言/兼容层 → 表与枚举 → 删除旧路径）。

## 5. 必备覆盖项对照（brief 第 4 节 P5 + 任务书）

| 要求主题 | 落点 |
| --- | --- |
| 动作值非 BITn 的后果与迁移 | O-248（另 O-260 关系列配合） |
| `FileAtcionClass` 死字段 | O-257 |
| `action` 列为空致 `Object::deal_action` 死代码 | O-255 |
| `FILE_ACTION_COUNT` 含锚点 | O-245 |
| `deal_cmd` 六步与退出码丢失 | O-241（退出码）+ O-249（六步复用） |
| `argv[1]/argv[2]` 契约、缺参静默 | O-247、O-246（另 O-265 多余参数、O-266 数值解析） |
| `--help/--version`、帮助文本错误 | O-243、O-244（另 O-270 分级帮助） |
| 别名语义 `cp/copy`、`mv/rename`、`rm/del` | O-258 |
| `silent` 与 `-q/-v` | O-250（-q）+ O-300（-v 等级，另 O-293 日志） |
| 机器可读 JSON/CSV、dry-run、进度统计 | O-253、O-268、O-254、O-269 |
| 类设计 RAII/`Result<T>`/`error_code`/`string_view`/`filesystem` | O-272、O-273、O-274、O-279、O-277 |
| 接口分层 `IFileSystem`/`FileHandle`/`ByteRange` | O-275、O-276 |
| const/override/noexcept | O-271、O-279 |
| 头文件与依赖（`file.h` 引 myMemory/search/display） | O-278 |
| C++11→C++20 升级 | O-283 |
| 构建 Makefile/CMake/警告/消毒器 | O-284、O-287/288、O-285、O-286 |
| 打包 man page/单文件分发 | O-291 |
| Doxygen/命名/i18n/日志 | O-290、O-281（另 O-260 命名）、O-282、O-293 |
| 可测试性（依赖注入、假文件系统） | O-295（另 O-298 测试入口） |
| 跨平台 `#if WINDOWS_OS/LINUX_OS` 双定义 | O-289 |
| 全局对象/析构顺序 | O-296 |
| 向后兼容与废弃 | O-292（另 O-281 旧名过渡） |
| 插件化动作注册表 | O-259 |
| 代码生成接入（code class） | O-294 |
| 五层框架落地 | O-297（CI 自检）+ O-255/O-248/O-249 |
| 双派发 | O-255、O-256 |

## 6. 与相邻分区的边界

- **vs P1（I/O 核心）**：本区不改 `f_read`/`f_write`/`cut` 的缓冲区与系统调用实现；O-276 只引入 `FileHandle`/`ByteRange` 接口，落盘细节留给 P1。
- **vs P2（元数据/路径）**：O-277 仅提出用 `std::filesystem` 替换依赖；枚举/`term`/分隔符/编码语义仍属 P2（P2 的 O-117、O-097 等）。
- **vs P3（可靠性/安全）**：O-254 dry-run 只定义"计划/应用"两段接口，原子替换、临时文件、fsync 协议属 P3（O-121…O-139）；O-274 只定义 `error_code` 类型与 category，`errno` 具体分类属 P3 O-179；`merge` 注入属 P3 O-171。
- **vs P4（性能/算法）**：O-263 聚焦"自增表指针"状态 bug，线性派发的性能收益归 P4 O-212；O-286 只加构建目标，消毒器"常开"测试策略归 P4 O-237。
- **vs P5 内 P0 与 P1**：O-248 值域迁移与 O-260 关系列、O-292 兼容层有依赖关系（已在方案里以"配合/依赖"标注）；O-275→O-295、O-245→O-270 的依赖方向均已写清。

## 7. 不确定项（未编译/未实测，已按 brief 第 6 节降级说明）

1. 所有 `cpp` 片段为契约示意，未在 C++20 双平台编译；`dispatch()`、`status_`、`file_action_count`、`Options`、`IFileSystem` 等为新引入符号。
2. vcxproj 未设 `LanguageStandard` 时按 v143 默认 C++14 处理（MSVC 文档行为，未在本机验证）。
3. Win32 配置缺 `/D WINDOWS_OS=1` 会令 `Cfile::merge` 无定义（由 `file.vcxproj:74-101` 与 `file.cpp:555-570` 推断，需实际构建确认链接错误）。
4. `-D$(main)_TEST=1` 在 `main` 未设时展开为 `_TEST=1` 属 GNU make 变量展开推导；`_TEST` 会打开 `main.cpp:90` 的测试 `main`，未实际构建确认。
5. `printf("%s", nullptr)` 属 C 标准 UB（具体输出取决于 libc，glibc 常打印 `(null)`）；条目只断言"UB/不可依赖"。
6. `std::expected` 为 C++23 设施（非 C++20），O-273 已注明 C++23 或 backport；brief S36 原文含 expected，按 C++23 处理。
7. 动作数为 43（`FileAtcion` 非 none 值 1..43），`FILE_ACTION_COUNT=44`；`Cfile::do_action` 为 21 个 `if`（`file.cpp:641-665`）——均为逐行计数结果。
8. `Caction::register_table` 仅存在于 `ai/skills/iwant-package/SKILL.md:126` 示例，`src/action/action.h:7-12` 无该方法（已核实，条目录为"文档与代码漂移"）。
9. `src/all/all_h_include.h` 使用反斜杠 `#include` 路径（如 `"action\action.h"`），Linux 构建会失败；该事实未单列条目（属 P4 构建测试范围），仅此处备注。
10. 各条 `收益` 中带"需实测确认"者（如 O-278 编译时间）未做前后量化。

## 8. 校验方式

- 临时脚本（不入库）：`%TEMP%\check_p5.py`、`check2_p5.py`、`stats_p5.py`、`fence_p5.py`，用仓库自带 Python 运行；校验项为：条数/编号/字段/顺序/标题长度/现状与建议字数（≤144）/风险格式/优先级计数/引用统计/片段计数/围栏配对/导语行数。
- 最终一次校验输出：`entries: 60`、`continuous: True`、`priority {'P0':10,'P1':22,'P2':28}`、`refs 60/12 IDs`、`cpp entries 49`、`ERRORS: 0`。
