# 02 超级 libc API 参考（R2）

> 源文件：`src/libc/libc_registry.h`、`libc_handles.h`、`libc_bindings.h`、`libc.cpp`、`libc_native.cpp`；共享层 `src/object/object_expr.h/.cpp`。
> 状态：R2 实装（值/签名/注册表/句柄/表达式）；R3+ 增补生成绑定、格式/扫描、解释器与 CLI；本文随轮次更新。

## 1. `LibcValue`（`src/libc/libc_registry.h`）

标签值：`libc_void/int/uint/real/bool/string/bytes/handle`；字段 `type,i,u,r,s,b` 保持 R1 布局并追加 bool/handle 语义（旧 `makeInt/makeUInt/makeReal/makeString/makeBytes` 不变）。

| API | 语义 |
| --- | --- |
| `makeInt/makeUInt/makeReal/makeBool/makeString/makeBytes/makeHandle` | 构造标签值；`makeHandle(id)` 的 id 来自 `ClibcHandles`，0 表示空句柄 |
| `isNull/isIntegral/isNumber/isStringLike` | 类型谓词；`isNull` 对 void、空串/空字节、0 数值、句柄 0 为 true |
| `asInt/asUInt/asReal/asString/asBytes/asBool` | 安全读取/转换（字符串与 bytes 互转；数值提升） |
| `typeName()/describe()` | 类型名与人类可读描述（字符串转义、bytes 十六进制摘要） |

约定：
- `real` 内部为 `long double`；`float/double` 返回值统一存 `libc_real`。
- `string` 表示 C 字符串（NUL 结尾语义），`bytes` 表示带长度缓冲区；两者在参数解析时可互转（评分 1）。
- `handle` 只暴露整数 id，不暴露指针；资源生命周期由 `ClibcHandles` 管理。

## 2. `LibcSignature` / `LibcParam` / `LibcFlag`

```cpp
struct LibcParam { LibcType type; LibcArgMode mode; const char *name; };
struct LibcSignature {
    const char *alias;     // C 名（如 "strlen"、math 变体 "acosf"）
    const char *header;    // 声明头（"string.h"）
    const char *package;   // wrapper 包（"string"）
    const char *category;  // 语义类别（string/memory/stdio/stdlib/ctype/time/wchar/math/process）
    const char *summary;   // 说明
    unsigned int flags;    // LibcFlag 位掩码
    LibcType ret_type;
    int argc;              // 固定参数个数；变参为最小必需参数数
    bool variadic;
    const LibcParam *params;
    LibcThunk thunk;       // 可空：仅描述的 catalog 条目
};
typedef int (*LibcThunk)(const std::vector<LibcValue> &, LibcResult &, LibcContext *);
```

`LibcFlag`（安全策略与自省）：`pure/memory/stdio/fs_read/fs_write/process/env/time/locale/stateful/unsafe/variadic/out/resource/wide/deprecated/nondeterministic/io`。

`LibcResult`：`status`（0 成功；-1 未知/参数/类型错误；-3 预留给策略拒绝；-4 预留资源错误）、`err`（调用后 `errno`）、`value`、`output`（stdout/格式化输出）、`outputs`（出参值，顺序同签名）。

`LibcContext`：`handles`（每次 invoke 指向注册表句柄表）、`max_output`（输出配额）；未来策略/预算在此扩展。

## 3. `ClibcHandles`（`src/libc/libc_handles.h`）

| API | 语义 |
| --- | --- |
| `add_file(FILE*, name, owned)` | 注册流；返回单调递增句柄 id；空指针返回 0；不拥有外部流时 `owned=false` |
| `add_memory(void*, size, owned, name)` | 注册内存块（外部/自有） |
| `allocate_memory(size)` | `malloc` + 注册；失败返回 0 并设 errno |
| `lookup(id, kind, size*)` | 按类型查指针/大小；无效返回 nullptr |
| `valid/kind_of/size_of` | 校验与元数据 |
| `close(id, err*)` | 关闭并移除；file→`fclose`，memory→`free`（仅 owned）；失败返回 -1 且 `err` 为 errno；无效句柄 EBADF |
| `release_all()` | 关闭所有句柄（析构自动调用）；返回成功关闭数 |
| `describe(json)` | 句柄表文本/JSON 自省 |

约束：id 单调递增不复用（防止悬空句柄误用新资源）；`Clibc`/`ClibcRegistry` 析构自动清理；测试验证内存/文件/外部/重复关闭/释放计数。

## 4. `ClibcRegistry`（`src/libc/libc_registry.h/.cpp`）

| API | 语义 |
| --- | --- |
| `add(sig)` | 追加签名；相同 alias 多签名构成重载 |
| `find(alias, args, header=null, package=null)` | 按参数类型评分选最佳绑定签名；tie 取先注册；未绑定（thunk==null）永不返回 |
| `find_all(alias, header, package)` | 返回全部描述（含未绑定 catalog） |
| `invoke(alias, args, result, header, package)` | 清空 result → 查找 → `errno=0` → thunk → 捕获 `errno`；未知/不匹配返回 -1、`err=ENOENT` |
| `describe(alias, json)` | 单个 alias 的全部签名（文本/JSON） |
| `list(package, category, callable_only, json)` | 过滤列表（文本/JSON） |
| `signature_text/value_text` | 统一格式化 |
| `size/bound_size/all/handles` | 统计/遍历/句柄表访问 |
| `match_score(sig,args)` | 0 完全匹配、1 可接受提升、2 real 提升、0xffffffff 拒绝 |

**类型评分**：`int↔uint/bool/handle` 1；`int/uint/bool→real` 2；`string↔bytes` 1；`real→int`、`handle→数值` 拒绝；出参（`mode != in`）+1；arity 精确（变参允许额外非 void 参数）。当前样本：`abs` int/real 重载、`strlen` string/bytes、`memcpy` bytes+string+int→uint、`printf` 变参。

**注册顺序**：`libc_register_all` = `libc_register_native`（手写核心）→ `libc_register_auto`（R3 生成 binding）；tie 时核心优先。

## 5. `Clibc`（`src/libc/libc.h/.cpp`）

`Clibc : public Object`，`name="Clibc"`, `alias="libc"`；成员 `registry`（含句柄表）。

| API | 语义 |
| --- | --- |
| `get_registry()` | 访问 `ClibcRegistry` |
| `can_call_expression(alias,args)` | `Object` 表达式接口；按 `Cexpr_value`→`LibcValue` 查找 |
| `invoke_call_expression(alias,args,result)` | 调用并把 `LibcResult` 映射回 `Cexpr_result`（含 outputs） |
| 继承 `eval_call_expression` | `root.addMe(&libc)` 后 `root.eval_call_expression("strlen(\"x\")", r)`；嵌套/`$1` 由 Object 解析器处理 |

表达式结果映射：`libc_uint→cexpr_uint`（同时填 `i` 兼容旧读者）、`libc_bytes→cexpr_bytes`、`libc_handle→cexpr_handle`、`libc_bool→cexpr_bool`。

## 6. 共享表达式层扩展（`src/object/object_expr.h/.cpp`）

- `Cexpr_value`：新增 `cexpr_uint`、`cexpr_bytes`、`cexpr_handle`；字段 `u/bytes`；`makeUInt` 同步设置 `i` 以兼容旧读者；`typeName()`。
- `Cexpr_result`：新增 `std::vector<Cexpr_value> outputs`，与 `LibcResult.outputs` 对齐。
- 兼容性：旧 `cexpr_int/real/bool/string` 与 `Object::eval_call_expression` 行为保持；`ai/object-expression/validation/harness.cpp` 更新到 **EXPR 21/0**。

## 7. 当前样本签名（R2）

| alias | header/package | 参数 | 返回 | flags |
| --- | --- | --- | --- | --- |
| `strlen` | string.h / string | string | uint | pure |
| `memcpy` | string.h / string | bytes, bytes, uint | bytes | memory |
| `printf` | stdio.h / cstdio | string, ...（样例格式引擎） | int | stdio, io |
| `abs` | stdlib.h / cstdlib | int | int | pure |
| `abs` | math.h / math | real | real | pure |

## 8. R2 验证

- `ai/libc-class/validation/libc_suite.cpp`：73 断言（值 13、句柄 13、注册表/重载/errno/自省 28、表达式 11、共享/wrapper 修复 8）；`LIBC_SUITE pass=73 fail=0`。
- `cmath_loader_test.cpp`：`CMATH_LOADER pass=1 fail=0`。
- 旧样本 `harness.cpp`：`LIBC pass=6 fail=0`。
- `ai/object-expression/validation/harness.cpp`：`EXPR pass=21 fail=0`（Linux 手工构建，见 R9 门禁整合）。
- ASan/UBSan 与 `_GLIBCXX_DEBUG`：R2 构建结果见 `PROGRESS.md`。
