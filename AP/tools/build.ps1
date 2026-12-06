param([string]$IdfPath = 'C:\Users\_\.codex\esp-idf-v5.5.5',
      [string]$IdfToolsPath = 'C:\Users\_\.codex\idf-tools-v5.5.5',
      [ValidateSet(32,64,96,128)][int]$UpstreamBuffers = 64,
      [ValidateSet(8,16,24)][int]$DownstreamBuffers = 16,
      [ValidateSet(0,1)][int]$UsbIdleCredit = 1,
      [ValidateSet(0,1)][int]$WifiTxCore = 0,
      [ValidateSet(0,1)][int]$UsbTaskCore = 1,
      [ValidateSet(0,1)][int]$BootClockButton = 0,
      [ValidateSet('b','bg','bgn')][string]$WifiProtocol = 'bgn',
      [ValidateRange(0,10000)][int]$UploadLimitKbps = 0,
      [ValidateRange(0,10000)][int]$DownloadLimitKbps = 0,
      [ValidateSet('Lab','Production')][string]$Profile = 'Lab',
      [switch]$LocalOnly)
$ErrorActionPreference = 'Stop'
$env:IDF_TOOLS_PATH = $IdfToolsPath
. (Join-Path $IdfPath 'export.ps1')
$project = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\firmware'))
if ($Profile -eq 'Lab') {
    $lab = Get-Content (Join-Path $PSScriptRoot '..\private\lab.json') -Raw | ConvertFrom-Json
    if (!(Test-Path -LiteralPath $lab.credentials_header)) { throw 'Missing private lab credentials' }
    $build = Join-Path $project 'build-lab'
    $config = Join-Path $project 'sdkconfig.lab'
    $defaults = Join-Path $project 'sdkconfig.lab.defaults'
    $text = (Get-Content (Join-Path $project 'sdkconfig.defaults') -Raw) -replace 'CONFIG_TINYUSB_DESC_SERIAL_STRING="[^"]*"', ('CONFIG_TINYUSB_DESC_SERIAL_STRING="' + $lab.usb_serial + '"')
    Set-Content -LiteralPath $defaults -Value $text
    if (Test-Path -LiteralPath $config) {
        $text = (Get-Content $config -Raw) -replace 'CONFIG_TINYUSB_DESC_SERIAL_STRING="[^"]*"', ('CONFIG_TINYUSB_DESC_SERIAL_STRING="' + $lab.usb_serial + '"')
        Set-Content -LiteralPath $config -Value $text
    }
    $extra = @('-D',"SDKCONFIG=$config",'-D',"SDKCONFIG_DEFAULTS=$defaults",'-D',"S3_CREDENTIALS_HEADER=$($lab.credentials_header)")
} else {
    $build = Join-Path $project 'build'
    $extra = @('-D','S3_CREDENTIALS_HEADER=')
    if (!(Test-Path (Join-Path $project 'main\ap_credentials.h'))) { throw 'Missing production credentials; never generate replacements implicitly' }
}
$protocolBitmap = @{b=1;bg=3;bgn=7}[$WifiProtocol]
$networkMode = if ($LocalOnly) { 'ON' } else { 'OFF' }
if ($LocalOnly) {
    $build += '-local-only'
}
idf.py -C $project -B $build @extra -D "S3_LOCAL_ONLY_AP=$networkMode" -D "S3_USB_TASK_CORE=$UsbTaskCore" -D "S3_BOOT_CLOCK_BUTTON=$BootClockButton" -D "S3_WIFI_PROTOCOL=$protocolBitmap" -D "S3_UPSTREAM_BUFFERS=$UpstreamBuffers" -D "S3_DOWNSTREAM_BUFFERS=$DownstreamBuffers" -D "S3_USB_IDLE_CREDIT=$UsbIdleCredit" -D "S3_WIFI_TX_CORE=$WifiTxCore" -D "S3_UPLOAD_LIMIT_KBPS=$UploadLimitKbps" -D "S3_DOWNLOAD_LIMIT_KBPS=$DownloadLimitKbps" build
if ($LASTEXITCODE -ne 0) { throw 'Firmware build failed' }
if ($Profile -eq 'Lab') {
    @{profile='Lab';mac=$lab.mac;usb_serial=$lab.usb_serial;ssid=$lab.ssid;upstream_buffers=$UpstreamBuffers;downstream_buffers=$DownstreamBuffers;upload_limit_kbps=$UploadLimitKbps;download_limit_kbps=$DownloadLimitKbps;usb_task_core=$UsbTaskCore;wifi_tx_core=$WifiTxCore;wifi_protocol=$WifiProtocol;boot_clock_button=$BootClockButton;sha256=(Get-FileHash (Join-Path $build 's3_wifi_ap.bin')).Hash} |
        ConvertTo-Json | Set-Content (Join-Path $build 'board-profile.json')
}
