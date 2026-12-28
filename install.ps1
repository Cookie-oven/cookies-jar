<#
  install.ps1  -  adds the mods of Cookie's Jar to your HellForge installation.
  Run install.cmd (double-click) or:

      powershell -ExecutionPolicy Bypass -File install.ps1

  What it does, in this order:
    1. finds HellForge and checks its version, mod SDK and game build,
    2. checks that the game is closed,
    3. makes a backup in Documents\CookiesJar-backups, or in your user folder when Windows
       guards Documents: your mod list, a readable copy of its order,
       and a copy of every mod of yours that this install would replace,
    4. adds the mods with HellForge's own tool (mod-add), all in one go: HellForge checks every one
       first, and if it refuses one, nothing is changed. A mod you already have in the same version
       is left alone,
    5. checks that all your other mods are still there, in the same order, with the same switches,
    6. asks HellForge to build the mods' code and shows any that failed.

  undo.cmd takes an install back. It needs no administrator rights and downloads nothing itself.
  The first time, HellForge's own compiler is fetched too (about 96 MB): HellForge's tool does that, and this window shows it.
#>
param(
    [string]$Install,        # HellForge folder (default: Documents\HellForge, or HellForge in your user folder)
    [string]$Cli,            # HellForge.Cli.exe, if it is not inside that folder
    [switch]$CheckOnly,      # only look: says whether your setup fits and what would be added; changes nothing
    [string[]]$Only,         # only these mods, by folder name: -Only Hydra,Cerberus   (-List shows the names)
    [string[]]$Skip,         # all but these mods
    [switch]$List,           # show the names of the pack's mods and stop
    [switch]$FullBackup,     # back up your whole mods folder, not only what gets replaced (can be many GB)
    [string]$BackupTo,       # another folder for the backups
    [switch]$Repair,         # add again even where the same version is installed
    [switch]$AnyVersion,     # skip the HellForge version check (not supported)
    [switch]$AllowChanged,   # you changed files in this folder yourself: do not stop for that
    [switch]$SkipBuild,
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
$PackHellForge = '0.5.0-beta'
$PackHellForgeUrl = 'https://github.com/SkyeShade/HellForge/releases/tag/v0.5.0-beta'
$PackSdk = 20
$PackGameBuild = '25480438'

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
    # returns the tool's output as plain text lines; $script:CliExit holds its exit code
    $out = & $script:CliPath @a 2>&1 | ForEach-Object { "$_" }
    $script:CliExit = $LASTEXITCODE
    return $out
}
function Invoke-CliJson([string[]]$a) {
    $out = Invoke-Cli $a
    if ($script:CliExit -ne 0) { return $null }
    try { return (($out -join "`n") | ConvertFrom-Json) } catch { return $null }
}

# HellForge fetches its compiler the first time it builds a mod. Its tool says nothing while it does and has no time limit,
# so it is done here first, in the open: how much has arrived, and a stop when nothing more comes.
function Test-Compiler([string]$folder) { return (Test-Path -LiteralPath (Join-Path $folder 'tools\zig\zig.exe')) }      # HellForge looks for the same
function Get-Arriving([string]$folder) {
    # bytes of the compiler that have arrived; -1 when none is being fetched
    $f = @(Get-ChildItem -LiteralPath (Join-Path $folder 'tools\downloads') -Filter 'zig-*.partial' -ErrorAction SilentlyContinue)
    if (-not $f.Count) { return [long]-1 }
    try { return [long](New-Object IO.FileInfo $f[0].FullName).Length } catch { return [long]-1 }
}
function Wait-Arriving([string]$folder, $process, [int]$quiet) {
    # shows what arrives, until the process ends (or, without one, until nobody fetches any more); $false: nothing came for $quiet seconds
    $last = Get-Arriving $folder; $since = Get-Date; $told = Get-Date
    while ($true) {
        if ($process) { if ($process.WaitForExit(1000)) { return $true } } else { Start-Sleep -Seconds 1 }
        $now = Get-Arriving $folder
        if (-not $process -and $now -lt 0) { return $true }
        # the whole file is there: it is being unpacked, which a slow disk or a virus scanner can make long
        $whole = ($now -lt 0 -and @(Get-ChildItem -LiteralPath (Join-Path $folder 'tools\downloads') -Filter 'zig-*.zip' -ErrorAction SilentlyContinue).Count -gt 0)
        $limit = $quiet; if ($whole) { $limit = 5 * $quiet }
        if ($now -ne $last) { $last = $now; $since = Get-Date }
        elseif (((Get-Date) - $since).TotalSeconds -gt $limit) { return $false }
        if (((Get-Date) - $told).TotalSeconds -ge 5) {
            $told = Get-Date
            if ($now -gt 0) { Write-Host "    $([int]($now / 1MB)) MB so far" } elseif ($whole) { Write-Host '    unpacking...' } else { Write-Host '    waiting for the download to start...' }
        }
    }
}
function Install-Compiler([string]$folder, [int]$quiet = 120) {
    # '' when it is there, else why not
    Write-Host 'HellForge needs its compiler once (Zig, about 96 MB, from ziglang.org). Fetching it now.'
    Write-Host '  Leave this window open, and leave the "Install mod tools" button in HellForge alone meanwhile.'
    $err = [IO.Path]::GetTempFileName(); $say = [IO.Path]::GetTempFileName(); $why = ''
    try {
        foreach ($try in 1, 2) {
            $p = Start-Process -FilePath $script:CliPath -ArgumentList "mod-tools --install `"$($folder.TrimEnd('\'))`"" -NoNewWindow -PassThru -RedirectStandardError $err -RedirectStandardOutput $say
            $null = $p.Handle      # or its exit code is lost
            if (-not (Wait-Arriving $folder $p $quiet)) {
                try { $p.Kill(); [void]$p.WaitForExit(5000) } catch { }
                return 'nothing more arrived. Check your internet connection.'
            }
            if ($p.ExitCode -eq 0 -and (Test-Compiler $folder)) { Write-Host '  The compiler is there.'; return '' }
            # the first line that is no progress message and no program trace
            $why = "$(@(Get-Content -LiteralPath $err | Where-Object { "$_".Trim() -and $_ -notmatch '^\s*(at |--->|--- )' -and $_ -notmatch '^zig \S+: ' }) | Select-Object -First 1)"
            $why = ($why -replace '^(Unhandled exception\.|HellForge:)\s*', '' -replace '^[\w.]+Exception( \([^)]*\))?:\s*', '').Trim()
            # HellForge's own window may be fetching the same file: let that finish, then look again
            $a = Get-Arriving $folder; Start-Sleep -Seconds 3; $b = Get-Arriving $folder
            if ($try -eq 2 -or $a -lt 0 -or $b -eq $a) { break }
            Write-Host '  HellForge is already fetching it in its own window. Waiting for that...'
            if (-not (Wait-Arriving $folder $null $quiet)) { return 'the download in the HellForge window stopped. Close HellForge.' }
        }
    } finally { Remove-Item -LiteralPath $err, $say -Force -ErrorAction SilentlyContinue }
    if (-not $why) { $why = 'HellForge gave no reason.' }
    return $why
}

$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$modsDir = Join-Path $here 'mods'
$orderFile = Join-Path $modsDir 'order.txt'
if (-not (Test-Path -LiteralPath $orderFile)) {
    Stop-WithMessage 'mods\order.txt is missing. Unpack the whole release zip and run this from inside it ("Download source code" from GitHub has no game data and cannot be installed).'
}
# GitHub's "Download source code" has the code but not the models and textures
$withData = @(Get-ChildItem -LiteralPath $modsDir -Directory | Where-Object { Test-Path -LiteralPath (Join-Path $_.FullName 'data') })
if ($withData.Count -eq 0 -and (Test-Path -LiteralPath (Join-Path $here '.gitignore'))) {
    Stop-WithMessage 'this is the source code from GitHub, without the models and textures. Download CookiesJar-<version>.zip from the Releases page instead. Nothing was changed.'
}

. (Join-Path $here 'backup-lib.ps1')
if (-not $List -and -not $CheckOnly -and -not (Enter-OnlyOne)) { Stop-WithMessage 'another Cookie''s Jar window is still working. Wait until it is done, then try again. Nothing was changed.' }

# which mods of the pack
$order = @(Get-Content -LiteralPath $orderFile | ForEach-Object { $_.Trim() } | Where-Object { $_ })
$optFile = Join-Path $modsDir 'optional.txt'      # the HUD set: only added when asked for by name
$Optional = @(); if (Test-Path -LiteralPath $optFile) { $Optional = @(Get-Content -LiteralPath $optFile | ForEach-Object { $_.Trim() } | Where-Object { $_ }) }
if ($List) {
    Write-Host "The mods of this pack ($($order.Count)). Use the names on the left with -Only or -Skip:"
    foreach ($name in ($order | Sort-Object)) {
        $j = Get-Content -LiteralPath (Join-Path (Join-Path $modsDir $name) 'hellforge-mod.json') -Raw -Encoding UTF8 | ConvertFrom-Json
        Write-Host ("  {0,-34} {1} {2}{3}" -f $name, $j.name, $j.version, $(if ($Optional -contains $name) { '   (optional: 2-ADD-HUD-DOUBLE-CLICK-ME)' } else { '' }))
    }
    Finish 0
}
$Only = @($Only | ForEach-Object { "$_" -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ })
$Skip = @($Skip | ForEach-Object { "$_" -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ })
foreach ($n in @($Only + $Skip)) { if ($order -notcontains $n) { Stop-WithMessage "this pack has no mod named '$n'. Run install.cmd -List to see the names." } }
if ($Only.Count -gt 0) { $order = @($order | Where-Object { $Only -contains $_ }) }
if ($Skip.Count -gt 0) { $order = @($order | Where-Object { $Skip -notcontains $_ }) }
if ($order.Count -eq 0) { Stop-WithMessage 'no mod is left to install.' }

# ---------- 0. are the pack's own files whole? ----------
# files.sha256 is made with the release zip. A half unpacked zip, a file an antivirus took away, or a damaged download shows here.
$sumFile = Join-Path $here 'files.sha256'
if (Test-Path -LiteralPath $sumFile) {
    Write-Host 'Checking the files of the pack...'
    $gone = @(); $odd = @(); $known = @{}
    $sha = [Security.Cryptography.SHA256]::Create()
    foreach ($line in [IO.File]::ReadAllLines($sumFile)) {
        if ($line -notmatch '^([0-9a-f]{64})  (.+)$') { continue }
        $want = $Matches[1]; $rel = $Matches[2]; $known[$rel] = 1
        if ($rel -match '^mods/([^/]+)/' -and $order -notcontains $Matches[1]) { continue }
        $file = Join-Path $here $rel.Replace('/', '\')
        if (-not (Test-Path -LiteralPath $file -PathType Leaf)) { $gone += $rel; continue }
        try { $s = [IO.File]::OpenRead($file); try { $is = [BitConverter]::ToString($sha.ComputeHash($s)).Replace('-', '').ToLower() } finally { $s.Dispose() } } catch { $is = '' }
        if ($is -ne $want) { $odd += $rel }
    }
    foreach ($name in $order) {
        $dir = Join-Path $modsDir $name
        if (Test-Path -LiteralPath $dir) { foreach ($x in (Get-ChildItem -LiteralPath $dir -Recurse -File -Force)) { $rel = $x.FullName.Substring($here.TrimEnd('\').Length + 1).Replace('\', '/'); if (-not $known.ContainsKey($rel)) { $odd += "$rel (not from the pack)" } } }
    }
    if ($gone.Count) {
        $gone | Select-Object -First 5 | ForEach-Object { Write-Host "  missing: $_" }
        Stop-WithMessage "$($gone.Count) file(s) of the pack are missing. The zip was not unpacked completely, or an antivirus took them away. Delete this folder, unpack the zip again and retry. Nothing was changed."
    }
    if ($odd.Count -and -not $AllowChanged) {
        $odd | Select-Object -First 5 | ForEach-Object { Write-Host "  different: $_" }
        Stop-WithMessage "$($odd.Count) file(s) are not as we made them. Delete this folder, download the pack again from https://github.com/Cookie-oven/cookies-jar/releases/latest and retry. Changed them yourself? Run install.cmd -AllowChanged. Nothing was changed."
    }
}

# ---------- 1. find HellForge ----------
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
    Write-Host 'HellForge was not found in your Documents folder or your user folder.' -ForegroundColor Yellow
    Write-Host "  No HellForge yet? Get it first: $PackHellForgeUrl  Then press Enter here to close, and start this again afterwards."
    $typed = (Read-Host '  Installed it somewhere else? Paste the path of the folder with HellForge.exe').Trim().Trim('"')
    if ($typed -and (Test-Path -LiteralPath (Join-Path $typed 'hellforge-install.json'))) { $hf = (Resolve-Path -LiteralPath $typed).Path }
}
if (-not $hf) { Stop-WithMessage "no HellForge installation found. Get it at $PackHellForgeUrl and run this again. Nothing was changed." }
$script:CliPath = $Cli
if (-not $script:CliPath) { $script:CliPath = Join-Path $hf 'app\cli\HellForge.Cli.exe' }
if (-not (Test-Path -LiteralPath $script:CliPath)) { Stop-WithMessage "HellForge's tool was not found at $($script:CliPath). Reinstall HellForge." }
Write-Host "HellForge: $hf"

$status = Invoke-CliJson @('status', '--install', $hf)
if (-not $status) { Stop-WithMessage 'HellForge did not answer the status question. Start HellForge once, close it, and try again.' }
Write-Host "  version $($status.hellforge), mod SDK $($status.modSdk), game build $($status.gameBuild)"
if (-not $AnyVersion) {
    if ("$($status.hellforge)" -notlike "$PackHellForge*") { Stop-WithMessage "this pack is made for HellForge $PackHellForge. Yours is $($status.hellforge). The right one is at $PackHellForgeUrl. Nothing was changed." }
    if ([int]$status.modSdk -lt $PackSdk) { Stop-WithMessage "this pack needs mod SDK $PackSdk. Yours is $($status.modSdk)." }
    if ("$($status.gameBuild)" -ne $PackGameBuild) { Stop-WithMessage "this pack is made for game build $PackGameBuild. Yours is $($status.gameBuild)." }
}

# ---------- 2. game closed? ----------
$running = @(Get-Process helldivers2, HellForge.Session -ErrorAction SilentlyContinue)
if ($running.Count -gt 0 -and $CheckOnly) { Write-Host 'Note: the game is running. Close it before you install.' -ForegroundColor Yellow }
elseif ($running.Count -gt 0) { Stop-WithMessage "the game or a HellForge session is running ($(($running | ForEach-Object { $_.Name }) -join ', ')). Close it and run this again." }

# ---------- 3. save the current mod list ----------
$before = Invoke-CliJson @('mods', '--install', $hf)      # top of the list first
if (-not $before) { Stop-WithMessage 'HellForge could not list your mods.' }
$have = @{}
foreach ($m in $before.mods) { $have[$m.id] = $m }
$BondIds = @('giblett.helldrivers-warbond', 'giblett.scope-of-authority')      # made by BeelzebubSDS
$GuestIds = $BondIds + @('hade.plasma-stratagems', 'giblett.diverkit', 'jsonfiles1.tox14-avenger', 'cowboybingus.vanilla-plus-megapack', 'local.exo-stratagem-launcher', 'local.hf-shared-dispatcher', 'cookiesjar.bingus-shared-loader', 'cookiesjar.driver-hud')      # made by others
# the HUD set comes only when asked for; once it is there, updates reach it like every other mod
$notAdded = @()
foreach ($name in $Optional) {
    if ($order -notcontains $name) { continue }
    $id = switch ($name) { 'Bingus-Shared-Loader' { 'cookiesjar.bingus-shared-loader' } 'Driver-Hud' { 'cookiesjar.driver-hud' } 'Lua-Crash-Guard' { 'cookie.lua-crash-guard' } default { '' } }
    if ($have[$id]) { continue }
    if ($Only -notcontains $name) { $order = @($order | Where-Object { $_ -ne $name }); continue }
    # a second loader or a second HUD beside the player's own would only get in its way
    $like = switch ($name) { 'Bingus-Shared-Loader' { '(?i)^Bingus Shared Loader' } 'Driver-Hud' { '(?i)^DRIVER HUD(?!.*icon)' } default { '' } }
    $own = @(); if ($like) { $own = @($before.mods | Where-Object { $_.enabled -and ("$($_.name)" -match $like -or ($name -eq 'Bingus-Shared-Loader' -and $_.id -eq 'pack.612eaf70-d682-43c7-9efd-16dcc695f977')) }) }
    if ($own.Count) { $order = @($order | Where-Object { $_ -ne $name }); $notAdded += "You already have $($own[0].name): ours is not added." }
}
if ($Only -contains 'Bingus-Shared-Loader' -and @($before.mods | Where-Object { $_.enabled -and ("$($_.name)" -match '(?i)^Chef Shared Loader' -or $_.id -eq 'pack.2d6f0b8e-91c4-4a37-b5e2-7c0a94f13d58') }).Count) {
    Stop-WithMessage 'Chef Shared Loader is switched on. The game can crash when you pick an operation with it, and the HUD brings another loader. Switch it off on HellForge''s Mods page, then try again. Nothing was changed.'
}
$notAdded | ForEach-Object { Write-Host "Note: $_" -ForegroundColor Yellow }
if ($order.Count -eq 0) { Write-Host 'Nothing is left to add. Nothing was changed.' -ForegroundColor Green; Finish 0 }
$plan = @()
foreach ($name in $order) {
    if ($name -notmatch '^[A-Za-z0-9][A-Za-z0-9._-]*$') { Stop-WithMessage "mods\order.txt holds an unexpected line: $name" }
    $manifest = Join-Path (Join-Path $modsDir $name) 'hellforge-mod.json'
    if (-not (Test-Path -LiteralPath $manifest)) { Stop-WithMessage "the pack is incomplete: $name has no hellforge-mod.json. Unpack the release zip again." }
    try { $j = Get-Content -LiteralPath $manifest -Raw -Encoding UTF8 | ConvertFrom-Json } catch { $j = $null }
    if (-not $j -or -not $j.id) { Stop-WithMessage "the pack is damaged: $name\hellforge-mod.json cannot be read. Unpack the release zip again. Nothing was changed." }
    $old = $have[$j.id]; $do = 'add'
    if ($old) { $do = 'replace'; if ("$($old.version)" -eq "$($j.version)" -and -not $Repair) { $do = 'keep' } }
    if ($do -eq 'replace' -and $GuestIds -contains "$($j.id)") {      # another author's mod: a newer one from their own page stays
        $vOld = $null; $vNew = $null
        if ([version]::TryParse(("$($old.version)" -split '-')[0], [ref]$vOld) -and [version]::TryParse(("$($j.version)" -split '-')[0], [ref]$vNew) -and $vOld -gt $vNew) { $do = 'keep' }
    }
    $plan += [pscustomobject]@{ Name = $name; Id = "$($j.id)"; Version = "$($j.version)"; Manifest = $manifest; Old = $old; Do = $do }
}
$ids = @($plan | ForEach-Object { $_.Id })
$toAdd = @($plan | Where-Object { $_.Do -eq 'add' }); $toReplace = @($plan | Where-Object { $_.Do -eq 'replace' }); $toKeep = @($plan | Where-Object { $_.Do -eq 'keep' })
$othersNow = @($before.mods | Where-Object { $ids -notcontains $_.id })
# one player's game crashed on selecting an operation with only this loader on (error 0xe24c4a02, a Lua error); cause not known. Nothing in the pack needs it.
$chefOn = @($before.mods | Where-Object { $_.enabled -and ("$($_.name)" -match '(?i)^Chef Shared Loader' -or $_.id -eq 'pack.2d6f0b8e-91c4-4a37-b5e2-7c0a94f13d58') }).Count -gt 0
function Show-LoaderNote {
    if (-not $chefOn) { return }
    Write-Host 'Note: Chef Shared Loader is switched on. Switch it off on HellForge''s Mods page: the game can crash when you pick an operation.' -ForegroundColor Yellow
    Write-Host '  Nothing in this pack needs it. Mods of your own that need it stop working while it is off.' -ForegroundColor Yellow
}

function Show-Notes {
    foreach ($p in ($toKeep | Where-Object { $GuestIds -contains $_.Id -and "$($_.Old.version)" -ne $_.Version })) { Write-Host "Note: your $($p.Id) $($p.Old.version) is newer than the one in this pack ($($p.Version)). Yours stays." -ForegroundColor Yellow }
    if (@($plan | Where-Object { $BondIds -contains $_.Id }).Count) { Write-Host 'Note: the Helldrivers and Scope of Authority warbonds (by BeelzebubSDS) stay locked until you own them in the real game and have synced your account: HellForge, Profile > Account sync.' -ForegroundColor Yellow }
    $lib = $toReplace | Where-Object { $_.Id -eq 'hade.explosives-library' }
    if ($lib -and "$($lib.Old.version)" -notlike '*cookie*') { Write-Host "Note: your Explosives Library $($lib.Old.version) (by hade) is replaced by the copy adapted to this pack. Yours goes into the backup; undo.cmd brings it back." -ForegroundColor Yellow }
    $uss = $have['majorxace.utility-support-slot']
    if ($uss -and $uss.enabled -and ($ids -contains 'cookie.utility-slot')) { Write-Host 'Note: you also have Utility Support Slot switched on. It does the same job as our Utility Slot: switch one of the two off in HellForge.' -ForegroundColor Yellow }
    $needLib = @('Fire-Mortar', 'Liberator-Explosive', 'Speargun-Gas-HE', 'Sterilizer-Acid', 'Expendable-Leadwall', 'Exoskeleton-Backpack', 'More-Plasma-Stratagems' | Where-Object { $order -contains $_ })
    if ($needLib.Count -gt 0 -and $order -notcontains 'Explosives-Library-Fix' -and -not $have['hade.explosives-library']) { Write-Host "Note: $($needLib -join ', ') use Explosives-Library-Fix. Without it some blasts are missing or plainer, and the plasma stratagems cannot be picked." -ForegroundColor Yellow }
    if ($order -contains 'Mini-Silo-Pack' -and $order -notcontains 'Utility-Slot' -and -not $have['cookie.utility-slot']) { Write-Host 'Note: Mini-Silo-Pack (MS-12 Hailstorm) keeps its pointer in our Utility-Slot. Add that mod too.' -ForegroundColor Yellow }
    if ($CheckOnly) { Show-LoaderNote }      # an install says it at the end, where it is seen
    if ($order -contains 'SEAF-Artillery-Loadout' -and $order -notcontains 'Cookie-Overlay' -and -not $have['cookie.overlay']) { Write-Host 'Note: SEAF-Artillery-Loadout draws through Cookie-Overlay. Without it nothing shows on screen.' -ForegroundColor Yellow }
}

if ($CheckOnly) {
    foreach ($p in $toReplace) { Write-Host ("  would replace {0,-36} {1} -> {2}" -f $p.Id, $p.Old.version, $p.Version) }
    Write-Host ''
    Write-Host "Your setup fits. You have $($before.mods.Count) mods now. Installing would add $($toAdd.Count), replace $($toReplace.Count) and keep $($toKeep.Count)." -ForegroundColor Green
    if ($othersNow.Count) { Write-Host "Your other $($othersNow.Count) mods (skins, sounds, anything else) are not touched: they keep their place and their switch." }
    Show-Notes
    Write-Host 'Nothing was changed. Double-click 1-INSTALL-DOUBLE-CLICK-ME to install.'
    Finish 0
}

$packBytes = 0; foreach ($p in ($toAdd + $toReplace)) { $packBytes += Get-PathSize (Split-Path $p.Manifest -Parent) }
$free = Get-FreeSpace $hf
if ($free -ge 0 -and $free -lt ($packBytes + 500MB)) { Stop-WithMessage ("not enough free space on HellForge's drive: {0:N0} MB needed, {1:N0} MB free. Nothing was changed." -f (($packBytes + 500MB) / 1MB), ($free / 1MB)) }

$backupPath = 'none was needed: nothing to add or replace'
if ($toAdd.Count + $toReplace.Count -gt 0 -or $FullBackup) {
    $copy = @($toReplace | ForEach-Object { $_.Old })
    if ($FullBackup) { $copy = @($before.mods | Where-Object { $_.removable }); Write-Host "Backing up all $($copy.Count) of your mods. This can take a while..." }
    try { $bk = Save-Backup -Root (Get-BackupRoot $BackupTo) -Install $hf -List $before -Kind 'install' -Copy $copy -Adds @($toAdd | ForEach-Object { $_.Id }) -Full:$FullBackup }
    catch { Stop-WithMessage "the backup could not be made: $($_.Exception.Message.TrimEnd('.')). Nothing was changed.$(Get-BackupAdvice $_.Exception.Message 'install.cmd')" }
    $backupPath = $bk.Path
    Write-Host ("Backup made: {0}" -f $bk.Path) -ForegroundColor Green
    Write-Host ("  your mod list and its order ({0} mods), and copies of {1} mod(s) ({2:N0} MB)" -f $before.mods.Count, $bk.Copies, ($bk.Bytes / 1MB))
}
Show-Notes

# ---------- 4. add the mods ----------
$added = 0; $replaced = 0; $kept = $toKeep.Count
$go = @($plan | Where-Object { $_.Do -ne 'keep' })
Write-Host ''
if ($kept -gt 0) { Write-Host "$kept mod(s) are installed already: left alone." }
if ($go.Count -gt 0) {
    Write-Host "Adding $($go.Count) mod(s):"
    # Windows or an antivirus may hold a file for a moment: what did not arrive is tried again, twice at most
    $todo = $go
    for ($try = 1; $try -le 3; $try++) {
        $a = @('mod-add', '--install', $hf); foreach ($p in $todo) { $a += @('--file', $p.Manifest) }
        $out = Invoke-Cli $a; $exit = $script:CliExit
        $between = Invoke-CliJson @('mods', '--install', $hf); $is = @{}
        if ($between) { foreach ($m in $between.mods) { $is[$m.id] = "$($m.version)" } }
        $left = @($todo | Where-Object { $is[$_.Id] -ne $_.Version })
        if (($exit -eq 0 -and $left.Count -eq 0) -or $try -eq 3) { break }
        if ($left.Count -gt 0) { $todo = $left }
        Write-Host "  $($todo.Count) mod(s) did not go in yet. Trying again in a moment..."
        Start-Sleep -Seconds 4
    }
    $not = @()
    foreach ($p in $go) {
        if ($is[$p.Id] -ne $p.Version) { $not += $p.Id }
        elseif ($p.Do -eq 'replace') { Write-Host ("  replaced  {0,-40} {1} -> {2}" -f $p.Id, $p.Old.version, $p.Version); $replaced++ }
        else { Write-Host ("  added     {0,-40} {1}" -f $p.Id, $p.Version); $added++ }
    }
    if ($exit -ne 0 -or $not.Count -gt 0) {
        Write-Host ''
        $out | Select-Object -Last 8 | ForEach-Object { Write-Host "    $_" }
        $why = ''; if ("$out" -match '(?i)denied') { $why = " Windows blocks the folder $hf (Controlled folder access or an antivirus): allow HellForge.Cli.exe there, then try again." }
        if ($added + $replaced -eq 0) { Stop-WithMessage "HellForge refused the mods. Nothing was changed.$why Your backup: $backupPath" }
        Stop-WithMessage "not added: $($not -join ', '). Run install.cmd again to try once more, or undo.cmd to go back to how it was. Your backup: $backupPath"
    }
}

# ---------- check the result ----------
$after = Invoke-CliJson @('mods', '--install', $hf)
if (-not $after) { Stop-WithMessage 'the mods were added, but HellForge could not list them afterwards. Open HellForge and look at the mod list.' }
$now = @{}
foreach ($m in $after.mods) { $now[$m.id] = $m }
$missing = @($ids | Where-Object { -not $now.ContainsKey($_) })
$off = @($ids | Where-Object { $now.ContainsKey($_) -and -not $now[$_].enabled })
Write-Host ''
Write-Host "Added $added, replaced $replaced, kept $kept. HellForge now lists $($after.mods.Count) mods."
if ($missing.Count -gt 0) { Stop-WithMessage "these mods are not in HellForge's list after the install: $($missing -join ', ')" }
if ($off.Count -gt 0) { Write-Host "Switched off in your list (left as you had them): $($off -join ', ')" -ForegroundColor Yellow }
$cmp = Compare-OtherMods $before.mods $after.mods $ids
if (-not $cmp.OrderSame) {
    # should not happen; HellForge keeps the order. Put it back with its own tool.
    [void](Invoke-Cli @('mod-order', '--install', $hf, '--ids', (@($after.mods | Where-Object { $have.Keys -notcontains $_.id } | ForEach-Object { $_.id }) + @($before.mods | ForEach-Object { $_.id }) -join ',')))
    $again = Invoke-CliJson @('mods', '--install', $hf)
    if ($again) { $after = $again; $cmp = Compare-OtherMods $before.mods $after.mods $ids }
}
if ($cmp.Gone.Count -eq 0 -and $cmp.Switched.Count -eq 0 -and $cmp.OrderSame) {
    if ($cmp.Count) { Write-Host "Your other $($cmp.Count) mods: all still there, same order, same switches." -ForegroundColor Green }
} else {
    Write-Host 'Something changed among your OTHER mods. undo.cmd puts it back:' -ForegroundColor Red
    if ($cmp.Gone.Count) { Write-Host "  missing: $($cmp.Gone -join ', ')" }
    if ($cmp.Switched.Count) { Write-Host "  switched: $($cmp.Switched -join ', ')" }
    if (-not $cmp.OrderSame) { Write-Host '  the order is different' }
}
$otherTrouble = ($cmp.Gone.Count -gt 0 -or $cmp.Switched.Count -gt 0 -or -not $cmp.OrderSame)
$problems = @($after.problems)
$menuOnly = @($problems | Where-Object { "$_" -match '^More Plasma Stratagems(, Chef Shared Loader[^,]*)? needs? Bingus Shared Loader' })      # harmless: only its two menu settings are Lua
if ($menuOnly.Count) {
    $problems = @($problems | Where-Object { $menuOnly -notcontains $_ })
    Write-Host 'Note: HellForge will say that More Plasma Stratagems needs Bingus Shared Loader. That is only for two extra settings in the MODS menu. All its stratagems work without it, so do not add it just for that.'
    if ($Optional.Count) { Write-Host '  It comes along if you add the HUD: 2-ADD-HUD-DOUBLE-CLICK-ME.' }
}
if ($problems.Count -gt 0) {
    Write-Host "HellForge reports $($problems.Count) problem(s) in the mod list:" -ForegroundColor Yellow
    $problems | Select-Object -First 10 | ForEach-Object { Write-Host "  $_" }
}

# ---------- 5. build the code ----------
$failed = @()
$noCompiler = ''
if (-not $SkipBuild -and -not (Test-Compiler $hf)) {
    Write-Host ''
    $noCompiler = Install-Compiler $hf
    if ($noCompiler) {
        Write-Host "The compiler could not be fetched: $noCompiler" -ForegroundColor Yellow
        Write-Host 'The mods are added, but they cannot run until it is there. Run install.cmd again to try once more: it goes on from here.'
        Write-Host 'If it still fails, send us a picture of this window.'
    }
}
if (-not $SkipBuild -and -not $noCompiler) {
    Write-Host ''
    Write-Host 'Building the mods'' code (this can take a few minutes the first time)...'
    $out = Invoke-Cli @('build-source-mods', '--install', $hf)
    if ($script:CliExit -ne 0) { $out | Select-Object -Last 8 | ForEach-Object { Write-Host "    $_" } }
    # HellForge does not try a mod again whose build was cut short, so try those once more, one by one
    foreach ($try in 1, 2) {
        $failed = @()
        $built = Invoke-CliJson @('mods', '--install', $hf)
        if (-not $built) { break }
        foreach ($m in $built.mods) {
            if (($ids -contains $m.id) -and $m.enabled -and $m.build -and $m.build.state -and $m.build.state -ne 'built') {
                if ($try -eq 1 -and $m.folder) { Write-Host "  once more: $($m.id)"; [void](Invoke-Cli @('build-mod', '--mod', $m.folder)) }
                $failed += "$($m.id): $($m.build.state) $($m.build.error)"
            }
        }
        if ($failed.Count -eq 0) { break }
    }
    if ($failed.Count -gt 0) {
        Write-Host "$($failed.Count) mod(s) did not build:" -ForegroundColor Yellow
        $failed | ForEach-Object { Write-Host "  $_" }
        Write-Host 'Run install.cmd again to try once more. If it still fails, send us a picture of this window.'
    } else { Write-Host 'All code mods built.' }
}

Write-Host ''
Show-LoaderNote
if ($go.Count) { Write-Host "To take this back: undo.cmd   (backup: $backupPath)" }
if ($problems.Count -eq 0 -and $failed.Count -eq 0 -and -not $noCompiler -and -not $otherTrouble) { Write-Host "Done. Cookie's Jar is installed. Start the game through HellForge." -ForegroundColor Green; Finish 0 }
Write-Host 'Installed, with the notes above.' -ForegroundColor Yellow
Finish 2
