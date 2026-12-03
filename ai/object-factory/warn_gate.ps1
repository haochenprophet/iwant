# ai/object-factory/warn_gate.ps1
# Round 061: compare a build log against the accepted warning whitelist.
param([Parameter(Mandatory=$true)][string]$Log)
$baseline = Get-Content 'E:\github\iwant\ai\object-factory\warning_baseline.json' -Raw | ConvertFrom-Json
$lines = Get-Content $Log
$warn = @()
foreach ($l in $lines) {
  if ($l -match '([^\\/]+\.(?:h|cpp|i)):(\d+):\d+: warning: (.*)$') {
    $warn += [pscustomobject]@{ file = $Matches[1]; line = [int]$Matches[2]; msg = $Matches[3] }
  }
}
"warnings in log: " + $warn.Count

$new = @()
foreach ($w in $warn) {
  $ok = $false
  foreach ($b in $baseline.whitelist) {
    if ($b.file.EndsWith($w.file) -and $b.line -eq $w.line -and $w.msg.Contains($b.symbol)) { $ok = $true; break }
  }
  if (-not $ok) { $new += $w }
}
"new (not whitelisted): " + $new.Count
$new | ForEach-Object { "  NEW " + $_.file + ":" + $_.line + "  " + $_.msg }

$seen = @()
foreach ($w in $warn) {
  foreach ($b in $baseline.whitelist) {
    if ($b.file.EndsWith($w.file) -and $b.line -eq $w.line -and $w.msg.Contains($b.symbol)) { $seen += ($b.file + ":" + $b.line) }
  }
}
"whitelisted hits: " + (($seen | Sort-Object -Unique).Count) + " / " + $baseline.whitelist.Count
if ($new.Count -gt 0) { exit 1 }
exit 0
