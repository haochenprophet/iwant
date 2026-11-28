# 优化方案 P5：架构 / CLI / API / 工程化（O-241…O-300）

<!-- 定稿文件。过程稿与自检记录见 ai/file-class/；机器可读版见 ../data/。 -->
> **定稿说明**：本文由 `ai/file-class/drafts/opt-05-architecture-cli.md` 定稿提升，原始草稿、子任务自检记录与写作契约保留在 `ai/file-class/`（AI 工作区）。同目录 `data/optimizations.csv` / `data/optimizations.json` 是 300 条优化的机器可读版本。

本区覆盖 file 包"包之上"的问题：命令层六步与退出码、`argv` 契约、帮助/版本/别名/选项体系、输出契约（JSON/CSV/dry-run/进度）、动作表值域与锚点、双派发与注册表、类的 RAII 与错误模型、接口分层、头文件依赖、C++ 标准升级、构建与打包、文档/命名/i18n/日志、可测试性与五层框架守卫。逐函数 I/O 细节、算法实现与安全语义分别留给 P1/P3/P4，本区只在接口层提及。
事实基线：`Cfile::deal_cmd`（`src/file/file.cpp:790`）自实现六步并恒返回 0；`file_action[]`（`src/file/file_action.i:69-131`）43 动作 + 1 锚点，`action` 列全 `nullptr`，`FileAtcion`（`src/file/file_action.h:30-75`）是顺序值而非 BITn；派发实际由 `Cfile::do_action` 的 21 个 `if` 完成（`src/file/file.cpp:639-667`），`Object::deal_action`（`src/object/object.cpp:886-897`）在包内是死代码。
所有目标行号均按当前工作区源码核对；收益中标注"需实测确认"处表示依赖构建/基准，未做量化断言。
**P0 清单**：
- O-241 `deal_cmd` 恒返回 0；O-242 未知动作被 atoll 静默接受；O-243 缺 `--help/--version`；O-244 帮助文本拼写错误；O-245 `FILE_ACTION_COUNT` 含锚点
- O-246 缺参静默失败；O-247 `argv[1]/argv[2]` 契约未固化；O-248 `FileAtcion` 顺序值非 BITn；O-255 表 `action` 列全空致 `deal_action` 死代码；O-256 `do_action` if 链与表派发并存

### O-241 deal_cmd 恒返回 0：退出码链路断裂
- 目标: `Cfile::deal_cmd` — `src/file/file.cpp:790`
- 层次: CLI 契约 / 退出码
- 现状: 六步执行完固定 `return 0`（`file.cpp:819`）；`main`（`832`）返回 `main_return_value`，初值 -1（`object.cpp:123`），却被 `checksum` 写成校验和（`file.cpp:659`），>255 截断。
- 建议: `deal_cmd` 返回 0/1/2 三态，`main` 只映射状态；结果值走 stdout 或 `--json`，不再借道退出码。
- 方案:
  1. `Cfile` 增 `int status_`（0 成功 / 1 运行失败 / 2 用法错误）。
  2. `do_action` 各分支把返回值按仓库语义 `<0 失败/==0 成功/>0 结果值` 归一化后写 `status_`。
  3. `deal_cmd` 末尾 `return status_`；测试 `main` 同步改为返回状态而不是结果值。
```cpp
int Cfile::do_action(void *a) {
    int r = this->dispatch(a);          // 结果值语义
    this->status_ = (r < 0) ? 1 : 0;    // 状态与结果解耦
    return this->status_;
}
// main(): Cfile f; return f.deal_cmd(argc, argv);   // 已是 0/1/2
```
- 收益: 退出码稳定为 0/1/2；不再被校验和截断；shell 可 `file ... && next` 串联。
- 风险: 中 · P0
- 参考: [S01] 退出状态约定；[S38] 返回值必须检查

### O-242 未知动作被 atoll 静默接受
- 目标: `Cfile::deal_cmd` 步骤 4 — `src/file/file.cpp:809-811`
- 层次: CLI 契约 / 输入校验
- 现状: `get_action` 未命中后 `this->action = atoll(argv[1])`（`file.cpp:810`）：`file 9 f` 得 9，无分支命中仍返回 0（`file.cpp:666`）；`file foo f` 得 0 后静默返回 -1，均无提示。
- 建议: 删除 `atoll` 回退，CLI 路径未命中即报 usage error（退出码 2）；数字动作只保留给内部 dispatch。
- 方案:
  1. 未命中时打印 `unknown action` + 最近邻（编辑距离 1-2 的命令词）。
  2. 数字形态动作迁到隐藏选项 `--action-id=N`，仅调试构建可用。
```cpp
ACTION_T a = this->get_action(file_action, file_action_count, argv[1]);
if (a == 0) {
    std::cerr << "file: unknown action '" << argv[1] << "'\n";
    std::cerr << "try 'file --help' or 'file --help " << argv[1] << "'\n";
    return 2;
}
```
- 收益: 拼错动作 100% 可见；退出码可靠；避免误把数字当动作执行。
- 风险: 低 · P0
- 参考: [S38] 输入校验

### O-243 缺 --help/--version 全局入口
- 目标: `Cfile::deal_cmd` 步骤 1 — `src/file/file.cpp:795-799`
- 层次: CLI / 自描述
- 现状: `--help` 只因 `argc<3` 误撞帮助分支；`file --version` 同样打 43 行动作表后返回 -1；`file read --help` 把 `--help` 当文件名（`file.cpp:674`）后失败，没有版本号/构建信息可查。
- 建议: 在动作解析前识别 `-h/--help`、`-V/--version`；帮助走 stdout，未知参数走 stderr，退出码 0/2 分开。
- 方案:
  1. 新增 `FILE_VERSION`（`file.h`），与 `winIwant` 发布号同步，`--version` 输出 `file <ver> (<git describe>)`。
  2. `print_usage()` 输出 `usage: file <action> <arg>... [options]` 三行概要。
  3. 帮助不再依赖 `argc<3` 的错误路径。
```cpp
static bool is_help(const char *s) { return !strcmp(s, "-h") || !strcmp(s, "--help"); }
if (argc >= 2 && is_help(argv[1])) { this->print_usage(stdout); return 0; }
if (argc >= 2 && !strcmp(argv[1], "--version")) { printf("file %s\n", FILE_VERSION); return 0; }
```
- 收益: `file --help | less` 可管道；包管理器/脚本可探测版本；帮助与错误分离。
- 风险: 低 · P0
- 参考: [S01] Utility Syntax Guidelines

### O-244 帮助文本三处拼写错误
- 目标: `FILE_FIND_RELPACE_HELP` — `src/file/file_action.i:53`；`FILE_INSERT_HELP` — `src/file/file_action.i:40-41`
- 层次: 文档 / 用户契约
- 现状: `relpace`（`file_action.i:53`）、`instert_data`、`linue_number`（`40-41`）、`target_strring`（`54`）进入 `--help`；命令词亦为 `find_relpace`（`116`），拼写错误已是对外契约。
- 建议: 先修 HELP 宏拼写，再新增正名 `find_replace` 并把 `find_relpace` 标为废弃别名，保持一个版本兼容。
- 方案:
  1. 修宏：`instert_data`→`insert_data`、`linue_number`→`line_number`、`target_strring`→`target_string`。
  2. 表内新增 `find_replace` 行（`file_action.i:116` 前），旧词保留并输出 `deprecated` 提示。
  3. CI 加 `grep -rnE 'relpace|instert|linue|strring' ai/ src/file/` 断言为空。
```cpp
#define FILE_INSERT_HELP "insert <input_file> <output_file> <insert_data> <data_type:S|F> <offset/line_number/find_data> <L|O|B|A>"
#define FILE_FIND_REPLACE_HELP "find-replace <dir> <term> <find_string> <target_string>"
#define FILE_FIND_RELPACE_HELP "find_relpace ... (deprecated, use find-replace)"
```
- 收益: 帮助文本 0 处拼写错误；用户可按正名发现命令；文档检索可断言。
- 风险: 低 · P0
- 参考: [S01] 帮助与用法约定

### O-245 FILE_ACTION_COUNT 含锚点
- 目标: `FILE_ACTION_COUNT` — `src/file/file_action.i:133`
- 层次: 动作表 / 边界
- 现状: 表 44 行=43 动作+锚点（`file_action.i:130`），计数 44 传给 `action_help`/`get_action`（`797,809`）；`get_action` 靠 `is_action_end`（`938`）break，判据变即空指针。
- 建议: 计数改为"不含锚点"的 43 并单独保留锚点常量；加 `static_assert` 与表尾自检，禁止把 count 当含锚点用。
- 方案:
  1. 新增 `constexpr int file_action_count = 43;`，`FILE_ACTION_COUNT` 仅作物理行数。
  2. 所有 `(int)FILE_ACTION_COUNT` 调用点换 `file_action_count`。
  3. 启动断言 `file_action[file_action_count]` 全零（t/action_class/name/action/help）。
```cpp
constexpr int file_action_count = (int)(sizeof(file_action) / sizeof(Action)) - 1; // 43
static_assert(sizeof(file_action) / sizeof(Action) == 44, "anchor row required");
// 运行期一次自检：
int check_anchor() {
    const Action &a = file_action[file_action_count];
    return (a.t == 0 && a.action_class == 0 && a.name == nullptr) ? 0 : -1;
}
```
- 收益: 表边界单一来源；帮助恒 43 行；锚点判据变化时快速失败而非空指针。
- 风险: 低 · P0
- 参考: [S37] 不变量与边界

### O-246 缺参静默失败
- 目标: `Cfile::find` — `src/file/file.cpp:315`；`Cfile::list` — `src/file/file.cpp:324`
- 层次: CLI / 参数校验
- 现状: `find`/`list` 无参数校验，`do_action` 直传 `argv[3]`（`662,664`）；`file find dir` 的 `argv[3]` 是 `nullptr`，`printf("%s")`（`318`）与 `Cpath::list` 同收空 term。
- 建议: `set_action_parameter` 对 `find/list/fd/ls/dir/ll` 统一 `argc>3` 校验，失败打印 usage 并返回退出码 2。
- 方案:
  1. 抽 `int require_args(int argc, int need, const char *usage)`。
  2. 替换 `file.cpp:742-759` 两段空 `if (argc>3) {}` / `if (argc>5) {}`。
  3. 错误消息带实际/期望个数，走 stderr。
```cpp
if (!this->require_args(argc, 4, FILE_FIND_HELP)) return -1;
// require_args: argc < need → fprintf(stderr, "file: need %d args\n%s\n", need - 2, usage); return 0;
```
- 收益: 缺参从静默变可见且非零退出；`Cpath::list` 不再收空 term；`%s` 空指针 UB 消除。
- 风险: 低 · P0
- 参考: [S38] 空指针与参数校验

### O-247 argv[1]/argv[2] 契约未固化
- 目标: `Cfile::deal_cmd` — `src/file/file.cpp:802-814`；`Object::dispatch_cmd` — `src/object/object.cpp:1448`
- 层次: 命令层 / 参数契约
- 现状: `dispatch_cmd` 调 `deal_cmd(argc-1,&argv[1])`（`object.cpp:1448`）；`Cfile` 内动作固定 `argv[1]`、参数自 `argv[2]` 起（`file.cpp:674,809`），契约仅见注释，两种入口偏移不同却无断言。
- 建议: 把契约固化为 `CliArgs` 值类型（`action()/param(i)`），加断言与两种入口的单测。
- 方案:
```cpp
struct CliArgs {
    int argc; char **argv;
    const char *action() const { return (argc > 1) ? argv[1] : ""; }
    const char *param(int i) const { return (i + 2 < argc) ? argv[i + 2] : nullptr; } // i=0→argv[2]
    bool silent_tail() const { return argc > 1 && !strcmp(argv[argc - 1], "silent"); }
};
```
  1. `deal_cmd` 首行构造 `CliArgs a{argc, argv}` 并 `assert(a.action()[0])`。
  2. `set_action_parameter` 全改 `a.param(n)`，删除裸下标。
  3. 单测覆盖 `deal_cmd(3,{"file","cat","f"})` 与 `dispatch_cmd(4,{"file","file","cat","f"})`。
- 收益: 越界集中到 3 个访问器；两入口行为一致；新动作不再踩偏移。
- 风险: 中 · P0
- 参考: [S01] Utility Syntax；[S38]

### O-248 FileAtcion 顺序值非 BITn
- 目标: `enum class FileAtcion` — `src/file/file_action.h:30-75`
- 层次: 动作层 / 值域
- 现状: 43 个值按声明顺序取 1..43，非 `BITn`；表 `r` 全为 `equal`（`file_action.i:70-128`）掩盖后果，一旦启用 `bit_and/bit_or`（`object.cpp:877-878`）或组合动作，值会撞位。
- 建议: 值域改 `none=0, read=BIT0 …`（43 值 < 64，`ACTION_T` 为 `unsigned long long`），命令词不变，分三步迁移。
- 方案:
  1. 脚本生成 `= BITn` 并加位唯一性 `static_assert`。
  2. 迁移顺序：改枚举+断言 → 改表关系列（O-260）→ 删除 `atoll`（O-242）。
  3. 旧数字动作只经兼容层 `--action-legacy=N` 接受（O-292）。
```cpp
enum class FileAtcion : ACTION_T {
    none = 0,
    read = BIT0, cat = BIT1, cut = BIT2, copy = BIT3, cp = BIT4, create = BIT5,
    /* … 至 sw = BIT42 … */
};
constexpr ACTION_T fv(FileAtcion a) { return static_cast<ACTION_T>(a); }
static_assert(fv(FileAtcion::read) == (ACTION_T)BIT0, "value domain changed");
```
- 收益: 与 SKILL 的 BITn 规范一致；组合动作可行；表关系列才有意义。
- 风险: 中 · P0
- 参考: [S37] 类型不变量

### O-249 deal_cmd 重复实现通用六步
- 目标: `Cfile::deal_cmd` — `src/file/file.cpp:790`；`Object::deal_cmd` — `src/object/object.cpp:1470`
- 层次: 命令层 / 框架复用
- 现状: 两套六步：通用版有 `min_input`（`object.cpp:1475`）、失败打帮助（`1494-1498`）、传表项（`1501`）；`Cfile` 版硬编码 3（`file.cpp:795`）、失败直返（`814`）、不传表项（`817`）。
- 建议: 删除 `Cfile::deal_cmd` 的重复实现，改为委托基类通用版并传 `min_input=3`，只保留 `do_action` 覆写。
- 方案:
  1. `deal_cmd` 改为一行委托，删除 step1-6 的 28 行。
  2. `do_action(void *a)` 保留签名（基类为 `void*`，`object.h:370`），内部把 `a` 转 `Action*` 供表驱动使用。
  3. 统一失败时打帮忙的行为，补测试。
```cpp
int Cfile::deal_cmd(int argc, char *argv[]) {
    return Object::deal_cmd(argc, argv, file_action, file_action_count, 3);
}
```
- 收益: 六步单点维护；帮助-on-error 一致；file.cpp 约减 30 行。
- 风险: 中 · P1
- 参考: [S37] 复用而非复制

### O-250 silent 位置无关扫描改 -q/--quiet
- 目标: `Cfile::deal_cmd` 步骤 3 — `src/file/file.cpp:806`；`Object::get_cmd` — `src/object/object.cpp:1649`
- 层次: CLI / 输出控制
- 现状: `silent` 从尾向头扫描（`object.cpp:1651-1656`）且不从 argv 删除，仍占一个槽位；`file silent cat f` 会把 `silent` 当动作（`argv[1]`）直接失败，而 `file cat f silent` 生效，语义取决于位置。
- 建议: 引入 `-q/--quiet`、`-v/--verbose` 显式选项；`silent` 仅作为尾随兼容词保留一个版本并在 stderr 提示 deprecated。
- 方案:
  1. 预扫描只处理 `-`/`--` 前缀 token，产出 `Options`，位置参数压缩后交给六步。
  2. 旧 `silent` 词命中时置 `Options.quiet` 并打印一次警告。
  3. 帮助文本改 `usage: file <action> <arg>... [-q|-v] [silent]`。
```cpp
struct Options { bool quiet = false; int verbose = 0; bool json = false, dry_run = false; };
Options parse_options(int &argc, char **argv, std::vector<char *> &pos); // 原地压缩 argv
```
- 收益: 选项可组合、可文档化；命令行位置不再改变语义；与 POSIX 惯例一致。
- 风险: 中 · P1
- 参考: [S01] Utility Syntax Guidelines；[S04] 命令行传统

### O-251 set_action_parameter 三件套缺失
- 目标: `Cfile::set_action_parameter` — `src/file/file.cpp:671`
- 层次: 命令层 / 参数解析
- 现状: 43 动作仅 crc/cut/cat/copy/rename/compare/fr/md5/swap 有分支（`677-785`）；`size/exist/checksum/list/find` 无校验；`f_name=argv[2]` 无条件（`674`），`find` 无分支。
- 建议: 每动作强制"校验/默认值/帮助"三件套，用 `ParamSpec{min_argc,max_argc,defaults,help}` 表驱动。
- 方案:
  1. 建 43 行 `ParamSpec` 表（下标与 `FileAtcion` 对应），先覆盖 P0 的 find/list/fr/swap/replace/insert。
  2. 默认值由 `spec.apply_defaults(*this)` 写入，替代散落赋值。
  3. CI 断言每个动作都有 spec。
```cpp
struct ParamSpec { int min_argc, max_argc; const char *usage; int (*parse)(Cfile &, int, char **); };
const ParamSpec &spec_for(ACTION_T a);
if (argc < spec.min_argc) { this->action_help(file_action, file_action_count); return -1; }
```
- 收益: 缺参保底；参数语义单点；新增动作模板化，不再漏校验。
- 风险: 中 · P1
- 参考: [S38] 输入校验

### O-252 诊断与结果共用 stdout
- 目标: `is_exist` — `src/file/file.cpp:53`；`f_size` — `file.cpp:103`；`rm`/`rn` — `file.cpp:416,429`
- 层次: CLI / 输出契约
- 现状: 结果（`is_exist=1`、`name size=4`）与错误（`Error deleting file`）都写 stdout；`silent` 只压部分行；管道消费者无法区分数据与诊断，`file size f | xargs` 会把诊断当参数。
- 建议: 结果走 stdout、诊断走 stderr；`silent` 只压诊断不压结果；新增 `emit(Diag,fmt,...)` 统一出口。
- 方案:
```cpp
enum class Diag { debug, info, warn, error };
void Cfile::emit(Diag l, const char *fmt, ...);
// is_exist: emit(Diag::info, "%d\n", ret);        // 结果
// rm 失败 : emit(Diag::error, "cannot remove %s", filename); // stderr
```
  1. 先改 `rm`/`rn`/`f_size`/`is_exist` 四个函数。
  2. `silent` 映射为 `Diag::warn` 以上才输出。
  3. 测试断言成功时 stderr 为空。
- 收益: 管道可直接消费；错误可被 shell 捕获；`-q` 语义可控。
- 风险: 中 · P1
- 参考: [S01] 标准输出/标准错误约定

### O-253 无 --json 机器可读输出
- 目标: `Cfile::do_action` — `src/file/file.cpp:639-667`（各动作自行打印）
- 层次: CLI / 输出格式
- 现状: 输出是无 schema 的自由文本：`is_exist=1`（`file.cpp:53`）、`check_sum=0x%08X`（`163`）、`file : a == b`（`461`）；无 `--json` 入口，脚本只能正则，格式一改即失效。
- 建议: 增加 `--json`，动作结果统一填充 `FileResult` 后序列化为单行 JSON；诊断仍走 stderr。
- 方案:
```cpp
struct FileResult {
    std::string action; int status = 0;
    std::string path; uint64_t size = 0; std::string digest; bool equal = false;
};
std::string to_json(const FileResult &r); // {"schema":"file/1","action":...}
```
  1. 各动作先填 `FileResult`，文本/JSON 两种 renderer 共用。
  2. `--json` 时 stdout 只允许一行 JSON。
  3. schema 版本号固定为 `file/1`，字段只增不改。
- 收益: 脚本无需正则；输出可断言；与 `--csv` 共享数据源。
- 风险: 中 · P1
- 参考: [S37] 表示与渲染分离

### O-254 无 --dry-run 预演入口
- 目标: `Cfile::do_action` — `src/file/file.cpp:639`（cut/copy/rm/rn/swap 均直接落盘）
- 层次: CLI / 变更安全
- 现状: `cut` 先打印计划（`file.cpp:247`）但仍立即 `fopen(out_file,"wb")` 截断目标（`258`）；`rm`/`rn`/`swap` 无预演；CI/审计无法先看将发生什么。
- 建议: 新增 `--dry-run`：所有写/删/改名动作只输出计划（源→目标、偏移、字节数、是否覆盖）并返回 0。
- 方案:
```cpp
struct WritePlan { std::string src, dst; uint64_t offset = 0, bytes = 0; bool overwrite = false; };
std::vector<WritePlan> Cfile::plan() const;          // 纯计算，无 I/O 副作用
int Cfile::apply(const WritePlan &p, bool dry_run);  // dry_run 时只 emit
```
  1. `do_action` 拆成 plan + apply 两段。
  2. `--dry-run` 时 apply 仅打印 `would write/remove/rename ...`。
  3. 与 `--json` 组合输出计划数组，退出码 0。
- 收益: 不可逆操作可预演；演练/审计可测；默认输出被误覆盖前可见。
- 风险: 中 · P1
- 参考: [S10] 应用层写顺序；[S32] 持久性与原子改名实践

### O-255 表 action 列全空致 deal_action 死代码
- 目标: `file_action[]` 第 4 字段 — `src/file/file_action.i:70-128`；`Object::deal_action` — `src/object/object.cpp:886-897`
- 层次: 动作层 / 派发机制
- 现状: 44 行表 `action` 列全 `nullptr`，`deal_action` 见 `action==nullptr` 即跳过（`892`）；file 从不调 `deal_action`/`set_action`，表驱动是死代码，派发靠 `do_action`。
- 建议: 二选一收口——推荐填表：新增 `FileActionRow`（含成员函数指针）并行表，`do_action` 由表驱动；或删除该机制并在注释中声明 file 不使用 `deal_action`。
- 方案:
  1. 定义强类型行（不用 `void*` 存成员指针）：`int (Cfile::*fn)(void*)`。
  2. `do_action` 查表调用，未命中报 unknown action。
  3. 过渡期用开关 `file_use_table_dispatch` 对比两套派发输出一致。
```cpp
struct FileActionRow { ACTION_T t; const char *name; int (Cfile::*fn)(void *); const char *help; };
static const FileActionRow rows[] = {
    { (ACTION_T)FileAtcion::read, "read", &Cfile::action_read, FILE_READ_HELP },
};
int Cfile::do_action(void *a) {
    for (const auto &r : rows) if (r.t == this->action) return (this->*r.fn)(a);
    return this->usage_error(this->action);
}
```
- 收益: 派发单点；删 21 个 if；新增动作只改表；表驱动可被单测直接遍历。
- 风险: 高 · P0
- 参考: [S37] 类型安全与表驱动

### O-256 do_action if 链与表派发并存
- 目标: `Cfile::do_action` — `src/file/file.cpp:639-667`
- 层次: 动作层 / 派发
- 现状: 43 条动作写成 21 个 `if`（`file.cpp:641-665`），每次全量比较；别名散落（`cp/copy` 644、`rm/del` 647-648、`move/mv` 650-651）；表里的 `action_class`/`r` 不参与派发。
- 建议: 别名先归一化为 canonical，再以 `switch` 或函数表派发，`default` 分支一律 usage error。
- 方案:
```cpp
switch (this->action) {
case (ACTION_T)FileAtcion::read: this->set_main_ret(this->cat()); break;
case (ACTION_T)FileAtcion::cat:  this->set_main_ret(this->cat(range_start(), range_size(), display_type)); break;
// … 其余 20 个 canonical 分支 …
default: return this->unknown_action(this->action);   // 退出码 2
}
```
  1. `canonical_action(ACTION_T)` 把 cp→copy、del→remove、mv→rename。
  2. 用脚本从 `file_action.i` 生成 `switch` 片段，防止手写漂移。
  3. 默认分支取代静默成功（配合 O-241）。
- 收益: 派发 O(1) 而非 21 次比较；别名合并；unknown action 不再静默。
- 风险: 中 · P0
- 参考: [S37] 单一事实源

### O-257 FileAtcionClass 只写不读
- 目标: `enum class FileAtcionClass` — `src/file/file_action.h:6-28`
- 层次: 动作层 / 元数据
- 现状: 20 个分组值只出现在表第 1 列（`file_action.i:70-128`）；运行期只有锚点判据读 `action_class==0`（`object.cpp:917`），分组既不参与派发也不参与帮助分类，属死字段。
- 建议: 删除，或让它承担真实职责（帮助分组 / 危险级别 / 插件注册键）；推荐后者，供 `--dry-run` 与权限层使用。
- 方案:
  1. 改名 `FileActionClass`，语义改为 `read_only/create/remove/rename/mutate`。
  2. `action_help` 按 class 输出小节标题（配合 O-270）。
  3. `--dry-run` 用 class 判定"哪些动作本来会写盘"。
```cpp
enum class FileActionClass : int { read_only = 0, create = 1, remove = 2, rename = 3, mutate = 4 };
const char *group_title(FileActionClass c);
```
- 收益: 消除只写不读字段；帮助可按组浏览；危险动作可被策略层识别。
- 风险: 低 · P1
- 参考: [S37] 避免冗余状态

### O-258 别名语义 cp/copy、mv/rename、rm/del
- 目标: `do_action` 别名分支 — `src/file/file.cpp:644,647-648,650-651`；表 — `src/file/file_action.i:73-86`
- 层次: 动作层 / 别名契约
- 现状: 6 组别名只是同 `t` 多行（`file_action.i:73-74`），`cp`与`copy`无差异；`move/mv` 与 `rename/rn` 共用 `rn()`（`file.cpp:651`），跨卷（EXDEV）与 Windows 覆盖行为未处理却都报成功。
- 建议: 明确"别名完全等价"写进帮助；`mv` 与 `rename` 分开语义，`rn()` 处理 EXDEV 回退或返回明确错误。
- 方案:
  1. 别名表显式化 `{"cp","copy"},{"mv","move"},{"rm","del"},{"fr","find_replace"}`，归一化后只留 canonical。
  2. 帮助把 `cp, copy` 合并一行（43 行降到 ~25 行）。
  3. `rn()` 失败时按 `errno` 分类（见 O-274），EXDEV 提示"需 copy+remove"。
```cpp
struct Alias { const char *word; FileAtcion canonical; };
static const Alias aliases[] = { {"cp", FileAtcion::copy}, {"mv", FileAtcion::move}, {"del", FileAtcion::remove} };
ACTION_T canonical_action(ACTION_T a);
```
- 收益: 帮助行数降约 40%；别名行为可断言；跨目录移动不再误报成功。
- 风险: 中 · P1
- 参考: [S01] rename 语义；[S02] EXDEV

### O-259 动作表不可注册扩展
- 目标: `file_action[]` — `src/file/file_action.i:69`；`Caction` — `src/action/action.h:7`
- 层次: 动作层 / 扩展机制
- 现状: 动作表是 `.i` 单 TU 全局数组，新增动作要改 `file_action.h`、`.i`、`file.cpp` 三处；`SKILL.md:126` 的 `Caction::register_table` 在 `action.h:7-12` 中不存在（类无此方法）。
- 建议: 落地 `Caction` 注册表：`add/find/freeze`，file 启动时注册内置 43 动作，外部可追加；文档与代码对齐。
- 方案:
```cpp
class Caction : public Object {
public:
    int add(std::string_view name, ACTION_T t, const char *help, HandlerFn fn);
    const ActionRow *find(std::string_view name) const;
    void freeze();   // 查找/帮助前锁定，防并发注册
};
Caction &file_actions();   // 进程内单例，main 早期初始化
```
  1. 表数据迁成 `file_actions()` 初始化代码。
  2. 内置动作静态注册；`--list-actions` 输出 JSON 清单。
  3. 插件经 `dlsym`/`LoadLibrary` 导出 `file_register_actions(Caction*)`。
- 收益: 改动点从三处降到两处；动作可外挂；动作清单可审计。
- 风险: 高 · P1
- 参考: [S37] 开闭原则

### O-260 关系列全 equal 组合语义缺失
- 目标: `file_action[].r` — `src/file/file_action.i:70-128`
- 层次: 动作表 / 关系语义
- 现状: 44 行全为 `EatcionRelation::equal`，`bit_and/bit_or`（`object.cpp:877-878`）在 file 表从未出现；`ACTION_T` 注释称支持 action flag（`object.h:182`），设计与实现脱节。
- 建议: 明确 file 包是否支持组合：不支持则写入注释并让 `set_action` 拒绝非 equal 表；支持则配合 O-248 补组合行。
- 方案:
  1. 在 `file_action.i` 顶部注释"file 包仅支持 equal，不支持组合动作"。
  2. `Object::set_action` 加校验：`r != equal` 时返回 false 并 `assert`。
  3. 若将来要支持，样例：`{..., (ACTION_T)(fv(FileAtcion::cat)|fv(FileAtcion::read)), EatcionRelation::bit_and, ...}`。
```cpp
bool Cfile::set_action(Action *a, int count) {
    for (int i = 0; i < count && !is_action_end(&a[i]); ++i)
        if (a[i].r != EatcionRelation::equal) return false;   // file 包不支持组合
    return Object::set_action(a, count);
}
```
- 收益: 消除表与框架语义矛盾；帮助不再暗示可组合；误用组合立即失败。
- 风险: 低 · P2
- 参考: [S37]

### O-261 动作表 .i 单 TU 无守卫
- 目标: `Action file_action[]` — `src/file/file_action.i:69`
- 层次: 包结构 / ODR
- 现状: `.i` 定义非 static 全局数组，只靠"仅被 `file.cpp:2` 包含"的约定成单 TU；`FILE_ACTION_I` 守卫（`file_action.i:1-2`）只防同 TU 重复包含；任何其它 TU `#include` 即重复符号。
- 建议: 表迁到 `file_action.cpp` + 头文件 `extern` 声明，或改为 `inline constexpr` 变量（C++17）。
- 方案:
```cpp
// file_action.cpp
#include "file_action.h"
const Action file_action[] = { /* 43 行 + 锚点 */ };
const int file_action_count = (int)(sizeof(file_action) / sizeof(Action)) - 1;
// file_action.h
extern const Action file_action[];
extern const int file_action_count;
```
  1. 表迁 `.cpp`；HELP 宏留 `.h`（供帮助与测试引用）。
  2. 删除 `.i` 或降级为纯宏片段。
  3. CI 检查 `.i` 文件不在多个 TU 的 include 图。
- 收益: 链接期重复符号风险归零；表可被单测独立链接。
- 风险: 中 · P2
- 参考: [S37] ODR

### O-262 + 作为命令词与 merge 重复
- 目标: `merge_op` 行 — `src/file/file_action.i:95`
- 层次: 动作表 / 命令词
- 现状: 命令词是 `"+"`，`file + a b out` 依赖 shell 原样传递；`merge` 与 `+` 都调 `merge()`（`file.cpp:654`），实现完全相同，`merge_op` 的"操作符"语义没有落地。
- 建议: 正名为 `append`/`cat-add`，`+` 仅作兼容别名；或删除 `merge_op` 只留 `merge`。
- 方案:
  1. 表内新增 `append` 行，`+` 保留 deprecated（配合 O-292）。
  2. 帮助明确 `merge <file...> <out>` 的最后一个参数是输出。
  3. `+` 与 `merge` 归一化到同一 canonical（O-258）。
```cpp
{ (int)FileActionClass::merge, (ACTION_T)FileAtcion::merge, EatcionRelation::equal,
  nullptr, (char *)"append", (char *)FILE_APPEND_HELP },
```
- 收益: 命令词可安全引用；消除重复实现；帮助参数顺序明确。
- 风险: 低 · P2
- 参考: [S01] Utility Syntax

### O-263 get_action(char*) 自增表指针的副作用
- 目标: `Object::get_action(Action*,int,char*)` — `src/object/object.cpp:934`；`Object::get_action(char*)` — `src/object/object.cpp:944`
- 层次: 框架 / 查找
- 现状: `get_action(char*)` 自增成员 `action_table`（`object.cpp:951`），调一次后表指针永久偏移；file 未调 `set_action` 故该重载只返回 0，一旦接入即破坏后续查找；同表查找仍是线性 `strcmp`（`936-940`）。
- 建议: 表按 name 排序 + `lower_bound`（或 `std::unordered_map`）；删除带副作用的 `get_action(char*)` 或改为局部游标 + `const`。
- 方案:
```cpp
const Action *Object::find_action(const Action *a, int n, const char *name) const {
    auto it = std::lower_bound(a, a + n, name,
        [](const Action &x, const char *s) { return std::strcmp(x.name, s) < 0; });
    return (it != a + n && !std::strcmp(it->name, name)) ? it : nullptr;
}
```
  1. 启动时校验表按 name 升序（一次断言）。
  2. `get_action` 全部改 `const`，不移动成员指针。
  3. 单测：同一名称连续查找 3 次结果一致。
- 收益: 查找 O(log n)；消除状态污染；连续查找结果稳定。
- 风险: 中 · P2
- 参考: [S37] const 正确性

### O-264 单字母缩写命令词过密
- 目标: `FileAtcion::fd/fc/fr/rp/ins/sw/ex` — `src/file/file_action.h:47-74`；表 `file_action.i:74,98,117`
- 层次: 动作层 / 命名
- 现状: 43 个命令词里 14 个是 1-2 字母缩写（`fd/fc/fr/rp/ins/sw/ex/sz/ls/ll/rn/rm/cp/mv`）；`fr` 是 `find_relpace` 缩写（`file_action.i:117`），与 `fc`/`fd` 仅一字之差，误输入概率高。
- 建议: 保留缩写为兼容别名，主命令词用全称；`--help` 只列全称与别名，不再以缩写为主。
- 方案:
  1. 主词表：`read/cat/cut/copy/create/add/remove/rename/move/exist/size/merge/replace/compare/insert/checksum/crc/md5/find/find-replace/list/different/swap`。
  2. 缩写进别名表（O-258），输出时标注 `alias`。
  3. 帮助按终端宽度截断（`$COLUMNS`）。
- 收益: 命令可发现性提升；误输入减少；帮助更短。
- 风险: 低 · P2
- 参考: [S01] Utility Syntax

### O-265 多余参数静默忽略
- 目标: `Cfile::set_action_parameter` — `src/file/file.cpp:671-788`
- 层次: CLI / 参数契约
- 现状: 各分支只查 `argc > n` 下限，从不查上限；`file size f extra extra2` 忽略多余参数并成功；`silent` 尾词占槽（`file.cpp:806`）使 argc 偏移不可预测，脚本错误被吞掉。
- 建议: 每动作声明 `max_argc`，超出报 `too many arguments` + usage，退出码 2。
- 方案:
  1. 复用 O-251 的 `ParamSpec.max_argc`。
  2. 解析前剔除尾随 `silent`（O-250）后再计数。
  3. 对 `merge/replace/insert` 等可变参数动作显式声明 `variadic`。
```cpp
if (spec.max_argc > 0 && argc > spec.max_argc) {
    fprintf(stderr, "file %s: too many arguments (got %d, max %d)\n", argv[1], argc - 2, spec.max_argc - 2);
    return 2;
}
```
- 收益: 脚本错误立即暴露；参数偏移不再静默；帮助与校验同源。
- 风险: 低 · P2
- 参考: [S38] 输入校验

### O-266 strtoll 尾指针未校验
- 目标: `set_action_parameter` 的 `strtoll` — `src/file/file.cpp:686,689,699,702,782-783`
- 层次: CLI / 数值解析
- 现状: 6 处 `strtoll(argv[n],&endptr,0)` 从不检查 `*endptr`/`errno`；`file cut f abc` 得 start=0、size=-1 并成功；溢出（ERANGE）静默饱和；`-1` 哨兵与合法值混淆。
- 建议: 统一 `parse_i64(std::string_view)` 返回 `std::optional`，失败报 `invalid number` + usage（退出码 2）。
- 方案:
```cpp
std::optional<int64_t> parse_i64(std::string_view s) {
    std::string tmp(s); char *end = nullptr; errno = 0;
    long long v = std::strtoll(tmp.c_str(), &end, 0);
    if (errno == ERANGE || end == tmp.c_str() || *end != '\0') return std::nullopt;
    return v;
}
```
  1. 替换 6 处调用，失败路径带原字符串。
  2. `size=-1` 哨兵改 `std::optional<uint64_t>`（配合 O-273）。
  3. 单测覆盖 `"0x10"`、`"12abc"`、`"-1"`、`"99999999999999999999"`。
- 收益: 非法数字 100% 报错；溢出可控；哨兵不再与合法值冲突。
- 风险: 低 · P2
- 参考: [S38] 整数转换与溢出

### O-267 查询函数内打印污染管道
- 目标: `Cfile::is_exist` — `src/file/file.cpp:53`；`Cfile::f_size` — `file.cpp:103`；`Cfile::crc` — `file.cpp:193`
- 层次: API / 输出职责
- 现状: 查询函数内部 `std::cout`/`printf`（`is_exist=1`、`<name> size=N`、`check_crc=0x…`），仅靠 `silent` 抑制；作为库函数被其它包调用时无法关闭，输出与返回值重复。
- 建议: 函数只返回结果不打印；打印上移到命令层的 renderer，由 `--json`/`-q` 统一控制。
- 方案:
```cpp
bool Cfile::is_exist(const char *filename) const noexcept;          // 无副作用
std::optional<uint64_t> Cfile::size_of(const char *f_name) const;   // 失败 nullopt
// do_action 中：this->render("exists", this->is_exist());
```
  1. 删除三处打印。
  2. `render()` 按 `--json`/`-q` 分支（复用 O-253）。
  3. CI 用 `grep` 白名单收敛 `file.cpp` 里的 `cout|printf`。
- 收益: 库可复用；输出单点；日志格式可演进。
- 风险: 中 · P2
- 参考: [S37] 单一职责

### O-268 无 --csv/--porcelain 稳定列
- 目标: `find`/`list` 输出 — `src/file/file.cpp:320`（`Cpath::display`）
- 层次: CLI / 表格输出
- 现状: `find`/`list` 直接调 `p.display()`（`file.cpp:320`），列宽/顺序未文档化；无 CSV、无固定列模式，脚本只能按空白切分，路径含空格即错位。
- 建议: `--csv`（RFC 4180 转义）与 `--porcelain`（无表头/无本地化/无颜色）两种稳定模式；列定义 `size,mtime,mode,path`。
- 方案:
```cpp
struct Row { uint64_t size; int64_t mtime; uint32_t mode; std::string path; };
void write_csv(const std::vector<Row> &rows, FILE *out);   // 含引号/逗号转义
```
  1. `Cpath::list` 增加"返回行集合"的重载，不再内部 display。
  2. 命令层渲染 text/csv/json（共用 O-253 数据源）。
  3. 列顺序与 `schema=file/1` 绑定。
- 收益: `awk/cut` 稳定；跨版本兼容；输出可 diff。
- 风险: 中 · P2
- 参考: [S01]

### O-269 大文件操作无进度与统计
- 目标: `Cfile::cut` — `src/file/file.cpp:245`；`checksum` — `file.cpp:152`；`md5` — `file.cpp:203`
- 层次: CLI / 观测
- 现状: 大文件操作无进度、无吞吐、无累计统计；`cut` 只打印一行计划（`file.cpp:247`），`checksum`/`md5` 无耗时/字节数输出，用户无法区分"卡住"与"慢"。
- 建议: `--progress` 在 stderr 输出百分比（仅 TTY），`--stats` 结束时输出 `bytes/elapsed_ms/MB/s`。
- 方案:
```cpp
struct Stats { uint64_t bytes = 0; std::chrono::steady_clock::time_point t0; };
void Cfile::tick(Stats &s, uint64_t n);        // 每个 chunk 调用，限频刷新
void Cfile::report(const Stats &s, FILE *err); // bytes=… elapsed=… rate=…
```
  1. 先接入 `copy`（内部走 `cut`）。
  2. `isatty(_fileno(stderr))` 判定 TTY，非 TTY 自动关闭进度。
  3. `--json` 时 stats 并入结果对象。
- 收益: 长任务可观测；性能回归可量化；CI 无进度噪声。
- 风险: 低 · P2
- 参考: [S16] 真实 I/O 尺寸分布；[S40] 尾延迟观测

### O-270 action_help 无分级与 usage
- 目标: `Object::action_help` — `src/object/object.cpp:921-932`
- 层次: CLI / 帮助系统
- 现状: 一次打印 44 行（`object.cpp:924-930`），格式 `int 命令词 :帮助`（`927`），无 usage 行、无分组、无 `--help <action>`；锚点也计入 count（见 O-245）。
- 建议: `--help` 打分组概览，`--help <action>` 打单条 usage+示例；每条帮助首行固定 `usage:`。
- 方案:
```cpp
int Cfile::print_help(std::optional<std::string_view> action) {
    if (!action) { this->print_usage(stdout); this->print_groups(stdout); return 0; }
    const FileActionRow *row = find_row(*action);
    if (!row) { fprintf(stderr, "file: unknown action '%.*s'\n", (int)action->size(), action->data()); return 2; }
    printf("usage: file %s\n", row->help);
    return 0;
}
```
  1. HELP 宏统一 `usage:` 前缀（配合 O-244）。
  2. 分组来自 `FileActionClass`（O-257）。
  3. 退出码：帮助 0、未知动作 2。
- 收益: 单命令帮助可定位；概览可读性提升；帮助可被测试断言。
- 风险: 低 · P2
- 参考: [S01]

### O-271 析构非虚且缺 override
- 目标: `Object::~Object` — `src/object/object.h:250`；`CmyMemory::~CmyMemory` — `src/memory/myMemory.h:27`；`Cfile` 声明 — `src/file/file.h:29-79`
- 层次: 类设计 / 继承
- 现状: 两个基类析构都不是 `virtual`，但类含大量虚函数；`Cfile` 全部成员函数声明无 `override`（`file.h:29-79`），基类签名一变就静默变成新函数；经 `Object*` 删除 `Cfile` 是 UB。
- 建议: 基类析构加 `virtual`，覆盖一律 `override`，`Cfile` 标 `final`；编译器开 `-Wsuggest-override`/`/w14263` 找遗漏。
- 方案:
```cpp
class Object { public: Object(); virtual ~Object(); };            // object.h:249-250
class Cfile final : public CmyMemory {
public:
    ~Cfile() override;
    int my_init(void *p = nullptr) override;
    int deal_cmd(int argc, char *argv[]) override;
    int set_action_parameter(int argc, char *argv[]) override;
    int do_action(void *a = nullptr) override;
};
```
  1. 改两个基类析构。
  2. 用 `-Wsuggest-override` 找出全部覆盖点补齐。
  3. 加 `CmyMemory` 析构的 `noexcept` 与基类一致性说明。
- 收益: 删除基类指针不再 UB；签名漂移编译期报错；vtable 布局一致。
- 风险: 中 · P1
- 参考: [S37] C.35 虚析构；[S38]

### O-272 缺 rule of five 与裸指针成员
- 目标: `Cfile` 成员 — `src/file/file.h:14-24`；`CmyMemory::addr` — `src/memory/myMemory.h:20`
- 层次: 类设计 / 资源所有权
- 现状: `Cfile` 有 6 个裸 `char*` 成员、`std::fstream ap_fs` 与 `addr`（`myMemory.h:20`）；无拷贝/移动控制，默认拷贝复制 `addr` 导致 double free（配合 `delete[]`）。
- 建议: 裸 `char*` 改 `std::string`/`std::string_view`；`ap_fs` 改函数内局部流；显式 `delete` 拷贝、`default` 移动。
- 方案:
```cpp
class Cfile : public CmyMemory {
public:
    Cfile(const Cfile &) = delete;
    Cfile &operator=(const Cfile &) = delete;
    Cfile(Cfile &&) noexcept = default;
    Cfile &operator=(Cfile &&) noexcept = default;
private:
    std::string f_name_, output_name_ = "out_file", src_, target_, left_, right_, diff_ = "diff.log";
};
```
  1. 先把 6 个 `char*` 换成 `std::string`（`argv` 指针改 `assign` 拷贝）。
  2. 删除 `ap_fs` 成员，`create`/`f_append` 内用局部流。
  3. 补 move 并跑 ASan 验证（O-286）。
- 收益: 拷贝变编译错误；无悬垂指针；string 复用 SSO 减少分配。
- 风险: 高 · P1
- 参考: [S37] C.21/C.66 所有权；[S38]

### O-273 返回码与结果值混淆
- 目标: `Cfile::checksum` — `src/file/file.cpp:152`；`f_size` — `file.cpp:96`；`cut` — `file.cpp:245`
- 层次: API / 错误模型
- 现状: 同一返回值承载"状态+结果"：`checksum` 返回校验和（>0 被仓库约定判为失败）、`f_size` 用 `size_t(-1)` 哨兵（`file.cpp:99,110`）、`cut` 返回字节数（`268`）；调用方无法区分成功/失败/结果值。
- 建议: 统一 `Result<T>`：C++23 `std::expected`，C++20 用 `tl::expected` 或自写；状态码与结果彻底分离。
- 方案:
```cpp
template <class T> using Result = std::expected<T, FileErrc>;   // C++23；C++20 用 backport
Result<uint32_t> Cfile::checksum(std::string_view fname);
Result<uint64_t> Cfile::size_of(std::string_view fname);
Result<uint64_t> Cfile::cut(std::string_view fname, ByteRange range, std::string_view out);
```
  1. 新接口走 `Result`，旧签名保留为 `legacy_*`（O-292）。
  2. 错误码统一 `FileErrc`（O-274）。
  3. `do_action` 以 `if (!r) return report(r.error());` 收口。
- 收益: 结果值不再被误判为失败；无 `size_t(-1)` 哨兵；错误可强制处理。
- 风险: 中 · P1
- 参考: [S36] C++20/23 标准库；[S37] 错误处理；[S38]

### O-274 错误未分类为 error_code
- 目标: `Cfile::rm` — `src/file/file.cpp:414-419`；`Cfile::rn` — `file.cpp:427-431`；`f_read` — `file.cpp:116-117`
- 层次: API / 错误分类
- 现状: 失败只打印固定英文串（`Error deleting file :%s`），不区分 ENOENT/EACCES/EBUSY；`remove()`/`rename()` 的 `errno` 被丢弃；上层无法按类别重试或映射退出码。
- 建议: 定义 `FileErrc` + `std::error_category`，把 `errno`/`GetLastError()` 映射为稳定类别；文案只做显示层。
- 方案:
```cpp
enum class FileErrc { not_found = 1, access_denied, exists, not_empty, cross_device, io_error, invalid_argument };
std::error_code make_error_code(FileErrc e) noexcept;
std::error_code from_errno(int e) noexcept;            // POSIX/Linux
std::error_code from_win32(unsigned long e) noexcept;  // Windows GetLastError
```
  1. 先覆盖 `rm`/`rn`/`open` 三类。
  2. 退出码映射：`not_found/access_denied→1`，`invalid_argument→2`。
  3. 用户可见消息取 `ec.message()`（i18n 见 O-282）。
- 收益: 错误可按类别处理；跨平台统一；退出码映射可测。
- 风险: 中 · P1
- 参考: [S01] errno；[S03] Windows 错误码；[S37]

### O-275 文件系统操作硬编码于 Cfile
- 目标: `Cfile` 直调 `std::fstream`/`fopen`/`remove`/`rename` — `src/file/file.cpp:49,69,258,398,414,427,517,609`
- 层次: 接口分层
- 现状: 文件系统 API 散在成员函数里：`fstream`（`49,69,398`）、`fopen`（`258,517,609`）、`remove/rename`（`414,427`）；换实现（内存/远端/加密层）或注入假 FS 必须改全部函数。
- 建议: 抽象 `IFileSystem`（open/stat/remove/rename/list），`Cfile` 依赖接口；命令层注入真实实现，测试注入假实现。
- 方案:
```cpp
class IFileSystem {
public:
    virtual ~IFileSystem() = default;
    virtual Result<FileHandle> open(const std::string &path, OpenMode m) = 0;
    virtual Result<FileStat> stat(const std::string &path) const = 0;
    virtual Result<void> remove(const std::string &path) = 0;
    virtual Result<void> rename(const std::string &from, const std::string &to) = 0;
};
```
  1. 先落最小接口（open/stat/remove/rename）。
  2. `Cfile` 构造注入 `IFileSystem*`（默认真实实现，O-295）。
  3. 平台差异收进 `PosixFileSystem`/`Win32FileSystem` 两个实现。
- 收益: 单测无需真实磁盘；平台差异集中；依赖倒置可控。
- 风险: 高 · P1
- 参考: [S37] 依赖倒置；[S01]/[S03]

### O-276 裸 FILE* 与区间参数
- 目标: `Cfile::cut` — `src/file/file.cpp:257-266`；`f_write` — `file.cpp:515-522`；`create` — `file.cpp:398-405`
- 层次: 接口分层 / RAII
- 现状: `fopen` 后手工 `fclose`（`file.cpp:258,266`、`517,522`）；`create` 打开后仅靠析构收尾（`39-42`）；`cut` 在 `f_read` 失败后仍 `fopen`；`start/size` 裸参数散落（`235,245`）。
- 建议: `FileHandle` 封装句柄析构自动关闭；`ByteRange{offset,length}` 值类型替代裸 `start/size`。
- 方案:
```cpp
class FileHandle {
public:
    explicit FileHandle(FILE *f) noexcept : f_(f) {}
    ~FileHandle() noexcept { if (f_) std::fclose(f_); }
    FileHandle(const FileHandle &) = delete;
    FileHandle &operator=(const FileHandle &) = delete;
    FILE *get() const noexcept { return f_; }
private:
    FILE *f_;
};
struct ByteRange { uint64_t offset = 0; std::optional<uint64_t> length; };
```
  1. 替换 `cut`/`f_write`/`create` 的裸句柄。
  2. `cat/cut/swap` 的 `start,size` 改 `ByteRange`。
  3. ASan/LSan 验证早退路径无 fd 泄漏。
- 收益: fd 泄漏归零；区间语义自文档化；早退路径安全。
- 风险: 中 · P1
- 参考: [S37] RAII；[S38]

### O-277 依赖自研 Cpath 而非 filesystem
- 目标: `Cfile::find`/`list` 的 `Cpath p` — `src/file/file.cpp:315-327`；`find_relpace` — `file.cpp:329-337`
- 层次: 依赖 / 标准库
- 现状: file 包经 `#include "path/path.h"`（`file.cpp:8`）依赖自研 `Cpath`，`find/list` 都 `p.list(dir,term,0,1,1)`（`319,333`）；目录枚举/路径拼接能力与 `std::filesystem` 重复。
- 建议: 以 `std::filesystem` 重写 `list` 的枚举部分，`Cpath` 仅保留输出格式；最终让 `Cpath` 成为 `IFileSystem` 的一个实现。
- 方案:
```cpp
for (auto &e : std::filesystem::recursive_directory_iterator(dir,
         std::filesystem::directory_options::skip_permission_denied)) {
    if (!match(e.path().filename().string(), term)) continue;
    rows.push_back(to_row(e));
}
```
  1. 先用 `std::filesystem` 重写 `list`（只读路径），输出仍走原格式。
  2. 把 `Cpath` 的 `term` 匹配语义抽成独立函数，保证行为不变。
  3. GCC<9 需 `-lstdc++fs`；C++20（O-283）后免。
- 收益: 少一个自研依赖；路径处理标准化；跨平台差异减少。
- 风险: 中 · P2
- 参考: [S36] `std::filesystem`；[S03] Windows 长路径

### O-278 file.h 头文件依赖过重
- 目标: `src/file/file.h:4-6`
- 层次: 构建 / 依赖
- 现状: `file.h` 顶层引入 `myMemory.h`、`search.h`、`display.h`（`file.h:4-6`）；`object.h` 又带 `data/input/move/relation` 等重头（`object.h:20-29`），包含即编译整条链。
- 建议: `search.h` 移到 `file.cpp`；`DisplayType` 抽到轻量头；`file.h` 只留 `object/object.h` + 动作头 + 前置声明。
- 方案:
```cpp
// file.h
#include "object/object.h"          // CmyMemory 需完整定义（继承）
#include "file_action.h"
#include "output/display_type.h"    // 仅 DisplayType
// file.cpp
#include "algorithm/search.h"
```
  1. 抽 `DisplayType` 到 `output/display_type.h`。
  2. 删除 `file.h` 中的 `algorithm/search.h`。
  3. 用 `clang -ftime-trace`/`-H` 量化头文件开销前后差异。
- 收益: 编译单元开销下降（需实测确认）；依赖图清晰；循环包含风险降低。
- 风险: 低 · P2
- 参考: [S37]

### O-279 查询接口缺 const 与 noexcept
- 目标: `Cfile::is_exist`/`f_size`/`find` 声明 — `src/file/file.h:30-31,38-39,60-61`
- 层次: API / 限定符
- 现状: 查询类函数全部非 `const`；参数是 `char*` 而非 `const char*`/`std::string_view`；无 `noexcept` 标注，异常契约不明；调用方无法对只读查询做 const 传播。
- 建议: 拆 `const` 只读 API（`exists/size_of`），参数改 `std::string_view`，不抛异常的函数标 `noexcept`；旧接口委托。
- 方案:
```cpp
bool exists(std::string_view path) const noexcept;
std::optional<uint64_t> size_of(std::string_view path) const noexcept;
int find(std::string_view dir, std::string_view term);   // 有输出副作用，保持非 const
```
  1. 先加 `exists`/`size_of` 两个 const API。
  2. 旧 `is_exist`/`f_size` 委托新 API（兼容期，O-292）。
  3. `-Wsuggest-attribute=const`/`/analyze` 辅助找可 const 的函数。
- 收益: const 传播；零拷贝传参；异常契约明确。
- 风险: 低 · P2
- 参考: [S35] 避免内存拷贝；[S36] `string_view`；[S37]

### O-280 公有字段代替参数结构体
- 目标: `Cfile` 公有成员 — `src/file/file.h:14-24`
- 层次: 类设计 / 封装
- 现状: 11 个公有数据成员（`f_name`/`s_output_fname`/`ap_fs`/6 个 `char*`/`swap_*`/`display_type`，`file.h:14-24`）可被任意改写；参数分散落字段，动作间互相残留（`fname_left` 未清空）。
- 建议: 引入 `FileRequest` 值类型承载一次调用的全部参数，`run(const FileRequest&)` 只读执行；成员降为 private。
- 方案:
```cpp
struct FileRequest {
    std::string action;
    std::string input, output;
    ByteRange range;
    DisplayType display = DisplayType::string;
    bool silent = false, dry_run = false;
    std::vector<std::string> files;   // merge/find-replace
};
int Cfile::run(const FileRequest &req, FileResult &out);
```
  1. `set_action_parameter` 产出 `FileRequest`，不再写成员。
  2. `do_action(req)` 只读。
  3. `FileRequest` 可反序列化，支撑 `--json` 输入（可选）。
- 收益: 参数无跨调用残留；结构可序列化；同对象可重复使用。
- 风险: 中 · P2
- 参考: [S37] 封装

### O-281 命名拼写 FileAtcion/relpace
- 目标: `enum class FileAtcion` — `src/file/file_action.h:30`；`find_relpace` — `file_action.i:116`；`is_exist_func` 的 `dispaly` — `file.cpp:341,356`
- 层次: 命名 / 可读性
- 现状: `Atcion` 拼写贯穿全包（`FileAtcionClass`/`FileAtcion`），`find_relpace`、`dispaly`（`file.cpp:341,356`）同类错误；`CfileAllot` 与 `Cfile` 前缀撞车；命令词与 enum 名不一致处无注释。
- 建议: 一次性正名 `FileAction`/`find_replace`/`display`，旧名 `using`/别名过渡两个版本，主版本删除。
- 方案:
```cpp
enum class FileAction : ACTION_T { /* … */ };
using FileAtcion = FileAction;              // 兼容旧名
enum class FileActionClass : int { /* … */ };
using FileAtcionClass = FileActionClass;
```
  1. 新增正名，旧名 `using`。
  2. 命令词 `find_relpace` 走 O-244 废弃通道。
  3. 冻结期后在主版本删除旧名，CHANGELOG 记录。
- 收益: 拼写错误清零；搜索/文档一致；新人上手成本降低。
- 风险: 低 · P2
- 参考: [S37] 命名

### O-282 language 字段未被 file 使用
- 目标: `Object::language` — `src/object/object.h:215`；file 帮助文案 — `src/file/file_action.i:6-67`；错误串 — `file.cpp:416,429`
- 层次: CLI / 国际化
- 现状: `Object` 已有 `language`（`object.h:215`，初值 `EnglishLanguage`，`object.cpp:109`），但 file 的帮助/错误全为硬编码英文；无 `--lang`、无文案表、无稳定错误 key。
- 建议: 文案抽到 `file_strings`（`{en,zh}` 两列），`--lang=en|zh` 或 `LANG`/`LC_ALL` 选择；错误同时给稳定 key。
- 方案:
```cpp
struct Msg { const char *en; const char *zh; };
constexpr Msg MSG_NOT_FOUND{"cannot open '%s': No such file", "无法打开 '%s'：文件不存在"};
const char *tr(const Msg &m);   // 按 Cfile::language 选列
```
  1. 抽 43 条 HELP + 8 条错误文案。
  2. `--lang` 优先，其次 `LANG`/`LC_ALL`。
  3. `--json` 输出错误 key（如 `file.not_found`）代替自然语言。
- 收益: 中英可切；文案集中可校对；错误 key 稳定。
- 风险: 中 · P2
- 参考: [S01]

### O-283 C++11 到 C++20 升级路径
- 目标: `src/file/Makefile:8`（`-std=gnu++11`）；`winIwant/file/file/file.vcxproj:74-133`（未设 `LanguageStandard`）
- 层次: 构建 / 语言标准
- 现状: Linux 用 `-std=gnu++11`（`Makefile:8`），MSVC 未设 `LanguageStandard`（`vcxproj:74-133`）默认 C++14；两端不一致，`filesystem`/`string_view`/`expected` 不可用。
- 建议: 目标 C++20（`-std=c++20` / `stdcpp20`），分两步走：先统一到 C++17 修兼容，再升 C++20；`std::expected` 留 C++23 或 backport。
- 方案:
  1. 第一步：Makefile 改 `-std=gnu++17`，vcxproj 加 `<LanguageStandard>stdcpp17</LanguageStandard>`，开 `-Werror` 清兼容问题。
  2. 第二步：改 `-std=c++20`/`stdcpp20`，启用 `std::span`/`std::string_view`/`<bit>`。
  3. 第三步：`std::expected` 用 C++23 或 `tl::expected`（O-273）。
- 收益: 现代库可用；两平台标准一致；`filesystem` 免额外链接；`-std=gnu++11` 的 GNU 扩展依赖被显式清理。
- 风险: 中 · P1
- 参考: [S36] C++20 标准；[S03] MSVC 标准开关

### O-284 Makefile glob 与无依赖跟踪
- 目标: `src/file/Makefile:5,7-18`；`src/Makefile:6,8-18`
- 层次: 构建 / 增量
- 现状: `source_code = *.cpp ../*.cpp …`（`Makefile:5`）用 glob 拼进单条 `g++`（`17`），每次全量重编；无 `.d` 依赖与对象规则；`-D$(main)_TEST=1` 在 `main` 未定义时展开为 `_TEST=1`（`9`）。
- 建议: 改为对象文件规则 + `-MMD -MP` 依赖；glob 用 `$(wildcard)` 且显式排序；测试宏默认值显式化。
- 方案:
```make
CXXFLAGS += -std=c++20 -MMD -MP
SRCS := $(sort $(wildcard *.cpp)) $(sort $(wildcard ../math/*.cpp)) $(sort $(wildcard ../file/*.cpp))
OBJS := $(SRCS:%.cpp=$(BUILD)/%.o)
-include $(OBJS:.o=.d)
$(TARGET): $(OBJS) ; $(CXX) $(LDFLAGS) -o $@ $^
```
  1. 建 `build/` 目录与 `.o` 规则。
  2. `-MMD -MP` 生成头依赖。
  3. 删除 `-D$(main)_TEST=1` 隐式展开，改 `TEST ?= 0`（O-298）。
- 收益: 改 1 个 `.cpp` 只编 1 个；`make -j` 生效；头文件改动正确触发重编。
- 风险: 低 · P1
- 参考: [S37]

### O-285 缺 -Wall -Wextra 与 -Werror
- 目标: `src/file/Makefile:7-14`；`file.vcxproj:76,88,105,120`（`WarningLevel=Level3`）
- 层次: 构建 / 静态质量
- 现状: Makefile 无任何 `-W` 选项（`Makefile:7-14`）；MSVC 仅 `Level3`（`file.vcxproj:76`），`/W4`、`/permissive-` 未开；符号转换、未初始化、隐式窄化等问题不会暴露。
- 建议: Linux `-Wall -Wextra -Wpedantic -Wconversion`，MSVC `/W4 /permissive-`；新文件 `-Werror`，存量按目录白名单。
- 方案:
```make
WARN := -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wno-unused-parameter
CXXFLAGS += $(WARN)
# 存量清零前：CXXFLAGS += -Wno-error=conversion
```
  1. 先 `-Wall -Wextra` 统计告警并归档清单。
  2. 按文件加 `-Wno-*`，每处带 TODO 和期限。
  3. CI 对新文件强制 `-Werror`。
- 收益: 告警可量化归零；转换/未初始化 bug 前置拦截；两平台告警口径一致。
- 风险: 低 · P1
- 参考: [S37] 指南执行；[S38]

### O-286 Makefile 缺消毒器目标
- 目标: `src/file/Makefile:16-21`（仅 `all`/`clean`）
- 层次: 构建 / 动态分析
- 现状: Makefile 只有 `all`/`clean` 两个目标（`Makefile:16-21`），无消毒器配置；`Cfile` 的裸指针、`size_t(-1)` 哨兵、`swap` 的 `size==-1` 越界只能靠人工发现。
- 建议: 增加 `sanitize`（ASan+UBSan）与 `tsan` 目标，独立 `build/san/` 目录避免污染正常产物。
- 方案:
```make
SAN := -fsanitize=address,undefined -fno-omit-frame-pointer -g -O1
sanitize: CXXFLAGS += $(SAN)
sanitize: LDFLAGS  += $(SAN)
sanitize: $(TARGET_SAN)
	ASAN_OPTIONS=detect_leaks=1:halt_on_error=1 ./$(TARGET_SAN) --self-test
```
  1. 独立构建目录与二进制名。
  2. 固定 `ASAN_OPTIONS`/`UBSAN_OPTIONS`。
  3. CI 跑基础命令集（cat/cut/copy/compare/swap）。
- 收益: 内存/UB 缺陷自动暴露；回溯可归档比对。
- 风险: 低 · P2
- 参考: [S38] 动态分析

### O-287 双平台构建清单各自维护
- 目标: `src/file/Makefile:5`；`winIwant/file/file/file.vcxproj:134-467`
- 层次: 构建 / 跨平台
- 现状: Linux 靠 Makefile glob（`Makefile:5`），Windows 靠 vcxproj 显式列数百个 `.cpp`（`file.vcxproj:134-467`）；两份清单内容/顺序不同，各自维护。
- 建议: 引入 `CMakeLists.txt` 作为唯一构建描述，生成 Ninja/MSBuild；旧 Makefile 保留为薄包装。
- 方案:
```cmake
cmake_minimum_required(VERSION 3.20)
project(file CXX)
set(CMAKE_CXX_STANDARD 20)
add_executable(file ${IWANT_CORE_SOURCES} src/file/file.cpp src/file/fileAllot.cpp)
target_compile_options(file PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/W4> $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra>)
```
  1. 先只建 `file` 目标，不搬 300 个包。
  2. 源清单用 `file(GLOB_RECURSE … CONFIGURE_DEPENDS)` 过渡，后续显式列表。
  3. CI 双平台 `cmake --build`。
- 收益: 单一构建描述；IDE 开箱可用；Ninja 增量与并行。
- 风险: 中 · P2
- 参考: [S36]

### O-288 vcxproj 与 Makefile 源清单漂移
- 目标: `winIwant/file/file/file.vcxproj:227-228` 与 `src/file/Makefile:5`
- 层次: 构建 / 一致性
- 现状: vcxproj 显式列 `file.cpp`/`fileAllot.cpp` 等数百文件（`file.vcxproj:227-228`）；Makefile 用 glob 但子集不同（含 `../my_sql`、`../home`，`Makefile:5`），新增文件常只更新一侧。
- 建议: 源清单单一事实源（`build/sources-file.txt` 或 CMake 列表），两套构建从它生成；CI 校验差集为空。
- 方案:
  1. `build/sources-file.txt` 一行一个源文件。
  2. Makefile `$(shell sed …)`、CMake `file(STRINGS …)` 读取。
  3. CI 脚本抽 vcxproj 的 `<ClCompile Include>` 与清单做 diff，非空即失败。
- 收益: 双平台同源；新增文件不再漏编；PR 可检查。
- 风险: 低 · P2
- 参考: [S37]

### O-289 WINDOWS_OS/LINUX_OS 双定义风险
- 目标: `Cfile::merge` — `src/file/file.cpp:537-570`；`#ifdef WINDOWS_OS` — `src/object/object.cpp:1247,1265`；`file.vcxproj:74-101` vs `102-133`
- 层次: 跨平台 / 预处理
- 现状: 平台宏只由构建参数注入（`Makefile:9`、`file.vcxproj:108`）；同文件 `#if` 与 `#ifdef` 混用，两端同定义则 `merge` 双定义（`file.cpp:537-570`）；Win32 配置（`74-101`）无宏致其缺定义。
- 建议: 平台判定收口到 `platform.h`（由编译器内建宏派生），源码统一 `#if WINDOWS_OS` 一种形式，并加互斥断言；Win32 配置补宏或删除。
- 方案:
```cpp
// platform.h
#if defined(_WIN32)
#define WINDOWS_OS 1
#elif defined(__linux__)
#define LINUX_OS 1
#else
#error "unsupported platform"
#endif
#if WINDOWS_OS && LINUX_OS
#error "both platform macros defined"
#endif
```
  1. 新增 `platform.h`，全包只 include 它，构建参数不再手写平台宏。
  2. 两处 `#ifdef WINDOWS_OS`（`object.cpp:1247,1265`）改 `#if WINDOWS_OS`。
  3. 删除或修复 Win32 配置。
- 收益: 宏二义性归零；Win32 构建不再缺 `merge`；同文件只有一份定义。
- 风险: 低 · P1
- 参考: [S03]；[S01]

### O-290 头文件缺 Doxygen 契约注释
- 目标: `src/file/file.h:26-79`（51 个声明）；`file.cpp:639-820`
- 层次: 文档 / 注释
- 现状: 头文件只有零散行尾注释（`file.h:14`、`file.h:75`）；函数无 `@param/@return`，`deal_cmd`/`set_action_parameter`/`do_action` 契约只能读实现（`file.cpp:639-820`）。
- 建议: 公开接口补 Doxygen（`@brief/@param/@return/@retval/@warning`），私有实现按需；`Doxyfile` 纳入 CI。
- 方案:
```cpp
/**
 * @brief 执行一次命令行动作
 * @param argc 参数个数（argv[0]=程序名或上层命令词）
 * @param argv 参数数组（argv[1]=动作词，argv[2..]=参数）
 * @return 0 成功；1 动作失败；2 用法错误
 * @warning 改写内部状态，不可重入
 */
int deal_cmd(int argc, char *argv[]) override;
```
  1. 先补 6 个命令层函数。
  2. `Doxyfile` 只扫 `src/file/` 与 `file.h`。
  3. CI 检查新增公开函数是否带 `@brief`。
- 收益: API 文档自动生成；契约与实现分离；review 有据可查。
- 风险: 低 · P2
- 参考: [S37]

### O-291 缺 man page 与安装分发
- 目标: 构建产物 `file` — `src/file/Makefile:1`（`MK_TAG=file`）；入口 `main` — `src/file/file.cpp:828`
- 层次: 打包 / 分发
- 现状: 无 man page、无 `install`/`dist` 目标、无 `--version`（O-243）；仓库根 `file.exe` 是 2024-05-16 旧产物，与源码不同步；单文件分发无静态链接/裁剪说明。
- 建议: 从 HELP 宏生成 `file.1`；Makefile 加 `install`（`bin/`+`man/man1`）与 `dist`（strip+压缩）；`--version` 输出 git 描述。
- 方案:
  1. `help2man`/`pandoc` 从 `--help` 生成 `file.1`，与帮助同源。
  2. `install: $(TARGET) ; install -m755 … ; install -m644 file.1 …`。
  3. `dist`：`strip` + `gzip`，或说明静态链接命令。
- 收益: 系统安装友好；版本身份可追溯；文档与帮助不漂移。
- 风险: 低 · P2
- 参考: [S01] Utility 约定

### O-292 缺向后兼容与废弃通道
- 目标: `Cfile::deal_cmd` — `src/file/file.cpp:790`；`FileAtcion` — `src/file/file_action.h:30`
- 层次: 兼容性 / 版本
- 现状: 43 个命令词、6 组别名、`silent` 尾词均无版本标签；一旦按 O-248/O-250/O-256 改造，现有脚本与旧 `file.exe` 的用户会静默遇行为变更，且无 deprecated 提示通道。
- 建议: 三阶段策略：新增（旧行为不变）→ 警告（stderr 打 `deprecated:`）→ 移除（主版本）；版本号写进 `file.h`。
- 方案:
```cpp
#define FILE_API_VERSION 2      // 1: 顺序动作值 + silent 尾词
#if __cplusplus >= 201402L
#define FILE_DEPRECATED(msg) [[deprecated(msg)]]
#else
#define FILE_DEPRECATED(msg)
#endif
FILE_DEPRECATED("use --quiet") int legacy_silent();
```
  1. 旧命令词/别名留在表内并标 deprecated，命中时 stderr 提示。
  2. 退出码保持 0/1/2，不新增 >2。
  3. CHANGELOG + `--version` 显示 API 版本。
- 收益: 升级不破坏脚本；废弃路径可追踪；版本可协商。
- 风险: 中 · P1
- 参考: [S37] 兼容性

### O-293 日志分散且无级别
- 目标: `printf`/`std::cout` 分散点 — `src/file/file.cpp:135,247,253,259,318,332,416,429,461-463,507-509`
- 层次: 观测 / 日志
- 现状: 12 处直接 `printf`/`cout`，无级别/模块/时间戳；`silent` 是唯一开关；无成功/失败/跳过计数，排障只能靠逐条文本，也无法做结构化采集。
- 建议: 引入轻量 `Logger`（级别+模块+可选 JSON），动作结束输出计数摘要；默认只 warn/error。
- 方案:
```cpp
enum class Level { trace, debug, info, warn, error };
void log(Level l, std::string_view mod, std::string_view msg);
struct RunSummary { int ok = 0, failed = 0, skipped = 0; };
void report_summary(const RunSummary &s);   // stderr；--json 时并入结果
```
  1. 把 12 处替换为 `log(...)`。
  2. `-q` 抑制到 error，`-v` 开 info，`-vv` 开 debug（O-300）。
  3. 摘要含耗时/字节/计数。
- 收益: 级别可控；排障可关联；CI 输出干净。
- 风险: 低 · P2
- 参考: [S40] 可观测性

### O-294 动作表未接入 code 生成器
- 目标: 手写 `file_action.h`/`file_action.i` — `src/file/file_action.h:30-75`、`src/file/file_action.i:6-131`；生成器 `src/code/code_class.cpp`、`src/code/code_action.cpp`
- 层次: 工程化 / 代码生成
- 现状: 仓库已有 `code` 生成器（`src/code/code_class.cpp`、`code_action.cpp`，SKILL 建包第 9 步），但 file 的 43 动作仍手写 enum/表/HELP 三处，人工同步。
- 建议: 用单一 `actions.csv`（name/bit/class/min_argc/help/aliases）作为源，`code action file actions.csv` 生成四个产物；CI 校验生成物无 diff。
- 方案:
```bash
# actions.csv: name,bit,class,min_argc,help,aliases
code action file actions.csv        # 生成 file_action.h / .i / help 片段 / 单测桩
git diff --exit-code src/file/file_action.h src/file/file_action.i   # CI 校验
```
  1. 定义 schema 并迁移现有 43 行。
  2. 扩展 `code` 包新增 `action` 子命令。
  3. 生成物入库，CI 保证可重复生成。
- 收益: 三处同步变一处；BITn 位分配自动唯一；帮助与代码不漂移。
- 风险: 中 · P2
- 参考: [S37]

### O-295 无依赖注入与假文件系统
- 目标: `Cfile` 直调文件系统 — `src/file/file.cpp:44-631`；测试入口 — `file.cpp:826-833`
- 层次: 可测试性
- 现状: 无注入点：`f_read`/`cut`/`copy`/`compare` 直接 `fstream`/`fopen`（`file.cpp:116,258`）；测错误路径只能造真实文件/权限；`FILE_TEST` 的 `main`（`828`）只跑 `deal_cmd`，无任何断言。
- 建议: 构造注入 `IFileSystem*`（默认真实实现），测试注入 `FakeFileSystem`（内存 inode 表）；动作测试参数化。
- 方案:
```cpp
class FakeFileSystem : public IFileSystem {
public:
    std::map<std::string, std::string> files;
    Result<FileHandle> open(const std::string &p, OpenMode m) override;
    std::vector<std::string> removed, renamed;   // 供断言
};
Cfile cmd(&fake);   // 依赖注入（O-275）
```
  1. `Cfile` 增 `explicit Cfile(IFileSystem *fs = nullptr)`。
  2. 覆盖用例：缺参→2、未知动作→2、dry-run→无写、`rm` ENOENT→1。
  3. 用 gtest/Catch2 或仓库自研测试框架。
- 收益: 单测毫秒级、无磁盘副作用；错误路径全覆盖；回归自动化。
- 风险: 高 · P1
- 参考: [S37] 可测试性；[S38]

### O-296 全局对象与析构顺序未定
- 目标: `Object object_global` — `src/object/object.cpp:1254`；`extern` 声明 — `src/object/object.h:533`；`Object::Object` — `object.cpp:90-134`
- 层次: 运行时 / 生命周期
- 现状: 全局 `object_global` 在静态初始化期构造（`object.cpp:1254`），构造里 `register_all_signal`（`122`）注册 6 个信号处理器，`signal_handler` 反过来用它（`1257`）；析构顺序与栈上 `Cfile` 无协调。
- 建议: 全局对象改为 `main` 内显式构造的 `AppContext`；信号处理只做信号安全操作；禁止静态初始化期注册。
- 方案:
```cpp
struct AppContext { Object global; Cfile cmd; };
int main(int argc, char **argv) {
    AppContext app;                       // 显式生命周期
    if (init_platform() != 0) return 2;   // 信号注册移到这里
    int rc = app.cmd.deal_cmd(argc, argv);
    shutdown_platform();
    return rc;                            // 退出后无静态析构依赖
}
```
  1. 删除 `object_global` 的静态注册副作用，注册移到 `init_platform`。
  2. `signal_handler`（`object.cpp:1255-1275`）只置 `volatile sig_atomic_t` 标志，不访问对象。
  3. 全库 `g_` 全局对象审计，改为按需构造。
- 收益: 启动/退出顺序确定；信号处理异步安全；无析构期访问已销毁对象。
- 风险: 高 · P1
- 参考: [S38] 信号安全；[S37]

### O-297 五层框架缺 CI 自检
- 目标: `Cfile` 五层落点 — `src/file/file.h:11`、`src/file/fileAllot.h:6`、`src/file/file.cpp:790`、`src/file/file_action.i:69`
- 层次: 工程化 / 架构守卫
- 现状: 五层约定（`SKILL.md:19-25`）只写在文档：目录名=命名空间后缀=alias=MK_TAG、一包一命令对象、动作值 BITn、锚点+COUNT、`argv[2]` 主参数、`my_size` 均无自动校验。
- 建议: 写 `tools/check_package.py` 对 file 包做 8 条断言并接 CI，后续每包复用；违规输出文件名+行号。
- 方案:
```python
# tools/check_package.py src/file file
assert pkg_dir.name == tag == cls.alias                  # package/namespace 一致
assert only_one_deal_cmd(pkg_sources)                    # 一包一命令对象
assert action_values_are_bits(enum)                      # action 层 BITn
assert table_has_anchor_and_count(table)                 # 锚点 + COUNT
assert every_action_has_help(table)                      # 帮助齐全
assert "argv[2]" in param_parser and has_arg_checks(...) # command 层契约
assert no_platform_macro_duplication(sources)            # 跨平台宏
assert all_classes_have_my_size(pkg)                     # class 层约定
```
  1. 解析 `file_action.h`/`.i`/`file.h` 文本做断言。
  2. 输出 `file: OK` 或 `文件:行号: 违规`。
  3. CI 先 warning 模式，全绿后切 error。
- 收益: 五层规范可执行；回归被拦截；新包零成本接入。
- 风险: 低 · P2
- 参考: [S37]

### O-298 三套 TEST 宏语义不一致
- 目标: `FILE_TEST` — `src/file/file.cpp:822-833`；`-D$(main)_TEST` — `src/file/Makefile:9`；测试 `main` — `src/main/main.cpp:90`；`file.vcxproj:108`
- 层次: 构建 / 测试入口
- 现状: `file.cpp:822` 把 `FILE_TEST` 缺省为 0；`Makefile:9` 的 `-D$(main)_TEST=1` 在 `main` 未设时成 `_TEST=1`，打开 `main.cpp:90`；vcxproj 用 `FILE_TEST=1`，三处语义不同。
- 建议: 统一为 `FILE_TEST`（与文件名一致），Makefile 显式 `TEST ?= 0` 并传 `-DFILE_TEST=$(TEST)`；测试入口只在专用 target 编译。
- 方案:
```make
TEST ?= 0
CXXFLAGS += -DFILE_TEST=$(TEST)
test: CXXFLAGS += -DFILE_TEST=1
test: $(TARGET)
	./$(TARGET) --self-test
```
  1. 删除 `-D$(main)_TEST=1` 隐式展开。
  2. 每包 `--self-test` 入口替代独立 `main`。
  3. CI 双平台跑 `make test`。
- 收益: 测试开关单一来源；不误编译测试 main；跨平台一致。
- 风险: 低 · P2
- 参考: [S37]

### O-299 Cfile 未实现 my_size
- 目标: `Cfile` 类声明 — `src/file/file.h:11-80`；`Object::my_size` — `src/object/object.h:376`
- 层次: 类设计 / 对象契约
- 现状: 仓库约定每类提供 `my_size()`（`ai/kb/08-conventions.md:22`），`Object` 已声明该虚函数（`object.h:376`），但 `Cfile`/`CfileAllot` 未覆盖，上层内存统计失效。
- 建议: 给两个类补 `my_size`，并用 `static_assert` 给类规模设上限，防止无意膨胀。
- 方案:
```cpp
// file.h
size_t my_size() override { return sizeof(Cfile); }
// file.cpp
static_assert(sizeof(Cfile) <= 512, "Cfile grew: re-check my_size/lifetime contract");
```
  1. `Cfile`/`CfileAllot` 各补一个 `my_size`。
  2. 加 `static_assert` 上限。
  3. `check_package.py`（O-297）断言存在 `my_size`。
- 收益: 内存统计可用；类规模受控；约定可检查。
- 风险: 低 · P2
- 参考: [S37]

### O-300 缺 -v 级别递增
- 目标: `silent` 字段 — `src/object/object.h:180`；`deal_cmd` 步骤 3 — `src/file/file.cpp:806`
- 层次: CLI / 输出控制
- 现状: `silent` 是二值开关（`object.h:180`，仅 `file.cpp:806` 置 1），只能"全静/全响"；没有 `-v` 递增级别，排障时无法在不改代码的情况下看到调试信息。
- 建议: `-v/-vv/--verbose` 映射五级日志，`-q`/`silent` 等价最低级；默认 `warn`；帮助列出各等级内容。
- 方案:
```cpp
enum class LogLevel { error = 0, warn, info, debug, trace };
LogLevel level_from_flags(const Options &o) {
    if (o.quiet) return LogLevel::error;
    if (o.verbose >= 2) return LogLevel::trace;
    if (o.verbose == 1) return LogLevel::debug;
    return LogLevel::warn;
}
```
  1. `Options.verbose` 统计 `-v` 出现次数（O-250）。
  2. `silent` 保留映射到 `-q`。
  3. 帮助输出各等级示例。
- 收益: 排障可分级；默认输出干净；`-q`/`-v` 对称。
- 风险: 低 · P2
- 参考: [S01]
