# =============================================================================
# POST-DEPLOY SMOKE TEST
# =============================================================================
# Run after deploy.ps1: checks that the build just installed is the one
# running in Start and came up clean, exiting non-zero with each failed check.
# It changes two things only: layout.json gets a backup copy beside it, and
# SearchHost.exe is ended, which Windows restarts with the new build.

param(
    # When the deploy under test happened: the log must have been written, and
    # no crash recorded, since then.
    [datetime] $Since = (Get-Date).AddMinutes(-2),
    # How long Start must keep one process id.
    [int] $StableSeconds = 30,
    [string] $ModFile = (Join-Path $PSScriptRoot '..\metrology-start-menu.wh.cpp')
)

$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'build-common.ps1')
$ModId = 'metrology-start-menu'
# Written only while the Write a log file setting is on (LogFilePath).
$UserSid = [Security.Principal.WindowsIdentity]::GetCurrent().User.Value
$LogFile = Join-Path $env:ProgramData "Windhawk\Engine\ModsWritable\mod-storage\$ModId\$UserSid\start.log"
$Layout = Join-Path $env:ProgramData "Windhawk\Engine\ModsWritable\mod-storage\$ModId\$UserSid\data\layout.json"
$script:Failures = @()



# =============================================================================
# CHECKS
# =============================================================================
# Each check reports its own result and none stops the ones after it.


# CHECK REPORTER
# Reports one check as ok or FAIL with $detail, and counts a failure.
function Write-Check([string] $name, [bool] $ok, [string] $detail = '') {
    $line = if ($detail) { "$name ($detail)" } else { $name }
    if ($ok) {
        Write-Host "ok    $line"
    } else {
        Write-Host "FAIL  $line" -ForegroundColor Red
        $script:Failures += $line
    }
}


# LAYOUT BACKUP MAKER
# Copies layout.json to layout.json.<time>.bak beside it, so a build that
# damages the layout costs nothing.
function Backup-Layout {
    if (-not (Test-Path $Layout)) {
        Write-Host "note  no layout.json to back up"
        return
    }
    $backup = "$Layout.$(Get-Date -Format 'yyyyMMdd-HHmmss').bak"
    Copy-Item $Layout $backup
    Write-Host "note  layout.json backed up to $backup"
}


# SEARCH HOST RESTARTER
# Ends SearchHost.exe, since Windhawk does not inject into a running one;
# Windows starts it again by itself.
function Restart-SearchHost {
    $search = @(Get-Process SearchHost -ErrorAction SilentlyContinue)
    $search | Stop-Process -Force -ErrorAction SilentlyContinue
    Write-Host "note  ended $($search.Count) SearchHost process(es)"
}


# START PROCESS FINDER
# Finds Start's process, waiting up to $seconds for one to exist, as Start
# restarts during a deploy; null when there is none.
function Get-StartProcess([int] $seconds = 20) {
    for ($i = 0; $i -le $seconds; $i++) {
        $start = Get-Process StartMenuExperienceHost -ErrorAction SilentlyContinue |
                 Select-Object -First 1
        if ($start) { return $start }
        Start-Sleep 1
    }
    return $null
}


# MODULE CHECKER
# Checks that the DLL Windhawk's registry names for the mod is loaded in
# Start, waiting up to 45s for the engine to inject it, and that the
# registry's version is the source's @version.
function Test-Module($meta) {
    $key = "HKLM:\SOFTWARE\Windhawk\Engine\Mods\$ModId"
    $reg = Get-ItemProperty $key -ErrorAction SilentlyContinue
    Write-Check 'registry version matches the source' ($reg.Version -eq $meta.version) `
        "registry $($reg.Version), source $($meta.version)"

    # The Start that was running keeps the old build until Windhawk restarts
    # it, some seconds after deploy.ps1 returns, so only the new name counts.
    $names = @()
    for ($i = 0; $i -le 45 -and $names -notcontains $reg.LibraryFileName; $i++) {
        if ($i) { Start-Sleep 1 }
        $start = Get-StartProcess 0
        if (-not $start) { continue }
        # Reading a process that is exiting throws; the next try sees its heir.
        try {
            $names = @($start.Modules | Where-Object { $_.ModuleName -like "$ModId*" } |
                       ForEach-Object { $_.ModuleName })
        } catch { $names = @() }
    }
    Write-Check 'installed build is loaded in StartMenuExperienceHost' `
        ($reg.LibraryFileName -and $names -contains $reg.LibraryFileName) `
        "registry $($reg.LibraryFileName), loaded $($names -join ', ')"
}


# LOG CHECKER
# Checks the mod's log since its newest load: that load is this version's,
# it injected, and nothing failed, threw or did not parse.
#
# Log lines carry no time, so "since" is every line after the last "init"
# line, in a log that must have been written after $Since.
function Test-Log($meta) {
    if (-not (Test-Path $LogFile)) {
        Write-Check 'mod log exists' $false "$LogFile (turn on Troubleshooting > Write a log file)"
        return
    }
    $written = (Get-Item $LogFile).LastWriteTime
    Write-Check "log written since $($Since.ToString('HH:mm:ss'))" ($written -ge $Since) `
        "last written $($written.ToString('HH:mm:ss'))"

    # Injection follows the load within a few seconds; give it 20.
    $session = @()
    for ($i = 0; $i -le 20; $i++) {
        if ($i) { Start-Sleep 1 }
        $lines = @(Get-Content $LogFile -Tail 5000 -Encoding UTF8)
        $init = -1
        for ($n = $lines.Count - 1; $n -ge 0; $n--) {
            if ($lines[$n] -match '^init ') { $init = $n; break }
        }
        $session = if ($init -ge 0) { @($lines[$init..($lines.Count - 1)]) } else { @() }
        if ($session -match '\[inject\] done') { break }
    }
    if (-not $session) {
        Write-Check 'log has an init line' $false 'none in its last 5000 lines'
        return
    }
    Write-Check 'newest load is this version' ($session[0] -eq "init $($meta.version)") $session[0]
    Write-Check '[inject] done is logged' ([bool] ($session -match '\[inject\] done'))
    $bad = @($session | Where-Object { $_ -match 'failed|threw|does not parse' })
    Write-Check 'no failed, threw or does not parse lines' ($bad.Count -eq 0) "$($bad.Count) found"
    $bad | Select-Object -First 10 | ForEach-Object { Write-Host "        $_" }
}


# STABILITY CHECKER
# Checks that Start keeps one process id for $StableSeconds, which a crash
# loop does not.
function Test-Stability {
    $before = Get-StartProcess
    if (-not $before) {
        Write-Check 'StartMenuExperienceHost is running' $false
        return
    }
    Write-Host "note  watching Start (pid $($before.Id)) for ${StableSeconds}s"
    Start-Sleep $StableSeconds
    $after = Get-StartProcess 0
    Write-Check "Start kept its process id for ${StableSeconds}s" `
        ($after -and $after.Id -eq $before.Id) "was $($before.Id), now $($after.Id)"
}


# CRASH EVENT CHECKER
# Checks that the Application log holds no Application Error event naming
# StartMenuExperienceHost.exe since $Since.
function Test-CrashEvents {
    $filter = @{ LogName = 'Application'; ProviderName = 'Application Error'; StartTime = $Since }
    # Get-WinEvent reports "no events" as an error.
    $events = @(Get-WinEvent -FilterHashtable $filter -ErrorAction SilentlyContinue |
                Where-Object { $_.Message -match 'StartMenuExperienceHost\.exe' })
    Write-Check 'no new crash event for StartMenuExperienceHost.exe' ($events.Count -eq 0) `
        "$($events.Count) since $($Since.ToString('HH:mm:ss'))"
    $events | Select-Object -First 3 | ForEach-Object {
        Write-Host "        $($_.TimeCreated) $(($_.Message -split "`n")[0])"
    }
}



# =============================================================================
# MAIN
# =============================================================================
# Backs up, restarts SearchHost, then runs every check.

$meta = Read-ModMetadata (Resolve-Path $ModFile).Path
if (-not $meta.version) { throw 'Missing @version' }

Backup-Layout
Restart-SearchHost
Test-Module $meta
Test-Log $meta
Test-Stability
Test-CrashEvents

if ($script:Failures.Count) {
    Write-Host "`nSMOKE TEST FAILED: $($script:Failures.Count) check(s)" -ForegroundColor Red
    $script:Failures | ForEach-Object { Write-Host "  $_" -ForegroundColor Red }
    exit 1
}
Write-Host "`nSmoke test passed for $ModId $($meta.version)"
exit 0
