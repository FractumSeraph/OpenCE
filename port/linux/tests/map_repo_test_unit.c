/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
MAP_REPO_TEST_UNIT.C

port/linux/src/map_repo.c for map_repo_test.c, with map_repo_reset
(map_repo_test_units.h).
*/

#include "../src/map_repo.c"
#include "map_repo_test_units.h"

void map_repo_reset(void)
{
	pthread_mutex_lock(&map_repo_lock);
	free(map_repo.index);
	map_repo.index = NULL;
	map_repo.index_size = 0;
	memset(&map_repo.info, 0, sizeof(map_repo.info));
	map_repo.fetched = 0;
	map_repo.failed = 0;
	map_repo.retry = 0;
	map_repo.index_only = 0;
	map_repo.mirrors_failed = 0;
	map_repo.mirrors_retry = 0;
	map_repo.has_mirrors = 0;
	memset(&map_repo.index_floor, 0, sizeof(map_repo.index_floor));
	memset(&map_repo.mirrors_floor, 0, sizeof(map_repo.mirrors_floor));
	pthread_mutex_unlock(&map_repo_lock);
}
