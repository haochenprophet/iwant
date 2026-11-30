# smoke.ps1 — src/code 智能动作（lang/tokenize/parse）行为回归
$ErrorActionPreference = 'Continue'
$exe = (Resolve-Path (Join-Path $PSScriptRoot 'code_cli.exe')).Path
$here = $PSScriptRoot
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
$src = Join-Path $here 'samples\sample.cpp'
$bad = Join-Path $here 'samples\bad.cpp'

$r = Run @('lang', $kdb)
Check 'lang exit 0' ($r.Code -eq 0) "$($r.Code)"
Check 'lang reports cpp17' ($r.Out -match 'lang=cpp' -and $r.Out -match 'version=cpp17') $r.Out
Check 'lang keywords=14' ($r.Out -match 'keywords=14') $r.Out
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
Check 'parse ast_nodes=32' ($r.Out -match 'ast_nodes=32') $r.Out
Check 'parse errors=0' ($r.Out -match 'errors=0') $r.Out

$r = Run @('parse', $bad, $kdb)
Check 'parse bad exit 1' ($r.Code -eq 1) "$($r.Code)"
Check 'parse bad reports error' ($r.Out -match 'error:\d+:\d+') $r.Out
Check 'parse bad errors=2' ($r.Out -match 'errors=2') $r.Out

$r = Run @('lang', (Join-Path $here 'knowledge\missing.kdb'))
Check 'lang missing kdb fails' ($r.Code -ne 0 -and $r.Out -match 'can not open the knowledge file') "$($r.Code) $($r.Out)"

Write-Host ''
Write-Host ("code-cli: pass={0} fail={1}" -f $script:pass, $script:fail)
if ($script:fail -gt 0) { exit 1 }
exit 0
