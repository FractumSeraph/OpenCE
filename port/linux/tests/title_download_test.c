/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
TITLE_DOWNLOAD_TEST.C

port/linux/src/title_download.c against a folder standing in for the site
(tools/test_title_download.py):

  title_download_test <site folder> <data root> <game> <set>

prints what the site offers, then the download's end and its requests.
TEST_FAIL_AT=<n> loses the n-th piece's connection, TEST_FAIL_FROM=<n> every
one from there, TEST_STOP_AT=<n> stops at it, TEST_WHOLE answers whole
files, TEST_CORRUPT=<name> changes a byte of that file as sent, and
TEST_LIST_STATUS answers the list so.
*/

#include "../src/title_download.h"
#include "../src/update.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define SITE "http://127.0.0.1:1/assets/"

static const char *site_folder;
static int pieces;
static unsigned long long fetched;

void platform_log(const char *format, ...) __attribute__((format(printf, 1, 2)));
void platform_log(const char *format, ...)
{
	va_list arguments;

	va_start(arguments, format);
	fprintf(stderr, "log: ");
	vfprintf(stderr, format, arguments);
	fputc('\n', stderr);
	va_end(arguments);
}

void SDL_Delay(unsigned int milliseconds)
{
	usleep(milliseconds * 10);
}

void update_delete_file(const char *path)
{
	remove(path);
}

static int number(const char *name)
{
	const char *value = getenv(name);

	return value ? atoi(value) : 0;
}

int update_https_request(const char *method, const char *url, const char *headers, const void *body,
	unsigned long body_size, unsigned long maximum, struct update_response *response, char *error, int error_size)
{
	unsigned long long first = 0, last = 0;
	const char *corrupt = getenv("TEST_CORRUPT");
	int ranged = headers && sscanf(headers, "Range: bytes=%llu-%llu", &first, &last) == 2;
	char path[2048];
	unsigned long size;
	FILE *file;

	(void)body;
	memset(response, 0, sizeof(*response));
	if (strcmp(method, "GET") || body_size || strncmp(url, SITE, strlen(SITE)))
	{
		snprintf(error, (size_t)error_size, "not a request of this test: %s", url);
		return 0;
	}
	if (ranged)
	{
		pieces++;
		if (pieces == number("TEST_STOP_AT"))
			title_download_stop();
		if (pieces == number("TEST_FAIL_AT") || (number("TEST_FAIL_FROM") && pieces >= number("TEST_FAIL_FROM")))
		{
			snprintf(error, (size_t)error_size, "the connection broke off");
			return 0;
		}
	}
	else if (number("TEST_LIST_STATUS"))
	{
		response->status = number("TEST_LIST_STATUS");
		return 1;
	}
	snprintf(path, sizeof(path), "%s/%s", site_folder, url + strlen(SITE));
	file = fopen(path, "rb");
	if (!file)
	{
		response->status = 404;
		return 1;
	}
	fseek(file, 0, SEEK_END);
	size = (unsigned long)ftell(file);
	response->status = 200;
	if (ranged && !getenv("TEST_WHOLE"))
	{
		response->status = 206;
		size = (unsigned long)(last + 1 < size ? last + 1 : size) - (unsigned long)first;
	}
	else
		first = 0;
	if (size > maximum)
	{
		fclose(file);
		snprintf(error, (size_t)error_size, "larger than expected");
		return 0;
	}
	fseek(file, (long)first, SEEK_SET);
	response->body = calloc(1, size + 1);
	response->body_size = (unsigned long)fread(response->body, 1, size, file);
	fclose(file);
	if (ranged)
		fetched += response->body_size;
	if (ranged && corrupt && strstr(url, corrupt) && response->body_size)
		response->body[0] ^= 1;
	return 1;
}

int main(int argc, char **argv)
{
	static const char *const states[] = { "none", "running", "stopped", "failed", "done" };
	unsigned long long done, total;
	char error[256];
	int game, state, waited;

	/* (a sixth: the folder Halo's bloodgulch.map is wanted in) */
	if (argc != 5 && argc != 6)
		return 2;
	site_folder = argv[1];
	title_download_look("ftp://nowhere/maps/");
	title_download_look(SITE "maps/");
	usleep(200000);
	for (game = 2; game <= 3; game++)
	{
		printf("offered %d mcc %llu\n", game, title_download_offered(game, "mcc"));
		printf("offered %d other %llu\n", game, title_download_offered(game, game == 2 ? "xbox" : "xbox360"));
	}
	printf("offered odst %llu\n", title_download_offered(TITLE_DOWNLOAD_ODST, "mcc"));
	printf("offered kit %llu\n", title_download_offered(TITLE_DOWNLOAD_KIT, TITLE_DOWNLOAD_KIT_SET));
	game = atoi(argv[3]);
	if (!title_download_begin(argv[2], game, argv[4], argc == 6 ? argv[5] : NULL, error, sizeof(error)))
	{
		printf("refused: %s\n", error);
		return 0;
	}
	/* (one at a time) */
	if (title_download_begin(argv[2], game, argv[4], argc == 6 ? argv[5] : NULL, error, sizeof(error)))
		printf("began twice\n");
	for (waited = 0; waited < 6000; waited++)
	{
		state = title_download_state(game, argv[4], &done, &total, error, sizeof(error));
		if (state != TITLE_DOWNLOAD_RUNNING)
			break;
		usleep(5000);
	}
	printf("%s %llu of %llu%s%s\n", states[state], done, total, error[0] ? ": " : "", error);
	printf("pieces %d bytes %llu finished %d %d\n", pieces, fetched, title_download_finished(),
		title_download_finished());
	return 0;
}
