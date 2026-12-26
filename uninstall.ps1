<#
  uninstall.ps1  -  removes the mods of Cookie's Jar from your HellForge installation.
  Run uninstall.cmd (double-click) or:

      powershell -ExecutionPolicy Bypass -File uninstall.ps1

  It removes only the mods this pack lists in mods\order.txt, with HellForge's own tool
  (mod-remove). Your other mods are not touched. First it makes a backup in
  Documents\CookiesJar-backups (your mod list, and copies of the mods it removes), so undo.cmd
  can bring them back. It asks before it removes anything.
#>
param(
    [string]$Install,        # HellForge folder (default: Documents\HellForge)
    [string]$Cli,            # HellForge.Cli.exe, if it is not inside that folder
    [string]$BackupTo,       # another folder for the backups
    [switch]$NoCopies,       # save only the mod list, no copies of the removed mods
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
$modsDir = Join-Path $here 'mods'
. (Join-Path $here 'backup-lib.ps1')
if (-not (Enter-OnlyOne)) { Stop-WithMessage 'another Cookie''s Jar window is still working. Wait until it is done, then try again. Nothing was changed.' }
$orderFile = Join-Path $modsDir 'order.txt'
if (-not (Test-Path -LiteralPath $orderFile)) { Stop-WithMessage 'mods\order.txt is missing. Run this from inside the unpacked Cookie''s Jar folder.' }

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
if ($running.Count -gt 0) { Stop-WithMessage 'the game or a HellForge session is running. Close it and run this again.' }

$before = Invoke-CliJson @('mods', '--install', $hf)
if (-not $before) { Stop-WithMessage 'HellForge could not list your mods.' }
$have = @{}
foreach ($m in $before.mods) { $have[$m.id] = $m }

# which of the pack's mods are installed
$targets = @()
foreach ($name in @(Get-Content -LiteralPath $orderFile | ForEach-Object { $_.Trim() } | Where-Object { $_ })) {
    if ($name -notmatch '^[A-Za-z0-9][A-Za-z0-9._-]*$') { Stop-WithMessage "mods\order.txt holds an unexpected line: $name" }
    $manifest = Join-Path (Join-Path $modsDir $name) 'hellforge-mod.json'
    if (-not (Test-Path -LiteralPath $manifest)) { continue }
    $j = Get-Content -LiteralPath $manifest -Raw | ConvertFrom-Json
    if ($have.ContainsKey($j.id)) { $targets += $j.id }
}
if ($targets.Count -eq 0) {
    Write-Host 'None of the mods of Cookie''s Jar is installed. Nothing to do.' -ForegroundColor Green
    Finish 0
}

Write-Host ''
Write-Host "This removes $($targets.Count) mods of Cookie's Jar. Your other $($before.mods.Count - $targets.Count) mods stay."
$targets | ForEach-Object { Write-Host "  $_" }
if ($targets -contains 'hade.explosives-library') {
    Write-Host 'Note: Explosives Library is removed too. If you had the original before the pack, undo.cmd after the install brings it back; or add it again from its own page.' -ForegroundColor Yellow
}
Write-Host 'Settings files inside those mods'' folders go with them (the backup keeps a copy).'
if (-not $Yes) {
    if ($NoPause) { Stop-WithMessage 'not confirmed (run with -Yes to remove without asking).' }
    $ans = Read-Host 'Type YES to remove them'
    if ($ans -cne 'YES') { Write-Host 'Nothing was removed.'; Finish 0 }
}

# backup first
$copy = @($before.mods | Where-Object { $targets -contains $_.id }); if ($NoCopies) { $copy = @() }
try { $bk = Save-Backup -Root (Get-BackupRoot $BackupTo) -Install $hf -List $before -Kind 'uninstall' -Copy $copy -Adds @() }
catch { Stop-WithMessage "the backup could not be made: $($_.Exception.Message.TrimEnd('.')). Nothing was removed.$(Get-BackupAdvice $_.Exception.Message 'uninstall.cmd')" }
Write-Host ("Backup made: {0}  ({1} copies, {2:N0} MB)" -f $bk.Path, $bk.Copies, ($bk.Bytes / 1MB))

$out = Invoke-Cli @('mod-remove', '--install', $hf, '--ids', ($targets -join ','))
if ($script:CliExit -ne 0) {
    $out | Select-Object -Last 6 | ForEach-Object { Write-Host "    $_" }
    Stop-WithMessage 'HellForge refused to remove the mods. Open HellForge and remove them from its mod list.'
}

$after = Invoke-CliJson @('mods', '--install', $hf)
$left = @()
if ($after) { $left = @($after.mods | Where-Object { $targets -contains $_.id } | ForEach-Object { $_.id }) }
Write-Host ''
if ($left.Count -gt 0) {
    Write-Host "Still installed (remove them in HellForge's mod list): $($left -join ', ')" -ForegroundColor Yellow
    Finish 2
}
$count = '?'
if ($after) { $count = $after.mods.Count }
if ($after) {
    $c = Compare-OtherMods $before.mods $after.mods $targets
    if ($c.Gone.Count -or $c.Switched.Count -or -not $c.OrderSame) { Write-Host 'Something changed among your OTHER mods. undo.cmd puts it back.' -ForegroundColor Red; Finish 2 }
    if ($c.Count) { Write-Host "Your other $($c.Count) mods: all still there, same order, same switches." -ForegroundColor Green }
}
Write-Host "Done. Removed $($targets.Count) mods. HellForge now lists $count mods." -ForegroundColor Green
Finish 0
