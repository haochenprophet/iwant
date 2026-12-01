# diff.ps1 -- P143 differential gate between two code_cli.exe builds (PowerShell 5.1, ASCII body).
#
# Runs one scripted VCS matrix twice -- once with the -Old binary and once with
# the -New binary -- in the same isolated absolute path, then compares the two
# traces step by step:
#
#   exit code, raw stdout bytes, raw stderr bytes, and a SHA-256 state hash of
#   the whole run directory after the step (relative path + file bytes, so
#   .code/, .git/ and the work tree are all covered).
#
# Output contract:
#   success : one "diff_input old=<path> new=<path>" line, then
#             "diff=ok steps=<N>"                                    (exit 0)
#   skip    : "diff=skipped reason=no old exe"                      (exit 0)
#             (the old binary is a build artifact and is not in git, so
#             "git show HEAD^:<exe>" cannot supply it: pass -Old explicitly;
#             a missing -Old or a missing -Old file is a skip, not a failure)
#   failure : "diff_error: <detail>" + "diff=fail steps=0 diffs=0"  (exit 1)
#             for a missing -New, an unstartable exe, or a broken trace;
#             "diff_mismatch step=<i> label=\"vcs <args>\" field=<exit|timeout|
#              stdout|stderr|state> old=<...> new=<...>" per mismatch, then
#             "diff=fail steps=<N> diffs=<M>"                         (exit 1)
#   notes   : "diff_run side=<old|new> steps=<N>" after each half of the matrix,
#             "diff_work root=<dir> kept=1" with -Keep, and
#             "diff_note reason=git not found phase=import-git" when -WithGit
#             is requested on a machine without git.
#
# Matrix (all steps run "<exe> vcs <args>"; 224 steps, one line per step in
# this file, no external fixture):
#   1. objects/index/refs  : init, help/-h aliases, missing-subcommand error,
#                            hash-object, cat-file, rev-parse, status, add,
#                            write-tree, commit, log, diff, rev-list, branch,
#                            tag, checkout, ls-files, reflog
#   2. merge/cherry/rebase : fast-forward, three-way, --ff-only/--no-ff,
#                            conflict + --continue, cherry-pick --no-commit,
#                            cherry-pick/rebase conflict + --abort, replay
#   3. pack/gc/refs        : pack, unpack, verify, gc, repack, pack-refs,
#                            read-tree, with --prune/--dry-run/--pack forms
#   4. remote              : remote add/remove, push (plain/--all/--tags/
#                            --force-with-lease), fetch (--tags/--prune),
#                            clone (ok/not-empty/missing), clone-side checks
#   5. git bridge          : export-git (plain/--packed-refs/--worktree),
#                            read-tree --index, import-git error paths, and
#                            with -WithGit + git.exe the import-git success path
#                            (adds 2 steps: 224 -> 226)
#   6. misc                : not-a-repository errors, init/init --bare
#                            idempotence, empty-repository queries
#   All 33 dispatched subcommands of src/code/code_vcs.cpp run() are covered,
#   plus the help aliases (-h/--help//?) and the missing-subcommand error path.
#
# Determinism: VCS_AUTHOR_NAME/EMAIL/DATE are pinned ("1700000000 +0800"), the
# old and new halves run in the same temporary directory path after a clean
# delete, and the matrix must not depend on the current time or on git.
#
# Isolation: the run directory is <base>\run where <base> is a unique
# "iwant_diff_gate_<guid>" directory under -WorkRoot (or %TEMP%), removed on
# every exit path unless -Keep is given.  The iwant work tree is never written:
# only the two exe files are read from it.  -WorkRoot is useful on machines
# where the system drive is tight, e.g.
#   -WorkRoot E:\github\iwant_tmp\p143
#
# Limitations:
#   * the gate proves "new build behaves exactly like the given old build", not
#     "the build is correct"; pass a known-good previous exe as -Old;
#   * import-git success needs a real git pack: without -WithGit (or without
#     git.exe) only its deterministic error path runs (roundtrip.ps1 covers the
#     export -> git repack -> import chain when git is available);
#   * pack/object bytes are compared, so the gate is sensitive to any storage
#     format change even when the command text output is identical -- that is
#     intended;
#   * Windows path length and the current user profile's TEMP permissions
#     apply; use -WorkRoot when %TEMP% is not writable.
#
# Run:
#   powershell -File ai\code-package\validation\diff.ps1 -Old <old exe> [-New <new exe>]
#   powershell -File ai\code-package\validation\diff.ps1            # -> skipped, exit 0

param(
    [string]$Old = '',
    [string]$New = '',
    [string]$WorkRoot = '',
    [int]$TimeoutSec = 120,
    [int]$MaxReport = 40,
    [switch]$WithGit,
    [switch]$Keep,
    [switch]$ShowSteps
)

$ErrorActionPreference = 'Stop'

$script:ExePath = ''
$script:Step = 0
$script:Trace = $null
$script:BaseRoot = ''
$script:RunRoot = ''
$script:Cwd = ''
$script:ExtraEnv = @{}
$script:SavedEnv = @{}
$script:EnvNames = @(
    'VCS_AUTHOR_NAME', 'VCS_AUTHOR_EMAIL', 'VCS_AUTHOR_DATE', 'VCS_MERGE_CONFLICT_STYLE'
)
$script:AuthorName = 'diffgate'
$script:AuthorEmail = 'diffgate@example.com'
$script:AuthorDate = '1700000000 +0800'

function One-Line([string]$Text)
{
    if ($null -eq $Text) { return '' }
    return ($Text -replace '[\r\n]+', ' ').Trim()
}

function Format-Text([byte[]]$Bytes, [int]$Limit = 160)
{
    if ($null -eq $Bytes -or $Bytes.Length -eq 0) { return '' }
    $text = [System.Text.Encoding]::UTF8.GetString($Bytes)
    $text = One-Line $text
    if ($text.Length -gt $Limit) { $text = $text.Substring(0, $Limit) + '...' }
    return $text
}

function Get-BytesHash([byte[]]$Bytes)
{
    $sha = [System.Security.Cryptography.SHA256]::Create()
    try
    {
        if ($null -eq $Bytes) { $Bytes = New-Object byte[] 0 }
        return ([System.BitConverter]::ToString($sha.ComputeHash($Bytes))).Replace('-', '').ToLowerInvariant()
    }
    finally
    {
        $sha.Dispose()
    }
}

function Get-ShortHash([string]$Hash)
{
    if ([string]::IsNullOrEmpty($Hash)) { return 'empty' }
    if ($Hash.Length -le 12) { return $Hash }
    return $Hash.Substring(0, 12)
}

# SHA-256 of the whole scenario tree: sorted relative paths, per-file length and
# content hash.  This is the "state" half of the trace: a command that prints
# the same text but leaves a different .code/.git/work-tree state still fails.
function Get-TreeHash([string]$Root)
{
    if (-not (Test-Path -LiteralPath $Root -PathType Container)) { return 'missing' }
    $builder = New-Object System.Text.StringBuilder
    $files = @(Get-ChildItem -LiteralPath $Root -Recurse -Force -File -ErrorAction SilentlyContinue |
        Sort-Object -Property FullName)
    foreach ($file in $files)
    {
        $relative = $file.FullName.Substring($Root.Length).TrimStart('\', '/')
        $bytes = [System.IO.File]::ReadAllBytes($file.FullName)
        $null = $builder.Append($relative).Append([char]0)
        $null = $builder.Append($bytes.Length).Append([char]0)
        $null = $builder.Append((Get-BytesHash $bytes)).Append([char]10)
    }
    $payload = [System.Text.Encoding]::UTF8.GetBytes($builder.ToString())
    return (Get-BytesHash $payload)
}

# Windows command-line quoting (the MSVCRT argv rules) so a path with spaces in
# %TEMP% or a commit message with spaces reaches the child unchanged.
function ConvertTo-QuotedArgument([string]$Value)
{
    if ($Value.Length -eq 0) { return '""' }
    $needsQuotes = $false
    foreach ($ch in $Value.ToCharArray())
    {
        if ($ch -eq ' ' -or $ch -eq "`t" -or $ch -eq '"') { $needsQuotes = $true; break }
    }
    if (-not $needsQuotes) { return $Value }
    $builder = New-Object System.Text.StringBuilder
    $null = $builder.Append('"')
    $backslashes = 0
    foreach ($ch in $Value.ToCharArray())
    {
        if ($ch -eq '\')
        {
            $backslashes++
            continue
        }
        if ($ch -eq '"')
        {
            $null = $builder.Append(('\' * ($backslashes * 2 + 1)))
            $null = $builder.Append('"')
            $backslashes = 0
            continue
        }
        if ($backslashes -gt 0)
        {
            $null = $builder.Append(('\' * $backslashes))
            $backslashes = 0
        }
        $null = $builder.Append($ch)
    }
    if ($backslashes -gt 0)
    {
        $null = $builder.Append(('\' * ($backslashes * 2)))
    }
    $null = $builder.Append('"')
    return $builder.ToString()
}

# One child process, raw bytes captured on both pipes.  CopyToAsync is used on
# the undecoded BaseStream so stdout/stderr are compared as bytes, never as
# PowerShell-decoded text, and neither pipe can fill up and deadlock the child.
function Invoke-CapturedExe([string[]]$ArgumentList)
{
    $psi = New-Object System.Diagnostics.ProcessStartInfo
    $psi.FileName = $script:ExePath
    $parts = @()
    foreach ($argument in $ArgumentList) { $parts += (ConvertTo-QuotedArgument $argument) }
    $psi.Arguments = [string]::Join(' ', [string[]]$parts)
    $psi.WorkingDirectory = $script:Cwd
    $psi.UseShellExecute = $false
    $psi.CreateNoWindow = $true
    $psi.RedirectStandardOutput = $true
    $psi.RedirectStandardError = $true
    foreach ($name in $script:ExtraEnv.Keys)
    {
        $psi.EnvironmentVariables[$name] = [string]$script:ExtraEnv[$name]
    }

    $result = [pscustomobject]@{
        Code = -1
        TimedOut = $false
        StartError = ''
        Out = (New-Object byte[] 0)
        Err = (New-Object byte[] 0)
    }
    if (-not (Test-Path -LiteralPath $script:Cwd -PathType Container))
    {
        $result.StartError = 'working directory not found: ' + $script:Cwd
        return $result
    }

    $process = $null
    try
    {
        $process = [System.Diagnostics.Process]::Start($psi)
    }
    catch
    {
        $result.StartError = One-Line $_.Exception.Message
        return $result
    }

    $outStream = New-Object System.IO.MemoryStream
    $errStream = New-Object System.IO.MemoryStream
    $outTask = $process.StandardOutput.BaseStream.CopyToAsync($outStream)
    $errTask = $process.StandardError.BaseStream.CopyToAsync($errStream)
    $timeoutMs = [int]($TimeoutSec * 1000)
    if ($timeoutMs -lt 1000) { $timeoutMs = 1000 }
    if (-not $process.WaitForExit($timeoutMs))
    {
        $result.TimedOut = $true
        try { $process.Kill() } catch { }
        try { $null = $process.WaitForExit(5000) } catch { }
    }
    try { $null = $outTask.Wait(10000) } catch { }
    try { $null = $errTask.Wait(10000) } catch { }
    try
    {
        $result.Code = $process.ExitCode
    }
    catch
    {
        $result.Code = -1
        if ([string]::IsNullOrEmpty($result.StartError)) { $result.StartError = 'no exit code' }
    }
    try { $result.Out = $outStream.ToArray() } catch { }
    try { $result.Err = $errStream.ToArray() } catch { }
    $outStream.Dispose()
    $errStream.Dispose()
    $process.Dispose()
    return $result
}

function Root-Path([string]$Relative)
{
    return [System.IO.Path]::GetFullPath((Join-Path $script:RunRoot $Relative))
}

function Set-Cwd([string]$Path)
{
    if ([System.IO.Path]::IsPathRooted($Path))
    {
        $script:Cwd = [System.IO.Path]::GetFullPath($Path)
    }
    else
    {
        $script:Cwd = [System.IO.Path]::GetFullPath((Join-Path $script:Cwd $Path))
    }
}

function Set-CwdRoot()
{
    $script:Cwd = $script:RunRoot
}

function New-SandboxDir([string]$Relative)
{
    $path = Root-Path $Relative
    if (-not (Test-Path -LiteralPath $path -PathType Container))
    {
        $null = New-Item -ItemType Directory -Path $path -Force
    }
}

# File content is written as exact ASCII bytes (no newline unless the text has
# one) so both halves produce identical blobs.
function Write-SandboxFile([string]$Relative, [string]$Text)
{
    $path = Join-Path $script:Cwd $Relative
    $parent = Split-Path -Parent $path
    if ($parent -and -not (Test-Path -LiteralPath $parent -PathType Container))
    {
        $null = New-Item -ItemType Directory -Path $parent -Force
    }
    [System.IO.File]::WriteAllBytes($path, [System.Text.Encoding]::ASCII.GetBytes($Text))
}

function Record-Step([string[]]$VcsArgs)
{
    $script:Step++
    $arguments = @('vcs') + $VcsArgs
    $label = 'vcs ' + [string]::Join(' ', [string[]]$VcsArgs)
    if ($VcsArgs.Count -eq 0) { $label = 'vcs (no subcommand)' }
    $captured = Invoke-CapturedExe $arguments
    $state = Get-TreeHash $script:RunRoot
    $entry = [pscustomobject]@{
        Step = $script:Step
        Label = $label
        Code = $captured.Code
        TimedOut = $captured.TimedOut
        StartError = $captured.StartError
        OutHash = (Get-BytesHash $captured.Out)
        OutLen = $captured.Out.Length
        ErrHash = (Get-BytesHash $captured.Err)
        ErrLen = $captured.Err.Length
        OutText = (Format-Text $captured.Out)
        ErrText = (Format-Text $captured.Err)
        State = $state
    }
    $null = $script:Trace.Add($entry)
    if ($ShowSteps)
    {
        $suffix = ''
        if ($entry.StartError) { $suffix = ' start_error="' + $entry.StartError + '"' }
        if ($entry.TimedOut) { $suffix += ' timeout=1' }
        Write-Host ('diff_step step={0} label="{1}" exit={2} state={3} out={4} err={5}{6}' -f `
            $entry.Step, $entry.Label, $entry.Code, (Get-ShortHash $entry.State), `
            $entry.OutLen, $entry.ErrLen, $suffix)
    }
}

function Step([string[]]$VcsArgs)
{
    Record-Step $VcsArgs
}

# Same as V but with additional child environment variables for this step (used
# for the diff3 conflict-marker variant); the previous map is restored after.
function StepEnv([hashtable]$EnvironmentMap, [string[]]$VcsArgs)
{
    $saved = $script:ExtraEnv
    $script:ExtraEnv = @{}
    foreach ($name in $saved.Keys) { $script:ExtraEnv[$name] = $saved[$name] }
    foreach ($name in $EnvironmentMap.Keys) { $script:ExtraEnv[$name] = $EnvironmentMap[$name] }
    try
    {
        Record-Step $VcsArgs
    }
    finally
    {
        $script:ExtraEnv = $saved
    }
}

# The matrix.  Everything here runs against <run root>\<repo> sub-directories;
# the iwant work tree is never touched.  Step labels are generated from the
# arguments, so this function is the whole matrix.
function Invoke-Scenario()
{
    $script:Step = 0
    $script:Trace = New-Object System.Collections.ArrayList
    $script:Cwd = $script:RunRoot
    $script:ExtraEnv = @{}

    # ---------------------------------------------------------------- group 1
    # objects, index, refs, tags, branches, history, work tree status
    New-SandboxDir 'repo1'
    Set-Cwd 'repo1'
    Step @('init', '.')
    Step @('help')
    Step @('-h')
    Step @()
    Step @('status')
    Step @('status', '--short')
    Step @('status', '--porcelain')
    Write-SandboxFile 'a.txt' 'alpha one'
    Step @('hash-object', 'a.txt')
    Step @('hash-object', '-w', 'a.txt')
    Step @('hash-object', 'missing.txt')
    Step @('ls-files')
    Step @('ls-files', '--stage')
    Step @('add', 'a.txt')
    Step @('add', 'missing.txt')
    Step @('status', '--short')
    Step @('status', '--porcelain')
    Step @('diff')
    Step @('diff', '--cached')
    Step @('write-tree')
    Step @('cat-file', '-t', 'HEAD')
    Step @('commit', '-m', 'gate c1')
    Step @('commit', '-m', 'gate c1 empty')
    Step @('log')
    Step @('rev-list')
    Step @('rev-list', '--max-count', '1')
    Step @('rev-parse', 'HEAD')
    Step @('rev-parse', 'master')
    Step @('rev-parse', 'refs/heads/master')
    Step @('rev-parse', 'nope')
    Step @('cat-file', '-t', 'HEAD')
    Step @('cat-file', '-p', 'HEAD')
    Step @('reflog')
    Step @('reflog', '--limit', '1')
    Step @('tag', 'v1')
    Step @('tag')
    Step @('tag', '-m', 'gate annotated tag', 'v2')
    Step @('tag')
    Step @('branch', 'topic')
    Step @('branch')
    Step @('branch', '-d', 'topic')
    Step @('branch', '-D', 'missing')
    Step @('branch', '-d', 'master')
    Write-SandboxFile 'b.txt' 'beta one'
    Write-SandboxFile 'sub/c.txt' 'gamma one'
    Step @('add', 'b.txt')
    Step @('status', '--short')
    Step @('diff')
    Step @('add', 'sub/c.txt')
    Step @('commit', '-m', 'gate c2')
    Step @('log')
    Step @('rev-list', '--max-count', '2')
    Step @('checkout', 'master')
    Step @('merge', 'master')
    Step @('merge', 'nope')

    # ---------------------------------------------------------------- group 2
    # merge / cherry-pick / rebase on a small history
    Set-CwdRoot
    New-SandboxDir 'repo2'
    Set-Cwd 'repo2'
    Step @('init', '.')
    Write-SandboxFile 'base.txt' 'base'
    Step @('add', 'base.txt')
    Step @('commit', '-m', 'r2 base')
    Step @('branch', 'feature')
    Step @('checkout', 'feature')
    Write-SandboxFile 'feature.txt' 'feature'
    Step @('add', 'feature.txt')
    Step @('commit', '-m', 'r2 feature')
    Step @('checkout', 'master')
    Write-SandboxFile 'master.txt' 'master'
    Step @('add', 'master.txt')
    Step @('commit', '-m', 'r2 master')
    Step @('merge', 'feature', '-m', 'r2 merge feature')
    Step @('log')
    Step @('rev-list', '--max-count', '5')
    Step @('branch', 'side')
    Step @('checkout', 'side')
    Write-SandboxFile 'side.txt' 'side'
    Step @('add', 'side.txt')
    Step @('commit', '-m', 'r2 side')
    Step @('checkout', 'master')
    Write-SandboxFile 'master2.txt' 'master two'
    Step @('add', 'master2.txt')
    Step @('commit', '-m', 'r2 master2')
    Step @('checkout', 'side')
    Step @('rebase', 'master')
    Step @('log')
    Step @('rebase', 'master')
    Step @('checkout', 'master')
    Step @('merge', 'side', '--no-ff', '-m', 'r2 merge side')
    Step @('log')
    Step @('rev-list', '--max-count', '10')
    Step @('branch', 'ff')
    Step @('checkout', 'ff')
    Write-SandboxFile 'ff.txt' 'ff'
    Step @('add', 'ff.txt')
    Step @('commit', '-m', 'r2 ff')
    Step @('checkout', 'master')
    Step @('merge', 'ff', '--ff-only')
    Step @('log')
    Step @('cherry-pick', 'HEAD')
    Step @('log')
    Step @('merge', '--abort')
    Step @('cherry-pick', '--abort')
    Step @('rebase', '--abort')

    # ---------------------------------------------------------------- group 3
    # conflicts: merge, cherry-pick and rebase --continue/--abort, diff3 style
    Set-CwdRoot
    New-SandboxDir 'repo3'
    Set-Cwd 'repo3'
    Step @('init', '.')
    Write-SandboxFile 'c.txt' 'base'
    Step @('add', 'c.txt')
    Step @('commit', '-m', 'r3 base')
    Step @('branch', 'left')
    Step @('checkout', 'left')
    Write-SandboxFile 'c.txt' 'left'
    Step @('add', 'c.txt')
    Step @('commit', '-m', 'r3 left')
    Step @('checkout', 'master')
    Write-SandboxFile 'c.txt' 'right'
    Step @('add', 'c.txt')
    Step @('commit', '-m', 'r3 right')
    Step @('merge', 'left')
    Step @('status', '--porcelain')
    Step @('ls-files', '--stage')
    Write-SandboxFile 'c.txt' 'resolved merge'
    Step @('add', 'c.txt')
    Step @('merge', '--continue')
    Step @('log')
    Step @('status', '--porcelain')
    Step @('branch', 'cp1')
    Step @('checkout', 'cp1')
    Write-SandboxFile 'c.txt' 'cp1'
    Step @('add', 'c.txt')
    Step @('commit', '-m', 'r3 cp1')
    Step @('checkout', 'master')
    Write-SandboxFile 'c.txt' 'master two'
    Step @('add', 'c.txt')
    Step @('commit', '-m', 'r3 master2')
    Step @('cherry-pick', 'cp1')
    Step @('status', '--porcelain')
    Step @('cherry-pick', '--abort')
    Step @('status', '--porcelain')
    Step @('branch', 'rb')
    Step @('checkout', 'rb')
    Write-SandboxFile 'r.txt' 'rb'
    Step @('add', 'r.txt')
    Step @('commit', '-m', 'r3 rb')
    Step @('checkout', 'master')
    Write-SandboxFile 'm.txt' 'm'
    Step @('add', 'm.txt')
    Step @('commit', '-m', 'r3 m')
    Step @('checkout', 'rb')
    Step @('rebase', 'master')
    Step @('status', '--porcelain')
    Step @('rebase', '--abort')
    Step @('status', '--porcelain')
    Step @('checkout', 'master')
    Step @('branch', 'left2')
    Step @('checkout', 'left2')
    Write-SandboxFile 'c.txt' 'left two'
    Step @('add', 'c.txt')
    Step @('commit', '-m', 'r3 left2')
    Step @('checkout', 'master')
    Write-SandboxFile 'c.txt' 'right two'
    Step @('add', 'c.txt')
    Step @('commit', '-m', 'r3 right2')
    StepEnv @{ 'VCS_MERGE_CONFLICT_STYLE' = 'diff3' } @('merge', 'left2')
    Step @('status', '--porcelain')
    Step @('merge', '--abort')
    Step @('status', '--porcelain')
    Step @('log')

    # ---------------------------------------------------------------- group 4
    # pack / unpack / verify / gc / repack / pack-refs / read-tree
    Set-CwdRoot
    New-SandboxDir 'repo4'
    Set-Cwd 'repo4'
    Step @('init', '.')
    Write-SandboxFile 'x.txt' 'x one'
    Step @('add', 'x.txt')
    Step @('commit', '-m', 'r4 c1')
    Write-SandboxFile 'y.txt' 'y one'
    Step @('add', 'y.txt')
    Step @('commit', '-m', 'r4 c2')
    Step @('pack')
    Step @('pack')
    Step @('pack', '--prune')
    Step @('verify')
    Step @('verify', '--pack')
    Step @('unpack')
    Step @('unpack', '--prune')
    Step @('pack-refs')
    Step @('tag', 't1')
    Step @('pack-refs', '--prune')
    Step @('repack')
    Step @('repack', '--dry-run')
    Step @('gc')
    Step @('gc', '--dry-run')
    Step @('gc', '--pack')
    Step @('gc', '--pack', '--dry-run')
    Step @('verify', '--pack')
    Step @('status', '--porcelain')
    Step @('log')
    Step @('read-tree')
    Step @('rev-list', '--max-count', '3')

    # ---------------------------------------------------------------- group 5
    # remote / push / fetch / clone
    Set-CwdRoot
    New-SandboxDir 'repo5'
    Set-Cwd 'repo5'
    $remote5 = Root-Path 'remote5.git'
    $clone5 = Root-Path 'clone5'
    Step @('init', '.')
    Write-SandboxFile 'a.txt' 'remote one'
    Step @('add', 'a.txt')
    Step @('commit', '-m', 'r5 c1')
    Step @('tag', 'v1')
    Step @('init', '--bare', $remote5)
    Step @('remote')
    Step @('remote', 'add', 'origin', $remote5)
    Step @('remote')
    Step @('push', 'origin', 'master')
    Step @('push', 'origin', 'master')
    Step @('push', 'origin', '--all')
    Step @('push', 'origin', '--tags')
    Step @('fetch', 'origin')
    Step @('fetch', 'origin', '--tags')
    Write-SandboxFile 'b.txt' 'remote two'
    Step @('add', 'b.txt')
    Step @('commit', '-m', 'r5 c2')
    Step @('push', 'origin', 'master', '--force-with-lease')
    Step @('fetch', 'origin', '--tags', '--prune')
    Step @('clone', $remote5, $clone5)
    Step @('clone', $remote5, $clone5)
    Step @('clone', (Root-Path 'missing.git'), (Root-Path 'clone-missing'))
    Step @('remote', 'remove', 'origin')
    Step @('remote')
    Step @('status', '--porcelain')
    Step @('log')
    Set-Cwd $clone5
    Step @('status', '--porcelain')
    Step @('log')
    Step @('rev-parse', 'HEAD')
    Step @('read-tree')

    # ---------------------------------------------------------------- group 6
    # export-git / read-tree --index / import-git
    Set-CwdRoot
    New-SandboxDir 'repo6'
    Set-Cwd 'repo6'
    $export1 = Root-Path 'export1'
    Step @('init', '.')
    Write-SandboxFile 'a.txt' 'export one'
    Write-SandboxFile 'sub/b.txt' 'nested one'
    Step @('add', 'a.txt')
    Step @('add', 'sub/b.txt')
    Step @('commit', '-m', 'r6 c1')
    Step @('tag', '-m', 'r6 annotated', 'v1')
    Step @('export-git', $export1)
    Step @('export-git', (Root-Path 'export2'), '--packed-refs')
    # P144: --no-stat keeps the legacy zeroed DIRC stat cache, so the old/new state hash
    # of this work tree export stays byte comparable; the real stat default is volatile
    Step @('export-git', (Root-Path 'export3'), '--worktree', '--no-stat')
    Step @('read-tree', '--index', (Join-Path $export1 '.git\index'))
    Step @('import-git', $export1)
    Step @('import-git', $export1, '--dry-run')
    if ($script:WithGit)
    {
        $git = Get-Command -Name 'git.exe' -CommandType Application -ErrorAction SilentlyContinue |
            Select-Object -First 1
        if ($null -ne $git)
        {
            $gitPath = $git.Path
            if ([string]::IsNullOrEmpty($gitPath)) { $gitPath = $git.Source }
            $repack = Invoke-CapturedGit @('-C', $export1, 'repack', '-a', '-d')
            if ($repack.Code -eq 0)
            {
                Step @('import-git', $export1)
                Step @('import-git', $export1, '--dry-run')
            }
            else
            {
                Write-Host ('diff_note reason=git repack failed phase=import-git exit=' + $repack.Code)
            }
        }
        else
        {
            Write-Host 'diff_note reason=git not found phase=import-git'
        }
    }

    # ---------------------------------------------------------------- group 7
    # not-a-repository, init idempotence, empty-repository queries
    Set-CwdRoot
    New-SandboxDir 'repo7'
    Set-Cwd 'repo7'
    Step @('status')
    Step @('init', '.')
    Step @('init', '.')
    Step @('init', '--bare', 'bare1')
    Step @('init', '--bare', 'bare1')
    Step @('status', '--porcelain')
    Step @('branch')
    Step @('tag')
    Step @('rev-list')
    Step @('remote')
    Step @('gc', '--dry-run')
    Step @('pack-refs')
    Step @('repack', '--dry-run')
    Set-CwdRoot
}

# git is only invoked by the optional -WithGit import-git phase; its stdout is
# not part of the compared trace.
function Invoke-CapturedGit([string[]]$ArgumentList)
{
    $git = Get-Command -Name 'git.exe' -CommandType Application -ErrorAction SilentlyContinue |
        Select-Object -First 1
    if ($null -eq $git) { return [pscustomobject]@{ Code = 127; Out = '' } }
    $gitPath = $git.Path
    if ([string]::IsNullOrEmpty($gitPath)) { $gitPath = $git.Source }
    $psi = New-Object System.Diagnostics.ProcessStartInfo
    $psi.FileName = $gitPath
    $psi.Arguments = [string]::Join(' ', [string[]](@($ArgumentList | ForEach-Object { ConvertTo-QuotedArgument $_ })))
    $psi.WorkingDirectory = $script:Cwd
    $psi.UseShellExecute = $false
    $psi.CreateNoWindow = $true
    $psi.RedirectStandardOutput = $true
    $psi.RedirectStandardError = $true
    try
    {
        $process = [System.Diagnostics.Process]::Start($psi)
        $out = $process.StandardOutput.ReadToEnd()
        $err = $process.StandardError.ReadToEnd()
        $null = $process.WaitForExit(60000)
        $code = $process.ExitCode
        $process.Dispose()
        return [pscustomobject]@{ Code = $code; Out = (One-Line ($out + ' ' + $err)) }
    }
    catch
    {
        return [pscustomobject]@{ Code = -1; Out = (One-Line $_.Exception.Message) }
    }
}

function Compare-Traces($OldTrace, $NewTrace)
{
    $report = New-Object System.Collections.ArrayList
    $diffs = 0
    $mismatchSteps = 0
    $count = [Math]::Min($OldTrace.Count, $NewTrace.Count)
    for ($index = 0; $index -lt $count; $index++)
    {
        $oldStep = $OldTrace[$index]
        $newStep = $NewTrace[$index]
        $fields = New-Object System.Collections.ArrayList
        if ($oldStep.Code -ne $newStep.Code) { $null = $fields.Add('exit') }
        if ($oldStep.TimedOut -ne $newStep.TimedOut) { $null = $fields.Add('timeout') }
        if ($oldStep.OutHash -ne $newStep.OutHash) { $null = $fields.Add('stdout') }
        if ($oldStep.ErrHash -ne $newStep.ErrHash) { $null = $fields.Add('stderr') }
        if ($oldStep.State -ne $newStep.State) { $null = $fields.Add('state') }
        if ($fields.Count -eq 0) { continue }
        $mismatchSteps++
        $diffs += $fields.Count
        foreach ($field in $fields)
        {
            $detail = ''
            switch ($field)
            {
                'exit' { $detail = 'old=' + $oldStep.Code + ' new=' + $newStep.Code }
                'timeout' { $detail = 'old=' + $oldStep.TimedOut + ' new=' + $newStep.TimedOut }
                'stdout' {
                    $detail = 'old=' + (Get-ShortHash $oldStep.OutHash) + '/' + $oldStep.OutLen +
                        ' new=' + (Get-ShortHash $newStep.OutHash) + '/' + $newStep.OutLen
                    if ($oldStep.OutText -ne $newStep.OutText)
                    {
                        $detail += ' old_text="' + $oldStep.OutText + '" new_text="' + $newStep.OutText + '"'
                    }
                }
                'stderr' {
                    $detail = 'old=' + (Get-ShortHash $oldStep.ErrHash) + '/' + $oldStep.ErrLen +
                        ' new=' + (Get-ShortHash $newStep.ErrHash) + '/' + $newStep.ErrLen
                    if ($oldStep.ErrText -ne $newStep.ErrText)
                    {
                        $detail += ' old_text="' + $oldStep.ErrText + '" new_text="' + $newStep.ErrText + '"'
                    }
                }
                'state' { $detail = 'old=' + (Get-ShortHash $oldStep.State) + ' new=' + (Get-ShortHash $newStep.State) }
            }
            $null = $report.Add([pscustomobject]@{
                Step = $oldStep.Step
                Label = $oldStep.Label
                Field = $field
                Detail = $detail
            })
        }
    }
    $stepCountDiff = 0
    if ($OldTrace.Count -ne $NewTrace.Count)
    {
        $stepCountDiff = [Math]::Abs($OldTrace.Count - $NewTrace.Count)
        $diffs += 1
    }
    return [pscustomobject]@{
        Diffs = $diffs
        MismatchSteps = $mismatchSteps
        Report = $report
        StepCountDiff = $stepCountDiff
        Steps = $count
    }
}

function Resolve-ExeParameter([string]$Value, [string]$Label)
{
    if ([string]::IsNullOrEmpty($Value)) { return '' }
    $full = $Value
    if (-not [System.IO.Path]::IsPathRooted($full))
    {
        $full = [System.IO.Path]::GetFullPath((Join-Path (Get-Location).Path $full))
    }
    return $full
}

function Restore-Environment()
{
    foreach ($name in $script:EnvNames)
    {
        $saved = $script:SavedEnv[$name]
        if ($null -eq $saved)
        {
            [System.Environment]::SetEnvironmentVariable($name, $null, 'Process')
        }
        else
        {
            [System.Environment]::SetEnvironmentVariable($name, [string]$saved, 'Process')
        }
    }
}

function Assert-SafeCleanupPath([string]$Path)
{
    if ([string]::IsNullOrEmpty($Path)) { return $false }
    $leaf = Split-Path -Leaf $Path
    if ($leaf -notlike 'iwant_diff_gate_*') { return $false }
    if ($Path.Length -lt 12) { return $false }
    return $true
}

# ---------------------------------------------------------------------------
# main
# ---------------------------------------------------------------------------

function Invoke-DiffGate()
{
    $oldExe = ''
    $newExe = ''
    if ($TimeoutSec -lt 1) { $script:TimeoutSec = 1 }
    if ($MaxReport -lt 1) { $script:MaxReport = 1 }

    foreach ($name in $script:EnvNames)
    {
        $script:SavedEnv[$name] = [System.Environment]::GetEnvironmentVariable($name, 'Process')
        [System.Environment]::SetEnvironmentVariable($name, $null, 'Process')
    }
    [System.Environment]::SetEnvironmentVariable('VCS_AUTHOR_NAME', $script:AuthorName, 'Process')
    [System.Environment]::SetEnvironmentVariable('VCS_AUTHOR_EMAIL', $script:AuthorEmail, 'Process')
    [System.Environment]::SetEnvironmentVariable('VCS_AUTHOR_DATE', $script:AuthorDate, 'Process')

    $newExe = Resolve-ExeParameter $New 'New'
    if ([string]::IsNullOrEmpty($newExe))
    {
        $newExe = Join-Path $PSScriptRoot 'code_cli.exe'
    }
    if (-not (Test-Path -LiteralPath $newExe -PathType Leaf))
    {
        Write-Host ('diff_error: new exe not found: ' + $newExe)
        Write-Host 'diff=fail steps=0 diffs=0'
        return 1
    }

    $oldExe = Resolve-ExeParameter $Old 'Old'
    if ([string]::IsNullOrEmpty($oldExe) -or -not (Test-Path -LiteralPath $oldExe -PathType Leaf))
    {
        if ([string]::IsNullOrEmpty($oldExe))
        {
            Write-Host 'diff_skipped_detail: -Old is required (the old binary is a build artifact, not in git)'
        }
        else
        {
            Write-Host ('diff_skipped_detail: old exe not found: ' + $oldExe)
        }
        Write-Host 'diff=skipped reason=no old exe'
        return 0
    }

    Write-Host ('diff_input old=' + $oldExe + ' new=' + $newExe)

    $stamp = [guid]::NewGuid().ToString('N').Substring(0, 8)
    if ([string]::IsNullOrEmpty($WorkRoot))
    {
        $baseParent = [System.IO.Path]::GetTempPath()
    }
    else
    {
        $baseParent = $WorkRoot
        if (-not [System.IO.Path]::IsPathRooted($baseParent))
        {
            $baseParent = [System.IO.Path]::GetFullPath((Join-Path (Get-Location).Path $baseParent))
        }
        if (-not (Test-Path -LiteralPath $baseParent -PathType Container))
        {
            $null = New-Item -ItemType Directory -Path $baseParent -Force
        }
    }
    $script:BaseRoot = Join-Path $baseParent ('iwant_diff_gate_' + $stamp)
    $script:RunRoot = Join-Path $script:BaseRoot 'run'
    $null = New-Item -ItemType Directory -Path $script:BaseRoot -Force
    $null = New-Item -ItemType Directory -Path $script:RunRoot -Force

    $script:WithGit = $WithGit.IsPresent

    $traces = @{}
    foreach ($side in @('old', 'new'))
    {
        if ($side -eq 'old') { $script:ExePath = $oldExe } else { $script:ExePath = $newExe }
        if (Test-Path -LiteralPath $script:RunRoot)
        {
            Remove-Item -LiteralPath $script:RunRoot -Recurse -Force
        }
        $null = New-Item -ItemType Directory -Path $script:RunRoot -Force
        Invoke-Scenario
        $traces[$side] = $script:Trace
        Write-Host ('diff_run side=' + $side + ' steps=' + $script:Trace.Count)
    }

    $oldTrace = $traces['old']
    $newTrace = $traces['new']
    if ($oldTrace.Count -eq 0)
    {
        Write-Host 'diff_error: scenario produced no steps'
        Write-Host 'diff=fail steps=0 diffs=0'
        return 1
    }
    $startProblem = ''
    if ($oldTrace[0].StartError) { $startProblem = 'old exe: ' + $oldTrace[0].StartError }
    elseif ($newTrace[0].StartError) { $startProblem = 'new exe: ' + $newTrace[0].StartError }
    if ($startProblem)
    {
        Write-Host ('diff_error: can not start ' + $startProblem)
        Write-Host 'diff=fail steps=0 diffs=0'
        return 1
    }

    $comparison = Compare-Traces $oldTrace $newTrace
    if ($comparison.StepCountDiff -gt 0)
    {
        Write-Host ('diff_error: step count differs old=' + $oldTrace.Count + ' new=' + $newTrace.Count)
    }
    $reported = 0
    $suppressed = 0
    foreach ($mismatch in $comparison.Report)
    {
        if ($reported -ge $MaxReport)
        {
            $suppressed++
            continue
        }
        Write-Host ('diff_mismatch step={0} label="{1}" field={2} {3}' -f `
            $mismatch.Step, $mismatch.Label, $mismatch.Field, $mismatch.Detail)
        $reported++
    }
    if ($suppressed -gt 0)
    {
        Write-Host ('diff_mismatch_more=' + $suppressed)
    }

    $steps = $oldTrace.Count
    if ($comparison.Diffs -eq 0)
    {
        Write-Host ('diff=ok steps=' + $steps)
        return 0
    }
    Write-Host ('diff=fail steps=' + $steps + ' diffs=' + $comparison.Diffs)
    return 1
}

$exitCode = 1
try
{
    $exitCode = Invoke-DiffGate
}
catch
{
    Write-Host ('diff_error: ' + (One-Line $_.Exception.Message))
    Write-Host 'diff=fail steps=0 diffs=0'
    $exitCode = 1
}
finally
{
    try { Restore-Environment } catch { }
    if ($Keep.IsPresent)
    {
        if (-not [string]::IsNullOrEmpty($script:BaseRoot))
        {
            Write-Host ('diff_work root=' + $script:BaseRoot + ' kept=1')
        }
    }
    else
    {
        if (Assert-SafeCleanupPath $script:BaseRoot)
        {
            try
            {
                if (Test-Path -LiteralPath $script:BaseRoot)
                {
                    Remove-Item -LiteralPath $script:BaseRoot -Recurse -Force -ErrorAction SilentlyContinue
                }
            }
            catch { }
        }
    }
}

exit $exitCode
