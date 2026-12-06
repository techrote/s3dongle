# Lab pacing trial: installed; load testing pending

The user accepted a flat limiter and suggested 3 Mbps upload plus 3 Mbps download. This candidate implements separate fixed ceilings of 3,000,000 bits/s in each direction (6 Mbps combined maximum), with no bandwidth borrowing. Limits charge complete bridged Ethernet frame bytes, so application payload rates will be slightly below 3 Mbps. This is a pacing experiment, not a demonstrated stall fix.

The CPU remains 80 MHz, fixed frame pools 64 upload/16 download, Wi-Fi TX worker core 0, USB owner/IRQ core 1, USB slave mode, and the existing aggregation/protocol settings. Only the lab board was flashed after MAC verification; the production board was not changed.

## Implementation

- Independent token buckets, each with a two-full-frame burst allowance (3,028 bytes). Idle time cannot accumulate a larger burst.
- Integer microsecond accounting retains fractional credit. Readiness queries do not consume tokens; successful downstream Wi-Fi or upstream TinyUSB handoffs do. No added packet-path allocation or new task.
- USB upload pacing is a nonblocking eligibility check. The owner keeps running TinyUSB event processing, retained receive handling, CDC commands and diagnostics; when waiting it uses the existing event wait rather than spinning.
- Download pacing sleeps the Wi-Fi transmit-copy worker, rounded up to a real RTOS tick and rechecked before sending. Existing bounded Wi-Fi retry and cancellation behavior remains.
- USB generation changes reset the appropriate pacing history along with the existing stale-frame cancellation mechanism.
- diag=3 includes up_limit_kbps, down_limit_kbps and independent wait counters. The PC monitor displays these when present; older running firmware is explicitly labelled as lacking pacing telemetry.
- No clock, Wi-Fi aggregation, packet size, frame count or benchmark workload changes are bundled with the trial.

Pacing operates at bridge egress. It does not directly command the phone's radio transmitter to send at 3 Mbps, and sender adaptation still depends on transport feedback. Existing finite queues and drops remain; no claim of a complete queue-management or fairness solution is made. Backlog can move upstream if the path remains overloaded. Hardware tests must compare browser pauses, queue delay, drops, completion-based rates, USB servicing, temperature and idle/yield counters.

## Validation

- Production flow-control regression passed: retained USB ownership, reset/suspend handling, Wi-Fi retry time bounds and cancellation.
- Actual production limiter tested with a simulated clock: disabled mode, independent rate budgets, five-second sustained capacity, variable frame sizes, fractional refill/ceiling rounding, non-consuming readiness checks, no underflow, long-idle burst cap, USB-generation-style reset.
- ESP-IDF 5.5.5 lab firmware compiled and linked successfully. Compiled CMake cache confirms both limits 3000 kbps and 64/16 buffers. sdkconfig confirms 80 MHz and both AMPDU directions still enabled, BA windows six.
- PC monitor JavaScript syntax check passed. Live API verifies 80 MHz, 64/16 pools, both configured limits at 3000 kbps, slave USB mode and fresh diagnostics.

Candidate application SHA-256: `D8723570A33E21D8BA293B62F9E0B5F06D5A88EA6250A8ECBBC78AF1EAE4C62D`.

Complete candidate flash set: `AP/backups/lab-paced3m-20261024`. Previous installed image remains available at `AP/backups/lab-stock-hardened`, SHA-256 `B6B756B05808175C2412BDF880A727A839763F60CCE5C810E52CFD5EAEDC6005`. Pre-pacing source snapshot: `AP/firmware/variants/pre-pacing-20261024`.

Rebuild explicitly:

```powershell
.\AP\tools\build.ps1 -UploadLimitKbps 3000 -DownloadLimitKbps 3000
```

Omitting both parameters produces an unlimited build; the build script explicitly passes zeros so cached trial settings cannot silently persist. Upload and download rate settings are recorded in the board manifest.

Flash only through the MAC/USB-identity-guarded `AP/tools/flash.ps1`, targeting the lab board's ROM COM16, MAC `1c:29:04:be:d4:f4`, USB serial `S3LAB1C2904BED4F4`. Entering ROM download mode requires the user's physical BOOT/RESET action. Flash hashes and the application USB identity were verified. Separate recording started in firmware-diagnostics-lab-paced3m-20261024-133340.log. At verification the temperature was 44.9 C, free heap 132608 bytes, with no upload/download/USB drops or allocation failures. Sustained load behavior remains unvalidated.

