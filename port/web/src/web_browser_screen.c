/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
WEB_BROWSER_SCREEN.C

This fork's: the browser build's Online Games, the Multiplayer menu's ONLINE
GAMES (source/interface/ui_widget.c, HALO_CONSOLE_ONLINE_GAMES): a screen of
code over the menus, as the native builds' (port/linux/game/browser_screen.c,
which needs their overlay, downloads and Delta profile), drawn in the menus'
own fonts.

Its games are the Play online panel's (web_public_games.c): the public games
other browsers host, internet play's, and those only ChupathingyCE's game
list has. While it is up the page fetches them (p2p_lobby_browsing). A joins
the game chosen: the page takes its invite (web_join_invite), shows how the
join goes and says why one fails.

It is compiled as the game's units are (tools/browser_build.py).
*/

#include "cseries.h"
#include "cseries/cseries_windows.h"
#include "cutscene/cinematics.h"
#include "halo_server_browser.h"
#include "halo_ui_map_list.h"
#include "halo_ui_pointer.h"
#include "input/input.h"
#include "interface/event_manager.h"
#include "interface/ui_widget.h"
#include "rasterizer/rasterizer.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "text/font_group.h"
#include "halo_port_limits.h"
#include "../../linux/src/p2p.h"

/* ---------- constants */

enum
{
	/* (event_manager.c's and draw_string.c's, which they keep to themselves) */
	SCREEN_EVENT_LEFT_STICK = 1,
	SCREEN_EVENT_BUTTON = 3,
	SCREEN_TEXT_LEFT = 0,
	SCREEN_TEXT_CENTERED = 2,
	/* (ui_widget.c's sounds) */
	SCREEN_SOUND_CURSOR = 1,
	SCREEN_SOUND_FORWARD,
	SCREEN_SOUND_BACK,
	SCREEN_SOUND_FAILURE,

	MAXIMUM_SCREEN_GAMES = 96,
	/* the games are read again this often (milliseconds) */
	READ_INTERVAL = 500,
	/* a list still empty after this long says there are none */
	LOOKING_TIME = 6000,
	MESSAGE_TIME = 6000,
	/* a direction held: one step, a wait, then steps at this pace */
	HELD_DELAY = 400,
	HELD_REPEAT = 110,
	/* (without an event of it for this long, it was let go) */
	HELD_GAP = 150,

	/* the list, in the menus' 640x480 */
	ROWS = 10,
	LIST_LEFT = 44,
	LIST_RIGHT = 596,
	LIST_TOP = 112,
	ROW_HEIGHT = 26,
	NAME_X = 54,
	MAP_X = 262,
	TYPE_X = 420,
	PLAYERS_X = 534,
	MESSAGE_Y = 380,
	LEGEND_TOP = 408,
	LEGEND_BOTTOM = 440,
	JOIN_X = 60,
	BACK_X = 470,
};

/* ---------- prototypes */

void platform_log(char const *format, ...);
/* port/common/input/host/xinput_sdl.c: the device last used, 0 the keyboard */
int platform_prompt_scheme(void);
/* port/web/src/web_public_games.c */
int web_public_rooms_games(struct p2p_listing *games, int maximum_count);
int web_games_name_blocked(struct p2p_listing const *game);
/* port/web/src/web_delta_list.c */
int web_delta_list_add_games(struct p2p_listing *games, int count, int maximum);
int web_delta_list_dedicated(char const *invite);

/* ---------- globals */

static struct
{
	boolean active;
	unsigned long opened;
	unsigned long read;
	short count;
	short selected;
	short top;
	/* the player has chosen a row (it then stays chosen as games come) */
	boolean chosen;
	/* the direction held (its step), since when, and its last step */
	short held_step;
	unsigned long held_since;
	unsigned long held_last;
	unsigned long held_heard;
	char message[160];
	unsigned long message_time;
} online_screen;

static struct p2p_listing screen_games[MAXIMUM_SCREEN_GAMES];

/* ---------- private code */

static boolean game_version_joined(
	struct p2p_listing const *game)
{
	return !game->version || (game->version >= delta_legacy_minimum() && game->version <= delta_legacy_maximum());
}

static void screen_say(
	char const *text)
{
	csstrncpy(online_screen.message, text, sizeof(online_screen.message) - 1);
	online_screen.message[sizeof(online_screen.message) - 1] = 0;
	online_screen.message_time = system_milliseconds();
}

static void screen_keep_selected_shown(
	void)
{
	online_screen.selected = (short)PIN(online_screen.selected, 0, MAX(online_screen.count - 1, 0));
	if (online_screen.selected < online_screen.top)
		online_screen.top = online_screen.selected;
	if (online_screen.selected >= online_screen.top + ROWS)
		online_screen.top = (short)(online_screen.selected - ROWS + 1);
	online_screen.top = (short)PIN(online_screen.top, 0, MAX(online_screen.count - ROWS, 0));
}

/* the most players first, those of another version last, equal ones as they
came (p2p_lobby_sort's order; it takes a room or a listed game, which say no
network version, for another version's) */
static void screen_sort_games(
	void)
{
	static struct p2p_listing game;
	short index;

	for (index = 1; index < online_screen.count; index++)
	{
		short place = index;
		boolean joined;

		game = screen_games[index];
		joined = game_version_joined(&game);
		while (place > 0)
		{
			struct p2p_listing const *before = &screen_games[place - 1];
			boolean before_joined = game_version_joined(before);

			if (before_joined != joined ? before_joined : before->player_count >= game.player_count)
				break;
			screen_games[place] = screen_games[place - 1];
			place--;
		}
		if (place != index)
			screen_games[place] = game;
	}
}

/* the games found, the one chosen kept (by its invite) as others come and go */
static void screen_read_games(
	void)
{
	char chosen[P2P_LISTING_INVITE_SIZE];
	int rooms, natives;
	short index;

	chosen[0] = 0;
	if (online_screen.chosen && online_screen.selected < online_screen.count)
		csmemcpy(chosen, screen_games[online_screen.selected].invite, sizeof(chosen));
	rooms = web_public_rooms_games(screen_games, MAXIMUM_SCREEN_GAMES);
	natives = p2p_lobby_games(screen_games + rooms, MAXIMUM_SCREEN_GAMES - rooms);
	online_screen.count = (short)web_delta_list_add_games(screen_games, rooms + natives, MAXIMUM_SCREEN_GAMES);
	online_screen.read = system_milliseconds();
	for (index = 0; index < online_screen.count; index++)
	{
		if (web_games_name_blocked(&screen_games[index]))
			screen_games[index--] = screen_games[--online_screen.count];
	}
	screen_sort_games();
	for (index = 0; chosen[0] && index < online_screen.count; index++)
	{
		if (!csstrcmp(screen_games[index].invite, chosen))
		{
			online_screen.selected = index;
			break;
		}
	}
	screen_keep_selected_shown();
}

static void screen_close(
	void)
{
	online_screen.active = FALSE;
	p2p_lobby_browse(FALSE);
}

static void screen_move(
	short step)
{
	short from = online_screen.selected;

	if (!online_screen.count)
		return;
	online_screen.chosen = TRUE;
	/* (one step goes round the list's ends, a page stops at them) */
	if (step == 1 || step == -1)
		online_screen.selected = (short)((from + step + online_screen.count) % online_screen.count);
	else
		online_screen.selected = (short)(from + step);
	screen_keep_selected_shown();
	if (online_screen.selected != from)
	{
		ui_play_audio_feedback_sound(SCREEN_SOUND_CURSOR);
		platform_log("web online: chosen: %s", screen_games[online_screen.selected].name);
	}
}

/* a direction held this frame (a button held is an event each frame) */
static void screen_held_step(
	short step)
{
	unsigned long now = system_milliseconds();

	boolean pressed = online_screen.held_step != step || now - online_screen.held_heard > HELD_GAP;

	online_screen.held_heard = now;
	if (pressed)
	{
		online_screen.held_step = step;
		online_screen.held_since = now;
	}
	else if (now - online_screen.held_since < HELD_DELAY || now - online_screen.held_last < HELD_REPEAT)
		return;
	online_screen.held_last = now;
	screen_move(step);
}

static void screen_join(
	void)
{
	struct p2p_listing const *game;
	wchar_t blocked[256];
	char const *why = NULL;

	if (online_screen.selected >= online_screen.count)
		return;
	game = &screen_games[online_screen.selected];
	if (game->locked || !game->invite[0])
		why = "This game has a password, which the browser can't ask for yet.";
	else if (!game_version_joined(game))
		why = "This game runs another version of the game.";
	else if (!game->open)
		why = "This game is full, or takes no more players.";
	else if (server_browser_map_blocked(game->map, blocked, NUMBEROF(blocked)))
		why = "This site does not have the map this game is on. Try again when it changes.";
	if (!why)
	{
		platform_log("web online: joining %s from the Online Games screen", game->name);
		if (p2p_join_listing(game))
		{
			ui_play_audio_feedback_sound(SCREEN_SOUND_FORWARD);
			screen_close();
			return;
		}
		why = "That game can't be joined any more.";
	}
	platform_log("web online: %s not joined: %s", game->name, why);
	ui_play_audio_feedback_sound(SCREEN_SOUND_FAILURE);
	screen_say(why);
}

/* a line of text from x0 to x1 (cut there), in a menu font */
static void screen_text(
	char const *font,
	short x0,
	short x1,
	short y,
	short justification,
	real_argb_color const *color,
	char const *text)
{
	rectangle2d bounds;

	bounds.x0 = x0;
	bounds.x1 = x1;
	bounds.y0 = y;
	bounds.y1 = (short)(y + 30);
	draw_string_set_draw_mode(tag_loaded(FONT_GROUP_TAG, font), NONE, justification, 0, color);
	rasterizer_draw_string(&bounds, &bounds, NULL, 0, text);
}

/* a name cut to a column's width: the fonts are not of one width, so by
their widest usual letters */
static char const *screen_cut(
	char *text,
	short length)
{
	if ((short)csstrlen(text) > length)
	{
		text[length - 2] = 0;
		csstrcat(text, "..");
	}
	return text;
}

static void screen_map_name(
	struct p2p_listing const *game,
	char *text,
	short size)
{
	/* (the Xbox's own maps, whose files' names the list gives) */
	static char const *const xbox_names[][2] =
	{
		{ "beavercreek", "Battle Creek" }, { "bloodgulch", "Blood Gulch" }, { "boardingaction", "Boarding Action" },
		{ "carousel", "Derelict" }, { "chillout", "Chill Out" }, { "damnation", "Damnation" },
		{ "hangemhigh", "Hang 'Em High" }, { "longest", "Longest" }, { "prisoner", "Prisoner" },
		{ "putput", "Chiron TL34" }, { "ratrace", "Rat Race" }, { "sidewinder", "Sidewinder" }, { "wizard", "Wizard" },
	};
	wchar_t name[64];
	char const *file = game->map;
	short index;

	for (index = 0; game->map[index]; index++)
	{
		if (game->map[index] == '\\' || game->map[index] == '/')
			file = game->map + index + 1;
	}
	for (index = 0; index < (short)NUMBEROF(xbox_names); index++)
	{
		if (!csstrcmp(file, xbox_names[index][0]))
		{
			csstrncpy(text, xbox_names[index][1], size - 1);
			text[size - 1] = 0;
			return;
		}
	}
	name[0] = 0;
	ui_map_list_map_name(game->map, name, NUMBEROF(name));
	for (index = 0; index < size - 1 && index < (short)NUMBEROF(name) && name[index]; index++)
		text[index] = (char)(name[index] < 0x80 ? name[index] : '?');
	text[index] = 0;
	if (!text[0])
	{
		csstrncpy(text, file, size - 1);
		text[size - 1] = 0;
	}
}

static short screen_row_at(
	short x,
	short y)
{
	short row = (short)((y - LIST_TOP) / ROW_HEIGHT);

	if (x < LIST_LEFT || x >= LIST_RIGHT || y < LIST_TOP || row >= ROWS || online_screen.top + row >= online_screen.count)
		return NONE;
	return (short)(online_screen.top + row);
}

/* ---------- public code */

boolean browser_screen_active(
	void)
{
	return online_screen.active;
}

void browser_screen_open(
	void)
{
	csmemset(&online_screen, 0, sizeof(online_screen));
	online_screen.active = TRUE;
	online_screen.opened = system_milliseconds();
	p2p_lobby_browse(TRUE);
	screen_read_games();
	/* (the press that opened it is not also its own) */
	event_manager_flush();
	platform_log("web online: the Online Games screen open");
}

/* (a download offered over the menus: the browser takes maps from the site) */
boolean browser_screen_open_map_offer(
	void)
{
	return FALSE;
}

/* each frame the menus run while it is up (ui_widget.c's process_ui_widgets) */
void browser_screen_process(
	void)
{
	struct event_record event;

	/* (the page's own panel, opened and closed over it, ends its listings) */
	if (!p2p_lobby_browsing())
		p2p_lobby_browse(TRUE);
	if (system_milliseconds() - online_screen.read >= READ_INTERVAL)
		screen_read_games();
	while (online_screen.active && get_next_event(&event, NONE))
	{
		short step = 0;

		if (event.type == SCREEN_EVENT_LEFT_STICK)
		{
			/* (a stick pushed is an event again only now and then: a step each) */
			if (event.data.stick.y == SHORT_MAX || event.data.stick.y == SHORT_MIN)
				screen_move((short)(event.data.stick.y == SHORT_MAX ? -1 : 1));
			else if (event.data.stick.x == SHORT_MAX || event.data.stick.x == SHORT_MIN)
				screen_move((short)(event.data.stick.x == SHORT_MAX ? ROWS : -ROWS));
			continue;
		}
		if (event.type != SCREEN_EVENT_BUTTON)
			continue;
		switch (event.data.button.index)
		{
		case _gamepad_binary_button_dpad_up:
			step = -1;
			break;
		case _gamepad_binary_button_dpad_down:
			step = 1;
			break;
		case _gamepad_binary_button_dpad_left:
			step = -ROWS;
			break;
		case _gamepad_binary_button_dpad_right:
			step = ROWS;
			break;
		}
		if (step)
			screen_held_step(step);
		/* (the others once a press: the A that opened the screen, still
		held, would join its first game) */
		else if (event.data.button.value == 1)
		{
			switch (event.data.button.index)
			{
			case _gamepad_analog_button_a:
			case _gamepad_binary_button_start:
				screen_join();
				break;
			case _gamepad_analog_button_b:
			case _gamepad_binary_button_back:
				ui_play_audio_feedback_sound(SCREEN_SOUND_BACK);
				screen_close();
				break;
			}
		}
	}
	/* (the menu behind takes nothing) */
	event_manager_flush();
}

/* the mouse's, or a finger's: a row under the mouse is chosen, and a click
on the chosen one joins it (a finger's first tap chooses); the legends are
their buttons */
void browser_screen_pointer(
	struct halo_ui_pointer const *pointer)
{
	short row;

	if (pointer->wheel_steps)
		screen_move((short)(pointer->wheel_steps > 0 ? -1 : 1));
	if (pointer->moved && !pointer->touch)
	{
		row = screen_row_at(pointer->x, pointer->y);
		if (row != NONE)
		{
			online_screen.selected = row;
			online_screen.chosen = TRUE;
		}
	}
	if (pointer->right_clicks)
	{
		ui_play_audio_feedback_sound(SCREEN_SOUND_BACK);
		screen_close();
		return;
	}
	if (!pointer->left_clicks)
		return;
	row = screen_row_at(pointer->click_x, pointer->click_y);
	if (row != NONE)
	{
		if (row == online_screen.selected)
			screen_join();
		else
		{
			online_screen.selected = row;
			online_screen.chosen = TRUE;
			ui_play_audio_feedback_sound(SCREEN_SOUND_CURSOR);
		}
	}
	else if (pointer->click_y >= LEGEND_TOP - 8 && pointer->click_y < LEGEND_BOTTOM + 8)
	{
		if (pointer->click_x < JOIN_X + 110)
			screen_join();
		else if (pointer->click_x >= BACK_X - 10)
		{
			ui_play_audio_feedback_sound(SCREEN_SOUND_BACK);
			screen_close();
		}
	}
}

void browser_screen_render(
	void)
{
	real_argb_color const title_color = { 1.0f, 0.9f, 0.93f, 0.99f };
	real_argb_color const head_color = { 1.0f, 0.4f, 0.68f, 0.95f };
	real_argb_color const row_color = { 1.0f, 0.62f, 0.76f, 0.93f };
	real_argb_color const chosen_color = { 1.0f, 1.0f, 1.0f, 1.0f };
	real_argb_color const closed_color = { 1.0f, 0.42f, 0.48f, 0.56f };
	real_argb_color const message_color = { 1.0f, 1.0f, 0.82f, 0.45f };
	/* (the icons would name the keys that A and B have in play, not the
	menus': Enter or Space, and Escape or Backspace) */
	boolean keyboard = platform_prompt_scheme() == 0;
	rectangle2d bounds;
	char text[160];
	short row;

	/* (wider than the menus' 640, for wide screens) */
	bounds.x0 = -400;
	bounds.x1 = 1040;
	bounds.y0 = 0;
	bounds.y1 = 480;
	draw_quad(&bounds, 0x90000814);
	screen_text("ui\\large_ui", LIST_LEFT, LIST_RIGHT, 44, SCREEN_TEXT_LEFT, &title_color, "ONLINE GAMES");
	screen_text("ui\\small_ui", NAME_X, MAP_X, 86, SCREEN_TEXT_LEFT, &head_color, "NAME");
	screen_text("ui\\small_ui", MAP_X, TYPE_X, 86, SCREEN_TEXT_LEFT, &head_color, "MAP");
	screen_text("ui\\small_ui", TYPE_X, PLAYERS_X, 86, SCREEN_TEXT_LEFT, &head_color, "GAME");
	screen_text("ui\\small_ui", PLAYERS_X, LIST_RIGHT + 30, 86, SCREEN_TEXT_LEFT, &head_color, "PLAYERS");
	for (row = 0; row < ROWS && online_screen.top + row < online_screen.count; row++)
	{
		short index = (short)(online_screen.top + row);
		struct p2p_listing const *game = &screen_games[index];
		boolean chosen = index == online_screen.selected;
		short y = (short)(LIST_TOP + row * ROW_HEIGHT);
		real_argb_color const *color = chosen ? &chosen_color :
			game->locked || !game->open || !game_version_joined(game) ? &closed_color : &row_color;

		bounds.x0 = LIST_LEFT;
		bounds.x1 = LIST_RIGHT;
		bounds.y0 = y;
		bounds.y1 = (short)(y + ROW_HEIGHT - 2);
		draw_quad(&bounds, chosen ? 0xC01C5FA8 : 0x60081C34);
		csstrncpy(text, game->name[0] ? game->name : "Game", sizeof(text) - 1);
		text[sizeof(text) - 1] = 0;
		screen_text("ui\\small_ui", NAME_X, MAP_X - 6, (short)(y + 2), SCREEN_TEXT_LEFT, color, screen_cut(text, 24));
		screen_map_name(game, text, sizeof(text));
		screen_text("ui\\small_ui", MAP_X, TYPE_X - 6, (short)(y + 2), SCREEN_TEXT_LEFT, color, screen_cut(text, 18));
		csstrncpy(text, game->gametype, sizeof(text) - 1);
		text[sizeof(text) - 1] = 0;
		screen_text("ui\\small_ui", TYPE_X, PLAYERS_X - 6, (short)(y + 2), SCREEN_TEXT_LEFT, color, screen_cut(text, 13));
		sprintf(text, "%d/%d", game->player_count, game->maximum_player_count);
		screen_text("ui\\small_ui", PLAYERS_X, LIST_RIGHT, (short)(y + 2), SCREEN_TEXT_LEFT, color, text);
	}
	if (!online_screen.count)
	{
		screen_text("ui\\small_ui", LIST_LEFT, LIST_RIGHT, 220, SCREEN_TEXT_CENTERED, &row_color,
			!p2p_lobby_browsing() ? "Public games are turned off in Network Setup." :
			system_milliseconds() - online_screen.opened < LOOKING_TIME ? "Looking for games..." :
			"No games right now. Host one: SYSTEM LINK PLAY, then CREATE GAME.");
	}
	if (online_screen.message[0] && system_milliseconds() - online_screen.message_time < MESSAGE_TIME)
	{
		screen_text("ui\\small_ui", LIST_LEFT, LIST_RIGHT, MESSAGE_Y, SCREEN_TEXT_CENTERED, &message_color,
			online_screen.message);
	}
	else if (online_screen.selected < online_screen.count)
	{
		struct p2p_listing const *game = &screen_games[online_screen.selected];

		sprintf(text, "%s%s  -  %d of %d", game->dedicated || game->listed_dedicated ||
			web_delta_list_dedicated(game->invite) ? "Dedicated server" : "Hosted by a player",
			game->locked ? ", has a password" : !game_version_joined(game) ? ", another version" :
			!game->open ? ", full" : game->in_progress ? ", in progress" : ", in the lobby",
			online_screen.selected + 1, online_screen.count);
		screen_text("ui\\small_ui", LIST_LEFT, LIST_RIGHT, MESSAGE_Y, SCREEN_TEXT_CENTERED, &row_color, text);
	}
	bounds.x0 = JOIN_X;
	bounds.x1 = 320;
	bounds.y0 = LEGEND_TOP;
	bounds.y1 = LEGEND_BOTTOM;
	draw_string_set_draw_mode(tag_loaded(FONT_GROUP_TAG, "ui\\small_ui"), NONE, SCREEN_TEXT_LEFT, 0, &chosen_color);
	if (online_screen.count)
		draw_string_and_hack_in_icons(&bounds, NULL, NULL, 0, keyboard ? L"JOIN (Enter)" : L"%a-button=JOIN", FALSE);
	bounds.x0 = BACK_X;
	bounds.x1 = 640;
	draw_string_set_draw_mode(tag_loaded(FONT_GROUP_TAG, "ui\\small_ui"), NONE, SCREEN_TEXT_LEFT, 0, &chosen_color);
	draw_string_and_hack_in_icons(&bounds, NULL, NULL, 0, keyboard ? L"BACK (Esc)" : L"%b-button=BACK", FALSE);
}

/* ---------- the native builds' other screens of code

(ui_widget.c asks for them together with Online Games; the browser build has
none of them) */

void profile_screen_render(void) { }
boolean profile_screen_active(void) { return FALSE; }
void profile_screen_process(void) { }
void controls_screen_render(void) { }
boolean controls_screen_active(void) { return FALSE; }
void controls_screen_update(boolean menu_open) { (void)menu_open; }
void controls_screen_process(void) { }
void moderation_screen_render(void) { }
boolean moderation_screen_active(void) { return FALSE; }
void moderation_screen_update(boolean menu_open) { (void)menu_open; }
void moderation_screen_process(void) { }
void invite_prompt_render(void) { }
