/*
 * Wi-Fi tools. Each drives a JanOS companion command (the C5 runs Wi-Fi on its own radio, so
 * monitor and injection are real). See docs/div/design.md for the ESP32-DIV -> JanOS mapping.
 * A tool with a `cmd` opens the shared live-output logview; `stop` defaults to "stop".
 */
#include "ui_div.h"
#include "screens.h"

void scr_wifi_menu(void)
{
    static const div_item_t items[] = {
        { .name = "Packet Monitor",  .note = "channel 1 — live 802.11 frames",
          .cmd = "packet_monitor 1" },
        { .name = "Wi-Fi Scanner",   .note = "nearby access points (CSV)",
          .cmd = "scan_networks" },
        { .name = "Beacon Spam",     .note = "broadcast random fake SSIDs",
          .cmd = "start_beacon_spam" },
        { .name = "Beacon Spam (list)", .note = "SSIDs from the companion's list",
          .cmd = "start_beacon_spam_ssids" },
        { .name = "Deauth Attack",   .note = "select targets in the scanner first",
          .cmd = "start_deauth" },
        { .name = "Deauth Detector", .note = "passive — watch for deauth frames",
          .cmd = "deauth_detector" },
        { .name = "Captive Portal",  .note = "clone an AP + sign-in page",
          .cmd = "start_portal" },
        { .name = "Probe Flood",     .note = "broad probe/deauth blackout",
          .cmd = "start_blackout" },
        { .name = "Hidden SSID",     .note = "reveal hidden networks via scan",
          .cmd = "scan_networks" },
        { .name = "WPS Scan",        .note = "WPS-enabled APs / status",
          .cmd = "wps status" },
        { .name = "ARP Scan",        .note = "hosts on the joined LAN (connect first)",
          .cmd = "list_hosts" },
        { .name = "Karma Attack",    .note = "impersonate probed-for SSIDs",
          .cmd = "start_karma" },
    };
    div_submenu_open("Wi-Fi", items, sizeof(items) / sizeof(items[0]));
}
