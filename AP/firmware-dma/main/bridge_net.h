#pragma once
#include "tinyusb_net.h"
// Project adaptation: all functions except notify_reset/session run only in
// the TinyUSB owner task. A NO_MEM receive result retains the class RX buffer.
void tinyusb_net_rx_poll(bool can_accept);
bool tinyusb_net_rx_pending(void);
void tinyusb_net_notify_reset(void); // ISR-safe; invalidates retained data.
uint32_t tinyusb_net_session(void);   // Safe from either CPU.
uint32_t tinyusb_net_rx_session(void); // Current callback's epoch, owner only.
typedef struct {
    uint32_t held, resumed, cancelled;
} tinyusb_net_rx_stats_t;
void tinyusb_net_rx_stats(tinyusb_net_rx_stats_t *stats);
