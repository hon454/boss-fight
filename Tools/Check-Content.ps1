<#
.SYNOPSIS
  Checks one workspace's Content submodule: is it on the commit the main repository points at, and is it clean?

.DESCRIPTION
  The factory manager runs it for every workspace when the factory pauses and when it starts again
  (docs/developing/workspaces.md). Assign-Item.ps1, Run-Tests.ps1, Merge-Item.ps1 and Release-Item.ps1 use the same check.
  It prints the state and one FAIL line for each of these:
  - the workspace has no Content clone of its own;
  - Content has uncommitted changes or untracked files (files that Content's .gitignore names do not count);
  - Content is on another commit than HEAD of the workspace points at;
  - a merge, rebase, bisect, cherry-pick or revert is in progress in Content;
  - lfs.storage of the clone is not the shared folder (<shared folder>\ContentLfs, or BOSSFIGHT_CONTENT_LFS);
  - Content is not on the expected branch: main in the main workspace, the worktree's own branch in a worktree that has
    one. A free worktree needs no branch;
  - the repository settings submodule.recurse=true and push.recurseSubmodules=check are missing.
  Below them it prints what to do about the commit, the branch and the settings. The step depends on the workspace and on
  the direction: Content ahead of the pointer in a worktree, ahead in the main workspace, or behind.
  A merge that stopped halfway (the merge record of Merge-Item.ps1) is printed as a note, with the commit that main pointed
  at before it. When somebody committed the Content pointer of that item by hand, the main workspace gets a FAIL line, also
  when files of the item changed there later. When that merge was undone, or ended with its branch left, the note stays until
  the item is released, and the main workspace gets the command.
  While a merge or a release runs, the script says so and gives no steps. When a lock is left of a process that is gone, the
  script says that and goes on.
  Exit 0 when all is well or when Content is a plain folder, 1 otherwise. It reads only.

.EXAMPLE
  powershell -NoProfile -ExecutionPolicy Bypass -File Tools\Check-Content.ps1 -Workspace G:\BossFightWorkTree1
#>
[CmdletBinding()]
param([string]$Workspace)

$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'lib\BossFightTools.ps1')

if (-not $Workspace) { $Workspace = Join-Path $PSScriptRoot '..' }
$ws = Get-BFWorkspace -Path $Workspace
$state = Get-BFContentState -Workspace $ws.Root
if (-not $state.IsSubmodule) { Write-Host ("{0}: Content is a plain folder, nothing to check." -f $ws.Root); exit 0 }

Write-Host ("Content of {0}" -f $ws.Root)
Write-Host ("  points at    {0}" -f $state.Pinned)
Write-Host ("  is on        {0} ({1})" -f $state.Head, $(if ($state.Branch) { $state.Branch } else { 'detached' }))
Write-Host ("  changes      {0} tracked, {1} untracked" -f $state.Tracked.Count, $state.Untracked.Count)
Write-Host ("  lfs.storage  {0}" -f $state.LfsStorage)

$problems = @(Get-BFContentWorkspaceProblems -Info $ws -State $state)
foreach ($p in $problems) { Write-Host ("  FAIL  " + $p) }
$record = Get-BFMergeRecord -MainWorkspace $ws.Main.Path
$lock = Get-BFMergeLock -MainWorkspace $ws.Main.Path
$running = ($lock -and $lock.Running)
if ($lock) { Write-Host "  note  $($lock.Text)" }
if ($lock -and -not $running) { Write-Host '        The section on merging in docs/developing/workspaces.md says when to delete the lock.' }
if (-not $record -or -not $record.Live -or $running) { $record = $null }
if ($record) {
    $text = Get-BFMergeRecordText $record
    if ($record.From) { $text += "$(if ($record.Started) { ", started $($record.Started)" }). Before it main pointed at $($record.From)" }
    if (@('pointer', 'partly') -contains $record.State -and $ws.IsMain) { $problems += $text; Write-Host "  FAIL  $text" }
    else { Write-Host "  note  $text" }
    if (@('pointer', 'partly', 'undone', 'leftover') -contains $record.State -and $ws.IsMain) { Write-Host ("        " + (Get-BFMergeRecordGuide $record)) }
}
if ($problems.Count -gt 0) {
    if ($running) { Write-Host '        Wait until it ends, then run Tools\Check-Content.ps1 again.'; exit 1 }
    $expect = if ($ws.IsMain) { $script:BFContentMain } else { $ws.Branch }
    foreach ($g in @(Get-BFContentGuides -State $state -MainWorkspace $ws.Main.Path -ExpectBranch $expect -Record $record)) { Write-Host ("        " + $g) }
    if (($state.HasClone -and -not $state.LfsShared) -or @(Get-BFContentConfigProblems -Repo $ws.Root).Count -gt 0) { Write-Host '        Run Tools\Set-ContentConfig.ps1.' }
    exit 1
}
Write-Host '  ok'
exit 0
