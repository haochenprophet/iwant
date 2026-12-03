# Build the real src/path workers against a minimal Object stub.
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent (Split-Path -Parent (Split-Path -Parent $PSScriptRoot))
$deps = Join-Path $root 'ai\file-class\tools\deps'
$here = $PSScriptRoot
$out = Join-Path $here 'path_test.exe'
if (-not (Test-Path (Join-Path $deps 'ziglang'))) {
    Write-Host '[build] installing ziglang to ai/file-class/tools/deps ...'
    python -m pip install --disable-pip-version-check --no-warn-script-location --timeout 180 `
        -i https://pypi.tuna.tsinghua.edu.cn/simple --target $deps ziglang | Out-Null
}
$env:PYTHONPATH = $deps
$sources = @(
    (Join-Path $here 'stub_impl.cpp'),
    (Join-Path $here 'harness_main.cpp'),
    (Join-Path $root 'src\path\path_parse.cpp'),
    (Join-Path $root 'src\path\path_url.cpp'),
    (Join-Path $root 'src\path\path_fs.cpp'),
    (Join-Path $root 'src\path\path_match.cpp'),
    (Join-Path $root 'src\path\path.cpp'),
    (Join-Path $root 'src\uri\uri_codec.cpp'),
    (Join-Path $root 'src\uri\uri_query.cpp'),
    (Join-Path $root 'src\uri\uri.cpp'),
    (Join-Path $root 'src\uri\url.cpp')
)
$arguments = @(
    'c++', '-std=c++11', '-O1', '-g0', '-Wall', '-Wextra', '-Wno-unused-parameter',
    '-DWINDOWS_OS=1', '-DLINUX_OS=0', '-DUNICODE', '-D_UNICODE',
    '-I', (Join-Path $here 'stub'),
    '-I', (Join-Path $root 'src'),
    '-o', $out
) + $sources
& python -m ziglang @arguments
if ($LASTEXITCODE -ne 0) { Write-Host '[build] FAILED'; exit 1 }
Write-Host ('[build] ok: ' + $out)
