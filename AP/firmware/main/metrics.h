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
    volatile uint32_t up_pool, up_invalid, down_pool, down_invalid;
    volatile uint32_t up_first_ms, up_last_ms, down_first_ms, down_last_ms;
    volatile uint32_t tx_first_ms, tx_last_ms, tx_code, tx_nomem, tx_disallow, tx_post;
    volatile uint32_t tx_mcast, tx_ucast, tx_type;
    volatile uint32_t joins, leaves, leave_reason;
    volatile uint32_t usb_gap_us, usb_gap_ms;
    volatile uint32_t tx_retry_n, tx_recovered, tx_dropped, tx_timeout, tx_cancel;
    volatile uint32_t rx_hold_n, rx_resumed, rx_cancel, rx_pending_since_ms, usb_session;
    volatile uint32_t up_pace_waits, down_pace_waits;
    volatile bool rx_pending;
    int32_t wifi_init_bytes, wifi_start_bytes;
    volatile bool pending, usb_ready, usb_can_tx;
} bridge_metrics_t;
void metrics_start(bridge_metrics_t *stats, QueueHandle_t up, QueueHandle_t down);
void metrics_usb_poll(void); // Call only from the USB owner task; never waits.
void metrics_request_clock(uint32_t mhz); // Actual change runs in metrics task.
