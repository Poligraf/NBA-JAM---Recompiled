# The NBA Jam module builder on Windows: the building is done in WSL (Windows' own Linux), which this sets up if needed.
# Started by "Build NBA Jam modules (Windows).bat"; a ROM folder can be dropped on that file.
# Written for the PowerShell that every Windows has (5.1). Only plain ASCII in this file: 5.1 reads anything else wrongly.
param([string]$Roms = "")
$ErrorActionPreference = 'Stop'
$Kit = Split-Path -Parent $PSScriptRoot
$Distro = 'Ubuntu-24.04'
$Wsl = 'wsl.exe'

# The text a wsl.exe command prints. PowerShell 5.1 makes a fatal error of anything a program says on its error channel while
# 'Stop' is on (WSL likes to warn there about proxies), so that is off in here; and Linux answers in UTF-8 (names with accents).
function Get-WslText([string[]]$Command, [switch]$WithErrors) {
    $ErrorActionPreference = 'Continue'
    $old = $null
    try { $old = [Console]::OutputEncoding; [Console]::OutputEncoding = New-Object System.Text.UTF8Encoding $false } catch { }
    try {
        if ($WithErrors) { $text = & $Wsl @Command 2>&1 } else { $text = & $Wsl @Command 2>$null }
    } catch { $text = @() }
    if ($old) { try { [Console]::OutputEncoding = $old } catch { } }
    # (wsl.exe's own lines are UTF-16: a zero byte after every letter)
    foreach ($t in @($text)) { $line = ("$t" -replace "`0", "").Trim(); if ($line) { $line } }
}

# A Windows folder as Linux sees it, or nothing when Linux cannot reach it.
function Get-WslFolder([string]$Folder) {
    # (forward slashes, and none at the end: a backslash before the closing quote is lost on the way)
    $plain = $Folder.Replace('\', '/')
    if ($plain.Length -gt 3) { $plain = $plain.TrimEnd('/') }
    $path = @(Get-WslText @('-d', $script:Distro, '-e', 'wslpath', '-a', $plain)) | Select-Object -Last 1
    if (-not $path) { return $null }
    $there = @(Get-WslText @('-d', $script:Distro, '-e', 'sh', '-c', 'test -d "$1" && echo yes', 'sh', $path))
    if ($there -contains 'yes') { return $path }
    return $null
}

Write-Host "== NBA Jam module builder for the Pandory DX (Windows, through WSL) =="
Write-Host ""

# 1. WSL and an Ubuntu with glibc 2.38 or newer (the builder's compiler needs it: Ubuntu 24.04 or newer)
if (-not (Get-Command $Wsl -ErrorAction SilentlyContinue)) {
    Write-Host "This needs WSL (Windows Subsystem for Linux): Windows 10 version 2004 or newer, or Windows 11."
    exit 1
}
$names = @(Get-WslText @('-l', '-q'))
$found = $null
$silent = $null
foreach ($name in @($Distro) + @($names | Where-Object { $_ -like 'Ubuntu*' -and $_ -ne $Distro })) {
    if (-not ($names -contains $name)) { continue }
    $line = @(Get-WslText @('-d', $name, '-e', 'sh', '-c', 'ldd --version 2>&1 | head -n 1')) | Select-Object -Last 1
    if ($line -match '(\d+)\.(\d+)\s*$') {
        if ([int]$Matches[1] -gt 2 -or [int]$Matches[2] -ge 38) { $found = $name; break }
        Write-Host "($name is too old for the builder; it needs Ubuntu 24.04 or newer.)"
    } else { $silent = $name }
}
if (-not $found -and $silent) {
    Write-Host "WSL's $silent is installed, but it does not start. This is what Windows says:"
    Write-Host ""
    foreach ($t in @(Get-WslText @('-d', $silent, '-e', 'true') -WithErrors)) { Write-Host "    $t" }
    Write-Host ""
    Write-Host "Often it helps to restart Windows, or to run  wsl --update  in a Command Prompt. If it speaks of virtualization, that"
    Write-Host "has to be switched on in the PC's BIOS. Nothing was built."
    exit 1
}
if (-not $found) {
    Write-Host "The builder runs in WSL's $Distro, which is not installed yet."
    Write-Host "Installing it takes a few minutes and a download of about 500 MB. Windows will ask for administrator"
    Write-Host "rights, and may ask to restart. When Ubuntu opens for the first time it asks you to choose a user name and"
    Write-Host "a password (any; remember the password: the builder asks for it to install its tools)."
    $answer = Read-Host "Install $Distro now? [Y/n]"
    if ($answer -match '^[Nn]') { Write-Host "Nothing built."; exit 1 }
    try { Start-Process -FilePath $Wsl -ArgumentList @('--install', '-d', $Distro) -Verb RunAs -Wait }
    catch {
        Write-Host ""
        Write-Host "Windows did not start the installation (was the question about administrator rights answered with No?): $($_.Exception.Message)"
        Write-Host "Nothing was installed or built. Run this again to try once more."
        exit 1
    }
    Write-Host ""
    Write-Host "When Ubuntu is set up (and Windows restarted, if it asked), close it and run this again."
    exit 0
}
$Distro = $found

# 2. the ROM folder (dropped on the .bat, or chosen here)
$Roms = $Roms.Trim('"')
if (-not $Roms) {
    Add-Type -AssemblyName System.Windows.Forms
    $dialog = New-Object System.Windows.Forms.FolderBrowserDialog
    $dialog.Description = 'Choose the folder with your NBA Jam ROM sets (zips)'
    $dialog.ShowNewFolderButton = $false
    if ($dialog.ShowDialog() -ne [System.Windows.Forms.DialogResult]::OK) { Write-Host "No folder chosen; nothing built."; exit 1 }
    $Roms = $dialog.SelectedPath
}
if (Test-Path -LiteralPath $Roms -PathType Leaf) { $Roms = Split-Path -Parent $Roms }   # (a zip dropped on the .bat: its folder)
if (-not (Test-Path -LiteralPath $Roms -PathType Container)) { Write-Host "Not a folder: $Roms"; exit 1 }
Write-Host "ROM folder: $Roms  (only read, never changed)"
Write-Host ""

# 3. the paths as WSL sees them, and the build
$wslKit = Get-WslFolder $Kit
$wslRoms = Get-WslFolder $Roms
foreach ($pair in @(@($wslKit, $Kit), @($wslRoms, $Roms))) {
    if ($pair[0]) { continue }
    Write-Host "WSL's Ubuntu cannot open this folder:"
    Write-Host "    $($pair[1])"
    Write-Host "That happens with network folders, and with USB sticks and cards plugged in after Ubuntu was started."
    Write-Host "Copy the folder to your Desktop, and start this again from there. Nothing was built."
    exit 1
}
$out = Join-Path $Kit 'output'
$made = Join-Path $out 'pandory\nbajam\recomp'
$before = Get-Date
$ErrorActionPreference = 'Continue'
& $Wsl -d $Distro -e bash "$wslKit/builder/windows-run.sh" "$wslKit" "$wslRoms"
$status = $LASTEXITCODE

$new = @(Get-ChildItem -LiteralPath $made -Filter '*.so' -ErrorAction SilentlyContinue | Where-Object { $_.LastWriteTime -ge $before.AddMinutes(-1) })
Write-Host ""
if ($status -eq 0 -and $new.Count -gt 0) {
    Write-Host "DONE. Copy the folder 'pandory' from"
    Write-Host "    $out"
    Write-Host "onto the Pandory's SD card or USB stick (the top level, next to the folders already there; say yes to merging)."
    try { Start-Process explorer.exe -ArgumentList "`"$out`"" } catch { }
} else {
    Write-Host "Nothing new was made. The message above says why."
    if ($status -eq 0) { $status = 1 }
}
exit $status
