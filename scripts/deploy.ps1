# =============================================================================
# WINDHAWK MOD DEPLOYER
# =============================================================================
# Compiles the mod with Windhawk's own compiler (build-common.ps1) and installs
# it through the MetrologyStartMenu-Deploy task that setup-dev-deploy.ps1
# registers.

param(
    [string] $ModFile = (Join-Path $PSScriptRoot '..\metrology-start-menu.wh.cpp'),
    # Compile only, to check for errors; installs nothing.
    [switch] $BuildOnly
)

$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'build-common.ps1')
$ModFile = (Resolve-Path $ModFile).Path
$Staging = 'C:\ProgramData\MetrologyStartMenu\staging'
$TaskName = 'MetrologyStartMenu-Deploy'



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

Invoke-Compiler (Get-CompilerArgs $meta $ModFile $builtDll -Dll) $builtDll
Write-Host "Built $builtDll"
if (-not $BuildOnly) { Invoke-Deploy $builtDll }
