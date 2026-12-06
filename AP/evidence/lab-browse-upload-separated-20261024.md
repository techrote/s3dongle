# Browse then Upload: corrected attribution

User confirmed Browse was followed by an Upload run, stopped after learning the PC capture was five minutes long. The five-minute packet recording does not govern browser-test duration. Continuous serial diagnostics remained active throughout. User did not consider the v1 display adequate to identify visible stutters; absence of reported freezes is therefore not evidence of smooth application delivery.

Capture: `lab-traffic-20261024-102215`, 09:24:05–09:29:06 UTC (10:24:05–10:29:06 BST).

The traffic changes unmistakably to bulk upload at approximately 09:27:48 UTC. Boundary chosen for the review is 09:27:46 UTC, before that increase. The Browse-side window includes the subsequent idle gap; these padded windows must not be used as exact application goodput durations.

| Metric | Browse-side window | Following upload window |
| --- | ---: | ---: |
| Bridge downlink bytes | 36,245,564 | 551,735 |
| Bridge uplink bytes | 936,949 | 17,136,866 |
| Upload pool drops | 0 | 374 |
| Wi-Fi TX timeout discards | 40 | 2 |
| Failed Wi-Fi API attempts | 3,145 | 275 |
| Frames recovered by retry | 60 | 8 |
| Peak temperature | 63.9 °C | 62.9 °C |
| Lowest 20 ms sampled free heap | 78,640 B | 118,896 B |
| Largest sampled upload queue | 14/64 | 64/64 |
| Largest sampled download queue | 15/16 | 15/16 |
| Allocator failures | 0 | 0 |
| USB session changes | 0 | 0 |
| Station disconnects | 0 | 0 |

Of the 374 upload pool drops, 210 occurred in the 09:27:49 sample and 72 in 09:27:50: 282 total, 75.4%, clustered at the start. The remaining 92 occurred during the following upload. Steady bridge uplink increments were about 0.68 MB/s (about 5.4 Mbps); these are bridge counters rather than application measurements.

Correction to the first progress message after the user's clarification: the earlier 40 Wi-Fi transmit discards were in Browse, rather than a mixture of Browse and Upload. The full capture total is 42 Wi-Fi transmit discards and 374 upload pool drops. No memory exhaustion, USB reset, or station disconnect was observed. The exact reason for the driver TX acceptance pressure remains unresolved; global allocator failure and `ESP_ERR_NO_MEM` from the Wi-Fi driver are distinct.

Separate raw-derived summaries are `lab-browse-only-review-20261024.json` and `lab-following-upload-review-20261024.json`. The complete capture was converted to PCAPNG and summarized in the private captures folder. No firmware was changed.

The dominant Browse TCP flow had 40 repeated sequence/length observations. Its observed PC-to-phone ACK-or-SACK delay was 38.27 ms median, 186.94 ms p95, 266.89 ms maximum (24,781 matched observations). These values are consistent with subsecond delivery/recovery on the observed packets, rather than the multi-second delays in earlier Speedtest flows. They do not establish that every application request avoided a longer pause, because this is a partial host capture and not a browser timeline.

## UI revision validation

Connection Lab v1.1 adds 10 Hz gauges over a half-second window, a visible gap timer and red PAUSED state at two seconds, labels for deliberate Browse breaks and upload response waits, automatic scroll to the gauges, and a nearby Stop test button. One-second history/export samples and the network workload are preserved.

Actual browser QA used a temporary loopback server that deliberately delayed payload chunks by 3.5 seconds. The gauge reached zero, the red PAUSED state appeared, the pause/resume log matched those deliberate gaps, and Stop test cancelled the pending transfer. `connection-lab-controlled-pause.png` shows this **controlled QA condition**, not an observed ESP fault. The real controller's simulated-clock tests also verify zero-after-gap behavior and that the 10 Hz display does not multiply 1 Hz saved samples. All controller checks passed.

UI revision committed and pushed to the Pages repository as `4d7003c1f95479bc68eaf1c075e8e805a23cd6ca`.
