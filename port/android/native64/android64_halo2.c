/* SPDX-License-Identifier: GPL-3.0-or-later

Halo 2 and Halo 3 modes on Android (halo2_mode.c): the desktop's launcher
(port/common/ui/host/launcher.c), which starts the game again in another mode, is
not in the app - its own launcher screen picks the mode as the game starts
(LauncherActivity.java) -, so a running game changes to none. */

int launcher_restart_to_setup(void)
{
	return 0;
}

int launcher_switch_title(const char *mode, const char *link, const char *address)
{
	(void)mode;
	(void)link;
	(void)address;
	return 0;
}

int launcher_title_switched(void)
{
	return 0;
}

void launcher_title_return(void)
{
}
