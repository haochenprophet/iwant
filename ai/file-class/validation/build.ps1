# build.ps1 —— 用 Zig 自带 C++ 工具链编译“src/file + 最小桩”，用于行为验证
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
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
    (Join-Path $root 'src\memory\myMemory.cpp'),
    (Join-Path $root 'src\file\file.cpp'),
    (Join-Path $root 'src\file\fileTree.cpp'),
    (Join-Path $root 'src\file\fileMeta.cpp'),
    (Join-Path $root 'src\file\fileText.cpp'),
    (Join-Path $root 'src\file\fileDir.cpp'),
    (Join-Path $root 'src\file\fileHash.cpp'),
    (Join-Path $root 'src\file\filePath.cpp')
)
$tree = @(Get-ChildItem (Join-Path $root 'src\tree\*.cpp') | ForEach-Object { $_.FullName })
$sources = $common + $tree

$flags = @(
    'c++', '-std=c++11', '-O1', '-g0', '-Wall', '-Wextra', '-Wno-unused-parameter',
    '-Wno-overloaded-virtual', '-DWHERE_I=((void)0)',
    '-DWINDOWS_OS=1', '-DLINUX_OS=0', '-DFILE_TEST=0',
    '-I', (Join-Path $here 'stub'),
    '-I', (Join-Path $root 'src'),
    '-I', (Join-Path $root 'src\file')
)

$arguments = $flags + @('-o', (Join-Path $here 'file_class_test.exe')) + @(
    (Join-Path $here 'harness_main.cpp')
) + $sources
& python -m ziglang @arguments
if ($LASTEXITCODE -ne 0) { Write-Host '[build] file_class_test FAILED'; exit 1 }
Write-Host ('[build] ok: ' + (Join-Path $here 'file_class_test.exe'))

# file-tree API/CLI harness (same sources + tree_main.cpp)
$treeArguments = $flags + @('-o', (Join-Path $here 'file_tree_test.exe')) + @(
    (Join-Path $here 'tree_main.cpp')
) + $sources
& python -m ziglang @treeArguments
if ($LASTEXITCODE -ne 0) { Write-Host '[build] file_tree_test FAILED'; exit 1 }
Write-Host ('[build] ok: ' + (Join-Path $here 'file_tree_test.exe'))
