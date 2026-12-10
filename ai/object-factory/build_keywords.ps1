# ai/object-factory/build_keywords.ps1
# Round 054: keyword table test (links the whole 270-class vocabulary).
# keyword gate: functional only (B4-class warnings tracked separately; main gate keeps -Wall)
$ErrorActionPreference = 'Continue'
$zig = 'E:\github\iwant\ai\file-class\tools\deps\ziglang\zig.exe'
$root = 'E:\github\iwant'
$exe = Join-Path $root 'ai\object-factory\keywords_table_test.exe'
$log = Join-Path $root 'ai\object-factory\keywords_table_test.log'

$engine = @(
  'src\keywords\keyword_tree.cpp',
  'src\keywords\keyword_exec.cpp',
  'src\keywords\keyword_value.cpp',
  'src\keywords\keyword_context.cpp',
  'src\keywords\keyword_node.cpp',
  'src\keywords\keyword_scope.cpp',
  'src\keywords\keyword.cpp'
) | ForEach-Object { Join-Path $root $_ }

$words = Get-ChildItem (Join-Path $root 'src\keywords') -Filter '*.cpp' |
  Where-Object { $_.Name -notin @('keyword_tree.cpp','keyword_exec.cpp','keyword_value.cpp','keyword_context.cpp','keyword_node.cpp','keyword_scope.cpp','keyword.cpp') } |
  ForEach-Object { $_.FullName }

$code = @('src\code\code_knowledge.cpp','src\code\code_lexer.cpp','src\code\code_parser.cpp') | ForEach-Object { Join-Path $root $_ }

$args = @(
  'c++','-std=c++11','-O1','-Wno-unused-parameter',
  '-DWINDOWS_OS=1','-DLINUX_OS=0','-DUNICODE','-D_UNICODE',
  '-I', (Join-Path $root 'ai\object-factory\miniworld_stub'),
  '-I', (Join-Path $root 'ai\object-factory\stub'),
  '-I', (Join-Path $root 'src'),
  '-o', $exe,
  (Join-Path $root 'ai\object-factory\keywords_table_test.cpp'),
  (Join-Path $root 'ai\object-factory\miniworld_stub.cpp'),
  (Join-Path $root 'src\object\object.cpp'),
  (Join-Path $root 'src\object\object_expr.cpp'),
  (Join-Path $root 'src\relation\relation.cpp')
) + $engine + $words + $code

& $zig @args 2>&1 | Tee-Object -FilePath $log
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& $exe 2>&1 | Tee-Object -FilePath $log -Append
$code2 = $LASTEXITCODE
Remove-Item $exe -Force -ErrorAction SilentlyContinue
exit $code2
