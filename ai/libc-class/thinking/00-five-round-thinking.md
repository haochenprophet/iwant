# 五轮思考：函数名关联、运行时可调用性与思维库更新（libc-R11）

> 2026-01-02；任务：继续优化一轮 libc；提出并落地“除 class name 外，用 function name 关联 CLI / 解释器脚本，让外部脚本或 CLI 字串调用编译期运行时的内部 lib 或函数（类似 Python/PHP API）”；启动 5 轮思考，完善思维库，最后提交与推算。
> 实证：`doc/libc-class/08-function-name-runtime-api.md`、`src/libc/libc_function.*`、`src/libc/libc_runtime.cpp`、`ai/kb/50-function-name-runtime-api.md`；门禁：`ai/libc-class/validation/libc_check.py` 等。
> 哲学锚点：`doc/think.txt`（“I know anywhere, I can find anywhere, I arrive at any time any space”；“code tree: main/package/class/function/command/action”）。Object-R1 已让“对象可按 name/where/uuid 在时空定位”；R11 让“函数可按 function name 被 CLI/脚本在运行期定位并调用”。

## 思考轮 1：问题建模（class name vs function name）

**问题**：iwant 现有 CLI 的调用链是“class/命令对象 → action word → deal_cmd”：`tree count --file x`、`file read ...`。类名是入口，功能藏在类/动作表里。用户要的是：不用知道类名，直接按 **function name** 调用运行时内部函数，且 CLI 字符串、外部脚本都能调用；类似 Python 的 `math.sqrt(...)`/PHP `strlen(...)` 这种“运行时 API”。

**拆解**：
1. **谁可以被按名字调用？** 已有三类：
   - libc wrapper 392 方法 → 已有 `ClibcRegistry`（407 签名/287 可调用，按 function name 解析）与 `call`/解释器脚本；
   - Object `ex_func`（`Cmyfunc`，如 `runcmd`/`time`）→ 目前只能 `obj->execute("name")`，CLI/脚本不可见；
   - 类 Action 表（`file count` 等）→ 只能 class-name CLI/`dispatch_cmd`，不可按函数名调用。
2. **“外部脚本或 CLI 字串”需要什么？** 名字→可调用；参数类型/转换；返回/输出/errno；策略/安全；发现（列出函数）；从脚本/CLI 动态按字符串调用（函数名作为数据）。
3. **约束**：不改现有 class-name CLI 兼容；不能让脚本绕过安全策略；不能要求重写 7 个 wrapper 包；必须可增量注册 compiled runtime 函数；要可测试、可 ASan/debug。
4. **候选方向**：
   - A. 只扩展 `ClibcRegistry`（已有函数名调用）；不动 Object/类动作 → 满足一半，无法关联类功能。
   - B. 新建独立函数 VM/符号表 → 重复类型/格式/策略/解释器，割裂。
   - C. **在类型化 registry 之上加 Runtime Function Hub + Object Bridge + CLI 直呼 + 动态 `libc_call`**，把类/函数都登记为函数名 → 复用已有 coercion/policy/CLI/解释器（选 C）。
   - D. 通用反射/`dlopen` 插件 ABI → 强但超范围，留 R12 推算。
5. **决策**：C；先“libc 函数名 + 编译期注册函数 + Object ex_func/action 桥 + CLI 直呼 + 脚本 + 动态按名调用”，不做动态库加载。

## 思考轮 2：架构推演（为什么是 Hub + Registry，而不是第二个注册表）

**关键洞察**：`ClibcRegistry` 已具备“函数名→重载→类型转换→errno→handle→flags→describe/list”的全套语义。若另建一套 registry，CLI/解释器/策略都要写两遍；正确做法是 **Hub 作为注册与适配门面，最终把签名落入同一个 ClibcRegistry**：
- `ClibcFunctionHub`：拥有运行时条目（字符串/参数数组稳定存放）、全局单例、`import/attach`、适配器（`ClibcRuntimeAdapter`）、`add/add_raw/bind_object/list`；
- `Clibc` 构造时 `import(global()) + attach(&registry)`；此后 `call/describe/resolve/list/exec` 自动看到运行时函数；
- `ClibcContext` 增加 `registry` 与 `user`：`registry` 供 `libc_call` 动态再分派；`user` 指向签名适配器（Object 的 ex_func/action 需要 per-signature 上下文）；
- CLI：新增 `functions`；`deal_cmd` 先查 action 词，未命中再查 registry 中函数名 → 直呼（`libc abs --int -7`、`libc libc_add --int 2 --int 3`）；action 优先避免破坏现有命令；
- 脚本：解释器本来就调用 `registry.find`，attach 后自动可调；`libc_call("name", ...)` 使函数名成为运行时数据；`libc_functions()` 反射；
- Object 桥：`bind_object(obj, prefix)` 把 ex_func 与 action 表登记为 `prefix+name` 函数；函数旗标默认 `io|unsafe`，策略默认拒绝，显式 `--allow-unsafe` 才放开；action 调用走 `set_action_parameter`+`do_action`；
- 性能：给 `ClibcRegistry` 加 alias 哈希索引，给 `ClibcHandles` 改二分查找（句柄单调有序），直呼与 `functions` 全受益。

**被否决的方案**：
- 让 CLI 直接 `argv` 反射成任意 C++ 调用（签名/类型/ABI 不可控）；
- 在解释器里维护第二张函数表（重复、策略不一致）；
- 把 Object action 硬编码成 libc 别名（污染 407 目录、语义错位）；
- 全局 hub 直接 attach 多个 Clibc（一个 hub 只能挂一个 registry；改为 import 副本 + attach 本 registry，保证多 CLI 实例互不污染）。

## 思考轮 3：安全、边界与不变量

1. **名字冲突**：libc 名先占；hub attached 时 `add` 拒绝与 registry 已有名冲突；全局 hub 先注册、attach 时冲突则 inactive（libc 优先）；`bind_object` 默认前缀规避冲突；脚本里同名函数由策略/绑定顺序决定（文档写明）。
2. **策略不绕过**：`bind_object` 默认 `libc_flag_io|libc_flag_unsafe`；脚本默认策略拒绝 unsafe；动态 `libc_call` 只允许无 danger flags 的内层函数（deny `fs-read/fs-write/process/env/unsafe`），并且递归深度 ≤16；`fopen` 等仍受 flags/写模式规则约束；CLI 直呼与 `call` 一样不走脚本策略（可信命令行），文档明示。
3. **参数/返回**：运行时函数复用 `LibcParam`/`LibcValue` 类型与 coercion；`libc_call` 返回动态值，签名 ret 记为 void 但 `result.value` 保留真实类型（文档说明）；ex_func 桥接受 0/1 个参数（字符串/bytes→C 字符串）；action 桥把参数转成 argv 文本，accept 0+。
4. **Object action 合同**：`argv[0]=class/alias`，`argv[1]=action word`，`argv[2..]=参数`；保存/恢复 `action`、`main_return_value`；返回值由 `do_action` 返回（或 `set_main_ret`）；动作的 C++ stdout 不被捕获（只返回 int），这是现 action 协议的限制。
5. **生命周期/初始化**：全局 hub 用 Meyers singleton 防静态初始化顺序；`Clibc` 在运行期 import 全局；绑定 adapter 由 shared_ptr 终身持有；若模块在 Clibc 构造后才注册全局函数，该 Clibc 不会自动看到（重新 import 或新 Clibc 可见）——文档限制。
6. **性能不变量**：registry index 必须在 `add` 时增量维护；handle 二分查找依赖“id 单调递增、entries 按 id 有序、erase 保序”的不变量；随机/ASan 测试验证。
7. **向后兼容**：`LibcSignature` 末尾新增 `user`（旧聚合初始化补 `nullptr`）；`LibcContext` 新增字段；registry 接口不变；CLI 原有命令/退出码不变（未知命令仍 2，未知函数直呼也 2；`call` 错误仍 1）。

## 思考轮 4：实现、测量与失败复盘

- 实现：`libc_function.h/.cpp`（hub/adapters/global）、`libc_runtime.cpp`（6 builtins + macros）、`Clibc` 集成、CLI `functions`/直呼、Object stub 扩展、registry 索引、handle 二分、bench 扩展。
- 测试：libc_suite R11 段（builtins、`libc_call`、递归/危险拒绝、解释器、bind_object、add_raw、碰撞、索引）；CLI smoke 增补（functions/直呼/动态/脚本）；fuzz_check 增补；bench；ASan/debug。
- 失败与修正（如实记录）：
  * `libc_function.cpp` 首次编译遇到 stub Object 缺 `MyFunc/Cmyfunc/ex_func/action_table` → 扩展 `ai/cstdio-class/validation/stub/object/object.h` 与 `stub_impl.cpp`（镜像真实语义），保持 libc 门禁可编译真实 hub；
  * `add_raw` 初版传 `LibcThunk=nullptr` 且错误复用 RawAdapter → 改为 ExFuncAdapter + `ex_func_thunk`；
  * `libc_suite` 旧手工 `LibcSignature` 初始化缺 `user` 字段警告 → 补 `nullptr`；
  * `t_raw_len` 测试误传两参数被 ex_func 适配器拒绝 → 改为单参数测试；
  * 若后续 bench 显示索引无提升，则保留索引（最坏退化仍 O(1) 均摊）并在文档如实写数字。
- 测量（见 `PROGRESS.md` / `08`）：`bench --iters 5000`：find 从 R8 ~263k 提升到 **13,496,078 ops/s（~51×）**；invoke 266k → **3,254,115（~12×）**；handle 二分 lookup **44,089,767 ops/s**（256 活跃句柄，之前 O(n) 未测）；format 396k / scan 413k / interp 107k 同量级；checksum 14,985,000（5000×2997）。suite 382/0、format/scan 54/0、fuzz 3700/0、CLI 61/0、CLI fuzz 287/0、bench PASS；ASan/debug 另行记录。

## 思考轮 5：复盘、思维库沉淀与推算

**学到什么**：
1. 让“已有函数名调用”与“任意编译期函数”复用一个 registry，比新造一套 VM 更省、更一致；新能力应当是旧契约的扩展，而非平行体系。
2. 函数名关联的核心不是“再写一个 dispatch”，而是 **函数名→签名→转换→策略→调用→反射** 的闭环；LibcValue/Flags/Policy/Format 这套底座让 R11 只需约 1k 行就接上 CLI/脚本/Object。
3. 安全默认必须可解释：类动作/ex_func 默认 unsafe；动态调用拒绝危险内层；递归/深度/预算沿用 128/16；CLI 直呼与脚本策略分层清晰。
4. Object 桥把“class name 调 class 功能”与“function name 调 class 功能”统一：同一个 action 表既可 `tree count`（class 入口）也可 `tree_count(...)`（function 入口，前缀可配）；`ex_func` 亦可按名调用。
5. 性能优化应服务新路径：alias 索引 + 句柄二分都是不改变语义的局部优化，能用 bench 直接验证。

**思维库更新**（“完善你的思维库”）：
- 新增 `doc/libc-class/08-function-name-runtime-api.md`（设计/API/安全/推算）、`ai/kb/50-function-name-runtime-api.md`、本五轮思考文件；更新 `ai/kb/48`、`doc/libc-class/01/02/03/05/06/07/README`、`AGENTS`/`ai/kb/README`、`PROGRESS`、`libc_coverage`。
- 在思维模型上补一条“可调用性分层”：
  ```
  对象层：name / where / uuid / id → locate
  组合层：add / family / relation / ex_func / action
  调用层：class name (command) → action word
          function name (runtime/libc/ex_func/action bridge) → typed call
          动态 name 数据 (libc_call) → 二次分派
  反射层：functions / list / describe / resolve / where_text
  ```
  对应 `doc/think.txt` 的 code tree：main/package/class/function/command/action 现在都能被“名字”触达。

**推算（量级与路线）**：
- 已实现面：libc 407 签名 + 6 builtins + 任意 `bind_object`（ex_func+action）→ 可从 CLI 直呼/`call`/脚本/`libc_call`/`functions` 访问。
- 性能推算（待实测填充）：alias 索引后 find 预计从 ~26 万 ops/s 提升到 1M 级；invoke 随 find 提升；handle 256 句柄 lookup 预计从线性 ~? 提升到二分；详见实测。
- 采用成本估算：
  * 其他包暴露函数：`bind_object(&g_x, "x_")` 一行即可（0.5–1 人日/包评审+测试）；推荐先给 file/path/tree/code 等动作表稳定包启用；
  * 新编译期函数：`LIBC_REGISTER_FUNCTION(...)` 或 `add(...)` 5–10 行；
  * 外部脚本接入：CLI 子进程/`exec --file` 已可用（0 改动）；R12 可加长驻 JSON-RPC/stdio 服务（约 200–400 行）与 `dlopen` 插件注册（需 ABI/版本策略，约 1–2 周，风险中高）。
- 风险/收益：收益是 Python/PHP 式运行时 API 与脚本自动化；主要风险是策略绕过（已用 flags + 动态拒绝 + 默认 unsafe 控制）、全局注册顺序、action stdout 捕获限制；均已在文档/测试中显式化。
- 后续 R12 候选（按 ROI）：① CLI/脚本长驻服务（JSON-RPC，复用 hub）② 更多包绑定示例与 `functions --json` schema 稳定 ③ `libc_call` 白名单/策略粒度 ④ 动态库插件 ABI ⑤ 函数名索引/缓存与并发注册锁 ⑥ Windows 实机。
