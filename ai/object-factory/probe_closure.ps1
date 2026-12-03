# ai/object-factory/probe_closure.ps1
# Round 029: measure the link closure of a set of sources.
# Usage: probe_closure.ps1 -Sources a.cpp,b.cpp,...
param(
  [Parameter(Mandatory=$true)][string]$Sources
)
$zig = 'E:\github\iwant\ai\file-class\tools\deps\ziglang\zig.exe'
$root = 'E:\github\iwant'
$exe = Join-Path $env:TEMP 'probe_closure.exe'

$list = @(
  'c++','-std=c++11','-O1','-Wno-unused-parameter',
  '-DWINDOWS_OS=1','-DLINUX_OS=0','-DUNICODE','-D_UNICODE',
  '-I', (Join-Path $root 'ai\object-factory\miniworld_stub'),
  '-I', (Join-Path $root 'ai\object-factory\stub'),
  '-I', (Join-Path $root 'src'),
  '-o', $exe
)
foreach ($s in ($Sources -split ',')) {
  $p = $s.Trim()
  if ($p -ne '') { $list += (Join-Path $root $p) }
}

$log = & $zig @list 2>&1
$code = $LASTEXITCODE
$undef = @()
foreach ($line in $log) {
  if ($line -match 'undefined symbol: (.+)$') { $undef += $Matches[1] }
}
"exit=$code"
"undefined symbols: " + $undef.Count
$undef | Select-Object -Unique | Select-Object -First 20
Remove-Item $exe -Force -ErrorAction SilentlyContinue
exit 0
