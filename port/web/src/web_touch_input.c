/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The browser build's stand-ins for the Android touchscreen
(port/common/input/host/touch_input.c, OpenCE's bridge to the Android host's touch
overlay, which reads the host's events and is left out of the web build:
WEB_EXCLUDED_PLATFORM_SOURCES in tools/browser_build.py). The page has touch
controls of its own (port/web/assets/touch), which press keys and move the
mouse; so these do nothing, as on a desktop with no touchscreen. And the updater's version,
which the window's title asks for, and its install from the menus (updater.c,
also left out). */

#include "platform.h"
#include "touch_input.h"

void touch_input_event(unsigned int type, const SDL_TouchFingerEvent *finger)
{
	(void)type;
	(void)finger;
}

void touch_input_cancel(void)
{
}

void touch_input_menu_set_active(int active)
{
	(void)active;
}

void touch_input_menu_read(struct platform_ui_pointer *pointer)
{
	(void)pointer;
}

void touch_input_gamepad(XINPUT_GAMEPAD *pad)
{
	(void)pad;
}

void touch_input_controls(XINPUT_GAMEPAD *pad, int menus)
{
	(void)pad;
	(void)menus;
}

int touch_input_move(float *forward, float *strafe)
{
	*forward = 0.0f;
	*strafe = 0.0f;
	return 0;
}

void touch_input_look(float scale, float *yaw, float *pitch, float *gyro_yaw, float *gyro_pitch)
{
	(void)scale;
	(void)yaw;
	(void)pitch;
	(void)gyro_yaw;
	(void)gyro_pitch;
}

int touch_input_aim_assist(void)
{
	return 0;
}

void touch_input_rumble(unsigned int left, unsigned int right)
{
	(void)left;
	(void)right;
}

const char *updater_version(void)
{
	return "web";
}

/* (a page is never under gamescope: every question can be shown) */
int updater_gamescope(void)
{
	return 0;
}

/* OpenCE's carnage report's touch buttons (touch_postgame.c): the page's own
touch controls have none, so its A and B prompt shows */
int touch_input_screen_buttons(void)
{
	return 0;
}

/* ChupathingyCE's install from the game's own pages (update.h; the menus'
Settings > Online > Updates, menu_functions.c): a page is always the current
build, so there is never anything to install */
int updater_ready(char *latest, int size)
{
	if (latest && size > 0)
		latest[0] = '\0';
	return 0;
}

int updater_install_begin(void)
{
	return 0;
}

/* (nor does RecompLauncher start a page) */
int updater_launcher_managed(void)
{
	return 0;
}

int updater_install_status(char *line, int size)
{
	if (line && size > 0)
		line[0] = '\0';
	return 0;
}

const char *updater_install_amount(char *text, int size)
{
	if (text && size > 0)
		text[0] = '\0';
	return text;
}
