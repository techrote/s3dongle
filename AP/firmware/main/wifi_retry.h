// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    int (*send)(void *context);
    uint32_t (*now_ms)(void *context);
    void (*sleep_ms)(void *context, uint32_t milliseconds);
    bool (*valid)(void *context);
} wifi_retry_ops_t;

typedef struct {
    int error;
    uint32_t errors, no_memory, waits, first_error_ms, last_error_ms;
    bool timed_out, cancelled;
} wifi_retry_result_t;

// Absolute elapsed budget, including API execution and scheduler oversleep.
// Retry only no-memory; never call send again after the deadline or cancellation.
static inline wifi_retry_result_t wifi_retry_run(const wifi_retry_ops_t *ops,
        void *context, int no_memory, int cancelled, uint32_t budget_ms)
{
    wifi_retry_result_t result = {0};
    uint32_t start = ops->now_ms(context);
    for (;;) {
        if (!ops->valid(context)) {
            result.error = cancelled;
            result.cancelled = true;
            return result;
        }
        if (result.waits && (uint32_t)(ops->now_ms(context) - start) >= budget_ms) {
            result.timed_out = true;
            return result;
        }
        result.error = ops->send(context);
        if (!result.error) return result;
        uint32_t now = ops->now_ms(context);
        if (!result.errors++) result.first_error_ms = now;
        result.last_error_ms = now;
        if (result.error != no_memory) return result;
        result.no_memory++;
        uint32_t elapsed = now - start;
        if (elapsed >= budget_ms) {
            result.timed_out = true;
            return result;
        }
        uint32_t remaining = budget_ms - elapsed;
        ops->sleep_ms(context, remaining < 2 ? remaining : 2);
        result.waits++;
    }
}
