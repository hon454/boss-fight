# Helpers for a workspace whose Content folder is a Git submodule (docs/developing/workspaces.md).
# BossFightTools.ps1 dot-sources this file. Works on Windows PowerShell 5.1 and PowerShell 7. Keep this file ASCII.
#
# Words:
#   pin    the Content commit that a commit of the main repository points at (its gitlink)
#   clone  the Content repository of one workspace. Every worktree has its own, so a commit made in a worktree's
#          Content exists only there until another clone fetches it by path.
#   merge record   a file in the main repository's git dir while Merge-Item.ps1 moves the main workspace's Content and
#          until main points at the new commit. When it is left, that merge stopped halfway (Get-BFMergeRecord).
# Nothing here pushes or uses the network: commits move between the clones on this PC, and LFS files are read from the
# LFS folder that all clones share. No function runs reset --hard, stash, clean or git lfs prune.
# When Content is a plain folder, the scripts take none of these paths.

$script:BFContentDir = 'Content'
$script:BFContentMain = 'main'   # The branch of the main workspace's Content.

function Get-BFContentLfsRoot {
    # The LFS folder that every Content clone on this PC shares.
    if ($env:BOSSFIGHT_CONTENT_LFS) { return (ConvertTo-BFPath $env:BOSSFIGHT_CONTENT_LFS) }
    return (ConvertTo-BFPath (Join-Path (Get-BFSharedRoot) 'ContentLfs'))
}

function Test-BFContentSubmodule {
    # Is Content a submodule in this workspace? False for a plain folder.
    param([string]$Workspace)
    $lines = @(Invoke-BFGit -Repo $Workspace -GitArgs @('ls-files', '-s', '--', $script:BFContentDir))
    return (@($lines | Where-Object { $_.StartsWith('160000 ') -and $_.EndsWith("`t" + $script:BFContentDir) }).Count -gt 0)
}

function Get-BFContentPin {
    # The Content commit that $Commit of the main repository points at. $null when Content is not a submodule there.
    param([string]$Repo, [string]$Commit)
    $line = @(Invoke-BFGit -Repo $Repo -GitArgs @('ls-tree', '--full-tree', $Commit, '--', $script:BFContentDir))
    if ($line.Count -eq 1 -and $line[0] -match '^160000 commit ([0-9a-f]+)\t') { return $Matches[1] }
    return $null
}

function Test-BFContentClone {
    # Does the workspace have its own Content clone? In a folder without .git, git -C would answer for the main repository.
    param([string]$Workspace)
    $dir = Join-Path $Workspace $script:BFContentDir
    if (-not (Test-Path -LiteralPath (Join-Path $dir '.git'))) { return $false }
    $prefix = @(Invoke-BFGit -Repo $dir -GitArgs @('rev-parse', '--show-prefix') -AllowFail)
    return ($global:BFLastGitExit -eq 0 -and -not (($prefix -join '').Trim()))
}

function Get-BFContentState {
    # State of a workspace's Content. Reads only. The other fields are empty when IsSubmodule or HasClone is false.
    #   Pinned      the commit HEAD of the main repository points at     Head      the commit Content is really on
    #   Matches     Pinned equals Head                                  Branch    Content's branch, $null when detached
    #   Tracked     uncommitted changes of tracked files                Untracked untracked files, without ignored ones
    #   LfsStorage  lfs.storage of the clone                            LfsShared it is the shared folder
    #   Operations  merge, rebase and so on in progress in the clone
    #   Clean       has a clone, Matches, nothing in Tracked or Untracked
    #   Signature   text that changes when any commit or changed file name changes
    param([string]$Workspace)
    $s = [ordered]@{
        Workspace = $Workspace; Path = (Join-Path $Workspace $script:BFContentDir); IsSubmodule = $false; HasClone = $false
        Pinned = $null; Head = $null; Matches = $false; Branch = $null; Tracked = @(); Untracked = @(); Operations = @()
        LfsStorage = $null; LfsShared = $false; Clean = $false; Signature = ''
    }
    $s.IsSubmodule = Test-BFContentSubmodule -Workspace $Workspace
    if (-not $s.IsSubmodule) { return [pscustomobject]$s }
    $s.Pinned = Get-BFContentPin -Repo $Workspace -Commit 'HEAD'
    $s.HasClone = Test-BFContentClone -Workspace $Workspace
    if ($s.HasClone) {
        $s.Head = @(Invoke-BFGit -Repo $s.Path -GitArgs @('rev-parse', '--verify', '--quiet', 'HEAD') -AllowFail) | Select-Object -First 1
        $s.Matches = ($null -ne $s.Head -and $s.Head -eq $s.Pinned)
        $s.Branch = @(Invoke-BFGit -Repo $s.Path -GitArgs @('symbolic-ref', '--quiet', '--short', 'HEAD') -AllowFail) | Select-Object -First 1
        $status = @(Invoke-BFGit -Repo $s.Path -GitArgs @('status', '--porcelain', '--untracked-files=all'))
        $s.Tracked = @($status | Where-Object { -not $_.StartsWith('?? ') })
        $s.Untracked = @($status | Where-Object { $_.StartsWith('?? ') } | ForEach-Object { $_.Substring(3) })
        $gitDir = @(Invoke-BFGit -Repo $s.Path -GitArgs @('rev-parse', '--absolute-git-dir'))[0]
        $ops = Get-BFGitDirOperations -GitDir $gitDir
        $s.Operations = @($ops | ForEach-Object { $_.Op })
        $storage = @(Invoke-BFGit -Repo $s.Path -GitArgs @('config', '--type=path', '--get', 'lfs.storage') -AllowFail) | Select-Object -First 1
        if ($storage) {
            $s.LfsStorage = $storage
            if ([System.IO.Path]::IsPathRooted($storage)) { $s.LfsShared = ((ConvertTo-BFPath $storage) -ieq (Get-BFContentLfsRoot)) }
        }
    }
    $s.Clean = ($s.HasClone -and $s.Matches -and $s.Tracked.Count -eq 0 -and $s.Untracked.Count -eq 0)
    $s.Signature = (@("$($s.Pinned)", "$($s.Head)") + $s.Tracked + @($s.Untracked | ForEach-Object { "?? $_" })) -join "`n"
    return [pscustomobject]$s
}

function Get-BFContentProblems {
    # One line for each thing wrong with a Get-BFContentState result. Empty for a plain folder. The lines give the state
    # only (SessionStart.ps1 prints them). Get-BFContentGuides says what to do.
    #   -IgnoreMismatch   leaves out "Content is on another commit" (Merge-Item.ps1 judges that itself in the main workspace)
    #   -IgnoreStorage    leaves out the LFS folder (Run-Tests.ps1 only reports it)
    #   -ExpectBranch     also asks for this branch
    param($State, [switch]$IgnoreMismatch, [switch]$IgnoreStorage, [string]$ExpectBranch)
    if (-not $State.IsSubmodule) { return }
    if (-not $State.HasClone) {
        "$($State.Path) is a submodule without its own clone in this workspace"
        return
    }
    if ($State.Tracked.Count -gt 0) { "{0} has uncommitted changes: {1}" -f $State.Path, (($State.Tracked | Select-Object -First 10) -join '; ') }
    if ($State.Untracked.Count -gt 0) { "{0} has untracked files: {1}" -f $State.Path, (($State.Untracked | Select-Object -First 10) -join '; ') }
    foreach ($o in $State.Operations) { "a {0} is in progress in {1}" -f $o, $State.Path }
    if (-not $State.Matches -and -not $IgnoreMismatch) {
        "{0} is on {1}, but {2} points at {3}" -f $State.Path, (Format-BFHash $State.Head), $State.Workspace, (Format-BFHash $State.Pinned)
    }
    if (-not $State.LfsShared -and -not $IgnoreStorage) {
        $has = if ($State.LfsStorage) { "'$($State.LfsStorage)'" } else { 'not set' }
        "lfs.storage of {0} is {1}, not the shared folder {2}" -f $State.Path, $has, (Get-BFContentLfsRoot)
    }
    if ($ExpectBranch -and $State.Branch -cne $ExpectBranch) {
        $on = if ($State.Branch) { "on branch '$($State.Branch)'" } else { 'detached' }
        "{0} is {1}, not on '{2}'" -f $State.Path, $on, $ExpectBranch
    }
}

function Format-BFHash([string]$Hash) {
    if (-not $Hash) { return '(none)' }
    if ($Hash.Length -gt 9) { return $Hash.Substring(0, 9) }
    return $Hash
}

function Format-BFArg([string]$Path) {
    # A path as it goes into a command that a message gives: in quotes when a shell would split or read it.
    if ($Path -match '^[\w:\\/.\-]+$') { return $Path }
    return ('"{0}"' -f $Path)
}

function Get-BFContentConfigProblems {
    # Settings the main repository needs while Content is a submodule. Set-ContentConfig.ps1 writes them.
    param([string]$Repo)
    $recurse = @(Invoke-BFGit -Repo $Repo -GitArgs @('config', '--type=bool', '--get', 'submodule.recurse') -AllowFail) -join ''
    if ($recurse -ne 'true') { 'submodule.recurse is not true' }
    $push = @(Invoke-BFGit -Repo $Repo -GitArgs @('config', '--get', 'push.recurseSubmodules') -AllowFail) -join ''
    if ($push -ne 'check') { 'push.recurseSubmodules is not check' }
}

function Get-BFContentWorkspaceProblems {
    # Everything Check-Content.ps1 and SessionStart.ps1 report for one workspace. $Info comes from Get-BFWorkspace.
    param($Info, $State)
    if (-not $State.IsSubmodule) { return }
    $expect = if ($Info.IsMain) { $script:BFContentMain } else { $Info.Branch }
    Get-BFContentProblems -State $State -ExpectBranch $expect
    Get-BFContentConfigProblems -Repo $Info.Root
}

function Get-BFContentDirection {
    # Where $Head stands against $Pin: same, ahead, behind, diverged, or unknown when a commit is in neither clone.
    param([string]$Workspace, [string]$Also, [string]$Head, [string]$Pin)
    if ($Head -and $Head -eq $Pin) { return 'same' }
    foreach ($c in $Head, $Pin) {
        if (-not $c) { return 'unknown' }
        $null = Invoke-BFContentGit -Workspace $Workspace -Also $Also -GitArgs @('cat-file', '-e', ($c + '^{commit}')) -AllowFail
        if ($global:BFLastGitExit -ne 0) { return 'unknown' }
    }
    if (Test-BFContentAncestor -Workspace $Workspace -Also $Also -Commit $Pin -Of $Head) { return 'ahead' }
    if (Test-BFContentAncestor -Workspace $Workspace -Also $Also -Commit $Head -Of $Pin) { return 'behind' }
    return 'diverged'
}

function Get-BFContentGuides {
    # What to do about the branch and the commit of a Get-BFContentState result, one line for each step. The right step
    # depends on the direction: committing the pointer is right only for a worktree whose Content is ahead. In the main
    # workspace it would land an item's assets without Merge-Item.ps1, and from a Content that is behind it would put the
    # pointer back. Only Check-Content.ps1 and Merge-Item.ps1 print these lines.
    #   -ExpectBranch  main in the main workspace, the worktree's own branch, empty for a free worktree
    #   -Record        the merge record that is not old (Get-BFMergeRecord). Its own steps come from Get-BFMergeRecordGuide.
    param($State, [string]$MainWorkspace, [string]$ExpectBranch, $Record)
    if (-not $State.IsSubmodule -or -not $State.HasClone -or -not $State.Head) { return }
    $isMain = ($State.Workspace -ieq $MainWorkspace)
    $git = "git -C $(Format-BFArg $State.Path)"
    $again = 'Then run Tools\Check-Content.ps1 again.'

    if ($ExpectBranch -and $State.Branch -cne $ExpectBranch) {
        $tip = Get-BFContentBranchTip -Workspace $State.Workspace -Branch $ExpectBranch
        if (-not $tip) { "Make the branch: $git switch -c $ExpectBranch. $again"; return }
        $extra = (-not $State.Branch -and -not (Test-BFContentAncestor -Workspace $State.Workspace -Commit $State.Head -Of $tip))
        if (-not $extra) { "Put Content on its branch: $git switch $ExpectBranch. $again" }
        elseif ($isMain) { "Commit $($State.Head) is not on ${ExpectBranch}. Find out what it is first. Then: $git switch $ExpectBranch. $again" }
        else {
            $ff = if (Test-BFContentAncestor -Workspace $State.Workspace -Commit $tip -Of $State.Head) { '--ff-only ' } else { '' }
            "Put Content on its branch and take the commit along: $git switch $ExpectBranch, then $git merge $ff$($State.Head). $again"
        }
        if ($isMain -and $Record) { "After that: $(Get-BFMergeRecordGuide $Record)" }
        return
    }

    $direction = Get-BFContentDirection -Workspace $State.Workspace -Also $MainWorkspace -Head $State.Head -Pin $State.Pinned
    if ($direction -eq 'same') { return }
    if ($direction -eq 'unknown') { "Commit $($State.Pinned) is in neither this clone nor the main workspace's. Find the workspace whose Content has it."; return }
    if ($isMain) {
        if ($direction -eq 'behind') { "Move Content to the commit that is pointed at: $git merge --ff-only $($State.Pinned)"; return }
        if ($direction -eq 'ahead' -and $Record) { Get-BFMergeRecordGuide $Record }
        else { "Nobody knows who moved Content there. Look at $git log --left-right $($State.Pinned)...$($State.Head) and ask the user. When it was a merge that stopped, docs/developing/workspaces.md says how to write its record again." }
        'Do not commit the Content pointer by hand. Until this is settled, name the paths of every commit on main (git commit -- <path>): git commit -a and git add -A take the pointer along.'
        return
    }
    if (-not (Test-BFContentCommit -Workspace $State.Workspace -Commit $State.Pinned)) { "Get the commit first: $git fetch $(Format-BFArg (Join-Path $MainWorkspace $script:BFContentDir)) $script:BFContentMain" }
    if (-not $ExpectBranch) {
        if ($direction -ne 'behind') { "This worktree is free, so commit $($State.Head) belongs to no item. If it is needed, keep it on a branch: $git branch <name> $($State.Head)" }
        "Move Content to the commit that is pointed at: $git switch --detach $($State.Pinned)"
        return
    }
    if ($direction -eq 'behind') { "Move Content to the commit that is pointed at: $git merge --ff-only $($State.Pinned)"; return }
    if ($direction -eq 'diverged') { "Content and the pointer each have commits that the other lacks: $git merge $($State.Pinned)" }
    "Commit the new Content pointer: git -C $(Format-BFArg $State.Workspace) add Content, then git -C $(Format-BFArg $State.Workspace) commit"
}

function Get-BFContentStand {
    # One sentence with where a workspace's Content really is. For messages after a step that failed.
    param([string]$Workspace)
    $s = Get-BFContentState -Workspace $Workspace
    $text = "{0} is on {1} ({2}), with {3} changed and {4} untracked file(s)." -f $s.Path, (Format-BFHash $s.Head), $(if ($s.Branch) { $s.Branch } else { 'detached' }), $s.Tracked.Count, $s.Untracked.Count
    if ($s.Tracked.Count -gt 0 -or $s.Untracked.Count -gt 0) { $text += ' The step that failed left them. Do not reset without asking the user.' }
    return $text
}

function Get-BFMergeRecordPath {
    param([string]$MainWorkspace)
    $dir = @(Invoke-BFGit -Repo $MainWorkspace -GitArgs @('rev-parse', '--path-format=absolute', '--git-common-dir'))[0]
    return (Join-Path (ConvertTo-BFPath $dir) 'bossfight-merge-content.json')
}

function Get-BFMergeRecord {
    # The merge record, or $null. Reads only. Fields: Path, Item, Branch, From (the pin before the move), To, Started, and
    #   State  stopped     the main workspace's Content holds a commit that $TargetBranch does not point at. Its HEAD and its
    #                      branch main both count: git submodule update takes HEAD back and leaves the branch.
    #          pointer     $TargetBranch points at Content of the item, but the branch has not landed: somebody committed the
    #                      pointer by hand, and the assets are there without the code.
    #          undone      as pointer, and after that every file of the item was put back as it was before the merge. The branch
    #                      is still there. The item's Content commit stays in the history of main's Content, so git would drop
    #                      the assets when the branch takes main's Content in. The branch must be released.
    #          leftover    the merge ended and the branch was not deleted, and after that files of the item were changed. Nothing is
    #                      lost. The branch must be released, because new work on it could not be told from an undone merge.
    #          partly      as pointer, and after that files of the item were changed, but never all of them put back.
    #          unreadable  Item and Branch are '(unreadable)', so that no item takes the record for its own.
    #          ended       the merge ended, or the branch is gone.
    #          unmoved     no new commit of the item is in the history of what $TargetBranch points at.
    #   Live   all but the last two. Those are old records.
    param([string]$MainWorkspace, [string]$TargetBranch = 'main')
    $path = Get-BFMergeRecordPath -MainWorkspace $MainWorkspace
    if (-not (Test-Path -LiteralPath $path)) { return $null }
    $r = [ordered]@{ Path = $path; Item = '(unreadable)'; Branch = '(unreadable)'; From = $null; To = $null; Started = $null; State = 'unreadable'; Live = $true }
    try {
        $v = @{ item = $null; branch = $null; from = $null; to = $null; started = $null }
        foreach ($p in (Read-BFUtf8 $path | ConvertFrom-Json).PSObject.Properties) { $v[$p.Name] = $p.Value }
        # All four or nothing: a record that says only half must not look like the item's own.
        if ($v.item -and $v.branch -and $v.from -and $v.to) {
            $r.Item = $v.item; $r.Branch = $v.branch; $r.From = $v.from; $r.To = $v.to
            # PowerShell 7 reads the time as a date.
            $r.Started = if ($v.started -is [datetime]) { $v.started.ToString('s') } else { $v.started }
        }
    } catch { }
    if ($r.To) { $r.State = Get-BFMergeRecordState -MainWorkspace $MainWorkspace -TargetBranch $TargetBranch -Branch $r.Branch -From $r.From -To $r.To }
    $r.Live = (@('ended', 'unmoved') -notcontains $r.State)
    return [pscustomobject]$r
}

function Get-BFMergeRecordState {
    param([string]$MainWorkspace, [string]$TargetBranch, [string]$Branch, [string]$From, [string]$To)
    $pin = Get-BFContentPin -Repo $MainWorkspace -Commit "refs/heads/$TargetBranch"
    if (-not $pin -or -not (Test-BFContentClone -Workspace $MainWorkspace)) { return 'stopped' }
    $head = Invoke-BFContentGit -Workspace $MainWorkspace -GitArgs @('rev-parse', '--verify', '--quiet', 'HEAD') -AllowFail | Select-Object -First 1
    $settled = ($head -eq $pin -and (Get-BFContentBranchTip -Workspace $MainWorkspace -Branch $script:BFContentMain) -eq $pin)
    # The newest commit of the item that is in the history of the pin. It is older than $To when the item stopped twice and the
    # pointer was committed in between.
    $landed = Invoke-BFContentGit -Workspace $MainWorkspace -GitArgs @('merge-base', $To, $pin) -AllowFail | Select-Object -First 1
    if ($landed -ne $To -and -not $settled) { return 'stopped' }
    if (-not $landed -or ($landed -ne $To -and (Test-BFContentAncestor -Workspace $MainWorkspace -Commit $landed -Of $From))) { return 'unmoved' }
    $null = Invoke-BFGit -Repo $MainWorkspace -GitArgs @('show-ref', '--verify', '--quiet', "refs/heads/$Branch") -AllowFail
    if ($global:BFLastGitExit -ne 0) { return 'ended' }
    $contained = (Get-BFBranchContainment -Repo $MainWorkspace -Branch $Branch -Target $TargetBranch).Contained
    # The files that the merge moved. No other item can land while the record is live, so what changed them later is an undo or
    # a commit by hand. When $From is not in the clone they are not known, and any later commit counts.
    $changed = ($landed -ne $pin)
    $files = $null
    if ($changed -and (Test-BFContentCommit -Workspace $MainWorkspace -Commit $From)) {
        $files = New-Object 'System.Collections.Generic.HashSet[string]'
        foreach ($p in Get-BFContentChanges -Workspace $MainWorkspace -From $From -To $landed) { [void]$files.Add($p) }
        $changed = (@(Get-BFContentChanges -Workspace $MainWorkspace -From $landed -To $pin | Where-Object { $files.Contains($_) }).Count -gt 0)
    }
    if (-not $changed) { if ($contained) { return 'ended' } else { return 'pointer' } }
    if ($files) {
        # Every commit since then, not only the last one: after an undo somebody can change the same files again.
        foreach ($c in Invoke-BFContentGit -Workspace $MainWorkspace -GitArgs @('rev-list', '--ancestry-path', "$landed..$pin")) {
            if (@(Get-BFContentChanges -Workspace $MainWorkspace -From $From -To $c | Where-Object { $files.Contains($_) }).Count -eq 0) { return 'undone' }
        }
    }
    # All that the branch has was on $TargetBranch once, so nothing is left to finish.
    if ($contained) { return 'leftover' }
    return 'partly'
}

function Get-BFContentPinTimes {
    # The Content commits that the commits of a git log point at, newest first: commit -> the earliest commit time.
    param([string]$Repo, [string[]]$LogArgs)
    $times = [ordered]@{}
    $time = [long]0
    # -m, or git shows no change for a merge commit.
    foreach ($line in Invoke-BFGit -Repo $Repo -GitArgs (@('log', '-m', '--raw', '--no-abbrev', '--no-renames', '--format=@%ct') + $LogArgs + @('--', $script:BFContentDir))) {
        if ($line -match '^@(\d+)$') { $time = [long]$Matches[1] }
        elseif ($line -match '^:\d+ 160000 [0-9a-f]+ ([0-9a-f]+) \S+\t' -and (-not $times.Contains($Matches[1]) -or $times[$Matches[1]] -gt $time)) { $times[$Matches[1]] = $time }
    }
    return $times
}

function Get-BFContentStranded {
    # For a branch without a live merge record: its newest own Content commit that is in the history of what the target branch
    # points at, or $null. The branch has not landed, so a merge of it moved Content there and was undone or lost its record. When
    # the branch takes the target's Content in then, git sees its assets as older and drops them.
    # Own means that the branch pointed at the commit before the target branch did. What the branch took in from the target, it
    # pointed at later. Only commits and their times are read, no paths and no files.
    param([string]$MainWorkspace, [string]$TargetBranch, [string]$Branch)
    $pin = Get-BFContentPin -Repo $MainWorkspace -Commit "refs/heads/$TargetBranch"
    if (-not $pin -or -not (Test-BFContentClone -Workspace $MainWorkspace)) { return $null }
    $mine = Get-BFContentPinTimes -Repo $MainWorkspace -LogArgs @("refs/heads/$Branch", "^refs/heads/$TargetBranch")
    $old = @($mine.Keys | Where-Object { $_ -ne $pin -and (Test-BFContentAncestor -Workspace $MainWorkspace -Commit $_ -Of $pin) })
    if ($old.Count -eq 0) { return $null }
    $theirs = Get-BFContentPinTimes -Repo $MainWorkspace -LogArgs @('--first-parent', "refs/heads/$TargetBranch")
    return ($old | Where-Object { -not $theirs.Contains($_) -or $theirs[$_] -gt $mine[$_] } | Select-Object -First 1)
}

function Get-BFContentChanges {
    # Paths that differ between two Content commits.
    param([string]$Workspace, [string]$Also, [string]$From, [string]$To)
    return @(Invoke-BFContentGit -Workspace $Workspace -Also $Also -GitArgs @('diff', '--name-only', '--no-renames', $From, $To))
}

function Get-BFMergeRecordText($Record) {
    # What a live record says, as a state.
    if ($Record.State -eq 'unreadable') { return "a merge stopped halfway and its record cannot be read ($($Record.Path))" }
    if ($Record.State -eq 'pointer') { return "the Content of $($Record.Branch) is on main without the merge of that branch (record $($Record.Path))" }
    if ($Record.State -eq 'undone') { return "the merge of $($Record.Branch) was undone, and that branch is still there (record $($Record.Path))" }
    if ($Record.State -eq 'leftover') { return "the merge of $($Record.Branch) ended, and that branch is still there (record $($Record.Path))" }
    if ($Record.State -eq 'partly') { return "the Content of $($Record.Branch) is on main without the merge of that branch, and files of it were changed there later (record $($Record.Path))" }
    return "the merge of $($Record.Branch) stopped halfway (record $($Record.Path))"
}

function Get-BFMergeRecordGuide($Record) {
    # What to do about a live record, in one line. Undoing is only for an item that is given up.
    $giveUp = 'Only when the item is given up: undo its merge first, in the order of docs/developing/workspaces.md, and release it after that.'
    if ($Record.State -eq 'unreadable') { return "Look at what $($Record.Path) says and ask the user which merge it was. Do not delete the file before that. docs/developing/workspaces.md says how to write it again." }
    if ($Record.State -eq 'undone') { return "Release that branch: Tools\Release-Item.ps1 -Item $($Record.Item) -DiscardUnmerged. Until then no item is merged. To land the item after all, assign it again after that and bring its code and its assets back, in the order of docs/developing/workspaces.md." }
    if ($Record.State -eq 'leftover') { return "Everything of that branch was merged. Release it: Tools\Release-Item.ps1 -Item $($Record.Item). Until then no item is merged." }
    if ($Record.State -eq 'partly') { return "Neither merge nor release it now. Ask the user, then put every file of Content back as it was in $($Record.From): the order for undoing a merge is in docs/developing/workspaces.md. Release the branch after that." }
    if ($Record.State -eq 'pointer') { return "Somebody committed the Content pointer by hand. Merge main into $($Record.Branch) in its worktree, test, then run Tools\Merge-Item.ps1 -Item $($Record.Item). $giveUp" }
    return "The merge of $($Record.Branch) stopped halfway. Run Tools\Merge-Item.ps1 -Item $($Record.Item) again. $giveUp"
}

function Get-BFMergeLock {
    # The lock file of Merge-Item.ps1 and Release-Item.ps1: $null when there is none, else Text (a state) and Running. Running is
    # false when the process that wrote the lock is gone: no process has its number, or one that started after the lock was
    # written. A lock that does not name a process counts as running.
    param([string]$MainWorkspace)
    $lock = Join-Path (Split-Path (Get-BFMergeRecordPath -MainWorkspace $MainWorkspace) -Parent) 'bossfight-merge.lock'
    if (-not (Test-Path -LiteralPath $lock)) { return $null }
    $says = ("$(Get-Content -Raw -LiteralPath $lock -ErrorAction SilentlyContinue)" -replace '\s+', ' ').Trim()
    $running = $true
    if ($says -match '^(\S+) .* pid (\d+)$') {
        $written = [datetime]::MinValue
        $dated = [datetime]::TryParseExact($Matches[1], 's', [Globalization.CultureInfo]::InvariantCulture, 'None', [ref]$written)
        $p = Get-Process -Id $Matches[2] -ErrorAction SilentlyContinue
        if (-not $p) { $running = $false }
        # The time in the lock has whole seconds. Windows hides the start time of some processes.
        elseif ($dated) { try { $running = ($p.StartTime -le $written.AddSeconds(2)) } catch { } }
    }
    $text = if ($running) { 'a merge or a release is running (lock {0}: {1})' } else { 'a merge or a release ended without deleting its lock (lock {0}: {1}; that process is gone)' }
    return [pscustomobject]@{ Running = $running; Text = ($text -f $lock, $says) }
}

function Write-BFMergeRecord {
    param([string]$MainWorkspace, [string]$Item, [string]$Branch, [string]$From, [string]$To)
    $json = [ordered]@{ item = $Item; branch = $Branch; from = $From; to = $To; started = (Get-Date -Format s) } | ConvertTo-Json
    [System.IO.File]::WriteAllText((Get-BFMergeRecordPath -MainWorkspace $MainWorkspace), $json, $script:BFUtf8NoBom)
}

function Resolve-BFMergeRecord {
    # For a script that holds the merge lock: returns a live record, else $null. Deletes an old record and says so. -DryRun
    # deletes nothing.
    param([string]$MainWorkspace, [string]$TargetBranch, [switch]$DryRun)
    $r = Get-BFMergeRecord -MainWorkspace $MainWorkspace -TargetBranch $TargetBranch
    if (-not $r -or $r.Live) { return $r }
    $done = if ($DryRun) { 'A real run deletes it' } else { 'Deleted it' }
    if (-not $DryRun) { Remove-Item -LiteralPath $r.Path }
    $why = if ($r.State -eq 'ended') { 'that merge ended, or its branch is gone' } else { "$TargetBranch has nothing of it" }
    Write-Host ("  note  {0} is an old record of the merge of {1}: {2}. {3}." -f $r.Path, $r.Branch, $why, $done)
    return $null
}

function Invoke-BFContentGit {
    # Runs git in a workspace's Content clone. With -Also, the commits of that workspace's clone can be read too:
    # git gets its object folder as an alternate for this one call, so nothing is fetched or written.
    # GIT_LFS_SKIP_SMUDGE is taken away for the call. With it, a switch would write LFS pointer texts in place of the assets,
    # and git would still call Content clean.
    param([string]$Workspace, [string]$Also, [string[]]$GitArgs, [switch]$AllowFail)
    $dir = Join-Path $Workspace $script:BFContentDir
    $prev = $env:GIT_ALTERNATE_OBJECT_DIRECTORIES
    $prevSkip = $env:GIT_LFS_SKIP_SMUDGE
    try {
        $env:GIT_LFS_SKIP_SMUDGE = $null
        if ($Also -and $Also -ine $Workspace -and (Test-BFContentClone -Workspace $Also)) {
            $objects = @(Invoke-BFGit -Repo (Join-Path $Also $script:BFContentDir) -GitArgs @('rev-parse', '--path-format=absolute', '--git-path', 'objects'))[0]
            $env:GIT_ALTERNATE_OBJECT_DIRECTORIES = $objects
        }
        return @(Invoke-BFGit -Repo $dir -GitArgs $GitArgs -AllowFail:$AllowFail)
    } finally {
        $env:GIT_ALTERNATE_OBJECT_DIRECTORIES = $prev
        $env:GIT_LFS_SKIP_SMUDGE = $prevSkip
    }
}

function Test-BFContentCommit {
    # Does the workspace's clone hold this commit?
    param([string]$Workspace, [string]$Commit)
    $null = Invoke-BFContentGit -Workspace $Workspace -GitArgs @('cat-file', '-e', ($Commit + '^{commit}')) -AllowFail
    return ($global:BFLastGitExit -eq 0)
}

function Test-BFContentAncestor {
    # Is $Commit in the history of $Of? False too when a commit is in neither clone.
    param([string]$Workspace, [string]$Also, [string]$Commit, [string]$Of)
    $null = Invoke-BFContentGit -Workspace $Workspace -Also $Also -GitArgs @('merge-base', '--is-ancestor', $Commit, $Of) -AllowFail
    return ($global:BFLastGitExit -eq 0)
}

function Get-BFContentBranchTip {
    # Tip of a branch in the workspace's clone, or $null.
    param([string]$Workspace, [string]$Branch)
    if (-not (Test-BFContentClone -Workspace $Workspace)) { return $null }
    return (Invoke-BFContentGit -Workspace $Workspace -GitArgs @('rev-parse', '--verify', '--quiet', "refs/heads/$Branch") -AllowFail | Select-Object -First 1)
}

function Get-BFContentMissingLfs {
    # LFS files of a Content commit that are not whole in the clone's LFS folder: absent, or of another size than the commit
    # says. A checkout would try to download them, and when that fails it leaves Content half changed. So the scripts look
    # before they move Content.
    param([string]$Workspace, [string]$Commit)
    $dir = Join-Path $Workspace $script:BFContentDir
    $storage = @(Invoke-BFGit -Repo $dir -GitArgs @('config', '--type=path', '--get', 'lfs.storage'))[0]
    $list = (@(Invoke-BFGit -Repo $dir -GitArgs @('lfs', 'ls-files', '--json', $Commit)) -join "`n") | ConvertFrom-Json
    foreach ($f in @($list.files | Where-Object { $_ })) {
        $object = New-Object System.IO.FileInfo (Get-BFLfsObjectPath -Objects (Join-Path $storage 'objects') -Oid $f.oid)
        if (-not $object.Exists -or $object.Length -ne $f.size) { $f.name }
    }
}

function Get-BFLfsObjectPath {
    # The path of an LFS file in an objects folder.
    param([string]$Objects, [string]$Oid)
    return [System.IO.Path]::Combine($Objects, $Oid.Substring(0, 2), $Oid.Substring(2, 2), $Oid)
}

function Copy-BFContentCommit {
    # Fetches a commit from another workspace's clone by path. $Branch is a branch there that holds it. No network.
    param([string]$From, [string]$To, [string]$Branch, [string]$Commit)
    if (Test-BFContentCommit -Workspace $To -Commit $Commit) { return }
    $source = Join-Path $From $script:BFContentDir
    $null = Invoke-BFContentGit -Workspace $To -GitArgs @('fetch', '--no-tags', '--no-write-fetch-head', $source, "refs/heads/$Branch")
    if (-not (Test-BFContentCommit -Workspace $To -Commit $Commit)) { throw "$source has no commit $Commit on $Branch." }
}

function Get-BFMainContentProblems {
    # Can a workspace take the pin of the target branch from the main workspace's clone? One line for each reason it cannot.
    param([string]$MainWorkspace, [string]$Pin)
    $dir = Join-Path $MainWorkspace $script:BFContentDir
    if (-not (Test-BFContentClone -Workspace $MainWorkspace)) { "$dir has no clone of its own"; return }
    $state = Get-BFContentState -Workspace $MainWorkspace
    if (-not $state.LfsShared) { Get-BFContentProblems -State $state -IgnoreMismatch | Where-Object { $_.StartsWith('lfs.storage') } | ForEach-Object { "$_. Tools\Check-Content.ps1 -Workspace $(Format-BFArg $MainWorkspace) says what to do" }; return }
    if (-not (Test-BFContentAncestor -Workspace $MainWorkspace -Commit $Pin -Of ("refs/heads/" + $script:BFContentMain))) {
        "the main repository points at Content commit {0}, which is not on {1} in {2}" -f (Format-BFHash $Pin), $script:BFContentMain, $dir
        return
    }
    $missing = @(Get-BFContentMissingLfs -Workspace $MainWorkspace -Commit $Pin)
    if ($missing.Count -gt 0) { "{0} LFS file(s) of Content commit {1} are missing or damaged in {2} (first: {3})" -f $missing.Count, (Format-BFHash $Pin), $state.LfsStorage, $missing[0] }
}

function Switch-BFWorkspace {
    # Switches a work worktree to $TargetBranch: a new branch with -NewBranch, else a detached HEAD.
    # With a plain Content folder this is one git switch. With a submodule it first brings the commit the target points at
    # into the worktree's clone and moves Content (to a branch of the same name with -NewBranch), then the worktree.
    # If git refuses the second step, Content goes back. Throws when anything fails, with the state Content is in then. The
    # caller has checked that both are clean.
    param([string]$Workspace, [string]$MainWorkspace, [string]$TargetBranch, [string]$NewBranch)
    $ref = "refs/heads/$TargetBranch"
    $target = if ($NewBranch) { @('-c', $NewBranch, $ref) } else { @('--detach', $ref) }
    if (-not (Test-BFContentSubmodule -Workspace $Workspace)) {
        $null = Invoke-BFGit -Repo $Workspace -GitArgs (@('switch') + $target)
        return
    }
    $pin = Get-BFContentPin -Repo $Workspace -Commit $ref
    if (-not $pin) { throw "Content is not a submodule on $TargetBranch. Switch $Workspace by hand." }
    $before = Get-BFContentState -Workspace $Workspace
    Copy-BFContentCommit -From $MainWorkspace -To $Workspace -Branch $script:BFContentMain -Commit $pin
    $missing = @(Get-BFContentMissingLfs -Workspace $Workspace -Commit $pin)
    if ($missing.Count -gt 0) { throw ("{0} LFS file(s) of Content commit {1} are missing or damaged in {2} (first: {3}). Nothing was changed." -f $missing.Count, $pin, $before.LfsStorage, $missing[0]) }
    $contentTarget = if ($NewBranch) { @('-c', $NewBranch, $pin) } else { @('--detach', $pin) }
    try { $null = Invoke-BFContentGit -Workspace $Workspace -GitArgs (@('switch') + $contentTarget) }
    catch { throw ("{0}`n{1} was not switched. {2}" -f $_.Exception.Message, $Workspace, (Get-BFContentStand -Workspace $Workspace)) }
    try {
        # Content is already there. --no-recurse-submodules keeps git from detaching it again.
        $null = Invoke-BFGit -Repo $Workspace -GitArgs (@('switch', '--no-recurse-submodules') + $target)
    } catch {
        $why = $_.Exception.Message
        $back = if ($before.Branch) { @($before.Branch) } else { @('--detach', $before.Head) }
        $null = Invoke-BFContentGit -Workspace $Workspace -GitArgs (@('switch') + $back) -AllowFail
        if ($global:BFLastGitExit -ne 0) { throw ("{0}`nContent could not be put back: {1}`n{2}" -f $why, $global:BFLastGitError, (Get-BFContentStand -Workspace $Workspace)) }
        if ($NewBranch) { $null = Remove-BFContentBranch -Workspace $Workspace -Branch $NewBranch -Tip $pin }
        throw ("{0}`nContent was put back. {1}" -f $why, (Get-BFContentStand -Workspace $Workspace))
    }
    $left = @(Get-BFContentProblems -State (Get-BFContentState -Workspace $Workspace) -ExpectBranch $NewBranch)
    if ($left.Count -gt 0) { throw ("After the switch: {0}" -f ($left -join '; ')) }
}

function Remove-BFContentBranch {
    # Deletes a branch in the workspace's clone while its tip is still $Tip. Returns whether it is gone.
    param([string]$Workspace, [string]$Branch, [string]$Tip)
    $on = Invoke-BFContentGit -Workspace $Workspace -GitArgs @('symbolic-ref', '--quiet', '--short', 'HEAD') -AllowFail | Select-Object -First 1
    if ($on -ceq $Branch) { return $false }
    $null = Invoke-BFContentGit -Workspace $Workspace -GitArgs @('update-ref', '-d', "refs/heads/$Branch", $Tip) -AllowFail
    return ($global:BFLastGitExit -eq 0)
}
