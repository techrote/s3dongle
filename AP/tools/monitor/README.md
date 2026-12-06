# Two-board operation

Production stays on COM14 / http://127.0.0.1:8766/. Lab is COM17 / http://127.0.0.1:8767/.
Each monitor owns one serial port, log label and PID file; do not stop the production processes.
New start.ps1 invocations require explicit Port and Label and default to HTTP port 8767.
The lab must be identified by USB serial S3LAB1C2904BED4F4, not by the presence of any ESP USB adapter.
New flow-control counters are diag=3; recovered errors are not packet losses.

# Passive temperature and link monitor

This PC-only dashboard reads recorded USB CDC telemetry. It has no upload,
download, speed-test or payload-generation endpoints. It has a local clock
control endpoint for the power-trial firmware. It binds
to 127.0.0.1 only, requiring no firewall rule and carrying no Wi-Fi traffic.

After flashing the passive-metrics firmware, run:

```powershell
& C:\s3dongle\AP\tools\monitor\start.ps1 -Port COM14 -Label upload-buffer80
```

Open **http://127.0.0.1:8766/** on this PC. The page refreshes every two seconds
and displays up to five minutes of history from the recorded stream. Samples
older than four seconds are marked stale; the last temperature is still shown,
and the page does not imply the chip remained at that temperature afterward.

The recorder takes sole ownership of COM14. Use a fresh `-Label` for a separate
test session. Do not run two recorders on the same port. The default label is
`upload-buffer80`; its files are:

- `AP/evidence/firmware-diagnostics-upload-buffer80.log`: full raw stream.
- `AP/evidence/temperature-readings-upload-buffer80.csv`: UTC timestamps,
  temperature, peak, sensor status, packet counters, byte counters, queue depths,
  drops, errors, USB state and pending-send age.
- `AP/evidence/monitor-processes.json`: owned recorder and HTTP server PIDs.

All are ignored by Git. No personal test files or network payloads are logged.
The CSV includes cumulative 32-bit byte counters; rates handle counter rollover
and reset on device reboot. Frame-byte rates include network headers and count
forwarding acceptance, so they are not application goodput or proof of delivery.
The sensor measures approximate internal silicon temperature, not the regulator
or external board surface. There is no automatic thermal shutdown or throttling.

Firmware samples and formats once a second in a low-priority task on core 0.
A one-element overwrite queue keeps only the newest report. The USB owner on
core 1 copies a preformatted line only if CDC has space; it never waits for
logging. Report loss is permitted under congestion. The fixed frame pools,
forwarding task placement and stock RNDIS driver stay at the stable barebones
baseline. The power trial changes idle USB servicing and the CPU clock; see
`AP/docs/POWER.md` for the comparison procedure.

The 80/160/240 MHz buttons submit a request through the recorder, which remains
the sole serial owner. The page confirms the actual reported clock, rather than
assuming a request succeeded. Both cores change together; boot defaults to
80 MHz in the upload-buffer revision and light sleep is disabled. Requests require fresh compatible telemetry
and same-origin JSON. Old commands are not replayed when the recorder restarts.
The raw log records CLOCK_REQUEST events and the CSV records actual CPU MHz,
USB wait and clock error status alongside each temperature sample.

Scheduling trials add `sched` (0 baseline, 1 idle credit), cumulative `idle_n`
and `yield_n`, and `heap_min`. The monitor shows these counters and minimum heap.
Use `tools/start-buffer-trial.ps1` after ROM download entry to select an archived
64/8, 64/16, 96/8 or 96/16 profile and create a fresh timestamped evidence label.
The generic start script now defaults to `sched-u64-d16-s1`; explicit labels in
older examples are historical. Do not append new-schema data to an older CSV.

First-run investigation firmware emits two extra diagnostic lines per second,
stored in `bridge-details-<label>.csv` and the raw log. Temperature/rate samples
remain in their original CSV, so extra lines do not distort throughput. The PC
API keeps diagnostics separate from temperature history, and marks their live
status independently. Firmware aggregates free bytes/queue depths every 20 ms,
and samples largest internal free block, station count/RSSI and temperature at
1 Hz. Allocation-failure and Wi-Fi error counters are event driven. No packet
payloads or client MAC addresses are logged. `rssi=0` means unavailable.

`diag=1` contains free_lo (20 ms sampled low since the last report), current
largest internal block, current internal free bytes, allocation-failure attempt
count/last requested size/capabilities, sampled queue peaks and worst USB loop
interval with uptime of that peak. Main `heap_min` remains the IDF minimum since
boot and can catch dips the sampler misses. Largest block is not captured at
the exact instant of a failure. Allocation failures can originate in any task.

`diag=2` contains actual last Wi-Fi TX return code, cumulative no-memory,
TX-disallowed and event-post errors, multicast/unicast failure counts, last
failed EtherType, error/drop first and last uptimes, separate pool-shortage and
other enqueue-error counts, station joins/leaves/reason, count/RSSI/read status.
These classify API rejections; they are not over-air retry or packet-loss counts.

The processes run for the current PC session; they are not installed as services.
After unplugging or flashing, the recorder exits on serial disconnection and
must be restarted. Stop only the PIDs in monitor-processes.json after verifying
their command lines still identify these scripts. Stop the recorder before
opening COM14 in another application.
