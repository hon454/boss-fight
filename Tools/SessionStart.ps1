<#
.SYNOPSIS
  Session-start hook. Prints about seven lines of workspace state for the new session.

.DESCRIPTION
  Registered in .claude/settings.json (SessionStart). Fails open: it never blocks a session and always exits 0.
  Lines:
  1. this workspace, its editor port and branch, and whether its editor is on;
  2. work worktrees: the branch of each work worktree (item/Q-NNN or free, read from git worktree list);
  3. the factory queue in the main workspace's docs/queue.json (mode, items by status, items in progress and where,
     and how many problems Tools\Check-Planning.ps1 would report for the queue);
  4. items per section in docs/needs-human.md, and the open decisions (DQ rows not deferred) in docs/worklist.md;
  5. questions in docs/play-check.md, the full scenes and the waiting items they hold back;
  6. inbox lines in docs/inbox.md.
  When Content is a submodule and its state or the repository settings are off, or a merge left its record, one warning
  line follows line 2. It says what is off (a merge that runs, stopped halfway, landed only its Content pointer, or was undone
  while its branch is still there; a lock that a dead process left) and names
  Tools\Check-Content.ps1, which says what to do.
  When the Git hooks of the public guard (Tools\Check-PublicGuard.ps1) are not set, or the main repository or a Content clone
  does not have the noreply address, one more warning line follows.
  It reads the files through Tools\lib\BossFightPlanning.ps1, the parser Check-Planning.ps1 uses.
  It shows state only, never instructions (ADR 0028).
#>
$ErrorActionPreference = 'Stop'
try { [Console]::OutputEncoding = New-Object System.Text.UTF8Encoding($false) } catch { }

function Out-Line([string]$s) { [Console]::Out.WriteLine($s) }

try {
    . (Join-Path $PSScriptRoot 'lib\BossFightPlanning.ps1')
    . (Join-Path $PSScriptRoot 'lib\BossFightGuard.ps1')
    $root = $env:CLAUDE_PROJECT_DIR
    if (-not $root) { $root = Join-Path $PSScriptRoot '..' }

    Out-Line '[BossFight workspace]'

    # 1. This workspace.
    $ws = $null
    try { $ws = Get-BFWorkspace -Path $root } catch { Out-Line ("workspace: {0} ({1})" -f $root, $_.Exception.Message) }
    if ($ws) {
        $role = if ($ws.IsMain) { 'main workspace' } else { 'work worktree' }
        $br = if ($ws.Branch) { $ws.Branch } else { 'detached HEAD (free)' }
        $edNote = if (Get-BFListeningProcess -Port $ws.Port) { 'editor on' } else { 'editor off' }
        Out-Line ("workspace: {0} | {1} | editor port {2} ({3}) | branch {4}" -f $ws.Root, $role, $ws.Port, $edNote, $br)
        if ($ws.IsMain -and $ws.Branch -ne 'main') { Out-Line ("warning: the main workspace must stay on main; it is on {0}" -f $br) }

        # 2. Work worktrees.
        $parts = @()
        foreach ($wt in ($ws.All | Where-Object { -not $_.IsMain })) {
            $b = if ($wt.Branch) { $wt.Branch } else { 'free' }
            $parts += ("{0}={1}" -f $wt.Name, $b)
        }
        if ($parts.Count -eq 0) { $parts = @('no work worktree') }
        Out-Line ("work worktrees: " + ($parts -join ', '))

        # Content as a submodule: one warning line when its state or the repository settings are off.
        try {
            $contentState = Get-BFContentState -Workspace $ws.Root
            $off = @(Get-BFContentWorkspaceProblems -Info $ws -State $contentState)
            if ($contentState.IsSubmodule) {
                $record = Get-BFMergeRecord -MainWorkspace $ws.Main.Path
                $lock = Get-BFMergeLock -MainWorkspace $ws.Main.Path
                if ($lock -and $lock.Running) { if ($record -or $off.Count -gt 0) { $off += $lock.Text } }
                else {
                    if ($record -and $record.Live) { $off += (Get-BFMergeRecordText $record) }
                    if ($lock) { $off += $lock.Text }
                }
            }
            if ($off.Count -gt 0) { Out-Line ("warning: Content: {0} (Tools\Check-Content.ps1)" -f ($off -join '; ')) }
        } catch { Out-Line ("warning: Content: error: {0}" -f ($_.Exception.Message -replace "`r?`n", ' ')) }

        # The guard of the public repository.
        try {
            $off = @(Get-BFGuardSetupProblems -Worktrees $ws.All)
            if ($off.Count -gt 0) { Out-Line ("warning: public guard: {0}" -f ($off -join '; ')) }
        } catch { Out-Line ("warning: public guard: error: {0}" -f ($_.Exception.Message -replace "`r?`n", ' ')) }
    }

    # 3-5. Planning files in the main workspace (main holds the shared documents). ADR 0027.
    $mainRoot = if ($ws) { $ws.Main.Path } else { $root }
    $docs = Join-Path $mainRoot 'docs'

    # 3. Factory queue.
    try {
        $queueFile = Join-Path $docs 'queue.json'
        if (Test-Path $queueFile) {
            $q = Read-BFQueue -Path $queueFile
            $items = @($q.Items)
            $byStatus = @($items | Group-Object -Property Status | ForEach-Object { "{0} {1}" -f $_.Name, $_.Count })
            $statusText = if ($byStatus.Count -gt 0) { ' (' + ($byStatus -join ', ') + ')' } else { '' }
            $running = @($items | Where-Object { $_.Status -eq 'in-progress' } | ForEach-Object {
                $at = if ($_.Worktree) { $_.Worktree } else { $_.RunIn }
                "{0}@{1}" -f $_.Id, $at })
            $runText = if ($running.Count -gt 0) { '; in progress: ' + ($running -join ', ') } else { '' }
            $probText = if ($q.Problems.Count -gt 0) { ("; {0} problem(s), see Tools\Check-Planning.ps1" -f $q.Problems.Count) } else { '' }
            Out-Line ("queue: mode {0}, {1} item(s){2}{3}{4}" -f $q.Mode, $items.Count, $statusText, $runText, $probText)
        } else {
            Out-Line ("queue: {0} not found" -f $queueFile)
        }
    } catch { Out-Line ("queue: error: {0}" -f $_.Exception.Message) }

    # 4. Needs-human: item lines per section. Empty means nothing waits on the user.
    try {
        $humanFile = Join-Path $docs 'needs-human.md'
        if (Test-Path $humanFile) {
            $nh = Read-BFNeedsHuman -Text (Read-BFUtf8 $humanFile)
            $counts = [ordered]@{}
            foreach ($it in $nh.Items) {
                if (-not $counts.Contains($it.Section)) { $counts[$it.Section] = 0 }
                $counts[$it.Section]++
            }
            $parts = @($counts.Keys | ForEach-Object { "{0} {1}" -f $_, $counts[$_] })
            $detail = if ($parts.Count -gt 0) { ' (' + ($parts -join ', ') + ')' } else { '' }
            # The open decisions in worklist.md, which the manager posts here in batches. Deferred ones do not wait.
            $wait = ''
            $workFile = Join-Path $docs 'worklist.md'
            if (Test-Path $workFile) {
                $dq = @(Get-BFDecisionRows -Text (Read-BFUtf8 $workFile))
                $open = @($dq | Where-Object { -not $_.Deferred }).Count
                $wait = ("; decisions waiting in worklist: {0} ({1} deferred not counted)" -f $open, ($dq.Count - $open))
            }
            Out-Line ("needs-human: {0} item(s){1}{2}" -f @($nh.Items).Count, $detail, $wait)
        } else {
            Out-Line ("needs-human: {0} not found" -f $humanFile)
        }
    } catch { Out-Line ("needs-human: error: {0}" -f $_.Exception.Message) }

    # 5. Play checks. A full scene holds back the items that change it.
    try {
        $playFile = Join-Path $docs 'play-check.md'
        if (Test-Path $playFile) {
            $play = Read-BFPlayCheck -Text (Read-BFUtf8 $playFile)
            $q = Read-BFQueue -Path $queueFile
            $started = @(Get-BFStartedItems -Repo (Split-Path $docs -Parent) -Queue $q)
            $full = @(Get-BFPlaySeats -PlayCheck $play -Queue $q -StartedIds $started | Where-Object { $_.Full } | ForEach-Object {
                $scene = $_.Scene
                $held = @(@($q.Items) | Where-Object { $_.Scenes -ccontains $scene -and $started -notcontains $_.Id } | ForEach-Object { $_.Id })
                if ($held.Count) { "{0} (holds back {1})" -f $scene, ($held -join ', ') } else { $scene } })
            $probText = if (@($play.Problems).Count -gt 0) { ("; {0} problem(s), see Tools\Check-Planning.ps1" -f @($play.Problems).Count) } else { '' }
            Out-Line ("play-check: {0} question(s); full scenes: {1}{2}" -f @($play.Items).Count, $(if ($full.Count) { $full -join ', ' } else { 'none' }), $probText)
        } else {
            Out-Line ("play-check: {0} not found" -f $playFile)
        }
    } catch { Out-Line ("play-check: error: {0}" -f $_.Exception.Message) }

    # 6. Inbox lines.
    try {
        $inboxFile = Join-Path $docs 'inbox.md'
        if (Test-Path $inboxFile) {
            Out-Line ("inbox: {0} line(s)" -f (Get-BFInboxLines -Text (Read-BFUtf8 $inboxFile)))
        } else {
            Out-Line ("inbox: {0} not found" -f $inboxFile)
        }
    } catch { Out-Line ("inbox: error: {0}" -f $_.Exception.Message) }
} catch {
    Out-Line ("[BossFight workspace] hook error: {0}" -f $_.Exception.Message)
}
exit 0
