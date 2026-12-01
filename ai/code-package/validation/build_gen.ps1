# build_gen.ps1 — B4 feasibility: compile the real Ccode with a GENERATED action table
$ErrorActionPreference = 'Stop'
$root = 'E:\github\iwant'
$deps = Join-Path $root 'ai\file-class\tools\deps'
$here = $PSScriptRoot
$env:PYTHONPATH = $deps

$genDir = Join-Path $here 'gen_table'
if (Test-Path $genDir) { Remove-Item $genDir -Recurse -Force }
New-Item -ItemType Directory -Path $genDir -Force | Out-Null

$cli = Join-Path $here 'code_cli.exe'
if (-not (Test-Path $cli)) { Write-Host '[build_gen] code_cli.exe missing, run build.ps1 first'; exit 1 }

& $cli actiongen (Join-Path $here 'actions.kdb') $genDir compat | Out-Host
if ($LASTEXITCODE -ne 0) { Write-Host '[build_gen] actiongen failed'; exit 1 }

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
    '-DCODE_ACTION_USE_GEN=1',
    '-I', $genDir,
    '-I', (Join-Path $here 'stub'),
    '-I', (Join-Path $root 'src'),
    '-I', (Join-Path $root 'src\file'),
    '-I', (Join-Path $root 'src\code'),
    '-o', (Join-Path $here 'code_cli_gen.exe')
) + $sources

& python -m ziglang @arguments
if ($LASTEXITCODE -ne 0) { Write-Host '[build_gen] FAILED'; exit 1 }
Write-Host ('[build_gen] ok: ' + (Join-Path $here 'code_cli_gen.exe'))
