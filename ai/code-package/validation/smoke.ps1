# smoke.ps1 — src/code 智能动作（lang/tokenize/parse）行为回归
$ErrorActionPreference = 'Continue'
$exe = if ($env:CODE_CLI_EXE) { (Resolve-Path $env:CODE_CLI_EXE).Path } else { (Resolve-Path (Join-Path $PSScriptRoot 'code_cli.exe')).Path }
$here = $PSScriptRoot
$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
$deps = Join-Path $repoRoot 'ai\file-class\tools\deps'
$env:PYTHONPATH = $deps
$env:CODE_CC = 'python -m ziglang c++'
$env:CODE_PY = 'python'
$env:CODE_INC = "-I$here\stub -I$repoRoot\src"
$script:pass = 0
$script:fail = 0

function Run([string[]]$a) {
    $out = & $exe @a 2>&1 | Out-String
    return [pscustomobject]@{ Code = $LASTEXITCODE; Out = $out }
}
function Check([string]$name, [bool]$ok, [string]$detail = '') {
    if ($ok) { $script:pass++; Write-Host "PASS  $name" }
    else { $script:fail++; Write-Host "FAIL  $name   $detail" -ForegroundColor Red }
}

$kdb = Join-Path $here 'knowledge\cpp.kdb'
$env:CODE_KDB = $kdb
$src = Join-Path $here 'samples\sample.cpp'
$bad = Join-Path $here 'samples\bad.cpp'

$r = Run @('lang', $kdb)
Check 'lang exit 0' ($r.Code -eq 0) "$($r.Code)"
Check 'lang reports cpp17' ($r.Out -match 'lang=cpp' -and $r.Out -match 'version=cpp17') $r.Out
Check 'lang keywords=21' ($r.Out -match 'keywords=21') $r.Out
Check 'lang operators=14' ($r.Out -match 'operators=14') $r.Out

$r = Run @('tokenize', $src, $kdb)
Check 'tokenize exit 0' ($r.Code -eq 0) "$($r.Code)"
Check 'tokenize keyword int' ($r.Out -match 'keyword int') $r.Out
Check 'tokenize identifier x' ($r.Out -match 'identifier x') $r.Out
Check 'tokenize operator *' ($r.Out -match 'operator \*') $r.Out
Check 'tokenize comment' ($r.Out -match 'comment //') $r.Out
Check 'tokenize tokens=50' ($r.Out -match 'tokens=50') $r.Out

$r = Run @('parse', $src, $kdb)
Check 'parse exit 0' ($r.Code -eq 0) "$($r.Code)"
Check 'parse Program root' ($r.Out -match '(?m)^Program\s*$') $r.Out
Check 'parse VarDecl int x' ($r.Out -match 'VarDecl int x') $r.Out
Check 'parse precedence *' ($r.Out -match '(?m)^\s+Binary \*\s*$') $r.Out
Check 'parse If/While' ($r.Out -match '(?m)^\s+If\s*$' -and $r.Out -match '(?m)^\s+While\s*$') $r.Out
Check 'parse Return' ($r.Out -match '(?m)^\s+Return\s*$') $r.Out
Check 'parse ast_nodes=35' ($r.Out -match 'ast_nodes=35') $r.Out
Check 'parse ast_stats line' ($r.Out -match 'ast_stats Program=') $r.Out
Check 'parse ast_stats VarDecl' ($r.Out -match 'ast_stats .*VarDecl=[1-9]') $r.Out
Check 'parse ast_stats Binary' ($r.Out -match 'ast_stats .*Binary=[1-9]') $r.Out
Check 'parse errors=0' ($r.Out -match 'errors=0') $r.Out

$r = Run @('parse', $bad, $kdb)
Check 'parse bad exit 1' ($r.Code -eq 1) "$($r.Code)"
Check 'parse bad reports error' ($r.Out -match 'error:\d+:\d+') $r.Out
Check 'parse bad errors=2' ($r.Out -match 'errors=2') $r.Out

$r = Run @('lang', (Join-Path $here 'knowledge\missing.kdb'))
Check 'lang missing kdb fails' ($r.Code -ne 0 -and $r.Out -match 'can not open the knowledge file') "$($r.Code) $($r.Out)"

$r = Run @('store', $kdb)
Check 'store exit 0' ($r.Code -eq 0) "$($r.Code)"
Check 'store reports cpp17' ($r.Out -match 'store lang=cpp' -and $r.Out -match 'version=cpp17') $r.Out
Check 'store keywords=21' ($r.Out -match 'keywords=21') $r.Out
Check 'store db not configured' ($r.Out -match 'db=not_configured') $r.Out
Check 'store validation errors=0' ($r.Out -match 'store_errors=0') $r.Out

$exportKdb = Join-Path $env:TEMP ('code_store_export_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.kdb')
$r = Run @('store', $kdb, 'export', $exportKdb)
Check 'store export exit 0' ($r.Code -eq 0) "$($r.Code)"
Check 'store export writes file' (Test-Path $exportKdb) $exportKdb
Check 'store export printable path' ($r.Out -match 'store_export=') $r.Out

$exported = Get-Content $exportKdb -Raw
Check 'export has language line' ($exported -match 'language cpp') $exported
Check 'export has operator line' ($exported -match 'operator \+ 12 left') $exported

$r = Run @('store', $exportKdb)
Check 'export round-trip validates' ($r.Code -eq 0 -and $r.Out -match 'store_errors=0') "$($r.Code) $($r.Out)"

$r = Run @('tokenize', $src, $exportKdb)
Check 'export kdb usable by lexer' ($r.Code -eq 0 -and $r.Out -match 'tokens=50') "$($r.Code) $($r.Out)"

Remove-Item $exportKdb -Force -ErrorAction SilentlyContinue

$r = Run @('store', (Join-Path $here 'knowledge\missing.kdb'))
Check 'store missing kdb fails' ($r.Code -ne 0 -and $r.Out -match 'can not open the knowledge file') "$($r.Code) $($r.Out)"

$r = Run @('check', $src, $kdb)
Check 'check good exit 0' ($r.Code -eq 0) "$($r.Code)"
Check 'check good symbols=1' ($r.Out -match 'symbols=1') $r.Out
Check 'check good sem_errors=0' ($r.Out -match 'sem_errors=0') $r.Out

$semBad = Join-Path $here 'samples\sem_bad.cpp'
$r = Run @('check', $semBad, $kdb)
Check 'check bad exit 1' ($r.Code -eq 1) "$($r.Code)"
Check 'check undeclared reported' ($r.Out -match 'undeclared y') $r.Out
Check 'check duplicate reported' ($r.Out -match 'duplicate x') $r.Out
Check 'check type_mismatch reported' ($r.Out -match 'type_mismatch') $r.Out
Check 'check sem_errors=3' ($r.Out -match 'sem_errors=3') $r.Out

$r = Run @('check', (Join-Path $here 'samples\missing.cpp'), $kdb)
Check 'check missing source fails' ($r.Code -ne 0 -and $r.Out -match 'can not open the source file') "$($r.Code) $($r.Out)"

$r = Run @('check', $src, (Join-Path $here 'knowledge\missing.kdb'))
Check 'check missing kdb fails' ($r.Code -ne 0 -and $r.Out -match 'can not open the knowledge file') "$($r.Code) $($r.Out)"

$r = Run @('ir', $src, $kdb)
Check 'ir exit 0' ($r.Code -eq 0) "$($r.Code)"
Check 'ir var line' ($r.Out -match 'ir:\s*var int x') $r.Out
Check 'ir binop line' ($r.Out -match 'ir:\s*binop \+') $r.Out
Check 'ir if/while/return' ($r.Out -match 'ir:\s*if' -and $r.Out -match 'ir:\s*while' -and $r.Out -match 'ir:\s*return') $r.Out
Check 'ir nodes reported' ($r.Out -match 'ir_nodes=\d+') $r.Out

$genDir = Join-Path $env:TEMP ('codegen_' + [guid]::NewGuid().ToString('N').Substring(0,6))
New-Item -ItemType Directory -Path $genDir -Force | Out-Null
$cppOut = Join-Path $genDir 'gen.cpp'
$r = Run @('gen', $src, $kdb, 'cpp', $cppOut)
Check 'gen cpp exit 0' ($r.Code -eq 0) "$($r.Code)"
Check 'gen cpp writes file' (Test-Path $cppOut) $cppOut
$cppText = Get-Content $cppOut -Raw
Check 'gen cpp main' ($cppText -match 'int main\(') $cppText
Check 'gen cpp var' ($cppText -match 'int x =') $cppText
Check 'gen cpp if/while' ($cppText -match 'if \(' -and $cppText -match 'while \(') $cppText
Check 'gen cpp return' ($cppText -match 'return x;') $cppText
Check 'gen stats' ($r.Out -match 'gen_target=cpp') $r.Out

$cppObj = Join-Path $genDir 'gen.o'
& python -m ziglang c++ -std=c++11 -c -o $cppObj $cppOut 2>&1 | Out-Null
Check 'generated cpp compiles' ($LASTEXITCODE -eq 0) "$($LASTEXITCODE)"

$pyOut = Join-Path $genDir 'gen.py'
$r = Run @('gen', $src, $kdb, 'py', $pyOut)
Check 'gen py exit 0' ($r.Code -eq 0) "$($r.Code)"
Check 'gen py writes file' (Test-Path $pyOut) $pyOut
$pyText = Get-Content $pyOut -Raw
Check 'gen py main' ($pyText -match 'def main\(\):') $pyText
Check 'gen py var' ($pyText -match 'x =') $pyText
Check 'gen py if/while' ($pyText -match 'if ' -and $pyText -match 'while ') $pyText
Check 'gen py return' ($pyText -match 'return x') $pyText

& python -m py_compile $pyOut 2>&1 | Out-Null
Check 'generated py compiles' ($LASTEXITCODE -eq 0) "$($LASTEXITCODE)"

$r = Run @('gen', $src, $kdb, 'rust', $cppOut)
Check 'gen unknown target fails' ($r.Code -ne 0 -and $r.Out -match 'unsupported target') "$($r.Code) $($r.Out)"
Remove-Item $genDir -Recurse -Force -ErrorAction SilentlyContinue

$r = Run @('verify', $src, $kdb, 'cpp')
Check 'verify cpp exit 0' ($r.Code -eq 0) "$($r.Code)"
Check 'verify cpp pass' ($r.Out -match 'verify_result=pass') $r.Out
Check 'verify cpp artifact' ($r.Out -match 'verify_artifact|artifact=') $r.Out

$r = Run @('verify', $src, $kdb, 'py')
Check 'verify py exit 0' ($r.Code -eq 0) "$($r.Code)"
Check 'verify py pass' ($r.Out -match 'verify_result=pass') $r.Out

$semBad = Join-Path $here 'samples\sem_bad.cpp'
$r = Run @('verify', $semBad, $kdb, 'cpp')
Check 'verify semantic gate fails' ($r.Code -eq 1) "$($r.Code)"
Check 'verify semantic reason' ($r.Out -match 'verify_result=fail reason=semantic') $r.Out

$r = Run @('verify', $src, $kdb, 'rust')
Check 'verify unknown target fails' ($r.Code -ne 0 -and $r.Out -match 'unsupported target') "$($r.Code) $($r.Out)"

$savedCC = $env:CODE_CC
$env:CODE_CC = 'no_such_compiler_xyz'
$r = Run @('verify', $src, $kdb, 'cpp')
Check 'verify bad compiler fails' ($r.Code -eq 2 -and $r.Out -match 'reason=exec') "$($r.Code) $($r.Out)"
$env:CODE_CC = $savedCC

Get-ChildItem $env:TEMP -Filter 'code_verify_*' -File -ErrorAction SilentlyContinue | Remove-Item -Force -ErrorAction SilentlyContinue

$traceFile = Join-Path $env:TEMP ('code_trace_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.jsonl')
$r = Run @('debug', $src, $kdb, 'cpp', $traceFile)
Check 'debug exit 0' ($r.Code -eq 0) "$($r.Code)"
Check 'debug stages=6' ($r.Out -match 'trace_result=ok stages=6') $r.Out
Check 'debug lex ok' ($r.Out -match 'stage=lex status=ok') $r.Out
Check 'debug parse ok' ($r.Out -match 'stage=parse status=ok') $r.Out
Check 'debug semantic ok' ($r.Out -match 'stage=semantic status=ok') $r.Out
Check 'debug ir ok' ($r.Out -match 'stage=ir status=ok') $r.Out
Check 'debug gen ok' ($r.Out -match 'stage=gen status=ok') $r.Out
Check 'debug verify ok' ($r.Out -match 'stage=verify status=ok') $r.Out
Check 'debug trace file written' (Test-Path $traceFile) $traceFile
if (Test-Path $traceFile) {
    $traceText = Get-Content $traceFile -Raw
    Check 'trace file has 6 stages' (($traceText | Select-String -Pattern 'stage=' -AllMatches).Matches.Count -eq 6) $traceText
}
Remove-Item $traceFile -Force -ErrorAction SilentlyContinue

$r = Run @('debug', $semBad, $kdb, 'cpp')
Check 'debug semantic fail exit 1' ($r.Code -eq 1) "$($r.Code)"
Check 'debug semantic fail stage' ($r.Out -match 'stage=semantic status=fail') $r.Out
Check 'debug semantic fail result' ($r.Out -match 'trace_result=fail') $r.Out

$savedCC2 = $env:CODE_CC
$env:CODE_CC = 'no_such_compiler_xyz'
$r = Run @('debug', $src, $kdb, 'cpp')
Check 'debug verify fail exit' ($r.Code -ne 0) "$($r.Code)"
Check 'debug verify fail stage' ($r.Out -match 'stage=verify status=fail') $r.Out
$env:CODE_CC = $savedCC2

$selfDir = Join-Path $env:TEMP ('selfhost_' + [guid]::NewGuid().ToString('N').Substring(0,6))
$wordsFile = Join-Path $here 'selfhost_words.kdb'
$r = Run @('selfhost', $wordsFile, $selfDir)
Check 'selfhost exit 0' ($r.Code -eq 0) "$($r.Code) $($r.Out)"
Check 'selfhost 10 words' ($r.Out -match 'selfhost_words=10') $r.Out
Check 'selfhost generated=10' ($r.Out -match 'generated=10') $r.Out
Check 'selfhost compiled=10' ($r.Out -match 'compiled=10') $r.Out
$hFile = Join-Path $selfDir 'code_class.h'
$cFile = Join-Path $selfDir 'code_class.cpp'
Check 'selfhost writes header' (Test-Path $hFile) $hFile
Check 'selfhost writes source' (Test-Path $cFile) $cFile
if (Test-Path $hFile) {
    $hText = Get-Content $hFile -Raw
    Check 'selfhost header guard' ($hText -match '#ifndef CODE_CLASS_H') $hText
    Check 'selfhost namespace' ($hText -match 'namespace n_code_class') $hText
    Check 'selfhost class base' ($hText -match 'class Ccode_class : public Object') $hText
}
if (Test-Path $cFile) {
    $cText = Get-Content $cFile -Raw
    Check 'selfhost my_init name' ($cText -match 'this->name = "Ccode_class"') $cText
    Check 'selfhost my_init alias' ($cText -match 'this->alias = "code_class"') $cText
}

$emptyWords = Join-Path $env:TEMP ('selfhost_empty_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.kdb')
Set-Content -Path $emptyWords -Value '# empty' -Encoding utf8
$r = Run @('selfhost', $emptyWords, $selfDir)
Check 'selfhost empty fails' ($r.Code -ne 0 -and $r.Out -match 'word list is empty') "$($r.Code) $($r.Out)"
Remove-Item $emptyWords -Force -ErrorAction SilentlyContinue

$r = Run @('selfhost', (Join-Path $here 'selfhost_missing.kdb'), $selfDir)
Check 'selfhost missing list fails' ($r.Code -ne 0 -and $r.Out -match 'can not open the word list') "$($r.Code) $($r.Out)"
Remove-Item $selfDir -Recurse -Force -ErrorAction SilentlyContinue

$repairOut = Join-Path $env:TEMP ('repair_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.cpp')
$r = Run @('repair', $src, $kdb, 'cpp', $repairOut)
Check 'repair normal exit 0' ($r.Code -eq 0) "$($r.Code) $($r.Out)"
Check 'repair normal pass attempts=1' ($r.Out -match 'repair_result=pass attempts=1') $r.Out
Check 'repair normal style=A' ($r.Out -match 'style=A') $r.Out
Check 'repair artifact exists' (Test-Path $repairOut) $repairOut
Remove-Item $repairOut -Force -ErrorAction SilentlyContinue

$env:CODE_REPAIR_FORCE_FAIL_FIRST = '1'
$repair2 = Join-Path $env:TEMP ('repair2_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.cpp')
$r = Run @('repair', $src, $kdb, 'cpp', $repair2)
Check 'repair forced retry exit 0' ($r.Code -eq 0) "$($r.Code) $($r.Out)"
Check 'repair forced attempts=2' ($r.Out -match 'repair_result=pass attempts=2') $r.Out
Check 'repair forced style=B' ($r.Out -match 'style=B') $r.Out
Remove-Item $repair2 -Force -ErrorAction SilentlyContinue
Remove-Item Env:CODE_REPAIR_FORCE_FAIL_FIRST -ErrorAction SilentlyContinue

$r = Run @('repair', $semBad, $kdb, 'cpp')
Check 'repair semantic fail' ($r.Code -eq 1 -and $r.Out -match 'repair_result=fail reason=semantic') "$($r.Code) $($r.Out)"

$r = Run @('repair', $src, $kdb, 'rust')
Check 'repair unknown target fails' ($r.Code -ne 0 -and $r.Out -match 'unsupported target') "$($r.Code) $($r.Out)"

$actFile = Join-Path $here 'actions.kdb'
$actDir = Join-Path $env:TEMP ('actiongen_' + [guid]::NewGuid().ToString('N').Substring(0,6))
$r = Run @('actiongen', $actFile, $actDir)
Check 'actiongen exit 0' ($r.Code -eq 0) "$($r.Code) $($r.Out)"
Check 'actiongen 20 actions' ($r.Out -match 'actiongen_actions=20') $r.Out
Check 'actiongen generated=3' ($r.Out -match 'generated=3') $r.Out
Check 'actiongen compiled ok' ($r.Out -match 'actiongen_compiled=ok') $r.Out
$actH = Join-Path $actDir 'code_action_gen.h'
$actI = Join-Path $actDir 'code_action_gen.i'
$actC = Join-Path $actDir 'code_action_check.cpp'
Check 'actiongen writes header' (Test-Path $actH) $actH
Check 'actiongen writes table' (Test-Path $actI) $actI
Check 'actiongen writes check' (Test-Path $actC) $actC
if (Test-Path $actH) {
    $actHText = Get-Content $actH -Raw
    Check 'actiongen header BIT4' ($actHText -match 'lang = BIT4') $actHText
    Check 'actiongen header BIT14' ($actHText -match 'repair = BIT14') $actHText
}
if (Test-Path $actI) {
    $actIText = Get-Content $actI -Raw
    Check 'actiongen table word' ($actIText -match '\(char \*\)"repair"') $actIText
    Check 'actiongen table count macro' ($actIText -match 'CODE_ACTION_GEN_COUNT') $actIText
}
Remove-Item $actDir -Recurse -Force -ErrorAction SilentlyContinue

$dupBit = Join-Path $env:TEMP ('actions_dupbit_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.kdb')
Set-Content -Path $dupBit -Value @('action one BIT4 "one"', 'action two BIT4 "two"') -Encoding utf8
$r = Run @('actiongen', $dupBit, (Join-Path $env:TEMP 'actiongen_dupbit'))
Check 'actiongen duplicate bit fails' ($r.Code -ne 0 -and $r.Out -match 'duplicate bit') "$($r.Code) $($r.Out)"
Remove-Item $dupBit -Force -ErrorAction SilentlyContinue

$dupWord = Join-Path $env:TEMP ('actions_dupword_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.kdb')
Set-Content -Path $dupWord -Value @('action one BIT4 "one"', 'action one BIT5 "two"') -Encoding utf8
$r = Run @('actiongen', $dupWord, (Join-Path $env:TEMP 'actiongen_dupword'))
Check 'actiongen duplicate word fails' ($r.Code -ne 0 -and $r.Out -match 'duplicate action word') "$($r.Code) $($r.Out)"
Remove-Item $dupWord -Force -ErrorAction SilentlyContinue

$emptyAct = Join-Path $env:TEMP ('actions_empty_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.kdb')
Set-Content -Path $emptyAct -Value '# empty' -Encoding utf8
$r = Run @('actiongen', $emptyAct, (Join-Path $env:TEMP 'actiongen_empty'))
Check 'actiongen empty spec fails' ($r.Code -ne 0 -and $r.Out -match 'action spec is empty') "$($r.Code) $($r.Out)"
Remove-Item $emptyAct -Force -ErrorAction SilentlyContinue

$r = Run @('actiongen', (Join-Path $here 'actions_missing.kdb'), (Join-Path $env:TEMP 'actiongen_missing'))
Check 'actiongen missing spec fails' ($r.Code -ne 0 -and $r.Out -match 'can not open the action spec') "$($r.Code) $($r.Out)"

$syncTest = Join-Path $repoRoot 'ai\code-package\tools\test_kdb_sql_sync.py'
& python $syncTest 2>&1 | Out-Null
Check 'kdb-sql sync tests pass' ($LASTEXITCODE -eq 0) "$LASTEXITCODE"

$fnSrc = Join-Path $here 'samples\functions.cpp'
$fnBad = Join-Path $here 'samples\functions_bad.cpp'
$r = Run @('parse', $fnSrc, $kdb)
Check 'functions parse exit 0' ($r.Code -eq 0) "$($r.Code) $($r.Out)"
Check 'functions FunctionDecl' ($r.Out -match 'FunctionDecl int add') $r.Out
Check 'functions Param' ($r.Out -match 'Param int a') $r.Out
Check 'functions ast FunctionDecl' ($r.Out -match 'ast_stats .*FunctionDecl=1') $r.Out
Check 'functions ast Call' ($r.Out -match 'ast_stats .*Call=[1-9]') $r.Out
Check 'functions Call' ($r.Out -match 'Call add') $r.Out
Check 'functions Index' ($r.Out -match '(?m)^\s+Index\s*$') $r.Out
Check 'functions parse errors=0' ($r.Out -match 'parse_errors=0|errors=0') $r.Out

$r = Run @('check', $fnSrc, $kdb)
Check 'functions check exit 0' ($r.Code -eq 0) "$($r.Code) $($r.Out)"
Check 'functions check sem_errors=0' ($r.Out -match 'sem_errors=0') $r.Out
Check 'functions symbols>=5' ($r.Out -match 'symbols=([5-9]|\d\d+)') $r.Out

$r = Run @('check', $fnBad, $kdb)
Check 'functions arity/undeclared fail' ($r.Code -eq 1 -and $r.Out -match 'arity' -and $r.Out -match 'undeclared g') "$($r.Code) $($r.Out)"
Check 'sem stats arity count' ($r.Out -match 'sem_stats .*arity=1') $r.Out
Check 'sem stats undeclared count' ($r.Out -match 'sem_stats .*undeclared=1') $r.Out

$r = Run @('ir', $fnSrc, $kdb)
Check 'functions ir func' ($r.Out -match 'ir:\s*func int add') $r.Out
Check 'functions ir call/index' ($r.Out -match 'ir:\s*call add' -and $r.Out -match 'ir:\s*index') $r.Out

$fnCpp = Join-Path $env:TEMP ('functions_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.cpp')
$r = Run @('gen', $fnSrc, $kdb, 'cpp', $fnCpp)
Check 'functions gen cpp exit 0' ($r.Code -eq 0) "$($r.Code) $($r.Out)"
$fnCppText = Get-Content $fnCpp -Raw
Check 'functions gen cpp add' ($fnCppText -match 'int add\(int a, int b\)') $fnCppText
Check 'functions gen cpp call' ($fnCppText -match 'add\(1, 2\)') $fnCppText
Check 'functions gen cpp array' ($fnCppText -match 'int arr\[10\];') $fnCppText
$fnObj = Join-Path $env:TEMP ('functions_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.o')
& python -m ziglang c++ -std=c++11 -c -o $fnObj $fnCpp 2>&1 | Out-Null
Check 'functions gen cpp compiles' ($LASTEXITCODE -eq 0) "$($LASTEXITCODE)"
Remove-Item $fnCpp -Force -ErrorAction SilentlyContinue
Remove-Item $fnObj -Force -ErrorAction SilentlyContinue

$fnPy = Join-Path $env:TEMP ('functions_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.py')
$r = Run @('gen', $fnSrc, $kdb, 'py', $fnPy)
Check 'functions gen py exit 0' ($r.Code -eq 0) "$($r.Code) $($r.Out)"
$fnPyText = Get-Content $fnPy -Raw
Check 'functions gen py def' ($fnPyText -match 'def add\(a, b\):') $fnPyText
& python -m py_compile $fnPy 2>&1 | Out-Null
Check 'functions gen py compiles' ($LASTEXITCODE -eq 0) "$($LASTEXITCODE)"
Remove-Item $fnPy -Force -ErrorAction SilentlyContinue

$r = Run @('verify', $fnSrc, $kdb, 'cpp')
Check 'functions verify cpp pass' ($r.Code -eq 0 -and $r.Out -match 'verify_result=pass') "$($r.Code) $($r.Out)"

$r = Run @('verify', $fnBad, $kdb, 'cpp')
Check 'functions verify bad semantic fail' ($r.Code -eq 1 -and $r.Out -match 'reason=semantic') "$($r.Code) $($r.Out)"

$scanDir = Join-Path $env:TEMP ('scan_src_' + [guid]::NewGuid().ToString('N').Substring(0,6))
New-Item -ItemType Directory -Path $scanDir -Force | Out-Null
Copy-Item (Join-Path $here 'samples\sample.cpp') $scanDir -Force
Copy-Item (Join-Path $here 'samples\functions.cpp') $scanDir -Force
Copy-Item (Join-Path $here 'samples\bad.cpp') $scanDir -Force
$scanList = Join-Path $env:TEMP ('scan_list_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.txt')
$r = Run @('scan', $scanDir, 'cpp', $scanList)
Check 'scan exit 0' ($r.Code -eq 0) "$($r.Code) $($r.Out)"
Check 'scan files=3' ($r.Out -match 'scan_files=3') $r.Out
Check 'scan keywords counted' ($r.Out -match 'scan_keywords=[1-9]') $r.Out
Check 'scan identifiers counted' ($r.Out -match 'scan_identifiers=[1-9]') $r.Out
Check 'scan numbers counted' ($r.Out -match 'scan_numbers=[1-9]') $r.Out
Check 'scan errors detected' ($r.Out -match 'scan_errors=[1-9]') $r.Out
Check 'scan list written' (Test-Path $scanList) $scanList
if (Test-Path $scanList) {
    $scanText = Get-Content $scanList -Raw
    Check 'scan list has 3 files' (($scanText | Select-String -Pattern 'file=' -AllMatches).Matches.Count -eq 3) $scanText
}
Remove-Item $scanDir -Recurse -Force -ErrorAction SilentlyContinue
Remove-Item $scanList -Force -ErrorAction SilentlyContinue

$emptyDir = Join-Path $env:TEMP ('scan_empty_' + [guid]::NewGuid().ToString('N').Substring(0,6))
New-Item -ItemType Directory -Path $emptyDir -Force | Out-Null
$r = Run @('scan', $emptyDir, 'cpp')
Check 'scan empty dir files=0' ($r.Code -eq 0 -and $r.Out -match 'scan_files=0') "$($r.Code) $($r.Out)"
Remove-Item $emptyDir -Recurse -Force -ErrorAction SilentlyContinue

$r = Run @('scan', (Join-Path $here 'samples\no_such_dir'), 'cpp')
Check 'scan missing dir fails' ($r.Code -ne 0 -and $r.Out -match 'can not open the directory') "$($r.Code) $($r.Out)"

$r = Run @('scan', $here, 'rust')
Check 'scan unknown language fails' ($r.Code -ne 0 -and $r.Out -match 'unsupported language') "$($r.Code) $($r.Out)"

& powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $here 'build_gen.ps1') 2>&1 | Out-Null
Check 'build_gen variant ok' ($LASTEXITCODE -eq 0) "$LASTEXITCODE"
$genExe = Join-Path $here 'code_cli_gen.exe'
Check 'build_gen exe exists' (Test-Path $genExe) $genExe
if (Test-Path $genExe) {
    $r = & $genExe lang $kdb 2>&1 | Out-String
    $code = $LASTEXITCODE
    Check 'build_gen lang works' ($code -eq 0 -and $r -match 'keywords=21') "$code $r"
    $r = & $genExe parse (Join-Path $here 'samples\sample.cpp') $kdb 2>&1 | Out-String
    $code = $LASTEXITCODE
    Check 'build_gen parse works' ($code -eq 0 -and $r -match 'ast_nodes=35') "$code $r"
}
& python (Join-Path $repoRoot 'ai\code-package\tools\action_diff.py') 2>&1 | Out-Null
Check 'action table diff ok' ($LASTEXITCODE -eq 0) "$LASTEXITCODE"

$jsonOut = Join-Path $env:TEMP ('store_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.json')
$r = Run @('store', $kdb, 'export-json', $jsonOut)
Check 'store export-json exit 0' ($r.Code -eq 0) "$($r.Code) $($r.Out)"
Check 'store export-json writes file' (Test-Path $jsonOut) $jsonOut
if (Test-Path $jsonOut) {
    $jsonText = Get-Content $jsonOut -Raw
    Check 'json has language' ($jsonText -match '"language": "cpp"') $jsonText
    Check 'json has keywords array' ($jsonText -match '"keywords": \[') $jsonText
    Check 'json has operator precedence' ($jsonText -match '"precedence": 12') $jsonText
}
$kdb2 = Join-Path $env:TEMP ('store_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.kdb')
$r = Run @('store', $jsonOut, 'import-json', $kdb2)
Check 'store import-json exit 0' ($r.Code -eq 0) "$($r.Code) $($r.Out)"
Check 'store import-json summary' ($r.Out -match 'store_import_json=') $r.Out
Check 'store import-json writes kdb' (Test-Path $kdb2) $kdb2
$r = Run @('store', $kdb2)
Check 'imported kdb validates' ($r.Code -eq 0 -and $r.Out -match 'store_errors=0') "$($r.Code) $($r.Out)"
Check 'imported kdb keywords=21' ($r.Out -match 'keywords=21') $r.Out
Check 'imported kdb operators=14' ($r.Out -match 'operators=14') $r.Out
Remove-Item $jsonOut -Force -ErrorAction SilentlyContinue
Remove-Item $kdb2 -Force -ErrorAction SilentlyContinue

$badJson = Join-Path $env:TEMP ('store_bad_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.json')
Set-Content -Path $badJson -Value '{"language": "cpp",' -Encoding utf8
$r = Run @('store', $badJson, 'import-json', (Join-Path $env:TEMP 'bad_out.kdb'))
Check 'store bad json fails' ($r.Code -ne 0 -and $r.Out -match 'json-error') "$($r.Code) $($r.Out)"
Remove-Item $badJson -Force -ErrorAction SilentlyContinue

$partialJson = Join-Path $env:TEMP ('store_partial_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.json')
Set-Content -Path $partialJson -Value '{"language":"cpp"}' -Encoding utf8
$r = Run @('store', $partialJson, 'import-json', (Join-Path $env:TEMP 'partial_out.kdb'))
Check 'store incomplete json rejected' ($r.Code -eq 1 -and $r.Out -match 'store_errors=') "$($r.Code) $($r.Out)"
Remove-Item $partialJson -Force -ErrorAction SilentlyContinue

$dupJson = Join-Path $env:TEMP ('store_dup_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.json')
Set-Content -Path $dupJson -Value '{"language":"cpp","version":"cpp17","keywords":["int"],"operators":[{"symbol":"+","precedence":12,"assoc":"left"},{"symbol":"+","precedence":13,"assoc":"left"}]}' -Encoding utf8
$r = Run @('store', $dupJson, 'import-json', (Join-Path $env:TEMP 'dup_out.kdb'))
Check 'store duplicate operator rejected' ($r.Code -ne 0 -and $r.Out -match 'duplicate operator') "$($r.Code) $($r.Out)"
Remove-Item $dupJson -Force -ErrorAction SilentlyContinue

$chainJson = Join-Path $env:TEMP ('chain_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.json')
$chainKdb = Join-Path $env:TEMP ('chain_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.kdb')
$r = Run @('store', $kdb, 'export-json', $chainJson)
Check 'chain kdb->json export ok' ($r.Code -eq 0) "$($r.Code) $($r.Out)"
$r = Run @('store', $chainJson, 'import-json', $chainKdb)
Check 'chain json->kdb import ok' ($r.Code -eq 0) "$($r.Code) $($r.Out)"
& python (Join-Path $repoRoot 'ai\code-package\tools\format_consistency.py') $kdb $chainKdb 2>&1 | Out-Null
Check 'chain consistency kdb/json' ($LASTEXITCODE -eq 0) "$LASTEXITCODE"
& python (Join-Path $repoRoot 'ai\code-package\tools\kdb_sql_sync.py') check $chainKdb 2>&1 | Out-Null
Check 'chain sql roundtrip ok' ($LASTEXITCODE -eq 0) "$LASTEXITCODE"

$brokenKdb = Join-Path $env:TEMP ('chain_broken_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.kdb')
(Get-Content $chainKdb | Where-Object { $_ -notmatch '^keyword int$' }) | Set-Content -Path $brokenKdb -Encoding utf8
& python (Join-Path $repoRoot 'ai\code-package\tools\format_consistency.py') $kdb $brokenKdb 2>&1 | Out-Null
Check 'chain mismatch detected' ($LASTEXITCODE -ne 0) "$LASTEXITCODE"
Remove-Item $chainJson, $chainKdb, $brokenKdb -Force -ErrorAction SilentlyContinue

$pyKdb = Join-Path $here 'knowledge\py.kdb'
$pySrc = Join-Path $here 'samples\sample.py'
$r = Run @('lang', $pyKdb)
Check 'python lang exit 0' ($r.Code -eq 0) "$($r.Code) $($r.Out)"
Check 'python lang=py' ($r.Out -match 'lang=py') $r.Out
Check 'python version py3.11' ($r.Out -match 'version=py3.11') $r.Out
$m = [regex]::Match($r.Out, 'keywords=(\d+)')
Check 'python keywords>=30' ($m.Success -and [int]$m.Groups[1].Value -ge 30) $r.Out
$r = Run @('tokenize', $pySrc, $pyKdb)
Check 'python tokenize exit 0' ($r.Code -eq 0) "$($r.Code) $($r.Out)"
Check 'python tokenize keyword def' ($r.Out -match 'keyword def') $r.Out
Check 'python tokenize keyword return' ($r.Out -match 'keyword return') $r.Out
Check 'python tokenize comment' ($r.Out -match 'comment #') $r.Out
Check 'python tokenize identifier' ($r.Out -match 'identifier add') $r.Out
Check 'python tokenize indent token' ($r.Out -match '(?m)^\d+:\d+ indent') $r.Out
Check 'python tokenize dedent token' ($r.Out -match '(?m)^\d+:\d+ dedent') $r.Out
Check 'python tokenize newline token' ($r.Out -match '(?m)^\d+:\d+ newline') $r.Out

$mixPy = Join-Path $env:TEMP ('mix_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.py')
Set-Content -Path $mixPy -Value @('def f():', "  `treturn 1") -Encoding utf8
$r = Run @('tokenize', $mixPy, $pyKdb)
Check 'python mixed indent error' ($r.Out -match 'mixed indentation') $r.Out
Remove-Item $mixPy -Force -ErrorAction SilentlyContinue

$dedentPy = Join-Path $env:TEMP ('dedent_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.py')
Set-Content -Path $dedentPy -Value @('if x:', '    pass', '  pass') -Encoding utf8
$r = Run @('tokenize', $dedentPy, $pyKdb)
Check 'python inconsistent dedent error' ($r.Out -match 'inconsistent dedent') $r.Out
Remove-Item $dedentPy -Force -ErrorAction SilentlyContinue

$pyScanDir = Join-Path $env:TEMP ('pyscan_' + [guid]::NewGuid().ToString('N').Substring(0,6))
New-Item -ItemType Directory -Path $pyScanDir -Force | Out-Null
Copy-Item $pySrc $pyScanDir -Force
Copy-Item (Join-Path $here 'samples\sample2.py') $pyScanDir -Force
$r = Run @('scan', $pyScanDir, 'py')
Check 'python scan exit 0' ($r.Code -eq 0) "$($r.Code) $($r.Out)"
Check 'python scan files=2' ($r.Out -match 'scan_files=2') $r.Out
Check 'python scan language=py' ($r.Out -match 'scan_language=py') $r.Out
Remove-Item $pyScanDir -Recurse -Force -ErrorAction SilentlyContinue

$lvSrc = Join-Path $here 'samples\lvalue.cpp'
$lvBad = Join-Path $here 'samples\lvalue_bad.cpp'
$r = Run @('parse', $lvSrc, $kdb)
Check 'lvalue parse exit 0' ($r.Code -eq 0) "$($r.Code) $($r.Out)"
Check 'lvalue Assign node' ($r.Out -match '(?m)^\s*Assign\s*$') $r.Out
Check 'lvalue Index node' ($r.Out -match '(?m)^\s+Index\s*$') $r.Out
Check 'lvalue parse errors=0' ($r.Out -match 'errors=0') $r.Out
Check 'lvalue ArraySize node' ($r.Out -match 'ArraySize') $r.Out

$r = Run @('check', $lvSrc, $kdb)
Check 'lvalue check exit 0' ($r.Code -eq 0) "$($r.Code) $($r.Out)"
Check 'lvalue check sem_errors=0' ($r.Out -match 'sem_errors=0') $r.Out

$r = Run @('ir', $lvSrc, $kdb)
Check 'lvalue ir assign' ($r.Out -match 'ir:\s*assign') $r.Out
Check 'lvalue ir index' ($r.Out -match 'ir:\s*index') $r.Out

$lvCpp = Join-Path $env:TEMP ('lvalue_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.cpp')
$r = Run @('gen', $lvSrc, $kdb, 'cpp', $lvCpp)
Check 'lvalue gen exit 0' ($r.Code -eq 0) "$($r.Code) $($r.Out)"
$lvText = Get-Content $lvCpp -Raw
Check 'lvalue gen array assign' ($lvText -match 'arr\[0\] = 7;') $lvText
Check 'lvalue gen var assign' ($lvText -match 'x = \(arr\[0\] \+ 1\);') $lvText
$lvObj = Join-Path $env:TEMP ('lvalue_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.o')
& python -m ziglang c++ -std=c++11 -c -o $lvObj $lvCpp 2>&1 | Out-Null
Check 'lvalue gen cpp compiles' ($LASTEXITCODE -eq 0) "$($LASTEXITCODE)"
Remove-Item $lvCpp, $lvObj -Force -ErrorAction SilentlyContinue

$r = Run @('verify', $lvSrc, $kdb, 'cpp')
Check 'lvalue verify pass' ($r.Code -eq 0 -and $r.Out -match 'verify_result=pass') "$($r.Code) $($r.Out)"

$r = Run @('check', $lvBad, $kdb)
Check 'lvalue bad assign_function' ($r.Code -eq 1 -and $r.Out -match 'assign_function') "$($r.Code) $($r.Out)"
Check 'sem stats assign_function count' ($r.Out -match 'sem_stats .*assign_function=1') $r.Out
Check 'lvalue bad undeclared' ($r.Out -match 'undeclared y') $r.Out

$forSrc = Join-Path $here 'samples\forloop.cpp'
$r = Run @('parse', $forSrc, $kdb)
Check 'for parse exit 0' ($r.Code -eq 0) "$($r.Code) $($r.Out)"
Check 'for AST node' ($r.Out -match '(?m)^\s*For\s*$') $r.Out
Check 'for parse errors=0' ($r.Out -match 'errors=0') $r.Out

$r = Run @('check', $forSrc, $kdb)
Check 'for check exit 0' ($r.Code -eq 0) "$($r.Code) $($r.Out)"
Check 'for check sem_errors=0' ($r.Out -match 'sem_errors=0') $r.Out

$r = Run @('ir', $forSrc, $kdb)
Check 'for ir node' ($r.Out -match 'ir:\s*for') $r.Out

$forCpp = Join-Path $env:TEMP ('for_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.cpp')
$r = Run @('gen', $forSrc, $kdb, 'cpp', $forCpp)
Check 'for gen cpp exit 0' ($r.Code -eq 0) "$($r.Code) $($r.Out)"
$forText = Get-Content $forCpp -Raw
Check 'for gen cpp loop' ($forText -match 'for \(int i = 0; \(i < 5\); i = \(i \+ 1\)\)') $forText
$forObj = Join-Path $env:TEMP ('for_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.o')
& python -m ziglang c++ -std=c++11 -c -o $forObj $forCpp 2>&1 | Out-Null
Check 'for gen cpp compiles' ($LASTEXITCODE -eq 0) "$($LASTEXITCODE)"
Remove-Item $forCpp, $forObj -Force -ErrorAction SilentlyContinue

$forPy = Join-Path $env:TEMP ('for_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.py')
$r = Run @('gen', $forSrc, $kdb, 'py', $forPy)
Check 'for gen py exit 0' ($r.Code -eq 0) "$($r.Code) $($r.Out)"
$forPyText = Get-Content $forPy -Raw
Check 'for gen py while' ($forPyText -match 'while \(' -and $forPyText -match 'i = \(i \+ 1\)') $forPyText
& python -m py_compile $forPy 2>&1 | Out-Null
Check 'for gen py compiles' ($LASTEXITCODE -eq 0) "$($LASTEXITCODE)"
Remove-Item $forPy -Force -ErrorAction SilentlyContinue

$r = Run @('verify', $forSrc, $kdb, 'cpp')
Check 'for verify pass' ($r.Code -eq 0 -and $r.Out -match 'verify_result=pass') "$($r.Code) $($r.Out)"

$breakSrc = Join-Path $here 'samples\loop_break.cpp'
$r = Run @('parse', $breakSrc, $kdb)
Check 'break parse exit 0' ($r.Code -eq 0) "$($r.Code) $($r.Out)"
Check 'break AST Break' ($r.Out -match '(?m)^\s*Break\s*$') $r.Out
Check 'break AST Continue' ($r.Out -match '(?m)^\s*Continue\s*$') $r.Out
Check 'break parse errors=0' ($r.Out -match 'errors=0') $r.Out

$r = Run @('check', $breakSrc, $kdb)
Check 'break check exit 0' ($r.Code -eq 0) "$($r.Code) $($r.Out)"
Check 'break check sem_errors=0' ($r.Out -match 'sem_errors=0') $r.Out

$r = Run @('ir', $breakSrc, $kdb)
Check 'break ir break' ($r.Out -match 'ir:\s*break') $r.Out
Check 'break ir continue' ($r.Out -match 'ir:\s*continue') $r.Out

$breakCpp = Join-Path $env:TEMP ('break_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.cpp')
$r = Run @('gen', $breakSrc, $kdb, 'cpp', $breakCpp)
Check 'break gen cpp exit 0' ($r.Code -eq 0) "$($r.Code) $($r.Out)"
$breakText = Get-Content $breakCpp -Raw
Check 'break gen cpp break' ($breakText -match 'break;') $breakText
Check 'break gen cpp continue' ($breakText -match 'continue;') $breakText
$breakObj = Join-Path $env:TEMP ('break_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.o')
& python -m ziglang c++ -std=c++11 -c -o $breakObj $breakCpp 2>&1 | Out-Null
Check 'break gen cpp compiles' ($LASTEXITCODE -eq 0) "$($LASTEXITCODE)"
Remove-Item $breakCpp, $breakObj -Force -ErrorAction SilentlyContinue

$breakPy = Join-Path $env:TEMP ('break_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.py')
$r = Run @('gen', $breakSrc, $kdb, 'py', $breakPy)
Check 'break gen py exit 0' ($r.Code -eq 0) "$($r.Code) $($r.Out)"
$breakPyText = Get-Content $breakPy -Raw
Check 'break gen py keywords' ($breakPyText -match 'break' -and $breakPyText -match 'continue') $breakPyText
& python -m py_compile $breakPy 2>&1 | Out-Null
Check 'break gen py compiles' ($LASTEXITCODE -eq 0) "$($LASTEXITCODE)"
Remove-Item $breakPy -Force -ErrorAction SilentlyContinue

$r = Run @('verify', $breakSrc, $kdb, 'cpp')
Check 'break verify pass' ($r.Code -eq 0 -and $r.Out -match 'verify_result=pass') "$($r.Code) $($r.Out)"

& python (Join-Path $repoRoot 'ai\code-package\tools\doc_links_check.py') 2>&1 | Out-Null
Check 'doc links ok' ($LASTEXITCODE -eq 0) "$LASTEXITCODE"

$dwSrc = Join-Path $here 'samples\dowhile.cpp'
$r = Run @('parse', $dwSrc, $kdb)
Check 'dowhile parse exit 0' ($r.Code -eq 0) "$($r.Code) $($r.Out)"
Check 'dowhile AST node' ($r.Out -match '(?m)^\s*DoWhile\s*$') $r.Out
Check 'dowhile parse errors=0' ($r.Out -match 'errors=0') $r.Out

$r = Run @('check', $dwSrc, $kdb)
Check 'dowhile check exit 0' ($r.Code -eq 0) "$($r.Code) $($r.Out)"
Check 'dowhile check sem_errors=0' ($r.Out -match 'sem_errors=0') $r.Out

$r = Run @('ir', $dwSrc, $kdb)
Check 'dowhile ir node' ($r.Out -match 'ir:\s*dowhile') $r.Out

$dwCpp = Join-Path $env:TEMP ('dowhile_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.cpp')
$r = Run @('gen', $dwSrc, $kdb, 'cpp', $dwCpp)
Check 'dowhile gen cpp exit 0' ($r.Code -eq 0) "$($r.Code) $($r.Out)"
$dwText = Get-Content $dwCpp -Raw
Check 'dowhile gen cpp do' ($dwText -match 'do\s*\n' -and $dwText -match 'while \(') $dwText
$dwObj = Join-Path $env:TEMP ('dowhile_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.o')
& python -m ziglang c++ -std=c++11 -c -o $dwObj $dwCpp 2>&1 | Out-Null
Check 'dowhile gen cpp compiles' ($LASTEXITCODE -eq 0) "$($LASTEXITCODE)"
Remove-Item $dwCpp, $dwObj -Force -ErrorAction SilentlyContinue

$dwPy = Join-Path $env:TEMP ('dowhile_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.py')
$r = Run @('gen', $dwSrc, $kdb, 'py', $dwPy)
Check 'dowhile gen py exit 0' ($r.Code -eq 0) "$($r.Code) $($r.Out)"
$dwPyText = Get-Content $dwPy -Raw
Check 'dowhile gen py while-true' ($dwPyText -match 'while True:' -and $dwPyText -match 'break') $dwPyText
& python -m py_compile $dwPy 2>&1 | Out-Null
Check 'dowhile gen py compiles' ($LASTEXITCODE -eq 0) "$($LASTEXITCODE)"
Remove-Item $dwPy -Force -ErrorAction SilentlyContinue

$r = Run @('verify', $dwSrc, $kdb, 'cpp')
Check 'dowhile verify pass' ($r.Code -eq 0 -and $r.Out -match 'verify_result=pass') "$($r.Code) $($r.Out)"

& python (Join-Path $repoRoot 'ai\code-package\tools\capability_check.py') 2>&1 | Out-Null
Check 'capability matrix ok' ($LASTEXITCODE -eq 0) "$LASTEXITCODE"

$pyGood = Join-Path $here 'samples\py_good.py'
$pyBad = Join-Path $here 'samples\py_bad.py'
$r = Run @('parse', $pyGood, $pyKdb)
Check 'python parse exit 0' ($r.Code -eq 0) "$($r.Code) $($r.Out)"
Check 'python parse def' ($r.Out -match 'FunctionDecl def add') $r.Out
Check 'python parse param' ($r.Out -match 'Param a') $r.Out
Check 'python parse If' ($r.Out -match '(?m)^\s*If\s*$') $r.Out
Check 'python parse While' ($r.Out -match '(?m)^\s*While\s*$') $r.Out
Check 'python parse ForIn' ($r.Out -match 'ForIn i') $r.Out
Check 'python parse Return' ($r.Out -match '(?m)^\s*Return\s*$') $r.Out
Check 'python parse errors=0' ($r.Out -match 'errors=0') $r.Out

$r = Run @('ir', $pyGood, $pyKdb)
Check 'python ir def' ($r.Out -match 'ir:\s*func def add') $r.Out
Check 'python ir forin' ($r.Out -match 'ir:\s*forin i') $r.Out
Check 'python ir while' ($r.Out -match 'ir:\s*while') $r.Out

$r = Run @('parse', $pyBad, $pyKdb)
Check 'python bad parse exit 1' ($r.Code -eq 1 -and $r.Out -match 'error:') "$($r.Code) $($r.Out)"

$r = Run @('check', $pyGood, $pyKdb)
Check 'python check exit 0' ($r.Code -eq 0) "$($r.Code) $($r.Out)"
Check 'python check sem_errors=0' ($r.Out -match 'sem_errors=0') $r.Out

$r = Run @('check', (Join-Path $here 'samples\py_undeclared.py'), $pyKdb)
Check 'python undeclared detected' ($r.Code -eq 1 -and $r.Out -match 'undeclared y') "$($r.Code) $($r.Out)"
Check 'python sem stats undeclared' ($r.Out -match 'sem_stats .*undeclared=1') $r.Out

$pyGen = Join-Path $env:TEMP ('pygen_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.py')
$r = Run @('gen', $pyGood, $pyKdb, 'py', $pyGen)
Check 'python gen py exit 0' ($r.Code -eq 0) "$($r.Code) $($r.Out)"
$pyGenText = Get-Content $pyGen -Raw
Check 'python gen py def' ($pyGenText -match 'def add\(a, b\):') $pyGenText
Check 'python gen py forin' ($pyGenText -match 'for i in') $pyGenText
& python -m py_compile $pyGen 2>&1 | Out-Null
Check 'python gen py compiles' ($LASTEXITCODE -eq 0) "$($LASTEXITCODE)"
Remove-Item $pyGen -Force -ErrorAction SilentlyContinue

$r = Run @('verify', $pyGood, $pyKdb, 'py')
Check 'python verify py pass' ($r.Code -eq 0 -and $r.Out -match 'verify_result=pass') "$($r.Code) $($r.Out)"

$r = Run @('gen', $pyGood, $pyKdb, 'cpp')
Check 'python gen cpp rejected' ($r.Code -eq 1 -and $r.Out -match 'python source requires py target') "$($r.Code) $($r.Out)"

$pyInline = Join-Path $here 'samples\py_inline.py'
$r = Run @('parse', $pyInline, $pyKdb)
Check 'python inline suite parse exit 0' ($r.Code -eq 0) "$($r.Code) $($r.Out)"
Check 'python inline suite errors=0' ($r.Out -match 'errors=0') $r.Out
Check 'python inline suite If' ($r.Out -match '(?m)^\s*If\s*$') $r.Out
Check 'python inline suite Return' ($r.Out -match '(?m)^\s*Return\s*$') $r.Out

$pyMulti = Join-Path $here 'samples\py_multiline.py'
$r = Run @('parse', $pyMulti, $pyKdb)
Check 'python multiline parse exit 0' ($r.Code -eq 0) "$($r.Code) $($r.Out)"
Check 'python multiline errors=0' ($r.Out -match 'errors=0') $r.Out
Check 'python multiline Call' ($r.Out -match 'Call add') $r.Out
Check 'python multiline args' ($r.Out -match 'Number 2') $r.Out
$r = Run @('tokenize', (Join-Path $here 'samples\py_unclosed.py'), $pyKdb)
Check 'python unclosed bracket error' ($r.Out -match 'unclosed bracket') $r.Out

$swSrc = Join-Path $here 'samples\switch.cpp'
$r = Run @('parse', $swSrc, $kdb)
Check 'switch parse exit 0' ($r.Code -eq 0) "$($r.Code) $($r.Out)"
Check 'switch AST Switch' ($r.Out -match '(?m)^\s*Switch\s*$') $r.Out
Check 'switch AST Case' ($r.Out -match '(?m)^\s*Case\s*$') $r.Out
Check 'switch AST Default' ($r.Out -match '(?m)^\s*Default\s*$') $r.Out
Check 'switch parse errors=0' ($r.Out -match 'errors=0') $r.Out

$r = Run @('check', $swSrc, $kdb)
Check 'switch check exit 0' ($r.Code -eq 0) "$($r.Code) $($r.Out)"
Check 'switch check sem_errors=0' ($r.Out -match 'sem_errors=0') $r.Out

$r = Run @('ir', $swSrc, $kdb)
Check 'switch ir switch' ($r.Out -match 'ir:\s*switch') $r.Out
Check 'switch ir case' ($r.Out -match 'ir:\s*case') $r.Out

$swCpp = Join-Path $env:TEMP ('switch_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.cpp')
$r = Run @('gen', $swSrc, $kdb, 'cpp', $swCpp)
Check 'switch gen cpp exit 0' ($r.Code -eq 0) "$($r.Code) $($r.Out)"
$swText = Get-Content $swCpp -Raw
Check 'switch gen cpp content' ($swText -match 'switch \(x\)' -and $swText -match 'case 1:') $swText
$swObj = Join-Path $env:TEMP ('switch_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.o')
& python -m ziglang c++ -std=c++11 -c -o $swObj $swCpp 2>&1 | Out-Null
Check 'switch gen cpp compiles' ($LASTEXITCODE -eq 0) "$($LASTEXITCODE)"
Remove-Item $swCpp, $swObj -Force -ErrorAction SilentlyContinue

$r = Run @('gen', $swSrc, $kdb, 'py')
Check 'switch gen py rejected' ($r.Code -eq 1 -and $r.Out -match 'switch is not supported for py') "$($r.Code) $($r.Out)"

$r = Run @('verify', $swSrc, $kdb, 'cpp')
Check 'switch verify pass' ($r.Code -eq 0 -and $r.Out -match 'verify_result=pass') "$($r.Code) $($r.Out)"

$stSrc = Join-Path $here 'samples\sample.cpp'
$st0 = Join-Path $env:TEMP ('style0_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.cpp')
$st1 = Join-Path $env:TEMP ('style1_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.cpp')
$r = Run @('gen', $stSrc, $kdb, 'cpp', $st0, '0')
Check 'gen style 0 exit 0' ($r.Code -eq 0) "$($r.Code) $($r.Out)"
$r = Run @('gen', $stSrc, $kdb, 'cpp', $st1, '1')
Check 'gen style 1 exit 0' ($r.Code -eq 0) "$($r.Code) $($r.Out)"
Check 'gen styles differ' ((Get-Content $st0 -Raw) -ne (Get-Content $st1 -Raw)) 'same output'
$stObj = Join-Path $env:TEMP ('style_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.o')
& python -m ziglang c++ -std=c++11 -c -o $stObj $st1 2>&1 | Out-Null
Check 'gen style 1 compiles' ($LASTEXITCODE -eq 0) "$($LASTEXITCODE)"
Remove-Item $st0, $st1, $stObj -Force -ErrorAction SilentlyContinue
$r = Run @('gen', $stSrc, $kdb, 'cpp', (Join-Path $env:TEMP 'bad_style.cpp'), '9')
Check 'gen bad style fails' ($r.Code -eq 1 -and $r.Out -match 'unsupported style') "$($r.Code) $($r.Out)"

$tkSrc = Join-Path $here 'samples\sample.cpp'
$r = Run @('tokenize', $tkSrc, $kdb)
Check 'tokenize stats line' ($r.Out -match 'token_stats keyword=') $r.Out
Check 'tokenize stats no errors' ($r.Out -match 'token_stats .*error=0') $r.Out
$tk = [regex]::Match($r.Out, 'tokens=(\d+)')
$st = [regex]::Match($r.Out, 'total=(\d+)')
Check 'tokenize stats total matches' ($tk.Success -and $st.Success -and $tk.Groups[1].Value -eq $st.Groups[1].Value) $r.Out

$r = Run @('tokenize', (Join-Path $here 'samples\py_good.py'), $pyKdb)
$kw = [regex]::Match($r.Out, 'token_stats keyword=(\d+)')
Check 'tokenize stats python keywords' ($kw.Success -and [int]$kw.Groups[1].Value -ge 8) $r.Out
Check 'tokenize stats python indent' ($r.Out -match 'indent=[1-9]') $r.Out

$badTok = Join-Path $env:TEMP ('tok_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.cpp')
Set-Content -Path $badTok -Value '@@' -Encoding utf8
$r = Run @('tokenize', $badTok, $kdb)
Check 'tokenize stats error count' ($r.Out -match 'token_stats .*error=[1-9]') $r.Out
Remove-Item $badTok -Force -ErrorAction SilentlyContinue


$optSrc = Join-Path $here 'samples\optimize.cpp'
$r = Run @('opt', $optSrc, $kdb)
Check 'opt exit 0' ($r.Code -eq 0) "$($r.Code) $($r.Out)"
Check 'opt stats folded' ($r.Out -match 'opt_stats folded=[1-9]') $r.Out
Check 'opt stats if_removed' ($r.Out -match 'opt_stats .*if_removed=[1-9]') $r.Out
Check 'opt stats identities' ($r.Out -match 'opt_stats .*identities=[1-9]') $r.Out
$mb=[regex]::Match($r.Out,'nodes_before=(\d+)'); $ma=[regex]::Match($r.Out,'nodes_after=(\d+)')
Check 'opt stats nodes reduced' ($mb.Success -and $ma.Success -and [int]$ma.Groups[1].Value -lt [int]$mb.Groups[1].Value) $r.Out

$optCpp = Join-Path $env:TEMP ('opt_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.cpp')
$r = Run @('opt', $optSrc, $kdb, 'cpp', $optCpp)
Check 'opt gen cpp exit 0' ($r.Code -eq 0) "$($r.Code) $($r.Out)"
$optText = Get-Content $optCpp -Raw
Check 'opt gen cpp folded' ($optText -match 'int x = 5;') $optText
Check 'opt gen cpp no if' (-not ($optText -match 'if \(')) $optText
$optObj = Join-Path $env:TEMP ('opt_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.o')
& python -m ziglang c++ -std=c++11 -c -o $optObj $optCpp 2>&1 | Out-Null
Check 'opt gen cpp compiles' ($LASTEXITCODE -eq 0) "$($LASTEXITCODE)"
Remove-Item $optCpp, $optObj -Force -ErrorAction SilentlyContinue


$deadSrc = Join-Path $here 'samples\deadcode.cpp'
$r = Run @('opt', $deadSrc, $kdb)
Check 'deadcode opt exit 0' ($r.Code -eq 0) "$($r.Code) $($r.Out)"
Check 'deadcode dead_removed' ($r.Out -match 'dead_removed=[1-9]') $r.Out
Check 'deadcode folded' ($r.Out -match 'folded=[1-9]') $r.Out
$deadCpp = Join-Path $env:TEMP ('dead_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.cpp')
$r = Run @('opt', $deadSrc, $kdb, 'cpp', $deadCpp)
Check 'deadcode gen exit 0' ($r.Code -eq 0) "$($r.Code) $($r.Out)"
$deadText = Get-Content $deadCpp -Raw
Check 'deadcode gen folded x' ($deadText -match 'int x = 4;') $deadText
Check 'deadcode gen unreachable removed' (-not ($deadText -match 'a = 9')) $deadText
$deadObj = Join-Path $env:TEMP ('dead_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.o')
& python -m ziglang c++ -std=c++11 -c -o $deadObj $deadCpp 2>&1 | Out-Null
Check 'deadcode gen compiles' ($LASTEXITCODE -eq 0) "$($LASTEXITCODE)"
Remove-Item $deadCpp, $deadObj -Force -ErrorAction SilentlyContinue

$r = Run @('opt', $optSrc, $kdb)
Check 'opt rules line' ($r.Out -match 'opt_rules const_fold=') $r.Out
Check 'opt rule mul_one' ($r.Out -match 'opt_rules .*mul_one=[1-9]') $r.Out
Check 'opt rule add_zero' ($r.Out -match 'opt_rules .*add_zero=[1-9]') $r.Out
Check 'opt rule if_const' ($r.Out -match 'opt_rules .*if_const=[1-9]') $r.Out
Check 'opt rule const_fold' ($r.Out -match 'opt_rules const_fold=[1-9]') $r.Out
$r = Run @('opt', (Join-Path $here 'samples\deadcode.cpp'), $kdb)
Check 'opt rule dead_after_term' ($r.Out -match 'opt_rules .*dead_after_term=[1-9]') $r.Out
& python (Join-Path $repoRoot 'ai\code-package\tools\opt_rules_check.py') 2>&1 | Out-Null
Check 'opt rules check ok' ($LASTEXITCODE -eq 0) "$LASTEXITCODE"
$env:CODE_OPT_RULES = 'const_fold'
$r = Run @('opt', $optSrc, $kdb)
Check 'opt filter const only' ($r.Out -match 'opt_rules const_fold=[1-9]' -and $r.Out -match 'opt_rules .*mul_one=0' -and $r.Out -match 'opt_rules .*if_const=0') $r.Out
$env:CODE_OPT_RULES = 'bogus_rule'
$r = Run @('opt', $optSrc, $kdb)
Check 'opt unknown rule fails' ($r.Code -ne 0 -and $r.Out -match 'unknown opt rule') "$($r.Code) $($r.Out)"
Remove-Item Env:CODE_OPT_RULES -ErrorAction SilentlyContinue
$auditOut = & python (Join-Path $repoRoot 'ai\code-package\tools\package_class_audit.py') 2>&1 | Out-String
Check 'package class audit ok' ($LASTEXITCODE -eq 0 -and $auditOut -match 'package_class_audit=ok') $auditOut
Check 'package class audit classes' ($auditOut -match 'classes=[1-9]') $auditOut
$ruleJson = Join-Path $env:TEMP ('opt_rules_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.json')
$ruleKdb = Join-Path $env:TEMP ('opt_rules_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.kdb')
& python (Join-Path $repoRoot 'ai\code-package\tools\opt_rules_export.py') --json $ruleJson --kdb $ruleKdb 2>&1 | Out-Null
Check 'opt rules export ok' ($LASTEXITCODE -eq 0 -and (Test-Path $ruleJson) -and (Test-Path $ruleKdb)) "$LASTEXITCODE"
$ruleText = Get-Content $ruleJson -Raw
Check 'opt rules export content' ($ruleText -match 'const_fold' -and $ruleText -match '"rules"') $ruleText
$env:CODE_OPT_RULE_FILE = $ruleJson
$r = Run @('opt', $optSrc, $kdb)
Check 'opt rule file all enabled' ($r.Out -match 'opt_rules const_fold=[1-9]' -and $r.Out -match 'opt_rules .*mul_one=[1-9]') $r.Out
$filterJson = Join-Path $env:TEMP ('opt_filter_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.json')
Set-Content -Path $filterJson -Value '{"rules":[{"code":"const_fold","enabled":1},{"code":"mul_one","enabled":0}]}' -Encoding utf8
$env:CODE_OPT_RULE_FILE = $filterJson
$r = Run @('opt', $optSrc, $kdb)
Check 'opt rule file filter' ($r.Out -match 'opt_rules const_fold=[1-9]' -and $r.Out -match 'opt_rules .*mul_one=0') $r.Out
$env:CODE_OPT_RULE_FILE = (Join-Path $env:TEMP 'missing_opt_rules.json')
$r = Run @('opt', $optSrc, $kdb)
Check 'opt rule file missing fails' ($r.Code -ne 0 -and $r.Out -match 'can not open opt rule file') "$($r.Code) $($r.Out)"
Remove-Item Env:CODE_OPT_RULE_FILE -ErrorAction SilentlyContinue
Remove-Item $ruleJson, $ruleKdb, $filterJson -Force -ErrorAction SilentlyContinue
& python (Join-Path $repoRoot 'ai\code-package\tools\preprocess_check.py') 2>&1 | Out-Null
Check 'object platform guard check' ($LASTEXITCODE -eq 0) "$LASTEXITCODE"
$profileSql = Join-Path $env:TEMP ('pkg_profile_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.sql')
& python (Join-Path $repoRoot 'ai\code-package\tools\package_profile_import.py') --sql $profileSql 2>&1 | Out-Null
Check 'package profile import ok' ($LASTEXITCODE -eq 0 -and (Test-Path $profileSql)) "$LASTEXITCODE"
$profileText = Get-Content $profileSql -Raw
Check 'package profile rows' (($profileText | Select-String -Pattern "\('" -AllMatches).Matches.Count -ge 100) 'row count'
Check 'package profile content' ($profileText -match "'math'" -and $profileText -match "'code'") 'missing package'
Remove-Item $profileSql -Force -ErrorAction SilentlyContinue
$treeCpp = Join-Path $here 'samples\tree_sample.cpp'
$treeJson = Join-Path $env:TEMP ('tree_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.json')
$r = Run @('tree', $treeCpp, $kdb, 'cpp', $treeJson)
Check 'tree cpp exit 0' ($r.Code -eq 0) "$($r.Code) $($r.Out)"
Check 'tree cpp stats' ($r.Out -match 'tree_language=cpp .*tree_classes=1 .*tree_functions=1 .*tree_variables=3 .*tree_parameters=2') $r.Out
Check 'tree cpp class node' ($r.Out -match 'Class Demo') $r.Out
Check 'tree cpp function node' ($r.Out -match 'Function add') $r.Out
Check 'tree cpp json file' (Test-Path $treeJson) $treeJson
& python -c "import json,sys; d=json.load(open(sys.argv[1],encoding='utf-8')); assert d['language']=='cpp' and len(d['nodes'])>=8" $treeJson 2>&1 | Out-Null
Check 'tree cpp json valid' ($LASTEXITCODE -eq 0) "$LASTEXITCODE"
Remove-Item $treeJson -Force -ErrorAction SilentlyContinue

$r = Run @('tree', (Join-Path $here 'samples\tree_sample.java'), (Join-Path $here 'knowledge\java.kdb'))
Check 'tree java stats' ($r.Code -eq 0 -and $r.Out -match 'tree_language=java .*tree_classes=1 .*tree_functions=1 .*tree_parameters=2') "$($r.Code) $($r.Out)"
$r = Run @('tree', (Join-Path $here 'samples\tree_sample.php'), (Join-Path $here 'knowledge\php.kdb'))
Check 'tree php stats' ($r.Code -eq 0 -and $r.Out -match 'tree_language=php .*tree_classes=1 .*tree_functions=1 .*tree_variables=2 .*tree_parameters=2') "$($r.Code) $($r.Out)"
Check 'tree php dollar vars' ($r.Out -match 'Variable \$count' -and $r.Out -match 'Variable \$sum') $r.Out
$r = Run @('tree', (Join-Path $here 'samples\tree_sample.py'), (Join-Path $here 'knowledge\py.kdb'))
Check 'tree python stats' ($r.Code -eq 0 -and $r.Out -match 'tree_language=python .*tree_classes=1 .*tree_functions=1 .*tree_variables=2 .*tree_parameters=3') "$($r.Code) $($r.Out)"
$r = Run @('tree', (Join-Path $here 'samples\no_such_tree.cpp'), $kdb)
Check 'tree missing file fails' ($r.Code -ne 0 -and $r.Out -match 'can not open') "$($r.Code) $($r.Out)"
$r = Run @('tree', (Join-Path $here 'samples\tree_sample.js'), $kdb)
Check 'tree js stats' ($r.Code -eq 0 -and $r.Out -match 'tree_language=javascript .*tree_classes=1 .*tree_functions=2 .*tree_variables=1') "$($r.Code) $($r.Out)"
Check 'tree js constructor' ($r.Out -match 'Function constructor') $r.Out
$r = Run @('tree', (Join-Path $here 'samples\tree_sample.go'), $kdb)
Check 'tree go stats' ($r.Code -eq 0 -and $r.Out -match 'tree_language=go .*tree_classes=1 .*tree_functions=1 .*tree_variables=2 .*tree_parameters=2') "$($r.Code) $($r.Out)"
Check 'tree go type' ($r.Out -match 'Type Demo') $r.Out
Check 'tree go field' ($r.Out -match 'Variable count : int') $r.Out
$r = Run @('tree', (Join-Path $here 'samples\tree_sample.rs'), $kdb)
Check 'tree rust stats' ($r.Code -eq 0 -and $r.Out -match 'tree_language=rust .*tree_classes=2 .*tree_functions=1 .*tree_variables=2') "$($r.Code) $($r.Out)"
Check 'tree rust impl' ($r.Out -match 'Impl Demo') $r.Out
$profFile = Join-Path $here 'knowledge\lang_profile.kdb'
$env:CODE_LANG_PROFILE = $profFile
$r = Run @('tree', (Join-Path $here 'samples\tree_sample.js'), $kdb)
Check 'tree profile file js' ($r.Code -eq 0 -and $r.Out -match 'tree_language=javascript .*tree_classes=1 .*tree_functions=2') "$($r.Code) $($r.Out)"
$customSrc = Join-Path $env:TEMP ('langx_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.demo')
$customProf = Join-Path $env:TEMP ('langx_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.kdb')
Set-Content -Path $customSrc -Value @('klass Foo {', '	zw y;', '}') -Encoding utf8
Set-Content -Path $customProf -Value 'profile langx 0 class=klass type=zw control=when' -Encoding utf8
$env:CODE_LANG_PROFILE = $customProf
$r = Run @('tree', $customSrc, $kdb, 'langx')
Check 'tree custom profile' ($r.Code -eq 0 -and $r.Out -match 'Class Foo' -and $r.Out -match 'Variable y') "$($r.Code) $($r.Out)"
Remove-Item Env:CODE_LANG_PROFILE -ErrorAction SilentlyContinue
Remove-Item $customSrc, $customProf -Force -ErrorAction SilentlyContinue
& python (Join-Path $repoRoot 'ai\code-package\tools\lang_profile_check.py') 2>&1 | Out-Null
Check 'lang profile check ok' ($LASTEXITCODE -eq 0) "$LASTEXITCODE"
$r = Run @('tree_find', $treeCpp, $kdb, 'Function', 'add')
Check 'tree find function' ($r.Code -eq 0 -and $r.Out -match 'tree_find=ok matches=1') "$($r.Code) $($r.Out)"
Check 'tree find path' ($r.Out -match 'Class Demo/Function add') $r.Out
$r = Run @('tree_find', $treeCpp, $kdb, 'Function', 'zzz')
Check 'tree find missing' ($r.Code -ne 0 -and $r.Out -match 'tree_find=none') "$($r.Code) $($r.Out)"
$treeJson2 = Join-Path $env:TEMP ('tree2_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.json')
$countFile = Join-Path $env:TEMP ('tree2_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.txt')
$r = Run @('tree', $treeCpp, $kdb, 'cpp', $treeJson2)
& python -c "import json,sys; d=json.load(open(sys.argv[1],encoding='utf-8')); assert d.get('schema')=='code_tree/1'; assert any(n.get('path')=='Module module/Class Demo/Function add' for n in d['nodes']); open(sys.argv[2],'w').write(str(len(d['nodes'])))" $treeJson2 $countFile 2>&1 | Out-Null
Check 'tree json schema path' ($LASTEXITCODE -eq 0) "$LASTEXITCODE"
$nodeCount = [int](Get-Content $countFile)
$treeSql = Join-Path $env:TEMP ('tree2_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.sql')
& python (Join-Path $repoRoot 'ai\code-package\tools\tree_import.py') --json $treeJson2 --file 'samples/tree_sample.cpp' --sql $treeSql 2>&1 | Out-Null
Check 'tree import ok' ($LASTEXITCODE -eq 0 -and (Test-Path $treeSql)) "$LASTEXITCODE"
$treeSqlText = Get-Content $treeSql -Raw
$rowCount = ($treeSqlText -split "`n" | Where-Object { $_ -match "^  \('" }).Count
Check 'tree import rows' ($rowCount -eq $nodeCount) "rows=$rowCount nodes=$nodeCount"
Check 'tree import content' ($treeSqlText -match "'Function','add'" -and $treeSqlText -match "'Class','Demo'") 'content'
Remove-Item $treeJson2, $treeSql, $countFile -Force -ErrorAction SilentlyContinue
$r = Run @('tree_find', $treeCpp, $kdb, 'Function', 'ad')
Check 'tree find contains' ($r.Code -eq 0 -and $r.Out -match 'tree_find=ok matches=1 mode=contains') "$($r.Code) $($r.Out)"
& python (Join-Path $repoRoot 'ai\code-package\tools\tree_stats_check.py') 2>&1 | Out-Null
Check 'tree stats check ok' ($LASTEXITCODE -eq 0) "$LASTEXITCODE"
$env:CODE_TREE_FIND_MAX = '1'
$r = Run @('tree_find', $treeCpp, $kdb, 'Variable')
Check 'tree find max' ($r.Code -eq 0 -and $r.Out -match 'tree_find=ok matches=1 mode=exact' -and $r.Out -match 'total=3') $r.Out
Remove-Item Env:CODE_TREE_FIND_MAX -ErrorAction SilentlyContinue
$hitsJson = Join-Path $env:TEMP ('hits_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.json')
$env:CODE_TREE_FIND_JSON = $hitsJson
$r = Run @('tree_find', $treeCpp, $kdb, 'Function', 'add')
Check 'tree find json ok' ($r.Code -eq 0 -and $r.Out -match 'tree_find_json=.*hits=1') $r.Out
& python -c "import json,sys; d=json.load(open(sys.argv[1],encoding='utf-8')); assert d.get('schema')=='code_tree_hits/1'; assert len(d['hits'])==1; assert d['hits'][0]['name']=='add'" $hitsJson 2>&1 | Out-Null
Check 'tree find json valid' ($LASTEXITCODE -eq 0) "$LASTEXITCODE"
Remove-Item Env:CODE_TREE_FIND_JSON -ErrorAction SilentlyContinue
Remove-Item $hitsJson -Force -ErrorAction SilentlyContinue
$profileSql = Join-Path $env:TEMP ('profile_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.sql')
$treeProfileJson = Join-Path $env:TEMP ('tp_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.json')
$r = Run @('tree', $treeCpp, $kdb, 'cpp', $treeProfileJson)
& python (Join-Path $repoRoot 'ai\code-package\tools\tree_profile_link.py') --json $treeProfileJson --package code --sql $profileSql 2>&1 | Out-Null
Check 'tree profile link ok' ($LASTEXITCODE -eq 0 -and (Test-Path $profileSql)) "$LASTEXITCODE"
$profileSqlText = Get-Content $profileSql -Raw
Check 'tree profile link sql' ($profileSqlText -match "'code'" -and $profileSqlText -match 'tree_functions=1' -and $profileSqlText -match 'tree_variables=3') 'sql'
& python (Join-Path $repoRoot 'ai\code-package\tools\tree_profile_check.py') 2>&1 | Out-Null
Check 'tree profile check ok' ($LASTEXITCODE -eq 0) "$LASTEXITCODE"
Remove-Item $profileSql, $treeProfileJson -Force -ErrorAction SilentlyContinue
# P73: code_tree command line help
$r = Run @('help')
Check 'help exit 0' ($r.Code -eq 0 -and $r.Out -match 'Usage:code_cli.exe <command>') "$($r.Code) $($r.Out)"
Check 'help lists tree' ($r.Out -match 'tree :tree <source_file>') $r.Out
Check 'help topics' ($r.Out -match 'Help topics:help \| help tree \| help tree_find') $r.Out
$r = Run @('help', 'tree')
Check 'help tree usage' ($r.Code -eq 0 -and $r.Out -match 'Usage:code_cli.exe tree <source_file>') "$($r.Code) $($r.Out)"
Check 'help tree env' ($r.Out -match 'CODE_TREE_FIND_MAX' -and $r.Out -match 'CODE_TREE_FIND_JSON') $r.Out
$r = Run @('help', 'tree_find')
Check 'help tree_find usage' ($r.Code -eq 0 -and $r.Out -match 'Usage:code_cli.exe tree_find') "$($r.Code) $($r.Out)"
$r = Run @('help', 'no_such_topic')
Check 'help unknown topic fails' ($r.Code -ne 0 -and $r.Out -match 'Error:unknown help topic') "$($r.Code) $($r.Out)"
$r = Run @('tree', '--help')
Check 'tree --help exit 0' ($r.Code -eq 0 -and $r.Out -match 'Usage:code_cli.exe tree <source_file>') "$($r.Code) $($r.Out)"
$r = Run @('tree', 'help')
Check 'tree help exit 0' ($r.Code -eq 0 -and $r.Out -match 'Usage:code_cli.exe tree_find') "$($r.Code) $($r.Out)"
$r = Run @('tree_find', '-h')
Check 'tree_find -h exit 0' ($r.Code -eq 0 -and $r.Out -match 'Usage:code_cli.exe tree_find') "$($r.Code) $($r.Out)"
$r = Run @('tree')
Check 'tree no source shows help' ($r.Code -ne 0 -and $r.Out -match 'Error:tree needs a <source_file>' -and $r.Out -match 'Usage:code_cli.exe tree') "$($r.Code) $($r.Out)"
$r = Run @('tree_find', $treeCpp, $kdb)
Check 'tree_find no kind shows help' ($r.Code -ne 0 -and $r.Out -match 'Error:tree_find needs a <kind>' -and $r.Out -match 'Usage:code_cli.exe tree') "$($r.Code) $($r.Out)"
$r = Run @('tree', (Join-Path $here 'samples\no_such_tree.cpp'), $kdb)
Check 'tree failure hint help' ($r.Code -ne 0 -and $r.Out -match 'Hint:code_cli.exe help tree') "$($r.Code) $($r.Out)"
$helpFile = Join-Path $here 'knowledge\help_text.kdb'
$env:CODE_HELP_FILE = $helpFile
$r = Run @('help')
Check 'help data general' ($r.Code -eq 0 -and $r.Out -match 'help <topic>') "$($r.Code) $($r.Out)"
$r = Run @('help', 'tree')
Check 'help data tree' ($r.Code -eq 0 -and $r.Out -match 'data-driven help') "$($r.Code) $($r.Out)"
$r = Run @('help', 'opt')
Check 'help data opt' ($r.Code -eq 0 -and $r.Out -match 'rule pipeline') "$($r.Code) $($r.Out)"
$r = Run @('opt', '--help')
Check 'opt help' ($r.Code -eq 0 -and $r.Out -match 'rule pipeline') "$($r.Code) $($r.Out)"
$r = Run @('scan', '--help')
Check 'scan help' ($r.Code -eq 0 -and $r.Out -match 'token totals') "$($r.Code) $($r.Out)"
$r = Run @('gen', '--help')
Check 'gen help' ($r.Code -eq 0 -and $r.Out -match 'generate code') "$($r.Code) $($r.Out)"
$r = Run @('verify', '--help')
Check 'verify help' ($r.Code -eq 0 -and $r.Out -match 'process-isolated verify') "$($r.Code) $($r.Out)"
$r = Run @('debug', '--help')
Check 'debug help' ($r.Code -eq 0 -and $r.Out -match 'semantic/verify trace') "$($r.Code) $($r.Out)"
Remove-Item Env:CODE_HELP_FILE -ErrorAction SilentlyContinue
& python (Join-Path $repoRoot 'ai\code-package\tools\help_text_check.py') 2>&1 | Out-Null
Check 'help text check ok' ($LASTEXITCODE -eq 0) "$LASTEXITCODE"
$env:CODE_HELP_FILE = (Join-Path $here 'knowledge\help_text.kdb')
$helpJson = Join-Path $env:TEMP ('help_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.json')
$r = Run @('help', '--json')
Check 'help json ok' ($r.Code -eq 0 -and $r.Out -match 'help_text/1') "$($r.Code) $($r.Out)"
$r.Out | Set-Content -Path $helpJson -Encoding utf8
& python -c "import json,sys; d=json.load(open(sys.argv[1],encoding='utf-8-sig')); assert d.get('schema')=='help_text/1'; assert len(d['topics'])>=8" $helpJson 2>&1 | Out-Null
Check 'help json valid' ($LASTEXITCODE -eq 0) "$LASTEXITCODE"
Remove-Item $helpJson -Force -ErrorAction SilentlyContinue
$r = Run @('help', 'all')
Check 'help all topics' ($r.Code -eq 0 -and $r.Out -match 'topic: opt' -and $r.Out -match 'topic: tree') "$($r.Code) $($r.Out)"
Remove-Item Env:CODE_HELP_FILE -ErrorAction SilentlyContinue
& python (Join-Path $repoRoot 'ai\code-package\tools\tree_languages_check.py') 2>&1 | Out-Null
Check 'tree languages check ok' ($LASTEXITCODE -eq 0) "$LASTEXITCODE"
$r = Run @('parse', $src, $kdb)
Check 'parse ast positioned' ($r.Code -eq 0 -and $r.Out -match 'ast_positioned=[1-9]') "$($r.Code) $($r.Out)"
$optRangeSrc = Join-Path $here 'samples\opt_range.cpp'
$r = Run @('opt', $optRangeSrc, $kdb)
Check 'opt range default' ($r.Code -eq 0 -and $r.Out -match 'opt_stats folded=2' -and $r.Out -match 'opt_range first=0 last=0') "$($r.Code) $($r.Out)"
$env:CODE_OPT_RANGE = '4:6'
$r = Run @('opt', $optRangeSrc, $kdb)
Check 'opt range filter' ($r.Code -eq 0 -and $r.Out -match 'opt_stats folded=1' -and $r.Out -match 'opt_range first=4 last=6') "$($r.Code) $($r.Out)"
$env:CODE_OPT_RANGE = 'abc'
$r = Run @('opt', $optRangeSrc, $kdb)
Check 'opt range invalid' ($r.Code -ne 0 -and $r.Out -match 'invalid CODE_OPT_RANGE') "$($r.Code) $($r.Out)"
Remove-Item Env:CODE_OPT_RANGE -ErrorAction SilentlyContinue
$treeOptTool = Join-Path $repoRoot 'ai\code-package\tools\tree_opt.py'
$out = & python $treeOptTool --cli $exe --src $optRangeSrc --kdb $kdb --kind Function --name inside --span 3 2>&1 | Out-String
Check 'tree opt tool ok' ($LASTEXITCODE -eq 0 -and $out -match 'tree_opt=ok line=4\.\.6' -and $out -match 'folded=1') $out
$out = & python $treeOptTool --cli $exe --src $treeCpp --kdb $kdb --kind Function --name zzz 2>&1 | Out-String
Check 'tree opt tool no match' ($LASTEXITCODE -ne 0 -and $out -match 'tree_opt_error') $out
$r = Run @('parse', $treeCpp, $kdb)
Check 'parse class source ok' ($r.Code -eq 0 -and $r.Out -match 'ClassDecl') "$($r.Code) $($r.Out)"
$out = & python $treeOptTool --cli $exe --src $treeCpp --kdb $kdb --kind Function --name add --span 3 2>&1 | Out-String
Check 'tree opt class source ok' ($LASTEXITCODE -eq 0 -and $out -match 'tree_opt=ok line=5\.\.7') $out
$r = Run @('tree', (Join-Path $here 'samples\tree_arrow.js'), $kdb)
Check 'tree js arrow' ($r.Code -eq 0 -and $r.Out -match 'Function add' -and $r.Out -match 'tree_functions=3') "$($r.Code) $($r.Out)"
$r = Run @('tree', (Join-Path $here 'samples\tree_go_var.go'), $kdb)
Check 'tree go var' ($r.Code -eq 0 -and $r.Out -match 'Variable count : int' -and $r.Out -match 'Function total') "$($r.Code) $($r.Out)"
$r = Run @('tree', (Join-Path $here 'samples\tree_decorator.py'), (Join-Path $here 'knowledge\py.kdb'))
Check 'tree python decorator' ($r.Code -eq 0 -and ([regex]::Matches($r.Out,'Decorator')).Count -ge 2 -and $r.Out -match 'Class Demo' -and $r.Out -match 'Function hello') "$($r.Code) $($r.Out)"
$treeQueryJson = Join-Path $env:TEMP ('tq_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.json')
$r = Run @('tree', $treeCpp, $kdb, 'cpp', $treeQueryJson)
$treeQueryTool = Join-Path $repoRoot 'ai\code-package\tools\tree_query.py'
$out = & python $treeQueryTool --json $treeQueryJson --kind Function --name add 2>&1 | Out-String
Check 'tree query kind name' ($LASTEXITCODE -eq 0 -and $out -match 'tree_query=ok matches=1' -and $out -match 'Function add') $out
$out = & python $treeQueryTool --json $treeQueryJson --path 'Module module/Class Demo' 2>&1 | Out-String
Check 'tree query path' ($LASTEXITCODE -eq 0 -and $out -match 'tree_query=ok matches=') $out
$out = & python $treeQueryTool --json $treeQueryJson --name zzz 2>&1 | Out-String
Check 'tree query none' ($LASTEXITCODE -ne 0 -and $out -match 'tree_query=none') $out
Remove-Item $treeQueryJson -Force -ErrorAction SilentlyContinue
$optRunSql = Join-Path $env:TEMP ('opt_run_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.sql')
$optImportTool = Join-Path $repoRoot 'ai\code-package\tools\opt_stats_import.py'
& python $optImportTool --cli $exe --src (Join-Path $here 'samples\optimize.cpp') --kdb $kdb --source optimize.cpp --sql $optRunSql 2>&1 | Out-Null
Check 'opt run import ok' ($LASTEXITCODE -eq 0 -and (Test-Path $optRunSql)) "$LASTEXITCODE"
$optRunText = Get-Content $optRunSql -Raw
Check 'opt run sql values' ($optRunText -match "'optimize.cpp'" -and $optRunText -match 'const_fold' -and $optRunText -match 'folded') 'sql'
& python (Join-Path $repoRoot 'ai\code-package\tools\opt_run_check.py') 2>&1 | Out-Null
Check 'opt run check ok' ($LASTEXITCODE -eq 0) "$LASTEXITCODE"
Remove-Item $optRunSql -Force -ErrorAction SilentlyContinue
$r = Run @('parse', (Join-Path $here 'samples\class_members.cpp'), $kdb)
Check 'parse class members' ($r.Code -eq 0 -and $r.Out -match 'errors=0' -and ([regex]::Matches($r.Out,'Constructor')).Count -ge 1 -and ([regex]::Matches($r.Out,'Destructor')).Count -ge 1) "$($r.Code) $($r.Out)"
Check 'parse class members decl' ($r.Out -match 'FunctionDecl int get') $r.Out
$r = Run @('tree', (Join-Path $here 'samples\tree_ctor.cpp'), $kdb)
Check 'tree constructor' ($r.Code -eq 0 -and $r.Out -match 'Constructor Widget') "$($r.Code) $($r.Out)"
Check 'tree destructor' ($r.Out -match 'Destructor ~Widget') $r.Out
$optRunA = Join-Path $env:TEMP ('opta_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.sql')
$optRunB = Join-Path $env:TEMP ('optb_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.sql')
& python (Join-Path $repoRoot 'ai\code-package\tools\opt_stats_import.py') --cli $exe --src (Join-Path $here 'samples\optimize.cpp') --kdb $kdb --source optimize.cpp --sql $optRunA 2>&1 | Out-Null
& python (Join-Path $repoRoot 'ai\code-package\tools\opt_stats_import.py') --cli $exe --src (Join-Path $here 'samples\opt_range.cpp') --kdb $kdb --source opt_range.cpp --sql $optRunB 2>&1 | Out-Null
$optTrendTool = Join-Path $repoRoot 'ai\code-package\tools\opt_trend.py'
$out = & python $optTrendTool --sql "$optRunA,$optRunB" 2>&1 | Out-String
Check 'opt trend ok' ($LASTEXITCODE -eq 0 -and $out -match 'opt_trend=ok runs=2' -and $out -match 'optimize.cpp' -and $out -match 'opt_range.cpp') $out
& python (Join-Path $repoRoot 'ai\code-package\tools\tree_query_sql_check.py') 2>&1 | Out-Null
Check 'tree query sql check ok' ($LASTEXITCODE -eq 0) "$LASTEXITCODE"
$optBad = Join-Path $env:TEMP ('optbad_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.sql')
Set-Content -Path $optBad -Value 'no rows' -Encoding utf8
$out = & python $optTrendTool --sql $optBad 2>&1 | Out-String
Check 'opt trend no data' ($LASTEXITCODE -ne 0 -and $out -match 'opt_trend_error') $out
Remove-Item $optRunA, $optRunB, $optBad -Force -ErrorAction SilentlyContinue
$optCliOut = Join-Path $env:TEMP ('optcli_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.cpp')
$r = Run @('opt', $optRangeSrc, $kdb, 'cpp', $optCliOut, '--range=4:6')
Check 'opt cli range' ($r.Code -eq 0 -and $r.Out -match 'opt_stats folded=1' -and $r.Out -match 'opt_range first=4 last=6') "$($r.Code) $($r.Out)"
$r = Run @('opt', (Join-Path $here 'samples\optimize.cpp'), $kdb, 'cpp', $optCliOut, '--rules=const_fold')
Check 'opt cli rules' ($r.Code -eq 0 -and $r.Out -match 'opt_rules const_fold=[1-9]' -and $r.Out -match 'opt_rules .*mul_one=0') "$($r.Code) $($r.Out)"
$r = Run @('opt', $optRangeSrc, $kdb, 'cpp', $optCliOut, '--range=abc')
Remove-Item $optCliOut -Force -ErrorAction SilentlyContinue
Check 'opt cli invalid range' ($r.Code -ne 0 -and $r.Out -match 'invalid CODE_OPT_RANGE') "$($r.Code) $($r.Out)"
$out = & python $treeOptTool --cli $exe --src $optRangeSrc --kdb $kdb --kind Function --name inside --span 3 --rules const_fold 2>&1 | Out-String
Check 'tree opt rules' ($LASTEXITCODE -eq 0 -and $out -match 'tree_opt=ok line=4\.\.6' -and $out -match 'rules=const_fold') $out
$out = & python $treeOptTool --cli $exe --src (Join-Path $here 'samples\tree_ctor.cpp') --kdb $kdb --kind Constructor --name Widget --span 3 2>&1 | Out-String
Check 'tree opt constructor' ($LASTEXITCODE -eq 0 -and $out -match 'tree_opt=ok') $out
$r = Run @('tree', (Join-Path $here 'samples\tree_async.js'), $kdb)
Check 'tree js async arrow' ($r.Code -eq 0 -and $r.Out -match 'Function fetchData' -and $r.Out -match 'Function inc' -and $r.Out -match 'tree_functions=2') "$($r.Code) $($r.Out)"
$r = Run @('tree', (Join-Path $here 'samples\tree_go_group.go'), $kdb)
Check 'tree go grouped var' ($r.Code -eq 0 -and $r.Out -match 'Variable count : int' -and $r.Out -match 'Variable name : string' -and $r.Out -match 'Function total') "$($r.Code) $($r.Out)"
$optFlowTool = Join-Path $repoRoot 'ai\code-package\tools\opt_flow.py'
$out = & python $optFlowTool --cli $exe --src $optRangeSrc --kdb $kdb --kind Function --name inside --span 3 2>&1 | Out-String
Check 'opt flow ok' ($LASTEXITCODE -eq 0 -and $out -match 'opt_flow=ok line=4\.\.6' -and $out -match 'folded=1' -and $out -match 'trend_runs=1') $out
$out = & python $optFlowTool --cli $exe --src (Join-Path $here 'samples\tree_ctor.cpp') --kdb $kdb --kind Constructor --name Widget --span 3 2>&1 | Out-String
Check 'opt flow constructor' ($LASTEXITCODE -eq 0 -and $out -match 'opt_flow=ok line=3\.\.5') $out
$out = & python $optFlowTool --cli $exe --src $optRangeSrc --kdb $kdb --kind Function --name zzz 2>&1 | Out-String
Check 'opt flow no match' ($LASTEXITCODE -ne 0 -and $out -match 'opt_flow_error') $out
$treeFlowTool = Join-Path $repoRoot 'ai\code-package\tools\tree_flow.py'
$out = & python $treeFlowTool --cli $exe --src $treeCpp --kdb $kdb --kind Function --name add 2>&1 | Out-String
Check 'tree flow ok' ($LASTEXITCODE -eq 0 -and $out -match 'tree_flow=ok items=9 matches=1 sql_rows=9') $out
$out = & python $treeFlowTool --cli $exe --src $treeCpp --kdb $kdb --name zzz 2>&1 | Out-String
Check 'tree flow no match' ($LASTEXITCODE -ne 0 -and $out -match 'tree_flow_error') $out
$optJson = Join-Path $env:TEMP ('tree_opt_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.json')
$out = & python $treeOptTool --cli $exe --src $optRangeSrc --kdb $kdb --kind Function --name inside --span 3 --json $optJson 2>&1 | Out-String
Check 'tree opt json ok' ($LASTEXITCODE -eq 0 -and (Test-Path $optJson)) $out
& python -c "import json,sys; d=json.load(open(sys.argv[1],encoding='utf-8')); assert d['schema']=='tree_opt/1'; assert d['line']==[4,6]; assert d['folded']==1; assert d['kind']=='Function' and d['name']=='inside'" $optJson 2>&1 | Out-Null
Check 'tree opt json valid' ($LASTEXITCODE -eq 0) "$LASTEXITCODE"
Remove-Item $optJson -Force -ErrorAction SilentlyContinue
$batchDir = Join-Path $env:TEMP ('optbatch_' + [guid]::NewGuid().ToString('N').Substring(0,6))
New-Item -ItemType Directory -Path $batchDir -Force | Out-Null
Copy-Item (Join-Path $here 'samples\optimize.cpp') $batchDir
Copy-Item (Join-Path $here 'samples\opt_range.cpp') $batchDir
$out = & python $optFlowTool --cli $exe --kdb $kdb --batch-dir $batchDir 2>&1 | Out-String
Check 'opt flow batch' ($LASTEXITCODE -eq 0 -and $out -match 'opt_flow_batch=ok files=2 ok=2 fail=0') $out
$emptyDir = Join-Path $env:TEMP ('optempty_' + [guid]::NewGuid().ToString('N').Substring(0,6))
New-Item -ItemType Directory -Path $emptyDir -Force | Out-Null
$out = & python $optFlowTool --cli $exe --kdb $kdb --batch-dir $emptyDir 2>&1 | Out-String
Check 'opt flow batch empty' ($LASTEXITCODE -ne 0 -and $out -match 'no files matched') $out
Remove-Item $batchDir, $emptyDir -Recurse -Force -ErrorAction SilentlyContinue
$env:CODE_HELP_FILE = (Join-Path $here 'knowledge\help_text.kdb')
$r = Run @('help', 'opt-flow')
Check 'help opt-flow' ($r.Code -eq 0 -and $r.Out -match 'opt-flow') "$($r.Code) $($r.Out)"
$r = Run @('help', 'tree-flow')
Check 'help tree-flow' ($r.Code -eq 0 -and $r.Out -match 'tree-flow') "$($r.Code) $($r.Out)"
Remove-Item Env:CODE_HELP_FILE -ErrorAction SilentlyContinue
$treeBatchDir = Join-Path $env:TEMP ('treebatch_' + [guid]::NewGuid().ToString('N').Substring(0,6))
New-Item -ItemType Directory -Path $treeBatchDir -Force | Out-Null
Copy-Item (Join-Path $here 'samples\tree_sample.cpp') $treeBatchDir
Copy-Item (Join-Path $here 'samples\tree_ctor.cpp') $treeBatchDir
$out = & python $treeFlowTool --cli $exe --kdb $kdb --batch-dir $treeBatchDir 2>&1 | Out-String
Check 'tree flow batch' ($LASTEXITCODE -eq 0 -and $out -match 'tree_flow_batch=ok files=2 ok=2 fail=0') $out
$treeEmptyDir = Join-Path $env:TEMP ('treeempty_' + [guid]::NewGuid().ToString('N').Substring(0,6))
New-Item -ItemType Directory -Path $treeEmptyDir -Force | Out-Null
$out = & python $treeFlowTool --cli $exe --kdb $kdb --batch-dir $treeEmptyDir 2>&1 | Out-String
Check 'tree flow batch empty' ($LASTEXITCODE -ne 0 -and $out -match 'no files matched') $out
Remove-Item $treeBatchDir, $treeEmptyDir -Recurse -Force -ErrorAction SilentlyContinue
$optFlowJson = Join-Path $env:TEMP ('optflow_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.json')
$out = & python $optFlowTool --cli $exe --src $optRangeSrc --kdb $kdb --kind Function --name inside --span 3 --json $optFlowJson 2>&1 | Out-String
Check 'opt flow json ok' ($LASTEXITCODE -eq 0 -and (Test-Path $optFlowJson) -and $out -match 'opt_flow_json=') $out
& python -c "import json,sys; d=json.load(open(sys.argv[1],encoding='utf-8')); assert d['schema']=='opt_flow/1'; assert d['totals']['files']==1; assert d['files'][0]['line'][0]==4" $optFlowJson 2>&1 | Out-Null
Check 'opt flow json valid' ($LASTEXITCODE -eq 0) "$LASTEXITCODE"
Remove-Item $optFlowJson -Force -ErrorAction SilentlyContinue
$optBatchDir2 = Join-Path $env:TEMP ('optbatch2_' + [guid]::NewGuid().ToString('N').Substring(0,6))
New-Item -ItemType Directory -Path $optBatchDir2 -Force | Out-Null
Copy-Item (Join-Path $here 'samples\optimize.cpp') $optBatchDir2
Copy-Item (Join-Path $here 'samples\opt_range.cpp') $optBatchDir2
$optFlowJson2 = Join-Path $env:TEMP ('optflowbatch_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.json')
$out = & python $optFlowTool --cli $exe --kdb $kdb --batch-dir $optBatchDir2 --json $optFlowJson2 2>&1 | Out-String
& python -c "import json,sys; d=json.load(open(sys.argv[1],encoding='utf-8')); assert d['schema']=='opt_flow/1'; assert len(d['files'])==2; assert d['totals']['files']==2; assert d['totals']['ok']==2" $optFlowJson2 2>&1 | Out-Null
Check 'opt flow batch json' ($LASTEXITCODE -eq 0) "$LASTEXITCODE"
Remove-Item $optBatchDir2 -Recurse -Force -ErrorAction SilentlyContinue
Remove-Item $optFlowJson2 -Force -ErrorAction SilentlyContinue
$tbDir = Join-Path $env:TEMP ('tbp_' + [guid]::NewGuid().ToString('N').Substring(0,6))
New-Item -ItemType Directory -Path $tbDir -Force | Out-Null
Copy-Item (Join-Path $here 'samples\tree_sample.cpp') $tbDir
Copy-Item (Join-Path $here 'samples\tree_ctor.cpp') $tbDir
$tbSql = Join-Path $env:TEMP ('tbp_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.sql')
$treeBatchProfileTool = Join-Path $repoRoot 'ai\code-package\tools\tree_batch_profile.py'
$out = & python $treeBatchProfileTool --cli $exe --kdb $kdb --batch-dir $tbDir --package code --sql $tbSql 2>&1 | Out-String
Check 'tree batch profile' ($LASTEXITCODE -eq 0 -and (Test-Path $tbSql) -and $out -match 'tree_batch_profile=ok files=2') $out
$tbText = Get-Content $tbSql -Raw
Check 'tree batch profile sql' ($tbText -match "'code'" -and $tbText -match 'tree_functions') 'sql'
$tbEmpty = Join-Path $env:TEMP ('tbpe_' + [guid]::NewGuid().ToString('N').Substring(0,6))
New-Item -ItemType Directory -Path $tbEmpty -Force | Out-Null
$out = & python $treeBatchProfileTool --cli $exe --kdb $kdb --batch-dir $tbEmpty --package code --sql $tbSql 2>&1 | Out-String
Check 'tree batch profile empty' ($LASTEXITCODE -ne 0) $out
Remove-Item $tbDir, $tbEmpty -Recurse -Force -ErrorAction SilentlyContinue
Remove-Item $tbSql -Force -ErrorAction SilentlyContinue
& python (Join-Path $repoRoot 'ai\code-package\tools\sql_lint.py') 2>&1 | Out-Null
Check 'sql lint ok' ($LASTEXITCODE -eq 0) "$LASTEXITCODE"
& python (Join-Path $repoRoot 'ai\code-package\tools\sql_schema_check.py') 2>&1 | Out-Null
Check 'sql schema check ok' ($LASTEXITCODE -eq 0) "$LASTEXITCODE"
$simJson = Join-Path $env:TEMP ('sim_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.json')
$r = Run @('tree', $treeCpp, $kdb, 'cpp', $simJson)
$simTreeSql = Join-Path $env:TEMP ('simtree_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.sql')
& python (Join-Path $repoRoot 'ai\code-package\tools\tree_import.py') --json $simJson --file 'samples/tree_sample.cpp' --sql $simTreeSql 2>&1 | Out-Null
$out = & python (Join-Path $repoRoot 'ai\code-package\tools\sqlite_sim.py') --sql $simTreeSql 2>&1 | Out-String
Check 'sqlite sim tree import' ($LASTEXITCODE -eq 0 -and $out -match 'sqlite_sim=ok .*rows=9') $out
$simOptSql = Join-Path $env:TEMP ('simopt_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.sql')
& python (Join-Path $repoRoot 'ai\code-package\tools\opt_stats_import.py') --cli $exe --src (Join-Path $here 'samples\optimize.cpp') --kdb $kdb --source optimize.cpp --sql $simOptSql 2>&1 | Out-Null
$out = & python (Join-Path $repoRoot 'ai\code-package\tools\sqlite_sim.py') --sql $simOptSql 2>&1 | Out-String
Check 'sqlite sim opt run' ($LASTEXITCODE -eq 0 -and $out -match 'sqlite_sim=ok .*rows=1') $out
Remove-Item $simJson, $simTreeSql, $simOptSql -Force -ErrorAction SilentlyContinue
$tsqJson = Join-Path $env:TEMP ('tsq_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.json')
$r = Run @('tree', $treeCpp, $kdb, 'cpp', $tsqJson)
$tsqSql = Join-Path $env:TEMP ('tsq_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.sql')
& python (Join-Path $repoRoot 'ai\code-package\tools\tree_import.py') --json $tsqJson --file 'samples/tree_sample.cpp' --sql $tsqSql 2>&1 | Out-Null
$tsqTool = Join-Path $repoRoot 'ai\code-package\tools\tree_sql_query.py'
$out = & python $tsqTool --sql $tsqSql --query kind --value Function 2>&1 | Out-String
Check 'tree sql query kind' ($LASTEXITCODE -eq 0 -and $out -match 'tree_sql_query=ok query=kind rows=1') $out
$out = & python $tsqTool --sql $tsqSql --query path --value 'Module module/Class Demo' 2>&1 | Out-String
Check 'tree sql query path' ($LASTEXITCODE -eq 0 -and $out -match 'tree_sql_query=ok query=path rows=6') $out
$out = & python $tsqTool --sql $tsqSql --query stats 2>&1 | Out-String
Check 'tree sql query stats' ($LASTEXITCODE -eq 0 -and $out -match 'tree_sql_query=ok query=stats rows=') $out
Remove-Item $tsqJson, $tsqSql -Force -ErrorAction SilentlyContinue
$env:CODE_HELP_FILE = (Join-Path $here 'knowledge\help_text.kdb')
$r = Run @('help', 'tools')
Check 'help tools topic' ($r.Code -eq 0 -and $r.Out -match 'tree_flow' -and $r.Out -match 'sql_lint') "$($r.Code) $($r.Out)"
Remove-Item Env:CODE_HELP_FILE -ErrorAction SilentlyContinue
$out = & python $treeFlowTool --cli $exe --src $treeCpp --kdb $kdb --kind Function --name add --query kind --value Function 2>&1 | Out-String
Check 'tree flow query' ($LASTEXITCODE -eq 0 -and $out -match 'tree_flow_query=ok query=kind rows=1') $out
$toolsCheckOut = & python (Join-Path $repoRoot 'ai\code-package\tools\tools_check.py') 2>&1 | Out-String
Check 'tools check ok' ($LASTEXITCODE -eq 0 -and $toolsCheckOut -match 'tools_check=ok checkers=') $toolsCheckOut
Check 'tools check dynamic' ($toolsCheckOut -match 'tools_check_item name=tree_profile_check ok' -and $toolsCheckOut -match 'checkers=1[6-9]|checkers=[2-9][0-9]') $toolsCheckOut
$out = & python (Join-Path $repoRoot 'ai\code-package\tools\mysql_smoke.py') 2>&1 | Out-String
Check 'mysql smoke skipped' ($LASTEXITCODE -eq 0 -and $out -match 'mysql_smoke=skipped') $out
$r = Run @('parse', (Join-Path $here 'samples\ptr_struct.cpp'), $kdb)
Check 'parse pointer struct' ($r.Code -eq 0 -and $r.Out -match 'errors=0' -and $r.Out -match 'VarDecl Widget\* next' -and $r.Out -match 'VarDecl int\* data' -and $r.Out -match 'VarDecl Widget\* global_widget') "$($r.Code) $($r.Out)"
$r = Run @('opt', (Join-Path $here 'samples\ptr_struct.cpp'), $kdb, 'cpp')
Check 'opt pointer struct' ($r.Code -eq 0 -and $r.Out -match 'parse_errors=0') "$($r.Code) $($r.Out)"
$tsq2Json = Join-Path $env:TEMP ('tsq2_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.json')
$r = Run @('tree', $treeCpp, $kdb, 'cpp', $tsq2Json)
$tsq2Sql = Join-Path $env:TEMP ('tsq2_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.sql')
& python (Join-Path $repoRoot 'ai\code-package\tools\tree_import.py') --json $tsq2Json --file 'samples/tree_sample.cpp' --sql $tsq2Sql 2>&1 | Out-Null
$out = & python $tsqTool --sql $tsq2Sql --query name --value add 2>&1 | Out-String
Check 'tree sql query name' ($LASTEXITCODE -eq 0 -and $out -match 'tree_sql_query=ok query=name rows=1') $out
$out = & python $tsqTool --sql $tsq2Sql --query top --limit 3 2>&1 | Out-String
Check 'tree sql query top' ($LASTEXITCODE -eq 0 -and $out -match 'tree_sql_query=ok query=top rows=3') $out
Remove-Item $tsq2Json, $tsq2Sql -Force -ErrorAction SilentlyContinue
$optRuleProtoTool = Join-Path $repoRoot 'ai\code-package\tools\opt_rule_proto.py'
$out = & python $optRuleProtoTool --cli $exe --kdb $kdb 2>&1 | Out-String
Check 'opt rule proto' ($LASTEXITCODE -eq 0 -and $out -match 'opt_rule_proto=ok rules=8 cli_ok=8') $out
$toolsListOut = & python (Join-Path $repoRoot 'ai\code-package\tools\tools_check.py') --list 2>&1 | Out-String
Check 'tools check list' ($LASTEXITCODE -eq 0 -and $toolsListOut -match 'tools_check_list=ok checkers=18' -and $toolsListOut -notmatch 'tools_check_list_item name=tools_check ') $toolsListOut
$helpCheckOut = & python (Join-Path $repoRoot 'ai\code-package\tools\help_consistency_check.py') 2>&1 | Out-String
Check 'help consistency' ($LASTEXITCODE -eq 0 -and $helpCheckOut -match 'help_consistency=ok commands=\d+') $helpCheckOut
$diffGate = Join-Path $here 'diff.ps1'
$diffGateErrors = $null
if (Test-Path $diffGate) {
    $diffGateTokens = $null
    $null = [System.Management.Automation.Language.Parser]::ParseInput((Get-Content $diffGate -Raw), [ref]$diffGateTokens, [ref]$diffGateErrors)
}
Check 'diff gate script exists' ((Test-Path $diffGate) -and ($null -ne $diffGateErrors) -and ($diffGateErrors.Count -eq 0)) $diffGate
Check 'gate script exists' ((Test-Path (Join-Path $PSScriptRoot 'gate.ps1'))) 'gate.ps1 missing'

$r = & python (Join-Path (Split-Path (Split-Path $PSScriptRoot -Parent) -Parent) 'code-package\tools\capability_commands_check.py') 2>&1
Check 'capability commands check' ($LASTEXITCODE -eq 0 -and (($r | Out-String) -match 'capability_commands=ok')) (($r | Out-String))
Check 'gate archive option' (((Get-Content (Join-Path $PSScriptRoot 'gate.ps1') -Raw) -match 'ArchiveBaseline')) 'gate.ps1 missing ArchiveBaseline'
$enumSrc = Join-Path $here 'samples\enum_decl.cpp'
$r = Run @('parse', $enumSrc, $kdb)
Check 'parse enum decl' ($r.Code -eq 0 -and $r.Out -match 'errors=0' -and $r.Out -match 'EnumDecl Color' -and $r.Out -match 'EnumDecl Mode') "$($r.Code) $($r.Out)"
$enumJson = Join-Path $env:TEMP ('enum_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.json')
$r = Run @('tree', $enumSrc, $kdb, 'cpp', $enumJson)
Check 'tree enum decl' ($r.Code -eq 0 -and $r.Out -match 'tree_items=') "$($r.Code) $($r.Out)"
& python -c "import json,sys; d=json.load(open(sys.argv[1],encoding='utf-8')); assert d['schema']=='code_tree/1'; assert any(n['kind']=='Enum' for n in d['nodes'])" $enumJson 2>&1 | Out-Null
Check 'tree enum kind' ($LASTEXITCODE -eq 0) "$LASTEXITCODE"
Remove-Item $enumJson -Force -ErrorAction SilentlyContinue
$typedefSrc = Join-Path $here 'samples\typedef_decl.cpp'
$r = Run @('parse', $typedefSrc, $kdb)
Check 'parse typedef decl' ($r.Code -eq 0 -and $r.Out -match 'errors=0' -and $r.Out -match 'TypedefDecl size_t2' -and $r.Out -match 'TypedefDecl MyInt' -and $r.Out -match 'TypedefDecl Point') "$($r.Code) $($r.Out)"
$typedefJson = Join-Path $env:TEMP ('typedef_' + [guid]::NewGuid().ToString('N').Substring(0,6) + '.json')
$r = Run @('tree', $typedefSrc, $kdb, 'cpp', $typedefJson)
& python -c "import json,sys; d=json.load(open(sys.argv[1],encoding='utf-8')); assert d['schema']=='code_tree/1'; assert any(n['kind']=='Type' for n in d['nodes'])" $typedefJson 2>&1 | Out-Null
Check 'tree typedef kind' ($r.Code -eq 0 -and $LASTEXITCODE -eq 0) "$($r.Code)"
Remove-Item $typedefJson -Force -ErrorAction SilentlyContinue
& python (Join-Path $repoRoot 'ai\code-package\tools\test_mysql_smoke.py') 2>&1 | Out-Null
Check 'mysql smoke isolate rewrite' ($LASTEXITCODE -eq 0) "$LASTEXITCODE"

$r = Run @('help', 'vcs')
Check 'help vcs usage' ($r.Code -eq 0 -and $r.Out -match 'usage:code_vcs') "$($r.Code) $($r.Out)"
$vcsRepo = Join-Path $env:TEMP ('vcsrepo_' + [guid]::NewGuid().ToString('N').Substring(0,6))
New-Item -ItemType Directory -Path $vcsRepo | Out-Null
Push-Location $vcsRepo
$r = Run @('vcs', 'init', '.')
Check 'vcs init' ($r.Code -eq 0 -and $r.Out -match 'vcs_init=ok repo=') $r.Out
Set-Content -Path 'a.txt' -Value 'hello' -NoNewline
$r = Run @('vcs', 'hash-object', '-w', 'a.txt')
$vcsSha = ''
if ($r.Out -match 'sha256=([0-9a-f]{64})') { $vcsSha = $Matches[1] }
Check 'vcs hash-object' ($r.Code -eq 0 -and $vcsSha.Length -eq 64 -and $r.Out -match 'stored=1') $r.Out
$r = Run @('vcs', 'cat-file', '-t', $vcsSha)
Check 'vcs cat-file type' ($r.Code -eq 0 -and $r.Out -match 'vcs_type=blob') $r.Out
$r = Run @('vcs', 'rev-parse', 'HEAD')
Check 'vcs rev-parse unborn' ($r.Code -ne 0 -and $r.Out -match 'vcs_error: unknown revision: HEAD') "$($r.Code) $($r.Out)"
New-Item -ItemType Directory -Path (Join-Path $vcsRepo '.code\refs\heads') -Force | Out-Null
[IO.File]::WriteAllText((Join-Path $vcsRepo '.code\refs\heads\master'), $vcsSha + "`n")
$r = Run @('vcs', 'rev-parse', 'HEAD')
Check 'vcs rev-parse head' ($r.Code -eq 0 -and $r.Out -match ('vcs_rev=' + $vcsSha)) $r.Out
$r = Run @('vcs', 'status')
Check 'vcs status untracked' ($r.Code -eq 0 -and $r.Out -match 'vcs_status=ok untracked=1 modified=0') $r.Out
Pop-Location
Remove-Item $vcsRepo -Recurse -Force -ErrorAction SilentlyContinue


$vcsRepo2 = Join-Path $env:TEMP ('vcsrepo2_' + [guid]::NewGuid().ToString('N').Substring(0,6))
New-Item -ItemType Directory -Path $vcsRepo2 | Out-Null
Push-Location $vcsRepo2
$env:VCS_AUTHOR_NAME = 'smoke'; $env:VCS_AUTHOR_EMAIL = 'smoke@example.com'; $env:VCS_AUTHOR_DATE = '1700000000 +0800'
$r = Run @('vcs', 'init', '.')
Set-Content -Path 'a.txt' -Value 'hello' -NoNewline
New-Item -ItemType Directory -Path 'sub' | Out-Null
Set-Content -Path 'sub\b.txt' -Value 'world' -NoNewline
$r = Run @('vcs', 'add', 'a.txt', 'sub')
Check 'vcs add staged' ($r.Code -eq 0 -and $r.Out -match 'vcs_add=ok added=2') $r.Out
$r = Run @('vcs', 'write-tree')
Check 'vcs write-tree' ($r.Code -eq 0 -and $r.Out -match 'vcs_write_tree=ok tree=[0-9a-f]{64} entries=2') $r.Out
$r = Run @('vcs', 'commit', '-m', 'smoke first')
$vcsCommitSha = ''
if ($r.Out -match 'vcs_commit=ok sha=([0-9a-f]{64})') { $vcsCommitSha = $Matches[1] }
Check 'vcs commit' ($r.Code -eq 0 -and $vcsCommitSha.Length -eq 64 -and $r.Out -match 'parent=none') $r.Out
$r = Run @('vcs', 'rev-parse', 'HEAD')
Check 'vcs rev-parse commit' ($r.Code -eq 0 -and $r.Out -match ('vcs_rev=' + $vcsCommitSha)) $r.Out
$r = Run @('vcs', 'log')
Check 'vcs log commits=1' ($r.Code -eq 0 -and $r.Out -match 'vcs_log=ok commits=1' -and $r.Out -match 'subject=smoke first') $r.Out
$r = Run @('vcs', 'status')
Check 'vcs status clean' ($r.Code -eq 0 -and $r.Out -match 'vcs_status=ok untracked=0 modified=0') $r.Out
Pop-Location
Remove-Item $vcsRepo2 -Recurse -Force -ErrorAction SilentlyContinue
Remove-Item Env:VCS_AUTHOR_NAME,Env:VCS_AUTHOR_EMAIL,Env:VCS_AUTHOR_DATE -ErrorAction SilentlyContinue


$vcsRepo3 = Join-Path $env:TEMP ('vcsrepo3_' + [guid]::NewGuid().ToString('N').Substring(0,6))
New-Item -ItemType Directory -Path $vcsRepo3 | Out-Null
Push-Location $vcsRepo3
$env:VCS_AUTHOR_NAME = 'smoke'; $env:VCS_AUTHOR_EMAIL = 'smoke@example.com'; $env:VCS_AUTHOR_DATE = '1700000000 +0800'
$r = Run @('vcs', 'init', '.')
Set-Content -Path 'a.txt' -Value 'one' -NoNewline
$r = Run @('vcs', 'add', 'a.txt')
$r = Run @('vcs', 'commit', '-m', 'one')
Set-Content -Path 'a.txt' -Value 'two' -NoNewline
$r = Run @('vcs', 'status', '--porcelain')
Check 'vcs status porcelain' ($r.Code -eq 0 -and $r.Out -match '_M a.txt' -and $r.Out -match 'vcs_status=ok staged=0 unstaged=1 untracked=0') $r.Out
$r = Run @('vcs', 'diff')
Check 'vcs diff worktree' ($r.Code -eq 0 -and $r.Out -match 'vcs_diff=ok files=1 added=1 removed=1') $r.Out
$r = Run @('vcs', 'add', 'a.txt')
$r = Run @('vcs', 'status', '--porcelain')
Check 'vcs status staged' ($r.Code -eq 0 -and $r.Out -match 'M_ a.txt' -and $r.Out -match 'staged=1 unstaged=0') $r.Out
$r = Run @('vcs', 'diff', '--cached')
Check 'vcs diff cached' ($r.Code -eq 0 -and $r.Out -match 'vcs_diff=ok files=1 added=1 removed=1') $r.Out
$r = Run @('vcs', 'rev-list')
Check 'vcs rev-list' ($r.Code -eq 0 -and $r.Out -match 'vcs_rev_list=ok commits=1') $r.Out
$r = Run @('vcs', 'rev-list', '--max-count', '0')
Check 'vcs rev-list max-count' ($r.Code -eq 0 -and $r.Out -match 'vcs_rev_list=ok commits=0') $r.Out
Pop-Location
Remove-Item $vcsRepo3 -Recurse -Force -ErrorAction SilentlyContinue
Remove-Item Env:VCS_AUTHOR_NAME,Env:VCS_AUTHOR_EMAIL,Env:VCS_AUTHOR_DATE -ErrorAction SilentlyContinue


$vcsRepo4 = Join-Path $env:TEMP ('vcsrepo4_' + [guid]::NewGuid().ToString('N').Substring(0,6))
New-Item -ItemType Directory -Path $vcsRepo4 | Out-Null
Push-Location $vcsRepo4
$env:VCS_AUTHOR_NAME = 'smoke'; $env:VCS_AUTHOR_EMAIL = 'smoke@example.com'; $env:VCS_AUTHOR_DATE = '1700000000 +0800'
$r = Run @('vcs', 'init', '.')
Set-Content -Path 'a.txt' -Value 'one' -NoNewline
$r = Run @('vcs', 'add', 'a.txt')
$r = Run @('vcs', 'commit', '-m', 'one')
$r = Run @('vcs', 'branch')
Check 'vcs branch list' ($r.Code -eq 0 -and $r.Out -match 'vcs_branch_line master [0-9a-f]{64} \*' -and $r.Out -match 'vcs_branch=ok branches=1') $r.Out
$r = Run @('vcs', 'branch', 'dev')
Check 'vcs branch create' ($r.Code -eq 0 -and $r.Out -match 'vcs_branch=ok name=dev sha=[0-9a-f]{64}') $r.Out
$r = Run @('vcs', 'tag', 'v1')
Check 'vcs tag lightweight' ($r.Code -eq 0 -and $r.Out -match 'vcs_tag=ok name=v1 sha=[0-9a-f]{64}') $r.Out
$r = Run @('vcs', 'tag', 'v2', '-m', 'release')
Check 'vcs tag annotated' ($r.Code -eq 0 -and $r.Out -match 'vcs_tag=ok name=v2 sha=[0-9a-f]{64} object=[0-9a-f]{64}') $r.Out
$r = Run @('vcs', 'checkout', 'dev')
$r = Run @('vcs', 'checkout', 'master')
Check 'vcs checkout switch' ($r.Code -eq 0 -and $r.Out -match 'vcs_checkout=ok target=master mode=branch files=1') $r.Out
Set-Content -Path 'a.txt' -Value 'dirty' -NoNewline
$r = Run @('vcs', 'checkout', 'dev')
Check 'vcs checkout dirty reject' ($r.Code -ne 0 -and $r.Out -match 'local changes would be overwritten') "$($r.Code) $($r.Out)"
Pop-Location
Remove-Item $vcsRepo4 -Recurse -Force -ErrorAction SilentlyContinue
Remove-Item Env:VCS_AUTHOR_NAME,Env:VCS_AUTHOR_EMAIL,Env:VCS_AUTHOR_DATE -ErrorAction SilentlyContinue


$vcsRepo5 = Join-Path $env:TEMP ('vcsrepo5_' + [guid]::NewGuid().ToString('N').Substring(0,6))
New-Item -ItemType Directory -Path $vcsRepo5 | Out-Null
Push-Location $vcsRepo5
$env:VCS_AUTHOR_NAME = 'smoke'; $env:VCS_AUTHOR_EMAIL = 'smoke@example.com'; $env:VCS_AUTHOR_DATE = '1700000000 +0800'
$r = Run @('vcs', 'init', '.')
Set-Content -Path 'a.txt' -Value 'base' -NoNewline
$r = Run @('vcs', 'add', 'a.txt'); $r = Run @('vcs', 'commit', '-m', 'base')
$r = Run @('vcs', 'branch', 'feature'); $r = Run @('vcs', 'checkout', 'feature')
Set-Content -Path 'f.txt' -Value 'feature' -NoNewline
$r = Run @('vcs', 'add', 'f.txt'); $r = Run @('vcs', 'commit', '-m', 'feature work')
$r = Run @('vcs', 'checkout', 'master')
Set-Content -Path 'm.txt' -Value 'master' -NoNewline
$r = Run @('vcs', 'add', 'm.txt'); $r = Run @('vcs', 'commit', '-m', 'master work')
$r = Run @('vcs', 'merge', 'feature')
Check 'vcs merge three-way' ($r.Code -eq 0 -and $r.Out -match 'vcs_merge=ok type=merge .*commit=[0-9a-f]{64}') $r.Out
$r = Run @('vcs', 'log')
Check 'vcs merge parents' ($r.Code -eq 0 -and $r.Out -match 'vcs_log=ok commits=3' -and $r.Out -match 'parents=2') $r.Out
$r = Run @('vcs', 'merge', 'feature')
Check 'vcs merge up-to-date' ($r.Code -eq 0 -and $r.Out -match 'vcs_merge=ok type=up-to-date') $r.Out
$r = Run @('vcs', 'branch', 'ff'); $r = Run @('vcs', 'checkout', 'ff')
Set-Content -Path 'g.txt' -Value 'ff' -NoNewline
$r = Run @('vcs', 'add', 'g.txt'); $r = Run @('vcs', 'commit', '-m', 'ff work')
$r = Run @('vcs', 'checkout', 'master')
$r = Run @('vcs', 'merge', 'ff')
Check 'vcs merge fast-forward' ($r.Code -eq 0 -and $r.Out -match 'vcs_merge=ok type=fast-forward .*files=') $r.Out
$r = Run @('vcs', 'branch', 'conf'); $r = Run @('vcs', 'checkout', 'conf')
Set-Content -Path 'a.txt' -Value 'conflict-side' -NoNewline
$r = Run @('vcs', 'add', 'a.txt'); $r = Run @('vcs', 'commit', '-m', 'conf side')
$r = Run @('vcs', 'checkout', 'master')
Set-Content -Path 'a.txt' -Value 'master-side' -NoNewline
$r = Run @('vcs', 'add', 'a.txt'); $r = Run @('vcs', 'commit', '-m', 'master side')
$r = Run @('vcs', 'merge', 'conf', '--no-markers')
Check 'vcs merge conflict' ($r.Code -ne 0 -and $r.Out -match 'vcs_merge_conflict a.txt' -and $r.Out -match 'vcs_merge=failed conflicts=1') "$($r.Code) $($r.Out)"
$r = Run @('vcs', 'status', '--porcelain')
Check 'vcs merge clean state' ($r.Code -eq 0 -and $r.Out -match 'vcs_status=ok staged=0 unstaged=0 untracked=0') $r.Out
Pop-Location
Remove-Item $vcsRepo5 -Recurse -Force -ErrorAction SilentlyContinue
Remove-Item Env:VCS_AUTHOR_NAME,Env:VCS_AUTHOR_EMAIL,Env:VCS_AUTHOR_DATE -ErrorAction SilentlyContinue


$vcsRepo6 = Join-Path $env:TEMP ('vcsrepo6_' + [guid]::NewGuid().ToString('N').Substring(0,6))
New-Item -ItemType Directory -Path $vcsRepo6 | Out-Null
Push-Location $vcsRepo6
$r = Run @('vcs', 'init', '.')
Set-Content -Path 'a.txt' -Value 'one' -NoNewline
$r = Run @('vcs', 'add', 'a.txt')
$r = Run @('vcs', 'read-tree')
Check 'vcs read-tree text' ($r.Code -eq 0 -and $r.Out -match 'vcs_read_tree=ok entries=1 source=text') $r.Out
$r = Run @('vcs', 'ls-files', '--stage')
Check 'vcs ls-files stage' ($r.Code -eq 0 -and $r.Out -match 'vcs_ls_files_line 100644 [0-9a-f]{64} 0 a.txt' -and $r.Out -match 'vcs_ls_files=ok files=1') $r.Out
New-Item -ItemType Directory -Path '.git' | Out-Null
[IO.File]::WriteAllText((Join-Path $vcsRepo6 '.git\index'), 'not a real index')
$r = Run @('vcs', 'read-tree', '--index', '.git/index')
Check 'vcs read-tree corrupt' ($r.Code -ne 0 -and $r.Out -match 'vcs_error: invalid index') "$($r.Code) $($r.Out)"
$r = Run @('vcs', 'read-tree', '--index', 'no_such_index')
Check 'vcs read-tree missing' ($r.Code -ne 0) "$($r.Code) $($r.Out)"
Pop-Location
Remove-Item $vcsRepo6 -Recurse -Force -ErrorAction SilentlyContinue


$vcsRepo7 = Join-Path $env:TEMP ('vcsrepo7_' + [guid]::NewGuid().ToString('N').Substring(0,6))
New-Item -ItemType Directory -Path $vcsRepo7 | Out-Null
Push-Location $vcsRepo7
$env:VCS_AUTHOR_NAME = 'smoke'; $env:VCS_AUTHOR_EMAIL = 'smoke@example.com'; $env:VCS_AUTHOR_DATE = '1700000000 +0800'
$r = Run @('vcs', 'init', '.')
Set-Content -Path 'a.txt' -Value 'base' -NoNewline
$r = Run @('vcs', 'add', 'a.txt'); $r = Run @('vcs', 'commit', '-m', 'base')
$r = Run @('vcs', 'branch', 'conf'); $r = Run @('vcs', 'checkout', 'conf')
Set-Content -Path 'a.txt' -Value 'theirs-side' -NoNewline
$r = Run @('vcs', 'add', 'a.txt'); $r = Run @('vcs', 'commit', '-m', 'theirs')
$r = Run @('vcs', 'checkout', 'master')
Set-Content -Path 'a.txt' -Value 'ours-side' -NoNewline
$r = Run @('vcs', 'add', 'a.txt'); $r = Run @('vcs', 'commit', '-m', 'ours')
$r = Run @('vcs', 'merge', 'conf')
Check 'vcs merge conflict fail' ($r.Code -ne 0 -and $r.Out -match 'vcs_merge=failed conflicts=1') "$($r.Code) $($r.Out)"
$vcsMarked = Get-Content -Path 'a.txt' -Raw
Check 'vcs conflict markers' ($vcsMarked -match '<<<<<<< ours' -and $vcsMarked -match '=======' -and $vcsMarked -match '>>>>>>> conf') $vcsMarked
$r = Run @('vcs', 'ls-files', '--stage')
Check 'vcs conflict stages' ($r.Code -eq 0 -and $r.Out -match 'vcs_ls_files_line 100644 [0-9a-f]{64} 1 a.txt' -and $r.Out -match 'vcs_ls_files_line 100644 [0-9a-f]{64} 2 a.txt' -and $r.Out -match 'vcs_ls_files_line 100644 [0-9a-f]{64} 3 a.txt') $r.Out
$r = Run @('vcs', 'commit', '-m', 'blocked')
Check 'vcs commit merge guard' ($r.Code -ne 0 -and $r.Out -match 'merge in progress \(use merge --continue or --abort\)') "$($r.Code) $($r.Out)"
$r = Run @('vcs', 'checkout', 'master')
Check 'vcs checkout merge guard' ($r.Code -ne 0 -and $r.Out -match 'merge in progress \(use merge --abort\)') "$($r.Code) $($r.Out)"
$r = Run @('vcs', 'merge', '--continue')
Check 'vcs merge continue unmerged' ($r.Code -ne 0 -and $r.Out -match 'unmerged index entries remain') "$($r.Code) $($r.Out)"
$r = Run @('vcs', 'merge', '--abort')
Check 'vcs merge abort' ($r.Code -eq 0 -and $r.Out -match 'vcs_merge_abort=ok') $r.Out
$vcsAbortText = Get-Content -Path 'a.txt' -Raw
$r = Run @('vcs', 'status', '--porcelain')
Check 'vcs merge abort clean' ($r.Code -eq 0 -and $vcsAbortText -match 'ours-side' -and $r.Out -match 'vcs_status=ok staged=0 unstaged=0 untracked=0') "$($r.Code) $($r.Out)"
$r = Run @('vcs', 'merge', 'conf')
Check 'vcs merge re-conflict' ($r.Code -ne 0 -and $r.Out -match 'vcs_merge=failed conflicts=1') "$($r.Code) $($r.Out)"
$r = Run @('vcs', 'add', 'a.txt')
$r = Run @('vcs', 'merge', '--continue')
Check 'vcs merge continue ok' ($r.Code -eq 0 -and $r.Out -match 'vcs_merge_continue=ok commit=[0-9a-f]{64} parents=2') $r.Out
$r = Run @('vcs', 'log')
Check 'vcs merge continue parents' ($r.Code -eq 0 -and $r.Out -match 'parents=2' -and $r.Out -match 'vcs_log=ok commits=3') $r.Out
Check 'vcs merge continue cleanup' (-not (Test-Path (Join-Path $vcsRepo7 '.code\MERGE_HEAD'))) 'MERGE_HEAD remains'
Pop-Location
Remove-Item $vcsRepo7 -Recurse -Force -ErrorAction SilentlyContinue
Remove-Item Env:VCS_AUTHOR_NAME,Env:VCS_AUTHOR_EMAIL,Env:VCS_AUTHOR_DATE -ErrorAction SilentlyContinue


$vcsRepo8 = Join-Path $env:TEMP ('vcsrepo8_' + [guid]::NewGuid().ToString('N').Substring(0,6))
New-Item -ItemType Directory -Path $vcsRepo8 | Out-Null
Push-Location $vcsRepo8
$env:VCS_AUTHOR_NAME = 'smoke'; $env:VCS_AUTHOR_EMAIL = 'smoke@example.com'; $env:VCS_AUTHOR_DATE = '1700000000 +0800'
$r = Run @('vcs', 'init', '.')
Set-Content -Path 'a.txt' -Value 'base' -NoNewline
$r = Run @('vcs', 'add', 'a.txt'); $r = Run @('vcs', 'commit', '-m', 'base')
$r = Run @('vcs', 'branch', 'conf'); $r = Run @('vcs', 'checkout', 'conf')
Set-Content -Path 'a.txt' -Value 'theirs-side' -NoNewline
$r = Run @('vcs', 'add', 'a.txt'); $r = Run @('vcs', 'commit', '-m', 'theirs')
$r = Run @('vcs', 'checkout', 'master')
Set-Content -Path 'a.txt' -Value 'ours-side' -NoNewline
$r = Run @('vcs', 'add', 'a.txt'); $r = Run @('vcs', 'commit', '-m', 'ours')
$r = Run @('vcs', 'merge', 'conf')
$vcsDefaultText = Get-Content -Path 'a.txt' -Raw
Check 'vcs two-way markers default' ($vcsDefaultText -notmatch '\|\|\|\|\|\|\|') $vcsDefaultText
$r = Run @('vcs', 'merge', '--abort')
$env:VCS_MERGE_CONFLICT_STYLE = 'diff3'
$r = Run @('vcs', 'merge', 'conf')
Check 'vcs diff3 markers' ($vcsDefaultText.Length -gt 0 -and (Get-Content -Path 'a.txt' -Raw) -match '\|\|\|\|\|\|\| base' -and (Get-Content -Path 'a.txt' -Raw) -match '<<<<<<< ours' -and (Get-Content -Path 'a.txt' -Raw) -match '>>>>>>> conf') (Get-Content -Path 'a.txt' -Raw)
$env:VCS_MERGE_CONFLICT_STYLE = 'bogus'
$r = Run @('vcs', 'merge', '--abort')
$r = Run @('vcs', 'merge', 'conf')
Check 'vcs diff3 invalid style' ($r.Code -ne 0 -and $r.Out -match 'invalid VCS_MERGE_CONFLICT_STYLE') "$($r.Code) $($r.Out)"
Remove-Item Env:VCS_MERGE_CONFLICT_STYLE -ErrorAction SilentlyContinue
$r = Run @('vcs', 'help')
Check 'vcs help diff3' ($r.Code -eq 0 -and $r.Out -match 'VCS_MERGE_CONFLICT_STYLE=diff3') $r.Out
Pop-Location
Remove-Item $vcsRepo8 -Recurse -Force -ErrorAction SilentlyContinue
Remove-Item Env:VCS_AUTHOR_NAME,Env:VCS_AUTHOR_EMAIL,Env:VCS_AUTHOR_DATE -ErrorAction SilentlyContinue


$vcsRepo9 = Join-Path $env:TEMP ('vcsrepo9_' + [guid]::NewGuid().ToString('N').Substring(0,6))
New-Item -ItemType Directory -Path $vcsRepo9 | Out-Null
Push-Location $vcsRepo9
$env:VCS_AUTHOR_NAME = 'smoke'; $env:VCS_AUTHOR_EMAIL = 'smoke@example.com'; $env:VCS_AUTHOR_DATE = '1700000000 +0800'
$r = Run @('vcs', 'init', '.')
Set-Content -Path 'a.txt' -Value 'base' -NoNewline
$r = Run @('vcs', 'add', 'a.txt'); $r = Run @('vcs', 'commit', '-m', 'base')
$r = Run @('vcs', 'branch', 'side'); $r = Run @('vcs', 'checkout', 'side')
Set-Content -Path 's.txt' -Value 'side' -NoNewline
$r = Run @('vcs', 'add', 's.txt'); $r = Run @('vcs', 'commit', '-m', 'side work')
$r = Run @('vcs', 'rev-parse', 'HEAD'); $vcsSide = [regex]::Match($r.Out, 'vcs_rev=([0-9a-f]{64})').Groups[1].Value
$r = Run @('vcs', 'checkout', 'master')
Set-Content -Path 'm.txt' -Value 'master' -NoNewline
$r = Run @('vcs', 'add', 'm.txt'); $r = Run @('vcs', 'commit', '-m', 'master work')
$r = Run @('vcs', 'cherry-pick', $vcsSide)
Check 'vcs cherry-pick clean' ($r.Code -eq 0 -and $r.Out -match 'vcs_cherry_pick=ok commit=[0-9a-f]{64} source=' -and $r.Out -match 'parents=1') $r.Out
$r = Run @('vcs', 'branch', 'topic'); $r = Run @('vcs', 'checkout', 'topic')
Set-Content -Path 't.txt' -Value 'topic' -NoNewline
$r = Run @('vcs', 'add', 't.txt'); $r = Run @('vcs', 'commit', '-m', 'topic work')
$r = Run @('vcs', 'checkout', 'master')
Set-Content -Path 'mm.txt' -Value 'master2' -NoNewline
$r = Run @('vcs', 'add', 'mm.txt'); $r = Run @('vcs', 'commit', '-m', 'master2')
$r = Run @('vcs', 'checkout', 'topic')
$r = Run @('vcs', 'rebase', 'master')
Check 'vcs rebase linear' ($r.Code -eq 0 -and $r.Out -match 'vcs_rebase=ok type=rebase commits=1') $r.Out
$r = Run @('vcs', 'checkout', 'master')
$r = Run @('vcs', 'rebase', 'topic')
Check 'vcs rebase fast-forward' ($r.Code -eq 0 -and $r.Out -match 'vcs_rebase=ok type=fast-forward') $r.Out
$r = Run @('vcs', 'branch', 'conf'); $r = Run @('vcs', 'checkout', 'conf')
Set-Content -Path 'a.txt' -Value 'conf-side' -NoNewline
$r = Run @('vcs', 'add', 'a.txt'); $r = Run @('vcs', 'commit', '-m', 'conf side')
$r = Run @('vcs', 'rev-parse', 'HEAD'); $vcsConf = [regex]::Match($r.Out, 'vcs_rev=([0-9a-f]{64})').Groups[1].Value
$r = Run @('vcs', 'checkout', 'master')
Set-Content -Path 'a.txt' -Value 'master-side' -NoNewline
$r = Run @('vcs', 'add', 'a.txt'); $r = Run @('vcs', 'commit', '-m', 'master side')
$r = Run @('vcs', 'cherry-pick', $vcsConf)
Check 'vcs cherry-pick conflict' ($r.Code -ne 0 -and $r.Out -match 'vcs_cherry_pick=failed conflicts=1') "$($r.Code) $($r.Out)"
$r = Run @('vcs', 'cherry-pick', '--abort')
Check 'vcs cherry-pick abort' ($r.Code -eq 0 -and $r.Out -match 'vcs_cherry_pick_abort=ok') $r.Out
$r = Run @('vcs', 'rebase', 'conf')
Check 'vcs rebase conflict' ($r.Code -ne 0 -and $r.Out -match 'vcs_rebase=failed conflicts=1 at=') "$($r.Code) $($r.Out)"
$r = Run @('vcs', 'rebase', '--abort')
Check 'vcs rebase abort' ($r.Code -eq 0 -and $r.Out -match 'vcs_rebase_abort=ok') $r.Out
Pop-Location
Remove-Item $vcsRepo9 -Recurse -Force -ErrorAction SilentlyContinue
Remove-Item Env:VCS_AUTHOR_NAME,Env:VCS_AUTHOR_EMAIL,Env:VCS_AUTHOR_DATE -ErrorAction SilentlyContinue


$vcsRepo10 = Join-Path $env:TEMP ('vcsrepo10_' + [guid]::NewGuid().ToString('N').Substring(0,6))
New-Item -ItemType Directory -Path $vcsRepo10 | Out-Null
$vcsBare = Join-Path $vcsRepo10 'remote.git'
$vcsClone = Join-Path $vcsRepo10 'clone'
Push-Location $vcsRepo10
$env:VCS_AUTHOR_NAME = 'smoke'; $env:VCS_AUTHOR_EMAIL = 'smoke@example.com'; $env:VCS_AUTHOR_DATE = '1700000000 +0800'
$r = Run @('vcs', 'init', '.')
Set-Content -Path 'a.txt' -Value 'remote-one' -NoNewline
$r = Run @('vcs', 'add', 'a.txt'); $r = Run @('vcs', 'commit', '-m', 'remote work')
$r = Run @('vcs', 'rev-parse', 'HEAD'); $vcsLocalHead = [regex]::Match($r.Out, 'vcs_rev=([0-9a-f]{64})').Groups[1].Value
$r = Run @('vcs', 'init', '--bare', $vcsBare)
Check 'vcs init bare' ($r.Code -eq 0 -and $r.Out -match 'vcs_init=ok .*bare=1') $r.Out
$r = Run @('vcs', 'remote', 'add', 'origin', $vcsBare)
$r = Run @('vcs', 'remote')
Check 'vcs remote add list' ($r.Code -eq 0 -and $r.Out -match 'vcs_remote_line origin ' -and $r.Out -match 'vcs_remote=ok remotes=1') $r.Out
$r = Run @('vcs', 'push', 'origin', 'master')
Check 'vcs push' ($r.Code -eq 0 -and $r.Out -match 'vcs_push=ok remote=origin branch=master from=none to=[0-9a-f]{64}') $r.Out
$r = Run @('vcs', 'fetch', 'origin')
Check 'vcs fetch' ($r.Code -eq 0 -and $r.Out -match 'vcs_fetch=ok remote=origin refs=') $r.Out
$r = Run @('vcs', 'clone', $vcsBare, $vcsClone)
Check 'vcs clone' ($r.Code -eq 0 -and $r.Out -match 'vcs_clone=ok from=' -and $r.Out -match 'files=1') $r.Out
Push-Location $vcsClone
$r = Run @('vcs', 'rev-parse', 'HEAD')
Check 'vcs clone head' ($r.Code -eq 0 -and $r.Out -match ('vcs_rev=' + $vcsLocalHead)) $r.Out
Pop-Location
Pop-Location
Remove-Item $vcsRepo10 -Recurse -Force -ErrorAction SilentlyContinue
Remove-Item Env:VCS_AUTHOR_NAME,Env:VCS_AUTHOR_EMAIL,Env:VCS_AUTHOR_DATE -ErrorAction SilentlyContinue


$vcsRepo11 = Join-Path $env:TEMP ('vcsrepo11_' + [guid]::NewGuid().ToString('N').Substring(0,6))
New-Item -ItemType Directory -Path $vcsRepo11 | Out-Null
Push-Location $vcsRepo11
$env:VCS_AUTHOR_NAME = 'smoke'; $env:VCS_AUTHOR_EMAIL = 'smoke@example.com'; $env:VCS_AUTHOR_DATE = '1700000000 +0800'
$r = Run @('vcs', 'init', '.')
Set-Content -Path 'a.txt' -Value 'one' -NoNewline
$r = Run @('vcs', 'add', 'a.txt'); $r = Run @('vcs', 'commit', '-m', 'c1')
$r = Run @('vcs', 'rev-parse', 'HEAD'); $vcsC1 = [regex]::Match($r.Out, 'vcs_rev=([0-9a-f]{64})').Groups[1].Value
Set-Content -Path 'b.txt' -Value 'two' -NoNewline
$r = Run @('vcs', 'add', 'b.txt'); $r = Run @('vcs', 'commit', '-m', 'c2')
$r = Run @('vcs', 'rev-parse', 'HEAD'); $vcsC2 = [regex]::Match($r.Out, 'vcs_rev=([0-9a-f]{64})').Groups[1].Value
$r = Run @('vcs', 'reflog')
Check 'vcs reflog entries' ($r.Code -eq 0 -and $r.Out -match 'vcs_reflog=ok entries=2') $r.Out
$r = Run @('vcs', 'reset', '--soft', $vcsC1)
Check 'vcs reset soft' ($r.Code -eq 0 -and $r.Out -match 'vcs_reset=ok mode=soft target=') $r.Out
$r = Run @('vcs', 'reset', $vcsC2)
Check 'vcs reset mixed' ($r.Code -eq 0 -and $r.Out -match 'vcs_reset=ok mode=mixed target=') $r.Out
$r = Run @('vcs', 'reset', '--hard', $vcsC2)
Check 'vcs reset hard' ($r.Code -eq 0 -and $r.Out -match 'vcs_reset=ok mode=hard target=' -and (Test-Path 'b.txt')) $r.Out
Set-Content -Path 'orphan.txt' -Value 'orphan' -NoNewline
$r = Run @('vcs', 'hash-object', '-w', 'orphan.txt')
$r = Run @('vcs', 'gc', '--dry-run')
Check 'vcs gc dry-run' ($r.Code -eq 0 -and $r.Out -match 'vcs_gc=ok reachable=[0-9]+ pruned=0 dry_run=1') $r.Out
$r = Run @('vcs', 'gc')
Check 'vcs gc prune' ($r.Code -eq 0 -and $r.Out -match 'vcs_gc=ok reachable=[0-9]+ pruned=[1-9]') $r.Out
Pop-Location
Remove-Item $vcsRepo11 -Recurse -Force -ErrorAction SilentlyContinue
Remove-Item Env:VCS_AUTHOR_NAME,Env:VCS_AUTHOR_EMAIL,Env:VCS_AUTHOR_DATE -ErrorAction SilentlyContinue


$vcsRepo12 = Join-Path $env:TEMP ('vcsrepo12_' + [guid]::NewGuid().ToString('N').Substring(0,6))
New-Item -ItemType Directory -Path $vcsRepo12 | Out-Null
Push-Location $vcsRepo12
$env:VCS_AUTHOR_NAME = 'smoke'; $env:VCS_AUTHOR_EMAIL = 'smoke@example.com'; $env:VCS_AUTHOR_DATE = '1700000000 +0800'
$r = Run @('vcs', 'init', '.')
Set-Content -Path 'a.txt' -Value 'pack-one' -NoNewline
$r = Run @('vcs', 'add', 'a.txt'); $r = Run @('vcs', 'commit', '-m', 'pack work')
$r = Run @('vcs', 'rev-parse', 'HEAD'); $vcsPackHead = [regex]::Match($r.Out, 'vcs_rev=([0-9a-f]{64})').Groups[1].Value
$r = Run @('vcs', 'pack', '--prune')
Check 'vcs pack' ($r.Code -eq 0 -and $r.Out -match 'vcs_pack=ok objects=3 bytes=[0-9]+') $r.Out
$r = Run @('vcs', 'cat-file', '-t', $vcsPackHead)
Check 'vcs cat-file from pack' ($r.Code -eq 0 -and $r.Out -match 'vcs_type=commit') $r.Out
$r = Run @('vcs', 'verify', '--pack')
Check 'vcs verify pack' ($r.Code -eq 0 -and $r.Out -match 'vcs_verify=ok objects=3 source=pack') $r.Out
$r = Run @('vcs', 'unpack')
Check 'vcs unpack' ($r.Code -eq 0 -and $r.Out -match 'vcs_unpack=ok objects=3') $r.Out
$vcsPackFile = Join-Path $vcsRepo12 '.code\objects.pack'
[IO.File]::AppendAllText($vcsPackFile, 'x')
$r = Run @('vcs', 'verify', '--pack')
Check 'vcs verify corrupt' ($r.Code -ne 0 -and $r.Out -match 'corrupt pack') "$($r.Code) $($r.Out)"
Pop-Location
Remove-Item $vcsRepo12 -Recurse -Force -ErrorAction SilentlyContinue
Remove-Item Env:VCS_AUTHOR_NAME,Env:VCS_AUTHOR_EMAIL,Env:VCS_AUTHOR_DATE -ErrorAction SilentlyContinue


$vcsRepo13 = Join-Path $env:TEMP ('vcsrepo13_' + [guid]::NewGuid().ToString('N').Substring(0,6))
New-Item -ItemType Directory -Path $vcsRepo13 | Out-Null
$vcsBare2 = Join-Path $vcsRepo13 'remote2.git'
Push-Location $vcsRepo13
$env:VCS_AUTHOR_NAME = 'smoke'; $env:VCS_AUTHOR_EMAIL = 'smoke@example.com'; $env:VCS_AUTHOR_DATE = '1700000000 +0800'
$r = Run @('vcs', 'init', '.')
Set-Content -Path 'a.txt' -Value 'tags-one' -NoNewline
$r = Run @('vcs', 'add', 'a.txt'); $r = Run @('vcs', 'commit', '-m', 'tags work')
$r = Run @('vcs', 'tag', 'v1'); $r = Run @('vcs', 'tag', 'v2', '-m', 'release')
$r = Run @('vcs', 'init', '--bare', $vcsBare2); $r = Run @('vcs', 'remote', 'add', 'origin', $vcsBare2)
$r = Run @('vcs', 'push', 'origin', '--all')
Check 'vcs push all' ($r.Code -eq 0 -and $r.Out -match 'vcs_push_ref=ok branch=master ' -and $r.Out -match 'vcs_push=ok remote=origin refs=1') $r.Out
$r = Run @('vcs', 'push', 'origin', '--tags')
Check 'vcs push tags' ($r.Code -eq 0 -and $r.Out -match 'vcs_push_ref=ok branch=tag v1 ' -and $r.Out -match 'vcs_push=ok remote=origin refs=2') $r.Out
$r = Run @('vcs', 'fetch', 'origin', '--tags')
Check 'vcs fetch tags' ($r.Code -eq 0 -and $r.Out -match 'vcs_fetch=ok .* tags=[1-9]') $r.Out
$r = Run @('vcs', 'branch', 'topic'); $r = Run @('vcs', 'checkout', 'topic')
Set-Content -Path 't.txt' -Value 'topic' -NoNewline
$r = Run @('vcs', 'add', 't.txt'); $r = Run @('vcs', 'commit', '-m', 'topic work')
$r = Run @('vcs', 'checkout', 'master')
$r = Run @('vcs', 'push', 'origin', '--all')
Remove-Item (Join-Path $vcsBare2 '.code\refs\heads\topic') -Force -ErrorAction SilentlyContinue
$r = Run @('vcs', 'fetch', 'origin', '--prune')
Check 'vcs fetch prune' ($r.Code -eq 0 -and $r.Out -match 'vcs_fetch=ok .* pruned=[0-9]+') $r.Out
$r = Run @('vcs', 'gc', '--pack')
Check 'vcs gc pack' ($r.Code -eq 0 -and $r.Out -match 'vcs_gc=ok reachable=[0-9]+ pruned=[0-9]+ packed=[1-9]') $r.Out
$env:VCS_AUTHOR_NAME = 'smoke'; $env:VCS_AUTHOR_EMAIL = 'smoke@example.com'; $env:VCS_AUTHOR_DATE = '1700000000 +0800'
$r = Run @('vcs', 'rev-parse', 'HEAD'); $vcsPackHead2 = [regex]::Match($r.Out, 'vcs_rev=([0-9a-f]{64})').Groups[1].Value
$r = Run @('vcs', 'cat-file', '-t', $vcsPackHead2)
Check 'vcs gc pack readable' ($r.Code -eq 0 -and $r.Out -match 'vcs_type=commit') $r.Out
Pop-Location
Remove-Item $vcsRepo13 -Recurse -Force -ErrorAction SilentlyContinue
Remove-Item Env:VCS_AUTHOR_NAME,Env:VCS_AUTHOR_EMAIL,Env:VCS_AUTHOR_DATE -ErrorAction SilentlyContinue


$vcsRepo14 = Join-Path $env:TEMP ('vcsrepo14_' + [guid]::NewGuid().ToString('N').Substring(0,6))
New-Item -ItemType Directory -Path $vcsRepo14 | Out-Null
Push-Location $vcsRepo14
$env:VCS_AUTHOR_NAME = 'smoke'; $env:VCS_AUTHOR_EMAIL = 'smoke@example.com'; $env:VCS_AUTHOR_DATE = '1700000000 +0800'
$r = Run @('vcs', 'init', '.')
Set-Content -Path 'a.txt' -Value 'repack-one' -NoNewline
$r = Run @('vcs', 'add', 'a.txt'); $r = Run @('vcs', 'commit', '-m', 'repack work')
$r = Run @('vcs', 'rev-parse', 'HEAD'); $vcsRepackHead = [regex]::Match($r.Out, 'vcs_rev=([0-9a-f]{64})').Groups[1].Value
$r = Run @('vcs', 'pack', '--prune')
$r = Run @('vcs', 'verify', '--pack')
Check 'vcs pack v2 verify' ($r.Code -eq 0 -and $r.Out -match 'vcs_verify=ok objects=3 source=pack') $r.Out
$r = Run @('vcs', 'cat-file', '-t', $vcsRepackHead)
Check 'vcs cat-file packed v2' ($r.Code -eq 0 -and $r.Out -match 'vcs_type=commit') $r.Out
$r = Run @('vcs', 'repack')
Check 'vcs repack' ($r.Code -eq 0 -and $r.Out -match 'vcs_repack=ok objects=3 dropped=0 bytes=[0-9]+') $r.Out
$r = Run @('vcs', 'repack', '--dry-run')
Check 'vcs repack dry-run' ($r.Code -eq 0 -and $r.Out -match 'vcs_repack=ok objects=3 dropped=0.*dry_run=1') $r.Out
Set-Content -Path 'orphan2.txt' -Value 'orphan-two' -NoNewline
$r = Run @('vcs', 'hash-object', '-w', 'orphan2.txt')
$r = Run @('vcs', 'repack')
Check 'vcs repack drops unreachable' ($r.Code -eq 0 -and $r.Out -match 'vcs_repack=ok objects=3 dropped=[1-9]') $r.Out
Pop-Location
Remove-Item $vcsRepo14 -Recurse -Force -ErrorAction SilentlyContinue
Remove-Item Env:VCS_AUTHOR_NAME,Env:VCS_AUTHOR_EMAIL,Env:VCS_AUTHOR_DATE -ErrorAction SilentlyContinue


$vcsRepo15 = Join-Path $env:TEMP ('vcsrepo15_' + [guid]::NewGuid().ToString('N').Substring(0,6))
New-Item -ItemType Directory -Path $vcsRepo15 | Out-Null
Push-Location $vcsRepo15
$r = Run @('vcs', 'import-git', '.')
Check 'vcs import-git non-repo' ($r.Code -ne 0 -and $r.Out -match 'vcs_error:') "$($r.Code) $($r.Out)"
New-Item -ItemType Directory -Path '.git\objects\pack' -Force | Out-Null
[IO.File]::WriteAllText((Join-Path $vcsRepo15 '.git\objects\pack\pack-bad.idx'), 'garbage')
$r = Run @('vcs', 'import-git', '.')
Check 'vcs import-git bad pack' ($r.Code -ne 0 -and $r.Out -match 'invalid git pack') "$($r.Code) $($r.Out)"
$r = Run @('vcs', 'import-git', '.', '--bogus')
Check 'vcs import-git bad option' ($r.Code -ne 0) "$($r.Code) $($r.Out)"
Pop-Location
Remove-Item $vcsRepo15 -Recurse -Force -ErrorAction SilentlyContinue


$vcsRepo16 = Join-Path $env:TEMP ('vcsrepo16_' + [guid]::NewGuid().ToString('N').Substring(0,6))
New-Item -ItemType Directory -Path $vcsRepo16 | Out-Null
Push-Location $vcsRepo16
$r = Run @('vcs', 'init', '.')
Set-Content -Path 'a.txt' -Value 'export-one' -NoNewline
$r = Run @('vcs', 'add', 'a.txt'); $r = Run @('vcs', 'commit', '-m', 'export work')
$r = Run @('vcs', 'export-git')
Check 'vcs export-git missing arg' ($r.Code -ne 0) "$($r.Code) $($r.Out)"
New-Item -ItemType Directory -Path 'notempty' -Force | Out-Null
Set-Content -Path 'notempty\x.txt' -Value 'x' -NoNewline
$r = Run @('vcs', 'export-git', 'notempty')
Check 'vcs export-git nonempty dir' ($r.Code -ne 0 -and $r.Out -match 'vcs_error:') "$($r.Code) $($r.Out)"
$r = Run @('vcs', 'export-git', 'out.git', '--bogus')
Check 'vcs export-git bad option' ($r.Code -ne 0) "$($r.Code) $($r.Out)"
Pop-Location
Remove-Item $vcsRepo16 -Recurse -Force -ErrorAction SilentlyContinue


$vcsRepo17 = Join-Path $env:TEMP ('vcsrepo17_' + [guid]::NewGuid().ToString('N').Substring(0,6))
New-Item -ItemType Directory -Path $vcsRepo17 | Out-Null
Push-Location $vcsRepo17
$env:VCS_AUTHOR_NAME = 'smoke'; $env:VCS_AUTHOR_EMAIL = 'smoke@example.com'; $env:VCS_AUTHOR_DATE = '1700000000 +0800'
$r = Run @('vcs', 'init', '.')
Set-Content -Path 'a.txt' -Value 'export-two' -NoNewline
$r = Run @('vcs', 'add', 'a.txt'); $r = Run @('vcs', 'commit', '-m', 'export index work')
$r = Run @('vcs', 'export-git', 'out1.git')
Check 'vcs export-git index' ($r.Code -eq 0 -and $r.Out -match 'vcs_export_git=ok .*index=1') $r.Out
$vcsIdxFile = Join-Path $vcsRepo17 'out1.git\.git\index'
$vcsIdxMagic = ''
if(Test-Path $vcsIdxFile){ $vcsIdxMagic = (Get-Content $vcsIdxFile -Encoding Byte -TotalCount 4 | ForEach-Object { [char]$_ }) -join '' }
Check 'vcs export-git index dirc' ($vcsIdxMagic -eq 'DIRC') $vcsIdxMagic
$r = Run @('vcs', 'export-git', 'out2.git', '--worktree')
Check 'vcs export-git worktree' ($r.Code -eq 0 -and $r.Out -match 'worktree=1' -and (Test-Path (Join-Path $vcsRepo17 'out2.git\a.txt'))) $r.Out
$r = Run @('vcs', 'export-git', 'out3.git', '--packed-refs')
$vcsPacked = Join-Path $vcsRepo17 'out3.git\.git\packed-refs'
Check 'vcs export-git packed refs' ($r.Code -eq 0 -and $r.Out -match 'packed_refs=1' -and (Test-Path $vcsPacked) -and ((Get-Content $vcsPacked -Raw) -match 'refs/heads/master')) $r.Out
$r = Run @('vcs', 'export-git', 'out4.git', '--worktree')
$vcsRealIdx = Join-Path $vcsRepo17 'out4.git\.git\index'
$vcsRealMtime = 0
$vcsRealSize = 0
if(Test-Path $vcsRealIdx){
    $vcsRealBytes = [IO.File]::ReadAllBytes($vcsRealIdx)
    if($vcsRealBytes.Length -ge 52){
        $vcsRealMtime = ([int]$vcsRealBytes[20] -shl 24) -bor ([int]$vcsRealBytes[21] -shl 16) -bor ([int]$vcsRealBytes[22] -shl 8) -bor [int]$vcsRealBytes[23]
        $vcsRealSize = ([int]$vcsRealBytes[48] -shl 24) -bor ([int]$vcsRealBytes[49] -shl 16) -bor ([int]$vcsRealBytes[50] -shl 8) -bor [int]$vcsRealBytes[51]
    }
}
Check 'vcs export-git real stat' ($r.Code -eq 0 -and $r.Out -match 'stat=real' -and $vcsRealMtime -gt 0 -and $vcsRealSize -gt 0) $r.Out
$r = Run @('vcs', 'export-git', 'out5.git', '--worktree', '--no-stat')
$vcsNoStatIdx = Join-Path $vcsRepo17 'out5.git\.git\index'
$vcsNoStatZero = $false
$vcsNoStatLegacy = $false
if(Test-Path $vcsNoStatIdx){
    $vcsNoStatBytes = [IO.File]::ReadAllBytes($vcsNoStatIdx)
    $vcsNoStatZero = ($vcsNoStatBytes.Length -ge 52)
    if($vcsNoStatZero){
        for($vcsI = 12; $vcsI -lt 52; $vcsI++){
            if($vcsI -ge 36 -and $vcsI -lt 40){ continue }
            if($vcsNoStatBytes[$vcsI] -ne 0){ $vcsNoStatZero = $false; break }
        }
    }
    if(Test-Path $vcsIdxFile){
        $vcsNoStatLegacy = ((Get-FileHash $vcsNoStatIdx -Algorithm SHA256).Hash -eq (Get-FileHash $vcsIdxFile -Algorithm SHA256).Hash)
    }
}
Check 'vcs export-git no-stat' ($r.Code -eq 0 -and $r.Out -match 'stat=zero' -and $vcsNoStatZero -and $vcsNoStatLegacy) $r.Out
Pop-Location
Remove-Item $vcsRepo17 -Recurse -Force -ErrorAction SilentlyContinue
Remove-Item Env:VCS_AUTHOR_NAME,Env:VCS_AUTHOR_EMAIL,Env:VCS_AUTHOR_DATE -ErrorAction SilentlyContinue


$vcsRepo18 = Join-Path $env:TEMP ('vcsrepo18_' + [guid]::NewGuid().ToString('N').Substring(0,6))
New-Item -ItemType Directory -Path $vcsRepo18 | Out-Null
Push-Location $vcsRepo18
$env:VCS_AUTHOR_NAME = 'smoke'; $env:VCS_AUTHOR_EMAIL = 'smoke@example.com'; $env:VCS_AUTHOR_DATE = '1700000000 +0800'
$r = Run @('vcs', 'init', '.')
Set-Content -Path 'a.txt' -Value 'packrefs-one' -NoNewline
$r = Run @('vcs', 'add', 'a.txt'); $r = Run @('vcs', 'commit', '-m', 'packrefs work')
$r = Run @('vcs', 'branch', 'dev'); $r = Run @('vcs', 'tag', 'v1')
$r = Run @('vcs', 'pack-refs')
$vcsPackedRefs = Join-Path $vcsRepo18 '.code\packed-refs'
Check 'vcs pack-refs' ($r.Code -eq 0 -and $r.Out -match 'vcs_pack_refs=ok refs=' -and (Test-Path $vcsPackedRefs) -and ((Get-Content $vcsPackedRefs -Raw) -match 'refs/heads/master')) $r.Out
$r = Run @('vcs', 'pack-refs', '--prune')
$vcsLooseMaster = Join-Path $vcsRepo18 '.code\refs\heads\master'
Check 'vcs pack-refs prune' ($r.Code -eq 0 -and $r.Out -match 'pruned=[1-9]' -and -not (Test-Path $vcsLooseMaster)) $r.Out
$r = Run @('vcs', 'rev-parse', 'master')
Check 'vcs pack-refs resolve' ($r.Code -eq 0 -and $r.Out -match 'vcs_rev=[0-9a-f]{64}') $r.Out
$vcsEmpty = Join-Path $vcsRepo18 'emptyrepo'
New-Item -ItemType Directory -Path $vcsEmpty | Out-Null
Push-Location $vcsEmpty
$r = Run @('vcs', 'init', '.')
$r = Run @('vcs', 'pack-refs')
Check 'vcs pack-refs no refs' ($r.Code -ne 0 -and $r.Out -match 'no refs to pack') "$($r.Code) $($r.Out)"
Pop-Location
Pop-Location
Remove-Item $vcsRepo18 -Recurse -Force -ErrorAction SilentlyContinue
Remove-Item Env:VCS_AUTHOR_NAME,Env:VCS_AUTHOR_EMAIL,Env:VCS_AUTHOR_DATE -ErrorAction SilentlyContinue


$vcsRepo19 = Join-Path $env:TEMP ('vcsrepo19_' + [guid]::NewGuid().ToString('N').Substring(0,6))
New-Item -ItemType Directory -Path $vcsRepo19 | Out-Null
$vcsBare3 = Join-Path $vcsRepo19 'remote3.git'
Push-Location $vcsRepo19
$env:VCS_AUTHOR_NAME = 'smoke'; $env:VCS_AUTHOR_EMAIL = 'smoke@example.com'; $env:VCS_AUTHOR_DATE = '1700000000 +0800'
$r = Run @('vcs', 'init', '.')
Set-Content -Path 'a.txt' -Value 'remote3-one' -NoNewline
$r = Run @('vcs', 'add', 'a.txt'); $r = Run @('vcs', 'commit', '-m', 'r3 c1')
$r = Run @('vcs', 'rev-parse', 'HEAD'); $vcsR3C1 = [regex]::Match($r.Out, 'vcs_rev=([0-9a-f]{64})').Groups[1].Value
$r = Run @('vcs', 'init', '--bare', $vcsBare3); $r = Run @('vcs', 'remote', 'add', 'origin', $vcsBare3)
$r = Run @('vcs', 'push', 'origin', 'master')
Push-Location $vcsBare3; $r = Run @('vcs', 'pack-refs', '--prune'); Pop-Location
Set-Content -Path 'a.txt' -Value 'remote3-two' -NoNewline
$r = Run @('vcs', 'add', 'a.txt'); $r = Run @('vcs', 'commit', '-m', 'r3 c2')
$r = Run @('vcs', 'rev-parse', 'HEAD'); $vcsR3C2 = [regex]::Match($r.Out, 'vcs_rev=([0-9a-f]{64})').Groups[1].Value
$r = Run @('vcs', 'push', 'origin', 'master')
Check 'vcs push packed remote ff' ($r.Code -eq 0 -and $r.Out -match 'vcs_push=ok remote=origin branch=master from=[0-9a-f]{64}') $r.Out
Push-Location $vcsBare3; $r = Run @('vcs', 'pack-refs', '--prune'); Pop-Location
$r = Run @('vcs', 'reset', '--hard', $vcsR3C1)
Set-Content -Path 'a.txt' -Value 'remote3-three' -NoNewline
$r = Run @('vcs', 'add', 'a.txt'); $r = Run @('vcs', 'commit', '-m', 'r3 c3 diverged')
$r = Run @('vcs', 'push', 'origin', 'master')
Check 'vcs push packed remote non-ff' ($r.Code -ne 0 -and $r.Out -match 'non-fast-forward') "$($r.Code) $($r.Out)"
$vcsPackedRemote = Join-Path $vcsBare3 '.code\packed-refs'
[IO.File]::AppendAllText($vcsPackedRemote, 'broken line without oid')
$r = Run @('vcs', 'fetch', 'origin')
Check 'vcs packed remote corrupt refs' ($r.Code -ne 0) "$($r.Code) $($r.Out)"
Pop-Location
Remove-Item $vcsRepo19 -Recurse -Force -ErrorAction SilentlyContinue
Remove-Item Env:VCS_AUTHOR_NAME,Env:VCS_AUTHOR_EMAIL,Env:VCS_AUTHOR_DATE -ErrorAction SilentlyContinue


$vcsRepo20 = Join-Path $env:TEMP ('vcsrepo20_' + [guid]::NewGuid().ToString('N').Substring(0,6))
New-Item -ItemType Directory -Path $vcsRepo20 | Out-Null
Push-Location $vcsRepo20
$env:VCS_AUTHOR_NAME = 'smoke'; $env:VCS_AUTHOR_EMAIL = 'smoke@example.com'; $env:VCS_AUTHOR_DATE = '1700000000 +0800'
$r = Run @('vcs', 'init', '.')
Set-Content -Path 'a.txt' -Value 'del-one' -NoNewline
$r = Run @('vcs', 'add', 'a.txt'); $r = Run @('vcs', 'commit', '-m', 'del c1')
$r = Run @('vcs', 'branch', 'merged'); $r = Run @('vcs', 'branch', 'unmerged')
$r = Run @('vcs', 'checkout', 'unmerged')
Set-Content -Path 'u.txt' -Value 'unmerged' -NoNewline
$r = Run @('vcs', 'add', 'u.txt'); $r = Run @('vcs', 'commit', '-m', 'unmerged work')
$r = Run @('vcs', 'checkout', 'master')
$r = Run @('vcs', 'tag', 'vdel')
$r = Run @('vcs', 'branch', '-d', 'merged')
Check 'vcs branch delete' ($r.Code -eq 0 -and $r.Out -match 'vcs_branch_delete=ok name=merged') $r.Out
$r = Run @('vcs', 'branch', '-d', 'master')
Check 'vcs branch delete current' ($r.Code -ne 0) "$($r.Code) $($r.Out)"
$r = Run @('vcs', 'branch', '-d', 'unmerged')
$vcsUnmergedRefused = ($r.Code -ne 0)
$r = Run @('vcs', 'branch', '-D', 'unmerged')
Check 'vcs branch force delete' ($vcsUnmergedRefused -and $r.Code -eq 0 -and $r.Out -match 'vcs_branch_delete=ok name=unmerged') $r.Out
$r = Run @('vcs', 'tag', '-d', 'vdel')
$r2 = Run @('vcs', 'tag')
Check 'vcs tag delete' ($r.Code -eq 0 -and $r.Out -match 'vcs_tag_delete=ok name=vdel' -and $r2.Out -notmatch 'vdel') $r.Out
Pop-Location
Remove-Item $vcsRepo20 -Recurse -Force -ErrorAction SilentlyContinue
Remove-Item Env:VCS_AUTHOR_NAME,Env:VCS_AUTHOR_EMAIL,Env:VCS_AUTHOR_DATE -ErrorAction SilentlyContinue


$vcsRepo21 = Join-Path $env:TEMP ('vcsrepo21_' + [guid]::NewGuid().ToString('N').Substring(0,6))
New-Item -ItemType Directory -Path $vcsRepo21 | Out-Null
$vcsBare4 = Join-Path $vcsRepo21 'remote4.git'
$vcsClone4 = Join-Path $vcsRepo21 'clone4'
Push-Location $vcsRepo21
$env:VCS_AUTHOR_NAME = 'smoke'; $env:VCS_AUTHOR_EMAIL = 'smoke@example.com'; $env:VCS_AUTHOR_DATE = '1700000000 +0800'
$r = Run @('vcs', 'init', '.')
Set-Content -Path 'a.txt' -Value 'p132-one' -NoNewline
$r = Run @('vcs', 'add', 'a.txt'); $r = Run @('vcs', 'commit', '-m', 'p132 c1')
$r = Run @('vcs', 'branch', 'topic'); $r = Run @('vcs', 'tag', 'v1')
$r = Run @('vcs', 'init', '--bare', $vcsBare4); $r = Run @('vcs', 'remote', 'add', 'origin', $vcsBare4)
$r = Run @('vcs', 'push', 'origin', '--all'); $r = Run @('vcs', 'push', 'origin', '--tags')
$r = Run @('vcs', 'fetch', 'origin', '--tags')
Push-Location $vcsBare4
$r = Run @('vcs', 'branch', '-D', 'topic'); $r = Run @('vcs', 'tag', '-d', 'v1')
$r = Run @('vcs', 'pack-refs', '--prune'); $r = Run @('vcs', 'gc', '--pack')
Pop-Location
$r = Run @('vcs', 'fetch', 'origin', '--prune')
Check 'vcs fetch prune delete_ref' ($r.Code -eq 0 -and $r.Out -match 'pruned=[1-9]') $r.Out
$r = Run @('vcs', 'rev-parse', 'refs/remotes/origin/topic')
Check 'vcs fetch prune no resurrect' ($r.Code -ne 0) "$($r.Code) $($r.Out)"
$r = Run @('vcs', 'fetch', 'origin', '--tags', '--prune')
$r2 = Run @('vcs', 'tag')
Check 'vcs fetch tags prune' ($r.Code -eq 0 -and $r2.Out -notmatch 'v1') $r2.Out
Set-Content -Path 'b.txt' -Value 'p132-two' -NoNewline
$r = Run @('vcs', 'add', 'b.txt'); $r = Run @('vcs', 'commit', '-m', 'p132 c2')
$r = Run @('vcs', 'push', 'origin', 'master')
Check 'vcs push packed remote' ($r.Code -eq 0 -and $r.Out -match 'vcs_push=ok remote=origin branch=master') $r.Out
$r = Run @('vcs', 'clone', $vcsBare4, $vcsClone4)
Check 'vcs clone packed remote' ($r.Code -eq 0 -and $r.Out -match 'vcs_clone=ok' -and $r.Out -match 'files=2') $r.Out
Pop-Location
Remove-Item $vcsRepo21 -Recurse -Force -ErrorAction SilentlyContinue
Remove-Item Env:VCS_AUTHOR_NAME,Env:VCS_AUTHOR_EMAIL,Env:VCS_AUTHOR_DATE -ErrorAction SilentlyContinue


$vcsRepo22 = Join-Path $env:TEMP ('vcsrepo22_' + [guid]::NewGuid().ToString('N').Substring(0,6))
New-Item -ItemType Directory -Path $vcsRepo22 | Out-Null
$vcsBare5 = Join-Path $vcsRepo22 'remote5.git'
$vcsClone5 = Join-Path $vcsRepo22 'clone5'
Push-Location $vcsRepo22
$env:VCS_AUTHOR_NAME = 'smoke'; $env:VCS_AUTHOR_EMAIL = 'smoke@example.com'; $env:VCS_AUTHOR_DATE = '1700000000 +0800'
$r = Run @('vcs', 'init', '.')
Set-Content -Path 'a.txt' -Value 'lease-one' -NoNewline
$r = Run @('vcs', 'add', 'a.txt'); $r = Run @('vcs', 'commit', '-m', 'lease c1')
$r = Run @('vcs', 'init', '--bare', $vcsBare5); $r = Run @('vcs', 'remote', 'add', 'origin', $vcsBare5)
$r = Run @('vcs', 'push', 'origin', 'master'); $r = Run @('vcs', 'fetch', 'origin')
$r = Run @('vcs', 'clone', $vcsBare5, $vcsClone5)
Push-Location $vcsClone5
$r = Run @('vcs', 'remote', 'add', 'origin', $vcsBare5)
Set-Content -Path 'c.txt' -Value 'clone-work' -NoNewline
$r = Run @('vcs', 'add', 'c.txt'); $r = Run @('vcs', 'commit', '-m', 'lease c4')
$r = Run @('vcs', 'push', 'origin', 'master')
Pop-Location
Set-Content -Path 'a.txt' -Value 'lease-two' -NoNewline
$r = Run @('vcs', 'add', 'a.txt'); $r = Run @('vcs', 'commit', '-m', 'lease c2')
$r = Run @('vcs', 'push', 'origin', 'master')
Check 'vcs push non-ff lease base' ($r.Code -ne 0 -and $r.Out -match 'non-fast-forward') "$($r.Code) $($r.Out)"
$r = Run @('vcs', 'push', 'origin', 'master', '--force-with-lease')
Check 'vcs force-with-lease stale' ($r.Code -ne 0 -and $r.Out -match 'stale') "$($r.Code) $($r.Out)"
$r = Run @('vcs', 'fetch', 'origin')
$r = Run @('vcs', 'push', 'origin', 'master', '--force-with-lease')
Check 'vcs force-with-lease ok' ($r.Code -eq 0 -and $r.Out -match 'vcs_push=ok remote=origin branch=master') $r.Out
Pop-Location
Remove-Item $vcsRepo22 -Recurse -Force -ErrorAction SilentlyContinue
Remove-Item Env:VCS_AUTHOR_NAME,Env:VCS_AUTHOR_EMAIL,Env:VCS_AUTHOR_DATE -ErrorAction SilentlyContinue


$vcsRepo23 = Join-Path $env:TEMP ('vcsrepo23_' + [guid]::NewGuid().ToString('N').Substring(0,6))
New-Item -ItemType Directory -Path $vcsRepo23 | Out-Null
$vcsBare6 = Join-Path $vcsRepo23 'remote6.git'
Push-Location $vcsRepo23
$env:VCS_AUTHOR_NAME = 'smoke'; $env:VCS_AUTHOR_EMAIL = 'smoke@example.com'; $env:VCS_AUTHOR_DATE = '1700000000 +0800'
$r = Run @('vcs', 'init', '.')
Set-Content -Path 'a.txt' -Value 'packwrite-one' -NoNewline
$r = Run @('vcs', 'add', 'a.txt'); $r = Run @('vcs', 'commit', '-m', 'pw c1')
$r = Run @('vcs', 'init', '--bare', $vcsBare6); $r = Run @('vcs', 'remote', 'add', 'origin', $vcsBare6)
$r = Run @('vcs', 'push', 'origin', 'master')
Check 'vcs push no pack' ($r.Code -eq 0 -and $r.Out -match 'vcs_push=ok .*packed=0') $r.Out
Push-Location $vcsBare6; $r = Run @('vcs', 'gc', '--pack'); Pop-Location
Set-Content -Path 'b.txt' -Value 'packwrite-two' -NoNewline
$r = Run @('vcs', 'add', 'b.txt'); $r = Run @('vcs', 'commit', '-m', 'pw c2')
$r = Run @('vcs', 'push', 'origin', 'master')
Check 'vcs push folds remote pack' ($r.Code -eq 0 -and $r.Out -match 'vcs_push=ok .*packed=[1-9]') $r.Out
$vcsRemoteLoose = @(Get-ChildItem (Join-Path $vcsBare6 '.code\objects') -Recurse -File -ErrorAction SilentlyContinue | Where-Object { $_.Name -match '^[0-9a-f]{62}$' })
Check 'vcs push remote loose cleared' ($vcsRemoteLoose.Count -eq 0) ("loose=" + $vcsRemoteLoose.Count)
[IO.File]::AppendAllText((Join-Path $vcsBare6 '.code\objects.pack'), 'x')
Set-Content -Path 'c.txt' -Value 'packwrite-three' -NoNewline
$r = Run @('vcs', 'add', 'c.txt'); $r = Run @('vcs', 'commit', '-m', 'pw c3')
$r = Run @('vcs', 'push', 'origin', 'master')
Check 'vcs push corrupt remote pack' ($r.Code -ne 0 -and $r.Out -match 'remote pack update failed') "$($r.Code) $($r.Out)"
Pop-Location
Remove-Item $vcsRepo23 -Recurse -Force -ErrorAction SilentlyContinue
Remove-Item Env:VCS_AUTHOR_NAME,Env:VCS_AUTHOR_EMAIL,Env:VCS_AUTHOR_DATE -ErrorAction SilentlyContinue


# P146: gitlink (160000) 起步 —— 真实 git 仓库夹具 + 手工构造的 32 字节 DIRC 索引
# 无 git 时两条断言按 oracle 惯例 skip-as-pass（detail 记 git not found (skipped)），
# 保证默认门禁在无 git 环境仍是 623/623；git 对拍在 vcs_oracle/门禁层另做。
$vcsGitCmd = Get-Command -Name 'git.exe' -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
if ($null -eq $vcsGitCmd) {
    $vcsGitCmd = Get-Command -Name 'git' -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
}
$vcsGitlinkStageOk = $true
$vcsGitlinkExportOk = $true
$vcsGitlinkDetail = 'git not found (skipped)'
if ($null -ne $vcsGitCmd) {
    $vcsGit = $vcsGitCmd.Path
    $vcsGitlinkOid = '1111111111111111111111111111111111111111'
    $vcsRepo24 = Join-Path $env:TEMP ('vcsrepo24_' + [guid]::NewGuid().ToString('N').Substring(0,6))
    New-Item -ItemType Directory -Path $vcsRepo24 | Out-Null
    Push-Location $vcsRepo24
    $null = & $vcsGit init -q .
    $null = & $vcsGit config user.name smoke
    $null = & $vcsGit config user.email smoke@example.com
    Set-Content -Path 'a.txt' -Value 'gitlink-one' -NoNewline
    $null = & $vcsGit add a.txt
    # real git index with a gitlink entry: git update-index --add --cacheinfo 160000,<oid>,sub
    $null = & $vcsGit update-index --add --cacheinfo "160000,$vcsGitlinkOid,sub"
    $vcsGitTree = ([string](& $vcsGit write-tree)).Trim()
    $vcsGitCommit = ([string](& $vcsGit commit-tree $vcsGitTree -m 'gitlink fixture')).Trim()
    $null = & $vcsGit update-ref refs/heads/master $vcsGitCommit
    $null = & $vcsGit symbolic-ref HEAD refs/heads/master
    # import-git only reads <git-dir>/objects/pack, so the fixture must be repacked
    $null = & $vcsGit repack -adq
    $r = Run @('vcs', 'ls-files', '--stage')
    $vcsGitIndexOk = ($r.Code -eq 0 -and $r.Out -match ('vcs_ls_files_line 160000 ' + $vcsGitlinkOid + ' 0 sub'))
    # native .code DIRC v2 index with the 32 byte placeholder (40 hex sha1 + 24 zero hex):
    # the same gitlink must display as a 64 hex object name
    $vcsRepo25 = Join-Path $env:TEMP ('vcsrepo25_' + [guid]::NewGuid().ToString('N').Substring(0,6))
    New-Item -ItemType Directory -Path $vcsRepo25 | Out-Null
    Push-Location $vcsRepo25
    $null = Run @('vcs', 'init', '.')
    $vcsIdxBytes = New-Object 'System.Collections.Generic.List[byte]'
    $vcsIdxBytes.AddRange([byte[]]@(0x44, 0x49, 0x52, 0x43, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x01))
    $vcsIdxStat = New-Object byte[] 40
    $vcsIdxStat[26] = 0xe0   # mode 0160000 in stat word 6 (big endian 00 00 e0 00)
    $vcsIdxBytes.AddRange($vcsIdxStat)
    $vcsIdxOid = New-Object byte[] 32
    for ($vcsI = 0; $vcsI -lt 20; $vcsI++) { $vcsIdxOid[$vcsI] = [Convert]::ToByte($vcsGitlinkOid.Substring($vcsI * 2, 2), 16) }
    $vcsIdxBytes.AddRange($vcsIdxOid)
    $vcsIdxBytes.AddRange([byte[]]@(0x00, 0x03))             # flags: name length 3, stage 0
    $vcsIdxBytes.AddRange([byte[]]@(0x73, 0x75, 0x62, 0x00, 0x00, 0x00))  # "sub" + NUL + padding
    $vcsIdxBytes.AddRange([Security.Cryptography.SHA256]::Create().ComputeHash($vcsIdxBytes.ToArray()))
    [IO.File]::WriteAllBytes((Join-Path $vcsRepo25 '.code\index'), $vcsIdxBytes.ToArray())
    $r = Run @('vcs', 'ls-files', '--stage')
    $vcsStageOut = $r.Out
    $vcsNativeIndexOk = ($r.Code -eq 0 -and $r.Out -match ('vcs_ls_files_line 160000 ' + $vcsGitlinkOid + '0{24} 0 sub'))
    $vcsGitlinkStageOk = ($vcsGitIndexOk -and $vcsNativeIndexOk)
    Pop-Location
    Remove-Item $vcsRepo25 -Recurse -Force -ErrorAction SilentlyContinue
    # import writes the 160000 tree entry as the zero padded placeholder; export-git keeps the
    # tree entry and the DIRC 0160000 index entry, and --worktree skips the gitlink path
    $r = Run @('vcs', 'import-git', '.')
    $vcsImportOk = ($r.Code -eq 0 -and $r.Out -match 'vcs_import_git=ok objects=3 trees=1 commits=1')
    $r = Run @('vcs', 'export-git', 'out1.git')
    $vcsExportDefault = ($r.Code -eq 0 -and $r.Out -match 'vcs_export_git=ok .*index=1 worktree=0')
    $r = Run @('vcs', 'export-git', 'out2.git', '--worktree')
    $vcsExportWorktree = ($r.Code -eq 0 -and $r.Out -match 'vcs_export_git=ok .*worktree=1')
    $vcsOut1Git = Join-Path $vcsRepo24 'out1.git'
    $vcsOut2Git = Join-Path $vcsRepo24 'out2.git'
    $vcsOut1Tree = $false
    $vcsOut1Index = $false
    $vcsOut1Fsck = $false
    if ($vcsExportDefault -and (Test-Path (Join-Path $vcsOut1Git '.git\index'))) {
        $vcsOut1Tree = ((& $vcsGit -C $vcsOut1Git ls-tree -r HEAD 2>&1 | Out-String) -match ('160000 commit ' + $vcsGitlinkOid + '\ssub'))
        $vcsOut1Index = ((& $vcsGit -C $vcsOut1Git ls-files --stage 2>&1 | Out-String) -match ('160000 ' + $vcsGitlinkOid + ' 0\ssub'))
        & $vcsGit -C $vcsOut1Git fsck --strict 2>&1 | Out-Null
        $vcsOut1Fsck = ($LASTEXITCODE -eq 0)
    }
    $vcsOut2Worktree = $false
    $vcsOut2Index = $false
    $vcsOut2VcsIndex = $false
    if ($vcsExportWorktree -and (Test-Path (Join-Path $vcsOut2Git '.git\index'))) {
        $vcsOut2Worktree = ((Test-Path (Join-Path $vcsOut2Git 'a.txt')) -and -not (Test-Path (Join-Path $vcsOut2Git 'sub')))
        $vcsOut2Index = ((& $vcsGit -C $vcsOut2Git ls-files --stage 2>&1 | Out-String) -match ('160000 ' + $vcsGitlinkOid + ' 0\ssub'))
        Push-Location $vcsOut2Git
        $r = Run @('vcs', 'ls-files', '--stage')
        $vcsOut2VcsIndex = ($r.Code -eq 0 -and $r.Out -match ('vcs_ls_files_line 160000 ' + $vcsGitlinkOid + ' 0 sub'))
        Pop-Location
    }
    $vcsGitlinkExportOk = ($vcsImportOk -and $vcsExportDefault -and $vcsExportWorktree -and $vcsOut1Tree -and $vcsOut1Index -and $vcsOut1Fsck -and $vcsOut2Worktree -and $vcsOut2Index -and $vcsOut2VcsIndex)
    $vcsGitlinkDetail = "import=$vcsImportOk default=$vcsExportDefault worktree=$vcsExportWorktree tree=$vcsOut1Tree index=$vcsOut1Index fsck=$vcsOut1Fsck out2=$vcsOut2Worktree/$vcsOut2Index/$vcsOut2VcsIndex"
    Pop-Location
    Remove-Item $vcsRepo24 -Recurse -Force -ErrorAction SilentlyContinue
}
Check 'vcs ls-files gitlink stage' $vcsGitlinkStageOk $(if ($vcsGitlinkDetail -eq 'git not found (skipped)') { $vcsGitlinkDetail } else { $vcsStageOut })
Check 'vcs export-git gitlink preserve' $vcsGitlinkExportOk $vcsGitlinkDetail

# P147: read-only .gitmodules listing + gitlink status/checkout semantics
# fixture A: a plain .code repository with a handwritten .gitmodules (no git needed):
# count=0 without the file, one "vcs_submodule_line <name> <path> <url>" per section sorted
# by path, a summary count, and exit 1 for a malformed file (missing url). If git is
# available the same file is parsed by "git config -f" as the name/path/url oracle.
$vcsSubmoduleOk = $false
$vcsSubmoduleDetail = 'not run'
$vcsCheckoutGitlinkOk = $false
$vcsCheckoutGitlinkDetail = 'not run'
$vcsRepo26 = Join-Path $env:TEMP ('vcsrepo26_' + [guid]::NewGuid().ToString('N').Substring(0,6))
New-Item -ItemType Directory -Path $vcsRepo26 | Out-Null
Push-Location $vcsRepo26
$null = Run @('vcs', 'init', '.')
$r = Run @('vcs', 'submodule')
$vcsSubNone = ($r.Code -eq 0 -and $r.Out -match 'vcs_submodule=ok count=0' -and $r.Out -notmatch 'vcs_submodule_line')
# the beta section is written first on purpose: the output is sorted by path (alpha first)
$vcsGm = "[submodule `"beta`"]`n`tpath = tools/beta`n`turl = ../beta.git`n[submodule `"alpha`"]`n`tpath = libs/alpha`n`turl = https://example.com/alpha.git`n"
[IO.File]::WriteAllText((Join-Path (Get-Location).Path '.gitmodules'), $vcsGm)
$r = Run @('vcs', 'submodule')
$vcsSubList = ($r.Code -eq 0 -and $r.Out -match 'vcs_submodule_line alpha libs/alpha https://example\.com/alpha\.git' -and $r.Out -match 'vcs_submodule_line beta tools/beta \.\./beta\.git' -and $r.Out -match 'vcs_submodule=ok count=2')
$vcsSubOrder = ($r.Out.IndexOf('vcs_submodule_line alpha') -ge 0 -and $r.Out.IndexOf('vcs_submodule_line alpha') -lt $r.Out.IndexOf('vcs_submodule_line beta'))
[IO.File]::WriteAllText((Join-Path (Get-Location).Path '.gitmodules'), "[submodule `"alpha`"]`n`tpath = libs/alpha`n")
$r = Run @('vcs', 'submodule')
$vcsSubBad = ($r.Code -eq 1 -and $r.Out -match 'vcs_error: invalid \.gitmodules: .*has no url')
[IO.File]::WriteAllText((Join-Path (Get-Location).Path '.gitmodules'), $vcsGm)
$vcsSubOracle = $true
if ($null -ne $vcsGitCmd) {
    $vcsCfg = ((& $vcsGitCmd.Path config -f (Join-Path (Get-Location).Path '.gitmodules') --get-regexp '^submodule\..*\.(path|url)$') | Out-String)
    $vcsSubOracle = ($vcsCfg -match 'submodule\.alpha\.path libs/alpha' -and $vcsCfg -match 'submodule\.alpha\.url https://example\.com/alpha\.git' -and $vcsCfg -match 'submodule\.beta\.path tools/beta' -and $vcsCfg -match 'submodule\.beta\.url \.\./beta\.git')
}
Pop-Location
Remove-Item $vcsRepo26 -Recurse -Force -ErrorAction SilentlyContinue
$vcsSubmoduleOk = ($vcsSubNone -and $vcsSubList -and $vcsSubOrder -and $vcsSubBad -and $vcsSubOracle)
$vcsSubmoduleDetail = "none=$vcsSubNone list=$vcsSubList order=$vcsSubOrder bad=$vcsSubBad oracle=$vcsSubOracle"

# fixture B (needs git): a real git work tree with a mode 160000 gitlink plus .gitmodules is
# imported with import-git; "vcs submodule" lists the same path as "git submodule status",
# then checkout imported/master must succeed without creating the submodule directory and
# "vcs status --porcelain" must report the gitlink as "_M sub" (work tree column M, no "??"
# line for the absent submodule); the two commands share the P146 zero padded placeholder.
if ($null -ne $vcsGitCmd) {
    $vcsGit = $vcsGitCmd.Path
    $vcsGitlinkOidB = '1111111111111111111111111111111111111111'
    $vcsRepo27 = Join-Path $env:TEMP ('vcsrepo27_' + [guid]::NewGuid().ToString('N').Substring(0,6))
    New-Item -ItemType Directory -Path $vcsRepo27 | Out-Null
    Push-Location $vcsRepo27
    $null = & $vcsGit init -q .
    $null = & $vcsGit config user.name smoke
    $null = & $vcsGit config user.email smoke@example.com
    Set-Content -Path 'a.txt' -Value 'gitlink-one' -NoNewline
    [IO.File]::WriteAllText((Join-Path (Get-Location).Path '.gitmodules'), "[submodule `"sub`"]`n`tpath = sub`n`turl = https://example.com/sub.git`n")
    $null = & $vcsGit add a.txt .gitmodules
    $null = & $vcsGit update-index --add --cacheinfo "160000,$vcsGitlinkOidB,sub"
    $null = & $vcsGit commit -qm 'gitlink fixture'
    $vcsGitCommitOk = ($LASTEXITCODE -eq 0)
    $null = & $vcsGit repack -adq
    $null = Run @('vcs', 'init', '.')
    $r = Run @('vcs', 'import-git', '.')
    $vcsImportOk = ($r.Code -eq 0 -and $r.Out -match 'vcs_import_git=ok')
    $r = Run @('vcs', 'submodule')
    $vcsSubFixtureOk = ($r.Code -eq 0 -and $r.Out -match 'vcs_submodule_line sub sub https://example\.com/sub\.git' -and $r.Out -match 'vcs_submodule=ok count=1')
    $vcsSubStatus = ((& $vcsGit submodule status) | Out-String)
    $vcsSubStatusOk = ($vcsSubStatus -match ($vcsGitlinkOidB + ' sub'))
    Remove-Item -Force -Recurse a.txt, .gitmodules, .git -ErrorAction SilentlyContinue
    $r = Run @('vcs', 'checkout', 'imported/master')
    $vcsCheckoutCodeOk = ($r.Code -eq 0 -and $r.Out -match 'vcs_checkout=ok target=imported/master mode=branch files=3')
    $vcsNoSubDir = -not (Test-Path 'sub')
    $vcsFilesOk = ((Test-Path 'a.txt') -and (Test-Path '.gitmodules'))
    $r = Run @('vcs', 'status', '--porcelain')
    $vcsStatusOk = ($r.Code -eq 0 -and $r.Out -match '_M sub' -and $r.Out -match 'vcs_status=ok staged=0 unstaged=1 untracked=0')
    $vcsCheckoutGitlinkOk = ($vcsGitCommitOk -and $vcsImportOk -and $vcsSubFixtureOk -and $vcsSubStatusOk -and $vcsCheckoutCodeOk -and $vcsNoSubDir -and $vcsFilesOk -and $vcsStatusOk)
    $vcsCheckoutGitlinkDetail = "commit=$vcsGitCommitOk import=$vcsImportOk sub=$vcsSubFixtureOk oracle=$vcsSubStatusOk checkout=$vcsCheckoutCodeOk nosub=$vcsNoSubDir files=$vcsFilesOk status=$vcsStatusOk"
    Pop-Location
    Remove-Item $vcsRepo27 -Recurse -Force -ErrorAction SilentlyContinue
} else {
    $vcsCheckoutGitlinkOk = $true
    $vcsCheckoutGitlinkDetail = 'git not found (skipped)'
}
Check 'vcs submodule list' $vcsSubmoduleOk $vcsSubmoduleDetail
Check 'vcs checkout skips gitlink' $vcsCheckoutGitlinkOk $vcsCheckoutGitlinkDetail

# P148: add 收口 + 文本 L1 index 的 gitlink mode（两条断言均不需要 git）
# 夹具 A 是手工构造的 DIRC v2 index（mode 0160000 + 32 字节占位 oid + SHA-256 trailer）：
#   - "vcs add ." 不递归 gitlink 目录，sub/inner.txt 不进 index（只暂存 keep.txt，added=1）；
#   - "vcs add sub" 直接指定 gitlink 路径时静默跳过（exit 0、vcs_add=ok added=0、无 vcs_add_line）；
#   - index 里仍只有 sub 一条 160000，不出现子模块内部文件。
# 夹具 B 是文本 L1 index（占位 oid 行）：ls-files --stage 必须显示 160000 而不是 100644。
$vcsAddGitlinkOid = '1111111111111111111111111111111111111111'
$vcsAddGitlinkPlaceholder = $vcsAddGitlinkOid + ('0' * 24)
$vcsAddGitlinkOk = $false
$vcsAddGitlinkDetail = 'not run'
$vcsRepo28 = Join-Path $env:TEMP ('vcsrepo28_' + [guid]::NewGuid().ToString('N').Substring(0,6))
New-Item -ItemType Directory -Path $vcsRepo28 | Out-Null
Push-Location $vcsRepo28
$null = Run @('vcs', 'init', '.')
$vcsAddBytes = New-Object 'System.Collections.Generic.List[byte]'
$vcsAddBytes.AddRange([byte[]]@(0x44, 0x49, 0x52, 0x43, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x01))
$vcsAddStat = New-Object byte[] 40
$vcsAddStat[26] = 0xe0   # mode 0160000 in stat word 6 (big endian 00 00 e0 00)
$vcsAddBytes.AddRange($vcsAddStat)
$vcsAddOid = New-Object byte[] 32
for ($vcsI = 0; $vcsI -lt 20; $vcsI++) { $vcsAddOid[$vcsI] = 0x11 }
$vcsAddBytes.AddRange($vcsAddOid)
$vcsAddBytes.AddRange([byte[]]@(0x00, 0x03))                          # flags: name length 3, stage 0
$vcsAddBytes.AddRange([byte[]]@(0x73, 0x75, 0x62, 0x00, 0x00, 0x00))  # "sub" + NUL + padding
$vcsAddBytes.AddRange([Security.Cryptography.SHA256]::Create().ComputeHash($vcsAddBytes.ToArray()))
[IO.File]::WriteAllBytes((Join-Path (Get-Location).Path '.code\index'), $vcsAddBytes.ToArray())
New-Item -ItemType Directory -Path (Join-Path (Get-Location).Path 'sub') | Out-Null
Set-Content -Path 'sub\inner.txt' -Value 'submodule-content' -NoNewline
Set-Content -Path 'keep.txt' -Value 'superproject-file' -NoNewline
$r = Run @('vcs', 'add', '.')
$vcsAddWalkOk = ($r.Code -eq 0 -and $r.Out -match 'vcs_add_line [0-9a-f]{64} keep\.txt' -and $r.Out -match 'vcs_add=ok added=1' -and $r.Out -notmatch 'sub/inner')
$vcsAddIdxText = [Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes((Join-Path (Get-Location).Path '.code\index')))
$vcsAddNoSubFiles = ($vcsAddIdxText -notmatch 'inner')
$r = Run @('vcs', 'add', 'sub')
$vcsAddDirectOk = ($r.Code -eq 0 -and $r.Out -match 'vcs_add=ok added=0' -and $r.Out -notmatch 'vcs_add_line')
$r = Run @('vcs', 'ls-files', '--stage')
$vcsAddStageOk = ($r.Code -eq 0 -and $r.Out -match ('vcs_ls_files_line 160000 ' + $vcsAddGitlinkPlaceholder + ' 0 sub') -and $r.Out -notmatch 'sub/inner')
$vcsAddGitlinkOk = ($vcsAddWalkOk -and $vcsAddNoSubFiles -and $vcsAddDirectOk -and $vcsAddStageOk)
$vcsAddGitlinkDetail = "walk=$vcsAddWalkOk nofiles=$vcsAddNoSubFiles direct=$vcsAddDirectOk stage=$vcsAddStageOk"
Pop-Location
Remove-Item $vcsRepo28 -Recurse -Force -ErrorAction SilentlyContinue

$vcsPlaceholderStageOk = $false
$vcsPlaceholderStageDetail = 'not run'
$vcsRepo29 = Join-Path $env:TEMP ('vcsrepo29_' + [guid]::NewGuid().ToString('N').Substring(0,6))
New-Item -ItemType Directory -Path $vcsRepo29 | Out-Null
Push-Location $vcsRepo29
$null = Run @('vcs', 'init', '.')
[IO.File]::WriteAllText((Join-Path (Get-Location).Path '.code\index'), ($vcsAddGitlinkPlaceholder + ' sub' + "`n"))
$r = Run @('vcs', 'ls-files', '--stage')
$vcsPlaceholderStageLine = ($r.Code -eq 0 -and $r.Out -match ('vcs_ls_files_line 160000 ' + $vcsAddGitlinkPlaceholder + ' 0 sub'))
$vcsPlaceholderStageOut = $r.Out
$r = Run @('vcs', 'ls-files')
$vcsPlaceholderModeLine = ($r.Code -eq 0 -and $r.Out -match ('vcs_ls_files_line 160000 ' + $vcsAddGitlinkPlaceholder + ' sub'))
$vcsPlaceholderStageOk = ($vcsPlaceholderStageLine -and $vcsPlaceholderModeLine)
$vcsPlaceholderStageDetail = "stage=$vcsPlaceholderStageLine mode=$vcsPlaceholderModeLine out=$vcsPlaceholderStageOut"
Pop-Location
Remove-Item $vcsRepo29 -Recurse -Force -ErrorAction SilentlyContinue
Check 'vcs add skips gitlink' $vcsAddGitlinkOk $vcsAddGitlinkDetail
Check 'vcs ls-files placeholder stage' $vcsPlaceholderStageOk $vcsPlaceholderStageDetail

$vcsRepo30 = Join-Path $env:TEMP ('vcsrepo30_' + [guid]::NewGuid().ToString('N').Substring(0,6))
New-Item -ItemType Directory -Path $vcsRepo30 | Out-Null
Push-Location $vcsRepo30
$null = Run @('vcs', 'init', '.')
[IO.File]::WriteAllText((Join-Path (Get-Location).Path '.code\index'), ($vcsAddGitlinkPlaceholder + ' sub' + "`n"))
New-Item -ItemType Directory -Path 'sub' -Force | Out-Null
Set-Content -Path 'sub\inner.txt' -Value 'gitlink-inner' -NoNewline
$r = Run @('vcs', 'add', 'sub\inner.txt')
$vcsPrefixOk = ($r.Code -eq 0 -and $r.Out -match 'vcs_add=ok added=0')
$vcsPrefixIdx = Get-Content (Join-Path (Get-Location).Path '.code\index') -Raw
$vcsPrefixOk = $vcsPrefixOk -and ($vcsPrefixIdx -notmatch 'inner')
$vcsPrefixDetail = "exit=$($r.Code) out=$($r.Out) index=$vcsPrefixIdx"
Pop-Location
Remove-Item $vcsRepo30 -Recurse -Force -ErrorAction SilentlyContinue
Check 'vcs add skips gitlink prefix' $vcsPrefixOk $vcsPrefixDetail

$vcsRepo31 = Join-Path $env:TEMP ('vcsrepo31_' + [guid]::NewGuid().ToString('N').Substring(0,6))
New-Item -ItemType Directory -Path $vcsRepo31 | Out-Null
Push-Location $vcsRepo31
$null = Run @('vcs', 'init', '.')
New-Item -ItemType Directory -Path 'sub\.git' -Force | Out-Null
Set-Content -Path 'sub\.git\config' -Value 'x' -NoNewline
Set-Content -Path 'sub\a.txt' -Value 'nested' -NoNewline
$r = Run @('vcs', 'add', '.')
$vcsNestedOk = ($r.Code -eq 0 -and $r.Out -match 'vcs_add=ok added=0')
$vcsNestedIdx = ''
if (Test-Path (Join-Path (Get-Location).Path '.code\index')) { $vcsNestedIdx = [string](Get-Content (Join-Path (Get-Location).Path '.code\index') -Raw) }
$vcsNestedOk = $vcsNestedOk -and ($vcsNestedIdx.Trim().Length -eq 0)
$vcsNestedDetail = "exit=$($r.Code) out=$($r.Out) index=$vcsNestedIdx"
Pop-Location
Remove-Item $vcsRepo31 -Recurse -Force -ErrorAction SilentlyContinue
Check 'vcs add skips nested repo' $vcsNestedOk $vcsNestedDetail

$vcsRepo32 = Join-Path $env:TEMP ('vcsrepo32_' + [guid]::NewGuid().ToString('N').Substring(0,6))
New-Item -ItemType Directory -Path $vcsRepo32 | Out-Null
Push-Location $vcsRepo32
$null = Run @('vcs', 'init', '.')
New-Item -ItemType Directory -Path 'bare\objects' -Force | Out-Null
New-Item -ItemType Directory -Path 'bare\refs' -Force | Out-Null
Set-Content -Path 'bare\HEAD' -Value 'ref: refs/heads/master' -NoNewline
Set-Content -Path 'bare\x.txt' -Value 'barefile' -NoNewline
$r = Run @('vcs', 'add', '.')
$vcsBareOk = ($r.Code -eq 0 -and $r.Out -match 'vcs_add=ok added=0')
$vcsBareIdx = ''
if (Test-Path (Join-Path (Get-Location).Path '.code\index')) { $vcsBareIdx = [string](Get-Content (Join-Path (Get-Location).Path '.code\index') -Raw) }
$vcsBareOk = $vcsBareOk -and ($vcsBareIdx.Trim().Length -eq 0)
$vcsBareDetail = "exit=$($r.Code) out=$($r.Out) index=$vcsBareIdx"
Pop-Location
Remove-Item $vcsRepo32 -Recurse -Force -ErrorAction SilentlyContinue
Check 'vcs add skips bare repo' $vcsBareOk $vcsBareDetail

$vcsRepo40 = Join-Path $env:TEMP ('vcsrepo40_' + [guid]::NewGuid().ToString('N').Substring(0,6))
$vcsRemoteSrc = Join-Path $vcsRepo40 'src'
$vcsRemoteDst = Join-Path $vcsRepo40 'dst'
New-Item -ItemType Directory -Path $vcsRemoteSrc | Out-Null
New-Item -ItemType Directory -Path $vcsRemoteDst | Out-Null
Push-Location $vcsRemoteSrc
$null = Run @('vcs', 'init', '.')
Pop-Location
Push-Location $vcsRemoteDst
$null = Run @('vcs', 'init', '.')
$r = Run @('vcs', 'remote', 'add', 'origin', ('file://' + $vcsRemoteSrc))
$vcsFileUrlOk = ($r.Code -eq 0 -and $r.Out -match 'vcs_remote_add=ok name=origin')
$vcsFileUrlDetail = "exit=$($r.Code) out=$($r.Out)"
$r = Run @('vcs', 'remote', 'add', 'bad', 'https://example.com/x.git')
$vcsSchemeOk = ($r.Code -eq 0 -and $r.Out -match 'vcs_remote_add=ok name=bad path=https://example\.com/x\.git')
$vcsSchemeDetail = "exit=$($r.Code) out=$($r.Out)"
Pop-Location
Remove-Item $vcsRepo40 -Recurse -Force -ErrorAction SilentlyContinue
Check 'vcs remote file url' $vcsFileUrlOk $vcsFileUrlDetail
Check 'vcs remote network url' $vcsSchemeOk $vcsSchemeDetail

$vcsRepo41 = Join-Path $env:TEMP ('vcsrepo41_' + [guid]::NewGuid().ToString('N').Substring(0,6))
$vcsE2eSrc = Join-Path $vcsRepo41 'src'
$vcsE2eDst = Join-Path $vcsRepo41 'dst'
New-Item -ItemType Directory -Path $vcsE2eSrc | Out-Null
New-Item -ItemType Directory -Path $vcsE2eDst | Out-Null
Push-Location $vcsE2eSrc
$null = Run @('vcs', 'init', '.')
[IO.File]::WriteAllText((Join-Path (Get-Location).Path 'a.txt'), 'hello')
$null = Run @('vcs', 'add', 'a.txt')
$null = Run @('vcs', 'commit', '-m', 'one')
$null = Run @('vcs', 'init', $vcsE2eDst)
$null = Run @('vcs', 'remote', 'add', 'origin', ('file://' + $vcsE2eDst))
$r = Run @('vcs', 'push', 'origin', 'master')
$vcsPushFileUrlOk = ($r.Code -eq 0 -and $r.Out -match 'vcs_push=ok')
$vcsPushFileUrlDetail = "exit=$($r.Code) out=$($r.Out)"
Pop-Location
Push-Location $vcsE2eDst
$r = Run @('vcs', 'branch')
$vcsPushFileUrlOk = $vcsPushFileUrlOk -and ($r.Code -eq 0 -and $r.Out -match 'vcs_branch_line master ')
Pop-Location
Push-Location $vcsRepo41
$r = Run @('vcs', 'clone', ('file://' + $vcsE2eSrc), 'clone1')
$vcsCloneFileUrlOk = ($r.Code -eq 0 -and $r.Out -match 'vcs_clone=ok')
$vcsCloneContent = Get-Content (Join-Path $vcsRepo41 'clone1\a.txt') -Raw -ErrorAction SilentlyContinue
$vcsCloneFileUrlOk = $vcsCloneFileUrlOk -and ($vcsCloneContent -eq 'hello')
$vcsCloneFileUrlDetail = "exit=$($r.Code) out=$($r.Out) content=$vcsCloneContent"
Pop-Location
Remove-Item $vcsRepo41 -Recurse -Force -ErrorAction SilentlyContinue
Check 'vcs push file url' $vcsPushFileUrlOk $vcsPushFileUrlDetail
Check 'vcs clone file url' $vcsCloneFileUrlOk $vcsCloneFileUrlDetail

$transportOut = & python (Join-Path $repoRoot 'ai\code-package\validation\transport_smoke.py') 2>&1 | Out-String
$vcsExe = Join-Path $here 'code_vcs.exe'
if (-not (Test-Path $vcsExe)) { powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $here 'build_vcs.ps1') | Out-Null }
$gitfmtOut = & python (Join-Path $repoRoot 'ai\code-package\validation\gitfmt_smoke.py') 2>&1 | Out-String
Check 'vcs git format layer' ($LASTEXITCODE -eq 0 -and $gitfmtOut -match 'gitfmt=ok') $gitfmtOut

Check 'vcs transport http ftp clone' ($LASTEXITCODE -eq 0 -and $transportOut -match 'transport=ok') $transportOut

$vcsRepoBig = Join-Path $env:TEMP ('vcsrepo_big_' + [guid]::NewGuid().ToString('N').Substring(0,6))
New-Item -ItemType Directory -Path $vcsRepoBig | Out-Null
Push-Location $vcsRepoBig
$r = Run @('vcs', 'init', '.')
Set-Content -Path 'a.txt' -Value 'small' -NoNewline
$vcsBigFile = Join-Path $vcsRepoBig 'big.bin'
$vcsBigStream = [IO.File]::Create($vcsBigFile)
$vcsBigStream.SetLength(68157440)
$vcsBigStream.Close()
$r = Run @('vcs', 'add', '.')
Check 'vcs add dir skips oversized' ($r.Code -eq 0 -and $r.Out -match 'vcs_add=ok added=1' -and $r.Out -match 'file too large, skipped: big\.bin') $r.Out
$r = Run @('vcs', 'add', 'big.bin')
Check 'vcs add explicit oversized fails' ($r.Code -ne 0 -and $r.Out -match 'file too large \(max 64 MiB\): big\.bin') "$($r.Code) $($r.Out)"
Pop-Location
Remove-Item $vcsRepoBig -Recurse -Force -ErrorAction SilentlyContinue







Write-Host ''
Write-Host ("code-cli: pass={0} fail={1}" -f $script:pass, $script:fail)
if ($script:fail -gt 0) { exit 1 }
exit 0
