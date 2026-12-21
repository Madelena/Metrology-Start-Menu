# =============================================================================
# DEV DEPLOY SETUP
# =============================================================================
# Run once, approving one admin prompt, so deploy.ps1 can install builds
# without asking again; rerun it after changing install.ps1.

param(
    # The account the deploy task runs as; the elevated copy receives it,
    # since elevation can switch to a different admin account.
    [string] $ForUser
)

$ErrorActionPreference = 'Stop'
$Root = 'C:\ProgramData\MetrologyStartMenu'
$Staging = "$Root\staging"
$TaskName = 'MetrologyStartMenu-Deploy'



# =============================================================================
# SETUP STEPS
# =============================================================================
# Each step is safe to repeat.


# INSTALLER FOLDER SECURER
# Secures the installer folder so only admins can change what the task runs
# or turn the staging folder inside it into a link, and lets the current user
# write that folder's staged files but add none.
function Set-FolderAccess([string] $user) {
    # A link or junction left where a folder or staged file belongs is
    # removed, not followed.
    $staged = 'mod.dll', 'mod.wh.cpp', 'result.txt' | ForEach-Object { "$Staging\$_" }
    foreach ($path in @($Root, $Staging) + $staged) {
        $item = Get-Item -LiteralPath $path -Force -ErrorAction SilentlyContinue
        if ($item -and ($item.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
            $item.Delete()
            Write-Host "Removed the link at $path"
        }
        if ($path -in $Root, $Staging) {
            New-Item -ItemType Directory $path -Force | Out-Null
        }
    }

    # An owner could change the folder's access whatever it says.
    $admins = New-Object Security.Principal.SecurityIdentifier('S-1-5-32-544')
    $acl = New-Object Security.AccessControl.DirectorySecurity
    $acl.SetOwner($admins)
    $acl.SetAccessRuleProtection($true, $false)
    $inherit = 'ContainerInherit,ObjectInherit'
    foreach ($rule in @(
            @('SYSTEM', 'FullControl'),
            @('Administrators', 'FullControl'),
            @('Users', 'ReadAndExecute'))) {
        $acl.AddAccessRule((New-Object Security.AccessControl.FileSystemAccessRule(
            $rule[0], $rule[1], $inherit, 'None', 'Allow')))
    }
    Set-Acl $Root $acl

    # For the files in it only: any write access to the folder itself, the
    # right to add a file included, would let it be made a junction.
    $stagingAcl = New-Object Security.AccessControl.DirectorySecurity
    $stagingAcl.SetOwner($admins)
    $stagingAcl.AddAccessRule((New-Object Security.AccessControl.FileSystemAccessRule(
        $user, 'Modify', 'ObjectInherit', 'InheritOnly', 'Allow')))
    Set-Acl $Staging $stagingAcl

    # Made here, as deploy.ps1 can then only overwrite them.
    foreach ($name in 'mod.dll', 'mod.wh.cpp') {
        if (-not (Test-Path -LiteralPath "$Staging\$name")) {
            New-Item -ItemType File "$Staging\$name" | Out-Null
        }
    }
}


# DEPLOY TASK REGISTRAR
# Registers the scheduled task that runs the installer with admin rights,
# on demand only, as the current user so that user can start it unelevated.
function Register-DeployTask([string] $user) {
    $action = New-ScheduledTaskAction -Execute 'powershell.exe' -Argument (
        "-NoProfile -ExecutionPolicy Bypass -File `"$Root\install.ps1`"")
    $principal = New-ScheduledTaskPrincipal -UserId $user `
        -LogonType Interactive -RunLevel Highest
    $settings = New-ScheduledTaskSettingsSet -AllowStartIfOnBatteries `
        -DontStopIfGoingOnBatteries -ExecutionTimeLimit (New-TimeSpan -Minutes 5)
    Register-ScheduledTask -TaskName $TaskName -Action $action `
        -Principal $principal -Settings $settings -Force | Out-Null
}


# PRE-RENAME CLEANER
# Removes the mod's registration from before it was renamed from
# windows10-start-tiles, so the two never run in Start together.
function Remove-OldRegistration {
    $key = 'HKLM:\SOFTWARE\Windhawk\Engine\Mods\windows10-start-tiles'
    $old = (Get-ItemProperty $key -ErrorAction SilentlyContinue).LibraryFileName
    if (-not (Test-Path $key)) { return }
    Remove-Item $key -Recurse -Force
    Remove-Item 'C:\ProgramData\Windhawk\ModsSource\windows10-start-tiles.wh.cpp' `
        -ErrorAction SilentlyContinue
    if ($old) {
        Remove-Item "C:\ProgramData\Windhawk\Engine\Mods\64\$old" -ErrorAction SilentlyContinue
    }
    Write-Host 'Removed the old windows10-start-tiles registration'
}



# =============================================================================
# MAIN
# =============================================================================
# Re-runs itself elevated, passing along which user the task should run as.

$isAdmin = ([Security.Principal.WindowsPrincipal] `
    [Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole(
    [Security.Principal.WindowsBuiltInRole]::Administrator)
if (-not $isAdmin) {
    $me = [Security.Principal.WindowsIdentity]::GetCurrent().Name
    Start-Process powershell -Verb RunAs -Wait -ArgumentList @(
        '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', "`"$PSCommandPath`"",
        '-ForUser', "`"$me`"")
    return
}
if (-not $ForUser) { $ForUser = [Security.Principal.WindowsIdentity]::GetCurrent().Name }

Set-FolderAccess $ForUser
Copy-Item (Join-Path $PSScriptRoot 'install.ps1') "$Root\install.ps1" -Force
Register-DeployTask $ForUser
Remove-OldRegistration
Write-Host "Set up $TaskName for $ForUser"
