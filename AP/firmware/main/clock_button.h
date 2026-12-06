// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <stdint.h>
#include <stdbool.h>

typedef struct {
    uint32_t changed_ms;
    bool raw_pressed, stable_pressed, armed;
} clock_button_t;

static inline void clock_button_init(clock_button_t *b, bool pressed, uint32_t now)
{
    b->changed_ms = now;
    b->raw_pressed = b->stable_pressed = pressed;
    b->armed = !pressed; // A held BOOT at startup requires release first.
}

// Return one event per debounced press; unsigned subtraction tolerates wrap.
static inline bool clock_button_poll(clock_button_t *b, bool pressed, uint32_t now)
{
    if (pressed != b->raw_pressed) {
        b->raw_pressed = pressed;
        b->changed_ms = now;
    }
    if (pressed == b->stable_pressed || (uint32_t)(now - b->changed_ms) < 60) return false;
    b->stable_pressed = pressed;
    if (!pressed) { b->armed = true; return false; }
    if (!b->armed) return false;
    b->armed = false;
    return true;
}

static inline uint32_t clock_button_next_mhz(uint32_t current)
{
    return current == 80 ? 160 : current == 160 ? 240 : 80;
}
