# Power and temperature trials

Goal: reduce power consumption while retaining roughly 5.5 Mbit/s application
throughput and reliable AP operation. Temperature is a useful comparison under
fixed conditions, but does not measure electrical power. A USB power meter can
measure total board input power, including the regulator and other components.

The preceding 240 MHz passive log reached 86.7 C at device uptime 407237 ms
(2026-10-24 00:22:29 UTC). Queues and pending-send age were zero at that sample.
No bridge buffer/USB drops were observed in the reviewed interval; Wi-Fi send
errors were present (143 by uptime 912237 ms). The log does not establish a
thermal failure. Active downstream frame-byte rates were around 5.86 Mbit/s,
including network headers; the recorded interval did not contain a sustained
large upload. User-reported Internet tests remain the application baseline.

## Installed trial

- Boot at a fixed 160 MHz on both cores; runtime choices 80/160/240 MHz.
- TinyUSB waits up to one millisecond for an event when no frame can be sent.
  USB events wake it immediately. A newly queued Wi-Fi frame without a USB
  event can wait up to that timeout. Ready transmit work avoids the wait.
- Preserve the periodic scheduler yield, fixed pools, core placement and stock
  RNDIS driver. Temperature formatting stays outside packet callbacks.
- Light sleep is disabled. No Wi-Fi RF power, beacon or AP sleep changes.

Use the PC monitor at http://127.0.0.1:8766/ to select a clock and check the
confirmed value. No reflash or reboot is required. The current choice lasts
until reboot. Select 160 MHz to return to the initial trial setting.

## Comparison procedure

1. Keep board position, fan speed/distance, room conditions and phone position
   fixed. Use the same Internet test server and transfer sizes in each run.
2. Start at 160 MHz. Record idle temperature after it settles, then run repeated
   download and upload tests long enough for load temperature to approach a
   plateau. Record throughput, temperature, errors and any connection outage.
3. Repeat at 80 MHz. A provisional acceptable result is throughput within 5% of
   the approximately 5.5 Mbit/s baseline (about 5.2 Mbit/s or better), with no
   meaningful latency/stability regression. Internet variation requires repeats.
4. If needed, repeat at 240 MHz with the same event-wait firmware. This isolates
   the clock effect from the USB wait change. The preserved older 240 MHz build
   used polling; comparison with it requires reflashing.
5. Choose the lowest clock that passes. If 80 MHz loses throughput but 160 MHz
   passes, a later trial could investigate dynamic frequency scaling. It is not
   enabled in this build.

Logs: `AP/evidence/firmware-diagnostics-power-trial.log` and
`AP/evidence/temperature-readings-power-trial.csv`. Samples include the actual
clock, so a single session can contain multiple labelled-by-clock intervals.
The monitor shows only recent history; use the complete files for comparisons.
No benchmark payload generation runs on the board or the monitor server.

The previous stable 240 MHz sources are preserved in
`AP/firmware/variants/stable-metrics-240`, with binary
`AP/backups/ap-stable-metrics-240-e2ffd9bf.bin` (local, ignored).

## First comparison results, 24 October 2026

Times below are BST (UTC+1), from the power-trial CSV. User reports unchanged
5.5 Mbit/s application throughput. Both clock settings used the new USB wait.

| Observation | 80 MHz | 240 MHz |
| --- | --- | --- |
| Sustained-download period, approximately | 01:41:54–01:46:58 | 01:54–01:59 |
| Median active download frame-byte rate (>1 Mbit/s samples) | 5.864 Mbit/s | 5.864 Mbit/s |
| Peak temperature in long clock interval | 86.7 C | 88.7 C |
| First crossing 70 C to first crossing 85 C during download | 118 seconds | 54 seconds |
| Late cooled download temperature, median of selected 56-second windows | 61.7 C | 63.7 C |

The 80 MHz chip started its download warmer (65.7 C at the first >4 Mbit/s
sample) than the 240 MHz run (54.7 C), so whole-run peak differences are not a
controlled measurement. The 70-to-85 C interval avoids that starting-temperature
difference and precedes the sharp cooling seen after each peak. Fan application
times were not logged; neither run establishes a passive equilibrium temperature.
The selected cooled windows are 01:45:55–01:46:50 and 01:57:55–01:58:50.

The long downloads show no bridge drops or USB backlog. However, a later upload
burst at 80 MHz (01:52:49–01:52:59) caused 293 Wi-Fi-to-USB pool drops. Relative
to 5570 received Wi-Fi frames over 01:52:48–01:52:59, that is about 5.3%.
The queue reached 15/16 and accepted upstream frame rates were about 5 Mbit/s.
This happened around 51 C, suggesting capacity/burst pressure rather than heat.
Another 20 drops appear in the first sample reporting 240 MHz at 01:53:33;
that one-second transition cannot cleanly be attributed to either clock.
The 240 MHz interval contains no comparable sustained high-rate upload, so it
does not establish whether higher CPU frequency fixes the upload queue pressure.

Across the reviewed recording, USB remained ready, maximum sampled pending-send
age was 2 ms, and sensor/clock error codes stayed zero. Wi-Fi transmit errors
increased by 24 in the long 80 MHz interval and 8 in the long 240 MHz interval;
these unequal workloads do not establish a clock-dependent error rate. No stall
or steadily accumulating backlog is evident in the sampled counters.

80 MHz is a strong candidate for downloads. Before selecting it as the permanent
default, compare a long upload at 80 and 240 MHz with the same server/cooling,
watching application throughput and the Wi-Fi-to-USB drop count. Temperature
alone cannot quantify the electrical power saving. Clock setting was left at
the user's 240 MHz reference setting after this read-only review.

## Heatsink upload and mixed traffic review

Snapshot ends 24 October 2026 at 02:34:08 BST, saved locally as
`AP/evidence/temperature-readings-power-review-snapshot.csv`. User reports a
stationary board with heatsink, sustained upload, then combined transfers and
clock changes. These time windows are inferred from traffic, not explicit test
markers; transfer phases can overlap.

| Window (BST) | New upstream drops | Peak temperature |
| --- | ---: | ---: |
| 02:22:30–02:26:20, upload at 80 MHz | 405 | 60.7 C |
| 02:26:20–02:30:20, subsequent traffic at 80 MHz | 73 | 66.7 C |
| 02:30:20–02:34:08, mixed traffic and clock changes | 574 | 69.7 C |

The main upload had 167 one-second samples above 3 Mbit/s upstream with median
5.330 Mbit/s accepted Ethernet frame bytes. The first window's 405 drops were
about 0.52% of 77157 received Wi-Fi frames. Upstream queue reached 16/16.
This reproduces pool drops without physical handling and at modest temperature.
During the first stable 160 MHz interval (02:30:55–02:31:44), counters increased
by 397 upstream drops. Higher clock therefore did not eliminate drops in this
mixed workload. Subsequent intervals had substantially different upload load,
so raw per-clock drop counts are not controlled clock comparisons.

Across these windows: 1052 new upstream pool drops, zero downstream pool drops,
zero USB submission drops, maximum sampled pending age 3 ms. USB remained ready;
clock/sensor error codes stayed zero. Four new Wi-Fi transmit API errors occurred
in the later mixed window. Temperature at the snapshot end was 62.7 C at 80 MHz.
The since-boot peak field remained 88.7 C from the older uncooled reference;
69.7 C is the maximum actual temperature in this new review interval.

No persistent USB stall is evident. Drops correlate with upstream pool pressure,
not excessive temperature. RF timing could influence bursts but is not measured
by these counters. No firmware/clock changes were made during this review.

## Upload buffer candidate

The next candidate makes 80 MHz the boot default and increases only the upstream
fixed pool from 16 to 32 frames. Downstream remains 16. This adds 24256 bytes of
static frame storage and 128 bytes of queue pointer storage on this target.
Callbacks still never wait or allocate packet memory. USB idle event waiting,
periodic scheduler yields, task priorities, affinity, RF settings and light-sleep
policy remain unchanged so the buffering effect can be assessed separately.
No additional polling task or deliberate increase in active CPU duty is added;
electrical power still requires measurement rather than an assumption.

The extra 16 full-size Ethernet frames represent about 39 ms of data at 5 Mbps.
This absorbs finite bursts but cannot cure a sustained arrival rate above USB's
drain rate. A deeper queue can increase latency under congestion. It is bounded
at 32 frames rather than consuming all available RAM.

A simple 5 Mbps dequeue limiter is intentionally not enabled: slowing the USB
drain at the point where buffers already overflow can increase drops. Effective
TCP shaping needs feedback to the sender; a simple bridge-side limiter cannot
promise lossless shaping. Such a trial should be separate from increasing the
pool, with intentional limiter drops counted separately. No packet parsing,
TCP rewriting or per-packet timers are added in this candidate.

Record under a fresh label `upload-buffer80`; telemetry adds `cap_up=32` and
`cap_down=16`, and the monitor reads the reported capacities. The old recording
and `firmware/variants/power-trial-16` preserve the prior comparison baseline.
Repeat the stationary heatsink upload and mixed transfer; compare drops per
received frame, throughput, temperature and latency. Boot-default and buffer
changes require flashing; selecting 80 MHz in the old firmware alone does not
install this candidate.

## 32-buffer comparison results

Reviewed a frozen `temperature-readings-upload-buffer80-review.csv` snapshot
against `temperature-readings-power-review-snapshot.csv`; all windows below are
at 80 MHz, with user-reported stationary heatsink tests. Times are BST on
24 October 2026. Phases are inferred from traffic; there are no test markers.

| Phase | 16 buffers | 32 buffers |
| --- | --- | --- |
| Standalone upload window | 02:23:15–02:26:20 | 02:53:18–02:55:40 |
| Upload window duration | 185 s | 142 s |
| New upstream drops / received Wi-Fi frames | 405 / 77131 | 103 / 61015 |
| Upstream drop fraction | 0.525% | 0.169% |
| Median accepted upstream frame rate in upload-dominant seconds | 5.336 Mbit/s | 5.325 Mbit/s |
| Peak temperature in upload window | 60.7 C | 59.7 C |

Upload-dominant seconds mean upstream >3 Mbit/s and downstream <0.5 Mbit/s.
This avoids idle/ramp time distorting the active throughput comparison. Drop
counts include the entire stated windows, with rates from endpoint differences.
The normalized upload loss fraction improved by about 68%; active accepted
throughput differed by only -0.2%. These are bridge frame-byte observations,
not browser application goodput or proof that all accepted frames were delivered.

The new mixed phase, 02:49:48–02:53:17, had 408 upstream pool drops / 54670
received Wi-Fi frames (0.746%). About 270 drops occurred in its first 10 seconds
starting 02:49:50. The earlier 80 MHz mixed windows had 73/30232 drops (0.241%)
at 02:27:55–02:29:55 and 47/8470 (0.555%) at 02:30:20–02:30:54, before the
clock changes. Thus mixed traffic did not show a consistent buffering benefit.
Offered workloads were not matched: new mixed mean up/down frame rates were
0.908/5.061 Mbit/s versus 1.182/3.753 and 2.238/1.737 Mbit/s previously.
Raw totals or per-clock intervals with different load cannot isolate causality.

Across the complete new recording there were 511 upstream drops, zero downstream
pool drops, zero USB submission drops, and two Wi-Fi transmit API errors. USB
remained ready, pending-send age peaked at 3 ms, upstream queue reached 31/32,
and actual clock stayed 80 MHz. Whole-run peak temperature was 62.7 C. There is
no persistent USB stall evident, but finite burst pressure remains. A 1 Hz queue
snapshot can miss full-pool peaks; 31/32 does not contradict recorded shortages.

The larger pool helps the standalone upload and preserves active throughput,
but does not eliminate mixed-load bursts. No firmware or clock changes were made
during the comparison. Electrical power was not measured.

## USB scheduling and buffer matrix trial

Inspection found a potentially redundant sleep: TinyUSB can block waiting for
an event and allow the core-1 idle task to execute, then the bridge immediately
adds a one-tick delay. A candidate registers an ESP-IDF core-1 idle callback
which only stores a flag and returns true (normal idle behavior). At the existing
one-millisecond scheduling checkpoint, the USB owner atomically consumes that
flag. If idle already ran, it skips the extra delay. Otherwise the original
one-tick delay remains. Idle from a forced delay is cleared, so it is not credited
again. This uses actual idle execution, not elapsed event-processing time, to
preserve watchdog servicing under heavy traffic. No busy-wait, clock increase,
packet timer or rate limiter is added. Under traffic, improved USB availability
could change CPU duty and power; these remain measurements, not guarantees.

Task affinity, priorities, TinyUSB/RNDIS implementation, 80 MHz boot clock, RF
configuration and light-sleep policy remain unchanged. Pending-send timestamps
now use the actual dequeue time rather than the previous scheduling-slice time.
Telemetry adds sched, idle_n, yield_n and heap_min. A baseline control with the
same 64/16 pool and old scheduling is included to isolate scheduling changes.

| Upload / download frames | Estimated idle heap | Estimated heap at previously observed 32/16 load minimum |
| --- | ---: | ---: |
| 64 / 8 | 152328 B | 131020 B |
| 64 / 16 | 140136 B | 118828 B |
| 96 / 8 | 103560 B | 82252 B |
| 96 / 16 | 91368 B | 70060 B |
| 128 / 8 | 54792 B | 33484 B |
| 128 / 16 | 42600 B | 21292 B |

Estimates subtract added static frames and queue pointer storage from observed
32/16 values (188904 B idle and 167596 B minimum after the new full-duplex run),
before small instrumentation overhead. Other workloads have used
more Wi-Fi heap, so these are not guaranteed worst cases. Both 128 profiles are
built for memory-layout inspection, but excluded from the normal trial launcher
because of marginal headroom; use the user-authorized 96 fallback for traffic.
Compilation success alone does not establish runtime safety.

Matrix build archives complete flash sets, ELF/map, sdkconfig and SHA-256 manifest
under ignored backups/buffer-matrix. Select one using start-buffer-trial.ps1,
which verifies its application hash and starts unique timestamped logs after
flashing. ROM entry remains manual. The first candidate is 64/16 with idle credit.
Suggested next profiles are 64/8, 96/16 and 96/8, with the 64/16 baseline control
available to assess scheduling independently. Each needs the same stationary
heatsink upload-only and combined traffic tests. Keep each trial's clock at 80.
Compare drop fraction, accepted byte rates, pending time, temperature, minimum
heap, and whether download buffering of 8 introduces new downstream drops.
Watch for decreased heap headroom and added latency from deeper queues.

The first 64/16 scheduling candidate was flashed and boot-verified. Traffic and
power comparisons for the candidates remain pending user tests.

## Initial 64/16 scheduling results

Saved snapshot `temperature-readings-sched64-review.csv`, ending 03:21:35 BST.
Test windows inferred from the burst pattern; user confirms final two runs were
240 MHz. Active combined rate is median up+down frame-byte rate in seconds where
both directions exceed 1 Mbit/s; it includes protocol headers and is not goodput.

| Approximate run window (BST) | CPU | Upstream drops / received frames | Drop fraction | Active combined median | Peak temp |
| --- | ---: | ---: | ---: | ---: | ---: |
| 03:19:04–03:19:23 | 80 MHz | 260 / 5954 | 4.37% | 7.236 Mbit/s | 54.7 C |
| 03:19:26–03:19:44 | 80 MHz | 10 / 5530 | 0.18% | 6.825 Mbit/s | 53.7 C |
| 03:19:49–03:20:05 | 80 MHz | 6 / 5656 | 0.11% | 6.837 Mbit/s | 54.7 C |
| 03:20:19–03:20:35 | 240 MHz | 129 / 5469 | 2.36% | 7.707 Mbit/s | 57.7 C |
| 03:20:39–03:20:57 | 240 MHz | 38 / 5956 | 0.64% | 7.252 Mbit/s | 57.7 C |

Overall per-clock active combined medians: 6.865 Mbit/s at 80 MHz and 7.541 at
240 MHz (about 10% higher), with changing directional balance. Upstream pool
drops still occurred at both clocks. The 80 MHz first run accounts for 260 of
276 drops, so startup/run variation dominates the pooled rate. The preceding
32/16 full-duplex reference had 1.46% upstream drops and 7.142 Mbit/s active
combined median; current 80 MHz pooled loss about 1.61% does not establish an
overall loss improvement despite two much cleaner later runs.

Only one forced one-tick yield was recorded across this entire snapshot; actual
idle execution was credited about 123617 times. This verifies the new policy is
active and indicates the deliberate extra sleep is not the main remaining cause
of overflow. It does not exclude other task/host scheduling or natural USB waits.
Maximum sampled upstream depth 63/64, pending age 3 ms; zero downstream pool
drops, USB submission drops and Wi-Fi transmit API errors. USB remained ready.
No clock/sensor errors or resets observed. Short tests do not measure thermal
equilibrium or electrical power.

Minimum-ever heap 95556 B was substantially lower than the minimum sampled
current heap. At identical transient allocation demand, 96/16 projects about
46788 B remaining and 96/8 about 58980 B; 128/16 would exhaust that margin and
128/8 leave only about 10 KB. These are estimates, further supporting the 96
fallback. Next trial is 64/8 at 80 MHz to isolate download-pool reduction, before
moving to 96 variants with careful minimum-heap monitoring. No clock/firmware
changes were made during this review.

## 64/8 scheduling trial results

Snapshot `temperature-readings-sched64x8-review.csv`. User reports three 80 MHz
runs, one 160 MHz run, then one 240 MHz run; actual clock telemetry confirms this.
Windows below inferred from traffic; times BST. Rates use the same active duplex
criterion (>1 Mbit/s each direction), accepted Ethernet frame bytes, not goodput.

| Run window | MHz | Upstream drops / received frames | Upstream loss fraction | Downstream pool drops | Active combined median | Peak temp |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 03:27:43–03:28:00 | 80 | 1136 / 6885 | 16.50% | 7 | 7.359 Mbit/s | 51.7 C |
| 03:28:04–03:28:21 | 80 | 5 / 5538 | 0.090% | 2 | 6.883 Mbit/s | 48.7 C |
| 03:28:26–03:28:44 | 80 | 4 / 5423 | 0.074% | 0 | 7.333 Mbit/s | 49.7 C |
| 03:28:53–03:29:10 | 160 | 27 / 5317 | 0.508% | 0 | 7.429 Mbit/s | 49.7 C |
| 03:29:19–03:29:36 | 240 | 10 / 5778 | 0.173% | 0 | 7.109 Mbit/s | 50.7 C |

The first run dominates upstream loss (1136 of 1145 at 80 MHz) and contains
166 Wi-Fi transmit API errors. Another 34 API errors preceded the tests, for
200 since boot. Later tests have no new API errors. This repeat of a poor first
run followed by clean runs merits investigation; it does not establish a cause.
Both clocks above 80 still show drops and throughput has no monotonic clock
relationship in this small sample. Test balance and initial conditions vary.

Compared with 64/16's later 80 MHz runs (10 and 6 upstream drops), 64/8's 5 and 4
are also small. This is insufficient evidence that reducing the downstream pool
improves upstream loss. It did introduce 9 downstream pool drops, whereas 64/16
had zero in its reviewed recording. Retaining 16 downstream frames is preferable
unless RAM constraints warrant trading that burst tolerance away.

USB stayed ready, no USB submission drops, maximum sampled pending age 3 ms,
only one forced yield since boot; no clock/sensor errors. Peak actual temperature
51.7 C, so the first-run loss is not evidence of overheating. Minimum-ever heap
fell to 74300 B on this 64/8 build. Equivalent allocation pressure projects only
about 25532 B remaining at 96/8 and 13340 B at 96/16 (including queue pointer
storage differences). These estimates supersede earlier optimistic headroom
calculations. Do not advance blindly to larger pools; check transient allocation
pressure and whether sufficient reserve can be preserved first. No firmware or
clock changes were made during review; user returned clock to 80 MHz afterward.

## First-run investigation firmware, 64/16 at 80 MHz

Returned to 64 upload / 16 download frames at 80 MHz as requested, preserving
the idle-credit scheduler and RF settings. Source/API review shows
esp_wifi_internal_tx copies frames into the Wi-Fi driver, so transient Wi-Fi
allocations/buffer pressure can coexist with fixed bridge frame pools. TX errors
can also indicate state/authentication/post failures; old aggregate counts do
not establish heap exhaustion or antenna failure.

Added a low-priority 20 ms sampler for free bytes and queue depths, aggregated
into 1 Hz detail records. Temperature reads, string formatting, largest-block
heap inspection and station list/RSSI queries remain 1 Hz outside the packet
callbacks. Counters/timestamps classify enqueue failures and actual TX API
errors in their existing owners. A nonblocking allocator-failure hook only
records count/size/capabilities atomically; it does not allocate or log. USB loop
gap maximum uses the loop's existing timer read. Joins/leaves/reason recorded
by the Wi-Fi event loop; no client MAC addresses or packet payloads logged.

Three independent one-element overwrite queues retain the latest main/memory/
link records, with fair nonblocking CDC service. At most one preformatted line
is sent per USB poll when its FIFO has space; no waiting for logging. Bounded
maximum line lengths checked at 479/225/404 bytes, each fitting a 512-byte FIFO.
Recording keeps extra details separate from primary temperature/rate samples.

Diagnostic overhead is about 3644 B of idle RAM compared with the previous
64/16 build (two extra report queues and a larger diagnostic task stack), plus
50 Hz lightweight sampling and about 1 KB/s of serial text. This adds some CPU
work and is an investigation mode; unchanged electrical power is not claimed.

Build SHA-256 b78c8606018f186816f4938baacff502dfa7d3388a4ba9e9b681b1df2666ce47.
Flashed via COM15, COM14/Ethernet 3 restored with ICS. Fresh log label
first-run-u64-d16-20261024-033912. Initial 80 MHz / 64/16 / sched=1 telemetry,
all three streams, CSV routing and browser display verified. Idle free heap
136472 B, minimum 131940 B, largest internal block 90112 B; no initial allocation
failures, transmit errors or bridge drops. User test traffic is pending.

Reproduce first full-duplex run after reconnecting the phone, then repeat twice
without moving the board. Keep 80 MHz and cooling/server unchanged. Compare
first/last drop times, TX error categories and allocation failures, heap minimum
and sampled low, largest block, queue peaks, USB gaps and station events. A
driver no-memory error without global allocation failures can still reflect
driver-specific pool pressure. Sampling can miss short peaks; do not infer a
causal explanation from temperature or total free bytes alone.

## Speedtest.net diagnostic review and Wi-Fi RAM/core audit

Frozen CSVs: temperature-readings-speedtest-review.csv and
bridge-details-speedtest-review.csv. Approximate windows below follow the user's
sequence (speed, video, failed speed, speed, video), not explicit browser markers.
Times BST, 24 October 2026. All are 80 MHz / 64 upload / 16 download.

| Inferred test window | Upstream pool drops | Wi-Fi TX API rejections | Peak temp |
| --- | ---: | ---: | ---: |
| Speed 08:20:00–08:21:05 | 404 | 418 | 59.7 C |
| Video 08:21:05–08:22:39 | 0 | 302 | 60.7 C |
| Failed speed 08:22:40–08:23:24 | 427 | 198 | 58.7 C |
| Speed 08:23:25–08:24:45 | 528 | 97 | 57.7 C |
| Video 08:25:00–08:27:05 | 0 | 267 | 60.7 C |

Every captured Wi-Fi TX error is ESP_ERR_NO_MEM (0x101), unicast IPv4. Global
allocator failed-allocation hook count remains zero. TX-disallowed/post-error
counters remain zero, one station stays associated with no disconnect event,
RSSI in these windows ranges about -66 to -58 dBm. USB remains ready, no USB
submission or downstream pool drops. Worst USB loop interval since boot is
2228 us at an earlier time (uptime 5693344 ms), not a new peak during these tests.
These observations support driver TX resource/queue pressure rather than global
heap exhaustion. They do not identify which internal driver quota is full.

Upload losses recur in every speed test, not only the first. In the upload
bursts at 08:20:30 and 08:24:00, sampled free memory stays above about 122/127 KB
while the upstream pool fills. Thus the upload pool itself is not failing a heap
allocation: it is fixed and fills faster than USB drains it. Wi-Fi TX rejection
is in the opposite direction (PC -> phone), and could also affect ACK delivery
or test behavior; it is not itself an upstream-pool failure. The failed browser
test cannot be conclusively diagnosed from this firmware log alone.

### Measured RAM and explicit budget

Idle free heap before client/test traffic was 136472 B, later settling near
133044 B. The first recent speed test set a new global minimum of 65608 B at
08:20:13; the lowest 20 ms sampled free value over the recent tests was 79668 B.
The lowest once-per-second largest internal block was 53248 B. The allocator
minimum can combine per-heap low-water marks at different instants; it is a
conservative headroom statistic, not a time-aligned allocation trace. Heap
returns to its normal idle level afterward; no continuing leak is demonstrated.

Pinned sdkconfig: 10 static RX buffers, 32 dynamic RX, 32 dynamic TX, AMPDU RX/TX
BA windows 6, no PSRAM. Static RX storage approximately 16000 B is already
allocated at Wi-Fi initialization. Dynamic RX+TX full-size frame budget is
approximately (32+32)*1600 = 102400 B (100 KiB), before metadata/management,
driver/task allocations and per-station state. These limits are driver-global,
not multiplied per associated station. No lwIP per-socket TCP window budget is
needed for this bridge: it has no ESP netif/sockets; PC ICS owns IP/NAT/TCP ends.

For intended one-client operation, observed dynamic headroom consumption versus
quiet idle is about 67 KB using the conservative minimum. Keep approximately
128 KiB free at quiet idle after initialization as a provisional design budget:
100 KiB dynamic frame budget plus roughly 28 KiB contingency. That is a design
reserve, not a measured exact Wi-Fi requirement or a guarantee for two clients.
The one-client logs cannot establish two-client association/management/BA and
traffic high-water usage. A two-client simultaneous-load test is required before
claiming a validated two-client RAM minimum. Keep bridge pools at 64/16.
Do not double the global packet-pool budget simply because the client cap is 2.

Reference: pinned local esp_wifi/Kconfig and
https://docs.espressif.com/projects/esp-idf/en/v5.5.5/esp32s3/api-guides/wifi.html
(`Peak Wi-Fi Dynamic Buffer` and `Wi-Fi Buffer Configure`).

### Core placement and prepared comparisons

Current core 0 owns Wi-Fi driver/RX callbacks, priority-4 Wi-Fi transmit-copy
worker, and low-priority diagnostics; core 1 owns USB interrupts and priority-5
TinyUSB/bridge task. Both cores are already used. Idle-credit counts show idle
execution, not CPU utilization percentages. A second TinyUSB owner would break
the single-owner model; a CPU core cannot make the physical USB link faster.

Prepared controlled core-0/core-1 placements of only the Wi-Fi transmit-copy
worker, priority 4 unchanged, same 80 MHz and 64/16 pools. On core 1 it remains
below USB priority 5, potentially reducing competition with Wi-Fi RX on core 0.
It can also increase USB-core contention and cannot fix a full driver TX queue
by itself. No performance/power gain claimed without paired tests.

Next-build source enforces AP_MAX_CLIENTS=2 (previous running firmware allowed
4) and reports cap/core, plus net heap deltas around Wi-Fi init/start to measure
base driver cost on next boot. Archived two-client core trials include matching
control and moved-worker builds. Neither is flashed during this review: live
board stays on the existing diagnostic image with one connected client.

The more direct loss fix to investigate next is bounded recovery from transient
ESP_ERR_NO_MEM together with backpressure on USB receive when Wi-Fi cannot drain,
rather than discarding each rejected frame or only moving the overflow to the
16-frame downstream pool. Keep all TinyUSB interactions in the USB owner task;
any retry wait belongs in the independent Wi-Fi worker. This is a proposed next
change, not part of the prepared core-placement comparison.

## Prior-art follow-up

User-authorized subagent research found directly relevant official eth2ap retry
code in our exact IDF version, TinyUSB receive-retention semantics, and an open
issue matching the old can_xmit stall. The current immediate-drop/no-backpressure
path is less tolerant than these source patterns. See [PRIOR-ART.md](PRIOR-ART.md)
for exact links, limitations and implementation pitfalls. This strengthens the
case for bounded Wi-Fi retry plus USB OUT receive backpressure before attributing
current losses to CPU count or insufficient total RAM. No such flow-control
change has been implemented or flashed yet.
