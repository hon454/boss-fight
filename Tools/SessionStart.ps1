<#
.SYNOPSIS
  Session-start hook. Prints about five lines of workspace state for the new session.

.DESCRIPTION
  Registered in .claude/settings.json (SessionStart). Fails open: it never blocks a session and always exits 0.
  Lines:
  1. this workspace, its MCP port and branch (and whether .mcp.json matches the port);
  2. spec lines: the branch of each delegated worktree (read from git worktree list);
  3. judging-loop lines and queue items in <Shared>\Notes\board.md;
  4. inbox lines in the main workspace's docs/backlog.md;
  5. last cleanup date from board.md.
#>
$ErrorActionPreference = 'Stop'
try { [Console]::OutputEncoding = New-Object System.Text.UTF8Encoding($false) } catch { }

function Out-Line([string]$s) { [Console]::Out.WriteLine($s) }

try {
    . (Join-Path $PSScriptRoot 'lib\BossFightTools.ps1')
    $W = $script:BFWord
    $root = $env:CLAUDE_PROJECT_DIR
    if (-not $root) { $root = Join-Path $PSScriptRoot '..' }

    Out-Line '[BossFight workspace]'

    # 1. This workspace.
    $ws = $null
    try { $ws = Get-BFWorkspace -Path $root } catch { Out-Line ("workspace: {0} ({1})" -f $root, $_.Exception.Message) }
    if ($ws) {
        $role = if ($ws.IsMain) { 'main workspace' } else { 'delegated worktree' }
        $br = if ($ws.Branch) { $ws.Branch } else { 'detached HEAD (free)' }
        $mcp = Get-BFMcpPort -File (Join-Path $ws.Root '.mcp.json')
        $mcpNote = if ($null -eq $mcp) { '.mcp.json missing: Tools\Start-Editor.ps1 creates it' }
                   elseif ($mcp -ne $ws.Port -and (Test-BFMcpTracked -Root $ws.Root)) { ".mcp.json points at $mcp and is tracked at this commit: merge or switch to main before Tools\Start-Editor.ps1" }
                   elseif ($mcp -ne $ws.Port) { ".mcp.json points at $mcp, expected $($ws.Port)" }
                   else { '.mcp.json ok' }
        Out-Line ("workspace: {0} | {1} | MCP port {2} | branch {3} | {4}" -f $ws.Root, $role, $ws.Port, $br, $mcpNote)
        if ($ws.IsMain -and $ws.Branch -ne 'main') { Out-Line ("warning: the main workspace must stay on main; it is on {0}" -f $br) }

        # 2. Spec lines.
        $parts = @()
        foreach ($wt in ($ws.All | Where-Object { -not $_.IsMain })) {
            $b = if ($wt.Branch) { $wt.Branch } else { 'free' }
            $parts += ("{0}={1}" -f $wt.Name, $b)
        }
        if ($parts.Count -eq 0) { $parts = @('no delegated worktree') }
        Out-Line ("spec lines: " + ($parts -join ', '))
    }

    # 3 and 5. board.md.
    $board = Join-Path (Get-BFSharedRoot) 'Notes\board.md'
    if (Test-Path $board) {
        $section = ''
        $judging = 0; $queue = 0; $last = $null
        foreach ($line in ((Read-BFUtf8 $board) -split "`r?`n")) {
            if ($line -match '^##\s+(.+?)\s*$') { $section = $Matches[1]; continue }
            if ($line -match ('^' + [regex]::Escape($W.LastCleanup) + '\s*[:=]?\s*(\d{4}-\d{2}-\d{2})')) { $last = $Matches[1]; continue }
            $isItem = $line -match '^\s*(-|\d+\.)\s+\S'
            if (-not $isItem) { continue }
            if ($section -eq $W.Judging) { $judging++ }
            elseif ($section -eq $W.Queue) { $queue++ }
        }
        Out-Line ("board: judging loop {0} line(s), queue {1} item(s) ({2})" -f $judging, $queue, $board)
        $lastText = if ($last) { $last } else { 'not recorded' }
        Out-Line ("last cleanup session: {0}" -f $lastText)
    } else {
        Out-Line ("board: {0} not found" -f $board)
    }

    # 4. Inbox of the main workspace's backlog (main holds the shared documents).
    $mainRoot = if ($ws) { $ws.Main.Path } else { $root }
    $backlog = Join-Path $mainRoot 'docs\backlog.md'
    if (Test-Path $backlog) {
        $in = $false; $count = 0
        foreach ($line in ((Read-BFUtf8 $backlog) -split "`r?`n")) {
            if ($line -match '^##\s+(.+?)\s*$') { $in = ($Matches[1] -eq $W.Inbox); continue }
            if ($in -and $line -match '^-\s+\S') { $count++ }
        }
        Out-Line ("backlog inbox: {0} line(s) ({1})" -f $count, $backlog)
    } else {
        Out-Line ("backlog inbox: {0} not found" -f $backlog)
    }
} catch {
    Out-Line ("[BossFight workspace] hook error: {0}" -f $_.Exception.Message)
}
exit 0
