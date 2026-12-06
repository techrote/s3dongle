# Browser export and duplex capture correlation

Input: `connection-lab-mvm7l5zn.json`, preserved in the private captures directory. Version 1.1.0, Both ways, four parallel requests in each direction, 250 MB shared budget. Browser run: 09:41:08.544–09:44:08.565 UTC according to the phone, 180.021 seconds. It ended on the time limit, not a manual stop or budget limit. No sample reported a hidden tab.

## Browser results

- Download payload 107,759,878 bytes: 4.789 Mbps average.
- Browser-reported upload 33,079,424 bytes: 1.470 Mbps average.
- Upload payload in completed successful HTTP requests 26,000,000 bytes: 1.155 Mbps over the run. This is a conservative completion-based metric, not a count of every byte the receiver may have received.
- 28 upload progress gaps, approximately 123.2 seconds in total, median 4.05 seconds, maximum 15.583 seconds. The total uses rounded pause-event durations and includes the final gap closed at cancellation. This is browser progress inactivity, not a claim that the radio or USB bus stopped for that duration.
- Five download gaps, approximately 12.9 seconds total, median 2.6 seconds, maximum approximately 2.9 seconds. Recorded resumptions occur at 78.691, 99.482, 109.255, 119.203 and 141.645 seconds. The final approximately 38 seconds have no new >=2-second download progress pause in the export, despite a number of faster needle dips being possible.
- 53 complete 2 MB downloads; four partial downloads cancelled normally at the deadline. No download request timeout.
- 26 complete 1 MB uploads; four upload request timeouts; four uploads cancelled normally at the deadline. The preflight availability check is excluded from these counts.
- Completed upload duration median 13.493 seconds, maximum 36.038 seconds. Completed download duration median 13.635 seconds, maximum 17.144 seconds. Parallel request duration is not itself a full-connection outage.

| Approximate minute | Download Mbps | Upload, browser reported Mbps |
| --- | ---: | ---: |
| First | 4.15 | 2.69 |
| Second | 4.92 | 0.98 |
| Third | 5.30 | 0.74 |

Minute boundaries use the nearest saved sample and its actual elapsed interval. The workload increasingly favors download while upload loses its share; combined browser payload throughput declines from approximately 6.83 to 6.04 Mbps.

## Four errors and test behavior

All four errors are the page's absolute 45-second XHR request timeout. These cause the browser to abort a slow request and the worker to retry. They are not reports of an ESP crash. Three failed uploads had already reported the full 1,000,000-byte body sent, while the fourth reported 835,136 bytes. A browser reporting a body sent does not establish that the server received it or that its HTTP response returned. Receiver delay, queueing and lost/delayed responses are still possible. The chosen absolute timeout may add resets and retries under heavy contention; its contribution must be distinguished from the underlying initial stalls.

## Clock alignment and firmware

The phone's wall clock appears about 1–2 seconds ahead of PC capture timestamps, based on the preflight/new connection timing and first traffic. Treat individual event matches with that uncertainty, rather than assuming identical UTC clocks. No exact clock synchronization measurement was performed.

A PC window 09:41:06–09:44:08 UTC brackets the active workload approximately: 997 upload pool drops, four Wi-Fi TX timeout discards, peak 69.9 °C, minimum 20 ms sampled free heap 83,432 bytes, no allocator failure, USB session change or station disconnect. Queues reached 64/64 upload and 15/16 download. The previous 1,090 pool-drop total was a wider window ending 09:44:30 UTC and includes the post-run tail. The timestamp boundary explains the differing totals.

The host packet trace independently found approximately 3.46-second median data-to-returning-ACK timing on the dominant GitHub connection, with matched observations in the late part of the flow. This is consistent with real queueing/ACK delay while aggregate throughput continues. It does not pinpoint the queue or establish that every visual upload gap represents no physical transmission.

## Most useful next comparison

Repeat Both ways with one parallel request per direction, otherwise identical clock, buffers, duration and endpoint. This separates parallel-request pressure from the basic duplex path. A result would not by itself isolate host USB scheduling versus Wi-Fi or remote receiver behavior. Retain the same page timeout for a direct comparison; any timeout-policy change should be a separately labelled trial.

Raw-derived machine-readable summary: `lab-browser-duplex-correlated-20261024.json`. Firmware summary: `lab-duplex-active-firmware-20261024.json`. No firmware, page, or network settings were changed while analyzing the export.
