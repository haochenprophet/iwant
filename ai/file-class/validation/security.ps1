# security.ps1 -- third-round security regression for the file CLI
# usage: powershell -NoProfile -ExecutionPolicy Bypass -File security.ps1
$ErrorActionPreference = 'Continue'
$exe = (Resolve-Path (Join-Path $PSScriptRoot 'file_class_test.exe')).Path
$root = Join-Path $env:TEMP ('file-sec-' + [guid]::NewGuid().ToString('N').Substring(0,6))
New-Item -ItemType Directory -Path $root -Force | Out-Null
$script:pass = 0
$script:fail = 0

function Run([string[]]$a) {
    $text = & $exe @a 2>&1 | Out-String
    return [pscustomobject]@{ Code = $LASTEXITCODE; Out = $text }
}
function Check([string]$name, [bool]$ok, [string]$detail = '') {
    if ($ok) { $script:pass++; Write-Host "PASS  $name" }
    else { $script:fail++; Write-Host "FAIL  $name   $detail" -ForegroundColor Red }
}
function WriteText([string]$name, [string]$text) {
    [IO.File]::WriteAllText((Join-Path $root $name), $text, (New-Object System.Text.UTF8Encoding($false)))
}

Push-Location $root
try {
    WriteText 'a.txt' 'abc'

    $r = Run @('compare','m1.txt','m2.txt')
    Check 'compare two missing -> error' ($r.Code -ne 0 -and ($r.Out -notmatch '==')) $r.Out
    $r = Run @('different','m1.txt','m2.txt')
    Check 'different two missing -> error' ($r.Code -ne 0 -and ($r.Out -notmatch '==')) $r.Out

    $r = Run @('cut','a.txt','9223372036854775800','100','huge1.bin')
    Check 'cut huge start rejected' ($r.Code -ne 0 -and -not (Test-Path 'huge1.bin')) $r.Out
    $r = Run @('cut','a.txt','0','9223372036854775807','huge2.bin')
    Check 'cut huge size clamped' ($r.Code -eq 3 -and (Get-Item 'huge2.bin').Length -eq 3) "$($r.Code)"

    $r = Run @('swap','a.txt','a.txt','9223372036854775800','-1','huge3.bin')
    Check 'swap huge start rejected' ($r.Code -ne 0 -and $r.Out -match 'out of target') $r.Out

    $r = Run @('cat','a.txt','9223372036854775800','2')
    Check 'cat huge start rejected' ($r.Code -ne 0 -and $r.Out -match 'out of file') $r.Out

    $r = Run @('times','a.txt','9223372036854775807')
    Check 'times huge rejected' ($r.Code -ne 0 -and $r.Out -match 'out of range') $r.Out

    $r = Run @('truncate','a.txt','9223372036854775807')
    Check 'truncate huge rejected' ($r.Code -ne 0) "$($r.Code)"
    Check 'truncate huge keeps size' ((Get-Item 'a.txt').Length -eq 3)

    $r = Run @('normalize', ((1..300 | ForEach-Object { 'd' }) -join '\'))
    Check 'normalize 300 parts rejected' ($r.Code -ne 0 -and $r.Out -match 'too many path components') $r.Out

    # grep on a 3 MB single-line file: output line must stay bounded (1 MiB cap + ...)
    $big = Join-Path $root 'big.txt'
    $fs = [IO.File]::OpenWrite($big)
    $needle = [Text.Encoding]::ASCII.GetBytes('needle')
    $fs.Write($needle, 0, $needle.Length)
    $zeros = New-Object byte[] (3MB)
    $fs.Write($zeros, 0, $zeros.Length)
    $fs.Close()
    $r = Run @('grep','big.txt','needle')
    $len = $r.Out.Length
    Check 'grep long line bounded' ($r.Code -eq 0 -and $len -lt 1100000) "len=$len"

    # no temp leftovers after atomic write
    $r = Run @('write','w.txt','hello')
    $left = @(Get-ChildItem -Filter 'w.txt.tmp.*')
    Check 'atomic write leaves no temp' ($r.Code -eq 0 -and $left.Count -eq 0) "left=$($left.Count)"
}
finally {
    Pop-Location
    Remove-Item -LiteralPath $root -Recurse -Force -ErrorAction SilentlyContinue
}

Write-Host ''
Write-Host ("security: pass={0} fail={1}" -f $script:pass, $script:fail)
if ($script:fail -gt 0) { exit 1 }
exit 0
