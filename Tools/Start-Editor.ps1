<#
.SYNOPSIS
  Kept only while item Q-004 runs on the old worker definitions. Use Tools\Editor.ps1 start.
  Delete this file when Q-004 closes (docs/inbox.md).
#>
[CmdletBinding()]
param([string]$Workspace, [string]$EngineRoot, [string[]]$ExtraArgs = @(), [switch]$NoVerify, [int]$VerifyTimeoutSeconds = 300, [switch]$IgnoreRecordingLock)
$a = @{}
if ($Workspace) { $a.Workspace = $Workspace }
if ($EngineRoot) { $a.EngineRoot = $EngineRoot }
if ($ExtraArgs) { $a.ExtraArgs = $ExtraArgs }
$a.StartTimeoutSec = $VerifyTimeoutSeconds
if ($IgnoreRecordingLock) { $a.IgnoreRecordingLock = $true }
& (Join-Path $PSScriptRoot 'Editor.ps1') start @a
exit $LASTEXITCODE
