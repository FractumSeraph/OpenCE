/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Browser-only filesystem mounts and small OpenGL ES host helpers. */

#include "platform.h"
#include "posix.h"
#include "gl.h"

#include <emscripten/emscripten.h>
#include <emscripten/heap.h>
#include <emscripten/wasmfs.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

/* Keep the browser platform unit on host libc headers. These two game-side
 * exports use the Xbox ABI's byte boolean and float real types. */
extern unsigned char game_map_loading_in_progress(float *progress);
extern const char *game_map_loading_name(void);
/* main/main.h (not included: it brings the game's own type headers) */
extern unsigned char main_campaign_in_progress(void);

static const char *const map_files[] =
{
	"a10.map", "a30.map", "a50.map", "b30.map", "b40.map", "c10.map",
	"c20.map", "c40.map", "d20.map", "d40.map", "beavercreek.map",
	"bloodgulch.map", "boardingaction.map", "carousel.map", "chillout.map",
	"damnation.map", "hangemhigh.map", "longest.map", "prisoner.map",
	"putput.map", "ratrace.map", "sidewinder.map", "ui.map", "wizard.map"
};

EMSCRIPTEN_KEEPALIVE void platform_web_set_muted(int muted)
{
	platform_audio_set_muted(muted ? TRUE : FALSE);
}

EMSCRIPTEN_KEEPALIVE double platform_web_profile_memory_bytes(void)
{
	return (double)emscripten_get_heap_size();
}

EMSCRIPTEN_KEEPALIVE double platform_web_campaign_load_progress(void)
{
	float progress = 0.0f;

	if (!game_map_loading_in_progress(&progress))
		return -1.0;
	if (progress < 0.0f)
		return 0.0;
	if (progress > 1.0f)
		return 1.0;
	return progress;
}

EMSCRIPTEN_KEEPALIVE double platform_web_map_load_progress(void)
{
	return platform_web_campaign_load_progress();
}

EMSCRIPTEN_KEEPALIVE long platform_web_campaign_load_index(void)
{
	const char *name = game_map_loading_name();
	char file_name[40];
	unsigned long index;

	snprintf(file_name, sizeof(file_name), "%s.map", name);
	for (index = 0; index < 10; index++)
	{
		if (!strcmp(file_name, map_files[index]))
			return (long)index;
	}
	return -1;
}

EMSCRIPTEN_KEEPALIVE long platform_web_map_load_index(void)
{
	const char *name = game_map_loading_name();
	char file_name[40];
	unsigned long index;

	snprintf(file_name, sizeof(file_name), "%s.map", name);
	for (index = 0; index < sizeof(map_files) / sizeof(map_files[0]); index++)
	{
		if (!strcmp(file_name, map_files[index]))
			return (long)index;
	}
	return -1;
}

EMSCRIPTEN_KEEPALIVE int platform_web_campaign_active(void)
{
	return platform_web_campaign_load_index() >= 0 || main_campaign_in_progress();
}

/* Halo Custom Edition maps (d:\custom_maps\, custom_edition_cache.h): the
files of the server's custom_maps folder, beside maps, which the server lists
in its index.json (services/selfhost/server/server.mjs), as FetchFS cannot
list a folder. Smaller pieces than the Xbox maps': a Custom Edition map's
game reads are scattered through it and bitmaps.map and sounds.map, which
are hundreds of megabytes, and every piece read stays in memory. Listing
the maps costs no piece: a file's size comes from the index (the page
answers FetchFS's HEADs: fetch_path_normalization.js; library_web_fetchfs.js
then fetches nothing for a size alone), and a map's header too
(web_custom_map_header below). */
#define CUSTOM_MAP_PIECE_BYTES (256 * 1024)

/* what the server's index.json says of each custom_maps file besides its
name: its size, a map's BLAKE2b-256 (the server hashes them once:
map-hashes.mjs), for Delta's map identity (web_delta_peer.c), the browser
having not the whole file to hash; and a map's header, its first 2048
bytes, from which the game lists the maps (custom_edition_cache.c,
HALO_BROWSER: web_custom_map_header) instead of reading each one's first piece
from the server, which for a hundred maps was over 30 MB before the menus
answered on a phone */
#define MAXIMUM_CUSTOM_MAP_FILES 1024
#define CUSTOM_MAP_HEADER_BYTES 2048

static struct
{
	char name[104];
	unsigned long long size;
	int has_hash;
	unsigned char hash[32];
	/* (malloc'd; NULL: none said) */
	unsigned char *header;
	unsigned int header_size;
} custom_map_files[MAXIMUM_CUSTOM_MAP_FILES];
static int custom_map_file_count;

static int identity_hex_digit(char c)
{
	if (c >= '0' && c <= '9')
		return c - '0';
	if (c >= 'a' && c <= 'f')
		return c - 'a' + 10;
	return -1;
}

static int base64_value(char c)
{
	if (c >= 'A' && c <= 'Z')
		return c - 'A';
	if (c >= 'a' && c <= 'z')
		return c - 'a' + 26;
	if (c >= '0' && c <= '9')
		return c - '0' + 52;
	if (c == '+')
		return 62;
	if (c == '/')
		return 63;
	return -1;
}

/* base64 text into bytes (at most size): their count, or -1 if it is not
base64 or does not fit */
static int base64_decode(const char *text, unsigned char *bytes, int size)
{
	unsigned long bits = 0;
	int count = 0, used = 0;

	for (; *text && *text != '='; text++)
	{
		int value = base64_value(*text);

		if (value < 0)
			return -1;
		bits = (bits << 6 | (unsigned long)value) & 0xFFFFFF;
		count += 6;
		if (count >= 8)
		{
			count -= 8;
			if (used >= size)
				return -1;
			bytes[used++] = (unsigned char)(bits >> count);
		}
	}
	return used;
}

static void custom_map_file_add(const char *name, const char *size_text, const char *hash_text,
	const char *header_text)
{
	char *end;
	unsigned long long size = strtoull(size_text, &end, 10);
	int index;

	if (!*size_text || *end || strlen(name) >= sizeof(custom_map_files[0].name) ||
		custom_map_file_count >= MAXIMUM_CUSTOM_MAP_FILES)
	{
		return;
	}
	memset(&custom_map_files[custom_map_file_count], 0, sizeof(custom_map_files[0]));
	snprintf(custom_map_files[custom_map_file_count].name, sizeof(custom_map_files[0].name), "%s", name);
	custom_map_files[custom_map_file_count].size = size;
	if (strlen(hash_text) == 64)
	{
		custom_map_files[custom_map_file_count].has_hash = 1;
		for (index = 0; index < 32; index++)
		{
			int high = identity_hex_digit(hash_text[2 * index]), low = identity_hex_digit(hash_text[2 * index + 1]);

			if (high < 0 || low < 0)
			{
				custom_map_files[custom_map_file_count].has_hash = 0;
				break;
			}
			custom_map_files[custom_map_file_count].hash[index] = (unsigned char)(high << 4 | low);
		}
	}
	/* (a header is the file's whole first 2048 bytes, or the whole file) */
	if (*header_text)
	{
		unsigned char *header = malloc(CUSTOM_MAP_HEADER_BYTES);
		int header_size = header ? base64_decode(header_text, header, CUSTOM_MAP_HEADER_BYTES) : -1;

		if (header_size > 0 &&
			(unsigned long long)header_size == (size < CUSTOM_MAP_HEADER_BYTES ? size : CUSTOM_MAP_HEADER_BYTES))
		{
			custom_map_files[custom_map_file_count].header = header;
			custom_map_files[custom_map_file_count].header_size = (unsigned int)header_size;
		}
		else
			free(header);
	}
	custom_map_file_count++;
}

/* (a custom_maps file by its name, any case; -1 if the index has none) */
static int custom_map_file_find(const char *file_name)
{
	int index;

	for (index = 0; index < custom_map_file_count; index++)
	{
		if (!strcasecmp(custom_map_files[index].name, file_name))
			return index;
	}
	return -1;
}

/* a custom_maps file's size and hash (its name: "coldsnap.map", any case):
1 if the server said them, else 0 */
int web_custom_map_identity(const char *file_name, unsigned long long *size, unsigned char *hash)
{
	int index = custom_map_file_find(file_name);

	if (index < 0 || !custom_map_files[index].has_hash)
		return 0;
	*size = custom_map_files[index].size;
	memcpy(hash, custom_map_files[index].hash, 32);
	return 1;
}

/* a custom_maps file's header as the server's index has it (its file name,
any case): 1, its first min(size, 2048) bytes and the file's size; 0 if the
index has none, and the file must be read */
int web_custom_map_header(const char *file_name, const unsigned char **header, unsigned int *header_size,
	unsigned long long *size)
{
	int index = custom_map_file_find(file_name);

	if (index < 0 || !custom_map_files[index].header)
		return 0;
	*header = custom_map_files[index].header;
	*header_size = custom_map_files[index].header_size;
	*size = custom_map_files[index].size;
	return 1;
}

static void web_custom_maps_mount(void)
{
	backend_t custom_maps;
	char *url;
	char *list;
	char *name;
	char *next;

	url = (char *)EM_ASM_PTR({
		return stringToNewUTF8(new URL("assets/custom_maps", scriptDirectory).href);
	});
	list = (char *)EM_ASM_PTR({
		try
		{
			const request = new XMLHttpRequest();
			request.open("GET", UTF8ToString($0) + "/index.json", false);
			request.send();
			const files = request.status === 200 ? JSON.parse(request.responseText) : [];
			/* (each a name, or its name with its size and version, a map's
			BLAKE2b-256 once the server has made it, and a map's header: one
			a line, name, size, hash and header (base64) between tabs) */
			const text = value => typeof value === "string" || typeof value === "number" ? String(value) : "";
			return stringToNewUTF8(Array.isArray(files) ? files
				.map(file => typeof file === "string" ? { name: file } : file || {})
				.filter(file => typeof file.name === "string" && file.name.indexOf(String.fromCharCode(9)) < 0 &&
					file.name.indexOf(String.fromCharCode(10)) < 0)
				.map(file => [file.name, text(file.size), /^[0-9a-f]{64}$/.test(file.blake2b) ? file.blake2b : "",
					typeof file.header === "string" && file.header.length <= 4096 ? file.header : ""]
					.join(String.fromCharCode(9)))
				.join(String.fromCharCode(10)) : "");
		}
		catch (error)
		{
			return stringToNewUTF8("");
		}
	}, url);
	custom_maps = wasmfs_create_fetch_backend(url, CUSTOM_MAP_PIECE_BYTES);
	if (wasmfs_create_directory("/assets/custom_maps", 0555, custom_maps) != 0 && errno != EEXIST)
		platform_log("web: cannot mount the Custom Edition maps");
	for (name = list; name && *name; name = next)
	{
		char path[160];
		char *size_text, *hash_text, *header_text;
		int descriptor;

		next = strchr(name, '\n');
		if (next)
			*next++ = '\0';
		else
			next = name + strlen(name);
		size_text = strchr(name, '\t');
		hash_text = size_text ? strchr(size_text + 1, '\t') : NULL;
		header_text = hash_text ? strchr(hash_text + 1, '\t') : NULL;
		if (size_text)
			*size_text++ = '\0';
		if (hash_text)
			*hash_text++ = '\0';
		if (header_text)
			*header_text++ = '\0';
		if (size_text && hash_text && header_text)
			custom_map_file_add(name, size_text, hash_text, header_text);
		if (!*name || strlen(name) > 100 || strchr(name, '/') || strchr(name, '\\') || !strcmp(name, ".."))
			continue;
		snprintf(path, sizeof(path), "/assets/custom_maps/%s", name);
		descriptor = wasmfs_create_file(path, 0444, custom_maps);
		if (descriptor >= 0)
			close(descriptor);
	}
	free(list);
	free(url);
}

#ifdef HALO_HALO2
/* (port, this fork) Halo 2's and Halo 3's modes: the files of the set the
page picked (HALO_PACK_MENUS: "halo2_mcc", "halo3_mcc", "halo3odst"), which a site whose
owner may share them serves as assets/title_files/<set>/... with their list
files.txt (services/selfhost/server/site-files.mjs, as the native games'
downloads read it: title_download.c). Mounted as the set's folder beside
maps, maps_<set> (halo2_files.c), and read as the game reads them, a piece
at a time: nothing is downloaded whole. Only the picked set: Halo's own
games mount none. */
#define TITLE_FILE_PIECE_BYTES (1024 * 1024)

/* the level the game last began to load (halo2_mode.c), whose pieces
library_web_fetchfs.js then fetches ahead of the game's reads, on the thread
that reads the files; none yet: the main menu's */
static char web_title_level[64];

void web_title_level_set(const char *name)
{
	snprintf(web_title_level, sizeof(web_title_level), "%s", name);
}

EMSCRIPTEN_KEEPALIVE const char *platform_web_title_level(void)
{
	return web_title_level;
}

static void web_title_files_mount(void)
{
	const char *set = getenv("HALO_PACK_MENUS");
	char folder[64];
	backend_t files;
	char *url, *list, *name, *next;
	int count = 0;

	if (!set || (strcmp(set, "halo2_mcc") && strcmp(set, "halo2_xbox") && strcmp(set, "halo3_mcc") &&
		strcmp(set, "halo3_xbox360") && strcmp(set, "halo3odst")))
	{
		return;
	}
	url = (char *)EM_ASM_PTR({
		return stringToNewUTF8(new URL("assets/title_files/" + UTF8ToString($0), scriptDirectory).href);
	}, set);
	/* (the set's files, one a line, without the set's own name) */
	list = (char *)EM_ASM_PTR({
		try
		{
			const set = UTF8ToString($0) + "/";
			const request = new XMLHttpRequest();
			request.open("GET", new URL("assets/title_files/files.txt", scriptDirectory).href, false);
			request.send();
			const newline = String.fromCharCode(10);
			return stringToNewUTF8(request.status !== 200 ? "" : request.responseText.split(newline)
				.map(line => line.split(String.fromCharCode(9))[0])
				.filter(name => name.startsWith(set)).map(name => name.slice(set.length))
				.filter(name => name.split("/").every(part => /^[A-Za-z0-9_][A-Za-z0-9_.-]*$/.test(part)))
				.join(newline));
		}
		catch (error)
		{
			return stringToNewUTF8("");
		}
	}, set);
	snprintf(folder, sizeof(folder), "/assets/maps_%s", set);
	files = wasmfs_create_fetch_backend(url, TITLE_FILE_PIECE_BYTES);
	{
		/* (writable, or no folder can be made in it) */
		int made = wasmfs_create_directory(folder, 0755, files);

		if (made != 0 && made != -EEXIST)
			platform_log("web: cannot mount %s (%d)", folder, made);
	}
	for (name = list; name && *name; name = next)
	{
		char path[256];
		char *slash;
		int descriptor;

		next = strchr(name, '\n');
		if (next)
			*next++ = '\0';
		else
			next = name + strlen(name);
		if (snprintf(path, sizeof(path), "%s/%s", folder, name) >= (int)sizeof(path))
			continue;
		/* (the folders it is in: info, fonts, h2_fonts) */
		for (slash = strchr(path + strlen(folder) + 1, '/'); slash; slash = strchr(slash + 1, '/'))
		{
			*slash = '\0';
			wasmfs_create_directory(path, 0755, files);
			*slash = '/';
		}
		descriptor = wasmfs_create_file(path, 0444, files);
		if (descriptor >= 0)
		{
			close(descriptor);
			count++;
		}
	}
	platform_log("web: %s: %d files from %s", folder, count, url);
	free(list);
	free(url);
}
#endif

void platform_web_initialize(void)
{
	backend_t root = wasmfs_get_backend_by_path("/");
	backend_t maps;
	backend_t storage;
	char *maps_url;
	unsigned long index;

	/* FetchFS performs HTTP range requests, so opening a map does not first
	download every map (or even all of the selected map). */
	/* The mountpoint is created inside this directory immediately below, so
	the parent must remain writable during startup. */
	if (wasmfs_create_directory("/assets", 0755, root) != 0 && errno != EEXIST)
		platform_log("web: cannot create /assets");
	/* FetchFS's whole-file fallback stores the file length as its per-file
	 * chunk size, while later range-residency checks continue using the
	 * configured chunk size. Sequential reads past that configured boundary
	 * enter inconsistent chunk bookkeeping. Every UI/multiplayer map is under
	 * 32 MiB, so it remains entirely in chunk zero even when a CDN does not
	 * advertise ranges. Campaign maps are over 64 MiB and stay on the ranged
	 * path when served by the local range-capable development server. */
	/* FetchFS resolves relative URLs against location.origin, which discards a
	 * hosting prefix such as /halo/. Resolve the map directory from the loaded
	 * script instead; scriptDirectory is correct in both the window and the
	 * pthread worker that initializes this backend. */
	maps_url = (char *)EM_ASM_PTR({
		const configured = typeof Module === "object" && Module.haloMapBaseUrl;
		const local = new URL("assets/maps", scriptDirectory).href;
		return stringToNewUTF8(configured ? new URL(configured, scriptDirectory).href : local);
	});
	platform_log("web: map source: %s", maps_url);
	maps = wasmfs_create_fetch_backend(maps_url, 32 * 1024 * 1024);
	free(maps_url);
	if (wasmfs_create_directory("/assets/maps", 0555, maps) != 0 && errno != EEXIST)
		platform_log("web: cannot mount the maps backend");
	for (index = 0; index < sizeof(map_files) / sizeof(map_files[0]); index++)
	{
		char path[128];
		int descriptor;

		snprintf(path, sizeof(path), "/assets/maps/%s", map_files[index]);
		descriptor = wasmfs_create_file(path, 0444, maps);
		if (descriptor >= 0)
			close(descriptor);
	}
	/* the loading screen's picture, where the site has it beside the maps
	(tools/xiso_extract.py --loading-tga; progress_bar.c makes clouds of its
	own when it cannot be read) */
	{
		int descriptor = wasmfs_create_file("/assets/maps/loading.tga", 0444, maps);

		if (descriptor >= 0)
			close(descriptor);
	}

	web_custom_maps_mount();
#ifdef HALO_HALO2
	web_title_files_mount();
#endif

	/* Origin-private storage persists configuration, cache files, profiles
	and saves without asking the browser to hold them in linear memory. */
	storage = wasmfs_create_opfs_backend();
	if (wasmfs_create_directory("/storage", 0777, storage) != 0 && errno != EEXIST)
		platform_log("web: cannot mount persistent storage");
	/* (port, this fork) MCC maps (d:\mcc_maps, mcc_maps.c): the data root
	is the site's, read-only, so its mcc_maps is the persistent storage's.
	There the page's "Add MCC maps" puts a package (OpenCE's importer,
	port/web/site/mcc-import-worker.js, which writes OPFS's mcc_maps as
	OpenCE's web build has it) and map sharing its downloads (mcc_share.c) */
	/* (wasmfs_create_directory returns the error, -EEXIST once it is there) */
	{
		int made = wasmfs_create_directory("/storage/mcc_maps", 0777, storage);

		if (made != 0 && made != -EEXIST)
			platform_log("web: cannot make the MCC maps' folder (%d)", made);
		else if (symlink("/storage/mcc_maps", "/assets/mcc_maps") != 0 && errno != EEXIST)
			platform_log("web: cannot link the MCC maps' folder (%s)", strerror(errno));
	}
	/* (port, this fork) recordings (d:\recordings, network_recording.c: a
	player's own, network.record_my_games) kept in the persistent storage
	too, where the replay viewer (assets/replay, the same origin) lists
	them */
	{
		int made = wasmfs_create_directory("/storage/recordings", 0777, storage);

		if (made != 0 && made != -EEXIST)
			platform_log("web: cannot make the recordings' folder (%d)", made);
		else if (symlink("/storage/recordings", "/assets/recordings") != 0 && errno != EEXIST)
			platform_log("web: cannot link the recordings' folder (%s)", strerror(errno));
	}
	setenv("HALO_DATA_ROOT", "/assets", 1);
	setenv("HALO_SAVE_ROOT", "/storage", 1);
	/* (internet play's own machinery stays off here whatever network.online
	says: p2p_native_online; the page plays online itself) */
	setenv("HALO_NET_JOIN_FROM_CLIPBOARD", "false", 1);
	setenv("HALO_FULLSCREEN", "false", 1);
	setenv("HALO_WINDOW_SCALE", "1", 1);
}

int host_gl_has_extension(const char *name)
{
	GLint count = 0;
	GLint index;

	glGetIntegerv(GL_NUM_EXTENSIONS, &count);
	for (index = 0; index < count; index++)
	{
		const char *extension = (const char *)glGetStringi(GL_EXTENSIONS, (GLuint)index);

		if (extension && !strcmp(extension, name))
			return TRUE;
	}
	return FALSE;
}

unsigned int host_gl_read_buffer_word(unsigned int buffer, unsigned int offset)
{
	(void)buffer;
	(void)offset;
	return 0;
}

void host_gl_buffer_write(unsigned int target, unsigned int offset, unsigned int size, const void *data)
{
	glBufferSubData((GLenum)target, (GLintptr)offset, (GLsizeiptr)size, data);
}

void host_gl_fence_frame(unsigned int slot)
{
	(void)slot;
	/* bufferSubData copies its input before returning, and presentation has
	already committed the WebGL command stream for this frame. */
}

void host_gl_wait_frame(unsigned int slot)
{
	(void)slot;
	/* WebGL copies bufferSubData input before returning.  glFinish on an
	OffscreenCanvas worker can wait on the browser compositor indefinitely,
	so the three-frame streaming ring needs no explicit CPU-side wait. */
}
