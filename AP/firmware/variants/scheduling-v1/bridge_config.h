// SPDX-License-Identifier: Apache-2.0
#pragma once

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
