$ErrorActionPreference='Stop'
$env:IDF_TOOLS_PATH='C:\Users\_\.codex\idf-tools-v5.5.5'
. 'C:\Users\_\.codex\esp-idf-v5.5.5\export.ps1'
$project='C:\s3dongle\AP\firmware-dma'
$build=Join-Path $project 'build'
$lab=Get-Content 'C:\s3dongle\AP\private\lab.json' -Raw | ConvertFrom-Json
idf.py -C $project -B $build -D "S3_CREDENTIALS_HEADER=$($lab.credentials_header)" -D S3_USB_TASK_CORE=0 -D S3_WIFI_TX_CORE=0 -D S3_BOOT_CLOCK_BUTTON=1 -D S3_WIFI_PROTOCOL=3 -D S3_UPSTREAM_BUFFERS=64 -D S3_DOWNSTREAM_BUFFERS=16 -D S3_USB_IDLE_CREDIT=0 -D S3_UPLOAD_LIMIT_KBPS=0 -D S3_DOWNLOAD_LIMIT_KBPS=0 build
if($LASTEXITCODE -ne 0) { throw 'DMA firmware build failed' }
@{profile='Lab';mac=$lab.mac;usb_serial=$lab.usb_serial;ssid=$lab.ssid;upstream_buffers=64;downstream_buffers=16;upload_limit_kbps=0;download_limit_kbps=0;usb_task_core=0;wifi_tx_core=0;wifi_protocol='bg';boot_clock_button=1;cpu_mhz=80;temperature_sampling=$false;esp_tinyusb='3.0.0';usb_dma=1;sha256=(Get-FileHash (Join-Path $build 's3_wifi_ap.bin')).Hash} | ConvertTo-Json | Set-Content (Join-Path $build 'board-profile.json')
