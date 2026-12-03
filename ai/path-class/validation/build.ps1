# Build the real src/path sources against a minimal Object stub.
# Outputs: path_test.exe (harness) and path_cli.exe (independent command entry).
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent (Split-Path -Parent (Split-Path -Parent $PSScriptRoot))
$deps = Join-Path $root 'ai\file-class\tools\deps'
$here = $PSScriptRoot
if (-not (Test-Path (Join-Path $deps 'ziglang'))) {
    Write-Host '[build] installing ziglang to ai/file-class/tools/deps ...'
    python -m pip install --disable-pip-version-check --no-warn-script-location --timeout 180 `
        -i https://pypi.tuna.tsinghua.edu.cn/simple --target $deps ziglang | Out-Null
}
$env:PYTHONPATH = $deps
$common = @(
    (Join-Path $here 'stub_impl.cpp'),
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
$flags = @(
    'c++', '-std=c++11', '-O1', '-g0', '-Wall', '-Wextra', '-Wno-unused-parameter',
    '-DWINDOWS_OS=1', '-DLINUX_OS=0', '-DUNICODE', '-D_UNICODE',
    '-I', (Join-Path $here 'stub'),
    '-I', (Join-Path $root 'src')
)
foreach ($target in @(
    @{ main = 'harness_main.cpp'; out = 'path_test.exe' },
    @{ main = 'cli_main.cpp'; out = 'path_cli.exe' }
)) {
    $out = Join-Path $here $target.out
    $args = $flags + @('-o', $out, (Join-Path $here $target.main)) + $common
    & python -m ziglang @args
    if ($LASTEXITCODE -ne 0) { Write-Host ('[build] FAILED: ' + $target.out); exit 1 }
    Write-Host ('[build] ok: ' + $out)
}
