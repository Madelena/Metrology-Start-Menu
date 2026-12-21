# =============================================================================
# TEST RUNNER
# =============================================================================
# Builds tests\run.cpp, the whole mod as a console exe, with deploy.ps1's
# compiler and flags (build-common.ps1), and runs its tests; exits non-zero
# when the build or any test fails.

param(
    # Rewrite the golden files in tests\fixtures from today's output.
    [switch] $Update,
    # Run only the tests whose names contain this text.
    [string] $Filter,
    # Compile even when the exe is newer than every source.
    [switch] $Rebuild
)

$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'build-common.ps1')
$Root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$ModFile = Join-Path $Root 'metrology-start-menu.wh.cpp'
$Tests = Join-Path $Root 'tests'

$meta = Read-ModMetadata $ModFile
if (-not $meta.id -or -not $meta.version) { throw 'Missing @id or @version' }

$buildDir = Join-Path $env:TEMP 'windhawk-mod-build'
New-Item -ItemType Directory $buildDir -Force | Out-Null
$exe = Join-Path $buildDir "$($meta.id)-tests.exe"

# The mod takes a minute to compile, so an exe newer than its sources is kept.
$sources = @(Get-Item $ModFile, (Join-Path $PSScriptRoot 'build-common.ps1')) +
           @(Get-ChildItem $Tests -File | Where-Object { $_.Extension -in '.cpp', '.h' })
$newest = ($sources | Sort-Object LastWriteTimeUtc | Select-Object -Last 1).LastWriteTimeUtc
if ($Rebuild -or -not (Test-Path $exe) -or (Get-Item $exe).LastWriteTimeUtc -lt $newest) {
    Remove-Item $exe -ErrorAction SilentlyContinue
    Invoke-Compiler (Get-CompilerArgs $meta (Join-Path $Tests 'run.cpp') $exe) $exe
    Write-Host "Built $exe"
}

$run = @('--fixtures', (Join-Path $Tests 'fixtures'))
if ($Update) { $run += '--update' }
if ($Filter) { $run += '--filter', $Filter }
& $exe @run
exit $LASTEXITCODE
