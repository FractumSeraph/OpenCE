/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The server browser's public games (Join Game > Server Browser) in a browser.

Native hosts list their public games on internet play's MQTT brokers
(port/linux/src/p2p_lobby.c). A page cannot reach those, and the browser
build runs without p2p.c's thread (HALO_NET_ONLINE is off: no UDP), so:
- the site's server subscribes for the page and relays the listings as they
  came (HaloWeb/server/public-games.mjs; online_client.js polls it while the
  server browser is open and hands each one to web_public_games_heard);
- p2p_lobby.c takes them as from a broker, checks their signatures and
  lists them (web_public_games_update stands in for the p2p thread's pass);
- joining one (p2p_join_invite) hands its halo://join invite to the page,
  which joins it through the native gateway like a pasted link. */

#include "p2p_internal.h"

#include <emscripten/emscripten.h>

void platform_log(const char *format, ...);
#include <stdio.h>
#include <string.h>

enum
{
	SLOT_TEXT_SIZE = 2 * P2P_KEY_HASH_SIZE,
	MAXIMUM_PAYLOAD = 512,
	INVITE_BYTES = P2P_KEY_HASH_SIZE + P2P_TOKEN_SIZE,
};

/* the page writes a slot's key hash (in hex) and the listing here, then
calls web_public_games_heard: only the page's thread uses it */
static unsigned char heard_buffer[SLOT_TEXT_SIZE + MAXIMUM_PAYLOAD];

EMSCRIPTEN_KEEPALIVE unsigned char *web_public_games_buffer(void)
{
	return heard_buffer;
}

EMSCRIPTEN_KEEPALIVE int web_public_games_buffer_size(void)
{
	return (int)sizeof(heard_buffer);
}

/* whether the server browser is open (and so wants listings) */
EMSCRIPTEN_KEEPALIVE int web_public_games_browsing(void)
{
	return p2p_lobby_browsing();
}

EMSCRIPTEN_KEEPALIVE void web_public_games_heard(int size, int retained)
{
	char slot[SLOT_TEXT_SIZE + 1];

	if (size <= 0 || size > MAXIMUM_PAYLOAD)
		return;
	memcpy(slot, heard_buffer, SLOT_TEXT_SIZE);
	slot[SLOT_TEXT_SIZE] = 0;
	pthread_mutex_lock(&p2p_lock);
	p2p_lobby_slot_heard(slot, heard_buffer + SLOT_TEXT_SIZE, size, retained != 0);
	pthread_mutex_unlock(&p2p_lock);
}

/* the listings heard, their signatures checked (a few each call, as the p2p
thread's pass does), and those not heard for a while dropped */
EMSCRIPTEN_KEEPALIVE void web_public_games_update(void)
{
	pthread_mutex_lock(&p2p_lock);
	p2p_lobby_update(NULL, 0, 0);
	pthread_mutex_unlock(&p2p_lock);
}

/* ---------- browsers' public games

Games other browsers host from the game's own menus as PUBLIC (src/
web_online_ui.c) are on the lobby service's list (GET /v1/public-rooms),
which online_client.js reads with the native ones and hands here, one at a
time between web_public_rooms_begin and _end. The server browser shows them
after the native games (web_public_rooms_games, menu_functions.c), each with
"web:<room id>" for its invite: joining one asks the page to join that
room (web_join_invite). */

enum { MAXIMUM_WEB_ROOMS = 64, WEB_ROOM_TEXT_BYTES = 192 };

static struct p2p_listing web_rooms[MAXIMUM_WEB_ROOMS], web_rooms_coming[MAXIMUM_WEB_ROOMS];
static int web_room_count, web_rooms_coming_count;
/* the page writes a room's id, name, map and gametype here (each ended by a
zero) before web_public_rooms_add */
static char web_room_text[WEB_ROOM_TEXT_BYTES];

EMSCRIPTEN_KEEPALIVE char *web_public_rooms_buffer(void)
{
	return web_room_text;
}

EMSCRIPTEN_KEEPALIVE int web_public_rooms_buffer_size(void)
{
	return (int)sizeof(web_room_text);
}

EMSCRIPTEN_KEEPALIVE void web_public_rooms_begin(void)
{
	web_rooms_coming_count = 0;
}

/* (the next text of web_room_text, cut to fit; NULL past its end) */
static const char *room_text(const char **cursor, const char *end)
{
	const char *text = *cursor;

	if (text >= end)
		return NULL;
	while (*cursor < end && **cursor)
		(*cursor)++;
	if (*cursor >= end)
		return NULL;
	(*cursor)++;
	return text;
}

EMSCRIPTEN_KEEPALIVE void web_public_rooms_add(int players, int maximum, int open, int in_progress, int has_teams)
{
	const char *cursor = web_room_text, *end = web_room_text + sizeof(web_room_text);
	const char *id = room_text(&cursor, end), *name = room_text(&cursor, end);
	const char *map = room_text(&cursor, end), *gametype = room_text(&cursor, end);
	struct p2p_listing *room;

	if (!id || !name || !map || !gametype || !*id || strlen(id) + 4 >= sizeof(room->invite) ||
		web_rooms_coming_count >= MAXIMUM_WEB_ROOMS)
	{
		return;
	}
	room = &web_rooms_coming[web_rooms_coming_count++];
	memset(room, 0, sizeof(*room));
	snprintf(room->invite, sizeof(room->invite), "web:%s", id);
	snprintf(room->name, sizeof(room->name), "%s", name);
	snprintf(room->map, sizeof(room->map), "%s", map);
	snprintf(room->gametype, sizeof(room->gametype), "%s", gametype);
	room->player_count = (unsigned char)(players < 0 ? 0 : players > 255 ? 255 : players);
	room->maximum_player_count = (unsigned char)(maximum < 0 ? 0 : maximum > 255 ? 255 : maximum);
	room->open = open != 0;
	room->in_progress = in_progress != 0;
	room->has_teams = has_teams != 0;
	/* (its engine, from the game type's name the page has: the Server
	Browser's Game column names a listing by its engine, ChupathingyCE's
	menu_functions.c, which takes 0 for network co-op) */
	{
		static const struct { const char *word; unsigned char engine; } engines[] = {
			{ "co-op", 0 }, { "coop", 0 }, { "ctf", 1 }, { "capture", 1 }, { "slayer", 2 }, { "oddball", 3 },
			{ "ball", 3 }, { "king", 4 }, { "hill", 4 }, { "race", 5 },
		};
		char lower[sizeof(room->gametype)];
		size_t index;

		for (index = 0; index + 1 < sizeof(lower) && gametype[index]; index++)
			lower[index] = (char)(gametype[index] >= 'A' && gametype[index] <= 'Z' ? gametype[index] + 32 : gametype[index]);
		lower[index] = 0;
		room->engine_type = 2;
		for (index = 0; index < sizeof(engines) / sizeof(engines[0]); index++)
		{
			if (strstr(lower, engines[index].word))
			{
				room->engine_type = engines[index].engine;
				break;
			}
		}
	}
	room->ping = -1;
	/* (its identifier, which the browser marks a failed join by: the room
	id's first bytes) */
	memcpy(room->identifier, id, strlen(id) < sizeof(room->identifier) ? strlen(id) : sizeof(room->identifier));
}

EMSCRIPTEN_KEEPALIVE void web_public_rooms_end(void)
{
	pthread_mutex_lock(&p2p_lock);
	memcpy(web_rooms, web_rooms_coming, sizeof(web_rooms[0]) * (size_t)web_rooms_coming_count);
	web_room_count = web_rooms_coming_count;
	pthread_mutex_unlock(&p2p_lock);
}

/* the browsers' public games, after p2p_lobby_games' native ones (the
server browser's list: menu_functions.c); returns how many it copied */
int web_public_rooms_games(struct p2p_listing *games, int maximum_count)
{
	int count;

	if (maximum_count <= 0)
		return 0;
	pthread_mutex_lock(&p2p_lock);
	count = web_room_count < maximum_count ? web_room_count : maximum_count;
	memcpy(games, web_rooms, sizeof(games[0]) * (size_t)count);
	pthread_mutex_unlock(&p2p_lock);
	return count;
}

static int hex_digit(char c)
{
	if (c >= '0' && c <= '9')
		return c - '0';
	if (c >= 'a' && c <= 'f')
		return c - 'a' + 10;
	if (c >= 'A' && c <= 'F')
		return c - 'A' + 10;
	return -1;
}

/* p2p_join_invite's, in a browser: the invite to the page (its bytes, as
eight numbers: the game's thread cannot hand the page a string it keeps) */
int web_join_invite(const char *text)
{
	static const char prefix[] = "halo://join/";
	unsigned char bytes[INVITE_BYTES];
	unsigned long words[INVITE_BYTES / 4];
	int index;

	/* (a browser's public game: its room, which the page joins by its id) */
	if (text && !strncmp(text, "web:", 4) && text[4])
	{
		static char room_id[P2P_LISTING_INVITE_SIZE];

		snprintf(room_id, sizeof(room_id), "%s", text + 4);
		platform_log("web online: joining the public room %s", room_id);
		/* (sync: room_id is reused) */
		MAIN_THREAD_EM_ASM({
			if (typeof window !== "undefined" && window.HaloOnline && window.HaloOnline.joinPublicRoom)
				window.HaloOnline.joinPublicRoom(UTF8ToString($0));
		}, room_id);
		return 1;
	}
	if (!text || strncmp(text, prefix, sizeof(prefix) - 1) || strlen(text) != sizeof(prefix) - 1 + 2 * INVITE_BYTES)
		return 0;
	text += sizeof(prefix) - 1;
	for (index = 0; index < INVITE_BYTES; index++)
	{
		int high = hex_digit(text[2 * index]), low = hex_digit(text[2 * index + 1]);

		if (high < 0 || low < 0)
			return 0;
		bytes[index] = (unsigned char)(high << 4 | low);
	}
	for (index = 0; index < INVITE_BYTES / 4; index++)
	{
		words[index] = (unsigned long)bytes[4 * index] << 24 | (unsigned long)bytes[4 * index + 1] << 16 |
			(unsigned long)bytes[4 * index + 2] << 8 | bytes[4 * index + 3];
	}
	MAIN_THREAD_ASYNC_EM_ASM({
		var word = function(value) { return ((value >>> 0) + 0x100000000).toString(16).slice(1); };
		var hex = word($0) + word($1) + word($2) + word($3) + word($4) + word($5) + word($6) + word($7);
		if (typeof window !== "undefined" && window.HaloOnline) window.HaloOnline.join("halo://join/" + hex);
	}, words[0], words[1], words[2], words[3], words[4], words[5], words[6], words[7]);
	return 1;
}

/* ---------- the page's games list

port (this fork): the Play online panel's list of games (online_client.js,
port/web/shell.html). The game's own is the Multiplayer menu's ONLINE GAMES
(web_browser_screen.c), of the same games. While the panel's list is
open the page asks for listings (web_games_list_browse: the fetches above
run while p2p_lobby_browsing says so), reads the games as text
(web_games_list_text) and joins one by its place in that text
(web_games_list_join): the browsers' public rooms first, then internet
play's games, then those only ChupathingyCE's game list has, as the Server
Browser had them. */

#include "halo_port_limits.h"
#include "web_delta_list.h"
#include "delta_chat.h"
#include "server_names.h"

enum { MAXIMUM_LIST_GAMES = 96, LIST_TEXT_BYTES = MAXIMUM_LIST_GAMES * 360 };

/* whether a game's name is on the blocked names list, whose games no build
lists (browser.c's; the built-in copy, server_names.h) */
int web_games_name_blocked(const struct p2p_listing *game)
{
	static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
	static struct server_names_list names;
	static int read;

	/* (the page's thread and the game's both ask) */
	pthread_mutex_lock(&lock);
	if (!read)
	{
		server_names_list_parse(&names, delta_chat_blocked_words, strlen(delta_chat_blocked_words));
		read = 1;
	}
	pthread_mutex_unlock(&lock);
	return server_names_list_blocked_text(&names, game->name_utf8[0] ? game->name_utf8 : game->name);
}

static struct p2p_listing list_games[MAXIMUM_LIST_GAMES];
static int list_game_count;
static char list_text[LIST_TEXT_BYTES];

EMSCRIPTEN_KEEPALIVE void web_games_list_browse(int on)
{
	platform_log("web online: the page's games list %s", on ? "open" : "closed");
	p2p_lobby_browse(on != 0);
}

/* (a game of a network version this build joins; 0: not known, a room's) */
static int list_game_joinable(const struct p2p_listing *game)
{
	return !game->version || (game->version >= delta_legacy_minimum() && game->version <= delta_legacy_maximum());
}

/* text as a JSON string's insides: printable, quotes and backslashes
escaped (control bytes left out) */
static size_t list_json_text(char *out, size_t size, const char *text)
{
	size_t length = 0;

	for (; text && *text && length + 3 < size; text++)
	{
		unsigned char c = (unsigned char)*text;

		if (c < 0x20 || c == 0x7f)
			continue;
		if (c == '"' || c == '\\')
			out[length++] = '\\';
		out[length++] = (char)c;
	}
	out[length] = 0;
	return length;
}

/* the games, as a JSON array: each one's place (the number joining it
takes), kind ("room", "native" or "list"), name, map, game type, players,
most players and flags. Read again each call (the page asks every few
seconds while the list is open) */
EMSCRIPTEN_KEEPALIVE char *web_games_list_text(void)
{
	size_t used = 0;
	int rooms, natives, index;

	if (p2p_lobby_browsing())
		web_public_games_update();
	rooms = web_public_rooms_games(list_games, MAXIMUM_LIST_GAMES);
	natives = p2p_lobby_games(list_games + rooms, MAXIMUM_LIST_GAMES - rooms);
	list_game_count = web_delta_list_add_games(list_games, rooms + natives, MAXIMUM_LIST_GAMES);
	used += (size_t)snprintf(list_text, sizeof(list_text), "[");
	for (index = 0; index < list_game_count && used + 400 < sizeof(list_text); index++)
	{
		const struct p2p_listing *game = &list_games[index];
		char name[2 * sizeof(game->name_utf8)], map[2 * sizeof(game->map)], gametype[2 * sizeof(game->gametype)];

		if (web_games_name_blocked(game))
			continue;
		list_json_text(name, sizeof(name), game->name_utf8[0] ? game->name_utf8 : game->name);
		list_json_text(map, sizeof(map), game->map);
		list_json_text(gametype, sizeof(gametype), game->gametype);
		used += (size_t)snprintf(list_text + used, sizeof(list_text) - used,
			"%s{\"i\":%d,\"kind\":\"%s\",\"name\":\"%s\",\"map\":\"%s\",\"gametype\":\"%s\",\"players\":%d,"
			"\"maximum\":%d,\"open\":%s,\"inProgress\":%s,\"locked\":%s,\"dedicated\":%s,\"joinable\":%s,"
			"\"failed\":%s}",
			used > 1 ? "," : "", index, index < rooms ? "room" : index < rooms + natives ? "native" : "list",
			name, map, gametype, game->player_count, game->maximum_player_count,
			game->open ? "true" : "false", game->in_progress ? "true" : "false",
			game->locked ? "true" : "false",
			game->dedicated || game->listed_dedicated || web_delta_list_dedicated(game->invite) ? "true" : "false",
			list_game_joinable(game) && game->invite[0] && !game->locked ? "true" : "false",
			game->failed ? "true" : "false");
	}
	snprintf(list_text + used, sizeof(list_text) - used, "]");
	return list_text;
}

/* joins the game at that place of the last web_games_list_text (the page
then joins it as an invite: web_join_invite); 0 if it cannot be joined
(gone, another network version, or a password game, which the page cannot
ask for) */
EMSCRIPTEN_KEEPALIVE int web_games_list_join(int index)
{
	const struct p2p_listing *game;

	if (index < 0 || index >= list_game_count)
		return 0;
	game = &list_games[index];
	if (!game->invite[0] || game->locked || !list_game_joinable(game))
		return 0;
	platform_log("web online: joining %s from the page's games list", game->name);
	return p2p_join_listing(game);
}
