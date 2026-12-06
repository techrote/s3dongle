#Requires -RunAsAdministrator
$ErrorActionPreference = 'Stop'
$root = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
Start-Transcript -Path (Join-Path $root 'evidence\lab-sharing.log') -Force
try {
    $profile = Get-Content (Join-Path $root 'private\lab.json') -Raw | ConvertFrom-Json
    $usb = @(Get-NetAdapter | Where-Object {
        $id = $_.PnPDeviceID
        for ($n = 0; $n -lt 6 -and $id; $n++) {
            if ($id -eq "USB\VID_303A&PID_4011\$($profile.usb_serial)") { return $true }
            $id = (Get-PnpDeviceProperty -InstanceId $id -KeyName DEVPKEY_Device_Parent -ErrorAction SilentlyContinue).Data
        }
        return $false
    })
    if ($usb.Count -ne 1) { throw 'Expected the uniquely identified lab USB Ethernet adapter' }
    $public = Get-NetAdapter -Name Ethernet
    # COM enumeration hides unplugged connections, but their ICS private flag
    # persists in HomeNet and can block a replacement adapter (0x80040201).
    $staleCleared = $false
    $homeConnections = @(Get-CimInstance -Namespace root/Microsoft/HomeNet -ClassName HNet_Connection)
    foreach ($hnetProperty in @(Get-CimInstance -Namespace root/Microsoft/HomeNet -ClassName HNet_ConnectionProperties)) {
        if ($hnetProperty.IsIcsPrivate -and [guid]$hnetProperty.Connection.Guid -ne $usb[0].InterfaceGuid) {
            $old = $homeConnections | Where-Object Guid -eq $hnetProperty.Connection.Guid
            if ($old.Name -ne 'Ethernet 3' -or [guid]$old.Guid -ne [guid]'c5de334e-d32a-4abf-9daf-230a964256c2') {
                throw "Unexpected saved private sharing connection: $($old.Name)"
            }
            Write-Host "Clearing saved private role on unplugged $($old.Name) $($old.Guid)"
            # Use the legacy WMI provider's Put() path for its reference key;
            # modern Set-CimInstance cannot resolve this saved phantom instance.
            $legacy = @(Get-WmiObject -Namespace root/Microsoft/HomeNet -Class HNet_ConnectionProperties | Where-Object {
                $_.IsIcsPrivate -and $_.Connection -match [regex]::Escape($old.Guid)
            })
            if ($legacy.Count -ne 1) { throw 'Could not resolve the saved private sharing record' }
            $legacy[0].IsIcsPrivate = $false
            $legacy[0].Put() | Out-Null
            $staleCleared = $true
        }
    }
    $manager = New-Object -ComObject HNetCfg.HNetShare
    $rows = @($manager.EnumEveryConnection() | ForEach-Object {
        $props = $manager.NetConnectionProps($_)
        [pscustomobject]@{Name=$props.Name;Guid=[guid]$props.Guid;Config=$manager.INetSharingConfigurationForINetConnection($_)}
    })
    $pub = $rows | Where-Object Guid -eq $public.InterfaceGuid
    $priv = $rows | Where-Object Guid -eq $usb[0].InterfaceGuid
    if (!$pub -or !$priv) { throw 'ICS did not find the upstream and lab adapters' }
    if ($staleCleared) {
        $priv.Config.DisableSharing()
        if ($pub.Config.SharingEnabled) { $pub.Config.DisableSharing() }
    }
    foreach ($row in $rows) {
        if ($row.Config.SharingEnabled -and $row.Guid -notin @($pub.Guid,$priv.Guid)) {
            if ($row.Name -eq 'Ethernet 3' -and $row.Config.SharingConnectionType -eq 1) {
                # User explicitly authorized this transition after unplugging S3E.
                $row.Config.DisableSharing()
            } else { throw "Unexpected sharing connection: $($row.Name); left unchanged" }
        }
    }
    if ($pub.Config.SharingEnabled -and $pub.Config.SharingConnectionType -ne 0) { throw 'Ethernet has the wrong sharing role' }
    if ($priv.Config.SharingEnabled -and $priv.Config.SharingConnectionType -ne 1) { throw 'Lab adapter has the wrong sharing role' }
    if (!$pub.Config.SharingEnabled) { $pub.Config.EnableSharing(0) }
    try {
        if (!$priv.Config.SharingEnabled) { $priv.Config.EnableSharing(1) }
    } catch {
        Write-Host 'ICS rejected the private-adapter transition; reapplying once.'
        if ($priv.Config.SharingEnabled) { $priv.Config.DisableSharing() }
        if ($pub.Config.SharingEnabled) { $pub.Config.DisableSharing() }
        Restart-NetAdapter -Name $usb[0].Name -Confirm:$false
        Restart-Service SharedAccess
        Start-Sleep -Seconds 3
        $manager = New-Object -ComObject HNetCfg.HNetShare
        $rows = @($manager.EnumEveryConnection() | ForEach-Object {
            $props = $manager.NetConnectionProps($_)
            [pscustomobject]@{Name=$props.Name;Guid=[guid]$props.Guid;Config=$manager.INetSharingConfigurationForINetConnection($_)}
        })
        $pub = $rows | Where-Object Guid -eq $public.InterfaceGuid
        $priv = $rows | Where-Object Guid -eq $usb[0].InterfaceGuid
        $pub.Config.EnableSharing(0)
        $priv.Config.EnableSharing(1)
    }
    Start-Sleep -Seconds 3
    $ip = Get-NetIPAddress -InterfaceIndex $usb[0].ifIndex -AddressFamily IPv4 | Where-Object IPAddress -eq '192.168.137.1'
    if (!$pub.Config.SharingEnabled -or $pub.Config.SharingConnectionType -ne 0 -or
        !$priv.Config.SharingEnabled -or $priv.Config.SharingConnectionType -ne 1 -or !$ip) {
        throw 'ICS role/address verification failed'
    }
    @{upstream=$pub.Name;downstream=$priv.Name;usb_serial=$profile.usb_serial;address=$ip.IPAddress;prefix=$ip.PrefixLength;verified_utc=[DateTime]::UtcNow.ToString('o')} |
        ConvertTo-Json | Set-Content (Join-Path $root 'evidence\lab-sharing-state.json')
    Write-Host "Verified Ethernet -> $($priv.Name) ($($profile.usb_serial)), gateway $($ip.IPAddress)"
} catch {
    $_ | Format-List * -Force | Out-Host
    exit 1
} finally { Stop-Transcript }
