# ai/object-factory/register_batch.ps1
# Round 034: idempotently add REGISTER_OBJECT_CLASS(<Class>) to every .cpp of a package.
# Usage: register_batch.ps1 -Package deploy
param([Parameter(Mandatory=$true)][string]$Package)
$root = 'E:\github\iwant\src'
$dir = Join-Path $root $Package
if (-not (Test-Path $dir)) { throw "package not found: $dir" }

$nl = [Environment]::NewLine
$added = 0
$skipped = 0
$missing = 0
foreach ($f in Get-ChildItem $dir -File -Filter '*.cpp') {
  $text = [System.IO.File]::ReadAllText($f.FullName)
  $m = [regex]::Match($text, 'int\s+(C\w+)::my_init\s*\(\s*void\s*\*\s*\w*\s*\)')
  if (-not $m.Success) { $missing++; continue }
  $cls = $m.Groups[1].Value
  if ($text -match ('REGISTER_OBJECT_CLASS\(' + $cls + '\)')) { $skipped++; continue }

  $anchor = $m.Value
  $line = 'REGISTER_OBJECT_CLASS(' + $cls + ')'
  $newText = $text.Replace($anchor, $line + $nl + $anchor)
  [System.IO.File]::WriteAllText($f.FullName, $newText)
  $added++
}
"package=$Package added=$added skipped=$skipped no_my_init=$missing"
