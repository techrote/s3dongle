# ESP32-S3 USB Ethernet / SoftAP prior art

Research date: 24 October 2026. Primary-source search delegated by explicit user
request. No third parties contacted. Conclusions distinguish our currently
stable bridge's burst loss from its earlier USB transmit stall.

## Relevant projects

- [Espressif usb_dongle](https://github.com/espressif/esp-iot-solution/tree/master/examples/usb/device/usb_dongle):
  native USB network classes plus CDC on S2/S3 and raw Wi-Fi forwarding. Our
  vendored component already descends from this family. Current forwarding uses
  Wi-Fi STA, so its AP-related console commands do not make it a drop-in copy
  of Windows ICS -> USB -> SoftAP.
- [esp-iot-bridge](https://github.com/espressif/esp-iot-bridge): supports USB and
  SoftAP gateway configurations, but its current USB bridge attaches to lwIP/NAPT.
  This differs from our raw Ethernet forwarding and PC-owned NAT/DHCP. Its
  [guide](https://github.com/espressif/esp-iot-bridge/blob/master/components/iot_bridge/User_Guide.md)
  warns about RNDIS availability in esp_tinyusb-based configurations; do not
  assume upgrading the wrapper preserves the working Windows USB transport.
- [IDF v5.5.5 eth2ap](https://github.com/espressif/esp-idf/blob/v5.5.5/examples/network/eth2ap/main/ethernet_example_main.c):
  the closest pinned source-level pattern for raw wired -> SoftAP forwarding.
  Verified against our local installed IDF copy. It queues and retries Wi-Fi
  transmissions rather than immediately freeing each rejected frame.

## Previous USB stall

[esp-iot-bridge issue 84](https://github.com/espressif/esp-iot-bridge/issues/84)
reports S3 USB RNDIS TX toward the PC stopping while CDC, application and SoftAP
remain alive, with stable RAM usage. Reporter used IDF 5.0–5.2 and observed
can_xmit staying false. They tried resetting it and reported a few hours without
recurrence, but the issue remains open without a confirmed merged fix. This is
strong symptom-level precedent, not proof of our old stall's cause. Forcibly
clearing an in-flight transfer flag risks corrupting transfer ownership and is
not recommended. The present diagnostic logs show no equivalent stuck endpoint.

## Current burst loss: strongest implementation direction

Our current Wi-Fi TX worker discards every frame rejected with ESP_ERR_NO_MEM.
The official eth2ap retry pattern provides a basis for retaining a frame and
yielding before another attempt. Use an actual elapsed deadline and retry only
appropriate recoverable errors. Do not copy its timing arithmetic: the open
[issue 18995](https://github.com/espressif/esp-idf/issues/18995) reports roughly
2.25 seconds of accumulated delay from a nominal 100 ms limit, and problems
retrying other errors around association. That report is an ESP32 example, not
proof of the S3's current cause.

Retries must be paired with USB receive flow control. In our pinned
[TinyUSB 0.21.0 RNDIS/ECM source](https://github.com/hathach/tinyusb/blob/0.21.0/src/class/net/ecm_rndis_device.c),
returning false from the RX callback automatically renews reception. Retaining
the single buffer requires returning true without renewing it. The existing USB
owner can retry app enqueue and then renew when room becomes available, allowing
the USB OUT endpoint to NAK meanwhile. Clear retained state on reset/unmount.
Do not call TinyUSB from a second owner or wait in the receive callback.

The current vendored wrapper ignores application enqueue failure and renews
immediately, so that source path needs intentional modification. A bounded
worker retry without USB backpressure could merely move losses into the
16-frame downstream pool. These changes concern PC -> phone traffic; they can
protect upload ACKs but do not directly cure phone -> USB pool overflow. Never
slow USB upload draining as a supposed cure for its full queue.

## RAM and core placement

The [pinned Wi-Fi guide](https://docs.espressif.com/projects/esp-idf/en/v5.5.5/esp32s3/api-guides/wifi.html#peak-wi-fi-dynamic-buffer)
describes the dynamic frame-storage bound as configured RX count times maximum
RX allocation plus configured TX count times maximum TX allocation. At 32/32
and roughly 1600 B this is 102400 B, excluding base/static/management/peer costs.
These are shared limits, not a separate identical allocation per AP client.
Our zero global-allocation failures with driver ESP_ERR_NO_MEM is consistent
with a driver resource quota, but public sources do not identify the exact quota.

Both cores are already used. A core-placement comparison of only the transmit
copy worker is reasonable, with USB retaining priority and exclusive ownership.
No primary evidence was found that moving this worker alone resolves these
losses. Retry plus receive backpressure is better supported by existing source.

No published validated solution was found for the exact combination of Windows
ICS, S3 USB-device RNDIS, SoftAP, 80 MHz and the observed burst-loss pattern.
This is a research finding, not a claim that none exists.

## Windows ICS transition between two boards

After the user unplugged production and authorized switching, COM saw only
Ethernet and Ethernet 4, but HomeNet WMI still showed Ethernet 3's saved
IsIcsPrivate=true. Enabling the lab private role failed with 0x80040201.
Restarting SharedAccess/Netman and assigning the lab gateway explicitly did
not fix it. The historical Microsoft KB828807 describes this exact phantom
private-role pattern and a legacy WMI Put() recovery path:
[archived Microsoft KB](https://ftp.zx.net.nz/pub/archive/ftp.microsoft.com/MISC/KB/en-us/828/807.HTM).
The article targets XP; applicability here is supported by local inspection
and successful repair, rather than assuming the old article covers modern Windows.
Set-CimInstance returned Not found for the phantom reference key. Get-WmiObject,
IsIcsPrivate=false and Put() succeeded; following DisableSharing/EnableSharing
then verified Ethernet(public) -> Ethernet 4(private), 192.168.137.1/24.
The lab-specific helper guards the known old GUID and unique new USB serial.
