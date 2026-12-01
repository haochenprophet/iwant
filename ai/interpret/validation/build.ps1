# build.ps1 - build keywords_cli.exe from real src/keywords (runtime + tree + executor)
# Uses the same vendored Zig + minimal Object stubs as ai/code-package/validation.
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
$deps = Join-Path $root 'ai\file-class\tools\deps'
$here = $PSScriptRoot
$stub = Join-Path $root 'ai\code-package\validation\stub'

if (-not (Test-Path (Join-Path $deps 'ziglang'))) {
    Write-Host '[build] installing ziglang to ai/file-class/tools/deps ...'
    python -m pip install --disable-pip-version-check --no-warn-script-location --timeout 180 `
        -i https://pypi.tuna.tsinghua.edu.cn/simple --target $deps ziglang | Out-Null
}
$env:PYTHONPATH = $deps
# isolate the compiler cache: other agent sessions also build with Zig concurrently
$env:ZIG_GLOBAL_CACHE_DIR = Join-Path $env:TEMP 'iwant-zig-global-cache'
$env:ZIG_LOCAL_CACHE_DIR = Join-Path $env:TEMP 'iwant-zig-local-cache'

$keywordSources = Get-ChildItem (Join-Path $root 'src\keywords') -Filter *.cpp |
    Where-Object { $_.Name -ne 'keyword.cpp' } |
    ForEach-Object { $_.FullName }

$sources = @(
    (Join-Path $root 'ai\code-package\validation\stub_impl.cpp'),
    (Join-Path $here 'harness_main.cpp'),
    (Join-Path $root 'src\code\code_knowledge.cpp'),
    (Join-Path $root 'src\code\code_lexer.cpp'),
    (Join-Path $root 'src\code\code_parser.cpp'),
    (Join-Path $root 'src\keywords\keyword_value.cpp'),
    (Join-Path $root 'src\keywords\keyword_scope.cpp'),
    (Join-Path $root 'src\keywords\keyword_context.cpp'),
    (Join-Path $root 'src\keywords\keyword.cpp'),
    (Join-Path $root 'src\keywords\keywords.cpp'),
    (Join-Path $root 'src\keywords\keywords_action.cpp'),
    (Join-Path $root 'src\keywords\keyword_node.cpp'),
    (Join-Path $root 'src\keywords\keyword_tree.cpp'),
    (Join-Path $root 'src\keywords\keyword_exec.cpp'),
    (Join-Path $root 'src\keywords\keyword_sql.cpp')
) + $keywordSources

$arguments = @(
    'c++', '-std=c++11', '-O1', '-g0', '-Wall', '-Wextra', '-Wno-unused-parameter',
    '-DWINDOWS_OS=1', '-DLINUX_OS=0', '-DKEYWORDS_TEST=0',
    '-I', $stub,
    '-I', (Join-Path $root 'src'),
    '-I', (Join-Path $root 'src\keywords'),
    '-I', (Join-Path $root 'src\code'),
    '-o', (Join-Path $here 'keywords_cli.exe')
) + $sources

& python -m ziglang @arguments
if ($LASTEXITCODE -ne 0) { Write-Host '[build] FAILED'; exit 1 }
Write-Host ('[build] ok: ' + (Join-Path $here 'keywords_cli.exe'))
