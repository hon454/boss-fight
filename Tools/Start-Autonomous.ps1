<#
.SYNOPSIS
  Marks the start of autonomous mode with the tag auto-<yyyy-MM-dd>-<HHmm> on main.

.DESCRIPTION
  Autonomous mode merges into main, one squashed commit per item. The tag marks where the run started, so the user
  can see everything it merged with: git log --oneline <tag>..main
  The script tags the tip of refs/heads/main (never a tag or another ref of that name) with an annotated tag.
  It refuses (exit 2) when the main workspace is not on main, when main does not exist, or when the tag exists already.
  It does not edit queue.json; the factory manager sets "mode": "autonomous" there.
  -DryRun prints the tag and the commit and changes nothing.

.EXAMPLE
  powershell -NoProfile -ExecutionPolicy Bypass -File Tools\Start-Autonomous.ps1
.EXAMPLE
  pwsh -File Tools\Start-Autonomous.ps1 -DryRun
#>
[CmdletBinding()]
param(
    [string]$MainWorkspace,
    [string]$TargetBranch = 'main',
    [string]$Message = 'Start of autonomous mode',
    [switch]$DryRun
)

$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'lib\BossFightTools.ps1')

if (-not $MainWorkspace) { $MainWorkspace = (Get-BFWorkspace -Path (Join-Path $PSScriptRoot '..')).Main.Path }
$MainWorkspace = ConvertTo-BFPath $MainWorkspace
$all = Get-BFWorktrees -Repo $MainWorkspace
if ($all[0].Path -ine $MainWorkspace) { throw "$MainWorkspace is not the main worktree (that is $($all[0].Path))." }
if ($all[0].Branch -ne $TargetBranch) { Exit-BF ("The main workspace is on '{0}', not '{1}'." -f $all[0].Branch, $TargetBranch) 2 }

$tip = @(Invoke-BFGit -Repo $MainWorkspace -GitArgs @('rev-parse', '--verify', '--quiet', "refs/heads/$TargetBranch") -AllowFail)
if ($global:BFLastGitExit -ne 0 -or $tip.Count -eq 0) { Exit-BF "Branch $TargetBranch does not exist." 2 }
$tip = $tip[0]

$tag = 'auto-' + (Get-Date -Format 'yyyy-MM-dd-HHmm')
Invoke-BFGit -Repo $MainWorkspace -GitArgs @('show-ref', '--verify', '--quiet', "refs/tags/$tag") -AllowFail | Out-Null
if ($global:BFLastGitExit -eq 0) { Exit-BF "Tag $tag exists already. Wait a minute and run again." 2 }

$subject = @(Invoke-BFGit -Repo $MainWorkspace -GitArgs @('log', '-1', '--format=%h %s', $tip))[0]
if ($DryRun) {
    Write-Host ("Dry run: would tag {0} at {1} ({2})" -f $tag, $TargetBranch, $subject)
    exit 0
}
Invoke-BFGit -Repo $MainWorkspace -GitArgs @('tag', '-a', $tag, '-m', $Message, $tip) | Out-Null
Write-Host ("Tagged {0} at {1} ({2})" -f $tag, $TargetBranch, $subject)
Write-Host ("Merged since then: git log --oneline {0}..{1}" -f $tag, $TargetBranch)
exit 0
