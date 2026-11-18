/*
 * 2.4 GHz / nRF24 tools. The nRF24 lives on the companion's swappable radio header; these
 * probe it (init_nrf24) and then run the op. See docs/div/design.md.
 *
 * Scanner/ESB use logview_open_seq so init_nrf24 runs first. A richer waterfall scanner is a
 * later enhancement (waterfall.c is in place).
 */
#include "ui_div.h"
#include "screens.h"
#include "logview.h"

static void open_scan(void)
{
    const char *c[] = { "init_nrf24", "nrf_scan" };
    logview_open_seq("2.4 GHz Scanner", c, 2, "stop");
}

static void open_esb(void)
{
    const char *c[] = { "init_nrf24", "nrf_esb_scan" };
    logview_open_seq("ESB Sniffer", c, 2, "stop");
}

void scr_nrf24_menu(void)
{
    static const div_item_t items[] = {
        { .name = "2.4 GHz Scanner", .note = "nRF24 RPD channel sweep", .on_select = open_scan },
        { .name = "Protokill (jam all)", .note = "jam Wi-Fi/BT/Zigbee/drone",
          .cmd = "start_jammer24 all" },
        { .name = "Jammer: Wi-Fi", .note = "nRF24 jam the Wi-Fi band",
          .cmd = "start_jammer24 wifi" },
        { .name = "Jammer: Bluetooth", .note = "nRF24 jam BT/BLE",
          .cmd = "start_jammer24 bt" },
        { .name = "Jammer: Drone/Zigbee", .note = "nRF24 jam 2.4 GHz control links",
          .cmd = "start_jammer24 drone" },
        { .name = "ESB Sniffer", .note = "Enhanced ShockBurst + MouseJack fingerprint",
          .on_select = open_esb },
        { .name = "ESB Replay", .note = "replay the last ESB packet",
          .cmd = "nrf_esb_replay" },
        { .name = "MouseJack Scan", .note = "device fingerprint (runs the ESB sniffer)",
          .on_select = open_esb },
        { .name = "MouseJack Inject", .note = "inject 'hello' into the last ESB device",
          .cmd = "nrf_mj_inject last hello" },
    };
    div_submenu_open("2.4 GHz / nRF24", items, sizeof(items) / sizeof(items[0]));
}
