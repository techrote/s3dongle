#Requires -RunAsAdministrator
$ErrorActionPreference = 'Stop'
Start-Transcript -Path (Join-Path $PSScriptRoot '..\evidence\recovery.log') -Force
try {
    $manager = New-Object -ComObject HNetCfg.HNetShare
    foreach ($connection in @($manager.EnumEveryConnection())) {
        $p = $manager.NetConnectionProps($connection)
        $c = $manager.INetSharingConfigurationForINetConnection($connection)
        [pscustomobject]@{ Name=$p.Name; Sharing=$c.SharingEnabled; Role=$(if($c.SharingEnabled){$c.SharingConnectionType}else{$null}) } | Format-List | Out-Host
    }
    $adapter = @(Get-NetAdapter | Where-Object PnPDeviceID -match '^USB\\VID_303A&PID_401[01]')
    if ($adapter.Count -ne 1) { throw 'Expected one S3 USB network adapter' }
    # Reapply the actual ICS configuration, not just the service's process state.
    & (Join-Path $PSScriptRoot 'enable-sharing.ps1') -Disable
    Restart-NetAdapter -Name $adapter[0].Name -Confirm:$false
    Restart-Service SharedAccess
    Start-Sleep -Seconds 3
    & (Join-Path $PSScriptRoot 'enable-sharing.ps1')
} finally { Stop-Transcript }
