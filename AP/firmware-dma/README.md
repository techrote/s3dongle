# Lab DMA comparison

Build with `AP/tools/build-dma.ps1`; flash only through the guarded
`AP/tools/flash.ps1 -BuildDirectory C:\s3dongle\AP\firmware-dma\build`.

This is an isolated migration of the shared-core, unlimited b/g lab build:
80 MHz, two-client cap, 64 phone-to-PC upload frames, 16 PC-to-phone download
frames, Wi-Fi and USB on CPU0, unchanged RNDIS+CDC descriptors and lab serial.
BOOT still cycles 80/160/240 MHz. No temperature sensor is initialized or read.
NaN temperature fields remain only for compatibility with the existing recorder.

`components/esp_tinyusb` is an unmodified copy of Espressif esp_tinyusb 3.0.0.
Retrieved esp-usb HEAD: 68bf7f9613dbb1a31094fdb903209ae3e4bf388d.
Its component directory has no changes against release commit
a0b87f8f70991d614d69c895b2460da02b9106bc. Bundled TinyUSB submodule:
894ea01409e0407a7dbe0ee29b2d58a4691f9046 (0.21.0~2).

Espressif's 3.0.0 CMake compiles the network convenience wrapper only for NCM
and supplies no default RNDIS configuration descriptor. Therefore main supplies
the previous RNDIS+CDC descriptor and a copy of the new network wrapper adapted
to preserve our retained-RX backpressure and USB session invalidation. The
dedicated Espressif USB task handles every class operation; the application
worker uses its deferred synchronous send API. ESP_FAIL/busy retains the queued
upload frame for retry. There is one sync sender and one deferred housekeeping
request in flight. Queue waits and busy retries yield to other tasks.

The controller's DMA mode is enabled by the official component configuration;
diag=3 usb_dma reads the actual USB GAHBCFG DMA-enable hardware bit, rather than
only reporting a build macro. Static assertions forbid slave-mode fallback.
Application frame pools stay in internal RAM; PSRAM remains disabled. The
controller DMA accesses the aligned internal buffers owned by the class driver.

Rollback image: ../backups/lab-bg-unlimited-u64d16-core0-20261024.
This migration changes USB scheduling and DMA together; measurements must not
attribute every performance difference to DMA alone. Temperature sampling is
also removed at the user's request.
