# =============================================================================
# WINDHAWK MOD DEPLOYER
# =============================================================================
# Compiles the mod with Windhawk's own compiler and installs it through the
# MetrologyStartMenu-Deploy task that setup-dev-deploy.ps1 registers.
# Build flags mirror windhawk-core (Rust), services/compiler/flags.rs.

param(
    [string] $ModFile = (Join-Path $PSScriptRoot '..\metrology-start-menu.wh.cpp'),
    # Compile only, to check for errors; installs nothing.
    [switch] $BuildOnly
)

$ErrorActionPreference = 'Stop'
$ModFile = (Resolve-Path $ModFile).Path
$WhRoot = 'C:\Program Files\Windhawk'
$Staging = 'C:\ProgramData\MetrologyStartMenu\staging'
$TaskName = 'MetrologyStartMenu-Deploy'



# =============================================================================
# METADATA
# =============================================================================
# Reads the ==WindhawkMod== block that the build needs.


# METADATA READER
# Reads each @key from the mod's header block, returning a hashtable whose
# repeated keys (like @include) join with '|', as Windhawk stores them.
function Read-ModMetadata([string] $path) {
    $meta = @{}
    $inBlock = $false
    foreach ($line in Get-Content $path) {
        if ($line -match '^//\s*==WindhawkMod==') { $inBlock = $true; continue }
        if ($line -match '^//\s*==/WindhawkMod==') { break }
        if ($inBlock -and $line -match '^//\s*@(\S+)\s+(.*?)\s*$') {
            $key, $val = $Matches[1], $Matches[2]
            $meta[$key] = if ($meta[$key]) { "$($meta[$key])|$val" } else { $val }
        }
    }
    return $meta
}



# =============================================================================
# BUILD
# =============================================================================
# Runs clang++ with the same flags Windhawk 1.7 uses for an x64 mod.


# THE MOD BUILDER
# Builds the DLL at $outDll and throws with the compiler output on failure.
function Build-Mod($meta, [string] $outDll) {
    $ini = Get-Content "$WhRoot\windhawk.ini"
    $enginePath = ($ini | Where-Object { $_ -like 'EnginePath=*' }) -replace '^EnginePath=', ''
    $engineVer = Split-Path $enginePath -Leaf
    $v = ($engineVer.Split('.') + @('0', '0', '0'))[0..2] | ForEach-Object { '{0:X2}' -f [int]$_ }
    $whVersion = "0x$($v -join '')00"

    $args = @(
        '-std=c++23', '-O2', '-ffp-exception-behavior=maytrap',
        '-mguard=cf-nochecks', '-shared', '-s',
        '-DUNICODE', '-D_UNICODE',
        '-Wno-unneeded-internal-declaration', '-Wno-deprecated-declarations',
        '-DWINVER=0x0A00', '-D_WIN32_WINNT=0x0A00', '-D_WIN32_IE=0x0A00',
        '-DNTDDI_VERSION=0x0A000008', '-D__USE_MINGW_ANSI_STDIO=0', '-DWH_MOD',
        # Backslash-escaped quotes survive PowerShell's native-argument passing.
        "-DWH_MOD_ID=L\`"$($meta.id)\`"",
        "-DWH_MOD_VERSION=L\`"$($meta.version)\`"",
        "-DWH_WINDHAWK_VERSION=$whVersion",
        "$WhRoot\$enginePath\64\windhawk.lib",
        '-x', 'c++', $ModFile,
        '-include', 'windhawk_api.h',
        '-target', 'x86_64-w64-mingw32',
        '-Wl,--export-all-symbols',
        '-o', $outDll
    )
    if ($meta.compilerOptions) { $args += $meta.compilerOptions -split '\s+' }

    Push-Location "$WhRoot\Compiler"
    # Windows PowerShell turns native stderr into terminating errors under Stop.
    $ErrorActionPreference = 'Continue'
    try {
        $out = & "$WhRoot\Compiler\bin\clang++.exe" @args 2>&1 | ForEach-Object { "$_" }
        $out | Where-Object { $_ -match 'warning:|error:' } | Write-Host
        if ($LASTEXITCODE -ne 0 -or -not (Test-Path $outDll)) {
            throw "Compile failed:`n$($out -join "`n")"
        }
    } finally { Pop-Location }
}



# =============================================================================
# DEPLOY
# =============================================================================
# Stages the build and has the elevated task install it.


# THE DEPLOYER
# Stages the DLL and source, starts the deploy task, and waits up to a minute
# for the installer's result.
function Invoke-Deploy([string] $builtDll) {
    schtasks /query /tn $TaskName 2>$null | Out-Null
    if ($LASTEXITCODE -ne 0) {
        throw "No $TaskName task. Run scripts\setup-dev-deploy.ps1 once first."
    }
    $result = Join-Path $Staging 'result.txt'
    Remove-Item $result -ErrorAction SilentlyContinue
    Copy-Item $builtDll (Join-Path $Staging 'mod.dll') -Force
    Copy-Item $ModFile (Join-Path $Staging 'mod.wh.cpp') -Force

    schtasks /run /tn $TaskName | Out-Null
    for ($i = 0; $i -lt 60 -and -not (Test-Path $result); $i++) { Start-Sleep 1 }
    if (-not (Test-Path $result)) { throw 'Installer did not report back within 60s' }
    $status = Get-Content $result -Raw
    if ($status -notmatch '^ok (\S+)') { throw "Install failed: $status" }
    Write-Host "Installed $($Matches[1])"
}



# =============================================================================
# MAIN
# =============================================================================
# Builds into %TEMP%, then deploys unless -BuildOnly.

$meta = Read-ModMetadata $ModFile
if (-not $meta.id -or -not $meta.version) { throw 'Missing @id or @version' }

$buildDir = Join-Path $env:TEMP 'windhawk-mod-build'
New-Item -ItemType Directory $buildDir -Force | Out-Null
$builtDll = Join-Path $buildDir "$($meta.id).dll"

Build-Mod $meta $builtDll
Write-Host "Built $builtDll"
if (-not $BuildOnly) { Invoke-Deploy $builtDll }
