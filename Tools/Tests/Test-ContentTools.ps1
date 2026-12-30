<#
.SYNOPSIS
  Tests the factory scripts against throwaway repositories whose Content folder is a Git submodule.

.DESCRIPTION
  For each scene it makes a small world under -Root: a main repository, two work worktrees, a Content repository, and a
  shared folder. The world uses a copy of this repository's Tools folder, so the real Assign-Item, Run-Tests, Merge-Item and
  Release-Item run. After the clones are made, the Content repository that stands in for GitHub is renamed. A script that
  tried to download or push would fail.
  Run-Tests.ps1 runs for real too, with a fake engine: a Build.bat that succeeds and a small UnrealEditor-Cmd.exe, compiled
  here with the C# compiler of Windows, that writes the log lines of one passing test.
  The real workspaces, their Content and G:\BossFightShared are not touched.

  Scenes: A two items change different assets. B uncommitted new asset. C pointer and Content disagree. D the record is for
  another Content commit. E an interrupted merge goes on. F assignment. G release. H one copy of each LFS file.
  I the editor check sees files inside Content. J Content as a plain folder. K Check-Content, Set-ContentConfig, SessionStart.
  L an item cannot land on top of another item's interrupted merge, also when that item's branch moves on or is released.
  M an interrupted merge is given up and undone. N Content is ahead without a merge record, behind, or the record is old,
  unreadable or passed. O the check after the merge fails. P what to do, by direction. Q Set-ContentConfig on a new clone.
  R a switch or a fast-forward fails halfway. S main and a worktree disagree on whether Content is a submodule.
  T GIT_LFS_SKIP_SMUDGE and a damaged LFS file. U the merge of an item is undone and the item is tried again.
  V the Content pointer of a stopped merge is committed by hand. W git submodule update during a stopped merge, a release
  without a record or in another letter case, and the messages while a merge runs.

  Prints "ok" or "FAIL" for each check and one line for each scene. Exit 0 when all pass, 1 otherwise.
  It deletes only -Root (default <repository>\context\out\content-tools-test), and only when this script made that folder.
  -Keep leaves the worlds in place. -Scene runs some scenes only.

.EXAMPLE
  powershell -NoProfile -ExecutionPolicy Bypass -File Tools\Tests\Test-ContentTools.ps1
.EXAMPLE
  pwsh -NoProfile -File Tools\Tests\Test-ContentTools.ps1 -Scene A,E -Keep
#>
[CmdletBinding()]
param([string]$Root, [string]$Scene, [switch]$Keep)

$ErrorActionPreference = 'Stop'
$toolsDir = Split-Path $PSScriptRoot -Parent
. (Join-Path $toolsDir 'lib\BossFightTools.ps1')

if (-not $Root) { $Root = Join-Path $toolsDir '..\context\out\content-tools-test' }
$Root = ConvertTo-BFPath $Root
$marker = Join-Path $Root '.made-by-test-contenttools'
$hostExe = (Get-Process -Id $PID).Path
$script:failures = 0
$script:sceneFailures = 0

function Remove-Root {
    if (-not (Test-Path -LiteralPath $Root)) { return }
    if (-not (Test-Path -LiteralPath $marker)) { Exit-BF "$Root exists and was not made by this script. Give another -Root." 2 }
    Remove-Item -LiteralPath $Root -Recurse -Force
}

function Check([string]$What, $Condition, [string]$Detail = '') {
    if ($Condition) { Write-Host "  ok    $What"; return }
    $script:failures++; $script:sceneFailures++
    Write-Host "  FAIL  $What"
    if ($Detail) { Write-Host (($Detail -split "`n" | ForEach-Object { "        | $_" }) -join "`n") }
}

function Set-EnvValue([string]$Name, $Value) {
    # [Environment]::SetEnvironmentVariable gets $null as an empty string from PowerShell, and git takes an empty GIT_DIR as a path.
    if ($null -eq $Value) { Remove-Item -LiteralPath "Env:$Name" -ErrorAction SilentlyContinue } else { Set-Item -LiteralPath "Env:$Name" -Value $Value }
}
function G([string]$Repo, [string[]]$GitArgs) { return Invoke-BFGit -Repo $Repo -GitArgs $GitArgs }
function Rev([string]$Repo, [string]$Name = 'HEAD') { return @(G $Repo @('rev-parse', $Name))[0] }
function Write-Text([string]$Path, [string]$Text) {
    $null = New-Item -ItemType Directory -Force -Path (Split-Path $Path -Parent)
    [System.IO.File]::WriteAllText($Path, $Text, $script:BFUtf8NoBom)
}

function Tool([string]$Name, [string[]]$ToolArgs) {
    # Runs a script of the world's main workspace in a new process. Returns Code and Text.
    $prev = $ErrorActionPreference
    try {
        $ErrorActionPreference = 'Continue'
        $out = @(& $hostExe -NoProfile -ExecutionPolicy Bypass -File (Join-Path $script:main "Tools\$Name.ps1") @ToolArgs 2>&1 | ForEach-Object { "$_" })
        $code = $LASTEXITCODE
    } finally { $ErrorActionPreference = $prev }
    return [pscustomobject]@{ Code = $code; Text = ($out -join "`n") }
}
function Assign([string]$Id, [string[]]$More = @()) { return Tool 'Assign-Item' (@('-Item', $Id) + $More) }
function Merge([string]$Id, [string[]]$More = @()) { return Tool 'Merge-Item' (@('-Item', $Id, '-MessageFile', $script:message) + $More) }
function Release([string]$Id, [string[]]$More = @()) { return Tool 'Release-Item' (@('-Item', $Id) + $More) }
function RunTests([string]$Worktree, [string[]]$More = @()) { return Tool 'Run-Tests' (@('-Worktree', $Worktree, '-EngineRoot', $script:engine) + $More) }
function Expect([string]$What, $Result, [int]$Code, [string]$Pattern = '', [string]$Not = '') {
    # Windows PowerShell 5.1 breaks warnings and errors at the width of the console, so the text is also read in one line.
    $flat = $Result.Text -replace "`r?`n", ''
    Check "$What (exit $Code)" ($Result.Code -eq $Code -and (-not $Pattern -or $Result.Text -match $Pattern -or $flat -match $Pattern) -and (-not $Not -or ($Result.Text -notmatch $Not -and $flat -notmatch $Not))) ("exit $($Result.Code), wanted $Code and /$Pattern/, not /$Not/`n" + $Result.Text)
}
function Merge-StopSquash([string]$Id) {
    # A merge whose squash fails after Content was moved: another git holds the index of main.
    Write-Text "$main\.git\index.lock" ''
    try { return (Merge $Id) } finally { Remove-Item -LiteralPath "$main\.git\index.lock" }
}
function Merge-StopCommit([string]$Id) {
    # A merge whose commit fails after the squash was staged: a hook refuses it.
    Write-Text "$main\.git\hooks\pre-commit" "#!/bin/sh`nexit 1`n"
    try { return (Merge $Id) } finally { Remove-Item -LiteralPath "$main\.git\hooks\pre-commit" }
}
function Get-Record {
    # The merge record as the file has it, without the code under test.
    $f = Join-Path $main '.git\bossfight-merge-content.json'
    if (Test-Path -LiteralPath $f) { return (Read-BFUtf8 $f | ConvertFrom-Json) }
    return $null
}
function Save-Code([string]$Workspace, [string]$Text) {
    Write-Text "$Workspace\Source\Fake.cpp" "// $Text`n"
    $null = G $Workspace @('commit', '-q', '-a', '-m', "code $Text")
}
function Read-Code([string]$Workspace) { return (Read-BFUtf8 "$Workspace\Source\Fake.cpp") }
function Join-MainContent([string]$Workspace, [string]$Commit) {
    # The order for an item whose Content cannot be fast-forwarded.
    $null = G "$Workspace\Content" @('fetch', '-q', "$main\Content", 'main')
    $null = G "$Workspace\Content" @('merge', '-q', '--no-edit', $Commit)
    $null = G $Workspace @('add', 'Content')
    $null = G $Workspace @('commit', '-q', '-m', 'point at the merged Content')
    $null = G $Workspace @('merge', '-q', '--no-edit', 'main')
}
function Undo-Merge {
    # The order of docs/developing/workspaces.md for a stopped merge, with the commit that Check-Content.ps1 names.
    $staged = @(G $main @('diff', '--cached', '--name-only'))
    if ($staged.Count -gt 0) { $null = G $main (@('restore', '--staged', '--worktree', '--no-recurse-submodules', '--') + $staged) }
    $m = [regex]::Match((Tool 'Check-Content' @('-Workspace', $main)).Text, 'Before it main pointed at ([0-9a-f]{40})')
    if (-not $m.Success) { throw 'Check-Content does not name the commit from before the merge.' }
    $null = G "$main\Content" @('restore', "--source=$($m.Groups[1].Value)", '--staged', '--worktree', '--', ':/')
    $null = G "$main\Content" @('commit', '-q', '-m', 'undo the stopped merge')
    $null = G $main @('commit', '-q', '-m', 'point at the undone Content', '--', 'Content')
}
function Get-Snapshot([string]$Dir) {
    # Name and hash of every file, without what git keeps.
    return (@(Get-ChildItem -LiteralPath $Dir -Recurse -File -Force | Where-Object { $_.FullName -notmatch '\\\.git(\\|$)' } | Sort-Object FullName |
        ForEach-Object { "$((Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash) $($_.FullName.Substring($Dir.Length))" }) -join "`n")
}
function Get-Object([string]$Text) {
    # The file in the shared LFS folder that holds this asset text.
    return (Get-ChildItem -LiteralPath "$shared\ContentLfs\objects" -Recurse -File | Where-Object { [System.IO.File]::ReadAllText($_.FullName) -eq $Text })
}

function Get-FullRecord([string]$Worktree) {
    $f = Join-Path $Worktree ("context\test-results\{0}.json" -f (Rev $Worktree))
    if (Test-Path -LiteralPath $f) { return (Read-BFUtf8 $f | ConvertFrom-Json) }
    return $null
}
function Get-LastPartial([string]$Worktree) {
    $f = Get-ChildItem -LiteralPath (Join-Path $Worktree 'context\test-results') -Filter '*-partial.json' | Sort-Object LastWriteTime | Select-Object -Last 1
    if ($f) { return (Read-BFUtf8 $f.FullName | ConvertFrom-Json) }
    return $null
}

function Save-Asset([string]$Workspace, [string]$File, [string]$Text) {
    Write-Text (Join-Path $Workspace "Content\_BossFight\$File") $Text
}
function Save-AssetCommit([string]$Workspace, [string]$File, [string]$Text) {
    # What a worker does: commit in Content, then commit the new pointer.
    Save-Asset $Workspace $File $Text
    $null = G "$Workspace\Content" @('add', '-A')
    $null = G "$Workspace\Content" @('commit', '-q', '-m', "asset $File")
    $null = G $Workspace @('add', 'Content')
    $null = G $Workspace @('commit', '-q', '-m', "point at $File")
}
function Read-Asset([string]$Workspace, [string]$File) {
    $f = Join-Path $Workspace "Content\_BossFight\$File"
    if (Test-Path -LiteralPath $f) { return [System.IO.File]::ReadAllText($f) }
    return $null
}

function New-Engine {
    # A Build.bat that succeeds, and an UnrealEditor-Cmd.exe that logs one passing test. When BF_FAKE_TOUCH names a file, the
    # program writes it: an asset that appears while the tests run.
    $script:engine = Join-Path $Root 'engine'
    Write-Text (Join-Path $script:engine 'Engine\Build\BatchFiles\Build.bat') "@exit /b 0`r`n"
    $source = Join-Path $script:engine 'fake.cs'
    Write-Text $source @'
using System; using System.IO; using System.Text.RegularExpressions;
static class Fake {
    static int Main() {
        string log = Regex.Match(Environment.CommandLine, "-abslog=\"([^\"]+)\"").Groups[1].Value;
        string touch = Environment.GetEnvironmentVariable("BF_FAKE_TOUCH");
        if (!String.IsNullOrEmpty(touch)) File.WriteAllText(touch, "made while the tests ran");
        File.WriteAllText(log, "Found 1 automation tests based on 'BossFight'\nTest Completed. Result={Success} Name={One} Path={BossFight.Fake.One}\n");
        return 0;
    }
}
'@
    $exe = Join-Path $script:engine 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
    $null = New-Item -ItemType Directory -Force -Path (Split-Path $exe -Parent)
    $csc = Join-Path $env:windir 'Microsoft.NET\Framework64\v4.0.30319\csc.exe'
    $text = & $csc /nologo "/out:$exe" $source
    if ($LASTEXITCODE -ne 0) { throw "The fake editor did not compile: $text" }
}

function New-World([string]$Name, [switch]$Plain) {
    # Sets $main, $wt1, $wt2, $shared and $message for one scene.
    $world = Join-Path $Root $Name
    $script:main = Join-Path $world 'BossFight'
    $script:wt1 = Join-Path $world 'BossFightWorkTree1'
    $script:wt2 = Join-Path $world 'BossFightWorkTree2'
    $script:shared = Join-Path $world 'Shared'
    $script:message = Join-Path $world 'message.txt'
    $env:BOSSFIGHT_SHARED = $script:shared
    Write-Text $script:message "feat(test): merge a fake item`n`n- fake`n"
    $attributes = "* text=auto`n*.uasset filter=lfs diff=lfs merge=lfs -text`n"

    $null = New-Item -ItemType Directory -Force -Path $script:main, $script:shared
    $null = G $world @('init', '-q', '-b', 'main', $script:main)
    Copy-Item -LiteralPath $toolsDir -Destination $script:main -Recurse
    Write-Text "$($script:main)\BossFight.uproject" "{}`n"
    Write-Text "$($script:main)\Source\Fake.cpp" "// fake`n"
    Write-Text "$($script:main)\.gitignore" "/context/`n"
    Write-Text "$($script:main)\.gitattributes" $attributes
    $items = foreach ($n in 1, 2) {
        $id = "Q-00$n"
        Write-Text "$($script:main)\context\specs\$id.md" ("| {0} | ``Content/_BossFight/Item{1}/`` |`n" -f $script:BFWord.AssetFolders, $n)
        [ordered]@{ id = $id; work = @('TL-01'); title = 'fake'; stage = $null; status = 'approved'; spec = @("context/specs/$id.md"); runIn = 'worker'; worktree = $null; blockedBy = @(); note = $null }
    }
    Write-Text "$($script:main)\docs\queue.json" ([ordered]@{ mode = 'attended'; nextId = 'Q-003'; items = @($items) } | ConvertTo-Json -Depth 5)

    if ($Plain) {
        Save-Asset $script:main 'Item1\A.uasset' 'a0'
        Save-Asset $script:main 'Item2\B.uasset' 'b0'
        $null = G $script:main @('add', '-A')
        $null = G $script:main @('commit', '-q', '-m', 'start')
        foreach ($w in $script:wt1, $script:wt2) { $null = G $script:main @('worktree', 'add', '-q', '--detach', $w, 'main') }
        return
    }

    Add-ContentSubmodule
    $null = G $script:main @('add', '-A')
    $null = G $script:main @('commit', '-q', '-m', 'start')
    $env:GIT_LFS_SKIP_SMUDGE = '1'
    try {
        foreach ($w in $script:wt1, $script:wt2) {
            $null = G $script:main @('worktree', 'add', '-q', '--detach', $w, 'main')
            $null = G $w @('-c', 'protocol.file.allow=always', 'submodule', 'update', '-q', '--init')
        }
    } finally { $env:GIT_LFS_SKIP_SMUDGE = $null }
    Complete-ContentSubmodule
}

function Add-ContentSubmodule {
    # Makes the Content repository, pushes it to a bare repository that plays GitHub, and adds it to main as a submodule.
    # The clones are made the way Set-ContentConfig.ps1 describes it.
    $world = Split-Path $script:main -Parent
    $lfs = (Join-Path $script:shared 'ContentLfs') -replace '\\', '/'
    $attributes = "* text=auto`n*.uasset filter=lfs diff=lfs merge=lfs -text`n"
    $seed = Join-Path $world 'seed'
    $bare = Join-Path $world 'content.git'
    $null = G $world @('init', '-q', '--bare', '-b', 'main', $bare)
    $null = G $world @('init', '-q', '-b', 'main', $seed)
    $null = G $seed @('config', 'lfs.storage', $lfs)
    Write-Text "$seed\.gitattributes" $attributes
    Write-Text "$seed\.gitignore" "Fab/`n_Fab/`n*/Scratch/`nDevelopers/`nCollections/`n"
    Write-Text "$seed\_BossFight\Item1\A.uasset" 'a0'
    Write-Text "$seed\_BossFight\Item2\B.uasset" 'b0'
    $null = G $seed @('add', '-A')
    $null = G $seed @('commit', '-q', '-m', 'content start')
    # LFS takes a local repository only from a named remote with forward slashes.
    $url = $bare -replace '\\', '/'
    $null = G $seed @('remote', 'add', 'origin', $url)
    $null = G $seed @('push', '-q', 'origin', 'main')

    # Git refuses a submodule from a local path unless it is allowed.
    $env:GIT_LFS_SKIP_SMUDGE = '1'
    try { $null = G $script:main @('-c', 'protocol.file.allow=always', 'submodule', 'add', '-q', $url, 'Content') } finally { $env:GIT_LFS_SKIP_SMUDGE = $null }
}

function Complete-ContentSubmodule {
    # The settings, the real files in every clone, and then no way back to the repository that plays GitHub.
    $set = Tool 'Set-ContentConfig' @()
    if ($set.Code -ne 0) { throw "Set-ContentConfig failed: $($set.Text)" }
    foreach ($w in $script:main, $script:wt1, $script:wt2) { if (Test-Path -LiteralPath "$w\Content\.git") { $null = G "$w\Content" @('lfs', 'checkout') } }
    Rename-Item -LiteralPath (Join-Path (Split-Path $script:main -Parent) 'content.git') -NewName 'content-offline.git'
}

function Test-Landed([string]$What) {
    # Main points at the commit its Content is on, and everything is clean.
    $s = Get-BFContentState -Workspace $script:main
    Check "$What`: main points at the commit its Content is on, on branch main, clean" ($s.Clean -and $s.Branch -eq 'main') ($s | Out-String)
}

function Scene-A {
    New-World 'A'
    Expect 'Q-001 is assigned' (Assign 'Q-001') 0
    Expect 'Q-002 is assigned' (Assign 'Q-002') 0
    Save-AssetCommit $wt1 'Item1\A.uasset' 'a1'
    Save-AssetCommit $wt2 'Item2\B.uasset' 'b1'
    Expect 'Q-001 passes its tests' (RunTests 'BossFightWorkTree1') 0
    Expect 'Q-002 passes its tests' (RunTests 'BossFightWorkTree2') 0
    $before = Rev $main
    Expect 'a dry run of Q-001 is mergeable' (Merge 'Q-001' @('-DryRun')) 0 'Mergeable'
    Check 'the dry run moved nothing' ((Rev $main) -eq $before -and (Get-BFContentState -Workspace $main).Clean -and (Read-Asset $main 'Item1\A.uasset') -eq 'a0')
    Expect 'Q-001 is merged' (Merge 'Q-001') 0
    Test-Landed 'after Q-001'
    $s = Get-BFContentState -Workspace $wt1
    Check 'the worktree of Q-001 is free, its Content is on the commit main points at' ($s.Clean -and -not $s.Branch -and $s.Head -eq (Rev "$main\Content") -and (Rev $wt1) -eq (Rev $main)) ($s | Out-String)
    Check 'item/Q-001 is gone in both repositories' (-not (Get-BFContentBranchTip -Workspace $wt1 -Branch 'item/Q-001') -and -not @(G $main @('branch', '--list', 'item/Q-001')))

    $before = Rev $main
    Expect 'Q-002 is refused, and told to take in the commit main points at' (Merge 'Q-002') 2 "cannot be fast-forwarded(?s:.*)merge $(Get-BFContentPin -Repo $main -Commit 'HEAD');"
    Check 'the refusal moved nothing' ((Rev $main) -eq $before -and (Get-BFContentState -Workspace $main).Clean)
    Join-MainContent $wt2 (Get-BFContentPin -Repo $main -Commit 'HEAD')   # The order in the message.
    Expect 'Q-002 without new tests is refused' (Merge 'Q-002') 2 'no test record'
    Expect 'Q-002 passes its tests again' (RunTests 'BossFightWorkTree2') 0
    Expect 'Q-002 is merged' (Merge 'Q-002') 0
    Test-Landed 'after Q-002'
    Check 'both assets are on main' ((Read-Asset $main 'Item1\A.uasset') -eq 'a1' -and (Read-Asset $main 'Item2\B.uasset') -eq 'b1')
    Check 'main got one commit for each item' (@(G $main @('rev-list', 'main')).Count -eq 3)
}

function Scene-B {
    New-World 'B'
    Expect 'Q-001 is assigned' (Assign 'Q-001') 0
    Save-AssetCommit $wt1 'Item1\A.uasset' 'a1'
    Save-Asset $wt1 'Item1\New.uasset' 'not committed'
    Expect 'the tests run with an untracked asset' (RunTests 'BossFightWorkTree1') 0 'untracked files'
    $p = Get-LastPartial $wt1
    Check 'the record is a -partial one with clean false' ($p -and -not $p.clean -and -not $p.content.clean -and -not (Get-FullRecord $wt1))
    Expect 'the merge is refused' (Merge 'Q-001') 2 'untracked files: _BossFight/Item1/New.uasset'

    Remove-Item -LiteralPath "$wt1\Content\_BossFight\Item1\New.uasset"
    Save-Asset $wt1 'Scratch\Try.uasset' 'ignored'
    Expect 'the tests run on a clean Content; an ignored file does not count' (RunTests 'BossFightWorkTree1') 0
    $r = Get-FullRecord $wt1
    Check 'the full record names the Content commit' ($r -and $r.success -and $r.clean -and $r.content.commit -eq (Rev "$wt1\Content"))
    Save-Asset $wt1 'Item1\New.uasset' 'after the tests'
    Expect 'a new asset after the tests is refused' (Merge 'Q-001') 2 'untracked files'
    Remove-Item -LiteralPath "$wt1\Content\_BossFight\Item1\New.uasset"
    Save-Asset $wt1 'Item1\A.uasset' 'changed after the tests'
    Expect 'a changed asset after the tests is refused' (Merge 'Q-001') 2 'uncommitted changes'
    Save-Asset $wt1 'Item1\A.uasset' 'a1'
    Save-Asset $main 'Item1\Main.uasset' 'untracked in main'
    Expect 'an untracked asset in the main workspace is refused' (Merge 'Q-001') 2 'BossFight\\Content has untracked files'
    Remove-Item -LiteralPath "$main\Content\_BossFight\Item1\Main.uasset"

    Save-AssetCommit $wt1 'Item1\A.uasset' 'a2'
    $env:BF_FAKE_TOUCH = "$wt1\Content\_BossFight\Item1\During.uasset"
    try { $run = RunTests 'BossFightWorkTree1' } finally { $env:BF_FAKE_TOUCH = $null }
    Expect 'an asset that appears while the tests run fails the run' $run 1 'Content changed while the script ran'
    $p = Get-LastPartial $wt1
    Check 'that record is a -partial one without success' ($p.head -eq (Rev $wt1) -and -not $p.success -and -not $p.clean -and $p.content.changedDuringRun -and -not (Get-FullRecord $wt1))
}

function Scene-C {
    New-World 'C'
    Expect 'Q-001 is assigned' (Assign 'Q-001') 0
    Save-AssetCommit $wt1 'Item1\A.uasset' 'a1'
    Expect 'the tests pass' (RunTests 'BossFightWorkTree1') 0
    Save-Asset $wt1 'Item1\A.uasset' 'a2'
    $null = G "$wt1\Content" @('commit', '-q', '-a', '-m', 'only in Content')
    Expect 'a Content commit without a new pointer is refused, and the message says to commit the pointer' (Merge 'Q-001') 2 'Content is on [0-9a-f]+, but .*WorkTree1 points at (?s:.*)Commit the new Content pointer'
    Expect 'the tests run' (RunTests 'BossFightWorkTree1') 0 'Content is on [0-9a-f]+, but .*WorkTree1 points at (?s:.*)Content is not clean or not on its branch'
    $p = Get-LastPartial $wt1
    Check 'their record is a -partial one, for Content that is not clean' (-not $p.clean -and -not $p.content.clean -and $p.content.commit -ne $p.content.pinned)

    $null = G $wt1 @('commit', '-q', '-a', '-m', 'pointer')
    Expect 'the tests pass' (RunTests 'BossFightWorkTree1') 0
    $null = G "$wt1\Content" @('switch', '-q', '--detach', 'HEAD~1')
    Expect 'a pointer whose Content is on another commit is refused, and nobody is told to commit the pointer' (Merge 'Q-001') 2 'Content is on [0-9a-f]+, but .*WorkTree1 points at (?s:.*)switch item/Q-001' 'Commit the new'
    # The right commit, but on no branch.
    $null = G "$wt1\Content" @('switch', '-q', '--detach', 'item/Q-001')
    Expect 'a detached Content on the right commit is refused' (Merge 'Q-001') 2 "detached, not on 'item/Q-001'(?s:.*)switch item/Q-001\."
    Expect 'Check-Content fails too' (Tool 'Check-Content' @('-Workspace', $wt1)) 1 "detached, not on 'item/Q-001'"
    Remove-Item -LiteralPath (Join-Path $wt1 ("context\test-results\{0}.json" -f (Rev $wt1)))
    Expect 'the tests run' (RunTests 'BossFightWorkTree1') 0 "detached, not on 'item/Q-001'"
    Check 'a detached Content gives no full record' (-not (Get-FullRecord $wt1) -and -not (Get-LastPartial $wt1).clean)
    $null = G "$wt1\Content" @('branch', '-f', 'item/Q-001', 'HEAD~1')
    Expect 'a commit that is not on item/Q-001 in Content is refused, and the message takes it along' (Merge 'Q-001') 2 'item/Q-001 in .* is at (?s:.*)merge --ff-only [0-9a-f]{40}'
    # What the message says.
    $c = Rev "$wt1\Content"
    $null = G "$wt1\Content" @('switch', '-q', 'item/Q-001')
    $null = G "$wt1\Content" @('merge', '-q', '--ff-only', $c)
    Expect 'the tests pass' (RunTests 'BossFightWorkTree1') 0
    Expect 'put right, it is mergeable' (Merge 'Q-001' @('-DryRun')) 0
}

function Scene-D {
    New-World 'D'
    Expect 'Q-001 is assigned' (Assign 'Q-001') 0
    Save-AssetCommit $wt1 'Item1\A.uasset' 'a1'
    Expect 'the tests pass' (RunTests 'BossFightWorkTree1') 0
    $file = Join-Path $wt1 ("context\test-results\{0}.json" -f (Rev $wt1))
    $good = Read-BFUtf8 $file
    Write-Text $file ($good.Replace((Rev "$wt1\Content"), (Rev "$main\Content")))
    Expect 'a record of another Content commit is refused' (Merge 'Q-001') 2 'is for Content commit'
    $r = $good | ConvertFrom-Json
    $r.PSObject.Properties.Remove('content')
    Write-Text $file ($r | ConvertTo-Json -Depth 5)
    Expect 'a record without a Content commit is refused' (Merge 'Q-001') 2 'is for Content commit \(none\)'
    Write-Text $file $good
    Expect 'the true record is accepted' (Merge 'Q-001' @('-DryRun')) 0
    # The main workspace's Content must be on main and use the shared LFS folder.
    $null = G "$main\Content" @('switch', '-q', '--detach', 'HEAD')
    Expect 'a detached Content in the main workspace is refused' (Merge 'Q-001') 2 "detached, not on 'main'"
    $null = G "$main\Content" @('switch', '-q', 'main')
    $null = G "$main\Content" @('config', 'lfs.storage', "$shared/Other")
    Expect 'another LFS folder in the main workspace is refused' (Merge 'Q-001') 2 'lfs\.storage'
}

function Scene-E {
    New-World 'E'
    Expect 'Q-001 is assigned' (Assign 'Q-001') 0
    Write-Text "$wt1\Source\Fake.cpp" "// changed`n"
    Save-AssetCommit $wt1 'Item1\A.uasset' 'a1'
    $null = G $wt1 @('commit', '-q', '-a', '-m', 'code')
    Expect 'the tests pass, with a Shipping compile' (RunTests 'BossFightWorkTree1') 0
    $start = Rev $main
    $goal = Rev "$wt1\Content"

    $object = Get-ChildItem -LiteralPath "$shared\ContentLfs\objects" -Recurse -File | Where-Object { [System.IO.File]::ReadAllText($_.FullName) -eq 'a1' }
    Rename-Item -LiteralPath $object.FullName -NewName 'away'
    Expect 'a missing LFS file is refused before anything moves' (Merge 'Q-001') 2 'LFS file\(s\)'
    Rename-Item -LiteralPath (Join-Path $object.DirectoryName 'away') -NewName $object.Name

    # 1. The squash fails: another git holds the index of main.
    $pin = Rev "$main\Content"
    Expect 'the squash fails after Content moved' (Merge-StopSquash 'Q-001') 4 'run this script again(?s:.*)git commit -a'
    Check 'Content is moved, main is not' ((Rev "$main\Content") -eq $goal -and (Rev $main) -eq $start)
    $r = Get-Record
    Check 'the merge record names the item, the branch and both commits' ($r -and $r.item -eq 'Q-001' -and $r.branch -eq 'item/Q-001' -and $r.from -eq $pin -and $r.to -eq $goal -and $r.started) ($r | Out-String)
    Expect 'Check-Content reports that state' (Tool 'Check-Content' @('-Workspace', $main)) 1 'points at'
    Expect 'a dry run sees an interrupted merge' (Merge 'Q-001' @('-DryRun')) 0 'interrupted merge'

    # 2. The commit fails: a hook refuses it.
    Expect 'the commit fails after the squash was staged' (Merge-StopCommit 'Q-001') 4 'commit failed'
    Check 'the squash is staged, main has no new commit' (@(G $main @('diff', '--cached', '--name-only')).Count -eq 2 -and (Rev $main) -eq $start)
    Write-Text "$main\Source\Other.cpp" "// other`n"
    $null = G $main @('add', 'Source/Other.cpp')
    Expect 'staged changes that are not this squash are refused' (Merge 'Q-001') 2 'staged changes'
    $null = G $main @('rm', '-q', '-f', 'Source/Other.cpp')
    Write-Text "$main\Source\Fake.cpp" "// edited in main`n"
    Expect 'an edit on top of the staged squash is refused' (Merge 'Q-001') 2 'asset or code changes'
    $null = G $main @('checkout-index', '-f', 'Source/Fake.cpp')

    # 3. The next run finishes.
    Expect 'the next run finishes the merge' (Merge 'Q-001') 0
    Test-Landed 'after the third run'
    Check 'the merge record is gone' (-not (Get-Record))
    Check 'main has one new commit with both changes' (@(G $main @('rev-list', "$start..main")).Count -eq 1 -and (Read-Asset $main 'Item1\A.uasset') -eq 'a1' -and (Read-BFUtf8 "$main\Source\Fake.cpp") -match 'changed')
    Check 'the worktree is free' ((Get-BFContentState -Workspace $wt1).Clean -and (Rev $wt1) -eq (Rev $main))
}

function Scene-F {
    New-World 'F'
    # Main moves on, so the clones of the worktrees lack the commit that main points at.
    Save-AssetCommit $main 'Item1\A.uasset' 'from main'
    Save-Asset $wt1 'Item1\New.uasset' 'untracked'
    Expect 'a worktree with an untracked asset is not free' (Assign 'Q-001' @('-Worktree', 'BossFightWorkTree1')) 3 'not free.*untracked files'
    Expect 'the other worktree is picked instead' (Assign 'Q-001' @('-DryRun')) 0 'in .*BossFightWorkTree2'
    Check 'the dry run made no branch' (-not (Get-BFContentBranchTip -Workspace $wt2 -Branch 'item/Q-001') -and -not @(G $main @('branch', '--list', 'item/*')))
    Remove-Item -LiteralPath "$wt1\Content\_BossFight\Item1\New.uasset"
    Save-Asset $wt1 'Item1\A.uasset' 'x'
    $null = G "$wt1\Content" @('commit', '-q', '-a', '-m', 'on no branch')
    Expect 'a worktree whose Content is on another commit is not free' (Assign 'Q-001' @('-Worktree', 'BossFightWorkTree1')) 3 'WorkTree1: not free\. .*Content is on [0-9a-f]+, but .* points at'
    $null = G "$wt1\Content" @('switch', '-q', '--detach', 'HEAD~1')
    $null = G "$wt1\Content" @('config', 'lfs.storage', "$shared/Other")
    Expect 'a worktree with its own LFS folder is not free' (Assign 'Q-001' @('-Worktree', 'BossFightWorkTree1')) 3 'lfs\.storage'
    $null = Tool 'Set-ContentConfig' @()

    Expect 'the clean worktree is assigned' (Assign 'Q-001' @('-Worktree', 'BossFightWorkTree1')) 0
    $s = Get-BFContentState -Workspace $wt1
    Check 'its Content is on item/Q-001, on the commit the branch points at' ($s.Clean -and $s.Branch -eq 'item/Q-001' -and $s.Head -eq (Rev "$main\Content")) ($s | Out-String)
    Check 'it has the asset of main' ((Read-Asset $wt1 'Item1\A.uasset') -eq 'from main')

    $null = G "$main\Content" @('config', 'lfs.storage', "$shared/Other")
    Expect 'a main workspace with another LFS folder stops the assignment' (Assign 'Q-002') 2 'lfs\.storage'
    $null = Tool 'Set-ContentConfig' @()
    $null = G "$wt2\Content" @('branch', 'item/Q-002')
    Expect 'a branch left in Content stops the assignment' (Assign 'Q-002') 2 'already has a branch'
}

function Scene-G {
    New-World 'G'
    Expect 'Q-001 is assigned' (Assign 'Q-001') 0
    Save-AssetCommit $wt1 'Item1\A.uasset' 'a1'
    $tip = Rev "$wt1\Content"
    Expect 'an item that is not merged is not released' (Release 'Q-001') 5 'only on the branch'
    Check 'nothing was changed' ((Get-BFContentState -Workspace $wt1).Branch -eq 'item/Q-001')
    Save-Asset $wt1 'Item1\New.uasset' 'untracked'
    Expect 'an untracked asset is refused' (Release 'Q-001' @('-DiscardUnmerged')) 2 'untracked files'
    Remove-Item -LiteralPath "$wt1\Content\_BossFight\Item1\New.uasset"

    Expect 'the tests pass' (RunTests 'BossFightWorkTree1') 0
    Expect 'Q-001 is merged and its branch kept' (Merge 'Q-001' @('-KeepBranch')) 0
    # Another item lands before the release.
    Save-AssetCommit $main 'Item2\B.uasset' 'b1'
    Expect 'the merged item is released' (Release 'Q-001') 0
    $s = Get-BFContentState -Workspace $wt1
    Check 'the worktree and its Content are on main' ($s.Clean -and -not $s.Branch -and $s.Head -eq (Rev "$main\Content") -and (Rev $wt1) -eq (Rev $main) -and (Read-Asset $wt1 'Item2\B.uasset') -eq 'b1') ($s | Out-String)
    Check 'item/Q-001 is gone in Content' (-not (Get-BFContentBranchTip -Workspace $wt1 -Branch 'item/Q-001'))

    Expect 'Q-002 is assigned' (Assign 'Q-002' @('-Worktree', 'BossFightWorkTree1')) 0
    Save-AssetCommit $wt1 'Item2\B.uasset' 'to be dropped'
    $tip = Rev "$wt1\Content"
    # The pointer goes back, so the main repository alone would call the branch merged.
    $null = G "$wt1\Content" @('switch', '-q', '--detach', 'HEAD~1')
    $null = G $wt1 @('commit', '-q', '-a', '-m', 'pointer back')
    Expect 'Content commits that only the Content branch holds count as not merged' (Release 'Q-002') 5 'Content commits that are only on the branch'
    Expect 'they are dropped with -DiscardUnmerged' (Release 'Q-002' @('-DiscardUnmerged')) 0 $tip
    Check 'the worktree is free' ((Get-BFContentState -Workspace $wt1).Clean -and -not (Get-BFContentBranchTip -Workspace $wt1 -Branch 'item/Q-002'))
}

function Scene-H {
    New-World 'H'
    Expect 'Q-001 is assigned' (Assign 'Q-001') 0
    Save-AssetCommit $wt1 'Item1\A.uasset' 'a1'
    Expect 'the tests pass' (RunTests 'BossFightWorkTree1') 0
    Expect 'Q-001 is merged' (Merge 'Q-001') 0
    Expect 'Q-002 is assigned to the other worktree' (Assign 'Q-002' @('-Worktree', 'BossFightWorkTree2')) 0
    $same = @($main, $wt1, $wt2 | Where-Object { (Read-Asset $_ 'Item1\A.uasset') -eq 'a1' -and (Read-Asset $_ 'Item2\B.uasset') -eq 'b0' })
    Check 'the main workspace and both worktrees have the whole files' ($same.Count -eq 3)
    $objects = @(Get-ChildItem -LiteralPath "$shared\ContentLfs\objects" -Recurse -File)
    $right = @($objects | Where-Object { (Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash -ieq $_.Name })
    Check 'the shared folder has one copy of each of the three versions, each with the right hash' ($objects.Count -eq 3 -and $right.Count -eq 3) (@($objects | ForEach-Object { $_.Name }) -join "`n")
    $own = @(Get-ChildItem -LiteralPath "$main\.git" -Recurse -File -Force | Where-Object { $_.FullName -match '\\lfs\\objects\\' })
    Check 'no clone has a copy of its own' ($own.Count -eq 0) (@($own | ForEach-Object { $_.FullName }) -join "`n")
    Check 'the Content repository that plays GitHub was out of reach' (-not (Test-Path -LiteralPath (@(G "$wt1\Content" @('config', 'remote.origin.url'))[0])))
}

function Scene-I {
    New-World 'I'
    Expect 'Q-001 is assigned' (Assign 'Q-001') 0
    Save-AssetCommit $wt1 'Item1\A.uasset' 'a1'
    Save-AssetCommit $main 'Item2\B.uasset' 'b1'
    $files = @(Get-BFEditorFileChanges -Repo $wt1 -From 'HEAD' -To 'refs/heads/main') | Sort-Object
    Check 'it names the files inside Content, with commits from two clones' (($files -join ',') -ceq 'Content/_BossFight/Item1/A.uasset,Content/_BossFight/Item2/B.uasset') ($files -join "`n")
    Write-Text "$main\docs\note.md" "note`n"
    $null = G $main @('add', '-A')
    $null = G $main @('commit', '-q', '-m', 'docs')
    Check 'a change of documents names no file' (@(Get-BFEditorFileChanges -Repo $main -From 'HEAD~1' -To 'HEAD').Count -eq 0)
    Write-Text "$main\Source\Fake.cpp" "// changed`n"
    $null = G $main @('commit', '-q', '-a', '-m', 'code')
    Check 'a change of code names only that file' ((@(Get-BFEditorFileChanges -Repo $main -From 'HEAD~1' -To 'HEAD') -join ',') -ceq 'Source/Fake.cpp')
}

function Scene-J {
    New-World 'J' -Plain
    Expect 'Q-001 is assigned' (Assign 'Q-001') 0 'Assigned'
    Save-Asset $wt1 'Item1\New.uasset' 'n'
    Expect 'the tests run with an untracked asset' (RunTests 'BossFightWorkTree1') 0
    Check 'the record is a -partial one' (-not (Get-LastPartial $wt1).clean)
    Expect 'the merge is refused' (Merge 'Q-001') 2 'untracked asset or code files'
    $null = G $wt1 @('add', '-A')
    $null = G $wt1 @('commit', '-q', '-m', 'asset')
    Check 'the editor check names the asset' ((@(Get-BFEditorFileChanges -Repo $wt1 -From 'HEAD' -To 'main') -join ',') -ceq 'Content/_BossFight/Item1/New.uasset')
    Expect 'an item that is not merged is not released' (Release 'Q-001') 5
    Expect 'the tests pass' (RunTests 'BossFightWorkTree1') 0
    $r = Get-FullRecord $wt1
    Check 'the record has no content field' ($r.success -and -not $r.PSObject.Properties['content'])
    Expect 'a squash that fails changes nothing' (Merge-StopSquash 'Q-001') 4 'nothing was changed'
    Check 'no merge record is written for a plain folder' (-not (Get-Record))
    Expect 'Q-001 is merged' (Merge 'Q-001') 0 'Deleted item/Q-001'
    Check 'the asset is on main and the worktree is free' ((Read-Asset $main 'Item1\New.uasset') -eq 'n' -and (Rev $wt1) -eq (Rev $main))
    Expect 'Q-002 is assigned' (Assign 'Q-002') 0
    Expect 'an item without changes is released' (Release 'Q-002') 0 'Deleted item/Q-002'
    Expect 'Check-Content has nothing to check' (Tool 'Check-Content' @('-Workspace', $wt1)) 0 'plain folder'
    Expect 'Set-ContentConfig refuses' (Tool 'Set-ContentConfig' @()) 2 'plain folder'
    $env:CLAUDE_PROJECT_DIR = $main
    try { $hook = Tool 'SessionStart' @() } finally { $env:CLAUDE_PROJECT_DIR = $null }
    Check 'the session hook has no Content warning' ($hook.Code -eq 0 -and $hook.Text -notmatch 'warning: Content') $hook.Text
}

function Scene-K {
    New-World 'K'
    Check 'the settings are written' ((@(G $wt1 @('config', '--get', 'submodule.recurse'))[0] -eq 'true') -and (@(G $wt1 @('config', '--get', 'push.recurseSubmodules'))[0] -eq 'check'))
    foreach ($w in $main, $wt1, $wt2) { Expect "Check-Content passes for $(Split-Path $w -Leaf)" (Tool 'Check-Content' @('-Workspace', $w)) 0 }
    # With submodule.recurse a switch by hand moves Content too.
    Save-AssetCommit $main 'Item1\A.uasset' 'a1'
    $null = G "$wt1\Content" @('fetch', '-q', "$main\Content", 'main')
    $null = G $wt1 @('switch', '-q', '--detach', 'main')
    Expect 'a switch by hand takes Content along' (Tool 'Check-Content' @('-Workspace', $wt1)) 0
    $env:CLAUDE_PROJECT_DIR = $main
    try {
        $hook = Tool 'SessionStart' @()
        Check 'the session hook is quiet when all is well' ($hook.Code -eq 0 -and $hook.Text -notmatch 'warning: Content') $hook.Text
        $null = G $main @('config', '--unset', 'push.recurseSubmodules')
        Save-Asset $main 'Item1\New.uasset' 'untracked'
        $hook = Tool 'SessionStart' @()
        $lines = @($hook.Text -split "`n" | Where-Object { $_ -match 'warning: Content' })
        Check 'the session hook warns in one line' ($hook.Code -eq 0 -and $lines.Count -eq 1 -and $lines[0] -match 'untracked files' -and $lines[0] -match 'push.recurseSubmodules') $hook.Text
    } finally { $env:CLAUDE_PROJECT_DIR = $null }
    Expect 'Check-Content fails too' (Tool 'Check-Content' @('-Workspace', $main)) 1 'untracked files'
}

function Scene-L {
    New-World 'L'
    Expect 'Q-001 is assigned' (Assign 'Q-001') 0
    Expect 'Q-002 is assigned' (Assign 'Q-002') 0
    Save-AssetCommit $wt1 'Item1\A.uasset' 'a1'
    Save-Code $wt1 'code of Q-001'
    Save-AssetCommit $wt2 'Item2\B.uasset' 'b1'
    Expect 'Q-001 passes its tests' (RunTests 'BossFightWorkTree1') 0
    Expect 'Q-002 passes its tests' (RunTests 'BossFightWorkTree2') 0
    $start = Rev $main
    $first = Rev "$wt1\Content"
    Expect 'the merge of Q-001 stops halfway' (Merge-StopSquash 'Q-001') 4
    $stopped = 'the merge of item/Q-001 stopped halfway.*Finish that merge first'
    Expect 'Q-002 is only told to finish Q-001' (Merge 'Q-002') 2 $stopped 'cannot be fast-forwarded'

    # Q-002 takes over Content's main all the same. It holds the asset of Q-001 already.
    Join-MainContent $wt2 'FETCH_HEAD'
    Expect 'Q-002 passes its tests again' (RunTests 'BossFightWorkTree2') 0
    Expect 'Q-002 is refused while the branch of Q-001 points at that commit' (Merge 'Q-002') 2 $stopped

    # The branch of Q-001 moves on, so no branch points at the commit any more.
    Save-AssetCommit $wt1 'Item1\A.uasset' 'a2'
    Expect 'Q-002 is refused after Q-001 got a new commit' (Merge 'Q-002') 2 $stopped
    Expect 'Q-001 is not released' (Release 'Q-001') 2 'the merge of item/Q-001 stopped halfway'
    Expect 'Q-001 is not released with -DiscardUnmerged either' (Release 'Q-001' @('-DiscardUnmerged')) 2 'the merge of item/Q-001 stopped halfway(?s:.*)Only when the item is given up: undo its merge'
    Check 'the refusals moved nothing' ((Rev $main) -eq $start -and (Rev "$main\Content") -eq $first -and (Get-BFContentState -Workspace $wt1).Branch -eq 'item/Q-001' -and (Get-Record).item -eq 'Q-001')

    Expect 'Q-001 without new tests is refused' (Merge 'Q-001') 2 'no test record'
    Expect 'Q-001 passes its tests again' (RunTests 'BossFightWorkTree1') 0
    # It stops once more, now after a second move. The record keeps the first pointer.
    $from = (Get-Record).from
    Expect 'the merge of Q-001 stops halfway again' (Merge-StopSquash 'Q-001') 4
    Check 'the record has the first pointer and the second commit' ((Get-Record).from -eq $from -and (Get-Record).to -eq (Rev "$wt1\Content") -and $from -ne $first)
    Expect 'Q-001 goes on with its new commit' (Merge 'Q-001') 0 'goes on from there'
    Test-Landed 'after Q-001'
    Check 'the asset and the code of Q-001 landed in one commit, and the record is gone' ((Read-Asset $main 'Item1\A.uasset') -eq 'a2' -and (Read-Code $main) -match 'code of Q-001' -and @(G $main @('rev-list', "$start..main")).Count -eq 1 -and -not (Get-Record))
    Join-MainContent $wt2 (Rev "$main\Content")
    Expect 'Q-002 passes its tests on top of Q-001' (RunTests 'BossFightWorkTree2') 0
    Expect 'Q-002 is merged' (Merge 'Q-002') 0
    Test-Landed 'after Q-002'
}

function Scene-M {
    New-World 'M'
    Expect 'Q-001 is assigned' (Assign 'Q-001') 0
    Expect 'Q-002 is assigned' (Assign 'Q-002') 0
    Save-AssetCommit $wt1 'Item1\New.uasset' 'n1'
    Save-AssetCommit $wt1 'Item1\A.uasset' 'a1'
    Write-Text "$wt1\Source\New.cpp" "// new`n"
    $null = G $wt1 @('add', 'Source/New.cpp')
    Save-Code $wt1 'code of Q-001'
    Save-AssetCommit $wt2 'Item2\B.uasset' 'b1'
    Expect 'Q-001 passes its tests' (RunTests 'BossFightWorkTree1') 0
    $start = Rev $main
    $pin = Rev "$main\Content"
    Expect 'the commit of Q-001 fails' (Merge-StopCommit 'Q-001') 4 'commit failed'
    Save-Code $wt1 'code of Q-001, second try'
    Expect 'Q-001 passes its tests again' (RunTests 'BossFightWorkTree1') 0
    Expect 'the old squash is refused, with what to do about it' (Merge 'Q-001') 2 'staged changes(?s:.*)Do not reset\. Ask the user first'
    Check 'the old squash is still staged' (@(G $main @('diff', '--cached', '--name-only')).Count -eq 3 -and (Rev $main) -eq $start)

    # Q-001 is given up. The order of docs/developing/workspaces.md, after the user agreed.
    $staged = @(G $main @('diff', '--cached', '--name-only'))
    $null = G $main (@('restore', '--staged', '--worktree', '--no-recurse-submodules', '--') + $staged)
    Check 'the squash is out, Content did not move' ((@(G $main @('status', '--porcelain')) -join ',') -ceq ' M Content' -and -not (Test-Path -LiteralPath "$main\Source\New.cpp"))
    $null = G "$main\Content" @('restore', "--source=$pin", '--staged', '--worktree', '--', ':/')
    $null = G "$main\Content" @('commit', '-q', '-m', 'undo Q-001')
    $null = G $main @('commit', '-q', '-m', 'point at the undone Content', '--', 'Content')
    Test-Landed 'after the undo'
    Check 'the assets are those of before' (@(G "$main\Content" @('diff', '--name-only', $pin, 'HEAD')).Count -eq 0 -and (Read-Asset $main 'Item1\A.uasset') -eq 'a0')
    Check 'the record is still there' ([bool](Get-Record))
    Expect 'Check-Content passes' (Tool 'Check-Content' @('-Workspace', $main)) 0 '' 'stopped halfway'
    Expect 'a dry run of the release keeps the old record' (Release 'Q-001' @('-DryRun', '-DiscardUnmerged')) 0 'old record of the merge of item/Q-001'
    Check 'it did' ([bool](Get-Record))
    Expect 'Q-001 does not count as merged' (Release 'Q-001') 5
    Check 'the release deleted the old record' (-not (Get-Record))
    Expect 'Q-001 is released with -DiscardUnmerged' (Release 'Q-001' @('-DiscardUnmerged')) 0

    Join-MainContent $wt2 (Rev "$main\Content")
    Expect 'Q-002 passes its tests' (RunTests 'BossFightWorkTree2') 0
    Expect 'Q-002 is merged' (Merge 'Q-002') 0
    Test-Landed 'after Q-002'
    Check 'only Q-002 is on main' ((Read-Asset $main 'Item2\B.uasset') -eq 'b1' -and (Read-Asset $main 'Item1\A.uasset') -eq 'a0' -and $null -eq (Read-Asset $main 'Item1\New.uasset') -and (Read-Code $main) -notmatch 'Q-001')
}

function Scene-N {
    New-World 'N'
    Expect 'Q-001 is assigned' (Assign 'Q-001') 0
    Expect 'Q-002 is assigned' (Assign 'Q-002') 0
    # 1. Somebody commits in the main workspace's Content and does not commit the pointer. The item even holds that commit.
    $pin = Rev "$main\Content"
    Save-Asset $main 'Item2\B.uasset' 'by hand, first'
    $null = G "$main\Content" @('commit', '-q', '-a', '-m', 'by hand')
    $first = Rev "$main\Content"
    Save-Asset $main 'Item2\B.uasset' 'by hand'
    $null = G "$main\Content" @('commit', '-q', '-a', '-m', 'by hand again')
    Join-MainContent $wt1 'FETCH_HEAD'
    Save-AssetCommit $wt1 'Item1\A.uasset' 'a1'
    Expect 'Q-001 passes its tests' (RunTests 'BossFightWorkTree1') 0
    # The Content branch of Q-002 holds that commit too, and its pointer does not.
    $null = G "$wt2\Content" @('fetch', '-q', "$main\Content", 'main:taken')
    $null = G "$wt2\Content" @('merge', '-q', '--ff-only', 'taken')
    $null = G "$wt2\Content" @('switch', '-q', '--detach', $pin)
    Expect 'a commit on main in Content that main does not point at has not landed' (Release 'Q-002') 5 'Content commits that are only on the branch'
    $start = Rev $main
    Expect 'Content that is ahead without a record is refused' (Merge 'Q-001') 2 'no merge left a record(?s:.*)ask the user' 'cannot be fast-forwarded|goes on from there'
    $file = "$main\.git\bossfight-merge-content.json"
    Write-Text $file 'cut sho'
    Expect 'a record that cannot be read is nobody''s' (Merge 'Q-001') 2 'its record cannot be read \(.*bossfight-merge-content\.json\)(?s:.*)ask the user(?s:.*)Do not delete' 'Nobody knows'
    Expect 'with such a record nothing is released' (Release 'Q-001' @('-DiscardUnmerged')) 2 'its record cannot be read \(.*bossfight-merge-content\.json\)(?s:.*)ask the user(?s:.*)Do not delete'
    Write-Text $file ([ordered]@{ item = 'Q-001'; branch = 'item/Q-001'; from = $pin; to = $first; started = '2026-12-30T00:00:00' } | ConvertTo-Json)
    Expect 'Content that went past the commit of the record is refused' (Merge 'Q-001') 2 'Nobody knows who moved it on'
    Check 'the refusals moved nothing' ((Rev $main) -eq $start -and (Rev "$main\Content") -ne $pin -and (Test-Path -LiteralPath $file))

    # 2. The person settles it. The record that is left is old.
    $null = G $main @('commit', '-q', '-m', 'the pointer', '--', 'Content')
    $null = G $wt1 @('merge', '-q', '--no-edit', 'main')
    Write-Text $file ([ordered]@{ item = 'Q-001'; branch = 'item/Q-001'; from = $pin; to = (Rev "$wt1\Content"); started = '2026-12-30T00:00:00' } | ConvertTo-Json)
    Expect 'Q-001 passes its tests again' (RunTests 'BossFightWorkTree1') 0
    Expect 'a dry run says that the record is old' (Merge 'Q-001' @('-DryRun')) 0 'old record of the merge of item/Q-001'
    Check 'the dry run left it' (Test-Path -LiteralPath $file)

    # 3. The main workspace's Content is behind the pointer. The item's Content holds both commits.
    $now = Rev "$main\Content"
    $null = G "$main\Content" @('switch', '-q', '--detach', 'HEAD~1')
    $null = G "$main\Content" @('branch', '-f', 'main', 'HEAD')
    $null = G "$main\Content" @('switch', '-q', 'main')
    Remove-Item -LiteralPath $file
    Expect 'Content that is behind is refused' (Merge 'Q-001') 2 "is not ahead of that commit(?s:.*)merge --ff-only $now" 'Commit the new'
    Expect 'Check-Content says how to move it' (Tool 'Check-Content' @('-Workspace', $main)) 1 "merge --ff-only $now" 'Commit the new|by hand'
    $null = G "$main\Content" @('merge', '-q', '--ff-only', $now)

    Write-Text $file ([ordered]@{ item = 'Q-002'; branch = 'item/Q-002'; from = $pin; to = $now; started = '2026-12-30T00:00:00' } | ConvertTo-Json)
    Expect 'the old record of another item does not stop Q-001' (Merge 'Q-001' @('-KeepBranch')) 0 'old record of the merge of item/Q-002.*Deleted it'
    Test-Landed 'after Q-001'
    Check 'the record is gone' (-not (Test-Path -LiteralPath $file))
}

function Scene-O {
    New-World 'O'
    Expect 'Q-001 is assigned' (Assign 'Q-001') 0
    Save-AssetCommit $wt1 'Item1\A.uasset' 'a1'
    Expect 'Q-001 passes its tests' (RunTests 'BossFightWorkTree1') 0
    # Something moves Content right after the squash commit.
    $hook = "$main\.git\hooks\post-commit"
    Write-Text $hook "#!/bin/sh`nunset `$(git rev-parse --local-env-vars)`ngit -C Content switch -q --detach HEAD~1`n"
    Expect 'the check after the merge finds Content on another commit' (Merge 'Q-001') 4 'After the merge: .*Content is on [0-9a-f]+, but .* points at'
    Remove-Item -LiteralPath $hook
    Check 'the branch, the worktree and the record are kept' (@(G $main @('branch', '--list', 'item/Q-001')).Count -eq 1 -and (Get-BFContentState -Workspace $wt1).Branch -eq 'item/Q-001' -and (Get-Record).item -eq 'Q-001')
    $null = G "$main\Content" @('switch', '-q', 'main')
    Expect 'with Content back on main, the merged item is released' (Release 'Q-001') 0 'old record'
    Test-Landed 'at the end'
}

function Get-HookLine([string]$Workspace) {
    $env:CLAUDE_PROJECT_DIR = $Workspace
    try { $hook = Tool 'SessionStart' @() } finally { $env:CLAUDE_PROJECT_DIR = $null }
    return (@($hook.Text -split "`n" | Where-Object { $_ -match 'warning: Content' }) -join "`n")
}
function Test-HookLine([string]$What, [string]$Line, [string]$Pattern) {
    # The hook gives the state and the name of Check-Content.ps1, and tells nobody to do anything.
    $orders = '(?i)\b(commit (in|the)|run|switch|merge --|finish|move|fetch|ask|do not|then)\b|Merge-Item|Set-ContentConfig|git '
    Check $What (@($Line -split "`n").Count -eq 1 -and $Line -match $Pattern -and $Line -match 'Tools\\Check-Content\.ps1' -and $Line -notmatch $orders) $Line
}

function Scene-P {
    New-World 'P'
    Expect 'Q-001 is assigned' (Assign 'Q-001') 0
    Expect 'Q-002 is assigned' (Assign 'Q-002') 0
    $check1 = @('-Workspace', $wt1); $check2 = @('-Workspace', $wt2); $checkMain = @('-Workspace', $main)
    # 1. A worktree whose Content is ahead.
    Save-Asset $wt1 'Item1\A.uasset' 'a1'
    $null = G "$wt1\Content" @('commit', '-q', '-a', '-m', 'a1')
    Expect 'ahead in a worktree: commit the pointer' (Tool 'Check-Content' $check1) 1 'Commit the new Content pointer' 'by hand|--ff-only'
    Test-HookLine 'the session hook gives the state only' (Get-HookLine $wt1) 'Content is on [0-9a-f]+, but .* points at'
    $null = G $wt1 @('add', 'Content')
    $null = G $wt1 @('commit', '-q', '-m', 'pointer')
    Save-Code $wt1 'code of Q-001'
    Expect 'then it passes' (Tool 'Check-Content' $check1) 0

    # 2. The main workspace, ahead after an interrupted merge.
    Expect 'Q-001 passes its tests' (RunTests 'BossFightWorkTree1') 0
    Expect 'the merge of Q-001 stops halfway' (Merge-StopSquash 'Q-001') 4
    Expect 'ahead in the main workspace: run the merge again, no pointer by hand' (Tool 'Check-Content' $checkMain) 1 'Merge-Item\.ps1 -Item Q-001 again(?s:.*)Do not commit the Content pointer by hand(?s:.*)git commit -- <path>' 'Commit the new'
    Test-HookLine 'the session hook names the item, and gives no order' (Get-HookLine $main) 'the merge of item/Q-001 stopped halfway'
    Test-HookLine 'the hook of a worktree names it too' (Get-HookLine $wt2) 'the merge of item/Q-001 stopped halfway'
    Expect 'a worktree that is all right passes, with a note' (Tool 'Check-Content' $check2) 0 'note  the merge of item/Q-001 stopped halfway'
    $file = "$main\.git\bossfight-merge-content.json"
    Rename-Item -LiteralPath $file -NewName 'away.json'
    Expect 'without a record: ask the user' (Tool 'Check-Content' $checkMain) 1 'Nobody knows(?s:.*)ask the user(?s:.*)Do not commit the Content pointer by hand' 'Merge-Item'
    Rename-Item -LiteralPath "$main\.git\away.json" -NewName (Split-Path $file -Leaf)
    # The branch of Q-001 loses the commit that its merge moved Content to.
    $stopped = Rev "$main\Content"
    $null = G "$wt1\Content" @('switch', '-q', '--detach', 'HEAD~1')
    $null = G "$wt1\Content" @('branch', '-f', 'item/Q-001', 'HEAD')
    $null = G "$wt1\Content" @('switch', '-q', 'item/Q-001')
    Save-AssetCommit $wt1 'Item1\New.uasset' 'n1'
    Expect 'an item that lost that commit is told to take it back' (Merge 'Q-001') 2 "does not contain that commit(?s:.*)merge $stopped" 'cannot be fast-forwarded|Nobody knows'
    Join-MainContent $wt1 $stopped
    Expect 'Q-001 passes its tests again' (RunTests 'BossFightWorkTree1') 0
    Expect 'Q-001 is finished' (Merge 'Q-001') 0
    Test-Landed 'after Q-001'

    # 3. git merge main before Content took the commit in: the item has only code, so git moves the pointer and not Content.
    Save-Code $wt2 'code of Q-001'
    $null = G $wt2 @('merge', '-q', '--no-edit', 'main')
    $pin = Get-BFContentPin -Repo $wt2 -Commit 'HEAD'
    Expect 'behind in a worktree: move Content, do not commit the pointer' (Tool 'Check-Content' $check2) 1 "fetch .*BossFight\\Content main(?s:.*)merge --ff-only $pin" 'Commit the new'
    Expect 'the merge says the same' (Merge 'Q-002') 2 "merge --ff-only $pin" 'Commit the new'
    $null = G "$wt2\Content" @('fetch', '-q', "$main\Content", 'main')
    $null = G "$wt2\Content" @('merge', '-q', '--ff-only', $pin)
    Expect 'then it passes' (Tool 'Check-Content' $check2) 0

    # 4. git merge --abort takes Content off its branch.
    Save-AssetCommit $wt2 'Item2\B.uasset' 'b1'
    Save-AssetCommit $main 'Item1\A.uasset' 'a2'
    $null = Invoke-BFGit -Repo $wt2 -GitArgs @('merge', '-q', '--no-edit', 'main') -AllowFail
    Check 'the pointers conflict' ($global:BFLastGitExit -ne 0)
    $null = G $wt2 @('merge', '--abort')
    Expect 'detached: back to the branch' (Tool 'Check-Content' $check2) 1 "detached, not on 'item/Q-002'(?s:.*)switch item/Q-002\." 'Commit the new'
    $null = G "$wt2\Content" @('switch', '-q', 'item/Q-002')
    Expect 'then it passes' (Tool 'Check-Content' $check2) 0

    # 5. A free worktree with a commit of its own.
    Save-Asset $wt1 'Item1\A.uasset' 'x'
    $null = G "$wt1\Content" @('commit', '-q', '-a', '-m', 'on no branch')
    Expect 'ahead in a free worktree: keep the commit, go back' (Tool 'Check-Content' $check1) 1 'belongs to no item(?s:.*)switch --detach' 'Commit the new'
}

function Scene-Q {
    New-World 'Q'
    Save-AssetCommit $main 'Item1\A.uasset' 'a1'
    foreach ($w in $wt1, $wt2) {
        $null = G "$w\Content" @('fetch', '-q', "$main\Content", 'main')
        $null = G $w @('switch', '-q', '--detach', 'main')
    }
    # A new PC: every clone keeps its LFS files itself, and only those of the commit it checked out. The old version a0 is
    # in the history of Content and in no folder.
    $env:BOSSFIGHT_CONTENT_LFS = "$shared\NewPc"
    try {
        $now = @('a1', 'b0' | ForEach-Object { Get-Object $_ })
        $own = @()
        foreach ($w in $main, $wt1, $wt2) {
            $null = G "$w\Content" @('config', '--unset', 'lfs.storage')
            $own += Join-Path @(G "$w\Content" @('rev-parse', '--absolute-git-dir'))[0] 'lfs\objects'
        }
        foreach ($to in $own[0], "$shared\NewPc\objects") {
            foreach ($o in $now) {
                $dir = Join-Path $to ('{0}\{1}' -f $o.Name.Substring(0, 2), $o.Name.Substring(2, 2))
                $null = New-Item -ItemType Directory -Force -Path $dir
                Copy-Item -LiteralPath $o.FullName -Destination $dir
            }
        }
        $there = @(Get-ChildItem -LiteralPath "$shared\NewPc\objects" -Recurse -File | Where-Object { [System.IO.File]::ReadAllText($_.FullName) -eq 'a1' })[0]
        Rename-Item -LiteralPath $there.FullName -NewName 'away'
        Expect 'a file that only the clone has stops the change' (Tool 'Set-ContentConfig' @()) 2 'BossFight\\Content: 1 LFS file\(s\)'
        $null = Invoke-BFGit -Repo "$main\Content" -GitArgs @('config', '--local', '--get', 'lfs.storage') -AllowFail
        Check 'that clone was left as it was' ($global:BFLastGitExit -ne 0)
        Rename-Item -LiteralPath (Join-Path $there.DirectoryName 'away') -NewName $there.Name
        Set-ItemProperty -LiteralPath $there.FullName -Name IsReadOnly -Value $false
        Write-Text $there.FullName 'a'
        Expect 'a cut file in the shared folder counts as missing' (Tool 'Set-ContentConfig' @()) 2 'missing or damaged'
        Write-Text $there.FullName 'a1'
        Expect 'a clone without the old versions is set' (Tool 'Set-ContentConfig' @()) 0
        Check 'every clone uses the shared folder' (@($main, $wt1, $wt2 | Where-Object { (Get-BFContentState -Workspace $_).LfsShared }).Count -eq 3)
    } finally { $env:BOSSFIGHT_CONTENT_LFS = $null }
}

function Scene-R {
    New-World 'R'
    Expect 'Q-001 is assigned' (Assign 'Q-001') 0
    # 1. Git refuses the switch of the worktree after Content moved: main tracks a file that lies untracked in the worktree.
    foreach ($w in $wt1, $wt2) { Write-Text "$w\docs\clash.md" "untracked in the worktree`n" }
    Write-Text "$main\docs\clash.md" "tracked on main`n"
    $null = G $main @('add', 'docs/clash.md')
    Save-AssetCommit $main 'Item1\A.uasset' 'from main'
    $before = Rev "$wt2\Content"
    Expect 'the assignment fails, and says where Content is' (Assign 'Q-002' @('-Worktree', 'BossFightWorkTree2')) 1 'Content was put back\.'
    $s = Get-BFContentState -Workspace $wt2
    Check 'Content of the free worktree is back where it was, without a new branch' ($s.Clean -and $s.Head -eq $before -and -not $s.Branch -and -not (Get-BFContentBranchTip -Workspace $wt2 -Branch 'item/Q-002') -and (Read-Asset $wt2 'Item1\A.uasset') -eq 'a0') ($s | Out-String)
    Check 'main has no branch item/Q-002' (@(G $main @('branch', '--list', 'item/Q-002')).Count -eq 0)
    Expect 'the release fails, and says where Content is' (Release 'Q-001') 4 'Content was put back\.'
    $s = Get-BFContentState -Workspace $wt1
    Check 'Content of the item is back on its branch' ($s.Clean -and $s.Head -eq $before -and $s.Branch -eq 'item/Q-001') ($s | Out-String)
    foreach ($w in $wt1, $wt2) { Remove-Item -LiteralPath "$w\docs\clash.md" }

    # 2. The switch of Content itself fails: a program holds an LFS file, so git writes one asset and not the next.
    $object = Get-Object 'from main'
    $hold = [System.IO.File]::Open($object.FullName, 'Open', 'Read', 'None')
    try { $r = Assign 'Q-002' @('-Worktree', 'BossFightWorkTree2') } finally { $hold.Dispose() }
    Expect 'a switch of Content that fails is reported with the state Content is in' $r 1 'WorkTree2 was not switched\. .*Content is on [0-9a-f]+ \(detached\), with \d+ changed'
    Check 'the worktree did not move' ((Rev $wt2) -ne (Rev $main) -and @(G $main @('branch', '--list', 'item/Q-002')).Count -eq 0)

    # 3. The fast-forward in the main workspace fails.
    Join-MainContent $wt1 (Rev "$main\Content")
    Save-AssetCommit $wt1 'Item1\A.uasset' 'a1'
    Expect 'Q-001 passes its tests' (RunTests 'BossFightWorkTree1') 0
    $lock = Join-Path @(G "$main\Content" @('rev-parse', '--absolute-git-dir'))[0] 'index.lock'
    $start = Rev "$main\Content"
    Write-Text $lock ''
    try { $r = Merge 'Q-001' } finally { Remove-Item -LiteralPath $lock }
    Expect 'a fast-forward that fails is reported with the state Content is in' $r 4 "could not be fast-forwarded .*Content is on $($start.Substring(0, 9)) \(main\), with 0 changed" 'was not touched|nothing was changed'
    Check 'Content did not move and no record is left' ((Rev "$main\Content") -eq $start -and -not (Get-Record))
    Expect 'the next run merges' (Merge 'Q-001') 0
    Test-Landed 'after Q-001'
}

function Scene-S {
    # 1. main has the submodule, the worktrees are on commits with the plain folder.
    New-World 'S1' -Plain
    Expect 'Q-001 is assigned while Content is a plain folder' (Assign 'Q-001') 0
    Save-Asset $wt1 'Item1\A.uasset' 'a1'
    $null = G $wt1 @('commit', '-q', '-a', '-m', 'asset')
    Expect 'Q-001 passes its tests' (RunTests 'BossFightWorkTree1') 0
    $null = G $main @('rm', '-r', '-q', '--cached', 'Content')
    Move-Item -LiteralPath "$main\Content" -Destination (Join-Path (Split-Path $main -Parent) 'content-before')
    Add-ContentSubmodule
    $null = G $main @('add', '-A')
    $null = G $main @('commit', '-q', '-m', 'Content is a submodule')
    Complete-ContentSubmodule
    Test-OneSide

    # 2. The other way round.
    New-World 'S2'
    Expect 'Q-001 is assigned while Content is a submodule' (Assign 'Q-001') 0
    Save-AssetCommit $wt1 'Item1\A.uasset' 'a1'
    Expect 'Q-001 passes its tests' (RunTests 'BossFightWorkTree1') 0
    $null = G $main @('rm', '-q', '--cached', 'Content')
    foreach ($f in 'Content\.git', 'Content\.gitattributes', 'Content\.gitignore') { Remove-Item -LiteralPath "$main\$f" -Force }
    $null = G $main @('rm', '-q', '-f', '.gitmodules')
    $null = G $main @('add', '-A')
    $null = G $main @('commit', '-q', '-m', 'Content is a plain folder')
    Test-OneSide
}
function Test-OneSide {
    # The worktrees hold files that git does not know. Nothing may move while the two sides disagree.
    foreach ($w in $wt1, $wt2) { Save-Asset $w 'Scratch\Loose.uasset' 'mine' }
    $before = @($main, $wt1, $wt2 | ForEach-Object { Rev $_; Get-Snapshot "$_\Content" }) -join "`n"
    Expect 'the assignment is refused' (Assign 'Q-002' @('-Worktree', 'BossFightWorkTree2')) 3 'submodule on only one side'
    Expect 'the merge is refused' (Merge 'Q-001') 2 'Content is a submodule on only one of main and item/Q-001'
    Expect 'the release is refused' (Release 'Q-001' @('-DiscardUnmerged')) 2 'Content is a submodule on only one of item/Q-001 and main'
    $after = @($main, $wt1, $wt2 | ForEach-Object { Rev $_; Get-Snapshot "$_\Content" }) -join "`n"
    Check 'no commit and no file moved' ($before -ceq $after) "$before`n---`n$after"
    Check 'the branches are as they were' ((@(G $main @('for-each-ref', '--format=%(refname:short)', 'refs/heads')) -join ',') -ceq 'item/Q-001,main')
}

function Scene-T {
    New-World 'T'
    Save-AssetCommit $main 'Item1\A.uasset' 'from main'
    # 1. A shell with GIT_LFS_SKIP_SMUDGE set.
    $env:GIT_LFS_SKIP_SMUDGE = '1'
    try {
        Expect 'Q-001 is assigned' (Assign 'Q-001') 0
        Check 'the worktree has the asset, not its LFS pointer' ((Read-Asset $wt1 'Item1\A.uasset') -eq 'from main') (Read-Asset $wt1 'Item1\A.uasset')
        Save-AssetCommit $wt1 'Item1\A.uasset' 'a1'
        Expect 'Q-001 passes its tests' (RunTests 'BossFightWorkTree1') 0
        Expect 'Q-001 is merged' (Merge 'Q-001') 0
        Check 'the main workspace has the asset' ((Read-Asset $main 'Item1\A.uasset') -eq 'a1') (Read-Asset $main 'Item1\A.uasset')
        Expect 'Q-002 is assigned' (Assign 'Q-002' @('-Worktree', 'BossFightWorkTree2')) 0
        Save-AssetCommit $main 'Item1\A.uasset' 'later on main'
        Expect 'Q-002 is released' (Release 'Q-002') 0
        Check 'the free worktree has the asset' ((Read-Asset $wt2 'Item1\A.uasset') -eq 'later on main') (Read-Asset $wt2 'Item1\A.uasset')
    } finally { $env:GIT_LFS_SKIP_SMUDGE = $null }

    # 2. An LFS file that is there but cut short.
    $object = Get-Object 'later on main'
    Set-ItemProperty -LiteralPath $object.FullName -Name IsReadOnly -Value $false
    Write-Text $object.FullName 'later'
    $before = Get-Snapshot "$wt1\Content"
    Expect 'a damaged file of the commit main points at stops the assignment' (Assign 'Q-002' @('-Worktree', 'BossFightWorkTree1')) 2 'LFS file\(s\) .* missing or damaged'
    Check 'the worktree is as it was' ((Get-Snapshot "$wt1\Content") -ceq $before -and (Get-BFContentState -Workspace $wt1).Clean)
    Write-Text $object.FullName 'later on main'
    Expect 'with the file whole, Q-002 is assigned' (Assign 'Q-002' @('-Worktree', 'BossFightWorkTree1')) 0
    Save-AssetCommit $wt1 'Item2\B.uasset' 'b1'
    Expect 'Q-002 passes its tests' (RunTests 'BossFightWorkTree1') 0
    $object = Get-Object 'b1'
    Set-ItemProperty -LiteralPath $object.FullName -Name IsReadOnly -Value $false
    Write-Text $object.FullName 'b'
    $start = Rev "$main\Content"
    Expect 'a damaged file of the item stops the merge' (Merge 'Q-002') 2 'LFS file\(s\) .* missing or damaged'
    Check 'Content did not move' ((Rev "$main\Content") -eq $start)
}

function Scene-U {
    New-World 'U'
    Expect 'Q-001 is assigned' (Assign 'Q-001') 0
    Expect 'Q-002 is assigned' (Assign 'Q-002') 0
    Save-AssetCommit $wt1 'Item1\New.uasset' 'n1'
    Save-AssetCommit $wt1 'Item1\A.uasset' 'a1'
    Save-Code $wt1 'code of Q-001'
    Write-Text "$wt2\Source\Two.cpp" "// code of Q-002`n"
    $null = G $wt2 @('add', 'Source'); $null = G $wt2 @('commit', '-q', '-m', 'code only')
    Expect 'Q-001 passes its tests' (RunTests 'BossFightWorkTree1') 0
    Expect 'Q-002 passes its tests' (RunTests 'BossFightWorkTree2') 0
    Expect 'the merge of Q-001 stops halfway' (Merge-StopCommit 'Q-001') 4
    Undo-Merge
    Test-Landed 'after the undo'
    $undo = Rev "$main\Content"; $start = Rev $main
    $gone = 'is already in the history of [0-9a-f]+ that main points at, but \d file\(s\)(?s:.*)bring the assets back in a new Content commit'
    $advice = 'cannot be fast-forwarded|git -C Content merge|Merge main into item/Q-001 in its worktree'

    # 1. The item was not released, and its merge is tried again.
    Expect 'Q-001 is refused, and not told to take in the undo' (Merge 'Q-001') 2 $gone $advice
    Expect 'Q-002 changed no asset, and is told to' (Merge 'Q-002') 2 "Content comes first(?s:.*)cannot be fast-forwarded(?s:.*)merge $undo;" 'is already in the history|Merge main into item/Q-002 in its worktree'

    # 2. A new asset on top of the commit that was undone. Its Content and the undo have both moved on.
    $tip = Rev $wt1; $x = Rev "$wt1\Content"
    Save-AssetCommit $wt1 'Item1\Later.uasset' 'l1'
    Expect 'Q-001 is refused with a newer asset too' (Merge 'Q-001') 2 $gone $advice
    Join-MainContent $wt1 $undo
    Check 'the undo took the old assets out of the item' ((Read-Asset $wt1 'Item1\A.uasset') -eq 'a0' -and (Read-Asset $wt1 'Item1\Later.uasset') -eq 'l1')
    Expect 'Q-001 passes its tests without them' (RunTests 'BossFightWorkTree1') 0
    Expect 'Q-001 is refused after it took in the undo' (Merge 'Q-001') 2 $gone $advice

    # 3. The same with git merge main first: git moves the pointer to the undo by itself.
    $null = G "$wt1\Content" @('switch', '-q', '-C', 'item/Q-001', $x)
    $null = G $wt1 @('switch', '-q', '--no-recurse-submodules', '-C', 'item/Q-001', $tip)
    $null = G $wt1 @('merge', '-q', '--no-edit', 'main')
    $null = G "$wt1\Content" @('merge', '-q', '--ff-only', $undo)
    Check 'the item points at the undo' ((Get-BFContentPin -Repo $wt1 -Commit 'HEAD') -eq $undo -and (Get-BFContentState -Workspace $wt1).Clean)
    Expect 'Q-001 passes its tests on the undo' (RunTests 'BossFightWorkTree1') 0
    Expect 'Q-001 is refused on the undo' (Merge 'Q-001') 2 $gone $advice
    Check 'nothing of Q-001 is on main' ((Rev $main) -eq $start -and (Rev "$main\Content") -eq $undo -and (Read-Code $main) -notmatch 'Q-001')

    # 4. The order of docs/developing/workspaces.md for landing it after all. An asset changes once more on the way.
    $null = G "$wt1\Content" @('revert', '--no-edit', $undo)
    Save-AssetCommit $wt1 'Item1\A.uasset' 'a2'
    Expect 'Q-001 passes its tests with its assets' (RunTests 'BossFightWorkTree1') 0
    Expect 'Q-001 is merged' (Merge 'Q-001') 0
    Test-Landed 'after Q-001'
    Check 'the assets and the code of Q-001 are on main' ((Read-Asset $main 'Item1\A.uasset') -eq 'a2' -and (Read-Asset $main 'Item1\New.uasset') -eq 'n1' -and (Read-Code $main) -match 'code of Q-001')

    # 5. The item without assets takes in Content twice, and goes in.
    Join-MainContent $wt2 (Rev "$main\Content")
    Save-AssetCommit $main 'Item1\A.uasset' 'a3'
    Expect 'Q-002 is told to take in Content again' (Merge 'Q-002') 2 'cannot be fast-forwarded' 'is already in the history'
    Join-MainContent $wt2 (Rev "$main\Content")
    Expect 'Q-002 passes its tests again' (RunTests 'BossFightWorkTree2') 0
    Expect 'Q-002 is merged' (Merge 'Q-002') 0
    Test-Landed 'after Q-002'
}

function Scene-V {
    New-World 'V'
    Expect 'Q-001 is assigned' (Assign 'Q-001') 0
    Expect 'Q-002 is assigned' (Assign 'Q-002') 0
    Save-AssetCommit $wt1 'Item1\A.uasset' 'a1'
    Save-Code $wt1 'code of Q-001'
    Write-Text "$wt2\Source\Two.cpp" "// code of Q-002`n"
    $null = G $wt2 @('add', 'Source'); $null = G $wt2 @('commit', '-q', '-m', 'code only')
    Expect 'Q-001 passes its tests' (RunTests 'BossFightWorkTree1') 0
    $before = Rev "$main\Content"
    Expect 'the merge of Q-001 stops halfway' (Merge-StopSquash 'Q-001') 4
    # A session commits a document on main and takes the pointer along.
    Write-Text "$main\docs\note.md" "note`n"
    $null = G $main @('add', 'docs/note.md')
    $null = G $main @('commit', '-q', '-a', '-m', 'docs: a note')
    Test-Landed 'after that commit'
    $half = 'the Content of item/Q-001 is on main without the merge of that branch'
    Expect 'Check-Content fails in the main workspace' (Tool 'Check-Content' @('-Workspace', $main)) 1 "FAIL  $half(?s:.*)Merge-Item\.ps1 -Item Q-001" 'stopped halfway|\n  ok'
    Expect 'a worktree gets a note' (Tool 'Check-Content' @('-Workspace', $wt2)) 0 "note  $half"
    Test-HookLine 'the session hook says it, and gives no order' (Get-HookLine $main) $half
    Join-MainContent $wt2 'FETCH_HEAD'
    Expect 'Q-002 passes its tests on it' (RunTests 'BossFightWorkTree2') 0
    Expect 'Q-002 is refused' (Merge 'Q-002') 2 "$half.*Finish that merge first" 'can be fast-forwarded'
    Expect 'Q-001 is not released' (Release 'Q-001' @('-DiscardUnmerged')) 2 $half
    Expect 'Q-001 is told to take in main' (Merge 'Q-001') 2 'Merge main into item/Q-001 in its worktree' 'Content comes first|is already in the history|Finish that merge'
    Check 'the record is kept' ((Get-Record).item -eq 'Q-001')

    # The item goes on with a new asset and stops again. Somebody puts Content back: the first asset is still on main without code.
    $landed = Rev "$main\Content"
    $null = G $wt1 @('merge', '-q', '--no-edit', 'main')
    Save-AssetCommit $wt1 'Item1\New.uasset' 'n1'
    Expect 'Q-001 passes its tests again' (RunTests 'BossFightWorkTree1') 0
    Expect 'the merge of Q-001 stops halfway again' (Merge-StopSquash 'Q-001') 4
    $null = G "$main\Content" @('switch', '-q', '--detach', $landed)
    $null = G "$main\Content" @('branch', '-f', 'main', $landed)
    $null = G "$main\Content" @('switch', '-q', 'main')
    Expect 'Q-002 is still refused' (Merge 'Q-002') 2 $half
    Check 'the record is kept again' ((Get-Record).from -eq $before)
    Expect 'Q-001 is merged under the usual conditions' (Merge 'Q-001') 0 'the script lands the rest of it'
    Test-Landed 'after Q-001'
    Check 'the assets and the code of Q-001 are on main, and the record is gone' ((Read-Asset $main 'Item1\A.uasset') -eq 'a1' -and (Read-Asset $main 'Item1\New.uasset') -eq 'n1' -and (Read-Code $main) -match 'code of Q-001' -and -not (Get-Record))

    # The same accident, and the item is given up.
    Expect 'Q-001 is assigned again' (Assign 'Q-001' @('-Worktree', 'BossFightWorkTree1')) 0
    Save-AssetCommit $wt1 'Item1\A.uasset' 'a5'
    Save-Code $wt1 'more code of Q-001'
    Expect 'Q-001 passes its tests once more' (RunTests 'BossFightWorkTree1') 0
    Expect 'the merge of Q-001 stops halfway once more' (Merge-StopSquash 'Q-001') 4
    $null = G $main @('commit', '-q', '-a', '-m', 'docs: takes the pointer along')
    Undo-Merge
    Expect 'Check-Content passes after the undo' (Tool 'Check-Content' @('-Workspace', $main)) 0 '' 'item/Q-001'
    Check 'the asset is the one from before' ((Read-Asset $main 'Item1\A.uasset') -eq 'a1')
    # The only file of the item gets a third state on main. It is still the item's commit that git would drop.
    Save-AssetCommit $main 'Item1\A.uasset' 'a9'
    Expect 'Q-001 cannot land without its asset' (Merge 'Q-001') 2 'has nothing of it\. Deleted it(?s:.*)is already in the history' 'cannot be fast-forwarded'
    Expect 'Q-001 is released' (Release 'Q-001' @('-DiscardUnmerged')) 0

    # The branch is gone, or landed: the record is old.
    $file = "$main\.git\bossfight-merge-content.json"
    foreach ($b in 'item/Q-009', 'landed') {
        if ($b -eq 'landed') { $null = G $main @('branch', $b, 'main') }
        Write-Text $file ([ordered]@{ item = 'Q-009'; branch = $b; from = $before; to = (Rev "$main\Content"); started = '2026-12-30T00:00:00' } | ConvertTo-Json)
        Expect "the record of $b is old" (Merge 'Q-002' @('-DryRun')) 2 'that merge ended\. A real run deletes it' 'Finish that merge first'
    }
}

function Scene-W {
    New-World 'W'
    Expect 'Q-001 is assigned' (Assign 'Q-001') 0
    Expect 'Q-002 is assigned' (Assign 'Q-002') 0
    Save-AssetCommit $wt1 'Item1\A.uasset' 'a1'
    Save-Code $wt1 'code of Q-001'
    Write-Text "$wt2\Source\Two.cpp" "// code of Q-002`n"
    $null = G $wt2 @('add', 'Source'); $null = G $wt2 @('commit', '-q', '-m', 'code only')
    Expect 'Q-001 passes its tests' (RunTests 'BossFightWorkTree1') 0
    Expect 'Q-002 passes its tests' (RunTests 'BossFightWorkTree2') 0
    Expect 'the merge of Q-001 stops halfway' (Merge-StopSquash 'Q-001') 4
    $stopped = 'the merge of item/Q-001 stopped halfway'
    $check = @('-Workspace', $main)

    # 1. While a merge runs, nothing has stopped.
    $lock = "$main\.git\bossfight-merge.lock"
    Write-Text $lock "2026-12-30T00:00:00 item/Q-001 pid 1`n"
    try {
        Expect 'Check-Content says that a merge is running' (Tool 'Check-Content' $check) 1 'a merge or a release is running .*item/Q-001 pid 1(?s:.*)Wait until it ends' 'stopped halfway|Merge-Item|by hand'
        $line = Get-HookLine $main
        Test-HookLine 'the session hook says so too' $line 'a merge or a release is running .*item/Q-001 pid 1'
        Check 'and not that it stopped' ($line -notmatch 'stopped') $line
    } finally { Remove-Item -LiteralPath $lock }

    # 2. git submodule update takes HEAD of Content back. Its branch main keeps the commit of the stopped merge.
    $null = G $main @('submodule', 'update', '-q')
    $s = Get-BFContentState -Workspace $main
    Check 'Content is detached on the commit main points at' ($s.Clean -and -not $s.Branch -and (Rev "$main\Content" 'refs/heads/main') -eq (Rev "$wt1\Content"))
    Expect 'Q-002 is refused' (Merge 'Q-002') 2 "$stopped.*Finish that merge first"
    foreach ($n in 'Q-001', 'ITEM/Q-001', 'Item/q-001') { Expect "$n is not released" (Release $n @('-DiscardUnmerged')) 2 $stopped }
    $back = 'switch main\.(?s:.*)Merge-Item\.ps1 -Item Q-001 again'
    Expect 'Check-Content says how to go on' (Tool 'Check-Content' $check) 1 $back
    Expect 'Q-001 is told how to go on' (Merge 'Q-001') 2 $back 'can be fast-forwarded'
    Check 'the record and the branch are kept' ((Get-Record).item -eq 'Q-001' -and @(G $main @('branch', '--list', 'item/Q-001')).Count -eq 1)

    # 3. The record is lost. The item could still be the one whose merge stopped.
    $file = "$main\.git\bossfight-merge-content.json"
    Rename-Item -LiteralPath $file -NewName 'away.json'
    $lost = 'Content holds [0-9a-f]+, ahead of [0-9a-f]+ that main points at, and no merge left a record'
    Expect 'Q-001 is not released while the branch main of Content is ahead' (Release 'Q-001' @('-DiscardUnmerged')) 2 $lost
    $null = G "$main\Content" @('switch', '-q', 'main')
    Expect 'Q-001 is not released while Content is ahead' (Release 'Q-001' @('-DiscardUnmerged')) 2 $lost
    Expect 'an item whose Content landed can be released' (Release 'Q-002' @('-DryRun', '-DiscardUnmerged')) 0 '' 'no merge left a record'
    $null = G "$main\Content" @('switch', '-q', '--detach', 'main')
    $null = G "$main\Content" @('branch', '-f', 'main', 'HEAD~1')
    Expect 'Q-001 is not released while only HEAD of Content is ahead' (Release 'Q-001' @('-DiscardUnmerged')) 2 $lost
    $null = G "$main\Content" @('branch', '-f', 'main', 'HEAD')
    $null = G "$main\Content" @('switch', '-q', 'main')
    Rename-Item -LiteralPath "$main\.git\away.json" -NewName (Split-Path $file -Leaf)

    Expect 'Q-001 is finished' (Merge 'Q-001') 0 'goes on from there'
    Test-Landed 'after Q-001'
    Check 'the asset and the code of Q-001 are on main' ((Read-Asset $main 'Item1\A.uasset') -eq 'a1' -and (Read-Code $main) -match 'code of Q-001' -and -not (Get-Record))
    Expect 'Q-002 is released in another letter case' (Release 'ITEM/Q-002' @('-DiscardUnmerged')) 0 '(?-i:the branch is item/Q-002)'
    Check 'its branch is gone in both repositories' (@(G $main @('branch', '--list', 'item/Q-002')).Count -eq 0 -and -not (Get-BFContentBranchTip -Workspace $wt2 -Branch 'item/Q-002'))
}

$scenes = @('A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L', 'M', 'N', 'O', 'P', 'Q', 'R', 'S', 'T', 'U', 'V', 'W')
if ($Scene) { $scenes = @($Scene.ToUpperInvariant() -split '[, ]+' | Where-Object { $_ }) }

# The worlds must not see the user's git settings or the environment of a surrounding git or session.
$saved = @{}
$names = @('BOSSFIGHT_SHARED', 'BOSSFIGHT_CONTENT_LFS', 'BOSSFIGHT_UE_ROOT', 'CLAUDE_PROJECT_DIR', 'BF_FAKE_TOUCH', 'GIT_CONFIG_GLOBAL', 'GIT_LFS_SKIP_SMUDGE',
    'GIT_CEILING_DIRECTORIES', 'GIT_DIR', 'GIT_WORK_TREE', 'GIT_INDEX_FILE', 'GIT_ALTERNATE_OBJECT_DIRECTORIES', 'GIT_CONFIG_PARAMETERS', 'GIT_CONFIG_COUNT')
foreach ($n in $names) { $saved[$n] = [Environment]::GetEnvironmentVariable($n); Set-EnvValue $n $null }
$clock = [System.Diagnostics.Stopwatch]::StartNew()
$summary = @()
try {
    Remove-Root
    Write-Text $marker ''
    # -Root can lie inside the real repository. Git must not climb up to it from a folder here that has no .git. The parent is
    # named too, because git looks above a folder that is itself named here.
    $env:GIT_CEILING_DIRECTORIES = $Root + ';' + (Split-Path $Root -Parent)
    $null = New-Item -ItemType Directory -Force -Path (Join-Path $Root 'nothing')
    foreach ($d in $Root, (Join-Path $Root 'nothing')) {
        $null = Invoke-BFGit -Repo $d -GitArgs @('rev-parse', '--git-dir') -AllowFail
        if ($global:BFLastGitExit -eq 0) { throw "git finds a repository from $d. The worlds would not be separate." }
    }
    $env:GIT_CONFIG_GLOBAL = Join-Path $Root 'gitconfig'
    Write-Text $env:GIT_CONFIG_GLOBAL "[user]`n`tname = Content Test`n`temail = test@example.com`n[core]`n`tautocrlf = true`n`tsafecrlf = false`n"
    $null = G $Root @('lfs', 'install', '--skip-repo')
    New-Engine
    Write-Host ("PowerShell {0}, {1}, worlds in {2}" -f $PSVersionTable.PSVersion, @(G $Root @('--version'))[0], $Root)
    foreach ($s in $scenes) {
        Write-Host "Scene $s"
        $script:sceneFailures = 0
        try { & "Scene-$s" } catch { Check "scene $s ran to its end" $false ("{0}`n{1}" -f $_.Exception.Message, $_.ScriptStackTrace) }
        $summary += ("Scene {0}: {1}" -f $s, $(if ($script:sceneFailures) { "FAIL ($($script:sceneFailures))" } else { 'pass' }))
    }
    if (-not $Keep -and $script:failures -eq 0) { Remove-Root }
} finally {
    foreach ($n in $names) { Set-EnvValue $n $saved[$n] }
}
Write-Host ''
$summary | ForEach-Object { Write-Host $_ }
Write-Host ("{0} failed check(s), {1:N0} s" -f $script:failures, $clock.Elapsed.TotalSeconds)
if ($script:failures -gt 0) { exit 1 }
exit 0
