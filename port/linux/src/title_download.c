/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
TITLE_DOWNLOAD.C

This fork's: a set of Halo 2's, Halo 3's or Halo 3: ODST's files, downloaded
from the site the game's other files come from (data.download_url), for the
Halo 2 (Beta), Halo 3 (Beta) and Halo 3: ODST (Alpha) modes. Only a site that lists them has any
(services/selfhost, config.titleFiles: none unless its owner may share them
and says so), and nothing is fetched until the player asks for it.

The list is title_files/files.txt beside the maps folder's address: its
first line LIST_HEADER, then a line each: the file's path (<set>/<name>, or
in folders of the set: halo3_mcc/info/...), a tab, its size, a tab, its
SHA-256. A set with a line that isn't so is not offered at all.

The files go into <the set's folder>.download beside where they will be,
each in pieces (an HTTP range a piece, so a stop, a lost connection or the
game's end loses a piece at most, and the next try goes on from there) into
<name>.part, named <name> once its SHA-256 is right. When all are here the
folder takes its own name: the modes never see part of a set. A folder of
that name with files in it is the player's: nothing is downloaded over it.

Every one of them needs Halo's own bloodgulch.map too (halo2_files.h), the
Xbox's: the list's halo1_kit/bloodgulch.map. A player without one gets it
first, into Halo's maps folder, where a map already there is left alone.
*/

#ifdef HALO_HALO2

#include "title_download.h"
#include "halo2_files.h"
#include "posix.h"
#include "update.h"
#include "../game/content_sha256.h"

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <unistd.h>
#ifdef TITLE_DOWNLOAD_STANDALONE
/* (its test: tools/test_title_download.py) */
void SDL_Delay(unsigned int milliseconds);
#else
#include <SDL3/SDL_timer.h>
#endif

void platform_log(const char *format, ...) __attribute__((format(printf, 1, 2)));

#define LIST_HEADER "# Halo 2 and Halo 3 files 1"
#define LIST_NAME "files.txt"
#define MAXIMUM_LIST_SIZE (256UL << 10)
/* (site-files.mjs's TITLE_FILES_MOST and TITLE_FILE_DEPTH) */
#define MAXIMUM_FILES 512
#define MAXIMUM_DEPTH 3
#define MAXIMUM_COMPONENT 63
#define MAXIMUM_FILE_SIZE (64ULL << 30)
/* a piece: grown and shrunk to take a second or a few */
#define SMALLEST_PIECE (1UL << 20)
#define FIRST_PIECE (4UL << 20)
#define LARGEST_PIECE (64UL << 20)
/* a piece's tries in a row before the download fails, and the wait before
each (longer each time) */
#define PIECE_TRIES 5
#define FREE_SPACE_SPARE (64ULL << 20)
#define PATH_MOST 1200

struct title_file
{
	/* (below the set's folder) */
	char name[(MAXIMUM_COMPONENT + 1) * MAXIMUM_DEPTH];
	unsigned long long size;
	unsigned char sha256[CONTENT_SHA256_SIZE];
};

static const struct
{
	int game;
	const char *set;
	/* (NULL: halo2_files.h's names for the pick) its name in the list, and
	its folder in the data root */
	const char *name;
	const char *folder;
} sets[] =
{
	{ 2, HALO2_FILES_SET_MCC, NULL, NULL },
	{ 2, HALO2_FILES_SET_XBOX, NULL, NULL },
	{ 3, HALO2_FILES_SET_MCC, NULL, NULL },
	{ 3, HALO2_FILES_SET_XBOX360, NULL, NULL },
	{ TITLE_DOWNLOAD_ODST, HALO2_FILES_SET_MCC, HALO3ODST_FILES_MODE_ID, HALO3ODST_FILES_FOLDER },
	/* (one map, into the maps folder: download_kit) */
	{ TITLE_DOWNLOAD_KIT, TITLE_DOWNLOAD_KIT_SET, "halo1_kit", NULL },
};
#define SET_COUNT (int)(sizeof(sets) / sizeof(*sets))

/* what the site lists of each set (files: NULL for none), kept for the run
once found */
struct title_set
{
	struct title_file *files;
	int count;
	unsigned long long size;
};

enum { LOOK_NOT, LOOK_NOW, LOOK_DONE };

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static struct title_set offered[SET_COUNT];
static int looked;
/* (the title_files folder's address, "/" at its end) */
static char site[1024];

static struct
{
	int state;
	int set;
	unsigned long long done;
	unsigned long long total;
	int finished;
	char root[PATH_MOST / 2];
	/* (where the kit's map goes; "" for not wanted) */
	char kit_folder[PATH_MOST / 2];
	char error[256];
} current;
static volatile int stop_asked;

static int set_index(int game, const char *set)
{
	int index;

	for (index = 0; index < SET_COUNT; index++)
	{
		if (sets[index].game == game && set && !strcasecmp(sets[index].set, set))
			return index;
	}
	return -1;
}

/* a set's name in the list: its pick's id (halo2_mcc and the rest) */
static const char *set_name(int index)
{
	return sets[index].name ? sets[index].name : halo2_files_pick_id(sets[index].game, sets[index].set);
}

static const char *set_folder_name(int index)
{
	return sets[index].folder ? sets[index].folder : halo2_files_set_folder_name(sets[index].game, sets[index].set);
}

/* the file a set is no set without */
static const char *set_needs(int index)
{
	return sets[index].game == TITLE_DOWNLOAD_KIT ? HALO2_FILES_KIT_MAP : "shared.map";
}

/* ---------- the list */

/* one part of a file's path: a plain name on every system (no dot or dash
first, no dot last, not one of Windows's devices) */
static int component_valid(const char *name, size_t length)
{
	static const char *const devices[] = { "con", "prn", "aux", "nul" };
	size_t base = 0, index;

	if (!length || length > MAXIMUM_COMPONENT || name[0] == '.' || name[0] == '-' || name[length - 1] == '.')
		return 0;
	for (index = 0; index < length; index++)
	{
		char c = name[index];

		if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' ||
			c == '.'))
		{
			return 0;
		}
	}
	while (base < length && name[base] != '.')
		base++;
	for (index = 0; index < sizeof(devices) / sizeof(*devices); index++)
	{
		if (base == 3 && !strncasecmp(name, devices[index], 3))
			return 0;
	}
	return !(base == 4 && (!strncasecmp(name, "com", 3) || !strncasecmp(name, "lpt", 3)) && name[3] >= '1' &&
		name[3] <= '9');
}

static int path_valid(const char *path)
{
	int depth = 0;

	for (;;)
	{
		size_t length = strcspn(path, "/");

		if (++depth > MAXIMUM_DEPTH || !component_valid(path, length))
			return 0;
		if (!path[length])
			return 1;
		path += length + 1;
	}
}

static int parse_sha256(const char *text, unsigned char digest[CONTENT_SHA256_SIZE])
{
	int index;

	for (index = 0; index < CONTENT_SHA256_SIZE * 2; index++)
	{
		char c = text[index];
		int value = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;

		if (value < 0)
			return 0;
		digest[index / 2] = (unsigned char)(index & 1 ? digest[index / 2] | value : value << 4);
	}
	return !text[CONTENT_SHA256_SIZE * 2];
}

static void set_clear(struct title_set *set)
{
	free(set->files);
	memset(set, 0, sizeof(*set));
}

/* a file of a set, from the rest of its line after <set>/: 0 when the line
isn't one */
static int set_add(struct title_set *set, char *name)
{
	char *size_text = strchr(name, '\t');
	char *hash = size_text ? strchr(size_text + 1, '\t') : NULL;
	char *end;
	struct title_file *file;
	int index;

	if (!hash || set->count >= MAXIMUM_FILES)
		return 0;
	*size_text++ = 0;
	*hash++ = 0;
	if (!path_valid(name))
		return 0;
	/* (the same file twice, or two that Windows and macOS take for one) */
	for (index = 0; index < set->count; index++)
	{
		if (!strcasecmp(set->files[index].name, name))
			return 0;
	}
	if (!set->files && !(set->files = calloc(MAXIMUM_FILES, sizeof(*set->files))))
		return 0;
	file = &set->files[set->count];
	snprintf(file->name, sizeof(file->name), "%s", name);
	file->size = size_text[0] >= '0' && size_text[0] <= '9' ? strtoull(size_text, &end, 10) : 0;
	if (!file->size || *end || file->size > MAXIMUM_FILE_SIZE || !parse_sha256(hash, file->sha256))
		return 0;
	set->size += file->size;
	set->count++;
	return 1;
}

/* the list's sets into found (text is written over); 0 when it is no list */
static int list_parse(char *text, struct title_set found[SET_COUNT])
{
	int bad[SET_COUNT] = { 0 };
	char *line = text, *next;
	int first = 1, index, file;

	for (; line && *line; line = next)
	{
		size_t length;

		next = strchr(line, '\n');
		if (next)
			*next++ = 0;
		length = strlen(line);
		if (length && line[length - 1] == '\r')
			line[length - 1] = 0;
		if (first)
		{
			if (strcmp(line, LIST_HEADER))
				return 0;
			first = 0;
			continue;
		}
		for (index = 0; index < SET_COUNT; index++)
		{
			const char *name = set_name(index);

			length = strlen(name);
			if (strncmp(line, name, length) || line[length] != '/')
				continue;
			if (!set_add(&found[index], line + length + 1))
				bad[index] = 1;
			break;
		}
	}
	for (index = 0; index < SET_COUNT; index++)
	{
		for (file = 0; file < found[index].count && strcasecmp(found[index].files[file].name, set_needs(index)); file++)
			;
		if (found[index].files && (bad[index] || file == found[index].count ||
			(sets[index].game == TITLE_DOWNLOAD_KIT && found[index].count != 1)))
		{
			platform_log("title files: the site's list of %s isn't one this reads; not offered", set_name(index));
			set_clear(&found[index]);
		}
	}
	return !first;
}

static void *look_thread(void *unused)
{
	struct update_response response;
	struct title_set found[SET_COUNT];
	char url[1100], error[256];
	int index, answered;

	(void)unused;
	memset(&response, 0, sizeof(response));
	memset(found, 0, sizeof(found));
	snprintf(url, sizeof(url), "%s" LIST_NAME, site);
	answered = update_https_request("GET", url, NULL, NULL, 0, MAXIMUM_LIST_SIZE, &response, error, sizeof(error));
	/* (no list, 404, is an answer: the site offers none) */
	if (answered && response.status == 200 && response.body)
		list_parse(response.body, found);
	else if (!answered)
		platform_log("halo 2 and halo 3 files: the site's list: %s", error);
	free(response.body);
	pthread_mutex_lock(&lock);
	for (index = 0; index < SET_COUNT; index++)
	{
		offered[index] = found[index];
		if (found[index].count)
		{
			platform_log("title files: the site offers %s: %d files, %llu MB", set_name(index), found[index].count,
				found[index].size >> 20);
		}
	}
	looked = answered && response.status < 500 ? LOOK_DONE : LOOK_NOT;
	pthread_mutex_unlock(&lock);
	return NULL;
}

static int thread_start(void *(*work)(void *))
{
	pthread_t thread;

	if (pthread_create(&thread, NULL, work, NULL) != 0)
		return 0;
	/* (the Windows port's threads cannot be joined) */
	pthread_detach(thread);
	return 1;
}

void title_download_look(const char *maps_url)
{
	size_t length = maps_url ? strlen(maps_url) : 0;
	char address[sizeof(site)];
	char *slash;

	if (length < 10 || length > sizeof(address) - 32 || maps_url[length - 1] != '/' ||
		(strncmp(maps_url, "https://", 8) && strncmp(maps_url, "http://127.0.0.1:", 17)))
	{
		return;
	}
	/* (https://host/assets/maps/ -> https://host/assets/title_files/) */
	snprintf(address, sizeof(address), "%.*s", (int)length - 1, maps_url);
	slash = strrchr(address, '/');
	if (!slash || slash < address + 8)
		return;
	snprintf(slash + 1, sizeof(address) - (size_t)(slash + 1 - address), "title_files/");
	pthread_mutex_lock(&lock);
	if (looked == LOOK_NOT)
	{
		looked = LOOK_NOW;
		snprintf(site, sizeof(site), "%s", address);
		if (!thread_start(look_thread))
			looked = LOOK_NOT;
	}
	pthread_mutex_unlock(&lock);
}

unsigned long long title_download_offered(int game, const char *set)
{
	int index = set_index(game, set);
	unsigned long long size = 0;

	if (index < 0)
		return 0;
	pthread_mutex_lock(&lock);
	if (looked == LOOK_DONE)
		size = offered[index].size;
	pthread_mutex_unlock(&lock);
	return size;
}

/* ---------- the download */

/* a file's size, -1 when it isn't there */
static long long size_of(const char *path)
{
	struct posix_file_information information;

	if (posix_stat(path, &information) != 0 || (information.flags & _posix_file_is_directory))
		return -1;
	return (long long)(((unsigned long long)information.size_high << 32) | information.size_low);
}

static int folder_has_files(const char *path)
{
	void *folder = posix_directory_open(path);
	char name[256];
	int any;

	if (!folder)
		return 0;
	any = posix_directory_next(folder, name, sizeof(name));
	posix_directory_close(folder);
	return any;
}

static int hash_matches(const char *path, const struct title_file *file)
{
	enum { BUFFER_SIZE = 1 << 20 };
	struct content_sha256 hash;
	unsigned char digest[CONTENT_SHA256_SIZE];
	unsigned char *buffer;
	FILE *stream;
	size_t read;

	if (size_of(path) != (long long)file->size || !(buffer = malloc(BUFFER_SIZE)))
		return 0;
	stream = fopen(path, "rb");
	content_sha256_begin(&hash);
	while (stream && !stop_asked && (read = fread(buffer, 1, BUFFER_SIZE, stream)) > 0)
		content_sha256_add(&hash, buffer, read);
	content_sha256_end(&hash, digest);
	if (stream)
		fclose(stream);
	free(buffer);
	return stream && !memcmp(digest, file->sha256, sizeof(digest));
}

static int fail(const char *format, const char *name) __attribute__((format(printf, 1, 0)));
static int fail(const char *format, const char *name)
{
	pthread_mutex_lock(&lock);
	snprintf(current.error, sizeof(current.error), format, name);
	pthread_mutex_unlock(&lock);
	return 0;
}

static void note_done(unsigned long long done)
{
	pthread_mutex_lock(&lock);
	current.done = done;
	pthread_mutex_unlock(&lock);
}

/* the folders of a file's path below folder */
static void make_folders(const char *folder, const char *name)
{
	char path[PATH_MOST * 2];
	const char *slash = name;

	while ((slash = strchr(slash, '/')) != NULL)
	{
		snprintf(path, sizeof(path), "%s/%.*s", folder, (int)(slash - name), name);
		posix_make_directory(path);
		slash++;
	}
}

/* the waits between a piece's tries, ended early by a stop */
static void wait_before_try(int try)
{
	int waited;

	for (waited = 0; waited < try * 10 && !stop_asked; waited++)
		SDL_Delay(200);
}

/* the rest of a file into its .part, a piece at a time; done: the set's
bytes here before it */
static int fetch(const char *url, const char *part, const struct title_file *file, unsigned long long done)
{
	static unsigned long piece = FIRST_PIECE;
	long long here = size_of(part);
	unsigned long long offset = here > 0 ? (unsigned long long)here : 0;
	int tries = 0;

	if (offset > file->size)
	{
		update_delete_file(part);
		offset = 0;
	}
	while (offset < file->size)
	{
		unsigned long wanted = file->size - offset < piece ? (unsigned long)(file->size - offset) : piece;
		struct update_response response;
		char range[96], error[256] = "";
		time_t started = time(NULL);
		int got, written = 0;
		FILE *stream;

		if (stop_asked)
			return 0;
		note_done(done + offset);
		snprintf(range, sizeof(range), "Range: bytes=%llu-%llu\r\n", offset, offset + wanted - 1);
		memset(&response, 0, sizeof(response));
		got = update_https_request("GET", url, range, NULL, 0, wanted, &response, error, sizeof(error));
		/* (a whole file for a range is taken when the range was all of it) */
		if (!got || (response.status != 206 && !(response.status == 200 && !offset && wanted == file->size)) ||
			response.body_size != wanted)
		{
			if (got)
				snprintf(error, sizeof(error), "the site answered %d with %lu bytes", response.status, response.body_size);
			free(response.body);
			platform_log("halo 2 and halo 3 files: %s at %llu: %s", file->name, offset, error);
			/* (gone from the site, or never there: trying again won't help) */
			if (got && response.status >= 400 && response.status < 500)
				return fail("The site no longer has %s. Try again later.", file->name);
			piece = SMALLEST_PIECE;
			if (++tries >= PIECE_TRIES)
				return fail("The connection to the site was lost at %s. Press to go on.", file->name);
			wait_before_try(tries);
			continue;
		}
		stream = fopen(part, "ab");
		if (stream)
		{
			written = fwrite(response.body, 1, wanted, stream) == wanted;
			written = fclose(stream) == 0 && written;
		}
		free(response.body);
		if (!written)
			return fail("Could not write %s. Is the drive full?", file->name);
		offset += wanted;
		tries = 0;
		if (time(NULL) - started <= 1 && piece < LARGEST_PIECE)
			piece *= 2;
		else if (time(NULL) - started > 5 && piece > SMALLEST_PIECE)
			piece /= 2;
	}
	return 1;
}

/* the list the folder's files are from, kept in it: its text compared. A
folder of another list's has its whole files checked again */
static int list_same(const char *path, const struct title_set *set)
{
	FILE *stream = fopen(path, "rb");
	struct title_file kept;
	int index = 0;

	while (stream && index < set->count && fread(&kept, sizeof(kept), 1, stream) == 1 &&
		!memcmp(&kept, &set->files[index], sizeof(kept)))
	{
		index++;
	}
	if (stream)
		fclose(stream);
	return index == set->count;
}

/* Halo's bloodgulch.map into the maps folder; done: the bytes here before
it. One already there is the player's, and stays */
static int download_kit(const struct title_set *set, int index)
{
	const struct title_file *file = &set->files[0];
	char path[PATH_MOST], part[PATH_MOST + 8], url[1400], *slash;

	snprintf(path, sizeof(path), "%s", current.kit_folder);
	if ((slash = strrchr(path, '/')) != NULL && slash > path)
	{
		*slash = 0;
		posix_make_directory(path);
	}
	posix_make_directory(current.kit_folder);
	snprintf(path, sizeof(path), "%s/%s", current.kit_folder, HALO2_FILES_KIT_MAP);
	if (size_of(path) >= 0)
	{
		if (hash_matches(path, file))
			return 1;
		return stop_asked ? 0 : fail("The %s here is another game's. Move it aside, then try again.", HALO2_FILES_KIT_MAP);
	}
	snprintf(part, sizeof(part), "%s.part", path);
	snprintf(url, sizeof(url), "%s%s/%s", site, set_name(index), file->name);
	platform_log("downloading %s", url);
	if (!fetch(url, part, file, 0))
		return 0;
	if (!hash_matches(part, file))
	{
		if (stop_asked)
			return 0;
		update_delete_file(part);
		return fail("%s did not arrive whole. Press to try again.", file->name);
	}
	if (rename(part, path) != 0)
		return fail("Could not put %s in place.", file->name);
	note_done(file->size);
	return 1;
}

/* a set into its folder; done: the bytes here before it (the kit's) */
static int download(const struct title_set *set, int index, unsigned long long done)
{
	char folder[PATH_MOST], partial[PATH_MOST + 16], path[PATH_MOST * 2], part[PATH_MOST * 2 + 8], url[1400];
	posix_ulong free_low, free_high, total_low, total_high;
	unsigned long long needed = 0;
	const char *folder_name = set_folder_name(index);
	FILE *stream;
	int which, same;

	snprintf(folder, sizeof(folder), "%s/%s", current.root, folder_name);
	snprintf(partial, sizeof(partial), "%s.download", folder);
	if (folder_has_files(folder))
		return fail("%s already has files. Move them aside, then try again.", folder_name);
	if (posix_is_link(partial))
		return fail("%s.download is a link. Move it aside, then try again.", folder_name);
	posix_make_directory(partial);
	snprintf(path, sizeof(path), "%s/.list", partial);
	same = list_same(path, set);
	for (which = 0; which < set->count; which++)
	{
		const struct title_file *file = &set->files[which];
		long long here;

		snprintf(path, sizeof(path), "%s/%s", partial, file->name);
		snprintf(part, sizeof(part), "%s.part", path);
		if (!same && size_of(path) >= 0 && !hash_matches(path, file))
		{
			if (stop_asked)
				return 0;
			update_delete_file(path);
		}
		here = size_of(path) == (long long)file->size ? (long long)file->size : size_of(part);
		if (here < 0 || (unsigned long long)here > file->size)
			here = 0;
		needed += file->size - (unsigned long long)here;
	}
	if (posix_disk_space(partial, &free_low, &free_high, &total_low, &total_high) == 0 &&
		(((unsigned long long)free_high << 32) | free_low) < needed + FREE_SPACE_SPARE)
	{
		char room[32];

		snprintf(room, sizeof(room), "%.1f", (double)(needed + FREE_SPACE_SPARE) / (1024.0 * 1024.0 * 1024.0));
		return fail("There isn't room: this needs %s GB free.", room);
	}
	snprintf(path, sizeof(path), "%s/.list", partial);
	stream = fopen(path, "wb");
	if (!stream)
		return fail("Could not write in %s.download.", folder_name);
	which = fwrite(set->files, sizeof(*set->files), (size_t)set->count, stream) == (size_t)set->count;
	if (fclose(stream) != 0 || !which)
		return fail("Could not write in %s.download. Is the drive full?", folder_name);

	for (which = 0; which < set->count; which++)
	{
		const struct title_file *file = &set->files[which];

		snprintf(path, sizeof(path), "%s/%s", partial, file->name);
		snprintf(part, sizeof(part), "%s.part", path);
		if (size_of(path) != (long long)file->size)
		{
			make_folders(partial, file->name);
			snprintf(url, sizeof(url), "%s%s/%s", site, set_name(index), file->name);
			platform_log("downloading %s", url);
			if (!fetch(url, part, file, done))
				return 0;
			if (!hash_matches(part, file))
			{
				if (stop_asked)
					return 0;
				update_delete_file(part);
				return fail("%s did not arrive whole. Press to try again.", file->name);
			}
			update_delete_file(path);
			if (rename(part, path) != 0)
				return fail("Could not put %s in place.", file->name);
		}
		done += file->size;
		note_done(done);
	}
	if (stop_asked)
		return 0;
	/* (over an empty folder, or none: a player's files put there meanwhile
	keep their place, and the download its own) */
	snprintf(path, sizeof(path), "%s/.list", partial);
	update_delete_file(path);
	if (rename(partial, folder) != 0 && (rmdir(folder) != 0 || rename(partial, folder) != 0))
		return fail("Could not make %s. Move the old one aside.", folder_name);
	return 1;
}

static void *download_thread(void *unused)
{
	int index = current.set;
	/* (offered[] stays as it is once found: LOOK_DONE looks no more) */
	int kit = set_index(TITLE_DOWNLOAD_KIT, TITLE_DOWNLOAD_KIT_SET);
	int succeeded = !current.kit_folder[0] || download_kit(&offered[kit], kit);

	if (succeeded && index != kit)
		succeeded = download(&offered[index], index, current.kit_folder[0] ? offered[kit].size : 0);

	(void)unused;
	pthread_mutex_lock(&lock);
	current.state = succeeded ? TITLE_DOWNLOAD_DONE : current.error[0] ? TITLE_DOWNLOAD_FAILED : TITLE_DOWNLOAD_STOPPED;
	current.finished = succeeded;
	platform_log("title files: %s %s%s%s", set_name(index), succeeded ? "are here" :
		current.error[0] ? "failed" : "stopped", current.error[0] ? ": " : "", current.error);
	pthread_mutex_unlock(&lock);
	return NULL;
}

int title_download_begin(const char *root, int game, const char *set, const char *kit_folder, char *error, int error_size)
{
	int index = set_index(game, set), kit = set_index(TITLE_DOWNLOAD_KIT, TITLE_DOWNLOAD_KIT_SET);
	int began = 0;

	pthread_mutex_lock(&lock);
	if (index < 0 || looked != LOOK_DONE || !offered[index].count)
		snprintf(error, (size_t)error_size, "The site doesn't have these files.");
	else if (current.state == TITLE_DOWNLOAD_RUNNING)
		snprintf(error, (size_t)error_size, "Another download is running. Stop it first, or wait for it.");
	else if (index == kit && !kit_folder)
		snprintf(error, (size_t)error_size, "%s is here already.", HALO2_FILES_KIT_MAP);
	else if (strlen(root) >= sizeof(current.root) || (kit_folder && strlen(kit_folder) >= sizeof(current.kit_folder)))
		snprintf(error, (size_t)error_size, "The data folder's path is too long.");
	else
	{
		memset(&current, 0, sizeof(current));
		current.set = index;
		current.total = offered[index].size;
		snprintf(current.root, sizeof(current.root), "%s", root);
		if (kit_folder && offered[kit].count)
		{
			snprintf(current.kit_folder, sizeof(current.kit_folder), "%s", kit_folder);
			current.total += index == kit ? 0 : offered[kit].size;
		}
		stop_asked = 0;
		current.state = TITLE_DOWNLOAD_RUNNING;
		began = thread_start(download_thread);
		if (!began)
		{
			current.state = TITLE_DOWNLOAD_NONE;
			snprintf(error, (size_t)error_size, "Could not start the download.");
		}
	}
	pthread_mutex_unlock(&lock);
	return began;
}

void title_download_stop(void)
{
	stop_asked = 1;
}

int title_download_state(int game, const char *set, unsigned long long *done, unsigned long long *total,
	char *error, int error_size)
{
	int index = set_index(game, set);
	int state;

	pthread_mutex_lock(&lock);
	state = index >= 0 && current.set == index ? current.state : TITLE_DOWNLOAD_NONE;
	if (done)
		*done = state ? current.done : 0;
	if (total)
		*total = state ? current.total : 0;
	if (error && error_size > 0)
		snprintf(error, (size_t)error_size, "%s", state ? current.error : "");
	pthread_mutex_unlock(&lock);
	return state;
}

int title_download_finished(void)
{
	int finished;

	pthread_mutex_lock(&lock);
	finished = current.finished;
	current.finished = 0;
	pthread_mutex_unlock(&lock);
	return finished;
}

#endif
