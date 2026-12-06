param([string]$IdfPath = 'C:\Users\_\.codex\esp-idf-v5.5.5',
      [string]$IdfToolsPath = 'C:\Users\_\.codex\idf-tools-v5.5.5')
$ErrorActionPreference = 'Stop'
$env:IDF_TOOLS_PATH = $IdfToolsPath
. (Join-Path $IdfPath 'export.ps1')
$project = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\firmware'))
$archive = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\backups\two-client-core-trials'))
$results = @()
foreach ($core in @(1,0)) {
    idf.py -C $project -D S3_UPSTREAM_BUFFERS=64 -D S3_DOWNSTREAM_BUFFERS=16 -D S3_USB_IDLE_CREDIT=1 -D "S3_WIFI_TX_CORE=$core" build
    if ($LASTEXITCODE -ne 0) { throw "Core $core build failed" }
    $destination = Join-Path $archive "tx-core$core"
    New-Item -ItemType Directory -Force (Join-Path $destination 'bootloader'),(Join-Path $destination 'partition_table') | Out-Null
    foreach ($file in @('s3_wifi_ap.bin','s3_wifi_ap.elf','s3_wifi_ap.map','flash_args','flasher_args.json')) {
        Copy-Item (Join-Path $project "build\$file") $destination
    }
    Copy-Item (Join-Path $project 'build\bootloader\bootloader.bin') (Join-Path $destination 'bootloader')
    Copy-Item (Join-Path $project 'build\partition_table\partition-table.bin') (Join-Path $destination 'partition_table')
    Copy-Item (Join-Path $project 'sdkconfig') $destination
    $results += [pscustomobject]@{core=$core;max_clients=2;up=64;down=16;sha256=(Get-FileHash (Join-Path $destination 's3_wifi_ap.bin') -Algorithm SHA256).Hash;path=$destination}
    $results | ConvertTo-Json | Set-Content (Join-Path $archive 'manifest.json')
}
