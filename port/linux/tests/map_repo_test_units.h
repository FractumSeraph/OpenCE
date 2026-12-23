/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
MAP_REPO_TEST_UNITS.H

What map_repo_test.c reads that the game itself no longer has: ChupathingyCE
removed map_index_parse and map_repo_reset in f95baae48, nothing in the game
calling them. map_index_test_unit.c and map_repo_test_unit.c build the units
with the test's own copies of their bodies.
*/

#ifndef MAP_REPO_TEST_UNITS_H
#define MAP_REPO_TEST_UNITS_H

#include "map_index.h"

#include <stddef.h>

/* the index alone read (its signature and expiry not checked) */
int map_index_parse(const char *document, size_t size, struct map_index_info *info, char *why, int why_size);
/* everything held forgotten */
void map_repo_reset(void);

#endif
