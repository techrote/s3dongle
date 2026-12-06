# Hosted connection workload

- Live page: https://techrote.github.io/connection-lab/
- Repository: https://github.com/techrote/techrote.github.io/tree/main/connection-lab
- Published commit: `3d09491247bf1f2916dac952ab3bb5840c910ccb`.
- Both existing Pages deployment workflows completed successfully.
- Public page and binary fixture returned HTTP 200. Fixture length 2,000,000 bytes; incompressible (zlib length 2,000,621).
- Real browser on the PC: published combined mode transferred 100 MB in 4.2 seconds, including 54 MB acknowledged uploads, with no request errors or progress pauses. This validates the page's operation on the PC's Ethernet connection; it is not an S3 performance result.
- Real browser: gallery loads, manual freeze marker, stop, shared data budget, endpoint availability check, and summary display verified. Firefox on the phone remains to be checked by the user.
- Controller tests exercise actual production JavaScript with a simulated transport/clock: shared budgets, fresh URLs, confirmed uploads, partial progress/cancel, pause/resume detection, exclusion of planned reading breaks, deadline cancellation, external receiver failure, countdown cancellation, bounded retries. All passed.
- Downloads are same-origin GitHub assets. Upload requires the public Cloudflare receiver; GitHub Pages cannot execute a receiver.
- No ESP firmware, clock, queue, USB, sharing, or network configuration changes made for this page.

## Preserved TestMy evidence

The 200 MB download and subsequent 100 MB upload packet captures completed before publication. The serial recorder remains active on COM17 and monitor on port 8767. Summary: `lab-testmy-review-20261024.json`. Exact application start markers were not available, so these are padded windows, not precise app goodput estimates.

Download window 08:54:40–09:00:00 UTC: 212,173,805 downlink bridge bytes, no upload pool drops, 10 actual Wi-Fi TX timeout discards, peak 56.9 °C, minimum sampled heap 100,324 bytes. Capture of the dominant TLS flow showed PC-to-phone ACK-or-SACK delays roughly 59–64 ms median and 76–87 ms p95 across the two capture portions; this is delivery/ACK timing, not pure Wi-Fi RTT. No TCP reset observed on that flow.

Upload window 09:02:30–09:06:00 UTC: 110,528,570 uplink bridge bytes, 216 upload pool drops, no Wi-Fi TX timeout discards, peak 51.9 °C, minimum sampled heap 126,368 bytes. Main flow in the captured tail had no reset. Capture byte totals are incomplete relative to bridge counters, so no packet-loss percentage is inferred from them.

This separates the sustained-transfer symptoms from earlier multi-server Speedtest download freezes. Earlier Speedtest flows had multi-second observed delivery/ACK delays. The queue location and ultimate cause are still unresolved; these traces do not prove a host, Wi-Fi, or remote-server fault.
