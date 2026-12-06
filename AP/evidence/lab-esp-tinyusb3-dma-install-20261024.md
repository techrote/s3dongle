# Installed DMA comparison firmware

Lab MAC 1c:29:04:be:d4:f4 verified on ROM COM16 before writing.
App COM17 and USB serial S3LAB1C2904BED4F4 verified after watchdog restart.
SHA256: 7528675194A363FFB8EE9AD2F95A0BCE23DCC20560425734DCEFF2B339606639.

Build passed with ESP-IDF 5.5.5 and unmodified vendored esp_tinyusb 3.0.0,
bundled TinyUSB 0.21.0~2. See firmware-dma/README.md for provenance and application
RNDIS glue. Live diag=3 reads the actual controller register: usb_dma=1,
usb_slave=0. Clock 80 MHz, buffers 64 phone-to-Internet / 16 Internet-to-phone,
limits 0/0, b/g protocol bitmap 3, both Wi-Fi and USB core0, two-client cap.
Temperature sensor initialization and reads removed. No temperature sensor
install/enable/get_celsius reference occurs in the linked map. Compatibility
fields report NaN with ESP_ERR_NOT_SUPPORTED; these are not sensor samples.

Initial live checks: one station joined, counters advancing in both directions,
no upload/download/USB frame drops and no actual Wi-Fi TX discards. Eight Wi-Fi
NO_MEM attempts recovered across six frames; no heap allocation failures.
This is a connectivity check, not a sustained stress-test result.

Existing Ethernet 4 GUID 94FFD84E-B4EB-4ED5-92AC-38E3542F4408 retained, Up,
192.168.137.1/24. No sharing settings changed. COM HNetShare role read was denied
by Windows permissions; IP/adapter checks and live forwarding succeeded.

Recorder/server restarted with PID validation. Log:
firmware-diagnostics-lab-esp-tinyusb3-dma-u64d16-core0-20261024-195215.log.
Monitor http://127.0.0.1:8767/api returned fresh samples (<1 second old).
Previous rollback image retained in backups/lab-bg-unlimited-u64d16-core0-20261024;
new image saved in backups/lab-esp-tinyusb3-dma-u64d16-core0-20261024.
