# code_test.ps1 - build code-test.exe from src/code/code.cpp + the code package closure
# and run a focused assertion suite. Writes code-test-report.md next to this script.
#
# ASCII only: Windows PowerShell 5.1 reads a .ps1 without BOM as ANSI, so non-ASCII
# text in this file would corrupt the generated report.
param(
    [string]$Exe = 'code-test.exe',
    [string]$Report = 'code-test-report.md'
)
$ErrorActionPreference = 'Continue'
$here = $PSScriptRoot
$root = (Resolve-Path (Join-Path $here '..\..\..')).Path
$exePath = Join-Path $here $Exe
$reportPath = Join-Path $here $Report
$kdb = Join-Path $here 'knowledge\cpp.kdb'
$sample = Join-Path $here 'samples\sample.cpp'
$treeSample = Join-Path $here 'samples\tree_sample.cpp'
$tmp = Join-Path $env:TEMP ('code_test_' + [guid]::NewGuid().ToString('N').Substring(0, 8))
New-Item -ItemType Directory -Path $tmp -Force | Out-Null

$env:PYTHONPATH = Join-Path $root 'ai\file-class\tools\deps'
$env:CODE_CC = 'python -m ziglang c++'
$env:CODE_INC = "-I$here\stub -I$root\src"
$env:CODE_KDB = $kdb

$script:rows = New-Object System.Collections.ArrayList
$script:pass = 0
$script:fail = 0

function Run([string[]]$a) {
    $out = & $exePath @a 2>&1 | Out-String
    [pscustomobject]@{ Code = $LASTEXITCODE; Out = $out }
}
function Short([string]$s, [int]$n = 150) {
    if ($null -eq $s) { return '' }
    $t = ($s -replace '\s+', ' ').Trim()
    if ($t.Length -gt $n) { $t = $t.Substring(0, $n) + '...' }
    return $t
}
function Check([string]$id, [string]$name, [bool]$ok, [string]$detail) {
    if ($ok) { $script:pass++ } else { $script:fail++ }
    [void]$script:rows.Add([pscustomobject]@{
        Id = $id; Name = $name; Ok = $ok; Detail = (Short $detail)
    })
    $tag = 'PASS'
    if (-not $ok) { $tag = 'FAIL' }
    Write-Host ("{0}  {1}  {2}" -f $tag, $id, $name)
    if (-not $ok) { Write-Host ("      " + (Short $detail 200)) }
}

$sw = [System.Diagnostics.Stopwatch]::StartNew()

# ---- B: build -------------------------------------------------------------
$buildLog = Join-Path $tmp 'build.log'
& powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $here 'build.ps1') -Out $Exe *> $buildLog
$buildCode = $LASTEXITCODE
$buildText = ''
if (Test-Path $buildLog) { $buildText = Get-Content $buildLog -Raw }
$exeLen = 0
if (Test-Path $exePath) { $exeLen = (Get-Item $exePath).Length }
Check 'B01' 'build code-test.exe exits 0' ($buildCode -eq 0) ("exit=$buildCode " + (Short $buildText 220))
$buildWarn = $false
if ($null -ne $buildText -and $buildText -match 'warning:') { $buildWarn = $true }
Check 'B02' 'compiler reports no warning' (-not $buildWarn) (Short $buildText 220)
Check 'B03' 'code-test.exe exists and is non-empty' (($exeLen -gt 0)) ("size=$exeLen")

# code.cpp on its own: object only, proves the TU compiles clean without the link step
$objLog = Join-Path $tmp 'code_obj.log'
$objOut = Join-Path $tmp 'code.o'
& python -m ziglang c++ -std=c++11 -O1 -g0 -Wall -Wextra -Wno-unused-parameter -DWINDOWS_OS=1 -DLINUX_OS=0 -DFILE_TEST=0 -DCODE_TEST=0 -I (Join-Path $here 'stub') -I (Join-Path $root 'src') -I (Join-Path $root 'src\file') -I (Join-Path $root 'src\code') -c (Join-Path $root 'src\code\code.cpp') -o $objOut *> $objLog
$objCode = $LASTEXITCODE
$objText = ''
if (Test-Path $objLog) { $objText = Get-Content $objLog -Raw }
$objWarn = $false
if ($null -ne $objText -and $objText -match 'warning:') { $objWarn = $true }
Check 'B04' 'code.cpp compiles alone, no warning' ($objCode -eq 0 -and (-not $objWarn) -and (Test-Path $objOut)) ("exit=$objCode " + (Short $objText 200))

# ---- H: help / action table ----------------------------------------------
$r = Run @('help')
Check 'H01' 'help exits 0 and prints [action]' ($r.Code -eq 0 -and $r.Out -match '\[action\]:') (Short $r.Out)
$helpRows = ([regex]::Matches($r.Out, '(?m)^\d+ ')).Count
Check 'H02' 'help lists 20 action rows' ($helpRows -eq 20) ("rows=$helpRows")
Check 'H03' 'help lists create_h lang vcs' ($r.Out -match 'create_h' -and $r.Out -match '\blang\b' -and $r.Out -match '\bvcs\b') (Short $r.Out)
Check 'H04' 'help stops at the zero anchor' ($r.Out -notmatch '(?m)^0 ') (Short $r.Out)
$r = Run @('help', 'tree')
Check 'H05' 'help tree exits 0' ($r.Code -eq 0 -and $r.Out -match 'Usage:code_cli\.exe tree') (Short $r.Out)
$r = Run @('help', 'no_such_topic')
Check 'H06' 'help unknown topic fails' ($r.Code -ne 0 -and $r.Out -match 'unknown help topic') (Short $r.Out)

# ---- L: language pipeline -------------------------------------------------
$r = Run @('lang', $kdb)
Check 'L01' 'lang reads the knowledge file' ($r.Code -eq 0 -and $r.Out -match 'lang=cpp' -and $r.Out -match 'version=cpp17' -and $r.Out -match 'keywords=21' -and $r.Out -match 'operators=14') (Short $r.Out)
$r = Run @('tokenize', $sample, $kdb)
Check 'L02' 'tokenize sample.cpp' ($r.Code -eq 0 -and $r.Out -match 'tokens=50') (Short $r.Out)
$r = Run @('parse', $sample, $kdb)
Check 'L03' 'parse builds a Program tree' ($r.Code -eq 0 -and $r.Out -match 'Program' -and $r.Out -match 'VarDecl') (Short $r.Out)
$r = Run @('check', $sample, $kdb)
Check 'L04' 'check reports no semantic error' ($r.Code -eq 0 -and $r.Out -match 'sem_errors=0') (Short $r.Out)
$r = Run @('ir', $sample, $kdb)
Check 'L05' 'ir lowers the tree' ($r.Code -eq 0 -and $r.Out -match 'ir:') (Short $r.Out)
$r = Run @('tree', $treeSample, $kdb)
Check 'L06' 'tree prints the module root' ($r.Code -eq 0 -and $r.Out -match 'Module module') (Short $r.Out)
$r = Run @('tree_find', $treeSample, $kdb, 'Function', 'add')
Check 'L07' 'tree_find finds Function add' ($r.Code -eq 0 -and $r.Out -match 'tree_find=ok matches=1') (Short $r.Out)
$r = Run @('tree_find', $treeSample, $kdb, 'Function', 'zzz')
Check 'L08' 'tree_find reports none' ($r.Code -ne 0 -and $r.Out -match 'tree_find=none') (Short $r.Out)
$r = Run @('opt', $sample, $kdb, 'cpp')
Check 'L09' 'opt folds constants' ($r.Code -eq 0 -and $r.Out -match 'opt_stats' -and $r.Out -match 'parse_errors=0') (Short $r.Out)
$r = Run @('scan', (Join-Path $here 'samples'), 'cpp')
Check 'L10' 'scan walks the samples dir' ($r.Code -eq 0) (Short $r.Out)

# ---- S: store / gen / verify ---------------------------------------------
$outKdb = Join-Path $tmp 'out.kdb'
$r = Run @('store', $kdb, 'export', $outKdb)
Check 'S01' 'store exports a knowledge file' ($r.Code -eq 0 -and (Test-Path $outKdb)) (Short $r.Out)
$genCpp = Join-Path $tmp 'gen.cpp'
$r = Run @('gen', $sample, $kdb, 'cpp', $genCpp)
$genLen = 0
if (Test-Path $genCpp) { $genLen = (Get-Item $genCpp).Length }
Check 'S02' 'gen writes C++ code' ($r.Code -eq 0 -and $genLen -gt 0) ("size=$genLen " + (Short $r.Out))
$r = Run @('verify', $sample, $kdb, 'cpp')
Check 'S03' 'verify gen+compile passes' ($r.Code -eq 0 -and $r.Out -match 'verify_result=pass') (Short $r.Out)

# ---- E: error paths -------------------------------------------------------
$r = Run @()
Check 'E01' 'no argument prints usage, exit 2' ($r.Code -eq 2 -and $r.Out -match 'usage:') (Short $r.Out)
$r = Run @('lang', (Join-Path $tmp 'no_such.kdb'))
Check 'E02' 'missing knowledge file fails' ($r.Code -ne 0 -and $r.Out -match 'can not open the knowledge file') (Short $r.Out)
$r = Run @('Ctemp.cpp', 'Ctemp', 'bogus_action')
Check 'E03' 'unknown action fails with a name' ($r.Code -ne 0 -and $r.Out -match 'Error:unknown action:bogus_action') (Short $r.Out)
Check 'E04' 'unknown action prints the table' ($r.Out -match '\[action\]:') (Short $r.Out)

# ---- V: vcs smoke ---------------------------------------------------------
$repo = Join-Path $tmp 'repo'
New-Item -ItemType Directory -Path $repo | Out-Null
Push-Location $repo
$r = Run @('vcs', 'init', '.')
Check 'V01' 'vcs init creates a repository' ($r.Code -eq 0 -and $r.Out -match 'vcs_init=ok') (Short $r.Out)
Set-Content -Path 'a.txt' -Value 'code test' -NoNewline
$r = Run @('vcs', 'add', 'a.txt')
Check 'V02' 'vcs add stages a file' ($r.Code -eq 0 -and $r.Out -match 'vcs_add') (Short $r.Out)
$r = Run @('vcs', 'status', '--short')
Check 'V03' 'vcs status works in the repo' ($r.Code -eq 0) (Short $r.Out)
Pop-Location

$sw.Stop()

# ---- report ---------------------------------------------------------------
$sha = ''
if (Test-Path $exePath) { $sha = (Get-FileHash $exePath -Algorithm SHA256).Hash }
$zigVer = (& python -m ziglang version 2>&1 | Select-Object -First 1)
$clangVer = (& python -m ziglang c++ --version 2>&1 | Select-Object -First 1)
$now = Get-Date -Format 'yyyy-MM-dd HH:mm:ss'
$total = $script:pass + $script:fail

$lines = New-Object System.Collections.ArrayList
[void]$lines.Add('# code-test report')
[void]$lines.Add('')
[void]$lines.Add("- generated: $now (Asia/Shanghai)")
[void]$lines.Add("- subject: src/code/code.cpp (Ccode) + code package closure, compiled into code-test.exe")
[void]$lines.Add("- binary: ai/code-package/validation/$Exe ($exeLen bytes, sha256 $sha)")
[void]$lines.Add("- toolchain: zig $zigVer, $clangVer")
[void]$lines.Add("- flags: -std=c++11 -O1 -Wall -Wextra -Wno-unused-parameter")
[void]$lines.Add("- build command: powershell -File ai/code-package/validation/build.ps1 -Out $Exe")
[void]$lines.Add("- build exit: $buildCode, compiler warnings: " + $(if ($buildWarn) { 'yes' } else { '0' }))
[void]$lines.Add("- code.cpp object: exit $objCode, warnings: " + $(if ($objWarn) { 'yes' } else { '0' }))
[void]$lines.Add("- duration: $([math]::Round($sw.Elapsed.TotalSeconds, 1)) s")
[void]$lines.Add('')
[void]$lines.Add('## cases')
[void]$lines.Add('')
[void]$lines.Add('| id | case | result | detail |')
[void]$lines.Add('| --- | --- | --- | --- |')
foreach ($row in $script:rows) {
    $res = 'PASS'
    if (-not $row.Ok) { $res = 'FAIL' }
    $detail = $row.Detail
    if ($res -eq 'PASS') { $detail = '' }
    if ($detail -match '\|') { $detail = $detail.Replace('|', '\|') }
    [void]$lines.Add("| $($row.Id) | $($row.Name) | $res | $detail |")
}
[void]$lines.Add('')
[void]$lines.Add('## summary')
[void]$lines.Add('')
[void]$lines.Add("- cases: $total, pass: $script:pass, fail: $script:fail")
[void]$lines.Add('')
[void]$lines.Add('## scope and limits')
[void]$lines.Add('')
[void]$lines.Add('- The binary links the validation stub, not the full object world: `list/find/fr/replace/insert/crc/md5/different` are dispatch-only here (see smoke.ps1 for the file package).')
[void]$lines.Add('- Every case is a real process run of code-test.exe; stdout+stderr are captured and only the exit code plus a substring is asserted.')
[void]$lines.Add('- The vcs cases run in a throwaway repository under %TEMP% and do not touch this checkout.')
[void]$lines.Add('- Runtime-only behaviour that depends on the machine (compiler lookup, temp path) is asserted through CODE_CC / CODE_INC only.')

$text = ($lines -join "`r`n") + "`r`n"
[System.IO.File]::WriteAllText($reportPath, $text, (New-Object System.Text.UTF8Encoding($false)))

Write-Host ''
Write-Host ("code-test: pass={0} fail={1} cases={2}" -f $script:pass, $script:fail, $total)
Write-Host ("report: " + $reportPath)
Remove-Item $tmp -Recurse -Force -ErrorAction SilentlyContinue
if ($script:fail -eq 0) { exit 0 } else { exit 1 }
