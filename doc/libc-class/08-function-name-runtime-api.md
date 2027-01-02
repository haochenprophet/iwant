# 08 函数名关联与运行时 API（libc-R11）

> 主题：除“class name → CLI”外，增加“**function name → 运行时调用**”：编译期注册的 C/C++ 函数、libc 方法、Object `ex_func`、类 Action 都可按函数名从 CLI 直呼、从解释器脚本调用、从 JSON/反射发现，并可用 **动态函数名** 二次分派；外部脚本或 CLI 字串即可调用运行时内部 lib 或函数，形成 Python/PHP 式运行时 API。
> 实现：`src/libc/libc_function.h/.cpp`、`src/libc/libc_runtime.cpp`、`src/libc/libc_cli.cpp`、`src/libc/libc_registry.*`、`src/libc/libc_handles.cpp`、`src/object` 桥；测试：`ai/libc-class/validation/`；思考过程：[`ai/libc-class/thinking/00-five-round-thinking.md`](../../ai/libc-class/thinking/00-five-round-thinking.md)；KB：[`ai/kb/50-function-name-runtime-api.md`](../../ai/kb/50-function-name-runtime-api.md)。
> 哲学锚点：`doc/think.txt` — “code tree: main/package/class/function/command/action”；Object-R1 让对象按 name/where/uuid 定位，R11 让函数按 function name 在运行期被定位、调用与反射。

## 1. 从 class name 到 function name

现有 CLI 调用链：

```
command (argv[1]) ──► class/命令对象（isMe / dispatch_cmd）──► action word ──► deal_cmd ──► do_action
```

这只允许“知道类名/命令词”的调用。用户要的是：

```
CLI 字符串 / 外部脚本 ──► function name ──► 类型化签名 ──► 运行时函数
                              ├─ libc wrapper（407 签名，已有）
                              ├─ 编译期注册函数（LIBC_REGISTER_FUNCTION）
                              ├─ Object ex_func（Cmyfunc）
                              └─ 类 Action（action_table）
```

三种入口并存、互不破坏：
1. **类名入口**（保留）：`tree count --file x`、`file read ...`；
2. **函数名入口**（新增）：`libc abs --int -7`、`libc libc_add --int 2 --int 3`、脚本 `print libc_call("libc_add", 2, 3);`；
3. **反射/发现**：`libc functions [--json]`、`libc list [runtime]`、`libc describe <fn>`、`libc resolve <fn> ...`、`libc exec` 脚本内 `libc_functions()`。

## 2. 架构

```
                     ┌──────────────────────────────┐
  编译期函数 ──宏──► │ ClibcFunctionHub::global()    │
  Object 桥 ───────► │  Entry: alias/sig/params/    │
  显式 add ────────► │  adapter(user)/active         │
                     └──────────────┬───────────────┘
                                    │ import/attach
                                    ▼
   libc 407 签名 ──► ClibcRegistry（alias 哈希索引 + 类型 coercion + invoke）◄── Clibc::functions()
                                    │
          ┌─────────────────────────┼──────────────────────────┐
          ▼                         ▼                          ▼
   CLI action 表            直接函数名 fallback             ClibcInterpreter
   (原有命令)               libc <fn> [typed args]          脚本 fn(args) / libc_call
```

- **一个 registry，不是两套**：hub 最终把签名落入 `ClibcRegistry`，复用 coercion、重载评分、flags/策略、errno/handles、`describe/list`；解释器无需改解析器即可调用运行时函数。
- **Hub 是注册/适配门面**：持有稳定字符串/参数数组（`std::list<Entry>`）、适配器 `shared_ptr`、全局单例、`import/attach`、`bind_object`。
- **`LibcContext` 扩展**（`libc_registry.h`）：`registry` 供 `libc_call` 动态再分派；`user` 指向签名适配器（ex_func/action 的 per-function 上下文）。
- **`LibcSignature` 末尾新增 `user`**：旧聚合初始化补 `nullptr`（生成器与 native 已更新）。

## 3. API 参考

### 3.1 `ClibcFunctionHub`（`src/libc/libc_function.h`）

| API | 说明 |
| --- | --- |
| `attach(ClibcRegistry*)` | 把本 hub 条目注册进 registry；与已有名字冲突的条目跳过（libc 优先） |
| `add(name, argc, params, ret, thunk, flags=0, summary="", variadic=false, package="runtime", category="runtime", header="libc-runtime.h", user=nullptr, adapter=nullptr)` | 注册编译期函数（`int thunk(const vector<LibcValue>&, LibcResult&, LibcContext*)`） |
| `add(name, vector<LibcParam>, ...)` | 同上，vector 形式 |
| `add_raw(name, int(*fn)(void*), summary="", flags=io\|unsafe)` | 绑定 `MyFunc` 风格裸函数：0/1 参数，字符串→C 字符串，0 参数传 `nullptr` |
| `bind_object(Object*, prefix="", flags=io\|unsafe, bind_actions=true, bind_ex_func=true)` | 把对象 `ex_func` 与 action 表登记为函数；默认前缀 `<alias>_`；返回绑定数/-1 |
| `import(other)` | 复制另一 hub 条目（通常 `global()`）|
| `has(name)` / `size()` / `all()` / `list(reg, json)` | 发现与反射（`functions` 命令的数据源） |
| `global()` | 进程级注册目标；宏 `LIBC_REGISTER_FUNCTION` / `LIBC_REGISTER_VARIADIC_FUNCTION` 写入它 |
| `Clibc::functions()` | 每个 CLI/`Clibc` 实例的 hub；构造时 `import(global()) + attach(&registry)` |

注册宏：

```cpp
static const LibcParam p_add[] = {
    { libc_int, libc_arg_in, "a" }, { libc_int, libc_arg_in, "b" }
};
static int my_add(const std::vector<LibcValue> &args, LibcResult &r, LibcContext *) {
    r.value = LibcValue::makeInt(args[0].asInt() + args[1].asInt());
    r.err_captured = true;
    r.status = 0;
    return 0;
}
LIBC_REGISTER_FUNCTION(my_add, 2, p_add, libc_int, my_add, libc_flag_pure, "add two ints");
```

### 3.2 内置运行时函数（`src/libc/libc_runtime.cpp`，6 个）

| 函数 | 签名 | 语义 |
| --- | --- | --- |
| `libc_version()` | `-> string` | 返回 `"libc-r11"` |
| `libc_echo(s)` | `(string) -> string` | 原样返回字符串 |
| `libc_add(a, b)` | `(int, int) -> int` | 带溢出检查（`ERANGE`）的加法 |
| `libc_upper(s)` | `(string) -> string` | ASCII 转大写 |
| `libc_functions()` | `-> string` | 运行时函数目录 JSON（`list runtime`） |
| `libc_call(name, ...)` | `(string, variadic) -> dynamic` | 按函数名动态调用；仅允许无危险 flags 的库函数；递归 ≤16 |

### 3.3 CLI

```bash
libc functions [--json]                 # 列出运行时函数（6 builtins + 已绑定）
libc list runtime --json                # 与注册表统一目录（runtime 包）
libc describe libc_add                  # 签名/摘要/可调用性
libc resolve libc_add --int 1 --int 2   # 解析到具体签名
libc libc_add --int 2 --int 3           # 直接函数名（= call libc_add）
libc abs --int -7                       # libc 名直呼
libc strlen --str hello                 # 5
libc libc_call --str libc_add --int 2 --int 3   # 动态调用 → 5
libc exec --script 'print libc_add(2, 3);'      # 5
libc exec --script 'print libc_call("strlen", "hello");'  # 5
```

规则：action 词优先于函数名（保留 `help/list/call/...`）；未知词若不在函数表则仍 `unknown libc command or function` 返回 2；`call` 错误返回 1；直接函数名与 `call` 使用相同的 typed args/JSON 选项。

### 3.4 解释器脚本

运行期函数与 libc 函数在脚本里完全同构：`fn(args)`；`libc_call("fn", args...)` 支持名字作为数据；`libc_functions()` 返回 JSON 字符串。示例：

```
print libc_add(2, 3);
print libc_upper("abc");
print libc_call("libc_add", 2, 3);
print libc_call("strlen", "hello");
```

策略：脚本中的函数调用仍经 `ClibcPolicy`；`libc_call` 内层再检查危险 flags（`fs-read/fs-write/process/env/unsafe`）并拒绝（`EPERM`）；`bind_object` 默认 `io|unsafe`，脚本需 `--allow-unsafe`。

### 3.5 Object 桥：class name 与 function name 双入口

```cpp
class Cfoo : public Object { /* action_table: count/read; ex_func: "runcmd" ... */ };
Cfoo foo;
Clibc cli;
int n = cli.functions().bind_object(&foo, "foo_"); // foo_count, foo_read, foo_runcmd...
```

- 默认前缀 `<alias>_`（alias 为空用 name）；也可传 `"foo."` 等（点号名 CLI 可用，脚本标识符建议 `foo_`）。
- ex_func：0/1 参数（字符串/bytes→C 字符串），返回 int；不修改原 `Cmyfunc::priority`（直接调用 `p_func`）。
- action：`argv = [class/alias, action word, args...]`，调用 `set_action_parameter` + `do_action`；保存/恢复 `action` 与 `main_return_value`；返回 `do_action` 的 int。动作自身写 stdout 不被捕获（只返回值），这是 action 协议限制。
- 相同的 action 表仍可按 class name 调用（`tree count ...`），现在也可按函数名（`tree_count(...)`），实现“class name 与 function name 关联同一功能”。

## 4. 安全与边界

| 风险 | 措施 |
| --- | --- |
| 脚本通过 `libc_call` 绕过策略 | 内层函数 flags 含 `fs-read/fs-write/process/env/unsafe` 一律 `EPERM`；外层仍受策略 |
| 无限递归动态调用 | 嵌套 `libc_call` 深度上限 16（`EOVERFLOW`） |
| 绑定的类动作/ex_func 危险 | 默认 `io|unsafe`；脚本默认拒绝，需 `--allow-unsafe` 或显式传低 flags（可信场景） |
| 名字冲突/覆盖 | attached 时 `add` 拒绝已存在名；全局冲突在 attach 时跳过（libc 优先）；`bind_object` 默认前缀 |
| 签名错误/参数越界 | 复用 registry coercion；ex_func 最多 1 参数；`libc_add` 溢出检查 |
| 静态初始化顺序 | `global()` Meyers singleton；`Clibc` 构造时 import；构造后才注册的全局函数需重新 import（限制） |
| CLI 直呼策略 | 与 `call` 一致：可信命令行不走脚本策略；`exec` 脚本走策略 |

## 5. 性能优化（同轮）

1. **`ClibcRegistry` alias 哈希索引**：`find`/`find_all` 从 O(n) 线性扫描（407 签名）改为 O(1) 桶 + 候选评分；保留 add 顺序（tie-break 不变）。
2. **`ClibcHandles` 二分查找**：条目按单调 id 有序（append/erase 保序），`find_entry` 从 O(n) 改 O(log n)。
3. **bench 扩展**：`handle_lookup_ops_per_sec`（256 活跃句柄查中间项）；`bench` checksum 2996→2997。

实测（同一容器，`--iters 5000`；详见 `ai/libc-class/PROGRESS.md` 与门禁日志）：

| 指标 | R8 基线 | R11 实测 | 变化 |
| --- | ---: | ---: | --- |
| registry_find_ops_per_sec | ~263k | **13,496,078** | ~51×（407 线性扫描 → alias 哈希桶） |
| registry_invoke_ops_per_sec | ~266k | **3,254,115** | ~12× |
| handle_lookup_ops_per_sec | 未测（O(n)） | **44,089,766** | 新增（256 活跃句柄，二分 O(log n)） |
| format_ops_per_sec | ~412k | 396,023 | 同量级（噪声） |
| scan_ops_per_sec | ~351k | 412,824 | 同量级/噪声 |
| interp_ops_per_sec | ~49k | 106,767 | 同量级/噪声 |
| checksum | 14,980,000 | 14,985,000 | iters×2996 → iters×2997（+handle 项） |

## 6. 验证

- `libc_suite`：**382/0**（R10 334 + R11 48 断言）：builtins、注册表计数（413/293）、`libc_call`（运行时/libc/危险/未知/递归深度）、解释器、`bind_object`（ex_func/action/碰撞/策略）、`add_raw`、索引。
- CLI smoke：**LIBC_CLI 61/0**（R8 45 + R11 16）：`functions`/直呼/`libc_call`/脚本/`describe`/`resolve`/`list runtime`；fuzz CLI：**LIBC_FUZZ_CLI 287/0**（R8 272 + R11 15）：直呼/动态随机/危险拒绝/未知；bench 新项。
- 门禁：`python3 ai/libc-class/validation/libc_check.py`（normal：suite 382/format 54/CLI 61/fuzzCLI 287/bench PASS；`--asan`：suite 382/format 54/fuzz 3700；`--debug`：suite 382/format 54/fuzz 3700）、`python3 ai/object-expression/validation/check.py`（`EXPR 25/0` PASS）；共享回归见 `PROGRESS.md`。

## 7. 限制与推算

**限制**：
- 运行时注册表是进程内的；没有动态库加载/卸载（`dlopen`/ABI 版本策略留给 R12 推算）。
- 全局 hub 的注册必须发生在 `Clibc` 构造前（或显式 `import`）；静态库链接时按需保留注册 TU。
- 函数签名模型是 libc 的 `LibcType`（void/int/uint/real/bool/string/bytes/handle），没有 struct/回调/任意 C++ 类型；`libc_call` 动态返回 `LibcValue`，签名 ret 记为 `void`。
- ex_func 桥最多 0/1 字符串参数；action 桥把参数转成 argv 文本、只返回 int、不捕获动作 stdout；默认 unsafe。
- 同名函数仅注册一次（先到先得；libc 优先）；无重载合并（libc 重载仍可用，runtime 名唯一）。
- `func` 列表/`libc_functions()` 只列 package=`runtime` 的条目；绑定函数计入其中。

**推算（ROI/成本）**：
- 复用 registry 的收益：R11 新增约 1.1k 行（hub 0.5k + runtime 0.2k + CLI/tests/docs 0.4k）即获得 CLI/脚本/直呼/动态/反射/Object 桥五条入口；若独立 VM 预计 3–5 倍代码且策略/类型双份。
- 接入其他包：`bind_object(&g_pkg, "pkg_")` 一行 + 每个 action 一次测试；建议下一轮先接 `file`/`path`/`tree` 三个稳定动作表（预计 0.5–1 人日/包，含策略/文档）。
- 外部集成：CLI 子进程/`exec --file` 已可 0 改动接入；R12 若做长驻 JSON-RPC/stdio 服务，预计 200–400 行复用 hub/registry/CLI，收益是外部 Python/PHP/Node 脚本持续调用运行时函数而无需每次起进程。
- 风险：动态加载 ABI、并发注册锁、action stdout 捕获是下一阶段主要不确定性；建议先做“并发注册锁 + 常驻服务”，后评估 `dlopen`。
