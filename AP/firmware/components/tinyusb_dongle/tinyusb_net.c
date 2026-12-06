/*
 * SPDX-FileCopyrightText: 2023-2024 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "tinyusb_net.h"
#include "descriptors_control.h"
#include "usb_descriptors.h"
#include "device/usbd_pvt.h"
#include "esp_check.h"

#define MAC_ADDR_LEN 6

typedef struct packet {
    void *buffer;
    void *buff_free_arg;
    uint16_t len;
    esp_err_t result;
} packet_t;

struct tinyusb_net_handle {
    bool initialized;
    tusb_net_rx_cb_t rx_cb;
    tusb_net_free_tx_cb_t tx_buff_free_cb;
    tusb_net_init_cb_t init_cb;
    char mac_str[2 * MAC_ADDR_LEN + 1];
    void *ctx;
    packet_t packet_to_send;
};

static struct tinyusb_net_handle s_net_obj = { };
static const char *TAG = "tusb_net";
static uint32_t usb_session = 1;
static uint32_t rx_session;
static const uint8_t *rx_buffer;
static uint16_t rx_size;
static tinyusb_net_rx_stats_t rx_stats;

uint32_t tinyusb_net_session(void)
{
    return __atomic_load_n(&usb_session, __ATOMIC_ACQUIRE);
}

uint32_t tinyusb_net_rx_session(void)
{
    return rx_session;
}

void tinyusb_net_notify_reset(void)
{
    // The event hook can run in an ISR. Never touch a retained pointer here.
    __atomic_add_fetch(&usb_session, 1, __ATOMIC_RELEASE);
}

static void sync_rx_session(void)
{
    uint32_t current = tinyusb_net_session();
    if (rx_session != current) {
        if (rx_buffer) rx_stats.cancelled++;
        rx_buffer = NULL;
        rx_size = 0;
        rx_session = current;
    }
}

bool tinyusb_net_rx_pending(void)
{
    sync_rx_session();
    return rx_buffer != NULL;
}

void tinyusb_net_rx_stats(tinyusb_net_rx_stats_t *stats)
{
    sync_rx_session();
    *stats = rx_stats;
}

void tinyusb_net_rx_poll(bool can_accept)
{
    sync_rx_session();
    if (!rx_buffer || !can_accept || !tud_ready()) return;
    uint32_t session = rx_session;
    esp_err_t result = s_net_obj.rx_cb((void *)rx_buffer, rx_size, s_net_obj.ctx);
    if (session != tinyusb_net_session()) {
        sync_rx_session();
        return;
    }
    if (result == ESP_ERR_NO_MEM) return;
    rx_buffer = NULL;
    rx_size = 0;
    rx_stats.resumed++;
    tud_network_recv_renew();
}

esp_err_t tinyusb_net_send(void *buffer, uint16_t len, void *buff_free_arg)
{
    {
        /* if TinyUSB isn't ready, we must signal back to lwip that there is nothing we can do */
        if (!tud_ready()) {
            return ESP_ERR_INVALID_STATE;
        }

        /* if the network driver can accept another packet, we make it happen */
        if (tud_network_can_xmit(len)) {
            s_net_obj.packet_to_send.buffer = buffer;
            s_net_obj.packet_to_send.len = len;
            s_net_obj.packet_to_send.buff_free_arg = buff_free_arg;

            tud_network_xmit(&s_net_obj.packet_to_send, s_net_obj.packet_to_send.len);
            return ESP_OK;
        }

        /* The application owns TinyUSB event processing. Never recursively pump
         * or wait here: a busy endpoint is ordinary backpressure. */
        return ESP_ERR_TIMEOUT;
    }

    return ESP_OK;
}

esp_err_t tinyusb_net_init(tinyusb_usbdev_t usb_dev, const tinyusb_net_config_t *cfg)
{
    (void) usb_dev;

    ESP_RETURN_ON_FALSE(s_net_obj.initialized == false, ESP_ERR_INVALID_STATE, TAG, "TinyUSB Net class is already initialized");

    // the semaphore and event flags are initialized only if needed
    s_net_obj.rx_cb = cfg->on_recv_callback;
    s_net_obj.init_cb = cfg->on_init_callback;
    s_net_obj.tx_buff_free_cb = cfg->free_tx_buffer;
    s_net_obj.ctx = cfg->user_context;

    const uint8_t *mac = &cfg->mac_addr[0];
    snprintf(s_net_obj.mac_str, sizeof(s_net_obj.mac_str), "%02X%02X%02X%02X%02X%02X",
             mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    uint8_t mac_id = tusb_get_mac_string_id();
    // Pass it to Descriptor control module
    tinyusb_set_str_descriptor(s_net_obj.mac_str, mac_id);

    s_net_obj.initialized = true;

    return ESP_OK;
}

//--------------------------------------------------------------------+
// tinyusb callbacks
//--------------------------------------------------------------------+
bool tud_network_recv_cb(const uint8_t *src, uint16_t size)
{
    sync_rx_session();
    uint32_t session = rx_session;
    if (s_net_obj.rx_cb) {
        esp_err_t result = s_net_obj.rx_cb((void *)src, size, s_net_obj.ctx);
        if (session != tinyusb_net_session()) return true;
        if (result == ESP_ERR_NO_MEM) {
            // Returning true WITHOUT renewal retains the single RNDIS/ECM
            // RX buffer. Returning false would make TinyUSB renew it for us.
            rx_buffer = src;
            rx_size = size;
            rx_stats.held++;
            return true;
        }
    }
    tud_network_recv_renew();
    return true;
}

uint16_t tud_network_xmit_cb(uint8_t *dst, void *ref, uint16_t arg)
{
    packet_t *packet = ref;
    uint16_t len = arg;

    memcpy(dst, packet->buffer, packet->len);
    if (s_net_obj.tx_buff_free_cb) {
        s_net_obj.tx_buff_free_cb(packet->buff_free_arg, s_net_obj.ctx);
    }
    return len;
}

void tud_network_init_cb(void)
{
    bool retained = tinyusb_net_rx_pending();
    tinyusb_net_notify_reset();
    sync_rx_session();
    if (retained && tud_ready()) tud_network_recv_renew();
    if (s_net_obj.init_cb) {
        s_net_obj.init_cb(s_net_obj.ctx);
    }
}
