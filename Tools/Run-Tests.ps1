<#
.SYNOPSIS
  Builds a worktree's editor target, compiles the Shipping game when the branch changed code, and runs the automation
  tests from the command line. Writes a record that Merge-Item.ps1 reads.

.DESCRIPTION
  -Worktree names the worktree by folder name (BossFightWorkTree1) or path. The main workspace works too.
  1. Refuses (exit 2) while an editor has that worktree's .uproject open: close it first. Never closes it.
  2. Unless -SkipBuild, builds the editor target with Tools\Build-Editor.ps1 (exit 1 when the build fails).
  3. In a full run, when the branch changed Source/ or BossFight.uproject since it left -TargetBranch (documents do not
     count), compiles the game target for Shipping. No packaging. A failure ends the run (exit 1) before the tests.
  4. Runs: UnrealEditor-Cmd.exe <uproject> -ExecCmds="Automation RunTests <Filter>;Quit" -unattended -nullrhi -nosplash
     -nopause -BFSpeaker=0 -abslog=<log> (docs/developing/code-standards/testing.md, the section on running automation tests from the command line).
     The default filter runs in two processes at the same time: BossFight.Dragon and every other group. The groups come
     from the test names in Source/. Each process also lists every test of the editor, and the run fails when a test with
     BossFight anywhere in its name ran in no process or in two. -OneProcess runs all in one. The second process has its own Saved folder.
  5. Reads each log: "Found N automation tests" and one "Test Completed. Result={...}" line per test.
  6. Writes <worktree>\context\test-results\<HEAD hash>.json for a full run: the default filter, with the build, on a
     clean worktree. Any other run writes <HEAD hash>-<time>-partial.json, so the full record of the commit stays.
     The record: worktree, branch, head, clean (no tracked changes and no
     untracked files under Source, Content, Config, Plugins), filter, found, passed, failed, failedTests, exitCode,
     build, shipping (required, ran, exitCode, seconds), log, started, finished, success. parts has one entry for each
     process: name, filter, found, passed, failed, exitCode, timedOut, seconds, log. The numbers above them are the sums.
  When Content is a submodule, the script also checks it at the start and at the end (Get-BFContentState):
  - clean is false when Content has uncommitted or untracked files, or is on another commit than HEAD points at, and when
    the worktree is on item/<Q-NNN> but its Content is not on that branch.
  - The record gets content: commit and pinned (at the start), branch, endCommit, clean, changedDuringRun.
  - When that state changed while the script ran, success and clean are false and the record goes to a -partial file.
  - An lfs.storage that is not the shared folder is only reported.
  success is true only when found > 0, every found test passed, none failed, every process exited with 0 and did not
  time out. Exit 0 on success, 1 otherwise (Found 0, a failure, a missing line, a timeout). Merge-Item.ps1 reads
  only the record of a full run.

.EXAMPLE
  powershell -NoProfile -ExecutionPolicy Bypass -File Tools\Run-Tests.ps1 -Worktree BossFightWorkTree1
.EXAMPLE
  pwsh -File Tools\Run-Tests.ps1 -Worktree BossFightWorkTree1 -Filter BossFight.Attack -SkipBuild
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Worktree,
    [string]$Filter = 'BossFight',
    [switch]$SkipBuild,
    [string]$MainWorkspace,
    [string]$TargetBranch = 'main',
    [string]$EngineRoot,
    [int]$TimeoutMinutes = 60,
    [switch]$OneProcess
)

$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'lib\BossFightTools.ps1')

if ($Filter -notmatch '^[A-Za-z0-9_.+:-]+$') { Exit-BF "The filter '$Filter' has characters the command line cannot carry (use letters, digits, '.', '_', '-', '+', ':')." 2 }
if (-not $MainWorkspace) { $MainWorkspace = (Get-BFWorkspace -Path (Join-Path $PSScriptRoot '..')).Main.Path }
$MainWorkspace = ConvertTo-BFPath $MainWorkspace
$wt = Resolve-BFWorktree -Repo $MainWorkspace -Worktree $Worktree
if (-not $wt) { Exit-BF "$Worktree is not a worktree of $MainWorkspace." 2 }
$project = Join-Path $wt.Path 'BossFight.uproject'
if (-not (Test-Path -LiteralPath $project)) { Exit-BF "$project not found." 2 }

function Test-EditorOpen {
    $ed = @(Get-BFEditorProcesses -Project $project)
    if ($ed.Count -gt 0) {
        Exit-BF ("An editor has {0} open (PID {1}). Close it, then run again. This script never closes an editor." -f $project, (($ed | ForEach-Object { $_.ProcessId }) -join ', ')) 2
    }
}
Test-EditorOpen

$head = @(Invoke-BFGit -Repo $wt.Path -GitArgs @('rev-parse', 'HEAD'))[0]
$branch = $wt.Branch
$guarded = @('Content', 'Config', 'Source', 'Plugins', 'BossFight.uproject')
$tracked = @(Invoke-BFGit -Repo $wt.Path -GitArgs @('status', '--porcelain', '--untracked-files=no'))
$untracked = @(Invoke-BFGit -Repo $wt.Path -GitArgs (@('status', '--porcelain', '--untracked-files=all', '--') + $guarded) | Where-Object { $_.StartsWith('?? ') })
$clean = ($tracked.Count -eq 0 -and $untracked.Count -eq 0)
Write-Host ("Worktree {0}  branch {1}  HEAD {2}" -f $wt.Path, $(if ($branch) { $branch } else { '(detached)' }), $head.Substring(0, 9))
if (-not $clean) { Write-Warning ("The worktree has uncommitted changes ({0} tracked, {1} untracked under Source/Content/Config/Plugins). The record goes to a -partial file, which Merge-Item.ps1 does not read." -f $tracked.Count, $untracked.Count) }

$content = Get-BFContentState -Workspace $wt.Path
if ($content.IsSubmodule) {
    # An item's Content belongs on the item's branch. Merge-Item.ps1 asks for it, so a full record without it would be of no use.
    $itemBranch = if ($branch -match '^item/Q-\d+$') { $branch } else { $null }
    foreach ($p in @(Get-BFContentProblems -State $content -ExpectBranch $itemBranch)) { Write-Warning $p }
    if (-not $content.Clean -or ($itemBranch -and $content.Branch -cne $itemBranch)) {
        $clean = $false
        Write-Warning ("Content is not clean or not on its branch. The record goes to a -partial file, which Merge-Item.ps1 does not read. Tools\Check-Content.ps1 -Workspace {0} says what to do." -f (Format-BFArg $wt.Path))
    }
    Write-Host ("Content {0}  branch {1}" -f (Format-BFHash $content.Head), $(if ($content.Branch) { $content.Branch } else { '(detached)' }))
}

$outDir = Join-Path $wt.Path 'context\test-results'
New-Item -ItemType Directory -Force -Path $outDir | Out-Null
$stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
$log = Join-Path $outDir ("{0}-{1}.log" -f $head, $stamp)
$stdout = Join-Path $outDir ("{0}-{1}.stdout.txt" -f $head, $stamp)
$full = ($Filter -ceq 'BossFight' -and -not $SkipBuild -and $clean)
$partialFile = Join-Path $outDir ("{0}-{1}-partial.json" -f $head, $stamp)
$recFile = if ($full) { Join-Path $outDir ("{0}.json" -f $head) } else { $partialFile }
$shippingChanges = @()
if ($full) { $shippingChanges = @(Get-BFShippingChanges -Repo $wt.Path -Target $TargetBranch -Head $head) }
$started = Get-Date

$rec = [ordered]@{
    worktree = $wt.Name; path = $wt.Path; branch = $branch; head = $head; clean = $clean; filter = $Filter
    found = $null; passed = 0; failed = 0; failedTests = @(); exitCode = $null; timedOut = $false
    build = [ordered]@{ ran = (-not $SkipBuild); exitCode = $null }
    shipping = [ordered]@{ required = ($shippingChanges.Count -gt 0); ran = $false; exitCode = $null; seconds = $null }
    parts = @(); log = $log; started = $started.ToString('s'); finished = $null; success = $false; reason = $null
}
if ($content.IsSubmodule) {
    $rec.content = [ordered]@{ commit = $content.Head; pinned = $content.Pinned; branch = $content.Branch; endCommit = $null; clean = $content.Clean; changedDuringRun = $null }
}
function Save-Record([string]$Reason) {
    if ($content.IsSubmodule) {
        # Tests that ran on assets that changed under them prove nothing about any commit.
        $end = Get-BFContentState -Workspace $wt.Path
        $rec.content.endCommit = $end.Head
        $rec.content.changedDuringRun = ($end.Signature -cne $content.Signature)
        if ($rec.content.changedDuringRun) {
            $rec.content.clean = $false; $rec.clean = $false; $rec.success = $false
            $script:recFile = $partialFile
            $why = ("Content changed while the script ran: {0}" -f ((@(Get-BFContentProblems -State $end -IgnoreStorage) + "Content is on $($end.Head), it was on $($content.Head)") -join '; '))
            $Reason = if ($Reason) { "$Reason; $why" } else { $why }
        }
    }
    $rec.finished = (Get-Date).ToString('s')
    $rec.reason = $Reason
    [System.IO.File]::WriteAllText($recFile, ($rec | ConvertTo-Json -Depth 5), $script:BFUtf8NoBom)
    Write-Host ("Record: {0}" -f $recFile)
}

# Build.
$hostExe = (Get-Process -Id $PID).Path
$bargs = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', (Join-Path $PSScriptRoot 'Build-Editor.ps1'), '-Workspace', $wt.Path)
if ($EngineRoot) { $bargs += @('-EngineRoot', $EngineRoot) }
if (-not $SkipBuild) {
    & $hostExe @bargs
    $rec.build.exitCode = $LASTEXITCODE
    if ($LASTEXITCODE -ne 0) {
        Save-Record ("build failed with exit code {0}" -f $LASTEXITCODE)
        Exit-BF ("The build failed (exit {0}). No tests ran." -f $LASTEXITCODE) 1
    }
    Test-EditorOpen
}

# Compile Shipping.
if ($rec.shipping.required) {
    Write-Host ("Shipping: the branch changed {0} file(s) in Source/ or BossFight.uproject since {1}" -f $shippingChanges.Count, $TargetBranch)
    $shippingStarted = Get-Date
    & $hostExe @bargs -Target BossFight -Configuration Shipping
    $rec.shipping.ran = $true
    $rec.shipping.exitCode = $LASTEXITCODE
    $rec.shipping.seconds = [int]((Get-Date) - $shippingStarted).TotalSeconds
    if ($rec.shipping.exitCode -ne 0) {
        Save-Record ("the Shipping compile failed with exit code {0}" -f $rec.shipping.exitCode)
        Exit-BF ("The Shipping compile failed (exit {0}). No tests ran." -f $rec.shipping.exitCode) 1
    }
    Test-EditorOpen
}

# Run the tests.
$engine = Get-BFEngineRoot -Project $project -Override $EngineRoot
$exe = Join-Path $engine 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
if (-not (Test-Path -LiteralPath $exe)) { throw "UnrealEditor-Cmd.exe not found: $exe" }
function Get-TestGroups {
    # The second part of every test name in Source/: Dragon, Smoke, Flow and so on.
    $names = @(Get-ChildItem -LiteralPath (Join-Path $wt.Path 'Source') -Recurse -Filter '*.cpp' | ForEach-Object {
        [regex]::Matches([System.IO.File]::ReadAllText($_.FullName), 'IMPLEMENT_\w*AUTOMATION_TEST\w*\([^"]*"BossFight\.(\w+)') | ForEach-Object { $_.Groups[1].Value } })
    return @($names | Sort-Object -Unique)
}

$parts = @([ordered]@{ name = 'all'; filter = $Filter })
if ($Filter -ceq 'BossFight' -and -not $OneProcess) {
    $rest = @(Get-TestGroups | Where-Object { $_ -cne 'Dragon' })
    if ($rest.Count -gt 0) {
        $parts = @([ordered]@{ name = 'dragon'; filter = 'StartsWith:BossFight.Dragon' },
            [ordered]@{ name = 'rest'; filter = (($rest | ForEach-Object { "StartsWith:BossFight.$_" }) -join '+') })
    }
}
$split = ($parts.Count -gt 1)
$running = @()
Test-EditorOpen
foreach ($part in $parts) {
    $partLog = if ($split) { $log -replace '\.log$', ('-{0}.log' -f $part.name) } else { $log }
    $partOut = if ($split) { $stdout -replace '\.stdout\.txt$', ('-{0}.stdout.txt' -f $part.name) } else { $stdout }
    $list = if ($split) { 'List;' } else { '' }
    $argLine = ('"{0}" -ExecCmds="Automation {4}RunTests {1};Quit" -unattended -nullrhi -nosplash -nopause {3} -abslog="{2}"' -f $project, $part.filter, $partLog, ((Get-BFSoundArgs) -join ' '), $list)
    # Two editors of one project write the same settings and temporary files. The part with the smoke test keeps the usual folder.
    if ($part.name -eq 'dragon') { $argLine += (' -userdir="{0}"' -f (Join-Path $wt.Path 'context\out\tests-user')) }
    Write-Host ("Run: {0} {1}" -f $exe, $argLine)
    $proc = Start-Process -FilePath $exe -ArgumentList $argLine -NoNewWindow -PassThru -RedirectStandardOutput $partOut
    $null = $proc.Handle  # Windows PowerShell 5.1 loses ExitCode unless the handle is opened while the process runs.
    $running += [pscustomobject]@{ Part = $part; Process = $proc; Log = $partLog; Out = $partOut; Started = (Get-Date); TimedOut = $false }
}
$deadline = (Get-Date).AddMinutes($TimeoutMinutes)
foreach ($r in $running) {
    if (-not $r.Process.WaitForExit([int][Math]::Max(0, ($deadline - (Get-Date)).TotalMilliseconds))) {
        $r.TimedOut = $true
        Write-Warning ("No exit after {0} min. Stopping PID {1} (started by this script)." -f $TimeoutMinutes, $r.Process.Id)
        try { Stop-Process -Id $r.Process.Id -Force -ErrorAction Stop } catch { Write-Warning $_.Exception.Message }
    }
    $r.Process.WaitForExit(30000) | Out-Null
}

$listed = @(); $ran = @(); $failedTests = @(); $reasons = @(); $found = $null
foreach ($r in $running) {
    $timedOut = $r.TimedOut
    $exitCode = $null; $seconds = $null
    try { $exitCode = $r.Process.ExitCode; $seconds = [int]($r.Process.ExitTime - $r.Started).TotalSeconds } catch { }

    # Read the log.
    $logText = ''; $partLog = $r.Log
    if (Test-Path -LiteralPath $r.Log) { $logText = [System.IO.File]::ReadAllText($r.Log) }
    elseif (Test-Path -LiteralPath $r.Out) { $logText = [System.IO.File]::ReadAllText($r.Out); $partLog = $r.Out }
    $partFound = $null; $passed = 0; $failed = 0
    $m = [regex]::Matches($logText, 'Found (\d+) automation tests? based on')
    if ($m.Count -gt 0) { $partFound = [int]$m[$m.Count - 1].Groups[1].Value }
    elseif ($logText -match 'No automation tests matched') { $partFound = 0 }
    foreach ($t in [regex]::Matches($logText, 'Test Completed\. Result=\{([^}]*)\} Name=\{[^}]*\} Path=\{([^}]*)\}')) {
        $ran += $t.Groups[2].Value
        if ($t.Groups[1].Value -eq 'Success') { $passed++ } else { $failed++; $failedTests += ("{0} ({1})" -f $t.Groups[2].Value, $t.Groups[1].Value) }
    }
    # The filter of one process matches BossFight anywhere in a name, so the list has to be read the same way.
    $listed += @([regex]::Matches($logText, "(?i)LogAutomationCommandLine: Display: \t'([^\r\n]*BossFight[^\r\n]*)'") | ForEach-Object { $_.Groups[1].Value })

    $partReason = $null
    if ($timedOut) { $partReason = "timed out after $TimeoutMinutes min" }
    elseif ($null -eq $partFound) { $partReason = "no 'Found N automation tests' line in the log" }
    elseif ($partFound -eq 0) { $partReason = "Found 0: the filter '$($r.Part.filter)' matched no test" }
    elseif ($failed -gt 0) { $partReason = ("{0} test(s) failed" -f $failed) }
    elseif ($passed -ne $partFound) { $partReason = ("{0} of {1} found test(s) reported a result" -f $passed, $partFound) }
    elseif ($exitCode -ne 0) { $partReason = ("the editor exited with {0}" -f $exitCode) }
    if ($partReason) { $reasons += $(if ($split) { "{0}: {1}" -f $r.Part.name, $partReason } else { $partReason }) }

    if ($null -ne $partFound) { $found = [int]$found + $partFound }
    $rec.passed += $passed; $rec.failed += $failed
    if ($timedOut) { $rec.timedOut = $true }
    # The first exit code that is not 0 stands for the run.
    if ($null -eq $rec.exitCode -and $rec.parts.Count -eq 0 -or $rec.exitCode -eq 0) { $rec.exitCode = $exitCode }
    $rec.parts += [ordered]@{ name = $r.Part.name; filter = $r.Part.filter; found = $partFound; passed = $passed; failed = $failed; exitCode = $exitCode; timedOut = $timedOut; seconds = $seconds; log = $partLog }
}
$rec.found = $found
$rec.failedTests = $failedTests
$rec.log = $rec.parts[0].log
if ($split -and $reasons.Count -eq 0) {
    $all = @($listed | Sort-Object -Unique)
    $missed = @($all | Where-Object { $ran -cnotcontains $_ })
    $twice = @($ran | Group-Object -CaseSensitive | Where-Object { $_.Count -gt 1 } | ForEach-Object { $_.Name })
    if ($all.Count -eq 0) { $reasons += 'the editor listed no test, so nothing shows that the two processes ran them all' }
    if ($missed.Count -gt 0) { $reasons += ("{0} test(s) ran in no process: {1}" -f $missed.Count, ($missed -join ', ')) }
    if ($twice.Count -gt 0) { $reasons += ("{0} test(s) ran in both processes: {1}" -f $twice.Count, ($twice -join ', ')) }
}
$reason = if ($reasons.Count -gt 0) { $reasons -join '; ' } else { $null }
$rec.success = ($null -eq $reason)
Save-Record $reason

Write-Host ("Filter '{0}': found {1}, passed {2}, failed {3}, exit code {4}. Log: {5}" -f $Filter, $rec.found, $rec.passed, $rec.failed, $rec.exitCode, $rec.log)
foreach ($f in ($failedTests | Select-Object -First 20)) { Write-Host ("  FAIL  " + $f) }
if ($rec.success) { Write-Host 'PASS'; exit 0 }
[Console]::Error.WriteLine('ERROR: ' + $rec.reason)
exit 1
