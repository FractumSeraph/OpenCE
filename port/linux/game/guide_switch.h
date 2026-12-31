/*
GUIDE_SWITCH.H

DELTA's SWITCH GAME section (guide_switch.c), the last of the Guide's
(guide.c), in the Halo 2 / Halo 3 build (HALO_HALO2) with the setup screen
(HALO_LAUNCHER, which ../src/launcher.h sets: include it first).
*/

#ifndef GUIDE_SWITCH_H
#define GUIDE_SWITCH_H

/* (port, this fork: and Android's native 64-bit app, whose own list of games
is LauncherActivity.java's: android64_halo2.c) */
#include "halo_port_features.h"

#if defined(HALO_GUIDE) && defined(HALO_HALO2) && (defined(HALO_LAUNCHER) || defined(HALO_PORT_ANDROID_STEAM))
#define HALO_GUIDE_SWITCH 1

/* whether it is listed (the setup screen offered: launcher.menu_entry) */
boolean guide_switch_shown(void);
/* (debug.delta_open) the title's own front end is up, or a game */
boolean guide_switch_front_end_up(void);
/* the section came into view, or left it: a first press forgotten */
void guide_switch_open(void);
/* its rows (one: SWITCH GAME), A on it (in a game, pressed twice: that
game ends), and A's word; message: the Guide's refusal line */
short guide_switch_rows(void);
void guide_switch_activate(boolean in_game, void (*message)(char const *text));
char const *guide_switch_prompt(boolean in_game);
/* drawn in the panel's body (the menus' 640x480), the row lit when
selected */
void guide_switch_render(float left, float top, float right, float bottom, boolean selected, boolean in_game);
/* (port, this fork) the row's top and bottom in a body from top on, for a
click or a tap on it */
void guide_switch_row_place(float top, float *row_top, float *row_bottom);

#endif

#endif
