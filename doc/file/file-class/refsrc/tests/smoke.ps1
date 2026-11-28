# smoke.ps1 — file2 参考实现端到端测试
# 用法: pwsh -File tests/smoke.ps1 [-Exe path\to\file2.exe]
param([string]$Exe = (Join-Path $PSScriptRoot '..\file2.exe'))

$ErrorActionPreference = 'Continue'
$exe = (Resolve-Path $Exe).Path
$root = Join-Path $env:TEMP ("file2-smoke-" + [guid]::NewGuid().ToString('N').Substring(0, 8))
New-Item -ItemType Directory -Path $root -Force | Out-Null
$script:pass = 0
$script:fail = 0

function Run([string[]]$Arguments) {
    $text = & $exe @Arguments 2>$null | Out-String
    return [pscustomobject]@{ Code = $LASTEXITCODE; Out = $text }
}

function Check([string]$Name, [bool]$Ok, [string]$Detail = '') {
    if ($Ok) { $script:pass++; Write-Host "PASS  $Name" }
    else { $script:fail++; Write-Host "FAIL  $Name  $Detail" -ForegroundColor Red }
}

function WriteText([string]$Name, [string]$Text) {
    $full = Join-Path $root $Name
    [IO.File]::WriteAllText($full, $Text, (New-Object System.Text.UTF8Encoding($false)))
}

Push-Location $root
try {
    WriteText 'abc.txt' 'abc'
    WriteText 'digits.txt' '123456789'
    WriteText 'left.txt' "one`ntwo`nthree"
    WriteText 'right.txt' "one`nTWO`nthree"
    WriteText 'a.txt' 'ab'
    WriteText 'b.txt' 'cd'

    $r = Run @('--version')
    Check 'version exit 0' ($r.Code -eq 0) $r.Out
    Check 'version format' ($r.Out -match '^file2 \d+\.\d+\.\d+') $r.Out

    $r = Run @('--help')
    Check 'help exit 0' ($r.Code -eq 0)
    Check 'help lists commands' ($r.Out -match 'commands:')

    $r = Run @('nope')
    Check 'unknown command exit 1' ($r.Code -eq 1) "$($r.Code)"

    $r = Run @('create', 'empty.bin')
    Check 'create exit 0' ($r.Code -eq 0)
    $r = Run @('size', 'empty.bin')
    Check 'empty file size 0' ($r.Code -eq 0 -and $r.Out.Trim() -eq '0') $r.Out

    $r = Run @('read', 'abc.txt')
    Check 'read content' ($r.Code -eq 0 -and $r.Out.Trim() -eq 'abc') $r.Out

    $r = Run @('read', 'abc.txt', '--offset', '1', '--length', '1')
    Check 'read range' ($r.Code -eq 0 -and $r.Out.Trim() -eq 'b') $r.Out

    $r = Run @('read', 'abc.txt', '--json')
    Check 'read json has sha256' ($r.Code -eq 0 -and $r.Out -match '"sha256":"ba7816bf') $r.Out

    $r = Run @('hash', 'abc.txt')
    Check 'sha256 of abc' ($r.Code -eq 0 -and $r.Out.Trim() -eq 'ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad') $r.Out

    $r = Run @('hash', 'digits.txt', '--algo', 'crc32c')
    Check 'crc32c of 123456789' ($r.Code -eq 0 -and $r.Out.Trim() -eq 'e3069283') $r.Out

    $r = Run @('hash', 'abc.txt', '--algo', 'md5')
    Check 'unknown algo exit 1' ($r.Code -eq 1) "$($r.Code)"

    $r = Run @('exist', 'abc.txt')
    Check 'exist present exit 0' ($r.Code -eq 0)
    $r = Run @('exist', 'missing.txt')
    Check 'exist missing exit 2' ($r.Code -eq 2) "$($r.Code)"

    $r = Run @('copy', 'abc.txt', 'copy.txt')
    Check 'copy exit 0' ($r.Code -eq 0) $r.Out
    Check 'copy destination exists' (Test-Path 'copy.txt')

    $r = Run @('compare', 'abc.txt', 'copy.txt')
    Check 'compare equal exit 0' ($r.Code -eq 0 -and $r.Out -match 'equal') $r.Out
    $r = Run @('compare', 'abc.txt', 'left.txt')
    Check 'compare different exit 4' ($r.Code -eq 4) "$($r.Code)"

    $r = Run @('cut', 'abc.txt', 'part.bin', '--offset', '1', '--length', '2')
    Check 'cut exit 0' ($r.Code -eq 0) $r.Out
    $r = Run @('read', 'part.bin')
    Check 'cut content' ($r.Out.Trim() -eq 'bc') $r.Out

    $r = Run @('search', 'abc.txt', 'b')
    Check 'search finds one' ($r.Code -eq 0 -and $r.Out -match '(?m)^1\r?$') $r.Out
    $r = Run @('search', 'abc.txt', 'z')
    Check 'search misses exit 2' ($r.Code -eq 2) "$($r.Code)"

    $r = Run @('diff', 'left.txt', 'right.txt')
    Check 'diff different exit 4' ($r.Code -eq 4) "$($r.Code)"
    Check 'diff prints removals and insertions' ($r.Out -match '(?m)^- 2:' -and $r.Out -match '(?m)^\+ 2:') $r.Out
    $r = Run @('diff', 'left.txt', 'left.txt')
    Check 'diff identical exit 0' ($r.Code -eq 0) $r.Out

    $r = Run @('diff', 'left.txt', 'right.txt', '--out', 'diff.log')
    Check 'diff --out writes file' (Test-Path 'diff.log')
    $r = Run @('read', 'abc.txt', '--hex')
    Check 'read --hex shows bytes' ($r.Code -eq 0 -and $r.Out -match '61 62 63') $r.Out
    $r = Run @('list', '--json')
    Check 'list --json is array' ($r.Code -eq 0 -and $r.Out.Trim().StartsWith('[')) $r.Out
    Check 'no temp files left behind' ((Get-ChildItem -Filter '*.tmp.*' -ErrorAction SilentlyContinue | Measure-Object).Count -eq 0)

    $r = Run @('merge', 'joined.txt', 'a.txt', 'b.txt')
    Check 'merge exit 0' ($r.Code -eq 0) $r.Out
    $r = Run @('read', 'joined.txt')
    Check 'merge content' ($r.Out.Trim() -eq 'abcd') $r.Out
    $r = Run @('size', 'joined.txt')
    Check 'merge size' ($r.Out.Trim() -eq '4') $r.Out

    $r = Run @('list')
    Check 'list contains abc.txt' ($r.Code -eq 0 -and $r.Out -match 'abc\.txt') $r.Out

    $r = Run @('rename', 'copy.txt', 'renamed.txt')
    Check 'rename exit 0' ($r.Code -eq 0)
    $r = Run @('exist', 'copy.txt')
    Check 'rename removed old name' ($r.Code -eq 2) "$($r.Code)"

    $r = Run @('remove', '--dry-run', 'renamed.txt')
    Check 'dry-run remove exit 0' ($r.Code -eq 0)
    Check 'dry-run keeps file' (Test-Path 'renamed.txt')

    $r = Run @('remove', 'renamed.txt')
    Check 'remove exit 0' ($r.Code -eq 0)
    $r = Run @('exist', 'renamed.txt')
    Check 'removed file missing' ($r.Code -eq 2) "$($r.Code)"

    $r = Run @('remove', 'renamed.txt')
    Check 'remove missing exit 2' ($r.Code -eq 2) "$($r.Code)"

    $r = Run @('size')
    Check 'missing operand exit 1' ($r.Code -eq 1) "$($r.Code)"

    $r = Run @('read', 'missing.txt')
    Check 'read missing exit 2' ($r.Code -eq 2) "$($r.Code)"

    $r = Run @('merge', 'only-one.txt')
    Check 'merge arity exit 1' ($r.Code -eq 1) "$($r.Code)"
}
finally {
    Pop-Location
    Remove-Item -LiteralPath $root -Recurse -Force -ErrorAction SilentlyContinue
}

Write-Host ""
Write-Host ("resolved exe: {0}" -f $exe)
Write-Host ("pass={0} fail={1}" -f $script:pass, $script:fail)
if ($script:fail -gt 0) { exit 1 }
exit 0
