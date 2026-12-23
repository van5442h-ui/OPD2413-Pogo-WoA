# Read-only file and device checks. Run from the extracted release directory.
param([string]$Directory = $PSScriptRoot, [switch]$FilesOnly)
$ErrorActionPreference = 'Stop'
$files = [ordered]@{
    'driver\opdR8Keys.inf' = '16F19482554A6C8E803EB1FE30A7F9EF69C0A82EE3657994A330C363E5EABA19'
    'driver\opdR8Keys.sys' = 'E295188BFFC2704526159D146939C645C5B1353F14FED883547509F52C365239'
    'driver\opdr8keys.cat' = '09B49ABC830BF6648A5D5A4425F90082890A60B377EB37E3C2112AD179FD918E'
    'driver\R10.1-local.cer' = 'C1E32CC7537A03E65E0C7A561E1BCA8B74BE0B2F055F0D7FE606F1D494707857'
    'helper\OPD2413-Desktop.exe' = '50E0F65A30C9AF55056B892470AFC6A3D5639155488A9F790843E5EE51D52E02'
}
foreach ($file in $files.Keys) {
    $hash = (Get-FileHash -LiteralPath (Join-Path $Directory $file) -Algorithm SHA256).Hash
    if ($hash -ne $files[$file]) { throw "Unexpected file hash for $file" }
    "OK  $file"
}
if ($FilesOnly) { return }
if ([Runtime.InteropServices.RuntimeInformation]::OSArchitecture.ToString() -ne 'Arm64') { throw 'Requires Windows ARM64' }
if ([int](Get-ItemProperty 'HKLM:\SOFTWARE\Microsoft\Windows NT\CurrentVersion').CurrentBuildNumber -lt 26100) { throw 'Requires Windows build 26100 or later' }
$id = 'ACPI\ERKB8750\0'
$devices = @(Get-PnpDevice -PresentOnly | Where-Object { $_.InstanceId -like 'ACPI\ERKB8750\*' })
if ($devices.Count -ne 1 -or $devices[0].InstanceId -ne $id) { throw 'Missing or unexpected ACPI instance' }
$hardware = (Get-PnpDeviceProperty -InstanceId $id -KeyName DEVPKEY_Device_HardwareIds).Data
if ($hardware -notcontains 'ACPI\ERKB8750') { throw 'Unexpected hardware ID' }
$cert = Get-PfxCertificate -FilePath (Join-Path $Directory 'driver\R10.1-local.cer')
$now = Get-Date
if ($now -lt $cert.NotBefore -or $now -gt $cert.NotAfter) { throw 'Test certificate outside validity period' }
"Basic checks passed. Verify OPD2413 firmware and TESTSIGNING separately."
$devices | Format-List Status,FriendlyName,InstanceId
Get-PnpDeviceProperty -InstanceId $id -KeyName DEVPKEY_Device_DriverInfPath,DEVPKEY_Device_DriverVersion | Format-Table KeyName,Data
