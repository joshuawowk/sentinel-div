/*
 * Category entry points. The home grid (ui_div.c) calls these when a category tile is
 * tapped; each is defined in its own screens/scr_<cat>.c and opens that category's submenu.
 * Adding a tool means editing only that one file.
 */
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

void scr_wifi_menu(void);        /* Wi-Fi tools */
void scr_bluetooth_menu(void);   /* Bluetooth / BLE tools */
void scr_nrf24_menu(void);       /* 2.4 GHz / nRF24 tools */
void scr_subghz_menu(void);      /* Sub-GHz / CC1101 tools */
void scr_tools_menu(void);       /* Serial monitor, files, settings */
void scr_about_page(void);       /* About + companion version */

/* Shared placeholder page for a tool not yet wired or unavailable on the companion. */
void scr_placeholder(const char *title, const char *message);

#ifdef __cplusplus
}
#endif
