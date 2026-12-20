# =============================================================================
# ELEVATED MOD INSTALLER
# =============================================================================
# Installs a staged build into Windhawk; setup-dev-deploy.ps1 copies it to an
# admin-only folder and runs it from a scheduled task for deploy.ps1.

param(
    # Folder holding the staged mod.dll and mod.wh.cpp; result.txt is written
    # back here for deploy.ps1 to read.
    [string] $StagingDir = 'C:\ProgramData\MetrologyStartMenu\staging'
)

$ErrorActionPreference = 'Stop'
$WhRoot = 'C:\Program Files\Windhawk'
$AppData = 'C:\ProgramData\Windhawk'
$RegRoot = 'HKLM:\SOFTWARE\Windhawk\Engine\Mods'

# Anything in the staging folder is user-writable, so the id and the target
# process are fixed here rather than read from the staged source: a deploy
# can replace this mod's DLL but never widen where Windhawk injects it.
$ModId = 'metrology-start-menu'
# SearchHost.exe is there so Windows' search can be fitted to Start.
$Include = 'StartMenuExperienceHost.exe|SearchHost.exe'
$Architecture = 'x86-64'



# =============================================================================
# INSTALL
# =============================================================================
# Copies the source and DLL into Windhawk's folders and registers the mod.


# STAGED VERSION READER
# Reads @version from the staged source's metadata block, or throws.
function Read-StagedVersion([string] $path) {
    foreach ($line in Get-Content $path) {
        if ($line -match '^//\s*@version\s+([0-9][0-9A-Za-z.\-]*)\s*$') { return $Matches[1] }
        if ($line -match '^//\s*==/WindhawkMod==') { break }
    }
    throw 'Staged source has no valid @version'
}


# THE MOD INSTALLER
# Installs the staged DLL, enables the mod with logging on, and restarts
# Windhawk so the engine loads it; returns the new DLL's file name.
function Install-Mod {
    $source = Join-Path $StagingDir 'mod.wh.cpp'
    $dll = Join-Path $StagingDir 'mod.dll'
    $version = Read-StagedVersion $source
    $digits = Get-Random -Minimum 100000 -Maximum 999999
    $dllName = "${ModId}_${version}_$digits.dll"
    $modsDir = "$AppData\Engine\Mods\64"
    $key = "$RegRoot\$ModId"

    Copy-Item $source "$AppData\ModsSource\$ModId.wh.cpp" -Force
    Copy-Item $dll "$modsDir\$dllName" -Force

    $old = (Get-ItemProperty $key -ErrorAction SilentlyContinue).LibraryFileName
    if (-not (Test-Path $key)) { New-Item $key -Force | Out-Null }
    Set-ItemProperty $key LibraryFileName $dllName
    Set-ItemProperty $key Include $Include
    Set-ItemProperty $key Exclude ''
    Set-ItemProperty $key Architecture $Architecture
    Set-ItemProperty $key Version $version
    New-ItemProperty $key Disabled -Value 0 -PropertyType DWord -Force | Out-Null
    New-ItemProperty $key LoggingEnabled -Value 1 -PropertyType DWord -Force | Out-Null

    # Start-Process, because calling windhawk.exe directly waits on the new
    # tray instance and never returns.
    Start-Process "$WhRoot\windhawk.exe" -ArgumentList '-restart', '-tray-only'
    # The service injects mods into new processes, and -restart sometimes
    # leaves it stopped, so a Start that restarts afterwards gets no mod.
    Start-Sleep 10
    if ((Get-Service Windhawk).Status -eq 'Stopped') {
        Start-Service Windhawk
    }
    if ($old -and $old -ne $dllName) {
        Start-Sleep 3
        Remove-Item "$modsDir\$old" -ErrorAction SilentlyContinue
    }
    return $dllName
}



# =============================================================================
# MAIN
# =============================================================================
# Reports success or the error in result.txt, which deploy.ps1 waits for.

$result = Join-Path $StagingDir 'result.txt'
try {
    $name = Install-Mod
    Set-Content $result "ok $name"
} catch {
    Set-Content $result "error $($_.Exception.Message)"
    exit 1
}
