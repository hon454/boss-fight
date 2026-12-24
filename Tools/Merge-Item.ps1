<#
.SYNOPSIS
  Checks that item/<Q-NNN> may be merged, squash-merges it into main in the main workspace,
  then frees its work worktree and deletes the branch.

.DESCRIPTION
  The script refuses unless all of these hold (docs/developing/workspaces.md, "병합"):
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
  8. The branch does not change a factory file (docs/queue.json, docs/needs-human.md, docs/inbox.md,
     docs/factory-log.md, docs/worklist.md) between its merge base with main and its tip. Only the factory
     manager edits those, on main.
  9. The branch is checked out in a work worktree, and <worktree>\context\test-results\<branch tip>.json is a
     passing Run-Tests.ps1 record for that exact commit: the full hash matches, the worktree was clean, the run
     built the editor target (not -SkipBuild) with exit 0, at least one test was found, none failed, and every
     found test passed. The record's filter is printed. A filter other
     than -RequiredFilter (BossFight) fails the check.
     When the branch changed Source/ or BossFight.uproject (documents do not count), the record must also hold a
     Shipping compile that ended with exit 0.
  10. The squash would apply cleanly: git merge-tree finds no conflict, and the main workspace has no local
     change or untracked file at a path the squash writes.
  After the squash commit the script checks that main's tree equals the branch's tree, apart from the
  documents main changed since the branch point. Only then it
  detaches the worktree at main and deletes the branch with -D (a squash merge leaves the branch unmerged
  in git's view). -KeepBranch skips both. An editor open in the worktree stays open when the switch to main changes
  no file it reads (Content/, Config/, Source/, Plugins/, BossFight.uproject); otherwise the script asks to close it.

.EXAMPLE
  powershell -NoProfile -ExecutionPolicy Bypass -File Tools\Merge-Item.ps1 -Item Q-004 -MessageFile msg.txt -DryRun
  The message file holds the whole commit message: an English Conventional Commits subject, a blank line,
  then Korean bullets (docs/developing/workspaces.md).
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Item,
    [string]$MessageFile,
    [string]$MainWorkspace,
    [string]$TargetBranch = 'main',
    [string]$BranchPrefix = 'item/',
    [string]$RequiredFilter = 'BossFight',
    [switch]$KeepBranch,
    [switch]$DryRun
)

$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'lib\BossFightPlanning.ps1')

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

try { $id = Get-BFItemId $Item } catch { Exit-BF $_.Exception.Message 2 }
$branch = $BranchPrefix + $id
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
        # 8. Factory files belong to main.
        $mb = @(Invoke-BFGit -Repo $MainWorkspace -GitArgs @('merge-base', "refs/heads/$TargetBranch", "refs/heads/$branch"))[0]
        $touched = @(Invoke-BFGit -Repo $MainWorkspace -GitArgs @('diff', '--name-only', '--no-renames', $mb, "refs/heads/$branch"))
        $factory = @($touched | Where-Object { $script:BFFactoryFiles -contains $_ })
        if ($factory.Count -gt 0) { Add-Problem ("{0} changes factory files: {1}. Only the factory manager edits them, on {2}. Revert them on the branch." -f $branch, ($factory -join ', '), $TargetBranch) }
        else { Add-Pass "$branch does not change a factory file" }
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
        Add-Problem "$branch is not checked out in any worktree, so it has no test record. Check it out in its work worktree and run Tools\Run-Tests.ps1."
    }

    # 9. A passing Run-Tests record for the branch tip.
    if ($wt) {
        $tip = @(Invoke-BFGit -Repo $MainWorkspace -GitArgs @('rev-parse', "refs/heads/$branch"))[0]
        $recFile = Join-Path $wt.Path ("context\test-results\{0}.json" -f $tip)
        if (-not (Test-Path -LiteralPath $recFile -PathType Leaf)) {
            Add-Problem ("no test record for the branch tip {0} ({1}). Run Tools\Run-Tests.ps1 -Worktree {2}." -f $tip.Substring(0, 9), $recFile, $wt.Name)
        } else {
            $rec = $null
            try { $rec = (Read-BFUtf8 $recFile) | ConvertFrom-Json } catch { Add-Problem ("test record {0} is not valid JSON" -f $recFile) }
            if ($rec) {
                $why = @()
                if ((Get-BFProp $rec 'head') -ne $tip) { $why += ("it is for {0}" -f (Get-BFProp $rec 'head')) }
                if ((Get-BFProp $rec 'clean') -ne $true) { $why += 'the worktree had uncommitted changes' }
                $found = Get-BFProp $rec 'found'; $passed = Get-BFProp $rec 'passed'; $failed = Get-BFProp $rec 'failed'
                if (-not ($found -is [int] -or $found -is [long]) -or $found -le 0) { $why += ("found {0} tests" -f $found) }
                if ($failed -ne 0) { $why += ("{0} failed" -f $failed) }
                if ($passed -ne $found) { $why += ("{0} of {1} passed" -f $passed, $found) }
                if ((Get-BFProp $rec 'success') -ne $true) { $why += 'the record is not a success' }
                $build = Get-BFProp $rec 'build'
                if ((Get-BFProp $build 'ran') -ne $true -or (Get-BFProp $build 'exitCode') -ne 0) { $why += 'the run did not build the editor target first (-SkipBuild, or the build failed)' }
                $shippingChanges = @(Get-BFShippingChanges -Repo $MainWorkspace -Target $TargetBranch -Head $tip)
                if ($shippingChanges.Count -gt 0) {
                    $shipping = Get-BFProp $rec 'shipping'
                    if ((Get-BFProp $shipping 'ran') -ne $true) { $why += ("the branch changes code ({0}) and the record has no Shipping compile" -f (($shippingChanges | Select-Object -First 3) -join ', ')) }
                    elseif ((Get-BFProp $shipping 'exitCode') -ne 0) { $why += ("the Shipping compile failed (exit {0})" -f (Get-BFProp $shipping 'exitCode')) }
                }
                $filter = Get-BFProp $rec 'filter'
                if ($filter -cne $RequiredFilter) { $why += ("its filter is '{0}', not '{1}'" -f $filter, $RequiredFilter) }
                if ($why.Count -gt 0) { Add-Problem ("test record {0} does not pass: {1}" -f $recFile, ($why -join '; ')) }
                else {
                    Add-Pass ("tests passed at {0}: filter '{1}', {2} of {3} ({4})" -f $tip.Substring(0, 9), $filter, $passed, $found, (Get-BFProp $rec 'finished'))
                    if ($shippingChanges.Count -gt 0) { Add-Pass 'the Shipping game compiled' } else { Add-Pass 'the branch changes no code, so it needs no Shipping compile' }
                }
            }
        }
    }

    # 10. Would the squash apply? Predict it instead of letting git stop halfway.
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
            # The editor may stay open when the switch to main changes no file it reads.
            $changes = @(Get-BFEditorFileChanges -Repo $wt.Path -From 'HEAD' -To $TargetBranch)
            if ($changes.Count -gt 0) {
                Write-Warning ("An editor has {0} open (PID {1}) and the switch to {2} changes {3} file(s) it reads. Close it, then run: git -C {0} switch --detach {2}; git branch -D {4}" -f $wt.Path, $wtEditor[0].ProcessId, $TargetBranch, $changes.Count, $branch)
                exit 0
            }
            Write-Host ("An editor has {0} open (PID {1}); the switch to {2} changes no file it reads, so it stays open." -f $wt.Path, $wtEditor[0].ProcessId, $TargetBranch)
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
