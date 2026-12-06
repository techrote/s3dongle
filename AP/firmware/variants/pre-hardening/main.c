// SPDX-License-Identifier: Apache-2.0
// Minimal layer-2 AP/USB bridge. Windows supplies DHCP, DNS and NAT.
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "esp_event.h"
#include "esp_wifi.h"
#include "esp_private/wifi.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "nvs_flash.h"
#include "tinyusb.h"
#include "tinyusb_net.h"
#include "tusb.h"
#include "ap_credentials.h"
#include "metrics.h"
#include "bridge_config.h"
#include "esp_freertos_hooks.h"

#define FRAME_SIZE 1514
typedef struct { uint16_t len; uint8_t data[FRAME_SIZE]; } frame_t;
typedef struct { QueueHandle_t free, ready; } path_t;
static path_t upstream, downstream;
static frame_t upstream_pool[UPSTREAM_FRAME_COUNT];
static frame_t downstream_pool[DOWNSTREAM_FRAME_COUNT];
static bridge_metrics_t metrics;
#if USB_IDLE_CREDIT
static bool usb_idle_seen;
static bool usb_idle_hook(void)
{
    // Called by core 1's idle task. Returning true permits its normal sleep.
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
static esp_err_t enqueue(path_t *path, const void *data, uint16_t len)
{
    frame_t *frame;
    if (len < 14 || len > FRAME_SIZE) return ESP_ERR_INVALID_SIZE;
    if (xQueueReceive(path->free, &frame, 0) != pdTRUE) return ESP_ERR_NO_MEM;
    frame->len = len;
    memcpy(frame->data, data, len);
    if (xQueueSend(path->ready, &frame, 0) == pdTRUE) return ESP_OK;
    xQueueSend(path->free, &frame, 0);
    return ESP_ERR_NO_MEM;
}

static esp_err_t wifi_rx(void *buffer, uint16_t len, void *eb)
{
    metrics.wifi_rx++;
    esp_err_t err = enqueue(&upstream, buffer, len);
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
    metrics.usb_rx++;
    esp_err_t err = enqueue(&downstream, buffer, len);
    if (err != ESP_OK) {
        metrics.drop_down++;
        if (err == ESP_ERR_NO_MEM) metrics.down_pool++; else metrics.down_invalid++;
        uint32_t ms = (uint32_t)(esp_timer_get_time() / 1000);
        if (!metrics.down_first_ms) metrics.down_first_ms = ms;
        metrics.down_last_ms = ms;
    }
    return err;
}

static void wifi_tx_task(void *arg)
{
    (void)arg;
    frame_t *frame;
    for (;;) {
        if (xQueueReceive(downstream.ready, &frame, portMAX_DELAY) == pdTRUE) {
            esp_err_t err = esp_wifi_internal_tx(WIFI_IF_AP, frame->data, frame->len);
            if (err == ESP_OK) {
                metrics.wifi_tx++;
                metrics.down_bytes += frame->len;
            } else {
                metrics.wifi_error++;
                metrics.tx_code = (uint32_t)err;
                if (err == ESP_ERR_NO_MEM) metrics.tx_nomem++;
                if (err == ESP_ERR_WIFI_TX_DISALLOW) metrics.tx_disallow++;
                if (err == ESP_ERR_WIFI_POST) metrics.tx_post++;
                if (frame->data[0] & 1) metrics.tx_mcast++; else metrics.tx_ucast++;
                metrics.tx_type = ((uint32_t)frame->data[12] << 8) | frame->data[13];
                uint32_t ms = (uint32_t)(esp_timer_get_time() / 1000);
                if (!metrics.tx_first_ms) metrics.tx_first_ms = ms;
                metrics.tx_last_ms = ms;
            }
            configASSERT(xQueueSend(downstream.free, &frame, 0) == pdTRUE);
        }
    }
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
    // USB initialization here allocates USB interrupts on core 1.
    ESP_ERROR_CHECK(tinyusb_driver_install(&usb));
    ESP_ERROR_CHECK(tinyusb_net_init(TINYUSB_USBDEV_0, &net));
#if USB_IDLE_CREDIT
    ESP_ERROR_CHECK(esp_register_freertos_idle_hook_for_cpu(usb_idle_hook, 1));
#endif
    frame_t *pending = NULL;
    int64_t last_yield = esp_timer_get_time();
    int64_t last_loop = last_yield;
    for (;;) {
        // Block on TinyUSB's RTOS event queue when there is no frame we can send.
        // USB interrupts wake this immediately; a new Wi-Fi frame waits at most
        // the 1 ms timeout. Ready queued frames still take the nonblocking path.
        bool queued = pending || uxQueueMessagesWaiting(upstream.ready) != 0;
        bool can_send = queued && tud_ready() && tud_network_can_xmit(FRAME_SIZE);
        tud_task_ext(can_send ? 0 : 1, false);
        if (!pending && xQueueReceive(upstream.ready, &pending, 0) == pdTRUE) {
            metrics.pending_since_ms = (uint32_t)(esp_timer_get_time() / 1000);
            metrics.pending = true;
        }
        if (pending && (!tud_ready() || tud_network_can_xmit(pending->len))) {
            if (tud_ready() && tinyusb_net_send(pending->data, pending->len, NULL) == ESP_OK) {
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
        // Process multiple events per slice, then let core 1's idle task run.
        // This removes the previous mandatory 1 ms delay after every frame.
        int64_t now = esp_timer_get_time();
        uint32_t gap = (uint32_t)(now - last_loop);
        if (gap > metrics.usb_gap_us) {
            metrics.usb_gap_us = gap;
            metrics.usb_gap_ms = (uint32_t)(now / 1000);
        }
        last_loop = now;
        if (now - last_yield >= 1000) {
            metrics.usb_ready = tud_ready();
            metrics.usb_can_tx = tud_network_can_xmit(FRAME_SIZE);
            metrics_usb_poll();
            // Event waits may already have allowed core 1's idle task to run.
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

void app_main(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
    ESP_ERROR_CHECK(esp_event_loop_create_default());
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
    wifi_config_t ap = { .ap = {
        .ssid = AP_SSID, .password = AP_PASSWORD, .channel = 6,
        .authmode = WIFI_AUTH_WPA2_PSK, .max_connection = AP_MAX_CLIENTS,
        .pmf_cfg = { .capable = true }
    }};
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &ap));
    ESP_ERROR_CHECK(esp_wifi_start());
    metrics.wifi_start_bytes = (int32_t)after_init - (int32_t)esp_get_free_heap_size();
    ESP_ERROR_CHECK(esp_wifi_internal_reg_rxcb(WIFI_IF_AP, wifi_rx));
    metrics_start(&metrics, upstream.ready, downstream.ready);
    configASSERT(xTaskCreatePinnedToCore(wifi_tx_task, "wifi_tx", 4096,
                                       NULL, 4, NULL, WIFI_TX_CORE) == pdPASS);
    configASSERT(xTaskCreatePinnedToCore(usb_task, "usb_bridge", 8192,
                                       NULL, 5, NULL, 1) == pdPASS);
}
