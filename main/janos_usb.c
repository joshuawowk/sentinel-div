/*
 * Companion link backend: USB-A host CDC-ACM. The companion's USB-serial bridge (e.g. a
 * CH343, VID 0x1A86) plugs into the Tab5's USB-A port; JanOS's console (UART0) is bridged to
 * it. This is the default link (the real bench rig), matching M5MonsterC5's USB path.
 *
 * Gotchas handled (from M5MonsterC5 bring-up):
 *  - The bridge comes up at 9600; send CDC SET_LINE_CODING 115200 8N1 on the comm interface.
 *  - The bulk-IN endpoint is small (64 B on a CH343); ESP-IDF rejects an IN transfer that is
 *    not a whole number of max packets, so CONFIG_IN_TRANSFER_BUFFER_SIZE is pinned to 64
 *    (sdkconfig.defaults) and the RX ring is a multiple of it.
 *
 * Opening a device cannot happen in the new-device callback (USB-host context), so the
 * callback only records the interfaces and a worker task does usbh_cdc_create + line coding.
 * A disconnect never deletes the handle under an in-flight read: reads register as in-flight
 * under a mutex and the worker waits for them to drain before deleting.
 */
#include "janos_priv.h"
#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "esp_log.h"
#include "usb/usb_host.h"
#include "usb/usb_helpers.h"
#include "iot_usbh_cdc.h"
#include "board.h"

static const char *TAG = "div-usb";

#define ESPRESSIF_VID   0x303A
#define RX_RING         4096        /* multiple of 64 */
#define TX_RING         2048

/* CDC class requests (USB CDC 1.2). */
#define CDC_REQTYPE_CLASS_ITF_OUT   0x21
#define CDC_SET_LINE_CODING         0x20

static SemaphoreHandle_t s_lock;
static usbh_cdc_handle_t s_handle;
static volatile bool s_ready;
static bool s_installed;
static bool s_dev_seen;
static bool s_want_delete;
static int s_inflight;
static uint16_t s_vid, s_pid;
static int s_comm_itf = -1;     /* CDC comm interface: takes SET_LINE_CODING */
static int s_data_itf;          /* CDC data interface: the bulk endpoints */
static char s_desc[48];

/* Parse descriptors to find the CDC comm + data interfaces (USB-host context: no open). */
static void on_new_dev(usb_device_handle_t usb_dev, void *user_data)
{
    (void)user_data;
    const usb_device_desc_t *dd = NULL;
    const usb_config_desc_t *cd = NULL;
    if (usb_host_get_device_descriptor(usb_dev, &dd) != ESP_OK || !dd ||
        usb_host_get_active_config_descriptor(usb_dev, &cd) != ESP_OK || !cd) {
        return;
    }
    int comm = -1, data = -1, first_bulk = -1;
    int off = 0;
    const usb_standard_desc_t *d = (const usb_standard_desc_t *)cd;
    while ((d = usb_parse_next_descriptor_of_type(d, cd->wTotalLength,
                                                  USB_B_DESCRIPTOR_TYPE_INTERFACE, &off))) {
        const usb_intf_desc_t *it = (const usb_intf_desc_t *)d;
        if (it->bInterfaceClass == USB_CLASS_COMM && it->bInterfaceSubClass == 0x02 && comm < 0) {
            comm = it->bInterfaceNumber;
        }
        if (it->bInterfaceClass == USB_CLASS_CDC_DATA && data < 0) {
            data = it->bInterfaceNumber;
        }
        if (first_bulk < 0) {
            int eoff = off;
            for (int i = 0; i < it->bNumEndpoints; i++) {
                int tmp = eoff;
                const usb_ep_desc_t *ep = usb_parse_endpoint_descriptor_by_index(it, i,
                                             cd->wTotalLength, &tmp);
                if (ep && USB_EP_DESC_GET_XFERTYPE(ep) == USB_TRANSFER_TYPE_BULK) {
                    first_bulk = it->bInterfaceNumber;
                }
            }
        }
    }

    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_vid = dd->idVendor;
    s_pid = dd->idProduct;
    s_comm_itf = comm;
    s_data_itf = (data >= 0) ? data : (first_bulk >= 0 ? first_bulk : 0);
    s_dev_seen = true;
    xSemaphoreGive(s_lock);
    ESP_LOGI(TAG, "device vid=0x%04X pid=0x%04X comm_itf=%d data_itf=%d", dd->idVendor,
             dd->idProduct, comm, s_data_itf);
}

static void on_disconnect(usbh_cdc_handle_t h, void *user_data)
{
    (void)h;
    (void)user_data;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_ready = false;
    s_want_delete = true;       /* the worker task does the actual delete */
    xSemaphoreGive(s_lock);
    ESP_LOGW(TAG, "companion USB disconnected");
}

static void set_line_coding(int comm_itf, uint16_t vid)
{
    if (comm_itf < 0 || vid == ESPRESSIF_VID) {
        return;     /* Espressif USB-Serial-JTAG STALLs these; nothing to set */
    }
    uint8_t want[7] = {
        0x00, 0xC2, 0x01, 0x00,     /* 115200 little-endian */
        0x00,                       /* 1 stop bit */
        0x00,                       /* no parity */
        0x08,                       /* 8 data bits */
    };
    esp_err_t e = usbh_cdc_send_custom_request(s_handle, CDC_REQTYPE_CLASS_ITF_OUT,
                                               CDC_SET_LINE_CODING, 0, (uint16_t)comm_itf,
                                               sizeof(want), want);
    ESP_LOGI(TAG, "SET_LINE_CODING 115200 8N1 itf=%d -> %s", comm_itf, esp_err_to_name(e));
}

static void usb_task(void *arg)
{
    (void)arg;
    /* Power USB-A VBUS now that the host is installed and its event loop is running, so the
     * companion's USB-serial bridge enumerates as a clean hot-plug. */
    board_set_usb_a_5v(true);
    for (;;) {
        xSemaphoreTake(s_lock, portMAX_DELAY);
        bool want_delete = s_want_delete;
        bool need_create = (!s_handle && s_dev_seen);
        int data_itf = s_data_itf, comm_itf = s_comm_itf;
        uint16_t vid = s_vid, pid = s_pid;
        xSemaphoreGive(s_lock);

        if (want_delete) {
            /* wait for in-flight reads/writes to finish, then delete */
            for (int i = 0; i < 20; i++) {
                xSemaphoreTake(s_lock, portMAX_DELAY);
                int inflight = s_inflight;
                xSemaphoreGive(s_lock);
                if (inflight == 0) {
                    break;
                }
                vTaskDelay(pdMS_TO_TICKS(20));
            }
            if (s_handle) {
                usbh_cdc_delete(s_handle);
            }
            xSemaphoreTake(s_lock, portMAX_DELAY);
            s_handle = NULL;
            s_want_delete = false;
            s_dev_seen = false;
            s_comm_itf = -1;
            xSemaphoreGive(s_lock);
        } else if (need_create) {
            usbh_cdc_device_config_t dc = {
                .vid = CDC_HOST_ANY_VID,
                .pid = CDC_HOST_ANY_PID,
                .itf_num = data_itf,
                .rx_buffer_size = RX_RING,
                .tx_buffer_size = TX_RING,
                .cbs = { .disconnect = on_disconnect },
            };
            usbh_cdc_handle_t h = NULL;
            esp_err_t e = usbh_cdc_create(&dc, &h);
            if (e == ESP_OK && h) {
                xSemaphoreTake(s_lock, portMAX_DELAY);
                s_handle = h;
                xSemaphoreGive(s_lock);
                set_line_coding(comm_itf, vid);
                snprintf(s_desc, sizeof(s_desc), "USB-CDC %04x:%04x itf=%d @115200",
                         vid, pid, data_itf);
                s_ready = true;
                ESP_LOGI(TAG, "companion USB link up: %s", s_desc);
            } else {
                ESP_LOGW(TAG, "usbh_cdc_create failed: %s (retrying)", esp_err_to_name(e));
                vTaskDelay(pdMS_TO_TICKS(500));
            }
        }
        vTaskDelay(pdMS_TO_TICKS(150));
    }
}

static esp_err_t usb_start(void)
{
    if (s_installed) {
        return ESP_OK;
    }
    if (!s_lock) {
        s_lock = xSemaphoreCreateMutex();
        if (!s_lock) {
            return ESP_ERR_NO_MEM;
        }
    }
    s_comm_itf = -1;
    strcpy(s_desc, "USB-CDC waiting for the companion");
    /* The Tab5's USB-A VBUS is gated by IO expander E2 P3 (USB5V_EN); Sentinel's board init
     * leaves it off (only a USB-stick turns it on). Power it before enumerating and let the
     * companion's USB-serial bridge come up. Turned off again in div_exit. */
    board_set_usb_a_5v(true);
    vTaskDelay(pdMS_TO_TICKS(500));
    usbh_cdc_driver_config_t cfg = {
        .task_stack_size = 4096,
        .task_priority = 5,
        .task_coreid = -1,
        .skip_init_usb_host_driver = false,     /* install the USB host for us */
        .new_dev_cb = on_new_dev,
    };
    esp_err_t err = usbh_cdc_driver_install(&cfg);
    if (err != ESP_OK) {
        return err;
    }
    if (xTaskCreate(usb_task, "div-usb", 4096, NULL, 5, NULL) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }
    s_installed = true;
    return ESP_OK;
}

static void usb_stop(void)
{
    /* Teardown happens at the imminent restart; nothing to do that is safe under a live
     * reader. (Matches janos_uart's contract that the facade never stops mid-use.) */
}

static int usb_read(void *buf, size_t sz, uint32_t to_ms)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    if (!s_ready || !s_handle) {
        xSemaphoreGive(s_lock);
        return -1;
    }
    usbh_cdc_handle_t h = s_handle;
    s_inflight++;
    xSemaphoreGive(s_lock);

    size_t len = sz;
    esp_err_t e = usbh_cdc_read_bytes(h, (uint8_t *)buf, &len, pdMS_TO_TICKS(to_ms));

    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_inflight--;
    xSemaphoreGive(s_lock);
    return (e == ESP_OK) ? (int)len : 0;
}

static void usb_write(const char *data, size_t n)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    if (!s_ready || !s_handle) {
        xSemaphoreGive(s_lock);
        return;
    }
    usbh_cdc_handle_t h = s_handle;
    s_inflight++;
    xSemaphoreGive(s_lock);

    usbh_cdc_write_bytes(h, (const uint8_t *)data, n, pdMS_TO_TICKS(200));

    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_inflight--;
    xSemaphoreGive(s_lock);
}

static void usb_flush(void)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    usbh_cdc_handle_t h = (s_ready) ? s_handle : NULL;
    xSemaphoreGive(s_lock);
    if (h) {
        usbh_cdc_flush_rx_buffer(h);
    }
}

static bool usb_ready(void)
{
    return s_ready;
}

static const char *usb_desc(void)
{
    return s_desc;
}

const janos_backend_t janos_usb_backend = {
    .name = "usb",
    .start = usb_start,
    .stop = usb_stop,
    .read = usb_read,
    .write = usb_write,
    .flush_input = usb_flush,
    .ready = usb_ready,
    .desc = usb_desc,
};
