<#
.SYNOPSIS
  Writes the Git settings that a repository with a Content submodule needs on this PC.

.DESCRIPTION
  Run it once after Content became a submodule, and again after a workspace got a new Content clone
  (docs/developing/workspaces.md).
  1. In the main repository: submodule.recurse=true (a switch by hand moves Content too) and
     push.recurseSubmodules=check (a push of main stops when its Content commit was not pushed before).
  2. In the Content clone of every workspace: lfs.storage=<shared folder>\ContentLfs, or BOSSFIGHT_CONTENT_LFS.
     All clones then use one copy of each LFS file. Never run git lfs prune on that folder.
  The script does not change lfs.storage of a clone (exit 2) when the clone's present LFS folder has a file that the shared
  folder lacks: the clone would no longer find it. Copy the clone's own lfs\objects into the shared folder first. LFS files
  that neither folder has do not matter: a new clone has only the files of the commit it checked out, not the older
  versions. The script moves and deletes no file.
  It refuses (exit 2) while Content is a plain folder. -DryRun prints what it would set.

  A new clone for a workspace, without a download:
    set GIT_LFS_SKIP_SMUDGE=1, run git submodule update --init in the workspace, unset it, run this script,
    then run git lfs checkout in the workspace's Content.

.EXAMPLE
  powershell -NoProfile -ExecutionPolicy Bypass -File Tools\Set-ContentConfig.ps1 -DryRun
#>
[CmdletBinding()]
param([string]$MainWorkspace, [switch]$DryRun)

$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'lib\BossFightTools.ps1')

if (-not $MainWorkspace) { $MainWorkspace = (Get-BFWorkspace -Path (Join-Path $PSScriptRoot '..')).Main.Path }
$MainWorkspace = ConvertTo-BFPath $MainWorkspace
if (-not (Test-BFContentSubmodule -Workspace $MainWorkspace)) { Exit-BF "Content is a plain folder in $MainWorkspace. Nothing was set." 2 }

function Set-Value([string]$Repo, [string]$Key, [string]$Value) {
    $now = @(Invoke-BFGit -Repo $Repo -GitArgs @('config', '--local', '--get', $Key) -AllowFail) -join ''
    if ($now -ceq $Value) { Write-Host ("  ok    {0}: {1}={2}" -f $Repo, $Key, $Value); return }
    if ($DryRun) { Write-Host ("  would set {0}: {1}={2} (now '{3}')" -f $Repo, $Key, $Value, $now); return }
    $null = Invoke-BFGit -Repo $Repo -GitArgs @('config', '--local', $Key, $Value)
    Write-Host ("  set   {0}: {1}={2}" -f $Repo, $Key, $Value)
}

Set-Value $MainWorkspace 'submodule.recurse' 'true'
Set-Value $MainWorkspace 'push.recurseSubmodules' 'check'

$shared = Get-BFContentLfsRoot
function Test-SharedObject($File) {
    # Does the shared folder have this LFS file, whole? The name of an LFS file is its SHA-256. It is read only when the sizes differ.
    $there = New-Object System.IO.FileInfo (Get-BFLfsObjectPath -Objects (Join-Path $shared 'objects') -Oid $File.Name)
    if (-not $there.Exists) { return $false }
    return ($there.Length -eq $File.Length -or (Get-FileHash -LiteralPath $there.FullName -Algorithm SHA256).Hash -ieq $File.Name)
}
$failed = $false
foreach ($w in @(Get-BFWorktrees -Repo $MainWorkspace)) {
    $dir = Join-Path $w.Path 'Content'
    if (-not (Test-BFContentClone -Workspace $w.Path)) { Write-Host ("  note  {0} has no Content clone" -f $w.Path); continue }
    $missing = @()
    $own = $null
    if (-not (Get-BFContentState -Workspace $w.Path).LfsShared) {   # Otherwise both are one folder.
        # git lfs env names the folder in use, also when lfs.storage is not set or relative.
        $own = Invoke-BFGit -Repo $dir -GitArgs @('lfs', 'env') | Where-Object { $_ -match '^LocalMediaDir=(.+)$' } | ForEach-Object { $_.Substring(14) } | Select-Object -First 1
        if (-not $own) { throw "git lfs env did not name the LFS folder of $dir." }
        if (Test-Path -LiteralPath $own) { $missing = @(Get-ChildItem -LiteralPath $own -Recurse -File | Where-Object { $_.Name -match '^[0-9a-f]{64}$' -and -not (Test-SharedObject $_) }) }
    }
    if ($missing.Count -gt 0) {
        Write-Host ("  FAIL  {0}: {1} LFS file(s) of {2} are missing or damaged in {3} (first: {4}). Copy them there first." -f $dir, $missing.Count, $own, $shared, $missing[0].Name)
        $failed = $true
        continue
    }
    Set-Value $dir 'lfs.storage' ($shared -replace '\\', '/')
}
if ($failed) { Exit-BF 'At least one Content clone was left as it was.' 2 }
exit 0
