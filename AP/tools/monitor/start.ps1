param([Parameter(Mandatory)][string]$Port,
      [Parameter(Mandatory)][string]$Label,
      [ValidateRange(1024,65535)][int]$HttpPort = 8767)
$ErrorActionPreference = 'Stop'
if ($Label -notmatch '^[A-Za-z0-9_-]+$') { throw 'Invalid label' }
$python = (Get-Command python.exe).Source
$evidence = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..\evidence'))
$recorderScript = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\record-diagnostics.py'))
$log = Join-Path $evidence "firmware-diagnostics-$Label.log"
$serverScript = Join-Path $PSScriptRoot 'server.py'
$pidFile = Join-Path $evidence "monitor-processes-$HttpPort.json"
$listener = Get-NetTCPConnection -LocalAddress 127.0.0.1 -LocalPort $HttpPort -State Listen -ErrorAction SilentlyContinue
if ($listener) { throw "Port $HttpPort is already in use; existing monitor left running" }
$recorders = Get-CimInstance Win32_Process | Where-Object { $_.CommandLine -and $_.CommandLine.Contains($recorderScript) -and $_.CommandLine -match ("--port\s+" + [regex]::Escape($Port) + '(\s|$)') }
if ($recorders) { throw "$Port already has a recorder; existing process left running" }
$recorder = Start-Process $python -WindowStyle Hidden -ArgumentList @('-u',$recorderScript,'--port',$Port,'--label',$Label,'--extended') -RedirectStandardOutput (Join-Path $evidence "monitor-recorder-$HttpPort.log") -RedirectStandardError (Join-Path $evidence "monitor-recorder-error-$HttpPort.log") -PassThru
Start-Sleep -Seconds 1
if ($recorder.HasExited) { throw "Recorder exited; inspect monitor-recorder-error-$HttpPort.log" }
$server = Start-Process $python -WindowStyle Hidden -ArgumentList @('-u',$serverScript,'--log',$log,'--port',"$HttpPort",'--name','S3-Ethernet-Lab') -RedirectStandardOutput (Join-Path $evidence "monitor-server-$HttpPort.log") -RedirectStandardError (Join-Path $evidence "monitor-server-error-$HttpPort.log") -PassThru
Start-Sleep -Seconds 1
if ($server.HasExited) { Stop-Process -Id $recorder.Id; throw "Monitor server exited; inspect monitor-server-error-$HttpPort.log" }
@{recorder=$recorder.Id;server=$server.Id;port=$Port;http_port=$HttpPort;log=$log} | ConvertTo-Json | Set-Content $pidFile
Write-Host "PC monitor: http://127.0.0.1:$HttpPort"
