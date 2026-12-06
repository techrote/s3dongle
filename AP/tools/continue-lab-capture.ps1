#Requires -RunAsAdministrator
param([Parameter(Mandatory)][string]$PreviousLabel, [int]$Seconds = 300)
$ErrorActionPreference = 'Stop'
$statePath = Join-Path $PSScriptRoot '..\evidence\lab-traffic-capture-state.json'
$deadline = (Get-Date).AddMinutes(6)
while ((Get-Date) -lt $deadline) {
    try { $state = Get-Content $statePath -Raw | ConvertFrom-Json }
    catch { Start-Sleep -Seconds 1; continue }
    if ($state.label -and $state.label -ne $PreviousLabel) { throw 'Capture ownership changed; continuation cancelled' }
    if ($state.status -eq 'failed') { throw 'First capture failed; continuation cancelled' }
    if ($state.status -eq 'complete') {
        & (Join-Path $PSScriptRoot 'capture-lab-traffic.ps1') -Seconds $Seconds -StartImmediately
        exit
    }
    Start-Sleep -Seconds 1
}
throw 'Timed out waiting for the first capture; no second capture started'
