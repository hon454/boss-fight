<#
.SYNOPSIS
  Checks that spec/<spec name> may be merged, squash-merges it into main in the main workspace,
  then frees its delegated worktree and deletes the branch.

.DESCRIPTION
  The script refuses unless all of these hold (docs/architecture/workspaces.md, "Merge"):
  1. The main workspace has the target branch (main) checked out.
  2. No other merge runs (lock file in the git common dir).
  3. No editor has the main workspace's .uproject open.
  4. The main workspace has no staged changes, and no unstaged or untracked changes under
     Content/, Config/, Source/, Plugins/ or BossFight.uproject. Changes in other files (a document
     another session is writing) do not block the merge. Git itself still refuses to overwrite them.
  5. The branch contains the tip of main, or main changed only documents (docs/, *.md) since the branch
     point. A document-only drift is merged 3-way by the squash. When main changed anything else (code,
     assets, Config, Tools), merge main into the branch, build, test, then retry.
  6. The branch has commits that main does not have.
  7. The branch's worktree has no tracked changes and no untracked files under the asset and code folders.
  8. The squash would apply cleanly: git merge-tree finds no conflict, and the main workspace has no local
     change or untracked file at a path the squash writes.
  After the squash commit the script checks that main's tree equals the branch's tree, apart from the
  documents main changed since the branch point. Only then it
  detaches the worktree at main and deletes the branch with -D (a squash merge leaves the branch unmerged
  in git's view). -KeepBranch skips both.

.EXAMPLE
  powershell -NoProfile -ExecutionPolicy Bypass -File Tools\Merge-Spec.ps1 -Spec 2026-12-10-montage-window-lifecycle -MessageFile msg.txt -DryRun
  The message file holds the whole commit message: an English Conventional Commits subject, a blank line,
  then Korean bullets (AGENTS.md).
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Spec,
    [string]$MessageFile,
    [string]$MainWorkspace,
    [string]$TargetBranch = 'main',
    [string]$BranchPrefix = 'spec/',
    [switch]$KeepBranch,
    [switch]$DryRun
)

$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'lib\BossFightTools.ps1')

# The message is checked before anything is staged: a failed commit after the squash would leave main half-merged.
if (-not $DryRun) {
    if (-not $MessageFile) { Exit-BF 'Give -MessageFile: the whole commit message (English subject, blank line, Korean bullets).' 2 }
    if (-not (Test-Path -LiteralPath $MessageFile -PathType Leaf)) { Exit-BF "Message file not found: $MessageFile" 2 }
    if (-not ((Get-Content -Raw -LiteralPath $MessageFile) -match '\S')) { Exit-BF "Message file is empty: $MessageFile" 2 }
    $MessageFile = (Resolve-Path -LiteralPath $MessageFile).Path
}
if (-not $MainWorkspace) { $MainWorkspace = (Get-BFWorkspace -Path (Join-Path $PSScriptRoot '..')).Main.Path }
$MainWorkspace = ConvertTo-BFPath $MainWorkspace
$all = Get-BFWorktrees -Repo $MainWorkspace
if ($all[0].Path -ine $MainWorkspace) { throw "$MainWorkspace is not the main worktree (that is $($all[0].Path))." }

$name = Get-BFSpecName $Spec
$branch = $BranchPrefix + $name
$guarded = @('Content', 'Config', 'Source', 'Plugins', 'BossFight.uproject')
$problems = New-Object System.Collections.ArrayList
$docDrift = @()
function Test-BFDocPath([string]$p) { return ($p.StartsWith('docs/') -or $p.EndsWith('.md')) }
function Add-Problem([string]$m) { [void]$problems.Add($m); Write-Host ("  FAIL  " + $m) }
function Add-Pass([string]$m) { Write-Host ("  ok    " + $m) }

# Lock.
$commonDir = @(Invoke-BFGit -Repo $MainWorkspace -GitArgs @('rev-parse', '--git-common-dir'))[0]
if (-not [System.IO.Path]::IsPathRooted($commonDir)) { $commonDir = Join-Path $MainWorkspace $commonDir }
$lock = Join-Path $commonDir 'bossfight-merge.lock'
$lockStream = $null
try {
    # FileShare Read: a second run can still read who holds the lock.
    $lockStream = [System.IO.File]::Open($lock, 'CreateNew', 'Write', 'Read')
    $bytes = [System.Text.Encoding]::ASCII.GetBytes(("{0} {1} pid {2}`n" -f (Get-Date -Format s), $branch, $PID))
    $lockStream.Write($bytes, 0, $bytes.Length); $lockStream.Flush()
} catch {
    Exit-BF ("Another merge holds {0}: {1}" -f $lock, ((Get-Content -Raw $lock -ErrorAction SilentlyContinue) -replace "`r?`n", ' ')) 3
}

try {
    Write-Host ("Pre-merge checks: {0} -> {1} in {2}" -f $branch, $TargetBranch, $MainWorkspace)

    # 1. Main workspace on the target branch.
    if ($all[0].Branch -ne $TargetBranch) { Add-Problem ("main workspace is on '{0}', not '{1}'" -f $all[0].Branch, $TargetBranch) }
    else { Add-Pass "main workspace is on $TargetBranch" }

    # 3. Main editor closed.
    $ed = @(Get-BFEditorProcesses -Project (Join-Path $MainWorkspace 'BossFight.uproject'))
    if ($ed.Count -gt 0) { Add-Problem ("main editor is open (PID {0})" -f (($ed | ForEach-Object { $_.ProcessId }) -join ', ')) }
    else { Add-Pass 'main editor is closed' }
    foreach ($u in @(Get-BFProjectlessEditors)) {
        Write-Host ("  note  editor PID {0} has no .uproject on its command line; make sure it is not the main workspace's editor" -f $u.ProcessId)
    }

    # 4. Main workspace changes.
    $staged = @(Invoke-BFGit -Repo $MainWorkspace -GitArgs @('diff', '--cached', '--name-only'))
    if ($staged.Count -gt 0) { Add-Problem ("main workspace has staged changes: {0}" -f ($staged -join ', ')) }
    else { Add-Pass 'no staged changes in main workspace' }
    $assetDirty = @(Invoke-BFGit -Repo $MainWorkspace -GitArgs (@('status', '--porcelain', '--untracked-files=all', '--') + $guarded))
    if ($assetDirty.Count -gt 0) { Add-Problem ("main workspace has asset or code changes: {0}" -f (($assetDirty | Select-Object -First 10) -join '; ')) }
    else { Add-Pass 'no asset or code changes in main workspace' }
    $otherDirty = @(Invoke-BFGit -Repo $MainWorkspace -GitArgs @('status', '--porcelain', '--untracked-files=no'))
    if ($otherDirty.Count -gt 0) { Write-Host ("  note  other tracked changes in main workspace (not blocking): {0}" -f (($otherDirty | Select-Object -First 5) -join '; ')) }

    # 5-6. Branch state.
    Invoke-BFGit -Repo $MainWorkspace -GitArgs @('show-ref', '--verify', '--quiet', "refs/heads/$branch") -AllowFail | Out-Null
    if ($global:BFLastGitExit -ne 0) {
        Add-Problem "branch $branch does not exist"
    } else {
        Invoke-BFGit -Repo $MainWorkspace -GitArgs @('merge-base', '--is-ancestor', $TargetBranch, $branch) -AllowFail | Out-Null
        if ($global:BFLastGitExit -eq 0) {
            Add-Pass "$branch contains the tip of $TargetBranch"
        } else {
            # Shared documents land on main directly all night; only a code or asset drift needs a rebuild.
            $base = @(Invoke-BFGit -Repo $MainWorkspace -GitArgs @('merge-base', $TargetBranch, $branch))[0]
            $drift = @(Invoke-BFGit -Repo $MainWorkspace -GitArgs @('diff', '--name-only', $base, $TargetBranch))
            $nonDoc = @($drift | Where-Object { -not (Test-BFDocPath $_) })
            if ($nonDoc.Count -eq 0) {
                $docDrift = $drift
                Add-Pass ("{0} changed only documents since the branch point ({1} file(s)); the squash merges them 3-way" -f $TargetBranch, $drift.Count)
            } else {
                Add-Problem ("{0} changed code, assets, Config or Tools since the branch point ({1}). Merge {0} into {2} in its worktree, build, test, then retry." -f $TargetBranch, (($nonDoc | Select-Object -First 5) -join ', '), $branch)
            }
        }
        $ahead = [int]@(Invoke-BFGit -Repo $MainWorkspace -GitArgs @('rev-list', '--count', "$TargetBranch..$branch"))[0]
        if ($ahead -eq 0) { Add-Problem "$branch has no commits beyond $TargetBranch" } else { Add-Pass "$branch is $ahead commit(s) ahead" }
        $archived = Invoke-BFGit -Repo $MainWorkspace -GitArgs @('cat-file', '-e', "${branch}:docs/specs/archive/$name.md") -AllowFail
        if ($global:BFLastGitExit -ne 0) { Write-Host "  note  docs/specs/archive/$name.md is not on the branch (spec not closed yet?)" }
    }

    # 7. The branch's worktree.
    $wt = $all | Where-Object { $_.Branch -eq $branch } | Select-Object -First 1
    if ($wt) {
        $tracked = @(Invoke-BFGit -Repo $wt.Path -GitArgs @('status', '--porcelain', '--untracked-files=no'))
        $untracked = @(Invoke-BFGit -Repo $wt.Path -GitArgs (@('status', '--porcelain', '--untracked-files=all', '--') + $guarded) | Where-Object { $_.StartsWith('?? ') })
        if ($tracked.Count -gt 0) { Add-Problem ("{0} has uncommitted changes: {1}" -f $wt.Path, (($tracked | Select-Object -First 10) -join '; ')) }
        elseif ($untracked.Count -gt 0) { Add-Problem ("{0} has untracked asset or code files: {1}" -f $wt.Path, (($untracked | Select-Object -First 10) -join '; ')) }
        else { Add-Pass ("{0} is clean" -f $wt.Path) }
    } else {
        Write-Host "  note  $branch is not checked out in any worktree"
    }

    # 8. Would the squash apply? Predict it instead of letting git stop halfway.
    if ($problems.Count -eq 0) {
        $mt = @(Invoke-BFGit -Repo $MainWorkspace -GitArgs @('merge-tree', '--write-tree', '--name-only', '--no-messages', $TargetBranch, $branch) -AllowFail)
        if ($global:BFLastGitExit -eq 1) {
            Add-Problem ("the squash would conflict in: {0}. Merge {1} into {2} in its worktree and resolve there." -f (($mt | Select-Object -Skip 1 | Select-Object -First 10) -join ', '), $TargetBranch, $branch)
        } elseif ($global:BFLastGitExit -ne 0) {
            Add-Problem ("git merge-tree failed: {0}" -f $global:BFLastGitError)
        } else {
            $writes = @(Invoke-BFGit -Repo $MainWorkspace -GitArgs @('diff', '--name-only', $TargetBranch, $mt[0]))
            $local = @(Invoke-BFGit -Repo $MainWorkspace -GitArgs @('status', '--porcelain', '--untracked-files=all') | ForEach-Object {
                $p = $_.Substring(3); if ($p.Contains(' -> ')) { $p = $p.Substring($p.IndexOf(' -> ') + 4) }; $p.Trim('"') })
            $clash = @($local | Where-Object { $writes -contains $_ })
            if ($clash.Count -gt 0) {
                Add-Problem ("main workspace has local changes or untracked files where the squash writes: {0}. The session writing them commits or moves them first." -f (($clash | Select-Object -First 10) -join ', '))
            } else { Add-Pass ("the squash applies cleanly ({0} file(s))" -f $writes.Count) }
        }
    }

    if ($problems.Count -gt 0) {
        Exit-BF ("Not mergeable: {0} problem(s)." -f $problems.Count) 2
    }

    $files = @(Invoke-BFGit -Repo $MainWorkspace -GitArgs @('diff', '--name-status', "$TargetBranch...$branch"))
    Write-Host ("Mergeable. {0} file(s) change." -f $files.Count)
    if ($DryRun) { $files | Select-Object -First 40 | ForEach-Object { Write-Host "  $_" }; Write-Host 'Dry run: nothing merged.'; exit 0 }

    # Squash merge and commit.
    Invoke-BFGit -Repo $MainWorkspace -GitArgs @('merge', '--squash', $branch) -AllowFail | Out-Null
    if ($global:BFLastGitExit -ne 0) {
        $gitErr = $global:BFLastGitError
        $left = @(Invoke-BFGit -Repo $MainWorkspace -GitArgs @('diff', '--cached', '--name-only')) + @(Invoke-BFGit -Repo $MainWorkspace -GitArgs @('ls-files', '-u'))
        [Console]::Error.WriteLine($gitErr)
        if ($left.Count -eq 0) { Exit-BF ("git refused the squash of {0}; nothing was changed. Fix the cause above, then retry." -f $branch) 4 }
        Exit-BF ("git stopped the squash of {0} halfway; {1} is left with staged or conflicted files. Do not reset without asking the user." -f $branch, $MainWorkspace) 4
    }
    Invoke-BFGit -Repo $MainWorkspace -GitArgs @('commit', '-F', $MessageFile) -AllowFail | Out-Null
    if ($global:BFLastGitExit -ne 0) {
        [Console]::Error.WriteLine($global:BFLastGitError)
        Exit-BF ("The squash of {0} is staged in {1} but the commit failed. Fix the cause, then finish it with: git -C {1} commit -F <message file>. Do not reset without asking the user." -f $branch, $MainWorkspace) 4
    }
    $head = @(Invoke-BFGit -Repo $MainWorkspace -GitArgs @('rev-parse', '--short', 'HEAD'))[0]
    Write-Host ("Squash-merged {0} into {1}: {2}" -f $branch, $TargetBranch, $head)

    # Everything on the branch landed: the trees differ only in documents main changed since the branch point.
    $diffAfter = @(Invoke-BFGit -Repo $MainWorkspace -GitArgs @('diff', '--name-only', $TargetBranch, $branch))
    $unexpected = @($diffAfter | Where-Object { $docDrift -notcontains $_ })
    if ($unexpected.Count -gt 0) {
        Write-Warning ("{0} and {1} differ after the merge in: {2}. Kept the branch and the worktree as they are." -f $TargetBranch, $branch, (($unexpected | Select-Object -First 10) -join ', '))
        exit 4
    }
    if ($diffAfter.Count -gt 0) { Write-Host ("Trees differ only in documents {0} changed since the branch point: {1}" -f $TargetBranch, ($diffAfter -join ', ')) }
    if ($KeepBranch) { Write-Host 'Kept the branch (-KeepBranch).'; exit 0 }

    # Free the worktree, then delete the branch.
    if ($wt) {
        $wtEditor = @(Get-BFEditorProcesses -Project (Join-Path $wt.Path 'BossFight.uproject'))
        if ($wtEditor.Count -gt 0) {
            Write-Warning ("An editor has {0} open (PID {1}). Close it, then run: git -C {0} switch --detach {2}; git branch -D {3}" -f $wt.Path, $wtEditor[0].ProcessId, $TargetBranch, $branch)
            exit 0
        }
        Invoke-BFGit -Repo $wt.Path -GitArgs @('switch', '--detach', $TargetBranch) | Out-Null
        Write-Host ("Detached {0} at {1}" -f $wt.Path, $TargetBranch)
    }
    Invoke-BFGit -Repo $MainWorkspace -GitArgs @('branch', '-D', $branch) | Out-Null
    Write-Host "Deleted $branch (all of it is on $TargetBranch)."
    exit 0
} finally {
    if ($lockStream) { $lockStream.Dispose() }
    Remove-Item -LiteralPath $lock -ErrorAction SilentlyContinue
}
