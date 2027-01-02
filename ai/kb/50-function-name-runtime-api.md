# 50 函数名关联与运行时 API（libc-R11）

> 2026-01-02，libc-R11：除 class name 外，任意编译期函数/libc/Object 动作可按 **function name** 从 CLI 与解释器脚本调用；实现 `src/libc/libc_function.h/.cpp`、`libc_runtime.cpp`、CLI/`Clibc`/registry/handles 增强；文档 `doc/libc-class/08-function-name-runtime-api.md`；五轮思考 `ai/libc-class/thinking/00-five-round-thinking.md`；门禁 `ai/libc-class/validation/libc_check.py`（suite 382/0）。
> 哲学：`doc/think.txt` “code tree main/package/class/function/command/action”；Object-R1 定位对象（name/where/uuid），R11 定位并调用函数（function name）。

## 1. 架构（一句话）

`ClibcFunctionHub`（全局注册/适配/反射）→ `import/attach` → 同一个 `ClibcRegistry`（alias 哈希索引 + 类型 coercion + 重载 + flags/策略 + invoke）→ CLI（`functions`、直接函数名、`call`、`exec`）与解释器脚本；`LibcContext.registry` 支持 `libc_call` 动态按名调用，`LibcContext.user` 支持 Object ex_func/action 适配器；`bind_object` 把类动作和 ex_func 暴露为函数名，实现 class-name/function-name 双入口。

## 2. 关键 API

- `ClibcFunctionHub::global()` + `LIBC_REGISTER_FUNCTION(name, argc, params, ret, thunk, flags, summary)` / `LIBC_REGISTER_VARIADIC_FUNCTION(...)`；
- `hub.add(...)`、`add_raw(name, int(*)(void*), ...)`、`bind_object(Object*, prefix="", flags=io|unsafe, ...)`、`import(src)`、`attach(registry)`、`list(reg,json)`、`has/size/all`；
- `Clibc::functions()`；`Clibc` 构造时 `import(global())+attach(&registry)`；
- CLI：`functions [--json]`；`libc <function> [typed args]` 直呼（action 优先）；`call`/`describe`/`resolve`/`list runtime` 自动覆盖运行时函数；
- 脚本：`fn(args)` 与 libc 同构；`libc_call("name", ...)` 动态；`libc_functions()` 反射；
- 内置 6 个：`libc_version/libc_echo/libc_add/libc_upper/libc_functions/libc_call`。

## 3. 安全

- 绑定函数/动作默认 `libc_flag_io|libc_flag_unsafe`（脚本需 `--allow-unsafe`）；
- `libc_call` 内层危险 flags（fs-read/fs-write/process/env/unsafe）→ `EPERM`；递归 ≤16（`EOVERFLOW`）；
- 名字冲突：attached 时 `add` 拒绝已存在名；全局冲突 attach 跳过（libc 优先）；绑定默认前缀 `<alias>_`；
- CLI 直呼/`call` 为可信命令行（不套脚本策略）；`exec` 脚本走策略；`libc_call` 只从脚本/CLI 调用时受内层 flags 限制。

## 4. 性能优化

- `ClibcRegistry` alias 哈希索引：find/find_all 从 407 线性扫描 → 桶 + 候选；保持添加顺序。
- `ClibcHandles` 二分查找（id 单调、entries 有序、erase 保序）。
- bench 增 `handle_lookup_ops_per_sec`；checksum 2997。

## 5. 验证与限制

- suite 382/0；CLI smoke/fuzz/bench；ASan/debug；object-expression；详见 `doc/libc-class/04/08`、`PROGRESS.md`。
- 限制：进程内注册（无 dlopen）、静态初始化顺序（构造后注册需重新 import）、`LibcType` 无 struct/回调/任意 C++ 类型、ex_func 0/1 字符串参数、action argv 文本/不捕获 stdout、runtime 名唯一不重载、Windows 未实机。
- 推算：复用 registry 使 R11 仅 ~1.1k 行获得五入口；其他包 `bind_object` 一行接入（0.5–1 人日/包）；R12 常驻 JSON-RPC/stdio 服务 200–400 行，dlopen 插件 ABI 1–2 周且风险中高。
