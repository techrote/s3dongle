# Local browser benchmark

Run `start.ps1` from PowerShell to start the Python standard-library server in
the background. Run `enable-firewall.ps1` as administrator once to allow TCP
8765 to 192.168.137.1 from 192.168.137.0/24 only. No Internet hosting is used.

On a device connected to S3-Ethernet, open **http://192.168.137.1:8765** and tap
**Run all tests**. Keep the browser visible and pause other traffic. Run three
times for a baseline. Firefox mobile uses XMLHttpRequest; no app, file picker,
streaming-upload API, service worker, or HTTPS feature is required.

- Download reads up to 32 MiB of generated binary data, stopping after 12 seconds.
- Upload sends generated 2 MiB blocks until at least 12 seconds have elapsed.
  Only blocks acknowledged by the PC are counted; request overhead is included.
- Idle latency is the median of eight HTTP requests after one warm-up request.
  It includes browser and HTTP overhead and is not equivalent to ICMP ping.
- Payload is generated data; no personal files are read or retained.
- Test results, timestamps, client IP and browser user agent are appended to
  `AP/evidence/benchmark-results.jsonl` (excluded from Git).
- PC-to-itself tests only verify the app; their rates do not measure the S3.

To stop the server:

```powershell
$serverPid = [int](Get-Content C:\s3dongle\AP\evidence\benchmark-server.pid)
Get-CimInstance Win32_Process -Filter "ProcessId=$serverPid" | Select-Object ProcessId,CommandLine
# After checking that it is this benchmark server:
Stop-Process -Id $serverPid
```

To remove the firewall rule, run as administrator:

```powershell
Remove-NetFirewallRule -Name S3Dongle-Local-Benchmark
```

The server is started for the current PC session, not installed as a Windows
service or startup task. Restart it after reboot. The address assumes the current
Windows ICS subnet. Source lives beside this README.
