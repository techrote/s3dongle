# S3 Ethernet Wi-Fi access point

**Two distinct profiles:** this page documents [Windows Internet Connection Sharing](docs/LOCAL-SETUP.md). For a printer or other isolated device, use the [local-only USB AP](docs/LOCAL-ONLY-AP.md) instead.

## Publication status (6 December 2026)

This publishes the preserved October AP solution and its experimental variants.
Hardware/installed-image statements below are dated October records, not a new
hardware validation or a claim about the board currently attached. The stock
`firmware` path is the baseline; `firmware-dma` is a separate experiment.
Private credentials, flash images, build directories and packet captures are
excluded. Start with [local setup](docs/LOCAL-SETUP.md) to supply your own board
identity and credentials before using the guarded build/flash scripts.

## Current lab trial: shared-core b/g, no bandwidth limits, 64/16 buffers (24 October 2026)

Installed and live-verified: 64 phone-to-PC / 16 PC-to-phone frames, 80 MHz default,
both bandwidth limits disabled, Wi-Fi and USB owner/IRQ together on core 0, b/g only.
802.11n is disabled. Separate recording label lab-bg-unlimited-u64d16-core0.
Normal BOOT presses cycle 80 -> 160 -> 240 -> 80 MHz; three presses were
verified on the preceding b/g/n image with the same button implementation.
Both 1 Mbps-download trials were cancelled; the unlimited separate-core run also performed poorly.
The matched shared-core image is now installed. See
evidence/lab-bg-unlimited-u64d16-core0-ready-20261024.md for the current installation.
See evidence/lab-next-configs-ready-20261024.md and the installed live snapshot.

## Previous lab trial: 96/24 buffers, 3/2 Mbps (24 October 2026)

Installed and live-verified at 80 MHz: 96 upload frames, 24 download frames,
3 Mbps upload and 2 Mbps download. Fresh recording uses label lab-u96-d24-3m2m.
Initial idle free heap is about 74.4 KB with no allocator failures; sustained-load
headroom is not yet validated. See evidence/lab-96up24down-3m2m-ready-20261024.md.
The 64/16, 3/3 Mbps trial below is retained as the previous comparison.

## Installed pacing trial (24 October 2026)

The lab candidate in `backups/lab-paced3m-20261024` has separate fixed 3 Mbps
upload and download ceilings (6 Mbps combined maximum), with 80 MHz, 64/16
frames and unchanged Wi-Fi aggregation. It uses a small token bucket per
direction, nonblocking USB pacing, and sleeping Wi-Fi TX pacing. Host tests
and the ESP-IDF build pass; flashing and live configuration are verified, with load testing pending. The original
unlimited lab build remains in `backups/lab-stock-hardened`.

Build explicitly with `tools/build.ps1 -UploadLimitKbps 3000 -DownloadLimitKbps 3000`.
Both parameters default to zero (unlimited), including explicit cache overrides.
Diagnostics/PC monitor expose configured limits and pacing wait counters.
Flash only the lab board through the guarded flash tool after entering ROM mode.
See `evidence/lab-paced3m-ready-20261024.md` for accounting, limitations and validation.

## Active boards (24 October 2026)

Future firmware flashing targets the **new lab board only**: ROM COM16,
MAC 1c:29:04:be:d4:f4, application diagnostics COM17, USB serial
S3LAB1C2904BED4F4, SSID **S3-Ethernet-Lab**. Its six-word WPA2 passphrase uses single spaces between words (no punctuation) and
is saved in ignored `private/lab-wifi.txt`. The lab monitor is
http://127.0.0.1:8767/ and its Windows adapter is Ethernet 4.

The working board (MAC 1c:29:04:be:83:60, COM14, Ethernet 3,
SSID S3-Ethernet) keeps its existing firmware and is now unplugged. The user explicitly
authorized moving sharing to the lab after unplugging it. Its old monitor
remains on port 8766 with stale telemetry. **Do not flash the working board.**
Sharing is now verified as **Ethernet Ã¢â€ â€™ Ethernet 4**, gateway 192.168.137.1/24.
The phone can join S3-Ethernet-Lab for Internet tests.

`tools/build.ps1` now defaults to an isolated Lab profile (`build-lab`,
`sdkconfig.lab`, private lab credentials). `tools/flash.ps1` defaults to
COM16, verifies the chip MAC and lab manifest/hash before writing, then
checks the lab's unique USB identity. The old `start-buffer-trial.ps1`
workflow is retired because its archived images share the production identity.
Never use raw idf.py flash as a shortcut around the target checks.

Installed lab image: stock Full-Speed USB (DMA disabled), 80 MHz, 64 upload /
16 download buffers, two-client cap, existing task affinities. It adds
bounded 100 ms Wi-Fi NO_MEM retries outside the USB task, single-buffer USB
receive backpressure, and USB reset generations to discard stale queued data.
`diag=3` separates error attempts, recovered frames, actual TX discards,
retry deadlines, receive pauses and reset cancellations. Host regression tests
and hardware enumeration/idle telemetry passed; load stability is not yet
validated. DMA work follows a successful stock-USB load trial.

Commands for this setup:

```powershell
.\AP\tools\build.ps1
.\AP\tools\flash.ps1
# After flashing, use the lab CDC port discovered by its unique USB serial:
.\AP\tools\monitor\start.ps1 -Port COM17 -Label lab-trial-NEWLABEL -HttpPort 8767
```

`tools/enable-lab-sharing.ps1` (elevated) binds sharing to the verified lab USB
serial. It also clears only the known original adapter's saved private ICS flag
if needed: COM hides the unplugged adapter, while HomeNet WMI retains it.
The legacy WMI Put() path resolved error 0x80040201 on this PC; ordinary
Set-CimInstance could not update that phantom record.

Keep the existing 8767 monitor running unless deliberately restarting that lab
instance. `evidence/board-targets.json` records the current board mapping.

The sections below document earlier experiments and production firmware.


## Power trial (current source)

Current hardware is back to 64 upload / 16 download at 80 MHz with the same
idle-credit scheduler, plus first-run diagnostics. The PC monitor now displays
memory/queue observations, allocation failures, Wi-Fi transmit error categories,
station events and RSSI. Raw detail records are saved separately from temperature
samples. Diagnostic sampling adds a small load and about 3.6 KB idle RAM versus
the earlier 64/16 build; this is an investigation build, not a power measurement.
See the first-run diagnostics section in docs/POWER.md.

Prepared (not flashed): two-client hard cap and core-0/core-1 Wi-Fi TX-worker
comparison images, retaining 80 MHz and 64/16. Build with
`tools/build-core-trials.ps1`; hashes and flash sets in ignored
`backups/two-client-core-trials`. Logs identify driver TX resource failures
without global allocator failure. Detailed test/memory findings: docs/POWER.md.

The latest scheduling candidate retains the 80 MHz default and parametrizes
upload/download pools. It credits actual core-1 idle-task execution before
adding a forced USB-task sleep; continuously busy code still yields. New CSV
fields identify scheduling mode, credited waits, forced yields and minimum heap.
The buffer matrix and a 64/16 scheduling control are built with
`tools/build-buffer-matrix.ps1`; `tools/start-buffer-trial.ps1` verifies the
archived image hash, flashes it, and starts fresh labelled logging and sharing.
The preceding 64/8 scheduling candidate was installed and boot/logging verified;
64/16 tests are recorded and reviewed. Traffic comparison of 64/8 is pending.
See the scheduling trial in docs/POWER.md.

The preceding installed upload-buffer revision changes the boot default to 80 MHz and
increases upstream fixed storage to 32 frames (downstream stays 16). Scheduling,
USB idle waits and RF settings are preserved. Boot clock and queue capacities
are verified on hardware; upload regression tests are pending. See the latest
section of [POWER.md](docs/POWER.md).
Record this revision with label `upload-buffer80` for the new CSV capacity fields.

The preceding installed power-trial build boots at 160 MHz on both cores and waits for
USB events when idle instead of continuously polling. The PC monitor can select
80, 160 or 240 MHz without rebooting and confirms the actual clock in telemetry.
Light sleep is disabled; fixed buffers, core placement and stock RNDIS remain.
See the [power comparison procedure](docs/POWER.md). Sustained throughput at the
lower clocks still needs phone testing; no electrical power saving is claimed
until measured. The previous stable 240 MHz metrics sources and binary are saved.

## Passive metrics

The current source adds passive temperature/counter reporting to the successful
barebones forwarding path. It retains the fixed frame pools, explicit core
placement, scheduling and stock RNDIS driver. A separate low-priority task
samples/formats once a second; the USB owner sends only a preformatted line when
there is space. Reporting never waits for logging and keeps no growing backlog.
The passive build is installed on replacement board `1c:29:04:be:83:60` and
logging through COM14. Its first samples were about 48 C with no queue drops or
Wi-Fi send errors. Repeat Internet tests to check for a monitoring regression.

The [PC-only monitor](tools/monitor/README.md) runs at
`http://127.0.0.1:8766/`. The PC reads serial telemetry; the browser uses loopback,
and no benchmark workload runs on the S3. Continue using Internet tests from the
phone. The [older performance plan](docs/PERFORMANCE.md) is historical context;
power reduction is now the goal. The browser benchmark remains stopped.

## Barebones baseline (preserved)

Built and flashed to replacement board `1c:29:04:be:83:60` on 24 October 2026.
Windows Ethernet 3 and ICS are up. Sustained phone testing is pending.

The preserved `firmware/variants/barebones` component is a minimal AP/USB Ethernet bridge for stability
testing with ordinary Internet traffic. It deliberately has no temperature
task, periodic telemetry, PC benchmark dependency, or per-packet heap allocation.
The prior diagnostic implementation is preserved in `firmware/variants/diagnostic`.

- ESP Wi-Fi task and transmit worker: core 0. USB task and USB interrupt
  allocation: core 1. Both CPUs remain configured for 240 MHz.
- Two fixed pools of 16 Ethernet frames, one per direction. Callbacks copy into
  an available frame and return immediately. Congestion drops frames rather than
  waiting in a callback. Wi-Fi sends execute outside the USB task.
- USB events are serviced repeatedly within each scheduling slice. A periodic
  one-tick yield allows the idle task to run; there is no mandatory per-frame
  one-millisecond sleep.
- Stock RNDIS implementation from pinned TinyUSB 0.21.0~2. The unsuccessful
  project-local transfer-termination candidate is disabled by default with
  `S3_EXPERIMENTAL_RNDIS=OFF`.
- The CDC interface is still enumerated to retain USB identity and the `r`
  reboot command, but sends no diagnostic data. Keep the recorder closed.

Start with normal Internet browsing and sustained downloads on S3-Ethernet,
leaving the browser benchmark server stopped. Record whether a complete transfer
finishes, its size/duration, and whether Internet access survives afterward.
SMB/FTP can be introduced later as a separate controlled test. No transfer server
or extra sharing service is needed for the initial Internet baseline.

Explicit affinity and fixed buffers remove confounding factors; they have not
demonstrated stability in the user's repeated Internet tests, including a 100 MB
upload and 200 MB download around 5.5 Mbit/s in both directions. Earlier outage
results below apply to the previous diagnostic revisions. This does not isolate
which individual barebones change improved stability.

**Current result:** built and flashed on 23 October 2026. Windows starts the USB
RNDIS driver, and ICS is enabled with downstream address 192.168.137.1/24.
User confirmed Internet access on a Samsung S7, reporting 5.6 Mbit/s download
on speedtest.net. See
[hardware validation](evidence/VALIDATION.md).

The ESP32-S3 presents a USB RNDIS Ethernet adapter to Windows and runs a WPA2
2.4 GHz access point. Firmware forwards Ethernet frames between USB and Wi-Fi.
Windows Internet Connection Sharing (ICS) supplies NAT, DHCP and DNS from the
computer's Ethernet connection. Keep the computer awake and the board connected.

Topology: Wi-Fi client -> S3 AP -> USB RNDIS -> Windows ICS -> Ethernet -> Internet.
No additional PC forwarding daemon is required. This is IPv4 Internet sharing;
it does not put clients directly on the upstream Ethernet subnet.

## Connect

After flashing, Windows should enumerate `S3 WiFi AP USB Ethernet` as a network
adapter. COM13 disappears because the application uses USB OTG instead of the
ROM USB Serial/JTAG peripheral. The diagnostic revision also exposes a CDC
serial port (COM14 on the development PC).

Run in **PowerShell as Administrator**:

```powershell
& C:\s3dongle\AP\tools\enable-sharing.ps1
```

The upstream defaults to `Ethernet`; use `-Upstream 'adapter name'` to change it.
The script identifies the S3 by USB VID/PID 303A:4010 (original) or 303A:4011
(diagnostic revision) and refuses to replace sharing configured for unrelated
adapters. Windows chooses the downstream address
(commonly 192.168.137.1). Do not manually bridge the upstream adapter.

Join `S3-Ethernet` with the password in `AP/evidence/wifi-credentials.txt`.
This local file and the generated credential header are excluded from Git.
Check that the client receives an IPv4 lease and gateway, then test a website.
If association succeeds but no address is assigned, check ICS first.

To undo sharing, run the same script with `-Disable` as administrator.

## Build and flash

For browser-based local performance measurements, see the
[local benchmark](tools/benchmark/README.md). While its PC server is running,
open `http://192.168.137.1:8765` from a device on S3-Ethernet.

ESP-IDF v5.5.5 and TinyUSB 0.21.0~2 are used. The existing local toolchain is
activated by the build script:

```powershell
& .\AP\tools\build.ps1
& .\AP\tools\flash.ps1 -Port COM13
```

First build generates a random 24-character WPA2 password. Edit the generated
`firmware/main/ap_credentials.h` to change SSID/password, then rebuild and flash.
The firmware supports four stations on channel 6. Frame queues are bounded;
frames are dropped under congestion. No throughput or latency guarantee is made.
The native USB link operates at full speed (12 Mbit/s signalling, with lower
usable throughput). Application firmware embeds the AP credentials; keep binary
images private if the password must remain private.

## Recovery

Hold BOOT, press/release RESET, then release BOOT (or reconnect USB while holding
BOOT). ROM download mode restores a serial port; its number may change.
The full flash saved immediately before installing AP firmware is local-only:

```powershell
python -m esptool --chip esp32s3 --port COM13 write-flash 0 AP/backups/before-ap-4mb.bin
```

## Implementation and licensing

Project additions use Apache-2.0. The vendored USB component is copied from the
BLE project's Espressif USB dongle component, retaining its licenses and headers.
This project changes its standalone RNDIS USB device class to E0/01/03 for Windows.
TinyUSB calls run in one task; the Wi-Fi receive callback only copies and queues
frames and releases the Wi-Fi driver buffer. No ESP lwIP netif or DHCP server is
created, so DHCP broadcasts reach Windows over USB. Private ESP Wi-Fi APIs tie
this implementation to the tested IDF version.

## Diagnostic revision

The current build queues packets in both directions. A separate task calls the
Wi-Fi transmit API, so the TinyUSB receive callback never calls it directly.
USB send returns immediately if its endpoint is busy. A CDC interface emits
packet counters, drops, queue depths, free heap, USB readiness, and pending-send
age once a second. Record it with:

```powershell
python AP/tools/record-diagnostics.py
```

Output is appended to the ignored `AP/evidence/firmware-diagnostics.log`.
Temperature diagnostics are sampled once per second in a separate low-priority
task: `temp_c` is the internal die temperature in Celsius, `temp_max_c` is the
highest valid sample since boot, and `temp_err=0x0` means the last read succeeded.
An invalid reading is reported as `nan` with an error code rather than reusing
a stale value. Overlapping 20Ã¢â‚¬â€œ100 C and 50Ã¢â‚¬â€œ125 C sensor ranges are used as the
chip warms/cools. Readings are approximate and do not by themselves diagnose
overheating. The recorder also appends `AP/evidence/temperature-readings.csv`
with PC UTC timestamps, device uptime, temperatures, errors and packet counters.
Do not open the same COM port in another program while the recorder is running.
Use `--label replacement-1c2904be8360` to keep a board comparison in separate
raw-log and temperature-CSV files, without changing the firmware.
Sending `r` on this diagnostic port reboots the firmware.

Changing to the diagnostic USB identity creates a new Windows network adapter
(`Ethernet 3` here). If sharing configuration fails with 0x80040201, open
`ncpa.cpl`, open the upstream Ethernet adapter's Properties > Sharing, uncheck
sharing and apply; reopen Sharing, enable it and select the new S3 adapter.
Hardware stress validation of this revision is pending; the previous revision
repeatedly stopped forwarding under traffic.

The project-local `ecm_rndis_device.c` is derived from the pinned TinyUSB driver
(MIT license retained). It appends Microsoft's permitted one-byte zero terminator
when an RNDIS message is exactly a multiple of the USB endpoint packet size,
instead of queuing a separate zero-length transfer on completion. It also
releases the busy flag if USB transfer submission fails. CMake replaces only the
ECM/RNDIS source in the dependency target; managed registry files are unchanged.
Additional diagnostics `net_len`, `net_done_len`, `net_done` and `net_fail` report
the last submitted/completed transfer lengths, completion count and failed
submissions. This change is a candidate fix pending stress testing.
See [Microsoft's USB short-packet rules](https://learn.microsoft.com/en-us/windows-hardware/drivers/network/usb-short-packets).

References:
- [Espressif USB dongle](https://github.com/espressif/esp-iot-solution/tree/4962410c80a51cd5822da1d8d2041eb4285265f1/examples/usb/device/usb_dongle)
- [Microsoft ICS interfaces](https://learn.microsoft.com/en-us/windows/win32/api/netcon/nn-netcon-inetsharingconfiguration)

## Coordinating phone tests

Prepare and arm any bounded capture first. Ask the user for a start cue through
the asynchronous question tool, then start recording on their reply. Do not
spend the capture interval waiting for them to notice a prompt. The lab capture
helper now waits for its per-session cue file by default and identifies the
USB miniport by interface GUID. Capture a single regular speed test when
examining late-download freezes; video testing has already supplied a useful
comparison and adds little upload pressure.
