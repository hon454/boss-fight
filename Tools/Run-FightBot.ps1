<#
.SYNOPSIS
  Lets the fight bot (Source/BossFightTuning/BFFightBotSubsystem.h) fight the boss in a packaged Development game.

.DESCRIPTION
  The bot fights by itself, writes one JSON record and ends the game. One fight in the middle is without invulnerability,
  so that the bot dies and retries. The script checks how the game ended and the record, and prints one line per fight.
  The game gets its own user folder, so the settings and saves of the user stay as they are, and it plays no sound.
  It holds the capture lock (G:\BossFightShared\Notes\RECORDING.lock) while the game runs.

  Exit codes
    0   All fights are done and recorded at the wanted settings.
    1   The game crashed, ended early or left no complete record.
    2   The run did not start: no package, no commit, -VSync without -Window, or another capture holds or takes the lock.
    3   The bot got stuck. The record says where ("stall").
    4   The bot never lost, so the death and the retry were not seen.
    5   The fights are done, but not at the wanted resolution, quality, frame rate limit or vertical sync.

.PARAMETER Package
  The folder with BossFight.exe. Default: Saved\Packages\Win64-Development of this workspace.
.PARAMETER Commit
  The commit of the package. Default: the first line of BUILD.txt in the package.
.PARAMETER Fights
  How many fights. With 1 the bot does not have to lose.
.PARAMETER Out
  The folder of the record, the log and the game's user folder. Default: context\out\fight-bot\<time>.
.PARAMETER Window
  Shows the game in a window. Without it the game renders off screen.
.PARAMETER VSync
  Keeps the vertical sync of the game on, to watch the fight or to compare. Without it the bot measures with the sync off.
  Needs -Window: the sync was only measured with a window.
.PARAMETER Csv
  Also writes the engine's CSV of each fight.
.PARAMETER GameArgs
  More arguments for the game, for example -BFBotSeed=2, or -BFBotHoldAttacks to see the stall.

.EXAMPLE
  powershell -NoProfile -ExecutionPolicy Bypass -File Tools\Run-FightBot.ps1
.EXAMPLE
  powershell -NoProfile -ExecutionPolicy Bypass -File Tools\Run-FightBot.ps1 -Fights 1 -Window -Csv
.EXAMPLE
  powershell -NoProfile -ExecutionPolicy Bypass -File Tools\Run-FightBot.ps1 -Fights 1 -GameArgs:-BFBotHoldAttacks
  # The colon keeps PowerShell from reading the value as a parameter.
#>
[CmdletBinding()]
param(
    [string]$Package,
    [string]$Commit,
    [ValidateRange(1, 100)][int]$Fights = 5,
    [string]$Out,
    [switch]$Window,
    [switch]$VSync,
    [switch]$Csv,
    [string[]]$GameArgs = @()
)

$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'lib\BossFightTools.ps1')

if ($VSync -and -not $Window) { Exit-BF '-VSync needs -Window.' 2 }

$ws = Get-BFWorkspace -Path (Join-Path $PSScriptRoot '..')
if (-not $Package) { $Package = Join-Path $ws.Root 'Saved\Packages\Win64-Development' }
$Package = ConvertTo-BFPath $Package
# BossFight.exe at the top only starts this one, and its PID and exit code are not the game's.
$exe = Join-Path $Package 'BossFight\Binaries\Win64\BossFight.exe'
if (-not (Test-Path $exe)) { Exit-BF "No packaged game: $exe" 2 }
if (-not $Commit) {
    $buildFile = Join-Path $Package 'BUILD.txt'
    if (-not (Test-Path $buildFile)) { Exit-BF "No BUILD.txt in $Package. Give the commit of the package with -Commit." 2 }
    $Commit = "$(Get-Content $buildFile -TotalCount 1)".Trim()
    if (-not $Commit) { Exit-BF "$buildFile is empty. Write the commit of the package on its first line, or give it with -Commit." 2 }
}
if (-not $Out) { $Out = Join-Path $ws.Root ('context\out\fight-bot\{0:yyyy-MM-dd-HHmmss}' -f (Get-Date)) }
$Out = ConvertTo-BFPath $Out
$null = New-Item -ItemType Directory -Force $Out
$recordFile = Join-Path $Out 'record.json'
$log = Join-Path $Out 'game.log'
if (Test-Path $recordFile) { Remove-Item $recordFile }

$others = @(Get-Process -Name 'UnrealEditor', 'UnrealEditor-Cmd', 'BossFight', 'BossFight-Win64-*' -ErrorAction SilentlyContinue)
$note = 'other-unreal-processes={0}' -f $others.Count

$argList = @('/Game/_BossFight/Maps/Arena', '-windowed', '-ResX=2560', '-ResY=1440', '-ForceRes', '-unattended', '-nosplash', '-BFSpeaker=0',
    ('-userdir="{0}"' -f (Join-Path $Out 'user')), ('-abslog="{0}"' -f $log), "-BFFightBot=$Fights", ('-BFBotRecord="{0}"' -f $recordFile),
    ('-BFBotCommit="{0}"' -f $Commit), "-BFBotNote=$note")
if (-not $Window) { $argList += '-RenderOffscreen' }
if (-not $VSync) { $argList += '-novsync' }
if ($Csv) { $argList += '-BFBotCsv' }
$argList += $GameArgs

$locks = @(Get-BFRecordingLocks)
if ($locks.Count -gt 0) { Exit-BF ('Another capture is running: {0}' -f "$(Get-Content -Raw $locks[0].FullName)".Trim()) 2 }
$lock = Join-Path (Get-BFSharedRoot) 'Notes\RECORDING.lock'

# CreateNew fails when the file is there, so a lock that someone took since the check above stays theirs.
try { $stream = [System.IO.File]::Open($lock, 'CreateNew', 'Write', 'Read') } catch { Exit-BF ('The capture lock was not taken: {0}' -f $_.Exception.GetBaseException().Message) 2 }
$game = $null
$ended = $false
# False while this script writes the lock. A write that fails can leave the file empty, and it is still this script's.
$written = $false
try {
    # The game has no PID yet, so the lock names this script until it does.
    try {
        $line = $script:BFUtf8NoBom.GetBytes((Get-BFRecordingLockLine -Session 'fight bot' -Workspace $ws.Root -ProcessId $PID))
        $stream.Write($line, 0, $line.Length)
    } finally { $stream.Dispose() }
    $written = $true
    Write-Host "Game: $exe"
    Write-Host "Out: $Out"
    $start = Get-Date
    $game = Start-Process $exe -ArgumentList $argList -PassThru
    # Without the handle, Windows PowerShell 5.1 loses the exit code.
    $null = $game.Handle
    $line = Get-BFRecordingLockLine -Session 'fight bot' -Workspace $ws.Root -ProcessId $game.Id
    $written = $false
    [System.IO.File]::WriteAllText($lock, $line, $script:BFUtf8NoBom)
    $written = $true
    # The bot ends a fight after 15 minutes at the latest.
    $ended = $game.WaitForExit((5 + 17 * $Fights) * 60 * 1000)
} finally {
    if ($game -and -not $game.HasExited) { Stop-Process -Id $game.Id -Force -ErrorAction SilentlyContinue }
    $mine = if ($game) { "$PID|$($game.Id)" } else { "$PID" }
    if ((Test-Path $lock) -and (-not $written -or (Get-Content -Raw $lock) -match ('pid ({0})\s*$' -f $mine))) { Remove-Item $lock }
}
$code = if ($ended) { $game.ExitCode } else { $null }
Write-Host ('Game exit code {0} after {1:N0} s' -f $(if ($ended) { $code } else { '(killed: timeout)' }), ((Get-Date) - $start).TotalSeconds)

if (Test-Path $log) {
    Select-String -Path $log -Pattern 'Fatal error|Ensure condition failed|Assertion failed|Unhandled Exception|Critical error' | Select-Object -First 10 | ForEach-Object { Write-Host ('LOG: ' + $_.Line) }
}
if (-not (Test-Path $recordFile)) { Exit-BF "The game ended without a record. Log: $log" 1 }
$record = [System.IO.File]::ReadAllText($recordFile, $script:BFUtf8NoBom) | ConvertFrom-Json
$index = 0
foreach ($f in $record.fights) {
    $index++
    $attacks = 0
    foreach ($a in $f.attacks.PSObject.Properties) { $attacks += $a.Value }
    Write-Host ('fight {0}: {1} mortal={2} seconds={3} attacks={4} hitches={5} 1%low={6} average={7}' -f $index, $f.result, $f.mortal, $f.seconds, $attacks, $f.hitchCount, $f.onePercentLowFps, $f.averageFps)
}
Write-Host "Record: $recordFile"

if ($record.result -eq 'stuck' -and $code -eq 2) { Exit-BF ('The bot got stuck: {0}' -f ($record.stall | ConvertTo-Json -Compress)) 3 }
if ($record.result -eq 'neverLost' -and $code -eq 4) { Exit-BF 'The bot never lost.' 4 }
if ($code -ne 0 -or $record.result -ne 'finished' -or $index -ne $Fights) {
    Exit-BF ("The game did not finish its fights: result={0} fights={1}/{2}. Log: {3}" -f $record.result, $index, $Fights, $log) 1
}
if ($record.unusedAttacks.Count -gt 0) { Write-Host ('Attacks that the boss never did: {0}' -f ($record.unusedAttacks -join ', ')) }
$s = $record.settings
$wantedVSync = if ($VSync) { '1' } else { '0' }
if ($s.resolution -ne '2560x1440' -or $s.qualityLevel -ne '3' -or $s.frameRateLimit -ne '60' -or $s.'r.VSync' -ne $wantedVSync) {
    Exit-BF ('Wrong settings: resolution={0} quality={1} limit={2} vsync={3}' -f $s.resolution, $s.qualityLevel, $s.frameRateLimit, $s.'r.VSync') 5
}
Write-Host 'OK'
exit 0
