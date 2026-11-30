# 58 P61：优化规则入库（opt_rule）+ 规则计数

> 前置：P60 死代码删除（`57-p60-deadcode.md`）。用户新增要求：坚持 C++ 类对象思维，
> 授权优化 iwant 下所有 package 的类源码；每轮给出 code class / code database 优化建议。
> 本轮把优化规则落到数据库并让 C++ 优化器按规则计数。

## 1. 本轮实现

| 层 | 内容 | 文件 |
| --- | --- | --- |
| code database | `opt_rule` 表（code/kind/pattern/priority/enabled/note）+ 8 条种子（幂等 UPSERT） | `doc/code-database/code_v3_opt_rules.sql` |
| code class | `CcodeOptimize::rule_counts`；`opt_stats` 后追加 `opt_rules const_fold=… unary_fold=… mul_one=… add_zero=… mul_zero=… if_const=… while_zero=… dead_after_term=…` | `src/code/code_optimize.*` |
| 一致性工具 | `tools/opt_rules_check.py`：SQL 种子 ⊇ 规则清单、smoke 有 `opt_rules`、capability note 含 rules | `ai/code-package/tools/` |
| 能力矩阵 | optimize note 更新为规则清单 | `capability.json` |

## 2. 实测

```powershell
python ai\code-package\tools\opt_rules_check.py
opt_rules_check=ok rules=8 sql=code_v3_opt_rules.sql

code_cli.exe opt samples\optimize.cpp knowledge\cpp.kdb
opt_stats ... identities=.. 
opt_rules const_fold=2 unary_fold=0 mul_one=1 add_zero=1 mul_zero=0 if_const=1 while_zero=0 dead_after_term=0

code_cli.exe opt samples\deadcode.cpp knowledge\cpp.kdb
opt_rules ... dead_after_term=1
```

## 3. 测试（349 项中 opt_rules 相关 7 项）

- `opt_rules` 行存在；`const_fold/mul_one/add_zero/if_const` 计数 >0（optimize.cpp）
- `dead_after_term=1`（deadcode.cpp）；`opt_rules_check.py` 退出 0
- 既有 342 项全部保持通过

## 4. iwant 包级类优化建议（依据 src 目录盘点，供后续轮次执行）

| 包 | cpp+h 文件数 | 建议（C++ 对象思维） |
| --- | ---: | --- |
| `instruction` | 1902 | 词条类量大：优先抽 `XxxBase` + 数据表驱动，减少重复文件 |
| `keywords` | 524 | 同 instruction，词条注册表化 |
| `sql` | 370 | 与 `my_sql` 统一连接/语句对象；RAII 管连接与结果集 |
| `security` | 362 | 加密/校验类统一 `Object` 子类 + 接口基类，const 正确性 |
| `code` | 164 | 本轮已加优化器；下一步 Pass 管线化、const 方法、规则数据驱动 |
| `file` | 68 | worker 类方法 const 化、错误码统一 |
| `math/operator` | 136/156 | 模板/运算符类去重，统一 `Object` 注册 |

> 原则：一个类一个文件；构造只做初始化；资源 RAII；能用 `const` 的方法标 `const`；
> 复用 action 表 + `deal_cmd` 六步，不引入新框架；大改必须带回归用例。

## 5. 下一轮建议（P62）

1. **code class**：`CcodeOptimize` 改为 **Pass 管线**（constant/identity/if/dead 独立可启停），
   规则启停对齐 `opt_rule.enabled`（先以 `CODE_OPT_RULES` 环境变量过滤，后续接库）。
2. **code database**：`kdb_sql_sync.py` 支持 `opt_rule` 的 kdb↔SQL 导出/往返；`capability.json` 增 `rules` 数组。
3. **包级优化**：`code` 包先做 const 方法审计（`CcodeLexer/CcodeParser/CcodeIR` 只读方法标 const），
   用现有 349 断言保证零回归。
