# Parsers for the factory files in the main workspace's docs/ folder:
#   queue.json, worklist.md, needs-human.md, play-check.md, inbox.md.
# Dot-source this file: . "$PSScriptRoot\lib\BossFightPlanning.ps1"
# SessionStart.ps1 and Check-Planning.ps1 both read the files through these functions.
# The functions never exit and never throw on bad content: they return what they read and a list of problems.
# Works on Windows PowerShell 5.1 and PowerShell 7. Keep this file ASCII.

. (Join-Path $PSScriptRoot 'BossFightTools.ps1')

$script:BFQueueModes = @('attended', 'autonomous')
$script:BFQueueStatuses = @('queued', 'spec-draft', 'approved', 'in-progress', 'needs-human', 'blocked', 'paused')
$script:BFQueueRunIn = @('worker', 'session')
$script:BFQueueItemFields = @('id', 'work', 'title', 'stage', 'status', 'spec', 'runIn', 'worktree', 'blockedBy', 'scenes', 'note')
$script:BFFactoryFiles = @('docs/queue.json', 'docs/needs-human.md', 'docs/play-check.md', 'docs/inbox.md', 'docs/factory-log.md', 'docs/worklist.md')
# The scenes of docs/play-check.md, in the order of one fight, and how many questions one scene takes (ADR 0043).
$script:BFPlayScenes = @('title', 'intro', 'scenery', 'fire', 'body', 'look', 'camera', 'sound')
$script:BFPlaySceneLimit = 3

function Get-BFProp {
    # Value of a property, or $null when the object does not have it (StrictMode-safe).
    param($Object, [string]$Name)
    if ($null -eq $Object) { return $null }
    $p = $Object.PSObject.Properties[$Name]
    if ($null -eq $p) { return $null }
    # The comma keeps an array (even an empty or one-item array) from being unrolled on the way out.
    return ,($p.Value)
}

function Test-BFHasProp {
    param($Object, [string]$Name)
    if ($null -eq $Object) { return $false }
    return ($null -ne $Object.PSObject.Properties[$Name])
}

function Read-BFQueue {
    # Reads queue.json. Returns Mode, NextId, Items (one object per item with every field of the item schema,
    # $null when missing), Problems and Warnings. Items is empty when the file cannot be parsed.
    param([string]$Path)
    $r = [ordered]@{ Path = $Path; Mode = $null; NextId = $null; Items = @(); Problems = @(); Warnings = @() }
    if (-not (Test-Path -LiteralPath $Path)) { $r.Problems += "$Path not found"; return [pscustomobject]$r }
    try { $q = (Read-BFUtf8 $Path) | ConvertFrom-Json } catch {
        $r.Problems += ("{0} is not valid JSON: {1}" -f $Path, $_.Exception.Message)
        return [pscustomobject]$r
    }
    $r.Mode = Get-BFProp $q 'mode'
    $r.NextId = Get-BFProp $q 'nextId'
    if ($script:BFQueueModes -notcontains $r.Mode) {
        $r.Problems += ("mode is '{0}', expected one of: {1}" -f $r.Mode, ($script:BFQueueModes -join ', '))
    }
    $nextNum = $null
    if ($r.NextId -is [string] -and $r.NextId -match '^Q-(\d{3,})$') { $nextNum = [int]$Matches[1] }
    else { $r.Problems += ("nextId is '{0}', expected Q-NNN" -f $r.NextId) }
    if (-not (Test-BFHasProp $q 'items')) { $r.Problems += 'items is missing'; return [pscustomobject]$r }

    $items = @()
    $index = 0
    $rawItems = Get-BFProp $q 'items'
    if ($rawItems -isnot [System.Array]) { $r.Problems += 'items must be an array'; $rawItems = @() }
    foreach ($raw in $rawItems) {
        $index++
        $where = "item #$index"
        $it = [ordered]@{}
        foreach ($f in $script:BFQueueItemFields) { $it[$f] = Get-BFProp $raw $f }
        $id = $it['id']
        if ($id -is [string] -and $id) { $where = $id }
        foreach ($name in @($raw.PSObject.Properties | ForEach-Object { $_.Name })) {
            if ($script:BFQueueItemFields -notcontains $name) { $r.Problems += ("{0}: unknown field '{1}'" -f $where, $name) }
        }
        foreach ($f in $script:BFQueueItemFields) {
            if (-not (Test-BFHasProp $raw $f)) { $r.Problems += ("{0}: field '{1}' is missing" -f $where, $f) }
        }
        # Arrays come back from ConvertFrom-Json as object[]; a single string would be a mistake.
        foreach ($f in @('work', 'spec', 'blockedBy', 'scenes')) {
            $v = $it[$f]
            if ($null -eq $v -and (Test-BFHasProp $raw $f)) { $r.Problems += ("{0}: {1} is null, use []" -f $where, $f); $it[$f] = @(); continue }
            if ($null -eq $v) { $it[$f] = @(); continue }
            if ($v -isnot [System.Array]) { $r.Problems += ("{0}: {1} must be an array of strings, got '{2}'" -f $where, $f, $v); $it[$f] = @("$v"); continue }
            $bad = @($v | Where-Object { $_ -isnot [string] -or -not $_ })
            if ($bad.Count -gt 0) { $r.Problems += ("{0}: {1} holds a value that is not a non-empty string" -f $where, $f) }
            $it[$f] = @($v | ForEach-Object { "$_" })
        }
        $items += [pscustomobject]@{
            Id = $it['id']; Work = $it['work']; Title = $it['title']; Stage = $it['stage']; Status = $it['status']
            Spec = $it['spec']; RunIn = $it['runIn']; Worktree = $it['worktree']; BlockedBy = $it['blockedBy']; Scenes = $it['scenes']; Note = $it['note']
            Where = $where; HasScenes = ((Test-BFHasProp $raw 'scenes') -and $null -ne (Get-BFProp $raw 'scenes'))
        }
    }
    $r.Items = $items

    $ids = @($items | ForEach-Object { $_.Id })
    $seen = @{}
    foreach ($it in $items) {
        $w = $it.Where
        if ($it.Id -isnot [string] -or $it.Id -notmatch '^Q-(\d{3,})$') {
            $r.Problems += ("{0}: id '{1}' is not Q-NNN" -f $w, $it.Id)
        } else {
            if ($seen.ContainsKey($it.Id)) { $r.Problems += ("{0}: id is used twice" -f $w) }
            $seen[$it.Id] = $true
            if ($null -ne $nextNum -and [int]$Matches[1] -ge $nextNum) { $r.Problems += ("{0}: id is not below nextId {1}" -f $w, $r.NextId) }
        }
        if ($it.Work.Count -eq 0) { $r.Problems += ("{0}: work is empty" -f $w) }
        foreach ($wid in $it.Work) { if ($wid -notmatch '^[A-Z]{2}-\d{2,3}$') { $r.Problems += ("{0}: work ID '{1}' is not like DC-06" -f $w, $wid) } }
        if (-not ($it.Title -is [string] -and $it.Title.Trim())) { $r.Problems += ("{0}: title is empty" -f $w) }
        if ($null -ne $it.Stage -and -not ($it.Stage -is [string] -and $it.Stage -match '^\d+-\d+$')) {
            $r.Problems += ("{0}: stage '{1}' is not <stage>-<order> or null" -f $w, $it.Stage)
        }
        if ($script:BFQueueStatuses -notcontains $it.Status) {
            $r.Problems += ("{0}: status '{1}' is not one of: {2}" -f $w, $it.Status, ($script:BFQueueStatuses -join ', '))
        }
        foreach ($sp in $it.Spec) {
            if ($sp -match '^[A-Za-z]:|^[\\/]' -or $sp.Contains('\')) { $r.Problems += ("{0}: spec '{1}' must be a path relative to the main workspace, with /" -f $w, $sp) }
            elseif ($sp -like 'docs/specs/*') { $r.Problems += ("{0}: spec '{1}' points at docs/specs; specs live in context/specs" -f $w, $sp) }
            elseif ($sp -notlike 'context/specs/*.md') { $r.Warnings += ("{0}: spec '{1}' is outside context/specs" -f $w, $sp) }
        }
        if ($script:BFQueueRunIn -notcontains $it.RunIn) {
            $r.Problems += ("{0}: runIn '{1}' is not one of: {2}" -f $w, $it.RunIn, ($script:BFQueueRunIn -join ', '))
        }
        if ($null -ne $it.Worktree) {
            if ($it.Worktree -isnot [string] -or $it.Worktree -notmatch '^[A-Za-z0-9_.-]+$') {
                $r.Problems += ("{0}: worktree '{1}' must be a worktree folder name (BossFightWorkTree1) or null" -f $w, $it.Worktree)
            }
            if ($it.Status -ne 'in-progress') { $r.Problems += ("{0}: worktree is set but status is '{1}', not in-progress" -f $w, $it.Status) }
        } elseif ($it.Status -eq 'in-progress' -and $it.RunIn -eq 'worker') {
            $r.Problems += ("{0}: in-progress worker item has no worktree" -f $w)
        }
        foreach ($b in $it.BlockedBy) {
            if ($b -eq $it.Id) { $r.Problems += ("{0}: blockedBy names the item itself" -f $w) }
            elseif ($ids -notcontains $b) { $r.Warnings += ("{0}: blockedBy '{1}' is not in the queue (finished?)" -f $w, $b) }
        }
        foreach ($s in $it.Scenes) { if ($script:BFPlayScenes -cnotcontains $s) { $r.Problems += ("{0}: scene '{1}' is not one of: {2}" -f $w, $s, ($script:BFPlayScenes -join ', ')) } }
        if (@($it.Scenes | Select-Object -Unique).Count -ne @($it.Scenes).Count) { $r.Problems += ("{0}: scenes names a scene twice" -f $w) }
        if ($it.Status -eq 'blocked' -and $it.BlockedBy.Count -eq 0) { $r.Warnings += ("{0}: status blocked but blockedBy is empty; say why in note" -f $w) }
        if ($null -ne $it.Note -and $it.Note -isnot [string]) { $r.Problems += ("{0}: note must be a string or null" -f $w) }
    }
    return [pscustomobject]$r
}

function Split-BFTableRow {
    # Cells of a Markdown table row, trimmed. An escaped \| stays inside its cell.
    param([string]$Line)
    $t = $Line.Trim()
    if ($t.StartsWith('|')) { $t = $t.Substring(1) }
    if ($t.EndsWith('|') -and -not $t.EndsWith('\|')) { $t = $t.Substring(0, $t.Length - 1) }
    $cells = @([regex]::Split($t, '(?<!\\)\|') | ForEach-Object { $_.Trim() })
    return ,$cells
}

function Get-BFMarkdownTables {
    # Tables of a Markdown text (wrap the call in @()). Each: Section (nearest heading above), Line (1-based line of the header),
    # Header (cells), Rows (objects with Line and Cells). Lines inside ``` fences are skipped.
    param([string]$Text)
    $lines = $Text -split "`r?`n"
    $tables = @()
    $section = ''
    $fence = $false
    $cur = $null
    for ($i = 0; $i -lt $lines.Count; $i++) {
        $l = $lines[$i]
        if ($l -match '^\s*```') { $fence = -not $fence }
        $isRow = (-not $fence) -and ($l -match '^\s*\|')
        if (-not $isRow) {
            if ($cur) { $tables += [pscustomobject]$cur; $cur = $null }
            if (-not $fence -and $l -match '^#{1,6}\s+(.+?)\s*$') { $section = $Matches[1] }
            continue
        }
        if (-not $cur) {
            $cur = [ordered]@{ Section = $section; Line = $i + 1; Header = (Split-BFTableRow $l); Rows = @(); HasDivider = $false }
            continue
        }
        $cells = Split-BFTableRow $l
        if (-not $cur.HasDivider -and $cur.Rows.Count -eq 0 -and @($cells | Where-Object { $_ -notmatch '^:?-{3,}:?$' }).Count -eq 0) {
            $cur.HasDivider = $true
            continue
        }
        $cur.Rows += [pscustomobject]@{ Line = $i + 1; Cells = $cells }
    }
    if ($cur) { $tables += [pscustomobject]$cur }
    return $tables
}

function Get-BFDecisionRows {
    # DQ rows of worklist.md (wrap the call in @()). Deferred is true when the row's status is the deferred word. The status cell is found by the
    # header's status column; a row with the wrong cell count counts as deferred only if some cell is exactly the word.
    param([string]$Text)
    $W = $script:BFWord
    $rows = @()
    foreach ($t in @(Get-BFMarkdownTables -Text $Text)) {
        $statusCol = [array]::IndexOf([string[]]$t.Header, $W.Status)
        foreach ($row in $t.Rows) {
            if ($row.Cells.Count -eq 0 -or $row.Cells[0] -notmatch '^DQ-\d+$') { continue }
            $deferred = $false
            if ($statusCol -ge 0 -and $row.Cells.Count -eq $t.Header.Count) { $deferred = ($row.Cells[$statusCol] -eq $W.Deferred) }
            else { $deferred = (@($row.Cells | Where-Object { $_ -eq $W.Deferred }).Count -gt 0) }
            $rows += [pscustomobject]@{ Id = $row.Cells[0]; Line = $row.Line; Cells = $row.Cells; Deferred = $deferred }
        }
    }
    return $rows
}

function Read-BFDatedLines {
    # Item lines of needs-human.md and play-check.md: "- <date> | <item or work ID> | <what to do> | <revision> | <material>".
    # Lines under a "##" heading that start with "- " and a date are items; other bullets are usage notes.
    # Returns Items (Section, Line, Fields), Sections (every "##" heading) and Problems. File is the name in the problems.
    param([string]$Text, [string]$File)
    $sections = @()
    $items = @(); $problems = @()
    $section = ''; $n = 0; $fence = $false
    foreach ($line in ($Text -split "`r?`n")) {
        $n++
        if ($line -match '^\s*```') { $fence = -not $fence; continue }
        if ($fence) { continue }
        if ($line -match '^##\s+(.+?)\s*$') { $section = $Matches[1]; $sections += $section; continue }
        if (-not $section -or $line -notmatch '^-\s+\d{4}-\d{2}-\d{2}\b') { continue }
        $fields = @(($line -replace '^-\s+', '') -split '\s+\|\s+' | ForEach-Object { $_.Trim() })
        $items += [pscustomobject]@{ Section = $section; Line = $n; Fields = $fields }
        $where = "$File line $n"
        if ($fields.Count -ne 5) { $problems += ("{0}: {1} field(s), expected 5 (date | ID | what to do | revision | material)" -f $where, $fields.Count); continue }
        $d = [datetime]::MinValue
        if (-not [datetime]::TryParseExact($fields[0], 'yyyy-MM-dd', [Globalization.CultureInfo]::InvariantCulture, 'None', [ref]$d)) {
            $problems += ("{0}: '{1}' is not a yyyy-mm-dd date" -f $where, $fields[0])
        }
        foreach ($id in ($fields[1] -split ',\s*')) {
            if ($id -notmatch '^(Q-\d{3,}|[A-Z]{2}-\d{2,3})$') { $problems += ("{0}: '{1}' is not an item ID (Q-NNN) or a worklist ID (DC-01)" -f $where, $id) }
        }
        if (-not $fields[2]) { $problems += ("{0}: what to do is empty" -f $where) }
        if ($fields[3] -notmatch '^`[0-9a-f]{7,40}`$' -and $fields[3] -notmatch '^(-|\u2014)$') {
            $problems += ("{0}: revision '{1}' is not a commit in backticks (or a dash when there is none)" -f $where, $fields[3])
        }
    }
    return [pscustomobject]@{ Items = $items; Sections = $sections; Problems = $problems }
}

function Read-BFNeedsHuman {
    # needs-human.md: what stops the factory until the user answers. Items are only under the headings for decisions and
    # approvals; what the user looks at while playing belongs to play-check.md.
    param([string]$Text)
    $W = $script:BFWord
    $r = Read-BFDatedLines -Text $Text -File 'needs-human.md'
    foreach ($it in $r.Items) {
        if (@($W.Decisions, $W.Approvals) -notcontains $it.Section) {
            $r.Problems += ("needs-human.md line {0}: it is under '{1}', expected '{2}' or '{3}' (play checks go to play-check.md)" -f $it.Line, $it.Section, $W.Decisions, $W.Approvals)
        }
    }
    return $r
}

function Read-BFPlayCheck {
    # play-check.md: one "## `<scene>` <name>" heading for each scene, and under it at most three item lines.
    # Returns Items (Scene, Id, Line, Fields) and Problems.
    param([string]$Text)
    $r = Read-BFDatedLines -Text $Text -File 'play-check.md'
    $problems = @($r.Problems)
    $found = @($r.Sections | ForEach-Object { if ($_ -match '^`([^`]+)`\s+\S') { $Matches[1] } })
    foreach ($s in $script:BFPlayScenes) {
        $n = @($found | Where-Object { $_ -ceq $s }).Count
        if ($n -ne 1) { $problems += ("play-check.md: {0} heading(s) for the scene '{1}', expected 1" -f $n, $s) }
    }
    foreach ($s in $found) { if ($script:BFPlayScenes -cnotcontains $s) { $problems += ("play-check.md: scene '{0}' is not one of: {1}" -f $s, ($script:BFPlayScenes -join ', ')) } }
    $items = @()
    foreach ($it in $r.Items) {
        $scene = if ($it.Section -match '^`([^`]+)`\s+\S') { $Matches[1] } else { $null }
        if (-not $scene) { $problems += ("play-check.md line {0}: it is under '{1}', which is not a scene" -f $it.Line, $it.Section); continue }
        $id = if ($it.Fields.Count -gt 1) { $it.Fields[1] } else { '' }
        $items += [pscustomobject]@{ Scene = $scene; Id = $id; Line = $it.Line; Fields = $it.Fields }
    }
    foreach ($g in @($items | Group-Object -Property Scene)) {
        if ($g.Count -gt $script:BFPlaySceneLimit) { $problems += ("play-check.md: scene '{0}' has {1} questions, the limit is {2}" -f $g.Name, $g.Count, $script:BFPlaySceneLimit) }
        foreach ($d in @($g.Group | Group-Object -Property Id | Where-Object { $_.Count -gt 1 })) { $problems += ("play-check.md: {0} has {1} questions in scene '{2}', expected 1" -f $d.Name, $d.Count, $g.Name) }
    }
    return [pscustomobject]@{ Items = $items; Problems = $problems }
}

function Get-BFStartedItems {
    # IDs of the queue items that have started and not left: in progress, waiting on a judgment, or parked with a branch.
    param([string]$Repo, $Queue, [string]$BranchPrefix = 'item/')
    $branches = @(Invoke-BFGit -Repo $Repo -GitArgs @('for-each-ref', '--format=%(refname:short)', "refs/heads/$BranchPrefix"))
    return @(@($Queue.Items) | Where-Object { @('in-progress', 'needs-human') -contains $_.Status -or $branches -contains ($BranchPrefix + $_.Id) } | ForEach-Object { $_.Id })
}

function Get-BFPlaySeats {
    # One object for each scene: Questions (IDs), Started (IDs of started items that change the scene and have no question
    # in it yet: each brings one when it closes), Full. Exclude is the item that asks for a seat.
    param($PlayCheck, $Queue, [string[]]$StartedIds = @(), [string]$Exclude)
    foreach ($s in $script:BFPlayScenes) {
        $asked = @($PlayCheck.Items | Where-Object { $_.Scene -ceq $s } | ForEach-Object { $_.Id })
        $started = @(@($Queue.Items) | Where-Object { $_.Id -ne $Exclude -and $StartedIds -contains $_.Id -and $_.Scenes -ccontains $s -and $asked -notcontains $_.Id } | ForEach-Object { $_.Id })
        [pscustomobject]@{ Scene = $s; Questions = $asked; Started = $started; Full = (($asked.Count + $started.Count) -ge $script:BFPlaySceneLimit) }
    }
}

function Format-BFPlaySeat {
    param($Seat)
    $text = "{0}: {1} question(s)" -f $Seat.Scene, $Seat.Questions.Count
    if ($Seat.Questions.Count -gt 0) { $text += " ({0})" -f ($Seat.Questions -join ', ') }
    if ($Seat.Started.Count -gt 0) { $text += ", started {0}" -f ($Seat.Started -join ', ') }
    return $text
}

function Get-BFInboxLines {
    # Bullet lines under the inbox heading of inbox.md.
    param([string]$Text)
    $W = $script:BFWord
    $in = $false; $count = 0
    foreach ($line in ($Text -split "`r?`n")) {
        if ($line -match '^##\s+(.+?)\s*$') { $in = ($Matches[1] -eq $W.Inbox); continue }
        if ($in -and $line -match '^-\s+\S') { $count++ }
    }
    return $count
}
