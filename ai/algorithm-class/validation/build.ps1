# Build the extended src/algorithm library against the minimal Object stub.
param(
    [string]$Out = 'algorithm_test.exe'
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent (Split-Path -Parent (Split-Path -Parent $PSScriptRoot))
$deps = Join-Path $root 'ai\file-class\tools\deps'
$here = $PSScriptRoot
if (-not (Test-Path (Join-Path $deps 'ziglang'))) {
    Write-Host '[build] installing ziglang ...'
    python -m pip install --disable-pip-version-check --no-warn-script-location --timeout 180 `
        -i https://pypi.tuna.tsinghua.edu.cn/simple --target $deps ziglang | Out-Null
}
$env:PYTHONPATH = $deps
$stub = Join-Path $root 'ai\iwant-class\validation'
$sources = @(
    (Join-Path $stub 'stub_impl.cpp'),
    (Join-Path $here 'harness_main.cpp'),
    (Join-Path $root 'src\algorithm\sort.cpp'),
    (Join-Path $root 'src\algorithm\bits.cpp'),
    (Join-Path $root 'src\algorithm\number.cpp'),
    (Join-Path $root 'src\algorithm\statistics.cpp'),
    (Join-Path $root 'src\algorithm\string_alg.cpp'),
    (Join-Path $root 'src\algorithm\dp.cpp'),
    (Join-Path $root 'src\algorithm\graph.cpp'),
    (Join-Path $root 'src\algorithm\matrix.cpp'),
    (Join-Path $root 'src\algorithm\ml.cpp')
)
$arguments = @(
    'c++', '-std=c++11', '-O1', '-g0', '-Wall', '-Wextra', '-Wno-unused-parameter',
    '-DWINDOWS_OS=1', '-DLINUX_OS=0', '-DWHERE_I=((void)0)',
    '-I', (Join-Path $stub 'stub'),
    '-I', (Join-Path $root 'src'),
    '-I', (Join-Path $root 'src\algorithm'),
    '-o', (Join-Path $here $Out)
) + $sources
& python -m ziglang @arguments
if ($LASTEXITCODE -ne 0) { Write-Host '[build] FAILED'; exit 1 }
Write-Host ('[build] ok: ' + (Join-Path $here $Out))
