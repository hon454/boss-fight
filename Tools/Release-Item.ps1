<#
.SYNOPSIS
  Frees the worktree a branch is checked out in and deletes the branch, without a merge.

.DESCRIPTION
  For branches that will not be merged, or that were merged but left behind (docs/developing/workspaces.md,
  "Release"): a failed item, a premise check or a pre-approval trial that ended, a merge run with -KeepBranch,
  or a merge whose worktree had an open editor.
  -Item takes an item ID (Q-004 means item/Q-004) or a full branch name with a slash (for branches of other names).

  The script refuses (exit 2) when any of these holds:
  - the branch is the target branch (main) or is checked out in the main workspace;
  - the branch does not exist;
  - the branch's worktree has tracked changes, or untracked files under Content/, Config/, Source/, Plugins/ or
    BossFight.uproject, or an open editor while the switch to main changes one of those files;
  - a worktree is rebasing or bisecting the branch (git worktree list shows it detached), or the branch's
    worktree has a rebase, bisect, merge, cherry-pick or revert in progress.
  It exits 3 when another merge or release holds the lock file in the git common dir.

  Then it decides whether everything the branch changed is on main (Get-BFBranchContainment):
  A. the branch tip is an ancestor of main; or
  B. every path the branch changed since the merge base has the branch's final state (mode and blob, or
     deleted) at main's tip or in a commit of main since the merge base.
  If neither holds, the script prints the paths and the branch commits that are not on main and exits 5.
  It deletes such a branch only with -DiscardUnmerged. A session passes -DiscardUnmerged only after the user
  agreed in the conversation. The script never asks at a prompt.

  It prints the full hash of the branch tip before it changes anything.
  To release, the script switches the worktree to a detached HEAD at main, then deletes the branch with
  git update-ref -d, and only while its tip is still the one it judged (exit 4 and the branch stays otherwise).
  Commits that only the branch reached can be pruned by git gc later; the printed hash then no longer opens.
  Git is always given refs/heads/<name>, so a tag named like a branch is never used instead.
  It never runs reset, stash or clean.
  -DryRun prints the checks, the decision and the steps, and changes nothing. Its exit code is the one the
  real run would give, except exit 4, which only the real run can meet.

.EXAMPLE
  powershell -NoProfile -ExecutionPolicy Bypass -File Tools\Release-Item.ps1 -Item Q-004 -DryRun
.EXAMPLE
  pwsh -File Tools\Release-Item.ps1 -Item chore/workspace-redesign -DiscardUnmerged
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Item,
    [string]$MainWorkspace,
    [string]$TargetBranch = 'main',
    [string]$BranchPrefix = 'item/',
    [switch]$DiscardUnmerged,
    [switch]$DryRun
)

$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'lib\BossFightTools.ps1')

if (-not $MainWorkspace) { $MainWorkspace = (Get-BFWorkspace -Path (Join-Path $PSScriptRoot '..')).Main.Path }
$MainWorkspace = ConvertTo-BFPath $MainWorkspace
$all = Get-BFWorktrees -Repo $MainWorkspace
if ($all[0].Path -ine $MainWorkspace) { throw "$MainWorkspace is not the main worktree (that is $($all[0].Path))." }

# An item ID means item/<Q-NNN>. A name with a slash is taken as the full branch name.
$name = $Item -replace '^refs/heads/', ''
# The target branch and the main workspace's branch are never released. Check before the name is parsed.
if ($name -eq $TargetBranch) { Exit-BF "$name is the target branch. The script never deletes it." 2 }
if ($all[0].Branch -eq $name) { Exit-BF ("{0} is checked out in the main workspace {1}. The script never releases the main workspace." -f $name, $all[0].Path) 2 }
if (-not $name.Contains('/')) {
    try { $name = $BranchPrefix + (Get-BFItemId $name) }
    catch { Exit-BF ("'{0}' is neither an item ID (Q-NNN) nor a branch name with a slash." -f $Item) 2 }
}

$guarded = @('Content', 'Config', 'Source', 'Plugins', 'BossFight.uproject')
$problems = New-Object System.Collections.ArrayList
function Add-Problem([string]$m) { [void]$problems.Add($m); Write-Host ("  FAIL  " + $m) }
function Add-Pass([string]$m) { Write-Host ("  ok    " + $m) }

Write-Host ("Release checks: {0} (target {1}, repository {2})" -f $name, $TargetBranch, $MainWorkspace)

Invoke-BFGit -Repo $MainWorkspace -GitArgs @('show-ref', '--verify', '--quiet', "refs/heads/$name") -AllowFail | Out-Null
if ($global:BFLastGitExit -ne 0) { Exit-BF "Branch $name does not exist." 2 }
Invoke-BFGit -Repo $MainWorkspace -GitArgs @('show-ref', '--verify', '--quiet', "refs/heads/$TargetBranch") -AllowFail | Out-Null
if ($global:BFLastGitExit -ne 0) { Exit-BF "Target branch $TargetBranch does not exist." 2 }

# Lock: the same file as Merge-Item.ps1, so a release never runs during a merge. A dry run only looks at it.
$commonDir = @(Invoke-BFGit -Repo $MainWorkspace -GitArgs @('rev-parse', '--git-common-dir'))[0]
if (-not [System.IO.Path]::IsPathRooted($commonDir)) { $commonDir = Join-Path $MainWorkspace $commonDir }
$lock = Join-Path $commonDir 'bossfight-merge.lock'
$lockStream = $null
if ($DryRun) {
    if (Test-Path -LiteralPath $lock) {
        Exit-BF ("Another merge or release holds {0}: {1}" -f $lock, ((Get-Content -Raw $lock -ErrorAction SilentlyContinue) -replace "`r?`n", ' ')) 3
    }
} else {
    try {
        $lockStream = [System.IO.File]::Open($lock, 'CreateNew', 'Write', 'Read')
        $bytes = [System.Text.Encoding]::ASCII.GetBytes(("{0} release {1} pid {2}`n" -f (Get-Date -Format s), $name, $PID))
        $lockStream.Write($bytes, 0, $bytes.Length); $lockStream.Flush()
    } catch {
        Exit-BF ("Another merge or release holds {0}: {1}" -f $lock, ((Get-Content -Raw $lock -ErrorAction SilentlyContinue) -replace "`r?`n", ' ')) 3
    }
}

try {
    # The branch's worktree, if it has one.
    $wt = $all | Where-Object { $_.Branch -eq $name } | Select-Object -First 1
    if ($wt) {
        if ($wt.IsMain) { Exit-BF "The branch is checked out in the main workspace." 2 }
        $ed = @(Get-BFEditorProcesses -Project (Join-Path $wt.Path 'BossFight.uproject'))
        if ($ed.Count -gt 0) {
            # The editor may stay open when the switch to main changes no file it reads.
            $edChanges = @(Get-BFEditorFileChanges -Repo $wt.Path -From 'HEAD' -To "refs/heads/$TargetBranch")
            if ($edChanges.Count -gt 0) { Add-Problem ("an editor has {0} open (PID {1}) and the switch to {2} changes {3} file(s) it reads" -f $wt.Path, (($ed | ForEach-Object { $_.ProcessId }) -join ', '), $TargetBranch, $edChanges.Count) }
            else { Add-Pass ("an editor has {0} open (PID {1}); the switch to {2} changes no file it reads, so it stays open" -f $wt.Path, (($ed | ForEach-Object { $_.ProcessId }) -join ', '), $TargetBranch) }
        }
        else { Add-Pass ("no editor has {0} open" -f $wt.Path) }
        foreach ($u in @(Get-BFProjectlessEditors)) {
            Write-Host ("  note  editor PID {0} has no .uproject on its command line; make sure it is not {1}'s editor" -f $u.ProcessId, $wt.Path)
        }
        $tracked = @(Invoke-BFGit -Repo $wt.Path -GitArgs @('status', '--porcelain', '--untracked-files=no'))
        $untracked = @(Invoke-BFGit -Repo $wt.Path -GitArgs (@('status', '--porcelain', '--untracked-files=all', '--') + $guarded) | Where-Object { $_.StartsWith('?? ') })
        if ($tracked.Count -gt 0) { Add-Problem ("{0} has uncommitted changes: {1}" -f $wt.Path, (($tracked | Select-Object -First 10) -join '; ')) }
        elseif ($untracked.Count -gt 0) { Add-Problem ("{0} has untracked asset or code files: {1}" -f $wt.Path, (($untracked | Select-Object -First 10) -join '; ')) }
        else { Add-Pass ("{0} is clean" -f $wt.Path) }
    } else {
        Add-Pass "$name is not checked out in any worktree"
    }
    # A rebase or bisect of the branch holds it even though the worktree shows as detached.
    $wtGitDirs = @()
    if ($wt) { $wtGitDirs = @(Invoke-BFGit -Repo $wt.Path -GitArgs @('rev-parse', '--absolute-git-dir')) }
    # Plain assignment: the helper returns its list as one array (,$held), which @() would wrap again.
    $held = Get-BFBranchOperationHolders -CommonDir $commonDir -Branch $name -CheckedOutGitDirs $wtGitDirs
    if ($held.Count -gt 0) { foreach ($h in $held) { Add-Problem $h } }
    else { Add-Pass "no rebase, bisect or other operation in progress holds $name" }

    if ($problems.Count -gt 0) { Exit-BF ("Not released: {0} problem(s)." -f $problems.Count) 2 }

    # Is everything the branch changed on the target branch?
    $c = Get-BFBranchContainment -Repo $MainWorkspace -Branch $name -Target $TargetBranch
    $tipShort = $c.Tip.Substring(0, 9)
    Write-Host ("Branch tip: {0}   (git branch {1} {0} makes the branch again while git still has the commit)" -f $c.Tip, $name)
    if ($c.Contained) {
        Write-Host ("On {0}: yes. {1}" -f $TargetBranch, $c.Reason)
    } else {
        Write-Host ("On {0}: NO. {1}" -f $TargetBranch, $c.Reason)
        Write-Host '  Paths whose branch state is not on the target branch (state, path):'
        $c.Missing | Select-Object -First 60 | ForEach-Object { Write-Host "    $_" }
        if ($c.Missing.Count -gt 60) { Write-Host ("    ... {0} more" -f ($c.Missing.Count - 60)) }
        Write-Host '  Branch commits that touch those paths:'
        $c.Commits | Select-Object -First 40 | ForEach-Object { Write-Host "    $_" }
        if ($c.Commits.Count -gt 40) { Write-Host ("    ... {0} more" -f ($c.Commits.Count - 40)) }
        if (-not $DiscardUnmerged) {
            Exit-BF ("{0} has changes that are not on {1}. Nothing was changed. Pass -DiscardUnmerged only after the user agreed to lose them." -f $name, $TargetBranch) 5
        }
        Write-Host '  -DiscardUnmerged: the changes above will be lost from branches (the commits stay reachable by hash until git prunes them).'
    }

    if ($DryRun) {
        if ($wt) { Write-Host ("Would run: git -C {0} switch --detach refs/heads/{1}" -f $wt.Path, $TargetBranch) }
        Write-Host ("Would run: git update-ref -d refs/heads/{0} {1}" -f $name, $c.Tip)
        Write-Host 'Dry run: nothing changed.'
        exit 0
    }

    # Free the worktree first. If git refuses, the branch stays.
    if ($wt) {
        Invoke-BFGit -Repo $wt.Path -GitArgs @('switch', '--detach', "refs/heads/$TargetBranch") -AllowFail | Out-Null
        if ($global:BFLastGitExit -ne 0) {
            [Console]::Error.WriteLine($global:BFLastGitError)
            Exit-BF ("git refused to detach {0} at {1}. The branch {2} was kept. Fix the cause above, then retry." -f $wt.Path, $TargetBranch, $name) 4
        }
        Write-Host ("Detached {0} at {1}" -f $wt.Path, $TargetBranch)
        if (-not (Test-Path -LiteralPath (Join-Path $wt.Path '.mcp.json'))) {
            Write-Host ("  note  {0}\.mcp.json is missing after the switch. Tools\Start-Editor.ps1 makes it again." -f $wt.Path)
        }
    }
    # Delete only the tip that was judged. Another session may have committed to the branch since then,
    # or checked it out somewhere.
    $holder = Get-BFWorktrees -Repo $MainWorkspace | Where-Object { $_.Branch -eq $name } | Select-Object -First 1
    if ($holder) { Exit-BF ("{0} is now checked out in {1}. The branch was kept." -f $name, $holder.Path) 4 }
    $held = Get-BFBranchOperationHolders -CommonDir $commonDir -Branch $name
    if ($held.Count -gt 0) { Exit-BF ("{0}. The branch was kept." -f ($held -join '; ')) 4 }
    Invoke-BFGit -Repo $MainWorkspace -GitArgs @('update-ref', '-d', "refs/heads/$name", $c.Tip) -AllowFail | Out-Null
    if ($global:BFLastGitExit -ne 0) {
        [Console]::Error.WriteLine($global:BFLastGitError)
        Exit-BF ("{0} was not deleted: its tip is no longer {1} (a new commit?), or git refused. Run the script again to judge the new tip." -f $name, $tipShort) 4
    }
    Write-Host ("Deleted {0} (tip {1}). To make it again: git branch {0} {2}" -f $name, $tipShort, $c.Tip)
    exit 0
} finally {
    if ($lockStream) { $lockStream.Dispose(); Remove-Item -LiteralPath $lock -ErrorAction SilentlyContinue }
}
