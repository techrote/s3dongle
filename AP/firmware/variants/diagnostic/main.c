// SPDX-License-Identifier: Apache-2.0
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <math.h>
#include "driver/temperature_sensor.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "esp_event.h"
#include "esp_wifi.h"
#include "esp_private/wifi.h"
#include "nvs_flash.h"
#include "tinyusb.h"
#include "tinyusb_net.h"
#include "tusb.h"
#include "ap_credentials.h"
#include "esp_timer.h"
#include "esp_system.h"

typedef struct { uint16_t len; uint8_t data[1518]; } frame_t;
static QueueHandle_t frames;
static QueueHandle_t to_wifi;
static volatile uint32_t wifi_received, usb_received, usb_sent, wifi_sent;
static volatile uint32_t wifi_rx_drop, usb_rx_drop, wifi_tx_error, loop_count;
static volatile float temperature_c = NAN, temperature_max_c = NAN;
static volatile esp_err_t temperature_error = ESP_ERR_INVALID_STATE;
extern volatile uint32_t s3_net_last_tx_len, s3_net_last_complete_len;
extern volatile uint32_t s3_net_submit_fail, s3_net_in_complete;

static void temperature_task(void *arg)
{
    (void)arg;
    temperature_sensor_handle_t sensor = NULL;
    bool high_range = false;
    temperature_sensor_config_t config = TEMPERATURE_SENSOR_CONFIG_DEFAULT(20, 100);
    esp_err_t err = temperature_sensor_install(&config, &sensor);
    if (err == ESP_OK) err = temperature_sensor_enable(sensor);
    if (err != ESP_OK) {
        temperature_error = err;
        if (sensor) temperature_sensor_uninstall(sensor);
        vTaskDelete(NULL);
        return;
    }
    for (;;) {
        float value = NAN;
        err = temperature_sensor_get_celsius(sensor, &value);
        temperature_error = err;
        temperature_c = err == ESP_OK ? value : NAN;
        if (err == ESP_OK && (isnan(temperature_max_c) || value > temperature_max_c)) {
            temperature_max_c = value;
        }
        // Overlapping ranges preserve readings as the die warms past 100 C.
        if ((!high_range && (err != ESP_OK || value > 90)) ||
            (high_range && (err != ESP_OK || value < 60))) {
            high_range = !high_range;
            temperature_sensor_disable(sensor);
            temperature_sensor_uninstall(sensor);
            sensor = NULL;
            config.range_min = high_range ? 50 : 20;
            config.range_max = high_range ? 125 : 100;
            err = temperature_sensor_install(&config, &sensor);
            if (err == ESP_OK) err = temperature_sensor_enable(sensor);
            if (err != ESP_OK) {
                temperature_c = NAN;
                temperature_error = err;
                if (sensor) temperature_sensor_uninstall(sensor);
                vTaskDelete(NULL);
                return;
            }
        }
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
// TinyUSB's RNDIS OID replies read this symbol directly.
uint8_t tud_network_mac_address[6];

// Wi-Fi buffers belong to the driver. Copy before returning and never wait here.
static esp_err_t wifi_rx(void *buffer, uint16_t len, void *eb)
{
    wifi_received++;
    if (len <= sizeof(((frame_t *)0)->data)) {
        frame_t *f = malloc(sizeof(*f));
        if (f) {
            f->len = len;
            memcpy(f->data, buffer, len);
            if (xQueueSend(frames, &f, 0) != pdTRUE) { free(f); wifi_rx_drop++; }
        } else wifi_rx_drop++;
    }
    esp_wifi_internal_free_rx_buffer(eb);
    return ESP_OK;
}

static esp_err_t usb_rx(void *buffer, uint16_t len, void *ctx)
{
    (void)ctx;
    usb_received++;
    // TinyUSB owns buffer. Copy it and return immediately, including on overload.
    if (len < 14 || len > sizeof(((frame_t *)0)->data)) return ESP_ERR_INVALID_SIZE;
    frame_t *f = malloc(sizeof(*f));
    if (!f) { usb_rx_drop++; return ESP_ERR_NO_MEM; }
    f->len = len;
    memcpy(f->data, buffer, len);
    if (xQueueSend(to_wifi, &f, 0) != pdTRUE) {
        free(f); usb_rx_drop++; return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

static void usb_task(void *arg);
static void wifi_tx_task(void *arg)
{
    (void)arg;
    frame_t *f;
    for (;;) {
        if (xQueueReceive(to_wifi, &f, portMAX_DELAY) == pdTRUE) {
            if (esp_wifi_internal_tx(WIFI_IF_AP, f->data, f->len) == ESP_OK) wifi_sent++;
            else wifi_tx_error++;
            free(f);
        }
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
    configASSERT(xTaskCreate(temperature_task, "temperature", 3072, NULL, 1, NULL) == pdPASS);
    frames = xQueueCreate(24, sizeof(frame_t *));
    to_wifi = xQueueCreate(24, sizeof(frame_t *));
    configASSERT(frames && to_wifi);
    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
    wifi_config_t ap = { .ap = {
        .ssid = AP_SSID, .password = AP_PASSWORD,
        .channel = 6, .authmode = WIFI_AUTH_WPA2_PSK,
        .max_connection = 4, .pmf_cfg = { .capable = true }
    }};
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &ap));
    ESP_ERROR_CHECK(esp_wifi_start());
    ESP_ERROR_CHECK(esp_wifi_internal_reg_rxcb(WIFI_IF_AP, wifi_rx));
    configASSERT(xTaskCreate(wifi_tx_task, "wifi_tx", 4096, NULL, 4, NULL) == pdPASS);
    configASSERT(xTaskCreate(usb_task, "usb_bridge", 8192, NULL, 5, NULL) == pdPASS);
}

static void usb_task(void *arg)
{
    (void)arg;
    // No lwIP interface: Ethernet frames, including DHCP, cross the USB bridge.
    tinyusb_net_config_t net = { .on_recv_callback = usb_rx };
    ESP_ERROR_CHECK(esp_wifi_get_mac(WIFI_IF_AP, net.mac_addr));
    net.mac_addr[0] = (net.mac_addr[0] | 2) & 0xfe;
    net.mac_addr[5] ^= 0x80;
    memcpy(tud_network_mac_address, net.mac_addr, sizeof(tud_network_mac_address));
    const tinyusb_config_t usb = { .external_phy = false };
    ESP_ERROR_CHECK(tinyusb_driver_install(&usb));
    ESP_ERROR_CHECK(tinyusb_net_init(TINYUSB_USBDEV_0, &net));
    // One task owns TinyUSB; no concurrent tud_task calls or borrowed TX buffers.
    frame_t *pending = NULL;
    int64_t last_report = 0, pending_since = 0;
    for (;;) {
        loop_count++;
        tud_task_ext(0, false);
        if (!pending && xQueueReceive(frames, &pending, 0) == pdTRUE) pending_since = esp_timer_get_time();
        if (pending) {
            if (!tud_ready()) { free(pending); pending = NULL; }
            else if (tud_network_can_xmit(pending->len)) {
                tinyusb_net_send(pending->data, pending->len, NULL);
                usb_sent++;
                free(pending);
                pending = NULL;
            }
        }
        if (tud_cdc_n_available(0)) {
            uint8_t command;
            while (tud_cdc_n_read(0, &command, 1)) {
                if (command == 'r') esp_restart();
            }
        }
        int64_t now = esp_timer_get_time();
        if (now - last_report >= 1000000) {
            last_report = now;
            if (tud_cdc_n_connected(0)) {
                char line[384];
                int n = snprintf(line, sizeof(line),
                    "ms=%lld temp_c=%.1f temp_max_c=%.1f temp_err=0x%x heap=%lu wifi_rx=%lu usb_tx=%lu usb_rx=%lu wifi_tx=%lu drop_w=%lu drop_u=%lu txerr=%lu q_up=%u q_down=%u ready=%d can_tx=%d pending_ms=%lld loops=%lu net_len=%lu net_done_len=%lu net_done=%lu net_fail=%lu\r\n",
                    (long long)(now / 1000), (double)temperature_c,
                    (double)temperature_max_c, (unsigned)temperature_error,
                    (unsigned long)esp_get_free_heap_size(),
                    (unsigned long)wifi_received, (unsigned long)usb_sent,
                    (unsigned long)usb_received, (unsigned long)wifi_sent,
                    (unsigned long)wifi_rx_drop, (unsigned long)usb_rx_drop,
                    (unsigned long)wifi_tx_error, (unsigned)uxQueueMessagesWaiting(frames),
                    (unsigned)uxQueueMessagesWaiting(to_wifi), tud_ready(),
                    tud_network_can_xmit(1514),
                    (long long)(pending ? (now - pending_since) / 1000 : 0),
                    (unsigned long)loop_count, (unsigned long)s3_net_last_tx_len,
                    (unsigned long)s3_net_last_complete_len, (unsigned long)s3_net_in_complete,
                    (unsigned long)s3_net_submit_fail);
                if (n > 0 && (size_t)n < sizeof(line) && tud_cdc_n_write_available(0) >= (uint32_t)n) {
                    tud_cdc_n_write(0, line, n);
                    tud_cdc_n_write_flush(0);
                }
            }
        }
        vTaskDelay(1);
    }
}
