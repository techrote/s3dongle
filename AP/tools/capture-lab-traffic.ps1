#Requires -RunAsAdministrator
param([ValidateRange(30,900)][int]$Seconds = 180, [switch]$StartImmediately)
$ErrorActionPreference = 'Stop'
$root = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$private = Join-Path $root 'private\captures'
New-Item -ItemType Directory -Force $private | Out-Null
$label = 'lab-traffic-' + (Get-Date -Format yyyyMMdd-HHmmss)
$etl = Join-Path $private "$label.etl"
$statePath = Join-Path $root 'evidence\lab-traffic-capture-state.json'
$started = $false
Start-Transcript -Path (Join-Path $root 'evidence\lab-traffic-capture.log') -Force
try {
    $profile = Get-Content (Join-Path $root 'private\lab.json') -Raw | ConvertFrom-Json
    $adapter = Get-NetAdapter -Name 'Ethernet 4'
    if ((Get-PnpDeviceProperty -InstanceId $adapter.PnPDeviceID -KeyName DEVPKEY_Device_Parent).Data -ne "USB\VID_303A&PID_4011\$($profile.usb_serial)") { throw 'Lab adapter identity mismatch' }
    $neighbors = @(Get-NetNeighbor -InterfaceIndex $adapter.ifIndex -AddressFamily IPv4 | Where-Object {
        $_.IPAddress -like '192.168.137.*' -and $_.IPAddress -ne '192.168.137.255' -and $_.LinkLayerAddress -ne '00-00-00-00-00-00'
    })
    if ($neighbors.Count -ne 1) { throw 'Expected exactly one lab client; capture left stopped' }
    $inventory = (& pktmon list --json) | ConvertFrom-Json
    $components = @($inventory | ForEach-Object { $_.Components } | Where-Object {
        $_.Type -eq 'Miniport' -and @($_.Properties | Where-Object { $_.Name -eq 'ifGuid' -and [guid]$_.Value -eq $adapter.InterfaceGuid }).Count -eq 1
    })
    if ($components.Count -ne 1) { throw 'Could not identify the lab Packet Monitor component' }
    $state = @{status='armed';label=$label;seconds=$Seconds;etl=$etl;client_ip=$neighbors[0].IPAddress;component=$components[0].Id;snaplen=96;cue_path=(Join-Path $private "$label.start");stop_path=(Join-Path $private "$label.stop")}
    $state | ConvertTo-Json | Set-Content $statePath
    if (!$StartImmediately) {
        $deadline = (Get-Date).AddMinutes(10)
        while (!(Test-Path -LiteralPath $state.cue_path)) {
            if ((Get-Date) -gt $deadline) { throw 'No start cue within ten minutes; no capture started' }
            Start-Sleep -Milliseconds 250
        }
    }
    $status = (& pktmon status 2>&1) -join "`n"
    if ($LASTEXITCODE -ne 0 -or $status -notmatch 'not running') { throw 'Another packet capture may be running; left unchanged' }
    $filters = (& pktmon filter list 2>&1) -join "`n"
    if ($LASTEXITCODE -ne 0 -or $filters -match '(?m)^\s*\d+\s+') { throw 'Existing packet filters left unchanged; capture not started' }
    # No MAC/IP filter: NAT can make such filters omit the returning direction.
    # Select only the verified lab miniport, which captures both sides of its USB link.
    pktmon start --capture --comp $components[0].Id --pkt-size 96 --file-name $etl --file-size 64 --log-mode circular
    if ($LASTEXITCODE -ne 0) { throw 'Capture did not start' }
    $started = $true
    $state.status = 'capturing'
    $state.started_utc = [DateTime]::UtcNow.ToString('o')
    $state | ConvertTo-Json | Set-Content $statePath
    for ($left=$Seconds; $left -gt 0; $left--) {
        if (Test-Path -LiteralPath $state.stop_path) { break }
        Start-Sleep -Seconds 1
    }
} catch {
    $_ | Format-List * -Force | Out-Host
    @{status='failed';error=$_.Exception.Message;label=$label} | ConvertTo-Json | Set-Content $statePath
}
finally {
    if ($started) {
        pktmon stop
        pktmon etl2pcap $etl --out ([IO.Path]::ChangeExtension($etl,'.pcapng'))
        if ($LASTEXITCODE -ne 0) { throw 'Capture conversion failed; ETL preserved' }
        $state.status = 'complete'
        $state.completed_utc = [DateTime]::UtcNow.ToString('o')
        $state.pcapng = [IO.Path]::ChangeExtension($etl,'.pcapng')
        $state | ConvertTo-Json | Set-Content $statePath
        $state | ConvertTo-Json | Set-Content (Join-Path $private "$label.json")
    }
    Stop-Transcript
}
