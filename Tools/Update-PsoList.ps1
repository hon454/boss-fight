<#
.SYNOPSIS
  Keeps the list of pipelines (PSOs) that a packaged game builds at its start instead of in the fight (Q-175).

.DESCRIPTION
  The engine builds most pipelines ahead by itself (r.PSOPrecache). It misses those of its own passes, for example distortion and the
  light of the fire. Others it builds too late, behind thousands that no fight uses.
  The list names every pipeline of a fight, and the engine builds those first. The cook turns it into Content/PipelineCaches/Windows/BossFight_PCD3D_SM6.stable.upipelinecache
  inside the pak, and the engine reads that file at the start of the game, in Development and in Shipping.

  The list holds the names of assets, so it stays in the shared folder (PsoList\, BOSSFIGHT_SHARED) and not in the public repository.
  -Place puts it where the cook looks for it: Build\Windows\PipelineCaches, which git ignores.

  -Record  Lets the fight bot fight in a package, writes down every pipeline it used, makes the list and places it. The old list goes to
           PsoList\Old. The package must come from the last cook of this workspace: the names of the shaders are in Saved\Cooked. The bot
           ignores the list that the package holds, and the engine does not build ahead: a pipeline that is still being built when it is
           first drawn would not be written down. It holds the capture lock.
  -Place   Copies the list from the shared folder into this workspace. Run it before every packaging.
  -Check   Says whether a package holds the list. Run it after packaging: a package without it works, but the first launch hitches.

  When to record again: after a change of a material, an effect, a renderer setting or the engine. An old list does no harm. What it no
  longer matches is left out, and those pipelines are built when they are first drawn.

  Exit codes
    0   Done. For -Check: the package holds the list.
    1   The recording or the making of the list failed, and the old list stays. For -Check: the package does not hold the list.
    2   Wrong arguments, a file that the step needs is missing, or another capture holds the lock.

.PARAMETER Package
  The folder with BossFight.exe. Default: Saved\Packages\Win64-Development of this workspace.
.PARAMETER Fights
  How many fights the bot records.
.PARAMETER Recording
  Recordings (.rec.upipelinecache) of other launches with -logpso, to add to the list. With -Fights 0 only these count.

.EXAMPLE
  powershell -NoProfile -ExecutionPolicy Bypass -File Tools\Update-PsoList.ps1 -Place
.EXAMPLE
  powershell -NoProfile -ExecutionPolicy Bypass -File Tools\Update-PsoList.ps1 -Record -Package Saved\Packages\Win64-Development
#>
[CmdletBinding()]
param(
    [switch]$Record,
    [switch]$Place,
    [switch]$Check,
    [string]$Package,
    [ValidateRange(0, 100)][int]$Fights = 5,
    [string[]]$Recording = @()
)

$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'lib\BossFightTools.ps1')

if (@($Record, $Place, $Check | Where-Object { $_ }).Count -ne 1) { Exit-BF 'Give one of -Record, -Place and -Check.' 2 }

$ws = (Get-BFWorkspace -Path (Join-Path $PSScriptRoot '..')).Root
$project = Join-Path $ws 'BossFight.uproject'
$engine = Get-BFEngineRoot -Project $project
$name = 'BossFight_PCD3D_SM6'
$listFolder = Join-Path (Get-BFSharedRoot) 'PsoList'
$list = Join-Path $listFolder "$name.spc"
$note = Join-Path $listFolder "$name.txt"
$placedFolder = Join-Path $ws 'Build\Windows\PipelineCaches'
if (-not $Package) { $Package = Join-Path $ws 'Saved\Packages\Win64-Development' }
$Package = ConvertTo-BFPath $Package

function Copy-List {
    $null = New-Item -ItemType Directory -Force $placedFolder
    Copy-Item -LiteralPath $list -Destination $placedFolder -Force
    Write-Host "Placed: $placedFolder\$name.spc"
    if (Test-Path -LiteralPath $note) { Write-Host (Read-BFUtf8 $note).Trim() }
}

if ($Place) {
    if (-not (Test-Path -LiteralPath $list)) { Exit-BF "No list: $list. Packaging works without it. Make it with -Record." 2 }
    Copy-List
    exit 0
}

if ($Check) {
    $pak = Join-Path $Package 'BossFight\Content\Paks\BossFight-Windows.pak'
    if (-not (Test-Path -LiteralPath $pak)) { Exit-BF "No package: $pak" 2 }
    $found = @(& (Join-Path $engine 'Engine\Binaries\Win64\UnrealPak.exe') $pak -List | Where-Object { $_ -match "PipelineCaches/Windows/$name\.stable\.upipelinecache" })
    if ($found.Count -eq 0) { Exit-BF 'The package does NOT hold the list. The first launch will hitch. Run -Place and package again.' 1 }
    Write-Host ('The package holds the list: {0}' -f ($found[0] -replace '^.*Display: ', ''))
    exit 0
}

$shader = Join-Path $ws 'Saved\Cooked\Windows\BossFight\Metadata\PipelineCaches'
$keys = @(Get-ChildItem -Path $shader -Filter '*PCD3D_SM6*.shk' -ErrorAction SilentlyContinue)
if ($keys.Count -eq 0) { Exit-BF "No shader names (.shk) in $shader. Package this workspace first." 2 }
$files = @()
foreach ($r in $Recording) { if (-not (Test-Path -LiteralPath $r)) { Exit-BF "No recording: $r" 2 }; $files += ConvertTo-BFPath $r }
$out = Join-Path $ws ('context\out\pso-list\{0:yyyy-MM-dd-HHmmss}' -f (Get-Date))
$null = New-Item -ItemType Directory -Force $out
if ($Fights -gt 0) {
    & (Join-Path $PSScriptRoot 'Run-FightBot.ps1') -Package $Package -Fights $Fights -Out $out -Window -GameArgs '-logpso', '-nostablepipelinecache', '-dpcvars=r.PSOPrecaching=0'
    # The game writes the recording when it ends by itself, and the bot ends it by force after everything but 0. What is there then is at
    # most a part, saved when the window lost the focus, so the old list stays.
    $bot = $LASTEXITCODE
    switch ($bot) {
        0 { }
        1 { Exit-BF 'The game crashed, ended early or left no complete record (fight bot exit code 1). The old list stays.' 1 }
        2 { Exit-BF 'The fight bot did not start: no package, no BUILD.txt, or another capture holds the lock (exit code 2). The old list stays.' 2 }
        3 { Exit-BF 'The bot got stuck, so fights are missing (exit code 3). The old list stays.' 1 }
        4 { Exit-BF 'The bot never lost, so the game was ended by force and left no complete recording (exit code 4). Run it again. The old list stays.' 1 }
        5 { Exit-BF 'The fights ran at another resolution, quality, frame rate limit or vertical sync (exit code 5). The old list stays.' 1 }
        default { Exit-BF "The fight bot failed with the unknown exit code $bot. The old list stays." 1 }
    }
    $new = @(Get-ChildItem -Path (Join-Path $out 'user') -Filter '*.rec.upipelinecache' -Recurse -ErrorAction SilentlyContinue)
    if ($new.Count -eq 0) { Exit-BF "The game wrote no recording under $out\user. It writes it when it ends by itself." 1 }
    $files += $new.FullName
}
if ($files.Count -eq 0) { Exit-BF 'Nothing to make a list of: give -Recording or more than 0 -Fights.' 2 }

$made = Join-Path $out "$name.spc"
$log = Join-Path $out 'expand.log'
& (Join-Path $engine 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe') $project -run=ShaderPipelineCacheTools expand @files @($keys.FullName) $made -unattended -nullrhi -nosplash "-abslog=$log" | Out-Null
if (-not (Test-Path -LiteralPath $made)) { Exit-BF "The list was not made. Log: $log" 1 }
Select-String -LiteralPath $log -Pattern 'LogShaderPipelineCacheTools: ' | ForEach-Object { Write-Host ($_.Line -replace '^.*LogShaderPipelineCacheTools: ', '') }

if (Test-Path -LiteralPath $list) {
    $old = Join-Path $listFolder ('Old\{0:yyyy-MM-dd-HHmmss}' -f (Get-Date))
    $null = New-Item -ItemType Directory -Force $old
    Move-Item -LiteralPath $list -Destination $old
    if (Test-Path -LiteralPath $note) { Move-Item -LiteralPath $note -Destination $old }
}
$null = New-Item -ItemType Directory -Force $listFolder
Copy-Item -LiteralPath $made -Destination $list
$build = Join-Path $Package 'BUILD.txt'
$of = if (Test-Path -LiteralPath $build) { "$(Get-Content -LiteralPath $build -TotalCount 1)".Trim() } else { 'unknown' }
[System.IO.File]::WriteAllText($note, ("Recorded {0} from package {1}, {2} recording(s).`r`n" -f (Get-Date -Format 'yyyy-MM-dd HH:mm'), $of, $files.Count), $script:BFUtf8NoBom)
Copy-List
exit 0
