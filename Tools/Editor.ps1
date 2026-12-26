<#
.SYNOPSIS
  Starts, stops and talks to the Unreal Editor of one workspace. Every editor call goes through this script.

.DESCRIPTION
  Commands:
    start     Opens the workspace's project on its port and waits until the editor answers with this project folder.
    stop      Asks the editor to quit and waits until the process is gone.
    status    Prints the editor PID, port and project folder, or says the editor is off.
    python    Runs Python in the editor (-Code '<source>' or -File <path.py>). Top-level await and call_tool work.
              Prints the value of the script's last expression. print() goes to the editor log, not to the result.
    call      Calls one engine tool: -Toolset <name> -Tool <name> [-Arguments '<json object>'].
    list      Lists the engine toolsets.
    describe  Describes toolsets with their tool schemas: -Toolset <name>[,<name>...].

  - start opens the editor with the speaker off, so it does not disturb the user of this PC. The game still makes its
    sound, and a recording of the output has it. -Speaker turns the speaker on. -GameSound All, BGM, SFX or None picks
    what the game makes (default All). Change them later with the console: bf.Sound.Speaker, bf.Sound.BGM, bf.Sound.SFX 0|1.
  - Port: <Main> = 8000, <Main>WorkTree<N> = 8000 + N.
  - Each call opens its own connection to http://127.0.0.1:<port>/mcp, so the editor can be stopped and started
    at any time. Each call first checks that the editor has this workspace's project open, and refuses otherwise.
  - A result longer than -MaxPrint characters goes to <workspace>\context\out\editor\<time>.txt and the path is printed.
  - Exit codes: 0 ok, 1 the call failed, 2 bad usage or a precondition failed, 3 capture lock, 4 the editor did not
    start or quit, 5 the editor on the port has another project open, 6 the editor is off.

.EXAMPLE
  powershell -NoProfile -ExecutionPolicy Bypass -File Tools\Editor.ps1 start -Workspace G:\BossFightWorkTree1
.EXAMPLE
  powershell -NoProfile -ExecutionPolicy Bypass -File Tools\Editor.ps1 start -Workspace G:\BossFightWorkTree1 -Speaker -GameSound SFX
.EXAMPLE
  powershell -NoProfile -ExecutionPolicy Bypass -File Tools\Editor.ps1 python -Workspace G:\BossFightWorkTree1 -Code "unreal.Paths.project_dir()"
.EXAMPLE
  powershell -NoProfile -ExecutionPolicy Bypass -File Tools\Editor.ps1 call -Toolset EditorToolset.AssetToolset -Tool ListFolders -Arguments '{"rootPath":"/Game/"}'
#>
[CmdletBinding()]
param(
    [Parameter(Position = 0, Mandatory = $true)]
    [ValidateSet('start', 'stop', 'status', 'python', 'call', 'list', 'describe')]
    [string]$Command,
    [string]$Workspace,
    [string]$Code,
    [string]$File,
    [string]$Toolset,
    [string]$Tool,
    [string]$Arguments,
    [int]$TimeoutSec = 900,
    [int]$MaxPrint = 20000,
    [string]$EngineRoot,
    [string[]]$ExtraArgs = @(),
    [switch]$Speaker,
    [ValidateSet('All', 'BGM', 'SFX', 'None')]
    [string]$GameSound = 'All',
    [int]$StartTimeoutSec = 300,
    [int]$StopTimeoutSec = 120,
    [switch]$IgnoreRecordingLock
)

$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'lib\BossFightTools.ps1')
if (-not $Workspace) { $Workspace = Join-Path $PSScriptRoot '..' }
$ws = Get-BFWorkspace -Path $Workspace
$url = 'http://127.0.0.1:{0}/mcp' -f $ws.Port
$python = 'editor_toolset.toolsets.python_scripting.PythonScriptingTools'

# ---- MCP over HTTP -------------------------------------------------------------------------------------------------

function Read-McpBody {
    # The server answers with JSON or with a text/event-stream whose data lines hold the JSON-RPC message.
    param($Response)
    $ms = New-Object System.IO.MemoryStream
    $Response.RawContentStream.Position = 0
    $Response.RawContentStream.CopyTo($ms)
    $text = [System.Text.Encoding]::UTF8.GetString($ms.ToArray())
    if ($text.TrimStart().StartsWith('{')) { return $text }
    $data = @()
    foreach ($line in ($text -split "`r?`n")) { if ($line.StartsWith('data:')) { $data += $line.Substring(5).Trim() } }
    $msg = $data | Where-Object { $_ -match '"(result|error)"' } | Select-Object -Last 1
    if ($msg) { return $msg }
    return $text
}

function Send-Mcp {
    param([hashtable]$Message, [string]$Session, [int]$Timeout = 30)
    $json = $Message | ConvertTo-Json -Depth 50 -Compress
    $headers = @{ 'Accept' = 'application/json, text/event-stream' }
    if ($Session) { $headers['Mcp-Session-Id'] = $Session }
    $bytes = [System.Text.Encoding]::UTF8.GetBytes($json)
    $r = Invoke-WebRequest -UseBasicParsing -Method Post -Uri $url -Headers $headers -ContentType 'application/json; charset=utf-8' -Body $bytes -TimeoutSec $Timeout
    $sid = $r.Headers['Mcp-Session-Id']
    if ($sid -is [array]) { $sid = $sid[0] }
    $body = $null
    if ($Message.ContainsKey('id')) { $body = (Read-McpBody $r) | ConvertFrom-Json }
    return [pscustomobject]@{ Session = $sid; Body = $body }
}

function Open-Editor {
    # Opens a connection and checks the project folder. Returns @{ Session; Pid; Dir }.
    if (-not (Get-BFListeningProcess -Port $ws.Port)) {
        Exit-BF ("The editor for {0} is off (nothing listens on port {1}). Start it: Tools\Editor.ps1 start -Workspace {0}" -f $ws.Root, $ws.Port) 6
    }
    $init = @{ jsonrpc = '2.0'; id = 1; method = 'initialize'; params = @{
        protocolVersion = '2025-11-25'; capabilities = @{}; clientInfo = @{ name = 'bossfight-editor-ps1'; version = '1' } } }
    try { $r = Send-Mcp -Message $init } catch { Exit-BF ("The editor on port {0} did not answer 'initialize': {1}" -f $ws.Port, $_.Exception.Message) 6 }
    $meta = $null
    try { $meta = $r.Body.result._meta.'com.epicgames.unrealengine/instance' } catch { }
    if (-not $meta -or -not $meta.projectDirectory) { Exit-BF ("The server on port {0} did not report a project folder." -f $ws.Port) 5 }
    $dir = ConvertTo-BFPath ($meta.projectDirectory -replace '/', '\')
    if ($dir -ine $ws.Root) { Exit-BF ("The editor on port {0} has {1} open, not {2}. Refusing to use it." -f $ws.Port, $meta.projectDirectory, $ws.Root) 5 }
    [void](Send-Mcp -Message @{ jsonrpc = '2.0'; method = 'notifications/initialized' } -Session $r.Session)
    return [pscustomobject]@{ Session = $r.Session; Pid = $meta.processId; Dir = $meta.projectDirectory }
}

function Invoke-McpTool {
    # Calls a top-level MCP tool (call_tool, list_toolsets, describe_toolsets) and returns its text result.
    param($Conn, [string]$Name, [hashtable]$ToolArgs, [int]$Timeout = $TimeoutSec)
    $msg = @{ jsonrpc = '2.0'; id = 2; method = 'tools/call'; params = @{ name = $Name; arguments = $ToolArgs } }
    try { $r = Send-Mcp -Message $msg -Session $Conn.Session -Timeout $Timeout }
    catch { Exit-BF ("The call did not finish: {0}" -f $_.Exception.Message) 1 }
    if ($r.Body.PSObject.Properties['error']) { Exit-BF ("MCP error {0}: {1}" -f $r.Body.error.code, $r.Body.error.message) 1 }
    $res = $r.Body.result
    $text = (@($res.content) | Where-Object { $_.type -eq 'text' } | ForEach-Object { $_.text }) -join "`n"
    if ($res.PSObject.Properties['isError'] -and $res.isError) { Exit-BF ("The tool failed: {0}" -f $text) 1 }
    return $text
}

function Write-Result {
    param([string]$Text)
    # A tool returns {"returnValue": ...}; print the value itself.
    try {
        $o = $Text | ConvertFrom-Json
        if ($o -and $o.PSObject.Properties['returnValue'] -and @($o.PSObject.Properties).Count -eq 1) {
            $v = $o.returnValue
            $Text = if ($v -is [string]) { $v } else { $v | ConvertTo-Json -Depth 50 }
        }
    } catch { }
    if ($Text.Length -le $MaxPrint) { Write-Output $Text; return }
    $dir = Join-Path $ws.Root 'context\out\editor'
    New-Item -ItemType Directory -Force -Path $dir | Out-Null
    $path = Join-Path $dir ((Get-Date -Format 'yyyyMMdd-HHmmss') + '.txt')
    [System.IO.File]::WriteAllText($path, $Text, $script:BFUtf8NoBom)
    Write-Output ("Result is {0} characters; written to {1}" -f $Text.Length, $path)
}

function Test-EditorAlive([int]$ProcessId) { return [bool](Get-Process -Id $ProcessId -ErrorAction SilentlyContinue) }

# ---- Commands ------------------------------------------------------------------------------------------------------

switch ($Command) {
    'start' {
        Write-Host ("Workspace: {0}  port {1}  branch {2}" -f $ws.Root, $ws.Port, $(if ($ws.Branch) { $ws.Branch } else { '(detached)' }))
        # Capture lock: only one editor records PIE video at a time. Stale locks (dead PID) are removed here.
        $locks = @(Get-BFRecordingLocks)
        if ($locks.Count -gt 0 -and -not $IgnoreRecordingLock) {
            foreach ($l in $locks) {
                Write-Host ("Capture lock: {0} (since {1})" -f $l.FullName, $l.LastWriteTime)
                Write-Host ("  " + ((Get-Content -Raw -Path $l.FullName -ErrorAction SilentlyContinue) -replace "`r?`n", ' '))
            }
            Exit-BF "Another editor is capturing. Wait until the lock file is gone, then run again. A lock without 'pid <N>' is never removed automatically." 3
        }
        $mine = @(Get-BFEditorProcesses -Project $ws.Project)
        if ($mine.Count -gt 0) { Exit-BF ("An editor already has {0} open (PID {1})." -f $ws.Project, (($mine | ForEach-Object { $_.ProcessId }) -join ', ')) 2 }
        $owner = Get-BFListeningProcess -Port $ws.Port
        if ($owner) { Exit-BF ("Port {0} is already in use by PID {1} ({2})." -f $ws.Port, $owner, (Get-Process -Id $owner -ErrorAction SilentlyContinue).ProcessName) 2 }

        $engine = Get-BFEngineRoot -Project $ws.Project -Override $EngineRoot
        $exe = Join-Path $engine 'Engine\Binaries\Win64\UnrealEditor.exe'
        if (-not (Test-Path $exe)) { throw "UnrealEditor.exe not found: $exe" }
        $argList = @(('"{0}"' -f $ws.Project), ("-ModelContextProtocolPort={0}" -f $ws.Port)) +
            (Get-BFSoundArgs -Speaker:$Speaker -GameSound $GameSound) + $ExtraArgs
        $proc = Start-Process -FilePath $exe -ArgumentList $argList -PassThru
        Write-Host ("Started PID {0}: {1} {2}" -f $proc.Id, $exe, ($argList -join ' '))
        Write-Host ("Capture lock line for this editor: {0}" -f (Get-BFRecordingLockLine -Session '<session>' -Workspace $ws.Root -ProcessId $proc.Id))

        # Ready means the editor answers 'initialize' with this project folder, not only that the port is open.
        $deadline = (Get-Date).AddSeconds($StartTimeoutSec)
        while ((Get-Date) -lt $deadline) {
            if ($proc.HasExited) { Exit-BF ("Editor exited early with code {0}." -f $proc.ExitCode) 4 }
            if (Get-BFListeningProcess -Port $ws.Port) {
                try { $null = Send-Mcp -Message @{ jsonrpc = '2.0'; id = 1; method = 'initialize'; params = @{ protocolVersion = '2025-11-25'; capabilities = @{}; clientInfo = @{ name = 'bossfight-editor-ps1'; version = '1' } } }; break } catch { }
            }
            Start-Sleep -Seconds 3
        }
        if ((Get-Date) -ge $deadline) { Exit-BF ("The editor did not answer on port {0} within {1} s. It is still running (PID {2})." -f $ws.Port, $StartTimeoutSec, $proc.Id) 4 }
        $c = Open-Editor
        Write-Host ("Editor ready on port {0}: project {1} (PID {2})" -f $ws.Port, $c.Dir, $c.Pid)
    }
    'stop' {
        $procs = @(Get-BFEditorProcesses -Project $ws.Project)
        if ($procs.Count -eq 0) { Write-Host ("No editor has {0} open." -f $ws.Project); break }
        $ids = @($procs | ForEach-Object { [int]$_.ProcessId })
        $asked = $false
        if (Get-BFListeningProcess -Port $ws.Port) {
            try {
                $c = Open-Editor
                $msg = @{ jsonrpc = '2.0'; id = 2; method = 'tools/call'; params = @{ name = 'call_tool'; arguments = @{
                    toolset_name = $python; tool_name = 'execute_python'
                    arguments = @{ script = @{ content = 'unreal.SystemLibrary.quit_editor()'; language = 'Python' } } } } }
                try { $null = Send-Mcp -Message $msg -Session $c.Session -Timeout 15 } catch { }  # the editor quits before it answers
                $asked = $true
            } catch { }
        }
        if (-not $asked) {
            # No MCP answer: send a normal close request (no /F), like closing the window.
            foreach ($id in $ids) { & taskkill.exe /PID $id | Out-Null }
        }
        $deadline = (Get-Date).AddSeconds($StopTimeoutSec)
        while ((Get-Date) -lt $deadline -and @($ids | Where-Object { Test-EditorAlive $_ }).Count -gt 0) { Start-Sleep -Seconds 2 }
        $left = @($ids | Where-Object { Test-EditorAlive $_ })
        if ($left.Count -gt 0) { Exit-BF ("The editor (PID {0}) is still running after {1} s. It may be showing a save dialog; ask the user." -f ($left -join ', '), $StopTimeoutSec) 4 }
        Write-Host ("Editor stopped (PID {0})." -f ($ids -join ', '))
    }
    'status' {
        if (-not (Get-BFListeningProcess -Port $ws.Port)) {
            $procs = @(Get-BFEditorProcesses -Project $ws.Project)
            if ($procs.Count -gt 0) { Write-Output ("Editor PID {0} has the project open but port {1} is not listening yet." -f (($procs | ForEach-Object { $_.ProcessId }) -join ', '), $ws.Port); exit 6 }
            Write-Output ("Editor off: {0} (port {1})" -f $ws.Root, $ws.Port); exit 6
        }
        $c = Open-Editor
        Write-Output ("Editor on: port {0}, project {1}, PID {2}" -f $ws.Port, $c.Dir, $c.Pid)
    }
    'python' {
        if ($File) { $Code = [System.IO.File]::ReadAllText((Resolve-Path $File), [System.Text.Encoding]::UTF8) }
        if (-not $Code) { Exit-BF "python needs -Code '<source>' or -File <path.py>." 2 }
        $c = Open-Editor
        $t = Invoke-McpTool -Conn $c -Name 'call_tool' -ToolArgs @{ toolset_name = $python; tool_name = 'execute_python'
            arguments = @{ script = @{ content = $Code; language = 'Python' } } }
        Write-Result $t
    }
    'call' {
        if (-not $Toolset -or -not $Tool) { Exit-BF "call needs -Toolset and -Tool." 2 }
        $a = @{}
        if ($Arguments) {
            try { $o = $Arguments | ConvertFrom-Json } catch { Exit-BF ("-Arguments is not valid JSON: {0}" -f $_.Exception.Message) 2 }
            foreach ($p in $o.PSObject.Properties) { $a[$p.Name] = $p.Value }
        }
        $c = Open-Editor
        Write-Result (Invoke-McpTool -Conn $c -Name 'call_tool' -ToolArgs @{ toolset_name = $Toolset; tool_name = $Tool; arguments = $a })
    }
    'list' {
        $c = Open-Editor
        Write-Result (Invoke-McpTool -Conn $c -Name 'list_toolsets' -ToolArgs @{})
    }
    'describe' {
        if (-not $Toolset) { Exit-BF "describe needs -Toolset <name>[,<name>...]." 2 }
        $c = Open-Editor
        Write-Result (Invoke-McpTool -Conn $c -Name 'describe_toolsets' -ToolArgs @{ toolset_names = @($Toolset -split ','); include_schemas = $true })
    }
}
exit 0
