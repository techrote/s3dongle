# Shared-core b/g, unlimited, 60 cm: mvmolpqz

Connection Lab 1.2.2, traffic-v2-short, 25-second stages. User reported a smoother experience. The firmware remained at 80 MHz, with Wi-Fi and USB on core 0, legacy b/g, 64 phone-to-PC / 16 return frames and no pacing limits. No firmware changes were made for this analysis. Raw export preserved as AP/private/captures/connection-lab-mvmolpqz-60cm.json. Passive log: firmware-diagnostics-lab-bg-unlimited-u64d16-core0-20261024-183608.log.

| Stage | Download Mbps | Upload in completed requests Mbps | Upload browser Mbps | Upload gaps >=2 s | Download gaps >=2 s |
| --- | ---: | ---: | ---: | ---: | ---: |
| Browse, 4 | 1.59 | 0 | 0 | 0 | 0 |
| Download, 1 | 5.36 | 0 | 0 | 0 | 0 |
| Upload, 1 | 0 | 4.80 | 5.06 | 0 | 0 |
| Both ways, 1 each | 4.91 | 0.32 | 0.64 | 6 | 0 |
| Download, 4 | 5.51 | 0 | 0 | 0 | 0 |
| Upload, 4 | 0 | 4.48 | 5.64 | 0 | 0 |
| Both ways, 4 each | 4.94 | 0.32 | 1.38 | 4 | 0 |
| Browse during upload | Not started: receiver check timed out | | | | |

All seven started stages ran for 25 seconds and had no request errors. Deadline cancellations are normal. The final stage failed its 1 KB upload-receiver availability check with a 12-second timeout, so the suite correctly reports seven complete stages and an incomplete result. No hidden-tab samples occur. This error cannot be localized to the external service versus the path from these files alone.

The healthy upload-only stages support the user's smoother impression: zero >=2-second progress gaps, 15-16 completed 1 MB uploads and roughly 5 Mbps browser-reported throughput. Mixed upload remains severely starved. One request each has 24.8 seconds of approximate full progress-gap time (maximum 6.3 seconds); four each has 19.8 seconds (maximum 7.6 seconds). These rounded event-gap durations describe browser progress, not proof of zero physical traffic. Completed-payload upload counts exclude unfinished requests, especially significant in short four-stream stages. No preceding separate-core run JSON was supplied, so a quantitative browser-pause improvement attributable solely to core placement is not established.

Both upload and download limit settings are zero and both pacing-wait deltas are zero. There is no configured rate limiter being hit. The browser's saved 1 Hz upload values reach 19.9004 Mbps, whereas actual bridge 1 Hz upload peaks at 5.484 Mbps. The faster 0.5-second rolling gauge values are not saved. Browser buffering/progress-event batching can yield brief needle spikes; these values are not direct measurements of USB or radio throughput. Firmware counters do not establish the exact instantaneous subsecond peak.

Across the whole suite including setup/gaps: peak die temperature 77.9 C, lowest 20 ms sampled free heap 79288 B, smallest sampled largest block 34816 B; zero allocator failures, USB session changes, station joins/leaves, downstream pool drops or USB drops. Upload pool drops total 914; actual Wi-Fi TX timeout discards total 8. Failed Wi-Fi API retry attempts are not discarded-frame counts. Highest sampled pending USB frame age is 2 ms. Both pacing-wait totals remain zero. These do not measure host, peer TCP or Wi-Fi-driver queue residence.

The existing approximately -1.5 second clock-offset assumption was rechecked for this export instead of reused. Cross-correlation of browser download rates with firmware download-counter rates peaks at a phone-to-PC shift of +2 seconds (correlation 0.96959), with lower correlations at adjacent offsets. Stage firmware attribution uses that approximate +2 second alignment; whole-suite results are robust, but exact per-stage drop counts near boundaries remain approximate. Failed setup checks and post-abort buffered traffic can contaminate gaps. A fixed earlier phone/PC offset should not be assumed for future reports.

The immediately preceding separate-core unlimited b/g session also peaked at 77.9 C, but starting temperature, duration and cooling are not controlled. No temperature or electrical power benefit from shared-core placement is established. Per-core utilization is not measured, so CPU saturation is not established either. The next planned comparison can retain this build at 80 MHz and repeat at 120 cm; subsequent 160/240 MHz comparisons need only BOOT presses.

Machine summary: lab-shared-core-mvmolpqz-analysis-20261024.json. Clock check: AP/private/check-shared-core-clock.py. No new packet capture was used; the analysis relies on saved browser and firmware data.

Post-analysis recording status: the log's last sample is 17:51:07 UTC, after the suite ended at approximately 17:41:06 PC UTC. The recorder error file ends with serial ClearCommError/device-not-recognized error. Port enumeration currently sees COM4 only, not lab COM17. The completed suite is covered, but no new recording should be claimed until the lab serial interface returns and the recorder is restarted. This evidence does not determine whether the device was unplugged, reset or disconnected for another reason.
