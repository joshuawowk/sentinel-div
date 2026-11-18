/*
 * Tools: companion console helpers, GPS/802.15.4 extras, and the ESP32-DIV "More" tools that
 * the companion does not provide (IR, RFID/NFC) shown as unavailable. See docs/div/design.md.
 */
#include "ui_div.h"
#include "screens.h"

void scr_tools_menu(void)
{
    static const div_item_t items[] = {
        { .name = "Serial Monitor", .note = "companion command list + live output",
          .cmd = "help", .stop = "" },
        { .name = "Ping Companion", .note = "expect 'pong'",
          .cmd = "ping", .stop = "" },
        { .name = "Radio Header", .note = "which radio module is detected",
          .cmd = "radio", .stop = "" },
        { .name = "Companion Files", .note = "list the companion SD card",
          .cmd = "list_sd", .stop = "" },
        { .name = "GPS Wardrive", .note = "needs a GPS module on the companion",
          .cmd = "start_wardrive" },
        { .name = "GPS Raw", .note = "raw NMEA stream",
          .cmd = "start_gps_raw" },
        { .name = "Zigbee Recon", .note = "802.15.4 survey on the C5",
          .cmd = "start_zig_recon all" },
        { .name = "IR Remote", .unavailable = true,
          .unavail_msg = "Infrared is not implemented on the JanOS companion (no IR "
                         "peripheral). It is on the companion's backlog." },
        { .name = "RFID / NFC", .unavailable = true,
          .unavail_msg = "RFID/NFC needs a PN532, which the C5 swappable-radio header does "
                         "not carry; declared infeasible on this hardware." },
    };
    div_submenu_open("Tools", items, sizeof(items) / sizeof(items[0]));
}
