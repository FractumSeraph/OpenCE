/*
DOWNLOADED_MAP_RIDER_EJECTION.C (test)

The gameplay settings a map's scripts may set, rider_ejection and
stun_enable (source/hs/hs.c: hs_map_settings_save, hs_map_settings_restore;
ChupathingyCE's, for any map, a downloaded one's too): kept while the map is
played, put back as they were before it when it is unloaded, so the maps
played after it play as they would have (Extinction's and Hugeass's scripts
turn rider_ejection off). test_downloaded_map_rider_ejection.py takes the
code (hs_downloaded.inc).
*/

#include "harness.h"

typedef char const *string;
static boolean rider_ejection = TRUE;
static boolean stun_enable = TRUE;
#define csstrcmp strcmp
#include "hs_downloaded.inc"

/* a map loaded (hs_initialize_for_new_map) and unloaded (hs_dispose_from_old_map) */
static void map_loaded(void)
{
	hs_map_settings_restore();
	hs_map_settings_save();
}

static void map_unloaded(void)
{
	hs_map_settings_restore();
}

/* a map loaded, its scripts set rider_ejection, then the map gone */
static void map_played(boolean scripts_set, boolean value)
{
	map_loaded();
	if (scripts_set)
		rider_ejection = value;
	map_unloaded();
}

int main(int argc, char **argv)
{
	char const *name = argc > 1 ? argv[1] : "";

	if (!strcmp(name, "listed"))
	{
		/* Extinction's continuous script sets it; the host's runs too */
		CHECK(!hs_name_listed("rider_ejection", hs_globals_denied_to_downloaded_maps),
			"a downloaded map may not set rider_ejection");
		CHECK(!hs_name_listed("stun_enable", hs_globals_denied_to_downloaded_maps),
			"a downloaded map may not set stun_enable");
		CHECK(hs_name_listed("cheat_deathless_player", hs_globals_denied_to_downloaded_maps),
			"cheat_deathless_player is no longer denied to downloaded maps");
	}
	else if (!strcmp(name, "restored"))
	{
		/* turned off by the map, back on for the next */
		map_played(TRUE, FALSE);
		CHECK(rider_ejection, "the map's rider_ejection outlived it");
	}
	else if (!strcmp(name, "during"))
	{
		/* the map's value stays while it is played */
		map_loaded();
		rider_ejection = FALSE;
		CHECK(!rider_ejection, "the map's rider_ejection was undone while it played");
		map_unloaded();
		CHECK(rider_ejection, "the map's rider_ejection outlived it");
	}
	else if (!strcmp(name, "held-once"))
	{
		/* the next map loaded without the last unloaded: the value from before the last is kept */
		map_loaded();
		rider_ejection = FALSE;
		map_loaded();
		map_unloaded();
		CHECK(rider_ejection, "a map loaded after another kept the other's value");
	}
	else if (!strcmp(name, "set-before"))
	{
		/* turned off at the console before: still off after the map */
		rider_ejection = FALSE;
		map_played(TRUE, TRUE);
		CHECK(!rider_ejection, "the value from before the map was not put back");
	}
	else if (!strcmp(name, "not-saved"))
	{
		/* nothing saved (no map yet, or put back already): nothing put back */
		map_played(FALSE, FALSE);
		rider_ejection = FALSE;
		map_unloaded();
		CHECK(!rider_ejection, "rider_ejection was put back twice for one map");
	}
	else if (!strcmp(name, "stun"))
	{
		/* stun_enable, too */
		map_loaded();
		stun_enable = FALSE;
		map_unloaded();
		CHECK(stun_enable, "the map's stun_enable outlived it");
	}
	else
		return 2;

	return 0;
}
