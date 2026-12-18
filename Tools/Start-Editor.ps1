<#
.SYNOPSIS
  Opens this workspace's project in Unreal Editor on the workspace's MCP port.

.DESCRIPTION
  - Picks the port from the folder name: <Main> = 8000, <Main>WorkTree<N> = 8000 + N.
  - Refuses to start while a capture lock exists (Shared\Notes\RECORDING.lock or Shared\Notes\<folder>\RECORDING.lock).
    A lock holds one line: "<session> | <workspace> | <local time> | pid <PID of the capturing editor>".
    A lock whose PID has ended, or whose PID now belongs to a process started after the lock was written, is stale:
    the script deletes it and goes on. A lock without a PID still blocks.
    After the start the script prints the lock line for the new editor, ready to write into the lock file.
  - Refuses to start when the port is taken or an editor already has this .uproject open.
  - Creates .mcp.json from .mcp.json.example when missing, or fixes its unreal-mcp port.
  - Starts UnrealEditor.exe with -ModelContextProtocolPort=N and prints the PID.
  - With -Verify (default), waits for the MCP server and checks that 'initialize' returns this project folder.

.EXAMPLE
  powershell -NoProfile -ExecutionPolicy Bypass -File Tools\Start-Editor.ps1
.EXAMPLE
  pwsh -File Tools\Start-Editor.ps1 -NoVerify -ExtraArgs '-log'
#>
[CmdletBinding()]
param(
    [string]$Workspace,
    [string]$EngineRoot,
    [string[]]$ExtraArgs = @(),
    [switch]$NoVerify,
    [int]$VerifyTimeoutSeconds = 300,
    [switch]$IgnoreRecordingLock
)

$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'lib\BossFightTools.ps1')
if (-not $Workspace) { $Workspace = Join-Path $PSScriptRoot '..' }

$ws = Get-BFWorkspace -Path $Workspace
Write-Host ("Workspace: {0}  port {1}  branch {2}" -f $ws.Root, $ws.Port, $(if ($ws.Branch) { $ws.Branch } else { '(detached)' }))

# 1. Capture lock: only one editor records PIE video at a time. Stale locks (dead PID) are removed here.
$locks = @(Get-BFRecordingLocks)
if ($locks.Count -gt 0 -and -not $IgnoreRecordingLock) {
    foreach ($l in $locks) {
        Write-Host ("Capture lock: {0} (since {1})" -f $l.FullName, $l.LastWriteTime)
        Write-Host ("  " + ((Get-Content -Raw -Path $l.FullName -ErrorAction SilentlyContinue) -replace "`r?`n", ' '))
    }
    Exit-BF "Another editor is capturing. Wait until the lock file is gone, then run again. A lock without 'pid <N>' is never removed automatically." 3
}

# 2. One editor per workspace, one workspace per port.
$mine = @(Get-BFEditorProcesses -Project $ws.Project)
if ($mine.Count -gt 0) {
    Exit-BF ("An editor already has {0} open (PID {1})." -f $ws.Project, (($mine | ForEach-Object { $_.ProcessId }) -join ', ')) 2
}
$owner = Get-BFListeningProcess -Port $ws.Port
if ($owner) {
    $name = (Get-Process -Id $owner -ErrorAction SilentlyContinue).ProcessName
    Exit-BF ("Port {0} is already in use by PID {1} ({2})." -f $ws.Port, $owner, $name) 2
}

# 3. Local MCP client config.
try { Write-Host (Set-BFMcpConfig -Root $ws.Root -Port $ws.Port) } catch { Exit-BF $_.Exception.Message 2 }

# 4. Start.
$engine = Get-BFEngineRoot -Project $ws.Project -Override $EngineRoot
$exe = Join-Path $engine 'Engine\Binaries\Win64\UnrealEditor.exe'
if (-not (Test-Path $exe)) { throw "UnrealEditor.exe not found: $exe" }
$argList = @(('"{0}"' -f $ws.Project), ("-ModelContextProtocolPort={0}" -f $ws.Port)) + $ExtraArgs
$proc = Start-Process -FilePath $exe -ArgumentList $argList -PassThru
Write-Host ("Started PID {0}: {1} {2}" -f $proc.Id, $exe, ($argList -join ' '))
Write-Host ("Capture lock line for this editor: {0}" -f (Get-BFRecordingLockLine -Session '<session>' -Workspace $ws.Root -ProcessId $proc.Id))

if ($NoVerify) { exit 0 }

# 5. First call: the MCP server must answer with this project folder.
$deadline = (Get-Date).AddSeconds($VerifyTimeoutSeconds)
while ((Get-Date) -lt $deadline) {
    if ($proc.HasExited) { Exit-BF ("Editor exited early with code {0}." -f $proc.ExitCode) 4 }
    if (Get-BFListeningProcess -Port $ws.Port) { break }
    Start-Sleep -Seconds 3
}
if (-not (Get-BFListeningProcess -Port $ws.Port)) {
    Exit-BF ("MCP port {0} did not open within {1} s. The editor is still running (PID {2})." -f $ws.Port, $VerifyTimeoutSeconds, $proc.Id) 4
}

$body = '{"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"2025-06-18","capabilities":{},"clientInfo":{"name":"bossfight-start-editor","version":"1"}}}'
$headers = @{ 'Accept' = 'application/json, text/event-stream' }
$text = $null
for ($i = 0; $i -lt 20 -and -not $text; $i++) {
    try {
        $r = Invoke-WebRequest -UseBasicParsing -Method Post -Uri ("http://127.0.0.1:{0}/mcp" -f $ws.Port) -Headers $headers -ContentType 'application/json' -Body $body -TimeoutSec 30
        $text = [string]$r.Content
    } catch { Start-Sleep -Seconds 3 }
}
if (-not $text) { Exit-BF "MCP 'initialize' did not answer." 4 }
$dir = $null
if ($text -match '"projectDirectory"\s*:\s*"([^"]+)"') { $dir = $Matches[1] }
if (-not $dir) {
    Write-Warning "The 'initialize' answer has no projectDirectory. Check the path with execute_python: unreal.Paths.project_dir()."
    Write-Host $text
    exit 0
}
$dirNorm = ConvertTo-BFPath ($dir -replace '\\\\', '\')
if ($dirNorm -ine $ws.Root) {
    Exit-BF ("MCP on port {0} reports project {1}, expected {2}. Do not use this server." -f $ws.Port, $dir, $ws.Root) 5
}
Write-Host ("MCP ready on port {0}: projectDirectory {1} (PID {2})" -f $ws.Port, $dir, $proc.Id)
exit 0
