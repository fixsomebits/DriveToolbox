# SPDX-License-Identifier: GPL-3.0-or-later
# DriveToolbox - collects information about RAID controllers for troubleshooting
# Only reads. Creates raid-info_<computer>_<time>.txt on the desktop. The hex dumps may contain serial numbers.

$principal = New-Object Security.Principal.WindowsPrincipal([Security.Principal.WindowsIdentity]::GetCurrent())
if (-not $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
    Start-Process powershell.exe -Verb RunAs -ArgumentList "-NoExit -NoProfile -ExecutionPolicy Bypass -File `"$PSCommandPath`""
    exit
}

$smartctl = Join-Path (Split-Path $PSScriptRoot -Parent) 'smartctl\smartctl.exe'
if (-not (Test-Path $smartctl)) {
    Write-Host "Not found: $smartctl" -ForegroundColor Red
    exit 1
}
$file = Join-Path ([Environment]::GetFolderPath('Desktop')) ("raid-info_{0}_{1:yyyyMMdd-HHmm}.txt" -f $env:COMPUTERNAME, (Get-Date))

function Add-Section([string]$Title, [scriptblock]$Command) {
    Write-Host "  $Title"
    "`r`n===== $Title =====" | Out-File $file -Append -Encoding utf8
    try { & $Command 2>&1 | Out-String -Width 250 | Out-File $file -Append -Encoding utf8 }
    catch { "ERROR: $_" | Out-File $file -Append -Encoding utf8 }
}

Write-Host 'Collecting information, this may take some minutes...'
Add-Section 'Windows' { Get-CimInstance Win32_OperatingSystem | Format-List Caption, Version, OSArchitecture }
Add-Section 'Controllers' { Get-CimInstance Win32_SCSIController | Format-List Name, DriverName, PNPDeviceID, Status }
Add-Section 'Drivers of the SCSI ports' {
    Get-ChildItem 'HKLM:\HARDWARE\DEVICEMAP\Scsi' | ForEach-Object { '{0}: {1}' -f $_.PSChildName, $_.GetValue('Driver') }
}
Add-Section 'Disks' { Get-CimInstance Win32_DiskDrive | Format-Table Index, Model, InterfaceType, Size -AutoSize }
Add-Section 'smartctl --scan-open' { & $smartctl --scan-open }
Add-Section 'smartctl --scan-open (debug)' { & $smartctl --scan-open -r 'ioctl,2' }

$json = (& $smartctl --scan-open -j) -join "`n" | ConvertFrom-Json
$drives = @($json.devices | Where-Object { $_.type -match 'megaraid|vroc' -or $_.name -match 'csmi' })
$n = 0
foreach ($d in $drives) {
    $n++
    Write-Progress -Activity 'Reading drives' -Status "$($d.name) -d $($d.type)" -PercentComplete (100 * $n / $drives.Count)
    Add-Section "smartctl -x -d $($d.type) $($d.name)" { & $smartctl -q noserial -x -d $d.type $d.name }
}
Write-Progress -Activity 'Reading drives' -Completed
Write-Host "Done, $($drives.Count) drives behind RAID controllers found." -ForegroundColor Green
Write-Host "File: $file"
