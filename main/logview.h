/*
 * A live-output tool page: run one or more companion commands, stream the reply lines into a
 * scrolling on-screen log, and run a stop command when the page closes (or the Stop button is
 * tapped). This is the backbone screen for the many ESP32-DIV tools that are "run the command
 * and watch it work" — scanners, sniffers, attacks, jammers. Parameterised or
 * richly-visualised tools (spectrum waterfalls) get their own screens.
 *
 * Single-active-page model: one logview is open at a time (it is a modal tool page).
 */
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/* Run `start_cmd`, stream output, send `stop_cmd` on close. stop_cmd may be NULL/"" . */
void logview_open(const char *title, const char *start_cmd, const char *stop_cmd);

/* Run `start_cmds[0..n-1]` in order (e.g. "init_nrf24" then "nrf_scan"), stream output,
 * send `stop_cmd` on close. */
void logview_open_seq(const char *title, const char *const *start_cmds, int n,
                      const char *stop_cmd);

#ifdef __cplusplus
}
#endif
