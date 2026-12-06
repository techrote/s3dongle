# Traffic suite mvmk8f9f: paced 3/3 Mbps baseline

All eight stages ran for the full 60 seconds. Phone UTC suite bounds 15:35:03.747-15:44:07.831 on 24 October 2026. Measured stage windows exclude setup, receiver checks, settling gaps and the post-test tail. Firmware uses 80 MHz, 64 upload / 16 download buffers, separate 3 Mbps ceilings. No firmware or network configuration was changed for this analysis.

| Stage | Download Mbps | Upload confirmed Mbps | Upload browser Mbps | Upload pauses >=2s | Upload gap total s | Upload pool drops | Wi-Fi TX discards | Peak C |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 1. Browsing | 1.25 | 0.00 | 0.00 | 0 | 0.0 | 0 | 6 | 56.9 |
| 2. Download · 1 request | 2.78 | 0.00 | 0.00 | 0 | 0.0 | 0 | 3 | 59.9 |
| 3. Upload · 1 request | 0.00 | 2.67 | 2.75 | 1 | 2.8 | 284 | 0 | 58.9 |
| 4. Both ways · 1 each | 2.71 | 0.40 | 0.48 | 9 | 58.5 | 66 | 1 | 60.9 |
| 5. Download · 4 requests | 2.84 | 0.00 | 0.00 | 0 | 0.0 | 0 | 0 | 60.9 |
| 6. Upload · 4 requests | 0.00 | 2.40 | 2.93 | 4 | 11.1 | 585 | 0 | 60.9 |
| 7. Both ways · 4 each | 2.84 | 0.13 | 0.30 | 4 | 59.8 | 265 | 0 | 60.9 |
| 8. Browsing during upload | 1.24 | 1.87 | 1.95 | 14 | 39.1 | 274 | 0 | 60.9 |

Upload confirmed counts payload only in successful HTTP requests, divided by the stage duration. Browser progress includes unfinished requests and can run ahead of receipt. Deadline cancellations are expected and excluded from request-error totals. All stages have zero hidden-tab samples and zero measured download pauses >=2 seconds. Five actual request errors occur in stage 7: three 45-second timeouts and two network-or-CORS errors; its longest upload gap is 40.5 seconds. Other stages have no request errors.

## Interpretation

Upload-only is close to the configured ceiling: 2.75 Mbps browser progress / 2.67 Mbps completed payload with one request. It collapses to 0.48 / 0.40 Mbps with simultaneous download; four each is worse, 0.30 / 0.13 Mbps. Browsing, with intentional idle breaks, permits 1.95 / 1.87 Mbps upload. This is a directional contention problem under sustained download, not evidence that upload is intrinsically limited to these very low rates.

The 1 Hz upload queue samples are especially useful. Upload-only averages 48.73 frames (one request) or 54.28 (four) and is empty in only 5/60 or 3/60 samples. Under duplex it averages only 5.22 or 2.55 frames and is empty in 49/60 or 51/60 samples. The slow mixed uploads therefore are not explained by an upload queue continuously full and waiting for USB. Sparse sampling cannot exclude brief bursts, which do occur. Upstream TCP/browser waiting, delayed server acknowledgements competing with bulk download, and shared bridge/USB/Wi-Fi scheduling remain candidates. FIFO downstream pacing treats acknowledgement and bulk frames alike; prioritization/fairness is a plausible next investigation, not a proven fix. The packet capture is extremely incomplete through most stages (only 2 packets in stage 4), so it cannot prove an ACK-delay cause or provide loss percentages.

Startup bursts remain distinct from persistent duplex starvation. Of 284 upload-only pool drops with one request, 268 occur in the first approximately 7 seconds; of 585 with four, 463 occur in the first approximately 7 seconds. The mixed tests have fewer drops (66 and 265) yet much worse useful upload. Increasing upload buffers cannot alone explain or solve the long low-throughput periods.

Whole measured suite peak is 60.9 C, lowest 20 ms sampled free heap 78900 bytes, smallest sampled largest block 47104 bytes. There are no allocator failures, USB session changes, joins or station leaves. CPU remains 80 MHz. RSSI is approximately -59 to -53 dBm. Upload-only temperature falls 58.9 to 56.9 C and 60.9 to 57.9 C; sustained download/mixed traffic generally runs warmer. This is not a direct electrical power measurement. No thermal crash or global memory exhaustion is indicated.

Whole-suite counters including settling intervals: 1482 upload pool drops, 11 Wi-Fi TX timeout discards, zero other downstream pool / USB drops. Per-stage upload drops sum to 1474; the remaining 8 occur between measured stages. Do not equate failed Wi-Fi API retry attempts with discarded frames. All 77331 retained USB receive events were eventually resumed, with zero cancellations. Maximum sampled USB pending age is 4 ms, which does not measure host or peer TCP queue delay.

Clock alignment follows the previously observed approximately 1-2 second phone-to-PC offset: firmware windows are shifted -1.5 seconds. Moving them from -3 to 0 seconds leaves stage drop counts unchanged except the four-request upload (584-586). These are approximate stage attribution counts, not subsecond packet matching.

Machine details: lab-traffic-suite-mvmk8f9f-analysis.json, lab-traffic-suite-mvmk8f9f-scheduling.json and lab-traffic-suite-mvmk8f9f-packet-timing.json. Raw user JSON and the completed lab-traffic-20261024-163445 capture are preserved under AP/private/captures. The passive diagnostic log remains firmware-diagnostics-lab-paced3m-20261024-133340.log.
