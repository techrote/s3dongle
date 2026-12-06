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

typedef struct { uint16_t len; char text[512]; } report_t;
static QueueHandle_t reports, up_queue, down_queue;
static QueueHandle_t clock_requests;
static bridge_metrics_t *stats;
static volatile bool report_ready;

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
    TickType_t wake = xTaskGetTickCount();
    for (;;) {
        uint32_t mhz;
        if (xQueueReceive(clock_requests, &mhz, 0) == pdTRUE) clock_error = set_fixed_clock(mhz);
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
        if (n > 0 && (size_t)n < sizeof(report.text)) {
            report.len = n;
            xQueueOverwrite(reports, &report); // One latest report; no backlog.
            __atomic_store_n(&report_ready, true, __ATOMIC_RELEASE);
        }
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
        vTaskDelayUntil(&wake, pdMS_TO_TICKS(1000));
    }
}

void metrics_start(bridge_metrics_t *counters, QueueHandle_t up, QueueHandle_t down)
{
    stats = counters;
    up_queue = up;
    down_queue = down;
    reports = xQueueCreate(1, sizeof(report_t));
    clock_requests = xQueueCreate(1, sizeof(uint32_t));
    configASSERT(reports && clock_requests);
    configASSERT(xTaskCreatePinnedToCore(sample_task, "metrics", 4096,
                                       NULL, 1, NULL, 0) == pdPASS);
}

void metrics_usb_poll(void)
{
    if (!tud_cdc_n_connected(0)) return;
    if (!__atomic_exchange_n(&report_ready, false, __ATOMIC_ACQ_REL)) return;
    report_t report;
    if (xQueueReceive(reports, &report, 0) == pdTRUE) {
        // Losing a telemetry sample is preferable to waiting in the USB path.
        if (tud_cdc_n_write_available(0) >= report.len) {
            tud_cdc_n_write(0, report.text, report.len);
            tud_cdc_n_write_flush(0);
        }
    }
}
