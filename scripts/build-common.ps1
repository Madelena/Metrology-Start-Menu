# =============================================================================
# BUILD HELPERS
# =============================================================================
# The metadata reader and the clang++ flags and runner that deploy.ps1 (the
# mod's DLL) and test.ps1 (the test exe) dot-source, so both build alike.
# Build flags mirror windhawk-core (Rust), services/compiler/flags.rs.

$WhRoot = 'C:\Program Files\Windhawk'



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


# BUILD FOLDER FINDER
# Finds, creating it, the build folder for the checkout holding $modFile:
# %TEMP%\windhawk-mod-build\<hash of its path>, so builds running in several
# worktrees at once do not overwrite each other's output.
function Get-BuildDir([string] $modFile) {
    $path = (Resolve-Path $modFile).Path.ToLowerInvariant()
    $sha = [System.Security.Cryptography.SHA256]::Create()
    $hash = $sha.ComputeHash([System.Text.Encoding]::UTF8.GetBytes($path))
    $name = -join ($hash[0..3] | ForEach-Object { $_.ToString('x2') })
    $dir = Join-Path $env:TEMP "windhawk-mod-build\$name"
    New-Item -ItemType Directory $dir -Force | Out-Null
    return $dir
}


# COMPILER ARGUMENT LISTER
# Lists clang++'s arguments for compiling $source to $output with the mod's
# flags and its @compilerOptions: the mod's DLL with -Dll, else a console exe
# with the C++ runtime linked in, which needs neither Windhawk nor its DLLs.
function Get-CompilerArgs($meta, [string] $source, [string] $output, [switch] $Dll) {
    $ini = Get-Content "$WhRoot\windhawk.ini"
    $enginePath = ($ini | Where-Object { $_ -like 'EnginePath=*' }) -replace '^EnginePath=', ''
    $engineVer = Split-Path $enginePath -Leaf
    $v = ($engineVer.Split('.') + @('0', '0', '0'))[0..2] | ForEach-Object { '{0:X2}' -f [int]$_ }
    $whVersion = "0x$($v -join '')00"

    $list = @(
        '-std=c++23', '-O2', '-ffp-exception-behavior=maytrap',
        '-mguard=cf-nochecks', '-s',
        '-DUNICODE', '-D_UNICODE',
        '-Wno-unneeded-internal-declaration', '-Wno-deprecated-declarations',
        '-DWINVER=0x0A00', '-D_WIN32_WINNT=0x0A00', '-D_WIN32_IE=0x0A00',
        '-DNTDDI_VERSION=0x0A000008', '-D__USE_MINGW_ANSI_STDIO=0', '-DWH_MOD',
        # Backslash-escaped quotes survive PowerShell's native-argument passing.
        "-DWH_MOD_ID=L\`"$($meta.id)\`"",
        "-DWH_MOD_VERSION=L\`"$($meta.version)\`"",
        "-DWH_WINDHAWK_VERSION=$whVersion"
    )
    # The import library goes before -x, which would compile it as C++.
    if ($Dll) { $list += '-shared', "$WhRoot\$enginePath\64\windhawk.lib" }
    $list += '-x', 'c++', $source, '-include', 'windhawk_api.h',
             '-target', 'x86_64-w64-mingw32'
    $list += if ($Dll) { '-Wl,--export-all-symbols' } else { '-static' }
    $list += '-o', $output
    if ($meta.compilerOptions) { $list += $meta.compilerOptions -split '\s+' }
    return $list
}


# THE COMPILER RUNNER
# Runs clang++ with $list, printing its warnings and errors, and throws with
# the compiler output when it fails or leaves no $output.
function Invoke-Compiler([string[]] $list, [string] $output) {
    Push-Location "$WhRoot\Compiler"
    # Windows PowerShell turns native stderr into terminating errors under Stop.
    $ErrorActionPreference = 'Continue'
    try {
        $out = & "$WhRoot\Compiler\bin\clang++.exe" @list 2>&1 | ForEach-Object { "$_" }
        $out | Where-Object { $_ -match 'warning:|error:' } | Write-Host
        if ($LASTEXITCODE -ne 0 -or -not (Test-Path $output)) {
            throw "Compile failed:`n$($out -join "`n")"
        }
    } finally { Pop-Location }
}
