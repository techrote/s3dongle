// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <stdint.h>
#include <stdbool.h>

// Per-direction token bucket. Units are bits * 1,000,000 so refill at a
// microsecond clock retains fractional bytes. No heap, locks, or busy waits.
typedef struct {
    uint32_t bits_per_second;
    uint64_t capacity, credit, last_us;
} bridge_pacer_t;

static inline void bridge_pacer_init(bridge_pacer_t *p, uint32_t kbps,
                                     uint32_t burst_bytes, uint64_t now_us)
{
    p->bits_per_second = kbps * 1000u;
    p->capacity = (uint64_t)burst_bytes * 8u * 1000000u;
    p->credit = p->capacity;
    p->last_us = now_us;
}

// Querying readiness never spends credit; commit only after successful handoff.
static inline uint32_t bridge_pacer_delay_us(bridge_pacer_t *p, uint64_t now_us,
                                            uint32_t bytes)
{
    if (!p->bits_per_second) return 0;
    uint64_t elapsed = now_us >= p->last_us ? now_us - p->last_us : 0;
    p->last_us = now_us;
    uint64_t missing = p->capacity - p->credit;
    uint64_t fill_us = (missing + p->bits_per_second - 1) / p->bits_per_second;
    if (elapsed >= fill_us) p->credit = p->capacity;
    else p->credit += elapsed * p->bits_per_second;
    uint64_t required = (uint64_t)bytes * 8u * 1000000u;
    if (required > p->capacity) return UINT32_MAX;
    if (p->credit >= required) return 0;
    return (uint32_t)((required - p->credit + p->bits_per_second - 1) /
                      p->bits_per_second);
}

static inline bool bridge_pacer_commit(bridge_pacer_t *p, uint32_t bytes)
{
    if (!p->bits_per_second) return true;
    uint64_t required = (uint64_t)bytes * 8u * 1000000u;
    if (p->credit < required) return false;
    p->credit -= required;
    return true;
}
