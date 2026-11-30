# vcs_oracle.ps1 -- P107 git oracle for Ccode_vcs object identity (PowerShell 5.1, UTF-8/ASCII body).
#
# Verifies that the objects written by `code_cli.exe vcs` for the P107 chain
# (init -> add a.txt -> write sub/b.txt -> add -> commit) produce exactly the
# same object ids as real git in a SHA-256 repository:
#
#   ours   : <repo>/.code/objects/<aa>/<rest> holding "<type> <size>\0<payload>"
#            hashed with SHA-256 (code_vcs R1 storage envelope)
#   oracle : git init --object-format=sha256 (git >= 2.29, local git 2.45.2)
#            git hash-object -w -t <type> --stdin < ours-payload
#
# Output contract (P107):
#   success : vcs_oracle=ok objects=N blob=ok tree=ok commit=ok
#   skip    : vcs_oracle=skipped reason=git not found          (exit 0)
#             vcs_oracle=skipped reason=git lacks sha256       (exit 0)
#             vcs_oracle=skipped reason=code_vcs lacks subcommand <name> (exit 0)
#   mismatch: vcs_oracle_mismatch type=<t> ours=<x> git=<y>    (exit 1, one line per object)
#   error   : vcs_oracle=error reason=<detail>                 (exit 1)
#
# Beyond the required hash-object round trip the same payloads are re-serialized
# by git itself (git mktree for every tree, git commit-tree for the commit) and
# the resulting ids are compared as well. This catches payload-format bugs that
# a hash-object round trip over our own bytes cannot see: tree mode text
# (40000 vs 040000), base_name_compare entry order, commit header order and
# author/committer ident formatting. On success one informational line
# `vcs_oracle_format mktree_trees=<n> commit_tree=<n>` precedes the final line.
#
# Isolation: work happens under %TEMP%\vcs_oracle_<guid>\{ours,gitrepo,payload};
# the directory tree is removed on every exit path. No file of the iwant
# repository is touched and no git command runs against the iwant repository.
# Env vars used by ours (VCS_AUTHOR_*) and by git (GIT_AUTHOR_*, GIT_COMMITTER_*,
# GIT_CONFIG_GLOBAL, GIT_CONFIG_SYSTEM) are saved and restored.
#
# Not covered (report as such when this script is the evidence):
#   log/rev-list chain, refs/reflog raw layout, index raw bytes (v2), stored-zlib
#   storage, SHA-1 repositories, annotated tag objects, packed objects.
#
# Run: powershell -File ai\code-package\validation\vcs_oracle.ps1

$ErrorActionPreference = 'Continue'

# Fixed identity/time for both sides. VCS_AUTHOR_DATE uses the Ccode_vcs contract
# format "<unix> <tz>"; GIT_*_DATE uses the git "@<unix> <tz>" format.
$script:AuthorName = 'Oracle'
$script:AuthorEmail = 'oracle@example.com'
$script:AuthorUnix = '1700000000'
$script:AuthorTz = '+0800'
$script:CommitMessage = 'first_commit'
$script:LineFeed = [string][char]10

$script:OidPattern = '^[0-9a-f]{64}$'
$script:TreeModeTypes = @{
    '100644' = 'blob'
    '100755' = 'blob'
    '120000' = 'blob'
    '40000'  = 'tree'
    '040000' = 'tree'
    '160000' = 'commit'
}
$script:EnvNames = @(
    'VCS_AUTHOR_NAME', 'VCS_AUTHOR_EMAIL', 'VCS_AUTHOR_DATE',
    'GIT_AUTHOR_NAME', 'GIT_AUTHOR_EMAIL', 'GIT_AUTHOR_DATE',
    'GIT_COMMITTER_NAME', 'GIT_COMMITTER_EMAIL', 'GIT_COMMITTER_DATE',
    'GIT_CONFIG_GLOBAL', 'GIT_CONFIG_SYSTEM'
)
$script:StageRoot = $null
$script:SavedEnv = @{}

# ---------------------------------------------------------------------------
# small file / byte helpers (all output suppressed unless it is the return value)
# ---------------------------------------------------------------------------

function Write-AsciiFile([string]$Path, [string]$Text)
{
    [System.IO.File]::WriteAllBytes($Path, [System.Text.Encoding]::ASCII.GetBytes($Text))
}

function Read-TextFile([string]$Path)
{
    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) { return '' }
    return [System.IO.File]::ReadAllText($Path)
}

function Read-BytesFile([string]$Path)
{
    return [System.IO.File]::ReadAllBytes($Path)
}

function Get-Ascii([byte[]]$Bytes, [int]$Offset, [int]$Count)
{
    return [System.Text.Encoding]::ASCII.GetString($Bytes, $Offset, $Count)
}

function Get-HexString([byte[]]$Bytes, [int]$Offset, [int]$Count)
{
    $sb = New-Object System.Text.StringBuilder
    for ($i = 0; $i -lt $Count; $i++)
    {
        $null = $sb.Append($Bytes[$Offset + $i].ToString('x2'))
    }
    return $sb.ToString()
}

function One-Line([string]$Text)
{
    if ($null -eq $Text) { return '' }
    return ($Text -replace '[\r\n]+', ' ').Trim()
}

# ---------------------------------------------------------------------------
# external process helper: absolute paths, binary-safe stdin/stdout (object
# payloads must never pass through PowerShell text encoding). System.Diagnostics
# .Process is used instead of Start-Process: PS 5.1 Start-Process with
# redirection costs ~1 s per call, .Process is ~60 ms.
# ---------------------------------------------------------------------------

function Protect-Argument([string]$Value)
{
    if ($Value -match '[\s"]')
    {
        return '"' + ($Value -replace '"', '\"') + '"'
    }
    return $Value
}

function Invoke-Exe
{
    param(
        [Parameter(Mandatory = $true)][string]$FilePath,
        [string[]]$ArgList = @(),
        [Parameter(Mandatory = $true)][string]$WorkDir,
        [string]$StdInPath = '',
        [string]$Tag = 'run'
    )

    $psi = New-Object System.Diagnostics.ProcessStartInfo
    $psi.FileName = $FilePath
    $psi.WorkingDirectory = $WorkDir
    $psi.UseShellExecute = $false
    $psi.CreateNoWindow = $true
    $psi.RedirectStandardOutput = $true
    $psi.RedirectStandardError = $true
    if ($ArgList.Count -gt 0)
    {
        $quoted = @()
        foreach ($a in $ArgList) { $quoted += (Protect-Argument $a) }
        $psi.Arguments = [string]::Join(' ', [string[]]$quoted)
    }
    $stdinBytes = $null
    if (-not [string]::IsNullOrEmpty($StdInPath))
    {
        $stdinBytes = [System.IO.File]::ReadAllBytes($StdInPath)
        $psi.RedirectStandardInput = $true
    }

    $p = [System.Diagnostics.Process]::Start($psi)
    if ($null -ne $stdinBytes)
    {
        $p.StandardInput.BaseStream.Write($stdinBytes, 0, $stdinBytes.Length)
        $p.StandardInput.BaseStream.Flush()
        $p.StandardInput.Close()
    }
    $outStream = New-Object System.IO.MemoryStream
    $p.StandardOutput.BaseStream.CopyTo($outStream)
    $outBytes = $outStream.ToArray()
    $errText = $p.StandardError.ReadToEnd()
    $null = $p.WaitForExit()

    return [pscustomobject]@{
        Code     = $p.ExitCode
        OutBytes = $outBytes
        Out      = [System.Text.Encoding]::UTF8.GetString($outBytes)
        Err      = $errText
        Tag      = $Tag
    }
}

function Resolve-GitExe
{
    $cmd = Get-Command -Name 'git.exe' -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($null -ne $cmd)
    {
        $path = $null
        if ($null -ne $cmd.PSObject.Properties['Path']) { $path = $cmd.Path }
        if ([string]::IsNullOrEmpty($path)) { $path = $cmd.Source }
        if (-not [string]::IsNullOrEmpty($path) -and (Test-Path -LiteralPath $path -PathType Leaf))
        {
            return $path
        }
    }
    $fallback = 'C:\Program Files\Git\cmd\git.exe'
    if (Test-Path -LiteralPath $fallback -PathType Leaf) { return $fallback }
    return $null
}

function Get-MissingSubcommand([string]$ErrText, [string]$Name)
{
    if ($ErrText -match ('unknown subcommand:\s*' + [regex]::Escape($Name) + '\b')) { return $true }
    return $false
}

# ---------------------------------------------------------------------------
# git object payload parsers (the payload bytes are exactly what git hashes)
# ---------------------------------------------------------------------------

function Get-CommitTreeOid([byte[]]$Payload)
{
    $n = $Payload.Length
    if ($n -eq 0) { throw 'commit payload is empty' }
    $lf = -1
    for ($i = 0; $i -lt $n; $i++)
    {
        if ($Payload[$i] -eq 0x0A) { $lf = $i; break }
    }
    if ($lf -lt 0) { throw 'commit payload has no first header line' }
    $line = Get-Ascii $Payload 0 $lf
    if ($line -notmatch '^tree ([0-9a-f]{64})$')
    {
        throw ("commit first header line is not 'tree <64 hex>': " + $line)
    }
    return $Matches[1]
}

function Write-CommitMessage([byte[]]$Payload, [string]$Path)
{
    $n = $Payload.Length
    $blank = -1
    for ($i = 0; $i + 1 -lt $n; $i++)
    {
        if ($Payload[$i] -eq 0x0A -and $Payload[$i + 1] -eq 0x0A) { $blank = $i; break }
    }
    if ($blank -lt 0) { throw 'commit payload has no blank line between headers and message' }
    $offset = $blank + 2
    $count = $n - $offset
    $buf = New-Object byte[] $count
    if ($count -gt 0) { [System.Array]::Copy($Payload, $offset, $buf, 0, $count) }
    [System.IO.File]::WriteAllBytes($Path, $buf)
}

function Get-TreeEntries([byte[]]$Payload)
{
    $entries = New-Object System.Collections.ArrayList
    $n = $Payload.Length
    $i = 0
    while ($i -lt $n)
    {
        $modeStart = $i
        while ($i -lt $n -and $Payload[$i] -ne 0x20) { $i++ }
        if ($i -ge $n) { throw ("tree entry at offset {0} has no space after mode" -f $modeStart) }
        $mode = Get-Ascii $Payload $modeStart ($i - $modeStart)
        $i++
        $nameStart = $i
        while ($i -lt $n -and $Payload[$i] -ne 0x00) { $i++ }
        if ($i -ge $n) { throw ("tree entry at offset {0} has no NUL after name" -f $nameStart) }
        $name = Get-Ascii $Payload $nameStart ($i - $nameStart)
        $i++
        if ($i + 32 -gt $n) { throw ("tree entry '{0}' has a truncated oid" -f $name) }
        $oid = Get-HexString $Payload $i 32
        $i += 32
        $null = $entries.Add([pscustomobject]@{ Mode = $mode; Name = $name; Oid = $oid })
    }
    return , $entries
}

function Assert-TreeShape([object]$Entries, [string[]]$Names, [string[]]$Modes, [string]$Label)
{
    if ($Entries.Count -ne $Names.Length)
    {
        throw ("{0} tree has {1} entries, expected {2}" -f $Label, $Entries.Count, $Names.Length)
    }
    for ($k = 0; $k -lt $Names.Length; $k++)
    {
        $e = $Entries[$k]
        if ($e.Name -ne $Names[$k])
        {
            throw ("{0} tree entry {1} is '{2}', expected '{3}'" -f $Label, $k, $e.Name, $Names[$k])
        }
        if ($e.Mode -ne $Modes[$k])
        {
            throw ("{0} tree entry '{1}' mode is '{2}', expected '{3}'" -f $Label, $e.Name, $e.Mode, $Modes[$k])
        }
    }
}

function Build-MktreeInput([object]$Entries)
{
    $sb = New-Object System.Text.StringBuilder
    foreach ($e in $Entries)
    {
        $type = $script:TreeModeTypes[$e.Mode]
        if ([string]::IsNullOrEmpty($type))
        {
            throw ("tree entry '{0}' has unsupported mode '{1}'" -f $e.Name, $e.Mode)
        }
        $null = $sb.Append(($e.Mode + ' ' + $type + ' ' + $e.Oid + [string][char]9 + $e.Name + $script:LineFeed))
    }
    return $sb.ToString()
}

function Get-OidFromOutput([string]$Text, [string]$Label)
{
    $value = $Text.Trim()
    if ($value -notmatch $script:OidPattern)
    {
        throw ("{0} did not print a 64 hex object id: {1}" -f $Label, (One-Line $value))
    }
    return $value
}

# ---------------------------------------------------------------------------
# oracle flow
# ---------------------------------------------------------------------------

function Invoke-VcsOracle
{
    $script:OracleResult = 1

    # ---- probe 1: git.exe (PATH first, then the standard Git for Windows path)
    $git = Resolve-GitExe
    if ($null -eq $git)
    {
        Write-Output 'vcs_oracle=skipped reason=git not found'
        $script:OracleResult = 0
        return
    }

    # ---- isolated stage directory
    $script:StageRoot = Join-Path $env:TEMP ('vcs_oracle_' + [guid]::NewGuid().ToString('N'))
    $ours = Join-Path $script:StageRoot 'ours'
    $gitRepo = Join-Path $script:StageRoot 'gitrepo'
    $payloadDir = Join-Path $script:StageRoot 'payload'
    New-Item -ItemType Directory -Path $script:StageRoot, $ours, $payloadDir -Force | Out-Null

    # ---- fixed identity/time for both engines (no user config leaks in)
    $gitConfig = Join-Path $script:StageRoot 'gitconfig'
    $gitSystemConfig = Join-Path $script:StageRoot 'gitsystemconfig'
    Write-AsciiFile $gitConfig ''
    Write-AsciiFile $gitSystemConfig ''
    [System.Environment]::SetEnvironmentVariable('GIT_CONFIG_GLOBAL', $gitConfig, 'Process')
    [System.Environment]::SetEnvironmentVariable('GIT_CONFIG_SYSTEM', $gitSystemConfig, 'Process')
    [System.Environment]::SetEnvironmentVariable('VCS_AUTHOR_NAME', $script:AuthorName, 'Process')
    [System.Environment]::SetEnvironmentVariable('VCS_AUTHOR_EMAIL', $script:AuthorEmail, 'Process')
    [System.Environment]::SetEnvironmentVariable('VCS_AUTHOR_DATE', ($script:AuthorUnix + ' ' + $script:AuthorTz), 'Process')
    [System.Environment]::SetEnvironmentVariable('GIT_AUTHOR_NAME', $script:AuthorName, 'Process')
    [System.Environment]::SetEnvironmentVariable('GIT_AUTHOR_EMAIL', $script:AuthorEmail, 'Process')
    [System.Environment]::SetEnvironmentVariable('GIT_AUTHOR_DATE', ('@' + $script:AuthorUnix + ' ' + $script:AuthorTz), 'Process')
    [System.Environment]::SetEnvironmentVariable('GIT_COMMITTER_NAME', $script:AuthorName, 'Process')
    [System.Environment]::SetEnvironmentVariable('GIT_COMMITTER_EMAIL', $script:AuthorEmail, 'Process')
    [System.Environment]::SetEnvironmentVariable('GIT_COMMITTER_DATE', ('@' + $script:AuthorUnix + ' ' + $script:AuthorTz), 'Process')

    # ---- probe 2: git version / SHA-256 repository support
    $r = Invoke-Exe -FilePath $git -ArgList @('--version') -WorkDir $script:StageRoot -Tag 'git_version'
    $gitVersion = One-Line $r.Out
    $sha256Ready = $true
    if ($gitVersion -match 'git version (\d+)\.(\d+)')
    {
        $major = [int]$Matches[1]
        $minor = [int]$Matches[2]
        if ($major -lt 2 -or ($major -eq 2 -and $minor -lt 29)) { $sha256Ready = $false }
    }
    if ($sha256Ready)
    {
        $r = Invoke-Exe -FilePath $git -ArgList @('-c', 'init.defaultBranch=main', 'init', '--object-format=sha256', $gitRepo) -WorkDir $script:StageRoot -Tag 'git_init'
        if ($r.Code -ne 0)
        {
            Write-Output 'vcs_oracle=skipped reason=git lacks sha256'
            $script:OracleResult = 0
            return
        }
        $r = Invoke-Exe -FilePath $git -ArgList @('-C', $gitRepo, 'rev-parse', '--show-object-format') -WorkDir $script:StageRoot -Tag 'git_object_format'
        if ($r.Code -ne 0 -or (One-Line $r.Out) -ne 'sha256')
        {
            Write-Output 'vcs_oracle=skipped reason=git lacks sha256'
            $script:OracleResult = 0
            return
        }
    }
    else
    {
        Write-Output 'vcs_oracle=skipped reason=git lacks sha256'
        $script:OracleResult = 0
        return
    }

    # ---- probe 3: code_cli.exe next to this script
    $codeCli = Join-Path $PSScriptRoot 'code_cli.exe'
    if (-not (Test-Path -LiteralPath $codeCli -PathType Leaf))
    {
        Write-Output ('vcs_oracle=error reason=code_cli.exe not found next to script: ' + $codeCli)
        $script:OracleResult = 1
        return
    }

    # ---- ours: Ccode_vcs repository for the P107 object chain
    # --- begin ours setup ---
    Write-AsciiFile (Join-Path $ours 'a.txt') ('hello' + $script:LineFeed)

    $r = Invoke-Exe -FilePath $codeCli -ArgList @('vcs', 'init') -WorkDir $ours -Tag 'ours_init'
    if ($r.Code -ne 0)
    {
        Write-Output ('vcs_oracle=error reason=vcs init failed: ' + (One-Line $r.Err))
        $script:OracleResult = 1
        return
    }

    $r = Invoke-Exe -FilePath $codeCli -ArgList @('vcs', 'add', 'a.txt') -WorkDir $ours -Tag 'ours_add_a'
    if ($r.Code -ne 0)
    {
        if (Get-MissingSubcommand $r.Err 'add')
        {
            Write-Output 'vcs_oracle=skipped reason=code_vcs lacks subcommand add'
            $script:OracleResult = 0
            return
        }
        Write-Output ('vcs_oracle=error reason=vcs add a.txt failed: ' + (One-Line $r.Err))
        $script:OracleResult = 1
        return
    }

    $subDir = Join-Path $ours 'sub'
    New-Item -ItemType Directory -Path $subDir -Force | Out-Null
    Write-AsciiFile (Join-Path $subDir 'b.txt') ('world' + $script:LineFeed)

    $r = Invoke-Exe -FilePath $codeCli -ArgList @('vcs', 'add', 'sub/b.txt') -WorkDir $ours -Tag 'ours_add_b'
    if ($r.Code -ne 0)
    {
        Write-Output ('vcs_oracle=error reason=vcs add sub/b.txt failed: ' + (One-Line $r.Err))
        $script:OracleResult = 1
        return
    }

    $r = Invoke-Exe -FilePath $codeCli -ArgList @('vcs', 'commit', '-m', $script:CommitMessage) -WorkDir $ours -Tag 'ours_commit'
    if ($r.Code -ne 0)
    {
        if (Get-MissingSubcommand $r.Err 'commit')
        {
            Write-Output 'vcs_oracle=skipped reason=code_vcs lacks subcommand commit'
            $script:OracleResult = 0
            return
        }
        Write-Output ('vcs_oracle=error reason=vcs commit failed: ' + (One-Line $r.Err))
        $script:OracleResult = 1
        return
    }
    if ($r.Out -notmatch 'vcs_commit=ok sha=([0-9a-f]{64}) tree=([0-9a-f]{64})')
    {
        Write-Output ('vcs_oracle=error reason=vcs commit output lacks "vcs_commit=ok sha=<oid> tree=<oid>": ' + (One-Line $r.Out))
        $script:OracleResult = 1
        return
    }
    $commitOid = $Matches[1]
    $treeOidOut = $Matches[2]

    $r = Invoke-Exe -FilePath $codeCli -ArgList @('vcs', 'rev-parse', 'HEAD') -WorkDir $ours -Tag 'ours_rev_parse'
    if ($r.Code -ne 0 -or $r.Out -notmatch 'vcs_rev=([0-9a-f]{64})')
    {
        Write-Output ('vcs_oracle=error reason=vcs rev-parse HEAD failed: ' + (One-Line $r.Err) + ' ' + (One-Line $r.Out))
        $script:OracleResult = 1
        return
    }
    $headOid = $Matches[1]
    if ($headOid -ne $commitOid)
    {
        Write-Output ('vcs_oracle=error reason=rev-parse HEAD (' + $headOid + ') differs from commit oid (' + $commitOid + ')')
        $script:OracleResult = 1
        return
    }
    # --- end ours setup ---

    # ---- read the objects back through cat-file -p (payload bytes only)
    $r = Invoke-Exe -FilePath $codeCli -ArgList @('vcs', 'cat-file', '-p', $commitOid) -WorkDir $ours -Tag 'cat_commit'
    if ($r.Code -ne 0)
    {
        Write-Output ('vcs_oracle=error reason=vcs cat-file -p commit failed: ' + (One-Line $r.Err))
        $script:OracleResult = 1
        return
    }
    $commitPayload = $r.OutBytes
    $rootTreeOid = Get-CommitTreeOid $commitPayload
    if ($rootTreeOid -ne $treeOidOut)
    {
        Write-Output ('vcs_oracle=error reason=commit payload tree (' + $rootTreeOid + ') differs from commit output tree (' + $treeOidOut + ')')
        $script:OracleResult = 1
        return
    }
    $commitMsgFile = Join-Path $payloadDir 'commit_message.bin'
    Write-CommitMessage $commitPayload $commitMsgFile

    $r = Invoke-Exe -FilePath $codeCli -ArgList @('vcs', 'cat-file', '-p', $rootTreeOid) -WorkDir $ours -Tag 'cat_tree_root'
    if ($r.Code -ne 0)
    {
        Write-Output ('vcs_oracle=error reason=vcs cat-file -p root tree failed: ' + (One-Line $r.Err))
        $script:OracleResult = 1
        return
    }
    $rootTreePayload = $r.OutBytes
    $rootEntries = Get-TreeEntries $rootTreePayload
    Assert-TreeShape $rootEntries @('a.txt', 'sub') @('100644', '40000') 'root'

    $subTreeOid = $rootEntries[1].Oid
    $blobAOid = $rootEntries[0].Oid
    $r = Invoke-Exe -FilePath $codeCli -ArgList @('vcs', 'cat-file', '-p', $subTreeOid) -WorkDir $ours -Tag 'cat_tree_sub'
    if ($r.Code -ne 0)
    {
        Write-Output ('vcs_oracle=error reason=vcs cat-file -p sub tree failed: ' + (One-Line $r.Err))
        $script:OracleResult = 1
        return
    }
    $subTreePayload = $r.OutBytes
    $subEntries = Get-TreeEntries $subTreePayload
    Assert-TreeShape $subEntries @('b.txt') @('100644') 'sub'
    $blobBOid = $subEntries[0].Oid

    $r = Invoke-Exe -FilePath $codeCli -ArgList @('vcs', 'cat-file', '-p', $blobAOid) -WorkDir $ours -Tag 'cat_blob_a'
    if ($r.Code -ne 0)
    {
        Write-Output ('vcs_oracle=error reason=vcs cat-file -p blob a.txt failed: ' + (One-Line $r.Err))
        $script:OracleResult = 1
        return
    }
    $blobA = $r.OutBytes
    $expectedA = [System.Text.Encoding]::ASCII.GetBytes('hello' + $script:LineFeed)
    if ($blobA.Length -ne $expectedA.Length)
    {
        Write-Output ('vcs_oracle=error reason=blob a.txt payload size ' + $blobA.Length + ' != expected ' + $expectedA.Length)
        $script:OracleResult = 1
        return
    }
    for ($i = 0; $i -lt $expectedA.Length; $i++)
    {
        if ($blobA[$i] -ne $expectedA[$i])
        {
            Write-Output 'vcs_oracle=error reason=blob a.txt payload bytes differ from the file content'
            $script:OracleResult = 1
            return
        }
    }

    $r = Invoke-Exe -FilePath $codeCli -ArgList @('vcs', 'cat-file', '-p', $blobBOid) -WorkDir $ours -Tag 'cat_blob_b'
    if ($r.Code -ne 0)
    {
        Write-Output ('vcs_oracle=error reason=vcs cat-file -p blob sub/b.txt failed: ' + (One-Line $r.Err))
        $script:OracleResult = 1
        return
    }
    $blobB = $r.OutBytes
    $expectedB = [System.Text.Encoding]::ASCII.GetBytes('world' + $script:LineFeed)
    if ($blobB.Length -ne $expectedB.Length)
    {
        Write-Output ('vcs_oracle=error reason=blob sub/b.txt payload size ' + $blobB.Length + ' != expected ' + $expectedB.Length)
        $script:OracleResult = 1
        return
    }
    for ($i = 0; $i -lt $expectedB.Length; $i++)
    {
        if ($blobB[$i] -ne $expectedB[$i])
        {
            Write-Output 'vcs_oracle=error reason=blob sub/b.txt payload bytes differ from the file content'
            $script:OracleResult = 1
            return
        }
    }

    # ---- stage A: required oracle, git hash-object over every ours payload
    $objects = 0
    $mismatches = 0
    $blobOk = $true
    $treeOk = $true
    $commitOk = $true

    # byte-exact payload files are the stdin for git; they come from cat-file -p
    # above, never from a re-serialization done by this script.
    $rootTreePayloadFile = Join-Path $payloadDir 'root.tree.payload'
    $subTreePayloadFile = Join-Path $payloadDir 'sub.tree.payload'
    [System.IO.File]::WriteAllBytes($rootTreePayloadFile, $rootTreePayload)
    [System.IO.File]::WriteAllBytes($subTreePayloadFile, $subTreePayload)
    $commitPayloadFile = Join-Path $payloadDir 'commit.payload'
    [System.IO.File]::WriteAllBytes($commitPayloadFile, $commitPayload)
    $blobAPayloadCopy = Join-Path $payloadDir 'a.blob.payload'
    [System.IO.File]::WriteAllBytes($blobAPayloadCopy, $blobA)
    $blobBPayloadCopy = Join-Path $payloadDir 'b.blob.payload'
    [System.IO.File]::WriteAllBytes($blobBPayloadCopy, $blobB)

    $oursObjects = @(
        [pscustomobject]@{ Type = 'commit'; Oid = $commitOid;   PayloadFile = $commitPayloadFile;  Label = 'commit' },
        [pscustomobject]@{ Type = 'tree';   Oid = $rootTreeOid; PayloadFile = $rootTreePayloadFile; Label = 'root tree' },
        [pscustomobject]@{ Type = 'tree';   Oid = $subTreeOid;  PayloadFile = $subTreePayloadFile; Label = 'sub tree' },
        [pscustomobject]@{ Type = 'blob';   Oid = $blobAOid;    PayloadFile = $blobAPayloadCopy;   Label = 'blob a.txt' },
        [pscustomobject]@{ Type = 'blob';   Oid = $blobBOid;    PayloadFile = $blobBPayloadCopy;   Label = 'blob sub/b.txt' }
    )

    foreach ($obj in $oursObjects)
    {
        $r = Invoke-Exe -FilePath $git -ArgList @('hash-object', '-w', '-t', $obj.Type, '--stdin') -WorkDir $gitRepo -StdInPath $obj.PayloadFile -Tag ('git_hash_' + $obj.Type)
        if ($r.Code -ne 0)
        {
            Write-Output ('vcs_oracle=error reason=git hash-object failed for ' + $obj.Label + ': ' + (One-Line $r.Err))
            $script:OracleResult = 1
            return
        }
        $gitOid = Get-OidFromOutput $r.Out ('git hash-object ' + $obj.Label)
        $objects = $objects + 1
        if ($gitOid -ne $obj.Oid)
        {
            Write-Output ('vcs_oracle_mismatch type=' + $obj.Type + ' ours=' + $obj.Oid + ' git=' + $gitOid)
            $mismatches = $mismatches + 1
            switch ($obj.Type)
            {
                'blob'   { $blobOk = $false }
                'tree'   { $treeOk = $false }
                'commit' { $commitOk = $false }
            }
        }
    }

    if ($mismatches -gt 0)
    {
        Write-Output ('vcs_oracle=failed objects=' + $objects + ' mismatches=' + $mismatches + ' blob=' + (Get-OkText $blobOk) + ' tree=' + (Get-OkText $treeOk) + ' commit=' + (Get-OkText $commitOk))
        $script:OracleResult = 1
        return
    }

    # ---- stage B: extra format oracle, let git itself re-serialize the payloads
    $formatChecks = 0

    $trees = @(
        [pscustomobject]@{ Oid = $subTreeOid;  Entries = $subEntries;  Label = 'sub' },
        [pscustomobject]@{ Oid = $rootTreeOid; Entries = $rootEntries; Label = 'root' }
    )
    foreach ($t in $trees)
    {
        $inputFile = Join-Path $payloadDir ('mktree_' + $t.Label + '.in')
        Write-AsciiFile $inputFile (Build-MktreeInput $t.Entries)
        $r = Invoke-Exe -FilePath $git -ArgList @('mktree') -WorkDir $gitRepo -StdInPath $inputFile -Tag ('git_mktree_' + $t.Label)
        if ($r.Code -ne 0)
        {
            Write-Output ('vcs_oracle=error reason=git mktree failed for ' + $t.Label + ' tree: ' + (One-Line $r.Err))
            $script:OracleResult = 1
            return
        }
        $gitTreeOid = Get-OidFromOutput $r.Out ('git mktree ' + $t.Label)
        $formatChecks = $formatChecks + 1
        if ($gitTreeOid -ne $t.Oid)
        {
            Write-Output ('vcs_oracle_mismatch type=tree ours=' + $t.Oid + ' git=' + $gitTreeOid)
            $mismatches = $mismatches + 1
            $treeOk = $false
        }
    }

    $r = Invoke-Exe -FilePath $git -ArgList @('commit-tree', $rootTreeOid, '-F', $commitMsgFile) -WorkDir $gitRepo -Tag 'git_commit_tree'
    if ($r.Code -ne 0)
    {
        Write-Output ('vcs_oracle=error reason=git commit-tree failed: ' + (One-Line $r.Err))
        $script:OracleResult = 1
        return
    }
    $gitCommitOid = Get-OidFromOutput $r.Out 'git commit-tree'
    $formatChecks = $formatChecks + 1
    if ($gitCommitOid -ne $commitOid)
    {
        Write-Output ('vcs_oracle_mismatch type=commit ours=' + $commitOid + ' git=' + $gitCommitOid)
        $mismatches = $mismatches + 1
        $commitOk = $false
    }

    if ($mismatches -gt 0)
    {
        Write-Output ('vcs_oracle=failed objects=' + $objects + ' mismatches=' + $mismatches + ' blob=' + (Get-OkText $blobOk) + ' tree=' + (Get-OkText $treeOk) + ' commit=' + (Get-OkText $commitOk))
        $script:OracleResult = 1
        return
    }

    Write-Output ('vcs_oracle_format mktree_trees=2 commit_tree=1 checks=' + $formatChecks)
    Write-Output ('vcs_oracle=ok objects=' + $objects + ' blob=' + (Get-OkText $blobOk) + ' tree=' + (Get-OkText $treeOk) + ' commit=' + (Get-OkText $commitOk))
    $script:OracleResult = 0
    return
}

function Get-OkText([bool]$Ok)
{
    if ($Ok) { return 'ok' }
    return 'fail'
}

# ---------------------------------------------------------------------------
# entry point: save env, run the oracle, always clean the stage directory
# ---------------------------------------------------------------------------

foreach ($name in $script:EnvNames)
{
    $script:SavedEnv[$name] = [System.Environment]::GetEnvironmentVariable($name)
}

$script:OracleResult = 1
try
{
    Invoke-VcsOracle
}
catch
{
    Write-Output ('vcs_oracle=error reason=' + (One-Line $_.Exception.Message))
    $script:OracleResult = 1
}
finally
{
    foreach ($name in $script:EnvNames)
    {
        [System.Environment]::SetEnvironmentVariable($name, $script:SavedEnv[$name], 'Process')
    }
    if (-not [string]::IsNullOrEmpty($script:StageRoot) -and (Test-Path -LiteralPath $script:StageRoot))
    {
        Remove-Item -LiteralPath $script:StageRoot -Recurse -Force -ErrorAction SilentlyContinue
    }
}

exit $script:OracleResult
