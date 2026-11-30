# 61 P64：优化规则文件（数据库→类对象联动）

> 前置：P63 包级类审计（`60-p63-package-audit.md`）。本轮打通 code database 的 `opt_rule` 种子
> 与 code class 的规则启用集合：SQL → JSON/kdb → `CcodeOptimize` 规则过滤。
> 验证：编译 0 warning；`smoke.ps1` **358/358 PASS**。

## 1. 本轮实现

| 层 | 内容 | 文件 |
| --- | --- | --- |
| code database | `opt_rules_export.py`：解析 `code_v3_opt_rules.sql` 种子 → `opt_rules.json` + `opt_rules.kdb`（`opt_rule <code> <enabled>`） | `tools/opt_rules_export.py` |
| code class | `CcodeOptimize::load_rules_file`：读 JSON 规则文件；`CODE_OPT_RULE_FILE` 环境变量；优先级 `CODE_OPT_RULES`（显式列表）> 规则文件；`rules_explicit` 语义区分"全部启用 / 全部禁用" | `src/code/code_optimize.*` |
| 错误处理 | 文件打不开、JSON 缺 `rules`、未知规则码 → 明确错误退出非 0 | 同上 |

## 2. 实测

```powershell
python ai\code-package\tools\opt_rules_export.py --json rules.json --kdb rules.kdb
opt_rules_export=ok rules=8 json=rules.json kdb=rules.kdb

$env:CODE_OPT_RULE_FILE='rules.json'
code_cli.exe opt samples\optimize.cpp knowledge\cpp.kdb
opt_rules const_fold=2 ... mul_one=1 add_zero=1 if_const=1    # 全部启用

# 自定义过滤：只启用 const_fold
# {"rules":[{"code":"const_fold","enabled":1},{"code":"mul_one","enabled":0}]}
opt_rules const_fold=1 ... mul_one=0 add_zero=0 if_const=0

$env:CODE_OPT_RULE_FILE='missing.json'
Error:can not open opt rule file:missing.json   (exit != 0)
```

## 3. 测试（358 项中规则文件相关 5 项）

- 导出 ok + JSON 内容 + kdb 生成
- 规则文件全启用（计数与默认一致）；enabled=0 过滤生效；缺失文件报错
- 既有 353 项全部通过

## 4. 下一轮 code class / code database 优化建议（P65 推荐）

### code class
1. **修 `object.cpp` 的 `#ifdef WINDOWS_OS`（真实缺陷）**：先构造最小 stub（`mysql.h` 等）做 `-E` 预处理验证，
   再改 `#if WINDOWS_OS`；用预处理输出 diff 证明仅平台分支变化。
2. **const 审计**：`CcodeScan`/`CcodeOptimize` 的只读 helper（如 `dump_stats` 打印无状态）标 const；
   `CcodeLexer::kind_name` 已是 static，可作为范式。
3. math/instruction 的缩进与 TEST 宏按包分批处理（每批跑 `package_class_audit.py` 对比 issues 下降）。

### code database
1. 新增 `package_profile` 表承接 P63 审计（包名/文件数/类数/issues/时间），作为包优化看板；
2. `kdb_sql_sync.py` 支持 `opt_rule` 的 kdb↔SQL 往返（当前 kdb 导出已具备，补 SQL 侧验证）；
3. `capability.json` 增 `rules` 数组并纳入 `opt_rules_check` 校验。

**P65 建议**：先做 `object.cpp` 预处理验证 + `#if` 修复（带 diff 证据），再补 `package_profile` 表与
`kdb_sql_sync` opt_rule 往返；保持 358 断言零回归。

## 5. 版本

- commit：`Add optimizer rule file export and loading`
- tag：`code-package-p64`
