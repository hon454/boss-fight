<#
.SYNOPSIS
  Creates item/<Q-NNN> from main and checks it out in a free work worktree, then empties that worktree's context\.

.DESCRIPTION
  The item is read from the main workspace's docs/queue.json. The script refuses (exit 2) when:
  - the item is not in the queue;
  - its status is not approved (-AllowDraft assigns anyway, for premise checks);
  - it has no scenes field, or the field names an unknown scene;
  - the branch item/<Q-NNN> already exists.
  A work worktree is free when all of these hold:
  - HEAD is detached (no branch checked out);
  - it has no tracked changes;
  - no editor has its .uproject open, or the switch from its HEAD to main changes no file the editor reads
    (Content/, Config/, Source/, Plugins/, BossFight.uproject). Then the editor stays open.
  When Content is a submodule, a worktree is free only when its Content also is on the commit the worktree points at, has
  no uncommitted or untracked files, no merge or rebase in progress, and uses the shared LFS folder. The script then
  - refuses (exit 2) when the main workspace's Content uses another LFS folder, lacks an LFS file, or does not have the
    commit that main points at on its branch main, and when the worktree's Content already has a branch item/<Q-NNN>;
  - brings that commit from the main workspace's Content by path (no network) and creates item/<Q-NNN> in the worktree's
    Content too. Other problems of the main workspace's Content are printed as warnings.
  Asset folders: the script reads the asset-folder row of each spec the item lists (queue.json "spec", paths in the
  main workspace's context\specs). It compares them with the folders of the item checked out in every occupied work
  worktree, and of every item waiting on a judgment (status needs-human). Any prefix overlap stops the assignment (exit 3).
  When the folders of an occupied worktree's item, or of this item, are unknown (no spec, no row), the script stops
  unless -AllowUnknownOverlap. The same holds for an item waiting on a judgment. A missing spec file is a note, not an error.
  Play checks (ADR 0043): the script stops (exit 3) when a scene of the item (queue.json "scenes") is full in docs/play-check.md.
  A scene takes three questions. A started item that changes the scene takes one place too. An item with no scenes always passes.
  After the switch the script empties <worktree>\context\, except context\test-results\ (Run-Tests.ps1 records).
  It never touches the main workspace's context\.
  The script does not edit queue.json. The factory manager sets the item's status to in-progress and its worktree.
  -DryRun prints the checks, the worktree it would pick and the context entries it would remove, and changes nothing.

.EXAMPLE
  powershell -NoProfile -ExecutionPolicy Bypass -File Tools\Assign-Item.ps1 -Item Q-004
.EXAMPLE
  pwsh -File Tools\Assign-Item.ps1 -Item Q-004 -Worktree BossFightWorkTree2 -DryRun
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Item,
    [string]$MainWorkspace,
    [string]$TargetBranch = 'main',
    [string]$Worktree,
    [string]$BranchPrefix = 'item/',
    [switch]$AllowDraft,
    [switch]$AllowUnknownOverlap,
    [switch]$DryRun
)

$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'lib\BossFightPlanning.ps1')
$W = $script:BFWord

if (-not $MainWorkspace) { $MainWorkspace = (Get-BFWorkspace -Path (Join-Path $PSScriptRoot '..')).Main.Path }
$MainWorkspace = ConvertTo-BFPath $MainWorkspace
$all = Get-BFWorktrees -Repo $MainWorkspace
if ($all[0].Path -ine $MainWorkspace) { throw "$MainWorkspace is not the main worktree (that is $($all[0].Path))." }

try { $id = Get-BFItemId $Item } catch { Exit-BF $_.Exception.Message 2 }
$branch = $BranchPrefix + $id

# 1. The item in the queue.
$queue = Read-BFQueue -Path (Join-Path $MainWorkspace 'docs\queue.json')
if (@($queue.Items).Count -eq 0 -and $queue.Problems.Count -gt 0) { Exit-BF ("queue.json cannot be read: {0}" -f ($queue.Problems -join '; ')) 2 }
$me = @($queue.Items) | Where-Object { $_.Id -eq $id } | Select-Object -First 1
if (-not $me) { Exit-BF "$id is not in docs/queue.json." 2 }
if ($me.Status -ne 'approved' -and -not $AllowDraft) {
    Exit-BF ("{0} has status '{1}', not approved. -AllowDraft assigns anyway (premise checks)." -f $id, $me.Status) 2
}
if ($me.RunIn -ne 'worker') { Write-Warning ("{0} has runIn '{1}': it is meant for a separate session, not a worker." -f $id, $me.RunIn) }

# The scenes this item changes must have room for its question.
if (-not $me.HasScenes) { Exit-BF ("{0} has no scenes in docs/queue.json. Name the scenes of docs/play-check.md that it changes, or []." -f $id) 2 }
$unknown = @($me.Scenes | Where-Object { $script:BFPlayScenes -cnotcontains $_ })
if ($unknown.Count -gt 0) { Exit-BF ("{0}: unknown scene(s) {1}. Use: {2}" -f $id, ($unknown -join ', '), ($script:BFPlayScenes -join ', ')) 2 }
if (@($me.Scenes).Count -eq 0) { Write-Host ("{0}: needs no play check" -f $id) }
else {
    $playFile = Join-Path $MainWorkspace 'docs\play-check.md'
    if (-not (Test-Path -LiteralPath $playFile)) { Exit-BF "$playFile not found." 2 }
    $play = Read-BFPlayCheck -Text (Read-BFUtf8 $playFile)
    if (@($play.Problems).Count -gt 0) { Exit-BF ("play-check.md is not in order: {0}" -f ($play.Problems -join '; ')) 2 }
    $seats = @(Get-BFPlaySeats -PlayCheck $play -Queue $queue -StartedIds @(Get-BFStartedItems -Repo $MainWorkspace -Queue $queue -BranchPrefix $BranchPrefix) -Exclude $id | Where-Object { $me.Scenes -ccontains $_.Scene })
    foreach ($seat in $seats) { Write-Host ("{0}: scene {1}" -f $id, (Format-BFPlaySeat $seat)) }
    $full = @($seats | Where-Object { $_.Full } | ForEach-Object { $_.Scene })
    if ($full.Count -gt 0) { Exit-BF ("Not assigned. Full in docs/play-check.md: {0}. Ask the user to play one fight, and take an item of another scene." -f ($full -join ', ')) 3 }
}

function Get-ItemFolders($it) {
    # Union of the asset folders in the item's specs. $null when unknown. Notes go to the host.
    if (@($it.Spec).Count -eq 0) { return $null }
    $folders = @()
    foreach ($sp in $it.Spec) {
        $path = Join-Path $MainWorkspace ($sp -replace '/', '\')
        if (-not (Test-Path -LiteralPath $path -PathType Leaf)) { Write-Host ("  note  {0}: spec {1} not found" -f $it.Id, $sp); return $null }
        $text = Read-BFUtf8 $path
        $raw = Get-BFSpecTableValue -Text $text -Key $W.AssetFolders
        $f = Get-BFAssetFolders -Text $text -Key $W.AssetFolders -NoneWord $W.None
        if ($null -eq $f) {
            if ($null -eq $raw) { Write-Host ("  note  {0}: {1} has no asset-folder row" -f $it.Id, $sp) }
            else { Write-Host ("  note  {0}: the asset-folder row of {1} has no folder in backticks: '{2}'" -f $it.Id, $sp, $raw) }
            return $null
        }
        $folders += $f
    }
    return ,@($folders | Select-Object -Unique)
}

$mineFolders = Get-ItemFolders $me
if ($null -eq $mineFolders) { Write-Host ("{0}: asset folders unknown" -f $id) }
else { Write-Host ("{0}: asset folders {1}" -f $id, $(if ($mineFolders.Count) { $mineFolders -join ', ' } else { '(none)' })) }

# 2. The branch must not exist yet.
Invoke-BFGit -Repo $MainWorkspace -GitArgs @('show-ref', '--verify', '--quiet', "refs/heads/$branch") -AllowFail | Out-Null
if ($global:BFLastGitExit -eq 0) { Exit-BF "Branch $branch already exists." 2 }

# Content as a submodule: the new branch needs the Content commit that the target branch points at.
$targetPin = Get-BFContentPin -Repo $MainWorkspace -Commit "refs/heads/$TargetBranch"
if ($targetPin) {
    $bad = @(Get-BFMainContentProblems -MainWorkspace $MainWorkspace -Pin $targetPin)
    if ($bad.Count -gt 0) { Exit-BF ("Not assigned. {0}" -f ($bad -join '; ')) 2 }
    foreach ($p in @(Get-BFContentProblems -State (Get-BFContentState -Workspace $MainWorkspace) -ExpectBranch $script:BFContentMain)) { Write-Warning $p }
}

# 3. Work worktrees: free ones, and overlap with occupied ones.
$work = @($all | Where-Object { -not $_.IsMain -and $null -ne $_.Index } | Sort-Object Index)
if ($work.Count -eq 0) { Exit-BF "No work worktree ('<Main>WorkTree<N>') exists." 2 }
$free = @()
$blocked = $false
$checkedOut = @()
foreach ($wt in $work) {
    $project = Join-Path $wt.Path 'BossFight.uproject'
    $editor = @(Get-BFEditorProcesses -Project $project)
    $dirty = @(Invoke-BFGit -Repo $wt.Path -GitArgs @('status', '--porcelain', '--untracked-files=no'))
    if ($wt.Detached) {
        $wtPin = Get-BFContentPin -Repo $wt.Path -Commit 'HEAD'
        # Git shows a Content submodule on another commit as this one line. The Content check below names both commits.
        if ($wtPin) { $dirty = @($dirty | Where-Object { $_ -cne ' M Content' }) }
        if ($dirty.Count -gt 0) { Write-Host ("{0}: detached but has tracked changes, not free" -f $wt.Path); continue }
        if ([bool]$wtPin -ne [bool]$targetPin) { Write-Host ("{0}: Content is a submodule on only one side of the switch to {1}, not free. Switch it by hand." -f $wt.Path, $TargetBranch); continue }
        if ($wtPin) {
            $off = @(Get-BFContentProblems -State (Get-BFContentState -Workspace $wt.Path))
            if ($off.Count -gt 0) { Write-Host ("{0}: not free. {1}. Tools\Check-Content.ps1 -Workspace {2} says what to do." -f $wt.Path, ($off -join '; '), (Format-BFArg $wt.Path)); continue }
        }
        if ($editor.Count -gt 0) {
            # The editor may stay open when the switch to the new branch changes no file it reads.
            $changes = @(Get-BFEditorFileChanges -Repo $wt.Path -From 'HEAD' -To "refs/heads/$TargetBranch")
            if ($changes.Count -gt 0) {
                Write-Host ("{0}: an editor is open (PID {1}) and the switch to {2} changes {3} file(s) it reads (first: {4}), not free. Close the editor, then assign." -f $wt.Path, $editor[0].ProcessId, $TargetBranch, $changes.Count, $changes[0])
                continue
            }
            $free += $wt
            Write-Host ("{0}: free (port {1}); its editor stays open (PID {2}), the switch to {3} changes no file it reads" -f $wt.Path, $wt.Port, $editor[0].ProcessId, $TargetBranch)
            continue
        }
        $free += $wt
        Write-Host ("{0}: free (port {1})" -f $wt.Path, $wt.Port)
        continue
    }
    # Occupied: compare asset folders with the item of its branch.
    $other = $null
    $otherId = $null
    if ($wt.Branch -like "$BranchPrefix*") {
        try { $otherId = Get-BFItemId $wt.Branch } catch { $otherId = $null }
        if ($otherId) {
            $checkedOut += $otherId
            $otherItem = @($queue.Items) | Where-Object { $_.Id -eq $otherId } | Select-Object -First 1
            if ($otherItem) { $other = Get-ItemFolders $otherItem }
            else { Write-Host ("  note  {0} is not in the queue" -f $otherId) }
        }
    }
    if ($null -eq $other -or $null -eq $mineFolders) {
        $msg = "{0}: on {1}, the asset folders of one side are unknown" -f $wt.Path, $wt.Branch
        if ($AllowUnknownOverlap) { Write-Warning $msg } else { Write-Host ($msg + ' -> stop (-AllowUnknownOverlap skips)'); $blocked = $true }
        continue
    }
    $pairs = @(Test-BFFolderOverlap -A $mineFolders -B $other)
    if ($pairs.Count -gt 0) {
        Write-Host ("{0}: on {1}, asset folders overlap: {2}" -f $wt.Path, $wt.Branch, ($pairs -join '; '))
        $blocked = $true
    } else {
        Write-Host ("{0}: on {1}, no asset-folder overlap" -f $wt.Path, $wt.Branch)
    }
}

# Items waiting on a judgment: binary assets cannot be reverted one item at a time.
foreach ($j in @(@($queue.Items) | Where-Object { $_.Status -eq 'needs-human' -and $_.Id -ne $id -and $checkedOut -notcontains $_.Id })) {
    $jf = Get-ItemFolders $j
    if ($null -eq $jf -or $null -eq $mineFolders) {
        $msg = "{0} waits on a judgment; asset-folder overlap unknown" -f $j.Id
        if ($AllowUnknownOverlap) { Write-Warning $msg } else { Write-Host ($msg + ' -> stop (-AllowUnknownOverlap skips)'); $blocked = $true }
        continue
    }
    $pairs = @(Test-BFFolderOverlap -A $mineFolders -B $jf)
    if ($pairs.Count -gt 0) {
        Write-Host ("{0} waits on a judgment and its asset folders overlap: {1}" -f $j.Id, ($pairs -join '; '))
        $blocked = $true
    } else {
        Write-Host ("{0} waits on a judgment, no asset-folder overlap" -f $j.Id)
    }
}
if ($blocked) { Exit-BF "Not assigned. Run this item after the other one, or change its asset folders." 3 }

if ($Worktree) {
    $want = Resolve-BFWorktree -Repo $MainWorkspace -Worktree $Worktree
    if (-not $want) { Exit-BF "$Worktree is not a worktree of $MainWorkspace." 3 }
    $pick = $free | Where-Object { $_.Path -ieq $want.Path } | Select-Object -First 1
    if (-not $pick) { Exit-BF "$($want.Path) is not a free work worktree." 3 }
} else {
    $pick = $free | Select-Object -First 1
    if (-not $pick) { Exit-BF "No work worktree is free." 3 }
}
if ($pick.IsMain -or $pick.Path -ieq $MainWorkspace) { Exit-BF "Refusing to assign the main workspace." 2 }

if ($targetPin -and (Get-BFContentBranchTip -Workspace $pick.Path -Branch $branch)) {
    Exit-BF ("{0}\Content already has a branch {1}, left from earlier work. Look at it first, then delete it there: git -C {2} branch -d {1}" -f $pick.Path, $branch, (Format-BFArg "$($pick.Path)\Content")) 2
}

# The context folder to empty. Only inside the picked work worktree.
$context = Join-Path $pick.Path 'context'
$clear = @()
if (Test-Path -LiteralPath $context -PathType Container) {
    $clear = @(Get-ChildItem -LiteralPath $context -Force | Where-Object { $_.Name -ine 'test-results' })
}

$base = @(Invoke-BFGit -Repo $MainWorkspace -GitArgs @('rev-parse', '--short', "refs/heads/$TargetBranch"))[0]
if ($DryRun) {
    Write-Host ("Dry run: would create {0} from {1} ({2}) in {3} (port {4})" -f $branch, $TargetBranch, $base, $pick.Path, $pick.Port)
    if ($targetPin) { Write-Host ("Dry run: would create {0} in its Content from {1}" -f $branch, (Format-BFHash $targetPin)) }
    if ($clear.Count -gt 0) { Write-Host ("Dry run: would remove from {0}: {1}" -f $context, (($clear | ForEach-Object { $_.Name }) -join ', ')) }
    else { Write-Host ("Dry run: {0} has nothing to remove" -f $context) }
    exit 0
}

# 4. Create the branch in the picked worktree.
try { Switch-BFWorkspace -Workspace $pick.Path -MainWorkspace $MainWorkspace -TargetBranch $TargetBranch -NewBranch $branch }
catch {
    if (-not $targetPin) { throw }
    [Console]::Error.WriteLine($_.Exception.Message)
    Exit-BF ("Not assigned: git refused to switch {0}." -f $pick.Path) 1
}
Write-Host ("Assigned: {0} in {1} (MCP port {2}), from {3} {4}" -f $branch, $pick.Path, $pick.Port, $TargetBranch, $base)
if ($targetPin) { Write-Host ("Content: {0} in {1}\Content, from {2}" -f $branch, $pick.Path, (Format-BFHash $targetPin)) }

# 5. Empty context\ except test-results. A link is removed as a link; its target is never followed.
$ctxFull = ConvertTo-BFPath $context
if ((Split-Path $ctxFull -Parent) -ine $pick.Path -or $ctxFull -ieq (Join-Path $MainWorkspace 'context')) { Exit-BF "Refusing to empty $ctxFull." 2 }
foreach ($e in $clear) {
    if (($e.Attributes -band [System.IO.FileAttributes]::ReparsePoint) -and $e.PSIsContainer) { $e.Delete() }
    else { Remove-Item -LiteralPath $e.FullName -Recurse -Force }
}
if ($clear.Count -gt 0) { Write-Host ("Emptied {0} ({1} entr(ies)); kept test-results" -f $context, $clear.Count) }
Write-Host ("queue.json: set {0} status in-progress, worktree ""{1}""." -f $id, $pick.Name)
Write-Host "Next: build with Tools\Build-Editor.ps1 and open the editor with Tools\Editor.ps1 start -Workspace <worktree> when the item needs it."
exit 0
