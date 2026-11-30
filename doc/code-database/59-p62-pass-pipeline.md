# 59 P62：优化器 Pass 管线 + 规则门控

> 前置：P61 规则入库（`58-p61-opt-rules.md`）。坚持 C++ 类对象思维：把优化器从单函数 if 链
> 重构为 **三个 Pass 方法** + **规则门控**（与 `opt_rule.code` 同名）。
> 验证：编译 0 warning；`smoke.ps1` **351/351 PASS**。

## 1. 本轮实现（code class）

| 内容 | 说明 | 文件 |
| --- | --- | --- |
| Pass 管线 | `pass_algebraic`（常量折叠/恒等/一元）→ `pass_control`（if/while）→ `pass_dead`（死代码）；`optimize` 顺序调用 | `src/code/code_optimize.h/.cpp` |
| 规则门控 | `CODE_OPT_RULES=code1,code2` 只启用列出的规则；空=全部；未知规则 → `Error:unknown opt rule` 退出非 0 | 同上 |
| 统计 | `opt_rules` 逐规则计数（默认与过滤模式均可验证） | 同上 |
| 头文件自足 | `code_optimize.h` 显式包含 `<map>/<set>/<string>` | 同上 |

## 2. 实测

```powershell
code_cli.exe opt samples\optimize.cpp knowledge\cpp.kdb
opt_rules const_fold=2 unary_fold=0 mul_one=1 add_zero=1 mul_zero=0 if_const=1 while_zero=0 dead_after_term=0

$env:CODE_OPT_RULES='const_fold'
code_cli.exe opt samples\optimize.cpp knowledge\cpp.kdb
opt_rules const_fold=1 ... mul_one=0 add_zero=0 if_const=0   # 仅折叠生效

$env:CODE_OPT_RULES='bogus'
Error:unknown opt rule:bogus   (exit != 0)
```

## 3. 测试（351 项中本轮新增 2 项）

- `opt filter const only`：`CODE_OPT_RULES=const_fold` 时仅 const_fold 生效，其余计数为 0
- `opt unknown rule fails`：未知规则明确报错
- 既有 349 项全绿（Pass 管线和重构零回归）

## 4. 下一轮 code class / code database 优化建议（P63 推荐）

### code class（C++ 类对象思维）
1. 新增 `tools/package_class_audit.py`：扫描 `src/*`（类/文件命名、Tab、`this->`、头文件自足、const 只读方法占比），
   输出可排序报告；先修 `code` 包问题（只读 helper 加 `const`、头文件 include 自足）。
2. `CcodeOptimize` 下一步：把启用规则集合从 env 改为 `store` 读取（opt_rule enabled），
   并让 `opt` 支持 `--rules` 显式列表（CLI 与 env 二选一，优先级明确）。

### code database（DB 驱动）
1. `opt_rule.enabled` 导出到 JSON/kdb（`store`/`kdb_sql_sync`），`CODE_OPT_RULES` 可由导出文件生成；
2. `capability.json` 的 optimize 增 `rules` 数组，CI 校验"实现规则 ⊆ 数据库种子"（已有 opt_rules_check 基础）。

**P63 建议**：先落地 `package_class_audit.py` + 修复 `code` 包审计前 3 类问题（带 351→~355 断言），
再在 P64 把规则启停改为由数据库导出文件驱动。

## 5. 版本

- commit：`Refactor optimizer into rule-gated pipeline`
- tag：`code-package-p62`
