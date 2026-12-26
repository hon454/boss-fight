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
  5. Reads the log: "Found N automation tests" and one "Test Completed. Result={...}" line per test.
  6. Writes <worktree>\context\test-results\<HEAD hash>.json for a full run: the default filter, with the build, on a
     clean worktree. Any other run writes <HEAD hash>-<time>-partial.json, so the full record of the commit stays.
     The record: worktree, branch, head, clean (no tracked changes and no
     untracked files under Source, Content, Config, Plugins), filter, found, passed, failed, failedTests, exitCode,
     build, shipping (required, ran, exitCode, seconds), log, started, finished, success.
  success is true only when found > 0, every found test passed, none failed, the editor exited with 0 and did not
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
    [int]$TimeoutMinutes = 60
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

$outDir = Join-Path $wt.Path 'context\test-results'
New-Item -ItemType Directory -Force -Path $outDir | Out-Null
$stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
$log = Join-Path $outDir ("{0}-{1}.log" -f $head, $stamp)
$stdout = Join-Path $outDir ("{0}-{1}.stdout.txt" -f $head, $stamp)
$full = ($Filter -ceq 'BossFight' -and -not $SkipBuild -and $clean)
$recFile = Join-Path $outDir $(if ($full) { "{0}.json" -f $head } else { "{0}-{1}-partial.json" -f $head, $stamp })
$shippingChanges = @()
if ($full) { $shippingChanges = @(Get-BFShippingChanges -Repo $wt.Path -Target $TargetBranch -Head $head) }
$started = Get-Date

$rec = [ordered]@{
    worktree = $wt.Name; path = $wt.Path; branch = $branch; head = $head; clean = $clean; filter = $Filter
    found = $null; passed = 0; failed = 0; failedTests = @(); exitCode = $null; timedOut = $false
    build = [ordered]@{ ran = (-not $SkipBuild); exitCode = $null }
    shipping = [ordered]@{ required = ($shippingChanges.Count -gt 0); ran = $false; exitCode = $null; seconds = $null }
    log = $log; started = $started.ToString('s'); finished = $null; success = $false; reason = $null
}
function Save-Record([string]$Reason) {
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
$argLine = ('"{0}" -ExecCmds="Automation RunTests {1};Quit" -unattended -nullrhi -nosplash -nopause {3} -abslog="{2}"' -f $project, $Filter, $log, ((Get-BFSoundArgs) -join ' '))
Write-Host ("Run: {0} {1}" -f $exe, $argLine)
$proc = Start-Process -FilePath $exe -ArgumentList $argLine -NoNewWindow -PassThru -RedirectStandardOutput $stdout
$null = $proc.Handle  # Windows PowerShell 5.1 loses ExitCode unless the handle is opened while the process runs.
if (-not $proc.WaitForExit($TimeoutMinutes * 60 * 1000)) {
    $rec.timedOut = $true
    Write-Warning ("No exit after {0} min. Stopping PID {1} (started by this script)." -f $TimeoutMinutes, $proc.Id)
    try { Stop-Process -Id $proc.Id -Force -ErrorAction Stop } catch { Write-Warning $_.Exception.Message }
}
$proc.WaitForExit(30000) | Out-Null
try { $rec.exitCode = $proc.ExitCode } catch { $rec.exitCode = $null }

# Read the log.
$logText = ''
if (Test-Path -LiteralPath $log) { $logText = [System.IO.File]::ReadAllText($log) }
elseif (Test-Path -LiteralPath $stdout) { $logText = [System.IO.File]::ReadAllText($stdout); $rec.log = $stdout }
$m = [regex]::Matches($logText, 'Found (\d+) automation tests? based on')
if ($m.Count -gt 0) { $rec.found = [int]$m[$m.Count - 1].Groups[1].Value }
elseif ($logText -match 'No automation tests matched') { $rec.found = 0 }
$results = [regex]::Matches($logText, 'Test Completed\. Result=\{([^}]*)\} Name=\{[^}]*\} Path=\{([^}]*)\}')
$failedTests = @()
foreach ($r in $results) {
    if ($r.Groups[1].Value -eq 'Success') { $rec.passed++ } else { $rec.failed++; $failedTests += ("{0} ({1})" -f $r.Groups[2].Value, $r.Groups[1].Value) }
}
$rec.failedTests = $failedTests

$reason = $null
if ($rec.timedOut) { $reason = "timed out after $TimeoutMinutes min" }
elseif ($null -eq $rec.found) { $reason = "no 'Found N automation tests' line in the log" }
elseif ($rec.found -eq 0) { $reason = "Found 0: the filter '$Filter' matched no test" }
elseif ($rec.failed -gt 0) { $reason = ("{0} test(s) failed" -f $rec.failed) }
elseif ($rec.passed -ne $rec.found) { $reason = ("{0} of {1} found test(s) reported a result" -f $rec.passed, $rec.found) }
elseif ($rec.exitCode -ne 0) { $reason = ("the editor exited with {0}" -f $rec.exitCode) }
$rec.success = ($null -eq $reason)
Save-Record $reason

Write-Host ("Filter '{0}': found {1}, passed {2}, failed {3}, exit code {4}. Log: {5}" -f $Filter, $rec.found, $rec.passed, $rec.failed, $rec.exitCode, $rec.log)
foreach ($f in ($failedTests | Select-Object -First 20)) { Write-Host ("  FAIL  " + $f) }
if ($rec.success) { Write-Host 'PASS'; exit 0 }
[Console]::Error.WriteLine('ERROR: ' + $reason)
exit 1
