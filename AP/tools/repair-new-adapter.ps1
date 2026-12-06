#Requires -RunAsAdministrator
$ErrorActionPreference = 'Stop'
Start-Transcript -Path (Join-Path $PSScriptRoot '..\evidence\repair-adapter.log') -Force
try {
    & (Join-Path $PSScriptRoot 'enable-sharing.ps1') -Disable
    Stop-Service SharedAccess
    Restart-Service Netman
    $adapter = @(Get-NetAdapter | Where-Object PnPDeviceID -match '^USB\\VID_303A&PID_4011')
    if ($adapter.Count -ne 1) { throw 'Expected one diagnostic S3 adapter' }
    Set-NetIPInterface -InterfaceIndex $adapter[0].ifIndex -AddressFamily IPv4 -Dhcp Disabled
    if (!(Get-NetIPAddress -InterfaceIndex $adapter[0].ifIndex -AddressFamily IPv4 -ErrorAction SilentlyContinue | Where-Object IPAddress -eq '192.168.137.1')) {
        New-NetIPAddress -InterfaceIndex $adapter[0].ifIndex -IPAddress 192.168.137.1 -PrefixLength 24 | Out-Null
    }
    Start-Service SharedAccess
    Start-Sleep -Seconds 3
    & (Join-Path $PSScriptRoot 'enable-sharing.ps1')
} catch {
    $_ | Format-List * -Force | Out-Host
    throw
} finally { Stop-Transcript }
