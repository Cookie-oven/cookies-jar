<#
  collect-logs.ps1  -  makes one small zip of a HellForge session's text logs
  for a bug report. Run collect-logs.cmd (double-click) or:

      powershell -ExecutionPolicy Bypass -File collect-logs.ps1

  What it does:
    * finds HellForge and lists your last play sessions, with the crashed ones marked,
    * takes the session you pick (Enter = the newest),
    * copies only text logs from a fixed list of names and folders (no saves, no
      cache, no pictures, no crash dumps, no program files), wherever HellForge put
      them: with its sandbox on they are inside the session, with it off some are not,
    * replaces personal details (user name, PC name, Steam account numbers,
      network addresses, e-mail addresses, country, sign-in codes) with placeholders,
    * adds PC.txt: what the PC is (Windows, processor, memory, graphics card and driver,
      free space), antivirus, a short fixed list of overlay programs if they are open,
      Windows' own crash records of the game and of hardware faults, HellForge's and the
      game's settings, and whether the pack's mods are whole. KEYS.txt: your own key
      bindings in the game. Leave the PC part out with:  collect-logs.cmd -NoPC
    * writes SUMMARY.txt (how the game ended, what the crash note says) and REPORT.txt
      (every file in the zip, and what was replaced),
    * writes HD2-logs-<date>.zip to your Desktop.

  It changes nothing in HellForge and sends nothing anywhere.
#>
param(
    [string]$Install,          # HellForge folder (default: look for it)
    [int]$Session = -1,        # 0 = newest, 1 = the one before, ... (-1 = ask)
    [string]$Out,              # folder for the zip (default: Desktop)
    [switch]$NoPC,             # leave out the facts about the PC and Windows
    [switch]$NoPause
)
if ("$($ExecutionContext.SessionState.LanguageMode)" -ne 'FullLanguage') {
    Write-Host 'STOPPED: Windows runs this script only in a locked-down mode (Smart App Control in Windows 11, or a rule on a work or school PC).' -ForegroundColor Red
    Write-Host 'Please collect the files by hand: https://cookie-oven.github.io/cookies-jar/logs.html'
    if (-not $NoPause) { $null = Read-Host 'Press Enter to close' }
    exit 2
}
$ErrorActionPreference = 'Stop'
# dates and numbers the same on every PC, whatever its language and calendar
[Threading.Thread]::CurrentThread.CurrentCulture = [Globalization.CultureInfo]::InvariantCulture
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$BugForm = 'https://tally.so/r/bZkM5g'
# anything unexpected: say so and keep the window open
trap {
    Write-Host ''
    Write-Host "STOPPED by an unexpected error: $($_.Exception.Message)" -ForegroundColor Red
    Write-Host "(line $($_.InvocationInfo.ScriptLineNumber))"
    Write-Host "Please send us a picture of this window through the bug form: $BugForm"
    if (-not $NoPause) { [void](Read-Host 'Press Enter to close') }
    exit 2
}
$ToolVersion = '2.0'
$ZipLimit = 9.5MB              # the bug form takes 10 MB

function Stop-WithMessage([string]$msg) {
    Write-Host ''
    Write-Host "STOPPED: $msg" -ForegroundColor Red
    if (-not $NoPause) { [void](Read-Host 'Press Enter to close') }
    exit 2
}
function Read-Shared([string]$path) {
    # also works while another program still has the file open
    $share = [IO.FileShare]::ReadWrite -bor [IO.FileShare]::Delete
    $fs = New-Object IO.FileStream($path, [IO.FileMode]::Open, [IO.FileAccess]::Read, $share)
    try {
        $t = (New-Object IO.StreamReader($fs, [Text.Encoding]::UTF8, $true)).ReadToEnd()
        if ($t.IndexOf([char]0) -ge 0) {
            if ($t -match '^(?:[^\0]\0){8}') { [void]$fs.Seek(0, 'Begin'); $t = (New-Object IO.StreamReader($fs, [Text.Encoding]::Unicode, $false)).ReadToEnd() }       # two bytes a letter, without saying so
            $t = $t.Replace([string][char]0, '')          # a power failure leaves a run of zeros in a log
        }
        return $t
    } finally { $fs.Dispose() }
}
function Get-Match([string]$text, [string]$pattern) {
    $m = [regex]::Match($text, $pattern)
    if ($m.Success) { return $m.Groups[1].Value.Trim() }
    return ''
}
function Get-Text([string]$path) { try { return (Read-Shared $path) } catch { return '' } }

# ---------- find HellForge ----------
function Test-HellForge([string]$dir) {
    if (-not $dir) { return $false }
    try { return ((Test-Path -LiteralPath (Join-Path $dir 'logs\sessions') -PathType Container) -or (Test-Path -LiteralPath (Join-Path $dir 'hellforge-install.json') -PathType Leaf)) } catch { return $false }
}
function Get-NewestSession([string]$dir) {
    $n = Get-ChildItem -LiteralPath (Join-Path $dir 'logs\sessions') -Directory -ErrorAction SilentlyContinue | Sort-Object LastWriteTime -Descending | Select-Object -First 1
    if ($n) { return $n.LastWriteTime }
    return [DateTime]::MinValue
}
$hf = $null; $hfOthers = @()
if ($Install) {                # a folder named by hand is the only one looked at
    if (-not (Test-HellForge $Install)) { Stop-WithMessage "there is no HellForge in $Install" }
    $hf = (Resolve-Path -LiteralPath $Install).ProviderPath
} else {
    $places = New-Object Collections.ArrayList
    # a HellForge that is open right now
    foreach ($proc in @(Get-Process HellForge -ErrorAction SilentlyContinue)) { try { [void]$places.Add((Split-Path -Parent $proc.Path)) } catch {} }
    # around this script
    $p = $here
    for ($i = 0; $i -lt 4 -and $p; $i++) { [void]$places.Add($p); [void]$places.Add((Join-Path $p 'HellForge')); $p = Split-Path -Parent $p }
    # the usual places
    foreach ($s in 'MyDocuments', 'UserProfile', 'DesktopDirectory', 'LocalApplicationData', 'ProgramFiles') {
        $d = [Environment]::GetFolderPath($s)
        if ($d) { [void]$places.Add((Join-Path $d 'HellForge')) }
    }
    if ($env:USERPROFILE) { foreach ($s in 'Documents', 'Downloads', 'Games') { [void]$places.Add((Join-Path $env:USERPROFILE "$s\HellForge")) } }
    foreach ($drive in [IO.DriveInfo]::GetDrives()) {
        if ($drive.DriveType -ne 'Fixed' -or -not $drive.IsReady) { continue }
        foreach ($s in 'HellForge', 'Games\HellForge') { [void]$places.Add((Join-Path $drive.RootDirectory.FullName $s)) }
    }
    # a shortcut to it on the Desktop or in the Start menu
    try {
        $shell = New-Object -ComObject WScript.Shell
        foreach ($s in 'DesktopDirectory', 'Programs', 'CommonPrograms') {
            $d = [Environment]::GetFolderPath($s)
            if (-not $d) { continue }
            foreach ($l in @(Get-ChildItem -LiteralPath $d -Filter '*HellForge*.lnk' -Recurse -File -ErrorAction SilentlyContinue)) {
                $target = $shell.CreateShortcut($l.FullName).TargetPath
                if ($target) { [void]$places.Add((Split-Path -Parent $target)) }
            }
        }
    } catch {}
    $found = @{}
    foreach ($c in $places) { if (Test-HellForge $c) { $full = (Resolve-Path -LiteralPath $c).ProviderPath.TrimEnd('\'); $found[$full.ToLowerInvariant()] = $full } }
    $all = @($found.Values | Sort-Object { Get-NewestSession $_ } -Descending)
    if ($all.Count -gt 0) { $hf = $all[0] }
    if ($all.Count -gt 1) {
        $hfOthers = @($all | Select-Object -Skip 1)
        Write-Host "$($all.Count) HellForge folders found; using the one you played last:" -ForegroundColor Yellow
        foreach ($a in $all) { Write-Host "  $a" }
    }
    while (-not $hf -and -not $NoPause) {
        Write-Host 'HellForge was not found in the usual places.' -ForegroundColor Yellow
        $typed = (Read-Host 'Paste the path of the folder with HellForge.exe (just Enter = go on without it)').Trim().Trim('"').Trim()
        if (-not $typed) { break }
        if ($typed -like '*.exe') { $typed = Split-Path -Parent $typed }
        if (Test-HellForge $typed) { $hf = $typed.TrimEnd('\') } else { Write-Host "No HellForge in $typed" -ForegroundColor Yellow }
    }
}
if ($hf) { Write-Host "HellForge: $hf" } else { Write-Host 'No HellForge found. The zip will only hold facts about the PC.' -ForegroundColor Yellow }

# ---------- the game should be closed ----------
$stillOpen = $false
while ($true) {
    $running = @(Get-Process helldivers2, HellForge.Session -ErrorAction SilentlyContinue)
    if ($running.Count -eq 0) { break }
    if ($NoPause) { $stillOpen = $true; Write-Host 'Note: the game is still open; its newest logs may not be complete.' -ForegroundColor Yellow; break }
    Write-Host ''
    Write-Host 'The game is still open. Its logs are only complete once it is closed.' -ForegroundColor Yellow
    if ((Read-Host 'Close it, then press Enter (or type S and Enter to go on anyway)').Trim() -ieq 's') { $stillOpen = $true; break }
}

# ---------- how a session ended ----------
function Get-Ending([string]$dir) {
    # from HellForge's own record of the session
    $e = [pscustomobject]@{ Text = 'no end recorded (still open, or the PC or HellForge was stopped)'; Bad = $false; Code = ''; Seconds = $null; Sandbox = $null }
    $t = Get-Text (Join-Path $dir 'result.json')
    if (-not $t) { return $e }
    if ($t -match '"sandboxed"\s*:\s*(true|false)') { $e.Sandbox = ($Matches[1] -eq 'true') }
    if ($t -match '"observedSeconds"\s*:\s*([\d.]+)') { $e.Seconds = [int][Math]::Floor([double]::Parse($Matches[1], [Globalization.CultureInfo]::InvariantCulture)) }
    if ($t -match '"gameExitCode"\s*:\s*"(0x[0-9A-Fa-f]+)"') { $e.Code = $Matches[1].ToUpper().Replace('0X', '0x') }
    if ($t -match '"gameLaunched"\s*:\s*false') { $e.Text = 'the game did not start'; $e.Bad = $true; return $e }
    switch ($e.Code) {
        ''           { $e.Text = 'no end recorded' }
        '0x00000000' { $e.Text = 'closed normally' }
        '0xCFFFFFFF' { $e.Text = 'froze and was closed'; $e.Bad = $true }
        '0x00000001' { $e.Text = 'CRASHED'; $e.Bad = $true }
        '0xC0000005' { $e.Text = 'CRASHED'; $e.Bad = $true }
        default      { if ($e.Code -match '^0x[Cc8]') { $e.Text = 'CRASHED' } else { $e.Text = "ended with code $($e.Code)" }; $e.Bad = $true }
    }
    return $e
}
function Format-Length($seconds) {
    if ($null -eq $seconds) { return '' }
    if ($seconds -lt 120) { return "$seconds s" }
    return ('{0} min' -f [int][Math]::Floor($seconds / 60))
}

# ---------- pick the session ----------
$sessions = @()
if ($hf) { $sessions = @(Get-ChildItem -LiteralPath (Join-Path $hf 'logs\sessions') -Directory -ErrorAction SilentlyContinue | Sort-Object LastWriteTime -Descending | Select-Object -First 15) }
if ($hf -and $sessions.Count -eq 0) { Write-Host 'No play sessions yet: the zip will hold facts about the PC and HellForge, no logs.' -ForegroundColor Yellow }
if ($Session -lt 0) {
    $Session = 0
    if (-not $NoPause -and $sessions.Count -gt 1) {
        Write-Host ''
        Write-Host 'Your play sessions, newest first (the time is when each one ended):'
        for ($i = 0; $i -lt $sessions.Count; $i++) {
            $e = Get-Ending $sessions[$i].FullName
            $line = '  {0,2}  {1:yyyy-MM-dd HH:mm}  {2,7}  {3}' -f $i, $sessions[$i].LastWriteTime, (Format-Length $e.Seconds), $e.Text
            if ($e.Bad) { Write-Host $line -ForegroundColor Red } else { Write-Host $line }
        }
        while ($true) {
            $ans = (Read-Host 'Which one had the problem? Type its number (just Enter = 0, the newest)').Trim()
            if (-not $ans) { break }
            if ($ans -match '^\d{1,3}$' -and [int]$ans -lt $sessions.Count) { $Session = [int]$ans; break }
            Write-Host "Please type a number from 0 to $($sessions.Count - 1)." -ForegroundColor Yellow
        }
    }
}
if ($sessions.Count -and $Session -ge $sessions.Count) { Stop-WithMessage "there is no session number $Session. The oldest one is $($sessions.Count - 1)." }
$src = $null
$ending = [pscustomobject]@{ Text = 'no play session was found'; Bad = $false; Code = ''; Seconds = $null; Sandbox = $null }
if ($sessions.Count) {
    $src = $sessions[$Session].FullName
    $ending = Get-Ending $src
    Write-Host ''
    Write-Host ('Reading session {0} ({1:yyyy-MM-dd HH:mm}, {2}) ...' -f $Session, $sessions[$Session].LastWriteTime, $ending.Text)
}

# ---------- the fixed list of files ----------
# With the sandbox on, the game's own folder is <session>\game. With it off there is no such folder: the mods' logs are
# in the session itself, and the game's console log is in HellForge's userdata folder. So every rule is tried in both places.
$logs = @('*.log', 'mod-status.tsv', 'hooks.tsv', 'soa-crash.txt', 'registered-items.json')
$never = @('steam-cloud.log', 'steam-broker.log')
$helper = @('*.log', '*status*.txt', '*health*.txt', '*trace*.txt')       # small logs of Lua mods and their loaders
$rules = @(
    @{ dir = ''; like = $logs + @('modlist.txt', 'result.json', 'session-mods.json', 'mod-builds.json', 'backend-stderr.txt', 'backend-stdout.txt', 'cli-output.txt') },
    @{ dir = 'backend'; like = @('multiplayer.log', 'live-war.log') },      # the lobby and the co-op connection
    @{ dir = 'game'; like = $logs }
)
foreach ($base in '', 'game\') {
    $rules += @{ dir = $base + 'engine-logs'; like = @('*.txt', '*.log') }
    $rules += @{ dir = $base + 'userdata\logs'; like = @('*.txt', '*.log') }
    $rules += @{ dir = $base + 'userdata\crash_data'; like = @('*.txt', '*.log', '*.json') }
    $rules += @{ dir = $base + 'environment\Local'; like = $helper; deep = $true }
    $rules += @{ dir = $base + 'environment\Roaming'; like = $helper; deep = $true }
}
$picked = New-Object Collections.ArrayList
$have = @{}
$trouble = New-Object Collections.ArrayList
function Add-File($file, [string]$place) {
    # one file once; empty console logs are of no use
    if ($file.Length -eq 0 -and $file.Name -like 'console_*') { return }
    $key = $file.FullName.ToLowerInvariant()
    if ($have.ContainsKey($key)) { return }
    $have[$key] = $true
    [void]$picked.Add([pscustomobject]@{ File = $file; Dir = $place })
}
function Test-Name([string]$name, $like) {
    foreach ($n in $never) { if ($name -ieq $n) { return $false } }
    foreach ($pat in $like) { if ($name -like $pat) { return $true } }
    return $false
}
function Get-Files([string]$dir, [bool]$deep) {
    if (-not (Test-Path -LiteralPath $dir -PathType Container)) { return @() }
    if ($deep) { return @(Get-ChildItem -LiteralPath $dir -File -Recurse -Depth 3 -ErrorAction SilentlyContinue) }
    return @(Get-ChildItem -LiteralPath $dir -File -ErrorAction SilentlyContinue)
}
foreach ($r in $rules) {
    if (-not $src) { break }
    $d = $src
    if ($r.dir) { $d = Join-Path $src $r.dir }
    foreach ($f in (Get-Files $d ([bool]$r.deep))) {
        if (-not (Test-Name $f.Name $r.like)) { continue }
        $place = $f.DirectoryName.Substring($src.Length).Trim('\')
        Add-File $f $place
    }
}

# sandbox off: the game's console log and the loaders' logs lie outside the session. HellForge's record names them; the
# time tells the rest. Only text logs under HellForge's own userdata folder, written during this session.
$user = "$hf\userdata"
$outside = @((Join-Path $user 'logs'), (Join-Path $user 'environment\Local'), (Join-Path $user 'environment\Roaming'))
$resultText = ''
if ($src) { $resultText = Get-Text (Join-Path $src 'result.json') }
if ($src -and $ending.Sandbox -ne $true) {
    $from = $sessions[$Session].CreationTimeUtc
    $to = $sessions[$Session].LastWriteTimeUtc
    $iso = [Globalization.DateTimeStyles]::AdjustToUniversal
    foreach ($m in [regex]::Matches($resultText, '"(startedUtc|completedUtc)"\s*:\s*"(\d{4}-\d\d-\d\dT\d\d:\d\d:\d\d)')) {
        $when = [DateTime]::ParseExact($m.Groups[2].Value + 'Z', "yyyy-MM-dd'T'HH:mm:ssK", [Globalization.CultureInfo]::InvariantCulture, $iso)
        if ($m.Groups[1].Value -eq 'startedUtc') { $from = $when } else { $to = $when }
    }
    if ($stillOpen -and $Session -eq 0) { $to = [DateTime]::UtcNow }
    $named = @{}
    if ($resultText -match '(?s)"engineLogFiles"\s*:\s*\[(.*?)\]') {
        foreach ($m in [regex]::Matches($Matches[1], '"((?:[^"\\]|\\.)*)"')) {
            $path = [Environment]::ExpandEnvironmentVariables($m.Groups[1].Value.Replace('\\', '\'))
            $named[$path.ToLowerInvariant()] = $true
        }
    }
    foreach ($o in $outside) {
        $like = $helper
        if ($o -like '*\userdata\logs') { $like = @('*.txt', '*.log') }
        foreach ($f in (Get-Files $o $true)) {
            if (-not (Test-Name $f.Name $like)) { continue }
            $inTime = ($f.LastWriteTimeUtc -ge $from.AddMinutes(-1) -and $f.LastWriteTimeUtc -le $to.AddMinutes(2))
            if ($inTime -or ($named.ContainsKey($f.FullName.ToLowerInvariant()) -and $f.Name -like 'console_*')) {
                Add-File $f ('outside\' + $f.DirectoryName.Substring($user.Length).Trim('\'))
            }
        }
    }
}
if ($src -and $picked.Count -eq 0) { Write-Host 'That session holds no logs; the zip will only hold facts about the PC and HellForge.' -ForegroundColor Yellow }

# crash dumps stay here (they are a copy of the game's memory), but it helps to know there is one
$dumps = @()
foreach ($d in "$src", "$src\game", "$src\game\userdata\dumps", "$src\userdata\dumps") {
    if ($src -and (Test-Path -LiteralPath $d)) { $dumps += @(Get-ChildItem -LiteralPath $d -Filter '*.dmp' -File -ErrorAction SilentlyContinue) }
}

# ---------- read ----------
function Limit-Text([string]$text, [int]$cap) {
    # too long: keep the start and more of the end, cut at whole lines so no number is torn in two
    if ($text.Length -le $cap) { return $text }
    $start = [int]($cap / 5); $tail = $text.Length - ($cap - $start)
    $a = $text.LastIndexOf("`n", $start); if ($a -lt 0) { $a = 0 }
    $b = $text.IndexOf("`n", $tail); if ($b -lt 0) { $b = $text.Length }
    return $text.Substring(0, $a) + "`r`n`r`n[... middle left out by collect-logs ...]`r`n`r`n" + $text.Substring($b).TrimStart("`r", "`n")
}
$texts = New-Object Collections.ArrayList
foreach ($item in $picked) {
    $rel = $item.File.Name
    if ($item.Dir) { $rel = Join-Path $item.Dir $item.File.Name }
    try { [void]$texts.Add([pscustomobject]@{ Rel = $rel; Name = $item.File.Name; Dir = $item.Dir; Text = (Limit-Text (Read-Shared $item.File.FullName) 3000000) }) }
    catch { [void]$trouble.Add("could not be read: $rel") }        # one bad file does not cost the others
}
if ($picked.Count -and $texts.Count -eq 0) { Stop-WithMessage 'none of the logs could be read. Close the game and HellForge, then try again.' }

# ---------- the PC, Windows, HellForge's settings, the pack ----------
# Only facts that help with a problem. Every part stands alone: what Windows will not tell is left out.
$look = New-Object Collections.ArrayList          # things worth a look, for the top of SUMMARY.txt
$pcInfo = New-Object Collections.ArrayList
function Add-Head([string]$t) { [void]$pcInfo.Add(''); [void]$pcInfo.Add($t) }
function Add-Fact([string]$name, $value) { if ("$value".Trim()) { [void]$pcInfo.Add(('  {0,-24} {1}' -f $name, "$value".Trim())) } }
function Add-Look([string]$t) { [void]$look.Add($t) }
function Invoke-Part([string]$name, [scriptblock]$what) { try { . $what } catch { Add-Fact $name 'Windows did not tell' } }
function Get-Cim([string]$class, [string]$space = 'root/cimv2') { Get-CimInstance -Namespace $space -ClassName $class -OperationTimeoutSec 15 -ErrorAction Stop }
function Get-Reg([string]$key, [string]$name) { try { return (Get-ItemProperty -LiteralPath $key -Name $name -ErrorAction Stop).$name } catch { return $null } }
$gpuTimes = New-Object Collections.ArrayList
$sessFrom = [DateTime]::MaxValue; $sessTo = [DateTime]::MinValue
if ($src) {
    $sessTo = $sessions[$Session].LastWriteTime; $sessFrom = $sessions[$Session].CreationTime
    if ($null -ne $ending.Seconds) { $sessFrom = $sessTo.AddSeconds(-$ending.Seconds - 20) }
    # HellForge's own times are exact: a fault of the crash just before must not land on this session
    foreach ($m in [regex]::Matches($resultText, '"(startedUtc|completedUtc)"\s*:\s*"(\d{4}-\d\d-\d\dT\d\d:\d\d:\d\d)')) {
        $when = [DateTime]::SpecifyKind([DateTime]::ParseExact($m.Groups[2].Value, "yyyy-MM-dd'T'HH:mm:ss", $null), 'Utc').ToLocalTime()
        if ($m.Groups[1].Value -eq 'startedUtc') { $sessFrom = $when } else { $sessTo = $when }
    }
    $sessTo = $sessTo.AddSeconds(25)          # Windows writes some records a moment later
}
function Get-When($e) { $w = $e.TimeCreated.ToString('yyyy-MM-dd HH:mm'); if ($e.TimeCreated -ge $sessFrom -and $e.TimeCreated -le $sessTo) { return "$w (DURING THIS SESSION)" }; return $w }

if (-not $NoPC) {
    Write-Host 'Looking at the PC and at Windows'' own crash records ...'
    [void]$pcInfo.Add('THE PC')
    Invoke-Part 'Windows' {
        $v = 'HKLM:\SOFTWARE\Microsoft\Windows NT\CurrentVersion'
        $b = Get-Reg $v 'CurrentBuildNumber'
        Add-Fact 'Windows' ("{0} {1}, build {2}.{3}" -f $(if ([int]$b -ge 22000) { '11' } else { '10' }), (Get-Reg $v 'DisplayVersion'), $b, (Get-Reg $v 'UBR'))
    }
    Invoke-Part 'processor' { foreach ($c in @(Get-Cim 'Win32_Processor')) { Add-Fact 'processor' "$($c.Name) ($($c.NumberOfCores) cores, $($c.NumberOfLogicalProcessors) threads)" } }
    Invoke-Part 'memory' {
        $cs = Get-Cim 'Win32_ComputerSystem'; $os = Get-Cim 'Win32_OperatingSystem'
        $ram = [Math]::Round($cs.TotalPhysicalMemory / 1GB); $free = [Math]::Round($os.FreeVirtualMemory / 1MB, 1)
        Add-Fact 'kind' $(if ($cs.PCSystemType -eq 2) { 'laptop' } else { 'desktop' })
        Add-Fact 'memory' "$ram GB, free right now $([Math]::Round($os.FreePhysicalMemory / 1MB, 1)) GB"
        Add-Fact 'memory with page file' "$([Math]::Round($os.TotalVirtualMemorySize / 1MB)) GB, free right now $free GB"
        if ($ram -lt 15) { Add-Look "the PC has only $ram GB of memory" }
        if ($free -lt 6) { Add-Look "only $free GB of memory (page file included) is free right now" }
        Add-Fact 'running since' $os.LastBootUpTime.ToString('yyyy-MM-dd HH:mm')
    }
    Invoke-Part 'graphics cards' {
        foreach ($g in @(Get-Cim 'Win32_VideoController')) {
            $line = "$($g.Name), driver $($g.DriverVersion)"
            if ($g.DriverDate) { $line += " of $($g.DriverDate.ToString('yyyy-MM-dd'))" }
            if ($g.CurrentHorizontalResolution) { $line += ", screen $($g.CurrentHorizontalResolution)x$($g.CurrentVerticalResolution) at $($g.CurrentRefreshRate) Hz" }
            Add-Fact 'graphics card' $line
            if ($g.CurrentHorizontalResolution -and $g.DriverDate -and $g.DriverDate -lt (Get-Date).AddMonths(-12)) { Add-Look "the graphics driver is over a year old ($($g.DriverDate.ToString('yyyy-MM-dd')))" }
        }
        $vram = 0
        foreach ($k in @(Get-ChildItem 'HKLM:\SYSTEM\CurrentControlSet\Control\Class\{4d36e968-e325-11ce-bfc1-08002be10318}' -ErrorAction SilentlyContinue)) { $q = Get-Reg $k.PSPath 'HardwareInformation.qwMemorySize'; if ($q -and [double]$q -gt $vram) { $vram = [double]$q } }
        if ($vram) { Add-Fact 'graphics memory' "$([Math]::Round($vram / 1GB)) GB (biggest card)" }
        $hags = Get-Reg 'HKLM:\SYSTEM\CurrentControlSet\Control\GraphicsDrivers' 'HwSchMode'
        if ($hags) { Add-Fact 'hardware GPU scheduling' $(if ($hags -eq 2) { 'on' } else { 'off' }) }
    }
    Invoke-Part 'card chosen in Windows' {
        $k = 'HKCU:\Software\Microsoft\DirectX\UserGpuPreferences'          # Settings > Display > Graphics
        if (Test-Path -LiteralPath $k) {
            foreach ($n in (Get-Item -LiteralPath $k).Property) {
                if ($n -notmatch '(?i)helldivers2\.exe|HellForge') { continue }
                $v = Get-Match (Get-Reg $k $n) 'GpuPreference=(\d)'
                if ($v) { Add-Fact 'card chosen in Windows' "$(Split-Path -Leaf $n): $(if ($v -eq '1') { 'power saving' } elseif ($v -eq '2') { 'high performance' } else { 'Windows decides' })" }
                if ($v -eq '1') { Add-Look "Windows is set to run $(Split-Path -Leaf $n) on the power saving graphics unit" }
            }
        }
    }
    Invoke-Part 'drives' {
        foreach ($d in [IO.DriveInfo]::GetDrives()) {
            if ($d.DriveType -ne 'Fixed' -or -not $d.IsReady) { continue }
            $mine = @()
            if ($hf -and $hf.StartsWith($d.Name, 'OrdinalIgnoreCase')) { $mine += 'HellForge' }
            if ("$env:SystemRoot".StartsWith($d.Name, 'OrdinalIgnoreCase')) { $mine += 'Windows' }
            if (-not $mine.Count) { continue }
            $gb = [Math]::Round($d.AvailableFreeSpace / 1GB, 1)
            Add-Fact "drive $($d.Name.TrimEnd('\'))" "$gb GB free of $([Math]::Round($d.TotalSize / 1GB)), $($d.DriveFormat), holds $($mine -join ' and ')"
            if ($gb -lt 10) { Add-Look "drive $($d.Name.TrimEnd('\')) ($($mine -join ' and ')) has only $gb GB free" }
        }
    }
    Invoke-Part 'Visual C++ runtime' { Add-Fact 'Visual C++ runtime' ("$(Get-Reg 'HKLM:\SOFTWARE\Microsoft\VisualStudio\14.0\VC\Runtimes\x64' 'Version')".TrimStart('v')) }
    Invoke-Part 'keyboard' {
        Add-Type -AssemblyName System.Windows.Forms
        $id = [Windows.Forms.InputLanguage]::CurrentInputLanguage.Culture.TwoLetterISOLanguageName       # only the letter order, not the language
        Add-Fact 'keyboard letters' $(if ($id -eq 'fr') { 'AZERTY kind' } elseif (@('de', 'cs', 'sk', 'hu', 'sl', 'hr') -contains $id) { 'QWERTZ kind' } else { 'QWERTY or other' })
    }

    Add-Head 'PROTECTION (it can take files away or block the game)'
    Invoke-Part 'antivirus' {
        foreach ($a in @(Get-Cim 'AntiVirusProduct' 'root/SecurityCenter2')) { Add-Fact 'antivirus' ("{0}: {1}" -f $a.displayName, $(if (([int]$a.productState -band 0xF000) -eq 0x1000) { 'on' } else { 'off' })) }
    }
    Invoke-Part 'Windows Defender' {
        $cfa = (Get-MpPreference -ErrorAction Stop).EnableControlledFolderAccess
        Add-Fact 'controlled folders' $(if ($cfa -eq 1) { 'on' } else { 'off' })
        if ($cfa -eq 1) { Add-Look 'Windows'' "controlled folder access" is on: it can stop HellForge from writing its files' }
        $n = 0
        foreach ($t in @(Get-MpThreatDetection -ErrorAction Stop)) {
            $hit = @($t.Resources | Where-Object { $_ -match 'HellForge|cookies-jar|Cookies-Jar|CookiesJar' })
            if ($hit.Count) { $n++; if ($n -le 5) { Add-Fact 'Defender acted on' ("{0}: {1}" -f $t.InitialDetectionTime.ToString('yyyy-MM-dd HH:mm'), ("$($hit[0])" -replace '^.*?:_?', '')) } }
        }
        if ($n) { Add-Look "Windows Defender acted on $n file(s) of HellForge or the pack" } else { Add-Fact 'Defender acted on' 'nothing of HellForge or the pack' }
    }
    Invoke-Part 'memory integrity' { $h = Get-Reg 'HKLM:\SYSTEM\CurrentControlSet\Control\DeviceGuard\Scenarios\HypervisorEnforcedCodeIntegrity' 'Enabled'; Add-Fact 'memory integrity' $(if ($h -eq 1) { 'on' } else { 'off' }) }
    Invoke-Part 'Smart App Control' {
        $sac = Get-Reg 'HKLM:\SYSTEM\CurrentControlSet\Control\CI\Policy' 'VerifiedAndReputablePolicyState'       # Windows 11 only
        if ($null -ne $sac) { Add-Fact 'Smart App Control' $(if ($sac -eq 1) { 'on' } elseif ($sac -eq 2) { 'watching (not blocking yet)' } else { 'off' }) }
        if ($sac -eq 1) { Add-Look 'Windows 11''s Smart App Control is on: it can block mods, which are not signed' }
    }
    foreach ($k in 'HKCU:\Software\Microsoft\Windows NT\CurrentVersion\AppCompatFlags\Layers', 'HKLM:\SOFTWARE\Microsoft\Windows NT\CurrentVersion\AppCompatFlags\Layers') {
        Invoke-Part 'compatibility modes' {
            if (Test-Path -LiteralPath $k) { foreach ($n in (Get-Item -LiteralPath $k).Property) { if ($n -match '(?i)helldivers2\.exe|HellForge') { $v = Get-Reg $k $n; Add-Fact 'compatibility mode' "$(Split-Path -Leaf $n): $v"; Add-Look "a Windows compatibility mode is set for $(Split-Path -Leaf $n): $v" } } }
        }
    }

    Add-Head 'PROGRAMS THAT DRAW OVER GAMES OR HOOK INTO THEM, open right now (only these names are looked for)'
    Invoke-Part 'programs' {
        $known = [ordered]@{ RTSS = 'RivaTuner Statistics Server'; MSIAfterburner = 'MSI Afterburner'; Discord = 'Discord'; obs64 = 'OBS Studio'; 'NVIDIA Overlay' = 'NVIDIA overlay'; 'nvsphelper64' = 'NVIDIA ShadowPlay'; RadeonSoftware = 'AMD Software'; AMDRSServ = 'AMD recording and overlay'; cncmd = 'AMD Software'; IntelGraphicsSoftware = 'Intel Graphics Software'; ArcControl = 'Intel Arc Control'; ArmouryCrate = 'ASUS Armoury Crate'; 'MSI Center' = 'MSI Center'; FPSMonitor = 'FPS Monitor'; CapFrameX = 'CapFrameX'; Medal = 'Medal'; Overwolf = 'Overwolf'; SpecialK = 'Special K'; SKIF = 'Special K'; LosslessScaling = 'Lossless Scaling'; XSplit = 'XSplit'; Playnite = 'Playnite'; GameBar = 'Xbox Game Bar'; steam = 'Steam'; reWASD = 'reWASD'; DS4Windows = 'DS4Windows'; 'Razer Synapse 3' = 'Razer Synapse'; RazerCortex = 'Razer Cortex'; lghub = 'Logitech G Hub'; iCUE = 'Corsair iCUE'; Nahimic3 = 'Nahimic'; NahimicSvc64 = 'Nahimic'; SonicStudio3 = 'Sonic Studio'; ProcessLasso = 'Process Lasso'; CheatEngine = 'Cheat Engine'; 'cheatengine-x86_64' = 'Cheat Engine'; hd2arsenal = 'HD2 Arsenal'; HD2ModManager = 'HD2 Mod Manager' }
        $on = @{}
        foreach ($p in (Get-Process -ErrorAction SilentlyContinue)) { foreach ($k in $known.Keys) { if ($p.ProcessName -ieq $k) { $on[$known[$k]] = $true } } }
        [void]$pcInfo.Add('  ' + $(if ($on.Count) { ($on.Keys | Sort-Object) -join ', ' } else { 'none of them' }))
    }

    Add-Head 'WHAT WINDOWS WROTE DOWN, last 14 days (only the game, HellForge and hardware faults)'
    $since = (Get-Date).AddDays(-14)
    function Get-Events([string]$log, [string]$provider, $ids) {
        # a PC without that driver does not know the name at all, and Windows calls that an error
        try { return @(Get-WinEvent -FilterHashtable @{ LogName = $log; ProviderName = $provider; Id = $ids; StartTime = $since } -MaxEvents 200 -ErrorAction Stop) }
        catch { if ($_.FullyQualifiedErrorId -match '^NoMatching(Events|Providers|Logs)Found') { return @() }; throw }          # none is an answer, "may not look" is not
    }
    Invoke-Part 'crash records' {
        $rows = [ordered]@{}
        foreach ($q in @(@{ P = 'Application Error'; I = 1000 }, @{ P = 'Application Hang'; I = 1002 }, @{ P = '.NET Runtime'; I = 1026 })) {
            foreach ($e in @(Get-Events 'Application' $q.P $q.I)) {
                $f = @($e.Properties | ForEach-Object { "$($_.Value)" })
                if ($q.I -eq 1026) {
                    if ($f.Count -eq 0 -or $f[0] -notmatch '(?i)HellForge') { continue }
                    $t = ($f[0] -replace '\s+', ' '); if ($t.Length -gt 600) { $t = $t.Substring(0, 600) + ' ...' }
                } else {
                    if ($f.Count -eq 0 -or $f[0] -notmatch '(?i)^(helldivers2|HellForge)') { continue }
                    if ($q.I -eq 1000 -and $f.Count -ge 7) { $t = "$($f[0]) $($f[1]) crashed in $($f[3]) $($f[4]), code $($f[6]), offset $($f[7])" } else { $t = "$($f[0]) stopped answering" }
                    $whole = $f -join '|'
                    if ($whole -match '(?i)\\steamapps\\') { $t += ' (started from the Steam folder, not HellForge)' }
                }
                if ($rows.Contains($t)) { $rows[$t].N++ } else { $rows[$t] = @{ N = 1; When = (Get-When $e) } }
            }
        }
        foreach ($t in @($rows.Keys | Select-Object -First 25)) { [void]$pcInfo.Add("  $($rows[$t].When)  $t$(if ($rows[$t].N -gt 1) { "  ($($rows[$t].N) times, this was the last)" })") }
        if (-not $rows.Count) { [void]$pcInfo.Add('  no crash of the game or HellForge') }
    }
    Invoke-Part 'hardware records' {
        $kinds = @(
            @{ P = 'Display'; I = @(4101); T = 'the graphics driver stopped and was restarted' },
            @{ P = 'nvlddmkm'; I = @(13, 14, 153); T = 'NVIDIA driver reported a fault' },
            @{ P = 'amdkmdag'; I = @(4101, 10, 14); T = 'AMD driver reported a fault' }, @{ P = 'amdwddmg'; I = @(4101, 10, 14); T = 'AMD driver reported a fault' }, @{ P = 'amduw23g'; I = @(4101, 10, 14); T = 'AMD driver reported a fault' },
            @{ P = 'igfx'; I = @(4101); T = 'Intel driver reported a fault' }, @{ P = 'igfxn'; I = @(4101); T = 'Intel driver reported a fault' }, @{ P = 'igfxnd'; I = @(4101); T = 'Intel driver reported a fault' },
            @{ P = 'Windows Error Reporting'; I = @(1001); T = 'Windows noted a hang of the graphics card (any maker)'; Log = 'Application'; Only = '^(117|141)$' },
            @{ P = 'Microsoft-Windows-WHEA-Logger'; I = @(1, 17, 18, 19, 20, 47); T = 'the hardware reported an error (processor, memory or board)' },
            @{ P = 'Microsoft-Windows-Resource-Exhaustion-Detector'; I = @(2004); T = 'Windows ran out of memory' },
            @{ P = 'Microsoft-Windows-Kernel-Power'; I = @(41); T = 'the PC went off without shutting down' },
            @{ P = 'Microsoft-Windows-WER-SystemErrorReporting'; I = @(1001); T = 'blue screen' })
        $any = $false
        foreach ($k in $kinds) {
            $ev = @(Get-Events $(if ($k.Log) { $k.Log } else { 'System' }) $k.P $k.I)
            if ($k.Only) { $ev = @($ev | Where-Object { $_.Properties.Count -gt 5 -and "$($_.Properties[2].Value)" -eq 'LiveKernelEvent' -and "$($_.Properties[5].Value)" -match $k.Only }) }
            if (-not $ev.Count) { continue }
            $any = $true
            $inside = @($ev | Where-Object { $_.TimeCreated -ge $sessFrom -and $_.TimeCreated -le $sessTo })
            $in = $inside.Count
            if ($k.P -match 'Display|nvlddmkm|^amd|^igfx') { foreach ($x in $inside) { [void]$gpuTimes.Add($x.TimeCreated) } }
            [void]$pcInfo.Add("  $($ev.Count) x $($k.T) ($($k.P)); last: $(($ev | Select-Object -First 4 | ForEach-Object { $_.TimeCreated.ToString('MM-dd HH:mm') }) -join ', ')$(if ($in) { "; $in DURING THIS SESSION, at $(($inside | Sort-Object TimeCreated | Select-Object -First 6 | ForEach-Object { $_.TimeCreated.ToString('HH:mm:ss') }) -join ', ')" })")
            if ($in) { Add-Look "during this session: $($k.T) ($in x)" } elseif ($ev.Count -ge 3) { Add-Look "in the last 14 days: $($k.T) ($($ev.Count) x)" }
        }
        if (-not $any) { [void]$pcInfo.Add('  no hardware or driver fault') }
    }
}

# ---------- HellForge: its settings, the game's settings, keys, foreign files ----------
$extra = New-Object Collections.ArrayList         # more small texts that go into the zip
if ($hf) {
    Add-Head 'HELLFORGE'
    Add-Fact 'folder' $hf
    foreach ($o in $hfOthers) {      # the wrong one of two gets sent easily
        $t = Get-NewestSession $o; $when = 'never played'; if ($t -gt [DateTime]::MinValue) { $when = 'last played ' + $t.ToString('yyyy-MM-dd HH:mm') }
        Add-Fact 'another HellForge' "$o ($when)"
    }
    if ($hf -match '(?i)\\OneDrive') { Add-Look 'HellForge lies in a OneDrive folder: OneDrive can lock or remove its files' }
    if ($hf -match '(?i)\\Program Files') { Add-Look 'HellForge lies in Program Files: Windows can refuse it to write there' }
    if ($hf -match '[^\x20-\x7E]') { Add-Look 'the path of HellForge has letters outside plain English' }
    if ($hf.Length -gt 100) { Add-Look "the path of HellForge is long ($($hf.Length) letters)" }
    $setText = Get-Text (Join-Path $hf 'launcher-settings.json')
    foreach ($k in 'sandboxed', 'war', 'liveWar', 'localPlayFab', 'coopRelays', 'sdkShims', 'engineLog', 'crashDump', 'launchOptions', 'dealSubfactions', 'dealSeaf', 'updateCheck') {
        $v = Get-Match $setText ('"' + $k + '"\s*:\s*("[^"]*"|[^,\r\n}]+)'); if ($v) { Add-Fact "setting $k" $v.Trim('"') }
    }
    if ($setText -match '"engineLog"\s*:\s*false') { Add-Look 'HellForge''s "Engine log" is off: the game''s own log is missing. Turn it on and make the problem happen again' }
    Add-Fact 'network block' (Get-Match (Get-Text (Join-Path $hf 'logs\setup-network-block.json')) '"status"\s*:\s*"([^"]*)"')
    foreach ($l in @((Get-Text (Join-Path $hf 'logs\versions.log')) -split "`r?`n" | Where-Object { $_.Trim() } | Select-Object -Last 4)) { [void]$pcInfo.Add('  ' + $l) }

    # files next to the game that are not the game's: picture tools (ReShade and such) work through them
    Invoke-Part 'game folder' {
        $bin = Join-Path $hf 'game\bin'
        $official = @{}
        foreach ($m in [regex]::Matches((Get-Text (Join-Path $hf 'temp\verified-game.json')), '"bin/([^"/]+)"')) { $official[$m.Groups[1].Value.ToLowerInvariant()] = $true }
        if ((Test-Path -LiteralPath $bin) -and $official.Count -gt 5) {
            $odd = @(Get-ChildItem -LiteralPath $bin -File -ErrorAction SilentlyContinue | Where-Object { -not $official.ContainsKey($_.Name.ToLowerInvariant()) -and $_.Name -notmatch '(?i)^(NxStorage_.*\.txt|nvngx_.*\.dll|libxess.*\.dll|amd_fidelityfx.*\.dll)$' } | Select-Object -First 30)
            Add-Fact 'foreign files in game\bin' $(if ($odd.Count) { ($odd | ForEach-Object { $_.Name }) -join ', ' } else { 'none' })
            $hook = @($odd | Where-Object { $_.Name -match '(?i)^(dxgi|d3d\d+|dinput8|winmm|version|xinput.*|dsound|opengl32|winhttp)\.dll$|reshade|\.addon(32|64)?$|\.asi$' })
            if ($hook.Count) { Add-Look "a picture tool or other add-on sits in the game's folder: $(($hook | ForEach-Object { $_.Name }) -join ', ')" }
        }
    }

    # the game's own settings and key bindings: from the session if they are there, else from the profile in use
    $prof = Get-Match $setText '"selectedProfile"\s*:\s*"([^"]+)"'; if (-not $prof -or $prof -match '[\\/:]|\.\.') { $prof = 'default' }
    $roots = @(); if ($src) { $roots += (Join-Path $src "game\userdata\profiles\$prof") }; $roots += (Join-Path $hf "userdata\profiles\$prof")
    foreach ($r in $roots) {
        $t = Get-Text (Join-Path $r 'user_settings.config')
        if (-not $t) { continue }
        Add-Head 'THE GAME''S SETTINGS'
        foreach ($k in 'screen_resolution', 'render_resolution', 'fullscreen', 'borderless_fullscreen', 'vsync', 'framerate_limit_enabled', 'framerate_limit', 'vertical_fov', 'render_backend', 'reflex_mode', 'anti_lag', 'prefer_hdr', 'adapter_index', 'hdr_enabled', 'graphics_preset', 'texture_quality', 'object_lod_quality', 'lighting_and_material_quality', 'particle_quality', 'shadows', 'reflection_quality', 'terrain_quality', 'space_quality', 'volumetric_fog_quality', 'volumetric_clouds_quality', 'scatter_density', 'view_distance', 'upscaling_method', 'upscaling_quality', 'ssgi_enabled', 'ssao_enabled', 'ssr_enabled', 'taa_enabled', 'async_compute', 'screen_brightness', 'ui_brightness', 'audio_volume', 'sfx_volume', 'music_volume', 'dialogue_volume', 'midnight_mode') {
            $m = [regex]::Match($t, "(?m)^\s*$k = (?:\[\s*([^\]]*?)\s*\]|([^\r\n]+))")
            if ($m.Success) { Add-Fact $k (($m.Groups[1].Value + $m.Groups[2].Value) -replace '\s+', ' ' -replace '(\.\d\d)\d+', '$1').Trim('"') }
        }
        break
    }
    foreach ($r in $roots) {
        $t = Get-Text (Join-Path $r 'cloud\input_settings.config')
        if (-not $t) { continue }
        $keys = @('Key bindings that differ from the game''s own', ''); $group = ''; $act = ''; $trig = ''; $dev = ''
        foreach ($l in ($t -split "`r?`n")) {
            if ($l -match '^(\w+) = \{') { $group = $Matches[1] }
            elseif ($l -match '^\t(\w+) = \[') { $act = $Matches[1] }
            elseif ($l -match '^\s+trigger = "(\w+)"') { $trig = $Matches[1] }
            elseif ($l -match '^\s+device_type = "(\w+)"') { $dev = $Matches[1] }
            elseif ($l -match '^\s+input = "([^"]*)"') { $keys += ('{0,-46} {1,-10} {2} ({3})' -f "$group.$act", $trig, $Matches[1], $dev) }
        }
        if ($keys.Count -gt 2) { [void]$extra.Add([pscustomobject]@{ Rel = 'KEYS.txt'; Name = 'KEYS.txt'; Dir = ''; Text = ($keys -join "`r`n") }) }
        break
    }

    # controllers and the lobby, from the Steam helper's log: only these lines
    if ($src) {
        $st = @((Get-Text (Join-Path $src 'steam-broker.log')) -split "`r?`n" | Where-Object { $_ -match '^broker: (Steam Input|Play with strangers|CreateLobby|JoinLobby|refused|Steam''s overlay|shutdown)' } | Select-Object -Unique -First 15)
        if ($st.Count) { Add-Head 'STEAM, as HellForge passed it on'; foreach ($l in $st) { [void]$pcInfo.Add('  ' + $l) } }
    }

    # is the pack in HellForge as we made it? co-op needs every file the same
    Invoke-Part 'Cookie''s Jar' {
        Add-Head "COOKIE'S JAR"
        $bk = @('MyDocuments', 'UserProfile', 'LocalApplicationData' | ForEach-Object { [Environment]::GetFolderPath($_) } | Where-Object { $_ } | ForEach-Object { Get-ChildItem -LiteralPath (Join-Path $_ 'CookiesJar-backups') -Directory -ErrorAction SilentlyContinue } | Sort-Object Name -Descending | Select-Object -First 5)
        if ($bk.Count) { Add-Fact 'installer was used' (($bk | ForEach-Object { $_.Name }) -join ', ') }
        $sums = Join-Path $here 'files.sha256'
        if (-not (Test-Path -LiteralPath $sums)) { Add-Fact 'this pack folder' 'not whole or not the release (no files.sha256): the mods were not compared'; return }
        Write-Host 'Comparing the pack''s mods in HellForge with the pack ...'
        Add-Fact 'this pack folder' (Get-Text (Join-Path $here 'VERSION.txt')).Trim()
        $byId = @{}
        foreach ($d in @(Get-ChildItem -LiteralPath (Join-Path $hf 'mods') -Directory -ErrorAction SilentlyContinue)) {
            $id = Get-Match (Get-Text (Join-Path $d.FullName 'hellforge-mod.json')) '"id"\s*:\s*"([^"]+)"'; if ($id) { $byId[$id] = $d.FullName }
        }
        $zipped = @{}          # a mod can also lie there as a zip
        Add-Type -AssemblyName System.IO.Compression.FileSystem
        foreach ($f in @(Get-ChildItem -LiteralPath (Join-Path $hf 'mods') -Filter '*.zip' -File -ErrorAction SilentlyContinue)) {
            $z = $null
            try {
                $z = [IO.Compression.ZipFile]::OpenRead($f.FullName)
                foreach ($en in @($z.Entries | Where-Object { $_.Name -ieq 'hellforge-mod.json' } | Select-Object -First 1)) { $sr = New-Object IO.StreamReader($en.Open()); $id = Get-Match $sr.ReadToEnd() '"id"\s*:\s*"([^"]+)"'; $sr.Dispose(); if ($id) { $zipped[$id] = $f.Name } }
            } catch {} finally { if ($z) { $z.Dispose() } }
        }
        $want = @{}
        foreach ($l in ((Get-Text $sums) -split "`r?`n")) { if ($l -match '^([0-9a-f]{64})  mods/([^/]+)/(.+)$') { if (-not $want.ContainsKey($Matches[2])) { $want[$Matches[2]] = @{} }; $want[$Matches[2]][$Matches[3]] = $Matches[1] } }
        $sha = [Security.Cryptography.SHA256]::Create(); $same = 0; $lines = @(); $missingMods = @(); $asZip = @()
        foreach ($name in ($want.Keys | Sort-Object)) {
            $mine = Join-Path $here "mods\$name"
            $text = Get-Text (Join-Path $mine 'hellforge-mod.json'); $id = Get-Match $text '"id"\s*:\s*"([^"]+)"'
            if (-not $id) { $lines += "  ${name}: missing in the pack folder itself (not unpacked, or taken away by an antivirus)"; continue }
            if (-not $byId.ContainsKey($id) -and $zipped.ContainsKey($id)) { $asZip += "$name ($($zipped[$id]))"; continue }
            if (-not $byId.ContainsKey($id)) { $missingMods += $name; continue }
            $have2 = $byId[$id]; $v1 = Get-Match $text '"version"\s*:\s*"([^"]+)"'; $v2 = Get-Match (Get-Text (Join-Path $have2 'hellforge-mod.json')) '"version"\s*:\s*"([^"]+)"'
            if ($v1 -ne $v2) { $lines += "  ${name}: version $v2 in HellForge, $v1 in the pack"; continue }
            $gone = @(); $diff = @(); $more = @()
            foreach ($rel in $want[$name].Keys) {
                $file = Join-Path $have2 $rel.Replace('/', '\')
                $fi = New-Object IO.FileInfo($file)
                if (-not $fi.Exists) { $gone += $rel; continue }
                if ($fi.Length -gt 4MB) { $o = New-Object IO.FileInfo((Join-Path $mine $rel.Replace('/', '\'))); if ($o.Exists -and $o.Length -ne $fi.Length) { $diff += $rel }; continue }      # big ones: only the size, to be quick
                $s = [IO.File]::Open($file, 'Open', 'Read', 'ReadWrite'); try { $h = [BitConverter]::ToString($sha.ComputeHash($s)).Replace('-', '').ToLowerInvariant() } finally { $s.Dispose() }
                if ($h -ne $want[$name][$rel]) { $diff += $rel }
            }
            foreach ($f in (Get-ChildItem -LiteralPath $have2 -Recurse -File -Force -ErrorAction SilentlyContinue)) { $rel = $f.FullName.Substring($have2.Length + 1).Replace('\', '/'); if (-not $want[$name].ContainsKey($rel)) { $more += $rel } }
            if ($gone.Count + $diff.Count + $more.Count -eq 0) { $same++; continue }
            $lines += "  $name $v2`: $($gone.Count) file(s) missing, $($diff.Count) different, $($more.Count) extra: $((@($gone) + @($diff) + @($more) | Select-Object -First 4) -join ', ')"
        }
        Add-Fact 'mods exactly as made' "$same of $($want.Count)"
        if ($asZip.Count) { Add-Fact 'there as a zip' (($asZip -join ', ') + ', not compared') }
        if ($missingMods.Count) { Add-Fact 'not in HellForge' ($missingMods -join ', ') }
        foreach ($l in $lines) { [void]$pcInfo.Add($l) }
        if ($lines.Count) { Add-Look "$($lines.Count) mod(s) of the pack are not the way this pack has them (co-op needs them the same): see PC.txt" }
        if ($missingMods.Count -and $missingMods.Count -lt $want.Count) { Add-Look "$($missingMods.Count) mod(s) of the pack are not in HellForge: see PC.txt" }
    }
}

# ---------- the sessions before: since when does it happen, and what changed? ----------
$history = New-Object Collections.ArrayList
function Get-ModTable([string]$dir) {
    $h = @{}
    try { foreach ($m in @((Get-Text (Join-Path $dir 'session-mods.json') | ConvertFrom-Json).mods)) { $h["$($m.id)"] = [pscustomobject]@{ Name = $(if ("$($m.id)" -like 'pack.*') { ("$($m.folder)" -split '[\\/]')[-1] } else { "$($m.id)" }); Version = "$($m.version)"; Hash = "$($m.hash)$($m.choice)" } } } catch {}
    return $h
}
$changes = New-Object Collections.ArrayList
if ($src) {
    $goodOne = $null
    for ($i = 0; $i -lt $sessions.Count; $i++) {
        $dir = $sessions[$i].FullName; $e = Get-Ending $dir; $spot = ''
        if ($e.Bad) {
            $lt = Get-Text (Join-Path $dir 'modloader.log'); if (-not $lt) { $lt = Get-Text (Join-Path $dir 'game\modloader.log') }
            $spot = Get-Match $lt 'crash: by module: at (\S+?);'
        }
        [void]$history.Add(('  {0} {1:yyyy-MM-dd HH:mm}  {2,7}  {3} {4}' -f $(if ($i -eq $Session) { '>' } else { ' ' }), $sessions[$i].LastWriteTime, (Format-Length $e.Seconds), $e.Text, $(if ($spot) { "at $spot" })).TrimEnd())
        if ($i -gt $Session -and $null -eq $goodOne -and $e.Code -eq '0x00000000') { $goodOne = $i }
    }
    if ($null -ne $goodOne) {
        $a = Get-ModTable $sessions[$goodOne].FullName; $b = Get-ModTable $src
        if ($a.Count -and $b.Count) {
            [void]$changes.Add("MODS CHANGED since the last session before it that ended well ($($sessions[$goodOne].LastWriteTime.ToString('yyyy-MM-dd HH:mm'))):")
            $n = 0
            foreach ($id in ($b.Keys | Sort-Object)) {
                if (-not $a.ContainsKey($id)) { $n++; [void]$changes.Add("  new:     $($b[$id].Name) $($b[$id].Version)") }
                elseif ($a[$id].Hash -ne $b[$id].Hash) { $n++; [void]$changes.Add("  changed: $($b[$id].Name) $($a[$id].Version) -> $($b[$id].Version)") }
            }
            foreach ($id in ($a.Keys | Sort-Object)) { if (-not $b.ContainsKey($id)) { $n++; [void]$changes.Add("  gone:    $($a[$id].Name) $($a[$id].Version)") } }
            if (-not $n) { [void]$changes.Add('  nothing') }
        }
    }
}
while ($pcInfo.Count -and -not $pcInfo[0]) { $pcInfo.RemoveAt(0) }
if ($pcInfo.Count) { [void]$extra.Add([pscustomobject]@{ Rel = 'PC.txt'; Name = 'PC.txt'; Dir = ''; Text = ($pcInfo -join "`r`n") }) }

foreach ($x in $extra) { [void]$texts.Add($x) }
if ($texts.Count -eq 0) { Stop-WithMessage 'nothing to send: no logs, and the facts about the PC were left out.' }
$size = ($texts | ForEach-Object { $_.Text.Length } | Measure-Object -Sum).Sum / 1MB
Write-Host ('Cleaning {0} logs ({1:N1} MB){2} ...' -f $texts.Count, $size, $(if ($size -gt 8) { ', this can take a minute' }))

# ---------- cleaning ----------
$counts = [ordered]@{ 'user name' = 0; 'PC name' = 0; 'Steam account number' = 0; 'Steam lobby' = 0; 'network address' = 0; 'e-mail address' = 0; 'country' = 0; 'sign-in code' = 0 }
$generic = @('user','users','admin','administrator','owner','public','default','guest','test','home','pc','desktop','windows','game','steam','local','player')
$userName = [Environment]::UserName
$pcName = [Environment]::MachineName
$rxUserPath = [regex]'(?i)([A-Z]:(?:\\\\|\\|/)Users(?:\\\\|\\|/))([^\\/"''<>|:*?\r\n]+)'
# a Steam account number as people see it, and the same number in hex (the game and HellForge write players that way)
$rxHome = [regex]'((?:/|\\\\|\\)(?:home|run/media|media)(?:/|\\\\|\\))([^\\/"''<>|:*?\s]+)'
$rxSteam = [regex]'(?i)(?<!\d)7656119\d{10}(?!\d)|(?<![0-9a-f])(?:0x)?0?1100001[0-9a-f]{8}(?![0-9a-f])'
$rxSteam3 = [regex]'(?i)\[?U:1:(\d{4,10})\]?|\bSTEAM_[01]:([01]):(\d{3,10})\b'
$players = @{}
function Get-PlayerNumber([string]$s) {
    if ($s -match '^\d{17}$') { return [uint64]$s }
    return [Convert]::ToUInt64(($s -replace '(?i)^0x', ''), 16)
}
function Get-PlayerTag([uint64]$id) {
    # the same player gets the same tag in every file, so co-op logs still make sense
    if (-not $players.ContainsKey($id)) { $players[$id] = '<player-' + ($players.Count + 1) + '>' }
    return $players[$id]
}
$rxLobby = [regex]'(?<!\d)10977524\d{10}(?!\d)'          # a Steam lobby
$lobbies = @{}
$SteamBase = [uint64]([decimal]17825793 * 4294967296)          # where Steam starts counting players
$rxIp = [regex]'(?<![\d.])(\d{1,3})\.(\d{1,3})\.(\d{1,3})\.(\d{1,3})(?![\d.])'
$rxIp6 = [regex]'(?i)(?<![0-9a-f:.])(?:[23][0-9a-f]{3}|f[cde][0-9a-f]{2}):(?:[0-9a-f]{0,4}:){2,6}[0-9a-f]{1,4}(?![0-9a-f:])'
$rxVersionWord = [regex]'(?i)(version|driver|engine|build|sdk|ver|v)\W{0,3}$'
$rxMail = [regex]'[A-Za-z0-9._%+-]{1,64}@(?:[A-Za-z0-9-]{1,63}\.){1,6}[A-Za-z]{2,24}'
$rxCountry = [regex]'(?i)(\bcountry(?:[_ ]?code)?"?\s*[:=]\s*"?)([A-Z]{2})\b(?!["\w])|(\bcountry(?:[_ ]?code)?"?\s*[:=]\s*")([A-Z]{2})(?=")'
$rxToken = [regex]'\beyJ[A-Za-z0-9_-]{16,}(?:\.[A-Za-z0-9_-]+){0,2}'
$rxSecret = [regex]'(?i)((?:session[_ ]?ticket|entity[_ ]?token|access[_ ]?token|refresh[_ ]?token|auth[_ ]?ticket|authorization|bearer|password|api[_ -]?key)"?\s*[:= ]\s*"?(?:bearer\s+)?)([A-Za-z0-9+/_=.|-]{20,})'
$rxUserWord = $null
$words = @(@($userName, $(if ($env:USERPROFILE) { Split-Path -Leaf $env:USERPROFILE })) | Where-Object { $_ -and $_.Length -ge 4 -and $generic -notcontains $_.ToLowerInvariant() } | Select-Object -Unique)
if ($words.Count) { $rxUserWord = [regex]('(?i)(?<![A-Za-z0-9])(?:' + (($words | ForEach-Object { [regex]::Escape($_) }) -join '|') + ')(?![A-Za-z0-9])') }
$rxPc = $null
if ($pcName -and $pcName.Length -ge 3 -and ($generic -notcontains $pcName.ToLowerInvariant())) { $rxPc = [regex]('(?i)' + [regex]::Escape($pcName)) }

# the players first, over all files: some logs use only the short form of an account number
foreach ($t in $texts) { foreach ($m in $rxSteam.Matches($t.Text)) { [void](Get-PlayerTag (Get-PlayerNumber $m.Value)) } }
$short = @{}
foreach ($id in @($players.Keys)) { if ($id -gt $SteamBase) { $short[[string]($id - $SteamBase)] = $id } }
$rxShort = $null
$shortNames = @($short.Keys | Where-Object { $_.Length -ge 6 })
if ($shortNames.Count -gt 0) { $rxShort = [regex]('(?<![\d.])(?:' + ($shortNames -join '|') + ')(?![\d.])') }

function Clean-Text([string]$t) {
    if (-not $t) { return '' }
    $t = $rxUserPath.Replace($t, {
        param($m)
        if ($m.Groups[2].Value -eq '<user>' -or $m.Groups[2].Value -ieq 'Public') { return $m.Value }
        $script:counts['user name']++
        return $m.Groups[1].Value + '<user>'
    })
    $t = $rxHome.Replace($t, { param($m) $script:counts['user name']++; $m.Groups[1].Value + '<user>' })
    if ($rxUserWord) { $t = $rxUserWord.Replace($t, { param($m) $script:counts['user name']++; '<user>' }) }
    if ($rxPc) { $t = $rxPc.Replace($t, { param($m) $script:counts['PC name']++; '<pc>' }) }
    $t = $rxSteam.Replace($t, { param($m) $script:counts['Steam account number']++; Get-PlayerTag (Get-PlayerNumber $m.Value) })
    $t = $rxSteam3.Replace($t, {
        param($m)
        $script:counts['Steam account number']++
        if ($m.Groups[1].Success) { $n = [uint64]$m.Groups[1].Value } else { $n = 2 * [uint64]$m.Groups[3].Value + [uint64]$m.Groups[2].Value }
        return (Get-PlayerTag ($SteamBase + $n))
    })
    if ($rxShort) { $t = $rxShort.Replace($t, { param($m) $script:counts['Steam account number']++; Get-PlayerTag $short[$m.Value] }) }
    $t = $rxLobby.Replace($t, { param($m) $script:counts['Steam lobby']++; if (-not $lobbies.ContainsKey($m.Value)) { $lobbies[$m.Value] = '<lobby-' + ($lobbies.Count + 1) + '>' }; $lobbies[$m.Value] })
    if ($t.IndexOf('@') -ge 0) { $t = $rxMail.Replace($t, { param($m) $script:counts['e-mail address']++; '<email>' }) }
    $t = $rxToken.Replace($t, { param($m) $script:counts['sign-in code']++; '<code>' })
    $t = $rxSecret.Replace($t, { param($m) $script:counts['sign-in code']++; $m.Groups[1].Value + '<code>' })
    $t = $rxCountry.Replace($t, { param($m) $script:counts['country']++; $m.Groups[1].Value + $m.Groups[3].Value + '<country>' })
    $t = $rxIp6.Replace($t, { param($m) $script:counts['network address']++; '<ip>' })
    $whole = $t
    $t = $rxIp.Replace($t, {
        param($m)
        foreach ($g in 1..4) { if ([int]$m.Groups[$g].Value -gt 255) { return $m.Value } }
        $first = [int]$m.Groups[1].Value
        if ($first -eq 0 -or $first -eq 127) { return $m.Value }
        $before = $whole.Substring([Math]::Max(0, $m.Index - 12), [Math]::Min(12, $m.Index))
        if ($rxVersionWord.IsMatch($before)) { return $m.Value }
        $script:counts['network address']++
        return '<ip>'
    })
    return $t
}
foreach ($t in $texts) {
    $t.Text = Clean-Text $t.Text
    $t.Rel = (Clean-Text $t.Rel) -replace '[<>]', '_'
}

# ---------- the summary: how it ended, in a few lines ----------
function Get-Log([string]$name) {
    foreach ($t in $texts) { if ($t.Name -ieq $name) { return $t } }
    return $null
}
$windows = '^(?i)(ntdll|kernelbase|kernel32|ucrtbase|msvcrt|msvcp\w*|vcruntime\w*|user32|win32u|gdi32\w*|combase|rpcrt4|sechost|dbgcore|dbghelp|x)$'
$gameOwn = '^(?i)(helldivers2|game|hellforge_modloader)$'
$sum = New-Object Collections.ArrayList
$screen = New-Object Collections.ArrayList
$loader = Get-Log 'modloader.log'
$sessionLog = Get-Log 'session.log'
$consoles = @($texts | Where-Object { $_.Name -like 'console_*' })
[void]$sum.Add("HOW IT ENDED: $($ending.Text)$(if ($ending.Code) { " (code $($ending.Code))" })$(if ($null -ne $ending.Seconds) { ", after $(Format-Length $ending.Seconds)" })")
if ($stillOpen) { [void]$sum.Add('NOTE: the game was still open when this zip was made; the logs may be cut short.') }
$lookAt = $sum.Count
if ($history.Count) { [void]$sum.Add(''); [void]$sum.Add('THE SESSIONS HELLFORGE STILL HAS, newest first (> = this one):'); foreach ($l in $history) { [void]$sum.Add($l) } }
if ($changes.Count) { [void]$sum.Add(''); foreach ($l in ($changes | Select-Object -First 60)) { [void]$sum.Add((Clean-Text $l)) } }

$notes = @(); $quitOnly = $false
if ($loader) {
    $notes = @($loader.Text -split "`r?`n" | Where-Object { $_ -match '\bcrash: |\bcrash dump: |saw no job finish|still full after' })
    $firstAt = Get-Match ($notes -join "`n") 'crash: [0-9a-f]{8} on thread \d+ at (\S+)'
    $at = Get-Match ($notes -join "`n") '(\d\d:\d\d:\d\d)\.\d+ crash: [0-9a-f]{8} on thread'
    if ($at -and $gpuTimes.Count) {
        $end = $sessions[$Session].LastWriteTimeUtc
        $crashAt = [DateTime]::SpecifyKind($end.Date + [TimeSpan]::Parse($at), 'Utc'); if ($crashAt -gt $end.AddMinutes(5)) { $crashAt = $crashAt.AddDays(-1) }
        $firstGpu = ($gpuTimes | Sort-Object | Select-Object -First 1)
        $gap = [int]($crashAt.ToLocalTime() - $firstGpu).TotalSeconds
        if ($gap -ge 0 -and $gap -le 120) { Add-Look "the graphics driver reported its first fault $gap s BEFORE the game crashed: the crash is probably the result of a graphics fault, and the file named in the crash note only the place where it showed" }
    }
    $quitOnly = ($firstAt -eq 'helldivers2.exe+0x626296')
}
[void]$sum.Add('')
[void]$sum.Add('CRASH NOTE (modloader.log):')
if (-not $loader) { [void]$sum.Add('  modloader.log was not found in this session') }
elseif ($notes.Count -eq 0) { [void]$sum.Add('  none') }
else {
    $first = [regex]::Match(($notes -join "`n"), 'crash: ([0-9a-f]{8}) on thread \d+ at (\S+)(?: \([^)]*\))?,? ?((?:reading|writing|running)[^;]*)?')
    $by = Get-Match ($notes -join "`n") 'crash: by module: at (\S+?);'
    if (-not $by) { $by = $first.Groups[2].Value }
    if ($first.Success) {
        [void]$sum.Add("  where: $by   kind: $($first.Groups[1].Value) $($first.Groups[3].Value)".TrimEnd())
        [void]$screen.Add("Crash note found: $by")
    }
    $drivers = '(?i)^(nvwgf2um|nvoglv|nvlddmkm|nvgpucomp|amdxc|amdxx|atidxx|atiumd|amdxn|igd|igc|intelwgf|d3d12|dxgi\b)'
    $overlays = '(?i)^(RTSSHooks|DiscordHook|GameOverlayRenderer|nvspcap|amdihk|graphics-hook|medal|owclient|owutils|SpecialK|ReShade|LosslessScaling|bdcam|fraps|XSplit)'
    if ($by -match $drivers) { Add-Look "the crash happened inside the graphics driver or DirectX ($by)" }
    if ($by -match $overlays) { Add-Look "the crash happened inside an overlay or recording program ($by): try once without it" }
    if ($quitOnly) { [void]$sum.Add('  This is the known crash of the game itself while it closes; no mod causes it.') }
    $mods = @{}
    foreach ($n in $notes) { foreach ($m in [regex]::Matches($n, '([A-Za-z0-9_.\-]+)\.(?:dll|exe)\+0x')) { $b = $m.Groups[1].Value; if ($b -notmatch $windows -and $b -notmatch $gameOwn) { $mods[$b.ToLowerInvariant()] = $true } } }
    if ($mods.Count) { [void]$sum.Add('  other files named in it (named is not guilty): ' + (($mods.Keys | Sort-Object) -join ', ')) }
    [void]$sum.Add('')
    foreach ($n in ($notes | Select-Object -First 12)) { if ($n.Length -gt 700) { $n = $n.Substring(0, 700) + ' ...' }; [void]$sum.Add('  ' + $n) }
}
# some mods note a crash themselves, and which part of them was at work
$own = @()
foreach ($t in ($texts | Where-Object { $_.Name -like 'mod-*.log' })) {
    foreach ($l in @($t.Text -split "`r?`n" | Where-Object { $_ -match '\bcrash\?' } | Select-Object -First 4)) { if ($l.Length -gt 400) { $l = $l.Substring(0, 400) + ' ...' }; $own += "  $($t.Name): $($l.Trim())" }
}
if ($own.Count) { [void]$sum.Add(''); [void]$sum.Add('WHAT MODS NOTED ABOUT IT THEMSELVES:'); foreach ($l in $own) { [void]$sum.Add($l) } }
[void]$sum.Add('')
[void]$sum.Add("GAME'S OWN ERROR (console log):")
if ($consoles.Count -eq 0) { [void]$sum.Add('  no console log found (is "Engine log" off in HellForge''s settings?)') }
foreach ($c in $consoles) {
    $err = [regex]::Match($c.Text, '(?m)^.*\[Engine Error\].*$')
    if (-not $err.Success) { [void]$sum.Add("  none in $($c.Rel)"); continue }
    [void]$sum.Add('  ' + $err.Value.Trim())
    $tail = $c.Text.Substring($err.Index)
    $ctx = Get-Match $tail 'Error context[ \t]*\r?\n-+[ \t]*\r?\n[ \t]*(\S[^\r\n]*)'
    if ($ctx) { if ($ctx.Length -gt 300) { $ctx = $ctx.Substring(0, 300) + ' ...' }; [void]$sum.Add('  context: ' + $ctx) }
    foreach ($k in 'Thread name', 'game_state', 'player_count', 'planet_id', 'thumbnail_generation_state', 'host_gpu_name') { $v = Get-Match $tail "(?m)^$k\s*:\s*(.+)$"; if ($v) { [void]$sum.Add("  ${k}: $v") } }
    [void]$sum.Add('  the last lines before it:')
    $head = $c.Text.Substring(0, $err.Index)
    if ($head.Length -gt 6000) { $head = $head.Substring($head.Length - 6000) }
    foreach ($l in @($head -split "`r?`n" | Where-Object { $_.Trim() } | Select-Object -Last 8)) { if ($l.Length -gt 220) { $l = $l.Substring(0, 220) + ' ...' }; [void]$sum.Add('    ' + $l) }
}
# an error in a Lua script that nothing caught: 0xe24c4a02 is LuaJIT's own number for it
if (@($consoles | Where-Object { $_.Text -match '(?i)\[Engine Error\][^\r\n]*0xe24c4a02' }).Count) {
    $luaMods = @()
    try { $luaMods = @(@((@($texts | Where-Object { $_.Rel -ieq 'session-mods.json' })[0].Text | ConvertFrom-Json).mods) | ForEach-Object { Get-Match (("$($_.folder)" -split '[\\/]')[-1]) '(?i)^((?:Chef|Bingus)[ _-]Shared[ _-]Loader)' } | Where-Object { $_ } | ForEach-Object { $_ -replace '[_-]', ' ' } | Select-Object -Unique) } catch {}
    Add-Look "the game stopped on an error in a Lua script (0xe24c4a02), not on a graphics fault$(if ($luaMods.Count) { ". Switched on: $($luaMods -join ' and '). Try once with that off, nothing in Cookie's Jar needs it" } else { ': try once without your Lua mods' })"
}
# a processor with graphics of its own (Ryzen 7000 and later, most Intel) next to a real card: did the game take the right one?
$small = '(?i)Radeon\(TM\)( Vega \d+)?( \d+M)? Graphics|UHD Graphics|HD Graphics|Iris'
$cards = @()
if ($sessionLog) { $cards = @([regex]::Matches($sessionLog.Text, '(?m)\bGPU: ([^,\r\n]+), driver') | ForEach-Object { $_.Groups[1].Value } | Where-Object { $_ -match 'NVIDIA|AMD|Radeon|Intel' } | Select-Object -Unique) }
$used = ''
foreach ($c in $consoles) { $v = Get-Match $c.Text '(?m)^host_gpu_name\s*:\s*(.+)$'; if ($v) { $used = $v } }
if ($cards.Count -gt 1) {
    if ($used -match $small -and @($cards | Where-Object { $_ -notmatch $small }).Count) { Add-Look "the game ran on $used, the small graphics inside the processor, not on the real graphics card" }
    elseif (-not $used) { Add-Look "this PC has $($cards.Count) graphics units ($($cards -join '; ')): the logs do not say which one the game used" }
}
if ($look.Count) { $sum.InsertRange($lookAt, @('', 'WORTH A LOOK (a hint is not proof):') + @($look | ForEach-Object { '  - ' + (Clean-Text $_) })) }
[void]$sum.Add('')
[void]$sum.Add('SETUP:')
if ($sessionLog) {
    foreach ($l in ($sessionLog.Text -split "`r?`n")) { if ($l -match '^\S+ ((?:HellForge \d|System:|GPU:|Settings:|Mods: |Mod left out|Mod not loaded|Warning).*)$') { [void]$sum.Add('  ' + $Matches[1]) } }
} else { [void]$sum.Add('  session.log was not found') }
$result = $null
try { $result = (@($texts | Where-Object { $_.Rel -ieq 'result.json' })[0].Text | ConvertFrom-Json) } catch {}
$folders = @{}          # mods made of data only go by a number; their folder tells what they are
try { foreach ($m in @((@($texts | Where-Object { $_.Rel -ieq 'session-mods.json' })[0].Text | ConvertFrom-Json).mods)) { $folders["$($m.id)"] = ("$($m.folder)" -split '[\\/]')[-1] } } catch {}
if ($result -and $result.mods) {
    [void]$sum.Add('')
    [void]$sum.Add('MODS, in load order:')
    foreach ($m in @($result.mods.loaded)) {
        $id = "$m".Trim(); $line = '  ' + $id
        if ($id -like 'pack.*' -and $folders[($id -split ' ')[0]]) { $line += '   = ' + $folders[($id -split ' ')[0]] }
        [void]$sum.Add($line)
    }
    [void]$sum.Add("PROBLEMS HellForge had with mods: $(@($result.mods.problems).Count)")
    foreach ($m in @($result.mods.problems)) { [void]$sum.Add('  ' + ($m | ConvertTo-Json -Compress -Depth 4)) }
}
[void]$sum.Add('')
[void]$sum.Add('LINES THAT SPEAK OF TROUBLE in the mods'' logs (many are harmless):')
$hits = 0
foreach ($t in ($texts | Where-Object { $_.Name -like 'mod-*.log' -or $_.Name -like 'chef_loader*' })) {
    $bad = @($t.Text -split "`r?`n" | Where-Object { $_ -match '(?i)\b(fault|faults|exception|error|failed|fails|refused|could not|cannot)\b' -and $_ -notmatch '(?i)\b(0|no) (faults?|errors?|failed)\b|faults?[=: ]+0\b|errors?[=: ]+0\b|failed[=: ]+0\b' })
    if ($bad.Count -eq 0) { continue }
    $hits++
    [void]$sum.Add("  $($t.Rel): $($bad.Count)")
    foreach ($l in ($bad | Select-Object -First 2)) { if ($l.Length -gt 200) { $l = $l.Substring(0, 200) + ' ...' }; [void]$sum.Add('    ' + $l.Trim()) }
}
if ($hits -eq 0) { [void]$sum.Add('  none') }

# what should be there and is not
$missing = @()
if (-not $src) { $missing += 'a play session' }
else {
if (-not $loader) { $missing += 'modloader.log (the mods'' loader, with the crash note)' }
if (-not $sessionLog) { $missing += 'session.log' }
if ($consoles.Count -eq 0) { $missing += 'the game''s console log' }
if (@($texts | Where-Object { $_.Name -like 'mod-*.log' }).Count -eq 0) { $missing += 'the mods'' own logs' }
}

$dumpLines = @($dumps | ForEach-Object { Clean-Text ('left out on purpose (a copy of the game''s memory): {0}, {1:N0} KB' -f $_.Name, ($_.Length / 1KB)) })

# ---------- zip ----------
$utf8 = New-Object Text.UTF8Encoding($false)
Add-Type -AssemblyName System.IO.Compression.FileSystem
$stage = Join-Path ([IO.Path]::GetTempPath()) ('hd2-logs-' + [Guid]::NewGuid().ToString('N'))
$tempZip = "$stage.zip"
$zip = $null
try {
    foreach ($cap in 3100000, 1000000, 300000, 80000) {           # too big for the form: leave out more of the middle
        if (Test-Path -LiteralPath $stage) { Remove-Item -LiteralPath $stage -Recurse -Force }
        if (Test-Path -LiteralPath $tempZip) { Remove-Item -LiteralPath $tempZip -Force }
        [void](New-Item -ItemType Directory -Path $stage)
        $listing = @()
        foreach ($t in $texts) {
            $text = Limit-Text $t.Text $cap
            $cut = ''
            if ($text.Contains('[... middle left out by collect-logs ...]')) { $cut = ' (middle left out)' }
            $path = Join-Path $stage $t.Rel
            $dir = Split-Path -Parent $path
            if (-not (Test-Path -LiteralPath $dir)) { [void](New-Item -ItemType Directory -Path $dir -Force) }
            [IO.File]::WriteAllText($path, $text, $utf8)
            $listing += ('{0,9:N0} KB  {1}{2}' -f [Math]::Ceiling($text.Length / 1024), $t.Rel, $cut)
        }
        [IO.File]::WriteAllLines((Join-Path $stage 'SUMMARY.txt'), [string[]]$sum, $utf8)
        $report = @("collect-logs $ToolVersion", ('made (UTC): {0:yyyy-MM-dd HH:mm}' -f [DateTime]::UtcNow),
            $(if ($src) { "session: $($sessions[$Session].Name)  (number $Session, newest = 0), {0:yyyy-MM-dd HH:mm} local" -f $sessions[$Session].LastWriteTime } else { 'session: none' }),
            "sandbox: $(if ($null -eq $ending.Sandbox) { 'unknown' } elseif ($ending.Sandbox) { 'on' } else { 'off' })", '', 'replaced with placeholders:')
        foreach ($k in $counts.Keys) { $report += ('  {0,6}  {1}' -f $counts[$k], $k) }
        $report += ''
        $report += "files ($($listing.Count)), and SUMMARY.txt:"
        $report += $listing
        $report += ''
        $report += 'not found: ' + $(if ($missing.Count) { $missing -join '; ' } else { 'nothing, all the usual logs are here' })
        $report += $dumpLines
        $report += @($trouble | ForEach-Object { Clean-Text $_ })
        [IO.File]::WriteAllLines((Join-Path $stage 'REPORT.txt'), [string[]]$report, $utf8)

        # second look, at the files as they go into the zip: nothing personal may be left
        $left = 0
        foreach ($f in (Get-ChildItem -LiteralPath $stage -File -Recurse)) {
            $t = [IO.File]::ReadAllText($f.FullName) + "`n" + $f.FullName.Substring($stage.Length)
            $left += $rxSteam.Matches($t).Count + $rxLobby.Matches($t).Count + $rxSteam3.Matches($t).Count + $rxMail.Matches($t).Count + $rxToken.Matches($t).Count + $rxCountry.Matches($t).Count
            if ($rxShort) { $left += $rxShort.Matches($t).Count }
            if ($rxPc) { $left += $rxPc.Matches($t).Count }
            if ($rxUserWord) { $left += $rxUserWord.Matches($t).Count }
            foreach ($m in $rxHome.Matches($t)) { if ($m.Groups[2].Value -ne '<user>') { $left++ } }
            foreach ($m in $rxUserPath.Matches($t)) { if ($m.Groups[2].Value -ne '<user>' -and $m.Groups[2].Value -ine 'Public') { $left++ } }
        }
        if ($left -gt 0) { Stop-WithMessage "$left personal detail(s) could not be removed. No zip was made. Please tell us in the bug form: $BugForm" }
        [IO.Compression.ZipFile]::CreateFromDirectory($stage, $tempZip, [IO.Compression.CompressionLevel]::Optimal, $false)
        if ((Get-Item -LiteralPath $tempZip).Length -le $ZipLimit) { break }
    }
    # to the Desktop; if Windows does not let us write there, next to this script, in Documents or in the user folder
    $name = 'HD2-logs-{0:yyyyMMdd-HHmmss}.zip' -f (Get-Date)
    $targets = @()
    if ($Out) { $targets += $Out } else {
        $targets += [Environment]::GetFolderPath('Desktop'), $here, [Environment]::GetFolderPath('MyDocuments'), [Environment]::GetFolderPath('UserProfile')
    }
    foreach ($target in $targets) {
        if (-not $target) { continue }
        try {
            if (-not (Test-Path -LiteralPath $target)) { [void](New-Item -ItemType Directory -Path $target -Force) }
            $zip = Join-Path $target $name
            Copy-Item -LiteralPath $tempZip -Destination $zip -Force -ErrorAction Stop
            if (-not (Test-Path -LiteralPath $zip)) { throw 'not there' }
            break
        } catch { Write-Host "Could not write to $target" -ForegroundColor Yellow; $zip = $null }
    }
} finally {
    Remove-Item -LiteralPath $stage -Recurse -Force -ErrorAction SilentlyContinue
    Remove-Item -LiteralPath $tempZip -Force -ErrorAction SilentlyContinue
}
if (-not $zip) { Stop-WithMessage 'the zip could not be saved anywhere.' }

$mb = [Math]::Round((Get-Item -LiteralPath $zip).Length / 1MB, 2)
Write-Host ''
Write-Host "Done: $zip  ($mb MB, $($texts.Count) files)" -ForegroundColor Green
foreach ($s in $screen) { Write-Host $s }
if (($counts.Values | Measure-Object -Sum).Sum) { Write-Host 'Replaced with placeholders:' } else { Write-Host 'Nothing personal was in these logs.' }
foreach ($k in $counts.Keys) { if ($counts[$k]) { Write-Host ('  {0,6}  {1}' -f $counts[$k], $k) } }
if ($look.Count) { Write-Host 'Worth a look:'; foreach ($l in $look) { Write-Host "  - $l" -ForegroundColor Yellow } }
if ($missing.Count) { Write-Host "Not found in this session: $($missing -join '; '). Send the zip anyway, it still helps." -ForegroundColor Yellow }
foreach ($t in $trouble) { Write-Host "Note: $t" -ForegroundColor Yellow }
if ($mb -gt 9.5) { Write-Host 'Note: the zip is over the form limit of 10 MB. Tell us in the form and we will find another way.' -ForegroundColor Yellow }
Write-Host 'Inside the zip, SUMMARY.txt says how it ended, PC.txt has the facts about the PC, REPORT.txt lists every file.'
Write-Host "Attach the zip to the bug form: $BugForm"
if (-not $NoPause) {
    try { Start-Process -FilePath (Join-Path $env:SystemRoot 'explorer.exe') -ArgumentList ('/select,"{0}"' -f $zip) } catch {}      # shows you the file
    [void](Read-Host 'Press Enter to close')
}
