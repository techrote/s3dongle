param([string]$Port = 'COM16', [string]$BuildDirectory)
$ErrorActionPreference = 'Stop'
$lab = Get-Content (Join-Path $PSScriptRoot '..\private\lab.json') -Raw | ConvertFrom-Json
if ($Port -ne $lab.rom_port) { throw "Flashing is restricted to lab ROM port $($lab.rom_port); the working AP is protected" }
$build = if ($BuildDirectory) { [IO.Path]::GetFullPath($BuildDirectory) } else { [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\firmware\build-lab')) }
$manifestPath = Join-Path $build 'board-profile.json'
if (!(Test-Path $manifestPath)) { throw 'Build a lab image first; old production trial images are blocked' }
$manifest = Get-Content $manifestPath -Raw | ConvertFrom-Json
if ($manifest.profile -ne 'Lab' -or $manifest.mac -ne $lab.mac -or $manifest.usb_serial -ne $lab.usb_serial -or
    (Get-FileHash (Join-Path $build 's3_wifi_ap.bin')).Hash -ne $manifest.sha256) { throw 'Lab image identity/hash mismatch' }
$probe = & python -m esptool --chip esp32s3 --port $Port --after no-reset read-mac 2>&1
if ($LASTEXITCODE -ne 0 -or ($probe -join "`n") -notmatch [regex]::Escape($lab.mac)) { throw 'Lab board MAC verification failed; nothing written' }
Push-Location $build
try {
    python -m esptool --chip esp32s3 --port $Port --baud 460800 write-flash '@flash_args'
    if ($LASTEXITCODE -ne 0) { throw 'Flashing failed' }
} finally { Pop-Location }
function Find-LabSerial {
    $result = & python -c 'import sys; from serial.tools import list_ports; print(next((p.device for p in list_ports.comports() if p.vid==0x303a and p.pid==0x4011 and p.serial_number==sys.argv[1]), ""))' $lab.usb_serial
    return "$result".Trim()
}
Start-Sleep -Seconds 2
$cdc = Find-LabSerial
if (!$cdc) {
    # Verify this board, never count the working AP as a successful lab boot.
    & python -m esptool --chip esp32s3 --port $Port --after watchdog-reset run
    Start-Sleep -Seconds 3
    $cdc = Find-LabSerial
}
if (!$cdc) { throw 'Lab flash written but its unique USB identity did not appear; press RESET without BOOT' }
Write-Host "Lab USB identity verified: $($lab.usb_serial), diagnostics $cdc. Internet sharing was not changed."
