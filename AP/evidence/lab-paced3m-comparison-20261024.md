# 3 Mbps per-direction pacing run, 24 October 2026

The matched one-request-per-direction trial did not improve upload stability. Both browser reports use Connection Lab 1.1.0, Both ways, 180 seconds, foreground Firefox, 80 MHz, 64 upload / 16 download frames. The earlier firmware was unlimited; this trial paces both directions at 3 Mbps of bridged Ethernet frame bytes.

| Metric | Earlier unlimited | 3 / 3 Mbps trial |
| --- | ---: | ---: |
| Download application average | 4.770 Mbps | 2.711 Mbps |
| Upload browser average | 1.272 Mbps | 0.800 Mbps |
| Upload in successful HTTP requests / run duration | 1.244 Mbps | 0.755 Mbps |
| Upload progress gaps >= 2 seconds | 35 | 36 |
| Approximate full upload-gap duration | 120.2 s | 157.7 s |
| Longest upload gap | 4.810 s | 10.953 s |
| Download progress gaps >= 2 seconds | 0 | 3 |
| Actual request errors / timeouts | 0 | 0 |
| Upload pool drops | 105 | 500 |
| Wi-Fi TX discarded frames | 4 | 2 |
| Peak temperature | 70.9 C | 53.9 C |
| Lowest 20 ms sampled free heap | 80088 B | 103744 B |
| Allocator failures | 0 | 0 |
| USB session changes / station disconnects | 0 / 0 | 0 / 0 |

The lower download rate is expected from its 3 Mbps ceiling. Upload completed-payload throughput fell about 39%, rather than approaching 3 Mbps; upload gap time grew to about 88% of the test. Browser upload progress is buffered and those gaps do not prove physical silence. The user's observation of fewer visible download freezes can coexist with three measured >=2-second gaps: the earlier one-request run had none at that threshold, which does not count shorter needle dips. No claim of an objective download-stall improvement follows from these exports.

This trial is cooler, but initial temperature and cooling conditions were not controlled, so the approximately 17 C lower peak cannot by itself establish reduced power consumption. Memory headroom improved and there were no allocator failures, disconnects or USB session changes, weakening an overheating/reset/global-out-of-memory explanation for this run. The upload queue still reached 64/64 and downstream 15/16; pacing did not remove burst overflow. A fixed FIFO egress limiter can add waiting and delays acknowledgements along with bulk traffic; this is a plausible concern, not a localized root cause.

The dominant GitHub TCP flow's host data-to-returning-ACK-or-SACK observations had median 1345 ms, p95 3122 ms and maximum 4734 ms across 44443 observations. The earlier capture's 803 ms median is late-flow biased and is not a directly matched full-run sample. The new 30-second bins still show roughly 1.3-1.6 second medians through most of the loaded run. Timing includes both downstream data and upstream acknowledgement delays and cannot locate the queue. Captured repeated segments or SACK observations are not converted into packet-loss percentages.

Sources: privately preserved connection-lab-mvmdx5gd.json (phone UTC 12:38:25.408-12:41:25.425), lab-traffic-20261024-133422.pcapng; firmware window PC UTC 12:38:23-12:41:25 allows the previously observed small phone/PC clock offset. Machine summaries: lab-paced3m-browser-20261024.json and lab-paced3m-active-firmware-20261024.json. Previous comparison: lab-one-vs-four-comparison-20261024.md. The pacing firmware remains installed for a first labelled traffic-suite baseline; no further firmware changes are included with the webpage update.
