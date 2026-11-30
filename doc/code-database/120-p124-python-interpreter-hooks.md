# 120 P124锛歅ython 瑙ｉ噴鍣ㄩ挬瀛愶紙break/continue + 璇嶅舰杩愮畻绗︼級

> 鑳屾櫙锛歚src/keywords` 瑙ｉ噴鍣ㄥ鐢?`src/code` 鐨?C-like/Python 鍓嶇銆侰++ 瀛愰泦宸插彲杩愯锛屼絾 Python 瀛愰泦缂轰袱浠朵簨锛?> `break/continue` 琚綋琛ㄨ揪寮忚В鏋愶紱`and/or/not/in/is` 鍙槸 keyword锛屼笉杩涜〃杈惧紡浼樺厛绾ц〃銆?> 鏈樁娈靛彧琛ヨ繖涓や釜閽╁瓙锛屼笉鏀规棦鏈?C-like 琛屼负锛沜ode 鍖?584/584 鍥炲綊閫氳繃銆?
## 1. 鏀瑰姩

| 鏂囦欢 | 鏀瑰姩 | 鍘熷洜 |
| --- | --- | --- |
| `src/code/code_parser.cpp` | `parse_python_statement` 鏂板 `break` / `continue` 鈫?`Break` / `Continue` 鑺傜偣 | 鍘熷疄鐜拌惤鍏?`parse_python_simple`锛屼骇鐢?"expected expression" |
| `src/code/code_lexer.cpp` | `scan_python` 鍦?identifier 鍒ゅ畾鍚庯紝鑻ヨ瘝褰㈡枃鏈湪 `knowledge.op_prec` 涓垯鏀瑰垽 `code_operator` | Python 鐨?`and/or/not/in/is` 鏄瘝褰㈣繍绠楃锛屼笉鏄叧閿瓧 |
| `src/code/code_parser.cpp` | `accept_python_word` 鍚屾椂鎺ュ彈 `code_keyword` / `code_operator` | `for i in ...` 鐨?`in` 鍙樹负 operator 鍚庝粛闇€琚娉曟帴鍙楋紱`as` 绛夎瘝鍚屾牱鍙楃泭 |
| `src/code/code_parser.cpp` | `parse_primary` 鐗瑰垽 `not`锛氬彸缁撳悎瑙ｆ瀽 `parse_expression(6)` | Python `not x > 5` = `not (x > 5)`锛屼笉鑳芥寜鏅€氫竴鍏?`!` 鍙彇 primary |
| `ai/code-package/validation/knowledge/py.kdb` | `and/or/not/in/is` 浠?`keyword` 琛屾敼涓?`operator` 琛岋紙浼樺厛绾?3/4/6/7锛?| 涓庤瘝娉?璇硶/瑙ｉ噴鍣ㄤ繚鎸佷竴鑷?|

`src/keywords` 渚у搴斿疄鐜帮細

- `Ckeyword_exec::apply_binary` 鏀寔 `and/or/not/in/is`锛?- `Ckeyword::execute` 鐨?`break_/continue_` 鍒嗘敮璁剧疆 `ControlFlow`锛?- `for-in` 鐢?`Cfor` 鍏抽敭瀛楁墽琛岋紝`Ccontext::control` 鐢卞惊鐜秷璐广€?
## 2. 鍏煎鎬?
- 鏃㈡湁 C-like 璺緞涓嶅彉锛坄scan_c_like` 鏈敼锛夈€?- 鏃㈡湁 Python 鏍蜂緥锛坄py_good.py`銆乣py_inline.py`銆乣py_multiline.py` 绛夛級鏈娇鐢?`and/or/not/in/is` 浣滀负琛ㄨ揪寮忚繍绠楃锛宼oken 缁熻涓嶅彉銆?- 鍥炲綊鍛戒护涓庣粨鏋滐細

```powershell
powershell -File ai/code-package/validation/build.ps1   # ok
powershell -File ai/code-package/validation/smoke.ps1   # code-cli: pass=584 fail=0
powershell -File ai/interpret/validation/build.ps1      # ok
powershell -File ai/interpret/validation/smoke.ps1      # smoke: pass=48 fail=0
```

## 3. 杈圭晫

- Python `is not` / `not in` 澶嶅悎杩愮畻绗﹀皻鏈悎骞朵负涓€涓?AST 鑺傜偣锛堝綋鍓嶄細瑙ｆ瀽涓?`is` + 涓€鍏?`not`锛岃涔変笉瀹屾暣锛夛紱鍒楀叆 P125銆?- `try/except/finally/with/yield/lambda/class/import` 浠嶄笉鍦?Python parser 涓紱瑙ｉ噴鍣ㄥ皢鍏朵綔涓轰笅涓€闃舵缂哄彛銆?- 璇嶅舰杩愮畻绗﹀彧鍦?Python lexer 涓敓鏁堬紱C-like 浠ｇ爜閲岀殑 `and` 浠嶆槸鍏抽敭瀛?鏍囪瘑绗︺€?
## 4. 鍚庣画锛圥125 鍊欓€夛級

1. Python `is not` / `not in` 澶嶅悎鑺傜偣銆?2. `try/except/finally`銆乣raise` 鐨?AST 涓?`ControlFlow` 鎵╁睍銆?3. `class`/`lambda`/`import` 璇硶锛涙垨鏀逛负 data-driven parser 瑙勫垯鍏ュ簱銆?4. 灏?`src/keywords` 鐨?261 绫诲厓鏁版嵁杩佸叆 code 鏁版嵁搴擄紙AGENTS 搂10锛夛紝C++ 鍙繚鐣欐墽琛屽櫒銆?