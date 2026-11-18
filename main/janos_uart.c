/* Companion link backend: a hardware UART (Tab5 Grove by default). See janos_priv.h. */
#include "janos_priv.h"
#include <stdio.h>
#include "driver/uart.h"
#include "sapp_settings.h"
#include "sdkconfig.h"

#define RX_RING_BYTES 65536     /* PSRAM-backed; sized against byte drops at high baud */

static uart_port_t s_port;
static bool s_installed;
static char s_desc[48];

static esp_err_t ju_start(void)
{
    if (s_installed) {
        return ESP_OK;
    }
    int num = cfg_get_int("comp_uart", CONFIG_SDIV_COMPANION_UART_NUM);
    int tx = cfg_get_int("comp_tx", CONFIG_SDIV_COMPANION_TX_GPIO);
    int rx = cfg_get_int("comp_rx", CONFIG_SDIV_COMPANION_RX_GPIO);
    int baud = cfg_get_int("comp_baud", CONFIG_SDIV_COMPANION_BAUD);
    s_port = (uart_port_t)num;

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
    return ESP_OK;
}

static void ju_stop(void)
{
    if (s_installed) {
        uart_driver_delete(s_port);
        s_installed = false;
    }
}

static int ju_read(void *buf, size_t sz, uint32_t to_ms)
{
    if (!s_installed) {
        return -1;
    }
    return uart_read_bytes(s_port, buf, sz, pdMS_TO_TICKS(to_ms));
}

static void ju_write(const char *data, size_t n)
{
    if (s_installed) {
        uart_write_bytes(s_port, data, n);
    }
}

static void ju_flush(void)
{
    if (s_installed) {
        uart_flush_input(s_port);
    }
}

static bool ju_ready(void)
{
    return s_installed;
}

static const char *ju_desc(void)
{
    return s_installed ? s_desc : "UART companion not started";
}

const janos_backend_t janos_uart_backend = {
    .name = "uart",
    .start = ju_start,
    .stop = ju_stop,
    .read = ju_read,
    .write = ju_write,
    .flush_input = ju_flush,
    .ready = ju_ready,
    .desc = ju_desc,
};
