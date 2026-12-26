<#
  backup-lib.ps1  -  shared by install.ps1, uninstall.ps1 and undo.ps1. You do not run this one yourself.

  A backup is one folder:
    hellforge-mods.json   your mod list as HellForge keeps it (order, switches, pack options)
    MOD-ORDER.txt         the same list to read: top of the list first
    mods\                 copies of the mods that were about to be replaced or removed
    backup.json           what was done, so undo can take it back
#>
function Get-HomePlaces {
    # Documents first. Then the user folder: HellForge's setup goes there itself when Documents is in OneDrive, and Windows' ransomware protection does not guard it
    $p = @([Environment]::GetFolderPath('MyDocuments'), [Environment]::GetFolderPath('UserProfile'), $env:USERPROFILE)
    return @($p | Where-Object { $_ } | Select-Object -Unique)
}
function Get-HellForgePlaces { return @(Get-HomePlaces | ForEach-Object { Join-Path $_ 'HellForge' -ErrorAction SilentlyContinue } | Where-Object { $_ }) }
function Get-BackupPlaces([string]$given) {
    # every folder that can hold backups, the usual one first
    if ($given) { return @($given) }
    $p = @(Get-HomePlaces) + @([Environment]::GetFolderPath('LocalApplicationData'))
    return @($p | Where-Object { $_ } | ForEach-Object { Join-Path $_ 'CookiesJar-backups' -ErrorAction SilentlyContinue } | Where-Object { $_ } | Select-Object -Unique)
}
function Get-BackupAdvice([string]$why, [string]$script) {
    # what to do about it, by what went wrong; -BackupTo with a colon, so the line cannot break in two when it is pasted
    if ($why -match "files were not found") { return ' Open the Mods page in HellForge: remove or repair that mod, then try again.' }
    if ($why -match 'MB is free') { return " Make room there and try again, or use a folder on another drive, for example D:`n`n    .\$script -BackupTo:D:\CookiesJar-backups`n" }
    return " Most likely Windows or your virus scanner blocks this script there. Make a folder yourself, for example C:\CookiesJar-backups, then run this in here:`n`n    .\$script -BackupTo:C:\CookiesJar-backups`n"
}
function New-RealFolder([string]$path) {
    # New-Item -Force says nothing when Windows refuses the folder (Windows PowerShell 5.1), so look whether it is there
    if (Test-Path -LiteralPath $path -PathType Container) { return }
    if (Test-Path -LiteralPath $path) { throw "a file is in the way: $path" }
    [void](New-Item -ItemType Directory -Path $path -Force -ErrorAction Stop)
    if (-not (Test-Path -LiteralPath $path -PathType Container)) { throw "Windows did not let us make the folder $path" }
}
function Test-BackupPlace([string]$path) {
    # can we make a folder with a file in it there? Leaves nothing behind
    $new = -not (Test-Path -LiteralPath $path); $ok = $false; $try = $null
    try {
        $try = Join-Path $path ('write-test-' + [Guid]::NewGuid().ToString('N'))
        New-RealFolder $path; New-RealFolder $try
        $f = Join-Path $try 'test.txt'; Write-TextFile $f 'ok'; $ok = ([IO.File]::ReadAllText($f) -eq 'ok')
    } catch { $ok = $false }
    if ($try -and (Test-Path -LiteralPath $try)) { Remove-Item -LiteralPath $try -Recurse -Force -ErrorAction SilentlyContinue }
    if ($new -and -not $ok -and (Test-Path -LiteralPath $path -PathType Container)) { try { [IO.Directory]::Delete((Resolve-Path -LiteralPath $path).ProviderPath) } catch {} }      # only when empty
    return $ok
}
function Get-BackupRoot([string]$given) {
    # where a new backup goes: the first place Windows lets us write to
    if ($given) { return $given }
    $all = @(Get-BackupPlaces)
    foreach ($p in $all) {
        if (-not (Test-BackupPlace $p)) { continue }
        if ($p -ne $all[0]) { Write-Host "Note: Windows does not let this script write to $(Split-Path $all[0] -Parent) (ransomware protection or OneDrive, most likely). The backup goes to $p instead. undo.cmd looks there too." -ForegroundColor Yellow }
        return $p
    }
    return $all[0]      # nowhere: Save-Backup stops and says why
}
function Write-TextFile([string]$path, [string]$text) {
    [IO.File]::WriteAllText($path, $text, (New-Object Text.UTF8Encoding($false)))
}
function Enter-OnlyOne {
    # one install, undo or uninstall at a time. False: another window is at it. Windows lets go of it when the window closes.
    $script:OnlyOne = New-Object Threading.Mutex($false, 'Local\CookiesJar-installer')
    try { return $script:OnlyOne.WaitOne(0) } catch [Threading.AbandonedMutexException] { return $true }
}
function Get-ModPath($m) { if ($m.archive) { return "$($m.archive)" }; return "$($m.folder)" }
function Get-PathSize([string]$p) {
    if (-not $p -or -not (Test-Path -LiteralPath $p)) { return 0 }
    $s = Get-ChildItem -LiteralPath $p -Recurse -File -Force -ErrorAction SilentlyContinue | Measure-Object -Property Length -Sum
    if ($s.Sum) { return [double]$s.Sum } else { return 0 }
}
function Get-FreeSpace([string]$p) {
    # free bytes on the drive of a path; -1 when Windows does not say (network folders)
    try { return [double](New-Object IO.DriveInfo ([IO.Path]::GetPathRoot([IO.Path]::GetFullPath($p)))).AvailableFreeSpace } catch { return -1 }
}
function Save-Backup {
    # Throws when anything could not be saved, so the caller can stop before it changes something.
    param([string]$Root, [string]$Install, $List, [string]$Kind, $Copy, [string[]]$Adds, [switch]$Full)
    $Copy = @($Copy | Where-Object { $_ })
    $need = 0; foreach ($m in $Copy) { $need += Get-PathSize (Get-ModPath $m) }
    New-RealFolder $Root
    $free = Get-FreeSpace $Root
    if ($free -ge 0 -and $free -lt ($need + 200MB)) { throw ("the backup needs {0:N0} MB, but only {1:N0} MB is free where it goes ({2})" -f (($need + 200MB) / 1MB), ($free / 1MB), $Root) }
    $stamp = Get-Date -Format 'yyyyMMdd-HHmmss'; $dir = Join-Path $Root "$stamp-$Kind"; $n = 1
    while (Test-Path -LiteralPath $dir) { $n++; $dir = Join-Path $Root "$stamp-$Kind-$n" }
    New-RealFolder $dir
    if ($List.settings -and (Test-Path -LiteralPath $List.settings)) {
        Copy-Item -LiteralPath $List.settings -Destination (Join-Path $dir 'hellforge-mods.json') -ErrorAction Stop
    }
    $i = 0
    $lines = @("Your HellForge mods on $(Get-Date -Format 'yyyy-MM-dd HH:mm'), before: $Kind", 'Top of the list first. [x] = on, [ ] = off', '')
    $lines += @($List.mods | ForEach-Object { $i++; $x = ' '; if ($_.enabled) { $x = 'x' }; "{0,4} [{1}] {2} {3}   ({4}; {5})" -f $i, $x, $_.name, $_.version, $_.id, $_.group })
    Write-TextFile (Join-Path $dir 'MOD-ORDER.txt') (($lines -join "`r`n") + "`r`n")
    $saved = @(); $k = 0
    foreach ($m in $Copy) {
        $k++; $src = Get-ModPath $m
        if (-not (Test-Path -LiteralPath $src)) { throw "a mod's files were not found: $src" }
        $sub = Join-Path 'mods' ('{0:d3}' -f $k); $to = Join-Path $dir $sub; $leaf = Split-Path $src -Leaf
        [void](New-Item -ItemType Directory -Path $to -Force -ErrorAction Stop)
        if (Test-Path -LiteralPath $src -PathType Container) {
            [void](& (Join-Path $env:SystemRoot 'System32\robocopy.exe') $src (Join-Path $to $leaf) /E /R:1 /W:1 /NFL /NDL /NP /NJH /NJS)
            if ($LASTEXITCODE -ge 8) { throw "could not copy $src" }
            $file = $null
            foreach ($f in 'hellforge-mod.json', 'manifest.json') { if (Test-Path -LiteralPath (Join-Path (Join-Path $to $leaf) $f)) { $file = Join-Path (Join-Path $sub $leaf) $f; break } }
        } else { Copy-Item -LiteralPath $src -Destination $to -ErrorAction Stop; $file = Join-Path $sub $leaf }
        if ((Get-PathSize (Join-Path $to $leaf)) -ne (Get-PathSize $src)) { throw "the copy of $src is not complete" }
        if ($file) { $saved += [pscustomobject]@{ id = $m.id; version = $m.version; file = $file } }
    }
    $rec = [pscustomobject]@{
        format = 1; kind = $Kind; created = (Get-Date -Format 's'); install = $Install; full = [bool]$Full
        adds = @($Adds | Where-Object { $_ }); saved = @($saved)
        before = @($List.mods | ForEach-Object { [pscustomobject]@{ id = $_.id; name = $_.name; version = $_.version; enabled = [bool]$_.enabled } })
    }
    Write-TextFile (Join-Path $dir 'backup.json') ($rec | ConvertTo-Json -Depth 5)
    return [pscustomobject]@{ Path = $dir; Copies = $saved.Count; Bytes = $need }
}
function Compare-OtherMods($BeforeMods, $AfterMods, $Skip) {
    # what changed for the mods that are not in $Skip: gone, switched, order
    $a = @{}; foreach ($m in $AfterMods) { $a[$m.id] = $m }
    $s = @{}; foreach ($x in $Skip) { if ($x) { $s[$x] = 1 } }
    $was = @($BeforeMods | Where-Object { -not $s.ContainsKey($_.id) })
    $gone = @($was | Where-Object { -not $a.ContainsKey($_.id) } | ForEach-Object { $_.id })
    $switched = @($was | Where-Object { $a.ContainsKey($_.id) -and [bool]$a[$_.id].enabled -ne [bool]$_.enabled } | ForEach-Object { $_.id })
    $w = @{}; foreach ($m in $was) { $w[$m.id] = 1 }
    $o1 = @($was | Where-Object { $a.ContainsKey($_.id) } | ForEach-Object { $_.id }) -join "`n"
    $o2 = @($AfterMods | Where-Object { $w.ContainsKey($_.id) } | ForEach-Object { $_.id }) -join "`n"
    return [pscustomobject]@{ Count = $was.Count; Gone = $gone; Switched = $switched; OrderSame = ($o1 -ceq $o2) }
}
