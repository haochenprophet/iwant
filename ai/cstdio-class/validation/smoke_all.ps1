# Run the combined cstdio/cstdlib/ctime/ctype/string native-comparison harness.
$ErrorActionPreference = 'Stop'
$here = $PSScriptRoot
$exe = Join-Path $here 'cstd_all_test.exe'
if (-not (Test-Path $exe)) {
    Write-Host "missing $exe; run build_all.ps1 first"
    exit 1
}
$out = & $exe 2>&1 | Out-String
Write-Host $out
$m = [regex]::Match($out, 'CSTD pass=(\d+) fail=(\d+)')
if (-not $m.Success) { Write-Host '[smoke] FAILED: summary not found'; exit 1 }
$pass = [int]$m.Groups[1].Value
$fail = [int]$m.Groups[2].Value
Write-Host ("smoke: pass={0} fail={1}" -f $pass, $fail)
if ($fail -ne 0) { exit 1 }
