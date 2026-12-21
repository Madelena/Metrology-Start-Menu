# =============================================================================
# ELEVATED MOD INSTALLER
# =============================================================================
# Installs a staged build into Windhawk; setup-dev-deploy.ps1 copies it to an
# admin-only folder and runs it from a scheduled task for deploy.ps1, and it
# follows no link or junction out of the staging folder.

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
# STAGING GUARD
# =============================================================================
# The staged files are the user's to write, so each is checked for a reparse
# point and then read or written through a handle that stays open.


# REPARSE POINT TESTER
# Tests whether `path` exists and is a link or junction, without following it.
function Test-ReparsePoint([string] $path) {
    try {
        $attrs = [IO.File]::GetAttributes($path)
    } catch [IO.FileNotFoundException], [IO.DirectoryNotFoundException] {
        return $false
    }
    return [bool]($attrs -band [IO.FileAttributes]::ReparsePoint)
}


# STAGED PATH RESOLVER
# Resolves staged file `name` to its path, or throws when it or the staging
# folder is a reparse point.
function Resolve-StagedPath([string] $name) {
    $path = Join-Path $StagingDir $name
    foreach ($checked in $StagingDir, $path) {
        if (Test-ReparsePoint $checked) {
            throw "$checked is a link or junction, which the installer refuses"
        }
    }
    return $path
}


# STAGED FILE OPENER
# Opens staged file `name` for reading and returns its stream, or throws when
# it or the staging folder is a reparse point.
function Open-StagedFile([string] $name) {
    $path = Resolve-StagedPath $name
    $stream = [IO.File]::Open($path, 'Open', 'Read', 'Read')
    # Again now it is held: an open file cannot be deleted or replaced, and a
    # folder with a file in it cannot be made a junction.
    try {
        Resolve-StagedPath $name | Out-Null
    } catch {
        $stream.Dispose()
        throw
    }
    return $stream
}


# STREAM SAVER
# Saves the whole of an open staged file as file `dest`, over any there.
function Save-Stream([IO.Stream] $stream, [string] $dest) {
    $stream.Position = 0
    $out = [IO.File]::Open($dest, 'Create', 'Write', 'None')
    try {
        $stream.CopyTo($out)
    } finally {
        $out.Dispose()
    }
}


# RESULT WRITER
# Writes `text` as a new result.txt for deploy.ps1, or throws when it or the
# staging folder is a reparse point.
function Write-Result([string] $text) {
    $path = Resolve-StagedPath 'result.txt'
    [IO.File]::Delete($path)
    # CreateNew never opens an existing file, so a link planted since the
    # check can at most make an empty file where there was none.
    $stream = [IO.File]::Open($path, 'CreateNew', 'Write', 'None')
    try {
        Resolve-StagedPath 'result.txt' | Out-Null
        $bytes = [Text.Encoding]::Default.GetBytes("$text`r`n")
        $stream.Write($bytes, 0, $bytes.Length)
    } finally {
        $stream.Dispose()
    }
}



# =============================================================================
# INSTALL
# =============================================================================
# Copies the source and DLL into Windhawk's folders and registers the mod.


# STAGED VERSION READER
# Reads @version from the staged source's metadata block, or throws.
function Read-StagedVersion([IO.Stream] $source) {
    # Left open, as Install-Mod copies the same stream afterwards.
    $reader = New-Object IO.StreamReader($source, [Text.Encoding]::UTF8, $true, 4096, $true)
    while ($null -ne ($line = $reader.ReadLine())) {
        if ($line -match '^//\s*@version\s+([0-9][0-9A-Za-z.\-]*)\s*$') { return $Matches[1] }
        if ($line -match '^//\s*==/WindhawkMod==') { break }
    }
    throw 'Staged source has no valid @version'
}


# THE MOD INSTALLER
# Installs the staged DLL, enables the mod with logging on, and restarts
# Windhawk so the engine loads it; returns the new DLL's file name, or throws
# before installing anything when a staged path is a reparse point.
function Install-Mod {
    $modsDir = "$AppData\Engine\Mods\64"
    $key = "$RegRoot\$ModId"
    # Refused before the install, not after it when the result is written.
    Resolve-StagedPath 'result.txt' | Out-Null
    $source = $dll = $null
    try {
        $source = Open-StagedFile 'mod.wh.cpp'
        $dll = Open-StagedFile 'mod.dll'
        $version = Read-StagedVersion $source
        $digits = Get-Random -Minimum 100000 -Maximum 999999
        $dllName = "${ModId}_${version}_$digits.dll"
        Save-Stream $source "$AppData\ModsSource\$ModId.wh.cpp"
        Save-Stream $dll "$modsDir\$dllName"
    } finally {
        foreach ($stream in $source, $dll) {
            if ($stream) { $stream.Dispose() }
        }
    }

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

try {
    $name = Install-Mod
    Write-Result "ok $name"
} catch {
    $message = $_.Exception.Message
    # Nothing is reported when result.txt or its folder is what was refused.
    try { Write-Result "error $message" } catch { }
    exit 1
}
