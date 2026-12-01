# roundtrip.ps1 -- P133 .code -> git -> .code round-trip validation (PowerShell 5.1, ASCII body).
#
# Runs the full chain in an isolated %TEMP% directory:
#   1. source  : create a .code repository with two commits (a.txt, sub/b.txt) and one
#                annotated tag v1 through "code_cli.exe vcs init/add/commit/tag"
#   2. export  : "vcs export-git <export> --worktree" writes a standard git SHA-1 repository
#   3. fsck    : git fsck --strict on the exported repository must exit 0            (oracle)
#   4. status  : git status --porcelain of the exported work tree must be empty      (oracle)
#   5. pack    : git repack -a -d folds the exported loose objects into one git pack;
#                import-git reads git packs only, so this is the chain's git bridge
#   6. import  : "vcs import-git <export>" from a neutral cwd creates <export>/.code
#   7. compare : source .code store vs imported .code store
#                - blob payloads byte for byte,
#                - tree/commit/tag payloads with their oid fields dropped
#                  (tree entry oids, commit tree/parent lines, tag object line),
#                - the refs name set (refs/imported/<b> maps back to refs/heads/<b>,
#                  refs/imported/tags/<t> maps back to refs/tags/<t>; the compatibility
#                  refs/heads/imported/<b> is not part of the import contract),
#                - HEAD (refs/imported/<b> maps back to refs/heads/<b>),
#                - the object id set itself: export/import is content addressed and must
#                  reproduce the source SHA-256 ids exactly.
#
# Output contract (P133):
#   success : one "roundtrip_step=ok stage=<name>" line per completed stage, then
#             "roundtrip=ok steps=7"                                      (exit 0)
#   skip    : "roundtrip=skipped reason=git not found"                   (exit 0)
#   failure : "roundtrip=fail stage=<name>"                              (exit 1)
#             plus one diagnostic line on stderr: "roundtrip_error: <detail>"
#
# Isolation: the stage root is %TEMP%\roundtrip_<guid> and is removed on every exit path.
# The iwant work tree is never written: only the code_cli.exe binary is read from it (its
# path can be overridden with -Exe) and no git command runs against the iwant repository.
# Environment variables consumed by code_cli (VCS_AUTHOR_*) and by git (GIT_CONFIG_*,
# GIT_TERMINAL_PROMPT) are saved and restored.
#
# Run: powershell -File ai\code-package\validation\roundtrip.ps1 [-Exe <code_cli.exe>]

param(
    [string]$Exe = ''
)

$ErrorActionPreference = 'Stop'

$script:Stage = 'setup'
$script:Steps = 0
$script:ExePath = ''
$script:GitPath = ''
$script:StageRoot = $null
$script:SavedEnv = @{}
$script:EnvNames = @(
    'VCS_AUTHOR_NAME', 'VCS_AUTHOR_EMAIL', 'VCS_AUTHOR_DATE',
    'GIT_CONFIG_GLOBAL', 'GIT_CONFIG_SYSTEM', 'GIT_CONFIG_NOSYSTEM', 'GIT_TERMINAL_PROMPT'
)

# ---------------------------------------------------------------------------
# small helpers
# ---------------------------------------------------------------------------

function One-Line([string]$Text)
{
    if ($null -eq $Text) { return '' }
    return ($Text -replace '[\r\n]+', ' ').Trim()
}

function Write-TextFile([string]$Path, [string]$Text)
{
    $dir = Split-Path -Parent $Path
    if ($dir -and -not (Test-Path -LiteralPath $dir -PathType Container))
    {
        New-Item -ItemType Directory -Path $dir -Force | Out-Null
    }
    [IO.File]::WriteAllBytes($Path, [Text.Encoding]::ASCII.GetBytes($Text))
}

function Read-TextFile([string]$Path)
{
    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) { return '' }
    return [IO.File]::ReadAllText($Path)
}

function Invoke-Cli([string[]]$CliArgs)
{
    $out = & $script:ExePath @CliArgs 2>&1 | Out-String
    return [pscustomobject]@{ Code = $LASTEXITCODE; Out = $out }
}

function Invoke-Git([string[]]$GitArgs)
{
    $out = & $script:GitPath @GitArgs 2>&1 | Out-String
    return [pscustomobject]@{ Code = $LASTEXITCODE; Out = $out }
}

# a non-zero exit of an external tool is a stage failure with its output in the detail line
function Require-Ok($Result, [string]$What)
{
    if ($Result.Code -ne 0)
    {
        throw ($What + ' failed (exit ' + $Result.Code + '): ' + (One-Line $Result.Out))
    }
}

function Save-Env
{
    foreach ($name in $script:EnvNames)
    {
        $script:SavedEnv[$name] = [Environment]::GetEnvironmentVariable($name, 'Process')
    }
}

function Restore-Env
{
    foreach ($name in $script:EnvNames)
    {
        $value = $script:SavedEnv[$name]
        if ($null -eq $value)
        {
            [Environment]::SetEnvironmentVariable($name, $null, 'Process')
        }
        else
        {
            [Environment]::SetEnvironmentVariable($name, [string]$value, 'Process')
        }
    }
}

function Complete-Stage([string]$Name, [string]$Detail = '')
{
    $line = 'roundtrip_step=ok stage=' + $Name
    if ($Detail -ne '') { $line = $line + ' ' + $Detail }
    Write-Host $line
    $script:Steps = $script:Steps + 1
}

# ---------------------------------------------------------------------------
# .code object store helpers: the object file is "<type> <decimal size>\0<payload>"
# ---------------------------------------------------------------------------

function Read-ObjectFile([string]$Path)
{
    $bytes = [IO.File]::ReadAllBytes($Path)
    $nul = -1
    for ($i = 0; $i -lt $bytes.Length; $i++)
    {
        if ($bytes[$i] -eq 0) { $nul = $i; break }
    }
    if ($nul -lt 0) { throw ('object envelope has no NUL: ' + $Path) }
    $header = [Text.Encoding]::ASCII.GetString($bytes, 0, $nul)
    $space = $header.IndexOf(' ')
    if ($space -le 0) { throw ('invalid object header: ' + $Path) }
    $type = $header.Substring(0, $space)
    $sizeText = $header.Substring($space + 1)
    $size = -1
    if (-not [int]::TryParse($sizeText, [ref]$size)) { throw ('invalid object size: ' + $Path) }
    $payload = New-Object byte[] ($bytes.Length - $nul - 1)
    [Array]::Copy($bytes, $nul + 1, $payload, 0, $payload.Length)
    if ($payload.Length -ne $size) { throw ('object size mismatch: ' + $Path) }
    return [pscustomobject]@{ Type = $type; Payload = $payload }
}

function Get-ObjectStore([string]$CodeDir)
{
    $store = @{}
    $objectsDir = Join-Path $CodeDir 'objects'
    if (-not (Test-Path -LiteralPath $objectsDir -PathType Container))
    {
        throw ('missing object store: ' + $objectsDir)
    }
    foreach ($file in Get-ChildItem -LiteralPath $objectsDir -Recurse -File)
    {
        if ($file.Name.Length -ne 62) { throw ('unexpected object file: ' + $file.FullName) }
        $oid = $file.Directory.Name + $file.Name
        if ($oid -notmatch '^[0-9a-f]{64}$') { throw ('invalid object path: ' + $file.FullName) }
        $store[$oid] = Read-ObjectFile $file.FullName
    }
    return $store
}

# the content comparison normalizes away every embedded object name:
#   blob   : the payload bytes (base64 keeps them exact and printable)
#   tree   : each "<mode> <name>\0" entry prefix, the 32 byte oid dropped
#   commit : every "tree "/"parent " line, the 64 hex oid dropped
#   tag    : the "object " line, the 64 hex oid dropped
function Normalize-Object([string]$Type, [byte[]]$Payload)
{
    if ($Type -eq 'blob')
    {
        return ('blob:' + [Convert]::ToBase64String($Payload))
    }
    if ($Type -eq 'tree')
    {
        $parts = New-Object System.Collections.ArrayList
        $pos = 0
        while ($pos -lt $Payload.Length)
        {
            $nul = -1
            for ($i = $pos; $i -lt $Payload.Length; $i++)
            {
                if ($Payload[$i] -eq 0) { $nul = $i; break }
            }
            if ($nul -lt 0) { throw 'tree entry is not NUL terminated' }
            if ($nul -eq $pos) { throw 'tree entry has no mode/name prefix' }
            $entry = New-Object byte[] ($nul - $pos)
            [Array]::Copy($Payload, $pos, $entry, 0, $entry.Length)
            [void]$parts.Add([Convert]::ToBase64String($entry))
            $pos = $nul + 1 + 32
            if ($pos -gt $Payload.Length) { throw 'tree entry object name is truncated' }
        }
        return ('tree:' + ($parts -join ','))
    }
    if ($Type -eq 'commit' -or $Type -eq 'tag')
    {
        $text = [Text.Encoding]::ASCII.GetString($Payload)
        $lines = $text.Split([char]10)
        $out = New-Object System.Collections.ArrayList
        foreach ($line in $lines)
        {
            if ($Type -eq 'commit' -and $line -match '^(tree|parent) [0-9a-f]{64}$')
            {
                [void]$out.Add($line.Substring(0, $line.IndexOf(' ')) + ' <oid>')
            }
            elseif ($Type -eq 'tag' -and $line -match '^object [0-9a-f]{64}$')
            {
                [void]$out.Add('object <oid>')
            }
            else
            {
                [void]$out.Add($line)
            }
        }
        return ($Type + ':' + ($out -join ([string][char]10)))
    }
    throw ('unknown object type: ' + $Type)
}

function Compare-StringList([string[]]$Left, [string[]]$Right, [string]$What)
{
    if ($Left.Count -ne $Right.Count)
    {
        throw ($What + ' count mismatch: source=' + $Left.Count + ' imported=' + $Right.Count)
    }
    for ($i = 0; $i -lt $Left.Count; $i++)
    {
        if ($Left[$i] -ne $Right[$i])
        {
            throw ($What + ' differs at position ' + $i + ': source=' + $Left[$i] + ' imported=' + $Right[$i])
        }
    }
}

# ---------------------------------------------------------------------------
# ref helpers: refs/imported/... is the import-git namespace, map it back
# ---------------------------------------------------------------------------

function Get-RefNames([string]$CodeDir)
{
    $names = @()
    $refsDir = Join-Path $CodeDir 'refs'
    if (Test-Path -LiteralPath $refsDir -PathType Container)
    {
        foreach ($file in Get-ChildItem -LiteralPath $refsDir -Recurse -File)
        {
            $rel = $file.FullName.Substring($refsDir.Length + 1).Replace('\', '/')
            $names += ('refs/' + $rel)
        }
    }
    return @($names | Sort-Object)
}

function Convert-ImportedRefName([string]$Name)
{
    if ($Name.StartsWith('refs/imported/tags/'))
    {
        return ('refs/tags/' + $Name.Substring('refs/imported/tags/'.Length))
    }
    if ($Name.StartsWith('refs/imported/'))
    {
        return ('refs/heads/' + $Name.Substring('refs/imported/'.Length))
    }
    if ($Name.StartsWith('refs/heads/imported/'))
    {
        return ''   # compatibility ref created for "checkout imported/<branch>"
    }
    return $Name
}

# ---------------------------------------------------------------------------
# preconditions: the suite needs code_cli.exe and git (import-git reads git packs)
# ---------------------------------------------------------------------------

$exeArg = $Exe
if ($exeArg -eq '') { $exeArg = Join-Path $PSScriptRoot 'code_cli.exe' }
$gitCommand = Get-Command git -CommandType Application -ErrorAction SilentlyContinue
if ($null -eq $gitCommand)
{
    Write-Host 'roundtrip=skipped reason=git not found'
    exit 0
}
if (-not (Test-Path -LiteralPath $exeArg -PathType Leaf))
{
    [Console]::Error.WriteLine('roundtrip_error: code_cli.exe not found: ' + $exeArg)
    Write-Host 'roundtrip=fail stage=setup'
    exit 1
}

# ---------------------------------------------------------------------------
# the round trip
# ---------------------------------------------------------------------------

$failed = $false
try
{
    $script:ExePath = (Resolve-Path -LiteralPath $exeArg).Path
    $script:GitPath = $gitCommand.Source
    $script:StageRoot = Join-Path $env:TEMP ('roundtrip_' + [guid]::NewGuid().ToString('N').Substring(0, 8))
    $srcDir = Join-Path $script:StageRoot 'source'
    $exportDir = Join-Path $script:StageRoot 'export'
    $runDir = Join-Path $script:StageRoot 'run'
    New-Item -ItemType Directory -Path $srcDir, $runDir -Force | Out-Null
    Save-Env
    $env:VCS_AUTHOR_NAME = 'roundtrip'
    $env:VCS_AUTHOR_EMAIL = 'roundtrip@example.com'
    $env:VCS_AUTHOR_DATE = '1700000000 +0800'
    $env:GIT_CONFIG_GLOBAL = Join-Path $script:StageRoot 'gitconfig-global'
    $env:GIT_CONFIG_SYSTEM = Join-Path $script:StageRoot 'gitconfig-system'
    $env:GIT_CONFIG_NOSYSTEM = '1'
    $env:GIT_TERMINAL_PROMPT = '0'
    Write-TextFile $env:GIT_CONFIG_GLOBAL ''
    Write-TextFile $env:GIT_CONFIG_SYSTEM ''

    # ---- 1. source: .code repository with two commits and one annotated tag ----
    $script:Stage = 'source'
    Push-Location $srcDir
    try
    {
        Require-Ok (Invoke-Cli @('vcs', 'init', '.')) 'vcs init'
        Write-TextFile (Join-Path $srcDir 'a.txt') ("alpha" + [char]10)
        Require-Ok (Invoke-Cli @('vcs', 'add', 'a.txt')) 'vcs add a.txt'
        Require-Ok (Invoke-Cli @('vcs', 'commit', '-m', 'roundtrip c1')) 'vcs commit c1'
        Write-TextFile (Join-Path $srcDir 'sub\b.txt') ("beta" + [char]10)
        Write-TextFile (Join-Path $srcDir 'a.txt') ("alpha2" + [char]10)
        Require-Ok (Invoke-Cli @('vcs', 'add', 'a.txt', 'sub/b.txt')) 'vcs add c2'
        Require-Ok (Invoke-Cli @('vcs', 'commit', '-m', 'roundtrip c2')) 'vcs commit c2'
        Require-Ok (Invoke-Cli @('vcs', 'tag', 'v1', '-m', 'roundtrip tag v1')) 'vcs tag v1'
        $revList = Invoke-Cli @('vcs', 'rev-list', '--max-count', '5')
        Require-Ok $revList 'vcs rev-list'
        if ($revList.Out -notmatch 'vcs_rev_list=ok commits=2')
        {
            throw ('source history is not two commits: ' + (One-Line $revList.Out))
        }
        $tagList = Invoke-Cli @('vcs', 'tag')
        Require-Ok $tagList 'vcs tag list'
        if ($tagList.Out -notmatch 'vcs_tag_line v1 ')
        {
            throw ('source tag v1 is missing: ' + (One-Line $tagList.Out))
        }
    }
    finally
    {
        Pop-Location
    }
    Complete-Stage 'source'

    # ---- 2. export: .code -> standard git repository plus its work tree ----
    $script:Stage = 'export'
    Push-Location $srcDir
    try
    {
        $export = Invoke-Cli @('vcs', 'export-git', $exportDir, '--worktree')
    }
    finally
    {
        Pop-Location
    }
    Require-Ok $export 'vcs export-git'
    if ($export.Out -notmatch 'vcs_export_git=ok objects=([0-9]+) refs=([0-9]+) head=[0-9a-f]{40} index=1 worktree=1')
    {
        throw ('unexpected export line: ' + (One-Line $export.Out))
    }
    $exportHead = [regex]::Match($export.Out, 'head=([0-9a-f]{40})').Groups[1].Value
    if (-not (Test-Path -LiteralPath (Join-Path $exportDir '.git\HEAD') -PathType Leaf))
    {
        throw 'export wrote no .git/HEAD'
    }
    if (-not (Test-Path -LiteralPath (Join-Path $exportDir 'sub\b.txt') -PathType Leaf))
    {
        throw 'export --worktree did not materialize sub/b.txt'
    }
    Complete-Stage 'export' ('head=' + $exportHead)

    # ---- 3. git oracle: fsck --strict ----
    $script:Stage = 'fsck'
    $fsck = Invoke-Git @('-C', $exportDir, 'fsck', '--strict')
    Require-Ok $fsck 'git fsck --strict'
    Complete-Stage 'fsck'

    # ---- 4. git oracle: the exported work tree matches its index exactly ----
    $script:Stage = 'status'
    $status = Invoke-Git @('-C', $exportDir, 'status', '--porcelain')
    Require-Ok $status 'git status --porcelain'
    if ($status.Out.Trim() -ne '')
    {
        throw ('exported work tree is dirty: ' + (One-Line $status.Out))
    }
    Complete-Stage 'status'

    # ---- 5. pack: the export writes loose git objects, import-git reads git packs ----
    $script:Stage = 'pack'
    $repack = Invoke-Git @('-C', $exportDir, 'repack', '-a', '-d')
    Require-Ok $repack 'git repack -a -d'
    $packDir = Join-Path $exportDir '.git\objects\pack'
    $packIndexes = @(Get-ChildItem -LiteralPath $packDir -File -Filter '*.idx' -ErrorAction SilentlyContinue)
    if ($packIndexes.Count -lt 1)
    {
        throw 'git repack produced no pack index'
    }
    Complete-Stage 'pack' ('packs=' + $packIndexes.Count)

    # ---- 6. import: git repository -> a fresh .code next to the exported .git ----
    $script:Stage = 'import'
    Push-Location $runDir
    try
    {
        $import = Invoke-Cli @('vcs', 'import-git', $exportDir)
    }
    finally
    {
        Pop-Location
    }
    Require-Ok $import 'vcs import-git'
    if ($import.Out -notmatch 'vcs_import_git=ok objects=([0-9]+) trees=([0-9]+) commits=([0-9]+) tags=([0-9]+) refs=([0-9]+) map=')
    {
        throw ('unexpected import line: ' + (One-Line $import.Out))
    }
    $importedObjects = [int][regex]::Match($import.Out, 'objects=([0-9]+)').Groups[1].Value
    $importedCode = Join-Path $exportDir '.code'
    $mapPath = [regex]::Match($import.Out, 'map=(.+)$').Groups[1].Value.Trim()
    $expectedMap = [IO.Path]::GetFullPath((Join-Path $importedCode 'import.map'))
    if ($mapPath -eq '' -or [IO.Path]::GetFullPath($mapPath) -ne $expectedMap)
    {
        throw ('import target is not ' + $importedCode + ': map=' + $mapPath)
    }
    if ($importedObjects -lt 1)
    {
        throw 'import reported no object'
    }
    Complete-Stage 'import' ('objects=' + $importedObjects)

    # ---- 7. compare the source .code store with the imported .code store ----
    $script:Stage = 'compare'
    $sourceCode = Join-Path $srcDir '.code'
    if (-not (Test-Path -LiteralPath (Join-Path $importedCode 'HEAD') -PathType Leaf))
    {
        throw 'imported .code has no HEAD'
    }
    $srcStore = Get-ObjectStore $sourceCode
    $impStore = Get-ObjectStore $importedCode
    $srcOids = @($srcStore.Keys | Sort-Object)
    $impOids = @($impStore.Keys | Sort-Object)
    if ($srcOids.Count -eq 0) { throw 'source object store is empty' }

    # the export/import translation is content addressed: the .code SHA-256 ids survive
    Compare-StringList $srcOids $impOids 'object id set'

    # normalized content: blob bytes exact, tree/commit/tag oids dropped
    $srcNorm = New-Object System.Collections.ArrayList
    $blobs = 0
    $trees = 0
    $commits = 0
    $tags = 0
    foreach ($oid in $srcOids)
    {
        $object = $srcStore[$oid]
        if ($object.Type -eq 'blob') { $blobs = $blobs + 1 }
        elseif ($object.Type -eq 'tree') { $trees = $trees + 1 }
        elseif ($object.Type -eq 'commit') { $commits = $commits + 1 }
        elseif ($object.Type -eq 'tag') { $tags = $tags + 1 }
        else { throw ('unknown source object type: ' + $object.Type) }
        [void]$srcNorm.Add((Normalize-Object $object.Type $object.Payload))
    }
    if ($commits -lt 2) { throw ('source history has ' + $commits + ' commit object(s), want >= 2') }
    if ($tags -lt 1) { throw 'source store has no annotated tag object' }
    $impNorm = New-Object System.Collections.ArrayList
    foreach ($oid in $impOids)
    {
        $object = $impStore[$oid]
        [void]$impNorm.Add((Normalize-Object $object.Type $object.Payload))
    }
    $srcSorted = @($srcNorm | Sort-Object)
    $impSorted = @($impNorm | Sort-Object)
    Compare-StringList $srcSorted $impSorted 'normalized object content'

    # refs name set: refs/imported/<b> -> refs/heads/<b>, refs/imported/tags/<t> -> refs/tags/<t>
    $srcRefs = @(Get-RefNames $sourceCode)
    $impRefs = @()
    foreach ($name in Get-RefNames $importedCode)
    {
        $mapped = Convert-ImportedRefName $name
        if ($mapped -ne '') { $impRefs += $mapped }
    }
    $impRefs = @($impRefs | Sort-Object)
    if ($srcRefs.Count -eq 0) { throw 'source repository has no refs' }
    Compare-StringList $srcRefs $impRefs 'refs name set'

    # HEAD: the imported HEAD must name the same branch as the source HEAD
    $srcHead = (Read-TextFile (Join-Path $sourceCode 'HEAD')).Trim()
    if (-not $srcHead.StartsWith('ref: ')) { throw ('source HEAD is not symbolic: ' + $srcHead) }
    $impHead = (Read-TextFile (Join-Path $importedCode 'imported\HEAD')).Trim()
    if ($impHead -eq '') { throw 'imported .code has no imported/HEAD' }
    if ($impHead.StartsWith('ref: refs/imported/'))
    {
        $impHeadNormalized = 'ref: refs/heads/' + $impHead.Substring('ref: refs/imported/'.Length)
    }
    elseif ($impHead -match '^[0-9a-f]{64}$')
    {
        $impHeadNormalized = $impHead
    }
    else
    {
        throw ('unexpected imported HEAD: ' + $impHead)
    }
    if ($impHeadNormalized -ne $srcHead)
    {
        throw ('HEAD mismatch: source=' + $srcHead + ' imported=' + $impHeadNormalized)
    }
    Complete-Stage 'compare' ('objects=' + $srcOids.Count + ' blobs=' + $blobs + ' trees=' + $trees + ' commits=' + $commits + ' tags=' + $tags + ' refs=' + $srcRefs.Count)
}
catch
{
    $failed = $true
    [Console]::Error.WriteLine('roundtrip_error: ' + $_.Exception.Message)
}
finally
{
    Restore-Env
    if ($null -ne $script:StageRoot -and (Test-Path -LiteralPath $script:StageRoot))
    {
        Remove-Item -LiteralPath $script:StageRoot -Recurse -Force -ErrorAction SilentlyContinue
    }
}

if ($failed)
{
    Write-Host ('roundtrip=fail stage=' + $script:Stage)
    exit 1
}
Write-Host ('roundtrip=ok steps=' + $script:Steps)
exit 0
