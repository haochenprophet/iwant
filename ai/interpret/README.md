# ai/interpret —— 解释器验证与生成资产

| 路径 | 内容 |
| --- | --- |
| `validation/build.ps1` | 用仓库 vendored Zig + code 包最小 Object 桩，编译 `interpret_cli.exe` |
| `validation/smoke.ps1` | 33 项行为断言（C++/Python 子集、eval/status/trace、负例） |
| `validation/samples/cpp` | fib/loop/switch/scope/bad 样例 |
| `validation/samples/py` | fib/loop/bool 样例 |
| `tools/gen_keyword_factory.py` | 扫描 `src/keywords/*.h` 生成 `src/interpret/interpret_keywords.inc`（261 类工厂 + 词表） |
| `tools/derive_keyword_base.py` | 一次性把 261 个词条类改为 `:public n_keyword::Ckeyword`（幂等） |
| `tools/add_test_mains.py` | 给新增 cpp 追加 `//#define X_TEST 0//1` + 受保护 main |

## 命令

```powershell
powershell -File ai/interpret/validation/build.ps1   # 0 warning
powershell -File ai/interpret/validation/smoke.ps1   # pass=33 fail=0

ai/interpret/validation/interpret_cli.exe run ai/interpret/validation/samples/cpp/fib.cpp --lang cpp
ai/interpret/validation/interpret_cli.exe run ai/interpret/validation/samples/py/fib.py --lang py
ai/interpret/validation/interpret_cli.exe status
```

设计文档：`doc/interpret/01-design.md`。
