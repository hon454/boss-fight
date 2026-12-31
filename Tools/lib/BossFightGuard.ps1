# The public guard: what may stand in the public repository. Check-PublicGuard.ps1, the Git hooks in Tools\Hooks, Merge-Item.ps1
# and SessionStart.ps1 use it. Dot-source this file: . "$PSScriptRoot\lib\BossFightGuard.ps1"
# Works on Windows PowerShell 5.1 and PowerShell 7. Keep this file ASCII.
#
# The blocked words are private, so they stand in <Shared>\Private\PublicGuard\ and never here (Read-BFGuardList). A finding
# names the file, the line and the line of words.txt. It never shows the word or an e-mail address.

. (Join-Path $PSScriptRoot 'BossFightTools.ps1')

$script:BFZeroCommit = '0' * 40
$script:BFEmptyTree = '4b825dc642cb6eb9a060e54bf8d69288fbee4904'
$script:BFPointerStart = 'version https://git-lfs.github.com/spec/'
$script:BFPointerFinding = 'it is a Git LFS pointer, not the file'

# Assets, sounds and 3D sources are in the private Content repository or in the shared folder.
$script:BFGuardAssets = @('uasset', 'umap', 'ubulk', 'uexp', 'uptnl', 'fbx', 'blend', 'blend1', 'wav', 'mp3', 'ogg', 'oga', 'opus', 'flac', 'aif', 'aiff', 'm4a', 'aac', 'wma', 'bnk', 'wem')
$script:BFGuardImages = @('png', 'jpg', 'jpeg', 'gif', 'webp')
$script:BFGuardBinary = $script:BFGuardImages + @('mp4', 'webm', 'avif', 'ico', 'woff', 'woff2')

# The files the two public branches may hold. Folder -> extensions, '' for a file without one. main has fixed names in its root.
$script:BFGuardMainFolders = [ordered]@{
    '.claude/'             = @('md', 'json', 'ps1', 'py', 'sh', 'html')
    '.github/'             = @('md', 'yml', 'yaml')
    'Build/'               = @('cs', 'csproj', 'md')
    'Config/'              = @('ini')
    'Source/'              = @('cpp', 'h', 'cs', 'md')
    'SourceArt/Authoring/' = @('py', 'hlsl', 'json', 'txt', 'md')
    'Tools/Hooks/'         = @('')
    'Tools/'               = @('ps1', 'md', 'json')
    'docs/'                = @('md', 'json', 'svg', 'html', 'mp4', 'webm') + $script:BFGuardImages
}
$script:BFGuardMainFiles = @('.gitattributes', '.gitignore', '.gitmodules', '.editorconfig', '.vsconfig', '.mcp.json.example', 'AGENTS.md', 'CLAUDE.md', 'README.md', 'LICENSE', 'BossFight.uproject')
# The page branch is a web page. Its folders are free.
$script:BFGuardPageExtensions = @('html', 'css', 'js', 'mjs', 'json', 'svg', 'xml', 'txt', 'md', 'webmanifest') + $script:BFGuardBinary
$script:BFGuardPageFiles = @('.nojekyll', 'CNAME', 'LICENSE', '.gitattributes', '.gitignore')

function Get-BFGuardFolder { return (Join-Path (Get-BFSharedRoot) 'Private\PublicGuard') }

function Read-BFGuardList {
    # The private lists. All are UTF-8 text with one entry a line. An empty line and a line that starts with '#' do not count.
    #   words.txt       What must not appear. Letter case does not count. A plain line is the text itself. A line that starts with
    #                   'regex:' is a .NET regular expression, matched within one line, without references to its own groups.
    #   exceptions.txt  Texts that are taken out of a line before it is searched (exact, letter case counts). It may be missing.
    #   noreply.txt     The one e-mail address of every author and committer.
    # Missing names the files that are missing or empty. Problems names lines that cannot be used.
    $folder = Get-BFGuardFolder
    $list = [pscustomobject]@{ Folder = $folder; Missing = @(); Problems = @(); Words = @(); Any = $null; Exceptions = @(); Address = $null }
    $read = {
        param([string]$Name)
        $file = Join-Path $folder $Name
        if (-not (Test-Path -LiteralPath $file -PathType Leaf)) { return }
        $number = 0
        foreach ($line in ((Read-BFUtf8 $file).TrimStart([char]0xFEFF) -split "`r?`n")) {
            $number++
            if ($line.Trim() -and -not $line.StartsWith('#', [StringComparison]::Ordinal)) { [pscustomobject]@{ Line = $number; Text = $line.Trim().Normalize() } }
        }
    }
    $options = [System.Text.RegularExpressions.RegexOptions]'IgnoreCase, CultureInvariant'
    $patterns = @()
    foreach ($e in @(& $read 'words.txt')) {
        $pattern = if ($e.Text.StartsWith('regex:', [StringComparison]::Ordinal)) { $e.Text.Substring(6).Trim() } else { [regex]::Escape($e.Text) }
        try {
            if ($e.Text.StartsWith('regex:', [StringComparison]::Ordinal) -and $pattern -match '\\[1-9]|\\k|\(\?\(') { throw 'group reference' }
            $regex = New-Object System.Text.RegularExpressions.Regex $pattern, $options
            if ($regex.IsMatch('')) { throw 'matches an empty line' }
            $list.Words += [pscustomobject]@{ Line = $e.Line; Regex = $regex }
            $patterns += "(?:$pattern)"
        } catch { $list.Problems += ("line {0} of words.txt is not a usable expression" -f $e.Line) }
    }
    # One expression for all words: most lines have none, and then one search is enough.
    if ($patterns.Count -gt 0) { $list.Any = New-Object System.Text.RegularExpressions.Regex ($patterns -join '|'), $options }
    elseif ($list.Problems.Count -eq 0) { $list.Missing += 'words.txt' }
    $list.Exceptions = @(& $read 'exceptions.txt' | ForEach-Object { $_.Text })
    $address = @(& $read 'noreply.txt')
    if ($address.Count -eq 0) { $list.Missing += 'noreply.txt' }
    elseif ($address.Count -gt 1 -or $address[0].Text -notmatch '^[^@\s]+@[^@\s]+$') { $list.Problems += 'noreply.txt must hold one e-mail address' }
    else { $list.Address = $address[0].Text }
    return $list
}

function Find-BFGuardWord {
    # The line of words.txt whose word is in the text, or 0.
    param($List, [string]$Text)
    if ($null -eq $List.Any) { return 0 }
    if (-not $Text.IsNormalized()) { $Text = $Text.Normalize() }
    if (-not $List.Any.IsMatch($Text)) { return 0 }
    # The mark keeps the parts beside an exception from growing together into a word.
    foreach ($x in $List.Exceptions) { $Text = $Text.Replace($x, [string][char]0xFFFC) }
    foreach ($w in $List.Words) { if ($w.Regex.IsMatch($Text)) { return $w.Line } }
    return 0
}

function New-BFGuardReport($List) { return [pscustomobject]@{ Findings = (New-Object System.Collections.ArrayList); Seen = @{}; Any = $List.Any } }
function Add-BFGuardFinding {
    param($Report, [string]$Where, [string]$What)
    # A path or a ref can hold a word itself.
    if ($Report.Any) { $Where = $Report.Any.Replace($Where.Normalize(), '***') }
    $text = "{0}: {1}" -f $Where, $What
    if ($Report.Seen.ContainsKey($text)) { return }
    $Report.Seen[$text] = $true
    [void]$Report.Findings.Add($text)
}

function Start-BFGuardGit {
    # Git with its output as a raw stream. Invoke-BFGit collects lines and splits them at a lone carriage return too.
    param([string]$Repo, [string]$Arguments, [switch]$Talk)
    $info = New-Object System.Diagnostics.ProcessStartInfo
    $info.FileName = 'git'
    $info.Arguments = "-c core.quotepath=false -c log.showSignature=false -c log.showRoot=true --no-replace-objects $Arguments"
    $info.WorkingDirectory = $Repo
    $info.UseShellExecute = $false
    $info.CreateNoWindow = $true
    $info.RedirectStandardOutput = $true
    $info.RedirectStandardInput = [bool]$Talk
    $info.StandardOutputEncoding = $script:BFUtf8NoBom
    return [System.Diagnostics.Process]::Start($info)
}

function Start-BFGuardCat([string]$Repo) {
    # A 'git cat-file --batch' for Read-BFGuardBlob. In a UTF-8 console .NET Framework writes a byte order mark into the input as
    # soon as the process starts, and git would take it for a part of the first name. An empty first line uses the mark up; git
    # answers it with one line, "missing". The console itself is not changed: others share it, and a hook may have none.
    $cat = Start-BFGuardGit $Repo 'cat-file --batch' -Talk
    $null = Send-BFGuardLine $cat ''
    return $cat
}

function Send-BFGuardLine($Cat, [string]$Text) {
    # Sends one line to 'git cat-file --batch' and returns the first line of the answer.
    $request = [System.Text.Encoding]::ASCII.GetBytes("$Text`n")
    $Cat.StandardInput.BaseStream.Write($request, 0, $request.Length)
    $Cat.StandardInput.BaseStream.Flush()
    $head = New-Object System.Text.StringBuilder
    while (($b = $Cat.StandardOutput.BaseStream.ReadByte()) -ne 10) {
        if ($b -lt 0) { throw 'git cat-file ended early.' }
        [void]$head.Append([char]$b)
    }
    return $head.ToString()
}

function Read-BFGuardBlob {
    # The bytes of a blob, or $null when it is not here. $Cat comes from Start-BFGuardCat.
    param($Cat, [string]$Oid)
    $words = (Send-BFGuardLine $Cat $Oid).Split(' ')
    if ($words.Count -ne 3) { return $null }
    $stream = $Cat.StandardOutput.BaseStream
    $size = [int]$words[2]
    $bytes = New-Object byte[] $size
    $at = 0
    while ($at -lt $size) {
        $n = $stream.Read($bytes, $at, $size - $at)
        if ($n -le 0) { throw 'git cat-file ended early.' }
        $at += $n
    }
    [void]$stream.ReadByte()   # The line end after the blob.
    return , $bytes
}

function Get-BFGuardUInt([byte[]]$Bytes, [int]$At, [int]$Size, [switch]$Little) {
    if ($At -lt 0 -or $At + $Size -gt $Bytes.Length) { return 0 }
    [long]$value = 0
    for ($i = 0; $i -lt $Size; $i++) { $value = $value * 256 + $Bytes[$At + $(if ($Little) { $Size - 1 - $i } else { $i })] }
    return $value
}

function Get-BFGuardExifTags([byte[]]$Exif) {
    # The tags of the first directory and of the Exif directory below it.
    if ($Exif.Length -gt 6 -and $Exif[0] -eq 0x45 -and $Exif[4] -eq 0) { $Exif = $Exif[6..($Exif.Length - 1)] }   # "Exif", 0, 0
    if ($Exif.Length -lt 8) { return @() }
    $little = ($Exif[0] -eq 0x49)
    $tags = @()
    $directories = @((Get-BFGuardUInt $Exif 4 4 -Little:$little))
    for ($d = 0; $d -lt $directories.Count -and $d -lt 2; $d++) {
        $start = [int]$directories[$d]
        $count = [int](Get-BFGuardUInt $Exif $start 2 -Little:$little)
        for ($i = 0; $i -lt $count -and $start + 14 + 12 * $i -le $Exif.Length; $i++) {
            $tag = [int](Get-BFGuardUInt $Exif ($start + 2 + 12 * $i) 2 -Little:$little)
            $tags += $tag
            if ($tag -eq 0x8769) { $directories += (Get-BFGuardUInt $Exif ($start + 10 + 12 * $i) 4 -Little:$little) }
        }
    }
    return $tags
}

function Get-BFGuardImageData([byte[]]$Bytes) {
    # The metadata of a PNG, JPEG, WebP or GIF: Text and the Exif blocks. The C2PA manifest (caBX in a PNG, APP11 in a JPEG, C2PA in
    # a WebP) is left out: it says how a picture was made, and it may stay.
    $parts = New-Object System.Collections.ArrayList
    $exif = New-Object System.Collections.ArrayList
    $take = { param([int]$From, [int]$Count) $part = New-Object byte[] ([Math]::Max(0, [Math]::Min($Count, $Bytes.Length - $From))); [Array]::Copy($Bytes, $From, $part, 0, $part.Length); return , $part }
    $name = { param([int]$From) if ($From + 4 -le $Bytes.Length) { [System.Text.Encoding]::ASCII.GetString($Bytes, $From, 4) } }
    if ($Bytes.Length -gt 8 -and $Bytes[0] -eq 0x89 -and $Bytes[1] -eq 0x50) {
        $at = 8
        while ($at + 12 -le $Bytes.Length) {
            $size = [int](Get-BFGuardUInt $Bytes $at 4)
            $type = & $name ($at + 4)
            if ('tEXt', 'zTXt', 'iTXt', 'eXIf' -ccontains $type) {
                $data = & $take ($at + 8) $size
                if ($type -ceq 'eXIf') { [void]$exif.Add($data) }
                [void]$parts.Add($data)
                # A packed text: keyword, 0, then the zlib data after one byte (zTXt), or after two bytes and two names (iTXt).
                $zero = [Array]::IndexOf($data, [byte]0)
                $packed = -1
                if ($type -ceq 'zTXt') { $packed = $zero + 2 }
                elseif ($type -ceq 'iTXt' -and $zero -ge 0 -and $zero + 1 -lt $data.Length -and $data[$zero + 1] -eq 1) {
                    $packed = [Array]::IndexOf($data, [byte]0, [Array]::IndexOf($data, [byte]0, $zero + 3) + 1) + 1
                }
                if ($zero -ge 0 -and $packed -gt 0) {
                    $source = New-Object System.IO.MemoryStream (, $data)
                    $source.Position = $packed + 2
                    $target = New-Object System.IO.MemoryStream
                    (New-Object System.IO.Compression.DeflateStream $source, ([System.IO.Compression.CompressionMode]::Decompress)).CopyTo($target)
                    [void]$parts.Add($target.ToArray())
                }
            }
            $at += 12 + $size
        }
    } elseif ($Bytes.Length -gt 4 -and $Bytes[0] -eq 0xFF -and $Bytes[1] -eq 0xD8) {
        $at = 2
        while ($at + 4 -le $Bytes.Length -and $Bytes[$at] -eq 0xFF -and $Bytes[$at + 1] -ne 0xDA) {
            $size = [int](Get-BFGuardUInt $Bytes ($at + 2) 2)
            if (0xE1, 0xED, 0xFE -contains $Bytes[$at + 1]) {   # Exif and XMP, Photoshop, comment
                $data = & $take ($at + 4) ($size - 2)
                if ($Bytes[$at + 1] -eq 0xE1 -and $data.Length -gt 6 -and $data[0] -eq 0x45) { [void]$exif.Add($data) }
                [void]$parts.Add($data)
            }
            $at += 2 + $size
        }
    } elseif ($Bytes.Length -gt 16 -and (& $name 0) -ceq 'RIFF' -and (& $name 8) -ceq 'WEBP') {
        $at = 12
        while ($at + 8 -le $Bytes.Length) {
            $size = [int](Get-BFGuardUInt $Bytes ($at + 4) 4 -Little)
            $type = & $name $at
            if ('EXIF', 'XMP ' -ccontains $type) {
                $data = & $take ($at + 8) $size
                if ($type -ceq 'EXIF') { [void]$exif.Add($data) }
                [void]$parts.Add($data)
            }
            $at += 8 + $size + ($size % 2)
        }
    } elseif ($Bytes.Length -gt 13 -and (& $name 0) -ceq 'GIF8') {
        $at = 13 + $(if ($Bytes[10] -band 0x80) { 3 * [Math]::Pow(2, ($Bytes[10] -band 7) + 1) } else { 0 })
        while ($at + 2 -le $Bytes.Length -and $Bytes[$at] -ne 0x3B) {
            $keep = $false
            if ($Bytes[$at] -eq 0x21) { $keep = (0xFE, 0xFF -contains $Bytes[$at + 1]); $at += 2 }   # comment, application (XMP)
            else { $at += 11 + $(if ($Bytes[$at + 9] -band 0x80) { 3 * [Math]::Pow(2, ($Bytes[$at + 9] -band 7) + 1) } else { 0 }) }
            $data = New-Object System.IO.MemoryStream
            while ($at -lt $Bytes.Length -and $Bytes[$at] -ne 0) {
                if ($keep) { $data.Write($Bytes, $at + 1, [Math]::Min($Bytes[$at], $Bytes.Length - $at - 1)) }
                $at += 1 + $Bytes[$at]
            }
            $at++
            if ($keep) { [void]$parts.Add($data.ToArray()) }
        }
    }
    # UTF-16 text (the Windows tags of Exif) reads as UTF-8 once its zeros are gone.
    $text = ($parts | ForEach-Object { $t = $script:BFUtf8NoBom.GetString($_); $t; $t.Replace([string][char]0, '') }) -join "`n"
    return [pscustomobject]@{ Text = $text; Tags = @($exif | ForEach-Object { Get-BFGuardExifTags $_ }) }
}

function Test-BFGuardImage {
    # Personal data and generation IDs in the metadata of a picture.
    param($Report, $List, [string]$Where, [byte[]]$Bytes)
    try { $data = Get-BFGuardImageData $Bytes } catch { Add-BFGuardFinding $Report $Where 'the metadata of the picture could not be read'; return }
    $names = @{ 0x8825 = 'a place (GPS)'; 0x013B = 'an artist'; 0x9C9D = 'an author'; 0xA430 = 'a camera owner'; 0xA431 = 'a camera serial number' }
    foreach ($t in $data.Tags) { if ($names.ContainsKey($t)) { Add-BFGuardFinding $Report $Where ("the picture's metadata holds {0}" -f $names[$t]) } }
    if ($data.Text -match '[A-Za-z0-9._%+-]+@[A-Za-z0-9-]+(\.[A-Za-z0-9-]+)*\.[A-Za-z]{2,}') { Add-BFGuardFinding $Report $Where "the picture's metadata holds an e-mail address" }
    if ($data.Text -match '[A-Za-z]:[\\/]+Users[\\/]|/(home|Users)/[^/\s]') { Add-BFGuardFinding $Report $Where "the picture's metadata holds the path of a user folder" }
    # The IDs that image editors give a file (xmp.did, xmp.iid, uuid) name no person and no request.
    if ($data.Text -match '(?i)\b(generation|request|job|session|conversation|task)[ _-]?id\b|(?<![:.\w-])[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}\b') { Add-BFGuardFinding $Report $Where "the picture's metadata holds a generation ID" }
    foreach ($l in ($data.Text -split "[`r`n]+")) {
        $word = Find-BFGuardWord $List $l
        if ($word) { Add-BFGuardFinding $Report $Where ("the picture's metadata holds the word of line {0} of words.txt" -f $word) }
    }
}

function Test-BFGuardPath {
    # May the public branch hold a file with this path? Returns the reason, or $null.
    param([string]$Path, [string]$Mode, [string]$Kind)
    $leaf = $Path.Substring($Path.LastIndexOf([char]'/') + 1)
    $dot = $leaf.LastIndexOf([char]'.')
    $extension = if ($dot -ge 0) { $leaf.Substring($dot + 1).ToLowerInvariant() } else { '' }
    if ($Mode -eq '160000') { if ($Kind -eq 'main' -and $Path -ceq 'Content') { return $null }; return 'a submodule may only be Content on main' }
    if ($Mode -eq '120000') { return 'a symbolic link may not be public' }
    if ($script:BFGuardAssets -contains $extension) { return "a .$extension file belongs in Content or in the shared folder" }
    if ($Kind -eq 'page') {
        if ($script:BFGuardPageFiles -ccontains $leaf -or $script:BFGuardPageExtensions -contains $extension) { return $null }
        return 'the page branch does not hold files of this kind'
    }
    if ($script:BFGuardMainFiles -ccontains $Path) { return $null }
    foreach ($f in $script:BFGuardMainFolders.Keys) {
        if (-not $Path.StartsWith($f, [StringComparison]::Ordinal)) { continue }
        if ($script:BFGuardMainFolders[$f] -contains $extension) { return $null }
        return "$f does not hold files of this kind"
    }
    return 'it is in no folder that main may hold'
}

function ConvertFrom-BFGuardPath([string]$Text) {
    # Git puts a path with a quote, a backslash or a control character in quotes.
    if ($Text.Length -lt 2 -or $Text[0] -ne '"') { return $Text.TrimEnd("`t") }
    return [regex]::Replace($Text.Substring(1, $Text.LastIndexOf([char]'"') - 1), '\\(.)', '$1')
}

function Test-BFGuardDiff {
    # Checks what a diff adds: the lines, the paths, the kinds of file, LFS pointers and the metadata of pictures. $Arguments is
    # the git command, for example 'diff --cached'. With git log and the format %x00%H it reads many commits in one run.
    # -PlainContent is for a repository that still has Content as a plain folder: its assets are where they belong.
    param($Report, $List, [string]$Repo, [string]$Arguments, [string]$Kind = 'main', [string]$Label = '', [switch]$PlainContent)
    $git = Start-BFGuardGit $Repo ("$Arguments --raw -p -U0 -M --full-index --no-abbrev --no-color --no-ext-diff --no-textconv --ignore-submodules=none --submodule=short --src-prefix=a/ --dst-prefix=b/ --inter-hunk-context=0")
    $files = New-Object System.Collections.ArrayList
    $path = ''; $old = 0; $new = 0; $number = 0; $rest = ''
    $any = $List.Any
    $buffer = New-Object char[] 1048576
    do {
        $n = $git.StandardOutput.Read($buffer, 0, $buffer.Length)
        $lines = ($rest + $(if ($n -gt 0) { New-Object string $buffer, 0, $n } else { '' })).Split([char]10)
        $last = $lines.Length - 1
        if ($n -gt 0) { $rest = $lines[$last]; $last-- } else { $rest = '' }
        for ($i = 0; $i -le $last; $i++) {
            $line = $lines[$i]
            if ($old -gt 0 -or $new -gt 0) {
                # In a hunk: exactly as many lines as its head says, so no line of a file is taken for a head.
                if ($line.Length -eq 0) { continue }
                switch ($line[0]) {
                    '-' { $old-- }
                    '+' {
                        $new--
                        if ($PlainContent -and $path.StartsWith('Content/', [StringComparison]::Ordinal)) { continue }
                        if ($number -eq 1 -and $line.StartsWith('+' + $script:BFPointerStart, [StringComparison]::Ordinal)) { Add-BFGuardFinding $Report ($Label + $path) $script:BFPointerFinding }
                        if ($null -ne $any) {
                            $word = Find-BFGuardWord $List $line.Substring(1)
                            if ($word) { Add-BFGuardFinding $Report ("{0}{1}:{2}" -f $Label, $path, $number) ("it holds the word of line {0} of words.txt" -f $word) }
                        }
                        $number++
                    }
                }
                continue
            }
            if ($line.Length -eq 0) { continue }
            if ($line[0] -eq '@') {
                $m = [regex]::Match($line, '^@@ -\d+(?:,(\d+))? \+(\d+)(?:,(\d+))? @@')
                if (-not $m.Success) { throw "A hunk of git was not understood: $line" }
                $old = if ($m.Groups[1].Success) { [int]$m.Groups[1].Value } else { 1 }
                $number = [int]$m.Groups[2].Value
                $new = if ($m.Groups[3].Success) { [int]$m.Groups[3].Value } else { 1 }
            } elseif ($line.StartsWith('+++ ', [StringComparison]::Ordinal)) { $path = (ConvertFrom-BFGuardPath $line.Substring(4)) -replace '^b/', '' }
            elseif ($line[0] -eq [char]0) { $Label = 'commit ' + $line.Substring(1, 10) + ' ' }
            elseif ($line[0] -eq ':') {
                $m = [regex]::Match($line, '^:\d+ (\d+) [0-9a-f]+ ([0-9a-f]+) ([A-Z])\d*\t(.+)$')
                if (-not $m.Success) { throw "A line of git was not understood: $line" }
                $status = $m.Groups[3].Value
                if ($status -ne 'D') {
                    $names = $m.Groups[4].Value.Split("`t")
                    [void]$files.Add([pscustomobject]@{ Label = $Label; Mode = $m.Groups[1].Value; Oid = $m.Groups[2].Value; Status = $status; Path = (ConvertFrom-BFGuardPath $names[$names.Length - 1]) })
                }
            } elseif ($line.StartsWith('Binary files ', [StringComparison]::Ordinal)) {
                $m = [regex]::Match($line, ' and ("?b/.+) differ$')
                if ($m.Success) {
                    $binary = (ConvertFrom-BFGuardPath $m.Groups[1].Value) -replace '^b/', ''
                    # Other rules look at the pictures. A text that git takes for binary (UTF-16) would pass unread.
                    if ($script:BFGuardBinary -notcontains ($binary -replace '^.*\.', '') -and -not ($PlainContent -and $binary.StartsWith('Content/', [StringComparison]::Ordinal))) { Add-BFGuardFinding $Report ($Label + $binary) 'git takes it for a binary file, so its text cannot be checked. Save it as UTF-8' }
                }
            }
        }
    } while ($n -gt 0)
    $git.WaitForExit()
    if ($git.ExitCode -ne 0) { throw ("git {0} failed (exit {1})" -f $Arguments, $git.ExitCode) }
    if ($files.Count -eq 0) { return }

    $cat = $null
    try {
        foreach ($f in $files) {
            if ($PlainContent -and $f.Path.StartsWith('Content/', [StringComparison]::Ordinal)) { continue }
            $where = $f.Label + $f.Path
            $why = Test-BFGuardPath $f.Path $f.Mode $Kind
            if ($why) { Add-BFGuardFinding $Report $where $why }
            if ($f.Status -ne 'M' -and $f.Status -ne 'T') {
                $word = Find-BFGuardWord $List $f.Path
                if ($word) { Add-BFGuardFinding $Report $where ("its path holds the word of line {0} of words.txt" -f $word) }
            }
            $extension = ($f.Path -replace '^.*\.', '')
            # Only the binary kinds are read whole. The first line of a new text shows a pointer above; a changed pointer has the same first line.
            if ($why -or $f.Mode -eq '160000' -or $script:BFGuardBinary -notcontains $extension -or $Report.Seen.ContainsKey("blob $($f.Oid)")) { continue }
            $Report.Seen["blob $($f.Oid)"] = $true
            if (-not $cat) { $cat = Start-BFGuardCat $Repo }
            $bytes = Read-BFGuardBlob $cat $f.Oid
            if ($null -eq $bytes) { throw "git does not have the blob of $where." }
            if ($bytes.Length -lt 1024 -and [System.Text.Encoding]::ASCII.GetString($bytes).StartsWith($script:BFPointerStart, [StringComparison]::Ordinal)) {
                Add-BFGuardFinding $Report $where $script:BFPointerFinding
            } elseif ($script:BFGuardImages -contains $extension) { Test-BFGuardImage $Report $List $where $bytes }
        }
    } finally { if ($cat) { $cat.StandardInput.Close(); $cat.WaitForExit() } }
}

function Test-BFGuardMessage {
    # A commit message. git commit -v puts the diff below a line of scissors; that part is not in the commit.
    param($Report, $List, [string]$Text, [string]$Where = 'the commit message')
    $number = 0
    foreach ($line in ($Text -split "`n")) {
        $number++
        if ($line -match '^# -+ >8 -+') { return }
        $word = Find-BFGuardWord $List $line
        if ($word) { Add-BFGuardFinding $Report "$Where, line $number" ("it holds the word of line {0} of words.txt" -f $word) }
    }
}

function Test-BFGuardIdentity {
    # The author and the committer of the commit that git is about to make.
    param($Report, $List, [string]$Repo)
    if (-not $List.Address) { return }
    foreach ($who in 'author', 'committer') {
        $line = @(Invoke-BFGit -Repo $Repo -GitArgs @('var', ('GIT_{0}_IDENT' -f $who.ToUpperInvariant())) -AllowFail) -join ''
        if ($global:BFLastGitExit -ne 0 -or [regex]::Match($line, '<([^<>]*)> \d+ [+-]\d+$').Groups[1].Value -cne $List.Address) {
            Add-BFGuardFinding $Report "the $who" 'the e-mail address is not the one in noreply.txt (Tools\Set-ContentConfig.ps1 -NoReply sets it)'
        }
    }
}

function Test-BFGuardCommits {
    # Every commit that an upload adds, and the whole tree of the last one. $Since is what the remote has, or empty for a new branch.
    param($Report, $List, [string]$Repo, [string]$Tip, [string]$Since, [string]$Kind)
    $range = $Tip + $(if ($Since) { " ^$Since" })
    $git = Start-BFGuardGit $Repo "log --no-color --no-notes --no-mailmap --encoding=UTF-8 --format=%x01%H%x00%ae%x00%ce%x00%an%x00%cn%x00%B%x00 $range"
    $text = $git.StandardOutput.ReadToEnd()
    $git.WaitForExit()
    if ($git.ExitCode -ne 0) { throw "git log failed for $Tip (exit $($git.ExitCode))" }
    $fields = $text.Split([char]0)
    for ($i = 0; $i + 5 -lt $fields.Length; $i += 6) {
        $commit = 'commit ' + $fields[$i].TrimStart([char]10, [char]1).Substring(0, 10)
        if ($List.Address) {
            if ($fields[$i + 1] -cne $List.Address) { Add-BFGuardFinding $Report $commit "the author's e-mail address is not the one in noreply.txt" }
            if ($fields[$i + 2] -cne $List.Address) { Add-BFGuardFinding $Report $commit "the committer's e-mail address is not the one in noreply.txt" }
        }
        foreach ($n in 3, 4) { $word = Find-BFGuardWord $List $fields[$i + $n]; if ($word) { Add-BFGuardFinding $Report $commit ("a name holds the word of line {0} of words.txt" -f $word) } }
        Test-BFGuardMessage $Report $List $fields[$i + 5] "$commit, message"
    }
    Test-BFGuardDiff $Report $List $Repo "log --no-notes --diff-merges=first-parent --format=%x00%H $range" -Kind $Kind
    Test-BFGuardTree $Report $List $Repo $Tip $Kind
    return [int](($fields.Length - 1) / 6)
}

function Test-BFGuardTree {
    # Every file of a commit.
    param($Report, $List, [string]$Repo, [string]$Commit, [string]$Kind)
    Test-BFGuardDiff $Report $List $Repo "diff $($script:BFEmptyTree) $Commit" -Kind $Kind -Label ("tree of {0} " -f (Format-BFGuardHash $Commit))
}

function Format-BFGuardHash([string]$Commit) { if ($Commit -match '^[0-9a-f]{40}$') { return $Commit.Substring(0, 10) }; return $Commit }

function Write-BFGuardFindings {
    # Prints the findings to the error stream.
    param($Report, [int]$Most = 40)
    foreach ($f in ($Report.Findings | Select-Object -First $Most)) { [Console]::Error.WriteLine('  BLOCKED  ' + $f) }
    if ($Report.Findings.Count -gt $Most) { [Console]::Error.WriteLine(("  ... and {0} more" -f ($Report.Findings.Count - $Most))) }
}

function Get-BFGuardListNote($List) {
    # What is missing from the lists or wrong in them, in one line, or $null.
    $parts = @()
    if ($List.Missing.Count -gt 0) { $parts += ("{0} missing or empty" -f ($List.Missing -join ' and ')) }
    if ($List.Problems.Count -gt 0) { $parts += $List.Problems }
    if ($parts.Count -eq 0) { return $null }
    return ("{0} in {1}" -f ($parts -join '; '), $List.Folder)
}

function Get-BFGuardHooksPath([string]$MainWorkspace) {
    # The value of core.hooksPath: the hooks of the main workspace, as an absolute path. A relative one would name a folder that the
    # page branch does not have, and git would then run no hook without a word.
    return ((Join-Path $MainWorkspace 'Tools\Hooks') -replace '\\', '/')
}

function Get-BFGuardSetupProblems {
    # What of the setup is off, for SessionStart.ps1: the hooks, and the e-mail address in the main repository and in every Content
    # clone. Without noreply.txt any noreply address of GitHub counts.
    param($Worktrees)
    $main = $Worktrees[0].Path
    $off = @()
    $hooks = @(Invoke-BFGit -Repo $main -GitArgs @('config', '--get', 'core.hooksPath') -AllowFail) -join ''
    if (-not $hooks) { $off += 'the Git hooks are not set' }
    elseif (($hooks -replace '\\', '/').TrimEnd('/') -ine (Get-BFGuardHooksPath $main)) { $off += 'core.hooksPath is not the Tools\Hooks of the main workspace' }
    elseif (-not (Test-Path -LiteralPath (Join-Path $main 'Tools\Hooks\pre-push'))) { $off += 'Tools\Hooks of the main workspace has no hooks' }
    $address = (Read-BFGuardList).Address
    $repos = @($main) + @($Worktrees | ForEach-Object { Join-Path $_.Path 'Content' } | Where-Object { Test-Path -LiteralPath (Join-Path $_ '.git') })
    $wrong = @($repos | Where-Object {
        $email = @(Invoke-BFGit -Repo $_ -GitArgs @('config', '--get', 'user.email') -AllowFail) -join ''
        if ($address) { $email -cne $address } else { $email -notmatch '@users\.noreply\.github\.com$' }
    })
    if ($wrong.Count -gt 0) { $off += ("the noreply address is not set in {0}" -f ($wrong -join ', ')) }
    return $off
}
