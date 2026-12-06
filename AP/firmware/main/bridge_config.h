// SPDX-License-Identifier: Apache-2.0
#pragma once

#define AP_MAX_CLIENTS 2
#ifndef USB_TASK_CORE
#define USB_TASK_CORE 1
#endif
#ifndef BOOT_CLOCK_BUTTON
#define BOOT_CLOCK_BUTTON 0
#endif
// ESP-IDF protocol bitmap: 1=b, 2=g, 4=n.
#ifndef AP_WIFI_PROTOCOL
#define AP_WIFI_PROTOCOL 7
#endif
#ifndef UPLOAD_LIMIT_KBPS
#define UPLOAD_LIMIT_KBPS 0
#endif
#ifndef DOWNLOAD_LIMIT_KBPS
#define DOWNLOAD_LIMIT_KBPS 0
#endif
#ifndef WIFI_TX_CORE
#define WIFI_TX_CORE 0
#endif

// Fixed packet storage, allocated at boot; no packet-path heap allocation.
#ifndef UPSTREAM_FRAME_COUNT
#define UPSTREAM_FRAME_COUNT 64
#endif
#ifndef DOWNSTREAM_FRAME_COUNT
#define DOWNSTREAM_FRAME_COUNT 16
#endif
#ifndef USB_IDLE_CREDIT
#define USB_IDLE_CREDIT 1
#endif
