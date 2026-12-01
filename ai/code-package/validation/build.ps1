# build.ps1 — 用 Zig 自带 C++ 工具链编译 src/code 智能动作验证壳
# -Out names the produced binary (default code_cli.exe; code_test.ps1 asks for code-test.exe)
param(
    [string]$Out = 'code_cli.exe'
)
$ErrorActionPreference = 'Stop'
$root = 'E:\github\iwant'
$deps = Join-Path $root 'ai\file-class\tools\deps'
$here = $PSScriptRoot

if (-not (Test-Path (Join-Path $deps 'ziglang'))) {
    Write-Host '[build] installing ziglang to ai/file-class/tools/deps ...'
    python -m pip install --disable-pip-version-check --no-warn-script-location --timeout 180 `
        -i https://pypi.tuna.tsinghua.edu.cn/simple --target $deps ziglang | Out-Null
}
$env:PYTHONPATH = $deps

$sources = @(
    (Join-Path $here 'stub_impl.cpp'),
    (Join-Path $here 'harness_main.cpp'),
    (Join-Path $root 'src\memory\myMemory.cpp'),
    (Join-Path $root 'src\file\file.cpp'),
    (Join-Path $root 'src\file\fileMeta.cpp'),
    (Join-Path $root 'src\file\fileText.cpp'),
    (Join-Path $root 'src\file\fileDir.cpp'),
    (Join-Path $root 'src\file\fileHash.cpp'),
    (Join-Path $root 'src\file\filePath.cpp'),
    (Join-Path $root 'src\code\code.cpp'),
    (Join-Path $root 'src\code\code_knowledge.cpp'),
    (Join-Path $root 'src\code\code_lexer.cpp'),
    (Join-Path $root 'src\code\code_parser.cpp'),
    (Join-Path $root 'src\code\code_store.cpp'),
    (Join-Path $root 'src\code\code_semantic.cpp'),
    (Join-Path $root 'src\code\code_ir.cpp'),
    (Join-Path $root 'src\code\code_gen.cpp'),
    (Join-Path $root 'src\code\code_proc.cpp'),
    (Join-Path $root 'src\code\code_verify.cpp'),
    (Join-Path $root 'src\code\code_debug.cpp'),
    (Join-Path $root 'src\code\code_selfgen.cpp'),
    (Join-Path $root 'src\code\code_repair.cpp'),
    (Join-Path $root 'src\code\code_actiongen.cpp'),
    (Join-Path $root 'src\code\code_scan.cpp'),
    (Join-Path $root 'src\code\code_optimize.cpp'),
    (Join-Path $root 'src\code\code_tree.cpp'),
    (Join-Path $root 'src\code\code_vcs_odb.cpp'),
    (Join-Path $root 'src\code\code_vcs_refs.cpp'),
    (Join-Path $root 'src\code\code_vcs_index.cpp'),
    (Join-Path $root 'src\code\code_vcs_tree.cpp'),
    (Join-Path $root 'src\code\code_vcs_commit.cpp'),
    (Join-Path $root 'src\code\code_vcs_merge.cpp'),
    (Join-Path $root 'src\code\code_vcs_remote.cpp'),
    (Join-Path $root 'src\code\code_vcs_gc.cpp'),
    (Join-Path $root 'src\code\code_vcs_status.cpp'),
    (Join-Path $root 'src\code\code_vcs_diff.cpp'),
    (Join-Path $root 'src\code\code_vcs_pack.cpp'),
    (Join-Path $root 'src\code\code_vcs_gitpack.cpp'),
    (Join-Path $root 'src\code\code_vcs_repo.cpp'),
    (Join-Path $root 'src\code\code_vcs_rev.cpp'),
    (Join-Path $root 'src\code\code_vcs_object.cpp'),
    (Join-Path $root 'src\code\code_vcs_branch.cpp'),
    (Join-Path $root 'src\code\code_vcs_history.cpp'),
    (Join-Path $root 'src\code\code_vcs_work.cpp'),
    (Join-Path $root 'src\code\code_vcs_help.cpp'),
    (Join-Path $root 'src\code\code_vcs.cpp')
)

$arguments = @(
    'c++', '-std=c++11', '-O1', '-g0', '-Wall', '-Wextra', '-Wno-unused-parameter',
    '-DWINDOWS_OS=1', '-DLINUX_OS=0', '-DFILE_TEST=0', '-DCODE_TEST=0',
    '-DCODE_KNOWLEDGE_TEST=0', '-DCODE_LEXER_TEST=0', '-DCODE_PARSER_TEST=0',
    '-I', (Join-Path $here 'stub'),
    '-I', (Join-Path $root 'src'),
    '-I', (Join-Path $root 'src\file'),
    '-I', (Join-Path $root 'src\code'),
    '-o', (Join-Path $here $Out)
) + $sources

& python -m ziglang @arguments
if ($LASTEXITCODE -ne 0) { Write-Host '[build] FAILED'; exit 1 }
Write-Host ('[build] ok: ' + (Join-Path $here $Out))
