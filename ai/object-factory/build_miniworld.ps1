# ai/object-factory/build_miniworld.ps1
# Minimal-world runtime gate: object core + relation + selected packages + file closure.
# functional gate: report warnings, do not abort
$ErrorActionPreference = 'Continue'
$zig = 'E:\github\iwant\ai\file-class\tools\deps\ziglang\zig.exe'
$root = 'E:\github\iwant'
$exe = Join-Path $root 'ai\object-factory\miniworld_test.exe'

$sources = @(
  'ai\object-factory\miniworld_test.cpp',
  'ai\object-factory\miniworld_stub.cpp',
  'src\object\object.cpp',
  'src\object\object_expr.cpp',
  'src\relation\relation.cpp',
  'src\text\text.cpp',
  'src\text\text_line.cpp',
  'src\text\text_split.cpp',
  'src\build\build.cpp',
  'src\build\build_makefile.cpp',
  'src\math\crc.cpp',
  'src\math\md5.cpp',
  'src\math\sha.cpp',
  'src\keywords\keyword_value.cpp',
  'src\keywords\keyword_context.cpp',
  'src\keywords\keyword_node.cpp',
  'src\keywords\keyword_scope.cpp',
  'src\keywords\keyword.cpp',
  'src\keywords\keyword_exec.cpp',
  'src\path\path.cpp',
  'src\memory\myMemory.cpp',
  'src\output\display.cpp',
  'src\algorithm\replace.cpp',
  'src\algorithm\insert.cpp',
  'src\algorithm\find.cpp',
  'src\locate\locate.cpp',
  'src\file\file.cpp',
  'src\file\fileText.cpp',
  'src\file\fileMeta.cpp',
  'src\file\fileDir.cpp',
  'src\file\fileHash.cpp',
  'src\file\filePath.cpp',
  'src\file\fileAllot.cpp'
) | ForEach-Object { Join-Path $root $_ }

foreach ($f in $sources) { if (-not (Test-Path $f)) { throw "missing source: $f" } }

$args = @(
  'c++','-std=c++11','-O1','-Wall','-Wextra','-Wno-unused-parameter',
  '-DWINDOWS_OS=1','-DLINUX_OS=0','-DUNICODE','-D_UNICODE',
  '-I', (Join-Path $root 'ai\object-factory\miniworld_stub'),
  '-I', (Join-Path $root 'ai\object-factory\stub'),
  '-I', (Join-Path $root 'src'),
  '-o', $exe
) + $sources + (Get-ChildItem (Join-Path $root 'src\deploy') -Filter '*.cpp' | ForEach-Object { $_.FullName })

& $zig @args
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& $exe
$code = $LASTEXITCODE
Remove-Item $exe -Force -ErrorAction SilentlyContinue
exit $code
