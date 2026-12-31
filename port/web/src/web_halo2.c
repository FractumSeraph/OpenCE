/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
WEB_HALO2.C

This fork's: Halo 2's and Halo 3's modes in the browser (configure.py
--halo2; port/linux/game/halo2_mode.c). The page picks the mode before the
game starts (HALO_PACK_MENUS, shell.html) and web_platform.c mounts the
site's files of its set. Here are stand-ins for what the modes ask of the
native builds' setup screen, server browser and Delta, which the page has
none of: a page can't start itself again in another mode, its public games
are the page's own (online_client.js), and nobody is signed in.
*/

#ifdef HALO_HALO2

#include "platform.h"
#include "browser.h"
#include "launcher.h"
#include "../../linux/game/appearance_sync.h"
#include "delta_services/delta_services.h"
#include "delta_services/delta_social.h"
#include "delta_services/delta_party.h"
#include "delta_services/delta_bans.h"
#include "delta_services/delta_presence.h"
#include "delta_services/delta_config_files.h"
#include "delta_services/delta_identity.h"
#include "delta_services/delta_playlists.h"
#include "delta_services/delta_content.h"
#include "delta_services/delta_clans.h"
#include "delta_services/delta_inbox.h"
#include "delta_services/delta_ratings.h"

#include <stdio.h>
#include <string.h>

#include <emscripten.h>

static int text_none(char *text, int size)
{
	if (text && size > 0)
		text[0] = 0;
	return 0;
}

/* ---------- a level's load, for the page's bar (shell.html) */

/* (read by the page's own thread while the game's is in the load) */
static volatile float web_title_progress = -1.0f;

void web_title_load_progress_set(float progress)
{
	web_title_progress = progress;
}

/* 0 to 1, below 0 while no level loads */
EMSCRIPTEN_KEEPALIVE float platform_web_title_load_progress(void)
{
	return web_title_progress;
}

/* ---------- the setup screen (launcher.c) */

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

/* ---------- the server browser (browser.c, direct_join.c) */

int browser_get_games(struct browser_game *games, int maximum_count)
{
	(void)games;
	(void)maximum_count;
	return 0;
}

int browser_game_shown(const struct browser_game *game)
{
	(void)game;
	return 0;
}

int browser_join(const char *invite, int open)
{
	(void)invite;
	(void)open;
	return 0;
}

const char *browser_files_tag(const char *files)
{
	(void)files;
	return NULL;
}

unsigned char direct_join_active(void)
{
	return 0;
}

unsigned char direct_join_command_line_pending(void)
{
	return 0;
}

unsigned char invite_prompt_active(void)
{
	return 0;
}

/* ---------- Delta (delta_services): nobody signed in */

const struct delta_services_backend *delta_services_backend(void)
{
	return NULL;
}

void delta_services_use(const struct delta_services_backend *backend)
{
	(void)backend;
}

void delta_adapter_live_backend(struct delta_services_backend *backend)
{
	memset(backend, 0, sizeof(*backend));
}

const char *delta_service_not_yet(int service)
{
	(void)service;
	return "Not in the browser.";
}

const char *delta_service_result_text(int result)
{
	(void)result;
	return "Not in the browser.";
}

int delta_social_friends(int title, struct delta_social_friend *rows, int most)
{
	(void)title;
	(void)rows;
	(void)most;
	return 0;
}

void delta_social_summarize(struct delta_social_summary *summary)
{
	memset(summary, 0, sizeof(*summary));
	summary->state = DELTA_SERVICE_OFFLINE;
}

int delta_social_summary_line(const struct delta_social_summary *summary, char *text, int size)
{
	(void)summary;
	return text_none(text, size);
}

void delta_social_screen(int open)
{
	(void)open;
}

int delta_social_join(int title, const char *handle, char *line, int size)
{
	(void)title;
	(void)handle;
	text_none(line, size);
	return DELTA_SERVICE_OFFLINE;
}

int delta_social_join_answer(char *link, int size, char *line, int line_size)
{
	text_none(link, size);
	text_none(line, line_size);
	return DELTA_SERVICE_OFFLINE;
}

/* (its people, their requests, invites and recent players: none, and an
action on one is refused) */
static int social_refused(char *line, int size)
{
	if (line && size > 0)
		snprintf(line, (size_t)size, "%s", "Not in the browser.");
	return DELTA_SERVICE_OFFLINE;
}

int delta_social_own_tag(char *tag, int size, char *handle, int handle_size)
{
	text_none(tag, size);
	return text_none(handle, handle_size);
}

int delta_social_people(int title, struct delta_social_friend *rows, int most)
{
	(void)title;
	(void)rows;
	(void)most;
	return DELTA_SERVICE_OFFLINE;
}

int delta_social_pending(int title, struct delta_social_invite *rows, int most)
{
	(void)title;
	(void)rows;
	(void)most;
	return DELTA_SERVICE_OFFLINE;
}

int delta_social_recent(struct delta_social_recent *rows, int most)
{
	(void)rows;
	(void)most;
	return DELTA_SERVICE_OFFLINE;
}

int delta_social_join_recent(const char *handle, char *line, int size)
{
	(void)handle;
	return social_refused(line, size);
}

/* (a recent player's look: there are none) */
int delta_social_halo2_look(const char *look, int *model, int *color)
{
	(void)look;
	(void)model;
	(void)color;
	return 0;
}

int delta_social_appear_offline(void)
{
	return DELTA_SERVICE_OFFLINE;
}

int delta_social_set_appear_offline(int on)
{
	(void)on;
	return DELTA_SERVICE_OFFLINE;
}

/* (what a player is doing, for their friends on Delta: nobody to tell) */
int delta_presence_detail_fields(char *fields, int size, int title, const struct delta_presence_detail *detail)
{
	(void)title;
	(void)detail;
	text_none(fields, size);
	return -1;
}

const char *delta_presence_difficulty_key(int difficulty)
{
	(void)difficulty;
	return "";
}

void browser_presence_detail(int title, const char *members)
{
	(void)title;
	(void)members;
}

void browser_presence_voice(int on)
{
	(void)on;
}

/* (a level from Delta's ratings: none) */
int delta_ratings_best(int title, char *playlist, int size)
{
	(void)title;
	text_none(playlist, size);
	return 0;
}

unsigned delta_social_flags(int title, const char *handle)
{
	(void)title;
	(void)handle;
	return 0;
}

int delta_social_act(int act, const char *handle, char *line, int size)
{
	(void)act;
	(void)handle;
	return social_refused(line, size);
}

int delta_social_act_answer(char *link, int size, char *line, int line_size)
{
	text_none(link, size);
	return social_refused(line, line_size);
}

int delta_social_join_any(int title, const char *handle, int *other, char *line, int size)
{
	(void)title;
	(void)handle;
	if (other)
		*other = 0;
	return social_refused(line, size);
}

/* (messages and clans: none) */
int delta_inbox_messages(int title, struct delta_inbox_message *rows, int most)
{
	(void)title;
	(void)rows;
	(void)most;
	return DELTA_SERVICE_OFFLINE;
}

int delta_inbox_unread(int title)
{
	(void)title;
	return 0;
}

const char *delta_inbox_kind_name(int kind)
{
	(void)kind;
	return "Message";
}

int delta_clans_roster(int title, struct delta_clans_roster *roster)
{
	(void)title;
	if (roster)
		memset(roster, 0, sizeof(*roster));
	return DELTA_SERVICE_OFFLINE;
}

const char *delta_clans_rank_name(int rank)
{
	(void)rank;
	return "Member";
}

int delta_clans_can(int rank, int act, int their_rank)
{
	(void)rank;
	(void)act;
	(void)their_rank;
	return 0;
}

int delta_clans_act(int act, const char *who, const char *text, char *line, int size)
{
	(void)act;
	(void)who;
	(void)text;
	return social_refused(line, size);
}

int delta_clans_act_answer(char *line, int size)
{
	return social_refused(line, size);
}

/* (the look kept on a Delta profile, appearance_sync.c: nobody is signed
in, so each stays in this browser) */
void appearance_sync_edited(long profile_index, int title)
{
	(void)profile_index;
	(void)title;
}

void appearance_sync_update(void)
{
}

unsigned long appearance_sync_taken(void)
{
	return 0;
}

/* (parties: none) */
int delta_party_get(struct delta_party *party)
{
	if (party)
		memset(party, 0, sizeof(*party));
	return DELTA_SERVICE_OFFLINE;
}

int delta_party_of_friend(const char *handle, struct delta_party_presence *presence)
{
	(void)handle;
	if (presence)
		memset(presence, 0, sizeof(*presence));
	return 0;
}

int delta_party_create(void)
{
	return DELTA_SERVICE_OFFLINE;
}

int delta_party_leave(void)
{
	return DELTA_SERVICE_OFFLINE;
}

int delta_party_invite(const char *handle)
{
	(void)handle;
	return DELTA_SERVICE_OFFLINE;
}

int delta_party_accept(const char *party_id)
{
	(void)party_id;
	return DELTA_SERVICE_OFFLINE;
}

int delta_party_decline(const char *party_id)
{
	(void)party_id;
	return DELTA_SERVICE_OFFLINE;
}

int delta_party_join_friend(const char *handle)
{
	(void)handle;
	return DELTA_SERVICE_OFFLINE;
}

int delta_party_kick(const char *member_id)
{
	(void)member_id;
	return DELTA_SERVICE_OFFLINE;
}

int delta_party_lead(const char *member_id)
{
	(void)member_id;
	return DELTA_SERVICE_OFFLINE;
}

int delta_party_set_rule(int rule)
{
	(void)rule;
	return DELTA_SERVICE_OFFLINE;
}

int delta_party_answer(char *line, int size)
{
	return social_refused(line, size);
}

void delta_party_go(const char *invite)
{
	(void)invite;
}

int delta_party_follow(const struct delta_party *party, int title, long long seen, const char *current,
	int hosting, char *link, int link_size, char *line, int line_size)
{
	(void)party;
	(void)title;
	(void)seen;
	(void)current;
	(void)hosting;
	text_none(link, link_size);
	text_none(line, line_size);
	return DELTA_PARTY_FOLLOW_NONE;
}

const char *delta_party_rule_key(int rule)
{
	(void)rule;
	return "";
}

void delta_party_title_follows(int on)
{
	(void)on;
}

/* (what the player is doing, told to friends: no one) */
const char *delta_presence_activity_key(int activity)
{
	(void)activity;
	return "";
}

/* (delta_planned.c's: no Halo 3 matchmaking here, and so no ban from it) */
int delta_bans_matchmaking(int title, unsigned long long player, struct delta_ban *ban)
{
	(void)title;
	(void)player;
	if (ban)
		memset(ban, 0, sizeof(*ban));
	return DELTA_SERVICE_NOT_YET;
}

const char *delta_presence_lobby_key(int lobby)
{
	(void)lobby;
	return "";
}

void browser_presence_activity(int title, int activity, int lobby)
{
	(void)title;
	(void)activity;
	(void)lobby;
}

/* (the invite of a Halo 2 game hosted or joined, for a party's members:
the browser plays Halo 2 alone) */
int p2p_hosting_invite(char *text, int size)
{
	return text_none(text, size);
}

int p2p_joined_invite(char *text, int size)
{
	return text_none(text, size);
}

int delta_config_motd(int title, char *heading, int heading_size, char *line, int line_size, unsigned int *serial)
{
	(void)title;
	text_none(heading, heading_size);
	text_none(line, line_size);
	if (serial)
		*serial = 0;
	return 0;
}

int delta_config_tip(int title, unsigned int pick, char *text, int size)
{
	(void)title;
	(void)pick;
	return text_none(text, size);
}

int delta_identity_user(int title, int local, const char *local_name, struct delta_identity_user *user)
{
	(void)title;
	(void)local;
	(void)local_name;
	if (user)
		memset(user, 0, sizeof(*user));
	return 0;
}

int delta_playlists_line(int title, char *text, int size)
{
	(void)title;
	return text_none(text, size);
}

/* (a host's files are not known to differ from this page's: the game's own
map checks still hold) */
int delta_content_check(int title, unsigned long host, unsigned long mine)
{
	(void)title;
	(void)host;
	(void)mine;
	return 0;
}

int delta_content_refused(int verdict)
{
	(void)verdict;
	return 0;
}

int delta_content_refusal(int title, int verdict, unsigned long host, unsigned long mine, const char *map_title,
	char *text, int size)
{
	(void)title;
	(void)verdict;
	(void)host;
	(void)mine;
	(void)map_title;
	return text_none(text, size);
}

int delta_content_other_set_playable(int title, unsigned long host, unsigned long mine, const char *map_file)
{
	(void)title;
	(void)host;
	(void)mine;
	(void)map_file;
	return 0;
}

/* (custom maps: the Steam Workshop's, which the page has none of; played
alone, no identity is sent or checked) */
int delta_content_custom_pack(char *name, const struct delta_content_custom *custom)
{
	(void)name;
	(void)custom;
	return 0;
}

int delta_content_custom_unpack(const char *name, struct delta_content_custom *custom)
{
	(void)name;
	if (custom)
		memset(custom, 0, sizeof(*custom));
	return 0;
}

int delta_content_custom_check(int title, unsigned long host, const struct delta_content_custom *host_custom,
	unsigned long mine, const struct delta_content_custom *mine_custom)
{
	(void)title;
	(void)host;
	(void)host_custom;
	(void)mine;
	(void)mine_custom;
	return 0;
}

int delta_content_custom_refusal(int title, int verdict, unsigned long host,
	const struct delta_content_custom *host_custom, unsigned long mine, const struct delta_content_custom *mine_custom,
	const char *map_title, char *text, int size)
{
	(void)title;
	(void)verdict;
	(void)host;
	(void)host_custom;
	(void)mine;
	(void)mine_custom;
	(void)map_title;
	return text_none(text, size);
}

/* (a dedicated server's, which the browser never is: memory given back after
a level loads, h2_host_compat.c and xbox_memory.c) */
unsigned long h2_heap_trim(void)
{
	return 0;
}

unsigned long platform_contiguous_trim(void)
{
	return 0;
}

#endif
