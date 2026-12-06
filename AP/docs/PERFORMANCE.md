# Performance investigation plan

## Proven baseline

On 24 October 2026, the user reported repeated speedtest.net runs, a 100 MB
upload and a 200 MB download at uk.testmy.net, all around 5.5 Mbit/s each way on
the barebones replacement-board firmware. No outage was reported during those
tests. This is user-reported Internet application throughput, not an isolated
Wi-Fi or USB measurement. Keep this firmware image for rollback:
`backups/ap-barebones-stable-3fee3084.bin` (ignored).

The S3 is a layer-2 forwarding device. Windows does NAT, DHCP and DNS. The S3
does not terminate the tested TCP connections, generate test files, run a speed
test, or implement the browser benchmark. ESP lwIP TCP-window tuning therefore
does not tune these end-to-end TCP sessions.

## Hard limits and interpretation

The ESP32-S3 native USB link is Full Speed, 12 Mbit/s signalling. USB transactions,
RNDIS messages, Ethernet/IP/TCP headers, acknowledgement traffic and scheduling
reduce usable throughput. A gigabit upstream cannot remove this limit. There is
potential headroom above 5.5 Mbit/s, but a specific achievable rate is not proven.
Neither a different cable nor an external Full Speed PHY makes this S3 link
480 Mbit/s. Higher bandwidth requirements may require different hardware.

Sources: [Espressif USB stack](https://docs.espressif.com/projects/esp-usb/en/latest/esp32s3/usb_device.html),
[S3 technical reference](https://documentation.espressif.com/esp32-s3_technical_reference_manual_en.pdf).

## Test method

Use phone Internet tests and known-size Internet transfers as the workload.
Keep the S3 in forwarding mode. Use the passive PC-loopback monitor for logging;
the old browser benchmark server stays stopped. Keep the phone, USB port/cable,
AP channel, fan position, CPU clock and test sizes fixed between runs. Warm up,
then collect at least three upload/download results and record failures too.

First compare barebones versus the passive-metrics build. If logging changes
stability or throughput, disable telemetry before any other optimisation.
Record temperature trends, free heap, queue depths, dropped frames, Wi-Fi errors
and USB pending-send age. The die sensor is approximate; its measurement range
is not an operating-temperature rating. Do not infer overheating from touch or
from one temperature value.

## Candidate experiments, one at a time

| Priority | Experiment | Evidence and expected benefit | Limits / rollback |
| --- | --- | --- | --- |
| 1 | Replace idle polling with a safe event-driven USB/forwarding wakeup | The current USB task polls for a scheduling slice even at idle. Eliminating idle spinning could lower heat and power, while keeping prompt servicing under load. Profile CPU time and forwarding latency before choosing task priorities or a new yield policy. | Do not block Wi-Fi callbacks or lose USB completion events. Keep the stable polling build as rollback. No CPU utilisation percentage has yet been measured. |
| 2 | Tune USB service scheduling under sustained traffic | Use queue occupancy, drops and waiting time to distinguish an under-serviced USB path from Wi-Fi congestion. Compare throughput across controlled service/yield budgets. | More busy-loop time may raise heat without improving bandwidth. Both cores are already enabled: Wi-Fi/worker on core 0, USB/init interrupts on core 1. |
| 3 | Tune fixed bridge pools and Wi-Fi buffer counts only when counters justify it | Queue/pool exhaustion and Wi-Fi TX errors indicate whether burst buffering is useful. Espressif documents the throughput/RAM trade-off. | Increasing buffers will not fix a permanently outstanding USB transfer and cannot remove the USB speed limit. Preserve internal RAM headroom. |
| 4 | Compare 160 MHz and 240 MHz CPU clocks | If USB is the limit and measured CPU headroom permits, a lower clock may reduce heat with little goodput loss. | This is a thermal/power experiment, not a promised throughput improvement. Change only the clock and keep cooling fixed. |
| 5 | Compare clean 2.4 GHz channels and link conditions | Interference, RSSI and retries can reduce throughput. Keep phone position fixed and compare channels 1/6/11 separately. | Do not add active scans to the forwarding workload. A wider Wi-Fi channel may add interference while USB remains the bottleneck. |
| 6 | Separate CDC-NCM aggregation variant for Windows 11 | NCM can aggregate Ethernet frames into USB transfers and reduce per-frame servicing overhead. Microsoft ships an NCM host driver with Windows 11. | A separate USB identity/driver/ICS setup and full stability validation are required. Keep the working RNDIS firmware; Full Speed remains 12 Mbit/s. No NCM change is in the metrics build. |

References:
- [ESP-IDF 5.5.5 Wi-Fi driver and buffer guidance](https://docs.espressif.com/projects/esp-idf/en/v5.5.5/esp32s3/api-guides/wifi.html)
- [Espressif S3 iperf configuration, for parameter reference only](https://github.com/espressif/esp-idf/blob/master/examples/wifi/iperf/sdkconfig.defaults.esp32s3)
- [Microsoft Windows NCM implementation](https://github.com/microsoft/NCM-Driver-for-Windows/blob/release_21H2/README.md)
- [TinyUSB network driver and NCM configuration](https://docs.tinyusb.org/en/latest/reference/class/network.html)

No speculative protocol, buffer, clock, channel or scheduling changes are part
of the first passive-metrics build. Establish its regression result first.
