/*
SERVER_PLATFORM.C

The dedicated server's platform layer (server/README.md), in place of
sdl_platform.c: the same functions, for a program that has no window, no
display, no sound device and no player at the machine. The server build
(tools/server_build.py) links this instead of SDL.

What the game asks of a window it gets as from a game whose window is not
there yet: no video (d3d8_gl.c draws nothing), no input (server_input.c),
no clipboard, no message boxes (a message is logged). Stopping is SIGTERM's
or SIGINT's (a service stopped, Ctrl+C): the next frame's event pump ends
the program, which withdraws its game from the lists on the way out, as the
game's dedicated mode does on SDL's quit event. On Windows the same are
Ctrl+C, Ctrl+Break, the console window closed, and a service's Stop
(server_windows.c, which also installs the server as a service).

Before the game starts (a constructor, so nothing has been loaded yet), the
program checks what it was given: --version and --help answer and exit; a
run with neither HALO_DEDICATED (a playlist) nor HALO_PROBE (an invite) is
told how to start a server, unless its control panel is on (it then
starts for the panel's first-run setup, which chooses the playlist: one
included with the server until then); a data folder without maps, or a playlist that
cannot be read, is a clear error (exit status 1) instead of a server that
never hosts.
*/

#include "platform.h"
#include "sdl_platform.h"
#include "port_config.h"
#include "port_mods.h"
#include "posix.h"
#include "browser.h"
#include "p2p.h"
#include "halo_port_limits.h"
#include "delta.h"
#include "shared_bans.h"
#include "map_torrents.h"
#include "server_master.h"
#include "networks_game.h"
#include "server_control.h"
#include "../game/game_assets.h"

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#include <unistd.h>
#endif

/* (given for this file by the build, as for updater.c: tools/server_build.py) */
#ifndef HALO_VERSION
#define HALO_VERSION "dev"
#endif

/* SIGTERM or SIGINT arrived: the next pump stops the server */
static volatile sig_atomic_t stop_requested;

#ifdef _WIN32
/* server_windows.c's: plain types */
void server_windows_console_handlers(void (*stop)(void));
int server_windows_service_start(void (*stop)(void));
int server_windows_install_service(const char *name);
int server_windows_uninstall_service(const char *name);
#endif

/* ---------- start-up checks */

static void print_version(void)
{
	printf("%s, network version %d\n", build_identity(), delta_legacy_announce());
}

static void print_usage(FILE *stream)
{
	fprintf(stream,
		"Usage: HALO_DEDICATED=playlists/<name>.txt chupathingyce-server\n"
		"\n"
		"Hosts system link games from a playlist, listed on stats.chupathingy.org and in\n"
		"the in-game Server Browser. The data folder (HALO_DATA_ROOT, else the\n"
		"current folder or the program's) holds maps/ (ui.map and the multiplayer\n"
		"maps) and the playlist.\n"
		"\n"
		"Settings (environment variables):\n"
		"  HALO_DEDICATED                  the playlist, in the data folder (with the control\n"
		"                                  panel on, the panel's first-run setup chooses it)\n"
		"  HALO_DEDICATED_NAME             the server's name (15 characters at most)\n"
		"  HALO_DEDICATED_MINIMUM_PLAYERS  players a game waits for (1)\n"
		"  HALO_DEDICATED_MAXIMUM_PLAYERS  players a game takes (16)\n"
		"  HALO_DEDICATED_IDLE_LIMIT       minutes without a score that end a game (5; 0 never)\n"
		"  HALO_DEDICATED_PUBLIC           false: not listed in the in-game Server Browser\n"
		"  HALO_DEDICATED_COMMANDS         a file of commands in the data folder, run at start\n"
		"  HALO_DEDICATED_CONSOLE          true/false: commands on standard input (on in a terminal)\n"
		"  HALO_DEDICATED_CONTROL          the control panel's port or address (127.0.0.1:8080; off)\n"
		"  HALO_DATA_ROOT, HALO_SAVE_ROOT  the data folder, and where saves go\n"
		"\n"
		"HALO_PROBE=<invite> reads the game an invite leads to, prints it and exits.\n"
		"\n"
		"  --version       prints the version\n"
		"  --help          prints this\n"
		"  --keygen        makes the publisher key for OpenCE's master servers (publisher.key\n"
		"                  beside config.toml) and prints its public key\n"
		"  --sign <text>   prints the publisher key's signature of the text (an application's nonce)\n"
		"  --workshop-get <id>  downloads an MCC Workshop item once the server runs\n"
		"                  (link Steam first: sv_steam_link)\n"
#ifdef _WIN32
		"  --install-service [name]    makes a Windows service of this server, with the\n"
		"                              HALO_* settings set now (ChupathingyServer unless named)\n"
		"  --uninstall-service [name]  stops the service and takes it out\n"
#endif
		"\n"
		"More: server/README.md, https://github.com/ChupathingyCE/chupathingyce\n");
}

static BOOL readable(const char *path)
{
	FILE *file = fopen(path, "r");

	if (!file)
		return FALSE;
	fclose(file);
	return TRUE;
}

/* the playlist's path in the data folder (as dedicated.c reads it, d:\<name>) */
static void playlist_path(const char *playlist, char *path, unsigned long size)
{
	char xbox_path[512];
	char *cursor;

	snprintf(xbox_path, sizeof(xbox_path), "d:\\%s", playlist);
	for (cursor = xbox_path; *cursor; cursor++)
	{
		if (*cursor == '/')
			*cursor = '\\';
	}
	platform_translate_path(xbox_path, path, size);
}

/* the data folder and the playlist, before anything loads from them */
static void server_check_data(void)
{
	const char *root = platform_data_root();
	char path[1024];

	platform_translate_path("d:\\maps\\ui.map", path, sizeof(path));
	if (!readable(path))
	{
		fprintf(stderr,
			"chupathingyce-server: no maps: %s is missing.\n"
			"Put ui.map and the multiplayer maps in the data folder's maps folder (maps, or\n"
			GAME_ASSETS_SHOWN_XBOX "), or point HALO_DATA_ROOT at the folder that holds it\n"
			"(server/README.md).\n", path);
		platform_log("no maps: %s is missing", path);
		exit(EXIT_FAILURE);
	}
	if (browser_dedicated())
	{
		playlist_path(getenv("HALO_DEDICATED"), path, sizeof(path));
		if (!readable(path))
		{
			fprintf(stderr, "chupathingyce-server: cannot read the playlist %s (HALO_DEDICATED, in the data folder %s)\n",
				path, root);
			platform_log("cannot read the playlist %s", path);
			exit(EXIT_FAILURE);
		}
	}
}

/* the playlist a server started for the first-run setup hosts until its
owner chooses one (the setup's choice is kept, as sv_playlist_use's, while
HALO_DEDICATED is this): free_for_all.txt, else the first of the data
folder's playlists by name; 0 if there is none */
static int setup_playlist(char *playlist, unsigned long size)
{
	char folder[1024];
	char path[1024];
	char name[256];
	void *directory;

	playlist_path("playlists/free_for_all.txt", path, sizeof(path));
	if (readable(path))
	{
		snprintf(playlist, size, "playlists/free_for_all.txt");
		return 1;
	}
	playlist[0] = 0;
	playlist_path("playlists", folder, sizeof(folder));
	directory = posix_directory_open(folder);
	if (!directory)
		return 0;
	while (posix_directory_next(directory, name, sizeof(name)))
	{
		size_t length = strlen(name);
		char candidate[300];

		if (length < 5 || length > 200 || name[0] == '.' || strcmp(name + length - 4, ".txt"))
			continue;
		snprintf(candidate, sizeof(candidate), "playlists/%s", name);
		if (playlist[0] && strcmp(candidate, playlist) >= 0)
			continue;
		snprintf(path, sizeof(path), "%s/%s", folder, name);
		if (readable(path))
			snprintf(playlist, size, "%s", candidate);
	}
	posix_directory_close(directory);
	return playlist[0] != 0;
}

/* no playlist given, and the control panel on: the server starts for the
panel's first-run setup (1), else 0 */
static int setting_off(const char *value)
{
	static const char *const words[] = { "0", "false", "no", "off" };
	size_t word;

	for (word = 0; word < sizeof(words) / sizeof(words[0]); word++)
	{
		size_t index;

		for (index = 0; words[word][index] && (value[index] | 0x20) == words[word][index]; index++)
			;
		if (!words[word][index] && !value[index])
			return 1;
	}
	return 0;
}

static int start_for_setup(void)
{
	const char *control = server_control_setting();
	char playlist[300];

	if (!control[0] || setting_off(control))
	{
		return 0;
	}
	if (!setup_playlist(playlist, sizeof(playlist)))
	{
		fprintf(stderr, "\nNo playlist: HALO_DEDICATED is not set, and the data folder's playlists folder has none.\n"
			"Copy the server's playlists folder into the data folder.\n\n");
		return 0;
	}
#ifdef _WIN32
	{
		char variable[320];

		snprintf(variable, sizeof(variable), "HALO_DEDICATED=%s", playlist);
		_putenv(variable);
	}
#else
	setenv("HALO_DEDICATED", playlist, 1);
#endif
	server_control_setup_mode();
	printf("No playlist given (HALO_DEDICATED): the control panel's setup chooses one. Until then: %s\n", playlist);
	fflush(stdout);
	return 1;
}

static void stop_handler(int signal_number)
{
	(void)signal_number;
	stop_requested = 1;
}

#ifdef _WIN32
static void stop_now(void)
{
	stop_requested = 1;
}
#endif

/* after the Xbox address space is reserved (xbox_memory.c, priority 101),
before the game starts */
__attribute__((constructor(102)))
static void server_arguments(void)
{
#ifndef _WIN32
	struct sigaction action;
#else
	BOOL service = FALSE;
#endif
	char argument[256];
	int index;

	for (index = 1; posix_command_line_argument(index, argument, sizeof(argument)); index++)
	{
#ifdef _WIN32
		/* (Windows: the program started again as its own crash reporter,
		or to send the reports an earlier crash left, which
		port/windows/src/win32_crash.c's constructor does once this one
		returns, and then ends) */
		if (!strcmp(argument, "--crash-report") || !strcmp(argument, "--crash-upload"))
			return;
#endif
#ifdef _WIN32
		if (!strcmp(argument, "--install-service") || !strcmp(argument, "--uninstall-service"))
		{
			char name[128] = "";

			posix_command_line_argument(index + 1, name, sizeof(name));
			exit(!strcmp(argument, "--install-service") ? server_windows_install_service(name)
				: server_windows_uninstall_service(name));
		}
		if (!strcmp(argument, "--service"))
		{
			service = TRUE;
			continue;
		}
#endif
		/* (a Workshop item fetched once the server runs: sv_workshop_get's, by
		the environment the game's side reads, HALO_WORKSHOP_GET) */
		if (!strcmp(argument, "--workshop-get"))
		{
			char id[64] = "", list[1024];
			const char *before = getenv("HALO_WORKSHOP_GET");

			posix_command_line_argument(++index, id, sizeof(id));
			snprintf(list, sizeof(list), "%s%s%s", before ? before : "", before && before[0] ? "," : "", id);
#ifdef _WIN32
			_putenv_s("HALO_WORKSHOP_GET", list);
#else
			setenv("HALO_WORKSHOP_GET", list, 1);
#endif
			continue;
		}
		if (!strcmp(argument, "--version") || !strcmp(argument, "-v"))
		{
			print_version();
			exit(EXIT_SUCCESS);
		}
		if (!strcmp(argument, "--help") || !strcmp(argument, "-h"))
		{
			print_version();
			printf("\n");
			print_usage(stdout);
			exit(EXIT_SUCCESS);
		}
		/* port (this fork): the publisher key of OpenCE's master servers
		(server_master.c; server/docs/settings.md, "OpenCE's master servers"),
		as halo --server's --keygen and --sign */
		if (!strcmp(argument, "--keygen"))
			exit(server_master_keygen() ? EXIT_SUCCESS : EXIT_FAILURE);
		if (!strcmp(argument, "--sign"))
		{
			if (!posix_command_line_argument(index + 1, argument, sizeof(argument)))
			{
				fprintf(stderr, "chupathingyce-server: --sign needs the text to sign\n");
				exit(2);
			}
			exit(server_master_sign_text(argument) ? EXIT_SUCCESS : EXIT_FAILURE);
		}
		fprintf(stderr, "chupathingyce-server: unknown argument %s\n\n", argument);
		print_usage(stderr);
		exit(2);
	}
#ifdef _WIN32
	/* (the service manager answered first: it waits only so long) */
	if (service && !server_windows_service_start(stop_now))
		exit(2);
#endif
	/* (no sound to open: dsound_sdl.c's mixer runs on its own clock) */
#ifdef _WIN32
	if (!getenv("HALO_NO_AUDIO"))
		_putenv_s("HALO_NO_AUDIO", "1");
#else
	setenv("HALO_NO_AUDIO", "1", 0);
#endif
	if (!browser_dedicated() && !browser_probe() && !start_for_setup())
	{
		print_version();
		fprintf(stderr, "\nNo playlist: set HALO_DEDICATED to a playlist in the data folder.\n\n");
		print_usage(stderr);
		exit(2);
	}
	/* which server this is, first in its log (build_identity.c) */
	build_identity_log();
	server_check_data();
	/* (the legacy table: a newer one fetched meanwhile) */
	delta_legacy_start();
	/* (port, this fork: the ban lists of network.shared_bans, shared_bans.c) */
	shared_bans_start();
#ifdef HALO_DELTA_PEER_IDENTITY
	/* (the networks whose players' names are checked: networks_game.h) */
	networks_start();
#endif
#ifdef _WIN32
	/* Ctrl+C, Ctrl+Break and the window closed stop it at the next frame
	(Windows has no SIGPIPE: a closed connection's write fails) */
	server_windows_console_handlers(stop_now);
	(void)stop_handler;
#else
	/* a write to a connection the other end closed fails instead of ending
	the server (as sdl_platform.c); SIGTERM and SIGINT stop it at the next
	frame */
	signal(SIGPIPE, SIG_IGN);
	memset(&action, 0, sizeof(action));
	action.sa_handler = stop_handler;
	sigemptyset(&action.sa_mask);
	sigaction(SIGTERM, &action, NULL);
	sigaction(SIGINT, &action, NULL);
#endif
}

/* ---------- the platform layer's start (all done above) */

BOOL platform_sdl_initialize(void)
{
	return TRUE;
}

/* no disc image to offer: a server is given its maps */
BOOL platform_offer_game_data(char *destination, unsigned long size)
{
	(void)destination;
	(void)size;
	return FALSE;
}

/* nor a map's download (sdl_platform.c's, for a campaign map the game's
first start left out): a level a server lacks is its admin's to add */
BOOL platform_offer_missing_map(const char *name)
{
	(void)name;
	return FALSE;
}

int platform_missing_map_message(const char *name, char *text, int size)
{
	(void)name;
	(void)text;
	(void)size;
	return 0;
}

/* nor MCC's shared files (sdl_platform.c's): a server's admin installs them
(maps_mcc/_shared) */
BOOL platform_offer_mcc_shared(void)
{
	return FALSE;
}

int platform_mcc_shared_message(char *text, int size)
{
	(void)text;
	(void)size;
	return 0;
}

/* as sdl_platform.c's (display.interpolation, on unless set off): the game's
main loop then runs unthrottled by the Xbox's 60 Hz display, which with no
display to wait for would spin; the director paces it (dedicated.c) */
int halo_interpolation_enabled(void)
{
	static int enabled;
	static unsigned long read_at = (unsigned long)-1;

	if (read_at != config_changes())
	{
		read_at = config_changes();
		enabled = config_boolean("display.interpolation");
	}
	return enabled;
}

/* ---------- no window */

BOOL platform_screen_mode(long *width, long *height)
{
	(void)width;
	(void)height;
	return FALSE;
}

/* (Video Setup's lists: a server has no display) */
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

BOOL platform_video_initialize(unsigned long width, unsigned long height)
{
	(void)width;
	(void)height;
	return FALSE;
}

void platform_display_apply(void)
{
}

void platform_video_drawable_size(int *width, int *height)
{
	*width = 640;
	*height = 480;
}

void platform_video_window_size(int *width, int *height)
{
	*width = 640;
	*height = 480;
}

void platform_video_swap(void)
{
}

/* (display.hdr's: the server has no display, and no window) */
BOOL platform_video_hdr(float *sdr_white, float *headroom)
{
	*sdr_white = 1.0f;
	*headroom = 1.0f;
	return FALSE;
}

BOOL platform_video_float_window(void)
{
	return FALSE;
}

void platform_mouse_capture(BOOL capture)
{
	(void)capture;
}

/* (port, this fork: OpenCE's controller remapping asks for one,
port/linux/src/controller_remap_input.c; a server draws nothing) */
void platform_screenshot_request(void)
{
}

/* (port, this fork: what OpenCE's controller code, split screen's ADD
PLAYER, the chat's controller wheel and the debug camera ask of the input
layer, port/linux/src/xinput_sdl.c and sdl_platform.c, which this server
leaves out: no gamepad, keyboard or mouse here) */
void platform_binding_capture_cancel(void)
{
}

unsigned long halo_chat_pad_buttons_for_port(short port)
{
	(void)port;
	return 0;
}

int halo_chat_wheel_steps(void)
{
	return 0;
}

int halo_gamepad_count(void)
{
	return 0;
}

int halo_gamepad_last_used(void)
{
	return -1;
}

void halo_keyboard_alone_set(unsigned char alone)
{
	(void)alone;
}

unsigned char halo_keyboard_join_held(void)
{
	return 0;
}

unsigned char halo_keyboard_shares_gamepad(void)
{
	return 0;
}

void halo_virtual_gamepads_start(void)
{
}

#ifdef HALO_WINDOWS
#include "halo_keyboard.h"

/* (OpenCE's chat IME, sdl_platform.c's on Windows: a server has no window
and types no chat) */
int platform_chat_ime_set(int show)
{
	(void)show;
	return 0;
}

int platform_chat_ime_next(enum halo_chat_ime_action *action, char *text, int size)
{
	(void)action;
	(void)text;
	(void)size;
	return 0;
}

void platform_chat_ime_preview(char *text, int size)
{
	if (text && size > 0)
		text[0] = 0;
}
#endif

int halo_linux_debug_camera_input(int *middle, int *up, int *down, float *wheel)
{
	*middle = *up = *down = 0;
	*wheel = 0.0f;
	return 0;
}

/* (port_mods.c's, which a server leaves out: it plays no mod) */
int port_mods_file_xbox_channels(long file)
{
	(void)file;
	return 0;
}

/* ---------- no player at the machine */

BOOL platform_next_keystroke(struct platform_keystroke *keystroke)
{
	(void)keystroke;
	return FALSE;
}

int platform_clipboard_get(char *text, int size)
{
	if (size > 0)
		text[0] = 0;
	return 0;
}

void platform_clipboard_set(const char *text)
{
	(void)text;
}

/* (no invite to ask about: port/linux/game/invite_prompt.c) */
int platform_take_clipboard_invite(char *text, int size)
{
	if (size > 0)
		text[0] = 0;
	return 0;
}

void platform_show_message(const char *title, const char *message)
{
	platform_log("%s: %s", title, message);
}

/* (nobody to ask: as if the question could not be shown) */
int platform_ask(const char *title, const char *text, const char *const *labels, int count, int default_index)
{
	(void)labels;
	(void)count;
	(void)default_index;
	platform_log("%s: %s", title, text);
	return -1;
}

void platform_open_url(const char *url)
{
	(void)url;
}

void platform_request_quit(void)
{
	stop_requested = 1;
}

/* (the server plays no movies: bink_playback.c) */
int platform_movie_skip_pressed(void)
{
	return 0;
}

void platform_scoreboard_scroll(int open, long *notches, long *pages)
{
	(void)open;
	if (notches)
		*notches = 0;
	if (pages)
		*pages = 0;
}

void platform_menus_set_active(BOOL active)
{
	(void)active;
}

void platform_binding_capture_begin(void)
{
}

int platform_binding_capture_poll(int *input)
{
	(void)input;
	return 3;
}

void platform_ui_pointer_set_active(BOOL active)
{
	(void)active;
}

BOOL platform_ui_pointer_read(struct platform_ui_pointer *pointer)
{
	memset(pointer, 0, sizeof(*pointer));
	return FALSE;
}

void platform_input_read(struct platform_input_state *state, BOOL consume_motion)
{
	(void)consume_motion;
	memset(state, 0, sizeof(*state));
}

/* (sdl_platform.c's and xinput_sdl.c's, which the server leaves out: no
audio devices, no push to talk, no scoreboard pointer; here, not in
sdl_headless.c, as the Windows server links SDL itself) */
int platform_audio_devices(int recording, char (*names)[PLATFORM_AUDIO_DEVICE_NAME_SIZE], int maximum)
{
	(void)recording;
	(void)names;
	(void)maximum;
	return 0;
}

SDL_AudioDeviceID platform_audio_device(int recording, const char *name)
{
	(void)recording;
	(void)name;
	return 0;
}

int halo_push_to_talk_held(void)
{
	return 0;
}

BOOL platform_scoreboard_pointer(BOOL offered, struct platform_ui_pointer *pointer)
{
	(void)offered;
	(void)pointer;
	return FALSE;
}

/* ---------- events */

/* every frame (server_input.c's XInputGetState): stops as asked */
void platform_pump_events(void)
{
	if (stop_requested)
	{
		platform_log("dedicated server: stopping");
		exit(EXIT_SUCCESS);
	}
	/* port (this fork): the approved map list, which the server's map
	sharing offers by, kept up with its published copy (map_torrents.h; the
	server neither downloads nor seeds maps) */
	map_torrents_index_poll();
	/* port (this fork): the game on OpenCE's master servers too, with a
	publisher key (server_master.c: nothing without one), once the settings
	are read */
	{
		static int master_started;

		if (!master_started)
		{
			master_started = 1;
			server_master_start_host();
		}
	}
}

/* ---------- the version (updater.c's, which the server leaves out: it
updates as its deployment does, server/README.md) */

void updater_start(void)
{
}

const char *updater_version(void)
{
	return HALO_VERSION;
}

/* ---------- the mods (port_mods.c's, which the server leaves out)

A server plays no mods: a mod is one machine's own, and a host's mod sounds
would change how long its scripts and AI wait for dialogue for every player
of its games (docs/mods.md). The game's mods (port/linux/game/mods.c) find
none here, and play the maps' own tags. */

long port_mods_scan(void)
{
	return 0;
}

unsigned long port_mods_scans(void)
{
	return 0;
}

long port_mods_played(void)
{
	return 0;
}

long port_mods_file_find(const char *tag_file, const char *map_name)
{
	(void)tag_file;
	(void)map_name;
	return -1;
}

int port_mods_file_stamp(long file, unsigned long *size, unsigned long stamp[2])
{
	(void)file;
	(void)size;
	(void)stamp;
	return 0;
}

int port_mods_file_read(long file, unsigned long offset, void *buffer, unsigned long size)
{
	(void)file;
	(void)offset;
	(void)buffer;
	(void)size;
	return 0;
}

/* (no mods on a dedicated server: a mod's hi-res picture or flag team
textures, OpenCE's #918 and #910, none) */
long port_mods_file_sibling(long file, const char *extension)
{
	(void)file;
	(void)extension;
	return -1;
}

int port_mods_file_flag_team_permutations(long file)
{
	(void)file;
	return 0;
}

long port_mods_file_order(long file)
{
	(void)file;
	return -1;
}

const char *port_mods_file_mod(long file)
{
	(void)file;
	return "";
}

const char *port_mods_file_path(long file)
{
	(void)file;
	return "";
}

long port_mods_count(void)
{
	return 0;
}

const char *port_mods_folder(long index)
{
	(void)index;
	return "";
}

int port_mods_describe(long index, char *text, unsigned long size, const char *map_name)
{
	(void)index;
	(void)map_name;
	if (size > 0)
		text[0] = 0;
	return 0;
}

long port_mods_at(long position)
{
	(void)position;
	return -1;
}

const char *port_mods_name(long index)
{
	(void)index;
	return "";
}

int port_mods_on(long index)
{
	(void)index;
	return 0;
}

int port_mods_status(long index, char *text, unsigned long size)
{
	(void)index;
	if (size > 0)
		text[0] = 0;
	return _port_mod_fine;
}

int port_mods_details(long index, char *text, unsigned long size)
{
	(void)index;
	if (size > 0)
		text[0] = 0;
	return 0;
}

long port_mods_move(long position, long places)
{
	(void)places;
	return position;
}

void port_mods_turn(long index, int on)
{
	(void)index;
	(void)on;
}

int port_mods_save(void)
{
	return 0;
}

void port_mods_revert(void)
{
}

int port_mods_conflicts(char *text, unsigned long size)
{
	if (size > 0)
		text[0] = 0;
	return 0;
}

int port_mods_conflicting_names(char *text, unsigned long size)
{
	if (size > 0)
		text[0] = 0;
	return 0;
}

void port_mods_disable_conflicting(void)
{
}

void port_mods_startup(void)
{
}

/* whether people can join, for sv_status (server_commands.c): internet
play's port and UPnP, the NAT as the STUN servers saw it, and the game
list's listing. As JSON, an object's fields (no braces); else lines. Never
an address: only the port, and states */
int server_platform_reach(char *text, int size, int json)
{
	struct p2p_reach reach;
	int internet = 0;
	int listing, status = 0;
	const char *upnp, *nat, *listed;
	static const char *const listings[] = { "listed", "not_hosting", "private", "off", "no_list", "waiting", "failed" };

	if (size <= 0)
		return 0;
	text[0] = 0;
#ifdef HALO_GAME_BROWSER
	internet = p2p_hosting_reach(&reach);
	listing = browser_host_listing(&status);
#else
	memset(&reach, 0, sizeof(reach));
	listing = BROWSER_HOST_NO_LIST;
#endif
	upnp = !internet ? "off" : reach.upnp == P2P_UPNP_FORWARDED ? "forwarded" : !reach.upnp_allowed ? "off" :
		reach.upnp == P2P_UPNP_NO_ROUTER ? "no_router" : reach.upnp == P2P_UPNP_REFUSED ? "refused" : "not_asked";
	nat = !internet ? "off" : reach.strict ? "strict" : reach.stun_answers >= 2 || (reach.settled && reach.stun_answers) ?
		"open" : !reach.settled ? "checking" : "unknown";
	listed = listing >= 0 && listing < (int)(sizeof(listings) / sizeof(listings[0])) ? listings[listing] : "no_list";
	if (json)
	{
		snprintf(text, (size_t)size, "\"internet\": %s, \"port\": %u, \"port_fixed\": %s, \"upnp\": \"%s\", "
			"\"nat\": \"%s\", \"listing\": \"%s\", \"listing_status\": %d", internet ? "true" : "false",
			(unsigned)reach.port, reach.port_fixed ? "true" : "false", upnp, nat, listed, status);
		return 1;
	}
	if (!internet)
		snprintf(text, (size_t)size, "internet play: off (network.online)\n");
	else
	{
		snprintf(text, (size_t)size, "internet play: UDP %u%s; %s; %s\n", (unsigned)reach.port,
			reach.port_fixed ? "" : " (a new port each run)",
			!strcmp(upnp, "forwarded") ? "forwarded by the router (UPnP)" : !strcmp(upnp, "no_router") ?
			"UPnP found no router" : !strcmp(upnp, "refused") ? "the router refused UPnP" : !strcmp(upnp, "off") ?
			"UPnP off" : "UPnP not asked yet",
			!strcmp(nat, "open") ? "most players can reach it" : !strcmp(nat, "strict") ?
			"strict NAT: forward the port" : !strcmp(nat, "checking") ? "checking the network" :
			"the STUN servers did not answer");
	}
	{
		size_t used = strlen(text);
		static const char *const reasons[] = { "listed", "not hosting on the internet yet", "not public",
			"off (network.list_hosted_games)", "no game list (network.browser_url)", "waiting for the game list",
			"the game list did not take it" };

		snprintf(text + used, (size_t)size - used, "game list: %s", reasons[listing >= 0 && listing < 7 ? listing : 4]);
		used = strlen(text);
		if (listing == BROWSER_HOST_FAILED)
		{
			if (status)
				snprintf(text + used, (size_t)size - used, " (HTTP %d)", status);
			else
				snprintf(text + used, (size_t)size - used, " (no answer)");
		}
		used = strlen(text);
		snprintf(text + used, (size_t)size - used, "\n");
	}
	return 1;
}
