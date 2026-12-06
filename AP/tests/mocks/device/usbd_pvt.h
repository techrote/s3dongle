#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
void *memcpy(void *, const void *, size_t);
int snprintf(char *, size_t, const char *, ...);
bool tud_ready(void);
bool tud_network_can_xmit(uint16_t);
void tud_network_xmit(void *, uint16_t);
void tud_network_recv_renew(void);
