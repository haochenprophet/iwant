# interpret 鍖呰璁★細鐢ㄥ叧閿瓧瀵硅薄瑙ｉ噴浠ｇ爜鏍?
> 鐗堟湰锛?026-12-01銆€鐘舵€侊細C++/Python 瀛愰泦鍙繍琛岋紝33/33 鍐掔儫閫氳繃锛宑ode 鍖呭洖褰?584/584 閫氳繃銆?> 鐩爣锛氳 `src/keywords` 鐨?261 涓瘝鏉＄被涓嶅啀鏄┖澹筹紝鑰屾槸**瑙ｉ噴鍣ㄥ彲璋冪敤鐨勬墽琛岃妭鐐?*锛涙壂鎻忓櫒鎶婃簮鐮佸彉鎴愪唬鐮佹爲锛岃В閲婂櫒閫掑綊浼犻€掍綔鐢ㄥ煙/涓婁笅鏂囷紝姣忎釜鍏抽敭瀛?鍑芥暟淇濆瓨鑷繁鐨勭粨鏋溿€?
---

## 1. 鏈哄埗锛堝叚姝ワ級

```
source
  鈫?CcodeLexer锛堝鐢?src/code 璇嶆硶鍣細token 娴侊紝C-like / Python 缂╄繘锛?  鈫?CcodeParser锛堝鐢?src/code 閫掑綊涓嬮檷 + Pratt锛欳odeNode AST锛?  鈫?Ckeyword_tree锛坰rc/keywords锛欳odeNode 鈫?Ckeyword_node 瀵硅薄鏍戯紝骞剁粰鑺傜偣缁戝畾鍏抽敭瀛楀璞★級
  鈫?Ckeyword_exec锛堜綔鐢ㄥ煙閾?+ 鎺у埗娴?+ 棰勭畻 + 缁撴灉锛?  鈫?Ckeyword::execute / Cxxx::execute(ctx)锛堝叧閿瓧璇诲彇褰撳墠鑺傜偣銆侀€掑綊 eval/exec 瀛愯妭鐐广€佸啓 this->result锛?  鈫?output / stats锛坘eywords_result銆乻teps銆乬aps锛?```

涓€娆?`if` 鐨勬墽琛岋細

1. `Ckeyword_exec::exec(Ckeyword_node If)` 鎶?`ctx->current` 鎸囧悜 If 鑺傜偣锛?2. `n->keyword`锛坄Cif`锛夎皟鐢?`execute(ctx)`锛宍Cif::execute` 杩涘叆 `keyword_exec_if`锛?3. 閫氳繃 `ctx->eval(child(0))` 姹傛潯浠讹紝閫氳繃 `ctx->exec(child(1/2))` 鎵ц鍒嗘敮锛?4. 瀛愯妭鐐规墽琛屾椂 `ctx->current` 琚繚瀛?鎭㈠锛屼綔鐢ㄥ煙鐢?`exec(Block)` 鍘嬫爤/鍑烘爤锛?5. 姣忎釜鍏抽敭瀛楁妸缁撴灉鍐欏叆鑷繁鐨?`result`锛坄n_keyword::Cvalue`锛夛紝鑺傜偣鍐嶆妸瀹冨鍒跺埌 `Ckeyword_node::result`锛?6. `ctx->control` 琛ㄨ揪 `break/continue/return/error`锛岀敱寰幆/鍑芥暟璋冪敤鑰呮秷璐广€?
閫掑綊璋冪敤鍑芥暟鏃跺垱寤哄瓙 `Ckeyword_exec`锛屽弬鏁扮粦瀹氬埌瀛愪綔鐢ㄥ煙锛涘嚱鏁拌〃鍦ㄦ牴涓婁笅鏂囧叡浜紝鏀寔鐩存帴/闂存帴閫掑綊銆?
## 2. 绫讳笌鏂囦欢锛堝叏閮ㄤ綅浜?`src/keywords`锛?
| 鏂囦欢 | 绫?| 浣滅敤 |
| --- | --- | --- |
| `src/keywords/keyword_value.h/.cpp` | `Cvalue` | 杩愯鏃跺€硷細none/bool/int/real/string/array/object锛屾繁鎷疯礉 |
| `src/keywords/keyword_scope.h/.cpp` | `Cscope`銆乣Cfunction` | 璇嶆硶浣滅敤鍩熼摼銆佸嚱鏁版弿杩?|
| `src/keywords/keyword_context.h/.cpp` | `Ccontext` | 鎶借薄鎵ц涓婁笅鏂囷細浣滅敤鍩熴€佹帶鍒舵祦銆佺粨鏋溿€侀绠椼€丄ST 鍥炶皟 |
| `src/keywords/keyword.h/.cpp` | `Ckeyword`銆乣KeywordKind` | 261 涓瘝鏉＄被鐨勫叕鍏卞熀绫伙紱鍒嗙被銆佺粨鏋溿€佺被鍒?helper |
| `src/keywords/keywords.h/.cpp` | `Ckeywords` | 鍛戒护瀵硅薄锛歳un/eval/trace/status |
| `src/keywords/keyword_node.h/.cpp` | `Ckeyword_node` | 浠ｇ爜鏍戣妭鐐癸細kind/value/children/result/keyword |
| `src/keywords/keyword_tree.h/.cpp` | `Ckeyword_tree` | 鎵弿缁撴灉 鈫?瀵硅薄鏍戯紱鍏抽敭瀛楀伐鍘?|
| `src/keywords/keyword_exec.h/.cpp` | `Ckeyword_exec` | AST 鍥炶皟銆佽〃杈惧紡姹傚€笺€佸嚱鏁拌皟鐢ㄣ€佸唴寤哄嚱鏁?|
| `src/keywords/keyword_sql.h/.cpp` | `Ckeyword_sql` | SQL profile锛氬唴瀛樿〃 + CREATE/INSERT/SELECT |
| `src/keywords/keywords_factory.inc` | 鐢熸垚鐗?| 261 涓叧閿瓧绫?鈫?宸ュ巶琛?+ 璇嶈〃锛堝伐鍏风敓鎴愶級 |

`src/keywords` 鐨?261 涓ご鏂囦欢宸茬粺涓€鏀逛负 `:public n_keyword::Ckeyword`锛屾瘡涓被閮芥湁鑷繁鐨?`execute(n_keyword::Ccontext *ctx)` 鍏ュ彛锛涚被鍒?helper锛坄keyword_exec_if/while/type/...`锛変篃鍦?`src/keywords/keyword.cpp`锛屼笉鍐嶄緷璧栫嫭绔嬬殑 `src/interpret` 鍖呫€?
## 3. 鍏抽敭瀛楄鐩栵紙`keywords status` 瀹炴祴锛?
| 鎸囨爣 | 鏁伴噺 | 璇存槑 |
| --- | ---: | --- |
| 鍏抽敭瀛楃被 | 261 | `src/keywords/*.h`锛堜笉鍚熀绫伙級 |
| 宸茶瘑鍒?| 249 | 鑳借В鏋愬埌 `KeywordKind` 骞舵墽琛?鎺ュ彈 |
| 鍙墽琛岃涔?| 61 | type/control/literal/function/class 绛夌湡瀹炲垎鏀?|
| 璇存槑绗?淇グ绗?| 163 | `const/static/public/__declspec/...` 琚帴鍙椾负鏃犺繍琛屾椂鏁堟灉鐨勮鏄庣 |
| 鍏朵粬 | 25 | `namespace/try/except/...` 宸茶瘑鍒紝璇箟寰呰ˉ |
| 鏄惧紡缂哄彛 | 12 | 瑙佷笅锛屾墽琛屾椂杈撳嚭 `[gap]`锛屼笉浼鎴愬姛 |

12 涓樉寮忕己鍙ｏ紙`keywords status` 鐨?`gap_words`锛夛細

```
#endif,#if,#ifndef,end,enddeclare,endfor,endforeach,endif,endswitch,endwhile,goto,instanceof
```

- `#if/#ifndef/#endif`锛氶澶勭悊鍣ㄦ湭瀹炵幇锛堝綋鍓?lexer 涓嶅睍寮€瀹忥級銆?- `end*`锛歅HP 鏇夸唬璇硶锛孭HP 璇硶/璇箟鏈帴鍏ャ€?- `goto`锛氭爣绛?璺宠浆鏈湪 AST 寤烘ā銆?- `instanceof`锛氱被鍨嬪垽鏂繍绠楃鏈帴鍏ヨ〃杈惧紡瑙ｆ瀽銆?
## 4. 宸叉敮鎸佺殑璇硶瀛愰泦

| 璇█ | 鏀寔 | 杈圭晫 |
| --- | --- | --- |
| C锛圕-like锛?| 鍙橀噺銆佺畻鏈?姣旇緝/閫昏緫銆乮f/while/for銆佸嚱鏁般€佹暟缁勩€乣print` | 涓?C++ 鍏辩敤 C-like 瀛愰泦锛涙棤棰勫鐞嗗櫒/鎸囬拡瑙ｅ紩鐢?|
| C++锛圕-like锛?| 鍙橀噺澹版槑/鍒濆鍖栥€佺畻鏈?姣旇緝/閫昏緫/浣嶈繍绠椼€佽祴鍊笺€乮f/else銆亀hile銆乫or銆乨o-while銆乻witch/case/default銆乥reak/continue銆乺eturn銆佸嚱鏁板畾涔?閫掑綊璋冪敤銆佹暟缁勫０鏄?涓嬫爣璇诲啓銆佸潡浣滅敤鍩熴€乪num銆乻truct/class 澹版槑鍗犱綅銆佸唴寤?`print/len/str/int/float/bool/type/abs/min/max/range/assert/sizeof` | 鏃犻澶勭悊鍣ㄣ€佹ā鏉裤€佺被鎴愬憳璁块棶銆乶ew/delete銆佸紓甯搞€佸紩鐢ㄨ涔夈€佹寚閽堣В寮曠敤 |
| Java锛圕-like锛?| 鐢?`java.kdb` 璇嶈〃璺戣鍙?琛ㄨ揪寮忓瓙闆?| 鏃?class/瀵硅薄/娉ㄨВ/娉涘瀷 |
| Python锛堢缉杩涳級 | 璧嬪€笺€乮f/elif/else銆亀hile銆乫or-in銆乥reak/continue銆乨ef/return銆乸ass銆佺畻鏈?姣旇緝/閫昏緫锛坅nd/or/not/in/is锛夈€佸嚱鏁伴€掑綊銆佸唴寤哄悓涓?| 鏃?class/lambda/import/try/with/yield銆佹棤鍒楄〃/瀛楀吀瀛楅潰閲忋€佹棤鍒囩墖 |
| SQL锛坧rofile锛?| `CREATE TABLE`銆乣INSERT`銆乣SELECT`锛坄*`/鍒椼€乣WHERE`銆乣ORDER BY`銆乣LIMIT`锛夛紝鍐呭瓨琛?| 鏃?`UPDATE/DELETE/JOIN`銆佹棤绱㈠紩/浜嬪姟锛汼QL 璇嶆潯搴?`src/sql` 鏆備綔鍏冩暟鎹?|

## 5. 楠岃瘉

```powershell
# 缂栬瘧锛? warning锛?powershell -File ai/interpret/validation/build.ps1

# 47 椤硅涓烘柇瑷€
powershell -File ai/interpret/validation/smoke.ps1
# smoke: pass=48 fail=0

# code 鍖呭洖褰掞紙瑙ｉ噴鍣ㄦ敼浜嗕袱澶?Python 閽╁瓙锛屽凡鍥炲綊锛?powershell -File ai/code-package/validation/build.ps1
powershell -File ai/code-package/validation/smoke.ps1
# code-cli: pass=584 fail=0
```

鏍蜂緥锛?
```powershell
keywords_cli.exe run ai/interpret/validation/samples/cpp/fib.cpp --lang cpp
# 55
# keywords_source=... parse_errors=0 nodes=28 keyword_nodes=6 steps=2311 gaps=0 result=pass

keywords_cli.exe run ai/interpret/validation/samples/py/fib.py --lang py
# 55

keywords_cli.exe eval "print(1+2*3)" --lang py
# 7

keywords_cli.exe run ai/interpret/validation/samples/sql/demo.sql --lang sql
# sql_columns=id|name / sql_row=2|b / sql_row=3|c / sql_rows=2 / result=pass

keywords_cli.exe status
# keywords version=0.2 keywords=261 recognized=249 executable=61 specifier=163 other=25 gap=12 status=partial
```

## 6. 瀵?`src/code` 鐨勪袱澶勯挬瀛愶紙P124锛?
瑙ｉ噴鍣ㄥ鐢?`src/code` 鐨勮瘝娉?璇硶锛屼絾 Python 瀛愰泦闇€瑕佷袱涓皬淇锛涘凡鍥炲綊 code 鍖?584/584锛?
1. `code_parser.cpp::parse_python_statement`锛氳瘑鍒?`break` / `continue` 涓?`Break` / `Continue` 鑺傜偣锛堝師瀹炵幇浼氬綋琛ㄨ揪寮忚В鏋愶級銆?2. `code_lexer.cpp::scan_python`锛氳瘝褰㈣繍绠楃锛坄and/or/not/in/is`锛夊湪 identifier 鍚庢寜 `knowledge.op_prec` 鎻愬崌涓?operator锛沗code_parser.cpp::accept_python_word` 鍚屾椂鎺ュ彈 keyword/operator銆?   `accept_python_word` 鐨勬斁瀹戒篃淇濊瘉 `for i in ...` 鍦?`in` 鍙樹负 operator 鍚庝粛鍙В鏋愩€?
`py.kdb` 鍚屾鎶?`and/or/not/in/is` 浠?keyword 绉诲埌 operator锛堜紭鍏堢骇 3/4/6/7锛夈€?
## 7. 宸茬煡缂哄彛涓庝笅涓€闃舵

| 浼樺厛绾?| 浜嬮」 | 璇存槑 |
| --- | --- | --- |
| P0 | SQL 鎵╁睍 | 宸叉敮鎸?`CREATE/INSERT/SELECT`锛圵HERE/ORDER BY/LIMIT锛夛紱琛?`UPDATE/DELETE/JOIN` 涓?`src/sql` 璇嶆潯鍏冩暟鎹?|
| P1 | PHP 璇█ profile | 澶嶇敤 C-like parser锛岃ˉ `$` 鍙橀噺銆乣echo`銆佺被/淇グ绗﹁涔夛紱褰撳墠浠呯櫥璁?`php.kdb` |
| P1 | Python class/lambda/import/try/with | 闇€瑕?parser 鎵╁睍锛坈ode 鍖呮柊閽╁瓙鎴栫嫭绔嬪墠绔級 |
| P2 | 寮傚父/`goto`/棰勫鐞嗗櫒 | `try/except/finally`銆佹爣绛捐〃銆佸畯灞曞紑 |
| P2 | 鍏抽敭瀛楀厓鏁版嵁鍏ュ簱 | 鎸?AGENTS 搂10锛氳瘝琛?妯℃澘杩?code 鏁版嵁搴擄紝C++ 鍙墽琛岋紱褰撳墠 261 绫诲伐鍘傛槸杩囨浮褰㈡€?|
| P3 | 鎬ц兘 | 鐩墠 Cvalue 娣辨嫹璐?+ 閫掑綊锛涘ぇ鑴氭湰闇€瀵硅薄姹?鏍囪娓呴櫎鎴栧紩鐢ㄨ鏁?|

## 8. 璁捐绾︽潫璇存槑

- `Cvalue/Cscope/Ccontext` 鏄繍琛屾椂杈呭姪绫伙紙涓?`CodeToken/CodeNode` 鍚岀被锛夛紝涓嶇户鎵?`Object`锛岄伩鍏嶆瘡涓€煎鍒舵暣涓?`Object` 瀛楁锛涢鍩熷璞★紙`Ckeywords/Ckeyword_tree/Ckeyword_node/Ckeyword`锛変粛缁ф壙 `Object`锛屼笖鍏ㄩ儴浣嶄簬 `src/keywords`銆?- 姣忎釜鏂?`.cpp` 鏈熬閮芥湁 `//#define <TAG>_TEST 0//1` + 鍙椾繚鎶?`main`銆?- 鎵€鏈夋柊绫讳娇鐢?Tab銆丄llman銆乣this->`銆乣#if WINDOWS_OS/LINUX_OS`锛堝綋鍓嶈繍琛屾椂浠ｇ爜鏃犲钩鍙板垎鏀級銆?- 鏈疄鐜扮殑璇箟涓€寰?`[gap]` 杈撳嚭骞惰鍏?`gaps`锛屼笉浼鎴愬姛銆?