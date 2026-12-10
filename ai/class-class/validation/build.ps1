# Build the real src/class template engine (Cclass) against a minimal Object/Cfile stub.
# Outputs: class_test.exe (harness) and class_gen.exe (spec-driven generator).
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
$common = @(
    (Join-Path $here 'stub_impl.cpp'),
    (Join-Path $root 'src\memory\myMemory.cpp'),
    (Join-Path $root 'src\file\file.cpp'),
    (Join-Path $root 'src\file\fileMeta.cpp'),
    (Join-Path $root 'src\file\fileText.cpp'),
    (Join-Path $root 'src\file\fileDir.cpp'),
    (Join-Path $root 'src\file\fileHash.cpp'),
    (Join-Path $root 'src\file\filePath.cpp'),
    (Join-Path $root 'src\class\class.cpp')
)
$flags = @(
    'c++', '-std=c++11', '-O1', '-g0', '-Wall', '-Wextra', '-Wno-unused-parameter',
    '-DWINDOWS_OS=1', '-DLINUX_OS=0', '-DFILE_TEST=0', '-DCLASS_TEST=0',
    '-I', (Join-Path $here 'stub'),
    '-I', (Join-Path $root 'src'),
    '-I', (Join-Path $root 'src\file')
)
foreach ($target in @(
    @{ main = 'harness_main.cpp'; out = 'class_test.exe' },
    @{ main = 'class_gen.cpp'; out = 'class_gen.exe' }
)) {
    $out = Join-Path $here $target.out
    $args = $flags + @('-o', $out, (Join-Path $here $target.main)) + $common
    & python -m ziglang @args
    if ($LASTEXITCODE -ne 0) { Write-Host ('[build] FAILED: ' + $target.out); exit 1 }
    Write-Host ('[build] ok: ' + $out)
}