# Hardware validation — 23 October 2026

- Board: ESP32-S3 revision 0.2, MAC 1c:29:04:be:cc:48, embedded 4 MB flash.
- Original port: COM13, native USB Serial/JTAG VID 303A PID 1001.
- Full pre-AP flash backup completed: `../backups/before-ap-4mb.bin` (ignored).
  SHA-256: `dd831a9e061791732a744a9d8a4d4002ac113ce92bf5cca3e6f4bb386d9565a7`.
- ESP-IDF v5.5.5 build succeeded, TinyUSB 0.21.0~2. See `build.log`.
- Application image SHA-256:
  `80d884e56a9efd7dcda473ae10689ffce96c436ea92014523f9f89d40f90e48b`.
- Flash write verification succeeded. See `flash.log`.
- Standard RTS reset remained in ROM download mode; watchdog reset booted the
  application. The serial detach caused esptool's reset command to report a
  serial exception, but subsequent USB enumeration confirmed successful boot.
- Windows enumerated USB VID 303A PID 4010, serial S3AP1C2904BECC48.
- Native Windows `Remote NDIS based Internet Sharing Device`: status OK;
  network adapter `Ethernet 2`: Up, MAC 1E-29-04-BE-CC-C9.
- Administrator setup enabled sharing from `Ethernet` (Intel I211) to
  `Ethernet 2`. See `sharing.log`.
- SharedAccess service running. Downstream IPv4 address 192.168.137.1/24,
  Preferred. Temporary APIPA address disappeared after ICS initialization.
- User confirmed Internet access from a Samsung S7 and reported a speedtest.net
  download result of 5.6 Mbit/s. This verifies an end-to-end client connection;
  the measurement is user-reported, not an instrumented USB/Wi-Fi benchmark.
- Upload throughput, latency, packet loss, and the individual USB and radio
  contributions have not been measured.
- Later the user reported that both Internet access and the local benchmark
  failed while the S7 remained associated with S3-Ethernet. Firefox retained
  HTTP. Windows still reported RNDIS Up and the correct ICS roles/address, but
  receive counters stopped increasing. This is an unresolved forwarding outage,
  not evidence that the browser benchmark itself is unavailable.
- Restarted the S3 Windows adapter and SharedAccess service using
  `tools/recover-sharing.ps1`; awaiting a client reconnect test. No firmware
  change has been made on the basis of this symptom alone.

## 24 October: repeatable outage and diagnostic revision

- After a power cycle and reapplying ICS, the user completed one Internet speed
  test and one local benchmark. Local result saved by the server: 5.3226 Mbit/s
  download, 5.1511 Mbit/s upload, 31.5 ms median idle HTTP round trip.
- A second local run reached its download phase before both local and Internet
  access stopped, while the phone stayed associated. This demonstrates a
  recurring outage; it does not establish the failing component.
- Diagnostic revision installed: USB receive callback copies into a bounded
  queue; a separate task calls the Wi-Fi transmit API. USB send returns on busy
  instead of recursively waiting. CDC diagnostics report counters and queue state.
- Build and flash verification succeeded. Application SHA-256:
  `f62b9b0fcb5b5c1fde63ea1a675d8da44e220336dea48289eaafeb936877d093`.
- Windows enumerated VID 303A PID 4011, RNDIS `Ethernet 3` and CDC `COM14`.
  CDC recording is active. During initial observation, USB loop counters advance,
  free heap is stable around 267 KB, and queues are empty. One Wi-Fi TX error
  occurred during host setup; no sustained error pattern has yet been observed.
- ICS configuration of the new private adapter fails with 0x80040201. Restarting
  SharedAccess/Netman and assigning 192.168.137.1 did not clear that failure.
  A manual selection in Ethernet > Properties > Sharing has been requested.
- The candidate fix still requires an end-to-end stress test after sharing is
  restored; installation and diagnostic output do not prove the outage is fixed.

## Temperature instrumentation — 24 October

- Temperature-enabled firmware builds successfully; see `build-temperature.log`.
- Adds one-second internal temperature samples, peak since boot and explicit
  sensor status. Sampling uses a separate low-priority task, with overlapping
  sensor ranges for higher temperatures. Diagnostic USB identity remains 4011.
- Recorder syntax check passed. It preserves the raw stream and adds an ignored
  CSV for comparing PC timestamps, device uptime, temperatures and packet counts.
- Flashing and write verification succeeded via COM13. Same USB identity 4011
  returned with RNDIS Ethernet 3 and diagnostic COM14; recorder restarted.
- Application SHA-256:
  `8eb8738b8957a3cfbaef798b056f51e7e6466380311e272c6b7acdd385be448a`.
- Initial hardware samples: 44.9–45.9 C at 8–11 seconds uptime, sensor status 0x0.
  Both raw lines and timestamped CSV rows were verified. This confirms readings,
  not a thermal cause for the previous forwarding failure. Load testing remains.

## Observed USB transmit stall and recovery

- Temperature firmware captured a stall at about 77 seconds uptime: USB TX
  stopped at 263 packets, while Wi-Fi RX and the USB loop counter continued.
  `ready=1`, `can_tx=0`; pending-send age increased past 19 seconds and the
  24-frame Wi-Fi-to-USB queue filled. Wi-Fi TX errors remained zero.
- Temperature during this interval was 50.9–51.9 C, peak 51.9 C. These samples
  identify an outstanding USB network transfer; they do not prove its cause or
  establish overheating.
- Rebooted via the diagnostic CDC `r` command, avoiding a physical reflash.
  Restarted recording and successfully verified ICS Ethernet -> Ethernet 3.
  USB returned to `ready=1`, `can_tx=1`, empty queues. Benchmark endpoint responds
  on the PC; phone testing has been requested. Peak shortly after reboot 52.9 C.
- The next phone benchmark reached download then stalled again at 298 USB TX
  packets. Wi-Fi RX and the USB loop kept advancing, `can_tx=0`, and the upstream
  queue filled. Temperature remained 51.9 C, peak 52.9 C.

## RNDIS short-packet candidate

- Added project-local TinyUSB ECM/RNDIS driver retaining its MIT license.
  RNDIS transfers that end exactly on the endpoint boundary append one zero byte
  within the same submitted transfer. RNDIS MessageLength excludes this byte,
  consistent with Microsoft's USB short-packet documentation. ECM retains ZLP.
- Failed USB submissions now release the busy flag. Additional diagnostics
  report last submitted/completed lengths and submission/completion counts.
- Build and flash verification succeeded. Application SHA-256:
  `4ff416da9fa27c46b03090781d59320cd6eea6ffbebb6f9ccb261a5fbac10fa6`.
- Same VID/PID 303A:4011, Ethernet 3 and COM14. ICS setup verified successfully;
  recorder active. Initial traffic: 137 USB network completions, zero submission
  failures, no packet drops. Initial temperature 57.9 C.
- Consecutive phone benchmark testing is pending. The ZLP interpretation is a
  candidate cause, not proven by the earlier counters alone.

## Factory-fresh replacement board comparison

- User supplied an identical factory-fresh S3 in ROM download mode on COM15.
- Confirmed ESP32-S3 revision 0.2, embedded 4 MB XMC flash, embedded 2 MB PSRAM,
  MAC `1c:29:04:be:83:60` (original: `1c:29:04:be:cc:48`).
- Saved complete factory flash to ignored
  `backups/replacement-1c2904be8360-factory-4mb.bin`. SHA-256:
  `0dc8e79f4bbd9837d8f17e9e6050eed696530921d1fd215ab24a59458215decc`.
- Flashed the exact existing RNDIS-candidate build, without recompiling or
  changing settings. Application SHA-256 remains
  `4ff416da9fa27c46b03090781d59320cd6eea6ffbebb6f9ccb261a5fbac10fa6`.
  All flash write hashes verified; watchdog reset booted the application.
- Windows reused the firmware USB identity and Ethernet 3 / COM14. Runtime USB
  NIC MAC is now `1e:29:04:be:83:e1`, derived from replacement hardware.
- ICS setup verified; PC benchmark server responds. First recorded temperatures
  44.7 C at 14–16 seconds uptime, status 0x0, empty queues and no TX errors.
- Recording to ignored `firmware-diagnostics-replacement-1c2904be8360.log` and
  `temperature-readings-replacement-1c2904be8360.csv`. Original logs retained.
- Repeated S7 benchmarks requested. The board swap alone does not rule hardware
  in or out until comparable load testing is completed.
- Replacement reproduced the outage in the first local download: at about
  46 seconds uptime, USB TX stopped at 1558 submissions and 1557 completions.
  Last submitted transfer length was 110 bytes (not a 64-byte boundary), no
  failed submissions were reported, `can_tx=0` persisted beyond 22 seconds,
  the 24-frame upstream queue filled, and Wi-Fi RX / diagnostic loop continued.
- Peak recorded temperature was 52.7 C. It cooled to 48.7 C by 68 seconds uptime
  without recovering. Sensor reads remained valid; Wi-Fi TX errors were zero.
- This reproduces the same class of outstanding USB transfer on a second board,
  making a defect unique to the original board unlikely. It does not exclude
  shared USB cable/port/host issues or a common board issue. The RNDIS terminator
  candidate has not fixed the outage; this last transfer is not boundary-sized.

## Barebones reset requested by user

- Preserved the diagnostic main component in `firmware/variants/diagnostic`
  and its application binary in ignored backups.
- Current baseline uses explicit core placement: Wi-Fi driver/worker on core 0,
  USB task/interrupt initialization on core 1. Previous forwarding tasks had no
  affinity; no claim of measured optimal CPU utilization was justified.
- Removed temperature sampling and CDC telemetry. Fixed pools hold 16 frames per
  direction; packet callbacks have no heap allocation and do not wait. USB loop
  processes events within a scheduling slice instead of sleeping per frame.
- Restored the registry's original pinned TinyUSB RNDIS source. Verified CMake
  `S3_EXPERIMENTAL_RNDIS:BOOL=OFF` and original source path in build.ninja.
- Build succeeded without compiler warnings. Application SHA-256:
  `3fee308481db3351d3b65d3319ec03c3f3d30306f81cb54def0089de278aaa72`.
- PC browser benchmark server and diagnostic recorder stopped. Payload generation
  had run on the PC, not the S3; this does not rule out transfer-abort/USB effects.
- Flashed the replacement board via ROM COM15; all flash hashes verified.
  Watchdog reset booted the application and Windows reused Ethernet 3 / COM14.
  See `flash-barebones.log`.
- ICS Ethernet -> Ethernet 3 verified successfully, downstream 192.168.137.1/24
  Preferred. Adapter exchanges traffic (20,457 received bytes / 30,447 sent at
  the initial check). CDC produced no data during a two-second check, as intended.
- Confirmed benchmark server and diagnostic recorder processes are stopped.
- Initial phone validation will use ordinary Internet traffic. Sustained
  stability and throughput of this baseline have not yet been measured.

## Successful barebones Internet tests and passive monitoring

- User subsequently reported multiple speedtest.net runs and a 100 MB upload /
  200 MB download at uk.testmy.net, all about 5.5 Mbit/s in each direction, with
  no outage reported. Fan cooling was in use. No chip temperature was sampled
  by that intentionally uninstrumented build. No exact per-run times supplied.
- Preserved its main component in `firmware/variants/barebones` and stable
  application binary in `backups/ap-barebones-stable-3fee3084.bin` (ignored).
- Passive-metrics revision built successfully. Application SHA-256:
  `e2ffd9bfae049cb8388d33b4ab160cf0c71634b03aa3086beb12de7a665bd670`.
  It retains core placement, fixed pools, yield policy and stock RNDIS. The
  experimental driver remains OFF. No performance tuning is bundled.
- Metrics task samples/formats at 1 Hz, core 0 priority 1. Single overwrite queue;
  USB owner sends only if CDC space is available. Packet callbacks only update
  simple counters; no formatted output or temperature reads in the data path.
- PC monitor binds 127.0.0.1:8766 only; no S3/Wi-Fi workload generation or new
  firewall rule. Parser checks passed for missing file, invalid temperature,
  valid samples and strict JSON. Python syntax and startup script parsing passed.
- Flashed replacement through ROM COM15; write hashes verified. Application
  booted and Windows reused COM14 / Ethernet 3. ICS Ethernet -> Ethernet 3 verified.
- Started the recorder with `--label stable-metrics --extended` and loopback
  dashboard on 127.0.0.1:8766. Verified fresh API samples, live browser display,
  complete CSV rows and raw logs. Initial temperature 47.7–49.7 C, peak 49.7 C;
  queues empty, drops and Wi-Fi TX errors zero. See `passive-monitor-preview.png`.
- The old benchmark server remains stopped. User Internet regression tests of
  the passive-metrics build remain to be run; initial logging success does not
  establish unchanged sustained throughput or stability.

Raw logs are local evidence; end-to-end confirmation comes from the user's client
test. Wi-Fi credentials are in an ignored local file.

## Power trial, 24 October 2026

- Reviewed stable-metrics Internet-test log: peak 86.7 C at uptime 407237 ms,
  PC timestamp 2026-10-24T00:22:29.383020+00:00. At peak, queues and pending age
  were zero; no bridge buffer/USB drops in the reviewed interval. Wi-Fi send
  errors reached 143 by uptime 912237 ms. Temperature alone does not establish
  thermal failure or power draw. Details and comparison procedure: docs/POWER.md.
- Preserved stable metrics source and binary before changing the power policy.
- Built power trial successfully, SHA-256
  `7d42de1883d1633a6854cc19f8869a58905d0b8842353e8013f53d1381087bad`.
  Flashed replacement via COM15; write hashes verified; watchdog reset returned
  COM14 / Ethernet 3. ICS reapplied Ethernet -> Ethernet 3.
- Boot clock confirmed 160 MHz, USB event wait 1 ms, clk_err=0x0. Fresh 1 Hz
  telemetry and complete extended CSV recorded under label power-trial.
- Exercised dashboard buttons on hardware: 80 MHz and 240 MHz both confirmed
  in telemetry with clk_err=0x0; returned to 160 MHz. Telemetry continued and
  USB stayed ready. This is a control/idle smoke test, not a throughput test.
- Runtime controls tested with synthetic HTTP requests: valid 80 MHz accepted,
  invalid frequency rejected, foreign Origin rejected, stale telemetry rejected.
  Existing queued commands are ignored on recorder startup. Python syntax passed.
- Internet throughput, loaded temperature and electrical power comparisons are
  pending user tests. No benchmark workload runs on the S3 or PC monitor.

## First power comparison review

User reports equal 5.5 Mbit/s throughput at 80 and 240 MHz, with fan cooling
applied above 85 C in both runs. CSV analysis confirms identical 5.864 Mbit/s
median active downstream frame-byte rate. Heating from first 70 C crossing to
first 85 C crossing took 118 seconds at 80 MHz versus 54 seconds at 240 MHz.
Peaks were 86.7 C and 88.7 C, with different starting/cooling conditions.
Later cooled load medians were 61.7 C and 63.7 C in selected 56-second windows.
80 MHz later showed 293 upstream pool drops during an 11-second upload burst
around 51 C, about 5.3% of Wi-Fi frames received in that interval. Another 20
drops occurred in the sample first reporting the transition to 240 MHz.
There was no equivalent sustained 240 MHz upload for comparison. See
docs/POWER.md for exact windows, limitations and recommended next comparison.
Review was read-only with respect to the board; clock left at 240 MHz.

## 80 MHz / larger upload pool candidate

- Built successfully with pinned ESP-IDF 5.5.5 and stock TinyUSB driver.
  Application SHA-256:
  `1057b5b82e8dfe9edc87bae6610f2d737008e0e4a8e26735876007c992141705`.
  Generated sdkconfig confirms boot CPU frequency 80 MHz. Application size
  0xa60a0, 35% free in the 1 MiB app partition. No compiler warnings/errors found.
- Upstream fixed pool increased 16 -> 32; downstream retained at 16. Main-source
  diff against preserved power-trial-16 confirms the USB loop/scheduling is
  unchanged. No per-packet allocation, extra polling task or rate limiter added.
- Adds cap_up/cap_down telemetry, recorded in fresh upload-buffer80 CSV schema;
  dashboard reads capacities with legacy fallback 16. Conservative maximum
  report length checked at 440 bytes within the 511-byte report payload.
- Python recorder/server syntax passed. Prior sources and application binary
  saved as rollback baseline. Hardware flashing and regression pending physical
  download-mode entry; no claim of reduced drops or unchanged watts yet.

- Subsequently flashed via ROM COM15, write hashes verified, watchdog boot
  returned COM14 / Ethernet 3. Started fresh upload-buffer80 recorder/dashboard.
  Live hardware telemetry confirms cpu_mhz=80, cap_up=32, cap_down=16,
  clk_err=0x0 and temp_err=0x0. Browser confirms queue capacities and fresh samples.
  Initial queues/drop counters/Wi-Fi errors zero, USB ready, free heap about
  184.5 KiB. Ethernet -> Ethernet 3 ICS reapplied. Sustained phone tests pending.

## Scheduling / buffer matrix preparation

- Preserved 32/16 source and application binary as rollback. Added independent
  CMake upload/download frame counts and baseline/idle-credit scheduling flag.
- New scheduling credits actual core-1 idle hook execution before skipping a
  redundant forced delay. Busy periods retain the one-tick yield. The hook is
  a nonblocking flag store and returns true, preserving normal IDF idle sleep.
  Added idle_n/yield_n/sched/heap_min telemetry. Pending age now timestamps dequeue.
- Matrix build script archives full flash sets, ELF/map, sdkconfig and SHA-256
  manifest. Profiles: 64/8, 64/16, 96/8, 96/16, 128/8, 128/16 with scheduling,
  plus a 64/16 old-scheduling control. All boot at 80 MHz.
- Estimated 128-profile load headroom only 35–47 KB relative to the observed
  32/16 load minimum, before workload variation. User-authorized 96 fallback
  chosen for traffic testing; 128 builds are memory-layout checks only.
- Python syntax and PowerShell parser checks passed. Bounded worst-case report
  length 475 bytes, below 511 payload bytes. Archive application hashes, 80 MHz
  config, and ELF map frame-pool sizes verified for completed profiles.
- Trial launcher verifies image hash and S3 ROM identity before stopping owned
  monitor processes, flashing and restoring sharing/fresh timestamped logging.
  No traffic/power results claimed for candidates; physical ROM entry pending.

- All seven profiles completed compilation without compiler warnings/errors.
  Final candidate 64/16 idle-credit SHA-256:
  `d839c125009c17affe62f590b39df87826b7d1b8af74fc6d601137474f68bf15`.
- User supplied a new full-duplex test before ROM entry. Saved the complete
  32/16 baseline as temperature-readings-full-duplex32-baseline.csv. In the
  03:14:30–03:16:30 BST window, 219 upstream drops / 15000 received frames
  (1.46%), 24 Wi-Fi send API errors, peak 54.7 C. 42 seconds had both directions
  >1 Mbit/s; their median combined accepted frame rate 7.142 Mbit/s, peak 7.523.
  The complete old log's minimum observed free heap fell to 167596 B, refining
  projected 128-profile headroom to only 21–33 KB; 96 fallback retained.
- Flashed archived 64/16 scheduling image via verified ROM COM15 identity.
  Windows returned COM14/Ethernet 3; ICS restored and 192.168.137.1 preferred.
  Fresh label sched-u64-d16-s1-20261024-031733. Hardware reports 80 MHz,
  cap_up=64, cap_down=16, sched=1, clock/sensor status 0x0, about 140116 B free
  and 135800 B minimum heap. Initial idle samples show growing idle_n and
  yield_n=0, confirming natural idle is credited. No drops/errors initially.
  Live browser/CSV verified. Traffic load and power regression tests pending.

## 64 upload / 8 download scheduling trial

- On user request, flashed archived u64-d8-s1 through ROM COM15. Application
  SHA-256 `426d52a4effe079666b409688614e2d2c278d8e08746830898129d3597cffbfb`.
  Flash write hashes verified, application USB returned COM14/Ethernet 3.
- Restored ICS Ethernet -> Ethernet 3, 192.168.137.1 preferred. Fresh evidence
  label sched-u64-d8-s1-20261024-032352. Hardware/browser confirm 80 MHz,
  cap_up=64, cap_down=8, sched=1. Initial temperature 40.7 C, heap 152320 B,
  minimum heap 147776 B, all drops and Wi-Fi API errors zero, USB ready,
  clock/sensor error codes 0x0. Same idle-credit scheduling as previous trial.
- Loaded upload/full-duplex comparison pending phone tests. Prior trial logs
  retained; no workload or power improvement inferred from idle smoke test.

## First-run diagnostic firmware

- Built 64/16 idle-credit at 80 MHz with memory/queue observations every 20 ms,
  1 Hz preformatted main + two detail reports, and event-driven error counters.
  Wi-Fi TX codes, failed multicast/unicast/EtherType, enqueue reason, station
  events/RSSI, allocator failures and worst USB loop gap recorded.
- Application SHA-256
  `b78c8606018f186816f4938baacff502dfa7d3388a4ba9e9b681b1df2666ce47`.
  Compilation passed without compiler warnings/errors. Prior matrix/source
  baseline preserved. Diagnostic binary backed up locally.
- Parser fixture with interleaved main/detail/malformed records passed; main
  samples kept separate, hex codes preserved, strict JSON valid. Python syntax
  passed. Bounded report lengths 479/225/404 fit 512-byte transport/report limit.
- Flashed ROM COM15, hashes verified; COM14/Ethernet 3 returned. ICS restored,
  192.168.137.1 preferred. Label first-run-u64-d16-20261024-033912. All three
  streams, temperature/detail CSVs, API and browser verified. Hardware confirms
  80 MHz / 64/16 / sched=1, valid clock/sensor reads, no initial drops, TX or
  allocation errors. Idle free heap 136472 B / minimum 131940 B / largest block
  90112 B. Streams continue at about 1 Hz without growing backlog.
- Approximately 3.6 KB idle RAM overhead plus sampling; no power neutrality or
  root cause claimed. First/repeat user full-duplex tests pending.

## Speedtest.net review, RAM budget and two-client core preparations

- Frozen main/detail CSV snapshots with suffix speedtest-review. Recent five
  inferred windows 08:20–08:27 BST correspond to speed/video/failed-speed/speed/
  video. Upstream pool drops 404/0/427/528/0; Wi-Fi TX API errors
  418/302/198/97/267. All captured TX errors are ESP_ERR_NO_MEM (0x101), unicast
  IPv4, while global allocation-failure count remains zero. No downstream pool
  or USB submission drops, no station disconnects; RSSI about -66 to -58 dBm.
  Peak recent temperature 60.7 C; current firmware stays 80 MHz, 64/16.
- Global minimum free heap first reached 65608 B at 08:20:13. Recent 20 ms low
  79668 B; lowest sampled largest internal block 53248 B. Idle returns near
  133044 B. No continuing leak established. Driver global RX/TX limits are 32/32,
  static RX10, PSRAM off. Provisional idle-free reserve 128 KiB based on 100 KiB
  full-size dynamic data-buffer budget plus contingency, not a proven exact
  two-client minimum. Second-client association/load is unmeasured.
- Prepared AP_MAX_CLIENTS=2 in next source; current running image still allows 4.
  Added observed net init/start heap deltas to details. Same 80 MHz/64/16 with
  Wi-Fi TX-copy worker selectable core 0 or core 1 (USB remains sole owner core 1).
- Both comparison images built without compiler warnings/errors, archived with
  complete flash sets, config/maps and verified hashes:
  core 1 `4776311df4a9dcd6d05cd6dd788cac58de673b53381060be24e3f8ee87449335`;
  core 0 `5bf2e061688cd63e3743b9e7766df53ad03ddead2eb68427e15511287e9b137f`.
  Bounded report lengths 479/274/428, Python/PowerShell syntax and archive hashes
  verified. Neither candidate flashed; no CPU placement benefit claimed.


## Isolated lab board and stock USB hardening, 24 October 2026

- User moved future flashing to new board MAC 1c:29:04:be:d4:f4, ROM COM16.
  Unique USB serial S3LAB1C2904BED4F4 enumerates as CDC COM17 / Ethernet 4.
  Production MAC 1c:29:04:be:83:60 was never flashed; user later unplugged it.
- New SSID S3-Ethernet-Lab, six lower-case word passphrase separated by single
  spaces, kept in ignored private/lab-wifi.txt. Both embedded strings checked
  against the final compiled image; esptool verified written flash hashes.
- Final app SHA256: B6B756B05808175C2412BDF880A727A839763F60CCE5C810E52CFD5EAEDC6005.
  Complete stock flash set preserved under backups/lab-stock-hardened.
  Factory 4 MB readback SHA256:
  0DC8E79F4BBD9837D8F17E9E6050EED696530921D1FD215AB24A59458215DECC.
- Firmware remains 80 MHz, 64/16 buffers, Wi-Fi TX worker core 0 and exclusive
  USB owner/interrupts core 1. Two-client hard cap enabled. Wi-Fi retries only
  ESP_ERR_NO_MEM with 100 ms elapsed budget and 2 ms yielding waits. USB OUT
  retains one class buffer until an app queue slot exists; no callback waits.
  Reset generations cancel retained/queued stale data without ISR pointer edits.
- Production C regression helper/wrapper tests passed: recovery, saturation
  deadline, API execution time, scheduler oversleep, 32-bit timer wrap,
  non-recoverable errors, cancellation, USB reset and suspension ownership,
  fresh RX arriving before reset cleanup. Updated PowerShell scripts parse.
  Flash guard rejects COM15 before touching a serial port.
- Actual dcd_dwc2 compiler preprocessing confirms DMA=0 / slave=1;
  live diag=3 confirms the same. See lab-usb-preprocessor.txt.
- Separate PC-only monitor on 8767 owns only COM17. It displays current board,
  sharing, recovered frames, terminal discards, retry deadlines and RX pauses.
  Existing production monitor was left on 8766. New raw log:
  firmware-diagnostics-lab-stock-words-20261024-092046.log.
- After user authorized switching sharing, Windows COM omitted unplugged
  Ethernet 3 while HomeNet retained its private role. Clearing only that known
  old GUID through legacy WMI Put() fixed 0x80040201. Verified flags now mark
  Ethernet public and Ethernet 4 private, 192.168.137.1/24. The lab password
  reflash kept this USB identity, address and sharing roles.
- Hardware boot/idle telemetry verified: 80 MHz, capacities 64/16, max clients 2,
  no allocator failures, approximately 132 KiB free heap / 88 KiB largest block.
  Measured Wi-Fi init/start heap deltas 37748 / 6212 bytes exclude later runtime
  allocations. These idle observations do not establish a two-client RAM bound
  or demonstrate load stability. Phone Internet/load confirmation is pending.

Live traffic subsequently observed with one client and about 5.57 Mbps phone download in the PC monitor. Receive holds resumed successfully, retries recovered frames, and some 100 ms TX deadlines expired. Queue-overflow counters remained zero in that snapshot; this is not a zero-loss or completed-stability claim. Snapshot: lab-first-traffic.json.
