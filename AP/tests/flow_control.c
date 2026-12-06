// Exercise the production retry helper and USB wrapper with scripted failures.
// Freestanding Windows executable: no SDK/CRT dependency.
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
void *memcpy(void *dst, const void *src, size_t n) {
    unsigned char *d=dst; const unsigned char *s=src;
    for (size_t i=0;i<n;i++) d[i]=s[i]; return dst;
}
void *memset(void *dst, int v, size_t n) {
    unsigned char *d=dst; for(size_t i=0;i<n;i++) d[i]=(unsigned char)v; return dst;
}
#include "../firmware/components/tinyusb_dongle/tinyusb_net.c"
#include "../firmware/main/wifi_retry.h"
#define CHECK(condition) do { if (!(condition)) return __LINE__; } while (0)

static bool ready=true;
static unsigned renews, receives;
static int accept;
static bool reset_in_callback;
static const void *last_buffer;
static uint32_t callback_session;
bool tud_ready(void) {return ready;}
bool tud_network_can_xmit(uint16_t n) {(void)n; return true;}
void tud_network_xmit(void *p, uint16_t n) {(void)p;(void)n;}
void tud_network_recv_renew(void) {renews++;}
int snprintf(char *d, size_t n, const char *f, ...) {(void)d;(void)n;(void)f;return 0;}
uint8_t tusb_get_mac_string_id(void) {return 0;}
void tinyusb_set_str_descriptor(const char *s,uint8_t n) {(void)s;(void)n;}
static esp_err_t receive(void *p, uint16_t n, void *c) {
    (void)n;(void)c; receives++;last_buffer=p;
    callback_session=tinyusb_net_rx_session();
    if(reset_in_callback) tinyusb_net_notify_reset();
    return accept;
}
static void reset_fixture(void) {
    memset(&s_net_obj,0,sizeof(s_net_obj));
    memset(&rx_stats,0,sizeof(rx_stats));
    usb_session=1;rx_session=0;rx_buffer=NULL;rx_size=0;
    ready=true;renews=receives=0;accept=ESP_OK;reset_in_callback=false;
    s_net_obj.rx_cb=receive;
}
static int usb_tests(void) {
    const uint8_t first[14]={1},second[14]={2};
    reset_fixture();
    accept=ESP_ERR_NO_MEM;
    CHECK(tud_network_recv_cb(first,14));
    CHECK(renews==0 && receives==1 && tinyusb_net_rx_pending());
    tinyusb_net_rx_poll(false); tinyusb_net_rx_poll(false);
    CHECK(receives==1); // no repeated callback until a queue slot exists
    tinyusb_net_rx_poll(true);
    CHECK(receives==2 && renews==0 && tinyusb_net_rx_pending());
    ready=false;accept=ESP_OK;
    tinyusb_net_rx_poll(true);
    CHECK(receives==2 && tinyusb_net_rx_pending()); // suspension retains frame
    ready=true;tinyusb_net_rx_poll(true);
    CHECK(last_buffer==first && receives==3 && renews==1);
    CHECK(!tinyusb_net_rx_pending() && rx_stats.held==1 && rx_stats.resumed==1);
    tinyusb_net_rx_poll(true);
    CHECK(renews==1 && receives==3); // acceptance is exactly once

    reset_fixture();accept=ESP_ERR_NO_MEM;
    tud_network_recv_cb(first,14);tinyusb_net_notify_reset();
    tinyusb_net_rx_poll(true);
    CHECK(!tinyusb_net_rx_pending() && rx_stats.cancelled==1);
    CHECK(receives==1 && renews==0); // never replay/renew data after reset
    accept=ESP_OK;tud_network_recv_cb(second,14);
    CHECK(last_buffer==second && callback_session==2 && renews==1);

    reset_fixture();accept=ESP_ERR_NO_MEM;
    tud_network_recv_cb(first,14);tinyusb_net_notify_reset();
    accept=ESP_OK;tud_network_recv_cb(second,14); // new session before owner poll
    CHECK(rx_stats.cancelled==1 && !tinyusb_net_rx_pending());
    CHECK(last_buffer==second && callback_session==2 && renews==1);

    reset_fixture();accept=1234;
    tud_network_recv_cb(first,14);
    CHECK(renews==1 && !tinyusb_net_rx_pending()); // permanent error discards
    reset_fixture();accept=ESP_ERR_NO_MEM;reset_in_callback=true;
    tud_network_recv_cb(first,14);
    CHECK(renews==0 && !tinyusb_net_rx_pending() && rx_stats.held==0);

    reset_fixture();accept=ESP_ERR_NO_MEM;tud_network_recv_cb(first,14);
    reset_in_callback=true;accept=ESP_OK;tinyusb_net_rx_poll(true);
    CHECK(renews==0 && rx_stats.cancelled==1 && !tinyusb_net_rx_pending());

    reset_fixture();accept=ESP_ERR_NO_MEM;tud_network_recv_cb(first,14);
    tud_network_init_cb();
    CHECK(rx_stats.cancelled==1 && !tinyusb_net_rx_pending() && renews==1);
    return 0;
}

typedef struct {
    uint32_t now, oversleep, send_cost;
    unsigned calls, sleeps, fail_count;
    int failure;
    bool valid, cancel_on_sleep;
} fixture_t;
static int send_mock(void *p) {
    fixture_t *f=p;f->calls++;f->now+=f->send_cost;
    return f->calls <= f->fail_count ? f->failure : 0;
}
static uint32_t now_mock(void *p) {return ((fixture_t *)p)->now;}
static void sleep_mock(void *p,uint32_t ms) {
    fixture_t *f=p;f->now+=ms+f->oversleep;f->sleeps++;
    if(f->cancel_on_sleep)f->valid=false;
}
static bool valid_mock(void *p) {return ((fixture_t *)p)->valid;}
static const wifi_retry_ops_t ops={send_mock,now_mock,sleep_mock,valid_mock};
static wifi_retry_result_t run(fixture_t *f) {
    return wifi_retry_run(&ops,f,0x101,0x103,100);
}
static int retry_tests(void) {
    fixture_t f={.valid=true,.failure=0x101,.fail_count=3};
    wifi_retry_result_t r=run(&f);
    CHECK(r.error==0 && r.no_memory==3 && r.waits==3 && f.calls==4 && f.now==6);
    f=(fixture_t){.valid=true,.failure=0x101,.fail_count=1000};
    r=run(&f);
    CHECK(r.timed_out && r.error==0x101 && f.now==100 && f.calls==50);
    CHECK(r.waits==50 && r.errors==50 && r.no_memory==50);
    f=(fixture_t){.valid=true,.failure=0x101,.fail_count=1000,.oversleep=150};
    r=run(&f);
    CHECK(r.timed_out && f.calls==1 && f.sleeps==1); // no send after scheduler delay
    f=(fixture_t){.valid=true,.failure=0x101,.fail_count=1000,.send_cost=101};
    r=run(&f);
    CHECK(r.timed_out && f.calls==1 && f.sleeps==0); // API time counts
    f=(fixture_t){.valid=true,.failure=0x101,.fail_count=1000,.now=UINT32_MAX-10};
    r=run(&f);
    CHECK(r.timed_out && f.calls==50 && f.now==89); // timer wrap
    f=(fixture_t){.valid=true,.failure=0x3016,.fail_count=1000};
    r=run(&f);
    CHECK(r.error==0x3016 && !r.timed_out && !r.cancelled && f.calls==1 && f.sleeps==0);
    f=(fixture_t){.valid=false};
    r=run(&f);
    CHECK(r.cancelled && r.error==0x103 && f.calls==0);
    f=(fixture_t){.valid=true,.failure=0x101,.fail_count=1000,.cancel_on_sleep=true};
    r=run(&f);
    CHECK(r.cancelled && r.error==0x103 && f.calls==1 && f.sleeps==1);
    return 0;
}
int test_main(void) {
    int result=usb_tests();if(result)return result;
    return retry_tests();
}
