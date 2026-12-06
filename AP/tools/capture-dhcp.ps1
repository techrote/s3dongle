#Requires -RunAsAdministrator
param([int]$Seconds = 180)
$ErrorActionPreference = 'Stop'
$evidence = Join-Path $PSScriptRoot '..\evidence'
Start-Transcript -Path (Join-Path $evidence 'dhcp-capture.log') -Force
$started = $false
try {
    pktmon filter add S3DhcpDiagnostic -t UDP -p 67
    if ($LASTEXITCODE -ne 0) { throw 'Could not add DHCP filter' }
    pktmon start --capture --comp nics --pkt-size 600 --file-name (Join-Path $evidence 'dhcp.etl') --file-size 16
    if ($LASTEXITCODE -ne 0) { throw 'Capture did not start; existing capture left alone' }
    $started = $true
    Set-Content (Join-Path $evidence 'dhcp-capture-ready.txt') "Capturing DHCP for $Seconds seconds"
    for ($left=$Seconds; $left -gt 0; $left-=30) { Start-Sleep -Seconds ([Math]::Min(30,$left)) }
} finally {
    if ($started) {
        pktmon stop
        pktmon etl2txt (Join-Path $evidence 'dhcp.etl') --out (Join-Path $evidence 'dhcp.txt') --verbose --hex
    }
    pktmon filter remove S3DhcpDiagnostic
    Stop-Transcript
}
