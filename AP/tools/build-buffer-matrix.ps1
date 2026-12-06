param([string]$IdfPath = 'C:\Users\_\.codex\esp-idf-v5.5.5',
      [string]$IdfToolsPath = 'C:\Users\_\.codex\idf-tools-v5.5.5')
$ErrorActionPreference = 'Stop'
$env:IDF_TOOLS_PATH = $IdfToolsPath
. (Join-Path $IdfPath 'export.ps1')
$project = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\firmware'))
$archive = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\backups\buffer-matrix'))
$results = @()
# Baseline control isolates scheduling at 64/16. Finish with selected trial.
$profiles = @(@(64,16,0),@(128,8,1),@(128,16,1),@(96,8,1),@(96,16,1),@(64,8,1),@(64,16,1))
foreach ($profile in $profiles) {
    $up,$down,$idleCredit = $profile
    $name = "u${up}-d${down}-s${idleCredit}"
    idf.py -C $project -D "S3_UPSTREAM_BUFFERS=$up" -D "S3_DOWNSTREAM_BUFFERS=$down" -D "S3_USB_IDLE_CREDIT=$idleCredit" -D S3_WIFI_TX_CORE=0 build
    if ($LASTEXITCODE -ne 0) { throw "Build failed: $name" }
    $destination = Join-Path $archive $name
    New-Item -ItemType Directory -Force (Join-Path $destination 'bootloader'),(Join-Path $destination 'partition_table') | Out-Null
    foreach ($file in @('s3_wifi_ap.bin','s3_wifi_ap.elf','s3_wifi_ap.map','flash_args','flasher_args.json')) {
        Copy-Item (Join-Path $project "build\$file") $destination
    }
    Copy-Item (Join-Path $project 'build\bootloader\bootloader.bin') (Join-Path $destination 'bootloader')
    Copy-Item (Join-Path $project 'build\partition_table\partition-table.bin') (Join-Path $destination 'partition_table')
    Copy-Item (Join-Path $project 'sdkconfig') $destination
    $results += [pscustomobject]@{profile=$name;up=$up;down=$down;scheduling=$idleCredit;sha256=(Get-FileHash (Join-Path $destination 's3_wifi_ap.bin') -Algorithm SHA256).Hash;path=$destination}
    $results | ConvertTo-Json | Set-Content (Join-Path $archive 'manifest.json')
}
