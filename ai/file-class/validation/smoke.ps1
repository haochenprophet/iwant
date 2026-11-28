# smoke.ps1 —— 真实 Cfile::deal_cmd 的端到端验证（file_class_test.exe）
$ErrorActionPreference = 'Continue'
$exe = (Resolve-Path (Join-Path $PSScriptRoot 'file_class_test.exe')).Path
$root = Join-Path $env:TEMP ('file-class-' + [guid]::NewGuid().ToString('N').Substring(0,8))
New-Item -ItemType Directory -Path $root -Force | Out-Null
$script:pass = 0
$script:fail = 0

function Run([string[]]$Arguments) {
    $text = & $exe @Arguments 2>$null | Out-String
    return [pscustomobject]@{ Code = $LASTEXITCODE; Out = $text }
}
function Check([string]$Name, [bool]$Ok, [string]$Detail = '') {
    if ($Ok) { $script:pass++; Write-Host "PASS  $Name" }
    else { $script:fail++; Write-Host "FAIL  $Name   $Detail" -ForegroundColor Red }
}
function WriteText([string]$Name, [string]$Text) {
    [IO.File]::WriteAllText((Join-Path $root $Name), $Text, (New-Object System.Text.UTF8Encoding($false)))
}
function ReadText([string]$Name) {
    return [IO.File]::ReadAllText((Join-Path $root $Name))
}
function Norm([string]$Text) {
    return (($Text -replace "`r`n", "`n").Trim())
}

Push-Location $root
try {
    # ---------- write / append / read / cat ----------
    $r = Run @('write','a.txt','abc')
    Check 'write exit 0' ($r.Code -eq 0) "$($r.Code)"
    Check 'write content' ((ReadText 'a.txt') -eq 'abc')
    $r = Run @('append','a.txt','def')
    Check 'append content' ((ReadText 'a.txt') -eq 'abcdef') $r.Out
    $r = Run @('read','a.txt')
    Check 'read content' ((Norm $r.Out) -eq 'abcdef') $r.Out
    $r = Run @('cat','a.txt','2','3')
    Check 'cat range fix' ((Norm $r.Out) -eq 'cde') $r.Out

    WriteText 'lines.txt' "l1`nl2`nl3`nl4`nl5"
    $r = Run @('head','lines.txt','2')
    Check 'head 2' ((Norm $r.Out) -eq "l1`nl2") $r.Out
    $r = Run @('tail','lines.txt','2')
    Check 'tail 2' ((Norm $r.Out) -eq "l4`nl5") $r.Out
    $r = Run @('wc','lines.txt')
    Check 'wc counts' ($r.Out -match '^\d+ \d+ \d+ lines\.txt') $r.Out
    $r = Run @('od','a.txt','0','4')
    Check 'od dump' ($r.Out -match '61 62 63 64') $r.Out
    $r = Run @('grep','lines.txt','l3')
    Check 'grep hit' ($r.Code -eq 0 -and $r.Out -match '^3:l3') $r.Out
    $r = Run @('grep','lines.txt','zzz')
    Check 'grep miss exit 1' ($r.Code -eq 1) "$($r.Code)"

    # ---------- meta ----------
    $r = Run @('stat','a.txt')
    Check 'stat size' ($r.Out -match 'size=6') $r.Out
    Check 'stat type' ($r.Out -match 'type=regular') $r.Out
    $r = Run @('type','a.txt')
    Check 'type regular' ($r.Out.Trim() -eq 'regular') $r.Out
    $r = Run @('times','a.txt')
    Check 'times mtime' ($r.Out -match 'mtime=\d+') $r.Out
    $r = Run @('truncate','a.txt','3')
    Check 'truncate size' ((ReadText 'a.txt') -eq 'abc') $r.Out
    $r = Run @('touch','new.txt')
    Check 'touch creates' (Test-Path 'new.txt') $r.Out
    $r = Run @('du','.')
    Check 'du positive' ($r.Out -match 'du=(\d+)' -and [int]$Matches[1] -gt 0) $r.Out

    # ---------- hash ----------
    WriteText 'abc.txt' 'abc'
    $r = Run @('sha256','abc.txt')
    Check 'sha256 abc vector' ($r.Out.Trim().Split(' ')[0] -eq 'ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad') $r.Out
    $r = Run @('verify','abc.txt','ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad')
    Check 'verify ok' ($r.Code -eq 0 -and $r.Out -match 'verify=OK') $r.Out
    $r = Run @('verify','abc.txt',('0'*64))
    Check 'verify fail exit 1' ($r.Code -eq 1) "$($r.Code)"

    # ---------- cmp ----------
    WriteText 'same1.txt' 'hello'
    WriteText 'same2.txt' 'hello'
    $r = Run @('cmp','same1.txt','same2.txt')
    Check 'cmp same' ($r.Code -eq 0 -and $r.Out -match 'same') $r.Out
    WriteText 'diff1.txt' 'hello'
    WriteText 'diff2.txt' 'hellp'
    $r = Run @('cmp','diff1.txt','diff2.txt')
    Check 'cmp differ' ($r.Code -eq 1 -and $r.Out -match 'differ at 4') $r.Out

    # ---------- dir ----------
    $r = Run @('mkdir','d1\d2','-p')
    Check 'mkdir -p' (Test-Path 'd1\d2') "$($r.Code)"
    WriteText 'd1\x.txt' 'x'
    WriteText 'd1\y.log' 'y'
    $r = Run @('walk','d1')
    Check 'walk lists nested' ($r.Out -match 'x\.txt' -and $r.Out -match 'd2') $r.Out
    $r = Run @('tree','d1')
    Check 'tree indents' ($r.Out -match '(?m)^\s+x\.txt') $r.Out
    $r = Run @('glob','d1','*.txt')
    Check 'glob txt' ($r.Out -match 'x\.txt' -and $r.Out -notmatch 'y\.log') $r.Out
    $r = Run @('rmdir','d1\d2')
    Check 'rmdir empty' (-not (Test-Path 'd1\d2')) $r.Out

    # ---------- path ----------
    $r = Run @('basename','C:\x\y.txt')
    Check 'basename' ($r.Out.Trim() -eq 'y.txt') $r.Out
    $r = Run @('dirname','C:\x\y.txt')
    Check 'dirname' ($r.Out.Trim() -eq 'C:\x') $r.Out
    $r = Run @('ext','C:\x\y.txt')
    Check 'ext' ($r.Out.Trim() -eq 'txt') $r.Out
    $r = Run @('join','C:\x','y.txt')
    Check 'join' ($r.Out.Trim() -eq 'C:\x\y.txt') $r.Out
    $r = Run @('normalize','a\b\..\c\.\d')
    Check 'normalize' ($r.Out.Trim() -eq 'a\c\d') $r.Out
    $r = Run @('realpath','a.txt')
    Check 'realpath absolute' ($r.Out.Trim() -eq (Join-Path $root 'a.txt')) $r.Out
    $r = Run @('temp','a.txt')
    Check 'temp suffix' ($r.Out -match 'a\.txt\.tmp\.') $r.Out

    # ---------- swap / merge（无 shell 注入、空格安全） ----------
    WriteText 'target.txt' '0123456789'
    WriteText 'src.txt' 'AB'
    $r = Run @('swap','src.txt','target.txt','3','-1','swapped.txt')
    Check 'swap negative size' ((ReadText 'swapped.txt') -eq '012AB56789') $r.Out

    WriteText 'in one.txt' 'A'
    WriteText 'in two.txt' 'B'
    $r = Run @('merge','in one.txt','in two.txt','merged.txt')
    Check 'merge with spaces' ((ReadText 'merged.txt') -eq 'AB') $r.Out
    WriteText 'a&b.txt' 'X'
    $r = Run @('merge','a&b.txt','merge2.txt')
    Check 'merge no shell injection' ((ReadText 'merge2.txt') -eq 'X') $r.Out

    # ---------- checksum fix ----------
    $r = Run @('checksum','abc.txt')
    Check 'checksum 294 no overflow' ($r.Code -eq 0 -and $r.Out -match '0x0000000000000126') $r.Out

    # ---------- 第二轮审计回归（默认参数 / 参数校验 / 原子合并 / 目录环） ----------
    $r = Run @('append','newapp.txt','x')
    Check 'append creates missing file' ($r.Code -eq 0 -and (ReadText 'newapp.txt') -eq 'x') $r.Out
    WriteText 'mk.txt' 'KEEP'
    $r = Run @('merge','mk.txt','mk.txt')
    Check 'merge output==input keeps data' ((ReadText 'mk.txt') -eq 'KEEP') $r.Out
    $r = Run @('chmod','mk.txt','abc')
    Check 'chmod invalid mode rejected' ($r.Code -ne 0) "$($r.Code)"
    $r = Run @('truncate','mk.txt','-1')
    Check 'truncate negative rejected' ($r.Code -ne 0 -and (ReadText 'mk.txt') -eq 'KEEP') "$($r.Code)"
    $r = Run @('od','mk.txt','-5')
    Check 'od negative offset rejected' ($r.Code -ne 0) "$($r.Code)"
    $r = Run @('verify','abc.txt','0')
    Check 'verify short hex rejected' ($r.Code -eq 1 -and $r.Out -match 'expect 1 hex') $r.Out
    $r = Run @('head','lines.txt','0')
    Check 'head 0 prints nothing' ((Norm $r.Out) -eq '') $r.Out
    $r = Run @('tail','lines.txt','0')
    Check 'tail 0 prints nothing' ((Norm $r.Out) -eq '') $r.Out
    $r = Run @('glob','d1')
    Check 'glob default pattern *' ($r.Out -match 'x\.txt' -and $r.Out -match 'y\.log') $r.Out
    $r = Run @('list')
    Check 'list default dir .' ($r.Code -eq 0 -and $r.Out -match 'dir=\.\\') $r.Out
    $r = Run @('du')
    Check 'du default dir .' ($r.Code -eq 0 -and $r.Out -match 'du=') $r.Out
    $r = Run @('times','abc.txt','0')
    $r = Run @('stat','abc.txt')
    Check 'times can set epoch 0' ($r.Out -match 'mtime=0 \(1970') $r.Out

    # ---------- 第三轮安全回归 ----------
    $r = Run @('compare','m1.txt','m2.txt')
    Check 'compare missing is error' ($r.Code -ne 0 -and $r.Out -notmatch '==') $r.Out
    $r = Run @('different','m1.txt','m2.txt')
    Check 'different missing is error' ($r.Code -ne 0) $r.Out
    $r = Run @('cut','abc.txt','9223372036854775800','10','huge.bin')
    Check 'cut huge start rejected' ($r.Code -ne 0) "$($r.Code)"
    $r = Run @('swap','abc.txt','abc.txt','9223372036854775800','-1','huge2.bin')
    Check 'swap huge start rejected' ($r.Code -ne 0) "$($r.Code)"
    $r = Run @('times','abc.txt','9223372036854775807')
    Check 'times huge rejected' ($r.Code -ne 0) "$($r.Code)"
    $r = Run @('normalize', ((1..300 | ForEach-Object { 'd' }) -join '\'))
    Check 'normalize component cap' ($r.Code -ne 0 -and $r.Out -match 'too many') $r.Out

    # ---------- legacy keep ----------
    $r = Run @('size','abc.txt')
    Check 'size legacy' ($r.Out -match 'size=3') $r.Out
    $r = Run @('exist','abc.txt')
    Check 'exist legacy' ($r.Code -eq 1) "$($r.Code)"
    $r = Run @('list','.')
    Check 'list legacy (Cpath stub)' ($r.Code -eq 0 -and $r.Out -match 'stub:Cpath') $r.Out
}
finally {
    Pop-Location
    Remove-Item -LiteralPath $root -Recurse -Force -ErrorAction SilentlyContinue
}

Write-Host ''
Write-Host ("pass={0} fail={1}" -f $script:pass, $script:fail)
if ($script:fail -gt 0) { exit 1 }
exit 0
