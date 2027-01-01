<#
.SYNOPSIS
  Checks the factory files in the main workspace: docs/queue.json, docs/worklist.md, docs/needs-human.md,
  docs/play-check.md.

.DESCRIPTION
  Reads the files through Tools\lib\BossFightPlanning.ps1, the parser SessionStart.ps1 uses.
  queue.json:
  - top-level mode is attended or autonomous, nextId is Q-NNN;
  - every item has exactly the fields id, work, title, stage, status, spec, runIn, worktree, blockedBy, scenes, note;
  - status is one of queued, spec-draft, approved, in-progress, needs-human, blocked, paused; runIn is worker or session;
  - work, spec and blockedBy are arrays of strings; ids are Q-NNN, unique and below nextId;
  - each spec path exists in the main workspace; worktree is set only while in-progress and names an existing worktree;
  - scenes names scenes of play-check.md, [] when the item needs no play check;
  - warnings (not failures): work IDs missing from worklist.md, blockedBy IDs that left the queue.
  worklist.md: every table row has as many cells as its header.
  needs-human.md: every item line is "- <yyyy-mm-dd> | <ID> | <what to do> | <`revision`> | <material>",
  under the heading for decisions or the one for approvals.
  play-check.md: every scene has one heading, at most three item lines of the same form, and one line for each item.
  It also prints the scenes that are full and the waiting items that each one holds back. That is not a problem.
  Prints one line per problem. Exit 0 when there is none, 1 otherwise.

.EXAMPLE
  powershell -NoProfile -ExecutionPolicy Bypass -File Tools\Check-Planning.ps1
#>
[CmdletBinding()]
param(
    [string]$MainWorkspace
)

$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'lib\BossFightPlanning.ps1')

if (-not $MainWorkspace) { $MainWorkspace = (Get-BFWorkspace -Path (Join-Path $PSScriptRoot '..')).Main.Path }
$MainWorkspace = ConvertTo-BFPath $MainWorkspace
$docs = Join-Path $MainWorkspace 'docs'
$problems = New-Object System.Collections.ArrayList
$warnings = New-Object System.Collections.ArrayList
function Add-Problem([string]$File, [string]$m) { [void]$problems.Add("$File`: $m") }
function Add-Warning([string]$File, [string]$m) { [void]$warnings.Add("$File`: $m") }

# worklist.md: table shapes, and the IDs the queue may name.
$workIds = @{}
$workFile = Join-Path $docs 'worklist.md'
if (Test-Path -LiteralPath $workFile) {
    $tables = @(Get-BFMarkdownTables -Text (Read-BFUtf8 $workFile))
    foreach ($t in $tables) {
        if (-not $t.HasDivider) { Add-Problem 'worklist.md' ("table at line {0} has no |---| line under its header" -f $t.Line) }
        foreach ($row in $t.Rows) {
            if ($row.Cells.Count -ne $t.Header.Count) {
                Add-Problem 'worklist.md' ("line {0}: {1} cell(s), the table header at line {2} has {3} ({4})" -f $row.Line, $row.Cells.Count, $t.Line, $t.Header.Count, $row.Cells[0])
            }
            if ($row.Cells.Count -gt 0 -and $row.Cells[0] -match '^[A-Z]{2}-\d{2,3}$') { $workIds[$row.Cells[0]] = $true }
        }
    }
    Write-Host ("worklist.md: {0} table(s), {1} ID(s)" -f $tables.Count, $workIds.Count)
} else {
    Add-Problem 'worklist.md' "$workFile not found"
}

# queue.json.
$q = Read-BFQueue -Path (Join-Path $docs 'queue.json')
foreach ($p in $q.Problems) { Add-Problem 'queue.json' $p }
foreach ($w in $q.Warnings) { Add-Warning 'queue.json' $w }
$worktreeNames = @()
try { $worktreeNames = @(Get-BFWorktrees -Repo $MainWorkspace | ForEach-Object { $_.Name }) } catch { Add-Warning 'queue.json' ("could not list worktrees: {0}" -f $_.Exception.Message) }
foreach ($it in @($q.Items)) {
    foreach ($sp in $it.Spec) {
        if ($sp -match '^[A-Za-z]:|^[\\/]') { continue }
        if (-not (Test-Path -LiteralPath (Join-Path $MainWorkspace $sp) -PathType Leaf)) { Add-Problem 'queue.json' ("{0}: spec {1} does not exist in {2}" -f $it.Where, $sp, $MainWorkspace) }
    }
    if ($it.Worktree -is [string] -and $worktreeNames.Count -gt 0 -and $worktreeNames -notcontains $it.Worktree) {
        Add-Problem 'queue.json' ("{0}: worktree {1} is not a worktree of {2}" -f $it.Where, $it.Worktree, $MainWorkspace)
    }
    if ($workIds.Count -gt 0) {
        foreach ($wid in $it.Work) { if (-not $workIds.ContainsKey($wid)) { Add-Warning 'queue.json' ("{0}: work ID {1} is not in worklist.md" -f $it.Where, $wid) } }
    }
}
Write-Host ("queue.json: mode {0}, {1} item(s)" -f $q.Mode, @($q.Items).Count)

# needs-human.md.
$humanFile = Join-Path $docs 'needs-human.md'
if (Test-Path -LiteralPath $humanFile) {
    $nh = Read-BFNeedsHuman -Text (Read-BFUtf8 $humanFile)
    foreach ($p in $nh.Problems) { Add-Problem 'needs-human.md' $p }
    Write-Host ("needs-human.md: {0} item line(s)" -f @($nh.Items).Count)
} else {
    Add-Problem 'needs-human.md' "$humanFile not found"
}

# play-check.md.
$playFile = Join-Path $docs 'play-check.md'
if (Test-Path -LiteralPath $playFile) {
    $play = Read-BFPlayCheck -Text (Read-BFUtf8 $playFile)
    foreach ($p in $play.Problems) { Add-Problem 'play-check.md' ($p -replace '^play-check\.md:? ', '') }
    Write-Host ("play-check.md: {0} question(s)" -f @($play.Items).Count)
    $started = @()
    try { $started = @(Get-BFStartedItems -Repo $MainWorkspace -Queue $q) } catch { Add-Warning 'play-check.md' ("could not list item branches: {0}" -f $_.Exception.Message) }
    foreach ($seat in @(Get-BFPlaySeats -PlayCheck $play -Queue $q -StartedIds $started | Where-Object { $_.Full })) {
        $held = @(@($q.Items) | Where-Object { $_.Scenes -ccontains $seat.Scene -and $started -notcontains $_.Id } | ForEach-Object { $_.Id })
        Write-Host ("  full  {0}{1}" -f (Format-BFPlaySeat $seat), $(if ($held.Count) { '; holds back ' + ($held -join ', ') } else { '' }))
    }
} else {
    Add-Problem 'play-check.md' "$playFile not found"
}

foreach ($w in $warnings) { Write-Host ("  warn  " + $w) }
foreach ($p in $problems) { Write-Host ("  FAIL  " + $p) }
if ($problems.Count -gt 0) {
    Write-Host ("{0} problem(s), {1} warning(s)." -f $problems.Count, $warnings.Count)
    exit 1
}
Write-Host ("OK: no problem, {0} warning(s)." -f $warnings.Count)
exit 0
