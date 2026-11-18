/*
 * A one-line text-input page for tools whose JanOS command needs an argument (e.g.
 * start_portal <SSID>, start_karma <index>). It shows a label, a text box and the on-screen
 * keyboard; on OK it opens a logview running "<cmd_prefix> <typed text>".
 */
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

void prompt_open(const char *title, const char *label, const char *preset,
                 const char *cmd_prefix, const char *stop);

#ifdef __cplusplus
}
#endif
