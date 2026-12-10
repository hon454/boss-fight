<#
.SYNOPSIS
  Builds this workspace's editor target with the project defaults.

.DESCRIPTION
  Always passes -WaitMutex -NoHotReloadFromIDE (user decision, 2026-12-10):
  - -WaitMutex: the engine has one UnrealBuildTool, so builds from several workspaces run one after another.
  - -NoHotReloadFromIDE: another workspace's editor with Live Coding on would otherwise block the build.
  An editor open on this same workspace locks its DLLs. The script refuses then, unless -Force.

.EXAMPLE
  powershell -NoProfile -ExecutionPolicy Bypass -File Tools\Build-Editor.ps1
.EXAMPLE
  pwsh -File Tools\Build-Editor.ps1 -Target BossFight -Configuration Development
#>
[CmdletBinding()]
param(
    [string]$Workspace,
    [string]$Target = 'BossFightEditor',
    [string]$Platform = 'Win64',
    [string]$Configuration = 'Development',
    [string]$EngineRoot,
    [string[]]$ExtraArgs = @(),
    [switch]$Force
)

$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'lib\BossFightTools.ps1')
if (-not $Workspace) { $Workspace = Join-Path $PSScriptRoot '..' }

$ws = Get-BFWorkspace -Path $Workspace
$open = @(Get-BFEditorProcesses -Project $ws.Project)
if ($open.Count -gt 0 -and $Target -like '*Editor' -and -not $Force) {
    Exit-BF ("An editor has this workspace open (PID {0}). Close it or use Live Coding, then build. -Force skips this check." -f (($open | ForEach-Object { $_.ProcessId }) -join ', ')) 2
}

$engine = Get-BFEngineRoot -Project $ws.Project -Override $EngineRoot
$bat = Join-Path $engine 'Engine\Build\BatchFiles\Build.bat'
if (-not (Test-Path $bat)) { throw "Build.bat not found: $bat" }

$argList = @($Target, $Platform, $Configuration, ("-Project={0}" -f $ws.Project), '-WaitMutex', '-NoHotReloadFromIDE') + $ExtraArgs
Write-Host ("Build: {0} {1}" -f $bat, ($argList -join ' '))
$start = Get-Date
& $bat @argList
$code = $LASTEXITCODE
Write-Host ("Build exit code {0} after {1:N0} s" -f $code, ((Get-Date) - $start).TotalSeconds)
exit $code
