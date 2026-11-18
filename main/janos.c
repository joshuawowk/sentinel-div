/* Companion link facade over a transport backend (USB-CDC or UART). See janos.h / janos_priv.h. */
#include "janos.h"
#include "janos_priv.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "esp_timer.h"
#include "esp_log.h"
#include "sapp_settings.h"

static const char *TAG = "div-janos";

static const janos_backend_t *s_backend;
static SemaphoreHandle_t s_tx_lock;

static portMUX_TYPE s_rx_mux = portMUX_INITIALIZER_UNLOCKED;
static int64_t s_last_rx_us;    /* 0 = never */
static int s_rx_owners;         /* reader tasks that currently own the RX stream */

esp_err_t janos_start(void)
{
    if (!s_tx_lock) {
        s_tx_lock = xSemaphoreCreateMutex();
        if (!s_tx_lock) {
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
    portENTER_CRITICAL(&s_rx_mux);
    s_rx_owners++;
    portEXIT_CRITICAL(&s_rx_mux);
}

void janos_rx_release(void)
{
    portENTER_CRITICAL(&s_rx_mux);
    if (s_rx_owners > 0) {
        s_rx_owners--;
    }
    portEXIT_CRITICAL(&s_rx_mux);
}

bool janos_rx_busy(void)
{
    portENTER_CRITICAL(&s_rx_mux);
    bool busy = s_rx_owners > 0;
    portEXIT_CRITICAL(&s_rx_mux);
    return busy;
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
