# 05 libc CLI 与工具链（R7）

> 实装：`src/libc/libc_action.h/.i`（命令表）、`src/libc/libc_cli.cpp`（`Clibc::deal_cmd`）、`ai/libc-class/validation/cli_smoke.py`（CLI 门禁）、`src/libc/Makefile`、`src/wchar/Makefile`。

## 1. 设计

- 遵循仓库 action-table 约定：`LibcAction` 位枚举 + `libc_action[]` 表（12 个词/13 行含全零锚点，`LIBC_ACTION_COUNT` 由表长度计算）；`Clibc::deal_cmd` 是唯一入口，`get_action(libc_action, LIBC_ACTION_COUNT, argv[1])` 分发。
- 独立可执行：`libc_cli.cpp` 末尾 `#if LIBC_CLI_TEST` 的 `main`（默认 0；构建时 `-DLIBC_CLI_TEST=1`）；库构建链接 `libc_cli.cpp` 提供 `deal_cmd`，不产生 main。
- 所有输出面向脚本/CI：`--json` 可机读；错误走 stderr、退出码 0/1/2（成功/运行或策略失败/用法错误）。
- 能力策略与解释器一致：`exec` 的 `--allow-*` 只影响本次运行；默认安全策略拒绝文件/进程/环境/不安全调用。

## 2. 命令

| 命令 | 用法 | 说明 |
| --- | --- | --- |
| `help` / `-h` / `--help` | `libc help` | 命令与示例 |
| `list` | `libc list [package] [--callable] [--json]` | 列出 catalog（可按包/仅可调用/JSON） |
| `describe` | `libc describe <alias> [--json]` | 某别名全部重载、flags、arity、返回类型 |
| `resolve` | `libc resolve <alias> [typed args...] [--json]` | 按类型评分选择重载；无匹配时列出候选与分数 |
| `call` | `libc call <alias> [typed args...] [--json]` | 调用绑定；返回 value/output/status/errno |
| `exec` | `libc exec (--file PATH \| --script TEXT) [flags]` | 运行 R6 解释器脚本；`--trace`；`--json` |
| `scan` | `libc scan (--file PATH \| --text TEXT) [--mode code\|raw\|strings] [--calls] [--no-descriptors] [--max N] [--json]` | 符号扫描（文本/字符串/调用） |
| `check` | `libc check (--file PATH \| --text TEXT) [--strict] [--json]` | 调用审计：统计可调用/未绑定（descriptor）调用；`--strict` 有未绑定即退出 1 |
| `policy` | `libc policy [--json]` | 显示默认能力策略与各能力位开关 |
| `bench` | `libc bench [--iters N] [--json]` | 微基准：registry find/invoke、format、scan、interp、handle_lookup；输出 ops/s 与校验和（R11 起每轮 2997） |

### 2.1 类型化参数

`--int N`（支持 0x/0 前缀）、`--uint N`、`--real X`、`--str S`（别名 `--string`）、`--bool 0|1|true|false`、`--bytes-hex HEX`（别名 `--bytes`）、`--handle ID`。未带类型前缀的参数报用法错误（退出 2），避免隐式字符串化。

### 2.2 `exec` 策略开关

`--allow-fs-read`、`--allow-fs-write`、`--allow-fs`（两者）、`--allow-env`、`--allow-process`、`--allow-unsafe`、`--allow-all`、`--allow-default`；`fopen` 写模式（`w/a/+`）额外要求 `fs-write`。`exec` 结束统一释放脚本遗留句柄（`handles().release_all()`）。

### 2.3 输出格式

- `call` 人类模式：成功打印 `value.describe()`（`printf` 本身已写 stdout，随后打印其返回长度）；失败打印 `call failed: alias=... status=... errno=...`，退出 1。
- `call --json`：`{"status":0,"err":0,"rc":0,"value":{"type":"int","value":7},"output":"","outputs":[...]}`；bytes 用 `"hex"`，string 用 `"value"`。
- `exec --json`：`{"status","err","steps","line","column","output","error","value","variables":{...},"trace":[...]}`。
- `scan --json`：`{"matches":[...],"count":N}`（R6 scanner 格式）。
- `check --json`：`{"calls","callable","unbound","strict","matches":[{"alias","line","column","callable"}]}`。
- `resolve --json`：`{"alias","signature","callable","score"}`。

## 3. 示例

```bash
libc list cstdio --callable --json | jq length
libc describe abs --json
libc call abs --int -7                 # 7
libc call strlen --str hello           # 5
libc call printf --str "%s=%d" --str x --int 7   # stdout "x=7", then 3
libc scan --text 'printf("%d", strlen("hi"));' --json
libc check --text 'printf("x"); gets(buf);' --strict   # exit 1: gets unbound
libc exec --script 'let x = abs(-7); print x;'          # 7
libc exec --allow-fs --file demo.libc
```

脚本示例（`demo.libc`）：

```
let f = fopen("/tmp/demo.txt", "wb");
fprintf(f, "n=%d", 42);
fclose(f);
let g = fopen("/tmp/demo.txt", "rb");
print fread(g, 4);          // 6e3d3432
fclose(g);
remove("/tmp/demo.txt");
```

`libc exec --allow-fs --file demo.libc` → 输出 `6e3d3432`，退出 0。

## 4. 构建

- Linux 门禁：`python3 ai/libc-class/validation/libc_check.py` 构建 7 包 + libc suite + format/scan + **libc CLI**，并运行 `cli_smoke.py`（R11 起 61 项断言）。
- 独立 Makefile：`src/libc/Makefile`（`make -C src/libc` 生成 `src/libc/libc` CLI）；`src/wchar/Makefile`（`make -C src/wchar` 生成 `wchar`，同样可运行 libc CLI 子命令）；两者带 `-D_FILE_OFFSET_BITS=64 -D_TIME_BITS=64 -DLINUX_OS -DLIBC_CLI_TEST=1`。
- Windows：`build.ps1` 已加入 R6/R7 源文件与 `libc_action.*`；未实机编译（W18）。

## 5. 其他包同步（R7）

- math 补齐 22 个仅 double 类的 f/l 方法（44 个 C 名：`acosf/acosl`、`sqrtf/sqrtl`、`powf/powl`、`fabsf/fabsl`、`frexpf/frexpl`、`modff/modfl`、`ldexpf/ldexpl` …）；catalog 变为 **392 方法 / 212 auto / 60 manual / 120 descriptor / 75 native 签名 = 407 签名 / 287 可调用**；`frexp/modf` f/l 因指针出参保持 descriptor。
- 新增 `src/libc/Makefile`、`src/wchar/Makefile`，Makefile 计数 54→56（portability 文档同步）。
- `wchar` 仍为 descriptor 层（R7 不引入 UTF-8/wide 转换）；其 f/l 缺口与宽字符适配列为后续（见 `06`）。
- 生成器/测试/文档计数在 `04`、`06`、`PROGRESS` 同步。

## 6. 验证（R8 起）

- normal 全量（R11）：`LIBC_SUITE`（382/0）+ `LIBC_FORMAT_SCAN 54/0` + `LIBC_FUZZ 3700/0` + `LIBC_CLI 61/0` + `LIBC_FUZZ_CLI 287/0` + `LIBC_BENCH PASS`；
- sanitizer：`--asan`（suite + format + fuzz，ASan/UBSan）与 `--debug`（`_GLIBCXX_DEBUG`）；CLI 正常构建；
- 静态门禁：生成器 `--check`、`codebase_survey --check`、`vs_project_sync --check`、`tree_matrix --check`、`objective_check`、`portability64 --check`、`check_hygiene`、`object-expression`（EXPR 25/0）。

## 7. R8 加固与性能

- `ai/libc-class/validation/libc_fuzz_test.cpp`：2500 格式差分 + 1200 扫描差分，确定性 LCG；打印 `LIBC_FUZZ pass=3700 fail=0`。
- `fuzz_check.py`：随机算术脚本对照 Python 求值、随机 scan/check JSON、畸形脚本、策略拒绝、`--allow-env`、随机 call/resolve。
- `bench.py`：调用 `libc bench`，校验 ops/s > 0 与每轮校验和 `iters*2997`（R11 起）。
- 经验：fuzz 首轮即发现扫描器抑制转换的返回值/`%n` 对齐问题（R4 已修）与 `%3s %d` 测试设计问题；ASan 又发现 fuzz 测试自身 `random_string` 的 alphabet 越界（已修，ASan fuzz 3700/0）。
- R8 基准（`bench --iters 5000`，Linux x64 容器）：registry find ~263k ops/s、invoke ~266k、format ~445k、scan ~365k、interp ~62k；checksum=14,980,000（5000×2996）。


## 8. R11 CLI：函数名入口与 `functions`

```bash
libc functions [--json]                     # 运行时函数目录（JSON: {"functions":[...],"count":N}）
libc list runtime --json                    # 注册表统一目录（runtime 包）
libc describe libc_add --json               # 签名/摘要/callable
libc resolve libc_add --int 1 --int 2       # 解析签名
libc libc_add --int 2 --int 3               # 5（动作词未命中时按函数名直呼）
libc abs --int -7                           # 7
libc strlen --str hello                     # 5
libc libc_call --str libc_add --int 2 --int 3   # 5
libc exec --script 'print libc_add(2, 3);'      # 5
libc exec --script 'libc_call("fopen", "/tmp/x", "rb");'  # rc=1, errno=1
```

- 优先级：action 词（`help/list/call/exec/scan/check/policy/bench/functions`…）优先；否则查 registry/运行时函数名 → 直呼；未知 → `unknown libc command or function`，退出码 2（原未知命令仍 2；`call` 错误仍 1）。
- `functions` 只列运行时函数（6 builtins + `bind_object` 绑定）；`list runtime` 为注册表统一视图；`--json` 格式与 `bench --json`/`call --json` 一致可解析。
- bench 新增 `handle_lookup_ops_per_sec`（256 个活跃内存句柄查中间项）；checksum `iters*2997`；`bench.py` 已同步。
- Windows `build.ps1` 已加入 `libc_function.h/.cpp`、`libc_runtime.cpp`；未实机编译（W18）。
