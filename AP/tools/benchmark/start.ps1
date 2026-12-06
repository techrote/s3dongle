param([string]$BindAddress = '192.168.137.1', [int]$Port = 8765)
$ErrorActionPreference = 'Stop'
$python = (Get-Command python.exe).Source
$evidence = Join-Path $PSScriptRoot '..\..\evidence'
$process = Start-Process -FilePath $python -WindowStyle Hidden -ArgumentList @(
    '-u', (Join-Path $PSScriptRoot 'server.py'), '--bind', $BindAddress, '--port', $Port
) -RedirectStandardOutput (Join-Path $evidence 'benchmark-server.log') -RedirectStandardError (Join-Path $evidence 'benchmark-requests.log') -PassThru
Set-Content (Join-Path $evidence 'benchmark-server.pid') $process.Id
Write-Host "Benchmark started (PID $($process.Id)): http://${BindAddress}:$Port"
