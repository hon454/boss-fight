<#
.SYNOPSIS
  Creates spec/<spec name> from main and checks it out in a free delegated worktree.

.DESCRIPTION
  A delegated worktree is free when all of these hold:
  - HEAD is detached (no branch checked out);
  - it has no tracked changes;
  - no editor has its .uproject open.
  Before assigning, the script compares the spec's asset-folder row with the spec checked out in every
  occupied delegated worktree. Any prefix overlap stops the assignment.
  The spec is read from the target branch (main), so it must be committed there.
  The script does not edit the spec. The coordinator writes the worktree into the spec's table.

.EXAMPLE
  powershell -NoProfile -ExecutionPolicy Bypass -File Tools\Assign-Spec.ps1 -Spec docs/specs/2026-12-11-minimal-dragon.md
.EXAMPLE
  pwsh -File Tools\Assign-Spec.ps1 -Spec 2026-12-11-minimal-dragon -Worktree G:\BossFightWorkTree2 -DryRun
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Spec,
    [string]$MainWorkspace,
    [string]$TargetBranch = 'main',
    [string]$Worktree,
    [string]$BranchPrefix = 'spec/',
    [switch]$AllowDraft,
    [switch]$AllowUnknownOverlap,
    [switch]$DryRun
)

$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'lib\BossFightTools.ps1')
$W = $script:BFWord

if (-not $MainWorkspace) { $MainWorkspace = (Get-BFWorkspace -Path (Join-Path $PSScriptRoot '..')).Main.Path }
$MainWorkspace = ConvertTo-BFPath $MainWorkspace
$all = Get-BFWorktrees -Repo $MainWorkspace
if ($all[0].Path -ine $MainWorkspace) { throw "$MainWorkspace is not the main worktree (that is $($all[0].Path))." }

$name = Get-BFSpecName $Spec
$branch = $BranchPrefix + $name
$specPath = "docs/specs/$name.md"

# 1. The spec on the target branch.
$text = @(Invoke-BFGit -Repo $MainWorkspace -GitArgs @('show', "${TargetBranch}:$specPath") -AllowFail) -join "`n"
if ($global:BFLastGitExit -ne 0) { Exit-BF "$specPath is not on $TargetBranch. Commit the spec to $TargetBranch first." 2 }
$status = Get-BFSpecTableValue -Text $text -Key $W.Status
if ($status -ne $W.Approved -and -not $AllowDraft) {
    Exit-BF ("Spec status is '{0}', not approved. -AllowDraft assigns anyway (premise checks)." -f $status) 2
}
$rawFolders = Get-BFSpecTableValue -Text $text -Key $W.AssetFolders
if ($null -eq $rawFolders) {
    Exit-BF "The spec has no asset-folder row in its top table. Add it (see docs/developing/spec-template.md)." 2
}
if ($rawFolders.Contains($W.Backtick)) {
    Exit-BF "The asset-folder row still holds the TEMPLATE guidance. Replace it with the folders." 2
}
$mineFolders = Get-BFAssetFolders -Text $text -Key $W.AssetFolders -NoneWord $W.None
if ($null -eq $mineFolders) {
    Exit-BF ("The asset-folder row has no folder in backticks: '{0}'. Write each folder in backticks, or the none word in backticks." -f $rawFolders) 2
}

# 2. The branch must not exist yet.
Invoke-BFGit -Repo $MainWorkspace -GitArgs @('show-ref', '--verify', '--quiet', "refs/heads/$branch") -AllowFail | Out-Null
if ($global:BFLastGitExit -eq 0) { Exit-BF "Branch $branch already exists." 2 }

# 3. Delegated worktrees: free ones, and overlap with occupied ones.
$delegated = @($all | Where-Object { -not $_.IsMain -and $null -ne $_.Index } | Sort-Object Index)
if ($delegated.Count -eq 0) { Exit-BF "No delegated worktree ('<Main>WorkTree<N>') exists." 2 }
$free = @()
$blocked = $false
foreach ($wt in $delegated) {
    $project = Join-Path $wt.Path 'BossFight.uproject'
    $editor = @(Get-BFEditorProcesses -Project $project)
    $dirty = @(Invoke-BFGit -Repo $wt.Path -GitArgs @('status', '--porcelain', '--untracked-files=no'))
    if ($wt.Detached) {
        if ($dirty.Count -gt 0) { Write-Host ("{0}: detached but has tracked changes, not free" -f $wt.Path); continue }
        if ($editor.Count -gt 0) { Write-Host ("{0}: detached but an editor is open (PID {1}), not free" -f $wt.Path, $editor[0].ProcessId); continue }
        $free += $wt
        Write-Host ("{0}: free (port {1})" -f $wt.Path, $wt.Port)
        continue
    }
    # Occupied: compare asset folders with the spec of its branch.
    $other = $null
    if ($wt.Branch -like "$BranchPrefix*") {
        try { $otherName = Get-BFSpecName ($wt.Branch.Substring($BranchPrefix.Length)) } catch { $otherName = $null }
        if ($otherName) {
            $otherText = @(Invoke-BFGit -Repo $MainWorkspace -GitArgs @('show', "$($wt.Branch):docs/specs/$otherName.md") -AllowFail) -join "`n"
            if ($global:BFLastGitExit -ne 0) {
                $otherText = @(Invoke-BFGit -Repo $MainWorkspace -GitArgs @('show', "$($wt.Branch):docs/specs/archive/$otherName.md") -AllowFail) -join "`n"
            }
            if ($global:BFLastGitExit -eq 0) { $other = Get-BFAssetFolders -Text $otherText -Key $W.AssetFolders -NoneWord $W.None }
        }
    }
    if ($null -eq $other) {
        $msg = "{0}: on {1}, its asset folders are unknown" -f $wt.Path, $wt.Branch
        if ($AllowUnknownOverlap) { Write-Warning $msg } else { Write-Host ($msg + ' -> stop (-AllowUnknownOverlap skips)'); $blocked = $true }
        continue
    }
    $pairs = @(Test-BFFolderOverlap -A $mineFolders -B $other)
    if ($pairs.Count -gt 0) {
        Write-Host ("{0}: on {1}, asset folders overlap: {2}" -f $wt.Path, $wt.Branch, ($pairs -join '; '))
        $blocked = $true
    } else {
        Write-Host ("{0}: on {1}, no asset-folder overlap" -f $wt.Path, $wt.Branch)
    }
}
if ($blocked) { Exit-BF "Not assigned. Run this spec after the other one, or change its asset folders." 3 }

if ($Worktree) {
    $want = ConvertTo-BFPath $Worktree
    $pick = $free | Where-Object { $_.Path -ieq $want } | Select-Object -First 1
    if (-not $pick) { Exit-BF "$want is not a free delegated worktree." 3 }
} else {
    $pick = $free | Select-Object -First 1
    if (-not $pick) { Exit-BF "No delegated worktree is free." 3 }
}

$base = @(Invoke-BFGit -Repo $MainWorkspace -GitArgs @('rev-parse', '--short', $TargetBranch))[0]
if ($DryRun) {
    Write-Host ("Dry run: would create {0} from {1} ({2}) in {3} (port {4})" -f $branch, $TargetBranch, $base, $pick.Path, $pick.Port)
    exit 0
}

# 4. Create the branch in the picked worktree.
Invoke-BFGit -Repo $pick.Path -GitArgs @('switch', '-c', $branch, $TargetBranch) | Out-Null
Write-Host ("Assigned: {0} in {1} (MCP port {2}), from {3} {4}" -f $branch, $pick.Path, $pick.Port, $TargetBranch, $base)
Write-Host ("Spec table row: | worktree | ``{0}`` (port {1}) |" -f $pick.Path, $pick.Port)
Write-Host "Next: build with Tools\Build-Editor.ps1 and open the editor with Tools\Start-Editor.ps1 in that worktree."
exit 0
