/*
 * Bluetooth / BLE tools. JanOS runs these on the C5's native BLE controller (the nRF24 BLE
 * jammer maps to start_jammer24). Classic-BT sniffing is limited (the C5 has no Classic BT).
 * See docs/div/design.md.
 */
#include "ui_div.h"
#include "screens.h"

void scr_bluetooth_menu(void)
{
    static const div_item_t items[] = {
        { .name = "BLE Scanner",      .note = "discover BLE devices",
          .cmd = "scan_bt" },
        { .name = "BLE Spam (Apple)", .note = "Sour-Apple proximity popups",
          .cmd = "ble_spam apple" },
        { .name = "BLE Spam (All)",   .note = "Apple/Samsung/Google/Windows",
          .cmd = "ble_spam all" },
        { .name = "AirTag / Tracker Detect", .note = "AirTag / Find-My / Flock / Flipper",
          .cmd = "ble_detect" },
        { .name = "AirTag Sniffer",   .note = "watch for nearby AirTags",
          .cmd = "scan_airtag" },
        { .name = "BLE Jammer",       .note = "nRF24 constant-carrier on BLE adv",
          .cmd = "start_jammer24 ble-adv" },
        { .name = "Anti-Surveillance", .note = "surveillance-device sweep",
          .cmd = "start_antisurveillance" },
        { .name = "BLE Rubber Ducky", .unavailable = true,
          .unavail_msg = "BLE HID injection is not a companion feature. Use the Sentinel "
                         "EvilDuck app (USB HID) on the Tab5 instead." },
    };
    div_submenu_open("Bluetooth", items, sizeof(items) / sizeof(items[0]));
}
