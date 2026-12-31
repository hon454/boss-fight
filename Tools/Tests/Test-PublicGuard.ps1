<#
.SYNOPSIS
  Tests the public guard (Tools\Check-PublicGuard.ps1 and Tools\Hooks) with a throwaway repository, remotes and word list.

.DESCRIPTION
  It makes a small world under -Root: a main repository with a copy of this repository's Tools folder, a Content submodule, a
  second worktree on the page branch, bare repositories that play GitHub, and a shared folder with made-up lists. The hooks are
  set with the real Set-ContentConfig.ps1, so every commit and every push below goes through Git and the real hooks.
  The real workspaces, the real lists and the user's Git settings are not touched.

  The groups: Setup, Commit, Picture, Message, Address, Upload, UploadAddress, Content, Lists, Page, Tree, Utf8Console, SessionStart.
  The made-up words are put together from parts, so that this file does not hold them.

  Prints "ok" or "FAIL" for each check. Exit 0 when all pass, 1 otherwise.
  It deletes only -Root (default <repository>\context\out\public-guard-test), and only when this script made that folder.
  -Keep leaves the world in place.

.EXAMPLE
  powershell -NoProfile -ExecutionPolicy Bypass -File Tools\Tests\Test-PublicGuard.ps1
#>
[CmdletBinding()]
param([string]$Root, [switch]$Keep)

$ErrorActionPreference = 'Stop'
$toolsDir = Split-Path $PSScriptRoot -Parent
. (Join-Path $toolsDir 'lib\BossFightTools.ps1')

if (-not $Root) { $Root = Join-Path $toolsDir '..\context\out\public-guard-test' }
$Root = ConvertTo-BFPath $Root
$marker = Join-Path $Root '.made-by-test-publicguard'
$hostExe = (Get-Process -Id $PID).Path
$script:failures = 0
$script:checks = 0
$script:utf8Console = $false

# The made-up list.
$word = 'zor' + 'blax'
$korean = [regex]::Unescape('\uBD80\uC5C9\uB3C4\uAE68\uBE44')
$setting = 'Wimble' + 'Latch'   # A made-up engine setting, blocked with and without a value.
$madeKey = 'plim' + 'key='
$allowed = $word + '-harbor'
$good = '1234567+guard-test@users.noreply.github.com'
$bad = 'somebody.else@example.com'

function Check([string]$What, $Condition, [string]$Detail = '') {
    $script:checks++
    if ($Condition) { Write-Host "  ok    $What"; return }
    $script:failures++
    Write-Host "  FAIL  $What"
    if ($Detail) { Write-Host (($Detail -split "`n" | ForEach-Object { "        | $_" }) -join "`n") }
}
function Set-EnvValue([string]$Name, $Value) {
    if ($null -eq $Value) { Remove-Item -LiteralPath "Env:$Name" -ErrorAction SilentlyContinue } else { Set-Item -LiteralPath "Env:$Name" -Value $Value }
}
function Write-Text([string]$Path, [string]$Text) {
    $null = New-Item -ItemType Directory -Force -Path (Split-Path $Path -Parent)
    [System.IO.File]::WriteAllText($Path, $Text, $script:BFUtf8NoBom)
}
function Write-Bytes([string]$Path, [byte[]]$Bytes) {
    $null = New-Item -ItemType Directory -Force -Path (Split-Path $Path -Parent)
    [System.IO.File]::WriteAllBytes($Path, $Bytes)
}
function Run-InUtf8Console([string]$Exe, [string[]]$Arguments) {
    # The same as Run, in a hidden console of its own whose input and output are UTF-8 (code page 65001). The console of this
    # script stays as it is.
    $file = Join-Path $Root 'console.txt'
    $line = (@($Exe) + $Arguments | ForEach-Object { '"' + $_ + '"' }) -join ' '
    $p = Start-Process -FilePath $env:ComSpec -ArgumentList ('/d /s /c "chcp 65001 >nul & {0} >"{1}" 2>&1"' -f $line, $file) -WindowStyle Hidden -Wait -PassThru
    return [pscustomobject]@{ Code = $p.ExitCode; Text = ((Read-BFUtf8 $file) -replace "`r", '').TrimEnd("`n") }
}
function Run([string]$Exe, [string[]]$Arguments) {
    # Exit code and all output of a program, as one text.
    if ($script:utf8Console) { return (Run-InUtf8Console $Exe $Arguments) }
    $prev = $ErrorActionPreference
    $encoding = [Console]::OutputEncoding
    try {
        $ErrorActionPreference = 'Continue'
        [Console]::OutputEncoding = $script:BFUtf8NoBom
        $out = @(& $Exe @Arguments 2>&1 | ForEach-Object { "$_" })
        return [pscustomobject]@{ Code = $LASTEXITCODE; Text = ($out -join "`n") }
    } finally { $ErrorActionPreference = $prev; [Console]::OutputEncoding = $encoding }
}
function Try-Git([string]$Repo, [string[]]$Arguments) { return (Run 'git.exe' (@('-C', $Repo) + $Arguments)) }
function G([string]$Repo, [string[]]$Arguments) {
    # Git that must succeed, without the hooks: it prepares a state.
    $r = Try-Git $Repo (@('-c', 'core.hooksPath=/dev/null') + $Arguments)
    if ($r.Code -ne 0) { throw "git $($Arguments -join ' ') failed: $($r.Text)" }
    return $r.Text
}
function Tool([string]$Name, [string[]]$Arguments) { return (Run $hostExe (@('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', (Join-Path $main "Tools\$Name.ps1")) + $Arguments)) }

function Test-Private([string]$What, $Result) {
    # What a check prints shows no blocked word and no address.
    Check "$What`: the output shows no word of the list and no address" ($Result.Text -notmatch "$word|$korean" -and -not $Result.Text.Contains($bad) -and -not $Result.Text.Contains($good)) $Result.Text
}
function Test-Commit([string]$What, [bool]$Pass, [string]$Pattern, [scriptblock]$Change, [string]$Message = 'test: a change', [string[]]$More = @(), [string]$Repo = $main) {
    # Makes a change, commits it through the hooks, and puts the repository back.
    $start = G $Repo @('rev-parse', 'HEAD')
    & $Change
    $null = G $Repo @('add', '-A')
    Write-Text $messageFile $Message
    $r = Try-Git $Repo ($More + @('commit', '-F', $messageFile))
    $moved = ((G $Repo @('rev-parse', 'HEAD')) -ne $start)
    $state = if ($Pass) { 'passes' } else { 'is blocked' }
    Check "$What $state" (($moved -eq $Pass) -and (($r.Code -eq 0) -eq $Pass) -and $r.Text -match $Pattern) ("exit $($r.Code), wanted /$Pattern/`n" + $r.Text)
    if (-not $Pass) { Test-Private $What $r }
    $null = G $Repo @('reset', '-q', '--hard', $start)
    $null = G $Repo @('clean', '-qfd')
}
function New-Remote([string]$Name) {
    $path = (Join-Path $Root "$Name.git") -replace '\\', '/'
    $null = G $Root @('init', '-q', '--bare', '-b', 'main', $path)
    $null = G $main @('remote', 'add', $Name, $path)
}
function Test-Push([string]$What, [bool]$Pass, [string]$Pattern, [string]$Remote, [string]$From, [string]$To, [string[]]$More = @()) {
    $ref = "$Remote.git"
    $before = (Try-Git (Join-Path $Root $ref) @('for-each-ref')).Text
    $r = Try-Git $main (@('push') + $More + @($Remote, "${From}:$To"))
    $moved = ((Try-Git (Join-Path $Root $ref) @('for-each-ref')).Text -ne $before)
    $state = if ($Pass) { 'passes' } else { 'is blocked' }
    Check "$What $state" (($moved -eq $Pass) -and (($r.Code -eq 0) -eq $Pass) -and $r.Text -match $Pattern) ("exit $($r.Code), wanted /$Pattern/`n" + $r.Text)
    if (-not $Pass) { Test-Private $What $r }
}
function New-Commit([string]$Parent, [string]$File, $Data, [string]$Message = 'test: a commit', [string]$Author = $good, [string]$Committer = $good) {
    # A commit beside the branches, made without the hooks. $Data is a text or bytes. Without a parent it is a first commit. Returns its hash.
    $null = G $main @('checkout', '-q', '--detach', $(if ($Parent) { $Parent } else { 'main' }))
    if (-not $Parent) { $null = G $main @('checkout', '-q', '--orphan', 'first') }
    if ($Data -is [byte[]]) { Write-Bytes (Join-Path $main $File) $Data } else { Write-Text (Join-Path $main $File) $Data }
    $null = G $main @('add', '-A')
    $env:GIT_AUTHOR_EMAIL = $Author; $env:GIT_COMMITTER_EMAIL = $Committer
    try { $null = G $main @('commit', '-q', '-m', $Message) } finally { $env:GIT_AUTHOR_EMAIL = $null; $env:GIT_COMMITTER_EMAIL = $null }
    $hash = G $main @('rev-parse', 'HEAD')
    $null = G $main @('checkout', '-q', 'main')
    if (-not $Parent) { $null = G $main @('branch', '-q', '-D', 'first') }
    return $hash
}

# Pictures. The check reads no checksum and no pixel, so the chunks have none.
function Get-Ascii([string]$Text) { return , [System.Text.Encoding]::GetEncoding(28591).GetBytes($Text) }
function New-Chunk([string]$Type, [byte[]]$Data) {
    $size = [BitConverter]::GetBytes([int]$Data.Length); [Array]::Reverse($size)
    return , [byte[]]($size + (Get-Ascii $Type) + $Data + [byte[]](0, 0, 0, 0))
}
function New-Png([byte[]]$Extra = @()) {
    $start = [Convert]::FromBase64String('iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJ')
    $end = [Convert]::FromBase64String('AAAADUlEQVR42mNkYPhfDwAChwGA60e6kgAAAABJRU5ErkJggg==')
    return , [byte[]]($start + $Extra + $end)
}
function New-Packed([string]$Text) {
    # zlib data: two bytes of head, the packed text, four bytes of checksum.
    $target = New-Object System.IO.MemoryStream
    $pack = New-Object System.IO.Compression.DeflateStream $target, ([System.IO.Compression.CompressionMode]::Compress), $true
    $bytes = $script:BFUtf8NoBom.GetBytes($Text)
    $pack.Write($bytes, 0, $bytes.Length); $pack.Close()
    return , [byte[]]([byte[]](0x78, 0x9C) + $target.ToArray() + [byte[]](0, 0, 0, 0))
}
function New-Exif([int]$Tag) {
    # A little-endian Exif block with one tag.
    return , [byte[]]((Get-Ascii "II*`0") + [byte[]](8, 0, 0, 0, 1, 0) + [BitConverter]::GetBytes([uint16]$Tag) + [byte[]](4, 0, 1, 0, 0, 0, 26, 0, 0, 0, 0, 0, 0, 0))
}
function New-Jpeg([int]$Marker, [byte[]]$Data) {
    $size = $Data.Length + 2
    return , [byte[]]([byte[]](0xFF, 0xD8, 0xFF, $Marker, ($size -shr 8), ($size -band 255)) + $Data + [byte[]](0xFF, 0xDA, 0, 2, 0xFF, 0xD9))
}

$saved = @{}
$names = @('BOSSFIGHT_SHARED', 'BOSSFIGHT_CONTENT_LFS', 'CLAUDE_PROJECT_DIR', 'GIT_CONFIG_GLOBAL', 'GIT_CONFIG_NOSYSTEM', 'GIT_LFS_SKIP_SMUDGE', 'GIT_CEILING_DIRECTORIES', 'GIT_DIR', 'GIT_WORK_TREE',
    'GIT_INDEX_FILE', 'GIT_ALTERNATE_OBJECT_DIRECTORIES', 'GIT_CONFIG_PARAMETERS', 'GIT_CONFIG_COUNT', 'GIT_AUTHOR_NAME', 'GIT_AUTHOR_EMAIL', 'GIT_COMMITTER_NAME', 'GIT_COMMITTER_EMAIL', 'EMAIL')
foreach ($n in $names) { $saved[$n] = [Environment]::GetEnvironmentVariable($n); Set-EnvValue $n $null }
$clock = [System.Diagnostics.Stopwatch]::StartNew()
try {
    if (Test-Path -LiteralPath $Root) {
        if (-not (Test-Path -LiteralPath $marker)) { Exit-BF "$Root exists and was not made by this script. Give another -Root." 2 }
        Remove-Item -LiteralPath $Root -Recurse -Force
    }
    Write-Text $marker ''
    $env:GIT_CEILING_DIRECTORIES = $Root + ';' + (Split-Path $Root -Parent)
    $null = Invoke-BFGit -Repo $Root -GitArgs @('rev-parse', '--git-dir') -AllowFail
    if ($global:BFLastGitExit -eq 0) { throw "git finds a repository from $Root. The world would not be separate." }
    $env:GIT_CONFIG_GLOBAL = Join-Path $Root 'gitconfig'
    Write-Text $env:GIT_CONFIG_GLOBAL "[user]`n`tname = Guard Test`n`temail = $bad`n[core]`n`tautocrlf = true`n`tsafecrlf = false`n[protocol `"file`"]`n`tallow = always`n[advice]`n`tdetachedHead = false`n"

    # The world. Only preparation: the hooks are not set yet.
    $main = Join-Path $Root 'BossFight'
    $page = Join-Path $Root 'BossFightPage'
    $shared = Join-Path $Root 'Shared'
    $lists = Join-Path $shared 'Private\PublicGuard'
    $messageFile = Join-Path $Root 'message.txt'
    $env:BOSSFIGHT_SHARED = $shared
    $null = New-Item -ItemType Directory -Force -Path $main, $shared
    Write-Text "$Root\seed\.gitattributes" "* text=auto`n"
    Write-Text "$Root\seed\_BossFight\A.uasset" 'a0'
    $null = G $Root @('init', '-q', '--bare', '-b', 'main', "$Root\content.git")
    $null = G $Root @('init', '-q', '-b', 'main', "$Root\seed")
    $null = G "$Root\seed" @('add', '-A')
    $null = G "$Root\seed" @('commit', '-q', '-m', 'content start')
    $null = G "$Root\seed" @('push', '-q', (("$Root\content.git") -replace '\\', '/'), 'main')
    $null = G $Root @('init', '-q', '-b', 'main', $main)
    $null = G $main @('config', 'user.email', $good)
    Copy-Item -LiteralPath $toolsDir -Destination $main -Recurse
    Write-Text "$main\BossFight.uproject" "{}`n"
    Write-Text "$main\.gitattributes" "* text=auto`nTools/Hooks/* text eol=lf`n"
    Write-Text "$main\.gitignore" "/context/`n"
    Write-Text "$main\Source\Old.cpp" "// one`n// about $word`n// three`n"
    $null = G $main @('submodule', 'add', '-q', (("$Root\content.git") -replace '\\', '/'), 'Content')
    $null = G $main @('add', '-A')
    $null = G $main @('commit', '-q', '-m', 'start')
    $dirty = G $main @('rev-parse', 'HEAD')   # A main whose tree still holds a blocked word.
    $null = G $main @('config', '--unset', 'user.email')
    Write-Host ("PowerShell {0}, {1}, world in {2}" -f $PSVersionTable.PSVersion, (G $Root @('--version')), $Root)

    Write-Host 'Setup'
    $r = Tool 'Set-ContentConfig' @('-MainWorkspace', $main)
    Check 'without a switch Set-ContentConfig sets neither the hooks nor the address' ($r.Code -eq 0 -and (Try-Git $main @('config', '--local', 'core.hooksPath')).Code -ne 0 -and (Try-Git $main @('config', '--local', 'user.email')).Code -ne 0) $r.Text
    $r = Tool 'Set-ContentConfig' @('-NoReply')
    Check 'without noreply.txt -NoReply sets nothing (exit 2)' ($r.Code -eq 2 -and $r.Text -match 'noreply\.txt' -and (Try-Git $main @('config', '--local', 'user.email')).Code -ne 0) $r.Text
    Write-Text "$lists\words.txt" "# A made-up list.`r`n`r`n$word`r`n$korean`r`nregex:$madeKey\S`r`n$setting`r`n"
    Write-Text "$lists\exceptions.txt" "$allowed`n"
    Write-Text "$lists\noreply.txt" "$good`n"
    $r = Tool 'Set-ContentConfig' @('-NoReply', '-DryRun')
    Check 'a dry run sets nothing' ($r.Code -eq 0 -and $r.Text -match 'would set' -and (Try-Git $main @('config', '--local', 'user.email')).Code -ne 0) $r.Text
    Test-Private 'the dry run' $r
    $r = Tool 'Set-ContentConfig' @('-NoReply')
    Check '-NoReply sets the address and not the hooks' ($r.Code -eq 0 -and (G $main @('config', '--local', 'user.email')) -ceq $good -and (Try-Git $main @('config', '--local', 'core.hooksPath')).Code -ne 0) $r.Text
    Test-Private '-NoReply' $r
    $r = Tool 'Set-ContentConfig' @('-Hooks')
    $set = G $main @('config', '--local', 'core.hooksPath')
    Check '-Hooks sets the absolute path of the hooks of the main workspace' ($r.Code -eq 0 -and [System.IO.Path]::IsPathRooted($set) -and (Test-Path -LiteralPath "$set/pre-push")) ($set + "`n" + $r.Text)

    Write-Host 'Commit'
    Test-Commit 'a plain text and code' $true '' { Write-Text "$main\docs\note.md" "a note`n"; Write-Text "$main\Source\New.cpp" "// new`n" }
    Test-Commit 'a text with a blocked word' $false 'docs/note\.md:2: it holds the word of line 3 ' { Write-Text "$main\docs\note.md" "a note`nabout $word here`n" }
    Test-Commit 'a blocked word in other letter case' $false 'docs/note\.md:1: ' { Write-Text "$main\docs\note.md" ($word.ToUpperInvariant() + "`n") }
    Test-Commit 'a text with the Korean word' $false 'docs/note\.md:1: it holds the word of line 4 ' { Write-Text "$main\docs\note.md" "$korean`n" }
    Test-Commit 'the Korean word in separate letters' $false 'docs/note\.md:1: it holds the word of line 4 ' { Write-Text "$main\docs\note.md" ($korean.Normalize([Text.NormalizationForm]::FormD) + "`n") }
    Test-Commit 'a file with a blocked word in its name' $false 'its path holds the word of line 3 ' { Write-Text "$main\docs\$word.md" "a note`n" }
    Test-Commit 'a file with a Korean name' $true '' { Write-Text "$main\docs\$([regex]::Unescape('\uAE00 \uD558\uB098')).md" "a note`n" }
    Test-Commit 'the setting without a value' $false 'Default\.ini:2: it holds the word of line 6 ' { Write-Text "$main\Config\Default.ini" "[A]`n$setting=`n" }
    Test-Commit 'the setting with a value' $false 'Default\.ini:2: it holds the word of line 6 ' { Write-Text "$main\Config\Default.ini" "[A]`n$setting=ABC`n" }
    Test-Commit 'a text that an expression does not match' $true '' { Write-Text "$main\Config\Default.ini" "[A]`n$madeKey`n" }
    Test-Commit 'a text that an expression matches' $false 'Default\.ini:2: it holds the word of line 5 ' { Write-Text "$main\Config\Default.ini" "[A]`n${madeKey}ABC`n" }
    Test-Commit 'an exception' $true '' { Write-Text "$main\docs\note.md" "the $allowed is a place`n" }
    Test-Commit 'an exception beside the blocked word' $false 'note\.md:1: ' { Write-Text "$main\docs\note.md" "the $allowed and the $word`n" }
    Test-Commit 'another line of a file that holds a blocked word' $true '' { Write-Text "$main\Source\Old.cpp" "// ONE`n// about $word`n// three`n" }
    Test-Commit 'deleting the line with a blocked word' $true '' { Write-Text "$main\Source\Old.cpp" "// one`n// three`n" }
    Test-Commit 'deleting the file with a blocked word' $true '' { Remove-Item -LiteralPath "$main\Source\Old.cpp" }
    Test-Commit 'moving the file with a blocked word' $true '' { $null = G $main @('mv', 'Source/Old.cpp', 'Source/Moved.cpp') }
    Test-Commit 'lines that look like the head of a diff' $false 'docs/note\.md:3: ' { Write-Text "$main\docs\note.md" "++ b/other`n@@ -1 +1 @@`n$word`n" }
    Test-Commit 'a word after a lone carriage return' $false 'docs/note\.md:1: ' { Write-Text "$main\docs\note.md" "a`r$word`n" }
    Test-Commit 'a text in UTF-16' $false 'git takes it for a binary file' { Write-Bytes "$main\docs\note.md" ([System.Text.Encoding]::Unicode.GetPreamble() + [System.Text.Encoding]::Unicode.GetBytes("$word`n")) }
    Test-Commit 'a .uasset' $false 'docs/A\.uasset: a \.uasset file belongs in Content' { Write-Bytes "$main\docs\A.uasset" ([byte[]](1, 2, 0, 3)) }
    Test-Commit 'a .umap' $false 'a \.umap file' { Write-Bytes "$main\Source\A.umap" ([byte[]](1, 2, 0, 3)) }
    Test-Commit 'a .wav' $false 'Tools/a\.WAV: a \.wav file' { Write-Bytes "$main\Tools\a.WAV" ([byte[]](1, 2, 0, 3)) }
    Test-Commit 'an .fbx' $false 'a \.fbx file' { Write-Bytes "$main\SourceArt\Authoring\a.fbx" ([byte[]](1, 2, 0, 3)) }
    Test-Commit 'a .blend' $false 'a \.blend file' { Write-Bytes "$main\SourceArt\Authoring\a.blend" ([byte[]](1, 2, 0, 3)) }
    Test-Commit 'a file in a folder that is not listed' $false 'Secret/note\.md: it is in no folder' { Write-Text "$main\Secret\note.md" "a note`n" }
    Test-Commit 'a file of a kind that is not listed' $false 'docs/a\.zip: docs/ does not hold files of this kind' { Write-Text "$main\docs\a.zip" "a`n" }
    Test-Commit 'a new Content commit' $true '' { Write-Text "$main\Content\_BossFight\B.uasset" 'b'; $null = G "$main\Content" @('add', '-A'); $null = G "$main\Content" @('commit', '-q', '-m', 'b') }
    $null = G $main @('submodule', 'update', '-q', '--force')

    Write-Host 'Picture'
    $pointer = "version https://git-lfs.github.com/spec/v1`noid sha256:$('a' * 64)`nsize 12345`n"
    Test-Commit 'a real .png' $true '' { Write-Bytes "$main\docs\a.png" (New-Png) }
    Test-Commit 'a .png that is an LFS pointer' $false 'docs/a\.png: it is a Git LFS pointer' { Write-Text "$main\docs\a.png" $pointer }
    Test-Commit 'an .mp4 that is an LFS pointer' $false 'docs/a\.mp4: it is a Git LFS pointer' { Write-Text "$main\docs\a.mp4" $pointer }
    Test-Commit 'a .png with a C2PA manifest' $true '' { Write-Bytes "$main\docs\a.png" (New-Png (New-Chunk 'caBX' (Get-Ascii "generation id $word"))) }
    Test-Commit 'a .png with a plain comment' $true '' { Write-Bytes "$main\docs\a.png" (New-Png (New-Chunk 'tEXt' (Get-Ascii "Software`0A paint program"))) }
    Test-Commit 'a .png with an e-mail address' $false "metadata holds an e-mail address" { Write-Bytes "$main\docs\a.png" (New-Png (New-Chunk 'tEXt' (Get-Ascii "Author`0$bad"))) }
    Test-Commit 'a .png with a packed blocked word' $false "metadata holds the word of line 3 " { Write-Bytes "$main\docs\a.png" (New-Png (New-Chunk 'zTXt' ([byte[]]((Get-Ascii "Comment`0`0") + (New-Packed "about $word"))))) }
    Test-Commit 'a .png with a packed generation ID' $false "metadata holds a generation ID" { Write-Bytes "$main\docs\a.png" (New-Png (New-Chunk 'iTXt' ([byte[]]((Get-Ascii ("Comment`0" + [char]1 + "`0`0`0")) + (New-Packed 'generation_id: abc'))))) }
    Test-Commit 'a .png with the path of a user folder' $false 'metadata holds the path of a user folder' { Write-Bytes "$main\docs\a.png" (New-Png (New-Chunk 'tEXt' (Get-Ascii ("Source`0C:\" + "Users\somebody\a.psd")))) }
    Test-Commit 'a .jpg with a place' $false 'metadata holds a place \(GPS\)' { Write-Bytes "$main\docs\a.jpg" (New-Jpeg 0xE1 ([byte[]]((Get-Ascii "Exif`0`0") + (New-Exif 0x8825)))) }
    Test-Commit 'a .jpg with a harmless Exif tag' $true '' { Write-Bytes "$main\docs\a.jpg" (New-Jpeg 0xE1 ([byte[]]((Get-Ascii "Exif`0`0") + (New-Exif 0x0112)))) }
    Test-Commit 'a .jpg with a bare ID in a comment' $false 'metadata holds a generation ID' { Write-Bytes "$main\docs\a.jpg" (New-Jpeg 0xFE (Get-Ascii '01234567-89ab-cdef-0123-456789abcdef')) }

    Write-Host 'Message'
    $change = { Write-Text "$main\docs\note.md" "a note`n" }
    Test-Commit 'a message with a blocked word' $false 'the commit message, line 3: it holds the word of line 3 ' $change "docs: a note`n`n- like $word`n"
    Test-Commit 'a message with the Korean word' $false 'the commit message, line 1: it holds the word of line 4 ' $change "docs: $korean`n"
    Test-Commit 'a message with an exception' $true '' $change "docs: the $allowed`n"

    Write-Host 'Address'
    Test-Commit 'a commit with another address' $false 'the author: the e-mail address is not the one(?s:.*)the committer: ' $change 'docs: a note' @('-c', "user.email=$bad")
    Test-Commit 'a commit with another author only' $false 'the author: the e-mail address' $change 'docs: a note' @('-c', "author.email=$bad")
    Test-Commit 'a commit with another committer only' $false 'the committer: the e-mail address' $change 'docs: a note' @('-c', "committer.email=$bad")

    Write-Host 'Upload'
    foreach ($n in 'origin', 'empty', 'all', 'old') { New-Remote $n }
    $first = New-Commit '' 'Source\Old.cpp' "// clean`n"
    Test-Push 'a first upload of main' $true 'read 1 commit\(s\)' 'origin' $first 'refs/heads/main' @('--recurse-submodules=no')
    $second = New-Commit $first 'docs\note.md' "a note`n"
    Test-Push 'one more commit on main' $true 'read 1 commit\(s\)' 'origin' $second 'refs/heads/main'
    Test-Push 'another branch' $false 'refs/heads/item/Q-001: only the branches main and page' 'origin' $second 'refs/heads/item/Q-001'
    Test-Push 'a tag' $false 'refs/tags/v1: only the branches main and page may be uploaded, and no tag' 'origin' $second 'refs/tags/v1'
    $null = G $main @('tag', '-a', 'v2', '-m', 'v2', $second)
    Test-Push 'a tag with a message' $false 'refs/tags/v2: ' 'origin' 'refs/tags/v2' 'refs/tags/v2'
    $third = New-Commit $second 'docs\note.md' "about $word`n"
    Test-Push 'a commit with a blocked word' $false "commit $($third.Substring(0, 10)) docs/note\.md:1: " 'origin' $third 'refs/heads/main'
    $fourth = New-Commit $third 'docs\note.md' "clean again`n"
    Test-Push 'a blocked word that a later commit took out' $false "commit $($third.Substring(0, 10)) docs/note\.md:1: " 'origin' $fourth 'refs/heads/main'
    $fifth = New-Commit $second 'docs\note.md' "a note, again`n" "docs: like $word"
    Test-Push 'a commit whose message has a blocked word' $false "commit $($fifth.Substring(0, 10)), message, line 1: " 'origin' $fifth 'refs/heads/main'
    $sound = New-Commit $second 'docs\a.wav' 'sound'
    $null = G $main @('checkout', '-q', '--detach', $sound)
    $null = G $main @('rm', '-q', 'docs/a.wav')
    $null = G $main @('-c', "user.email=$good", 'commit', '-q', '-m', 'take the sound out')
    $silent = G $main @('rev-parse', 'HEAD')
    $null = G $main @('checkout', '-q', 'main')
    Test-Push 'a sound that a later commit took out' $false "commit $($sound.Substring(0, 10)) docs/a\.wav: " 'origin' $silent 'refs/heads/main'
    # The remote says that it has the commit with the word: then only the tree of the last commit shows it.
    $null = G $main @('push', '-q', '--recurse-submodules=no', 'old', "${dirty}:refs/heads/main")
    Test-Push 'a blocked word that is in the last tree from before' $false 'tree of [0-9a-f]{10} Source/Old\.cpp:2: ' 'old' (New-Commit $dirty 'docs\note.md' "a note`n") 'refs/heads/main'

    Write-Host 'UploadAddress'
    $a = New-Commit $second 'docs\note.md' "a`n" 'test: a' $bad $good
    Test-Push 'a commit with another author' $false "commit $($a.Substring(0, 10)): the author's e-mail address" 'origin' $a 'refs/heads/main'
    $c = New-Commit $second 'docs\note.md' "c`n" 'test: c' $good $bad
    Test-Push 'a commit with another committer' $false "commit $($c.Substring(0, 10)): the committer's e-mail address" 'origin' $c 'refs/heads/main'
    Test-Push 'a good last commit after one with another author' $false "commit $($a.Substring(0, 10)): the author's" 'origin' (New-Commit $a 'docs\note.md' "b`n") 'refs/heads/main'
    $oldest = New-Commit '' 'Source\Old.cpp' "// clean`n" 'test: the first' $bad $bad
    $last = New-Commit (New-Commit $oldest 'docs\note.md' "a`n") 'docs\note.md' "b`n"
    Test-Push 'a first upload whose oldest commit has another address' $false "commit $($oldest.Substring(0, 10)): " 'empty' $last 'refs/heads/main' @('--recurse-submodules=no')
    Test-Push 'a first upload with the right address in all commits' $true 'read 3 commit\(s\)' 'all' (New-Commit $second 'docs\note.md' "b`n") 'refs/heads/main' @('--recurse-submodules=no')

    Write-Host 'Content'
    $null = G $main @('checkout', '-q', '-B', 'main', $second)
    $null = G $main @('submodule', 'update', '-q', '--force')
    $null = G "$main\Content" @('checkout', '-q', '-B', 'main')
    Write-Text "$main\Content\_BossFight\C.uasset" 'c'
    $null = G "$main\Content" @('add', '-A')
    $null = G "$main\Content" @('commit', '-q', '-m', 'c')
    $null = G $main @('add', 'Content')
    $r = Try-Git $main @('commit', '-m', 'test: a new Content commit')
    Check 'a Content pointer is committed through the hooks' ($r.Code -eq 0) $r.Text
    Test-Push 'main before its Content commit' $false '(?i)submodule' 'origin' 'main' 'refs/heads/main'
    $null = G "$main\Content" @('push', '-q', 'origin', 'main')
    Test-Push 'main after its Content commit' $true 'read 1 commit\(s\)' 'origin' 'main' 'refs/heads/main'

    Write-Host 'Lists'
    $away = Join-Path $Root 'lists-away'
    Move-Item -LiteralPath $lists -Destination $away
    Test-Commit 'a commit without the lists' $true 'warning: words\.txt and noreply\.txt missing' { Write-Text "$main\docs\other.md" "other`n" }
    Test-Commit 'a .wav without the lists' $false 'a \.wav file' { Write-Text "$main\docs\a.wav" 'a' }
    $next = New-Commit 'main' 'docs\note.md' "next`n"
    Test-Push 'an upload without the lists' $false 'the lists: words\.txt and noreply\.txt missing' 'origin' $next 'refs/heads/main'
    Move-Item -LiteralPath $away -Destination $lists
    $words = Read-BFUtf8 "$lists\words.txt"
    Write-Text "$lists\words.txt" ($words + "regex:(`r`n")
    Test-Push 'an upload with a broken expression in the list' $false 'line 7 of words\.txt is not a usable expression' 'origin' $next 'refs/heads/main'
    Write-Text "$lists\words.txt" $words
    Test-Push 'the same upload with the lists' $true '' 'origin' $next 'refs/heads/main'

    Write-Host 'Page'
    # A branch without the Tools folder, checked out in another worktree.
    $null = G $main @('worktree', 'add', '-q', '--detach', $page, $first)
    $null = G $page @('checkout', '-q', '--orphan', 'page')
    $null = G $page @('rm', '-rqf', '--cached', '.')
    Get-ChildItem -LiteralPath $page -Force | Where-Object { $_.Name -ne '.git' } | Remove-Item -Recurse -Force
    Write-Text "$page\index.html" "<p>a page</p>`n"
    $null = G $page @('add', '-A')
    $r = Try-Git $page @('commit', '-m', 'feat: a page')
    Check 'a first commit on the page branch passes, and that branch has no hooks of its own' ($r.Code -eq 0 -and -not (Test-Path -LiteralPath "$page\Tools")) $r.Text
    Test-Commit 'a page with a blocked word' $false 'index\.html:1: ' { Write-Text "$page\index.html" "<p>$word</p>`n" } -Repo $page
    Test-Commit 'a picture and a film in a folder of the page' $true '' { Write-Bytes "$page\media\a.png" (New-Png); Write-Bytes "$page\media\a.mp4" ([byte[]](0, 0, 0, 1)) } -Repo $page
    Test-Commit 'a script of a kind that the page does not hold' $false 'the page branch does not hold' { Write-Text "$page\a.ps1" "a`n" } -Repo $page
    Test-Push 'the page branch' $true 'for refs/heads/page' 'origin' 'page' 'refs/heads/page'
    Test-Push 'the main tree as the page branch' $false 'Tools/SessionStart\.ps1: the page branch does not hold' 'empty' $second 'refs/heads/page' @('--recurse-submodules=no')
    Test-Push 'deleting a branch on the remote' $true '' 'origin' '' 'refs/heads/page'

    Write-Host 'Tree'
    $r = Tool 'Check-PublicGuard' @('-Repo', $main, '-Tree', $first)
    Check 'a clean tree passes' ($r.Code -eq 0) $r.Text
    $r = Tool 'Check-PublicGuard' @('-Repo', $main, '-Tree', $dirty)
    Check 'a tree with a blocked word is blocked' ($r.Code -eq 1 -and $r.Text -match 'Source/Old\.cpp:2: ') $r.Text
    Test-Private 'the tree check' $r
    $r = Tool 'Check-PublicGuard' @('-Repo', $main, '-Tree', 'page', '-Page')
    Check 'the page tree passes by the rules of the page branch' ($r.Code -eq 0) $r.Text
    Check 'two inputs at once are refused (exit 2)' ((Tool 'Check-PublicGuard' @('-Staged', '-Push')).Code -eq 2)
    Write-Text $messageFile "docs: $korean`n"
    $r = Tool 'Check-PublicGuard' @('-Repo', $main, '-MessageFile', $messageFile)
    Check 'a message file with the Korean word is blocked' ($r.Code -eq 1 -and $r.Text -match 'line 1: it holds the word of line 4 ') $r.Text

    Write-Host 'Utf8Console'
    # The hooks run Windows PowerShell. In such a console it puts a byte order mark into the input of the programs that it starts.
    $withAddress = New-Png (New-Chunk 'tEXt' (Get-Ascii "Author`0$bad"))
    $picture = New-Commit $next 'docs\a.png' (New-Png)
    $film = New-Commit $picture 'docs\a.mp4' ([byte[]](0, 0, 0, 1))
    $named = New-Commit $film 'docs\b.png' $withAddress
    $checkTree = { param([string]$Commit) Run 'powershell.exe' @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', "$main\Tools\Check-PublicGuard.ps1", '-Repo', $main, '-Tree', $Commit) }
    $script:utf8Console = $true
    try {
        $r = Run 'powershell.exe' @('-NoProfile', '-Command', '[Console]::InputEncoding.GetPreamble().Length')
        Check 'Windows PowerShell sees an input encoding with a byte order mark' ($r.Text -eq '3') $r.Text
        Test-Commit 'a real .png and an .mp4' $true '^(?s:(?!Public guard).)*$' { Write-Bytes "$main\docs\a.png" (New-Png); Write-Bytes "$main\docs\a.mp4" ([byte[]](0, 0, 0, 1)) }
        Test-Commit 'a .png with an e-mail address' $false 'metadata holds an e-mail address' { Write-Bytes "$main\docs\a.png" $withAddress }
        Test-Push 'an upload with a .png and an .mp4' $true 'read 2 commit\(s\)' 'origin' $film 'refs/heads/main'
        Test-Push 'an upload with a .png with an e-mail address' $false 'docs/b\.png: .*metadata holds an e-mail address' 'origin' $named 'refs/heads/main'
        $r = & $checkTree $film
        Check 'a tree with a .png and an .mp4 passes' ($r.Code -eq 0 -and -not $r.Text) $r.Text
        $r = & $checkTree $named
        Check 'a tree with a .png with an e-mail address is blocked' ($r.Code -eq 1 -and $r.Text -match 'docs/b\.png: .*metadata holds an e-mail address') $r.Text
        Test-Private 'the tree check of a picture' $r
    } finally { $script:utf8Console = $false }

    Write-Host 'SessionStart'
    $env:CLAUDE_PROJECT_DIR = $main
    $line = { $s = Tool 'SessionStart' @(); [pscustomobject]@{ Code = $s.Code; Text = (@($s.Text -split "`n" | Where-Object { $_ -match 'public guard' }) -join "`n") } }
    $r = & $line
    Check 'a Content clone without the address is named in one line (exit 0)' ($r.Code -eq 0 -and @($r.Text -split "`n").Count -eq 1 -and $r.Text -match 'the noreply address is not set in [^,]*\\Content$' -and $r.Text -notmatch 'hooks are not set') $r.Text
    $null = G "$main\Content" @('config', 'user.email', $good)
    $r = & $line
    Check 'with the hooks and the addresses it says nothing (exit 0)' ($r.Code -eq 0 -and -not $r.Text) $r.Text
    $null = G $main @('config', '--unset', 'core.hooksPath')
    $r = & $line
    Check 'without the hooks it says so in one line (exit 0)' ($r.Code -eq 0 -and @($r.Text -split "`n").Count -eq 1 -and $r.Text -match 'the Git hooks are not set' -and $r.Text -notmatch 'noreply address') $r.Text
    $null = G $main @('config', '--unset', 'user.email')
    $r = & $line
    Check 'without both it says both in one line (exit 0)' ($r.Code -eq 0 -and @($r.Text -split "`n").Count -eq 1 -and $r.Text -match 'hooks are not set; the noreply address is not set in ') $r.Text
    Test-Private 'the session start' $r
    if (-not $Keep -and $script:failures -eq 0) { Remove-Item -LiteralPath $Root -Recurse -Force }
} catch {
    Check 'the script ran to its end' $false ("{0}`n{1}" -f $_.Exception.Message, $_.ScriptStackTrace)
} finally {
    foreach ($n in $names) { Set-EnvValue $n $saved[$n] }
}
Write-Host ''
Write-Host ("{0} check(s), {1} failed, {2:N0} s" -f $script:checks, $script:failures, $clock.Elapsed.TotalSeconds)
if ($script:failures -gt 0) { exit 1 }
exit 0
