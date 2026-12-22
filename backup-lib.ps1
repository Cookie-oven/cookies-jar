<#
  backup-lib.ps1  -  shared by install.ps1, uninstall.ps1 and undo.ps1. You do not run this one yourself.

  A backup is one folder:
    hellforge-mods.json   your mod list as HellForge keeps it (order, switches, pack options)
    MOD-ORDER.txt         the same list to read: top of the list first
    mods\                 copies of the mods that were about to be replaced or removed
    backup.json           what was done, so undo can take it back
#>
function Get-BackupRoot([string]$given) {
    if ($given) { return $given }
    return (Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'CookiesJar-backups')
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
    if (-not (Test-Path -LiteralPath $Root)) { [void](New-Item -ItemType Directory -Path $Root -Force -ErrorAction Stop) }
    $free = Get-FreeSpace $Root
    if ($free -ge 0 -and $free -lt ($need + 200MB)) { throw ("the backup needs {0:N0} MB, but only {1:N0} MB is free where it goes ({2})" -f (($need + 200MB) / 1MB), ($free / 1MB), $Root) }
    $stamp = Get-Date -Format 'yyyyMMdd-HHmmss'; $dir = Join-Path $Root "$stamp-$Kind"; $n = 1
    while (Test-Path -LiteralPath $dir) { $n++; $dir = Join-Path $Root "$stamp-$Kind-$n" }
    [void](New-Item -ItemType Directory -Path $dir -ErrorAction Stop)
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
