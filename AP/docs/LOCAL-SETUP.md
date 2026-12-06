# Local setup for a fresh checkout

The October scripts use ESP-IDF 5.5.5 on Windows, with defaults under
`C:/Users/_/.codex`. Pass `-IdfPath` and `-IdfToolsPath` to `tools/build.ps1`
for your installation. Activate the matching ESP-IDF Python environment; its
version must match the installed IDF environment, rather than whichever Python
is first on PATH.

Create ignored `AP/private/lab_credentials.h`:

```c
#pragma once
#define AP_SSID "Your-S3-AP"
#define AP_PASSWORD "replace-with-your-own-strong-passphrase"
```

Create ignored `AP/private/lab.json`, replacing every example with your board's
actual identity. Use an absolute credential-header path with forward slashes:

```json
{
  "mac": "REPLACE_WITH_ACTUAL_CHIP_MAC",
  "rom_port": "COM_REPLACE",
  "usb_serial": "YOUR_UNIQUE_USB_SERIAL",
  "ssid": "Your-S3-AP",
  "credentials_header": "C:/path/to/s3dongle/AP/private/lab_credentials.h"
}
```

Build from the repository root:

```powershell
./AP/tools/build.ps1 -Profile Lab -WifiProtocol bg -UsbTaskCore 0 -WifiTxCore 0 -BootClockButton 1
```

That command selects the documented shared-core b/g trial, 64/16 frame buffers,
and unlimited pacing. For bounded traffic, set `-UploadLimitKbps` and
`-DownloadLimitKbps` explicitly. They are independent directional limits; their
sum is the combined configured rate.

Enter ROM download mode on that board before running
`./AP/tools/flash.ps1 -Port COM_REPLACE`. The tool checks the actual chip MAC,
build manifest and firmware hash, then verifies the unique application USB
serial. Keep these checks enabled. Flashing is a separate explicit action;
building does not flash or reconfigure Windows sharing.

The tools and evidence retain development-PC adapter names and paths. Review
sharing scripts and supply your actual upstream adapter before enabling ICS.
The AP is a layer-2 USB/Wi-Fi bridge; Windows supplies DHCP, DNS and NAT.
The `build-dma.ps1` and older trial helpers retain original development paths
and are historical experiment tools, not the baseline fresh-checkout entry point.

Run host checks without hardware:

```powershell
./AP/tests/run.ps1
python AP/tests/recorder_reconnect.py
```

The C regression runner expects LLVM in `C:/Program Files/LLVM/bin`. Recorder
tests mock serial devices and do not open physical hardware.
