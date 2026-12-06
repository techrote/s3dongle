// SPDX-License-Identifier: Apache-2.0
#include <stdio.h>
#include <math.h>
#include "metrics.h"
#include "bridge_config.h"
#include "driver/temperature_sensor.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "esp_pm.h"
#include "esp_private/esp_clk.h"
#include "tusb.h"
#include "esp_heap_caps.h"
#include "esp_wifi.h"
#include "driver/gpio.h"
#include "clock_button.h"

typedef struct { uint16_t len; char text[512]; } report_t;
static QueueHandle_t reports[4], up_queue, down_queue;
static QueueHandle_t clock_requests;
static bridge_metrics_t *stats;
static uint32_t report_mask;
static uint32_t alloc_fail, alloc_size, alloc_caps;

static void allocation_failed(size_t size, uint32_t caps, const char *name)
{
    (void)name;
    // Allocator callbacks may run on either core; never allocate/log/wait here.
    __atomic_store_n(&alloc_size, (uint32_t)size, __ATOMIC_RELAXED);
    __atomic_store_n(&alloc_caps, caps, __ATOMIC_RELAXED);
    __atomic_fetch_add(&alloc_fail, 1, __ATOMIC_RELAXED);
}

static void publish(unsigned kind, report_t *report, int length)
{
    if (length > 0 && (size_t)length < sizeof(report->text)) {
        report->len = length;
        xQueueOverwrite(reports[kind], report);
        __atomic_fetch_or(&report_mask, 1U << kind, __ATOMIC_RELEASE);
    }
}

static esp_err_t set_fixed_clock(uint32_t mhz)
{
    esp_pm_config_t config = {
        .max_freq_mhz = mhz, .min_freq_mhz = mhz, .light_sleep_enable = false
    };
    return esp_pm_configure(&config);
}

void metrics_request_clock(uint32_t mhz)
{
    if (mhz == 80 || mhz == 160 || mhz == 240) xQueueOverwrite(clock_requests, &mhz);
}

static void sample_task(void *arg)
{
    (void)arg;
    esp_err_t clock_error = set_fixed_clock(CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ);
    temperature_sensor_handle_t sensor = NULL;
    temperature_sensor_config_t config = TEMPERATURE_SENSOR_CONFIG_DEFAULT(20, 100);
    esp_err_t sensor_error = temperature_sensor_install(&config, &sensor);
    if (sensor_error == ESP_OK) sensor_error = temperature_sensor_enable(sensor);
    float peak = NAN;
    bool high_range = false;
    unsigned divider = 0, up_high = 0, down_high = 0;
    uint32_t free_low = UINT32_MAX;
    TickType_t wake = xTaskGetTickCount();
#if BOOT_CLOCK_BUTTON
    const gpio_config_t button_config = {
        .pin_bit_mask = 1ULL << GPIO_NUM_0, .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE, .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    ESP_ERROR_CHECK(gpio_config(&button_config));
    clock_button_t button;
    uint32_t button_presses = 0;
    clock_button_init(&button, gpio_get_level(GPIO_NUM_0) == 0,
                      (uint32_t)(esp_timer_get_time() / 1000));
#endif
    for (;;) {
#if BOOT_CLOCK_BUTTON
        if (clock_button_poll(&button, gpio_get_level(GPIO_NUM_0) == 0,
                              (uint32_t)(esp_timer_get_time() / 1000))) {
            metrics_request_clock(clock_button_next_mhz(esp_clk_cpu_freq() / 1000000));
            button_presses++;
        }
#endif
        uint32_t mhz;
        if (xQueueReceive(clock_requests, &mhz, 0) == pdTRUE) clock_error = set_fixed_clock(mhz);
        // Cheap aggregate observations at 50 Hz; formatting/sensor/heap walk 1 Hz.
        uint32_t free_now = esp_get_free_heap_size();
        if (free_now < free_low) free_low = free_now;
        unsigned up_now = uxQueueMessagesWaiting(up_queue);
        unsigned down_now = uxQueueMessagesWaiting(down_queue);
        if (up_now > up_high) up_high = up_now;
        if (down_now > down_high) down_high = down_now;
        if (++divider < 50) {
            vTaskDelayUntil(&wake, pdMS_TO_TICKS(20));
            continue;
        }
        divider = 0;
        float value = NAN;
        esp_err_t err = sensor_error;
        if (err == ESP_OK) err = temperature_sensor_get_celsius(sensor, &value);
        if (err != ESP_OK) value = NAN;
        if (!isnan(value) && (isnan(peak) || value > peak)) peak = value;
        uint32_t ms = (uint32_t)(esp_timer_get_time() / 1000);
        uint32_t pending_ms = stats->pending ? ms - stats->pending_since_ms : 0;
        report_t report;
        int n = snprintf(report.text, sizeof(report.text),
            "ms=%lu cpu_mhz=%lu usb_wait_ms=1 clk_err=0x%x temp_c=%.1f temp_max_c=%.1f temp_err=0x%x heap=%lu wifi_rx=%lu usb_tx=%lu usb_rx=%lu wifi_tx=%lu drop_up=%lu drop_down=%lu drop_usb=%lu wifi_err=%lu up_bytes=%lu down_bytes=%lu q_up=%u q_down=%u pending_ms=%lu ready=%d can_tx=%d cap_up=%u cap_down=%u sched=%u idle_n=%lu yield_n=%lu heap_min=%lu\r\n",
            (unsigned long)ms, (unsigned long)(esp_clk_cpu_freq() / 1000000),
            (unsigned)clock_error, (double)value, (double)peak, (unsigned)err,
            (unsigned long)esp_get_free_heap_size(),
            (unsigned long)stats->wifi_rx, (unsigned long)stats->usb_tx,
            (unsigned long)stats->usb_rx, (unsigned long)stats->wifi_tx,
            (unsigned long)stats->drop_up, (unsigned long)stats->drop_down,
            (unsigned long)stats->drop_usb,
            (unsigned long)stats->wifi_error, (unsigned long)stats->up_bytes,
            (unsigned long)stats->down_bytes,
            (unsigned)uxQueueMessagesWaiting(up_queue),
            (unsigned)uxQueueMessagesWaiting(down_queue),
            (unsigned long)pending_ms, stats->usb_ready, stats->usb_can_tx,
            (unsigned)UPSTREAM_FRAME_COUNT, (unsigned)DOWNSTREAM_FRAME_COUNT,
            (unsigned)USB_IDLE_CREDIT, (unsigned long)stats->idle_credits,
            (unsigned long)stats->forced_yields,
            (unsigned long)esp_get_minimum_free_heap_size());
        publish(0, &report, n);
        n = snprintf(report.text, sizeof(report.text),
            "diag=1 ms=%lu free_lo=%lu block=%lu int_free=%lu alloc_fail=%lu alloc_size=%lu alloc_caps=0x%lx q_up_hi=%u q_down_hi=%u usb_gap_us=%lu usb_gap_ms=%lu sample_ms=20 wifi_init_b=%ld wifi_start_b=%ld\r\n",
            (unsigned long)ms, (unsigned long)free_low,
            (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
            (unsigned long)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
            (unsigned long)__atomic_load_n(&alloc_fail, __ATOMIC_RELAXED),
            (unsigned long)__atomic_load_n(&alloc_size, __ATOMIC_RELAXED),
            (unsigned long)__atomic_load_n(&alloc_caps, __ATOMIC_RELAXED),
            up_high, down_high, (unsigned long)stats->usb_gap_us,
            (unsigned long)stats->usb_gap_ms, (long)stats->wifi_init_bytes, (long)stats->wifi_start_bytes);
        publish(1, &report, n);
        free_low = UINT32_MAX;
        up_high = down_high = 0;
        wifi_sta_list_t stations;
        esp_err_t sta_error = esp_wifi_ap_get_sta_list(&stations);
        unsigned clients = sta_error == ESP_OK ? stations.num : 0;
        int rssi = clients ? stations.sta[0].rssi : 0;
        n = snprintf(report.text, sizeof(report.text),
            "diag=2 ms=%lu tx_code=0x%lx tx_nomem=%lu tx_disallow=%lu tx_post=%lu tx_mc=%lu tx_uc=%lu tx_type=0x%lx tx_first=%lu tx_last=%lu up_pool=%lu up_bad=%lu up_first=%lu up_last=%lu down_pool=%lu down_bad=%lu joins=%lu leaves=%lu reason=%lu clients=%u rssi=%d sta_err=0x%x max_clients=%u tx_core=%u\r\n",
            (unsigned long)ms, (unsigned long)stats->tx_code,
            (unsigned long)stats->tx_nomem, (unsigned long)stats->tx_disallow,
            (unsigned long)stats->tx_post, (unsigned long)stats->tx_mcast,
            (unsigned long)stats->tx_ucast, (unsigned long)stats->tx_type,
            (unsigned long)stats->tx_first_ms, (unsigned long)stats->tx_last_ms,
            (unsigned long)stats->up_pool, (unsigned long)stats->up_invalid,
            (unsigned long)stats->up_first_ms, (unsigned long)stats->up_last_ms,
            (unsigned long)stats->down_pool, (unsigned long)stats->down_invalid,
            (unsigned long)stats->joins, (unsigned long)stats->leaves,
            (unsigned long)stats->leave_reason, clients, rssi, (unsigned)sta_error, (unsigned)AP_MAX_CLIENTS, (unsigned)WIFI_TX_CORE);
        publish(2, &report, n);
        n = snprintf(report.text, sizeof(report.text),
            "diag=3 ms=%lu retry_n=%lu recovered=%lu tx_drop=%lu tx_timeout=%lu tx_cancel=%lu rx_hold_n=%lu rx_resume=%lu rx_cancel=%lu rx_hold_ms=%lu usb_session=%lu usb_dma=%u usb_slave=%u flow=1 up_limit_kbps=%u down_limit_kbps=%u up_pace_waits=%lu down_pace_waits=%lu usb_core=%u wifi_core=%u wifi_proto=%u boot_clock=%u boot_n=%lu\r\n",
            (unsigned long)ms, (unsigned long)stats->tx_retry_n,
            (unsigned long)stats->tx_recovered, (unsigned long)stats->tx_dropped,
            (unsigned long)stats->tx_timeout, (unsigned long)stats->tx_cancel,
            (unsigned long)stats->rx_hold_n, (unsigned long)stats->rx_resumed,
            (unsigned long)stats->rx_cancel,
            (unsigned long)(stats->rx_pending ? ms - stats->rx_pending_since_ms : 0),
            (unsigned long)stats->usb_session,
            (unsigned)CFG_TUD_DWC2_DMA_ENABLE, (unsigned)CFG_TUD_DWC2_SLAVE_ENABLE,
            (unsigned)UPLOAD_LIMIT_KBPS, (unsigned)DOWNLOAD_LIMIT_KBPS,
            (unsigned long)stats->up_pace_waits, (unsigned long)stats->down_pace_waits,
            (unsigned)USB_TASK_CORE, (unsigned)WIFI_TASK_CORE_ID,
            (unsigned)AP_WIFI_PROTOCOL, (unsigned)BOOT_CLOCK_BUTTON,
#if BOOT_CLOCK_BUTTON
            (unsigned long)button_presses
#else
            0UL
#endif
            );
        publish(3, &report, n);
        // Change ranges only outside the USB task, with overlap/hysteresis.
        if (sensor_error == ESP_OK &&
            ((!high_range && (err != ESP_OK || value > 90)) ||
             (high_range && (err != ESP_OK || value < 60)))) {
            high_range = !high_range;
            temperature_sensor_disable(sensor);
            temperature_sensor_uninstall(sensor);
            sensor = NULL;
            config.range_min = high_range ? 50 : 20;
            config.range_max = high_range ? 125 : 100;
            sensor_error = temperature_sensor_install(&config, &sensor);
            if (sensor_error == ESP_OK) sensor_error = temperature_sensor_enable(sensor);
        }
        vTaskDelayUntil(&wake, pdMS_TO_TICKS(20));
    }
}

void metrics_start(bridge_metrics_t *counters, QueueHandle_t up, QueueHandle_t down)
{
    stats = counters;
    up_queue = up;
    down_queue = down;
    for (unsigned i = 0; i < 4; i++) {
        reports[i] = xQueueCreate(1, sizeof(report_t));
        configASSERT(reports[i]);
    }
    clock_requests = xQueueCreate(1, sizeof(uint32_t));
    configASSERT(clock_requests);
    ESP_ERROR_CHECK(heap_caps_register_failed_alloc_callback(allocation_failed));
    configASSERT(xTaskCreatePinnedToCore(sample_task, "metrics", 6144,
                                       NULL, 1, NULL, 0) == pdPASS);
}

void metrics_usb_poll(void)
{
    if (!tud_cdc_n_connected(0)) return;
    if (!__atomic_load_n(&report_mask, __ATOMIC_ACQUIRE)) return;
    if (tud_cdc_n_write_available(0) < 512) return;
    static unsigned next;
    report_t report;
    for (unsigned i = 0; i < 4; i++) {
        unsigned kind = next;
        next = (next + 1) % 4;
        uint32_t bit = 1U << kind;
        if (!(__atomic_fetch_and(&report_mask, ~bit, __ATOMIC_ACQ_REL) & bit)) continue;
        if (xQueueReceive(reports[kind], &report, 0) == pdTRUE) {
            tud_cdc_n_write(0, report.text, report.len);
            tud_cdc_n_write_flush(0);
        }
        break; // At most one preformatted line per poll; no serial waits.
    }
}
