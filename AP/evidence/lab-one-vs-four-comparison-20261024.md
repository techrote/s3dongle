# One versus four requests per direction

Both runs are Connection Lab v1.1.0, Both ways, 180 seconds, 250 MB shared budget, Firefox Android. The ESP remains 80 MHz with 64 upload/16 download frames, same USB stack and identity. Neither export contains a hidden-tab sample. Both ended on the time limit.

Sources: `connection-lab-mvm7l5zn.json` (four requests) and `connection-lab-mvm8j71o.json` (one request), preserved privately. Phone timestamps: four 09:41:08.544–09:44:08.565 UTC; one 10:07:36.275–10:10:36.297 UTC. Phone-to-PC wall-clock offset is approximately 1–2 seconds; firmware comparison windows include small margins.

| Metric | Four per direction | One per direction |
| --- | ---: | ---: |
| Download payload average | 4.789 Mbps | 4.770 Mbps |
| Upload browser-reported average | 1.470 Mbps | 1.272 Mbps |
| Upload payload in successful requests / run duration | 1.155 Mbps | 1.244 Mbps |
| Combined download + successful-upload payload average | 5.944 Mbps | 6.014 Mbps |
| Upload progress pauses >=2 s | 28 | 35 |
| Approximate full upload-gap duration | 123.2 s | 120.2 s |
| Median upload gap | 4.05 s | 3.6 s |
| Longest upload gap | 15.583 s | 4.810 s |
| Download progress pauses >=2 s | 5 | 0 |
| Download gap total | 12.9 s | 0 s |
| Absolute 45-second upload request timeouts | 4 | 0 |
| Completed 1 MB uploads | 26 | 28 |
| Completed 2 MB downloads | 53 | 53 |
| Upload pool drops in approximate active firmware window | 997 | 105 |
| Wi-Fi TX timeout discards | 4 | 4 |
| Peak temperature | 69.9 °C | 70.9 °C |
| Lowest 20 ms sampled free heap | 83,432 B | 80,088 B |
| Lowest sampled largest free block | 61,440 B | 38,912 B |
| Global allocator failures | 0 | 0 |
| Maximum upload/download queue samples | 64/64, 15/16 | 64/64, 15/16 |
| USB resets / station disconnects | 0 / 0 | 0 / 0 |

Upload pool drops decreased 89.5%. The upload pause count did not improve; their combined duration is about two-thirds of each run, although the one-request gaps are shorter and lack the extreme long tail. These are browser progress-event gaps, not proof of no physical bytes during all those seconds. With one request the callback schedule can be more discontinuous between body sends/HTTP completions. No >=2-second download pause does not exclude shorter needle dips. The 45-second request timeouts and deadline cancellations are distinct; cancellation at the deadline is expected, not a failed test.

Completion-based upload payload is deliberately conservative: it excludes bytes in failed or unfinished uploads, even if some reached the receiver. The browser-reported upload metric overstates the comparison in the four-request case because more data belonged to unsuccessful/incomplete requests. Useful combined completion-based throughput changed only approximately +1.2%, not a meaningful headline bandwidth gain from this single pair of runs.

## Packet timing

Four-request capture `lab-traffic-20261024-104049`: dominant GitHub flow phone port 55821, 7,027 matched late downstream data-to-returning-ACK observations, median 3,462.85 ms, p95 3,517.71 ms, maximum 3,697.17 ms.

One-request capture `lab-traffic-20261024-110717`: dominant GitHub flow phone port 55837, 8,201 matched observations, median 802.70 ms, p95 939.05 ms, maximum 1,056.78 ms. Most matched observations are in the final approximately 30 seconds of the active flow; one later idle observation was 45 ms. Thus compare these as observed late-flow timing, not unbiased whole-run Wi-Fi RTT estimates. The median reduction is approximately 77%.

Both host captures are incomplete relative to bridge byte counters, so captured-byte sums and repeated-header counts are not used to estimate wire goodput or packet loss. Data-to-returning-ACK includes both forward data and return acknowledgement delays; it does not localize the host, USB, Wi-Fi, or phone queue.

## Task Manager screenshot

The displayed adapter is Ethernet 4 / Remote NDIS based Internet Sharing Device #3. At this PC adapter, Send corresponds to PC-to-phone download and Receive corresponds to phone-to-PC upload. The repeated receive bursts and send dips corroborate uneven directional traffic at the PC adapter, independent of the webpage gauge. The right-edge fall to zero and displayed current 0 Kbps correspond to the transfer being over at screenshot time. The top-right 11 Mbps is the chart's scale, not a measured average or negotiated USB link speed. The screenshot alone cannot give exact pause counts, application delivery timing, or establish the cause of the waveform.

## Interpretation

Reducing concurrency substantially improves loss, late ACK timing, request completion, and the longest gaps. It does not fix repeated upload progress stalls or the strong download/upload imbalance. Continued queue saturation with much lower drop count weakens the idea that packet-pool capacity alone explains those stalls. USB/RNDIS direction scheduling and backpressure are useful next targets, while Wi-Fi and receiver effects remain possible; the results do not establish a specific faulty component. The 1 °C peak difference is insufficient to infer a power-consumption change from this single pair of tests.

Machine summaries: `lab-one-vs-four-browser-20261024.json`, `lab-duplex-active-firmware-20261024.json`, `lab-duplex-one-active-firmware-20261024.json`. Captures and submitted exports remain in `AP/private/captures`. No firmware, public webpage, Windows sharing, or network configuration changes were made for this comparison.
