#Requires -RunAsAdministrator
param([string]$Upstream = 'Ethernet', [switch]$Disable)
$ErrorActionPreference = 'Stop'
$usb = @(Get-NetAdapter | Where-Object {
    $_.PnPDeviceID -match '^USB\\VID_303A&PID_401[01]'
})
if ($usb.Count -ne 1) { throw "Expected one S3 USB Ethernet adapter, found $($usb.Count). Check Device Manager." }
$public = Get-NetAdapter -Name $Upstream
if ($public.InterfaceGuid -eq $usb[0].InterfaceGuid) { throw 'Upstream and downstream must differ' }
$manager = New-Object -ComObject HNetCfg.HNetShare
$connections = @($manager.EnumEveryConnection())
$rows = @($connections | ForEach-Object {
    $props = $manager.NetConnectionProps($_)
    [pscustomobject]@{ Name = $props.Name; Guid = [guid]$props.Guid; Config = $manager.INetSharingConfigurationForINetConnection($_) }
})
$pub = $rows | Where-Object Guid -eq $public.InterfaceGuid
$priv = $rows | Where-Object Guid -eq $usb[0].InterfaceGuid
if (!$pub -or !$priv) { throw 'ICS could not find both adapters' }
if ($Disable) {
    foreach ($row in @($priv, $pub)) { if ($row.Config.SharingEnabled) { $row.Config.DisableSharing() } }
    Write-Host 'Sharing disabled for the S3 connection.'
    exit
}
$knownS3Guids = @(Get-NetAdapter -IncludeHidden | Where-Object {
    $_.PnPDeviceID -match '^USB\\VID_303A&PID_401[01]'
} | ForEach-Object { [guid]$_.InterfaceGuid })
foreach ($row in $rows) {
    if ($row.Config.SharingEnabled -and $row.Guid -notin @($pub.Guid, $priv.Guid)) {
        if ($row.Guid -in $knownS3Guids -and $row.Config.SharingConnectionType -eq 1) {
            $row.Config.DisableSharing()
        } else {
            throw "Another connection already uses ICS: $($row.Name). Resolve it before running this script."
        }
    }
}
if (!$pub.Config.SharingEnabled) { $pub.Config.EnableSharing(0) }
if (!$priv.Config.SharingEnabled) { $priv.Config.EnableSharing(1) }
if (!$pub.Config.SharingEnabled -or $pub.Config.SharingConnectionType -ne 0 -or
    !$priv.Config.SharingEnabled -or $priv.Config.SharingConnectionType -ne 1) {
    throw 'ICS roles do not match Ethernet upstream and S3 downstream. Check adapter Sharing properties.'
}
Write-Host "Sharing $($pub.Name) through $($priv.Name)."
Get-NetIPAddress -InterfaceIndex $usb[0].ifIndex -AddressFamily IPv4
