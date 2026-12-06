#Requires -RunAsAdministrator
$ErrorActionPreference = 'Stop'
Start-Transcript -Path (Join-Path $PSScriptRoot '..\evidence\sharing.log') -Force
try {
    & (Join-Path $PSScriptRoot 'enable-sharing.ps1')
    if (!$?) { exit 1 }
} catch {
    $_ | Format-List * -Force | Out-Host
    Write-Error $_ -ErrorAction Continue
    exit 1
} finally {
    Stop-Transcript
}
