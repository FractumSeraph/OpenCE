/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
MAP_INDEX_TEST_UNIT.C

port/common/content/host/map_index.c for map_repo_test.c, with map_index_parse
(map_repo_test_units.h).
*/

#include "../../common/content/host/map_index.c"
#include "map_repo_test_units.h"

int map_index_parse(const char *document, size_t size, struct map_index_info *info, char *why, int why_size)
{
	return read_index(document, size, info, NULL, why, why_size);
}
