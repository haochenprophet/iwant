# ai/object-factory/error_gate.ps1
# Round 077: error control must be set through Ccontext::error() only.
# Direct ControlFlow::error assignment bypasses the message + non-zero rc contract (B11).
$root = 'E:\github\iwant\src\keywords'
$files = Get-ChildItem $root -Filter *.cpp | Where-Object { $_.Name -ne 'keyword_context.cpp' }
$pattern = 'set_control\s*\(\s*ControlFlow::error|control\s*=\s*ControlFlow::error'
$hits = @()
foreach ($f in $files) {
  $m = Select-String -Path $f.FullName -Pattern $pattern
  if ($m) { $hits += $m }
}
"files scanned: " + $files.Count
"direct error assignments: " + $hits.Count
$hits | ForEach-Object { "  " + $_.Path.Split('\')[-1] + ":" + $_.LineNumber + "  " + $_.Line.Trim() }
if ($hits.Count -gt 0) { exit 1 }
exit 0
