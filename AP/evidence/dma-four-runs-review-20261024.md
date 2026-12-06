# DMA run comparison

Inputs preserved in AP/private/captures; machine results in
dma-four-runs-analysis-20261024.json. Run mvmrhcdm is 60 cm; mvmrol7z,
mvms9mdx and mvmsn3o4 are actually 180 cm despite their filenames/JSON labels.
User subsequently explained deliberate RF attenuation with the board in an
insulated bag inside a can behind a radiator and the phone in a box of screws.
Final two must not be treated as controlled distance-only comparisons.

All four completed eight stages, no request errors and no hidden-tab samples.
Rates below are application Mbps, upload counted only for HTTP-successful
complete requests. Stage-end cancellations can contain additional partial
upload traffic, so these upload values are conservative and quantized in
roughly 0.32 Mbps increments for 1 MB requests over 25 seconds.

| Stage | 60 cm | 180 cm initial | 180 cm final-1 | 180 cm final-2 |
|---|---:|---:|---:|---:|
| Download one | 5.49 | 5.43 | 5.90 | 4.46 |
| Upload one | 4.16 | 4.48 | 4.79 | 3.20 |
| Duplex one, down / up | 4.90 / 0.96 | 4.84 / 1.28 | 5.09 / 1.28 | 2.04 / 1.92 |
| Download four | 5.83 | 5.71 | 6.39 | 4.43 |
| Upload four | 4.48 | 4.16 | 4.48 | 2.88 |
| Duplex four, down / up | 4.69 / 0.96 | 4.95 / 0.64 | 5.86 / 0.32 | 2.32 / 0.96 |
| Browsing plus upload, down / up | 1.25 / 3.52 | 1.59 / 3.20 | 1.59 / 3.20 | 0.99 / 2.88 |

Final-1 upload pauses: 9 events, 38.0 seconds; no download pauses >=2 seconds.
Final-2 upload pauses: 11 events, 33.5 seconds; four download pauses, 13.4 seconds.
One-stream duplex upload pauses improve 4 / 15.2 s / max 5.5 s to
2 / 5.1 s / max 3.1 s. Four-stream duplex upload remains severely interrupted:
5 / 22.8 s / max 7.2 s to 5 / 18.0 s / max 6.1 s. Final-2 four-stream
duplex also has three download gaps totalling 8.4 seconds.

First two firmware windows are complete, aligned at phone timestamps +2 s by
download cross-correlation (0.9403 and 0.8637). Both stayed at 80 MHz.
60 cm: 831 upload-pool drops, 6 actual Wi-Fi TX deadline drops, 4404 failed
Wi-Fi send attempts; 1168 frames recovered. 180 cm initial: 533 upload-pool
drops, 9 actual Wi-Fi TX drops, 3545 failed attempts; 775 frames recovered.
Neither has USB/downstream pool drops, heap allocation failures, USB session
changes or station disconnects. Sampled free-heap minimum 73608 B in both,
largest-free-block minimum 31744 B. Upload queue reaches 63 ready frames
(one further frame can be pending); USB pending age max 3 ms. Retained RX
backpressure resumes all 608 / 484 held frames.

Recorder stopped 19:14:21 UTC / 20:14:21 BST on ClearCommError, before final
two runs. After recovery, uptime implies restart about 19:16:38 UTC.
No per-stage firmware counters can be reconstructed across this gap.
Recovered current-boot counters: 2718 upload-pool drops, 25 actual Wi-Fi TX
deadline discards, 44843 Wi-Fi NO_MEM attempts, 12839 recovered frames,
7123 held RX frames all resumed, no allocation failures, lifetime heap
minimum 58408 B. These cover both final runs and intervening traffic; they
cannot be assigned individually. CPU now 80 MHz, boot-clock-button count 0.
No temperature readings exist by user request; no evidence identifies the
restart as thermal, electrical or manual.

Interpretation: attenuation trades away substantial downlink and aggregate
capacity while improving upload's share in duplex. It does not establish
gentler burst arrival or solve the four-stream stalls. Raising/decreasing AP
TX power controls AP output rather than client output; RSSI measured at the
AP describes the opposite direction, so RSSI alone cannot enforce 5 Mbps.

PC recorder now reconnects only to the same USB serial after a reset/changed
COM port and avoids replaying old clock commands. Actual recorder tested
with simulated disconnect, COM17->COM18 reassignment and a decoy board, then
restarted and verified on the live lab stream. Existing gap remains explicit.
