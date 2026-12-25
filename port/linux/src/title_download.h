/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
TITLE_DOWNLOAD.H

This fork's: a set of Halo 2's, Halo 3's or Halo 3: ODST's files
(halo2_files.h's sets), and the one map of Halo's they all need, downloaded from the site the game's other files come from, when it lists
them (title_download.c). The setup screen's MAPS page offers it
(launcher.c). A site that lists none offers nothing.
*/

#ifndef TITLE_DOWNLOAD_H
#define TITLE_DOWNLOAD_H

/* looks for the site's list, on a thread of its own: once a run, again
after a look that reached no site. maps_url is the maps folder's address
(data.download_url), whose neighbour title_files/ holds the list; anything
but an https:// folder (or a http:// one on this machine, a test's) has none */
void title_download_look(const char *maps_url);

/* (beside Halo 2's 2 and Halo 3's 3) Halo 3: ODST's, titles.h's
TITLE_HALO3ODST, whose one set is MCC's; and Halo's own bloodgulch.map,
which the modes make their kit from (halo2_files.h's HALO2_FILES_KIT_MAP) */
#define TITLE_DOWNLOAD_ODST 6
#define TITLE_DOWNLOAD_KIT 1
#define TITLE_DOWNLOAD_KIT_SET "kit"

/* whether the site lists a game's (2, 3 or TITLE_DOWNLOAD_*) set of files (HALO2_FILES_SET_*):
their size in bytes, 0 for none (or not known yet) */
unsigned long long title_download_offered(int game, const char *set);

/* begins (or goes on with) a set's download into its folder in the data
root (maps_halo2_mcc and the rest), on a thread of its own; one at a time.
kit_folder: where Halo's bloodgulch.map goes, first, when the player has none
the game can use (and the site lists it), else NULL; TITLE_DOWNLOAD_KIT is
that map alone. 1 when it began, else 0 and why in error */
int title_download_begin(const char *root, int game, const char *set, const char *kit_folder, char *error, int error_size);

/* asks the download to stop, keeping what is here for the next begin */
void title_download_stop(void);

enum
{
	TITLE_DOWNLOAD_NONE,
	TITLE_DOWNLOAD_RUNNING,
	/* (stopped by title_download_stop, or failed: error says why) */
	TITLE_DOWNLOAD_STOPPED,
	TITLE_DOWNLOAD_FAILED,
	/* (every file is in its folder) */
	TITLE_DOWNLOAD_DONE,
};

/* where that set's download is (TITLE_DOWNLOAD_*): its bytes here and in
all, and why it failed (any may be NULL) */
int title_download_state(int game, const char *set, unsigned long long *done, unsigned long long *total,
	char *error, int error_size);

/* 1 once for each download that finished: the setup screen then looks for
the files again */
int title_download_finished(void);

#endif
