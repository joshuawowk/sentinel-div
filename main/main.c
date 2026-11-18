/*
 * Sentinel DIV: the Tab5 as cifertech's ESP32-DIV wireless multitool. The radios live on a
 * JanOS ESP32-C5 companion board reached over a UART console; this app is the on-screen UI
 * and the link to it. The Tab5's own ESP32-C6 is used only for the management plane (network
 * console, mDNS), never for the tools.
 *
 * Ported from cifertech's ESP32-DIV (ESP32-S3, MIT). See docs/div/design.md.
 */
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "board.h"
#include "gfx.h"
#include "sapp.h"
#include "sapp_auth.h"
#include "sapp_net.h"
#include "sapp_settings.h"
#include "ui_div.h"
#include "janos.h"
#include "cmds_div.h"

static const char *TAG = "div";

static const sapp_info_t APP = {.name = "Sentinel DIV", .id = "div"};

static void div_exit(void)
{
    /* Leave the companion radios idle and the board in a clean state before the launcher
     * restarts into another firmware. Tell the companion to stop, but do NOT delete the
     * link driver here: a screen's reader task may be blocked reading it right now, and the
     * restart that follows every exit resets the peripheral anyway. Deleting it under a live
     * reader would be a use-after-free in the driver. */
    janos_stop_ops();
    janos_subghz_stop();
    board_set_usb_a_5v(false);      /* leave USB-A VBUS as Sentinel's board init does: off */
    board_backlight(0);
    board_kbd_release();
    net_stop_for_launch();
}

void app_main(void)
{
    gfx_early_init();               /* creates the LVGL lock before the console (its cmds take it) */
    sapp_init(&APP);                /* first: USB PHY back to the console, NVS, settings, console */
    sapp_on_exit(div_exit);
    gfx_register_cmds();
    net_register_cmds();
    div_register_cmds();            /* comp / complink */

    esp_err_t err = board_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "board init failed: %s", esp_err_to_name(err));
    }

    /* The card first, then the radio: div.ini may set the Wi-Fi network and the companion
     * UART pins, and the card (SDMMC slot 0) and the C6 (slot 1) share a host that must not
     * be brought up twice. */
    if (board_sd_mount() == ESP_OK) {
        sapp_sdcfg_import(BOARD_SD_MOUNT);
    }
    char pw[65];
    sapp_auth_password(pw, sizeof(pw));     /* make one now, so it can be shown later */
    net_start();
    netcon_start();
    net_mdns_start();               /* http://sentinel-div.local for the network console */

    err = janos_start();            /* the companion UART (settings comp_tx/comp_rx/comp_baud) */
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "companion UART init failed: %s", esp_err_to_name(err));
    }

    err = board_display_init();
    if (err == ESP_OK) {
        board_touch_init();
        board_kbd_start();          /* the Tab5 Keyboard: Esc leaves screens */
        gfx_init();
        gfx_set_rotation(cfg_get_int("rot", 1));
        gfx_lock();
        ui_div_start();
        gfx_unlock();
        vTaskDelay(pdMS_TO_TICKS(120));
        board_backlight(cfg_get_int("bright", 70));
    } else {
        ESP_LOGE(TAG, "display init failed: %s (console still available)", esp_err_to_name(err));
    }
}
