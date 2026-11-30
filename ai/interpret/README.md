# ai/interpret 鈥斺€?瑙ｉ噴鍣ㄩ獙璇佷笌鐢熸垚璧勪骇

| 璺緞 | 鍐呭 |
| --- | --- |
| `validation/build.ps1` | 鐢ㄤ粨搴?vendored Zig + code 鍖呮渶灏?Object 妗╋紝缂栬瘧 `keywords_cli.exe` |
| `validation/smoke.ps1` | 47 椤硅涓烘柇瑷€锛圕/C++/Java/Python/SQL銆乪val/status/trace銆佽礋渚嬶級 |
| `validation/samples/cpp` | fib/loop/switch/scope/bad 鏍蜂緥 |
| `validation/samples/c` | C hello 鏍蜂緥 |
| `validation/samples/java` | Java hello 鏍蜂緥 |
| `validation/samples/py` | fib/loop/bool 鏍蜂緥 |
| `validation/samples/sql` | CREATE/INSERT/SELECT/WHERE/ORDER BY 鏍蜂緥 |
| `tools/gen_keyword_factory.py` | 鎵弿 `src/keywords/*.h` 鐢熸垚 `src/keywords/keywords_factory.inc`锛?61 绫诲伐鍘?+ 璇嶈〃锛?|
| `tools/gen_keyword_execute.py` | 缁?261 涓瘝鏉＄被鐢熸垚绫诲埆鍖?`execute()`锛坄keyword_exec_if/while/type/...`锛?|
| `tools/derive_keyword_base.py` | 涓€娆℃€ф妸 261 涓瘝鏉＄被鏀逛负 `:public n_keyword::Ckeyword`锛堝箓绛夛級 |
| `tools/add_test_mains.py` | 缁欐柊澧?cpp 杩藉姞 `//#define X_TEST 0//1` + 鍙椾繚鎶?main |

## 鍛戒护

```powershell
powershell -File ai/interpret/validation/build.ps1   # 0 warning
powershell -File ai/interpret/validation/smoke.ps1   # pass=48 fail=0

ai/interpret/validation/keywords_cli.exe run ai/interpret/validation/samples/cpp/fib.cpp --lang cpp
ai/interpret/validation/keywords_cli.exe run ai/interpret/validation/samples/py/fib.py --lang py
ai/interpret/validation/keywords_cli.exe run ai/interpret/validation/samples/sql/demo.sql --lang sql
ai/interpret/validation/keywords_cli.exe status
```

璁捐鏂囨。锛歚doc/interpret/01-design.md`銆?