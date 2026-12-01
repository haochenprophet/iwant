# ai/interpret —— 解释器验证与生成资产

| 路径 | 内容 |
| --- | --- |
| `validation/build.ps1` | 用仓库 vendored Zig + code 包最小 Object 桩，编译 `keywords_cli.exe` |
| `validation/smoke.ps1` | 144 项行为断言（C/C++/Java/PHP/Python/SQL、条件编译、try/throw、with、goto、struct/method/inherit/multi-inherit/virtual/new-delete/pointer/reference、Python class/lambda、PHP class/foreach/替代语法、instanceof、JOIN、事务、function、eval/status/trace、负例） |
| `validation/samples/cpp` | fib/loop/switch/scope/try/throw_bad/goto/struct/method/inherit/multi_inherit/virtual/new_delete/pointer/reference 样例 |
| `validation/samples/c` | C hello / 条件编译样例 |
| `validation/samples/java` | Java hello / instanceof 样例 |
| `validation/samples/php` | `$` 变量 + `echo` + `function` + class + foreach + 替代语法样例 |
| `validation/samples/py` | fib/loop/bool/try/with/class/lambda 样例 |
| `validation/samples/sql` | CREATE/INSERT/SELECT/JOIN/UPDATE/DELETE/事务/WHERE/ORDER BY 样例 |
| `tools/gen_keyword_factory.py` | 扫描 `src/keywords/*.h` 生成 `src/keywords/keywords_factory.inc`（261 类工厂 + 词表） |
| `tools/gen_keyword_execute.py` | 给 261 个词条类生成类别化 `execute()`（核心 9 类已手写，勿盲目重跑） |
| `tools/derive_keyword_base.py` | 一次性把 261 个词条类改为 `:public n_keyword::Ckeyword`（幂等） |
| `tools/add_test_mains.py` | 给新增 cpp 追加 `//#define X_TEST 0//1` + 受保护 main |

## 命令

```powershell
powershell -File ai/interpret/validation/build.ps1   # 0 warning
powershell -File ai/interpret/validation/smoke.ps1   # pass=144 fail=0

ai/interpret/validation/keywords_cli.exe run ai/interpret/validation/samples/cpp/fib.cpp --lang cpp
ai/interpret/validation/keywords_cli.exe run ai/interpret/validation/samples/py/fib.py --lang py
ai/interpret/validation/keywords_cli.exe run ai/interpret/validation/samples/sql/demo.sql --lang sql
ai/interpret/validation/keywords_cli.exe status
```

设计文档：`doc/interpret/01-design.md`；知识库摘要：`ai/kb/31-interpret.md`。
