<#
.SYNOPSIS
  Runs the fight bot in a packaged Development game under the engine's test framework, Gauntlet (RunUAT RunUnreal).

.DESCRIPTION
  Gauntlet starts the game, ends it when it takes too long, reads its log and gives the result. The test is C# in
  Build\Scripts (BossFight.FightBotTest); the first run compiles it. The test fails when the game crashes, when the bot
  gets stuck and when a fight is slower than the limits.
  The game gets its own user folder, so the settings and saves of the user stay as they are, and it plays no sound.
  It holds the capture lock (G:\BossFightShared\Notes\RECORDING.lock) while the test runs.

  In the output folder
    result.txt                              The result and its reason, in one line.
    GauntletLog-*.txt                       The report of Gauntlet.
    FightBot\Client\FightBot\record.json    The record of the bot.
    FightBot\Client\ClientOutput.log        The log of the game.

  Exit codes
    0   The test passed.
    2   The run did not start: no package, a used output folder, or another capture holds the lock.
    Any other code comes from RunUAT. 152 is a failed test.

.PARAMETER Package
  The folder with BossFight.exe and BUILD.txt. Default: Saved\Packages\Win64-Development of this workspace.
.PARAMETER Fights
  How many fights. With 1 the bot does not have to lose.
.PARAMETER MinAverageFps
  A fight with a lower average fails the test.
.PARAMETER MaxFrameMs
  A longer frame fails the test. The bot lists only frames over 33.3 ms, so a lower limit is refused.
.PARAMETER Out
  A new or empty folder for the results. Default: context\out\gauntlet\<time>.
.PARAMETER Window
  Shows the game in a window. Without it the game renders off screen.
.PARAMETER GameArgs
  More arguments for the game, for example -BFBotSeed=2, or -BFBotHoldAttacks to see the stall.
.PARAMETER ExecCmds
  Console commands for the first frame, for example "debug crash" to see the crash.
.PARAMETER EngineRoot
  The engine folder. Default: the engine of BossFight.uproject.

.EXAMPLE
  powershell -NoProfile -ExecutionPolicy Bypass -File Tools\Run-Gauntlet.ps1 -Fights 2
.EXAMPLE
  powershell -NoProfile -ExecutionPolicy Bypass -File Tools\Run-Gauntlet.ps1 -Fights 1 -GameArgs:-BFBotHoldAttacks
  # The colon keeps PowerShell from reading the value as a parameter.
#>
[CmdletBinding()]
param(
    [string]$Package,
    [ValidateRange(1, 100)][int]$Fights = 5,
    [double]$MinAverageFps = 58,
    [ValidateRange(33.3, 100000)][double]$MaxFrameMs = 50,
    [string]$Out,
    [switch]$Window,
    [string[]]$GameArgs = @(),
    [string]$ExecCmds,
    [string]$EngineRoot
)

$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'lib\BossFightTools.ps1')

$ws = Get-BFWorkspace -Path (Join-Path $PSScriptRoot '..')
if (-not $Package) { $Package = Join-Path $ws.Root 'Saved\Packages\Win64-Development' }
$Package = ConvertTo-BFPath $Package
if (-not (Test-Path (Join-Path $Package 'BossFight\Binaries\Win64\BossFight.exe'))) { Exit-BF "No packaged game in $Package" 2 }
if (-not (Test-Path (Join-Path $Package 'BUILD.txt'))) { Exit-BF "No BUILD.txt in $Package. Write the commit of the package on its first line." 2 }
if (-not $Out) { $Out = Join-Path $ws.Root ('context\out\gauntlet\{0:yyyy-MM-dd-HHmmss}' -f (Get-Date)) }
$Out = ConvertTo-BFPath $Out
if ((Test-Path $Out) -and (Get-ChildItem -Force $Out | Select-Object -First 1)) { Exit-BF "$Out is not empty." 2 }
$uat = Join-Path (Get-BFEngineRoot -Project $ws.Project -Override $EngineRoot) 'Engine\Build\BatchFiles\RunUAT.bat'
if (-not (Test-Path $uat)) { Exit-BF "No RunUAT.bat: $uat" 2 }

$argList = @('RunUnreal', "-ScriptsForProject=`"$($ws.Project)`"", "-project=`"$($ws.Project)`"", '-platform=Win64', '-configuration=Development',
    "-build=`"$Package`"", '-test=BossFight.FightBotTest', "-Fights=$Fights", "-MinAverageFps=$MinAverageFps", "-MaxFrameMs=$MaxFrameMs",
    "-logdir=`"$Out`"", '-log', "-tempdir=`"$Out\temp`"", '-Clean', '-ArtifactName=FightBot')
if ($Window) { $argList += '-Window' }
if ($GameArgs) { $argList += "-args=`"$($GameArgs -join ' ')`"" }
if ($ExecCmds) { $argList += "-ExecCmds=`"$ExecCmds`"" }

$locks = @(Get-BFRecordingLocks)
if ($locks.Count -gt 0) { Exit-BF ('Another capture is running: {0}' -f "$(Get-Content -Raw $locks[0].FullName)".Trim()) 2 }
$lock = Join-Path (Get-BFSharedRoot) 'Notes\RECORDING.lock'
$null = New-Item -ItemType Directory -Force $Out

# cmd /s takes away the outer quotes and leaves the ones inside.
$run = Start-Process cmd.exe -ArgumentList ('/d /s /c ""{0}" {1}"' -f $uat, ($argList -join ' ')) -NoNewWindow -PassThru
# Without the handle, Windows PowerShell 5.1 loses the exit code.
$null = $run.Handle
try {
    [System.IO.File]::WriteAllText($lock, (Get-BFRecordingLockLine -Session 'gauntlet' -Workspace $ws.Root -ProcessId $run.Id), $script:BFUtf8NoBom)
    $run.WaitForExit()
} finally {
    # The game is a child of RunUAT, so the whole tree has to end.
    if (-not $run.HasExited) { $null = & taskkill.exe /T /F /PID $run.Id }
    if ((Test-Path $lock) -and (Get-Content -Raw $lock) -match ('pid {0}\s*$' -f $run.Id)) { Remove-Item $lock }
}

$resultFile = Join-Path $Out 'result.txt'
Write-Host "Out: $Out"
if (Test-Path $resultFile) { Write-Host (Read-BFUtf8 $resultFile) } else { Write-Host 'The test did not get to a result. See the output of RunUAT above.' }
Write-Host "RunUAT exit code $($run.ExitCode)"
exit $run.ExitCode
