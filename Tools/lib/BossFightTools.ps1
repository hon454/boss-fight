# Shared helpers for the BossFight workspace scripts.
# Dot-source this file: . "$PSScriptRoot\lib\BossFightTools.ps1"
# Works on Windows PowerShell 5.1 and PowerShell 7. Keep this file ASCII.
#
# Layout rules (docs/developing/workspaces.md):
#   <Main>              main workspace, always on main, editor port 8000
#   <Main>WorkTree<N>   work worktree N, editor port 8000 + N
#   <Shared>            shared folder outside the repository: BOSSFIGHT_SHARED, or BossFightShared beside the workspace

Set-StrictMode -Version 2.0

$script:BFBasePort = 8000
$script:BFUtf8NoBom = New-Object System.Text.UTF8Encoding($false)
# Paths an open editor reads. A branch switch that changes one of them needs the editor closed.
$script:BFEditorPaths = @('Content', 'Config', 'Source', 'Plugins', 'BossFight.uproject')

# Windows PowerShell 5.1 writes stdout and stderr in the console code page (CP949 here), which mangles the
# Korean words in messages. The scripts print UTF-8, like git and SessionStart.ps1.
try { [Console]::OutputEncoding = $script:BFUtf8NoBom } catch { }

# Korean words the scripts match in documents. Escaped so this file stays ASCII.
$script:BFWord = @{
    Status       = [regex]::Unescape('\uC0C1\uD0DC')                                  # status row
    AssetFolders = [regex]::Unescape('\uAC74\uB4DC\uB9B4 \uC5D0\uC14B \uD3F4\uB354')  # asset folders row
    None         = [regex]::Unescape('\uC5C6\uC74C')                                  # none
    Inbox        = [regex]::Unescape('\uC218\uC2E0\uD568')                            # docs/inbox.md heading
    Backtick     = [regex]::Unescape('\uBC31\uD2F1')                                  # word in the TEMPLATE guidance
    Deferred     = [regex]::Unescape('\uBBF8\uB8F8')                                  # deferred (worklist status)
    Decisions    = [regex]::Unescape('\uACB0\uC815')                                  # docs/needs-human.md heading
    Approvals    = [regex]::Unescape('\uC2B9\uC778')                                  # docs/needs-human.md heading
}

function Get-BFSharedRoot {
    # The default comes from where this file is, not from the current folder: <workspace>\Tools\lib, and then beside the workspace.
    # The same default is in SourceArt/Authoring/shared_sources.py.
    if ($env:BOSSFIGHT_SHARED) { return $env:BOSSFIGHT_SHARED }
    return [System.IO.Path]::GetFullPath("$PSScriptRoot\..\..\..\BossFightShared")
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

function Get-BFSoundArgs {
    # The editor arguments of the sound switches (Source/BossFightTuning/BFSoundSwitches.h). The speaker is off by default.
    param([switch]$Speaker, [ValidateSet('All', 'BGM', 'SFX', 'None')][string]$GameSound = 'All')
    $result = @()
    if (-not $Speaker) { $result += '-BFSpeaker=0' }
    if ($GameSound -in @('SFX', 'None')) { $result += '-BFBGM=0' }
    if ($GameSound -in @('BGM', 'None')) { $result += '-BFSFX=0' }
    return , $result
}

function Get-BFEngineRoot {
    param([string]$Project, [string]$Override)
    if ($Override) { return (ConvertTo-BFPath $Override) }
    if ($env:BOSSFIGHT_UE_ROOT) { return (ConvertTo-BFPath $env:BOSSFIGHT_UE_ROOT) }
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
    throw "Could not find engine '$assoc'. Pass -EngineRoot or set BOSSFIGHT_UE_ROOT."
}

function Test-BFProcessAlive([int]$ProcessId) {
    # Windows PowerShell 5.1 still returns an exited process that is held open, with HasExited set. PowerShell 7 does not return it.
    $live = Get-Process -Id $ProcessId -ErrorAction SilentlyContinue
    return [bool]($live -and -not $live.HasExited)
}

function Get-BFEditorProcesses {
    # Unreal Editor processes whose command line opens exactly this .uproject.
    param([string]$Project)
    $want = (ConvertTo-BFPath $Project).ToLowerInvariant()
    $procs = @(Get-CimInstance Win32_Process -Filter "Name='UnrealEditor.exe' OR Name='UnrealEditor-Cmd.exe'" -ErrorAction SilentlyContinue)
    $hits = @()
    foreach ($p in $procs) {
        if (-not $p.CommandLine) { continue }
        # An exited process stays in the WMI list while a driver still holds one of its threads. It is no open editor.
        if (-not (Test-BFProcessAlive $p.ProcessId)) { continue }
        foreach ($m in [regex]::Matches($p.CommandLine, '"([^"]+\.uproject)"|(\S+\.uproject)')) {
            $raw = $m.Groups[1].Value
            if (-not $raw) { $raw = $m.Groups[2].Value }
            try { $norm = (ConvertTo-BFPath $raw).ToLowerInvariant() } catch { continue }
            if ($norm -eq $want) { $hits += $p; break }
        }
    }
    return $hits
}

function Get-BFEditorFileChanges {
    # Files an open editor reads (Content, Config, Source, Plugins, BossFight.uproject) that differ between two commits.
    # A branch switch that changes none of them is safe with the worktree's editor open: the editor keeps what it loaded,
    # so it is left open.
    # When Content is a submodule, git names only 'Content'. The files that differ between the two Content commits stand in
    # for it. They are read from the clones of $Repo and of the main workspace. When neither holds both commits, 'Content' stays.
    param([string]$Repo, [string]$From, [string]$To)
    $files = @(Invoke-BFGit -Repo $Repo -GitArgs (@('diff', '--name-only', $From, $To, '--') + $script:BFEditorPaths))
    if ($files -cnotcontains 'Content') { return $files }
    $a = Get-BFContentPin -Repo $Repo -Commit $From
    $b = Get-BFContentPin -Repo $Repo -Commit $To
    if (-not $a -or -not $b -or -not (Test-BFContentClone -Workspace $Repo)) { return $files }
    $main = @(Get-BFWorktrees -Repo $Repo)[0].Path
    $inside = @(Invoke-BFContentGit -Workspace $Repo -Also $main -GitArgs @('diff', '--name-only', $a, $b) -AllowFail)
    if ($global:BFLastGitExit -ne 0) { return $files }
    return @(@($files | Where-Object { $_ -cne 'Content' }) + @($inside | ForEach-Object { 'Content/' + $_ }))
}

function Get-BFShippingChanges {
    # Files a branch changed since it left $Target that can break the Shipping compile: Source/ and BossFight.uproject,
    # without documents. Run-Tests.ps1 compiles Shipping when there are any, and Merge-Item.ps1 then asks for that result.
    param([string]$Repo, [string]$Target, [string]$Head)
    $base = @(Invoke-BFGit -Repo $Repo -GitArgs @('merge-base', "refs/heads/$Target", $Head))[0]
    return @(Invoke-BFGit -Repo $Repo -GitArgs @('diff', '--name-only', '--no-renames', $base, $Head, '--', 'Source', 'BossFight.uproject') |
        Where-Object { -not $_.EndsWith('.md') })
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

function Get-BFRecordingLockFiles {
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

function Get-BFRecordingLockLine {
    # The one line a capture lock holds: "<session> | <workspace> | <local time> | pid <PID of the capturing editor>".
    param([string]$Session, [string]$Workspace, [int]$ProcessId)
    return ('{0} | {1} | {2} | pid {3}' -f $Session, $Workspace, (Get-Date -Format s), $ProcessId)
}

function Get-BFRecordingLockPath {
    # The capture lock that the scripts here take. Makes its folder, which a new shared folder does not have.
    $notes = Join-Path (Get-BFSharedRoot) 'Notes'
    $null = New-Item -ItemType Directory -Force $notes
    return (Join-Path $notes 'RECORDING.lock')
}

function Get-BFRecordingLocks {
    # Live capture locks. A lock whose "pid <N>" names a process that has ended, or a process that started after the
    # lock was written (the PID was reused), is stale: it is deleted and left out, with a note on the host.
    # A lock without a PID (older format, or written by hand) is kept: nothing proves it stale.
    $live = @()
    foreach ($l in @(Get-BFRecordingLockFiles)) {
        $text = (Get-Content -Raw -Path $l.FullName -ErrorAction SilentlyContinue)
        if ($null -eq $text) { $text = '' }
        $m = [regex]::Match($text, '(?i)\bpid\s*[:=]?\s*(\d+)')
        if (-not $m.Success) { $live += $l; continue }
        $lockPid = [int]$m.Groups[1].Value
        $proc = Get-Process -Id $lockPid -ErrorAction SilentlyContinue
        $stale = $null
        if (-not $proc) {
            $stale = "PID $lockPid has ended"
        } else {
            $started = $null
            try { $started = $proc.StartTime } catch { $started = $null }
            if ($started -and $started -gt $l.LastWriteTime.AddSeconds(5)) {
                $stale = ("PID {0} is a newer process ({1}, started {2:s})" -f $lockPid, $proc.ProcessName, $started)
            }
        }
        if ($stale) {
            try {
                Remove-Item -LiteralPath $l.FullName -ErrorAction Stop
                Write-Host ("Removed a stale capture lock {0}: {1}" -f $l.FullName, $stale)
            } catch {
                Write-Host ("Stale capture lock {0} ({1}) could not be removed: {2}" -f $l.FullName, $stale, $_.Exception.Message)
            }
            continue
        }
        $live += $l
    }
    return $live
}

function Read-BFUtf8 {
    param([string]$Path)
    return [System.IO.File]::ReadAllText($Path, [System.Text.Encoding]::UTF8)
}

function Get-BFItemId {
    # Accepts 'Q-012', 'q-12' or 'item/Q-012'. Returns 'Q-012'. Throws on anything else.
    param([string]$Item)
    $v = ($Item -replace '^refs/heads/', '') -replace '^item/', ''
    if ($v -notmatch '^[Qq]-(\d{1,4})$') { throw "'$Item' is not an item ID (Q-NNN)." }
    return ('Q-{0:D3}' -f [int]$Matches[1])
}

function Resolve-BFWorktree {
    # Finds a worktree of $Repo by folder name ('BossFightWorkTree1') or by path. Returns the Get-BFWorktrees object or $null.
    # A bare name is matched against worktree names, never resolved against the current directory.
    param([string]$Repo, [string]$Worktree)
    $all = Get-BFWorktrees -Repo $Repo
    $hit = $all | Where-Object { $_.Name -ieq $Worktree } | Select-Object -First 1
    if ($hit) { return $hit }
    if ($Worktree -match '[\\/:]') {
        $want = ConvertTo-BFPath $Worktree
        return ($all | Where-Object { $_.Path -ieq $want } | Select-Object -First 1)
    }
    return $null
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
    # still holds the TEMPLATE guidance, or has no backticked folder (Assign-Item.ps1 tells these apart).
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

function Get-BFGitDirOperations {
    # Returns the operations in progress in one worktree's git dir: Op (rebase, bisect, merge, cherry-pick,
    # revert) and Branch (the branch the operation holds, short name, or $null).
    # During a rebase or bisect git worktree list shows the worktree as detached, but git branch -D still
    # refuses to delete the branch being rebased or bisected. Release-Item.ps1 refuses the same way.
    param([string]$GitDir)
    $ops = @()
    foreach ($d in @('rebase-merge', 'rebase-apply')) {
        $dir = Join-Path $GitDir $d
        if (Test-Path -LiteralPath $dir) {
            $b = $null
            $hn = Join-Path $dir 'head-name'
            if (Test-Path -LiteralPath $hn) {
                $v = ([System.IO.File]::ReadAllText($hn)).Trim()
                if ($v.StartsWith('refs/heads/')) { $b = $v.Substring(11) }
            }
            $ops += [pscustomobject]@{ Op = 'rebase'; Branch = $b }
        }
    }
    $bs = Join-Path $GitDir 'BISECT_START'
    if (Test-Path -LiteralPath $bs) {
        $v = ([System.IO.File]::ReadAllText($bs)).Trim() -replace '^refs/heads/', ''
        $ops += [pscustomobject]@{ Op = 'bisect'; Branch = $v }
    }
    foreach ($pair in @(@('MERGE_HEAD', 'merge'), @('CHERRY_PICK_HEAD', 'cherry-pick'), @('REVERT_HEAD', 'revert'))) {
        if (Test-Path -LiteralPath (Join-Path $GitDir $pair[0])) { $ops += [pscustomobject]@{ Op = $pair[1]; Branch = $null } }
    }
    return ,$ops
}

function Get-BFBranchOperationHolders {
    # Returns one line per worktree whose rebase or bisect holds refs/heads/$Branch, and per operation in
    # progress in a worktree that has $Branch checked out. Reads the git dirs under the common dir, so a
    # worktree whose folder is gone is still seen.
    param([string]$CommonDir, [string]$Branch, [string[]]$CheckedOutGitDirs = @())
    $dirs = @($CommonDir)
    $wtRoot = Join-Path $CommonDir 'worktrees'
    if (Test-Path -LiteralPath $wtRoot) { $dirs += @(Get-ChildItem -LiteralPath $wtRoot -Directory | ForEach-Object { $_.FullName }) }
    $held = @()
    foreach ($d in $dirs) {
        $where = $d
        $gf = Join-Path $d 'gitdir'
        if ($d -ne $CommonDir -and (Test-Path -LiteralPath $gf)) { $where = Split-Path ([System.IO.File]::ReadAllText($gf)).Trim() -Parent }
        $mine = @($CheckedOutGitDirs | Where-Object { (ConvertTo-BFPath $_) -ieq (ConvertTo-BFPath $d) }).Count -gt 0
        foreach ($o in (Get-BFGitDirOperations -GitDir $d)) {
            # Any letter case: on Windows both names are the same branch.
            if ($o.Branch -ieq $Branch -or $mine) { $held += ("a {0} is in progress in {1}" -f $o.Op, $where) }
        }
    }
    return ,$held
}

function Split-BFChunks {
    # Splits a list into chunks so that a git command line stays short.
    param([string[]]$Items, [int]$Size = 80)
    $chunks = @()
    for ($i = 0; $i -lt $Items.Count; $i += $Size) {
        $chunks += ,@($Items[$i..([Math]::Min($i + $Size, $Items.Count) - 1)])
    }
    # The comma keeps a single chunk from being unrolled into its items.
    return ,$chunks
}

function Get-BFBranchContainment {
    # Decides whether everything a branch changed is on $Target (docs/developing/workspaces.md, "Release").
    # Contained when either holds:
    #   A. the branch tip is an ancestor of $Target;
    #   B. for every path the branch changed between the merge base and its tip, the branch's final state of
    #      that path (mode and blob, or "deleted") equals the state at $Target's tip, or the state some commit
    #      in base..$Target wrote to that path.
    # Anything else is not contained. A path git prints quoted (control characters) cannot be checked and
    # counts as not contained. Returns Contained, Reason, Base, Tip, Changed, Missing ("<state> <path>"),
    # Commits (branch commits that touch a missing path).
    # $Target is a branch name. Git is always given refs/heads/$Target, so a tag of the same name cannot stand in.
    param([string]$Repo, [string]$Branch, [string]$Target)
    $r = [ordered]@{ Contained = $false; Reason = ''; Base = $null; Tip = $null; Changed = 0; Missing = @(); Commits = @() }
    $ref = "refs/heads/$Branch"
    $tref = "refs/heads/$Target"
    $r.Tip = @(Invoke-BFGit -Repo $Repo -GitArgs @('rev-parse', $ref))[0]
    $null = Invoke-BFGit -Repo $Repo -GitArgs @('merge-base', '--is-ancestor', $ref, $tref) -AllowFail
    if ($global:BFLastGitExit -eq 0) {
        $r.Contained = $true; $r.Reason = "A: the branch tip is an ancestor of $Target"
        return [pscustomobject]$r
    }
    if ($global:BFLastGitExit -ne 1) { throw "git merge-base --is-ancestor failed: $global:BFLastGitError" }
    $base = @(Invoke-BFGit -Repo $Repo -GitArgs @('merge-base', $tref, $ref) -AllowFail)
    if ($global:BFLastGitExit -ne 0 -or $base.Count -eq 0) {
        $r.Reason = "the branch and $Target have no merge base"
        $r.Commits = @(Invoke-BFGit -Repo $Repo -GitArgs @('log', '--oneline', '--no-decorate', '-n', '20', $ref))
        return [pscustomobject]$r
    }
    $r.Base = $base[0]

    # The branch's final state of each path it changed. Paths are case-sensitive in git, so both tables compare
    # keys ordinally: a rename that only changes case is two paths (a PowerShell @{} would merge them into one).
    $want = New-Object 'System.Collections.Generic.Dictionary[string,string]' ([System.StringComparer]::Ordinal)
    $unreadable = @()
    foreach ($l in @(Invoke-BFGit -Repo $Repo -GitArgs @('diff', '--raw', '--no-renames', '--no-abbrev', $r.Base, $ref))) {
        if (-not $l.StartsWith(':')) { continue }
        $tab = $l.IndexOf("`t")
        $meta = $l.Substring(1, $tab - 1).Split(' ')
        $path = $l.Substring($tab + 1)
        if ($path.StartsWith('"')) { $unreadable += $path; continue }
        if ($meta[4].StartsWith('D')) { $want[$path] = 'deleted' } else { $want[$path] = ('{0} {1}' -f $meta[1], $meta[3]) }
    }
    $r.Changed = $want.Count + $unreadable.Count
    $open = New-Object System.Collections.ArrayList
    foreach ($k in $want.Keys) { [void]$open.Add($k) }

    # State at the tip of $Target.
    $atTip = New-Object 'System.Collections.Generic.Dictionary[string,string]' ([System.StringComparer]::Ordinal)
    foreach ($chunk in (Split-BFChunks -Items @($open))) {
        foreach ($l in @(Invoke-BFGit -Repo $Repo -GitArgs (@('ls-tree', '--full-tree', $tref, '--') + $chunk))) {
            $tab = $l.IndexOf("`t"); $meta = $l.Substring(0, $tab).Split(' ')
            $atTip[$l.Substring($tab + 1)] = ('{0} {1}' -f $meta[0], $meta[2])
        }
    }
    foreach ($p in @($open)) {
        $now = 'deleted'; if ($atTip.ContainsKey($p)) { $now = $atTip[$p] }
        if ($now -eq $want[$p]) { $open.Remove($p) }
    }

    # States that commits in base..$Target wrote (merges against each parent, -m).
    if ($open.Count -gt 0) {
        foreach ($chunk in (Split-BFChunks -Items @($open))) {
            $lines = @(Invoke-BFGit -Repo $Repo -GitArgs (@('log', '-m', '--raw', '--no-renames', '--no-abbrev', '--format=commit %H', "$($r.Base)..$tref", '--') + $chunk))
            foreach ($l in $lines) {
                if (-not $l.StartsWith(':')) { continue }
                $tab = $l.IndexOf("`t"); $meta = $l.Substring(1, $tab - 1).Split(' ')
                $p = $l.Substring($tab + 1)
                if (-not $want.ContainsKey($p)) { continue }
                $state = ('{0} {1}' -f $meta[1], $meta[3]); if ($meta[4].StartsWith('D')) { $state = 'deleted' }
                if ($state -eq $want[$p] -and $open.Contains($p)) { $open.Remove($p) }
            }
        }
    }

    if ($open.Count -eq 0 -and $unreadable.Count -eq 0) {
        $r.Contained = $true
        $r.Reason = ("B: all {0} path(s) the branch changed since {1} have the branch's final state on {2} or in its history since then" -f $r.Changed, $r.Base.Substring(0, 9), $Target)
        return [pscustomobject]$r
    }
    $sorted = @($open | Sort-Object)
    $r.Missing = @($sorted | ForEach-Object { '{0}  {1}' -f $want[$_], $_ }) + @($unreadable | ForEach-Object { "unreadable  $_" })
    $commits = @()
    foreach ($chunk in (Split-BFChunks -Items $sorted)) {
        $commits += @(Invoke-BFGit -Repo $Repo -GitArgs (@('log', '--oneline', '--no-decorate', "$($r.Base)..$ref", '--') + $chunk))
    }
    $r.Commits = @($commits | Select-Object -Unique)
    $r.Reason = ("{0} of {1} path(s) the branch changed since {2} do not have the branch's final state on {3} or in its history since then" -f $r.Missing.Count, $r.Changed, $r.Base.Substring(0, 9), $Target)
    return [pscustomobject]$r
}

. (Join-Path $PSScriptRoot 'BossFightContent.ps1')
