<#
.SYNOPSIS
  Stops what must not become public: at a commit, and before an upload.

.DESCRIPTION
  The Git hooks in Tools\Hooks call it. Tools\Merge-Item.ps1 makes the same checks before it moves anything. Set-ContentConfig.ps1
  -Hooks turns the hooks on. It reads four things, one a run:
    -Staged              the staged changes, and the address of the author and the committer (pre-commit)
    -MessageFile <file>  a commit message (commit-msg)
    -Push                the refs that git push gives on standard input (pre-push): every commit the remote does not have, and the
                         whole tree of the last one
    -Tree <commit>       every file of one commit. With -Page by the rules of the page branch

  What it blocks
  - A word of the private list in an added line, a new path, a message, a name or the metadata of a picture. A line that is
    deleted or stays does not count at a commit. The whole tree counts at an upload.
  - An author or committer whose e-mail address is not the one of the list.
  - Unreal assets, sounds, .fbx and .blend in any folder, Git LFS pointers, and files outside the folders and kinds that the
    branch may hold (the tables at the top of lib\BossFightGuard.ps1). The Content submodule itself may pass.
  - Personal data and generation IDs in the metadata of a picture. A C2PA manifest may stay.
  - At an upload: tags, and every branch but main and page. Deleting a branch or a tag on the remote is not stopped.

  The private lists stand in <shared folder>\Private\PublicGuard\ (BOSSFIGHT_SHARED): words.txt, exceptions.txt and noreply.txt.
  Their form is in the comment of Read-BFGuardList in lib\BossFightGuard.ps1. Without words.txt or noreply.txt a commit gets a
  warning and passes the other checks, and an upload is blocked.
  A finding names the file, the line and the line of words.txt. It does not show the word or an e-mail address.

  Exit codes
    0  Nothing is blocked.
    1  Something is blocked, or the check could not run to its end.
    2  Wrong arguments.

.EXAMPLE
  powershell -NoProfile -ExecutionPolicy Bypass -File Tools\Check-PublicGuard.ps1 -Tree main
.EXAMPLE
  'refs/heads/main main refs/heads/main 0000000000000000000000000000000000000000' | powershell -NoProfile -ExecutionPolicy Bypass -File Tools\Check-PublicGuard.ps1 -Push
  Checks a first upload of main without uploading.
#>
[CmdletBinding()]
param([switch]$Staged, [string]$MessageFile, [switch]$Push, [string]$Tree, [switch]$Page, [string]$Repo)

$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'lib\BossFightGuard.ps1')

if (@($Staged, $Push, [bool]$MessageFile, [bool]$Tree | Where-Object { $_ }).Count -ne 1) { Exit-BF 'Give one of -Staged, -MessageFile, -Push and -Tree.' 2 }
if ($Page -and -not $Tree) { Exit-BF '-Page belongs to -Tree. The other checks see the branch.' 2 }

try {
    if (-not $Repo) { $Repo = (Get-Location).ProviderPath }
    $list = Read-BFGuardList
    $report = New-BFGuardReport $list
    $note = Get-BFGuardListNote $list
    $commit = ($Staged -or [bool]$MessageFile)
    if ($note -and $commit) { [Console]::Error.WriteLine("Public guard: warning: $note. Not everything was checked.") }
    elseif ($note) { Add-BFGuardFinding $report 'the lists' $note }

    if ($Staged) {
        $branch = @(Invoke-BFGit -Repo $Repo -GitArgs @('symbolic-ref', '--short', '-q', 'HEAD') -AllowFail) -join ''
        Test-BFGuardIdentity $report $list $Repo
        Test-BFGuardDiff $report $list $Repo 'diff --cached' -Kind $(if ($branch -ceq 'page') { 'page' } else { 'main' })
    } elseif ($MessageFile) {
        if (-not (Test-Path -LiteralPath $MessageFile -PathType Leaf)) { Exit-BF "Message file not found: $MessageFile" 2 }
        Test-BFGuardMessage $report $list (Read-BFUtf8 $MessageFile)
    } elseif ($Tree) {
        $id = @(Invoke-BFGit -Repo $Repo -GitArgs @('rev-parse', '--verify', '--quiet', ($Tree + '^{commit}')) -AllowFail) -join ''
        if (-not $id) { Exit-BF "There is no commit $Tree." 2 }
        Test-BFGuardTree $report $list $Repo $id $(if ($Page) { 'page' } else { 'main' })
    } else {
        foreach ($line in ([Console]::In.ReadToEnd() -split "`r?`n")) {
            if (-not $line.Trim()) { continue }
            $local, $tip, $remote, $since = $line.Trim() -split '\s+'
            if (-not $since) { throw "A line of git push was not understood: $line" }
            if ($tip -eq $script:BFZeroCommit) { continue }   # Deletes the ref on the remote.
            if ($remote -cne 'refs/heads/main' -and $remote -cne 'refs/heads/page') {
                Add-BFGuardFinding $report $remote 'only the branches main and page may be uploaded, and no tag'
                continue
            }
            $tip = @(Invoke-BFGit -Repo $Repo -GitArgs @('rev-parse', '--verify', ($tip + '^{commit}')))[0]
            # Only what the remote said itself counts as uploaded. A commit of the remote that is not here cannot be left out.
            if ($since -eq $script:BFZeroCommit) { $since = '' }
            else {
                Invoke-BFGit -Repo $Repo -GitArgs @('cat-file', '-e', ($since + '^{commit}')) -AllowFail | Out-Null
                if ($global:BFLastGitExit -ne 0) { $since = '' }
            }
            $count = Test-BFGuardCommits $report $list $Repo $tip $since ($remote -replace '^refs/heads/', '')
            Write-Host ("Public guard: read {0} commit(s) and the whole tree for {1}." -f $count, $remote)
        }
    }
} catch {
    # A check that did not finish has cleared nothing.
    [Console]::Error.WriteLine("Public guard: the check did not finish: $($_.Exception.Message)")
    exit 1
}
if ($report.Findings.Count -gt 0) {
    [Console]::Error.WriteLine(("Public guard: {0} finding(s). Nothing was {1}." -f $report.Findings.Count, $(if ($commit) { 'committed' } elseif ($Push) { 'uploaded' } else { 'changed' })))
    Write-BFGuardFindings $report
    exit 1
}
exit 0
