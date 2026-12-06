// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

// Each counter has a single writer; low-priority telemetry takes approximate
// snapshots without adding locks to packet forwarding. 32-bit counters wrap.
typedef struct {
    volatile uint32_t wifi_rx, usb_tx, usb_rx, wifi_tx;
    volatile uint32_t drop_up, drop_down, drop_usb, wifi_error;
    volatile uint32_t up_bytes, down_bytes, pending_since_ms;
    volatile uint32_t idle_credits, forced_yields;
    volatile bool pending, usb_ready, usb_can_tx;
} bridge_metrics_t;
void metrics_start(bridge_metrics_t *stats, QueueHandle_t up, QueueHandle_t down);
void metrics_usb_poll(void); // Call only from the USB owner task; never waits.
void metrics_request_clock(uint32_t mhz); // Actual change runs in metrics task.
