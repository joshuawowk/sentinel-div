/* Companion link facade over a transport backend (USB-CDC or UART). See janos.h / janos_priv.h. */
#include "janos.h"
#include "janos_priv.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "esp_timer.h"
#include "esp_log.h"
#include "sapp_settings.h"

static const char *TAG = "div-janos";

static const janos_backend_t *s_backend;
static SemaphoreHandle_t s_tx_lock;

static portMUX_TYPE s_rx_mux = portMUX_INITIALIZER_UNLOCKED;
static int64_t s_last_rx_us;    /* 0 = never */

/* RX stream ownership. There is one companion RX byte stream and exactly one consumer may
 * read it at a time: a screen's reader task (long-lived while a tool is open), the console
 * `comp` command (brief), or the presence heartbeat (brief). All three serialise on this
 * mutex; s_reader_held is set while a *screen* reader owns it, so `comp` can refuse fast with
 * a precise message rather than waiting out a long-lived reader. */
static SemaphoreHandle_t s_rx_arb;
static volatile bool s_reader_held;
static TaskHandle_t s_hb_task;      /* presence heartbeat */

/* Presence heartbeat. JanOS never speaks unprompted, so nothing refreshes the last-RX
 * timestamp while the user sits on the home grid / About page (which have no reader). This
 * task pings the companion when the RX stream is idle and reads the reply, so janos_present()
 * reflects a truly attached-and-alive companion. It stands down whenever a screen reader owns
 * the stream (that reader's own traffic keeps presence fresh) or the link is down. This is the
 * ping/pong presence the design calls for. */
static void heartbeat_task(void *arg)
{
    (void)arg;
    char buf[128];
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(1000));
        if (!s_backend || !s_backend->ready() || s_reader_held) {
            continue;       /* no link, or a screen tool is driving the stream itself */
        }
        if (xSemaphoreTake(s_rx_arb, 0) != pdTRUE) {
            continue;       /* someone is reading right now; don't steal bytes */
        }
        janos_flush_input();
        janos_sendf("ping");
        for (int waited = 0; waited < 250; waited += 50) {
            if (janos_read(buf, sizeof(buf), 50) > 0) {
                break;      /* any reply byte refreshes presence (janos_read notes RX) */
            }
        }
        xSemaphoreGive(s_rx_arb);
    }
}

esp_err_t janos_start(void)
{
    if (!s_tx_lock) {
        s_tx_lock = xSemaphoreCreateMutex();
        if (!s_tx_lock) {
            return ESP_ERR_NO_MEM;
        }
    }
    if (!s_rx_arb) {
        s_rx_arb = xSemaphoreCreateMutex();
        if (!s_rx_arb) {
            return ESP_ERR_NO_MEM;
        }
    }
    if (s_backend) {
        return ESP_OK;                  /* already started */
    }
    char link[8] = {0};
    cfg_get_str("comp_link", link, sizeof(link));
    if (strcmp(link, "uart") == 0) {
        s_backend = &janos_uart_backend;
    } else {
        s_backend = &janos_usb_backend;  /* default: the USB-A host CDC rig */
    }
    esp_err_t err = s_backend->start();
    ESP_LOGI(TAG, "companion link (%s): %s -> %s", s_backend->name, s_backend->desc(),
             esp_err_to_name(err));
    if (!s_hb_task) {
        xTaskCreate(heartbeat_task, "div-hb", 4096, NULL, 4, &s_hb_task);
    }
    return err;
}

void janos_stop(void)
{
    if (s_backend) {
        s_backend->stop();
        s_backend = NULL;
    }
}

bool janos_ready(void)
{
    return s_backend && s_backend->ready();
}

const char *janos_link_desc(void)
{
    return s_backend ? s_backend->desc() : "companion link not started";
}

void janos_note_rx(void)
{
    int64_t now = esp_timer_get_time();
    portENTER_CRITICAL(&s_rx_mux);
    s_last_rx_us = now;
    portEXIT_CRITICAL(&s_rx_mux);
}

int janos_read(void *buf, size_t sz, uint32_t to_ms)
{
    if (!s_backend) {
        return -1;
    }
    int n = s_backend->read(buf, sz, to_ms);
    if (n > 0) {
        janos_note_rx();
    }
    return n;
}

void janos_flush_input(void)
{
    if (s_backend) {
        s_backend->flush_input();
    }
}

void janos_send_raw(const char *data, size_t n)
{
    if (!s_backend || !s_tx_lock) {
        return;
    }
    xSemaphoreTake(s_tx_lock, portMAX_DELAY);
    s_backend->write(data, n);
    xSemaphoreGive(s_tx_lock);
}

void janos_sendf(const char *fmt, ...)
{
    if (!s_backend || !s_tx_lock) {
        return;
    }
    char line[256];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
    if (n < 0) {
        return;
    }
    if (n > (int)sizeof(line) - 1) {
        n = sizeof(line) - 1;
    }
    xSemaphoreTake(s_tx_lock, portMAX_DELAY);
    s_backend->write(line, (size_t)n);
    s_backend->write("\r\n", 2);
    xSemaphoreGive(s_tx_lock);
    ESP_LOGD(TAG, "> %s", line);
}

void janos_stop_ops(void)
{
    janos_sendf("stop");
}

void janos_subghz_stop(void)
{
    janos_sendf("subghz_stop");
}

void janos_rx_acquire(void)
{
    if (s_rx_arb) {
        xSemaphoreTake(s_rx_arb, portMAX_DELAY);
    }
    s_reader_held = true;       /* a long-lived screen reader now owns the stream */
}

void janos_rx_release(void)
{
    s_reader_held = false;
    if (s_rx_arb) {
        xSemaphoreGive(s_rx_arb);
    }
}

bool janos_rx_busy(void)
{
    return s_reader_held;
}

bool janos_rx_claim(uint32_t to_ms)
{
    if (!s_rx_arb || s_reader_held) {
        return false;           /* a screen tool owns the stream long-term: refuse fast */
    }
    if (xSemaphoreTake(s_rx_arb, pdMS_TO_TICKS(to_ms)) != pdTRUE) {
        return false;           /* the heartbeat's brief probe did not clear in time */
    }
    if (s_reader_held) {        /* a reader slipped in between the checks: give it back */
        xSemaphoreGive(s_rx_arb);
        return false;
    }
    return true;
}

void janos_rx_unclaim(void)
{
    if (s_rx_arb) {
        xSemaphoreGive(s_rx_arb);
    }
}

uint32_t janos_since_rx_ms(void)
{
    portENTER_CRITICAL(&s_rx_mux);
    int64_t last = s_last_rx_us;
    portEXIT_CRITICAL(&s_rx_mux);
    if (last == 0) {
        return UINT32_MAX;
    }
    int64_t delta = (esp_timer_get_time() - last) / 1000;
    if (delta < 0) {
        delta = 0;
    }
    if (delta > UINT32_MAX) {
        delta = UINT32_MAX;
    }
    return (uint32_t)delta;
}

bool janos_present(void)
{
    return janos_ready() && janos_since_rx_ms() < 4000;
}
