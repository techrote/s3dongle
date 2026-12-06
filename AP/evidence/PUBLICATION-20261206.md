# Publication checks — 6 December 2026

The AP project was isolated from the unrelated BLE WIP branch onto a branch
based on repository `main`. Existing October hardware records are preserved;
no board was flashed and Windows sharing was not changed for publication.

Passed today:

- `AP/tests/run.ps1`: USB retention/reset/suspend ownership, Wi-Fi retry
  deadlines/cancellation, directional pacing budgets and BOOT clock button.
- `python AP/tests/recorder_reconnect.py`: reconnect by USB serial after reset
  or port change, without selecting another board (mocked serial devices).
- ESP-IDF 5.5.5 firmware rebuild in the original source checkout, using the
  installed Python 3.12 IDF environment and existing ignored lab credentials:
  `AP/tools/build.ps1 -WifiProtocol bg -UsbTaskCore 0 -WifiTxCore 0 -BootClockButton 1`.
  Application size: `0xa92a0` bytes in a `0x100000` app partition (34% free).
- Publishable files checked for token/private-key patterns and known AP
  passphrases. Ignored private configuration, credential headers, backups,
  generated firmware binaries and build outputs were excluded.
- First-party source/documentation whitespace checks pass. Archived raw logs
  and vendored TinyUSB are preserved, including their original whitespace.

The initial build activation selected a nonexistent Python 3.13 IDF environment.
Setting `IDF_PYTHON_ENV_PATH` to the existing `idf5.5_py3.12_env` resolved it.
No package update or dependency upgrade was needed. The separate DMA experiment
was not rebuilt or hardware-qualified for publication.
