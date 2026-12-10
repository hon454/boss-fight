# Shared helpers for the BossFight workspace scripts.
# Dot-source this file: . "$PSScriptRoot\lib\BossFightTools.ps1"
# Works on Windows PowerShell 5.1 and PowerShell 7. Keep this file ASCII.
#
# Layout rules (docs/architecture/workspaces.md):
#   <Main>              main workspace, always on main, MCP port 8000
#   <Main>WorkTree<N>   delegated worktree N, MCP port 8000 + N
#   G:\BossFightShared  shared folder outside the repository

Set-StrictMode -Version 2.0

$script:BFBasePort = 8000
$script:BFUtf8NoBom = New-Object System.Text.UTF8Encoding($false)

# Windows PowerShell 5.1 writes stdout and stderr in the console code page (CP949 here), which mangles the
# Korean words in messages. The scripts print UTF-8, like git and SessionStart.ps1.
try { [Console]::OutputEncoding = $script:BFUtf8NoBom } catch { }

# Korean words the scripts match in documents. Escaped so this file stays ASCII.
$script:BFWord = @{
    Status       = [regex]::Unescape('\uC0C1\uD0DC')                                  # status row
    Approved     = [regex]::Unescape('\uC2B9\uC778')                                  # approved
    AssetFolders = [regex]::Unescape('\uAC74\uB4DC\uB9B4 \uC5D0\uC14B \uD3F4\uB354')  # asset folders row
    None         = [regex]::Unescape('\uC5C6\uC74C')                                  # none
    Inbox        = [regex]::Unescape('\uC218\uC2E0\uD568')                            # backlog inbox heading
    Judging      = [regex]::Unescape('\uD310\uC815 \uBC18\uBCF5')                     # board: judging loop heading
    Queue        = [regex]::Unescape('\uB300\uAE30\uC5F4')                            # board: queue heading
    LastCleanup  = [regex]::Unescape('\uB9C8\uC9C0\uB9C9 \uC815\uB9AC')               # board: last cleanup line
    Backtick     = [regex]::Unescape('\uBC31\uD2F1')                                  # word in the TEMPLATE guidance
}

function Get-BFSharedRoot {
    if ($env:BOSSFIGHT_SHARED) { return $env:BOSSFIGHT_SHARED }
    return 'G:\BossFightShared'
}

function ConvertTo-BFPath([string]$Path) {
    # Normalize to a full Windows path without a trailing separator.
    $full = [System.IO.Path]::GetFullPath(($Path -replace '/', '\'))
    return $full.TrimEnd('\')
}

function Exit-BF {
    # Prints one error line and ends the script with $Code.
    param([string]$Message, [int]$Code = 1)
    [Console]::Error.WriteLine('ERROR: ' + $Message)
    exit $Code
}

function Invoke-BFGit {
    # Runs git and returns stdout lines. Throws on a non-zero exit unless -AllowFail.
    # Git prints UTF-8. Windows PowerShell 5.1 would decode it with the console code page, so switch it for the call.
    param([string]$Repo, [string[]]$GitArgs, [switch]$AllowFail)
    # Stderr comes back as ErrorRecord objects; keep it apart so that git's progress notes never stop the script.
    $prevOut = [Console]::OutputEncoding
    $prevPref = $ErrorActionPreference
    try {
        [Console]::OutputEncoding = $script:BFUtf8NoBom
        $ErrorActionPreference = 'Continue'
        $all = @(& git -c core.quotepath=false -C $Repo @GitArgs 2>&1)
        $code = $LASTEXITCODE
    } finally {
        [Console]::OutputEncoding = $prevOut
        $ErrorActionPreference = $prevPref
    }
    $out = @($all | Where-Object { $_ -isnot [System.Management.Automation.ErrorRecord] } | ForEach-Object { "$_" })
    $err = @($all | Where-Object { $_ -is [System.Management.Automation.ErrorRecord] } | ForEach-Object { "$_" })
    $global:BFLastGitExit = $code
    $global:BFLastGitError = ($err -join "`n")
    if ($code -ne 0 -and -not $AllowFail) {
        throw ("git {0} failed in {1} (exit {2}):`n{3}" -f ($GitArgs -join ' '), $Repo, $code, (($err + $out) -join "`n"))
    }
    return $out
}

function Get-BFWorktrees {
    # Returns one object per worktree: Path, Head, Branch (short name or $null), Detached, IsMain, Name, Index, Port.
    param([string]$Repo)
    $lines = Invoke-BFGit -Repo $Repo -GitArgs @('worktree', 'list', '--porcelain')
    $items = @()
    $cur = $null
    foreach ($l in ($lines + '')) {
        if ($l -like 'worktree *') {
            $cur = [ordered]@{ Path = (ConvertTo-BFPath $l.Substring(9)); Head = $null; Branch = $null; Detached = $false }
        } elseif ($l -like 'HEAD *' -and $cur) {
            $cur.Head = $l.Substring(5)
        } elseif ($l -like 'branch *' -and $cur) {
            $cur.Branch = $l.Substring(7) -replace '^refs/heads/', ''
        } elseif ($l -eq 'detached' -and $cur) {
            $cur.Detached = $true
        } elseif ($l -eq '' -and $cur) {
            $items += [pscustomobject]$cur
            $cur = $null
        }
    }
    if ($items.Count -eq 0) { throw "git worktree list returned nothing for $Repo" }
    $mainName = Split-Path $items[0].Path -Leaf
    $result = @()
    for ($i = 0; $i -lt $items.Count; $i++) {
        $w = $items[$i]
        $name = Split-Path $w.Path -Leaf
        $index = $null
        if ($i -eq 0) {
            $index = 0
        } elseif ($name -match ('^' + [regex]::Escape($mainName) + 'WorkTree(\d+)$')) {
            $index = [int]$Matches[1]
        }
        $port = $null
        if ($null -ne $index) { $port = $script:BFBasePort + $index }
        $result += [pscustomobject]@{
            Path = $w.Path; Head = $w.Head; Branch = $w.Branch; Detached = $w.Detached
            IsMain = ($i -eq 0); Name = $name; Index = $index; Port = $port
        }
    }
    return $result
}

function Get-BFWorkspace {
    # Describes the workspace that contains $Path. Throws if the folder name does not follow the layout.
    param([string]$Path)
    $top = @(Invoke-BFGit -Repo $Path -GitArgs @('rev-parse', '--show-toplevel'))[0]
    $top = ConvertTo-BFPath $top
    $all = Get-BFWorktrees -Repo $top
    $me = $all | Where-Object { $_.Path -ieq $top } | Select-Object -First 1
    if (-not $me) { throw "Could not find $top in git worktree list" }
    if ($null -eq $me.Port) {
        $mainName = $all[0].Name
        throw ("Folder '{0}' does not follow the layout. Use '{1}' (port {2}) or '{1}WorkTree<N>' (port {2}+N)." -f $me.Name, $mainName, $script:BFBasePort)
    }
    return [pscustomobject]@{
        Root = $top; Name = $me.Name; Port = $me.Port; Index = $me.Index; IsMain = $me.IsMain
        Branch = $me.Branch; Detached = $me.Detached; Main = $all[0]; All = $all
        Project = (Join-Path $top 'BossFight.uproject')
    }
}

function Get-BFEngineRoot {
    param([string]$Project, [string]$Override)
    if ($Override) { return (ConvertTo-BFPath $Override) }
    if ($env:UE_ROOT) { return (ConvertTo-BFPath $env:UE_ROOT) }
    $assoc = (Get-Content -Raw -Path $Project | ConvertFrom-Json).EngineAssociation
    if (-not $assoc) { throw "EngineAssociation is empty in $Project" }
    $dat = 'C:\ProgramData\Epic\UnrealEngineLauncher\LauncherInstalled.dat'
    if (Test-Path $dat) {
        $list = (Get-Content -Raw -Path $dat | ConvertFrom-Json).InstallationList
        $hit = $list | Where-Object { $_.AppName -eq ('UE_' + $assoc) } | Select-Object -First 1
        if ($hit) { return (ConvertTo-BFPath $hit.InstallLocation) }
    }
    $reg = "HKLM:\SOFTWARE\EpicGames\Unreal Engine\$assoc"
    if (Test-Path $reg) {
        $dir = (Get-ItemProperty $reg).InstalledDirectory
        if ($dir) { return (ConvertTo-BFPath $dir) }
    }
    throw "Could not find engine '$assoc'. Pass -EngineRoot or set UE_ROOT."
}

function Get-BFEditorProcesses {
    # Unreal Editor processes whose command line opens exactly this .uproject.
    param([string]$Project)
    $want = (ConvertTo-BFPath $Project).ToLowerInvariant()
    $procs = @(Get-CimInstance Win32_Process -Filter "Name='UnrealEditor.exe' OR Name='UnrealEditor-Cmd.exe'" -ErrorAction SilentlyContinue)
    $hits = @()
    foreach ($p in $procs) {
        if (-not $p.CommandLine) { continue }
        foreach ($m in [regex]::Matches($p.CommandLine, '"([^"]+\.uproject)"|(\S+\.uproject)')) {
            $raw = $m.Groups[1].Value
            if (-not $raw) { $raw = $m.Groups[2].Value }
            try { $norm = (ConvertTo-BFPath $raw).ToLowerInvariant() } catch { continue }
            if ($norm -eq $want) { $hits += $p; break }
        }
    }
    return $hits
}

function Get-BFProjectlessEditors {
    # Unreal Editor processes with no .uproject on the command line (opened from the project browser).
    # Get-BFEditorProcesses cannot tell which project they have open.
    $procs = @(Get-CimInstance Win32_Process -Filter "Name='UnrealEditor.exe'" -ErrorAction SilentlyContinue)
    return @($procs | Where-Object { $_.CommandLine -and $_.CommandLine -notmatch '\.uproject' })
}

function Get-BFListeningProcess {
    # Returns the owning PID of a listening TCP port on any address, or $null.
    param([int]$Port)
    try {
        $c = Get-NetTCPConnection -State Listen -LocalPort $Port -ErrorAction Stop | Select-Object -First 1
        if ($c) { return [int]$c.OwningProcess }
        return $null
    } catch {
        $line = (netstat -ano -p tcp | Select-String -Pattern (":$Port\s+\S+\s+LISTENING\s+(\d+)") | Select-Object -First 1)
        if ($line) { return [int]$line.Matches[0].Groups[1].Value }
        return $null
    }
}

function Get-BFRecordingLocks {
    # Capture lock files: <Shared>\Notes\RECORDING.lock and <Shared>\Notes\<folder>\RECORDING.lock.
    $notes = Join-Path (Get-BFSharedRoot) 'Notes'
    $locks = @()
    $top = Join-Path $notes 'RECORDING.lock'
    if (Test-Path $top) { $locks += (Get-Item $top) }
    if (Test-Path $notes) {
        $locks += @(Get-ChildItem -Path $notes -Directory -ErrorAction SilentlyContinue |
            ForEach-Object { Join-Path $_.FullName 'RECORDING.lock' } |
            Where-Object { Test-Path $_ } | ForEach-Object { Get-Item $_ })
    }
    return $locks
}

function Get-BFMcpPort {
    # Port in the unreal-mcp url of a .mcp.json file, or $null.
    param([string]$File)
    if (-not (Test-Path $File)) { return $null }
    try {
        $j = Get-Content -Raw -Path $File | ConvertFrom-Json
        $url = $j.mcpServers.'unreal-mcp'.url
        if ($url -match ':(\d+)/') { return [int]$Matches[1] }
    } catch { }
    return $null
}

function Test-BFMcpTracked {
    # True when .mcp.json is tracked at the checked-out commit (commits before it was untracked).
    param([string]$Root)
    $null = Invoke-BFGit -Repo $Root -GitArgs @('ls-files', '--error-unmatch', '--', '.mcp.json') -AllowFail
    return ($global:BFLastGitExit -eq 0)
}

function Set-BFMcpConfig {
    # Makes <Root>\.mcp.json point unreal-mcp at $Port. Creates it from .mcp.json.example when missing.
    # Returns a short description of what it did.
    param([string]$Root, [int]$Port)
    $file = Join-Path $Root '.mcp.json'
    $example = Join-Path $Root '.mcp.json.example'
    if (-not (Test-Path $file)) {
        if (-not (Test-Path $example)) { throw "Neither .mcp.json nor .mcp.json.example exists in $Root" }
        $text = [System.IO.File]::ReadAllText($example)
        $text = [regex]::Replace($text, '(http://(127\.0\.0\.1|localhost)):\d+/mcp', ('$1:' + $Port + '/mcp'))
        [System.IO.File]::WriteAllText($file, $text, $script:BFUtf8NoBom)
        return "created .mcp.json from .mcp.json.example (port $Port)"
    }
    $current = Get-BFMcpPort -File $file
    if ($current -eq $Port) { return ".mcp.json already uses port $Port" }
    if (Test-BFMcpTracked -Root $Root) {
        # Commits before the untracking commit still track .mcp.json (port 8000). Editing it would block
        # switch and merge; leave it and bring the checkout up to main first.
        throw (".mcp.json is tracked at this commit (port {0}), so it was not changed. The checkout is older than the commit that untracked it. " +
               "Free worktree: git switch --detach main. Spec branch: git merge main. Then run Tools\Start-Editor.ps1 again.") -f $current
    }
    $text = [System.IO.File]::ReadAllText($file)
    $new = [regex]::Replace($text, '(http://(127\.0\.0\.1|localhost)):\d+/mcp', ('$1:' + $Port + '/mcp'))
    if ($new -eq $text) { throw ".mcp.json in $Root has no unreal-mcp url to rewrite" }
    [System.IO.File]::WriteAllText($file, $new, $script:BFUtf8NoBom)
    return ".mcp.json port changed from $current to $Port"
}

function Read-BFUtf8 {
    param([string]$Path)
    return [System.IO.File]::ReadAllText($Path, [System.Text.Encoding]::UTF8)
}

function Get-BFSpecName {
    # Accepts 'docs/specs/2026-12-10-x.md', '2026-12-10-x.md', '2026-12-10-x' or 'spec/2026-12-10-x'.
    param([string]$Spec)
    $n = Split-Path ($Spec -replace '\\', '/') -Leaf
    $n = $n -replace '\.md$', ''
    if ($n -notmatch '^\d{4}-\d{2}-\d{2}-[a-z0-9-]+$') { throw "'$Spec' is not a spec file name (yyyy-mm-dd-title)." }
    return $n
}

function Get-BFSpecTableValue {
    # Value of a row in the table at the top of a spec, e.g. Get-BFSpecTableValue $text 'Status'.
    param([string]$Text, [string]$Key)
    foreach ($line in ($Text -split "`n")) {
        $cells = $line.Trim().Trim('|').Split('|')
        if ($cells.Count -ge 2 -and $cells[0].Trim() -eq $Key) { return $cells[1].Trim() }
    }
    return $null
}

function Get-BFAssetFolders {
    # Parses the asset-folder row: backticked paths, or a "none" word. Returns $null when the row is missing,
    # still holds the TEMPLATE guidance, or has no backticked folder (Assign-Spec.ps1 tells these apart).
    param([string]$Text, [string]$Key, [string]$NoneWord)
    $v = Get-BFSpecTableValue -Text $Text -Key $Key
    if ($null -eq $v) { return $null }
    if ($v.Contains($script:BFWord.Backtick)) { return $null }
    $paths = @([regex]::Matches($v, '`([^`]+)`') | ForEach-Object { $_.Groups[1].Value } | Where-Object { $_.Trim() -ne $NoneWord })
    if ($paths.Count -eq 0) {
        if ($v.Trim('` ') -eq $NoneWord) { return ,@() }
        return $null
    }
    return ,@($paths | ForEach-Object { (($_ -replace '\\', '/').Trim().TrimEnd('/') + '/').ToLowerInvariant() })
}

function Test-BFFolderOverlap {
    # Returns the overlapping pairs between two folder lists (prefix match in either direction).
    param([string[]]$A, [string[]]$B)
    $pairs = @()
    foreach ($x in $A) { foreach ($y in $B) {
        if ($x.StartsWith($y) -or $y.StartsWith($x)) { $pairs += "$x <-> $y" }
    } }
    return $pairs
}
