<#
  undo.ps1  -  takes back the last install (or uninstall) of Cookie's Jar.
  Run undo.cmd (double-click) or:

      powershell -ExecutionPolicy Bypass -File undo.ps1

  It uses the backup that install.cmd / uninstall.cmd made in Documents\CookiesJar-backups:
    - mods the install added are removed,
    - mods of yours it replaced, or that were removed, come back from their copies,
    - the switches and the order of your list go back to how they were.
  Mods you added yourself since then stay. It shows what it will do and asks first.
  Run it again to go one step further back.
#>
param(
    [string]$Install,        # HellForge folder (default: Documents\HellForge)
    [string]$Cli,            # HellForge.Cli.exe, if it is not inside that folder
    [string]$BackupTo,       # folder with the backups, if you chose another one
    [string]$Backup,         # one backup by its folder name (see -List); default: the newest not taken back yet
    [switch]$List,           # show the backups and stop
    [switch]$Yes,            # do not ask
    [switch]$NoPause
)
if ("$($ExecutionContext.SessionState.LanguageMode)" -ne 'FullLanguage') {
    Write-Host 'STOPPED: Windows runs this script only in a locked-down mode (Smart App Control in Windows 11, or a rule on a work or school PC). Nothing was changed.' -ForegroundColor Red
    Write-Host 'MANUAL.md in this folder says how to do it by hand.'
    if (-not $NoPause) { $null = Read-Host 'Press Enter to close' }
    exit 1
}
# letters, dates and numbers the same on every PC: Turkish Windows, for one, does not take I and i for the same letter
[Threading.Thread]::CurrentThread.CurrentCulture = [Globalization.CultureInfo]::InvariantCulture
$ErrorActionPreference = 'Continue'
# anything unexpected: say so and keep the window open
trap {
    Write-Host ''
    Write-Host "STOPPED by an unexpected error: $($_.Exception.Message)" -ForegroundColor Red
    Write-Host 'Please send us a picture of this window through the bug form: https://tally.so/r/bZkM5g'
    if (-not $NoPause) { [void](Read-Host 'Press Enter to close') }
    exit 1
}

function Finish([int]$code) {
    if (-not $NoPause) { [void](Read-Host 'Press Enter to close') }
    exit $code
}
function Stop-WithMessage([string]$msg) {
    Write-Host ''
    Write-Host "STOPPED: $msg" -ForegroundColor Red
    Finish 1
}
function Invoke-Cli([string[]]$a) {
    $out = & $script:CliPath @a 2>&1 | ForEach-Object { "$_" }
    $script:CliExit = $LASTEXITCODE
    return $out
}
function Invoke-CliJson([string[]]$a) {
    $out = Invoke-Cli $a
    if ($script:CliExit -ne 0) { return $null }
    try { return (($out -join "`n") | ConvertFrom-Json) } catch { return $null }
}

$here = Split-Path -Parent $MyInvocation.MyCommand.Path
. (Join-Path $here 'backup-lib.ps1')
if (-not $List -and -not (Enter-OnlyOne)) { Stop-WithMessage 'another Cookie''s Jar window is still working. Wait until it is done, then try again. Nothing was changed.' }

$candidates = @()
if ($Install) {      # a folder named by hand is the only one looked at: never fall back to another HellForge
    if (-not (Test-Path -LiteralPath $Install -PathType Container)) { Stop-WithMessage "there is no folder $Install. Nothing was changed." }
    $candidates += $Install
} else { $candidates += @(Get-HellForgePlaces) }
$hf = $null
foreach ($c in $candidates) {
    if ($c -and (Test-Path -LiteralPath (Join-Path $c 'hellforge-install.json'))) { $hf = (Resolve-Path -LiteralPath $c).Path; break }
}
if (-not $hf -and -not $NoPause) {
    $typed = (Read-Host 'HellForge folder not found. Paste its path (the folder with HellForge.exe)').Trim().Trim('"')
    if ($typed -and (Test-Path -LiteralPath (Join-Path $typed 'hellforge-install.json'))) { $hf = (Resolve-Path -LiteralPath $typed).Path }
}
if (-not $hf) { Stop-WithMessage 'no HellForge installation found.' }
$script:CliPath = $Cli
if (-not $script:CliPath) { $script:CliPath = Join-Path $hf 'app\cli\HellForge.Cli.exe' }
if (-not (Test-Path -LiteralPath $script:CliPath)) { Stop-WithMessage "HellForge's tool was not found at $($script:CliPath)." }
Write-Host "HellForge: $hf"

$running = @(Get-Process helldivers2, HellForge.Session -ErrorAction SilentlyContinue)
if ($running.Count -gt 0 -and -not $List) { Stop-WithMessage 'the game or a HellForge session is running. Close it and run this again.' }

$before = Invoke-CliJson @('mods', '--install', $hf)
if (-not $before) { Stop-WithMessage 'HellForge could not list your mods.' }
$have = @{}
foreach ($m in $before.mods) { $have[$m.id] = $m }

# ---------- which backup ----------
$places = @(Get-BackupPlaces $BackupTo)
$roots = @($places | Where-Object { Test-Path -LiteralPath $_ -PathType Container })
$root = $places[0]; if ($roots.Count) { $root = $roots -join ' and ' }
$all = @()
if ($roots.Count) {
    foreach ($d in (Get-ChildItem -LiteralPath $roots -Directory | Sort-Object { if ($_.Name -match '^(25\d\d)(.*)$') { "$([int]$Matches[1] - 543)$($Matches[2])" } else { $_.Name } } -Descending)) {      # before 0.2.8, Thai Windows wrote the Thai year
        $f = Join-Path $d.FullName 'backup.json'
        if (-not (Test-Path -LiteralPath $f)) { continue }
        try { $b = Get-Content -LiteralPath $f -Raw -Encoding UTF8 | ConvertFrom-Json } catch { continue }
        if ("$($b.install)" -ne $hf) { continue }
        $all += [pscustomobject]@{ Name = $d.Name; Path = $d.FullName; Data = $b; Done = (Test-Path -LiteralPath (Join-Path $d.FullName 'taken-back.txt')) }
    }
}
if ($List) {
    Write-Host "Backups in ${root}:"
    foreach ($b in $all) {
        $x = ''; if ($b.Done) { $x = '  (taken back)' }
        Write-Host ("  {0,-32} {1} mods in the list, {2} added, {3} copies{4}" -f $b.Name, @($b.Data.before).Count, @($b.Data.adds).Count, @($b.Data.saved).Count, $x)
    }
    if ($all.Count -eq 0) { Write-Host '  none' }
    Finish 0
}
if ($Backup) { $pick = $all | Where-Object { $_.Name -eq $Backup } | Select-Object -First 1; if (-not $pick) { Stop-WithMessage "no backup named '$Backup'. Run undo.cmd -List to see them." } }
else { $pick = $all | Where-Object { -not $_.Done -and $_.Data.kind -ne 'undo' } | Select-Object -First 1 }
if (-not $pick) { Write-Host "There is nothing to take back (looked in $root)."; Finish 0 }
$b = $pick.Data

# ---------- what it would do ----------
$was = @{}; foreach ($m in $b.before) { $was[$m.id] = $m }
$remove = @($b.adds | Where-Object { $_ -and $have.ContainsKey($_) })
$back = @()
foreach ($s in $b.saved) {
    if ($b.full -and $have.ContainsKey($s.id) -and "$($have[$s.id].version)" -eq "$($s.version)") { continue }     # a full backup: only what is missing or different
    $back += $s
}
$lost = @($b.before | Where-Object { -not $have.ContainsKey($_.id) -and (@($b.saved | ForEach-Object { $_.id }) -notcontains $_.id) })
Write-Host ''
Write-Host "Going back to your mods as they were on $($b.created.Replace('T', ' ')) (before: $($b.kind))."
if ($remove.Count) { Write-Host "  removes $($remove.Count) mod(s) that were added:"; $remove | ForEach-Object { Write-Host "    $_" } }
if ($back.Count) { Write-Host "  puts back $($back.Count) mod(s) from their copies:"; $back | ForEach-Object { Write-Host "    $($_.id) $($_.version)" } }
Write-Host '  sets the switches and the order of your list as they were'
$since = @($before.mods | Where-Object { -not $was.ContainsKey($_.id) -and $remove -notcontains $_.id })
if ($since.Count) { Write-Host "  leaves the $($since.Count) mod(s) you added since then" }
if ($lost.Count) { Write-Host "  cannot bring back (gone since, and not in this backup): $((@($lost | ForEach-Object { $_.name })) -join ', ')" -ForegroundColor Yellow }
if (-not $Yes) {
    if ($NoPause) { Stop-WithMessage 'not confirmed (run with -Yes to go back without asking).' }
    $ans = Read-Host 'Type YES to go back'
    if ($ans -cne 'YES') { Write-Host 'Nothing was changed.'; Finish 0 }
}
foreach ($s in $back) { if (-not (Test-Path -LiteralPath (Join-Path $pick.Path $s.file))) { Stop-WithMessage "the copy of $($s.id) is missing from the backup. Nothing was changed." } }
try { $safe = Save-Backup -Root (Get-BackupRoot $BackupTo) -Install $hf -List $before -Kind 'undo' -Copy @() -Adds @() }
catch { Stop-WithMessage "could not save your present list first: $($_.Exception.Message). Nothing was changed." }
Write-Host "Your list as it is now was saved too: $($safe.Path)"

# ---------- do it ----------
if ($back.Count) {
    # the copies first: if HellForge refuses one, nothing has been removed yet
    $a = @('mod-add', '--install', $hf); foreach ($s in $back) { $a += @('--file', (Join-Path $pick.Path $s.file)) }
    $out = Invoke-Cli $a
    if ($script:CliExit -ne 0) { $out | Select-Object -Last 8 | ForEach-Object { Write-Host "    $_" }; Stop-WithMessage "HellForge refused a copy. Nothing was removed. The copies are in $($pick.Path)" }
}
if ($remove.Count) {
    $out = Invoke-Cli @('mod-remove', '--install', $hf, '--ids', ($remove -join ','))
    if ($script:CliExit -ne 0) { $out | Select-Object -Last 8 | ForEach-Object { Write-Host "    $_" }; Stop-WithMessage "HellForge could not remove every mod. Remove them on its Mods page: $($remove -join ', ')" }
}
$now = Invoke-CliJson @('mods', '--install', $hf)
if (-not $now) { Stop-WithMessage 'HellForge could not list your mods afterwards. Open HellForge and look at the Mods page.' }
foreach ($state in 'yes', 'no') {
    $want = ($state -eq 'yes')
    $ids = @($now.mods | Where-Object { $was.ContainsKey($_.id) -and [bool]$was[$_.id].enabled -eq $want -and [bool]$_.enabled -ne $want } | ForEach-Object { $_.id })
    if ($ids.Count) { [void](Invoke-Cli @('mod-switch', '--install', $hf, '--ids', ($ids -join ','), '--on', $state)) }
}
if (-not (Compare-OtherMods $b.before $now.mods @()).OrderSame) {
    $there = @{}; foreach ($m in $now.mods) { $there[$m.id] = 1 }
    $ids = @($b.before | Where-Object { $there.ContainsKey($_.id) } | ForEach-Object { $_.id }) -join ','
    if ($ids.Length -lt 30000) { [void](Invoke-Cli @('mod-order', '--install', $hf, '--ids', $ids)) }
}

# ---------- check ----------
$end = Invoke-CliJson @('mods', '--install', $hf)
if (-not $end) { Stop-WithMessage 'HellForge could not list your mods afterwards. Open HellForge and look at the Mods page.' }
$c = Compare-OtherMods $b.before $end.mods @()
$left = @($end.mods | Where-Object { $remove -contains $_.id })
$ver = @{}; foreach ($m in $end.mods) { $ver[$m.id] = "$($m.version)" }
$wrong = @($back | Where-Object { $ver[$_.id] -ne "$($_.version)" })
Write-Host ''
$gone = @($c.Gone | Where-Object { @($lost | ForEach-Object { $_.id }) -notcontains $_ })
if ($gone.Count -or $c.Switched.Count -or -not $c.OrderSame -or $left.Count -or $wrong.Count) {
    Write-Host 'Went back, but not everything matches:' -ForegroundColor Yellow
    if ($gone.Count) { Write-Host "  missing: $($gone -join ', ')" }
    if ($c.Switched.Count) { Write-Host "  switch different: $($c.Switched -join ', ')" }
    if (-not $c.OrderSame) { Write-Host "  the order is different: the old one is in $(Join-Path $pick.Path 'MOD-ORDER.txt')" }
    if ($left.Count) { Write-Host "  still installed: $((@($left | ForEach-Object { $_.id })) -join ', ')" }
    if ($wrong.Count) { Write-Host "  another version: $((@($wrong | ForEach-Object { $_.id })) -join ', ')" }
    Finish 2
}
try { Write-TextFile (Join-Path $pick.Path 'taken-back.txt') "Taken back on $(Get-Date -Format 's')`r`n" }
catch { Write-Host "Note: Windows did not let us mark the backup $($pick.Name) as taken back, so undo.cmd would offer the same one again." -ForegroundColor Yellow }
if ($end.mods.Count) { Write-Host "Done. Your $($end.mods.Count) mods are as they were: same mods, same order, same switches." -ForegroundColor Green }
else { Write-Host 'Done. Your mod list is empty again, as it was.' -ForegroundColor Green }
Write-Host "The backup stays in $($pick.Path). Delete that folder when you no longer need it."
Finish 0
