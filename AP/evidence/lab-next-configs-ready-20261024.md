# Pre-PSRAM trials: legacy b/g installed; shared-core candidate prepared

All three candidates retain 96 upload / 24 download frames, PSRAM disabled, an 80 MHz default, unlimited phone-to-PC upload and a 1 Mbps PC-to-phone download ceiling. Original production board remains protected. The dual-core b/g/n candidate was installed and its first run aborted as unusable. The legacy b/g candidate is now installed. The shared-core candidate remains prepared only.

| Complete archive in AP/backups | Wi-Fi driver / TX core | USB owner, IRQ and idle hook core | AP protocol |
| --- | --- | --- | --- |
| lab-d1m-upfree-dual-20261024 | 0 / 0 | 1 | b/g/n |
| lab-d1m-upfree-core0-20261024 | 0 / 0 | 0 | b/g/n |
| lab-d1m-upfree-bg-20261024 | 0 / 0 | 1 | b/g |

Application SHA256, respectively:

- AF4B9B45BB6A1FB0D532D7DA9B90C677DA58DE796D32C2F93748CE31ED64532E
- E651828E0851CCFF4B40FB4C9872DEF33DAB6D43E8D57A27A0413ADCC2C7735B
- E95631DAFA4B3C5B1B13D6DAF628880BD6FB5FBB8E2AA41490F035EA6AD55C71

The shared-core candidate moves the single USB task, USB interrupt initialization and idle hook together to core 0 alongside Wi-Fi. It does not create a second USB owner or disable the second CPU core. Task priorities are unchanged. The legacy candidate explicitly requests b/g before AP startup; baseline requests b/g/n. Legacy mode has been installed and live configuration verified, with load testing pending.

All candidates enable GPIO0 BOOT clock control: normal presses cycle 80 -> 160 -> 240 -> 80 MHz. The existing metrics task polls at 20 ms, debounces press and release for 60 ms, and changes the clock without adding a task or interrupt. A held button does not repeat. A button held at startup must be released before another press can act. Holding BOOT during reset still selects normal ROM download mode. Existing serial/PC clock control remains. Monitor cpu_mhz and clk_err to verify actual changes.

New diag3 fields: usb_core, wifi_core, wifi_proto, boot_clock and boot_n. The PC monitor displays them when present. Conservative worst-case diag3 line is 486 bytes, below its 512-byte buffer.

All three ESP-IDF 5.5.5 builds succeeded. Existing USB ownership/retry and pacing tests pass. New actual button-helper tests pass for press/release bounce, held button, held-at-startup, clock sequence and uint32 timestamp rollover. PC monitor JavaScript syntax passes. Hardware button response and shared-core load performance remain unverified. Build manifests record rates, buffers, USB core, Wi-Fi TX core, protocol, button enable and identity/hash. Archives retain flash files, ELF/map, sdkconfig and CMake cache.

The companion page is published as v1.2.2 at https://techrote.github.io/connection-lab/?v=5, commit e78d560c3a8cccf9ed1c6184e3c892e8e9f2f97e. It now offers 60 cm / 120 cm, default 60 cm. The traffic-v2-short workload and timing are unchanged. Tests cover both distance labels. Both deployment workflows succeeded; public controls visually verified in connection-lab-60-120cm-published.png.

Installation used the archived dual-core candidate, not build-lab (which currently contains b/g). Future flashes must target lab ROM COM16 and verify MAC 1c:29:04:be:d4:f4. Production COM14/COM15 board must not be flashed. Entering ROM from app COM17 requires physical BOOT/RESET. Each flash needs a separate recording and live rate/count/core/protocol/clock/button/allocator verification. Current rollback remains lab-96up24down-3m2m-20261024.

Installation result: MAC and all flash hashes verified, application USB identity S3LAB1C2904BED4F4 reappeared on COM17. Fresh recording firmware-diagnostics-lab-d1m-upfree-dual-20261024-181310.log. Live telemetry confirms cap_up=96, cap_down=24, up_limit_kbps=0, down_limit_kbps=1000, usb_core=1, wifi_core=0, wifi_proto=7, boot_clock=1, boot_n=0, cpu_mhz=80, clk_err=0x0. Initial connected free heap about 71456 bytes, largest block 31744 bytes, allocator failures 0, no bridge drops. One station joined. Read-only HomeNet WMI verifies Ethernet public sharing and Ethernet 4 private sharing; no other adapter is shared. Gateway remains 192.168.137.1/24. Full initial live snapshot is lab-d1m-upfree-installed-20261024.json. Physical BOOT presses and sustained load remain unverified.

Subsequent baseline result: three physical BOOT presses about 500 ms apart registered boot_n=3, returned to 80 MHz and showed clk_err=0x0. The 60 cm run was aborted at user request. A second device was completely unpowered; the still-reported second association must be treated as stale, not evidence of competing traffic. Aborted-run marker is trial1-aborted-switch-bg-20261024.json.

Legacy installation: MAC, flash hashes and application USB identity verified. New recording firmware-diagnostics-lab-d1m-upfree-bg-20261024-182035.log. Live telemetry verifies wifi_proto=3 (b/g), cpu_mhz=80, USB core 1 / Wi-Fi core 0, unlimited upload and 1000 kbps download, 96/24 frames, BOOT control enabled. Initial joined-state readings: one station, 71720 bytes free heap, zero allocation failures and zero bridge drops, 63.9 C. Ethernet -> Ethernet 4 sharing and 192.168.137.1/24 remain verified through read-only HomeNet WMI and IP configuration. Snapshot: lab-d1m-upfree-bg-installed-20261024.json. Load testing pending.
