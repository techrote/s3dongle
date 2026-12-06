// SPDX-License-Identifier: Apache-2.0
// Minimal layer-2 AP/USB bridge. Windows supplies DHCP, DNS and NAT.
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "esp_event.h"
#if S3_LOCAL_ONLY_AP
#include "esp_netif.h"
#include "esp_netif_defaults.h"
#include "lwip/ip4_addr.h"
#include "dhcpserver/dhcpserver.h"
static esp_netif_t *printer_ap;
#if defined(CONFIG_LWIP_IP_FORWARD) || defined(CONFIG_LWIP_IPV4_NAPT)
#error "Local-only AP must not forward or NAT IPv4"
#endif
#endif
#include "esp_wifi.h"
#include "esp_private/wifi.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "nvs_flash.h"
#include "tinyusb.h"
#include "tinyusb_net.h"
#include "tusb.h"
#ifndef AP_CREDENTIALS_HEADER
#define AP_CREDENTIALS_HEADER "ap_credentials.h"
#endif
#include AP_CREDENTIALS_HEADER
#include "metrics.h"
#include "bridge_config.h"
#include "esp_freertos_hooks.h"
#include "wifi_retry.h"
#include "bridge_pacer.h"
#include "device/dcd.h"

#define FRAME_SIZE 1514
typedef struct { uint32_t session; uint16_t len; uint8_t data[FRAME_SIZE]; } frame_t;
typedef struct { QueueHandle_t free, ready; } path_t;
static path_t upstream, downstream;
static frame_t upstream_pool[UPSTREAM_FRAME_COUNT];
static frame_t downstream_pool[DOWNSTREAM_FRAME_COUNT];
static bridge_metrics_t metrics;
#if USB_IDLE_CREDIT
static bool usb_idle_seen;
static bool usb_idle_hook(void)
{
    // Called by the USB owner's core idle task; permit normal sleep.
    __atomic_store_n(&usb_idle_seen, true, __ATOMIC_RELAXED);
    return true;
}
#endif
uint8_t tud_network_mac_address[6];

static void path_init(path_t *path, frame_t *pool, unsigned count)
{
    path->free = xQueueCreate(count, sizeof(frame_t *));
    path->ready = xQueueCreate(count, sizeof(frame_t *));
    configASSERT(path->free && path->ready);
    for (unsigned i = 0; i < count; i++) {
        frame_t *frame = &pool[i];
        configASSERT(xQueueSend(path->free, &frame, 0) == pdTRUE);
    }
}

// Callbacks never wait or allocate packet buffers. Drop on overload.
static esp_err_t enqueue(path_t *path, const void *data, uint16_t len, uint32_t session)
{
    frame_t *frame;
    if (len < 14 || len > FRAME_SIZE) return ESP_ERR_INVALID_SIZE;
    if (xQueueReceive(path->free, &frame, 0) != pdTRUE) return ESP_ERR_NO_MEM;
    frame->len = len;
    frame->session = session;
    memcpy(frame->data, data, len);
    if (xQueueSend(path->ready, &frame, 0) == pdTRUE) return ESP_OK;
    xQueueSend(path->free, &frame, 0);
    return ESP_ERR_NO_MEM;
}

static esp_err_t wifi_rx(void *buffer, uint16_t len, void *eb)
{
    metrics.wifi_rx++;
#if S3_LOCAL_ONLY_AP
    const uint8_t *f = buffer;
    if (printer_ap && f != NULL && len >= 42) {
        const unsigned ihl = (unsigned)(f[14] & 0x0f) * 4u;
        const bool dhcp = f[12] == 8 && f[13] == 0 && (f[14] >> 4) == 4 &&
                          ihl >= 20 && (unsigned)len >= 14 + ihl + 8 &&
                          f[23] == 17 && (f[20] & 0x3f) == 0 && f[21] == 0 &&
                          f[14 + ihl] == 0 && f[15 + ihl] == 68 &&
                          f[16 + ihl] == 0 && f[17 + ihl] == 67;
        const bool local_arp = f[12] == 8 && f[13] == 6 &&
                               f[38] == 192 && f[39] == 168 && f[40] == 84 && f[41] == 1;
        if (dhcp || local_arp) return esp_netif_receive(printer_ap, buffer, len, eb);
    }
#endif
    esp_err_t err = enqueue(&upstream, buffer, len, tinyusb_net_session());
    if (err != ESP_OK) {
        metrics.drop_up++;
        if (err == ESP_ERR_NO_MEM) metrics.up_pool++; else metrics.up_invalid++;
        uint32_t ms = (uint32_t)(esp_timer_get_time() / 1000);
        if (!metrics.up_first_ms) metrics.up_first_ms = ms;
        metrics.up_last_ms = ms;
    }
    esp_wifi_internal_free_rx_buffer(eb);
    return ESP_OK;
}

static esp_err_t usb_rx(void *buffer, uint16_t len, void *ctx)
{
    (void)ctx;
    esp_err_t err = enqueue(&downstream, buffer, len, tinyusb_net_rx_session());
    // NO_MEM is flow control: the wrapper retains this one frame and retries.
    // Count a frame once on final acceptance/rejection, not on each attempt.
    if (err == ESP_ERR_NO_MEM) return err;
    metrics.usb_rx++;
    if (err != ESP_OK) {
        metrics.drop_down++;
        if (err == ESP_ERR_NO_MEM) metrics.down_pool++; else metrics.down_invalid++;
        uint32_t ms = (uint32_t)(esp_timer_get_time() / 1000);
        if (!metrics.down_first_ms) metrics.down_first_ms = ms;
        metrics.down_last_ms = ms;
    }
    return err;
}

static int retry_send(void *context)
{
    frame_t *frame = context;
    return esp_wifi_internal_tx(WIFI_IF_AP, frame->data, frame->len);
}

static uint32_t retry_now(void *context)
{
    (void)context;
    return (uint32_t)(esp_timer_get_time() / 1000);
}

static void retry_sleep(void *context, uint32_t ms)
{
    (void)context;
    vTaskDelay(pdMS_TO_TICKS(ms));
}

static bool retry_valid(void *context)
{
    return ((frame_t *)context)->session == tinyusb_net_session();
}

static void wifi_tx_task(void *arg)
{
    (void)arg;
    frame_t *frame;
    bridge_pacer_t pacer;
    uint32_t pacing_session = 0;
    bridge_pacer_init(&pacer, DOWNLOAD_LIMIT_KBPS, 2 * FRAME_SIZE, esp_timer_get_time());
    static const wifi_retry_ops_t retry_ops = {
        .send = retry_send, .now_ms = retry_now,
        .sleep_ms = retry_sleep, .valid = retry_valid
    };
    for (;;) {
        if (xQueueReceive(downstream.ready, &frame, portMAX_DELAY) == pdTRUE) {
            if (frame->session == tinyusb_net_session()) {
                if (pacing_session != frame->session) {
                    pacing_session = frame->session;
                    bridge_pacer_init(&pacer, DOWNLOAD_LIMIT_KBPS, 2 * FRAME_SIZE, esp_timer_get_time());
                }
                uint32_t wait_us;
                while (retry_valid(frame) &&
                       (wait_us = bridge_pacer_delay_us(&pacer, esp_timer_get_time(), frame->len)) != 0) {
                    metrics.down_pace_waits++;
                    // Ceiling rounding guarantees a real RTOS sleep, never a spin.
                    vTaskDelay((wait_us + portTICK_PERIOD_MS * 1000u - 1) /
                               (portTICK_PERIOD_MS * 1000u));
                }
            }
            wifi_retry_result_t result = wifi_retry_run(&retry_ops, frame,
                ESP_ERR_NO_MEM, ESP_ERR_INVALID_STATE, 100);
            metrics.tx_retry_n += result.waits;
            if (result.timed_out) metrics.tx_timeout++;
            if (result.cancelled) metrics.tx_cancel++;
            if (result.errors) {
                metrics.wifi_error += result.errors;
                metrics.tx_code = result.error && !result.cancelled ?
                    (uint32_t)result.error : ESP_ERR_NO_MEM;
                metrics.tx_nomem += result.no_memory;
                if (result.error == ESP_ERR_WIFI_TX_DISALLOW) metrics.tx_disallow++;
                if (result.error == ESP_ERR_WIFI_POST) metrics.tx_post++;
                if (frame->data[0] & 1) metrics.tx_mcast += result.errors;
                else metrics.tx_ucast += result.errors;
                metrics.tx_type = ((uint32_t)frame->data[12] << 8) | frame->data[13];
                if (!metrics.tx_first_ms) metrics.tx_first_ms = result.first_error_ms;
                metrics.tx_last_ms = result.last_error_ms;
            }
            if (result.error == ESP_OK) {
                bool credited = bridge_pacer_commit(&pacer, frame->len);
                configASSERT(credited);
                (void)credited;
                metrics.wifi_tx++;
                metrics.down_bytes += frame->len;
                if (result.errors) metrics.tx_recovered++;
            } else {
                if (!result.cancelled) metrics.tx_dropped++;
            }
            configASSERT(xQueueSend(downstream.free, &frame, 0) == pdTRUE);
        }
    }
}

void tud_event_hook_cb(uint8_t rhport, uint32_t eventid, bool in_isr)
{
    (void)rhport;
    (void)in_isr;
    if (eventid == DCD_EVENT_BUS_RESET || eventid == DCD_EVENT_UNPLUGGED)
        tinyusb_net_notify_reset();
}

static void usb_task(void *arg)
{
    (void)arg;
    tinyusb_net_config_t net = { .on_recv_callback = usb_rx };
    ESP_ERROR_CHECK(esp_wifi_get_mac(WIFI_IF_AP, net.mac_addr));
    net.mac_addr[0] = (net.mac_addr[0] | 2) & 0xfe;
    net.mac_addr[5] ^= 0x80;
    memcpy(tud_network_mac_address, net.mac_addr, sizeof(tud_network_mac_address));
    const tinyusb_config_t usb = { .external_phy = false };
    // Initialization allocates USB interrupts on this task's configured core.
    ESP_ERROR_CHECK(tinyusb_driver_install(&usb));
    ESP_ERROR_CHECK(tinyusb_net_init(TINYUSB_USBDEV_0, &net));
#if USB_IDLE_CREDIT
    ESP_ERROR_CHECK(esp_register_freertos_idle_hook_for_cpu(usb_idle_hook, USB_TASK_CORE));
#endif
    frame_t *pending = NULL;
    bridge_pacer_t pacer;
    uint32_t pacing_session = tinyusb_net_session();
    bridge_pacer_init(&pacer, UPLOAD_LIMIT_KBPS, 2 * FRAME_SIZE, esp_timer_get_time());
    int64_t last_yield = esp_timer_get_time();
    int64_t last_loop = last_yield;
    for (;;) {
        if (pacing_session != tinyusb_net_session()) {
            pacing_session = tinyusb_net_session();
            bridge_pacer_init(&pacer, UPLOAD_LIMIT_KBPS, 2 * FRAME_SIZE, esp_timer_get_time());
        }
        // Block on TinyUSB's RTOS event queue when there is no frame we can send.
        // USB interrupts wake this immediately; a new Wi-Fi frame waits at most
        // the 1 ms timeout. Ready queued frames still take the nonblocking path.
        bool queued = pending || uxQueueMessagesWaiting(upstream.ready) != 0;
        bool rate_ready = !pending || bridge_pacer_delay_us(&pacer, esp_timer_get_time(), pending->len) == 0;
        bool can_send = queued && rate_ready && tud_ready() && tud_network_can_xmit(FRAME_SIZE);
        tud_task_ext(can_send ? 0 : 1, false);
        bool held = tinyusb_net_rx_pending();
        tinyusb_net_rx_poll(held && uxQueueMessagesWaiting(downstream.free) != 0);
        if (!pending && xQueueReceive(upstream.ready, &pending, 0) == pdTRUE) {
            metrics.pending_since_ms = (uint32_t)(esp_timer_get_time() / 1000);
            metrics.pending = true;
        }
        bool eligible = pending && pending->session == tinyusb_net_session() &&
                        tud_ready() && tud_network_can_xmit(pending->len);
        if (eligible && bridge_pacer_delay_us(&pacer, esp_timer_get_time(), pending->len)) {
            metrics.up_pace_waits++;
            eligible = false;
        }
        if (pending && (pending->session != tinyusb_net_session() || !tud_mounted() || eligible)) {
            if (eligible &&
                tinyusb_net_send(pending->data, pending->len, NULL) == ESP_OK) {
                bool credited = bridge_pacer_commit(&pacer, pending->len);
                configASSERT(credited);
                (void)credited;
                metrics.usb_tx++;
                metrics.up_bytes += pending->len;
            } else metrics.drop_usb++;
            configASSERT(xQueueSend(upstream.free, &pending, 0) == pdTRUE);
            pending = NULL;
            metrics.pending = false;
        }
        // Retain the same CDC identity and reboot access.
        uint8_t command;
        while (tud_cdc_n_available(0) && tud_cdc_n_read(0, &command, 1)) {
            if (command == 'r') esp_restart();
            if (command == '1') metrics_request_clock(80);
            if (command == '2') metrics_request_clock(160);
            if (command == '3') metrics_request_clock(240);
        }
        // Process multiple events per slice, then allow this core's idle task.
        // This removes the previous mandatory 1 ms delay after every frame.
        int64_t now = esp_timer_get_time();
        uint32_t gap = (uint32_t)(now - last_loop);
        if (gap > metrics.usb_gap_us) {
            metrics.usb_gap_us = gap;
            metrics.usb_gap_ms = (uint32_t)(now / 1000);
        }
        last_loop = now;
        if (now - last_yield >= 1000) {
            tinyusb_net_rx_stats_t rx;
            tinyusb_net_rx_stats(&rx);
            metrics.rx_hold_n = rx.held;
            metrics.rx_resumed = rx.resumed;
            metrics.rx_cancel = rx.cancelled;
            bool held_now = tinyusb_net_rx_pending();
            if (held_now && !metrics.rx_pending)
                metrics.rx_pending_since_ms = (uint32_t)(now / 1000);
            metrics.rx_pending = held_now;
            metrics.usb_session = tinyusb_net_session();
            metrics.usb_ready = tud_ready();
            metrics.usb_can_tx = tud_network_can_xmit(FRAME_SIZE);
            metrics_usb_poll();
            // Event waits may already have allowed this core's idle task to run.
            // Credit actual idle execution, not time spent processing events.
            // Busy loops still get the same forced one-tick yield as before.
#if USB_IDLE_CREDIT
            if (__atomic_exchange_n(&usb_idle_seen, false, __ATOMIC_RELAXED)) {
                metrics.idle_credits++;
            } else
#endif
            {
                metrics.forced_yields++;
                vTaskDelay(1);
#if USB_IDLE_CREDIT
                // Do not count idle from our own forced sleep a second time.
                __atomic_store_n(&usb_idle_seen, false, __ATOMIC_RELAXED);
#endif
            }
            last_yield = esp_timer_get_time();
        }
    }
}

static void station_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg;
    (void)base;
    if (id == WIFI_EVENT_AP_STACONNECTED) metrics.joins++;
    if (id == WIFI_EVENT_AP_STADISCONNECTED) {
        metrics.leaves++;
        metrics.leave_reason = ((wifi_event_ap_stadisconnected_t *)data)->reason;
    }
}

#if S3_LOCAL_ONLY_AP
static void printer_ap_up(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg; (void)base; (void)id; (void)data;
    esp_err_t started = esp_netif_dhcps_start(printer_ap);
    if (started != ESP_ERR_ESP_NETIF_DHCP_ALREADY_STARTED) ESP_ERROR_CHECK(started);
    ESP_ERROR_CHECK(esp_wifi_internal_reg_rxcb(WIFI_IF_AP, wifi_rx));
}
#endif
void app_main(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
#if S3_LOCAL_ONLY_AP
    ESP_ERROR_CHECK(esp_netif_init());
#endif
    ESP_ERROR_CHECK(esp_event_loop_create_default());
#if S3_LOCAL_ONLY_AP
    printer_ap = esp_netif_create_default_wifi_ap();
    configASSERT(printer_ap != NULL);
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_AP_START, printer_ap_up, NULL));
    esp_netif_ip_info_t ip = {0};
    IP4_ADDR(&ip.ip, 192, 168, 84, 1);
    IP4_ADDR(&ip.netmask, 255, 255, 255, 0);
    esp_err_t stopped = esp_netif_dhcps_stop(printer_ap);
    if (stopped != ESP_ERR_ESP_NETIF_DHCP_ALREADY_STOPPED) ESP_ERROR_CHECK(stopped);
    ESP_ERROR_CHECK(esp_netif_set_ip_info(printer_ap, &ip));
    dhcps_lease_t lease = {.enable = true};
    IP4_ADDR(&lease.start_ip, 192, 168, 84, 100);
    IP4_ADDR(&lease.end_ip, 192, 168, 84, 110);
    ESP_ERROR_CHECK(esp_netif_dhcps_option(printer_ap, ESP_NETIF_OP_SET, ESP_NETIF_REQUESTED_IP_ADDRESS, &lease, sizeof(lease)));
    dhcps_offer_t no_router = OFFER_START;
    ESP_ERROR_CHECK(esp_netif_dhcps_option(printer_ap, ESP_NETIF_OP_SET, ESP_NETIF_ROUTER_SOLICITATION_ADDRESS, &no_router, sizeof(no_router)));
#endif
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_AP_STACONNECTED, station_event, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_AP_STADISCONNECTED, station_event, NULL));
    path_init(&upstream, upstream_pool, UPSTREAM_FRAME_COUNT);
    path_init(&downstream, downstream_pool, DOWNSTREAM_FRAME_COUNT);
    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    uint32_t before_wifi = esp_get_free_heap_size();
    ESP_ERROR_CHECK(esp_wifi_init(&init));
    uint32_t after_init = esp_get_free_heap_size();
    metrics.wifi_init_bytes = (int32_t)before_wifi - (int32_t)after_init;
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
    ESP_ERROR_CHECK(esp_wifi_set_protocol(WIFI_IF_AP, AP_WIFI_PROTOCOL));
    wifi_config_t ap = { .ap = {
        .ssid = AP_SSID, .password = AP_PASSWORD, .channel = 6,
        .authmode = WIFI_AUTH_WPA2_PSK, .max_connection = AP_MAX_CLIENTS,
        .pmf_cfg = { .capable = true }
    }};
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &ap));
    ESP_ERROR_CHECK(esp_wifi_start());
    metrics.wifi_start_bytes = (int32_t)after_init - (int32_t)esp_get_free_heap_size();
#if !S3_LOCAL_ONLY_AP
    ESP_ERROR_CHECK(esp_wifi_internal_reg_rxcb(WIFI_IF_AP, wifi_rx));
#endif
    metrics_start(&metrics, upstream.ready, downstream.ready);
    configASSERT(xTaskCreatePinnedToCore(wifi_tx_task, "wifi_tx", 4096,
                                       NULL, 4, NULL, WIFI_TX_CORE) == pdPASS);
    configASSERT(xTaskCreatePinnedToCore(usb_task, "usb_bridge", 8192,
                                       NULL, 5, NULL, USB_TASK_CORE) == pdPASS);
}
