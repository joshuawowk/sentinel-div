/* DIV console commands: a passthrough to the companion, for headless testing. */
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/* Registers:
 *   comp <words...>   send a line to the companion, print reply lines for ~1.5 s
 *   complink          show the companion link (pins/baud) and whether it is heard from
 */
void div_register_cmds(void);

#ifdef __cplusplus
}
#endif
