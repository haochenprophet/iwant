# build.ps1 - build interpret_cli.exe from real src/interpret + src/runtime + src/keywords
# Uses the same vendored Zig + minimal Object stubs as ai/code-package/validation.
$ErrorActionPreference = 'Stop'
$root = 'E:\github\iwant'
$deps = Join-Path $root 'ai\file-class\tools\deps'
$here = $PSScriptRoot
$stub = Join-Path $root 'ai\code-package\validation\stub'

if (-not (Test-Path (Join-Path $deps 'ziglang'))) {
    Write-Host '[build] installing ziglang to ai/file-class/tools/deps ...'
    python -m pip install --disable-pip-version-check --no-warn-script-location --timeout 180 `
        -i https://pypi.tuna.tsinghua.edu.cn/simple --target $deps ziglang | Out-Null
}
$env:PYTHONPATH = $deps

$keywordSources = Get-ChildItem (Join-Path $root 'src\keywords') -Filter *.cpp |
    Where-Object { $_.Name -ne 'keyword.cpp' } |
    ForEach-Object { $_.FullName }

$sources = @(
    (Join-Path $root 'ai\code-package\validation\stub_impl.cpp'),
    (Join-Path $here 'harness_main.cpp'),
    (Join-Path $root 'src\code\code_knowledge.cpp'),
    (Join-Path $root 'src\code\code_lexer.cpp'),
    (Join-Path $root 'src\code\code_parser.cpp'),
    (Join-Path $root 'src\runtime\value.cpp'),
    (Join-Path $root 'src\runtime\scope.cpp'),
    (Join-Path $root 'src\runtime\context.cpp'),
    (Join-Path $root 'src\keywords\keyword.cpp'),
    (Join-Path $root 'src\interpret\interpret.cpp'),
    (Join-Path $root 'src\interpret\interpret_action.cpp'),
    (Join-Path $root 'src\interpret\interpret_node.cpp'),
    (Join-Path $root 'src\interpret\interpret_tree.cpp'),
    (Join-Path $root 'src\interpret\interpret_context.cpp')
) + $keywordSources

$arguments = @(
    'c++', '-std=c++11', '-O1', '-g0', '-Wall', '-Wextra', '-Wno-unused-parameter',
    '-DWINDOWS_OS=1', '-DLINUX_OS=0', '-DINTERPRET_TEST=0',
    '-I', $stub,
    '-I', (Join-Path $root 'src'),
    '-I', (Join-Path $root 'src\interpret'),
    '-I', (Join-Path $root 'src\keywords'),
    '-I', (Join-Path $root 'src\runtime'),
    '-I', (Join-Path $root 'src\code'),
    '-o', (Join-Path $here 'interpret_cli.exe')
) + $sources

& python -m ziglang @arguments
if ($LASTEXITCODE -ne 0) { Write-Host '[build] FAILED'; exit 1 }
Write-Host ('[build] ok: ' + (Join-Path $here 'interpret_cli.exe'))
