<#
.SYNOPSIS
  Session-start hook. Prints about six lines of workspace state for the new session.

.DESCRIPTION
  Registered in .claude/settings.json (SessionStart). Fails open: it never blocks a session and always exits 0.
  Lines:
  1. this workspace, its MCP port and branch (and whether .mcp.json matches the port);
  2. spec lines: the branch of each delegated worktree (read from git worktree list);
  3. the factory queue in the main workspace's docs/queue.json (mode and items by status);
  4. items per section in docs/needs-human.md;
  5. inbox lines in docs/inbox.md.
  It shows state only, never instructions (ADR 0028).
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

    # 3-5. Planning files in the main workspace (main holds the shared documents). ADR 0027.
    $mainRoot = if ($ws) { $ws.Main.Path } else { $root }
    $docs = Join-Path $mainRoot 'docs'

    # 3. Factory queue.
    try {
        $queueFile = Join-Path $docs 'queue.json'
        if (Test-Path $queueFile) {
            $q = (Read-BFUtf8 $queueFile) | ConvertFrom-Json
            $items = @($q.items)
            $byStatus = @($items | Group-Object -Property status | ForEach-Object { "{0} {1}" -f $_.Name, $_.Count })
            $statusText = if ($byStatus.Count -gt 0) { ' (' + ($byStatus -join ', ') + ')' } else { '' }
            Out-Line ("queue: mode {0}, {1} item(s){2}" -f $q.mode, $items.Count, $statusText)
        } else {
            Out-Line ("queue: {0} not found" -f $queueFile)
        }
    } catch { Out-Line ("queue: error: {0}" -f $_.Exception.Message) }

    # 4. Needs-human: item lines per section. Empty means nothing waits on the user.
    try {
        $humanFile = Join-Path $docs 'needs-human.md'
        if (Test-Path $humanFile) {
            $section = ''; $counts = [ordered]@{}; $total = 0
            foreach ($line in ((Read-BFUtf8 $humanFile) -split "`r?`n")) {
                # Item lines start with a date: "- 2026-12-18 | ...". Other bullets (usage notes) are not items.
                if ($line -match '^##\s+(.+?)\s*$') { $section = $Matches[1]; continue }
                if ($section -and $line -match '^-\s+\d{4}-\d{2}-\d{2}\s*\|') {
                    if (-not $counts.Contains($section)) { $counts[$section] = 0 }
                    $counts[$section]++; $total++
                }
            }
            $parts = @($counts.Keys | ForEach-Object { "{0} {1}" -f $_, $counts[$_] })
            $detail = if ($parts.Count -gt 0) { ' (' + ($parts -join ', ') + ')' } else { '' }
            # The waiting playtests and decisions in worklist.md, which the manager posts here in batches.
            $wait = ''
            $workFile = Join-Path $docs 'worklist.md'
            if (Test-Path $workFile) {
                $wl = (Read-BFUtf8 $workFile) -split "`r?`n"
                $pt = @($wl | Where-Object { $_ -match '^\|\s*PT-\d+' }).Count
                $dq = @($wl | Where-Object { $_ -match '^\|\s*DQ-\d+' }).Count
                $wait = "; waiting in worklist: playtests $pt, decisions $dq"
            }
            Out-Line ("needs-human: {0} item(s){1}{2}" -f $total, $detail, $wait)
        } else {
            Out-Line ("needs-human: {0} not found" -f $humanFile)
        }
    } catch { Out-Line ("needs-human: error: {0}" -f $_.Exception.Message) }

    # 5. Inbox lines.
    try {
        $inboxFile = Join-Path $docs 'inbox.md'
        if (Test-Path $inboxFile) {
            $in = $false; $count = 0
            foreach ($line in ((Read-BFUtf8 $inboxFile) -split "`r?`n")) {
                if ($line -match '^##\s+(.+?)\s*$') { $in = ($Matches[1] -eq $W.Inbox); continue }
                if ($in -and $line -match '^-\s+\S') { $count++ }
            }
            Out-Line ("inbox: {0} line(s)" -f $count)
        } else {
            Out-Line ("inbox: {0} not found" -f $inboxFile)
        }
    } catch { Out-Line ("inbox: error: {0}" -f $_.Exception.Message) }
} catch {
    Out-Line ("[BossFight workspace] hook error: {0}" -f $_.Exception.Message)
}
exit 0
