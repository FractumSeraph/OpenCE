/*
SDL_PLATFORM.C

The SDL3 window, OpenGL context and event loop behind the Linux build.

The window is created with the Direct3D device (d3d8_gl.c) on the game's
main thread, which is also the only thread that pumps events. Keyboard and
mouse state gathered here feeds the controller emulation in xinput_sdl.c
and the debug keyboard that the game's console reads.
*/

#include "platform.h"
#ifdef HALO_STEAM_DECK
#include "steam_deck_model.h"
#endif
#include "sdl_platform.h"

#ifdef HALO_BROWSER
#include <emscripten/emscripten.h>
#endif
#include "gl.h"
/* (bgfx's switch, and the older drivers' path: XGPU_GL_LEGACY_AT_RUN_TIME) */
#include "xgpu.h"
#include "port_config.h"
#include "p2p.h"
#include "posix.h"
#include "port_mods.h"
#include "server_mode.h"
#include "server_master.h"
#include "player_link.h"
#include "xiso.h"
#ifndef HALO_ANDROID
#include "update.h"
#endif
#include "pc_disc.h"
#include "ce_installer.h"
#include "spv3_installer.h"
#include "touch_input.h"
#include "delta.h"
#include "shared_bans.h"
#include "networks_game.h"
#include "map_repo.h"
#include "crash_report.h"
#include "dualsense.h"
#include "../game/text_filter.h"
#include "network_gate.h"
#include "launcher.h"
#include "halo2_files.h"
#include "vrr.h"
#include "map_pack_folders.h"
/* (MCC's multiplayer set copied from maps_ce when it is the same:
data_download; the game's one SHA-256, content_sha256.c) */
#if !defined(HALO_ANDROID) && !defined(HALO_WEB)
#include "../game/content_sha256.h"
#define DATA_DOWNLOAD_SHA256 1
#endif
#include "../game/content_map_header.h"
#include "../game/game_assets.h"
#include "halo_keyboard.h"

#include <SDL3/SDL.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef HALO_WINDOWS
/* port/windows/src/win32_window.c, compiled with the Windows SDK */
void win32_window_borderless_apply(SDL_Window *window);
#endif
#ifdef HALO_ANDROID
#include <unistd.h>
#endif
#if !defined(_WIN32) && !defined(HALO_ANDROID)
#include <signal.h>
#include <errno.h>
#include <fcntl.h>
#include <time.h>
#include <unistd.h>
#endif
#ifdef HALO_GAME_BROWSER
#include "browser.h"
#endif
#if defined(__linux__) && !defined(HALO_ARM64_GUEST) && !defined(HALO_ANDROID)
#include <dlfcn.h>
#include <unistd.h>
#endif
#ifdef HALO_ANDROID
#include <errno.h>
#include <time.h>
#endif

static SDL_Window *platform_window;
static SDL_GLContext platform_gl_context;
static SDL_ThreadID platform_event_thread;
static BOOL platform_sdl_started = FALSE;
/* the game's window was asked for (platform_video_initialize): without one
after that, the game runs without a window (platform_pump_events) */
static BOOL platform_video_tried = FALSE;

#ifdef HALO_BROWSER
static struct
{
	double callback_start;
	double callback_total;
	double callback_maximum;
	unsigned long starts;
	unsigned long loops;
	unsigned long swaps;
	unsigned long over_budget;
	unsigned long stops;
	long stop_connection;
} web_frame_meter;
#endif

static struct platform_input_state input_state;
/* another window took the focus, and it hasn't come back (FALSE before the
first focus event: a window shown without the focus, a test's hidden one) */
static BOOL window_unfocused;

/* whether the game's window lost the focus to another (attract_mode.c:
its countdown waits while the player is away) */
BOOL platform_window_unfocused(void)
{
	return window_unfocused;
}
/* keys pressed since the last read, so a press and release between two
reads still counts as a press (input injected on Android, or a slow frame) */
static unsigned char keys_pressed[SDL_SCANCODE_COUNT];
/* The bound Screenshot action requests capture at the next presentation. */
static BOOL screenshot_requested;
/* likewise the mouse buttons pressed since the last read, so that a click
quicker than a frame still counts */
static unsigned char mouse_buttons_pressed[PLATFORM_MOUSE_BUTTON_COUNT];
#if !defined(HALO_ANDROID) || defined(HALO_BROWSER)
/* the menus' pointer (platform_ui_pointer_set_active), under input_lock */
static struct platform_ui_pointer ui_pointer;
/* the menus' pointer put in the middle as they open (platform_ui_pointer_set_active):
the move that warp sends isn't the player's, so it hovers nothing (it took the
focus off the item a screen opened on, like the level select's Workshop PLAY
level) */
static BOOL ui_pointer_warp_pending;
static float ui_pointer_warp_x, ui_pointer_warp_y;
static float ui_pointer_wheel;
/* (the guest builds, Android's and this fork's browser's, ask the host:
platform_menu_has_touchscreen) */
#if !defined(HALO_WEB) && !defined(HALO_ANDROID)
static int menu_has_direct_touch;
#endif
#endif
static pthread_mutex_t input_lock = PTHREAD_MUTEX_INITIALIZER;

/* (under input_lock) each gamepad's buttons pressed and triggers pulled since
the controller's last reading of it (platform_gamepad_presses_take), as
mouse_buttons_pressed is the mouse's: a tap pressed and let go of between two
readings (a slow frame) still counts as a press. By the gamepad's joystick
ID (never 0); triggers' bit 0 is the left, bit 1 the right; triggers_down,
which are past PLATFORM_GAMEPAD_TRIGGER_PRESSED now, so that a pull counts
once. From the OpenH1 team's fix (g0atbutt, OpenH1 0473c477). */
#define GAMEPAD_PRESSES_COUNT 8
/* a tap older than this many event pumps (each port's reading pumps once,
so a frame pumps up to four times) is let go untaken: a gamepad nobody
reads (not yet assigned, or a second pad in split menus) never fires a tap
from long ago once it is read */
#define GAMEPAD_TAP_PUMPS 8
static unsigned long gamepad_pumps;
typedef char gamepad_presses_buttons_fit[SDL_GAMEPAD_BUTTON_COUNT <= 32 ? 1 : -1];
static struct gamepad_presses
{
	Uint32 id;
	Uint32 buttons;
	unsigned int triggers;
	unsigned int triggers_down;
	/* (the pump of its last tap: gamepad_pumps) */
	unsigned long pump;
} gamepad_presses[GAMEPAD_PRESSES_COUNT];

/* a gamepad's presses, given a place first if it has none and add is set */
static struct gamepad_presses *gamepad_presses_find(Uint32 id, BOOL add)
{
	struct gamepad_presses *empty = NULL;
	int index;

	if (!id)
		return NULL;
	for (index = 0; index < GAMEPAD_PRESSES_COUNT; index++)
	{
		if (gamepad_presses[index].id == id)
			return &gamepad_presses[index];
		if (!gamepad_presses[index].id && !empty)
			empty = &gamepad_presses[index];
	}
	if (!add || !empty)
		return NULL;
	memset(empty, 0, sizeof(*empty));
	empty->id = id;
	return empty;
}

static void gamepad_button_pressed(Uint32 id, int button)
{
	struct gamepad_presses *presses = gamepad_presses_find(id, TRUE);

	if (presses && button >= 0 && button < SDL_GAMEPAD_BUTTON_COUNT)
	{
		presses->buttons |= 1u << button;
		presses->pump = gamepad_pumps;
	}
}

static void gamepad_trigger_moved(Uint32 id, int axis, int value)
{
	struct gamepad_presses *presses;
	unsigned int bit;

	if (axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER)
		bit = 1;
	else if (axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER)
		bit = 2;
	else
		return;
	presses = gamepad_presses_find(id, value >= PLATFORM_GAMEPAD_TRIGGER_PRESSED);
	if (!presses)
		return;
	if (value < PLATFORM_GAMEPAD_TRIGGER_PRESSED)
		presses->triggers_down &= ~bit;
	else if (!(presses->triggers_down & bit))
	{
		presses->triggers_down |= bit;
		presses->triggers |= bit;
		presses->pump = gamepad_pumps;
	}
}

static void gamepad_presses_forget(Uint32 id)
{
	struct gamepad_presses *presses = gamepad_presses_find(id, FALSE);

	if (presses)
		memset(presses, 0, sizeof(*presses));
}

/* (the window's focus gone: what was pressed is dropped, as the keys are) */
static void gamepad_presses_clear(void)
{
	int index;

	for (index = 0; index < GAMEPAD_PRESSES_COUNT; index++)
	{
		gamepad_presses[index].buttons = 0;
		gamepad_presses[index].triggers = 0;
	}
}

static void gamepad_presses_take(Uint32 id, Uint32 *buttons, unsigned int *triggers)
{
	struct gamepad_presses *presses = gamepad_presses_find(id, FALSE);

	*buttons = 0;
	*triggers = 0;
	if (presses && gamepad_pumps - presses->pump > GAMEPAD_TAP_PUMPS)
	{
		presses->buttons = 0;
		presses->triggers = 0;
	}
	if (presses)
	{
		*buttons = presses->buttons;
		*triggers = presses->triggers;
		presses->buttons = 0;
		presses->triggers = 0;
	}
}

void platform_gamepad_presses_take(Uint32 id, Uint32 *buttons, unsigned int *triggers)
{
	pthread_mutex_lock(&input_lock);
	gamepad_presses_take(id, buttons, triggers);
	pthread_mutex_unlock(&input_lock);
}
/* rebinding (platform_binding_capture_begin), under input_lock: waiting for
an input, and the one taken; then the keyboard and mouse settle (their keys
and buttons held then are let go) before they drive anything again */
enum
{
	_binding_capture_idle,
	_binding_capture_waiting,
	_binding_capture_taken,
};
static int binding_capture;
static int binding_capture_result;
static int binding_captured_input;
static BOOL binding_settling;
static Uint64 binding_taken_ms;
/* when the menus last asked (a capture they stop asking about, their screen
gone, ends: else the keyboard stays held from the game) */
static Uint64 binding_polled_ms;
#define BINDING_ABANDONED_MS 500
static unsigned mouse_buttons_down;
/* keys (not a modifier alone, not a held key's repeats), mouse buttons and
touches pressed since platform_movie_skip_pressed last looked: what skips a
movie (bink_playback.c), the keys not reaching the game outside text and
the console (xinput_sdl.c), and the mouse not being the Xbox's */
static volatile int movie_skip_presses;
/* (an input taken that nothing asks for is let go after this) */
#define BINDING_UNCLAIMED_MS 2000
/* the multiplayer scoreboard is open (platform_scoreboard_scroll): the wheel
and Page Up/Down scroll it, and the wheel switches no weapon; how far they
have moved it since the game last asked (notches down, pages down). Open
until the game stops saying so for SCOREBOARD_OPEN_MS (a game that ends with
it open never says it closed). */
#define SCOREBOARD_OPEN_MS 250
static Uint64 scoreboard_open_until_ms;
static float scoreboard_wheel;
static long scoreboard_notches;
static long scoreboard_pages;
#if !defined(HALO_ANDROID) || defined(HALO_BROWSER)
/* the scoreboard's pointer (platform_scoreboard_pointer): while the game
offers it (a network game's scoreboard is open), a right click frees the
mouse, whose pointer then picks a player; its motion and clicks go to it,
not to the aim and the triggers. Another right click, or the scoreboard
closing, takes the mouse back for the aim. */
static BOOL scoreboard_pointer_offered;
static struct platform_ui_pointer scoreboard_pointer;
#endif
static BOOL scoreboard_pointer_active;

/* debug keyboard queue */
#define KEYSTROKE_QUEUE_SIZE 64
static struct platform_keystroke keystroke_queue[KEYSTROKE_QUEUE_SIZE];
static unsigned long keystroke_head, keystroke_count;

#ifdef HALO_WINDOWS
/* used on the window's thread, like the game's chat editor */
static BOOL chat_ime_active;
static char chat_ime_composition[64];
static struct
{
	enum halo_chat_ime_action action;
	char text[64];
} chat_ime_queue[KEYSTROKE_QUEUE_SIZE];
static unsigned int chat_ime_head, chat_ime_count;
#endif

/* the system's on-screen keyboard shown or hidden as wanted (Steam's, or
Android's) */
static void screen_keyboard_update(void);
#ifndef HALO_ANDROID
/* dsound_sdl.c's: the output device followed */
void dsound_sdl_output_device_check(void);
/* updater.c's: the desktop self-updater */
void updater_start(void);
void updater_poll(SDL_Window *window);
int updater_prepare(void);
#ifndef HALO_WEB
/* the shared files' background download (below, "the shared files") */
static void data_shared_files_start(void);
#endif
#ifndef HALO_GLES
/* the windows' icon, a PNG (tools/embed_assets.py, from port/assets/icon) */
extern const unsigned int platform_window_icon[];
extern const unsigned long platform_window_icon_size;
/* the menus' pointer, a PNG (tools/embed_assets.py, from port/assets/cursor) */
extern const unsigned int platform_menu_cursor[];
extern const unsigned long platform_menu_cursor_size;
#endif
#endif
/* map_torrents.c's: Custom Edition maps downloaded and seeded */
void map_torrents_initialize(void);
void map_torrents_poll(void);
/* (and the version, for the window's title) */
const char *updater_version(void);
/* (whether the game runs under gamescope, where no dialog is shown) */
int updater_gamescope(void);

/* the older folders of Halo PC maps (maps/ce, md_maps) moved into the new
ones (assets_halo/ce, assets_halo/md) once, as game.move_old_map_folders says: asked, in
the game's message box, when someone is there to answer; the answer kept.
Android, whose game data is the app's own, moves them without asking */
static void old_map_folders_offer(BOOL quiet)
{
	static const SDL_MessageBoxButtonData buttons[] = {
		{ SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, "Move them" },
		{ SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "Leave them" },
	};
	const char *setting = config_string("game.move_old_map_folders");
	char moves[256];
	char text[1024];
	SDL_MessageBoxData question = { SDL_MESSAGEBOX_INFORMATION, NULL, "Fractum Halo: map folders", text, 2,
		buttons, NULL };
	int answer = 0;

	if (!strcmp(setting, "no") || !platform_old_map_folders(moves, sizeof(moves)))
		return;
#ifndef HALO_ANDROID
	if (strcmp(setting, "yes"))
	{
		if (quiet)
		{
			platform_log("map folders: older folders of Halo PC maps (%s) are played from where they are; "
				"game.move_old_map_folders = \"yes\" moves them", moves);
			return;
		}
		snprintf(text, sizeof(text),
			"Halo PC maps now go in " GAME_ASSETS_SHOWN_CE ", " GAME_ASSETS_SHOWN_MD " and " GAME_ASSETS_SHOWN_PC ".\n\n"
			"Move your older folders there?\n\n%s\n\n"
			"Nothing is copied or deleted.",
			moves);
		if (!SDL_ShowMessageBox(&question, &answer))
			return;
		config_write("game.move_old_map_folders", answer ? "yes" : "no");
		if (!answer)
		{
			platform_log("map folders: the player left the older folders where they are (%s)", moves);
			return;
		}
	}
#else
	(void)quiet;
	(void)question;
	(void)answer;
	(void)text;
#endif
	platform_old_map_folders_move();
}

/* whether the game is run without anyone to watch it (a test run, a null
renderer, a headless game list run) */
BOOL platform_run_is_unwatched(void)
{
	BOOL unwatched = config_boolean("debug.hidden_window") || config_real("debug.exit_after") > 0.0 ||
		config_boolean("debug.null_renderer");

#ifdef HALO_GAME_BROWSER
	unwatched = unwatched || browser_headless();
#endif
	return unwatched;
}

/* whether the game is run without anyone to answer a question (an
unwatched run), or where a question cannot be shown (under gamescope, the
Steam Deck's Game Mode: updater_gamescope) */
BOOL platform_run_is_quiet(void)
{
	return platform_run_is_unwatched() || updater_gamescope();
}

/* the settings whose defaults this version changed, for a player whose
config.toml has them at the old ones (or following the default): asked once,
in the game's message box, before they change; the answer kept
(game.defaults_answered). "Keep mine" writes the old values into
config.toml; "Use the new settings" lets them follow the new defaults. A
new config.toml has the new defaults, and the dedicated server keeps its
own, so neither is asked. A run that cannot ask keeps the old values and
says so in the log. Android asks too, in the same box */
#ifdef HALO_BGFX_DEFAULT
/* a file from before 0.9.3 whose renderer follows the default (commented
out at OpenGL) is asked about bgfx, unless bgfx has drawn with it already:
a bgfx tester build (HALO_BGFX_TESTER), whose default bgfx was, leaves its
shader cache (d3d8_bgfx.inl's bg_cache_start, cache/bgfx). That player has
been on bgfx all along, so nothing is asked: the file follows bgfx's default
(on Windows Direct3D 12 now, in place of the tester builds' Vulkan). "Keep
mine" writing OpenGL there would change their renderer */
static void new_defaults_renderer_unchanged(void)
{
	char path[1100];
	SDL_PathInfo info;

	if (snprintf(path, sizeof(path), "%s/bgfx", platform_folder(_port_folder_cache)) >= (int)sizeof(path))
		return;
	if (SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_DIRECTORY &&
		config_new_default_follow("display.renderer"))
	{
		platform_log("settings: bgfx has drawn here before (its shader cache), so the new renderer default is "
			"not asked about");
	}
}
#endif

static void new_defaults_offer(BOOL quiet)
{
#ifdef HALO_BGFX_DEFAULT
	new_defaults_renderer_unchanged();
#endif
	static const SDL_MessageBoxButtonData buttons[] = {
		{ SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, "Use the new settings" },
		{ SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "Keep mine" },
	};
	char changes[1024];
	char text[1536];
	SDL_MessageBoxData question = { SDL_MESSAGEBOX_INFORMATION, NULL, "Fractum Halo: new settings", text, 2,
		buttons, NULL };
	int answer = 0;

	if (!config_new_defaults_pending(changes, sizeof(changes)))
		return;
	if (quiet)
	{
		platform_log("settings: this version changes some defaults (%s); they are asked about when the game is "
			"run where it can ask (not a test run, nor Steam Deck Game Mode), and until then your settings stay "
			"as they were", changes);
		return;
	}
	snprintf(text, sizeof(text),
		"This version changes some default settings:\n\n"
		"%s\n\n"
		"Use the new settings, or keep yours?",
		changes);
	if (!SDL_ShowMessageBox(&question, &answer))
	{
		platform_log("settings: the question about the new defaults could not be shown; your settings stay as "
			"they were");
		return;
	}
	platform_log("settings: the player chose %s", answer ? "the new defaults" : "to keep their settings");
	config_new_defaults_answer(answer);
}

#ifdef HALO_METAL_ASK
/* a Mac player on Metal asked once whether to go back to OpenGL (#2028:
0.9.1's setup screen offered Metal with no testing mark). Asked before the
window opens, so a yes draws with OpenGL from this start; either answer
writes display.metal_asked, and it is never asked again. A player on
OpenGL has the flag written without a question, so choosing Metal later
(marked TESTING now) asks nothing. A run that cannot ask leaves both as they
are and says so in the log */
static void metal_testing_offer(BOOL quiet)
{
	static const SDL_MessageBoxButtonData buttons[] = {
		{ SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, "Yes" },
		{ SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "No" },
	};
	SDL_MessageBoxData question = { SDL_MESSAGEBOX_INFORMATION, NULL, "Fractum Halo: renderer",
		"Metal is still in testing. Switch back to OpenGL?", 2, buttons, NULL };
	int answer = 0;

	if (quiet)
	{
		if (config_metal_ask_pending())
			platform_log("settings: the game draws with Metal, which is still in testing; whether to switch back "
				"to OpenGL is asked when the game is run where it can ask");
		return;
	}
	if (!config_metal_ask_pending())
	{
		if (!config_boolean("display.metal_asked"))
			config_metal_ask_answer(0);
		return;
	}
	if (!SDL_ShowMessageBox(&question, &answer))
	{
		platform_log("settings: the question about Metal could not be shown; display.renderer stays \"bgfx\"");
		return;
	}
	config_metal_ask_answer(answer == 1);
	platform_log("settings: the player %s", answer == 1 ? "switched from Metal back to OpenGL (display.renderer = \"gl\")" :
		"kept Metal (display.renderer = \"bgfx\")");
}
#endif

#ifndef HALO_ANDROID
static BOOL data_has_xbox_maps(const char *destination);
#ifdef HALO_LAUNCHER
/* whether data.download_url is one this fork downloads the maps from */
static BOOL data_download_offered(void)
{
	const char *url = config_string("data.download_url");

	return !strncmp(url, "https://", 8) && url[strlen(url) - 1] == '/';
}
#endif
#ifdef HALO_CONSOLE_SETUP_SCREENS
/* the port's start-up screens, for a console with no dialogs or file picker
(halo_console_features.h); platform_offer_game_data is the port's too */
void console_setup_start(void);
void console_setup_after_data(const char *data_root);
#endif

#ifdef HALO_HALO2
/* whether this run starts in Halo 2 mode, asked before the launcher sets
game.pack_menus for it: --mode, else HALO_PACK_MENUS, else launcher.mode
(launcher.c's mode_default and mode_apply, in their order), else
game.pack_menus */
static int halo2_mode_is_id(const char *id)
{
	/* (a pick by its set, halo2_xbox ..., or the bare id: halo2_files.h;
	and ODST's, which Halo 3 mode plays) */
	if (!id)
		return 0;
	if (!SDL_strcasecmp(id, HALO3ODST_FILES_MODE_ID))
		return 3;
	return halo2_files_pick(id, NULL);
}

/* 2 for Halo 2 mode, 3 for Halo 3 mode, 0 for another */
static int halo2_mode_wanted(void)
{
#ifdef HALO_LAUNCHER
	char argument[512];
	int index;
	const char *named;

	for (index = 1; posix_command_line_argument(index, argument, sizeof(argument)); index++)
	{
		if (!strncmp(argument, "--mode=", 7))
			return halo2_mode_is_id(argument + 7);
		if (!strcmp(argument, "--mode"))
			return posix_command_line_argument(index + 1, argument, sizeof(argument)) ? halo2_mode_is_id(argument) : 0;
	}
	named = config_launcher_mode_named();
	if (!getenv("HALO_PACK_MENUS") && named && named[0])
		return halo2_mode_is_id(named);
#endif
	return halo2_mode_is_id(config_string("game.pack_menus"));
}

/* the maps folder (d:\maps) a Halo 2 or Halo 3 pick plays with, made empty
when the data root has none: the game's cache stops with "no valid map
directory exists" without one (cache_files.c), though neither mode reads
Halo's maps from it. Made where it is not there only: an existing folder is
left as it is. FALSE when it isn't there and can't be made (a data root
that can't be written to), folder saying where */
static BOOL title_maps_folder_make(int title, char *where, size_t where_size)
{
	struct posix_file_information information;
	char folder[1100], *slash;

	platform_translate_path("d:\\maps", folder, sizeof(folder));
	if (where && where_size)
		snprintf(where, where_size, "%s", folder);
	if (posix_stat(folder, &information) == 0)
		return TRUE;
	if ((slash = strrchr(folder, '/')) && slash > folder)
	{
		*slash = 0;
		if (posix_stat(folder, &information) != 0)
			posix_make_directory(folder);
		*slash = '/';
	}
	if (posix_make_directory(folder) != 0 && posix_stat(folder, &information) != 0)
	{
		platform_log("maps folder: %s could not be made: Halo %d mode needs it, even empty", folder, title);
		return FALSE;
	}
	platform_log("maps folder: %s made, empty (Halo %d mode needs none of its maps but the kit's)", folder, title);
	return TRUE;
}

/* once the run's pick is final - after the setup screen, where it may be
picked; title switching, --mode and HALO_PACK_MENUS start the game again
with it set, data_check_maps -, a Halo 2 or Halo 3 pick's maps folder made
(title_maps_folder_make). Halo: Combat Evolved's picks need the Xbox maps
there, the setup screen's MAPS says so: none made for them. One that can't
be made is said plainly, rather than the cache's halt */
static void title_maps_folder_ready(void)
{
	char folder[1100], message[1400];
	int title = halo2_mode_is_id(config_string("game.pack_menus"));

	if (!title || title_maps_folder_make(title, folder, sizeof(folder)))
		return;
	snprintf(message, sizeof(message),
		"Fractum Halo can't make the folder %s. Halo %d needs it there, even empty.\n\n"
		"Make that folder, or let Fractum Halo write to its game folder, then start it again.",
		folder, title);
	platform_log("maps folder: quitting: %s", message);
	if (!platform_run_is_quiet())
		SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Fractum Halo", message, NULL);
	exit(EXIT_FAILURE);
}
#endif

/* whether this run starts in Stubbs mode, asked as halo2_mode_wanted asks:
--mode, else HALO_PACK_MENUS, else launcher.mode, else game.pack_menus */
static int stubbs_mode_wanted(void)
{
	const char *named;
#ifdef HALO_LAUNCHER
	char argument[512];
	int index;

	for (index = 1; posix_command_line_argument(index, argument, sizeof(argument)); index++)
	{
		if (!strncmp(argument, "--mode=", 7))
			return !SDL_strcasecmp(argument + 7, "stubbs");
		if (!strcmp(argument, "--mode"))
			return posix_command_line_argument(index + 1, argument, sizeof(argument)) &&
				!SDL_strcasecmp(argument, "stubbs");
	}
	named = config_launcher_mode_named();
	if (!getenv("HALO_PACK_MENUS") && named && named[0])
		return !SDL_strcasecmp(named, "stubbs");
#endif
	named = config_string("game.pack_menus");
	return named && !SDL_strcasecmp(named, "stubbs");
}

/* the maps folder checked to hold the Xbox maps (platform_maps_folder_check).
When it holds Halo PC's instead, or no ui.map, the player is told where each
kind goes and the game quits, rather than failing to load Halo PC's ui.map
as the Xbox's (game_load). Halo PC maps in the Xbox maps' folder itself,
which only play from assets_halo/ce, md or pc, are warned of. Then the older folders of
Halo PC maps are offered a move into the new ones (game.move_old_map_folders) */
static void data_check_maps(void)
{
	struct platform_maps_folder maps;
	char message[2560];
	char where[1400];
	BOOL quiet = platform_run_is_quiet();

	new_defaults_offer(quiet);
#ifdef HALO_METAL_ASK
	metal_testing_offer(quiet);
#endif
	/* port: Stubbs with its PC release's maps, which it can't play
	(platform_stubbs_pc_maps): said so, rather than a black screen (#4084) */
	if (stubbs_mode_wanted() && platform_stubbs_pc_maps())
	{
		platform_log("maps folder: %s", STUBBS_PC_MAPS_WANTED);
#ifdef HALO_LAUNCHER
		if (!quiet)
		{
			launcher_open_on_maps_saying(STUBBS_PC_MAPS_WANTED);
			return;
		}
#endif
		if (!quiet)
			SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Fractum Halo", STUBBS_PC_MAPS_WANTED, NULL);
		exit(EXIT_FAILURE);
	}
	/* port: a game in its own folder (assets_<game>/maps, xbox_files.c's
	platform_game_assets_game) chosen by game.pack_menus plays from its own
	ui.map: Halo's Xbox maps are not needed */
	{
		const char *pack = config_string("game.pack_menus");
		char game[64];

		if (pack && pack[0] && platform_game_assets_present(pack, game, sizeof(game)))
		{
			platform_log("maps folder: game.pack_menus \"%s\" plays from assets_%s/maps: Halo's maps not needed",
				pack, game);
			return;
		}
	}
	platform_maps_folder_check(&maps);
#ifdef HALO_HALO2
	/* (Halo 2 mode never loads Halo's ui.map: with the player's Halo 2 files
	it needs only a bloodgulch.map for its kit (the Xbox's, Custom Edition's
	or MCC's: halo2_files_kit_source, h2_level.c's kit_open). Halo 3 mode
	likewise with Halo 3's: with no ui.map its main menu's map is the maps
	folder's bloodgulch.map, else one of Halo 3's own levels, halo2_mode.c's
	halo3_mode_without_ui_map) */
	{
		int title = maps.state != _maps_folder_xbox ? halo2_mode_wanted() : 0;
		const char *needed = title == 3 ? HALO3_FILES_HALO_NEEDED(GAME_ASSETS_SHOWN_XBOX) :
			HALO2_FILES_KIT_NEEDED(GAME_ASSETS_SHOWN_XBOX);

		if (title && (title == 3 ? halo3_files_folder(NULL, 1024) : halo2_files_folder(NULL, 1024)))
		{
			/* (no maps folder at all - a data root with only Halo 2's or Halo 3's files -: an empty one made.
			One that can't be made is said once the pick is final: title_maps_folder_ready) */
			title_maps_folder_make(title, NULL, 0);
			if (title == 3 && halo3odst_files_picked() ? halo3odst_files_kit_source() : halo2_files_kit_source())
			{
				platform_log("maps folder: %s is not the Xbox maps, but Halo %d mode doesn't need them", maps.maps_folder,
					title);
				return;
			}
			platform_log("maps folder: Halo %d mode: %s", title, needed);
#ifdef HALO_LAUNCHER
			if (!quiet)
			{
				launcher_open_on_maps_saying(needed);
				return;
			}
#endif
			if (!quiet)
				SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Fractum Halo", needed, NULL);
			exit(EXIT_FAILURE);
		}
	}
#endif
	snprintf(where, sizeof(where),
		"Put the Xbox maps from your Halo: Combat Evolved disc image in %s. "
		"Custom Edition maps go in " GAME_ASSETS_SHOWN_CE ", HaloMD maps in " GAME_ASSETS_SHOWN_MD
		", Halo PC disc maps in " GAME_ASSETS_SHOWN_PC ".",
		maps.maps_folder);
	switch (maps.state)
	{
	case _maps_folder_xbox:
		old_map_folders_offer(quiet);
		if (!maps.stray_pc_maps)
			return;
		snprintf(message, sizeof(message),
			"These Halo PC maps are in the maps folder: %s%s.\n\n%s",
			maps.stray_names, maps.stray_pc_maps > PLATFORM_MAPS_FOLDER_NAMED ? " and more" : "", where);
		platform_log("maps folder: %ld Halo PC maps in %s (%s)", maps.stray_pc_maps, maps.maps_folder,
			maps.stray_names);
		if (!quiet)
			SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_WARNING, "Fractum Halo", message, NULL);
		return;
	case _maps_folder_halo_pc:
		snprintf(message, sizeof(message),
			"The maps folder holds Halo PC maps, not the Xbox maps: its ui.map is from %s.\n\n%s\n\n"
			"To copy the Xbox maps from your disc image, move this maps folder aside and start Fractum Halo.",
			maps.ui_family == CONTENT_MAP_FAMILY_CUSTOM_EDITION ? "Halo PC (Custom Edition)" : "Halo PC", where);
		break;
	default:
		/* (Halo MCC's maps copied in, its ui.map version 13: said so, and
		where they go) */
		if (maps.ui_family == CONTENT_MAP_FAMILY_MCC)
		{
			snprintf(message, sizeof(message),
				"The maps folder holds Halo MCC maps, not the Xbox maps.%s\n\n%s\n\n"
				"To copy the Xbox maps from your disc image, move this maps folder aside and start Fractum Halo.",
#if HALO_MCC
				" They go in " GAME_ASSETS_SHOWN_MCC ".",
#else
				"",
#endif
				where);
			break;
		}
		/* (a maps folder without ui.map and no Halo PC maps in it, as "make
		the folders" leaves it: the choices offered again; the launcher's Maps
		has them) */
#ifdef HALO_LAUNCHER
		/* (this fork: when the maps can be downloaded, that is offered
		again first: platform_offer_game_data) */
		if (!quiet && !maps.stray_pc_maps && data_download_offered() &&
			platform_offer_game_data(maps.root, sizeof(maps.root)) && data_has_xbox_maps(maps.root))
		{
			return;
		}
#else
		if (!quiet && !maps.stray_pc_maps && platform_offer_game_data(maps.root, sizeof(maps.root)) &&
			data_has_xbox_maps(maps.root))
		{
			return;
		}
#endif
		snprintf(message, sizeof(message),
			"Halo's Xbox maps were not found: %s has no ui.map.%s\n\n%s\n\n"
			"To copy the Xbox maps from your disc image, move the maps folder aside and start Fractum Halo.",
			maps.maps_folder, maps.stray_pc_maps || maps.pc_maps_beside ?
				" Halo PC maps need the Xbox maps too." : "",
			where);
		break;
	}
#ifdef HALO_LAUNCHER
	/* (the launcher opens on Maps with the window, the problem shown there,
	rather than a message and a quit) */
	if (!quiet)
	{
		platform_log("maps folder: %s is not the Xbox maps (ui.map version %ld): the launcher opens on Maps",
			maps.maps_folder, maps.ui_version);
		launcher_open_on_maps();
		return;
	}
#endif
	platform_log("maps folder: %s is not the Xbox maps (ui.map version %ld): quitting", maps.maps_folder,
		maps.ui_version);
	platform_log("%s", message);
	if (!quiet)
		SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Fractum Halo", message, NULL);
	exit(EXIT_FAILURE);
}
#endif

/* (Android's native 64-bit build too: posix_crash.c chains with its Java
runtime's handlers. Not the 32-bit guest build's) */
#if !defined(_WIN32) && (!defined(HALO_ANDROID) || defined(HALO_64BIT))
#define PLATFORM_CRASH_REPORTS 1
#endif

#ifdef PLATFORM_CRASH_REPORTS
/* crash reports (posix_crash.c; Windows's are win32_crash.c's): the handler
for this run's crashes, then the reports earlier ones left, sent, deleted or
asked about as crash_reports.upload says */
static void crash_reports_start(void)
{
	static const SDL_MessageBoxButtonData buttons[] = {
		{ SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, "Yes" },
		{ SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "No" },
	};
	static const char text[] =
		"Fractum Halo crashed the last time it ran.\n\n"
		"Send crash reports to the Chupathingy team?\n\n"
		"A report holds Fractum Halo's version, where it crashed and the end of the log, with IP addresses "
		"removed.\n\n"
		"Yes sends this report and later ones. No never sends one.";
	SDL_MessageBoxData question = { SDL_MESSAGEBOX_WARNING, NULL, "Fractum Halo crashed", text, 2, buttons, NULL };
	char folder[1024], log[1024], old_folder[1024], old_log[1024];
	const char *consent;
	int pending, answer = 0;

	if (!crash_reports_armed())
		return;
#ifdef HALO_GAME_BROWSER
	/* (a probe has none: its crashes are the site's to see) */
	if (browser_headless())
		return;
#endif
	snprintf(folder, sizeof(folder), "%s/crashes", platform_folder(_port_folder_logs));
	snprintf(log, sizeof(log), "%s/debug.txt", platform_folder(_port_folder_logs));
	/* (and those from before the logs folder, in the data root, still sent) */
	snprintf(old_folder, sizeof(old_folder), "%s/crashes", platform_data_root());
	snprintf(old_log, sizeof(old_log), "%s/debug.txt", platform_data_root());
	if (!posix_crash_install(folder, log, old_folder, old_log) || !(pending = posix_crash_pending()))
		return;
	consent = config_string("crash_reports.upload");
	if (!strcmp(consent, "no"))
	{
		posix_crash_discard();
		return;
	}
	/* (internet play off, network.online: the reports wait for a run with it
	on, and nobody is asked) */
	if (!config_boolean("network.online"))
	{
		platform_log("crash report: %d waiting (internet play is off)", pending);
		return;
	}
	if (strcmp(consent, "yes"))
	{
		/* (not for runs nobody is watching, nor under gamescope: the reports
		wait) */
		if (config_boolean("debug.hidden_window") || config_real("debug.exit_after") > 0.0 ||
			updater_gamescope() || !SDL_ShowMessageBox(&question, &answer))
		{
			return;
		}
		config_write("crash_reports.upload", answer ? "yes" : "no");
		if (!answer)
		{
			platform_log("crash report: the player declined; none will be sent");
			posix_crash_discard();
			return;
		}
	}
	platform_log("crash report: sending %d", pending);
	posix_crash_send();
}
#endif

#if defined(__linux__) && !defined(HALO_ARM64_GUEST) && !defined(HALO_ANDROID)
/* NVIDIA's driver draws into a Wayland window through its egl-wayland
library, which distributions ship 64-bit only (Arch has no lib32 package
of it). In this 32-bit game, OpenGL on Wayland (EGL) then falls back to
Mesa's llvmpipe, drawn on the processor, while on X11 (XWayland, GLX) the
32-bit driver draws it. So with NVIDIA's module loaded and no 32-bit
egl-wayland, SDL tries X11 before Wayland; SDL_VIDEO_DRIVER still decides */
static void platform_choose_video_driver(void)
{
	static const char *const egl_wayland[] = { "libnvidia-egl-wayland.so.1", "libnvidia-egl-wayland2.so.1" };
	size_t index;

	if (getenv("SDL_VIDEO_DRIVER") || !getenv("WAYLAND_DISPLAY") || access("/sys/module/nvidia", F_OK) != 0)
		return;
	for (index = 0; index < sizeof(egl_wayland) / sizeof(egl_wayland[0]); index++)
	{
		void *library = dlopen(egl_wayland[index], RTLD_LAZY | RTLD_LOCAL);

		if (library)
		{
			dlclose(library);
			return;
		}
	}
	platform_log("video: NVIDIA's driver has no 32-bit egl-wayland here: X11 (XWayland) before Wayland, "
		"where OpenGL would be drawn on the processor (SDL_VIDEO_DRIVER=wayland chooses Wayland)");
	SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "x11,wayland");
}
#endif

#if !defined(_WIN32) && !defined(HALO_ANDROID)
/* SIGTERM and SIGINT quit as closing the window does, when the events are
next read (SDL's handler, which this one passes them to). A game stuck where
they are not read (#1149: a load that waited for ever) never would: the
signal also wakes a watchdog, which ends the process only if the game is
stuck: its events not read (platform_pump_events, quit_heartbeat) for
QUIT_WATCHDOG_SECONDS. Once a quit is under way (platform_exit_window_closed,
or any exit: its saves run then) it never steps in, so no save is cut in
half. It only writes to standard error, as the stuck thread may hold the
log's lock */
#ifndef QUIT_WATCHDOG_SECONDS
#define QUIT_WATCHDOG_SECONDS 10
#endif

static struct sigaction quit_previous_actions[2];
static int quit_pipe[2] = { -1, -1 };
/* (each read of the events counts one; a quit under way stands it down) */
static volatile unsigned long quit_heartbeat;
static volatile int quit_under_way;

static void quit_watchdog_stand_down(void)
{
	__atomic_store_n(&quit_under_way, 1, __ATOMIC_SEQ_CST);
}

static void quit_watchdog_beat(void)
{
	__atomic_add_fetch(&quit_heartbeat, 1, __ATOMIC_RELAXED);
}

static void quit_signal_handler(int signal_number, siginfo_t *information, void *context)
{
	struct sigaction const *previous = &quit_previous_actions[signal_number == SIGINT];
	int saved_errno = errno;

	if (quit_pipe[1] >= 0)
	{
		unsigned char byte = (unsigned char)signal_number;

		if (write(quit_pipe[1], &byte, 1) < 0)
			byte = 0;
	}
	if (previous->sa_flags & SA_SIGINFO)
	{
		if (previous->sa_sigaction)
			previous->sa_sigaction(signal_number, information, context);
	}
	else if (previous->sa_handler == SIG_DFL)
	{
		/* (nothing else would have ended it: as without this handler) */
		signal(signal_number, SIG_DFL);
		raise(signal_number);
	}
	else if (previous->sa_handler != SIG_IGN)
	{
		previous->sa_handler(signal_number);
	}
	errno = saved_errno;
}

static void *quit_watchdog(void *unused)
{
	unsigned char byte = 0;
	char message[128];
	struct timespec wait;
	int length;

	(void)unused;
	while (read(quit_pipe[0], &byte, 1) != 1)
	{
		if (errno != EINTR)
			return NULL;
	}
	/* (stuck: no read of the events for the whole time, and no quit under
	way; a game that goes on reading them quits by itself) */
	{
		unsigned long last = __atomic_load_n(&quit_heartbeat, __ATOMIC_RELAXED);
		int still = 0;

		while (still < QUIT_WATCHDOG_SECONDS)
		{
			unsigned long now;

			wait.tv_sec = 1;
			wait.tv_nsec = 0;
			while (nanosleep(&wait, &wait) != 0 && errno == EINTR)
				;
			if (__atomic_load_n(&quit_under_way, __ATOMIC_SEQ_CST))
				return NULL;
			now = __atomic_load_n(&quit_heartbeat, __ATOMIC_RELAXED);
			still = now == last ? still + 1 : 0;
			last = now;
		}
		if (__atomic_load_n(&quit_under_way, __ATOMIC_SEQ_CST))
			return NULL;
	}
	length = snprintf(message, sizeof(message),
		"chupathingyce: quit: signal %d, and the game has been stuck for %d seconds; stopping now\n",
		(int)byte, QUIT_WATCHDOG_SECONDS);
	if (length > 0 && write(STDERR_FILENO, message, (size_t)length) < 0)
		length = 0;
	_exit(128 + (int)byte);
	return NULL;
}

static void quit_watchdog_start(void)
{
	struct sigaction action;
	pthread_t thread;
	pthread_attr_t attributes;

	if (quit_pipe[0] >= 0 || pipe(quit_pipe) != 0)
		return;
	fcntl(quit_pipe[1], F_SETFL, fcntl(quit_pipe[1], F_GETFL) | O_NONBLOCK);
	fcntl(quit_pipe[0], F_SETFD, FD_CLOEXEC);
	fcntl(quit_pipe[1], F_SETFD, FD_CLOEXEC);
	pthread_attr_init(&attributes);
	pthread_attr_setdetachstate(&attributes, PTHREAD_CREATE_DETACHED);
	if (pthread_create(&thread, &attributes, quit_watchdog, NULL) != 0)
	{
		pthread_attr_destroy(&attributes);
		return;
	}
	pthread_attr_destroy(&attributes);
	/* (the last registered runs first: before every save exit makes) */
	atexit(quit_watchdog_stand_down);
	memset(&action, 0, sizeof(action));
	action.sa_sigaction = quit_signal_handler;
	action.sa_flags = SA_SIGINFO | SA_RESTART;
	sigemptyset(&action.sa_mask);
	sigaction(SIGTERM, &action, &quit_previous_actions[0]);
	sigaction(SIGINT, &action, &quit_previous_actions[1]);
}
#endif

#if !defined(HALO_ARM64_GUEST) || defined(HALO_BROWSER)
/* SDL's own messages in debug.txt: what its video driver did (a Wayland
connection the compositor closed, which ends the game as "window closed";
the driver it chose and why), and anything it warns about. Its video
category at info, where those are; the others at their defaults */
static void SDLCALL platform_sdl_log(void *userdata, int category, SDL_LogPriority priority, const char *message)
{
	static const char *const priorities[] = { "", "trace", "verbose", "debug", "info", "warning", "error", "critical" };

	(void)userdata;
	(void)category;
	platform_log("SDL %s: %s", priority > 0 && priority < (int)(sizeof(priorities) / sizeof(priorities[0])) ?
		priorities[priority] : "message", message);
}
#endif

BOOL platform_sdl_initialize(void)
{
	SDL_InitFlags flags = SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMEPAD | SDL_INIT_EVENTS;

	if (platform_sdl_started)
		return TRUE;
#if !defined(HALO_ANDROID) && !defined(HALO_WEB) && !defined(HALO_SERVER) && !defined(HALO_CONSOLE_SETUP_SCREENS)
	/* (RecompLauncher's setup step, --prepare: the maps copied, then the
	game exits, before any window) */
	platform_prepare_from_command_line();
#endif
#if !defined(HALO_ARM64_GUEST) || defined(HALO_BROWSER)
	/* (port, this fork: not in the Android guest, whose SDL bridge,
	guest_sdl.c, has neither) */
	SDL_SetLogOutputFunction(platform_sdl_log, NULL);
	SDL_SetLogPriority(SDL_LOG_CATEGORY_VIDEO, SDL_LOG_PRIORITY_INFO);
#endif
#if !defined(_WIN32) && !defined(HALO_ANDROID)
	/* a write to a connection the other end closed fails instead of ending
	the game (the game's sockets and Discord's pass MSG_NOSIGNAL, but UPnP's
	miniupnpc does not, nor does a write to a closed pipe's standard error) */
	signal(SIGPIPE, SIG_IGN);
#endif
	/* a copy of the game started to open an invite link hands it to the
	one already running, and goes */
	if (
#ifndef HALO_BROWSER
		p2p_hand_off_invite()
#else
		FALSE
#endif
	)
		exit(EXIT_SUCCESS);
	/* (port: the name the system shows for it: the volume mixer's, the
	screen saver's inhibitor) */
	SDL_SetHint(SDL_HINT_APP_NAME, "Fractum Halo");
#ifdef __APPLE__
	/* closing the window is the event's to decide (platform_pump_events:
	Command-W does not quit) */
	SDL_SetHint(SDL_HINT_QUIT_ON_LAST_WINDOW_CLOSE, "0");
#endif
#ifdef HALO_WINDOWS
	/* the chat draws the composition; Windows still draws the candidates */
	SDL_SetHint(SDL_HINT_IME_IMPLEMENTED_UI, "composition");
#endif
#if defined(__linux__) && !defined(HALO_ARM64_GUEST) && !defined(HALO_ANDROID)
	platform_choose_video_driver();
#endif
#if (defined(HALO_ANDROID) && !defined(HALO_BROWSER)) || defined(HALO_ANDROID32)
	/* landscape only; the back key arrives as a key event (xinput_sdl.c)
	instead of closing the activity */
	SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
	SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
	/* touching the screen must not aim or fire (the mouse drives the
	controller emulation in xinput_sdl.c) */
	SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
	/* input.raw_hid: USB controllers read by SDL's own drivers (HIDAPI)
	instead of through Android's input system, at the controller's own
	rate. SDL leaves this off on Android because Android asks the player
	for each controller and the game then holds it; with it on, SDL's Java
	side (HIDDeviceManager) asks for the USB controllers its drivers know
	(Xbox, PlayStation, Switch Pro, 8BitDo and others) as they are opened,
	and Bluetooth stays as it was. SDL's src/hidapi/android and
	HIDDeviceManager.java are the reference for this path. (before
	SDL_Init: the joystick subsystem reads it as it starts) */
	if (config_boolean("input.raw_hid"))
		SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI, "1");
#endif
#ifdef HALO_GAME_BROWSER
	/* the dedicated server and a probe play no sound and need no display
	(port/linux/host) */
	if (browser_headless())
	{
		SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
		SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
	}
#endif
#if defined(__linux__) && !defined(HALO_ANDROID)
	/* input.playstation_kernel_driver: a PlayStation pad through the
	kernel's driver of it (hid-playstation's, hid-sony's: its buttons,
	sticks, triggers and rumble) where the kernel has one, not SDL's own:
	SDL's reads the pad's hidraw node, which only udev rules (Steam's) open
	to the player, and a pad it took and could not open was not found at
	all. SDL's own has the lightbar and the motion sensors */
	if (config_boolean("input.playstation_kernel_driver"))
	{
		if (SDL_GetPathInfo("/sys/bus/hid/drivers/playstation", NULL))
			SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI_PS5, "0");
		if (SDL_GetPathInfo("/sys/bus/hid/drivers/sony", NULL))
			SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI_PS4, "0");
	}
#endif
#if !defined(HALO_ANDROID) && !defined(HALO_WEB)
	/* a dedicated server (server_mode.c) runs where there is no display,
	sound or controller (a service, a container): SDL's drivers that need
	none, and its events alone */
	if (halo_server_mode())
	{
		SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
		SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
		flags = SDL_INIT_EVENTS;
	}
#endif
	if (!SDL_Init(flags))
	{
		/* (tried again by each caller that needs SDL, some of them every
		frame: a failure is logged once, and again only when its reason
		changes, not tens of thousands of times without a display) */
		static char last_failure[256];
		const char *error = SDL_GetError();

		if (strncmp(error, last_failure, sizeof(last_failure) - 1))
		{
			snprintf(last_failure, sizeof(last_failure), "%s", error);
			platform_log("SDL_Init failed: %s", error);
		}
#if defined(HALO_ANDROID) || defined(HALO_WEB)
		/* (a phone always has its screen) */
		return FALSE;
#else
		/* (a dedicated server asked for SDL's events alone: tried again by
		its callers, as above) */
		if (halo_server_mode())
			return FALSE;
		/* (the window first: without a display there is no game, and the
		renderer would only crash on the window it never got; without sound
		or gamepads there still is one) */
		if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS))
		{
			char reason[256];
			char message[512];

			snprintf(reason, sizeof(reason), "%s", SDL_GetError());
			snprintf(message, sizeof(message),
				"Fractum Halo couldn't open a window: %s.\n\n"
				"It needs a display to run on. Check that one is connected and turned on.", reason);
			platform_log("video: no window (%s): quitting", reason);
			fprintf(stderr, "Fractum Halo: %s\n", message);
			if (!config_boolean("debug.hidden_window") && config_real("debug.exit_after") <= 0.0)
				SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Fractum Halo", message, NULL);
			SDL_Quit();
			exit(EXIT_FAILURE);
		}
		if (!SDL_InitSubSystem(SDL_INIT_AUDIO))
			platform_log("audio: could not start (%s): playing without sound", SDL_GetError());
		if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD))
			platform_log("gamepads: could not start (%s)", SDL_GetError());
#endif
	}
	platform_sdl_started = TRUE;
#ifdef HALO_HALO2
	/* (tests: HALO_TEST_VIRTUAL_PAD, a scripted controller - test_virtual_pad.c) */
	{
		void test_virtual_pad_start(void);

		test_virtual_pad_start();
	}
#endif
#if !defined(_WIN32) && !defined(HALO_ANDROID)
	/* (after SDL_Init, whose handlers it passes the signals on to) */
	quit_watchdog_start();
#endif
#ifdef HALO_CONSOLE_SETUP_SCREENS
	/* (the port's: halo_console_features.h) */
	console_setup_start();
#endif
	/* which build this is, first in its log (build_identity.c) */
	build_identity_log();
#ifdef HALO_STEAM_DECK
	{
		/* (the Steam Deck build: the Deck it runs on, and its defaults) */
		const char *deck = steam_deck_model_name(steam_deck_model());

		platform_log("steam deck: the Steam Deck build on %s; frame wait %s, menus at %ld fps (tuning.menu_fps)",
			deck ? deck : "a machine that isn't a Steam Deck", config_string("tuning.frame_wait"),
			config_integer("tuning.menu_fps"));
	}
#endif
#if !defined(HALO_ANDROID) || defined(HALO_BROWSER)
#ifndef HALO_ANDROID
	/* (the last update settled before anything else: updater.c) */
	updater_prepare();
#endif
	/* found (or offered to the player, platform_offer_game_data) before the
	game's window opens, and checked to be the Xbox maps (a dedicated
	server's were, by server_mode.c) */
	platform_data_root();
#ifndef HALO_BROWSER
#ifndef HALO_WEB
	/* (OpenCE's web page checks the maps it imports itself, and its game
	looks for them as the game does: port/web/tests/smoke.mjs; a dedicated
	server's were checked by server_mode.c) */
	if (!halo_server_mode())
		data_check_maps();
#endif
#ifdef HALO_CONSOLE_SETUP_SCREENS
	console_setup_after_data(platform_data_root());
#endif
	/* (a new version looked for meanwhile, updater_poll asking about it; a
	dedicated server's is server.auto_update's) */
	if (!halo_server_mode())
	{
		updater_start();
		/* (a player's public game on the master servers too, with a
		publisher key: server_master.c) */
		server_master_start_host();
#ifndef HALO_WEB
		/* (the shared files maps need, downloaded in the background:
		data.shared_files) */
		data_shared_files_start();
#endif
	}
#if !defined(_WIN32) && !defined(HALO_WEB)
	/* (a browser's tab has no crashes of its own to report) */
	crash_reports_start();
#endif
#endif
#else
	/* (the desktop's are moved from data_check_maps) */
	new_defaults_offer(platform_run_is_quiet());
	old_map_folders_offer(TRUE);
#ifdef PLATFORM_CRASH_REPORTS
	crash_reports_start();
#endif
#endif
#ifndef HALO_BROWSER
	/* (the legacy table: a newer one fetched meanwhile; the browser's is the
	page's, port/web/src/web_delta.c) */
	delta_legacy_start();
#ifdef HALO_DELTA_PEER_IDENTITY
	/* (the networks whose players' names are checked: networks_game.h) */
	networks_start();
#endif
	/* (port, this fork: the ban lists of network.shared_bans, shared_bans.c) */
	shared_bans_start();
	/* (a Discord account linked at a master server: its passes asked for
	again before they run out, player_link.c; not this fork's browser
	build's, as the ban lists' are not) */
	if (!halo_server_mode())
		player_link_start();
#endif
	/* (Custom Edition maps downloaded and seeded: map_torrents.c) */
	map_torrents_initialize();
	/* (the mods, and whether to play those that say they cannot be played
	together, before the window opens: port_mods.c) */
	port_mods_startup();
#if defined(HALO_GAME_BROWSER) && !defined(HALO_SERVER)
	/* (Chupathingy maps' index, for its blacklist before the first join:
	map_repo.h) */
	map_repo_game_refresh_soon();
#endif
	return TRUE;
}

/* the mouse pointer shown or hidden (Android has none to show) */
static void show_pointer(BOOL shown)
{
#ifndef HALO_ANDROID
	if (shown)
		SDL_ShowCursor();
	else
		SDL_HideCursor();
#else
	(void)shown;
#endif
}

#if !defined(HALO_ANDROID) && !defined(HALO_WEB)

/* ---------- first start without game data (xbox_files.c)

The player is offered choices, never told to find a disc: Halo's maps from
an Xbox disc image (the default, and the only data the game needs), Halo
PC's maps from its CD image or Custom Edition's installer as optional
extras (into maps_pc and maps_ce), or the folders made empty for them to
fill themselves. A file picked is told apart by what it holds, not its
name: an Xbox disc image (xiso.c), Custom Edition's installer
(ce_installer.c), or a CD image (pc_disc.c).

This fork's: with a download URL (data.download_url), the maps folder
downloaded from it instead, the multiplayer maps alone or everything
(data_download), and the campaign's maps later when a level needs them
(platform_offer_missing_map) */

/* (sdl_platform.h's PLATFORM_IMPORT_*) */
enum
{
	_data_unknown = PLATFORM_IMPORT_UNKNOWN,
	_data_xbox_disc = PLATFORM_IMPORT_XBOX_DISC,
	_data_halo_pc_disc = PLATFORM_IMPORT_HALO_PC_DISC,
	_data_custom_edition_installer = PLATFORM_IMPORT_CE_INSTALLER,
	_data_spv3 = PLATFORM_IMPORT_SPV3,
	_data_halo2_disc = PLATFORM_IMPORT_HALO2_DISC,
	_data_halo3_disc = PLATFORM_IMPORT_HALO3_DISC,
};

#ifdef _WIN32
#define DATA_PATH_SEPARATOR "\\"
#else
#define DATA_PATH_SEPARATOR "/"
#endif

struct data_extraction
{
	pthread_mutex_t lock;
	int kind;
	/* the file the maps are copied out of, or "" when they are downloaded
	from url instead (data_download) */
	char image[1024];
	char url[1024];
	char destination[1024];
	/* which of the list's files a download takes (DATA_MAPS_*) */
	int wanted;
	char file[256];
	unsigned long long done;
	unsigned long long total;
	BOOL running;
	BOOL finished;
	BOOL succeeded;
	char error[512];
};

/* (one at a time: the first-run window's or the launcher's) */
static struct data_extraction extraction;
static pthread_mutex_t extraction_start_lock = PTHREAD_MUTEX_INITIALIZER;

static void data_extraction_progress(void *context, const char *file, unsigned long long done,
	unsigned long long total)
{
	struct data_extraction *extraction = context;

	pthread_mutex_lock(&extraction->lock);
	snprintf(extraction->file, sizeof(extraction->file), "%s", file);
	extraction->done = done;
	extraction->total = total;
	pthread_mutex_unlock(&extraction->lock);
}

/* ---------- the maps folder from a web server (data.download_url)

The folder at the URL holds the maps folder's files and maps.txt, a line
each: the file's name, a tab, its size in bytes, and for some a tab and its
SHA-256 (the self-hosted site's assets/maps/, services/selfhost; a file
with one is checked by it). Each file is fetched over HTTPS into
<name>.partial and renamed once its size is right; files already here at
their size are kept, so a download stopped part way goes on from the next
file. */

#define DATA_DOWNLOAD_FILES 64

/* the list's files a download takes: all of them; all but the campaign's
maps (the first start's "Multiplayer only", about a quarter of the size);
or the campaign's maps alone (the rest of them, when the campaign is first
played: platform_offer_missing_map). The list may also name Halo Custom
Edition's shared maps as custom_maps/<name>, the site's folder beside maps/,
which go into maps_ce (bitmaps.map, sounds.map and loc.map: every Custom
Edition map needs them), and Halo MCC's shared sets as
mcc_shared/singleplayer/<name> and mcc_shared/multiplayer/<name> (MCC's
halo1/maps/bitmaps.map, and halo1/maps/custom_edition's bitmaps.map and
sounds.map: Workshop maps that leave their textures and sounds to MCC's
need them), which go into maps_mcc/_shared/<set> (mcc_package.c), and Halo
PC's own bitmaps.map and sounds.map as pc_shared/<name>, which go into
maps_pc (Halo PC retail maps, and HaloMD's, take their stock textures and
sounds from them). Everything takes those too, and an MCC map that needs
them offers MCC's alone (DATA_MAPS_MCC_SHARED, platform_offer_mcc_shared).
Every start takes the shared files of all three that are not here yet, in
the background, without asking (DATA_MAPS_SHARED_FILES,
data_shared_files_start): the files maps need to play, never the maps
themselves. A build that does not know such lines skips them, as names with
a folder */
enum
{
	DATA_MAPS_ALL,
	DATA_MAPS_MULTIPLAYER,
	DATA_MAPS_CAMPAIGN,
	DATA_MAPS_MCC_SHARED,
	DATA_MAPS_SHARED_FILES
};

/* the folder a file of the list goes into (data_download_file's folder):
the maps folder, maps_ce, one of MCC's shared sets, or maps_pc */
enum
{
	DATA_FOLDER_MAPS,
	DATA_FOLDER_CUSTOM_EDITION,
	DATA_FOLDER_MCC_SINGLEPLAYER,
	DATA_FOLDER_MCC_MULTIPLAYER,
	DATA_FOLDER_HALO_PC
};

struct data_download_file
{
	char name[64];
	unsigned long long size;
	/* (DATA_FOLDER_*: custom_maps/<name> into maps_ce, mcc_shared/<set>/<name>
	into maps_mcc/_shared/<set>) */
	int folder;
	/* the file's SHA-256, when the list gives it (a third column, 64 hex
	digits: the MCC sets' files) */
	BOOL hashed;
	unsigned char sha256[32];
};

/* whether a maps folder's file is one of the campaign's levels (the Xbox's
ten: everything else there is the menus' and the multiplayer maps) */
static BOOL data_is_campaign_map(const char *name)
{
	static const char *const levels[] = { "a10", "a30", "a50", "b30", "b40", "c10", "c20", "c40", "d20", "d40" };
	size_t index;

	for (index = 0; index < sizeof(levels) / sizeof(levels[0]); index++)
	{
		if (!SDL_strncasecmp(name, levels[index], 3) && (!name[3] || !SDL_strcasecmp(name + 3, ".map")))
			return TRUE;
	}
	return FALSE;
}

/* whether a name is one of Halo Custom Edition's shared maps, the only
files a list may name in custom_maps/ */
static BOOL data_is_custom_edition_shared(const char *name)
{
	return !SDL_strcasecmp(name, "bitmaps.map") || !SDL_strcasecmp(name, "sounds.map") ||
		!SDL_strcasecmp(name, "loc.map");
}

/* whether a name is one of an MCC shared set's (DATA_FOLDER_MCC_*), the
only files a list may name in mcc_shared/<set>/ */
static BOOL data_is_mcc_shared(int folder, const char *name)
{
	return !SDL_strcasecmp(name, "bitmaps.map") ||
		(folder == DATA_FOLDER_MCC_MULTIPLAYER && !SDL_strcasecmp(name, "sounds.map"));
}

/* whether a name is one of Halo PC's shared maps (DATA_FOLDER_HALO_PC),
the only files a list may name in pc_shared/ */
static BOOL data_is_halo_pc_shared(const char *name)
{
	return !SDL_strcasecmp(name, "bitmaps.map") || !SDL_strcasecmp(name, "sounds.map");
}

/* whether a download takes a file of the list (DATA_MAPS_*) that goes into
folder (DATA_FOLDER_*): the campaign's maps alone; all but them, MCC's
shared sets and Halo PC's; MCC's shared sets alone; every shared file and
no map of the maps folder; or everything */
static BOOL data_download_wanted(int wanted, const char *name, int folder)
{
	if (wanted == DATA_MAPS_CAMPAIGN)
		return folder == DATA_FOLDER_MAPS && data_is_campaign_map(name);
	if (wanted == DATA_MAPS_MULTIPLAYER)
		return folder == DATA_FOLDER_CUSTOM_EDITION || (folder == DATA_FOLDER_MAPS && !data_is_campaign_map(name));
	if (wanted == DATA_MAPS_MCC_SHARED)
		return folder == DATA_FOLDER_MCC_SINGLEPLAYER || folder == DATA_FOLDER_MCC_MULTIPLAYER;
	if (wanted == DATA_MAPS_SHARED_FILES)
		return folder != DATA_FOLDER_MAPS;
	return TRUE;
}

struct data_download_progress
{
	struct data_extraction *extraction;
	const char *name;
	unsigned long long before;
	unsigned long long received;
};

static void data_download_received(void *context, unsigned long long received, unsigned long long total)
{
	struct data_download_progress *progress = context;

	(void)total;
	progress->received = received;
	pthread_mutex_lock(&progress->extraction->lock);
	snprintf(progress->extraction->file, sizeof(progress->extraction->file), "%s", progress->name);
	progress->extraction->done = progress->before + received;
	pthread_mutex_unlock(&progress->extraction->lock);
}

/* a name of the list a file of the maps folder may have: no folders, no
dots in front */
static BOOL data_download_name_valid(const char *name)
{
	const char *character;

	if (!name[0] || name[0] == '.' || strlen(name) >= sizeof(((struct data_download_file *)0)->name))
		return FALSE;
	for (character = name; *character; character++)
	{
		if (!((*character >= 'a' && *character <= 'z') || (*character >= 'A' && *character <= 'Z') ||
			(*character >= '0' && *character <= '9') || *character == '_' || *character == '-' || *character == '.'))
		{
			return FALSE;
		}
	}
	return TRUE;
}

static long long data_file_size(const char *path)
{
	FILE *file = fopen(path, "rb");
	long long size = -1;

	if (!file)
		return -1;
#ifdef _WIN32
	if (_fseeki64(file, 0, SEEK_END) == 0)
		size = _ftelli64(file);
#else
	if (fseeko(file, 0, SEEK_END) == 0)
		size = (long long)ftello(file);
#endif
	fclose(file);
	return size;
}

/* the MCC maps' folder under root: maps_mcc, or mcc_maps where only that one
is (as mcc_maps.c's mcc_maps_folder finds it in the data root, which the
first start's destination is not yet) */
static void data_mcc_folder(const char *root, char *folder, size_t size)
{
	SDL_PathInfo info;

	snprintf(folder, size, "%s" DATA_PATH_SEPARATOR "maps_mcc", root);
	if (SDL_GetPathInfo(folder, &info) && info.type == SDL_PATHTYPE_DIRECTORY)
		return;
	snprintf(folder, size, "%s" DATA_PATH_SEPARATOR "mcc_maps", root);
	if (SDL_GetPathInfo(folder, &info) && info.type == SDL_PATHTYPE_DIRECTORY)
		return;
	snprintf(folder, size, "%s" DATA_PATH_SEPARATOR "maps_mcc", root);
}

/* 64 hex digits into digest */
static BOOL data_parse_sha256(const char *text, unsigned char digest[32])
{
	int index;

	for (index = 0; index < 64; index++)
	{
		char c = text[index];
		int value = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 :
			c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;

		if (value < 0)
			return FALSE;
		if (index & 1)
			digest[index / 2] |= (unsigned char)value;
		else
			digest[index / 2] = (unsigned char)(value << 4);
	}
	return !text[64] || text[64] == '\n' || text[64] == '\r' || text[64] == '\t';
}

#ifdef DATA_DOWNLOAD_SHA256
/* whether the file at path is size bytes whose SHA-256 is digest */
static BOOL data_file_matches(const char *path, unsigned long long size, const unsigned char digest[32])
{
	/* (each call's own buffer: the first start's or an offer's download and
	the shared files' in the background may both be checking a file) */
	enum { BUFFER_SIZE = 1 << 16 };
	unsigned char *buffer;
	struct content_sha256 hash;
	unsigned char actual[32];
	size_t read;
	FILE *file;

	if (data_file_size(path) != (long long)size || !(file = fopen(path, "rb")))
		return FALSE;
	buffer = malloc(BUFFER_SIZE);
	if (!buffer)
	{
		fclose(file);
		return FALSE;
	}
	content_sha256_begin(&hash);
	while ((read = fread(buffer, 1, BUFFER_SIZE, file)) > 0)
		content_sha256_add(&hash, buffer, (int)read);
	fclose(file);
	free(buffer);
	content_sha256_end(&hash, actual);
	return !memcmp(actual, digest, 32);
}

/* copies from to to, its progress reported as a download's */
static BOOL data_copy_file(const char *from, const char *to, struct data_download_progress *progress)
{
	/* (each call's own buffer, as data_file_matches's) */
	enum { BUFFER_SIZE = 1 << 20 };
	unsigned char *buffer = malloc(BUFFER_SIZE);
	unsigned long long copied = 0;
	size_t read;
	FILE *in = buffer ? fopen(from, "rb") : NULL;
	FILE *out = in ? fopen(to, "wb") : NULL;
	BOOL succeeded = in && out;

	while (succeeded && (read = fread(buffer, 1, BUFFER_SIZE, in)) > 0)
	{
		succeeded = fwrite(buffer, 1, read, out) == read;
		copied += read;
		data_download_received(progress, copied, 0);
	}
	if (in && ferror(in))
		succeeded = FALSE;
	if (in)
		fclose(in);
	if (out && fclose(out) != 0)
		succeeded = FALSE;
	free(buffer);
	return succeeded;
}
#endif

static BOOL data_download(struct data_extraction *extraction)
{
	/* (each download's own: the shared files' runs in the background beside
	the others, data_shared_files_start) */
	struct data_download_file files[DATA_DOWNLOAD_FILES];
	static const char *const mcc_sets[] = { "singleplayer", "multiplayer" };
	char folder[1100];
	char custom_edition_folder[1100];
	char mcc_folder[1100];
	char site_url[1100];
	char *last_slash;
	char path[1200];
	char partial[1300];
	char url[1200];
	char line[256];
	unsigned long long total = 0;
	unsigned long long done = 0;
	int count = 0;
	int which;
	FILE *list;

	snprintf(folder, sizeof(folder), "%s" DATA_PATH_SEPARATOR "maps", extraction->destination);
	if (!update_make_directory(folder))
	{
		snprintf(extraction->error, sizeof(extraction->error), "Could not make the folder %s.", folder);
		return FALSE;
	}
	snprintf(url, sizeof(url), "%smaps.txt", extraction->url);
	/* (named for the download: the shared files' may be running beside
	another) */
	snprintf(partial, sizeof(partial), "%s" DATA_PATH_SEPARATOR "maps.txt.%d.partial", folder, extraction->wanted);
	if (!update_download(url, partial, 1ULL << 20, NULL, NULL, extraction->error, sizeof(extraction->error)))
		return FALSE;
	list = fopen(partial, "r");
	while (list && fgets(line, sizeof(line), list) && count < DATA_DOWNLOAD_FILES)
	{
		char *tab = strchr(line, '\t');
		char *name = line;
		char *hash;
		int kind = DATA_FOLDER_MAPS;
		unsigned long long size;

		if (!tab || line[0] == '#')
			continue;
		*tab = 0;
		size = strtoull(tab + 1, &hash, 10);
		if (!strncmp(line, "custom_maps/", 12))
		{
			name = line + 12;
			kind = DATA_FOLDER_CUSTOM_EDITION;
			if (!data_is_custom_edition_shared(name))
				continue;
		}
		else if (!strncmp(line, "mcc_shared/singleplayer/", 24) || !strncmp(line, "mcc_shared/multiplayer/", 23))
		{
			kind = line[11] == 's' ? DATA_FOLDER_MCC_SINGLEPLAYER : DATA_FOLDER_MCC_MULTIPLAYER;
			name = line + (kind == DATA_FOLDER_MCC_SINGLEPLAYER ? 24 : 23);
			if (!data_is_mcc_shared(kind, name))
				continue;
		}
		else if (!strncmp(line, "pc_shared/", 10))
		{
			name = line + 10;
			kind = DATA_FOLDER_HALO_PC;
			if (!data_is_halo_pc_shared(name))
				continue;
		}
		if (!data_download_name_valid(name) || !size || !data_download_wanted(extraction->wanted, name, kind))
			continue;
		snprintf(files[count].name, sizeof(files[count].name), "%s", name);
		files[count].size = size;
		files[count].folder = kind;
		files[count].hashed = *hash == '\t' && data_parse_sha256(hash + 1, files[count].sha256);
		total += size;
		count++;
	}
	if (list)
		fclose(list);
	update_delete_file(partial);
	if (!count)
	{
		snprintf(extraction->error, sizeof(extraction->error), extraction->wanted == DATA_MAPS_MCC_SHARED ?
			"%s lists no MCC shared files." : extraction->wanted == DATA_MAPS_SHARED_FILES ?
			"%s lists no shared files." : "%s lists no files.", url);
		return FALSE;
	}
	pthread_mutex_lock(&extraction->lock);
	extraction->total = total;
	pthread_mutex_unlock(&extraction->lock);

	/* (custom_maps/, mcc_shared/ and pc_shared/: folders beside the URL's,
	https://host/assets/maps/ -> https://host/assets/custom_maps/; their
	files go into maps_ce, maps_mcc/_shared/<set> and maps_pc) */
	snprintf(custom_edition_folder, sizeof(custom_edition_folder), "%s" DATA_PATH_SEPARATOR "maps_ce",
		extraction->destination);
	data_mcc_folder(extraction->destination, mcc_folder, sizeof(mcc_folder));
	snprintf(site_url, sizeof(site_url), "%s", extraction->url);
	site_url[strlen(site_url) - 1] = 0;
	last_slash = strrchr(site_url, '/');
	if (last_slash && last_slash > site_url + 8)
		last_slash[1] = 0;
	else
		site_url[0] = 0;

	for (which = 0; which < count; which++)
	{
		struct data_download_progress progress = { extraction, files[which].name, done, 0 };
		int kind = files[which].folder;

		if (kind != DATA_FOLDER_MAPS)
		{
			char target[1200];
			const char *set = kind == DATA_FOLDER_MCC_SINGLEPLAYER ? mcc_sets[0] : mcc_sets[1];

			/* (a player's own copy of a shared map, Custom Edition's, an MCC
			set's or Halo PC's, is never replaced, whatever its size: another
			language's, say) */
			if (kind == DATA_FOLDER_CUSTOM_EDITION)
				snprintf(target, sizeof(target), "%s", custom_edition_folder);
			else if (kind == DATA_FOLDER_HALO_PC)
				snprintf(target, sizeof(target), "%s" DATA_PATH_SEPARATOR "maps_pc", extraction->destination);
			else
				snprintf(target, sizeof(target), "%s" DATA_PATH_SEPARATOR "_shared" DATA_PATH_SEPARATOR "%s",
					mcc_folder, set);
			snprintf(path, sizeof(path), "%s" DATA_PATH_SEPARATOR "%s", target, files[which].name);
			if (!site_url[0] || data_file_size(path) >= 0)
			{
				done += files[which].size;
				continue;
			}
			if (kind == DATA_FOLDER_MCC_SINGLEPLAYER || kind == DATA_FOLDER_MCC_MULTIPLAYER)
			{
				char shared[1200];

				snprintf(shared, sizeof(shared), "%s" DATA_PATH_SEPARATOR "_shared", mcc_folder);
				if (!update_make_directory(mcc_folder) || !update_make_directory(shared))
				{
					snprintf(extraction->error, sizeof(extraction->error), "Could not make the folder %s.", shared);
					return FALSE;
				}
			}
			if (!update_make_directory(target))
			{
				snprintf(extraction->error, sizeof(extraction->error), "Could not make the folder %s.", target);
				return FALSE;
			}
#ifdef DATA_DOWNLOAD_SHA256
			/* (MCC's multiplayer set is Halo Custom Edition's own bitmaps.map
			and sounds.map: maps_ce's copy, when the list's SHA-256 says it is
			the same file, is copied instead of downloaded again) */
			if (kind == DATA_FOLDER_MCC_MULTIPLAYER && files[which].hashed)
			{
				char custom_edition_path[1200];

				snprintf(custom_edition_path, sizeof(custom_edition_path), "%s" DATA_PATH_SEPARATOR "%s",
					custom_edition_folder, files[which].name);
				snprintf(partial, sizeof(partial), "%s.partial", path);
				if (data_file_matches(custom_edition_path, files[which].size, files[which].sha256))
				{
					platform_log("copying %s to %s", custom_edition_path, path);
					if (data_copy_file(custom_edition_path, partial, &progress) &&
						data_file_size(partial) == (long long)files[which].size && rename(partial, path) == 0)
					{
						done += files[which].size;
						continue;
					}
					update_delete_file(partial);
				}
			}
#endif
			if (kind == DATA_FOLDER_CUSTOM_EDITION)
				snprintf(url, sizeof(url), "%scustom_maps/%s", site_url, files[which].name);
			else if (kind == DATA_FOLDER_HALO_PC)
				snprintf(url, sizeof(url), "%spc_shared/%s", site_url, files[which].name);
			else
				snprintf(url, sizeof(url), "%smcc_shared/%s/%s", site_url, set, files[which].name);
		}
		else
		{
			snprintf(path, sizeof(path), "%s" DATA_PATH_SEPARATOR "%s", folder, files[which].name);
			if (data_file_size(path) == (long long)files[which].size)
			{
				done += files[which].size;
				continue;
			}
			snprintf(url, sizeof(url), "%s%s", extraction->url, files[which].name);
		}
		snprintf(partial, sizeof(partial), "%s.partial", path);
		platform_log("downloading %s", url);
		if (!update_download(url, partial, files[which].size, data_download_received, &progress, extraction->error,
			sizeof(extraction->error)))
		{
			update_delete_file(partial);
			return FALSE;
		}
		if (data_file_size(partial) != (long long)files[which].size
#ifdef DATA_DOWNLOAD_SHA256
			|| (files[which].hashed && !data_file_matches(partial, files[which].size, files[which].sha256))
#endif
			)
		{
			update_delete_file(partial);
			snprintf(extraction->error, sizeof(extraction->error), "%s did not arrive whole; try again.",
				files[which].name);
			return FALSE;
		}
		update_delete_file(path);
		if (rename(partial, path) != 0)
		{
			snprintf(extraction->error, sizeof(extraction->error), "Could not put %s in place.", files[which].name);
			return FALSE;
		}
		done += files[which].size;
	}
	return TRUE;
}

static void *data_extraction_thread(void *context)
{
	struct data_extraction *extraction = context;
	BOOL succeeded;

	if (extraction->url[0])
	{
		/* (the setup's Download, the player's own: with internet play off
		too, network_gate.h; the shared files' own thread asks for nothing) */
#ifdef HALO_GAME_BROWSER
		network_player_asks_begin();
#endif
		succeeded = data_download(extraction);
#ifdef HALO_GAME_BROWSER
		network_player_asks_end();
#endif
	}
	else switch (extraction->kind)
	{
	case _data_halo_pc_disc:
		succeeded = pc_disc_extract_maps(extraction->image, extraction->destination, data_extraction_progress,
			extraction, extraction->error, sizeof(extraction->error)) != 0;
		break;
	case _data_custom_edition_installer:
		succeeded = ce_installer_extract_maps(extraction->image, extraction->destination,
			data_extraction_progress, extraction, extraction->error, sizeof(extraction->error)) != 0;
		break;
	case _data_spv3:
		succeeded = spv3_installer_install(extraction->image, extraction->destination, data_extraction_progress,
			extraction, extraction->error, sizeof(extraction->error)) != 0;
		break;
	case _data_halo2_disc:
	case _data_halo3_disc:
	{
		/* (the disc's maps folder whole, into the folder of its set beside
		assets_halo: halo2_files.h) */
		char folder[sizeof(extraction->destination) + 64];

		snprintf(folder, sizeof(folder), "%s/%s", extraction->destination,
			extraction->kind == _data_halo2_disc ? HALO2_FILES_FOLDER_XBOX : HALO3_FILES_FOLDER_XBOX360);
		succeeded = xiso_copy_folder(extraction->image, "maps", folder, data_extraction_progress, extraction,
			extraction->error, sizeof(extraction->error)) != 0;
		break;
	}
	default:
		succeeded = xiso_extract_maps(extraction->image, extraction->destination, data_extraction_progress,
			extraction, extraction->error, sizeof(extraction->error)) != 0;
		break;
	}
	pthread_mutex_lock(&extraction->lock);
	extraction->succeeded = succeeded;
	extraction->finished = TRUE;
	pthread_mutex_unlock(&extraction->lock);
	return NULL;
}

/* starts copying the maps out of image (a kind of _data_*), or, when image is
NULL, downloading them from url (the files wanted: DATA_MAPS_*), on a thread
of its own; one at a time */
static BOOL data_extraction_start(int kind, const char *image, const char *url, const char *destination,
	int wanted, char *error, int error_size)
{
	static BOOL lock_made;
	pthread_t thread;

	pthread_mutex_lock(&extraction_start_lock);
	if (lock_made)
	{
		BOOL busy;

		pthread_mutex_lock(&extraction.lock);
		busy = extraction.running && !extraction.finished;
		pthread_mutex_unlock(&extraction.lock);
		if (busy)
		{
			pthread_mutex_unlock(&extraction_start_lock);
			snprintf(error, (size_t)error_size, "Maps are being copied already.");
			return FALSE;
		}
		pthread_mutex_destroy(&extraction.lock);
	}
	memset(&extraction, 0, sizeof(extraction));
	pthread_mutex_init(&extraction.lock, NULL);
	lock_made = TRUE;
	extraction.kind = kind;
	extraction.running = TRUE;
	snprintf(extraction.image, sizeof(extraction.image), "%s", image ? image : "");
	snprintf(extraction.url, sizeof(extraction.url), "%s", image ? "" : url);
	snprintf(extraction.destination, sizeof(extraction.destination), "%s", destination);
	extraction.wanted = wanted;
	if (pthread_create(&thread, NULL, data_extraction_thread, &extraction) != 0)
	{
		extraction.running = FALSE;
		pthread_mutex_unlock(&extraction_start_lock);
		snprintf(error, (size_t)error_size, "Could not start the extraction.");
		return FALSE;
	}
	/* (waited for through extraction.finished; the Windows port's threads
	cannot be joined) */
	pthread_detach(thread);
	pthread_mutex_unlock(&extraction_start_lock);
	return TRUE;
}

BOOL platform_import_start(int kind, const char *image, const char *destination, char *error, int error_size)
{
	return data_extraction_start(kind, image, NULL, destination, DATA_MAPS_ALL, error, error_size);
}

void platform_import_cancel(void)
{
	/* (only SPV3's install stops part way: spv3_installer.c) */
	pthread_mutex_lock(&extraction.lock);
	if (extraction.kind == _data_spv3 && extraction.running && !extraction.finished)
		spv3_installer_cancel();
	pthread_mutex_unlock(&extraction.lock);
}

BOOL platform_import_poll(char *file, int file_size, unsigned long long *done, unsigned long long *total,
	BOOL *succeeded, char *error, int error_size)
{
	BOOL finished;

	pthread_mutex_lock(&extraction.lock);
	finished = extraction.finished;
	if (file && file_size > 0)
		snprintf(file, (size_t)file_size, "%s", extraction.file);
	if (done)
		*done = extraction.done;
	if (total)
		*total = extraction.total;
	if (succeeded)
		*succeeded = extraction.succeeded;
	if (finished && error && error_size > 0)
		snprintf(error, (size_t)error_size, "%s", extraction.succeeded ? "" : extraction.error);
	pthread_mutex_unlock(&extraction.lock);
	return finished;
}

/* copies the maps out of the file picked (a kind of _data_*), or downloads
them from url when image is NULL (the files wanted: DATA_MAPS_*), showing how
far it has got; closing the window quits, but for a download while the game
runs (in_game), which goes on to its end. The bytes written in written (0
when the folder had them all). (This fork's message boxes and downloads use
it with the launcher too: launcher.c's own Add from a file polls
platform_import_poll in the game's window) */
static BOOL data_extract(int kind, const char *image, const char *url, const char *destination, int wanted,
	BOOL in_game, unsigned long long *written, char *error, int error_size)
{
	const char *title = !image ? (wanted == DATA_MAPS_CAMPAIGN ? "Downloading the campaign's maps..." :
		wanted == DATA_MAPS_MCC_SHARED ? "Downloading MCC's shared files..." : "Downloading the maps folder...") :
		kind == _data_halo_pc_disc ? "Importing Halo PC maps..." :
		kind == _data_custom_edition_installer ? "Importing Custom Edition maps..." :
		kind == _data_halo2_disc ? "Importing Halo 2 maps..." : kind == _data_halo3_disc ? "Importing Halo 3 maps..." :
		"Extracting the maps folder...";
	SDL_Window *window;
	SDL_Renderer *renderer = NULL;
	BOOL finished = FALSE, succeeded = FALSE;
	unsigned long long done = 0, total = 0;

	if (!data_extraction_start(kind, image, url, destination, wanted, error, error_size))
		return FALSE;
	window = SDL_CreateWindow("Fractum Halo", 640, 150, 0);
	if (window)
	{
		renderer = SDL_CreateRenderer(window, NULL);
		if (renderer)
			SDL_SetRenderVSync(renderer, 1);
	}
	while (!finished)
	{
		SDL_Event event;
		char file[256];

		while (SDL_PollEvent(&event))
		{
			if (event.type == SDL_EVENT_QUIT || (event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED && !in_game))
			{
				platform_log("extraction cancelled");
				exit(EXIT_SUCCESS);
			}
		}
		finished = platform_import_poll(file, sizeof(file), &done, &total, &succeeded, error, error_size);
		if (renderer)
		{
			char line[320];
			SDL_FRect bar = { 20.0f, 100.0f, 600.0f, 24.0f };
			float fraction = total ? (float)((double)done / (double)total) : 0.0f;

			SDL_SetRenderDrawColor(renderer, 12, 16, 20, 255);
			SDL_RenderClear(renderer);
			SDL_SetRenderDrawColor(renderer, 230, 230, 230, 255);
			SDL_SetRenderScale(renderer, 2.0f, 2.0f);
			SDL_RenderDebugText(renderer, 10.0f, 10.0f, title);
			SDL_SetRenderScale(renderer, 1.0f, 1.0f);
			snprintf(line, sizeof(line), "%s  (%llu of %llu MB)", file, done >> 20, total >> 20);
			SDL_RenderDebugText(renderer, 20.0f, 70.0f, line);
			SDL_SetRenderDrawColor(renderer, 60, 66, 72, 255);
			SDL_RenderFillRect(renderer, &bar);
			bar.w *= fraction;
			SDL_SetRenderDrawColor(renderer, 90, 160, 90, 255);
			SDL_RenderFillRect(renderer, &bar);
			SDL_RenderPresent(renderer);
		}
		SDL_Delay(16);
	}
	if (renderer)
		SDL_DestroyRenderer(renderer);
	if (window)
		SDL_DestroyWindow(window);
	*written = done;
	return succeeded;
}

struct data_image_choice
{
	SDL_AtomicInt done;
	BOOL failed;
	char path[1024];
	char error[256];
};

static void SDLCALL data_image_chosen(void *userdata, const char * const *files, int filter)
{
	struct data_image_choice *choice = userdata;

	(void)filter;
	if (!files)
	{
		/* no dialog could be shown (SDL needs the desktop portal through
		libdbus, or zenity) */
		choice->failed = TRUE;
		snprintf(choice->error, sizeof(choice->error), "%s",
			*SDL_GetError() ? SDL_GetError() : "no desktop portal or zenity");
	}
	else if (files[0])
	{
		snprintf(choice->path, sizeof(choice->path), "%s", files[0]);
	}
	SDL_SetAtomicInt(&choice->done, 1);
}

/* a disc image in the folder the maps are extracted to (next to the
executable), for systems where no file dialog can be shown */
static BOOL data_find_image(const char *directory, char *path, int size)
{
	static const char *const patterns[] = { "*.iso", "*.xiso" };
	int pattern;

	for (pattern = 0; pattern < (int)(sizeof(patterns) / sizeof(patterns[0])); pattern++)
	{
		int count = 0;
		char **files = SDL_GlobDirectory(directory, patterns[pattern], SDL_GLOB_CASEINSENSITIVE, &count);

		if (files && count > 0)
		{
			snprintf(path, (size_t)size, "%s/%s", directory, files[0]);
			SDL_free(files);
			return TRUE;
		}
		SDL_free(files);
	}
	return FALSE;
}

/* the file the player picks (Halo PC's first with halo_pc); FALSE if they
pick none, with *failed set (and error written) when no dialog could be
shown */
static BOOL data_choose_image(char *path, int size, BOOL halo_pc, BOOL *failed, char *error, int error_size)
{
	static const SDL_DialogFileFilter xbox_filters[] =
	{
		{ "Xbox disc images", "iso;xiso" },
		{ "Halo PC CD images and the Custom Edition installer", "iso;exe" },
		{ "All files", "*" },
	};
	static const SDL_DialogFileFilter halo_pc_filters[] =
	{
		{ "Halo PC CD images and the Custom Edition installer", "iso;exe" },
		{ "Xbox disc images", "iso;xiso" },
		{ "All files", "*" },
	};
	static struct data_image_choice choice;

	memset(&choice, 0, sizeof(choice));
	SDL_ShowOpenFileDialog(data_image_chosen, &choice, NULL, halo_pc ? halo_pc_filters : xbox_filters, 3, NULL,
		false);
	/* the dialog answers through events (and on some systems another
	thread) */
	while (!SDL_GetAtomicInt(&choice.done))
	{
		SDL_PumpEvents();
		SDL_Delay(50);
	}
	*failed = choice.failed;
	if (choice.failed)
		snprintf(error, (size_t)error_size, "%s", choice.error);
	if (!choice.path[0])
		return FALSE;
	snprintf(path, (size_t)size, "%s", choice.path);
	return TRUE;
}


/* what a picked file holds (an Xbox image of a whole disc has a CD's file
system too, so it is looked for first) */
int platform_import_kind(const char *path)
{
	if (xiso_is_image(path))
	{
#ifdef HALO_HALO2
		/* (Halo 2's and Halo 3's discs, by their maps folder; any other
		Xbox disc is Halo's, which says what it lacks) */
		switch (xiso_game(path))
		{
		case XISO_GAME_HALO2:
			return _data_halo2_disc;
		case XISO_GAME_HALO3:
			return _data_halo3_disc;
		default:
			break;
		}
#endif
		return _data_xbox_disc;
	}
	if (ce_installer_is_installer(path))
		return _data_custom_edition_installer;
	if (pc_disc_is_image(path))
		return _data_halo_pc_disc;
#if defined(HALO_64BIT) && defined(HALO_CUSTOM_EDITION) && !defined(HALO_WINDOW_TRANSLATED)
	/* (SPV3's release, its zip or the folder it was unpacked to:
	spv3_installer.c; only where SPV3 mode runs, the 64-bit desktop builds,
	as the setup screen's row) */
	if (spv3_installer_is_release(path))
		return _data_spv3;
#endif
	return _data_unknown;
}

/* destination's folder of the Xbox maps (into maps, size bytes), where it
is: assets_halo/maps, or maps where that stayed (game_assets.h) */
static const char *data_xbox_maps_folder(const char *destination, char *maps, unsigned long size)
{
	platform_assets_folder(destination, "maps", maps, size);
	return maps;
}

/* whether the Xbox maps are in destination's maps folder (assets_halo/maps,
or maps as before 0.9.3) */
static BOOL data_has_xbox_maps(const char *destination)
{
	char maps[1100];
	char on_disk[256];

	platform_assets_folder(destination, "maps", maps, sizeof(maps));
	return posix_find_entry_case_insensitive(maps, "ui.map", on_disk, sizeof(on_disk)) != 0;
}

#if !defined(HALO_SERVER) && !defined(HALO_CONSOLE_SETUP_SCREENS)
/* RecompLauncher's setup step (the prepare of recomplauncher.json): with
--prepare, the maps copied out of the files the player picked on the
launcher's setup screen, as the Welcome screen's ADD YOUR MAPS copies them,
with no window, how far it has got said on the standard output in the
launcher's words ("progress 0.4 <text>"), and the game exits: 0 once the
files given are in the data folder, 1 with the reason last (and
"wrong-input <id> <reason>" for a file that isn't what its row asked for).
Each file is one argument, --<id>=<path> (the launcher leaves out the ones
the player didn't pick): game, an Xbox disc image of Halo; pc, Halo PC's CD
image or the Custom Edition installer; halo2, Halo 2's Xbox disc image;
halo3, Halo 3's Xbox 360 disc image. Files already copied aren't copied
again, so each new release's run is quick ("progress 1 Already built"),
and RECOMPLAUNCHER_SETUP_DONE is written in the data folder at the end.
Without --prepare nothing changes */
#define RECOMPLAUNCHER_SETUP_DONE "recomplauncher-setup.txt"

static const struct
{
	const char *id;
	const char *what;
	/* (the reason a file that isn't one is turned away with) */
	const char *wrong;
} prepare_inputs[] =
{
	{ "game", "your Xbox maps", "That isn't an Xbox disc image of Halo. Choose your Halo disc image (.iso or .xiso)." },
	{ "pc", "your Halo PC maps", "That isn't a Halo PC CD image or the Custom Edition installer." },
	{ "halo2", "your Halo 2 maps", "That isn't Halo 2's Xbox disc image." },
	{ "halo3", "your Halo 3 maps", "That isn't Halo 3's Xbox 360 disc image." },
};

/* whether the files of that kind of import are in root already */
static BOOL prepare_has_files(int kind, const char *root)
{
	char folder[1100], on_disk[256];

	switch (kind)
	{
	case _data_xbox_disc:
		return data_has_xbox_maps(root);
	case _data_halo_pc_disc:
	case _data_custom_edition_installer:
		return platform_assets_folder(root, kind == _data_halo_pc_disc ? "maps_pc" : "maps_ce", folder,
			sizeof(folder)) && posix_find_entry_case_insensitive(folder, "bloodgulch.map", on_disk, sizeof(on_disk));
	case _data_halo2_disc:
	case _data_halo3_disc:
		snprintf(folder, sizeof(folder), "%s/%s", root,
			kind == _data_halo2_disc ? HALO2_FILES_FOLDER_XBOX : HALO3_FILES_FOLDER_XBOX360);
		return posix_find_entry_case_insensitive(folder, "shared.map", on_disk, sizeof(on_disk)) != 0;
	default:
		return FALSE;
	}
}

/* whether a row's maps are in root already: the Xbox maps; Halo PC's or
Custom Edition's; Halo 2's; Halo 3's */
static BOOL prepare_row_done(size_t input, const char *root)
{
	switch (input)
	{
	case 0:
		return prepare_has_files(_data_xbox_disc, root);
	case 1:
		return prepare_has_files(_data_halo_pc_disc, root) || prepare_has_files(_data_custom_edition_installer, root);
	case 2:
		return prepare_has_files(_data_halo2_disc, root);
	default:
		return prepare_has_files(_data_halo3_disc, root);
	}
}

/* the kind of file a row takes, of what platform_import_kind found:
TRUE when it fits */
static BOOL prepare_kind_fits(size_t input, int kind)
{
	switch (input)
	{
	case 0:
		return kind == _data_xbox_disc;
	case 1:
		return kind == _data_halo_pc_disc || kind == _data_custom_edition_installer;
	case 2:
		return kind == _data_halo2_disc;
	default:
		return kind == _data_halo3_disc;
	}
}

static void prepare_say(const char *format, ...)
{
	va_list arguments;

	va_start(arguments, format);
	vprintf(format, arguments);
	va_end(arguments);
	printf("\n");
	fflush(stdout);
}

/* one file imported into root, its share of the progress from start to
end, and copied set when it was copied (not there already); FALSE (and the
lines said) when it failed */
static BOOL prepare_import(size_t input, const char *path, const char *root, double start, double end,
	BOOL *copied)
{
	const char *id = prepare_inputs[input].id;
	int kind;
	char error[512] = "";
	BOOL succeeded = FALSE;
	int said = -1;

	/* (first: a file of an earlier run, gone since, is never needed again
	once its maps are copied) */
	if (prepare_row_done(input, root))
	{
		platform_log("recomplauncher: %s are in %s already", prepare_inputs[input].what, root);
		return TRUE;
	}
	kind = platform_import_kind(path);
	if (!prepare_kind_fits(input, kind))
	{
		platform_log("recomplauncher: --%s=%s is not what that row takes (kind %d)", id, path, kind);
		prepare_say("wrong-input %s %s", id, prepare_inputs[input].wrong);
		return FALSE;
	}
	*copied = TRUE;
	prepare_say("progress %.2f Copying %s", start, prepare_inputs[input].what);
	if (!platform_import_start(kind, path, root, error, sizeof(error)))
	{
		prepare_say("%s", error);
		return FALSE;
	}
	for (;;)
	{
		unsigned long long done = 0, total = 0;
		int percent;

		if (platform_import_poll(NULL, 0, &done, &total, &succeeded, error, sizeof(error)))
			break;
		percent = total ? (int)(done * 100 / total) : 0;
		if (percent != said)
		{
			said = percent;
			prepare_say("progress %.2f Copying %s: %d%%", start + (end - start) * percent / 100.0,
				prepare_inputs[input].what, percent);
		}
		SDL_Delay(250);
	}
	if (!succeeded)
	{
		platform_log("recomplauncher: copying %s failed: %s", prepare_inputs[input].what, error);
		prepare_say("Couldn't copy %s. %s", prepare_inputs[input].what, error);
		return FALSE;
	}
	platform_log("recomplauncher: copied %s from %s", prepare_inputs[input].what, path);
	return TRUE;
}

void platform_prepare_from_command_line(void)
{
	char argument[1100], paths[sizeof(prepare_inputs) / sizeof(*prepare_inputs)][1100];
	size_t input, given = 0, done = 0;
	int index, prepare = 0;
	BOOL copied = FALSE;
	const char *root;
	char marker[1200];
	FILE *file;

	for (index = 1; posix_command_line_argument(index, argument, sizeof(argument)); index++)
	{
		if (!strcmp(argument, "--prepare"))
			prepare = 1;
	}
	if (!prepare)
		return;
	memset(paths, 0, sizeof(paths));
	for (index = 1; posix_command_line_argument(index, argument, sizeof(argument)); index++)
	{
		for (input = 0; input < sizeof(prepare_inputs) / sizeof(*prepare_inputs); input++)
		{
			size_t length = strlen(prepare_inputs[input].id);

			if (!strncmp(argument, "--", 2) && !strncmp(argument + 2, prepare_inputs[input].id, length) &&
				argument[2 + length] == '=' && argument[3 + length])
			{
				snprintf(paths[input], sizeof(paths[input]), "%s", argument + 3 + length);
			}
		}
	}
	root = platform_data_root();
	posix_make_directory(root);
	platform_log("recomplauncher: the setup step, into %s", root);
	snprintf(marker, sizeof(marker), "%s/" RECOMPLAUNCHER_SETUP_DONE, root);
	/* (taken away first: a run cut short never looks finished) */
	remove(marker);
	for (input = 0; input < sizeof(prepare_inputs) / sizeof(*prepare_inputs); input++)
		given += paths[input][0] != '\0';
	for (input = 0; input < sizeof(prepare_inputs) / sizeof(*prepare_inputs); input++)
	{
		if (!paths[input][0])
			continue;
		if (!prepare_import(input, paths[input], root, (double)done / (double)given,
				(double)(done + 1) / (double)given, &copied))
		{
			exit(EXIT_FAILURE);
		}
		done++;
	}
	file = fopen(marker, "w");
	if (file)
	{
		fprintf(file, "Set up by Fractum Halo %s for RecompLauncher.\n", updater_version());
		fclose(file);
	}
	/* (the launcher's own words for a step with nothing to do) */
	prepare_say(copied ? "progress 1 Your maps are in place" : "progress 1 Already built");
	exit(EXIT_SUCCESS);
}
#endif

/* (port, this fork: data_extract stays for the launcher and missing maps;
a console with the port's start-up screens has its own
platform_offer_game_data, ChupathingyCE's HALO_CONSOLE_SETUP_SCREENS) */
#ifndef HALO_CONSOLE_SETUP_SCREENS
/* "make the folders": the maps folders made empty, what goes where shown,
and checked again when the player says so; TRUE once the Xbox maps are
there, FALSE to go back to the choices */
static BOOL data_make_folders(const char *destination)
{
	static const char *const folders[] = { "maps", "maps_ce", "maps_pc", "maps_md" };
	static const SDL_MessageBoxButtonData buttons[] =
	{
		{ SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, "Check again" },
		{ SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "Back" },
	};
	char message[1400];
	char maps[1100];
	size_t index;

	for (index = 0; index < sizeof(folders) / sizeof(folders[0]); index++)
	{
		char path[1100];

		platform_assets_folder_make(destination, folders[index], path, sizeof(path));
	}
	/* (and the map packs' folders, each with its README.txt) */
	map_pack_folders_make(destination);
	platform_log("made the maps folders in %s", destination);
	snprintf(message, sizeof(message),
		"The folders are in %s:\n\n"
		GAME_ASSETS_SHOWN_XBOX ": the Xbox maps, with ui.map. Required.\n"
		GAME_ASSETS_SHOWN_CE ": Custom Edition maps, with bitmaps.map, sounds.map and loc.map.\n"
		GAME_ASSETS_SHOWN_PC ": the maps from your Halo PC disc.\n"
		GAME_ASSETS_SHOWN_MD ": HaloMD maps.\n"
		GAME_ASSETS_SHOWN("maps_cex, maps_spv3, maps_mcc, maps_os", "cex, spv3, mcc and os in assets_halo")
		": Halo CE+ Xbox, SPV3, Halo MCC and OpenSauce maps. Each has a README.txt.\n\n"
		"Put the files in, then choose Check again.",
		destination);
	for (;;)
	{
		SDL_MessageBoxData question = { SDL_MESSAGEBOX_INFORMATION, NULL, "Fractum Halo", message, 2, buttons,
			NULL };
		int answer = 0;

		if (!SDL_ShowMessageBox(&question, &answer) || answer != 1)
			return FALSE;
		if (data_has_xbox_maps(destination))
		{
			platform_log("the Xbox maps are in %s", data_xbox_maps_folder(destination, maps, sizeof(maps)));
			return TRUE;
		}
		snprintf(message, sizeof(message),
			"There is no ui.map in %s yet.\n\n"
			"Copy the maps folder of your Xbox disc there, then choose Check again.",
			data_xbox_maps_folder(destination, maps, sizeof(maps)));
	}
}

static BOOL data_offer_message_boxes(const char *destination)
{
	enum
	{
		_choice_quit,
		_choice_xbox,
		_choice_halo_pc,
		_choice_folders,
		_choice_download_all,
		_choice_download_multiplayer,
	};
	/* (with a download URL, its two downloads first) */
	static const SDL_MessageBoxButtonData download_buttons[] =
	{
		{ SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, _choice_download_multiplayer, "Multiplayer only" },
		{ 0, _choice_download_all, "Everything" },
		{ 0, _choice_xbox, "Xbox disc image" },
		{ 0, _choice_halo_pc, "Halo PC or Custom Edition" },
		{ 0, _choice_folders, "Make the folders" },
		{ SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, _choice_quit, "Quit" },
	};
	static const SDL_MessageBoxButtonData buttons[] =
	{
		{ SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, _choice_xbox, "Xbox disc image" },
		{ 0, _choice_halo_pc, "Halo PC or Custom Edition" },
		{ 0, _choice_folders, "Make the folders" },
		{ SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, _choice_quit, "Quit" },
	};
	const char *url = config_string("data.download_url");
	BOOL download = !strncmp(url, "https://", 8) && url[strlen(url) - 1] == '/';
	char host[128] = "";
	char message[2600];
	char maps[1100];
	char found[1024];
	BOOL image_found;

	/* not for runs nobody is watching, nor under gamescope (the player adds
	the maps from the desktop) */
	if (config_boolean("debug.hidden_window") || config_real("debug.exit_after") > 0.0)
		return FALSE;
	if (updater_gamescope())
	{
		platform_log("no game data: start Chupathingy once from Desktop Mode to add the maps");
		return FALSE;
	}
	if (!SDL_Init(SDL_INIT_VIDEO))
		return FALSE;
	if (download)
	{
		const char *start = url + 8;
		const char *end = strchr(start, '/');

		snprintf(host, sizeof(host), "%.*s", (int)(end - start), start);
		snprintf(message, sizeof(message),
			"Fractum Halo plays Halo with the maps from the Xbox disc. Download them from %s into %s?\n\n"
			"Multiplayer only: the multiplayer maps, the menus and Halo Custom Edition's shared maps, "
			"about 0.5 GB. The campaign's maps are offered when you first play the campaign.\n\n"
			"Everything: the campaign's maps as well, and the shared files Halo MCC's Workshop maps can need, "
			"about 2.3 GB.\n\n"
			"Or add them yourself:\n"
			"Xbox disc image: a disc image (.iso) of Halo: Combat Evolved, its maps copied in.\n"
			"Halo PC or Custom Edition (optional): a Halo PC CD image (.iso) or the "
			"Custom Edition installer (halocesetup_en_1.00.exe).\n"
			"Make the folders: empty map folders to fill yourself.",
			host, destination);
	}
	else
	{
		snprintf(message, sizeof(message),
			"Fractum Halo needs the maps from your Halo: Combat Evolved Xbox disc. Add them from:\n\n"
			"Xbox disc image: a disc image (.iso), copied into %s.\n\n"
			"Halo PC or Custom Edition (optional): a Halo PC CD image (.iso) or the "
			"Custom Edition installer (halocesetup_en_1.00.exe).\n\n"
			"Make the folders: empty map folders to fill yourself.\n\n"
			"(Or set paths.data in config.toml.)",
			data_xbox_maps_folder(destination, maps, sizeof(maps)));
	}
	/* (a disc image beside the game, where the maps go, is the Xbox disc
	image's choice, with no file dialog) */
	image_found = data_find_image(destination, found, sizeof(found));
	if (image_found)
	{
		size_t length = strlen(message);

		snprintf(message + length, sizeof(message) - length,
			"\n\nXbox disc image: %s, which is in that folder, is the one used.", found);
	}
	for (;;)
	{
		SDL_MessageBoxData question = { SDL_MESSAGEBOX_INFORMATION, NULL, "Fractum Halo", message,
			download ? 6 : 4, download ? download_buttons : buttons, NULL };
		char image[1024];
		char error[512];
		unsigned long long written = 0;
		int answer = _choice_quit;
		int kind;
		BOOL failed = FALSE;

		if (!SDL_ShowMessageBox(&question, &answer) || answer == _choice_quit)
		{
			platform_log("no game data: quitting");
			exit(EXIT_SUCCESS);
		}
		if (answer == _choice_download_all || answer == _choice_download_multiplayer)
		{
			int wanted = answer == _choice_download_multiplayer ? DATA_MAPS_MULTIPLAYER : DATA_MAPS_ALL;

			platform_log("downloading the maps folder (%s) from %s to %s",
				wanted == DATA_MAPS_MULTIPLAYER ? "multiplayer only" : "everything", url, destination);
			if (data_extract(_data_xbox_disc, NULL, url, destination, wanted, FALSE, &written, error,
				sizeof(error)))
			{
				platform_log("downloaded the maps folder");
				return TRUE;
			}
			platform_log("download failed: %s", error);
			SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Fractum Halo", error, NULL);
			continue;
		}
		if (answer == _choice_folders)
		{
			if (data_make_folders(destination))
				return TRUE;
			continue;
		}
		if (answer == _choice_xbox && image_found)
		{
			snprintf(image, sizeof(image), "%s", found);
		}
		else if (!data_choose_image(image, sizeof(image), answer == _choice_halo_pc, &failed, error, sizeof(error)))
		{
			char explanation[1400];

			/* no file picked: ask again */
			if (!failed)
				continue;
			/* no dialog could be shown: the other choices stay */
			platform_log("no file dialog: %s", error);
			snprintf(explanation, sizeof(explanation),
				"No file dialog could be shown (%s).\n\n"
				"Put the disc image (.iso) in %s and start Fractum Halo again, "
				"or install zenity.",
				error, destination);
			SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Fractum Halo", explanation, NULL);
			continue;
		}
		kind = platform_import_kind(image);
		if (kind == _data_unknown)
		{
			platform_log("%s is no disc image or installer this reads", image);
			image_found = FALSE;
			SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Fractum Halo",
				"That file is not an Xbox disc image, a Halo PC CD image or the Custom Edition installer.",
				NULL);
			continue;
		}
		platform_log("importing maps from %s to %s", image, destination);
		if (!data_extract(kind, image, NULL, destination, DATA_MAPS_ALL, FALSE, &written, error, sizeof(error)))
		{
			platform_log("extraction failed: %s", error);
			image_found = FALSE;
			SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Fractum Halo", error, NULL);
			continue;
		}
		if (kind == _data_xbox_disc)
		{
			platform_log("extracted the maps folder");
			return TRUE;
		}
		if (kind == _data_halo2_disc || kind == _data_halo3_disc)
		{
			const char *folder = kind == _data_halo2_disc ? HALO2_FILES_FOLDER_XBOX : HALO3_FILES_FOLDER_XBOX360;
			char done[400];

			platform_log("imported %llu MB of maps into %s/%s", written >> 20, destination, folder);
			halo2_files_forget();
			snprintf(done, sizeof(done), "The %s maps are in %s.%s", kind == _data_halo2_disc ? "Halo 2" : "Halo 3",
				folder, data_has_xbox_maps(destination) ? "" : "\n\nNext, add the Xbox maps: choose Xbox disc image.");
			SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, "Fractum Halo", done, NULL);
			if (data_has_xbox_maps(destination))
				return TRUE;
			continue;
		}
		{
			const char *folder = kind == _data_halo_pc_disc ? GAME_ASSETS_SHOWN_PC : GAME_ASSETS_SHOWN_CE;
			char done[1400];

			platform_log("imported %llu MB of maps into %s/%s", written >> 20, destination, folder);
			snprintf(done, sizeof(done), "%s\n\nNext, add the Xbox maps: choose Xbox disc image or a download.",
				written ? (kind == _data_halo_pc_disc ? "The Halo PC maps are in " GAME_ASSETS_SHOWN_PC "." :
					"The Custom Edition maps are in " GAME_ASSETS_SHOWN_CE ".") :
				(kind == _data_halo_pc_disc ? GAME_ASSETS_SHOWN_PC " already has these maps." :
					GAME_ASSETS_SHOWN_CE " already has these maps."));
			if (data_has_xbox_maps(destination))
			{
				SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, "Fractum Halo",
					written ? "The maps are added." : "The folder already has these maps.", NULL);
				return TRUE;
			}
			SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, "Fractum Halo", done, NULL);
		}
	}
}


/* the first start without the Xbox maps. This fork: its message boxes, which
offer the download (data.download_url) first; the launcher's Welcome
(launcher.c, in the game's window), ChupathingyCE's, when there is no
download to offer */
BOOL platform_offer_game_data(char *destination, unsigned long size)
{
#ifdef HALO_LAUNCHER
	/* (the window it opens finds the data root again while it is being
	found: asked once) */
	static BOOL offering;
	BOOL found;

	/* (not for CI's bgfx shader check, HALO_BGFX_SHADER_CHECK: with no maps,
	it goes on as ChupathingyCE's does, to the check before any window) */
	if (data_download_offered() && !getenv("HALO_BGFX_SHADER_CHECK"))
		return data_offer_message_boxes(destination);
	/* not for runs nobody is watching, nor under gamescope (the player adds
	the maps from the desktop) */
	if (offering || config_boolean("debug.hidden_window") || config_real("debug.exit_after") > 0.0)
		return FALSE;
	if (updater_gamescope())
	{
		platform_log("no game data: start Fractum Halo once from Desktop Mode to add the maps");
		return FALSE;
	}
	offering = TRUE;
	found = launcher_welcome(destination, size);
	offering = FALSE;
	return found;
#else
	(void)size;
	return data_offer_message_boxes(destination);
#endif
}
#endif

/* a level the game cannot find in its maps folder (cache_files_windows.c):
one of the campaign's, left out by the first start's Multiplayer only, is
offered for download with the rest of the campaign's maps; TRUE once they
are here */
BOOL platform_offer_missing_map(const char *name)
{
	static const SDL_MessageBoxButtonData buttons[] =
	{
		{ SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, "Download" },
		{ SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "Not now" },
	};
	const char *url = config_string("data.download_url");
	char message[512];
	char error[512];
	unsigned long long written = 0;
	int answer = 0;
	SDL_MessageBoxData question = { SDL_MESSAGEBOX_INFORMATION, NULL, "Fractum Halo", message, 2, buttons, NULL };

	if (!data_is_campaign_map(name) || strncmp(url, "https://", 8) || url[strlen(url) - 1] != '/' ||
		config_boolean("debug.hidden_window") || config_real("debug.exit_after") > 0.0)
	{
		return FALSE;
	}
	snprintf(message, sizeof(message),
		"The campaign's maps aren't downloaded (Multiplayer only was chosen at the first start).\n\n"
		"Download them now (about 1.6 GB)? The game waits until they are here.");
	if (!SDL_ShowMessageBox(&question, &answer) || answer != 1)
		return FALSE;
	platform_log("downloading the campaign's maps from %s to %s", url, platform_data_root());
	if (data_extract(_data_xbox_disc, NULL, url, platform_data_root(), DATA_MAPS_CAMPAIGN, TRUE, &written, error,
		sizeof(error)))
	{
		platform_log("downloaded the campaign's maps");
		return TRUE;
	}
	platform_log("download failed: %s", error);
	SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Fractum Halo", error, NULL);
	return FALSE;
}

/* what the damaged disc error says instead for a level that is not here: a
campaign map's way to get the campaign's maps (0 for any other) */
int platform_missing_map_message(const char *name, char *text, int size)
{
	if (!data_is_campaign_map(name))
		return 0;
	snprintf(text, (size_t)size, "The campaign's maps aren't downloaded. Choose the campaign again to download them "
		"(about 1.6 GB).");
	return 1;
}

/* whether data.download_url is a folder this downloads from */
static BOOL data_download_url_usable(const char *url)
{
	return !strncmp(url, "https://", 8) && url[strlen(url) - 1] == '/';
}

/* ---------- the shared files, in the background

Every start (data_shared_files_start, once the maps are found) downloads the
shared files maps need that aren't here yet, as the site lists them
(DATA_MAPS_SHARED_FILES): Halo Custom Edition's bitmaps.map, sounds.map and
loc.map (maps_ce), Halo MCC's shared sets (maps_mcc/_shared) and Halo PC's
bitmaps.map and sounds.map (maps_pc). Nothing is asked and nothing is shown;
the log says what was downloaded. A player's own copy is never replaced, and
a list without them (an older site's) downloads nothing. Never a map: maps
come with the first start's download, or by map sharing when a game needs
one. data.shared_files = false turns it off. */
static struct data_extraction shared_files;
static BOOL shared_files_started;

static void *data_shared_files_thread(void *context)
{
	struct data_extraction *download = context;
	BOOL succeeded = data_download(download);

	if (succeeded)
		platform_log("shared files: every one the site lists is here");
	else
		platform_log("shared files: %s", download->error);
	pthread_mutex_lock(&download->lock);
	download->succeeded = succeeded;
	download->finished = TRUE;
	pthread_mutex_unlock(&download->lock);
	return NULL;
}

static void data_shared_files_start(void)
{
	const char *url = config_string("data.download_url");
	pthread_t thread;

	if (shared_files_started || !config_boolean("data.shared_files") || !data_download_url_usable(url) ||
		config_boolean("debug.hidden_window") || config_real("debug.exit_after") > 0.0)
	{
		return;
	}
	shared_files_started = TRUE;
	memset(&shared_files, 0, sizeof(shared_files));
	pthread_mutex_init(&shared_files.lock, NULL);
	shared_files.running = TRUE;
	shared_files.wanted = DATA_MAPS_SHARED_FILES;
	snprintf(shared_files.url, sizeof(shared_files.url), "%s", url);
	snprintf(shared_files.destination, sizeof(shared_files.destination), "%s", platform_data_root());
	if (pthread_create(&thread, NULL, data_shared_files_thread, &shared_files) != 0)
	{
		shared_files.running = FALSE;
		platform_log("shared files: could not start their download");
		return;
	}
	/* (the Windows port's threads cannot be joined) */
	pthread_detach(thread);
}

/* whether the shared files' background download is under way */
static BOOL data_shared_files_busy(void)
{
	BOOL busy;

	if (!shared_files_started)
		return FALSE;
	pthread_mutex_lock(&shared_files.lock);
	busy = shared_files.running && !shared_files.finished;
	pthread_mutex_unlock(&shared_files.lock);
	return busy;
}

/* MCC's shared files an MCC map needs (mcc_cache.c): offered for download
with the site's maps (mcc_shared/<set>/ beside its maps folder), once a run;
TRUE once they are here. While the shared files' background download runs
(data_shared_files_start), which takes them too, nothing is asked */
BOOL platform_offer_mcc_shared(void)
{
	static const SDL_MessageBoxButtonData buttons[] =
	{
		{ SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, "Download" },
		{ SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "Not now" },
	};
	static BOOL asked;
	const char *url = config_string("data.download_url");
	char message[600];
	char error[512];
	unsigned long long written = 0;
	int answer = 0;
	SDL_MessageBoxData question = { SDL_MESSAGEBOX_INFORMATION, NULL, "Fractum Halo", message, 2, buttons, NULL };

	if (data_shared_files_busy())
	{
		platform_log("MCC's shared files are still downloading in the background");
		return FALSE;
	}
	if (asked || !data_download_url_usable(url) || config_boolean("debug.hidden_window") ||
		config_real("debug.exit_after") > 0.0)
	{
		return FALSE;
	}
	asked = TRUE;
	snprintf(message, sizeof(message),
		"This MCC map uses textures or sounds from Halo MCC's shared files (its bitmaps.map and sounds.map), "
		"which aren't on this computer.\n\n"
		"Download them now (about 350 MB)? The game waits until they are here.");
	if (!SDL_ShowMessageBox(&question, &answer) || answer != 1)
		return FALSE;
	platform_log("downloading MCC's shared files from %s to %s", url, platform_data_root());
	if (data_extract(_data_xbox_disc, NULL, url, platform_data_root(), DATA_MAPS_MCC_SHARED, TRUE, &written, error,
		sizeof(error)))
	{
		platform_log("downloaded MCC's shared files (%llu MB)", written >> 20);
		return TRUE;
	}
	platform_log("download failed: %s", error);
	SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Fractum Halo", error, NULL);
	return FALSE;
}

int platform_mcc_shared_message(char *text, int size)
{
	if (!data_download_url_usable(config_string("data.download_url")))
		return 0;
	if (data_shared_files_busy())
		snprintf(text, (size_t)size, "MCC's shared files are downloading. Choose the map again in a minute.");
	else
		snprintf(text, (size_t)size, "Choose the map again to download MCC's shared files (about 350 MB).");
	return 1;
}
#else
BOOL platform_offer_missing_map(const char *name)
{
	(void)name;
	return FALSE;
}

int platform_missing_map_message(const char *name, char *text, int size)
{
#if defined(HALO_ANDROID) && !defined(HALO_BROWSER)
	/* (the app downloads them: TouchControls' Options, LauncherActivity's
	shortcut) */
	static const char *const levels[] = { "a10", "a30", "a50", "b30", "b40", "c10", "c20", "c40", "d20", "d40" };
	size_t index;

	for (index = 0; index < sizeof(levels) / sizeof(levels[0]); index++)
	{
		/* (case aside, by hand: the Android guest has only the SDL functions
		guest_sdl.c bridges, and no SDL_strcasecmp) */
		const char *a = name, *b = levels[index];

		while (*a && *b && (*a >= 'A' && *a <= 'Z' ? *a - 'A' + 'a' : *a) == *b)
		{
			a++;
			b++;
		}
		if (!*a && !*b)
		{
			snprintf(text, (size_t)size, "The campaign's maps aren't on this device. In the touch controls' Options, "
				"or holding the app's icon, choose Download campaign maps (about 1.6 GB).");
			return 1;
		}
	}
#else
	(void)text;
	(void)size;
	(void)name;
#endif
	return 0;
}

/* (MCC's shared files: the Android app downloads them, the touch controls'
Options; the browser has none to offer) */
BOOL platform_offer_mcc_shared(void)
{
	return FALSE;
}

int platform_mcc_shared_message(char *text, int size)
{
#if defined(HALO_ANDROID) && !defined(HALO_BROWSER)
	snprintf(text, (size_t)size, "In the touch controls' Options, choose Download MCC shared files (about 350 MB).");
	return 1;
#else
	(void)text;
	(void)size;
	return 0;
#endif
}
#endif

int halo_interpolation_enabled(void)
{
	static int enabled;
	static unsigned long read_at = (unsigned long)-1;

	if (read_at != config_changes())
	{
		read_at = config_changes();
		/* (FRAME RATE's: 30 the game's own frames, any other smooth; an
		older file's display.interpolation while it isn't set) */
		enabled = config_interpolation();
	}
	return enabled;
}

#ifndef HALO_ANDROID
/* the display mode (port_config.c's config_display_mode: display.mode, or
an older file's display.fullscreen) */
enum
{
	_display_mode_windowed = 0,
	_display_mode_borderless,
	_display_mode_fullscreen
};

static int platform_display_mode(void)
{
	const char *mode = config_display_mode();

	if (!strcmp(mode, "fullscreen"))
		return _display_mode_fullscreen;
	return !strcmp(mode, "borderless") ? _display_mode_borderless : _display_mode_windowed;
}

/* whether the window opens fullscreen (either kind), never when it is
hidden */
static BOOL platform_fullscreen_setting(void)
{
	return !config_boolean("debug.hidden_window") && platform_display_mode() != _display_mode_windowed;
}

/* a size as a setting has it, "<width>x<height>": whether it is one, and
the Xbox's 640x480 or more */
static BOOL platform_size_parse(const char *text, long *width, long *height)
{
	char *end;

	*width = strtol(text, &end, 10);
	*height = *end == 'x' || *end == 'X' ? strtol(end + 1, &end, 10) : 0;
	return !*end && *width >= 640 && *height >= 480;
}

/* display.resolution in pixels, or 0x0 for the display's own ("native"),
as for one the game cannot draw at */
static void platform_resolution_setting(long *width, long *height)
{
	if (!platform_size_parse(config_string("display.resolution"), width, height))
		*width = *height = 0;
}

/* the window's size (port_config.c's config_window_size: display.window_size,
or an older file's display.window_scale) */
static void platform_window_size_setting(long *width, long *height)
{
	char size[48];

	config_window_size(size, sizeof(size));
	if (!platform_size_parse(size, width, height))
	{
		*width = 1280;
		*height = 960;
	}
}

/* a display's own size in pixels (its desktop mode) */
static BOOL platform_display_size(SDL_DisplayID display, long *width, long *height)
{
	const SDL_DisplayMode *mode = display ? SDL_GetDesktopDisplayMode(display) : NULL;

	if (!mode)
		return FALSE;
	*width = (long)(mode->w * mode->pixel_density + 0.5f);
	*height = (long)(mode->h * mode->pixel_density + 0.5f);
	return TRUE;
}

/* whether fullscreen can set the display's refresh rate: on Windows, and
on an X server's own display; not on Wayland or XWayland (whose modes are
emulated, the display's own kept), nor under gamescope, nor on the Mac,
iOS or Android, whose displays stay at their own rate */
int platform_refresh_rates_settable(void)
{
#if defined(HALO_ANDROID) || defined(__APPLE__)
	return FALSE;
#else
	const char *driver = SDL_GetCurrentVideoDriver();
	const char *wayland = getenv("WAYLAND_DISPLAY");
	const char *gamescope = getenv("GAMESCOPE_WAYLAND_DISPLAY");

	if (!driver)
		return FALSE;
	if (!strcmp(driver, "windows"))
		return TRUE;
	return !strcmp(driver, "x11") && !(wayland && wayland[0]) && !(gamescope && gamescope[0]);
#endif
}

/* display.refresh_rate where fullscreen can set it, else 0: the display's
own. Based on work by erin.cena in OpenH1. */
static float platform_refresh_rate_setting(void)
{
	double rate = config_real("display.refresh_rate");

	return rate > 0.0 && rate < 1000.0 && platform_refresh_rates_settable() ? (float)rate : 0.0f;
}

#if defined(__APPLE__) && !defined(HALO_IOS)
/* port/macos/src/macos_video.c */
int macos_window_in_full_screen_space(void *window);
void macos_window_toggle_full_screen_space(void *window);
#endif

/* macOS: the window back out of a full-screen Space that macOS put it in
while SDL had it in exclusive fullscreen (display.mode = "fullscreen"),
before SDL changes its fullscreen. macOS's own full screen (the window's
toggleFullScreen:, which its full-screen shortcut and menu item call) moves
even the exclusive window to a Space, and SDL still takes it for exclusive:
its next change of kind or of fullscreen restyled the window as if it were
not in a Space, and AppKit threw ("NSWindowStyleMaskFullScreen cleared on a
window outside of a full screen transition"), which ended the game
(#1110). Taken out of the Space first, and the move waited for, the window
is an ordinary one again to SDL. Whether the window left a Space (the
change then has to make it fullscreen again, platform_display_apply), and
FALSE when it is still in one after 3 s: SDL's change is left for the next
apply rather than made into a throw. */
static BOOL platform_window_left_space;

static BOOL platform_window_space_settle(void)
{
#if defined(__APPLE__) && !defined(HALO_IOS)
	static BOOL logged_stuck;
	void *window;
	Uint64 deadline;

	if (!platform_window)
		return TRUE;
	window = SDL_GetPointerProperty(SDL_GetWindowProperties(platform_window), SDL_PROP_WINDOW_COCOA_WINDOW_POINTER,
		NULL);
	if (!macos_window_in_full_screen_space(window) || !SDL_GetWindowFullscreenMode(platform_window))
		return TRUE;
	platform_log("display: the window is in a full-screen Space while exclusive fullscreen; leaving the Space first");
	macos_window_toggle_full_screen_space(window);
	/* (SDL hears of the move when it ends, and only then takes the window for
	windowed) */
	deadline = SDL_GetTicks() + 3000;
	while ((macos_window_in_full_screen_space(window) || (SDL_GetWindowFlags(platform_window) & SDL_WINDOW_FULLSCREEN)) &&
		SDL_GetTicks() < deadline)
	{
		SDL_PumpEvents();
		SDL_Delay(10);
	}
	if (macos_window_in_full_screen_space(window) || (SDL_GetWindowFlags(platform_window) & SDL_WINDOW_FULLSCREEN))
	{
		if (!logged_stuck)
			platform_log("display: the window did not leave its full-screen Space; the change waits for the next apply");
		logged_stuck = TRUE;
		return FALSE;
	}
	platform_window_left_space = TRUE;
#endif
	return TRUE;
}

/* the window's fullscreen kind (display.mode): borderless, a window over
the whole desktop (SDL's fullscreen without a mode), or fullscreen, the
display taken at display.resolution's mode (the one nearest it), else at its
desktop one, at display.refresh_rate's rate (the nearest the display has at
that size), else at the desktop's. F11 switches to the kind set. */
static void platform_fullscreen_kind_apply(void)
{
	static int applied = -1;
	static long applied_width, applied_height;
	static float applied_rate;
	int exclusive = platform_display_mode() == _display_mode_fullscreen ? 1 : 0;
	long width = 0, height = 0;
	float rate = 0.0f;
	SDL_DisplayID display;
	SDL_DisplayMode closest;
	const SDL_DisplayMode *mode = NULL;
	const SDL_DisplayMode *desktop;

	if (!platform_window)
		return;
	if (exclusive)
	{
		platform_resolution_setting(&width, &height);
		rate = platform_refresh_rate_setting();
	}
	if (exclusive == applied && width == applied_width && height == applied_height && rate == applied_rate)
		return;
	applied = exclusive;
	applied_width = width;
	applied_height = height;
	applied_rate = rate;
	display = SDL_GetDisplayForWindow(platform_window);
	if (exclusive && display)
	{
		desktop = SDL_GetDesktopDisplayMode(display);
		if (width && SDL_GetClosestFullscreenDisplayMode(display, (int)width, (int)height, rate, false, &closest))
			mode = &closest;
		else if (!width && rate > 0.0f && desktop &&
			SDL_GetClosestFullscreenDisplayMode(display, desktop->w, desktop->h, rate, false, &closest))
			mode = &closest;
		else
			mode = desktop;
		if (mode && rate > 0.0f)
		{
			platform_log("display: fullscreen at %dx%d, %.2f Hz (display.refresh_rate %.2f)", mode->w, mode->h,
				(double)mode->refresh_rate, (double)rate);
		}
	}
	if (!platform_window_space_settle())
	{
		/* (tried again at the next apply) */
		applied = -1;
		return;
	}
	SDL_SetWindowFullscreenMode(platform_window, mode);
}

/* whether the game last asked for the window to be fullscreen */
static BOOL platform_fullscreen_requested = FALSE;

/* (FALSE when macOS kept the window in a full-screen Space: nothing
changed, platform_window_space_settle) */
static BOOL platform_window_set_fullscreen(BOOL fullscreen)
{
	platform_fullscreen_requested = fullscreen;
	if (!platform_window_space_settle())
		return FALSE;
	SDL_SetWindowFullscreen(platform_window, fullscreen ? true : false);
	return TRUE;
}

/* whether the window is fullscreen. SDL sets its flag when the window
manager confirms the request, and some never do: gamescope (the Steam
Deck's Game Mode) makes the window the size of the display but leaves the
flag unset, so the game drew 640x480 and gamescope stretched it. A window
that was asked to be fullscreen and covers its display counts too. */
static BOOL platform_window_fullscreen(void)
{
	SDL_DisplayID display;
	const SDL_DisplayMode *mode;
	int width, height;

	if (SDL_GetWindowFlags(platform_window) & SDL_WINDOW_FULLSCREEN)
		return TRUE;
	if (!platform_fullscreen_requested)
		return FALSE;
	display = SDL_GetDisplayForWindow(platform_window);
	mode = display ? SDL_GetDesktopDisplayMode(display) : NULL;
	if (!mode || !SDL_GetWindowSizeInPixels(platform_window, &width, &height))
		return FALSE;
	return width >= (int)(mode->w * mode->pixel_density + 0.5f) &&
		height >= (int)(mode->h * mode->pixel_density + 0.5f);
}

/* the size in pixels the game draws its picture at (d3d8_gl.c): the
window's, the display's while fullscreen, or display.resolution's while
fullscreen (either kind) where the display has room for it; before the
window opens, what it will be (d3d8_gl.c draws a part of it for
display.resolution_scaling's percentages). FALSE where it is "original": the
Xbox's 640x480, scaled to the window. */
BOOL platform_screen_mode(long *width, long *height)
{
	/* (the size last given, for a window that has none: minimized) */
	static long last_width, last_height;
	long resolution_width, resolution_height;
	BOOL fullscreen;

	if (!strcmp(config_string("display.resolution_scaling"), "original"))
		return FALSE;
	if (platform_window)
	{
		int pixel_width = 0, pixel_height = 0;

		SDL_GetWindowSizeInPixels(platform_window, &pixel_width, &pixel_height);
		if (pixel_width <= 0 || pixel_height <= 0)
		{
			*width = last_width;
			*height = last_height;
			return last_width > 0;
		}
		*width = pixel_width;
		*height = pixel_height;
		fullscreen = platform_window_fullscreen();
	}
	else
	{
		if (!platform_sdl_initialize())
			return FALSE;
		fullscreen = platform_fullscreen_setting();
		platform_window_size_setting(width, height);
		if (fullscreen && !platform_display_size(SDL_GetPrimaryDisplay(), width, height))
			return FALSE;
	}
	/* (fullscreen's display is at the resolution already, where it has that
	mode: platform_fullscreen_kind_apply; borderless's is scaled to) */
	platform_resolution_setting(&resolution_width, &resolution_height);
	if (fullscreen && resolution_width && resolution_width <= *width && resolution_height <= *height)
	{
		*width = resolution_width;
		*height = resolution_height;
	}
	last_width = *width;
	last_height = *height;
	return TRUE;
}

/* the size added to the list unless it has it already; the count */
static int platform_resolution_add(long *widths, long *heights, int count, int maximum, long width, long height)
{
	int index;

	for (index = 0; index < count; index++)
	{
		if (widths[index] == width && heights[index] == height)
			return count;
	}
	if (count < maximum)
	{
		widths[count] = width;
		heights[count] = height;
		count++;
	}
	return count;
}

int platform_display_native_size(long *width, long *height)
{
	SDL_DisplayID display;

	*width = *height = 0;
	if (!platform_sdl_initialize())
		return 0;
	display = platform_window ? SDL_GetDisplayForWindow(platform_window) : 0;
	if (!display)
		display = SDL_GetPrimaryDisplay();
	return platform_display_size(display, width, height) ? 1 : 0;
}

int platform_display_resolutions(long *widths, long *heights, int maximum)
{
	SDL_DisplayID display;
	SDL_DisplayMode **modes;
	long display_width, display_height, width, height;
	int mode_count = 0, count = 0, index;

	if (maximum < 1 || !platform_sdl_initialize())
		return 0;
	display = platform_window ? SDL_GetDisplayForWindow(platform_window) : 0;
	if (!display)
		display = SDL_GetPrimaryDisplay();
	if (!platform_display_size(display, &display_width, &display_height))
		return 0;
	modes = SDL_GetFullscreenDisplayModes(display, &mode_count);
	for (index = 0; modes && index < mode_count; index++)
	{
		width = (long)(modes[index]->w * modes[index]->pixel_density + 0.5f);
		height = (long)(modes[index]->h * modes[index]->pixel_density + 0.5f);
		if (width >= 640 && height >= 480 && width <= display_width && height <= display_height &&
			(width != display_width || height != display_height))
		{
			count = platform_resolution_add(widths, heights, count, maximum, width, height);
		}
	}
	SDL_free(modes);
	/* (the one set, though this display has no such mode, so that Video
	Setup shows it) */
	platform_resolution_setting(&width, &height);
	if (width && (width != display_width || height != display_height))
		count = platform_resolution_add(widths, heights, count, maximum, width, height);
	/* largest first */
	for (index = 1; index < count; index++)
	{
		int place;

		width = widths[index];
		height = heights[index];
		for (place = index; place > 0 && (widths[place - 1] < width ||
			(widths[place - 1] == width && heights[place - 1] < height)); place--)
		{
			widths[place] = widths[place - 1];
			heights[place] = heights[place - 1];
		}
		widths[place] = width;
		heights[place] = height;
	}
	return count;
}

/* Video Setup's window sizes, by shape (4:3, 16:10, 16:9, 21:9), each from
the smallest */
static const short platform_window_sizes_offered[][2] =
{
	{ 640, 480 }, { 800, 600 }, { 1024, 768 }, { 1280, 960 }, { 1600, 1200 }, { 1920, 1440 }, { 2560, 1920 },
	{ 1280, 800 }, { 1440, 900 }, { 1680, 1050 }, { 1920, 1200 }, { 2560, 1600 },
	{ 1280, 720 }, { 1600, 900 }, { 1920, 1080 }, { 2560, 1440 }, { 3840, 2160 },
	{ 2560, 1080 }, { 3440, 1440 }, { 3840, 1600 }, { 5120, 2160 },
};

/* the window sizes offered on a display of display_width by display_height
(its whole size, not the part a taskbar or dock leaves: that cut 2560x1440
and 3440x1440 from a 1440p display's, whose largest 16:9 was then 1920x1080,
#1871), then the display's own size where the table has not got it, then
set_width by set_height, the one set; the count */
static int platform_window_sizes_fitting(long display_width, long display_height, long set_width, long set_height,
	long *widths, long *heights, int maximum)
{
	long width, height;
	int count = 0, index;

	for (index = 0; index < (int)(sizeof(platform_window_sizes_offered) / sizeof(*platform_window_sizes_offered));
		index++)
	{
		width = platform_window_sizes_offered[index][0];
		height = platform_window_sizes_offered[index][1];
		/* (the Xbox's own whatever the desktop's size) */
		if (!index || (width <= display_width && height <= display_height))
			count = platform_resolution_add(widths, heights, count, maximum, width, height);
	}
	if (display_width >= 640 && display_height >= 480)
		count = platform_resolution_add(widths, heights, count, maximum, display_width, display_height);
	/* (the one set, though it is none of them or too big for this desktop,
	so that Video Setup shows it) */
	if (set_width >= 640 && set_height >= 480)
		count = platform_resolution_add(widths, heights, count, maximum, set_width, set_height);
	return count;
}

int platform_window_sizes(long *widths, long *heights, int maximum)
{
	SDL_DisplayID display;
	SDL_Rect bounds;
	long width, height;

	if (maximum < 1 || !platform_sdl_initialize())
		return 0;
	display = platform_window ? SDL_GetDisplayForWindow(platform_window) : 0;
	if (!display)
		display = SDL_GetPrimaryDisplay();
	/* (in the window's units, as display.window_size is: points where the
	display is scaled) */
	if (!display || !SDL_GetDisplayBounds(display, &bounds))
		bounds.w = bounds.h = 0;
	platform_window_size_setting(&width, &height);
	return platform_window_sizes_fitting(bounds.w, bounds.h, width, height, widths, heights, maximum);
}

#else
int platform_display_native_size(long *width, long *height)
{
	*width = *height = 0;
	return 0;
}

int platform_display_resolutions(long *widths, long *heights, int maximum)
{
	(void)widths;
	(void)heights;
	(void)maximum;
	return 0;
}

int platform_window_sizes(long *widths, long *heights, int maximum)
{
	(void)widths;
	(void)heights;
	(void)maximum;
	return 0;
}

#ifdef HALO_BROWSER
/* The browser draws as the desktop does (d3d8_gl.c's screen_mode_choose):
the canvas's shape and its pixels. The page sizes the canvas to the game's
box on the page, in as many pixels as the player's resolution setting asks
for (shell.html: platform_web_set_canvas_size). */
BOOL platform_screen_mode(long *width, long *height)
{
	int pixel_width = 0, pixel_height = 0;

	if (!platform_window)
		return FALSE;
	SDL_GetWindowSizeInPixels(platform_window, &pixel_width, &pixel_height);
	if (pixel_width <= 0 || pixel_height <= 0)
		return FALSE;
	*width = pixel_width;
	*height = pixel_height;
	return TRUE;
}

/* the canvas size the page asks for, taken up on the game's thread (which
owns the canvas) as each frame begins: platform_web_frame_begin */
static volatile int web_canvas_width, web_canvas_height;

EMSCRIPTEN_KEEPALIVE void platform_web_set_canvas_size(int width, int height)
{
	/* (480 lines at least, and no more than the GPU's targets need) */
	if (width < 320 || height < 240 || width > 7680 || height > 4320)
		return;
	__atomic_store_n(&web_canvas_width, width, __ATOMIC_RELAXED);
	__atomic_store_n(&web_canvas_height, height, __ATOMIC_RELEASE);
}

static void web_canvas_size_apply(void)
{
	int height = __atomic_load_n(&web_canvas_height, __ATOMIC_ACQUIRE);
	int width = __atomic_load_n(&web_canvas_width, __ATOMIC_RELAXED);
	int current_width = 0, current_height = 0;

	if (!platform_window || width <= 0 || height <= 0)
		return;
	SDL_GetWindowSizeInPixels(platform_window, &current_width, &current_height);
	/* (the screen's new shape and resolution follow between frames:
	halo_screen_commit) */
	if (current_width != width || current_height != height)
		SDL_SetWindowSize(platform_window, width, height);
}
#endif

#endif

/* ---------- audio devices (Settings > Audio: audio.output_device,
audio.input_device) */

#ifndef HALO_ANDROID
int platform_audio_devices(int recording, char (*names)[PLATFORM_AUDIO_DEVICE_NAME_SIZE], int maximum)
{
	SDL_AudioDeviceID *devices;
	int device_count = 0, count = 0, index;

	if (maximum < 1 || !platform_sdl_initialize())
		return 0;
	devices = recording ? SDL_GetAudioRecordingDevices(&device_count) : SDL_GetAudioPlaybackDevices(&device_count);
	for (index = 0; devices && index < device_count && count < maximum; index++)
	{
		const char *name = SDL_GetAudioDeviceName(devices[index]);

		/* (a name a setting can hold, and a menu show: no "|", which
		separates a spinner's values) */
		if (!name || !name[0] || strchr(name, '|') || strlen(name) >= PLATFORM_AUDIO_DEVICE_NAME_SIZE)
			continue;
		snprintf(names[count++], PLATFORM_AUDIO_DEVICE_NAME_SIZE, "%s", name);
	}
	SDL_free(devices);
	return count;
}

SDL_AudioDeviceID platform_audio_device(int recording, const char *name)
{
	SDL_AudioDeviceID *devices;
	SDL_AudioDeviceID found = recording ? SDL_AUDIO_DEVICE_DEFAULT_RECORDING : SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK;
	int device_count = 0, index;

	if (!name || !name[0] || !strcmp(name, "default"))
		return found;
	devices = recording ? SDL_GetAudioRecordingDevices(&device_count) : SDL_GetAudioPlaybackDevices(&device_count);
	for (index = 0; devices && index < device_count; index++)
	{
		const char *device_name = SDL_GetAudioDeviceName(devices[index]);

		if (device_name && !strcmp(device_name, name))
		{
			found = devices[index];
			break;
		}
	}
	SDL_free(devices);
	if (found == (recording ? SDL_AUDIO_DEVICE_DEFAULT_RECORDING : SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK))
		platform_log("audio: no %s device named \"%s\": the system's default", recording ? "input" : "output", name);
	return found;
}
#else
int platform_audio_devices(int recording, char (*names)[PLATFORM_AUDIO_DEVICE_NAME_SIZE], int maximum)
{
	(void)recording;
	(void)names;
	(void)maximum;
	return 0;
}

SDL_AudioDeviceID platform_audio_device(int recording, const char *name)
{
	(void)name;
	return recording ? SDL_AUDIO_DEVICE_DEFAULT_RECORDING : SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK;
}
#endif

#ifndef HALO_ANDROID
/* the window's size (platform_window_size_setting), as the window was made
or last resized: platform_display_apply */
static long platform_window_width = -1, platform_window_height = -1;
/* the last configured mode; F11 can change the window independently */
static int platform_window_mode = _display_mode_windowed;
#endif

#ifndef HALO_ANDROID
#ifndef HALO_GLES
/* ---------- the menus' cursor

The blue arrow the menus show for the mouse, in place of the system's. Halo
PC drew its cursor in the menus' 640 x 480, so it took the same part of the
screen at any resolution; this one is made again whenever the window's size
in pixels or display.menu_cursor changes (menu_cursor_fit, from
platform_pump_events). */

/* the arrow's tip in the picture, past its soft edge: the click point */
#define MENU_CURSOR_TIP 2

static SDL_Surface *menu_cursor_picture;
static SDL_Cursor *menu_cursor;
static int menu_cursor_height;

#ifdef HALO_WINDOWS
/* a cursor of the standard sizes (32 or 64 pixels square) the graphics card
draws itself; with AMD's legacy driver (Radeon HD 5000) one of another size
did not show at all in fullscreen or borderless, where Windows 10 shows the
game without the desktop's compositor. So the arrow, at most 64 pixels tall,
goes in the top left of such a square, transparent around it (the tip, the
hot spot, stays where it was). */
#define MENU_CURSOR_HARDWARE_SIZE 64

static SDL_Surface *menu_cursor_hardware_canvas(SDL_Surface *arrow)
{
	int side = arrow->w <= 32 && arrow->h <= 32 ? 32 : MENU_CURSOR_HARDWARE_SIZE;
	SDL_Surface *canvas;

	if (arrow->w > side || arrow->h > side)
		return arrow;
	canvas = SDL_CreateSurface(side, side, arrow->format);
	if (!canvas || !SDL_FillSurfaceRect(canvas, NULL, 0) || !SDL_SetSurfaceBlendMode(arrow, SDL_BLENDMODE_NONE) ||
		!SDL_BlitSurface(arrow, NULL, canvas, NULL))
	{
		SDL_DestroySurface(canvas);
		return arrow;
	}
	SDL_DestroySurface(arrow);
	return canvas;
}
#endif

/* the picture at a height, halved first while it is twice that or more (one
linear scaling to less than half the size skips pixels) */
static SDL_Surface *menu_cursor_scale(int height)
{
	int width = (menu_cursor_picture->w * height + menu_cursor_picture->h / 2) / menu_cursor_picture->h;
	SDL_Surface *surface = SDL_DuplicateSurface(menu_cursor_picture);

	while (surface && surface->h / 2 >= height)
	{
		SDL_Surface *half = SDL_ScaleSurface(surface, surface->w / 2, surface->h / 2, SDL_SCALEMODE_LINEAR);

		SDL_DestroySurface(surface);
		surface = half;
	}
	if (surface && surface->h != height)
	{
		SDL_Surface *sized = SDL_ScaleSurface(surface, width > 0 ? width : 1, height, SDL_SCALEMODE_LINEAR);

		SDL_DestroySurface(surface);
		surface = sized;
	}
	return surface;
}

/* display.menu_cursor: the arrow's height in the menus' 480 lines (large,
the default, Halo PC's: 72 pixels at 1080p), or 0 for the system's pointer;
read again when a setting changes */
static int menu_cursor_size(void)
{
	static const struct { const char *name; int lines; } sizes[] =
	{
		{ "off", 0 }, { "small", 18 }, { "medium", 24 }, { "large", 32 }, { "extra_large", 40 }
	};
	static unsigned long read_at = (unsigned long)-1;
	static int lines = 32;

	if (read_at != config_changes())
	{
		const char *name = config_string("display.menu_cursor");
		size_t index;

		read_at = config_changes();
		lines = 32;
		for (index = 0; index < sizeof(sizes) / sizeof(sizes[0]); index++)
			if (!strcmp(name, sizes[index].name))
				lines = sizes[index].lines;
	}
	return lines;
}

/* the cursor made for the window's size and display.menu_cursor, when one
has changed: its height the part of the window the menus' 480 lines take
(their 4:3 fits a window of another shape), in pixels; where the desktop
counts in points (macOS, Wayland at a scale) the cursor is that size in
points, with the pixels' image as its alternate. Off, the system's pointer
again. */
static void menu_cursor_fit(void)
{
	int width = 0, height = 0, lines, cursor_height, size = menu_cursor_size(), arrow_width, arrow_height;
	float density;
	SDL_Surface *pixels, *points;
	SDL_Cursor *cursor = NULL;

	if (!menu_cursor_picture || !SDL_GetWindowSizeInPixels(platform_window, &width, &height) ||
		width <= 0 || height <= 0)
		return;
	if (!size)
	{
		if (menu_cursor)
		{
			SDL_SetCursor(SDL_GetDefaultCursor());
			SDL_DestroyCursor(menu_cursor);
			menu_cursor = NULL;
		}
		menu_cursor_height = 0;
		return;
	}
	lines = height < width * 3 / 4 ? height : width * 3 / 4;
	cursor_height = lines * size / 480;
	if (cursor_height < 16)
		cursor_height = 16;
#ifdef HALO_WINDOWS
	if (cursor_height > MENU_CURSOR_HARDWARE_SIZE)
		cursor_height = MENU_CURSOR_HARDWARE_SIZE;
#endif
	if (cursor_height == menu_cursor_height)
		return;
	menu_cursor_height = cursor_height;
	density = SDL_GetWindowPixelDensity(platform_window);
	pixels = menu_cursor_scale(cursor_height);
	points = density > 1.0f ? menu_cursor_scale((int)(cursor_height / density + 0.5f)) : pixels;
	/* (the tip by the arrow's own size, before any canvas around it) */
	arrow_width = points ? points->w : 0;
	arrow_height = points ? points->h : 0;
#ifdef HALO_WINDOWS
	/* (a desktop scaled past 100% has the points' image and the pixels' as
	its alternate: left as they are) */
	if (pixels && points == pixels)
		points = pixels = menu_cursor_hardware_canvas(pixels);
#endif
	if (pixels && points && (points == pixels || SDL_AddSurfaceAlternateImage(points, pixels)))
		cursor = SDL_CreateColorCursor(points,
			(MENU_CURSOR_TIP * arrow_width + menu_cursor_picture->w / 2) / menu_cursor_picture->w,
			(MENU_CURSOR_TIP * arrow_height + menu_cursor_picture->h / 2) / menu_cursor_picture->h);
	if (cursor && SDL_SetCursor(cursor))
	{
		SDL_DestroyCursor(menu_cursor);
		menu_cursor = cursor;
	}
	else
	{
		platform_log("cannot set the menus' cursor: %s", SDL_GetError());
		if (cursor)
			SDL_DestroyCursor(cursor);
	}
	if (points != pixels)
		SDL_DestroySurface(points);
	SDL_DestroySurface(pixels);
}

/* A controller's buttons or sticks, used while a menu is up, hide the
cursor, and the mouse moved or clicked shows it again, so a player on a
controller has no arrow left over the menus; a menu opened while the
controller was used last opens without it
(platform_ui_pointer_set_active). */
static BOOL menu_cursor_controller;

static void menu_cursor_controller_used(BOOL in_menus)
{
	menu_cursor_controller = TRUE;
	if (in_menus && SDL_CursorVisible())
		SDL_HideCursor();
}

static void menu_cursor_mouse_used(BOOL in_menus)
{
	menu_cursor_controller = FALSE;
	if (in_menus && !SDL_CursorVisible())
		SDL_ShowCursor();
}
#endif
#endif

#ifndef HALO_ANDROID
/* the OpenGL version the renderer needs (platform_video_initialize): 4.5
draws as it was written, and 3.3 to 4.4 without what came after 3.3, as
macOS's 4.1 does (xgpu.h) */
#ifdef __APPLE__
#define PLATFORM_GL_NEEDED "4.1"
#else
#define PLATFORM_GL_NEEDED "3.3"
#endif

/* this computer's graphics can't run the renderer (no OpenGL context of the
version it needs, or one without the functions it calls): say so plainly
and quit, rather than go on without a display and crash at the first thing
drawn (crash reports from 0.8.0h; game issue #78). The version the driver
does have is asked from a context of no particular version. */
static void platform_gl_missing(const char *reason)
{
	char have[160] = "";
	char message[768];

	if (platform_gl_context)
	{
		SDL_GL_DestroyContext(platform_gl_context);
		platform_gl_context = NULL;
	}
	SDL_GL_ResetAttributes();
	{
		SDL_GLContext probe = SDL_GL_CreateContext(platform_window);

		if (probe)
		{
			/* (gl.h's type, with OpenGL's calling convention) */
			__typeof__(halo_glGetString) get_string;

			SDL_GL_MakeCurrent(platform_window, probe);
			get_string = (__typeof__(halo_glGetString))SDL_GL_GetProcAddress("glGetString");
			if (get_string)
			{
				const char *version = (const char *)get_string(GL_VERSION);
				const char *renderer = (const char *)get_string(GL_RENDERER);

				if (version)
					snprintf(have, sizeof(have), "%s%s%s%s", version, renderer ? " (" : "",
						renderer ? renderer : "", renderer ? ")" : "");
			}
			SDL_GL_MakeCurrent(platform_window, NULL);
			SDL_GL_DestroyContext(probe);
		}
	}
	platform_log("graphics: %s; OpenGL %s is needed%s%s: quitting", reason, PLATFORM_GL_NEEDED,
		have[0] ? ", the driver has OpenGL " : "", have);
	snprintf(message, sizeof(message),
		"Fractum Halo can't run on this computer's graphics.\n\n"
		"It needs OpenGL %s%s%s.\n\n"
		"Updating the graphics driver can fix this. Some older graphics chips never get OpenGL %s, "
		"and Fractum Halo can't run on those yet.",
		PLATFORM_GL_NEEDED,
		have[0] ? ", and the graphics driver here has OpenGL " : ", and the graphics driver here doesn't have it",
		have, PLATFORM_GL_NEEDED);
	if (!config_boolean("debug.hidden_window") && config_real("debug.exit_after") <= 0.0)
		SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Fractum Halo", message, platform_window);
	exit(EXIT_FAILURE);
}
#endif

/* the swap interval set, each change only (on the desktop
platform_video_swap's: vsync while focused, none unfocused, its frames
paced at the refresh instead). On the Mac it is the context's own, SDL's
staying off (platform_video_initialize); this fork's browser build has none,
the page presenting as each main-loop callback returns */
#if defined(__APPLE__) && !defined(HALO_IOS)
/* port/macos/src/macos_video.c */
void macos_set_swap_interval(int interval);
#endif
static int platform_swap_interval_applied = -1;

static void platform_swap_interval(int interval)
{
	if (platform_swap_interval_applied == interval)
		return;
#ifdef HALO_BGFX
	/* (none of OpenGL's with bgfx, whose device presents: d3d8_bgfx.inl) */
	if (xgpu_bgfx)
		return;
#endif
#if defined(__APPLE__) && !defined(HALO_IOS)
	macos_set_swap_interval(interval);
#elif !defined(HALO_BROWSER)
	SDL_GL_SetSwapInterval(interval);
#endif
	platform_swap_interval_applied = interval;
}

#ifdef HALO_BGFX
/* bgfx could not start (d3d8_bgfx.inl): the game draws with OpenGL */
static BOOL platform_bgfx_refused;
#endif
#ifdef HALO_VULKAN
/* the Vulkan backend could not start (d3d8_vk.inl): the game draws with OpenGL ES */
static BOOL platform_vulkan_refused;
/* the backend's own flag (port/android/host/host_vk_api.h) */
extern int host_renderer_vulkan;

/* A Vulkan start that did not get going draws with OpenGL ES for that start,
and once the window is up the player is asked whether to stay on OpenGL ES
for good (as the desktop's bgfx fallback asks): display.renderer changes only
on a yes; a no leaves it, so the next start tries Vulkan again and asks again
if it fails. The same for a driver archive (display.vk_driver) whose last
start never got as far as drawing (d3d8_vk.inl's start note): that start runs
on the phone's own driver and asks whether to keep it. A run nobody can
answer (platform_run_is_quiet) logs it only. */
static BOOL platform_vulkan_offer_pending, platform_vulkan_driver_offer_pending;
static char platform_vulkan_driver_skipped[160];
/* the start note's path while a start with a driver archive is under way */
static char platform_vk_note_path[512];

/* A driver archive (display.vk_driver) is code the game runs, and one that
crashes would crash every start: a note is left while a start with one is
under way, and taken back once frames are drawn (platform_vk_driver_note_clear).
A start that finds the note runs on the phone's own driver and asks whether
to keep it (platform_offer_system_driver). Both of Android's Vulkan
renderers start this way (d3d8_vk.inl, d3d8_bgfx.inl): the driver to open */
const char *platform_vk_driver_begin(void)
{
	const char *driver = config_string("display.vk_driver");
	FILE *note;

	platform_vk_note_path[0] = 0;
	if (!driver || !driver[0])
		return "";
	snprintf(platform_vk_note_path, sizeof(platform_vk_note_path), "%s/vk_start.txt", platform_save_root());
	note = fopen(platform_vk_note_path, "r");
	if (note)
	{
		char last[160] = "";

		if (fgets(last, sizeof(last), note))
			last[strcspn(last, "\r\n")] = 0;
		fclose(note);
		platform_log("vulkan: the last start with the driver %s never got as far as drawing; the phone's own "
			"driver this time", last[0] ? last : driver);
		platform_offer_system_driver(last[0] ? last : driver);
		platform_vk_note_path[0] = 0;
		return "";
	}
	if ((note = fopen(platform_vk_note_path, "w")) != NULL)
	{
		fprintf(note, "%s\n", driver);
		fclose(note);
	}
	else
		platform_vk_note_path[0] = 0;
	return driver;
}

/* the start drew its frames, or did not start at all (not a crash, which the
note would blame the driver for): the note goes */
void platform_vk_driver_note_clear(void)
{
	if (platform_vk_note_path[0])
		remove(platform_vk_note_path);
	platform_vk_note_path[0] = 0;
}

void platform_offer_opengl_es(void)
{
	platform_vulkan_offer_pending = TRUE;
}

void platform_offer_system_driver(const char *driver)
{
	snprintf(platform_vulkan_driver_skipped, sizeof(platform_vulkan_driver_skipped), "%s", driver);
	platform_vulkan_driver_offer_pending = TRUE;
}

static void platform_vulkan_offer(void)
{
	static const SDL_MessageBoxButtonData renderer_buttons[] = {
		{ SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, "Switch to OpenGL" },
		{ SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "Not now" },
	};
	static const SDL_MessageBoxButtonData driver_buttons[] = {
		{ SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, "Use the phone's driver" },
		{ SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "Not now" },
	};
	SDL_MessageBoxData question = { SDL_MESSAGEBOX_INFORMATION, NULL, "Fractum Halo: renderer",
		"Vulkan didn't start. Fractum Halo is using OpenGL ES for now.\n\n"
		"Switch to OpenGL ES for good? You can change it later on the RENDERER row of the display settings.",
		2, renderer_buttons, NULL };
	char driver_text[400];
	BOOL renderer = platform_vulkan_offer_pending, driver = platform_vulkan_driver_offer_pending;
	int answer = 0;

	platform_vulkan_offer_pending = platform_vulkan_driver_offer_pending = FALSE;
	if (!renderer && !driver)
		return;
	if (driver)
	{
		snprintf(driver_text, sizeof(driver_text),
			"The Vulkan driver %s didn't start last time. Fractum Halo is using the phone's own driver for now.\n\n"
			"Use the phone's driver for good?",
			platform_vulkan_driver_skipped);
		question.message = driver_text;
		question.buttons = driver_buttons;
	}
	if (platform_run_is_quiet())
	{
		platform_log("vulkan: %s for this start only; the setting stays as it is (no one to ask)",
			driver ? "the phone's driver" : "OpenGL ES");
		return;
	}
	if (!SDL_ShowMessageBox(&question, &answer))
		answer = 0;
	if (answer == 1)
	{
		config_write(driver ? "display.vk_driver" : "display.renderer", driver ? "" : "gl");
		platform_log("vulkan: the player switched to %s for good", driver ? "the phone's driver (display.vk_driver = \"\")" :
			"OpenGL ES (display.renderer = \"gl\")");
	}
	else
		platform_log("vulkan: the player kept their setting; %s is tried again next start",
			driver ? "the driver" : "Vulkan");
}
#endif
#ifdef HALO_BGFX

/* the API bgfx draws with for display.renderer (d3d8_bgfx.inl, bg_initialize) */
static const char *platform_bgfx_name(void)
{
#if defined(__APPLE__)
	return "Metal";
#else
#if !defined(HALO_ANDROID) && !defined(__FreeBSD__)
	if (strcmp(config_string("display.renderer"), "bgfx-gl") == 0)
		return "OpenGL";
#endif
#ifdef _WIN32
	return strcmp(config_renderer_shown(), "d3d11") == 0 ? "Direct3D 11" :
		strcmp(config_renderer_shown(), "d3d12") == 0 ? "Direct3D 12" : "Vulkan";
#else
	return "Vulkan";
#endif
#endif
}

BOOL platform_bgfx_chosen(void)
{
	const char *renderer = config_string("display.renderer");
	static BOOL said;

#ifdef _WIN32
	if (strcmp(renderer, "d3d11") == 0 || strcmp(renderer, "d3d12") == 0)
		return TRUE;
#endif
#if !defined(__APPLE__) && !defined(HALO_ANDROID) && !defined(__FreeBSD__)
	/* (bgfx's own OpenGL renderer: Windows and Linux) */
	if (strcmp(renderer, "bgfx-gl") == 0)
		return TRUE;
#endif
	/* (a value this build doesn't have, such as "vulkan", which only
	Android reads: OpenGL draws, and the log says so once) */
#ifdef HALO_ANDROID
	if (strcmp(renderer, "vulkan") == 0)
		return FALSE;
#endif
	if (!said && strcmp(renderer, "bgfx") && strcmp(renderer, "gl"))
	{
		said = TRUE;
#if defined(_WIN32)
		platform_log("display.renderer \"%s\" isn't one this build has (\"gl\", \"bgfx\", \"d3d11\", \"d3d12\" or "
			"\"bgfx-gl\"): drawing with OpenGL", renderer);
#elif defined(__APPLE__) || defined(HALO_ANDROID) || defined(__FreeBSD__)
		platform_log("display.renderer \"%s\" isn't one this build has (\"gl\" or \"bgfx\"): drawing with OpenGL",
			renderer);
#else
		platform_log("display.renderer \"%s\" isn't one this build has (\"gl\", \"bgfx\" or \"bgfx-gl\"): "
			"drawing with OpenGL", renderer);
#endif
	}
	return strcmp(renderer, "bgfx") == 0;
}
#endif

#if !defined(HALO_ANDROID) && !defined(_WIN32) && !defined(__APPLE__)
/* port: under gamescope (the Steam Deck's Game Mode), with vsync off, a
display.max_fps of the display's refresh rate or a whole fraction of it is
shown in step with the display (OpenGL). Compiled into the Linux and
FreeBSD builds; it does nothing unless gamescope runs the game. */
#define SWAP_INTERVAL_IN_STEP
#endif

#if !defined(__APPLE__) || defined(HALO_IOS)
/* the swap interval the OpenGL window was given (-1: none yet); above 0
with vsync off, display.max_fps in step with the display, and the clock
paces nothing (frame_interval_ns). platform_interval_wanted is the last
one asked for, given or refused, so that a refused one is asked for again
only when what is wanted changes. */
static int platform_interval = -1;
static int platform_interval_wanted = -1;
#endif

/* the display's refresh rate, 0 where it is not known; read again after a
display event (platform_refresh_rate_forget) or once a second, since under
gamescope it is known only after the window is shown. Android's native
build's SDL knows it too (the 32-bit guest's doesn't); a phone's can change
as it plays (an LTPO display's mode, the battery saver), which the second's
reading follows */
#if !defined(HALO_ANDROID) || defined(HALO_64BIT)
#define PLATFORM_REFRESH_RATE_KNOWN 1
#endif

#ifdef PLATFORM_REFRESH_RATE_KNOWN
static float platform_refresh_rate_value;
static Uint64 platform_refresh_rate_read_at;
static BOOL platform_refresh_rate_known;

static void platform_refresh_rate_forget(void)
{
	platform_refresh_rate_known = FALSE;
}
#endif

static float platform_refresh_rate(void)
{
#ifdef PLATFORM_REFRESH_RATE_KNOWN
	Uint64 now = SDL_GetTicks();

	if (!platform_refresh_rate_known || now - platform_refresh_rate_read_at >= 1000)
	{
		SDL_DisplayID display = platform_window ? SDL_GetDisplayForWindow(platform_window) : 0;
		const SDL_DisplayMode *mode = display ? SDL_GetCurrentDisplayMode(display) : NULL;
		float rate = mode && mode->refresh_rate > 0.0f ? mode->refresh_rate : 0.0f;

#ifdef HALO_ANDROID
		/* (a phone's changes: said as they come, for a report of frames
		held wrong) */
		if (rate != platform_refresh_rate_value || !platform_refresh_rate_known)
			platform_log("display: refresh rate %.2f Hz", (double)rate);
#endif
		platform_refresh_rate_value = rate;
		platform_refresh_rate_read_at = now;
		platform_refresh_rate_known = TRUE;
	}
	return platform_refresh_rate_value;
#else
	return 0.0f;
#endif
}

/* with V-Sync on, the rate display.max_fps holds the frames to: a limit
under the display's refresh rate (60 at 120 Hz, #1675), 0 for the display's
own (AUTO, NONE, or a limit at or over the refresh rate). The Android
guest's SDL knows no refresh rate (nor does a phone that doesn't say): 60,
as AUTO takes it */
static float platform_vsync_held_rate(long maximum)
{
	float refresh = platform_refresh_rate();

#ifdef HALO_ANDROID
	if (refresh <= 0.0f)
		refresh = 60.0f;
#endif
	if (refresh <= 0.0f || maximum <= 0 || (float)maximum >= refresh - 1.0f)
		return 0.0f;
	return (float)maximum;
}

/* ---------- display.vrr (vrr.h)

With VRR on, the frames are shown with vsync and held to 3 a second under
the refresh rate (frame_interval_ns), so a G-SYNC or FreeSync display shows
each as it comes. "auto" asks the system every VRR_ASK_MS; the choice and
its reason are logged as they change. Off (the default): as before. Based
on work by goatbutt and the OpenH1 team. */
static BOOL platform_vrr(void)
{
#ifndef HALO_ANDROID
	static unsigned long read_at = (unsigned long)-1;
	static Uint64 asked_at;
	static int on = -1, mode = VRR_MODE_OFF;
	static char reason[160];
	char why[160];
	int now_on;
	Uint64 now = SDL_GetTicks();

	if (read_at != config_changes())
	{
		read_at = config_changes();
		mode = vrr_mode(config_string("display.vrr"));
	}
	else if (on >= 0 && (mode != VRR_MODE_AUTO || now - asked_at < VRR_ASK_MS))
		return on ? TRUE : FALSE;
	asked_at = now;
	now_on = vrr_decide(mode, mode == VRR_MODE_AUTO ? vrr_system() : VRR_SYSTEM_NONE, why, sizeof(why));
	if (now_on != on || strcmp(why, reason))
	{
		/* (the first word logged only when it is something other than off) */
		if (on >= 0 || now_on || mode != VRR_MODE_OFF)
		{
			float rate = vrr_frame_rate(platform_refresh_rate(), config_integer("display.max_fps"));

			if (now_on && rate > 0.0f)
				platform_log("display: VRR on (%s): vsync on, at most %.0f frames a second at %.2f Hz", why,
					(double)rate, (double)platform_refresh_rate());
			else if (now_on)
				platform_log("display: VRR on (%s): vsync on, the display's refresh rate not known yet", why);
			else
				platform_log("display: VRR off (%s)", why);
		}
		snprintf(reason, sizeof(reason), "%s", why);
	}
	on = now_on;
	return on ? TRUE : FALSE;
#else
	return FALSE;
#endif
}

/* whether the frames are shown with vsync: display.vsync, or VRR on (the
bgfx renderer's reset flags read it too: d3d8_bgfx.inl) */
int platform_vsync_on(void)
{
	return config_boolean("display.vsync") || platform_vrr();
}

/* (sdl_platform.h) */
int platform_present_mode(void)
{
	if (!platform_vsync_on())
		return PLATFORM_PRESENT_IMMEDIATE;
	/* (not with VRR, which shows each frame as it is ready anyway) */
	if (strcmp(config_string("tuning.present_mode"), "adaptive") || platform_vrr())
		return PLATFORM_PRESENT_VBLANK;
#if defined(__APPLE__) && !defined(HALO_IOS)
	{
		/* (neither OpenGL nor Metal on the Mac shows a late frame at once:
		each waits there, on either renderer, which the log says once) */
		static BOOL said;

		if (!said)
			platform_log("tuning: present=adaptive is not on macOS: each frame waits for the display");
		said = TRUE;
	}
	return PLATFORM_PRESENT_VBLANK;
#else
	return PLATFORM_PRESENT_ADAPTIVE;
#endif
}

/* (sdl_platform.h) */
float platform_display_refresh_rate(void)
{
	return platform_refresh_rate();
}

#if !defined(__APPLE__) || defined(HALO_IOS)
#ifdef SWAP_INTERVAL_IN_STEP
/* whether gamescope runs the game: GAMESCOPE_WAYLAND_DISPLAY, which it sets
for the programs it runs (the Steam Deck's Game Mode) */
static BOOL platform_under_gamescope(void)
{
	static int known = -1;

	if (known < 0)
	{
		const char *display = getenv("GAMESCOPE_WAYLAND_DISPLAY");

		known = display && display[0] ? 1 : 0;
	}
	return known ? TRUE : FALSE;
}
#endif

/* the refreshes each frame is shown for, 0 for none: display.vsync's 1.
Under gamescope with vsync off, a display.max_fps of the display's refresh
rate or a whole fraction of it (60 at 60 Hz, 30 or 45 at 90), within a
frame a second, so many: frames spaced by the clock at the display's own
rate drift against its refreshes, and now and then one is shown twice and
the next not at all (judder while the counter says 60: the Deck in Game
Mode with its Frame Rate Limit). An interval above 1 only with SDL's x11
driver (XWayland, gamescope's own): SDL's Wayland one takes any interval
above 1 as 1, so there a fraction keeps the clock's limit. Everywhere else
vsync off is as it was, the clock's limit, for the least latency. Based on
work by goatbutt and the OpenH1 team. */
/* tuning.present_mode = "adaptive" (config.toml's [tuning]): with V-Sync, a
frame that missed the display shown at once, with a tear, rather than a
whole refresh later (a swap interval of -1, the drivers' late swap tearing).
Not with VRR, which shows each frame as it is ready anyway: the decision is
platform_present_mode's, the same for every renderer. */
static int platform_present_adaptive(void)
{
	return platform_present_mode() == PLATFORM_PRESENT_ADAPTIVE;
}

static int platform_swap_interval_wanted(int vsync, long maximum)
{
#ifdef SWAP_INTERVAL_IN_STEP
	float refresh;
	int interval;
	int most;
	const char *driver;
	static int x11 = -1;
#endif

	if (vsync)
	{
		/* (a limit under the refresh rate that divides it, within a frame a
		second: each frame shown for that many refreshes, 60 at 120 Hz for
		2, as the Xbox's own presentation interval; elsewhere the clock
		holds it, frame_interval_ns. Not with SDL's Wayland driver, which
		takes any interval above 1 as 1, nor with adaptive's late frames) */
		float held = platform_vsync_held_rate(maximum);
		/* (port, this fork: the Android guest has no SDL video driver;
		its host's display is no Wayland one) */
#if !defined(HALO_ARM64_GUEST) || defined(HALO_BROWSER)
		const char *video = SDL_GetCurrentVideoDriver();
#else
		const char *video = NULL;
#endif

		/* (nor on Android: a phone's display can drop from 120 Hz to 60
		as it plays, and 2 refreshes a frame would then be 30 frames a
		second; the clock holds 60 at any rate) */
		if (held > 0.0f && !platform_present_adaptive() && !(video && !strcmp(video, "wayland")) &&
			!(video && !strcmp(video, "android")))
		{
			float refresh = platform_refresh_rate();
			int whole;

			for (whole = 2; whole <= 4; whole++)
			{
				float apart = refresh / (float)whole - held;

				if (apart >= -1.0f && apart <= 1.0f)
					return whole;
			}
		}
		return platform_present_adaptive() ? -1 : 1;
	}
#ifdef SWAP_INTERVAL_IN_STEP
#ifdef HALO_BGFX
	if (xgpu_bgfx)
		return 0;
#endif
	if (maximum <= 0 || !platform_under_gamescope())
		return 0;
	refresh = platform_refresh_rate();
	if (refresh <= 0.0f)
		return 0;
	/* (the driver is the same for the whole run) */
	if (x11 < 0)
	{
		driver = SDL_GetCurrentVideoDriver();
		x11 = driver && !strcmp(driver, "x11") ? 1 : 0;
	}
	most = x11 ? 4 : 1;
	for (interval = 1; interval <= most; interval++)
	{
		float apart = refresh / (float)interval - (float)maximum;

		if (apart >= -1.0f && apart <= 1.0f)
			return interval;
	}
#else
	(void)maximum;
#endif
	return 0;
}

/* platform_swap_interval_wanted's, given to the OpenGL window when it changes
(force: whatever the window had, as when the window is made or Settings
are applied); one the driver refuses leaves the clock pacing the frames,
and is not asked for again until what is wanted changes */
static void platform_swap_interval_apply(BOOL force, int vsync, long maximum)
{
	int wanted = platform_swap_interval_wanted(vsync, maximum);
	int interval = wanted;

	if (!platform_gl_context || (!force && wanted == platform_interval_wanted))
		return;
	platform_interval_wanted = wanted;
	if (interval < 0)
	{
		if (SDL_GL_SetSwapInterval(interval))
		{
			platform_log("tuning: present=adaptive, a late frame shown at once");
			platform_interval = interval;
			return;
		}
		platform_log("tuning: present=adaptive refused by the driver (%s): each frame waits for the display",
			SDL_GetError());
		interval = 1;
	}
	if (!SDL_GL_SetSwapInterval(interval))
	{
		platform_log("frame rate: a swap interval of %d refused (%s): the clock paces the frames", interval,
			SDL_GetError());
		/* (with V-Sync, each frame still waits for the display) */
		interval = vsync && interval > 1 && SDL_GL_SetSwapInterval(1) ? 1 : 0;
		if (!interval)
			SDL_GL_SetSwapInterval(0);
	}
	else if (interval > 1 && vsync)
	{
		platform_log("frame rate: display.max_fps %ld with V-Sync at the display's %.2f Hz, each frame for %d "
			"refreshes", maximum, (double)platform_refresh_rate(), interval);
	}
	else if (interval > 0 && !vsync)
	{
		platform_log("frame rate: display.max_fps %ld shown in step with the display's %.2f Hz under gamescope, "
			"each frame for %d refresh%s", maximum, (double)platform_refresh_rate(), interval,
			interval == 1 ? "" : "es");
	}
	platform_interval = interval;
}
#endif

/* display.hdr_output: the window's pixels are half floats (scRGB), -1 until
the window is first made; FALSE once the driver has none */
static int platform_float_window = -1;

#if !defined(HALO_ANDROID) && !defined(HALO_ANDROID32) && !defined(HALO_CONSOLE_GLES2)
/* the attributes of a window with (or without) floating-point pixels */
static void platform_float_window_attributes(BOOL floating)
{
	int size = floating ? 16 : 8;

	SDL_GL_SetAttribute(SDL_GL_FLOATBUFFERS, floating ? 1 : 0);
	SDL_GL_SetAttribute(SDL_GL_RED_SIZE, size);
	SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, size);
	SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, size);
	SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, size);
}

/* a window with floating-point pixels that cannot be made, or have a
context made for it: one without them (on Windows a window's pixel format
is set once, so a new window) */
static BOOL platform_float_window_refused(void)
{
	if (platform_float_window != TRUE)
		return FALSE;
	platform_log("HDR output: no floating-point window (%s); the window is SDR", SDL_GetError());
	platform_float_window = FALSE;
	platform_float_window_attributes(FALSE);
	if (platform_window)
		SDL_DestroyWindow(platform_window);
	platform_window = NULL;
	return TRUE;
}
#endif

BOOL platform_video_float_window(void)
{
	return platform_float_window == TRUE;
}

BOOL platform_video_hdr(float *sdr_white, float *headroom)
{
#if defined(HALO_ANDROID) && defined(HALO_ARM64_GUEST) && !defined(HALO_BROWSER)
	/* (port, this fork: OpenCE's Android app's guest has no SDL window
	properties, and the Android builds no HDR: an SDR display) */
	*sdr_white = 1.0f;
	*headroom = 1.0f;
	return FALSE;
#else
	SDL_PropertiesID properties = platform_window ? SDL_GetWindowProperties(platform_window) : 0;
	BOOL enabled = properties && SDL_GetBooleanProperty(properties, SDL_PROP_WINDOW_HDR_ENABLED_BOOLEAN, false);

	*sdr_white = properties ? SDL_GetFloatProperty(properties, SDL_PROP_WINDOW_SDR_WHITE_LEVEL_FLOAT, 1.0f) : 1.0f;
	*headroom = properties ? SDL_GetFloatProperty(properties, SDL_PROP_WINDOW_HDR_HEADROOM_FLOAT, 1.0f) : 1.0f;
	if (!(*sdr_white > 0.0f))
		*sdr_white = 1.0f;
	if (!(*headroom >= 1.0f))
		*headroom = 1.0f;
	return enabled;
#endif
}

#ifdef HALO_BGFX
/* the RENDERER row written, to any value: the record of the bgfx backends
that did not get going (d3d8_bgfx.inl, bgfx-failed.txt) goes, so each is
tried again (game issue #2206). Here, not in the bgfx renderer, which a
player on OpenGL never starts */
const char *platform_save_root(void);

static void platform_renderer_record_clear(void)
{
	char path[1024];

	if (snprintf(path, sizeof(path), "%s/bgfx-failed.txt", platform_save_root()) >= (int)sizeof(path))
		return;
	if (remove(path) == 0)
		platform_log("bgfx: display.renderer changed, so every bgfx backend left out is tried again");
}
#endif


BOOL platform_video_initialize(unsigned long width, unsigned long height)
{
	int version;
	char title[64];

#ifdef HALO_BGFX
	config_renderer_written = platform_renderer_record_clear;
#ifdef _WIN32
	{
		/* (d3d8_bgfx.inl's: the RENDERER row and bgfx's start ask it) */
		extern int bg_windows_nvidia(void);

		config_renderer_nvidia = bg_windows_nvidia;
	}
#endif
#endif
	if (platform_window)
		return TRUE;
	platform_video_tried = TRUE;
	if (!platform_sdl_initialize())
		return FALSE;
#ifdef HALO_BGFX
	/* the bgfx renderer draws instead (d3d8_bgfx.inl): a window without an
	OpenGL context, whose Metal layer (macOS) or Vulkan surface bgfx draws
	into; unless it could not start before (platform_video_reopen_for_gl) */
	xgpu_bgfx = !platform_bgfx_refused && platform_bgfx_chosen();
#endif
#if defined(HALO_ANDROID) && defined(HALO_BGFX)
	{
		/* (the phone's first choice, in the log once: the 64-bit app starts
		on bgfx by default, and the lines after say whether it got going) */
		static BOOL said;

		if (!said)
			platform_log("renderer: display.renderer = \"%s\"%s", config_string("display.renderer"),
#ifdef HALO_BGFX_DEFAULT
				" (\"bgfx\" by default, OpenGL ES if it cannot start)"
#else
				""
#endif
				);
		said = TRUE;
	}
#endif
#ifdef HALO_VULKAN
	/* the Vulkan backend draws instead (d3d8_vk.inl): a window without an
	OpenGL ES context (Android lets one API own a window), which it makes its
	surface on; unless it could not start before (platform_video_reopen_for_gl) */
	xgpu_vulkan = !platform_vulkan_refused && !strcmp(config_string("display.renderer"), "vulkan");
	host_renderer_vulkan = xgpu_vulkan;
#endif

#if !defined(HALO_ANDROID) && !defined(HALO_ANDROID32) && !defined(HALO_CONSOLE_GLES2)
	/* display.hdr_output's floating-point window (scRGB), for an OpenGL
	window on an HDR display; bgfx has its own HDR10 swap chain */
#if defined(HALO_WEB) || defined(HALO_BROWSER)
	/* (a browser's canvas has 8 bits a channel) */
	platform_float_window = FALSE;
#endif
	if (platform_float_window < 0)
	{
		platform_float_window = config_boolean("display.hdr") && config_boolean("display.hdr_output")
#ifdef HALO_BGFX
			&& !xgpu_bgfx
#endif
			;
	}
	if (platform_float_window)
		platform_float_window_attributes(TRUE);
#endif

#ifdef HALO_BROWSER
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
	/* Halo uses destination alpha as scratch data.  The display is opaque, so
	do not let that alpha mask the ImageBitmap presented by the browser. */
	SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 0);
#elif defined(HALO_GLES) || defined(HALO_ANDROID32)
	/* (Android's, and OpenCE's web build's, HALO_WEB; HALO_ANDROID32:
	ChupathingyCE's 32-bit Android build whose driver is ES 3.2, built as the
	other consoles' ports are, not as the guest build's HALO_ANDROID code
	paths) */
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 2);
#elif defined(HALO_CONSOLE_GLES2)
	/* ES 2, which the port fills out to the ES 3 the renderer uses
	(console_gles2_layer) */
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
#elif defined(__APPLE__)
	/* macOS stops at OpenGL 4.1, whose core contexts must be forward
	compatible; the renderer does without what it uses from later versions
	(d3d8_gl.c) */
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);
#else
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 5);
#endif
	SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
	SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
	SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 0);
#if defined(HALO_WEB) || !defined(HALO_ANDROID)
	/* an opaque canvas or window: the game keeps scratch values in
	destination alpha, which a page would otherwise blend the picture by
	(black, or the page's colours through it), and SDL asks for an alpha
	channel by default, which some compositors (Windows' with some drivers,
	Wayland's) blend with what is behind the window, showing the desktop
	through the game */
	SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 0);
#endif
	if (config_boolean("debug.gl_debug"))
	{
		int flags = 0;

#ifndef HALO_ANDROID
		/* (the Android guest's SDL has no getter: port/android) */
		SDL_GL_GetAttribute(SDL_GL_CONTEXT_FLAGS, &flags);
#endif
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, flags | SDL_GL_CONTEXT_DEBUG_FLAG);
	}
#if !defined(HALO_ANDROID) && !defined(_WIN32)
	/* Mesa's GL thread: the renderer makes thousands of GL calls a frame
	and never waits for their results, so handing them to a thread of
	their own takes a fifth of the main thread's time off it. It leaves an
	explicit mesa_glthread setting alone and other drivers ignore it. */
	setenv("mesa_glthread", "true", 0);
#endif

	/* "Fractum Halo 0.8.0-fs.00140" (this fork's name: ChupathingyCE names its builds Chupathingy) */
	snprintf(title, sizeof(title), "Fractum Halo %s", updater_version());
#ifdef HALO_ANDROID
	{
		int scale = (int)config_integer("display.window_scale");

		if (scale < 1)
			scale = 1;
#ifdef HALO_BROWSER
		/* (the page's canvas, which the page sizes and makes fullscreen) */
		platform_window = SDL_CreateWindow("Halo", (int)(width * scale), (int)(height * scale),
			SDL_WINDOW_OPENGL);
#else
		platform_window = SDL_CreateWindow(title, (int)(width * scale), (int)(height * scale),
#ifdef HALO_VULKAN
			/* (a GL window's surface is stretched over the screen by the system,
			but a Vulkan swapchain is shown as it is: without high pixel density
			its images are the size of the window in points) */
#ifdef HALO_BGFX
			(xgpu_vulkan || xgpu_bgfx ? SDL_WINDOW_HIGH_PIXEL_DENSITY : SDL_WINDOW_OPENGL) |
#else
			(xgpu_vulkan ? SDL_WINDOW_HIGH_PIXEL_DENSITY : SDL_WINDOW_OPENGL) |
#endif
#else
			SDL_WINDOW_OPENGL |
#endif
			SDL_WINDOW_FULLSCREEN);
#endif
	}
#else
	/* fullscreen (either kind) unless display.mode is the window, which F11
	switches to and from: display.window_size, whatever shape the fullscreen
	picture has. The game draws at the size platform_screen_mode gives
	(d3d8_gl.c). */
	(void)width;
	(void)height;
	platform_window_size_setting(&platform_window_width, &platform_window_height);
	platform_window = SDL_CreateWindow(title, (int)platform_window_width, (int)platform_window_height,
#if defined(HALO_BGFX) && defined(__APPLE__)
		(xgpu_bgfx ? SDL_WINDOW_METAL : SDL_WINDOW_OPENGL) |
		SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY |
#elif defined(HALO_BGFX)
		/* (bgfx makes the Vulkan surface itself) */
		(xgpu_bgfx ? 0 : SDL_WINDOW_OPENGL) |
		SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY |
#else
		SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY |
#endif
		(config_boolean("debug.hidden_window") ? SDL_WINDOW_HIDDEN : 0) |
		(platform_fullscreen_setting() ? SDL_WINDOW_FULLSCREEN : 0));
#endif
	if (!platform_window)
	{
#if !defined(HALO_ANDROID) && !defined(HALO_ANDROID32) && !defined(HALO_CONSOLE_GLES2)
		if (platform_float_window_refused())
			return platform_video_initialize(width, height);
#endif
		platform_log("SDL_CreateWindow failed: %s", SDL_GetError());
		return FALSE;
	}
	/* (the window's driver, for the renderer lines that follow: a Vulkan
	swap chain on Wayland is not one on X11) */
#if !defined(HALO_ARM64_GUEST) || defined(HALO_BROWSER)
	platform_log("video: SDL %d.%d.%d, %s driver, %s window", SDL_VERSIONNUM_MAJOR(SDL_GetVersion()),
		SDL_VERSIONNUM_MINOR(SDL_GetVersion()), SDL_VERSIONNUM_MICRO(SDL_GetVersion()), SDL_GetCurrentVideoDriver(),
#ifdef HALO_BGFX
		xgpu_bgfx ? "a bgfx" :
#endif
		"an OpenGL");
#endif
#ifndef HALO_ANDROID
#ifndef HALO_GLES
	/* the game's icon, which the desktop shows for the window (on Windows
	also OpenCE.exe's own, port/windows/halo.rc; a web page has its own) */
	if (platform_window_icon_size)
	{
		SDL_Surface *icon = SDL_LoadPNG_IO(SDL_IOFromConstMem(platform_window_icon, platform_window_icon_size), true);

		if (!icon || !SDL_SetWindowIcon(platform_window, icon))
			platform_log("cannot set the window's icon: %s", SDL_GetError());
		SDL_DestroySurface(icon);
	}
	/* the pointer the menus show (platform_ui_pointer_set_active), in place
	of the system's, at the window's size */
	if (platform_menu_cursor_size && !menu_cursor_picture)
	{
		menu_cursor_picture = SDL_LoadPNG_IO(SDL_IOFromConstMem(platform_menu_cursor, platform_menu_cursor_size), true);
		if (!menu_cursor_picture)
			platform_log("cannot read the menus' cursor: %s", SDL_GetError());
	}
	menu_cursor_height = 0;
	menu_cursor_fit();
#endif
	platform_fullscreen_requested = platform_fullscreen_setting();
	platform_window_mode = platform_display_mode();
	platform_fullscreen_kind_apply();
#endif
#ifdef __APPLE__
	/* macOS opens a fullscreen window as an animated move to a Space of its
	own, and the first swap waits for it; the game draws its first frames
	before its event loop runs (rasterizer_preinitialize), so wait for the
	window here */
	SDL_SyncWindow(platform_window);
#endif
#ifdef HALO_WINDOWS
	win32_window_borderless_apply(platform_window);
#endif
#ifdef HALO_VULKAN
	if (xgpu_vulkan)
	{
		platform_event_thread = SDL_GetCurrentThreadID();
		platform_log("renderer: vulkan (the window is made; the backend starts with the device)");
#if defined(HALO_HALO2) && !defined(HALO_ANDROID)
		/* (the pick final now: a Halo 2 or Halo 3 pick's maps folder) */
		title_maps_folder_ready();
#endif
		return TRUE;
	}
#endif
#ifdef HALO_BGFX
	if (xgpu_bgfx)
	{
		platform_event_thread = SDL_GetCurrentThreadID();
		platform_log("renderer: bgfx");
		platform_mouse_capture(TRUE);
#ifdef HALO_LAUNCHER
		/* (the launcher starts bgfx itself to draw: xgpu_bgfx_launcher_frame) */
		launcher_at_start();
#endif
#if defined(HALO_HALO2) && !defined(HALO_ANDROID)
		/* (the pick final now: a Halo 2 or Halo 3 pick's maps folder) */
		title_maps_folder_ready();
#endif
		return TRUE;
	}
#endif
#ifdef XGPU_GL_LEGACY_AT_RUN_TIME
	/* (HALO_GL_LEGACY=1: the older drivers' path on any, to test it) */
	xgpu_gl_legacy = SDL_getenv("HALO_GL_LEGACY") && !strcmp(SDL_getenv("HALO_GL_LEGACY"), "1");
	platform_gl_context = xgpu_gl_legacy ? NULL : SDL_GL_CreateContext(platform_window);
	if (!platform_gl_context)
	{
		/* a driver without OpenGL 4.5 (an older integrated GPU's: game
		issue #78): a 3.3 context, which a 4.0 to 4.4 driver gives as its
		own newest, and the renderer's path without what came after 3.3 */
		if (!xgpu_gl_legacy)
			platform_log("graphics: no OpenGL 4.5 context (%s); trying 3.3", SDL_GetError());
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
		platform_gl_context = SDL_GL_CreateContext(platform_window);
		xgpu_gl_legacy = 1;
	}
#else
	platform_gl_context = SDL_GL_CreateContext(platform_window);
#endif
#if defined(HALO_GLES) || defined(HALO_ANDROID32)
	/* ES 3.2 where the driver has it, otherwise the renderer makes do with
	3.0 plus extensions */
#ifdef HALO_ANDROID32
	/* (3.1 first: a Mali-T720's, the Echo Show 5) */
	if (!platform_gl_context)
	{
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
		platform_gl_context = SDL_GL_CreateContext(platform_window);
	}
#endif
	if (!platform_gl_context)
	{
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
		platform_gl_context = SDL_GL_CreateContext(platform_window);
	}
#endif
#if !defined(HALO_ANDROID) && !defined(HALO_ANDROID32) && !defined(HALO_CONSOLE_GLES2)
	if (!platform_gl_context && platform_float_window_refused())
		return platform_video_initialize(width, height);
#endif
	if (!platform_gl_context)
	{
		platform_log("cannot create an OpenGL context: %s", SDL_GetError());
#ifndef HALO_ANDROID
		platform_gl_missing("no OpenGL context of the version needed");
#endif
		return FALSE;
	}
	SDL_GL_MakeCurrent(platform_window, platform_gl_context);
	if (!gl_functions_load())
	{
#ifndef HALO_ANDROID
		platform_gl_missing("OpenGL functions are missing");
#endif
		return FALSE;
	}
#ifdef XGPU_GL_LEGACY_AT_RUN_TIME
	if (xgpu_gl_legacy)
	{
		GLint major = 0, minor = 0;

		glGetIntegerv(GL_MAJOR_VERSION, &major);
		glGetIntegerv(GL_MINOR_VERSION, &minor);
		if (major < 3 || (major == 3 && minor < 3))
		{
#ifndef HALO_ANDROID
			platform_gl_missing("no OpenGL 3.3 context");
#endif
			return FALSE;
		}
		/* (the shaders in the newest language the context has, of the
		ones macOS's 4.1 path is written for) */
		xgpu_gl_version_line = major > 4 || (major == 4 && minor >= 1) ? "#version 410 core\n" :
			major == 4 ? "#version 400 core\n" : "#version 330 core\n";
		xgpu_gl_sample_mask = major >= 4;
		platform_log("graphics: OpenGL %d.%d, without OpenGL 4.5: the renderer's older drivers' path (%.17s)",
			(int)major, (int)minor, xgpu_gl_version_line);
	}
#endif
#ifdef HALO_BROWSER
	/* The browser publishes the OffscreenCanvas when each timed main-loop
	callback returns. */
	version = 0;
#else
#if defined(__APPLE__) && !defined(HALO_IOS)
	/* (SDL's own interval off, its vsync waiting on a display link that the
	main thread's run loop drives: platform_swap_interval sets the
	context's) */
	version = SDL_GL_SetSwapInterval(0);
#else
	version = 0;
#endif
	platform_swap_interval(platform_vsync_on() ? 1 : 0);
#endif
	(void)version;
	platform_event_thread = SDL_GetCurrentThreadID();
#ifdef HALO_WINDOWS
	/* SDL caches the modes on first use. Asking Windows for them while
	building the pause menu can stop a direct map load for half a second. */
	if (!SDL_strcasecmp(config_string("display.menus"), "pc"))
	{
		SDL_DisplayID display = SDL_GetDisplayForWindow(platform_window);
		if (display)
			SDL_free(SDL_GetFullscreenDisplayModes(display, NULL));
	}
#endif
	platform_log("OpenGL %s on %s", (const char *)glGetString(GL_VERSION), (const char *)glGetString(GL_RENDERER));
#if !defined(HALO_ANDROID) && !defined(HALO_ANDROID32) && !defined(HALO_CONSOLE_GLES2)
	{
		int floating = 0;
		float sdr_white, headroom;
		BOOL hdr;

		/* (the window as the driver gave it: a floating-point one that was
		asked for may still be 8-bit) */
		if (platform_float_window && SDL_GL_GetAttribute(SDL_GL_FLOATBUFFERS, &floating) && !floating)
		{
			platform_log("HDR output: the driver gave an 8-bit window, not a floating-point one");
			platform_float_window = FALSE;
		}
		hdr = platform_video_hdr(&sdr_white, &headroom);
		platform_log("display: HDR %s (SDR white %.2f, headroom %.2f), %s window", hdr ? "on" : "off", sdr_white,
			headroom, platform_float_window ? "floating-point" : "8-bit");
	}
#endif
#if defined(__linux__) && !defined(HALO_ANDROID)
	{
		const char *renderer = (const char *)glGetString(GL_RENDERER);

		/* (Mesa's software renderers: no GPU driver for this window) */
		if (renderer && (strstr(renderer, "llvmpipe") || strstr(renderer, "softpipe")))
			platform_log("OpenGL is drawn on the processor, not the GPU (video driver %s): "
				"refer to \"NVIDIA on Wayland\" in port/linux/README.md", SDL_GetCurrentVideoDriver());
	}
#endif
#ifndef HALO_ANDROID
	platform_mouse_capture(TRUE);
#endif
#ifdef HALO_LAUNCHER
	/* the launcher, before the game draws or loads anything, when it was
	asked for (--setup, a key held, the maps not right) */
	launcher_at_start();
#endif
#if defined(HALO_HALO2) && !defined(HALO_ANDROID)
	/* (the pick final now: a Halo 2 or Halo 3 pick's maps folder) */
	title_maps_folder_ready();
#endif
	return TRUE;
}

/* (bg_initialize's question, platform_offer_renderer below) */
static BOOL platform_opengl_offer_pending;

#ifdef HALO_BGFX
/* bgfx did not start (d3d8_bgfx.inl, bg_initialize): the window again,
with an OpenGL context, for the OpenGL renderer, so that a computer whose
Vulkan (or Metal) is missing or broken still shows the game */
static BOOL platform_bgfx_reopen_for_gl(void)
{
	/* (the one asked for and the one drawing, plainly: the reason is the
	line before, bg_start's) */
	platform_log("renderer: asked for %s (bgfx, display.renderer = \"%s\"), which did not start: drawing with %s "
		"for this start; the setting stays as it is", platform_bgfx_name(), config_string("display.renderer"),
#ifdef HALO_ANDROID
		"OpenGL ES"
#else
		"OpenGL"
#endif
		);
	platform_bgfx_refused = TRUE;
	xgpu_bgfx = FALSE;
#ifdef HALO_VULKAN
	/* (Android: the same question as its own Vulkan renderer's fallback,
	whether to stay on OpenGL ES; once, so not when bg_start has asked it
	already, for a last start that never got going) */
	if (!platform_opengl_offer_pending)
		platform_offer_opengl_es();
#endif
	if (platform_window)
	{
		SDL_DestroyWindow(platform_window);
		platform_window = NULL;
	}
	return platform_video_initialize(0, 0);
}
#ifndef HALO_VULKAN
BOOL platform_video_reopen_for_gl(void)
{
	return platform_bgfx_reopen_for_gl();
}
#endif
#endif
#ifdef HALO_VULKAN
/* the Vulkan backend did not start (d3d8_vk.inl, vk_initialize): the window
again, with an OpenGL ES context, for the OpenGL renderer (or bgfx did,
which Android has beside it) */
BOOL platform_video_reopen_for_gl(void)
{
#ifdef HALO_BGFX
	if (xgpu_bgfx)
		return platform_bgfx_reopen_for_gl();
#endif
	platform_log("renderer: Vulkan did not start, so OpenGL ES");
	platform_vulkan_refused = TRUE;
	xgpu_vulkan = FALSE;
	host_renderer_vulkan = 0;
	platform_offer_opengl_es();
	if (platform_window)
	{
		SDL_DestroyWindow(platform_window);
		platform_window = NULL;
	}
	return platform_video_initialize(0, 0);
}
#endif

/* display.mode, display.resolution (fullscreen's display mode),
display.window_size (when it changes: the window can be resized) and
display.vsync, as Settings has written them; display.resolution_scaling
and borderless's resolution are taken up between frames
(halo_screen_commit) */
void platform_display_apply(void)
{
#ifndef HALO_ANDROID
	int mode = platform_display_mode();
	long width, height;

	if (!platform_window)
		return;
	platform_window_left_space = FALSE;
	platform_fullscreen_kind_apply();
	/* Saving unrelated settings must preserve the window mode chosen by F11. */
	if (mode != platform_window_mode)
	{
		/* (tried again at the next apply when it could not be made) */
		platform_window_mode = platform_window_set_fullscreen(platform_fullscreen_setting()) ? mode : -1;
	}
	else if (platform_window_left_space && platform_fullscreen_requested)
	{
		/* (macOS: a change of resolution only took the window out of its
		full-screen Space, platform_window_space_settle; fullscreen again) */
		platform_window_set_fullscreen(TRUE);
	}
	platform_window_size_setting(&width, &height);
	if (width != platform_window_width || height != platform_window_height)
	{
		platform_window_width = width;
		platform_window_height = height;
		SDL_SetWindowSize(platform_window, (int)width, (int)height);
	}
#else
	if (!platform_window)
		return;
#endif
	/* (on the Mac the context's interval, as at start-up; none in the
	browser, which presents when each main-loop callback returns:
	platform_swap_interval) */
	platform_swap_interval(platform_vsync_on() ? 1 : 0);
}

void platform_video_drawable_size(int *width, int *height)
{
	SDL_GetWindowSizeInPixels(platform_window, width, height);
}

#ifdef HALO_IOS
/* the part of the window the picture goes in, as fractions of it (x, y,
width, height from the top left): port/ios/src/ios_touch.m */
void host_present_area(float *area);

void platform_video_present_area(int *x, int *y, int *width, int *height)
{
	int drawable_width = 0, drawable_height = 0;
	float area[4] = { 0.0f, 0.0f, 1.0f, 1.0f };

	platform_video_drawable_size(&drawable_width, &drawable_height);
	*x = *y = 0;
	*width = drawable_width;
	*height = drawable_height;
	host_present_area(area);
	if (area[2] > 0.0f && area[3] > 0.0f && area[0] >= 0.0f && area[1] >= 0.0f &&
		area[0] + area[2] <= 1.0f && area[1] + area[3] <= 1.0f)
	{
		*x = (int)(area[0] * drawable_width);
		*y = (int)(area[1] * drawable_height);
		*width = (int)(area[2] * drawable_width);
		*height = (int)(area[3] * drawable_height);
	}
	if (*width <= 0 || *height <= 0)
	{
		*x = *y = 0;
		*width = drawable_width;
		*height = drawable_height;
	}
}

/* (SDL's view makes it with the context: xgpu.h) */
unsigned int platform_window_framebuffer(void)
{
	return (unsigned int)SDL_GetNumberProperty(SDL_GetWindowProperties(platform_window),
		SDL_PROP_WINDOW_UIKIT_OPENGL_FRAMEBUFFER_NUMBER, 0);
}
#endif

/* with vsync off, the time between frames display.max_fps asks for (0:
twice the display's refresh rate), or 0 for no limit. A GPU never left idle
can hang (Intel's Raptor Lake graphics, whose reset then takes the desktop
with it), and a phone drawing as fast as it can heats up and drains its
battery; the limit gives either a rest every frame. */
static Uint64 frame_interval_ns(void)
{
	static int vsync;
	static long maximum;
	static unsigned long read_at = (unsigned long)-1;
	static int vrr_applied = -1;
	float rate;
	int vrr = platform_vrr();

	if (read_at != config_changes())
	{
		read_at = config_changes();
		vsync = config_boolean("display.vsync");
		maximum = config_integer("display.max_fps");
	}
	/* (VRR turned on or off, by auto's system: the window's vsync again) */
	if (vrr_applied >= 0 && vrr != vrr_applied && platform_window)
	{
#if defined(__APPLE__) && !defined(HALO_IOS)
		void macos_set_swap_interval(int interval);

		if (platform_gl_context)
			macos_set_swap_interval(vsync || vrr ? 1 : 0);
#else
		platform_swap_interval_apply(TRUE, vsync || vrr, maximum);
#endif
	}
	vrr_applied = vrr;
	if (vsync && !vrr)
	{
		/* (a limit under the refresh rate holds the frames with V-Sync on
		too, on every renderer, #1675: OpenGL's whole swap interval where
		one fits, platform_swap_interval, else the clock; bgfx's has no
		interval above 1, so its frames are held by the clock) */
		rate = platform_vsync_held_rate(maximum);
#if !defined(__APPLE__) || defined(HALO_IOS)
		if (platform_gl_context)
		{
			platform_swap_interval_apply(FALSE, vsync, maximum);
			if (platform_interval > 1)
				return 0;
		}
#else
		/* (macOS's OpenGL: the context's swap interval does not hold a
		window's frames to the display, 120 frames a second at 60 Hz on an
		M4 with V-Sync on, half of them never shown; with V-Sync the clock
		holds them to the refresh rate, as the Metal renderer's waits do) */
		if (rate <= 0.0f && platform_gl_context)
			rate = platform_refresh_rate();
#endif
		if (rate > 0.0f)
			return (Uint64)(1e9f / rate);
	}
	if (vrr)
	{
		/* (VRR's ceiling, or display.max_fps under it; vsync alone where
		the refresh rate is not known) */
		rate = vrr_frame_rate(platform_refresh_rate(), maximum);
		return rate > 0.0f ? (Uint64)(1e9f / rate) : 0;
	}
#ifdef SWAP_INTERVAL_IN_STEP
	/* (in step with the display, or no longer: the refresh rate known only
	once the window is shown, as under gamescope, the window moved to
	another display, the display's mode or display.max_fps changed; read
	from the caches above, not asked of SDL each frame) */
	if (!vsync)
	{
		platform_swap_interval_apply(FALSE, vsync, maximum);
		if (platform_interval > 0)
			return 0;
	}
#endif
	if (vsync || maximum < 0)
		return 0;
	rate = (float)maximum;
	if (!maximum)
	{
#ifdef HALO_ANDROID
		/* the app passes the display's refresh rate (port/android/host/host_main.c):
		the guest cannot ask SDL for the display mode */
		const char *refresh = getenv("HALO_DISPLAY_REFRESH");

		rate = 2.0f * (refresh && atof(refresh) > 0.0f ? (float)atof(refresh) : 60.0f);
#else
		SDL_DisplayID display = SDL_GetDisplayForWindow(platform_window);
		const SDL_DisplayMode *mode = display ? SDL_GetCurrentDisplayMode(display) : NULL;

		rate = 2.0f * (mode && mode->refresh_rate > 0.0f ? mode->refresh_rate : 60.0f);
#endif
	}
	return (Uint64)(1e9f / rate);
}

/* (the swap's sound thread and the unfocused window's pacing: the desktop's
alone) */
#if !defined(HALO_ANDROID) && !defined(HALO_WEB)
static Uint64 refresh_period_ns(void)
{
	SDL_DisplayID display;
	const SDL_DisplayMode *mode;
	float rate;

	display = platform_window ? SDL_GetDisplayForWindow(platform_window) : 0;
	mode = display ? SDL_GetCurrentDisplayMode(display) : NULL;
	rate = mode && mode->refresh_rate > 0.0f ? mode->refresh_rate : 60.0f;
	return (Uint64)(1e9f / rate);
}

static pthread_mutex_t swap_pump_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t swap_pump_cv = PTHREAD_COND_INITIALIZER;
static pthread_t swap_sound_thread_id;
static int swap_pump_started;
static int swap_sound_thread_live;
static int swap_blocking;
static int swap_sound_busy;
static Uint64 swap_blocking_since;

void __stdcall DirectSoundDoWork(void);

static void *swap_sound_thread(void *parameter)
{
	struct timespec when;

	(void)parameter;
	for (;;)
	{
		pthread_mutex_lock(&swap_pump_mutex);
		while (!swap_blocking)
			pthread_cond_wait(&swap_pump_cv, &swap_pump_mutex);
		pthread_mutex_unlock(&swap_pump_mutex);

		clock_gettime(CLOCK_REALTIME, &when);
		when.tv_nsec += 8000000L;
		if (when.tv_nsec >= 1000000000L)
		{
			when.tv_nsec -= 1000000000L;
			when.tv_sec++;
		}

		pthread_mutex_lock(&swap_pump_mutex);
		pthread_cond_timedwait(&swap_pump_cv, &swap_pump_mutex, &when);
		if (!swap_blocking || SDL_GetTicks() - swap_blocking_since < 20)
		{
			pthread_mutex_unlock(&swap_pump_mutex);
			continue;
		}
		swap_sound_busy = 1;
		pthread_mutex_unlock(&swap_pump_mutex);

		DirectSoundDoWork();

		pthread_mutex_lock(&swap_pump_mutex);
		swap_sound_busy = 0;
		pthread_cond_broadcast(&swap_pump_cv);
		pthread_mutex_unlock(&swap_pump_mutex);
	}
	return NULL;
}

static void swap_sound_begin(void)
{
	pthread_t thread;

	if (swap_sound_thread_live && pthread_equal(pthread_self(), swap_sound_thread_id))
		return;
	pthread_mutex_lock(&swap_pump_mutex);
	if (!swap_pump_started)
	{
		if (pthread_create(&thread, NULL, swap_sound_thread, NULL) != 0)
		{
			pthread_mutex_unlock(&swap_pump_mutex);
			return;
		}
		pthread_detach(thread);
		swap_sound_thread_id = thread;
		swap_sound_thread_live = 1;
		swap_pump_started = 1;
	}
	swap_blocking = 1;
	swap_blocking_since = SDL_GetTicks();
	pthread_cond_signal(&swap_pump_cv);
	pthread_mutex_unlock(&swap_pump_mutex);
}

static void swap_sound_end(void)
{
	if (!swap_pump_started)
		return;
	if (swap_sound_thread_live && pthread_equal(pthread_self(), swap_sound_thread_id))
		return;
	pthread_mutex_lock(&swap_pump_mutex);
	swap_blocking = 0;
	pthread_cond_broadcast(&swap_pump_cv);
	while (swap_sound_busy)
		pthread_cond_wait(&swap_pump_cv, &swap_pump_mutex);
	pthread_mutex_unlock(&swap_pump_mutex);
}

#endif
#ifdef HALO_BROWSER
void platform_web_frame_begin(void)
{
	web_canvas_size_apply();
	web_frame_meter.starts++;
	web_frame_meter.callback_start = emscripten_get_now();
}

void platform_web_frame_end(void)
{
	double now = emscripten_get_now();
	double duration = now - web_frame_meter.callback_start;

	web_frame_meter.loops++;
	web_frame_meter.callback_total += duration;
	if (duration > web_frame_meter.callback_maximum)
		web_frame_meter.callback_maximum = duration;
	if (duration > 16.7)
		web_frame_meter.over_budget++;
}

void platform_web_frame_stopped(long connection)
{
	web_frame_meter.stop_connection = connection;
	web_frame_meter.stops++;
}

EMSCRIPTEN_KEEPALIVE unsigned long platform_web_profile_loops(void)
{
	return web_frame_meter.loops;
}

EMSCRIPTEN_KEEPALIVE unsigned long platform_web_profile_starts(void)
{
	return web_frame_meter.starts;
}

EMSCRIPTEN_KEEPALIVE unsigned long platform_web_profile_swaps(void)
{
	return web_frame_meter.swaps;
}

EMSCRIPTEN_KEEPALIVE unsigned long platform_web_profile_over_budget(void)
{
	return web_frame_meter.over_budget;
}

EMSCRIPTEN_KEEPALIVE unsigned long platform_web_profile_stops(void)
{
	return web_frame_meter.stops;
}

EMSCRIPTEN_KEEPALIVE long platform_web_profile_stop_connection(void)
{
	return web_frame_meter.stop_connection;
}

EMSCRIPTEN_KEEPALIVE double platform_web_profile_callback_total(void)
{
	return web_frame_meter.callback_total;
}

EMSCRIPTEN_KEEPALIVE double platform_web_profile_callback_maximum(void)
{
	return web_frame_meter.callback_maximum;
}
#endif

#ifdef HALO_WEB
#include "web_shared.h"

/* port/web/src/web_main.c's: the frames shown, which the page reads; and
web_library.js's: a line for the page (2: an invite link to offer) */
void web_frame_shown(void);
void web_js_post(int kind, const char *text);
#endif

#ifdef HALO_ANDROID
/* monotonic nanoseconds, and a sleep of that long: the guest's SDL bridge has
no SDL_GetTicksNS nor SDL_DelayPrecise, so use musl's clocks */
static Uint64 platform_ticks_ns(void)
{
	struct timespec now;

	clock_gettime(CLOCK_MONOTONIC, &now);
	return (Uint64)now.tv_sec * 1000000000ull + (Uint64)now.tv_nsec;
}

/* port/android/guest/runtime/guest_host.h: the frame starts now, after the
limiter's sleep, which spaces frames interval nanoseconds apart (0: no
limit), for the performance hint's work and target (host_sdl.c) */
/* (the guest build's host import alone: this fork's native Android builds,
android64 and android32, have no host_sdl.c) */
void host_frame_paced(long long interval);

static void platform_sleep_ns(Uint64 duration)
{
	struct timespec request, remaining;

	request.tv_sec = (time_t)(duration / 1000000000ull);
	request.tv_nsec = (long)(duration % 1000000000ull);
	while (nanosleep(&request, &remaining) == -1 && errno == EINTR)
		request = remaining;
}
#endif

/* the window's framebuffer bound for reading too, as the frame is shown: a
capture hooked into the swap (OBS's game capture) copies from whatever is
bound for reading, and the render target the frame was blitted from holds it
upside down (row 0 the top). (ChupathingyCE's; its borderless window styles
are this fork's win32_window_borderless_apply, win32_window.c) */
#ifndef HALO_BROWSER
static void platform_swap_read_framebuffer(void)
{
	if (platform_gl_context)
	{
#ifdef HALO_IOS
		glBindFramebuffer(GL_READ_FRAMEBUFFER, platform_window_framebuffer());
#else
		glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
#endif
	}
}
#endif

#ifdef HALO_STEAM_DECK
/* (the Steam Deck build) the wait for the next frame, as tuning.frame_wait
says: "sleep", one sleep of the whole wait, or "precise", SDL_DelayPrecise's
millisecond sleeps and a spin at the end, as everywhere else. On the Deck
the spin and the wake-ups cost battery for no frame the player sees: the
display or gamescope holds the frame anyway, and a sleep is late by tens of
microseconds */
static void frame_wait_ns(Uint64 nanoseconds)
{
	static unsigned long read_at = (unsigned long)-1;
	static BOOL precise;

	if (read_at != config_changes())
	{
		read_at = config_changes();
		precise = !strcmp(config_string("tuning.frame_wait"), "precise");
	}
	if (precise)
		SDL_DelayPrecise(nanoseconds);
	else
		SDL_DelayNS(nanoseconds);
}

/* when the menus last said they were up (platform_menus_drawn: the menus'
own update each frame, ui_widget.c through halo_ui_pointer_update), and
whether they were. The loading screen says it is a menu too
(platform_menus_set_active), but never through here: a map's pipelines are
made a few each frame there (d3d8_bgfx.inl's bg_warm), so it is not held */
static Uint64 menus_drawn_at;
static BOOL menus_drawn;

void platform_menus_drawn(BOOL active)
{
	menus_drawn = active;
	menus_drawn_at = SDL_GetTicks();
}

/* (the Steam Deck build) the time between frames in the menus and the pause
menu, at least tuning.menu_fps's (0: interval as it is): they look the same
at 30 frames a second, and the GPU and the processor rest */
static Uint64 menus_frame_interval_ns(Uint64 interval)
{
	static unsigned long read_at = (unsigned long)-1;
	static Uint64 menu_interval;

	if (read_at != config_changes())
	{
		long fps;

		read_at = config_changes();
		fps = config_integer("tuning.menu_fps");
		menu_interval = fps > 0 ? (Uint64)(1000000000ull / (unsigned long)fps) : 0;
	}
	if (!menu_interval || !menus_drawn || SDL_GetTicks() - menus_drawn_at > 250)
		return interval;
	return interval > menu_interval ? interval : menu_interval;
}

/* (the Steam Deck build) a sleep of the Deck, seen as the time the system
slept: CLOCK_BOOTTIME counts it and CLOCK_MONOTONIC (the game's clock)
doesn't, so the gap between them grows by it. The log says how long, for a
bug report after a wake; the frames' pacing starts again (returns 1). A
network game goes on as it does after any silence: the host's or this
machine's timeout ends it, and a game this machine joined is joined again
from the menu (browser_screen_host_lost, through platform_slept_recently) */
static Uint64 steam_deck_woke_at;
static unsigned int steam_deck_slept_milliseconds;

static int steam_deck_woke(void)
{
	static long long gap_before = -1;
	struct timespec boot, monotonic;
	long long gap;

	if (clock_gettime(CLOCK_BOOTTIME, &boot) || clock_gettime(CLOCK_MONOTONIC, &monotonic))
		return 0;
	gap = ((long long)boot.tv_sec - (long long)monotonic.tv_sec) * 1000 +
		((long long)boot.tv_nsec - (long long)monotonic.tv_nsec) / 1000000;
	if (gap_before >= 0 && gap - gap_before >= 2000)
	{
		platform_log("steam deck: woke from a sleep of %.1f s", (double)(gap - gap_before) / 1000.0);
		steam_deck_woke_at = SDL_GetTicks();
		steam_deck_slept_milliseconds = gap - gap_before > 0x7FFFFFFF ? 0x7FFFFFFFu : (unsigned int)(gap - gap_before);
		gap_before = gap;
		return 1;
	}
	gap_before = gap;
	return 0;
}

unsigned int platform_slept_recently(unsigned int within_milliseconds)
{
	/* (a wake this frame's swap has not looked for yet: a game lost in the
	first frame after it; the swap's pacing starts again by itself, its
	frame being late) */
	steam_deck_woke();
	if (!steam_deck_woke_at || SDL_GetTicks() - steam_deck_woke_at > within_milliseconds)
		return 0;
	return steam_deck_slept_milliseconds;
}
#endif

/* port/linux/game/stats_log.c's: display.stats_log's shown= */
void stats_log_frame_shown(void);
#if defined(HALO_ANDROID) && defined(HALO_64BIT)
/* (the app's, each frame, with the time this one waited for the next:
port/android/native64/android64_handheld.c) */
void android64_handheld_frame(Uint64 waited_ns);
#endif

void platform_video_swap(void)
{
#ifndef HALO_BROWSER
	Uint64 swap_time;
	static Uint64 next_frame;
	Uint64 interval, now, waited;
#endif
#if !defined(HALO_ANDROID) && !defined(HALO_WEB)
	SDL_WindowFlags window_flags;
	int focused;
	int vsync;
	Uint64 swap_start;
#endif
#ifdef HALO_BROWSER
	web_frame_meter.swaps++;
	/* Returning from the browser's main-loop callback presents this canvas. */
#else
#ifdef HALO_VULKAN
	/* (the question after a fallback, once the window is up) */
	platform_vulkan_offer();
#endif
#ifdef HALO_WINDOWS
	/* SDL can restore its fullscreen styles on a mode or focus change.
	Keep borderless on the desktop before the driver presents a frame. */
	win32_window_borderless_apply(platform_window);
#endif
#if !defined(HALO_ANDROID) && !defined(HALO_WEB)
	SDL_PumpEvents();
	window_flags = platform_window ? SDL_GetWindowFlags(platform_window) : 0;
	focused = platform_window && (window_flags & SDL_WINDOW_INPUT_FOCUS) != 0 &&
		(window_flags & SDL_WINDOW_MINIMIZED) == 0;
	vsync = config_boolean("display.vsync");
	platform_swap_interval((vsync && focused) ? 1 : 0);
	swap_sound_begin();
	swap_start = SDL_GetTicks();
#ifdef HALO_BGFX
	/* (the device presents: d3d8_bgfx.inl; this paces the frames) */
	if (!xgpu_bgfx)
#endif
#ifdef HALO_VULKAN
	/* (the Vulkan backend presents, and its swapchain paces the frames) */
	if (!xgpu_vulkan)
#endif
	{
		platform_swap_read_framebuffer();
		SDL_GL_SwapWindow(platform_window);
	}
	swap_time = SDL_GetTicks() - swap_start;
	swap_sound_end();
	if (swap_time >= 2000)
		platform_log("display: showing a frame took %.1f s in the graphics driver", (double)swap_time / 1000.0);
#else
	{
	Uint64 swap_start;

	swap_start = SDL_GetTicks();
#ifdef HALO_BGFX
	if (!xgpu_bgfx)
#endif
	{
		platform_swap_read_framebuffer();
		SDL_GL_SwapWindow(platform_window);
		stats_log_frame_shown();
	}
	/* (a frame the graphics driver held for seconds: the game froze, and
	online, a host stops hearing a machine after a few; the log says where) */
	swap_time = SDL_GetTicks() - swap_start;
	if (swap_time >= 2000)
		platform_log("display: showing a frame took %.1f s in the graphics driver", (double)swap_time / 1000.0);
	}
#endif
#endif
#ifdef HALO_WEB
	web_frame_shown();
#endif
#ifndef HALO_BROWSER
	/* (Android's too, since ChupathingyCE's parity-fixes; not this fork's
	browser build, whose frames the page's animation frames pace) */
	interval = frame_interval_ns();
#if !defined(HALO_ANDROID) && !defined(HALO_WEB)
	if (!interval && vsync && !focused)
		interval = refresh_period_ns();
#endif
#ifdef HALO_STEAM_DECK
	interval = menus_frame_interval_ns(interval);
	if (steam_deck_woke())
		next_frame = 0;
#endif
	if (!interval)
	{
#if defined(HALO_ANDROID) && defined(HALO_ARM64_GUEST)
		host_frame_paced(0);
#elif defined(HALO_ANDROID) && defined(HALO_64BIT)
		android64_handheld_frame(0);
#endif
		return;
	}
#ifdef HALO_ANDROID
	now = platform_ticks_ns();
#else
	now = SDL_GetTicksNS();
#endif
	waited = 0;
	if (next_frame > now)
	{
		waited = next_frame - now;
#ifdef HALO_ANDROID
		platform_sleep_ns(waited);
#elif defined(HALO_STEAM_DECK)
		frame_wait_ns(waited);
#else
		SDL_DelayPrecise(waited);
#endif
		now = next_frame;
	}
	/* (a frame more than an interval late starts the count again) */
	next_frame = now - next_frame > interval ? now + interval : next_frame + interval;
#if defined(HALO_ANDROID) && defined(HALO_ARM64_GUEST)
	host_frame_paced((long long)interval);
#elif defined(HALO_ANDROID) && defined(HALO_64BIT)
	android64_handheld_frame(waited);
#else
	(void)waited;
#endif
#endif
}

#ifdef HALO_ANDROID
/* (Android) every exit() of the game's library comes here
(tools/android64_build.py links it with --wrap=exit). It runs the library's
own exit handlers - the game's, registered as it runs (its logs, its crash
reports, the last uploads), as far as the one registered as the library
loads -, then _exit with the status.

exit() itself runs every library's handlers, newest first, while the
process's other threads still run. #3894 ended the process at the handler
registered as the game's library loads, which skipped the libraries loaded
before it, but not what was registered after it: the statics Android's own
libraries make on first use (Android's UI renderer, libhwui, and its audio,
libaudioclient) and the graphics driver's, loaded when the game's window
opens. Those were destroyed while hwui's render thread and the audio thread
still used them, and the quit still ended in an abort and a crash report
(game issues #3893, #4800). Here no other library's handler runs. */
extern void __cxa_finalize(void *);
extern void *__dso_handle __attribute__((visibility("hidden")));
void __wrap_exit(int status) __attribute__((noreturn));

static int android_exit_status;
static volatile int android_exiting;

static void android_exit_here(void)
{
	if (!android_exiting)
		return;
	fflush(NULL);
	_exit(android_exit_status);
}

__attribute__((constructor)) static void android_exit_here_register(void)
{
	atexit(android_exit_here);
}

void __wrap_exit(int status)
{
	/* (an exit while one runs, from a handler or another thread, ends the
	process at once) */
	if (__atomic_exchange_n(&android_exiting, 1, __ATOMIC_SEQ_CST))
	{
		fflush(NULL);
		_exit(status);
	}
	android_exit_status = status;
	/* (the game library's handlers only, as dlclose runs them) */
	__cxa_finalize(&__dso_handle);
	fflush(NULL);
	_exit(status);
}
#endif

/* The quit event comes while a frame is presented (D3DDevice_Present pumps
the events), and the game exited from there with its OpenGL context still
current. Crash reports from 0.9.0c (game issue #829) then crashed in the
graphics driver (or in OBS's hook of it) as the process went down, after
"window closed". Nothing is drawn after this: the context is released and
deleted and the window destroyed before the exit. bgfx's window is left to
the process's end, as its device still draws into it. */
void platform_release_window(void)
{
#ifdef HALO_ANDROID
	/* (port, this fork: the Android app's guest has no SDL_GL_DestroyContext
	nor SDL_DestroyWindow, and its process goes as the activity does) */
	if (0)
#else
	if (platform_gl_context)
#endif
	{
		SDL_GL_MakeCurrent(platform_window, NULL);
		SDL_GL_DestroyContext(platform_gl_context);
		platform_gl_context = NULL;
	}
#ifdef HALO_BGFX
	if (!xgpu_bgfx)
#endif
#ifdef HALO_VULKAN
	if (!xgpu_vulkan)
#endif
	if (platform_window)
	{
		SDL_DestroyWindow(platform_window);
		platform_window = NULL;
	}
}

void platform_exit_window_closed(void)
{
#if !defined(_WIN32) && !defined(HALO_ANDROID)
	/* (a quit under way: the watchdog leaves it to finish) */
	quit_watchdog_stand_down();
#endif
	platform_log("window closed");
#ifdef HALO_BGFX
	if (xgpu_bgfx)
		xgpu_bgfx_closing();
#endif
	platform_release_window();
	exit(EXIT_SUCCESS);
}

SDL_Window *platform_sdl_window(void)
{
	return platform_window;
}

#if !defined(HALO_ANDROID) && !defined(HALO_WEB)
/* when SDL_SetWindowRelativeMouseMode has no XInput2 (32-bit libSDL3 on X11
without 32-bit libXi.so.6), the mouse is held with a hidden cursor, a window
grab and a warp back to the middle after each move */
static BOOL mouse_warp_capture;
static int mouse_warp_x;
static int mouse_warp_y;
#endif

void platform_mouse_capture(BOOL capture)
{
#ifdef HALO_WEB
	/* (for the page, which takes the pointer lock back on a click:
	web_shared.h) */
	__atomic_store_n(&web_shared[_web_mouse_wanted], capture ? 1 : 0, __ATOMIC_RELAXED);
#endif
	if (!platform_window)
		return;
#if defined(HALO_ANDROID) || defined(HALO_WEB)
	SDL_SetWindowRelativeMouseMode(platform_window, capture ? true : false);
#else
	/* (without the focus, the mouse is taken when the focus comes back:
	SDL_EVENT_WINDOW_FOCUS_GAINED. SDL_SetWindowRelativeMouseMode would only
	set SDL_WINDOW_MOUSE_RELATIVE_MODE then, without testing XInput2, and
	later calls would find it set and return at once) */
	if (!capture || SDL_GetKeyboardFocus() != platform_window)
	{
		mouse_warp_capture = FALSE;
		SDL_SetWindowRelativeMouseMode(platform_window, false);
		SDL_SetWindowMouseGrab(platform_window, false);
		SDL_ShowCursor();
		return;
	}
	if (SDL_SetWindowRelativeMouseMode(platform_window, true))
	{
		if (mouse_warp_capture)
		{
			mouse_warp_capture = FALSE;
			SDL_SetWindowMouseGrab(platform_window, false);
			SDL_ShowCursor();
		}
		return;
	}
	mouse_warp_capture = TRUE;
	SDL_HideCursor();
	SDL_SetWindowMouseGrab(platform_window, true);
	{
		int width = 0, height = 0;

		SDL_GetWindowSize(platform_window, &width, &height);
		if (width > 0 && height > 0)
		{
			mouse_warp_x = width / 2;
			mouse_warp_y = height / 2;
			SDL_WarpMouseInWindow(platform_window, (float)mouse_warp_x, (float)mouse_warp_y);
		}
	}
#endif
}

/* ---------- keyboard translation */

/* Windows virtual key code for an SDL scancode (the Xbox debug keyboard
reports virtual keys) */
static BYTE virtual_key_from_scancode(SDL_Scancode scancode)
{
	if (scancode >= SDL_SCANCODE_A && scancode <= SDL_SCANCODE_Z)
		return (BYTE)('A' + (scancode - SDL_SCANCODE_A));
	if (scancode >= SDL_SCANCODE_1 && scancode <= SDL_SCANCODE_9)
		return (BYTE)('1' + (scancode - SDL_SCANCODE_1));
	if (scancode >= SDL_SCANCODE_F1 && scancode <= SDL_SCANCODE_F12)
		return (BYTE)(0x70 + (scancode - SDL_SCANCODE_F1));
	if (scancode >= SDL_SCANCODE_KP_1 && scancode <= SDL_SCANCODE_KP_9)
		return (BYTE)(0x61 + (scancode - SDL_SCANCODE_KP_1));
	switch (scancode)
	{
	case SDL_SCANCODE_0: return '0';
	case SDL_SCANCODE_KP_0: return 0x60;
	case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER: return 0x0d;
	case SDL_SCANCODE_ESCAPE: return 0x1b;
	case SDL_SCANCODE_BACKSPACE: return 0x08;
	case SDL_SCANCODE_TAB: return 0x09;
	case SDL_SCANCODE_SPACE: return 0x20;
	case SDL_SCANCODE_MINUS: return 0xbd;
	case SDL_SCANCODE_EQUALS: return 0xbb;
	case SDL_SCANCODE_LEFTBRACKET: return 0xdb;
	case SDL_SCANCODE_RIGHTBRACKET: return 0xdd;
	case SDL_SCANCODE_BACKSLASH: return 0xdc;
	case SDL_SCANCODE_SEMICOLON: return 0xba;
	case SDL_SCANCODE_APOSTROPHE: return 0xde;
	case SDL_SCANCODE_GRAVE: return 0xc0;
	case SDL_SCANCODE_COMMA: return 0xbc;
	case SDL_SCANCODE_PERIOD: return 0xbe;
	case SDL_SCANCODE_SLASH: return 0xbf;
	case SDL_SCANCODE_CAPSLOCK: return 0x14;
	case SDL_SCANCODE_PRINTSCREEN: return 0x2c;
	case SDL_SCANCODE_SCROLLLOCK: return 0x91;
	case SDL_SCANCODE_PAUSE: return 0x13;
	case SDL_SCANCODE_INSERT: return 0x2d;
	case SDL_SCANCODE_HOME: return 0x24;
	case SDL_SCANCODE_PAGEUP: return 0x21;
	case SDL_SCANCODE_DELETE: return 0x2e;
	case SDL_SCANCODE_END: return 0x23;
	case SDL_SCANCODE_PAGEDOWN: return 0x22;
	case SDL_SCANCODE_RIGHT: return 0x27;
	case SDL_SCANCODE_LEFT: return 0x25;
	case SDL_SCANCODE_DOWN: return 0x28;
	case SDL_SCANCODE_UP: return 0x26;
	case SDL_SCANCODE_NUMLOCKCLEAR: return 0x90;
	case SDL_SCANCODE_KP_DIVIDE: return 0x6f;
	case SDL_SCANCODE_KP_MULTIPLY: return 0x6a;
	case SDL_SCANCODE_KP_MINUS: return 0x6d;
	case SDL_SCANCODE_KP_PLUS: return 0x6b;
	case SDL_SCANCODE_KP_PERIOD: return 0x6e;
	case SDL_SCANCODE_LCTRL: return 0xa2;
	case SDL_SCANCODE_RCTRL: return 0xa3;
	case SDL_SCANCODE_LSHIFT: return 0xa0;
	case SDL_SCANCODE_RSHIFT: return 0xa1;
	case SDL_SCANCODE_LALT: return 0xa4;
	case SDL_SCANCODE_RALT: return 0xa5;
	default: return 0;
	}
}

static CHAR ascii_from_key(SDL_Keycode key, SDL_Keymod modifiers)
{
	BOOL shift = (modifiers & SDL_KMOD_SHIFT) != 0;
	static const char shifted_digits[] = ")!@#$%^&*(";

	if (key >= 'a' && key <= 'z')
		return (CHAR)((shift ^ ((modifiers & SDL_KMOD_CAPS) != 0)) ? key - 32 : key);
	if (key >= '0' && key <= '9')
		return (CHAR)(shift ? shifted_digits[key - '0'] : key);
	if (key == SDLK_RETURN || key == SDLK_KP_ENTER)
		return '\r';
	if (key == SDLK_BACKSPACE)
		return '\b';
	if (key == SDLK_TAB)
		return '\t';
	if (key == SDLK_ESCAPE)
		return 0x1b;
	if (key >= 32 && key < 127)
	{
		if (!shift)
			return (CHAR)key;
		switch (key)
		{
		case '-': return '_';
		case '=': return '+';
		case '[': return '{';
		case ']': return '}';
		case '\\': return '|';
		case ';': return ':';
		case '\'': return '"';
		case ',': return '<';
		case '.': return '>';
		case '/': return '?';
		case '`': return '~';
		default: return (CHAR)key;
		}
	}
	return 0;
}

static void queue_keystroke(const SDL_KeyboardEvent *event)
{
	struct platform_keystroke *keystroke;
	BYTE flags = 0;

	if (keystroke_count == KEYSTROKE_QUEUE_SIZE)
	{
		keystroke_head = (keystroke_head + 1) % KEYSTROKE_QUEUE_SIZE;
		keystroke_count--;
	}
	keystroke = &keystroke_queue[(keystroke_head + keystroke_count) % KEYSTROKE_QUEUE_SIZE];
	if (event->mod & SDL_KMOD_CTRL) flags |= 0x01;
	if (event->mod & SDL_KMOD_SHIFT) flags |= 0x02;
	if (event->mod & SDL_KMOD_ALT) flags |= 0x04;
	if (event->mod & SDL_KMOD_CAPS) flags |= 0x08;
	if (event->mod & SDL_KMOD_NUM) flags |= 0x10;
	if (!event->down) flags |= 0x40;
	if (event->repeat) flags |= 0x80;
	keystroke->virtual_key = virtual_key_from_scancode(event->scancode);
	keystroke->ascii = event->down ? ascii_from_key(event->key, event->mod) : 0;
	keystroke->flags = flags;
	keystroke_count++;
}

void platform_test_key(int scancode, int modifiers, int down)
{
	SDL_KeyboardEvent event;

	memset(&event, 0, sizeof(event));
	event.scancode = (SDL_Scancode)scancode;
	event.key = SDL_GetKeyFromScancode((SDL_Scancode)scancode, (SDL_Keymod)modifiers, false);
	event.mod = (SDL_Keymod)modifiers;
	event.down = down != 0;
	pthread_mutex_lock(&input_lock);
	queue_keystroke(&event);
	pthread_mutex_unlock(&input_lock);
}

void platform_test_keystroke(int scancode, int modifiers)
{
	SDL_KeyboardEvent event;

	memset(&event, 0, sizeof(event));
	event.scancode = (SDL_Scancode)scancode;
	event.key = SDL_GetKeyFromScancode((SDL_Scancode)scancode, (SDL_Keymod)modifiers, false);
	event.mod = (SDL_Keymod)modifiers;
	pthread_mutex_lock(&input_lock);
	/* (a key being asked for - platform_binding_capture_begin - takes a
	test's keystroke as it takes a real one) */
	if (binding_capture == _binding_capture_waiting)
	{
		binding_capture = _binding_capture_taken;
		binding_taken_ms = SDL_GetTicks();
		binding_capture_result = scancode == SDL_SCANCODE_ESCAPE ? 3 : scancode == SDL_SCANCODE_DELETE ? 2 : 1;
		binding_captured_input = scancode;
		pthread_mutex_unlock(&input_lock);
		return;
	}
	event.down = true;
	queue_keystroke(&event);
	event.down = false;
	queue_keystroke(&event);
	pthread_mutex_unlock(&input_lock);
}

BOOL platform_next_keystroke(struct platform_keystroke *keystroke)
{
	BOOL result = FALSE;

	pthread_mutex_lock(&input_lock);
	if (keystroke_count)
	{
		*keystroke = keystroke_queue[keystroke_head];
		keystroke_head = (keystroke_head + 1) % KEYSTROKE_QUEUE_SIZE;
		keystroke_count--;
		result = TRUE;
	}
	pthread_mutex_unlock(&input_lock);
	return result;
}

/* ---------- internet play's invite links (p2p.c) */

#if defined(HALO_ANDROID) && !defined(HALO_BROWSER)
/* SDL declares it for Android builds only, which the guest is not
(guest/runtime/guest_sdl.c passes it to the host) */
bool SDL_ShowAndroidToast(const char *message, int duration, int gravity, int xoffset, int yoffset);
#endif

/* whether the text has an invite link in it (its prefix, in any case) */
static BOOL platform_text_has_invite_link(const char *text)
{
	/* (halo://join/, or the site's join page: p2p.h) */
	return p2p_invite_link_digits(text) != NULL;
}

#ifdef HALO_WINDOWS
int platform_chat_ime_set(int show)
{
	if (!platform_window || SDL_GetCurrentThreadID() != platform_event_thread)
		return FALSE;
	if (show)
	{
		if (!chat_ime_active)
			chat_ime_active = SDL_StartTextInput(platform_window);
		return chat_ime_active;
	}
	if (chat_ime_active)
	{
		chat_ime_active = FALSE;
		SDL_StopTextInput(platform_window);
		SDL_FlushEvent(SDL_EVENT_TEXT_INPUT);
		SDL_FlushEvent(SDL_EVENT_TEXT_EDITING);
		chat_ime_count = 0;
		chat_ime_composition[0] = 0;
	}
	return FALSE;
}

static void chat_ime_queue_event(enum halo_chat_ime_action action, char const *text)
{
	unsigned int tail;

	if (chat_ime_count == KEYSTROKE_QUEUE_SIZE)
		return;
	tail = (chat_ime_head + chat_ime_count) % KEYSTROKE_QUEUE_SIZE;
	chat_ime_queue[tail].action = action;
	SDL_strlcpy(chat_ime_queue[tail].text, text ? text : "", sizeof(chat_ime_queue[tail].text));
	chat_ime_count++;
}

int platform_chat_ime_next(enum halo_chat_ime_action *action, char *text, int size)
{
	if (!chat_ime_count)
		return FALSE;
	*action = chat_ime_queue[chat_ime_head].action;
	SDL_strlcpy(text, chat_ime_queue[chat_ime_head].text, (size_t)size);
	chat_ime_head = (chat_ime_head + 1) % KEYSTROKE_QUEUE_SIZE;
	chat_ime_count--;
	return TRUE;
}

void platform_chat_ime_preview(char *text, int size)
{
	SDL_strlcpy(text, chat_ime_composition, (size_t)size);
}

static BOOL chat_ime_key(SDL_KeyboardEvent const *key, BOOL composing)
{
	enum halo_chat_ime_action action;

	switch (key->scancode)
	{
	case SDL_SCANCODE_RETURN:
	case SDL_SCANCODE_KP_ENTER: action = _chat_ime_submit; break;
	case SDL_SCANCODE_ESCAPE: action = _chat_ime_cancel; break;
	case SDL_SCANCODE_TAB: action = _chat_ime_channel; break;
	case SDL_SCANCODE_BACKSPACE: action = _chat_ime_delete; break;
	case SDL_SCANCODE_PAGEUP: action = _chat_ime_older; break;
	case SDL_SCANCODE_PAGEDOWN: action = _chat_ime_newer; break;
	case SDL_SCANCODE_V:
		if (!(key->mod & SDL_KMOD_CTRL) || (key->mod & SDL_KMOD_ALT))
			return FALSE;
		action = _chat_ime_paste;
		break;
	default:
		return composing && key->scancode == SDL_SCANCODE_GRAVE;
	}
	if (!composing && !(key->repeat && (action == _chat_ime_submit || action == _chat_ime_cancel)))
		chat_ime_queue_event(action, NULL);
	return TRUE;
}
#endif

/* the clipboard's text (the menus' text fields' Ctrl+V), and text put on it
(the server settings' invite link); 0 if there is none. The main thread's */
int platform_clipboard_get(char *text, int size)
{
	char *clipboard = SDL_GetClipboardText();
	int got = clipboard && *clipboard;

	snprintf(text, (size_t)size, "%s", got ? clipboard : "");
	SDL_free(clipboard);
	return got;
}

void platform_clipboard_set(const char *text)
{
	SDL_SetClipboardText(text);
}


/* a text field's typing from the system's own keyboard (the phone's, the
Steam Deck's, a desktop's IME): text input on for the window, as a name,
as a password (hidden, never learned by the phone's keyboard) or as a code
(capitals, no autocorrect), and
the text typed since, wiped here once taken. secret -1: off */
static pthread_mutex_t platform_text_lock = PTHREAD_MUTEX_INITIALIZER;
static char platform_text[256];
static int platform_text_on;

static void platform_text_wipe(void)
{
	volatile char *at = platform_text;
	size_t index;

	for (index = 0; index < sizeof(platform_text); index++)
		at[index] = 0;
}

/* (this fork: the guest has SDL through its host alone; the browser build,
which counts as a guest elsewhere, has SDL itself) */
#if defined(HALO_ARM64_GUEST) && !defined(__EMSCRIPTEN__)
#define PLATFORM_TEXT_HOST 1
#endif
#ifdef PLATFORM_TEXT_HOST
/* port/android/guest/runtime/guest_host.h (below, with the on-screen keyboard's) */
int host_sdl_text_input(unsigned int window, int type);
int host_sdl_text_input_active(unsigned int window);
#endif

/* (a field's text input started: its keyboard's kind) */
static void platform_text_start(int secret)
{
#ifdef PLATFORM_TEXT_HOST
	host_sdl_text_input((unsigned int)(size_t)platform_window,
		secret == 1 ? SDL_TEXTINPUT_TYPE_TEXT_PASSWORD_HIDDEN : secret == 2 ? SDL_TEXTINPUT_TYPE_TEXT :
		SDL_TEXTINPUT_TYPE_TEXT_USERNAME);
#else
	SDL_PropertiesID properties = SDL_CreateProperties();

	SDL_SetNumberProperty(properties, SDL_PROP_TEXTINPUT_TYPE_NUMBER,
		secret == 1 ? SDL_TEXTINPUT_TYPE_TEXT_PASSWORD_HIDDEN : secret == 2 ? SDL_TEXTINPUT_TYPE_TEXT :
		SDL_TEXTINPUT_TYPE_TEXT_USERNAME);
	/* (a code: capitals, as Steam Guard shows it) */
	SDL_SetNumberProperty(properties, SDL_PROP_TEXTINPUT_CAPITALIZATION_NUMBER,
		secret == 2 ? SDL_CAPITALIZE_LETTERS : SDL_CAPITALIZE_NONE);
	SDL_SetBooleanProperty(properties, SDL_PROP_TEXTINPUT_AUTOCORRECT_BOOLEAN, false);
	SDL_SetBooleanProperty(properties, SDL_PROP_TEXTINPUT_MULTILINE_BOOLEAN, false);
	if (!SDL_StartTextInputWithProperties(platform_window, properties))
		platform_log("could not start text input: %s", SDL_GetError());
	SDL_DestroyProperties(properties);
#endif
}

static int platform_text_active(void)
{
#ifdef PLATFORM_TEXT_HOST
	return host_sdl_text_input_active((unsigned int)(size_t)platform_window);
#else
	return SDL_TextInputActive(platform_window);
#endif
}

static void platform_text_stop(void)
{
#ifdef PLATFORM_TEXT_HOST
	host_sdl_text_input((unsigned int)(size_t)platform_window, -1);
#else
	SDL_StopTextInput(platform_window);
#endif
}

/* one field's text input given way to another's: the next started a
moment after the first stopped, once the phone's keyboard has gone (a
start while it is still going leaves it hidden) */
static int platform_text_next = -1;
static Uint64 platform_text_next_ticks;

void platform_text_input(int secret)
{
	if (!platform_window)
		return;
	platform_text_next = -1;
	pthread_mutex_lock(&platform_text_lock);
	platform_text_wipe();
	platform_text_on = secret >= 0;
	pthread_mutex_unlock(&platform_text_lock);
	if (platform_text_active())
	{
		platform_text_stop();
		if (secret >= 0)
		{
			platform_text_next = secret;
			platform_text_next_ticks = SDL_GetTicks() + 150;
		}
		return;
	}
	if (secret >= 0)
		platform_text_start(secret);
}

/* (each frame: the next field's text input, its moment come) */
static void platform_text_follow(void)
{
	if (platform_text_next >= 0 && platform_window && SDL_GetTicks() >= platform_text_next_ticks)
	{
		int secret = platform_text_next;

		platform_text_next = -1;
		platform_text_start(secret);
	}
}

int platform_text_keyboard_shown(void)
{
#ifdef PLATFORM_TEXT_HOST
	return platform_window && platform_text_active();
#else
	return platform_window && SDL_ScreenKeyboardShown(platform_window);
#endif
}

int platform_text_take(char *out, int size)
{
	int length;

	if (!out || size <= 0)
		return 0;
	pthread_mutex_lock(&platform_text_lock);
	snprintf(out, (size_t)size, "%s", platform_text);
	length = (int)strlen(out);
	platform_text_wipe();
	pthread_mutex_unlock(&platform_text_lock);
	return length;
}

/* (the event loop's: text typed, kept for platform_text_take) */
static void platform_text_event(const char *text)
{
	size_t used, more;

	if (!text)
		return;
	pthread_mutex_lock(&platform_text_lock);
	if (platform_text_on)
	{
		used = strlen(platform_text);
		more = strlen(text);
		if (used + more < sizeof(platform_text))
			memcpy(platform_text + used, text, more + 1);
	}
	pthread_mutex_unlock(&platform_text_lock);
}

#ifndef HALO_RELEASE
/* (debug.delta_test's "type=": text as if typed, for the screenshot runs) */
void platform_text_debug_type(const char *text)
{
	platform_text_event(text);
}
#endif

/* the battery, for the Guide's card: 1 running on it, 2 charging, 0 none
(a desktop, or plugged in and full, or not known); its percent in percent
(-1 not known). debug.battery stands in for one in screenshots ("40",
"40c" charging) */
int platform_power_state(int *percent)
{
	const char *fake = config_string("debug.battery");
	SDL_PowerState state;

	*percent = -1;
	if (fake && fake[0])
	{
		*percent = atoi(fake);
		return strchr(fake, 'c') ? 2 : 1;
	}
	state = SDL_GetPowerInfo(NULL, percent);
	return state == SDL_POWERSTATE_ON_BATTERY ? 1 : state == SDL_POWERSTATE_CHARGING ? 2 : 0;
}

/* network.join_from_clipboard: "never" (the default), "ask" or "always"
(true and false, of older versions, are "always" and "never":
port_config.c) */
enum
{
	_clipboard_join_never,
	_clipboard_join_ask,
	_clipboard_join_always,
};

static int platform_clipboard_join_setting(void)
{
	const char *setting = config_string("network.join_from_clipboard");

	/* (in lowercase, true and false read as these: config_check_words) */
	if (!strcmp(setting, "always"))
		return _clipboard_join_always;
	if (!strcmp(setting, "ask"))
		return _clipboard_join_ask;
	return _clipboard_join_never;
}

/* an invite found on the clipboard, waiting for the player's answer (the
game's thread takes it: platform_take_clipboard_invite) */
static pthread_mutex_t platform_clipboard_invite_lock = PTHREAD_MUTEX_INITIALIZER;
static char platform_clipboard_invite[256];

int platform_take_clipboard_invite(char *text, int size)
{
	int taken;

	pthread_mutex_lock(&platform_clipboard_invite_lock);
	taken = platform_clipboard_invite[0] != 0;
	if (taken)
		snprintf(text, (size_t)size, "%s", platform_clipboard_invite);
	platform_clipboard_invite[0] = 0;
	pthread_mutex_unlock(&platform_clipboard_invite_lock);
	return taken;
}

/* puts a new invite on the clipboard (network.copy_to_clipboard), and joins
one found there when the game comes to the front, or asks first
(network.join_from_clipboard); both off by default, so the clipboard is the
player's own until a setting says otherwise */
static void platform_invite_clipboard(BOOL look)
{
	/* the last clipboard text looked at, so each invite is joined once */
	static char seen[256];
	const char *invite = p2p_take_clipboard_text();
	int setting;

#ifdef HALO_GAME_BROWSER
	/* (the dedicated server and a probe leave the clipboard alone) */
	if (browser_headless())
		return;
#endif
	if (invite)
	{
		char shared[256];

		/* (the game's own invite is never joined, copied or not; it goes as
		the site's join page, which chat programs make a link of) */
		if (!p2p_invite_share_link(invite, shared, sizeof(shared)))
			snprintf(shared, sizeof(shared), "%s", invite);
		snprintf(seen, sizeof(seen), "%s", shared);
#ifdef HALO_WEB
		/* (a page may write the clipboard only when it is clicked: the page
		shows the link, with a button that copies it) */
		web_js_post(2, shared);
#else
		if (config_boolean("network.copy_to_clipboard"))
		{
			SDL_SetClipboardText(shared);
			platform_log("Internet play: the invite link is on the clipboard");
#if defined(HALO_ANDROID) && !defined(HALO_BROWSER)
			SDL_ShowAndroidToast("Invite link copied", 1, -1, 0, 0);
#endif
		}
#endif
	}
	setting = look ? platform_clipboard_join_setting() : _clipboard_join_never;
	if (setting != _clipboard_join_never)
	{
		char *text = SDL_GetClipboardText();

		if (text && strcmp(text, seen) && strlen(text) < sizeof(seen))
		{
			snprintf(seen, sizeof(seen), "%s", text);
			/* (a link, not a bare code: 64 hex digits alone are as often a
			checksum copied for something else) */
			if (platform_text_has_invite_link(text))
			{
#ifdef HALO_GAME_BROWSER
				/* (asked in the game's own style, over its menus:
				port/linux/game/invite_prompt.c) */
				if (setting == _clipboard_join_ask)
				{
					pthread_mutex_lock(&platform_clipboard_invite_lock);
					snprintf(platform_clipboard_invite, sizeof(platform_clipboard_invite), "%s", text);
					pthread_mutex_unlock(&platform_clipboard_invite_lock);
					platform_log("Internet play: an invite link is on the clipboard; asking whether to join it");
				}
				else
#endif
				if (p2p_join_invite(text))
				{
#if defined(HALO_ANDROID) && !defined(HALO_BROWSER)
					SDL_ShowAndroidToast("Joining the invite", 1, -1, 0, 0);
#endif
				}
			}
		}
		SDL_free(text);
	}
}

/* ---------- messages for the player */

/* a message waiting for the event pump to show it (on the window's thread,
between frames) */
static pthread_mutex_t platform_message_lock = PTHREAD_MUTEX_INITIALIZER;
static char platform_message_title[80];
static char platform_message_text[600];
static BOOL platform_message_pending;

/* the game could not start (shell_xbox.c: its renderer or its sound would
not initialize, the lines before this in debug.txt say why): said in a box
when someone watches, at once, as the game is about to end; the caller
then ends the run with a failure. The halt screen draws with the renderer,
so it cannot show here */
void platform_start_failed(void)
{
	platform_log("the game could not start (the lines above say why): quitting");
	if (!platform_run_is_quiet())
		SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Chupathingy",
			"Chupathingy couldn't start the game's graphics or sound, so it closed.\n\n"
			"debug.txt in its logs folder says why. Start it again, or pick another game in setup.",
			platform_window);
}

/* shows the player a message in a box of its own (the network code's: a
host of another version), and logs it */
void platform_show_message(const char *title, const char *message)
{
	platform_log("%s: %s", title, message);
	/* (a run nobody watches: the log only) */
	if (config_boolean("debug.hidden_window") || config_boolean("debug.null_renderer"))
		return;
#ifdef HALO_GAME_BROWSER
	if (browser_headless())
		return;
#endif
	pthread_mutex_lock(&platform_message_lock);
	snprintf(platform_message_title, sizeof(platform_message_title), "%s", title);
	snprintf(platform_message_text, sizeof(platform_message_text), "%s", message);
	/* (streamer mode's words hidden here too: a map's or a mod's name) */
	text_filter_utf8(platform_message_title);
	text_filter_utf8(platform_message_text);
	platform_message_pending = TRUE;
	pthread_mutex_unlock(&platform_message_lock);
}

/* a page to open in the web browser, from any thread: the main thread opens
it (platform_url_requests). Every build has it: the Guide's and the
Workshop list's links, not the game browser's alone */
static pthread_mutex_t platform_url_lock = PTHREAD_MUTEX_INITIALIZER;
static char platform_url[700];

void platform_open_url(const char *url)
{
	pthread_mutex_lock(&platform_url_lock);
	snprintf(platform_url, sizeof(platform_url), "%s", url);
	pthread_mutex_unlock(&platform_url_lock);
}

/* (the main thread's: the page asked for opened) */
static void platform_url_requests(void)
{
	char url[sizeof(platform_url)];

	pthread_mutex_lock(&platform_url_lock);
	snprintf(url, sizeof(url), "%s", platform_url);
	platform_url[0] = 0;
	pthread_mutex_unlock(&platform_url_lock);
	/* (the address logged too, for a machine whose browser does not open: a
	Discord link's page, player_link.c, comes here as well) */
#ifdef HALO_WEB
	/* (port, this fork: the browser build's page opens it, web_library.js) */
	if (url[0])
		web_js_post(5, url);
#else
	if (url[0] && !SDL_OpenURL(url))
		platform_log("could not open the web browser (%s): open %s", SDL_GetError(), url);
#endif
}

#ifdef HALO_GAME_BROWSER
/* (the main thread's: a restored key to ask about) */
static void platform_game_list_requests(void)
{
	char new_id[64], old_id[64], message[512];

	if (browser_take_key_link(new_id, old_id, sizeof(new_id)))
	{
		static const SDL_MessageBoxButtonData buttons[] =
		{
			{ SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "Keep mine" },
			{ 0, 1, "Replace" },
		};
		SDL_MessageBoxData question;
		int answer = 0;

		if (!strcmp(new_id, old_id))
		{
			platform_log("Game list: that player key is already this copy's");
			browser_answer_key_link(0);
			return;
		}
		snprintf(message, sizeof(message),
			"A link asks to replace your player key.\n\n"
			"Current: player %.8s. New: player %.8s.\n\n"
			"Replace it only with your own key, from your profile on the game list.",
			old_id[0] ? old_id : "(none)", new_id);
		/* (no question under gamescope: the key stays) */
		if (updater_gamescope())
		{
			platform_log("Game list: a link asks to replace the player key; not asking under gamescope "
				"(Steam Deck Game Mode): open it from Desktop Mode");
			browser_answer_key_link(0);
			return;
		}
		memset(&question, 0, sizeof(question));
		question.flags = SDL_MESSAGEBOX_WARNING;
		question.window = platform_window;
		question.title = "Fractum Halo: replace your player key?";
		question.message = message;
		question.numbuttons = 2;
		question.buttons = buttons;
		if (!SDL_ShowMessageBox(&question, &answer))
			answer = 0;
		browser_answer_key_link(answer == 1);
	}
}
#endif

#ifdef HALO_WEB
/* web_library.js's: the page asks, and writes the answer in web_shared's
_web_answer */
void web_js_ask(const char *title, const char *text, const char *labels);
#endif

int platform_ask(const char *title, const char *text, const char *const *labels, int count, int default_index)
{
	/* (streamer mode's words hidden here too: mods' names) */
	static char shown_title[128];
	static char shown_text[4096];
	static char shown_labels[3][128];
	const char *shown[3];
	int index;
#ifdef HALO_WEB
	char joined[512] = "";
#else
	SDL_MessageBoxButtonData buttons[3];
	SDL_MessageBoxData question;
	int answer = -1;
#endif

	if (count > 3)
		count = 3;
	snprintf(shown_title, sizeof(shown_title), "%s", title);
	snprintf(shown_text, sizeof(shown_text), "%s", text);
	text_filter_utf8(shown_title);
	text_filter_utf8(shown_text);
	for (index = 0; index < count; index++)
	{
		snprintf(shown_labels[index], sizeof(shown_labels[index]), "%s", labels[index]);
		text_filter_utf8(shown_labels[index]);
		shown[index] = shown_labels[index];
	}
	title = shown_title;
	text = shown_text;
	labels = shown;
#ifdef HALO_WEB
	/* (the page's dialog: the game's thread waits for the player there, as
	SDL's box would, which a page's worker cannot show) */
	for (index = 0; index < count; index++)
	{
		size_t length = strlen(joined);

		snprintf(joined + length, sizeof(joined) - length, "%s%s", index ? "\n" : "", labels[index]);
	}
	__atomic_store_n(&web_shared[_web_answer], -1, __ATOMIC_SEQ_CST);
	web_js_ask(title, text, joined);
	while (__atomic_load_n(&web_shared[_web_answer], __ATOMIC_SEQ_CST) < 0)
		SDL_Delay(50);
	(void)default_index;
	return __atomic_load_n(&web_shared[_web_answer], __ATOMIC_SEQ_CST);
#else
	for (index = 0; index < count; index++)
	{
		buttons[index].flags = index == default_index ?
			SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT | SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT : 0;
		buttons[index].buttonID = index;
		buttons[index].text = labels[index];
	}
	question.flags = SDL_MESSAGEBOX_WARNING;
	question.window = NULL;
	question.title = title;
	question.message = text;
	question.numbuttons = count;
	question.buttons = buttons;
	question.colorScheme = NULL;
	if (!SDL_ShowMessageBox(&question, &answer))
		return -1;
	return answer;
#endif
}

static void platform_show_pending_message(void)
{
	char title[sizeof(platform_message_title)];
	char text[sizeof(platform_message_text)];
	BOOL pending;

	pthread_mutex_lock(&platform_message_lock);
	pending = platform_message_pending;
	platform_message_pending = FALSE;
	memcpy(title, platform_message_title, sizeof(title));
	memcpy(text, platform_message_text, sizeof(text));
	pthread_mutex_unlock(&platform_message_lock);
	/* (under gamescope, the log only: platform_show_message logged it) */
	if (!pending || updater_gamescope())
		return;
#ifdef HALO_ANDROID
	SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_WARNING, title, text, NULL);
#else
	{
		/* (a box cannot show above a fullscreen game) */
		BOOL fullscreen = platform_window_fullscreen();

		if (fullscreen)
			platform_window_set_fullscreen(FALSE);
		SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_WARNING, title, text, platform_window);
		if (fullscreen)
			platform_window_set_fullscreen(TRUE);
	}
#endif
}

/* a bgfx start that did not get going (d3d8_bgfx.inl's bg_initialize): that
start draws with the next renderer (on Windows the next of Direct3D 12,
Vulkan and Direct3D 11, bgfx_backend_order.h; then bgfx's OpenGL, then
OpenGL), and the one that did not get going
stays left out at later starts. Once the game's window is up the player is
asked whether to switch to what draws now for good (display.renderer), or
to try the other again at the next start (xgpu_bgfx_try_again). Escape, or
closing the box, changes nothing: the setting stays, and so does the
fallback, until a renderer is picked on the RENDERER row. A run nobody can
answer (platform_run_is_quiet) logs it only (platform_opengl_offer_pending:
declared above, with bgfx's fallback). The buttons' labels are short: a
system box on Windows cuts off a long one (game issue #2441) */

static char platform_offer_failed_name[32], platform_offer_failed_word[16];
/* (left out since an earlier start, not the last one: asked again at each
start while it is, so that Try again is always within reach) */
static BOOL platform_offer_earlier;

void platform_offer_renderer(const char *failed_name, const char *failed_word, int earlier)
{
	pthread_mutex_lock(&platform_message_lock);
	platform_offer_earlier = earlier != 0;
	snprintf(platform_offer_failed_name, sizeof(platform_offer_failed_name), "%s", failed_name);
	snprintf(platform_offer_failed_word, sizeof(platform_offer_failed_word), "%s", failed_word);
	platform_opengl_offer_pending = TRUE;
	pthread_mutex_unlock(&platform_message_lock);
}

static void platform_opengl_offer(void)
{
	enum { _answer_none = 0, _answer_switch, _answer_try_again };
	static const SDL_MessageBoxButtonData buttons[] = {
		{ SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, _answer_switch, "Switch" },
		{ SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, _answer_none, "Not now" },
		{ 0, _answer_try_again, "Try again" },
	};
	SDL_MessageBoxData question = { SDL_MESSAGEBOX_INFORMATION, NULL, "Fractum Halo: renderer", NULL, 3, buttons,
		NULL };
	char failed[32], word[16], message[512];
	const char *name = "OpenGL", *setting = "gl";
	BOOL pending, earlier;
	int answer = _answer_none;
	pthread_mutex_lock(&platform_message_lock);
	pending = platform_opengl_offer_pending;
	platform_opengl_offer_pending = FALSE;
	snprintf(failed, sizeof(failed), "%s", platform_offer_failed_name[0] ? platform_offer_failed_name : "Vulkan");
	snprintf(word, sizeof(word), "%s", platform_offer_failed_word[0] ? platform_offer_failed_word : "vulkan");
	earlier = platform_offer_earlier;
	pthread_mutex_unlock(&platform_message_lock);
	if (!pending)
		return;
#ifdef HALO_ANDROID
	name = "OpenGL ES";
#endif
#ifdef HALO_BGFX
	/* (what draws now: a bgfx backend in the failed one's place, or the
	OpenGL path when none started) */
	if (xgpu_bgfx)
		xgpu_bgfx_backend_now(&name, &setting);
#endif
	if (platform_run_is_quiet())
	{
		platform_log("bgfx: %s for this start; display.renderer stays as it is (no one to ask)", name);
		return;
	}
	/* (bgfx's OpenGL, "bgfx-gl", is on the RENDERER row too: Switch keeps
	it, and the question stops) */
	snprintf(message, sizeof(message), "%s didn't start %s. Fractum Halo is using %s.\n\n"
		"Switch to %s for good, or try %s again at the next start? You can change it later on the RENDERER row "
		"of the display settings.", failed, earlier ? "at an earlier start" : "last time", name, name, failed);
	question.message = message;
#ifdef HALO_ANDROID
	if (!SDL_ShowMessageBox(&question, &answer))
		answer = _answer_none;
#else
	{
		/* (a box cannot show above a fullscreen game) */
		BOOL fullscreen = platform_window_fullscreen();

		question.window = platform_window;
		if (fullscreen)
			platform_window_set_fullscreen(FALSE);
		if (!SDL_ShowMessageBox(&question, &answer))
			answer = _answer_none;
		if (fullscreen)
			platform_window_set_fullscreen(TRUE);
	}
#endif
	if (answer == _answer_switch)
	{
		config_write("display.renderer", setting);
		platform_log("bgfx: the player switched to %s for good (display.renderer = \"%s\")", name, setting);
	}
#ifdef HALO_BGFX
	else if (answer == _answer_try_again)
	{
		platform_log("bgfx: the player asked to try %s again", failed);
		xgpu_bgfx_try_again(word);
	}
#endif
	else
		platform_log("bgfx: the player kept their renderer setting; %s stays left out, and is asked about again "
			"at the next start, until it is tried again or a renderer is picked on the RENDERER row", failed);
}

/* ---------- events */

/* quits as closing the window does, when the events are next read (the
menus' Quit: port/linux/game/menu_functions.c). Android's build has no
SDL_PushEvent (port/android/host_imports.list), so there the next read of
the events quits; the game's process ends, and Android starts it from its
launcher the next time */
#ifdef HALO_ANDROID
static BOOL android_quit_requested;
#endif
#ifdef __APPLE__
/* the menus asked to quit (platform_request_quit), not Command-Q */
static BOOL quit_requested;

/* the game's console (source/interface/terminal.c) */
void terminal_printf(const void *color, const char *format, ...);

/* a line in the game's console and the log */
static void platform_quit_notice(const char *text)
{
	platform_log("%s", text);
	terminal_printf(NULL, "%s", text);
}
#endif

void platform_request_quit(void)
{
#ifdef HALO_ANDROID
	android_quit_requested = TRUE;
#else
	SDL_Event event;

#ifdef __APPLE__
	quit_requested = TRUE;
#endif
	memset(&event, 0, sizeof(event));
	event.type = SDL_EVENT_QUIT;
	SDL_PushEvent(&event);
#endif
}

#if !defined(HALO_ANDROID) || defined(HALO_BROWSER)
/* (under input_lock, on the event thread) the scoreboard's pointer on: the
mouse freed, at the middle of the window's bottom edge (below the players'
names, where a click picks no one), and nothing held for the triggers */
#define SCOREBOARD_POINTER_START_HEIGHT 0.97f
static void scoreboard_pointer_start(void)
{
	int width, height;

	scoreboard_pointer_active = TRUE;
	memset(&scoreboard_pointer, 0, sizeof(scoreboard_pointer));
	memset(input_state.mouse_buttons, 0, sizeof(input_state.mouse_buttons));
	memset(mouse_buttons_pressed, 0, sizeof(mouse_buttons_pressed));
	input_state.mouse_dx = input_state.mouse_dy = 0.0f;
	platform_mouse_capture(FALSE);
	SDL_GetWindowSize(platform_window, &width, &height);
	SDL_WarpMouseInWindow(platform_window, width * 0.5f, height * SCOREBOARD_POINTER_START_HEIGHT);
	scoreboard_pointer.x = width * 0.5f;
	scoreboard_pointer.y = height * SCOREBOARD_POINTER_START_HEIGHT;
}

/* ... off: the mouse the aim's again (unless freed: F12, or the menus) */
static void scoreboard_pointer_stop(void)
{
	if (!scoreboard_pointer_active)
		return;
	scoreboard_pointer_active = FALSE;
	memset(&scoreboard_pointer, 0, sizeof(scoreboard_pointer));
	platform_mouse_capture(!input_state.mouse_released && !input_state.ui_pointer);
}

BOOL platform_scoreboard_pointer(BOOL offered, struct platform_ui_pointer *pointer)
{
	BOOL active;

	pthread_mutex_lock(&input_lock);
	scoreboard_pointer_offered = offered;
	active = scoreboard_pointer_active && offered;
	*pointer = scoreboard_pointer;
	scoreboard_pointer.moved = FALSE;
	scoreboard_pointer.left_clicks = 0;
	scoreboard_pointer.right_clicks = 0;
	scoreboard_pointer.wheel_steps = 0;
	pthread_mutex_unlock(&input_lock);
	return active;
}
#endif

void platform_scoreboard_scroll(int open, long *notches, long *pages)
{
	Uint64 now = SDL_GetTicks();

	pthread_mutex_lock(&input_lock);
	if (!open || now >= scoreboard_open_until_ms)
	{
		scoreboard_wheel = 0.0f;
		scoreboard_notches = 0;
		scoreboard_pages = 0;
	}
	scoreboard_open_until_ms = open ? now + SCOREBOARD_OPEN_MS : 0;
#if !defined(HALO_ANDROID) || defined(HALO_BROWSER)
	if (!open)
		scoreboard_pointer_offered = FALSE;
#endif
	if (notches)
		*notches = scoreboard_notches;
	if (pages)
		*pages = scoreboard_pages;
	scoreboard_notches = 0;
	scoreboard_pages = 0;
	pthread_mutex_unlock(&input_lock);
}

void platform_screenshot_request(void)
{
	pthread_mutex_lock(&input_lock);
	screenshot_requested = TRUE;
	pthread_mutex_unlock(&input_lock);
}

BOOL platform_screenshot_take_request(void)
{
	BOOL requested;

	pthread_mutex_lock(&input_lock);
	requested = screenshot_requested;
	screenshot_requested = FALSE;
	pthread_mutex_unlock(&input_lock);
	return requested;
}

/* debug.exit_after (seconds) ends the game that long after the window
opens (without one, after the first frame), as closing it does
(tools/pgo_train.py, net_compare.py) */
static void exit_after_check(void)
{
	static Uint64 exit_ticks = (Uint64)-1;

	if (exit_ticks == (Uint64)-1)
	{
		double seconds = config_real("debug.exit_after");

		exit_ticks = seconds > 0.0 ? SDL_GetTicks() + (Uint64)(seconds * 1000.0) : 0;
	}
	if (exit_ticks && SDL_GetTicks() >= exit_ticks)
	{
		platform_log("exiting after debug.exit_after");
		exit(EXIT_SUCCESS);
	}
}

/* the events without a window (debug.null_renderer, or no display): on the
thread that first asks (the game's, as its frames end), debug.exit_after, a
request to quit (SIGINT and SIGTERM, which SDL makes quit events: else the
game would not stop for them), and the updater's question if
debug.update_answer answers it (a dialog with no game window to stand
over is never shown); the other events are of no window, and dropped */
static void platform_pump_events_headless(void)
{
	static SDL_ThreadID thread;
	SDL_Event event;

	if (!thread)
		thread = SDL_GetCurrentThreadID();
	if (SDL_GetCurrentThreadID() != thread)
		return;
	/* (a dedicated server stops itself: server_director.c) */
	if (!halo_server_mode())
		exit_after_check();
#ifndef HALO_ANDROID
	if (config_string("debug.update_answer")[0])
		updater_poll(NULL);
#endif
	while (SDL_PollEvent(&event))
	{
		if (event.type == SDL_EVENT_QUIT)
		{
			platform_log("asked to quit (no window)");
			exit(EXIT_SUCCESS);
		}
	}
}

#ifdef HALO_CONSOLE_PERFORMANCE_MODE
/* the port's: performance mode's passes left out, and its switch read
(halo_console_features.h) */
void console_performance_update(void);
#endif

/* whether this is the thread that has the window and its events (the
halt screen draws only there: halt_screen.c) */
int platform_on_event_thread(void)
{
	return platform_window && SDL_GetCurrentThreadID() == platform_event_thread;
}

void platform_pump_events(void)
{
	SDL_Event event;
#ifdef HALO_WINDOWS
	/* the commit can clear the composition before its key is delivered */
	BOOL chat_was_composing = chat_ime_composition[0] != 0;
#endif
	static BOOL looked_at_clipboard;
	BOOL look_at_clipboard = !looked_at_clipboard;
#if !defined(HALO_ANDROID) && !defined(HALO_WEB)
	BOOL mouse_needs_warp = FALSE;
#endif
	static int null_renderer = -1;

	platform_text_follow();

#ifdef HALO_CONSOLE_PERFORMANCE_MODE
	console_performance_update();
#endif

#ifdef HALO_GAME_BROWSER
	/* the dedicated server has no window, but stops as asked (SIGTERM or
	SIGINT: SDL's quit event), as a service is stopped */
	if (!platform_window && browser_headless())
	{
		SDL_PumpEvents();
		if (SDL_PeepEvents(&event, 1, SDL_GETEVENT, SDL_EVENT_QUIT, SDL_EVENT_QUIT) > 0)
		{
			platform_log("dedicated server: stopping");
			exit(EXIT_SUCCESS);
		}
		return;
	}
#endif
	if (!platform_window)
	{
		if (null_renderer < 0)
			null_renderer = config_boolean("debug.null_renderer") ? 1 : 0;
		if (platform_sdl_started && (null_renderer || platform_video_tried))
			platform_pump_events_headless();
		return;
	}
	if (SDL_GetCurrentThreadID() != platform_event_thread)
		return;
#if !defined(_WIN32) && !defined(HALO_ANDROID)
	/* (the game isn't stuck: quit_watchdog) */
	quit_watchdog_beat();
#endif
	exit_after_check();
#ifdef HALO_ANDROID
	if (android_quit_requested)
	{
		platform_log("quit from the menus");
		exit(EXIT_SUCCESS);
	}
#endif
	platform_show_pending_message();
	platform_opengl_offer();
	platform_url_requests();
#ifdef HALO_GAME_BROWSER
	platform_game_list_requests();
#endif
#if !defined(HALO_ANDROID) && !defined(HALO_GLES)
	menu_cursor_fit();
#endif
#ifndef HALO_ANDROID
	updater_poll(platform_window);
	/* (Settings > Audio's output device, as it changes: dsound_sdl.c) */
	dsound_sdl_output_device_check();
#endif
	screen_keyboard_update();
	map_torrents_poll();
	pthread_mutex_lock(&input_lock);
#if !defined(HALO_ANDROID) || defined(HALO_BROWSER)
	/* (the scoreboard closed, or no longer offering it: the pointer goes) */
	if (scoreboard_pointer_active && (SDL_GetTicks() >= scoreboard_open_until_ms || !scoreboard_pointer_offered ||
		input_state.ui_pointer))
	{
		scoreboard_pointer_stop();
	}
#endif
	gamepad_pumps++;
	while (SDL_PollEvent(&event))
	{
#ifdef PLATFORM_REFRESH_RATE_KNOWN
		/* (the refresh rate read again: frame_interval_ns) */
		if (event.type == SDL_EVENT_WINDOW_DISPLAY_CHANGED ||
			event.type == SDL_EVENT_DISPLAY_CURRENT_MODE_CHANGED ||
			event.type == SDL_EVENT_DISPLAY_ADDED || event.type == SDL_EVENT_DISPLAY_REMOVED)
		{
			platform_refresh_rate_forget();
		}
#endif
		switch (event.type)
		{
#ifdef HALO_WINDOWS
		case SDL_EVENT_TEXT_EDITING:
			if (chat_ime_active && event.edit.windowID == SDL_GetWindowID(platform_window))
			{
				SDL_strlcpy(chat_ime_composition, event.edit.text ? event.edit.text : "", sizeof(chat_ime_composition));
				chat_was_composing |= chat_ime_composition[0] != 0;
			}
			break;
		case SDL_EVENT_TEXT_INPUT:
			if (chat_ime_active && event.text.windowID == SDL_GetWindowID(platform_window))
				chat_ime_queue_event(_chat_ime_text, event.text.text);
			else
				platform_text_event(event.text.text);
			break;
#else
		case SDL_EVENT_TEXT_INPUT:
			platform_text_event(event.text.text);
			break;
#endif
#ifdef __APPLE__
		/* the window's close button quits at once; Command-W (the Window
		menu's Close, while W moves the player forward) does nothing */
		case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
			if (SDL_GetModState() & SDL_KMOD_GUI)
			{
				platform_quit_notice("Press Command-Q twice to quit");
				break;
			}
			pthread_mutex_unlock(&input_lock);
			platform_exit_window_closed();
#endif
		case SDL_EVENT_QUIT:
#ifdef __APPLE__
			/* Command-Q quits on a second press within two seconds (Q is the
			flashlight); the menus' Quit, the Dock's and logging out quit at
			once */
			if (!quit_requested && (SDL_GetModState() & SDL_KMOD_GUI))
			{
				static Uint64 first_quit;
				Uint64 now = SDL_GetTicks();

				if (!first_quit || now - first_quit > 2000)
				{
					first_quit = now;
					platform_quit_notice("Press Command-Q again to quit");
					break;
				}
			}
#endif
			pthread_mutex_unlock(&input_lock);
			platform_exit_window_closed();
		case SDL_EVENT_KEY_DOWN:
		case SDL_EVENT_KEY_UP:
			if (event.key.scancode < SDL_SCANCODE_COUNT)
			{
				input_state.keys[event.key.scancode] = event.key.down;
				if (event.key.down)
					keys_pressed[event.key.scancode] = 1;
			}
			if (event.key.down && !event.key.repeat &&
				(event.key.scancode < SDL_SCANCODE_LCTRL || event.key.scancode > SDL_SCANCODE_RGUI))
			{
				movie_skip_presses++;
			}
			if (binding_capture == _binding_capture_waiting && event.key.down && !event.key.repeat &&
				event.key.scancode != SDL_SCANCODE_F11 && event.key.scancode != SDL_SCANCODE_F12)
			{
				binding_capture = _binding_capture_taken;
				binding_taken_ms = SDL_GetTicks();
				binding_capture_result = event.key.scancode == SDL_SCANCODE_ESCAPE ? 3 :
					event.key.scancode == SDL_SCANCODE_DELETE ? 2 : 1;
				binding_captured_input = event.key.scancode;
				break;
			}
#ifdef HALO_WINDOWS
			if (chat_ime_active && event.key.down && chat_ime_key(&event.key, chat_was_composing))
				break;
#endif
			queue_keystroke(&event.key);
			if (SDL_GetTicks() < scoreboard_open_until_ms && event.key.down &&
				(event.key.scancode == SDL_SCANCODE_PAGEUP || event.key.scancode == SDL_SCANCODE_PAGEDOWN))
			{
				scoreboard_pages += event.key.scancode == SDL_SCANCODE_PAGEDOWN ? 1 : -1;
			}
			/* F12 releases or recaptures the mouse */
			if (event.key.down && !event.key.repeat && event.key.scancode == SDL_SCANCODE_F12)
			{
				input_state.mouse_released = !input_state.mouse_released;
				platform_mouse_capture(!input_state.mouse_released && !input_state.ui_pointer);
				/* (the pointer shows while released, hidden again in play) */
				show_pointer(input_state.mouse_released || input_state.ui_pointer);
			}
		#if !defined(HALO_ANDROID) || defined(HALO_BROWSER)
			/* F11 switches between fullscreen and the window (SDL keeps the
			window's size and place while fullscreen) */
			if (event.key.down && !event.key.repeat && event.key.scancode == SDL_SCANCODE_F11)
			{
			#ifdef HALO_BROWSER
				SDL_SetWindowFullscreen(platform_window,
					(SDL_GetWindowFlags(platform_window) & SDL_WINDOW_FULLSCREEN) ? false : true);
			#else
				platform_window_set_fullscreen(!platform_window_fullscreen());
			#endif
			}
#endif
			break;
		case SDL_EVENT_MOUSE_MOTION:
		#if !defined(HALO_ANDROID) || defined(HALO_BROWSER)
#ifndef HALO_GLES
			/* (not the warps: to the middle as a menu opens, and back to
			where the mouse is held without relative mode) */
			if (input_state.ui_pointer ? event.motion.x != ui_pointer.x || event.motion.y != ui_pointer.y :
				!mouse_warp_capture || (int)event.motion.x != mouse_warp_x || (int)event.motion.y != mouse_warp_y)
				menu_cursor_mouse_used(input_state.ui_pointer);
#endif
			if (scoreboard_pointer_active)
			{
				scoreboard_pointer.x = event.motion.x;
				scoreboard_pointer.y = event.motion.y;
				scoreboard_pointer.moved = TRUE;
				break;
			}
			/* in the menus the mouse moves the pointer, not the view */
			if (input_state.ui_pointer)
			{
				BOOL warp = ui_pointer_warp_pending && event.motion.x > ui_pointer_warp_x - 1.0f &&
					event.motion.x < ui_pointer_warp_x + 1.0f && event.motion.y > ui_pointer_warp_y - 1.0f &&
					event.motion.y < ui_pointer_warp_y + 1.0f;

				ui_pointer_warp_pending = FALSE;
				ui_pointer.x = event.motion.x;
				ui_pointer.y = event.motion.y;
				if (!warp)
					ui_pointer.moved = TRUE;
				break;
			}
#if !defined(HALO_ANDROID) && !defined(HALO_WEB)
			if (mouse_warp_capture)
			{
				if ((int)event.motion.x == mouse_warp_x && (int)event.motion.y == mouse_warp_y)
					break;
				mouse_needs_warp = TRUE;
			}
#endif
#endif
			input_state.mouse_dx += event.motion.xrel;
			input_state.mouse_dy += event.motion.yrel;
			break;
		case SDL_EVENT_MOUSE_BUTTON_DOWN:
		case SDL_EVENT_MOUSE_BUTTON_UP:
#if !defined(HALO_ANDROID) && !defined(HALO_GLES)
			if (event.button.down)
				menu_cursor_mouse_used(input_state.ui_pointer);
#endif
			if (event.button.down)
				movie_skip_presses++;
			if (event.button.button < 32)
			{
				if (event.button.down)
					mouse_buttons_down |= 1u << event.button.button;
				else
					mouse_buttons_down &= ~(1u << event.button.button);
			}
			if (binding_capture == _binding_capture_waiting && event.button.down &&
				event.button.button < PLATFORM_MOUSE_BUTTON_COUNT)
			{
				binding_capture = _binding_capture_taken;
				binding_taken_ms = SDL_GetTicks();
				binding_capture_result = 1;
				binding_captured_input = INPUT_MOUSE + event.button.button;
				break;
			}
#if !defined(HALO_ANDROID) || defined(HALO_BROWSER)
			/* the open scoreboard's pointer: a right click frees it (and
			fires nothing), and another takes it back; its clicks pick */
			if (!input_state.ui_pointer && SDL_GetTicks() < scoreboard_open_until_ms && scoreboard_pointer_offered &&
				(scoreboard_pointer_active || (event.button.down && event.button.button == SDL_BUTTON_RIGHT)))
			{
				if (event.button.down && event.button.button == SDL_BUTTON_RIGHT)
				{
					if (scoreboard_pointer_active)
						scoreboard_pointer_stop();
					else
						scoreboard_pointer_start();
				}
				else if (event.button.down && event.button.button == SDL_BUTTON_LEFT)
				{
					scoreboard_pointer.left_clicks++;
					scoreboard_pointer.click_x = event.button.x;
					scoreboard_pointer.click_y = event.button.y;
				}
				break;
			}
			/* clicks in the menus go to the pointer; a button held down
			when the menu closes stays up until pressed again, so the click
			that resumes the game does not also fire */
			if (input_state.ui_pointer)
			{
				if (event.button.down && event.button.button == SDL_BUTTON_LEFT)
				{
					ui_pointer.left_clicks++;
					ui_pointer.click_x = event.button.x;
					ui_pointer.click_y = event.button.y;
				}
				else if (event.button.down && event.button.button == SDL_BUTTON_RIGHT)
				{
					ui_pointer.right_clicks++;
				}
				break;
			}
#endif
			if (event.button.button < PLATFORM_MOUSE_BUTTON_COUNT)
			{
				input_state.mouse_buttons[event.button.button] = event.button.down;
				if (event.button.down)
					mouse_buttons_pressed[event.button.button] = 1;
			}
			break;
		case SDL_EVENT_MOUSE_WHEEL:
			if (binding_capture == _binding_capture_waiting && event.wheel.y != 0.0f)
			{
				binding_capture = _binding_capture_taken;
				binding_taken_ms = SDL_GetTicks();
				binding_capture_result = 1;
				binding_captured_input = event.wheel.y > 0.0f ? INPUT_WHEEL_UP : INPUT_WHEEL_DOWN;
				break;
			}
			if (SDL_GetTicks() < scoreboard_open_until_ms)
			{
				/* whole notches, up (away) scrolling up */
				scoreboard_wheel -= event.wheel.y;
				while (scoreboard_wheel >= 1.0f)
				{
					scoreboard_notches++;
					scoreboard_wheel -= 1.0f;
				}
				while (scoreboard_wheel <= -1.0f)
				{
					scoreboard_notches--;
					scoreboard_wheel += 1.0f;
				}
				break;
			}
#if !defined(HALO_ANDROID) || defined(HALO_BROWSER)
			if (input_state.ui_pointer)
			{
				/* whole notches: smooth-scrolling wheels send fractions */
				ui_pointer_wheel += event.wheel.y;
				while (ui_pointer_wheel >= 1.0f)
				{
					ui_pointer.wheel_steps++;
					ui_pointer_wheel -= 1.0f;
				}
				while (ui_pointer_wheel <= -1.0f)
				{
					ui_pointer.wheel_steps--;
					ui_pointer_wheel += 1.0f;
				}
				break;
			}
#endif
			input_state.mouse_wheel += event.wheel.y;
			break;
		case SDL_EVENT_WINDOW_FOCUS_LOST:
#ifdef HALO_WINDOWS
			chat_ime_count = 0;
			chat_ime_composition[0] = 0;
#endif
			memset(input_state.keys, 0, sizeof(input_state.keys));
			memset(input_state.mouse_buttons, 0, sizeof(input_state.mouse_buttons));
			memset(mouse_buttons_pressed, 0, sizeof(mouse_buttons_pressed));
			gamepad_presses_clear();
			input_state.focused = FALSE;
			window_unfocused = TRUE;
			/* (the scoreboard's pointer goes; the mouse is taken back for
			the aim as the window has the focus again) */
			scoreboard_pointer_active = FALSE;
#if !defined(HALO_ANDROID) && !defined(HALO_WEB)
			if (mouse_warp_capture)
			{
				mouse_warp_capture = FALSE;
				SDL_SetWindowMouseGrab(platform_window, false);
				SDL_ShowCursor();
			}
#endif
#if defined(HALO_ANDROID) || defined(HALO_ANDROID32)
			touch_input_cancel();
#endif
			break;
		case SDL_EVENT_WINDOW_FOCUS_GAINED:
			input_state.focused = TRUE;
			window_unfocused = FALSE;
			look_at_clipboard = TRUE;
#if !defined(HALO_ANDROID) || defined(HALO_BROWSER)
			if (!input_state.mouse_released && !input_state.ui_pointer && !scoreboard_pointer_active)
				platform_mouse_capture(TRUE);
#endif
			break;
#if defined(HALO_ANDROID) || defined(HALO_ANDROID32)
		case SDL_EVENT_FINGER_DOWN:
		case SDL_EVENT_FINGER_MOTION:
		case SDL_EVENT_FINGER_UP:
		case SDL_EVENT_FINGER_CANCELED:
			if (event.type == SDL_EVENT_FINGER_DOWN)
				movie_skip_presses++;
			touch_input_event(event.type, &event.tfinger);
			break;
#endif
		/* (a tap counted until the controller's next reading) */
		case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
			gamepad_button_pressed(event.gbutton.which, event.gbutton.button);
#if !defined(HALO_ANDROID) && !defined(HALO_GLES)
			/* (this fork, OpenCE's: the menus' pointer goes with a controller) */
			menu_cursor_controller_used(input_state.ui_pointer);
#endif
			break;
		case SDL_EVENT_GAMEPAD_AXIS_MOTION:
			gamepad_trigger_moved(event.gaxis.which, event.gaxis.axis, event.gaxis.value);
#if !defined(HALO_ANDROID) && !defined(HALO_GLES)
			/* (past a stick's or trigger's rest, as gamepad_idle in
			xinput_sdl.c has it) */
			if (event.gaxis.value > 8000 || event.gaxis.value < -8000)
				menu_cursor_controller_used(input_state.ui_pointer);
#endif
			break;
#ifdef HALO_PORT_GYRO_SDL
		/* (gyro aim: only the pads whose sensors it turned on send these) */
		case SDL_EVENT_GAMEPAD_SENSOR_UPDATE:
			platform_gamepad_sensor(event.gsensor.which, event.gsensor.sensor, event.gsensor.data,
				event.gsensor.sensor_timestamp ? event.gsensor.sensor_timestamp : event.gsensor.timestamp);
			break;
#endif
		case SDL_EVENT_GAMEPAD_ADDED:
#if defined(HALO_ARM64_GUEST) && !defined(HALO_IOS)
			/* (the guest reaches SDL only through host_imports.list, which
			has no SDL_GetGamepadName) */
			SDL_OpenGamepad(event.gdevice.which);
#else
			{
				SDL_Gamepad *gamepad = SDL_OpenGamepad(event.gdevice.which);

				/* (which pads the game drives: under Steam Input, Steam's
				virtual ones, named for the controllers behind them; its
				kind, and the device SDL reads it through: on Linux, a
				hidraw node is SDL's own driver of the pad, an event node
				the kernel's; on Android, whether SDL reads it over USB
				itself, input.raw_hid, which only its own drivers give a
				path) */
				if (gamepad)
				{
					const char *name = SDL_GetGamepadName(gamepad);
					const char *type = SDL_GetGamepadStringForType(SDL_GetGamepadType(gamepad));
					const char *path = SDL_GetGamepadPath(gamepad);

#if defined(HALO_ANDROID) && !defined(HALO_IOS)
					platform_log("gamepad: %s (%04x:%04x, %s)", name ? name : "(unnamed)",
						SDL_GetGamepadVendor(gamepad), SDL_GetGamepadProduct(gamepad),
						path ? "USB, SDL's driver" : "Android's input");
					(void)type;
#else
					platform_log("gamepad: %s (%s%s%s)", name ? name : "(unnamed)", type ? type : "unknown",
						path ? ", " : "", path ? path : "");
#endif
				}
			}
#endif
			break;
		case SDL_EVENT_GAMEPAD_REMOVED:
			/* (SDL keeps a gamepad open until it is closed, even once the
			controller has gone) */
			{
				SDL_Gamepad *gamepad = SDL_GetGamepadFromID(event.gdevice.which);

				gamepad_presses_forget(event.gdevice.which);
				/* (a DualSense's triggers let go first) */
				dualsense_removed(gamepad);
				if (gamepad)
					SDL_CloseGamepad(gamepad);
			}
			break;
#ifdef __APPLE__
		case SDL_EVENT_DROP_FILE:
		case SDL_EVENT_DROP_TEXT:
			/* macOS hands an opened halo:// link (an invite) to the running
			application, which SDL reports as a dropped file; elsewhere it
			arrives on the command line (p2p_hand_off_invite) */
			if (event.drop.data && !strncmp(event.drop.data, "halo://", 7))
			{
				/* (a player key's link is a secret: never in the log) */
				if (!SDL_strncasecmp(event.drop.data, "halo://key/", 11))
					platform_log("Internet play: opened a player key link");
				else
				{
					char shown[128];

					platform_log("Internet play: opened %s",
						p2p_invite_log_text(event.drop.data, shown, sizeof(shown)));
				}
				p2p_link_opened(event.drop.data, 0);
			}
			break;
#endif
		default:
			break;
		}
	}
#if !defined(HALO_ANDROID) && !defined(HALO_WEB)
	if (mouse_warp_capture && mouse_needs_warp && !input_state.ui_pointer &&
		!scoreboard_pointer_active && !input_state.mouse_released)
	{
		int width = 0, height = 0;

		SDL_GetWindowSize(platform_window, &width, &height);
		if (width > 0 && height > 0)
		{
			mouse_warp_x = width / 2;
			mouse_warp_y = height / 2;
			SDL_WarpMouseInWindow(platform_window, (float)mouse_warp_x, (float)mouse_warp_y);
		}
	}
#endif
	pthread_mutex_unlock(&input_lock);
	/* a DualSense's adaptive triggers, lightbar and player lights: what
	changed since the last frame (dualsense.c) */
	dualsense_frame();
	looked_at_clipboard = TRUE;
	#ifndef HALO_BROWSER
	platform_invite_clipboard(look_at_clipboard);
	#endif
}

void platform_menus_set_active(BOOL active)
{
	pthread_mutex_lock(&input_lock);
	input_state.menus = active;
	pthread_mutex_unlock(&input_lock);
}

void platform_binding_capture_begin(void)
{
	pthread_mutex_lock(&input_lock);
	binding_capture = _binding_capture_waiting;
	binding_settling = TRUE;
	binding_polled_ms = SDL_GetTicks();
	pthread_mutex_unlock(&input_lock);
}

void platform_binding_capture_cancel(void)
{
	pthread_mutex_lock(&input_lock);
	binding_capture = _binding_capture_idle;
	pthread_mutex_unlock(&input_lock);
}

int platform_binding_capture_poll(int *input)
{
	int result = 0;

	pthread_mutex_lock(&input_lock);
	binding_polled_ms = SDL_GetTicks();
	if (binding_capture == _binding_capture_taken)
	{
		result = binding_capture_result;
		*input = binding_captured_input;
		binding_capture = _binding_capture_idle;
	}
	pthread_mutex_unlock(&input_lock);
	return result;
}

/* A touch-only player needs the return action even after the controller
hint has faded. Android and the browser report hardware to the guest
(this fork's browser build is HALO_ANDROID too, with HALO_BROWSER: the
host's touch devices, as touch_input.c asks them) */
int platform_menu_has_touchscreen(void)
{
#ifdef HALO_ANDROID
	extern int host_touch_devices(void);
	return host_touch_devices() & 1;
#elif defined(HALO_WEB)
	extern int web_has_touchscreen(void);
	return web_has_touchscreen();
#else
	return menu_has_direct_touch;
#endif
}

#if (!defined(HALO_ANDROID) || defined(HALO_BROWSER)) && !defined(HALO_ANDROID32)
/* ---------- the menus' pointer */

/* While a menu is up the mouse is released, its pointer shows (centered when
the menu opens) and its motion, clicks and wheel go to the menus
(halo_ui_pointer_update, d3d8_gl.c) instead of the controller and the aim. */
void platform_ui_pointer_set_active(BOOL active)
{
	if (!platform_window || (active != FALSE) == (input_state.ui_pointer != FALSE))
		return;
	pthread_mutex_lock(&input_lock);
	input_state.ui_pointer = active;
	memset(&ui_pointer, 0, sizeof(ui_pointer));
	ui_pointer_wheel = 0.0f;
	input_state.mouse_dx = 0.0f;
	input_state.mouse_dy = 0.0f;
	input_state.mouse_wheel = 0.0f;
	memset(input_state.mouse_buttons, 0, sizeof(input_state.mouse_buttons));
	memset(mouse_buttons_pressed, 0, sizeof(mouse_buttons_pressed));
	pthread_mutex_unlock(&input_lock);
	platform_mouse_capture(!active && !input_state.mouse_released);
#ifndef HALO_GLES
	if (active && menu_cursor_controller)
		SDL_HideCursor();
#endif
	if (active)
	{
		int width, height;

#if !defined(HALO_WEB) && !defined(HALO_ANDROID)
		int count = 0, index;
		SDL_TouchID *devices = SDL_GetTouchDevices(&count);

		menu_has_direct_touch = FALSE;
		for (index = 0; devices && index < count; index++)
		{
			if (devices[index] != SDL_MOUSE_TOUCHID && SDL_GetTouchDeviceType(devices[index]) == SDL_TOUCH_DEVICE_DIRECT)
			{
				menu_has_direct_touch = TRUE;
				break;
			}
		}
		SDL_free(devices);
#endif
		SDL_GetWindowSize(platform_window, &width, &height);
		pthread_mutex_lock(&input_lock);
		ui_pointer_warp_pending = TRUE;
		ui_pointer_warp_x = width * 0.5f;
		ui_pointer_warp_y = height * 0.5f;
		pthread_mutex_unlock(&input_lock);
		SDL_WarpMouseInWindow(platform_window, width * 0.5f, height * 0.5f);
		show_pointer(TRUE);
		pthread_mutex_lock(&input_lock);
		ui_pointer.x = width * 0.5f;
		ui_pointer.y = height * 0.5f;
		pthread_mutex_unlock(&input_lock);
	}
	else
	{
		show_pointer(FALSE);
	}
}

/* debug.test_input's mouse (xinput_sdl.c): the event a mouse would send,
at a point of the window; button 0 moves, SDL_BUTTON_LEFT or _RIGHT clicks
(down and up), and wheel turns the wheel that many notches instead */
void platform_test_pointer_event(float x, float y, int button, int wheel)
{
	SDL_Event event;
	SDL_WindowID window = platform_window ? SDL_GetWindowID(platform_window) : 0;

	memset(&event, 0, sizeof(event));
	if (wheel)
	{
		event.type = SDL_EVENT_MOUSE_WHEEL;
		event.wheel.windowID = window;
		event.wheel.y = (float)wheel;
		event.wheel.integer_y = wheel;
		event.wheel.mouse_x = x;
		event.wheel.mouse_y = y;
		SDL_PushEvent(&event);
		return;
	}
	if (!button)
	{
		event.type = SDL_EVENT_MOUSE_MOTION;
		event.motion.windowID = window;
		event.motion.x = x;
		event.motion.y = y;
		SDL_PushEvent(&event);
		return;
	}
	event.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
	event.button.windowID = window;
	event.button.button = (Uint8)button;
	event.button.down = TRUE;
	event.button.clicks = 1;
	event.button.x = x;
	event.button.y = y;
	SDL_PushEvent(&event);
	event.type = SDL_EVENT_MOUSE_BUTTON_UP;
	event.button.down = FALSE;
	SDL_PushEvent(&event);
}

/* ... and one button only pressed (down) or let go of, at a point of the
window, so a test can drag between the two */
void platform_test_pointer_button(float x, float y, int button, int down)
{
	SDL_Event event;

	memset(&event, 0, sizeof(event));
	event.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
	event.button.windowID = platform_window ? SDL_GetWindowID(platform_window) : 0;
	event.button.button = (Uint8)button;
	event.button.down = down != 0;
	event.button.clicks = 1;
	event.button.x = x;
	event.button.y = y;
	SDL_PushEvent(&event);
}

/* what the pointer did since the last call; FALSE when it is not active */
BOOL platform_ui_pointer_read(struct platform_ui_pointer *pointer)
{
	BOOL active;

	pthread_mutex_lock(&input_lock);
	active = input_state.ui_pointer;
	*pointer = ui_pointer;
	pointer->left_down = (mouse_buttons_down >> SDL_BUTTON_LEFT) & 1u;
	ui_pointer.moved = FALSE;
	ui_pointer.left_clicks = 0;
	ui_pointer.right_clicks = 0;
	ui_pointer.wheel_steps = 0;
	pthread_mutex_unlock(&input_lock);
	return active;
}

void platform_video_window_size(int *width, int *height)
{
	SDL_GetWindowSize(platform_window, width, height);
}

#else
/* ---------- the menus' pointer (the touchscreen)

While a menu is up, taps and drags go to the menus (touch_input.c,
halo_ui_pointer_update in d3d8_gl.c). A physical mouse is captured while
playing, as on the desktop: Android's pointer hides and the mouse's relative
movement aims without stopping at the edge of the screen. A menu frees it, so
its pointer shows to click there; a release by F12 survives a trip through
the menus. SDL takes the capture back itself when the app has the focus
again (SDLActivity's onWindowFocusChanged). (OpenCE's #912) */
void platform_ui_pointer_set_active(BOOL active)
{
	BOOL changed;

	pthread_mutex_lock(&input_lock);
	changed = (active != FALSE) != (input_state.ui_pointer != FALSE);
	if (changed)
	{
		input_state.ui_pointer = active;
		touch_input_menu_set_active(active != FALSE);
	}
	pthread_mutex_unlock(&input_lock);
	if (changed)
		platform_mouse_capture(!active && !input_state.mouse_released);
}

BOOL platform_ui_pointer_read(struct platform_ui_pointer *pointer)
{
	BOOL active;

	pthread_mutex_lock(&input_lock);
	active = input_state.ui_pointer;
	touch_input_menu_read(pointer);
	pointer->left_down = FALSE;
	pthread_mutex_unlock(&input_lock);
	return active;
}

/* the window is its pixels on Android (no display scaling): touch_input.c
scales the fingers' 0..1 by the drawable's size */
void platform_video_window_size(int *width, int *height)
{
	platform_video_drawable_size(width, height);
}

#endif
#if !defined(HALO_ANDROID) || defined(HALO_BROWSER)
/* ---------- the system's on-screen keyboard */

/* A menu's text field is typed into (platform_text_field, xinput_sdl.c).
Where Steam's on-screen keyboard is there to bring up (in Big Picture and in
the Steam Deck's Game Mode, which ask for it with
SDL_ENABLE_STEAM_SCREEN_KEYBOARD), SDL's text input runs while the field is
typed into: the keyboard comes up with the field and goes with it, and what
it types arrives as keys. Elsewhere text input stays off, as before, so that
no input method takes the keys the field reads: a Wayland touch screen's
keyboard (text-input-v3) would type text events, which the field does not
read. */
static SDL_AtomicInt screen_keyboard_wanted;
/* (each field begun, which brings the keyboard up again: Steam does not say
when its keyboard goes, by its own Enter or closed by hand, so SDL holds it
to be up still; after a field ended and another begun in the same frame, as
the password screen's is after a wrong password, it would not come back) */
static SDL_AtomicInt screen_keyboard_requests;

void platform_screen_keyboard(BOOL show, BOOL password)
{
	SDL_SetAtomicInt(&screen_keyboard_wanted, !show ? 0 : password ? 2 : 1);
	if (show)
		SDL_AddAtomicInt(&screen_keyboard_requests, 1);
}

/* (on the window's thread, as SDL asks: platform_pump_events) */
static void screen_keyboard_update(void)
{
	/* (a keyboard shown again is closed first, as SDL opens none that it
	holds to be up, and opened a moment later: Steam takes each as a URL,
	steam://close/keyboard then steam://open/keyboard, which must not
	arrive the other way round) */
	enum { REOPEN_DELAY_MS = 500 };
	static int requests_handled;
	static Uint64 open_time;
	int requests = SDL_GetAtomicInt(&screen_keyboard_requests);
	int wanted = SDL_GetAtomicInt(&screen_keyboard_wanted);

	if (!platform_window)
		return;
#ifdef HALO_WINDOWS
	if (chat_ime_active)
		return;
#endif
	/* (a field of platform_text_input's runs the text input itself) */
	if (platform_text_on)
		return;
	if (!wanted)
	{
		open_time = 0;
		if (SDL_TextInputActive(platform_window))
			SDL_StopTextInput(platform_window);
		return;
	}
	if (requests != requests_handled)
	{
		requests_handled = requests;
		if (!SDL_HasScreenKeyboardSupport() ||
			!SDL_GetHintBoolean(SDL_HINT_ENABLE_STEAM_SCREEN_KEYBOARD, false))
		{
			return;
		}
		open_time = SDL_GetTicks();
		if (SDL_TextInputActive(platform_window))
		{
			SDL_StopTextInput(platform_window);
			open_time += REOPEN_DELAY_MS;
		}
	}
	if (open_time && SDL_GetTicks() >= open_time)
	{
		/* one line: the keyboard's Enter ends the field (and Steam's
		keyboard goes with it); a password's, for the keyboards that hide
		what is typed into one */
		SDL_PropertiesID properties = SDL_CreateProperties();

		open_time = 0;
		platform_log("text field: showing the on-screen keyboard");
		SDL_SetBooleanProperty(properties, SDL_PROP_TEXTINPUT_MULTILINE_BOOLEAN, false);
		SDL_SetNumberProperty(properties, SDL_PROP_TEXTINPUT_TYPE_NUMBER,
			wanted == 2 ? SDL_TEXTINPUT_TYPE_TEXT_PASSWORD_HIDDEN : SDL_TEXTINPUT_TYPE_TEXT);
		SDL_StartTextInputWithProperties(platform_window, properties);
		SDL_DestroyProperties(properties);
	}
}

#else
/* ---------- the system's on-screen keyboard (Android's)

While a name is typed, into the game's own keyboard (Change Name's:
platform_text_typing) or a menu's text field (the server's name:
platform_text_field, xinput_sdl.c), or a chat line begun on the touch
controls (halo_chat_system_keyboard), SDL's text input runs where the touch
controls would show (touch_input_screen_buttons), which brings up Android's
keyboard. What it types arrives as keys, as a Bluetooth or USB keyboard's
does: SDL's input connection makes a key press of each character from space
to '~' and of each backspace, and its Enter is the Return key, which ends the
typing as a keyboard's does. The game's own keyboard still takes taps where
Android's does not cover it. Android's keyboard goes as the typing ends;
closed by hand (back), it comes again with the next name begun, and a chat
line, which has no keyboard of the game's to fall back on, is let go
(platform_screen_keyboard_lost). (The guest's SDL has no atomics: the
compiler's.) */
static int screen_keyboard_wanted;
static int screen_keyboard_requests;
/* the request whose keyboard went without the game's asking, or never came
(no touch controls, or SDL's text input did not start); 0 for none */
static int screen_keyboard_lost;

#ifdef HALO_ARM64_GUEST
/* port/android/guest/runtime/guest_host.h: SDL's text input for the window,
started as the SDL_TextInputType given (one line, no autocorrection) or
stopped (-1); whether it runs, and whether it still does */
int host_sdl_text_input(unsigned int window, int type);
int host_sdl_text_input_active(unsigned int window);
#else
/* (port, this fork: the native apps', android64 and android32, have SDL
itself and no host: as port/android/host/host_sdl.c's, on the game's
window) */
static int host_sdl_text_input(unsigned int window, int type)
{
	SDL_PropertiesID properties;

	(void)window;
	if (!platform_window)
		return 0;
	if (type < 0)
	{
		SDL_StopTextInput(platform_window);
		return 0;
	}
	properties = SDL_CreateProperties();
	SDL_SetNumberProperty(properties, SDL_PROP_TEXTINPUT_TYPE_NUMBER, type);
	SDL_SetBooleanProperty(properties, SDL_PROP_TEXTINPUT_MULTILINE_BOOLEAN, false);
	SDL_SetBooleanProperty(properties, SDL_PROP_TEXTINPUT_AUTOCORRECT_BOOLEAN, false);
	SDL_StartTextInputWithProperties(platform_window, properties);
	SDL_DestroyProperties(properties);
	return SDL_TextInputActive(platform_window) ? 1 : 0;
}

/* (whether SDL's text input still runs: closed by hand, SDL stops it) */
static int host_sdl_text_input_active(unsigned int window)
{
	(void)window;
	return platform_window && SDL_TextInputActive(platform_window) ? 1 : 0;
}
#endif

void platform_screen_keyboard(BOOL show, BOOL password)
{
	__atomic_store_n(&screen_keyboard_wanted, !show ? 0 : password ? 2 : 1, __ATOMIC_SEQ_CST);
	if (show)
		__atomic_add_fetch(&screen_keyboard_requests, 1, __ATOMIC_SEQ_CST);
}

/* (the latest request's: one handled before it says nothing of it) */
BOOL platform_screen_keyboard_lost(void)
{
	int requests = __atomic_load_n(&screen_keyboard_requests, __ATOMIC_SEQ_CST);

	return requests != 0 && __atomic_load_n(&screen_keyboard_lost, __ATOMIC_SEQ_CST) == requests;
}

/* (on the window's thread: platform_pump_events) */
static void screen_keyboard_update(void)
{
	static int requests_handled;
	static BOOL started;
	unsigned int window = (unsigned int)(uintptr_t)platform_window;
	int requests = __atomic_load_n(&screen_keyboard_requests, __ATOMIC_SEQ_CST);
	int wanted = __atomic_load_n(&screen_keyboard_wanted, __ATOMIC_SEQ_CST);

	/* (a field of platform_text_input's runs the text input itself) */
	if (platform_text_on)
	{
		started = FALSE;
		return;
	}
	if (!wanted)
	{
		if (started)
			host_sdl_text_input(window, -1);
		started = FALSE;
		return;
	}
	if (requests == requests_handled)
	{
		/* (closed by hand: SDL stops its text input on back) */
		if (started && !host_sdl_text_input_active(window))
		{
			started = FALSE;
			__atomic_store_n(&screen_keyboard_lost, requests, __ATOMIC_SEQ_CST);
		}
		return;
	}
	requests_handled = requests;
	/* (stopped first: one closed by hand may be held by SDL to be up still,
	and not shown again) */
	if (started)
		host_sdl_text_input(window, -1);
	started = FALSE;
	if (touch_input_screen_buttons())
	{
		platform_log("text field: showing Android's keyboard");
		/* (a name's as a visible password, for the keyboards' sake: no
		suggestions, and no words held back while they are put together, so
		that each key arrives as it is typed; a password's hidden) */
		started = host_sdl_text_input(window,
			wanted == 2 ? SDL_TEXTINPUT_TYPE_TEXT_PASSWORD_HIDDEN : SDL_TEXTINPUT_TYPE_TEXT_PASSWORD_VISIBLE) != 0;
	}
	if (!started)
		__atomic_store_n(&screen_keyboard_lost, requests, __ATOMIC_SEQ_CST);
}

#endif
#ifdef _WIN32
/* (user32's and kernel32's: this file does without <windows.h>) */
__declspec(dllimport) void *__stdcall GetForegroundWindow(void);
__declspec(dllimport) unsigned long __stdcall GetWindowThreadProcessId(void *window, unsigned long *process);
__declspec(dllimport) unsigned long __stdcall GetCurrentProcessId(void);
#endif

/* port (this fork): whether the game's window has the focus now: SDL's
window flags, or on Windows the foreground window being one of this
process's (the game's, or an overlay's in it, as Steam's). The focus
events alone left a player in fullscreen with Steam Input with a dead
controller in the menus, the window in front: unfocused, the game drops
every gamepad's input (controller_remap_input) */
static BOOL platform_window_focused_now(void)
{
	if (!platform_window)
		return FALSE;
#ifdef HALO_ANDROID
	/* (the Android guest has neither of SDL's calls below, guest_sdl.c: the
	app's focus comes with its events alone, as before) */
	return FALSE;
#else
	if (SDL_GetWindowFlags(platform_window) & SDL_WINDOW_INPUT_FOCUS)
		return TRUE;
	/* (HALO_TEST_FOCUSED=1: always, for a test driving the menus with
	debug.test_gamepads where the window never gets the focus, a locked
	desktop's) */
	{
		char const *test = SDL_getenv("HALO_TEST_FOCUSED");

		if (test && test[0] == '1')
			return TRUE;
	}
#ifdef _WIN32
	{
		unsigned long process = 0;
		void *foreground = GetForegroundWindow();

		if (foreground && GetWindowThreadProcessId(foreground, &process) && process == GetCurrentProcessId())
			return TRUE;
	}
#endif
	return FALSE;
#endif
}

#ifdef HALO_LAUNCHER
/* port (this fork): the window's focus as it is now. The launcher
(launcher.c) reads the events before the game does, the window's first
focus among them, and without it the game took itself for unfocused */
void platform_input_focus_sync(void)
{
	BOOL focused = platform_window_focused_now();

	pthread_mutex_lock(&input_lock);
	input_state.focused = focused;
	pthread_mutex_unlock(&input_lock);
}
#endif

void platform_input_read(struct platform_input_state *state, BOOL consume_motion)
{
	pthread_mutex_lock(&input_lock);
	/* (unfocused by the events, but the window has the focus: a focus
	event missed or never sent; platform_window_focused_now) */
	if (!input_state.focused && platform_window_focused_now())
	{
		platform_log("input: the window has the focus, though no focus event said so");
		input_state.focused = TRUE;
	}
	*state = input_state;
	/* (rebinding: nothing reaches the controller until the input is taken
	and every key and button is up again) */
	if (binding_capture != _binding_capture_idle || binding_settling)
	{
		int scancode;
		BOOL held = mouse_buttons_down != 0;

		for (scancode = 0; scancode < SDL_SCANCODE_COUNT && !held; scancode++)
			held = input_state.keys[scancode] != 0;
		if (binding_capture == _binding_capture_taken && SDL_GetTicks() - binding_taken_ms > BINDING_UNCLAIMED_MS)
			binding_capture = _binding_capture_idle;
		if (binding_capture == _binding_capture_waiting && SDL_GetTicks() - binding_polled_ms > BINDING_ABANDONED_MS)
			binding_capture = _binding_capture_idle;
		if (binding_capture == _binding_capture_idle && !held)
			binding_settling = FALSE;
		memset(state->keys, 0, sizeof(state->keys));
		memset(state->mouse_buttons, 0, sizeof(state->mouse_buttons));
		memset(keys_pressed, 0, sizeof(keys_pressed));
		memset(mouse_buttons_pressed, 0, sizeof(mouse_buttons_pressed));
		state->mouse_wheel = 0.0f;
		/* (and the motion of the while, which would otherwise pile up for
		the aim) */
		state->mouse_dx = state->mouse_dy = 0.0f;
		if (consume_motion)
		{
			input_state.mouse_dx = input_state.mouse_dy = 0.0f;
			input_state.mouse_wheel = 0.0f;
		}
		pthread_mutex_unlock(&input_lock);
		return;
	}
	if (consume_motion)
	{
		int scancode;

		for (scancode = 0; scancode < SDL_SCANCODE_COUNT; scancode++)
		{
			state->keys[scancode] |= keys_pressed[scancode];
			keys_pressed[scancode] = 0;
		}
		for (scancode = 0; scancode < PLATFORM_MOUSE_BUTTON_COUNT; scancode++)
		{
			state->mouse_buttons[scancode] |= mouse_buttons_pressed[scancode];
			mouse_buttons_pressed[scancode] = 0;
		}
	}
	if (consume_motion)
	{
		input_state.mouse_dx = 0;
		input_state.mouse_dy = 0;
		input_state.mouse_wheel = 0;
	}
	pthread_mutex_unlock(&input_lock);
}

int platform_movie_skip_pressed(void)
{
	int pressed = movie_skip_presses != 0;

	movie_skip_presses = 0;
	return pressed;
}
