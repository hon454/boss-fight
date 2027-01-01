<#
.SYNOPSIS
  Checks that item/<Q-NNN> may be merged, squash-merges it into main in the main workspace,
  then frees its work worktree and deletes the branch.

.DESCRIPTION
  The script refuses unless all of these hold (docs/developing/workspaces.md, the section on merging):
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
  8. The branch does not change a factory file (docs/queue.json, docs/needs-human.md, docs/play-check.md,
     docs/inbox.md, docs/factory-log.md, docs/worklist.md) between its merge base with main and its tip. Only the factory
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
  When Content is a submodule, these must hold too:
  11. The worktree's Content is clean, on its branch item/<Q-NNN>, and on the commit that the branch points at.
  12. The test record names that same Content commit.
  13. The main workspace's Content is on its branch main, clean, and on the commit main points at. It may be further along
      only when this item's own merge stopped halfway (see below) and the branch's Content contains that commit.
  14. The main workspace's Content can be fast-forwarded to the branch's Content commit. When it cannot, another item landed
      first: merge the Content commit that main points at into the item's Content, commit the new pointer, merge main,
      test again.
  15. Both clones use the shared LFS folder, and it holds every LFS file of that commit, whole.
  In every case this must hold too:
  16. The public guard (Tools\Check-PublicGuard.ps1) finds nothing in the message file, in what the branch adds since its merge
     base with main, and in the e-mail address of the main repository. The Git hooks would refuse the squash commit for the
     same reasons, but only after Content was moved. Without the private lists the script warns and checks only the kinds of file.
  The script then first fast-forwards the main workspace's Content (commits come from the worktree by path, nothing is pushed
  or downloaded) and squashes main after that. When the squash or the commit fails (exit 4), fix the cause and run the
  script again: it goes on from there. Staged changes are accepted then only when they are exactly this squash.
  At the end main's pointer and the main workspace's Content must be the same commit.
  Right before it moves that Content the script writes a merge record (bossfight-merge-content.json in the git common dir:
  item, branch, the pointer before the move, the new commit, the time). It deletes the record after that last check.
  A record that is left means a merge that stopped halfway. Only its item goes on then, also with new commits on its branch;
  every other item is refused. When Content is ahead of main's pointer and there is no record, every item is refused.
  The branch main of the main workspace's Content counts as well as its HEAD: git submodule update takes only HEAD back.
  The same holds when somebody committed the item's Content pointer on main by hand. The item then lands under the usual
  conditions, but not when its files were changed on main after that.
  When the merge was undone (docs/developing/workspaces.md) and the item's branch is still there, every item is refused, that
  one too, until Release-Item.ps1 released the branch. Its Content commit is in the history of main's Content then, so taking
  main's Content in would drop its assets, and its code would land without them.
  Without a record the script looks at commits only: when a Content commit that the branch pointed at before main did is in the
  history of the one that main points at, the branch is refused in the same way. Its merge stopped and was undone, or it is an
  undone branch that somebody made again. A branch that was merged with -KeepBranch looks the same once other items landed.
  When the merge ended, its branch is gone, or it never moved Content, the record is old: the script says so and deletes it.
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
. (Join-Path $PSScriptRoot 'lib\BossFightGuard.ps1')

# The message is checked before anything is staged: a failed commit after the squash would leave main half-merged.
if (-not $DryRun) {
    if (-not $MessageFile) { Exit-BF 'Give -MessageFile: the whole commit message (English subject, blank line, Korean bullets).' 2 }
    if (-not (Test-Path -LiteralPath $MessageFile -PathType Leaf)) { Exit-BF "Message file not found: $MessageFile" 2 }
    if (-not ((Get-Content -Raw -LiteralPath $MessageFile) -match '\S')) { Exit-BF "Message file is empty: $MessageFile" 2 }
    $MessageFile = (Resolve-Path -LiteralPath $MessageFile).Path
}
$guardList = Read-BFGuardList
$guardNote = Get-BFGuardListNote $guardList
if ($guardNote) { [Console]::Error.WriteLine("Public guard: warning: $guardNote. Not everything was checked.") }
if (-not $DryRun) {
    $guardReport = New-BFGuardReport $guardList
    Test-BFGuardMessage $guardReport $guardList (Read-BFUtf8 $MessageFile)
    if ($guardReport.Findings.Count -gt 0) {
        Write-BFGuardFindings $guardReport
        Exit-BF "The public guard refuses the message file $MessageFile. Nothing was merged." 2
    }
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
$content = Test-BFContentSubmodule -Workspace $MainWorkspace
$branchPin = $null
$resume = $false
$record = $null
$settle = $false   # The record is of a merge that was undone, or undone in part, or ended with its branch left.
$stranded = $null  # An own Content commit of the branch that main has in its history without a record (Get-BFContentStranded).
function Test-BFDocPath([string]$p) { return ($p.StartsWith('docs/') -or $p.EndsWith('.md')) }
function Add-Problem([string]$m) { [void]$problems.Add($m); Write-Host ("  FAIL  " + $m) }
function Add-Pass([string]$m) { Write-Host ("  ok    " + $m) }
function Test-ContentTaken {
    # Does the branch's Content have the commit that the target branch points at?
    $w = $all | Where-Object { $_.Branch -eq $branch } | Select-Object -First 1
    $theirs = Get-BFContentPin -Repo $MainWorkspace -Commit "refs/heads/$TargetBranch"
    $ours = Get-BFContentPin -Repo $MainWorkspace -Commit "refs/heads/$branch"
    return ($w -and $theirs -and $ours -and (Test-BFContentClone -Workspace $w.Path) -and (Test-BFContentAncestor -Workspace $w.Path -Also $MainWorkspace -Commit $theirs -Of $ours))
}
function Add-Guide([string[]]$lines) { foreach ($l in $lines) { Write-Host ("        " + $l) } }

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
    if ($content) { $record = Resolve-BFMergeRecord -MainWorkspace $MainWorkspace -TargetBranch $TargetBranch -DryRun:$DryRun }
    if ($record) { $settle = (@('undone', 'partly', 'leftover') -contains $record.State) }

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
    if ($content -and $staged.Count -gt 0) {
        # A squash of this branch that was staged but not committed is finished instead of refused.
        $index = @(Invoke-BFGit -Repo $MainWorkspace -GitArgs @('write-tree') -AllowFail)
        if ($global:BFLastGitExit -eq 0) {
            $squash = @(Invoke-BFGit -Repo $MainWorkspace -GitArgs @('merge-tree', '--write-tree', '--name-only', '--no-messages', $TargetBranch, $branch) -AllowFail)
            $resume = ($global:BFLastGitExit -eq 0 -and $squash[0] -eq $index[0])
        }
    }
    if ($resume) { Add-Pass 'the staged changes are exactly the squash of this branch (an interrupted merge); the script will commit them' }
    elseif ($staged.Count -gt 0) {
        Add-Problem ("main workspace has staged changes: {0}" -f ($staged -join ', '))
        if ($record -and $record.Branch -ieq $branch) {
            Add-Guide ("The merge of $branch stopped halfway, so they can be the squash of an older state of the branch. Do not reset. Ask the user first. " +
                'When the user agrees, take the staged files out in the way docs/developing/workspaces.md gives, then run this script again.')
        }
    }
    else { Add-Pass 'no staged changes in main workspace' }
    $assetDirty = @(Invoke-BFGit -Repo $MainWorkspace -GitArgs (@('status', '--porcelain', '--untracked-files=all', '--') + $guarded))
    if ($content) {
        # Content itself is judged below. After an interrupted merge, entries that are only staged belong to the squash.
        $assetDirty = @($assetDirty | Where-Object { $_.Substring(3) -cne 'Content' -and -not ($resume -and $_[1] -eq ' ') })
    }
    if ($assetDirty.Count -gt 0) { Add-Problem ("main workspace has asset or code changes: {0}" -f (($assetDirty | Select-Object -First 10) -join '; ')) }
    else { Add-Pass 'no asset or code changes in main workspace' }
    $otherDirty = @(Invoke-BFGit -Repo $MainWorkspace -GitArgs @('status', '--porcelain', '--untracked-files=no'))
    if ($otherDirty.Count -gt 0) { Write-Host ("  note  other tracked changes in main workspace (not blocking): {0}" -f (($otherDirty | Select-Object -First 5) -join '; ')) }

    # 5-6. Branch state.
    Invoke-BFGit -Repo $MainWorkspace -GitArgs @('show-ref', '--verify', '--quiet', "refs/heads/$branch") -AllowFail | Out-Null
    if ($global:BFLastGitExit -ne 0) {
        Add-Problem "branch $branch does not exist"
    } else {
        $ahead = [int]@(Invoke-BFGit -Repo $MainWorkspace -GitArgs @('rev-list', '--count', "$TargetBranch..$branch"))[0]
        # With a Content submodule: an item that would add nothing is told so here. Its Content pointer can be on main by hand, and
        # then the commit after the squash would fail each time.
        $empty = $false
        if ($content -and $ahead -gt 0) {
            $whole = @(Invoke-BFGit -Repo $MainWorkspace -GitArgs @('merge-tree', '--write-tree', '--name-only', '--no-messages', $TargetBranch, $branch) -AllowFail)
            $empty = ($global:BFLastGitExit -eq 0 -and $whole[0] -eq @(Invoke-BFGit -Repo $MainWorkspace -GitArgs @('rev-parse', ($TargetBranch + '^{tree}')))[0])
        }
        if ($content -and -not $record) { $stranded = Get-BFContentStranded -MainWorkspace $MainWorkspace -TargetBranch $TargetBranch -Branch $branch }
        Invoke-BFGit -Repo $MainWorkspace -GitArgs @('merge-base', '--is-ancestor', $TargetBranch, $branch) -AllowFail | Out-Null
        if ($empty) {
            Add-Problem ("{0} has every change of {1} already, so there is nothing to commit. Free the worktree: Tools\Release-Item.ps1 -Item {2}" -f $TargetBranch, $branch, $id)
        } elseif ($stranded) {
            Add-Problem ("Content commit {0} of {1} is in the history of what {2} points at already, and no merge record says why. The merge of {1} stopped and was undone, or {1} was merged once and kept. When {1} takes in the Content of {2}, git drops its assets, and its code would land without them." -f (Format-BFHash $stranded), $branch, $TargetBranch)
            Add-Guide ("Do not merge this branch. Release it (Tools\Release-Item.ps1 -Item {0}, with -DiscardUnmerged only after the user agreed), assign the item again, and put its code and its assets in again in the order of docs/developing/workspaces.md. Its old Content commit is {1}." -f $id, $stranded)
        } elseif ($global:BFLastGitExit -eq 0) {
            Add-Pass "$branch contains the tip of $TargetBranch"
        } elseif ($settle -and $record.Branch -ieq $branch) {
            # The branch must not take main in. The Content lines below say what to do.
            Write-Host ("  note  {0} moved on since the branch point of {1}" -f $TargetBranch, $branch)
        } else {
            # Shared documents land on main directly all night; only a code or asset drift needs a rebuild.
            $base = @(Invoke-BFGit -Repo $MainWorkspace -GitArgs @('merge-base', $TargetBranch, $branch))[0]
            $drift = @(Invoke-BFGit -Repo $MainWorkspace -GitArgs @('diff', '--name-only', $base, $TargetBranch))
            $nonDoc = @($drift | Where-Object { -not (Test-BFDocPath $_) })
            if ($nonDoc.Count -eq 0) {
                $docDrift = $drift
                Add-Pass ("{0} changed only documents since the branch point ({1} file(s)); the squash merges them 3-way" -f $TargetBranch, $drift.Count)
            } elseif ($content -and $nonDoc -contains 'Content' -and -not (Test-ContentTaken)) {
                # git merge main first would end in a conflict of the pointers, or leave Content behind the new one.
                Add-Problem ("{0} changed code, assets, Config or Tools since the branch point ({1}), and Content is among them. Content comes first, as the Content lines below say (the order is in docs/developing/workspaces.md). Merge {0} into {2} only after that, build, test, then retry." -f $TargetBranch, (($nonDoc | Select-Object -First 5) -join ', '), $branch)
            } else {
                Add-Problem ("{0} changed code, assets, Config or Tools since the branch point ({1}). Merge {0} into {2} in its worktree, build, test, then retry." -f $TargetBranch, (($nonDoc | Select-Object -First 5) -join ', '), $branch)
            }
        }
        if ($ahead -eq 0) { Add-Problem "$branch has no commits beyond $TargetBranch" } else { Add-Pass "$branch is $ahead commit(s) ahead" }
        # 8. Factory files belong to main.
        $mb = @(Invoke-BFGit -Repo $MainWorkspace -GitArgs @('merge-base', "refs/heads/$TargetBranch", "refs/heads/$branch"))[0]
        $touched = @(Invoke-BFGit -Repo $MainWorkspace -GitArgs @('diff', '--name-only', '--no-renames', $mb, "refs/heads/$branch"))
        $factory = @($touched | Where-Object { $script:BFFactoryFiles -contains $_ })
        if ($factory.Count -gt 0) { Add-Problem ("{0} changes factory files: {1}. Only the factory manager edits them, on {2}. Revert them on the branch." -f $branch, ($factory -join ', '), $TargetBranch) }
        else { Add-Pass "$branch does not change a factory file" }

        # 16. The public guard, before Content moves.
        $guardReport = New-BFGuardReport $guardList
        Test-BFGuardIdentity $guardReport $guardList $MainWorkspace
        Test-BFGuardDiff $guardReport $guardList $MainWorkspace "diff $mb refs/heads/$branch" -PlainContent:(-not $content)
        if ($guardReport.Findings.Count -gt 0) {
            Add-Problem ("the public guard found {0} thing(s) that must not become public" -f $guardReport.Findings.Count)
            Add-Guide @($guardReport.Findings | Select-Object -First 20)
        } else { Add-Pass 'the public guard finds nothing in what the branch adds' }
    }

    # 7. The branch's worktree.
    $wt = $all | Where-Object { $_.Branch -eq $branch } | Select-Object -First 1
    $rec = $null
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

    # 11-15. Content as a submodule.
    if ($wt) {
        $branchPin = Get-BFContentPin -Repo $MainWorkspace -Commit "refs/heads/$branch"
        if ([bool]$branchPin -ne $content) { Add-Problem ("Content is a submodule on only one of {0} and {1}. This script does not merge that change." -f $TargetBranch, $branch) }
    }
    if ($content -and $wt -and $branchPin) {
        $pinText = Format-BFHash $branchPin
        $wtState = Get-BFContentState -Workspace $wt.Path
        $wtBad = @(Get-BFContentProblems -State $wtState -ExpectBranch $branch)
        foreach ($p in $wtBad) { Add-Problem $p }
        if ($wtState.HasClone -and $wtState.Branch -cne $branch) {
            $contentTip = Get-BFContentBranchTip -Workspace $wt.Path -Branch $branch
            if (-not $contentTip) { Add-Problem ("{0}\Content has no branch {1}" -f $wt.Path, $branch) }
            elseif ($contentTip -ne $branchPin) { Add-Problem ("{0} in {1}\Content is at {2}, but the branch points at Content commit {3}" -f $branch, $wt.Path, (Format-BFHash $contentTip), $pinText) }
        }
        Add-Guide @(Get-BFContentGuides -State $wtState -MainWorkspace $MainWorkspace -ExpectBranch $branch)
        if ($wtState.HasClone -and -not $wtState.LfsShared) { Add-Guide 'Run Tools\Set-ContentConfig.ps1.' }
        if ($wtBad.Count -eq 0) { Add-Pass ("{0}\Content is clean, on {1} at {2}" -f $wt.Path, $branch, $pinText) }

        if ($rec) {
            $tested = Get-BFProp (Get-BFProp $rec 'content') 'commit'
            if ($tested -ne $branchPin) { Add-Problem ("test record {0} is for Content commit {1}, but the branch points at {2}. Run Tools\Run-Tests.ps1 again." -f $recFile, (Format-BFHash $tested), $pinText) }
            else { Add-Pass ("the tests ran on Content commit {0}" -f $pinText) }
        }

        $mainState = Get-BFContentState -Workspace $MainWorkspace
        $mainBad = @(Get-BFContentProblems -State $mainState -IgnoreMismatch -ExpectBranch $script:BFContentMain)
        foreach ($p in $mainBad) { Add-Problem $p }
        if ($mainState.HasClone -and -not $mainState.LfsShared) { Add-Guide 'Run Tools\Set-ContentConfig.ps1.' }
        if ($mainState.HasClone -and $mainState.Head -and $wtState.HasClone) {
            $forward = Test-BFContentAncestor -Workspace $wt.Path -Also $MainWorkspace -Commit $mainState.Head -Of $branchPin
            $goesOn = $true
            $guide = ($mainState.Branch -cne $script:BFContentMain)
            $known = $record
            if ($record -and ($settle -or $record.Branch -ine $branch)) {
                # Also when Content's HEAD is on the commit main points at: the commit of that merge is then on Content's main,
                # or main got its pointer without its code.
                $goesOn = $false
                $first = if ($settle) { 'No item can be merged before that is settled.' } else { 'Finish that merge first.' }
                Add-Problem ("{0}. {1} is on {2} and {3} points at {4}. {5}" -f (Get-BFMergeRecordText $record), $mainState.Path, (Format-BFHash $mainState.Head), $TargetBranch, (Format-BFHash $mainState.Pinned), $first)
                $guide = ($guide -or -not $mainState.Matches)
                if (-not $guide -or -not (Test-BFContentAncestor -Workspace $MainWorkspace -Commit $mainState.Pinned -Of $mainState.Head)) { Add-Guide @(Get-BFMergeRecordGuide $record) }
            } elseif (-not $mainState.Matches) {
                # Content that is further along than main points at has not landed. Only the item whose merge moved it there may
                # go on: under any other item those assets would land without the code that belongs to them.
                $goesOn = $false
                $guide = $true
                $known = $null
                $on = Format-BFHash $mainState.Head
                $ahead = ((Get-BFContentDirection -Workspace $MainWorkspace -Also $wt.Path -Head $mainState.Head -Pin $mainState.Pinned) -eq 'ahead')
                if (-not $ahead) {
                    Add-Problem ("{0} is on {1}, but {2} points at {3}, and {1} is not ahead of that commit" -f $mainState.Path, $on, $TargetBranch, (Format-BFHash $mainState.Pinned))
                } elseif (-not $record) {
                    Add-Problem ("{0} is on {1}, ahead of {2} that {3} points at, and no merge left a record. Nobody knows who moved it, so no item can be merged." -f $mainState.Path, $on, (Format-BFHash $mainState.Pinned), $TargetBranch)
                } elseif (-not (Test-BFContentAncestor -Workspace $wt.Path -Also $MainWorkspace -Commit $mainState.Head -Of $record.To)) {
                    Add-Problem ("{0} is on {1}, but the merge of {2} that stopped halfway moved it to {3}. Nobody knows who moved it on, so no item can be merged." -f $mainState.Path, $on, $branch, (Format-BFHash $record.To))
                } elseif (-not $forward) {
                    $guide = $false
                    Add-Problem ("{0} is on {1}, where the merge of {2} that stopped halfway moved it, but the branch's Content commit {3} does not contain that commit" -f $mainState.Path, $on, $branch, $pinText)
                    Add-Guide ("Take it back into the branch: git -C {0} fetch {1} {2}, then git -C {0} merge {3}, then commit the new pointer and test again. Only when the item is given up: undo its merge in the order of docs/developing/workspaces.md." -f (Format-BFArg $wtState.Path), (Format-BFArg $mainState.Path), $script:BFContentMain, $mainState.Head)
                } else {
                    $goesOn = $true
                    $guide = ($mainState.Branch -cne $script:BFContentMain)
                    $known = $record
                    Write-Host ("  note  {0} is already on {1} (an interrupted merge of {2}); the script goes on from there" -f $mainState.Path, $on, $branch)
                }
            } elseif ($stranded) {
                # Said above. The order for an item that landed later must not be given here.
                $goesOn = $false
            } elseif (-not $forward) {
                Add-Problem (("{0} is on {1} and cannot be fast-forwarded to {2}: another item changed Content first. In {3}: " +
                    "(1) git -C Content fetch {7} {4}, then git -C Content merge {5}; (2) git add Content and commit the new pointer; (3) git merge {6}. " +
                    "Then run Tools\Run-Tests.ps1 again and retry.") -f $mainState.Path, (Format-BFHash $mainState.Head), $pinText, $wt.Path, $script:BFContentMain, $mainState.Pinned, $TargetBranch, (Format-BFArg $mainState.Path))
            }
            if ($guide) { Add-Guide @(Get-BFContentGuides -State $mainState -MainWorkspace $MainWorkspace -ExpectBranch $script:BFContentMain -Record $known) }
            if ($record -and $record.State -eq 'pointer' -and $goesOn) { Write-Host ("  note  {0}; the script lands the rest of it" -f (Get-BFMergeRecordText $record)) }
            if ($goesOn -and $forward -and $mainBad.Count -eq 0) { Add-Pass ("{0} can be fast-forwarded to {1}" -f $mainState.Path, $pinText) }
        }
        if ($wtBad.Count -eq 0) {
            $noLfs = @(Get-BFContentMissingLfs -Workspace $wt.Path -Commit $branchPin)
            if ($noLfs.Count -gt 0) { Add-Problem ("{0} LFS file(s) of Content commit {1} are missing or damaged in {2} (first: {3})" -f $noLfs.Count, $pinText, (Get-BFContentLfsRoot), $noLfs[0]) }
            else { Add-Pass 'the shared LFS folder holds every LFS file of that commit' }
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
            $local = @(Invoke-BFGit -Repo $MainWorkspace -GitArgs @('status', '--porcelain', '--untracked-files=all') |
                Where-Object { -not ($content -and ($_.Substring(3) -ceq 'Content' -or ($resume -and $_[1] -eq ' '))) } | ForEach-Object {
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

    # Content first, only by fast-forward. If main fails after this, the next run finds Content already there.
    $retry = ''
    if ($content) {
        $retry = " $($mainState.Path) is already on the item's commit. Fix the cause, then run this script again: it goes on from here. Until then, name the paths of every commit on $TargetBranch (git commit -- <path>): git commit -a would take the Content pointer along."
        try {
            Copy-BFContentCommit -From $wt.Path -To $MainWorkspace -Branch $branch -Commit $branchPin
            # Written before the move, so that a move is never without a record. The first pointer stays when the item goes on.
            if ($mainState.Head -ne $branchPin) {
                $from = if ($record -and $record.From) { $record.From } else { $mainState.Pinned }
                Write-BFMergeRecord -MainWorkspace $MainWorkspace -Item $id -Branch $branch -From $from -To $branchPin
            }
            $null = Invoke-BFContentGit -Workspace $MainWorkspace -GitArgs @('merge', '--ff-only', $branchPin)
            $now = @(Invoke-BFContentGit -Workspace $MainWorkspace -GitArgs @('rev-parse', 'HEAD'))[0]
            if ($now -ne $branchPin) { throw "Content is on $now after the fast-forward." }
        } catch {
            [Console]::Error.WriteLine($_.Exception.Message)
            # When Content did not move, there is nothing to go on from.
            $left = Get-BFMergeRecord -MainWorkspace $MainWorkspace -TargetBranch $TargetBranch
            if ($left -and -not $left.Live) { Remove-Item -LiteralPath $left.Path }
            Exit-BF ("{0} could not be fast-forwarded to {1}. {2} got no commit. {3}" -f $mainState.Path, $branchPin, $TargetBranch, (Get-BFContentStand -Workspace $MainWorkspace)) 4
        }
        Write-Host ("Content: {0} is on {1}" -f $mainState.Path, $pinText)
    }

    # Squash merge and commit.
    if ($resume) { Write-Host 'The squash is staged already.'; $global:BFLastGitExit = 0 }
    else { Invoke-BFGit -Repo $MainWorkspace -GitArgs @('merge', '--squash', $branch) -AllowFail | Out-Null }
    if ($global:BFLastGitExit -ne 0) {
        $gitErr = $global:BFLastGitError
        $left = @(Invoke-BFGit -Repo $MainWorkspace -GitArgs @('diff', '--cached', '--name-only')) + @(Invoke-BFGit -Repo $MainWorkspace -GitArgs @('ls-files', '-u'))
        [Console]::Error.WriteLine($gitErr)
        if ($left.Count -eq 0 -and $content) { Exit-BF ("git refused the squash of {0}; {1} was not changed.{2}" -f $branch, $TargetBranch, $retry) 4 }
        if ($left.Count -eq 0) { Exit-BF ("git refused the squash of {0}; nothing was changed. Fix the cause above, then retry." -f $branch) 4 }
        Exit-BF ("git stopped the squash of {0} halfway; {1} is left with staged or conflicted files. Do not reset without asking the user." -f $branch, $MainWorkspace) 4
    }
    Invoke-BFGit -Repo $MainWorkspace -GitArgs @('commit', '-F', $MessageFile) -AllowFail | Out-Null
    if ($global:BFLastGitExit -ne 0) {
        [Console]::Error.WriteLine($global:BFLastGitError)
        if ($content) { Exit-BF ("The squash of {0} is staged in {1} but the commit failed.{2} Do not reset without asking the user." -f $branch, $MainWorkspace, $retry) 4 }
        Exit-BF ("The squash of {0} is staged in {1} but the commit failed. Fix the cause, then finish it with: git -C {2} commit -F <message file>. Do not reset without asking the user." -f $branch, $MainWorkspace, (Format-BFArg $MainWorkspace)) 4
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
    if ($content) {
        $after = @(Get-BFContentProblems -State (Get-BFContentState -Workspace $MainWorkspace) -ExpectBranch $script:BFContentMain)
        if ($after.Count -gt 0) {
            Write-Warning ("After the merge: {0}. Kept the branch and the worktree as they are." -f ($after -join '; '))
            exit 4
        }
        $done = Get-BFMergeRecordPath -MainWorkspace $MainWorkspace
        if (Test-Path -LiteralPath $done) { Remove-Item -LiteralPath $done }
        Write-Host ("{0} points at Content commit {1}, and the main workspace's Content is on it." -f $TargetBranch, $pinText)
    }
    if ($KeepBranch) { Write-Host 'Kept the branch (-KeepBranch).'; exit 0 }

    # Free the worktree, then delete the branch.
    if ($wt) {
        $wtEditor = @(Get-BFEditorProcesses -Project (Join-Path $wt.Path 'BossFight.uproject'))
        if ($wtEditor.Count -gt 0) {
            # The editor may stay open when the switch to main changes no file it reads.
            $changes = @(Get-BFEditorFileChanges -Repo $wt.Path -From 'HEAD' -To $TargetBranch)
            if ($changes.Count -gt 0 -and $content) {
                Write-Warning ("An editor has {0} open (PID {1}) and the switch to {2} changes {3} file(s) it reads. Close it, then run: Tools\Release-Item.ps1 -Item {4}" -f $wt.Path, $wtEditor[0].ProcessId, $TargetBranch, $changes.Count, $id)
                exit 0
            }
            if ($changes.Count -gt 0) {
                Write-Warning ("An editor has {0} open (PID {1}) and the switch to {2} changes {3} file(s) it reads. Close it, then run: git -C {5} switch --detach {2}; git branch -D {4}" -f $wt.Path, $wtEditor[0].ProcessId, $TargetBranch, $changes.Count, $branch, (Format-BFArg $wt.Path))
                exit 0
            }
            Write-Host ("An editor has {0} open (PID {1}); the switch to {2} changes no file it reads, so it stays open." -f $wt.Path, $wtEditor[0].ProcessId, $TargetBranch)
        }
        try { Switch-BFWorkspace -Workspace $wt.Path -MainWorkspace $MainWorkspace -TargetBranch $TargetBranch }
        catch {
            if (-not $content) { throw }
            [Console]::Error.WriteLine($_.Exception.Message)
            Exit-BF ("The merge is done, but {0} was not freed. Fix the cause, then run: Tools\Release-Item.ps1 -Item {1}" -f $wt.Path, $id) 4
        }
        Write-Host ("Detached {0} at {1}" -f $wt.Path, $TargetBranch)
    }
    Invoke-BFGit -Repo $MainWorkspace -GitArgs @('branch', '-D', $branch) | Out-Null
    Write-Host "Deleted $branch (all of it is on $TargetBranch)."
    if ($content) {
        if (Remove-BFContentBranch -Workspace $wt.Path -Branch $branch -Tip $branchPin) { Write-Host ("Deleted {0} in {1}\Content." -f $branch, $wt.Path) }
        else { Exit-BF ("The merge is done, but the branch {0} is still in {1}\Content: it got a new commit, or git refused. Look at it, then delete it by hand." -f $branch, $wt.Path) 4 }
    }
    exit 0
} finally {
    if ($lockStream) { $lockStream.Dispose() }
    Remove-Item -LiteralPath $lock -ErrorAction SilentlyContinue
}
