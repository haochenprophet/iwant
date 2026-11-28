# opt-p1-selfcheck.ps1 — 校验 ai/file-class/drafts/opt-01-io-core.md 的结构契约
# 用法: pwsh -NoProfile -File ai/file-class/notes/opt-p1-selfcheck.ps1
$ErrorActionPreference = 'Stop'
$p = Join-Path $PSScriptRoot '..\drafts\opt-01-io-core.md'
$lines = [System.IO.File]::ReadAllLines($p, [System.Text.Encoding]::UTF8)
$text  = [System.IO.File]::ReadAllText($p, [System.Text.Encoding]::UTF8)

$fld = @(
    ([string][char]0x76EE + [char]0x6807),  # 目标
    ([string][char]0x5C42 + [char]0x6B21),  # 层次
    ([string][char]0x73B0 + [char]0x72B6),  # 现状
    ([string][char]0x5EFA + [char]0x8BAE),  # 建议
    ([string][char]0x65B9 + [char]0x6848),  # 方案
    ([string][char]0x6536 + [char]0x76CA),  # 收益
    ([string][char]0x98CE + [char]0x9669),  # 风险
    ([string][char]0x53C2 + [char]0x8003)   # 参考
)
$priName = [string][char]0x4F18 + [char]0x5148 + [char]0x7EA7  # 优先级

$hdr = New-Object System.Collections.ArrayList
for ($i = 0; $i -lt $lines.Count; $i++) {
    if ($lines[$i] -match '^### O-(\d{3}) (.+)$') {
        [void]$hdr.Add([pscustomobject]@{ Line = $i; Num = [int]$Matches[1]; Title = $Matches[2] })
    }
}

$out = New-Object System.Collections.ArrayList
function Add-Line([string]$s) { [void]$out.Add($s) }

Add-Line ('# opt-01-io-core 自检报告')
Add-Line ''
Add-Line ('- 文件: `ai/file-class/drafts/opt-01-io-core.md`')
Add-Line ('- 校验脚本: `ai/file-class/notes/opt-p1-selfcheck.ps1`（Windows PowerShell 5.1，显式 UTF-8 读入）')
Add-Line ('- 文件总行数: ' + $lines.Count + '；总字节: ' + (Get-Item $p).Length)
Add-Line ''

# 1) 条数与编号
Add-Line '## 1. 条数与编号'
Add-Line ''
Add-Line ('- 条目数 `### O-` 计数: **' + $hdr.Count + '**（期望 60）: ' + $(if ($hdr.Count -eq 60) { 'PASS' } else { 'FAIL' }))
$seqBad = New-Object System.Collections.ArrayList
for ($k = 0; $k -lt $hdr.Count; $k++) {
    if ($hdr[$k].Num -ne ($k + 1)) { [void]$seqBad.Add("第 $($k+1) 条为 O-$('{0:d3}' -f $hdr[$k].Num)") }
}
Add-Line ('- 编号连续性 O-001…O-060: ' + $(if ($seqBad.Count -eq 0) { 'PASS（无跳号/重号）' } else { 'FAIL: ' + ($seqBad -join '; ') }))
$dup = $hdr | Group-Object Title | Where-Object { $_.Count -gt 1 }
Add-Line ('- 同标题重复: ' + $(if ($dup.Count -eq 0) { 'PASS（无）' } else { 'FAIL: ' + (($dup | ForEach-Object { $_.Name }) -join '; ') }))
$longTitle = $hdr | Where-Object { $_.Title.Length -gt 30 }
Add-Line ('- 标题 ≤30 字: ' + $(if ($longTitle.Count -eq 0) { 'PASS' } else { 'FAIL: ' + (($longTitle | ForEach-Object { "O-$('{0:d3}' -f $_.Num)($($_.Title.Length))" }) -join ', ') }))
Add-Line ''

# 2) 字段完整性/顺序/长度
Add-Line '## 2. 八字段完整性与顺序'
Add-Line ''
$fieldErr = New-Object System.Collections.ArrayList
$pri = @{ 'P0' = 0; 'P1' = 0; 'P2' = 0 }
$cited = 0
$idSet = New-Object System.Collections.ArrayList
$over144 = New-Object System.Collections.ArrayList
$noLine = New-Object System.Collections.ArrayList
$priBad = New-Object System.Collections.ArrayList
for ($k = 0; $k -lt $hdr.Count; $k++) {
    $id = 'O-' + ('{0:d3}' -f $hdr[$k].Num)
    $s = $hdr[$k].Line
    $e = if ($k -lt $hdr.Count - 1) { $hdr[$k + 1].Line - 1 } else { $lines.Count - 1 }
    $block = $lines[$s..$e]
    $idx = @{}
    foreach ($f in $fld) {
        $hit = -1
        for ($j = 0; $j -lt $block.Count; $j++) {
            if ($block[$j].StartsWith('- ' + $f + ':')) { $hit = $j; break }
        }
        $idx[$f] = $hit
        if ($hit -lt 0) { [void]$fieldErr.Add("$id 缺字段 $f") }
    }
    $prev = -1
    foreach ($f in $fld) {
        $j = $idx[$f]
        if ($j -ge 0) {
            if ($j -lt $prev) { [void]$fieldErr.Add("$id 字段顺序错误（$f）") }
            $prev = $j
        }
    }
    # 目标行号
    $goal = if ($idx[$fld[0]] -ge 0) { $block[$idx[$fld[0]]] } else { '' }
    if (-not ($goal -match 'src/file/') -or -not ($goal -match ':\d+')) { [void]$noLine.Add($id) }
    # 现状/建议 144 字上限
    foreach ($ix in @(2, 3)) {
        $j = $idx[$fld[$ix]]
        if ($j -ge 0) {
            $val = $block[$j].Substring(($fld[$ix].Length + 3))
            if ($val.Length -gt 144) { [void]$over144.Add("$id $($fld[$ix])=$($val.Length)") }
        }
    }
    # 优先级
    $riskLine = if ($idx[$fld[6]] -ge 0) { $block[$idx[$fld[6]]] } else { '' }
    if ($riskLine -match '优先级 (P[012])') { $pri[$Matches[1]]++ } else { [void]$priBad.Add($id) }
    # 参考
    $refLine = if ($idx[$fld[7]] -ge 0) { $block[$idx[$fld[7]]] } else { '' }
    $m = [regex]::Matches($refLine, '\[S(\d{2})\]')
    if ($m.Count -gt 0) { $cited++ }
    foreach ($x in $m) { if (-not $idSet.Contains('S' + $x.Groups[1].Value)) { [void]$idSet.Add('S' + $x.Groups[1].Value) } }
}
Add-Line ('- 每条 8 字段齐全且顺序固定: ' + $(if ($fieldErr.Count -eq 0) { 'PASS（60/60 条）' } else { 'FAIL（' + $fieldErr.Count + ' 项）' }))
if ($fieldErr.Count -gt 0) { $fieldErr | Select-Object -First 10 | ForEach-Object { Add-Line ('  - ' + $_) } }
Add-Line ('- 目标带 `src/file/`:行号: ' + $(if ($noLine.Count -eq 0) { 'PASS（60/60）' } else { 'FAIL: ' + ($noLine -join ',') }))
Add-Line ('- 现状/建议 ≤144 字: ' + $(if ($over144.Count -eq 0) { 'PASS' } else { 'FAIL: ' + ($over144 -join '; ') }))
Add-Line ('- 优先级统计: P0=' + $pri['P0'] + ' P1=' + $pri['P1'] + ' P2=' + $pri['P2'] + ' → ' + $(if ($pri['P0'] -le 10 -and $pri['P1'] -le 22 -and ($pri['P0'] + $pri['P1'] + $pri['P2']) -eq 60) { 'PASS（P0≤10、P1≤22、余为 P2）' } else { 'FAIL' }))
Add-Line ('- 优先级字段可解析: ' + $(if ($priBad.Count -eq 0) { 'PASS（60/60）' } else { 'FAIL: ' + ($priBad -join ',') }))
Add-Line ('- 带引用条目数: **' + $cited + '**（要求 ≥20）: ' + $(if ($cited -ge 20) { 'PASS' } else { 'FAIL' }))
Add-Line ('- 覆盖文献 ID 数: **' + $idSet.Count + '**（要求 ≥8）: ' + $(if ($idSet.Count -ge 8) { 'PASS' } else { 'FAIL' }))
Add-Line ('- 文献 ID 列表: ' + (($idSet | Sort-Object) -join ', '))
Add-Line ''

# 3) 方案可落地性（cpp 片段）
Add-Line '## 3. 代码片段与方案'
Add-Line ''
$fenceOpen = 0; $cppBlocks = 0; $blockLines = 0; $maxBlock = 0; $blockOwner = @()
$cur = ''
for ($i = 0; $i -lt $lines.Count; $i++) {
    $ln = $lines[$i]
    if ($ln -match '^```cpp') { $cppBlocks++; $fenceOpen++; $blockLines = 0; continue }
    if ($ln -match '^```') {
        if ($cur -ne '') { $blockOwner += ($cur + ':' + $blockLines) }
        if ($blockLines -gt $maxBlock) { $maxBlock = $blockLines }
        $fenceOpen--; $cur = ''; continue
    }
    if ($ln -match '^### O-(\d{3})') { $cur = 'O-' + $Matches[1] }
    if ($fenceOpen -gt 0) { $blockLines++ }
}
Add-Line ('- ```cpp 片段数: **' + $cppBlocks + '** / 60 条 = ' + ('{0:p0}' -f ($cppBlocks / 60.0)) + '（要求 ≥30%）: ' + $(if (($cppBlocks / 60.0) -ge 0.30) { 'PASS' } else { 'FAIL' }))
Add-Line ('- 片段长度: 最长 ' + $maxBlock + ' 行（要求 ≤15）: ' + $(if ($maxBlock -le 15) { 'PASS' } else { 'FAIL' }))
Add-Line ('- 代码围栏配对: ' + $(if ($fenceOpen -eq 0) { 'PASS' } else { 'FAIL（未闭合 ' + $fenceOpen + '）' }))
Add-Line ''

# 4) 文首/边界
Add-Line '## 4. 文首与边界'
Add-Line ''
$p0Line = ($lines | Select-String -Pattern '^\*\*P0' | Select-Object -First 1)
$p0Bullets = @($lines | Where-Object { $_ -match '^- O-0\d\d `' })
Add-Line ('- 文首 P0 清单: ' + $(if ($p0Line -ne $null) { '存在（' + $p0Line.Line + '）' } else { '缺失' }) + '，列出 ' + $p0Bullets.Count + ' 条')
$hasSummary = @($lines | Where-Object { $_ -match '^##+\s*(总结|小结|结论)' })
Add-Line ('- 文末总结段: ' + $(if ($hasSummary.Count -eq 0) { 'PASS（无总结段）' } else { 'FAIL' }))
$tail = ($lines | Where-Object { $_.Trim() -ne '' } | Select-Object -Last 1)
Add-Line ('- 末行: ' + $tail)
# P0 清单与实际 P0 条目一致性
$declaredP0 = @($lines | Select-Object -First 25 | Where-Object { $_ -match '^- (O-\d{3}) ' } | ForEach-Object { $Matches[1] })
$actualP0 = New-Object System.Collections.ArrayList
for ($k = 0; $k -lt $hdr.Count; $k++) {
    $id = 'O-' + ('{0:d3}' -f $hdr[$k].Num)
    $s = $hdr[$k].Line
    $e = if ($k -lt $hdr.Count - 1) { $hdr[$k + 1].Line - 1 } else { $lines.Count - 1 }
    if (($lines[$s..$e] | Where-Object { $_ -match '^\- 风险:.*优先级 P0' }).Count -gt 0) { [void]$actualP0.Add($id) }
}
$setOk = (($declaredP0 -join ',') -eq (($actualP0 | Sort-Object) -join ','))
Add-Line ('- 文首 P0 清单与实际 P0 条目一致: ' + $(if ($setOk) { 'PASS（' + ($actualP0 -join ', ') + '）' } else { 'FAIL（声明 ' + ($declaredP0 -join ',') + '；实际 ' + ($actualP0 -join ',') + '）' }))
Add-Line ''
Add-Line '## 5. 结论'
Add-Line ''
$allPass = ($hdr.Count -eq 60) -and ($seqBad.Count -eq 0) -and ($fieldErr.Count -eq 0) -and ($noLine.Count -eq 0) -and ($over144.Count -eq 0) -and ($pri['P0'] -le 10) -and ($pri['P1'] -le 22) -and ($cited -ge 20) -and ($idSet.Count -ge 8) -and (($cppBlocks / 60.0) -ge 0.30) -and ($maxBlock -le 15) -and ($fenceOpen -eq 0) -and ($hasSummary.Count -eq 0)
Add-Line ('总体: ' + $(if ($allPass) { 'PASS（全部硬约束满足）' } else { 'FAIL（见上）' }))
$outPath = Join-Path $PSScriptRoot 'opt-p1-selfcheck.md'
[System.IO.File]::WriteAllLines($outPath, $out, (New-Object System.Text.UTF8Encoding($false)))
Write-Output ('report: ' + $outPath)
Write-Output ('allPass=' + $allPass)
