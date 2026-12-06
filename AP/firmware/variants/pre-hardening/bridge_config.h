// SPDX-License-Identifier: Apache-2.0
#pragma once

#define AP_MAX_CLIENTS 2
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
