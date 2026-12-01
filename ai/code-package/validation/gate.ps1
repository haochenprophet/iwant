# gate.ps1 — one-shot code package gate: build -> smoke -> tools -> help consistency [-> diff]
# Usage: powershell -File ai/code-package/validation/gate.ps1 [-Old <old code_cli.exe>] [-SkipBuild]
param(
    [string]$Old = '',
    [switch]$SkipBuild,
    [switch]$WithDiff,
    [switch]$ArchiveBaseline
)
$ErrorActionPreference = 'Continue'
$here = $PSScriptRoot
$tools = Join-Path (Split-Path (Split-Path $here -Parent) -Parent) 'code-package\tools'
if ($WithDiff -and -not $Old) { $baseDir = Join-Path $here 'baseline'; $cand = $null; if (Test-Path $baseDir) { $cand = Get-ChildItem $baseDir -Filter '*.exe' -ErrorAction SilentlyContinue | Sort-Object LastWriteTime -Descending | Select-Object -First 1 }; if (-not $cand) { $cand = Get-ChildItem $here -Filter 'code_cli_p*.exe' -ErrorAction SilentlyContinue | Sort-Object LastWriteTime -Descending | Select-Object -First 1 }; if ($cand) { $Old = $cand.FullName; Write-Host ('gate_baseline=' + $Old) } else { Write-Host 'gate_diff=skipped reason=no baseline exe' } }
if ($Old -and -not (Test-Path $Old)) { Write-Host ('gate_error: old exe not found: ' + $Old); Write-Host 'gate=fail stage=diff'; exit 1 }
$sw = [System.Diagnostics.Stopwatch]::StartNew()
function Stage([string]$name, [scriptblock]$block) {
    $t0 = $sw.ElapsedMilliseconds
    $out = & $block 2>&1
    $code = $LASTEXITCODE
    if ($code -ne 0) {
        if ($out) { Write-Host (($out | Out-String).Trim()) }
        Write-Host ('gate_fail stage=' + $name + ' exit=' + $code)
        Write-Host ('gate=fail stage=' + $name); exit 1
    }
    Write-Host ('gate_stage=ok stage=' + $name + ' ms=' + ([int]($sw.ElapsedMilliseconds - $t0)))
}
if (-not $SkipBuild) {
    Stage 'build' { powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $here 'build.ps1') }
    Stage 'build_gen' { powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $here 'build_gen.ps1') }
}
$smoke = & powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $here 'smoke.ps1') 2>&1
$smokeText = ($smoke | Out-String)
$m = [regex]::Match($smokeText, 'code-cli: pass=(\d+) fail=(\d+)')
if (-not $m.Success) { Write-Host 'gate=fail stage=smoke'; Write-Host $smokeText; exit 1 }
$pass = [int]$m.Groups[1].Value; $fail = [int]$m.Groups[2].Value
if ($fail -ne 0) { Write-Host ('gate=fail stage=smoke fail=' + $fail); Write-Host $smokeText; exit 1 }
Write-Host ('gate_stage=ok stage=smoke tests=' + $pass)
Stage 'tools_check' { python (Join-Path $tools 'tools_check.py') }
Stage 'help_consistency' { python (Join-Path $tools 'help_consistency_check.py') }
if ($Old) {
    Stage 'diff' { powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $here 'diff.ps1') -Old $Old }
}
Write-Host ('gate=ok tests=' + $pass + ' ms=' + [int]$sw.ElapsedMilliseconds)
$report = Join-Path $here 'gate_last.txt'
$stamp = (Get-Date).ToString('yyyy-MM-ddTHH:mm:ss')
$head = ''
$gitOut = & git -C (Split-Path (Split-Path $here -Parent) -Parent) rev-parse --short HEAD 2>$null
if ($LASTEXITCODE -eq 0 -and $gitOut) { $head = ($gitOut | Select-Object -First 1) }
$elapsed = [int]$sw.ElapsedMilliseconds
Set-Content -Path $report -Value ('gate=ok tests=' + $pass + ' stages=build,build_gen,smoke,tools_check,help_consistency at=' + $stamp + ' commit=' + $head + ' ms=' + $elapsed) -Encoding UTF8 -ErrorAction SilentlyContinue
Write-Host ('gate_report=' + $report)
if ($ArchiveBaseline) {
    $baseDir = Join-Path $here 'baseline'
    if (-not (Test-Path $baseDir)) { New-Item -ItemType Directory -Path $baseDir | Out-Null }
    $tag = ''
    $tagOut = & git -C (Split-Path (Split-Path $here -Parent) -Parent) describe --tags --abbrev=0 2>$null
    if ($LASTEXITCODE -eq 0 -and $tagOut) { $tag = ($tagOut | Select-Object -First 1) } else { $tag = 'code_cli' }
    $dest = Join-Path $baseDir ('code_cli_' + $tag + '.exe')
    $exe = Join-Path $here 'code_cli.exe'
    if (Test-Path $exe) { Copy-Item $exe $dest -Force; Write-Host ('gate_archive=' + $dest) }
}
exit 0
