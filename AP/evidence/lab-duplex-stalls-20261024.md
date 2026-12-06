# Both ways: per-direction stalls

User cued the Both ways run in advance. PC capture began at 09:40:51.046 UTC / 10:40:51 BST, before bulk traffic. The user reports repeated 1.5–2.5 second upload freezes throughout and frequent late download freezes. During a freeze, the displayed speed reaches zero while the waiting/PAUSED timer keeps updating; the other direction usually continues. This excludes a complete page/main-thread hang, but progress-event batching can still influence the display.

## Firmware window

09:40:51–09:44:30 UTC, including the idle/countdown lead-in and test traffic:

- Uplink bridge counter: +38,009,844 bytes; downlink +120,880,820 bytes. These are bridge counters, not browser goodput.
- Upload pool drops: 1,090, occurring both near startup and in later bursts.
- Wi-Fi TX timeout discards: 4; failed API attempts: 526; recovered frames: 53.
- Peak temperature: 69.9 °C; CPU remained 80 MHz.
- Minimum 20 ms sampled free heap: 83,432 bytes; no global allocation failure.
- Upload queue reached 64/64; download reached 15/16.
- Maximum one-second sampled USB pending age: 3 ms; no USB session reset, station join or leave.

During 09:43:22–09:43:46 UTC, downlink counter increments remained approximately 4.7–5.9 Mbps each second, while uplink varied. Thus continuing aggregate throughput does not establish that individual TCP/application requests had low delay. The earlier suggestion that the display might exaggerate pauses was a hypothesis, not a diagnosis.

## Packet timing

Capture `lab-traffic-20261024-104049` was closed at approximately 09:44:37 UTC to inspect immediately. A continuation began at 09:44:40.385 UTC, label `lab-traffic-20261024-104438`, for another 180 seconds. This split affects only PC recording; the ESP and serial recorder were not restarted. The intervening few seconds are a packet-capture gap.

Observed GitHub HTTPS flow (phone port 55821) had 7,027 matched downstream data → returning phone ACK/SACK observations. Median 3,462.85 ms, p95 3,517.71 ms, maximum 3,697.17 ms. These matched observations all fall in the late part of the flow: 150–180 seconds and 180–210 seconds after its first captured packet. The partial capture provides insufficient matched early observations to determine the onset of this delay.

This corroborates real TCP round-trip/ACK delay during the late-download period, rather than treating every warning as merely a gauge artefact. It does **not** isolate host/RNDIS queueing, forward Wi-Fi delivery, return ACK queueing, or phone TCP handling. It also does not establish that every 1.5–2.5 second upload progress gap was a physical traffic outage. Several upload flows have resets around their closure, which may be application stop/timeout behavior; resets alone are not assigned as the cause.

Steady byte counters can coexist with multiple seconds of queueing. The visible firmware queues and sampled USB-owner loop do not demonstrate a multi-second firmware lockup. A browser result export is needed to align exact progress gaps, request outcomes, and stream settings.

Analyzer now includes 30-second matched-delay bins and uses nearest-rank p95, fixing the previous small-sample percentile indexing. The sum of timing-bin samples is checked against the aggregate matched count. Full packet data and flow summaries remain in the private captures folder.

No firmware, buffering, clock, Wi-Fi, USB, network sharing or public-page changes were made during this run.
