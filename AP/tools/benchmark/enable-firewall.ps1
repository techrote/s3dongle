#Requires -RunAsAdministrator
$ErrorActionPreference = 'Stop'
$log = Join-Path $PSScriptRoot '..\..\evidence\benchmark-firewall.log'
Start-Transcript -Path $log -Force
try {
    $name = 'S3Dongle-Local-Benchmark'
    if (!(Get-NetFirewallRule -Name $name -ErrorAction SilentlyContinue)) {
        New-NetFirewallRule -Name $name -DisplayName 'S3 local browser benchmark' -Direction Inbound -Action Allow -Protocol TCP -LocalPort 8765 -LocalAddress 192.168.137.1 -RemoteAddress 192.168.137.0/24 -Profile Any -Program (Get-Command python.exe).Source | Out-Null
    }
    Get-NetFirewallRule -Name $name | Select-Object Name,Enabled,Direction,Action
} finally { Stop-Transcript }
