/* The live UART link to the JanOS companion. See janos.h. */
#include "janos.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "driver/uart.h"
#include "esp_timer.h"
#include "esp_log.h"
#include "sapp_settings.h"
#include "sdkconfig.h"

static const char *TAG = "div-janos";

#define RX_RING_BYTES 65536     /* PSRAM-backed; sized against byte drops at high baud */

static uart_port_t s_port;
static bool s_installed;
static SemaphoreHandle_t s_tx_lock;
static char s_desc[48];

static portMUX_TYPE s_rx_mux = portMUX_INITIALIZER_UNLOCKED;
static int64_t s_last_rx_us;    /* 0 = never */
static int s_rx_owners;         /* reader tasks that currently own the RX stream */

esp_err_t janos_start(void)
{
    if (s_installed) {
        return ESP_OK;
    }
    int num = cfg_get_int("comp_uart", CONFIG_SDIV_COMPANION_UART_NUM);
    int tx = cfg_get_int("comp_tx", CONFIG_SDIV_COMPANION_TX_GPIO);
    int rx = cfg_get_int("comp_rx", CONFIG_SDIV_COMPANION_RX_GPIO);
    int baud = cfg_get_int("comp_baud", CONFIG_SDIV_COMPANION_BAUD);
    s_port = (uart_port_t)num;

    if (!s_tx_lock) {
        s_tx_lock = xSemaphoreCreateMutex();
        if (!s_tx_lock) {
            return ESP_ERR_NO_MEM;
        }
    }

    uart_config_t cfg = {
        .baud_rate = baud,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };
    esp_err_t err = uart_param_config(s_port, &cfg);
    if (err != ESP_OK) {
        return err;
    }
    err = uart_set_pin(s_port, tx, rx, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
    if (err != ESP_OK) {
        return err;
    }
    err = uart_driver_install(s_port, RX_RING_BYTES, 0, 0, NULL, 0);
    if (err != ESP_OK) {
        return err;
    }
    s_installed = true;
    snprintf(s_desc, sizeof(s_desc), "UART%d TX%d RX%d @%d", num, tx, rx, baud);
    ESP_LOGI(TAG, "companion link: %s", s_desc);
    return ESP_OK;
}

void janos_stop(void)
{
    if (s_installed) {
        uart_driver_delete(s_port);
        s_installed = false;
    }
}

bool janos_ready(void)
{
    return s_installed;
}

const char *janos_link_desc(void)
{
    return s_installed ? s_desc : "companion link not started";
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

void janos_note_rx(void)
{
    int64_t now = esp_timer_get_time();
    portENTER_CRITICAL(&s_rx_mux);
    s_last_rx_us = now;
    portEXIT_CRITICAL(&s_rx_mux);
}

int janos_read(void *buf, size_t sz, uint32_t to_ms)
{
    if (!s_installed) {
        return -1;
    }
    int n = uart_read_bytes(s_port, buf, sz, pdMS_TO_TICKS(to_ms));
    if (n > 0) {
        janos_note_rx();
    }
    return n;
}

void janos_flush_input(void)
{
    if (s_installed) {
        uart_flush_input(s_port);
    }
}

void janos_send_raw(const char *data, size_t n)
{
    if (!s_installed) {
        return;
    }
    xSemaphoreTake(s_tx_lock, portMAX_DELAY);
    uart_write_bytes(s_port, data, n);
    xSemaphoreGive(s_tx_lock);
}

void janos_sendf(const char *fmt, ...)
{
    if (!s_installed) {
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
        n = sizeof(line) - 1;       /* truncated; still terminated */
    }
    xSemaphoreTake(s_tx_lock, portMAX_DELAY);
    uart_write_bytes(s_port, line, n);
    uart_write_bytes(s_port, "\r\n", 2);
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
    return janos_since_rx_ms() < 4000;
}
