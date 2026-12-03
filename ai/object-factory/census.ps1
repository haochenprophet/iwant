# ai/object-factory/census.ps1
# Round 025: reproducible census of the object-cosmos capabilities.
$src = 'E:\github\iwant\src'
$root = 'E:\github\iwant'

$pkgs = Get-ChildItem $src -Directory | Where-Object {
  (Get-ChildItem $_.FullName -File -Filter '*.cpp' -ErrorAction SilentlyContinue).Count -gt 0
}

$classNames = @()
Get-ChildItem $src -Recurse -File -Filter '*.h' | ForEach-Object {
  $m = Select-String -Path $_.FullName -Pattern '^\s*class\s+(C\w+)' -AllMatches -ErrorAction SilentlyContinue
  foreach ($x in $m) { foreach ($mm in $x.Matches) { $classNames += $mm.Groups[1].Value } }
}
$classes = ($classNames | Sort-Object -Unique)

$initNames = @()
Get-ChildItem $src -Recurse -File -Filter '*.cpp' | ForEach-Object {
  $m = Select-String -Path $_.FullName -Pattern 'int\s+(C\w+)::my_init' -AllMatches -ErrorAction SilentlyContinue
  foreach ($x in $m) { foreach ($mm in $x.Matches) { $initNames += $mm.Groups[1].Value } }
}
$inits = ($initNames | Sort-Object -Unique)

$regs = @()
Get-ChildItem $src -Recurse -File -Filter '*.cpp' | ForEach-Object {
  $m = Select-String -Path $_.FullName -Pattern 'REGISTER_OBJECT_CLASS\((\w+)\)' -AllMatches -ErrorAction SilentlyContinue
  foreach ($x in $m) { foreach ($mm in $x.Matches) { $regs += $mm.Groups[1].Value } }
}
$regs = ($regs | Sort-Object -Unique)

function Count-Pattern($root, $pattern, $include) {
  $n = 0
  Get-ChildItem $root -Recurse -File -Filter $include -ErrorAction SilentlyContinue | ForEach-Object {
    $c = (Select-String -Path $_.FullName -Pattern $pattern -AllMatches -ErrorAction SilentlyContinue | Measure-Object).Count
    $n += $c
  }
  return $n
}

$addRel = 0
Get-ChildItem $src -Recurse -File -Filter '*.cpp' | Where-Object { $_.Name -notin @('object.cpp','relation.cpp') } | ForEach-Object {
  $addRel += (Select-String -Path $_.FullName -Pattern '(->|\.)add_relation\(' -AllMatches -ErrorAction SilentlyContinue | Measure-Object).Count
}
$relRead = 0
Get-ChildItem $src -Recurse -File -Filter '*.cpp' | ForEach-Object {
  $relRead += (Select-String -Path $_.FullName -Pattern 'relation_of\(|relation_source\(' -AllMatches -ErrorAction SilentlyContinue | Measure-Object).Count
}
$sqlEmit = 0
Get-ChildItem $src -Recurse -File -Filter '*.h' | ForEach-Object {
  $sqlEmit += (Select-String -Path $_.FullName -Pattern 'object_insert_sql|relation_insert_sql' -AllMatches -ErrorAction SilentlyContinue | Measure-Object).Count
}
# Round 079: count check() occurrences, not matching lines (B12)
$tests = 0
Get-ChildItem (Join-Path $root 'ai\object-factory') -File -Filter '*test*.cpp' -ErrorAction SilentlyContinue | ForEach-Object {
  $n = ((Select-String -Path $_.FullName -Pattern '\bcheck\(' -AllMatches -ErrorAction SilentlyContinue | ForEach-Object { $_.Matches.Count }) | Measure-Object -Sum).Sum
  if ($n) { $tests += [int]$n }
}
$nmini = ((Select-String -Path (Join-Path $root 'ai\object-factory\miniworld_test.cpp') -Pattern '\bcheck\(' -AllMatches -ErrorAction SilentlyContinue | ForEach-Object { $_.Matches.Count }) | Measure-Object -Sum).Sum
$mini = if ($nmini) { [int]$nmini } else { 0 }

"packages              : " + $pkgs.Count
"class definitions     : " + $classes.Count
"my_init implementations: " + $inits.Count
"registered classes    : " + $regs.Count
"  " + ($regs -join ' ')
"add_relation call sites (excl. object/relation): " + $addRel
"relation read sites   : " + $relRead
"sql emitter refs      : " + $sqlEmit
"test assertions (ai)  : " + $tests
"miniworld assertions  : " + $mini
"coverage registered/classes: " + [math]::Round(100.0 * $regs.Count / [math]::Max(1,$classes.Count), 2) + "%"
