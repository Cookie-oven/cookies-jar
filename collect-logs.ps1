<#
  collect-logs.ps1  -  makes one small zip of a HellForge session's text logs
  for a bug report. Run collect-logs.cmd (double-click) or:

      powershell -ExecutionPolicy Bypass -File collect-logs.ps1

  What it does:
    * takes one play session (the newest, or one you pick),
    * copies only a fixed list of text logs (no saves, no cache, no pictures,
      no crash dumps, no program files),
    * replaces personal details (Windows user name, PC name, Steam account
      numbers, network addresses, e-mail addresses) with placeholders,
    * writes HD2-logs-<date>.zip to your Desktop and lists what is inside.

  It changes nothing in HellForge and sends nothing anywhere.
#>
param(
    [string]$Install,          # HellForge folder (default: Documents\HellForge)
    [int]$Session = -1,        # 0 = newest, 1 = the one before, ... (-1 = ask)
    [string]$Out,              # folder for the zip (default: Desktop)
    [switch]$NoPause
)
$ErrorActionPreference = 'Stop'
# anything unexpected: say so and keep the window open
trap {
    Write-Host ''
    Write-Host "STOPPED by an unexpected error: $($_.Exception.Message)" -ForegroundColor Red
    Write-Host 'Please send us a picture of this window through the bug form: https://tally.so/r/bZkM5g'
    if (-not $NoPause) { [void](Read-Host 'Press Enter to close') }
    exit 1
}
$ToolVersion = '1.2'

function Stop-WithMessage([string]$msg) {
    Write-Host ''
    Write-Host "STOPPED: $msg" -ForegroundColor Red
    if (-not $NoPause) { [void](Read-Host 'Press Enter to close') }
    exit 1
}

# ---------- find HellForge ----------
$candidates = @()
if ($Install) { $candidates += $Install }
$candidates += (Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'HellForge')
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$p = $here
for ($i = 0; $i -lt 4 -and $p; $i++) { $candidates += $p; $p = Split-Path -Parent $p }
$hf = $null
foreach ($c in $candidates) {
    if ($c -and (Test-Path -LiteralPath (Join-Path $c 'logs\sessions'))) { $hf = $c; break }
}
if (-not $hf -and -not $NoPause) {
    $typed = Read-Host 'HellForge folder not found. Paste its path (the folder with HellForge.exe)'
    $typed = $typed.Trim().Trim('"')
    if ($typed -and (Test-Path -LiteralPath (Join-Path $typed 'logs\sessions'))) { $hf = $typed }
}
if (-not $hf) { Stop-WithMessage 'no HellForge folder with logs\sessions found. Start the game through HellForge once, then run this again.' }

# ---------- pick the session ----------
$sessions = @(Get-ChildItem -LiteralPath (Join-Path $hf 'logs\sessions') -Directory |
    Sort-Object LastWriteTime -Descending | Select-Object -First 8)
if ($sessions.Count -eq 0) { Stop-WithMessage 'no play sessions found yet.' }
if ($Session -lt 0) {
    if ($NoPause -or $sessions.Count -eq 1) { $Session = 0 }
    else {
        Write-Host 'Play sessions, newest first:'
        for ($i = 0; $i -lt $sessions.Count; $i++) {
            Write-Host ("  {0}  {1:yyyy-MM-dd HH:mm}" -f $i, $sessions[$i].LastWriteTime)
        }
        $ans = Read-Host 'Which one had the problem? (Enter = 0, the newest)'
        $Session = 0
        if ($ans -match '^\s*(\d+)\s*$') { $Session = [int]$Matches[1] }
    }
}
if ($Session -ge $sessions.Count) { Stop-WithMessage "there is no session number $Session." }
$src = $sessions[$Session].FullName

# ---------- the fixed list of files ----------
$rules = @(
    @{ dir = '';                        like = @('session.log','modlist.txt','result.json','session-mods.json','mod-builds.json','backend-stderr.txt','backend-stdout.txt','cli-output.txt') },
    @{ dir = 'backend';                 like = @('multiplayer.log') },      # the lobby and the co-op connection
    @{ dir = 'game';                    like = @('*.log','mod-status.tsv','hooks.tsv','soa-crash.txt','registered-items.json'); not = @('steam-cloud.log') },
    @{ dir = 'game\userdata\logs';      like = @('*.txt','*.log') },
    @{ dir = 'game\userdata\crash_data'; like = @('*.txt','*.log','*.json') }
)
$picked = @()
foreach ($r in $rules) {
    $d = $src
    if ($r.dir) { $d = Join-Path $src $r.dir }
    if (-not (Test-Path -LiteralPath $d)) { continue }
    foreach ($f in (Get-ChildItem -LiteralPath $d -File)) {
        $ok = $false
        foreach ($pat in $r.like) { if ($f.Name -like $pat) { $ok = $true } }
        if ($r.not) { foreach ($pat in $r.not) { if ($f.Name -like $pat) { $ok = $false } } }
        if ($ok) { $picked += [pscustomobject]@{ File = $f; Dir = $r.dir } }
    }
}
if ($picked.Count -eq 0) { Stop-WithMessage 'that session holds no logs.' }

# ---------- cleaning ----------
$counts = [ordered]@{ 'Windows user name' = 0; 'PC name' = 0; 'Steam account number' = 0; 'network address' = 0; 'e-mail address' = 0 }
$generic = @('user','users','admin','administrator','owner','public','default','guest','test','home','pc','desktop','windows','game','steam','local','player')
$userName = [Environment]::UserName
$pcName = [Environment]::MachineName
$rxUserPath = [regex]'(?i)([A-Z]:(?:\\\\|\\|/)Users(?:\\\\|\\|/))([^\\/"''<>|:*?\r\n]+)'
# a Steam account number as people see it, and the same number in hex (the game and HellForge write players that way)
$rxSteam = [regex]'(?i)(?<!\d)7656119\d{10}(?!\d)|(?<![0-9a-f])(?:0x)?0?1100001[0-9a-f]{8}(?![0-9a-f])'
$players = @{}
function Get-PlayerTag([string]$s) {
    # the same player gets the same tag in every file, so co-op logs still make sense
    if ($s -match '^\d{17}$') { $id = [uint64]$s } else { $id = [Convert]::ToUInt64(($s -replace '(?i)^0x', ''), 16) }
    if (-not $players.ContainsKey($id)) { $players[$id] = '<player-' + ($players.Count + 1) + '>' }
    return $players[$id]
}
$rxIp = [regex]'(?<![\d.])(\d{1,3})\.(\d{1,3})\.(\d{1,3})\.(\d{1,3})(?![\d.])'
$rxVersionWord = [regex]'(?i)(version|driver|engine|build|sdk|ver|v)\W{0,3}$'
$rxMail = [regex]'[A-Za-z0-9._%+-]+@[A-Za-z0-9-]+(?:\.[A-Za-z0-9-]+)*\.[A-Za-z]{2,}'
$rxUserWord = $null
if ($userName -and $userName.Length -ge 4 -and ($generic -notcontains $userName.ToLower())) {
    $rxUserWord = [regex]('(?i)(?<![A-Za-z0-9])' + [regex]::Escape($userName) + '(?![A-Za-z0-9])')
}
$rxPc = $null
if ($pcName -and $pcName.Length -ge 3) { $rxPc = [regex]('(?i)' + [regex]::Escape($pcName)) }

function Clean-Text([string]$t) {
    $t = $rxUserPath.Replace($t, {
        param($m)
        if ($m.Groups[2].Value -eq '<user>' -or $m.Groups[2].Value -ieq 'Public') { return $m.Value }
        $script:counts['Windows user name']++
        return $m.Groups[1].Value + '<user>'
    })
    if ($rxUserWord) {
        $t = $rxUserWord.Replace($t, { param($m) $script:counts['Windows user name']++; '<user>' })
    }
    if ($rxPc) {
        $t = $rxPc.Replace($t, { param($m) $script:counts['PC name']++; '<pc>' })
    }
    $t = $rxSteam.Replace($t, { param($m) $script:counts['Steam account number']++; Get-PlayerTag $m.Value })
    $t = $rxMail.Replace($t, { param($m) $script:counts['e-mail address']++; '<email>' })
    $t = $rxIp.Replace($t, {
        param($m)
        foreach ($g in 1..4) { if ([int]$m.Groups[$g].Value -gt 255) { return $m.Value } }
        $first = [int]$m.Groups[1].Value
        if ($first -eq 0 -or $first -eq 127) { return $m.Value }
        $before = $t.Substring([Math]::Max(0, $m.Index - 12), [Math]::Min(12, $m.Index))
        if ($rxVersionWord.IsMatch($before)) { return $m.Value }
        $script:counts['network address']++
        return '<ip>'
    })
    return $t
}

function Read-Shared([string]$path) {
    $fs = [IO.File]::Open($path, [IO.FileMode]::Open, [IO.FileAccess]::Read, [IO.FileShare]::ReadWrite)
    try {
        $sr = New-Object IO.StreamReader($fs, [Text.Encoding]::UTF8, $true)
        return $sr.ReadToEnd()
    } finally { $fs.Dispose() }
}

# ---------- copy, clean, zip ----------
$stage = Join-Path ([IO.Path]::GetTempPath()) ('hd2-logs-' + [Guid]::NewGuid().ToString('N'))
[void](New-Item -ItemType Directory -Path $stage)
$utf8 = New-Object Text.UTF8Encoding($false)
$maxChars = 3000000
$listing = @()
try {
    foreach ($item in $picked) {
        $text = Read-Shared $item.File.FullName
        $cut = ''
        if ($text.Length -gt $maxChars) {
            $text = $text.Substring(0, 500000) + "`r`n`r`n[... middle left out by collect-logs ...]`r`n`r`n" + $text.Substring($text.Length - 2000000)
            $cut = ' (middle left out)'
        }
        $text = Clean-Text $text
        $name = Clean-Text $item.File.Name
        $name = $name -replace '[<>]', '_'
        $destDir = $stage
        if ($item.Dir) { $destDir = Join-Path $stage $item.Dir }
        if (-not (Test-Path -LiteralPath $destDir)) { [void](New-Item -ItemType Directory -Path $destDir -Force) }
        [IO.File]::WriteAllText((Join-Path $destDir $name), $text, $utf8)
        $rel = $name
        if ($item.Dir) { $rel = Join-Path $item.Dir $name }
        $listing += ("{0,9:N0} KB  {1}{2}" -f [Math]::Ceiling($text.Length / 1024), $rel, $cut)
    }

    # second look: nothing personal may be left
    $left = 0
    foreach ($f in (Get-ChildItem -LiteralPath $stage -File -Recurse)) {
        $t = [IO.File]::ReadAllText($f.FullName)
        $left += $rxSteam.Matches($t).Count + $rxMail.Matches($t).Count
        if ($rxPc) { $left += $rxPc.Matches($t).Count }
        if ($rxUserWord) { $left += $rxUserWord.Matches($t).Count }
        foreach ($m in $rxUserPath.Matches($t)) { if ($m.Groups[2].Value -ne '<user>' -and $m.Groups[2].Value -ine 'Public') { $left++ } }
    }
    if ($left -gt 0) { Stop-WithMessage "$left personal detail(s) could not be removed. No zip was made. Please tell us in the bug form." }

    $report = @()
    $report += "collect-logs $ToolVersion"
    $report += ("made (UTC): {0:yyyy-MM-dd HH:mm}" -f [DateTime]::UtcNow)
    $report += "session: $($sessions[$Session].Name)  (number $Session, newest = 0)"
    $report += ("session time: {0:yyyy-MM-dd HH:mm} local" -f $sessions[$Session].LastWriteTime)
    $report += ''
    $report += 'replaced with placeholders:'
    foreach ($k in $counts.Keys) { $report += ("  {0,6}  {1}" -f $counts[$k], $k) }
    $report += ''
    $report += "files ($($listing.Count)):"
    $report += $listing
    [IO.File]::WriteAllLines((Join-Path $stage 'REPORT.txt'), $report, $utf8)

    if (-not $Out) { $Out = [Environment]::GetFolderPath('Desktop') }
    if (-not (Test-Path -LiteralPath $Out)) { [void](New-Item -ItemType Directory -Path $Out -Force) }
    $zip = Join-Path $Out ('HD2-logs-{0:yyyyMMdd-HHmm}.zip' -f (Get-Date))
    if (Test-Path -LiteralPath $zip) { Remove-Item -LiteralPath $zip -Force }
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    [IO.Compression.ZipFile]::CreateFromDirectory($stage, $zip, [IO.Compression.CompressionLevel]::Optimal, $false)
} finally {
    Remove-Item -LiteralPath $stage -Recurse -Force -ErrorAction SilentlyContinue
}

$mb = [Math]::Round((Get-Item -LiteralPath $zip).Length / 1MB, 2)
Write-Host ''
Write-Host "Done: $zip  ($mb MB, $($listing.Count) files)" -ForegroundColor Green
Write-Host 'Replaced with placeholders:'
foreach ($k in $counts.Keys) { Write-Host ("  {0,6}  {1}" -f $counts[$k], $k) }
Write-Host 'Inside the zip, REPORT.txt lists every file. Attach the zip to the bug form.'
if ($mb -gt 9.5) { Write-Host 'Note: the zip is over the form limit of 10 MB. Tell us in the form and we will find another way.' -ForegroundColor Yellow }
if (-not $NoPause) { [void](Read-Host 'Press Enter to close') }
