# libc 全函数类化与文本识别目标

> **R7 状态更新（2027-01-01）**：super-libc 战役已把 7 个 wrapper 包统一为类型化 libc（`doc/libc-class/`）。当前方法级口径：**392 个 static `_c` 方法（全部可链接）**，其中 212 auto + 60 manual + 120 descriptor；native 75 签名；registry **407 签名 / 287 可调用**；唯一重名 `abs`。`math` 60 类/181 方法（168 可调用），22 个仅 double 类已补 44 个 f/l 方法；`wchar` 20 方法仍为 descriptor。本文以下为 R1 审计基线，部分计数（343 方法/61 math 等）保留历史语境；最新数据以 `doc/libc-class/04-coverage-matrix.md` 与 `ai/libc-class/libc_matrix.json` 为准。详见 `doc/libc-class/06-audit-and-roadmap.md`（W1–W19）。

> 对象：`src/cstdio`、`src/cstdlib`、`src/ctime`、`src/ctype`、`src/string`、`src/wchar`、`src/libc`、`src/math` 及后续 `locale/signal/...` 包。
> 参考实现：glibc 2.44（`E:\spec\glibc\glibc-2.44`）；知识库：[ai/kb/39-glibc-kb.md](../../ai/kb/39-glibc-kb.md)。
> 目标不是“多写几个 wrapper”，而是建立 **类化 → 注册 → 索引 → 识别 → 调用** 的完整闭环。

## 0. 结论先行

当前代码已经证明“一个 C 函数 = 一个 `C<name>` 类 + `static <name>_c`”是可行的，但离“全面识别 libc 全部函数并从文本/字符串调用”还差四层：

1. **覆盖层**：`src/string` 原来 22 个类全是空壳，本轮已补；`wchar` 已做核心 20/108；`locale/signal/setjmp/inttypes/fenv/complex/threads/uchar` 还没有包。
2. **组合层**：`add_global_objects()` 只有少数包有实现，而且没有调用者；`g_code.i` 只加入包主对象，没有递归导入包内函数对象。
3. **可调用层**：`static <name>_c` 不能通过 `Object*` 调用；没有签名/重载/可变参数/回调元数据。
4. **识别层**：`name/alias` 目前只用于 `isMe` 线性比较；没有别名索引、最长匹配、函数调用解析和参数编组。

因此当前最多做到“手写 C++ 直接调 `Cfopen::fopen_c`”，还不能做到“读一段文本/字符串 → 识别 `fopen/printf/strlen` → 调用对应类”。

## 1. 提示词的准确拆解

### 1.1 `name` / `alias` 是两层身份

以 `src/cstdio/fopen.cpp:4-5` 为例：

```cpp
this->name = "Cfopen";   // C++ 类名；编译期身份
this->alias = "fopen";   // 去掉 C 前缀的运行时符号；解释器标签
```

- `name` 用于对象系统/调试/注册（`C<alias>`）。
- `alias` 才是 token、关键字、函数名匹配用的标签。
- 对 `_Exit`、`div_c`、`fabs_` 这类类名，alias 不是简单 `name.substr(1)`；必须按 `my_init` 的实际赋值为准。
- 当前 alias 冲突没有被治理：`abs` 同时出现在 `src/math` 和 `src/cstdlib`；`time` 同时有 `src/ctime` 与 `src/time` 领域包；`remove`、`error` 等词也可能跨包。

### 1.2 `addMe` 只是组合指针，不是调用分发

`src/object/object.cpp:272`：

```cpp
void Object::addMe(Object *o) {
  this->family.push_back(o);
  o->exist_family.push_back(this);
}
```

它做的是“把对象地址加入 family 链表”，不是“把 B 的函数表注入 A”。`src/cstdio/cstdio_g_code_func.i:4` 的 `p->addMe(g_fopen.where())` 只是把 `g_fopen` 指针放进包/全局 family。

`Object::add_global_objects()`（`src/object/object.cpp:281`）调用全局 `add_objects(p)`。本轮已把 cstdio/cstdlib/ctime/ctype/string/wchar 的包对象和 loader 接入 `src/global/g_code.i` / `g_code_func.i`；`addMe` 按指针去重，重复调用幂等。`math` 仍未接入（2027-01-01 super-libc R1 已补接：`src/global/g_code_func.i` 增加 `g_math.add_global_objects(p)`，`src/math/cmath.cpp` 的 loader 生效）。

所以“A 类通过 add_objects 获得 B 包全部功能”这个设计意图，在当前实现中只完成了一半：
- 有包主类 + 包内 `g_code_func.i`（如 `Ccstdio::add_global_objects`，`src/cstdio/cstdio.cpp:21`）；
- 但**没有自动调用链**，全局注册也不完整。

### 1.3 文本识别需要“别名 → 签名 → 调用”

用户的目标可以形式化为：

```text
文本/字符串
  → 词法（标识符、字符串、注释）
  → 别名匹配（最长匹配、边界、冲突处理）
  → 函数调用识别（alias + '(' + 参数 + ')'）
  → 重载/可变参数解析
  → 类型化参数编组
  → 调用 C++ wrapper
  → 返回值/errno/输出缓冲
```

没有“签名 + 类型化调用”，只能识别名字，不能安全调用。

## 2. 现状检查（代码事实）

### 2.1 命名规范基本成立，但有缺陷

- `Cfopen`/`fopen`（`src/cstdio/fopen.cpp:4-5`）、`Cstrlen`/`strlen`（`src/string/strlen.cpp`）符合约定。
- `Cabs` 有 4 个重载 `abs_c(int/double/float/long double)`（`src/math/abs.cpp:19-37`），说明“同名不同签名”已经存在。
- `Ccosh` 的方法被写成 `cosh_h`（`src/math/cosh.h:14`），是笔误；按别名识别会找到 `cosh` 但没有 `cosh_c`。
- `Cfabs` 在 `fabs_` 文件中，class 名 `Cfabs`、alias `fabs`；文件名不能直接当 alias。
- `Cdiv_c` 的 class 名不是 `Cdiv`，alias 是 `div`。
- `_Exit` 的 alias 是 `_Exit`，不能机械去 C 前缀。

**结论**：类化检查必须读取 `my_init` 的实际 `name/alias`，不能从文件名推导。

### 2.2 包内聚合存在，但不完整

| 包 | 包主类 | `add_global_objects` | 全局 `g_code.i` 是否加入 |
| --- | --- | --- | --- |
| cstdio | `Ccstdio`（`src/cstdio/cstdio.cpp:6`） | 有（`:21`） | 是 |
| cstdlib | `Ccstdlib`（`src/cstdlib/cstdlib.cpp:6`） | 有（`:21`） | 是 |
| ctime | `Cctime`（`src/ctime/ctime.cpp:4`） | 有 | 是 |
| ctype | `Cctype`（`src/ctype/ctype.cpp:4`） | 有 | 是 |
| string | `Cstring`（`src/string/cstring.h`） | 有 | 是 |
| math | `Cmath`（`src/math/_math.cpp:5`） | 无 | 只加入 `Cmath`（`src/global/g_code.i:36`） |

`Object::add_global_objects()` 现在会调用这六个包的装载器，`Object::addMe` 按指针去重，因此重复调用幂等。包内装载器已由 47 条合并测试覆盖（含每个包的 loader/idempotent 断言）；`math` 仍未接入全局装载（super-libc R1 已补接；见 `ai/libc-class/PROGRESS.md`）。

注意：`src/cstdlib/exit.h` 的类名从 `Cexit` 改为 `Cstdlib_exit`，避免与 `src/command/exit.h` 的 `Cexit` 冲突。

### 2.3 string 包：22 个空壳已补成包装

`src/string` 原来 22 个类只有 `my_init`、构造/析构、测试 main，没有 `_c` 方法。本轮已补：

```
memchr memcmp memcpy memmove memset
strcat strchr strcmp strcoll strcpy strcspn strerror strlen
strncat strncmp strncpy strpbrk strrchr strspn strstr strtok strxfrm
```

同时新增 `Cstring` 主类（`src/string/cstring.h`）、`string_all_h_include.h`、`string_g_code.i`、`string_g_code_func.i`，提供 `Cstring::add_global_objects(p)` 包装载入口。

这六个包已接入 `src/global/g_code.i` / `g_code_func.i`；`addMe` 去重，loader 幂等。

### 2.4 math 基本有包装，缺陷已修

`src/math` 67 个 class：
- 61 个函数类有 `_c` 包装（含 `f/l` 变体）；6 个是工具/主类：`cmath/crc/md5/rsa/sha/sum`；
- `Ccosh::cosh_h` 已改为 `cosh_c`；
- `Clround/Cnextafter/Cremainder/Cremquo/Cscalbn` 的 `_c` 方法已补 `static`；
- C23 新数学函数和部分 GNU 扩展未审计；
- 构建边界：`src/math` 尚未纳入 `build_all.ps1`；最小 Object 桩下 `sha.h` 的 `uint8/uint64` 缺 typedef，先作为独立问题修。

### 2.5 alias 清单实测

从六包 `my_init` 自动抽取（`ai/cstdio-class/libc_aliases.json`）：

- **281** 个 class/alias 条目；
- **11** 个没有 static `_c` 入口，全部是主类/工具类（`Cmains` 之外 `Cmath` 不在 inventory 中）：
  - `Ccstdio/Ccstdlib/Cctype/Cstring/Cmath`（主类）
  - `Ccrc/Cmd5/Crsa/Csha/Csum`（非 libc 工具）
- **1 组重名 alias**：`abs` 同时属于 `cstdlib/Cabs` 与 `math/Cabs`；
- 所有实际 libc 函数类现在都有 static 入口；下一步是治理重名和建立调用元数据。
- 生成命令：`python ai/cstdio-class/tools/alias_inventory.py`；`--check` 检测过期。

### 2.6 已有包的能力边界

| 包 | 类数 | 可调用 | 结论 |
| --- | ---: | ---: | --- |
| cstdio | 88 | 88 | C 标准 + 17 POSIX/glibc 常用 |
| cstdlib | 39 | 39 | C 标准基本完整（`aligned_alloc` 等边界除外） |
| ctime | 10 | 10 | C 标准基本完整 |
| ctype | 32 | 32 | 窄/宽分类与转换完整 |
| string | 22 | 22 | 已补 `_c`，已接入全局装载 |
| wchar | 20/108 | 20 | 核心宽字符串/内存切片已补 |
| math | 67 | 60 | 60 函数类可调用；7 个主类/工具类；C23 待审计（R1/R3 已修 Cabs、6 类缺定义、nanl/fpclassify/signbit、头文件自足） |

### 2.7 数据资产

- 覆盖矩阵：[cstdio](../../ai/cstdio-class/cstdio_matrix.json)、[cstdlib](../../ai/cstdlib-class/cstdlib_matrix.json)、[ctime](../../ai/ctime-class/ctime_matrix.json)、[ctype](../../ai/ctype-class/ctype_matrix.json)
- 头族/缺口/阻塞项：[libc_coverage.json](../../ai/cstdio-class/libc_coverage.json)
- 别名清单：[libc_aliases.json](../../ai/cstdio-class/libc_aliases.json)（281 条、11 缺 static、`abs` 重名）

## 3. 还需要实现哪些 libc 函数

范围先限定为 **ISO C17/部分 C23 + 常用 POSIX/glibc**，不把 Linux syscall 面全部算入；否则“libc”会膨胀到数千个符号。

### 3.1 立即缺口（P0）

| 头/包 | 缺口 | 说明 |
| --- | --- | --- |
| `<string.h>` | 22 个类已补 `_c` | `memchr/memcmp/memcpy/memmove/memset/str*` |
| 包组合 | **已完成** | cstdio/cstdlib/ctime/ctype/string 装载器接入全局 + 幂等 |
| 别名索引 | 无 | `isMe` 线性扫描，不能支撑文本识别 |
| 调用桥 | **样本已建** | `src/libc` 支持 strlen/memcpy/printf/abs |

### 3.2 C 标准头族缺口（P1）

| 头 | 函数家族（示例） | 当前 |
| --- | --- | --- |
| `<wchar.h>` | `wcslen/wcscpy/wmemcpy/mbrtowc/wcrtomb/wprintf/wcsftime` | **核心 20/108**：宽字符串/内存已补；宽 I/O、多字节转换待做 |
| `<locale.h>` | `setlocale/localeconv/newlocale/uselocale` | 无包，6 个 |
| `<signal.h>` | `signal/raise`（C）；`sigaction/sigprocmask/sigemptyset`（POSIX） | 无包，约 38 个声明 |
| `<setjmp.h>` | `setjmp/longjmp`；`sigsetjmp/siglongjmp` | 无包，约 5 个 |
| `<inttypes.h>` | `imaxabs/imaxdiv/strtoimax/strtoumax/wcstoimax/wcstoumax` | 无包，7 个 |
| `<fenv.h>` | `feclearexcept/feraiseexcept/fegetround/fesetround/fegetenv/...` | 无包，18 个 |
| `<complex.h>` | `cabs/cacos/cexp/cpow/csqrt/creal/cimag/...` | 无包，约 50 个（含 f/l） |
| `<threads.h>` | `thrd_create/mtx_lock/cnd_wait/tss_create/...` | 无包，27 个 |
| `<uchar.h>` | `mbrtoc16/c16rtomb/mbrtoc32/c32rtomb` | 无包，6 个 |

### 3.3 标准库扩展/边界（P2）

- `<stdio.h>`：`popen/pclose`（安全规则禁用）、`fmemopen/open_memstream/fopencookie`、`ctermid/fcloseall/tempnam`、`*_unlocked`、`fseeko64/ftello64`。
- `<stdlib.h>`：`aligned_alloc`、`qsort_r`、`setenv/putenv/unsetenv`、`random/arc4random`、`strtol_l/strtod_l`。
- `<time.h>`：`timespec_getres`（C23）、`clock_gettime/nanosleep`（POSIX）、`strftime_l/getdate`。
- `<string.h>` POSIX：`strdup/strndup/strtok_r/strerror_r/strsignal/memccpy/stpcpy/stpncpy/strsep/strcasestr`。
- `<ctype.h>` GNU：`isctype/isascii/toascii/_tolower/_toupper`。
- `<math.h>`：C23 新函数（如 `exp10m1/exp2m1/log10p1/log2p1/logp1/sinpi/cospi/tanpi/...`）和 GNU 扩展；先审计再补。
- `<wchar.h>` 的宽 I/O 与 `<stdio.h>` 的宽函数有重叠，需按头归属避免重复。

> 计数说明：上表是 glibc 2.44 公共头声明家族的估算，用于排期；最终以“每个函数一个类 + 一个矩阵项”的生成器统计为准。

## 4. 目标架构

### 4.1 四层

```text
L1  C<name> wrapper classes          // 一函数一类，static <name>_c
L2  package masters + add_objects    // 幂等组合，包内/全局装载
L3  LibcRegistry + signature/thunk  // alias 索引、重载、可变参数、资源句柄
L4  text scanner + call parser       // 词法、最长匹配、参数编组、执行/报告
```

### 4.2 L1：类化规范

每个函数类至少有：

```cpp
class Cfopen : public Object {
public:
    Cfopen();
    int my_init(void *p=nullptr);          // name=Cfopen, alias=fopen
    static FILE *fopen_c(const char*, const char*);
};
```

扩展（可选/由注册器生成）：
- `static const LibcSignature sig;`
- `static int invoke(const LibcArgs&, LibcResult&);`
- 统一 `errno` 捕获。

### 4.3 L2：包组合

- 每包一个 `C<pkg>` 主类 + `<pkg>_all_h_include.h` + `<pkg>_g_code.i` + `<pkg>_g_code_func.i`。
- `C<pkg>::add_global_objects(Object *p)` 调用 `<pkg>_add_objects(p)`。
- 全局装载器按包表调用每个主类一次，**幂等**：
  ```cpp
  struct PackageLoader { const char *name; void (*load)(Object*); };
  ```
- `addMe` 增加按指针去重，避免重复装载导致 family 膨胀。
- `string`/`math`/`ctime`/`ctype` 补主类/装载器；`cstdio`/`cstdlib` 的装载器接入全局。

### 4.4 L3：Registry + 调用桥

```cpp
struct LibcParam { const char *name; ValueType type; };
struct LibcSignature {
    const char *alias;
    const char *header;
    const LibcParam *params;
    int param_count;
    int variadic;          // printf/scanf
    int flags;             // FILE*, pointer, out-param, unsafe
    LibcThunk thunk;       // 类型化调用
};
struct LibcSymbol {
    const char *alias;
    const char *class_name;
    const LibcSignature *sigs; // 重载列表
    int sig_count;
};
```

- 注册表在包初始化时构建，不依赖 RTTI。
- `alias` 精确匹配；同名多包用 `header`/`package` 限定。
- 重载按 `(argc, arg types)` 选择；`printf/scanf` 用格式串驱动。
- 指针/FILE/回调用**资源句柄**，不把裸地址暴露给文本层。
- 每次调用返回 `{status, value, errno, output}`；失败保留 `errno`。

### 4.5 L4：文本识别与子串化

**别名索引**：
- 词法切分 `[A-Za-z_][A-Za-z0-9_]*`；默认要求完整标识符边界。
- 若用户要求“子串化”，用 Aho-Corasick/最长匹配；但必须处理：
  - `abs` 不能命中 `fabs`/`labs` 的内部；
  - `time` 不能命中 `timespec_get`；
  - 大小写敏感（C 函数名小写）。
- 索引内存估算：约 1000 个别名、平均 8 字符 → 别名表 <20 KB；AC 自动机（26+10+_ 字母表）约 100k 状态转移，<1 MB，可接受。

**调用识别**：
```text
alias '(' args ')'
args := expr (',' expr)*
```
- 支持嵌套调用、括号/引号/注释平衡、字符串转义；
- 参数先按字面量/变量/嵌套调用求值，再做类型转换；
- 文本模式和字符串模式分开：
  - `--scan-text`：扫描全部标识符；
  - `--scan-strings`：只扫字符串字面量内容；
  - `--execute` / `--report`：执行或仅报告匹配；
- 安全模式：默认拒绝 `system/popen`、文件写、路径穿越；预算限制调用数/深度/内存。

### 4.6 Object 通用调用表达式解析器（已实现）

`src/object/object_expr.h/.cpp` 把解析/求值能力放进 `Object`，任何子类自动继承：

```cpp
int parse_call_expression(...);
int eval_call_expression(...);
virtual bool can_call_expression(...);
virtual int invoke_call_expression(...);
```

- 语法：`alias '(' [arg (',' arg)*] ')'`
- 参数：字符串、数字、布尔、`null`、嵌套调用、`$1`/`${1}` 位置参数、分组括号
- 注释：`//`、`/*...*/`
- 错误：未闭合字符串/注释、缺 `)`、尾随垃圾、裸标识符、未知 alias
- 可调用对象：重写两个虚函数即可；`Clibc` 作为 libc dispatcher 已接入。

边界：没有变量、算术、成员访问、数组下标；`printf` 的 `%n$` 位置格式未做（当前“位置参数”是 `$1` 表达式占位）。

## 5. 时间、空间、正确、因素积分

### 5.1 评分公式

```text
Priority = (CoverageGain × UsageFrequency × CorrectnessImpact)
           / (DevelopmentTime × RegressionRisk)
```

### 5.2 评分表

| 工作 | 覆盖增益 | 使用频率 | 正确性影响 | 开发成本 | 风险 | 优先级 |
| --- | ---: | ---: | ---: | ---: | ---: | --- |
| string 22 个包装 | 高 | 高 | 高 | 低 | 低 | **P0** |
| 包递归装载 + 幂等 | 高 | 高 | 高 | 中 | 中 | **P0** |
| Registry/签名/调用桥 | 关键 | 高 | 关键 | 高 | 中 | **P0/P1** |
| wchar 包 | 高（108） | 中 | 高 | 高 | 中 | P1 |
| locale/inttypes/fenv/setjmp/signal | 中 | 中 | 中 | 中 | 中 | P1 |
| complex/threads/uchar | 中 | 低 | 中 | 高 | 高 | P2 |
| printf/scanf 变参桥 | 关键 | 高 | 关键 | 高 | 高 | P1 |
| Aho-Corasick 文本扫描 | 关键 | 中 | 中 | 中 | 低 | P1 |
| POSIX stdio/stdlib 扩展 | 中 | 中 | 低 | 中 | 中 | P2 |
| 全 syscall 面 | 低 | 低 | 低 | 极高 | 极高 | 不做 |

### 5.3 空间/时间结论

- 类实例：每函数一个全局对象，几百到一千个 `Object`，可控；`addMe` 必须去重。
- 索引：别名哈希 O(1) 精确查找；AC 自动机 O(text + hits)，比“每个别名扫一遍”O(n×m) 好。
- 调用：类型化 thunk 避免 `va_list` 反射；变参函数单独适配。
- 正确性优先于覆盖率：宁可显式 `[unsupported]`，不要错误调用。

## 6. 实施路线与验收

### Phase 0（先做，1–2 天）— 本轮已完成 1–4

1. 给 `src/string` 22 个类补 `static *_c`。**已完成**
2. 新增 `Cstring` 主类 + `string_all_h_include.h` + `string_g_code.i` + `string_g_code_func.i`。**已完成（包内）**
3. 修复 `cosh_h` → `cosh_c`；五个 math 方法补 `static`。**已完成**
4. 建立 aliases 清单（从 `my_init` 提取），检测重名/缺 `_c`。**已完成** → `ai/cstdio-class/libc_aliases.json`
5. 验收：`<string.h>` 22 函数全部有包装；构建 0 warning；原生对照测试通过。**已完成：CSTD pass=47 fail=0，其中 string 全覆盖**
6. `Cstring`/`Ccstdio`/`Ccstdlib`/`Cctime`/`Cctype`/`Cwchar` 接入全局装载链表并做幂等。**已完成；每个包的 loader 都有 47 条套件中的 idempotent 断言**

### Phase 1（覆盖 C 标准头）

1. `wchar` 包（宽字符串/多字节/宽 I/O 按头归属拆分）。**核心 20 个宽字符串/内存函数已完成**；宽 I/O、`mbrtowc/wcrtomb`、`wcsftime` 待做。
2. `locale/inttypes/fenv/setjmp/signal/uchar` 包。
3. `complex`（先 double 版本，再 f/l）。
4. `threads`（可先错误桩 + 显式 `[unsupported]`，不要假成功）。
5. 验收：每个头有 matrix；每个函数有类/alias/签名状态；未实现显式标红。

### Phase 2（组合与调用）— 已启动

1. 包装载表 + 幂等 `add_global_objects`。**已完成**
2. `LibcRegistry`、签名表、资源句柄、`errno`。**样本已完成**：`src/libc` 支持 strlen/memcpy/printf/abs，`LIBC pass=6 fail=0`
3. 重载解析、变参 `printf/scanf` 适配。**部分完成**：abs 重载、printf 基础格式；完整 scanf/位置参数/资源句柄待做
4. 验收：`Object::add_global_objects()` 后能按 alias 找到所有已装载函数；C++ 侧可按类型调用。

### Phase 3（文本/字符串识别）— 解析器核心已启动

1. 别名索引（精确 + AC 子串模式）。**未做**
2. 调用表达式解析（平衡括号/字符串/嵌套）。**已完成**：`Object::parse_call_expression` / `eval_call_expression`
3. `report` / `execute` 两种模式。**未做**
4. 安全白名单、预算、审计日志。**未做**
5. 验收：给定文本能稳定识别 `strlen/printf/fopen` 并调用安全子集；误报/漏报有测试。

### Phase 4（回归与加固）

1. 原生 libc 差分测试（wrapper vs 原生）。
2. 边界：空指针、0 长度、EOF、溢出、locale、宽窄混用。
3. 文本 fuzz：注释/字符串/嵌套/恶意输入。
4. 文档、矩阵、README、提交。

## 7. 立即可执行的下一步

1. ~~先补 `src/string` 22 个包装~~ **已完成**。
2. ~~把 cstdio/cstdlib/ctime/ctype/string 接入全局装载表~~ **已完成**；math 仍待接入。
3. ~~用脚本从所有 `my_init` 抽取 `(class, name, alias, file)`~~ **已完成**：`libc_aliases.json`；`abs` 重名待治理。
4. ~~设计 `LibcSignature` 最小字段，覆盖 `strlen/memcpy/printf` 三个样本~~ **已完成**：`src/libc` + `LIBC pass=6 fail=0`；下一步扩到全量函数和文本扫描。

> 结论：当前不是“再补几个函数”的问题，而是“类化覆盖 + 包组合 + 可调用元数据 + 文本识别”四件事。P0 先把 string 空壳和装载链补上，P1 再扩 C 标准头，P2 才做全量文本调用。
