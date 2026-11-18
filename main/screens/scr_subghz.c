/*
 * Sub-GHz / CC1101 tools. The CC1101 lives on the companion's swappable radio header; its
 * background ops stop with "subghz_stop" (not the global "stop"). See docs/div/design.md.
 */
#include "ui_div.h"
#include "screens.h"

#define SG_STOP "subghz_stop"

void scr_subghz_menu(void)
{
    static const div_item_t items[] = {
        { .name = "Receive / Capture", .note = "capture OOK signals (433/315/868/915)",
          .cmd = "subghz_rx", .stop = SG_STOP },
        { .name = "Saved Signals", .note = "list stored .sub captures on SD",
          .cmd = "subghz_list sd", .stop = SG_STOP },
        { .name = "Jammer", .note = "continuous carrier on the current freq",
          .cmd = "subghz_jam", .stop = SG_STOP },
        { .name = "Jammer: Band Sweep", .note = "sweep a band",
          .cmd = "subghz_jam_sweep", .stop = SG_STOP },
        { .name = "Jammer: Keyfob", .note = "keyfob-preset hopping jam",
          .cmd = "subghz_jam_keyfob", .stop = SG_STOP },
        { .name = "De Bruijn / Brute", .note = "brute-force fixed codes (princeton)",
          .cmd = "subghz_brute princeton", .stop = SG_STOP },
        { .name = "Jamming Detector", .note = "receive-only jam monitor",
          .cmd = "subghz_jamdet", .stop = SG_STOP },
        { .name = "Spectrum", .note = "spectrum/waterfall sweep",
          .cmd = "subghz_spectrum", .stop = SG_STOP },
        { .name = "Frequency Analyzer", .note = "strongest-frequency finder",
          .cmd = "subghz_freq_analyzer -75", .stop = SG_STOP },
        { .name = "Scanner", .note = "multi-frequency activity scan",
          .cmd = "subghz_scanner dwell=50 edges=8 -80", .stop = SG_STOP },
        { .name = "Weather", .note = "decode weather sensors (Nexus-TH)",
          .cmd = "subghz_weather", .stop = SG_STOP },
        { .name = "Status", .note = "CC1101 diagnostics",
          .cmd = "subghz_status", .stop = SG_STOP },
    };
    div_submenu_open("Sub-GHz", items, sizeof(items) / sizeof(items[0]));
}
