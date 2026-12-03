# sources.ps1 — P147: single source manifest of the code-package validation build
# build.ps1 (real action table) and build_gen.ps1 (generated action table) both dot-source
# this file, so the 65 translation units, the common compiler flags and the include
# directories are maintained once. Each caller keeps its own output name, and build_gen
# keeps the generated header directory + -DCODE_ACTION_USE_GEN=1.
# usage: . (Join-Path $PSScriptRoot 'sources.ps1')
$ErrorActionPreference = 'Stop'

# repository root of the checkout that holds this validation directory:
# <root>/ai/code-package/validation -> three levels up
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
$here = $PSScriptRoot

# the validation shell links the local stubs, the real memory/file package, the 38
# real src/code translation units, the 16 uri/socket/http/ftp transport units and the gitfmt layer: 65 in total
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
    (Join-Path $root 'src\code\code_vcs_submodule.cpp'),
    (Join-Path $root 'src\code\code_vcs_help.cpp'),
    (Join-Path $root 'src\code\code_vcs_transport.cpp'),
    (Join-Path $root 'src\code\code_vcs_gitfmt.cpp'),
    (Join-Path $root 'src\code\code_vcs.cpp'),
    (Join-Path $root 'src\socket\socket.cpp'),
    (Join-Path $root 'src\socket\socket_stream.cpp'),
    (Join-Path $root 'src\socket\socket_tls.cpp'),
    (Join-Path $root 'src\socket\socket_util.cpp'),
    (Join-Path $root 'src\uri\uri.cpp'),
    (Join-Path $root 'src\uri\uri_codec.cpp'),
    (Join-Path $root 'src\uri\uri_query.cpp'),
    (Join-Path $root 'src\uri\url.cpp'),
    (Join-Path $root 'src\http\http_message.cpp'),
    (Join-Path $root 'src\http\http_parser.cpp'),
    (Join-Path $root 'src\http\http_client.cpp'),
    (Join-Path $root 'src\http\http_server.cpp'),
    (Join-Path $root 'src\http\http.cpp'),
    (Join-Path $root 'src\ftp\ftp_reply.cpp'),
    (Join-Path $root 'src\ftp\ftp_client.cpp'),
    (Join-Path $root 'src\ftp\ftp.cpp')
)

# a source added to or removed from src/code must update the count here as well; the
# manifest fails fast instead of silently building an inconsistent binary
if ($sources.Count -ne 65) {
    throw ('sources.ps1: expected 65 translation units, found ' + $sources.Count)
}

# common compiler arguments of both builds (-Wall -Wextra must stay warning free;
# -Wno-unused-parameter covers the framework Object interface)
$commonFlags = @(
    'c++', '-std=c++11', '-O1', '-g0', '-Wall', '-Wextra', '-Wno-unused-parameter',
    '-DWINDOWS_OS=1', '-DLINUX_OS=0', '-DFILE_TEST=0', '-DCODE_TEST=0',
    '-DCODE_KNOWLEDGE_TEST=0', '-DCODE_LEXER_TEST=0', '-DCODE_PARSER_TEST=0',
    '-DHTTP_TEST=0', '-DFTP_TEST=0', '-DURI_TEST=0'
)

# include directories of both builds; build_gen.ps1 prepends its generated table dir
$commonIncludes = @(
    (Join-Path $here 'stub'),
    (Join-Path $root 'src'),
    (Join-Path $root 'src\file'),
    (Join-Path $root 'src\code')
)
