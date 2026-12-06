# Local-only Wi-Fi AP over USB Ethernet

This opt-in firmware profile retains the sharing AP's USB RNDIS + CDC bridge,
but it does not require Windows Internet Connection Sharing (ICS). The ESP32-S3
supplies DHCP at 192.168.84.1/24, leases .100–.110, and does not advertise an IPv4
default route. There is no Wi-Fi station uplink, IPv4 forwarding or NAT on the S3.
The default build remains the original sharing profile; its DHCP/DNS/NAT are
provided by Windows, not this firmware.

## Build and connect

Keep your SSID and passphrase in the ignored credentials header as described in
[Local setup](LOCAL-SETUP.md). Do not commit the header, flash image or board
manifest, or reuse a deployed passphrase in examples.

```powershell
./AP/tools/build.ps1 -Profile Production -LocalOnly -WifiProtocol bg -UsbTaskCore 0 -WifiTxCore 0
```

For the Lab profile use your ignored lab credentials and the same `-LocalOnly`
flag. Builds go to `build-local-only` or `build-lab-local-only`. An equivalent
manual ESP-IDF build uses `-D S3_LOCAL_ONLY_AP=ON` in a separate build directory.
Choose the actual flash size/board and verify its identity before flashing; do
not use the sharing-mode lab flash shortcut for a local-only image.

On Windows give only the S3 USB Ethernet interface 192.168.84.2/24 with no
gateway and no DNS. Ensure the subnet doesn't overlap an existing network.
Do not enable ICS, bridge this adapter to a different adapter, or enable host
routing for it. The S3 is still a Layer 2 bridge, not a firewall; configuring
host forwarding defeats this isolation. Use the Wi-Fi client's actual lease
(IP shown on the device or its configured static address) to reach it from the
host. The first client on a fresh lease usually receives 192.168.84.100.

## Evidence

The source of this profile was exercised on an ESP32-S3 with an isolated
Centauri Carbon 2: one client joined, Windows reached the printer via the S3
USB interface, Orca's Elegoo Link test passed, and the printer accepted a
G-code upload without starting a print. Windows retained its normal uplink
separately; the S3 adapter had no default gateway. This is not a claim that
the profile blocks a deliberately forwarding Windows host.

Publication validation: rebuilt with PlatformIO espressif32 6.13.0 / ESP-IDF
5.5.3, mode ON, b/g, both bridge tasks on core 0, and dummy credentials.
The image was 794288 bytes. This publication build was not flashed.
