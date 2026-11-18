/*
 * Wi-Fi tools. Each drives a JanOS companion command (the C5 runs Wi-Fi on its own radio, so
 * monitor and injection are real). See docs/div/design.md for the ESP32-DIV -> JanOS mapping.
 * A tool with a `cmd` opens the shared live-output logview; `stop` defaults to "stop".
 */
#include "ui_div.h"
#include "screens.h"
#include "prompt.h"

/* JanOS requires an argument for these, so they open a text-input prompt first:
 *   start_portal <SSID>,  start_beacon_spam "SSID"...,  start_karma <index>. */
static void open_portal(void)
{
    prompt_open("Captive Portal", "SSID to clone for the portal:", "Free_WiFi",
                "start_portal", "stop");
}
static void open_beacon(void)
{
    prompt_open("Beacon Spam", "Fake SSIDs (space-separated):", "FreeWiFi ESP32-DIV Pwned",
                "start_beacon_spam", "stop");
}
static void open_karma(void)
{
    prompt_open("Karma Attack", "Scanned-network index to impersonate:", "1",
                "start_karma", "stop");
}

void scr_wifi_menu(void)
{
    static const div_item_t items[] = {
        { .name = "Packet Monitor",  .note = "channel 1 — live 802.11 frames",
          .cmd = "packet_monitor 1" },
        { .name = "Wi-Fi Scanner",   .note = "nearby access points (CSV)",
          .cmd = "scan_networks" },
        { .name = "Beacon Spam",     .note = "broadcast chosen fake SSIDs",
          .on_select = open_beacon },
        { .name = "Beacon Spam (list)", .note = "SSIDs from the companion's list",
          .cmd = "start_beacon_spam_ssids" },
        { .name = "Deauth Attack",   .note = "select targets in the scanner first",
          .cmd = "start_deauth" },
        { .name = "Deauth Detector", .note = "passive — watch for deauth frames",
          .cmd = "deauth_detector" },
        { .name = "Captive Portal",  .note = "clone an AP + sign-in page",
          .on_select = open_portal },
        { .name = "Probe Flood",     .note = "broad probe/deauth blackout",
          .cmd = "start_blackout" },
        { .name = "Hidden SSID",     .note = "reveal hidden networks via scan",
          .cmd = "scan_networks" },
        { .name = "WPS Scan",        .note = "WPS-enabled APs / status",
          .cmd = "wps status" },
        { .name = "ARP Scan",        .note = "hosts on the joined LAN (connect first)",
          .cmd = "list_hosts" },
        { .name = "Karma Attack",    .note = "impersonate a probed-for SSID (by scan index)",
          .on_select = open_karma },
    };
    div_submenu_open("Wi-Fi", items, sizeof(items) / sizeof(items[0]));
}
