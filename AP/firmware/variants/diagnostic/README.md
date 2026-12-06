# Preserved diagnostic implementation

This is the diagnostic main component immediately before the barebones reset.
It includes temperature sampling, CDC telemetry, counters and packet allocation.
The corresponding local RNDIS candidate driver remains in
`components/tinyusb_dongle/ecm_rndis_device.c`.

To restore this variant, copy its main.c and CMakeLists.txt to `firmware/main/`,
then build with `-D S3_EXPERIMENTAL_RNDIS=ON` if the candidate driver is desired.
The default barebones build uses the original pinned TinyUSB RNDIS source.
Prior diagnostic binaries and logs remain in ignored backups/evidence folders.
