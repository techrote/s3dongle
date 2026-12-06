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
#include "bridge_net.h"
#include "tinyusb_default_config.h"
#include "device/usbd_pvt.h"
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
_Static_assert(CFG_TUD_DWC2_DMA_ENABLE == 1, "DMA is mandatory for this trial");
_Static_assert(CFG_TUD_DWC2_SLAVE_ENABLE == 0, "Slave-mode fallback is disabled");
_Static_assert(CFG_TUD_ECM_RNDIS == 1 && CFG_TUD_NCM == 0, "Keep RNDIS");
typedef struct { uint32_t session; uint16_t len; uint8_t data[FRAME_SIZE]; } frame_t;
typedef struct { QueueHandle_t free, ready; } path_t;
static path_t upstream, downstream;
static frame_t upstream_pool[UPSTREAM_FRAME_COUNT];
static frame_t downstream_pool[DOWNSTREAM_FRAME_COUNT];
static bridge_metrics_t metrics;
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

// Preserve the existing RNDIS interface/endpoint order and USB identity.
static const tusb_desc_device_t device_descriptor = {
    .bLength=sizeof(tusb_desc_device_t), .bDescriptorType=TUSB_DESC_DEVICE,
    .bcdUSB=0x0200, .bDeviceClass=TUSB_CLASS_MISC,
    .bDeviceSubClass=MISC_SUBCLASS_COMMON, .bDeviceProtocol=MISC_PROTOCOL_IAD,
    .bMaxPacketSize0=64, .idVendor=0x303a, .idProduct=0x4011,
    .bcdDevice=0x0100, .iManufacturer=1, .iProduct=2, .iSerialNumber=3,
    .bNumConfigurations=1
};
static const uint8_t configuration_descriptor[] = {
    TUD_CONFIG_DESCRIPTOR(1,4,0,TUD_CONFIG_DESC_LEN+TUD_RNDIS_DESC_LEN+TUD_CDC_DESC_LEN,
                          TUSB_DESC_CONFIG_ATT_REMOTE_WAKEUP,100),
    TUD_RNDIS_DESCRIPTOR(0,5,0x81,8,0x02,0x82,64),
    TUD_CDC_DESCRIPTOR(2,4,0x83,8,0x04,0x84,64)
};
static const char *strings[] = { (const char[]){9,4}, "S3Dongle",
    "S3 WiFi AP USB Ethernet", "S3LAB1C2904BED4F4", "TinyUSB CDC", "USB net" };
static QueueHandle_t down_free_queue;
static TaskHandle_t bridge_task_handle;
// This callback runs only in Espressif's USB task. Never wait here.
static void usb_service(void *arg)
{
    (void)arg;
    static int64_t last_service;
    int64_t now=esp_timer_get_time();
    if (last_service && (uint32_t)(now-last_service)>metrics.usb_gap_us) {
        metrics.usb_gap_us=(uint32_t)(now-last_service);
        metrics.usb_gap_ms=(uint32_t)(now/1000);
    }
    last_service=now;
    tinyusb_net_rx_poll(uxQueueMessagesWaiting(down_free_queue) != 0);
    tinyusb_net_rx_stats_t rx;
    tinyusb_net_rx_stats(&rx);
    metrics.rx_hold_n=rx.held; metrics.rx_resumed=rx.resumed; metrics.rx_cancel=rx.cancelled;
    uint32_t ms=(uint32_t)(esp_timer_get_time()/1000);
    bool held=tinyusb_net_rx_pending();
    if (held && !metrics.rx_pending) metrics.rx_pending_since_ms=ms;
    metrics.rx_pending=held;
    metrics.usb_session=tinyusb_net_session();
    metrics.usb_ready=tud_ready();
    metrics.usb_can_tx=tud_network_can_xmit(FRAME_SIZE);
    uint8_t command;
    while(tud_cdc_n_available(0) && tud_cdc_n_read(0,&command,1)) {
        if(command=='r') esp_restart();
        if(command=='1') metrics_request_clock(80);
        if(command=='2') metrics_request_clock(160);
        if(command=='3') metrics_request_clock(240);
    }
    metrics_usb_poll();
    xTaskNotifyGive(bridge_task_handle);
}
static void usb_task(void *arg)
{
    (void)arg;
    bridge_task_handle=xTaskGetCurrentTaskHandle();
    down_free_queue=downstream.free;
    tinyusb_net_config_t net={ .on_recv_callback=usb_rx };
    ESP_ERROR_CHECK(esp_wifi_get_mac(WIFI_IF_AP,net.mac_addr));
    net.mac_addr[0]=(net.mac_addr[0]|2)&0xfe; net.mac_addr[5]^=0x80;
    memcpy(tud_network_mac_address,net.mac_addr,6);
    // Initialize callbacks before USB can enumerate.
    ESP_ERROR_CHECK(tinyusb_net_init(&net));
    tinyusb_config_t usb=TINYUSB_DEFAULT_CONFIG();
    usb.task.xCoreID=USB_TASK_CORE;
    usb.descriptor.device=&device_descriptor;
    usb.descriptor.full_speed_config=configuration_descriptor;
    usb.descriptor.string=strings;
    usb.descriptor.string_count=sizeof(strings)/sizeof(strings[0]);
    ESP_ERROR_CHECK(tinyusb_driver_install(&usb));
    frame_t *pending=NULL;
    for(;;) {
        // Deferred service is serialized with USB class callbacks. Wait for it
        // before reusing the notification; only one service request is in flight.
        usbd_defer_func(usb_service,NULL,false);
        ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
        if(!pending && xQueueReceive(upstream.ready,&pending,pdMS_TO_TICKS(1))==pdTRUE) {
            metrics.pending=true;
            metrics.pending_since_ms=(uint32_t)(esp_timer_get_time()/1000);
        }
        if(pending) {
            if(pending->session!=tinyusb_net_session() || !tud_mounted()) {
                metrics.drop_usb++;
                xQueueSend(upstream.free,&pending,0); pending=NULL; metrics.pending=false;
            } else {
                // A single sender uses Espressif's deferred synchronous API.
                // ESP_FAIL means endpoint busy: retain this frame and retry.
                esp_err_t err=tinyusb_net_send_sync(pending->data,pending->len,NULL,portMAX_DELAY);
                if(err==ESP_OK) {
                    metrics.usb_tx++; metrics.up_bytes+=pending->len;
                    xQueueSend(upstream.free,&pending,0); pending=NULL; metrics.pending=false;
                } else if(err!=ESP_FAIL && err!=ESP_ERR_TIMEOUT) {
                    metrics.drop_usb++;
                    xQueueSend(upstream.free,&pending,0); pending=NULL; metrics.pending=false;
                } else vTaskDelay(1);
            }
        }
        // The stock USB task blocks on events; this worker sleeps when idle
        // and never calls tud_task or spins waiting for endpoint capacity.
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
    ESP_ERROR_CHECK(esp_wifi_set_protocol(WIFI_IF_AP, AP_WIFI_PROTOCOL));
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
                                       NULL, 4, NULL, USB_TASK_CORE) == pdPASS);
}
